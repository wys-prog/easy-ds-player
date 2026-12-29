#include <cstdlib>
#include <cstring>
#include <png.h>
#include <zlib.h>

#include "image_indexed.hpp"

namespace {
	bool Alloc(IndexedImage& img, int w, int h) {
		if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return false;
		img.width = w;
		img.height = h;
		img.pitch = (w + 3) & ~3;
		img.pixels = static_cast<uint8_t*>(std::calloc(h, img.pitch));
		img.palette = static_cast<uint16_t*>(std::calloc(256, 2));
		return img.pixels && img.palette;
	}

	void SetColor(IndexedImage& img, int i, int r, int g, int b, bool transparent) {
		// Color 0 is the transparent one
		img.palette[i] = (i == 0 && transparent) ? 0 :
			uint16_t(0x8000 | (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10));
	}

	void ReadFn(png_structp png, png_bytep data, png_size_t len) {
		auto* is = static_cast<std::istream*>(png_get_io_ptr(png));
		if (!is->read(reinterpret_cast<char*>(data), len)) png_error(png, "short read");
	}

	bool ReadPng(std::istream& is, bool transparent, IndexedImage& img) {
		png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
		if (!png) return false;
		png_infop info = png_create_info_struct(png);
		if (!info || setjmp(png_jmpbuf(png))) {
			png_destroy_read_struct(&png, &info, nullptr);
			return false;
		}

		png_set_read_fn(png, &is, ReadFn);
		png_read_info(png, info);

		png_uint_32 w, h;
		int depth, type, interlace;
		png_get_IHDR(png, info, &w, &h, &depth, &type, &interlace, nullptr, nullptr);

		png_colorp colors = nullptr;
		int count = 0;
		bool ok = type == PNG_COLOR_TYPE_PALETTE && interlace == PNG_INTERLACE_NONE
			&& png_get_PLTE(png, info, &colors, &count) && Alloc(img, w, h);

		if (ok) {
			for (int i = 0; i < count && i < 256; ++i) {
				SetColor(img, i, colors[i].red, colors[i].green, colors[i].blue, transparent);
			}
			png_set_packing(png);
			png_read_update_info(png, info);
			for (int y = 0; y < img.height; ++y) {
				png_read_row(png, img.pixels + y * img.pitch, nullptr);
			}
		}

		png_destroy_read_struct(&png, &info, nullptr);
		return ok;
	}

	/** Decompresses exactly len bytes, reading the file in small pieces */
	bool Inflate(std::istream& is, z_stream& z, uint8_t* in, int in_size, uint8_t* out, int len) {
		z.next_out = out;
		z.avail_out = len;
		while (z.avail_out > 0) {
			if (z.avail_in == 0) {
				is.read(reinterpret_cast<char*>(in), in_size);
				z.next_in = in;
				z.avail_in = static_cast<uInt>(is.gcount());
				if (z.avail_in == 0) return false;
			}
			const int status = inflate(&z, Z_NO_FLUSH);
			if (status == Z_STREAM_END) return z.avail_out == 0;
			if (status != Z_OK) return false;
		}
		return true;
	}

	bool ReadXyz(std::istream& is, bool transparent, IndexedImage& img) {
		uint8_t head[8];
		if (!is.read(reinterpret_cast<char*>(head), 8)) return false;
		if (!Alloc(img, head[4] | (head[5] << 8), head[6] | (head[7] << 8))) return false;

		z_stream z = {};
		if (inflateInit(&z) != Z_OK) return false;

		uint8_t in[512];
		uint8_t rgb[768];
		bool ok = Inflate(is, z, in, sizeof(in), rgb, sizeof(rgb));
		for (int i = 0; ok && i < 256; ++i) {
			SetColor(img, i, rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2], transparent);
		}
		for (int y = 0; ok && y < img.height; ++y) {
			ok = Inflate(is, z, in, sizeof(in), img.pixels + y * img.pitch, img.width);
		}

		inflateEnd(&z);
		return ok;
	}
}

bool ReadIndexed(std::istream& is, bool transparent, IndexedImage& img) {
	char magic[4] = {};
	is.read(magic, 4);
	is.clear();
	is.seekg(0);

	bool ok = false;
	if (std::memcmp(magic, "XYZ1", 4) == 0) ok = ReadXyz(is, transparent, img);
	else if (std::memcmp(magic + 1, "PNG", 3) == 0) ok = ReadPng(is, transparent, img);

	if (!ok) {
		std::free(img.pixels);
		std::free(img.palette);
		img = {};
	}
	is.clear();
	is.seekg(0);
	return ok;
}

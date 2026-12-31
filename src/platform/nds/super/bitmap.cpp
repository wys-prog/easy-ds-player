/*
 * This file is part of EasyRPG Player.
 *
 * EasyRPG Player is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * EasyRPG Player is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with EasyRPG Player. If not, see <http://www.gnu.org/licenses/>.
 */

#ifdef __NDS__

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "bitmap.hpp"
#include "blit.hpp"
#include "bitmap_hslrgb.h"
#include "cache.h"
#include "font.h"
#include "image_bmp.h"
#include "image_png.h"
#include "image_xyz.h"
#include "options.h"
#include "output.h"
#include "utils.h"
#include "image_indexed.hpp"

namespace {
	/** Rows are processed in chunks of this size (512 bytes of stack, lives in DTCM) */
	constexpr int kChunk = 256;

	/** Loaded read-only images are stored with 1 byte per pixel when possible */
	constexpr bool kUsePalette = true;

	int Alpha32(int a) {
		return (std::clamp(a, 0, 255) * 32 + 127) / 255;
	}

	/** Opacity of the source line `ly` of a source rect of height `h` */
	int RowAlpha(Opacity const& o, int ly, int h) {
		if (!o.IsSplit()) return Alpha32(o.Value());
		return Alpha32(ly < h - o.split ? o.top : o.bottom);
	}

	uint16_t Pack(const Color& c) {
		return Blit::Pack(c.red, c.green, c.blue);
	}

	Color Unpack(uint16_t p) {
		if (!(p & Blit::kOpaque)) return Color(0, 0, 0, 0);
		auto up = [](int v) { return uint8_t((v << 3) | (v >> 2)); };
		return Color(up(p & 31), up((p >> 5) & 31), up((p >> 10) & 31), 255);
	}

	int Mod(int a, int b) {
		a %= b;
		return a < 0 ? a + b : a;
	}

	int Fix(float v) {
		return int(v * 65536.0f);
	}
}

// Storage

void Bitmap::Init(int width, int height, void* pixels, int pitch) {
	w_ = width;
	h_ = height;
	const int bytes = store == Store::RGB15 ? 2 : 1;
	// Rows padded to 4 bytes
	pitch_ = pitch ? pitch : (width * bytes + 3) & ~3;
	clip = Rect(0, 0, width, height);

	if (pixels) {
		data = static_cast<uint8_t*>(pixels);
		return;
	}
	if (width <= 0 || height <= 0) return;

	data = static_cast<uint8_t*>(std::calloc(height, pitch_));
	owns = true;
	if (!data) {
		Output::Error("Couldn't create {}x{} image.", width, height);
		return;
	}
	if (!transparent_ && store == Store::RGB15) {
		Blit::Fill(reinterpret_cast<uint16_t*>(data), Blit::kOpaque, (pitch_ / 2) * height);
	}
}

Bitmap::~Bitmap() {
	// Views and wrappers borrow their memory
	if (owns) {
		std::free(data);
		std::free(palette);
	}
}

/** Converts the RGBA8888 buffer of the image loaders in place, then shrinks it */
void Bitmap::Load(void* rgba, int width, int height, uint32_t flags) {
	const uint8_t* in = static_cast<const uint8_t*>(rgba);
	uint16_t* out = static_cast<uint16_t*>(rgba);
	const int stride = (width + 1) & ~1;

	// Odd widths make the output rows 1 pixel longer than width, but still shorter
	// than the input rows (2 * stride <= 4 * width) for any width >= 1
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x, in += 4) {
			// System graphic background: keeps the color of its transparent pixels
			const bool keep = (flags & Flag_SystemBgPreserveColor) && x < 32 && y < 32;
			const bool opaque = !transparent_ || keep || in[3] >= 128;
			out[y * stride + x] = opaque ? Blit::Pack(in[0], in[1], in[2]) : 0;
		}
		if (width & 1) out[y * stride + width] = 0;
	}

	const size_t size = size_t(stride) * height * 2;
	void* shrunk = std::realloc(rgba, size);
	Init(width, height, shrunk ? shrunk : rgba, stride * 2);
	owns = true;
}

/** RGB15 -> Pal8, in place. Does nothing if there are more than 256 colors. */
void Bitmap::Palettize() {
	if (store != Store::RGB15 || !owns || w_ * h_ <= 512) return;

	uint16_t colors[256];
	int count = 0, last = 0;
	auto find = [&](uint16_t c) {
		if (count && colors[last] == c) return last;
		for (int i = 0; i < count; ++i) {
			if (colors[i] == c) return last = i;
		}
		return -1;
	};

	// First pass only collects, so that failure leaves the image untouched
	for (int y = 0; y < h_; ++y) {
		for (int x = 0; x < w_; ++x) {
			const uint16_t c = Read(x, y);
			if (find(c) < 0) {
				if (count == 256) return;
				colors[count++] = c;
			}
		}
	}

	auto* pal = static_cast<uint16_t*>(std::malloc(count * 2));
	if (!pal) return;
	std::memcpy(pal, colors, count * 2);

	const int new_pitch = (w_ + 3) & ~3;
	for (int y = 0; y < h_; ++y) {
		for (int x = 0; x < w_; ++x) {
			data[y * new_pitch + x] = uint8_t(find(Read(x, y)));
		}
	}

	palette = pal;
	palette_size = count;
	store = Store::Pal8;
	pitch_ = new_pitch;
	if (void* shrunk = std::realloc(data, size_t(new_pitch) * h_)) {
		data = static_cast<uint8_t*>(shrunk);
	}
}

uint16_t Bitmap::Read(int x, int y) const {
	const uint8_t* row = data + y * pitch_;
	switch (store) {
		case Store::RGB15: return reinterpret_cast<const uint16_t*>(row)[x];
		case Store::Pal8: return palette[row[x]];
		default: return row[x] ? 0xFFFF : 0;
	}
}

const uint16_t* Bitmap::Row(int x, int y, int n, uint16_t* buf) const {
	const uint8_t* row = data + y * pitch_;
	if (store == Store::RGB15) return reinterpret_cast<const uint16_t*>(row) + x;
	if (store == Store::Pal8) Blit::Expand(buf, row + x, palette, n);
	else for (int i = 0; i < n; ++i) buf[i] = row[x + i] ? 0xFFFF : 0;
	return buf;
}

// The single place where pixels are written. The span is already clipped.
void Bitmap::Emit(int x, int y, const uint16_t* row, int n, Paint paint) {
	if (store == Store::Mask8) {
		uint8_t* d = data + y * pitch_ + x;
		for (int i = 0; i < n; ++i) {
			if (paint.copy || (row[i] & Blit::kOpaque)) d[i] = (row[i] & Blit::kOpaque) ? 255 : 0;
		}
		return;
	}
	if (store != Store::RGB15) return; // paletted bitmaps are read-only

	auto* d = reinterpret_cast<uint16_t*>(data + y * pitch_) + x;
	if (paint.alpha < Blit::kAlphaMax) {
		Blit::Alpha(d, row, n, paint.alpha);
	} else if (!paint.copy) {
		Blit::Keyed(d, row, n);
	} else {
		Blit::Copy(d, row, n);
		if (!transparent_) {
			for (int i = 0; i < n; ++i) d[i] |= Blit::kOpaque;
		}
	}
}

// Only Normal and "without alpha" exist on the DS; other blend modes act as Normal
Bitmap::Paint Bitmap::PaintFor(Bitmap const& src, int alpha, BlendMode mode) const {
	const bool opaque = !src.transparent_ || src.image_opacity == ImageOpacity::Opaque;
	return { alpha, mode == BlendMode::NormalWithoutAlpha || (mode == BlendMode::Default && opaque) };
}

bool Bitmap::ClipCopy(int& x, int& y, Rect& r, Bitmap const& src) const {
	if (!data || !src.data) return false;
	// against the source
	if (r.x < 0) { x -= r.x; r.width += r.x; r.x = 0; }
	if (r.y < 0) { y -= r.y; r.height += r.y; r.y = 0; }
	r.width = std::min((int)r.width, src.w_ - r.x);
	r.height = std::min((int)r.height, src.h_ - r.y);
	// against the destination
	if (x < clip.x) { const int d = clip.x - x; r.x += d; r.width -= d; x = clip.x; }
	if (y < clip.y) { const int d = clip.y - y; r.y += d; r.height -= d; y = clip.y; }
	r.width = std::min((int)r.width, clip.x + clip.width - x);
	r.height = std::min((int)r.height, clip.y + clip.height - y);
	return r.width > 0 && r.height > 0;
}

// Creation

BitmapRef Bitmap::Create(int width, int height, const Color& color) {
	BitmapRef surface = Bitmap::Create(width, height, true);
	surface->Fill(color);
	return surface;
}

BitmapRef Bitmap::Create(Filesystem_Stream::InputStream stream, bool transparent, uint32_t flags) {
	BitmapRef bmp = std::make_shared<Bitmap>(std::move(stream), transparent, flags);
	return bmp->pixels() ? bmp : BitmapRef();
}

BitmapRef Bitmap::Create(const uint8_t* data, unsigned bytes, bool transparent, uint32_t flags) {
	BitmapRef bmp = std::make_shared<Bitmap>(data, bytes, transparent, flags);
	return bmp->pixels() ? bmp : BitmapRef();
}

BitmapRef Bitmap::Create(Bitmap const& source, Rect const& src_rect, bool transparent) {
	return std::make_shared<Bitmap>(source, src_rect, transparent);
}

BitmapRef Bitmap::Create(int width, int height, bool transparent, int /* bpp */) {
	return std::make_shared<Bitmap>(width, height, transparent);
}

BitmapRef Bitmap::Create(void *pixels, int width, int height, int pitch, const DynamicFormat& format) {
	return std::make_shared<Bitmap>(pixels, width, height, pitch, format);
}

BitmapRef Bitmap::SubView(BitmapRef const& parent, Rect const& rect) {
	if (!parent || !parent->data) return BitmapRef();

	const int x = std::max(0, (int)rect.x);
	const int y = std::max(0, (int)rect.y);
	const int w = std::min(rect.x + rect.width, (int)parent->w_) - x;
	const int h = std::min(rect.y + rect.height, (int)parent->h_) - y;
	if (w <= 0 || h <= 0) return BitmapRef();

	// The deleter holds the parent, so normal bitmaps need no extra member
	BitmapRef view(new Bitmap(), [parent](Bitmap* b) { delete b; });

	view->store = parent->store;
	view->palette = parent->palette;
	view->transparent_ = parent->transparent_;
	view->read_only = parent->read_only;
	view->image_opacity = parent->image_opacity;
	view->original_bpp = parent->original_bpp;
	view->bg_color = parent->bg_color;
	view->sh_color = parent->sh_color;
	view->font = parent->font;
	view->Init(w, h, parent->data + y * parent->pitch_ + x * parent->bpp(), parent->pitch_);

	return view;
}

Bitmap::Bitmap(int width, int height, bool transparent) {
	transparent_ = transparent;
	Init(width, height, nullptr, 0);
}

Bitmap::Bitmap(void *pixels, int width, int height, int pitch, const DynamicFormat& format) {
	if (format.bits == 8) {
		store = Store::Mask8;
	} else if (format.bits != 16) {
		Output::Error("Unsupported pixel format ({} bits)", format.bits);
	}
	transparent_ = format.alpha_type != PF::NoAlpha;
	Init(width, height, pixels, pitch);
}

Bitmap::Bitmap(Filesystem_Stream::InputStream stream, bool transparent, uint32_t flags) {
	transparent_ = transparent;

	if (!stream) {
		Output::Error("Couldn't read image file {}", stream.GetName());
		return;
	}

	ImageOut image_out;
		
	if ((flags & Flag_ReadOnly) && !(flags & Flag_System)) {
		IndexedImage img;
		if (ReadIndexed(stream, transparent, img)) {
			store = Store::Pal8;
			Init(img.width, img.height, img.pixels, img.pitch);
			owns = true;
			palette = img.palette;
			palette_size = 256;
			original_bpp = 8;
			id = ToString(stream.GetName());
			CheckPixels(flags);
			return;
		}
	}
	uint8_t magic[4] = {};
	const size_t bytes = stream.read(reinterpret_cast<char*>(magic), 4).gcount();
	stream.seekg(0, std::ios::ios_base::beg);

	bool ok = false;
	if (bytes >= 4 && std::memcmp(magic, "XYZ1", 4) == 0) {
		ok = ImageXYZ::Read(stream, transparent, image_out);
	} else if (bytes > 2 && std::memcmp(magic, "BM", 2) == 0) {
		ok = ImageBMP::Read(stream, transparent, image_out);
	} else if (bytes >= 4 && std::memcmp(magic + 1, "PNG", 3) == 0) {
		ok = ImagePNG::Read(stream, transparent, image_out);
	} else {
		Output::Warning("Unsupported image file {}", stream.GetName());
	}

	if (!ok) {
		std::free(image_out.pixels);
		return;
	}

	Load(image_out.pixels, image_out.width, image_out.height, flags);
	original_bpp = image_out.bpp;
	id = ToString(stream.GetName());
	CheckPixels(flags);
}

Bitmap::Bitmap(const uint8_t* bytes_in, unsigned bytes, bool transparent, uint32_t flags) {
	transparent_ = transparent;

	ImageOut image_out;
	bool ok = false;
	if (bytes > 4 && std::memcmp(bytes_in, "XYZ1", 4) == 0) {
		ok = ImageXYZ::Read(bytes_in, bytes, transparent, image_out);
	} else if (bytes > 2 && std::memcmp(bytes_in, "BM", 2) == 0) {
		ok = ImageBMP::Read(bytes_in, bytes, transparent, image_out);
	} else if (bytes > 4 && std::memcmp(bytes_in + 1, "PNG", 3) == 0) {
		ok = ImagePNG::Read(static_cast<const void*>(bytes_in), transparent, image_out);
	} else {
		Output::Warning("Unsupported image");
	}

	if (!ok) {
		std::free(image_out.pixels);
		return;
	}

	Load(image_out.pixels, image_out.width, image_out.height, flags);
	original_bpp = image_out.bpp;
	CheckPixels(flags);
}

Bitmap::Bitmap(Bitmap const& source, Rect const& src_rect, bool transparent) {
	transparent_ = transparent;
	Init(src_rect.width, src_rect.height, nullptr, 0);
	Blit(0, 0, source, src_rect, Opacity::Opaque(), BlendMode::NormalWithoutAlpha);
}

// Queries

bool Bitmap::WritePNG(std::ostream& os) const {
	return WritePNG(os, GetRect());
}

bool Bitmap::WritePNG(std::ostream& os, Rect const& src_rect) const {
	const int width = src_rect.width, height = src_rect.height;
	// RGBA or packed RGB, as ImagePNG::Write expects
	const int n = transparent_ ? 4 : 3;
	auto* buf = static_cast<uint32_t*>(std::malloc(size_t(width) * height * 4));
	if (!buf) return false;

	for (int y = 0; y < height; ++y) {
		uint8_t* out = reinterpret_cast<uint8_t*>(buf + y * width);
		for (int x = 0; x < width; ++x, out += n) {
			const Color c = GetColorAt(src_rect.x + x, src_rect.y + y);
			out[0] = c.red; out[1] = c.green; out[2] = c.blue;
			if (n == 4) out[3] = c.alpha;
		}
	}
	const bool ok = ImagePNG::Write(os, width, height, buf, transparent_);
	std::free(buf);
	return ok;
}

size_t Bitmap::GetSize() const {
	// Borrowed memory does not count
	return owns ? size_t(pitch_) * h_ + palette_size * 2 : 0;
}

ImageOpacity Bitmap::ComputeImageOpacity() const {
	return ComputeImageOpacity(GetRect());
}

ImageOpacity Bitmap::ComputeImageOpacity(Rect rect) const {
	if (!transparent_) return ImageOpacity::Opaque;

	bool any = false, all = true;
	rect = GetRect().GetSubRect(rect);
	for (int y = rect.y; y < rect.y + rect.height; ++y) {
		for (int x = rect.x; x < rect.x + rect.width; ++x) {
			const bool o = Read(x, y) & Blit::kOpaque;
			any |= o;
			all &= o;
		}
	}
	return !any ? ImageOpacity::Transparent : all ? ImageOpacity::Opaque : ImageOpacity::Alpha_1Bit;
}

void Bitmap::CheckPixels(uint32_t flags) {
	if (flags & Flag_System) {
		bg_color = GetColorAt(0, 32);
		sh_color = GetColorAt(16, 32);
	}

	if (flags & Flag_Chipset) {
		const int tw = w_ / TILE_SIZE, th = h_ / TILE_SIZE;
		tile_opacity = TileOpacity(tw, th);
		for (int ty = 0; ty < th; ++ty) {
			for (int tx = 0; tx < tw; ++tx) {
				tile_opacity.Set(tx, ty, ComputeImageOpacity(
					Rect(tx * TILE_SIZE, ty * TILE_SIZE, TILE_SIZE, TILE_SIZE)));
			}
		}
	}

	if (flags & Flag_ReadOnly) {
		read_only = true;
		image_opacity = ComputeImageOpacity();
		if (kUsePalette) Palettize();
	}
}

Color Bitmap::GetColorAt(int x, int y) const {
	if (!data || x < 0 || x >= w_ || y < 0 || y >= h_) return {};
	return Unpack(Read(x, y));
}

void* Bitmap::pixels() { return data; }
void const* Bitmap::pixels() const { return data; }
int Bitmap::bpp() const { return store == Store::RGB15 ? 2 : 1; }
int Bitmap::width() const { return w_; }
int Bitmap::height() const { return h_; }
int Bitmap::pitch() const { return pitch_; }

DynamicFormat Bitmap::pixel_format;
DynamicFormat Bitmap::opaque_pixel_format;
DynamicFormat Bitmap::image_format;
DynamicFormat Bitmap::opaque_image_format;

// The DS has one 16 bit layout, so the argument is ignored
void Bitmap::SetFormat(const DynamicFormat&) {
	pixel_format = DynamicFormat(16,5,0,5,5,5,10,1,15,PF::Alpha);
	opaque_pixel_format = pixel_format;
	opaque_pixel_format.alpha_type = PF::NoAlpha;
	image_format = format_R8G8B8A8_a().format();
	opaque_image_format = format_R8G8B8A8_n().format();
}

DynamicFormat Bitmap::ChooseFormat(const DynamicFormat&) {
	return DynamicFormat(16,5,0,5,5,5,10,1,15,PF::Alpha);
}

// Blits

void Bitmap::Blit(int x, int y, Bitmap const& src, Rect const& src_rect, Opacity const& opacity, BlendMode blend_mode) {
	if (opacity.IsTransparent()) return;

	Rect r = src_rect;
	if (!ClipCopy(x, y, r, src)) return;

	Paint paint = PaintFor(src, Blit::kAlphaMax, blend_mode);
	uint16_t buf[kChunk];
	// Overlapping self blit: go backwards and buffer each chunk
	const bool self = &src == this;
	const bool up = self && y > r.y;
	const bool left = self && x > r.x;

	for (int k = 0; k < r.height; ++k) {
		const int j = up ? r.height - 1 - k : k;
		paint.alpha = RowAlpha(opacity, r.y + j - src_rect.y, src_rect.height);
		if (!paint.alpha) continue;
		for (int done = 0; done < r.width; done += kChunk) {
			const int n = std::min(kChunk, r.width - done);
			const int i = left ? r.width - done - n : done;
			const uint16_t* row = src.Row(r.x + i, r.y + j, n, buf);
			if (self && row != buf) {
				Blit::Copy(buf, row, n);
				row = buf;
			}
			Emit(x + i, y + j, row, n, paint);
		}
	}
}

void Bitmap::BlitFast(int x, int y, Bitmap const& src, Rect const& src_rect, Opacity const& opacity) {
	if (opacity.IsTransparent()) return;
	Blit(x, y, src, src_rect, Opacity::Opaque(), BlendMode::NormalWithoutAlpha);
}

void Bitmap::TiledBlit(Rect const& src_rect, Bitmap const& src, Rect const& dst_rect, Opacity const& opacity, BlendMode blend_mode) {
	TiledBlit(0, 0, src_rect, src, dst_rect, opacity, blend_mode);
}

void Bitmap::TiledBlit(int ox, int oy, Rect const& src_rect, Bitmap const& src, Rect const& dst_rect, Opacity const& opacity, BlendMode blend_mode) {
	const int tw = src_rect.width, th = src_rect.height;
	if (opacity.IsTransparent() || tw <= 0 || th <= 0) return;

	ox = Mod(ox, tw);
	oy = Mod(oy, th);
	for (int y = -oy; y < dst_rect.height; y += th) {
		for (int x = -ox; x < dst_rect.width; x += tw) {
			// Cut the tile to dst_rect
			const int cx = std::max(0, -x), cy = std::max(0, -y);
			const Rect part(src_rect.x + cx, src_rect.y + cy,
				std::min(tw, dst_rect.width - x) - cx, std::min(th, dst_rect.height - y) - cy);
			Blit(dst_rect.x + x + cx, dst_rect.y + y + cy, src, part, opacity, blend_mode);
		}
	}
}

void Bitmap::EdgeMirrorBlit(int x, int y, Bitmap const& src, Rect const& src_rect, bool mirror_x, bool mirror_y, Opacity const& opacity) {
	const bool cx = mirror_x && x + src_rect.width > w_;
	const bool cy = mirror_y && y + src_rect.height > h_;

	Blit(x, y, src, src_rect, opacity);
	if (cx) Blit(x - w_, y, src, src_rect, opacity);
	if (cy) Blit(x, y - h_, src, src_rect, opacity);
	if (cx && cy) Blit(x - w_, y - h_, src, src_rect, opacity);
}

/**
 * Nearest neighbour sampler behind stretch, zoom, rotation and flip.
 * (u, v) is the 16.16 source position (relative to src_rect) of the first pixel of dst.
 */
void Bitmap::Affine(Rect dst, Bitmap const& src, Rect const& src_rect,
		int u, int v, int dudx, int dvdx, int dudy, int dvdy,
		Opacity const& opacity, BlendMode mode) {
	if (!data || !src.data) return;

	const int x0 = std::max(dst.x, clip.x), y0 = std::max(dst.y, clip.y);
	const int x1 = std::min(dst.x + dst.width, clip.x + clip.width);
	const int y1 = std::min(dst.y + dst.height, clip.y + clip.height);
	if (x0 >= x1 || y0 >= y1) return;

	u += (x0 - dst.x) * dudx + (y0 - dst.y) * dudy;
	v += (x0 - dst.x) * dvdx + (y0 - dst.y) * dvdy;

	// Valid source window, relative to src_rect
	const int left = std::max(0, -src_rect.x), top = std::max(0, -src_rect.y);
	const unsigned sw = std::max(0, std::min((int)src_rect.width, src.w_ - src_rect.x) - left);
	const unsigned sh = std::max(0, std::min((int)src_rect.height, src.h_ - src_rect.y) - top);

	Paint paint = PaintFor(src, Blit::kAlphaMax, mode);
	// Pixels outside of the source must stay untouched
	if (dvdx != 0 || dudy != 0) paint.copy = false;

	uint16_t buf[kChunk];
	for (int y = y0; y < y1; ++y, u += dudy, v += dvdy) {
		// With rotation, split opacity is taken at the middle of the line
		paint.alpha = RowAlpha(opacity, (v + dvdx * ((x1 - x0) / 2)) >> 16, src_rect.height);
		if (!paint.alpha) continue;

		int pu = u, pv = v;
		for (int x = x0; x < x1; x += kChunk) {
			const int n = std::min(kChunk, x1 - x);
			for (int i = 0; i < n; ++i, pu += dudx, pv += dvdx) {
				const int sx = pu >> 16, sy = pv >> 16;
				buf[i] = (unsigned(sx - left) < sw && unsigned(sy - top) < sh)
					? src.Read(src_rect.x + sx, src_rect.y + sy) : 0;
			}
			Emit(x, y, buf, n, paint);
		}
	}
}

void Bitmap::StretchBlit(Bitmap const& src, Rect const& src_rect, Opacity const& opacity, BlendMode blend_mode) {
	StretchBlit(GetRect(), src, src_rect, opacity, blend_mode);
}

void Bitmap::StretchBlit(Rect const& dst_rect, Bitmap const& src, Rect const& src_rect, Opacity const& opacity, BlendMode blend_mode) {
	if (opacity.IsTransparent() || dst_rect.width <= 0 || dst_rect.height <= 0) return;

	const int dudx = (src_rect.width << 16) / dst_rect.width;
	const int dvdy = (src_rect.height << 16) / dst_rect.height;
	Affine(dst_rect, src, src_rect, dudx / 2, dvdy / 2, dudx, 0, 0, dvdy, opacity, blend_mode);
}

void Bitmap::Blit2x(Rect const& dst_rect, Bitmap const& src, Rect const& src_rect) {
	Affine(dst_rect, src, src_rect, 0x4000, 0x4000, 0x8000, 0, 0, 0x8000,
		Opacity::Opaque(), BlendMode::NormalWithoutAlpha);
}

void Bitmap::FlipBlit(int x, int y, Bitmap const& src, Rect const& src_rect, bool horizontal, bool vertical, Opacity const& opacity, BlendMode blend_mode) {
	if (opacity.IsTransparent()) return;

	const int w = src_rect.width, h = src_rect.height;
	Affine(Rect(x, y, w, h), src, src_rect,
		horizontal ? (w << 16) - 0x8000 : 0x8000,
		vertical ? (h << 16) - 0x8000 : 0x8000,
		horizontal ? -0x10000 : 0x10000, 0, 0, vertical ? -0x10000 : 0x10000,
		opacity, blend_mode);
}

void Bitmap::WaverBlit(int x, int y, double zoom_x, double zoom_y, Bitmap const& src, Rect const& src_rect, int depth, double phase, Opacity const& opacity, BlendMode blend_mode) {
	if (opacity.IsTransparent() || zoom_x <= 0 || zoom_y <= 0) return;

	const float zx = zoom_x, zy = zoom_y;
	const int width = int(src_rect.width * zx), height = int(src_rect.height * zy);
	const int dudx = Fix(1.0f / zx), dvdy = Fix(1.0f / zy);
	const int first = y < 0 ? -y : 0;
	const int last = std::min(height, h_ - y);
	const float step = 6.2831853f / (32.0f * zy);

	for (int i = first; i < last; ++i) {
		// (i - first) is RPG_RT compatible: the effect starts at the top of the screen
		const int offset = int(2 * zx * depth * sinf(float(phase) + (i - first) * step));
		Affine(Rect(x + offset, y + i, width, 1), src, src_rect,
			dudx / 2, i * dvdy + dvdy / 2, dudx, 0, 0, dvdy, opacity, blend_mode);
	}
}

void Bitmap::RotateZoomOpacityBlit(int x, int y, int ox, int oy,
		Bitmap const& src, Rect const& src_rect,
		double angle, double zoom_x, double zoom_y, Opacity const& opacity, BlendMode blend_mode) {
	if (opacity.IsTransparent() || zoom_x <= 0 || zoom_y <= 0) return;

	// All float setup happens once, the pixel loop is integer only
	const float c = cosf(float(angle)), s = sinf(float(angle));
	const float zx = zoom_x, zy = zoom_y;

	float minx = 0, miny = 0, maxx = 0, maxy = 0;
	for (int k = 0; k < 4; ++k) {
		const float px = (((k & 1) ? src_rect.width : 0) - ox) * zx;
		const float py = (((k & 2) ? src_rect.height : 0) - oy) * zy;
		const float tx = c * px - s * py, ty = s * px + c * py;
		minx = k ? std::min(minx, tx) : tx;
		maxx = k ? std::max(maxx, tx) : tx;
		miny = k ? std::min(miny, ty) : ty;
		maxy = k ? std::max(maxy, ty) : ty;
	}
	const int left = x + int(floorf(minx)), top = y + int(floorf(miny));
	const Rect dst(left, top, x + int(ceilf(maxx)) - left, y + int(ceilf(maxy)) - top);

	const float fx = left + 0.5f - x, fy = top + 0.5f - y;
	Affine(dst, src, src_rect,
		Fix((c * fx + s * fy) / zx + ox), Fix((c * fy - s * fx) / zy + oy),
		Fix(c / zx), Fix(-s / zy), Fix(s / zx), Fix(c / zy),
		opacity, blend_mode);
}

void Bitmap::ZoomOpacityBlit(int x, int y, int ox, int oy,
		Bitmap const& src, Rect const& src_rect,
		double zoom_x, double zoom_y, Opacity const& opacity, BlendMode blend_mode) {
	const float zx = zoom_x, zy = zoom_y;
	const Rect dst(x - int(ox * zx), y - int(oy * zy),
		int(src_rect.width * zx), int(src_rect.height * zy));
	StretchBlit(dst, src, src_rect, opacity, blend_mode);
}

void Bitmap::EffectsBlit(int x, int y, int ox, int oy,
		Bitmap const& src, Rect const& src_rect, Opacity const& opacity,
		double zoom_x, double zoom_y, double angle,
		int waver_depth, double waver_phase, BlendMode blend_mode) {
	if (waver_depth != 0) {
		WaverBlit(x - int(ox * float(zoom_x)), y - int(oy * float(zoom_y)), zoom_x, zoom_y,
			src, src_rect, waver_depth, waver_phase, opacity, blend_mode);
	} else if (angle != 0.0) {
		RotateZoomOpacityBlit(x, y, ox, oy, src, src_rect, angle, zoom_x, zoom_y, opacity, blend_mode);
	} else if (zoom_x != 1.0 || zoom_y != 1.0) {
		ZoomOpacityBlit(x, y, ox, oy, src, src_rect, zoom_x, zoom_y, opacity, blend_mode);
	} else {
		Blit(x - ox, y - oy, src, src_rect, opacity, blend_mode);
	}
}

// Fills

void Bitmap::Fill(const Color &color) {
	if (!data) return;
	// Replaces the content: no partial alpha, so round
	const uint16_t c = color.alpha >= 128 ? Pack(color) : (transparent_ ? 0 : Blit::kOpaque);
	for (int y = clip.y; y < clip.y + clip.height; ++y) {
		if (store == Store::RGB15) {
			Blit::Fill(reinterpret_cast<uint16_t*>(data + y * pitch_) + clip.x, c, clip.width);
		} else if (store == Store::Mask8) {
			std::memset(data + y * pitch_ + clip.x, (c & Blit::kOpaque) ? 255 : 0, clip.width);
		}
	}
}

void Bitmap::FillRect(Rect const& dst_rect, const Color &color) {
	const int alpha = Alpha32(color.alpha);
	if (!data || !alpha) return;

	Rect r = dst_rect;
	r.Adjust(clip);
	if (r.width <= 0 || r.height <= 0) return;

	uint16_t buf[kChunk];
	Blit::Fill(buf, Pack(color), std::min(kChunk, (int)r.width));
	for (int y = r.y; y < r.y + r.height; ++y) {
		for (int x = 0; x < r.width; x += kChunk) {
			Emit(r.x + x, y, buf, std::min(kChunk, r.width - x), { alpha, true });
		}
	}
}

void Bitmap::Clear() {
	ClearRect(GetRect());
}

void Bitmap::ClearRect(Rect const& dst_rect) {
	Rect r = dst_rect;
	r.Adjust(clip);
	if (!data || r.width <= 0 || r.height <= 0) return;

	for (int y = r.y; y < r.y + r.height; ++y) {
		if (store == Store::RGB15) {
			Blit::Fill(reinterpret_cast<uint16_t*>(data + y * pitch_) + r.x,
				transparent_ ? 0 : Blit::kOpaque, r.width);
		} else if (store == Store::Mask8) {
			std::memset(data + y * pitch_ + r.x, 0, r.width);
		}
	}
}

void Bitmap::SetClipRect(Rect const& rect) {
	clip = rect;
	clip.Adjust(GetRect());
}

void Bitmap::ResetClipRect() {
	clip = GetRect();
}

// Color effects

void Bitmap::Recolor(int x, int y, Bitmap const& src, Rect const& src_rect,
		const uint8_t (&lut)[3][32], int sat, int alpha) {
	Rect r = src_rect;
	if (!ClipCopy(x, y, r, src)) return;

	// Onto itself the transparent pixels are simply skipped
	const Paint paint = &src == this ? Paint{ Blit::kAlphaMax, false } : PaintFor(src, alpha, BlendMode::Default);

	uint16_t tmp[kChunk], buf[kChunk];
	for (int j = 0; j < r.height; ++j) {
		for (int i = 0; i < r.width; i += kChunk) {
			const int n = std::min(kChunk, r.width - i);
			const uint16_t* in = src.Row(r.x + i, r.y + j, n, tmp);
			for (int k = 0; k < n; ++k) {
				const int p = in[k];
				if (!(p & Blit::kOpaque)) { buf[k] = 0; continue; }
				int red = p & 31, green = (p >> 5) & 31, blue = (p >> 10) & 31;
				if (sat != 256) {
					const int lum = (red * 5 + green * 9 + blue * 2) >> 4;
					red = std::clamp(lum + (((red - lum) * sat) >> 8), 0, 31);
					green = std::clamp(lum + (((green - lum) * sat) >> 8), 0, 31);
					blue = std::clamp(lum + (((blue - lum) * sat) >> 8), 0, 31);
				}
				buf[k] = uint16_t(Blit::kOpaque | lut[0][red] | (lut[1][green] << 5) | (lut[2][blue] << 10));
			}
			Emit(x + i, y + j, buf, n, paint);
		}
	}
}

void Bitmap::ToneBlit(int x, int y, Bitmap const& src, Rect const& src_rect, const Tone &tone, Opacity const& opacity) {
	if (opacity.IsTransparent() || src.GetImageOpacity() == ImageOpacity::Transparent) return;

	if (tone == Tone(128,128,128,128)) {
		if (&src != this) Blit(x, y, src, src_rect, opacity);
		return;
	}

	// 96 bytes of tables replace the per pixel hard light computation
	const int strength[3] = { tone.red, tone.green, tone.blue };
	uint8_t lut[3][32];
	for (int c = 0; c < 3; ++c) {
		const int i = strength[c];
		for (int v = 0; v < 32; ++v) {
			const int j = (v << 3) | (v >> 2);
			const int res = i <= 128 ? (2 * i * j) / 255 : 255 - 2 * (255 - i) * (255 - j) / 255;
			lut[c][v] = std::clamp(res, 0, 255) >> 3;
		}
	}
	const int sat = tone.gray > 128 ? 256 + (tone.gray - 128) * 4 : tone.gray * 2;

	Recolor(x, y, src, src_rect, lut, sat, Alpha32(opacity.Value()));
}

void Bitmap::BlendBlit(int x, int y, Bitmap const& src, Rect const& src_rect, const Color& color, Opacity const& opacity) {
	if (opacity.IsTransparent()) return;

	if (color.alpha == 0) {
		if (&src != this) Blit(x, y, src, src_rect, opacity);
		return;
	}

	const int target[3] = { color.red >> 3, color.green >> 3, color.blue >> 3 };
	const int a = Alpha32(color.alpha);
	uint8_t lut[3][32];
	for (int c = 0; c < 3; ++c) {
		for (int v = 0; v < 32; ++v) lut[c][v] = (v * (32 - a) + target[c] * a) >> 5;
	}
	Recolor(x, y, src, src_rect, lut, 256, Alpha32(opacity.Value()));
}

void Bitmap::HueChangeBlit(int x, int y, Bitmap const& src, Rect const& src_rect, double hue_) {
	Rect r = src_rect;
	if (!ClipCopy(x, y, r, src)) return;

	int hue = int(float(hue_) * (256.0f / 60.0f));
	hue = Mod(hue, 0x600);

	// Sprites have long runs of one color: remember the last conversion
	uint16_t last_in = 0, last_out = 0;
	uint16_t tmp[kChunk], buf[kChunk];
	for (int j = 0; j < r.height; ++j) {
		for (int i = 0; i < r.width; i += kChunk) {
			const int n = std::min(kChunk, r.width - i);
			const uint16_t* in = src.Row(r.x + i, r.y + j, n, tmp);
			for (int k = 0; k < n; ++k) {
				if (in[k] != last_in) {
					last_in = in[k];
					last_out = 0;
					if (last_in & Blit::kOpaque) {
						const Color c = Unpack(last_in);
						uint8_t red = c.red, green = c.green, blue = c.blue;
						RGB_adjust_HSL(red, green, blue, hue);
						last_out = Blit::Pack(red, green, blue);
					}
				}
				buf[k] = last_out;
			}
			Emit(x + i, y + j, buf, n, { Blit::kAlphaMax, false });
		}
	}
}

void Bitmap::Flip(bool horizontal, bool vertical) {
	if (!data || store != Store::RGB15) return;

	auto row = [&](int y) { return reinterpret_cast<uint16_t*>(data + y * pitch_); };
	if (horizontal) {
		for (int y = 0; y < h_; ++y) std::reverse(row(y), row(y) + w_);
	}
	if (vertical) {
		for (int y = 0; y < h_ / 2; ++y) std::swap_ranges(row(y), row(y) + w_, row(h_ - 1 - y));
	}
}

// Masked blits (window cursors and text)

void Bitmap::MaskedBlit(Rect const& dst_rect, Bitmap const& mask, int mx, int my, Color const& color) {
	const int alpha = Alpha32(color.alpha);
	Rect r(mx, my, dst_rect.width, dst_rect.height);
	int x = dst_rect.x, y = dst_rect.y;
	if (!alpha || !ClipCopy(x, y, r, mask)) return;

	const uint16_t c = Pack(color);
	uint16_t tmp[kChunk], buf[kChunk];
	for (int j = 0; j < r.height; ++j) {
		for (int i = 0; i < r.width; i += kChunk) {
			const int n = std::min(kChunk, r.width - i);
			const uint16_t* m = mask.Row(r.x + i, r.y + j, n, tmp);
			for (int k = 0; k < n; ++k) buf[k] = (m[k] & Blit::kOpaque) ? c : 0;
			Emit(x + i, y + j, buf, n, { alpha, false });
		}
	}
}

void Bitmap::MaskedBlit(Rect const& dst_rect, Bitmap const& mask, int mx, int my, Bitmap const& src, int sx, int sy) {
	Rect r(mx, my, dst_rect.width, dst_rect.height);
	int x = dst_rect.x, y = dst_rect.y;
	if (!src.data || !ClipCopy(x, y, r, mask)) return;

	// Offset from mask coordinates to source coordinates
	const int ox = sx - mx, oy = sy - my;
	uint16_t mtmp[kChunk], stmp[kChunk], buf[kChunk];
	for (int j = 0; j < r.height; ++j) {
		const int v = r.y + j + oy;
		if (v < 0 || v >= src.h_) continue;
		const int first = std::max(0, -(r.x + ox));
		const int end = std::min((int)r.width, src.w_ - (r.x + ox));
		for (int i = first; i < end; i += kChunk) {
			const int n = std::min(kChunk, end - i);
			const uint16_t* m = mask.Row(r.x + i, r.y + j, n, mtmp);
			const uint16_t* s = src.Row(r.x + i + ox, v, n, stmp);
			for (int k = 0; k < n; ++k) buf[k] = (m[k] & Blit::kOpaque) ? s[k] : 0;
			Emit(x + i, y + j, buf, n, { Blit::kAlphaMax, false });
		}
	}
}

// Text

Point Bitmap::TextDraw(Rect const& rect, int color, std::string_view text, Text::Alignment align) {
	int x = rect.x;
	if (align != Text::AlignLeft) {
		auto f = font ? font : Font::Default();
		const int space = rect.width - Text::GetSize(*f, text).width;
		x += align == Text::AlignCenter ? space / 2 : space;
	}
	return TextDraw(x, rect.y, color, text);
}

Point Bitmap::TextDraw(int x, int y, int color, std::string_view text, Text::Alignment align) {
	auto f = font ? font : Font::Default();
	auto system = Cache::SystemOrBlack();
	return Text::Draw(*this, x, y, *f, *system, color, text, align);
}

Point Bitmap::TextDraw(Rect const& rect, Color color, std::string_view text, Text::Alignment align) {
	int x = rect.x;
	if (align != Text::AlignLeft) {
		auto f = font ? font : Font::Default();
		const int space = rect.width - Text::GetSize(*f, text).width;
		x += align == Text::AlignCenter ? space / 2 : space;
	}
	return TextDraw(x, rect.y, color, text);
}

Point Bitmap::TextDraw(int x, int y, Color color, std::string_view text) {
	auto f = font ? font : Font::Default();
	return Text::Draw(*this, x, y, *f, color, text);
}

#endif // __NDS__
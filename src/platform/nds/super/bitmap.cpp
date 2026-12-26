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

// Headers
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <iostream>
#include <unordered_map>

#include "utils.h"
#include "cache.h"
#include "bitmap.hpp"
#include "filefinder.h"
#include "options.h"
#include <lcf/data.h>
#include "output.h"
#include "image_xyz.h"
#include "image_bmp.h"
#include "image_png.h"
#include "font.h"
#include "output.h"
#include "util_macro.h"
#include "bitmap_hslrgb.h"
#include <iostream>

#ifdef __NDS__
#include "../heap.hpp"
#endif

namespace {
	inline uint8_t Mul(int a, int b) {
		int t = a * b + 128;
		return static_cast<uint8_t>((t + (t >> 8)) >> 8);
	}

	inline int Div255(int v) {
		return (std::clamp(v, 0, 255 * 255) + 127) / 255;
	}

	inline int64_t Fixed(double v) {
		return std::llround(v * 65536.0);
	}

	Affine Scale(double sx, double sy) {
		return { sx, 0, 0, 0, sy, 0 };
	}

	Affine Translation(double x, double y) {
		return { 1, 0, x, 0, 1, y };
	}

	Affine Rotation(double a) {
		return { std::cos(a), -std::sin(a), 0, std::sin(a), std::cos(a), 0 };
	}

	/** Matrix product: b is applied first, then a */
	Affine operator*(Affine const& a, Affine const& b) {
		return {
			a.xx * b.xx + a.xy * b.yx, a.xx * b.xy + a.xy * b.yy, a.xx * b.x0 + a.xy * b.y0 + a.x0,
			a.yx * b.xx + a.yy * b.yx, a.yx * b.xy + a.yy * b.yy, a.yx * b.x0 + a.yy * b.y0 + a.y0
		};
	}
}

/** Where the pixels come from: a window of a bitmap, or a solid color */
struct Bitmap::Source {
	Bitmap const* img = nullptr;
	Px solid = {0, 0, 0, 0};
	int x0 = 0, y0 = 0, w = 0, h = 0;
	bool repeat = false;
	Affine m;

	Source(Bitmap const& b) : img(&b), w(b.width()), h(b.height()) {}
	Source(Bitmap const& b, Rect const& r) : img(&b), x0(r.x), y0(r.y), w(r.width), h(r.height) {}
	Source(Px color) : solid(color) {}

	Px At(int u, int v) const {
		if (!img) return solid;
		if (repeat && w > 0 && h > 0) {
			u %= w; if (u < 0) u += w;
			v %= h; if (v < 0) v += h;
		}
		if (u < 0 || v < 0 || u >= w || v >= h) return {0, 0, 0, 0};
		u += x0;
		v += y0;
		if (u < 0 || v < 0 || u >= img->width() || v >= img->height()) return {0, 0, 0, 0};
		return img->Load(u, v);
	}
};

/** Opacity (uniform or split) or alpha channel of a bitmap */
struct Bitmap::Mask {
	Bitmap const* img = nullptr;
	int x = 0, y = 0;
	Opacity const* opacity = nullptr;
	int height = 0;

	Mask() = default;
	Mask(Bitmap const& b, int x, int y) : img(&b), x(x), y(y) {}
	Mask(Opacity const& o, Rect const& src_rect) : opacity(o.IsOpaque() ? nullptr : &o), height(src_rect.height) {}

	bool Active() const { return img || opacity; }

	/** i, j: offset in the operation. ly: y position inside the source rect */
	int At(int i, int j, double ly) const {
		if (img) {
			int u = x + i, v = y + j;
			if (u < 0 || v < 0 || u >= img->width() || v >= img->height()) return 0;
			return img->Load(u, v).a;
		}
		if (!opacity->IsSplit()) return opacity->Value();
		double v = ly + opacity->split;
		if (v < 0 || v >= 2 * height) return 0;
		return (v < height ? opacity->top : opacity->bottom) & 0xFF;
	}
};

Bitmap::Px Bitmap::Load(int x, int y) const {
	const uint8_t* p = data + y * pitch_ + x * format.bytes;
	if (format.bytes == 1) {
		uint8_t v = *p ? 255 : 0;
		return {v, v, v, v};
	}
	uint32_t c;
	std::memcpy(&c, p, 4);
	return {
		uint8_t(c >> format.r.shift), uint8_t(c >> format.g.shift), uint8_t(c >> format.b.shift),
		format.alpha_type == PF::NoAlpha ? uint8_t(255) : uint8_t(c >> format.a.shift)
	};
}

void Bitmap::Store(int x, int y, Px px) {
	uint8_t* p = data + y * pitch_ + x * format.bytes;
	if (format.bytes == 1) {
		*p = px.a;
		return;
	}
	uint32_t c = (uint32_t(px.r) << format.r.shift) | (uint32_t(px.g) << format.g.shift)
		| (uint32_t(px.b) << format.b.shift);
	if (format.alpha_type != PF::NoAlpha) {
		c |= uint32_t(px.a) << format.a.shift;
	} else {
		// Keep the unused byte at 0xFF: the display backend or ToneBlit may read it as alpha
		c |= ~((0xFFu << format.r.shift) | (0xFFu << format.g.shift) | (0xFFu << format.b.shift));
	}
	std::memcpy(p, &c, 4);
}

Bitmap::Px Bitmap::Blend(BlendMode mode, Px s, Px d) {
	const int sa = s.a, da = d.a;

	// Porter-Duff operators: result = s * fs + d * fd
	auto porter = [&](int fs, int fd) {
		auto f = [&](int sc, int dc) { return uint8_t(std::min(255, Mul(sc, fs) + Mul(dc, fd))); };
		return Px{ f(s.r, d.r), f(s.g, d.g), f(s.b, d.b), f(s.a, d.a) };
	};

	switch (mode) {
		case BlendMode::NormalWithoutAlpha: return s;
		case BlendMode::Default:
		case BlendMode::Normal: return porter(255, 255 - sa);
		case BlendMode::XOR: return porter(255 - da, 255 - sa);
		case BlendMode::Additive: return porter(255, 255);
		case BlendMode::Saturate:
			return porter(sa > 255 - da ? (255 - da) * 255 / sa : 255, 255);
		default: break;
	}

	// Separable PDF blend modes on premultiplied values
	auto channel = [&](int sc, int dc) {
		const int full = sa * da;
		int b = 0;
		switch (mode) {
			case BlendMode::Multiply: b = sc * dc; break;
			case BlendMode::Overlay:
				b = 2 * dc < da ? 2 * sc * dc : full - 2 * (da - dc) * (sa - sc); break;
			case BlendMode::HardLight:
				b = 2 * sc < sa ? 2 * sc * dc : full - 2 * (da - dc) * (sa - sc); break;
			case BlendMode::Darken: b = std::min(sc * da, dc * sa); break;
			case BlendMode::Lighten: b = std::max(sc * da, dc * sa); break;
			case BlendMode::Difference: b = std::abs(sc * da - dc * sa); break;
			case BlendMode::Exclusion: b = sc * da + dc * sa - 2 * sc * dc; break;
			case BlendMode::ColorDodge:
				if (dc != 0) b = sc >= sa ? full : std::min(full, sa * sa * dc / (sa - sc));
				break;
			case BlendMode::ColorBurn:
				if (dc >= da) b = full;
				else if (sc != 0) b = full - std::min(full, sa * sa * (da - dc) / sc);
				break;
			case BlendMode::SoftLight: {
				if (da == 0) break;
				const float m = float(dc) / da;
				const int k = 2 * sc - sa;
				float r = dc * sa;
				if (k <= 0) r += k * dc * (1 - m);
				else if (4 * dc <= da) r += k * dc * ((16 * m - 12) * m + 3);
				else r += k * da * (std::sqrt(m) - m);
				b = int(r);
				break;
			}
			default: break;
		}
		return uint8_t(Div255((255 - sa) * dc + (255 - da) * sc + b));
	};

	return { channel(s.r, d.r), channel(s.g, d.g), channel(s.b, d.b), uint8_t(sa + da - Mul(sa, da)) };
}

void Bitmap::Composite(BlendMode mode, Source const& src, Mask const& mask,
		int sx, int sy, int dx, int dy, int w, int h) {
	// Clip to the destination
	const int i0 = std::max(0, clip.x - dx);
	const int j0 = std::max(0, clip.y - dy);
	const int i1 = std::min(w, clip.x + clip.width - dx);
	const int j1 = std::min(h, clip.y + clip.height - dy);
	if (!data || i0 >= i1 || j0 >= j1) {
		return;
	}

	const Affine& m = src.m;
	const bool identity = m.xx == 1 && m.yy == 1 && m.xy == 0 && m.yx == 0 && m.x0 == 0 && m.y0 == 0;

	// Fast path: plain row copy
	Bitmap const* s = src.img;
	if (mode == BlendMode::NormalWithoutAlpha && !mask.Active() && identity && !src.repeat && s && s->data
			&& s->format.code_alpha() == format.code_alpha()) {
		const int u = sx + i0, v = sy + j0, cw = i1 - i0, ch = j1 - j0;
		const int au = src.x0 + u, av = src.y0 + v;
		if (u >= 0 && v >= 0 && u + cw <= src.w && v + ch <= src.h
				&& au >= 0 && av >= 0 && au + cw <= s->width() && av + ch <= s->height()) {
			for (int j = 0; j < ch; ++j) {
				std::memmove(data + (dy + j0 + j) * pitch_ + (dx + i0) * format.bytes,
					s->data + (av + j) * s->pitch_ + au * format.bytes, cw * format.bytes);
			}
			return;
		}
	}

	// Nearest neighbour sampling at pixel centers, 16.16 fixed point
	const int64_t xx = Fixed(m.xx), yx = Fixed(m.yx);
	for (int j = j0; j < j1; ++j) {
		const double px = sx + i0 + 0.5, py = sy + j + 0.5;
		int64_t u = Fixed(m.xx * px + m.xy * py + m.x0);
		int64_t v = Fixed(m.yx * px + m.yy * py + m.y0);
		for (int i = i0; i < i1; ++i, u += xx, v += yx) {
			Px p = src.At(int((u - 1) >> 16), int((v - 1) >> 16));
			if (mask.Active()) {
				// Split opacity follows the source y coordinate (relative to the source rect)
				const double ly = m.yy < 0 ? j + 0.5 : m.yx * (i + 0.5) + m.yy * (j + 0.5);
				const int a = mask.At(i, j, ly);
				p = { Mul(p.r, a), Mul(p.g, a), Mul(p.b, a), Mul(p.a, a) };
			}

			const int ox = dx + i, oy = dy + j;
			if (mode == BlendMode::NormalWithoutAlpha) {
				Store(ox, oy, p);
			} else if (mode == BlendMode::Normal) {
				if (p.a == 255) Store(ox, oy, p);
				else if (p.a | p.r | p.g | p.b) Store(ox, oy, Blend(mode, p, Load(ox, oy)));
			} else {
				Store(ox, oy, Blend(mode, p, Load(ox, oy)));
			}
		}
	}
}

BitmapRef Bitmap::Create(int width, int height, const Color& color) {
	BitmapRef surface = Bitmap::Create(width, height, true);
	surface->Fill(color);
	return surface;
}

BitmapRef Bitmap::Create(Filesystem_Stream::InputStream stream, bool transparent, uint32_t flags) {
	BitmapRef bmp = std::make_shared<Bitmap>(std::move(stream), transparent, flags);

	if (!bmp->pixels()) {
		return BitmapRef();
	}

	return bmp;
}

BitmapRef Bitmap::Create(const uint8_t* data, unsigned bytes, bool transparent, uint32_t flags) {
	BitmapRef bmp = std::make_shared<Bitmap>(data, bytes, transparent, flags);

	if (!bmp->pixels()) {
		return BitmapRef();
	}

	return bmp;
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

Bitmap::Bitmap(int width, int height, bool transparent) {
	format = (transparent ? pixel_format : opaque_pixel_format);
	Init(width, height, nullptr);
}

Bitmap::Bitmap(void *pixels, int width, int height, int pitch, const DynamicFormat& _format) {
	format = _format;
	CheckFormat(format);
	Init(width, height, pixels, pitch);
}

Bitmap::Bitmap(Filesystem_Stream::InputStream stream, bool transparent, uint32_t flags) {
	format = (transparent ? pixel_format : opaque_pixel_format);

	if (!stream) {
		Output::Error("Couldn't read image file {}", stream.GetName());
		return;
	}

	ImageOut image_out;

	uint8_t data[4] = {};
	size_t bytes = stream.read(reinterpret_cast<char*>(data),  4).gcount();
	stream.seekg(0, std::ios::ios_base::beg);

	bool img_okay = false;

	if (bytes >= 4 && strncmp((char*)data, "XYZ1", 4) == 0) {
		img_okay = ImageXYZ::Read(stream, transparent, image_out);
	} else if (bytes > 2 && strncmp((char*)data, "BM", 2) == 0) {
		img_okay = ImageBMP::Read(stream, transparent, image_out);
	} else if (bytes >= 4 && strncmp((char*)(data + 1), "PNG", 3) == 0) {
		img_okay = ImagePNG::Read(stream, transparent, image_out);
	} else
		Output::Warning("Unsupported image file {} (Magic: {:02X})", stream.GetName(), *reinterpret_cast<uint32_t*>(data));

	if (!img_okay) {
		free(image_out.pixels);
		return;
	}

	ConvertImage(image_out.width, image_out.height, image_out.pixels, flags);

	CheckPixels(flags);

	original_bpp = image_out.bpp;

	id = ToString(stream.GetName());
}

Bitmap::Bitmap(const uint8_t* data, unsigned bytes, bool transparent, uint32_t flags) {
	format = (transparent ? pixel_format : opaque_pixel_format);

	ImageOut image_out;

	bool img_okay = false;

	if (bytes > 4 && strncmp((char*) data, "XYZ1", 4) == 0)
		img_okay = ImageXYZ::Read(data, bytes, transparent, image_out);
	else if (bytes > 2 && strncmp((char*) data, "BM", 2) == 0)
		img_okay = ImageBMP::Read(data, bytes, transparent, image_out);
	else if (bytes > 4 && strncmp((char*)(data + 1), "PNG", 3) == 0)
		img_okay = ImagePNG::Read((const void*) data, transparent, image_out);
	else
		Output::Warning("Unsupported image (Magic: {:02X})", bytes >= 4 ? *reinterpret_cast<const uint32_t*>(data) : 0);

	if (!img_okay) {
		free(image_out.pixels);
		return;
	}

	ConvertImage(image_out.width, image_out.height, image_out.pixels, flags);

	original_bpp = image_out.bpp;

	CheckPixels(flags);
}

Bitmap::Bitmap(Bitmap const& source, Rect const& src_rect, bool transparent) {
	format = (transparent ? pixel_format : opaque_pixel_format);

	Init(src_rect.width, src_rect.height, nullptr);

	Blit(0, 0, source, src_rect, Opacity::Opaque());
}

bool Bitmap::WritePNG(std::ostream& os) const {
	return WritePNG(os, GetRect());
}

bool Bitmap::WritePNG(std::ostream& os, Rect const& src_rect) const {
	size_t const width = src_rect.width, height = src_rect.height;

	std::vector<uint32_t> data(width * height);

	const bool alpha = GetTransparent();
	for (size_t y = 0; y < height; ++y) {
		auto* out = reinterpret_cast<uint8_t*>(&data[y * width]);
		for (size_t x = 0; x < width; ++x) {
			Px p = Source(*this).At(src_rect.x + x, src_rect.y + y);
			*out++ = p.r;
			*out++ = p.g;
			*out++ = p.b;
			if (alpha) *out++ = p.a;
		}
	}
	return ImagePNG::Write(os, width, height, &data.front(), alpha);
}

size_t Bitmap::GetSize() const {
	if (!data) {
		return 0;
	}

	return pitch() * height();
}

ImageOpacity Bitmap::ComputeImageOpacity() const {
	return ComputeImageOpacity(GetRect());
}

ImageOpacity Bitmap::ComputeImageOpacity(Rect rect) const {
	if (!GetTransparent()) {
		return ImageOpacity::Opaque;
	}

	bool all_opaque = true;
	bool all_transp = true;
	bool alpha_1bit = true;

	rect = GetRect().GetSubRect(rect);

	for (int y = rect.y; y < rect.y + rect.height; ++y) {
		for (int x = rect.x; x < rect.x + rect.width; ++x) {
			const int a = Load(x, y).a;
			bool transp = (a == 0);
			bool opaque = (a == 255);
			all_transp &= transp;
			all_opaque &= opaque;
			alpha_1bit &= (transp | opaque);
		}
	}

	return
		all_transp ? ImageOpacity::Transparent :
		all_opaque ? ImageOpacity::Opaque :
		alpha_1bit ? ImageOpacity::Alpha_1Bit :
		ImageOpacity::Alpha_8Bit;
}

void Bitmap::CheckPixels(uint32_t flags) {
	if (flags & Flag_System) {
		Px p = Source(*this).At(0, 32);
		bg_color = Color(p.r, p.g, p.b, p.a);
		p = Source(*this).At(16, 32);
		sh_color = Color(p.r, p.g, p.b, p.a);
	}

	if (flags & Flag_Chipset) {
		const int h = height() / TILE_SIZE;
		const int w = width() / TILE_SIZE;
		tile_opacity = TileOpacity(w, h);

		for (int ty = 0; ty < h; ++ty) {
			for (int tx = 0; tx < w; ++tx) {
				Rect rect(tx * TILE_SIZE, ty * TILE_SIZE, TILE_SIZE, TILE_SIZE);
				auto op = ComputeImageOpacity(rect);
				tile_opacity.Set(tx, ty, op);
			}
		}
	}

	if (flags & Flag_ReadOnly) {
		read_only = true;

		image_opacity = ComputeImageOpacity();
	}
}

Color Bitmap::GetColorAt(int x, int y) const {
	if (x < 0 || x >= width() || y < 0 || y >= height()) {
		return {};
	}

	const Px p = Load(x, y);
	return Color(p.r, p.g, p.b, p.a);
}

void Bitmap::HueChangeBlit(int x, int y, Bitmap const& src, Rect const& src_rect_, double hue_) {
	Rect dst_rect(x, y, 0, 0), src_rect = src_rect_;

	if (!Rect::AdjustRectangles(src_rect, dst_rect, src.GetRect()))
		return;
	if (!Rect::AdjustRectangles(dst_rect, src_rect, GetRect()))
		return;

	int hue  = (int) (hue_ / 60.0 * 0x100);
	if (hue < 0)
		hue += ((-hue + 0x5FF) / 0x600) * 0x600;
	else if (hue > 0x600)
		hue -= (hue / 0x600) * 0x600;

	// Pixel by pixel, no temporary bitmap
	const Source in(src, src_rect);
	for (int j = 0; j < src_rect.height; ++j) {
		for (int i = 0; i < src_rect.width; ++i) {
			const int ox = dst_rect.x + i, oy = dst_rect.y + j;
			if (ox < clip.x || oy < clip.y || ox >= clip.x + clip.width || oy >= clip.y + clip.height)
				continue;
			Px p = in.At(i, j);
			if (p.a == 0)
				continue;
			RGB_adjust_HSL(p.r, p.g, p.b, hue);
			Store(ox, oy, Blend(BlendMode::Normal, p, Load(ox, oy)));
		}
	}
}

Point Bitmap::TextDraw(Rect const& rect, int color, std::string_view text, Text::Alignment align) {
	switch (align) {
	case Text::AlignLeft:
		return TextDraw(rect.x, rect.y, color, text);
		break;
	case Text::AlignCenter: {
		auto f = font ? font : Font::Default();
		Rect text_rect = Text::GetSize(*f, text);
		int dx = rect.x + (rect.width - text_rect.width) / 2;
		return TextDraw(dx, rect.y, color, text);
		break;
	}
	case Text::AlignRight: {
		auto f = font ? font : Font::Default();
		Rect text_rect = Text::GetSize(*f, text);
		int dx = rect.x + rect.width - text_rect.width;
		return TextDraw(dx, rect.y, color, text);
		break;
	}
	default: assert(false);
	}

	return {};
}

Point Bitmap::TextDraw(int x, int y, int color, std::string_view text, Text::Alignment align) {
	auto f = font ? font : Font::Default();
	auto system = Cache::SystemOrBlack();
	return Text::Draw(*this, x, y, *f, *system, color, text, align);
}

Point Bitmap::TextDraw(Rect const& rect, Color color, std::string_view text, Text::Alignment align) {
	switch (align) {
	case Text::AlignLeft:
		return TextDraw(rect.x, rect.y, color, text);
		break;
	case Text::AlignCenter: {
		auto f = font ? font : Font::Default();
		Rect text_rect = Text::GetSize(*f, text);
		int dx = rect.x + (rect.width - text_rect.width) / 2;
		return TextDraw(dx, rect.y, color, text);
		break;
	}
	case Text::AlignRight: {
		auto f = font ? font : Font::Default();
		Rect text_rect = Text::GetSize(*f, text);
		int dx = rect.x + rect.width - text_rect.width;
		return TextDraw(dx, rect.y, color, text);
		break;
	}
	default: assert(false);
	}

	return {};
}

Point Bitmap::TextDraw(int x, int y, Color color, std::string_view text) {
	auto f = font ? font : Font::Default();
	return Text::Draw(*this, x, y, *f, color, text);
}

Rect Bitmap::TransformRectangle(const Affine& xform, const Rect& rect) {
	double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
	for (int i = 0; i < 4; ++i) {
		const double x = rect.x + (i & 1 ? rect.width : 0);
		const double y = rect.y + (i & 2 ? rect.height : 0);
		const double u = xform.xx * x + xform.xy * y + xform.x0;
		const double v = xform.yx * x + xform.yy * y + xform.y0;
		x1 = i ? std::min(x1, u) : u;
		x2 = i ? std::max(x2, u) : u;
		y1 = i ? std::min(y1, v) : v;
		y2 = i ? std::max(y2, v) : v;
	}
	const int left = std::floor(x1 + 1e-6), top = std::floor(y1 + 1e-6);
	return Rect(left, top, static_cast<int>(std::ceil(x2 - 1e-6)) - left, static_cast<int>(std::ceil(y2 - 1e-6)) - top);
}

void Bitmap::CheckFormat(const DynamicFormat& format) {
	const bool ok = format.bits == 8 || (format.bits == 32 && format.r.bits == 8 && format.g.bits == 8 && format.b.bits == 8);
	if (!ok) {
		Output::Error("Unsupported pixel format ({} bits)", format.bits);
	}
}

DynamicFormat Bitmap::pixel_format;
DynamicFormat Bitmap::opaque_pixel_format;
DynamicFormat Bitmap::image_format;
DynamicFormat Bitmap::opaque_image_format;

void Bitmap::SetFormat(const DynamicFormat& format) {
	CheckFormat(format);
	pixel_format = format;
	opaque_pixel_format = format;
	opaque_pixel_format.alpha_type = PF::NoAlpha;
	image_format = format_R8G8B8A8_a().format();
	opaque_image_format = format_R8G8B8A8_n().format();
}

DynamicFormat Bitmap::ChooseFormat(const DynamicFormat& format) {
	uint32_t amask;
	amask = (format.a.mask == 0)
		? ((~0U >> (32 - format.bits)) ^ (format.r.mask | format.g.mask | format.b.mask))
		: format.a.mask;
	if (amask != 0)
		return DynamicFormat(format.bits,
							 format.r.mask, format.g.mask, format.b.mask,
							 amask, PF::Alpha);
	switch (format.bits) {
		case 16:
			return (format.r.shift > format.b.shift)
				? DynamicFormat(16,5,10,5,5,5,0,1,15,PF::Alpha)
				: DynamicFormat(16,5,0,5,5,5,10,1,15,PF::Alpha);
		case 24:
			return (format.r.shift > format.b.shift)
				? DynamicFormat(32,8,16,8,8,8,0,8,24,PF::Alpha)
				: DynamicFormat(32,8,0,8,8,8,16,8,24,PF::Alpha);
		default:
			return format_B8G8R8A8_a().format();
	}
}

void Bitmap::Init(int width, int height, void* pixels, int pitch) {
	w_ = width;
	h_ = height;
	pitch_ = pitch ? pitch : (width * format.bytes + 3) & ~3;
	clip = Rect(0, 0, width, height);

	if (pixels) {
		data = static_cast<uint8_t*>(pixels);
	} else if (width > 0 && height > 0) {
		owned.reset(static_cast<uint8_t*>(std::calloc(height, pitch_)));
		data = owned.get();
		if (!data) {
			nds::seeHeap();
			Output::Error("Couldn't create {}x{} image.", width, height);
		}
	}
}

/** Converts the loaded RGBA buffer in place and takes ownership of it (no copy) */
void Bitmap::ConvertImage(int width, int height, void*& pixels, uint32_t flags) {
	owned.reset(static_cast<uint8_t*>(pixels));
	pixels = nullptr;
	Init(width, height, owned.get(), width * 4);

	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			const uint8_t* in = data + y * pitch_ + x * 4;
			Px p = { in[0], in[1], in[2], in[3] };
			// Skip alpha calculation for 32x32 system background graphic
			if (!(flags & Flag_SystemBgPreserveColor) || x >= 32 || y >= 32) {
				MultiplyAlpha(p.r, p.g, p.b, p.a);
			}
			Store(x, y, p);
		}
	}
}

void* Bitmap::pixels() {
	return data;
}

void const* Bitmap::pixels() const {
	return data;
}

int Bitmap::bpp() const {
	return format.bytes;
}

int Bitmap::width() const {
	return w_;
}

int Bitmap::height() const {
	return h_;
}

int Bitmap::pitch() const {
	return pitch_;
}

void Bitmap::Blit(int x, int y, Bitmap const& src, Rect const& src_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	if (opacity.IsTransparent()) {
		return;
	}

	Mask mask(opacity, src_rect);

	Composite(src.GetOperator(mask.Active(), blend_mode), src, mask,
		src_rect.x, src_rect.y, x, y, src_rect.width, src_rect.height);
}

void Bitmap::BlitFast(int x, int y, Bitmap const & src, Rect const & src_rect, Opacity const & opacity) {
	if (opacity.IsTransparent()) {
		return;
	}

	Composite(BlendMode::NormalWithoutAlpha, src, Mask(),
		src_rect.x, src_rect.y, x, y, src_rect.width, src_rect.height);
}

void Bitmap::TiledBlit(Rect const& src_rect, Bitmap const& src, Rect const& dst_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	TiledBlit(0, 0, src_rect, src, dst_rect, opacity, blend_mode);
}

void Bitmap::TiledBlit(int ox, int oy, Rect const& src_rect, Bitmap const& src, Rect const& dst_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	if (opacity.IsTransparent() || src_rect.width <= 0 || src_rect.height <= 0) {
		return;
	}

	Source tile(src, src_rect);
	tile.repeat = true;

	Mask mask(opacity, src_rect);

	Composite(src.GetOperator(mask.Active(), blend_mode), tile, mask,
		ox, oy, dst_rect.x, dst_rect.y, dst_rect.width, dst_rect.height);
}

void Bitmap::StretchBlit(Bitmap const&  src, Rect const& src_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	StretchBlit(GetRect(), src, src_rect, opacity, blend_mode);
}

void Bitmap::StretchBlit(Rect const& dst_rect, Bitmap const& src, Rect const& src_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	if (opacity.IsTransparent() || dst_rect.width <= 0 || dst_rect.height <= 0) {
		return;
	}

	double zoom_x = (double)src_rect.width  / dst_rect.width;
	double zoom_y = (double)src_rect.height / dst_rect.height;

	Source in(src);
	in.m = Scale(zoom_x, zoom_y);

	Mask mask(opacity, src_rect);

	Composite(src.GetOperator(mask.Active(), blend_mode), in, mask,
		src_rect.x / zoom_x, src_rect.y / zoom_y,
		dst_rect.x, dst_rect.y, dst_rect.width, dst_rect.height);
}

void Bitmap::WaverBlit(int x, int y, double zoom_x, double zoom_y, Bitmap const& src, Rect const& src_rect, int depth, double phase, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	if (opacity.IsTransparent()) {
		return;
	}

	Source in(src);
	in.m = Scale(1.0 / zoom_x, 1.0 / zoom_y);

	Mask mask(opacity, src_rect);

	int height = static_cast<int>(std::floor(src_rect.height * zoom_y));
	int width  = static_cast<int>(std::floor(src_rect.width * zoom_x));
	const auto xoff = src_rect.x * zoom_x;
	const auto yoff = src_rect.y * zoom_y;
	const auto yclip = y < 0 ? -y : 0;
	const auto yend = std::min(height, this->height() - y);
	for (int i = yclip; i < yend; i++) {
		int dy = y + i;
		// RPG_RT starts the effect from the top of the screen even if the image is clipped. The result
		// is that moving images which cross the top of the screen can appear to go too fast or too slow
		// in RPT_RT. The (i - yclip) is RPG_RT compatible behavior. Just (i) would be more correct.
		const double sy = (i - yclip) * (2 * M_PI) / (32.0 * zoom_y);
		const int offset = 2 * zoom_x * depth * std::sin(phase + sy);

		// Split opacity is relative to the line currently drawn
		Opacity line_opacity = opacity;
		line_opacity.split += static_cast<int>(i / zoom_y);
		Mask line_mask = mask;
		if (mask.Active()) line_mask.opacity = &line_opacity;

		Composite(src.GetOperator(mask.Active(), blend_mode), in, line_mask,
			xoff, yoff + i, x + offset, dy, width, 1);
	}
}

void Bitmap::Fill(const Color &color) {
	const Px p = { uint8_t(color.red * color.alpha >> 8), uint8_t(color.green * color.alpha >> 8),
		uint8_t(color.blue * color.alpha >> 8), color.alpha };

	Composite(BlendMode::NormalWithoutAlpha, p, Mask(), 0, 0, 0, 0, width(), height());
}

void Bitmap::FillRect(Rect const& dst_rect, const Color &color) {
	const Px p = { uint8_t(color.red * color.alpha >> 8), uint8_t(color.green * color.alpha >> 8),
		uint8_t(color.blue * color.alpha >> 8), color.alpha };

	Composite(BlendMode::Normal, p, Mask(), 0, 0,
		dst_rect.x, dst_rect.y, dst_rect.width, dst_rect.height);
}

void Bitmap::Clear() {
	if (!pixels()) {
		// Happens when height or width of bitmap are 0
		return;
	}

	memset(pixels(), '\0', height() * pitch());
}

void Bitmap::SetClipRect(Rect const& rect) {
	clip = rect;
	clip.Adjust(GetRect());
}

void Bitmap::ResetClipRect() {
	clip = GetRect();
}

void Bitmap::ClearRect(Rect const& dst_rect) {
	Composite(BlendMode::NormalWithoutAlpha, Px{0, 0, 0, 0}, Mask(), 0, 0,
		dst_rect.x, dst_rect.y, dst_rect.width, dst_rect.height);
}

// Hard light, computed on the fly (replaces a 64 KiB table)
static inline uint32_t hard_light(int i, int j) {
	int res = i <= 128 ? (2 * i * j) / 255 : 255 - 2 * (255 - i) * (255 - j) / 255;
	return res > 255 ? 255 : res < 0 ? 0 : res;
}

// Saturation Tone Inline: Changes a pixel saturation
static inline void saturation_tone(uint32_t &src_pixel, const int saturation, const int rs, const int gs, const int bs, const int as) {
	// Algorithm from OpenPDN (MIT license)
	// Transformation in Y'CbCr color space
	uint8_t r = (src_pixel >> rs) & 0xFF;
	uint8_t g = (src_pixel >> gs) & 0xFF;
	uint8_t b = (src_pixel >> bs) & 0xFF;
	uint8_t a = (src_pixel >> as) & 0xFF;

	// Y' = 0.299 R' + 0.587 G' + 0.114 B'
	uint8_t lum = (7471 * b + 38470 * g + 19595 * r) >> 16;

	// Scale Cb/Cr by scale factor "sat"
	int red = ((lum * 1024 + (r - lum) * saturation) >> 10);
	red = red > 255 ? 255 : red < 0 ? 0 : red;
	int green = ((lum * 1024 + (g - lum) * saturation) >> 10);
	green = green > 255 ? 255 : green < 0 ? 0 : green;
	int blue = ((lum * 1024 + (b - lum) * saturation) >> 10);
	blue = blue > 255 ? 255 : blue < 0 ? 0 : blue;

	src_pixel = ((uint32_t)red << rs) | ((uint32_t)green << gs) | ((uint32_t)blue << bs) | ((uint32_t)a << as);
}

// Color Tone Inline: Changes color of a pixel by hard light table
static inline void color_tone(uint32_t &src_pixel, const Tone& tone, const int rs, const int gs, const int bs, const int as) {
	src_pixel = ((uint32_t)hard_light(tone.red, (src_pixel >> rs) & 0xFF) << rs)
		| ((uint32_t)hard_light(tone.green, (src_pixel >> gs) & 0xFF) << gs)
		| ((uint32_t)hard_light(tone.blue, (src_pixel >> bs) & 0xFF) << bs)
		| ((uint32_t)((src_pixel >> as) & 0xFF) << as);
}

static inline void color_tone_alpha(uint32_t &src_pixel, const Tone& tone, const int rs, const int gs, const int bs, const int as) {
	uint8_t a = (src_pixel >> as) & 0xFF;
	uint8_t r = ((uint32_t)hard_light(tone.red, (src_pixel >> rs) & 0xFF)) * a / 255;
	uint8_t g = ((uint32_t)hard_light(tone.green, (src_pixel >> gs) & 0xFF)) * a / 255;
	uint8_t b = ((uint32_t)hard_light(tone.blue, (src_pixel >> bs) & 0xFF)) * a / 255;
	src_pixel = ((uint32_t)r << rs) | ((uint32_t)g << gs) | ((uint32_t)b << bs) | ((uint32_t)a << as);
}

void Bitmap::ToneBlit(int x, int y, Bitmap const& src, Rect const& src_rect, const Tone &tone, Opacity const& opacity) {
	if (opacity.IsTransparent()) {
		return;
	}

	// Optimisations based on Opacity:
	// Transparent: Nothing to do
	// Opaque: Alpha check can be skipped
	// 1 Bit: Premultiplied Alpha can be skipped
	// 8 Bit: No optimisations possible

	auto src_opacity = src.GetImageOpacity();

	if (src_opacity == ImageOpacity::Transparent) {
		return;
	}

	if (tone == Tone(128,128,128,128)) {
		if (&src != this) {
			Blit(x, y, src, src_rect, opacity);
		}
		return;
	}

	if (x < 0 || y < 0 || x >= width() || y >= height() || format.bytes != 4) {
		return;
	}

	if (&src != this) {
		Composite(src.GetOperator(), src, Mask(),
			src_rect.x, src_rect.y, x, y, src_rect.width, src_rect.height);
	}

	const int as = pixel_format.a.shift;
	const int rs = pixel_format.r.shift;
	const int gs = pixel_format.g.shift;
	const int bs = pixel_format.b.shift;

	const int limit_height = std::min(src_rect.height, height() - y);
	const int limit_width = std::min(src_rect.width, width() - x);

	const bool apply_sat = tone.gray != 128;
	const bool apply_tone = (tone.red != 128 || tone.green != 128 || tone.blue != 128);
	const int sat = tone.gray > 128 ? 1024 + (tone.gray - 128) * 16 : tone.gray * 8;

	for (int i = 0; i < limit_height; ++i) {
		auto* row = reinterpret_cast<uint32_t*>(data + (y + i) * pitch_) + x;
		for (int j = 0; j < limit_width; ++j) {
			const uint8_t a = (row[j] >> as) & 0xFF;
			if (a == 0 && src_opacity != ImageOpacity::Opaque)
				continue;
			if (apply_sat)
				saturation_tone(row[j], sat, rs, gs, bs, as);
			if (!apply_tone)
				continue;
			if (src_opacity == ImageOpacity::Alpha_8Bit && a != 255)
				color_tone_alpha(row[j], tone, rs, gs, bs, as);
			else
				color_tone(row[j], tone, rs, gs, bs, as);
		}
	}
}

void Bitmap::BlendBlit(int x, int y, Bitmap const& src, Rect const& src_rect, const Color& color, Opacity const& opacity) {
	if (opacity.IsTransparent()) {
		return;
	}

	if (color.alpha == 0) {
		if (&src != this)
			Blit(x, y, src, src_rect, opacity);
		return;
	}

	if (&src != this)
		Composite(src.GetOperator(), src, Mask(),
			src_rect.x, src_rect.y, x, y, src_rect.width, src_rect.height);

	const Px p = { uint8_t(color.red * color.alpha >> 8), uint8_t(color.green * color.alpha >> 8),
		uint8_t(color.blue * color.alpha >> 8), color.alpha };

	Composite(BlendMode::Normal, p, Mask(src, src_rect.x, src_rect.y),
		0, 0, x, y, src_rect.width, src_rect.height);
}

void Bitmap::FlipBlit(int x, int y, Bitmap const& src, Rect const& src_rect, bool horizontal, bool vertical, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	if (opacity.IsTransparent()) {
		return;
	}

	Source in(src);
	auto rect = src_rect;
	if (horizontal) {
		in.m.xx = -1;
		in.m.x0 = src.width();
		rect.x = src.width() - src_rect.x - src_rect.width;
	}
	if (vertical) {
		in.m.yy = -1;
		in.m.y0 = src.height();
		rect.y = src.height() - src_rect.y - src_rect.height;
	}

	Mask mask(opacity, src_rect);

	Composite(src.GetOperator(mask.Active(), blend_mode), in, mask,
		rect.x, rect.y, x, y, rect.width, rect.height);
}

void Bitmap::Flip(bool horizontal, bool vertical) {
	// In place: swaps pixels, no temporary buffer
	const int n = format.bytes;
	if (horizontal) {
		for (int y = 0; y < h_; ++y) {
			uint8_t* l = data + y * pitch_;
			uint8_t* r = l + (w_ - 1) * n;
			for (; l < r; l += n, r -= n) {
				std::swap_ranges(l, l + n, r);
			}
		}
	}
	if (vertical) {
		for (int y = 0; y < h_ / 2; ++y) {
			uint8_t* top = data + y * pitch_;
			std::swap_ranges(top, top + w_ * n, data + (h_ - 1 - y) * pitch_);
		}
	}
}

void Bitmap::MaskedBlit(Rect const& dst_rect, Bitmap const& mask, int mx, int my, Color const& color) {
	const Px p = { color.red, color.green, color.blue, color.alpha };

	Composite(BlendMode::Normal, p, Mask(mask, mx, my), 0, 0,
		dst_rect.x, dst_rect.y, dst_rect.width, dst_rect.height);
}

void Bitmap::MaskedBlit(Rect const& dst_rect, Bitmap const& mask, int mx, int my, Bitmap const& src, int sx, int sy) {
	Composite(BlendMode::Normal, src, Mask(mask, mx, my), sx, sy,
		dst_rect.x, dst_rect.y, dst_rect.width, dst_rect.height);
}

void Bitmap::Blit2x(Rect const& dst_rect, Bitmap const& src, Rect const& src_rect) {
	Source in(src);
	in.m = Scale(0.5, 0.5);

	Composite(BlendMode::NormalWithoutAlpha, in, Mask(), src_rect.x, src_rect.y,
		dst_rect.x, dst_rect.y, dst_rect.width, dst_rect.height);
}

void Bitmap::EffectsBlit(int x, int y, int ox, int oy,
						 Bitmap const& src, Rect const& src_rect,
						 Opacity const& opacity,
						 double zoom_x, double zoom_y, double angle,
						 int waver_depth, double waver_phase, Bitmap::BlendMode blend_mode) {
	if (opacity.IsTransparent()) {
		return;
	}

	bool rotate = angle != 0.0;
	bool scale = zoom_x != 1.0 || zoom_y != 1.0;
	bool waver = waver_depth != 0;

	if (waver) {
		WaverBlit(x - ox * zoom_x, y - oy * zoom_y, zoom_x, zoom_y, src, src_rect,
				  waver_depth, waver_phase, opacity, blend_mode);
	}
	else if (rotate) {
		RotateZoomOpacityBlit(x, y, ox, oy, src, src_rect, angle, zoom_x, zoom_y, opacity, blend_mode);
	}
	else if (scale) {
		ZoomOpacityBlit(x, y, ox, oy, src, src_rect, zoom_x, zoom_y, opacity, blend_mode);
	}
	else {
		Blit(x - ox, y - oy, src, src_rect, opacity, blend_mode);
	}
}

void Bitmap::RotateZoomOpacityBlit(int x, int y, int ox, int oy,
		Bitmap const& src, Rect const& src_rect,
		double angle, double zoom_x, double zoom_y, Opacity const& opacity, Bitmap::BlendMode blend_mode)
{
	if (opacity.IsTransparent()) {
		return;
	}

	Affine fwd = Translation(x, y) * Rotation(angle) * Scale(zoom_x, zoom_y) * Translation(-ox, -oy);

	Rect dst_rect = TransformRectangle(fwd, Rect{0, 0, src_rect.width, src_rect.height});
	dst_rect.Adjust(GetRect());
	const double det = fwd.xx * fwd.yy - fwd.xy * fwd.yx;
	if (dst_rect.IsEmpty() || det == 0)
		return;

	Source in(src, src_rect);
	in.m = { fwd.yy / det, -fwd.xy / det, 0, -fwd.yx / det, fwd.xx / det, 0 };
	in.m.x0 = -(in.m.xx * fwd.x0 + in.m.xy * fwd.y0);
	in.m.y0 = -(in.m.yx * fwd.x0 + in.m.yy * fwd.y0);

	Mask mask(opacity, src_rect);
	// The mask is evaluated from the operation origin: shift it by dst_rect
	Opacity shifted = opacity;
	shifted.split += static_cast<int>(in.m.yx * dst_rect.x + in.m.yy * dst_rect.y + in.m.y0);
	if (mask.Active()) mask.opacity = &shifted;

	// OP_SRC draws a black rectangle around the rotated image making this operator unusable here
	blend_mode = (blend_mode == BlendMode::Default ? BlendMode::Normal : blend_mode);
	Composite(blend_mode, in, mask, dst_rect.x, dst_rect.y,
		dst_rect.x, dst_rect.y, dst_rect.width, dst_rect.height);
}

void Bitmap::ZoomOpacityBlit(int x, int y, int ox, int oy,
							 Bitmap const& src, Rect const& src_rect,
							 double zoom_x, double zoom_y,
							 Opacity const& opacity, Bitmap::BlendMode blend_mode)
{
	if (opacity.IsTransparent()) {
		return;
	}

	Rect dst_rect(
		x - static_cast<int>(std::floor(ox * zoom_x)),
		y - static_cast<int>(std::floor(oy * zoom_y)),
		static_cast<int>(std::floor(src_rect.width * zoom_x)),
		static_cast<int>(std::floor(src_rect.height * zoom_y)));
	StretchBlit(dst_rect, src, src_rect, opacity, blend_mode);
}

Bitmap::BlendMode Bitmap::GetOperator(bool has_mask, Bitmap::BlendMode blend_mode) const {
	if (blend_mode != BlendMode::Default) {
		return blend_mode;
	}

	if (!has_mask && (!GetTransparent() || GetImageOpacity() == ImageOpacity::Opaque)) {
		return BlendMode::NormalWithoutAlpha;
	}

	return BlendMode::Normal;
}

void Bitmap::EdgeMirrorBlit(int x, int y, Bitmap const& src, Rect const& src_rect, bool mirror_x, bool mirror_y, Opacity const& opacity) {
	if (opacity.IsTransparent())
		return;

	Mask mask(opacity, src_rect);

	const auto dst_rect = GetRect();

	auto draw = [&](int x, int y) {
		Composite(src.GetOperator(mask.Active()), src, mask,
			src_rect.x, src_rect.y, x, y, src_rect.width, src_rect.height);
	};

	draw(x, y);

	const bool clone_x = (mirror_x && x + src_rect.width > dst_rect.width);
	const bool clone_y = (mirror_y && y + src_rect.height > dst_rect.height);

	if (clone_x) {
		draw(x - dst_rect.width, y);
	}

	if (clone_y) {
		draw(x, y - dst_rect.height);
	}

	if (clone_x && clone_y) {
		draw(x - dst_rect.width, y - dst_rect.height);
	}
}
/**
 * wyswys
 * 
 * easy-ds-player -- A free and open source project that targets supporting EasyRPG-Player on Nintendo DS.
 * 
 * You may not use this file without specifying that sources from wys-prog, and may refer him.
 * A minimal reference would be Github username (wys-prog), but using his Github page is much more
 * prefered (https://github.com/wys-prog).
 * 
 * This file does not provide you any WARRANTY nor a least a take of RESPONSABILITY, but shall you know what
 * usage you are doing of it ; And if not, you truly are culprit of your deeds!
 * 
 * This file is depending on EasyRPG-Player (https://github.com/EasyRPG/Player), and may not be used in a context
 * that does not accords with Player's usage policies.
 */

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <vector>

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
#include "transform.h"
#include "font.h"
#include "util_macro.h"
#include "bitmap_hslrgb.h"

namespace NinDS::__ninds_ep_impl {

using BlendMode = Bitmap::BlendMode;

inline int Div255(int v) { return (v + 127) / 255; }
inline uint8_t Clamp8(int v) { return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v)); }
inline uint8_t To8(float v) { return Clamp8(static_cast<int>(v * 255.0f + 0.5f)); }
inline Color MakeColor(int r, int g, int b, int a) {
	return Color(Clamp8(r), Clamp8(g), Clamp8(b), Clamp8(a));
}

inline Rect Intersect(const Rect& a, const Rect& b) {
	const int x0 = std::max(a.x, b.x);
	const int y0 = std::max(a.y, b.y);
	const int x1 = std::min(a.x + a.width, b.x + b.width);
	const int y1 = std::min(a.y + a.height, b.y + b.height);
	if (x1 <= x0 || y1 <= y0) {
		return Rect(0, 0, 0, 0);
	}
	return Rect(x0, y0, x1 - x0, y1 - y0);
}

inline Color ScaleColor(const Color& c, int m) {
	return MakeColor(Div255(c.red * m), Div255(c.green * m), Div255(c.blue * m), Div255(c.alpha * m));
}

inline Color OverPixel(const Color& s, const Color& d) {
	const int ia = 255 - s.alpha;
	return MakeColor(s.red + Div255(d.red * ia),
					 s.green + Div255(d.green * ia),
					 s.blue + Div255(d.blue * ia),
					 s.alpha + Div255(d.alpha * ia));
}

inline Color PremultiplyColor(const Color& c) {
	return MakeColor(Div255(c.red * c.alpha), Div255(c.green * c.alpha), Div255(c.blue * c.alpha), c.alpha);
}

inline int OpacityAt(const Opacity& o, int rel_y) {
	int v = o.IsSplit() ? (rel_y < o.split ? o.top : o.bottom) : o.Value();
	return v < 0 ? 0 : (v > 255 ? 255 : v);
}

inline Color WithOpacity(const Color& s, const Opacity& o, bool use_mask, int rel_y) {
	if (!use_mask) {
		return s;
	}
	const int m = OpacityAt(o, rel_y);
	return m >= 255 ? s : ScaleColor(s, m);
}

inline float HardLightF(float cb, float cs) {
	return cs <= 0.5f ? cb * 2.0f * cs : cb + (2.0f * cs - 1.0f) - cb * (2.0f * cs - 1.0f);
}

inline float SoftLightF(float cb, float cs) {
	if (cs <= 0.5f) {
		return cb - (1.0f - 2.0f * cs) * cb * (1.0f - cb);
	}
	const float d = cb <= 0.25f ? ((16.0f * cb - 12.0f) * cb + 4.0f) * cb : std::sqrt(cb);
	return cb + (2.0f * cs - 1.0f) * (d - cb);
}

inline float BlendChannel(BlendMode mode, float cs, float cb) {
	switch (mode) {
		case BlendMode::Multiply:   return cs * cb;
		case BlendMode::Overlay:    return HardLightF(cs, cb); // hard light with swapped args
		case BlendMode::Darken:     return std::min(cs, cb);
		case BlendMode::Lighten:    return std::max(cs, cb);
		case BlendMode::ColorDodge:
			if (cb <= 0.0f) return 0.0f;
			if (cs >= 1.0f) return 1.0f;
			return std::min(1.0f, cb / (1.0f - cs));
		case BlendMode::ColorBurn:
			if (cb >= 1.0f) return 1.0f;
			if (cs <= 0.0f) return 0.0f;
			return 1.0f - std::min(1.0f, (1.0f - cb) / cs);
		case BlendMode::Difference: return std::fabs(cb - cs);
		case BlendMode::Exclusion:  return cb + cs - 2.0f * cb * cs;
		case BlendMode::SoftLight:  return SoftLightF(cb, cs);
		case BlendMode::HardLight:  return HardLightF(cb, cs);
		default:                    return cs;
	}
}

Color SeparableBlend(const Color& s, const Color& d, BlendMode mode) {
	if (s.alpha == 0) {
		return d;
	}
	const float sa = s.alpha / 255.0f;
	const float da = d.alpha / 255.0f;
	const float sp[3] = { s.red / 255.0f, s.green / 255.0f, s.blue / 255.0f };
	const float dp[3] = { d.red / 255.0f, d.green / 255.0f, d.blue / 255.0f };
	float out[3];
	for (int i = 0; i < 3; ++i) {
		const float cs = std::min(1.0f, sp[i] / sa);
		const float cb = da > 0.0f ? std::min(1.0f, dp[i] / da) : 0.0f;
		const float B = BlendChannel(mode, cs, cb);
		out[i] = (1.0f - da) * sp[i] + (1.0f - sa) * dp[i] + sa * da * B;
	}
	return Color(To8(out[0]), To8(out[1]), To8(out[2]), To8(sa + da - sa * da));
}

Color BlendPixel(const Color& s, const Color& d, BlendMode mode) {
	switch (mode) {
		case BlendMode::Default:
		case BlendMode::Normal:
			return OverPixel(s, d);
		case BlendMode::NormalWithoutAlpha:
			return s;
		case BlendMode::XOR: {
			const int isa = 255 - s.alpha;
			const int ida = 255 - d.alpha;
			return MakeColor(Div255(s.red * ida + d.red * isa),
							 Div255(s.green * ida + d.green * isa),
							 Div255(s.blue * ida + d.blue * isa),
							 Div255(s.alpha * ida + d.alpha * isa));
		}
		case BlendMode::Additive:
			return MakeColor(s.red + d.red, s.green + d.green, s.blue + d.blue, s.alpha + d.alpha);
		case BlendMode::Saturate: {
			const int ida = 255 - d.alpha;
			int f = 255;
			if (s.alpha > ida) {
				f = ida * 255 / s.alpha;
			}
			return MakeColor(d.red + Div255(s.red * f), d.green + Div255(s.green * f),
							 d.blue + Div255(s.blue * f), d.alpha + Div255(s.alpha * f));
		}
		default:
			return SeparableBlend(s, d, mode);
	}
}

struct Op {
	BlendMode mode = BlendMode::Normal;
	bool src = false;
};

Op ResolveOp(const Bitmap& src, bool has_mask, BlendMode bm) {
	Op op;
	if (bm != BlendMode::Default) {
		op.src = (bm == BlendMode::NormalWithoutAlpha);
		op.mode = bm;
		return op;
	}
	if (!has_mask && (!src.GetTransparent() || src.GetImageOpacity() == ImageOpacity::Opaque)) {
		op.src = true;
		return op;
	}
	op.mode = BlendMode::Normal;
	return op;
}

struct SrcView {
	const Color* base = nullptr;
	int stride = 0;
	int x0 = 0, y0 = 0, w = 0, h = 0;
	bool opaque = false;

	Color Get(int x, int y) const {
		if (x < x0 || y < y0 || x >= x0 + w || y >= y0 + h) {
			return Color();
		}
		Color c = base[static_cast<size_t>(y - y0) * stride + (x - x0)];
		if (opaque) {
			c.alpha = 255;
		}
		return c;
	}
};

SrcView MakeView(const Bitmap& src, const Bitmap& dst, const Rect& want, std::vector<Color>& tmp) {
	SrcView v;
	v.opaque = !src.GetTransparent();
	const Color* px = static_cast<const Color*>(src.pixels());
	if (!px) {
		return v;
	}
	const Rect r = Intersect(src.GetRect(), want);
	if (r.width <= 0 || r.height <= 0) {
		return v;
	}
	v.x0 = r.x; v.y0 = r.y; v.w = r.width; v.h = r.height;
	const int sw = src.width();
	if (&src == &dst) {
		tmp.resize(static_cast<size_t>(r.width) * r.height);
		for (int y = 0; y < r.height; ++y) {
			std::copy_n(px + static_cast<size_t>(r.y + y) * sw + r.x, r.width,
						tmp.begin() + static_cast<size_t>(y) * r.width);
		}
		v.base = tmp.data();
		v.stride = r.width;
	} else {
		v.base = px + static_cast<size_t>(r.y) * sw + r.x;
		v.stride = sw;
	}
	return v;
}

template <class F>
void RunComposite(Bitmap& dst, const Rect& dr, const Op& op, F&& sample) {
	Color* base = static_cast<Color*>(dst.pixels());
	if (!base || dr.width <= 0 || dr.height <= 0) {
		return;
	}
	const int W = dst.width();
	const bool dst_opaque = !dst.GetTransparent();
	const int xend = dr.x + dr.width;
	const int yend = dr.y + dr.height;

	for (int y = dr.y; y < yend; ++y) {
		Color* row = base + static_cast<size_t>(y) * W;
		for (int x = dr.x; x < xend; ++x) {
			const Color s = sample(x, y);
			if (!op.src && s.alpha == 0) {
				continue; // blending nothing leaves the destination untouched
			}
			Color d = row[x];
			if (dst_opaque) {
				d.alpha = 255;
			}
			Color o = op.src ? s : BlendPixel(s, d, op.mode);
			if (dst_opaque) {
				o.alpha = 255;
			}
			row[x] = o;
		}
	}
}

void DirectComposite(Bitmap& dst, int x, int y, const Bitmap& src, const Rect& src_rect,
					 const Opacity& opacity, BlendMode bm, bool flip_h, bool flip_v) {
	if (opacity.IsTransparent() || src_rect.width <= 0 || src_rect.height <= 0) {
		return;
	}
	const bool use_mask = !opacity.IsOpaque();
	const Op op = ResolveOp(src, use_mask, bm);
	const Rect dr = Intersect(Rect(x, y, src_rect.width, src_rect.height), dst.GetRect());
	if (dr.width <= 0 || dr.height <= 0) {
		return;
	}
	std::vector<Color> tmp;
	const SrcView view = MakeView(src, dst, src_rect, tmp);

	RunComposite(dst, dr, op, [&](int X, int Y) {
		const int rx = X - x;
		const int ry = Y - y;
		const int sx = src_rect.x + (flip_h ? src_rect.width - 1 - rx : rx);
		const int sy = src_rect.y + (flip_v ? src_rect.height - 1 - ry : ry);
		return WithOpacity(view.Get(sx, sy), opacity, use_mask, ry);
	});
}

inline void TransformPoint(const Transform& t, double x, double y, double& ox, double& oy) {
	ox = t.matrix[0][0] * x + t.matrix[0][1] * y + t.matrix[0][2];
	oy = t.matrix[1][0] * x + t.matrix[1][1] * y + t.matrix[1][2];
}

inline int HardLightTable(int i, int j) {
	const int res = (i <= 128) ? (2 * i * j) / 255 : 255 - 2 * (255 - i) * (255 - j) / 255;
	return res > 255 ? 255 : (res < 0 ? 0 : res);
}

// Algorithm from OpenPDN (MIT license), transformation in Y'CbCr color space
inline void SaturationTone(Color& c, int saturation) {
	const int lum = (7471 * c.blue + 38470 * c.green + 19595 * c.red) >> 16;
	c.red   = Clamp8((lum * 1024 + (c.red   - lum) * saturation) >> 10);
	c.green = Clamp8((lum * 1024 + (c.green - lum) * saturation) >> 10);
	c.blue  = Clamp8((lum * 1024 + (c.blue  - lum) * saturation) >> 10);
}

inline void ColorTone(Color& c, const Tone& tone) {
	c.red   = static_cast<uint8_t>(HardLightTable(tone.red,   c.red));
	c.green = static_cast<uint8_t>(HardLightTable(tone.green, c.green));
	c.blue  = static_cast<uint8_t>(HardLightTable(tone.blue,  c.blue));
}

inline void ColorToneAlpha(Color& c, const Tone& tone, int a) {
	c.red   = static_cast<uint8_t>(HardLightTable(tone.red,   c.red)   * a / 255);
	c.green = static_cast<uint8_t>(HardLightTable(tone.green, c.green) * a / 255);
	c.blue  = static_cast<uint8_t>(HardLightTable(tone.blue,  c.blue)  * a / 255);
}

void ConvertRGBA(const uint8_t* src, int w, int h, Color* dst, bool transparent) {
	const size_t n = static_cast<size_t>(w) * h;
	for (size_t i = 0; i < n; ++i) {
		const uint8_t r = src[i * 4 + 0];
		const uint8_t g = src[i * 4 + 1];
		const uint8_t b = src[i * 4 + 2];
		const uint8_t a = src[i * 4 + 3];

		dst[i] = Color(static_cast<uint8_t>(r * a / 0xFF),
					   static_cast<uint8_t>(g * a / 0xFF),
					   static_cast<uint8_t>(b * a / 0xFF),
					   transparent ? a : 255);
	}
}

inline uint32_t LoadPixelBits(const uint8_t* p, int bytes) {
	uint32_t v = 0;
	switch (bytes) {
		case 1: v = *p; break;
		case 2: { uint16_t t; std::memcpy(&t, p, 2); v = t; break; }
		case 3: v = static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16); break; // little endian
		default: std::memcpy(&v, p, 4); break;
	}
	return v;
}

}

using namespace NinDS::__ninds_ep_impl;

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
	original_bpp = 0;
	_width = width;
	_height = height;
	_pitch = width * static_cast<int>(sizeof(Color));
	buff.assign(static_cast<size_t>(width) * height, Color());
}

// NOTE: unlike the pixman version this COPIES the external pixels (converted to
// the internal RGBA layout); later writes to this bitmap do not reach `pixels`.
Bitmap::Bitmap(void *pixels, int width, int height, int pitch, const DynamicFormat& _format) {
	format = _format;
	original_bpp = 0;
	_width = width;
	_height = height;
	_pitch = width * static_cast<int>(sizeof(Color));
	buff.assign(static_cast<size_t>(width) * height, Color());

	if (!pixels) {
		return;
	}
	const int bytes = format.bytes;
	if (pitch == 0) {
		pitch = width * bytes;
	}
	const bool has_alpha = (format.alpha_type == PF::Alpha);
	const uint8_t* src = static_cast<const uint8_t*>(pixels);
	for (int y = 0; y < height; ++y) {
		const uint8_t* row = src + static_cast<size_t>(y) * pitch;
		for (int x = 0; x < width; ++x) {
			uint8_t r, g, b, a;
			format.uint32_to_rgba(LoadPixelBits(row + static_cast<size_t>(x) * bytes, bytes),
								  r, g, b, a);
			
									if (!has_alpha) 	a = 255;

			buff[static_cast<size_t>(y) * width + x] = Color(r, g, b, a);;
		}
	}
}

Bitmap::Bitmap(Filesystem_Stream::InputStream stream, bool transparent, uint32_t flags) {
	format = (transparent ? pixel_format : opaque_pixel_format);
	original_bpp = 0;
	_width = _height = _pitch = 0;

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

	_width = image_out.width;
	_height = image_out.height;
	_pitch = _width * static_cast<int>(sizeof(Color));
	buff.assign(static_cast<size_t>(_width) * _height, Color());

	ConvertRGBA(static_cast<const uint8_t*>(image_out.pixels), _width, _height, buff.data(), transparent);
	free(image_out.pixels);

	CheckPixels(flags);

	original_bpp = image_out.bpp;

	id = ToString(stream.GetName());
}

Bitmap::Bitmap(const uint8_t* data, unsigned bytes, bool transparent, uint32_t flags) {
	format = (transparent ? pixel_format : opaque_pixel_format);
	original_bpp = 0;
	_width = _height = _pitch = 0;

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

	_width = image_out.width;
	_height = image_out.height;
	_pitch = _width * static_cast<int>(sizeof(Color));
	buff.assign(static_cast<size_t>(_width) * _height, Color());

	ConvertRGBA(static_cast<const uint8_t*>(image_out.pixels), _width, _height, buff.data(), transparent);
	free(image_out.pixels);

	original_bpp = image_out.bpp;

	CheckPixels(flags);
}

Bitmap::Bitmap(Bitmap const& source, Rect const& src_rect, bool transparent) {
	format = (transparent ? pixel_format : opaque_pixel_format);
	original_bpp = 0;
	_width = src_rect.width;
	_height = src_rect.height;
	_pitch = _width * static_cast<int>(sizeof(Color));
	buff.assign(static_cast<size_t>(_width) * _height, Color());

	Blit(0, 0, source, src_rect, Opacity::Opaque());
}

int Bitmap::GetWidth() const { return _width; }
int Bitmap::GetHeight() const { return _height; }
Rect Bitmap::GetRect() const { return Rect(0, 0, _width, _height); }
bool Bitmap::GetTransparent() const { return format.alpha_type != PF::NoAlpha; }

ImageOpacity Bitmap::GetImageOpacity() const {
	if (!GetTransparent()) {
		return ImageOpacity::Opaque;
	}
	return image_opacity;
}

ImageOpacity Bitmap::GetTileOpacity(int x, int y) const {
	return tile_opacity.Get(x, y);
}

Color Bitmap::GetBackgroundColor() const { return bg_color; }
Color Bitmap::GetShadowColor() const { return sh_color; }
std::string_view Bitmap::GetId() const { return id; }

void Bitmap::SetId(std::string new_id) {
	if (id.empty()) {
		id = std::move(new_id);
	}
}

int Bitmap::GetOriginalBpp() const { return original_bpp; }
FontRef Bitmap::GetFont() const { return font; }
void Bitmap::SetFont(FontRef new_font) { font = std::move(new_font); }

void* Bitmap::pixels() {
	return buff.empty() ? nullptr : static_cast<void*>(buff.data());
}
void const* Bitmap::pixels() const {
	return buff.empty() ? nullptr : static_cast<const void*>(buff.data());
}
int Bitmap::bpp() const { return static_cast<int>(sizeof(Color)); }
int Bitmap::width() const { return _width; }
int Bitmap::height() const { return _height; }
int Bitmap::pitch() const { return _pitch; }

size_t Bitmap::GetSize() const {
	if (buff.empty()) {
		return 0;
	}
	return static_cast<size_t>(_pitch) * _height;
}

Rect Bitmap::ClipRect(const Rect& rect) const {
	return Intersect(rect, GetRect());
}

Color Bitmap::ApplyOpacity(Color color, uint8_t opacity) {
	return ScaleColor(color, opacity);
}

Color Bitmap::AlphaBlend(const Color& src, const Color& dst) {
	return OverPixel(src, dst);
}

Color Bitmap::BlendColors(const Color& src, const Color& dst, BlendMode mode) {
	return BlendPixel(src, dst, mode);
}

Color& Bitmap::GetPixelAt(int x, int y) {
	return buff[static_cast<size_t>(y) * _width + x];
}

const Color& Bitmap::GetPixelAt(int x, int y) const {
	return buff[static_cast<size_t>(y) * _width + x];
}

bool Bitmap::WritePNG(std::ostream& os) const {
	const size_t width = GetWidth(), height = GetHeight();
	const size_t stride = width * 4;

	std::vector<uint32_t> data(width * height);
	uint8_t* out = reinterpret_cast<uint8_t*>(data.data());
	for (size_t y = 0; y < height; ++y) {
		uint8_t* dst = out + y * stride;
		for (size_t x = 0; x < width; ++x) {
			const Color& c = buff[y * width + x];
			*dst++ = c.red;
			*dst++ = c.green;
			*dst++ = c.blue;
		}
	}

	return ImagePNG::Write(os, width, height, data.data());
}

ImageOpacity Bitmap::ComputeImageOpacity() const {
	if (!GetTransparent()) {
		return ImageOpacity::Opaque;
	}

	bool all_opaque = true;
	bool all_transp = true;
	bool alpha_1bit = true;

	for (const Color& c : buff) {
		const bool transp = (c.alpha == 0);
		const bool opaque = (c.alpha == 255);
		all_transp &= transp;
		all_opaque &= opaque;
		alpha_1bit &= (transp | opaque);
	}

	return
		all_transp ? ImageOpacity::Transparent :
		all_opaque ? ImageOpacity::Opaque :
		alpha_1bit ? ImageOpacity::Alpha_1Bit :
		ImageOpacity::Alpha_8Bit;
}

ImageOpacity Bitmap::ComputeImageOpacity(Rect rect) const {
	if (!GetTransparent()) {
		return ImageOpacity::Opaque;
	}

	bool all_opaque = true;
	bool all_transp = true;
	bool alpha_1bit = true;

	rect = Intersect(GetRect(), rect);

	for (int y = rect.y; y < rect.y + rect.height; ++y) {
		const Color* row = buff.data() + static_cast<size_t>(y) * _width;
		for (int x = rect.x; x < rect.x + rect.width; ++x) {
			const bool transp = (row[x].alpha == 0);
			const bool opaque = (row[x].alpha == 255);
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
		bg_color = GetColorAt(0, 32);
		sh_color = GetColorAt(16, 32);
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

	Color color = GetPixelAt(x, y);
	if (!GetTransparent()) {
		color.alpha = 255;
	}
	return color;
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

	Bitmap tmp(src_rect.width, src_rect.height, true);
	tmp.Blit(0, 0, src, src_rect, Opacity::Opaque());

	for (Color& c : tmp.buff) {
		if (c.alpha > 0) {
			uint8_t r, g, b;
			RGB_adjust_HSL(r, g, b, hue);
			c.red = r;
			c.green = g;
			c.blue = b;
		}
	}

	Blit(dst_rect.x, dst_rect.y, tmp, tmp.GetRect(), Opacity::Opaque());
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

Rect Bitmap::TransformRectangle(const Transform& xform, const Rect& rect) {
	const double xs[4] = { double(rect.x), double(rect.x + rect.width), double(rect.x), double(rect.x + rect.width) };
	const double ys[4] = { double(rect.y), double(rect.y), double(rect.y + rect.height), double(rect.y + rect.height) };

	double minx = 0, miny = 0, maxx = 0, maxy = 0;
	for (int i = 0; i < 4; ++i) {
		double ox, oy;
		TransformPoint(xform, xs[i], ys[i], ox, oy);
		if (i == 0) {
			minx = maxx = ox;
			miny = maxy = oy;
		} else {
			minx = std::min(minx, ox); maxx = std::max(maxx, ox);
			miny = std::min(miny, oy); maxy = std::max(maxy, oy);
		}
	}

	const int x1 = static_cast<int>(std::floor(minx));
	const int y1 = static_cast<int>(std::floor(miny));
	const int x2 = static_cast<int>(std::ceil(maxx));
	const int y2 = static_cast<int>(std::ceil(maxy));
	return Rect(x1, y1, x2 - x1, y2 - y1);
}

DynamicFormat Bitmap::pixel_format;
DynamicFormat Bitmap::opaque_pixel_format;
DynamicFormat Bitmap::image_format;
DynamicFormat Bitmap::opaque_image_format;

void Bitmap::SetFormat(const DynamicFormat& format) {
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

void Bitmap::Blit(int x, int y, Bitmap const& src, Rect const& src_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	DirectComposite(*this, x, y, src, src_rect, opacity, blend_mode, false, false);
}

void Bitmap::BlitFast(int x, int y, Bitmap const & src, Rect const & src_rect, Opacity const & opacity) {
	if (opacity.IsTransparent()) {
		return;
	}
	// Straight copy, alpha ignored by the operator choice (same as OP_SRC)
	DirectComposite(*this, x, y, src, src_rect, Opacity::Opaque(), BlendMode::NormalWithoutAlpha, false, false);
}

void Bitmap::TiledBlit(Rect const& src_rect, Bitmap const& src, Rect const& dst_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	TiledBlit(0, 0, src_rect, src, dst_rect, opacity, blend_mode);
}

void Bitmap::TiledBlit(int ox, int oy, Rect const& src_rect, Bitmap const& src, Rect const& dst_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	if (opacity.IsTransparent() || src_rect.width <= 0 || src_rect.height <= 0) {
		return;
	}

	if (ox >= src_rect.width)	ox %= src_rect.width;
	if (oy >= src_rect.height)	oy %= src_rect.height;
	if (ox < 0) ox += src_rect.width  * ((-ox + src_rect.width  - 1) / src_rect.width);
	if (oy < 0) oy += src_rect.height * ((-oy + src_rect.height - 1) / src_rect.height);

	const Rect dr = Intersect(dst_rect, GetRect());
	if (dr.width <= 0 || dr.height <= 0) {
		return;
	}

	const bool use_mask = !opacity.IsOpaque();
	const Op op = ResolveOp(src, use_mask, blend_mode);
	std::vector<Color> tmp;
	const SrcView view = MakeView(src, *this, src_rect, tmp);

	RunComposite(*this, dr, op, [&](int X, int Y) {
		const int ry = Y - dst_rect.y;
		const int sx = (ox + (X - dst_rect.x)) % src_rect.width;
		const int sy = (oy + ry) % src_rect.height;
		return WithOpacity(view.Get(src_rect.x + sx, src_rect.y + sy), opacity, use_mask, ry);
	});
}

void Bitmap::StretchBlit(Bitmap const&  src, Rect const& src_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	StretchBlit(GetRect(), src, src_rect, opacity, blend_mode);
}

void Bitmap::StretchBlit(Rect const& dst_rect, Bitmap const& src, Rect const& src_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	if (opacity.IsTransparent()) {
		return;
	}
	if (dst_rect.width <= 0 || dst_rect.height <= 0 || src_rect.width <= 0 || src_rect.height <= 0) {
		return;
	}

	const Rect dr = Intersect(dst_rect, GetRect());
	if (dr.width <= 0 || dr.height <= 0) {
		return;
	}

	const bool use_mask = !opacity.IsOpaque();
	const Op op = ResolveOp(src, use_mask, blend_mode);
	std::vector<Color> tmp;
	const SrcView view = MakeView(src, *this, src_rect, tmp);

	const int64_t sw = src_rect.width, sh = src_rect.height;
	const int64_t dw = dst_rect.width, dh = dst_rect.height;

	RunComposite(*this, dr, op, [&](int X, int Y) {
		const int rx = static_cast<int>(((2 * int64_t(X - dst_rect.x) + 1) * sw) / (2 * dw));
		const int ry = static_cast<int>(((2 * int64_t(Y - dst_rect.y) + 1) * sh) / (2 * dh));
		return WithOpacity(view.Get(src_rect.x + rx, src_rect.y + ry), opacity, use_mask, ry);
	});
}

void Bitmap::WaverBlit(int x, int y, double zoom_x, double zoom_y, Bitmap const& src, Rect const& src_rect, int depth, double phase, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	if (opacity.IsTransparent()) {
		return;
	}
	if (zoom_x <= 0.0 || zoom_y <= 0.0 || src_rect.width <= 0 || src_rect.height <= 0) {
		return;
	}

	const bool use_mask = !opacity.IsOpaque();
	const Op op = ResolveOp(src, use_mask, blend_mode);
	std::vector<Color> tmp;
	const SrcView view = MakeView(src, *this, src_rect, tmp);

	const int height = static_cast<int>(std::floor(src_rect.height * zoom_y));
	const int width  = static_cast<int>(std::floor(src_rect.width * zoom_x));
	const auto yclip = y < 0 ? -y : 0;
	const auto yend = std::min(height, this->height() - y);
	constexpr double kTwoPi = 6.28318530717958647692;

	for (int i = yclip; i < yend; i++) {
		const int dy = y + i;
		// RPG_RT starts the effect from the top of the screen even if the image is clipped. The result
		// is that moving images which cross the top of the screen can appear to go too fast or too slow
		// in RPT_RT. The (i - yclip) is RPG_RT compatible behavior. Just (i) would be more correct.
		const double sy = (i - yclip) * kTwoPi / (32.0 * zoom_y);
		const int offset = static_cast<int>(2 * zoom_x * depth * std::sin(phase + sy));

		const Rect row = Intersect(Rect(x + offset, dy, width, 1), GetRect());
		if (row.width <= 0) {
			continue;
		}

		int ry = static_cast<int>(std::floor((i + 0.5) / zoom_y));
		ry = std::min(std::max(ry, 0), src_rect.height - 1);

		RunComposite(*this, row, op, [&](int X, int) {
			int rx = static_cast<int>(std::floor((X - (x + offset) + 0.5) / zoom_x));
			rx = std::min(std::max(rx, 0), src_rect.width - 1);
			return WithOpacity(view.Get(src_rect.x + rx, src_rect.y + ry), opacity, use_mask, ry);
		});
	}
}

void Bitmap::FlipBlit(int x, int y, Bitmap const& src, Rect const& src_rect, bool horizontal, bool vertical, Opacity const& opacity, Bitmap::BlendMode blend_mode) {
	DirectComposite(*this, x, y, src, src_rect, opacity, blend_mode, horizontal, vertical);
}

void Bitmap::EdgeMirrorBlit(int x, int y, Bitmap const& src, Rect const& src_rect, bool mirror_x, bool mirror_y, Opacity const& opacity) {
	if (opacity.IsTransparent())
		return;

	const auto dst_rect = GetRect();

	auto draw = [&](int dx, int dy) {
		Blit(dx, dy, src, src_rect, opacity);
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

void Bitmap::Blit2x(Rect const& dst_rect, Bitmap const& src, Rect const& src_rect) {
	const Rect dr = Intersect(dst_rect, GetRect());
	if (dr.width <= 0 || dr.height <= 0) {
		return;
	}

	Op op;
	op.src = true;

	std::vector<Color> tmp;
	const SrcView view = MakeView(src, *this, Rect(0, 0, src.width(), src.height()), tmp);

	// Kept from the original: the source offset is applied in destination space
	// (i.e. halved), so src_rect.x/y are effectively divided by two.
	RunComposite(*this, dr, op, [&](int X, int Y) {
		return view.Get((src_rect.x + (X - dst_rect.x)) / 2, (src_rect.y + (Y - dst_rect.y)) / 2);
	});
}

void Bitmap::RotateZoomOpacityBlit(int x, int y, int ox, int oy,
		Bitmap const& src, Rect const& src_rect,
		double angle, double zoom_x, double zoom_y, Opacity const& opacity, Bitmap::BlendMode blend_mode)
{
	if (opacity.IsTransparent()) {
		return;
	}
	if (zoom_x == 0.0 || zoom_y == 0.0 || src_rect.width <= 0 || src_rect.height <= 0) {
		return;
	}

	// Forward mapping of a source point p:  q = (x,y) + R(angle) * S(zoom) * (p - (ox,oy))
	const double c = std::cos(angle);
	const double s = std::sin(angle);

	const double px[4] = { 0.0, double(src_rect.width), 0.0, double(src_rect.width) };
	const double py[4] = { 0.0, 0.0, double(src_rect.height), double(src_rect.height) };
	double minx = 0, miny = 0, maxx = 0, maxy = 0;
	for (int i = 0; i < 4; ++i) {
		const double dx = (px[i] - ox) * zoom_x;
		const double dy = (py[i] - oy) * zoom_y;
		const double qx = x + c * dx - s * dy;
		const double qy = y + s * dx + c * dy;
		if (i == 0) { minx = maxx = qx; miny = maxy = qy; }
		else {
			minx = std::min(minx, qx); maxx = std::max(maxx, qx);
			miny = std::min(miny, qy); maxy = std::max(maxy, qy);
		}
	}
	const int bx1 = static_cast<int>(std::floor(minx));
	const int by1 = static_cast<int>(std::floor(miny));
	const int bx2 = static_cast<int>(std::ceil(maxx));
	const int by2 = static_cast<int>(std::ceil(maxy));

	const Rect dr = Intersect(Rect(bx1, by1, bx2 - bx1, by2 - by1), GetRect());
	if (dr.width <= 0 || dr.height <= 0) {
		return;
	}

	const bool use_mask = !opacity.IsOpaque();
	// OP_SRC draws a black rectangle around the rotated image making this operator unusable here
	blend_mode = (blend_mode == BlendMode::Default ? BlendMode::Normal : blend_mode);
	const Op op = ResolveOp(src, use_mask, blend_mode);

	std::vector<Color> tmp;
	const SrcView view = MakeView(src, *this, src_rect, tmp);

	RunComposite(*this, dr, op, [&](int X, int Y) {
		const double ex = X + 0.5 - x;
		const double ey = Y + 0.5 - y;
		// inverse: p = o + S^-1 * R^-1 * (q - t)
		const double u = (c * ex + s * ey) / zoom_x + ox;
		const double v = (-s * ex + c * ey) / zoom_y + oy;
		const int sx = static_cast<int>(std::floor(u));
		const int sy = static_cast<int>(std::floor(v));
		if (sx < 0 || sy < 0 || sx >= src_rect.width || sy >= src_rect.height) {
			return Color();
		}
		return WithOpacity(view.Get(src_rect.x + sx, src_rect.y + sy), opacity, use_mask, sy);
	});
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

// ============================================================================
// Masked blits
// ============================================================================
void Bitmap::MaskedBlit(Rect const& dst_rect, Bitmap const& mask, int mx, int my, Color const& color) {
	const Rect dr = Intersect(dst_rect, GetRect());
	if (dr.width <= 0 || dr.height <= 0) {
		return;
	}

	const Color pc = PremultiplyColor(color);
	Op op;
	op.mode = BlendMode::Normal;

	std::vector<Color> tmp;
	const SrcView mview = MakeView(mask, *this, Rect(mx, my, dst_rect.width, dst_rect.height), tmp);

	RunComposite(*this, dr, op, [&](int X, int Y) {
		const int m = mview.Get(mx + (X - dst_rect.x), my + (Y - dst_rect.y)).alpha;
		return m == 0 ? Color() : ScaleColor(pc, m);
	});
}

void Bitmap::MaskedBlit(Rect const& dst_rect, Bitmap const& mask, int mx, int my, Bitmap const& src, int sx, int sy) {
	const Rect dr = Intersect(dst_rect, GetRect());
	if (dr.width <= 0 || dr.height <= 0) {
		return;
	}

	Op op;
	op.mode = BlendMode::Normal;

	std::vector<Color> tmp_m, tmp_s;
	const SrcView mview = MakeView(mask, *this, Rect(mx, my, dst_rect.width, dst_rect.height), tmp_m);
	const SrcView sview = MakeView(src, *this, Rect(sx, sy, dst_rect.width, dst_rect.height), tmp_s);

	RunComposite(*this, dr, op, [&](int X, int Y) {
		const int dx = X - dst_rect.x;
		const int dy = Y - dst_rect.y;
		const int m = mview.Get(mx + dx, my + dy).alpha;
		if (m == 0) {
			return Color();
		}
		const Color s = sview.Get(sx + dx, sy + dy);
		return m == 255 ? s : ScaleColor(s, m);
	});
}

// ============================================================================
// Fills / clears
// ============================================================================
void Bitmap::Fill(const Color &color) {
	if (buff.empty()) {
		return;
	}
	Color pc = PremultiplyColor(color);
	if (!GetTransparent()) {
		pc.alpha = 255;
	}
	std::fill(buff.begin(), buff.end(), pc);
}

void Bitmap::FillRect(Rect const& dst_rect, const Color &color) {
	const Rect dr = Intersect(dst_rect, GetRect());
	if (dr.width <= 0 || dr.height <= 0) {
		return;
	}
	const Color pc = PremultiplyColor(color);
	Op op;
	op.mode = BlendMode::Normal;
	RunComposite(*this, dr, op, [&](int, int) { return pc; });
}

void Bitmap::Clear() {
	if (buff.empty()) {
		// Happens when height or width of bitmap are 0
		return;
	}
	std::fill(buff.begin(), buff.end(), Color());
}

void Bitmap::ClearRect(Rect const& dst_rect) {
	puts("DEBUG");
	const Rect dr = Intersect(dst_rect, GetRect());
	puts("DEBUG2");
	for (int y = dr.y; y < dr.y + dr.height; ++y) {
		Color* row = buff.data() + static_cast<size_t>(y) * _width;
		std::fill(row + dr.x, row + dr.x + dr.width, Color());
	}
}

// ============================================================================
// Flip (in place)
// ============================================================================
void Bitmap::Flip(bool horizontal, bool vertical) {
	if ((!horizontal && !vertical) || buff.empty()) {
		return;
	}
	const int w = _width;
	const int h = _height;

	if (horizontal) {
		for (int y = 0; y < h; ++y) {
			Color* row = buff.data() + static_cast<size_t>(y) * w;
			std::reverse(row, row + w);
		}
	}
	if (vertical) {
		for (int y = 0; y < h / 2; ++y) {
			Color* a = buff.data() + static_cast<size_t>(y) * w;
			Color* b = buff.data() + static_cast<size_t>(h - 1 - y) * w;
			std::swap_ranges(a, a + w, b);
		}
	}
}

// ============================================================================
// Tone / color blend
// ============================================================================
void Bitmap::ToneBlit(int x, int y, Bitmap const& src, Rect const& src_rect, const Tone &tone, Opacity const& opacity) {
	if (opacity.IsTransparent()) {
		return;
	}

	// Optimisations based on Opacity:
	// Transparent: Nothing to do
	// Opaque: Alpha check can be skipped
	// 1 Bit / 8 Bit: handled per pixel by the alpha value

	const auto src_opacity = src.GetImageOpacity();

	if (src_opacity == ImageOpacity::Transparent) {
		return;
	}

	if (tone == Tone(128,128,128,128)) {
		if (&src != this) {
			Blit(x, y, src, src_rect, opacity);
		}
		return;
	}

	// Only needed here, other codepaths are clipped by the compositor
	if (x < 0 || y < 0 || x >= width() || y >= height()) {
		return;
	}

	if (&src != this) {
		Blit(x, y, src, src_rect, Opacity::Opaque());
	}

	const bool apply_sat = tone.gray != 128;
	const bool apply_tone = (tone.red != 128 || tone.green != 128 || tone.blue != 128);
	if (!apply_sat && !apply_tone) {
		return;
	}
	const int sat = tone.gray > 128 ? 1024 + (tone.gray - 128) * 16 : tone.gray * 8;

	const bool dst_opaque = !GetTransparent();
	const bool skip_alpha_check = (src_opacity == ImageOpacity::Opaque) || dst_opaque;

	const int limit_height = std::min(src_rect.height, height() - y);
	const int limit_width = std::min(src_rect.width, width() - x);

	for (int j = 0; j < limit_height; ++j) {
		Color* row = buff.data() + static_cast<size_t>(y + j) * _width + x;
		for (int i = 0; i < limit_width; ++i) {
			Color& p = row[i];
			const int a = skip_alpha_check ? 255 : p.alpha;
			if (a == 0) {
				continue;
			}
			if (apply_sat) {
				SaturationTone(p, sat);
			}
			if (apply_tone) {
				if (a == 255) {
					ColorTone(p, tone);
				} else {
					ColorToneAlpha(p, tone, a);
				}
			}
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

	if (&src != this) {
		Blit(x, y, src, src_rect, Opacity::Opaque());
	}

	if (src_rect.width <= 0 || src_rect.height <= 0) {
		return;
	}

	const Rect dr = Intersect(Rect(x, y, src_rect.width, src_rect.height), GetRect());
	if (dr.width <= 0 || dr.height <= 0) {
		return;
	}

	// Overlay the color through the source's alpha channel.
	const Color pc = PremultiplyColor(color);
	Op op;
	op.mode = BlendMode::Normal;

	std::vector<Color> tmp;
	const SrcView view = MakeView(src, *this, src_rect, tmp);

	RunComposite(*this, dr, op, [&](int X, int Y) {
		const int m = view.Get(src_rect.x + (X - x), src_rect.y + (Y - y)).alpha;
		return m == 0 ? Color() : ScaleColor(pc, m);
	});
}

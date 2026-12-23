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
 * 
 *************************************************************************
 * 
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

#ifndef EP_PIXEL_SURFACE_H
#define EP_PIXEL_SURFACE_H

// Headers
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "opacity.h"
#include "pixel_format.h"
#include "rect.h"
#include "transform.h"

/** A premultiplied pixel with 8 bits per channel. */
struct Argb {
	uint32_t a = 0, r = 0, g = 0, b = 0;
};

enum class CompositeOp {
	Clear, Src, Over, Xor, Add, Saturate,
	Multiply, Overlay, Darken, Lighten, ColorDodge, ColorBurn,
	Difference, Exclusion, SoftLight, HardLight
};

/** A rectangle of pixels in any DynamicFormat, owning or borrowing its memory. */
class PixelSurface {
public:
	PixelSurface() = default;

	/**
	 * @param data existing pixels, or nullptr to allocate zeroed memory
	 * @param pitch bytes per row of data (ignored when allocating)
	 * @param take_ownership free() data on destruction
	 * @return false when allocation failed
	 */
	bool Init(const DynamicFormat& format, int width, int height,
			void* data = nullptr, int pitch = 0, bool take_ownership = false) {
		_format = format;
		_width = std::max(width, 0);
		_height = std::max(height, 0);
		_owned.reset();

		if (data) {
			_data = static_cast<uint8_t*>(data);
			_pitch = pitch;
			if (take_ownership) {
				_owned.reset(_data);
			}
			return true;
		}

		// Rows are aligned to 4 bytes
		_pitch = (_width * _format.bytes + 3) & ~3;
		_data = nullptr;
		if (_width == 0 || _height == 0) {
			return true;
		}
		_owned.reset(static_cast<uint8_t*>(std::calloc(_height, _pitch)));
		_data = _owned.get();
		return _data != nullptr;
	}

	/** @return a surface sharing the pixels of rect. Must not outlive this surface. */
	PixelSurface View(const Rect& rect) const {
		const int x = std::max(rect.x, 0);
		const int y = std::max(rect.y, 0);
		PixelSurface view;
		view._format = _format;
		view._width = std::max(std::min(rect.x + rect.width, _width) - x, 0);
		view._height = std::max(std::min(rect.y + rect.height, _height) - y, 0);
		view._pitch = _pitch;
		view._data = _data ? _data + y * _pitch + x * _format.bytes : nullptr;
		return view;
	}

	uint8_t* data() const { return _data; }
	int width() const { return _width; }
	int height() const { return _height; }
	int pitch() const { return _pitch; }
	const DynamicFormat& format() const { return _format; }

	uint8_t* At(int x, int y) const { return _data + y * _pitch + x * _format.bytes; }

	Argb Load(int x, int y) const {
		const uint8_t* p = At(x, y);
		uint32_t px = 0;

		switch (_format.bytes) {
			case 4:
				std::memcpy(&px, p, 4);
				break;
			case 3:
#ifdef WORDS_BIGENDIAN
				px = (p[0] << 16) | (p[1] << 8) | p[2];
#else
				px = (p[2] << 16) | (p[1] << 8) | p[0];
#endif
				break;
			case 2: {
				uint16_t v;
				std::memcpy(&v, p, 2);
				px = v;
				break;
			}
			default: {
				// 8 bit images are glyph masks: 0 is transparent, anything else opaque white
				const uint32_t v = *p ? 255 : 0;
				return { v, v, v, v };
			}
		}

		const bool alpha = _format.alpha_type == PF::Alpha;
		return {
			alpha ? Expand(px, _format.a) : 255u,
			Expand(px, _format.r),
			Expand(px, _format.g),
			Expand(px, _format.b)
		};
	}

	/** Converts c to the format of this surface. */
	uint32_t Pack(const Argb& c) const {
		const uint32_t a = _format.alpha_type == PF::Alpha ? c.a : 255u;
		return Shrink(a, _format.a) | Shrink(c.r, _format.r) | Shrink(c.g, _format.g) | Shrink(c.b, _format.b);
	}

	void Store(int x, int y, const Argb& c) {
		uint8_t* p = At(x, y);

		switch (_format.bytes) {
			case 4: {
				const uint32_t px = Pack(c);
				std::memcpy(p, &px, 4);
				break;
			}
			case 3: {
				const uint32_t px = Pack(c);
#ifdef WORDS_BIGENDIAN
				p[0] = px >> 16; p[1] = px >> 8; p[2] = px;
#else
				p[0] = px; p[1] = px >> 8; p[2] = px >> 16;
#endif
				break;
			}
			case 2: {
				const uint16_t px = static_cast<uint16_t>(Pack(c));
				std::memcpy(p, &px, 2);
				break;
			}
			default:
				*p = c.a >= 128 ? 1 : 0;
		}
	}

private:
	/** Extracts a channel as 8 bit, replicating the high bits of narrow channels. */
	static uint32_t Expand(uint32_t px, const Component& c) {
		if (c.bits == 8) {
			return (px >> c.shift) & 0xFF;
		}
		if (c.bits == 0) {
			return 0;
		}
		uint32_t v = (px >> c.shift) & ((1u << c.bits) - 1);
		if (c.bits > 8) {
			return v >> (c.bits - 8);
		}
		v <<= 8 - c.bits;
		for (int n = c.bits; n < 8; n *= 2) {
			v |= v >> n;
		}
		return v;
	}

	static uint32_t Shrink(uint32_t v, const Component& c) {
		if (c.bits == 0) {
			return 0;
		}
		if (c.bits > 8) {
			v = (v << (c.bits - 8)) | (v >> (16 - c.bits));
		} else {
			v >>= 8 - c.bits;
		}
		return v << c.shift;
	}

	struct Free {
		void operator()(uint8_t* p) const { std::free(p); }
	};

	std::unique_ptr<uint8_t, Free> _owned;
	uint8_t* _data = nullptr;
	int _width = 0;
	int _height = 0;
	int _pitch = 0;
	DynamicFormat _format;
};

/** Source which returns the same color everywhere. */
struct SolidSource {
	Argb color;
	Argb operator()(int, int) const { return color; }
};

/** Source which reads a surface, optionally transformed or tiled. */
struct SurfaceSource {
	const PixelSurface& surface;
	int x0 = 0;
	int y0 = 0;
	const Transform* xform = nullptr;
	bool repeat = false;

	Argb operator()(int i, int j) const {
		int x = x0 + i;
		int y = y0 + j;
		if (xform) {
			xform->MapPixel(x, y);
		}

		const int w = surface.width();
		const int h = surface.height();
		if (repeat && w > 0 && h > 0) {
			x %= w;
			y %= h;
			if (x < 0) x += w;
			if (y < 0) y += h;
		} else if (x < 0 || y < 0 || x >= w || y >= h) {
			return {};
		}
		return surface.Load(x, y);
	}
};

/** Mask which leaves the source unchanged. */
struct NoMask {
	uint32_t operator()(int, int) const { return 255; }
};

/** Uses the alpha channel of a surface as mask. */
struct SurfaceMask {
	SurfaceSource source;
	uint32_t operator()(int i, int j) const { return source(i, j).a; }
};

/** Constant or split (top/bottom) opacity. */
struct OpacityMask {
	Opacity opacity;
	/** Only used by split opacity: maps into a mask 1 pixel wide and 2 high */
	Transform xform;

	/** @return false when the mask has no effect */
	bool Active() const { return !opacity.IsOpaque(); }

	uint32_t operator()(int i, int j) const {
		if (opacity.IsOpaque()) {
			return 255;
		}
		if (!opacity.IsSplit()) {
			return static_cast<uint32_t>(std::min(opacity.top, 255));
		}
		int x = i;
		int y = j;
		xform.MapPixel(x, y);
		if (x != 0 || y < 0 || y > 1) {
			return 0;
		}
		return (y == 0 ? opacity.top : opacity.bottom) & 0xFF;
	}
};

namespace PixelOps {

/** a * b / 255, rounded */
inline uint32_t Mul(uint32_t a, uint32_t b) {
	const uint32_t t = a * b + 0x80;
	return ((t >> 8) + t) >> 8;
}

/** Porter-Duff operators: s * fs + d * fd */
inline Argb Combine(const Argb& s, uint32_t fs, const Argb& d, uint32_t fd) {
	auto ch = [&](uint32_t sc, uint32_t dc) { return std::min((unsigned)(Mul(sc, fs) + Mul(dc, fd)), (unsigned)255u); };
	return { ch(s.a, d.a), ch(s.r, d.r), ch(s.g, d.g), ch(s.b, d.b) };
}

/** Separable PDF blend modes. All inputs are premultiplied, the result is scaled by 255. */
inline int Mix(CompositeOp op, int s, int sa, int d, int da) {
	switch (op) {
		case CompositeOp::Overlay:
			return 2 * d < da ? 2 * s * d : sa * da - 2 * (da - d) * (sa - s);
		case CompositeOp::HardLight:
			return 2 * s < sa ? 2 * s * d : sa * da - 2 * (da - d) * (sa - s);
		case CompositeOp::Darken:
			return std::min(s * da, d * sa);
		case CompositeOp::Lighten:
			return std::max(s * da, d * sa);
		case CompositeOp::Difference:
			return std::abs(d * sa - s * da);
		case CompositeOp::Exclusion:
			return s * da + d * sa - 2 * d * s;
		default:
			return 0;
	}
}

/** These operators are computed in floating point, including the mask */
inline bool IsFloatOp(CompositeOp op) {
	return op == CompositeOp::Saturate || op == CompositeOp::ColorDodge
		|| op == CompositeOp::ColorBurn || op == CompositeOp::SoftLight;
}

inline float MixFloat(CompositeOp op, float s, float sa, float d, float da) {
	auto is_zero = [](float f) { return -FLT_MIN < f && f < FLT_MIN; };

	switch (op) {
		case CompositeOp::ColorDodge:
			if (is_zero(d)) return 0.0f;
			if (d * sa >= sa * da - s * da || is_zero(sa - s)) return sa * da;
			return sa * sa * d / (sa - s);
		case CompositeOp::ColorBurn:
			if (d >= da) return sa * da;
			if (sa * (da - d) >= s * da || is_zero(s)) return 0.0f;
			return sa * (da - sa * (da - d) / s);
		default: // SoftLight
			if (is_zero(da)) return d * sa;
			if (2 * s <= sa) return d * sa - d * (da - d) * (sa - 2 * s) / da;
			if (4 * d <= da) return d * sa + (2 * s - sa) * d * ((16 * d / da - 12) * d / da + 3);
			return d * sa + (std::sqrt(d * da) - d) * (2 * s - sa);
	}
}

inline Argb BlendFloat(CompositeOp op, const Argb& src, uint32_t mask, const Argb& dst) {
	auto unit = [](uint32_t v) { return v * (1.0f / 255.0f); };
	auto byte = [](float f) {
		f = f > 1.0f ? 1.0f : f < 0.0f ? 0.0f : f;
		uint32_t u = static_cast<uint32_t>(f * 256.0f);
		return u - (u >> 8);
	};

	const float m = unit(mask);
	const float sa = unit(src.a) * m;
	const float da = unit(dst.a);

	// Saturate only adds as much of the source as there is room for
	const float room = (sa > -FLT_MIN && sa < FLT_MIN) ? 1.0f : std::max(0.0f, std::min(1.0f, (1.0f - da) / sa));

	auto ch = [&](uint32_t sc, uint32_t dc) {
		const float s = unit(sc) * m;
		const float d = unit(dc);
		if (op == CompositeOp::Saturate) {
			return byte(s * room + d);
		}
		return byte((1 - sa) * d + (1 - da) * s + MixFloat(op, s, sa, d, da));
	};

	const float a = op == CompositeOp::Saturate ? sa * room + da : da + sa - da * sa;
	return { byte(a), ch(src.r, dst.r), ch(src.g, dst.g), ch(src.b, dst.b) };
}

inline Argb Blend(CompositeOp op, const Argb& s, const Argb& d) {
	switch (op) {
		case CompositeOp::Clear:
			return {};
		case CompositeOp::Src:
			return s;
		case CompositeOp::Over:
			return Combine(s, 255, d, 255 - s.a);
		case CompositeOp::Xor:
			return Combine(s, 255 - d.a, d, 255 - s.a);
		case CompositeOp::Add:
			return Combine(s, 255, d, 255);
		case CompositeOp::Multiply: {
			const Argb o = Combine(s, 255 - d.a, d, 255 - s.a);
			auto ch = [](uint32_t oc, uint32_t sc, uint32_t dc) { return std::min(oc + Mul(sc, dc), (uint32_t)255); };
			return { ch(o.a, s.a, d.a), ch(o.r, s.r, d.r), ch(o.g, s.g, d.g), ch(o.b, s.b, d.b) };
		}
		default: {
			auto ch = [&](uint32_t sc, uint32_t dc) {
				int t = static_cast<int>((255 - d.a) * sc + (255 - s.a) * dc)
					+ Mix(op, sc, s.a, dc, d.a);
				t = std::max(0, std::min(t, 255 * 255)) + 0x80;
				return static_cast<uint32_t>((t + (t >> 8)) >> 8);
			};
			const uint32_t a = s.a * 255 + d.a * 255 - s.a * d.a + 0x80;
			return { (a + (a >> 8)) >> 8, ch(s.r, d.r), ch(s.g, d.g), ch(s.b, d.b) };
		}
	}
}

/**
 * Combines source and mask into the rectangle (x, y, w, h) of dst.
 * The rectangle is clipped to dst. Source and mask are addressed relative to (x, y).
 */
template <typename Source, typename Mask = NoMask>
void Composite(CompositeOp op, PixelSurface& dst, int x, int y, int w, int h,
		const Source& source, const Mask& mask = Mask()) {
	if (!dst.data()) {
		return;
	}

	const int i_end = std::min(w, dst.width() - x);
	const int j_end = std::min(h, dst.height() - y);
	const bool needs_dst = op != CompositeOp::Src && op != CompositeOp::Clear;
	const bool float_op = IsFloatOp(op);

	for (int j = std::max(0, -y); j < j_end; ++j) {
		for (int i = std::max(0, -x); i < i_end; ++i) {
			const uint32_t m = mask(i, j);
			Argb s = source(i, j);
			if (float_op) {
				dst.Store(x + i, y + j, BlendFloat(op, s, m, dst.Load(x + i, y + j)));
				continue;
			}
			if (m != 255) {
				s = { Mul(s.a, m), Mul(s.r, m), Mul(s.g, m), Mul(s.b, m) };
			}

			if (op == CompositeOp::Over) {
				// Shortcuts for the most common cases
				if ((s.a | s.r | s.g | s.b) == 0) continue;
				if (s.a == 255) {
					dst.Store(x + i, y + j, s);
					continue;
				}
			}

			dst.Store(x + i, y + j, Blend(op, s, needs_dst ? dst.Load(x + i, y + j) : Argb()));
		}
	}
}

/**
 * Row wise copy for surfaces with identical pixel layout.
 * @return false when the copy needs a conversion or reads outside of src
 */
inline bool TryCopy(PixelSurface& dst, int x, int y, const PixelSurface& src, Rect rect) {
	const auto& a = src.format();
	const auto& b = dst.format();
	auto same = [](const Component& l, const Component& r) { return l.bits == r.bits && l.shift == r.shift; };

	if (!src.data() || !dst.data() || a.bytes != b.bytes
			|| !same(a.r, b.r) || !same(a.g, b.g) || !same(a.b, b.b) || !same(a.a, b.a)
			|| (a.alpha_type != b.alpha_type && b.alpha_type == PF::Alpha)
			|| rect.x < 0 || rect.y < 0
			|| rect.x + rect.width > src.width() || rect.y + rect.height > src.height()) {
		return false;
	}

	// Clip against the destination
	if (x < 0) { rect.x -= x; rect.width += x; x = 0; }
	if (y < 0) { rect.y -= y; rect.height += y; y = 0; }
	const int w = std::min(rect.width, dst.width() - x);
	const int h = std::min(rect.height, dst.height() - y);

	for (int j = 0; w > 0 && j < h; ++j) {
		std::memmove(dst.At(x, y + j), src.At(rect.x, rect.y + j), w * a.bytes);
	}
	return true;
}

/**
 * Fast path for the most frequent operation: alpha blending between 32 bit
 * surfaces with the same channel order.
 * @return false when the surfaces do not qualify
 */
inline bool TryOver(PixelSurface& dst, int x, int y, const PixelSurface& src, Rect rect) {
	const auto& a = src.format();
	const auto& b = dst.format();
	auto same = [](const Component& l, const Component& r) { return l.bits == 8 && r.bits == 8 && l.shift == r.shift; };

	if (!src.data() || !dst.data() || a.bytes != 4 || b.bytes != 4 || a.alpha_type != PF::Alpha
			|| !same(a.r, b.r) || !same(a.g, b.g) || !same(a.b, b.b) || !same(a.a, b.a)
			|| rect.x < 0 || rect.y < 0
			|| rect.x + rect.width > src.width() || rect.y + rect.height > src.height()) {
		return false;
	}

	// Clip against the destination
	if (x < 0) { rect.x -= x; rect.width += x; x = 0; }
	if (y < 0) { rect.y -= y; rect.height += y; y = 0; }
	const int w = std::min(rect.width, dst.width() - x);
	const int h = std::min(rect.height, dst.height() - y);

	const int ashift = a.a.shift;
	const uint32_t opaque = b.alpha_type == PF::Alpha ? 0 : 0xFFu << ashift;

	// Processes two channels at once
	auto scale = [](uint32_t v, uint32_t f) {
		const uint32_t t = v * f + 0x00800080;
		return ((t + ((t >> 8) & 0x00FF00FF)) >> 8) & 0x00FF00FF;
	};
	auto add = [](uint32_t l, uint32_t r) {
		uint32_t t = l + r;
		t |= 0x01000100 - ((t >> 8) & 0x00FF00FF);
		return t & 0x00FF00FF;
	};

	for (int j = 0; w > 0 && j < h; ++j) {
		const uint8_t* sp = src.At(rect.x, rect.y + j);
		uint8_t* dp = dst.At(x, y + j);

		for (int i = 0; i < w; ++i, sp += 4, dp += 4) {
			uint32_t s, d;
			std::memcpy(&s, sp, 4);
			if (s == 0) continue;

			const uint32_t sa = (s >> ashift) & 0xFF;
			if (sa != 255) {
				std::memcpy(&d, dp, 4);
				const uint32_t rb = add(scale(d & 0x00FF00FF, 255 - sa), s & 0x00FF00FF);
				const uint32_t ag = add(scale((d >> 8) & 0x00FF00FF, 255 - sa), (s >> 8) & 0x00FF00FF);
				s = rb | (ag << 8);
			}
			s |= opaque;
			std::memcpy(dp, &s, 4);
		}
	}
	return true;
}

} // namespace PixelOps

#endif

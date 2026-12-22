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

#ifndef EP_TRANSFORM_H
#define EP_TRANSFORM_H

#include <cmath>

#ifdef __NDS__

// Headers
#include <cmath>
#include <cstdint>

/**
 * 3x3 affine transform in 16.16 fixed point.
 * Rounding matches pixman, so sampling stays pixel exact.
 */
struct Transform {
	static constexpr int32_t One = 1 << 16;

	int32_t m[3][3] = { { One, 0, 0 }, { 0, One, 0 }, { 0, 0, One } };

	static Transform Rotation(double angle) {
		const auto c = static_cast<int32_t>(std::cos(angle) * One);
		const auto s = static_cast<int32_t>(std::sin(angle) * One);
		Transform t;
		t.m[0][0] = c; t.m[0][1] = -s;
		t.m[1][0] = s; t.m[1][1] = c;
		return t;
	}

	static Transform Scale(double sx, double sy) {
		Transform t;
		t.m[0][0] = static_cast<int32_t>(sx * One);
		t.m[1][1] = static_cast<int32_t>(sy * One);
		return t;
	}

	static Transform Scale(int sx, int sy) {
		Transform t;
		t.m[0][0] = sx * One;
		t.m[1][1] = sy * One;
		return t;
	}

	static Transform Translation(int x, int y) {
		Transform t;
		t.m[0][2] = x * One;
		t.m[1][2] = y * One;
		return t;
	}

	Transform& operator*=(const Transform& rhs) {
		Transform out;
		for (int row = 0; row < 3; ++row) {
			for (int col = 0; col < 3; ++col) {
				int64_t v = 0;
				for (int k = 0; k < 3; ++k) {
					v += (static_cast<int64_t>(m[row][k]) * rhs.m[k][col] + 0x8000) >> 16;
				}
				if (v > INT32_MAX) v = INT32_MAX;
				if (v < INT32_MIN) v = INT32_MIN;
				out.m[row][col] = static_cast<int32_t>(v);
			}
		}
		return *this = out;
	}

	/** Inverse of an affine transform. A singular matrix yields a zero matrix. */
	Transform Inverse() const {
		const double a = m[0][0] / 65536.0, b = m[0][1] / 65536.0, c = m[0][2] / 65536.0;
		const double d = m[1][0] / 65536.0, e = m[1][1] / 65536.0, f = m[1][2] / 65536.0;
		const double det = a * e - b * d;

		double inv[2][3] = {};
		if (det != 0.0) {
			const double n = 1.0 / det;
			inv[0][0] = e * n;  inv[0][1] = -b * n; inv[0][2] = (b * f - c * e) * n;
			inv[1][0] = -d * n; inv[1][1] = a * n;  inv[1][2] = (c * d - a * f) * n;
		}

		Transform out;
		for (int row = 0; row < 2; ++row) {
			for (int col = 0; col < 3; ++col) {
				double v = inv[row][col];
				v = v < -32767.0 ? -32767.0 : v > 32767.0 ? 32767.0 : v;
				out.m[row][col] = static_cast<int32_t>(std::floor(v * 65536.0 + 0.5));
			}
		}
		return out;
	}

	/** Transforms a point given in fixed point. */
	void Apply(int64_t& x, int64_t& y) const {
		const int64_t tx = (m[0][0] * x + m[0][1] * y + static_cast<int64_t>(m[0][2]) * One + 0x8000) >> 16;
		const int64_t ty = (m[1][0] * x + m[1][1] * y + static_cast<int64_t>(m[1][2]) * One + 0x8000) >> 16;
		x = tx;
		y = ty;
	}

	/** Maps a pixel to the pixel it samples (nearest neighbour, from the pixel centre). */
	void MapPixel(int& x, int& y) const {
		int64_t fx = static_cast<int64_t>(x) * One + One / 2;
		int64_t fy = static_cast<int64_t>(y) * One + One / 2;
		Apply(fx, fy);
		x = static_cast<int>((fx - 1) >> 16);
		y = static_cast<int>((fy - 1) >> 16);
	}
};


#else

// Headers
#include <pixman.h>

// pixman_transform interface class

struct Transform {
	pixman_transform_t matrix;

	Transform(const pixman_transform_t& m) : matrix(m) {}

	static inline Transform Rotation(double angle) {
		pixman_transform_t rotation;
		pixman_transform_init_rotate(&rotation,
			pixman_double_to_fixed(cos(angle)),
			pixman_double_to_fixed(sin(angle)));
		return rotation;
	}

	static inline Transform Scale(double sx, double sy) {
		pixman_transform_t scale;
		pixman_transform_init_scale(&scale,
			pixman_double_to_fixed(sx),
			pixman_double_to_fixed(sy));
		return scale;
	}

	static inline Transform Scale(int sx, int sy) {
		pixman_transform_t scale;
		pixman_transform_init_scale(&scale,
			pixman_int_to_fixed(sx),
			pixman_int_to_fixed(sy));
		return scale;
	}

	static inline Transform Translation(int x, int y) {
		pixman_transform_t translation;
		pixman_transform_init_translate(&translation,
			pixman_int_to_fixed(x),
			pixman_int_to_fixed(y));
		return translation;
	}

	Transform& operator*=(const Transform& rhs) {
		pixman_transform_multiply(&matrix, &matrix, &rhs.matrix);
		return *this;
	}

	inline Transform Inverse() const {
		pixman_transform_t inverse;
		pixman_transform_invert(&inverse, &matrix);
		return inverse;
	}
};

#endif // __NDS__??
#endif
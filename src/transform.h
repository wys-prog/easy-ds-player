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

// Headers
#include <cmath>

#ifdef __NDS__

using transform_t = float;

struct Transform {
	transform_t m00, m01, m02;
	transform_t m10, m11, m12;

	Transform()
		: m00(1.0), m01(0.0), m02(0.0),
		  m10(0.0), m11(1.0), m12(0.0) {}

	Transform(transform_t a, transform_t b, transform_t c,
	          transform_t d, transform_t e, transform_t f)
		: m00(a), m01(b), m02(c),
		  m10(d), m11(e), m12(f) {}

	static inline Transform Rotation(transform_t angle) {
		const transform_t c = std::cos(angle);
		const transform_t s = std::sin(angle);

		return Transform(
			c, -s, 0.0,
			s,  c, 0.0
		);
	}

	static inline Transform Scale(transform_t sx, transform_t sy) {
		return Transform(
			sx, 0.0, 0.0,
			0.0, sy, 0.0
		);
	}

	static inline Transform Scale(int sx, int sy) {
		return Scale(static_cast<transform_t>(sx),
		             static_cast<transform_t>(sy));
	}

	static inline Transform Translation(int x, int y) {
		return Transform(
			1.0, 0.0, static_cast<transform_t>(x),
			0.0, 1.0, static_cast<transform_t>(y)
		);
	}

	Transform& operator*=(const Transform& rhs) {
		const transform_t a = m00 * rhs.m00 + m01 * rhs.m10;
		const transform_t b = m00 * rhs.m01 + m01 * rhs.m11;
		const transform_t c = m00 * rhs.m02 + m01 * rhs.m12 + m02;

		const transform_t d = m10 * rhs.m00 + m11 * rhs.m10;
		const transform_t e = m10 * rhs.m01 + m11 * rhs.m11;
		const transform_t f = m10 * rhs.m02 + m11 * rhs.m12 + m12;

		m00 = a;
		m01 = b;
		m02 = c;
		m10 = d;
		m11 = e;
		m12 = f;

		return *this;
	}

	inline Transform Inverse() const {
		const transform_t det = m00 * m11 - m01 * m10;

		if (std::abs(det) < 1e-12) {	return {};	}

		const transform_t inv_det = 1.0 / det;

		const transform_t a =  m11 * inv_det;
		const transform_t b = -m01 * inv_det;
		const transform_t d = -m10 * inv_det;
		const transform_t e =  m00 * inv_det;

		const transform_t c = -(a * m02 + b * m12);
		const transform_t f = -(d * m02 + e * m12);

		return Transform(a, b, c, d, e, f);
	}
};

#else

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

#endif

#endif
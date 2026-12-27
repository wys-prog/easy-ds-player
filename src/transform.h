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

#include <nds.h>

using transform_t = float;

struct Transform {
	// | a b tx |
	// | c d ty |
	transform_t a = 1, b = 0, tx = 0;
	transform_t c = 0, d = 1, ty = 0;

	__attribute__((target("arm"))) ITCM_CODE 
	static Transform Scale(transform_t sx, transform_t sy) {
		Transform t;
		t.a = sx;
		t.d = sy;
		return t;
	}

	__attribute__((target("arm"))) ITCM_CODE 
	static Transform Translation(transform_t x, transform_t y) {
		Transform t;
		t.tx = x;
		t.ty = y;
		return t;
	}

	__attribute__((target("arm"))) ITCM_CODE 
	static Transform Rotation(transform_t angle) {
		Transform t;
		t.a = std::cos(angle);
		t.b = -std::sin(angle);
		t.c = std::sin(angle);
		t.d = std::cos(angle);
		return t;
	}

	/** this = this * o, so o is applied to a point first */
	__attribute__((target("arm"))) ITCM_CODE 
	Transform& operator*=(const Transform& o) {
		Transform r;
		r.a = a * o.a + b * o.c;
		r.b = a * o.b + b * o.d;
		r.tx = a * o.tx + b * o.ty + tx;
		r.c = c * o.a + d * o.c;
		r.d = c * o.b + d * o.d;
		r.ty = c * o.tx + d * o.ty + ty;
		return *this = r;
	}

	__attribute__((target("arm"))) ITCM_CODE 
	void Apply(transform_t x, transform_t y, double& out_x, double& out_y) const {
		out_x = a * x + b * y + tx;
		out_y = c * x + d * y + ty;
	}

	__attribute__((target("arm"))) ITCM_CODE 
	Transform Inverse() const {
		Transform r;
		const transform_t det = a * d - b * c;
		if (det == 0) {
			return r;
		}
		r.a = d / det;
		r.b = -b / det;
		r.c = -c / det;
		r.d = a / det;
		r.tx = -(r.a * tx + r.b * ty);
		r.ty = -(r.c * tx + r.d * ty);
		return r;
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
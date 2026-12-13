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

/**
 * @warning @todo @note!!!
 * I have to check if this would work as, as I do know, pixman has this thing
 * of fixed point transforms and specific multiplication coordinate 
 */

#pragma message ("NDS uses a `float` instead of a `double` for Transform.")

using transforming_float_t = float;

struct Transform {
  transforming_float_t matrix[3][3];

  Transform() {
    matrix[0][0] = 1.0;
    matrix[0][1] = 0.0;
    matrix[0][2] = 0.0;
    matrix[1][0] = 0.0;
    matrix[1][1] = 1.0;
    matrix[1][2] = 0.0;
    matrix[2][0] = 0.0;
    matrix[2][1] = 0.0;
    matrix[2][2] = 1.0;
  }

  static inline Transform Rotation(transforming_float_t angle) {
    Transform t;

    transforming_float_t c = std::cos(angle);
    transforming_float_t s = std::sin(angle);

    t.matrix[0][0] = c;
    t.matrix[0][1] = -s;
    t.matrix[1][0] = s;
    t.matrix[1][1] = c;

    return t;
  }

  static inline Transform Scale(transforming_float_t sx, transforming_float_t sy) {
    Transform t;

    t.matrix[0][0] = sx;
    t.matrix[1][1] = sy;

    return t;
  }

  static inline Transform Scale(int sx, int sy) {
    return Scale(static_cast<transforming_float_t>(sx), static_cast<transforming_float_t>(sy));
  }

  static inline Transform Translation(int x, int y) {
    Transform t;

    t.matrix[0][2] = static_cast<transforming_float_t>(x);
    t.matrix[1][2] = static_cast<transforming_float_t>(y);

    return t;
  }

  Transform &operator*=(const Transform &rhs) {
    Transform result;

    for (int row = 0; row < 3; ++row) {
      for (int col = 0; col < 3; ++col) {
        result.matrix[row][col] = 0.0;

        for (int k = 0; k < 3; ++k) {
          result.matrix[row][col] += matrix[row][k] * rhs.matrix[k][col];
        }
      }
    }

    *this = result;
    return *this;
  }

  inline Transform Inverse() const {
    Transform result;

    const transforming_float_t a = matrix[0][0];
    const transforming_float_t b = matrix[0][1];
    const transforming_float_t c = matrix[0][2];

    const transforming_float_t d = matrix[1][0];
    const transforming_float_t e = matrix[1][1];
    const transforming_float_t f = matrix[1][2];

    const transforming_float_t g = matrix[2][0];
    const transforming_float_t h = matrix[2][1];
    const transforming_float_t i = matrix[2][2];

    const transforming_float_t det =
        a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);

    if (std::abs(det) < 1e-12) {
      return Transform();
    }

    const transforming_float_t inv_det = 1.0 / det;

    result.matrix[0][0] = (e * i - f * h) * inv_det;
    result.matrix[0][1] = (c * h - b * i) * inv_det;
    result.matrix[0][2] = (b * f - c * e) * inv_det;

    result.matrix[1][0] = (f * g - d * i) * inv_det;
    result.matrix[1][1] = (a * i - c * g) * inv_det;
    result.matrix[1][2] = (c * d - a * f) * inv_det;

    result.matrix[2][0] = (d * h - e * g) * inv_det;
    result.matrix[2][1] = (b * g - a * h) * inv_det;
    result.matrix[2][2] = (a * e - b * d) * inv_det;

    return result;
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
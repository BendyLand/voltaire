/**************************************************************************/
/*  vector2.hh                                                            */
/**************************************************************************/
/*                         This file is part of:                          */
/*                            VOLTAIRE ENGINE                             */
/*                https://github.com/BendyLand/Voltaire                   */
/**************************************************************************/
/* Copyright (c) 2026-present Bland Logic LLC.                            */
/* Copyright (c) 2014-2026 Godot Engine contributors (see AUTHORS.md).    */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#include "core/typedefs.hh"
#include "core/string/ustring.hh"

// ---------------------------------------------------------------------------
// Color
// ---------------------------------------------------------------------------

struct [[nodiscard]] Color {
	float r = 0.0f;
	float g = 0.0f;
	float b = 0.0f;
	float a = 1.0f;

	uint32_t to_rgba32() const;
	uint32_t to_argb32() const;
	uint32_t to_abgr32() const;
	uint64_t to_rgba64() const;
	uint64_t to_argb64() const;
	uint64_t to_abgr64() const;
	String to_html(bool p_alpha = true) const;
	float get_h() const;
	float get_s() const;
	float get_v() const;
	void set_hsv(float p_h, float p_s, float p_v, float p_alpha = 1.0f);
	float get_ok_hsl_h() const;
	float get_ok_hsl_s() const;
	float get_ok_hsl_l() const;
	void set_ok_hsl(float p_h, float p_s, float p_l, float p_alpha = 1.0f);
	void set_ok_hsv(float p_h, float p_s, float p_v, float p_alpha = 1.0f);

	constexpr float &operator[](int p_idx) {
		// The pointer math below assumes that the elements are placed back-to-back, like an array.
		// This is always true in practice, but technically not guaranteed; we safety-check it here.
		static_assert(offsetof(Color, r) == 0 * sizeof(float));
		static_assert(offsetof(Color, g) == 1 * sizeof(float));
		static_assert(offsetof(Color, b) == 2 * sizeof(float));
		static_assert(offsetof(Color, a) == 3 * sizeof(float));
		static_assert(sizeof(Color) == 4 * sizeof(float));

		DEV_ASSERT((unsigned int)p_idx < 4);
		return (&r)[p_idx];
	}
	constexpr const float &operator[](int p_idx) const {
		DEV_ASSERT((unsigned int)p_idx < 4);
		return (&r)[p_idx];
	}

	constexpr const float *as_float4_buffer() const { return &r; }

	constexpr bool operator==(const Color &p_color) const {
		return (r == p_color.r && g == p_color.g && b == p_color.b && a == p_color.a);
	}
	constexpr bool operator!=(const Color &p_color) const {
		return (r != p_color.r || g != p_color.g || b != p_color.b || a != p_color.a);
	}

	constexpr Color operator+(const Color &p_color) const;
	constexpr void operator+=(const Color &p_color);

	constexpr Color operator-() const;
	constexpr Color operator-(const Color &p_color) const;
	constexpr void operator-=(const Color &p_color);

	constexpr Color operator*(const Color &p_color) const;
	constexpr Color operator*(float p_scalar) const;
	constexpr void operator*=(const Color &p_color);
	constexpr void operator*=(float p_scalar);

	constexpr Color operator/(const Color &p_color) const;
	constexpr Color operator/(float p_scalar) const;
	constexpr void operator/=(const Color &p_color);
	constexpr void operator/=(float p_scalar);

	bool is_equal_approx(const Color &p_color) const;
	bool is_same(const Color &p_color) const;

	Color clamp(const Color &p_min = Color(0, 0, 0, 0), const Color &p_max = Color(1, 1, 1, 1)) const;
	void invert();
	Color inverted() const;

	_FORCE_INLINE_ float get_luminance() const {
		return 0.2126f * r + 0.7152f * g + 0.0722f * b;
	}

	_FORCE_INLINE_ Color lerp(const Color &p_to, float p_weight) const {
		Color res = *this;
		res.r = Math::lerp(res.r, p_to.r, p_weight);
		res.g = Math::lerp(res.g, p_to.g, p_weight);
		res.b = Math::lerp(res.b, p_to.b, p_weight);
		res.a = Math::lerp(res.a, p_to.a, p_weight);
		return res;
	}

	_FORCE_INLINE_ Color darkened(float p_amount) const {
		Color res = *this;
		res.r = res.r * (1.0f - p_amount);
		res.g = res.g * (1.0f - p_amount);
		res.b = res.b * (1.0f - p_amount);
		return res;
	}

	_FORCE_INLINE_ Color lightened(float p_amount) const {
		Color res = *this;
		res.r = res.r + (1.0f - res.r) * p_amount;
		res.g = res.g + (1.0f - res.g) * p_amount;
		res.b = res.b + (1.0f - res.b) * p_amount;
		return res;
	}

	_FORCE_INLINE_ uint32_t to_rgbe9995() const {
		// https://github.com/microsoft/DirectX-Graphics-Samples/blob/v10.0.19041.0/MiniEngine/Core/Color.cpp
		static const float kMaxVal = float(0x1FF << 7);
		static const float kMinVal = float(1.f / (1 << 16));

		// Clamp RGB to [0, 1.FF*2^16]
		const float _r = CLAMP(r, 0.0f, kMaxVal);
		const float _g = CLAMP(g, 0.0f, kMaxVal);
		const float _b = CLAMP(b, 0.0f, kMaxVal);

		// Compute the maximum channel, no less than 1.0*2^-15
		const float MaxChannel = MAX(MAX(_r, _g), MAX(_b, kMinVal));

		// Take the exponent of the maximum channel (rounding up the 9th bit) and
		// add 15 to it.  When added to the channels, it causes the implicit '1.0'
		// bit and the first 8 mantissa bits to be shifted down to the low 9 bits
		// of the mantissa, rounding the truncated bits.
		union {
			float f;
			uint32_t i;
		} R, G, B, E;

		E.f = MaxChannel;
		E.i += 0x07804000; // Add 15 to the exponent and 0x4000 to the mantissa
		E.i &= 0x7F800000; // Zero the mantissa

		// This shifts the 9-bit values we need into the lowest bits, rounding as
		// needed. Note that if the channel has a smaller exponent than the max
		// channel, it will shift even more.  This is intentional.
		R.f = _r + E.f;
		G.f = _g + E.f;
		B.f = _b + E.f;

		// Convert the Bias to the correct exponent in the upper 5 bits.
		E.i <<= 4;
		E.i += 0x10000000;

		// Combine the fields. RGB floats have unwanted data in the upper 9
		// bits. Only red needs to mask them off because green and blue shift
		// it out to the left.
		return E.i | (B.i << 18U) | (G.i << 9U) | (R.i & 511U);
	}

	_FORCE_INLINE_ Color blend(const Color &p_over) const {
		Color res;
		float sa = 1.0f - p_over.a;
		res.a = a * sa + p_over.a;
		if (res.a == 0) {
			return Color(0, 0, 0, 0);
		} else {
			res.r = (r * a * sa + p_over.r * p_over.a) / res.a;
			res.g = (g * a * sa + p_over.g * p_over.a) / res.a;
			res.b = (b * a * sa + p_over.b * p_over.a) / res.a;
		}
		return res;
	}

	_FORCE_INLINE_ Color srgb_to_linear() const {
		return Color(
				r < 0.04045f ? r * (1.0f / 12.92f) : Math::pow(float((r + 0.055) * (1.0 / (1.0 + 0.055))), 2.4f),
				g < 0.04045f ? g * (1.0f / 12.92f) : Math::pow(float((g + 0.055) * (1.0 / (1.0 + 0.055))), 2.4f),
				b < 0.04045f ? b * (1.0f / 12.92f) : Math::pow(float((b + 0.055) * (1.0 / (1.0 + 0.055))), 2.4f),
				a);
	}
	_FORCE_INLINE_ Color linear_to_srgb() const {
		return Color(
				r < 0.0031308f ? 12.92f * r : (1.0 + 0.055) * Math::pow(r, 1.0f / 2.4f) - 0.055,
				g < 0.0031308f ? 12.92f * g : (1.0 + 0.055) * Math::pow(g, 1.0f / 2.4f) - 0.055,
				b < 0.0031308f ? 12.92f * b : (1.0 + 0.055) * Math::pow(b, 1.0f / 2.4f) - 0.055, a);
	}

	static Color hex(uint32_t p_hex);
	static Color hex64(uint64_t p_hex);
	static Color html(const String &p_rgba);
	static bool html_is_valid(const String &p_color);
	static Color named(const String &p_name);
	static Color named(const String &p_name, const Color &p_default);
	static int find_named_color(const String &p_name);
	static int get_named_color_count();
	static String get_named_color_name(int p_idx);
	static Color get_named_color(int p_idx);
	static Color from_string(const String &p_string, const Color &p_default);
	static Color from_hsv(float p_h, float p_s, float p_v, float p_alpha = 1.0f);
	static Color from_ok_hsl(float p_h, float p_s, float p_l, float p_alpha = 1.0f);
	static Color from_ok_hsv(float p_h, float p_s, float p_l, float p_alpha = 1.0f);
	static Color from_rgbe9995(uint32_t p_rgbe);
	static Color from_rgba8(int64_t p_r8, int64_t p_g8, int64_t p_b8, int64_t p_a8 = 255);

	constexpr bool operator<(const Color &p_color) const; // Used in set keys.
	explicit operator String() const;

	// For the binder.
	_FORCE_INLINE_ void set_r8(int32_t p_r8) { r = (CLAMP(p_r8, 0, 255) / 255.0f); }
	_FORCE_INLINE_ int32_t get_r8() const { return int32_t(CLAMP(Math::round(r * 255.0f), 0.0f, 255.0f)); }
	_FORCE_INLINE_ void set_g8(int32_t p_g8) { g = (CLAMP(p_g8, 0, 255) / 255.0f); }
	_FORCE_INLINE_ int32_t get_g8() const { return int32_t(CLAMP(Math::round(g * 255.0f), 0.0f, 255.0f)); }
	_FORCE_INLINE_ void set_b8(int32_t p_b8) { b = (CLAMP(p_b8, 0, 255) / 255.0f); }
	_FORCE_INLINE_ int32_t get_b8() const { return int32_t(CLAMP(Math::round(b * 255.0f), 0.0f, 255.0f)); }
	_FORCE_INLINE_ void set_a8(int32_t p_a8) { a = (CLAMP(p_a8, 0, 255) / 255.0f); }
	_FORCE_INLINE_ int32_t get_a8() const { return int32_t(CLAMP(Math::round(a * 255.0f), 0.0f, 255.0f)); }

	_FORCE_INLINE_ void set_h(float p_h) { set_hsv(p_h, get_s(), get_v(), a); }
	_FORCE_INLINE_ void set_s(float p_s) { set_hsv(get_h(), p_s, get_v(), a); }
	_FORCE_INLINE_ void set_v(float p_v) { set_hsv(get_h(), get_s(), p_v, a); }
	_FORCE_INLINE_ void set_ok_hsl_h(float p_h) { set_ok_hsl(p_h, get_ok_hsl_s(), get_ok_hsl_l(), a); }
	_FORCE_INLINE_ void set_ok_hsl_s(float p_s) { set_ok_hsl(get_ok_hsl_h(), p_s, get_ok_hsl_l(), a); }
	_FORCE_INLINE_ void set_ok_hsl_l(float p_l) { set_ok_hsl(get_ok_hsl_h(), get_ok_hsl_s(), p_l, a); }

	uint32_t hash() const {
		uint32_t h = hash_murmur3_one_float(r);
		h = hash_murmur3_one_float(g, h);
		h = hash_murmur3_one_float(b, h);
		h = hash_murmur3_one_float(a, h);
		return hash_fmix32(h);
	}

	constexpr Color() = default;

	/**
	 * RGBA construct parameters.
	 * Alpha is not optional as otherwise we can't bind the RGB version for scripting.
	 */
	constexpr Color(float p_r, float p_g, float p_b, float p_a) :
			r(p_r), g(p_g), b(p_b), a(p_a) {}

	/**
	 * RGB construct parameters.
	 */
	constexpr Color(float p_r, float p_g, float p_b) :
			r(p_r), g(p_g), b(p_b), a(1) {}

	/**
	 * Construct a Color from another Color, but with the specified alpha value.
	 */
	constexpr Color(const Color &p_c, float p_a) :
			r(p_c.r), g(p_c.g), b(p_c.b), a(p_a) {}

	Color(const String &p_code) {
		if (html_is_valid(p_code)) {
			*this = html(p_code);
		} else {
			*this = named(p_code);
		}
	}

	Color(const String &p_code, float p_a) {
		*this = Color(p_code);
		a = p_a;
	}
};

constexpr Color Color::operator+(const Color &p_color) const {
	return Color(
			r + p_color.r,
			g + p_color.g,
			b + p_color.b,
			a + p_color.a);
}

constexpr void Color::operator+=(const Color &p_color) {
	r = r + p_color.r;
	g = g + p_color.g;
	b = b + p_color.b;
	a = a + p_color.a;
}

constexpr Color Color::operator-(const Color &p_color) const {
	return Color(
			r - p_color.r,
			g - p_color.g,
			b - p_color.b,
			a - p_color.a);
}

constexpr void Color::operator-=(const Color &p_color) {
	r = r - p_color.r;
	g = g - p_color.g;
	b = b - p_color.b;
	a = a - p_color.a;
}

constexpr Color Color::operator*(const Color &p_color) const {
	return Color(
			r * p_color.r,
			g * p_color.g,
			b * p_color.b,
			a * p_color.a);
}

constexpr Color Color::operator*(float p_scalar) const {
	return Color(
			r * p_scalar,
			g * p_scalar,
			b * p_scalar,
			a * p_scalar);
}

constexpr void Color::operator*=(const Color &p_color) {
	r = r * p_color.r;
	g = g * p_color.g;
	b = b * p_color.b;
	a = a * p_color.a;
}

constexpr void Color::operator*=(float p_scalar) {
	r = r * p_scalar;
	g = g * p_scalar;
	b = b * p_scalar;
	a = a * p_scalar;
}

constexpr Color Color::operator/(const Color &p_color) const {
	return Color(
			r / p_color.r,
			g / p_color.g,
			b / p_color.b,
			a / p_color.a);
}

constexpr Color Color::operator/(float p_scalar) const {
	return Color(
			r / p_scalar,
			g / p_scalar,
			b / p_scalar,
			a / p_scalar);
}

constexpr void Color::operator/=(const Color &p_color) {
	r = r / p_color.r;
	g = g / p_color.g;
	b = b / p_color.b;
	a = a / p_color.a;
}

constexpr void Color::operator/=(float p_scalar) {
	r = r / p_scalar;
	g = g / p_scalar;
	b = b / p_scalar;
	a = a / p_scalar;
}

constexpr Color Color::operator-() const {
	return Color(
			1.0f - r,
			1.0f - g,
			1.0f - b,
			1.0f - a);
}

constexpr bool Color::operator<(const Color &p_color) const {
	if (r == p_color.r) {
		if (g == p_color.g) {
			if (b == p_color.b) {
				return (a < p_color.a);
			} else {
				return (b < p_color.b);
			}
		} else {
			return g < p_color.g;
		}
	} else {
		return r < p_color.r;
	}
}

constexpr Color operator*(float p_scalar, const Color &p_color) {
	return p_color * p_scalar;
}

// ---------------------------------------------------------------------------
// Vector2i
// ---------------------------------------------------------------------------

struct Vector2;

struct [[nodiscard]] Vector2i {
	static const Vector2i LEFT;
	static const Vector2i RIGHT;
	static const Vector2i UP;
	static const Vector2i DOWN;

	static constexpr int AXIS_COUNT = 2;

	enum Axis {
		AXIS_X,
		AXIS_Y,
	};

	union {
		int32_t x = 0;
		int32_t width;
	};
	union {
		int32_t y = 0;
		int32_t height;
	};

	constexpr int32_t &operator[](int p_axis) {
		// The pointer math below assumes that the elements are placed back-to-back, like an array.
		// This is always true in practice, but technically not guaranteed; we safety-check it here.
		static_assert(offsetof(Vector2i, x) == 0 * sizeof(int32_t));
		static_assert(offsetof(Vector2i, width) == 0 * sizeof(int32_t));
		static_assert(offsetof(Vector2i, y) == 1 * sizeof(int32_t));
		static_assert(offsetof(Vector2i, height) == 1 * sizeof(int32_t));
		static_assert(sizeof(Vector2i) == 2 * sizeof(int32_t));

		DEV_ASSERT((unsigned int)p_axis < 2);
		return (&x)[p_axis];
	}
	constexpr const int32_t &operator[](int p_axis) const {
		DEV_ASSERT((unsigned int)p_axis < 2);
		return (&x)[p_axis];
	}

	_FORCE_INLINE_ Vector2i::Axis min_axis_index() const {
		return x < y ? Vector2i::AXIS_X : Vector2i::AXIS_Y;
	}

	_FORCE_INLINE_ Vector2i::Axis max_axis_index() const {
		return x < y ? Vector2i::AXIS_Y : Vector2i::AXIS_X;
	}

	Vector2i min(const Vector2i &p_vector2i) const {
		return Vector2i(MIN(x, p_vector2i.x), MIN(y, p_vector2i.y));
	}

	Vector2i mini(int32_t p_scalar) const {
		return Vector2i(MIN(x, p_scalar), MIN(y, p_scalar));
	}

	Vector2i max(const Vector2i &p_vector2i) const {
		return Vector2i(MAX(x, p_vector2i.x), MAX(y, p_vector2i.y));
	}

	Vector2i maxi(int32_t p_scalar) const {
		return Vector2i(MAX(x, p_scalar), MAX(y, p_scalar));
	}

	double distance_to(const Vector2i &p_to) const {
		return (p_to - *this).length();
	}

	int64_t distance_squared_to(const Vector2i &p_to) const {
		return (p_to - *this).length_squared();
	}

	constexpr Vector2i operator+(const Vector2i &p_v) const;
	constexpr void operator+=(const Vector2i &p_v);
	constexpr Vector2i operator-(const Vector2i &p_v) const;
	constexpr void operator-=(const Vector2i &p_v);
	constexpr Vector2i operator*(const Vector2i &p_v1) const;

	constexpr Vector2i operator*(int32_t p_rvalue) const;
	constexpr void operator*=(int32_t p_rvalue);

	constexpr Vector2i operator/(const Vector2i &p_v1) const;
	constexpr Vector2i operator/(int32_t p_rvalue) const;
	constexpr void operator/=(int32_t p_rvalue);

	constexpr Vector2i operator%(const Vector2i &p_v1) const;
	constexpr Vector2i operator%(int32_t p_rvalue) const;
	constexpr void operator%=(int32_t p_rvalue);

	constexpr Vector2i operator-() const;
	constexpr bool operator<(const Vector2i &p_vec2) const { return (x == p_vec2.x) ? (y < p_vec2.y) : (x < p_vec2.x); }
	constexpr bool operator>(const Vector2i &p_vec2) const { return (x == p_vec2.x) ? (y > p_vec2.y) : (x > p_vec2.x); }

	constexpr bool operator<=(const Vector2i &p_vec2) const { return x == p_vec2.x ? (y <= p_vec2.y) : (x < p_vec2.x); }
	constexpr bool operator>=(const Vector2i &p_vec2) const { return x == p_vec2.x ? (y >= p_vec2.y) : (x > p_vec2.x); }

	constexpr bool operator==(const Vector2i &p_vec2) const;
	constexpr bool operator!=(const Vector2i &p_vec2) const;

	int64_t length_squared() const;
	double length() const;

	real_t aspect() const { return width / (real_t)height; }
	Vector2i sign() const { return Vector2i(SIGN(x), SIGN(y)); }
	Vector2i abs() const { return Vector2i(Math::abs(x), Math::abs(y)); }
	Vector2i clamp(const Vector2i &p_min, const Vector2i &p_max) const;
	Vector2i clampi(int32_t p_min, int32_t p_max) const;
	Vector2i snapped(const Vector2i &p_step) const;
	Vector2i snappedi(int32_t p_step) const;

	explicit operator String() const;
	operator Vector2() const;

	uint32_t hash() const {
		uint32_t h = hash_murmur3_one_32(uint32_t(x));
		h = hash_murmur3_one_32(uint32_t(y), h);
		return hash_fmix32(h);
	}

	constexpr Vector2i() = default;
	constexpr Vector2i(int32_t p_x, int32_t p_y) :
			x(p_x), y(p_y) {}
};

inline constexpr Vector2i Vector2i::LEFT = { -1, 0 };
inline constexpr Vector2i Vector2i::RIGHT = { 1, 0 };
inline constexpr Vector2i Vector2i::UP = { 0, -1 };
inline constexpr Vector2i Vector2i::DOWN = { 0, 1 };

constexpr Vector2i Vector2i::operator+(const Vector2i &p_v) const {
	return Vector2i(x + p_v.x, y + p_v.y);
}

constexpr void Vector2i::operator+=(const Vector2i &p_v) {
	x += p_v.x;
	y += p_v.y;
}

constexpr Vector2i Vector2i::operator-(const Vector2i &p_v) const {
	return Vector2i(x - p_v.x, y - p_v.y);
}

constexpr void Vector2i::operator-=(const Vector2i &p_v) {
	x -= p_v.x;
	y -= p_v.y;
}

constexpr Vector2i Vector2i::operator*(const Vector2i &p_v1) const {
	return Vector2i(x * p_v1.x, y * p_v1.y);
}

constexpr Vector2i Vector2i::operator*(int32_t p_rvalue) const {
	return Vector2i(x * p_rvalue, y * p_rvalue);
}

constexpr void Vector2i::operator*=(int32_t p_rvalue) {
	x *= p_rvalue;
	y *= p_rvalue;
}

constexpr Vector2i Vector2i::operator/(const Vector2i &p_v1) const {
	return Vector2i(x / p_v1.x, y / p_v1.y);
}

constexpr Vector2i Vector2i::operator/(int32_t p_rvalue) const {
	return Vector2i(x / p_rvalue, y / p_rvalue);
}

constexpr void Vector2i::operator/=(int32_t p_rvalue) {
	x /= p_rvalue;
	y /= p_rvalue;
}

constexpr Vector2i Vector2i::operator%(const Vector2i &p_v1) const {
	return Vector2i(x % p_v1.x, y % p_v1.y);
}

constexpr Vector2i Vector2i::operator%(int32_t p_rvalue) const {
	return Vector2i(x % p_rvalue, y % p_rvalue);
}

constexpr void Vector2i::operator%=(int32_t p_rvalue) {
	x %= p_rvalue;
	y %= p_rvalue;
}

constexpr Vector2i Vector2i::operator-() const {
	return Vector2i(-x, -y);
}

constexpr bool Vector2i::operator==(const Vector2i &p_vec2) const {
	return x == p_vec2.x && y == p_vec2.y;
}

constexpr bool Vector2i::operator!=(const Vector2i &p_vec2) const {
	return x != p_vec2.x || y != p_vec2.y;
}

// Multiplication operators required to workaround issues with LLVM using implicit conversion.

constexpr Vector2i operator*(int32_t p_scalar, const Vector2i &p_vector) {
	return p_vector * p_scalar;
}

constexpr Vector2i operator*(int64_t p_scalar, const Vector2i &p_vector) {
	return p_vector * p_scalar;
}

constexpr Vector2i operator*(float p_scalar, const Vector2i &p_vector) {
	return p_vector * p_scalar;
}

constexpr Vector2i operator*(double p_scalar, const Vector2i &p_vector) {
	return p_vector * p_scalar;
}

typedef Vector2i Size2i;
typedef Vector2i Point2i;

template <>
inline constexpr bool is_zero_constructible_v<Vector2i> = true;


// ---------------------------------------------------------------------------
// Vector2
// ---------------------------------------------------------------------------

struct [[nodiscard]] Vector2
{
	static const Vector2 LEFT;
	static const Vector2 RIGHT;
	static const Vector2 UP;
	static const Vector2 DOWN;

	static constexpr int AXIS_COUNT = 2;

	enum Axis
	{
		AXIS_X,
		AXIS_Y,
	};

	union
	{
		real_t x = 0.0f;
		real_t width;
	};

	union
	{
		real_t y = 0.0f;
		real_t height;
	};

	constexpr real_t& operator[](int p_axis)
	{
		// The pointer math below assumes that the elements are placed back-to-back, like an array.
		// This is always true in practice, but technically not guaranteed; we safety-check it here.
		static_assert(offsetof(Vector2, x) == 0 * sizeof(real_t));
		static_assert(offsetof(Vector2, width) == 0 * sizeof(real_t));
		static_assert(offsetof(Vector2, y) == 1 * sizeof(real_t));
		static_assert(offsetof(Vector2, height) == 1 * sizeof(real_t));
		static_assert(sizeof(Vector2) == 2 * sizeof(real_t));

		DEV_ASSERT((unsigned int)p_axis < 2);
		return (&x)[p_axis];
	}

	constexpr const real_t& operator[](int p_axis) const
	{
		DEV_ASSERT((unsigned int)p_axis < 2);
		return (&x)[p_axis];
	}

	_FORCE_INLINE_ Vector2::Axis min_axis_index() const
	{
		return x < y ? Vector2::AXIS_X : Vector2::AXIS_Y;
	}

	_FORCE_INLINE_ Vector2::Axis max_axis_index() const
	{
		return x < y ? Vector2::AXIS_Y : Vector2::AXIS_X;
	}

	void normalize();
	Vector2 normalized() const;
	bool is_normalized() const;

	real_t length() const;
	real_t length_squared() const;
	Vector2 limit_length(real_t p_len = 1.0) const;

	void zero() { x = y = 0; }

	Vector2 min(const Vector2& p_vector2) const
	{
		return Vector2(MIN(x, p_vector2.x), MIN(y, p_vector2.y));
	}

	Vector2 minf(real_t p_scalar) const { return Vector2(MIN(x, p_scalar), MIN(y, p_scalar)); }

	Vector2 max(const Vector2& p_vector2) const
	{
		return Vector2(MAX(x, p_vector2.x), MAX(y, p_vector2.y));
	}

	Vector2 maxf(real_t p_scalar) const { return Vector2(MAX(x, p_scalar), MAX(y, p_scalar)); }

	real_t distance_to(const Vector2& p_vector2) const;
	real_t distance_squared_to(const Vector2& p_vector2) const;
	real_t angle_to(const Vector2& p_vector2) const;
	real_t angle_to_point(const Vector2& p_vector2) const;
	_FORCE_INLINE_ Vector2 direction_to(const Vector2& p_to) const;

	real_t dot(const Vector2& p_other) const;
	real_t cross(const Vector2& p_other) const;
	Vector2 posmod(real_t p_mod) const;
	Vector2 posmodv(const Vector2& p_modv) const;
	Vector2 project(const Vector2& p_to) const;

	Vector2 plane_project(real_t p_d, const Vector2& p_vec) const;

	_FORCE_INLINE_ Vector2 lerp(const Vector2& p_to, real_t p_weight) const;
	_FORCE_INLINE_ Vector2 slerp(const Vector2& p_to, real_t p_weight) const;
	_FORCE_INLINE_ Vector2 cubic_interpolate(
		const Vector2& p_b, const Vector2& p_pre_a, const Vector2& p_post_b, real_t p_weight) const;
	_FORCE_INLINE_ Vector2 cubic_interpolate_in_time(const Vector2& p_b, const Vector2& p_pre_a,
		const Vector2& p_post_b, real_t p_weight, real_t p_b_t, real_t p_pre_a_t,
		real_t p_post_b_t) const;
	_FORCE_INLINE_ Vector2 bezier_interpolate(const Vector2& p_control_1,
		const Vector2& p_control_2, const Vector2& p_end, real_t p_t) const;
	_FORCE_INLINE_ Vector2 bezier_derivative(const Vector2& p_control_1, const Vector2& p_control_2,
		const Vector2& p_end, real_t p_t) const;

	Vector2 move_toward(const Vector2& p_to, real_t p_delta) const;

	Vector2 slide(const Vector2& p_normal) const;
	Vector2 bounce(const Vector2& p_normal) const;
	Vector2 reflect(const Vector2& p_normal) const;

	bool is_equal_approx(const Vector2& p_v) const;
	bool is_same(const Vector2& p_v) const;
	bool is_zero_approx() const;
	bool is_finite() const;

	constexpr Vector2 operator+(const Vector2& p_v) const;
	constexpr void operator+=(const Vector2& p_v);
	constexpr Vector2 operator-(const Vector2& p_v) const;
	constexpr void operator-=(const Vector2& p_v);
	constexpr Vector2 operator*(const Vector2& p_v1) const;

	constexpr Vector2 operator*(real_t p_rvalue) const;
	constexpr void operator*=(real_t p_rvalue);

	constexpr void operator*=(const Vector2& p_rvalue) { *this = *this * p_rvalue; }

	constexpr Vector2 operator/(const Vector2& p_v1) const;

	constexpr Vector2 operator/(real_t p_rvalue) const;

	constexpr void operator/=(real_t p_rvalue);

	constexpr void operator/=(const Vector2& p_rvalue) { *this = *this / p_rvalue; }

	constexpr Vector2 operator-() const;

	constexpr bool operator==(const Vector2& p_vec2) const;
	constexpr bool operator!=(const Vector2& p_vec2) const;

	constexpr bool operator<(const Vector2& p_vec2) const
	{
		return x == p_vec2.x ? (y < p_vec2.y) : (x < p_vec2.x);
	}

	constexpr bool operator>(const Vector2& p_vec2) const
	{
		return x == p_vec2.x ? (y > p_vec2.y) : (x > p_vec2.x);
	}

	constexpr bool operator<=(const Vector2& p_vec2) const
	{
		return x == p_vec2.x ? (y <= p_vec2.y) : (x < p_vec2.x);
	}

	constexpr bool operator>=(const Vector2& p_vec2) const
	{
		return x == p_vec2.x ? (y >= p_vec2.y) : (x > p_vec2.x);
	}

	real_t angle() const;
	static Vector2 from_angle(real_t p_angle);

	_FORCE_INLINE_ Vector2 abs() const { return Vector2(Math::abs(x), Math::abs(y)); }

	Vector2 rotated(real_t p_by) const;

	Vector2 orthogonal() const { return Vector2(y, -x); }

	Vector2 sign() const;
	Vector2 floor() const;
	Vector2 ceil() const;
	Vector2 round() const;
	Vector2 snapped(const Vector2& p_by) const;
	Vector2 snappedf(real_t p_by) const;
	Vector2 clamp(const Vector2& p_min, const Vector2& p_max) const;
	Vector2 clampf(real_t p_min, real_t p_max) const;

	real_t aspect() const { return width / height; }

	explicit operator String() const;
	operator Vector2i() const;

	uint32_t hash() const
	{
		uint32_t h = hash_murmur3_one_real(x);
		h = hash_murmur3_one_real(y, h);
		return hash_fmix32(h);
	}

	constexpr Vector2() = default;

	constexpr Vector2(real_t p_x, real_t p_y) : x(p_x), y(p_y) {}
};

inline constexpr Vector2 Vector2::LEFT = {-1, 0};
inline constexpr Vector2 Vector2::RIGHT = {1, 0};
inline constexpr Vector2 Vector2::UP = {0, -1};
inline constexpr Vector2 Vector2::DOWN = {0, 1};

_FORCE_INLINE_ Vector2 Vector2::plane_project(real_t p_d, const Vector2& p_vec) const
{
	return p_vec - *this * (dot(p_vec) - p_d);
}

constexpr Vector2 Vector2::operator+(const Vector2& p_v) const
{
	return Vector2(x + p_v.x, y + p_v.y);
}

constexpr void Vector2::operator+=(const Vector2& p_v)
{
	x += p_v.x;
	y += p_v.y;
}

constexpr Vector2 Vector2::operator-(const Vector2& p_v) const
{
	return Vector2(x - p_v.x, y - p_v.y);
}

constexpr void Vector2::operator-=(const Vector2& p_v)
{
	x -= p_v.x;
	y -= p_v.y;
}

constexpr Vector2 Vector2::operator*(const Vector2& p_v1) const
{
	return Vector2(x * p_v1.x, y * p_v1.y);
}

constexpr Vector2 Vector2::operator*(real_t p_rvalue) const
{
	return Vector2(x * p_rvalue, y * p_rvalue);
}

constexpr void Vector2::operator*=(real_t p_rvalue)
{
	x *= p_rvalue;
	y *= p_rvalue;
}

constexpr Vector2 Vector2::operator/(const Vector2& p_v1) const
{
	return Vector2(x / p_v1.x, y / p_v1.y);
}

constexpr Vector2 Vector2::operator/(real_t p_rvalue) const
{
	return Vector2(x / p_rvalue, y / p_rvalue);
}

constexpr void Vector2::operator/=(real_t p_rvalue)
{
	x /= p_rvalue;
	y /= p_rvalue;
}

constexpr Vector2 Vector2::operator-() const { return Vector2(-x, -y); }

constexpr bool Vector2::operator==(const Vector2& p_vec2) const
{
	return x == p_vec2.x && y == p_vec2.y;
}

constexpr bool Vector2::operator!=(const Vector2& p_vec2) const
{
	return x != p_vec2.x || y != p_vec2.y;
}

Vector2 Vector2::lerp(const Vector2& p_to, real_t p_weight) const
{
	Vector2 res = *this;
	res.x = Math::lerp(res.x, p_to.x, p_weight);
	res.y = Math::lerp(res.y, p_to.y, p_weight);
	return res;
}

Vector2 Vector2::slerp(const Vector2& p_to, real_t p_weight) const
{
	real_t start_length_sq = length_squared();
	real_t end_length_sq = p_to.length_squared();
	if (unlikely(start_length_sq == 0.0f || end_length_sq == 0.0f)) {
		// Zero length vectors have no angle, so the best we can do is either lerp or throw an
		// error.
		return lerp(p_to, p_weight);
	}
	real_t start_length = Math::sqrt(start_length_sq);
	real_t result_length = Math::lerp(start_length, Math::sqrt(end_length_sq), p_weight);
	real_t angle = angle_to(p_to);
	return rotated(angle * p_weight) * (result_length / start_length);
}

Vector2 Vector2::cubic_interpolate(
	const Vector2& p_b, const Vector2& p_pre_a, const Vector2& p_post_b, real_t p_weight) const
{
	Vector2 res = *this;
	res.x = Math::cubic_interpolate(res.x, p_b.x, p_pre_a.x, p_post_b.x, p_weight);
	res.y = Math::cubic_interpolate(res.y, p_b.y, p_pre_a.y, p_post_b.y, p_weight);
	return res;
}

Vector2 Vector2::cubic_interpolate_in_time(const Vector2& p_b, const Vector2& p_pre_a,
	const Vector2& p_post_b, real_t p_weight, real_t p_b_t, real_t p_pre_a_t,
	real_t p_post_b_t) const
{
	Vector2 res = *this;
	res.x = Math::cubic_interpolate_in_time(
		res.x, p_b.x, p_pre_a.x, p_post_b.x, p_weight, p_b_t, p_pre_a_t, p_post_b_t);
	res.y = Math::cubic_interpolate_in_time(
		res.y, p_b.y, p_pre_a.y, p_post_b.y, p_weight, p_b_t, p_pre_a_t, p_post_b_t);
	return res;
}

Vector2 Vector2::bezier_interpolate(
	const Vector2& p_control_1, const Vector2& p_control_2, const Vector2& p_end, real_t p_t) const
{
	Vector2 res = *this;
	res.x = Math::bezier_interpolate(res.x, p_control_1.x, p_control_2.x, p_end.x, p_t);
	res.y = Math::bezier_interpolate(res.y, p_control_1.y, p_control_2.y, p_end.y, p_t);
	return res;
}

Vector2 Vector2::bezier_derivative(
	const Vector2& p_control_1, const Vector2& p_control_2, const Vector2& p_end, real_t p_t) const
{
	Vector2 res = *this;
	res.x = Math::bezier_derivative(res.x, p_control_1.x, p_control_2.x, p_end.x, p_t);
	res.y = Math::bezier_derivative(res.y, p_control_1.y, p_control_2.y, p_end.y, p_t);
	return res;
}

Vector2 Vector2::direction_to(const Vector2& p_to) const
{
	Vector2 ret(p_to.x - x, p_to.y - y);
	ret.normalize();
	return ret;
}

// Multiplication operators required to workaround issues with LLVM using implicit conversion
// to Vector2i instead for integers where it should not.

constexpr Vector2 operator*(float p_scalar, const Vector2& p_vec) { return p_vec * p_scalar; }

constexpr Vector2 operator*(double p_scalar, const Vector2& p_vec) { return p_vec * p_scalar; }

constexpr Vector2 operator*(int32_t p_scalar, const Vector2& p_vec) { return p_vec * p_scalar; }

constexpr Vector2 operator*(int64_t p_scalar, const Vector2& p_vec) { return p_vec * p_scalar; }

typedef Vector2 Size2;
typedef Vector2 Point2;

template <> inline constexpr bool is_zero_constructible_v<Vector2> = true;



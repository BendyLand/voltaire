/**************************************************************************/
/*  resources_data.hh                                                     */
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

#include <thirdparty/misc/ok_color.h>
#include <thirdparty/misc/FastNoiseLite.h>
#include "servers/display/display_enums.hh"
#include "servers/rendering/rendering_enums.hh"
#include "servers/audio_server.hh"
#include "servers/text_server.hh"

class Curve : public Resource
{
public:
	static const char* SIGNAL_RANGE_CHANGED;
	static const char* SIGNAL_DOMAIN_CHANGED;

	enum TangentMode
	{
		TANGENT_FREE = 0,
		TANGENT_LINEAR,
		TANGENT_MODE_COUNT
	};

	struct Point
	{
		Vector2 position;
		real_t left_tangent = 0.0;
		real_t right_tangent = 0.0;
		TangentMode left_mode = TANGENT_FREE;
		TangentMode right_mode = TANGENT_FREE;

		Point() {}

		Point(const Vector2& p_position, real_t p_left = 0.0, real_t p_right = 0.0,
			TangentMode p_left_mode = TANGENT_FREE, TangentMode p_right_mode = TANGENT_FREE)
		{
			position = p_position;
			left_tangent = p_left;
			right_tangent = p_right;
			left_mode = p_left_mode;
			right_mode = p_right_mode;
		}
	};

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	Curve() = default;

	int get_point_count() const { return _points.size(); }

	void set_point_count(int p_count);

	int add_point(Vector2 p_position, real_t p_left_tangent = 0, real_t p_right_tangent = 0,
		TangentMode p_left_mode = TANGENT_FREE, TangentMode p_right_mode = TANGENT_FREE);
	int add_point_no_update(Vector2 p_position, real_t p_left_tangent = 0,
		real_t p_right_tangent = 0, TangentMode p_left_mode = TANGENT_FREE,
		TangentMode p_right_mode = TANGENT_FREE);
	void remove_point(int p_index);
	void clear_points();

	int get_index(real_t p_offset) const;

	void set_point_value(int p_index, real_t p_position);
	int set_point_offset(int p_index, real_t p_offset);
	Vector2 get_point_position(int p_index) const;

	Point get_point(int p_index) const;

	real_t get_min_value() const { return _min_value; }

	void set_min_value(real_t p_min) {}

	real_t get_max_value() const { return _max_value; }

	void set_max_value(real_t p_max) {}

	real_t get_value_range() const { return _max_value - _min_value; }

	real_t get_min_domain() const { return _min_domain; }

	void set_min_domain(real_t p_min);

	real_t get_max_domain() const { return _max_domain; }

	void set_max_domain(real_t p_max);

	real_t get_domain_range() const { return _max_domain - _min_domain; }

	real_t sample(real_t p_offset) const;
	real_t sample_local_nocheck(int p_index, real_t p_local_offset) const;

	void clean_dupes();

	void set_point_left_tangent(int p_index, real_t p_tangent);
	void set_point_right_tangent(int p_index, real_t p_tangent);
	void set_point_left_mode(int p_index, TangentMode p_mode);
	void set_point_right_mode(int p_index, TangentMode p_mode);

	real_t get_point_left_tangent(int p_index) const;
	real_t get_point_right_tangent(int p_index) const;
	TangentMode get_point_left_mode(int p_index) const;
	TangentMode get_point_right_mode(int p_index) const;

	void update_auto_tangents(int p_index);

	void bake();
	void _bake() const;

	int get_bake_resolution() const { return _bake_resolution; }

	void set_bake_resolution(int p_resolution);
	real_t sample_baked(real_t p_offset) const;

	void ensure_default_setup(real_t p_min, real_t p_max);

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

private:
	bool _filter_property(const String& p_name, int p_index) const;

	void mark_dirty();
	int _add_point(Vector2 p_position, real_t p_left_tangent = 0, real_t p_right_tangent = 0,
		TangentMode p_left_mode = TANGENT_FREE, TangentMode p_right_mode = TANGENT_FREE,
		bool p_mark_dirty = true);
	void _remove_point(int p_index, bool p_mark_dirty = true);
	void _set_point_position(int p_index, const Vector2& p_position);

	LocalVector<Point> _points;
	mutable bool _baked_cache_dirty = false;
	mutable Vector<real_t> _baked_cache;
	int _bake_resolution = 100;
	real_t _min_value = 0.0;
	real_t _max_value = 1.0;
	real_t _min_domain = 0.0;
	real_t _max_domain = 1.0;
};

class CameraAttributes : public Resource
{
public:
	enum Mode
	{
		MODE_BASE,
		MODE_PRACTICAL,
		MODE_PHYSICAL,
	};

private:
	RID camera_attributes;
	Mode mode = MODE_BASE;

	bool dof_blur_far_enabled = false;
	float dof_blur_far_distance = 10.0;
	float dof_blur_far_transition = 5.0;

	bool dof_blur_near_enabled = false;
	float dof_blur_near_distance = 2.0;
	float dof_blur_near_transition = 1.0;

	float dof_blur_amount = 0.1;
	void _update_dof_blur();

	float exposure_aperture = 16.0;
	float exposure_shutter_speed = 100.0;

	float frustum_focal_length = 35.0;
	float frustum_focus_distance = 10.0;
	real_t frustum_near = 0.05;
	real_t frustum_far = 4000.0;
	real_t frustum_fov = 75.0;
	void _update_frustum();

protected:
	float exposure_multiplier = 1.0;
	float exposure_sensitivity = 100.0;
	void _update_exposure();

	bool auto_exposure_enabled = false;
	float auto_exposure_min = 0.01;
	float auto_exposure_max = 64.0;
	float auto_exposure_speed = 0.5;
	float auto_exposure_scale = 0.4;

	virtual void _update_auto_exposure();

public:
	virtual RID get_rid() const override;

	virtual float calculate_exposure_normalization() const;

	void set_exposure_multiplier(float p_multiplier);
	float get_exposure_multiplier() const;
	void set_exposure_sensitivity(float p_sensitivity);
	float get_exposure_sensitivity() const;

	void set_auto_exposure_enabled(bool p_enabled);
	bool is_auto_exposure_enabled() const;
	void set_auto_exposure_speed(float p_auto_exposure_speed);
	float get_auto_exposure_speed() const;
	void set_auto_exposure_scale(float p_auto_exposure_scale);
	float get_auto_exposure_scale() const;

	// Practical
	void set_dof_blur_far_enabled(bool p_enabled);
	bool is_dof_blur_far_enabled() const;
	void set_dof_blur_far_distance(float p_distance);
	float get_dof_blur_far_distance() const;
	void set_dof_blur_far_transition(float p_distance);
	float get_dof_blur_far_transition() const;

	void set_dof_blur_near_enabled(bool p_enabled);
	bool is_dof_blur_near_enabled() const;
	void set_dof_blur_near_distance(float p_distance);
	float get_dof_blur_near_distance() const;
	void set_dof_blur_near_transition(float p_distance);
	float get_dof_blur_near_transition() const;
	void set_dof_blur_amount(float p_amount);
	float get_dof_blur_amount() const;

	void set_auto_exposure_min_sensitivity(float p_min);
	float get_auto_exposure_min_sensitivity() const;
	void set_auto_exposure_max_sensitivity(float p_max);
	float get_auto_exposure_max_sensitivity() const;

	// Physical
	void set_aperture(float p_aperture);
	float get_aperture() const;
	void set_shutter_speed(float p_shutter_speed);
	float get_shutter_speed() const;
	void set_focal_length(float p_focal_length);
	float get_focal_length() const;
	void set_focus_distance(float p_focus_distance);
	float get_focus_distance() const;
	void set_near(real_t p_near);
	real_t get_near() const;
	void set_far(real_t p_far);
	real_t get_far() const;
	real_t get_fov() const;

	void set_auto_exposure_min_exposure_value(float p_min);
	float get_auto_exposure_min_exposure_value() const;
	void set_auto_exposure_max_exposure_value(float p_max);
	float get_auto_exposure_max_exposure_value() const;

	CameraAttributes();
	~CameraAttributes();
};

using CameraAttributesPractical = CameraAttributes;
using CameraAttributesPhysical = CameraAttributes;

#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)

class PhysicsMaterial : public Resource
{
	real_t friction = 1.0;
	bool rough = false;
	real_t bounce = 0.0;
	bool absorbent = false;

protected:

public:
	void set_friction(real_t p_val);

	_FORCE_INLINE_ real_t get_friction() const { return friction; }

	void set_rough(bool p_val);

	_FORCE_INLINE_ bool is_rough() const { return rough; }

	_FORCE_INLINE_ real_t computed_friction() const { return rough ? -friction : friction; }

	void set_bounce(real_t p_val);

	_FORCE_INLINE_ real_t get_bounce() const { return bounce; }

	void set_absorbent(bool p_val);

	_FORCE_INLINE_ bool is_absorbent() const { return absorbent; }

	_FORCE_INLINE_ real_t computed_bounce() const { return absorbent ? -bounce : bounce; }
};
#endif // !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)



class Gradient : public Resource
{
public:
	enum InterpolationMode
	{
		GRADIENT_INTERPOLATE_LINEAR,
		GRADIENT_INTERPOLATE_CONSTANT,
		GRADIENT_INTERPOLATE_CUBIC,
	};

	enum ColorSpace
	{
		GRADIENT_COLOR_SPACE_SRGB,
		GRADIENT_COLOR_SPACE_LINEAR_SRGB,
		GRADIENT_COLOR_SPACE_OKLAB,
	};

	using Point = Pair<float, Color>;

private:
	LocalVector<Point> points;
	bool is_sorted = true;
	InterpolationMode interpolation_mode = GRADIENT_INTERPOLATE_LINEAR;
	ColorSpace interpolation_color_space = GRADIENT_COLOR_SPACE_SRGB;

	struct PointCompare
	{
		_FORCE_INLINE_ bool operator()(const Point& a, const Point& b) const { return a.first < b.first; }
	};

	_FORCE_INLINE_ void _update_sorting()
	{
		if (!is_sorted) {
			SortArray<Point, PointCompare> sorter;
			sorter.sort(points.ptr(), points.size());
			is_sorted = true;
		}
	}

	_FORCE_INLINE_ Color transform_color_space(const Color p_color) const
	{
		switch (interpolation_color_space) {
		case GRADIENT_COLOR_SPACE_SRGB:
		default:
			return p_color;

		case GRADIENT_COLOR_SPACE_LINEAR_SRGB:
			return p_color.srgb_to_linear();

		case GRADIENT_COLOR_SPACE_OKLAB:
			Color linear_color = p_color.srgb_to_linear();
			ok_color::RGB rgb{};
			rgb.r = linear_color.r;
			rgb.g = linear_color.g;
			rgb.b = linear_color.b;

			ok_color ok_color;
			ok_color::Lab lab_color = ok_color.linear_srgb_to_oklab(rgb);

			// Constructs an RGB color using the Lab values directly. This allows reusing the
			// interpolation code.
			return {lab_color.L, lab_color.a, lab_color.b, linear_color.a};
		}
	}

	_FORCE_INLINE_ Color inv_transform_color_space(const Color p_color) const
	{
		switch (interpolation_color_space) {
		case GRADIENT_COLOR_SPACE_SRGB:
		default:
			return p_color;

		case GRADIENT_COLOR_SPACE_LINEAR_SRGB:
			return p_color.linear_to_srgb();

		case GRADIENT_COLOR_SPACE_OKLAB:
			ok_color::Lab lab{};
			lab.L = p_color.r;
			lab.a = p_color.g;
			lab.b = p_color.b;

			ok_color new_ok_color;
			ok_color::RGB ok_rgb = new_ok_color.oklab_to_linear_srgb(lab);
			Color linear{ok_rgb.r, ok_rgb.g, ok_rgb.b, p_color.a};
			return linear.linear_to_srgb();
		}
	}

protected:

public:
	Gradient();
	virtual ~Gradient();

	void add_point(float p_offset, const Color& p_color);
	void remove_point(int p_index);
	void reverse();

	void set_offset(int pos, const float offset);
	float get_offset(int pos);

	void set_color(int pos, const Color& color);
	Color get_color(int pos);

	void set_offsets(const Vector<float>& p_offsets);
	Vector<float> get_offsets() const;

	void set_colors(const Vector<Color>& p_colors);
	Vector<Color> get_colors() const;

	void set_interpolation_mode(InterpolationMode p_interp_mode);
	InterpolationMode get_interpolation_mode();

	void set_interpolation_color_space(Gradient::ColorSpace p_color_space);
	ColorSpace get_interpolation_color_space();

	_FORCE_INLINE_ Color get_color_at_offset(float p_offset)
	{
		if (points.is_empty()) {
			return Color(0, 0, 0, 1);
		}

		_update_sorting();

		// Binary search.
		int low = 0;
		int high = points.size() - 1;
		int middle = 0;

#ifdef DEBUG_ENABLED
		if (low > high) {
			ERR_PRINT("low > high, this may be a bug");
		}
#endif

		while (low <= high) {
			middle = (low + high) / 2;
			const Point& point = points[middle];
			if (point.first > p_offset) {
				high = middle - 1; // search low end of array
			}
			else if (point.first < p_offset) {
				low = middle + 1; // search high end of array
			}
			else {
				return point.second;
			}
		}

		// Return sampled value.
		if (points[middle].first > p_offset) {
			middle--;
		}
		int first = middle;
		int second = middle + 1;
		if (second >= (int)points.size()) {
			return points[points.size() - 1].second;
		}
		if (first < 0) {
			return points[0].second;
		}
		const Point& point1 = points[first];
		const Point& point2 = points[second];
		float weight = (p_offset - point1.first) / (point2.first - point1.first);

		switch (interpolation_mode) {
		case GRADIENT_INTERPOLATE_CONSTANT: {
			return point1.second;
		}
		case GRADIENT_INTERPOLATE_LINEAR:
		default: { // Fallback to linear interpolation.
			Color color1 = transform_color_space(point1.second);
			Color color2 = transform_color_space(point2.second);

			Color interpolated = color1.lerp(color2, weight);
			return inv_transform_color_space(interpolated);
		}
		case GRADIENT_INTERPOLATE_CUBIC: {
			int p0 = first - 1;
			int p3 = second + 1;
			if (p3 >= (int)points.size()) {
				p3 = second;
			}
			if (p0 < 0) {
				p0 = first;
			}
			const Point& point0 = points[p0];
			const Point& point3 = points[p3];

			Color color0 = transform_color_space(point0.second);
			Color color1 = transform_color_space(point1.second);
			Color color2 = transform_color_space(point2.second);
			Color color3 = transform_color_space(point3.second);

			Color interpolated;
			interpolated[0] =
				Math::cubic_interpolate(color1[0], color2[0], color0[0], color3[0], weight);
			interpolated[1] =
				Math::cubic_interpolate(color1[1], color2[1], color0[1], color3[1], weight);
			interpolated[2] =
				Math::cubic_interpolate(color1[2], color2[2], color0[2], color3[2], weight);
			interpolated[3] =
				Math::cubic_interpolate(color1[3], color2[3], color0[3], color3[3], weight);

			return inv_transform_color_space(interpolated);
		}
		}
	}

	int get_point_count() const;
};



class BitMap : public Resource
{
	Vector<uint8_t> bitmask;
	int width = 0;
	int height = 0;

	Vector<Vector<Vector2>> _march_square(const Rect2i& p_rect, const Point2i& p_start) const;

	TypedArray<PackedVector2Array> _opaque_to_polygons_bind(
		const Rect2i& p_rect, float p_epsilon) const;

public:
	void create(const Size2i& p_size);

	void set_bitv(const Point2i& p_pos, bool p_value);
	void set_bit(int p_x, int p_y, bool p_value);
	void set_bit_rect(const Rect2i& p_rect, bool p_value);
	bool get_bitv(const Point2i& p_pos) const;
	bool get_bit(int p_x, int p_y) const;

	int get_true_bit_count() const;

	Size2i get_size() const;
	void resize(const Size2i& p_new_size);

	void grow_mask(int p_pixels, const Rect2i& p_rect);
	void shrink_mask(int p_pixels, const Rect2i& p_rect);

	void blit(const Vector2i& p_pos, const Ref<BitMap>& p_bitmap);
	Ref<Image> convert_to_image() const;

	Vector<Vector<Vector2>> clip_opaque_to_polygons(
		const Rect2i& p_rect, float p_epsilon = 2.0) const;
};



Error save_dds(const String &p_path, const Ref<Image> &p_img);
Vector<uint8_t> save_dds_buffer(const Ref<Image> &p_img);


typedef fastnoiselite::FastNoiseLite _FastNoiseLite;

class FastNoiseLite final : public Resource
{
public:
	enum NoiseType
	{
		TYPE_SIMPLEX = _FastNoiseLite::NoiseType_OpenSimplex2,
		TYPE_SIMPLEX_SMOOTH = _FastNoiseLite::NoiseType_OpenSimplex2S,
		TYPE_CELLULAR = _FastNoiseLite::NoiseType_Cellular,
		TYPE_PERLIN = _FastNoiseLite::NoiseType_Perlin,
		TYPE_VALUE_CUBIC = _FastNoiseLite::NoiseType_ValueCubic,
		TYPE_VALUE = _FastNoiseLite::NoiseType_Value,
	};

	enum FractalType
	{
		FRACTAL_NONE = _FastNoiseLite::FractalType_None,
		FRACTAL_FBM = _FastNoiseLite::FractalType_FBm,
		FRACTAL_RIDGED = _FastNoiseLite::FractalType_Ridged,
		FRACTAL_PING_PONG = _FastNoiseLite::FractalType_PingPong,
	};

	enum CellularDistanceFunction
	{
		DISTANCE_EUCLIDEAN = _FastNoiseLite::CellularDistanceFunction_Euclidean,
		DISTANCE_EUCLIDEAN_SQUARED = _FastNoiseLite::CellularDistanceFunction_EuclideanSq,
		DISTANCE_MANHATTAN = _FastNoiseLite::CellularDistanceFunction_Manhattan,
		DISTANCE_HYBRID = _FastNoiseLite::CellularDistanceFunction_Hybrid
	};

	enum CellularReturnType
	{
		RETURN_CELL_VALUE = _FastNoiseLite::CellularReturnType_CellValue,
		RETURN_DISTANCE = _FastNoiseLite::CellularReturnType_Distance,
		RETURN_DISTANCE2 = _FastNoiseLite::CellularReturnType_Distance2,
		RETURN_DISTANCE2_ADD = _FastNoiseLite::CellularReturnType_Distance2Add,
		RETURN_DISTANCE2_SUB = _FastNoiseLite::CellularReturnType_Distance2Sub,
		RETURN_DISTANCE2_MUL = _FastNoiseLite::CellularReturnType_Distance2Mul,
		RETURN_DISTANCE2_DIV = _FastNoiseLite::CellularReturnType_Distance2Div
	};

	enum DomainWarpType
	{
		DOMAIN_WARP_SIMPLEX = _FastNoiseLite::DomainWarpType_OpenSimplex2,
		DOMAIN_WARP_SIMPLEX_REDUCED = _FastNoiseLite::DomainWarpType_OpenSimplex2Reduced,
		DOMAIN_WARP_BASIC_GRID = _FastNoiseLite::DomainWarpType_BasicGrid
	};

	enum DomainWarpFractalType
	{
		DOMAIN_WARP_FRACTAL_NONE,
		DOMAIN_WARP_FRACTAL_PROGRESSIVE,
		DOMAIN_WARP_FRACTAL_INDEPENDENT
	};

private:
	// Helper struct for get_seamless_image().
	template <typename T> struct img_buff
	{
		T* img = nullptr;
		int width; // Array dimensions & default modulo for image.
		int height;
		int offset_x; // Offset index location on image (wrapped by specified modulo).
		int offset_y;
		int alt_width; // Alternate module for image.
		int alt_height;

		enum ALT_MODULO
		{
			DEFAULT = 0,
			ALT_X,
			ALT_Y,
			ALT_XY
		};

		// Multi-dimensional array indexer (e.g. img[x][y]) that supports multiple modulos.
		T& operator()(int x, int y, ALT_MODULO mode = DEFAULT)
		{
			switch (mode) {
			case ALT_XY:
				return img[(x + offset_x) % alt_width + ((y + offset_y) % alt_height) * width];
			case ALT_X:
				return img[(x + offset_x) % alt_width + ((y + offset_y) % height) * width];
			case ALT_Y:
				return img[(x + offset_x) % width + ((y + offset_y) % alt_height) * width];
			default:
				return img[(x + offset_x) % width + ((y + offset_y) % height) * width];
			}
		}
	};

	union l2c
	{
		uint32_t l;
		uint8_t c[4];
	};

	template <typename T> T _alpha_blend(T p_bg, T p_fg, int p_alpha) const
	{
		l2c fg, bg, out;

		fg.l = p_fg;
		bg.l = p_bg;

		uint16_t alpha;
		uint16_t inv_alpha;

		// If no alpha argument specified, use the alpha channel in the color
		if (p_alpha == -1) {
			alpha = fg.c[3] + 1;
			inv_alpha = 256 - fg.c[3];
		}
		else {
			alpha = p_alpha + 1;
			inv_alpha = 256 - p_alpha;
		}

		out.c[0] = (uint8_t)((alpha * fg.c[0] + inv_alpha * bg.c[0]) >> 8);
		out.c[1] = (uint8_t)((alpha * fg.c[1] + inv_alpha * bg.c[1]) >> 8);
		out.c[2] = (uint8_t)((alpha * fg.c[2] + inv_alpha * bg.c[2]) >> 8);
		out.c[3] = 0xFF;

		return out.l;
	}

	template <typename T>
	Vector<Ref<Image>> _generate_seamless_image(Vector<Ref<Image>> p_src, int p_width, int p_height,
		int p_depth, bool p_invert, real_t p_blend_skirt) const
	{
		ERR_FAIL_COND_V(p_blend_skirt < 0, Vector<Ref<Image>>());

		int skirt_width = MAX(1, p_width * p_blend_skirt);
		int skirt_height = MAX(1, p_height * p_blend_skirt);
		int src_width = p_width + skirt_width;
		int src_height = p_height + skirt_height;
		int half_width = p_width * 0.5;
		int half_height = p_height * 0.5;
		int skirt_edge_x = half_width + skirt_width;
		int skirt_edge_y = half_height + skirt_height;

		Image::Format format = p_src[0]->get_format();
		int pixel_size = Image::get_format_pixel_size(format);

		Vector<Ref<Image>> images;
		images.resize(p_src.size());

		// First blend across x and y for all slices.
		for (int d = 0; d < images.size(); d++) {
			Vector<uint8_t> dest;
			dest.resize(p_width * p_height * pixel_size);

			img_buff<T> rd_src = {(T*)p_src[d]->get_data().ptr(), src_width, src_height, half_width,
				half_height, p_width, p_height};

			// `wr` is setup for straight x/y coordinate array access.
			img_buff<T> wr = {(T*)dest.ptrw(), p_width, p_height, 0, 0, 0, 0};
			// `rd_dest` is a readable pointer to `wr`, i.e. what has already been written to the
			// output buffer.
			img_buff<T> rd_dest = {(T*)dest.ptr(), p_width, p_height, 0, 0, 0, 0};

			// Swap the quadrants to make edges seamless.
			for (int y = 0; y < p_height; y++) {
				for (int x = 0; x < p_width; x++) {
					wr(x, y) = rd_src(x, y, img_buff<T>::ALT_XY);
				}
			}

			// Blend the vertical skirt over the middle seam.
			for (int x = half_width; x < skirt_edge_x; x++) {
				int alpha = 255 * (1 - Math::smoothstep(
										   0.1f, 0.9f, float(x - half_width) / float(skirt_width)));
				for (int y = 0; y < p_height; y++) {
					// Skip the center square
					if (y == half_height) {
						y = skirt_edge_y - 1;
					}
					else {
						wr(x, y) =
							_alpha_blend<T>(rd_dest(x, y), rd_src(x, y, img_buff<T>::ALT_Y), alpha);
					}
				}
			}

			// Blend the horizontal skirt over the middle seam.
			for (int y = half_height; y < skirt_edge_y; y++) {
				int alpha = 255 * (1 - Math::smoothstep(0.1f, 0.9f,
										   float(y - half_height) / float(skirt_height)));
				for (int x = 0; x < p_width; x++) {
					// Skip the center square
					if (x == half_width) {
						x = skirt_edge_x - 1;
					}
					else {
						wr(x, y) =
							_alpha_blend<T>(rd_dest(x, y), rd_src(x, y, img_buff<T>::ALT_X), alpha);
					}
				}
			}

			// Fill in the center square.
			for (int y = half_height; y < skirt_edge_y; y++) {
				for (int x = half_width; x < skirt_edge_x; x++) {
					int xpos = 255 * (1 - Math::smoothstep(0.1f, 0.9f,
											  float(x - half_width) / float(skirt_width)));
					int ypos = 255 * (1 - Math::smoothstep(0.1f, 0.9f,
											  float(y - half_height) / float(skirt_height)));

					T top_blend = _alpha_blend<T>(
						rd_src(x, y, img_buff<T>::ALT_X), rd_src(x, y, img_buff<T>::DEFAULT), xpos);
					T bottom_blend = _alpha_blend<T>(
						rd_src(x, y, img_buff<T>::ALT_XY), rd_src(x, y, img_buff<T>::ALT_Y), xpos);
					wr(x, y) = _alpha_blend<T>(bottom_blend, top_blend, ypos);
				}
			}
			Ref<Image> image = memnew(Image(p_width, p_height, false, format, dest));
			p_src.write[d].unref();
			images.write[d] = image;
		}

		// Now blend across z.
		if (p_depth > 1) {
			int skirt_depth = MAX(1, p_depth * p_blend_skirt);
			int half_depth = p_depth * 0.5;
			int skirt_edge_z = half_depth + skirt_depth;

			// Swap halves on depth.
			for (int i = 0; i < half_depth; i++) {
				Ref<Image> img = images[i];
				images.write[i] = images[i + half_depth];
				images.write[i + half_depth] = img;
			}

			Vector<Ref<Image>> new_images = images;
			new_images.resize(p_depth);

			// Scale seamless generation to third dimension.
			for (int z = half_depth; z < skirt_edge_z; z++) {
				int alpha = 255 * (1 - Math::smoothstep(
										   0.1f, 0.9f, float(z - half_depth) / float(skirt_depth)));

				Vector<uint8_t> img = images[z % p_depth]->get_data();
				Vector<uint8_t> skirt = images[(z - half_depth) + p_depth]->get_data();

				Vector<uint8_t> dest;
				dest.resize(images[0]->get_width() * images[0]->get_height() *
							Image::get_format_pixel_size(images[0]->get_format()));

				for (int i = 0; i < img.size(); i++) {
					uint8_t fg = skirt[i];
					uint8_t bg = img[i];

					uint16_t a = alpha + 1;
					uint16_t inv_a = 256 - alpha;

					dest.write[i] = (uint8_t)((a * fg + inv_a * bg) >> 8);
				}

				Ref<Image> new_image = memnew(Image(images[0]->get_width(), images[0]->get_height(),
					false, images[0]->get_format(), dest));
				new_images.write[z % p_depth] = new_image;
			}
			return new_images;
		}
		return images;
	}

	_FastNoiseLite _noise;
	_FastNoiseLite _domain_warp_noise;

	Vector3 offset;
	NoiseType noise_type = TYPE_SIMPLEX_SMOOTH;

	int seed = 0;
	real_t frequency = 0.01;

	// Fractal specific.
	FractalType fractal_type = FRACTAL_FBM;
	int fractal_octaves = 5;
	real_t fractal_lacunarity = 2;
	real_t fractal_gain = 0.5;
	real_t fractal_weighted_strength = 0;
	real_t fractal_ping_pong_strength = 2;

	// Cellular specific.
	CellularDistanceFunction cellular_distance_function = DISTANCE_EUCLIDEAN;
	CellularReturnType cellular_return_type = RETURN_DISTANCE;
	real_t cellular_jitter = 1.0;

	// Domain warp specific.
	bool domain_warp_enabled = false;
	DomainWarpType domain_warp_type = DOMAIN_WARP_SIMPLEX;
	real_t domain_warp_amplitude = 30.0;
	real_t domain_warp_frequency = 0.05;
	DomainWarpFractalType domain_warp_fractal_type = DOMAIN_WARP_FRACTAL_PROGRESSIVE;
	int domain_warp_fractal_octaves = 5;
	real_t domain_warp_fractal_lacunarity = 6;
	real_t domain_warp_fractal_gain = 0.5;

	_FastNoiseLite::FractalType _convert_domain_warp_fractal_type_enum(
		DomainWarpFractalType p_domain_warp_fractal_type);

public:
	FastNoiseLite();
	~FastNoiseLite();

	// General noise settings.

	void set_noise_type(NoiseType p_noise_type);
	NoiseType get_noise_type() const;

	void set_seed(int p_seed);
	int get_seed() const;

	void set_frequency(real_t p_freq);
	real_t get_frequency() const;

	void set_offset(Vector3 p_offset);
	Vector3 get_offset() const;

	// Fractal specific.

	void set_fractal_type(FractalType p_type);
	FractalType get_fractal_type() const;

	void set_fractal_octaves(int p_octaves);
	int get_fractal_octaves() const;

	void set_fractal_lacunarity(real_t p_lacunarity);
	real_t get_fractal_lacunarity() const;

	void set_fractal_gain(real_t p_gain);
	real_t get_fractal_gain() const;

	void set_fractal_weighted_strength(real_t p_weighted_strength);
	real_t get_fractal_weighted_strength() const;

	void set_fractal_ping_pong_strength(real_t p_ping_pong_strength);
	real_t get_fractal_ping_pong_strength() const;

	// Cellular specific.

	void set_cellular_distance_function(CellularDistanceFunction p_func);
	CellularDistanceFunction get_cellular_distance_function() const;

	void set_cellular_return_type(CellularReturnType p_ret);
	CellularReturnType get_cellular_return_type() const;

	void set_cellular_jitter(real_t p_jitter);
	real_t get_cellular_jitter() const;

	// Domain warp specific.

	void set_domain_warp_enabled(bool p_enabled);
	bool is_domain_warp_enabled() const;

	void set_domain_warp_type(DomainWarpType p_domain_warp_type);
	DomainWarpType get_domain_warp_type() const;

	void set_domain_warp_amplitude(real_t p_amplitude);
	real_t get_domain_warp_amplitude() const;

	void set_domain_warp_frequency(real_t p_frequency);
	real_t get_domain_warp_frequency() const;

	void set_domain_warp_fractal_type(DomainWarpFractalType p_domain_warp_fractal_type);
	DomainWarpFractalType get_domain_warp_fractal_type() const;

	void set_domain_warp_fractal_octaves(int p_octaves);
	int get_domain_warp_fractal_octaves() const;

	void set_domain_warp_fractal_lacunarity(real_t p_lacunarity);
	real_t get_domain_warp_fractal_lacunarity() const;

	void set_domain_warp_fractal_gain(real_t p_gain);
	real_t get_domain_warp_fractal_gain() const;

	// Noise evaluation & image generation methods.
	real_t get_noise_1d(real_t p_x) const;

	real_t get_noise_2dv(Vector2 p_v) const;
	real_t get_noise_2d(real_t p_x, real_t p_y) const;

	real_t get_noise_3dv(Vector3 p_v) const;
	real_t get_noise_3d(real_t p_x, real_t p_y, real_t p_z) const;

	Vector<Ref<Image>> _get_image(int p_width, int p_height, int p_depth, bool p_invert = false,
		bool p_in_3d_space = false, bool p_normalize = true) const;
	Ref<Image> get_image(int p_width, int p_height, bool p_invert = false,
		bool p_in_3d_space = false, bool p_normalize = true) const;

	Vector<Ref<Image>> _get_seamless_image(int p_width, int p_height, int p_depth,
		bool p_invert = false, bool p_in_3d_space = false, real_t p_blend_skirt = 0.1,
		bool p_normalize = true) const;
	Ref<Image> get_seamless_image(int p_width, int p_height, bool p_invert = false,
		bool p_in_3d_space = false, real_t p_blend_skirt = 0.1, bool p_normalize = true) const;

	void _changed();
};

template <> uint8_t FastNoiseLite::_alpha_blend<uint8_t>(uint8_t p_bg, uint8_t p_fg, int p_alpha) const;





class MeshConvexDecompositionSettings
{
	VOLTAIRE_REFCOUNT_BODY(MeshConvexDecompositionSettings)
public:
	enum Mode : int
	{
		CONVEX_DECOMPOSITION_MODE_VOXEL = 0,
		CONVEX_DECOMPOSITION_MODE_TETRAHEDRON = 1
	};

private:
	Mode mode = CONVEX_DECOMPOSITION_MODE_VOXEL;

	/// Maximum concavity. [Range: 0.0 -> 1.0]
	real_t max_concavity = 1.0;
	/// Controls the bias toward clipping along symmetry planes. [Range: 0.0 -> 1.0]
	real_t symmetry_planes_clipping_bias = 0.05;
	/// Controls the bias toward clipping along revolution axes. [Range: 0.0 -> 1.0]
	real_t revolution_axes_clipping_bias = 0.05;
	real_t min_volume_per_convex_hull = 0.0001;
	/// Maximum number of voxels generated during the voxelization stage.
	uint32_t resolution = 10'000;
	uint32_t max_num_vertices_per_convex_hull = 32;
	/// Controls the granularity of the search for the "best" clipping plane.
	/// [Range: 1 -> 16]
	uint32_t plane_downsampling = 4;
	/// Controls the precision of the convex-hull generation process during the
	/// clipping plane selection stage.
	/// [Range: 1 -> 16]
	uint32_t convex_hull_downsampling = 4;
	/// enable/disable normalizing the mesh before applying the convex decomposition.
	bool normalize_mesh = false;

	bool convex_hull_approximation = true;
	/// This is the maximum number of convex hulls to produce from the merge operation.
	uint32_t max_convex_hulls = 1;
	bool project_hull_vertices = true;

protected:

public:
	void set_max_concavity(real_t p_max_concavity);
	real_t get_max_concavity() const;

	void set_symmetry_planes_clipping_bias(real_t p_symmetry_planes_clipping_bias);
	real_t get_symmetry_planes_clipping_bias() const;

	void set_revolution_axes_clipping_bias(real_t p_revolution_axes_clipping_bias);
	real_t get_revolution_axes_clipping_bias() const;

	void set_min_volume_per_convex_hull(real_t p_min_volume_per_convex_hull);
	real_t get_min_volume_per_convex_hull() const;

	void set_resolution(uint32_t p_resolution);
	uint32_t get_resolution() const;

	void set_max_num_vertices_per_convex_hull(uint32_t p_max_num_vertices_per_convex_hull);
	uint32_t get_max_num_vertices_per_convex_hull() const;

	void set_plane_downsampling(uint32_t p_plane_downsampling);
	uint32_t get_plane_downsampling() const;

	void set_convex_hull_downsampling(uint32_t p_convex_hull_downsampling);
	uint32_t get_convex_hull_downsampling() const;

	void set_normalize_mesh(bool p_normalize_mesh);
	bool get_normalize_mesh() const;

	void set_mode(Mode p_mode);
	Mode get_mode() const;

	void set_convex_hull_approximation(bool p_convex_hull_approximation);
	bool get_convex_hull_approximation() const;

	void set_max_convex_hulls(uint32_t p_max_convex_hulls);
	uint32_t get_max_convex_hulls() const;

	void set_project_hull_vertices(bool p_project_hull_vertices);
	bool get_project_hull_vertices() const;
};


class NavigationMeshSourceGeometryData2D : public Resource
{
public:
	RWLock geometry_rwlock;

	Vector<Vector<Vector2>> traversable_outlines;
	Vector<Vector<Vector2>> obstruction_outlines;

	Rect2 bounds;
	bool bounds_dirty = true;

	using ProjectedObstruction = Pair<Pair<Vector<float>, bool>, Pair<float, float>>;

	Vector<ProjectedObstruction> _projected_obstructions;

	void _set_traversable_outlines(const Vector<Vector<Vector2>>& p_traversable_outlines);
	const Vector<Vector<Vector2>>& _get_traversable_outlines() const;

	void _set_obstruction_outlines(const Vector<Vector<Vector2>>& p_obstruction_outlines);
	const Vector<Vector<Vector2>>& _get_obstruction_outlines() const;

	void _add_traversable_outline(const Vector<Vector2>& p_shape_outline);
	void _add_obstruction_outline(const Vector<Vector2>& p_shape_outline);

	// kept root node transform here on the geometry data
	// if we add this transform to all exposed functions we need to break comp on all functions
	// later when navmesh changes from global transform to relative to navregion but if it stays
	// here we can just remove it and change the internal functions only
	Transform2D root_node_transform;

	void add_traversable_outline(const PackedVector2Array& p_shape_outline);
	void add_obstruction_outline(const PackedVector2Array& p_shape_outline);

	bool has_data();
	void clear();
	void clear_projected_obstructions();

	void add_projected_obstruction(const Vector<Vector2>& p_vertices, bool p_carve);
	Vector<ProjectedObstruction> _get_projected_obstructions() const;

	void merge(const Ref<NavigationMeshSourceGeometryData2D>& p_other_geometry);

	void set_data(const Vector<Vector<Vector2>>& p_traversable_outlines,
		const Vector<Vector<Vector2>>& p_obstruction_outlines,
		Vector<ProjectedObstruction>& p_projected_obstructions);
	void get_data(Vector<Vector<Vector2>>& r_traversable_outlines,
		Vector<Vector<Vector2>>& r_obstruction_outlines,
		Vector<ProjectedObstruction>& r_projected_obstructions);

	Rect2 get_bounds();

	~NavigationMeshSourceGeometryData2D() { clear(); }
};

class LightmapRaycaster
{
	VOLTAIRE_REFCOUNT_BODY(LightmapRaycaster)
public:
	struct EmbreeState;

private:
	EmbreeState* embree_state = nullptr;

public:
	// Compatible with embree4 rays.
	struct alignas(16) Ray
	{
		const static unsigned int INVALID_GEOMETRY_ID = ((unsigned int)-1); // from rtcore_common.h

		/*! Default construction does nothing. */
		_FORCE_INLINE_ Ray() : geomID(INVALID_GEOMETRY_ID) {}

		/*! Constructs a ray from origin, direction, and ray segment. Near
		 *  has to be smaller than far. */
		_FORCE_INLINE_ Ray(const Vector3& p_org, const Vector3& p_dir, float p_tnear = 0.0f,
			float p_tfar = Math::INF)
			: org(p_org), tnear(p_tnear), dir(p_dir), time(0.0f), tfar(p_tfar), mask(-1), u(0.0),
			  v(0.0), primID(INVALID_GEOMETRY_ID), geomID(INVALID_GEOMETRY_ID),
			  instID(INVALID_GEOMETRY_ID)
		{
		}

		/*! Tests if we hit something. */
		_FORCE_INLINE_ explicit operator bool() const { return geomID != INVALID_GEOMETRY_ID; }

	public:
		Vector3 org;		//!< Ray origin + tnear
		float tnear;		//!< Start of ray segment
		Vector3 dir;		//!< Ray direction + tfar
		float time;			//!< Time of this ray for motion blur.
		float tfar;			//!< End of ray segment
		unsigned int mask;	//!< used to mask out objects during traversal
		unsigned int id;	//!< ray ID
		unsigned int flags; //!< ray flags

		Vector3 normal;		 //!< Not normalized geometry normal
		float u;			 //!< Barycentric u coordinate of hit
		float v;			 //!< Barycentric v coordinate of hit
		unsigned int primID; //!< primitive ID
		unsigned int geomID; //!< geometry ID
		unsigned int instID; //!< instance ID
	};

	bool intersect(Ray& p_ray);
	void intersect(Vector<Ray>& r_rays);

	void add_mesh(const Vector<Vector3>& p_vertices, const Vector<Vector3>& p_normals,
		const Vector<Vector2>& p_uv2s, unsigned int p_id);
	void set_mesh_alpha_texture(Ref<Image> p_alpha_texture, unsigned int p_id);
	void commit();

	void set_mesh_filter(const HashSet<int>& p_mesh_ids);
	void clear_mesh_filter();

	static Ref<LightmapRaycaster> create();

	LightmapRaycaster();
	~LightmapRaycaster();
};




struct PhysicsShapeResult
{
	RID rid;
	int shape = 0;
};


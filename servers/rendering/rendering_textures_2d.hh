/**************************************************************************/
/*  rendering_textures_2d.hh                                              */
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

#ifndef SERVERS_DISPLAY_SERVER_H
#include "servers/display/display_server.hh"
#endif

#ifndef SERVERS_RENDERING_MATERIALS_RD_H
#include "servers/rendering/rendering_materials_rd.hh"
#endif

#ifndef SERVERS_RENDERING_TEXTURES_2D_H
#define SERVERS_RENDERING_TEXTURES_2D_H

#include <thirdparty/misc/ok_color.h>
#include "core/io/ip.hh"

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

class GradientTexture2D final : public Texture2D
{
public:
	enum Fill
	{
		FILL_LINEAR,
		FILL_RADIAL,
		FILL_SQUARE,
		FILL_CONIC,
	};

	enum Repeat
	{
		REPEAT_NONE,
		REPEAT,
		REPEAT_MIRROR,
	};

private:
	Ref<Gradient> gradient;
	mutable RID texture;

	int width = 64;
	int height = 64;

	bool is_1d = false;
	bool use_hdr = false;

	Vector2 fill_from;
	Vector2 fill_to = Vector2(1, 0);

	Fill fill = FILL_LINEAR;
	Repeat repeat = REPEAT_NONE;

	float _get_gradient_offset_at(int x, int y) const;

	mutable bool update_pending = false;
	void _queue_update();
	void _update() const;

public:
	void set_gradient(Ref<Gradient> p_gradient);
	Ref<Gradient> get_gradient() const;

	void set_width(int p_width);
	virtual int get_width() const override;
	void set_height(int p_height);
	virtual int get_height() const override;

	bool is_1d_texture() const { return is_1d; }

	void set_use_hdr(bool p_enabled);
	bool is_using_hdr() const;

	void set_fill(Fill p_fill);
	Fill get_fill() const;
	void set_fill_from(Vector2 p_fill_from);
	Vector2 get_fill_from() const;
	void set_fill_to(Vector2 p_fill_to);
	Vector2 get_fill_to() const;

	void set_repeat(Repeat p_repeat);
	Repeat get_repeat() const;

	virtual RID get_rid() const override;

	virtual bool has_alpha() const override { return true; }

	virtual Ref<Image> get_image() const override;
	void update_now() const;

	explicit GradientTexture2D(bool p_1d = false);
	virtual ~GradientTexture2D();
};

#include "core/io/ip.hh"

class Sky;

class Environment : public Resource
{
public:
	enum BGMode
	{
		BG_CLEAR_COLOR,
		BG_COLOR,
		BG_SKY,
		BG_CANVAS,
		BG_KEEP,
		BG_CAMERA_FEED,
		BG_MAX
	};

	enum AmbientSource
	{
		AMBIENT_SOURCE_BG,
		AMBIENT_SOURCE_DISABLED,
		AMBIENT_SOURCE_COLOR,
		AMBIENT_SOURCE_SKY,
	};

	enum ReflectionSource
	{
		REFLECTION_SOURCE_BG,
		REFLECTION_SOURCE_DISABLED,
		REFLECTION_SOURCE_SKY,
	};

	enum ToneMapper
	{
		TONE_MAPPER_LINEAR,
		TONE_MAPPER_REINHARDT,
		TONE_MAPPER_FILMIC,
		TONE_MAPPER_ACES,
		TONE_MAPPER_AGX,
	};

	enum SDFGIYScale
	{
		SDFGI_Y_SCALE_50_PERCENT,
		SDFGI_Y_SCALE_75_PERCENT,
		SDFGI_Y_SCALE_100_PERCENT,
	};

	enum FogMode
	{
		FOG_MODE_EXPONENTIAL,
		FOG_MODE_DEPTH,
	};

	enum GlowBlendMode
	{
		GLOW_BLEND_MODE_ADDITIVE,
		GLOW_BLEND_MODE_SCREEN,
		GLOW_BLEND_MODE_SOFTLIGHT,
		GLOW_BLEND_MODE_REPLACE,
		GLOW_BLEND_MODE_MIX,
	};

private:
	RID environment;

	// Background
	BGMode bg_mode = BG_CLEAR_COLOR;
	Ref<Sky> bg_sky;
	float bg_sky_custom_fov = 0.0;
	Vector3 bg_sky_rotation;
	Color bg_color;
	int bg_canvas_max_layer = 0;
	int bg_camera_feed_id = 1;
	float bg_energy_multiplier = 1.0;
	float bg_intensity = 30000.0; // Measured in nits or candela/m^2
	void _update_bg_energy();

	// Ambient light
	Color ambient_color;
	AmbientSource ambient_source = AMBIENT_SOURCE_BG;
	float ambient_energy = 1.0;
	float ambient_sky_contribution = 1.0;
	ReflectionSource reflection_source = REFLECTION_SOURCE_BG;
	void _update_ambient_light();

	// Tonemap
	ToneMapper tone_mapper = TONE_MAPPER_LINEAR;
	float tonemap_exposure = 1.0;
	float tonemap_white = 1.0;
	float tonemap_agx_white = 16.29;   // Default to Blender's AgX white.
	float tonemap_agx_contrast = 1.25; // Default to approximately Blender's AgX contrast.
	void _update_tonemap();

	// SSR
	bool ssr_enabled = false;
	int ssr_max_steps = 64;
	float ssr_fade_in = 0.15;
	float ssr_fade_out = 2.0;
	float ssr_depth_tolerance = 0.5;
	void _update_ssr();

	// SSAO
	bool ssao_enabled = false;
	float ssao_radius = 1.0;
	float ssao_intensity = 2.0;
	float ssao_power = 1.5;
	float ssao_detail = 0.5;
	float ssao_horizon = 0.06;
	float ssao_sharpness = 0.98;
	float ssao_direct_light_affect = 0.0;
	float ssao_ao_channel_affect = 0.0;
	void _update_ssao();

	// SSIL
	bool ssil_enabled = false;
	float ssil_radius = 5.0;
	float ssil_intensity = 1.0;
	float ssil_sharpness = 0.98;
	float ssil_normal_rejection = 1.0;

	void _update_ssil();

	// SDFGI
	bool sdfgi_enabled = false;
	int sdfgi_cascades = 4;
	float sdfgi_min_cell_size = 0.2;
	SDFGIYScale sdfgi_y_scale = SDFGI_Y_SCALE_75_PERCENT;
	bool sdfgi_use_occlusion = false;
	float sdfgi_bounce_feedback = 0.5;
	bool sdfgi_read_sky_light = true;
	float sdfgi_energy = 1.0;
	float sdfgi_normal_bias = 1.1;
	float sdfgi_probe_bias = 1.1;
	void _update_sdfgi();

	// Glow
	bool glow_enabled = false;
	Vector<float> glow_levels;
	bool glow_normalize_levels = false;
	float glow_intensity = 0.3;
	float glow_strength = 1.0;
	float glow_mix = 0.05;
	float glow_bloom = 0.0;
	GlowBlendMode glow_blend_mode = GLOW_BLEND_MODE_SCREEN;
	float glow_hdr_bleed_threshold = 1.0;
	float glow_hdr_bleed_scale = 2.0;
	float glow_hdr_luminance_cap = 12.0;
	float glow_map_strength = 0.8f;
	Ref<Texture> glow_map;
	void _update_glow();

	// Fog
	bool fog_enabled = false;
	FogMode fog_mode = FOG_MODE_EXPONENTIAL;
	Color fog_light_color = Color(0.518, 0.553, 0.608);
	float fog_light_energy = 1.0;
	float fog_sun_scatter = 0.0;
	float fog_density = 0.01;
	float fog_height = 0.0;
	float fog_height_density = 0.0; // can be negative to invert effect
	float fog_aerial_perspective = 0.0;
	float fog_sky_affect = 1.0;

	void _update_fog();

	// Depth Fog
	float fog_depth_curve = 1.0;
	float fog_depth_begin = 10.0;
	float fog_depth_end = 100.0;

	void _update_fog_depth();

	// Volumetric Fog
	bool volumetric_fog_enabled = false;
	float volumetric_fog_density = 0.05;
	Color volumetric_fog_albedo = Color(1.0, 1.0, 1.0);
	Color volumetric_fog_emission = Color(0.0, 0.0, 0.0);
	float volumetric_fog_emission_energy = 1.0;
	float volumetric_fog_anisotropy = 0.2;
	float volumetric_fog_length = 64.0;
	float volumetric_fog_detail_spread = 2.0;
	float volumetric_fog_gi_inject = 1.0;
	float volumetric_fog_ambient_inject = 0.0;
	float volumetric_fog_sky_affect = 1.0;
	bool volumetric_fog_temporal_reproject = true;
	float volumetric_fog_temporal_reproject_amount = 0.9;
	void _update_volumetric_fog();

	// Adjustment
	bool adjustment_enabled = false;
	float adjustment_brightness = 1.0;
	float adjustment_contrast = 1.0;
	float adjustment_saturation = 1.0;
	bool use_1d_color_correction = true;
	Ref<Texture> adjustment_color_correction;
	void _update_adjustment();

protected:

public:
	virtual RID get_rid() const override;

	// Background
	void set_background(BGMode p_bg);
	BGMode get_background() const;
	void set_sky(const Ref<Sky>& p_sky);
	Ref<Sky> get_sky() const;
	void set_sky_custom_fov(float p_scale);
	float get_sky_custom_fov() const;
	void set_sky_rotation(const Vector3& p_rotation);
	Vector3 get_sky_rotation() const;
	void set_bg_color(const Color& p_color);
	Color get_bg_color() const;
	void set_bg_energy_multiplier(float p_energy);
	float get_bg_energy_multiplier() const;
	void set_bg_intensity(float p_energy);
	float get_bg_intensity() const;
	void set_canvas_max_layer(int p_max_layer);
	int get_canvas_max_layer() const;
	void set_camera_feed_id(int p_id);
	int get_camera_feed_id() const;

	// Ambient light
	void set_ambient_light_color(const Color& p_color);
	Color get_ambient_light_color() const;
	void set_ambient_source(AmbientSource p_source);
	AmbientSource get_ambient_source() const;
	void set_ambient_light_energy(float p_energy);
	float get_ambient_light_energy() const;
	void set_ambient_light_sky_contribution(float p_ratio);
	float get_ambient_light_sky_contribution() const;
	void set_reflection_source(ReflectionSource p_source);
	ReflectionSource get_reflection_source() const;

	// Tonemap
	void set_tonemapper(ToneMapper p_tone_mapper);
	ToneMapper get_tonemapper() const;
	void set_tonemap_exposure(float p_exposure);
	float get_tonemap_exposure() const;
	void set_tonemap_white(float p_white);
	float get_tonemap_white() const;
	void set_tonemap_agx_white(float p_white);
	float get_tonemap_agx_white() const;
	void set_tonemap_agx_contrast(float p_agx_contrast);
	float get_tonemap_agx_contrast() const;

	// SSR
	void set_ssr_enabled(bool p_enabled);
	bool is_ssr_enabled() const;
	void set_ssr_max_steps(int p_steps);
	int get_ssr_max_steps() const;
	void set_ssr_fade_in(float p_fade_in);
	float get_ssr_fade_in() const;
	void set_ssr_fade_out(float p_fade_out);
	float get_ssr_fade_out() const;
	void set_ssr_depth_tolerance(float p_depth_tolerance);
	float get_ssr_depth_tolerance() const;

	// SSAO
	void set_ssao_enabled(bool p_enabled);
	bool is_ssao_enabled() const;
	void set_ssao_radius(float p_radius);
	float get_ssao_radius() const;
	void set_ssao_intensity(float p_intensity);
	float get_ssao_intensity() const;
	void set_ssao_power(float p_power);
	float get_ssao_power() const;
	void set_ssao_detail(float p_detail);
	float get_ssao_detail() const;
	void set_ssao_horizon(float p_horizon);
	float get_ssao_horizon() const;
	void set_ssao_sharpness(float p_sharpness);
	float get_ssao_sharpness() const;
	void set_ssao_direct_light_affect(float p_direct_light_affect);
	float get_ssao_direct_light_affect() const;
	void set_ssao_ao_channel_affect(float p_ao_channel_affect);
	float get_ssao_ao_channel_affect() const;

	// SSIL
	void set_ssil_enabled(bool p_enabled);
	bool is_ssil_enabled() const;
	void set_ssil_radius(float p_radius);
	float get_ssil_radius() const;
	void set_ssil_intensity(float p_intensity);
	float get_ssil_intensity() const;
	void set_ssil_sharpness(float p_sharpness);
	float get_ssil_sharpness() const;
	void set_ssil_normal_rejection(float p_normal_rejection);
	float get_ssil_normal_rejection() const;

	// SDFGI
	void set_sdfgi_enabled(bool p_enabled);
	bool is_sdfgi_enabled() const;
	void set_sdfgi_cascades(int p_cascades);
	int get_sdfgi_cascades() const;
	void set_sdfgi_min_cell_size(float p_size);
	float get_sdfgi_min_cell_size() const;
	void set_sdfgi_max_distance(float p_distance);
	float get_sdfgi_max_distance() const;
	void set_sdfgi_cascade0_distance(float p_distance);
	float get_sdfgi_cascade0_distance() const;
	void set_sdfgi_y_scale(SDFGIYScale p_y_scale);
	SDFGIYScale get_sdfgi_y_scale() const;
	void set_sdfgi_use_occlusion(bool p_enabled);
	bool is_sdfgi_using_occlusion() const;
	void set_sdfgi_bounce_feedback(float p_amount);
	float get_sdfgi_bounce_feedback() const;
	void set_sdfgi_read_sky_light(bool p_enabled);
	bool is_sdfgi_reading_sky_light() const;
	void set_sdfgi_energy(float p_energy);
	float get_sdfgi_energy() const;
	void set_sdfgi_normal_bias(float p_bias);
	float get_sdfgi_normal_bias() const;
	void set_sdfgi_probe_bias(float p_bias);
	float get_sdfgi_probe_bias() const;

	// Glow
	void set_glow_enabled(bool p_enabled);
	bool is_glow_enabled() const;
	void set_glow_level(int p_level, float p_intensity);
	float get_glow_level(int p_level) const;
	void set_glow_normalized(bool p_normalized);
	bool is_glow_normalized() const;
	void set_glow_intensity(float p_intensity);
	float get_glow_intensity() const;
	void set_glow_strength(float p_strength);
	float get_glow_strength() const;
	void set_glow_mix(float p_mix);
	float get_glow_mix() const;
	void set_glow_bloom(float p_threshold);
	float get_glow_bloom() const;
	void set_glow_blend_mode(GlowBlendMode p_mode);
	GlowBlendMode get_glow_blend_mode() const;
	void set_glow_hdr_bleed_threshold(float p_threshold);
	float get_glow_hdr_bleed_threshold() const;
	void set_glow_hdr_bleed_scale(float p_scale);
	float get_glow_hdr_bleed_scale() const;
	void set_glow_hdr_luminance_cap(float p_amount);
	float get_glow_hdr_luminance_cap() const;
	void set_glow_map_strength(float p_strength);
	float get_glow_map_strength() const;
	void set_glow_map(Ref<Texture> p_glow_map);
	Ref<Texture> get_glow_map() const;

	// Fog

	void set_fog_enabled(bool p_enabled);
	bool is_fog_enabled() const;
	void set_fog_mode(FogMode p_mode);
	FogMode get_fog_mode() const;
	void set_fog_light_color(const Color& p_light_color);
	Color get_fog_light_color() const;
	void set_fog_light_energy(float p_amount);
	float get_fog_light_energy() const;
	void set_fog_sun_scatter(float p_amount);
	float get_fog_sun_scatter() const;

	void set_fog_density(float p_amount);
	float get_fog_density() const;
	void set_fog_height(float p_amount);
	float get_fog_height() const;
	void set_fog_height_density(float p_amount);
	float get_fog_height_density() const;
	void set_fog_aerial_perspective(float p_aerial_perspective);
	float get_fog_aerial_perspective() const;
	void set_fog_sky_affect(float p_sky_affect);
	float get_fog_sky_affect() const;

	// Depth Fog
	void set_fog_depth_curve(float p_curve);
	float get_fog_depth_curve() const;
	void set_fog_depth_begin(float p_begin);
	float get_fog_depth_begin() const;
	void set_fog_depth_end(float p_end);
	float get_fog_depth_end() const;

	// Volumetric Fog
	void set_volumetric_fog_enabled(bool p_enable);
	bool is_volumetric_fog_enabled() const;
	void set_volumetric_fog_density(float p_density);
	float get_volumetric_fog_density() const;
	void set_volumetric_fog_albedo(Color p_color);
	Color get_volumetric_fog_albedo() const;
	void set_volumetric_fog_emission(Color p_color);
	Color get_volumetric_fog_emission() const;
	void set_volumetric_fog_emission_energy(float p_begin);
	float get_volumetric_fog_emission_energy() const;
	void set_volumetric_fog_anisotropy(float p_anisotropy);
	float get_volumetric_fog_anisotropy() const;
	void set_volumetric_fog_length(float p_length);
	float get_volumetric_fog_length() const;
	void set_volumetric_fog_detail_spread(float p_detail_spread);
	float get_volumetric_fog_detail_spread() const;
	void set_volumetric_fog_gi_inject(float p_gi_inject);
	float get_volumetric_fog_gi_inject() const;
	void set_volumetric_fog_ambient_inject(float p_ambient_inject);
	float get_volumetric_fog_ambient_inject() const;
	void set_volumetric_fog_sky_affect(float p_sky_affect);
	float get_volumetric_fog_sky_affect() const;
	void set_volumetric_fog_temporal_reprojection_enabled(bool p_enable);
	bool is_volumetric_fog_temporal_reprojection_enabled() const;
	void set_volumetric_fog_temporal_reprojection_amount(float p_amount);
	float get_volumetric_fog_temporal_reprojection_amount() const;

	// Adjustment
	void set_adjustment_enabled(bool p_enabled);
	bool is_adjustment_enabled() const;
	void set_adjustment_brightness(float p_brightness);
	float get_adjustment_brightness() const;
	void set_adjustment_contrast(float p_contrast);
	float get_adjustment_contrast() const;
	void set_adjustment_saturation(float p_saturation);
	float get_adjustment_saturation() const;
	void set_adjustment_color_correction(Ref<Texture> p_color_correction);
	Ref<Texture> get_adjustment_color_correction() const;

	Environment();
	~Environment();
};

#include "core/io/ip.hh"

class RenderDataRD;

/* Compositor Effect */

class CompositorEffect : public Resource
{
public:
	enum EffectCallbackType
	{
		EFFECT_CALLBACK_TYPE_PRE_OPAQUE,
		EFFECT_CALLBACK_TYPE_POST_OPAQUE,
		EFFECT_CALLBACK_TYPE_POST_SKY,
		EFFECT_CALLBACK_TYPE_PRE_TRANSPARENT,
		EFFECT_CALLBACK_TYPE_POST_TRANSPARENT,
		EFFECT_CALLBACK_TYPE_MAX
	};

private:
	RID rid;
	bool enabled = true;
	EffectCallbackType effect_callback_type = EFFECT_CALLBACK_TYPE_POST_TRANSPARENT;

	bool access_resolved_color = false;
	bool access_resolved_depth = false;
	bool needs_motion_vectors = false;
	bool needs_normal_roughness = false;
	bool needs_separate_specular = false;

protected:

	void _call_render_callback(int p_effect_callback_type, const RenderDataRD* p_render_data);

public:
	virtual RID get_rid() const override { return rid; }

	void set_enabled(bool p_enabled);
	bool get_enabled() const;

	void set_effect_callback_type(EffectCallbackType p_callback_type);
	EffectCallbackType get_effect_callback_type() const;

	void set_access_resolved_color(bool p_enabled);
	bool get_access_resolved_color() const;

	void set_access_resolved_depth(bool p_enabled);
	bool get_access_resolved_depth() const;

	void set_needs_motion_vectors(bool p_enabled);
	bool get_needs_motion_vectors() const;

	void set_needs_normal_roughness(bool p_enabled);
	bool get_needs_normal_roughness() const;

	void set_needs_separate_specular(bool p_enabled);
	bool get_needs_separate_specular() const;

	CompositorEffect();
	~CompositorEffect();
};

/* Compositor */

class Compositor : public Resource
{
private:
	RID compositor;

	// Compositor effects
	LocalVector<Ref<CompositorEffect>> effects;

protected:

public:
	virtual RID get_rid() const override { return compositor; }

	Compositor();
	~Compositor();
};

#include "core/io/ip.hh"

class Sky : public Resource
{
public:
	enum RadianceSize
	{
		RADIANCE_SIZE_32,
		RADIANCE_SIZE_64,
		RADIANCE_SIZE_128,
		RADIANCE_SIZE_256,
		RADIANCE_SIZE_512,
		RADIANCE_SIZE_1024,
		RADIANCE_SIZE_2048,
		RADIANCE_SIZE_MAX
	};

	enum ProcessMode
	{
		PROCESS_MODE_AUTOMATIC,
		PROCESS_MODE_QUALITY,
		PROCESS_MODE_INCREMENTAL,
		PROCESS_MODE_REALTIME
	};

private:
	RID sky;
	ProcessMode mode = PROCESS_MODE_AUTOMATIC;
	RadianceSize radiance_size = RADIANCE_SIZE_256;
	Ref<Material> sky_material;

protected:

public:
	void set_radiance_size(RadianceSize p_size);
	RadianceSize get_radiance_size() const;

	void set_process_mode(ProcessMode p_mode);
	ProcessMode get_process_mode() const;

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	virtual RID get_rid() const override;

	Sky();
	~Sky();
};

#include "core/os/mutex.hh"
#include "core/io/ip.hh"
#include "core/io/net_socket.hh"
#include "core/io/ip.hh"

template <typename T> class TypedArray;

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

class BitMap;

class ImageTexture final : public Texture2D
{
	using SVGData = FlatTuple<String, float, float, bool, bool, RID, HashMap<double, RID>, HashMap<Color, Color>, Size2, Size2>;

	using ScalingLevel = Pair<HashSet<ImageTexture*>, int32_t>;

	static Mutex svg_mutex;
	static HashMap<double, ScalingLevel> scaling_levels;

	mutable RID texture;
	Image::Format format = Image::FORMAT_L8;
	bool mipmaps = false;
	int w = 0;
	int h = 0;
	Size2 size_override;
	mutable Ref<BitMap> alpha_cache;
	bool image_stored = false;
	SVGData* svg_data = nullptr;

	SVGData* _ensure_svg_data();
	void _svg_remove_scale(double p_scale);
	RID _svg_ensure_scale(double p_scale) const;
	RID _svg_load_at_scale(double p_scale, bool p_set_size) const;
	void _svg_update_texture();
	void _svg_clear();
	void _svg_destroy();

protected:
	virtual void reload_from_file() override;

public:
	void set_image(const Ref<Image>& p_image);
	static Ref<ImageTexture> create_from_image(const Ref<Image>& p_image);
	static Ref<ImageTexture> create_from_string(const String& p_source, float p_scale = 1.0f,
		float p_saturation = 1.0f, const HashMap<Color, Color>& p_color_map = HashMap<Color, Color>());

	// SVG / DPI-aware scalable source mode (folded from DPITexture).
	bool is_svg() const { return svg_data != nullptr; }

	void set_source(const String& p_source);
	String get_source() const;

	void set_fix_alpha_border(bool p_enabled);
	bool get_fix_alpha_border() const;

	void set_premult_alpha(bool p_enabled);
	bool get_premult_alpha() const;

	void set_base_scale(float p_scale);
	float get_base_scale() const;

	void set_saturation(float p_saturation);
	float get_saturation() const;

	void set_color_map(const HashMap<Color, Color>& p_color_map);
	HashMap<Color, Color> get_color_map() const;

	static void reference_scaling_level(double p_scale);
	static void unreference_scaling_level(double p_scale);

	virtual Image::Format get_format() const override;

	void update(const Ref<Image>& p_image);
	Ref<Image> get_image() const override;

	int get_width() const override;
	int get_height() const override;

	virtual RID get_rid() const override;
	virtual RID get_scaled_rid() const override;

	bool has_alpha() const override;
	virtual void draw(RID p_canvas_item, const Point2& p_pos,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile = false,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = true) const override;

	void draw_msdf_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1), int p_outline_size = 0, float p_px_range = 1.0,
		float p_scale = 1.0) const;
	void draw_lcd_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1)) const;

	bool is_pixel_opaque(int p_x, int p_y) const override;

	void set_size_override(const Size2i& p_size);

	virtual void set_path(const String& p_path, bool p_take_over = false) override;

	ImageTexture() = default;
	~ImageTexture();
};

#include "core/os/mutex.hh"
#include "core/string/ustring.hh"

class AtlasTexture final : public Texture2D
{
public:
	enum
	{
		MAX_FRAMES = 256
	};

	using Frame = Pair<Ref<Texture2D>, float>;

private:

	using AnimData = FlatTuple<RWLock, RID, RID, LocalVector<Frame>, int, int, bool, bool, float, float, uint64_t>;

	Ref<Texture2D> atlas;
	Rect2 region;		  // Only for property value.
	Rect2 rounded_region; // Region with rounded size (image size is always integer).
	Rect2 margin;
	bool filter_clip = false;

	mutable AnimData* anim = nullptr;

	Rect2 _get_region_rect() const;
	AnimData* _ensure_anim();
	void _update_proxy() const;

public:
	virtual int get_width() const override;
	virtual int get_height() const override;
	virtual RID get_rid() const override;

	virtual bool has_alpha() const override;

	void set_atlas(const Ref<Texture2D>& p_atlas);
	Ref<Texture2D> get_atlas() const;

	void set_region(const Rect2& p_region);
	Rect2 get_region() const;

	void set_margin(const Rect2& p_margin);
	Rect2 get_margin() const;

	void set_filter_clip(const bool p_enable);
	bool has_filter_clip() const;

	// Animated frame sequence mode (folded from AnimatedTexture).
	bool is_animated() const { return anim != nullptr; }

	void set_frames(int p_frames);
	int get_frames() const;

	void set_current_frame(int p_frame);
	int get_current_frame() const;

	void set_pause(bool p_pause);
	bool get_pause() const;

	void set_one_shot(bool p_one_shot);
	bool get_one_shot() const;

	void set_frame_texture(int p_frame, const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_frame_texture(int p_frame) const;

	void set_frame_duration(int p_frame, float p_duration);
	float get_frame_duration(int p_frame) const;

	void set_speed_scale(float p_scale);
	float get_speed_scale() const;

	virtual void draw(RID p_canvas_item, const Point2& p_pos,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile = false,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = true) const override;
	virtual bool get_rect_region(const Rect2& p_rect, const Rect2& p_src_rect, Rect2& r_rect,
		Rect2& r_src_rect) const override;

	bool is_pixel_opaque(int p_x, int p_y) const override;

	virtual Ref<Image> get_image() const override;

	AtlasTexture() = default;
	~AtlasTexture();
};

class BitMap;

class CompressedTexture2D final : public Texture2D
{
public:
	enum DataFormat
	{
		DATA_FORMAT_IMAGE,
		DATA_FORMAT_PNG,
		DATA_FORMAT_WEBP,
		DATA_FORMAT_BASIS_UNIVERSAL,
	};

	enum PortableDataFormat
	{
		PORTABLE_DATA_FORMAT_UNDEFINED,
		PORTABLE_DATA_FORMAT_IMAGE,
		PORTABLE_DATA_FORMAT_PNG,
		PORTABLE_DATA_FORMAT_WEBP,
		PORTABLE_DATA_FORMAT_BASIS_UNIVERSAL,
	};

	enum CompressionMode
	{
		COMPRESSION_MODE_LOSSLESS,
		COMPRESSION_MODE_LOSSY,
		COMPRESSION_MODE_BASIS_UNIVERSAL,
		COMPRESSION_MODE_S3TC,
		COMPRESSION_MODE_ETC2,
		COMPRESSION_MODE_BPTC,
		COMPRESSION_MODE_ASTC,
	};

	enum
	{
		FORMAT_VERSION = 1
	};

	enum FormatBits
	{
		FORMAT_BIT_STREAM = 1 << 22,
		FORMAT_BIT_HAS_MIPMAPS = 1 << 23,
		FORMAT_BIT_DETECT_3D = 1 << 24,
		// FORMAT_BIT_DETECT_SRGB = 1 << 25,
		FORMAT_BIT_DETECT_NORMAL = 1 << 26,
		FORMAT_BIT_DETECT_ROUGNESS = 1 << 27,
	};

private:
	String path_to_file;
	mutable RID texture;
	Image::Format format = Image::FORMAT_L8;
	int w = 0;
	int h = 0;
	mutable Ref<BitMap> alpha_cache;

	// Portable inline compressed buffer fields (folded from PortableCompressedTexture2D).
	bool is_portable = false;
	CompressionMode compression_mode = COMPRESSION_MODE_LOSSLESS;
	static bool keep_all_compressed_buffers;
	bool keep_compressed_buffer = false;
	Vector<uint8_t> compressed_buffer;
	Size2 size_override;
	bool mipmaps = false;
	bool image_stored = false;
	Image::BasisUniversalPackerParams basisu_params;

	Error _load_data(const String& p_path, int& r_width, int& r_height, Ref<Image>& image,
		bool& r_request_3d, bool& r_request_normal, bool& r_request_roughness, int& mipmap_limit,
		int p_size_limit = 0);
	virtual void reload_from_file() override;

	static void _requested_3d(void* p_ud);
	static void _requested_roughness(void* p_ud, const String& p_normal_path,
		RSE::TextureDetectRoughnessChannel p_roughness_channel);
	static void _requested_normal(void* p_ud);

	Vector<uint8_t> _get_data() const;
	void _set_data(const Vector<uint8_t>& p_data);

public:
	static Ref<Image> load_image_from_file(Ref<FileAccess> p_file, int p_size_limit);

	typedef void (*TextureFormatRequestCallback)(const Ref<CompressedTexture2D>&);
	typedef void (*TextureFormatRoughnessRequestCallback)(const Ref<CompressedTexture2D>&,
		const String& p_normal_path, RSE::TextureDetectRoughnessChannel p_roughness_channel);

	static TextureFormatRequestCallback request_3d_callback;
	static TextureFormatRoughnessRequestCallback request_roughness_callback;
	static TextureFormatRequestCallback request_normal_callback;

	virtual Image::Format get_format() const override;
	Error load(const String& p_path);
	String get_load_path() const;

	// Portable compressed mode API (folded from PortableCompressedTexture2D).
	bool is_portable_texture() const { return is_portable; }
	CompressionMode get_compression_mode() const;
	void create_from_image(const Ref<Image>& p_image, CompressionMode p_compression_mode,
		bool p_normal_map = false, float p_lossy_quality = 0.8f);
	void update(const Ref<Image>& p_image);

	void set_size_override(const Size2& p_size);
	Size2 get_size_override() const;

	void set_keep_compressed_buffer(bool p_keep);
	bool is_keeping_compressed_buffer() const;

	void set_basisu_compressor_params(int p_uastc_level, float p_rdo_quality_loss);

	static void set_keep_all_compressed_buffers(bool p_keep);
	static bool is_keeping_all_compressed_buffers();

	int get_width() const override;
	int get_height() const override;
	virtual RID get_rid() const override;

	virtual void set_path(const String& p_path, bool p_take_over = false) override;

	virtual void draw(RID p_canvas_item, const Point2& p_pos,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile = false,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = true) const override;

	virtual bool is_pixel_opaque(int p_x, int p_y) const override;
	virtual bool has_alpha() const override;

	virtual Ref<Image> get_image() const override;

	CompressedTexture2D() = default;
	~CompressedTexture2D();
};

#include "core/io/net_socket.hh"

#include "core/io/net_socket.hh"

Error save_dds(const String &p_path, const Ref<Image> &p_img);
Vector<uint8_t> save_dds_buffer(const Ref<Image> &p_img);

#include <thirdparty/misc/FastNoiseLite.h>
#include "core/io/net_socket.hh"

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

class NoiseTexture2D final : public Texture2D
{
private:
	Ref<Image> image;

	bool first_time = true;
	bool update_queued = false;
	bool regen_queued = false;

	mutable RID texture;
	uint32_t flags = 0;

	Size2i size = Size2i(512, 512);
	bool invert = false;
	bool in_3d_space = false;
	bool generate_mipmaps = true;
	bool seamless = false;
	real_t seamless_blend_skirt = 0.1;
	bool as_normal_map = false;
	float bump_strength = 8.0;
	bool normalize = true;

	Ref<Gradient> color_ramp;
	Ref<FastNoiseLite> noise;

	void _thread_done(const Ref<Image>& p_image);
	void _thread_function();

	void _queue_update();
	Ref<Image> _generate_texture();
	void _update_texture();
	void _set_texture_image(const Ref<Image>& p_image);

	Ref<Image> _modulate_with_gradient(Ref<Image> p_image, Ref<Gradient> p_gradient);

public:
	void set_noise(Ref<FastNoiseLite> p_noise);
	Ref<FastNoiseLite> get_noise();

	void set_width(int p_width);
	void set_height(int p_height);

	void set_invert(bool p_invert);
	bool get_invert() const;

	void set_in_3d_space(bool p_enable);
	bool is_in_3d_space() const;

	void set_generate_mipmaps(bool p_enable);
	bool is_generating_mipmaps() const;

	void set_seamless(bool p_seamless);
	bool get_seamless();

	void set_seamless_blend_skirt(real_t p_blend_skirt);
	real_t get_seamless_blend_skirt();

	void set_as_normal_map(bool p_as_normal_map);
	bool is_normal_map();

	void set_bump_strength(float p_bump_strength);
	float get_bump_strength();

	void set_normalize(bool p_normalize);
	bool is_normalized() const;

	void set_color_ramp(const Ref<Gradient>& p_gradient);
	Ref<Gradient> get_color_ramp() const;

	int get_width() const override;
	int get_height() const override;

	virtual RID get_rid() const override;

	virtual bool has_alpha() const override { return false; }

	virtual Ref<Image> get_image() const override;

	NoiseTexture2D();
	virtual ~NoiseTexture2D() = default;
};

class ShaderPreprocessor
{
public:
	enum CompletionType
	{
		COMPLETION_TYPE_NONE,
		COMPLETION_TYPE_DIRECTIVE,
		COMPLETION_TYPE_PRAGMA_DIRECTIVE,
		COMPLETION_TYPE_PRAGMA,
		COMPLETION_TYPE_CONDITION,
		COMPLETION_TYPE_INCLUDE_PATH,
	};

	using FilePosition = ShaderLanguage::FilePosition;

	struct Region
	{
		String file;
		int from_line = -1;
		int to_line = -1;
		bool enabled = false;
		Region* parent = nullptr;
	};

private:
	using Token = Pair<char32_t, int>;

	// The real preprocessor that understands basic shader and preprocessor language syntax.
	class Tokenizer
	{
	public:
		String code;
		int line;
		int index;
		int size;
		LocalVector<Token> generated;

	private:
		void add_generated(const Token& p_t);
		char32_t next();

	public:
		int get_line() const;
		int get_index() const;
		char32_t peek();
		int consume_line_continuations(int p_offset);

		void get_and_clear_generated(LocalVector<char32_t>* r_out);
		void backtrack(char32_t p_what);
		LocalVector<Token> advance(char32_t p_what);
		void skip_whitespace();
		bool consume_empty_line();
		String get_identifier(bool* r_is_cursor = nullptr, bool p_started = false);
		String peek_identifier();
		Token get_token();

		Tokenizer(const String& p_code);
	};



	using Define = Pair<Pair<Vector<String>, String>, bool>;

	struct Branch
	{
		Vector<bool> conditions;
		Branch* parent = nullptr;
		bool else_defined = false;

		Branch() {}

		Branch(bool p_condition, Branch* p_parent) : parent(p_parent)
		{
			conditions.push_back(p_condition);
		}
	};

	struct State
	{
		RBMap<String, Define*> defines;
		List<Branch> branches;
		Branch* current_branch = nullptr;
		int condition_depth = 0;
		RBSet<String> includes;
		List<uint64_t> cyclic_include_hashes; // Holds code hash of includes.
		int include_depth = 0;
		String current_filename;
		String current_shader_type;
		String error;
		List<FilePosition> include_positions;
		bool save_regions = false;
		RBMap<String, List<Region>> regions;
		Region* previous_region = nullptr;
		bool disabled = false;
		CompletionType completion_type = COMPLETION_TYPE_NONE;
		HashSet<Ref<ShaderInclude>> shader_includes;
		bool completion_show_defines = false;
	};

private:
	LocalVector<char32_t> output;
	State* state = nullptr;

private:
	static bool is_char_word(char32_t p_char);
	static bool is_char_space(char32_t p_char);
	static bool is_char_end(char32_t p_char);
	static String vector_to_string(
		const LocalVector<char32_t>& p_v, int p_start = 0, int p_end = -1);
	static String tokens_to_string(const LocalVector<Token>& p_tokens);

	void _set_expected_error(const String& p_what, int p_line)
	{
		set_error(vformat(RTR("Expected a '%s'."), p_what), p_line);
	}

	void _set_unexpected_token_error(const String& p_what, int p_line)
	{
		set_error(vformat(RTR("Unexpected token: '%s'."), p_what), p_line);
	}

	void process_directive(Tokenizer* p_tokenizer);
	void process_define(Tokenizer* p_tokenizer);
	void process_elif(Tokenizer* p_tokenizer);
	void process_else(Tokenizer* p_tokenizer);
	void process_endif(Tokenizer* p_tokenizer);
	void process_error(Tokenizer* p_tokenizer);
	void process_if(Tokenizer* p_tokenizer);
	void process_ifdef(Tokenizer* p_tokenizer);
	void process_ifndef(Tokenizer* p_tokenizer);
	void process_include(Tokenizer* p_tokenizer);
	void process_pragma(Tokenizer* p_tokenizer);
	void process_undef(Tokenizer* p_tokenizer);

	void add_region(int p_line, bool p_enabled, Region* p_parent_region);
	void start_branch_condition(Tokenizer* p_tokenizer, bool p_success, bool p_continue = false);

	Error expand_condition(const String& p_string, int p_line, String& r_result);
	void expand_output_macros(int p_start, int p_line);
	Error expand_macros(const String& p_string, int p_line, String& r_result);
	bool expand_macros_once(const String& p_line, int p_line_number,
		const RBMap<String, Define*>::Element* p_define_pair, String& r_expanded);
	bool find_match(
		const String& p_string, const String& p_value, int& r_index, int& r_index_start);
	void concatenate_macro_body(String& r_body);

	String next_directive(Tokenizer* p_tokenizer, const Vector<String>& p_directives);
	void add_to_output(const String& p_str);
	void set_error(const String& p_error, int p_line);

	static Define* create_define(const String& p_body);
	void insert_builtin_define(String p_name, String p_value, State& p_state);

	void clear_state();

	Error preprocess(State* p_state, const String& p_code, String& r_result);

public:
	static void get_keyword_list(List<String>* r_keywords, bool p_include_shader_keywords,
		bool p_ignore_context_keywords = false);
	static void get_pragma_list(List<String>* r_pragmas);

	ShaderPreprocessor() = default;
	~ShaderPreprocessor() = default;
};

namespace ShaderTypes
{


    struct Type
    {
        HashMap<String, ShaderLanguage::FunctionInfo> functions;
        Vector<ShaderLanguage::ModeInfo> modes;
        Vector<ShaderLanguage::ModeInfo> stencil_modes;
    };

    inline HashMap<RSE::ShaderMode, Type> shader_modes;
    inline HashSet<String> shader_types;
    inline List<String> shader_types_list;

    const HashMap<String, ShaderLanguage::FunctionInfo>& get_functions(
        RSE::ShaderMode p_mode);
    const Vector<ShaderLanguage::ModeInfo>& get_modes(RSE::ShaderMode p_mode);
    const Vector<ShaderLanguage::ModeInfo>& get_stencil_modes(RSE::ShaderMode p_mode);
    const HashSet<String>& get_types();
    const List<String>& get_types_list();

    void initialize();
    void finalize();
} // namespace ShaderTypes

#include "core/io/ip.hh"

namespace ShaderIncludeDB
{

	extern HashMap<String, String> built_in_includes;


	void register_built_in_include_file(
		const String& p_filename, const String& p_shader_code);
	PackedStringArray list_built_in_include_files();
	bool has_built_in_include_file(const String& p_filename);
	String get_built_in_include_file(const String& p_filename);
	String parse_include_files(const String& p_code);
} // namespace ShaderIncludeDB

#ifndef VOLTAIRE_GAME_MODULE
#include "core/io/ip.hh"
#include "core/math/vector2.hh"
#include "core/io/ip.hh"

class DependencyTracker;
class Image;

class RasterizerSceneDummy;

class RasterizerDummy final
{
public:
	using DummyShaderUniforms = HashMap<String, ShaderLanguage::ShaderNode::Uniform>;
	using DummyMesh = Pair<Pair<Vector<RenderingServerTypes::SurfaceData>, Pair<int, RSE::BlendShapeMode>>, Pair<PackedFloat32Array, Dependency>>;
	using DummyTexture = FlatTuple<String, int, int, int, int, Image::Format, Ref<Image>>;
	static DummyTexture make_dummy_texture()
	{
		return DummyTexture(String(), 0, 0, 0, 0, Image::FORMAT_L8, Ref<Image>());
	}
	using DummyRenderTarget = FlatTuple<Point2i, Size2i, RID, bool, bool, bool, bool, Color, RSE::ViewportMSAA, bool>;
	static DummyRenderTarget make_dummy_render_target()
	{
		return DummyRenderTarget(Point2i(), Size2i(), RID(), false, false, false, false, Color(), RSE::VIEWPORT_MSAA_DISABLED, false);
	}
	using DummyCanvasTexture = FlatTuple<RID, RID, RID, Color, real_t, RSE::CanvasItemTextureFilter, RSE::CanvasItemTextureRepeat>;
	static DummyCanvasTexture make_dummy_canvas_texture()
	{
		return DummyCanvasTexture(RID(), RID(), RID(), Color(1, 1, 1, 1), 1.0, RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT);
	}

private:
	struct Data
	{
		RID_Owner<bool, true> lightmap_owner;
		RID_Owner<RID> lightmap_instance_owner;
		HashMap<String, RSE::GlobalShaderParameterType> global_shader_variables;
		RID_Owner<DummyShaderUniforms> shader_owner;
		ShaderCompiler* dummy_compiler = nullptr;
		HashSet<RID> dummy_embedded_set;
		RID_Owner<Pair<RID, RID>> material_owner;
		RID_Owner<DummyMesh> mesh_owner;
		RID_Owner<PackedFloat32Array> multimesh_owner;
		RID_Owner<DummyTexture> texture_owner;
		RID_Owner<DummyRenderTarget> render_target_owner;
		RID_Owner<DummyCanvasTexture> canvas_texture_owner;
		Color default_clear_color = Color(0, 0, 0, 1);
	};

	static inline Data* data = nullptr;
	static inline uint64_t frame = 1;
	static inline double delta = 0.0;
	static inline double time = 0.0;
	static inline RasterizerSceneDummy* scene = nullptr;

	static void _ensure_data();
	_FORCE_INLINE_ static Data* _get_data()
	{
		if (unlikely(!data)) {
			_ensure_data();
		}
		return data;
	}

public:
	static void _noop() {}
	static bool _noop_free(RID) { return false; }

	static RendererSceneRender* get_scene();
	static void set_boot_image_with_stretch(const Ref<Image>& p_image, const Color& p_color,
		RSE::SplashStretchMode p_stretch_mode, bool p_use_filter = true) {}
	static void initialize();
	static void begin_frame(double frame_step);
	static void blit_render_targets_to_screen(DisplayServerEnums::WindowID p_screen,
		const RenderingServerTypes::BlitToScreen* p_render_targets, int p_amount) {}
	_ALWAYS_INLINE_ static bool is_opengl() { return false; }
	_ALWAYS_INLINE_ static void gl_end_frame(bool p_swap_buffers) {}
	static void end_frame(bool p_present);
	static void finalize();
	static bool is_initialized() { return data != nullptr; }
	static bool free(RID p_rid);
	static Error _create_current() { initialize(); return OK; }
	static void make_current();
	_ALWAYS_INLINE_ static uint64_t get_frame_number() { return frame; }
	_ALWAYS_INLINE_ static double get_frame_delta_time() { return delta; }
	_ALWAYS_INLINE_ static double get_total_time() { return time; }
	_ALWAYS_INLINE_ static bool can_create_resources_async() { return false; }

	/* FOG VOLUMES */

	static bool owns_fog_volume(RID p_rid) { return false; }

	static RID fog_volume_allocate() { return RID(); }

	static void fog_volume_initialize(RID p_rid) {}

	static void fog_volume_free(RID p_rid) {}

	static void fog_volume_set_shape(RID p_fog_volume, RSE::FogVolumeShape p_shape) {}

	static void fog_volume_set_size(RID p_fog_volume, const Vector3& p_size) {}

	static void fog_volume_set_material(RID p_fog_volume, RID p_material) {}

	static AABB fog_volume_get_aabb(RID p_fog_volume) { return AABB(); }

	static RSE::FogVolumeShape fog_volume_get_shape(RID p_fog_volume)
	{
		return RSE::FOG_VOLUME_SHAPE_ELLIPSOID;
	}

	/* VOXEL GI API */

	static bool owns_voxel_gi(RID p_rid) { return false; }

	static RID voxel_gi_allocate() { return RID(); }

	static void voxel_gi_free(RID p_rid) {}

	static void voxel_gi_initialize(RID p_rid) {}

	static void voxel_gi_allocate_data(RID p_voxel_gi, const Transform3D& p_to_cell_xform,
		const AABB& p_aabb, const Vector3i& p_octree_size, const Vector<uint8_t>& p_octree_cells,
		const Vector<uint8_t>& p_data_cells, const Vector<uint8_t>& p_distance_field,
		const Vector<int>& p_level_counts)
	{
	}

	static AABB voxel_gi_get_bounds(RID p_voxel_gi) { return AABB(); }

	static Vector3i voxel_gi_get_octree_size(RID p_voxel_gi) { return Vector3i(); }

	static Vector<uint8_t> voxel_gi_get_octree_cells(RID p_voxel_gi) { return Vector<uint8_t>(); }

	static Vector<uint8_t> voxel_gi_get_data_cells(RID p_voxel_gi) { return Vector<uint8_t>(); }

	static Vector<uint8_t> voxel_gi_get_distance_field(RID p_voxel_gi) { return Vector<uint8_t>(); }

	static Vector<int> voxel_gi_get_level_counts(RID p_voxel_gi) { return Vector<int>(); }

	static Transform3D voxel_gi_get_to_cell_xform(RID p_voxel_gi) { return Transform3D(); }

	static void voxel_gi_set_dynamic_range(RID p_voxel_gi, float p_range) {}

	static float voxel_gi_get_dynamic_range(RID p_voxel_gi) { return 0.0f; }

	static void voxel_gi_set_propagation(RID p_voxel_gi, float p_range) {}

	static float voxel_gi_get_propagation(RID p_voxel_gi) { return 0.0f; }

	static void voxel_gi_set_energy(RID p_voxel_gi, float p_range) {}

	static float voxel_gi_get_energy(RID p_voxel_gi) { return 0.0f; }

	static void voxel_gi_set_baked_exposure_normalization(RID p_voxel_gi, float p_baked_exposure) {}

	static float voxel_gi_get_baked_exposure_normalization(RID p_voxel_gi) { return 1.0f; }

	static void voxel_gi_set_bias(RID p_voxel_gi, float p_range) {}

	static float voxel_gi_get_bias(RID p_voxel_gi) { return 0.0f; }

	static void voxel_gi_set_normal_bias(RID p_voxel_gi, float p_range) {}

	static float voxel_gi_get_normal_bias(RID p_voxel_gi) { return 0.0f; }

	static void voxel_gi_set_interior(RID p_voxel_gi, bool p_enable) {}

	static bool voxel_gi_is_interior(RID p_voxel_gi) { return false; }

	static void voxel_gi_set_use_two_bounces(RID p_voxel_gi, bool p_enable) {}

	static bool voxel_gi_is_using_two_bounces(RID p_voxel_gi) { return false; }

	static uint32_t voxel_gi_get_version(RID p_voxel_gi) { return 0; }

	static void sdfgi_reset() {}

	/* Light API */
	static RID directional_light_allocate() { return RID(); }

	static void directional_light_initialize(RID p_rid) {}

	static RID omni_light_allocate() { return RID(); }

	static void omni_light_initialize(RID p_rid) {}

	static RID spot_light_allocate() { return RID(); }

	static void spot_light_initialize(RID p_rid) {}

	static RID area_light_allocate() { return RID(); }

	static void area_light_initialize(RID p_rid) {}

	static void light_free(RID p_rid) {}

	static void light_set_color(RID p_light, const Color& p_color) {}

	static void light_set_param(RID p_light, RSE::LightParam p_param, float p_value) {}

	static void light_set_shadow(RID p_light, bool p_enabled) {}

	static void light_set_projector(RID p_light, RID p_texture) {}

	static void light_set_negative(RID p_light, bool p_enable) {}

	static void light_set_cull_mask(RID p_light, uint32_t p_mask) {}

	static void light_set_distance_fade(
		RID p_light, bool p_enabled, float p_begin, float p_shadow, float p_length)
	{
	}

	static void light_set_reverse_cull_face_mode(RID p_light, bool p_enabled) {}

	static void light_set_shadow_caster_mask(RID p_light, uint32_t p_caster_mask) {}

	static uint32_t light_get_shadow_caster_mask(RID p_light) { return 0xFFFFFFFF; }

	static void light_set_bake_mode(RID p_light, RSE::LightBakeMode p_bake_mode) {}

	static void light_set_max_sdfgi_cascade(RID p_light, uint32_t p_cascade) {}

	static void light_omni_set_shadow_mode(RID p_light, RSE::LightOmniShadowMode p_mode) {}

	static void light_directional_set_shadow_mode(
		RID p_light, RSE::LightDirectionalShadowMode p_mode)
	{
	}

	static void light_directional_set_blend_splits(RID p_light, bool p_enable) {}

	static bool light_directional_get_blend_splits(RID p_light) { return false; }

	static void light_directional_set_sky_mode(RID p_light, RSE::LightDirectionalSkyMode p_mode) {}

	static RSE::LightDirectionalSkyMode light_directional_get_sky_mode(RID p_light)
	{
		return RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_AND_SKY;
	}

	static RSE::LightDirectionalShadowMode light_directional_get_shadow_mode(RID p_light)
	{
		return RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL;
	}

	static RSE::LightOmniShadowMode light_omni_get_shadow_mode(RID p_light)
	{
		return RSE::LIGHT_OMNI_SHADOW_DUAL_PARABOLOID;
	}

	static void light_area_set_size(RID p_light, const Vector2& p_size) {}

	static Vector2 light_area_get_size(RID p_light) { return Vector2(); }

	static void light_area_set_normalize_energy(RID p_light, bool p_enabled) {}

	static bool light_area_get_normalize_energy(RID p_light) { return true; }

	static void light_area_set_texture(RID p_light, RID p_texture) {}

	static RID light_area_get_texture(RID p_light) { return RID(); }

	static bool light_has_shadow(RID p_light) { return false; }

	static bool light_has_projector(RID p_light) { return false; }

	static RSE::LightType light_get_type(RID p_light) { return RSE::LIGHT_OMNI; }

	static AABB light_get_aabb(RID p_light) { return AABB(); }

	static float light_get_param(RID p_light, RSE::LightParam p_param) { return 0.0f; }

	static Color light_get_color(RID p_light) { return Color(); }

	static bool light_get_reverse_cull_face_mode(RID p_light) { return false; }

	static RSE::LightBakeMode light_get_bake_mode(RID p_light) { return RSE::LIGHT_BAKE_DISABLED; }

	static uint32_t light_get_max_sdfgi_cascade(RID p_light) { return 0; }

	static uint64_t light_get_version(RID p_light) { return 0; }

	static uint32_t light_get_cull_mask(RID p_light) { return 0; }

	/* LIGHT INSTANCE API */
	static RID light_instance_create(RID p_light) { return RID(); }

	static void light_instance_free(RID p_light) {}

	static void light_instance_set_transform(RID p_light_instance, const Transform3D& p_transform)
	{
	}

	static void light_instance_set_aabb(RID p_light_instance, const AABB& p_aabb) {}

	static void light_instance_set_shadow_transform(RID p_light_instance,
		const Projection& p_projection, const Transform3D& p_transform, float p_far, float p_split,
		int p_pass, float p_shadow_texel_size, float p_bias_scale = 1.0, float p_range_begin = 0,
		const Vector2& p_uv_scale = Vector2())
	{
	}

	static void light_instance_mark_visible(RID p_light_instance) {}

	static bool light_instance_is_shadow_visible_at_position(
		RID p_light_instance, const Vector3& p_position)
	{
		return false;
	}

	/* PROBE API */
	static RID reflection_probe_allocate() { return RID(); }

	static void reflection_probe_initialize(RID p_rid) {}

	static void reflection_probe_free(RID p_rid) {}

	static void reflection_probe_set_update_mode(RID p_probe, RSE::ReflectionProbeUpdateMode p_mode)
	{
	}

	static void reflection_probe_set_intensity(RID p_probe, float p_intensity) {}

	static void reflection_probe_set_blend_distance(RID p_probe, float p_blend_distance) {}

	static void reflection_probe_set_ambient_mode(
		RID p_probe, RSE::ReflectionProbeAmbientMode p_mode)
	{
	}

	static void reflection_probe_set_ambient_color(RID p_probe, const Color& p_color) {}

	static void reflection_probe_set_ambient_energy(RID p_probe, float p_energy) {}

	static void reflection_probe_set_max_distance(RID p_probe, float p_distance) {}

	static void reflection_probe_set_size(RID p_probe, const Vector3& p_size) {}

	static void reflection_probe_set_origin_offset(RID p_probe, const Vector3& p_offset) {}

	static void reflection_probe_set_as_interior(RID p_probe, bool p_enable) {}

	static void reflection_probe_set_enable_box_projection(RID p_probe, bool p_enable) {}

	static void reflection_probe_set_enable_shadows(RID p_probe, bool p_enable) {}

	static void reflection_probe_set_cull_mask(RID p_probe, uint32_t p_layers) {}

	static void reflection_probe_set_reflection_mask(RID p_probe, uint32_t p_layers) {}

	static void reflection_probe_set_resolution(RID p_probe, int p_resolution) {}

	static void reflection_probe_set_mesh_lod_threshold(RID p_probe, float p_ratio) {}

	static float reflection_probe_get_mesh_lod_threshold(RID p_probe) { return 0.0f; }

	static AABB reflection_probe_get_aabb(RID p_probe) { return AABB(); }

	static RSE::ReflectionProbeUpdateMode reflection_probe_get_update_mode(RID p_probe)
	{
		return RSE::REFLECTION_PROBE_UPDATE_ONCE;
	}

	static uint32_t reflection_probe_get_cull_mask(RID p_probe) { return 0; }

	static uint32_t reflection_probe_get_reflection_mask(RID p_probe) { return 0; }

	static Vector3 reflection_probe_get_size(RID p_probe) { return Vector3(); }

	static Vector3 reflection_probe_get_origin_offset(RID p_probe) { return Vector3(); }

	static float reflection_probe_get_origin_max_distance(RID p_probe) { return 0.0f; }

	static bool reflection_probe_renders_shadows(RID p_probe) { return false; }

	/* REFLECTION ATLAS */
	static RID reflection_atlas_create() { return RID(); }

	static void reflection_atlas_free(RID p_ref_atlas) {}

	static int reflection_atlas_get_size(RID p_ref_atlas) { return 0; }

	static void reflection_atlas_set_size(
		RID p_ref_atlas, int p_reflection_size, int p_reflection_count)
	{
	}

	/* REFLECTION PROBE INSTANCE */
	static RID reflection_probe_instance_create(RID p_probe) { return RID(); }

	static void reflection_probe_instance_free(RID p_instance) {}

	static void reflection_probe_instance_set_transform(
		RID p_instance, const Transform3D& p_transform)
	{
	}

	static bool reflection_probe_has_atlas_index(RID p_instance) { return false; }

	static void reflection_probe_release_atlas_index(RID p_instance) {}

	static bool reflection_probe_instance_needs_redraw(RID p_instance) { return false; }

	static bool reflection_probe_instance_has_reflection(RID p_instance) { return false; }

	static bool reflection_probe_instance_begin_render(RID p_instance, RID p_reflection_atlas)
	{
		return false;
	}

	static bool reflection_probe_instance_end_render(RID p_instance, RID p_reflection_atlas)
	{
		return false;
	}

	static Ref<RenderSceneBuffers> reflection_probe_atlas_get_render_buffers(RID p_reflection_atlas)
	{
		return Ref<RenderSceneBuffers>();
	}

	static bool reflection_probe_instance_postprocess_step(RID p_instance) { return true; }

	/* LIGHTMAP CAPTURE */
	static bool owns_lightmap(RID p_rid) { return data && data->lightmap_owner.owns(p_rid); }

	static RID lightmap_allocate();
	static void lightmap_initialize(RID p_rid);
	static void lightmap_free(RID p_rid);

	static void lightmap_set_textures(RID p_lightmap, RID p_light, bool p_uses_spherical_harmonics)
	{
	}

	static void lightmap_set_probe_bounds(RID p_lightmap, const AABB& p_bounds) {}

	static void lightmap_set_probe_interior(RID p_lightmap, bool p_interior) {}

	static void lightmap_set_probe_capture_data(RID p_lightmap, const PackedVector3Array& p_points,
		const PackedColorArray& p_point_sh, const PackedInt32Array& p_tetrahedra,
		const PackedInt32Array& p_bsp_tree)
	{
	}

	static void lightmap_set_baked_exposure_normalization(RID p_lightmap, float p_exposure) {}

	static PackedVector3Array lightmap_get_probe_capture_points(RID p_lightmap)
	{
		return PackedVector3Array();
	}

	static PackedColorArray lightmap_get_probe_capture_sh(RID p_lightmap)
	{
		return PackedColorArray();
	}

	static PackedInt32Array lightmap_get_probe_capture_tetrahedra(RID p_lightmap)
	{
		return PackedInt32Array();
	}

	static PackedInt32Array lightmap_get_probe_capture_bsp_tree(RID p_lightmap)
	{
		return PackedInt32Array();
	}

	static AABB lightmap_get_aabb(RID p_lightmap) { return AABB(); }

	static void lightmap_tap_sh_light(RID p_lightmap, const Vector3& p_point, Color* r_sh) {}

	static bool lightmap_is_interior(RID p_lightmap) { return false; }

	static void lightmap_set_probe_capture_update_speed(float p_speed) {}

	static float lightmap_get_probe_capture_update_speed() { return 0.0f; }

	static void lightmap_set_shadowmask_textures(RID p_lightmap, RID p_shadow) {}

	static RSE::ShadowmaskMode lightmap_get_shadowmask_mode(RID p_lightmap)
	{
		return RSE::SHADOWMASK_MODE_NONE;
	}

	static void lightmap_set_shadowmask_mode(RID p_lightmap, RSE::ShadowmaskMode p_mode) {}

	/* LIGHTMAP INSTANCE */
	static bool owns_lightmap_instance(RID p_rid)
	{
		return data && data->lightmap_instance_owner.owns(p_rid);
	}

	static RID lightmap_instance_create(RID p_lightmap);
	static void lightmap_instance_free(RID p_lightmap);

	static void lightmap_instance_set_transform(RID p_lightmap, const Transform3D& p_transform) {}

	/* SHADOW ATLAS API */
	static RID shadow_atlas_create() { return RID(); }

	static void shadow_atlas_free(RID p_atlas) {}

	static void shadow_atlas_set_size(RID p_atlas, int p_size, bool p_16_bits = true) {}

	static void shadow_atlas_set_quadrant_subdivision(
		RID p_atlas, int p_quadrant, int p_subdivision)
	{
	}

	static bool shadow_atlas_update_light(
		RID p_atlas, RID p_light_instance, float p_coverage, uint64_t p_light_version)
	{
		return false;
	}

	static void shadow_atlas_update(RID p_atlas) {}

	static void directional_shadow_atlas_set_size(int p_size, bool p_16_bits = true) {}

	static int get_directional_light_shadow_size(RID p_light_instance) { return 0; }

	static void set_directional_shadow_count(int p_count) {}

	/* GLOBAL SHADER UNIFORM API */
	static void global_shader_parameter_remove(const String& p_name);
	static Vector<String> global_shader_parameter_get_list();

	static RSE::GlobalShaderParameterType global_shader_parameter_get_type(const String& p_name);

	static void global_shader_parameters_load_settings(bool p_load_textures = true);

	static void global_shader_parameters_clear() {}

	static int32_t global_shader_parameters_instance_allocate(RID p_instance) { return 0; }

	static void global_shader_parameters_instance_free(RID p_instance) {}

	/* SHADER API */
	static bool owns_shader(RID p_rid) { return data && data->shader_owner.owns(p_rid); }

	static RID shader_allocate();
	static void shader_initialize(RID p_rid, bool p_embedded = true);
	static void shader_free(RID p_rid);

	static void shader_set_code(RID p_shader, const String& p_code);

	static void shader_set_path_hint(RID p_shader, const String& p_code) {}

	static String shader_get_code(RID p_shader) { return ""; }

	static void shader_set_default_texture_parameter(
		RID p_shader, const String& p_name, RID p_texture, int p_index)
	{
	}

	static RID shader_get_default_texture_parameter(
		RID p_shader, const String& p_name, int p_index)
	{
		return RID();
	}

	static RenderingServerTypes::ShaderNativeSourceCode shader_get_native_source_code(RID p_shader)
	{
		return RenderingServerTypes::ShaderNativeSourceCode();
	}

	static void shader_embedded_set_lock() {}

	static const HashSet<RID>& shader_embedded_set_get()
	{
		return _get_data()->dummy_embedded_set;
	}

	static void shader_embedded_set_unlock() {}

	/* MATERIAL API */
	static bool owns_material(RID p_rid) { return data && data->material_owner.owns(p_rid); }

	static RID material_allocate();
	static void material_initialize(RID p_rid);
	static void material_free(RID p_rid);

	static void material_set_render_priority(RID p_material, int priority) {}

	static void material_set_shader(RID p_shader_material, RID p_shader);

	static void material_set_next_pass(RID p_material, RID p_next_material);

	static bool material_is_animated(RID p_material) { return false; }

	static bool material_casts_shadows(RID p_material) { return false; }

	static RSE::CullMode material_get_cull_mode(RID p_material) { return RSE::CULL_MODE_DISABLED; }

	static void material_set_param_ubo(RID p_material, const uint8_t* p_data, uint32_t p_size) {}

	static void material_update_dependency(RID p_material, DependencyTracker* p_instance) {}

	/* MESH API */
	static _FORCE_INLINE_ DummyMesh* get_mesh(RID p_rid)
	{
		return data ? data->mesh_owner.get_or_null(p_rid) : nullptr;
	}
	static bool owns_mesh(RID p_rid) { return data && data->mesh_owner.owns(p_rid); }

	static RID mesh_allocate() { return _get_data()->mesh_owner.allocate_rid(); }
	static void mesh_initialize(RID p_rid)
	{
		DummyMesh dm;
		dm.first.second.second = RSE::BLEND_SHAPE_MODE_NORMALIZED;
		_get_data()->mesh_owner.initialize_rid(p_rid, dm);
	}
	static void mesh_free(RID p_rid)
	{
		if (!data) {
			return;
		}
		DummyMesh* m = data->mesh_owner.get_or_null(p_rid);
		ERR_FAIL_NULL(m);
		m->second.second.deleted_notify(p_rid);
		data->mesh_owner.free(p_rid);
	}

	static void mesh_set_blend_shape_count(RID p_mesh, int p_blend_shape_count)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		m->first.second.first = p_blend_shape_count;
	}

	static bool mesh_needs_instance(RID p_mesh, bool p_has_skeleton) { return false; }

	static void mesh_add_surface(RID p_mesh, const RenderingServerTypes::SurfaceData& p_surface)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		m->first.first.push_back(p_surface);
	}

	static int mesh_get_blend_shape_count(RID p_mesh)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(m, 0);
		return m->first.second.first;
	}

	static void mesh_set_blend_shape_mode(RID p_mesh, RSE::BlendShapeMode p_mode)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		m->first.second.second = p_mode;
	}

	static RSE::BlendShapeMode mesh_get_blend_shape_mode(RID p_mesh)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(m, RSE::BLEND_SHAPE_MODE_NORMALIZED);
		return m->first.second.second;
	}

	static void mesh_surface_update_vertex_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
	{
	}
	static void mesh_surface_update_attribute_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
	{
	}
	static void mesh_surface_update_skin_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
	{
	}
	static void mesh_surface_update_index_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
	{
	}

	static void mesh_surface_set_material(RID p_mesh, int p_surface, RID p_material)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		ERR_FAIL_INDEX(p_surface, m->first.first.size());
		m->first.first.write[p_surface].material = p_material;
	}

	static RID mesh_surface_get_material(RID p_mesh, int p_surface)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(m, RID());
		ERR_FAIL_INDEX_V(p_surface, m->first.first.size(), RID());
		return m->first.first[p_surface].material;
	}

	static RenderingServerTypes::SurfaceData mesh_get_surface(RID p_mesh, int p_surface)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(m, RenderingServerTypes::SurfaceData());
		ERR_FAIL_INDEX_V(p_surface, m->first.first.size(), RenderingServerTypes::SurfaceData());
		return m->first.first[p_surface];
	}

	static RID mesh_surface_get_vertex_buffer_rd_rid(RID p_mesh, int p_surface) { return RID(); }
	static RID mesh_surface_get_attribute_buffer_rd_rid(RID p_mesh, int p_surface) { return RID(); }
	static RID mesh_surface_get_skin_buffer_rd_rid(RID p_mesh, int p_surface) { return RID(); }
	static RID mesh_surface_get_index_buffer_rd_rid(RID p_mesh, int p_surface) { return RID(); }

	static int mesh_get_surface_count(RID p_mesh)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(m, 0);
		return m->first.first.size();
	}

	static void mesh_set_custom_aabb(RID p_mesh, const AABB& p_aabb) {}
	static AABB mesh_get_custom_aabb(RID p_mesh) { return AABB(); }
	static AABB mesh_get_aabb(RID p_mesh, RID p_skeleton) { return AABB(); }

	static void mesh_set_path(RID p_mesh, const String& p_path) {}
	static String mesh_get_path(RID p_mesh) { return String(); }
	static void mesh_set_shadow_mesh(RID p_mesh, RID p_shadow_mesh) {}

	static void mesh_clear(RID p_mesh)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		m->first.first.clear();
	}

	static void mesh_surface_remove(RID p_mesh, int p_surface)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		ERR_FAIL_INDEX(p_surface, m->first.first.size());
		m->first.first.remove_at(p_surface);
	}

	static void mesh_debug_usage(List<RenderingServerTypes::MeshInfo>* r_info) {}

	/* MESH INSTANCE API */

	static RID mesh_instance_create(RID p_base) { return RID(); }
	static void mesh_instance_free(RID p_rid) {}
	static void mesh_instance_set_skeleton(RID p_mesh_instance, RID p_skeleton) {}
	static void mesh_instance_set_blend_shape_weight(
		RID p_mesh_instance, int p_shape, float p_weight)
	{
	}
	static void mesh_instance_check_for_update(RID p_mesh_instance) {}
	static void mesh_instance_set_canvas_item_transform(
		RID p_mesh_instance, const Transform2D& p_transform)
	{
	}
	static void update_mesh_instances() {}

	/* MULTIMESH API */
	static _FORCE_INLINE_ void multimesh_free(RID p_rid) { _multimesh_free(p_rid); }
	static bool owns_multimesh(RID p_rid) { return data && data->multimesh_owner.owns(p_rid); }

	static RID _multimesh_allocate() { return _get_data()->multimesh_owner.allocate_rid(); }
	static void _multimesh_initialize(RID p_rid)
	{
		_get_data()->multimesh_owner.initialize_rid(p_rid, PackedFloat32Array());
	}
	static void _multimesh_free(RID p_rid)
	{
		if (!data) {
			return;
		}
		data->multimesh_owner.free(p_rid);
	}

	static void _multimesh_allocate_data(RID p_multimesh, int p_instances,
		RSE::MultimeshTransformFormat p_transform_format, bool p_use_colors = false,
		bool p_use_custom_data = false, bool p_use_indirect = false)
	{
	}
	static int _multimesh_get_instance_count(RID p_multimesh) { return 0; }

	static void _multimesh_set_mesh(RID p_multimesh, RID p_mesh) {}
	static void _multimesh_instance_set_transform(
		RID p_multimesh, int p_index, const Transform3D& p_transform)
	{
	}
	static void _multimesh_instance_set_transform_2d(
		RID p_multimesh, int p_index, const Transform2D& p_transform)
	{
	}
	static void _multimesh_instance_set_color(RID p_multimesh, int p_index, const Color& p_color) {}
	static void _multimesh_instance_set_custom_data(
		RID p_multimesh, int p_index, const Color& p_color)
	{
	}

	static void _multimesh_set_custom_aabb(RID p_multimesh, const AABB& p_aabb) {}
	static AABB _multimesh_get_custom_aabb(RID p_multimesh) { return AABB(); }
	static RID _multimesh_get_mesh(RID p_multimesh) { return RID(); }

	static Transform3D _multimesh_instance_get_transform(RID p_multimesh, int p_index)
	{
		return Transform3D();
	}
	static Transform2D _multimesh_instance_get_transform_2d(RID p_multimesh, int p_index)
	{
		return Transform2D();
	}
	static Color _multimesh_instance_get_color(RID p_multimesh, int p_index) { return Color(); }
	static Color _multimesh_instance_get_custom_data(RID p_multimesh, int p_index)
	{
		return Color();
	}

	static void _multimesh_set_buffer(RID p_multimesh, const Vector<float>& p_buffer) {}
	static RID _multimesh_get_command_buffer_rd_rid(RID p_multimesh) { return RID(); }
	static RID _multimesh_get_buffer_rd_rid(RID p_multimesh) { return RID(); }
	static Vector<float> _multimesh_get_buffer(RID p_multimesh) { return Vector<float>(); }

	static void _multimesh_set_visible_instances(RID p_multimesh, int p_visible) {}
	static int _multimesh_get_visible_instances(RID p_multimesh) { return 0; }

	static AABB _multimesh_get_aabb(RID p_multimesh) { return AABB(); }

	static RendererMeshStorage::MultiMeshInterpolator* _multimesh_get_interpolator(RID p_multimesh)
	{
		return nullptr;
	}

	/* SKELETON API */

	static RID skeleton_allocate() { return RID(); }
	static void skeleton_initialize(RID p_rid) {}
	static void skeleton_free(RID p_rid) {}

	static void skeleton_allocate_data(RID p_skeleton, int p_bones, bool p_2d_skeleton = false) {}
	static void skeleton_set_base_transform_2d(
		RID p_skeleton, const Transform2D& p_base_transform)
	{
	}
	static int skeleton_get_bone_count(RID p_skeleton) { return 0; }
	static void skeleton_bone_set_transform(
		RID p_skeleton, int p_bone, const Transform3D& p_transform)
	{
	}
	static Transform3D skeleton_bone_get_transform(RID p_skeleton, int p_bone)
	{
		return Transform3D();
	}
	static void skeleton_bone_set_transform_2d(
		RID p_skeleton, int p_bone, const Transform2D& p_transform)
	{
	}
	static Transform2D skeleton_bone_get_transform_2d(RID p_skeleton, int p_bone)
	{
		return Transform2D();
	}

	static void skeleton_update_dependency(RID p_base, DependencyTracker* p_instance) {}

	/* PARTICLES */

	static bool owns_particles(RID p_rid) { return false; }

	static RID particles_allocate() { return RID(); }

	static void particles_initialize(RID p_rid) {}

	static void particles_free(RID p_rid) {}

	static void particles_set_mode(RID p_particles, RSE::ParticlesMode p_mode) {}

	static void particles_emit(RID p_particles, const Transform3D& p_transform,
		const Vector3& p_velocity, const Color& p_color, const Color& p_custom,
		uint32_t p_emit_flags)
	{
	}

	static void particles_set_emitting(RID p_particles, bool p_emitting) {}

	static void particles_set_amount(RID p_particles, int p_amount) {}

	static void particles_set_amount_ratio(RID p_particles, float p_amount_ratio) {}

	static void particles_set_lifetime(RID p_particles, double p_lifetime) {}

	static void particles_set_one_shot(RID p_particles, bool p_one_shot) {}

	static void particles_set_pre_process_time(RID p_particles, double p_time) {}

	static void particles_request_process_time(
		RID p_particles, real_t p_request_process_time, real_t p_particles_request_process_time)
	{
	}

	static void particles_set_explosiveness_ratio(RID p_particles, real_t p_ratio) {}

	static void particles_set_randomness_ratio(RID p_particles, real_t p_ratio) {}

	static void particles_set_seed(RID p_particles, uint32_t p_seed) {}

	static void particles_set_custom_aabb(RID p_particles, const AABB& p_aabb) {}

	static void particles_set_speed_scale(RID p_particles, double p_scale) {}

	static void particles_set_use_local_coordinates(RID p_particles, bool p_enable) {}

	static void particles_set_process_material(RID p_particles, RID p_material) {}

	static RID particles_get_process_material(RID p_particles) { return RID(); }

	static void particles_set_fixed_fps(RID p_particles, int p_fps) {}

	static void particles_set_interpolate(RID p_particles, bool p_enable) {}

	static void particles_set_fractional_delta(RID p_particles, bool p_enable) {}

	static void particles_set_subemitter(RID p_particles, RID p_subemitter_particles) {}

	static void particles_set_view_axis(
		RID p_particles, const Vector3& p_axis, const Vector3& p_up_axis)
	{
	}

	static void particles_set_collision_base_size(RID p_particles, real_t p_size) {}

	static void particles_set_transform_align(
		RID p_particles, RSE::ParticlesTransformAlign p_transform_align)
	{
	}

	static void particles_set_transform_align_channel_filter(
		RID p_particles, RSE::ParticlesTransformAlignCustomSrc p_transform_align_channel_filter)
	{
	}

	static void particles_set_transform_align_axis(
		RID p_particles, RSE::ParticlesTransformAlignAxis p_rotation_axis)
	{
	}

	static void particles_set_trails(RID p_particles, bool p_enable, double p_length) {}

	static void particles_set_trail_bind_poses(
		RID p_particles, const Vector<Transform3D>& p_bind_poses)
	{
	}

	static void particles_restart(RID p_particles) {}

	static void particles_set_draw_order(RID p_particles, RSE::ParticlesDrawOrder p_order) {}

	static void particles_set_draw_passes(RID p_particles, int p_count) {}

	static void particles_set_draw_pass_mesh(RID p_particles, int p_pass, RID p_mesh) {}

	static void particles_request_process(RID p_particles) {}

	static AABB particles_get_current_aabb(RID p_particles) { return AABB(); }

	static AABB particles_get_aabb(RID p_particles) { return AABB(); }

	static void particles_set_emission_transform(RID p_particles, const Transform3D& p_transform) {}

	static void particles_set_emitter_velocity(RID p_particles, const Vector3& p_velocity) {}

	static void particles_set_interp_to_end(RID p_particles, float p_interp) {}

	static bool particles_get_emitting(RID p_particles) { return false; }

	static int particles_get_draw_passes(RID p_particles) { return 0; }

	static RID particles_get_draw_pass_mesh(RID p_particles, int p_pass) { return RID(); }

	static void particles_add_collision(RID p_particles, RID p_instance) {}

	static void particles_remove_collision(RID p_particles, RID p_instance) {}

	static void update_particles() {}

	/* PARTICLES COLLISION */

	static bool owns_particles_collision(RID p_rid) { return false; }

	static RID particles_collision_allocate() { return RID(); }

	static void particles_collision_initialize(RID p_rid) {}

	static void particles_collision_free(RID p_rid) {}

	static void particles_collision_set_collision_type(
		RID p_particles_collision, RSE::ParticlesCollisionType p_type)
	{
	}

	static void particles_collision_set_cull_mask(RID p_particles_collision, uint32_t p_cull_mask)
	{
	}

	static void particles_collision_set_sphere_radius(RID p_particles_collision, real_t p_radius) {}

	static void particles_collision_set_box_extents(
		RID p_particles_collision, const Vector3& p_extents)
	{
	}

	static void particles_collision_set_attractor_strength(
		RID p_particles_collision, real_t p_strength)
	{
	}

	static void particles_collision_set_attractor_directionality(
		RID p_particles_collision, real_t p_directionality)
	{
	}

	static void particles_collision_set_attractor_attenuation(
		RID p_particles_collision, real_t p_curve)
	{
	}

	static void particles_collision_set_field_texture(RID p_particles_collision, RID p_texture) {}

	static void particles_collision_height_field_update(RID p_particles_collision) {}

	static void particles_collision_set_height_field_resolution(
		RID p_particles_collision, RSE::ParticlesCollisionHeightfieldResolution p_resolution)
	{
	}

	static AABB particles_collision_get_aabb(RID p_particles_collision) { return AABB(); }

	static bool particles_collision_is_heightfield(RID p_particles_collision) { return false; }

	static uint32_t particles_collision_get_height_field_mask(RID p_particles_collision)
	{
		return 0;
	}

	static void particles_collision_set_height_field_mask(
		RID p_particles_collision, uint32_t p_heightfield_mask)
	{
	}

	static uint32_t particles_collision_get_cull_mask(RID p_particles_collision) { return 0; }

	static bool owns_particles_collision_instance(RID p_rid) { return false; }

	static RID particles_collision_instance_create(RID p_collision) { return RID(); }

	static void particles_collision_instance_free(RID p_rid) {}

	static void particles_collision_instance_set_transform(
		RID p_collision_instance, const Transform3D& p_transform)
	{
	}

	static void particles_collision_instance_set_active(RID p_collision_instance, bool p_active) {}

	static bool particles_is_inactive(RID p_particles) { return false; }

	static bool owns_texture(RID p_rid) { return data && data->texture_owner.owns(p_rid); }
	static bool owns_render_target(RID p_rid)
	{
		return data && data->render_target_owner.owns(p_rid);
	}
	static bool owns_canvas_texture(RID p_rid)
	{
		return data && data->canvas_texture_owner.owns(p_rid);
	}

	/* CANVAS TEXTURE API */

	static RID canvas_texture_allocate() { return _get_data()->canvas_texture_owner.allocate_rid(); }

	static void canvas_texture_initialize(RID p_rid)
	{
		_get_data()->canvas_texture_owner.initialize_rid(p_rid, make_dummy_canvas_texture());
	}

	static void canvas_texture_free(RID p_rid)
	{
		if (!data) {
			return;
		}
		data->canvas_texture_owner.free(p_rid);
	}

	static void canvas_texture_set_channel(
		RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture)
	{
		DummyCanvasTexture* ct = _get_data()->canvas_texture_owner.get_or_null(p_canvas_texture);
		ERR_FAIL_NULL(ct);
		switch (p_channel) {
		case RSE::CANVAS_TEXTURE_CHANNEL_DIFFUSE:
			tuple_get<0>(*ct) = p_texture;
			break;
		case RSE::CANVAS_TEXTURE_CHANNEL_NORMAL:
			tuple_get<1>(*ct) = p_texture;
			break;
		case RSE::CANVAS_TEXTURE_CHANNEL_SPECULAR:
			tuple_get<2>(*ct) = p_texture;
			break;
		}
	}

	static void canvas_texture_set_shading_filter(
		RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter)
	{
		DummyCanvasTexture* ct = _get_data()->canvas_texture_owner.get_or_null(p_canvas_texture);
		ERR_FAIL_NULL(ct);
		tuple_get<5>(*ct) = p_filter;
	}

	static void canvas_texture_set_shading_parameters(
		RID p_canvas_texture, const Color& p_base_color, float p_shininess)
	{
		DummyCanvasTexture* ct = _get_data()->canvas_texture_owner.get_or_null(p_canvas_texture);
		ERR_FAIL_NULL(ct);
		tuple_get<3>(*ct) = p_base_color;
		tuple_get<4>(*ct) = p_shininess;
	}

	static void canvas_texture_set_texture_filter(
		RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter)
	{
		DummyCanvasTexture* ct = _get_data()->canvas_texture_owner.get_or_null(p_canvas_texture);
		ERR_FAIL_NULL(ct);
		tuple_get<5>(*ct) = p_filter;
	}

	static void canvas_texture_set_texture_repeat(
		RID p_canvas_texture, RSE::CanvasItemTextureRepeat p_repeat)
	{
		DummyCanvasTexture* ct = _get_data()->canvas_texture_owner.get_or_null(p_canvas_texture);
		ERR_FAIL_NULL(ct);
		tuple_get<6>(*ct) = p_repeat;
	}

	/* TEXTURE 2D / GENERAL API */

	static RID texture_allocate() { return _get_data()->texture_owner.allocate_rid(); }

	static void texture_initialize(RID p_rid)
	{
		_get_data()->texture_owner.initialize_rid(p_rid, make_dummy_texture());
	}

	static void texture_free(RID p_rid)
	{
		if (!data) {
			return;
		}
		data->texture_owner.free(p_rid);
	}

	static RID texture_2d_create(const Ref<Image>& p_image)
	{
		RID rid = _get_data()->texture_owner.allocate_rid();
		texture_2d_initialize(rid, p_image);
		return rid;
	}

	static void texture_2d_initialize(RID p_texture, const Ref<Image>& p_image)
	{
		DummyTexture t = make_dummy_texture();
		if (p_image.is_valid()) {
			tuple_get<6>(t) = p_image;
			tuple_get<1>(t) = p_image->get_width();
			tuple_get<2>(t) = p_image->get_height();
			tuple_get<5>(t) = p_image->get_format();
		}
		_get_data()->texture_owner.initialize_rid(p_texture, t);
	}

	static void texture_2d_update(RID p_texture, const Ref<Image>& p_image, int p_layer)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		tuple_get<6>(*t) = p_image;
	}

	static Ref<Image> texture_2d_get(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, Ref<Image>());
		return tuple_get<6>(*t);
	}

	static Ref<Image> texture_2d_layer_get(RID p_texture, int p_layer)
	{
		return texture_2d_get(p_texture);
	}

	static void texture_2d_placeholder_initialize(RID p_texture) { texture_initialize(p_texture); }

	static void texture_2d_layered_initialize(
		RID p_texture, const Vector<Ref<Image>>& p_layers, RSE::TextureLayeredType p_layered_type)
	{
		DummyTexture t = make_dummy_texture();
		tuple_get<4>(t) = p_layers.size();
		if (!p_layers.is_empty() && p_layers[0].is_valid()) {
			tuple_get<6>(t) = p_layers[0];
			tuple_get<1>(t) = p_layers[0]->get_width();
			tuple_get<2>(t) = p_layers[0]->get_height();
			tuple_get<5>(t) = p_layers[0]->get_format();
		}
		_get_data()->texture_owner.initialize_rid(p_texture, t);
	}

	static void texture_2d_layered_placeholder_initialize(
		RID p_texture, RSE::TextureLayeredType p_layered_type)
	{
		texture_initialize(p_texture);
	}

	static void texture_3d_initialize(RID p_texture, Image::Format p_format, int p_width,
		int p_height, int p_depth, bool p_mipmaps, const Vector<Ref<Image>>& p_data)
	{
		DummyTexture t = make_dummy_texture();
		tuple_get<1>(t) = p_width;
		tuple_get<2>(t) = p_height;
		tuple_get<3>(t) = p_depth;
		tuple_get<5>(t) = p_format;
		_get_data()->texture_owner.initialize_rid(p_texture, t);
	}

	static void texture_3d_update(RID p_texture, const Vector<Ref<Image>>& p_data) {}

	static Vector<Ref<Image>> texture_3d_get(RID p_texture) { return Vector<Ref<Image>>(); }

	static void texture_3d_placeholder_initialize(RID p_texture) { texture_initialize(p_texture); }

	static void texture_proxy_initialize(RID p_texture, RID p_base)
	{
		texture_initialize(p_texture);
	}

	static void texture_proxy_update(RID p_proxy, RID p_base) {}

	static void texture_drawable_initialize(RID p_texture, int p_width, int p_height,
		RSE::TextureDrawableFormat p_format, const Color& p_color, bool p_has_mipmaps)
	{
		DummyTexture t = make_dummy_texture();
		tuple_get<1>(t) = p_width;
		tuple_get<2>(t) = p_height;
		_get_data()->texture_owner.initialize_rid(p_texture, t);
	}

	static void texture_drawable_generate_mipmaps(RID p_texture) {}

	static RID texture_drawable_get_default_material() { return RID(); }

	static void texture_external_initialize(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer)
	{
		DummyTexture t = make_dummy_texture();
		tuple_get<1>(t) = p_width;
		tuple_get<2>(t) = p_height;
		_get_data()->texture_owner.initialize_rid(p_texture, t);
	}

	static void texture_external_update(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer)
	{
	}

	static uint64_t texture_get_native_handle(RID p_texture, bool p_srgb) { return 0; }

	static void texture_set_format(RID p_texture, Image::Format p_format)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		tuple_get<5>(*t) = p_format;
	}

	static Image::Format texture_get_format(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, Image::FORMAT_L8);
		return tuple_get<5>(*t);
	}

	static void texture_set_width(RID p_texture, int p_width)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		tuple_get<1>(*t) = p_width;
	}

	static int texture_get_width(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, 0);
		return tuple_get<1>(*t);
	}

	static void texture_set_height(RID p_texture, int p_height)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		tuple_get<2>(*t) = p_height;
	}

	static int texture_get_height(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, 0);
		return tuple_get<2>(*t);
	}

	static void texture_set_depth(RID p_texture, int p_depth)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		tuple_get<3>(*t) = p_depth;
	}

	static int texture_get_depth(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, 0);
		return tuple_get<3>(*t);
	}

	static void texture_set_layers(RID p_texture, int p_layers)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		tuple_get<4>(*t) = p_layers;
	}

	static int texture_get_layers(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, 0);
		return tuple_get<4>(*t);
	}

	static void texture_set_path(RID p_texture, const String& p_path)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		tuple_get<0>(*t) = p_path;
	}

	static String texture_get_path(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, String());
		return tuple_get<0>(*t);
	}

	static void texture_set_size_override(RID p_texture, int p_width, int p_height) {}

	static void texture_replace(RID p_texture, RID p_by_texture) {}

	static void texture_set_force_redraw_if_visible(RID p_texture, bool p_enable) {}

	static Size2 texture_size_with_proxy(RID p_proxy)
	{
		return Size2(texture_get_width(p_proxy), texture_get_height(p_proxy));
	}

	/* DECAL API */

	static RID decal_allocate() { return RID(); }
	static void decal_initialize(RID p_rid) {}
	static void decal_free(RID p_rid) {}
	static void decal_set_size(RID p_decal, const Vector3& p_size) {}
	static void decal_set_texture(RID p_decal, RSE::DecalTexture p_type, RID p_texture) {}
	static void decal_set_emission_energy(RID p_decal, float p_energy) {}
	static void decal_set_albedo_mix(RID p_decal, float p_mix) {}
	static void decal_set_modulate(RID p_decal, const Color& p_modulate) {}
	static void decal_set_cull_mask(RID p_decal, uint32_t p_layers) {}
	static void decal_set_distance_fade(RID p_decal, bool p_enabled, float p_begin, float p_length)
	{
	}
	static void decal_set_fade(RID p_decal, float p_above, float p_below) {}
	static void decal_set_normal_fade(RID p_decal, float p_fade) {}
	static AABB decal_get_aabb(RID p_decal) { return AABB(); }
	static uint32_t decal_get_cull_mask(RID p_decal) { return 0; }

	static RID decal_instance_create(RID p_decal) { return RID(); }
	static void decal_instance_free(RID p_decal_instance) {}
	static void decal_instance_set_transform(RID p_decal_instance, const Transform3D& p_transform)
	{
	}
	static void decal_instance_set_sorting_offset(RID p_decal_instance, float p_sorting_offset) {}

	/* RENDER TARGET API */

	static RID render_target_create()
	{
		Data* d = _get_data();
		RID rid = d->render_target_owner.allocate_rid();
		DummyRenderTarget rt = make_dummy_render_target();
		tuple_get<2>(rt) = texture_allocate();
		texture_initialize(tuple_get<2>(rt));
		d->render_target_owner.initialize_rid(rid, rt);
		return rid;
	}

	static void render_target_free(RID p_render_target)
	{
		if (!data) {
			return;
		}
		DummyRenderTarget* rt = data->render_target_owner.get_or_null(p_render_target);
		if (rt) {
			if (tuple_get<2>(*rt).is_valid()) {
				texture_free(tuple_get<2>(*rt));
			}
			data->render_target_owner.free(p_render_target);
		}
	}

	static void render_target_set_position(RID p_render_target, int p_x, int p_y)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		tuple_get<0>(*rt) = Point2i(p_x, p_y);
	}

	static Point2i render_target_get_position(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, Point2i());
		return tuple_get<0>(*rt);
	}

	static void render_target_set_size(
		RID p_render_target, int p_width, int p_height, uint32_t p_view_count)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		tuple_get<1>(*rt) = Size2i(p_width, p_height);
	}

	static Size2i render_target_get_size(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, Size2i());
		return tuple_get<1>(*rt);
	}

	static void render_target_set_transparent(RID p_render_target, bool p_is_transparent)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		tuple_get<4>(*rt) = p_is_transparent;
	}

	static bool render_target_is_transparent(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, false);
		return tuple_get<4>(*rt);
	}

	static void render_target_set_direct_to_screen(RID p_render_target, bool p_direct_to_screen)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		tuple_get<3>(*rt) = p_direct_to_screen;
	}

	static bool render_target_is_direct_to_screen(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, false);
		return tuple_get<3>(*rt);
	}

	static RID render_target_get_texture(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, RID());
		return tuple_get<2>(*rt);
	}

	static void render_target_set_msaa(RID p_render_target, RSE::ViewportMSAA p_msaa)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		tuple_get<8>(*rt) = p_msaa;
	}

	static RSE::ViewportMSAA render_target_get_msaa(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, RSE::VIEWPORT_MSAA_DISABLED);
		return tuple_get<8>(*rt);
	}

	static bool render_target_get_msaa_needs_resolve(RID p_render_target) { return false; }

	static void render_target_do_msaa_resolve(RID p_render_target) {}

	static void render_target_set_use_hdr(RID p_render_target, bool p_use_hdr)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		tuple_get<9>(*rt) = p_use_hdr;
	}

	static bool render_target_is_using_hdr(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, false);
		return tuple_get<9>(*rt);
	}

	static void render_target_set_use_debanding(RID p_render_target, bool p_use_debanding) {}

	static void render_target_set_vrs_mode(RID p_render_target, RSE::ViewportVRSMode p_mode) {}

	static void render_target_set_vrs_update_mode(
		RID p_render_target, RSE::ViewportVRSUpdateMode p_mode)
	{
	}

	static void render_target_set_vrs_texture(RID p_render_target, RID p_texture) {}

	static void render_target_request_clear(RID p_render_target, const Color& p_clear_color)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		tuple_get<6>(*rt) = true;
		tuple_get<7>(*rt) = p_clear_color;
	}

	static bool render_target_is_clear_requested(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, false);
		return tuple_get<6>(*rt);
	}

	static Color render_target_get_clear_request_color(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, Color());
		return tuple_get<7>(*rt);
	}

	static void render_target_do_clear_request(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		tuple_get<6>(*rt) = false;
	}

	static void render_target_set_sdf_size_and_scale(
		RID p_render_target, RSE::ViewportSDFOversize p_size, RSE::ViewportSDFScale p_scale)
	{
	}

	static Rect2i render_target_get_sdf_rect(RID p_render_target) { return Rect2i(); }

	static void render_target_mark_sdf_enabled(RID p_render_target, bool p_enabled) {}

	static void render_target_set_override(RID p_render_target, RID p_color_texture,
		RID p_depth_texture, RID p_velocity, RID p_velocity_depth)
	{
	}

	static RID render_target_get_override_color(RID p_render_target) { return RID(); }
	static RID render_target_get_override_depth(RID p_render_target) { return RID(); }
	static RID render_target_get_override_velocity(RID p_render_target) { return RID(); }
	static RID render_target_get_override_velocity_depth(RID p_render_target) { return RID(); }

	static void render_target_set_render_region(RID p_render_target, const Rect2i& p_render_region)
	{
	}

	static Rect2i render_target_get_render_region(RID p_render_target) { return Rect2i(); }

	static void render_target_set_velocity_target_size(
		RID p_render_target, const Size2i& p_target_size)
	{
	}

	static Size2i render_target_get_velocity_target_size(RID p_render_target) { return Size2i(); }

	static bool render_target_was_used(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, false);
		return tuple_get<5>(*rt);
	}

	static void render_target_set_as_unused(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		tuple_get<5>(*rt) = false;
	}

	static void render_target_set_as_current(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		tuple_get<5>(*rt) = true;
	}

	static void set_default_clear_color(const Color& p_color)
	{
		_get_data()->default_clear_color = p_color;
	}

	static Color get_default_clear_color() { return _get_data()->default_clear_color; }

	static RSE::InstanceType get_base_type(RID p_rid);

	static void base_update_dependency(RID p_base, DependencyTracker* p_instance);

	static RID visibility_notifier_allocate() { return RID(); }
	static void visibility_notifier_initialize(RID p_notifier) {}
	static void visibility_notifier_free(RID p_notifier) {}
	static void visibility_notifier_set_aabb(RID p_notifier, const AABB& p_aabb) {}
	static AABB visibility_notifier_get_aabb(RID p_notifier) { return AABB(); }
	static void visibility_notifier_call(RID p_notifier, bool p_enter, bool p_deferred) {}

	static void capture_timestamps_begin() {}
	static void capture_timestamp(const String& p_name) {}
	static uint32_t get_captured_timestamps_count() { return 0; }
	static uint64_t get_captured_timestamps_frame() { return 0; }
	static uint64_t get_captured_timestamp_gpu_time(uint32_t p_index) { return 0; }
	static uint64_t get_captured_timestamp_cpu_time(uint32_t p_index) { return 0; }
	static String get_captured_timestamp_name(uint32_t p_index) { return String(); }

	static void update_dirty_resources() {}
	static void set_debug_generate_wireframes(bool p_generate) {}

	static bool has_os_feature(const String& p_feature)
	{
		return p_feature == "rgtc" || p_feature == "bptc" || p_feature == "s3tc" ||
			   p_feature == "etc2";
	}

	static void update_memory_info() {}

	static uint64_t get_rendering_info(RSE::RenderingInfo p_info) { return 0; }

	static String get_video_adapter_name() { return String(); }
	static String get_video_adapter_vendor() { return String(); }
	static RenderingDeviceEnums::DeviceType get_video_adapter_type()
	{
		return RenderingDeviceEnums::DeviceType::DEVICE_TYPE_OTHER;
	}
	static String get_video_adapter_api_version() { return String(); }

	static Size2i get_maximum_viewport_size() { return Size2i(); }

	static uint32_t get_maximum_shader_varyings() { return 31; }

	static uint64_t get_maximum_uniform_buffer_size() { return 65536; }

	static void set_time(double p_time) {}

	static void update() {}

	static PolygonID request_polygon(const Vector<int>& p_indices, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, const Vector<Point2>& p_uvs = Vector<Point2>(),
		const Vector<int>& p_bones = Vector<int>(),
		const Vector<float>& p_weights = Vector<float>(), int p_count = -1)
	{
		return 0;
	}

	static void free_polygon(PolygonID p_polygon) {}

	static void canvas_render_items(RID p_to_render_target, RCR::Item* p_item_list,
		const Color& p_modulate, RendererCanvasRender::Light* p_light_list,
		RendererCanvasRender::Light* p_directional_list, const Transform2D& p_canvas_transform,
		RSE::CanvasItemTextureFilter p_default_filter,
		RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_vertices_to_pixel,
		bool& r_sdf_used, RenderingServerTypes::RenderInfo* r_render_info = nullptr)
	{
	}

	static void set_debug_redraw(bool p_enabled, double p_time, const Color& p_color) {}

	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source) { return 0; }

	static RID light_create() { return RID(); }

	static void light_set_texture(RID p_rid, RID p_texture) {}

	static void light_set_use_shadow(RID p_rid, bool p_enable) {}

	static void light_update_shadow(RID p_rid, int p_shadow_index, const Transform2D& p_light_xform,
		int p_light_mask, float p_near, float p_far,
		RendererCanvasRender::LightOccluderInstance* p_occluders, const Rect2& p_light_rect)
	{
	}

	static void light_update_directional_shadow(RID p_rid, int p_shadow_index,
		const Transform2D& p_light_xform, int p_light_mask, float p_cull_distance,
		const Rect2& p_clip_rect, RendererCanvasRender::LightOccluderInstance* p_occluders)
	{
	}

	static void render_sdf(
		RID p_render_target, RendererCanvasRender::LightOccluderInstance* p_occluders)
	{
	}

	static RID occluder_polygon_create() { return RID(); }

	static void occluder_polygon_set_shape(
		RID p_occluder, const Vector<Vector2>& p_points, bool p_closed)
	{
	}

	static void occluder_polygon_set_cull_mode(
		RID p_occluder, RSE::CanvasOccluderPolygonCullMode p_mode)
	{
	}

	static void set_shadow_texture_size(int p_size) {}

	static void bind_mesh_storage()
	{
		RendererMeshStorage::mesh_allocate = &RasterizerDummy::mesh_allocate;
		RendererMeshStorage::mesh_initialize = &RasterizerDummy::mesh_initialize;
		RendererMeshStorage::mesh_free = &RasterizerDummy::mesh_free;
		RendererMeshStorage::mesh_set_blend_shape_count =
			&RasterizerDummy::mesh_set_blend_shape_count;
		RendererMeshStorage::mesh_needs_instance = &RasterizerDummy::mesh_needs_instance;
		RendererMeshStorage::mesh_add_surface = &RasterizerDummy::mesh_add_surface;
		RendererMeshStorage::mesh_get_blend_shape_count =
			&RasterizerDummy::mesh_get_blend_shape_count;
		RendererMeshStorage::mesh_set_blend_shape_mode =
			&RasterizerDummy::mesh_set_blend_shape_mode;
		RendererMeshStorage::mesh_get_blend_shape_mode =
			&RasterizerDummy::mesh_get_blend_shape_mode;
		RendererMeshStorage::mesh_surface_update_vertex_region =
			&RasterizerDummy::mesh_surface_update_vertex_region;
		RendererMeshStorage::mesh_surface_update_attribute_region =
			&RasterizerDummy::mesh_surface_update_attribute_region;
		RendererMeshStorage::mesh_surface_update_skin_region =
			&RasterizerDummy::mesh_surface_update_skin_region;
		RendererMeshStorage::mesh_surface_update_index_region =
			&RasterizerDummy::mesh_surface_update_index_region;
		RendererMeshStorage::mesh_surface_set_material =
			&RasterizerDummy::mesh_surface_set_material;
		RendererMeshStorage::mesh_surface_get_material =
			&RasterizerDummy::mesh_surface_get_material;
		RendererMeshStorage::mesh_get_surface = &RasterizerDummy::mesh_get_surface;
		RendererMeshStorage::mesh_surface_get_vertex_buffer_rd_rid =
			&RasterizerDummy::mesh_surface_get_vertex_buffer_rd_rid;
		RendererMeshStorage::mesh_surface_get_attribute_buffer_rd_rid =
			&RasterizerDummy::mesh_surface_get_attribute_buffer_rd_rid;
		RendererMeshStorage::mesh_surface_get_skin_buffer_rd_rid =
			&RasterizerDummy::mesh_surface_get_skin_buffer_rd_rid;
		RendererMeshStorage::mesh_surface_get_index_buffer_rd_rid =
			&RasterizerDummy::mesh_surface_get_index_buffer_rd_rid;
		RendererMeshStorage::mesh_get_surface_count =
			&RasterizerDummy::mesh_get_surface_count;
		RendererMeshStorage::mesh_set_custom_aabb =
			&RasterizerDummy::mesh_set_custom_aabb;
		RendererMeshStorage::mesh_get_custom_aabb =
			&RasterizerDummy::mesh_get_custom_aabb;
		RendererMeshStorage::mesh_get_aabb = &RasterizerDummy::mesh_get_aabb;
		RendererMeshStorage::mesh_set_path = &RasterizerDummy::mesh_set_path;
		RendererMeshStorage::mesh_get_path = &RasterizerDummy::mesh_get_path;
		RendererMeshStorage::mesh_set_shadow_mesh =
			&RasterizerDummy::mesh_set_shadow_mesh;
		RendererMeshStorage::mesh_clear = &RasterizerDummy::mesh_clear;
		RendererMeshStorage::mesh_surface_remove = &RasterizerDummy::mesh_surface_remove;
		RendererMeshStorage::mesh_debug_usage = &RasterizerDummy::mesh_debug_usage;

		RendererMeshStorage::mesh_instance_create =
			&RasterizerDummy::mesh_instance_create;
		RendererMeshStorage::mesh_instance_free = &RasterizerDummy::mesh_instance_free;
		RendererMeshStorage::mesh_instance_set_skeleton =
			&RasterizerDummy::mesh_instance_set_skeleton;
		RendererMeshStorage::mesh_instance_set_blend_shape_weight =
			&RasterizerDummy::mesh_instance_set_blend_shape_weight;
		RendererMeshStorage::mesh_instance_check_for_update =
			&RasterizerDummy::mesh_instance_check_for_update;
		RendererMeshStorage::mesh_instance_set_canvas_item_transform =
			&RasterizerDummy::mesh_instance_set_canvas_item_transform;
		RendererMeshStorage::update_mesh_instances =
			&RasterizerDummy::update_mesh_instances;

		RendererMeshStorage::_multimesh_allocate = &RasterizerDummy::_multimesh_allocate;
		RendererMeshStorage::_multimesh_initialize =
			&RasterizerDummy::_multimesh_initialize;
		RendererMeshStorage::_multimesh_free = &RasterizerDummy::_multimesh_free;
		RendererMeshStorage::_multimesh_allocate_data =
			&RasterizerDummy::_multimesh_allocate_data;
		RendererMeshStorage::_multimesh_get_instance_count =
			&RasterizerDummy::_multimesh_get_instance_count;
		RendererMeshStorage::_multimesh_set_mesh = &RasterizerDummy::_multimesh_set_mesh;
		RendererMeshStorage::_multimesh_instance_set_transform =
			&RasterizerDummy::_multimesh_instance_set_transform;
		RendererMeshStorage::_multimesh_instance_set_transform_2d =
			&RasterizerDummy::_multimesh_instance_set_transform_2d;
		RendererMeshStorage::_multimesh_instance_set_color =
			&RasterizerDummy::_multimesh_instance_set_color;
		RendererMeshStorage::_multimesh_instance_set_custom_data =
			&RasterizerDummy::_multimesh_instance_set_custom_data;
		RendererMeshStorage::_multimesh_set_custom_aabb =
			&RasterizerDummy::_multimesh_set_custom_aabb;
		RendererMeshStorage::_multimesh_get_custom_aabb =
			&RasterizerDummy::_multimesh_get_custom_aabb;
		RendererMeshStorage::_multimesh_get_mesh = &RasterizerDummy::_multimesh_get_mesh;
		RendererMeshStorage::_multimesh_instance_get_transform =
			&RasterizerDummy::_multimesh_instance_get_transform;
		RendererMeshStorage::_multimesh_instance_get_transform_2d =
			&RasterizerDummy::_multimesh_instance_get_transform_2d;
		RendererMeshStorage::_multimesh_instance_get_color =
			&RasterizerDummy::_multimesh_instance_get_color;
		RendererMeshStorage::_multimesh_instance_get_custom_data =
			&RasterizerDummy::_multimesh_instance_get_custom_data;
		RendererMeshStorage::_multimesh_set_buffer =
			&RasterizerDummy::_multimesh_set_buffer;
		RendererMeshStorage::_multimesh_get_command_buffer_rd_rid =
			&RasterizerDummy::_multimesh_get_command_buffer_rd_rid;
		RendererMeshStorage::_multimesh_get_buffer_rd_rid =
			&RasterizerDummy::_multimesh_get_buffer_rd_rid;
		RendererMeshStorage::_multimesh_get_buffer =
			&RasterizerDummy::_multimesh_get_buffer;
		RendererMeshStorage::_multimesh_set_visible_instances =
			&RasterizerDummy::_multimesh_set_visible_instances;
		RendererMeshStorage::_multimesh_get_visible_instances =
			&RasterizerDummy::_multimesh_get_visible_instances;
		RendererMeshStorage::_multimesh_get_aabb = &RasterizerDummy::_multimesh_get_aabb;
		RendererMeshStorage::_multimesh_get_interpolator =
			&RasterizerDummy::_multimesh_get_interpolator;

		RendererMeshStorage::skeleton_allocate = &RasterizerDummy::skeleton_allocate;
		RendererMeshStorage::skeleton_initialize = &RasterizerDummy::skeleton_initialize;
		RendererMeshStorage::skeleton_free = &RasterizerDummy::skeleton_free;
		RendererMeshStorage::skeleton_allocate_data =
			&RasterizerDummy::skeleton_allocate_data;
		RendererMeshStorage::skeleton_set_base_transform_2d =
			&RasterizerDummy::skeleton_set_base_transform_2d;
		RendererMeshStorage::skeleton_get_bone_count =
			&RasterizerDummy::skeleton_get_bone_count;
		RendererMeshStorage::skeleton_bone_set_transform =
			&RasterizerDummy::skeleton_bone_set_transform;
		RendererMeshStorage::skeleton_bone_get_transform =
			&RasterizerDummy::skeleton_bone_get_transform;
		RendererMeshStorage::skeleton_bone_set_transform_2d =
			&RasterizerDummy::skeleton_bone_set_transform_2d;
		RendererMeshStorage::skeleton_bone_get_transform_2d =
			&RasterizerDummy::skeleton_bone_get_transform_2d;
		RendererMeshStorage::skeleton_update_dependency =
			&RasterizerDummy::skeleton_update_dependency;
	}
	static void bind_texture_storage() { RendererTextureStorage::bind<RasterizerDummy>(); }
	static void bind_material_storage();
	static void bind_canvas();
	static void bind_light_storage() { RendererLightStorage::bind<RasterizerDummy>(); }
	static void bind_particles_storage() { RendererParticlesStorage::bind<RasterizerDummy>(); }
	static void bind_utilities();
	static void bind_gi() { RendererGI::bind<RasterizerDummy>(); }
	static void bind_fog() { RendererFog::bind<RasterizerDummy>(); }

	RasterizerDummy() = delete;
	RasterizerDummy(const RasterizerDummy&) = delete;
	~RasterizerDummy() = delete;
};

#endif // !VOLTAIRE_GAME_MODULE

#endif // SERVERS_RENDERING_TEXTURES_2D_H

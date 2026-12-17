/**************************************************************************/
/*  resources_2d_3d.hh                                                    */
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
#ifndef SERVERS_RESOURCES_2D_3D_HH
#define SERVERS_RESOURCES_2D_3D_HH

#include "servers/xr_camera_physics_servers.hh"

class BitMap;
class Curve;
class FastNoiseLite;
class Gradient;
class Material;
class Mesh;
class Viewport;

using Texture = Resource;

struct Texture2DBaseState
{
	mutable RID placeholder_rid;
	Size2 placeholder_size = Size2(1, 1);
	bool is_placeholder = false;
	int pending_width = 0;
	int pending_height = 0;
};

struct ViewportTextureData
{
	NodePath path;
	Viewport* vp = nullptr;
	bool vp_pending = false;
	bool vp_changed = false;
	mutable RID proxy_ph;
	mutable RID proxy;
};

struct ImageTextureData;
struct AtlasTextureData;
struct CompressedTexture2DData;
struct CanvasTextureData;
struct GradientTexture2DData;
struct CurveTextureData;
struct NoiseTexture2DData;
struct ExternalTextureData;
struct DrawableTexture2DData;

class Texture2D : public Resource
{
public:
	enum TextureKind
	{
		KIND_PLACEHOLDER = 0,
		KIND_IMAGE,
		KIND_ATLAS,
		KIND_COMPRESSED,
		KIND_CANVAS,
		KIND_GRADIENT,
		KIND_CURVE,
		KIND_NOISE,
		KIND_VIEWPORT,
		KIND_EXTERNAL,
		KIND_DRAWABLE,
	};

	// KIND_CANVAS enums.
	enum TextureFilter
	{
		TEXTURE_FILTER_PARENT_NODE,
		TEXTURE_FILTER_NEAREST,
		TEXTURE_FILTER_LINEAR,
		TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
		TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
		TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
		TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
		TEXTURE_FILTER_MAX
	};

	enum TextureRepeat
	{
		TEXTURE_REPEAT_PARENT_NODE,
		TEXTURE_REPEAT_DISABLED,
		TEXTURE_REPEAT_ENABLED,
		TEXTURE_REPEAT_MIRROR,
		TEXTURE_REPEAT_MAX,
	};

	// KIND_GRADIENT enums.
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

	// KIND_CURVE enum.
	enum TextureMode
	{
		TEXTURE_MODE_RGB,
		TEXTURE_MODE_RED,
		TEXTURE_MODE_XYZ,
	};

	// KIND_ATLAS constants & types.
	enum
	{
		MAX_FRAMES = 256
	};

	using Frame = Pair<Ref<Texture2D>, float>;
	using AnimData = FlatTuple<RWLock, RID, RID, LocalVector<Frame>, int, int, bool, bool, float, float, uint64_t>;

	// KIND_IMAGE SVG types.
	using SVGData = FlatTuple<String, float, float, bool, bool, RID, HashMap<double, RID>, HashMap<Color, Color>, Size2, Size2>;
	using ScalingLevel = Pair<HashSet<Texture2D*>, int32_t>;

	// KIND_COMPRESSED enums & callback types.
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

	typedef void (*TextureFormatRequestCallback)(const Ref<Texture2D>&);
	typedef void (*TextureFormatRoughnessRequestCallback)(const Ref<Texture2D>&,
		const String& p_normal_path, RSE::TextureDetectRoughnessChannel p_roughness_channel);

	static TextureFormatRequestCallback request_3d_callback;
	static TextureFormatRoughnessRequestCallback request_roughness_callback;
	static TextureFormatRequestCallback request_normal_callback;

	// KIND_EXTERNAL enum.
	enum SourceMode
	{
		SOURCE_EXTERNAL_BUFFER,
		SOURCE_CAMERA_FEED,
	};

	// KIND_DRAWABLE enum.
	enum DrawableFormat
	{
		DRAWABLE_FORMAT_RGBA8,
		DRAWABLE_FORMAT_RGBA8_SRGB,
		DRAWABLE_FORMAT_RGBAH,
		DRAWABLE_FORMAT_RGBAF,
	};

	ViewportTextureData* viewport_data = nullptr;
	ViewportTextureData* _ensure_viewport_data();

private:
	friend class Viewport;

	static Mutex svg_mutex;
	static HashMap<double, ScalingLevel> scaling_levels;
	static bool keep_all_compressed_buffers;

	TextureKind kind = KIND_PLACEHOLDER;
	Texture2DBaseState base_state;

	ImageTextureData* image_data = nullptr;
	AtlasTextureData* atlas_data = nullptr;
	CompressedTexture2DData* compressed_data = nullptr;
	CanvasTextureData* canvas_data = nullptr;
	GradientTexture2DData* gradient_data = nullptr;
	CurveTextureData* curve_data = nullptr;
	NoiseTexture2DData* noise_data = nullptr;
	ExternalTextureData* external_data = nullptr;
	DrawableTexture2DData* drawable_data = nullptr;

	ImageTextureData* _ensure_image_data();
	AtlasTextureData* _ensure_atlas_data();
	CompressedTexture2DData* _ensure_compressed_data();
	CanvasTextureData* _ensure_canvas_data();
	GradientTexture2DData* _ensure_gradient_data();
	CurveTextureData* _ensure_curve_data();
	NoiseTexture2DData* _ensure_noise_data();
	ExternalTextureData* _ensure_external_data();
	DrawableTexture2DData* _ensure_drawable_data();

	// KIND_IMAGE SVG helpers.
	SVGData* _ensure_svg_data();
	void _svg_remove_scale(double p_scale);
	RID _svg_ensure_scale(double p_scale) const;
	RID _svg_load_at_scale(double p_scale, bool p_set_size) const;
	void _svg_update_texture();
	void _svg_clear();
	void _svg_destroy();

	// KIND_ATLAS helpers.
	Rect2 _get_region_rect() const;
	AnimData* _ensure_anim();
	void _update_proxy() const;

	// KIND_COMPRESSED helpers.
	Error _load_data(const String& p_path, int& r_width, int& r_height, Ref<Image>& image,
		bool& r_request_3d, bool& r_request_normal, bool& r_request_roughness, int& mipmap_limit,
		int p_size_limit = 0);
	static void _requested_3d(void* p_ud);
	static void _requested_roughness(void* p_ud, const String& p_normal_path,
		RSE::TextureDetectRoughnessChannel p_roughness_channel);
	static void _requested_normal(void* p_ud);
	Vector<uint8_t> _get_compressed_data() const;
	void _set_compressed_data(const Vector<uint8_t>& p_data);

	// KIND_GRADIENT helpers.
	float _get_gradient_offset_at(int x, int y) const;
	void _gradient_queue_update();
	void _gradient_update() const;

	// KIND_CURVE helper.
	void _curve_update();

	// KIND_NOISE helpers (implemented in servers/media_image_modules.cc).
	void _free_noise_data();
	void _noise_set_width(int p_width);
	void _noise_set_height(int p_height);
	int _noise_get_width() const;
	int _noise_get_height() const;
	RID _noise_get_rid() const;
	Ref<Image> _noise_get_image() const;
	void _noise_queue_update();
	Ref<Image> _noise_generate_texture();
	void _noise_set_texture_image(const Ref<Image>& p_image);
	Ref<Image> _noise_modulate_with_gradient(Ref<Image> p_image, Ref<Gradient> p_gradient);

	// KIND_EXTERNAL helper.
	void _external_ensure_created() const;

	// KIND_DRAWABLE helper.
	void _drawable_initialize();

protected:
	void reset_local_to_scene() override;

public:
	TextureKind get_kind() const { return kind; }

	Image::Format get_format() const;
	int get_mipmap_count() const;
	int get_width() const;
	int get_height() const;
	Size2 get_size() const;

	void set_width(int p_width);
	void set_height(int p_height);

	bool is_pixel_opaque(int p_x, int p_y) const;
	bool has_alpha() const;
	bool has_mipmaps() const;

	RID get_rid() const override;
	RID get_scaled_rid() const;

	void draw(RID p_canvas_item, const Point2& p_pos,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const;
	void draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile = false,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const;
	void draw_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = true) const;
	bool get_rect_region(
		const Rect2& p_rect, const Rect2& p_src_rect, Rect2& r_rect, Rect2& r_src_rect) const;

	Ref<Image> get_image() const;

	static Ref<Texture2D> create_placeholder_2d(Size2 p_size = Size2(1, 1));
	Ref<Resource> create_placeholder() const;

	void set_path(const String& p_path, bool p_take_over = false) override;
	void reload_from_file() override;
	void setup_local_to_scene() override;

	// KIND_IMAGE operations.
	void set_image(const Ref<Image>& p_image);
	static Ref<Texture2D> create_from_image(const Ref<Image>& p_image);
	static Ref<Texture2D> create_from_string(const String& p_source, float p_scale = 1.0f,
		float p_saturation = 1.0f, const HashMap<Color, Color>& p_color_map = HashMap<Color, Color>());
	bool is_svg() const;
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
	void update(const Ref<Image>& p_image);
	void draw_msdf_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1), int p_outline_size = 0, float p_px_range = 1.0,
		float p_scale = 1.0) const;
	void draw_lcd_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1)) const;
	void set_size_override(const Size2& p_size);
	void set_size_override(const Size2i& p_size) { set_size_override(Size2(p_size)); }
	Size2 get_size_override() const;

	// KIND_ATLAS operations.
	void set_atlas(const Ref<Texture2D>& p_atlas);
	Ref<Texture2D> get_atlas() const;
	void set_region(const Rect2& p_region);
	Rect2 get_region() const;
	void set_margin(const Rect2& p_margin);
	Rect2 get_margin() const;
	void set_filter_clip(const bool p_enable);
	bool has_filter_clip() const;
	bool is_animated() const;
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

	// KIND_COMPRESSED operations.
	static Ref<Image> load_image_from_file(Ref<FileAccess> p_file, int p_size_limit);
	Error load(const String& p_path);
	String get_load_path() const;
	bool is_portable_texture() const;
	CompressionMode get_compression_mode() const;
	void create_from_image(const Ref<Image>& p_image, CompressionMode p_compression_mode,
		bool p_normal_map = false, float p_lossy_quality = 0.8f);
	void set_keep_compressed_buffer(bool p_keep);
	bool is_keeping_compressed_buffer() const;
	void set_basisu_compressor_params(int p_uastc_level, float p_rdo_quality_loss);
	static void set_keep_all_compressed_buffers(bool p_keep);
	static bool is_keeping_all_compressed_buffers();

	// KIND_CANVAS operations.
	void set_diffuse_texture(const Ref<Texture2D>& p_diffuse);
	Ref<Texture2D> get_diffuse_texture() const;
	void set_normal_texture(const Ref<Texture2D>& p_normal);
	Ref<Texture2D> get_normal_texture() const;
	void set_specular_texture(const Ref<Texture2D>& p_specular);
	Ref<Texture2D> get_specular_texture() const;
	void set_specular_color(const Color& p_color);
	Color get_specular_color() const;
	void set_specular_shininess(real_t p_shininess);
	real_t get_specular_shininess() const;
	void set_texture_filter(TextureFilter p_filter);
	TextureFilter get_texture_filter() const;
	void set_texture_repeat(TextureRepeat p_repeat);
	TextureRepeat get_texture_repeat() const;
	void set_mesh(const Ref<Mesh>& p_mesh);
	Ref<Mesh> get_mesh() const;
	void set_image_size(const Size2& p_size);
	Size2 get_image_size() const;
	void set_base_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_base_texture() const;

	// KIND_GRADIENT operations.
	void set_gradient(Ref<Gradient> p_gradient);
	Ref<Gradient> get_gradient() const;
	bool is_1d_texture() const;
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
	void update_now() const;

	// KIND_CURVE operations.
	void set_texture_mode(TextureMode p_mode);
	TextureMode get_texture_mode() const;
	void ensure_default_setup(float p_min = 0, float p_max = 1);
	void set_curve(Ref<Curve> p_curve);
	Ref<Curve> get_curve() const;
	void set_curve_x(Ref<Curve> p_curve);
	Ref<Curve> get_curve_x() const;
	void set_curve_y(Ref<Curve> p_curve);
	Ref<Curve> get_curve_y() const;
	void set_curve_z(Ref<Curve> p_curve);
	Ref<Curve> get_curve_z() const;

	// KIND_NOISE operations (implemented in servers/media_image_modules.cc).
	void set_noise(Ref<FastNoiseLite> p_noise);
	Ref<FastNoiseLite> get_noise() const;
	void set_invert(bool p_invert);
	bool get_invert() const;
	void set_in_3d_space(bool p_enable);
	bool is_in_3d_space() const;
	void set_generate_mipmaps(bool p_enable);
	bool is_generating_mipmaps() const;
	void set_seamless(bool p_seamless);
	bool get_seamless() const;
	void set_seamless_blend_skirt(real_t p_blend_skirt);
	real_t get_seamless_blend_skirt() const;
	void set_as_normal_map(bool p_as_normal_map);
	bool is_normal_map() const;
	void set_bump_strength(float p_bump_strength);
	float get_bump_strength() const;
	void set_normalize(bool p_normalize);
	bool is_normalized() const;
	void set_color_ramp(const Ref<Gradient>& p_gradient);
	Ref<Gradient> get_color_ramp() const;

	// KIND_VIEWPORT operations (implemented in scene/main/scene_tree.cc).
	void set_viewport_path_in_scene(const NodePath& p_path);
	NodePath get_viewport_path_in_scene() const;
	void _err_print_viewport_not_set() const;
	int _viewport_get_width() const;
	int _viewport_get_height() const;
	Size2 _viewport_get_size() const;
	RID _viewport_get_rid() const;
	Ref<Image> _viewport_get_image() const;
	void _viewport_reset_local_to_scene();
	void _viewport_cleanup();

	// KIND_EXTERNAL operations.
	void set_source_mode(SourceMode p_mode);
	SourceMode get_source_mode() const;
	uint64_t get_external_texture_id() const;
	void set_size(const Size2& p_size);
	void set_external_buffer_id(uint64_t p_external_buffer);
	void set_camera_feed_id(int p_new_id);
	int get_camera_feed_id() const;
	void set_which_feed(int p_which);
	int get_which_feed() const;
	void set_camera_active(bool p_active);
	bool get_camera_active() const;

	// KIND_DRAWABLE operations.
	void set_drawable_format(DrawableFormat p_format);
	DrawableFormat get_drawable_format() const;
	void set_use_mipmaps(bool p_mipmaps);
	bool get_use_mipmaps() const;
	void setup(int p_width, int p_height, DrawableFormat p_format,
		const Color& p_modulate = Color(1, 1, 1, 1), bool p_use_mipmaps = false);
	void blit_rect(const Rect2i p_rect, const Ref<Texture2D>& p_source,
		const Color& p_modulate = Color(1, 1, 1, 1), int p_mipmap = 0);
	void blit_rect(const Rect2i p_rect, const Ref<Texture2D>& p_source,
		const Color& p_modulate, int p_mipmap, const Ref<Material>& p_material);
	void generate_mipmaps();

	explicit Texture2D(TextureKind p_kind = KIND_PLACEHOLDER);
	explicit Texture2D(bool p_1d);
	explicit Texture2D(TextureMode p_mode);
	explicit Texture2D(SourceMode p_mode);
	~Texture2D() override;
};

using ImageTexture = Texture2D;
using AtlasTexture = Texture2D;
using CompressedTexture2D = Texture2D;
using CanvasTexture = Texture2D;
using GradientTexture2D = Texture2D;
using CurveTexture = Texture2D;
using NoiseTexture2D = Texture2D;
using ViewportTexture = Texture2D;
using ExternalTexture = Texture2D;
using DrawableTexture2D = Texture2D;

/**
 * Tagged layered texture resource supporting placeholder, runtime image, and compressed data.
 */
class TextureLayered final : public Resource
{
public:
	enum Kind
	{
		KIND_PLACEHOLDER = 0,
		KIND_IMAGE = 1,
		KIND_COMPRESSED = 2,
	};

	enum LayeredType
	{
		LAYERED_TYPE_2D_ARRAY,
		LAYERED_TYPE_CUBEMAP,
		LAYERED_TYPE_CUBEMAP_ARRAY
	};

	enum DataFormat
	{
		DATA_FORMAT_IMAGE,
		DATA_FORMAT_PNG,
		DATA_FORMAT_WEBP,
		DATA_FORMAT_BASIS_UNIVERSAL,
	};

	enum
	{
		FORMAT_VERSION = 1
	};

	enum FormatBits
	{
		FORMAT_BIT_STREAM = 1 << 22,
		FORMAT_BIT_HAS_MIPMAPS = 1 << 23,
	};

	// Placeholder layered texture state (KIND_PLACEHOLDER).
	struct PlaceholderData
	{
		Size2i size = Size2i(1, 1);
		int layers = 1;
		bool is_placeholder = false;
	};

	// Runtime image layered texture state (KIND_IMAGE).
	struct ImageData
	{
		Image::Format format = Image::FORMAT_L8;
		int width = 0;
		int height = 0;
		int layers = 0;
		bool mipmaps = false;
	};

	// Stream/file compressed layered texture state (KIND_COMPRESSED).
	struct CompressedData
	{
		String path_to_file;
		Image::Format format = Image::FORMAT_L8;
		int width = 0;
		int height = 0;
		int layers = 0;
		bool mipmaps = false;
	};

private:
	Kind kind = KIND_PLACEHOLDER;
	LayeredType layered_type = LAYERED_TYPE_2D_ARRAY;
	mutable RID texture_rid;
	PlaceholderData placeholder_data;
	ImageData image_data;
	CompressedData compressed_data;

	Error _load_compressed_data(
		const String& p_path, Vector<Ref<Image>>& images, int& mipmap_limit, int p_size_limit = 0);

public:
	Kind get_kind() const { return kind; }

	void set_layered_type(LayeredType p_type);
	LayeredType get_layered_type() const;

	Image::Format get_format() const;
	int get_width() const;
	int get_height() const;
	int get_layers() const;
	bool has_mipmaps() const;
	Ref<Image> get_layer_data(int p_layer) const;

	// KIND_IMAGE operations.
	Error create_from_images(Vector<Ref<Image>> p_images);
	void update_layer(const Ref<Image>& p_image, int p_layer);

	// KIND_COMPRESSED operations.
	Error load(const String& p_path);
	String get_load_path() const;

	RID get_rid() const override;
	void set_path(const String& p_path, bool p_take_over = false) override;
	void reload_from_file() override;

	static Ref<TextureLayered> create_placeholder_layered(
		LayeredType p_type = LAYERED_TYPE_2D_ARRAY, const Size2i& p_size = Size2i(1, 1),
		int p_layers = 1);
	Ref<Resource> create_placeholder() const;

	explicit TextureLayered(
		Kind p_kind = KIND_PLACEHOLDER, LayeredType p_layered_type = LAYERED_TYPE_2D_ARRAY);
	~TextureLayered();
};

class FastNoiseLite;
class Gradient;

/**
 * Tagged 3D texture resource supporting placeholder, runtime image, compressed, and procedural
 * noise data.
 */
class Texture3D final : public Resource
{
public:
	enum Kind
	{
		KIND_PLACEHOLDER = 0,
		KIND_IMAGE = 1,
		KIND_COMPRESSED = 2,
		KIND_NOISE = 3,
	};

	enum DataFormat
	{
		DATA_FORMAT_IMAGE,
		DATA_FORMAT_PNG,
		DATA_FORMAT_WEBP,
		DATA_FORMAT_BASIS_UNIVERSAL,
	};

	enum
	{
		FORMAT_VERSION = 1
	};

	enum FormatBits
	{
		FORMAT_BIT_STREAM = 1 << 22,
		FORMAT_BIT_HAS_MIPMAPS = 1 << 23,
	};

	// Placeholder 3D texture state (KIND_PLACEHOLDER).
	struct PlaceholderData
	{
		Vector3i size = Vector3i(1, 1, 1);
		bool is_placeholder = false;
	};

	// Runtime image 3D texture state (KIND_IMAGE).
	struct ImageData
	{
		Image::Format format = Image::FORMAT_L8;
		int width = 1;
		int height = 1;
		int depth = 1;
		bool mipmaps = false;
		bool images_stored = false;
	};

	// Stream/file compressed 3D texture state (KIND_COMPRESSED).
	struct CompressedData
	{
		String path_to_file;
		Image::Format format = Image::FORMAT_L8;
		int width = 0;
		int height = 0;
		int depth = 0;
		bool mipmaps = false;
	};

	// Procedural 3D noise texture state (KIND_NOISE; defined in servers/media_image_modules.cc).
	struct NoiseData;

private:
	Kind kind = KIND_PLACEHOLDER;
	mutable RID texture_rid;
	PlaceholderData placeholder_data;
	ImageData image_data;
	CompressedData compressed_data;
	NoiseData* noise_data = nullptr;

	Error _load_compressed_data(const String& p_path, Vector<Ref<Image>>& r_data,
		Image::Format& r_format, int& r_width, int& r_height, int& r_depth, bool& r_mipmaps);

	void _init_noise_data();
	void _free_noise_data();
	Image::Format _get_noise_format() const;
	int _get_noise_width() const;
	int _get_noise_height() const;
	int _get_noise_depth() const;
	void _queue_noise_update();
	Ref<Image> _modulate_noise_with_gradient(Ref<Image> p_image, Ref<Gradient> p_gradient);

public:
	Kind get_kind() const { return kind; }

	Image::Format get_format() const;
	int get_width() const;
	int get_height() const;
	int get_depth() const;
	bool has_mipmaps() const;
	Vector<Ref<Image>> get_data() const;

	// KIND_IMAGE operations.
	Error create(Image::Format p_format, int p_width, int p_height, int p_depth, bool p_mipmaps,
		const Vector<Ref<Image>>& p_data);
	void update(const Vector<Ref<Image>>& p_data);

	// KIND_COMPRESSED operations.
	Error load(const String& p_path);
	String get_load_path() const;

	// KIND_NOISE operations.
	void set_noise(Ref<FastNoiseLite> p_noise);
	Ref<FastNoiseLite> get_noise() const;
	void set_width(int p_width);
	void set_height(int p_height);
	void set_depth(int p_depth);
	void set_invert(bool p_invert);
	bool get_invert() const;
	void set_seamless(bool p_seamless);
	bool get_seamless() const;
	void set_seamless_blend_skirt(real_t p_blend_skirt);
	real_t get_seamless_blend_skirt() const;
	void set_normalize(bool p_normalize);
	bool is_normalized() const;
	void set_color_ramp(const Ref<Gradient>& p_gradient);
	Ref<Gradient> get_color_ramp() const;

	RID get_rid() const override;
	void set_path(const String& p_path, bool p_take_over = false) override;
	void reload_from_file() override;

	static Ref<Texture3D> create_placeholder_3d(const Vector3i& p_size = Vector3i(1, 1, 1));
	Ref<Resource> create_placeholder() const;

	explicit Texture3D(Kind p_kind = KIND_PLACEHOLDER);
	~Texture3D();
};





class TextLine;
class TextParagraph;

/**
 * Tagged font resource supporting font files, variations, and OS system font lookups.
 */
class Font final : public Resource
{
public:
	enum Kind
	{
		KIND_FILE = 0,
		KIND_VARIATION = 1,
		KIND_SYSTEM = 2,
	};

	// Font file data and rendering settings (KIND_FILE & shared settings).
	struct FileData
	{
		const uint8_t* data_ptr = nullptr;
		size_t data_size = 0;
		mutable PackedByteArray data;

		TextServer::FontAntialiasing antialiasing = TextServer::FONT_ANTIALIASING_GRAY;
		bool mipmaps = false;
		bool disable_embedded_bitmaps = true;
		bool msdf = false;
		int msdf_pixel_range = 16;
		int msdf_size = 48;
		int fixed_size = 0;
		TextServer::FixedSizeScaleMode fixed_size_scale_mode = TextServer::FIXED_SIZE_SCALE_DISABLE;
		bool force_autohinter = false;
		bool modulate_color_glyphs = false;
		bool allow_system_fallback = true;
		TextServer::Hinting hinting = TextServer::HINTING_LIGHT;
		TextServer::SubpixelPositioning subpixel_positioning = TextServer::SUBPIXEL_POSITIONING_AUTO;
		bool keep_rounding_remainders = true;
		double oversampling_override = 0.0;

		HashMap<String, bool> language_support_overrides;
		HashMap<String, bool> script_support_overrides;

#ifndef DISABLE_DEPRECATED
		real_t bmp_height = 0.0;
		real_t bmp_ascent = 0.0;
#endif
		mutable Vector<RID> rids;
	};

	// Font variation parameters (KIND_VARIATION).
	struct VariationData
	{
		mutable Ref<Font> theme_font;
		Ref<Font> base_font;
		real_t variation_embolden = 0.f;
		int variation_face_index = 0;
		Transform2D variation_transform;
		int extra_spacing[TextServer::SPACING_MAX] = {0, 0, 0, 0};
		float baseline_offset = 0.0f;
		int64_t palette_index = 0;
		Vector<Color> custom_colors;
	};

	// OS system font lookup state (KIND_SYSTEM).
	struct SystemData
	{
		PackedStringArray names;
		bool italic = false;
		int weight = 400;
		int stretch = 100;
		mutable Ref<Font> theme_font;
		Ref<Font> base_font;
		Vector<int> face_indices;
		int ftr_weight = 0;
		int ftr_stretch = 0;
		int ftr_italic = 0;
	};

private:
	struct ShapedTextKey
	{
		String text;
		int font_size = 14;
		float width = 0.f;
		uint32_t jst_flags = TextServer::JUSTIFICATION_NONE;
		uint32_t brk_flags = TextServer::BREAK_MANDATORY;
		TextServer::Direction direction = TextServer::DIRECTION_AUTO;
		TextServer::Orientation orientation = TextServer::ORIENTATION_HORIZONTAL;

		bool operator==(const ShapedTextKey& p_b) const
		{
			return (font_size == p_b.font_size) && (width == p_b.width) &&
				   (jst_flags == p_b.jst_flags) && (brk_flags == p_b.brk_flags) &&
				   (direction == p_b.direction) && (orientation == p_b.orientation) &&
				   (text == p_b.text);
		}

		ShapedTextKey() {}

		ShapedTextKey(const String& p_text, int p_font_size, float p_width, uint32_t p_jst_flags,
			uint32_t p_brk_flags, TextServer::Direction p_direction,
			TextServer::Orientation p_orientation) :
			text(p_text),
			font_size(p_font_size),
			width(p_width),
			jst_flags(p_jst_flags),
			brk_flags(p_brk_flags),
			direction(p_direction),
			orientation(p_orientation)
		{
		}

		_FORCE_INLINE_ uint32_t hash() const
		{
			uint32_t h = text.hash();
			h = hash_murmur3_one_32(font_size, h);
			h = hash_murmur3_one_float(width, h);
			h = hash_murmur3_one_32(brk_flags | (jst_flags << 6) | (direction << 12) | (orientation << 15), h);
			return hash_fmix32(h);
		}
	};

	Kind kind = KIND_FILE;
	FileData file_data;
	VariationData* var_data = nullptr;
	SystemData* sys_data = nullptr;

	mutable LRUCache<ShapedTextKey, Ref<TextLine>> cache;
	mutable LRUCache<ShapedTextKey, Ref<TextParagraph>> cache_wrap;
	mutable bool dirty_rids = true;

	static constexpr int MAX_FALLBACK_DEPTH = 64;

	_FORCE_INLINE_ void _clear_cache();
	void _update_base_font();
	void _update_rids_fb(const Font* p_f, int p_depth) const;
	void _update_rids() const;

	void _convert_packed_8bit(Ref<Image>& p_source, int p_page, int p_sz);
	void _convert_packed_4bit(Ref<Image>& p_source, int p_page, int p_sz);
	void _convert_rgba_4bit(Ref<Image>& p_source, int p_page, int p_sz);
	void _convert_mono_8bit(Ref<Image>& p_source, int p_page, int p_ch, int p_sz, int p_ol);
	void _convert_mono_4bit(Ref<Image>& p_source, int p_page, int p_ch, int p_sz, int p_ol);

#ifndef DISABLE_DEPRECATED
	void _draw_string_bind_compat_104872(RID p_canvas_item, const Point2& p_pos,
		const String& p_text, HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT,
		float p_width = -1, int p_font_size = DEFAULT_FONT_SIZE,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	void _draw_multiline_string_bind_compat_104872(RID p_canvas_item, const Point2& p_pos,
		const String& p_text, HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT,
		float p_width = -1, int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	void _draw_string_outline_bind_compat_104872(RID p_canvas_item, const Point2& p_pos,
		const String& p_text, HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT,
		float p_width = -1, int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	void _draw_multiline_string_outline_bind_compat_104872(RID p_canvas_item, const Point2& p_pos,
		const String& p_text, HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT,
		float p_width = -1, int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1,
		int p_size = 1, const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	real_t _draw_char_bind_compat_104872(RID p_canvas_item, const Point2& p_pos, char32_t p_char,
		int p_font_size = DEFAULT_FONT_SIZE, const Color& p_modulate = Color(1.0, 1.0, 1.0)) const;
	real_t _draw_char_outline_bind_compat_104872(RID p_canvas_item, const Point2& p_pos,
		char32_t p_char, int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0)) const;
	static void _bind_compatibility_methods();
#endif

public:
	static constexpr int DEFAULT_FONT_SIZE = 16;

	Kind get_kind() const { return kind; }
	void reset_state() override;

	bool _is_cyclic(const Ref<Font>& p_f, int p_depth) const;
	bool _is_base_cyclic(const Ref<Font>& p_f, int p_depth) const;
	void _invalidate_rids();
	RID _get_rid() const;

	// Font metrics & queries.
	real_t get_height(int p_font_size) const;
	real_t get_ascent(int p_font_size) const;
	real_t get_descent(int p_font_size) const;
	real_t get_underline_position(int p_font_size) const;
	real_t get_underline_thickness(int p_font_size) const;

	String get_font_name() const;
	String get_font_style_name() const;
	uint32_t get_font_style() const;
	int get_font_weight() const;
	int get_font_stretch() const;

	int64_t get_palette_count() const;
	String get_palette_name(int64_t p_index) const;
	Vector<Color> get_palette_colors(int64_t p_index) const;

	int get_spacing(TextServer::SpacingType p_spacing) const;
	void set_cache_capacity(int p_single_line, int p_multi_line);

	Size2 get_string_size(const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	Size2 get_multiline_string_size(const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1,
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;

	void draw_string(RID p_canvas_item, const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;
	void draw_multiline_string(RID p_canvas_item, const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;
	void draw_string_outline(RID p_canvas_item, const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;
	void draw_multiline_string_outline(RID p_canvas_item, const Point2& p_pos,
		const String& p_text, HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT,
		float p_width = -1, int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1,
		int p_size = 1, const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;

	Size2 get_char_size(char32_t p_char, int p_font_size = DEFAULT_FONT_SIZE) const;
	real_t draw_char(RID p_canvas_item, const Point2& p_pos, char32_t p_char,
		int p_font_size = DEFAULT_FONT_SIZE, const Color& p_modulate = Color(1.0, 1.0, 1.0),
		float p_oversampling = 0.0) const;
	real_t draw_char_outline(RID p_canvas_item, const Point2& p_pos, char32_t p_char,
		int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0), float p_oversampling = 0.0) const;

	bool has_char(char32_t p_char) const;
	String get_supported_chars() const;
	bool is_language_supported(const String& p_language) const;
	bool is_script_supported(const String& p_script) const;
	int64_t get_face_count() const;

	// FileData & SystemData operations.
	Error _load_bitmap_font(const String& p_path, List<String>* r_image_files);
	Error load_bitmap_font(const String& p_path);
	Error load_dynamic_font(const String& p_path);

	void set_data_ptr(const uint8_t* p_data, size_t p_size);
	void set_data(const PackedByteArray& p_data);
	PackedByteArray get_data() const;

	void set_font_name(const String& p_name);
	void set_font_style_name(const String& p_name);
	void set_font_style(uint32_t p_style);
	void set_font_weight(int p_weight);
	void set_font_stretch(int p_stretch);

	void set_antialiasing(TextServer::FontAntialiasing p_antialiasing);
	TextServer::FontAntialiasing get_antialiasing() const;
	void set_disable_embedded_bitmaps(bool p_disable_embedded_bitmaps);
	bool get_disable_embedded_bitmaps() const;
	void set_generate_mipmaps(bool p_generate_mipmaps);
	bool get_generate_mipmaps() const;
	void set_multichannel_signed_distance_field(bool p_msdf);
	bool is_multichannel_signed_distance_field() const;
	void set_msdf_pixel_range(int p_msdf_pixel_range);
	int get_msdf_pixel_range() const;
	void set_msdf_size(int p_msdf_size);
	int get_msdf_size() const;
	void set_fixed_size(int p_fixed_size);
	int get_fixed_size() const;
	void set_fixed_size_scale_mode(TextServer::FixedSizeScaleMode p_fixed_size_scale_mode);
	TextServer::FixedSizeScaleMode get_fixed_size_scale_mode() const;
	void set_allow_system_fallback(bool p_allow_system_fallback);
	bool is_allow_system_fallback() const;
	void set_force_autohinter(bool p_force_autohinter);
	bool is_force_autohinter() const;
	void set_modulate_color_glyphs(bool p_modulate);
	bool is_modulate_color_glyphs() const;
	void set_hinting(TextServer::Hinting p_hinting);
	TextServer::Hinting get_hinting() const;
	void set_subpixel_positioning(TextServer::SubpixelPositioning p_subpixel);
	TextServer::SubpixelPositioning get_subpixel_positioning() const;
	void set_keep_rounding_remainders(bool p_keep_rounding_remainders);
	bool get_keep_rounding_remainders() const;
	void set_oversampling(real_t p_oversampling);
	real_t get_oversampling() const;

	int get_cache_count() const;
	void clear_cache();
	void remove_cache(int p_cache_index);
	void clear_size_cache(int p_cache_index);
	void remove_size_cache(int p_cache_index, const Vector2i& p_size);
	void set_embolden(int p_cache_index, float p_strength);
	float get_embolden(int p_cache_index) const;
	void set_transform(int p_cache_index, Transform2D p_transform);
	Transform2D get_transform(int p_cache_index) const;
	void set_extra_spacing(int p_cache_index, TextServer::SpacingType p_spacing, int64_t p_value);
	int64_t get_extra_spacing(int p_cache_index, TextServer::SpacingType p_spacing) const;
	float get_extra_baseline_offset(int p_cache_index) const;
	void set_extra_baseline_offset(int p_cache_index, float p_baseline_offset);
	void set_face_index(int p_cache_index, int64_t p_index);
	int64_t get_face_index(int p_cache_index) const;
	void set_cache_ascent(int p_cache_index, int p_size, real_t p_ascent);
	real_t get_cache_ascent(int p_cache_index, int p_size) const;
	void set_cache_descent(int p_cache_index, int p_size, real_t p_descent);
	real_t get_cache_descent(int p_cache_index, int p_size) const;
	void set_cache_underline_position(int p_cache_index, int p_size, real_t p_underline_position);
	real_t get_cache_underline_position(int p_cache_index, int p_size) const;
	void set_cache_underline_thickness(int p_cache_index, int p_size, real_t p_underline_thickness);
	real_t get_cache_underline_thickness(int p_cache_index, int p_size) const;
	void set_cache_scale(int p_cache_index, int p_size, real_t p_scale);
	real_t get_cache_scale(int p_cache_index, int p_size) const;
	int get_texture_count(int p_cache_index, const Vector2i& p_size) const;
	void clear_textures(int p_cache_index, const Vector2i& p_size);
	void remove_texture(int p_cache_index, const Vector2i& p_size, int p_texture_index);
	void set_texture_image(
		int p_cache_index, const Vector2i& p_size, int p_texture_index, const Ref<Image>& p_image);
	Ref<Image> get_texture_image(
		int p_cache_index, const Vector2i& p_size, int p_texture_index) const;
	void set_texture_offsets(int p_cache_index, const Vector2i& p_size, int p_texture_index,
		const PackedInt32Array& p_offset);
	PackedInt32Array get_texture_offsets(
		int p_cache_index, const Vector2i& p_size, int p_texture_index) const;
	PackedInt32Array get_glyph_list(int p_cache_index, const Vector2i& p_size) const;
	void clear_glyphs(int p_cache_index, const Vector2i& p_size);
	void remove_glyph(int p_cache_index, const Vector2i& p_size, int32_t p_glyph);
	void set_glyph_advance(int p_cache_index, int p_size, int32_t p_glyph, const Vector2& p_advance);
	Vector2 get_glyph_advance(int p_cache_index, int p_size, int32_t p_glyph) const;
	void set_glyph_offset(
		int p_cache_index, const Vector2i& p_size, int32_t p_glyph, const Vector2& p_offset);
	Vector2 get_glyph_offset(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const;
	void set_glyph_size(
		int p_cache_index, const Vector2i& p_size, int32_t p_glyph, const Vector2& p_gl_size);
	Vector2 get_glyph_size(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const;
	void set_glyph_uv_rect(
		int p_cache_index, const Vector2i& p_size, int32_t p_glyph, const Rect2& p_uv_rect);
	Rect2 get_glyph_uv_rect(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const;
	void set_glyph_texture_idx(
		int p_cache_index, const Vector2i& p_size, int32_t p_glyph, int p_texture_idx);
	int get_glyph_texture_idx(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const;
	void clear_kerning_map(int p_cache_index, int p_size);
	void remove_kerning(int p_cache_index, int p_size, const Vector2i& p_glyph_pair);
	void set_kerning(
		int p_cache_index, int p_size, const Vector2i& p_glyph_pair, const Vector2& p_kerning);
	Vector2 get_kerning(int p_cache_index, int p_size, const Vector2i& p_glyph_pair) const;
	void render_range(int p_cache_index, const Vector2i& p_size, char32_t p_start, char32_t p_end);
	void render_glyph(int p_cache_index, const Vector2i& p_size, int32_t p_index);

	void set_language_support_override(const String& p_language, bool p_supported);
	bool get_language_support_override(const String& p_language) const;
	void remove_language_support_override(const String& p_language);
	Vector<String> get_language_support_overrides() const;
	void set_script_support_override(const String& p_script, bool p_supported);
	bool get_script_support_override(const String& p_script) const;
	void remove_script_support_override(const String& p_script);
	Vector<String> get_script_support_overrides() const;

	int32_t get_glyph_index(
		int p_size, char32_t p_char, char32_t p_variation_selector = 0x0000) const;
	char32_t get_char_from_glyph_index(int p_size, int32_t p_glyph_index) const;

	// VariationData & SystemData operations.
	Ref<Font> get_base_font() const;
	void set_base_font(const Ref<Font>& p_font);
	Ref<Font> _get_base_font_or_default() const;

	void set_variation_embolden(float p_strength);
	float get_variation_embolden() const;
	void set_variation_transform(Transform2D p_transform);
	Transform2D get_variation_transform() const;
	void set_variation_face_index(int p_face_index);
	int get_variation_face_index() const;
	void set_spacing(TextServer::SpacingType p_spacing, int p_value);
	float get_baseline_offset() const;
	void set_baseline_offset(float p_baseline_offset);
	int64_t get_palette_index() const;
	void set_palette_index(int64_t p_palette_index);
	Vector<Color> get_palette_custom_colors() const;
	void set_palette_custom_colors(const Vector<Color>& p_colors);

	void set_font_names(const PackedStringArray& p_names);
	PackedStringArray get_font_names() const;
	void set_font_italic(bool p_italic);
	bool get_font_italic() const;

	explicit Font(Kind p_kind = KIND_FILE);
	~Font();
};

/*************************************************************************/

class TextLine
{
	VOLTAIRE_REFCOUNT_BODY(TextLine)

private:
	RID rid;

	mutable bool dirty = true;

	float width = -1.0;
	uint32_t flags = TextServer::JUSTIFICATION_WORD_BOUND | TextServer::JUSTIFICATION_KASHIDA;
	HorizontalAlignment alignment = HORIZONTAL_ALIGNMENT_LEFT;
	String el_char = U"…";
	TextServer::OverrunBehavior overrun_behavior = TextServer::OVERRUN_TRIM_ELLIPSIS;

	Vector<float> tab_stops;

protected:
#ifndef DISABLE_DEPRECATED
	void _draw_bind_compat_104872(
		RID p_canvas, const Vector2& p_pos, const Color& p_color = Color(1, 1, 1)) const;
	void _draw_outline_bind_compat_104872(RID p_canvas, const Vector2& p_pos,
		int p_outline_size = 1, const Color& p_color = Color(1, 1, 1)) const;
	static void _bind_compatibility_methods();
#endif

	void _shape() const;

public:
	RID get_rid() const;

	void clear();
	Ref<TextLine> duplicate() const;

	void set_direction(TextServer::Direction p_direction);
	TextServer::Direction get_direction() const;
	TextServer::Direction get_inferred_direction() const;

	void set_orientation(TextServer::Orientation p_orientation);
	TextServer::Orientation get_orientation() const;

	void set_preserve_invalid(bool p_enabled);
	bool get_preserve_invalid() const;

	void set_preserve_control(bool p_enabled);
	bool get_preserve_control() const;

	void set_horizontal_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_horizontal_alignment() const;

	void tab_align(const Vector<float>& p_tab_stops);

	void set_flags(uint32_t p_flags);
	uint32_t get_flags() const;

	void set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior);
	TextServer::OverrunBehavior get_text_overrun_behavior() const;

	void set_ellipsis_char(const String& p_char);
	String get_ellipsis_char() const;

	void set_width(float p_width);
	float get_width() const;

	Size2 get_size() const;

	float get_line_ascent() const;
	float get_line_descent() const;
	float get_line_width() const;
	float get_line_underline_position() const;
	float get_line_underline_thickness() const;

	void draw(RID p_canvas, const Vector2& p_pos, const Color& p_color = Color(1, 1, 1),
		float p_oversampling = 0.0) const;
	void draw_outline(RID p_canvas, const Vector2& p_pos, int p_outline_size = 1,
		const Color& p_color = Color(1, 1, 1), float p_oversampling = 0.0) const;

	int hit_test(float p_coords) const;

	TextLine(const String& p_text, const Ref<Font>& p_font, int p_font_size,
		const String& p_language = "",
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL);
	TextLine();
	~TextLine();
};


/*************************************************************************/

class TextParagraph
{
	VOLTAIRE_REFCOUNT_BODY(TextParagraph)
	_THREAD_SAFE_CLASS_

private:
	mutable RID dropcap_rid;
	mutable int dropcap_lines = 0;
	Rect2 dropcap_margins;

	RID rid;
	mutable LocalVector<RID> lines_rid;

	mutable bool lines_dirty = true;

	float line_spacing = 0.0;
	float width = -1.0;
	int max_lines_visible = -1;

	uint32_t brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND;
	uint32_t jst_flags = TextServer::JUSTIFICATION_WORD_BOUND | TextServer::JUSTIFICATION_KASHIDA |
						 TextServer::JUSTIFICATION_SKIP_LAST_LINE |
						 TextServer::JUSTIFICATION_DO_NOT_SKIP_SINGLE_LINE;
	String el_char = U"…";
	TextServer::OverrunBehavior overrun_behavior = TextServer::OVERRUN_NO_TRIMMING;

	HorizontalAlignment alignment = HORIZONTAL_ALIGNMENT_LEFT;

	Vector<float> tab_stops;

protected:
#ifndef DISABLE_DEPRECATED
	void _draw_bind_compat_104872(RID p_canvas, const Vector2& p_pos,
		const Color& p_color = Color(1, 1, 1), const Color& p_dc_color = Color(1, 1, 1)) const;
	void _draw_outline_bind_compat_104872(RID p_canvas, const Vector2& p_pos,
		int p_outline_size = 1, const Color& p_color = Color(1, 1, 1),
		const Color& p_dc_color = Color(1, 1, 1)) const;
	void _draw_line_bind_compat_104872(RID p_canvas, const Vector2& p_pos, int p_line,
		const Color& p_color = Color(1, 1, 1)) const;
	void _draw_line_outline_bind_compat_104872(RID p_canvas, const Vector2& p_pos, int p_line,
		int p_outline_size = 1, const Color& p_color = Color(1, 1, 1)) const;
	void _draw_dropcap_bind_compat_104872(
		RID p_canvas, const Vector2& p_pos, const Color& p_color = Color(1, 1, 1)) const;
	void _draw_dropcap_outline_bind_compat_104872(RID p_canvas, const Vector2& p_pos,
		int p_outline_size = 1, const Color& p_color = Color(1, 1, 1)) const;

	static void _bind_compatibility_methods();
#endif

	void _shape_lines() const;

public:
	RID get_rid() const;
	RID get_line_rid(int p_line) const;
	RID get_dropcap_rid() const;

	void clear();

	Ref<TextParagraph> duplicate() const;

	void set_direction(TextServer::Direction p_direction);
	TextServer::Direction get_direction() const;
	TextServer::Direction get_inferred_direction() const;

	void set_orientation(TextServer::Orientation p_orientation);
	TextServer::Orientation get_orientation() const;

	void set_preserve_invalid(bool p_enabled);
	bool get_preserve_invalid() const;

	void set_preserve_control(bool p_enabled);
	bool get_preserve_control() const;

	void set_custom_punctuation(const String& p_punct);
	String get_custom_punctuation() const;

	bool set_dropcap(const String& p_text, const Ref<Font>& p_font, int p_font_size,
		const Rect2& p_dropcap_margins = Rect2(), const String& p_language = "");
	void clear_dropcap();

	void set_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_alignment() const;

	void tab_align(const Vector<float>& p_tab_stops);

	void set_justification_flags(uint32_t p_flags);
	uint32_t get_justification_flags() const;

	void set_break_flags(uint32_t p_flags);
	uint32_t get_break_flags() const;

	void set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior);
	TextServer::OverrunBehavior get_text_overrun_behavior() const;

	void set_ellipsis_char(const String& p_char);
	String get_ellipsis_char() const;

	void set_width(float p_width);
	float get_width() const;

	void set_max_lines_visible(int p_lines);
	int get_max_lines_visible() const;

	void set_line_spacing(float p_spacing);
	float get_line_spacing() const;

	Size2 get_non_wrapped_size() const;

	Size2 get_size() const;

	Vector2i get_range() const;

	int get_line_count() const;

	Size2 get_line_size(int p_line) const;
	float get_line_ascent(int p_line) const;
	float get_line_descent(int p_line) const;
	float get_line_width(int p_line) const;
	Vector2i get_line_range(int p_line) const;
	float get_line_underline_position(int p_line) const;
	float get_line_underline_thickness(int p_line) const;

	Size2 get_dropcap_size() const;
	int get_dropcap_lines() const;

	void draw(RID p_canvas, const Vector2& p_pos, const Color& p_color = Color(1, 1, 1),
		const Color& p_dc_color = Color(1, 1, 1), float p_oversampling = 0.0) const;
	void draw_outline(RID p_canvas, const Vector2& p_pos, int p_outline_size = 1,
		const Color& p_color = Color(1, 1, 1), const Color& p_dc_color = Color(1, 1, 1),
		float p_oversampling = 0.0) const;

	void draw_line(RID p_canvas, const Vector2& p_pos, int p_line,
		const Color& p_color = Color(1, 1, 1), float p_oversampling = 0.0) const;
	void draw_line_outline(RID p_canvas, const Vector2& p_pos, int p_line, int p_outline_size = 1,
		const Color& p_color = Color(1, 1, 1), float p_oversampling = 0.0) const;

	void draw_dropcap(RID p_canvas, const Vector2& p_pos, const Color& p_color = Color(1, 1, 1),
		float p_oversampling = 0.0) const;
	void draw_dropcap_outline(RID p_canvas, const Vector2& p_pos, int p_outline_size = 1,
		const Color& p_color = Color(1, 1, 1), float p_oversampling = 0.0) const;

	int hit_test(const Point2& p_coords) const;

	bool is_dirty();

	Mutex& get_mutex() const { return _thread_safe_; }

	TextParagraph(const String& p_text, const Ref<Font>& p_font, int p_font_size,
		const String& p_language = "", float p_width = -1.f,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL);
	TextParagraph();
	~TextParagraph();
};

class Node;
using CanvasItem = Node;

class StyleBox : public Resource
{
public:
	enum StyleType
	{
		STYLE_EMPTY,
		STYLE_FLAT,
		STYLE_TEXTURE,
		STYLE_LINE,
	};

	enum AxisStretchMode
	{
		AXIS_STRETCH_MODE_STRETCH,
		AXIS_STRETCH_MODE_TILE,
		AXIS_STRETCH_MODE_TILE_FIT,
	};

private:
	StyleType style_type = STYLE_EMPTY;
	float content_margin[4];

	// Shared by STYLE_FLAT and STYLE_TEXTURE.
	real_t expand_margin[4] = {};
	bool draw_center = true;

	// STYLE_FLAT fields.
	Color bg_color = Color(0.6, 0.6, 0.6);
	Color shadow_color = Color(0, 0, 0, 0.6);
	Color border_color = Color(0.8, 0.8, 0.8);
	real_t border_width[4] = {};
	real_t corner_radius[4] = {};
	bool blend_border = false;
	Vector2 skew;
	bool anti_aliased = true;
	int corner_detail = 8;
	int shadow_size = 0;
	Point2 shadow_offset;
	real_t aa_size = 1;

	// STYLE_TEXTURE fields.
	float texture_margin[4] = {};
	Rect2 region_rect;
	Ref<Texture2D> texture;
	Color modulate = Color(1, 1, 1, 1);
	AxisStretchMode axis_h = AXIS_STRETCH_MODE_STRETCH;
	AxisStretchMode axis_v = AXIS_STRETCH_MODE_STRETCH;

	// STYLE_LINE fields.
	Color color;
	int thickness = 1;
	bool vertical = false;
	float grow_begin = 1.0;
	float grow_end = 1.0;

	void _draw_flat(RID p_canvas_item, const Rect2& p_rect) const;
	void _draw_texture(RID p_canvas_item, const Rect2& p_rect) const;
	void _draw_line(RID p_canvas_item, const Rect2& p_rect) const;

protected:
	float get_style_margin(Side p_side) const;

public:
	void set_style_type(StyleType p_type);
	StyleType get_style_type() const { return style_type; }

	Size2 get_minimum_size() const;

	void set_content_margin(Side p_side, float p_value);
	void set_content_margin_all(float p_value);
	void set_content_margin_individual(float p_left, float p_top, float p_right, float p_bottom);
	float get_content_margin(Side p_side) const;

	float get_margin(Side p_side) const;
	Point2 get_offset() const;

	void draw(RID p_canvas_item, const Rect2& p_rect) const;
	Rect2 get_draw_rect(const Rect2& p_rect) const;

	CanvasItem* get_current_item_drawn() const;

	bool test_mask(const Point2& p_point, const Rect2& p_rect) const;

	// Shared STYLE_FLAT / STYLE_TEXTURE properties.
	void set_expand_margin(Side p_expand_side, float p_size);
	void set_expand_margin_all(float p_expand_margin_size);
	void set_expand_margin_individual(float p_left, float p_top, float p_right, float p_bottom);
	float get_expand_margin(Side p_expand_side) const;

	void set_draw_center(bool p_enabled);
	bool is_draw_center_enabled() const;

	// STYLE_FLAT properties.
	void set_bg_color(const Color& p_color);
	Color get_bg_color() const;

	void set_border_color(const Color& p_color);
	Color get_border_color() const;

	void set_border_width_all(int p_size);
	int get_border_width_min() const;

	void set_border_width(Side p_side, int p_width);
	int get_border_width(Side p_side) const;

	void set_border_blend(bool p_blend);
	bool get_border_blend() const;

	void set_corner_radius_all(int radius);
	void set_corner_radius_individual(const int radius_top_left, const int radius_top_right,
		const int radius_bottom_right, const int radius_bottom_left);
	void set_corner_radius(Corner p_corner, const int radius);
	int get_corner_radius(Corner p_corner) const;

	void set_corner_detail(const int& p_corner_detail);
	int get_corner_detail() const;

	void set_skew(Vector2 p_skew);
	Vector2 get_skew() const;

	void set_shadow_color(const Color& p_color);
	Color get_shadow_color() const;

	void set_shadow_size(const int& p_size);
	int get_shadow_size() const;

	void set_shadow_offset(const Point2& p_offset);
	Point2 get_shadow_offset() const;

	void set_anti_aliased(const bool& p_anti_aliased);
	bool is_anti_aliased() const;
	void set_aa_size(const real_t p_aa_size);
	real_t get_aa_size() const;

	// STYLE_TEXTURE properties.
	void set_texture(Ref<Texture2D> p_texture);
	Ref<Texture2D> get_texture() const;

	void set_texture_margin(Side p_side, float p_size);
	void set_texture_margin_all(float p_size);
	void set_texture_margin_individual(float p_left, float p_top, float p_right, float p_bottom);
	float get_texture_margin(Side p_side) const;

	void set_region_rect(const Rect2& p_region_rect);
	Rect2 get_region_rect() const;

	void set_h_axis_stretch_mode(AxisStretchMode p_mode);
	AxisStretchMode get_h_axis_stretch_mode() const;

	void set_v_axis_stretch_mode(AxisStretchMode p_mode);
	AxisStretchMode get_v_axis_stretch_mode() const;

	void set_modulate(const Color& p_modulate);
	Color get_modulate() const;

	// STYLE_LINE properties.
	void set_color(const Color& p_color);
	Color get_color() const;

	void set_thickness(int p_thickness);
	int get_thickness() const;

	void set_vertical(bool p_vertical);
	bool is_vertical() const;

	void set_grow_begin(float p_grow);
	float get_grow_begin() const;

	void set_grow_end(float p_grow);
	float get_grow_end() const;

	StyleBox(StyleType p_type = STYLE_EMPTY);
};

class Theme : public Resource
{
#ifdef TOOLS_ENABLED
	friend class ThemeItemImportTree;
	friend class ThemeItemEditorDialog;
	friend class ThemeTypeEditor;
#endif

public:
	using ThemeIconMap = HashMap<String, Ref<Texture2D>>;
	using ThemeStyleMap = HashMap<String, Ref<StyleBox>>;
	using ThemeFontMap = HashMap<String, Ref<Font>>;
	using ThemeFontSizeMap = HashMap<String, int>;
	using ThemeColorMap = HashMap<String, Color>;
	using ThemeConstantMap = HashMap<String, int>;

	enum DataType
	{
		DATA_TYPE_COLOR,
		DATA_TYPE_CONSTANT,
		DATA_TYPE_FONT,
		DATA_TYPE_FONT_SIZE,
		DATA_TYPE_ICON,
		DATA_TYPE_STYLEBOX,
		DATA_TYPE_MAX
	};

private:
	bool no_change_propagation = false;

	void _emit_theme_changed(bool p_notify_list_changed = false);

	Vector<String> _get_icon_list(const String& p_theme_type) const;
	Vector<String> _get_icon_type_list() const;
	Vector<String> _get_stylebox_list(const String& p_theme_type) const;
	Vector<String> _get_stylebox_type_list() const;
	Vector<String> _get_font_list(const String& p_theme_type) const;
	Vector<String> _get_font_type_list() const;
	Vector<String> _get_font_size_list(const String& p_theme_type) const;
	Vector<String> _get_font_size_type_list() const;
	Vector<String> _get_color_list(const String& p_theme_type) const;
	Vector<String> _get_color_type_list() const;
	Vector<String> _get_constant_list(const String& p_theme_type) const;
	Vector<String> _get_constant_type_list() const;

	Vector<String> _get_theme_item_list(DataType p_data_type, const String& p_theme_type) const;
	Vector<String> _get_theme_item_type_list(DataType p_data_type) const;

	Vector<String> _get_type_variation_list(const String& p_theme_type) const;
	Vector<String> _get_type_list() const;

protected:
	// Default values configurable for each individual theme.
	float default_base_scale = 0.0;
	Ref<Font> default_font;
	int default_font_size = -1;

	HashMap<String, ThemeIconMap> icon_map;
	HashMap<String, ThemeStyleMap> style_map;
	HashMap<String, ThemeFontMap> font_map;
	HashMap<String, ThemeFontSizeMap> font_size_map;
	HashMap<String, ThemeColorMap> color_map;
	HashMap<String, ThemeConstantMap> constant_map;
	HashMap<String, String> variation_map;
	HashMap<String, List<String>> variation_base_map;

	void _freeze_change_propagation();
	void _unfreeze_and_propagate_changes();

	virtual void reset_state() override;

public:
	static bool is_valid_type_name(const String& p_name);
	static bool is_valid_item_name(const String& p_name);
	static String validate_type_name(const String& p_name);

	void set_default_base_scale(float p_base_scale);
	float get_default_base_scale() const;
	bool has_default_base_scale() const;

	void set_default_font(const Ref<Font>& p_default_font);
	Ref<Font> get_default_font() const;
	bool has_default_font() const;

	void set_default_font_size(int p_font_size);
	int get_default_font_size() const;
	bool has_default_font_size() const;

	void set_icon(
		const String& p_name, const String& p_theme_type, const Ref<Texture2D>& p_icon);
	virtual Ref<Texture2D> get_icon(const String& p_name, const String& p_theme_type) const;
	bool has_icon(const String& p_name, const String& p_theme_type) const;
	bool has_icon_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_icon(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_icon(const String& p_name, const String& p_theme_type);
	void get_icon_list(const String& p_theme_type, List<String>* p_list) const;
	void add_icon_type(const String& p_theme_type);
	void remove_icon_type(const String& p_theme_type);
	void rename_icon_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_icon_type_list(List<String>* p_list) const;

	virtual Ref<StyleBox> get_stylebox(
		const String& p_name, const String& p_theme_type) const;
	bool has_stylebox(const String& p_name, const String& p_theme_type) const;
	bool has_stylebox_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_stylebox(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_stylebox(const String& p_name, const String& p_theme_type);
	void get_stylebox_list(const String& p_theme_type, List<String>* p_list) const;
	void add_stylebox_type(const String& p_theme_type);
	void remove_stylebox_type(const String& p_theme_type);
	void rename_stylebox_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_stylebox_type_list(List<String>* p_list) const;

	void set_font(
		const String& p_name, const String& p_theme_type, const Ref<Font>& p_font);
	virtual Ref<Font> get_font(const String& p_name, const String& p_theme_type) const;
	bool has_font(const String& p_name, const String& p_theme_type) const;
	bool has_font_no_default(const String& p_name, const String& p_theme_type) const;
	bool has_font_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_font(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_font(const String& p_name, const String& p_theme_type);
	void get_font_list(const String& p_theme_type, List<String>* p_list) const;
	void add_font_type(const String& p_theme_type);
	void remove_font_type(const String& p_theme_type);
	void rename_font_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_font_type_list(List<String>* p_list) const;

	void set_font_size(const String& p_name, const String& p_theme_type, int p_font_size);
	virtual int get_font_size(const String& p_name, const String& p_theme_type) const;
	bool has_font_size(const String& p_name, const String& p_theme_type) const;
	bool has_font_size_no_default(const String& p_name, const String& p_theme_type) const;
	bool has_font_size_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_font_size(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_font_size(const String& p_name, const String& p_theme_type);
	void get_font_size_list(const String& p_theme_type, List<String>* p_list) const;
	void add_font_size_type(const String& p_theme_type);
	void remove_font_size_type(const String& p_theme_type);
	void rename_font_size_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_font_size_type_list(List<String>* p_list) const;

	void set_color(const String& p_name, const String& p_theme_type, const Color& p_color);
	virtual Color get_color(const String& p_name, const String& p_theme_type) const;
	bool has_color(const String& p_name, const String& p_theme_type) const;
	bool has_color_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_color(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_color(const String& p_name, const String& p_theme_type);
	void get_color_list(const String& p_theme_type, List<String>* p_list) const;
	void add_color_type(const String& p_theme_type);
	void remove_color_type(const String& p_theme_type);
	void rename_color_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_color_type_list(List<String>* p_list) const;

	void set_constant(const String& p_name, const String& p_theme_type, int p_constant);
	virtual int get_constant(const String& p_name, const String& p_theme_type) const;
	bool has_constant(const String& p_name, const String& p_theme_type) const;
	bool has_constant_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_constant(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_constant(const String& p_name, const String& p_theme_type);
	void get_constant_list(const String& p_theme_type, List<String>* p_list) const;
	void add_constant_type(const String& p_theme_type);
	void remove_constant_type(const String& p_theme_type);
	void rename_constant_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_constant_type_list(List<String>* p_list) const;

	bool has_theme_item(
		DataType p_data_type, const String& p_name, const String& p_theme_type) const;
	bool has_theme_item_nocheck(
		DataType p_data_type, const String& p_name, const String& p_theme_type) const;
	void rename_theme_item(DataType p_data_type, const String& p_old_name,
		const String& p_name, const String& p_theme_type);
	void clear_theme_item(
		DataType p_data_type, const String& p_name, const String& p_theme_type);
	void get_theme_item_list(
		DataType p_data_type, const String& p_theme_type, List<String>* p_list) const;
	void add_theme_item_type(DataType p_data_type, const String& p_theme_type);
	void remove_theme_item_type(DataType p_data_type,
const String& p_theme_type);
	void rename_theme_item_type(
		DataType p_data_type, const String& p_old_theme_type, const String& p_theme_type);
	void get_theme_item_type_list(DataType p_data_type, List<String>* p_list) const;

	void set_type_variation(const String& p_theme_type, const String& p_base_type);
	bool is_type_variation(const String& p_theme_type, const String& p_base_type) const;
	void clear_type_variation(const String& p_theme_type);
	String get_type_variation_base(const String& p_theme_type) const;
	void get_type_variation_list(const String& p_base_type, List<String>* p_list) const;

	void add_type(const String& p_theme_type);
	void remove_type(const String& p_theme_type);
	void rename_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_type_list(List<String>* p_list) const;
	void get_type_dependencies(const String& p_base_type, const String& p_type_variant,
		Vector<String>& r_result);

	void merge_with(const Ref<Theme>& p_other);
	void clear();

	Theme();
	~Theme();
};



class ShaderInclude : public Resource
{
private:
	String code;
	String include_path;
	HashSet<Ref<ShaderInclude>> dependencies;
	void _dependency_changed();

protected:

public:
	void set_code(const String& p_text);
	String get_code() const;

	void set_include_path(const String& p_path);
};

using Texture = Resource;
class Texture2D;
class Texture3D;

class Shader : public Resource
{
public:
	// Must be kept in sync with the List<String> of shader types in ShaderTypes.
	enum Mode
	{
		MODE_SPATIAL,
		MODE_CANVAS_ITEM,
		MODE_PARTICLES,
		MODE_SKY,
		MODE_FOG,
		MODE_TEXTURE_BLIT,
		MODE_MAX
	};

private:
	mutable RID shader_rid;
	mutable String preprocessed_code;
	mutable Mutex shader_rid_mutex;

	Mode mode = MODE_SPATIAL;
	HashSet<Ref<ShaderInclude>> include_dependencies;
	String code;
	String include_path;

	HashMap<String, HashMap<int, Ref<Texture>>> default_textures;

	void _check_shader_rid() const;
	void _dependency_changed();
	void _recompile();
	virtual void _update_shader() const; // used for visual shader

protected:
#ifndef DISABLE_DEPRECATED
	void _set_default_texture_parameter_bind_compat_95126(
		const String& p_name, const Ref<Texture2D>& p_texture, int p_index = 0);
	Ref<Texture2D> _get_default_texture_parameter_bind_compat_95126(
		const String& p_name, int p_index = 0) const;
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	virtual Mode get_mode() const;

	virtual void set_path(const String& p_path, bool p_take_over = false) override;
	void set_include_path(const String& p_path);

	void set_code(const String& p_code);
	String get_code() const;

	void inspect_native_shader_code();

	void set_default_texture_parameter(
		const String& p_name, const Ref<Texture>& p_texture, int p_index = 0);
	Ref<Texture> get_default_texture_parameter(const String& p_name, int p_index = 0) const;
	void get_default_texture_parameter_list(List<String>* r_textures) const;

	virtual bool is_text_shader() const;

	virtual RID get_rid() const override;

	Shader();
	~Shader();
};


/**
 * Tagged material resource supporting spatial 3D, custom shader, 2D canvas item, GPU particle
 * process, and sky/fog materials.
 */
class Material final : public Resource
{
public:
	enum Kind
	{
		KIND_STANDARD_3D = 0,
		KIND_SHADER,
		KIND_CANVAS_ITEM,
		KIND_PARTICLE_PROCESS,
		KIND_SKY,
	};

	enum
	{
		RENDER_PRIORITY_MAX = RSE::MATERIAL_RENDER_PRIORITY_MAX,
		RENDER_PRIORITY_MIN = RSE::MATERIAL_RENDER_PRIORITY_MIN,
	};

	// --- KIND_STANDARD_3D (& shared spatial/canvas) enums ---

	enum TextureParam
	{
		TEXTURE_ALBEDO,
		TEXTURE_METALLIC,
		TEXTURE_ROUGHNESS,
		TEXTURE_EMISSION,
		TEXTURE_NORMAL,
		TEXTURE_RIM,
		TEXTURE_CLEARCOAT,
		TEXTURE_FLOWMAP,
		TEXTURE_AMBIENT_OCCLUSION,
		TEXTURE_HEIGHTMAP,
		TEXTURE_SUBSURFACE_SCATTERING,
		TEXTURE_SUBSURFACE_TRANSMITTANCE,
		TEXTURE_BACKLIGHT,
		TEXTURE_REFRACTION,
		TEXTURE_DETAIL_MASK,
		TEXTURE_DETAIL_ALBEDO,
		TEXTURE_DETAIL_NORMAL,
		TEXTURE_ORM,
		TEXTURE_BENT_NORMAL,
		TEXTURE_MAX
	};

	enum TextureFilter
	{
		TEXTURE_FILTER_NEAREST,
		TEXTURE_FILTER_LINEAR,
		TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
		TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
		TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
		TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
		TEXTURE_FILTER_MAX
	};

	enum DetailUV
	{
		DETAIL_UV_1,
		DETAIL_UV_2,
		DETAIL_UV_MAX
	};

	enum Transparency
	{
		TRANSPARENCY_DISABLED,
		TRANSPARENCY_ALPHA,
		TRANSPARENCY_ALPHA_SCISSOR,
		TRANSPARENCY_ALPHA_HASH,
		TRANSPARENCY_ALPHA_DEPTH_PRE_PASS,
		TRANSPARENCY_MAX,
	};

	enum AlphaAntiAliasing
	{
		ALPHA_ANTIALIASING_OFF,
		ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE,
		ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE,
		ALPHA_ANTIALIASING_MAX
	};

	enum ShadingMode
	{
		SHADING_MODE_UNSHADED,
		SHADING_MODE_PER_PIXEL,
		SHADING_MODE_PER_VERTEX,
		SHADING_MODE_MAX
	};

	enum Feature
	{
		FEATURE_EMISSION,
		FEATURE_NORMAL_MAPPING,
		FEATURE_RIM,
		FEATURE_CLEARCOAT,
		FEATURE_ANISOTROPY,
		FEATURE_AMBIENT_OCCLUSION,
		FEATURE_HEIGHT_MAPPING,
		FEATURE_SUBSURFACE_SCATTERING,
		FEATURE_SUBSURFACE_TRANSMITTANCE,
		FEATURE_BACKLIGHT,
		FEATURE_REFRACTION,
		FEATURE_DETAIL,
		FEATURE_BENT_NORMAL_MAPPING,
		FEATURE_MAX
	};

	enum BlendMode
	{
		BLEND_MODE_MIX = 0,
		BLEND_MODE_ADD = 1,
		BLEND_MODE_SUB = 2,
		BLEND_MODE_MUL = 3,
		BLEND_MODE_PREMULT_ALPHA = 4,
		BLEND_MODE_DISABLED = 5,
		BLEND_MODE_MAX = 5
	};

	enum DepthDrawMode
	{
		DEPTH_DRAW_OPAQUE_ONLY,
		DEPTH_DRAW_ALWAYS,
		DEPTH_DRAW_DISABLED,
		DEPTH_DRAW_MAX
	};

	enum DepthTest
	{
		DEPTH_TEST_DEFAULT,
		DEPTH_TEST_INVERTED,
		DEPTH_TEST_MAX
	};

	enum CullMode
	{
		CULL_BACK,
		CULL_FRONT,
		CULL_DISABLED,
		CULL_MAX
	};

	enum Flags
	{
		FLAG_DISABLE_DEPTH_TEST,
		FLAG_ALBEDO_FROM_VERTEX_COLOR,
		FLAG_SRGB_VERTEX_COLOR,
		FLAG_USE_POINT_SIZE,
		FLAG_FIXED_SIZE,
		FLAG_BILLBOARD_KEEP_SCALE,
		FLAG_UV1_USE_TRIPLANAR,
		FLAG_UV2_USE_TRIPLANAR,
		FLAG_UV1_USE_WORLD_TRIPLANAR,
		FLAG_UV2_USE_WORLD_TRIPLANAR,
		FLAG_AO_ON_UV2,
		FLAG_EMISSION_ON_UV2,
		FLAG_ALBEDO_TEXTURE_FORCE_SRGB,
		FLAG_DONT_RECEIVE_SHADOWS,
		FLAG_DISABLE_AMBIENT_LIGHT,
		FLAG_USE_SHADOW_TO_OPACITY,
		FLAG_USE_TEXTURE_REPEAT,
		FLAG_INVERT_HEIGHTMAP,
		FLAG_SUBSURFACE_MODE_SKIN,
		FLAG_PARTICLE_TRAILS_MODE,
		FLAG_ALBEDO_TEXTURE_MSDF,
		FLAG_DISABLE_FOG,
		FLAG_DISABLE_SPECULAR_OCCLUSION,
		FLAG_USE_Z_CLIP_SCALE,
		FLAG_USE_FOV_OVERRIDE,
		FLAG_MAX
	};

	enum DiffuseMode
	{
		DIFFUSE_BURLEY,
		DIFFUSE_LAMBERT,
		DIFFUSE_LAMBERT_WRAP,
		DIFFUSE_TOON,
		DIFFUSE_MAX
	};

	enum SpecularMode
	{
		SPECULAR_SCHLICK_GGX,
		SPECULAR_TOON,
		SPECULAR_DISABLED,
		SPECULAR_MAX
	};

	enum BillboardMode
	{
		BILLBOARD_DISABLED,
		BILLBOARD_ENABLED,
		BILLBOARD_FIXED_Y,
		BILLBOARD_PARTICLES,
		BILLBOARD_MAX
	};

	enum TextureChannel
	{
		TEXTURE_CHANNEL_RED,
		TEXTURE_CHANNEL_GREEN,
		TEXTURE_CHANNEL_BLUE,
		TEXTURE_CHANNEL_ALPHA,
		TEXTURE_CHANNEL_GRAYSCALE,
		TEXTURE_CHANNEL_MAX
	};

	enum EmissionOperator
	{
		EMISSION_OP_ADD,
		EMISSION_OP_MULTIPLY,
		EMISSION_OP_MAX
	};

	enum DistanceFadeMode
	{
		DISTANCE_FADE_DISABLED,
		DISTANCE_FADE_PIXEL_ALPHA,
		DISTANCE_FADE_PIXEL_DITHER,
		DISTANCE_FADE_OBJECT_DITHER,
		DISTANCE_FADE_MAX
	};

	enum StencilMode
	{
		STENCIL_MODE_DISABLED,
		STENCIL_MODE_OUTLINE,
		STENCIL_MODE_XRAY,
		STENCIL_MODE_CUSTOM,
		STENCIL_MODE_MAX
	};

	enum StencilFlags
	{
		STENCIL_FLAG_READ = 1,
		STENCIL_FLAG_WRITE = 2,
		STENCIL_FLAG_WRITE_DEPTH_FAIL = 4,

		STENCIL_FLAG_NUM_BITS = 3
	};

	enum StencilCompare
	{
		STENCIL_COMPARE_ALWAYS,
		STENCIL_COMPARE_LESS,
		STENCIL_COMPARE_EQUAL,
		STENCIL_COMPARE_LESS_OR_EQUAL,
		STENCIL_COMPARE_GREATER,
		STENCIL_COMPARE_NOT_EQUAL,
		STENCIL_COMPARE_GREATER_OR_EQUAL,
		STENCIL_COMPARE_MAX
	};

	// --- KIND_CANVAS_ITEM enums ---

	enum LightMode
	{
		LIGHT_MODE_NORMAL,
		LIGHT_MODE_UNSHADED,
		LIGHT_MODE_LIGHT_ONLY
	};

	// --- KIND_PARTICLE_PROCESS enums ---

	enum Parameter
	{
		PARAM_INITIAL_LINEAR_VELOCITY,
		PARAM_ANGULAR_VELOCITY,
		PARAM_ORBIT_VELOCITY,
		PARAM_LINEAR_ACCEL,
		PARAM_RADIAL_ACCEL,
		PARAM_TANGENTIAL_ACCEL,
		PARAM_DAMPING,
		PARAM_ANGLE,
		PARAM_SCALE,
		PARAM_HUE_VARIATION,
		PARAM_ANIM_SPEED,
		PARAM_ANIM_OFFSET,
		PARAM_TURB_INFLUENCE_OVER_LIFE,
		PARAM_TURB_VEL_INFLUENCE,
		PARAM_TURB_INIT_DISPLACEMENT,
		PARAM_RADIAL_VELOCITY,
		PARAM_DIRECTIONAL_VELOCITY,
		PARAM_SCALE_OVER_VELOCITY,
		PARAM_MAX
	};

	enum ParticleFlags
	{
		PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY,
		PARTICLE_FLAG_ROTATE_Y,
		PARTICLE_FLAG_DISABLE_Z,
		PARTICLE_FLAG_DAMPING_AS_FRICTION,
		PARTICLE_FLAG_INHERIT_EMITTER_SCALE,
		PARTICLE_FLAG_MAX
	};

	enum EmissionShape
	{
		EMISSION_SHAPE_POINT,
		EMISSION_SHAPE_SPHERE,
		EMISSION_SHAPE_SPHERE_SURFACE,
		EMISSION_SHAPE_BOX,
		EMISSION_SHAPE_POINTS,
		EMISSION_SHAPE_DIRECTED_POINTS,
		EMISSION_SHAPE_RING,
		EMISSION_SHAPE_MAX
	};

	enum SubEmitterMode
	{
		SUB_EMITTER_DISABLED,
		SUB_EMITTER_CONSTANT,
		SUB_EMITTER_AT_END,
		SUB_EMITTER_AT_COLLISION,
		SUB_EMITTER_AT_START,
		SUB_EMITTER_MAX
	};

	enum CollisionMode
	{
		COLLISION_DISABLED,
		COLLISION_RIGID,
		COLLISION_HIDE_ON_CONTACT,
		COLLISION_MAX
	};

	// --- KIND_SKY enums ---

	enum Mode
	{
		MODE_PROCEDURAL,
		MODE_PANORAMA,
		MODE_PHYSICAL,
		MODE_FOG,
	};
	using SkyMode = Mode;

	// Reference-counted generated shader cache entry.
	struct CachedShaderEntry
	{
		RID shader;
		int users = 0;
	};
	using ShaderData = CachedShaderEntry;

	// Bitfield key for generated StandardMaterial3D spatial shaders.
	struct Standard3DMaterialKey
	{
		uint64_t texture_filter : Math::get_num_bits(TEXTURE_FILTER_MAX - 1);
		uint64_t detail_uv : Math::get_num_bits(DETAIL_UV_MAX - 1);
		uint64_t transparency : Math::get_num_bits(TRANSPARENCY_MAX - 1);
		uint64_t alpha_antialiasing_mode : Math::get_num_bits(ALPHA_ANTIALIASING_MAX - 1);
		uint64_t shading_mode : Math::get_num_bits(SHADING_MODE_MAX - 1);
		uint64_t blend_mode : Math::get_num_bits(BLEND_MODE_MAX - 1);
		uint64_t depth_draw_mode : Math::get_num_bits(DEPTH_DRAW_MAX - 1);
		uint64_t depth_test : Math::get_num_bits(DEPTH_TEST_MAX - 1);
		uint64_t cull_mode : Math::get_num_bits(CULL_MAX - 1);
		uint64_t diffuse_mode : Math::get_num_bits(DIFFUSE_MAX - 1);
		uint64_t specular_mode : Math::get_num_bits(SPECULAR_MAX - 1);
		uint64_t billboard_mode : Math::get_num_bits(BILLBOARD_MAX - 1);
		uint64_t detail_blend_mode : Math::get_num_bits(BLEND_MODE_MAX - 1);
		uint64_t roughness_channel : Math::get_num_bits(TEXTURE_CHANNEL_MAX - 1);
		uint64_t emission_op : Math::get_num_bits(EMISSION_OP_MAX - 1);
		uint64_t distance_fade : Math::get_num_bits(DISTANCE_FADE_MAX - 1);

		uint64_t stencil_mode : Math::get_num_bits(STENCIL_MODE_MAX - 1);
		uint64_t stencil_flags : STENCIL_FLAG_NUM_BITS;
		uint64_t stencil_compare : Math::get_num_bits(STENCIL_COMPARE_MAX - 1);
		uint64_t stencil_reference : 8;

		uint64_t invalid_key : 1;
		uint64_t deep_parallax : 1;
		uint64_t grow : 1;
		uint64_t proximity_fade : 1;
		uint64_t orm : 1;

		uint32_t feature_mask;
		uint32_t flags;

		Standard3DMaterialKey() { memset(this, 0, sizeof(Standard3DMaterialKey)); }

		static uint32_t hash(const Standard3DMaterialKey& p_key)
		{
			return hash_djb2_buffer((const uint8_t*)&p_key, sizeof(Standard3DMaterialKey));
		}

		bool operator==(const Standard3DMaterialKey& p_key) const
		{
			return memcmp(this, &p_key, sizeof(Standard3DMaterialKey)) == 0;
		}

		bool operator<(const Standard3DMaterialKey& p_key) const
		{
			return memcmp(this, &p_key, sizeof(Standard3DMaterialKey)) < 0;
		}
	};

	using CanvasItemMaterialKey = uint32_t;
	static constexpr CanvasItemMaterialKey INVALID_CANVAS_MATERIAL_KEY = 1u << 9;

	// Bitfield key for generated ParticleProcessMaterial compute shaders.
	struct ParticleProcessMaterialKey
	{
		uint64_t texture_mask : PARAM_MAX;
		uint64_t texture_color : 1;
		uint64_t particle_flags : PARTICLE_FLAG_MAX;
		uint64_t emission_shape : 3;
		uint64_t invalid_key : 1;
		uint64_t has_emission_color : 1;
		uint64_t sub_emitter : 3;
		uint64_t attractor_enabled : 1;
		uint64_t collision_mode : 2;
		uint64_t collision_scale : 1;
		uint64_t turbulence_enabled : 1;
		uint64_t limiter_curve : 1;
		uint64_t alpha_curve : 1;
		uint64_t emission_curve : 1;
		uint64_t has_initial_ramp : 1;
		uint64_t orbit_uses_curve_xyz : 1;
		uint64_t use_scale_3d : 1;
		uint64_t use_rotation_3d : 1;
		uint64_t use_rotation_velocity_3d : 1;
		uint64_t use_rotation_velocity_3d_curve : 1;

		ParticleProcessMaterialKey() { memset(this, 0, sizeof(ParticleProcessMaterialKey)); }

		static uint32_t hash(const ParticleProcessMaterialKey& p_key)
		{
			return hash_djb2_buffer((const uint8_t*)&p_key, sizeof(ParticleProcessMaterialKey));
		}

		bool operator==(const ParticleProcessMaterialKey& p_key) const
		{
			return memcmp(this, &p_key, sizeof(ParticleProcessMaterialKey)) == 0;
		}

		bool operator<(const ParticleProcessMaterialKey& p_key) const
		{
			return memcmp(this, &p_key, sizeof(ParticleProcessMaterialKey)) < 0;
		}
	};

	// Custom user-shader material state (KIND_SHADER).
	struct ShaderMaterialState
	{
		Ref<Shader> shader;
		HashMap<String, String> remap_cache;
		Mutex material_rid_mutex;
	};

	// PBR / spatial 3D material state (KIND_STANDARD_3D).
	struct Standard3DState
	{
		Mutex material_rid_mutex;
		Standard3DMaterialKey current_key;
		SelfList<Material> element;

		bool orm = false;
		RID shader_rid;

		Color albedo;
		float specular = 0.0f;
		float metallic = 0.0f;
		float roughness = 0.0f;
		Color emission;
		float emission_energy_multiplier = 1.0f;
		float emission_intensity = 1000.0f;
		float normal_scale = 0.0f;
		float rim = 0.0f;
		float rim_tint = 0.0f;
		float clearcoat = 0.0f;
		float clearcoat_roughness = 0.0f;
		float anisotropy = 0.0f;
		float heightmap_scale = 0.0f;
		float subsurface_scattering_strength = 0.0f;
		Color transmittance_color;
		float transmittance_depth = 0.0f;
		float transmittance_boost = 0.0f;

		Color backlight;
		float refraction = 0.0f;
		float point_size = 0.0f;
		float alpha_scissor_threshold = 0.0f;
		float alpha_hash_scale = 0.0f;
		float alpha_antialiasing_edge = 0.0f;
		bool grow_enabled = false;
		float ao_light_affect = 0.0f;
		float grow = 0.0f;
		int particles_anim_h_frames = 0;
		int particles_anim_v_frames = 0;
		bool particles_anim_loop = false;
		Transparency transparency = TRANSPARENCY_DISABLED;
		ShadingMode shading_mode = SHADING_MODE_PER_PIXEL;

		TextureFilter texture_filter = TEXTURE_FILTER_LINEAR_WITH_MIPMAPS;

		Vector3 uv1_scale;
		Vector3 uv1_offset;
		float uv1_triplanar_sharpness = 0.0f;

		Vector3 uv2_scale;
		Vector3 uv2_offset;
		float uv2_triplanar_sharpness = 0.0f;

		DetailUV detail_uv = DETAIL_UV_1;

		bool deep_parallax = false;
		int deep_parallax_min_layers = 0;
		int deep_parallax_max_layers = 0;
		bool heightmap_parallax_flip_tangent = false;
		bool heightmap_parallax_flip_binormal = false;

		bool proximity_fade_enabled = false;
		float proximity_fade_distance = 0.0f;

		float msdf_pixel_range = 4.0f;
		float msdf_outline_size = 0.0f;

		DistanceFadeMode distance_fade = DISTANCE_FADE_DISABLED;
		float distance_fade_max_distance = 0.0f;
		float distance_fade_min_distance = 0.0f;

		BlendMode blend_mode = BLEND_MODE_MIX;
		BlendMode detail_blend_mode = BLEND_MODE_MIX;
		DepthDrawMode depth_draw_mode = DEPTH_DRAW_OPAQUE_ONLY;
		DepthTest depth_test = DEPTH_TEST_DEFAULT;
		CullMode cull_mode = CULL_BACK;
		bool flags[FLAG_MAX] = {};
		SpecularMode specular_mode = SPECULAR_SCHLICK_GGX;
		DiffuseMode diffuse_mode = DIFFUSE_BURLEY;
		BillboardMode billboard_mode = BILLBOARD_DISABLED;
		EmissionOperator emission_op = EMISSION_OP_ADD;

		TextureChannel metallic_texture_channel = TEXTURE_CHANNEL_RED;
		TextureChannel roughness_texture_channel = TEXTURE_CHANNEL_RED;
		TextureChannel ao_texture_channel = TEXTURE_CHANNEL_RED;
		TextureChannel refraction_texture_channel = TEXTURE_CHANNEL_RED;

		AlphaAntiAliasing alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF;

		float z_clip_scale = 1.0f;
		float fov_override = 75.0f;

		StencilMode stencil_mode = STENCIL_MODE_DISABLED;
		int stencil_flags = 0;
		StencilCompare stencil_compare = STENCIL_COMPARE_ALWAYS;
		int stencil_reference = 1;

		Color stencil_effect_color;
		float stencil_effect_outline_thickness = 0.01f;

		bool features[FEATURE_MAX] = {};
		Ref<Texture2D> textures[TEXTURE_MAX];

		explicit Standard3DState(Material* p_owner) : element(p_owner) {}

		_FORCE_INLINE_ Standard3DMaterialKey compute_key() const
		{
			Standard3DMaterialKey mk;

			mk.detail_uv = detail_uv;
			mk.blend_mode = blend_mode;
			mk.depth_draw_mode = depth_draw_mode;
			mk.depth_test = depth_test;
			mk.cull_mode = cull_mode;
			mk.texture_filter = texture_filter;
			mk.transparency = transparency;
			mk.shading_mode = shading_mode;
			mk.roughness_channel = roughness_texture_channel;
			mk.detail_blend_mode = detail_blend_mode;
			mk.diffuse_mode = diffuse_mode;
			mk.specular_mode = specular_mode;
			mk.billboard_mode = billboard_mode;
			mk.deep_parallax = deep_parallax;
			mk.grow = grow_enabled;
			mk.proximity_fade = proximity_fade_enabled;
			mk.distance_fade = distance_fade;
			mk.emission_op = emission_op;
			mk.alpha_antialiasing_mode = alpha_antialiasing_mode;
			mk.orm = orm;

			mk.stencil_mode = stencil_mode;
			mk.stencil_flags = stencil_flags;
			mk.stencil_compare = stencil_compare;
			mk.stencil_reference = stencil_reference;

			for (int i = 0; i < FEATURE_MAX; i++) {
				if (features[i]) {
					mk.feature_mask |= ((uint64_t)1 << i);
				}
			}

			for (int i = 0; i < FLAG_MAX; i++) {
				if (flags[i]) {
					mk.flags |= ((uint64_t)1 << i);
				}
			}

			return mk;
		}
	};

	// 2D canvas item and texture-blit material state (KIND_CANVAS_ITEM).
	struct CanvasItemState
	{
		CanvasItemMaterialKey current_key = INVALID_CANVAS_MATERIAL_KEY;
		SelfList<Material> element;
		bool blit_shader_set = false;
		bool texture_blit = false;

		BlendMode blend_mode = BLEND_MODE_MIX;
		LightMode light_mode = LIGHT_MODE_NORMAL;
		bool particles_animation = false;

		int particles_anim_h_frames = 0;
		int particles_anim_v_frames = 0;
		bool particles_anim_loop = false;

		explicit CanvasItemState(Material* p_owner) : element(p_owner) {}

		_FORCE_INLINE_ CanvasItemMaterialKey compute_key() const
		{
			return uint32_t(blend_mode) | (uint32_t(light_mode) << 4) |
				   (uint32_t(particles_animation ? 1 : 0) << 8);
		}
	};

	// GPU particle process material state (KIND_PARTICLE_PROCESS).
	struct ParticleProcessState
	{
		ParticleProcessMaterialKey current_key;
		RID shader_rid;
		SelfList<Material> element;

		Vector3 direction;
		float spread = 0.0f;
		float flatness = 0.0f;

		float params_min[PARAM_MAX] = {};
		float params_max[PARAM_MAX] = {};
		float params[PARAM_MAX] = {};

		Ref<Texture2D> tex_parameters[PARAM_MAX];
		Color color;
		Ref<Texture2D> color_ramp;
		Ref<Texture2D> alpha_curve;
		Ref<Texture2D> emission_curve;
		Ref<Texture2D> color_initial_ramp;
		Ref<Texture2D> velocity_limit_curve;

		bool directional_velocity_global = false;
		Vector3 velocity_pivot;

		bool particle_flags[PARTICLE_FLAG_MAX] = {};

		EmissionShape emission_shape = EMISSION_SHAPE_POINT;
		float emission_sphere_radius = 0.0f;
		Vector3 emission_box_extents;
		Ref<Texture2D> emission_point_texture;
		Ref<Texture2D> emission_normal_texture;
		Ref<Texture2D> emission_color_texture;
		Vector3 emission_ring_axis;
		real_t emission_ring_height = 0.0f;
		real_t emission_ring_radius = 0.0f;
		real_t emission_ring_inner_radius = 0.0f;
		real_t emission_ring_cone_angle = 0.0f;
		int emission_point_count = 1;
		Vector3 emission_shape_offset;
		Vector3 emission_shape_scale;

		bool turbulence_enabled = false;
		Vector3 turbulence_noise_speed;
		Ref<Texture2D> turbulence_color_ramp;
		float turbulence_noise_strength = 0.0f;
		float turbulence_noise_scale = 0.0f;
		float turbulence_noise_speed_random = 0.0f;

		Vector3 gravity;

		double lifetime_randomness = 0.0;
		double inherit_emitter_velocity_ratio = 0.0;

		bool use_rotation_3d = false;
		bool use_scale_3d = false;
		Vector3 scale_3d_min;
		Vector3 scale_3d_max;
		Vector3 rotation_3d_min;
		Vector3 rotation_3d_max;
		bool using_rotation_velocity_3d = false;
		Vector3 rotation_velocity_3d_min;
		Vector3 rotation_velocity_3d_max;
		Ref<Texture2D> rotation_velocity_3d_curve;

		SubEmitterMode sub_emitter_mode = SUB_EMITTER_DISABLED;
		double sub_emitter_frequency = 0.0;
		int sub_emitter_amount_at_end = 0;
		int sub_emitter_amount_at_collision = 0;
		int sub_emitter_amount_at_start = 0;
		bool sub_emitter_keep_velocity = false;

		bool attractor_interaction_enabled = false;
		CollisionMode collision_mode = COLLISION_DISABLED;
		bool collision_scale = false;
		float collision_friction = 0.0f;
		float collision_bounce = 0.0f;

		explicit ParticleProcessState(Material* p_owner) : element(p_owner) {}
	};

	// Procedural, panorama, and physical sky & fog material state (KIND_SKY).
	struct SkyState
	{
		Mode mode = MODE_PROCEDURAL;

		// Procedural sky properties
		Color sky_top_color = Color(0.385, 0.454, 0.55);
		Color sky_horizon_color = Color(0.6463, 0.6558, 0.6708);
		float sky_curve = 0.15f;
		float sky_energy_multiplier = 1.0f;
		Ref<Texture2D> sky_cover;
		Color sky_cover_modulate = Color(1, 1, 1);

		Color ground_bottom_color = Color(0.2, 0.169, 0.133);
		Color ground_horizon_color = Color(0.6463, 0.6558, 0.6708);
		float ground_curve = 0.02f;
		float ground_energy_multiplier = 1.0f;

		float sun_angle_max = 30.0f;
		float sun_curve = 0.15f;

		// Shared sky properties
		bool use_debanding = true;
		float energy_multiplier = 1.0f;

		// Panorama sky properties
		Ref<Texture2D> panorama;
		bool filter = true;

		// Physical sky properties
		float rayleigh = 2.0f;
		Color rayleigh_color = Color(0.3, 0.405, 0.6);
		float mie = 0.005f;
		float mie_eccentricity = 0.8f;
		Color mie_color = Color(0.69, 0.729, 0.812);
		float turbidity = 10.0f;
		float sun_disk_scale = 1.0f;
		Color ground_color = Color(0.1, 0.07, 0.034);
		Ref<Texture2D> night_sky;

		// Fog properties
		float density = 1.0f;
		Color albedo = Color(1, 1, 1, 1);
		Color emission = Color(0, 0, 0, 1);
		float height_falloff = 0.0f;
		float edge_fade = 0.1f;
		Ref<Texture3D> density_texture;

		bool shader_set = false;
	};

private:
	Kind kind = KIND_STANDARD_3D;
	mutable RID material;
	Ref<Material> next_pass;
	int render_priority = 0;
	bool is_placeholder = false;

	enum
	{
		INIT_STATE_UNINITIALIZED,
		INIT_STATE_INITIALIZING,
		INIT_STATE_READY,
	} init_state = INIT_STATE_UNINITIALIZED;

	mutable ShaderMaterialState* shader_state = nullptr;
	mutable Standard3DState* std3d_state = nullptr;
	mutable CanvasItemState* canvas_state = nullptr;
	mutable ParticleProcessState* particle_state = nullptr;
	mutable SkyState* sky_state = nullptr;

	// Static caches & dirty lists across material kinds
	static HashMap<Standard3DMaterialKey, CachedShaderEntry, Standard3DMaterialKey> std3d_shader_map;
	static Mutex std3d_shader_map_mutex;
	static Mutex std3d_material_mutex;
	static SelfList<Material>::List std3d_dirty_materials;
	static HashMap<uint64_t, Ref<Material>> materials_for_2d;

	static HashMap<CanvasItemMaterialKey, CachedShaderEntry> canvas_shader_map;
	static Mutex canvas_material_mutex;
	static SelfList<Material>::List canvas_dirty_materials;
	static Mutex blit_shader_mutex;
	static RID blit_shader_cache[6];

	static Mutex particle_shader_map_mutex;
	static HashMap<ParticleProcessMaterialKey, CachedShaderEntry, ParticleProcessMaterialKey>
		particle_shader_map;
	static RBSet<String> min_max_properties;
	static Mutex particle_dirty_materials_mutex;
	static SelfList<Material>::List particle_dirty_materials;

	static Mutex sky_shader_mutex;
	static RID procedural_shader_cache[4];
	static RID panorama_shader_cache[2];
	static RID physical_shader_cache[4];
	static RID fog_shader;

	void inspect_native_shader_code();

	_FORCE_INLINE_ void _set_material(RID p_material) const { material = p_material; }
	_FORCE_INLINE_ RID _get_material() const { return material; }
	void _mark_ready();

	// KIND_SHADER helpers
	void _check_shader_material_rid() const;

	// KIND_STANDARD_3D helpers
	void _init_standard_3d_state(bool p_orm = false);
	void _free_standard_3d_state();
	void _update_standard_3d_shader();
	_FORCE_INLINE_ void _queue_standard_3d_shader_change();
	void _check_standard_3d_material_rid();
	void _prepare_stencil_effect();
	Ref<Material> _get_stencil_next_pass() const;

	// KIND_CANVAS_ITEM helpers
	void _init_canvas_item_state(bool p_texture_blit = false);
	void _free_canvas_item_state();
	void _update_canvas_item_shader();
	_FORCE_INLINE_ void _queue_canvas_item_shader_change();
	static void _update_blit_shader(BlendMode p_blend);

	// KIND_PARTICLE_PROCESS helpers
	void _init_particle_process_state();
	void _free_particle_process_state();
	void _update_particle_process_shader();
	_FORCE_INLINE_ void _queue_particle_process_shader_change();

	// KIND_SKY helpers
	void _init_sky_state(Mode p_mode = MODE_PROCEDURAL);
	void _free_sky_state();
	static void _update_procedural_shader(bool p_use_debanding, bool p_use_sky_cover);
	static void _update_panorama_shader(bool p_filter);
	static void _update_physical_shader(bool p_use_debanding, bool p_use_night_sky);
	static void _update_fog_shader();
	RID _get_procedural_shader_cache() const;
	RID _get_physical_shader_cache() const;

public:
	Kind get_material_kind() const { return kind; }
	Kind get_kind() const { return kind; }
	bool is_standard_material_3d() const { return kind == KIND_STANDARD_3D; }
	bool is_shader_material() const { return kind == KIND_SHADER; }
	bool is_canvas_item_material() const { return kind == KIND_CANVAS_ITEM; }
	bool is_particle_process_material() const { return kind == KIND_PARTICLE_PROCESS; }
	bool is_sky_material() const { return kind == KIND_SKY; }

	bool _is_initialized() const { return init_state == INIT_STATE_READY; }
	bool _can_do_next_pass() const;
	bool _can_use_render_priority() const;
	bool _property_can_revert(const String& p_name) const;

	void set_next_pass(const Ref<Material>& p_pass);
	Ref<Material> get_next_pass() const;

	void set_render_priority(int p_priority);
	int get_render_priority() const;

	RID get_rid() const override;
	RID get_shader_rid() const;
	Shader::Mode get_shader_mode() const;

	Ref<Resource> create_placeholder() const;
	bool is_placeholder_material() const { return is_placeholder; }

	// Unified static shader lifecycle across all material kinds
	static void init_shaders();
	static void finish_shaders();
	static void flush_changes();
	static void cleanup_blit_shaders();
	static void cleanup_shader();

	// --- KIND_SHADER API ---
	void set_shader(const Ref<Shader>& p_shader);
	Ref<Shader> get_shader() const;

	// --- KIND_STANDARD_3D (& shared KIND_SKY / KIND_CANVAS_ITEM) API ---
	void set_albedo(const Color& p_albedo);
	Color get_albedo() const;

	void set_specular(float p_specular);
	float get_specular() const;

	void set_metallic(float p_metallic);
	float get_metallic() const;

	void set_roughness(float p_roughness);
	float get_roughness() const;

	void set_emission(const Color& p_emission);
	Color get_emission() const;

	void set_emission_energy_multiplier(float p_emission_energy_multiplier);
	float get_emission_energy_multiplier() const;

	void set_emission_intensity(float p_emission_intensity);
	float get_emission_intensity() const;

	void set_normal_scale(float p_normal_scale);
	float get_normal_scale() const;

	void set_rim(float p_rim);
	float get_rim() const;

	void set_rim_tint(float p_rim_tint);
	float get_rim_tint() const;

	void set_ao_light_affect(float p_ao_light_affect);
	float get_ao_light_affect() const;

	void set_clearcoat(float p_clearcoat);
	float get_clearcoat() const;

	void set_clearcoat_roughness(float p_clearcoat_roughness);
	float get_clearcoat_roughness() const;

	void set_anisotropy(float p_anisotropy);
	float get_anisotropy() const;

	void set_heightmap_scale(float p_heightmap_scale);
	float get_heightmap_scale() const;

	void set_heightmap_deep_parallax(bool p_enable);
	bool is_heightmap_deep_parallax_enabled() const;

	void set_heightmap_deep_parallax_min_layers(int p_layer);
	int get_heightmap_deep_parallax_min_layers() const;

	void set_heightmap_deep_parallax_max_layers(int p_layer);
	int get_heightmap_deep_parallax_max_layers() const;

	void set_heightmap_deep_parallax_flip_tangent(bool p_flip);
	bool get_heightmap_deep_parallax_flip_tangent() const;

	void set_heightmap_deep_parallax_flip_binormal(bool p_flip);
	bool get_heightmap_deep_parallax_flip_binormal() const;

	void set_subsurface_scattering_strength(float p_subsurface_scattering_strength);
	float get_subsurface_scattering_strength() const;

	void set_transmittance_color(const Color& p_color);
	Color get_transmittance_color() const;

	void set_transmittance_depth(float p_depth);
	float get_transmittance_depth() const;

	void set_transmittance_boost(float p_boost);
	float get_transmittance_boost() const;

	void set_backlight(const Color& p_backlight);
	Color get_backlight() const;

	void set_refraction(float p_refraction);
	float get_refraction() const;

	void set_point_size(float p_point_size);
	float get_point_size() const;

	void set_transparency(Transparency p_transparency);
	Transparency get_transparency() const;

	void set_alpha_antialiasing(AlphaAntiAliasing p_alpha_aa);
	AlphaAntiAliasing get_alpha_antialiasing() const;

	void set_alpha_antialiasing_edge(float p_edge);
	float get_alpha_antialiasing_edge() const;

	void set_shading_mode(ShadingMode p_shading_mode);
	ShadingMode get_shading_mode() const;

	void set_detail_uv(DetailUV p_detail_uv);
	DetailUV get_detail_uv() const;

	void set_blend_mode(BlendMode p_mode);
	BlendMode get_blend_mode() const;

	void set_detail_blend_mode(BlendMode p_mode);
	BlendMode get_detail_blend_mode() const;

	void set_depth_draw_mode(DepthDrawMode p_mode);
	DepthDrawMode get_depth_draw_mode() const;

	void set_depth_test(DepthTest p_func);
	DepthTest get_depth_test() const;

	void set_cull_mode(CullMode p_mode);
	CullMode get_cull_mode() const;

	void set_diffuse_mode(DiffuseMode p_mode);
	DiffuseMode get_diffuse_mode() const;

	void set_specular_mode(SpecularMode p_mode);
	SpecularMode get_specular_mode() const;

	void set_flag(Flags p_flag, bool p_enabled);
	bool get_flag(Flags p_flag) const;

	void set_texture(TextureParam p_param, const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture(TextureParam p_param) const;
	Ref<Texture2D> get_texture_by_name(const String& p_name) const;

	void set_texture_filter(TextureFilter p_filter);
	TextureFilter get_texture_filter() const;

	void set_feature(Feature p_feature, bool p_enabled);
	bool get_feature(Feature p_feature) const;

	void set_uv1_scale(const Vector3& p_scale);
	Vector3 get_uv1_scale() const;

	void set_uv1_offset(const Vector3& p_offset);
	Vector3 get_uv1_offset() const;

	void set_uv1_triplanar_blend_sharpness(float p_sharpness);
	float get_uv1_triplanar_blend_sharpness() const;

	void set_uv2_scale(const Vector3& p_scale);
	Vector3 get_uv2_scale() const;

	void set_uv2_offset(const Vector3& p_offset);
	Vector3 get_uv2_offset() const;

	void set_uv2_triplanar_blend_sharpness(float p_sharpness);
	float get_uv2_triplanar_blend_sharpness() const;

	void set_billboard_mode(BillboardMode p_mode);
	BillboardMode get_billboard_mode() const;

	void set_particles_anim_h_frames(int p_frames);
	int get_particles_anim_h_frames() const;
	void set_particles_anim_v_frames(int p_frames);
	int get_particles_anim_v_frames() const;
	void set_particles_anim_loop(bool p_loop);
	bool get_particles_anim_loop() const;

	void set_grow_enabled(bool p_enable);
	bool is_grow_enabled() const;

	void set_grow(float p_grow);
	float get_grow() const;

	void set_alpha_scissor_threshold(float p_threshold);
	float get_alpha_scissor_threshold() const;

	void set_alpha_hash_scale(float p_scale);
	float get_alpha_hash_scale() const;

	void set_on_top_of_alpha();

	void set_proximity_fade_enabled(bool p_enable);
	bool is_proximity_fade_enabled() const;

	void set_proximity_fade_distance(float p_distance);
	float get_proximity_fade_distance() const;

	void set_msdf_pixel_range(float p_range);
	float get_msdf_pixel_range() const;

	void set_msdf_outline_size(float p_size);
	float get_msdf_outline_size() const;

	void set_distance_fade(DistanceFadeMode p_mode);
	DistanceFadeMode get_distance_fade() const;

	void set_distance_fade_max_distance(float p_distance);
	float get_distance_fade_max_distance() const;

	void set_distance_fade_min_distance(float p_distance);
	float get_distance_fade_min_distance() const;

	void set_emission_operator(EmissionOperator p_op);
	EmissionOperator get_emission_operator() const;

	void set_stencil_mode(StencilMode p_stencil_mode);
	StencilMode get_stencil_mode() const;

	void set_stencil_flags(int p_stencil_flags);
	int get_stencil_flags() const;

	void set_stencil_compare(StencilCompare p_op);
	StencilCompare get_stencil_compare() const;

	void set_stencil_reference(int p_reference);
	int get_stencil_reference() const;

	void set_stencil_effect_color(const Color& p_color);
	Color get_stencil_effect_color() const;

	void set_stencil_effect_outline_thickness(float p_outline_thickness);
	float get_stencil_effect_outline_thickness() const;

	void set_metallic_texture_channel(TextureChannel p_channel);
	TextureChannel get_metallic_texture_channel() const;
	void set_roughness_texture_channel(TextureChannel p_channel);
	TextureChannel get_roughness_texture_channel() const;
	void set_ao_texture_channel(TextureChannel p_channel);
	TextureChannel get_ao_texture_channel() const;
	void set_refraction_texture_channel(TextureChannel p_channel);
	TextureChannel get_refraction_texture_channel() const;

	void set_z_clip_scale(float p_z_clip_scale);
	float get_z_clip_scale() const;
	void set_fov_override(float p_fov_override);
	float get_fov_override() const;

	static Ref<Material> get_material_for_2d(bool p_shaded, Transparency p_transparency,
		bool p_double_sided, bool p_billboard = false, bool p_billboard_y = false,
		bool p_msdf = false, bool p_no_depth = false, bool p_fixed_size = false,
		TextureFilter p_filter = TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
		AlphaAntiAliasing p_alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF,
		bool p_texture_repeat = false, RID* r_shader_rid = nullptr);

	void set_orm_mode(bool p_orm);
	bool is_orm_mode() const { return std3d_state ? std3d_state->orm : false; }

	// --- KIND_CANVAS_ITEM API ---
	void set_texture_blit(bool p_enable);
	bool is_texture_blit() const { return canvas_state ? canvas_state->texture_blit : false; }

	void set_light_mode(LightMode p_light_mode);
	LightMode get_light_mode() const;

	void set_particles_animation(bool p_particles_anim);
	bool get_particles_animation() const;

	// --- KIND_PARTICLE_PROCESS API ---
	static bool has_min_max_property(const String& p_name);

	void set_direction(Vector3 p_direction);
	Vector3 get_direction() const;

	void set_spread(float p_spread);
	float get_spread() const;

	void set_flatness(float p_flatness);
	float get_flatness() const;

	void set_velocity_pivot(const Vector3& p_pivot);
	Vector3 get_velocity_pivot();

	void set_param(Parameter p_param, const Vector2& p_value);
	Vector2 get_param(Parameter p_param) const;

	void set_param_min(Parameter p_param, float p_value);
	float get_param_min(Parameter p_param) const;

	void set_param_max(Parameter p_param, float p_value);
	float get_param_max(Parameter p_param) const;

	void set_param_texture(Parameter p_param, const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_param_texture(Parameter p_param) const;

	void set_velocity_limit_curve(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_velocity_limit_curve() const;

	void set_alpha_curve(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_alpha_curve() const;

	void set_color(const Color& p_color);
	Color get_color() const;

	void set_color_ramp(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_color_ramp() const;

	void set_color_initial_ramp(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_color_initial_ramp() const;

	void set_emission_curve(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_emission_curve() const;

	void set_use_scale_3d(const bool p_use_scale_3d);
	bool is_using_scale_3d() const;

	void set_scale_3d_min(const Vector3& p_scale_3d_min);
	Vector3 get_scale_3d_min() const;

	void set_scale_3d_max(const Vector3& p_scale_3d_max);
	Vector3 get_scale_3d_max() const;

	void set_use_rotation_3d(const bool p_use_scale_3d);
	bool is_using_rotation_3d() const;

	void set_rotation_3d_min(const Vector3& p_rotation_3d_min);
	Vector3 get_rotation_3d_min() const;

	void set_rotation_3d_max(const Vector3& p_rotation_3d_max);
	Vector3 get_rotation_3d_max() const;

	void set_particle_flag(ParticleFlags p_particle_flag, bool p_enable);
	bool get_particle_flag(ParticleFlags p_particle_flag) const;

	void set_emission_shape(EmissionShape p_shape);
	void set_emission_sphere_radius(real_t p_radius);
	void set_emission_box_extents(Vector3 p_extents);
	void set_emission_point_texture(const Ref<Texture2D>& p_points);
	void set_emission_normal_texture(const Ref<Texture2D>& p_normals);
	void set_emission_color_texture(const Ref<Texture2D>& p_colors);
	void set_emission_ring_axis(Vector3 p_axis);
	void set_emission_ring_height(real_t p_height);
	void set_emission_ring_radius(real_t p_radius);
	void set_emission_ring_inner_radius(real_t p_radius);
	void set_emission_ring_cone_angle(real_t p_angle);
	void set_emission_point_count(int p_count);

	EmissionShape get_emission_shape() const;
	real_t get_emission_sphere_radius() const;
	Vector3 get_emission_box_extents() const;
	Ref<Texture2D> get_emission_point_texture() const;
	Ref<Texture2D> get_emission_normal_texture() const;
	Ref<Texture2D> get_emission_color_texture() const;
	Vector3 get_emission_ring_axis() const;
	real_t get_emission_ring_height() const;
	real_t get_emission_ring_radius() const;
	real_t get_emission_ring_inner_radius() const;
	real_t get_emission_ring_cone_angle() const;
	int get_emission_point_count() const;

	void set_turbulence_enabled(bool p_turbulence_enabled);
	void set_turbulence_noise_strength(float p_turbulence_noise_strength);
	void set_turbulence_noise_scale(float p_turbulence_noise_scale);
	void set_turbulence_noise_speed_random(float p_turbulence_noise_speed_random);
	void set_turbulence_noise_speed(const Vector3& p_turbulence_noise_speed);

	bool get_turbulence_enabled() const;
	float get_turbulence_noise_strength() const;
	float get_turbulence_noise_scale() const;
	float get_turbulence_noise_speed_random() const;
	Vector3 get_turbulence_noise_speed() const;

	void set_gravity(const Vector3& p_gravity);
	Vector3 get_gravity() const;

	void set_lifetime_randomness(double p_lifetime);
	double get_lifetime_randomness() const;

	void set_inherit_velocity_ratio(double p_ratio);
	double get_inherit_velocity_ratio();

	void set_use_rotation_velocity_3d(bool p_use_rotation_velocity_3d);
	bool is_using_rotation_velocity_3d() const;
	void set_rotation_velocity_3d_min(const Vector3& p_rotation_velocity_3d_min);
	Vector3 get_rotation_velocity_3d_min() const;
	void set_rotation_velocity_3d_max(const Vector3& p_rotation_velocity_3d_max);
	Vector3 get_rotation_velocity_3d_max() const;
	void set_rotation_velocity_3d_curve(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_rotation_velocity_3d_curve() const;

	void set_attractor_interaction_enabled(bool p_enable);
	bool is_attractor_interaction_enabled() const;

	void set_collision_mode(CollisionMode p_collision_mode);
	CollisionMode get_collision_mode() const;

	void set_collision_use_scale(bool p_scale);
	bool is_collision_using_scale() const;

	void set_collision_friction(float p_friction);
	float get_collision_friction() const;

	void set_collision_bounce(float p_bounce);
	float get_collision_bounce() const;

	void set_sub_emitter_mode(SubEmitterMode p_sub_emitter_mode);
	SubEmitterMode get_sub_emitter_mode() const;

	void set_sub_emitter_frequency(double p_frequency);
	double get_sub_emitter_frequency() const;

	void set_sub_emitter_amount_at_end(int p_amount);
	int get_sub_emitter_amount_at_end() const;

	void set_sub_emitter_amount_at_collision(int p_amount);
	int get_sub_emitter_amount_at_collision() const;

	void set_sub_emitter_amount_at_start(int p_amount);
	int get_sub_emitter_amount_at_start() const;

	void set_sub_emitter_keep_velocity(bool p_enable);
	bool get_sub_emitter_keep_velocity() const;

	void set_emission_shape_offset(const Vector3& p_emission_shape_offset);
	Vector3 get_emission_shape_offset() const;

	void set_emission_shape_scale(const Vector3& p_emission_shape_scale);
	Vector3 get_emission_shape_scale() const;

	// --- KIND_SKY API ---
	void set_mode(Mode p_mode);
	Mode get_mode() const { return sky_state ? sky_state->mode : MODE_PROCEDURAL; }

	void set_sky_top_color(const Color& p_sky_top);
	Color get_sky_top_color() const;

	void set_sky_horizon_color(const Color& p_sky_horizon);
	Color get_sky_horizon_color() const;

	void set_sky_curve(float p_curve);
	float get_sky_curve() const;

	void set_sky_energy_multiplier(float p_multiplier);
	float get_sky_energy_multiplier() const;

	void set_sky_cover(const Ref<Texture2D>& p_sky_cover);
	Ref<Texture2D> get_sky_cover() const;

	void set_sky_cover_modulate(const Color& p_sky_cover_modulate);
	Color get_sky_cover_modulate() const;

	void set_ground_bottom_color(const Color& p_ground_bottom);
	Color get_ground_bottom_color() const;

	void set_ground_horizon_color(const Color& p_ground_horizon);
	Color get_ground_horizon_color() const;

	void set_ground_curve(float p_curve);
	float get_ground_curve() const;

	void set_ground_energy_multiplier(float p_energy);
	float get_ground_energy_multiplier() const;

	void set_sun_angle_max(float p_angle);
	float get_sun_angle_max() const;

	void set_sun_curve(float p_curve);
	float get_sun_curve() const;

	void set_use_debanding(bool p_use_debanding);
	bool get_use_debanding() const;

	void set_energy_multiplier(float p_multiplier);
	float get_energy_multiplier() const;

	void set_exposure_value(float p_exposure);
	float get_exposure_value() const;

	void set_panorama(const Ref<Texture2D>& p_panorama);
	Ref<Texture2D> get_panorama() const;

	void set_filtering_enabled(bool p_enabled);
	bool is_filtering_enabled() const;

	void set_rayleigh_coefficient(float p_rayleigh);
	float get_rayleigh_coefficient() const;

	void set_rayleigh_color(Color p_rayleigh_color);
	Color get_rayleigh_color() const;

	void set_turbidity(float p_turbidity);
	float get_turbidity() const;

	void set_mie_coefficient(float p_mie);
	float get_mie_coefficient() const;

	void set_mie_eccentricity(float p_eccentricity);
	float get_mie_eccentricity() const;

	void set_mie_color(Color p_mie_color);
	Color get_mie_color() const;

	void set_sun_disk_scale(float p_sun_disk_scale);
	float get_sun_disk_scale() const;

	void set_ground_color(Color p_ground_color);
	Color get_ground_color() const;

	void set_night_sky(const Ref<Texture2D>& p_night_sky);
	Ref<Texture2D> get_night_sky() const;

	void set_density(float p_density);
	float get_density() const;

	void set_height_falloff(float p_falloff);
	float get_height_falloff() const;

	void set_edge_fade(float p_edge_fade);
	float get_edge_fade() const;

	void set_density_texture(const Ref<Texture3D>& p_texture);
	Ref<Texture3D> get_density_texture() const;

	Material(Kind p_kind = KIND_STANDARD_3D);
	Material(Kind p_kind, Mode p_sky_mode);
	~Material();
};

using StandardMaterial3D = Material;
using ShaderMaterial = Material;
using CanvasItemMaterial = Material;
using ParticleProcessMaterial = Material;
using SkyMaterial = Material;


// y(x) curve

#endif // SERVERS_RESOURCES_2D_3D_HH

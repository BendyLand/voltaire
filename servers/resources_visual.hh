/**************************************************************************/
/*  resources_visual.hh                                                   */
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

#include "servers/resources_data.hh"

class Material;
class Mesh;

class Texture2D;

struct Texture2DViewportOps
{
	int (*get_width)(const Texture2D*) = nullptr;
	int (*get_height)(const Texture2D*) = nullptr;
	Size2 (*get_size)(const Texture2D*) = nullptr;
	RID (*get_rid)(const Texture2D*) = nullptr;
	Ref<Image> (*get_image)(const Texture2D*) = nullptr;
	void (*reset_local_to_scene)(Texture2D*) = nullptr;
	void (*cleanup)(Texture2D*) = nullptr;
};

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
	void* vp = nullptr;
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
public:
	ViewportTextureData* _ensure_viewport_data();
private:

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

	// KIND_VIEWPORT operations.
	static inline Texture2DViewportOps viewport_ops;
	ViewportTextureData* _get_viewport_data() const { return viewport_data; }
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



class Font;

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


/**
 * Tagged font resource supporting font files, variations, and OS system font lookups.
 */
class Font final : public Resource
{
public:
	static inline Ref<Font> (*get_fallback_font_func)() = nullptr;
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


class Shape2D : public Resource
{
public:
	enum ShapeType
	{
		SHAPE_WORLD_BOUNDARY,
		SHAPE_SEPARATION_RAY,
		SHAPE_SEGMENT,
		SHAPE_CIRCLE,
		SHAPE_RECTANGLE,
		SHAPE_CAPSULE,
		SHAPE_CONVEX_POLYGON,
		SHAPE_CONCAVE_POLYGON,
	};

private:
	ShapeType shape_type = SHAPE_RECTANGLE;
	RID shape;
	real_t custom_bias = 0.0;

	// World boundary parameters
	Vector2 normal = Vector2(0, -1);
	real_t distance = 0.0;

	// Separation ray parameters
	real_t length = 20.0;
	bool slide_on_slope = false;

	// Segment parameters
	Vector2 a;
	Vector2 b = Vector2(0, 10);

	// Circle / Capsule parameters
	real_t radius = 10.0;
	real_t height = 30.0;

	// Rectangle parameters
	Size2 size = Size2(20, 20);

	// Convex polygon parameters
	Vector<Vector2> points;

	// Concave polygon parameters
	Vector<Vector2> segments;

	static RID _create_shape_rid(ShapeType p_type);
	void _update_shape();
	Vector<Vector2> _get_capsule_points() const;

public:
	ShapeType get_shape_type() const { return shape_type; }
	void set_shape_type(ShapeType p_type);

	// World boundary
	void set_normal(const Vector2& p_normal);
	Vector2 get_normal() const;
	void set_distance(real_t p_distance);
	real_t get_distance() const;

	// Separation ray
	void set_length(real_t p_length);
	real_t get_length() const;
	void set_slide_on_slope(bool p_active);
	bool get_slide_on_slope() const;

	// Segment
	void set_a(const Vector2& p_a);
	Vector2 get_a() const;
	void set_b(const Vector2& p_b);
	Vector2 get_b() const;

	// Circle / Capsule
	void set_radius(real_t p_radius);
	real_t get_radius() const;
	void set_height(real_t p_height);
	real_t get_height() const;
	void set_mid_height(real_t p_mid_height);
	real_t get_mid_height() const;

	// Rectangle
	void set_size(const Size2& p_size);
	Size2 get_size() const;

	// Convex polygon
	void set_point_cloud(const Vector<Vector2>& p_points);
	void set_points(const Vector<Vector2>& p_points);
	Vector<Vector2> get_points() const;

	// Concave polygon
	void set_segments(const Vector<Vector2>& p_segments);
	Vector<Vector2> get_segments() const;

	bool _edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const;

	void set_custom_solver_bias(real_t p_bias);
	real_t get_custom_solver_bias() const;

	bool collide_with_motion(const Transform2D& p_local_xform, const Vector2& p_local_motion,
		Shape2D* rp_shape, const Transform2D& p_shape_xform,
		const Vector2& p_shape_motion);
	bool collide(const Transform2D& p_local_xform, Shape2D* rp_shape,
		const Transform2D& p_shape_xform);

	PackedVector2Array collide_with_motion_and_get_contacts(const Transform2D& p_local_xform,
		const Vector2& p_local_motion, Shape2D* rp_shape,
		const Transform2D& p_shape_xform, const Vector2& p_shape_motion);
	PackedVector2Array collide_and_get_contacts(const Transform2D& p_local_xform,
		Shape2D* rp_shape, const Transform2D& p_shape_xform);

	void draw(const RID& p_to_rid, const Color& p_color);
	Rect2 get_rect() const;

	/// Returns the radius of a circle that fully encloses this shape.
	real_t get_enclosing_radius() const;
	virtual RID get_rid() const override;

	static bool is_collision_outline_enabled();

	Shape2D(ShapeType p_type = SHAPE_RECTANGLE);
	~Shape2D();
};

#ifndef PHYSICS_3D_DISABLED


class Shape3D : public Resource
{
public:
	enum ShapeType
	{
		SHAPE_WORLD_BOUNDARY,
		SHAPE_SEPARATION_RAY,
		SHAPE_SPHERE,
		SHAPE_BOX,
		SHAPE_CAPSULE,
		SHAPE_CYLINDER,
		SHAPE_CONVEX_POLYGON,
		SHAPE_CONCAVE_POLYGON,
		SHAPE_HEIGHTMAP,
	};

private:
	using DrawEdge = Pair<Vector3, Vector3>;
	static DrawEdge make_draw_edge(Vector3 a, Vector3 b)
	{
		if (a < b) {
			SWAP(a, b);
		}
		return DrawEdge(a, b);
	}

	ShapeType shape_type = SHAPE_BOX;
	RID shape;
	real_t custom_bias = 0.0;
	real_t margin = 0.04;

	Ref<Mesh> debug_mesh_cache;

	// Not wrapped in `#ifdef DEBUG_ENABLED` as it is used for rendering.
	Color debug_color = Color(0.0, 0.0, 0.0, 0.0);
	bool debug_fill = true;
#ifdef DEBUG_ENABLED
	bool debug_properties_edited = false;
#endif // DEBUG_ENABLED

	// World boundary parameters
	Plane plane = Plane(0, 1, 0, 0);

	// Separation ray parameters
	float length = 1.0f;
	bool slide_on_slope = false;

	// Sphere / Capsule / Cylinder parameters
	float radius = 0.5f;
	float height = 2.0f;

	// Box parameters
	Vector3 size = Vector3(1, 1, 1);

	// Convex polygon parameters
	Vector<Vector3> points;

	// Concave polygon parameters
	Vector<Vector3> faces;
	bool backface_collision = false;

	// Heightmap parameters
	int map_width = 2;
	int map_depth = 2;
	Vector<real_t> map_data;
	real_t min_height = 0.0;
	real_t max_height = 0.0;

	static RID _create_shape_rid(ShapeType p_type);
	void _ensure_heightmap_initialized();
	void _update_shape();

public:
	ShapeType get_shape_type() const { return shape_type; }
	void set_shape_type(ShapeType p_type);

	virtual RID get_rid() const override { return shape; }

	// World boundary
	void set_plane(const Plane& p_plane);
	const Plane& get_plane() const;

	// Separation ray
	void set_length(float p_length);
	float get_length() const;
	void set_slide_on_slope(bool p_active);
	bool get_slide_on_slope() const;

	// Sphere / Capsule / Cylinder
	void set_radius(float p_radius);
	float get_radius() const;
	void set_height(float p_height);
	float get_height() const;
	void set_mid_height(real_t p_mid_height);
	real_t get_mid_height() const;

	// Box
	void set_size(const Vector3& p_size);
	Vector3 get_size() const;

	// Convex polygon
	void set_points(const Vector<Vector3>& p_points);
	Vector<Vector3> get_points() const;

	// Concave polygon
	void set_faces(const Vector<Vector3>& p_faces);
	Vector<Vector3> get_faces() const;
	void set_backface_collision_enabled(bool p_enabled);
	bool is_backface_collision_enabled() const;

	// Heightmap
	void set_map_width(int p_new);
	int get_map_width() const;
	void set_map_depth(int p_new);
	int get_map_depth() const;
	void set_map_data(Vector<real_t> p_new);
	Vector<real_t> get_map_data() const;
	real_t get_min_height() const;
	real_t get_max_height() const;
	void update_map_data_from_image(
		const Ref<Image>& p_image, real_t p_height_min, real_t p_height_max);

	Ref<Mesh> get_debug_mesh();
	Vector<Vector3> get_debug_mesh_lines() const;
	Ref<Mesh> get_debug_arraymesh_faces(const Color& p_modulate) const;
	/// Returns the radius of a sphere that fully encloses this shape.
	real_t get_enclosing_radius() const;

	void add_vertices_to_array(Vector<Vector3>& array, const Transform3D& p_xform);

	void set_custom_solver_bias(real_t p_bias);
	real_t get_custom_solver_bias() const;

	real_t get_margin() const;
	void set_margin(real_t p_margin);

	void set_debug_color(const Color& p_color);
	Color get_debug_color() const;

	void set_debug_fill(bool p_fill);
	bool get_debug_fill() const;

#ifdef DEBUG_ENABLED
	_FORCE_INLINE_ bool are_debug_properties_edited() const { return debug_properties_edited; }
#endif // DEBUG_ENABLED

	Shape3D(ShapeType p_type = SHAPE_BOX);
	~Shape3D();
};


#endif // PHYSICS_3D_DISABLED


class Mesh final : public Resource
{
public:
	enum Kind
	{
		KIND_ARRAY = 0,
		KIND_PRIMITIVE,
		KIND_IMMEDIATE,
		KIND_PLACEHOLDER,
	};

	enum PrimitiveType
	{
		PRIMITIVE_POINTS = RSE::PRIMITIVE_POINTS,
		PRIMITIVE_LINES = RSE::PRIMITIVE_LINES,
		PRIMITIVE_LINE_STRIP = RSE::PRIMITIVE_LINE_STRIP,
		PRIMITIVE_TRIANGLES = RSE::PRIMITIVE_TRIANGLES,
		PRIMITIVE_TRIANGLE_STRIP = RSE::PRIMITIVE_TRIANGLE_STRIP,
		PRIMITIVE_MAX = RSE::PRIMITIVE_MAX,
	};

	enum
	{
		NO_INDEX_ARRAY = RSE::NO_INDEX_ARRAY,
		ARRAY_WEIGHTS_SIZE = RSE::ARRAY_WEIGHTS_SIZE
	};

	enum BlendShapeMode
	{
		BLEND_SHAPE_MODE_NORMALIZED = RSE::BLEND_SHAPE_MODE_NORMALIZED,
		BLEND_SHAPE_MODE_RELATIVE = RSE::BLEND_SHAPE_MODE_RELATIVE,
	};

	enum ArrayType
	{
		ARRAY_VERTEX = RSE::ARRAY_VERTEX,
		ARRAY_NORMAL = RSE::ARRAY_NORMAL,
		ARRAY_TANGENT = RSE::ARRAY_TANGENT,
		ARRAY_COLOR = RSE::ARRAY_COLOR,
		ARRAY_TEX_UV = RSE::ARRAY_TEX_UV,
		ARRAY_TEX_UV2 = RSE::ARRAY_TEX_UV2,
		ARRAY_CUSTOM0 = RSE::ARRAY_CUSTOM0,
		ARRAY_CUSTOM1 = RSE::ARRAY_CUSTOM1,
		ARRAY_CUSTOM2 = RSE::ARRAY_CUSTOM2,
		ARRAY_CUSTOM3 = RSE::ARRAY_CUSTOM3,
		ARRAY_BONES = RSE::ARRAY_BONES,
		ARRAY_WEIGHTS = RSE::ARRAY_WEIGHTS,
		ARRAY_INDEX = RSE::ARRAY_INDEX,
		ARRAY_MAX = RSE::ARRAY_MAX
	};

	enum ArrayCustomFormat
	{
		ARRAY_CUSTOM_RGBA8_UNORM = RSE::ARRAY_CUSTOM_RGBA8_UNORM,
		ARRAY_CUSTOM_RGBA8_SNORM = RSE::ARRAY_CUSTOM_RGBA8_SNORM,
		ARRAY_CUSTOM_RG_HALF = RSE::ARRAY_CUSTOM_RG_HALF,
		ARRAY_CUSTOM_RGBA_HALF = RSE::ARRAY_CUSTOM_RGBA_HALF,
		ARRAY_CUSTOM_R_FLOAT = RSE::ARRAY_CUSTOM_R_FLOAT,
		ARRAY_CUSTOM_RG_FLOAT = RSE::ARRAY_CUSTOM_RG_FLOAT,
		ARRAY_CUSTOM_RGB_FLOAT = RSE::ARRAY_CUSTOM_RGB_FLOAT,
		ARRAY_CUSTOM_RGBA_FLOAT = RSE::ARRAY_CUSTOM_RGBA_FLOAT,
		ARRAY_CUSTOM_MAX = RSE::ARRAY_CUSTOM_MAX
	};

	enum ArrayFormat : uint64_t
	{
		ARRAY_FORMAT_VERTEX = RSE::ARRAY_FORMAT_VERTEX,
		ARRAY_FORMAT_NORMAL = RSE::ARRAY_FORMAT_NORMAL,
		ARRAY_FORMAT_TANGENT = RSE::ARRAY_FORMAT_TANGENT,
		ARRAY_FORMAT_COLOR = RSE::ARRAY_FORMAT_COLOR,
		ARRAY_FORMAT_TEX_UV = RSE::ARRAY_FORMAT_TEX_UV,
		ARRAY_FORMAT_TEX_UV2 = RSE::ARRAY_FORMAT_TEX_UV2,
		ARRAY_FORMAT_CUSTOM0 = RSE::ARRAY_FORMAT_CUSTOM0,
		ARRAY_FORMAT_CUSTOM1 = RSE::ARRAY_FORMAT_CUSTOM1,
		ARRAY_FORMAT_CUSTOM2 = RSE::ARRAY_FORMAT_CUSTOM2,
		ARRAY_FORMAT_CUSTOM3 = RSE::ARRAY_FORMAT_CUSTOM3,
		ARRAY_FORMAT_BONES = RSE::ARRAY_FORMAT_BONES,
		ARRAY_FORMAT_WEIGHTS = RSE::ARRAY_FORMAT_WEIGHTS,
		ARRAY_FORMAT_INDEX = RSE::ARRAY_FORMAT_INDEX,

		ARRAY_FORMAT_BLEND_SHAPE_MASK = RSE::ARRAY_FORMAT_BLEND_SHAPE_MASK,

		ARRAY_FORMAT_CUSTOM_BASE = RSE::ARRAY_FORMAT_CUSTOM_BASE,
		ARRAY_FORMAT_CUSTOM_BITS = RSE::ARRAY_FORMAT_CUSTOM_BITS,
		ARRAY_FORMAT_CUSTOM0_SHIFT = RSE::ARRAY_FORMAT_CUSTOM0_SHIFT,
		ARRAY_FORMAT_CUSTOM1_SHIFT = RSE::ARRAY_FORMAT_CUSTOM1_SHIFT,
		ARRAY_FORMAT_CUSTOM2_SHIFT = RSE::ARRAY_FORMAT_CUSTOM2_SHIFT,
		ARRAY_FORMAT_CUSTOM3_SHIFT = RSE::ARRAY_FORMAT_CUSTOM3_SHIFT,

		ARRAY_FORMAT_CUSTOM_MASK = RSE::ARRAY_FORMAT_CUSTOM_MASK,
		ARRAY_COMPRESS_FLAGS_BASE = RSE::ARRAY_COMPRESS_FLAGS_BASE,

		ARRAY_FLAG_USE_2D_VERTICES = RSE::ARRAY_FLAG_USE_2D_VERTICES,
		ARRAY_FLAG_USE_DYNAMIC_UPDATE = RSE::ARRAY_FLAG_USE_DYNAMIC_UPDATE,
		ARRAY_FLAG_USE_8_BONE_WEIGHTS = RSE::ARRAY_FLAG_USE_8_BONE_WEIGHTS,

		ARRAY_FLAG_USES_EMPTY_VERTEX_ARRAY = RSE::ARRAY_FLAG_USES_EMPTY_VERTEX_ARRAY,
		ARRAY_FLAG_COMPRESS_ATTRIBUTES = RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES,
		ARRAY_FLAG_USE_STORAGE_BUFFER = RSE::ARRAY_FLAG_USE_STORAGE_BUFFER,

		ARRAY_FLAG_FORMAT_VERSION_BASE = RSE::ARRAY_FLAG_FORMAT_VERSION_BASE,
		ARRAY_FLAG_FORMAT_VERSION_SHIFT = RSE::ARRAY_FLAG_FORMAT_VERSION_SHIFT,
		ARRAY_FLAG_FORMAT_VERSION_1 = RSE::ARRAY_FLAG_FORMAT_VERSION_1,
		ARRAY_FLAG_FORMAT_VERSION_2 = (uint64_t)RSE::ARRAY_FLAG_FORMAT_VERSION_2,
		ARRAY_FLAG_FORMAT_CURRENT_VERSION = (uint64_t)RSE::ARRAY_FLAG_FORMAT_CURRENT_VERSION,
		ARRAY_FLAG_FORMAT_VERSION_MASK = RSE::ARRAY_FLAG_FORMAT_VERSION_MASK,
	};

	enum MeshType
	{
		MESH_BOX,
		MESH_CAPSULE,
		MESH_CYLINDER,
		MESH_PLANE,
		MESH_QUAD,
		MESH_PRISM,
		MESH_SPHERE,
		MESH_TORUS,
		MESH_POINT,
		MESH_TUBE_TRAIL,
		MESH_RIBBON_TRAIL,
		MESH_TEXT,
	};

	enum Orientation
	{
		FACE_X,
		FACE_Y,
		FACE_Z,
	};

	enum RibbonShape
	{
		SHAPE_FLAT,
		SHAPE_CROSS,
	};

	// Multi-surface vertex-array mesh state (KIND_ARRAY).
	struct ArrayData
	{
		struct Surface
		{
			uint64_t format = 0;
			int array_length = 0;
			int index_array_length = 0;
			PrimitiveType primitive = PRIMITIVE_TRIANGLES;
			String name;
			AABB aabb;
			Ref<Material> material;
			bool is_2d = false;
		};

		Ref<Mesh> shadow_mesh;
		Vector<Surface> surfaces;
		mutable RID mesh;
		AABB aabb;
		BlendShapeMode blend_shape_mode = BLEND_SHAPE_MODE_RELATIVE;
		Vector<String> blend_shapes;
		AABB custom_aabb;
		bool surface_index_0 = false;
	};

	// Lightweight placeholder mesh state (KIND_PLACEHOLDER).
	struct PlaceholderData
	{
		RID rid;
		AABB aabb;
	};

	// Immediate-mode dynamic geometry mesh state (KIND_IMMEDIATE).
	struct ImmediateData
	{
		struct Surface
		{
			PrimitiveType primitive = PRIMITIVE_POINTS;
			Ref<Material> material;
			bool vertex_2d = false;
			int array_len = 0;
			uint64_t format = 0;
			AABB aabb;
		};

		RID mesh;
		bool uses_colors = false;
		bool uses_normals = false;
		bool uses_tangents = false;
		bool uses_uvs = false;
		bool uses_uv2s = false;

		Color current_color;
		Vector3 current_normal;
		Plane current_tangent;
		Vector2 current_uv;
		Vector2 current_uv2;

		LocalVector<Color> colors;
		LocalVector<Vector3> normals;
		LocalVector<Plane> tangents;
		LocalVector<Vector2> uvs;
		LocalVector<Vector2> uv2s;
		LocalVector<Vector3> vertices;

		LocalVector<Surface> surfaces;
		bool surface_active = false;
		Surface active_surface_data;

		Vector<uint8_t> surface_vertex_create_cache;
		Vector<uint8_t> surface_attribute_create_cache;
	};

	// 3D extruded text state for KIND_PRIMITIVE (MESH_TEXT).
	struct TextMeshState
	{
		RID text_rid;
		Vector<RID> lines_rid;
		String text;
		String xl_text;
		int font_size = 16;
		Ref<Font> font_override;
		TextServer::AutowrapMode autowrap_mode = TextServer::AUTOWRAP_OFF;
		uint32_t jst_flags = TextServer::JUSTIFICATION_WORD_BOUND |
							 TextServer::JUSTIFICATION_KASHIDA |
							 TextServer::JUSTIFICATION_SKIP_LAST_LINE |
							 TextServer::JUSTIFICATION_DO_NOT_SKIP_SINGLE_LINE;
		float width = 500.0f;
		float line_spacing = 0.0f;
		Point2 lbl_offset;
		HorizontalAlignment horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER;
		VerticalAlignment vertical_alignment = VERTICAL_ALIGNMENT_CENTER;
		bool uppercase = false;
		String language;
		TextServer::Direction direction = TextServer::DIRECTION_AUTO;
		TextServer::StructuredTextParser st_parser = TextServer::STRUCTURED_TEXT_DEFAULT;
		real_t depth = 0.05;
		real_t pixel_size = 0.01;
		real_t curve_step = 0.5;
		bool dirty_lines = true;
		bool dirty_text = true;
		bool dirty_font = true;
		bool dirty_cache = true;
	};

	// Parameterized procedural primitive mesh state (KIND_PRIMITIVE).
	struct PrimitiveData
	{
		MeshType mesh_type = MESH_BOX;
		RID mesh;
		mutable AABB aabb;
		AABB custom_aabb;
		mutable int array_len = 0;
		mutable int index_array_len = 0;
		Ref<Material> material;
		bool flip_faces = false;
		bool add_uv2 = false;
		float uv2_padding = 2.0f;
		mutable bool pending_request = true;
		PrimitiveType primitive_type = PRIMITIVE_TRIANGLES;
		float texel_size = 0.2f;

		Vector3 box_prism_size = Vector3(1.0f, 1.0f, 1.0f);
		float box_prism_left_to_right = 0.5f;
		int box_prism_subdivide_w = 0;
		int box_prism_subdivide_h = 0;
		int box_prism_subdivide_d = 0;
		Size2 plane_size = Size2(2.0f, 2.0f);
		Vector3 plane_center_offset;
		Orientation plane_orientation = FACE_Y;
		float radial_radius = 0.5f;
		float radial_top_radius = 0.5f;
		float radial_bottom_radius = 0.5f;
		float radial_inner_radius = 0.5f;
		float radial_outer_radius = 1.0f;
		float radial_height = 2.0f;
		int radial_radial_segments = 64;
		int radial_rings = 8;
		int radial_ring_segments = 32;
		bool radial_cap_top = true;
		bool radial_cap_bottom = true;
		bool radial_is_hemisphere = false;
		float trail_ribbon_size = 1.0f;
		int trail_radial_steps = 8;
		int trail_sections = 5;
		float trail_section_length = 0.2f;
		int trail_section_rings = 3;
		int trail_section_segments = 3;
		RibbonShape trail_ribbon_shape = SHAPE_CROSS;
		Ref<Curve> trail_curve;
		TextMeshState* text_state = nullptr;
	};

private:
	Kind kind = KIND_ARRAY;
	ArrayData* array_data = nullptr;
	PlaceholderData* placeholder_data = nullptr;
	ImmediateData* imm_data = nullptr;
	PrimitiveData* prim_data = nullptr;

	mutable Ref<TriangleMesh> triangle_mesh;				   // cached
	mutable Vector<Ref<TriangleMesh>> surface_triangle_meshes; // cached
	mutable Vector<Vector3> debug_lines;
	Size2i lightmap_size_hint;

	Vector<Vector3> _get_faces() const;

	// KIND_ARRAY helpers
	PackedStringArray _get_blend_shape_names() const;
	void _set_blend_shape_names(const PackedStringArray& p_names);
	_FORCE_INLINE_ void _create_if_empty() const;
	void _recompute_aabb();

	// KIND_PRIMITIVE helpers
	void _apply_mesh_type_defaults(MeshType p_type);
	TextMeshState& _ensure_text_state();
	const TextMeshState& _get_text_state() const;
	Vector2 get_uv2_scale(Vector2 p_margin_scale = Vector2(1.0f, 1.0f)) const;
	float get_lightmap_texel_size() const;
	void _update_primitive() const;
	void _update_lightmap_size();
	void _on_settings_changed();
	void _curve_changed();
	void _font_changed();

public:
	Kind get_mesh_kind() const { return kind; }

	RID get_rid() const override;
	void reset_state() override;
	void reload_from_file() override;

	int get_surface_count() const;
	int surface_get_array_len(int p_idx) const;
	int surface_get_array_index_len(int p_idx) const;
	uint64_t surface_get_format(int p_idx) const;
	PrimitiveType surface_get_primitive_type(int p_idx) const;
	void surface_set_material(int p_idx, const Ref<Material>& p_material);
	Ref<Material> surface_get_material(int p_idx) const;
	int get_blend_shape_count() const;
	String get_blend_shape_name(int p_index) const;
	void set_blend_shape_name(int p_index, const String& p_name);
	AABB get_aabb() const;

	Vector<Face3> get_faces() const;
	Vector<Face3> get_surface_faces(int p_surface) const;
	Ref<TriangleMesh> generate_triangle_mesh() const;
	Ref<TriangleMesh> generate_surface_triangle_mesh(int p_surface) const;
	void generate_debug_mesh_lines(Vector<Vector3>& r_lines);
	void generate_debug_mesh_indices(Vector<Vector3>& r_points);

	Ref<Mesh> create_outline(float p_margin) const;

	void set_lightmap_size_hint(const Size2i& p_size);
	Size2i get_lightmap_size_hint() const;
	void clear_cache() const;

#ifndef PHYSICS_3D_DISABLED
	typedef Vector<Vector<Vector3>> (*ConvexDecompositionFunc)(const real_t* p_vertices,
		int p_vertex_count, const uint32_t* p_triangles, int p_triangle_count,
		const Ref<MeshConvexDecompositionSettings>& p_settings,
		Vector<Vector<uint32_t>>* r_convex_indices);

	static ConvexDecompositionFunc convex_decomposition_function;

	Vector<Ref<Shape3D>> convex_decompose(
		const Ref<MeshConvexDecompositionSettings>& p_settings) const;
	Ref<Shape3D> create_convex_shape(bool p_clean = true, bool p_simplify = false) const;
	Ref<Shape3D> create_trimesh_shape() const;
#endif // PHYSICS_3D_DISABLED

	int get_builtin_bind_pose_count() const;
	Transform3D get_builtin_bind_pose(int p_index) const;
	Ref<Resource> create_placeholder() const;

	// Shared KIND_ARRAY & KIND_IMMEDIATE API
	void clear_surfaces();

	// Shared KIND_ARRAY & KIND_PRIMITIVE API
	void set_custom_aabb(const AABB& p_custom);
	AABB get_custom_aabb() const;

	// KIND_ARRAY API
	void add_surface(uint64_t p_format, PrimitiveType p_primitive,
		const Vector<uint8_t>& p_array, const Vector<uint8_t>& p_attribute_array,
		const Vector<uint8_t>& p_skin_array, int p_vertex_count,
		const Vector<uint8_t>& p_index_array, int p_index_count, const AABB& p_aabb,
		const Vector<uint8_t>& p_blend_shape_data = Vector<uint8_t>(),
		const Vector<AABB>& p_bone_aabbs = Vector<AABB>(),
		const Vector<RenderingServerTypes::SurfaceData::LOD>& p_lods =
			Vector<RenderingServerTypes::SurfaceData::LOD>(),
		const Vector4 p_uv_scale = Vector4());

	void add_blend_shape(const String& p_name);
	void clear_blend_shapes();
	void set_blend_shape_mode(BlendShapeMode p_mode);
	BlendShapeMode get_blend_shape_mode() const;

	void surface_update_vertex_region(int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	void surface_update_attribute_region(
		int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	void surface_update_skin_region(int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	void surface_remove(int p_surface);
	void surface_set_custom_aabb(int p_idx, const AABB& p_aabb);
	int surface_find_by_name(const String& p_name) const;
	void surface_set_name(int p_idx, const String& p_name);
	String surface_get_name(int p_idx) const;

	void regen_normal_maps();
	Error lightmap_unwrap(
		const Transform3D& p_base_transform = Transform3D(), float p_texel_size = 0.05);
	Error lightmap_unwrap_cached(const Transform3D& p_base_transform, float p_texel_size,
		const Vector<uint8_t>& p_src_cache, Vector<uint8_t>& r_dst_cache,
		bool p_generate_cache = true);

	void set_shadow_mesh(const Ref<Mesh>& p_mesh);
	Ref<Mesh> get_shadow_mesh() const;

	// KIND_PLACEHOLDER API
	void set_aabb(const AABB& p_aabb);

	// KIND_IMMEDIATE API
	void surface_begin(
		PrimitiveType p_primitive, const Ref<Material>& p_material = Ref<Material>());
	void surface_set_color(const Color& p_color);
	void surface_set_normal(const Vector3& p_normal);
	void surface_set_tangent(const Plane& p_tangent);
	void surface_set_uv(const Vector2& p_uv);
	void surface_set_uv2(const Vector2& p_uv2);
	void surface_add_vertex(const Vector3& p_vertex);
	void surface_add_vertex_2d(const Vector2& p_vertex);
	void surface_end();

	// KIND_PRIMITIVE API
	void set_mesh_type(MeshType p_type);
	MeshType get_mesh_type() const { return prim_data ? prim_data->mesh_type : MESH_BOX; }

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;
	void set_flip_faces(bool p_enable);
	bool get_flip_faces() const;
	void set_add_uv2(bool p_enable);
	bool get_add_uv2() const { return prim_data ? prim_data->add_uv2 : false; }
	void set_uv2_padding(float p_padding);
	float get_uv2_padding() const { return prim_data ? prim_data->uv2_padding : 2.0f; }
	void request_update();

	void set_size(const Vector3& p_size);
	Vector3 get_size() const;
	void set_plane_size(const Size2& p_size);
	Size2 get_plane_size() const;
	void set_size(const Size2& p_size) { set_plane_size(p_size); }
	void set_subdivide_width(int p_divisions);
	int get_subdivide_width() const;
	void set_subdivide_height(int p_divisions);
	int get_subdivide_height() const;
	void set_subdivide_depth(int p_divisions);
	int get_subdivide_depth() const;
	void set_center_offset(const Vector3& p_offset);
	Vector3 get_center_offset() const;
	void set_orientation(Orientation p_orientation);
	Orientation get_orientation() const;
	void set_left_to_right(float p_left_to_right);
	float get_left_to_right() const;

	void set_radius(float p_radius);
	float get_radius() const;
	void set_top_radius(float p_radius);
	float get_top_radius() const;
	void set_bottom_radius(float p_radius);
	float get_bottom_radius() const;
	void set_inner_radius(float p_inner_radius);
	float get_inner_radius() const;
	void set_outer_radius(float p_outer_radius);
	float get_outer_radius() const;
	void set_height(float p_height);
	float get_height() const;
	void set_radial_segments(int p_segments);
	int get_radial_segments() const;
	void set_rings(int p_rings);
	int get_rings() const;
	void set_ring_segments(int p_ring_segments);
	int get_ring_segments() const;
	void set_cap_top(bool p_cap_top);
	bool is_cap_top() const;
	void set_cap_bottom(bool p_cap_bottom);
	bool is_cap_bottom() const;
	void set_is_hemisphere(bool p_is_hemisphere);
	bool get_is_hemisphere() const;

	void set_radial_steps(int p_radial_steps);
	int get_radial_steps() const;
	void set_sections(int p_sections);
	int get_sections() const;
	void set_section_length(float p_section_length);
	float get_section_length() const;
	void set_section_rings(int p_section_rings);
	int get_section_rings() const;
	void set_section_segments(int p_section_segments);
	int get_section_segments() const;
	void set_ribbon_size(float p_size);
	float get_ribbon_size() const;
	void set_ribbon_shape(RibbonShape p_shape);
	RibbonShape get_ribbon_shape() const;
	void set_shape(RibbonShape p_shape) { set_ribbon_shape(p_shape); }
	RibbonShape get_shape() const { return get_ribbon_shape(); }
	void set_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_curve() const;

	void set_horizontal_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_horizontal_alignment() const;
	void set_vertical_alignment(VerticalAlignment p_alignment);
	VerticalAlignment get_vertical_alignment() const;
	void set_text(const String& p_string);
	String get_text() const;
	void set_font(const Ref<Font>& p_font);
	Ref<Font> get_font() const;
	Ref<Font> _get_font_or_default() const;
	void set_font_size(int p_size);
	int get_font_size() const;
	void set_line_spacing(float p_line_spacing);
	float get_line_spacing() const;
	void set_autowrap_mode(TextServer::AutowrapMode p_mode);
	TextServer::AutowrapMode get_autowrap_mode() const;
	void set_justification_flags(uint32_t p_flags);
	uint32_t get_justification_flags() const;
	void set_text_direction(TextServer::Direction p_text_direction);
	TextServer::Direction get_text_direction() const;
	void set_language(const String& p_language);
	String get_language() const;
	void set_structured_text_bidi_override(TextServer::StructuredTextParser p_parser);
	TextServer::StructuredTextParser get_structured_text_bidi_override() const;
	void set_uppercase(bool p_uppercase);
	bool is_uppercase() const;
	void set_width(real_t p_width);
	real_t get_width() const;
	void set_depth(real_t p_depth);
	real_t get_depth() const;
	void set_curve_step(real_t p_step);
	real_t get_curve_step() const;
	void set_pixel_size(real_t p_amount);
	real_t get_pixel_size() const;
	void set_offset(const Point2& p_offset);
	Point2 get_offset() const;

	Mesh(Kind p_kind = KIND_ARRAY);
	Mesh(MeshType p_primitive_type);
	~Mesh();
};

using ArrayMesh = Mesh;
using PlaceholderMesh = Mesh;
using ImmediateMesh = Mesh;
using PrimitiveMesh = Mesh;

class SurfaceTool
{
	VOLTAIRE_REFCOUNT_BODY(SurfaceTool)
private:
	static const uint32_t custom_mask[RSE::ARRAY_CUSTOM_COUNT];
	static const uint32_t custom_shift[RSE::ARRAY_CUSTOM_COUNT];

public:
	struct TangentVertex
	{
		float position[3];
		float normal[3];
		float uv[2];
	};
	struct Vertex
	{
		// Trivial data for which the hash is computed using hash_buffer.
		// ----------------------------------------------------------------
		uint32_t smooth_group = 0; // Must be first.

		Color color;
		Vector3 normal;
		Vector4 tangent; // xyz tangent, w orientation.
		Vector2 uv;
		Vector2 uv2;
		Color custom[RSE::ARRAY_CUSTOM_COUNT];

		Vector3 vertex; // Must be last.
		// ----------------------------------------------------------------

		Vector<int> bones;
		Vector<float> weights;

		bool operator==(const Vertex& p_vertex) const;
		uint32_t hash() const;
	};

	enum CustomFormat
	{
		CUSTOM_RGBA8_UNORM = RSE::ARRAY_CUSTOM_RGBA8_UNORM,
		CUSTOM_RGBA8_SNORM = RSE::ARRAY_CUSTOM_RGBA8_SNORM,
		CUSTOM_RG_HALF = RSE::ARRAY_CUSTOM_RG_HALF,
		CUSTOM_RGBA_HALF = RSE::ARRAY_CUSTOM_RGBA_HALF,
		CUSTOM_R_FLOAT = RSE::ARRAY_CUSTOM_R_FLOAT,
		CUSTOM_RG_FLOAT = RSE::ARRAY_CUSTOM_RG_FLOAT,
		CUSTOM_RGB_FLOAT = RSE::ARRAY_CUSTOM_RGB_FLOAT,
		CUSTOM_RGBA_FLOAT = RSE::ARRAY_CUSTOM_RGBA_FLOAT,
		CUSTOM_MAX = RSE::ARRAY_CUSTOM_MAX
	};

	enum SkinWeightCount
	{
		SKIN_4_WEIGHTS,
		SKIN_8_WEIGHTS
	};

	enum
	{
		/* Do not move vertices that are located on the topological border (vertices on triangle
		   edges that don't have a paired triangle). Useful for simplifying portions of the larger
		   mesh. */
		SIMPLIFY_LOCK_BORDER = 1 << 0, // From meshopt_SimplifyLockBorder
		/* Improve simplification performance assuming input indices are a sparse subset of the
		   mesh. Note that error becomes relative to subset extents. */
		SIMPLIFY_SPARSE = 1 << 1, // From meshopt_SimplifySparse
		/* Treat error limit and resulting error as absolute instead of relative to mesh extents. */
		SIMPLIFY_ERROR_ABSOLUTE = 1 << 2, // From meshopt_SimplifyErrorAbsolute
		/* Remove disconnected parts of the mesh during simplification incrementally, regardless of
		   the topological restrictions inside components. */
		SIMPLIFY_PRUNE = 1 << 3, // From meshopt_SimplifyPrune
		/* Produce more regular triangle sizes and shapes during simplification, at some cost to
		   geometric quality. */
		SIMPLIFY_REGULARIZE = 1 << 4, // From meshopt_SimplifyRegularize
		/* Allow collapses across attribute discontinuities, except for vertices that are tagged
		   with 0x02 in vertex_lock. */
		SIMPLIFY_PERMISSIVE = 1 << 5, // From meshopt_SimplifyPermissive
		/* Produce tangents compatible with MikkTSpace (same weighting and fallbacks) at the cost of
		   reduced quality. Not recommended unless normal maps are baked. */
		TANGENT_COMPATIBLE = 1 << 0, // From meshopt_TangentCompatible
	};

	typedef void (*OptimizeVertexCacheFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, size_t vertex_count);
	static OptimizeVertexCacheFunc optimize_vertex_cache_func;
	typedef size_t (*OptimizeVertexFetchRemapFunc)(unsigned int* destination,
		const unsigned int* indices, size_t index_count, size_t vertex_count);
	static OptimizeVertexFetchRemapFunc optimize_vertex_fetch_remap_func;
	typedef size_t (*SimplifyFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const float* vertex_positions, size_t vertex_count,
		size_t vertex_positions_stride, size_t target_index_count, float target_error,
		unsigned int options, float* r_error);
	static SimplifyFunc simplify_func;
	typedef size_t (*SimplifyWithAttribFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const float* vertex_data, size_t vertex_count, size_t vertex_stride,
		const float* attributes, size_t attribute_stride, const float* attribute_weights,
		size_t attribute_count, const unsigned char* vertex_lock, size_t target_index_count,
		float target_error, unsigned int options, float* result_error);
	static SimplifyWithAttribFunc simplify_with_attrib_func;
	typedef float (*SimplifyScaleFunc)(
		const float* vertex_positions, size_t vertex_count, size_t vertex_positions_stride);
	static SimplifyScaleFunc simplify_scale_func;
	typedef size_t (*GenerateRemapFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const void* vertices, size_t vertex_count, size_t vertex_size);
	static GenerateRemapFunc generate_remap_func;
	typedef void (*RemapVertexFunc)(void* destination, const void* vertices, size_t vertex_count,
		size_t vertex_size, const unsigned int* remap);
	static RemapVertexFunc remap_vertex_func;
	typedef void (*RemapIndexFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const unsigned int* remap);
	static RemapIndexFunc remap_index_func;
	typedef void (*GenerateTangentsFunc)(float* result, const unsigned int* indices,
		size_t index_count, const float* vertex_positions, size_t vertex_count,
		size_t vertex_positions_stride, const float* vertex_normals, size_t vertex_normals_stride,
		const float* vertex_uvs, size_t vertex_uvs_stride, unsigned int options);
	static GenerateTangentsFunc generate_tangents_func;
	static void strip_mesh_arrays(PackedVector3Array& r_vertices, PackedInt32Array& r_indices);

private:
	using SmoothGroupVertex = Pair<Vector3, uint32_t>;

	bool begun = false;
	bool first = false;
	Mesh::PrimitiveType primitive = Mesh::PRIMITIVE_LINES;
	uint64_t format = 0;
	Ref<Material> material;
	// arrays
	LocalVector<Vertex> vertex_array;
	LocalVector<int> index_array;

	// memory
	Color last_color;
	Vector3 last_normal;
	Vector2 last_uv;
	Vector2 last_uv2;
	Vector<int> last_bones;
	Vector<float> last_weights;
	Vector4 last_tangent;
	uint32_t last_smooth_group = 0;

	SkinWeightCount skin_weights = SKIN_4_WEIGHTS;

	Color last_custom[RSE::ARRAY_CUSTOM_COUNT];

	CustomFormat last_custom_format[RSE::ARRAY_CUSTOM_COUNT];

	void _create_list(const Ref<Mesh>& p_existing, int p_surface, LocalVector<Vertex>* r_vertex,
		LocalVector<int>* r_index, uint64_t& lformat);

	void _generate_tangents_bind();

protected:

public:
	void set_skin_weight_count(SkinWeightCount p_weights);
	SkinWeightCount get_skin_weight_count() const;

	void set_custom_format(int p_channel_index, CustomFormat p_format);
	CustomFormat get_custom_format(int p_channel_index) const;

	Mesh::PrimitiveType get_primitive_type() const;

	void begin(Mesh::PrimitiveType p_primitive);

	void set_color(Color p_color);
	void set_normal(const Vector3& p_normal);
	void set_tangent(const Plane& p_tangent);
	void set_uv(const Vector2& p_uv);
	void set_uv2(const Vector2& p_uv2);
	void set_custom(int p_channel_index, const Color& p_custom);
	void set_bones(const Vector<int>& p_bones);
	void set_weights(const Vector<float>& p_weights);
	void set_smooth_group(uint32_t p_group);

	void add_vertex(const Vector3& p_vertex);

	void add_triangle_fan(const Vector<Vector3>& p_vertices,
		const Vector<Vector2>& p_uvs = Vector<Vector2>(),
		const Vector<Color>& p_colors = Vector<Color>(),
		const Vector<Vector2>& p_uv2s = Vector<Vector2>(),
		const Vector<Vector3>& p_normals = Vector<Vector3>(),
		const Vector<Plane>& p_tangents = Vector<Plane>());

	void add_index(int p_index);

	void index();
	void deindex();
	void generate_normals(bool p_flip = false);
	void generate_tangents(bool p_split = false);

	void optimize_indices_for_cache();
	AABB get_aabb() const;
	Vector<int> generate_lod(float p_threshold, int p_target_index_count = 3);

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	void clear();

	LocalVector<Vertex>& get_vertex_array() { return vertex_array; }

	void create_from(const Ref<Mesh>& p_existing, int p_surface);
	void create_from_blend_shape(
		const Ref<Mesh>& p_existing, int p_surface, const String& p_blend_shape_name);
	void append_from(const Ref<Mesh>& p_existing, int p_surface, const Transform3D& p_xform);
	Ref<ArrayMesh> commit(
		const Ref<ArrayMesh>& p_existing = Ref<ArrayMesh>(), uint64_t p_compress_flags = 0);

	SurfaceTool();
};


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

	void _call_render_callback(int p_effect_callback_type, const void* p_render_data);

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



class NavigationMesh : public Resource
{
	RWLock rwlock;

	Vector<Vector3> vertices;
	Vector<Vector<int>> polygons;
	Ref<ArrayMesh> debug_mesh;

protected:

public:
	enum SamplePartitionType
	{
		SAMPLE_PARTITION_WATERSHED = 0,
		SAMPLE_PARTITION_MONOTONE,
		SAMPLE_PARTITION_LAYERS,
		SAMPLE_PARTITION_MAX
	};

	enum ParsedGeometryType
	{
		PARSED_GEOMETRY_MESH_INSTANCES = 0,
		PARSED_GEOMETRY_STATIC_COLLIDERS,
		PARSED_GEOMETRY_BOTH,
		PARSED_GEOMETRY_MAX
	};

	enum SourceGeometryMode
	{
		SOURCE_GEOMETRY_ROOT_NODE_CHILDREN = 0,
		SOURCE_GEOMETRY_GROUPS_WITH_CHILDREN,
		SOURCE_GEOMETRY_GROUPS_EXPLICIT,
		SOURCE_GEOMETRY_MAX
	};

protected:
	float cell_size = 0.25f;
	float cell_height = 0.25f;
	float border_size = 0.0f;
	float agent_height = 1.5f;
	float agent_radius = 0.5f;
	float agent_max_climb = 0.25f;
	float agent_max_slope = 45.0f;
	float region_min_size = 2.0f;
	float region_merge_size = 20.0f;
	float edge_max_length = 0.0f;
	float edge_max_error = 1.3f;
	float vertices_per_polygon = 6.0f;
	float detail_sample_distance = 6.0f;
	float detail_sample_max_error = 1.0f;

	SamplePartitionType partition_type = SAMPLE_PARTITION_WATERSHED;
	ParsedGeometryType parsed_geometry_type = PARSED_GEOMETRY_BOTH;
	uint32_t collision_mask = 0xFFFFFFFF;

	SourceGeometryMode source_geometry_mode = SOURCE_GEOMETRY_ROOT_NODE_CHILDREN;
	String source_group_name = "navigation_mesh_source_group";

	bool filter_low_hanging_obstacles = false;
	bool filter_ledge_spans = false;
	bool filter_walkable_low_height_spans = false;
	AABB filter_baking_aabb;
	Vector3 filter_baking_aabb_offset;

public:
	NavigationMesh();

	// Recast settings
	void set_sample_partition_type(SamplePartitionType p_value);
	SamplePartitionType get_sample_partition_type() const;

	void set_parsed_geometry_type(ParsedGeometryType p_value);
	ParsedGeometryType get_parsed_geometry_type() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_source_geometry_mode(SourceGeometryMode p_geometry_mode);
	SourceGeometryMode get_source_geometry_mode() const;

	void set_source_group_name(const String& p_group_name);
	String get_source_group_name() const;

	void set_cell_size(float p_value);
	float get_cell_size() const;

	void set_cell_height(float p_value);
	float get_cell_height() const;

	void set_border_size(float p_value);
	float get_border_size() const;

	void set_agent_height(float p_value);
	float get_agent_height() const;

	void set_agent_radius(float p_value);
	float get_agent_radius();

	void set_agent_max_climb(float p_value);
	float get_agent_max_climb() const;

	void set_agent_max_slope(float p_value);
	float get_agent_max_slope() const;

	void set_region_min_size(float p_value);
	float get_region_min_size() const;

	void set_region_merge_size(float p_value);
	float get_region_merge_size() const;

	void set_edge_max_length(float p_value);
	float get_edge_max_length() const;

	void set_edge_max_error(float p_value);
	float get_edge_max_error() const;

	void set_vertices_per_polygon(float p_value);
	float get_vertices_per_polygon() const;

	void set_detail_sample_distance(float p_value);
	float get_detail_sample_distance() const;

	void set_detail_sample_max_error(float p_value);
	float get_detail_sample_max_error() const;

	void set_filter_low_hanging_obstacles(bool p_value);
	bool get_filter_low_hanging_obstacles() const;

	void set_filter_ledge_spans(bool p_value);
	bool get_filter_ledge_spans() const;

	void set_filter_walkable_low_height_spans(bool p_value);
	bool get_filter_walkable_low_height_spans() const;

	void set_filter_baking_aabb(const AABB& p_aabb);
	AABB get_filter_baking_aabb() const;

	void set_filter_baking_aabb_offset(const Vector3& p_aabb_offset);
	Vector3 get_filter_baking_aabb_offset() const;

	void create_from_mesh(const Ref<Mesh>& p_mesh);

	void set_vertices(const Vector<Vector3>& p_vertices);
	Vector<Vector3> get_vertices() const;

	void add_polygon(const Vector<int>& p_polygon);
	int get_polygon_count() const;
	Vector<int> get_polygon(int p_idx);
	void clear_polygons();
	void set_polygons(const Vector<Vector<int>>& p_polygons);
	Vector<Vector<int>> get_polygons() const;

	void clear();

	void set_data(const Vector<Vector3>& p_vertices, const Vector<Vector<int>>& p_polygons);
	void get_data(Vector<Vector3>& r_vertices, Vector<Vector<int>>& r_polygons);

#ifdef DEBUG_ENABLED
	Ref<ArrayMesh> get_debug_mesh();
#endif // DEBUG_ENABLED
};


#ifndef PHYSICS_3D_DISABLED

#endif // PHYSICS_3D_DISABLED

// The following classes are used by importers instead of ArrayMesh and MeshInstance3D
// so the data is not registered (hence, quality loss), importing happens faster and
// its easier to modify before saving

using BlendShape = Pair<uint32_t, uint32_t>;

class NavigationPolygon : public Resource
{
	RWLock rwlock;

	Vector<Vector2> vertices;
	Vector<Vector<int>> polygons;
	Vector<Vector<Vector2>> outlines;

	mutable Rect2 item_rect;
	mutable bool rect_cache_dirty = true;

	Mutex navigation_mesh_generation;
	// Navigation mesh
	Ref<NavigationMesh> navigation_mesh;

	real_t cell_size = 1.0f;
	real_t border_size = 0.0f;

	Rect2 baking_rect;
	Vector2 baking_rect_offset;

protected:

public:
	NavigationPolygon();

#ifdef DEBUG_ENABLED
	Rect2 _edit_get_rect() const;
	bool _edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const;
#endif // DEBUG_ENABLED

	enum SamplePartitionType
	{
		SAMPLE_PARTITION_CONVEX_PARTITION = 0,
		SAMPLE_PARTITION_TRIANGULATE,
		SAMPLE_PARTITION_MAX
	};

	enum ParsedGeometryType
	{
		PARSED_GEOMETRY_MESH_INSTANCES = 0,
		PARSED_GEOMETRY_STATIC_COLLIDERS,
		PARSED_GEOMETRY_BOTH,
		PARSED_GEOMETRY_MAX
	};

	enum SourceGeometryMode
	{
		SOURCE_GEOMETRY_ROOT_NODE_CHILDREN = 0,
		SOURCE_GEOMETRY_GROUPS_WITH_CHILDREN,
		SOURCE_GEOMETRY_GROUPS_EXPLICIT,
		SOURCE_GEOMETRY_MAX
	};

	real_t agent_radius = 10.0f;

	SamplePartitionType partition_type = SAMPLE_PARTITION_CONVEX_PARTITION;
	ParsedGeometryType parsed_geometry_type = PARSED_GEOMETRY_BOTH;
	uint32_t parsed_collision_mask = 0xFFFFFFFF;

	SourceGeometryMode source_geometry_mode = SOURCE_GEOMETRY_ROOT_NODE_CHILDREN;
	String source_geometry_group_name = "navigation_polygon_source_geometry_group";

	void set_vertices(const Vector<Vector2>& p_vertices);
	const Vector<Vector2>& get_vertices() const _LIFETIME_BOUND_;

	void add_polygon(const Vector<int>& p_polygon);
	int get_polygon_count() const;

	void add_outline(const Vector<Vector2>& p_outline);
	void add_outline_at_index(const Vector<Vector2>& p_outline, int p_index);
	void set_outline(int p_idx, const Vector<Vector2>& p_outline);
	Vector<Vector2> get_outline(int p_idx) const;
	void remove_outline(int p_idx);
	int get_outline_count() const;
	void set_outlines(const Vector<Vector<Vector2>>& p_outlines);
	Vector<Vector<Vector2>> get_outlines() const;

	void clear_outlines();
#ifndef DISABLE_DEPRECATED
	void make_polygons_from_outlines();
#endif // DISABLE_DEPRECATED

	void set_polygons(const Vector<Vector<int>>& p_polygons);
	Vector<Vector<int>> get_polygons() const;
	Vector<int> get_polygon(int p_idx);
	void clear_polygons();

	void set_sample_partition_type(SamplePartitionType p_value);
	SamplePartitionType get_sample_partition_type() const;

	void set_parsed_geometry_type(ParsedGeometryType p_geometry_type);
	ParsedGeometryType get_parsed_geometry_type() const;

	void set_parsed_collision_mask(uint32_t p_mask);
	uint32_t get_parsed_collision_mask() const;

	void set_parsed_collision_mask_value(int p_layer_number, bool p_value);
	bool get_parsed_collision_mask_value(int p_layer_number) const;

	void set_source_geometry_mode(SourceGeometryMode p_geometry_mode);
	SourceGeometryMode get_source_geometry_mode() const;

	void set_source_geometry_group_name(const String& p_group_name);
	String get_source_geometry_group_name() const;

	void set_agent_radius(real_t p_value);
	real_t get_agent_radius() const;

	Ref<NavigationMesh> get_navigation_mesh();

	void set_cell_size(real_t p_cell_size);
	real_t get_cell_size() const;

	void set_border_size(real_t p_value);
	real_t get_border_size() const;

	void set_baking_rect(const Rect2& p_rect);
	Rect2 get_baking_rect() const;

	void set_baking_rect_offset(const Vector2& p_rect_offset);
	Vector2 get_baking_rect_offset() const;

	void clear();

	void set_data(const Vector<Vector2>& p_vertices, const Vector<Vector<int>>& p_polygons);
	void set_data(const Vector<Vector2>& p_vertices, const Vector<Vector<int>>& p_polygons,
		const Vector<Vector<Vector2>>& p_outlines);
	void get_data(Vector<Vector2>& r_vertices, Vector<Vector<int>>& r_polygons);
	void get_data(Vector<Vector2>& r_vertices, Vector<Vector<int>>& r_polygons,
		Vector<Vector<Vector2>>& r_outlines);
};



class NavigationMeshSourceGeometryData3D : public Resource
{
	RWLock geometry_rwlock;

	Vector<float> vertices;
	Vector<int> indices;

	AABB bounds;
	bool bounds_dirty = true;

public:
	using ProjectedObstruction = NavigationMeshSourceGeometryData2D::ProjectedObstruction;

private:
	Vector<ProjectedObstruction> _projected_obstructions;

	void _add_vertex(const Vector3& p_vec3);
	void _add_mesh(const Ref<Mesh>& p_mesh, const Transform3D& p_xform);
	void _add_faces(const PackedVector3Array& p_faces, const Transform3D& p_xform);

public:

	// kept root node transform here on the geometry data
	// if we add this transform to all exposed functions we need to break comp on all functions
	// later when navmesh changes from global transform to relative to navregion but if it stays
	// here we can just remove it and change the internal functions only
	Transform3D root_node_transform;

	void set_vertices(const Vector<float>& p_vertices);
	const Vector<float>& get_vertices() const;

	void set_indices(const Vector<int>& p_indices);
	const Vector<int>& get_indices() const;

	void append_arrays(const Vector<float>& p_vertices, const Vector<int>& p_indices);

	bool has_data();
	void clear();
	void clear_projected_obstructions();

	void add_mesh(const Ref<Mesh>& p_mesh, const Transform3D& p_xform);
	void add_faces(const PackedVector3Array& p_faces, const Transform3D& p_xform);

	void merge(const Ref<NavigationMeshSourceGeometryData3D>& p_other_geometry);

	void add_projected_obstruction(
		const Vector<Vector3>& p_vertices, float p_elevation, float p_height, bool p_carve);
	Vector<ProjectedObstruction> _get_projected_obstructions() const;

	void set_data(const Vector<float>& p_vertices, const Vector<int>& p_indices,
		Vector<ProjectedObstruction>& p_projected_obstructions);
	void get_data(Vector<float>& r_vertices, Vector<int>& r_indices,
		Vector<ProjectedObstruction>& r_projected_obstructions);

	AABB get_bounds();

	~NavigationMeshSourceGeometryData3D() { clear(); }
};

class VideoStreamPlayback : public Resource
{
public:
	typedef int (*AudioMixCallback)(void* p_udata, const float* p_data, int p_frames);
	struct TheoraData;

private:
	TheoraData* data = nullptr;

protected:
	AudioMixCallback mix_callback = nullptr;
	void* mix_udata = nullptr;
	mutable int _channel_count = 0; // Used only to assist with bounds checking in mix_audio.

	int mix_audio(int num_frames, PackedFloat32Array buffer = {}, int offset = 0);

public:
	VideoStreamPlayback();
	~VideoStreamPlayback();

	void stop();
	void play();

	bool is_playing() const;

	void set_paused(bool p_paused);
	bool is_paused() const;

	double get_length() const;

	double get_playback_position() const;
	void seek(double p_time);

	void set_file(const String& p_file);
	void set_audio_track(int p_idx);

	Ref<Texture2D> get_texture() const;
	void update(double p_delta);

	void set_mix_callback(AudioMixCallback p_callback, void* p_userdata);
	int get_channels() const;
	int get_mix_rate() const;
};

class VideoStream : public Resource
{
protected:
	String file;
	int audio_track = 0;

public:
	void set_file(const String& p_file);
	String get_file();

	void set_audio_track(int p_track);
	Ref<VideoStreamPlayback> instantiate_playback();

	VideoStream();
	~VideoStream();
};





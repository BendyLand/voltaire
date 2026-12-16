/**************************************************************************/
/*  text_texture_theme.hh                                                 */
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

#ifndef SERVERS_TEXT_TEXTURE_THEME_H
#define SERVERS_TEXT_TEXTURE_THEME_H

#include "core/os/mutex.hh"
#include "core/typedefs.hh"

template <typename T>
class Vector;

namespace Main {
enum CLIOptionAvailability {
	CLI_OPTION_AVAILABILITY_EDITOR,
	CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG,
	CLI_OPTION_AVAILABILITY_TEMPLATE_RELEASE,
	CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE,
	CLI_OPTION_AVAILABILITY_HIDDEN,
};

void print_header(bool p_rich);
void print_help_copyright(const char *p_notice);
void print_help_title(const char *p_title);
void print_help_option(const char *p_option, const char *p_description, CLIOptionAvailability p_availability = CLI_OPTION_AVAILABILITY_TEMPLATE_RELEASE);
String format_help_option(const char *p_option);
void print_help(const char *p_binary);
extern uint64_t last_ticks;
extern uint32_t hide_print_fps_attempts;
extern uint32_t frames;
extern uint32_t frame;
extern bool force_redraw_requested;
extern int iterating;

bool is_cmdline_tool();
#ifdef TOOLS_ENABLED
enum CLIScope {
	CLI_SCOPE_TOOL, // Editor and project manager.
	CLI_SCOPE_PROJECT,
};
const Vector<String> &get_forwardable_cli_arguments(CLIScope p_scope);
#endif

int test_entrypoint(int argc, char *argv[], bool &tests_need_run);
Error setup(const char *execpath, int argc, char *argv[], bool p_second_phase = true);
Error setup2(bool p_show_boot_logo = true); // The thread calling setup2() will effectively become the main thread.
String get_locale_override();
void setup_boot_logo();
Error test_setup();
void test_cleanup();
int start();

bool iteration();
void force_redraw();

bool is_iterating();

void cleanup(bool p_force = false);
} // namespace Main

// Test main override is for the testing behavior.
#define TEST_MAIN_OVERRIDE \
	bool run_test = false; \
	int return_code = Main::test_entrypoint(argc, argv, run_test); \
	if (run_test) { \
		godot_cleanup_profiler(); \
		return return_code; \
	}

#define TEST_MAIN_PARAM_OVERRIDE(argc, argv) \
	bool run_test = false; \
	int return_code = Main::test_entrypoint(argc, argv, run_test); \
	if (run_test) { \
		godot_cleanup_profiler(); \
		return return_code; \
	}

void register_core_types();
void register_core_settings();
void register_core_extensions();
void register_early_core_singletons();
void register_core_singletons();
void unregister_core_types();
void unregister_core_extensions();

void register_core_driver_types();
void unregister_core_driver_types();

void register_driver_types();
void unregister_driver_types();

void register_scene_types();
void unregister_scene_types();
void register_scene_singletons();

void register_server_types();
void unregister_server_types();

#include "core/io/net_socket.hh"
#include "core/string/ustring.hh"

class MovieWriter final
{
public:
	enum Format
	{
		FORMAT_PNG_WAV,
		FORMAT_OGV,
		FORMAT_MJPEG,
	};

	struct OGVState;

private:
	enum
	{
		MAX_WRITERS = 8,
		MAX_TRAILING_ZEROS = 8,
	};

	Format format = FORMAT_PNG_WAV;
	uint64_t fps = 0;
	uint64_t mix_rate = 48000;
	AudioServer::SpeakerMode speaker_mode = AudioServer::SPEAKER_MODE_STEREO;
	uint32_t audio_channels = 0;
	uint32_t audio_bit_depth = 16;
	uint32_t frame_count = 0;
	uint32_t audio_block_size = 0;
	uint32_t wav_data_size_pos = 0;
	float quality = 0.75f;

	Vector2i movie_size;
	float cpu_time = 0.0f;
	float gpu_time = 0.0f;
	uint64_t encoding_time_usec = 0;

	String project_name;
	String base_path;
	LocalVector<int32_t> audio_mix_buffer;
	Vector<uint32_t> jpg_frame_sizes;

	uint64_t total_frames_ofs = 0;
	uint64_t total_frames_ofs2 = 0;
	uint64_t total_frames_ofs3 = 0;
	uint64_t total_audio_frames_ofs4 = 0;
	uint64_t movi_data_ofs = 0;

	Ref<FileAccess> f;
	OGVState* ogv = nullptr;

	static MovieWriter* writers[MAX_WRITERS];
	static uint32_t writer_count;

	String zeros_str(uint32_t p_index);
	Error _write_begin_ogv(const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path);
	Error _write_frame_ogv(const Ref<Image>& p_image, const int32_t* p_audio_data);
	void _write_end_ogv();
	Error _write_begin_mjpeg(const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path);
	Error _write_frame_mjpeg(const Ref<Image>& p_image, const int32_t* p_audio_data);
	void _write_end_mjpeg();

public:
	explicit MovieWriter(Format p_format = FORMAT_PNG_WAV);
	~MovieWriter();

	uint32_t get_audio_mix_rate() const { return (uint32_t)mix_rate; }
	AudioServer::SpeakerMode get_audio_speaker_mode() const { return speaker_mode; }

	Error write_begin(const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path);
	Error write_frame(const Ref<Image>& p_image, const int32_t* p_audio_data);
	void write_end();

	bool handles_file(const String& p_path) const;
	void get_supported_extensions(List<String>* r_extensions) const;

	static void add_writer(MovieWriter* p_writer);
	static MovieWriter* find_writer_for_file(const String& p_file);

	void begin(const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path);
	void add_frame();
	void end();
};

void register_platform_apis();
void unregister_platform_apis();

void register_android_api();
void unregister_android_api();

#if defined(IOS_ENABLED)
extern void godot_apple_embedded_plugins_initialize();
extern void godot_apple_embedded_plugins_deinitialize();
#endif

void register_ios_api();
void unregister_ios_api();

#if defined(VISIONOS_ENABLED)
extern void godot_apple_embedded_plugins_initialize();
extern void godot_apple_embedded_plugins_deinitialize();
#endif

void register_visionos_api();
void unregister_visionos_api();

void register_web_api();
void unregister_web_api();

#include "core/io/ip.hh"

#ifdef ANDROID_ENABLED
#include <android/log.h>
#include <jni.h>
#include "core/io/ip.hh"
#endif

#ifdef ANDROID_ENABLED
class JavaObject;
#endif

class JavaClass
{
	VOLTAIRE_REFCOUNT_BODY(JavaClass)

public:
#ifdef ANDROID_ENABLED
	enum ArgumentType
	{
		ARG_TYPE_VOID,
		ARG_TYPE_BOOLEAN,
		ARG_TYPE_BYTE,
		ARG_TYPE_CHAR,
		ARG_TYPE_SHORT,
		ARG_TYPE_INT,
		ARG_TYPE_LONG,
		ARG_TYPE_FLOAT,
		ARG_TYPE_DOUBLE,
		ARG_TYPE_STRING, // special case
		ARG_TYPE_CHARSEQUENCE,
		ARG_TYPE_CALLABLE,
		ARG_TYPE_CLASS,
		ARG_ARRAY_BIT = 1 << 16,
		ARG_NUMBER_CLASS_BIT = 1 << 17,
		ARG_TYPE_MASK = (1 << 16) - 1
	};

	RBMap<String, Variant> constant_map;

	using MethodInfo = FlatTuple<bool, bool, bool, Vector<uint32_t>, Vector<String>, uint32_t, jmethodID>;

	_FORCE_INLINE_ static void _convert_to_variant_type(
		int p_sig, Variant::Type& r_type, float& likelihood)
	{
		likelihood = 1.0;
		r_type = Variant::NIL;

		switch (p_sig) {
		case ARG_TYPE_VOID:
			r_type = Variant::NIL;
			break;
		case ARG_TYPE_BOOLEAN | ARG_NUMBER_CLASS_BIT:
		case ARG_TYPE_BOOLEAN:
			r_type = Variant::BOOL;
			break;
		case ARG_TYPE_BYTE | ARG_NUMBER_CLASS_BIT:
		case ARG_TYPE_BYTE:
			r_type = Variant::INT;
			likelihood = 0.1;
			break;
		case ARG_TYPE_CHAR | ARG_NUMBER_CLASS_BIT:
		case ARG_TYPE_CHAR:
			r_type = Variant::INT;
			likelihood = 0.2;
			break;
		case ARG_TYPE_SHORT | ARG_NUMBER_CLASS_BIT:
		case ARG_TYPE_SHORT:
			r_type = Variant::INT;
			likelihood = 0.3;
			break;
		case ARG_TYPE_INT | ARG_NUMBER_CLASS_BIT:
		case ARG_TYPE_INT:
			r_type = Variant::INT;
			likelihood = 1.0;
			break;
		case ARG_TYPE_LONG | ARG_NUMBER_CLASS_BIT:
		case ARG_TYPE_LONG:
			r_type = Variant::INT;
			likelihood = 0.5;
			break;
		case ARG_TYPE_FLOAT | ARG_NUMBER_CLASS_BIT:
		case ARG_TYPE_FLOAT:
			r_type = Variant::FLOAT;
			likelihood = 1.0;
			break;
		case ARG_TYPE_DOUBLE | ARG_NUMBER_CLASS_BIT:
		case ARG_TYPE_DOUBLE:
			r_type = Variant::FLOAT;
			likelihood = 0.5;
			break;
		case ARG_TYPE_STRING:
		case ARG_TYPE_CHARSEQUENCE:
			r_type = Variant::STRING;
			break;
		case ARG_TYPE_CALLABLE:
			r_type = Variant::CALLABLE;
			break;
		case ARG_TYPE_CLASS:
			r_type = Variant::OBJECT;
			break;
		case ARG_ARRAY_BIT | ARG_TYPE_VOID:
			r_type = Variant::NIL;
			break;
		case ARG_ARRAY_BIT | ARG_TYPE_BOOLEAN:
			r_type = Variant::ARRAY;
			break;
		case ARG_ARRAY_BIT | ARG_TYPE_BYTE:
			r_type = Variant::PACKED_BYTE_ARRAY;
			likelihood = 1.0;
			break;
		case ARG_ARRAY_BIT | ARG_TYPE_CHAR:
			r_type = Variant::PACKED_BYTE_ARRAY;
			likelihood = 0.5;
			break;
		case ARG_ARRAY_BIT | ARG_TYPE_SHORT:
			r_type = Variant::PACKED_INT32_ARRAY;
			likelihood = 0.3;
			break;
		case ARG_ARRAY_BIT | ARG_TYPE_INT:
			r_type = Variant::PACKED_INT32_ARRAY;
			likelihood = 1.0;
			break;
		case ARG_ARRAY_BIT | ARG_TYPE_LONG:
			r_type = Variant::PACKED_INT32_ARRAY;
			likelihood = 0.5;
			break;
		case ARG_ARRAY_BIT | ARG_TYPE_FLOAT:
			r_type = Variant::PACKED_FLOAT32_ARRAY;
			likelihood = 1.0;
			break;
		case ARG_ARRAY_BIT | ARG_TYPE_DOUBLE:
			r_type = Variant::PACKED_FLOAT32_ARRAY;
			likelihood = 0.5;
			break;
		case ARG_ARRAY_BIT | ARG_TYPE_STRING:
		case ARG_ARRAY_BIT | ARG_TYPE_CHARSEQUENCE:
			r_type = Variant::PACKED_STRING_ARRAY;
			break;
		case ARG_ARRAY_BIT | ARG_TYPE_CLASS:
		case ARG_ARRAY_BIT | ARG_TYPE_CALLABLE:
			r_type = Variant::ARRAY;
			break;
		}
	}

	_FORCE_INLINE_ static bool _convert_object_to_variant(
		JNIEnv* env, jobject obj, Variant& var, uint32_t p_sig);

	bool _call_method(JavaObject* p_instance, const String& p_method, const Variant** p_args,
		int p_argcount, Callable::CallError& r_error, Variant& ret);

	friend class JavaObject;
	String java_class_name;
	String java_constructor_name;
	HashMap<String, List<MethodInfo>> methods;
	jclass _class;
	bool is_interface;
#endif

public:

	String get_java_class_name() const;
	Ref<JavaClass> get_java_parent_class() const;
	bool has_java_method(const String& p_method) const;

#ifdef ANDROID_ENABLED
	String _to_string();
#endif

	JavaClass();
	~JavaClass();
};

class JavaObject : public RefCounted
{
#ifdef ANDROID_ENABLED
	Ref<JavaClass> base_class;
	friend class JavaClass;

	jobject instance = nullptr;
#endif

protected:

public:

	Ref<JavaClass> get_java_class() const;
	bool has_java_method(const String& p_method) const;

#ifdef ANDROID_ENABLED
	virtual String _to_string() override;

	jobject get_instance() { return instance; }

	JavaObject();
	JavaObject(const Ref<JavaClass>& p_base, jobject p_instance);
	~JavaObject();
#endif
};

namespace JavaClassWrapper
{
	struct Data
	{
#ifdef ANDROID_ENABLED
		RBMap<String, Ref<JavaClass>> class_cache;
		jmethodID Class_getConstructors = nullptr;
		jmethodID Class_getDeclaredMethods = nullptr;
		jmethodID Class_getFields = nullptr;
		jmethodID Class_getInterfaces = nullptr;
		jmethodID Class_getName = nullptr;
		jmethodID Class_getSuperclass = nullptr;
		jmethodID Class_isInterface = nullptr;
		jmethodID Constructor_getParameterTypes = nullptr;
		jmethodID Constructor_getModifiers = nullptr;
		jmethodID Method_getParameterTypes = nullptr;
		jmethodID Method_getReturnType = nullptr;
		jmethodID Method_getModifiers = nullptr;
		jmethodID Method_getName = nullptr;
		jmethodID Field_getName = nullptr;
		jmethodID Field_getModifiers = nullptr;
		jmethodID Field_get = nullptr;
		jmethodID Boolean_booleanValue = nullptr;
		jmethodID Byte_byteValue = nullptr;
		jmethodID Character_characterValue = nullptr;
		jmethodID Short_shortValue = nullptr;
		jmethodID Integer_integerValue = nullptr;
		jmethodID Long_longValue = nullptr;
		jmethodID Float_floatValue = nullptr;
		jmethodID Double_doubleValue = nullptr;

		jclass proxy_class = nullptr;
		jmethodID Proxy_isProxyClass = nullptr;

		jclass android_runtime_class = nullptr;
		jmethodID ARP_create_proxy_from_godot_callable = nullptr;
		jmethodID ARP_create_proxy_from_godot_object_id = nullptr;
#endif
		Ref<JavaObject> exception;
	};

	inline Data* data = nullptr;

#ifdef ANDROID_ENABLED
	bool _is_proxy_class(JNIEnv* env, jclass p_class);
	bool _get_type_sig(JNIEnv* env, jobject obj, uint32_t& sig, String& strsig);
	bool _wrap_class_components(JNIEnv* p_env, const Ref<JavaClass>& p_java_class,
		jclass p_class, bool p_allow_non_public_methods_access);
#endif

	Ref<JavaClass> _wrap(
		const String& p_class, bool p_allow_non_public_methods_access = false);

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	inline Ref<JavaClass> wrap(const String& p_class) { return _wrap(p_class, false); }

	inline Ref<JavaObject> get_exception() { return data ? data->exception : Ref<JavaObject>(); }

#ifdef ANDROID_ENABLED
	Ref<JavaClass> wrap_jclass(
		jclass p_class, bool p_allow_non_public_methods_access = false);
	Ref<JavaObject> create_sam_callback(
		const String& p_sam_interface, const Callable& p_callable);
	Ref<JavaObject> create_proxy(
		const Object* p_object, const PackedStringArray& p_interfaces);
#endif
} // namespace JavaClassWrapper

enum ModuleInitializationLevel {
	MODULE_INITIALIZATION_LEVEL_CORE = 0,
	MODULE_INITIALIZATION_LEVEL_SERVERS = 1,
	MODULE_INITIALIZATION_LEVEL_SCENE = 2,
	MODULE_INITIALIZATION_LEVEL_EDITOR = 3
};

void initialize_modules(ModuleInitializationLevel p_level);
void uninitialize_modules(ModuleInitializationLevel p_level);

#include "core/version_generated.gen.h"

#ifdef MODULE_OPENXR_ENABLED
#define MODULE_OPENXR_HAS_PREREGISTER
#endif
#ifdef MODULE_GLSLANG_ENABLED
#define MODULE_GLSLANG_HAS_PREREGISTER
#endif

inline void initialize_freetype_module(ModuleInitializationLevel p_level) {}
inline void uninitialize_freetype_module(ModuleInitializationLevel p_level) {}
inline void initialize_msdfgen_module(ModuleInitializationLevel p_level) {}
inline void uninitialize_msdfgen_module(ModuleInitializationLevel p_level) {}

void initialize_text_server_adv_module(ModuleInitializationLevel p_level);
void uninitialize_text_server_adv_module(ModuleInitializationLevel p_level);

int test_main(int argc, char *argv[]);

#include "core/io/net_socket.hh"
#include "core/io/ip.hh"
#include <cstdint>

namespace RenderingServerEnums
{

enum
{
	NO_INDEX_ARRAY = -1,
	ARRAY_WEIGHTS_SIZE = 4,
	CANVAS_ITEM_Z_MIN = -4096,
	CANVAS_ITEM_Z_MAX = 4096,
	CANVAS_LAYER_MIN = -2147483648,
	CANVAS_LAYER_MAX = 2147483647,
	MAX_GLOW_LEVELS = 7,
	MAX_CURSORS = 8,
	MAX_2D_DIRECTIONAL_LIGHTS = 8,
	MAX_MESH_SURFACES = 256,
};

/* TEXTURE API */

enum TextureType
{
	TEXTURE_TYPE_2D,
	TEXTURE_TYPE_LAYERED,
	TEXTURE_TYPE_3D,
};

enum TextureLayeredType
{
	TEXTURE_LAYERED_2D_ARRAY,
	TEXTURE_LAYERED_CUBEMAP,
	TEXTURE_LAYERED_CUBEMAP_ARRAY,
};

enum CubeMapLayer
{
	CUBEMAP_LAYER_LEFT,
	CUBEMAP_LAYER_RIGHT,
	CUBEMAP_LAYER_BOTTOM,
	CUBEMAP_LAYER_TOP,
	CUBEMAP_LAYER_FRONT,
	CUBEMAP_LAYER_BACK,
};

enum TextureDrawableFormat
{
	TEXTURE_DRAWABLE_FORMAT_RGBA8,
	TEXTURE_DRAWABLE_FORMAT_RGBA8_SRGB, // Use this if you want to read the result from both 2D
										// (non-hdr) and 3D.
	TEXTURE_DRAWABLE_FORMAT_RGBAH,
	TEXTURE_DRAWABLE_FORMAT_RGBAF,
};

enum TextureDetectRoughnessChannel
{
	TEXTURE_DETECT_ROUGHNESS_R,
	TEXTURE_DETECT_ROUGHNESS_G,
	TEXTURE_DETECT_ROUGHNESS_B,
	TEXTURE_DETECT_ROUGHNESS_A,
	TEXTURE_DETECT_ROUGHNESS_GRAY,
};

/* PIPELINES API */

enum PipelineSource
{
	PIPELINE_SOURCE_CANVAS,
	PIPELINE_SOURCE_MESH,
	PIPELINE_SOURCE_SURFACE,
	PIPELINE_SOURCE_DRAW,
	PIPELINE_SOURCE_SPECIALIZATION,
	PIPELINE_SOURCE_MAX,
};

/* SHADER API */

enum ShaderMode
{
	SHADER_SPATIAL,
	SHADER_CANVAS_ITEM,
	SHADER_PARTICLES,
	SHADER_SKY,
	SHADER_FOG,
	SHADER_TEXTURE_BLIT,
	SHADER_MAX,
};

enum CullMode
{
	CULL_MODE_DISABLED,
	CULL_MODE_FRONT,
	CULL_MODE_BACK,
};

/* COMMON MATERIAL API */

enum
{
	MATERIAL_RENDER_PRIORITY_MIN = -128,
	MATERIAL_RENDER_PRIORITY_MAX = 127,
};

/* MESH API */

enum ArrayType
{
	ARRAY_VERTEX = 0,  // RG32F (2D), RGB32F, RGBA16 (compressed)
	ARRAY_NORMAL = 1,  // RG16
	ARRAY_TANGENT = 2, // BA16 (with normal) or A16 (with vertex, when compressed)
	ARRAY_COLOR = 3,   // RGBA8
	ARRAY_TEX_UV = 4,  // RG32F or RG16
	ARRAY_TEX_UV2 = 5, // RG32F or RG16
	ARRAY_CUSTOM0 = 6, // Depends on ArrayCustomFormat.
	ARRAY_CUSTOM1 = 7,
	ARRAY_CUSTOM2 = 8,
	ARRAY_CUSTOM3 = 9,
	ARRAY_BONES = 10,	// RGBA16UI (x2 if 8 weights)
	ARRAY_WEIGHTS = 11, // RGBA16UNORM (x2 if 8 weights)
	ARRAY_INDEX = 12,	// 16 or 32 bits depending on length > 0xFFFF.
	ARRAY_MAX = 13,
};

enum
{
	ARRAY_CUSTOM_COUNT = ARRAY_BONES - ARRAY_CUSTOM0
};

enum ArrayCustomFormat
{
	ARRAY_CUSTOM_RGBA8_UNORM,
	ARRAY_CUSTOM_RGBA8_SNORM,
	ARRAY_CUSTOM_RG_HALF,
	ARRAY_CUSTOM_RGBA_HALF,
	ARRAY_CUSTOM_R_FLOAT,
	ARRAY_CUSTOM_RG_FLOAT,
	ARRAY_CUSTOM_RGB_FLOAT,
	ARRAY_CUSTOM_RGBA_FLOAT,
	ARRAY_CUSTOM_MAX,
};

enum ArrayFormat : uint64_t
{
	/* ARRAY FORMAT FLAGS */
	ARRAY_FORMAT_VERTEX = 1 << ARRAY_VERTEX,
	ARRAY_FORMAT_NORMAL = 1 << ARRAY_NORMAL,
	ARRAY_FORMAT_TANGENT = 1 << ARRAY_TANGENT,
	ARRAY_FORMAT_COLOR = 1 << ARRAY_COLOR,
	ARRAY_FORMAT_TEX_UV = 1 << ARRAY_TEX_UV,
	ARRAY_FORMAT_TEX_UV2 = 1 << ARRAY_TEX_UV2,
	ARRAY_FORMAT_CUSTOM0 = 1 << ARRAY_CUSTOM0,
	ARRAY_FORMAT_CUSTOM1 = 1 << ARRAY_CUSTOM1,
	ARRAY_FORMAT_CUSTOM2 = 1 << ARRAY_CUSTOM2,
	ARRAY_FORMAT_CUSTOM3 = 1 << ARRAY_CUSTOM3,
	ARRAY_FORMAT_BONES = 1 << ARRAY_BONES,
	ARRAY_FORMAT_WEIGHTS = 1 << ARRAY_WEIGHTS,
	ARRAY_FORMAT_INDEX = 1 << ARRAY_INDEX,

	ARRAY_FORMAT_BLEND_SHAPE_MASK =
		ARRAY_FORMAT_VERTEX | ARRAY_FORMAT_NORMAL | ARRAY_FORMAT_TANGENT,

	ARRAY_FORMAT_CUSTOM_BASE = (ARRAY_INDEX + 1),
	ARRAY_FORMAT_CUSTOM_BITS = 3,
	ARRAY_FORMAT_CUSTOM_MASK = 0x7,
	ARRAY_FORMAT_CUSTOM0_SHIFT = (ARRAY_FORMAT_CUSTOM_BASE + 0),
	ARRAY_FORMAT_CUSTOM1_SHIFT = (ARRAY_FORMAT_CUSTOM_BASE + ARRAY_FORMAT_CUSTOM_BITS),
	ARRAY_FORMAT_CUSTOM2_SHIFT = (ARRAY_FORMAT_CUSTOM_BASE + ARRAY_FORMAT_CUSTOM_BITS * 2),
	ARRAY_FORMAT_CUSTOM3_SHIFT = (ARRAY_FORMAT_CUSTOM_BASE + ARRAY_FORMAT_CUSTOM_BITS * 3),

	ARRAY_COMPRESS_FLAGS_BASE = (ARRAY_INDEX + 1 + 12),

	ARRAY_FLAG_USE_2D_VERTICES = 1 << (ARRAY_COMPRESS_FLAGS_BASE + 0),
	ARRAY_FLAG_USE_DYNAMIC_UPDATE = 1 << (ARRAY_COMPRESS_FLAGS_BASE + 1),
	ARRAY_FLAG_USE_8_BONE_WEIGHTS = 1 << (ARRAY_COMPRESS_FLAGS_BASE + 2),

	ARRAY_FLAG_USES_EMPTY_VERTEX_ARRAY = 1 << (ARRAY_COMPRESS_FLAGS_BASE + 3),

	ARRAY_FLAG_COMPRESS_ATTRIBUTES = 1 << (ARRAY_COMPRESS_FLAGS_BASE + 4),

	// When set, the surface's vertex, attribute, skin, and index buffers are created with the
	// `BUFFER_CREATION_AS_STORAGE_BIT` usage bit so they can be bound as storage buffers in
	// compute shaders. Required to write into them from a compute pipeline through the RIDs
	// returned by `mesh_surface_get_vertex_buffer_rd_rid` and friends.
	ARRAY_FLAG_USE_STORAGE_BUFFER = 1 << (ARRAY_COMPRESS_FLAGS_BASE + 5),
	// We leave enough room for up to 4 more compression flags.

	ARRAY_FLAG_FORMAT_VERSION_BASE = ARRAY_COMPRESS_FLAGS_BASE + 10,
	ARRAY_FLAG_FORMAT_VERSION_SHIFT = ARRAY_FLAG_FORMAT_VERSION_BASE,
	// When changes are made to the mesh format, add a new version and use it for the
	// CURRENT_VERSION.
	ARRAY_FLAG_FORMAT_VERSION_1 = 0,
	ARRAY_FLAG_FORMAT_VERSION_2 = 1ULL << ARRAY_FLAG_FORMAT_VERSION_SHIFT,
	ARRAY_FLAG_FORMAT_CURRENT_VERSION = ARRAY_FLAG_FORMAT_VERSION_2,
	ARRAY_FLAG_FORMAT_VERSION_MASK = 0xFF, // 8 bits version
};

static_assert(sizeof(ArrayFormat) == 8, "ArrayFormat should be 64 bits long.");

enum PrimitiveType
{
	PRIMITIVE_POINTS,
	PRIMITIVE_LINES,
	PRIMITIVE_LINE_STRIP,
	PRIMITIVE_TRIANGLES,
	PRIMITIVE_TRIANGLE_STRIP,
	PRIMITIVE_MAX,
};

enum BlendShapeMode
{
	BLEND_SHAPE_MODE_NORMALIZED,
	BLEND_SHAPE_MODE_RELATIVE,
};

/* MULTIMESH API */

enum MultimeshTransformFormat
{
	MULTIMESH_TRANSFORM_2D,
	MULTIMESH_TRANSFORM_3D,
};

enum MultimeshPhysicsInterpolationQuality
{
	MULTIMESH_INTERP_QUALITY_FAST,
	MULTIMESH_INTERP_QUALITY_HIGH,
};

/* LIGHT API */

enum LightType
{
	LIGHT_DIRECTIONAL,
	LIGHT_OMNI,
	LIGHT_SPOT,
	LIGHT_AREA,
};

enum LightParam
{
	LIGHT_PARAM_ENERGY,
	LIGHT_PARAM_INDIRECT_ENERGY,
	LIGHT_PARAM_VOLUMETRIC_FOG_ENERGY,
	LIGHT_PARAM_SPECULAR,
	LIGHT_PARAM_RANGE,
	LIGHT_PARAM_SIZE,
	LIGHT_PARAM_ATTENUATION,
	LIGHT_PARAM_SPOT_ANGLE,
	LIGHT_PARAM_SPOT_ATTENUATION,
	LIGHT_PARAM_SHADOW_MAX_DISTANCE,
	LIGHT_PARAM_SHADOW_SPLIT_1_OFFSET,
	LIGHT_PARAM_SHADOW_SPLIT_2_OFFSET,
	LIGHT_PARAM_SHADOW_SPLIT_3_OFFSET,
	LIGHT_PARAM_SHADOW_FADE_START,
	LIGHT_PARAM_SHADOW_NORMAL_BIAS,
	LIGHT_PARAM_SHADOW_BIAS,
	LIGHT_PARAM_SHADOW_PANCAKE_SIZE,
	LIGHT_PARAM_SHADOW_OPACITY,
	LIGHT_PARAM_SHADOW_BLUR,
	LIGHT_PARAM_TRANSMITTANCE_BIAS,
	LIGHT_PARAM_INTENSITY,
	LIGHT_PARAM_MAX,
};

enum LightBakeMode
{
	LIGHT_BAKE_DISABLED,
	LIGHT_BAKE_STATIC,
	LIGHT_BAKE_DYNAMIC,
};

enum LightOmniShadowMode
{
	LIGHT_OMNI_SHADOW_DUAL_PARABOLOID,
	LIGHT_OMNI_SHADOW_CUBE,
};

enum LightDirectionalShadowMode
{
	LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL,
	LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS,
	LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS,
};

enum LightDirectionalSkyMode
{
	LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_AND_SKY,
	LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_ONLY,
	LIGHT_DIRECTIONAL_SKY_MODE_SKY_ONLY,
};

enum ShadowQuality
{
	SHADOW_QUALITY_HARD,
	SHADOW_QUALITY_SOFT_VERY_LOW,
	SHADOW_QUALITY_SOFT_LOW,
	SHADOW_QUALITY_SOFT_MEDIUM,
	SHADOW_QUALITY_SOFT_HIGH,
	SHADOW_QUALITY_SOFT_ULTRA,
	SHADOW_QUALITY_MAX,
};

enum LightProjectorFilter
{
	LIGHT_PROJECTOR_FILTER_NEAREST,
	LIGHT_PROJECTOR_FILTER_LINEAR,
	LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS,
	LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS,
	LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS_ANISOTROPIC,
	LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS_ANISOTROPIC,
};

/* REFLECTION PROBE API */

enum ReflectionProbeUpdateMode
{
	REFLECTION_PROBE_UPDATE_ONCE,
	REFLECTION_PROBE_UPDATE_ALWAYS,
};

enum ReflectionProbeAmbientMode
{
	REFLECTION_PROBE_AMBIENT_DISABLED,
	REFLECTION_PROBE_AMBIENT_ENVIRONMENT,
	REFLECTION_PROBE_AMBIENT_COLOR,
};

/* DECAL API */

enum DecalTexture
{
	DECAL_TEXTURE_ALBEDO,
	DECAL_TEXTURE_NORMAL,
	DECAL_TEXTURE_ORM,
	DECAL_TEXTURE_EMISSION,
	DECAL_TEXTURE_MAX,
};

enum DecalFilter
{
	DECAL_FILTER_NEAREST,
	DECAL_FILTER_LINEAR,
	DECAL_FILTER_NEAREST_MIPMAPS,
	DECAL_FILTER_LINEAR_MIPMAPS,
	DECAL_FILTER_NEAREST_MIPMAPS_ANISOTROPIC,
	DECAL_FILTER_LINEAR_MIPMAPS_ANISOTROPIC,
};

/* VOXEL GI API */

enum VoxelGIQuality
{
	VOXEL_GI_QUALITY_LOW,
	VOXEL_GI_QUALITY_HIGH,
};

/* LIGHTMAP API */

enum ShadowmaskMode
{
	SHADOWMASK_MODE_NONE,
	SHADOWMASK_MODE_REPLACE,
	SHADOWMASK_MODE_OVERLAY,
	SHADOWMASK_MODE_ONLY,
};

/* PARTICLES API */

enum ParticlesMode
{
	PARTICLES_MODE_2D,
	PARTICLES_MODE_3D,
};

enum ParticlesTransformAlign
{
	PARTICLES_TRANSFORM_ALIGN_DISABLED,
	PARTICLES_TRANSFORM_ALIGN_Z_BILLBOARD,
	PARTICLES_TRANSFORM_ALIGN_Y_TO_VELOCITY,
	PARTICLES_TRANSFORM_ALIGN_Z_BILLBOARD_Y_TO_VELOCITY,
	PARTICLES_TRANSFORM_ALIGN_LOCAL_BILLBOARD,
};

enum ParticlesEmitFlags
{
	PARTICLES_EMIT_FLAG_POSITION = 1,
	PARTICLES_EMIT_FLAG_ROTATION_SCALE = 2,
	PARTICLES_EMIT_FLAG_VELOCITY = 4,
	PARTICLES_EMIT_FLAG_COLOR = 8,
	PARTICLES_EMIT_FLAG_CUSTOM = 16,
};

enum ParticlesDrawOrder
{
	PARTICLES_DRAW_ORDER_INDEX,
	PARTICLES_DRAW_ORDER_LIFETIME,
	PARTICLES_DRAW_ORDER_REVERSE_LIFETIME,
	PARTICLES_DRAW_ORDER_VIEW_DEPTH,
};

enum ParticlesTransformAlignCustomSrc
{
	PARTICLES_ALIGN_CHANNEL_FILTER_DISABLED,
	PARTICLES_ALIGN_CHANNEL_FILTER_X,
	PARTICLES_ALIGN_CHANNEL_FILTER_Y,
	PARTICLES_ALIGN_CHANNEL_FILTER_Z,
	PARTICLES_ALIGN_CHANNEL_FILTER_W,
	PARTICLES_ALIGN_CHANNEL_FILTER_MAX,
};

enum ParticlesTransformAlignAxis
{
	PARTICLES_ALIGN_AXIS_X,
	PARTICLES_ALIGN_AXIS_Y,
	PARTICLES_ALIGN_AXIS_MAX,
};

/* PARTICLES COLLISION API */

enum ParticlesCollisionType
{
	PARTICLES_COLLISION_TYPE_SPHERE_ATTRACT,
	PARTICLES_COLLISION_TYPE_BOX_ATTRACT,
	PARTICLES_COLLISION_TYPE_VECTOR_FIELD_ATTRACT,
	PARTICLES_COLLISION_TYPE_SPHERE_COLLIDE,
	PARTICLES_COLLISION_TYPE_BOX_COLLIDE,
	PARTICLES_COLLISION_TYPE_SDF_COLLIDE,
	PARTICLES_COLLISION_TYPE_HEIGHTFIELD_COLLIDE,
};

enum ParticlesCollisionHeightfieldResolution
{ // Longest axis resolution.
	PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_256,
	PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_512,
	PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_1024,
	PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_2048,
	PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_4096,
	PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_8192,
	PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_MAX,
};

/* FOG VOLUME API */

enum FogVolumeShape
{
	FOG_VOLUME_SHAPE_ELLIPSOID,
	FOG_VOLUME_SHAPE_CONE,
	FOG_VOLUME_SHAPE_CYLINDER,
	FOG_VOLUME_SHAPE_BOX,
	FOG_VOLUME_SHAPE_WORLD,
	FOG_VOLUME_SHAPE_MAX,
};

/* VIEWPORT API */

enum CanvasItemTextureFilter
{
	CANVAS_ITEM_TEXTURE_FILTER_DEFAULT, // Uses canvas item setting for draw command, uses global
										// setting for canvas item.
	CANVAS_ITEM_TEXTURE_FILTER_NEAREST,
	CANVAS_ITEM_TEXTURE_FILTER_LINEAR,
	CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
	CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
	CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
	CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
	CANVAS_ITEM_TEXTURE_FILTER_MAX,
};

enum CanvasItemTextureRepeat
{
	CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT, // Uses canvas item setting for draw command, uses global
										// setting for canvas item.
	CANVAS_ITEM_TEXTURE_REPEAT_DISABLED,
	CANVAS_ITEM_TEXTURE_REPEAT_ENABLED,
	CANVAS_ITEM_TEXTURE_REPEAT_MIRROR,
	CANVAS_ITEM_TEXTURE_REPEAT_MAX,
};

enum ViewportScaling3DMode
{
	VIEWPORT_SCALING_3D_MODE_BILINEAR,
	VIEWPORT_SCALING_3D_MODE_FSR,
	VIEWPORT_SCALING_3D_MODE_FSR2,
	VIEWPORT_SCALING_3D_MODE_METALFX_SPATIAL,
	VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL,
	VIEWPORT_SCALING_3D_MODE_NEAREST,
	VIEWPORT_SCALING_3D_MODE_MAX,
	VIEWPORT_SCALING_3D_MODE_OFF = 255, // for internal use only
};

enum ViewportScaling3DType
{
	VIEWPORT_SCALING_3D_TYPE_NONE,
	VIEWPORT_SCALING_3D_TYPE_TEMPORAL,
	VIEWPORT_SCALING_3D_TYPE_SPATIAL,
	VIEWPORT_SCALING_3D_TYPE_MAX,
};

inline ViewportScaling3DType scaling_3d_mode_type(ViewportScaling3DMode p_mode)
{
	if (p_mode == VIEWPORT_SCALING_3D_MODE_NEAREST || p_mode == VIEWPORT_SCALING_3D_MODE_BILINEAR ||
		p_mode == VIEWPORT_SCALING_3D_MODE_FSR ||
		p_mode == VIEWPORT_SCALING_3D_MODE_METALFX_SPATIAL) {
		return VIEWPORT_SCALING_3D_TYPE_SPATIAL;
	}
	else if (p_mode == VIEWPORT_SCALING_3D_MODE_FSR2 ||
			   p_mode == VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL) {
		return VIEWPORT_SCALING_3D_TYPE_TEMPORAL;
	}
	return VIEWPORT_SCALING_3D_TYPE_NONE;
}

enum ViewportAnisotropicFiltering
{
	VIEWPORT_ANISOTROPY_DISABLED,
	VIEWPORT_ANISOTROPY_2X,
	VIEWPORT_ANISOTROPY_4X,
	VIEWPORT_ANISOTROPY_8X,
	VIEWPORT_ANISOTROPY_16X,
	VIEWPORT_ANISOTROPY_MAX,
};

enum ViewportUpdateMode
{
	VIEWPORT_UPDATE_DISABLED,
	VIEWPORT_UPDATE_ONCE,		  // Then goes to disabled, must be manually updated.
	VIEWPORT_UPDATE_WHEN_VISIBLE, // Default
	VIEWPORT_UPDATE_WHEN_PARENT_VISIBLE,
	VIEWPORT_UPDATE_ALWAYS,
};

enum ViewportClearMode
{
	VIEWPORT_CLEAR_ALWAYS,
	VIEWPORT_CLEAR_NEVER,
	VIEWPORT_CLEAR_ONLY_NEXT_FRAME,
};

enum ViewportEnvironmentMode
{
	VIEWPORT_ENVIRONMENT_DISABLED,
	VIEWPORT_ENVIRONMENT_ENABLED,
	VIEWPORT_ENVIRONMENT_INHERIT,
	VIEWPORT_ENVIRONMENT_MAX,
};

enum ViewportSDFOversize
{
	VIEWPORT_SDF_OVERSIZE_100_PERCENT,
	VIEWPORT_SDF_OVERSIZE_120_PERCENT,
	VIEWPORT_SDF_OVERSIZE_150_PERCENT,
	VIEWPORT_SDF_OVERSIZE_200_PERCENT,
	VIEWPORT_SDF_OVERSIZE_MAX,
};

enum ViewportSDFScale
{
	VIEWPORT_SDF_SCALE_100_PERCENT,
	VIEWPORT_SDF_SCALE_50_PERCENT,
	VIEWPORT_SDF_SCALE_25_PERCENT,
	VIEWPORT_SDF_SCALE_MAX,
};

enum ViewportMSAA
{
	VIEWPORT_MSAA_DISABLED,
	VIEWPORT_MSAA_2X,
	VIEWPORT_MSAA_4X,
	VIEWPORT_MSAA_8X,
	VIEWPORT_MSAA_MAX,
};

enum ViewportScreenSpaceAA
{
	VIEWPORT_SCREEN_SPACE_AA_DISABLED,
	VIEWPORT_SCREEN_SPACE_AA_FXAA,
	VIEWPORT_SCREEN_SPACE_AA_SMAA,
	VIEWPORT_SCREEN_SPACE_AA_MAX,
};

enum ViewportOcclusionCullingBuildQuality
{
	VIEWPORT_OCCLUSION_BUILD_QUALITY_LOW = 0,
	VIEWPORT_OCCLUSION_BUILD_QUALITY_MEDIUM = 1,
	VIEWPORT_OCCLUSION_BUILD_QUALITY_HIGH = 2,
};

enum ViewportRenderInfo
{
	VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME,
	VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME,
	VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME,
	VIEWPORT_RENDER_INFO_MAX,
};

enum ViewportRenderInfoType
{
	VIEWPORT_RENDER_INFO_TYPE_VISIBLE,
	VIEWPORT_RENDER_INFO_TYPE_SHADOW,
	VIEWPORT_RENDER_INFO_TYPE_CANVAS,
	VIEWPORT_RENDER_INFO_TYPE_MAX,
};

enum ViewportDebugDraw
{
	VIEWPORT_DEBUG_DRAW_DISABLED,
	VIEWPORT_DEBUG_DRAW_UNSHADED,
	VIEWPORT_DEBUG_DRAW_LIGHTING,
	VIEWPORT_DEBUG_DRAW_OVERDRAW,
	VIEWPORT_DEBUG_DRAW_WIREFRAME,
	VIEWPORT_DEBUG_DRAW_NORMAL_BUFFER,
	VIEWPORT_DEBUG_DRAW_VOXEL_GI_ALBEDO,
	VIEWPORT_DEBUG_DRAW_VOXEL_GI_LIGHTING,
	VIEWPORT_DEBUG_DRAW_VOXEL_GI_EMISSION,
	VIEWPORT_DEBUG_DRAW_SHADOW_ATLAS,
	VIEWPORT_DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS,
	VIEWPORT_DEBUG_DRAW_SCENE_LUMINANCE,
	VIEWPORT_DEBUG_DRAW_SSAO,
	VIEWPORT_DEBUG_DRAW_SSIL,
	VIEWPORT_DEBUG_DRAW_PSSM_SPLITS,
	VIEWPORT_DEBUG_DRAW_DECAL_ATLAS,
	VIEWPORT_DEBUG_DRAW_SDFGI,
	VIEWPORT_DEBUG_DRAW_SDFGI_PROBES,
	VIEWPORT_DEBUG_DRAW_GI_BUFFER,
	VIEWPORT_DEBUG_DRAW_DISABLE_LOD,
	VIEWPORT_DEBUG_DRAW_CLUSTER_OMNI_LIGHTS,
	VIEWPORT_DEBUG_DRAW_CLUSTER_SPOT_LIGHTS,
	VIEWPORT_DEBUG_DRAW_CLUSTER_DECALS,
	VIEWPORT_DEBUG_DRAW_CLUSTER_REFLECTION_PROBES,
	VIEWPORT_DEBUG_DRAW_OCCLUDERS,
	VIEWPORT_DEBUG_DRAW_MOTION_VECTORS,
	VIEWPORT_DEBUG_DRAW_INTERNAL_BUFFER,
	VIEWPORT_DEBUG_DRAW_CLUSTER_AREA_LIGHTS,
	VIEWPORT_DEBUG_DRAW_AREA_LIGHT_ATLAS,
};

enum ViewportVRSMode
{
	VIEWPORT_VRS_DISABLED,
	VIEWPORT_VRS_TEXTURE,
	VIEWPORT_VRS_XR,
	VIEWPORT_VRS_MAX,
};

enum ViewportVRSUpdateMode
{
	VIEWPORT_VRS_UPDATE_DISABLED,
	VIEWPORT_VRS_UPDATE_ONCE,
	VIEWPORT_VRS_UPDATE_ALWAYS,
	VIEWPORT_VRS_UPDATE_MAX,
};

/* SKY API */

enum SkyMode
{
	SKY_MODE_AUTOMATIC,
	SKY_MODE_QUALITY,
	SKY_MODE_INCREMENTAL,
	SKY_MODE_REALTIME,
};

/* COMPOSITOR EFFECTS API */

enum CompositorEffectFlags
{
	COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_COLOR = 1,
	COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_DEPTH = 2,
	COMPOSITOR_EFFECT_FLAG_NEEDS_MOTION_VECTORS = 4,
	COMPOSITOR_EFFECT_FLAG_NEEDS_ROUGHNESS = 8,
	COMPOSITOR_EFFECT_FLAG_NEEDS_SEPARATE_SPECULAR = 16,
};

enum CompositorEffectCallbackType
{
	COMPOSITOR_EFFECT_CALLBACK_TYPE_PRE_OPAQUE,
	COMPOSITOR_EFFECT_CALLBACK_TYPE_POST_OPAQUE,
	COMPOSITOR_EFFECT_CALLBACK_TYPE_POST_SKY,
	COMPOSITOR_EFFECT_CALLBACK_TYPE_PRE_TRANSPARENT,
	COMPOSITOR_EFFECT_CALLBACK_TYPE_POST_TRANSPARENT,
	COMPOSITOR_EFFECT_CALLBACK_TYPE_MAX,
	COMPOSITOR_EFFECT_CALLBACK_TYPE_ANY = -1,
};

/* ENVIRONMENT API */

enum EnvironmentBG
{
	ENV_BG_CLEAR_COLOR,
	ENV_BG_COLOR,
	ENV_BG_SKY,
	ENV_BG_CANVAS,
	ENV_BG_KEEP,
	ENV_BG_CAMERA_FEED,
	ENV_BG_MAX,
};

enum EnvironmentAmbientSource
{
	ENV_AMBIENT_SOURCE_BG,
	ENV_AMBIENT_SOURCE_DISABLED,
	ENV_AMBIENT_SOURCE_COLOR,
	ENV_AMBIENT_SOURCE_SKY,
};

enum EnvironmentReflectionSource
{
	ENV_REFLECTION_SOURCE_BG,
	ENV_REFLECTION_SOURCE_DISABLED,
	ENV_REFLECTION_SOURCE_SKY,
};

enum EnvironmentGlowBlendMode
{
	ENV_GLOW_BLEND_MODE_ADDITIVE,
	ENV_GLOW_BLEND_MODE_SCREEN,
	ENV_GLOW_BLEND_MODE_SOFTLIGHT,
	ENV_GLOW_BLEND_MODE_REPLACE,
	ENV_GLOW_BLEND_MODE_MIX,
};

enum EnvironmentToneMapper
{
	ENV_TONE_MAPPER_LINEAR,
	ENV_TONE_MAPPER_REINHARD,
	ENV_TONE_MAPPER_FILMIC,
	ENV_TONE_MAPPER_ACES,
	ENV_TONE_MAPPER_AGX,
};

enum EnvironmentSSRRoughnessQuality
{
	ENV_SSR_ROUGHNESS_QUALITY_DISABLED,
	ENV_SSR_ROUGHNESS_QUALITY_LOW,
	ENV_SSR_ROUGHNESS_QUALITY_MEDIUM,
	ENV_SSR_ROUGHNESS_QUALITY_HIGH,
};

enum EnvironmentSSAOQuality
{
	ENV_SSAO_QUALITY_VERY_LOW,
	ENV_SSAO_QUALITY_LOW,
	ENV_SSAO_QUALITY_MEDIUM,
	ENV_SSAO_QUALITY_HIGH,
	ENV_SSAO_QUALITY_ULTRA,
};

enum EnvironmentSSILQuality
{
	ENV_SSIL_QUALITY_VERY_LOW,
	ENV_SSIL_QUALITY_LOW,
	ENV_SSIL_QUALITY_MEDIUM,
	ENV_SSIL_QUALITY_HIGH,
	ENV_SSIL_QUALITY_ULTRA,
};

enum EnvironmentSDFGIYScale
{
	ENV_SDFGI_Y_SCALE_50_PERCENT,
	ENV_SDFGI_Y_SCALE_75_PERCENT,
	ENV_SDFGI_Y_SCALE_100_PERCENT,
};

enum EnvironmentSDFGIRayCount
{
	ENV_SDFGI_RAY_COUNT_4,
	ENV_SDFGI_RAY_COUNT_8,
	ENV_SDFGI_RAY_COUNT_16,
	ENV_SDFGI_RAY_COUNT_32,
	ENV_SDFGI_RAY_COUNT_64,
	ENV_SDFGI_RAY_COUNT_96,
	ENV_SDFGI_RAY_COUNT_128,
	ENV_SDFGI_RAY_COUNT_MAX,
};

enum EnvironmentSDFGIFramesToConverge
{
	ENV_SDFGI_CONVERGE_IN_5_FRAMES,
	ENV_SDFGI_CONVERGE_IN_10_FRAMES,
	ENV_SDFGI_CONVERGE_IN_15_FRAMES,
	ENV_SDFGI_CONVERGE_IN_20_FRAMES,
	ENV_SDFGI_CONVERGE_IN_25_FRAMES,
	ENV_SDFGI_CONVERGE_IN_30_FRAMES,
	ENV_SDFGI_CONVERGE_MAX
};

enum EnvironmentSDFGIFramesToUpdateLight
{
	ENV_SDFGI_UPDATE_LIGHT_IN_1_FRAME,
	ENV_SDFGI_UPDATE_LIGHT_IN_2_FRAMES,
	ENV_SDFGI_UPDATE_LIGHT_IN_4_FRAMES,
	ENV_SDFGI_UPDATE_LIGHT_IN_8_FRAMES,
	ENV_SDFGI_UPDATE_LIGHT_IN_16_FRAMES,
	ENV_SDFGI_UPDATE_LIGHT_MAX,
};

enum EnvironmentFogMode
{
	ENV_FOG_MODE_EXPONENTIAL,
	ENV_FOG_MODE_DEPTH,
};

enum SubSurfaceScatteringQuality
{
	SUB_SURFACE_SCATTERING_QUALITY_DISABLED,
	SUB_SURFACE_SCATTERING_QUALITY_LOW,
	SUB_SURFACE_SCATTERING_QUALITY_MEDIUM,
	SUB_SURFACE_SCATTERING_QUALITY_HIGH,
};

/* CAMERA ATTRIBUTES API */

enum DOFBlurQuality
{
	DOF_BLUR_QUALITY_VERY_LOW,
	DOF_BLUR_QUALITY_LOW,
	DOF_BLUR_QUALITY_MEDIUM,
	DOF_BLUR_QUALITY_HIGH,
};

enum DOFBokehShape
{
	DOF_BOKEH_BOX,
	DOF_BOKEH_HEXAGON,
	DOF_BOKEH_CIRCLE,
};

/* INSTANCING API */

enum InstanceType
{
	INSTANCE_NONE,
	INSTANCE_MESH,
	INSTANCE_MULTIMESH,
	INSTANCE_PARTICLES,
	INSTANCE_PARTICLES_COLLISION,
	INSTANCE_LIGHT,
	INSTANCE_REFLECTION_PROBE,
	INSTANCE_DECAL,
	INSTANCE_VOXEL_GI,
	INSTANCE_LIGHTMAP,
	INSTANCE_OCCLUDER,
	INSTANCE_VISIBLITY_NOTIFIER, // TODO: Fix typo in "VISIBILITY" (in 5.0).
	INSTANCE_FOG_VOLUME,
	INSTANCE_MAX,

	INSTANCE_GEOMETRY_MASK =
		(1 << INSTANCE_MESH) | (1 << INSTANCE_MULTIMESH) | (1 << INSTANCE_PARTICLES)
};

enum InstanceFlags
{
	INSTANCE_FLAG_USE_BAKED_LIGHT,
	INSTANCE_FLAG_USE_DYNAMIC_GI,
	INSTANCE_FLAG_DRAW_NEXT_FRAME_IF_VISIBLE,
	INSTANCE_FLAG_IGNORE_OCCLUSION_CULLING,
	INSTANCE_FLAG_MAX,
};

enum ShadowCastingSetting
{
	SHADOW_CASTING_SETTING_OFF,
	SHADOW_CASTING_SETTING_ON,
	SHADOW_CASTING_SETTING_DOUBLE_SIDED,
	SHADOW_CASTING_SETTING_SHADOWS_ONLY,
};

enum VisibilityRangeFadeMode
{
	VISIBILITY_RANGE_FADE_DISABLED,
	VISIBILITY_RANGE_FADE_SELF,
	VISIBILITY_RANGE_FADE_DEPENDENCIES,
};

/* BAKE API */

enum BakeChannels
{
	BAKE_CHANNEL_ALBEDO_ALPHA,
	BAKE_CHANNEL_NORMAL,
	BAKE_CHANNEL_ORM,
	BAKE_CHANNEL_EMISSION,
};

/* CANVAS TEXTURE API */

enum CanvasTextureChannel
{
	CANVAS_TEXTURE_CHANNEL_DIFFUSE,
	CANVAS_TEXTURE_CHANNEL_NORMAL,
	CANVAS_TEXTURE_CHANNEL_SPECULAR,
};

/* CANVAS ITEM API */

enum NinePatchAxisMode
{
	NINE_PATCH_STRETCH,
	NINE_PATCH_TILE,
	NINE_PATCH_TILE_FIT,
};

enum CanvasGroupMode
{
	CANVAS_GROUP_MODE_DISABLED,
	CANVAS_GROUP_MODE_CLIP_ONLY,
	CANVAS_GROUP_MODE_CLIP_AND_DRAW,
	CANVAS_GROUP_MODE_TRANSPARENT,
};

/* CANVAS LIGHT API */

enum CanvasLightMode
{
	CANVAS_LIGHT_MODE_POINT,
	CANVAS_LIGHT_MODE_DIRECTIONAL,
};

enum CanvasLightBlendMode
{
	CANVAS_LIGHT_BLEND_MODE_ADD,
	CANVAS_LIGHT_BLEND_MODE_SUB,
	CANVAS_LIGHT_BLEND_MODE_MIX,
};

enum CanvasLightShadowFilter
{
	CANVAS_LIGHT_FILTER_NONE,
	CANVAS_LIGHT_FILTER_PCF5,
	CANVAS_LIGHT_FILTER_PCF13,
	CANVAS_LIGHT_FILTER_MAX,
};

/* CANVAS OCCLUDER POLYGON API */

enum CanvasOccluderPolygonCullMode
{
	CANVAS_OCCLUDER_POLYGON_CULL_DISABLED,
	CANVAS_OCCLUDER_POLYGON_CULL_CLOCKWISE,
	CANVAS_OCCLUDER_POLYGON_CULL_COUNTER_CLOCKWISE,
};

/* GLOBAL SHADER PARAMETERS API */

enum GlobalShaderParameterType
{
	GLOBAL_VAR_TYPE_BOOL,
	GLOBAL_VAR_TYPE_BVEC2,
	GLOBAL_VAR_TYPE_BVEC3,
	GLOBAL_VAR_TYPE_BVEC4,
	GLOBAL_VAR_TYPE_INT,
	GLOBAL_VAR_TYPE_IVEC2,
	GLOBAL_VAR_TYPE_IVEC3,
	GLOBAL_VAR_TYPE_IVEC4,
	GLOBAL_VAR_TYPE_RECT2I,
	GLOBAL_VAR_TYPE_UINT,
	GLOBAL_VAR_TYPE_UVEC2,
	GLOBAL_VAR_TYPE_UVEC3,
	GLOBAL_VAR_TYPE_UVEC4,
	GLOBAL_VAR_TYPE_FLOAT,
	GLOBAL_VAR_TYPE_VEC2,
	GLOBAL_VAR_TYPE_VEC3,
	GLOBAL_VAR_TYPE_VEC4,
	GLOBAL_VAR_TYPE_COLOR,
	GLOBAL_VAR_TYPE_RECT2,
	GLOBAL_VAR_TYPE_MAT2,
	GLOBAL_VAR_TYPE_MAT3,
	GLOBAL_VAR_TYPE_MAT4,
	GLOBAL_VAR_TYPE_TRANSFORM_2D,
	GLOBAL_VAR_TYPE_TRANSFORM,
	GLOBAL_VAR_TYPE_SAMPLER2D,
	GLOBAL_VAR_TYPE_SAMPLER2DARRAY,
	GLOBAL_VAR_TYPE_SAMPLER3D,
	GLOBAL_VAR_TYPE_SAMPLERCUBE,
	GLOBAL_VAR_TYPE_SAMPLEREXT,
	GLOBAL_VAR_TYPE_MAX,
};

/* STATUS INFORMATION */

enum RenderingInfo
{
	RENDERING_INFO_TOTAL_OBJECTS_IN_FRAME,
	RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME,
	RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME,
	RENDERING_INFO_TEXTURE_MEM_USED,
	RENDERING_INFO_BUFFER_MEM_USED,
	RENDERING_INFO_VIDEO_MEM_USED,
	RENDERING_INFO_PIPELINE_COMPILATIONS_CANVAS,
	RENDERING_INFO_PIPELINE_COMPILATIONS_MESH,
	RENDERING_INFO_PIPELINE_COMPILATIONS_SURFACE,
	RENDERING_INFO_PIPELINE_COMPILATIONS_DRAW,
	RENDERING_INFO_PIPELINE_COMPILATIONS_SPECIALIZATION,
	RENDERING_INFO_MAX,
};

/* BACKGROUND */

// If this is modified, review the conversion code in `project_settings.cpp`
// which is hardcoded to avoid coupling `core` with `servers`.
enum SplashStretchMode
{
	SPLASH_STRETCH_MODE_DISABLED,
	SPLASH_STRETCH_MODE_KEEP,
	SPLASH_STRETCH_MODE_KEEP_WIDTH,
	SPLASH_STRETCH_MODE_KEEP_HEIGHT,
	SPLASH_STRETCH_MODE_COVER,
	SPLASH_STRETCH_MODE_IGNORE,
};

/* MISC */

#ifndef DISABLE_DEPRECATED
// Never actually used, should be removed when we can break compatibility.
enum Features
{
	FEATURE_SHADERS,
	FEATURE_MULTITHREADED,
};
#endif

} // namespace RenderingServerEnums

// Alias to make it easier to use.
#define RSE RenderingServerEnums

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

#include "core/io/ip.hh"
#include "core/io/ip.hh"
#include "core/io/net_socket.hh"
#include "core/math/vector2.hh"
#include "core/io/ip.hh"

template <typename T> class TypedArray;

struct Glyph;

#define OT_TAG(m_c1, m_c2, m_c3, m_c4)                                                             \
	((int32_t)((((uint32_t)(m_c1)&0xff) << 24) | (((uint32_t)(m_c2)&0xff) << 16) |                 \
			   (((uint32_t)(m_c3)&0xff) << 8) | ((uint32_t)(m_c4)&0xff)))

/**
 * Tagged text server supporting dummy and ICU/HarfBuzz/FreeType shaping backends.
 */
struct TextServer
{
	enum Kind
	{
		KIND_DUMMY = 0,
		KIND_ADVANCED = 1,
	};

	struct AdvancedState;

	Kind kind = KIND_DUMMY;
	AdvancedState* adv = nullptr;

	enum FontAntialiasing
	{
		FONT_ANTIALIASING_NONE,
		FONT_ANTIALIASING_GRAY,
		FONT_ANTIALIASING_LCD,
	};

	enum FontLCDSubpixelLayout
	{
		FONT_LCD_SUBPIXEL_LAYOUT_NONE,
		FONT_LCD_SUBPIXEL_LAYOUT_HRGB,
		FONT_LCD_SUBPIXEL_LAYOUT_HBGR,
		FONT_LCD_SUBPIXEL_LAYOUT_VRGB,
		FONT_LCD_SUBPIXEL_LAYOUT_VBGR,
		FONT_LCD_SUBPIXEL_LAYOUT_MAX,
	};

	enum Direction
	{
		DIRECTION_AUTO,
		DIRECTION_LTR,
		DIRECTION_RTL,
		DIRECTION_INHERITED,
	};
	using CaretInfo = Pair<Pair<Rect2, Rect2>, Pair<Direction, Direction>>;

	enum Orientation
	{
		ORIENTATION_HORIZONTAL,
		ORIENTATION_VERTICAL
	};

	enum JustificationFlag
	{
		JUSTIFICATION_NONE = 0,
		JUSTIFICATION_KASHIDA = 1 << 0,
		JUSTIFICATION_WORD_BOUND = 1 << 1,
		JUSTIFICATION_TRIM_EDGE_SPACES = 1 << 2,
		JUSTIFICATION_AFTER_LAST_TAB = 1 << 3,
		JUSTIFICATION_CONSTRAIN_ELLIPSIS = 1 << 4,
		JUSTIFICATION_SKIP_LAST_LINE = 1 << 5,
		JUSTIFICATION_SKIP_LAST_LINE_WITH_VISIBLE_CHARS = 1 << 6,
		JUSTIFICATION_DO_NOT_SKIP_SINGLE_LINE = 1 << 7,
	};

	enum VisibleCharactersBehavior
	{
		VC_CHARS_BEFORE_SHAPING,
		VC_CHARS_AFTER_SHAPING,
		VC_GLYPHS_AUTO,
		VC_GLYPHS_LTR,
		VC_GLYPHS_RTL,
	};

	enum AutowrapMode
	{
		AUTOWRAP_OFF,
		AUTOWRAP_ARBITRARY,
		AUTOWRAP_WORD,
		AUTOWRAP_WORD_SMART
	};

	enum LineBreakFlag
	{
		BREAK_NONE = 0,
		BREAK_MANDATORY = 1 << 0,
		BREAK_WORD_BOUND = 1 << 1,
		BREAK_GRAPHEME_BOUND = 1 << 2,
		BREAK_ADAPTIVE = 1 << 3,
#ifndef DISABLE_DEPRECATED
		BREAK_TRIM_EDGE_SPACES = 1 << 4,
#else
	// RESERVED = 1 << 4,
#endif
		BREAK_TRIM_INDENT = 1 << 5,
		BREAK_TRIM_START_EDGE_SPACES = 1 << 6,
		BREAK_TRIM_END_EDGE_SPACES = 1 << 7,

		BREAK_TRIM_MASK =
			BREAK_TRIM_INDENT | BREAK_TRIM_START_EDGE_SPACES | BREAK_TRIM_END_EDGE_SPACES,
	};

	enum OverrunBehavior
	{
		OVERRUN_NO_TRIMMING,
		OVERRUN_TRIM_CHAR,
		OVERRUN_TRIM_WORD,
		OVERRUN_TRIM_ELLIPSIS,
		OVERRUN_TRIM_WORD_ELLIPSIS,
		OVERRUN_TRIM_ELLIPSIS_FORCE,
		OVERRUN_TRIM_WORD_ELLIPSIS_FORCE,
	};

	enum TextOverrunFlag
	{
		OVERRUN_NO_TRIM = 0,
		OVERRUN_TRIM = 1 << 0,
		OVERRUN_TRIM_WORD_ONLY = 1 << 1,
		OVERRUN_ADD_ELLIPSIS = 1 << 2,
		OVERRUN_ENFORCE_ELLIPSIS = 1 << 3,
		OVERRUN_JUSTIFICATION_AWARE = 1 << 4,
		OVERRUN_SHORT_STRING_ELLIPSIS = 1 << 5,
	};

	enum GraphemeFlag
	{
		GRAPHEME_IS_VALID = 1 << 0,		 // Grapheme is valid.
		GRAPHEME_IS_RTL = 1 << 1,		 // Grapheme is right-to-left.
		GRAPHEME_IS_VIRTUAL = 1 << 2,	 // Grapheme is not part of source string (added by
										 // fit_to_width function, do not affect caret movement).
		GRAPHEME_IS_SPACE = 1 << 3,		 // Is whitespace (for justification and word breaks).
		GRAPHEME_IS_BREAK_HARD = 1 << 4, // Is line break (mandatory break, e.g. "\n").
		GRAPHEME_IS_BREAK_SOFT = 1 << 5, // Is line break (optional break, e.g. space).
		GRAPHEME_IS_TAB = 1 << 6,		 // Is tab or vertical tab.
		GRAPHEME_IS_ELONGATION = 1 << 7, // Elongation (e.g. kashida), grapheme can be duplicated or
										 // truncated to fit line to width.
		GRAPHEME_IS_PUNCTUATION = 1 << 8, // Punctuation, except underscore (can be used as word
										  // break, but not line break or justifiction).
		GRAPHEME_IS_UNDERSCORE = 1 << 9,  // Underscore (can be used as word break).
		GRAPHEME_IS_CONNECTED = 1 << 10,  // Connected to previous grapheme.
		GRAPHEME_IS_SAFE_TO_INSERT_TATWEEL =
			1 << 11, // It is safe to insert a U+0640 before this grapheme for elongation.
		GRAPHEME_IS_EMBEDDED_OBJECT =
			1 << 12, // Grapheme is an object replacement character for the embedded object.
		GRAPHEME_IS_SOFT_HYPHEN = 1 << 13, // Grapheme is a soft hyphen.
	};

	enum Hinting
	{
		HINTING_NONE,
		HINTING_LIGHT,
		HINTING_NORMAL
	};

	enum SubpixelPositioning
	{
		SUBPIXEL_POSITIONING_DISABLED = 0,
		SUBPIXEL_POSITIONING_AUTO = 1,
		SUBPIXEL_POSITIONING_ONE_HALF = 2,
		SUBPIXEL_POSITIONING_ONE_QUARTER = 3,

		SUBPIXEL_POSITIONING_ONE_HALF_MAX_SIZE = 20,
		SUBPIXEL_POSITIONING_ONE_QUARTER_MAX_SIZE = 16,
	};

	enum Feature
	{
		FEATURE_SIMPLE_LAYOUT = 1 << 0,
		FEATURE_BIDI_LAYOUT = 1 << 1,
		FEATURE_VERTICAL_LAYOUT = 1 << 2,
		FEATURE_SHAPING = 1 << 3,
		FEATURE_KASHIDA_JUSTIFICATION = 1 << 4,
		FEATURE_BREAK_ITERATORS = 1 << 5,
		FEATURE_FONT_BITMAP = 1 << 6,
		FEATURE_FONT_DYNAMIC = 1 << 7,
		FEATURE_FONT_MSDF = 1 << 8,
		FEATURE_FONT_SYSTEM = 1 << 9,
		FEATURE_FONT_VARIABLE = 1 << 10,
		FEATURE_CONTEXT_SENSITIVE_CASE_CONVERSION = 1 << 11,
		FEATURE_USE_SUPPORT_DATA = 1 << 12,
		FEATURE_UNICODE_IDENTIFIERS = 1 << 13,
		FEATURE_UNICODE_SECURITY = 1 << 14,
	};

	enum ContourPointTag
	{
		CONTOUR_CURVE_TAG_ON = 0x01,
		CONTOUR_CURVE_TAG_OFF_CONIC = 0x00,
		CONTOUR_CURVE_TAG_OFF_CUBIC = 0x02
	};

	enum SpacingType
	{
		SPACING_GLYPH,
		SPACING_SPACE,
		SPACING_TOP,
		SPACING_BOTTOM,
		SPACING_MAX,
	};

	enum FontStyle
	{
		FONT_BOLD = 1 << 0,
		FONT_ITALIC = 1 << 1,
		FONT_FIXED_WIDTH = 1 << 2,
	};

	enum StructuredTextParser
	{
		STRUCTURED_TEXT_DEFAULT,
		STRUCTURED_TEXT_URI,
		STRUCTURED_TEXT_FILE,
		STRUCTURED_TEXT_EMAIL,
		STRUCTURED_TEXT_LIST,
		STRUCTURED_TEXT_GDSCRIPT,
		STRUCTURED_TEXT_CUSTOM
	};

	enum FixedSizeScaleMode
	{
		FIXED_SIZE_SCALE_DISABLE,
		FIXED_SIZE_SCALE_INTEGER_ONLY,
		FIXED_SIZE_SCALE_ENABLED,
	};

	void _draw_hex_code_box_number(const RID& p_canvas, int64_t p_size, const Vector2& p_pos,
		uint8_t p_index, const Color& p_color) const;

	static double vp_oversampling;
	HashMap<char32_t, char32_t> diacritics_map;
	void _diacritics_map_add(const String& p_from, char32_t p_to);
	void _init_diacritics_map();

#ifndef DISABLE_DEPRECATED
	void _font_draw_glyph_bind_compat_104872(const RID& p_font, const RID& p_canvas, int64_t p_size,
		const Vector2& p_pos, int64_t p_index, const Color& p_color = Color(1, 1, 1)) const;
	void _font_draw_glyph_outline_bind_compat_104872(const RID& p_font, const RID& p_canvas,
		int64_t p_size, int64_t p_outline_size, const Vector2& p_pos, int64_t p_index,
		const Color& p_color = Color(1, 1, 1)) const;
	void _shaped_text_draw_bind_compat_104872(const RID& p_shaped, const RID& p_canvas,
		const Vector2& p_pos, double p_clip_l = -1.0, double p_clip_r = -1.0,
		const Color& p_color = Color(1, 1, 1)) const;
	void _shaped_text_draw_outline_bind_compat_104872(const RID& p_shaped, const RID& p_canvas,
		const Vector2& p_pos, double p_clip_l = -1.0, double p_clip_r = -1.0,
		int64_t p_outline_size = 1, const Color& p_color = Color(1, 1, 1)) const;
	PackedInt32Array _shaped_text_get_word_breaks_bind_compat_90732(const RID& p_shaped,
		uint32_t p_grapheme_flags = GRAPHEME_IS_SPACE | GRAPHEME_IS_PUNCTUATION) const;
	static void _bind_compatibility_methods();
#endif

	static uint32_t get_overrun_flags_from_behavior(OverrunBehavior p_behavior);

	bool has_feature(Feature p_feature) const;
	String get_name() const;
	String get_short_name() const;
	int64_t get_features() const;
	void free_rid(const RID& p_rid);
	bool has(const RID& p_rid);
	bool load_support_data(const String& p_filename);
	String get_support_data_filename() const;
	String get_support_data_info() const;
	bool save_support_data(const String& p_filename) const;
	PackedByteArray get_support_data() const;
	bool is_locale_using_support_data(const String& p_locale) const;
	bool is_locale_right_to_left(const String& p_locale) const;
	int64_t name_to_tag(const String& p_name) const;
	String tag_to_name(int64_t p_tag) const;

	/* Font interface */

	RID create_font();
	RID create_font_linked_variation(const RID& p_font_rid);
	void font_set_data(const RID& p_font_rid, const PackedByteArray& p_data);
	void font_set_data_ptr(const RID& p_font_rid, const uint8_t* p_data_ptr, int64_t p_data_size);
	void font_set_face_index(const RID& p_font_rid, int64_t p_index);
	int64_t font_get_face_index(const RID& p_font_rid) const;
	int64_t font_get_face_count(const RID& p_font_rid) const;
	void font_set_style(const RID& p_font_rid, uint32_t p_style);
	uint32_t font_get_style(const RID& p_font_rid) const;
	void font_set_name(const RID& p_font_rid, const String& p_name);
	String font_get_name(const RID& p_font_rid) const;
	void font_set_style_name(const RID& p_font_rid, const String& p_name);
	String font_get_style_name(const RID& p_font_rid) const;
	void font_set_weight(const RID& p_font_rid, int64_t p_weight);
	int64_t font_get_weight(const RID& p_font_rid) const;
	void font_set_stretch(const RID& p_font_rid, int64_t p_stretch);
	int64_t font_get_stretch(const RID& p_font_rid) const;
	void font_set_antialiasing(const RID& p_font_rid, FontAntialiasing p_antialiasing);
	FontAntialiasing font_get_antialiasing(const RID& p_font_rid) const;
	void font_set_disable_embedded_bitmaps(const RID& p_font_rid, bool p_disable_embedded_bitmaps);
	bool font_get_disable_embedded_bitmaps(const RID& p_font_rid) const;
	void font_set_generate_mipmaps(const RID& p_font_rid, bool p_generate_mipmaps);
	bool font_get_generate_mipmaps(const RID& p_font_rid) const;
	void font_set_multichannel_signed_distance_field(const RID& p_font_rid, bool p_msdf);
	bool font_is_multichannel_signed_distance_field(const RID& p_font_rid) const;
	void font_set_msdf_pixel_range(const RID& p_font_rid, int64_t p_msdf_pixel_range);
	int64_t font_get_msdf_pixel_range(const RID& p_font_rid) const;
	void font_set_msdf_size(const RID& p_font_rid, int64_t p_msdf_size);
	int64_t font_get_msdf_size(const RID& p_font_rid) const;
	void font_set_fixed_size(const RID& p_font_rid, int64_t p_fixed_size);
	int64_t font_get_fixed_size(const RID& p_font_rid) const;
	void font_set_fixed_size_scale_mode(
		const RID& p_font_rid, FixedSizeScaleMode p_fixed_size_scale);
	FixedSizeScaleMode font_get_fixed_size_scale_mode(const RID& p_font_rid) const;
	void font_set_allow_system_fallback(const RID& p_font_rid, bool p_allow_system_fallback);
	bool font_is_allow_system_fallback(const RID& p_font_rid) const;
	void font_clear_system_fallback_cache();
	void font_set_force_autohinter(const RID& p_font_rid, bool p_force_autohinter);
	bool font_is_force_autohinter(const RID& p_font_rid) const;
	void font_set_modulate_color_glyphs(const RID& p_font_rid, bool p_modulate);
	bool font_is_modulate_color_glyphs(const RID& p_font_rid) const;
	int64_t font_get_palette_count(const RID& p_font_rid) const { return 0; }
	String font_get_palette_name(const RID& p_font_rid, int64_t p_index) const { return String(); }
	Vector<Color> font_get_palette_colors(const RID& p_font_rid, int64_t p_index) const { return Vector<Color>(); }
	void font_set_palette_custom_colors(const RID& p_font_rid, const Vector<Color>& p_colors) {}
	Vector<Color> font_get_palette_custom_colors(const RID& p_font_rid) const { return Vector<Color>(); }
	int64_t font_get_used_palette(const RID& p_font_rid) const { return 0; }
	void font_set_used_palette(const RID& p_font_rid, int64_t p_index) {}
	void font_set_hinting(const RID& p_font_rid, Hinting p_hinting);
	Hinting font_get_hinting(const RID& p_font_rid) const;
	void font_set_subpixel_positioning(const RID& p_font_rid, SubpixelPositioning p_subpixel);
	SubpixelPositioning font_get_subpixel_positioning(const RID& p_font_rid) const;
	void font_set_keep_rounding_remainders(const RID& p_font_rid, bool p_keep_rounding_remainders);
	bool font_get_keep_rounding_remainders(const RID& p_font_rid) const;
	void font_set_embolden(const RID& p_font_rid, double p_strength);
	double font_get_embolden(const RID& p_font_rid) const;
	void font_set_spacing(const RID& p_font_rid, SpacingType p_spacing, int64_t p_value);
	int64_t font_get_spacing(const RID& p_font_rid, SpacingType p_spacing) const;
	void font_set_baseline_offset(const RID& p_font_rid, double p_baseline_offset);
	double font_get_baseline_offset(const RID& p_font_rid) const;
	void font_set_transform(const RID& p_font_rid, const Transform2D& p_transform);
	Transform2D font_get_transform(const RID& p_font_rid) const;
	void font_set_oversampling(const RID& p_font_rid, double p_oversampling);
	double font_get_oversampling(const RID& p_font_rid) const;
	Vector<Vector2i> font_get_size_cache_list(const RID& p_font_rid) const { return Vector<Vector2i>(); }
	void font_clear_size_cache(const RID& p_font_rid);
	void font_remove_size_cache(const RID& p_font_rid, const Vector2i& p_size);
	void font_set_ascent(const RID& p_font_rid, int64_t p_size, double p_ascent);
	double font_get_ascent(const RID& p_font_rid, int64_t p_size) const;
	void font_set_descent(const RID& p_font_rid, int64_t p_size, double p_descent);
	double font_get_descent(const RID& p_font_rid, int64_t p_size) const;
	void font_set_underline_position(
		const RID& p_font_rid, int64_t p_size, double p_underline_position);
	double font_get_underline_position(const RID& p_font_rid, int64_t p_size) const;
	void font_set_underline_thickness(
		const RID& p_font_rid, int64_t p_size, double p_underline_thickness);
	double font_get_underline_thickness(const RID& p_font_rid, int64_t p_size) const;
	void font_set_scale(const RID& p_font_rid, int64_t p_size, double p_scale);
	double font_get_scale(const RID& p_font_rid, int64_t p_size) const;
	int64_t font_get_texture_count(const RID& p_font_rid, const Vector2i& p_size) const;
	void font_clear_textures(const RID& p_font_rid, const Vector2i& p_size);
	void font_remove_texture(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_texture_index);
	void font_set_texture_image(const RID& p_font_rid, const Vector2i& p_size,
		int64_t p_texture_index, const Ref<Image>& p_image);
	Ref<Image> font_get_texture_image(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_texture_index) const;
	void font_set_texture_offsets(const RID& p_font_rid, const Vector2i& p_size,
		int64_t p_texture_index, const PackedInt32Array& p_offset) {}
	PackedInt32Array font_get_texture_offsets(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_texture_index) const { return PackedInt32Array(); }
	PackedInt32Array font_get_glyph_list(
		const RID& p_font_rid, const Vector2i& p_size) const { return PackedInt32Array(); }
	void font_clear_glyphs(const RID& p_font_rid, const Vector2i& p_size) {}
	void font_remove_glyph(const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) {}
	Vector2 font_get_glyph_advance(
		const RID& p_font_rid, int64_t p_size, int64_t p_glyph) const;
	void font_set_glyph_advance(
		const RID& p_font_rid, int64_t p_size, int64_t p_glyph, const Vector2& p_advance);
	Vector2 font_get_glyph_offset(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	void font_set_glyph_offset(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph, const Vector2& p_offset);
	Vector2 font_get_glyph_size(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	void font_set_glyph_size(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph, const Vector2& p_gl_size);
	Rect2 font_get_glyph_uv_rect(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	void font_set_glyph_uv_rect(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph, const Rect2& p_uv_rect);
	int64_t font_get_glyph_texture_idx(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	void font_set_glyph_texture_idx(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph, int64_t p_texture_idx);
	RID font_get_glyph_texture_rid(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	Size2 font_get_glyph_texture_size(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	void font_clear_kerning_map(const RID& p_font_rid, int64_t p_size);
	void font_remove_kerning(
		const RID& p_font_rid, int64_t p_size, const Vector2i& p_glyph_pair);
	void font_set_kerning(const RID& p_font_rid, int64_t p_size,
		const Vector2i& p_glyph_pair, const Vector2& p_kerning);
	Vector2 font_get_kerning(
		const RID& p_font_rid, int64_t p_size, const Vector2i& p_glyph_pair) const;
	int64_t font_get_glyph_index(
		const RID& p_font_rid, int64_t p_size, int64_t p_char, int64_t p_variation_selector) const;
	int64_t font_get_char_from_glyph_index(
		const RID& p_font_rid, int64_t p_size, int64_t p_glyph_index) const;
	bool font_has_char(const RID& p_font_rid, int64_t p_char) const;
	String font_get_supported_chars(const RID& p_font_rid) const;
	PackedInt32Array font_get_supported_glyphs(const RID& p_font_rid) const;
	void font_render_range(
		const RID& p_font, const Vector2i& p_size, int64_t p_start, int64_t p_end);
	void font_render_glyph(const RID& p_font_rid, const Vector2i& p_size, int64_t p_index);
	void font_draw_glyph(const RID& p_font, const RID& p_canvas, int64_t p_size,
		const Vector2& p_pos, int64_t p_index, const Color& p_color = Color(1, 1, 1),
		float p_oversampling = 0.0) const;
	void font_draw_glyph_outline(const RID& p_font, const RID& p_canvas, int64_t p_size,
		int64_t p_outline_size, const Vector2& p_pos, int64_t p_index,
		const Color& p_color = Color(1, 1, 1), float p_oversampling = 0.0) const;
	bool font_is_language_supported(const RID& p_font_rid, const String& p_language) const;
	void font_set_language_support_override(
		const RID& p_font_rid, const String& p_language, bool p_supported) {}
	bool font_get_language_support_override(const RID& p_font_rid, const String& p_language) { return false; }
	void font_remove_language_support_override(const RID& p_font_rid, const String& p_language) {}
	PackedStringArray font_get_language_support_overrides(const RID& p_font_rid) { return PackedStringArray(); }
	bool font_is_script_supported(const RID& p_font_rid, const String& p_script) const;
	void font_set_script_support_override(
		const RID& p_font_rid, const String& p_script, bool p_supported) {}
	bool font_get_script_support_override(const RID& p_font_rid, const String& p_script) { return false; }
	void font_remove_script_support_override(const RID& p_font_rid, const String& p_script) {}
	PackedStringArray font_get_script_support_overrides(const RID& p_font_rid) { return PackedStringArray(); }

#ifndef DISABLE_DEPRECATED
	double font_get_global_oversampling() const { return 1.0; }
	void font_set_global_oversampling(double p_oversampling) {}
#endif
	void reference_oversampling_level(double p_oversampling);
	void unreference_oversampling_level(double p_oversampling);

	Vector2 get_hex_code_box_size(int64_t p_size, int64_t p_index) const;
	void draw_hex_code_box(const RID& p_canvas, int64_t p_size, const Vector2& p_pos,
		int64_t p_index, const Color& p_color) const;

	/* Shaped text buffer interface */

	RID create_shaped_text(
		Direction p_direction = DIRECTION_AUTO, Orientation p_orientation = ORIENTATION_HORIZONTAL) { return RID(); }
	void shaped_text_clear(const RID& p_shaped) {}
	RID shaped_text_duplicate(const RID& p_shaped) { return RID(); }
	void shaped_text_set_direction(const RID& p_shaped, Direction p_direction = DIRECTION_AUTO) {}
	Direction shaped_text_get_direction(const RID& p_shaped) const { return DIRECTION_AUTO; }
	Direction shaped_text_get_inferred_direction(const RID& p_shaped) const { return DIRECTION_AUTO; }
	void shaped_text_set_custom_punctuation(const RID& p_shaped, const String& p_punct) {}
	String shaped_text_get_custom_punctuation(const RID& p_shaped) const { return String(); }
	void shaped_text_set_custom_ellipsis(const RID& p_shaped, int64_t p_char) {}
	int64_t shaped_text_get_custom_ellipsis(const RID& p_shaped) const { return 0; }
	void shaped_text_set_orientation(const RID& p_shaped, Orientation p_orientation = ORIENTATION_HORIZONTAL) {}
	Orientation shaped_text_get_orientation(const RID& p_shaped) const { return ORIENTATION_HORIZONTAL; }
	void shaped_text_set_preserve_invalid(const RID& p_shaped, bool p_enabled) {}
	bool shaped_text_get_preserve_invalid(const RID& p_shaped) const { return false; }
	void shaped_text_set_preserve_control(const RID& p_shaped, bool p_enabled) {}
	bool shaped_text_get_preserve_control(const RID& p_shaped) const { return false; }
	void shaped_text_set_spacing(const RID& p_shaped, SpacingType p_spacing, int64_t p_value) {}
	int64_t shaped_text_get_spacing(const RID& p_shaped, SpacingType p_spacing) const { return 0; }
	String shaped_get_text(const RID& p_shaped) const { return String(); }
	int64_t shaped_get_span_count(const RID& p_shaped) const { return 0; }
	String shaped_get_span_text(const RID& p_shaped, int64_t p_index) const { return String(); }
	int64_t shaped_get_run_count(const RID& p_shaped) const { return 0; }
	String shaped_get_run_text(const RID& p_shaped, int64_t p_index) const { return String(); }
	Vector2i shaped_get_run_range(const RID& p_shaped, int64_t p_index) const { return Vector2i(); }
	Vector2i shaped_get_run_glyph_range(const RID& p_shaped, int64_t p_index) const { return Vector2i(); }
	RID shaped_get_run_font_rid(const RID& p_shaped, int64_t p_index) const { return RID(); }
	int shaped_get_run_font_size(const RID& p_shaped, int64_t p_index) const { return 0; }
	String shaped_get_run_language(const RID& p_shaped, int64_t p_index) const { return String(); }
	Direction shaped_get_run_direction(const RID& p_shaped, int64_t p_index) const { return DIRECTION_AUTO; }
	RID shaped_text_substr(const RID& p_shaped, int64_t p_start, int64_t p_length) const { return RID(); }
	RID shaped_text_get_parent(const RID& p_shaped) const { return RID(); }
	double shaped_text_fit_to_width(const RID& p_shaped, double p_width,
		uint32_t p_jst_flags = JUSTIFICATION_WORD_BOUND | JUSTIFICATION_KASHIDA) { return 0.0; }
	double shaped_text_tab_align(const RID& p_shaped, const PackedFloat32Array& p_tab_stops) { return 0.0; }
	bool shaped_text_shape(const RID& p_shaped) { return false; }
	bool shaped_text_update_breaks(const RID& p_shaped) { return false; }
	bool shaped_text_update_justification_ops(const RID& p_shaped) { return false; }
	bool shaped_text_is_ready(const RID& p_shaped) const { return false; }
	bool shaped_text_has_visible_chars(const RID& p_shaped) const;
	const Glyph* shaped_text_get_glyphs(const RID& p_shaped) const { return nullptr; }
	const Glyph* shaped_text_sort_logical(const RID& p_shaped) { return nullptr; }
	int64_t shaped_text_get_glyph_count(const RID& p_shaped) const { return 0; }
	Vector2i shaped_text_get_range(const RID& p_shaped) const { return Vector2i(); }

	PackedInt32Array shaped_text_get_line_breaks_adv(const RID& p_shaped,
		const PackedFloat32Array& p_width, int64_t p_start = 0, bool p_once = true,
		uint32_t p_break_flags = BREAK_MANDATORY | BREAK_WORD_BOUND) const;
	PackedInt32Array shaped_text_get_line_breaks(const RID& p_shaped, double p_width,
		int64_t p_start = 0, uint32_t p_break_flags = BREAK_MANDATORY | BREAK_WORD_BOUND) const;
	PackedInt32Array shaped_text_get_word_breaks(const RID& p_shaped,
		uint32_t p_grapheme_flags = GRAPHEME_IS_SPACE | GRAPHEME_IS_PUNCTUATION,
		uint32_t p_skip_grapheme_flags = GRAPHEME_IS_VIRTUAL) const;
	PackedInt32Array shaped_text_get_character_breaks(const RID& p_shaped) const { return PackedInt32Array(); }
	PackedInt32Array string_get_word_breaks(
		const String& p_string, const String& p_language = "", int64_t p_chars_per_line = 0) const { return PackedInt32Array(); }
	String string_to_upper(const String& p_string, const String& p_language = "") const { return String(); }
	String string_to_lower(const String& p_string, const String& p_language = "") const { return String(); }
	String string_to_title(const String& p_string, const String& p_language = "") const { return String(); }
	int64_t shaped_text_get_trim_pos(const RID& p_shaped) const { return -1; }
	int64_t shaped_text_get_ellipsis_pos(const RID& p_shaped) const { return -1; }
	const Glyph* shaped_text_get_ellipsis_glyphs(const RID& p_shaped) const { return nullptr; }
	int64_t shaped_text_get_ellipsis_glyph_count(const RID& p_shaped) const { return -1; }
	void shaped_text_overrun_trim_to_width(const RID& p_shaped, double p_width, uint32_t p_trim_flags) {}
	Size2 shaped_text_get_size(const RID& p_shaped) const { return Size2(); }
	double shaped_text_get_ascent(const RID& p_shaped) const { return 0.0; }
	double shaped_text_get_descent(const RID& p_shaped) const { return 0.0; }
	double shaped_text_get_width(const RID& p_shaped) const { return 0.0; }
	double shaped_text_get_underline_position(const RID& p_shaped) const { return 0.0; }
	double shaped_text_get_underline_thickness(const RID& p_shaped) const { return 0.0; }
	Direction shaped_text_get_dominant_direction_in_range(
		const RID& p_shaped, int64_t p_start, int64_t p_end) const;
	CaretInfo shaped_text_get_carets(const RID& p_shaped, int64_t p_position) const;
	Vector<Vector2> shaped_text_get_selection(
		const RID& p_shaped, int64_t p_start, int64_t p_end) const;
	int64_t shaped_text_hit_test_grapheme(const RID& p_shaped, double p_coords) const;
	int64_t shaped_text_hit_test_position(const RID& p_shaped, double p_coords) const;
	Vector2 shaped_text_get_grapheme_bounds(const RID& p_shaped, int64_t p_pos) const;
	int64_t shaped_text_next_grapheme_pos(const RID& p_shaped, int64_t p_pos) const;
	int64_t shaped_text_prev_grapheme_pos(const RID& p_shaped, int64_t p_pos) const;
	int64_t shaped_text_next_character_pos(const RID& p_shaped, int64_t p_pos) const;
	int64_t shaped_text_prev_character_pos(const RID& p_shaped, int64_t p_pos) const;
	int64_t shaped_text_closest_character_pos(const RID& p_shaped, int64_t p_pos) const;

	void shaped_text_draw(const RID& p_shaped, const RID& p_canvas, const Vector2& p_pos,
		double p_clip_l = -1.0, double p_clip_r = -1.0, const Color& p_color = Color(1, 1, 1),
		float p_oversampling = 0.0) const;
	void shaped_text_draw_outline(const RID& p_shaped, const RID& p_canvas,
		const Vector2& p_pos, double p_clip_l = -1.0, double p_clip_r = -1.0,
		int64_t p_outline_size = 1, const Color& p_color = Color(1, 1, 1),
		float p_oversampling = 0.0) const;

#ifdef DEBUG_ENABLED
	void debug_print_glyph(int p_idx, const Glyph& p_glyph) const;
	void shaped_text_debug_print(const RID& p_shaped) const;
#endif

#ifndef DISABLE_DEPRECATED
	String format_number(const String& p_string, const String& p_language = "") const;
	String parse_number(const String& p_string, const String& p_language = "") const;
	String percent_sign(const String& p_language = "") const;
#endif // DISABLE_DEPRECATED

	PackedInt32Array string_get_character_breaks(
		const String& p_string, const String& p_language = "") const;
	int64_t is_confusable(const String& p_string, const PackedStringArray& p_dict) const { return -1; }
	bool spoof_check(const String& p_string) const { return false; }
	String strip_diacritics(const String& p_string) const;
	bool is_valid_identifier(const String& p_string) const;
	bool is_valid_letter(uint64_t p_unicode) const;

	static void set_current_drawn_item_oversampling(double p_vp_oversampling)
	{
		vp_oversampling = p_vp_oversampling;
	}

	static double get_current_drawn_item_oversampling() { return vp_oversampling; }

	void cleanup();

	explicit TextServer(Kind p_kind = KIND_DUMMY);
	~TextServer();
};

struct Glyph
{
	int start = -1; // Start offset in the source string.
	int end = -1;	// End offset in the source string.

	uint8_t count = 0;	// Number of glyphs in the grapheme, set in the first glyph only.
	uint8_t repeat = 1; // Draw multiple times in the row.
	uint16_t flags = 0; // Grapheme flags (valid, rtl, virtual), set in the first glyph only.

	float x_off = 0.f; // Offset from the origin of the glyph on baseline.
	float y_off = 0.f;
	float advance =
		0.f; // Advance to the next glyph along baseline(x for horizontal layout, y for vertical).

	RID font_rid;	   // Font resource.
	int font_size = 0; // Font size.
	int32_t index = 0; // Glyph index (font specific) or UTF-32 codepoint (for the invalid glyphs).

	int span_index = -1;

	bool operator==(const Glyph& p_a) const;
	bool operator!=(const Glyph& p_a) const;

	bool operator<(const Glyph& p_a) const;
	bool operator>(const Glyph& p_a) const;
};

using CaretInfo = TextServer::CaretInfo;

namespace TextServerManager
{
// Text server registry state.
struct Data
{
	TextServer* primary = nullptr;
	Vector<TextServer*> servers;
};

inline Data* data = nullptr;

void initialize();
void finalize();
_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

void add_interface(TextServer* p_interface);
void remove_interface(TextServer* p_interface);
int get_interface_count();
TextServer* get_interface(int p_index);
TextServer* find_interface(const String& p_name);

_FORCE_INLINE_ TextServer* get_primary_interface()
{
	return data ? data->primary : nullptr;
}

void set_primary_interface(TextServer* p_primary_interface);
} // namespace TextServerManager

#define TS TextServerManager::get_primary_interface()

/*************************************************************************/

#include "core/os/os.hh"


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

#include "core/os/os.hh"
#include "core/string/ustring.hh"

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
#include "core/io/ip.hh"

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

#endif // SERVERS_TEXT_TEXTURE_THEME_H

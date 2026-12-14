/**************************************************************************/
/*  rendering_rd_storage.cc                                               */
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
#define VOLTAIRE_BACKEND_DRIVERS 1

#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/typedefs.hh"
#include "core/version_generated.gen.h"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/os/condition_variable.hh"
#include "core/os/os.hh"
#include "core/string/ustring.hh"
#include "core/math/vector2.hh"
#include "core/templates/rb_set.hh"
#include "core/io/file_access.hh"
#include "core/io/net_socket.hh"
#include "core/io/packet_peer_dtls.hh"
#include "core/io/packet_peer_udp.hh"
#include "core/io/ip.hh"
#include "servers/display/display_server.hh"
#include "scene/main/scene_tree.hh"

#define ENABLE_SHADER_CACHE 1

// ---------------------------------------------------------------------------
// ShaderRD
// ---------------------------------------------------------------------------

void ShaderRD::_add_stage(const char* p_code, StageType p_stage_type)
{
	Vector<String> lines = String(p_code).split("\n");

	String text;

	int line_count = lines.size();
	for (int i = 0; i < line_count; i++) {
		const String& l = lines[i];
		bool push_chunk = false;

		ShaderStageChunk chunk;

		if (l.begins_with("#VERSION_DEFINES")) {
			tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_VERSION_DEFINES;
			push_chunk = true;
		}
		else if (l.begins_with("#GLOBALS")) {
			switch (p_stage_type) {
			case STAGE_TYPE_VERTEX:
				tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_VERTEX_GLOBALS;
				break;
			case STAGE_TYPE_FRAGMENT:
				tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_FRAGMENT_GLOBALS;
				break;
			case STAGE_TYPE_COMPUTE:
				tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_COMPUTE_GLOBALS;
				break;
			case STAGE_TYPE_RAYGEN:
				tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_RAYGEN_GLOBALS;
				break;
			case STAGE_TYPE_ANY_HIT:
				tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_ANY_HIT_GLOBALS;
				break;
			case STAGE_TYPE_CLOSEST_HIT:
				tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_CLOSEST_HIT_GLOBALS;
				break;
			case STAGE_TYPE_MISS:
				tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_MISS_GLOBALS;
				break;
			case STAGE_TYPE_INTERSECTION:
				tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_INTERSECTION_GLOBALS;
				break;
			default: {
			}
			}

			push_chunk = true;
		}
		else if (l.begins_with("#MATERIAL_UNIFORMS")) {
			tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_MATERIAL_UNIFORMS;
			push_chunk = true;
		}
		else if (l.begins_with("#CODE")) {
			tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_CODE;
			push_chunk = true;
			tuple_get<1>(chunk) =
				l.replace_first("#CODE", String()).remove_char(':').strip_edges().to_upper();
		}
		else if (l.begins_with("#include ")) {
			String include_file = l.replace("#include ", "").strip_edges();
			if (include_file[0] == '"') {
				int end_pos = include_file.find_char('"', 1);
				if (end_pos >= 0) {
					include_file = include_file.substr(1, end_pos - 1);

					String include_code = ShaderIncludeDB::get_built_in_include_file(include_file);
					if (!include_code.is_empty()) {
						// Add these lines into our parse list so we parse them as well.
						Vector<String> include_lines = include_code.split("\n");

						for (int j = include_lines.size() - 1; j >= 0; j--) {
							lines.insert(i + 1, include_lines[j]);
						}

						line_count = lines.size();
					}
					else {
						// Add it in as is.
						text += l + "\n";
					}
				}
				else {
					// Add it in as is.
					text += l + "\n";
				}
			}
			else {
				// Add it in as is.
				text += l + "\n";
			}
		}
		else {
			text += l + "\n";
		}

		if (push_chunk) {
			if (!text.is_empty()) {
				ShaderStageChunk text_chunk;
				tuple_get<0>(text_chunk) = SHADER_STAGE_CHUNK_TEXT;
				tuple_get<2>(text_chunk) = text.utf8();
				stage_templates[p_stage_type].push_back(text_chunk);
				text = String();
			}
			stage_templates[p_stage_type].push_back(chunk);
		}
	}

	if (!text.is_empty()) {
		ShaderStageChunk text_chunk;
		tuple_get<0>(text_chunk) = SHADER_STAGE_CHUNK_TEXT;
		tuple_get<2>(text_chunk) = text.utf8();
		stage_templates[p_stage_type].push_back(text_chunk);
		text = String();
	}
}

void ShaderRD::setup(const StageData& p_data)
{
	if (p_data.is_raytracing) {
		setup_raytracing(p_data.raygen_code, p_data.any_hit_code, p_data.closest_hit_code,
			p_data.miss_code, p_data.intersection_code, p_data.name);
	}
	else {
		setup(p_data.vertex_code, p_data.fragment_code, p_data.compute_code, p_data.name);
	}
}

void ShaderRD::setup(const char* p_vertex_code, const char* p_fragment_code,
	const char* p_compute_code, const char* p_name)
{
	name = p_name;

	if (p_compute_code) {
		_add_stage(p_compute_code, STAGE_TYPE_COMPUTE);
		pipeline_type = RDC::PIPELINE_TYPE_COMPUTE;
	}
	else {
		pipeline_type = RDC::PIPELINE_TYPE_RASTERIZATION;
		if (p_vertex_code) {
			_add_stage(p_vertex_code, STAGE_TYPE_VERTEX);
		}
		if (p_fragment_code) {
			_add_stage(p_fragment_code, STAGE_TYPE_FRAGMENT);
		}
	}

	StringBuilder tohash;
	tohash.append("[GodotVersionNumber]");
	tohash.append(VLTR_VERSION_NUMBER);
	tohash.append("[GodotVersionHash]");
	tohash.append(VLTR_VERSION_HASH);
	tohash.append("[Vertex]");
	tohash.append(p_vertex_code ? p_vertex_code : "");
	tohash.append("[Fragment]");
	tohash.append(p_fragment_code ? p_fragment_code : "");
	tohash.append("[Compute]");
	tohash.append(p_compute_code ? p_compute_code : "");
	tohash.append("[DebugInfo]");
	tohash.append(Engine::is_generate_spirv_debug_info_enabled() ? "1" : "0");

	base_sha256 = tohash.as_string().sha256_text();
}

void ShaderRD::setup_raytracing(const char* p_raygen_code, const char* p_any_hit_code,
	const char* p_closest_hit_code, const char* p_miss_code, const char* p_intersection_code,
	const char* p_name)
{
	name = p_name;

	pipeline_type = RDC::PIPELINE_TYPE_RAYTRACING;
	if (p_raygen_code) {
		_add_stage(p_raygen_code, STAGE_TYPE_RAYGEN);
	}
	if (p_any_hit_code) {
		_add_stage(p_any_hit_code, STAGE_TYPE_ANY_HIT);
	}
	if (p_closest_hit_code) {
		_add_stage(p_closest_hit_code, STAGE_TYPE_CLOSEST_HIT);
	}
	if (p_miss_code) {
		_add_stage(p_miss_code, STAGE_TYPE_MISS);
	}
	if (p_intersection_code) {
		_add_stage(p_intersection_code, STAGE_TYPE_INTERSECTION);
	}

	StringBuilder tohash;
	tohash.append("[GodotVersionNumber]");
	tohash.append(VLTR_VERSION_NUMBER);
	tohash.append("[GodotVersionHash]");
	tohash.append(VLTR_VERSION_HASH);
	tohash.append("[Raygen]");
	tohash.append(p_raygen_code ? p_raygen_code : "");
	tohash.append("[AnyHit]");
	tohash.append(p_any_hit_code ? p_any_hit_code : "");
	tohash.append("[ClosestHit]");
	tohash.append(p_closest_hit_code ? p_closest_hit_code : "");
	tohash.append("[Miss]");
	tohash.append(p_miss_code ? p_miss_code : "");
	tohash.append("[Intersection]");
	tohash.append(p_intersection_code ? p_intersection_code : "");
	tohash.append("[DebugInfo]");
	tohash.append(Engine::is_generate_spirv_debug_info_enabled() ? "1" : "0");

	base_sha256 = tohash.as_string().sha256_text();
}

RID ShaderRD::version_create(bool p_embedded)
{
	// initialize() was never called
	ERR_FAIL_COND_V(group_to_variant_map.is_empty(), RID());

	Version version;
	tuple_get<16>(version) = true;
	tuple_get<15>(version) = false;
	tuple_get<17>(version) = true;
	tuple_get<18>(version) = p_embedded;
	tuple_get<14>(version).clear();
	tuple_get<13>(version).clear();

	tuple_get<0>(version) = memnew(Mutex);
	RID rid = version_owner.make_rid(version);
	{
		MutexLock lock(versions_mutex);
		version_mutexes.insert(rid, tuple_get<0>(version));
	}

	if (p_embedded) {
		MutexLock lock(shader_versions_embedded_set_mutex);
		shader_versions_embedded_set.insert({this, rid});
	}

	return rid;
}

void ShaderRD::_clear_version(Version* p_version, bool p_skip_compilation)
{
	(void)p_skip_compilation;

	// Clear versions if they exist.
	if (!tuple_get<14>(*p_version).is_empty()) {
		for (int i = 0; i < variant_defines.size(); i++) {
			if (tuple_get<14>(*p_version)[i].is_valid()) {
				RD::free_rid(tuple_get<14>(*p_version)[i]);
			}
		}

		tuple_get<14>(*p_version).clear();
		tuple_get<13>(*p_version).clear();
	}
}

void ShaderRD::_build_variant_code(StringBuilder& builder, uint32_t p_variant,
	const Version* p_version, const StageTemplate& p_template)
{
	for (const ShaderStageChunk& chunk : p_template) {
		switch (tuple_get<0>(chunk)) {
		case SHADER_STAGE_CHUNK_VERSION_DEFINES: {
			builder.append("\n"); // make sure defines begin at newline
			builder.append(general_defines.get_data());
			builder.append(tuple_get<1>(variant_defines[p_variant]).get_data());
			for (int j = 0; j < tuple_get<11>(*p_version).size(); j++) {
				builder.append(tuple_get<11>(*p_version)[j].get_data());
			}
			builder.append("\n"); // make sure defines begin at newline
			if (tuple_get<1>(*p_version).size()) {
				builder.append("#define MATERIAL_UNIFORMS_USED\n");
			}
			for (const KeyValue<String, CharString>& E : tuple_get<10>(*p_version)) {
				builder.append(String("#define ") + String(E.key) + "_CODE_USED\n");
			}
			builder.append(String("#define RENDER_DRIVER_") +
						   OS::get_current_rendering_driver_name().to_upper() + "\n");
			builder.append("#define samplerExternalOES sampler2D\n");
			builder.append("#define textureExternalOES texture2D\n");
		} break;
		case SHADER_STAGE_CHUNK_MATERIAL_UNIFORMS: {
			builder.append(
				tuple_get<1>(*p_version).get_data()); // uniforms (same for vertex and fragment)
		} break;
		case SHADER_STAGE_CHUNK_VERTEX_GLOBALS: {
			builder.append(tuple_get<2>(*p_version).get_data()); // vertex globals
		} break;
		case SHADER_STAGE_CHUNK_FRAGMENT_GLOBALS: {
			builder.append(tuple_get<4>(*p_version).get_data()); // fragment globals
		} break;
		case SHADER_STAGE_CHUNK_COMPUTE_GLOBALS: {
			builder.append(tuple_get<3>(*p_version).get_data()); // compute globals
		} break;
		case SHADER_STAGE_CHUNK_RAYGEN_GLOBALS: {
			builder.append(tuple_get<5>(*p_version).get_data()); // raygen globals
		} break;
		case SHADER_STAGE_CHUNK_ANY_HIT_GLOBALS: {
			builder.append(tuple_get<6>(*p_version).get_data()); // any_hit globals
		} break;
		case SHADER_STAGE_CHUNK_CLOSEST_HIT_GLOBALS: {
			builder.append(tuple_get<7>(*p_version).get_data()); // closest_hit globals
		} break;
		case SHADER_STAGE_CHUNK_MISS_GLOBALS: {
			builder.append(tuple_get<8>(*p_version).get_data()); // miss globals
		} break;
		case SHADER_STAGE_CHUNK_INTERSECTION_GLOBALS: {
			builder.append(tuple_get<9>(*p_version).get_data()); // intersection globals
		} break;
		case SHADER_STAGE_CHUNK_CODE: {
			if (tuple_get<10>(*p_version).has(tuple_get<1>(chunk))) {
				builder.append(tuple_get<10>(*p_version)[tuple_get<1>(chunk)].get_data());
			}
		} break;
		case SHADER_STAGE_CHUNK_TEXT: {
			builder.append(tuple_get<2>(chunk).get_data());
		} break;
		}
	}
}

Vector<String> ShaderRD::_build_variant_stage_sources(uint32_t p_variant, CompileData p_data)
{
	if (!variants_enabled[p_variant]) {
		return Vector<String>(); // Variant is disabled, return.
	}

	Vector<String> stage_sources;
	stage_sources.resize(RDC::SHADER_STAGE_MAX);

	if (pipeline_type == RDC::PIPELINE_TYPE_COMPUTE) {
		// Compute stage.
		StringBuilder builder;
		_build_variant_code(
			builder, p_variant, p_data.first, stage_templates[STAGE_TYPE_COMPUTE]);
		stage_sources.write[RDC::SHADER_STAGE_COMPUTE] = builder.as_string();
	}
	else if (pipeline_type == RDC::PIPELINE_TYPE_RAYTRACING) {
		{
			// Raygen stage.
			StringBuilder builder;
			_build_variant_code(
				builder, p_variant, p_data.first, stage_templates[STAGE_TYPE_RAYGEN]);
			stage_sources.write[RDC::SHADER_STAGE_RAYGEN] = builder.as_string();
		}

		{
			// Any hit stage.
			StringBuilder builder;
			_build_variant_code(
				builder, p_variant, p_data.first, stage_templates[STAGE_TYPE_ANY_HIT]);
			stage_sources.write[RDC::SHADER_STAGE_ANY_HIT] = builder.as_string();
		}

		{
			// Closest hit stage.
			StringBuilder builder;
			_build_variant_code(
				builder, p_variant, p_data.first, stage_templates[STAGE_TYPE_CLOSEST_HIT]);
			stage_sources.write[RDC::SHADER_STAGE_CLOSEST_HIT] = builder.as_string();
		}

		{
			// Miss stage.
			StringBuilder builder;
			_build_variant_code(
				builder, p_variant, p_data.first, stage_templates[STAGE_TYPE_MISS]);
			stage_sources.write[RDC::SHADER_STAGE_MISS] = builder.as_string();
		}

		{
			// Intersection stage.
			StringBuilder builder;
			_build_variant_code(
				builder, p_variant, p_data.first, stage_templates[STAGE_TYPE_INTERSECTION]);
			stage_sources.write[RDC::SHADER_STAGE_INTERSECTION] = builder.as_string();
		}
	}
	else {
		{
			// Vertex stage.
			StringBuilder builder;
			_build_variant_code(
				builder, p_variant, p_data.first, stage_templates[STAGE_TYPE_VERTEX]);
			stage_sources.write[RDC::SHADER_STAGE_VERTEX] = builder.as_string();
		}

		{
			// Fragment stage.
			StringBuilder builder;
			_build_variant_code(
				builder, p_variant, p_data.first, stage_templates[STAGE_TYPE_FRAGMENT]);
			stage_sources.write[RDC::SHADER_STAGE_FRAGMENT] = builder.as_string();
		}
	}

	return stage_sources;
}

Vector<String> ShaderRD::version_build_variant_stage_sources(RID p_version, int p_variant)
{
	Version* version = version_owner.get_or_null(p_version);
	ERR_FAIL_NULL_V(version, Vector<String>());

	if (tuple_get<16>(*version)) {
		_initialize_version(version);
	}

	CompileData compile_data(version, variant_to_group[p_variant]);
	return _build_variant_stage_sources(p_variant, compile_data);
}

RenderingServerTypes::ShaderNativeSourceCode ShaderRD::version_get_native_source_code(RID p_version)
{
	Version* version = version_owner.get_or_null(p_version);
	RenderingServerTypes::ShaderNativeSourceCode source_code;
	ERR_FAIL_NULL_V(version, source_code);

	MutexLock lock(*tuple_get<0>(*version));

	source_code.resize(variant_defines.size());

	for (int i = 0; i < source_code.size(); i++) {
		if (pipeline_type == RDC::PIPELINE_TYPE_RASTERIZATION) {
			// Vertex stage.

			StringBuilder builder;
			_build_variant_code(builder, i, version, stage_templates[STAGE_TYPE_VERTEX]);

			RenderingServerTypes::ShaderNativeSourceStage stage;
			stage.first = "vertex";
			stage.second = builder.as_string();

			source_code.write[i].push_back(stage);
		}

		if (pipeline_type == RDC::PIPELINE_TYPE_RASTERIZATION) {
			// Fragment stage.

			StringBuilder builder;
			_build_variant_code(builder, i, version, stage_templates[STAGE_TYPE_FRAGMENT]);

			RenderingServerTypes::ShaderNativeSourceStage stage;
			stage.first = "fragment";
			stage.second = builder.as_string();

			source_code.write[i].push_back(stage);
		}

		if (pipeline_type == RDC::PIPELINE_TYPE_COMPUTE) {
			// Compute stage.

			StringBuilder builder;
			_build_variant_code(builder, i, version, stage_templates[STAGE_TYPE_COMPUTE]);

			RenderingServerTypes::ShaderNativeSourceStage stage;
			stage.first = "compute";
			stage.second = builder.as_string();

			source_code.write[i].push_back(stage);
		}

		if (pipeline_type == RDC::PIPELINE_TYPE_RAYTRACING) {
			// Raygen stage.

			StringBuilder builder;
			_build_variant_code(builder, i, version, stage_templates[STAGE_TYPE_RAYGEN]);

			RenderingServerTypes::ShaderNativeSourceStage stage;
			stage.first = "raygen";
			stage.second = builder.as_string();

			source_code.write[i].push_back(stage);
		}
		if (pipeline_type == RDC::PIPELINE_TYPE_RAYTRACING) {
			// Any hit stage.

			StringBuilder builder;
			_build_variant_code(builder, i, version, stage_templates[STAGE_TYPE_ANY_HIT]);

			RenderingServerTypes::ShaderNativeSourceStage stage;
			stage.first = "any_hit";
			stage.second = builder.as_string();

			source_code.write[i].push_back(stage);
		}
		if (pipeline_type == RDC::PIPELINE_TYPE_RAYTRACING) {
			// Closest hit stage.

			StringBuilder builder;
			_build_variant_code(builder, i, version, stage_templates[STAGE_TYPE_CLOSEST_HIT]);

			RenderingServerTypes::ShaderNativeSourceStage stage;
			stage.first = "closest_hit";
			stage.second = builder.as_string();

			source_code.write[i].push_back(stage);
		}
		if (pipeline_type == RDC::PIPELINE_TYPE_RAYTRACING) {
			// Miss stage.

			StringBuilder builder;
			_build_variant_code(builder, i, version, stage_templates[STAGE_TYPE_MISS]);

			RenderingServerTypes::ShaderNativeSourceStage stage;
			stage.first = "miss";
			stage.second = builder.as_string();

			source_code.write[i].push_back(stage);
		}
		if (pipeline_type == RDC::PIPELINE_TYPE_RAYTRACING) {
			// Intersection stage.

			StringBuilder builder;
			_build_variant_code(builder, i, version, stage_templates[STAGE_TYPE_INTERSECTION]);

			RenderingServerTypes::ShaderNativeSourceStage stage;
			stage.first = "intersection";
			stage.second = builder.as_string();

			source_code.write[i].push_back(stage);
		}
	}

	return source_code;
}

String ShaderRD::version_get_cache_file_relative_path(
	RID p_version, int p_group, const String& p_api_name)
{
	Version* version = version_owner.get_or_null(p_version);
	ERR_FAIL_NULL_V(version, String());

	return _get_cache_file_relative_path(version, p_group, p_api_name);
}

String ShaderRD::_version_get_sha1(Version* p_version) const
{
	StringBuilder hash_build;

	hash_build.append("[uniforms]");
	hash_build.append(tuple_get<1>(*p_version).get_data());
	hash_build.append("[vertex_globals]");
	hash_build.append(tuple_get<2>(*p_version).get_data());
	hash_build.append("[fragment_globals]");
	hash_build.append(tuple_get<4>(*p_version).get_data());
	hash_build.append("[compute_globals]");
	hash_build.append(tuple_get<3>(*p_version).get_data());
	hash_build.append("[raygen_globals]");
	hash_build.append(tuple_get<5>(*p_version).get_data());
	hash_build.append("[any_hit_globals]");
	hash_build.append(tuple_get<6>(*p_version).get_data());
	hash_build.append("[closest_hit_globals]");
	hash_build.append(tuple_get<7>(*p_version).get_data());
	hash_build.append("[miss_globals]");
	hash_build.append(tuple_get<8>(*p_version).get_data());
	hash_build.append("[intersection_globals]");
	hash_build.append(tuple_get<9>(*p_version).get_data());

	Vector<String> code_sections;
	for (const KeyValue<String, CharString>& E : tuple_get<10>(*p_version)) {
		code_sections.push_back(E.key);
	}
	code_sections.sort();

	for (int i = 0; i < code_sections.size(); i++) {
		hash_build.append(String("[code:") + String(code_sections[i]) + "]");
		hash_build.append(tuple_get<10>(*p_version)[code_sections[i]].get_data());
	}
	for (int i = 0; i < tuple_get<11>(*p_version).size(); i++) {
		hash_build.append("[custom_defines:" + itos(i) + "]");
		hash_build.append(tuple_get<11>(*p_version)[i].get_data());
	}

	return hash_build.as_string().sha1_text();
}

static const char* shader_file_header = "GDSC";
static const uint32_t cache_file_version = 4;

String ShaderRD::_get_cache_file_relative_path(
	Version* p_version, int p_group, const String& p_api_name)
{
	String sha1 = _version_get_sha1(p_version);
	return name.path_join(group_sha256[p_group]).path_join(sha1) + "." + p_api_name + ".cache";
}

String ShaderRD::_get_cache_file_path(
	Version* p_version, int p_group, const String& p_api_name, bool p_user_dir)
{
	const String& shader_cache_dir = p_user_dir ? shader_cache_user_dir : shader_cache_res_dir;
	String relative_path = _get_cache_file_relative_path(p_version, p_group, p_api_name);
	return shader_cache_dir.path_join(relative_path);
}

void ShaderRD::_save_to_cache(Version* p_version, int p_group)
{
	ERR_FAIL_COND(!shader_cache_user_dir_valid);
	String api_safe_name = String(RD::get_device_api_name()).validate_filename().to_lower();
	const String& path = _get_cache_file_path(p_version, p_group, api_safe_name, true);
	Ref<FileAccess> f = FileAccess::open(path, FileAccess::WRITE);
	ERR_FAIL_COND(f.is_null());

	PackedByteArray shader_cache_bytes =
		ShaderRD::save_shader_cache_bytes(group_to_variant_map[p_group], tuple_get<13>(*p_version));
	f->store_buffer(shader_cache_bytes);
}

void ShaderRD::_allocate_placeholders(Version* p_version, int p_group)
{
	ERR_FAIL_COND(tuple_get<14>(*p_version).is_empty());

	for (uint32_t i = 0; i < group_to_variant_map[p_group].size(); i++) {
		int variant_id = group_to_variant_map[p_group][i];
		RID shader = RD::shader_create_placeholder();
		{
			tuple_get<14>(*p_version).write[variant_id] = shader;
		}
	}
}

void ShaderRD::_compile_ensure_finished(Version* p_version)
{
	(void)p_version;
}

void ShaderRD::_version_set(Version* p_version, const HashMap<String, String>& p_code,
	const Vector<String>& p_custom_defines)
{
	tuple_get<10>(*p_version).clear();
	for (const KeyValue<String, String>& E : p_code) {
		tuple_get<10>(*p_version)[String(E.key.to_upper())] = E.value.utf8();
	}

	tuple_get<11>(*p_version).clear();
	for (const String& custom_define : p_custom_defines) {
		tuple_get<11>(*p_version).push_back(custom_define.utf8());
	}

	tuple_get<16>(*p_version) = true;
	if (tuple_get<17>(*p_version)) {
		_initialize_version(p_version);
	}
}

void ShaderRD::version_set_code(RID p_version, const HashMap<String, String>& p_code,
	const String& p_uniforms, const String& p_vertex_globals, const String& p_fragment_globals,
	const Vector<String>& p_custom_defines)
{
	ERR_FAIL_COND(pipeline_type != RDC::PIPELINE_TYPE_RASTERIZATION);

	Version* version = version_owner.get_or_null(p_version);
	ERR_FAIL_NULL(version);

	MutexLock lock(*tuple_get<0>(*version));

	_compile_ensure_finished(version);

	tuple_get<2>(*version) = p_vertex_globals.utf8();
	tuple_get<4>(*version) = p_fragment_globals.utf8();
	tuple_get<1>(*version) = p_uniforms.utf8();

	_version_set(version, p_code, p_custom_defines);
}

void ShaderRD::version_set_compute_code(RID p_version, const HashMap<String, String>& p_code,
	const String& p_uniforms, const String& p_compute_globals,
	const Vector<String>& p_custom_defines)
{
	ERR_FAIL_COND(pipeline_type != RDC::PIPELINE_TYPE_COMPUTE);

	Version* version = version_owner.get_or_null(p_version);
	ERR_FAIL_NULL(version);

	MutexLock lock(*tuple_get<0>(*version));

	_compile_ensure_finished(version);

	tuple_get<3>(*version) = p_compute_globals.utf8();
	tuple_get<1>(*version) = p_uniforms.utf8();

	_version_set(version, p_code, p_custom_defines);
}

void ShaderRD::version_set_raytracing_code(RID p_version, const HashMap<String, String>& p_code,
	const String& p_uniforms, const String& p_raygen_globals, const String& p_any_hit_globals,
	const String& p_closest_hit_globals, const String& p_miss_globals,
	const String& p_intersection_globals, const Vector<String>& p_custom_defines)
{
	ERR_FAIL_COND(pipeline_type != RDC::PIPELINE_TYPE_RAYTRACING);

	Version* version = version_owner.get_or_null(p_version);
	ERR_FAIL_NULL(version);

	tuple_get<5>(*version) = p_raygen_globals.utf8();
	tuple_get<6>(*version) = p_any_hit_globals.utf8();
	tuple_get<7>(*version) = p_closest_hit_globals.utf8();
	tuple_get<8>(*version) = p_miss_globals.utf8();
	tuple_get<9>(*version) = p_intersection_globals.utf8();
	tuple_get<1>(*version) = p_uniforms.utf8();

	_version_set(version, p_code, p_custom_defines);
}

bool ShaderRD::version_is_valid(RID p_version)
{
	Version* version = version_owner.get_or_null(p_version);
	ERR_FAIL_NULL_V(version, false);

	MutexLock lock(*tuple_get<0>(*version));

	if (tuple_get<16>(*version)) {
		_initialize_version(version);
	}

	return tuple_get<15>(*version);
}

bool ShaderRD::version_free(RID p_version)
{
	if (version_owner.owns(p_version)) {
		{
			MutexLock lock(versions_mutex);
			version_mutexes.erase(p_version);
		}

		Version* version = version_owner.get_or_null(p_version);
		if (tuple_get<18>(*version)) {
			MutexLock lock(shader_versions_embedded_set_mutex);
			shader_versions_embedded_set.erase({this, p_version});
		}

		tuple_get<0>(*version)->lock();
		_clear_version(version);
		version_owner.free(p_version);
		tuple_get<0>(*version)->unlock();
		memdelete(tuple_get<0>(*version));
	}
	else {
		return false;
	}

	return true;
}

void ShaderRD::set_variant_enabled(int p_variant, bool p_enabled)
{
	ERR_FAIL_COND(version_owner.get_rid_count() > 0); // versions exist
	ERR_FAIL_INDEX(p_variant, variants_enabled.size());
	variants_enabled.write[p_variant] = p_enabled;
}

bool ShaderRD::is_variant_enabled(int p_variant) const
{
	ERR_FAIL_INDEX_V(p_variant, variants_enabled.size(), false);
	return variants_enabled[p_variant];
}

int64_t ShaderRD::get_variant_count() const { return variants_enabled.size(); }

int ShaderRD::get_variant_to_group(int p_variant) const { return variant_to_group[p_variant]; }

void ShaderRD::enable_group(int p_group)
{
	ERR_FAIL_INDEX(p_group, group_enabled.size());

	if (group_enabled[p_group]) {
		// Group already enabled, do nothing.
		return;
	}

	group_enabled.write[p_group] = true;

	// Replace any already-allocated placeholders in this group; untouched variants compile lazily.
	const LocalVector<int>& group_variants = group_to_variant_map[p_group];
	for (const RID& version_rid : version_owner.get_owned_list()) {
		Version* version = version_owner.get_or_null(version_rid);
		tuple_get<0>(*version)->lock();
		if (!tuple_get<16>(*version) && !tuple_get<14>(*version).is_empty()) {
			CompileData compile_data(version, p_group);
			for (uint32_t i = 0; i < group_variants.size(); i++) {
				int vid = group_variants[i];
				if (tuple_get<14>(*version)[vid].is_valid() &&
					tuple_get<13>(*version)[vid].is_empty()) {
					_compile_variant(i, compile_data);
				}
			}
		}
		tuple_get<0>(*version)->unlock();
	}
}

bool ShaderRD::is_group_enabled(int p_group) const { return group_enabled[p_group]; }

int64_t ShaderRD::get_group_count() const { return group_enabled.size(); }

const LocalVector<int>& ShaderRD::get_group_to_variants(int p_group) const
{
	return group_to_variant_map[p_group];
}

const String& ShaderRD::get_name() const { return name; }

const Vector<uint64_t>& ShaderRD::get_dynamic_buffers() const { return dynamic_buffers; }

bool ShaderRD::shader_cache_cleanup_on_start = false;

ShaderRD::ShaderRD()
{
	// Do not feel forced to use this, in most cases it makes little to no difference.
	bool use_32_threads = false;
	if (RD::get_device_vendor_name() == "NVIDIA") {
		use_32_threads = true;
	}
	String base_compute_define_text;
	if (use_32_threads) {
		base_compute_define_text = "\n#define NATIVE_LOCAL_GROUP_SIZE 32\n#define "
								   "NATIVE_LOCAL_SIZE_2D_X 8\n#define NATIVE_LOCAL_SIZE_2D_Y 4\n";
	}
	else {
		base_compute_define_text = "\n#define NATIVE_LOCAL_GROUP_SIZE 64\n#define "
								   "NATIVE_LOCAL_SIZE_2D_X 8\n#define NATIVE_LOCAL_SIZE_2D_Y 8\n";
	}

	base_compute_defines = base_compute_define_text.ascii();
}

ShaderRD::ShaderRD(const StageData& p_data) : ShaderRD()
{
	setup(p_data);
}

void ShaderRD::initialize(const Vector<String>& p_variant_defines, const String& p_general_defines,
	const Vector<RD::PipelineImmutableSampler>& p_immutable_samplers,
	const Vector<uint64_t>& p_dynamic_buffers)
{
	ERR_FAIL_COND(variant_defines.size());
	ERR_FAIL_COND(p_variant_defines.is_empty());

	general_defines = p_general_defines.utf8();
	immutable_samplers = p_immutable_samplers;
	dynamic_buffers = p_dynamic_buffers;

	// When initialized this way, there is just one group and its always enabled.
	group_to_variant_map.insert(0, LocalVector<int>{});
	group_enabled.push_back(true);

	for (int i = 0; i < p_variant_defines.size(); i++) {
		variant_defines.push_back(make_variant_define(0, p_variant_defines[i], true));
		variants_enabled.push_back(true);
		variant_to_group.push_back(0);
		group_to_variant_map[0].push_back(i);
	}

	if (!shader_cache_user_dir.is_empty() || !shader_cache_res_dir.is_empty()) {
		group_sha256.resize(1);
		_initialize_cache();
	}
}

void ShaderRD::_initialize_cache()
{
	shader_cache_user_dir_valid = !shader_cache_user_dir.is_empty();
	shader_cache_res_dir_valid = !shader_cache_res_dir.is_empty();
	if (!shader_cache_user_dir_valid) {
		return;
	}

	for (const KeyValue<int, LocalVector<int>>& E : group_to_variant_map) {
		StringBuilder hash_build;

		hash_build.append("[base_hash]");
		hash_build.append(base_sha256);
		hash_build.append("[general_defines]");
		hash_build.append(general_defines.get_data());
		hash_build.append("[group_id]");
		hash_build.append(itos(E.key));
		for (uint32_t i = 0; i < E.value.size(); i++) {
			hash_build.append("[variant_defines:" + itos(E.value[i]) + "]");
			hash_build.append(tuple_get<1>(variant_defines[E.value[i]]).get_data());
		}

		for (const uint64_t dyn_buffer : dynamic_buffers) {
			hash_build.append("[dynamic_buffer]");
			hash_build.append(uitos(dyn_buffer));
		}

		group_sha256[E.key] = hash_build.as_string().sha256_text();

		if (!shader_cache_user_dir.is_empty()) {
			// Validate if it's possible to write to all the directories required by in the user
			// directory.
			Ref<DirAccess> d = DirAccess::open(shader_cache_user_dir);
			if (d.is_null()) {
				shader_cache_user_dir_valid = false;
				ERR_FAIL_MSG(
					vformat("Unable to open shader cache directory at %s.", shader_cache_user_dir));
			}

			if (d->change_dir(name) != OK) {
				Error err = d->make_dir(name);
				if (err != OK) {
					shader_cache_user_dir_valid = false;
					ERR_FAIL_MSG(vformat("Unable to create shader cache directory %s at %s.", name,
						shader_cache_user_dir));
				}

				d->change_dir(name);
			}

			if (d->change_dir(group_sha256[E.key]) != OK) {
				Error err = d->make_dir(group_sha256[E.key]);
				if (err != OK) {
					shader_cache_user_dir_valid = false;
					ERR_FAIL_MSG(vformat("Unable to create shader cache directory %s/%s at %s.",
						name, group_sha256[E.key], shader_cache_user_dir));
				}
			}
		}

		print_verbose(
			"Shader '" + name + "' (group " + itos(E.key) + ") SHA256: " + group_sha256[E.key]);
	}
}

// Same as above, but allows specifying shader compilation groups.
void ShaderRD::initialize(const Vector<VariantDefine>& p_variant_defines,
	const String& p_general_defines,
	const Vector<RD::PipelineImmutableSampler>& p_immutable_samplers,
	const Vector<uint64_t>& p_dynamic_buffers)
{
	ERR_FAIL_COND(variant_defines.size());
	ERR_FAIL_COND(p_variant_defines.is_empty());

	general_defines = p_general_defines.utf8();
	immutable_samplers = p_immutable_samplers;
	dynamic_buffers = p_dynamic_buffers;

	int max_group_id = 0;

	for (int i = 0; i < p_variant_defines.size(); i++) {
		// Fill variant array.
		variant_defines.push_back(p_variant_defines[i]);
		variants_enabled.push_back(true);
		variant_to_group.push_back(tuple_get<0>(p_variant_defines[i]));

		// Map variant array index to group id, so we can iterate over groups later.
		if (!group_to_variant_map.has(tuple_get<0>(p_variant_defines[i]))) {
			group_to_variant_map.insert(tuple_get<0>(p_variant_defines[i]), LocalVector<int>{});
		}
		group_to_variant_map[tuple_get<0>(p_variant_defines[i])].push_back(i);

		// Track max size.
		if (tuple_get<0>(p_variant_defines[i]) > max_group_id) {
			max_group_id = tuple_get<0>(p_variant_defines[i]);
		}
	}

	// Set all to groups to false, then enable those that should be default.
	group_enabled.resize_initialized(max_group_id + 1);
	bool* enabled_ptr = group_enabled.ptrw();
	for (int i = 0; i < p_variant_defines.size(); i++) {
		if (tuple_get<2>(p_variant_defines[i])) {
			enabled_ptr[tuple_get<0>(p_variant_defines[i])] = true;
		}
	}

	if (!shader_cache_user_dir.is_empty()) {
		group_sha256.resize(max_group_id + 1);
		_initialize_cache();
	}
}

void ShaderRD::shaders_embedded_set_lock() { shader_versions_embedded_set_mutex.lock(); }

const ShaderRD::ShaderVersionPairSet& ShaderRD::shaders_embedded_set_get()
{
	return shader_versions_embedded_set;
}

void ShaderRD::shaders_embedded_set_unlock() { shader_versions_embedded_set_mutex.unlock(); }

void ShaderRD::set_shader_cache_user_dir(const String& p_dir) { shader_cache_user_dir = p_dir; }

const String& ShaderRD::get_shader_cache_user_dir() { return shader_cache_user_dir; }

void ShaderRD::set_shader_cache_res_dir(const String& p_dir) { shader_cache_res_dir = p_dir; }

const String& ShaderRD::get_shader_cache_res_dir() { return shader_cache_res_dir; }

void ShaderRD::set_shader_cache_save_compressed(bool p_enable)
{
	shader_cache_save_compressed = p_enable;
}

void ShaderRD::set_shader_cache_save_compressed_zstd(bool p_enable)
{
	shader_cache_save_compressed_zstd = p_enable;
}

void ShaderRD::set_shader_cache_save_debug(bool p_enable) { shader_cache_save_debug = p_enable; }

Vector<RDC::ShaderStageSPIRVData> ShaderRD::compile_stages(
	const Vector<String>& p_stage_sources, const Vector<uint64_t>& p_dynamic_buffers)
{
	RDC::ShaderStageSPIRVData stage = {RDC::SHADER_STAGE_MAX, {}};
	Vector<RDC::ShaderStageSPIRVData> stages;
	String error;
	RDC::ShaderStage compilation_failed_stage = RDC::SHADER_STAGE_MAX;
	bool compilation_failed = false;
	for (int64_t i = 0; i < p_stage_sources.size() && !compilation_failed; i++) {
		if (p_stage_sources[i].is_empty()) {
			continue;
		}

		stage.second.first = RD::shader_compile_spirv_from_source(
			RDC::ShaderStage(i), p_stage_sources[i], RDC::SHADER_LANGUAGE_GLSL, &error);
		stage.second.second = p_dynamic_buffers;
		stage.first = RDC::ShaderStage(i);
		if (!stage.second.first.is_empty()) {
			stages.push_back(stage);

		}
		else {
			compilation_failed_stage = RDC::ShaderStage(i);
			compilation_failed = true;
		}
	}

	if (compilation_failed) {
		ERR_PRINT(
			"Error compiling " +
			String(compilation_failed_stage == RDC::SHADER_STAGE_COMPUTE
					   ? "Compute "
					   : (compilation_failed_stage == RDC::SHADER_STAGE_VERTEX ? "Vertex"
																			   : "Fragment")) +
			" shader.");
		ERR_PRINT(error);

#ifdef DEBUG_ENABLED
		ERR_PRINT("code:\n" + p_stage_sources[compilation_failed_stage].get_with_code_lines());
#endif

		return Vector<RDC::ShaderStageSPIRVData>();
	}
	else {
		return stages;
	}
}

PackedByteArray ShaderRD::save_shader_cache_bytes(
	const LocalVector<int>& p_variants, const Vector<Vector<uint8_t>>& p_variant_data)
{
	uint32_t variant_count = p_variants.size();
	PackedByteArray bytes;
	int64_t total_size = 0;
	total_size += 4 + sizeof(uint32_t) * 2;
	for (uint32_t i = 0; i < variant_count; i++) {
		total_size += sizeof(uint32_t) + p_variant_data[p_variants[i]].size();
	}

	bytes.resize(total_size);

	uint8_t* bytes_ptr = bytes.ptrw();
	memcpy(bytes_ptr, shader_file_header, 4);
	bytes_ptr += 4;

	*(uint32_t*)(bytes_ptr) = cache_file_version;
	bytes_ptr += sizeof(uint32_t);

	*(uint32_t*)(bytes_ptr) = variant_count;
	bytes_ptr += sizeof(uint32_t);

	for (uint32_t i = 0; i < variant_count; i++) {
		int variant_id = p_variants[i];
		*(uint32_t*)(bytes_ptr) = uint32_t(p_variant_data[variant_id].size());
		bytes_ptr += sizeof(uint32_t);

		memcpy(bytes_ptr, p_variant_data[variant_id].ptr(), p_variant_data[variant_id].size());
		bytes_ptr += p_variant_data[variant_id].size();
	}

	DEV_ASSERT((bytes.ptrw() + bytes.size()) == bytes_ptr);
	return bytes;
}

String ShaderRD::shader_cache_user_dir;
String ShaderRD::shader_cache_res_dir;
bool ShaderRD::shader_cache_save_compressed = true;
bool ShaderRD::shader_cache_save_compressed_zstd = true;
bool ShaderRD::shader_cache_save_debug = true;

ShaderRD::~ShaderRD()
{
	if (version_owner.get_rid_count() > 0) {
		ERR_PRINT(itos(version_owner.get_rid_count()) + " shaders of type " + String("ShaderRD") +
				  " were never freed");
		LocalVector<RID> remaining = version_owner.get_owned_list();
		for (const RID& E : remaining) {
			Version* v = version_owner.get_or_null(E);
			if (v) {
				_clear_version(v, true);
			}
			version_owner.free(E);
		}
	}
}

void ShaderRD::_compile_version_start(ShaderRD::Version* p_version, int p_group)

{
	// If not using background worker threads, compilation can run directly here or in
	// _compile_version_end
}

void ShaderRD::_compile_version_end(ShaderRD::Version* p_version, int p_group)
{
	ERR_FAIL_COND(!group_to_variant_map.has(p_group));
	const LocalVector<int>& group_variants = group_to_variant_map[p_group];

	CompileData compile_data(p_version, p_group);

	for (uint32_t i = 0; i < group_variants.size(); i++) {
		_compile_variant(i, compile_data);
	}

	bool all_ok = true;
	for (uint32_t i = 0; i < group_variants.size(); i++) {
		int variant_idx = group_variants[i];
		if (variants_enabled[variant_idx] && tuple_get<14>(*p_version)[variant_idx].is_null()) {
			all_ok = false;
			break;
		}
	}

	if (all_ok) {
		tuple_get<15>(*p_version) = true;
	}
}

void ShaderRD::_initialize_version(ShaderRD::Version* p_version)
{
	_clear_version(p_version);

	tuple_get<15>(*p_version) = true;
	tuple_get<16>(*p_version) = false;
	tuple_get<17>(*p_version) = false;

	tuple_get<14>(*p_version).resize_initialized(variant_defines.size());
	tuple_get<13>(*p_version).resize(variant_defines.size());
}

void ShaderRD::_compile_variant(uint32_t p_variant, CompileData p_data)
{
	uint32_t variant = group_to_variant_map[p_data.second][p_variant];
	if (!variants_enabled[variant]) {
		return; // Variant is disabled, return.
	}

	Vector<String> variant_stage_sources = _build_variant_stage_sources(variant, p_data);
	Vector<RDC::ShaderStageSPIRVData> variant_stages =
		compile_stages(variant_stage_sources, dynamic_buffers);
	ERR_FAIL_COND(variant_stages.is_empty());

	Vector<uint8_t> shader_data =
		RD::shader_compile_binary_from_spirv(variant_stages, name + ":" + itos(variant));
	ERR_FAIL_COND(shader_data.is_empty());

	{
		tuple_get<14>(*p_data.first).write[variant] =
			RD::shader_create_from_bytecode(shader_data, tuple_get<14>(*p_data.first)[variant]);
		tuple_get<13>(*p_data.first).write[variant] = shader_data;
	}
}

#define FORCE_SEPARATE_PRESENT_QUEUE 0
#define PRINT_FRAMEBUFFER_FORMAT 0

#define ERR_RENDER_THREAD_MSG                                                                      \
	String("This function (") + String(__func__) +                                                 \
		String(") can only be called from the render thread. ")
#define ERR_RENDER_THREAD_GUARD()                                                                  \
	ERR_FAIL_COND_MSG(data->render_thread_id != Thread::get_caller_id(), ERR_RENDER_THREAD_MSG);
#define ERR_RENDER_THREAD_GUARD_V(m_ret)                                                           \
	ERR_FAIL_COND_V_MSG(                                                                           \
		data->render_thread_id != Thread::get_caller_id(), (m_ret), ERR_RENDER_THREAD_MSG);

// ---------------------------------------------------------------------------
// RenderingDevice
// ---------------------------------------------------------------------------

static String _get_device_vendor_name(const RenderingContextDriver::Device& p_device)
{
	switch (p_device.vendor) {
	case RenderingContextDriver::Vendor::VENDOR_AMD:
		return "AMD";
	case RenderingContextDriver::Vendor::VENDOR_IMGTEC:
		return "ImgTec";
	case RenderingContextDriver::Vendor::VENDOR_APPLE:
		return "Apple";
	case RenderingContextDriver::Vendor::VENDOR_NVIDIA:
		return "NVIDIA";
	case RenderingContextDriver::Vendor::VENDOR_ARM:
		return "ARM";
	case RenderingContextDriver::Vendor::VENDOR_MICROSOFT:
		return "Microsoft";
	case RenderingContextDriver::Vendor::VENDOR_QUALCOMM:
		return "Qualcomm";
	case RenderingContextDriver::Vendor::VENDOR_INTEL:
		return "Intel";
	default:
		return "Unknown";
	}
}

static String _get_device_type_name(const RenderingContextDriver::Device& p_device)
{
	switch (p_device.type) {
	case RenderingContextDriver::DEVICE_TYPE_INTEGRATED_GPU:
		return "Integrated";
	case RenderingContextDriver::DEVICE_TYPE_DISCRETE_GPU:
		return "Discrete";
	case RenderingContextDriver::DEVICE_TYPE_VIRTUAL_GPU:
		return "Virtual";
	case RenderingContextDriver::DEVICE_TYPE_CPU:
		return "CPU";
	case RenderingContextDriver::DEVICE_TYPE_OTHER:
	default:
		return "Other";
	}
}

static uint32_t _get_device_type_score(const RenderingContextDriver::Device& p_device)
{
	static const bool prefer_integrated = OS::get_user_prefers_integrated_gpu();
	switch (p_device.type) {
	case RenderingContextDriver::DEVICE_TYPE_INTEGRATED_GPU:
		return prefer_integrated ? 5 : 4;
	case RenderingContextDriver::DEVICE_TYPE_DISCRETE_GPU:
		return prefer_integrated ? 4 : 5;
	case RenderingContextDriver::DEVICE_TYPE_VIRTUAL_GPU:
		return 3;
	case RenderingContextDriver::DEVICE_TYPE_CPU:
		return 2;
	case RenderingContextDriver::DEVICE_TYPE_OTHER:
	default:
		return 1;
	}
}

// When true, the command graph will attempt to reorder the rendering commands submitted by the user
// based on the dependencies detected from the commands automatically. This should improve rendering
// performance in most scenarios at the cost of some extra CPU overhead.
//
// This behavior can be disabled if it's suspected that the graph is not detecting dependencies
// correctly and more control over the order of the commands is desired (e.g. debugging).

#define RENDER_GRAPH_REORDER 1

// Synchronization barriers are issued between the graph's levels only with the necessary amount of
// detail to achieve the correct result. If it's suspected that the graph is not doing this
// correctly, full barriers can be issued instead that will block all types of operations between
// the synchronization levels. This setting will have a very negative impact on performance when
// enabled, so it's only intended for debugging purposes.

#define RENDER_GRAPH_FULL_BARRIERS 0

// The command graph can automatically issue secondary command buffers and record them on background
// threads when they reach an arbitrary size threshold. This can be very beneficial towards reducing
// the time the main thread takes to record all the rendering commands. However, this setting is not
// enabled by default as it's been shown to cause some strange issues with certain IHVs that have
// yet to be understood.

#define SECONDARY_COMMAND_BUFFERS_PER_FRAME 0

void RenderingDevice::_add_dependency(RID p_id, RID p_depends_on)
{
	HashSet<RID>* set = data->dependency_map.getptr(p_depends_on);
	if (set == nullptr) {
		set = &data->dependency_map.insert(p_depends_on, HashSet<RID>())->value;
	}
	set->insert(p_id);

	set = data->reverse_dependency_map.getptr(p_id);
	if (set == nullptr) {
		set = &data->reverse_dependency_map.insert(p_id, HashSet<RID>())->value;
	}
	set->insert(p_depends_on);
}

void RenderingDevice::_remove_dependency(RID p_id, RID p_depends_on)
{
	HashSet<RID>* set = data->dependency_map.getptr(p_depends_on);
	if (set != nullptr) {
		set->erase(p_id);
	}

	set = data->reverse_dependency_map.getptr(p_id);
	if (set != nullptr) {
		set->erase(p_depends_on);
	}
}

void RenderingDevice::_free_dependencies(RID p_id)
{
	Vector<RID> dependencies_to_free;

	{
		MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

		// Direct dependencies must be freed.
		HashMap<RID, HashSet<RID>>::Iterator E = data->dependency_map.find(p_id);
		if (E) {
			for (const RID& dep : E->value) {
				if (dep.is_valid()) {
					dependencies_to_free.push_back(dep);
				}
			}
			data->dependency_map.remove(E);
		}

		// Reverse dependencies must be unreferenced.
		E = data->reverse_dependency_map.find(p_id);
		if (E) {
			for (const RID& F : E->value) {
				HashMap<RID, HashSet<RID>>::Iterator G = data->dependency_map.find(F);
				if (G && G->value.has(p_id)) {
					G->value.erase(p_id);
				}
			}

			data->reverse_dependency_map.remove(E);
		}
	}

	for (const RID& dep : dependencies_to_free) {
		free_rid(dep);
	}
}

Vector<uint8_t> RenderingDevice::shader_compile_spirv_from_source(RDC::ShaderStage p_stage,
	const String& p_source_code, RDC::ShaderLanguage p_language, String* r_error,
	bool p_allow_cache)
{
	switch (p_language) {
#ifdef MODULE_GLSLANG_ENABLED
	case RDC::ShaderLanguage::SHADER_LANGUAGE_GLSL: {
		RDC::ShaderLanguageVersion language_version =
			data->driver->get_shader_container_format().get_shader_language_version();
		RDC::ShaderSpirvVersion spirv_version =
			data->driver->get_shader_container_format().get_shader_spirv_version();
		return compile_glslang_shader(p_stage, ShaderIncludeDB::parse_include_files(p_source_code),
			language_version, spirv_version, r_error);
	}
#endif
	default:
		ERR_FAIL_V_MSG(Vector<uint8_t>(), "Shader language is not supported.");
	}
}

RenderingDevice::Buffer* RenderingDevice::_get_buffer_from_owner(RID p_buffer)
{
	Buffer* buffer = nullptr;
	if (data->vertex_buffer_owner.owns(p_buffer)) {
		buffer = data->vertex_buffer_owner.get_or_null(p_buffer);
	}
	else if (data->index_buffer_owner.owns(p_buffer)) {
		buffer = data->index_buffer_owner.get_or_null(p_buffer);
	}
	else if (data->uniform_buffer_owner.owns(p_buffer)) {
		buffer = data->uniform_buffer_owner.get_or_null(p_buffer);
	}
	else if (data->texture_buffer_owner.owns(p_buffer)) {
		buffer = data->texture_buffer_owner.get_or_null(p_buffer);
	}
	else if (data->storage_buffer_owner.owns(p_buffer)) {
		buffer = data->storage_buffer_owner.get_or_null(p_buffer);
	}
	return buffer;
}

Error RenderingDevice::_buffer_initialize(
	Buffer* p_buffer, Span<uint8_t> p_data, uint32_t p_required_align)
{
	uint32_t transfer_worker_offset;
	TransferWorker* transfer_worker =
		_acquire_transfer_worker(p_data.size(), p_required_align, transfer_worker_offset);
	p_buffer->transfer_worker_index = transfer_worker->index;

	{
		MutexLock lock(transfer_worker->operations_mutex);
		p_buffer->transfer_worker_operation = ++transfer_worker->operations_counter;
	}

	// Copy to the worker's staging buffer.
	uint8_t* data_ptr = data->driver->buffer_map(transfer_worker->staging_buffer);
	ERR_FAIL_NULL_V(data_ptr, ERR_CANT_CREATE);

	memcpy(data_ptr + transfer_worker_offset, p_data.ptr(), p_data.size());
	data->driver->buffer_unmap(transfer_worker->staging_buffer);

	// Copy from the staging buffer to the real buffer.
	RDD::BufferCopyRegion region;
	region.src_offset = transfer_worker_offset;
	region.dst_offset = 0;
	region.size = p_data.size();
	data->driver->command_copy_buffer(transfer_worker->command_buffer,
		transfer_worker->staging_buffer, p_buffer->driver_id, region);

	_release_transfer_worker(transfer_worker);

	return OK;
}

Error RenderingDevice::_insert_staging_block(StagingBuffers& p_staging_buffers)
{
	StagingBufferBlock block;

	block.first.first = data->driver->buffer_create(tuple_get<2>(p_staging_buffers),
		tuple_get<4>(p_staging_buffers), RDD::MEMORY_ALLOCATION_TYPE_CPU, data->frames_drawn);
	ERR_FAIL_COND_V(!block.first.first, ERR_CANT_CREATE);

	block.second.first = 0;
	block.second.second = 0;
	block.first.second = data->driver->buffer_map(block.first.first);

	if (block.first.second == nullptr) {
		data->driver->buffer_free(block.first.first);
		return ERR_CANT_CREATE;
	}

	tuple_get<0>(p_staging_buffers).insert(tuple_get<1>(p_staging_buffers), block);
	return OK;
}

Error RenderingDevice::_staging_buffer_allocate(StagingBuffers& p_staging_buffers,
	uint32_t p_amount, uint32_t p_required_align, uint32_t& r_alloc_offset, uint32_t& r_alloc_size,
	StagingRequiredAction& r_required_action, bool p_can_segment)
{
	// Determine a block to use.

	r_alloc_size = p_amount;
	r_required_action = STAGING_REQUIRED_ACTION_NONE;

	while (true) {
		r_alloc_offset = 0;

		// See if we can use current block.
		if (tuple_get<0>(p_staging_buffers)[tuple_get<1>(p_staging_buffers)].second.first == data->frames_drawn) {
			// We used this block this frame, let's see if there is still room.

			uint32_t write_from = tuple_get<0>(p_staging_buffers)[tuple_get<1>(p_staging_buffers)].second.second;

			{
				uint32_t align_remainder = write_from % p_required_align;
				if (align_remainder != 0) {
					write_from += p_required_align - align_remainder;
				}
			}

			int32_t available_bytes = int32_t(tuple_get<2>(p_staging_buffers)) - int32_t(write_from);

			if ((int32_t)p_amount < available_bytes) {
				// All is good, we should be ok, all will fit.
				r_alloc_offset = write_from;
			}
			else if (p_can_segment && available_bytes >= (int32_t)p_required_align) {
				// Ok all won't fit but at least we can fit a chunkie.
				// All is good, update what needs to be written to.
				r_alloc_offset = write_from;
				r_alloc_size = available_bytes - (available_bytes % p_required_align);

			}
			else {
				// Can't fit it into this buffer.
				// Will need to try next buffer.

				tuple_get<1>(p_staging_buffers) =
					(tuple_get<1>(p_staging_buffers) + 1) % tuple_get<0>(p_staging_buffers).size();

				// Before doing anything, though, let's check that we didn't manage to fill all
				// blocks. Possible in a single frame.
				if (tuple_get<0>(p_staging_buffers)[tuple_get<1>(p_staging_buffers)].second.first ==
					data->frames_drawn) {
					// Guess we did.. ok, let's see if we can insert a new block.
					if ((uint64_t)tuple_get<0>(p_staging_buffers).size() * tuple_get<2>(p_staging_buffers) <
						tuple_get<3>(p_staging_buffers)) {
						// We can, so we are safe.
						Error err = _insert_staging_block(p_staging_buffers);
						if (err) {
							return err;
						}
						// Claim for this frame.
						tuple_get<0>(p_staging_buffers).write[tuple_get<1>(p_staging_buffers)].second.first =
							data->frames_drawn;
					}
					else {
						// Ok, worst case scenario, all the staging buffers belong to this frame
						// and this frame is not even done.
						// If this is the main thread, it means the user is likely loading a lot of
						// resources at once,. Otherwise, the thread should just be blocked until
						// the next frame (currently unimplemented).
						r_required_action = STAGING_REQUIRED_ACTION_FLUSH_AND_STALL_ALL;
					}

				}
				else {
					// Not from current frame, so continue and try again.
					continue;
				}
			}

		}
		else if (tuple_get<0>(p_staging_buffers)[tuple_get<1>(p_staging_buffers)].second.first <=
				   data->frames_drawn - data->frames.size()) {
			// This is an old block, which was already processed, let's reuse.
			tuple_get<0>(p_staging_buffers).write[tuple_get<1>(p_staging_buffers)].second.first =
				data->frames_drawn;
			tuple_get<0>(p_staging_buffers).write[tuple_get<1>(p_staging_buffers)].second.second = 0;
		}
		else {
			// This block may still be in use, let's not touch it unless we have to, so.. can we
			// create a new one?
			if ((uint64_t)tuple_get<0>(p_staging_buffers).size() * tuple_get<2>(p_staging_buffers) <
				tuple_get<3>(p_staging_buffers)) {
				// We are still allowed to create a new block, so let's do that and insert it for
				// current pos.
				Error err = _insert_staging_block(p_staging_buffers);
				if (err) {
					return err;
				}
				// Claim for this frame.
				tuple_get<0>(p_staging_buffers).write[tuple_get<1>(p_staging_buffers)].second.first =
					data->frames_drawn;
			}
			else {
				// Oops, we are out of room and we can't create more.
				// Let's flush older frames.
				// The logic here is that if a game is loading a lot of data from the main thread,
				// it will need to be stalled anyway. If loading from a separate thread, we can
				// block that thread until next frame when more room is made (not currently
				// implemented, though).
				r_required_action = STAGING_REQUIRED_ACTION_STALL_PREVIOUS;
			}
		}

		// All was good, break.
		break;
	}

	tuple_get<5>(p_staging_buffers) = true;

	return OK;
}

void RenderingDevice::_staging_buffer_execute_required_action(
	StagingBuffers& p_staging_buffers, StagingRequiredAction p_required_action)
{
	switch (p_required_action) {
	case STAGING_REQUIRED_ACTION_FLUSH_AND_STALL_ALL: {
		_flush_and_stall_for_all_frames();
		tuple_get<0>(p_staging_buffers).write[tuple_get<1>(p_staging_buffers)].second.first = data->frames_drawn;
		tuple_get<0>(p_staging_buffers).write[tuple_get<1>(p_staging_buffers)].second.second = 0;
	} break;
	case STAGING_REQUIRED_ACTION_STALL_PREVIOUS: {
		_stall_for_previous_frames();
		tuple_get<0>(p_staging_buffers).write[tuple_get<1>(p_staging_buffers)].second.first = data->frames_drawn;
		tuple_get<0>(p_staging_buffers).write[tuple_get<1>(p_staging_buffers)].second.second = 0;
	} break;
	case STAGING_REQUIRED_ACTION_NONE: {
		// Do nothing.
	} break;
	default: {
		DEV_ASSERT(false && "Unknown required action.");
	} break;
	}
}

Error RenderingDevice::_buffer_update(
	Buffer* p_buffer, RID p_buffer_id, uint32_t p_offset, uint32_t p_size, const void* p_data)
{
	data->copy_bytes_count += p_size;

	if (p_buffer->usage & RDD::BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT) {
		uint8_t* dst_data =
			data->driver->buffer_persistent_map_advance(p_buffer->driver_id, data->frames_drawn);

		memcpy(dst_data + p_offset, p_data, p_size);
		data->direct_copy_count++;
		buffer_flush(p_buffer_id);
		return OK;
	}

	_check_transfer_worker_buffer(p_buffer);

	size_t to_submit = p_size;
	size_t submit_from = 0;

	thread_local LocalVector<RDG::RecordedBufferCopy> command_buffer_copies_vector;
	command_buffer_copies_vector.clear();

	const uint8_t* src_data = reinterpret_cast<const uint8_t*>(p_data);
	const uint32_t required_align = 32;
	while (to_submit > 0) {
		uint32_t block_write_offset;
		uint32_t block_write_amount;
		StagingRequiredAction required_action;

		Error err = _staging_buffer_allocate(data->upload_staging_buffers,
			MIN(to_submit, tuple_get<2>(data->upload_staging_buffers)), required_align,
			block_write_offset, block_write_amount, required_action);
		if (err) {
			return err;
		}

		if (!command_buffer_copies_vector.is_empty() &&
			required_action == STAGING_REQUIRED_ACTION_FLUSH_AND_STALL_ALL) {
			if (_buffer_make_mutable(p_buffer, p_buffer_id)) {
				data->draw_graph.add_synchronization();
			}

			data->draw_graph.add_buffer_update(
				p_buffer->driver_id, p_buffer->draw_tracker, command_buffer_copies_vector);
			command_buffer_copies_vector.clear();
		}

		_staging_buffer_execute_required_action(data->upload_staging_buffers, required_action);

		memcpy(tuple_get<0>(data->upload_staging_buffers)[tuple_get<1>(data->upload_staging_buffers)].first.second +
				   block_write_offset,
			src_data + submit_from, block_write_amount);

		RDD::BufferCopyRegion region;
		region.src_offset = block_write_offset;
		region.dst_offset = submit_from + p_offset;
		region.size = block_write_amount;

		RDG::RecordedBufferCopy buffer_copy(
			tuple_get<0>(data->upload_staging_buffers)[tuple_get<1>(data->upload_staging_buffers)].first.first, region);
		command_buffer_copies_vector.push_back(buffer_copy);

		tuple_get<0>(data->upload_staging_buffers).write[tuple_get<1>(data->upload_staging_buffers)].second.second = block_write_offset + block_write_amount;

		to_submit -= block_write_amount;
		submit_from += block_write_amount;
	}

	if (!command_buffer_copies_vector.is_empty()) {
		if (_buffer_make_mutable(p_buffer, p_buffer_id)) {
			data->draw_graph.add_synchronization();
		}

		data->draw_graph.add_buffer_update(
			p_buffer->driver_id, p_buffer->draw_tracker, command_buffer_copies_vector);
	}

	data->gpu_copy_count++;

	return OK;
}

Error RenderingDevice::buffer_update(
	RID p_buffer, uint32_t p_offset, uint32_t p_size, const void* p_data, bool p_skip_check)
{
	ERR_RENDER_THREAD_GUARD_V(ERR_UNAVAILABLE);

	ERR_FAIL_COND_V_MSG(data->draw_list.active && !p_skip_check, ERR_INVALID_PARAMETER,
		"Updating buffers is forbidden during creation of a draw list.");
	ERR_FAIL_COND_V_MSG(data->compute_list.active && !p_skip_check, ERR_INVALID_PARAMETER,
		"Updating buffers is forbidden during creation of a compute list.");

	Buffer* buffer = _get_buffer_from_owner(p_buffer);
	ERR_FAIL_NULL_V_MSG(
		buffer, ERR_INVALID_PARAMETER, "Buffer argument is not a valid buffer of any type.");
	ERR_FAIL_COND_V_MSG(p_offset + p_size > buffer->size, ERR_INVALID_PARAMETER,
		"Attempted to write buffer (" + itos((p_offset + p_size) - buffer->size) +
			" bytes) past the end.");

	return _buffer_update(buffer, p_buffer, p_offset, p_size, p_data);
}

Error RenderingDevice::buffer_copy(RID p_src_buffer, RID p_dst_buffer, uint32_t p_src_offset,
	uint32_t p_dst_offset, uint32_t p_size)
{
	ERR_RENDER_THREAD_GUARD_V(ERR_UNAVAILABLE);

	ERR_FAIL_COND_V_MSG(data->draw_list.active, ERR_INVALID_PARAMETER,
		"Copying buffers is forbidden during creation of a draw list.");
	ERR_FAIL_COND_V_MSG(data->compute_list.active, ERR_INVALID_PARAMETER,
		"Copying buffers is forbidden during creation of a compute list.");

	Buffer* src_buffer = _get_buffer_from_owner(p_src_buffer);
	if (!src_buffer) {
		ERR_FAIL_V_MSG(
			ERR_INVALID_PARAMETER, "Source buffer argument is not a valid buffer of any type.");
	}

	Buffer* dst_buffer = _get_buffer_from_owner(p_dst_buffer);
	if (!dst_buffer) {
		ERR_FAIL_V_MSG(ERR_INVALID_PARAMETER,
			"Destination buffer argument is not a valid buffer of any type.");
	}

	// Validate the copy's dimensions for both buffers.
	ERR_FAIL_COND_V_MSG((p_size + p_src_offset) > src_buffer->size, ERR_INVALID_PARAMETER,
		"Size is larger than the source buffer.");
	ERR_FAIL_COND_V_MSG((p_size + p_dst_offset) > dst_buffer->size, ERR_INVALID_PARAMETER,
		"Size is larger than the destination buffer.");

	_check_transfer_worker_buffer(src_buffer);
	_check_transfer_worker_buffer(dst_buffer);

	// Perform the copy.
	RDD::BufferCopyRegion region;
	region.src_offset = p_src_offset;
	region.dst_offset = p_dst_offset;
	region.size = p_size;

	if (_buffer_make_mutable(dst_buffer, p_dst_buffer)) {
		// The destination buffer must be mutable to be used as a copy destination.
		data->draw_graph.add_synchronization();
	}

	data->draw_graph.add_buffer_copy(src_buffer->driver_id, src_buffer->draw_tracker,
		dst_buffer->driver_id, dst_buffer->draw_tracker, region);

	return OK;
}

Error RenderingDevice::driver_callback_add(
	RDD::DriverCallback p_callback, void* p_userdata, VectorView<CallbackResource> p_resources)
{
	ERR_RENDER_THREAD_GUARD_V(ERR_UNAVAILABLE);

	ERR_FAIL_COND_V_MSG(data->draw_list.active, ERR_INVALID_PARAMETER,
		"Driver callback is forbidden during creation of a draw list.");
	ERR_FAIL_COND_V_MSG(data->compute_list.active, ERR_INVALID_PARAMETER,
		"Driver callback is forbidden during creation of a compute list.");

	thread_local LocalVector<RDG::ResourceTracker*> trackers;
	thread_local LocalVector<RDG::ResourceUsage> usages;

	uint32_t resource_count = p_resources.size();
	trackers.resize(resource_count);
	usages.resize(resource_count);

	if (resource_count > 0) {
		for (uint32_t i = 0; i < p_resources.size(); i++) {
			const CallbackResource& cr = p_resources[i];
			switch (cr.second.first) {
			case CALLBACK_RESOURCE_TYPE_BUFFER: {
				Buffer* buffer = _get_buffer_from_owner(cr.first);
				if (!buffer) {
					ERR_FAIL_V_MSG(ERR_INVALID_PARAMETER,
						vformat("Argument %d is not a valid buffer of any type.", i));
				}
				if (_buffer_make_mutable(buffer, cr.first)) {
					data->draw_graph.add_synchronization();
				}
				trackers[i] = buffer->draw_tracker;
				usages[i] = (RDG::ResourceUsage)cr.second.second;
			} break;
			case CALLBACK_RESOURCE_TYPE_TEXTURE: {
				Texture* texture = data->texture_owner.get_or_null(cr.first);
				if (!texture) {
					ERR_FAIL_V_MSG(
						ERR_INVALID_PARAMETER, vformat("Argument %d is not a valid texture.", i));
				}
				if (_texture_make_mutable(texture, cr.first)) {
					data->draw_graph.add_synchronization();
				}
				trackers[i] = texture->draw_tracker;
				usages[i] = (RDG::ResourceUsage)cr.second.second;
			} break;
			default: {
				CRASH_NOW_MSG("Invalid callback resource type.");
			} break;
			}
		}
	}

	data->draw_graph.add_driver_callback(p_callback, p_userdata, trackers, usages);

	return OK;
}

RID RenderingDevice::uniform_buffer_create(
	uint32_t p_size_bytes, Span<uint8_t> p_data, uint32_t p_creation_bits)
{
	ERR_FAIL_COND_V(p_data.size() && (uint32_t)p_data.size() != p_size_bytes, RID());

	Buffer buffer;
	buffer.size = p_size_bytes;
	buffer.usage = (RDD::BUFFER_USAGE_TRANSFER_TO_BIT | RDD::BUFFER_USAGE_UNIFORM_BIT);
	if (p_creation_bits & BUFFER_CREATION_DEVICE_ADDRESS_BIT) {
		buffer.usage |= RDD::BUFFER_USAGE_DEVICE_ADDRESS_BIT;
	}
	if (p_creation_bits & BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT) {
		buffer.usage |= RDD::BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT;
		buffer.usage &= ~uint32_t(RDD::BUFFER_USAGE_TRANSFER_TO_BIT);
	}
	buffer.driver_id = data->driver->buffer_create(
		buffer.size, buffer.usage, RDD::MEMORY_ALLOCATION_TYPE_GPU, data->frames_drawn);
	ERR_FAIL_COND_V(!buffer.driver_id, RID());

	if (p_data.is_empty()) {
		buffer.draw_tracker = RDG::resource_tracker_create();
		buffer.draw_tracker->buffer_driver_id = buffer.driver_id;
	}

	if (p_data.size()) {
		_buffer_initialize(&buffer, p_data);
	}

	data->buffer_memory.add(buffer.size);

	RID id = data->uniform_buffer_owner.make_rid(buffer);
#ifdef DEV_ENABLED
	set_resource_name(id, "RID:" + itos(id.get_id()));
#endif
	return id;
}

RID RenderingDevice::storage_buffer_create(
	uint32_t p_size_bytes, Span<uint8_t> p_data, uint32_t p_creation_bits)
{
	ERR_FAIL_COND_V(p_data.size() && (uint32_t)p_data.size() != p_size_bytes, RID());

	Buffer buffer;
	buffer.size = p_size_bytes;
	buffer.usage = (RDD::BUFFER_USAGE_TRANSFER_FROM_BIT | RDD::BUFFER_USAGE_TRANSFER_TO_BIT |
					RDD::BUFFER_USAGE_STORAGE_BIT);
	if (p_creation_bits & BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT) {
		buffer.usage |= RDD::BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT;
		buffer.usage &= ~uint32_t(RDD::BUFFER_USAGE_TRANSFER_TO_BIT);
	}
	if (p_creation_bits & BUFFER_CREATION_DEVICE_ADDRESS_BIT) {
		buffer.usage |= RDD::BUFFER_USAGE_DEVICE_ADDRESS_BIT;
	}
	if (p_creation_bits & BUFFER_CREATION_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT) {
		buffer.usage |= RDD::BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT;
	}

	buffer.driver_id = data->driver->buffer_create(
		buffer.size, buffer.usage, RDD::MEMORY_ALLOCATION_TYPE_GPU, data->frames_drawn);
	ERR_FAIL_COND_V(!buffer.driver_id, RID());

	buffer.draw_tracker = RDG::resource_tracker_create();
	buffer.draw_tracker->buffer_driver_id = buffer.driver_id;

	if (p_data.size()) {
		_buffer_initialize(&buffer, p_data);
	}

	data->buffer_memory.add(buffer.size);

	RID id = data->storage_buffer_owner.make_rid(buffer);
#ifdef DEV_ENABLED
	set_resource_name(id, "RID:" + itos(id.get_id()));
#endif
	return id;
}

String RenderingDevice::get_perf_report()
{
	String perf_report_text;
	perf_report_text += " gpu:" + String::num_int64(data->gpu_copy_count);
	perf_report_text += " direct:" + String::num_int64(data->direct_copy_count);
	perf_report_text += " bytes:" + String::num_int64(data->copy_bytes_count);

	perf_report_text +=
		" lazily alloc:" + String::num_int64(data->driver->get_lazily_memory_used());
	return perf_report_text;
}

void RenderingDevice::update_perf_report()
{
	data->prev_gpu_copy_count = data->gpu_copy_count;
	data->prev_copy_bytes_count = data->copy_bytes_count;
	data->gpu_copy_count = 0;
	data->direct_copy_count = 0;
	data->copy_bytes_count = 0;
}

Vector<uint8_t> RenderingDevice::buffer_get_data(RID p_buffer, uint32_t p_offset, uint32_t p_size)
{
	ERR_RENDER_THREAD_GUARD_V(Vector<uint8_t>());

	Buffer* buffer = _get_buffer_from_owner(p_buffer);
	if (!buffer) {
		ERR_FAIL_V_MSG(Vector<uint8_t>(),
			"Buffer is either invalid or this type of buffer can't be retrieved.");
	}

	if (!p_size) {
		p_size = buffer->size;
	}
	else {
		ERR_FAIL_COND_V_MSG(
			p_size + p_offset > buffer->size, Vector<uint8_t>(), "Size is larger than the buffer.");
	}

	_check_transfer_worker_buffer(buffer);

	RDD::BufferID tmp_buffer = data->driver->buffer_create(buffer->size,
		RDD::BUFFER_USAGE_TRANSFER_TO_BIT, RDD::MEMORY_ALLOCATION_TYPE_CPU, data->frames_drawn);
	ERR_FAIL_COND_V(!tmp_buffer, Vector<uint8_t>());

	RDD::BufferCopyRegion region;
	region.src_offset = p_offset;
	region.size = p_size;

	data->draw_graph.add_buffer_get_data(
		buffer->driver_id, buffer->draw_tracker, tmp_buffer, region);

	_flush_and_stall_for_all_frames();

	uint8_t* buffer_mem = data->driver->buffer_map(tmp_buffer);
	ERR_FAIL_NULL_V(buffer_mem, Vector<uint8_t>());

	Vector<uint8_t> buffer_data;
	{
		buffer_data.resize(p_size);
		uint8_t* w = buffer_data.ptrw();
		memcpy(w, buffer_mem, p_size);
	}

	data->driver->buffer_unmap(tmp_buffer);
	data->driver->buffer_free(tmp_buffer);

	return buffer_data;
}

Error RenderingDevice::buffer_clear(RID p_buffer, uint32_t p_offset, uint32_t p_size)
{
	ERR_RENDER_THREAD_GUARD_V(ERR_UNAVAILABLE);

	ERR_FAIL_COND_V_MSG(
		(p_size % 4) != 0, ERR_INVALID_PARAMETER, "Size must be a multiple of four.");
	ERR_FAIL_COND_V_MSG(data->draw_list.active, ERR_INVALID_PARAMETER,
		"Updating buffers in is forbidden during creation of a draw list.");
	ERR_FAIL_COND_V_MSG(data->compute_list.active, ERR_INVALID_PARAMETER,
		"Updating buffers is forbidden during creation of a compute list.");

	Buffer* buffer = _get_buffer_from_owner(p_buffer);
	if (!buffer) {
		ERR_FAIL_V_MSG(ERR_INVALID_PARAMETER, "Buffer argument is not a valid buffer of any type.");
	}

	ERR_FAIL_COND_V_MSG(p_offset + p_size > buffer->size, ERR_INVALID_PARAMETER,
		"Attempted to write buffer (" + itos((p_offset + p_size) - buffer->size) +
			" bytes) past the end.");

	_check_transfer_worker_buffer(buffer);

	if (_buffer_make_mutable(buffer, p_buffer)) {
		// The destination buffer must be mutable to be used as a clear destination.
		data->draw_graph.add_synchronization();
	}

	data->draw_graph.add_buffer_clear(buffer->driver_id, buffer->draw_tracker, p_offset, p_size);

	return OK;
}

uint8_t* RenderingDevice::buffer_persistent_map_advance(RID p_buffer)
{
	ERR_RENDER_THREAD_GUARD_V(0);

	Buffer* buffer = _get_buffer_from_owner(p_buffer);
	ERR_FAIL_NULL_V_MSG(buffer, nullptr, "Buffer argument is not a valid buffer of any type.");
	data->direct_copy_count++;
	return data->driver->buffer_persistent_map_advance(buffer->driver_id, data->frames_drawn);
}

void RenderingDevice::buffer_flush(RID p_buffer)
{
	ERR_RENDER_THREAD_GUARD();

	Buffer* buffer = _get_buffer_from_owner(p_buffer);
	ERR_FAIL_NULL_MSG(buffer, "Buffer argument is not a valid buffer of any type.");
	data->driver->buffer_flush(buffer->driver_id);
}

RID RenderingDevice::texture_buffer_create(
	uint32_t p_size_elements, RDC::DataFormat p_format, Span<uint8_t> p_data)
{
	uint32_t element_size = RDC::get_format_vertex_size(p_format);
	ERR_FAIL_COND_V_MSG(
		element_size == 0, RID(), "Format requested is not supported for texture buffers");
	uint64_t size_bytes = uint64_t(element_size) * p_size_elements;

	ERR_FAIL_COND_V(p_data.size() && (uint32_t)p_data.size() != size_bytes, RID());

	Buffer texture_buffer;
	texture_buffer.size = size_bytes;
	uint32_t usage = (RDD::BUFFER_USAGE_TRANSFER_FROM_BIT | RDD::BUFFER_USAGE_TRANSFER_TO_BIT |
					  RDD::BUFFER_USAGE_TEXEL_BIT);
	texture_buffer.driver_id = data->driver->buffer_create(
		size_bytes, usage, RDD::MEMORY_ALLOCATION_TYPE_GPU, data->frames_drawn);
	ERR_FAIL_COND_V(!texture_buffer.driver_id, RID());

	// Texture buffers are assumed to be immutable unless they don't have initial data.
	if (p_data.is_empty()) {
		texture_buffer.draw_tracker = RDG::resource_tracker_create();
		texture_buffer.draw_tracker->buffer_driver_id = texture_buffer.driver_id;
	}

	texture_buffer.usage = (RDD::BUFFER_USAGE_TRANSFER_FROM_BIT |
							RDD::BUFFER_USAGE_TRANSFER_TO_BIT |
							RDD::BUFFER_USAGE_TEXEL_BIT);
	texture_buffer.driver_id = data->driver->buffer_create(
		size_bytes, texture_buffer.usage, RDD::MEMORY_ALLOCATION_TYPE_GPU, data->frames_drawn);
	ERR_FAIL_COND_V(!texture_buffer.driver_id, RID());

	bool ok = data->driver->buffer_set_texel_format(texture_buffer.driver_id, p_format);
	if (!ok) {
		data->driver->buffer_free(texture_buffer.driver_id);
		ERR_FAIL_V(RID());
	}

	// Texture buffers are assumed to be immutable unless they don't have initial data.
	if (p_data.is_empty()) {
		texture_buffer.draw_tracker = RDG::resource_tracker_create();
		texture_buffer.draw_tracker->buffer_driver_id = texture_buffer.driver_id;
	}

	if (p_data.size()) {
		_buffer_initialize(&texture_buffer, p_data);
	}

	data->buffer_memory.add(size_bytes);

	RID id = data->texture_buffer_owner.make_rid(texture_buffer);
#ifdef DEV_ENABLED
	set_resource_name(id, "RID:" + itos(id.get_id()));
#endif
	return id;
}

static _ALWAYS_INLINE_ void _copy_region(const uint8_t* __restrict p_src, uint8_t* __restrict p_dst,
	uint32_t p_src_x, uint32_t p_src_y, uint32_t p_src_w, uint32_t p_src_h, uint32_t p_src_full_w,
	uint32_t p_dst_pitch, uint32_t p_unit_size)
{
	uint32_t src_offset = (p_src_y * p_src_full_w + p_src_x) * p_unit_size;
	uint32_t dst_offset = 0;
	for (uint32_t y = p_src_h; y > 0; y--) {
		const uint8_t* __restrict src = p_src + src_offset;
		uint8_t* __restrict dst = p_dst + dst_offset;
		for (uint32_t x = p_src_w * p_unit_size; x > 0; x--) {
			*dst = *src;
			src++;
			dst++;
		}
		src_offset += p_src_full_w * p_unit_size;
		dst_offset += p_dst_pitch;
	}
}

static _ALWAYS_INLINE_ void _copy_region_block_or_regular(const uint8_t* p_read_ptr,
	uint8_t* p_write_ptr, uint32_t p_x, uint32_t p_y, uint32_t p_width, uint32_t p_region_w,
	uint32_t p_region_h, uint32_t p_block_w, uint32_t p_block_h, uint32_t p_dst_pitch,
	uint32_t p_pixel_size, uint32_t p_block_size)
{
	if (p_block_w != 1 || p_block_h != 1) {
		// Block format.
		uint32_t xb = p_x / p_block_w;
		uint32_t yb = p_y / p_block_h;
		uint32_t wb = p_width / p_block_w;
		uint32_t region_wb = p_region_w / p_block_w;
		uint32_t region_hb = p_region_h / p_block_h;
		_copy_region(
			p_read_ptr, p_write_ptr, xb, yb, region_wb, region_hb, wb, p_dst_pitch, p_block_size);
	}
	else {
		// Regular format.
		_copy_region(p_read_ptr, p_write_ptr, p_x, p_y, p_region_w, p_region_h, p_width,
			p_dst_pitch, p_pixel_size);
	}
}

Error RenderingDevice::_texture_initialize(RID p_texture, uint32_t p_layer,
	const Vector<uint8_t>& p_data, RDD::TextureLayout p_dst_layout, bool p_immediate_flush)
{
	Texture* texture = data->texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(texture, ERR_INVALID_PARAMETER);

	if (texture->owner != RID()) {
		p_texture = texture->owner;
		texture = data->texture_owner.get_or_null(texture->owner);
		ERR_FAIL_NULL_V(texture, ERR_BUG);
	}

	uint32_t layer_count = _texture_layer_count(texture);
	ERR_FAIL_COND_V(p_layer >= layer_count, ERR_INVALID_PARAMETER);

	uint32_t width, height;
	uint32_t tight_mip_size = RDC::get_image_format_required_size(texture->format, texture->width,
		texture->height, texture->depth, texture->mipmaps, &width, &height);
	uint32_t required_size = tight_mip_size;
	uint32_t required_align = _texture_alignment(texture);

	ERR_FAIL_COND_V_MSG(required_size != (uint32_t)p_data.size(), ERR_INVALID_PARAMETER,
		"Required size for texture update (" + itos(required_size) +
			") does not match data supplied size (" + itos(p_data.size()) + ").");

	uint32_t block_w, block_h;
	RDC::get_compressed_image_format_block_dimensions(texture->format, block_w, block_h);

	uint32_t pixel_size = RDC::get_image_format_pixel_size(texture->format);
	uint32_t block_size = RDC::get_compressed_image_format_block_byte_size(texture->format);

	uint32_t staging_worker_offset = 0;
	uint32_t staging_local_offset = 0;
	TransferWorker* transfer_worker = nullptr;
	const uint8_t* read_ptr = p_data.ptr();
	uint8_t* write_ptr = nullptr;
	for (uint32_t pass = 0; pass < 2; pass++) {
		const bool copy_pass = (pass == 1);
		if (copy_pass) {
			transfer_worker = _acquire_transfer_worker(
				staging_local_offset, required_align, staging_worker_offset);
			texture->transfer_worker_index = transfer_worker->index;

			{
				MutexLock lock(transfer_worker->operations_mutex);
				texture->transfer_worker_operation = ++transfer_worker->operations_counter;
			}

			staging_local_offset = 0;

			write_ptr = data->driver->buffer_map(transfer_worker->staging_buffer);
			ERR_FAIL_NULL_V(write_ptr, ERR_CANT_CREATE);

			if (data->driver->api_trait_get(RDD::API_TRAIT_HONORS_PIPELINE_BARRIERS)) {
				RDD::TextureBarrier tb;
				tb.texture = texture->driver_id;
				tb.dst_access = RDD::BARRIER_ACCESS_COPY_WRITE_BIT;
				tb.prev_layout = RDD::TEXTURE_LAYOUT_UNDEFINED;
				tb.next_layout = p_dst_layout;
				tb.subresources.aspect = texture->barrier_aspect_flags;
				tb.subresources.mipmap_count = texture->mipmaps;
				tb.subresources.base_layer = p_layer;
				tb.subresources.layer_count = 1;
				data->driver->command_pipeline_barrier(transfer_worker->command_buffer,
					RDD::PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, RDD::PIPELINE_STAGE_COPY_BIT, {}, {},
					tb);
			}
		}

		uint32_t mipmap_offset = 0;
		uint32_t logic_width = texture->width;
		uint32_t logic_height = texture->height;
		for (uint32_t mm_i = 0; mm_i < texture->mipmaps; mm_i++) {
			uint32_t depth = 0;
			uint32_t image_total = RDC::get_image_format_required_size(texture->format,
				texture->width, texture->height, texture->depth, mm_i + 1, &width, &height, &depth);

			const uint8_t* read_ptr_mipmap = read_ptr + mipmap_offset;
			tight_mip_size = image_total - mipmap_offset;

			for (uint32_t z = 0; z < depth; z++) {
				if (required_align > 0) {
					uint32_t align_offset = staging_local_offset % required_align;
					if (align_offset != 0) {
						staging_local_offset += required_align - align_offset;
					}
				}

				uint32_t pitch = RDC::get_compressed_image_format_pixels_shifted(
					texture->format, width * pixel_size * block_w);
				uint32_t pitch_step =
					data->driver->api_trait_get(RDD::API_TRAIT_TEXTURE_DATA_ROW_PITCH_STEP);
				pitch = STEPIFY(pitch, pitch_step);
				uint32_t to_allocate = RDC::get_compressed_image_format_pixels_shifted(
					texture->format, pitch * height);

				if (copy_pass) {
					const uint8_t* read_ptr_mipmap_layer =
						read_ptr_mipmap + (tight_mip_size / depth) * z;
					uint64_t staging_buffer_offset = staging_worker_offset + staging_local_offset;
					uint8_t* write_ptr_mipmap_layer = write_ptr + staging_buffer_offset;
					_copy_region_block_or_regular(read_ptr_mipmap_layer, write_ptr_mipmap_layer, 0,
						0, width, width, height, block_w, block_h, pitch, pixel_size, block_size);

					RDD::BufferTextureCopyRegion copy_region;
					copy_region.buffer_offset = staging_buffer_offset;
					copy_region.row_pitch = pitch;
					copy_region.texture_subresource.first =
						(texture->read_aspect_flags & RDD::TEXTURE_ASPECT_DEPTH_BIT)
							? RDD::TEXTURE_ASPECT_DEPTH
							: RDD::TEXTURE_ASPECT_COLOR;
					copy_region.texture_subresource.second.second = mm_i;
					copy_region.texture_subresource.second.first = p_layer;
					copy_region.texture_offset = Vector3i(0, 0, z);
					copy_region.texture_region_size = Vector3i(logic_width, logic_height, 1);
					data->driver->command_copy_buffer_to_texture(transfer_worker->command_buffer,
						transfer_worker->staging_buffer, texture->driver_id, p_dst_layout,
						copy_region);
				}

				staging_local_offset += to_allocate;
			}

			mipmap_offset = image_total;
			logic_width = MAX(1u, logic_width >> 1);
			logic_height = MAX(1u, logic_height >> 1);
		}

		if (copy_pass) {
			data->driver->buffer_unmap(transfer_worker->staging_buffer);

			if (texture->draw_tracker == nullptr &&
				data->driver->api_trait_get(RDD::API_TRAIT_HONORS_PIPELINE_BARRIERS)) {
				RDD::TextureBarrier tb;
				tb.texture = texture->driver_id;
				tb.src_access = RDD::BARRIER_ACCESS_COPY_WRITE_BIT;
				tb.prev_layout = p_dst_layout;
				tb.next_layout = RDD::TEXTURE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
				tb.subresources.aspect = texture->barrier_aspect_flags;
				tb.subresources.mipmap_count = texture->mipmaps;
				tb.subresources.base_layer = p_layer;
				tb.subresources.layer_count = 1;
				transfer_worker->texture_barriers.push_back(tb);
			}

			if (p_immediate_flush) {
				_end_transfer_worker(transfer_worker);
				_submit_transfer_worker(transfer_worker);
				_wait_for_transfer_worker(transfer_worker);
			}

			_release_transfer_worker(transfer_worker);
		}
	}

	return OK;
}

RID RenderingDevice::texture_create(const RDC::TextureFormat& p_format, const TextureView& p_view,
	const Vector<Vector<uint8_t>>& p_data)
{
	ERR_RENDER_THREAD_GUARD_V(RID());

	RDC::TextureFormat format = p_format;

	if (format.shareable_formats.size()) {
		ERR_FAIL_COND_V_MSG(!format.shareable_formats.has(format.format), RID(),
			"If supplied a list of shareable formats, the current format must be present in the "
			"list");
		ERR_FAIL_COND_V_MSG(p_view.format_override != RDC::DATA_FORMAT_MAX &&
								!format.shareable_formats.has(p_view.format_override),
			RID(),
			"If supplied a list of shareable formats, the current view format override must be "
			"present in the list");
	}

	ERR_FAIL_INDEX_V(format.texture_type, RDC::TEXTURE_TYPE_MAX, RID());
	ERR_FAIL_COND_V_MSG(
		format.width < 1, RID(), "Width must be equal or greater than 1 for all textures");

	if (format.texture_type != RDC::TEXTURE_TYPE_1D &&
		format.texture_type != RDC::TEXTURE_TYPE_1D_ARRAY) {
		ERR_FAIL_COND_V_MSG(format.height < 1, RID(),
			"Height must be equal or greater than 1 for 2D and 3D textures");
	}

	if (format.texture_type == RDC::TEXTURE_TYPE_3D) {
		ERR_FAIL_COND_V_MSG(
			format.depth < 1, RID(), "Depth must be equal or greater than 1 for 3D textures");
	}

	ERR_FAIL_COND_V(format.mipmaps < 1, RID());

	if (format.texture_type == RDC::TEXTURE_TYPE_1D_ARRAY ||
		format.texture_type == RDC::TEXTURE_TYPE_2D_ARRAY ||
		format.texture_type == RDC::TEXTURE_TYPE_CUBE_ARRAY ||
		format.texture_type == RDC::TEXTURE_TYPE_CUBE) {
		ERR_FAIL_COND_V_MSG(format.array_layers < 1, RID(),
			"Number of layers must be equal or greater than 1 for arrays and cubemaps.");
		ERR_FAIL_COND_V_MSG((format.texture_type == RDC::TEXTURE_TYPE_CUBE_ARRAY ||
								format.texture_type == RDC::TEXTURE_TYPE_CUBE) &&
								(format.array_layers % 6) != 0,
			RID(),
			"Cubemap and cubemap array textures must provide a layer number that is multiple of 6");
		ERR_FAIL_COND_V_MSG((format.texture_type == RDC::TEXTURE_TYPE_CUBE_ARRAY ||
								format.texture_type == RDC::TEXTURE_TYPE_CUBE) &&
								(format.width != format.height),
			RID(), "Cubemap and cubemap array textures must have equal width and height.");
	}
	else {
		format.array_layers = 1;
	}

	ERR_FAIL_INDEX_V(format.samples, RDC::TEXTURE_SAMPLES_MAX, RID());
	ERR_FAIL_COND_V_MSG(
		format.usage_bits == 0, RID(), "No usage bits specified (at least one is needed)");

	format.height = format.texture_type != RDC::TEXTURE_TYPE_1D &&
							format.texture_type != RDC::TEXTURE_TYPE_1D_ARRAY
						? format.height
						: 1;
	format.depth = format.texture_type == RDC::TEXTURE_TYPE_3D ? format.depth : 1;

	Vector<Vector<uint8_t>> tex_data = p_data;
	bool immediate_flush = false;

	if (tex_data.is_empty() && (p_format.usage_bits & RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT)) {
		immediate_flush = true;
		for (uint32_t i = 0; i < format.array_layers; i++) {
			uint32_t required_size = RDC::get_image_format_required_size(
				format.format, format.width, format.height, format.depth, format.mipmaps);
			Vector<uint8_t> layer;
			layer.resize(required_size);
			layer.fill(255);
			tex_data.push_back(layer);
		}
	}

	uint32_t forced_usage_bits = _texture_vrs_method_to_usage_bits();
	if (tex_data.size()) {
		ERR_FAIL_COND_V_MSG(tex_data.size() != (int)format.array_layers, RID(),
			"Default supplied data for image format is of invalid length (" +
				itos(tex_data.size()) + "), should be (" + itos(format.array_layers) + ").");

		for (uint32_t i = 0; i < format.array_layers; i++) {
			uint32_t required_size = RDC::get_image_format_required_size(
				format.format, format.width, format.height, format.depth, format.mipmaps);
			ERR_FAIL_COND_V_MSG((uint32_t)tex_data[i].size() != required_size, RID(),
				"Data for slice index " + itos(i) + " differs in size (" +
					itos(tex_data[i].size()) + ") than required (" + itos(required_size) + ").");
		}

		if (!(format.usage_bits & RDC::TEXTURE_USAGE_CAN_UPDATE_BIT)) {
			forced_usage_bits |= RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		}
	}

	RDD::TextureView tv;
	if (p_view.format_override == RDC::DATA_FORMAT_MAX) {
		tv.format = format.format;
	}
	else {
		ERR_FAIL_INDEX_V(p_view.format_override, RDC::DATA_FORMAT_MAX, RID());
		tv.format = p_view.format_override;
	}
	tv.swizzle_r = p_view.swizzle_r;
	tv.swizzle_g = p_view.swizzle_g;
	tv.swizzle_b = p_view.swizzle_b;
	tv.swizzle_a = p_view.swizzle_a;

	Texture texture;
	format.usage_bits |= forced_usage_bits;
	texture.driver_id = data->driver->texture_create(format, tv);
	ERR_FAIL_COND_V(!texture.driver_id, RID());
	texture.type = format.texture_type;
	texture.format = format.format;
	texture.width = format.width;
	texture.height = format.height;
	texture.depth = format.depth;
	texture.layers = format.array_layers;
	texture.mipmaps = format.mipmaps;
	texture.base_mipmap = 0;
	texture.base_layer = 0;
	texture.is_resolve_buffer = format.is_resolve_buffer;
	texture.is_discardable = format.is_discardable;
	texture.is_subsampled = format.is_subsampled;
	texture.usage_flags = format.usage_bits & ~forced_usage_bits;
	texture.samples = format.samples;
	texture.allowed_shared_formats = format.shareable_formats;
	if (!texture.allowed_shared_formats.has(texture.format)) {
		texture.allowed_shared_formats.push_back(texture.format);
	}
	texture.has_initial_data = !tex_data.is_empty();

	if (data->driver->api_trait_get(RDD::API_TRAIT_TEXTURE_OUTPUTS_REQUIRE_CLEARS)) {
		texture.pending_clear =
			!texture.has_initial_data &&
			(format.usage_bits &
				(RDC::TEXTURE_USAGE_STORAGE_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT |
					RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT));
	}

	if ((format.usage_bits & (RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
								 RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT))) {
		texture.read_aspect_flags |= RDD::TEXTURE_ASPECT_DEPTH_BIT;
		texture.barrier_aspect_flags |= RDD::TEXTURE_ASPECT_DEPTH_BIT;
		if (RDC::format_has_stencil(format.format)) {
			texture.barrier_aspect_flags |= RDD::TEXTURE_ASPECT_STENCIL_BIT;
		}
	}
	else {
		texture.read_aspect_flags |= RDD::TEXTURE_ASPECT_COLOR_BIT;
		texture.barrier_aspect_flags |= RDD::TEXTURE_ASPECT_COLOR_BIT;
	}

	texture.bound = false;

	bool texture_mutable_by_default =
		texture.usage_flags &
		(RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
			RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT |
			RDC::TEXTURE_USAGE_STORAGE_ATOMIC_BIT);
	if (tex_data.is_empty() || texture_mutable_by_default) {
		_texture_make_mutable(&texture, RID());
	}

	data->texture_memory.add(data->driver->texture_get_allocation_size(texture.driver_id));

	RID id = data->texture_owner.make_rid(texture);
#ifdef DEV_ENABLED
	set_resource_name(id, "RID:" + itos(id.get_id()));
#endif

	if (tex_data.size()) {
		const bool use_general_in_copy_queues =
			data->driver->api_trait_get(RDD::API_TRAIT_USE_GENERAL_IN_COPY_QUEUES);
		const RDD::TextureLayout dst_layout = use_general_in_copy_queues
												  ? RDD::TEXTURE_LAYOUT_GENERAL
												  : RDD::TEXTURE_LAYOUT_COPY_DST_OPTIMAL;
		for (uint32_t i = 0; i < format.array_layers; i++) {
			_texture_initialize(id, i, tex_data[i], dst_layout, immediate_flush);
		}

		Texture* stored_tex = data->texture_owner.get_or_null(id);
		if (stored_tex && stored_tex->draw_tracker != nullptr) {
			stored_tex->draw_tracker->usage = use_general_in_copy_queues
												  ? RDG::RESOURCE_USAGE_GENERAL
												  : RDG::RESOURCE_USAGE_COPY_TO;
		}
	}

	return id;
}

RID RenderingDevice::texture_create(const RDC::TextureFormat& p_format,
	const RDD::TextureView& p_view, const Vector<Vector<uint8_t>>& p_data)
{
	TextureView view;
	view.format_override = p_view.format;
	view.swizzle_r = p_view.swizzle_r;
	view.swizzle_g = p_view.swizzle_g;
	view.swizzle_b = p_view.swizzle_b;
	view.swizzle_a = p_view.swizzle_a;
	return texture_create(p_format, view, p_data);
}

Vector<uint8_t> RenderingDevice::texture_get_data(RID p_texture, uint32_t p_layer)
{
	ERR_RENDER_THREAD_GUARD_V(Vector<uint8_t>());

	Texture* tex = data->texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, Vector<uint8_t>());

	ERR_FAIL_COND_V_MSG(tex->bound, Vector<uint8_t>(),
		"Texture can't be retrieved while a draw list that uses it as part of a framebuffer is "
		"being created.");
	ERR_FAIL_COND_V_MSG(!(tex->usage_flags & RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT),
		Vector<uint8_t>(),
		"Texture requires `TEXTURE_USAGE_CAN_COPY_FROM_BIT` to be set to be retrieved.");

	ERR_FAIL_COND_V(p_layer >= tex->layers, Vector<uint8_t>());

	_texture_check_pending_clear(p_texture, tex);
	_check_transfer_worker_texture(tex);

	if (tex->usage_flags & RDC::TEXTURE_USAGE_CPU_READ_BIT) {
		return data->driver->texture_get_data(tex->driver_id, p_layer);
	}

	RDD::TextureAspect aspect = (tex->read_aspect_flags & RDD::TEXTURE_ASPECT_DEPTH_BIT)
									? RDD::TEXTURE_ASPECT_DEPTH
									: RDD::TEXTURE_ASPECT_COLOR;
	uint32_t mip_alignment = data->driver->api_trait_get(RDD::API_TRAIT_TEXTURE_TRANSFER_ALIGNMENT);
	uint32_t buffer_size = 0;

	thread_local LocalVector<RDD::TextureCopyableLayout> mip_layouts;
	thread_local LocalVector<RDD::BufferTextureCopyRegion> copy_regions;
	mip_layouts.resize(tex->mipmaps);
	copy_regions.resize(tex->mipmaps);

	for (uint32_t i = 0; i < tex->mipmaps; i++) {
		RDD::TextureSubresource subres;
		subres.first = aspect;
		subres.second.first = p_layer;
		subres.second.second = i;

		RDD::TextureCopyableLayout& mip_layout = mip_layouts[i];
		data->driver->texture_get_copyable_layout(tex->driver_id, subres, &mip_layout);

		uint32_t mip_offset = STEPIFY(buffer_size, mip_alignment);
		buffer_size = mip_offset + mip_layout.first;

		RDD::BufferTextureCopyRegion& copy_region = copy_regions[i];
		copy_region.buffer_offset = mip_offset;
		copy_region.row_pitch = mip_layout.second;
		copy_region.texture_subresource.first = aspect;
		copy_region.texture_subresource.second.second = i;
		copy_region.texture_subresource.second.first = p_layer;
		copy_region.texture_region_size.x = MAX(1u, tex->width >> i);
		copy_region.texture_region_size.y = MAX(1u, tex->height >> i);
		copy_region.texture_region_size.z = MAX(1u, tex->depth >> i);
	}

	RDD::BufferID tmp_buffer = data->driver->buffer_create(buffer_size,
		RDD::BUFFER_USAGE_TRANSFER_TO_BIT, RDD::MEMORY_ALLOCATION_TYPE_CPU, data->frames_drawn);
	ERR_FAIL_COND_V(!tmp_buffer, Vector<uint8_t>());

	if (_texture_make_mutable(tex, p_texture)) {
		data->draw_graph.add_synchronization();
	}

	data->draw_graph.add_texture_get_data(
		tex->driver_id, tex->draw_tracker, tmp_buffer, copy_regions);

	_flush_and_stall_for_all_frames();

	const uint8_t* read_ptr = data->driver->buffer_map(tmp_buffer);
	ERR_FAIL_NULL_V(read_ptr, Vector<uint8_t>());

	uint32_t block_w = 0;
	uint32_t block_h = 0;
	RDC::get_compressed_image_format_block_dimensions(tex->format, block_w, block_h);

	Vector<uint8_t> buffer_data;
	uint32_t tight_buffer_size = RDC::get_image_format_required_size(
		tex->format, tex->width, tex->height, tex->depth, tex->mipmaps);
	buffer_data.resize(tight_buffer_size);

	uint8_t* write_ptr = buffer_data.ptrw();

	for (uint32_t i = 0; i < tex->mipmaps; i++) {
		uint32_t width = 0, height = 0, depth = 0;

		uint32_t tight_mip_size =
			RDC::get_image_format_required_size(tex->format, MAX(1u, tex->width >> i),
				MAX(1u, tex->height >> i), MAX(1u, tex->depth >> i), 1, &width, &height, &depth);

		uint32_t row_count = (height / block_h) * depth;
		uint32_t tight_row_pitch = tight_mip_size / row_count;

		const uint8_t* rp = read_ptr + copy_regions[i].buffer_offset;
		uint32_t row_pitch = mip_layouts[i].second;

		if (tight_row_pitch == row_pitch) {
			memcpy(write_ptr, rp, tight_mip_size);
			write_ptr += tight_mip_size;
		}
		else {
			for (uint32_t j = 0; j < row_count; j++) {
				memcpy(write_ptr, rp, tight_row_pitch);
				rp += row_pitch;
				write_ptr += tight_row_pitch;
			}
		}
	}

	data->driver->buffer_unmap(tmp_buffer);
	data->driver->buffer_free(tmp_buffer);

	return buffer_data;
}

RID RenderingDevice::texture_create_shared(const TextureView& p_view, RID p_with_texture)
{
	ERR_RENDER_THREAD_GUARD_V(RID());

	Texture* src_texture = data->texture_owner.get_or_null(p_with_texture);
	ERR_FAIL_NULL_V(src_texture, RID());

	Texture texture = *src_texture;
	texture.shared_fallback = nullptr;
	texture.slice_trackers = nullptr;
	texture.is_resolve_buffer = false;
	texture.is_discardable = false;

	if (src_texture->owner.is_valid()) {
		p_with_texture = src_texture->owner;
		src_texture = data->texture_owner.get_or_null(p_with_texture);
		ERR_FAIL_NULL_V(src_texture, RID());
	}
	texture.owner = p_with_texture;

	RDD::TextureView tv;
	bool create_shared = true;
	bool raw_reinterpretation = false;

	if (p_view.format_override == RDC::DATA_FORMAT_MAX ||
		p_view.format_override == texture.format) {
		tv.format = texture.format;
	}
	else {
		ERR_FAIL_INDEX_V(p_view.format_override, RDC::DATA_FORMAT_MAX, RID());

		ERR_FAIL_COND_V_MSG(!texture.allowed_shared_formats.has(p_view.format_override), RID(),
			"Format override is not in the list of allowed shareable formats for original "
			"texture.");

		texture.format = p_view.format_override;
		tv.format = p_view.format_override;
		create_shared = data->driver->texture_can_make_shared_with_format(
			texture.driver_id, p_view.format_override, raw_reinterpretation);
	}

	tv.swizzle_r = p_view.swizzle_r;
	tv.swizzle_g = p_view.swizzle_g;
	tv.swizzle_b = p_view.swizzle_b;
	tv.swizzle_a = p_view.swizzle_a;

	if (create_shared) {
		texture.driver_id = data->driver->texture_create_shared(texture.driver_id, tv);
	}
	else {
		RDD::TextureView regular_view = tv;
		regular_view.format = src_texture->format;
		texture.driver_id = data->driver->texture_create_shared(texture.driver_id, regular_view);

		RDC::TextureFormat alias_format = texture.texture_format();
		alias_format.format = tv.format;
		alias_format.usage_bits =
			RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT;

		_texture_check_shared_fallback(src_texture);
		_texture_check_shared_fallback(&texture);

		texture.shared_fallback->first.second.first = data->driver->texture_create(alias_format, tv);
		texture.shared_fallback->first.first.second = raw_reinterpretation;
		data->texture_memory.add(
			data->driver->texture_get_allocation_size(texture.shared_fallback->first.second.first));
	}

	if (texture.draw_tracker != nullptr) {
		texture.draw_tracker->reference_count++;
	}

	RID id = data->texture_owner.make_rid(texture);

	if (!create_shared) {
		Texture* dst_texture = data->texture_owner.get_or_null(id);
		_texture_copy_shared(p_with_texture, src_texture, id, dst_texture);
	}

	_add_dependency(id, p_with_texture);

	return id;
}

uint32_t RenderingDevice::_texture_layer_count(Texture* p_texture)
{
	switch (p_texture->type) {
	case RDC::TEXTURE_TYPE_CUBE:
	case RDC::TEXTURE_TYPE_CUBE_ARRAY:
		return p_texture->layers * 6;
	default:
		return p_texture->layers;
	}
}

uint32_t greatest_common_denominator(uint32_t a, uint32_t b)
{
	// Euclidean algorithm.
	uint32_t t;
	while (b != 0) {
		t = b;
		b = a % b;
		a = t;
	}

	return a;
}

uint32_t least_common_multiple(uint32_t a, uint32_t b)
{
	if (a == 0 || b == 0) {
		return 0;
	}

	return (a / greatest_common_denominator(a, b)) * b;
}

uint32_t RenderingDevice::_texture_alignment(Texture* p_texture)
{
	uint32_t alignment = RDC::get_compressed_image_format_block_byte_size(p_texture->format);
	if (alignment == 1) {
		alignment = RDC::get_image_format_pixel_size(p_texture->format);
	}

	return least_common_multiple(
		alignment, data->driver->api_trait_get(RDD::API_TRAIT_TEXTURE_TRANSFER_ALIGNMENT));
}

void RenderingDevice::_texture_check_shared_fallback(Texture* p_texture)
{
	if (p_texture->shared_fallback == nullptr) {
		p_texture->shared_fallback = memnew(Texture::SharedFallback);
		p_texture->shared_fallback->first.first.first = 1;
	}
}

void RenderingDevice::_texture_update_shared_fallback(
	RID p_texture_rid, Texture* p_texture, bool p_for_writing)
{
	if (p_texture->shared_fallback == nullptr) {
		// This texture does not use any of the shared texture fallbacks.
		return;
	}

	if (p_texture->owner.is_valid()) {
		Texture* owner_texture = data->texture_owner.get_or_null(p_texture->owner);
		ERR_FAIL_NULL(owner_texture);
		if (p_for_writing) {
			// Only the main texture is used for writing when using the shared fallback.
			owner_texture->shared_fallback->first.first.first++;
		}
		else if (p_texture->shared_fallback->first.first.first !=
				   owner_texture->shared_fallback->first.first.first) {
			// Copy the contents of the main texture into the shared texture fallback slice. Update
			// the revision.
			_texture_copy_shared(p_texture->owner, owner_texture, p_texture_rid, p_texture);
			p_texture->shared_fallback->first.first.first = owner_texture->shared_fallback->first.first.first;
		}
	}
	else if (p_for_writing) {
		// Increment the revision of the texture so shared texture fallback slices must be updated.
		p_texture->shared_fallback->first.first.first++;
	}
}

void RenderingDevice::_texture_free_shared_fallback(Texture* p_texture)
{
	if (p_texture->shared_fallback != nullptr) {
		if (p_texture->shared_fallback->first.second.second != nullptr) {
			RDG::resource_tracker_free(p_texture->shared_fallback->first.second.second);
		}

		if (p_texture->shared_fallback->second.second != nullptr) {
			RDG::resource_tracker_free(p_texture->shared_fallback->second.second);
		}

		if (p_texture->shared_fallback->first.second.first.id != 0) {
			data->texture_memory.sub(
				data->driver->texture_get_allocation_size(p_texture->shared_fallback->first.second.first));
			data->driver->texture_free(p_texture->shared_fallback->first.second.first);
		}

		if (p_texture->shared_fallback->second.first.id != 0) {
			data->buffer_memory.sub(
				data->driver->buffer_get_allocation_size(p_texture->shared_fallback->second.first));
			data->driver->buffer_free(p_texture->shared_fallback->second.first);
		}

		memdelete(p_texture->shared_fallback);
		p_texture->shared_fallback = nullptr;
	}
}

void RenderingDevice::_texture_copy_shared(
	RID p_src_texture_rid, Texture* p_src_texture, RID p_dst_texture_rid, Texture* p_dst_texture)
{
	// The only type of copying allowed is from the main texture to the slice texture, as slice
	// textures are not allowed to be used for writing when using this fallback.
	DEV_ASSERT(p_src_texture != nullptr);
	DEV_ASSERT(p_dst_texture != nullptr);
	DEV_ASSERT(p_src_texture->owner.is_null());
	DEV_ASSERT(p_dst_texture->owner == p_src_texture_rid);

	_check_transfer_worker_texture(p_src_texture);

	bool src_made_mutable = _texture_make_mutable(p_src_texture, p_src_texture_rid);
	bool dst_made_mutable = _texture_make_mutable(p_dst_texture, p_dst_texture_rid);
	if (src_made_mutable || dst_made_mutable) {
		data->draw_graph.add_synchronization();
	}

	if (p_dst_texture->shared_fallback->first.first.second) {
		// If one of the textures is a main texture and they have a reinterpret buffer, we prefer
		// using that as it's guaranteed to be big enough to hold anything and it's how the shared
		// textures that don't use slices are created.
		bool src_has_buffer = p_src_texture->shared_fallback->second.first.id != 0;
		bool dst_has_buffer = p_dst_texture->shared_fallback->second.first.id != 0;
		bool from_src = p_src_texture->owner.is_null() && src_has_buffer;
		bool from_dst = p_dst_texture->owner.is_null() && dst_has_buffer;
		if (!from_src && !from_dst) {
			// If neither texture passed the condition, we just pick whichever texture has a
			// reinterpretation buffer.
			from_src = src_has_buffer;
			from_dst = dst_has_buffer;
		}

		// Pick the buffer and tracker to use from the right texture.
		RDD::BufferID shared_buffer;
		RDG::ResourceTracker* shared_buffer_tracker = nullptr;
		if (from_src) {
			shared_buffer = p_src_texture->shared_fallback->second.first;
			shared_buffer_tracker = p_src_texture->shared_fallback->second.second;
		}
		else if (from_dst) {
			shared_buffer = p_dst_texture->shared_fallback->second.first;
			shared_buffer_tracker = p_dst_texture->shared_fallback->second.second;
		}
		else {
			DEV_ASSERT(false && "This path should not be reachable.");
		}

		// Copying each mipmap from main texture to a buffer and then to the slice texture.
		thread_local LocalVector<RDD::BufferTextureCopyRegion> get_data_vector;
		thread_local LocalVector<RDG::RecordedBufferToTextureCopy> update_vector;
		get_data_vector.clear();
		update_vector.clear();

		uint32_t buffer_size = 0;
		uint32_t transfer_alignment =
			data->driver->api_trait_get(RDD::API_TRAIT_TEXTURE_TRANSFER_ALIGNMENT);

		for (uint32_t i = 0; i < p_dst_texture->layers; i++) {
			for (uint32_t j = 0; j < p_dst_texture->mipmaps; j++) {
				// FIXME: When using reinterpretation buffers, the only texture aspect supported is
				// color. Depth or stencil contents won't get copied.
				RDD::TextureSubresource texture_subresource;
				texture_subresource.first = RDD::TEXTURE_ASPECT_COLOR;
				texture_subresource.second.first = i;
				texture_subresource.second.second = j;

				RDD::TextureCopyableLayout copyable_layout;
				data->driver->texture_get_copyable_layout(
					p_dst_texture->shared_fallback->first.second.first, texture_subresource, &copyable_layout);

				uint32_t mipmap = p_dst_texture->base_mipmap + j;

				RDD::BufferTextureCopyRegion get_data_region;
				get_data_region.buffer_offset = STEPIFY(buffer_size, transfer_alignment);
				get_data_region.row_pitch = copyable_layout.second;
				get_data_region.texture_subresource.first = RDD::TEXTURE_ASPECT_COLOR;
				get_data_region.texture_subresource.second.first = p_dst_texture->base_layer + i;
				get_data_region.texture_subresource.second.second = mipmap;
				get_data_region.texture_region_size.x = MAX(1U, p_src_texture->width >> mipmap);
				get_data_region.texture_region_size.y = MAX(1U, p_src_texture->height >> mipmap);
				get_data_region.texture_region_size.z = MAX(1U, p_src_texture->depth >> mipmap);
				get_data_vector.push_back(get_data_region);

				RDG::RecordedBufferToTextureCopy update_copy;
				update_copy.first = shared_buffer;
				update_copy.second.buffer_offset = get_data_region.buffer_offset;
				update_copy.second.row_pitch = get_data_region.row_pitch;
				update_copy.second.texture_subresource.first = RDD ::TEXTURE_ASPECT_COLOR;
				update_copy.second.texture_subresource.second.first = texture_subresource.second.first;
				update_copy.second.texture_subresource.second.second = texture_subresource.second.second;
				update_copy.second.texture_region_size.x = get_data_region.texture_region_size.x;
				update_copy.second.texture_region_size.y = get_data_region.texture_region_size.y;
				update_copy.second.texture_region_size.z = get_data_region.texture_region_size.z;
				update_vector.push_back(update_copy);

				buffer_size = get_data_region.buffer_offset + copyable_layout.first;
			}
		}

		DEV_ASSERT(buffer_size <= driver->buffer_get_allocation_size(shared_buffer));

		data->draw_graph.add_texture_get_data(p_src_texture->driver_id, p_src_texture->draw_tracker,
			shared_buffer, get_data_vector, shared_buffer_tracker);
		data->draw_graph.add_texture_update(p_dst_texture->shared_fallback->first.second.first,
			p_dst_texture->shared_fallback->first.second.second, update_vector, shared_buffer_tracker);
	}
	else {
		// Raw reinterpretation is not required. Use a regular texture copy.
		RDD::TextureCopyRegion copy_region;
		copy_region.src_subresources[0] = p_src_texture->read_aspect_flags;
		copy_region.src_subresources[2] = p_dst_texture->base_layer;
		copy_region.src_subresources[3] = p_dst_texture->layers;
		copy_region.dst_subresources[0] = p_dst_texture->read_aspect_flags;
		copy_region.dst_subresources[2] = 0;
		copy_region.dst_subresources[3] = copy_region.src_subresources[3];

		// Copying each mipmap from main texture to to the slice texture.
		thread_local LocalVector<RDD::TextureCopyRegion> region_vector;
		region_vector.clear();
		for (uint32_t i = 0; i < p_dst_texture->mipmaps; i++) {
			uint32_t mipmap = p_dst_texture->base_mipmap + i;
			copy_region.src_subresources[1] = mipmap;
			copy_region.dst_subresources[1] = i;
			copy_region.size.x = MAX(1U, p_src_texture->width >> mipmap);
			copy_region.size.y = MAX(1U, p_src_texture->height >> mipmap);
			copy_region.size.z = MAX(1U, p_src_texture->depth >> mipmap);
			region_vector.push_back(copy_region);
		}

		data->draw_graph.add_texture_copy(p_src_texture->driver_id, p_src_texture->draw_tracker,
			p_dst_texture->shared_fallback->first.second.first,
			p_dst_texture->shared_fallback->first.second.second, region_vector);
	}
}

void RenderingDevice::_texture_create_reinterpret_buffer(Texture* p_texture)
{
	uint64_t row_pitch_step =
		data->driver->api_trait_get(RDD::API_TRAIT_TEXTURE_DATA_ROW_PITCH_STEP);
	uint64_t transfer_alignment =
		data->driver->api_trait_get(RDD::API_TRAIT_TEXTURE_TRANSFER_ALIGNMENT);
	uint32_t pixel_bytes = RDC::get_image_format_pixel_size(p_texture->format);
	uint32_t row_pitch = STEPIFY(p_texture->width * pixel_bytes, row_pitch_step);
	uint64_t buffer_size =
		STEPIFY(pixel_bytes * row_pitch * p_texture->height * p_texture->depth, transfer_alignment);
	p_texture->shared_fallback->second.first = data->driver->buffer_create(buffer_size,
		RDD::BUFFER_USAGE_TRANSFER_FROM_BIT | RDD::BUFFER_USAGE_TRANSFER_TO_BIT,
		RDD::MEMORY_ALLOCATION_TYPE_GPU, data->frames_drawn);
	data->buffer_memory.add(
		data->driver->buffer_get_allocation_size(p_texture->shared_fallback->second.first));

	RDG::ResourceTracker* tracker = RDG::resource_tracker_create();
	tracker->buffer_driver_id = p_texture->shared_fallback->second.first;
	p_texture->shared_fallback->second.second = tracker;
}

uint32_t RenderingDevice::_texture_vrs_method_to_usage_bits()
{
	switch (data->vrs_method) {
	case VRS_METHOD_FRAGMENT_SHADING_RATE:
		return RDD::TEXTURE_USAGE_VRS_FRAGMENT_SHADING_RATE_BIT;
	case VRS_METHOD_FRAGMENT_DENSITY_MAP:
		return RDD::TEXTURE_USAGE_VRS_FRAGMENT_DENSITY_MAP_BIT;
	default:
		return 0;
	}
}

void RenderingDevice::_texture_ensure_shareable_format(
	RID p_texture, const RDC::DataFormat& p_shareable_format)
{
	Texture* texture = data->texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(texture);
	if (!texture->allowed_shared_formats.has(p_shareable_format)) {
		texture->allowed_shared_formats.push_back(p_shareable_format);
	}
}

void RenderingDevice::_texture_clear_color(RID p_texture_rid, Texture* p_texture,
	const Color& p_color, uint32_t p_base_mipmap, uint32_t p_mipmaps, uint32_t p_base_layer,
	uint32_t p_layers)
{
	_check_transfer_worker_texture(p_texture);

	RDD::TextureSubresourceRange range;
	range.aspect = RDD::TEXTURE_ASPECT_COLOR_BIT;
	range.base_mipmap = p_texture->base_mipmap + p_base_mipmap;
	range.mipmap_count = p_mipmaps;
	range.base_layer = p_texture->base_layer + p_base_layer;
	range.layer_count = p_layers;

	// Indicate the texture will get modified for the shared texture fallback.
	_texture_update_shared_fallback(p_texture_rid, p_texture, true);

	if (_texture_make_mutable(p_texture, p_texture_rid)) {
		// The texture must be mutable to be used as a clear destination.
		data->draw_graph.add_synchronization();
	}

	data->draw_graph.add_texture_clear_color(
		p_texture->driver_id, p_texture->draw_tracker, p_color, range);
}

bool RenderingDevice::texture_is_shared(RID p_texture)
{
	ERR_RENDER_THREAD_GUARD_V(false);

	Texture* tex = data->texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, false);
	return tex->owner.is_valid();
}

bool RenderingDevice::texture_is_valid(RID p_texture)
{
	ERR_RENDER_THREAD_GUARD_V(false);

	return data->texture_owner.owns(p_texture);
}

RDC::TextureFormat RenderingDevice::texture_get_format(RID p_texture)
{
	ERR_RENDER_THREAD_GUARD_V(RDC::TextureFormat());

	Texture* tex = data->texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, RDC::TextureFormat());

	RDC::TextureFormat tf;

	tf.format = tex->format;
	tf.width = tex->width;
	tf.height = tex->height;
	tf.depth = tex->depth;

	tf.array_layers = tex->layers;
	tf.mipmaps = tex->mipmaps;

	tf.texture_type = tex->type;
	tf.samples = tex->samples;
	tf.usage_bits = tex->usage_flags;
	tf.shareable_formats = tex->allowed_shared_formats;
	tf.is_resolve_buffer = tex->is_resolve_buffer;
	tf.is_discardable = tex->is_discardable;

	return tf;
}

Size2i RenderingDevice::texture_size(RID p_texture)
{
	ERR_RENDER_THREAD_GUARD_V(Size2i());

	Texture* tex = data->texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, Size2i());
	return Size2i(tex->width, tex->height);
}

Error RenderingDevice::texture_copy(RID p_from_texture, RID p_to_texture, const Vector3& p_from,
	const Vector3& p_to, const Vector3& p_size, uint32_t p_src_mipmap, uint32_t p_dst_mipmap,
	uint32_t p_src_layer, uint32_t p_dst_layer)
{
	ERR_RENDER_THREAD_GUARD_V(ERR_UNAVAILABLE);

	Texture* src_tex = data->texture_owner.get_or_null(p_from_texture);
	ERR_FAIL_NULL_V(src_tex, ERR_INVALID_PARAMETER);

	ERR_FAIL_COND_V_MSG(src_tex->bound, ERR_INVALID_PARAMETER,
		"Source texture can't be copied while a draw list that uses it as part of a framebuffer is "
		"being created. Ensure the draw list is finalized (and that the color/depth texture using "
		"it is not set to `RenderingDevice.FINAL_ACTION_CONTINUE`) to copy this texture.");
	ERR_FAIL_COND_V_MSG(!(src_tex->usage_flags & RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT),
		ERR_INVALID_PARAMETER,
		"Source texture requires the `RenderingDevice.TEXTURE_USAGE_CAN_COPY_FROM_BIT` to be set "
		"to be retrieved.");

	ERR_FAIL_COND_V(p_size.x == 0, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_size.y == 0, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_size.z == 0, ERR_INVALID_PARAMETER);

	uint32_t src_width, src_height, src_depth;
	RDC::get_image_format_required_size(src_tex->format, src_tex->width, src_tex->height,
		src_tex->depth, p_src_mipmap + 1, &src_width, &src_height, &src_depth);

	ERR_FAIL_COND_V(p_from.x < 0 || p_from.x + p_size.x > src_width, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_from.y < 0 || p_from.y + p_size.y > src_height, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_from.z < 0 || p_from.z + p_size.z > src_depth, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_src_mipmap >= src_tex->mipmaps, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_src_layer >= src_tex->layers, ERR_INVALID_PARAMETER);

	Texture* dst_tex = data->texture_owner.get_or_null(p_to_texture);
	ERR_FAIL_NULL_V(dst_tex, ERR_INVALID_PARAMETER);

	ERR_FAIL_COND_V_MSG(dst_tex->bound, ERR_INVALID_PARAMETER,
		"Destination texture can't be copied while a draw list that uses it as part of a "
		"framebuffer is being created. Ensure the draw list is finalized (and that the color/depth "
		"texture using it is not set to `RenderingDevice.FINAL_ACTION_CONTINUE`) to copy this "
		"texture.");
	ERR_FAIL_COND_V_MSG(!(dst_tex->usage_flags & RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT),
		ERR_INVALID_PARAMETER,
		"Destination texture requires the `RenderingDevice.TEXTURE_USAGE_CAN_COPY_TO_BIT` to be "
		"set to be retrieved.");

	uint32_t dst_width, dst_height, dst_depth;
	RDC::get_image_format_required_size(dst_tex->format, dst_tex->width, dst_tex->height,
		dst_tex->depth, p_dst_mipmap + 1, &dst_width, &dst_height, &dst_depth);

	ERR_FAIL_COND_V(p_to.x < 0 || p_to.x + p_size.x > dst_width, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_to.y < 0 || p_to.y + p_size.y > dst_height, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_to.z < 0 || p_to.z + p_size.z > dst_depth, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_dst_mipmap >= dst_tex->mipmaps, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_dst_layer >= dst_tex->layers, ERR_INVALID_PARAMETER);

	ERR_FAIL_COND_V_MSG(src_tex->read_aspect_flags != dst_tex->read_aspect_flags,
		ERR_INVALID_PARAMETER,
		"Source and destination texture must be of the same type (color or depth).");

	_check_transfer_worker_texture(src_tex);
	_check_transfer_worker_texture(dst_tex);

	RDD::TextureCopyRegion copy_region;
	copy_region.src_subresources[0] = src_tex->read_aspect_flags;
	copy_region.src_subresources[1] = p_src_mipmap;
	copy_region.src_subresources[2] = p_src_layer;
	copy_region.src_subresources[3] = 1;
	copy_region.src_offset = p_from;

	copy_region.dst_subresources[0] = dst_tex->read_aspect_flags;
	copy_region.dst_subresources[1] = p_dst_mipmap;
	copy_region.dst_subresources[2] = p_dst_layer;
	copy_region.dst_subresources[3] = 1;
	copy_region.dst_offset = p_to;

	copy_region.size = p_size;

	// Indicate the texture will get modified for the shared texture fallback.
	_texture_update_shared_fallback(p_to_texture, dst_tex, true);

	// The textures must be mutable to be used in the copy operation.
	bool src_made_mutable = _texture_make_mutable(src_tex, p_from_texture);
	bool dst_made_mutable = _texture_make_mutable(dst_tex, p_to_texture);
	if (src_made_mutable || dst_made_mutable) {
		data->draw_graph.add_synchronization();
	}

	data->draw_graph.add_texture_copy(src_tex->driver_id, src_tex->draw_tracker, dst_tex->driver_id,
		dst_tex->draw_tracker, copy_region);

	return OK;
}

Error RenderingDevice::texture_resolve_multisample(RID p_from_texture, RID p_to_texture)
{
	ERR_RENDER_THREAD_GUARD_V(ERR_UNAVAILABLE);

	Texture* src_tex = data->texture_owner.get_or_null(p_from_texture);
	ERR_FAIL_NULL_V(src_tex, ERR_INVALID_PARAMETER);

	ERR_FAIL_COND_V_MSG(src_tex->bound, ERR_INVALID_PARAMETER,
		"Source texture can't be copied while a draw list that uses it as part of a framebuffer is "
		"being created. Ensure the draw list is finalized (and that the color/depth texture using "
		"it is not set to `RenderingDevice.FINAL_ACTION_CONTINUE`) to copy this texture.");
	ERR_FAIL_COND_V_MSG(!(src_tex->usage_flags & RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT),
		ERR_INVALID_PARAMETER,
		"Source texture requires the `RenderingDevice.TEXTURE_USAGE_CAN_COPY_FROM_BIT` to be set "
		"to be retrieved.");

	ERR_FAIL_COND_V_MSG(src_tex->type != RDC::TEXTURE_TYPE_2D, ERR_INVALID_PARAMETER,
		"Source texture must be 2D (or a slice of a 3D/Cube texture)");
	ERR_FAIL_COND_V_MSG(src_tex->samples == RDC::TEXTURE_SAMPLES_1, ERR_INVALID_PARAMETER,
		"Source texture must be multisampled.");

	Texture* dst_tex = data->texture_owner.get_or_null(p_to_texture);
	ERR_FAIL_NULL_V(dst_tex, ERR_INVALID_PARAMETER);

	ERR_FAIL_COND_V_MSG(dst_tex->bound, ERR_INVALID_PARAMETER,
		"Destination texture can't be copied while a draw list that uses it as part of a "
		"framebuffer is being created. Ensure the draw list is finalized (and that the color/depth "
		"texture using it is not set to `RenderingDevice.FINAL_ACTION_CONTINUE`) to copy this "
		"texture.");
	ERR_FAIL_COND_V_MSG(!(dst_tex->usage_flags & RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT),
		ERR_INVALID_PARAMETER,
		"Destination texture requires the `RenderingDevice.TEXTURE_USAGE_CAN_COPY_TO_BIT` to be "
		"set to be retrieved.");

	ERR_FAIL_COND_V_MSG(dst_tex->type != RDC::TEXTURE_TYPE_2D, ERR_INVALID_PARAMETER,
		"Destination texture must be 2D (or a slice of a 3D/Cube texture).");
	ERR_FAIL_COND_V_MSG(dst_tex->samples != RDC::TEXTURE_SAMPLES_1, ERR_INVALID_PARAMETER,
		"Destination texture must not be multisampled.");

	ERR_FAIL_COND_V_MSG(src_tex->format != dst_tex->format, ERR_INVALID_PARAMETER,
		"Source and Destination textures must be the same format.");
	ERR_FAIL_COND_V_MSG(src_tex->width != dst_tex->width && src_tex->height != dst_tex->height &&
							src_tex->depth != dst_tex->depth,
		ERR_INVALID_PARAMETER, "Source and Destination textures must have the same dimensions.");

	ERR_FAIL_COND_V_MSG(src_tex->read_aspect_flags != dst_tex->read_aspect_flags,
		ERR_INVALID_PARAMETER,
		"Source and destination texture must be of the same type (color or depth).");

	// Indicate the texture will get modified for the shared texture fallback.
	_texture_update_shared_fallback(p_to_texture, dst_tex, true);

	_check_transfer_worker_texture(src_tex);
	_check_transfer_worker_texture(dst_tex);

	// The textures must be mutable to be used in the resolve operation.
	bool src_made_mutable = _texture_make_mutable(src_tex, p_from_texture);
	bool dst_made_mutable = _texture_make_mutable(dst_tex, p_to_texture);
	if (src_made_mutable || dst_made_mutable) {
		data->draw_graph.add_synchronization();
	}

	data->draw_graph.add_texture_resolve(src_tex->driver_id, src_tex->draw_tracker,
		dst_tex->driver_id, dst_tex->draw_tracker, src_tex->base_layer, src_tex->base_mipmap,
		dst_tex->base_layer, dst_tex->base_mipmap);

	return OK;
}

void RenderingDevice::texture_set_discardable(RID p_texture, bool p_discardable)
{
	ERR_RENDER_THREAD_GUARD();

	Texture* texture = data->texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(texture);

	texture->is_discardable = p_discardable;

	if (texture->draw_tracker != nullptr) {
		texture->draw_tracker->is_discardable = p_discardable;
	}

	if (texture->shared_fallback != nullptr &&
		texture->shared_fallback->first.second.second != nullptr) {
		texture->shared_fallback->first.second.second->is_discardable = p_discardable;
	}
}

bool RenderingDevice::texture_is_discardable(RID p_texture)
{
	ERR_RENDER_THREAD_GUARD_V(false);

	Texture* texture = data->texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(texture, false);

	return texture->is_discardable;
}

Error RenderingDevice::texture_clear(RID p_texture, const Color& p_color, uint32_t p_base_mipmap,
	uint32_t p_mipmaps, uint32_t p_base_layer, uint32_t p_layers)
{
	ERR_RENDER_THREAD_GUARD_V(ERR_UNAVAILABLE);

	Texture* src_tex = data->texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(src_tex, ERR_INVALID_PARAMETER);

	ERR_FAIL_COND_V_MSG(src_tex->bound, ERR_INVALID_PARAMETER,
		"Source texture can't be cleared while a draw list that uses it as part of a framebuffer "
		"is being created. Ensure the draw list is finalized (and that the color/depth texture "
		"using it is not set to `RenderingDevice.FINAL_ACTION_CONTINUE`) to clear this texture.");

	ERR_FAIL_COND_V(p_layers == 0, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_mipmaps == 0, ERR_INVALID_PARAMETER);

	ERR_FAIL_COND_V_MSG(!(src_tex->usage_flags & RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT),
		ERR_INVALID_PARAMETER,
		"Source texture requires the `RenderingDevice.TEXTURE_USAGE_CAN_COPY_TO_BIT` to be set to "
		"be cleared.");

	ERR_FAIL_COND_V(p_base_mipmap + p_mipmaps > src_tex->mipmaps, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_base_layer + p_layers > src_tex->layers, ERR_INVALID_PARAMETER);

	_texture_clear_color(
		p_texture, src_tex, p_color, p_base_mipmap, p_mipmaps, p_base_layer, p_layers);

	return OK;
}

bool RenderingDevice::texture_is_format_supported_for_usage(
	RDC::DataFormat p_format, uint32_t p_usage)
{
	ERR_FAIL_INDEX_V(p_format, RDC::DATA_FORMAT_MAX, false);

	bool cpu_readable = (p_usage & RDC::TEXTURE_USAGE_CPU_READ_BIT);
	uint32_t supported =
		data->driver->texture_get_usages_supported_by_format(p_format, cpu_readable);
	bool any_unsupported = (((int64_t)supported) | ((int64_t)p_usage)) != ((int64_t)supported);
	return !any_unsupported;
}

RDD::RenderPassID RenderingDevice::_render_pass_create(RenderingDeviceDriver* p_driver,
	const Vector<AttachmentFormat>& p_attachments, const Vector<FramebufferPass>& p_passes,
	VectorView<RDD::AttachmentLoadOp> p_load_ops, VectorView<RDD::AttachmentStoreOp> p_store_ops,
	uint32_t p_view_count, VRSMethod p_vrs_method, int32_t p_vrs_attachment,
	Size2i p_vrs_texel_size, Vector<RDC::TextureSamples>* r_samples)
{
	// NOTE:
	// Before the refactor to RenderingDevice-RenderingDeviceDriver, there was commented out code to
	// specify dependencies to external subpasses. Since it had been unused for a long timel it
	// wasn't ported to the new architecture.

	LocalVector<int32_t> attachment_last_pass;
	attachment_last_pass.resize(p_attachments.size());

	if (p_view_count > 1) {
		const RDD::MultiviewCapabilities& capabilities = p_driver->get_multiview_capabilities();

		// This only works with multiview!
		ERR_FAIL_COND_V_MSG(
			!capabilities.first.first, RDD::RenderPassID(), "Multiview not supported");

		// Make sure we limit this to the number of views we support.
		ERR_FAIL_COND_V_MSG(p_view_count > capabilities.second.first, RDD::RenderPassID(),
			"Hardware does not support requested number of views for Multiview render pass");
	}

	LocalVector<RDD::Attachment> attachments;
	LocalVector<uint32_t> attachment_remap;

	for (int i = 0; i < p_attachments.size(); i++) {
		if (p_attachments[i].usage_flags == AttachmentFormat::UNUSED_ATTACHMENT) {
			attachment_remap.push_back(RDD::AttachmentReference::UNUSED);
			continue;
		}

		ERR_FAIL_INDEX_V(p_attachments[i].format, RDC::DATA_FORMAT_MAX, RDD::RenderPassID());
		ERR_FAIL_INDEX_V(p_attachments[i].samples, RDC::TEXTURE_SAMPLES_MAX, RDD::RenderPassID());
		ERR_FAIL_COND_V_MSG(
			!(p_attachments[i].usage_flags & (RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT |
												 RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
												 RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT |
												 RDC::TEXTURE_USAGE_INPUT_ATTACHMENT_BIT |
												 RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT)),
			RDD::RenderPassID(),
			"Texture format for index (" + itos(i) +
				") requires an attachment (color, depth-stencil, input or VRS) bit set.");

		RDD::Attachment description;
		description.format = p_attachments[i].format;
		description.samples = p_attachments[i].samples;

		// We can setup a framebuffer where we write to our VRS texture to set it up.
		// We make the assumption here that if our texture is actually used as our VRS attachment.
		// It is used as such for each subpass. This is fairly certain seeing the restrictions on
		// subpasses.
		bool is_vrs = (p_attachments[i].usage_flags & RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT) &&
					  i == p_vrs_attachment;
		if (is_vrs) {
			description.load_op = RDD::ATTACHMENT_LOAD_OP_LOAD;
			description.store_op = RDD::ATTACHMENT_STORE_OP_DONT_CARE;
			description.stencil_load_op = RDD::ATTACHMENT_LOAD_OP_DONT_CARE;
			description.stencil_store_op = RDD::ATTACHMENT_STORE_OP_DONT_CARE;
			description.initial_layout = _vrs_layout_from_method(p_vrs_method);
			description.final_layout = _vrs_layout_from_method(p_vrs_method);
		}
		else {
			if (p_attachments[i].usage_flags & RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT) {
				description.load_op = p_load_ops[i];
				description.store_op = p_store_ops[i];
				description.stencil_load_op = RDD::ATTACHMENT_LOAD_OP_DONT_CARE;
				description.stencil_store_op = RDD::ATTACHMENT_STORE_OP_DONT_CARE;
				description.initial_layout = RDD::TEXTURE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
				description.final_layout = RDD::TEXTURE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			}
			else if (p_attachments[i].usage_flags &
					   RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) {
				description.load_op = p_load_ops[i];
				description.store_op = p_store_ops[i];
				description.stencil_load_op = p_load_ops[i];
				description.stencil_store_op = p_store_ops[i];
				description.initial_layout = RDD::TEXTURE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
				description.final_layout = RDD::TEXTURE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
			}
			else if (p_attachments[i].usage_flags &
					   RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT) {
				description.load_op = p_load_ops[i];
				description.store_op = p_store_ops[i];
				description.stencil_load_op = p_load_ops[i];
				description.stencil_store_op = p_store_ops[i];
				description.initial_layout = RDD::TEXTURE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
				description.final_layout = RDD::TEXTURE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
			}
			else {
				description.load_op = RDD::ATTACHMENT_LOAD_OP_DONT_CARE;
				description.store_op = RDD::ATTACHMENT_STORE_OP_DONT_CARE;
				description.stencil_load_op = RDD::ATTACHMENT_LOAD_OP_DONT_CARE;
				description.stencil_store_op = RDD::ATTACHMENT_STORE_OP_DONT_CARE;
				description.initial_layout = RDD::TEXTURE_LAYOUT_UNDEFINED;
				description.final_layout = RDD::TEXTURE_LAYOUT_UNDEFINED;
			}
		}

		attachment_last_pass[i] = -1;
		attachment_remap.push_back(attachments.size());
		attachments.push_back(description);
	}

	LocalVector<RDD::Subpass> subpasses;
	subpasses.resize(p_passes.size());
	LocalVector<RDD::SubpassDependency> subpass_dependencies;

	for (int i = 0; i < p_passes.size(); i++) {
		const FramebufferPass* pass = &p_passes[i];
		RDD::Subpass& subpass = subpasses[i];

		RDC::TextureSamples texture_samples = RDC::TEXTURE_SAMPLES_1;
		bool is_multisample_first = true;

		for (int j = 0; j < pass->color_attachments.size(); j++) {
			int32_t attachment = pass->color_attachments[j];
			RDD::AttachmentReference reference;
			if (attachment == RDC::ATTACHMENT_UNUSED) {
				reference.attachment = RDD::AttachmentReference::UNUSED;
				reference.layout = RDD::TEXTURE_LAYOUT_UNDEFINED;
			}
			else {
				ERR_FAIL_INDEX_V_MSG(attachment, p_attachments.size(), RDD::RenderPassID(),
					"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
						itos(i) + "), color attachment (" + itos(j) + ").");
				ERR_FAIL_COND_V_MSG(!(p_attachments[attachment].usage_flags &
										RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT),
					RDD::RenderPassID(),
					"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
						itos(i) +
						"), it's marked as depth, but it's not usable as color attachment.");
				ERR_FAIL_COND_V_MSG(attachment_last_pass[attachment] == i, RDD::RenderPassID(),
					"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
						itos(i) + "), it already was used for something else before in this pass.");

				if (is_multisample_first) {
					texture_samples = p_attachments[attachment].samples;
					is_multisample_first = false;
				}
				else {
					ERR_FAIL_COND_V_MSG(texture_samples != p_attachments[attachment].samples,
						RDD::RenderPassID(),
						"Invalid framebuffer format attachment(" + itos(attachment) +
							"), in pass (" + itos(i) +
							"), if an attachment is marked as multisample, all of them should be "
							"multisample and use the same number of samples.");
				}
				reference.attachment = attachment_remap[attachment];
				reference.layout = RDD::TEXTURE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
				attachment_last_pass[attachment] = i;
			}
			reference.aspect = RDD::TEXTURE_ASPECT_COLOR_BIT;
			subpass.color_references.push_back(reference);
		}

		for (int j = 0; j < pass->input_attachments.size(); j++) {
			int32_t attachment = pass->input_attachments[j];
			RDD::AttachmentReference reference;
			if (attachment == RDC::ATTACHMENT_UNUSED) {
				reference.attachment = RDD::AttachmentReference::UNUSED;
				reference.layout = RDD::TEXTURE_LAYOUT_UNDEFINED;
			}
			else {
				ERR_FAIL_INDEX_V_MSG(attachment, p_attachments.size(), RDD::RenderPassID(),
					"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
						itos(i) + "), input attachment (" + itos(j) + ").");
				ERR_FAIL_COND_V_MSG(!(p_attachments[attachment].usage_flags &
										RDC::TEXTURE_USAGE_INPUT_ATTACHMENT_BIT),
					RDD::RenderPassID(),
					"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
						itos(i) + "), it isn't marked as an input texture.");
				ERR_FAIL_COND_V_MSG(attachment_last_pass[attachment] == i, RDD::RenderPassID(),
					"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
						itos(i) + "), it already was used for something else before in this pass.");
				reference.attachment = attachment_remap[attachment];
				reference.layout = RDD::TEXTURE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
				attachment_last_pass[attachment] = i;
			}
			reference.aspect = RDD::TEXTURE_ASPECT_COLOR_BIT;
			subpass.input_references.push_back(reference);
		}

		if (pass->resolve_attachments.size() > 0) {
			ERR_FAIL_COND_V_MSG(pass->resolve_attachments.size() != pass->color_attachments.size(),
				RDD::RenderPassID(),
				"The amount of resolve attachments (" + itos(pass->resolve_attachments.size()) +
					") must match the number of color attachments (" +
					itos(pass->color_attachments.size()) + ").");
			ERR_FAIL_COND_V_MSG(texture_samples == RDC::TEXTURE_SAMPLES_1, RDD::RenderPassID(),
				"Resolve attachments specified, but color attachments are not multisample.");
		}
		for (int j = 0; j < pass->resolve_attachments.size(); j++) {
			int32_t attachment = pass->resolve_attachments[j];
			attachments[attachment].load_op = RDD::ATTACHMENT_LOAD_OP_DONT_CARE;

			RDD::AttachmentReference reference;
			if (attachment == RDC::ATTACHMENT_UNUSED) {
				reference.attachment = RDD::AttachmentReference::UNUSED;
				reference.layout = RDD::TEXTURE_LAYOUT_UNDEFINED;
			}
			else {
				ERR_FAIL_INDEX_V_MSG(attachment, p_attachments.size(), RDD::RenderPassID(),
					"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
						itos(i) + "), resolve attachment (" + itos(j) + ").");
				ERR_FAIL_COND_V_MSG(pass->color_attachments[j] == RDC::ATTACHMENT_UNUSED,
					RDD::RenderPassID(),
					"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
						itos(i) + "), resolve attachment (" + itos(j) +
						"), the respective color attachment is marked as unused.");
				ERR_FAIL_COND_V_MSG(!(p_attachments[attachment].usage_flags &
										RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT),
					RDD::RenderPassID(),
					"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
						itos(i) + "), resolve attachment, it isn't marked as a color texture.");
				ERR_FAIL_COND_V_MSG(attachment_last_pass[attachment] == i, RDD::RenderPassID(),
					"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
						itos(i) + "), it already was used for something else before in this pass.");
				bool multisample = p_attachments[attachment].samples > RDC::TEXTURE_SAMPLES_1;
				ERR_FAIL_COND_V_MSG(multisample, RDD::RenderPassID(),
					"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
						itos(i) + "), resolve attachments can't be multisample.");
				reference.attachment = attachment_remap[attachment];
				reference.layout = RDD::
					TEXTURE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; // RDD::TEXTURE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
				attachment_last_pass[attachment] = i;
			}
			reference.aspect = RDD::TEXTURE_ASPECT_COLOR_BIT;
			subpass.resolve_references.push_back(reference);
		}

		if (pass->depth_attachment != RDC::ATTACHMENT_UNUSED) {
			int32_t attachment = pass->depth_attachment;
			ERR_FAIL_INDEX_V_MSG(attachment, p_attachments.size(), RDD::RenderPassID(),
				"Invalid framebuffer depth format attachment(" + itos(attachment) + "), in pass (" +
					itos(i) + "), depth attachment.");
			ERR_FAIL_COND_V_MSG(!(p_attachments[attachment].usage_flags &
									RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT),
				RDD::RenderPassID(),
				"Invalid framebuffer depth format attachment(" + itos(attachment) + "), in pass (" +
					itos(i) + "), it's marked as depth, but it's not a depth attachment.");
			ERR_FAIL_COND_V_MSG(attachment_last_pass[attachment] == i, RDD::RenderPassID(),
				"Invalid framebuffer depth format attachment(" + itos(attachment) + "), in pass (" +
					itos(i) + "), it already was used for something else before in this pass.");
			subpass.depth_stencil_reference.attachment = attachment_remap[attachment];
			subpass.depth_stencil_reference.layout =
				RDD::TEXTURE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
			attachment_last_pass[attachment] = i;

			if (is_multisample_first) {
				texture_samples = p_attachments[attachment].samples;
				is_multisample_first = false;
			}
			else {
				ERR_FAIL_COND_V_MSG(texture_samples != p_attachments[attachment].samples,
					RDD::RenderPassID(),
					"Invalid framebuffer depth format attachment(" + itos(attachment) +
						"), in pass (" + itos(i) +
						"), if an attachment is marked as multisample, all of them should be "
						"multisample and use the same number of samples including the depth.");
			}

			if (pass->depth_resolve_attachment != RDC::ATTACHMENT_UNUSED) {
				attachment = pass->depth_resolve_attachment;

				// As our fallbacks are handled outside of our pass, we should never be setting up a
				// render pass with a depth resolve attachment when not supported.
				ERR_FAIL_COND_V_MSG(!p_driver->has_feature(RDC::SUPPORTS_FRAMEBUFFER_DEPTH_RESOLVE),
					RDD::RenderPassID(),
					"Invalid framebuffer depth format attachment(" + itos(attachment) +
						"), in pass (" + itos(i) +
						"), a depth resolve attachment was supplied when driver doesn't support "
						"this feature.");

				ERR_FAIL_INDEX_V_MSG(attachment, p_attachments.size(), RDD::RenderPassID(),
					"Invalid framebuffer depth resolve format attachment(" + itos(attachment) +
						"), in pass (" + itos(i) + "), depth resolve attachment.");
				ERR_FAIL_COND_V_MSG(!(p_attachments[attachment].usage_flags &
										RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT),
					RDD::RenderPassID(),
					"Invalid framebuffer depth resolve format attachment(" + itos(attachment) +
						"), in pass (" + itos(i) +
						"), it's marked as depth, but it's not a depth resolve attachment.");
				ERR_FAIL_COND_V_MSG(attachment_last_pass[attachment] == i, RDD::RenderPassID(),
					"Invalid framebuffer depth resolve format attachment(" + itos(attachment) +
						"), in pass (" + itos(i) +
						"), it already was used for something else before in this pass.");

				subpass.depth_resolve_reference.attachment = attachment_remap[attachment];
				subpass.depth_resolve_reference.layout =
					RDD::TEXTURE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
				attachment_last_pass[attachment] = i;
			}

		}
		else {
			subpass.depth_stencil_reference.attachment = RDD::AttachmentReference::UNUSED;
			subpass.depth_stencil_reference.layout = RDD::TEXTURE_LAYOUT_UNDEFINED;
		}

		if (p_vrs_method == VRS_METHOD_FRAGMENT_SHADING_RATE && p_vrs_attachment >= 0) {
			int32_t attachment = p_vrs_attachment;
			ERR_FAIL_INDEX_V_MSG(attachment, p_attachments.size(), RDD::RenderPassID(),
				"Invalid framebuffer VRS format attachment(" + itos(attachment) + "), in pass (" +
					itos(i) + "), VRS attachment.");
			ERR_FAIL_COND_V_MSG(
				!(p_attachments[attachment].usage_flags & RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT),
				RDD::RenderPassID(),
				"Invalid framebuffer VRS format attachment(" + itos(attachment) + "), in pass (" +
					itos(i) + "), it's marked as VRS, but it's not a VRS attachment.");
			ERR_FAIL_COND_V_MSG(attachment_last_pass[attachment] == i, RDD::RenderPassID(),
				"Invalid framebuffer VRS attachment(" + itos(attachment) + "), in pass (" +
					itos(i) + "), it already was used for something else before in this pass.");

			subpass.fragment_shading_rate_reference.attachment = attachment_remap[attachment];
			subpass.fragment_shading_rate_reference.layout =
				RDD::TEXTURE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL;
			subpass.fragment_shading_rate_texel_size = p_vrs_texel_size;

			attachment_last_pass[attachment] = i;
		}

		for (int j = 0; j < pass->preserve_attachments.size(); j++) {
			int32_t attachment = pass->preserve_attachments[j];

			ERR_FAIL_COND_V_MSG(attachment == RDC::ATTACHMENT_UNUSED, RDD::RenderPassID(),
				"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
					itos(i) + "), preserve attachment (" + itos(j) +
					"). Preserve attachments can't be unused.");

			ERR_FAIL_INDEX_V_MSG(attachment, p_attachments.size(), RDD::RenderPassID(),
				"Invalid framebuffer format attachment(" + itos(attachment) + "), in pass (" +
					itos(i) + "), preserve attachment (" + itos(j) + ").");

			if (attachment_last_pass[attachment] != i) {
				// Preserve can still be used to keep depth or color from being discarded after use.
				attachment_last_pass[attachment] = i;
				subpasses[i].preserve_attachments.push_back(attachment);
			}
		}

		if (r_samples) {
			r_samples->push_back(texture_samples);
		}

		if (i > 0) {
			RDD::SubpassDependency dependency;
			dependency.src_subpass = i - 1;
			dependency.dst_subpass = i;
			dependency.src_stages = (RDD::PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
									 RDD::PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
									 RDD::PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT);
			dependency.dst_stages = (RDD::PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
									 RDD::PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
									 RDD::PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT |
									 RDD::PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
			dependency.src_access = (RDD::BARRIER_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
									 RDD::BARRIER_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
			dependency.dst_access = (RDD::BARRIER_ACCESS_COLOR_ATTACHMENT_READ_BIT |
									 RDD::BARRIER_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
									 RDD::BARRIER_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
									 RDD::BARRIER_ACCESS_INPUT_ATTACHMENT_READ_BIT);
			subpass_dependencies.push_back(dependency);
		}
	}

	RDD::AttachmentReference fragment_density_map_attachment_reference;
	if (p_vrs_method == VRS_METHOD_FRAGMENT_DENSITY_MAP && p_vrs_attachment >= 0) {
		fragment_density_map_attachment_reference.attachment = p_vrs_attachment;
		fragment_density_map_attachment_reference.layout =
			RDD::TEXTURE_LAYOUT_FRAGMENT_DENSITY_MAP_ATTACHMENT_OPTIMAL;
	}

	RDD::RenderPassID render_pass = p_driver->render_pass_create(attachments, subpasses,
		subpass_dependencies, p_view_count, fragment_density_map_attachment_reference);
	ERR_FAIL_COND_V(!render_pass, RDD::RenderPassID());

	return render_pass;
}

RDD::RenderPassID RenderingDevice::_render_pass_create_from_graph(RenderingDeviceDriver* p_driver,
	VectorView<RDD::AttachmentLoadOp> p_load_ops, VectorView<RDD::AttachmentStoreOp> p_store_ops,
	void* p_user_data)
{
	DEV_ASSERT(p_driver != nullptr);
	DEV_ASSERT(p_user_data != nullptr);

	// The graph delegates the creation of the render pass to the user according to the load and
	// store ops that were determined as necessary after resolving the dependencies between
	// commands. This function creates a render pass for the framebuffer accordingly.
	const FramebufferFormatKey* key = (const FramebufferFormatKey*)(p_user_data);
	return _render_pass_create(p_driver, key->attachments, key->passes, p_load_ops, p_store_ops,
		key->view_count, key->vrs_method, key->vrs_attachment, key->vrs_texel_size);
}

RDG::ResourceUsage RenderingDevice::_vrs_usage_from_method(VRSMethod p_method)
{
	switch (p_method) {
	case VRS_METHOD_FRAGMENT_SHADING_RATE:
		return RDG::RESOURCE_USAGE_ATTACHMENT_FRAGMENT_SHADING_RATE_READ;
	case VRS_METHOD_FRAGMENT_DENSITY_MAP:
		return RDG::RESOURCE_USAGE_ATTACHMENT_FRAGMENT_DENSITY_MAP_READ;
	default:
		return RDG::RESOURCE_USAGE_NONE;
	}
}

RDD::PipelineStageBits RenderingDevice::_vrs_stages_from_method(VRSMethod p_method)
{
	switch (p_method) {
	case VRS_METHOD_FRAGMENT_SHADING_RATE:
		return RDD::PIPELINE_STAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT;
	case VRS_METHOD_FRAGMENT_DENSITY_MAP:
		return RDD::PIPELINE_STAGE_FRAGMENT_DENSITY_PROCESS_BIT;
	default:
		return RDD::PipelineStageBits(0);
	}
}

RDD::TextureLayout RenderingDevice::_vrs_layout_from_method(VRSMethod p_method)
{
	switch (p_method) {
	case VRS_METHOD_FRAGMENT_SHADING_RATE:
		return RDD::TEXTURE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL;
	case VRS_METHOD_FRAGMENT_DENSITY_MAP:
		return RDD::TEXTURE_LAYOUT_FRAGMENT_DENSITY_MAP_ATTACHMENT_OPTIMAL;
	default:
		return RDD::TEXTURE_LAYOUT_UNDEFINED;
	}
}

void RenderingDevice::_vrs_detect_method()
{
	const RDD::FragmentShadingRateCapabilities& fsr_capabilities =
		data->driver->get_fragment_shading_rate_capabilities();
	const RDD::FragmentDensityMapCapabilities& fdm_capabilities =
		data->driver->get_fragment_density_map_capabilities();
	if (tuple_get<5>(fsr_capabilities)) {
		data->vrs_method = VRS_METHOD_FRAGMENT_SHADING_RATE;
	}
	else if (tuple_get<3>(fdm_capabilities)) {
		data->vrs_method = VRS_METHOD_FRAGMENT_DENSITY_MAP;
	}

	switch (data->vrs_method) {
	case VRS_METHOD_FRAGMENT_SHADING_RATE:
		data->vrs_format = RDC::DATA_FORMAT_R8_UINT;
		data->vrs_texel_size = Vector2i(16, 16).clamp(
			tuple_get<0>(fsr_capabilities), tuple_get<1>(fsr_capabilities));
		break;
	case VRS_METHOD_FRAGMENT_DENSITY_MAP:
		data->vrs_format = RDC::DATA_FORMAT_R8G8_UNORM;
		data->vrs_texel_size = Vector2i(32, 32).clamp(
			tuple_get<0>(fdm_capabilities), tuple_get<1>(fdm_capabilities));
		break;
	default:
		break;
	}
}

RD::VRSMethod RenderingDevice::vrs_get_method() { return data->vrs_method; }

RDC::DataFormat RenderingDevice::vrs_get_format() { return data->vrs_format; }

Size2i RenderingDevice::vrs_get_texel_size() { return data->vrs_texel_size; }

RenderingDevice::FramebufferFormatID RenderingDevice::framebuffer_format_create(
	const Vector<AttachmentFormat>& p_format, uint32_t p_view_count,
	int32_t p_fragment_density_map_attachment)
{
	FramebufferPass pass;
	for (int i = 0; i < p_format.size(); i++) {
		if (p_format[i].usage_flags & RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) {
			pass.depth_attachment = i;
		}
		else if (p_format[i].usage_flags & RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT) {
			pass.depth_resolve_attachment = i;
		}
		else {
			pass.color_attachments.push_back(i);
		}
	}

	Vector<FramebufferPass> passes;
	passes.push_back(pass);
	return framebuffer_format_create_multipass(
		p_format, passes, p_view_count, p_fragment_density_map_attachment);
}

RenderingDevice::FramebufferFormatID RenderingDevice::framebuffer_format_create_multipass(
	const Vector<AttachmentFormat>& p_attachments, const Vector<FramebufferPass>& p_passes,
	uint32_t p_view_count, int32_t p_vrs_attachment)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	FramebufferFormatKey key;
	key.attachments = p_attachments;
	key.passes = p_passes;
	key.view_count = p_view_count;
	key.vrs_method = data->vrs_method;
	key.vrs_attachment = p_vrs_attachment;
	key.vrs_texel_size = data->vrs_texel_size;

	const RBMap<FramebufferFormatKey, FramebufferFormatID>::Element* E =
		data->framebuffer_format_cache.find(key);
	if (E) {
		// Exists, return.
		return E->get();
	}

	Vector<RDC::TextureSamples> samples;
	LocalVector<RDD::AttachmentLoadOp> load_ops;
	LocalVector<RDD::AttachmentStoreOp> store_ops;
	for (int64_t i = 0; i < p_attachments.size(); i++) {
		load_ops.push_back(RDD::ATTACHMENT_LOAD_OP_CLEAR);
		store_ops.push_back(RDD::ATTACHMENT_STORE_OP_STORE);
	}

	RDD::RenderPassID render_pass = _render_pass_create(data->driver, p_attachments, p_passes,
		load_ops, store_ops, p_view_count, data->vrs_method, p_vrs_attachment, data->vrs_texel_size,
		&samples);		// Actions don't matter for this use case.
	if (!render_pass) { // Was likely invalid.
		return RDC::INVALID_ID;
	}

	FramebufferFormatID id =
		FramebufferFormatID(data->framebuffer_format_cache.size()) |
		(FramebufferFormatID(ID_TYPE_FRAMEBUFFER_FORMAT) << FramebufferFormatID(ID_BASE_SHIFT));
	E = data->framebuffer_format_cache.insert(key, id);

	FramebufferFormat fb_format;
	fb_format.first.first = E;
	fb_format.first.second = render_pass;
	fb_format.second.first = samples;
	fb_format.second.second = p_view_count;
	data->framebuffer_formats[id] = fb_format;

#if PRINT_FRAMEBUFFER_FORMAT
	print_line("FRAMEBUFFER FORMAT:", id, "ATTACHMENTS:", p_attachments.size(),
		"PASSES:", p_passes.size());
	for (RD::AttachmentFormat attachment : p_attachments) {
		print_line("FORMAT:", attachment.format, "SAMPLES:", attachment.samples,
			"USAGE FLAGS:", attachment.usage_flags);
	}
#endif

	return id;
}

RenderingDevice::FramebufferFormatID RenderingDevice::framebuffer_format_create_empty(
	RDC::TextureSamples p_samples)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	FramebufferFormatKey key;
	key.passes.push_back(FramebufferPass());

	const RBMap<FramebufferFormatKey, FramebufferFormatID>::Element* E =
		data->framebuffer_format_cache.find(key);
	if (E) {
		// Exists, return.
		return E->get();
	}

	LocalVector<RDD::Subpass> subpass;
	subpass.resize(1);

	RDD::RenderPassID render_pass =
		data->driver->render_pass_create({}, subpass, {}, 1, RDD::AttachmentReference());
	ERR_FAIL_COND_V(!render_pass, FramebufferFormatID());

	FramebufferFormatID id =
		FramebufferFormatID(data->framebuffer_format_cache.size()) |
		(FramebufferFormatID(ID_TYPE_FRAMEBUFFER_FORMAT) << FramebufferFormatID(ID_BASE_SHIFT));

	E = data->framebuffer_format_cache.insert(key, id);

	FramebufferFormat fb_format;
	fb_format.first.first = E;
	fb_format.first.second = render_pass;
	fb_format.second.first.push_back(p_samples);
	fb_format.second.second = 1;
	data->framebuffer_formats[id] = fb_format;

#if PRINT_FRAMEBUFFER_FORMAT
	print_line("FRAMEBUFFER FORMAT:", id, "ATTACHMENTS: EMPTY");
#endif

	return id;
}

RDC::TextureSamples RenderingDevice::framebuffer_format_get_texture_samples(
	FramebufferFormatID p_format, uint32_t p_pass)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	HashMap<FramebufferFormatID, FramebufferFormat>::Iterator E =
		data->framebuffer_formats.find(p_format);
	ERR_FAIL_COND_V(!E, RDC::TEXTURE_SAMPLES_1);
	ERR_FAIL_COND_V(p_pass >= uint32_t(E->value.second.first.size()), RDC::TEXTURE_SAMPLES_1);

	return E->value.second.first[p_pass];
}

RID RenderingDevice::framebuffer_create_empty(
	const Size2i& p_size, RDC::TextureSamples p_samples, FramebufferFormatID p_format_check)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	Framebuffer framebuffer;
	tuple_get<0>(framebuffer) = framebuffer_format_create_empty(p_samples);
	ERR_FAIL_COND_V(
		p_format_check != INVALID_FORMAT_ID && tuple_get<0>(framebuffer) != p_format_check, RID());
	tuple_get<6>(framebuffer) = p_size;
	tuple_get<7>(framebuffer) = 1;

	RDG::FramebufferCache* framebuffer_cache = RDG::framebuffer_cache_create();
	tuple_get<0>(*framebuffer_cache) = p_size.width;
	tuple_get<1>(*framebuffer_cache) = p_size.height;
	tuple_get<5>(framebuffer) = framebuffer_cache;

	RID id = data->framebuffer_owner.make_rid(framebuffer);
#ifdef DEV_ENABLED
	set_resource_name(id, "RID:" + itos(id.get_id()));
#endif

	// This relies on the fact that HashMap will not change the address of an object after it's been
	// inserted into the container.
	tuple_get<5>(*framebuffer_cache) =
		(void*)(&data->framebuffer_formats[tuple_get<0>(framebuffer)].first.first->key());

	return id;
}

RID RenderingDevice::framebuffer_create(const Vector<RID>& p_texture_attachments,
	FramebufferFormatID p_format_check, uint32_t p_view_count)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	FramebufferPass pass;

	for (int i = 0; i < p_texture_attachments.size(); i++) {
		Texture* texture = data->texture_owner.get_or_null(p_texture_attachments[i]);

		ERR_FAIL_COND_V_MSG(texture && texture->layers != p_view_count, RID(),
			"Layers of our texture doesn't match view count for this framebuffer");

		if (texture != nullptr) {
			_check_transfer_worker_texture(texture);
		}

		if (texture && texture->usage_flags & RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) {
			pass.depth_attachment = i;
		}
		else if (texture &&
				   texture->usage_flags & RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT) {
			pass.depth_resolve_attachment = i;
		}
		else if (texture && texture->usage_flags & RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT) {
			// Prevent the VRS attachment from being added to the color_attachments.
		}
		else {
			if (texture && texture->is_resolve_buffer) {
				pass.resolve_attachments.push_back(i);
			}
			else {
				pass.color_attachments.push_back(texture ? i : RDC::ATTACHMENT_UNUSED);
			}
		}
	}

	Vector<FramebufferPass> passes;
	passes.push_back(pass);

	return framebuffer_create_multipass(
		p_texture_attachments, passes, p_format_check, p_view_count);
}

RID RenderingDevice::framebuffer_create_multipass(const Vector<RID>& p_texture_attachments,
	const Vector<FramebufferPass>& p_passes, FramebufferFormatID p_format_check,
	uint32_t p_view_count)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	Vector<AttachmentFormat> attachments;
	LocalVector<RDD::TextureID> textures;
	LocalVector<RDG::ResourceTracker*> trackers;
	int32_t vrs_attachment = -1;
	attachments.resize(p_texture_attachments.size());
	Size2i size;
	bool size_set = false;
	for (int i = 0; i < p_texture_attachments.size(); i++) {
		AttachmentFormat af;
		Texture* texture = data->texture_owner.get_or_null(p_texture_attachments[i]);
		if (!texture) {
			af.usage_flags = AttachmentFormat::UNUSED_ATTACHMENT;
			trackers.push_back(nullptr);
		}
		else {
			ERR_FAIL_COND_V_MSG(texture->layers != p_view_count, RID(),
				"Layers of our texture doesn't match view count for this framebuffer");

			_check_transfer_worker_texture(texture);

			if (i != 0 && texture->usage_flags & RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT) {
				// Detect if the texture is the fragment density map and it's not the first
				// attachment.
				vrs_attachment = i;
			}

			if (!size_set) {
				size.width = texture->width;
				size.height = texture->height;
				size_set = true;
			}
			else if (texture->usage_flags & RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT) {
				// If this is not the first attachment we assume this is used as the VRS attachment.
				// In this case this texture will be 1/16th the size of the color attachment.
				// So we skip the size check.
			}
			else {
				ERR_FAIL_COND_V_MSG((uint32_t)size.width != texture->width ||
										(uint32_t)size.height != texture->height,
					RID(), "All textures in a framebuffer should be the same size.");
			}

			af.format = texture->format;
			af.samples = texture->samples;
			af.usage_flags = texture->usage_flags;

			_texture_make_mutable(texture, p_texture_attachments[i]);

			textures.push_back(texture->driver_id);
			trackers.push_back(texture->draw_tracker);
		}
		attachments.write[i] = af;
	}

	ERR_FAIL_COND_V_MSG(!size_set, RID(), "All attachments unused.");

	FramebufferFormatID format_id =
		framebuffer_format_create_multipass(attachments, p_passes, p_view_count, vrs_attachment);
	if (format_id == RDC::INVALID_ID) {
		return RID();
	}

	ERR_FAIL_COND_V_MSG(p_format_check != RDC::INVALID_ID && format_id != p_format_check, RID(),
		"The format used to check this framebuffer differs from the intended framebuffer format.");

	Framebuffer framebuffer;
	tuple_get<0>(framebuffer) = format_id;
	tuple_get<2>(framebuffer) = p_texture_attachments;
	tuple_get<6>(framebuffer) = size;
	tuple_get<7>(framebuffer) = p_view_count;

	RDG::FramebufferCache* framebuffer_cache = RDG::framebuffer_cache_create();
	tuple_get<0>(*framebuffer_cache) = size.width;
	tuple_get<1>(*framebuffer_cache) = size.height;
	tuple_get<2>(*framebuffer_cache) = textures;
	tuple_get<3>(*framebuffer_cache) = trackers;
	tuple_get<5>(framebuffer) = framebuffer_cache;

	RID id = data->framebuffer_owner.make_rid(framebuffer);
#ifdef DEV_ENABLED
	set_resource_name(id, "RID:" + itos(id.get_id()));
#endif

	for (int i = 0; i < p_texture_attachments.size(); i++) {
		if (p_texture_attachments[i].is_valid()) {
			_add_dependency(id, p_texture_attachments[i]);
		}
	}

	// This relies on the fact that HashMap will not change the address of an object after it's been
	// inserted into the container.
	tuple_get<5>(*framebuffer_cache) =
		(void*)(&data->framebuffer_formats[tuple_get<0>(framebuffer)].first.first->key());

	return id;
}

RenderingDevice::FramebufferFormatID RenderingDevice::framebuffer_get_format(RID p_framebuffer)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	Framebuffer* framebuffer = data->framebuffer_owner.get_or_null(p_framebuffer);
	ERR_FAIL_NULL_V(framebuffer, RDC::INVALID_ID);

	return tuple_get<0>(*framebuffer);
}

Size2 RenderingDevice::framebuffer_get_size(RID p_framebuffer)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	Framebuffer* framebuffer = data->framebuffer_owner.get_or_null(p_framebuffer);
	ERR_FAIL_NULL_V(framebuffer, Size2(0, 0));

	return tuple_get<6>(*framebuffer);
}

bool RenderingDevice::framebuffer_is_valid(RID p_framebuffer)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	return data->framebuffer_owner.owns(p_framebuffer);
}

void RenderingDevice::framebuffer_set_invalidation_callback(
	RID p_framebuffer, InvalidationCallback p_callback, void* p_userdata)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	Framebuffer* framebuffer = data->framebuffer_owner.get_or_null(p_framebuffer);
	ERR_FAIL_NULL(framebuffer);

	tuple_get<3>(*framebuffer) = p_callback;
	tuple_get<4>(*framebuffer) = p_userdata;
}

RID RenderingDevice::sampler_create(const RDC::SamplerState& p_state)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	ERR_FAIL_INDEX_V(p_state.repeat_u, RDC::SAMPLER_REPEAT_MODE_MAX, RID());
	ERR_FAIL_INDEX_V(p_state.repeat_v, RDC::SAMPLER_REPEAT_MODE_MAX, RID());
	ERR_FAIL_INDEX_V(p_state.repeat_w, RDC::SAMPLER_REPEAT_MODE_MAX, RID());
	ERR_FAIL_INDEX_V(p_state.compare_op, RDC::COMPARE_OP_MAX, RID());
	ERR_FAIL_INDEX_V(p_state.border_color, RDC::SAMPLER_BORDER_COLOR_MAX, RID());

	RDD::SamplerID sampler = data->driver->sampler_create(p_state);
	ERR_FAIL_COND_V(!sampler, RID());

	RID id = data->sampler_owner.make_rid(sampler);
#ifdef DEV_ENABLED
	set_resource_name(id, "RID:" + itos(id.get_id()));
#endif
	return id;
}

bool RenderingDevice::sampler_is_format_supported_for_filter(
	RDC::DataFormat p_format, RDC::SamplerFilter p_sampler_filter)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	ERR_FAIL_INDEX_V(p_format, RDC::DATA_FORMAT_MAX, false);

	return data->driver->sampler_is_format_supported_for_filter(p_format, p_sampler_filter);
}

// Internally reference counted, this ID is warranted to be unique for the same description, but
// needs to be freed as many times as it was allocated.
RenderingDevice::VertexFormatID RenderingDevice::vertex_format_create(
	const Vector<RDC::VertexAttribute>& p_vertex_descriptions)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	VertexDescriptionKey key;
	key.vertex_formats = p_vertex_descriptions;

	VertexFormatID* idptr = data->vertex_format_cache.getptr(key);
	if (idptr) {
		return *idptr;
	}

	RDC::VertexAttributeBindingsMap bindings;
	bool has_implicit = false;
	bool has_explicit = false;
	Vector<RDC::VertexAttribute> vertex_descriptions = p_vertex_descriptions;
	HashSet<int> used_locations;
	for (int i = 0; i < vertex_descriptions.size(); i++) {
		RDC::VertexAttribute& attr = vertex_descriptions.write[i];
		ERR_CONTINUE(attr.format >= RDC::DATA_FORMAT_MAX);
		ERR_FAIL_COND_V(used_locations.has(attr.location), RDC::INVALID_ID);

		ERR_FAIL_COND_V_MSG(RDC::get_format_vertex_size(attr.format) == 0, RDC::INVALID_ID,
			vformat("Data format for attribute (%d), '%s', is not valid for a vertex array.",
				attr.location, String(RDC::FORMAT_NAMES[attr.format])));

		if (attr.binding == UINT32_MAX) {
			attr.binding = i; // Implicitly assigned binding
			has_implicit = true;
		}
		else {
			has_explicit = true;
		}
		ERR_FAIL_COND_V_MSG(!(has_implicit ^ has_explicit), RDC::INVALID_ID,
			"Vertex attributes must use either all explicit or all implicit bindings.");

		const RDC::VertexAttributeBinding* existing = bindings.getptr(attr.binding);
		if (!existing) {
			bindings.insert(attr.binding, RDC::VertexAttributeBinding(attr.stride, attr.frequency));
		}
		else {
			ERR_FAIL_COND_V_MSG(existing->first != attr.stride, RDC::INVALID_ID,
				vformat("Vertex attributes with binding (%d) have an inconsistent stride.",
					attr.binding));
			ERR_FAIL_COND_V_MSG(existing->second != attr.frequency, RDC::INVALID_ID,
				vformat("Vertex attributes with binding (%d) have an inconsistent frequency.",
					attr.binding));
		}

		used_locations.insert(attr.location);
	}

	RDD::VertexFormatID driver_id =
		data->driver->vertex_format_create(vertex_descriptions, bindings);
	ERR_FAIL_COND_V(!driver_id, RDC::INVALID_ID);

	VertexFormatID id =
		(data->vertex_format_cache.size() | ((int64_t)ID_TYPE_VERTEX_FORMAT << ID_BASE_SHIFT));
	data->vertex_format_cache[key] = id;
	VertexDescriptionCache& ce = data->vertex_formats.insert(id, VertexDescriptionCache())->value;
	ce.first.first = vertex_descriptions;
	ce.first.second = std::move(bindings);
	ce.second = driver_id;
	return id;
}

RID RenderingDevice::vertex_array_create(uint32_t p_vertex_count, VertexFormatID p_vertex_format,
	const Vector<RID>& p_src_buffers, const Vector<uint64_t>& p_offsets)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	ERR_FAIL_COND_V(!data->vertex_formats.has(p_vertex_format), RID());
	const VertexDescriptionCache& vd = data->vertex_formats[p_vertex_format];

	VertexArray vertex_array;

	if (p_offsets.is_empty()) {
		tuple_get<6>(vertex_array).resize_initialized(p_src_buffers.size());
	}
	else {
		ERR_FAIL_COND_V(p_offsets.size() != p_src_buffers.size(), RID());
		tuple_get<6>(vertex_array) = p_offsets;
	}

	tuple_get<2>(vertex_array) = p_vertex_count;
	tuple_get<1>(vertex_array) = p_vertex_format;
	tuple_get<3>(vertex_array) = 0xFFFFFFFF; // By default as many as you want.
	tuple_get<4>(vertex_array).resize(p_src_buffers.size());

	HashSet<RID> unique_buffers;
	unique_buffers.reserve(p_src_buffers.size());

	for (const RDC::VertexAttribute& atf : vd.first.first) {
		ERR_FAIL_COND_V_MSG(atf.binding >= p_src_buffers.size(), RID(),
			vformat("Vertex attribute location (%d) is missing a buffer for binding (%d).",
				atf.location, atf.binding));
		RID buf = p_src_buffers[atf.binding];
		ERR_FAIL_COND_V(!data->vertex_buffer_owner.owns(buf), RID());

		Buffer* buffer = data->vertex_buffer_owner.get_or_null(buf);

		// Validate with buffer.
		{
			uint32_t element_size = RDC::get_format_vertex_size(atf.format);
			ERR_FAIL_COND_V(
				element_size == 0, RID()); // Should never happen since this was prevalidated.

			if (atf.frequency == RDC::VERTEX_FREQUENCY_VERTEX) {
				// Validate size for regular drawing.
				uint64_t total_size =
					uint64_t(atf.stride) * (p_vertex_count - 1) + atf.offset + element_size;
				ERR_FAIL_COND_V_MSG(total_size > buffer->size, RID(),
					vformat("Vertex attribute (%d) will read past the end of the buffer.",
						atf.location));

			}
			else {
				// Validate size for instances drawing.
				uint64_t available = buffer->size - atf.offset;
				ERR_FAIL_COND_V_MSG(available < element_size, RID(),
					vformat("Vertex attribute (%d) uses instancing, but it's just too small.",
						atf.location));

				uint32_t instances_allowed = available / atf.stride;

				// The remaining space might be able to fit another instance.
				if ((available % atf.stride) >= element_size) {
					++instances_allowed;
				}

				tuple_get<3>(vertex_array) =
					MIN(instances_allowed, tuple_get<3>(vertex_array));
			}
		}

		tuple_get<4>(vertex_array).write[atf.binding] = buffer->driver_id;

		if (unique_buffers.has(buf)) {
			// No need to add dependencies multiple times.
			continue;
		}

		unique_buffers.insert(buf);

		if (buffer->draw_tracker != nullptr) {
			tuple_get<5>(vertex_array).push_back(buffer->draw_tracker);
		}
		else {
			tuple_get<9>(vertex_array).insert(buf);
		}

		if (buffer->transfer_worker_index >= 0) {
			tuple_get<7>(vertex_array).push_back(buffer->transfer_worker_index);
			tuple_get<8>(vertex_array).push_back(buffer->transfer_worker_operation);
		}
	}

	RID id = data->vertex_array_owner.make_rid(vertex_array);
	for (const RID& buf : unique_buffers) {
		_add_dependency(id, buf);
	}

	return id;
}

RID RenderingDevice::index_array_create(
	RID p_index_buffer, uint32_t p_index_offset, uint32_t p_index_count)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	ERR_FAIL_COND_V(!data->index_buffer_owner.owns(p_index_buffer), RID());

	IndexBuffer* index_buffer = data->index_buffer_owner.get_or_null(p_index_buffer);

	ERR_FAIL_COND_V(p_index_count == 0, RID());
	ERR_FAIL_COND_V(p_index_offset + p_index_count > index_buffer->index_count, RID());

	IndexArray index_array = make_index_array();
	tuple_get<0>(index_array) = index_buffer->max_index;
	tuple_get<1>(index_array) = index_buffer->driver_id;
	tuple_get<2>(index_array) = index_buffer->draw_tracker;
	tuple_get<3>(index_array) = p_index_offset;
	tuple_get<4>(index_array) = p_index_count;
	tuple_get<5>(index_array) = index_buffer->format;
	tuple_get<6>(index_array) = index_buffer->supports_restart_indices;
	tuple_get<7>(index_array) = index_buffer->transfer_worker_index;
	tuple_get<8>(index_array) = index_buffer->transfer_worker_operation;

	RID id = data->index_array_owner.make_rid(index_array);
	_add_dependency(id, p_index_buffer);
	return id;
}

// Keep the values in sync with the `RenderingDeviceCommons::UniformType` enum.
static const char* SHADER_UNIFORM_NAMES[RDC::UNIFORM_TYPE_MAX] = {
	"Sampler",
	"CombinedSampler", // UNIFORM_TYPE_SAMPLER_WITH_TEXTURE
	"Texture",
	"Image",
	"TextureBuffer",
	"SamplerTextureBuffer",
	"ImageBuffer",
	"UniformBuffer",
	"StorageBuffer",
	"InputAttachment",
	"UniformBufferDynamic",
	"StorageBufferDynamic",
	"AccelerationStructure",
};

String RenderingDevice::_shader_uniform_debug(RID p_shader, int p_set)
{
	String ret;
	const Shader* shader = data->shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, String());
	for (int i = 0; i < shader->uniform_sets.size(); i++) {
		if (p_set >= 0 && i != p_set) {
			continue;
		}
		for (int j = 0; j < shader->uniform_sets[i].size(); j++) {
			const RDC::ShaderUniform& ui = shader->uniform_sets[i][j];
			if (!ret.is_empty()) {
				ret += "\n";
			}
			ret += "Set: " + itos(i) + " Binding: " + itos(ui.binding) +
				   " Type: " + SHADER_UNIFORM_NAMES[ui.type] +
				   " Writable: " + (ui.writable ? "Y" : "N") + " Length: " + itos(ui.length);

			if (ui.texture_type != RDC::TEXTURE_TYPE_MAX) {
				ret += " Texture Type: ";
				ret += RDC::TEXTURE_TYPE_NAMES[ui.texture_type];
			}

			if (ui.texture_format != RDC::DATA_FORMAT_MAX) {
				ret += " Texture Format: ";
				ret += RDC::FORMAT_NAMES[ui.texture_format];
			}
		}
	}
	return ret;
}

Vector<uint8_t> RenderingDevice::shader_compile_binary_from_spirv(
	const Vector<RDC::ShaderStageSPIRVData>& p_spirv, const String& p_shader_name)
{
	const RenderingShaderContainerFormat& container_format =
		data->driver->get_shader_container_format();
	Ref<RenderingShaderContainer> shader_container = container_format.create_container();
	ERR_FAIL_COND_V(shader_container.is_null(), Vector<uint8_t>());

	// Compile shader binary from SPIR-V.
	bool code_compiled = shader_container->set_code_from_spirv(p_shader_name, p_spirv);
	ERR_FAIL_COND_V_MSG(
		!code_compiled, Vector<uint8_t>(), vformat("Failed to compile code to native for SPIR-V."));

	return shader_container->to_bytes();
}

void RenderingDevice::shader_destroy_modules(RID p_shader)
{
	Shader* shader = data->shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL(shader);
	data->driver->shader_destroy_modules(shader->driver_id);
}

RID RenderingDevice::shader_create_placeholder()
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	Shader shader;
	return data->shader_owner.make_rid(shader);
}

uint64_t RenderingDevice::shader_get_vertex_input_attribute_mask(RID p_shader)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	const Shader* shader = data->shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, 0);
	return shader->vertex_input_mask;
}

RID RenderingDevice::uniform_set_create(
	const VectorView<Uniform>& p_uniforms, RID p_shader, uint32_t p_shader_set, bool p_linear_pool)
{
	ERR_RENDER_THREAD_GUARD_V(RID());

	RDD::ShaderID shader_driver_id;
	uint32_t set_format = 0;
	{
		MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);
		const Shader* shader = data->shader_owner.get_or_null(p_shader);
		ERR_FAIL_NULL_V(shader, RID());
		ERR_FAIL_INDEX_V(p_shader_set, (uint32_t)shader->set_formats.size(), RID());
		shader_driver_id = shader->driver_id;
		set_format = shader->set_formats[p_shader_set];
	}

	UniformSet uniform_set;
	tuple_get<0>(uniform_set) = set_format;
	tuple_get<1>(uniform_set) = p_shader;
	tuple_get<2>(uniform_set) = p_shader_set;

	LocalVector<RDD::BoundUniform> bound_uniforms;
	bound_uniforms.resize(p_uniforms.size());

	Vector<RID> referenced_resources;

	for (uint32_t i = 0; i < p_uniforms.size(); i++) {
		const Uniform& u = p_uniforms[i];
		RDD::BoundUniform& bu = bound_uniforms[i];

		bu.binding = u.binding;
		bu.type = u.uniform_type;
		bu.immutable_sampler = u.immutable_sampler;

		switch (u.uniform_type) {
		case RDC::UNIFORM_TYPE_SAMPLER: {
			uint32_t id_count = u.get_id_count();
			for (uint32_t j = 0; j < id_count; j++) {
				RID s_rid = u.get_id(j);
				const RDD::SamplerID* sampler = data->sampler_owner.get_or_null(s_rid);
				ERR_FAIL_NULL_V(sampler, RID());
				bu.ids.push_back(*sampler);
				referenced_resources.push_back(s_rid);
			}
		} break;

		case RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE: {
			uint32_t id_count = u.get_id_count();
			ERR_FAIL_COND_V(id_count % 2 != 0, RID());
			for (uint32_t j = 0; j < id_count; j += 2) {
				RID sampler_rid = u.get_id(j + 0);
				const RDD::SamplerID* sampler = data->sampler_owner.get_or_null(sampler_rid);
				ERR_FAIL_NULL_V(sampler, RID());
				bu.ids.push_back(*sampler);
				referenced_resources.push_back(sampler_rid);

				RID texture_rid = u.get_id(j + 1);
				Texture* texture = data->texture_owner.get_or_null(texture_rid);
				ERR_FAIL_NULL_V(texture, RID());
				bu.ids.push_back(texture->driver_id);
				referenced_resources.push_back(texture_rid);

				_check_transfer_worker_texture(texture);
				_texture_make_mutable(texture, texture_rid);
				if (texture->draw_tracker != nullptr) {
					tuple_get<5>(uniform_set).push_back(texture->draw_tracker);
					tuple_get<6>(uniform_set).push_back(RDG::RESOURCE_USAGE_TEXTURE_SAMPLE);
				}

#ifdef DEBUG_ENABLED
				tuple_get<4>(uniform_set).push_back(AttachableTexture(u.binding, texture_rid));
#endif
			}
		} break;

		case RDC::UNIFORM_TYPE_TEXTURE: {
			uint32_t id_count = u.get_id_count();
			for (uint32_t j = 0; j < id_count; j++) {
				RID texture_rid = u.get_id(j);
				Texture* texture = data->texture_owner.get_or_null(texture_rid);
				ERR_FAIL_NULL_V(texture, RID());
				bu.ids.push_back(texture->driver_id);
				referenced_resources.push_back(texture_rid);

				_check_transfer_worker_texture(texture);
				_texture_make_mutable(texture, texture_rid);
				if (texture->draw_tracker != nullptr) {
					tuple_get<5>(uniform_set).push_back(texture->draw_tracker);
					tuple_get<6>(uniform_set).push_back(RDG::RESOURCE_USAGE_TEXTURE_SAMPLE);
				}

#ifdef DEBUG_ENABLED
				tuple_get<4>(uniform_set).push_back(AttachableTexture(u.binding, texture_rid));
#endif
			}
		} break;

		case RDC::UNIFORM_TYPE_IMAGE: {
			uint32_t id_count = u.get_id_count();
			for (uint32_t j = 0; j < id_count; j++) {
				RID texture_rid = u.get_id(j);
				Texture* texture = data->texture_owner.get_or_null(texture_rid);
				ERR_FAIL_NULL_V(texture, RID());
				bu.ids.push_back(texture->driver_id);
				referenced_resources.push_back(texture_rid);

				_check_transfer_worker_texture(texture);
				_texture_make_mutable(texture, texture_rid);
				if (texture->draw_tracker != nullptr) {
					tuple_get<5>(uniform_set).push_back(texture->draw_tracker);
					tuple_get<6>(uniform_set).push_back(
						RDG::RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE);
				}
			}
		} break;

		case RDC::UNIFORM_TYPE_TEXTURE_BUFFER: {
			uint32_t id_count = u.get_id_count();
			for (uint32_t j = 0; j < id_count; j++) {
				RID b_rid = u.get_id(j);
				Buffer* buffer = data->texture_buffer_owner.get_or_null(b_rid);
				ERR_FAIL_NULL_V(buffer, RID());
				_check_transfer_worker_buffer(buffer);
				bu.ids.push_back(buffer->driver_id);
				referenced_resources.push_back(b_rid);
			}
		} break;

		case RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE_BUFFER: {
			uint32_t id_count = u.get_id_count();
			ERR_FAIL_COND_V(id_count % 2 != 0, RID());
			for (uint32_t j = 0; j < id_count; j += 2) {
				RID sampler_rid = u.get_id(j + 0);
				const RDD::SamplerID* sampler = data->sampler_owner.get_or_null(sampler_rid);
				ERR_FAIL_NULL_V(sampler, RID());
				bu.ids.push_back(*sampler);
				referenced_resources.push_back(sampler_rid);

				RID buffer_rid = u.get_id(j + 1);
				Buffer* buffer = data->texture_buffer_owner.get_or_null(buffer_rid);
				ERR_FAIL_NULL_V(buffer, RID());
				_check_transfer_worker_buffer(buffer);
				bu.ids.push_back(buffer->driver_id);
				referenced_resources.push_back(buffer_rid);
			}
		} break;

		case RDC::UNIFORM_TYPE_UNIFORM_BUFFER:
		case RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC: {
			uint32_t id_count = u.get_id_count();
			for (uint32_t j = 0; j < id_count; j++) {
				RID buffer_rid = u.get_id(j);
				Buffer* buffer = data->uniform_buffer_owner.get_or_null(buffer_rid);
				ERR_FAIL_NULL_V(buffer, RID());
				bu.ids.push_back(buffer->driver_id);
				referenced_resources.push_back(buffer_rid);

				_check_transfer_worker_buffer(buffer);
				_buffer_make_mutable(buffer, buffer_rid);
				if (buffer->draw_tracker != nullptr) {
					tuple_get<5>(uniform_set).push_back(buffer->draw_tracker);
					tuple_get<6>(uniform_set).push_back(
						RDG::RESOURCE_USAGE_UNIFORM_BUFFER_READ);
				}
			}
		} break;

		case RDC::UNIFORM_TYPE_STORAGE_BUFFER:
		case RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC: {
			uint32_t id_count = u.get_id_count();
			for (uint32_t j = 0; j < id_count; j++) {
				RID buffer_rid = u.get_id(j);
				Buffer* buffer = data->storage_buffer_owner.get_or_null(buffer_rid);
				if (!buffer && data->vertex_buffer_owner.owns(buffer_rid)) {
					buffer = data->vertex_buffer_owner.get_or_null(buffer_rid);
				}
				if (!buffer && data->index_buffer_owner.owns(buffer_rid)) {
					buffer = data->index_buffer_owner.get_or_null(buffer_rid);
				}
				ERR_FAIL_NULL_V(buffer, RID());
				bu.ids.push_back(buffer->driver_id);
				referenced_resources.push_back(buffer_rid);

				_check_transfer_worker_buffer(buffer);
				_buffer_make_mutable(buffer, buffer_rid);
				if (buffer->draw_tracker != nullptr) {
					tuple_get<5>(uniform_set).push_back(buffer->draw_tracker);
					tuple_get<6>(uniform_set).push_back(
						RDG::RESOURCE_USAGE_STORAGE_BUFFER_READ_WRITE);
				}
			}
		} break;

		default: {
			ERR_FAIL_V_MSG(RID(), "Invalid uniform type: " + itos(u.uniform_type));
		} break;
		}
	}

	int linear_pool_index = p_linear_pool ? 0 : -1;
	tuple_get<3>(uniform_set) = data->driver->uniform_set_create(
		bound_uniforms, shader_driver_id, p_shader_set, linear_pool_index);
	ERR_FAIL_COND_V(tuple_get<3>(uniform_set) == RDD::UniformSetID(), RID());

	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);
	RID id = data->uniform_set_owner.make_rid(uniform_set);

	_add_dependency(id, p_shader);
	for (uint32_t i = 0; i < referenced_resources.size(); i++) {
		if (referenced_resources[i].is_valid()) {
			_add_dependency(id, referenced_resources[i]);
		}
	}

	return id;
}

void RenderingDevice::_uniform_set_update_shared(UniformSet* p_uniform_set)
{
	for (SharedTexture shared : tuple_get<8>(*p_uniform_set)) {
		Texture* texture = data->texture_owner.get_or_null(shared.second);
		ERR_CONTINUE(texture == nullptr);
		_texture_update_shared_fallback(shared.second, texture, shared.first);
	}
}

bool RenderingDevice::uniform_set_is_valid(RID p_uniform_set)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	return data->uniform_set_owner.owns(p_uniform_set);
}

void RenderingDevice::uniform_set_set_invalidation_callback(
	RID p_uniform_set, InvalidationCallback p_callback, void* p_userdata)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	UniformSet* us = data->uniform_set_owner.get_or_null(p_uniform_set);
	ERR_FAIL_NULL(us);
	tuple_get<10>(*us) = p_callback;
	tuple_get<11>(*us) = p_userdata;
}

bool RenderingDevice::uniform_sets_have_linear_pools()
{
	return data->driver->uniform_sets_have_linear_pools();
}

bool RenderingDevice::render_pipeline_is_valid(RID p_pipeline)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	return data->render_pipeline_owner.owns(p_pipeline);
}

bool RenderingDevice::compute_pipeline_is_valid(RID p_pipeline)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	return data->compute_pipeline_owner.owns(p_pipeline);
}

uint32_t RenderingDevice::_get_swap_chain_desired_count()
{
	return MAX(2U, uint32_t(GLOBAL_GET_CACHED(
					   uint32_t, "rendering/rendering_device/vsync/swapchain_image_count")));
}

Error RenderingDevice::screen_create(DisplayServerEnums::WindowID p_screen)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	RenderingContextDriver::SurfaceID surface = data->context->surface_get_from_window(p_screen);
	ERR_FAIL_COND_V_MSG(surface == 0, ERR_CANT_CREATE, "A surface was not created for the screen.");

	HashMap<DisplayServerEnums::WindowID, RDD::SwapChainID>::ConstIterator it =
		data->screen_swap_chains.find(p_screen);
	ERR_FAIL_COND_V_MSG(it != data->screen_swap_chains.end(), ERR_CANT_CREATE,
		"A swap chain was already created for the screen.");

	RDD::SwapChainID swap_chain = data->driver->swap_chain_create(surface);
	ERR_FAIL_COND_V_MSG(swap_chain.id == 0, ERR_CANT_CREATE, "Unable to create swap chain.");

	data->screen_swap_chains[p_screen] = swap_chain;

	return OK;
}

int RenderingDevice::screen_get_width(DisplayServerEnums::WindowID p_screen)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	RenderingContextDriver::SurfaceID surface = data->context->surface_get_from_window(p_screen);
	ERR_FAIL_COND_V_MSG(surface == 0, 0, "A surface was not created for the screen.");
	return data->context->surface_get_width(surface);
}

int RenderingDevice::screen_get_height(DisplayServerEnums::WindowID p_screen)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	RenderingContextDriver::SurfaceID surface = data->context->surface_get_from_window(p_screen);
	ERR_FAIL_COND_V_MSG(surface == 0, 0, "A surface was not created for the screen.");
	return data->context->surface_get_height(surface);
}

int RenderingDevice::screen_get_pre_rotation_degrees(DisplayServerEnums::WindowID p_screen)

{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	HashMap<DisplayServerEnums::WindowID, RDD::SwapChainID>::ConstIterator it =
		data->screen_swap_chains.find(p_screen);
	ERR_FAIL_COND_V_MSG(it == data->screen_swap_chains.end(), ERR_CANT_CREATE,
		"A swap chain was not created for the screen.");

	return data->driver->swap_chain_get_pre_rotation_degrees(it->value);
}

RenderingDevice::FramebufferFormatID RenderingDevice::screen_get_framebuffer_format(
	DisplayServerEnums::WindowID p_screen)
{
	RDC::DataFormat format;
	{
		MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);
		HashMap<DisplayServerEnums::WindowID, RDD::SwapChainID>::ConstIterator it =
			data->screen_swap_chains.find(p_screen);
		ERR_FAIL_COND_V_MSG(
			it == data->screen_swap_chains.end(), RDC::INVALID_ID, "Screen was never prepared.");
		format = data->driver->swap_chain_get_format(it->value);
		ERR_FAIL_COND_V(format == RDC::DATA_FORMAT_MAX, RDC::INVALID_ID);
	}
	AttachmentFormat attachment;
	attachment.format = format;
	attachment.samples = RDC::TEXTURE_SAMPLES_1;
	attachment.usage_flags = RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
	Vector<AttachmentFormat> screen_attachment;
	screen_attachment.push_back(attachment);
	return framebuffer_format_create(screen_attachment);
}

RDC::ColorSpace RenderingDevice::screen_get_color_space(DisplayServerEnums::WindowID p_screen)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	HashMap<DisplayServerEnums::WindowID, RDD::SwapChainID>::ConstIterator it =
		data->screen_swap_chains.find(p_screen);
	ERR_FAIL_COND_V_MSG(
		it == data->screen_swap_chains.end(), RDC::COLOR_SPACE_MAX, "Screen was never prepared.");

	RDC::ColorSpace color_space = data->driver->swap_chain_get_color_space(it->value);
	ERR_FAIL_COND_V_MSG(
		color_space == RDC::COLOR_SPACE_MAX, RDC::COLOR_SPACE_MAX, "Unknown color space.");
	return color_space;
}

bool RenderingDevice::screen_get_hdr_output_supported(DisplayServerEnums::WindowID p_screen)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	HashMap<DisplayServerEnums::WindowID, RDD::SwapChainID>::ConstIterator it =
		data->screen_swap_chains.find(p_screen);
	ERR_FAIL_COND_V_MSG(it == data->screen_swap_chains.end(), false, "Screen was never prepared.");

	return data->driver->swap_chain_get_hdr_output_supported(it->value);
}

RenderingDevice::DrawListID RenderingDevice::draw_list_begin_for_screen(
	DisplayServerEnums::WindowID p_screen, const Color& p_clear_color)
{
	ERR_RENDER_THREAD_GUARD_V(RDC::INVALID_ID);

	ERR_FAIL_COND_V_MSG(data->draw_list.active, RDC::INVALID_ID,
		"Only one draw list can be active at the same time.");
	ERR_FAIL_COND_V_MSG(data->compute_list.active, RDC::INVALID_ID,
		"Only one draw/compute list can be active at the same time.");

	RenderingContextDriver::SurfaceID surface = data->context->surface_get_from_window(p_screen);
	HashMap<DisplayServerEnums::WindowID, RDD::SwapChainID>::ConstIterator sc_it =
		data->screen_swap_chains.find(p_screen);
	HashMap<DisplayServerEnums::WindowID, RDD::FramebufferID>::ConstIterator fb_it =
		data->screen_framebuffers.find(p_screen);

	ERR_FAIL_COND_V_MSG(surface == 0, RDC::INVALID_ID, "A surface was not created for the screen.");
	ERR_FAIL_COND_V_MSG(
		sc_it == data->screen_swap_chains.end(), RDC::INVALID_ID, "Screen was never prepared.");
	ERR_FAIL_COND_V_MSG(fb_it == data->screen_framebuffers.end(), RDC::INVALID_ID,
		"Framebuffer was never prepared.");

	Rect2i viewport = Rect2i(0, 0, data->context->surface_get_width(surface),
		data->context->surface_get_height(surface));

	data->draw_list_bound_textures.clear();
	_draw_list_start(viewport);

#ifdef DEBUG_ENABLED
	data->draw_list_framebuffer_format = screen_get_framebuffer_format(p_screen);
#endif
	data->draw_list_subpass_count = 1;
	data->draw_list_current_subpass = 0;

	RDD::RenderPassClearValue clear_value;
	clear_value.color = p_clear_color;

	RDD::RenderPassID render_pass = data->driver->swap_chain_get_render_pass(sc_it->value);
	data->draw_graph.add_draw_list_begin(render_pass, fb_it->value, viewport,
		RDG::ATTACHMENT_OPERATION_CLEAR, clear_value,
		RDD::PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, RDC::BreadcrumbMarker::BLIT_PASS,
		data->split_swapchain_into_its_own_cmd_buffer);

	data->draw_graph.add_draw_list_set_viewport(viewport);
	data->draw_graph.add_draw_list_set_scissor(viewport);

	return int64_t(ID_TYPE_DRAW_LIST) << ID_BASE_SHIFT;
}

void RenderingDevice::draw_list_set_blend_constants(DrawListID p_list, const Color& p_color)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->draw_list.active);

	data->draw_graph.add_draw_list_set_blend_constants(p_color);
}

void RenderingDevice::draw_list_bind_render_pipeline(DrawListID p_list, RID p_render_pipeline)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->draw_list.active);

	const RenderPipeline* pipeline = data->render_pipeline_owner.get_or_null(p_render_pipeline);
	ERR_FAIL_NULL(pipeline);
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND(tuple_get<0>(*pipeline) != data->draw_list_framebuffer_format &&
				  tuple_get<1>(*pipeline) != data->draw_list_current_subpass);
#endif

	if (p_render_pipeline == data->draw_list.st_pipeline) {
		return; // Redundant state, return.
	}

	data->draw_list.st_pipeline = p_render_pipeline;

	data->draw_graph.add_draw_list_bind_pipeline(tuple_get<11>(*pipeline), tuple_get<12>(*pipeline));

	if (data->draw_list.st_pipeline_shader != tuple_get<7>(*pipeline)) {
		// Shader changed, so descriptor sets may become incompatible.

		uint32_t pcount = tuple_get<10>(*pipeline).size(); // Formats count in this pipeline.
		data->draw_list.st_set_count = MAX(data->draw_list.st_set_count, pcount);
		const uint32_t* pformats = tuple_get<10>(*pipeline).ptr(); // Pipeline set formats.

		uint32_t first_invalid_set = UINT32_MAX; // All valid by default.
		if (tuple_get<13>(*pipeline) != data->draw_list.st_pipeline_push_constant_size) {
			// All sets must be invalidated as the pipeline layout is not compatible if the push
			// constant range is different.
			data->draw_list.st_pipeline_push_constant_size = tuple_get<13>(*pipeline);
			first_invalid_set = 0;
		}
		else {
			switch (data->driver->api_trait_get(RDD::API_TRAIT_SHADER_CHANGE_INVALIDATION)) {
			case RDD::SHADER_CHANGE_INVALIDATION_ALL_BOUND_UNIFORM_SETS: {
				first_invalid_set = 0;
			} break;
			case RDD::SHADER_CHANGE_INVALIDATION_INCOMPATIBLE_SETS_PLUS_CASCADE: {
				for (uint32_t i = 0; i < pcount; i++) {
					if (data->draw_list.st_set_pipeline_expected_format[i] != pformats[i]) {
						first_invalid_set = i;
						break;
					}
				}
			} break;
			case RDD::SHADER_CHANGE_INVALIDATION_ALL_OR_NONE_ACCORDING_TO_LAYOUT_HASH: {
				if (data->draw_list.st_pipeline_shader_layout_hash !=
					tuple_get<9>(*pipeline)) {
					first_invalid_set = 0;
				}
			} break;
			}
		}

		if (tuple_get<13>(*pipeline)) {
#ifdef DEBUG_ENABLED
			data->draw_list.val_pipeline_push_constant_supplied = false;
#endif
		}

		for (uint32_t i = 0; i < pcount; i++) {
			data->draw_list.st_set_bound[i] =
				data->draw_list.st_set_bound[i] && i < first_invalid_set;
			data->draw_list.st_set_pipeline_expected_format[i] = pformats[i];
		}

		for (uint32_t i = pcount; i < data->draw_list.st_set_count; i++) {
			// Unbind the ones above (not used) if exist.
			data->draw_list.st_set_bound[i] = false;
		}

		data->draw_list.st_set_count = pcount; // Update set count.

		data->draw_list.st_pipeline_shader = tuple_get<7>(*pipeline);
		data->draw_list.st_pipeline_shader_driver_id = tuple_get<8>(*pipeline);
		data->draw_list.st_pipeline_shader_layout_hash = tuple_get<9>(*pipeline);
	}

#ifdef DEBUG_ENABLED
	// Update render pass pipeline info.
	data->draw_list.val_pipeline_active = true;
	data->draw_list.val_pipeline_dynamic_state = tuple_get<2>(*pipeline);
	data->draw_list.val_pipeline_vertex_format = tuple_get<3>(*pipeline);
	data->draw_list.val_pipeline_uses_restart_indices =
		tuple_get<4>(*pipeline);
	data->draw_list.val_pipeline_primitive_divisor = tuple_get<5>(*pipeline);
	data->draw_list.val_pipeline_primitive_minimum = tuple_get<6>(*pipeline);
	data->draw_list.val_pipeline_push_constant_size = tuple_get<13>(*pipeline);
#endif
}

void RenderingDevice::draw_list_bind_uniform_set(
	DrawListID p_list, RID p_uniform_set, uint32_t p_index)
{
	ERR_RENDER_THREAD_GUARD();

#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_MSG(p_index >= data->driver->limit_get(RDC::LIMIT_MAX_BOUND_UNIFORM_SETS) ||
						  p_index >= MAX_UNIFORM_SETS,
		"Attempting to bind a descriptor set (" + itos(p_index) +
			") greater than what the hardware supports (" +
			itos(data->driver->limit_get(RDC::LIMIT_MAX_BOUND_UNIFORM_SETS)) + ").");
#endif

	ERR_FAIL_COND(!data->draw_list.active);

	const UniformSet* uniform_set = data->uniform_set_owner.get_or_null(p_uniform_set);
	ERR_FAIL_NULL(uniform_set);

	data->draw_list.st_set_count = MAX(data->draw_list.st_set_count, p_index + 1);

	data->draw_list.st_set_uniform_set_driver_id[p_index] =
		tuple_get<3>(*uniform_set);						   // Update set pointer.
	data->draw_list.st_set_bound[p_index] = false; // Needs rebind.
	data->draw_list.st_set_uniform_set_format[p_index] = tuple_get<0>(*uniform_set);
	data->draw_list.st_set_uniform_set[p_index] = p_uniform_set;

#ifdef DEBUG_ENABLED
	{ // Validate that textures bound are not attached as framebuffer bindings.
		uint32_t attachable_count = tuple_get<4>(*uniform_set).size();
		const AttachableTexture* attachable_ptr =
			tuple_get<4>(*uniform_set).ptr();
		uint32_t bound_count = data->draw_list_bound_textures.size();
		const RID* bound_ptr = data->draw_list_bound_textures.ptr();
		for (uint32_t i = 0; i < attachable_count; i++) {
			for (uint32_t j = 0; j < bound_count; j++) {
				ERR_FAIL_COND_MSG(attachable_ptr[i].second == bound_ptr[j],
					"Attempted to use the same texture in framebuffer attachment and a uniform "
					"(set: " +
						itos(p_index) + ", binding: " + itos(attachable_ptr[i].first) +
						"), this is not allowed.");
			}
		}
	}
#endif
}

void RenderingDevice::draw_list_set_line_width(DrawListID p_list, float p_width)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->draw_list.active);

	data->draw_graph.add_draw_list_set_line_width(p_width);
}

void RenderingDevice::draw_list_set_push_constant(
	DrawListID p_list, const void* p_data, uint32_t p_data_size)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->draw_list.active);

#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_MSG(p_data_size != data->draw_list.val_pipeline_push_constant_size,
		"This render pipeline requires (" +
			itos(data->draw_list.val_pipeline_push_constant_size) +
			") bytes of push constant data, supplied: (" + itos(p_data_size) + ")");
#endif

	data->draw_graph.add_draw_list_set_push_constant(
		data->draw_list.st_pipeline_shader_driver_id, p_data, p_data_size);

#ifdef DEBUG_ENABLED
	data->draw_list.val_pipeline_push_constant_supplied = true;
#endif
}

void RenderingDevice::draw_list_draw(
	DrawListID p_list, bool p_use_indices, uint32_t p_instances, uint32_t p_procedural_vertices)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->draw_list.active);

#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_MSG(!data->draw_list.val_pipeline_active,
		"No render pipeline was set before attempting to draw.");
	if (data->draw_list.val_pipeline_vertex_format != RDC::INVALID_ID) {
		// Pipeline uses vertices, validate format.
		ERR_FAIL_COND_MSG(data->draw_list.val_vertex_format == RDC::INVALID_ID,
			"No vertex array was bound, and render pipeline expects vertices.");
		// Make sure format is right.
		ERR_FAIL_COND_MSG(data->draw_list.val_pipeline_vertex_format !=
							  data->draw_list.val_vertex_format,
			"The vertex format used to create the pipeline does not match the vertex format "
			"bound.");
		// Make sure number of instances is valid.
		ERR_FAIL_COND_MSG(p_instances > data->draw_list.val_vertex_max_instances_allowed,
			"Number of instances requested (" + itos(p_instances) +
				") is larger than the maximum number supported by the bound vertex array (" +
				itos(data->draw_list.val_vertex_max_instances_allowed) + ").");
	}

	if (data->draw_list.val_pipeline_push_constant_size > 0) {
		// Using push constants, check that they were supplied.
		ERR_FAIL_COND_MSG(!data->draw_list.val_pipeline_push_constant_supplied,
			"The shader in this pipeline requires a push constant to be set before drawing, but "
			"it's not present.");
	}

	for (uint32_t i = 0; i < data->draw_list.st_set_count; i++) {
		if (data->draw_list.st_set_pipeline_expected_format[i] == 0) {
			// Nothing expected by this pipeline.
			continue;
		}

		if (data->draw_list.st_set_pipeline_expected_format[i] !=
			data->draw_list.st_set_uniform_set_format[i]) {
			if (data->draw_list.st_set_uniform_set_format[i] == 0) {
				ERR_FAIL_MSG(vformat("Uniforms were never supplied for set (%d) at the time of "
									 "drawing, which are required by the pipeline.",
					i));
			}
			else if (data->uniform_set_owner.owns(data->draw_list.st_set_uniform_set[i])) {
				UniformSet* us =
					data->uniform_set_owner.get_or_null(data->draw_list.st_set_uniform_set[i]);
				const String us_info =
					us ? vformat(
							 "(%d):\n%s\n", i, _shader_uniform_debug(tuple_get<1>(*us), tuple_get<2>(*us)))
					   : vformat("(%d, which was just freed) ", i);
				ERR_FAIL_MSG(vformat(
					"Uniforms supplied for set %sare not the same format as required by the "
					"pipeline shader. Pipeline shader requires the following bindings:\n%s",
					us_info, _shader_uniform_debug(data->draw_list.st_pipeline_shader)));
			}
			else {
				ERR_FAIL_MSG(vformat("Uniforms supplied for set (%d, which was just freed) are not "
									 "the same format as required by the pipeline shader. Pipeline "
									 "shader requires the following bindings:\n%s",
					i, _shader_uniform_debug(data->draw_list.st_pipeline_shader)));
			}
		}
	}
#endif
	thread_local LocalVector<RDD::UniformSetID> valid_descriptor_ids;
	valid_descriptor_ids.clear();
	valid_descriptor_ids.resize(data->draw_list.st_set_count);
	uint32_t valid_set_count = 0;
	uint32_t first_set_index = 0;
	uint32_t last_set_index = 0;
	bool found_first_set = false;

	for (uint32_t i = 0; i < data->draw_list.st_set_count; i++) {
		if (data->draw_list.st_set_pipeline_expected_format[i] == 0) {
			continue; // Nothing expected by this pipeline.
		}

		if (!data->draw_list.st_set_bound[i] && !found_first_set) {
			first_set_index = i;
			found_first_set = true;
		}
		// Prepare descriptor sets if the API doesn't use pipeline barriers.
		if (!data->driver->api_trait_get(RDD::API_TRAIT_HONORS_PIPELINE_BARRIERS)) {
			data->draw_graph.add_draw_list_uniform_set_prepare_for_use(
				data->draw_list.st_pipeline_shader_driver_id,
				data->draw_list.st_set_uniform_set_driver_id[i], i);
		}
	}

	// Bind descriptor sets.
	for (uint32_t i = first_set_index; i < data->draw_list.st_set_count; i++) {
		if (data->draw_list.st_set_pipeline_expected_format[i] == 0) {
			continue; // Nothing expected by this pipeline.
		}

		if (!data->draw_list.st_set_bound[i]) {
			UniformSet* uniform_set =
				data->uniform_set_owner.get_or_null(data->draw_list.st_set_uniform_set[i]);
			ERR_FAIL_NULL(uniform_set);
			_uniform_set_update_shared(uniform_set);

			data->draw_graph.add_draw_list_usages(
				tuple_get<5>(*uniform_set), tuple_get<6>(*uniform_set));
			data->draw_list.st_set_bound[i] = true;

			// Batch contiguous descriptor sets in a single call.
			if (data->descriptor_set_batching) {
				// All good, see if this requires re-binding.
				if (i - last_set_index > 1) {
					data->draw_graph.add_draw_list_bind_uniform_sets(
						data->draw_list.st_pipeline_shader_driver_id, valid_descriptor_ids,
						first_set_index, valid_set_count);

					first_set_index = i;
					valid_set_count = 1;
					valid_descriptor_ids[0] = data->draw_list.st_set_uniform_set_driver_id[i];
				}
				else {
					valid_descriptor_ids[valid_set_count] =
						data->draw_list.st_set_uniform_set_driver_id[i];
					valid_set_count++;
				}

				last_set_index = i;
			}
			else {
				data->draw_graph.add_draw_list_bind_uniform_set(
					data->draw_list.st_pipeline_shader_driver_id,
					data->draw_list.st_set_uniform_set_driver_id[i], i);
			}
		}
	}

	// Bind the remaining batch.
	if (data->descriptor_set_batching && valid_set_count > 0) {
		data->draw_graph.add_draw_list_bind_uniform_sets(
			data->draw_list.st_pipeline_shader_driver_id, valid_descriptor_ids, first_set_index,
			valid_set_count);
	}

	if (p_use_indices) {
#ifdef DEBUG_ENABLED
		ERR_FAIL_COND_MSG(
			p_procedural_vertices > 0, "Procedural vertices can't be used together with indices.");

		ERR_FAIL_COND_MSG(!data->draw_list.val_index_array_count,
			"Draw command requested indices, but no index buffer was set.");

		ERR_FAIL_COND_MSG(data->draw_list.val_pipeline_uses_restart_indices !=
							  data->draw_list.val_index_buffer_uses_restart_indices,
			"The usage of restart indices in index buffer does not match the render primitive in "
			"the pipeline.");
#endif
		uint32_t to_draw = data->draw_list.val_index_array_count;

#ifdef DEBUG_ENABLED
		ERR_FAIL_COND_MSG(to_draw < data->draw_list.val_pipeline_primitive_minimum,
			"Too few indices (" + itos(to_draw) +
				") for the render primitive set in the render pipeline (" +
				itos(data->draw_list.val_pipeline_primitive_minimum) + ").");

		ERR_FAIL_COND_MSG((to_draw % data->draw_list.val_pipeline_primitive_divisor) != 0,
			"Index amount (" + itos(to_draw) +
				") must be a multiple of the amount of indices required by the render primitive (" +
				itos(data->draw_list.val_pipeline_primitive_divisor) + ").");
#endif

		data->draw_graph.add_draw_list_draw_indexed(to_draw, p_instances, 0);
	}
	else {
		uint32_t to_draw;

		if (p_procedural_vertices > 0) {
			to_draw = p_procedural_vertices;
		}
		else {
#ifdef DEBUG_ENABLED
			ERR_FAIL_COND_MSG(data->draw_list.val_pipeline_vertex_format == RDC::INVALID_ID,
				"Draw command lacks indices, but pipeline format does not use vertices.");
#endif
			to_draw = data->draw_list.val_vertex_array_size;
		}

#ifdef DEBUG_ENABLED
		ERR_FAIL_COND_MSG(to_draw < data->draw_list.val_pipeline_primitive_minimum,
			"Too few vertices (" + itos(to_draw) +
				") for the render primitive set in the render pipeline (" +
				itos(data->draw_list.val_pipeline_primitive_minimum) + ").");

		ERR_FAIL_COND_MSG((to_draw % data->draw_list.val_pipeline_primitive_divisor) != 0,
			"Vertex amount (" + itos(to_draw) +
				") must be a multiple of the amount of vertices required by the render primitive "
				"(" +
				itos(data->draw_list.val_pipeline_primitive_divisor) + ").");
#endif

		data->draw_graph.add_draw_list_draw(to_draw, p_instances);
	}

	data->draw_list.st_draw_count++;
}

void RenderingDevice::draw_list_draw_indirect(DrawListID p_list, bool p_use_indices, RID p_buffer,
	uint32_t p_offset, uint32_t p_draw_count, uint32_t p_stride)
{
	(void)p_list;
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->draw_list.active);

	Buffer* buffer = data->storage_buffer_owner.get_or_null(p_buffer);
	ERR_FAIL_NULL(buffer);

	ERR_FAIL_COND_MSG(!(buffer->usage & RDD::BUFFER_USAGE_INDIRECT_BIT),
		"Buffer provided was not created to do indirect dispatch.");

#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_MSG(!data->draw_list.val_pipeline_active,
		"No render pipeline was set before attempting to draw.");
	if (data->draw_list.val_pipeline_vertex_format != RDC::INVALID_ID) {
		ERR_FAIL_COND_MSG(data->draw_list.val_vertex_format == RDC::INVALID_ID,
			"No vertex array was bound, and render pipeline expects vertices.");
		ERR_FAIL_COND_MSG(data->draw_list.val_pipeline_vertex_format !=
							  data->draw_list.val_vertex_format,
			"The vertex format used to create the pipeline does not match the vertex format "
			"bound.");
	}

	if (data->draw_list.val_pipeline_push_constant_size > 0) {
		ERR_FAIL_COND_MSG(!data->draw_list.val_pipeline_push_constant_supplied,
			"The shader in this pipeline requires a push constant to be set before drawing, but "
			"it's not present.");
	}
#endif

	thread_local LocalVector<RDD::UniformSetID> valid_descriptor_ids;
	valid_descriptor_ids.clear();
	valid_descriptor_ids.resize(data->draw_list.st_set_count);
	uint32_t valid_set_count = 0;
	uint32_t first_set_index = 0;
	uint32_t last_set_index = 0;
	bool found_first_set = false;

	for (uint32_t i = 0; i < data->draw_list.st_set_count; i++) {
		if (data->draw_list.st_set_pipeline_expected_format[i] == 0) {
			continue;
		}
		if (!data->draw_list.st_set_bound[i] && !found_first_set) {
			first_set_index = i;
			found_first_set = true;
		}
		if (!data->driver->api_trait_get(RDD::API_TRAIT_HONORS_PIPELINE_BARRIERS)) {
			data->draw_graph.add_draw_list_uniform_set_prepare_for_use(
				data->draw_list.st_pipeline_shader_driver_id,
				data->draw_list.st_set_uniform_set_driver_id[i], i);
		}
	}

	for (uint32_t i = first_set_index; i < data->draw_list.st_set_count; i++) {
		if (data->draw_list.st_set_pipeline_expected_format[i] == 0) {
			continue;
		}
		if (!data->draw_list.st_set_bound[i]) {
			UniformSet* uniform_set =
				data->uniform_set_owner.get_or_null(data->draw_list.st_set_uniform_set[i]);
			ERR_FAIL_NULL(uniform_set);
			_uniform_set_update_shared(uniform_set);

			data->draw_graph.add_draw_list_usages(
				tuple_get<5>(*uniform_set), tuple_get<6>(*uniform_set));
			data->draw_list.st_set_bound[i] = true;

			if (data->descriptor_set_batching) {
				if (i - last_set_index > 1) {
					data->draw_graph.add_draw_list_bind_uniform_sets(
						data->draw_list.st_pipeline_shader_driver_id, valid_descriptor_ids,
						first_set_index, valid_set_count);
					first_set_index = i;
					valid_set_count = 1;
					valid_descriptor_ids[0] = data->draw_list.st_set_uniform_set_driver_id[i];
				}
				else {
					valid_descriptor_ids[valid_set_count] =
						data->draw_list.st_set_uniform_set_driver_id[i];
					valid_set_count++;
				}
				last_set_index = i;
			}
			else {
				data->draw_graph.add_draw_list_bind_uniform_set(
					data->draw_list.st_pipeline_shader_driver_id,
					data->draw_list.st_set_uniform_set_driver_id[i], i);
			}
		}
	}

	if (data->descriptor_set_batching && valid_set_count > 0) {
		data->draw_graph.add_draw_list_bind_uniform_sets(
			data->draw_list.st_pipeline_shader_driver_id, valid_descriptor_ids, first_set_index,
			valid_set_count);
	}

	if (p_use_indices) {
#ifdef DEBUG_ENABLED
		ERR_FAIL_COND_MSG(!data->draw_list.val_index_array_count,
			"Draw command requested indices, but no index buffer was set.");
		ERR_FAIL_COND_MSG(data->draw_list.val_pipeline_uses_restart_indices !=
							  data->draw_list.val_index_buffer_uses_restart_indices,
			"The usage of restart indices in index buffer does not match the render primitive in "
			"the pipeline.");
#endif
		ERR_FAIL_COND_MSG(p_offset + 20 > buffer->size,
			"Offset provided (+20) is past the end of buffer.");
		data->draw_graph.add_draw_list_draw_indexed_indirect(
			buffer->driver_id, p_offset, p_draw_count, p_stride);
	}
	else {
		ERR_FAIL_COND_MSG(p_offset + 16 > buffer->size,
			"Offset provided (+16) is past the end of buffer.");
		data->draw_graph.add_draw_list_draw_indirect(
			buffer->driver_id, p_offset, p_draw_count, p_stride);
	}

	data->draw_list.st_draw_count++;

	if (buffer->draw_tracker != nullptr) {
		data->draw_graph.add_draw_list_usage(
			buffer->draw_tracker, RDG::RESOURCE_USAGE_INDIRECT_BUFFER_READ);
	}

	_check_transfer_worker_buffer(buffer);
}

void RenderingDevice::draw_list_set_viewport(DrawListID p_list, const Rect2& p_rect)
{
	ERR_FAIL_COND(!data->draw_list.active);

	if (p_rect.get_area() == 0) {
		return;
	}

	data->draw_list.viewport = p_rect;
	data->draw_graph.add_draw_list_set_viewport(p_rect);
}

void RenderingDevice::draw_list_enable_scissor(DrawListID p_list, const Rect2& p_rect)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->draw_list.active);

	Rect2i rect = p_rect;
	rect.position += data->draw_list.viewport.position;

	rect = data->draw_list.viewport.intersection(rect);

	if (rect.get_area() == 0) {
		return;
	}

	data->draw_graph.add_draw_list_set_scissor(rect);
}

void RenderingDevice::draw_list_disable_scissor(DrawListID p_list)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->draw_list.active);

	data->draw_graph.add_draw_list_set_scissor(data->draw_list.viewport);
}

uint32_t RenderingDevice::draw_list_get_current_pass()
{
	ERR_RENDER_THREAD_GUARD_V(0);

	return data->draw_list_current_subpass;
}

RenderingDevice::ComputeListID RenderingDevice::compute_list_begin()
{
	ERR_RENDER_THREAD_GUARD_V(RDC::INVALID_ID);

	ERR_FAIL_COND_V_MSG(data->compute_list.active, RDC::INVALID_ID,
		"Only one compute list can be active at the same time.");

	data->compute_list.active = true;

	data->draw_graph.add_compute_list_begin();

	return ID_TYPE_COMPUTE_LIST;
}

void RenderingDevice::compute_list_bind_compute_pipeline(
	ComputeListID p_list, RID p_compute_pipeline)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(p_list != ID_TYPE_COMPUTE_LIST);
	ERR_FAIL_COND(!data->compute_list.active);

	const ComputePipeline* pipeline = data->compute_pipeline_owner.get_or_null(p_compute_pipeline);
	ERR_FAIL_NULL(pipeline);

	if (p_compute_pipeline == data->compute_list.st_pipeline) {
		return; // Redundant state, return.
	}

	data->compute_list.st_pipeline = p_compute_pipeline;

	data->draw_graph.add_compute_list_bind_pipeline(tuple_get<4>(*pipeline));

	if (data->compute_list.st_pipeline_shader != tuple_get<0>(*pipeline)) {
		uint32_t pcount = tuple_get<3>(*pipeline).size();
		data->compute_list.st_set_count = MAX(data->compute_list.st_set_count, pcount);
		const uint32_t* pformats = tuple_get<3>(*pipeline).ptr();

		uint32_t first_invalid_set = UINT32_MAX;
		switch (data->driver->api_trait_get(RDD::API_TRAIT_SHADER_CHANGE_INVALIDATION)) {
		case RDD::SHADER_CHANGE_INVALIDATION_ALL_BOUND_UNIFORM_SETS: {
			first_invalid_set = 0;
		} break;
		case RDD::SHADER_CHANGE_INVALIDATION_INCOMPATIBLE_SETS_PLUS_CASCADE: {
			for (uint32_t i = 0; i < pcount; i++) {
				if (data->compute_list.st_set_pipeline_expected_format[i] != pformats[i]) {
					first_invalid_set = i;
					break;
				}
			}
		} break;
		case RDD::SHADER_CHANGE_INVALIDATION_ALL_OR_NONE_ACCORDING_TO_LAYOUT_HASH: {
			if (data->compute_list.st_pipeline_shader_layout_hash !=
				tuple_get<2>(*pipeline)) {
				first_invalid_set = 0;
			}
		} break;
		}

		for (uint32_t i = 0; i < pcount; i++) {
			data->compute_list.st_set_bound[i] =
				data->compute_list.st_set_bound[i] && i < first_invalid_set;
			data->compute_list.st_set_pipeline_expected_format[i] = pformats[i];
		}

		for (uint32_t i = pcount; i < data->compute_list.st_set_count; i++) {
			data->compute_list.st_set_bound[i] = false;
		}

		data->compute_list.st_set_count = pcount;

		if (tuple_get<5>(*pipeline)) {
#ifdef DEBUG_ENABLED
			data->compute_list.val_pipeline_push_constant_supplied = false;
#endif
		}

		data->compute_list.st_pipeline_shader = tuple_get<0>(*pipeline);
		data->compute_list.st_pipeline_shader_driver_id = tuple_get<1>(*pipeline);
		data->compute_list.st_pipeline_shader_layout_hash = tuple_get<2>(*pipeline);
		data->compute_list.st_local_group_size[0] = tuple_get<6>(*pipeline)[0];
		data->compute_list.st_local_group_size[1] = tuple_get<6>(*pipeline)[1];
		data->compute_list.st_local_group_size[2] = tuple_get<6>(*pipeline)[2];
	}

#ifdef DEBUG_ENABLED
	data->compute_list.val_pipeline_active = true;
	data->compute_list.val_pipeline_push_constant_size = tuple_get<5>(*pipeline);
#endif
}

void RenderingDevice::compute_list_bind_uniform_set(
	ComputeListID p_list, RID p_uniform_set, uint32_t p_index)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(p_list != ID_TYPE_COMPUTE_LIST);
	ERR_FAIL_COND(!data->compute_list.active);

#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_MSG(p_index >= data->driver->limit_get(RDC::LIMIT_MAX_BOUND_UNIFORM_SETS) ||
						  p_index >= MAX_UNIFORM_SETS,
		"Attempting to bind a descriptor set (" + itos(p_index) +
			") greater than what the hardware supports (" +
			itos(data->driver->limit_get(RDC::LIMIT_MAX_BOUND_UNIFORM_SETS)) + ").");
#endif

	UniformSet* uniform_set = data->uniform_set_owner.get_or_null(p_uniform_set);
	ERR_FAIL_NULL(uniform_set);

	if (p_index > data->compute_list.st_set_count) {
		data->compute_list.st_set_count = p_index;
	}

	data->compute_list.st_set_uniform_set_driver_id[p_index] =
		tuple_get<3>(*uniform_set);							  // Update set pointer.
	data->compute_list.st_set_bound[p_index] = false; // Needs rebind.
	data->compute_list.st_set_uniform_set_format[p_index] = tuple_get<0>(*uniform_set);
	data->compute_list.st_set_uniform_set[p_index] = p_uniform_set;
}

void RenderingDevice::compute_list_set_push_constant(
	ComputeListID p_list, const void* p_data, uint32_t p_data_size)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(p_list != ID_TYPE_COMPUTE_LIST);
	ERR_FAIL_COND(!data->compute_list.active);
	ERR_FAIL_COND_MSG(p_data_size > MAX_PUSH_CONSTANT_SIZE,
		"Push constants can't be bigger than 128 bytes to maintain compatibility.");

#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_MSG(p_data_size != data->compute_list.val_pipeline_push_constant_size,
		"This compute pipeline requires (" +
			itos(data->compute_list.val_pipeline_push_constant_size) +
			") bytes of push constant data, supplied: (" + itos(p_data_size) + ")");
#endif

	data->draw_graph.add_compute_list_set_push_constant(
		data->compute_list.st_pipeline_shader_driver_id, p_data, p_data_size);

	// Store it in the state in case we need to restart the compute list.
	memcpy(data->compute_list.st_push_constant_data, p_data, p_data_size);
	data->compute_list.st_push_constant_size = p_data_size;

#ifdef DEBUG_ENABLED
	data->compute_list.val_pipeline_push_constant_supplied = true;
#endif
}

void RenderingDevice::compute_list_dispatch(
	ComputeListID p_list, uint32_t p_x_groups, uint32_t p_y_groups, uint32_t p_z_groups)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(p_list != ID_TYPE_COMPUTE_LIST);
	ERR_FAIL_COND(!data->compute_list.active);

#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_MSG(
		p_x_groups == 0, "Dispatch amount of X compute groups (" + itos(p_x_groups) + ") is zero.");
	ERR_FAIL_COND_MSG(
		p_z_groups == 0, "Dispatch amount of Z compute groups (" + itos(p_z_groups) + ") is zero.");
	ERR_FAIL_COND_MSG(
		p_y_groups == 0, "Dispatch amount of Y compute groups (" + itos(p_y_groups) + ") is zero.");
	ERR_FAIL_COND_MSG(
		p_x_groups > data->driver->limit_get(RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_X),
		"Dispatch amount of X compute groups (" + itos(p_x_groups) +
			") is larger than device limit (" +
			itos(data->driver->limit_get(RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_X)) + ")");
	ERR_FAIL_COND_MSG(
		p_y_groups > data->driver->limit_get(RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Y),
		"Dispatch amount of Y compute groups (" + itos(p_y_groups) +
			") is larger than device limit (" +
			itos(data->driver->limit_get(RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Y)) + ")");
	ERR_FAIL_COND_MSG(
		p_z_groups > data->driver->limit_get(RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Z),
		"Dispatch amount of Z compute groups (" + itos(p_z_groups) +
			") is larger than device limit (" +
			itos(data->driver->limit_get(RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Z)) + ")");
#endif

#ifdef DEBUG_ENABLED

	ERR_FAIL_COND_MSG(!data->compute_list.val_pipeline_active,
		"No compute pipeline was set before attempting to draw.");

	if (data->compute_list.val_pipeline_push_constant_size > 0) {
		// Using push constants, check that they were supplied.
		ERR_FAIL_COND_MSG(!data->compute_list.val_pipeline_push_constant_supplied,
			"The shader in this pipeline requires a push constant to be set before drawing, but "
			"it's not present.");
	}

#endif

#ifdef DEBUG_ENABLED
	for (uint32_t i = 0; i < data->compute_list.st_set_count; i++) {
		if (data->compute_list.st_set_pipeline_expected_format[i] == 0) {
			// Nothing expected by this pipeline.
			continue;
		}

		if (data->compute_list.st_set_pipeline_expected_format[i] !=
			data->compute_list.st_set_uniform_set_format[i]) {
			if (data->compute_list.st_set_uniform_set_format[i] == 0) {
				ERR_FAIL_MSG("Uniforms were never supplied for set (" + itos(i) +
							 ") at the time of drawing, which are required by the pipeline.");
			}
			else if (data->uniform_set_owner.owns(data->compute_list.st_set_uniform_set[i])) {
				UniformSet* us = data->uniform_set_owner.get_or_null(
					data->compute_list.st_set_uniform_set[i]);
				ERR_FAIL_MSG("Uniforms supplied for set (" + itos(i) + "):\n" +
							 _shader_uniform_debug(tuple_get<1>(*us), tuple_get<2>(*us)) +
							 "\nare not the same format as required by the pipeline shader. "
							 "Pipeline shader requires the following bindings:\n" +
							 _shader_uniform_debug(data->compute_list.st_pipeline_shader));
			}
			else {
				ERR_FAIL_MSG("Uniforms supplied for set (" + itos(i) +
							 ", which was just freed) are not the same format as required by the "
							 "pipeline shader. Pipeline shader requires the following bindings:\n" +
							 _shader_uniform_debug(data->compute_list.st_pipeline_shader));
			}
		}
	}
#endif
	thread_local LocalVector<RDD::UniformSetID> valid_descriptor_ids;
	valid_descriptor_ids.clear();
	valid_descriptor_ids.resize(data->compute_list.st_set_count);

	uint32_t valid_set_count = 0;
	uint32_t first_set_index = 0;
	uint32_t last_set_index = 0;
	bool found_first_set = false;

	for (uint32_t i = 0; i < data->compute_list.st_set_count; i++) {
		if (data->compute_list.st_set_pipeline_expected_format[i] == 0) {
			// Nothing expected by this pipeline.
			continue;
		}

		if (!data->compute_list.st_set_bound[i] && !found_first_set) {
			first_set_index = i;
			found_first_set = true;
		}
		// Prepare descriptor sets if the API doesn't use pipeline barriers.
		if (!data->driver->api_trait_get(RDD::API_TRAIT_HONORS_PIPELINE_BARRIERS)) {
			data->draw_graph.add_compute_list_uniform_set_prepare_for_use(
				data->compute_list.st_pipeline_shader_driver_id,
				data->compute_list.st_set_uniform_set_driver_id[i], i);
		}
	}

	// Bind descriptor sets.
	for (uint32_t i = first_set_index; i < data->compute_list.st_set_count; i++) {
		if (data->compute_list.st_set_pipeline_expected_format[i] == 0) {
			continue; // Nothing expected by this pipeline.
		}

		if (!data->compute_list.st_set_bound[i]) {
			// Descriptor set batching
			if (data->descriptor_set_batching) {
				// All good, see if this requires re-binding.
				if (i - last_set_index > 1) {
					// If the descriptor sets are not contiguous, bind the previous ones and start a
					// new batch.
					data->draw_graph.add_compute_list_bind_uniform_sets(
						data->compute_list.st_pipeline_shader_driver_id, valid_descriptor_ids,
						first_set_index, valid_set_count);

					first_set_index = i;
					valid_set_count = 1;
					valid_descriptor_ids[0] =
						data->compute_list.st_set_uniform_set_driver_id[i];
				}
				else {
					// Otherwise, keep storing in the current batch.
					valid_descriptor_ids[valid_set_count] =
						data->compute_list.st_set_uniform_set_driver_id[i];
					valid_set_count++;
				}

				last_set_index = i;
			}
			else {
				data->draw_graph.add_compute_list_bind_uniform_set(
					data->compute_list.st_pipeline_shader_driver_id,
					data->compute_list.st_set_uniform_set_driver_id[i], i);
			}
			UniformSet* uniform_set =
				data->uniform_set_owner.get_or_null(data->compute_list.st_set_uniform_set[i]);
			_uniform_set_update_shared(uniform_set);

			data->draw_graph.add_compute_list_usages(
				tuple_get<5>(*uniform_set), tuple_get<6>(*uniform_set));
			data->compute_list.st_set_bound[i] = true;
		}
	}

	// Bind the remaining batch.
	if (valid_set_count > 0) {
		data->draw_graph.add_compute_list_bind_uniform_sets(
			data->compute_list.st_pipeline_shader_driver_id, valid_descriptor_ids,
			first_set_index, valid_set_count);
	}
	data->draw_graph.add_compute_list_dispatch(p_x_groups, p_y_groups, p_z_groups);
	data->compute_list.st_dispatch_count++;
}

void RenderingDevice::compute_list_dispatch_threads(
	ComputeListID p_list, uint32_t p_x_threads, uint32_t p_y_threads, uint32_t p_z_threads)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(p_list != ID_TYPE_COMPUTE_LIST);
	ERR_FAIL_COND(!data->compute_list.active);

#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_MSG(p_x_threads == 0,
		"Dispatch amount of X compute threads (" + itos(p_x_threads) + ") is zero.");
	ERR_FAIL_COND_MSG(p_y_threads == 0,
		"Dispatch amount of Y compute threads (" + itos(p_y_threads) + ") is zero.");
	ERR_FAIL_COND_MSG(p_z_threads == 0,
		"Dispatch amount of Z compute threads (" + itos(p_z_threads) + ") is zero.");
#endif

#ifdef DEBUG_ENABLED

	ERR_FAIL_COND_MSG(!data->compute_list.val_pipeline_active,
		"No compute pipeline was set before attempting to draw.");

	if (data->compute_list.val_pipeline_push_constant_size > 0) {
		// Using push constants, check that they were supplied.
		ERR_FAIL_COND_MSG(!data->compute_list.val_pipeline_push_constant_supplied,
			"The shader in this pipeline requires a push constant to be set before drawing, but "
			"it's not present.");
	}

#endif

	compute_list_dispatch(p_list,
		Math::division_round_up(p_x_threads, data->compute_list.st_local_group_size[0]),
		Math::division_round_up(p_y_threads, data->compute_list.st_local_group_size[1]),
		Math::division_round_up(p_z_threads, data->compute_list.st_local_group_size[2]));
}

void RenderingDevice::compute_list_end()
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->compute_list.active);

	data->draw_graph.add_compute_list_end();

	data->compute_list = CommandListState();
}

static uint32_t _get_alignment_offset(uint32_t p_offset, uint32_t p_required_align)
{
	uint32_t alignment_offset = (p_required_align > 0) ? (p_offset % p_required_align) : 0;
	if (alignment_offset != 0) {
		// If a particular alignment is required, add the offset as part of the required size.
		alignment_offset = p_required_align - alignment_offset;
	}

	return alignment_offset;
}

RenderingDevice::TransferWorker* RenderingDevice::_acquire_transfer_worker(
	uint32_t p_transfer_size, uint32_t p_required_align, uint32_t& r_staging_offset)
{
	// Find the first worker that is not currently executing anything and has enough size for the
	// transfer. If no workers are available, we make a new one. If we're not allowed to make new
	// ones, we wait until one of them is available.
	TransferWorker* transfer_worker = nullptr;
	uint32_t available_list_index = 0;
	bool transfer_worker_busy = true;
	bool transfer_worker_full = true;
	{
		MutexLock pool_lock(data->transfer_worker_pool_mutex);

		// If no workers are available and we've reached the max pool capacity, wait until one of
		// them becomes available.
		bool transfer_worker_pool_full =
			data->transfer_worker_pool_size >= data->transfer_worker_pool_max_size;
		while (data->transfer_worker_pool_available_list.is_empty() && transfer_worker_pool_full) {
			data->transfer_worker_pool_condition.wait(pool_lock);
		}

		// Look at all available workers first.
		for (uint32_t i = 0; i < data->transfer_worker_pool_available_list.size(); i++) {
			uint32_t worker_index = data->transfer_worker_pool_available_list[i];
			TransferWorker* candidate_worker = data->transfer_worker_pool[worker_index];
			candidate_worker->thread_mutex.lock();

			// Figure out if the worker can fit the transfer.
			uint32_t alignment_offset = _get_alignment_offset(
				candidate_worker->staging_buffer_size_in_use, p_required_align);
			uint32_t required_size =
				candidate_worker->staging_buffer_size_in_use + p_transfer_size + alignment_offset;
			bool candidate_worker_busy = candidate_worker->submitted;
			bool candidate_worker_full =
				required_size > candidate_worker->staging_buffer_size_allocated;
			bool pick_candidate = false;
			if (!candidate_worker_busy && !candidate_worker_full) {
				// A worker that can fit the transfer and is not waiting for a previous execution is
				// the best possible candidate.
				pick_candidate = true;
			}
			else if (!candidate_worker_busy) {
				// The worker can't fit the transfer but it's not currently doing anything.
				// We pick it as a possible candidate if the current one is busy.
				pick_candidate = transfer_worker_busy;
			}
			else if (!candidate_worker_full) {
				// The worker can fit the transfer but it's currently executing previous work.
				// We pick it as a possible candidate if the current one is both busy and full.
				pick_candidate = transfer_worker_busy && transfer_worker_full;
			}
			else if (transfer_worker == nullptr) {
				// The worker can't fit the transfer and it's currently executing work, so it's the
				// worst candidate. We only pick if no candidate has been picked yet.
				pick_candidate = true;
			}

			if (pick_candidate) {
				if (transfer_worker != nullptr) {
					// Release the lock for the worker that was picked previously.
					transfer_worker->thread_mutex.unlock();
				}

				// Keep the lock active for this worker.
				transfer_worker = candidate_worker;
				transfer_worker_busy = candidate_worker_busy;
				transfer_worker_full = candidate_worker_full;
				available_list_index = i;

				if (!transfer_worker_busy && !transfer_worker_full) {
					// Best possible candidate, stop searching early.
					break;
				}
			}
			else {
				// Release the lock for the candidate.
				candidate_worker->thread_mutex.unlock();
			}
		}

		if (transfer_worker != nullptr) {
			// A worker was picked, remove it from the available list.
			data->transfer_worker_pool_available_list.remove_at(available_list_index);
		}
		else {
			DEV_ASSERT(!transfer_worker_pool_full &&
					   "A transfer worker should never be created when the pool is full.");
			// No existing worker was picked, we create a new one.
			uint32_t transfer_worker_index = data->transfer_worker_pool_size;
			++data->transfer_worker_pool_size;

			transfer_worker = memnew(TransferWorker);
			transfer_worker->command_fence = data->driver->fence_create();
			transfer_worker->command_pool = data->driver->command_pool_create(
				data->transfer_queue_family, RDD::COMMAND_BUFFER_TYPE_PRIMARY);
			transfer_worker->command_buffer =
				data->driver->command_buffer_create(transfer_worker->command_pool);
			transfer_worker->index = transfer_worker_index;
			if (data->transfer_worker_pool.size() <= transfer_worker_index) {
				data->transfer_worker_pool.resize(transfer_worker_index + 1);
			}
			if (data->transfer_worker_operation_used_by_draw.size() <= transfer_worker_index) {
				data->transfer_worker_operation_used_by_draw.resize(transfer_worker_index + 1);
			}
			data->transfer_worker_pool[transfer_worker_index] = transfer_worker;
			data->transfer_worker_operation_used_by_draw[transfer_worker_index] = 0;
			transfer_worker->thread_mutex.lock();
		}
	}

	if (transfer_worker->submitted) {
		// Wait for the worker if the command buffer was submitted but it hasn't finished processing
		// yet.
		_wait_for_transfer_worker(transfer_worker);
	}

	uint32_t alignment_offset =
		_get_alignment_offset(transfer_worker->staging_buffer_size_in_use, p_required_align);
	transfer_worker->max_transfer_size = MAX(transfer_worker->max_transfer_size, p_transfer_size);

	uint32_t required_size =
		transfer_worker->staging_buffer_size_in_use + p_transfer_size + alignment_offset;
	if (required_size > transfer_worker->staging_buffer_size_allocated) {
		// If there's not enough bytes to use on the staging buffer, we submit everything pending
		// from the worker and wait for the work to be finished.
		if (transfer_worker->recording) {
			_end_transfer_worker(transfer_worker);
			_submit_transfer_worker(transfer_worker);
		}

		if (transfer_worker->submitted) {
			_wait_for_transfer_worker(transfer_worker);
		}

		alignment_offset = 0;

		// If the staging buffer can't fit the transfer, we recreate the buffer.
		const uint32_t expected_buffer_size_minimum = 16 * 1024;
		uint32_t expected_buffer_size =
			MAX(transfer_worker->max_transfer_size, expected_buffer_size_minimum);
		if (expected_buffer_size > transfer_worker->staging_buffer_size_allocated) {
			if (transfer_worker->staging_buffer.id != 0) {
				data->driver->buffer_free(transfer_worker->staging_buffer);
			}

			uint32_t new_staging_buffer_size = Math::next_power_of_2(expected_buffer_size);
			transfer_worker->staging_buffer_size_allocated = new_staging_buffer_size;
			transfer_worker->staging_buffer = data->driver->buffer_create(new_staging_buffer_size,
				RDD::BUFFER_USAGE_TRANSFER_FROM_BIT, RDD::MEMORY_ALLOCATION_TYPE_CPU,
				data->frames_drawn);
		}
	}

	// Add the alignment before storing the offset that will be returned.
	transfer_worker->staging_buffer_size_in_use += alignment_offset;

	// Store the offset to return and increment the current size.
	r_staging_offset = transfer_worker->staging_buffer_size_in_use;
	transfer_worker->staging_buffer_size_in_use += p_transfer_size;

	if (!transfer_worker->recording) {
		// Begin the command buffer if the worker wasn't recording yet.
		data->driver->command_buffer_begin(transfer_worker->command_buffer);
		transfer_worker->recording = true;
	}

	return transfer_worker;
}

void RenderingDevice::_release_transfer_worker(TransferWorker* p_transfer_worker)
{
	p_transfer_worker->thread_mutex.unlock();

	data->transfer_worker_pool_mutex.lock();
	data->transfer_worker_pool_available_list.push_back(p_transfer_worker->index);
	data->transfer_worker_pool_mutex.unlock();
	data->transfer_worker_pool_condition.notify_one();
}

void RenderingDevice::_end_transfer_worker(TransferWorker* p_transfer_worker)
{
	data->driver->command_buffer_end(p_transfer_worker->command_buffer);
	p_transfer_worker->recording = false;
}

void RenderingDevice::_submit_transfer_worker(
	TransferWorker* p_transfer_worker, VectorView<RDD::SemaphoreID> p_signal_semaphores)
{
	data->driver->command_queue_execute_and_present(data->transfer_queue, {},
		p_transfer_worker->command_buffer, p_signal_semaphores, p_transfer_worker->command_fence,
		{});

	for (uint32_t i = 0; i < p_signal_semaphores.size(); i++) {
		// Indicate the frame should wait on these semaphores before executing the main command
		// buffer.
		tuple_get<18>(data->frames[data->frame]).push_back(p_signal_semaphores[i]);
	}

	p_transfer_worker->submitted = true;

	{
		MutexLock lock(p_transfer_worker->operations_mutex);
		p_transfer_worker->operations_submitted = p_transfer_worker->operations_counter;
	}
}

void RenderingDevice::_wait_for_transfer_worker(TransferWorker* p_transfer_worker)
{
	data->driver->fence_wait(p_transfer_worker->command_fence);
	data->driver->command_pool_reset(p_transfer_worker->command_pool);
	p_transfer_worker->staging_buffer_size_in_use = 0;
	p_transfer_worker->submitted = false;

	{
		MutexLock lock(p_transfer_worker->operations_mutex);
		p_transfer_worker->operations_processed = p_transfer_worker->operations_submitted;
	}

	_flush_barriers_for_transfer_worker(p_transfer_worker);
}

void RenderingDevice::_flush_barriers_for_transfer_worker(TransferWorker* p_transfer_worker)
{
	// Caller must have already acquired the mutex for the worker.
	if (!p_transfer_worker->texture_barriers.is_empty()) {
		MutexLock transfer_worker_lock(data->transfer_worker_pool_texture_barriers_mutex);
		for (uint32_t i = 0; i < p_transfer_worker->texture_barriers.size(); i++) {
			data->transfer_worker_pool_texture_barriers.push_back(
				p_transfer_worker->texture_barriers[i]);
		}

		p_transfer_worker->texture_barriers.clear();
	}
}

void RenderingDevice::_check_transfer_worker_operation(
	uint32_t p_transfer_worker_index, uint64_t p_transfer_worker_operation)
{
	TransferWorker* transfer_worker = data->transfer_worker_pool[p_transfer_worker_index];
	MutexLock lock(transfer_worker->operations_mutex);
	uint64_t& dst_operation = data->transfer_worker_operation_used_by_draw[transfer_worker->index];
	dst_operation = MAX(dst_operation, p_transfer_worker_operation);
}

void RenderingDevice::_check_transfer_worker_buffer(Buffer* p_buffer)
{
	if (p_buffer->transfer_worker_index >= 0) {
		_check_transfer_worker_operation(
			p_buffer->transfer_worker_index, p_buffer->transfer_worker_operation);
		p_buffer->transfer_worker_index = -1;
	}
}

void RenderingDevice::_check_transfer_worker_texture(Texture* p_texture)
{
	if (p_texture->transfer_worker_index >= 0) {
		_check_transfer_worker_operation(
			p_texture->transfer_worker_index, p_texture->transfer_worker_operation);
		p_texture->transfer_worker_index = -1;
	}
	if (p_texture->owner.is_valid()) {
		Texture* owner_tex = data->texture_owner.get_or_null(p_texture->owner);
		if (owner_tex != nullptr && owner_tex->transfer_worker_index >= 0) {
			_check_transfer_worker_operation(
				owner_tex->transfer_worker_index, owner_tex->transfer_worker_operation);
			owner_tex->transfer_worker_index = -1;
		}
	}
}

void RenderingDevice::_check_transfer_worker_vertex_array(VertexArray* p_vertex_array)
{
	if (!tuple_get<7>(*p_vertex_array).is_empty()) {
		for (int i = 0; i < tuple_get<7>(*p_vertex_array).size(); i++) {
			_check_transfer_worker_operation(tuple_get<7>(*p_vertex_array)[i],
				tuple_get<8>(*p_vertex_array)[i]);
		}

		tuple_get<7>(*p_vertex_array).clear();
		tuple_get<8>(*p_vertex_array).clear();
	}
}

void RenderingDevice::_check_transfer_worker_index_array(IndexArray* p_index_array)
{
	if (tuple_get<7>(*p_index_array) >= 0) {
		_check_transfer_worker_operation(
			tuple_get<7>(*p_index_array), tuple_get<8>(*p_index_array));
		tuple_get<7>(*p_index_array) = -1;
	}
}

void RenderingDevice::_submit_transfer_workers(RDD::CommandBufferID p_draw_command_buffer)
{
	MutexLock transfer_worker_lock(data->transfer_worker_pool_mutex);
	for (uint32_t i = 0; i < data->transfer_worker_pool_size; i++) {
		TransferWorker* worker = data->transfer_worker_pool[i];
		if (p_draw_command_buffer) {
			MutexLock lock(worker->operations_mutex);
			if (worker->operations_processed >=
				data->transfer_worker_operation_used_by_draw[worker->index]) {
				// The operation used by the draw has already been processed, we don't need to wait
				// on the worker.
				continue;
			}
		}

		{
			MutexLock lock(worker->thread_mutex);
			if (worker->recording) {
				VectorView<RDD::SemaphoreID> semaphores =
					p_draw_command_buffer ? tuple_get<20>(data->frames[data->frame])[i]
										  : VectorView<RDD::SemaphoreID>();
				_end_transfer_worker(worker);
				_submit_transfer_worker(worker, semaphores);
			}

			if (p_draw_command_buffer) {
				_flush_barriers_for_transfer_worker(worker);
			}
		}
	}
}

void RenderingDevice::_submit_transfer_barriers(RDD::CommandBufferID p_draw_command_buffer)
{
	MutexLock transfer_worker_lock(data->transfer_worker_pool_texture_barriers_mutex);
	if (!data->transfer_worker_pool_texture_barriers.is_empty()) {
		data->driver->command_pipeline_barrier(p_draw_command_buffer, RDD::PIPELINE_STAGE_COPY_BIT,
			RDD::PIPELINE_STAGE_ALL_COMMANDS_BIT, {}, {},
			data->transfer_worker_pool_texture_barriers);
		data->transfer_worker_pool_texture_barriers.clear();
	}
}

void RenderingDevice::_wait_for_transfer_workers()
{
	MutexLock transfer_worker_lock(data->transfer_worker_pool_mutex);
	for (uint32_t i = 0; i < data->transfer_worker_pool_size; i++) {
		TransferWorker* worker = data->transfer_worker_pool[i];
		MutexLock lock(worker->thread_mutex);
		if (worker->submitted) {
			_wait_for_transfer_worker(worker);
		}
	}
}

void RenderingDevice::_free_transfer_workers()
{
	MutexLock transfer_worker_lock(data->transfer_worker_pool_mutex);
	for (uint32_t i = 0; i < data->transfer_worker_pool_size; i++) {
		TransferWorker* worker = data->transfer_worker_pool[i];
		data->driver->fence_free(worker->command_fence);
		data->driver->buffer_free(worker->staging_buffer);
		data->driver->command_pool_free(worker->command_pool);
		memdelete(worker);
	}

	data->transfer_worker_pool_size = 0;
}

bool RenderingDevice::_texture_make_mutable(Texture* p_texture, RID p_texture_id)
{
	if (p_texture->draw_tracker != nullptr) {
		// Texture already has a tracker.
		return false;
	}
	else {
		if (p_texture->owner.is_valid()) {
			// Texture has an owner.
			Texture* owner_texture = data->texture_owner.get_or_null(p_texture->owner);
			ERR_FAIL_NULL_V(owner_texture, false);

			if (owner_texture->draw_tracker != nullptr) {
				// Create a tracker for this dependency in particular.
				if (p_texture->slice_type == RDC::TEXTURE_SLICE_MAX) {
					// Shared texture.
					p_texture->draw_tracker = owner_texture->draw_tracker;
					p_texture->draw_tracker->reference_count++;
				}
				else {
					// Slice texture.
					if (owner_texture->slice_trackers == nullptr) {
						owner_texture->slice_trackers =
							memnew((HashMap<Rect2i, RDG::ResourceTracker*>));
					}
					HashMap<Rect2i, RDG::ResourceTracker*>::ConstIterator draw_tracker_iterator =
						owner_texture->slice_trackers->find(p_texture->slice_rect);
					RDG::ResourceTracker* draw_tracker = nullptr;
					if (draw_tracker_iterator != owner_texture->slice_trackers->end()) {
						// Reuse the tracker at the matching rectangle.
						draw_tracker = draw_tracker_iterator->value;
					}
					else {
						// Create a new tracker and store it on the map.
						draw_tracker = RDG::resource_tracker_create();
						draw_tracker->parent = owner_texture->draw_tracker;
						draw_tracker->texture_driver_id = p_texture->driver_id;
						draw_tracker->texture_size = Size2i(p_texture->width, p_texture->height);
						draw_tracker->texture_subresources = p_texture->barrier_range();
						draw_tracker->texture_usage = p_texture->usage_flags;
						draw_tracker->texture_slice_or_dirty_rect = p_texture->slice_rect;
						(*owner_texture->slice_trackers)[p_texture->slice_rect] = draw_tracker;
					}

					p_texture->draw_tracker = draw_tracker;
					p_texture->draw_tracker->reference_count++;
				}

				if (p_texture_id.is_valid()) {
					_dependencies_make_mutable(p_texture_id, p_texture->draw_tracker);
				}
			}
			else {
				// Delegate this to the owner instead, as it'll make all its dependencies mutable.
				_texture_make_mutable(owner_texture, p_texture->owner);
			}
		}
		else {
			// Regular texture.
			p_texture->draw_tracker = RDG::resource_tracker_create();
			p_texture->draw_tracker->texture_driver_id = p_texture->driver_id;
			p_texture->draw_tracker->texture_size = Size2i(p_texture->width, p_texture->height);
			p_texture->draw_tracker->texture_subresources = p_texture->barrier_range();
			p_texture->draw_tracker->texture_usage = p_texture->usage_flags;
			p_texture->draw_tracker->is_discardable = p_texture->is_discardable;
			p_texture->draw_tracker->reference_count = 1;

			if (p_texture_id.is_valid()) {
				if (p_texture->has_initial_data) {
					// If the texture was initialized with initial data but wasn't made mutable from
					// the start, assume the texture sampling usage.
					p_texture->draw_tracker->usage = RDG::RESOURCE_USAGE_TEXTURE_SAMPLE;
				}

				_dependencies_make_mutable(p_texture_id, p_texture->draw_tracker);
			}
		}

		return true;
	}
}

bool RenderingDevice::_buffer_make_mutable(Buffer* p_buffer, RID p_buffer_id)
{
	if (p_buffer->draw_tracker != nullptr) {
		// Buffer already has a tracker.
		return false;
	}
	else {
		// Create a tracker for the buffer and make all its dependencies mutable.
		p_buffer->draw_tracker = RDG::resource_tracker_create();
		p_buffer->draw_tracker->buffer_driver_id = p_buffer->driver_id;
		if (p_buffer_id.is_valid()) {
			_dependencies_make_mutable(p_buffer_id, p_buffer->draw_tracker);
		}

		return true;
	}
}

bool RenderingDevice::_vertex_array_make_mutable(
	VertexArray* p_vertex_array, RID p_resource_id, RDG::ResourceTracker* p_resource_tracker)
{
	if (!tuple_get<9>(*p_vertex_array).has(p_resource_id)) {
		// Vertex array thinks the buffer is already tracked or does not use it.
		return false;
	}
	else {
		// Vertex array is aware of the buffer but it isn't being tracked.
		tuple_get<5>(*p_vertex_array).push_back(p_resource_tracker);
		tuple_get<9>(*p_vertex_array).erase(p_resource_id);
		return true;
	}
}

bool RenderingDevice::_index_array_make_mutable(
	IndexArray* p_index_array, RDG::ResourceTracker* p_resource_tracker)
{
	if (tuple_get<2>(*p_index_array) != nullptr) {
		// Index array already has a tracker.
		return false;
	}
	else {
		// Index array should assign the tracker from the buffer.
		tuple_get<2>(*p_index_array) = p_resource_tracker;
		return true;
	}
}

bool RenderingDevice::_uniform_set_make_mutable(
	UniformSet* p_uniform_set, RID p_resource_id, RDG::ResourceTracker* p_resource_tracker)
{
	HashMap<RID, RDG::ResourceUsage>::Iterator E =
		tuple_get<7>(*p_uniform_set).find(p_resource_id);
	if (!E) {
		// Uniform set thinks the resource is already tracked or does not use it.
		return false;
	}
	else {
		// Uniform set has seen the resource but hasn't added its tracker yet.
		tuple_get<5>(*p_uniform_set).push_back(p_resource_tracker);
		tuple_get<6>(*p_uniform_set).push_back(E->value);
		tuple_get<7>(*p_uniform_set).remove(E);
		return true;
	}
}

bool RenderingDevice::_dependency_make_mutable(
	RID p_id, RID p_resource_id, RDG::ResourceTracker* p_resource_tracker)
{
	if (data->texture_owner.owns(p_id)) {
		Texture* texture = data->texture_owner.get_or_null(p_id);
		return _texture_make_mutable(texture, p_id);
	}
	else if (data->vertex_array_owner.owns(p_id)) {
		VertexArray* vertex_array = data->vertex_array_owner.get_or_null(p_id);
		return _vertex_array_make_mutable(vertex_array, p_resource_id, p_resource_tracker);
	}
	else if (data->index_array_owner.owns(p_id)) {
		IndexArray* index_array = data->index_array_owner.get_or_null(p_id);
		return _index_array_make_mutable(index_array, p_resource_tracker);
	}
	else if (data->uniform_set_owner.owns(p_id)) {
		UniformSet* uniform_set = data->uniform_set_owner.get_or_null(p_id);
		return _uniform_set_make_mutable(uniform_set, p_resource_id, p_resource_tracker);
	}
	else {
		DEV_ASSERT(false && "Unknown resource type to make mutable.");
		return false;
	}
}

bool RenderingDevice::_dependencies_make_mutable_recursive(
	RID p_id, RDG::ResourceTracker* p_resource_tracker)
{
	bool made_mutable = false;
	HashMap<RID, HashSet<RID>>::Iterator E = data->dependency_map.find(p_id);
	if (E) {
		for (RID rid : E->value) {
			made_mutable = _dependency_make_mutable(rid, p_id, p_resource_tracker) || made_mutable;
		}
	}

	return made_mutable;
}

bool RenderingDevice::_dependencies_make_mutable(RID p_id, RDG::ResourceTracker* p_resource_tracker)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);
	return _dependencies_make_mutable_recursive(p_id, p_resource_tracker);
}

void RenderingDevice::free_rid(RID p_rid)
{
	ERR_RENDER_THREAD_GUARD();
	if (p_rid.is_null()) {
		return;
	}
	_free_dependencies(p_rid);
	_free_internal(p_rid);
}

void RenderingDevice::_free_internal(RID p_id)
{
#ifdef DEV_ENABLED
	String resource_name;
	if (resource_names.has(p_id)) {
		resource_name = resource_names[p_id];
		resource_names.erase(p_id);
	}
#endif

	// Push everything so it's disposed of next time this frame index is processed (means, it's safe
	// to do it).
	if (data->texture_owner.owns(p_id)) {
		Texture* texture = data->texture_owner.get_or_null(p_id);
		_check_transfer_worker_texture(texture);

		RDG::ResourceTracker* draw_tracker = texture->draw_tracker;
		if (draw_tracker != nullptr) {
			DEV_ASSERT(draw_tracker->reference_count > 0);
			draw_tracker->reference_count--;
			if (draw_tracker->reference_count == 0) {
				RDG::resource_tracker_free(draw_tracker);
				if (texture->owner.is_valid() && (texture->slice_type != RDC::TEXTURE_SLICE_MAX)) {
					// If this was a texture slice, erase the tracker from the map.
					Texture* owner_texture = data->texture_owner.get_or_null(texture->owner);
					if (owner_texture != nullptr && owner_texture->slice_trackers != nullptr) {
						owner_texture->slice_trackers->erase(texture->slice_rect);

						if (owner_texture->slice_trackers->is_empty()) {
							memdelete(owner_texture->slice_trackers);
							owner_texture->slice_trackers = nullptr;
						}
					}
				}
			}
		}

		tuple_get<1>(data->frames[data->frame]).push_back(*texture);
		data->texture_owner.free(p_id);
	}
	else if (data->framebuffer_owner.owns(p_id)) {
		Framebuffer* framebuffer = data->framebuffer_owner.get_or_null(p_id);
		tuple_get<2>(data->frames[data->frame]).push_back(*framebuffer);

		if (tuple_get<3>(*framebuffer) != nullptr) {
			tuple_get<3>(*framebuffer)(tuple_get<4>(*framebuffer));
		}

		data->framebuffer_owner.free(p_id);
	}
	else if (data->sampler_owner.owns(p_id)) {
		RDD::SamplerID sampler_driver_id = *data->sampler_owner.get_or_null(p_id);
		tuple_get<3>(data->frames[data->frame]).push_back(sampler_driver_id);
		data->sampler_owner.free(p_id);
	}
	else if (data->vertex_buffer_owner.owns(p_id)) {
		Buffer* vertex_buffer = data->vertex_buffer_owner.get_or_null(p_id);
		_check_transfer_worker_buffer(vertex_buffer);

		RDG::resource_tracker_free(vertex_buffer->draw_tracker);
		tuple_get<0>(data->frames[data->frame]).push_back(*vertex_buffer);
		data->vertex_buffer_owner.free(p_id);
	}
	else if (data->vertex_array_owner.owns(p_id)) {
		data->vertex_array_owner.free(p_id);
	}
	else if (data->index_buffer_owner.owns(p_id)) {
		IndexBuffer* index_buffer = data->index_buffer_owner.get_or_null(p_id);
		_check_transfer_worker_buffer(index_buffer);

		RDG::resource_tracker_free(index_buffer->draw_tracker);
		tuple_get<0>(data->frames[data->frame]).push_back(*index_buffer);
		data->index_buffer_owner.free(p_id);
	}
	else if (data->index_array_owner.owns(p_id)) {
		data->index_array_owner.free(p_id);
	}
	else if (data->shader_owner.owns(p_id)) {
		Shader* shader = data->shader_owner.get_or_null(p_id);
		if (shader->driver_id) { // Not placeholder?
			tuple_get<4>(data->frames[data->frame]).push_back(*shader);
		}
		data->shader_owner.free(p_id);
	}
	else if (data->uniform_buffer_owner.owns(p_id)) {
		Buffer* uniform_buffer = data->uniform_buffer_owner.get_or_null(p_id);
		_check_transfer_worker_buffer(uniform_buffer);

		RDG::resource_tracker_free(uniform_buffer->draw_tracker);
		tuple_get<0>(data->frames[data->frame]).push_back(*uniform_buffer);
		data->uniform_buffer_owner.free(p_id);
	}
	else if (data->texture_buffer_owner.owns(p_id)) {
		Buffer* texture_buffer = data->texture_buffer_owner.get_or_null(p_id);
		_check_transfer_worker_buffer(texture_buffer);

		RDG::resource_tracker_free(texture_buffer->draw_tracker);
		tuple_get<0>(data->frames[data->frame]).push_back(*texture_buffer);
		data->texture_buffer_owner.free(p_id);
	}
	else if (data->storage_buffer_owner.owns(p_id)) {
		Buffer* storage_buffer = data->storage_buffer_owner.get_or_null(p_id);
		_check_transfer_worker_buffer(storage_buffer);

		RDG::resource_tracker_free(storage_buffer->draw_tracker);
		tuple_get<0>(data->frames[data->frame]).push_back(*storage_buffer);
		data->storage_buffer_owner.free(p_id);
	}
	else if (data->uniform_set_owner.owns(p_id)) {
		UniformSet* uniform_set = data->uniform_set_owner.get_or_null(p_id);
		tuple_get<5>(data->frames[data->frame]).push_back(*uniform_set);
		data->uniform_set_owner.free(p_id);

		if (tuple_get<10>(*uniform_set) != nullptr) {
			tuple_get<10>(*uniform_set)(tuple_get<11>(*uniform_set));
		}
	}
	else if (data->render_pipeline_owner.owns(p_id)) {
		RenderPipeline* pipeline = data->render_pipeline_owner.get_or_null(p_id);
		tuple_get<6>(data->frames[data->frame]).push_back(*pipeline);
		data->render_pipeline_owner.free(p_id);
	}
	else if (data->compute_pipeline_owner.owns(p_id)) {
		ComputePipeline* pipeline = data->compute_pipeline_owner.get_or_null(p_id);
		tuple_get<7>(data->frames[data->frame]).push_back(*pipeline);
		data->compute_pipeline_owner.free(p_id);
	}
	else {
#ifdef DEV_ENABLED
		ERR_PRINT("Attempted to free invalid ID: " + itos(p_id.get_id()) + " " + resource_name);
#else
		ERR_PRINT("Attempted to free invalid ID: " + itos(p_id.get_id()));
#endif
	}

	data->frames_pending_resources_for_processing = uint32_t(data->frames.size());
}

// The full list of resources that can be named is in the VkObjectType enum.
// We just expose the resources that are owned and can be accessed easily.
void RenderingDevice::set_resource_name(RID p_id, const String& p_name)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	if (data->texture_owner.owns(p_id)) {
		Texture* texture = data->texture_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_TEXTURE, texture->driver_id, p_name);
	}
	else if (data->framebuffer_owner.owns(p_id)) {
		// Framebuffer *framebuffer = data->framebuffer_owner.get_or_null(p_id);
		//  Not implemented for now as the relationship between Framebuffer and RenderPass is very
		//  complex.
	}
	else if (data->sampler_owner.owns(p_id)) {
		RDD::SamplerID sampler_driver_id = *data->sampler_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_SAMPLER, sampler_driver_id, p_name);
	}
	else if (data->vertex_buffer_owner.owns(p_id)) {
		Buffer* vertex_buffer = data->vertex_buffer_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_BUFFER, vertex_buffer->driver_id, p_name);
	}
	else if (data->index_buffer_owner.owns(p_id)) {
		IndexBuffer* index_buffer = data->index_buffer_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_BUFFER, index_buffer->driver_id, p_name);
	}
	else if (data->shader_owner.owns(p_id)) {
		Shader* shader = data->shader_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_SHADER, shader->driver_id, p_name);
	}
	else if (data->uniform_buffer_owner.owns(p_id)) {
		Buffer* uniform_buffer = data->uniform_buffer_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_BUFFER, uniform_buffer->driver_id, p_name);
	}
	else if (data->texture_buffer_owner.owns(p_id)) {
		Buffer* texture_buffer = data->texture_buffer_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_BUFFER, texture_buffer->driver_id, p_name);
	}
	else if (data->storage_buffer_owner.owns(p_id)) {
		Buffer* storage_buffer = data->storage_buffer_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_BUFFER, storage_buffer->driver_id, p_name);
	}
	else if (data->uniform_set_owner.owns(p_id)) {
		UniformSet* uniform_set = data->uniform_set_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_UNIFORM_SET, tuple_get<3>(*uniform_set), p_name);
	}
	else if (data->render_pipeline_owner.owns(p_id)) {
		RenderPipeline* pipeline = data->render_pipeline_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_PIPELINE, tuple_get<11>(*pipeline), p_name);
	}
	else if (data->compute_pipeline_owner.owns(p_id)) {
		ComputePipeline* pipeline = data->compute_pipeline_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_PIPELINE, tuple_get<4>(*pipeline), p_name);
	}
	else {
		ERR_PRINT("Attempted to name invalid ID: " + itos(p_id.get_id()));
		return;
	}
#ifdef DEV_ENABLED
	resource_names[p_id] = p_name;
#endif
}

void RenderingDevice::_draw_command_begin_label(String p_label_name, const Color& p_color)
{
	draw_command_begin_label(p_label_name.utf8().span(), p_color);
}

void RenderingDevice::draw_command_begin_label(const Span<char> p_label_name, const Color& p_color)
{
	ERR_RENDER_THREAD_GUARD();

	if (!data->context->is_debug_utils_enabled()) {
		return;
	}

	data->draw_graph.begin_label(p_label_name, p_color);
}

void RenderingDevice::draw_command_end_label()
{
	ERR_RENDER_THREAD_GUARD();

	data->draw_graph.end_label();
}

String RenderingDevice::get_device_vendor_name()
{
	if (!data) {
		return "Unknown";
	}
	return _get_device_vendor_name(data->device);
}

String RenderingDevice::get_device_name() { return data->device.name; }

RenderingDeviceEnums::DeviceType RenderingDevice::get_device_type()
{
	return RenderingDeviceEnums::DeviceType(data->device.type);
}

String RenderingDevice::get_device_api_name()
{
	if (!data) {
		return "Unknown";
	}
	return data->driver->get_api_name();
}

bool RenderingDevice::is_composite_alpha_supported()
{
	return data->driver->is_composite_alpha_supported(data->main_queue);
}

String RenderingDevice::get_device_api_version()
{
	if (!data) {
		return "Unknown";
	}
	return data->driver->get_api_version();
}

String RenderingDevice::get_device_pipeline_cache_uuid()
{
	if (!data) {
		return "Unknown";
	}
	return data->driver->get_pipeline_cache_uuid();
}

RDC::DriverWorkarounds RenderingDevice::get_driver_workarounds()
{
	return data->driver->get_driver_workarounds();
}

void RenderingDevice::_free_pending_resources(int p_frame)
{
	// Free in dependency usage order, so nothing weird happens.
	// Pipelines.
	while (tuple_get<6>(data->frames[p_frame]).front()) {
		RenderPipeline* pipeline =
			&tuple_get<6>(data->frames[p_frame]).front()->get();

		data->driver->pipeline_free(tuple_get<11>(*pipeline));

		tuple_get<6>(data->frames[p_frame]).pop_front();
	}

	while (tuple_get<7>(data->frames[p_frame]).front()) {
		ComputePipeline* pipeline =
			&tuple_get<7>(data->frames[p_frame]).front()->get();

		data->driver->pipeline_free(tuple_get<4>(*pipeline));

		tuple_get<7>(data->frames[p_frame]).pop_front();
	}

	// Uniform sets.
	while (tuple_get<5>(data->frames[p_frame]).front()) {
		UniformSet* uniform_set = &tuple_get<5>(data->frames[p_frame]).front()->get();

		data->driver->uniform_set_free(tuple_get<3>(*uniform_set));

		tuple_get<5>(data->frames[p_frame]).pop_front();
	}

	// Shaders.
	while (tuple_get<4>(data->frames[p_frame]).front()) {
		Shader* shader = &tuple_get<4>(data->frames[p_frame]).front()->get();

		data->driver->shader_free(shader->driver_id);

		tuple_get<4>(data->frames[p_frame]).pop_front();
	}

	// Samplers.
	while (tuple_get<3>(data->frames[p_frame]).front()) {
		RDD::SamplerID sampler = tuple_get<3>(data->frames[p_frame]).front()->get();

		data->driver->sampler_free(sampler);

		tuple_get<3>(data->frames[p_frame]).pop_front();
	}

	// Framebuffers.
	while (tuple_get<2>(data->frames[p_frame]).front()) {
		Framebuffer* framebuffer = &tuple_get<2>(data->frames[p_frame]).front()->get();
		data->draw_graph.framebuffer_cache_free(data->driver, tuple_get<5>(*framebuffer));
		tuple_get<2>(data->frames[p_frame]).pop_front();
	}

	// Textures.
	while (tuple_get<1>(data->frames[p_frame]).front()) {
		Texture* texture = &tuple_get<1>(data->frames[p_frame]).front()->get();
		if (texture->bound) {
			WARN_PRINT("Deleted a texture while it was bound.");
		}

		_texture_free_shared_fallback(texture);

		data->texture_memory.sub(data->driver->texture_get_allocation_size(texture->driver_id));
		data->driver->texture_free(texture->driver_id);

		tuple_get<1>(data->frames[p_frame]).pop_front();
	}

	// Buffers.
	while (tuple_get<0>(data->frames[p_frame]).front()) {
		Buffer& buffer = tuple_get<0>(data->frames[p_frame]).front()->get();
		data->driver->buffer_free(buffer.driver_id);
		data->buffer_memory.sub(buffer.size);

		tuple_get<0>(data->frames[p_frame]).pop_front();
	}

	if (data->frames_pending_resources_for_processing > 0u) {
		--data->frames_pending_resources_for_processing;
	}
}

uint32_t RenderingDevice::get_frame_delay() { return data->frames.size(); }

uint64_t RenderingDevice::get_memory_usage(MemoryType p_type)
{
	switch (p_type) {
	case MEMORY_BUFFERS: {
		return data->buffer_memory.get();
	}
	case MEMORY_TEXTURES: {
		return data->texture_memory.get();
	}
	case MEMORY_TOTAL: {
		return data->driver->get_total_memory_used();
	}
	default: {
		DEV_ASSERT(false);
		return 0;
	}
	}
}

void RenderingDevice::execute_chained_cmds(bool p_present_swap_chain,
	RenderingDeviceDriver::FenceID p_draw_fence,
	RenderingDeviceDriver::SemaphoreID p_dst_draw_semaphore_to_signal)
{
	// Execute command buffers and use semaphores to wait on the execution of the previous one.
	// Normally there's only one command buffer, but data->driver workarounds can force situations
	// where there'll be more.
	uint32_t command_buffer_count = 1;
	RDG::CommandBufferPool& buffer_pool = tuple_get<21>(data->frames[data->frame]);
	if (buffer_pool.first.second > 0) {
		command_buffer_count += buffer_pool.first.second;
		buffer_pool.first.second = 0;
	}

	thread_local LocalVector<RDD::SwapChainID> swap_chains;
	swap_chains.clear();

	// Instead of having just one command; we have potentially many (which had to be split due to an
	// Adreno workaround on mobile, only if the workaround is active). Thus we must execute all of
	// them and chain them together via semaphores as dependent executions.
	thread_local LocalVector<RDD::SemaphoreID> wait_semaphores;
	wait_semaphores = tuple_get<18>(data->frames[data->frame]);

	for (uint32_t i = 0; i < command_buffer_count; i++) {
		RDD::CommandBufferID command_buffer;
		RDD::SemaphoreID signal_semaphore;
		RDD::FenceID signal_fence;
		if (i > 0) {
			command_buffer = buffer_pool.second.first[i - 1];
		}
		else {
			command_buffer = tuple_get<14>(data->frames[data->frame]);
		}

		if (i == (command_buffer_count - 1)) {
			// This is the last command buffer, it should signal the semaphore & fence.
			signal_semaphore = p_dst_draw_semaphore_to_signal;
			signal_fence = p_draw_fence;

			if (p_present_swap_chain) {
				// Just present the swap chains as part of the last command execution.
				swap_chains = tuple_get<19>(data->frames[data->frame]);
			}
		}
		else {
			signal_semaphore = buffer_pool.second.second[i];
			// Semaphores always need to be signaled if it's not the last command buffer.
		}

		data->driver->command_queue_execute_and_present(data->main_queue, wait_semaphores,
			command_buffer, signal_semaphore ? signal_semaphore : VectorView<RDD::SemaphoreID>(),
			signal_fence, swap_chains);

		// Make the next command buffer wait on the semaphore signaled by this one.
		wait_semaphores.resize(1);
		wait_semaphores[0] = signal_semaphore;
	}

	tuple_get<18>(data->frames[data->frame]).clear();
}

void RenderingDevice::_execute_frame(bool p_present)
{
	// Check whether this data->frame should present the swap chains and in which queue.
	const bool frame_can_present =
		p_present && !tuple_get<19>(data->frames[data->frame]).is_empty();
	const bool separate_present_queue = data->main_queue != data->present_queue;

	// The semaphore is required if the data->frame can be presented and a separate present queue is
	// used; since the separate queue will wait for that semaphore before presenting.
	const RDD::SemaphoreID semaphore = (frame_can_present && separate_present_queue)
										   ? tuple_get<15>(data->frames[data->frame])
										   : RDD::SemaphoreID(nullptr);
	const bool present_swap_chain = frame_can_present && !separate_present_queue;

	execute_chained_cmds(present_swap_chain, tuple_get<16>(data->frames[data->frame]), semaphore);
	// Indicate the fence has been signaled so the next time the data->frame's contents need to be
	// used, the CPU needs to wait on the work to be completed.
	tuple_get<17>(data->frames[data->frame]) = true;

	if (frame_can_present) {
		if (separate_present_queue) {
			// Issue the presentation separately if the presentation queue is different from the
			// main queue.
			data->driver->command_queue_execute_and_present(data->present_queue,
				tuple_get<15>(data->frames[data->frame]), {}, {}, {},
				tuple_get<19>(data->frames[data->frame]));
		}

		tuple_get<19>(data->frames[data->frame]).clear();
	}
}

void RenderingDevice::_save_pipeline_cache(void* p_data)
{
	RenderingDevice* self = static_cast<RenderingDevice*>(p_data);

	self->_thread_safe_mutex.lock();
	Vector<uint8_t> cache_blob = self->data->driver->pipeline_cache_serialize();
	self->_thread_safe_mutex.unlock();

	if (cache_blob.is_empty()) {
		return;
	}
	print_verbose(vformat("Updated PSO cache (%.1f MiB)", cache_blob.size() / (1024.0f * 1024.0f)));

	Ref<FileAccess> f =
		FileAccess::open(self->data->pipeline_cache_file_path, FileAccess::WRITE, nullptr);
	if (f.is_valid()) {
		f->store_buffer(cache_blob);
	}
}

template <typename T> void RenderingDevice::_free_rids(T& p_owner, const char* p_type)
{
	LocalVector<RID> owned = p_owner.get_owned_list();
	if (owned.size()) {
		if (owned.size() == 1) {
			WARN_PRINT(vformat("1 RID of type \"%s\" was leaked.", p_type));
		}
		else {
			WARN_PRINT(vformat("%d RIDs of type \"%s\" were leaked.", owned.size(), p_type));
		}
		for (const RID& rid : owned) {
#ifdef DEV_ENABLED
			if (resource_names.has(rid)) {
				print_line(String(" - ") + resource_names[rid]);
			}
#endif
			free_rid(rid);
		}
	}
}

void RenderingDevice::capture_timestamp(const String& p_name)
{
	if (data->max_timestamp_query_elements == 0) {
		return;
	}
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND_MSG(data->draw_list.active && data->draw_list.st_draw_count > 0,
		"Capturing timestamps during draw list creation is not allowed. Offending timestamp was: " +
			p_name);
	ERR_FAIL_COND_MSG(data->compute_list.active && data->compute_list.st_dispatch_count > 0,
		"Capturing timestamps during compute list creation is not allowed. Offending timestamp "
		"was: " +
			p_name);
	ERR_FAIL_COND_MSG(
		tuple_get<25>(data->frames[data->frame]) >= data->max_timestamp_query_elements,
		vformat("Tried capturing more timestamps than the configured maximum (%d). You can "
				"increase this limit in the project settings under 'Debug/Settings' called 'Max "
				"Timestamp Query Elements'.",
			data->max_timestamp_query_elements));

	data->draw_graph.add_capture_timestamp(
		tuple_get<22>(data->frames[data->frame]), tuple_get<25>(data->frames[data->frame]));

	tuple_get<23>(data->frames[data->frame])[tuple_get<25>(data->frames[data->frame])] = p_name;
	tuple_get<24>(data->frames[data->frame])[tuple_get<25>(data->frames[data->frame])] =
		OS::get_ticks_usec();
	tuple_get<25>(data->frames[data->frame])++;
}

uint64_t RenderingDevice::get_driver_resource(
	RDC::DriverResource p_resource, RID p_rid, uint64_t p_index)
{
	ERR_RENDER_THREAD_GUARD_V(0);

	uint64_t driver_id = 0;
	switch (p_resource) {
	case RDC::DRIVER_RESOURCE_LOGICAL_DEVICE:
	case RDC::DRIVER_RESOURCE_PHYSICAL_DEVICE:
	case RDC::DRIVER_RESOURCE_TOPMOST_OBJECT:
		break;
	case RDC::DRIVER_RESOURCE_COMMAND_QUEUE:
		driver_id = data->main_queue.id;
		break;
	case RDC::DRIVER_RESOURCE_QUEUE_FAMILY:
		driver_id = data->main_queue_family.id;
		break;
	case RDC::DRIVER_RESOURCE_TEXTURE:
	case RDC::DRIVER_RESOURCE_TEXTURE_VIEW:
	case RDC::DRIVER_RESOURCE_TEXTURE_DATA_FORMAT: {
		Texture* tex = data->texture_owner.get_or_null(p_rid);
		ERR_FAIL_NULL_V(tex, 0);

		driver_id = tex->driver_id.id;
	} break;
	case RDC::DRIVER_RESOURCE_SAMPLER: {
		RDD::SamplerID* sampler_driver_id = data->sampler_owner.get_or_null(p_rid);
		ERR_FAIL_NULL_V(sampler_driver_id, 0);

		driver_id = (*sampler_driver_id).id;
	} break;
	case RDC::DRIVER_RESOURCE_UNIFORM_SET: {
		UniformSet* uniform_set = data->uniform_set_owner.get_or_null(p_rid);
		ERR_FAIL_NULL_V(uniform_set, 0);

		driver_id = tuple_get<3>(*uniform_set).id;
	} break;
	case RDC::DRIVER_RESOURCE_BUFFER: {
		Buffer* buffer = nullptr;
		if (data->vertex_buffer_owner.owns(p_rid)) {
			buffer = data->vertex_buffer_owner.get_or_null(p_rid);
		}
		else if (data->index_buffer_owner.owns(p_rid)) {
			buffer = data->index_buffer_owner.get_or_null(p_rid);
		}
		else if (data->uniform_buffer_owner.owns(p_rid)) {
			buffer = data->uniform_buffer_owner.get_or_null(p_rid);
		}
		else if (data->texture_buffer_owner.owns(p_rid)) {
			buffer = data->texture_buffer_owner.get_or_null(p_rid);
		}
		else if (data->storage_buffer_owner.owns(p_rid)) {
			buffer = data->storage_buffer_owner.get_or_null(p_rid);
		}
		ERR_FAIL_NULL_V(buffer, 0);

		driver_id = buffer->driver_id.id;
	} break;
	case RDC::DRIVER_RESOURCE_COMPUTE_PIPELINE: {
		ComputePipeline* compute_pipeline = data->compute_pipeline_owner.get_or_null(p_rid);
		ERR_FAIL_NULL_V(compute_pipeline, 0);

		driver_id = tuple_get<4>(*compute_pipeline).id;
	} break;
	case RDC::DRIVER_RESOURCE_RENDER_PIPELINE: {
		RenderPipeline* render_pipeline = data->render_pipeline_owner.get_or_null(p_rid);
		ERR_FAIL_NULL_V(render_pipeline, 0);

		driver_id = tuple_get<11>(*render_pipeline).id;
	} break;
	default: {
		ERR_FAIL_V(0);
	} break;
	}

	return data->driver->get_resource_native_handle(p_resource, driver_id);
}

String RenderingDevice::get_driver_and_device_memory_report()
{
	return data->context->get_driver_and_device_memory_report();
}

String RenderingDevice::get_tracked_object_name(uint32_t p_type_index)
{
	return data->context->get_tracked_object_name(p_type_index);
}

uint64_t RenderingDevice::get_tracked_object_type_count()
{
	return data->context->get_tracked_object_type_count();
}

uint64_t RenderingDevice::get_driver_total_memory()
{
	return data->context->get_driver_total_memory();
}

uint64_t RenderingDevice::get_driver_allocation_count()
{
	return data->context->get_driver_allocation_count();
}

uint64_t RenderingDevice::get_driver_memory_by_object_type(uint32_t p_type)
{
	return data->context->get_driver_memory_by_object_type(p_type);
}

uint64_t RenderingDevice::get_driver_allocs_by_object_type(uint32_t p_type)
{
	return data->context->get_driver_allocs_by_object_type(p_type);
}

uint64_t RenderingDevice::get_device_total_memory()
{
	return data->context->get_device_total_memory();
}

uint64_t RenderingDevice::get_device_allocation_count()
{
	return data->context->get_device_allocation_count();
}

uint64_t RenderingDevice::get_device_memory_by_object_type(uint32_t type)
{
	return data->context->get_device_memory_by_object_type(type);
}

uint64_t RenderingDevice::get_device_allocs_by_object_type(uint32_t type)
{
	return data->context->get_device_allocs_by_object_type(type);
}

uint32_t RenderingDevice::get_captured_timestamps_count()
{
	ERR_RENDER_THREAD_GUARD_V(0);
	return tuple_get<29>(data->frames[data->frame]);
}

uint64_t RenderingDevice::get_captured_timestamps_frame()
{
	ERR_RENDER_THREAD_GUARD_V(0);
	return tuple_get<30>(data->frames[data->frame]);
}

uint64_t RenderingDevice::get_captured_timestamp_gpu_time(uint32_t p_index)
{
	ERR_RENDER_THREAD_GUARD_V(0);
	ERR_FAIL_UNSIGNED_INDEX_V(p_index, tuple_get<29>(data->frames[data->frame]), 0);
	return data->driver->timestamp_query_result_to_time(
		tuple_get<28>(data->frames[data->frame])[p_index]);
}

uint64_t RenderingDevice::get_captured_timestamp_cpu_time(uint32_t p_index)
{
	ERR_RENDER_THREAD_GUARD_V(0);
	ERR_FAIL_UNSIGNED_INDEX_V(p_index, tuple_get<29>(data->frames[data->frame]), 0);
	return tuple_get<27>(data->frames[data->frame])[p_index];
}

String RenderingDevice::get_captured_timestamp_name(uint32_t p_index)
{
	ERR_FAIL_UNSIGNED_INDEX_V(p_index, tuple_get<29>(data->frames[data->frame]), String());
	return tuple_get<26>(data->frames[data->frame])[p_index];
}

uint64_t RenderingDevice::limit_get(RDC::Limit p_limit) { return data->driver->limit_get(p_limit); }

void RenderingDevice::_set_max_fps(int p_max_fps)
{
	for (const KeyValue<DisplayServerEnums::WindowID, RDD::SwapChainID>& it :
		data->screen_swap_chains) {
		data->driver->swap_chain_set_max_fps(it.value, p_max_fps);
	}
}

bool RenderingDevice::has_feature(const RDC::Features p_feature)
{
	// Some features can be deduced from the capabilities without querying the data->driver and
	// looking at the capabilities.
	switch (p_feature) {
	case RDC::SUPPORTS_MULTIVIEW: {
		const RDD::MultiviewCapabilities& multiview_capabilities =
			data->driver->get_multiview_capabilities();
		return multiview_capabilities.first.first && multiview_capabilities.second.first > 1;
	}
	case RDC::SUPPORTS_ATTACHMENT_VRS: {
		const RDD::FragmentShadingRateCapabilities& fsr_capabilities =
			data->driver->get_fragment_shading_rate_capabilities();
		const RDD::FragmentDensityMapCapabilities& fdm_capabilities =
			data->driver->get_fragment_density_map_capabilities();
		return tuple_get<5>(fsr_capabilities) || tuple_get<3>(fdm_capabilities);
	}
	default:
		return data->driver->has_feature(p_feature);
	}
}

void RenderingDevice::make_current() { data->render_thread_id = Thread::get_caller_id(); }

static_assert(ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_NONE, RDG::RESOURCE_USAGE_NONE));
static_assert(
	ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_COPY_FROM, RDG::RESOURCE_USAGE_COPY_FROM));
static_assert(ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_COPY_TO, RDG::RESOURCE_USAGE_COPY_TO));
static_assert(
	ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_RESOLVE_FROM, RDG::RESOURCE_USAGE_RESOLVE_FROM));
static_assert(
	ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_RESOLVE_TO, RDG::RESOURCE_USAGE_RESOLVE_TO));
static_assert(ENUM_MEMBERS_EQUAL(
	RD::CALLBACK_RESOURCE_USAGE_UNIFORM_BUFFER_READ, RDG::RESOURCE_USAGE_UNIFORM_BUFFER_READ));
static_assert(ENUM_MEMBERS_EQUAL(
	RD::CALLBACK_RESOURCE_USAGE_INDIRECT_BUFFER_READ, RDG::RESOURCE_USAGE_INDIRECT_BUFFER_READ));
static_assert(ENUM_MEMBERS_EQUAL(
	RD::CALLBACK_RESOURCE_USAGE_TEXTURE_BUFFER_READ, RDG::RESOURCE_USAGE_TEXTURE_BUFFER_READ));
static_assert(ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_TEXTURE_BUFFER_READ_WRITE,
	RDG::RESOURCE_USAGE_TEXTURE_BUFFER_READ_WRITE));
static_assert(ENUM_MEMBERS_EQUAL(
	RD::CALLBACK_RESOURCE_USAGE_STORAGE_BUFFER_READ, RDG::RESOURCE_USAGE_STORAGE_BUFFER_READ));
static_assert(ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_STORAGE_BUFFER_READ_WRITE,
	RDG::RESOURCE_USAGE_STORAGE_BUFFER_READ_WRITE));
static_assert(ENUM_MEMBERS_EQUAL(
	RD::CALLBACK_RESOURCE_USAGE_VERTEX_BUFFER_READ, RDG::RESOURCE_USAGE_VERTEX_BUFFER_READ));
static_assert(ENUM_MEMBERS_EQUAL(
	RD::CALLBACK_RESOURCE_USAGE_INDEX_BUFFER_READ, RDG::RESOURCE_USAGE_INDEX_BUFFER_READ));
static_assert(ENUM_MEMBERS_EQUAL(
	RD::CALLBACK_RESOURCE_USAGE_TEXTURE_SAMPLE, RDG::RESOURCE_USAGE_TEXTURE_SAMPLE));
static_assert(ENUM_MEMBERS_EQUAL(
	RD::CALLBACK_RESOURCE_USAGE_STORAGE_IMAGE_READ, RDG::RESOURCE_USAGE_STORAGE_IMAGE_READ));
static_assert(ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE,
	RDG::RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE));
static_assert(ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE,
	RDG::RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE));
static_assert(ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE,
	RDG::RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE));
static_assert(ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_GENERAL, RDG::RESOURCE_USAGE_GENERAL));
static_assert(ENUM_MEMBERS_EQUAL(RD::CALLBACK_RESOURCE_USAGE_MAX, RDG::RESOURCE_USAGE_MAX));
#ifndef VOLTAIRE_BUILD
Vector<uint8_t> compile_glslang_shader(RenderingDeviceCommons::ShaderStage p_stage,
	const String& p_source, RenderingDeviceCommons::ShaderLanguageVersion p_language,
	RenderingDeviceCommons::ShaderSpirvVersion p_spirv, String* r_error)
{
	if (r_error) {
		*r_error = "glslang integration is disabled.";
	}
	return Vector<uint8_t>();
}
#endif

void RenderingDevice::_stall_for_previous_frames()
{
	for (uint32_t i = 0; i < data->frames.size(); i++) {
		if (tuple_get<17>(data->frames[i])) {
			data->driver->fence_wait(tuple_get<16>(data->frames[i]));
			tuple_get<17>(data->frames[i]) = false;
		}
	}
}

void RenderingDevice::_flush_and_stall_for_all_frames()
{
	_stall_for_previous_frames();
	swap_buffers(false);
	_stall_for_previous_frames();
}

void RenderingDevice::swap_buffers(bool p_present)
{
	ERR_RENDER_THREAD_GUARD();

	if (p_present) {
		for (const KeyValue<DisplayServerEnums::WindowID, RDD::SwapChainID>& it :
			data->screen_swap_chains) {
			if (data->screen_framebuffers.has(it.key)) {
				tuple_get<19>(data->frames[data->frame]).push_back(it.value);
			}
		}
	}

	RDD::CommandBufferID command_buffer = tuple_get<14>(data->frames[data->frame]);
	data->driver->command_buffer_begin(command_buffer);

	_submit_transfer_workers(command_buffer);
	_submit_transfer_barriers(command_buffer);

	data->draw_graph.end(RENDER_GRAPH_REORDER, RENDER_GRAPH_FULL_BARRIERS, command_buffer,
		tuple_get<21>(data->frames[data->frame]));

	data->driver->command_buffer_end(command_buffer);

	_execute_frame(p_present);

	if (p_present) {
		data->screen_framebuffers.clear();
	}
	data->frame = (data->frame + 1) % data->frames.size();
	data->frames_drawn++;

	if (tuple_get<17>(data->frames[data->frame])) {
		data->driver->fence_wait(tuple_get<16>(data->frames[data->frame]));
		tuple_get<17>(data->frames[data->frame]) = false;
	}

	data->driver->command_pool_reset(tuple_get<13>(data->frames[data->frame]));
	if (p_present) {
		update_perf_report();
		data->driver->linear_uniform_set_pools_reset(data->frame);
	}
	_free_pending_resources(data->frame);

	if (tuple_get<5>(data->upload_staging_buffers)) {
		tuple_get<1>(data->upload_staging_buffers) =
			(tuple_get<1>(data->upload_staging_buffers) + 1) % tuple_get<0>(data->upload_staging_buffers).size();
		tuple_get<5>(data->upload_staging_buffers) = false;
	}

	if (tuple_get<5>(data->download_staging_buffers)) {
		tuple_get<1>(data->download_staging_buffers) = (tuple_get<1>(data->download_staging_buffers) + 1) %
												 tuple_get<0>(data->download_staging_buffers).size();
		tuple_get<5>(data->download_staging_buffers) = false;
	}

	data->draw_graph.begin();
}

Error RenderingDevice::screen_free(int p_screen)
{
	ERR_RENDER_THREAD_GUARD_V(ERR_UNAVAILABLE);
	if (data && data->screen_swap_chains.has(p_screen)) {
		_stall_for_previous_frames();
		data->driver->swap_chain_free(data->screen_swap_chains[p_screen]);
		data->screen_swap_chains.erase(p_screen);
		data->screen_framebuffers.erase(p_screen);
	}
	return OK;
}

RID RenderingDevice::render_pipeline_create(RID p_shader, FramebufferFormatID p_framebuffer_format,
	VertexFormatID p_vertex_format, RDC::RenderPrimitive p_render_primitive,
	const RDC::PipelineRasterizationState& p_rasterization_state,
	const RDC::PipelineMultisampleState& p_multisample_state,
	const RDC::PipelineDepthStencilState& p_depth_stencil_state,
	const RDC::PipelineColorBlendState& p_blend_state, uint32_t p_dynamic_state_flags,
	uint32_t p_for_render_pass,
	const Vector<RDC::PipelineSpecializationConstant>& p_specialization_constants)
{
	ERR_FAIL_NULL_V(data, RID());
	ERR_FAIL_COND_V(!data->shader_owner.owns(p_shader), RID());

	Shader* shader = data->shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, RID());

	ERR_FAIL_COND_V(!data->framebuffer_formats.has(p_framebuffer_format), RID());
	const FramebufferFormat& fb_format = data->framebuffer_formats[p_framebuffer_format];
	ERR_FAIL_COND_V(p_for_render_pass >= (uint32_t)fb_format.first.first->key().passes.size(), RID());

	RDD::RenderPassID render_pass = fb_format.first.second;
	VectorView<int32_t> color_attachments =
		fb_format.first.first->key().passes[p_for_render_pass].color_attachments;

	RDD::VertexFormatID vertex_format;
	if (data->vertex_formats.has(p_vertex_format)) {
		vertex_format = data->vertex_formats[p_vertex_format].second;
	}

	RDD::PipelineID pipeline_id = data->driver->render_pipeline_create(shader->driver_id,
		vertex_format, p_render_primitive, p_rasterization_state, p_multisample_state,
		p_depth_stencil_state, p_blend_state, color_attachments, p_dynamic_state_flags, render_pass,
		p_for_render_pass, p_specialization_constants);

	if (unlikely(!pipeline_id && data->driver->get_driver_workarounds()
									 [1])) {
		return RID();
	}

	ERR_FAIL_COND_V(!pipeline_id, RID());

	RenderPipeline pipeline;
	tuple_get<11>(pipeline) = pipeline_id;
	tuple_get<7>(pipeline) = p_shader;
	tuple_get<8>(pipeline) = shader->driver_id;
	tuple_get<9>(pipeline) = shader->layout_hash;
	tuple_get<10>(pipeline) = shader->set_formats;
	tuple_get<13>(pipeline) = shader->push_constant_size;
	tuple_get<12>(pipeline) = shader->stage_bits;

#ifdef DEBUG_ENABLED
	tuple_get<0>(pipeline) = p_framebuffer_format;
	tuple_get<1>(pipeline) = p_for_render_pass;
	tuple_get<2>(pipeline) = p_dynamic_state_flags;
	tuple_get<3>(pipeline) = p_vertex_format;
	tuple_get<4>(pipeline) =
		p_render_primitive == RDC::RENDER_PRIMITIVE_TRIANGLE_STRIPS_WITH_RESTART_INDEX;

	static const uint32_t primitive_divisor[RDC::RENDER_PRIMITIVE_MAX] = {
		1, 2, 1, 1, 1, 3, 1, 1, 1, 1, 1};
	tuple_get<5>(pipeline) = primitive_divisor[p_render_primitive];
	static const uint32_t primitive_minimum[RDC::RENDER_PRIMITIVE_MAX] = {
		1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 1};
	tuple_get<6>(pipeline) = primitive_minimum[p_render_primitive];
#endif

	RID id = data->render_pipeline_owner.make_rid(pipeline);
	{
		MutexLock<Mutex> _thread_safe_method_lock(_thread_safe_mutex);
#ifdef DEV_ENABLED
		set_resource_name(id, "RID:" + itos(id.get_id()));
#endif
		_add_dependency(id, p_shader);
	}
	return id;
}

RID RenderingDevice::texture_create_from_extension(RDC::TextureType p_type,
	RDC::DataFormat p_format, RDC::TextureSamples p_samples, uint32_t p_usage, uint64_t p_image,
	uint32_t p_width, uint32_t p_height, uint32_t p_depth, uint32_t p_layers, uint32_t p_mipmaps)
{
	ERR_RENDER_THREAD_GUARD_V(RID());

	ERR_FAIL_COND_V(p_image == 0, RID());
	ERR_FAIL_COND_V(p_width == 0 || p_height == 0 || p_depth == 0 || p_layers == 0 || p_mipmaps == 0, RID());
	ERR_FAIL_INDEX_V(p_type, RDC::TEXTURE_TYPE_MAX, RID());
	ERR_FAIL_INDEX_V(p_format, RDC::DATA_FORMAT_MAX, RID());
	ERR_FAIL_INDEX_V(p_samples, RDC::TEXTURE_SAMPLES_MAX, RID());

	const bool has_depth = (p_usage & RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0;

	RDD::TextureID driver_id = data->driver->texture_create_from_extension(
		p_image, p_type, p_format, uint32_t(p_layers), has_depth, uint32_t(p_mipmaps));
	ERR_FAIL_COND_V(!driver_id, RID());

	Texture texture;
	texture.driver_id = driver_id;
	texture.type = p_type;
	texture.format = p_format;
	texture.samples = p_samples;
	texture.width = uint32_t(p_width);
	texture.height = uint32_t(p_height);
	texture.depth = uint32_t(p_depth);
	texture.layers = uint32_t(p_layers);
	texture.mipmaps = uint32_t(p_mipmaps);
	texture.usage_flags = p_usage;
	texture.slice_type = RDC::TEXTURE_SLICE_MAX;
	texture.pending_clear = false; // Never auto-clear external image contents.

	BitField<RDD::TextureAspectBits> aspect;
	if (has_depth) {
		aspect.set_flag(RDD::TEXTURE_ASPECT_DEPTH_BIT);
	}
	else {
		aspect.set_flag(RDD::TEXTURE_ASPECT_COLOR_BIT);
	}
	texture.read_aspect_flags = aspect;
	texture.barrier_aspect_flags = aspect;

	texture.draw_tracker = RDG::resource_tracker_create();
	texture.draw_tracker->texture_driver_id = texture.driver_id;
	texture.draw_tracker->texture_subresources.aspect = texture.barrier_aspect_flags;
	texture.draw_tracker->texture_subresources.base_mipmap = 0;
	texture.draw_tracker->texture_subresources.mipmap_count = texture.mipmaps;
	texture.draw_tracker->texture_subresources.base_layer = 0;
	texture.draw_tracker->texture_subresources.layer_count = texture.layers;
	texture.draw_tracker->texture_size = Size2i(texture.width, texture.height);
	texture.draw_tracker->texture_usage = texture.usage_flags;

	return data->texture_owner.make_rid(texture);
}

Error RenderingDevice::texture_update(
	RID p_texture, uint32_t p_layer, const Vector<uint8_t>& p_data)
{
	ERR_RENDER_THREAD_GUARD_V(ERR_UNAVAILABLE);

	ERR_FAIL_COND_V_MSG(data->draw_list.active, ERR_INVALID_PARAMETER,
		"Updating textures is forbidden during creation of a draw list.");
	ERR_FAIL_COND_V_MSG(data->compute_list.active, ERR_INVALID_PARAMETER,
		"Updating textures is forbidden during creation of a compute list.");

	Texture* texture = data->texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(texture, ERR_INVALID_PARAMETER);

	if (texture->owner != RID()) {
		p_texture = texture->owner;
		texture = data->texture_owner.get_or_null(texture->owner);
		ERR_FAIL_NULL_V(texture, ERR_BUG);
	}

	ERR_FAIL_COND_V_MSG(texture->bound, ERR_CANT_ACQUIRE_RESOURCE,
		"Texture can't be updated while bound to an active draw list framebuffer.");

	ERR_FAIL_COND_V_MSG(!(texture->usage_flags & RDC::TEXTURE_USAGE_CAN_UPDATE_BIT),
		ERR_INVALID_PARAMETER, "Texture requires `TEXTURE_USAGE_CAN_UPDATE_BIT` to be updatable.");

	uint32_t layer_count = _texture_layer_count(texture);
	ERR_FAIL_COND_V(p_layer >= layer_count, ERR_INVALID_PARAMETER);

	uint32_t width, height;
	uint32_t tight_mip_size = RDC::get_image_format_required_size(texture->format, texture->width,
		texture->height, texture->depth, texture->mipmaps, &width, &height);
	uint32_t required_size = tight_mip_size;
	uint32_t required_align = _texture_alignment(texture);

	ERR_FAIL_COND_V_MSG(required_size != (uint32_t)p_data.size(), ERR_INVALID_PARAMETER,
		"Required size for texture update (" + itos(required_size) +
			") does not match data supplied size (" + itos(p_data.size()) + ").");

	_texture_check_pending_clear(p_texture, texture);
	_check_transfer_worker_texture(texture);

	uint32_t block_w, block_h;
	RDC::get_compressed_image_format_block_dimensions(texture->format, block_w, block_h);

	uint32_t pixel_size = RDC::get_image_format_pixel_size(texture->format);
	uint32_t block_size = RDC::get_compressed_image_format_block_byte_size(texture->format);

	uint32_t region_size = MAX(64u, data->texture_upload_region_size_px);

	const uint8_t* read_ptr = p_data.ptr();

	thread_local LocalVector<RDG::RecordedBufferToTextureCopy>
		command_buffer_to_texture_copies_vector;
	command_buffer_to_texture_copies_vector.clear();

	_texture_update_shared_fallback(p_texture, texture, true);

	uint32_t mipmap_offset = 0;
	uint32_t logic_width = texture->width;
	uint32_t logic_height = texture->height;

	for (uint32_t mm_i = 0; mm_i < texture->mipmaps; mm_i++) {
		uint32_t depth = 0;
		uint32_t image_total = RDC::get_image_format_required_size(texture->format, texture->width,
			texture->height, texture->depth, mm_i + 1, &width, &height, &depth);

		const uint8_t* read_ptr_mipmap = read_ptr + mipmap_offset;
		tight_mip_size = image_total - mipmap_offset;

		for (uint32_t z = 0; z < depth; z++) {
			const uint8_t* read_ptr_mipmap_layer = read_ptr_mipmap + (tight_mip_size / depth) * z;
			for (uint32_t y = 0; y < height; y += region_size) {
				for (uint32_t x = 0; x < width; x += region_size) {
					uint32_t region_w = MIN(region_size, width - x);
					uint32_t region_h = MIN(region_size, height - y);

					uint32_t region_logic_w = MIN(region_size, logic_width - x);
					uint32_t region_logic_h = MIN(region_size, logic_height - y);

					uint32_t region_pitch = RDC::get_compressed_image_format_pixels_shifted(
						texture->format, region_w * pixel_size * block_w);
					uint32_t pitch_step =
						data->driver->api_trait_get(RDD::API_TRAIT_TEXTURE_DATA_ROW_PITCH_STEP);
					region_pitch = STEPIFY(region_pitch, pitch_step);
					uint32_t to_allocate = region_pitch * region_h;
					uint32_t alloc_offset = 0, alloc_size = 0;
					StagingRequiredAction required_action;
					Error err = _staging_buffer_allocate(data->upload_staging_buffers, to_allocate,
						required_align, alloc_offset, alloc_size, required_action, false);
					ERR_FAIL_COND_V(err, ERR_CANT_CREATE);

					if (!command_buffer_to_texture_copies_vector.is_empty() &&
						required_action == STAGING_REQUIRED_ACTION_FLUSH_AND_STALL_ALL) {
						if (_texture_make_mutable(texture, p_texture)) {
							data->draw_graph.add_synchronization();
						}

						data->draw_graph.add_texture_update(texture->driver_id,
							texture->draw_tracker, command_buffer_to_texture_copies_vector);
						command_buffer_to_texture_copies_vector.clear();
					}

					_staging_buffer_execute_required_action(
						data->upload_staging_buffers, required_action);

					uint8_t* write_ptr =
						tuple_get<0>(data->upload_staging_buffers)[tuple_get<1>(data->upload_staging_buffers)].first.second +
						alloc_offset;

					ERR_FAIL_COND_V(region_w % block_w, ERR_BUG);
					ERR_FAIL_COND_V(region_h % block_h, ERR_BUG);

					_copy_region_block_or_regular(read_ptr_mipmap_layer, write_ptr, x, y, width,
						region_w, region_h, block_w, block_h, region_pitch, pixel_size, block_size);

					RDD::BufferTextureCopyRegion copy_region;
					copy_region.buffer_offset = alloc_offset;
					copy_region.row_pitch = region_pitch;
					copy_region.texture_subresource.first =
						(texture->read_aspect_flags & RDD::TEXTURE_ASPECT_DEPTH_BIT)
							? RDD::TEXTURE_ASPECT_DEPTH
							: RDD::TEXTURE_ASPECT_COLOR;
					copy_region.texture_subresource.second.second = mm_i;
					copy_region.texture_subresource.second.first = p_layer;
					copy_region.texture_offset = Vector3i(x, y, z);
					copy_region.texture_region_size = Vector3i(region_logic_w, region_logic_h, 1);

					RDG::RecordedBufferToTextureCopy buffer_to_texture_copy(
						tuple_get<0>(data->upload_staging_buffers)[tuple_get<1>(data->upload_staging_buffers)].first.first,
						copy_region);
					command_buffer_to_texture_copies_vector.push_back(buffer_to_texture_copy);

					tuple_get<0>(data->upload_staging_buffers).write[tuple_get<1>(data->upload_staging_buffers)].second.second = alloc_offset + alloc_size;
				}
			}
		}

		mipmap_offset = image_total;
		logic_width = MAX(1u, logic_width >> 1);
		logic_height = MAX(1u, logic_height >> 1);
	}

	if (_texture_make_mutable(texture, p_texture)) {
		data->draw_graph.add_synchronization();
	}

	data->draw_graph.add_texture_update(
		texture->driver_id, texture->draw_tracker, command_buffer_to_texture_copies_vector);

	return OK;
}

void RenderingDevice::compute_list_add_barrier(ComputeListID p_list) {}

Error RenderingDevice::initialize(
	RenderingContextDriver* p_context, RenderingContextDriver::Device p_device)
{
	if (data == nullptr) {
		data = memnew(Data);
		data->render_thread_id = Thread::get_caller_id();
	}

	data->context = p_context;
	data->driver = data->context->driver_create();
	ERR_FAIL_NULL_V(data->driver, ERR_CANT_CREATE);

	data->device = p_device;

	uint32_t device_count = data->context->device_get_count();
	uint32_t device_index = 0;
	for (uint32_t i = 0; i < device_count; i++) {
		RenderingContextDriver::Device dev = data->context->device_get(i);
		if (memcmp(&dev, &p_device, sizeof(RenderingContextDriver::Device)) == 0) {
			device_index = i;
			break;
		}
	}

	const uint32_t frame_count = 3;
	data->frames.resize(frame_count);

	Error err = data->driver->initialize(device_index, frame_count);
	ERR_FAIL_COND_V(err != OK, err);

	data->main_queue_family =
		data->driver->command_queue_family_get(RDD::COMMAND_QUEUE_FAMILY_GRAPHICS_BIT);
	data->main_queue = data->driver->command_queue_create(data->main_queue_family, true);

	data->transfer_queue_family =
		data->driver->command_queue_family_get(RDD::COMMAND_QUEUE_FAMILY_TRANSFER_BIT);
	if (!data->transfer_queue_family) {
		data->transfer_queue_family = data->main_queue_family;
	}
	data->transfer_queue = data->driver->command_queue_create(data->transfer_queue_family, false);

	data->present_queue_family = data->main_queue_family;
	data->present_queue = data->main_queue;

	data->transfer_worker_pool_max_size = MAX(1u, uint32_t(OS::get_processor_count()));
	data->transfer_worker_pool.resize(data->transfer_worker_pool_max_size);
	data->transfer_worker_operation_used_by_draw.resize(data->transfer_worker_pool_max_size);
	for (uint32_t i = 0; i < data->transfer_worker_pool_max_size; i++) {
		data->transfer_worker_pool[i] = nullptr;
		data->transfer_worker_operation_used_by_draw[i] = 0;
	}

	for (uint32_t i = 0; i < frame_count; i++) {
		tuple_get<13>(data->frames[i]) = data->driver->command_pool_create(
			data->main_queue_family, RDD::COMMAND_BUFFER_TYPE_PRIMARY);
		tuple_get<21>(data->frames[i]).first.first = tuple_get<13>(data->frames[i]);
		tuple_get<14>(data->frames[i]) =
			data->driver->command_buffer_create(tuple_get<13>(data->frames[i]));
		tuple_get<15>(data->frames[i]) = data->driver->semaphore_create();
		tuple_get<16>(data->frames[i]) = data->driver->fence_create();
		tuple_get<17>(data->frames[i]) = false;

		tuple_get<20>(data->frames[i]).resize(data->transfer_worker_pool_max_size);
		for (uint32_t j = 0; j < data->transfer_worker_pool_max_size; j++) {
			tuple_get<20>(data->frames[i])[j] = data->driver->semaphore_create();
		}
	}

	// Start from frame count so staging blocks and persistent dynamic buffers treat 0 as old.
	data->frames_drawn = frame_count;

	data->draw_graph.initialize(data->driver, &RenderingDevice::_render_pass_create_from_graph,
		frame_count, data->main_queue_family, 4);
	data->draw_graph.begin();

	tuple_get<2>(data->upload_staging_buffers) = 256 * 1024;
	tuple_get<3>(data->upload_staging_buffers) = 128 * 1024 * 1024;
	tuple_get<1>(data->upload_staging_buffers) = 0;
	tuple_get<5>(data->upload_staging_buffers) = false;
	tuple_get<4>(data->upload_staging_buffers) = RDD::BUFFER_USAGE_TRANSFER_FROM_BIT;

	tuple_get<2>(data->download_staging_buffers) = tuple_get<2>(data->upload_staging_buffers);
	tuple_get<3>(data->download_staging_buffers) = tuple_get<3>(data->upload_staging_buffers);
	tuple_get<1>(data->download_staging_buffers) = 0;
	tuple_get<5>(data->download_staging_buffers) = false;
	tuple_get<4>(data->download_staging_buffers) = RDD::BUFFER_USAGE_TRANSFER_TO_BIT;

	data->texture_upload_region_size_px = 64;
	data->texture_download_region_size_px = 64;

	for (uint32_t i = 0; i < frame_count; i++) {
		err = _insert_staging_block(data->upload_staging_buffers);
		ERR_FAIL_COND_V(err != OK, err);

		err = _insert_staging_block(data->download_staging_buffers);
		ERR_FAIL_COND_V(err != OK, err);
	}

	data->draw_list = CommandListState();
	data->compute_list = CommandListState();

	_vrs_detect_method();

	return OK;
}

void RenderingDevice::finalize()
{
	if (data == nullptr) {
		return;
	}

	if (!data->frames.is_empty()) {
		_flush_and_stall_for_all_frames();
	}

	_submit_transfer_workers();
	_wait_for_transfer_workers();

	data->draw_graph.finalize();

	_free_rids(data->render_pipeline_owner, "Pipeline");
	_free_rids(data->compute_pipeline_owner, "Compute");
	_free_rids(data->uniform_set_owner, "UniformSet");
	_free_rids(data->texture_buffer_owner, "TextureBuffer");
	_free_rids(data->storage_buffer_owner, "StorageBuffer");
	_free_rids(data->uniform_buffer_owner, "UniformBuffer");
	_free_rids(data->shader_owner, "Shader");
	_free_rids(data->index_array_owner, "IndexArray");
	_free_rids(data->index_buffer_owner, "IndexBuffer");
	_free_rids(data->vertex_array_owner, "VertexArray");
	_free_rids(data->vertex_buffer_owner, "VertexBuffer");
	_free_rids(data->framebuffer_owner, "Framebuffer");
	_free_rids(data->sampler_owner, "Sampler");
	{
		LocalVector<RID> owned = data->texture_owner.get_owned_list();
		if (owned.size()) {
			LocalVector<RID> owned_non_shared;
			for (const RID& texture_rid : owned) {
				if (texture_is_shared(texture_rid)) {
					free_rid(texture_rid);
				}
				else {
					owned_non_shared.push_back(texture_rid);
				}
			}
			for (const RID& texture_rid : owned_non_shared) {
				free_rid(texture_rid);
			}
		}
	}

	_free_transfer_workers();

	for (uint32_t i = 0; i < data->frames.size(); i++) {
		int f = (data->frame + i) % data->frames.size();
		_free_pending_resources(f);
		if (tuple_get<13>(data->frames[i])) {
			data->driver->command_pool_free(tuple_get<13>(data->frames[i]));
		}
		if (tuple_get<22>(data->frames[i])) {
			data->driver->timestamp_query_pool_free(tuple_get<22>(data->frames[i]));
		}
		if (tuple_get<15>(data->frames[i])) {
			data->driver->semaphore_free(tuple_get<15>(data->frames[i]));
		}
		if (tuple_get<16>(data->frames[i])) {
			data->driver->fence_free(tuple_get<16>(data->frames[i]));
		}

		RDG::CommandBufferPool& buffer_pool = tuple_get<21>(data->frames[i]);
		for (uint32_t j = 0; j < buffer_pool.second.first.size(); j++) {
			data->driver->semaphore_free(buffer_pool.second.second[j]);
		}

		for (uint32_t j = 0; j < tuple_get<20>(data->frames[i]).size(); j++) {
			if (tuple_get<20>(data->frames[i])[j]) {
				data->driver->semaphore_free(tuple_get<20>(data->frames[i])[j]);
			}
		}
	}

	data->frames.clear();

	for (int i = 0; i < tuple_get<0>(data->upload_staging_buffers).size(); i++) {
		data->driver->buffer_unmap(tuple_get<0>(data->upload_staging_buffers)[i].first.first);
		data->driver->buffer_free(tuple_get<0>(data->upload_staging_buffers)[i].first.first);
	}

	for (int i = 0; i < tuple_get<0>(data->download_staging_buffers).size(); i++) {
		data->driver->buffer_unmap(tuple_get<0>(data->download_staging_buffers)[i].first.first);
		data->driver->buffer_free(tuple_get<0>(data->download_staging_buffers)[i].first.first);
	}

	while (data->vertex_formats.size()) {
		HashMap<VertexFormatID, VertexDescriptionCache>::Iterator temp =
			data->vertex_formats.begin();
		data->driver->vertex_format_free(temp->value.second);
		data->vertex_formats.remove(temp);
	}

	for (KeyValue<FramebufferFormatID, FramebufferFormat>& E : data->framebuffer_formats) {
		data->driver->render_pass_free(E.value.first.second);
	}
	data->framebuffer_formats.clear();

	for (const KeyValue<DisplayServerEnums::WindowID, RDD::SwapChainID>& it :
		data->screen_swap_chains) {
		data->driver->swap_chain_free(it.value);
	}
	data->screen_swap_chains.clear();

	if (data->present_queue) {
		if (data->main_queue != data->present_queue) {
			data->driver->command_queue_free(data->present_queue);
		}
		data->present_queue = RDD::CommandQueueID();
	}

	if (data->transfer_queue) {
		if (data->main_queue != data->transfer_queue) {
			data->driver->command_queue_free(data->transfer_queue);
		}
		data->transfer_queue = RDD::CommandQueueID();
	}

	if (data->main_queue) {
		data->driver->command_queue_free(data->main_queue);
		data->main_queue = RDD::CommandQueueID();
	}

	if (data->driver != nullptr) {
		data->context->driver_free(data->driver);
		data->driver = nullptr;
	}

	memdelete(data);
	data = nullptr;
}

RID RenderingDevice::index_buffer_create(uint32_t p_index_count, RDC::IndexBufferFormat p_format,
	Span<uint8_t> p_data, bool p_use_restart_indices)
{
	MutexLock<Mutex> _thread_safe_method_lock(_thread_safe_mutex);
	IndexBuffer ib;
	uint32_t index_size = (p_format == RDC::INDEX_BUFFER_FORMAT_UINT16) ? 2 : 4;
	ib.size = p_index_count * index_size;
	ib.format = p_format;
	ib.index_count = p_index_count;
	ib.supports_restart_indices = p_use_restart_indices;
	ib.max_index = (p_format == RDC::INDEX_BUFFER_FORMAT_UINT16) ? 0xFFFF : 0xFFFFFFFF;
	ib.usage = RDD::BUFFER_USAGE_TRANSFER_FROM_BIT | RDD::BUFFER_USAGE_TRANSFER_TO_BIT |
			   RDD::BUFFER_USAGE_INDEX_BIT;

	ib.driver_id = data->driver->buffer_create(
		ib.size, ib.usage, RDD::MEMORY_ALLOCATION_TYPE_GPU, data->frames_drawn);
	ERR_FAIL_COND_V(!ib.driver_id, RID());
	if (p_data.is_empty()) {
		ib.draw_tracker = RDG::resource_tracker_create();
		ib.draw_tracker->buffer_driver_id = ib.driver_id;
	}
	data->buffer_memory.add(ib.size);
	if (!p_data.is_empty()) {
		Error err = _buffer_initialize(&ib, p_data);
		if (err != OK) {
			data->driver->buffer_free(ib.driver_id);
			ERR_FAIL_V(RID());
		}
	}
	RID id = data->index_buffer_owner.make_rid(ib);
#ifdef DEV_ENABLED
	set_resource_name(id, "RID:" + itos(id.get_id()));
#endif
	return id;
}

RID RenderingDevice::vertex_buffer_create(
	uint32_t p_size_bytes, Span<uint8_t> p_data, uint32_t p_creation_bits)
{
	ERR_FAIL_COND_V(p_data.size() && (uint32_t)p_data.size() != p_size_bytes, RID());

	MutexLock<Mutex> _thread_safe_method_lock(_thread_safe_mutex);
	Buffer vb;
	vb.size = p_size_bytes;
	vb.usage = RDD::BUFFER_USAGE_TRANSFER_FROM_BIT | RDD::BUFFER_USAGE_TRANSFER_TO_BIT |
			   RDD::BUFFER_USAGE_VERTEX_BIT;
	if (p_creation_bits & BUFFER_CREATION_AS_STORAGE_BIT) {
		vb.usage |= RDD::BUFFER_USAGE_STORAGE_BIT;
	}
	if (p_creation_bits & BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT) {
		vb.usage |= RDD::BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT;
		vb.usage &= ~uint32_t(RDD::BUFFER_USAGE_TRANSFER_TO_BIT);
	}
	if (p_creation_bits & BUFFER_CREATION_DEVICE_ADDRESS_BIT) {
		vb.usage |= RDD::BUFFER_USAGE_DEVICE_ADDRESS_BIT;
	}
	if (p_creation_bits & BUFFER_CREATION_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT) {
		vb.usage |= RDD::BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT;
	}

	vb.driver_id = data->driver->buffer_create(
		vb.size, vb.usage, RDD::MEMORY_ALLOCATION_TYPE_GPU, data->frames_drawn);
	ERR_FAIL_COND_V(!vb.driver_id, RID());

	if (p_data.is_empty() || (p_creation_bits & BUFFER_CREATION_AS_STORAGE_BIT) ||
		(p_creation_bits & BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT)) {
		vb.draw_tracker = RDG::resource_tracker_create();
		vb.draw_tracker->buffer_driver_id = vb.driver_id;
	}

	data->buffer_memory.add(vb.size);
	if (!p_data.is_empty()) {
		Error err = _buffer_initialize(&vb, p_data);
		if (err != OK) {
			data->driver->buffer_free(vb.driver_id);
			ERR_FAIL_V(RID());
		}
	}
	RID id = data->vertex_buffer_owner.make_rid(vb);
#ifdef DEV_ENABLED
	set_resource_name(id, "RID:" + itos(id.get_id()));
#endif
	return id;
}

RID RenderingDevice::compute_pipeline_create(
	RID p_shader, const Vector<RDC::PipelineSpecializationConstant>& p_specialization_constants)
{
	ERR_FAIL_NULL_V(data, RID());
	ERR_FAIL_COND_V(!data->shader_owner.owns(p_shader), RID());

	Shader* shader = data->shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, RID());

	RDD::PipelineID pipeline_id =
		data->driver->compute_pipeline_create(shader->driver_id, p_specialization_constants);
	ERR_FAIL_COND_V(!pipeline_id, RID());

	ComputePipeline pipeline;
	tuple_get<4>(pipeline) = pipeline_id;
	tuple_get<0>(pipeline) = p_shader;
	tuple_get<1>(pipeline) = shader->driver_id;
	tuple_get<2>(pipeline) = shader->layout_hash;
	tuple_get<3>(pipeline) = shader->set_formats;
	tuple_get<5>(pipeline) = shader->push_constant_size;
	for (uint32_t i = 0; i < 3; i++) {
		tuple_get<6>(pipeline)[i] = shader->compute_local_size[i];
	}

	RID id = data->compute_pipeline_owner.make_rid(pipeline);
	{
		MutexLock<Mutex> _thread_safe_method_lock(_thread_safe_mutex);
#ifdef DEV_ENABLED
		set_resource_name(id, "RID:" + itos(id.get_id()));
#endif
		_add_dependency(id, p_shader);
	}
	return id;
}

void RenderingDevice::_draw_list_start(const Rect2i& p_viewport)
{
	data->draw_list.viewport = p_viewport;
	data->draw_list.active = true;
}

void RenderingDevice::_draw_list_end(Rect2i* r_last_viewport)
{
	if (r_last_viewport) {
		*r_last_viewport = data->draw_list.viewport;
	}

	data->draw_list = CommandListState();
}

RenderingDevice::DrawListID RenderingDevice::draw_list_switch_to_next_pass()
{
	ERR_RENDER_THREAD_GUARD_V(RDC::INVALID_ID);

	ERR_FAIL_COND_V(!data->draw_list.active, RDC::INVALID_ID);
	ERR_FAIL_COND_V(
		data->draw_list_current_subpass >= data->draw_list_subpass_count - 1, RDC::INVALID_ID);

	data->draw_list_current_subpass++;

	Rect2i viewport;
	_draw_list_end(&viewport);

	data->draw_graph.add_draw_list_next_subpass(RDD::COMMAND_BUFFER_TYPE_PRIMARY);

	_draw_list_start(viewport);

	return int64_t(ID_TYPE_DRAW_LIST) << ID_BASE_SHIFT;
}

void RenderingDevice::draw_list_end()
{
	ERR_RENDER_THREAD_GUARD();
	if (!data->draw_list.active) {
		fprintf(stderr, "[CALLER] %p\n", __builtin_return_address(0));
		fflush(stderr);
	}

	ERR_FAIL_COND_MSG(!data->draw_list.active, "Immediate draw list is already inactive.");

	data->draw_graph.add_draw_list_end();

	_draw_list_end();

	for (uint32_t i = 0; i < data->draw_list_bound_textures.size(); i++) {
		Texture* texture = data->texture_owner.get_or_null(data->draw_list_bound_textures[i]);
		ERR_CONTINUE(!texture);
		if (texture->usage_flags & RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT) {
			texture->bound = false;
		}
		if (texture->usage_flags & RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) {
			texture->bound = false;
		}
		if (texture->usage_flags & RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT) {
			texture->bound = false;
		}
	}

	data->draw_list_bound_textures.clear();
}

RID RenderingDevice::texture_create_shared_from_slice(const TextureView& p_view, RID p_with_texture,
	uint32_t p_layer, uint32_t p_layers, uint32_t p_mipmap, RDC::TextureSliceType p_slice_type,
	uint32_t p_mipmaps)
{
	ERR_RENDER_THREAD_GUARD_V(RID());

	Texture* src_texture = data->texture_owner.get_or_null(p_with_texture);
	ERR_FAIL_NULL_V(src_texture, RID());

	if (src_texture->owner.is_valid()) {
		if (src_texture->slice_type != RDC::TEXTURE_SLICE_MAX) {
			p_mipmap += src_texture->slice_rect.position.x;
			p_layer += src_texture->slice_rect.position.y;
		}
		p_with_texture = src_texture->owner;
		src_texture = data->texture_owner.get_or_null(p_with_texture);
		ERR_FAIL_NULL_V(src_texture, RID());
	}

	ERR_FAIL_COND_V(p_slice_type == RDC::TEXTURE_SLICE_2D &&
						src_texture->type != RDC::TEXTURE_TYPE_2D &&
						src_texture->type != RDC::TEXTURE_TYPE_2D_ARRAY &&
						src_texture->type != RDC::TEXTURE_TYPE_CUBE &&
						src_texture->type != RDC::TEXTURE_TYPE_CUBE_ARRAY,
		RID());
	ERR_FAIL_COND_V(
		p_slice_type == RDC::TEXTURE_SLICE_3D && src_texture->type != RDC::TEXTURE_TYPE_3D, RID());
	ERR_FAIL_COND_V(p_mipmaps == 0, RID());
	ERR_FAIL_COND_V(p_mipmap + p_mipmaps > src_texture->mipmaps, RID());

	Texture texture = *src_texture;
	texture.owner = p_with_texture;
	texture.shared_fallback = nullptr;
	texture.slice_trackers = nullptr;
	texture.is_resolve_buffer = false;
	texture.is_discardable = false;
	texture.pending_clear = false;
	texture.bound = false;

	if (p_slice_type == RDC::TEXTURE_SLICE_2D) {
		texture.type = RDC::TEXTURE_TYPE_2D;
		texture.layers = (p_layers > 0) ? p_layers : 1;
	}
	else if (p_slice_type == RDC::TEXTURE_SLICE_CUBEMAP) {
		texture.type = RDC::TEXTURE_TYPE_CUBE;
		texture.layers = (p_layers > 0) ? p_layers : 6;
	}
	else if (p_slice_type == RDC::TEXTURE_SLICE_3D) {
		texture.type = RDC::TEXTURE_TYPE_3D;
		texture.layers = (p_layers > 0) ? p_layers : 1;
	}
	ERR_FAIL_COND_V(p_layer + texture.layers > src_texture->layers, RID());

	texture.mipmaps = p_mipmaps;
	texture.width = MAX(1u, src_texture->width >> p_mipmap);
	texture.height = MAX(1u, src_texture->height >> p_mipmap);
	if (src_texture->type == RDC::TEXTURE_TYPE_3D) {
		texture.depth = MAX(1u, src_texture->depth >> p_mipmap);
	}
	texture.slice_type = p_slice_type;
	texture.slice_rect = Rect2i(p_mipmap, p_layer, p_mipmaps, texture.layers);
	texture.base_mipmap = p_mipmap;
	texture.base_layer = p_layer;

	RDD::TextureView tv;
	bool create_shared = true;
	bool raw_reinterpretation = false;

	if (p_view.format_override == RDC::DATA_FORMAT_MAX ||
		p_view.format_override == texture.format) {
		tv.format = texture.format;
	}
	else {
		ERR_FAIL_INDEX_V(p_view.format_override, RDC::DATA_FORMAT_MAX, RID());

		ERR_FAIL_COND_V_MSG(!texture.allowed_shared_formats.has(p_view.format_override), RID(),
			"Format override is not in the list of allowed shareable formats for original "
			"texture.");

		texture.format = p_view.format_override;
		tv.format = p_view.format_override;
		create_shared = data->driver->texture_can_make_shared_with_format(
			texture.driver_id, p_view.format_override, raw_reinterpretation);
	}

	tv.swizzle_r = p_view.swizzle_r;
	tv.swizzle_g = p_view.swizzle_g;
	tv.swizzle_b = p_view.swizzle_b;
	tv.swizzle_a = p_view.swizzle_a;

	if (create_shared) {
		texture.driver_id = data->driver->texture_create_shared_from_slice(
			src_texture->driver_id, tv, p_slice_type, p_layer, texture.layers, p_mipmap, p_mipmaps);
	}
	else {
		RDD::TextureView regular_view = tv;
		regular_view.format = src_texture->format;
		texture.driver_id = data->driver->texture_create_shared_from_slice(src_texture->driver_id,
			regular_view, p_slice_type, p_layer, texture.layers, p_mipmap, p_mipmaps);

		RDC::TextureFormat alias_format = texture.texture_format();
		alias_format.format = tv.format;
		alias_format.usage_bits =
			RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT;

		_texture_check_shared_fallback(src_texture);
		_texture_check_shared_fallback(&texture);

		texture.shared_fallback->first.second.first = data->driver->texture_create(alias_format, tv);
		texture.shared_fallback->first.first.second = raw_reinterpretation;
		data->texture_memory.add(
			data->driver->texture_get_allocation_size(texture.shared_fallback->first.second.first));
	}

	if (src_texture->draw_tracker != nullptr) {
		const Rect2i parent_rect(0, 0, src_texture->mipmaps, src_texture->layers);
		if (texture.slice_rect == parent_rect) {
			texture.draw_tracker = src_texture->draw_tracker;
			texture.draw_tracker->reference_count++;
			texture.slice_type = RDC::TEXTURE_SLICE_MAX;
		}
		else {
			if (src_texture->slice_trackers == nullptr) {
				src_texture->slice_trackers = memnew(
					std::remove_pointer_t<decltype(src_texture->slice_trackers)>);
			}
			auto E = src_texture->slice_trackers->find(texture.slice_rect);
			if (E) {
				texture.draw_tracker = E->value;
				texture.draw_tracker->reference_count++;
			}
			else {
				texture.draw_tracker = RDG::resource_tracker_create();
				texture.draw_tracker->texture_driver_id = texture.driver_id;
				texture.draw_tracker->texture_subresources =
					src_texture->draw_tracker->texture_subresources;
				texture.draw_tracker->texture_subresources.base_mipmap = p_mipmap;
				texture.draw_tracker->texture_subresources.mipmap_count = p_mipmaps;
				texture.draw_tracker->texture_subresources.base_layer = p_layer;
				texture.draw_tracker->texture_subresources.layer_count = texture.layers;
				texture.draw_tracker->texture_size = Size2i(texture.width, texture.height);
				texture.draw_tracker->texture_usage = texture.usage_flags;
				texture.draw_tracker->texture_slice_or_dirty_rect = texture.slice_rect;
				texture.draw_tracker->parent = src_texture->draw_tracker;
				(*src_texture->slice_trackers)[texture.slice_rect] = texture.draw_tracker;
			}
		}
	}

	RID id = data->texture_owner.make_rid(texture);

	if (!create_shared) {
		Texture* dst_texture = data->texture_owner.get_or_null(id);
		_texture_copy_shared(p_with_texture, src_texture, id, dst_texture);
	}

	_add_dependency(id, p_with_texture);

	return id;
}

Error RenderingDevice::screen_prepare_for_drawing(DisplayServerEnums::WindowID p_screen)
{
	ERR_RENDER_THREAD_GUARD_V(ERR_UNAVAILABLE);

	RenderingContextDriver::SurfaceID surface = data->context->surface_get_from_window(p_screen);

	ERR_FAIL_COND_V(surface == 0, ERR_INVALID_PARAMETER);

	HashMap<DisplayServerEnums::WindowID, RDD::SwapChainID>::ConstIterator sc_it =
		data->screen_swap_chains.find(p_screen);
	ERR_FAIL_COND_V_MSG(sc_it == data->screen_swap_chains.end(), ERR_INVALID_PARAMETER,
		"A swap chain was not created for the screen.");

	RDD::SwapChainID swap_chain = sc_it->value;

	data->screen_framebuffers.erase(p_screen);

	bool resize_required = false;
	RDD::FramebufferID framebuffer =
		data->driver->swap_chain_acquire_framebuffer(data->main_queue, swap_chain, resize_required);

	if (resize_required) {
		for (uint32_t i = 0; i < data->frames.size(); i++) {
			if (tuple_get<17>(data->frames[i])) {
				data->driver->fence_wait(tuple_get<16>(data->frames[i]));
				tuple_get<17>(data->frames[i]) = false;
			}
		}

		data->driver->swap_chain_resize(data->main_queue, swap_chain, 0);

		bool resize_still_required = false;
		framebuffer = data->driver->swap_chain_acquire_framebuffer(
			data->main_queue, swap_chain, resize_still_required);

		if (resize_still_required || framebuffer == RDD::FramebufferID()) {
			return ERR_BUSY;
		}
	}

	ERR_FAIL_COND_V_MSG(
		framebuffer == RDD::FramebufferID(), FAILED, "Unable to acquire framebuffer.");

	data->screen_framebuffers[p_screen] = framebuffer;

	return OK;
}

void RenderingDevice::draw_list_bind_index_array(DrawListID p_list, RID p_index_array)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->draw_list.active);

	if (data->draw_list.st_index_array == p_index_array) {
		return;
	}

	IndexArray* index_array = data->index_array_owner.get_or_null(p_index_array);
	ERR_FAIL_NULL(index_array);

	_check_transfer_worker_index_array(index_array);

	if (tuple_get<2>(*index_array) != nullptr) {
		data->draw_graph.add_draw_list_usage(
			tuple_get<2>(*index_array), RDG::RESOURCE_USAGE_INDEX_BUFFER_READ);
	}

	data->draw_graph.add_draw_list_bind_index_buffer(tuple_get<1>(*index_array), tuple_get<5>(*index_array),
		tuple_get<3>(*index_array) * (tuple_get<5>(*index_array) == RDC::INDEX_BUFFER_FORMAT_UINT16 ? 2 : 4));

	data->draw_list.val_index_array_count = tuple_get<4>(*index_array);
#ifdef DEBUG_ENABLED
	data->draw_list.val_index_array_max_index = tuple_get<0>(*index_array);
	data->draw_list.val_index_buffer_uses_restart_indices =
		tuple_get<6>(*index_array);
#endif

	data->draw_list.st_index_array = p_index_array;
}

void RenderingDevice::draw_list_bind_vertex_array(DrawListID p_list, RID p_vertex_array)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->draw_list.active);

	VertexArray* vertex_array = data->vertex_array_owner.get_or_null(p_vertex_array);
	ERR_FAIL_NULL(vertex_array);

	if (data->draw_list.st_vertex_array == p_vertex_array) {
		return;
	}

	_check_transfer_worker_vertex_array(vertex_array);

	data->draw_list.st_vertex_array = p_vertex_array;

#ifdef DEBUG_ENABLED
	data->draw_list.val_vertex_format = tuple_get<1>(*vertex_array);
	data->draw_list.val_vertex_max_instances_allowed = tuple_get<3>(*vertex_array);
#endif
	data->draw_list.val_vertex_array_size = tuple_get<2>(*vertex_array);

	data->draw_graph.add_draw_list_bind_vertex_buffers(
		tuple_get<4>(*vertex_array), tuple_get<6>(*vertex_array));

	for (int i = 0; i < tuple_get<5>(*vertex_array).size(); i++) {
		data->draw_graph.add_draw_list_usage(
			tuple_get<5>(*vertex_array)[i], RDG::RESOURCE_USAGE_VERTEX_BUFFER_READ);
	}
}

void RenderingDevice::draw_list_bind_vertex_buffers_format(DrawListID p_list,
	VertexFormatID p_vertex_format, uint32_t p_vertex_count, const Span<RID>& p_vertex_buffers,
	const Span<uint64_t>& p_offsets)
{
	ERR_RENDER_THREAD_GUARD();

	ERR_FAIL_COND(!data->draw_list.active);

	const VertexDescriptionCache* vertex_description;
	{
		MutexLock<Mutex> _thread_safe_method_lock(_thread_safe_mutex);
		vertex_description = data->vertex_formats.getptr(p_vertex_format);
	}
	ERR_FAIL_NULL_MSG(vertex_description, "Supplied vertex format does not exist.");

	Span<uint64_t> offsets_span = p_offsets;
	FixedVector<uint64_t, 32> offsets;
	if (offsets_span.is_empty()) {
		offsets.resize_initialized(p_vertex_buffers.size());
		offsets_span = offsets;
	}
	else {
		ERR_FAIL_COND_MSG(offsets_span.size() != p_vertex_buffers.size(),
			"Number of vertex buffer offsets (" + itos(offsets_span.size()) +
				") does not match number of vertex buffers (" + itos(p_vertex_buffers.size()) +
				").");
	}

	FixedVector<RDD::BufferID, 32> driver_buffers;
	driver_buffers.resize_initialized(p_vertex_buffers.size());

	FixedVector<RDG::ResourceTracker*, 32> draw_trackers;

#ifdef DEBUG_ENABLED
	uint32_t max_instances_allowed = 0xFFFFFFFF;
#endif

	for (uint32_t i = 0; i < p_vertex_buffers.size(); i++) {
		RID buffer_rid = p_vertex_buffers[i];
		if (buffer_rid.is_null()) {
			continue;
		}
		ERR_FAIL_COND_MSG(!data->vertex_buffer_owner.owns(buffer_rid),
			"Vertex buffer at index " + itos(i) + " is invalid.");

		Buffer* buffer = data->vertex_buffer_owner.get_or_null(buffer_rid);
		ERR_FAIL_NULL(buffer);

		_check_transfer_worker_buffer(buffer);

#ifdef DEBUG_ENABLED
		uint64_t binding_offset = offsets_span[i];
		ERR_FAIL_COND_MSG(binding_offset > buffer->size,
			"Vertex buffer offset for attachment (" + itos(i) + ") exceeds buffer size.");

		const RDC::VertexAttribute& attribute = vertex_description->first.first[i];
		uint32_t element_size = RDC::get_format_vertex_size(attribute.format);
		ERR_FAIL_COND_MSG(element_size == 0,
			"Vertex attribute format for attachment (" + itos(i) + ") is invalid.");

		uint64_t attribute_offset = binding_offset + attribute.offset;
		ERR_FAIL_COND_MSG(attribute_offset > buffer->size,
			"Vertex attribute offset for attachment (" + itos(i) + ") exceeds buffer size.");
		ERR_FAIL_COND_MSG(attribute_offset + element_size > buffer->size,
			"Vertex buffer (" + itos(i) + ") will read past the end of the buffer.");

		if (attribute.frequency == RDC::VERTEX_FREQUENCY_VERTEX) {
			ERR_FAIL_COND_MSG(p_vertex_count == 0,
				"Vertex count must be greater than 0 when binding vertex buffers.");

			uint64_t required_size = attribute_offset + element_size;
			if (p_vertex_count > 1) {
				required_size += uint64_t(attribute.stride) * (uint64_t(p_vertex_count) - 1);
			}

			ERR_FAIL_COND_MSG(required_size > buffer->size,
				"Vertex buffer (" + itos(i) + ") will read past the end of the buffer.");
		}
		else {
			uint64_t available = buffer->size - attribute_offset;
			ERR_FAIL_COND_MSG(available < element_size,
				"Vertex buffer (" + itos(i) + ") uses instancing, but it's just too small.");

			uint32_t instances_allowed =
				attribute.stride == 0 ? 0 : uint32_t(buffer->size / attribute.stride);
			max_instances_allowed = MIN(instances_allowed, max_instances_allowed);
		}
#endif

		driver_buffers[i] = buffer->driver_id;

		if (buffer->draw_tracker != nullptr) {
			draw_trackers.push_back(buffer->draw_tracker);
		}
	}

	data->draw_list.st_vertex_array = RID();

	data->draw_graph.add_draw_list_bind_vertex_buffers(driver_buffers, offsets_span);

	for (RDG::ResourceTracker* tracker : draw_trackers) {
		data->draw_graph.add_draw_list_usage(tracker, RDG::RESOURCE_USAGE_VERTEX_BUFFER_READ);
	}

	data->draw_list.val_vertex_array_size = p_vertex_count;

#ifdef DEBUG_ENABLED
	data->draw_list.val_vertex_format = p_vertex_format;
	data->draw_list.val_vertex_max_instances_allowed = max_instances_allowed;
#endif
}

RID RenderingDevice::shader_create_from_bytecode(
	const Vector<uint8_t>& p_shader_binary, RID p_placeholder)
{
	ERR_RENDER_THREAD_GUARD_V(RID());

	Ref<RenderingShaderContainer> container =
		data->driver->get_shader_container_format().create_container();
	bool ok = container->from_bytes(p_shader_binary);
	ERR_FAIL_COND_V_MSG(!ok, RID(), "Failed to parse shader container binary.");

	Vector<RDD::ImmutableSampler> immutable_samplers;
	RDD::ShaderID driver_id =
		data->driver->shader_create_from_container(container, immutable_samplers);
	ERR_FAIL_COND_V(!driver_id, RID());

	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	Shader shader;
	static_cast<RDC::ShaderReflection&>(shader) = container->get_shader_reflection();
	shader.name.clear();
	shader.name.append_utf8(container->shader_name);
	shader.driver_id = driver_id;
	shader.layout_hash = data->driver->shader_get_layout_hash(driver_id);
	shader.stage_bits = 0;

	shader.set_formats.resize(shader.uniform_sets.size());
	for (int i = 0; i < shader.uniform_sets.size(); i++) {
		uint32_t format_id = 0;
		if (shader.uniform_sets[i].size()) {
			shader.uniform_sets.write[i].sort();

			UniformSetFormat usf;
			usf.uniforms = shader.uniform_sets[i];
			if (data->uniform_set_format_cache.has(usf)) {
				format_id = data->uniform_set_format_cache[usf];
			}
			else {
				format_id = data->uniform_set_format_cache.size() + 1;
				data->uniform_set_format_cache[usf] = format_id;
			}
		}
		shader.set_formats.write[i] = format_id;
	}

	for (RDC::ShaderStage stage : shader.stages_vector) {
		switch (stage) {
		case RDC::SHADER_STAGE_VERTEX:
			shader.stage_bits |= RDD::PIPELINE_STAGE_VERTEX_SHADER_BIT;
			break;
		case RDC::SHADER_STAGE_FRAGMENT:
			shader.stage_bits |= RDD::PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
			break;
		case RDC::SHADER_STAGE_TESSELATION_CONTROL:
			shader.stage_bits |= RDD::PIPELINE_STAGE_TESSELLATION_CONTROL_SHADER_BIT;
			break;
		case RDC::SHADER_STAGE_TESSELATION_EVALUATION:
			shader.stage_bits |= RDD::PIPELINE_STAGE_TESSELLATION_EVALUATION_SHADER_BIT;
			break;
		case RDC::SHADER_STAGE_COMPUTE:
			shader.stage_bits |= RDD::PIPELINE_STAGE_COMPUTE_SHADER_BIT;
			break;
		case RDC::SHADER_STAGE_RAYGEN:
		case RDC::SHADER_STAGE_ANY_HIT:
		case RDC::SHADER_STAGE_CLOSEST_HIT:
		case RDC::SHADER_STAGE_MISS:
		case RDC::SHADER_STAGE_INTERSECTION:
			shader.stage_bits |= RDD::PIPELINE_STAGE_RAY_TRACING_SHADER_BIT;
			break;
		default:
			DEV_ASSERT(false && "Unknown shader stage.");
			break;
		}
	}

	if (p_placeholder.is_valid()) {
		Shader* existing = data->shader_owner.get_or_null(p_placeholder);
		ERR_FAIL_NULL_V(existing, RID());
		*existing = shader;
		return p_placeholder;
	}

	return data->shader_owner.make_rid(shader);
}

RenderingDevice::DrawListID RenderingDevice::draw_list_begin(RID p_framebuffer,
	uint32_t p_draw_flags, const Vector<Color>& p_clear_color_values, float p_clear_depth_value,
	uint32_t p_clear_stencil_value, const Rect2& p_region, uint32_t p_breadcrumb)
{
	ERR_RENDER_THREAD_GUARD_V(RDC::INVALID_ID);

	ERR_FAIL_COND_V_MSG(data->draw_list.active, RDC::INVALID_ID,
		"Only one draw list can be active at the same time.");

	Framebuffer* framebuffer = data->framebuffer_owner.get_or_null(p_framebuffer);
	ERR_FAIL_NULL_V(framebuffer, RDC::INVALID_ID);

	const FramebufferFormatKey* framebuffer_key;
	framebuffer_key = &data->framebuffer_formats[tuple_get<0>(*framebuffer)].first.first->key();

	Point2i viewport_offset;
	Point2i viewport_size = tuple_get<6>(*framebuffer);

	if (p_region != Rect2() &&
		p_region != Rect2(Vector2(), viewport_size)) { // Check custom region.
		Rect2i viewport(viewport_offset, viewport_size);
		Rect2i regioni = p_region;
		if (!((regioni.position.x >= viewport.position.x) &&
				(regioni.position.y >= viewport.position.y) &&
				((regioni.position.x + regioni.size.x) <=
					(viewport.position.x + viewport.size.x)) &&
				((regioni.position.y + regioni.size.y) <=
					(viewport.position.y + viewport.size.y)))) {
			ERR_FAIL_V_MSG(RDC::INVALID_ID, "When supplying a custom region, it must be contained "
											"within the framebuffer rectangle");
		}

		viewport_offset = regioni.position;
		viewport_size = regioni.size;
	}

	thread_local LocalVector<RDG::AttachmentOperation> operations;
	thread_local LocalVector<RDD::RenderPassClearValue> clear_values;
	thread_local LocalVector<RDG::ResourceTracker*> resource_trackers;
	thread_local LocalVector<RDG::ResourceUsage> resource_usages;
	uint32_t stages = 0;
	operations.resize(tuple_get<2>(*framebuffer).size());
	clear_values.resize(tuple_get<2>(*framebuffer).size());
	resource_trackers.clear();
	resource_usages.clear();

	uint32_t color_index = 0;
	for (int i = 0; i < tuple_get<2>(*framebuffer).size(); i++) {
		RID texture_rid = tuple_get<2>(*framebuffer)[i];
		Texture* texture = data->texture_owner.get_or_null(texture_rid);
		if (texture == nullptr) {
			operations[i] = RDG::ATTACHMENT_OPERATION_DEFAULT;
			clear_values[i] = RDD::RenderPassClearValue();
			continue;
		}

		// Clear the texture if the driver requires it during its first use.
		_texture_check_pending_clear(texture_rid, texture);

		// Indicate the texture will get modified for the shared texture fallback.
		_texture_update_shared_fallback(texture_rid, texture, true);

		RDG::AttachmentOperation operation = RDG::ATTACHMENT_OPERATION_DEFAULT;
		RDD::RenderPassClearValue clear_value;
		if (framebuffer_key->vrs_attachment == i &&
			(texture->usage_flags & RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT)) {
			resource_trackers.push_back(texture->draw_tracker);
			resource_usages.push_back(_vrs_usage_from_method(framebuffer_key->vrs_method));
			stages |= _vrs_stages_from_method(framebuffer_key->vrs_method);
		}
		else if (texture->usage_flags & RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT) {
			if (p_draw_flags & (DRAW_CLEAR_COLOR_0 << color_index)) {
				ERR_FAIL_COND_V_MSG((int)color_index >= p_clear_color_values.size(),
					RDC::INVALID_ID,
					vformat("Color texture (%d) was specified to be cleared but no color value was "
							"provided.",
						color_index));
				operation = RDG::ATTACHMENT_OPERATION_CLEAR;
				clear_value.color = p_clear_color_values[color_index];
			}
			else if (p_draw_flags & (DRAW_IGNORE_COLOR_0 << color_index)) {
				operation = RDG::ATTACHMENT_OPERATION_IGNORE;
			}

			resource_trackers.push_back(texture->draw_tracker);
			resource_usages.push_back(RDG::RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE);
			stages |= RDD::PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			color_index++;
		}
		else if (texture->usage_flags & (RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
											  RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT)) {
			if ((p_draw_flags & DRAW_CLEAR_DEPTH) || (p_draw_flags & DRAW_CLEAR_STENCIL)) {
				operation = RDG::ATTACHMENT_OPERATION_CLEAR;
				clear_value.depth = p_clear_depth_value;
				clear_value.stencil = p_clear_stencil_value;
			}
			else if ((p_draw_flags & DRAW_IGNORE_DEPTH) || (p_draw_flags & DRAW_IGNORE_STENCIL)) {
				operation = RDG::ATTACHMENT_OPERATION_IGNORE;
			}

			resource_trackers.push_back(texture->draw_tracker);
			resource_usages.push_back(RDG::RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE);
			stages |= RDD::PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
			stages |= RDD::PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		}

		operations[i] = operation;
		clear_values[i] = clear_value;
	}

	data->draw_graph.add_draw_list_begin(tuple_get<5>(*framebuffer),
		Rect2i(viewport_offset, viewport_size), operations, clear_values, stages, p_breadcrumb);
	data->draw_graph.add_draw_list_usages(resource_trackers, resource_usages);

	// Mark textures as bound.
	data->draw_list_bound_textures.clear();

	for (int i = 0; i < tuple_get<2>(*framebuffer).size(); i++) {
		Texture* texture = data->texture_owner.get_or_null(tuple_get<2>(*framebuffer)[i]);
		if (texture == nullptr) {
			continue;
		}

		texture->bound = true;
		data->draw_list_bound_textures.push_back(tuple_get<2>(*framebuffer)[i]);
	}

	_draw_list_start(Rect2i(viewport_offset, viewport_size));
#ifdef DEBUG_ENABLED
	data->draw_list_framebuffer_format = tuple_get<0>(*framebuffer);
#endif
	data->draw_list_current_subpass = 0;
	data->draw_list_subpass_count = framebuffer_key->passes.size();

	Rect2i viewport_rect(viewport_offset, viewport_size);
	data->draw_graph.add_draw_list_set_viewport(viewport_rect);
	data->draw_graph.add_draw_list_set_scissor(viewport_rect);

	return int64_t(ID_TYPE_DRAW_LIST) << ID_BASE_SHIFT;
}

void RenderingDevice::_texture_check_pending_clear(RID p_texture_rid, Texture* p_texture)
{
	DEV_ASSERT(p_texture != nullptr);

	if (!p_texture->pending_clear) {
		return;
	}

	bool clear = true;
	p_texture->pending_clear = false;

	if (p_texture->owner.is_valid()) {
		// Check the owner texture instead if it exists.
		p_texture_rid = p_texture->owner;
		p_texture = data->texture_owner.get_or_null(p_texture_rid);
		clear = p_texture->pending_clear;
	}

	if (p_texture != nullptr && clear) {
		if (p_texture->usage_flags & RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) {
			_texture_clear_depth_stencil(
				p_texture_rid, p_texture, 0.0f, 0, 0, p_texture->mipmaps, 0, p_texture->layers);
		}
		else {
			_texture_clear_color(
				p_texture_rid, p_texture, Color(), 0, p_texture->mipmaps, 0, p_texture->layers);
		}
		p_texture->pending_clear = false;
	}
}

void RenderingDevice::_texture_clear_depth_stencil(RID p_texture_rid, Texture* p_texture,
	float p_depth, uint8_t p_stencil, uint32_t p_base_mipmap, uint32_t p_mipmaps,
	uint32_t p_base_layer, uint32_t p_layers)
{
	_check_transfer_worker_texture(p_texture);

	RDD::TextureSubresourceRange range;

	if (RDC::format_has_depth(p_texture->format)) {
		range.aspect = Utils::set_flag(range.aspect, RDD::TEXTURE_ASPECT_DEPTH_BIT);
	}
	if (RDC::format_has_stencil(p_texture->format)) {
		range.aspect = Utils::set_flag(range.aspect, RDD::TEXTURE_ASPECT_STENCIL_BIT);
	}
	range.base_mipmap = p_texture->base_mipmap + p_base_mipmap;
	range.mipmap_count = p_mipmaps;
	range.base_layer = p_texture->base_layer + p_base_layer;
	range.layer_count = p_layers;

	// Indicate the texture will get modified for the shared texture fallback.
	_texture_update_shared_fallback(p_texture_rid, p_texture, true);

	if (_texture_make_mutable(p_texture, p_texture_rid)) {
		// The texture must be mutable to be used as a clear destination.
		data->draw_graph.add_synchronization();
	}

	data->draw_graph.add_texture_clear_depth_stencil(
		p_texture->driver_id, p_texture->draw_tracker, p_depth, p_stencil, range);
}


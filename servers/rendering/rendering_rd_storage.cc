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

			if ((int32_t)p_amount <= available_bytes) {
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

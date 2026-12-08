/**************************************************************************/
/*  rendering_rd_storage.cpp                                              */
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

#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/typedefs.h"
#include "core/version_generated.gen.h"
#include "core/os/memory.h"
#include "core/os/mutex.h"
#include "core/os/condition_variable.h"
#include "core/os/os.h"
#include "core/string/ustring.h"
#include "core/math/vector2.h"
#include "core/templates/rb_set.h"
#include "core/io/file_access.h"
#include "core/io/net_socket.h"
#include "core/io/packet_peer_dtls.h"
#include "core/io/packet_peer_udp.h"
#include "core/io/ip.h"
#include "servers/display/display_server.h"
#include "scene/main/scene_tree.h"

#include "servers/display/display_server.h"

#define ENABLE_SHADER_CACHE 1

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
			std::get<0>(chunk) = SHADER_STAGE_CHUNK_VERSION_DEFINES;
			push_chunk = true;
		}
		else if (l.begins_with("#GLOBALS")) {
			switch (p_stage_type) {
			case STAGE_TYPE_VERTEX:
				std::get<0>(chunk) = SHADER_STAGE_CHUNK_VERTEX_GLOBALS;
				break;
			case STAGE_TYPE_FRAGMENT:
				std::get<0>(chunk) = SHADER_STAGE_CHUNK_FRAGMENT_GLOBALS;
				break;
			case STAGE_TYPE_COMPUTE:
				std::get<0>(chunk) = SHADER_STAGE_CHUNK_COMPUTE_GLOBALS;
				break;
			case STAGE_TYPE_RAYGEN:
				std::get<0>(chunk) = SHADER_STAGE_CHUNK_RAYGEN_GLOBALS;
				break;
			case STAGE_TYPE_ANY_HIT:
				std::get<0>(chunk) = SHADER_STAGE_CHUNK_ANY_HIT_GLOBALS;
				break;
			case STAGE_TYPE_CLOSEST_HIT:
				std::get<0>(chunk) = SHADER_STAGE_CHUNK_CLOSEST_HIT_GLOBALS;
				break;
			case STAGE_TYPE_MISS:
				std::get<0>(chunk) = SHADER_STAGE_CHUNK_MISS_GLOBALS;
				break;
			case STAGE_TYPE_INTERSECTION:
				std::get<0>(chunk) = SHADER_STAGE_CHUNK_INTERSECTION_GLOBALS;
				break;
			default: {
			}
			}

			push_chunk = true;
		}
		else if (l.begins_with("#MATERIAL_UNIFORMS")) {
			std::get<0>(chunk) = SHADER_STAGE_CHUNK_MATERIAL_UNIFORMS;
			push_chunk = true;
		}
		else if (l.begins_with("#CODE")) {
			std::get<0>(chunk) = SHADER_STAGE_CHUNK_CODE;
			push_chunk = true;
			std::get<1>(chunk) =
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
				std::get<0>(text_chunk) = SHADER_STAGE_CHUNK_TEXT;
				std::get<2>(text_chunk) = text.utf8();
				stage_templates[p_stage_type].push_back(text_chunk);
				text = String();
			}
			stage_templates[p_stage_type].push_back(chunk);
		}
	}

	if (!text.is_empty()) {
		ShaderStageChunk text_chunk;
		std::get<0>(text_chunk) = SHADER_STAGE_CHUNK_TEXT;
		std::get<2>(text_chunk) = text.utf8();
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
	std::get<16>(version) = true;
	std::get<15>(version) = false;
	std::get<17>(version) = true;
	std::get<18>(version) = p_embedded;
	std::get<14>(version).clear();
	std::get<13>(version).clear();

	std::get<0>(version) = memnew(Mutex);
	RID rid = version_owner.make_rid(version);
	{
		MutexLock lock(versions_mutex);
		version_mutexes.insert(rid, std::get<0>(version));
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
	if (!std::get<14>(*p_version).is_empty()) {
		for (int i = 0; i < variant_defines.size(); i++) {
			if (std::get<14>(*p_version)[i].is_valid()) {
				RD::free_rid(std::get<14>(*p_version)[i]);
			}
		}

		std::get<14>(*p_version).clear();
		std::get<13>(*p_version).clear();
	}
}

void ShaderRD::_build_variant_code(StringBuilder& builder, uint32_t p_variant,
	const Version* p_version, const StageTemplate& p_template)
{
	for (const ShaderStageChunk& chunk : p_template) {
		switch (std::get<0>(chunk)) {
		case SHADER_STAGE_CHUNK_VERSION_DEFINES: {
			builder.append("\n"); // make sure defines begin at newline
			builder.append(general_defines.get_data());
			builder.append(std::get<1>(variant_defines[p_variant]).get_data());
			for (int j = 0; j < std::get<11>(*p_version).size(); j++) {
				builder.append(std::get<11>(*p_version)[j].get_data());
			}
			builder.append("\n"); // make sure defines begin at newline
			if (std::get<1>(*p_version).size()) {
				builder.append("#define MATERIAL_UNIFORMS_USED\n");
			}
			for (const KeyValue<String, CharString>& E : std::get<10>(*p_version)) {
				builder.append(String("#define ") + String(E.key) + "_CODE_USED\n");
			}
			builder.append(String("#define RENDER_DRIVER_") +
						   OS::get_current_rendering_driver_name().to_upper() + "\n");
			builder.append("#define samplerExternalOES sampler2D\n");
			builder.append("#define textureExternalOES texture2D\n");
		} break;
		case SHADER_STAGE_CHUNK_MATERIAL_UNIFORMS: {
			builder.append(
				std::get<1>(*p_version).get_data()); // uniforms (same for vertex and fragment)
		} break;
		case SHADER_STAGE_CHUNK_VERTEX_GLOBALS: {
			builder.append(std::get<2>(*p_version).get_data()); // vertex globals
		} break;
		case SHADER_STAGE_CHUNK_FRAGMENT_GLOBALS: {
			builder.append(std::get<4>(*p_version).get_data()); // fragment globals
		} break;
		case SHADER_STAGE_CHUNK_COMPUTE_GLOBALS: {
			builder.append(std::get<3>(*p_version).get_data()); // compute globals
		} break;
		case SHADER_STAGE_CHUNK_RAYGEN_GLOBALS: {
			builder.append(std::get<5>(*p_version).get_data()); // raygen globals
		} break;
		case SHADER_STAGE_CHUNK_ANY_HIT_GLOBALS: {
			builder.append(std::get<6>(*p_version).get_data()); // any_hit globals
		} break;
		case SHADER_STAGE_CHUNK_CLOSEST_HIT_GLOBALS: {
			builder.append(std::get<7>(*p_version).get_data()); // closest_hit globals
		} break;
		case SHADER_STAGE_CHUNK_MISS_GLOBALS: {
			builder.append(std::get<8>(*p_version).get_data()); // miss globals
		} break;
		case SHADER_STAGE_CHUNK_INTERSECTION_GLOBALS: {
			builder.append(std::get<9>(*p_version).get_data()); // intersection globals
		} break;
		case SHADER_STAGE_CHUNK_CODE: {
			if (std::get<10>(*p_version).has(std::get<1>(chunk))) {
				builder.append(std::get<10>(*p_version)[std::get<1>(chunk)].get_data());
			}
		} break;
		case SHADER_STAGE_CHUNK_TEXT: {
			builder.append(std::get<2>(chunk).get_data());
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

	if (std::get<16>(*version)) {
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

	MutexLock lock(*std::get<0>(*version));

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
	hash_build.append(std::get<1>(*p_version).get_data());
	hash_build.append("[vertex_globals]");
	hash_build.append(std::get<2>(*p_version).get_data());
	hash_build.append("[fragment_globals]");
	hash_build.append(std::get<4>(*p_version).get_data());
	hash_build.append("[compute_globals]");
	hash_build.append(std::get<3>(*p_version).get_data());
	hash_build.append("[raygen_globals]");
	hash_build.append(std::get<5>(*p_version).get_data());
	hash_build.append("[any_hit_globals]");
	hash_build.append(std::get<6>(*p_version).get_data());
	hash_build.append("[closest_hit_globals]");
	hash_build.append(std::get<7>(*p_version).get_data());
	hash_build.append("[miss_globals]");
	hash_build.append(std::get<8>(*p_version).get_data());
	hash_build.append("[intersection_globals]");
	hash_build.append(std::get<9>(*p_version).get_data());

	Vector<String> code_sections;
	for (const KeyValue<String, CharString>& E : std::get<10>(*p_version)) {
		code_sections.push_back(E.key);
	}
	code_sections.sort();

	for (int i = 0; i < code_sections.size(); i++) {
		hash_build.append(String("[code:") + String(code_sections[i]) + "]");
		hash_build.append(std::get<10>(*p_version)[code_sections[i]].get_data());
	}
	for (int i = 0; i < std::get<11>(*p_version).size(); i++) {
		hash_build.append("[custom_defines:" + itos(i) + "]");
		hash_build.append(std::get<11>(*p_version)[i].get_data());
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
		ShaderRD::save_shader_cache_bytes(group_to_variant_map[p_group], std::get<13>(*p_version));
	f->store_buffer(shader_cache_bytes);
}

void ShaderRD::_allocate_placeholders(Version* p_version, int p_group)
{
	ERR_FAIL_COND(std::get<14>(*p_version).is_empty());

	for (uint32_t i = 0; i < group_to_variant_map[p_group].size(); i++) {
		int variant_id = group_to_variant_map[p_group][i];
		RID shader = RD::shader_create_placeholder();
		{
			std::get<14>(*p_version).write[variant_id] = shader;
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
	std::get<10>(*p_version).clear();
	for (const KeyValue<String, String>& E : p_code) {
		std::get<10>(*p_version)[String(E.key.to_upper())] = E.value.utf8();
	}

	std::get<11>(*p_version).clear();
	for (const String& custom_define : p_custom_defines) {
		std::get<11>(*p_version).push_back(custom_define.utf8());
	}

	std::get<16>(*p_version) = true;
	if (std::get<17>(*p_version)) {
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

	MutexLock lock(*std::get<0>(*version));

	_compile_ensure_finished(version);

	std::get<2>(*version) = p_vertex_globals.utf8();
	std::get<4>(*version) = p_fragment_globals.utf8();
	std::get<1>(*version) = p_uniforms.utf8();

	_version_set(version, p_code, p_custom_defines);
}

void ShaderRD::version_set_compute_code(RID p_version, const HashMap<String, String>& p_code,
	const String& p_uniforms, const String& p_compute_globals,
	const Vector<String>& p_custom_defines)
{
	ERR_FAIL_COND(pipeline_type != RDC::PIPELINE_TYPE_COMPUTE);

	Version* version = version_owner.get_or_null(p_version);
	ERR_FAIL_NULL(version);

	MutexLock lock(*std::get<0>(*version));

	_compile_ensure_finished(version);

	std::get<3>(*version) = p_compute_globals.utf8();
	std::get<1>(*version) = p_uniforms.utf8();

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

	std::get<5>(*version) = p_raygen_globals.utf8();
	std::get<6>(*version) = p_any_hit_globals.utf8();
	std::get<7>(*version) = p_closest_hit_globals.utf8();
	std::get<8>(*version) = p_miss_globals.utf8();
	std::get<9>(*version) = p_intersection_globals.utf8();
	std::get<1>(*version) = p_uniforms.utf8();

	_version_set(version, p_code, p_custom_defines);
}

bool ShaderRD::version_is_valid(RID p_version)
{
	Version* version = version_owner.get_or_null(p_version);
	ERR_FAIL_NULL_V(version, false);

	MutexLock lock(*std::get<0>(*version));

	if (std::get<16>(*version)) {
		_initialize_version(version);
	}

	return std::get<15>(*version);
}

bool ShaderRD::version_free(RID p_version)
{
	if (version_owner.owns(p_version)) {
		{
			MutexLock lock(versions_mutex);
			version_mutexes.erase(p_version);
		}

		Version* version = version_owner.get_or_null(p_version);
		if (std::get<18>(*version)) {
			MutexLock lock(shader_versions_embedded_set_mutex);
			shader_versions_embedded_set.erase({this, p_version});
		}

		std::get<0>(*version)->lock();
		_clear_version(version);
		version_owner.free(p_version);
		std::get<0>(*version)->unlock();
		memdelete(std::get<0>(*version));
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
		std::get<0>(*version)->lock();
		if (!std::get<16>(*version) && !std::get<14>(*version).is_empty()) {
			CompileData compile_data(version, p_group);
			for (uint32_t i = 0; i < group_variants.size(); i++) {
				int vid = group_variants[i];
				if (std::get<14>(*version)[vid].is_valid() &&
					std::get<13>(*version)[vid].is_empty()) {
					_compile_variant(i, compile_data);
				}
			}
		}
		std::get<0>(*version)->unlock();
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
			hash_build.append(std::get<1>(variant_defines[E.value[i]]).get_data());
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
		variant_to_group.push_back(std::get<0>(p_variant_defines[i]));

		// Map variant array index to group id, so we can iterate over groups later.
		if (!group_to_variant_map.has(std::get<0>(p_variant_defines[i]))) {
			group_to_variant_map.insert(std::get<0>(p_variant_defines[i]), LocalVector<int>{});
		}
		group_to_variant_map[std::get<0>(p_variant_defines[i])].push_back(i);

		// Track max size.
		if (std::get<0>(p_variant_defines[i]) > max_group_id) {
			max_group_id = std::get<0>(p_variant_defines[i]);
		}
	}

	// Set all to groups to false, then enable those that should be default.
	group_enabled.resize_initialized(max_group_id + 1);
	bool* enabled_ptr = group_enabled.ptrw();
	for (int i = 0; i < p_variant_defines.size(); i++) {
		if (std::get<2>(p_variant_defines[i])) {
			enabled_ptr[std::get<0>(p_variant_defines[i])] = true;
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
		if (variants_enabled[variant_idx] && std::get<14>(*p_version)[variant_idx].is_null()) {
			all_ok = false;
			break;
		}
	}

	if (all_ok) {
		std::get<15>(*p_version) = true;
	}
}

void ShaderRD::_initialize_version(ShaderRD::Version* p_version)
{
	_clear_version(p_version);

	std::get<15>(*p_version) = true;
	std::get<16>(*p_version) = false;
	std::get<17>(*p_version) = false;

	std::get<14>(*p_version).resize_initialized(variant_defines.size());
	std::get<13>(*p_version).resize(variant_defines.size());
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
		std::get<14>(*p_data.first).write[variant] =
			RD::shader_create_from_bytecode(shader_data, std::get<14>(*p_data.first)[variant]);
		std::get<13>(*p_data.first).write[variant] = shader_data;
	}
}

#include "servers/display/display_server.h"

using namespace RendererRD;

_FORCE_INLINE_ static void _fill_std140_ubo_value(ShaderLanguage::DataType type,
	const Vector<ShaderLanguage::Scalar>& value, uint8_t* data, bool p_use_linear_color)
{
	switch (type) {
	case ShaderLanguage::TYPE_BOOL: {
		uint32_t* gui = (uint32_t*)data;
		gui[0] = value[0].boolean ? 1 : 0;
	} break;
	case ShaderLanguage::TYPE_BVEC2: {
		uint32_t* gui = (uint32_t*)data;
		gui[0] = value[0].boolean ? 1 : 0;
		gui[1] = value[1].boolean ? 1 : 0;

	} break;
	case ShaderLanguage::TYPE_BVEC3: {
		uint32_t* gui = (uint32_t*)data;
		gui[0] = value[0].boolean ? 1 : 0;
		gui[1] = value[1].boolean ? 1 : 0;
		gui[2] = value[2].boolean ? 1 : 0;

	} break;
	case ShaderLanguage::TYPE_BVEC4: {
		uint32_t* gui = (uint32_t*)data;
		gui[0] = value[0].boolean ? 1 : 0;
		gui[1] = value[1].boolean ? 1 : 0;
		gui[2] = value[2].boolean ? 1 : 0;
		gui[3] = value[3].boolean ? 1 : 0;

	} break;
	case ShaderLanguage::TYPE_INT: {
		int32_t* gui = (int32_t*)data;
		gui[0] = value[0].sint;

	} break;
	case ShaderLanguage::TYPE_IVEC2: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 2; i++) {
			gui[i] = value[i].sint;
		}

	} break;
	case ShaderLanguage::TYPE_IVEC3: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 3; i++) {
			gui[i] = value[i].sint;
		}

	} break;
	case ShaderLanguage::TYPE_IVEC4: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 4; i++) {
			gui[i] = value[i].sint;
		}

	} break;
	case ShaderLanguage::TYPE_UINT: {
		uint32_t* gui = (uint32_t*)data;
		gui[0] = value[0].uint;

	} break;
	case ShaderLanguage::TYPE_UVEC2: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 2; i++) {
			gui[i] = value[i].uint;
		}
	} break;
	case ShaderLanguage::TYPE_UVEC3: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 3; i++) {
			gui[i] = value[i].uint;
		}

	} break;
	case ShaderLanguage::TYPE_UVEC4: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 4; i++) {
			gui[i] = value[i].uint;
		}
	} break;
	case ShaderLanguage::TYPE_FLOAT: {
		float* gui = reinterpret_cast<float*>(data);
		gui[0] = value[0].real;

	} break;
	case ShaderLanguage::TYPE_VEC2: {
		float* gui = reinterpret_cast<float*>(data);

		for (int i = 0; i < 2; i++) {
			gui[i] = value[i].real;
		}

	} break;
	case ShaderLanguage::TYPE_VEC3: {
		Color c = Color(value[0].real, value[1].real, value[2].real);
		if (p_use_linear_color) {
			c = c.srgb_to_linear();
		}

		float* gui = reinterpret_cast<float*>(data);

		for (int i = 0; i < 3; i++) {
			gui[i] = c[i];
		}

	} break;
	case ShaderLanguage::TYPE_VEC4: {
		Color c = Color(value[0].real, value[1].real, value[2].real, value[3].real);
		if (p_use_linear_color) {
			c = c.srgb_to_linear();
		}

		float* gui = reinterpret_cast<float*>(data);

		for (int i = 0; i < 4; i++) {
			gui[i] = c[i];
		}
	} break;
	case ShaderLanguage::TYPE_MAT2: {
		float* gui = reinterpret_cast<float*>(data);

		// in std140 members of mat2 are treated as vec4s
		gui[0] = value[0].real;
		gui[1] = value[1].real;
		gui[2] = 0;
		gui[3] = 0;
		gui[4] = value[2].real;
		gui[5] = value[3].real;
		gui[6] = 0;
		gui[7] = 0;
	} break;
	case ShaderLanguage::TYPE_MAT3: {
		float* gui = reinterpret_cast<float*>(data);

		gui[0] = value[0].real;
		gui[1] = value[1].real;
		gui[2] = value[2].real;
		gui[3] = 0;
		gui[4] = value[3].real;
		gui[5] = value[4].real;
		gui[6] = value[5].real;
		gui[7] = 0;
		gui[8] = value[6].real;
		gui[9] = value[7].real;
		gui[10] = value[8].real;
		gui[11] = 0;
	} break;
	case ShaderLanguage::TYPE_MAT4: {
		float* gui = reinterpret_cast<float*>(data);

		for (int i = 0; i < 16; i++) {
			gui[i] = value[i].real;
		}
	} break;
	default: {
	}
	}
}

_FORCE_INLINE_ static void _fill_std140_ubo_empty(
	ShaderLanguage::DataType type, int p_array_size, uint8_t* data)
{
	if (p_array_size <= 0) {
		p_array_size = 1;
	}

	switch (type) {
	case ShaderLanguage::TYPE_BOOL:
	case ShaderLanguage::TYPE_INT:
	case ShaderLanguage::TYPE_UINT:
	case ShaderLanguage::TYPE_FLOAT: {
		memset(data, 0, 4 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_BVEC2:
	case ShaderLanguage::TYPE_IVEC2:
	case ShaderLanguage::TYPE_UVEC2:
	case ShaderLanguage::TYPE_VEC2: {
		memset(data, 0, 8 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_BVEC3:
	case ShaderLanguage::TYPE_IVEC3:
	case ShaderLanguage::TYPE_UVEC3:
	case ShaderLanguage::TYPE_VEC3: {
		memset(data, 0, 12 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_BVEC4:
	case ShaderLanguage::TYPE_IVEC4:
	case ShaderLanguage::TYPE_UVEC4:
	case ShaderLanguage::TYPE_VEC4: {
		memset(data, 0, 16 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_MAT2: {
		memset(data, 0, 32 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_MAT3: {
		memset(data, 0, 48 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_MAT4: {
		memset(data, 0, 64 * p_array_size);
	} break;

	default: {
	}
	}
}

void RendererRD::MaterialStorage::ShaderData::set_path_hint(const String& p_hint) { path = p_hint; }

void RendererRD::MaterialStorage::ShaderData::set_default_texture_parameter(
	const String& p_name, RID p_texture, int p_index)
{
	if (!p_texture.is_valid()) {
		if (default_texture_params.has(p_name) && default_texture_params[p_name].has(p_index)) {
			default_texture_params[p_name].erase(p_index);

			if (default_texture_params[p_name].is_empty()) {
				default_texture_params.erase(p_name);
			}
		}
	}
	else {
		if (!default_texture_params.has(p_name)) {
			default_texture_params[p_name] = HashMap<int, RID>();
		}
		default_texture_params[p_name][p_index] = p_texture;
	}
}



bool RendererRD::MaterialStorage::ShaderData::is_parameter_texture(const String& p_param) const
{
	if (!uniforms.has(p_param)) {
		return false;
	}

	return uniforms[p_param].is_texture();
}

RDC::PipelineColorBlendState::Attachment
RendererRD::MaterialStorage::ShaderData::blend_mode_to_blend_attachment(BlendMode p_mode)
{
	RDC::PipelineColorBlendState::Attachment attachment;

	switch (p_mode) {
	case BLEND_MODE_MIX: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	} break;
	case BLEND_MODE_ADD: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
	} break;
	case BLEND_MODE_SUB: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_REVERSE_SUBTRACT;
		attachment.color_blend_op = RDC::BLEND_OP_REVERSE_SUBTRACT;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
	} break;
	case BLEND_MODE_MUL: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_DST_COLOR;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ZERO;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_DST_ALPHA;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ZERO;
	} break;
	case BLEND_MODE_ALPHA_TO_COVERAGE: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ZERO;
	} break;
	case BLEND_MODE_PREMULTIPLIED_ALPHA: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	} break;
	case BLEND_MODE_DISABLED:
	default: {
		// Use default attachment values.
	} break;
	}

	return attachment;
}

bool RendererRD::MaterialStorage::ShaderData::blend_mode_uses_blend_alpha(BlendMode p_mode)
{
	switch (p_mode) {
	case BLEND_MODE_MIX:
		return false;
	case BLEND_MODE_ADD:
		return true;
	case BLEND_MODE_SUB:
		return true;
	case BLEND_MODE_MUL:
		return true;
	case BLEND_MODE_ALPHA_TO_COVERAGE:
		return false;
	case BLEND_MODE_PREMULTIPLIED_ALPHA:
		return true;
	case BLEND_MODE_DISABLED:
	default:
		return false;
	}
}

RendererRD::MaterialStorage::MaterialData::~MaterialData()
{
	if (global_buffer_E) {
		// unregister global buffers
		MaterialStorage::global_shader_uniforms.materials_using_buffer.erase(global_buffer_E);
	}

	if (global_texture_E) {
		// unregister global textures

		for (const KeyValue<String, uint64_t>& E : used_global_textures) {
			GlobalShaderUniforms::Variable* v =
				MaterialStorage::global_shader_uniforms.variables.getptr(E.key);
			if (v) {
				std::get<0>(*v).erase(self);
			}
		}
		// unregister material from those using global textures
		MaterialStorage::global_shader_uniforms.materials_using_texture.erase(global_texture_E);
	}

	for (int i = 0; i < 2; i++) {
		if (uniform_buffer[i].is_valid()) {
			RD::free_rid(uniform_buffer[i]);
		}
	}

	if (is_tex_blit) {
		free_parameters_uniform_set(tex_blit_uniform_set);
	}
}

RID RendererRD::MaterialStorage::MaterialData::get_default_texture_id(
	ShaderLanguage::DataType p_type, ShaderLanguage::ShaderNode::Uniform::Hint p_hint)
{
	RID rd_texture;

	switch (p_type) {
	case ShaderLanguage::TYPE_ISAMPLER2D:
	case ShaderLanguage::TYPE_USAMPLER2D:
	case ShaderLanguage::TYPE_SAMPLER2D: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			rd_texture =
				RendererRD::TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_TRANSPARENT);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_ANISOTROPY: {
			rd_texture =
				RendererRD::TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_ANISO);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_NORMAL: {
			rd_texture =
				RendererRD::TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_NORMAL);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_ROUGHNESS_NORMAL: {
			rd_texture =
				RendererRD::TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_NORMAL);
		} break;
		default: {
			rd_texture =
				RendererRD::TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
		} break;
		}
	} break;

	case ShaderLanguage::TYPE_SAMPLERCUBE: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_TRANSPARENT);
		} break;
		default: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_WHITE);
		} break;
		}
	} break;
	case ShaderLanguage::TYPE_SAMPLERCUBEARRAY: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_WHITE: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_WHITE);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_TRANSPARENT);
		} break;
		default: { // previously this only had the black texture available. Keeping black as the
				   // default to minimize breaking anything.
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_BLACK);
		} break;
		}
	} break;

	case ShaderLanguage::TYPE_ISAMPLER3D:
	case ShaderLanguage::TYPE_USAMPLER3D:
	case ShaderLanguage::TYPE_SAMPLER3D: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_3D_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_3D_TRANSPARENT);
		} break;
		default: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		} break;
		}
	} break;

	case ShaderLanguage::TYPE_ISAMPLER2DARRAY:
	case ShaderLanguage::TYPE_USAMPLER2DARRAY:
	case ShaderLanguage::TYPE_SAMPLER2DARRAY: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_TRANSPARENT);
		} break;
		default: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
		} break;
		}
	} break;

	default: {
	}
	}

	return rd_texture;
}

void RendererRD::MaterialStorage::MaterialData::free_parameters_uniform_set(RID p_uniform_set)
{
	if (p_uniform_set.is_valid() && RD::uniform_set_is_valid(p_uniform_set)) {
		RD::uniform_set_set_invalidation_callback(p_uniform_set, nullptr, nullptr);
		RD::free_rid(p_uniform_set);
	}
}

void RendererRD::MaterialStorage::MaterialData::set_as_used()
{
	for (int i = 0; i < render_target_cache.size(); i++) {
		render_target_cache[i]->was_used = true;
	}
}

bool RendererRD::MaterialStorage::ShaderData::is_animated() const { return false; }

bool RendererRD::MaterialStorage::ShaderData::casts_shadows() const { return false; }

RenderingServerTypes::ShaderNativeSourceCode
RendererRD::MaterialStorage::ShaderData::get_native_source_code() const
{
	switch (shader_type) {
	case SHADER_TYPE_TEXTURE_BLIT:
		return TextureStorage::tex_blit_shader.version_get_native_source_code(version);
	case SHADER_TYPE_SKY:
		return RendererSceneRenderRD::data->sky.sky_shader.version_get_native_source_code(version);
	case SHADER_TYPE_FOG:
		return Fog::volumetric_fog_shader.version_get_native_source_code(version);
	case SHADER_TYPE_PARTICLES:
		return ParticlesStorage::particles_shader.version_get_native_source_code(version);
	default:
		return RenderingServerTypes::ShaderNativeSourceCode();
	}
}

Pair<ShaderRD*, RID> RendererRD::MaterialStorage::ShaderData::get_native_shader_and_version() const
{
	switch (shader_type) {
	case SHADER_TYPE_TEXTURE_BLIT:
		return {&TextureStorage::tex_blit_shader, version};
	case SHADER_TYPE_SKY:
		return {&RendererSceneRenderRD::data->sky.sky_shader, version};
	case SHADER_TYPE_FOG:
		return {&Fog::volumetric_fog_shader, version};
	case SHADER_TYPE_PARTICLES:
		return {&ParticlesStorage::particles_shader, version};
	default:
		return {nullptr, RID()};
	}
}

RendererRD::MaterialStorage::ShaderData::~ShaderData()
{
	switch (shader_type) {
	case SHADER_TYPE_TEXTURE_BLIT:
		if (version.is_valid()) {
			TextureStorage::tex_blit_shader.version_free(version);
		}
		break;
	case SHADER_TYPE_SKY:
		ERR_FAIL_NULL(RendererSceneRenderRD::data);
		for (int i = 0; i < 9; i++) {
			pipelines[i].clear();
		}
		if (version.is_valid()) {
			RendererSceneRenderRD::data->sky.sky_shader.version_free(version);
		}
		break;
	case SHADER_TYPE_FOG:
		pipeline.free();
		if (version.is_valid()) {
			Fog::volumetric_fog_shader.version_free(version);
		}
		break;
	case SHADER_TYPE_PARTICLES:
		pipeline.free();
		if (version.is_valid()) {
			ParticlesStorage::particles_shader.version_free(version);
		}
		break;
	default:
		break;
	}
}

RendererRD::MaterialStorage::ShaderData* RendererRD::MaterialStorage::_create_tex_blit_shader_func()
{
	return memnew(MaterialStorage::ShaderData(SHADER_TYPE_TEXTURE_BLIT));
}

RendererRD::MaterialStorage::MaterialData* RendererRD::MaterialStorage::_create_tex_blit_material_func(
	MaterialStorage::ShaderData* p_shader)
{
	MaterialStorage::MaterialData* material_data = memnew(MaterialStorage::MaterialData);
	material_data->is_tex_blit = true;
	material_data->tex_blit_shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

template void Samplers::append_uniforms(
	LocalVector<RD::Uniform>& p_uniforms, int p_first_index) const;

template void Samplers::append_uniforms(Vector<RD::Uniform>& p_uniforms, int p_first_index) const;

template <typename Collection>
void Samplers::append_uniforms(Collection& p_uniforms, int p_first_index) const
{
	// Binding ids are aligned with samplers_inc.glsl.
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 0,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST][RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 1,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR][RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 2,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 3,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 4,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 5,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 6,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST][RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 7,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR][RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 8,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 9,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 10,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 11,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
}

bool Samplers::is_valid() const { return rids[1][1].is_valid(); }

bool Samplers::is_null() const { return rids[1][1].is_null(); }

bool RendererRD::MaterialStorage::free(RID p_rid)
{
	if (owns_shader(p_rid)) {
		shader_free(p_rid);
		return true;
	}
	else if (owns_material(p_rid)) {
		material_free(p_rid);
		return true;
	}

	return false;
}

int32_t RendererRD::MaterialStorage::_global_shader_uniform_allocate(uint32_t p_elements)
{
	int32_t idx = 0;
	while (idx + p_elements <= global_shader_uniforms.buffer_size) {
		if (global_shader_uniforms.buffer_usage[idx] == 0) {
			bool valid = true;
			for (uint32_t i = 1; i < p_elements; i++) {
				if (global_shader_uniforms.buffer_usage[idx + i] > 0) {
					valid = false;
					idx += i + global_shader_uniforms.buffer_usage[idx + i];
					break;
				}
			}

			if (!valid) {
				continue; // if not valid, idx is in new position
			}

			return idx;
		}
		else {
			idx += global_shader_uniforms.buffer_usage[idx];
		}
	}

	return -1;
}

void RendererRD::MaterialStorage::_global_shader_uniform_mark_buffer_dirty(int32_t p_index, int32_t p_elements)
{
	int32_t prev_chunk = -1;

	for (int32_t i = 0; i < p_elements; i++) {
		int32_t chunk = (p_index + i) / GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE;
		if (chunk != prev_chunk) {
			if (!global_shader_uniforms.buffer_dirty_regions[chunk]) {
				global_shader_uniforms.buffer_dirty_regions[chunk] = true;
				global_shader_uniforms.buffer_dirty_region_count++;
			}
		}

		prev_chunk = chunk;
	}
}

void RendererRD::MaterialStorage::global_shader_parameter_remove(const String& p_name)
{
	if (!global_shader_uniforms.variables.has(p_name)) {
		return;
	}
	const GlobalShaderUniforms::Variable& gv = global_shader_uniforms.variables[p_name];

	if (std::get<2>(gv) >= 0) {
		global_shader_uniforms.buffer_usage[std::get<2>(gv)] = 0;
		global_shader_uniforms.must_update_buffer_materials = true;
	}
	else {
		global_shader_uniforms.must_update_texture_materials = true;
	}

	global_shader_uniforms.variables.erase(p_name);
}

Vector<String> RendererRD::MaterialStorage::global_shader_parameter_get_list()
{
	if (!Engine::is_editor_hint()) {
		ERR_FAIL_V_MSG(Vector<String>(), "This function should never be used outside the "
											 "editor, it can severely damage performance.");
	}

	Vector<String> names;
	for (const KeyValue<String, GlobalShaderUniforms::Variable>& E :
		global_shader_uniforms.variables) {
		names.push_back(E.key);
	}
	names.sort();
	return names;
}

RSE::GlobalShaderParameterType RendererRD::MaterialStorage::global_shader_parameter_get_type_internal(
	const String& p_name)
{
	if (!global_shader_uniforms.variables.has(p_name)) {
		return RSE::GLOBAL_VAR_TYPE_MAX;
	}

	return std::get<1>(global_shader_uniforms.variables[p_name]);
}

RSE::GlobalShaderParameterType RendererRD::MaterialStorage::global_shader_parameter_get_type(
	const String& p_name)
{
	if (!Engine::is_editor_hint()) {
		ERR_FAIL_V_MSG(RSE::GLOBAL_VAR_TYPE_MAX, "This function should never be used outside the "
												 "editor, it can severely damage performance.");
	}

	return global_shader_parameter_get_type_internal(p_name);
}

void RendererRD::MaterialStorage::global_shader_parameters_clear()
{
	global_shader_uniforms.variables.clear(); // not right but for now enough
}

RID RendererRD::MaterialStorage::global_shader_uniforms_get_storage_buffer()
{
	return global_shader_uniforms.buffer;
}

int32_t RendererRD::MaterialStorage::global_shader_parameters_instance_allocate(RID p_instance)
{
	ERR_FAIL_COND_V(global_shader_uniforms.instance_buffer_pos.has(p_instance), -1);
	int32_t pos = _global_shader_uniform_allocate(ShaderLanguage::MAX_INSTANCE_UNIFORM_INDICES);
	global_shader_uniforms.instance_buffer_pos[p_instance] = pos; // save anyway
	ERR_FAIL_COND_V_MSG(pos < 0, -1,
		"Too many instances using shader instance variables. Increase buffer size in Project "
		"Settings.");
	global_shader_uniforms.buffer_usage[pos] =
		ShaderLanguage::MAX_INSTANCE_UNIFORM_INDICES;
	return pos;
}

void RendererRD::MaterialStorage::global_shader_parameters_instance_free(RID p_instance)
{
	ERR_FAIL_COND(!global_shader_uniforms.instance_buffer_pos.has(p_instance));
	int32_t pos = global_shader_uniforms.instance_buffer_pos[p_instance];
	if (pos >= 0) {
		global_shader_uniforms.buffer_usage[pos] = 0;
	}
	global_shader_uniforms.instance_buffer_pos.erase(p_instance);
}

void RendererRD::MaterialStorage::_update_global_shader_uniforms()
{
	if (global_shader_uniforms.buffer_dirty_region_count > 0) {
		uint32_t total_regions = 1 + (global_shader_uniforms.buffer_size /
										 GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE);
		if (total_regions / global_shader_uniforms.buffer_dirty_region_count <= 4) {
			// 25% of regions dirty, just update all buffer
			memset(global_shader_uniforms.buffer_dirty_regions, 0, sizeof(bool) * total_regions);
		}
		else {
			uint32_t region_byte_size = sizeof(GlobalShaderUniforms::Value) *
										GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE;

			for (uint32_t i = 0; i < total_regions; i++) {
				if (global_shader_uniforms.buffer_dirty_regions[i]) {
					global_shader_uniforms.buffer_dirty_regions[i] = false;
				}
			}
		}

		global_shader_uniforms.buffer_dirty_region_count = 0;
	}

	if (global_shader_uniforms.must_update_buffer_materials) {
		// only happens in the case of a buffer variable added or removed,
		// so not often.
		for (const RID& E : global_shader_uniforms.materials_using_buffer) {
			Material* material = MaterialStorage::get_material(E);
			ERR_CONTINUE(!material); // wtf

			MaterialStorage::_material_queue_update(material, true, false);
		}

		global_shader_uniforms.must_update_buffer_materials = false;
	}

	if (global_shader_uniforms.must_update_texture_materials) {
		// only happens in the case of a buffer variable added or removed,
		// so not often.
		for (const RID& E : global_shader_uniforms.materials_using_texture) {
			Material* material = MaterialStorage::get_material(E);
			ERR_CONTINUE(!material); // wtf

			MaterialStorage::_material_queue_update(material, false, true);
		}

		global_shader_uniforms.must_update_texture_materials = false;
	}
}

RID RendererRD::MaterialStorage::shader_allocate() { return shader_owner.allocate_rid(); }

void RendererRD::MaterialStorage::shader_initialize(RID p_rid, bool p_embedded)
{
	Shader shader;
	std::get<0>(shader) = memnew(Mutex);
	std::get<1>(shader) = nullptr;
	std::get<4>(shader) = SHADER_TYPE_MAX;
	std::get<7>(shader) = p_embedded;

	shader_owner.initialize_rid(p_rid, shader);

	if (p_embedded) {
		// Add to the global embedded set.
		MutexLock lock(embedded_set_mutex);
		embedded_set.insert(p_rid);
	}
}

void RendererRD::MaterialStorage::shader_free(RID p_rid)
{
	Shader* shader = shader_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(shader);

	{
		MutexLock lock(*std::get<0>(*shader));

		// make material unreference this
		while (std::get<6>(*shader).size()) {
			material_set_shader((*std::get<6>(*shader).begin())->self, RID());
		}

		// clear data if exists
		if (std::get<1>(*shader)) {
			if (std::get<4>(*shader) == SHADER_TYPE_3D) {
				Pair<ShaderRD*, RID> native = std::get<1>(*shader)->get_native_shader_and_version();
				std::get<1>(*shader)->set_code(String());
				if (native.first && native.second.is_valid()) {
					native.first->version_free(native.second);
				}
			}
			memdelete(std::get<1>(*shader));
		}
	}

	if (std::get<7>(*shader)) {
		// Remove from the global embedded set.
		MutexLock lock(embedded_set_mutex);
		embedded_set.erase(p_rid);
	}

	memdelete(std::get<0>(*shader));

	shader_owner.free(p_rid);
}

void RendererRD::MaterialStorage::shader_set_code(RID p_shader, const String& p_code)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL(shader);

	MutexLock lock(*std::get<0>(*shader));

	std::get<2>(*shader) = p_code;
	String mode_string = ShaderLanguage::get_shader_type(p_code);

	ShaderType new_type;
	if (mode_string == "canvas_item") {
		new_type = SHADER_TYPE_2D;
	}
	else if (mode_string == "particles") {
		new_type = SHADER_TYPE_PARTICLES;
	}
	else if (mode_string == "spatial") {
		new_type = SHADER_TYPE_3D;
	}
	else if (mode_string == "sky") {
		new_type = SHADER_TYPE_SKY;
	}
	else if (mode_string == "fog") {
		new_type = SHADER_TYPE_FOG;
	}
	else if (mode_string == "texture_blit") {
		new_type = SHADER_TYPE_TEXTURE_BLIT;
	}
	else {
		new_type = SHADER_TYPE_MAX;
	}

	if (new_type != std::get<4>(*shader)) {
		if (std::get<1>(*shader)) {
			memdelete(std::get<1>(*shader));
			std::get<1>(*shader) = nullptr;
		}

		for (Material* E : std::get<6>(*shader)) {
			Material* material = E;
			material->shader_type = new_type;
			if (material->data) {
				memdelete(material->data);
				material->data = nullptr;
			}
		}

		std::get<4>(*shader) = new_type;

		if (new_type < SHADER_TYPE_MAX && shader_data_request_func[new_type]) {
			std::get<1>(*shader) = shader_data_request_func[new_type]();
		}
		else {
			std::get<4>(*shader) = SHADER_TYPE_MAX; // invalid
		}

		for (Material* E : std::get<6>(*shader)) {
			Material* material = E;
			if (std::get<1>(*shader)) {
				material->data = material_get_data_request_function(new_type)(std::get<1>(*shader));
				material->data->self = material->self;
				material->data->set_next_pass(material->next_pass);
				material->data->set_render_priority(material->priority);
			}
			material->shader_type = new_type;
		}

		if (std::get<1>(*shader)) {
			for (const KeyValue<String, HashMap<int, RID>>& E :
				std::get<5>(*shader)) {
				for (const KeyValue<int, RID>& E2 : E.value) {
					std::get<1>(*shader)->set_default_texture_parameter(E.key, E2.value, E2.key);
				}
			}
		}
	}

	if (std::get<1>(*shader)) {
		std::get<1>(*shader)->set_path_hint(std::get<3>(*shader));
		std::get<1>(*shader)->set_code(p_code);
	}

	for (Material* E : std::get<6>(*shader)) {
		Material* material = E;
		material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
		_material_queue_update(material, true, true);
	}
}

void RendererRD::MaterialStorage::shader_set_path_hint(RID p_shader, const String& p_path)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL(shader);

	std::get<3>(*shader) = p_path;
	if (std::get<1>(*shader)) {
		std::get<1>(*shader)->set_path_hint(p_path);
	}
}

String RendererRD::MaterialStorage::shader_get_code(RID p_shader)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, String());
	return std::get<2>(*shader);
}

void RendererRD::MaterialStorage::shader_set_default_texture_parameter(
	RID p_shader, const String& p_name, RID p_texture, int p_index)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL(shader);

	if (p_texture.is_valid() && TextureStorage::owns_texture(p_texture)) {
		if (!std::get<5>(*shader).has(p_name)) {
			std::get<5>(*shader)[p_name] = HashMap<int, RID>();
		}
		std::get<5>(*shader)[p_name][p_index] = p_texture;
	}
	else {
		if (std::get<5>(*shader).has(p_name) &&
			std::get<5>(*shader)[p_name].has(p_index)) {
			std::get<5>(*shader)[p_name].erase(p_index);

			if (std::get<5>(*shader)[p_name].is_empty()) {
				std::get<5>(*shader).erase(p_name);
			}
		}
	}
	if (std::get<1>(*shader)) {
		std::get<1>(*shader)->set_default_texture_parameter(p_name, p_texture, p_index);
	}

	{
		MutexLock lock(*std::get<0>(*shader));

		for (Material* E : std::get<6>(*shader)) {
			Material* material = E;
			_material_queue_update(material, false, true);
		}
	}
}

RID RendererRD::MaterialStorage::shader_get_default_texture_parameter(
	RID p_shader, const String& p_name, int p_index)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, RID());
	if (std::get<5>(*shader).has(p_name) &&
		std::get<5>(*shader)[p_name].has(p_index)) {
		return std::get<5>(*shader)[p_name][p_index];
	}

	return RID();
}

void RendererRD::MaterialStorage::shader_set_data_request_function(
	ShaderType p_shader_type, ShaderDataRequestFunction p_function)
{
	ERR_FAIL_INDEX(p_shader_type, SHADER_TYPE_MAX);
	shader_data_request_func[p_shader_type] = p_function;
}

RendererRD::MaterialStorage::ShaderData* RendererRD::MaterialStorage::shader_get_data(RID p_shader)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, nullptr);
	return std::get<1>(*shader);
}

RenderingServerTypes::ShaderNativeSourceCode RendererRD::MaterialStorage::shader_get_native_source_code(
	RID p_shader)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, RenderingServerTypes::ShaderNativeSourceCode());
	if (std::get<1>(*shader)) {
		return std::get<1>(*shader)->get_native_source_code();
	}
	return RenderingServerTypes::ShaderNativeSourceCode();
}

void RendererRD::MaterialStorage::shader_embedded_set_lock() { embedded_set_mutex.lock(); }

const HashSet<RID>& RendererRD::MaterialStorage::shader_embedded_set_get() { return embedded_set; }

void RendererRD::MaterialStorage::shader_embedded_set_unlock() { embedded_set_mutex.unlock(); }

void RendererRD::MaterialStorage::_material_uniform_set_erased(void* p_material)
{
	RID rid = *(RID*)p_material;
	Material* material = MaterialStorage::get_material(rid);
	if (material) {
		if (material->data) {
			// Uniform set may be gone because a dependency was erased. This happens
			// if a texture is deleted, so re-create it.
			MaterialStorage::_material_queue_update(material, false, true);
		}
		material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
	}
}

void RendererRD::MaterialStorage::_material_queue_update(Material* material, bool p_uniform, bool p_texture)
{
	MutexLock lock(material_update_list_mutex);
	material->uniform_dirty = material->uniform_dirty || p_uniform;
	material->texture_dirty = material->texture_dirty || p_texture;

	if (material->update_element.in_list()) {
		return;
	}

	material_update_list.add(&material->update_element);
}

RID RendererRD::MaterialStorage::material_allocate() { return material_owner.allocate_rid(); }

void RendererRD::MaterialStorage::material_initialize(RID p_rid)
{
	material_owner.initialize_rid(p_rid);
	Material* material = material_owner.get_or_null(p_rid);
	material->self = p_rid;
}

void RendererRD::MaterialStorage::material_set_shader(RID p_material, RID p_shader)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);

	if (material->data) {
		memdelete(material->data);
		material->data = nullptr;
	}

	if (material->shader) {
		{
			MutexLock lock(*std::get<0>(*material->shader));
			std::get<6>(*material->shader).erase(material);
		}

		material->shader = nullptr;
		material->shader_type = SHADER_TYPE_MAX;
	}

	if (p_shader.is_null()) {
		material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
		material->shader_id = 0;
		return;
	}

	Shader* shader = get_shader(p_shader);
	ERR_FAIL_NULL(shader);

	MutexLock lock(*std::get<0>(*shader));

	material->shader = shader;
	material->shader_type = std::get<4>(*shader);
	material->shader_id = p_shader.get_local_index();
	std::get<6>(*shader).insert(material);

	if (std::get<4>(*shader) == SHADER_TYPE_MAX) {
		return;
	}

	ERR_FAIL_NULL(std::get<1>(*shader));

	material->data = material_data_request_func[std::get<4>(*shader)](std::get<1>(*shader));
	material->data->self = p_material;
	material->data->set_next_pass(material->next_pass);
	material->data->set_render_priority(material->priority);
	// updating happens later
	material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
	_material_queue_update(material, true, true);
}

RendererRD::MaterialStorage::ShaderData* RendererRD::MaterialStorage::material_get_shader_data(RID p_material)
{
	const MaterialStorage::Material* material = MaterialStorage::get_material(p_material);
	if (material && material->shader && std::get<1>(*material->shader)) {
		return std::get<1>(*material->shader);
	}

	return nullptr;
}

void RendererRD::MaterialStorage::material_set_next_pass(RID p_material, RID p_next_material)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);

	if (material->next_pass == p_next_material) {
		return;
	}

	material->next_pass = p_next_material;
	if (material->data) {
		material->data->set_next_pass(p_next_material);
	}

	material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
}

void RendererRD::MaterialStorage::material_set_render_priority(RID p_material, int priority)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);
	material->priority = priority;
	if (material->data) {
		material->data->set_render_priority(priority);
	}
	material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
}

bool RendererRD::MaterialStorage::material_is_animated(RID p_material)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL_V(material, false);
	if (material->shader && std::get<1>(*material->shader)) {
		if (std::get<1>(*material->shader)->is_animated()) {
			return true;
		}
		else if (material->next_pass.is_valid()) {
			return material_is_animated(material->next_pass);
		}
	}
	return false; // by default nothing is animated
}

bool RendererRD::MaterialStorage::material_casts_shadows(RID p_material)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL_V(material, true);
	if (material->shader && std::get<1>(*material->shader)) {
		if (std::get<1>(*material->shader)->casts_shadows()) {
			return true;
		}
		else if (material->next_pass.is_valid()) {
			return material_casts_shadows(material->next_pass);
		}
	}
	return true; // by default everything casts shadows
}

RSE::CullMode RendererRD::MaterialStorage::material_get_cull_mode(RID p_material)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL_V(material, RSE::CULL_MODE_DISABLED);
	ERR_FAIL_NULL_V(material->shader, RSE::CULL_MODE_DISABLED);
	if (std::get<4>(*material->shader) == ShaderType::SHADER_TYPE_3D && std::get<1>(*material->shader)) {
		RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData* sd_clustered =
			dynamic_cast<
				RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData*>(
				std::get<1>(*material->shader));
		if (sd_clustered) {
			return (RSE::CullMode)sd_clustered->cull_mode;
		}

		RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData* sd_mobile =
			dynamic_cast<RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData*>(
				std::get<1>(*material->shader));
		if (sd_mobile) {
			return (RSE::CullMode)sd_mobile->cull_mode;
		}
	}
	return RSE::CULL_MODE_DISABLED;
}

void RendererRD::MaterialStorage::material_set_param_ubo(
	RID p_material, const uint8_t* p_data, uint32_t p_size)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);
	ERR_FAIL_COND(p_data == nullptr || p_size == 0);
	ERR_FAIL_NULL(material->data);

	uint32_t alloc_size = (p_size + 15u) & ~15u;
	RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData* sd_clustered =
		nullptr;
	RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData* sd_mobile = nullptr;
	if (material->shader_type == ShaderType::SHADER_TYPE_3D && material->shader &&
		std::get<1>(*material->shader)) {
		sd_clustered = dynamic_cast<
			RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData*>(
			std::get<1>(*material->shader));
		if (sd_clustered && sd_clustered->ubo_size > alloc_size) {
			alloc_size = (sd_clustered->ubo_size + 15u) & ~15u;
		}
		if (!sd_clustered) {
			sd_mobile = dynamic_cast<
				RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData*>(
				std::get<1>(*material->shader));
			if (sd_mobile && sd_mobile->ubo_size > alloc_size) {
				alloc_size = (sd_mobile->ubo_size + 15u) & ~15u;
			}
		}
	}

	bool buffer_recreated = false;
	if (material->data->ubo_data[0].size() != (int)alloc_size ||
		material->data->uniform_buffer[0].is_null()) {
		if (material->data->uniform_buffer[0].is_valid()) {
			RD::free_rid(material->data->uniform_buffer[0]);
			material->data->uniform_buffer[0] = RID();
		}
		material->data->ubo_data[0].resize_initialized(alloc_size);
		memset(material->data->ubo_data[0].ptrw(), 0, alloc_size);
		memcpy(material->data->ubo_data[0].ptrw(), p_data, p_size);
		material->data->uniform_buffer[0] =
			RD::uniform_buffer_create(alloc_size, material->data->ubo_data[0]);
		buffer_recreated = true;
	}
	else if (memcmp(material->data->ubo_data[0].ptr(), p_data, p_size) != 0) {
		memcpy(material->data->ubo_data[0].ptrw(), p_data, p_size);
		RD::buffer_update(material->data->uniform_buffer[0], 0, p_size, p_data);
	}

	constexpr uint32_t SPATIAL_MATERIAL_UNIFORM_SET = 3;
	if (sd_clustered && sd_clustered->ubo_size > 0) {
		RendererSceneRenderImplementation::SceneShaderForwardClustered::MaterialData* md =
			static_cast<
				RendererSceneRenderImplementation::SceneShaderForwardClustered::MaterialData*>(
				material->data);
		if (buffer_recreated || md->uniform_set.is_null() ||
			!RD::uniform_set_is_valid(md->uniform_set)) {
			if (md->uniform_set.is_valid()) {
				md->free_parameters_uniform_set(md->uniform_set);
				md->uniform_set = RID();
			}
			uint32_t pass_flags = sd_clustered->uses_alpha_pass()
				? RendererSceneRenderImplementation::SceneShaderForwardClustered::
					  PIPELINE_COLOR_PASS_FLAG_TRANSPARENT
				: 0;
			RID shader_rd = sd_clustered->get_shader_variant(
				RendererSceneRenderImplementation::SceneShaderForwardClustered::
					PIPELINE_VERSION_COLOR_PASS,
				pass_flags, false);
			if (shader_rd.is_valid()) {
				Vector<RD::Uniform> uniforms;
				RD::Uniform u;
				u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
				u.binding = 0;
				u.append_id(material->data->uniform_buffer[0]);
				uniforms.push_back(u);
				md->uniform_set =
					RD::uniform_set_create(uniforms, shader_rd, SPATIAL_MATERIAL_UNIFORM_SET);
				material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
			}
		}
	}
	else if (sd_mobile && sd_mobile->ubo_size > 0) {
		RendererSceneRenderImplementation::SceneShaderForwardMobile::MaterialData* md =
			static_cast<RendererSceneRenderImplementation::SceneShaderForwardMobile::MaterialData*>(
				material->data);
		if (buffer_recreated || md->uniform_set.is_null() ||
			!RD::uniform_set_is_valid(md->uniform_set)) {
			if (md->uniform_set.is_valid()) {
				md->free_parameters_uniform_set(md->uniform_set);
				md->uniform_set = RID();
			}
			RID shader_rd = sd_mobile->get_shader_variant(
				(RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderVersion)0,
				false);
			if (shader_rd.is_valid()) {
				Vector<RD::Uniform> uniforms;
				RD::Uniform u;
				u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
				u.binding = 0;
				u.append_id(material->data->uniform_buffer[0]);
				uniforms.push_back(u);
				md->uniform_set =
					RD::uniform_set_create(uniforms, shader_rd, SPATIAL_MATERIAL_UNIFORM_SET);
				material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
			}
		}
	}
}

void RendererRD::MaterialStorage::material_update_dependency(RID p_material, DependencyTracker* p_instance)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);
	p_instance->update_dependency(&material->dependency);
	if (material->next_pass.is_valid()) {
		material_update_dependency(material->next_pass, p_instance);
	}
}

Samplers RendererRD::MaterialStorage::samplers_rd_allocate(
	float p_mipmap_bias, RSE::ViewportAnisotropicFiltering anisotropic_filtering_level)
{
	Samplers samplers;
	samplers.mipmap_bias = p_mipmap_bias;
	samplers.anisotropic_filtering_level = (int)anisotropic_filtering_level;
	samplers.use_nearest_mipmap_filter =
		GLOBAL_GET_CACHED(bool, "rendering/textures/default_filters/use_nearest_mipmap_filter");

	RDC::SamplerFilter mip_filter = samplers.use_nearest_mipmap_filter ? RDC::SAMPLER_FILTER_NEAREST
																	   : RDC::SAMPLER_FILTER_LINEAR;
	float anisotropy_max = float(1 << samplers.anisotropic_filtering_level);

	for (int i = 1; i < RSE::CANVAS_ITEM_TEXTURE_FILTER_MAX; i++) {
		for (int j = 1; j < RSE::CANVAS_ITEM_TEXTURE_REPEAT_MAX; j++) {
			RDC::SamplerState sampler_state;
			switch (i) {
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.max_lod = 0;
			} break;
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.max_lod = 0;
			} break;
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.mip_filter = mip_filter;
				sampler_state.lod_bias = samplers.mipmap_bias;
			} break;
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.mip_filter = mip_filter;
				sampler_state.lod_bias = samplers.mipmap_bias;

			} break;
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.mip_filter = mip_filter;
				sampler_state.lod_bias = samplers.mipmap_bias;
				sampler_state.use_anisotropy = true;
				sampler_state.anisotropy_max = anisotropy_max;
			} break;
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.mip_filter = mip_filter;
				sampler_state.lod_bias = samplers.mipmap_bias;
				sampler_state.use_anisotropy = true;
				sampler_state.anisotropy_max = anisotropy_max;

			} break;
			default: {
			}
			}
			switch (j) {
			case RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED: {
				sampler_state.repeat_u = RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
				sampler_state.repeat_v = RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
				sampler_state.repeat_w = RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;

			} break;
			case RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED: {
				sampler_state.repeat_u = RDC::SAMPLER_REPEAT_MODE_REPEAT;
				sampler_state.repeat_v = RDC::SAMPLER_REPEAT_MODE_REPEAT;
				sampler_state.repeat_w = RDC::SAMPLER_REPEAT_MODE_REPEAT;
			} break;
			case RSE::CANVAS_ITEM_TEXTURE_REPEAT_MIRROR: {
				sampler_state.repeat_u = RDC::SAMPLER_REPEAT_MODE_MIRRORED_REPEAT;
				sampler_state.repeat_v = RDC::SAMPLER_REPEAT_MODE_MIRRORED_REPEAT;
				sampler_state.repeat_w = RDC::SAMPLER_REPEAT_MODE_MIRRORED_REPEAT;
			} break;
			default: {
			}
			}

			samplers.rids[i][j] = RD::sampler_create(sampler_state);
		}
	}

	return samplers;
}

void RendererRD::MaterialStorage::samplers_rd_free(Samplers& p_samplers)
{
	for (int i = 1; i < RSE::CANVAS_ITEM_TEXTURE_FILTER_MAX; i++) {
		for (int j = 1; j < RSE::CANVAS_ITEM_TEXTURE_REPEAT_MAX; j++) {
			if (p_samplers.rids[i][j].is_valid()) {
				RD::free_rid(p_samplers.rids[i][j]);
				p_samplers.rids[i][j] = RID();
			}
		}
	}
}

void RendererRD::MaterialStorage::material_set_data_request_function(
	ShaderType p_shader_type, MaterialStorage::MaterialDataRequestFunction p_function)
{
	ERR_FAIL_INDEX(p_shader_type, SHADER_TYPE_MAX);
	material_data_request_func[p_shader_type] = p_function;
}

RendererRD::MaterialStorage::MaterialDataRequestFunction RendererRD::MaterialStorage::material_get_data_request_function(
	ShaderType p_shader_type)
{
	ERR_FAIL_INDEX_V(p_shader_type, SHADER_TYPE_MAX, nullptr);
	return material_data_request_func[p_shader_type];
}

void RendererRD::MaterialStorage::_update_queued_materials()
{
	SelfList<Material>::List copy;
	{
		MutexLock lock(material_update_list_mutex);
		while (SelfList<Material>* E = material_update_list.first()) {
			DEV_ASSERT(E == &E->self()->update_element);
			material_update_list.remove(E);
			copy.add(E);
		}
	}

	while (SelfList<Material>* E = copy.first()) {
		Material* material = E->self();
		copy.remove(E);
		material->texture_dirty = false;
		material->uniform_dirty = false;
	}
}

void RendererRD::MaterialStorage::ShaderData::set_code(const String& p_code)
{
	if (shader_type == SHADER_TYPE_FOG) {
		code = p_code;
		valid = false;
		ubo_size = 0;
		uniforms.clear();
		if (code.is_empty()) {
			return;
		}
		ShaderCompiler::GeneratedCode gen_code;
		ShaderCompiler::IdentifierActions actions;
		std::get<0>(actions)["fog"] = ShaderCompiler::STAGE_COMPUTE;
		uses_time = false;
		std::get<3>(actions)["TIME"] = &uses_time;
		std::get<7>(actions) = &uniforms;
		Error err = Fog::volumetric_fog_compiler.compile(RSE::SHADER_FOG, code, &actions, path, gen_code);
		ERR_FAIL_COND_MSG(err != OK, "Fog shader compilation failed.");
		if (version.is_null()) {
			version = Fog::volumetric_fog_shader.version_create();
		}
		else {
			pipeline.free();
		}
		Fog::volumetric_fog_shader.version_set_compute_code(version, std::get<6>(gen_code), std::get<4>(gen_code),
			std::get<5>(gen_code)[ShaderCompiler::STAGE_COMPUTE], std::get<0>(gen_code));
		ERR_FAIL_COND(!Fog::volumetric_fog_shader.version_is_valid(version));
		ubo_size = std::get<3>(gen_code);
		ubo_offsets = std::get<2>(gen_code);
		texture_uniforms = std::get<1>(gen_code);
		valid = true;
	}
	else if (shader_type == SHADER_TYPE_SKY) {
		code = p_code;
		valid = false;
		ubo_size = 0;
		uniforms.clear();
		for (int i = 0; i < 9; i++) {
			pipelines[i].clear();
		}
		if (code.is_empty() || !RendererSceneRenderRD::data) {
			return;
		}
		ShaderCompiler::GeneratedCode gen_code;
		ShaderCompiler::IdentifierActions actions;
		std::get<0>(actions)["sky"] = ShaderCompiler::STAGE_FRAGMENT;
		uses_time = false;
		uses_position = false;
		uses_half_res = false;
		uses_quarter_res = false;
		uses_light = false;
		std::get<2>(actions)["use_half_res"] = &uses_half_res;
		std::get<2>(actions)["use_quarter_res"] = &uses_quarter_res;
		std::get<3>(actions)["TIME"] = &uses_time;
		std::get<3>(actions)["POSITION"] = &uses_position;
		std::get<3>(actions)["LIGHT0_ENABLED"] = &uses_light;
		std::get<3>(actions)["LIGHT0_ENERGY"] = &uses_light;
		std::get<3>(actions)["LIGHT0_DIRECTION"] = &uses_light;
		std::get<3>(actions)["LIGHT0_COLOR"] = &uses_light;
		std::get<3>(actions)["LIGHT0_SIZE"] = &uses_light;
		std::get<3>(actions)["LIGHT1_ENABLED"] = &uses_light;
		std::get<3>(actions)["LIGHT1_ENERGY"] = &uses_light;
		std::get<3>(actions)["LIGHT1_DIRECTION"] = &uses_light;
		std::get<3>(actions)["LIGHT1_COLOR"] = &uses_light;
		std::get<3>(actions)["LIGHT1_SIZE"] = &uses_light;
		std::get<3>(actions)["LIGHT2_ENABLED"] = &uses_light;
		std::get<3>(actions)["LIGHT2_ENERGY"] = &uses_light;
		std::get<3>(actions)["LIGHT2_DIRECTION"] = &uses_light;
		std::get<3>(actions)["LIGHT2_COLOR"] = &uses_light;
		std::get<3>(actions)["LIGHT2_SIZE"] = &uses_light;
		std::get<3>(actions)["LIGHT3_ENABLED"] = &uses_light;
		std::get<3>(actions)["LIGHT3_ENERGY"] = &uses_light;
		std::get<3>(actions)["LIGHT3_DIRECTION"] = &uses_light;
		std::get<3>(actions)["LIGHT3_COLOR"] = &uses_light;
		std::get<3>(actions)["LIGHT3_SIZE"] = &uses_light;
		std::get<7>(actions) = &uniforms;

		SkyRD& sky = RendererSceneRenderRD::data->sky;
		Error err = sky.sky_shader_compiler.compile(RSE::SHADER_SKY, code, &actions, path, gen_code);
		ERR_FAIL_COND_MSG(err != OK, "Sky shader compilation failed.");
		if (version.is_null()) {
			version = sky.sky_shader.version_create();
		}
		sky.sky_shader.version_set_code(version, std::get<6>(gen_code), std::get<4>(gen_code),
			String(), std::get<5>(gen_code)[ShaderCompiler::STAGE_FRAGMENT], std::get<0>(gen_code));
		ERR_FAIL_COND(!sky.sky_shader.version_is_valid(version));

		for (int i = 0; i < 9; i++) {
			if (sky.sky_shader.is_variant_enabled(i)) {
				RID shader_variant = sky.sky_shader.version_get_shader(version, i);
				pipelines[i].setup(shader_variant, RDC::RENDER_PRIMITIVE_TRIANGLES,
					RDC::PipelineRasterizationState(), RDC::PipelineMultisampleState(),
					RDC::PipelineDepthStencilState(), RDC::PipelineColorBlendState::create_disabled(), 0);
			}
		}

		ubo_size = std::get<3>(gen_code);
		ubo_offsets = std::get<2>(gen_code);
		texture_uniforms = std::get<1>(gen_code);
		valid = true;
	}
}

void RendererRD::MaterialStorage::global_shader_parameters_load_settings(bool p_load_uniforms) {}

void RendererRD::MaterialStorage::initialize()
{
	default_samplers = samplers_rd_allocate();

	{
		Vector<uint8_t> pv;
		pv.resize(6 * 2);
		{
			uint8_t* w = pv.ptrw();
			uint16_t* p16 = (uint16_t*)w;
			p16[0] = 0;
			p16[1] = 1;
			p16[2] = 2;
			p16[3] = 0;
			p16[4] = 2;
			p16[5] = 3;
		}
		quad_index_buffer = RD::index_buffer_create(6, RDC::INDEX_BUFFER_FORMAT_UINT16, pv);
		quad_index_array = RD::index_array_create(quad_index_buffer, 0, 6);
	}

	for (int i = 0; i < SHADER_TYPE_MAX; i++) {
		shader_data_request_func[i] = nullptr;
		material_data_request_func[i] = nullptr;
	}

	static_assert(sizeof(GlobalShaderUniforms::Value) == 16);

	global_shader_uniforms.buffer_size = 65536;
	global_shader_uniforms.buffer_values =
		memnew_arr(GlobalShaderUniforms::Value, global_shader_uniforms.buffer_size);
	memset(global_shader_uniforms.buffer_values, 0,
		sizeof(GlobalShaderUniforms::Value) * global_shader_uniforms.buffer_size);
	global_shader_uniforms.buffer_usage =
		memnew_arr(uint32_t, global_shader_uniforms.buffer_size);
	memset(global_shader_uniforms.buffer_usage, 0, sizeof(uint32_t) * global_shader_uniforms.buffer_size);
	global_shader_uniforms.buffer_dirty_regions = memnew_arr(bool,
		1 + (global_shader_uniforms.buffer_size / GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE));
	memset(global_shader_uniforms.buffer_dirty_regions, 0,
		sizeof(bool) * (1 + (global_shader_uniforms.buffer_size /
								GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE)));
	global_shader_uniforms.buffer = RD::storage_buffer_create(
		sizeof(GlobalShaderUniforms::Value) * global_shader_uniforms.buffer_size);
}

void RendererRD::MaterialStorage::finalize()
{
	LocalVector<RID> owned_materials = material_owner.get_owned_list();
	for (const RID& E : owned_materials) {
		material_free(E);
	}
	LocalVector<RID> owned_shaders = shader_owner.get_owned_list();
	for (const RID& E : owned_shaders) {
		shader_free(E);
	}
	global_shader_uniforms.variables.clear();
	global_shader_uniforms.materials_using_buffer.clear();
	global_shader_uniforms.materials_using_texture.clear();
	global_shader_uniforms.instance_buffer_pos.clear();
	if (global_shader_uniforms.buffer.is_valid()) {
		RD::free_rid(global_shader_uniforms.buffer);
		global_shader_uniforms.buffer = RID();
	}
	if (global_shader_uniforms.buffer_values) {
		memdelete_arr(global_shader_uniforms.buffer_values);
		global_shader_uniforms.buffer_values = nullptr;
	}
	if (global_shader_uniforms.buffer_usage) {
		memdelete_arr(global_shader_uniforms.buffer_usage);
		global_shader_uniforms.buffer_usage = nullptr;
	}
	if (global_shader_uniforms.buffer_dirty_regions) {
		memdelete_arr(global_shader_uniforms.buffer_dirty_regions);
		global_shader_uniforms.buffer_dirty_regions = nullptr;
	}
	if (default_samplers.is_valid()) {
		samplers_rd_free(default_samplers);
	}
	if (quad_index_array.is_valid()) {
		RD::free_rid(quad_index_array);
		quad_index_array = RID();
	}
	if (quad_index_buffer.is_valid()) {
		RD::free_rid(quad_index_buffer);
		quad_index_buffer = RID();
	}
	// Clear global uniform tables and cache maps
	global_shader_parameters_clear();
}

void RendererRD::MaterialStorage::material_free(RID p_rid)
{
	Material* material = material_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(material);

	material_set_shader(p_rid, RID());
	material->dependency.deleted_notify(p_rid);

	if (material->data) {
		memdelete(material->data);
		material->data = nullptr;
	}

	material_owner.free(p_rid);
}

#include "servers/display/display_server.h"
#include "core/version_generated.gen.h"
#include "servers/display/display_server.h"

#ifdef MODULE_GLSLANG_ENABLED
#include "servers/display/display_server.h"
#endif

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

	block.first.first = data->driver->buffer_create(std::get<2>(p_staging_buffers),
		std::get<4>(p_staging_buffers), RDD::MEMORY_ALLOCATION_TYPE_CPU, data->frames_drawn);
	ERR_FAIL_COND_V(!block.first.first, ERR_CANT_CREATE);

	block.second.first = 0;
	block.second.second = 0;
	block.first.second = data->driver->buffer_map(block.first.first);

	if (block.first.second == nullptr) {
		data->driver->buffer_free(block.first.first);
		return ERR_CANT_CREATE;
	}

	std::get<0>(p_staging_buffers).insert(std::get<1>(p_staging_buffers), block);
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
		if (std::get<0>(p_staging_buffers)[std::get<1>(p_staging_buffers)].second.first == data->frames_drawn) {
			// We used this block this frame, let's see if there is still room.

			uint32_t write_from = std::get<0>(p_staging_buffers)[std::get<1>(p_staging_buffers)].second.second;

			{
				uint32_t align_remainder = write_from % p_required_align;
				if (align_remainder != 0) {
					write_from += p_required_align - align_remainder;
				}
			}

			int32_t available_bytes = int32_t(std::get<2>(p_staging_buffers)) - int32_t(write_from);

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

				std::get<1>(p_staging_buffers) =
					(std::get<1>(p_staging_buffers) + 1) % std::get<0>(p_staging_buffers).size();

				// Before doing anything, though, let's check that we didn't manage to fill all
				// blocks. Possible in a single frame.
				if (std::get<0>(p_staging_buffers)[std::get<1>(p_staging_buffers)].second.first ==
					data->frames_drawn) {
					// Guess we did.. ok, let's see if we can insert a new block.
					if ((uint64_t)std::get<0>(p_staging_buffers).size() * std::get<2>(p_staging_buffers) <
						std::get<3>(p_staging_buffers)) {
						// We can, so we are safe.
						Error err = _insert_staging_block(p_staging_buffers);
						if (err) {
							return err;
						}
						// Claim for this frame.
						std::get<0>(p_staging_buffers).write[std::get<1>(p_staging_buffers)].second.first =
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
		else if (std::get<0>(p_staging_buffers)[std::get<1>(p_staging_buffers)].second.first <=
				   data->frames_drawn - data->frames.size()) {
			// This is an old block, which was already processed, let's reuse.
			std::get<0>(p_staging_buffers).write[std::get<1>(p_staging_buffers)].second.first =
				data->frames_drawn;
			std::get<0>(p_staging_buffers).write[std::get<1>(p_staging_buffers)].second.second = 0;
		}
		else {
			// This block may still be in use, let's not touch it unless we have to, so.. can we
			// create a new one?
			if ((uint64_t)std::get<0>(p_staging_buffers).size() * std::get<2>(p_staging_buffers) <
				std::get<3>(p_staging_buffers)) {
				// We are still allowed to create a new block, so let's do that and insert it for
				// current pos.
				Error err = _insert_staging_block(p_staging_buffers);
				if (err) {
					return err;
				}
				// Claim for this frame.
				std::get<0>(p_staging_buffers).write[std::get<1>(p_staging_buffers)].second.first =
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

	std::get<5>(p_staging_buffers) = true;

	return OK;
}

void RenderingDevice::_staging_buffer_execute_required_action(
	StagingBuffers& p_staging_buffers, StagingRequiredAction p_required_action)
{
	switch (p_required_action) {
	case STAGING_REQUIRED_ACTION_FLUSH_AND_STALL_ALL: {
		_flush_and_stall_for_all_frames();
		std::get<0>(p_staging_buffers).write[std::get<1>(p_staging_buffers)].second.first = data->frames_drawn;
		std::get<0>(p_staging_buffers).write[std::get<1>(p_staging_buffers)].second.second = 0;
	} break;
	case STAGING_REQUIRED_ACTION_STALL_PREVIOUS: {
		_stall_for_previous_frames();
		std::get<0>(p_staging_buffers).write[std::get<1>(p_staging_buffers)].second.first = data->frames_drawn;
		std::get<0>(p_staging_buffers).write[std::get<1>(p_staging_buffers)].second.second = 0;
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
			MIN(to_submit, std::get<2>(data->upload_staging_buffers)), required_align,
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

		memcpy(std::get<0>(data->upload_staging_buffers)[std::get<1>(data->upload_staging_buffers)].first.second +
				   block_write_offset,
			src_data + submit_from, block_write_amount);

		RDD::BufferCopyRegion region;
		region.src_offset = block_write_offset;
		region.dst_offset = submit_from + p_offset;
		region.size = block_write_amount;

		RDG::RecordedBufferCopy buffer_copy(
			std::get<0>(data->upload_staging_buffers)[std::get<1>(data->upload_staging_buffers)].first.first, region);
		command_buffer_copies_vector.push_back(buffer_copy);

		std::get<0>(data->upload_staging_buffers).write[std::get<1>(data->upload_staging_buffers)].second.second = block_write_offset + block_write_amount;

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
	if (std::get<5>(fsr_capabilities)) {
		data->vrs_method = VRS_METHOD_FRAGMENT_SHADING_RATE;
	}
	else if (std::get<3>(fdm_capabilities)) {
		data->vrs_method = VRS_METHOD_FRAGMENT_DENSITY_MAP;
	}

	switch (data->vrs_method) {
	case VRS_METHOD_FRAGMENT_SHADING_RATE:
		data->vrs_format = RDC::DATA_FORMAT_R8_UINT;
		data->vrs_texel_size = Vector2i(16, 16).clamp(
			std::get<0>(fsr_capabilities), std::get<1>(fsr_capabilities));
		break;
	case VRS_METHOD_FRAGMENT_DENSITY_MAP:
		data->vrs_format = RDC::DATA_FORMAT_R8G8_UNORM;
		data->vrs_texel_size = Vector2i(32, 32).clamp(
			std::get<0>(fdm_capabilities), std::get<1>(fdm_capabilities));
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
	std::get<0>(framebuffer) = framebuffer_format_create_empty(p_samples);
	ERR_FAIL_COND_V(
		p_format_check != INVALID_FORMAT_ID && std::get<0>(framebuffer) != p_format_check, RID());
	std::get<6>(framebuffer) = p_size;
	std::get<7>(framebuffer) = 1;

	RDG::FramebufferCache* framebuffer_cache = RDG::framebuffer_cache_create();
	std::get<0>(*framebuffer_cache) = p_size.width;
	std::get<1>(*framebuffer_cache) = p_size.height;
	std::get<5>(framebuffer) = framebuffer_cache;

	RID id = data->framebuffer_owner.make_rid(framebuffer);
#ifdef DEV_ENABLED
	set_resource_name(id, "RID:" + itos(id.get_id()));
#endif

	// This relies on the fact that HashMap will not change the address of an object after it's been
	// inserted into the container.
	std::get<5>(*framebuffer_cache) =
		(void*)(&data->framebuffer_formats[std::get<0>(framebuffer)].first.first->key());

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
	std::get<0>(framebuffer) = format_id;
	std::get<2>(framebuffer) = p_texture_attachments;
	std::get<6>(framebuffer) = size;
	std::get<7>(framebuffer) = p_view_count;

	RDG::FramebufferCache* framebuffer_cache = RDG::framebuffer_cache_create();
	std::get<0>(*framebuffer_cache) = size.width;
	std::get<1>(*framebuffer_cache) = size.height;
	std::get<2>(*framebuffer_cache) = textures;
	std::get<3>(*framebuffer_cache) = trackers;
	std::get<5>(framebuffer) = framebuffer_cache;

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
	std::get<5>(*framebuffer_cache) =
		(void*)(&data->framebuffer_formats[std::get<0>(framebuffer)].first.first->key());

	return id;
}

RenderingDevice::FramebufferFormatID RenderingDevice::framebuffer_get_format(RID p_framebuffer)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	Framebuffer* framebuffer = data->framebuffer_owner.get_or_null(p_framebuffer);
	ERR_FAIL_NULL_V(framebuffer, RDC::INVALID_ID);

	return std::get<0>(*framebuffer);
}

Size2 RenderingDevice::framebuffer_get_size(RID p_framebuffer)
{
	MutexLock<Mutex> _thread_safe_method_lock(RenderingDevice::_thread_safe_mutex);

	Framebuffer* framebuffer = data->framebuffer_owner.get_or_null(p_framebuffer);
	ERR_FAIL_NULL_V(framebuffer, Size2(0, 0));

	return std::get<6>(*framebuffer);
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

	std::get<3>(*framebuffer) = p_callback;
	std::get<4>(*framebuffer) = p_userdata;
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
		std::get<6>(vertex_array).resize_initialized(p_src_buffers.size());
	}
	else {
		ERR_FAIL_COND_V(p_offsets.size() != p_src_buffers.size(), RID());
		std::get<6>(vertex_array) = p_offsets;
	}

	std::get<2>(vertex_array) = p_vertex_count;
	std::get<1>(vertex_array) = p_vertex_format;
	std::get<3>(vertex_array) = 0xFFFFFFFF; // By default as many as you want.
	std::get<4>(vertex_array).resize(p_src_buffers.size());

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

				std::get<3>(vertex_array) =
					MIN(instances_allowed, std::get<3>(vertex_array));
			}
		}

		std::get<4>(vertex_array).write[atf.binding] = buffer->driver_id;

		if (unique_buffers.has(buf)) {
			// No need to add dependencies multiple times.
			continue;
		}

		unique_buffers.insert(buf);

		if (buffer->draw_tracker != nullptr) {
			std::get<5>(vertex_array).push_back(buffer->draw_tracker);
		}
		else {
			std::get<9>(vertex_array).insert(buf);
		}

		if (buffer->transfer_worker_index >= 0) {
			std::get<7>(vertex_array).push_back(buffer->transfer_worker_index);
			std::get<8>(vertex_array).push_back(buffer->transfer_worker_operation);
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
	std::get<0>(index_array) = index_buffer->max_index;
	std::get<1>(index_array) = index_buffer->driver_id;
	std::get<2>(index_array) = index_buffer->draw_tracker;
	std::get<3>(index_array) = p_index_offset;
	std::get<4>(index_array) = p_index_count;
	std::get<5>(index_array) = index_buffer->format;
	std::get<6>(index_array) = index_buffer->supports_restart_indices;
	std::get<7>(index_array) = index_buffer->transfer_worker_index;
	std::get<8>(index_array) = index_buffer->transfer_worker_operation;

	RID id = data->index_array_owner.make_rid(index_array);
	_add_dependency(id, p_index_buffer);
	return id;
}

// Keep the values in sync with the `UniformType` enum (file rendering_device_commons.h).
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
	std::get<0>(uniform_set) = set_format;
	std::get<1>(uniform_set) = p_shader;
	std::get<2>(uniform_set) = p_shader_set;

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

				_texture_make_mutable(texture, texture_rid);
				if (texture->draw_tracker != nullptr) {
					std::get<5>(uniform_set).push_back(texture->draw_tracker);
					std::get<6>(uniform_set).push_back(RDG::RESOURCE_USAGE_TEXTURE_SAMPLE);
				}

#ifdef DEBUG_ENABLED
				std::get<4>(uniform_set).push_back(AttachableTexture(u.binding, texture_rid));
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

				_texture_make_mutable(texture, texture_rid);
				if (texture->draw_tracker != nullptr) {
					std::get<5>(uniform_set).push_back(texture->draw_tracker);
					std::get<6>(uniform_set).push_back(RDG::RESOURCE_USAGE_TEXTURE_SAMPLE);
				}

#ifdef DEBUG_ENABLED
				std::get<4>(uniform_set).push_back(AttachableTexture(u.binding, texture_rid));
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

				_texture_make_mutable(texture, texture_rid);
				if (texture->draw_tracker != nullptr) {
					std::get<5>(uniform_set).push_back(texture->draw_tracker);
					std::get<6>(uniform_set).push_back(
						RDG::RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE);
				}
			}
		} break;

		case RDC::UNIFORM_TYPE_TEXTURE_BUFFER: {
			uint32_t id_count = u.get_id_count();
			for (uint32_t j = 0; j < id_count; j++) {
				RID b_rid = u.get_id(j);
				const Buffer* buffer = data->texture_buffer_owner.get_or_null(b_rid);
				ERR_FAIL_NULL_V(buffer, RID());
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
				const Buffer* buffer = data->texture_buffer_owner.get_or_null(buffer_rid);
				ERR_FAIL_NULL_V(buffer, RID());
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

				_buffer_make_mutable(buffer, buffer_rid);
				if (buffer->draw_tracker != nullptr) {
					std::get<5>(uniform_set).push_back(buffer->draw_tracker);
					std::get<6>(uniform_set).push_back(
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

				_buffer_make_mutable(buffer, buffer_rid);
				if (buffer->draw_tracker != nullptr) {
					std::get<5>(uniform_set).push_back(buffer->draw_tracker);
					std::get<6>(uniform_set).push_back(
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
	std::get<3>(uniform_set) = data->driver->uniform_set_create(
		bound_uniforms, shader_driver_id, p_shader_set, linear_pool_index);
	ERR_FAIL_COND_V(std::get<3>(uniform_set) == RDD::UniformSetID(), RID());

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
	for (SharedTexture shared : std::get<8>(*p_uniform_set)) {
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
	std::get<10>(*us) = p_callback;
	std::get<11>(*us) = p_userdata;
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
	ERR_FAIL_COND(std::get<0>(*pipeline) != data->draw_list_framebuffer_format &&
				  std::get<1>(*pipeline) != data->draw_list_current_subpass);
#endif

	if (p_render_pipeline == data->draw_list.st_pipeline) {
		return; // Redundant state, return.
	}

	data->draw_list.st_pipeline = p_render_pipeline;

	data->draw_graph.add_draw_list_bind_pipeline(std::get<11>(*pipeline), std::get<12>(*pipeline));

	if (data->draw_list.st_pipeline_shader != std::get<7>(*pipeline)) {
		// Shader changed, so descriptor sets may become incompatible.

		uint32_t pcount = std::get<10>(*pipeline).size(); // Formats count in this pipeline.
		data->draw_list.st_set_count = MAX(data->draw_list.st_set_count, pcount);
		const uint32_t* pformats = std::get<10>(*pipeline).ptr(); // Pipeline set formats.

		uint32_t first_invalid_set = UINT32_MAX; // All valid by default.
		if (std::get<13>(*pipeline) != data->draw_list.st_pipeline_push_constant_size) {
			// All sets must be invalidated as the pipeline layout is not compatible if the push
			// constant range is different.
			data->draw_list.st_pipeline_push_constant_size = std::get<13>(*pipeline);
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
					std::get<9>(*pipeline)) {
					first_invalid_set = 0;
				}
			} break;
			}
		}

		if (std::get<13>(*pipeline)) {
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

		data->draw_list.st_pipeline_shader = std::get<7>(*pipeline);
		data->draw_list.st_pipeline_shader_driver_id = std::get<8>(*pipeline);
		data->draw_list.st_pipeline_shader_layout_hash = std::get<9>(*pipeline);
	}

#ifdef DEBUG_ENABLED
	// Update render pass pipeline info.
	data->draw_list.val_pipeline_active = true;
	data->draw_list.val_pipeline_dynamic_state = std::get<2>(*pipeline);
	data->draw_list.val_pipeline_vertex_format = std::get<3>(*pipeline);
	data->draw_list.val_pipeline_uses_restart_indices =
		std::get<4>(*pipeline);
	data->draw_list.val_pipeline_primitive_divisor = std::get<5>(*pipeline);
	data->draw_list.val_pipeline_primitive_minimum = std::get<6>(*pipeline);
	data->draw_list.val_pipeline_push_constant_size = std::get<13>(*pipeline);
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
		std::get<3>(*uniform_set);						   // Update set pointer.
	data->draw_list.st_set_bound[p_index] = false; // Needs rebind.
	data->draw_list.st_set_uniform_set_format[p_index] = std::get<0>(*uniform_set);
	data->draw_list.st_set_uniform_set[p_index] = p_uniform_set;

#ifdef DEBUG_ENABLED
	{ // Validate that textures bound are not attached as framebuffer bindings.
		uint32_t attachable_count = std::get<4>(*uniform_set).size();
		const AttachableTexture* attachable_ptr =
			std::get<4>(*uniform_set).ptr();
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
							 "(%d):\n%s\n", i, _shader_uniform_debug(std::get<1>(*us), std::get<2>(*us)))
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
				std::get<5>(*uniform_set), std::get<6>(*uniform_set));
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
				std::get<5>(*uniform_set), std::get<6>(*uniform_set));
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

	data->draw_graph.add_compute_list_bind_pipeline(std::get<4>(*pipeline));

	if (data->compute_list.st_pipeline_shader != std::get<0>(*pipeline)) {
		uint32_t pcount = std::get<3>(*pipeline).size();
		data->compute_list.st_set_count = MAX(data->compute_list.st_set_count, pcount);
		const uint32_t* pformats = std::get<3>(*pipeline).ptr();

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
				std::get<2>(*pipeline)) {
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

		if (std::get<5>(*pipeline)) {
#ifdef DEBUG_ENABLED
			data->compute_list.val_pipeline_push_constant_supplied = false;
#endif
		}

		data->compute_list.st_pipeline_shader = std::get<0>(*pipeline);
		data->compute_list.st_pipeline_shader_driver_id = std::get<1>(*pipeline);
		data->compute_list.st_pipeline_shader_layout_hash = std::get<2>(*pipeline);
		data->compute_list.st_local_group_size[0] = std::get<6>(*pipeline)[0];
		data->compute_list.st_local_group_size[1] = std::get<6>(*pipeline)[1];
		data->compute_list.st_local_group_size[2] = std::get<6>(*pipeline)[2];
	}

#ifdef DEBUG_ENABLED
	data->compute_list.val_pipeline_active = true;
	data->compute_list.val_pipeline_push_constant_size = std::get<5>(*pipeline);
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
		std::get<3>(*uniform_set);							  // Update set pointer.
	data->compute_list.st_set_bound[p_index] = false; // Needs rebind.
	data->compute_list.st_set_uniform_set_format[p_index] = std::get<0>(*uniform_set);
	data->compute_list.st_set_uniform_set[p_index] = p_uniform_set;

#if 0
	{ // Validate that textures bound are not attached as framebuffer bindings.
		uint32_t attachable_count = std::get<4>(*uniform_set).size();
		const RID *attachable_ptr = std::get<4>(*uniform_set).ptr();
		uint32_t bound_count = draw_list_bound_textures.size();
		const RID *bound_ptr = draw_list_bound_textures.ptr();
		for (uint32_t i = 0; i < attachable_count; i++) {
			for (uint32_t j = 0; j < bound_count; j++) {
				ERR_FAIL_COND_MSG(attachable_ptr[i] == bound_ptr[j],
						"Attempted to use the same texture in framebuffer attachment and a uniform set, this is not allowed.");
			}
		}
	}
#endif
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
							 _shader_uniform_debug(std::get<1>(*us), std::get<2>(*us)) +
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
				std::get<5>(*uniform_set), std::get<6>(*uniform_set));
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
		std::get<18>(data->frames[data->frame]).push_back(p_signal_semaphores[i]);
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
}

void RenderingDevice::_check_transfer_worker_vertex_array(VertexArray* p_vertex_array)
{
	if (!std::get<7>(*p_vertex_array).is_empty()) {
		for (int i = 0; i < std::get<7>(*p_vertex_array).size(); i++) {
			_check_transfer_worker_operation(std::get<7>(*p_vertex_array)[i],
				std::get<8>(*p_vertex_array)[i]);
		}

		std::get<7>(*p_vertex_array).clear();
		std::get<8>(*p_vertex_array).clear();
	}
}

void RenderingDevice::_check_transfer_worker_index_array(IndexArray* p_index_array)
{
	if (std::get<7>(*p_index_array) >= 0) {
		_check_transfer_worker_operation(
			std::get<7>(*p_index_array), std::get<8>(*p_index_array));
		std::get<7>(*p_index_array) = -1;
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
					p_draw_command_buffer ? std::get<20>(data->frames[data->frame])[i]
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
	if (!std::get<9>(*p_vertex_array).has(p_resource_id)) {
		// Vertex array thinks the buffer is already tracked or does not use it.
		return false;
	}
	else {
		// Vertex array is aware of the buffer but it isn't being tracked.
		std::get<5>(*p_vertex_array).push_back(p_resource_tracker);
		std::get<9>(*p_vertex_array).erase(p_resource_id);
		return true;
	}
}

bool RenderingDevice::_index_array_make_mutable(
	IndexArray* p_index_array, RDG::ResourceTracker* p_resource_tracker)
{
	if (std::get<2>(*p_index_array) != nullptr) {
		// Index array already has a tracker.
		return false;
	}
	else {
		// Index array should assign the tracker from the buffer.
		std::get<2>(*p_index_array) = p_resource_tracker;
		return true;
	}
}

bool RenderingDevice::_uniform_set_make_mutable(
	UniformSet* p_uniform_set, RID p_resource_id, RDG::ResourceTracker* p_resource_tracker)
{
	HashMap<RID, RDG::ResourceUsage>::Iterator E =
		std::get<7>(*p_uniform_set).find(p_resource_id);
	if (!E) {
		// Uniform set thinks the resource is already tracked or does not use it.
		return false;
	}
	else {
		// Uniform set has seen the resource but hasn't added its tracker yet.
		std::get<5>(*p_uniform_set).push_back(p_resource_tracker);
		std::get<6>(*p_uniform_set).push_back(E->value);
		std::get<7>(*p_uniform_set).remove(E);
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

		std::get<1>(data->frames[data->frame]).push_back(*texture);
		data->texture_owner.free(p_id);
	}
	else if (data->framebuffer_owner.owns(p_id)) {
		Framebuffer* framebuffer = data->framebuffer_owner.get_or_null(p_id);
		std::get<2>(data->frames[data->frame]).push_back(*framebuffer);

		if (std::get<3>(*framebuffer) != nullptr) {
			std::get<3>(*framebuffer)(std::get<4>(*framebuffer));
		}

		data->framebuffer_owner.free(p_id);
	}
	else if (data->sampler_owner.owns(p_id)) {
		RDD::SamplerID sampler_driver_id = *data->sampler_owner.get_or_null(p_id);
		std::get<3>(data->frames[data->frame]).push_back(sampler_driver_id);
		data->sampler_owner.free(p_id);
	}
	else if (data->vertex_buffer_owner.owns(p_id)) {
		Buffer* vertex_buffer = data->vertex_buffer_owner.get_or_null(p_id);
		_check_transfer_worker_buffer(vertex_buffer);

		RDG::resource_tracker_free(vertex_buffer->draw_tracker);
		std::get<0>(data->frames[data->frame]).push_back(*vertex_buffer);
		data->vertex_buffer_owner.free(p_id);
	}
	else if (data->vertex_array_owner.owns(p_id)) {
		data->vertex_array_owner.free(p_id);
	}
	else if (data->index_buffer_owner.owns(p_id)) {
		IndexBuffer* index_buffer = data->index_buffer_owner.get_or_null(p_id);
		_check_transfer_worker_buffer(index_buffer);

		RDG::resource_tracker_free(index_buffer->draw_tracker);
		std::get<0>(data->frames[data->frame]).push_back(*index_buffer);
		data->index_buffer_owner.free(p_id);
	}
	else if (data->index_array_owner.owns(p_id)) {
		data->index_array_owner.free(p_id);
	}
	else if (data->shader_owner.owns(p_id)) {
		Shader* shader = data->shader_owner.get_or_null(p_id);
		if (shader->driver_id) { // Not placeholder?
			std::get<4>(data->frames[data->frame]).push_back(*shader);
		}
		data->shader_owner.free(p_id);
	}
	else if (data->uniform_buffer_owner.owns(p_id)) {
		Buffer* uniform_buffer = data->uniform_buffer_owner.get_or_null(p_id);
		_check_transfer_worker_buffer(uniform_buffer);

		RDG::resource_tracker_free(uniform_buffer->draw_tracker);
		std::get<0>(data->frames[data->frame]).push_back(*uniform_buffer);
		data->uniform_buffer_owner.free(p_id);
	}
	else if (data->texture_buffer_owner.owns(p_id)) {
		Buffer* texture_buffer = data->texture_buffer_owner.get_or_null(p_id);
		_check_transfer_worker_buffer(texture_buffer);

		RDG::resource_tracker_free(texture_buffer->draw_tracker);
		std::get<0>(data->frames[data->frame]).push_back(*texture_buffer);
		data->texture_buffer_owner.free(p_id);
	}
	else if (data->storage_buffer_owner.owns(p_id)) {
		Buffer* storage_buffer = data->storage_buffer_owner.get_or_null(p_id);
		_check_transfer_worker_buffer(storage_buffer);

		RDG::resource_tracker_free(storage_buffer->draw_tracker);
		std::get<0>(data->frames[data->frame]).push_back(*storage_buffer);
		data->storage_buffer_owner.free(p_id);
	}
	else if (data->uniform_set_owner.owns(p_id)) {
		UniformSet* uniform_set = data->uniform_set_owner.get_or_null(p_id);
		std::get<5>(data->frames[data->frame]).push_back(*uniform_set);
		data->uniform_set_owner.free(p_id);

		if (std::get<10>(*uniform_set) != nullptr) {
			std::get<10>(*uniform_set)(std::get<11>(*uniform_set));
		}
	}
	else if (data->render_pipeline_owner.owns(p_id)) {
		RenderPipeline* pipeline = data->render_pipeline_owner.get_or_null(p_id);
		std::get<6>(data->frames[data->frame]).push_back(*pipeline);
		data->render_pipeline_owner.free(p_id);
	}
	else if (data->compute_pipeline_owner.owns(p_id)) {
		ComputePipeline* pipeline = data->compute_pipeline_owner.get_or_null(p_id);
		std::get<7>(data->frames[data->frame]).push_back(*pipeline);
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
		data->driver->set_object_name(RDD::OBJECT_TYPE_UNIFORM_SET, std::get<3>(*uniform_set), p_name);
	}
	else if (data->render_pipeline_owner.owns(p_id)) {
		RenderPipeline* pipeline = data->render_pipeline_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_PIPELINE, std::get<11>(*pipeline), p_name);
	}
	else if (data->compute_pipeline_owner.owns(p_id)) {
		ComputePipeline* pipeline = data->compute_pipeline_owner.get_or_null(p_id);
		data->driver->set_object_name(RDD::OBJECT_TYPE_PIPELINE, std::get<4>(*pipeline), p_name);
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
	while (std::get<6>(data->frames[p_frame]).front()) {
		RenderPipeline* pipeline =
			&std::get<6>(data->frames[p_frame]).front()->get();

		data->driver->pipeline_free(std::get<11>(*pipeline));

		std::get<6>(data->frames[p_frame]).pop_front();
	}

	while (std::get<7>(data->frames[p_frame]).front()) {
		ComputePipeline* pipeline =
			&std::get<7>(data->frames[p_frame]).front()->get();

		data->driver->pipeline_free(std::get<4>(*pipeline));

		std::get<7>(data->frames[p_frame]).pop_front();
	}

	// Uniform sets.
	while (std::get<5>(data->frames[p_frame]).front()) {
		UniformSet* uniform_set = &std::get<5>(data->frames[p_frame]).front()->get();

		data->driver->uniform_set_free(std::get<3>(*uniform_set));

		std::get<5>(data->frames[p_frame]).pop_front();
	}

	// Shaders.
	while (std::get<4>(data->frames[p_frame]).front()) {
		Shader* shader = &std::get<4>(data->frames[p_frame]).front()->get();

		data->driver->shader_free(shader->driver_id);

		std::get<4>(data->frames[p_frame]).pop_front();
	}

	// Samplers.
	while (std::get<3>(data->frames[p_frame]).front()) {
		RDD::SamplerID sampler = std::get<3>(data->frames[p_frame]).front()->get();

		data->driver->sampler_free(sampler);

		std::get<3>(data->frames[p_frame]).pop_front();
	}

	// Framebuffers.
	while (std::get<2>(data->frames[p_frame]).front()) {
		Framebuffer* framebuffer = &std::get<2>(data->frames[p_frame]).front()->get();
		data->draw_graph.framebuffer_cache_free(data->driver, std::get<5>(*framebuffer));
		std::get<2>(data->frames[p_frame]).pop_front();
	}

	// Textures.
	while (std::get<1>(data->frames[p_frame]).front()) {
		Texture* texture = &std::get<1>(data->frames[p_frame]).front()->get();
		if (texture->bound) {
			WARN_PRINT("Deleted a texture while it was bound.");
		}

		_texture_free_shared_fallback(texture);

		data->texture_memory.sub(data->driver->texture_get_allocation_size(texture->driver_id));
		data->driver->texture_free(texture->driver_id);

		std::get<1>(data->frames[p_frame]).pop_front();
	}

	// Buffers.
	while (std::get<0>(data->frames[p_frame]).front()) {
		Buffer& buffer = std::get<0>(data->frames[p_frame]).front()->get();
		data->driver->buffer_free(buffer.driver_id);
		data->buffer_memory.sub(buffer.size);

		std::get<0>(data->frames[p_frame]).pop_front();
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
	RDG::CommandBufferPool& buffer_pool = std::get<21>(data->frames[data->frame]);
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
	wait_semaphores = std::get<18>(data->frames[data->frame]);

	for (uint32_t i = 0; i < command_buffer_count; i++) {
		RDD::CommandBufferID command_buffer;
		RDD::SemaphoreID signal_semaphore;
		RDD::FenceID signal_fence;
		if (i > 0) {
			command_buffer = buffer_pool.second.first[i - 1];
		}
		else {
			command_buffer = std::get<14>(data->frames[data->frame]);
		}

		if (i == (command_buffer_count - 1)) {
			// This is the last command buffer, it should signal the semaphore & fence.
			signal_semaphore = p_dst_draw_semaphore_to_signal;
			signal_fence = p_draw_fence;

			if (p_present_swap_chain) {
				// Just present the swap chains as part of the last command execution.
				swap_chains = std::get<19>(data->frames[data->frame]);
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

	std::get<18>(data->frames[data->frame]).clear();
}

void RenderingDevice::_execute_frame(bool p_present)
{
	// Check whether this data->frame should present the swap chains and in which queue.
	const bool frame_can_present =
		p_present && !std::get<19>(data->frames[data->frame]).is_empty();
	const bool separate_present_queue = data->main_queue != data->present_queue;

	// The semaphore is required if the data->frame can be presented and a separate present queue is
	// used; since the separate queue will wait for that semaphore before presenting.
	const RDD::SemaphoreID semaphore = (frame_can_present && separate_present_queue)
										   ? std::get<15>(data->frames[data->frame])
										   : RDD::SemaphoreID(nullptr);
	const bool present_swap_chain = frame_can_present && !separate_present_queue;

	execute_chained_cmds(present_swap_chain, std::get<16>(data->frames[data->frame]), semaphore);
	// Indicate the fence has been signaled so the next time the data->frame's contents need to be
	// used, the CPU needs to wait on the work to be completed.
	std::get<17>(data->frames[data->frame]) = true;

	if (frame_can_present) {
		if (separate_present_queue) {
			// Issue the presentation separately if the presentation queue is different from the
			// main queue.
			data->driver->command_queue_execute_and_present(data->present_queue,
				std::get<15>(data->frames[data->frame]), {}, {}, {},
				std::get<19>(data->frames[data->frame]));
		}

		std::get<19>(data->frames[data->frame]).clear();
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
		std::get<25>(data->frames[data->frame]) >= data->max_timestamp_query_elements,
		vformat("Tried capturing more timestamps than the configured maximum (%d). You can "
				"increase this limit in the project settings under 'Debug/Settings' called 'Max "
				"Timestamp Query Elements'.",
			data->max_timestamp_query_elements));

	data->draw_graph.add_capture_timestamp(
		std::get<22>(data->frames[data->frame]), std::get<25>(data->frames[data->frame]));

	std::get<23>(data->frames[data->frame])[std::get<25>(data->frames[data->frame])] = p_name;
	std::get<24>(data->frames[data->frame])[std::get<25>(data->frames[data->frame])] =
		OS::get_ticks_usec();
	std::get<25>(data->frames[data->frame])++;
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

		driver_id = std::get<3>(*uniform_set).id;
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

		driver_id = std::get<4>(*compute_pipeline).id;
	} break;
	case RDC::DRIVER_RESOURCE_RENDER_PIPELINE: {
		RenderPipeline* render_pipeline = data->render_pipeline_owner.get_or_null(p_rid);
		ERR_FAIL_NULL_V(render_pipeline, 0);

		driver_id = std::get<11>(*render_pipeline).id;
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
	return std::get<29>(data->frames[data->frame]);
}

uint64_t RenderingDevice::get_captured_timestamps_frame()
{
	ERR_RENDER_THREAD_GUARD_V(0);
	return std::get<30>(data->frames[data->frame]);
}

uint64_t RenderingDevice::get_captured_timestamp_gpu_time(uint32_t p_index)
{
	ERR_RENDER_THREAD_GUARD_V(0);
	ERR_FAIL_UNSIGNED_INDEX_V(p_index, std::get<29>(data->frames[data->frame]), 0);
	return data->driver->timestamp_query_result_to_time(
		std::get<28>(data->frames[data->frame])[p_index]);
}

uint64_t RenderingDevice::get_captured_timestamp_cpu_time(uint32_t p_index)
{
	ERR_RENDER_THREAD_GUARD_V(0);
	ERR_FAIL_UNSIGNED_INDEX_V(p_index, std::get<29>(data->frames[data->frame]), 0);
	return std::get<27>(data->frames[data->frame])[p_index];
}

String RenderingDevice::get_captured_timestamp_name(uint32_t p_index)
{
	ERR_FAIL_UNSIGNED_INDEX_V(p_index, std::get<29>(data->frames[data->frame]), String());
	return std::get<26>(data->frames[data->frame])[p_index];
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
		return std::get<5>(fsr_capabilities) || std::get<3>(fdm_capabilities);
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
		if (std::get<17>(data->frames[i])) {
			data->driver->fence_wait(std::get<16>(data->frames[i]));
			std::get<17>(data->frames[i]) = false;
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
				std::get<19>(data->frames[data->frame]).push_back(it.value);
			}
		}
	}

	RDD::CommandBufferID command_buffer = std::get<14>(data->frames[data->frame]);
	data->driver->command_buffer_begin(command_buffer);

	_submit_transfer_workers(command_buffer);
	_submit_transfer_barriers(command_buffer);

	data->draw_graph.end(RENDER_GRAPH_REORDER, RENDER_GRAPH_FULL_BARRIERS, command_buffer,
		std::get<21>(data->frames[data->frame]));

	data->driver->command_buffer_end(command_buffer);

	_execute_frame(p_present);

	if (p_present) {
		data->screen_framebuffers.clear();
	}
	data->frame = (data->frame + 1) % data->frames.size();
	data->frames_drawn++;

	if (std::get<17>(data->frames[data->frame])) {
		data->driver->fence_wait(std::get<16>(data->frames[data->frame]));
		std::get<17>(data->frames[data->frame]) = false;
	}

	data->driver->command_pool_reset(std::get<13>(data->frames[data->frame]));
	if (p_present) {
		update_perf_report();
		data->driver->linear_uniform_set_pools_reset(data->frame);
	}
	_free_pending_resources(data->frame);

	if (std::get<5>(data->upload_staging_buffers)) {
		std::get<1>(data->upload_staging_buffers) =
			(std::get<1>(data->upload_staging_buffers) + 1) % std::get<0>(data->upload_staging_buffers).size();
		std::get<5>(data->upload_staging_buffers) = false;
	}

	if (std::get<5>(data->download_staging_buffers)) {
		std::get<1>(data->download_staging_buffers) = (std::get<1>(data->download_staging_buffers) + 1) %
												 std::get<0>(data->download_staging_buffers).size();
		std::get<5>(data->download_staging_buffers) = false;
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
	std::get<11>(pipeline) = pipeline_id;
	std::get<7>(pipeline) = p_shader;
	std::get<8>(pipeline) = shader->driver_id;
	std::get<9>(pipeline) = shader->layout_hash;
	std::get<10>(pipeline) = shader->set_formats;
	std::get<13>(pipeline) = shader->push_constant_size;
	std::get<12>(pipeline) = shader->stage_bits;

#ifdef DEBUG_ENABLED
	std::get<0>(pipeline) = p_framebuffer_format;
	std::get<1>(pipeline) = p_for_render_pass;
	std::get<2>(pipeline) = p_dynamic_state_flags;
	std::get<3>(pipeline) = p_vertex_format;
	std::get<4>(pipeline) =
		p_render_primitive == RDC::RENDER_PRIMITIVE_TRIANGLE_STRIPS_WITH_RESTART_INDEX;

	static const uint32_t primitive_divisor[RDC::RENDER_PRIMITIVE_MAX] = {
		1, 2, 1, 1, 1, 3, 1, 1, 1, 1, 1};
	std::get<5>(pipeline) = primitive_divisor[p_render_primitive];
	static const uint32_t primitive_minimum[RDC::RENDER_PRIMITIVE_MAX] = {
		1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 1};
	std::get<6>(pipeline) = primitive_minimum[p_render_primitive];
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
						std::get<0>(data->upload_staging_buffers)[std::get<1>(data->upload_staging_buffers)].first.second +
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
						std::get<0>(data->upload_staging_buffers)[std::get<1>(data->upload_staging_buffers)].first.first,
						copy_region);
					command_buffer_to_texture_copies_vector.push_back(buffer_to_texture_copy);

					std::get<0>(data->upload_staging_buffers).write[std::get<1>(data->upload_staging_buffers)].second.second = alloc_offset + alloc_size;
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
		std::get<13>(data->frames[i]) = data->driver->command_pool_create(
			data->main_queue_family, RDD::COMMAND_BUFFER_TYPE_PRIMARY);
		std::get<21>(data->frames[i]).first.first = std::get<13>(data->frames[i]);
		std::get<14>(data->frames[i]) =
			data->driver->command_buffer_create(std::get<13>(data->frames[i]));
		std::get<15>(data->frames[i]) = data->driver->semaphore_create();
		std::get<16>(data->frames[i]) = data->driver->fence_create();
		std::get<17>(data->frames[i]) = false;

		std::get<20>(data->frames[i]).resize(data->transfer_worker_pool_max_size);
		for (uint32_t j = 0; j < data->transfer_worker_pool_max_size; j++) {
			std::get<20>(data->frames[i])[j] = data->driver->semaphore_create();
		}
	}

	// Start from frame count so staging blocks and persistent dynamic buffers treat 0 as old.
	data->frames_drawn = frame_count;

	data->draw_graph.initialize(data->driver, &RenderingDevice::_render_pass_create_from_graph,
		frame_count, data->main_queue_family, 4);
	data->draw_graph.begin();

	std::get<2>(data->upload_staging_buffers) = 256 * 1024;
	std::get<3>(data->upload_staging_buffers) = 128 * 1024 * 1024;
	std::get<1>(data->upload_staging_buffers) = 0;
	std::get<5>(data->upload_staging_buffers) = false;
	std::get<4>(data->upload_staging_buffers) = RDD::BUFFER_USAGE_TRANSFER_FROM_BIT;

	std::get<2>(data->download_staging_buffers) = std::get<2>(data->upload_staging_buffers);
	std::get<3>(data->download_staging_buffers) = std::get<3>(data->upload_staging_buffers);
	std::get<1>(data->download_staging_buffers) = 0;
	std::get<5>(data->download_staging_buffers) = false;
	std::get<4>(data->download_staging_buffers) = RDD::BUFFER_USAGE_TRANSFER_TO_BIT;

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
		if (std::get<13>(data->frames[i])) {
			data->driver->command_pool_free(std::get<13>(data->frames[i]));
		}
		if (std::get<22>(data->frames[i])) {
			data->driver->timestamp_query_pool_free(std::get<22>(data->frames[i]));
		}
		if (std::get<15>(data->frames[i])) {
			data->driver->semaphore_free(std::get<15>(data->frames[i]));
		}
		if (std::get<16>(data->frames[i])) {
			data->driver->fence_free(std::get<16>(data->frames[i]));
		}

		RDG::CommandBufferPool& buffer_pool = std::get<21>(data->frames[i]);
		for (uint32_t j = 0; j < buffer_pool.second.first.size(); j++) {
			data->driver->semaphore_free(buffer_pool.second.second[j]);
		}

		for (uint32_t j = 0; j < std::get<20>(data->frames[i]).size(); j++) {
			if (std::get<20>(data->frames[i])[j]) {
				data->driver->semaphore_free(std::get<20>(data->frames[i])[j]);
			}
		}
	}

	data->frames.clear();

	for (int i = 0; i < std::get<0>(data->upload_staging_buffers).size(); i++) {
		data->driver->buffer_unmap(std::get<0>(data->upload_staging_buffers)[i].first.first);
		data->driver->buffer_free(std::get<0>(data->upload_staging_buffers)[i].first.first);
	}

	for (int i = 0; i < std::get<0>(data->download_staging_buffers).size(); i++) {
		data->driver->buffer_unmap(std::get<0>(data->download_staging_buffers)[i].first.first);
		data->driver->buffer_free(std::get<0>(data->download_staging_buffers)[i].first.first);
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
	std::get<4>(pipeline) = pipeline_id;
	std::get<0>(pipeline) = p_shader;
	std::get<1>(pipeline) = shader->driver_id;
	std::get<2>(pipeline) = shader->layout_hash;
	std::get<3>(pipeline) = shader->set_formats;
	std::get<5>(pipeline) = shader->push_constant_size;
	for (uint32_t i = 0; i < 3; i++) {
		std::get<6>(pipeline)[i] = shader->compute_local_size[i];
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
			if (std::get<17>(data->frames[i])) {
				data->driver->fence_wait(std::get<16>(data->frames[i]));
				std::get<17>(data->frames[i]) = false;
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

	if (std::get<2>(*index_array) != nullptr) {
		data->draw_graph.add_draw_list_usage(
			std::get<2>(*index_array), RDG::RESOURCE_USAGE_INDEX_BUFFER_READ);
	}

	data->draw_graph.add_draw_list_bind_index_buffer(std::get<1>(*index_array), std::get<5>(*index_array),
		std::get<3>(*index_array) * (std::get<5>(*index_array) == RDC::INDEX_BUFFER_FORMAT_UINT16 ? 2 : 4));

	data->draw_list.val_index_array_count = std::get<4>(*index_array);
#ifdef DEBUG_ENABLED
	data->draw_list.val_index_array_max_index = std::get<0>(*index_array);
	data->draw_list.val_index_buffer_uses_restart_indices =
		std::get<6>(*index_array);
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
	data->draw_list.val_vertex_format = std::get<1>(*vertex_array);
	data->draw_list.val_vertex_max_instances_allowed = std::get<3>(*vertex_array);
#endif
	data->draw_list.val_vertex_array_size = std::get<2>(*vertex_array);

	data->draw_graph.add_draw_list_bind_vertex_buffers(
		std::get<4>(*vertex_array), std::get<6>(*vertex_array));

	for (int i = 0; i < std::get<5>(*vertex_array).size(); i++) {
		data->draw_graph.add_draw_list_usage(
			std::get<5>(*vertex_array)[i], RDG::RESOURCE_USAGE_VERTEX_BUFFER_READ);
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
	framebuffer_key = &data->framebuffer_formats[std::get<0>(*framebuffer)].first.first->key();

	Point2i viewport_offset;
	Point2i viewport_size = std::get<6>(*framebuffer);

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
	operations.resize(std::get<2>(*framebuffer).size());
	clear_values.resize(std::get<2>(*framebuffer).size());
	resource_trackers.clear();
	resource_usages.clear();

	uint32_t color_index = 0;
	for (int i = 0; i < std::get<2>(*framebuffer).size(); i++) {
		RID texture_rid = std::get<2>(*framebuffer)[i];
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

	data->draw_graph.add_draw_list_begin(std::get<5>(*framebuffer),
		Rect2i(viewport_offset, viewport_size), operations, clear_values, stages, p_breadcrumb);
	data->draw_graph.add_draw_list_usages(resource_trackers, resource_usages);

	// Mark textures as bound.
	data->draw_list_bound_textures.clear();

	for (int i = 0; i < std::get<2>(*framebuffer).size(); i++) {
		Texture* texture = data->texture_owner.get_or_null(std::get<2>(*framebuffer)[i]);
		if (texture == nullptr) {
			continue;
		}

		texture->bound = true;
		data->draw_list_bound_textures.push_back(std::get<2>(*framebuffer)[i]);
	}

	_draw_list_start(Rect2i(viewport_offset, viewport_size));
#ifdef DEBUG_ENABLED
	data->draw_list_framebuffer_format = std::get<0>(*framebuffer);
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

#include "core/version_generated.gen.h" // For glslang.
#include "servers/display/display_server.h"
#ifdef MODULE_GLSLANG_ENABLED
#include "servers/display/display_server.h"
#endif

#include <thirdparty/spirv-reflect/spirv_reflect.h>
#include "servers/display/display_server.h"

/*****************/
/**** GENERIC ****/
/*****************/

const char* const RenderingDeviceCommons::FORMAT_NAMES[DATA_FORMAT_MAX] = {
	"R4G4_Unorm_Pack8",
	"R4G4B4A4_Unorm_Pack16",
	"B4G4R4A4_Unorm_Pack16",
	"R5G6B5_Unorm_Pack16",
	"B5G6R5_Unorm_Pack16",
	"R5G5B5A1_Unorm_Pack16",
	"B5G5R5A1_Unorm_Pack16",
	"A1R5G5B5_Unorm_Pack16",
	"R8_Unorm",
	"R8_Snorm",
	"R8_Uscaled",
	"R8_Sscaled",
	"R8_Uint",
	"R8_Sint",
	"R8_Srgb",
	"R8G8_Unorm",
	"R8G8_Snorm",
	"R8G8_Uscaled",
	"R8G8_Sscaled",
	"R8G8_Uint",
	"R8G8_Sint",
	"R8G8_Srgb",
	"R8G8B8_Unorm",
	"R8G8B8_Snorm",
	"R8G8B8_Uscaled",
	"R8G8B8_Sscaled",
	"R8G8B8_Uint",
	"R8G8B8_Sint",
	"R8G8B8_Srgb",
	"B8G8R8_Unorm",
	"B8G8R8_Snorm",
	"B8G8R8_Uscaled",
	"B8G8R8_Sscaled",
	"B8G8R8_Uint",
	"B8G8R8_Sint",
	"B8G8R8_Srgb",
	"R8G8B8A8_Unorm",
	"R8G8B8A8_Snorm",
	"R8G8B8A8_Uscaled",
	"R8G8B8A8_Sscaled",
	"R8G8B8A8_Uint",
	"R8G8B8A8_Sint",
	"R8G8B8A8_Srgb",
	"B8G8R8A8_Unorm",
	"B8G8R8A8_Snorm",
	"B8G8R8A8_Uscaled",
	"B8G8R8A8_Sscaled",
	"B8G8R8A8_Uint",
	"B8G8R8A8_Sint",
	"B8G8R8A8_Srgb",
	"A8B8G8R8_Unorm_Pack32",
	"A8B8G8R8_Snorm_Pack32",
	"A8B8G8R8_Uscaled_Pack32",
	"A8B8G8R8_Sscaled_Pack32",
	"A8B8G8R8_Uint_Pack32",
	"A8B8G8R8_Sint_Pack32",
	"A8B8G8R8_Srgb_Pack32",
	"A2R10G10B10_Unorm_Pack32",
	"A2R10G10B10_Snorm_Pack32",
	"A2R10G10B10_Uscaled_Pack32",
	"A2R10G10B10_Sscaled_Pack32",
	"A2R10G10B10_Uint_Pack32",
	"A2R10G10B10_Sint_Pack32",
	"A2B10G10R10_Unorm_Pack32",
	"A2B10G10R10_Snorm_Pack32",
	"A2B10G10R10_Uscaled_Pack32",
	"A2B10G10R10_Sscaled_Pack32",
	"A2B10G10R10_Uint_Pack32",
	"A2B10G10R10_Sint_Pack32",
	"R16_Unorm",
	"R16_Snorm",
	"R16_Uscaled",
	"R16_Sscaled",
	"R16_Uint",
	"R16_Sint",
	"R16_Sfloat",
	"R16G16_Unorm",
	"R16G16_Snorm",
	"R16G16_Uscaled",
	"R16G16_Sscaled",
	"R16G16_Uint",
	"R16G16_Sint",
	"R16G16_Sfloat",
	"R16G16B16_Unorm",
	"R16G16B16_Snorm",
	"R16G16B16_Uscaled",
	"R16G16B16_Sscaled",
	"R16G16B16_Uint",
	"R16G16B16_Sint",
	"R16G16B16_Sfloat",
	"R16G16B16A16_Unorm",
	"R16G16B16A16_Snorm",
	"R16G16B16A16_Uscaled",
	"R16G16B16A16_Sscaled",
	"R16G16B16A16_Uint",
	"R16G16B16A16_Sint",
	"R16G16B16A16_Sfloat",
	"R32_Uint",
	"R32_Sint",
	"R32_Sfloat",
	"R32G32_Uint",
	"R32G32_Sint",
	"R32G32_Sfloat",
	"R32G32B32_Uint",
	"R32G32B32_Sint",
	"R32G32B32_Sfloat",
	"R32G32B32A32_Uint",
	"R32G32B32A32_Sint",
	"R32G32B32A32_Sfloat",
	"R64_Uint",
	"R64_Sint",
	"R64_Sfloat",
	"R64G64_Uint",
	"R64G64_Sint",
	"R64G64_Sfloat",
	"R64G64B64_Uint",
	"R64G64B64_Sint",
	"R64G64B64_Sfloat",
	"R64G64B64A64_Uint",
	"R64G64B64A64_Sint",
	"R64G64B64A64_Sfloat",
	"B10G11R11_Ufloat_Pack32",
	"E5B9G9R9_Ufloat_Pack32",
	"D16_Unorm",
	"X8_D24_Unorm_Pack32",
	"D32_Sfloat",
	"S8_Uint",
	"D16_Unorm_S8_Uint",
	"D24_Unorm_S8_Uint",
	"D32_Sfloat_S8_Uint",
	"Bc1_Rgb_Unorm_Block",
	"Bc1_Rgb_Srgb_Block",
	"Bc1_Rgba_Unorm_Block",
	"Bc1_Rgba_Srgb_Block",
	"Bc2_Unorm_Block",
	"Bc2_Srgb_Block",
	"Bc3_Unorm_Block",
	"Bc3_Srgb_Block",
	"Bc4_Unorm_Block",
	"Bc4_Snorm_Block",
	"Bc5_Unorm_Block",
	"Bc5_Snorm_Block",
	"Bc6H_Ufloat_Block",
	"Bc6H_Sfloat_Block",
	"Bc7_Unorm_Block",
	"Bc7_Srgb_Block",
	"Etc2_R8G8B8_Unorm_Block",
	"Etc2_R8G8B8_Srgb_Block",
	"Etc2_R8G8B8A1_Unorm_Block",
	"Etc2_R8G8B8A1_Srgb_Block",
	"Etc2_R8G8B8A8_Unorm_Block",
	"Etc2_R8G8B8A8_Srgb_Block",
	"Eac_R11_Unorm_Block",
	"Eac_R11_Snorm_Block",
	"Eac_R11G11_Unorm_Block",
	"Eac_R11G11_Snorm_Block",
	"Astc_4X4_Unorm_Block",
	"Astc_4X4_Srgb_Block",
	"Astc_5X4_Unorm_Block",
	"Astc_5X4_Srgb_Block",
	"Astc_5X5_Unorm_Block",
	"Astc_5X5_Srgb_Block",
	"Astc_6X5_Unorm_Block",
	"Astc_6X5_Srgb_Block",
	"Astc_6X6_Unorm_Block",
	"Astc_6X6_Srgb_Block",
	"Astc_8X5_Unorm_Block",
	"Astc_8X5_Srgb_Block",
	"Astc_8X6_Unorm_Block",
	"Astc_8X6_Srgb_Block",
	"Astc_8X8_Unorm_Block",
	"Astc_8X8_Srgb_Block",
	"Astc_10X5_Unorm_Block",
	"Astc_10X5_Srgb_Block",
	"Astc_10X6_Unorm_Block",
	"Astc_10X6_Srgb_Block",
	"Astc_10X8_Unorm_Block",
	"Astc_10X8_Srgb_Block",
	"Astc_10X10_Unorm_Block",
	"Astc_10X10_Srgb_Block",
	"Astc_12X10_Unorm_Block",
	"Astc_12X10_Srgb_Block",
	"Astc_12X12_Unorm_Block",
	"Astc_12X12_Srgb_Block",
	"G8B8G8R8_422_Unorm",
	"B8G8R8G8_422_Unorm",
	"G8_B8_R8_3Plane_420_Unorm",
	"G8_B8R8_2Plane_420_Unorm",
	"G8_B8_R8_3Plane_422_Unorm",
	"G8_B8R8_2Plane_422_Unorm",
	"G8_B8_R8_3Plane_444_Unorm",
	"R10X6_Unorm_Pack16",
	"R10X6G10X6_Unorm_2Pack16",
	"R10X6G10X6B10X6A10X6_Unorm_4Pack16",
	"G10X6B10X6G10X6R10X6_422_Unorm_4Pack16",
	"B10X6G10X6R10X6G10X6_422_Unorm_4Pack16",
	"G10X6_B10X6_R10X6_3Plane_420_Unorm_3Pack16",
	"G10X6_B10X6R10X6_2Plane_420_Unorm_3Pack16",
	"G10X6_B10X6_R10X6_3Plane_422_Unorm_3Pack16",
	"G10X6_B10X6R10X6_2Plane_422_Unorm_3Pack16",
	"G10X6_B10X6_R10X6_3Plane_444_Unorm_3Pack16",
	"R12X4_Unorm_Pack16",
	"R12X4G12X4_Unorm_2Pack16",
	"R12X4G12X4B12X4A12X4_Unorm_4Pack16",
	"G12X4B12X4G12X4R12X4_422_Unorm_4Pack16",
	"B12X4G12X4R12X4G12X4_422_Unorm_4Pack16",
	"G12X4_B12X4_R12X4_3Plane_420_Unorm_3Pack16",
	"G12X4_B12X4R12X4_2Plane_420_Unorm_3Pack16",
	"G12X4_B12X4_R12X4_3Plane_422_Unorm_3Pack16",
	"G12X4_B12X4R12X4_2Plane_422_Unorm_3Pack16",
	"G12X4_B12X4_R12X4_3Plane_444_Unorm_3Pack16",
	"G16B16G16R16_422_Unorm",
	"B16G16R16G16_422_Unorm",
	"G16_B16_R16_3Plane_420_Unorm",
	"G16_B16R16_2Plane_420_Unorm",
	"G16_B16_R16_3Plane_422_Unorm",
	"G16_B16R16_2Plane_422_Unorm",
	"G16_B16_R16_3Plane_444_Unorm",
	"Astc_4X4_Sfloat_Block",
	"Astc_5X4_Sfloat_Block",
	"Astc_5X5_Sfloat_Block",
	"Astc_6X5_Sfloat_Block",
	"Astc_6X6_Sfloat_Block",
	"Astc_8X5_Sfloat_Block",
	"Astc_8X6_Sfloat_Block",
	"Astc_8X8_Sfloat_Block",
	"Astc_10X5_Sfloat_Block",
	"Astc_10X6_Sfloat_Block",
	"Astc_10X8_Sfloat_Block",
	"Astc_10X10_Sfloat_Block",
	"Astc_12X10_Sfloat_Block",
	"Astc_12X12_Sfloat_Block",
};

/*****************/
/**** TEXTURE ****/
/*****************/

const char* const RenderingDeviceCommons::TEXTURE_TYPE_NAMES[TEXTURE_TYPE_MAX] = {
	"1D",
	"2D",
	"3D",
	"Cube",
	"1DArray",
	"2DArray",
	"CubeArray",
};

const uint32_t RenderingDeviceCommons::TEXTURE_SAMPLES_COUNT[TEXTURE_SAMPLES_MAX] = {
	1, 2, 4, 8, 16, 32, 64};

uint32_t RenderingDeviceCommons::get_image_format_pixel_size(DataFormat p_format)
{
	switch (p_format) {
	case DATA_FORMAT_R4G4_UNORM_PACK8:
		return 1;
	case DATA_FORMAT_R4G4B4A4_UNORM_PACK16:
	case DATA_FORMAT_B4G4R4A4_UNORM_PACK16:
	case DATA_FORMAT_R5G6B5_UNORM_PACK16:
	case DATA_FORMAT_B5G6R5_UNORM_PACK16:
	case DATA_FORMAT_R5G5B5A1_UNORM_PACK16:
	case DATA_FORMAT_B5G5R5A1_UNORM_PACK16:
	case DATA_FORMAT_A1R5G5B5_UNORM_PACK16:
		return 2;
	case DATA_FORMAT_R8_UNORM:
	case DATA_FORMAT_R8_SNORM:
	case DATA_FORMAT_R8_USCALED:
	case DATA_FORMAT_R8_SSCALED:
	case DATA_FORMAT_R8_UINT:
	case DATA_FORMAT_R8_SINT:
	case DATA_FORMAT_R8_SRGB:
		return 1;
	case DATA_FORMAT_R8G8_UNORM:
	case DATA_FORMAT_R8G8_SNORM:
	case DATA_FORMAT_R8G8_USCALED:
	case DATA_FORMAT_R8G8_SSCALED:
	case DATA_FORMAT_R8G8_UINT:
	case DATA_FORMAT_R8G8_SINT:
	case DATA_FORMAT_R8G8_SRGB:
		return 2;
	case DATA_FORMAT_R8G8B8_UNORM:
	case DATA_FORMAT_R8G8B8_SNORM:
	case DATA_FORMAT_R8G8B8_USCALED:
	case DATA_FORMAT_R8G8B8_SSCALED:
	case DATA_FORMAT_R8G8B8_UINT:
	case DATA_FORMAT_R8G8B8_SINT:
	case DATA_FORMAT_R8G8B8_SRGB:
	case DATA_FORMAT_B8G8R8_UNORM:
	case DATA_FORMAT_B8G8R8_SNORM:
	case DATA_FORMAT_B8G8R8_USCALED:
	case DATA_FORMAT_B8G8R8_SSCALED:
	case DATA_FORMAT_B8G8R8_UINT:
	case DATA_FORMAT_B8G8R8_SINT:
	case DATA_FORMAT_B8G8R8_SRGB:
		return 3;
	case DATA_FORMAT_R8G8B8A8_UNORM:
	case DATA_FORMAT_R8G8B8A8_SNORM:
	case DATA_FORMAT_R8G8B8A8_USCALED:
	case DATA_FORMAT_R8G8B8A8_SSCALED:
	case DATA_FORMAT_R8G8B8A8_UINT:
	case DATA_FORMAT_R8G8B8A8_SINT:
	case DATA_FORMAT_R8G8B8A8_SRGB:
	case DATA_FORMAT_B8G8R8A8_UNORM:
	case DATA_FORMAT_B8G8R8A8_SNORM:
	case DATA_FORMAT_B8G8R8A8_USCALED:
	case DATA_FORMAT_B8G8R8A8_SSCALED:
	case DATA_FORMAT_B8G8R8A8_UINT:
	case DATA_FORMAT_B8G8R8A8_SINT:
	case DATA_FORMAT_B8G8R8A8_SRGB:
		return 4;
	case DATA_FORMAT_A8B8G8R8_UNORM_PACK32:
	case DATA_FORMAT_A8B8G8R8_SNORM_PACK32:
	case DATA_FORMAT_A8B8G8R8_USCALED_PACK32:
	case DATA_FORMAT_A8B8G8R8_SSCALED_PACK32:
	case DATA_FORMAT_A8B8G8R8_UINT_PACK32:
	case DATA_FORMAT_A8B8G8R8_SINT_PACK32:
	case DATA_FORMAT_A8B8G8R8_SRGB_PACK32:
	case DATA_FORMAT_A2R10G10B10_UNORM_PACK32:
	case DATA_FORMAT_A2R10G10B10_SNORM_PACK32:
	case DATA_FORMAT_A2R10G10B10_USCALED_PACK32:
	case DATA_FORMAT_A2R10G10B10_SSCALED_PACK32:
	case DATA_FORMAT_A2R10G10B10_UINT_PACK32:
	case DATA_FORMAT_A2R10G10B10_SINT_PACK32:
	case DATA_FORMAT_A2B10G10R10_UNORM_PACK32:
	case DATA_FORMAT_A2B10G10R10_SNORM_PACK32:
	case DATA_FORMAT_A2B10G10R10_USCALED_PACK32:
	case DATA_FORMAT_A2B10G10R10_SSCALED_PACK32:
	case DATA_FORMAT_A2B10G10R10_UINT_PACK32:
	case DATA_FORMAT_A2B10G10R10_SINT_PACK32:
		return 4;
	case DATA_FORMAT_R16_UNORM:
	case DATA_FORMAT_R16_SNORM:
	case DATA_FORMAT_R16_USCALED:
	case DATA_FORMAT_R16_SSCALED:
	case DATA_FORMAT_R16_UINT:
	case DATA_FORMAT_R16_SINT:
	case DATA_FORMAT_R16_SFLOAT:
		return 2;
	case DATA_FORMAT_R16G16_UNORM:
	case DATA_FORMAT_R16G16_SNORM:
	case DATA_FORMAT_R16G16_USCALED:
	case DATA_FORMAT_R16G16_SSCALED:
	case DATA_FORMAT_R16G16_UINT:
	case DATA_FORMAT_R16G16_SINT:
	case DATA_FORMAT_R16G16_SFLOAT:
		return 4;
	case DATA_FORMAT_R16G16B16_UNORM:
	case DATA_FORMAT_R16G16B16_SNORM:
	case DATA_FORMAT_R16G16B16_USCALED:
	case DATA_FORMAT_R16G16B16_SSCALED:
	case DATA_FORMAT_R16G16B16_UINT:
	case DATA_FORMAT_R16G16B16_SINT:
	case DATA_FORMAT_R16G16B16_SFLOAT:
		return 6;
	case DATA_FORMAT_R16G16B16A16_UNORM:
	case DATA_FORMAT_R16G16B16A16_SNORM:
	case DATA_FORMAT_R16G16B16A16_USCALED:
	case DATA_FORMAT_R16G16B16A16_SSCALED:
	case DATA_FORMAT_R16G16B16A16_UINT:
	case DATA_FORMAT_R16G16B16A16_SINT:
	case DATA_FORMAT_R16G16B16A16_SFLOAT:
		return 8;
	case DATA_FORMAT_R32_UINT:
	case DATA_FORMAT_R32_SINT:
	case DATA_FORMAT_R32_SFLOAT:
		return 4;
	case DATA_FORMAT_R32G32_UINT:
	case DATA_FORMAT_R32G32_SINT:
	case DATA_FORMAT_R32G32_SFLOAT:
		return 8;
	case DATA_FORMAT_R32G32B32_UINT:
	case DATA_FORMAT_R32G32B32_SINT:
	case DATA_FORMAT_R32G32B32_SFLOAT:
		return 12;
	case DATA_FORMAT_R32G32B32A32_UINT:
	case DATA_FORMAT_R32G32B32A32_SINT:
	case DATA_FORMAT_R32G32B32A32_SFLOAT:
		return 16;
	case DATA_FORMAT_R64_UINT:
	case DATA_FORMAT_R64_SINT:
	case DATA_FORMAT_R64_SFLOAT:
		return 8;
	case DATA_FORMAT_R64G64_UINT:
	case DATA_FORMAT_R64G64_SINT:
	case DATA_FORMAT_R64G64_SFLOAT:
		return 16;
	case DATA_FORMAT_R64G64B64_UINT:
	case DATA_FORMAT_R64G64B64_SINT:
	case DATA_FORMAT_R64G64B64_SFLOAT:
		return 24;
	case DATA_FORMAT_R64G64B64A64_UINT:
	case DATA_FORMAT_R64G64B64A64_SINT:
	case DATA_FORMAT_R64G64B64A64_SFLOAT:
		return 32;
	case DATA_FORMAT_B10G11R11_UFLOAT_PACK32:
	case DATA_FORMAT_E5B9G9R9_UFLOAT_PACK32:
		return 4;
	case DATA_FORMAT_D16_UNORM:
		return 2;
	case DATA_FORMAT_X8_D24_UNORM_PACK32:
		return 4;
	case DATA_FORMAT_D32_SFLOAT:
		return 4;
	case DATA_FORMAT_S8_UINT:
		return 1;
	case DATA_FORMAT_D16_UNORM_S8_UINT:
		return 4;
	case DATA_FORMAT_D24_UNORM_S8_UINT:
		return 4;
	case DATA_FORMAT_D32_SFLOAT_S8_UINT:
		return 5; // ?
	case DATA_FORMAT_BC1_RGB_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGB_SRGB_BLOCK:
	case DATA_FORMAT_BC1_RGBA_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGBA_SRGB_BLOCK:
	case DATA_FORMAT_BC2_UNORM_BLOCK:
	case DATA_FORMAT_BC2_SRGB_BLOCK:
	case DATA_FORMAT_BC3_UNORM_BLOCK:
	case DATA_FORMAT_BC3_SRGB_BLOCK:
	case DATA_FORMAT_BC4_UNORM_BLOCK:
	case DATA_FORMAT_BC4_SNORM_BLOCK:
	case DATA_FORMAT_BC5_UNORM_BLOCK:
	case DATA_FORMAT_BC5_SNORM_BLOCK:
	case DATA_FORMAT_BC6H_UFLOAT_BLOCK:
	case DATA_FORMAT_BC6H_SFLOAT_BLOCK:
	case DATA_FORMAT_BC7_UNORM_BLOCK:
	case DATA_FORMAT_BC7_SRGB_BLOCK:
		return 1;
	case DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK:
		return 1;
	case DATA_FORMAT_EAC_R11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11_SNORM_BLOCK:
	case DATA_FORMAT_EAC_R11G11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11G11_SNORM_BLOCK:
		return 1;
	case DATA_FORMAT_ASTC_4x4_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_4x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x4_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_5x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x12_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_5x4_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SFLOAT_BLOCK:
		return 1;
	case DATA_FORMAT_G8B8G8R8_422_UNORM:
	case DATA_FORMAT_B8G8R8G8_422_UNORM:
		return 4;
	case DATA_FORMAT_G8_B8_R8_3PLANE_420_UNORM:
	case DATA_FORMAT_G8_B8R8_2PLANE_420_UNORM:
	case DATA_FORMAT_G8_B8_R8_3PLANE_422_UNORM:
	case DATA_FORMAT_G8_B8R8_2PLANE_422_UNORM:
	case DATA_FORMAT_G8_B8_R8_3PLANE_444_UNORM:
		return 4;
	case DATA_FORMAT_R10X6_UNORM_PACK16:
	case DATA_FORMAT_R10X6G10X6_UNORM_2PACK16:
	case DATA_FORMAT_R10X6G10X6B10X6A10X6_UNORM_4PACK16:
	case DATA_FORMAT_G10X6B10X6G10X6R10X6_422_UNORM_4PACK16:
	case DATA_FORMAT_B10X6G10X6R10X6G10X6_422_UNORM_4PACK16:
	case DATA_FORMAT_G10X6_B10X6_R10X6_3PLANE_420_UNORM_3PACK16:
	case DATA_FORMAT_G10X6_B10X6R10X6_2PLANE_420_UNORM_3PACK16:
	case DATA_FORMAT_G10X6_B10X6_R10X6_3PLANE_422_UNORM_3PACK16:
	case DATA_FORMAT_G10X6_B10X6R10X6_2PLANE_422_UNORM_3PACK16:
	case DATA_FORMAT_G10X6_B10X6_R10X6_3PLANE_444_UNORM_3PACK16:
	case DATA_FORMAT_R12X4_UNORM_PACK16:
	case DATA_FORMAT_R12X4G12X4_UNORM_2PACK16:
	case DATA_FORMAT_R12X4G12X4B12X4A12X4_UNORM_4PACK16:
	case DATA_FORMAT_G12X4B12X4G12X4R12X4_422_UNORM_4PACK16:
	case DATA_FORMAT_B12X4G12X4R12X4G12X4_422_UNORM_4PACK16:
	case DATA_FORMAT_G12X4_B12X4_R12X4_3PLANE_420_UNORM_3PACK16:
	case DATA_FORMAT_G12X4_B12X4R12X4_2PLANE_420_UNORM_3PACK16:
	case DATA_FORMAT_G12X4_B12X4_R12X4_3PLANE_422_UNORM_3PACK16:
	case DATA_FORMAT_G12X4_B12X4R12X4_2PLANE_422_UNORM_3PACK16:
	case DATA_FORMAT_G12X4_B12X4_R12X4_3PLANE_444_UNORM_3PACK16:
		return 2;
	case DATA_FORMAT_G16B16G16R16_422_UNORM:
	case DATA_FORMAT_B16G16R16G16_422_UNORM:
	case DATA_FORMAT_G16_B16_R16_3PLANE_420_UNORM:
	case DATA_FORMAT_G16_B16R16_2PLANE_420_UNORM:
	case DATA_FORMAT_G16_B16_R16_3PLANE_422_UNORM:
	case DATA_FORMAT_G16_B16R16_2PLANE_422_UNORM:
	case DATA_FORMAT_G16_B16_R16_3PLANE_444_UNORM:
		return 8;
	default: {
		ERR_PRINT("Format not handled, bug");
	}
	}

	return 1;
}

// https://www.khronos.org/registry/DataFormat/specs/1.1/dataformat.1.1.pdf
void RenderingDeviceCommons::get_compressed_image_format_block_dimensions(
	DataFormat p_format, uint32_t& r_w, uint32_t& r_h)
{
	switch (p_format) {
	case DATA_FORMAT_BC1_RGB_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGB_SRGB_BLOCK:
	case DATA_FORMAT_BC1_RGBA_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGBA_SRGB_BLOCK:
	case DATA_FORMAT_BC2_UNORM_BLOCK:
	case DATA_FORMAT_BC2_SRGB_BLOCK:
	case DATA_FORMAT_BC3_UNORM_BLOCK:
	case DATA_FORMAT_BC3_SRGB_BLOCK:
	case DATA_FORMAT_BC4_UNORM_BLOCK:
	case DATA_FORMAT_BC4_SNORM_BLOCK:
	case DATA_FORMAT_BC5_UNORM_BLOCK:
	case DATA_FORMAT_BC5_SNORM_BLOCK:
	case DATA_FORMAT_BC6H_UFLOAT_BLOCK:
	case DATA_FORMAT_BC6H_SFLOAT_BLOCK:
	case DATA_FORMAT_BC7_UNORM_BLOCK:
	case DATA_FORMAT_BC7_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK:
	case DATA_FORMAT_EAC_R11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11_SNORM_BLOCK:
	case DATA_FORMAT_EAC_R11G11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11G11_SNORM_BLOCK:
	case DATA_FORMAT_ASTC_4x4_UNORM_BLOCK: // Again, not sure about astc.
	case DATA_FORMAT_ASTC_4x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK: {
		r_w = 4;
		r_h = 4;
	} break;
	case DATA_FORMAT_ASTC_6x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK: {
		r_w = 6;
		r_h = 6;
	} break;
	case DATA_FORMAT_ASTC_5x4_UNORM_BLOCK: // Unsupported
	case DATA_FORMAT_ASTC_5x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x4_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_5x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_6x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SFLOAT_BLOCK: {
		r_w = 4;
		r_h = 4;
	} break;
	case DATA_FORMAT_ASTC_8x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK: {
		r_w = 8;
		r_h = 8;
	} break;
	case DATA_FORMAT_ASTC_10x5_UNORM_BLOCK: // Unsupported
	case DATA_FORMAT_ASTC_10x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x12_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SFLOAT_BLOCK:
		r_w = 4;
		r_h = 4;
		return;
	default: {
		r_w = 1;
		r_h = 1;
	}
	}
}

uint32_t RenderingDeviceCommons::get_compressed_image_format_block_byte_size(DataFormat p_format)
{
	switch (p_format) {
	case DATA_FORMAT_BC1_RGB_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGB_SRGB_BLOCK:
	case DATA_FORMAT_BC1_RGBA_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGBA_SRGB_BLOCK:
		return 8;
	case DATA_FORMAT_BC2_UNORM_BLOCK:
	case DATA_FORMAT_BC2_SRGB_BLOCK:
		return 16;
	case DATA_FORMAT_BC3_UNORM_BLOCK:
	case DATA_FORMAT_BC3_SRGB_BLOCK:
		return 16;
	case DATA_FORMAT_BC4_UNORM_BLOCK:
	case DATA_FORMAT_BC4_SNORM_BLOCK:
		return 8;
	case DATA_FORMAT_BC5_UNORM_BLOCK:
	case DATA_FORMAT_BC5_SNORM_BLOCK:
		return 16;
	case DATA_FORMAT_BC6H_UFLOAT_BLOCK:
	case DATA_FORMAT_BC6H_SFLOAT_BLOCK:
		return 16;
	case DATA_FORMAT_BC7_UNORM_BLOCK:
	case DATA_FORMAT_BC7_SRGB_BLOCK:
		return 16;
	case DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK:
		return 8;
	case DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK:
		return 8;
	case DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK:
		return 16;
	case DATA_FORMAT_EAC_R11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11_SNORM_BLOCK:
		return 8;
	case DATA_FORMAT_EAC_R11G11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11G11_SNORM_BLOCK:
		return 16;
	case DATA_FORMAT_ASTC_4x4_UNORM_BLOCK: // Again, not sure about astc.
	case DATA_FORMAT_ASTC_4x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_5x4_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_5x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x4_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_5x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_6x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_6x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x12_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SFLOAT_BLOCK:
		return 16;
	default: {
	}
	}
	return 1;
}

uint32_t RenderingDeviceCommons::get_compressed_image_format_pixels_shifted(
	DataFormat p_format, uint32_t p_pixels)
{
	switch (p_format) {
	case DATA_FORMAT_BC1_RGB_UNORM_BLOCK: // These formats are half byte size, so rshift is 1.
	case DATA_FORMAT_BC1_RGB_SRGB_BLOCK:
	case DATA_FORMAT_BC1_RGBA_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGBA_SRGB_BLOCK:
	case DATA_FORMAT_BC4_UNORM_BLOCK:
	case DATA_FORMAT_BC4_SNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK:
	case DATA_FORMAT_EAC_R11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11_SNORM_BLOCK:
		return (p_pixels >> 1);
	case DATA_FORMAT_ASTC_6x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK:
		return (p_pixels * 4) / 9;
	case DATA_FORMAT_ASTC_8x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK:
		return (p_pixels >> 2);
	default:
		return p_pixels;
	}
}

uint32_t RenderingDeviceCommons::get_image_format_required_size(DataFormat p_format,
	uint32_t p_width, uint32_t p_height, uint32_t p_depth, uint32_t p_mipmaps, uint32_t* r_blockw,
	uint32_t* r_blockh, uint32_t* r_depth)
{
	ERR_FAIL_COND_V(p_mipmaps == 0, 0);
	uint32_t w = p_width;
	uint32_t h = p_height;
	uint32_t d = p_depth;

	uint32_t size = 0;

	uint32_t pixel_size = get_image_format_pixel_size(p_format);
	uint32_t blockw = 0;
	uint32_t blockh = 0;
	get_compressed_image_format_block_dimensions(p_format, blockw, blockh);

	for (uint32_t i = 0; i < p_mipmaps; i++) {
		uint32_t bw = STEPIFY(w, blockw);
		uint32_t bh = STEPIFY(h, blockh);

		uint32_t s = bw * bh;

		s *= pixel_size;
		s = get_compressed_image_format_pixels_shifted(p_format, s);
		size += s * d;
		if (r_blockw) {
			*r_blockw = bw;
		}
		if (r_blockh) {
			*r_blockh = bh;
		}
		if (r_depth) {
			*r_depth = d;
		}
		w = MAX(blockw, w >> 1);
		h = MAX(blockh, h >> 1);
		d = MAX(1u, d >> 1);
	}

	return size;
}

uint32_t RenderingDeviceCommons::get_image_required_mipmaps(
	uint32_t p_width, uint32_t p_height, uint32_t p_depth)
{
	// Formats and block size don't really matter here since they can all go down to 1px (even if
	// block is larger).
	uint32_t w = p_width;
	uint32_t h = p_height;
	uint32_t d = p_depth;

	uint32_t mipmaps = 1;

	while (true) {
		if (w == 1 && h == 1 && d == 1) {
			break;
		}

		w = MAX(1u, w >> 1);
		h = MAX(1u, h >> 1);
		d = MAX(1u, d >> 1);

		mipmaps++;
	}

	return mipmaps;
}

bool RenderingDeviceCommons::format_has_depth(DataFormat p_format)
{
	switch (p_format) {
	case DATA_FORMAT_D16_UNORM:
	case DATA_FORMAT_X8_D24_UNORM_PACK32:
	case DATA_FORMAT_D32_SFLOAT:
	case DATA_FORMAT_D16_UNORM_S8_UINT:
	case DATA_FORMAT_D24_UNORM_S8_UINT:
	case DATA_FORMAT_D32_SFLOAT_S8_UINT:
		return true;
	default: {
	}
	}
	return false;
}

bool RenderingDeviceCommons::format_has_stencil(DataFormat p_format)
{
	switch (p_format) {
	case DATA_FORMAT_S8_UINT:
	case DATA_FORMAT_D16_UNORM_S8_UINT:
	case DATA_FORMAT_D24_UNORM_S8_UINT:
	case DATA_FORMAT_D32_SFLOAT_S8_UINT: {
		return true;
	}
	default: {
	}
	}
	return false;
}

uint32_t RenderingDeviceCommons::format_get_plane_count(DataFormat p_format)
{
	uint32_t planes = 1;
	switch (p_format) {
	case DATA_FORMAT_D16_UNORM_S8_UINT:
	case DATA_FORMAT_D24_UNORM_S8_UINT:
	case DATA_FORMAT_D32_SFLOAT_S8_UINT: {
		planes = 2;
		break;
	}
	default: {
	}
	}
	DEV_ASSERT(planes <= MAX_IMAGE_FORMAT_PLANES);
	return planes;
}

/*****************/
/**** SAMPLER ****/
/*****************/

const Color RenderingDeviceCommons::SAMPLER_BORDER_COLOR_VALUE[SAMPLER_BORDER_COLOR_MAX] = {
	Color(0, 0, 0, 0),
	Color(0, 0, 0, 0),
	Color(0, 0, 0, 1),
	Color(0, 0, 0, 1),
	Color(1, 1, 1, 1),
	Color(1, 1, 1, 1),
};

/**********************/
/**** VERTEX ARRAY ****/
/**********************/

uint32_t RenderingDeviceCommons::get_format_vertex_size(DataFormat p_format)
{
	switch (p_format) {
	case DATA_FORMAT_R8_UNORM:
	case DATA_FORMAT_R8_SNORM:
	case DATA_FORMAT_R8_UINT:
	case DATA_FORMAT_R8_SINT:
	case DATA_FORMAT_R8G8_UNORM:
	case DATA_FORMAT_R8G8_SNORM:
	case DATA_FORMAT_R8G8_UINT:
	case DATA_FORMAT_R8G8_SINT:
	case DATA_FORMAT_R8G8B8_UNORM:
	case DATA_FORMAT_R8G8B8_SNORM:
	case DATA_FORMAT_R8G8B8_UINT:
	case DATA_FORMAT_R8G8B8_SINT:
	case DATA_FORMAT_B8G8R8_UNORM:
	case DATA_FORMAT_B8G8R8_SNORM:
	case DATA_FORMAT_B8G8R8_UINT:
	case DATA_FORMAT_B8G8R8_SINT:
	case DATA_FORMAT_R8G8B8A8_UNORM:
	case DATA_FORMAT_R8G8B8A8_SNORM:
	case DATA_FORMAT_R8G8B8A8_UINT:
	case DATA_FORMAT_R8G8B8A8_SINT:
	case DATA_FORMAT_B8G8R8A8_UNORM:
	case DATA_FORMAT_B8G8R8A8_SNORM:
	case DATA_FORMAT_B8G8R8A8_UINT:
	case DATA_FORMAT_B8G8R8A8_SINT:
	case DATA_FORMAT_A2B10G10R10_UNORM_PACK32:
		return 4;
	case DATA_FORMAT_R16_UNORM:
	case DATA_FORMAT_R16_SNORM:
	case DATA_FORMAT_R16_UINT:
	case DATA_FORMAT_R16_SINT:
	case DATA_FORMAT_R16_SFLOAT:
		return 4;
	case DATA_FORMAT_R16G16_UNORM:
	case DATA_FORMAT_R16G16_SNORM:
	case DATA_FORMAT_R16G16_UINT:
	case DATA_FORMAT_R16G16_SINT:
	case DATA_FORMAT_R16G16_SFLOAT:
		return 4;
	case DATA_FORMAT_R16G16B16_UNORM:
	case DATA_FORMAT_R16G16B16_SNORM:
	case DATA_FORMAT_R16G16B16_UINT:
	case DATA_FORMAT_R16G16B16_SINT:
	case DATA_FORMAT_R16G16B16_SFLOAT:
		return 8;
	case DATA_FORMAT_R16G16B16A16_UNORM:
	case DATA_FORMAT_R16G16B16A16_SNORM:
	case DATA_FORMAT_R16G16B16A16_UINT:
	case DATA_FORMAT_R16G16B16A16_SINT:
	case DATA_FORMAT_R16G16B16A16_SFLOAT:
		return 8;
	case DATA_FORMAT_R32_UINT:
	case DATA_FORMAT_R32_SINT:
	case DATA_FORMAT_R32_SFLOAT:
		return 4;
	case DATA_FORMAT_R32G32_UINT:
	case DATA_FORMAT_R32G32_SINT:
	case DATA_FORMAT_R32G32_SFLOAT:
		return 8;
	case DATA_FORMAT_R32G32B32_UINT:
	case DATA_FORMAT_R32G32B32_SINT:
	case DATA_FORMAT_R32G32B32_SFLOAT:
		return 12;
	case DATA_FORMAT_R32G32B32A32_UINT:
	case DATA_FORMAT_R32G32B32A32_SINT:
	case DATA_FORMAT_R32G32B32A32_SFLOAT:
		return 16;
	case DATA_FORMAT_R64_UINT:
	case DATA_FORMAT_R64_SINT:
	case DATA_FORMAT_R64_SFLOAT:
		return 8;
	case DATA_FORMAT_R64G64_UINT:
	case DATA_FORMAT_R64G64_SINT:
	case DATA_FORMAT_R64G64_SFLOAT:
		return 16;
	case DATA_FORMAT_R64G64B64_UINT:
	case DATA_FORMAT_R64G64B64_SINT:
	case DATA_FORMAT_R64G64B64_SFLOAT:
		return 24;
	case DATA_FORMAT_R64G64B64A64_UINT:
	case DATA_FORMAT_R64G64B64A64_SINT:
	case DATA_FORMAT_R64G64B64A64_SFLOAT:
		return 32;
	default:
		return 0;
	}
}

/****************/
/**** SHADER ****/
/****************/

const char* RenderingDeviceCommons::SHADER_STAGE_NAMES[SHADER_STAGE_MAX] = {
	"Vertex",
	"Fragment",
	"TesselationControl",
	"TesselationEvaluation",
	"Compute",
};

Error RDShaderFile::parse_versions_from_text(const String& p_text, const String p_defines,
	OpenIncludeFunction p_include_func, void* p_include_func_userdata)
{
	Vector<String> lines = p_text.split("\n");

	bool reading_versions = false;
	bool stage_found[RDC::SHADER_STAGE_MAX] = {};
	RDC::ShaderStage stage = RDC::SHADER_STAGE_MAX;
	static const char* stage_str[RDC::SHADER_STAGE_MAX] = {
		"vertex",
		"fragment",
		"tesselation_control",
		"tesselation_evaluation",
		"compute",
		"raygen",
		"any_hit",
		"closest_hit",
		"miss",
		"intersection",
	};
	String stage_code[RDC::SHADER_STAGE_MAX];
	int stages_found = 0;
	HashMap<String, String> version_texts;

	versions.clear();
	base_error = "";

	for (int lidx = 0; lidx < lines.size(); lidx++) {
		String line = lines[lidx];

		{
			String ls = line.strip_edges();
			if (ls.begins_with("#[") && ls.ends_with("]")) {
				String section = ls.substr(2, ls.length() - 3).strip_edges();
				if (section == "versions") {
					if (stages_found) {
						base_error =
							"Invalid shader file, #[versions] must be the first section found.";
						break;
					}
					reading_versions = true;
				}
				else {
					for (int i = 0; i < RDC::SHADER_STAGE_MAX; i++) {
						if (section == stage_str[i]) {
							if (stage_found[i]) {
								base_error = "Invalid shader file, stage appears twice: " + section;
								break;
							}

							stage_found[i] = true;
							stages_found++;

							stage = RDC::ShaderStage(i);
							reading_versions = false;
							break;
						}
					}

					if (!base_error.is_empty()) {
						break;
					}
				}

				continue;
			}
		}

		if (stage == RDC::SHADER_STAGE_MAX && !line.strip_edges().is_empty()) {
			line = line.strip_edges();
			if (line.begins_with("//") || line.begins_with("/*")) {
				continue; // assuming comment (single line)
			}
		}

		if (reading_versions) {
			String l = line.strip_edges();
			if (!l.is_empty()) {
				if (!l.contains_char('=')) {
					base_error = "Missing `=` in '" + l +
								 "'. Version syntax is `version = \"<defines with C escaping>\";`.";
					break;
				}
				if (!l.contains_char(';')) {
					// We don't require a semicolon per se, but it's needed for clang-format to
					// handle things properly.
					base_error = "Missing `;` in '" + l +
								 "'. Version syntax is `version = \"<defines with C escaping>\";`.";
					break;
				}
				Vector<String> slices = l.get_slicec(';', 0).split("=");
				String version = slices[0].strip_edges();
				if (!version.is_valid_ascii_identifier()) {
					base_error =
						"Version names must be valid identifiers, found '" + version + "' instead.";
					break;
				}
				String define = slices[1].strip_edges();
				if (!define.begins_with("\"") || !define.ends_with("\"")) {
					base_error =
						"Version text must be quoted using \"\", instead found '" + define + "'.";
					break;
				}
				define = "\n" + define.substr(1, define.length() - 2).c_unescape() +
						 "\n"; // Add newline before and after just in case.

				version_texts[version] = define + "\n" + p_defines;
			}
		}
		else {
			if (stage == RDC::SHADER_STAGE_MAX && !line.strip_edges().is_empty()) {
				base_error = "Text was found that does not belong to a valid section: " + line;
				break;
			}

			if (stage != RDC::SHADER_STAGE_MAX) {
				if (line.strip_edges().begins_with("#include")) {
					if (p_include_func) {
						// process include
						String include = line.replace("#include", "").strip_edges();
						if (!include.begins_with("\"") || !include.ends_with("\"")) {
							base_error = "Malformed #include syntax, expected #include \"<path>\", "
										 "found instead: " +
										 include;
							break;
						}
						include = include.substr(1, include.length() - 2).strip_edges();

						String include_code = ShaderIncludeDB::get_built_in_include_file(include);
						if (!include_code.is_empty()) {
							stage_code[stage] += "\n" + include_code + "\n";
						}
						else {
							String include_text = p_include_func(include, p_include_func_userdata);
							if (!include_text.is_empty()) {
								stage_code[stage] += "\n" + include_text + "\n";
							}
							else {
								base_error = "#include failed for file '" + include + "'.";
							}
						}
					}
					else {
						base_error = "#include used, but no include function provided.";
					}
				}
				else {
					stage_code[stage] += line + "\n";
				}
			}
		}
	}

	if (base_error.is_empty()) {
		if (stage_found[RDC::SHADER_STAGE_COMPUTE] && stages_found > 1) {
			ERR_FAIL_V_MSG(ERR_PARSE_ERROR,
				"When writing compute shaders, [compute] mustbe the only stage present.");
		}

		if (version_texts.is_empty()) {
			version_texts[""] = ""; // make sure a default version exists
		}

		bool errors_found = false;

		/* STEP 2, Compile the versions, add to shader file */

		for (const KeyValue<String, String>& E : version_texts) {
			RDShaderSPIRV bytecode;

			for (int i = 0; i < RDC::SHADER_STAGE_MAX; i++) {
				String code = stage_code[i];
				if (code.is_empty()) {
					continue;
				}
				code = code.replace("VERSION_DEFINES", E.value);
				String error;
#ifdef MODULE_GLSLANG_ENABLED
				Vector<uint8_t> spirv = compile_glslang_shader(RDC::ShaderStage(i),
					ShaderIncludeDB::parse_include_files(code),
					RDC::SHADER_LANGUAGE_VULKAN_VERSION_1_1, RDC::SHADER_SPIRV_VERSION_1_4, &error);
				bytecode.first[i] = spirv;
#else
				error = "Shader compilation is not supported because glslang was not enabled.";
#endif
				if (!error.is_empty()) {
					error += String() + "\n\nStage '" + stage_str[i] + "' source code: \n\n";
					Vector<String> sclines = code.split("\n");
					for (int j = 0; j < sclines.size(); j++) {
						error += itos(j + 1) + "\t\t" + sclines[j] + "\n";
					}
					errors_found = true;
				}
				bytecode.second[i] = error;
			}

			set_bytecode(bytecode, E.key);
		}

		return errors_found ? ERR_PARSE_ERROR : OK;
	}
	else {
		return ERR_PARSE_ERROR;
	}
}

/**************/
/**** MISC ****/
/**************/

uint64_t RenderingDeviceDriver::api_trait_get(ApiTrait p_trait)
{
	// Sensible canonical defaults.
	switch (p_trait) {
	case API_TRAIT_HONORS_PIPELINE_BARRIERS:
		return 1;
	case API_TRAIT_SHADER_CHANGE_INVALIDATION:
		return SHADER_CHANGE_INVALIDATION_ALL_BOUND_UNIFORM_SETS;
	case API_TRAIT_TEXTURE_TRANSFER_ALIGNMENT:
		return 1;
	case API_TRAIT_TEXTURE_DATA_ROW_PITCH_STEP:
		return 1;
	case API_TRAIT_SECONDARY_VIEWPORT_SCISSOR:
		return 1;
	case API_TRAIT_CLEARS_WITH_COPY_ENGINE:
		return true;
	case API_TRAIT_USE_GENERAL_IN_COPY_QUEUES:
		return false;
	case API_TRAIT_BUFFERS_REQUIRE_TRANSITIONS:
		return false;
	case API_TRAIT_TEXTURE_OUTPUTS_REQUIRE_CLEARS:
		return false;
	default:
		ERR_FAIL_V(0);
	}
}

RenderingDeviceDriver::~RenderingDeviceDriver() {}

RenderingContextDriver::~RenderingContextDriver() {}

RenderingContextDriver::SurfaceID RenderingContextDriver::surface_get_from_window(
	DisplayServerEnums::WindowID p_window) const
{
	// for (const KeyValue<DisplayServerEnums::WindowID, SurfaceID>& E : window_surface_map) {
	// 	printf("[MAP ENTRY] key=%d, surface=%llu\n", (int)E.key, (unsigned long long)E.value);
	// }

	HashMap<DisplayServerEnums::WindowID, SurfaceID>::ConstIterator it =
		window_surface_map.find(p_window);
	if (it != window_surface_map.end()) {
		// printf("[MAP HIT] found surface=%llu for window=%d\n", (unsigned long long)it->value,
		// 	(int)p_window);
		return it->value;
	}
	else {
		return SurfaceID();
	}
}

Error RenderingContextDriver::window_create(
	DisplayServerEnums::WindowID p_window, const void* p_platform_data)
{
	SurfaceID surface = surface_create(p_platform_data);
	if (surface != 0) {
		window_surface_map[p_window] = surface;
		return OK;
	}
	else {
		return ERR_CANT_CREATE;
	}
}

void RenderingContextDriver::window_set_size(
	DisplayServerEnums::WindowID p_window, uint32_t p_width, uint32_t p_height)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_size(surface, p_width, p_height);
	}
}

void RenderingContextDriver::window_set_vsync_mode(
	DisplayServerEnums::WindowID p_window, DisplayServerEnums::VSyncMode p_vsync_mode)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_vsync_mode(surface, p_vsync_mode);
	}
}

DisplayServerEnums::VSyncMode RenderingContextDriver::window_get_vsync_mode(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		return surface_get_vsync_mode(surface);
	}
	else {
		return DisplayServerEnums::VSYNC_DISABLED;
	}
}

void RenderingContextDriver::window_set_hdr_output_enabled(
	DisplayServerEnums::WindowID p_window, bool p_enabled)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_hdr_output_enabled(surface, p_enabled);
	}
}

bool RenderingContextDriver::window_get_hdr_output_enabled(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		return surface_get_hdr_output_enabled(surface);
	}
	else {
		return false;
	}
}

void RenderingContextDriver::window_set_hdr_output_reference_luminance(
	DisplayServerEnums::WindowID p_window, float p_reference_luminance)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_hdr_output_reference_luminance(surface, p_reference_luminance);
	}
}

float RenderingContextDriver::window_get_hdr_output_reference_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		return surface_get_hdr_output_reference_luminance(surface);
	}
	else {
		return 0.0f;
	}
}

void RenderingContextDriver::window_set_hdr_output_max_luminance(
	DisplayServerEnums::WindowID p_window, float p_max_luminance)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_hdr_output_max_luminance(surface, p_max_luminance);
	}
}

float RenderingContextDriver::window_get_hdr_output_max_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		return surface_get_hdr_output_max_luminance(surface);
	}
	else {
		return 0.0f;
	}
}

void RenderingContextDriver::window_set_hdr_output_linear_luminance_scale(
	DisplayServerEnums::WindowID p_window, float p_linear_luminance_scale)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_hdr_output_linear_luminance_scale(surface, p_linear_luminance_scale);
	}
}

float RenderingContextDriver::window_get_hdr_output_linear_luminance_scale(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		return surface_get_hdr_output_linear_luminance_scale(surface);
	}
	else {
		return 0.0f;
	}
}

float RenderingContextDriver::window_get_output_max_linear_value(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		if (surface_get_hdr_output_enabled(surface)) {
			return surface_get_hdr_output_max_value(surface);
		}
	}
	return 1.0f; // SDR
}

void RenderingContextDriver::window_destroy(DisplayServerEnums::WindowID p_window)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_destroy(surface);
	}

	window_surface_map.erase(p_window);
}

String RenderingContextDriver::get_driver_and_device_memory_report() const
{
	String report;

	const uint32_t num_tracked_obj_types = static_cast<uint32_t>(get_tracked_object_type_count());

	report += "=== Driver Memory Report ===";

	report += "\nLaunch with --extra-gpu-memory-tracking and build with "
			  "DEBUG_ENABLED for this functionality to work.";
	report += "\nDevice memory may be unavailable if the API does not support it"
			  "(e.g. VK_EXT_device_memory_report is unsupported).";
	report += "\n";

	report += "\nTotal Driver Memory:";
	report += String::num_real(double(get_driver_total_memory()) / (1024.0 * 1024.0));
	report += " MB";
	report += "\nTotal Driver Num Allocations: ";
	report += String::num_uint64(get_driver_allocation_count());

	report += "\nTotal Device Memory:";
	report += String::num_real(double(get_device_total_memory()) / (1024.0 * 1024.0));
	report += " MB";
	report += "\nTotal Device Num Allocations: ";
	report += String::num_uint64(get_device_allocation_count());

	report += "\n\nMemory use by object type (CSV format):";
	report += "\n\nCategory; Driver memory in MB; Driver Allocation Count; "
			  "Device memory in MB; Device Allocation Count";

	for (uint32_t i = 0u; i < num_tracked_obj_types; ++i) {
		report += "\n";
		report += get_tracked_object_name(i);
		report += ";";
		report += String::num_real(double(get_driver_memory_by_object_type(i)) / (1024.0 * 1024.0));
		report += ";";
		report += String::num_uint64(get_driver_allocs_by_object_type(i));
		report += ";";
		report += String::num_real(double(get_device_memory_by_object_type(i)) / (1024.0 * 1024.0));
		report += ";";
		report += String::num_uint64(get_device_allocs_by_object_type(i));
	}

	return report;
}

const char* RenderingContextDriver::get_tracked_object_name(uint32_t p_type_index) const
{
	return "Tracking Unsupported by API";
}

uint64_t RenderingContextDriver::get_tracked_object_type_count() const { return 0; }

uint64_t RenderingContextDriver::get_driver_total_memory() const { return 0; }

uint64_t RenderingContextDriver::get_driver_allocation_count() const { return 0; }

uint64_t RenderingContextDriver::get_driver_memory_by_object_type(uint32_t) const { return 0; }

uint64_t RenderingContextDriver::get_driver_allocs_by_object_type(uint32_t) const { return 0; }

uint64_t RenderingContextDriver::get_device_total_memory() const { return 0; }

uint64_t RenderingContextDriver::get_device_allocation_count() const { return 0; }

uint64_t RenderingContextDriver::get_device_memory_by_object_type(uint32_t) const { return 0; }

uint64_t RenderingContextDriver::get_device_allocs_by_object_type(uint32_t) const { return 0; }

static inline uint32_t aligned_to(uint32_t p_size, uint32_t p_alignment)
{
	if (p_size % p_alignment) {
		return p_size + (p_alignment - (p_size % p_alignment));
	}
	else {
		return p_size;
	}
}

template <class T>
const T& RenderingShaderContainer::ReflectSymbol<T>::get_spv_reflect(RDC::ShaderStage p_stage) const
{
	const T* info = _spv_reflect[get_index_for_stage(p_stage)];
	DEV_ASSERT(info != nullptr); // Caller is expected to specify valid shader stages
	return *info;
}

RenderingShaderContainer::ReflectShaderStage::ReflectShaderStage()
{
	_module = memnew(SpvReflectShaderModule);
	memset(_module, 0, sizeof(SpvReflectShaderModule));
}

RenderingShaderContainer::ReflectShaderStage::~ReflectShaderStage()
{
	spvReflectDestroyShaderModule(_module);
	memdelete(_module);
	_module = nullptr;
}

const SpvReflectShaderModule& RenderingShaderContainer::ReflectShaderStage::module() const
{
	return *_module;
}

const Span<uint32_t> RenderingShaderContainer::ReflectShaderStage::spirv() const
{
	return _spirv_data.span().reinterpret<uint32_t>();
}

uint32_t RenderingShaderContainer::_from_bytes_header_extra_data(const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_reflection_extra_data(const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_reflection_binding_uniform_extra_data_start(
	const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_reflection_binding_uniform_extra_data(
	const uint8_t* p_bytes, uint32_t p_index)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_reflection_specialization_extra_data_start(
	const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_reflection_specialization_extra_data(
	const uint8_t* p_bytes, uint32_t p_index)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_shader_extra_data_start(const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_shader_extra_data(
	const uint8_t* p_bytes, uint32_t p_index)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_footer_extra_data(const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_to_bytes_header_extra_data(uint8_t*) const { return 0; }

uint32_t RenderingShaderContainer::_to_bytes_reflection_extra_data(uint8_t*) const { return 0; }

uint32_t RenderingShaderContainer::_to_bytes_reflection_binding_uniform_extra_data(
	uint8_t*, uint32_t) const
{
	return 0;
}

uint32_t RenderingShaderContainer::_to_bytes_reflection_specialization_extra_data(
	uint8_t*, uint32_t) const
{
	return 0;
}

uint32_t RenderingShaderContainer::_to_bytes_shader_extra_data(uint8_t*, uint32_t) const
{
	return 0;
}

uint32_t RenderingShaderContainer::_to_bytes_footer_extra_data(uint8_t*) const { return 0; }

void RenderingShaderContainer::_set_from_shader_reflection_post(const ReflectShader& p_shader)
{
	// Do nothing.
}

static RenderingDeviceCommons::TextureType _spv_image_dim_to_texture_type(
	SpvDim p_dim, bool p_arrayed)
{
	switch (p_dim) {
	case SpvDim1D:
		return p_arrayed ? RenderingDeviceCommons::TEXTURE_TYPE_1D_ARRAY
						 : RenderingDeviceCommons::TEXTURE_TYPE_1D;
	case SpvDim2D:
		return p_arrayed ? RenderingDeviceCommons::TEXTURE_TYPE_2D_ARRAY
						 : RenderingDeviceCommons::TEXTURE_TYPE_2D;
	case SpvDim3D:
		return RenderingDeviceCommons::TEXTURE_TYPE_3D;
	case SpvDimCube:
		return p_arrayed ? RenderingDeviceCommons::TEXTURE_TYPE_CUBE_ARRAY
						 : RenderingDeviceCommons::TEXTURE_TYPE_CUBE;
	default:
		return RenderingDeviceCommons::TEXTURE_TYPE_MAX;
	}
}

static RenderingDeviceCommons::DataFormat _spv_image_format_to_data_format(
	const SpvImageFormat p_format)
{
	using RDC = RenderingDeviceCommons;
	switch (p_format) {
	case SpvImageFormatUnknown:
		return RDC::DATA_FORMAT_MAX;
	case SpvImageFormatRgba32f:
		return RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
	case SpvImageFormatRgba16f:
		return RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
	case SpvImageFormatR32f:
		return RDC::DATA_FORMAT_R32_SFLOAT;
	case SpvImageFormatRgba8:
		return RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	case SpvImageFormatRgba8Snorm:
		return RDC::DATA_FORMAT_R8G8B8A8_SNORM;
	case SpvImageFormatRg32f:
		return RDC::DATA_FORMAT_R32G32_SFLOAT;
	case SpvImageFormatRg16f:
		return RDC::DATA_FORMAT_R16G16_SFLOAT;
	case SpvImageFormatR11fG11fB10f:
		return RDC::DATA_FORMAT_B10G11R11_UFLOAT_PACK32;
	case SpvImageFormatR16f:
		return RDC::DATA_FORMAT_R16_SFLOAT;
	case SpvImageFormatRgba16:
		return RDC::DATA_FORMAT_R16G16B16A16_UNORM;
	case SpvImageFormatRgb10A2:
		return RDC::DATA_FORMAT_A2B10G10R10_UNORM_PACK32;
	case SpvImageFormatRg16:
		return RDC::DATA_FORMAT_R16G16_UNORM;
	case SpvImageFormatRg8:
		return RDC::DATA_FORMAT_R8G8_UNORM;
	case SpvImageFormatR16:
		return RDC::DATA_FORMAT_R16_UNORM;
	case SpvImageFormatR8:
		return RDC::DATA_FORMAT_R8_UNORM;
	case SpvImageFormatRgba16Snorm:
		return RDC::DATA_FORMAT_R16G16B16A16_SNORM;
	case SpvImageFormatRg16Snorm:
		return RDC::DATA_FORMAT_R16G16_SNORM;
	case SpvImageFormatRg8Snorm:
		return RDC::DATA_FORMAT_R8G8_SNORM;
	case SpvImageFormatR16Snorm:
		return RDC::DATA_FORMAT_R16_SNORM;
	case SpvImageFormatR8Snorm:
		return RDC::DATA_FORMAT_R8_SNORM;
	case SpvImageFormatRgba32i:
		return RDC::DATA_FORMAT_R32G32B32A32_SINT;
	case SpvImageFormatRgba16i:
		return RDC::DATA_FORMAT_R16G16B16A16_SINT;
	case SpvImageFormatRgba8i:
		return RDC::DATA_FORMAT_R8G8B8A8_SINT;
	case SpvImageFormatR32i:
		return RDC::DATA_FORMAT_R32_SINT;
	case SpvImageFormatRg32i:
		return RDC::DATA_FORMAT_R32G32_SINT;
	case SpvImageFormatRg16i:
		return RDC::DATA_FORMAT_R16G16_SINT;
	case SpvImageFormatRg8i:
		return RDC::DATA_FORMAT_R8G8_SINT;
	case SpvImageFormatR16i:
		return RDC::DATA_FORMAT_R16_SINT;
	case SpvImageFormatR8i:
		return RDC::DATA_FORMAT_R8_SINT;
	case SpvImageFormatRgba32ui:
		return RDC::DATA_FORMAT_R32G32B32A32_UINT;
	case SpvImageFormatRgba16ui:
		return RDC::DATA_FORMAT_R16G16B16A16_UINT;
	case SpvImageFormatRgba8ui:
		return RDC::DATA_FORMAT_R8G8B8A8_UINT;
	case SpvImageFormatR32ui:
		return RDC::DATA_FORMAT_R32_UINT;
	case SpvImageFormatRgb10a2ui:
		return RDC::DATA_FORMAT_A2B10G10R10_UINT_PACK32;
	case SpvImageFormatRg32ui:
		return RDC::DATA_FORMAT_R32G32_UINT;
	case SpvImageFormatRg16ui:
		return RDC::DATA_FORMAT_R16G16_UINT;
	case SpvImageFormatRg8ui:
		return RDC::DATA_FORMAT_R8G8_UINT;
	case SpvImageFormatR16ui:
		return RDC::DATA_FORMAT_R16_UINT;
	case SpvImageFormatR8ui:
		return RDC::DATA_FORMAT_R8_UINT;
	case SpvImageFormatR64ui:
		return RDC::DATA_FORMAT_R64_UINT;
	case SpvImageFormatR64i:
		return RDC::DATA_FORMAT_R64_SINT;
	case SpvImageFormatMax:
		return RDC::DATA_FORMAT_MAX;
	}
	return RDC::DATA_FORMAT_MAX;
}

Error RenderingShaderContainer::reflect_spirv(
	const String& p_shader_name, Span<RDC::ShaderStageSPIRVData> p_spirv, ReflectShader& r_shader)
{
	ReflectShader& reflection = r_shader;

	shader_name = p_shader_name.utf8();

	const uint32_t spirv_size = p_spirv.size() + 0;

	LocalVector<ReflectShaderStage>& r_refl = r_shader.shader_stages;
	r_refl.resize(spirv_size);

	bool pipeline_type_detected = false;
	for (uint32_t i = 0; i < spirv_size; i++) {
		RDC::ShaderStage stage = p_spirv[i].first;
		RDC::ShaderStage stage_flag = (RDC::ShaderStage)(1 << stage);
		r_refl[i].shader_stage = stage;
		r_refl[i]._spirv_data = p_spirv[i].second.first;

		RDC::PipelineType pipeline_type = {};
		switch (stage) {
		case RDC::SHADER_STAGE_VERTEX:
		case RDC::SHADER_STAGE_FRAGMENT:
		case RDC::SHADER_STAGE_TESSELATION_CONTROL:
		case RDC::SHADER_STAGE_TESSELATION_EVALUATION:
			pipeline_type = RDC::PIPELINE_TYPE_RASTERIZATION;
			break;
		case RDC::SHADER_STAGE_COMPUTE:
			pipeline_type = RDC::PIPELINE_TYPE_COMPUTE;
			break;
		case RDC::SHADER_STAGE_RAYGEN:
		case RDC::SHADER_STAGE_ANY_HIT:
		case RDC::SHADER_STAGE_CLOSEST_HIT:
		case RDC::SHADER_STAGE_MISS:
		case RDC::SHADER_STAGE_INTERSECTION:
			pipeline_type = RDC::PIPELINE_TYPE_RAYTRACING;
			break;
		default:
			DEV_ASSERT(false && "Unknown shader stage.");
		}

		if (pipeline_type_detected) {
			ERR_FAIL_COND_V_MSG(r_shader.pipeline_type != pipeline_type, FAILED,
				"Shader stages of different pipeline types cannot be mixed in the same shader "
				"container.");
		}
		else {
			r_shader.pipeline_type = pipeline_type;
			pipeline_type_detected = true;
		}

		const Vector<uint64_t>& dynamic_buffers = p_spirv[i].second.second;

		if (stage == RDC::SHADER_STAGE_COMPUTE) {
			ERR_FAIL_COND_V_MSG(spirv_size != 1, FAILED,
				"Compute shaders can only receive one stage, dedicated to compute.");
		}
		reflection.stages_bits |= (1 << stage);

		// We make all raytracing stages visible to make our lives easier when creating raytracing
		// pipelines. This makes no practical difference in current graphics drivers, since Vulkan
		// is the outlier.
		uint32_t uniform_stage_flags;
		if (pipeline_type == RDC::PIPELINE_TYPE_RAYTRACING) {
			uniform_stage_flags = RDC::SHADER_STAGE_RAYGEN | RDC::SHADER_STAGE_ANY_HIT |
								  RDC::SHADER_STAGE_CLOSEST_HIT | RDC::SHADER_STAGE_MISS |
								  RDC::SHADER_STAGE_INTERSECTION;
		}
		else {
			uniform_stage_flags = stage_flag;
		}

		{
			SpvReflectShaderModule& module = *r_refl.ptr()[i]._module;
			const uint8_t* spirv = p_spirv[i].second.first.ptr();
			SpvReflectResult result = spvReflectCreateShaderModule2(
				SPV_REFLECT_MODULE_FLAG_NO_COPY, p_spirv[i].second.first.size(), spirv, &module);
			ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
				"Reflection of SPIR-V shader stage '" +
					String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
					"' failed parsing shader.");

			for (uint32_t j = 0; j < module.capability_count; j++) {
				if (module.capabilities[j].value == SpvCapabilityMultiView) {
					reflection.has_multiview = true;
					break;
				}
			}

			if (reflection.is_compute()) {
				reflection.compute_local_size[0] = module.entry_points->local_size.x;
				reflection.compute_local_size[1] = module.entry_points->local_size.y;
				reflection.compute_local_size[2] = module.entry_points->local_size.z;
			}
			uint32_t binding_count = 0;
			result = spvReflectEnumerateDescriptorBindings(&module, &binding_count, nullptr);
			ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
				"Reflection of SPIR-V shader stage '" +
					String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
					"' failed enumerating descriptor bindings.");

			if (binding_count > 0) {
				// Parse bindings.

				Vector<SpvReflectDescriptorBinding*> bindings;
				bindings.resize(binding_count);
				result =
					spvReflectEnumerateDescriptorBindings(&module, &binding_count, bindings.ptrw());

				ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"' failed getting descriptor bindings.");

				for (uint32_t j = 0; j < binding_count; j++) {
					const SpvReflectDescriptorBinding& binding = *bindings[j];

					ReflectUniform uniform;
					uniform.set_spv_reflect(stage, &binding);

					bool need_array_dimensions = false;
					bool need_block_size = false;
					bool may_be_writable = false;
					bool is_image = false;

					switch (binding.descriptor_type) {
					case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER: {
						uniform.type = RDC::UNIFORM_TYPE_SAMPLER;
						need_array_dimensions = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER: {
						uniform.type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
						need_array_dimensions = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE: {
						uniform.type = RDC::UNIFORM_TYPE_TEXTURE;
						need_array_dimensions = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_IMAGE: {
						uniform.type = RDC::UNIFORM_TYPE_IMAGE;
						need_array_dimensions = true;
						may_be_writable = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER: {
						uniform.type = RDC::UNIFORM_TYPE_TEXTURE_BUFFER;
						need_array_dimensions = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER: {
						uniform.type = RDC::UNIFORM_TYPE_IMAGE_BUFFER;
						need_array_dimensions = true;
						may_be_writable = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER: {
						const uint64_t key =
							ShaderRD::encode_dynamic_buffer(binding.set, binding.binding);
						if (dynamic_buffers.has(key)) {
							uniform.type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC;
							reflection.has_dynamic_buffers = true;
						}
						else {
							uniform.type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
						}
						need_block_size = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER: {
						const uint64_t key =
							ShaderRD::encode_dynamic_buffer(binding.set, binding.binding);
						if (dynamic_buffers.has(key)) {
							uniform.type = RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC;
							reflection.has_dynamic_buffers = true;
						}
						else {
							uniform.type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
						}
						need_block_size = true;
						may_be_writable = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC: {
						ERR_PRINT("Dynamic uniform buffer not supported.");
						continue;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC: {
						ERR_PRINT("Dynamic storage buffer not supported.");
						continue;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_INPUT_ATTACHMENT: {
						uniform.type = RDC::UNIFORM_TYPE_INPUT_ATTACHMENT;
						need_array_dimensions = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR: {
						uniform.type = RDC::UNIFORM_TYPE_ACCELERATION_STRUCTURE;
					} break;
					}

					if (need_array_dimensions) {
						uniform.length = 1;
						for (uint32_t k = 0; k < binding.array.dims_count; k++) {
							uniform.length *= binding.array.dims[k];
						}
					}
					else if (need_block_size) {
						uniform.length = binding.block.size;
					}
					else {
						uniform.length = 0;
					}

					if (may_be_writable) {
						if (binding.descriptor_type == SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_IMAGE) {
							uniform.writable =
								!(binding.decoration_flags & SPV_REFLECT_DECORATION_NON_WRITABLE);
						}
						else {
							uniform.writable =
								!(binding.decoration_flags & SPV_REFLECT_DECORATION_NON_WRITABLE) &&
								!(binding.block.decoration_flags &
									SPV_REFLECT_DECORATION_NON_WRITABLE);
						}
					}
					else {
						uniform.writable = false;
					}

					// Gather the texture type and format for runtime validation when creating
					// uniform sets. We cannot enforce the type for input attachments since they do
					// not indicate whether the texture is 2D or 2D array for multiview.
					if (is_image &&
						binding.descriptor_type != SPV_REFLECT_DESCRIPTOR_TYPE_INPUT_ATTACHMENT) {
						uniform.texture_type = _spv_image_dim_to_texture_type(
							binding.image.dim, binding.image.arrayed);
						uniform.texture_format =
							_spv_image_format_to_data_format(binding.image.image_format);

						ERR_FAIL_COND_V_MSG(uniform.texture_type == RDC::TEXTURE_TYPE_MAX, FAILED,
							"On shader stage '" + String(RDC::SHADER_STAGE_NAMES[stage]) +
								"', uniform '" + binding.name +
								"' does not have a valid texture type.");
					}

					uniform.binding = binding.binding;
					uint32_t set = binding.set;

					ERR_FAIL_COND_V_MSG(set >= RDC::MAX_UNIFORM_SETS, FAILED,
						"On shader stage '" + String(RDC::SHADER_STAGE_NAMES[stage]) +
							"', uniform '" + binding.name + "' uses a set (" + itos(set) +
							") index larger than what is supported (" +
							itos(RDC::MAX_UNIFORM_SETS) + ").");

					if (set < (uint32_t)reflection.uniform_sets.size()) {
						// Check if this already exists.
						bool exists = false;
						for (uint32_t k = 0; k < reflection.uniform_sets[set].size(); k++) {
							if (reflection.uniform_sets[set][k].binding == uniform.binding) {
								// Already exists, verify that it's the same type.
								ERR_FAIL_COND_V_MSG(
									reflection.uniform_sets[set][k].type != uniform.type, FAILED,
									"On shader stage '" + String(RDC::SHADER_STAGE_NAMES[stage]) +
										"', uniform '" + binding.name +
										"' trying to reuse location for set=" + itos(set) +
										", binding=" + itos(uniform.binding) +
										" with different uniform type.");

								// Also, verify that it's the same size.
								ERR_FAIL_COND_V_MSG(
									reflection.uniform_sets[set][k].length != uniform.length,
									FAILED,
									"On shader stage '" + String(RDC::SHADER_STAGE_NAMES[stage]) +
										"', uniform '" + binding.name +
										"' trying to reuse location for set=" + itos(set) +
										", binding=" + itos(uniform.binding) +
										" with different uniform size.");

								// Also, verify that it has the same writability.
								ERR_FAIL_COND_V_MSG(
									reflection.uniform_sets[set][k].writable != uniform.writable,
									FAILED,
									"On shader stage '" + String(RDC::SHADER_STAGE_NAMES[stage]) +
										"', uniform '" + binding.name +
										"' trying to reuse location for set=" + itos(set) +
										", binding=" + itos(uniform.binding) +
										" with different writability.");

								// Just append stage mask and return.
								reflection.uniform_sets[set][k].stages |= uniform_stage_flags;
								exists = true;
								break;
							}
						}

						if (exists) {
							continue; // Merged.
						}
					}

					uniform.stages |= uniform_stage_flags;

					if (set >= (uint32_t)reflection.uniform_sets.size()) {
						reflection.uniform_sets.resize(set + 1);
					}

					reflection.uniform_sets[set].push_back(uniform);
				}
			}

			{
				// Specialization constants.

				uint32_t sc_count = 0;
				result = spvReflectEnumerateSpecializationConstants(&module, &sc_count, nullptr);
				ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"' failed enumerating specialization constants.");

				if (sc_count) {
					Vector<SpvReflectSpecializationConstant*> spec_constants;
					spec_constants.resize(sc_count);

					result = spvReflectEnumerateSpecializationConstants(
						&module, &sc_count, spec_constants.ptrw());
					ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
						"Reflection of SPIR-V shader stage '" +
							String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
							"' failed obtaining specialization constants.");

					for (uint32_t j = 0; j < sc_count; j++) {
						int32_t existing = -1;
						ReflectSpecializationConstant sconst;
						SpvReflectSpecializationConstant* spc = spec_constants[j];
						sconst.set_spv_reflect(stage, spc);

						if (spc->default_value_size != 4) {
							ERR_FAIL_V_MSG(FAILED,
								vformat("Reflection of SPIR-V shader stage '%s' failed because the "
										"specialization constant #%d's default value is not 4 "
										"bytes long (%d) and is currently not supported.",
									RDC::SHADER_STAGE_NAMES[p_spirv[i].first],
									spc->constant_id, spc->default_value_size));
						}

						sconst.constant_id = spc->constant_id;
						sconst.int_value = 0; // Clear previous value JIC.

						switch (spc->type_description->op) {
						case SpvOpTypeBool:
							sconst.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_BOOL;
							sconst.bool_value = *(uint32_t*)(spc->default_value);
							break;
						case SpvOpTypeInt:
							sconst.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_INT;
							sconst.int_value = *(uint32_t*)(spc->default_value);
							break;
						case SpvOpTypeFloat:
							sconst.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_FLOAT;
							sconst.float_value = *(float*)(spc->default_value);
							break;
						default:
							ERR_FAIL_V_MSG(
								FAILED, vformat("Reflection of SPIR-V shader stage '%s' failed "
												"because the specialization constant #%d does not "
												"use a known operation (%d).",
											RDC::SHADER_STAGE_NAMES[p_spirv[i].first],
											spc->constant_id, spc->type_description->op));
							break;
						}

						sconst.stages |= (1 << stage);

						for (uint32_t k = 0; k < reflection.specialization_constants.size(); k++) {
							if (reflection.specialization_constants[k].constant_id ==
								sconst.constant_id) {
								ERR_FAIL_COND_V_MSG(
									reflection.specialization_constants[k].type != sconst.type,
									FAILED,
									"More than one specialization constant used for id (" +
										itos(sconst.constant_id) + "), but their types differ.");
								ERR_FAIL_COND_V_MSG(
									reflection.specialization_constants[k].int_value !=
										sconst.int_value,
									FAILED,
									"More than one specialization constant used for id (" +
										itos(sconst.constant_id) +
										"), but their default values differ.");
								existing = k;
								break;
							}
						}

						if (existing >= 0) {
							reflection.specialization_constants[existing].stages |= (1 << stage);
						}
						else {
							reflection.specialization_constants.push_back(sconst);
						}
					}

					reflection.specialization_constants.sort();
				}
			}

			if (stage == RDC::SHADER_STAGE_VERTEX || stage == RDC::SHADER_STAGE_FRAGMENT) {
				uint32_t iv_count = 0;
				result = spvReflectEnumerateInputVariables(&module, &iv_count, nullptr);
				ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"' failed enumerating input variables.");

				if (iv_count) {
					Vector<SpvReflectInterfaceVariable*> input_vars;
					input_vars.resize(iv_count);

					result =
						spvReflectEnumerateInputVariables(&module, &iv_count, input_vars.ptrw());
					ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
						"Reflection of SPIR-V shader stage '" +
							String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
							"' failed obtaining input variables.");

					for (const SpvReflectInterfaceVariable* v : input_vars) {
						if (!v) {
							continue;
						}
						if (stage == RDC::SHADER_STAGE_VERTEX) {
							if (v->decoration_flags == 0) { // Regular input.
								reflection.vertex_input_mask |= (((uint64_t)1) << v->location);
							}
						}
						if (v->built_in == SpvBuiltInViewIndex) {
							reflection.has_multiview = true;
						}
					}
				}
			}

			if (stage == RDC::SHADER_STAGE_FRAGMENT) {
				uint32_t ov_count = 0;
				result = spvReflectEnumerateOutputVariables(&module, &ov_count, nullptr);
				ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"' failed enumerating output variables.");

				if (ov_count) {
					Vector<SpvReflectInterfaceVariable*> output_vars;
					output_vars.resize(ov_count);

					result =
						spvReflectEnumerateOutputVariables(&module, &ov_count, output_vars.ptrw());
					ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
						"Reflection of SPIR-V shader stage '" +
							String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
							"' failed obtaining output variables.");

					for (const SpvReflectInterfaceVariable* refvar : output_vars) {
						if (!refvar) {
							continue;
						}
						if (refvar->built_in != SpvBuiltInFragDepth) {
							reflection.fragment_output_mask |= 1 << refvar->location;
						}
					}
				}
			}

			uint32_t pc_count = 0;
			result = spvReflectEnumeratePushConstantBlocks(&module, &pc_count, nullptr);
			ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
				"Reflection of SPIR-V shader stage '" +
					String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
					"' failed enumerating push constants.");

			if (pc_count) {
				ERR_FAIL_COND_V_MSG(pc_count > 1, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"': Only one push constant is supported, which should be the same across "
						"shader stages.");

				Vector<SpvReflectBlockVariable*> pconstants;
				pconstants.resize(pc_count);
				result =
					spvReflectEnumeratePushConstantBlocks(&module, &pc_count, pconstants.ptrw());
				ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"' failed obtaining push constants.");
#if 0
				if (pconstants[0] == nullptr) {
					Ref<FileAccess> f = FileAccess::open("res://popo.spv", FileAccess::WRITE);
					f->store_buffer((const uint8_t *)&SpirV[0], SpirV.size() * sizeof(uint32_t));
				}
#endif

				ERR_FAIL_COND_V_MSG(reflection.push_constant_size &&
										reflection.push_constant_size != pconstants[0]->size,
					FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"': Push constant block must be the same across shader stages.");

				reflection.push_constant_size = pconstants[0]->size;
				reflection.push_constant_stages |= uniform_stage_flags;

				// print_line("Stage: " + String(RDC::SHADER_STAGE_NAMES[stage]) + " push constant
				// of size=" + itos(push_constant.push_constant_size));
			}
		}
	}

	// Sort all uniform_sets by binding.
	for (uint32_t i = 0; i < reflection.uniform_sets.size(); i++) {
		reflection.uniform_sets[i].sort();
	}

	set_from_shader_reflection(reflection);

	return OK;
}

void RenderingShaderContainer::set_from_shader_reflection(const ReflectShader& p_reflection)
{
	reflection_binding_set_uniforms_count.clear();
	reflection_binding_set_uniforms_data.clear();
	reflection_specialization_data.clear();
	reflection_shader_stages.clear();

	reflection_data.vertex_input_mask = p_reflection.vertex_input_mask;
	reflection_data.fragment_output_mask = p_reflection.fragment_output_mask;
	reflection_data.specialization_constants_count = p_reflection.specialization_constants.size();
	reflection_data.pipeline_type = p_reflection.pipeline_type;
	reflection_data.has_multiview = p_reflection.has_multiview;
	reflection_data.has_dynamic_buffers = p_reflection.has_dynamic_buffers;
	reflection_data.compute_local_size[0] = p_reflection.compute_local_size[0];
	reflection_data.compute_local_size[1] = p_reflection.compute_local_size[1];
	reflection_data.compute_local_size[2] = p_reflection.compute_local_size[2];
	reflection_data.set_count = p_reflection.uniform_sets.size();
	reflection_data.push_constant_size = p_reflection.push_constant_size;
	reflection_data.push_constant_stages_mask = uint32_t(p_reflection.push_constant_stages);
	reflection_data.shader_name_len = shader_name.length();

	ReflectionBindingData binding_data;
	for (const ReflectDescriptorSet& uniform_set : p_reflection.uniform_sets) {
		for (const ReflectUniform& uniform : uniform_set) {
			binding_data.type = uint32_t(uniform.type);
			binding_data.binding = uniform.binding;
			binding_data.stages = uint32_t(uniform.stages);
			binding_data.length = uniform.length;
			binding_data.writable = uint32_t(uniform.writable);
			binding_data.texture_type = uniform.texture_type;
			binding_data.texture_format = uniform.texture_format;
			reflection_binding_set_uniforms_data.push_back(binding_data);
		}

		reflection_binding_set_uniforms_count.push_back(uniform_set.size());
	}

	ReflectionSpecializationData specialization_data;
	for (const ReflectSpecializationConstant& spec : p_reflection.specialization_constants) {
		specialization_data.type = uint32_t(spec.type);
		specialization_data.constant_id = spec.constant_id;
		specialization_data.int_value = spec.int_value;
		specialization_data.stage_flags = uint32_t(spec.stages);
		reflection_specialization_data.push_back(specialization_data);
	}

	for (uint32_t i = 0; i < RDC::SHADER_STAGE_MAX; i++) {
		if ((p_reflection.stages_bits & (1U << i)) != 0) {
			reflection_shader_stages.push_back(RDC::ShaderStage(i));
		}
	}

	reflection_data.stage_count = reflection_shader_stages.size();

	_set_from_shader_reflection_post(p_reflection);
}

bool RenderingShaderContainer::set_code_from_spirv(
	const String& p_shader_name, Span<RDC::ShaderStageSPIRVData> p_spirv)
{
	ReflectShader shader;
	ERR_FAIL_COND_V(reflect_spirv(p_shader_name, p_spirv, shader) != OK, false);
	return _set_code_from_spirv(shader);
}

RenderingDeviceCommons::ShaderReflection RenderingShaderContainer::get_shader_reflection() const
{
	RDC::ShaderReflection shader_refl;
	shader_refl.push_constant_size = reflection_data.push_constant_size;
	shader_refl.push_constant_stages = reflection_data.push_constant_stages_mask;
	shader_refl.vertex_input_mask = reflection_data.vertex_input_mask;
	shader_refl.fragment_output_mask = reflection_data.fragment_output_mask;
	shader_refl.pipeline_type = reflection_data.pipeline_type;
	shader_refl.has_multiview = reflection_data.has_multiview;
	shader_refl.has_dynamic_buffers = reflection_data.has_dynamic_buffers;
	shader_refl.compute_local_size[0] = reflection_data.compute_local_size[0];
	shader_refl.compute_local_size[1] = reflection_data.compute_local_size[1];
	shader_refl.compute_local_size[2] = reflection_data.compute_local_size[2];
	shader_refl.uniform_sets.resize(reflection_data.set_count);
	shader_refl.specialization_constants.resize(reflection_data.specialization_constants_count);
	shader_refl.stages_vector.resize(reflection_data.stage_count);

	DEV_ASSERT(
		reflection_binding_set_uniforms_count.size() == reflection_data.set_count &&
		"The amount of elements in the reflection and the shader container can't be different.");
	uint32_t uniform_index = 0;
	for (uint32_t i = 0; i < reflection_data.set_count; i++) {
		Vector<RDC::ShaderUniform>& uniform_set = shader_refl.uniform_sets.ptrw()[i];
		uint32_t uniforms_count = reflection_binding_set_uniforms_count[i];
		uniform_set.resize(uniforms_count);
		for (uint32_t j = 0; j < uniforms_count; j++) {
			const ReflectionBindingData& binding =
				reflection_binding_set_uniforms_data[uniform_index++];
			RDC::ShaderUniform& uniform = uniform_set.ptrw()[j];
			uniform.type = RDC::UniformType(binding.type);
			uniform.writable = binding.writable;
			uniform.length = binding.length;
			uniform.binding = binding.binding;
			uniform.stages = binding.stages;
			uniform.texture_type = binding.texture_type;
			uniform.texture_format = binding.texture_format;
		}
	}

	shader_refl.specialization_constants.resize(reflection_data.specialization_constants_count);
	for (uint32_t i = 0; i < reflection_data.specialization_constants_count; i++) {
		const ReflectionSpecializationData& spec = reflection_specialization_data[i];
		RDC::ShaderSpecializationConstant& sc = shader_refl.specialization_constants.ptrw()[i];
		sc.type = RDC::PipelineSpecializationConstantType(spec.type);
		sc.constant_id = spec.constant_id;
		sc.int_value = spec.int_value;
		sc.stages = spec.stage_flags;
	}

	shader_refl.stages_vector.resize(reflection_data.stage_count);
	for (uint32_t i = 0; i < reflection_data.stage_count; i++) {
		shader_refl.stages_vector.set(i, reflection_shader_stages[i]);
		shader_refl.stages_bits |= (1U << reflection_shader_stages[i]);
	}

	return shader_refl;
}

bool RenderingShaderContainer::from_bytes(const PackedByteArray& p_bytes)
{
	const uint64_t alignment = sizeof(uint32_t);
	const uint8_t* bytes_ptr = p_bytes.ptr();
	uint64_t bytes_offset = 0;

	// Read container header.
	ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + sizeof(ContainerHeader)) > p_bytes.size(), false,
		"Not enough bytes for a container header in shader container.");
	const ContainerHeader& container_header = *(const ContainerHeader*)(&bytes_ptr[bytes_offset]);
	bytes_offset += sizeof(ContainerHeader);
	bytes_offset += _from_bytes_header_extra_data(&bytes_ptr[bytes_offset]);

	ERR_FAIL_COND_V_MSG(container_header.magic_number != CONTAINER_MAGIC_NUMBER, false,
		"Incorrect magic number in shader container.");
	ERR_FAIL_COND_V_MSG(container_header.version > CONTAINER_VERSION, false,
		"Unsupported version in shader container.");
	ERR_FAIL_COND_V_MSG(
		container_header.format != _format(), false, "Incorrect format in shader container.");
	ERR_FAIL_COND_V_MSG(container_header.format_version > _format_version(), false,
		"Unsupported format version in shader container.");

	// Adjust shaders to the size indicated by the container header.
	shaders.resize(container_header.shader_count);

	// Read reflection data.
	ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + sizeof(ReflectionData)) > p_bytes.size(), false,
		"Not enough bytes for reflection data in shader container.");
	reflection_data = *(const ReflectionData*)(&bytes_ptr[bytes_offset]);
	bytes_offset += sizeof(ReflectionData);
	bytes_offset += _from_bytes_reflection_extra_data(&bytes_ptr[bytes_offset]);

	// Read shader name.
	ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + reflection_data.shader_name_len) > p_bytes.size(),
		false, "Not enough bytes for shader name in shader container.");
	if (reflection_data.shader_name_len > 0) {
		String shader_name_str;
		shader_name_str.append_utf8(
			(const char*)(&bytes_ptr[bytes_offset]), reflection_data.shader_name_len);
		shader_name = shader_name_str.utf8();
		bytes_offset = aligned_to(bytes_offset + reflection_data.shader_name_len, alignment);
	}
	else {
		shader_name = CharString();
	}

	reflection_binding_set_uniforms_count.resize(reflection_data.set_count);
	reflection_binding_set_uniforms_data.clear();

	uint32_t uniform_index = 0;
	for (uint32_t i = 0; i < reflection_data.set_count; i++) {
		ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + sizeof(uint32_t)) > p_bytes.size(), false,
			"Not enough bytes for uniform set count in shader container.");
		uint32_t uniforms_count = *(uint32_t*)(&bytes_ptr[bytes_offset]);
		reflection_binding_set_uniforms_count.ptrw()[i] = uniforms_count;
		bytes_offset += sizeof(uint32_t);

		reflection_binding_set_uniforms_data.resize(
			reflection_binding_set_uniforms_data.size() + uniforms_count);
		bytes_offset +=
			_from_bytes_reflection_binding_uniform_extra_data_start(&bytes_ptr[bytes_offset]);

		for (uint32_t j = 0; j < uniforms_count; j++) {
			ERR_FAIL_COND_V_MSG(
				int64_t(bytes_offset + sizeof(ReflectionBindingData)) > p_bytes.size(), false,
				"Not enough bytes for uniform in shader container.");
			memcpy(&reflection_binding_set_uniforms_data.ptrw()[uniform_index],
				&bytes_ptr[bytes_offset], sizeof(ReflectionBindingData));
			bytes_offset += sizeof(ReflectionBindingData);
			bytes_offset += _from_bytes_reflection_binding_uniform_extra_data(
				&bytes_ptr[bytes_offset], uniform_index);
			uniform_index++;
		}
	}

	reflection_specialization_data.resize(reflection_data.specialization_constants_count);
	bytes_offset +=
		_from_bytes_reflection_specialization_extra_data_start(&bytes_ptr[bytes_offset]);

	for (uint32_t i = 0; i < reflection_data.specialization_constants_count; i++) {
		ERR_FAIL_COND_V_MSG(
			int64_t(bytes_offset + sizeof(ReflectionSpecializationData)) > p_bytes.size(), false,
			"Not enough bytes for specialization in shader container.");
		memcpy(&reflection_specialization_data.ptrw()[i], &bytes_ptr[bytes_offset],
			sizeof(ReflectionSpecializationData));
		bytes_offset += sizeof(ReflectionSpecializationData);
		bytes_offset +=
			_from_bytes_reflection_specialization_extra_data(&bytes_ptr[bytes_offset], i);
	}

	const uint32_t stage_count = reflection_data.stage_count;
	if (stage_count > 0) {
		ERR_FAIL_COND_V_MSG(
			int64_t(bytes_offset + stage_count * sizeof(RDC::ShaderStage)) > p_bytes.size(), false,
			"Not enough bytes for stages in shader container.");
		reflection_shader_stages.resize(stage_count);
		bytes_offset += _from_bytes_shader_extra_data_start(&bytes_ptr[bytes_offset]);
		memcpy(reflection_shader_stages.ptrw(), &bytes_ptr[bytes_offset],
			stage_count * sizeof(RDC::ShaderStage));
		bytes_offset += stage_count * sizeof(RDC::ShaderStage);
	}

	// Read shaders.
	for (int64_t i = 0; i < shaders.size(); i++) {
		ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + sizeof(ShaderHeader)) > p_bytes.size(), false,
			"Not enough bytes for shader header in shader container.");
		const ShaderHeader& header = *(const ShaderHeader*)(&bytes_ptr[bytes_offset]);
		bytes_offset += sizeof(ShaderHeader);

		ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + header.code_compressed_size) > p_bytes.size(),
			false, "Not enough bytes for a shader in shader container.");
		Shader& shader = shaders.ptrw()[i];
		shader.shader_stage = RDC::ShaderStage(header.shader_stage);
		shader.code_compression_flags = header.code_compression_flags;
		shader.code_decompressed_size = header.code_decompressed_size;
		shader.code_compressed_bytes.resize(header.code_compressed_size);
		memcpy(shader.code_compressed_bytes.ptrw(), &bytes_ptr[bytes_offset],
			header.code_compressed_size);
		bytes_offset = aligned_to(bytes_offset + header.code_compressed_size, alignment);
		bytes_offset += _from_bytes_shader_extra_data(&bytes_ptr[bytes_offset], i);
	}

	bytes_offset += _from_bytes_footer_extra_data(&bytes_ptr[bytes_offset]);

	ERR_FAIL_COND_V_MSG(bytes_offset != (uint64_t)p_bytes.size(), false,
		"Amount of bytes in the container does not match the amount of bytes read.");
	return true;
}

PackedByteArray RenderingShaderContainer::to_bytes() const
{
	// Compute the exact size the container will require for writing everything out.
	const uint64_t alignment = sizeof(uint32_t);
	uint64_t total_size = 0;
	total_size += sizeof(ContainerHeader) + _to_bytes_header_extra_data(nullptr);
	total_size += sizeof(ReflectionData) + _to_bytes_reflection_extra_data(nullptr);
	total_size += aligned_to(reflection_data.shader_name_len, alignment);
	total_size += reflection_binding_set_uniforms_count.size() * sizeof(uint32_t);
	total_size += reflection_binding_set_uniforms_data.size() * sizeof(ReflectionBindingData);
	total_size += reflection_specialization_data.size() * sizeof(ReflectionSpecializationData);
	total_size += reflection_shader_stages.size() * sizeof(RDC::ShaderStage);

	for (uint32_t i = 0; i < reflection_binding_set_uniforms_data.size(); i++) {
		total_size += _to_bytes_reflection_binding_uniform_extra_data(nullptr, i);
	}

	for (uint32_t i = 0; i < reflection_specialization_data.size(); i++) {
		total_size += _to_bytes_reflection_specialization_extra_data(nullptr, i);
	}

	for (uint32_t i = 0; i < shaders.size(); i++) {
		total_size += sizeof(ShaderHeader);
		total_size += shaders[i].code_compressed_bytes.size();
		total_size = aligned_to(total_size, alignment);
		total_size += _to_bytes_shader_extra_data(nullptr, i);
	}

	total_size += _to_bytes_footer_extra_data(nullptr);

	// Create the array that will hold all of the data.
	PackedByteArray bytes;
	bytes.resize_initialized(total_size);

	// Write out the data to the array.
	uint64_t bytes_offset = 0;
	uint8_t* bytes_ptr = bytes.ptrw();
	ContainerHeader& container_header = *(ContainerHeader*)(&bytes_ptr[bytes_offset]);
	container_header.magic_number = CONTAINER_MAGIC_NUMBER;
	container_header.version = CONTAINER_VERSION;
	container_header.format = _format();
	container_header.format_version = _format_version();
	container_header.shader_count = shaders.size();
	bytes_offset += sizeof(ContainerHeader);
	bytes_offset += _to_bytes_header_extra_data(&bytes_ptr[bytes_offset]);

	memcpy(&bytes_ptr[bytes_offset], &reflection_data, sizeof(ReflectionData));
	bytes_offset += sizeof(ReflectionData);
	bytes_offset += _to_bytes_reflection_extra_data(&bytes_ptr[bytes_offset]);

	if (shader_name.size() > 0) {
		memcpy(&bytes_ptr[bytes_offset], shader_name.ptr(), reflection_data.shader_name_len);
		bytes_offset = aligned_to(bytes_offset + reflection_data.shader_name_len, alignment);
	}

	uint32_t uniform_index = 0;
	for (uint32_t uniform_count : reflection_binding_set_uniforms_count) {
		memcpy(&bytes_ptr[bytes_offset], &uniform_count, sizeof(uniform_count));
		bytes_offset += sizeof(uint32_t);

		for (uint32_t i = 0; i < uniform_count; i++) {
			memcpy(&bytes_ptr[bytes_offset], &reflection_binding_set_uniforms_data[uniform_index],
				sizeof(ReflectionBindingData));
			bytes_offset += sizeof(ReflectionBindingData);
			bytes_offset += _to_bytes_reflection_binding_uniform_extra_data(
				&bytes_ptr[bytes_offset], uniform_index);
			uniform_index++;
		}
	}

	for (uint32_t i = 0; i < reflection_specialization_data.size(); i++) {
		memcpy(&bytes_ptr[bytes_offset], &reflection_specialization_data.ptr()[i],
			sizeof(ReflectionSpecializationData));
		bytes_offset += sizeof(ReflectionSpecializationData);
		bytes_offset += _to_bytes_reflection_specialization_extra_data(&bytes_ptr[bytes_offset], i);
	}

	if (!reflection_shader_stages.is_empty()) {
		uint32_t stage_count = reflection_shader_stages.size();
		memcpy(&bytes_ptr[bytes_offset], reflection_shader_stages.ptr(),
			stage_count * sizeof(RDC::ShaderStage));
		bytes_offset += stage_count * sizeof(RDC::ShaderStage);
	}

	for (uint32_t i = 0; i < shaders.size(); i++) {
		const Shader& shader = shaders[i];
		ShaderHeader& header = *(ShaderHeader*)(&bytes.ptr()[bytes_offset]);
		header.shader_stage = shader.shader_stage;
		header.code_compressed_size = uint32_t(shader.code_compressed_bytes.size());
		header.code_compression_flags = shader.code_compression_flags;
		header.code_decompressed_size = shader.code_decompressed_size;
		bytes_offset += sizeof(ShaderHeader);
		memcpy(&bytes.ptrw()[bytes_offset], shader.code_compressed_bytes.ptr(),
			shader.code_compressed_bytes.size());
		bytes_offset = aligned_to(bytes_offset + shader.code_compressed_bytes.size(), alignment);
		bytes_offset += _to_bytes_shader_extra_data(&bytes_ptr[bytes_offset], i);
	}

	bytes_offset += _to_bytes_footer_extra_data(&bytes_ptr[bytes_offset]);

	ERR_FAIL_COND_V_MSG(bytes_offset != total_size, PackedByteArray(),
		"Amount of bytes written does not match the amount of bytes reserved for the container.");
	return bytes;
}

bool RenderingShaderContainer::compress_code(const uint8_t* p_decompressed_bytes,
	uint32_t p_decompressed_size, uint8_t* p_compressed_bytes, uint32_t* r_compressed_size,
	uint32_t* r_compressed_flags) const
{
	DEV_ASSERT(p_decompressed_bytes != nullptr);
	DEV_ASSERT(p_decompressed_size > 0);
	DEV_ASSERT(p_compressed_bytes != nullptr);
	DEV_ASSERT(r_compressed_size != nullptr);
	DEV_ASSERT(r_compressed_flags != nullptr);

	*r_compressed_flags = 0;

	PackedByteArray zstd_bytes;
	const int64_t zstd_max_bytes =
		Compression::get_max_compressed_buffer_size(p_decompressed_size, Compression::MODE_ZSTD);
	zstd_bytes.resize(zstd_max_bytes);

	const int64_t zstd_size = Compression::compress(
		zstd_bytes.ptrw(), p_decompressed_bytes, p_decompressed_size, Compression::MODE_ZSTD);
	if (zstd_size > 0 && (uint32_t)(zstd_size) < p_decompressed_size) {
		// Only choose Zstd if it results in actual compression.
		memcpy(p_compressed_bytes, zstd_bytes.ptr(), zstd_size);
		*r_compressed_size = zstd_size;
		*r_compressed_flags |= COMPRESSION_FLAG_ZSTD;
	}
	else {
		// Just copy the input to the output directly.
		memcpy(p_compressed_bytes, p_decompressed_bytes, p_decompressed_size);
		*r_compressed_size = p_decompressed_size;
	}

	return true;
}

bool RenderingShaderContainer::decompress_code(const uint8_t* p_compressed_bytes,
	uint32_t p_compressed_size, uint32_t p_compressed_flags, uint8_t* p_decompressed_bytes,
	uint32_t p_decompressed_size) const
{
	DEV_ASSERT(p_compressed_bytes != nullptr);
	DEV_ASSERT(p_compressed_size > 0);
	DEV_ASSERT(p_decompressed_bytes != nullptr);
	DEV_ASSERT(p_decompressed_size > 0);

	bool uses_zstd = p_compressed_flags & COMPRESSION_FLAG_ZSTD;
	if (uses_zstd) {
		if (!Compression::decompress(p_decompressed_bytes, p_decompressed_size, p_compressed_bytes,
				p_compressed_size, Compression::MODE_ZSTD)) {
			ERR_FAIL_V_MSG(false, "Malformed zstd input for decompressing shader code.");
		}
	}
	else {
		memcpy(
			p_decompressed_bytes, p_compressed_bytes, MIN(p_compressed_size, p_decompressed_size));
	}

	return true;
}

RenderingShaderContainer::RenderingShaderContainer(bool p_debug_info_enabled) : debug_info_enabled(p_debug_info_enabled) {}

RenderingShaderContainer::~RenderingShaderContainer() {}

Ref<RenderingShaderContainer> RenderingShaderContainerFormat::create_container() const
{
#if defined(D3D12_ENABLED)
	if (backend == BACKEND_D3D12) {
		return memnew(RenderingShaderContainerD3D12(lib_d3d12));
	}
#endif
#if defined(METAL_ENABLED)
	if (backend == BACKEND_METAL) {
		Ref<RenderingShaderContainerMetal> result;
		result.instantiate();
		result->set_export_mode(export_mode);
		result->set_device_profile(static_cast<const MetalDeviceProfile*>(device_profile));
		return result;
	}
#endif
	return memnew(RenderingShaderContainer(debug_info_enabled));
}

template <typename T>
void RenderingShaderContainer::ReflectSymbol<T>::set_spv_reflect(
	RDC::ShaderStage p_stage, const T* p_spv)
{
}

#include "servers/display/display_server.h"

#define PRINT_RENDER_GRAPH 0
#define FORCE_FULL_ACCESS_BITS 0
#define PRINT_RESOURCE_TRACKER_TOTAL 0
#define PRINT_COMMAND_RECORDING 0

// Prints the total number of bytes used for draw lists in a frame.
#define PRINT_DRAW_LIST_STATS 0

RenderingDeviceGraph::RenderingDeviceGraph()
{
	driver_honors_barriers = false;
	driver_clears_with_copy_engine = false;
	driver_buffers_require_transitions = false;
}

RenderingDeviceGraph::~RenderingDeviceGraph() {}

String RenderingDeviceGraph::_usage_to_string(ResourceUsage p_usage)
{
	switch (p_usage) {
	case RESOURCE_USAGE_NONE:
		return "None";
	case RESOURCE_USAGE_COPY_FROM:
		return "Copy From";
	case RESOURCE_USAGE_COPY_TO:
		return "Copy To";
	case RESOURCE_USAGE_RESOLVE_FROM:
		return "Resolve From";
	case RESOURCE_USAGE_RESOLVE_TO:
		return "Resolve To";
	case RESOURCE_USAGE_UNIFORM_BUFFER_READ:
		return "Uniform Buffer Read";
	case RESOURCE_USAGE_INDIRECT_BUFFER_READ:
		return "Indirect Buffer Read";
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ:
		return "Texture Buffer Read";
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ_WRITE:
		return "Texture Buffer Read Write";
	case RESOURCE_USAGE_STORAGE_BUFFER_READ:
		return "Storage Buffer Read";
	case RESOURCE_USAGE_STORAGE_BUFFER_READ_WRITE:
		return "Storage Buffer Read Write";
	case RESOURCE_USAGE_VERTEX_BUFFER_READ:
		return "Vertex Buffer Read";
	case RESOURCE_USAGE_INDEX_BUFFER_READ:
		return "Index Buffer Read";
	case RESOURCE_USAGE_TEXTURE_SAMPLE:
		return "Texture Sample";
	case RESOURCE_USAGE_STORAGE_IMAGE_READ:
		return "Storage Image Read";
	case RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE:
		return "Storage Image Read Write";
	case RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE:
		return "Attachment Color Read Write";
	case RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE:
		return "Attachment Depth Stencil Read Write";
	case RESOURCE_USAGE_GENERAL:
		return "General";
	default:
		ERR_FAIL_V_MSG("Invalid", vformat("Invalid resource usage %d.", p_usage));
	}
}

bool RenderingDeviceGraph::_is_write_usage(ResourceUsage p_usage)
{
	switch (p_usage) {
	case RESOURCE_USAGE_COPY_FROM:
	case RESOURCE_USAGE_RESOLVE_FROM:
	case RESOURCE_USAGE_UNIFORM_BUFFER_READ:
	case RESOURCE_USAGE_INDIRECT_BUFFER_READ:
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ:
	case RESOURCE_USAGE_STORAGE_BUFFER_READ:
	case RESOURCE_USAGE_VERTEX_BUFFER_READ:
	case RESOURCE_USAGE_INDEX_BUFFER_READ:
	case RESOURCE_USAGE_TEXTURE_SAMPLE:
	case RESOURCE_USAGE_STORAGE_IMAGE_READ:
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_SHADING_RATE_READ:
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_DENSITY_MAP_READ:
	case RESOURCE_USAGE_ACCELERATION_STRUCTURE_READ:
		return false;
	case RESOURCE_USAGE_COPY_TO:
	case RESOURCE_USAGE_RESOLVE_TO:
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ_WRITE:
	case RESOURCE_USAGE_STORAGE_BUFFER_READ_WRITE:
	case RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE:
	case RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE:
	case RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE:
	case RESOURCE_USAGE_GENERAL:
	case RESOURCE_USAGE_ACCELERATION_STRUCTURE_READ_WRITE:
		return true;
	default:
		DEV_ASSERT(false && "Invalid resource tracker usage.");
		return false;
	}
}

RDD::TextureLayout RenderingDeviceGraph::_usage_to_image_layout(ResourceUsage p_usage)
{
	switch (p_usage) {
	case RESOURCE_USAGE_COPY_FROM:
		return RDD::TEXTURE_LAYOUT_COPY_SRC_OPTIMAL;
	case RESOURCE_USAGE_COPY_TO:
		return RDD::TEXTURE_LAYOUT_COPY_DST_OPTIMAL;
	case RESOURCE_USAGE_RESOLVE_FROM:
		return RDD::TEXTURE_LAYOUT_RESOLVE_SRC_OPTIMAL;
	case RESOURCE_USAGE_RESOLVE_TO:
		return RDD::TEXTURE_LAYOUT_RESOLVE_DST_OPTIMAL;
	case RESOURCE_USAGE_TEXTURE_SAMPLE:
		return RDD::TEXTURE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	case RESOURCE_USAGE_STORAGE_IMAGE_READ:
	case RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE:
		return RDD::TEXTURE_LAYOUT_STORAGE_OPTIMAL;
	case RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE:
		return RDD::TEXTURE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	case RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE:
		return RDD::TEXTURE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_SHADING_RATE_READ:
		return RDD::TEXTURE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL;
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_DENSITY_MAP_READ:
		return RDD::TEXTURE_LAYOUT_FRAGMENT_DENSITY_MAP_ATTACHMENT_OPTIMAL;
	case RESOURCE_USAGE_GENERAL:
		return RDD::TEXTURE_LAYOUT_GENERAL;
	case RESOURCE_USAGE_NONE:
		return RDD::TEXTURE_LAYOUT_UNDEFINED;
	default:
		DEV_ASSERT(false && "Invalid resource tracker usage or not an image usage.");
		return RDD::TEXTURE_LAYOUT_UNDEFINED;
	}
}

RDD::BarrierAccessBits RenderingDeviceGraph::_usage_to_access_bits(ResourceUsage p_usage)
{
#if FORCE_FULL_ACCESS_BITS
	return RDD::BarrierAccessBits(
		RDD::BARRIER_ACCESS_MEMORY_READ_BIT | RDD::BARRIER_ACCESS_MEMORY_WRIT
E_BIT);
#else
	switch (p_usage) {
	case RESOURCE_USAGE_NONE:
		return RDD::BarrierAccessBits(0);
	case RESOURCE_USAGE_COPY_FROM:
		return RDD::BARRIER_ACCESS_COPY_READ_BIT;
	case RESOURCE_USAGE_COPY_TO:
		return RDD::BARRIER_ACCESS_COPY_WRITE_BIT;
	case RESOURCE_USAGE_RESOLVE_FROM:
		return RDD::BARRIER_ACCESS_RESOLVE_READ_BIT;
	case RESOURCE_USAGE_RESOLVE_TO:
		return RDD::BARRIER_ACCESS_RESOLVE_WRITE_BIT;
	case RESOURCE_USAGE_UNIFORM_BUFFER_READ:
		return RDD::BARRIER_ACCESS_UNIFORM_READ_BIT;
	case RESOURCE_USAGE_INDIRECT_BUFFER_READ:
		return RDD::BARRIER_ACCESS_INDIRECT_COMMAND_READ_BIT;
	case RESOURCE_USAGE_ACCELERATION_STRUCTURE_READ:
		return RDD::BARRIER_ACCESS_ACCELERATION_STRUCTURE_READ_BIT;
	case RESOURCE_USAGE_STORAGE_BUFFER_READ:
	case RESOURCE_USAGE_STORAGE_IMAGE_READ:
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ:
	case RESOURCE_USAGE_TEXTURE_SAMPLE:
		return RDD::BARRIER_ACCESS_SHADER_READ_BIT;
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ_WRITE:
	case RESOURCE_USAGE_STORAGE_BUFFER_READ_WRITE:
	case RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE:
		return RDD::BarrierAccessBits(
			RDD::BARRIER_ACCESS_SHADER_READ_BIT | RDD::BARRIER_ACCESS_SHADER_WRITE_BIT);
	case RESOURCE_USAGE_VERTEX_BUFFER_READ:
		return RDD::BARRIER_ACCESS_VERTEX_ATTRIBUTE_READ_BIT;
	case RESOURCE_USAGE_INDEX_BUFFER_READ:
		return RDD::BARRIER_ACCESS_INDEX_READ_BIT;
	case RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE:
		return RDD::BarrierAccessBits(RDD::BARRIER_ACCESS_COLOR_ATTACHMENT_READ_BIT |
									  RDD::BARRIER_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
	case RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE:
		return RDD::BarrierAccessBits(RDD::BARRIER_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
									  RDD::BARRIER_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_SHADING_RATE_READ:
		return RDD::BARRIER_ACCESS_FRAGMENT_SHADING_RATE_ATTACHMENT_READ_BIT;
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_DENSITY_MAP_READ:
		return RDD::BARRIER_ACCESS_FRAGMENT_DENSITY_MAP_ATTACHMENT_READ_BIT;
	case RESOURCE_USAGE_GENERAL:
		return RDD::BarrierAccessBits(
			RDD::BARRIER_ACCESS_MEMORY_READ_BIT | RDD::BARRIER_ACCESS_MEMORY_WRITE_BIT);
	case RESOURCE_USAGE_ACCELERATION_STRUCTURE_READ_WRITE:
		return RDD::BarrierAccessBits(RDD::BARRIER_ACCESS_ACCELERATION_STRUCTURE_READ_BIT |
									  RDD::BARRIER_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT);
	default:
		DEV_ASSERT(false && "Invalid usage.");
		return RDD::BarrierAccessBits(0);
	}
#endif
}

bool RenderingDeviceGraph::_check_command_intersection(ResourceTracker* p_resource_tracker,
	int32_t p_previous_command_index, int32_t p_command_index) const
{
	if (p_resource_tracker->usage != RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE &&
		p_resource_tracker->usage != RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE) {
		// We don't check possible intersections for usages that aren't consecutive color or depth
		// writes.
		return true;
	}

	const uint32_t previous_command_data_offset = command_data_offsets[p_previous_command_index];
	const uint32_t current_command_data_offset = command_data_offsets[p_command_index];
	const RecordedCommand& previous_draw_list_command =
		*reinterpret_cast<const RecordedCommand*>(
			&command_data[previous_command_data_offset]);
	const RecordedCommand& current_draw_list_command =
		*reinterpret_cast<const RecordedCommand*>(
			&command_data[current_command_data_offset]);
	if (previous_draw_list_command.type != RecordedCommand::TYPE_DRAW_LIST ||
		current_draw_list_command.type != RecordedCommand::TYPE_DRAW_LIST) {
		// We don't check possible intersections if both commands aren't draw lists.
		return true;
	}

	// We check if the region used by both draw lists have an intersection.
	return previous_draw_list_command.region.intersects(current_draw_list_command.region);
}

bool RenderingDeviceGraph::_check_command_partial_coverage(
	ResourceTracker* p_resource_tracker, int32_t p_command_index) const
{
	if (p_resource_tracker->usage != RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE &&
		p_resource_tracker->usage != RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE) {
		// We don't check for partial coverage in usages that aren't attachment writes.
		return false;
	}

	const uint32_t command_data_offset = command_data_offsets[p_command_index];
	const RecordedCommand& draw_list_command =
		*reinterpret_cast<const RecordedCommand*>(&command_data[command_data_offset]);
	if (draw_list_command.type != RecordedCommand::TYPE_DRAW_LIST) {
		// We don't check for partial coverage on commands that aren't draw lists.
		return false;
	}

	Rect2i texture_region(Point2i(0, 0), p_resource_tracker->texture_size);
	return !draw_list_command.region.encloses(texture_region);
}

int32_t RenderingDeviceGraph::_add_to_command_list(int32_t p_command_index, int32_t p_list_index)
{
	DEV_ASSERT(p_command_index < int32_t(command_count));
	DEV_ASSERT(p_list_index < int32_t(command_list_nodes.size()));

	int32_t next_index = int32_t(command_list_nodes.size());
	command_list_nodes.resize(next_index + 1);

	RecordedCommandListNode& new_node = command_list_nodes[next_index];
	new_node.first = p_command_index;
	new_node.second = p_list_index;
	return next_index;
}

void RenderingDeviceGraph::_add_adjacent_command(
	int32_t p_previous_command_index, int32_t p_command_index, RecordedCommand* r_command)
{
	const uint32_t previous_command_data_offset = command_data_offsets[p_previous_command_index];
	RecordedCommand& previous_command =
		*reinterpret_cast<RecordedCommand*>(&command_data[previous_command_data_offset]);
	previous_command.adjacent_command_list_index =
		_add_to_command_list(p_command_index, previous_command.adjacent_command_list_index);
	previous_command.next_stages = previous_command.next_stages | r_command->self_stages;
	r_command->previous_stages = r_command->previous_stages | previous_command.self_stages;
}

int32_t RenderingDeviceGraph::_add_to_slice_read_list(
	int32_t p_command_index, Rect2i p_subresources, int32_t p_list_index)
{
	DEV_ASSERT(p_command_index < int32_t(command_count));
	DEV_ASSERT(p_list_index < int32_t(read_slice_list_nodes.size()));

	int32_t next_index = int32_t(read_slice_list_nodes.size());
	read_slice_list_nodes.resize(next_index + 1);

	RecordedSliceListNode& new_node = read_slice_list_nodes[next_index];
	new_node.first.first = p_command_index;
	new_node.first.second = p_list_index;
	new_node.second.first = p_subresources;
	return next_index;
}

int32_t RenderingDeviceGraph::_add_to_write_list(
	int32_t p_command_index, Rect2i p_subresources, int32_t p_list_index, bool p_partial_coverage)
{
	DEV_ASSERT(p_command_index < int32_t(command_count));
	DEV_ASSERT(p_list_index < int32_t(write_slice_list_nodes.size()));

	int32_t next_index = int32_t(write_slice_list_nodes.size());
	write_slice_list_nodes.resize(next_index + 1);

	RecordedSliceListNode& new_node = write_slice_list_nodes[next_index];
	new_node.first.first = p_command_index;
	new_node.first.second = p_list_index;
	new_node.second.first = p_subresources;
	new_node.second.second = p_partial_coverage;
	return next_index;
}

// Ensures all commands are 8-byte aligned.
#define GRAPH_ALIGN(x) (((x) + 7u) & 0xFFFFFFF8u)

RenderingDeviceGraph::RecordedCommand* RenderingDeviceGraph::_allocate_command(
	uint32_t p_command_size, int32_t& r_command_index)
{
	uint32_t command_data_offset = command_data.size();
	command_data_offset = GRAPH_ALIGN(command_data_offset);
	command_data_offsets.push_back(command_data_offset);
	command_data.resize(command_data_offset + p_command_size);
	r_command_index = command_count++;
	RecordedCommand* new_command =
		reinterpret_cast<RecordedCommand*>(&command_data[command_data_offset]);
	*new_command = RecordedCommand();
	return new_command;
}

RenderingDeviceGraph::DrawListInstruction* RenderingDeviceGraph::_allocate_draw_list_instruction(
	uint32_t p_instruction_size)
{
	uint32_t draw_list_data_offset = draw_instruction_list.data.size();
	draw_list_data_offset = GRAPH_ALIGN(draw_list_data_offset);
	draw_instruction_list.data.resize(draw_list_data_offset + p_instruction_size);
	return reinterpret_cast<DrawListInstruction*>(
		&draw_instruction_list.data[draw_list_data_offset]);
}

RenderingDeviceGraph::ComputeListInstruction*
RenderingDeviceGraph::_allocate_compute_list_instruction(uint32_t p_instruction_size)
{
	uint32_t compute_list_data_offset = compute_instruction_list.data.size();
	compute_list_data_offset = GRAPH_ALIGN(compute_list_data_offset);
	compute_instruction_list.data.resize(compute_list_data_offset + p_instruction_size);
	return reinterpret_cast<ComputeListInstruction*>(
		&compute_instruction_list.data[compute_list_data_offset]);
}

void RenderingDeviceGraph::_check_discardable_attachment_dependency(
	ResourceTracker* p_resource_tracker, int32_t p_previous_command_index, int32_t p_command_index)
{
	if (!p_resource_tracker->is_discardable) {
		return;
	}

	// Check if the command is a a draw list that clears the attachment completely. If it is, we
	// don't need to modify the previous draw list.
	uint32_t command_offset = command_data_offsets[p_command_index];
	RecordedCommand* draw_list_command =
		reinterpret_cast<RecordedCommand*>(&command_data[command_offset]);
	if (draw_list_command->type == RecordedCommand::TYPE_DRAW_LIST) {
		ResourceTracker** trackers = draw_list_command->trackers();
		for (uint32_t i = 0; i < draw_list_command->trackers_count; i++) {
			if (trackers[i] == p_resource_tracker &&
				draw_list_command->load_ops()[i] == RDD::ATTACHMENT_LOAD_OP_CLEAR) {
				return;
			}
		}
	}

	// Check if the previous command is a draw list.
	uint32_t previous_command_offset = command_data_offsets[p_previous_command_index];
	RecordedCommand* previous_draw_list_command =
		reinterpret_cast<RecordedCommand*>(&command_data[previous_command_offset]);
	if (previous_draw_list_command->type != RecordedCommand::TYPE_DRAW_LIST) {
		return;
	}

	// Search for the tracker inside the draw list command and modify the store operation
	// accordingly.
	ResourceTracker** trackers = previous_draw_list_command->trackers();
	for (uint32_t i = 0; i < previous_draw_list_command->trackers_count; i++) {
		if (trackers[i] == p_resource_tracker) {
			previous_draw_list_command->store_ops()[i] = RDD::ATTACHMENT_STORE_OP_STORE;
			return;
		}
	}
}

void RenderingDeviceGraph::_run_compute_list_command(RDD::CommandBufferID p_command_buffer,
	const uint8_t* p_instruction_data, uint32_t p_instruction_data_size)
{
	uint32_t instruction_data_cursor = 0;
	while (instruction_data_cursor < p_instruction_data_size) {
		DEV_ASSERT(
			(instruction_data_cursor + sizeof(ComputeListInstruction)) <= p_instruction_data_size);

		const ComputeListInstruction* instruction = reinterpret_cast<const ComputeListInstruction*>(
			&p_instruction_data[instruction_data_cursor]);
		switch (instruction->type) {
		case ComputeListInstruction::TYPE_BIND_PIPELINE: {
			const ComputeListInstruction* bind_pipeline_instruction =
				reinterpret_cast<const ComputeListInstruction*>(instruction);
			driver->command_bind_compute_pipeline(
				p_command_buffer, bind_pipeline_instruction->pipeline);
			instruction_data_cursor += sizeof(ComputeListInstruction);
		} break;
		case ComputeListInstruction::TYPE_BIND_UNIFORM_SETS: {
			const ComputeListInstruction* bind_uniform_sets_instruction =
				reinterpret_cast<const ComputeListInstruction*>(instruction);
			driver->command_bind_compute_uniform_sets(p_command_buffer,
				VectorView<RDD::UniformSetID>(bind_uniform_sets_instruction->uniform_set_ids(),
					bind_uniform_sets_instruction->set_count),
				bind_uniform_sets_instruction->shader,
				bind_uniform_sets_instruction->first_set_index,
				bind_uniform_sets_instruction->set_count,
				bind_uniform_sets_instruction->dynamic_offsets_mask);
			instruction_data_cursor +=
				sizeof(ComputeListInstruction) +
				sizeof(RDD::UniformSetID) * bind_uniform_sets_instruction->set_count;
		} break;
		case ComputeListInstruction::TYPE_DISPATCH: {
			const ComputeListInstruction* dispatch_instruction =
				reinterpret_cast<const ComputeListInstruction*>(instruction);
			driver->command_compute_dispatch(p_command_buffer, dispatch_instruction->x_groups,
				dispatch_instruction->y_groups, dispatch_instruction->z_groups);
			instruction_data_cursor += sizeof(ComputeListInstruction);
		} break;
		case ComputeListInstruction::TYPE_DISPATCH_INDIRECT: {
			const ComputeListInstruction* dispatch_indirect_instruction =
				reinterpret_cast<const ComputeListInstruction*>(instruction);
			driver->command_compute_dispatch_indirect(p_command_buffer,
				dispatch_indirect_instruction->buffer, dispatch_indirect_instruction->offset);
			instruction_data_cursor += sizeof(ComputeListInstruction);
		} break;
		case ComputeListInstruction::TYPE_SET_PUSH_CONSTANT: {
			const ComputeListInstruction* set_push_constant_instruction =
				reinterpret_cast<const ComputeListInstruction*>(instruction);
			const VectorView push_constant_data_view(
				reinterpret_cast<const uint32_t*>(set_push_constant_instruction->data()),
				set_push_constant_instruction->size / sizeof(uint32_t));
			driver->command_bind_push_constants(p_command_buffer,
				set_push_constant_instruction->shader, 0, push_constant_data_view);
			instruction_data_cursor += sizeof(ComputeListInstruction);
			instruction_data_cursor += set_push_constant_instruction->size;
		} break;
		case ComputeListInstruction::TYPE_UNIFORM_SET_PREPARE_FOR_USE: {
			const ComputeListInstruction*
				uniform_set_prepare_for_use_instruction =
					reinterpret_cast<const ComputeListInstruction*>(
						instruction);
			driver->command_uniform_set_prepare_for_use(p_command_buffer,
				uniform_set_prepare_for_use_instruction->uniform_set,
				uniform_set_prepare_for_use_instruction->shader,
				uniform_set_prepare_for_use_instruction->set_index);
			instruction_data_cursor += sizeof(ComputeListInstruction);
		} break;
		default:
			DEV_ASSERT(false && "Unknown compute list instruction type.");
			return;
		}

		instruction_data_cursor = GRAPH_ALIGN(instruction_data_cursor);
	}
}

void RenderingDeviceGraph::_get_draw_list_render_pass_and_framebuffer(
	const RecordedCommand* p_draw_list_command, RDD::RenderPassID& r_render_pass,
	RDD::FramebufferID& r_framebuffer)
{
	DEV_ASSERT(p_draw_list_command->trackers_count <= 21 &&
			   "Max number of attachments that can be encoded into the key.");

	// Build a unique key from the load and store ops for each attachment.
	const RDD::AttachmentLoadOp* load_ops = p_draw_list_command->load_ops();
	const RDD::AttachmentStoreOp* store_ops = p_draw_list_command->store_ops();
	uint64_t key = 0;
	for (uint32_t i = 0; i < p_draw_list_command->trackers_count; i++) {
		key |= uint64_t(load_ops[i]) << (i * 3);
		key |= uint64_t(store_ops[i]) << (i * 3 + 2);
	}

	// Check the storage map if the render pass and the framebuffer needs to be created.
	FramebufferCache* framebuffer_cache = p_draw_list_command->framebuffer_cache;
	HashMap<uint64_t, FramebufferStorage>::Iterator it = std::get<4>(*framebuffer_cache).find(key);
	if (it == std::get<4>(*framebuffer_cache).end()) {
		FramebufferStorage storage;
		VectorView<RDD::AttachmentLoadOp> load_ops_view(
			load_ops, p_draw_list_command->trackers_count);
		VectorView<RDD::AttachmentStoreOp> store_ops_view(
			store_ops, p_draw_list_command->trackers_count);
		storage.second = render_pass_creation_function(driver, load_ops_view, store_ops_view,
			std::get<5>(*framebuffer_cache));
		ERR_FAIL_COND(!storage.second);

		storage.first = driver->framebuffer_create(storage.second,
			std::get<2>(*framebuffer_cache), std::get<0>(*framebuffer_cache), std::get<1>(*framebuffer_cache));
		ERR_FAIL_COND(!storage.first);

		it = std::get<4>(*framebuffer_cache).insert(key, storage);
	}

	r_render_pass = it->value.second;
	r_framebuffer = it->value.first;
}

#if PRINT_DRAW_LIST_STATS
static uint32_t draw_list_total_size = 0;
#endif

void RenderingDeviceGraph::_run_draw_list_command(RDD::CommandBufferID p_command_buffer,
	const uint8_t* p_instruction_data, uint32_t p_instruction_data_size)
{
#if PRINT_DRAW_LIST_STATS
	draw_list_total_size += p_instruction_data_size;
#endif

	uint32_t instruction_data_cursor = 0;
	while (instruction_data_cursor < p_instruction_data_size) {
		DEV_ASSERT(
			(instruction_data_cursor + sizeof(DrawListInstruction)) <= p_instruction_data_size);

		const DrawListInstruction* instruction = reinterpret_cast<const DrawListInstruction*>(
			&p_instruction_data[instruction_data_cursor]);
		switch (instruction->type) {
		case DrawListInstruction::TYPE_BIND_INDEX_BUFFER: {
			const DrawListInstruction* bind_index_buffer_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_bind_index_buffer(p_command_buffer,
				bind_index_buffer_instruction->buffer, bind_index_buffer_instruction->format,
				bind_index_buffer_instruction->offset);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_BIND_PIPELINE: {
			const DrawListInstruction* bind_pipeline_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_bind_render_pipeline(
				p_command_buffer, bind_pipeline_instruction->pipeline);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_BIND_UNIFORM_SETS: {
			const DrawListInstruction* bind_uniform_sets_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_bind_render_uniform_sets(p_command_buffer,
				VectorView<RDD::UniformSetID>(bind_uniform_sets_instruction->uniform_set_ids(),
					bind_uniform_sets_instruction->set_count),
				bind_uniform_sets_instruction->shader,
				bind_uniform_sets_instruction->first_set_index,
				bind_uniform_sets_instruction->set_count,
				bind_uniform_sets_instruction->dynamic_offsets_mask);
			instruction_data_cursor +=
				sizeof(DrawListInstruction) +
				sizeof(RDD::UniformSetID) * bind_uniform_sets_instruction->set_count;
		} break;
		case DrawListInstruction::TYPE_BIND_VERTEX_BUFFERS: {
			const DrawListInstruction* bind_vertex_buffers_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_bind_vertex_buffers(p_command_buffer,
				bind_vertex_buffers_instruction->vertex_buffers_count,
				bind_vertex_buffers_instruction->vertex_buffers(),
				bind_vertex_buffers_instruction->vertex_buffer_offsets(),
				bind_vertex_buffers_instruction->vertex_buffers_dynamic_offsets_mask);
			instruction_data_cursor += sizeof(DrawListInstruction);
			instruction_data_cursor +=
				sizeof(RDD::BufferID) * bind_vertex_buffers_instruction->vertex_buffers_count;
			instruction_data_cursor +=
				sizeof(uint64_t) * bind_vertex_buffers_instruction->vertex_buffers_count;
		} break;
		case DrawListInstruction::TYPE_CLEAR_ATTACHMENTS: {
			const DrawListInstruction* clear_attachments_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			const VectorView attachments_clear_view(
				clear_attachments_instruction->attachments_clear(),
				clear_attachments_instruction->attachments_clear_count);
			const VectorView attachments_clear_rect_view(
				clear_attachments_instruction->attachments_clear_rect(),
				clear_attachments_instruction->attachments_clear_rect_count);
			driver->command_render_clear_attachments(
				p_command_buffer, attachments_clear_view, attachments_clear_rect_view);
			instruction_data_cursor += sizeof(DrawListInstruction);
			instruction_data_cursor += sizeof(RDD::AttachmentClear) *
									   clear_attachments_instruction->attachments_clear_count;
			instruction_data_cursor +=
				sizeof(Rect2i) * clear_attachments_instruction->attachments_clear_rect_count;
		} break;
		case DrawListInstruction::TYPE_DRAW: {
			const DrawListInstruction* draw_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_draw(p_command_buffer, draw_instruction->vertex_count,
				draw_instruction->instance_count, 0, 0);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_DRAW_INDEXED: {
			const DrawListInstruction* draw_indexed_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_draw_indexed(p_command_buffer,
				draw_indexed_instruction->index_count, draw_indexed_instruction->instance_count,
				draw_indexed_instruction->first_index, 0, 0);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_DRAW_INDIRECT: {
			const DrawListInstruction* draw_indirect_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_draw_indirect(p_command_buffer,
				draw_indirect_instruction->buffer, draw_indirect_instruction->offset,
				draw_indirect_instruction->draw_count, draw_indirect_instruction->stride);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_DRAW_INDEXED_INDIRECT: {
			const DrawListInstruction* draw_indexed_indirect_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_draw_indexed_indirect(p_command_buffer,
				draw_indexed_indirect_instruction->buffer,
				draw_indexed_indirect_instruction->offset,
				draw_indexed_indirect_instruction->draw_count,
				draw_indexed_indirect_instruction->stride);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_EXECUTE_COMMANDS: {
			const DrawListInstruction* execute_commands_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_buffer_execute_secondary(
				p_command_buffer, execute_commands_instruction->command_buffer);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_NEXT_SUBPASS: {
			const DrawListInstruction* next_subpass_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_next_render_subpass(
				p_command_buffer, next_subpass_instruction->command_buffer_type);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_SET_BLEND_CONSTANTS: {
			const DrawListInstruction* set_blend_constants_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_set_blend_constants(
				p_command_buffer, set_blend_constants_instruction->color);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_SET_LINE_WIDTH: {
			const DrawListInstruction* set_line_width_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_set_line_width(
				p_command_buffer, set_line_width_instruction->width);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_SET_PUSH_CONSTANT: {
			const DrawListInstruction* set_push_constant_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			const VectorView push_constant_data_view(
				reinterpret_cast<const uint32_t*>(set_push_constant_instruction->data()),
				set_push_constant_instruction->size / sizeof(uint32_t));
			driver->command_bind_push_constants(p_command_buffer,
				set_push_constant_instruction->shader, 0, push_constant_data_view);
			instruction_data_cursor += sizeof(DrawListInstruction);
			instruction_data_cursor += set_push_constant_instruction->size;
		} break;
		case DrawListInstruction::TYPE_SET_SCISSOR: {
			const DrawListInstruction* set_scissor_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_set_scissor(p_command_buffer, set_scissor_instruction->rect);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_SET_VIEWPORT: {
			const DrawListInstruction* set_viewport_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_set_viewport(p_command_buffer, set_viewport_instruction->rect);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_UNIFORM_SET_PREPARE_FOR_USE: {
			const DrawListInstruction*
				uniform_set_prepare_for_use_instruction =
					reinterpret_cast<const DrawListInstruction*>(
						instruction);
			driver->command_uniform_set_prepare_for_use(p_command_buffer,
				uniform_set_prepare_for_use_instruction->uniform_set,
				uniform_set_prepare_for_use_instruction->shader,
				uniform_set_prepare_for_use_instruction->set_index);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		default:
			DEV_ASSERT(false && "Unknown draw list instruction type.");
			return;
		}

		instruction_data_cursor = GRAPH_ALIGN(instruction_data_cursor);
	}
}

void RenderingDeviceGraph::_add_draw_list_begin(FramebufferCache* p_framebuffer_cache,
	RDD::RenderPassID p_render_pass, RDD::FramebufferID p_framebuffer, Rect2i p_region,
	VectorView<AttachmentOperation> p_attachment_operations,
	VectorView<RDD::RenderPassClearValue> p_attachment_clear_values, uint32_t p_stages,
	uint32_t p_breadcrumb, bool p_split_cmd_buffer)
{
	DEV_ASSERT(p_attachment_operations.size() == p_attachment_clear_values.size());

	draw_instruction_list.clear();
	draw_instruction_list.index++;
	draw_instruction_list.framebuffer_cache = p_framebuffer_cache;
	draw_instruction_list.render_pass = p_render_pass;
	draw_instruction_list.framebuffer = p_framebuffer;
	draw_instruction_list.region = p_region;
	draw_instruction_list.stages = p_stages;
	draw_instruction_list.attachment_operations.resize(p_attachment_operations.size());
	draw_instruction_list.attachment_clear_values.resize(p_attachment_clear_values.size());

	for (uint32_t i = 0; i < p_attachment_operations.size(); i++) {
		draw_instruction_list.attachment_operations[i] = p_attachment_operations[i];
		draw_instruction_list.attachment_clear_values[i] = p_attachment_clear_values[i];
	}

	draw_instruction_list.split_cmd_buffer = p_split_cmd_buffer;

#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	draw_instruction_list.breadcrumb = p_breadcrumb;
#endif
}

void RenderingDeviceGraph::_run_secondary_command_buffer_task(
	const SecondaryCommandBuffer* p_secondary)
{
	driver->command_buffer_begin_secondary(
		p_secondary->second.first.first, p_secondary->second.second.first, 0, p_secondary->second.second.second);
	_run_draw_list_command(p_secondary->second.first.first, p_secondary->first.ptr(),
		p_secondary->first.size());
	driver->command_buffer_end(p_secondary->second.first.first);
}

void RenderingDeviceGraph::_run_render_commands(int32_t p_level,
	const RecordedCommandSort* p_sorted_commands, uint32_t p_sorted_commands_count,
	RDD::CommandBufferID& r_command_buffer, CommandBufferPool& r_command_buffer_pool,
	int32_t& r_current_label_index, int32_t& r_current_label_level)
{
	for (uint32_t i = 0; i < p_sorted_commands_count; i++) {
		const uint32_t command_index = std::get<2>(p_sorted_commands[i]);
		const uint32_t command_data_offset = command_data_offsets[command_index];
		const RecordedCommand* command =
			reinterpret_cast<const RecordedCommand*>(&command_data[command_data_offset]);
		_run_label_command_change(r_command_buffer, command->label_index, p_level, false, true,
			&p_sorted_commands[i], p_sorted_commands_count - i, r_current_label_index,
			r_current_label_level);

		switch (command->type) {
		case RecordedCommand::TYPE_BUFFER_CLEAR: {
			const RecordedCommand* buffer_clear_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_clear_buffer(r_command_buffer, buffer_clear_command->buffer,
				buffer_clear_command->offset, buffer_clear_command->size);
		} break;
		case RecordedCommand::TYPE_BUFFER_COPY: {
			const RecordedCommand* buffer_copy_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_copy_buffer(r_command_buffer, buffer_copy_command->source,
				buffer_copy_command->destination, buffer_copy_command->buffer_copy_region);
		} break;
		case RecordedCommand::TYPE_BUFFER_GET_DATA: {
			const RecordedCommand* buffer_get_data_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_copy_buffer(r_command_buffer, buffer_get_data_command->source,
				buffer_get_data_command->destination, buffer_get_data_command->buffer_copy_region);
		} break;
		case RecordedCommand::TYPE_BUFFER_UPDATE: {
			const RecordedCommand* buffer_update_command =
				reinterpret_cast<const RecordedCommand*>(command);
			const RecordedBufferCopy* command_buffer_copies =
				buffer_update_command->buffer_copies();
			for (uint32_t j = 0; j < buffer_update_command->buffer_copies_count; j++) {
				driver->command_copy_buffer(r_command_buffer, command_buffer_copies[j].first,
					buffer_update_command->destination, command_buffer_copies[j].second);
			}
		} break;
		case RecordedCommand::TYPE_DRIVER_CALLBACK: {
			const RecordedCommand* driver_callback_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver_callback_command->callback(
				driver, r_command_buffer, driver_callback_command->userdata);
		} break;
		case RecordedCommand::TYPE_COMPUTE_LIST: {
			if (driver_workarounds[0] && workarounds_draw_list_found) {
				// Avoid compute after draw workaround. Refer to the comment that enables this in
				// the Vulkan driver for more information.
				workarounds_draw_list_found = false;

				// Create or reuse a command buffer and finish recording the current one.
				driver->command_buffer_end(r_command_buffer);

				while (r_command_buffer_pool.first.second >= r_command_buffer_pool.second.first.size()) {
					RDD::CommandBufferID command_buffer =
						driver->command_buffer_create(r_command_buffer_pool.first.first);
					RDD::SemaphoreID command_semaphore = driver->semaphore_create();
					r_command_buffer_pool.second.first.push_back(command_buffer);
					r_command_buffer_pool.second.second.push_back(command_semaphore);
				}

				// Start recording on the next usable command buffer from the pool.
				uint32_t command_buffer_index = r_command_buffer_pool.first.second++;
				r_command_buffer = r_command_buffer_pool.second.first[command_buffer_index];
				driver->command_buffer_begin(r_command_buffer);
			}

			const RecordedCommand* compute_list_command =
				reinterpret_cast<const RecordedCommand*>(command);
			_run_compute_list_command(r_command_buffer, compute_list_command->instruction_data(),
				compute_list_command->instruction_data_size);
		} break;
		case RecordedCommand::TYPE_DRAW_LIST: {
			if (driver_workarounds[0]) {
				// Indicate that a draw list was encountered for the workaround.
				workarounds_draw_list_found = true;
			}

			const RecordedCommand* draw_list_command =
				reinterpret_cast<const RecordedCommand*>(command);

			if (draw_list_command->split_cmd_buffer) {
				// Create or reuse a command buffer and finish recording the current one.
				driver->command_buffer_end(r_command_buffer);

				while (r_command_buffer_pool.first.second >= r_command_buffer_pool.second.first.size()) {
					RDD::CommandBufferID command_buffer =
						driver->command_buffer_create(r_command_buffer_pool.first.first);
					RDD::SemaphoreID command_semaphore = driver->semaphore_create();
					r_command_buffer_pool.second.first.push_back(command_buffer);
					r_command_buffer_pool.second.second.push_back(command_semaphore);
				}

				// Start recording on the next usable command buffer from the pool.
				uint32_t command_buffer_index = r_command_buffer_pool.first.second++;
				r_command_buffer = r_command_buffer_pool.second.first[command_buffer_index];
				driver->command_buffer_begin(r_command_buffer);
			}

			const VectorView clear_values(
				draw_list_command->clear_values(), draw_list_command->clear_values_count);
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
			driver->command_insert_breadcrumb(r_command_buffer, draw_list_command->breadcrumb);
#endif
			RDD::RenderPassID render_pass;
			RDD::FramebufferID framebuffer;
			if (draw_list_command->framebuffer_cache != nullptr) {
				_get_draw_list_render_pass_and_framebuffer(
					draw_list_command, render_pass, framebuffer);
			}
			else {
				render_pass = draw_list_command->render_pass;
				framebuffer = draw_list_command->framebuffer;
			}

			if (framebuffer && render_pass) {
				driver->command_begin_render_pass(r_command_buffer, render_pass, framebuffer,
					draw_list_command->command_buffer_type, draw_list_command->region,
					clear_values);
				_run_draw_list_command(r_command_buffer, draw_list_command->draw_list_instruction_data(),
					draw_list_command->instruction_data_size);
				driver->command_end_render_pass(r_command_buffer);
			}
		} break;
		case RecordedCommand::TYPE_TEXTURE_CLEAR_COLOR: {
			const RecordedCommand* texture_clear_color_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_clear_color_texture(r_command_buffer,
				texture_clear_color_command->texture, RDD::TEXTURE_LAYOUT_COPY_DST_OPTIMAL,
				texture_clear_color_command->color, texture_clear_color_command->range);
		} break;
		case RecordedCommand::TYPE_TEXTURE_CLEAR_DEPTH_STENCIL: {
			const RecordedCommand* texture_clear_depth_stencil_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_clear_depth_stencil_texture(r_command_buffer,
				texture_clear_depth_stencil_command->texture, RDD::TEXTURE_LAYOUT_COPY_DST_OPTIMAL,
				texture_clear_depth_stencil_command->depth,
				texture_clear_depth_stencil_command->stencil,
				texture_clear_depth_stencil_command->range);
		} break;
		case RecordedCommand::TYPE_TEXTURE_COPY: {
			const RecordedCommand* texture_copy_command =
				reinterpret_cast<const RecordedCommand*>(command);
			const VectorView<RDD::TextureCopyRegion> command_texture_copy_regions_view(
				texture_copy_command->texture_copy_regions(),
				texture_copy_command->texture_copy_regions_count);
			driver->command_copy_texture(r_command_buffer, texture_copy_command->from_texture,
				RDD::TEXTURE_LAYOUT_COPY_SRC_OPTIMAL, texture_copy_command->to_texture,
				RDD::TEXTURE_LAYOUT_COPY_DST_OPTIMAL, command_texture_copy_regions_view);
		} break;
		case RecordedCommand::TYPE_TEXTURE_GET_DATA: {
			const RecordedCommand* texture_get_data_command =
				reinterpret_cast<const RecordedCommand*>(command);
			const VectorView<RDD::BufferTextureCopyRegion> command_buffer_texture_copy_regions_view(
				texture_get_data_command->buffer_texture_copy_regions(),
				texture_get_data_command->buffer_texture_copy_regions_count);
			driver->command_copy_texture_to_buffer(r_command_buffer,
				texture_get_data_command->from_texture, RDD::TEXTURE_LAYOUT_COPY_SRC_OPTIMAL,
				texture_get_data_command->to_buffer, command_buffer_texture_copy_regions_view);
		} break;
		case RecordedCommand::TYPE_TEXTURE_RESOLVE: {
			const RecordedCommand* texture_resolve_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_resolve_texture(r_command_buffer, texture_resolve_command->from_texture,
				RDD::TEXTURE_LAYOUT_RESOLVE_SRC_OPTIMAL, texture_resolve_command->src_layer,
				texture_resolve_command->src_mipmap, texture_resolve_command->to_texture,
				RDD::TEXTURE_LAYOUT_RESOLVE_DST_OPTIMAL, texture_resolve_command->dst_layer,
				texture_resolve_command->dst_mipmap);
		} break;
		case RecordedCommand::TYPE_TEXTURE_UPDATE: {
			const RecordedCommand* texture_update_command =
				reinterpret_cast<const RecordedCommand*>(command);
			const RecordedBufferToTextureCopy* command_buffer_to_texture_copies =
				texture_update_command->buffer_to_texture_copies();
			for (uint32_t j = 0; j < texture_update_command->buffer_to_texture_copies_count; j++) {
				driver->command_copy_buffer_to_texture(r_command_buffer,
					command_buffer_to_texture_copies[j].first,
					texture_update_command->to_texture, RDD::TEXTURE_LAYOUT_COPY_DST_OPTIMAL,
					command_buffer_to_texture_copies[j].second);
			}
		} break;
		case RecordedCommand::TYPE_CAPTURE_TIMESTAMP: {
			const RecordedCommand* texture_capture_timestamp_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_timestamp_write(r_command_buffer,
				texture_capture_timestamp_command->pool, texture_capture_timestamp_command->index);
		} break;
		default: {
			DEV_ASSERT(false && "Unknown recorded command type.");
			return;
		}
		}
	}
}

void RenderingDeviceGraph::_run_label_command_change(RDD::CommandBufferID p_command_buffer,
	int32_t p_new_label_index, int32_t p_new_level, bool p_ignore_previous_value,
	bool p_use_label_for_empty, const RecordedCommandSort* p_sorted_commands,
	uint32_t p_sorted_commands_count, int32_t& r_current_label_index,
	int32_t& r_current_label_level)
{
	if (command_label_count == 0) {
		// Ignore any label operations if no labels were pushed.
		return;
	}

	if (p_ignore_previous_value || p_new_label_index != r_current_label_index ||
		p_new_level != r_current_label_level) {
		if (!p_ignore_previous_value &&
			(p_use_label_for_empty || r_current_label_index >= 0 || r_current_label_level >= 0)) {
			// End the current label.
			driver->command_end_label(p_command_buffer);
		}

		String label_name;
		Color label_color;
		if (p_new_label_index >= 0) {
			const char* label_chars =
				&command_label_chars[command_label_offsets[p_new_label_index]];
			label_name.append_utf8(label_chars);
			label_color = command_label_colors[p_new_label_index];
		}
		else if (p_use_label_for_empty) {
			label_name = "Command Graph";
			label_color = Color(1, 1, 1, 1);
		}
		else {
			return;
		}

		// Add the level to the name.
		label_name += " (L" + itos(p_new_level) + ")";

		if (p_sorted_commands != nullptr && p_sorted_commands_count > 0) {
			// Analyze the commands in the level that have the same label to detect what type of
			// operations are performed.
			bool copy_commands = false;
			bool compute_commands = false;
			bool draw_commands = false;
			bool custom_commands = false;
			for (uint32_t i = 0; i < p_sorted_commands_count; i++) {
				const uint32_t command_index = std::get<2>(p_sorted_commands[i]);
				const uint32_t command_data_offset = command_data_offsets[command_index];
				const RecordedCommand* command =
					reinterpret_cast<RecordedCommand*>(&command_data[command_data_offset]);
				if (command->label_index != p_new_label_index) {
					break;
				}

				switch (command->type) {
				case RecordedCommand::TYPE_BUFFER_CLEAR:
				case RecordedCommand::TYPE_BUFFER_COPY:
				case RecordedCommand::TYPE_BUFFER_GET_DATA:
				case RecordedCommand::TYPE_BUFFER_UPDATE:
				case RecordedCommand::TYPE_TEXTURE_CLEAR_COLOR:
				case RecordedCommand::TYPE_TEXTURE_CLEAR_DEPTH_STENCIL:
				case RecordedCommand::TYPE_TEXTURE_COPY:
				case RecordedCommand::TYPE_TEXTURE_GET_DATA:
				case RecordedCommand::TYPE_TEXTURE_RESOLVE:
				case RecordedCommand::TYPE_TEXTURE_UPDATE: {
					copy_commands = true;
				} break;
				case RecordedCommand::TYPE_COMPUTE_LIST: {
					compute_commands = true;
				} break;
				case RecordedCommand::TYPE_DRAW_LIST: {
					draw_commands = true;
				} break;
				case RecordedCommand::TYPE_DRIVER_CALLBACK: {
					custom_commands = true;
				} break;
				default: {
					// Ignore command.
				} break;
				}

				if (copy_commands && compute_commands && draw_commands && custom_commands) {
					// There's no more command types to find.
					break;
				}
			}

			if (copy_commands || compute_commands || draw_commands || custom_commands) {
				// Add the operations to the name.
				bool plus_after_copy =
					copy_commands && (compute_commands || draw_commands || custom_commands);
				bool plus_after_compute = compute_commands && (draw_commands || custom_commands);
				bool plus_after_draw = draw_commands && custom_commands;
				label_name += " (";
				label_name += copy_commands ? "Copy" : "";
				label_name += plus_after_copy ? "+" : "";
				label_name += compute_commands ? "Compute" : "";
				label_name += plus_after_compute ? "+" : "";
				label_name += draw_commands ? "Draw" : "";
				label_name += plus_after_draw ? "+" : "";
				label_name += custom_commands ? "Custom" : "";
				label_name += ")";
			}
		}

		// Start the new label.
		CharString label_name_utf8 = label_name.utf8();
		driver->command_begin_label(p_command_buffer, label_name_utf8.get_data(), label_color);

		r_current_label_index = p_new_label_index;
		r_current_label_level = p_new_level;
	}
}

void RenderingDeviceGraph::_boost_priority_for_render_commands(
	RecordedCommandSort* p_sorted_commands, uint32_t p_sorted_commands_count,
	uint32_t& r_boosted_priority)
{
	if (p_sorted_commands_count == 0) {
		return;
	}

	const uint32_t boosted_priority_value = 0;
	if (r_boosted_priority > 0) {
		bool perform_sort = false;
		for (uint32_t j = 0; j < p_sorted_commands_count; j++) {
			if (std::get<1>(p_sorted_commands[j]) == r_boosted_priority) {
				std::get<1>(p_sorted_commands[j]) = boosted_priority_value;
				perform_sort = true;
			}
		}

		if (perform_sort) {
			SortArray<RecordedCommandSort> command_sorter;
			command_sorter.sort(p_sorted_commands, p_sorted_commands_count);
		}
	}

	if (std::get<1>(p_sorted_commands[p_sorted_commands_count - 1]) != boosted_priority_value) {
		r_boosted_priority = std::get<1>(p_sorted_commands[p_sorted_commands_count - 1]);
	}
}

void RenderingDeviceGraph::finalize()
{
	if (!frames.is_empty()) {
		_wait_for_secondary_command_buffer_tasks();
	}

	for (Frame& f : frames) {
		for (SecondaryCommandBuffer& secondary : f.first) {
			if (secondary.second.first.second.id != 0) {
				driver->command_pool_free(secondary.second.first.second);
			}
		}
	}

	frames.clear();
}

void RenderingDeviceGraph::begin()
{
	command_data.clear();
	command_data_offsets.clear();
	command_normalization_barriers.clear();
	command_transition_barriers.clear();
	command_buffer_barriers.clear();
	command_label_chars.clear();
	command_label_colors.clear();
	command_label_offsets.clear();
	command_list_nodes.clear();
	read_slice_list_nodes.clear();
	write_slice_list_nodes.clear();
	command_count = 0;
	command_label_count = 0;
	command_timestamp_index = -1;
	command_synchronization_index = -1;
	command_synchronization_pending = false;
	command_label_index = -1;
	frames[frame].second = 0;
	draw_instruction_list.index = 0;
	compute_instruction_list.index = 0;
	tracking_frame++;

#ifdef DEV_ENABLED
	write_dependency_counters.clear();
#endif
}

void RenderingDeviceGraph::add_buffer_clear(
	RDD::BufferID p_dst, ResourceTracker* p_dst_tracker, uint32_t p_offset, uint32_t p_size)
{
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_BUFFER_CLEAR;
	command->buffer = p_dst;
	command->offset = p_offset;
	command->size = p_size;

	ResourceUsage usage;
	if (driver_clears_with_copy_engine) {
		command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
		usage = RESOURCE_USAGE_COPY_TO;
	}
	else {
		// If the driver is uncapable of using the copy engine for clearing the buffer (e.g. D3D12),
		// we must transition it to storage buffer read/write usage.
		command->self_stages = RDD::PIPELINE_STAGE_CLEAR_STORAGE_BIT;
		usage = RESOURCE_USAGE_STORAGE_BUFFER_READ_WRITE;
	}

	_add_command_to_graph(&p_dst_tracker, &usage, 1, command_index, command);
}

void RenderingDeviceGraph::add_buffer_copy(RDD::BufferID p_src, ResourceTracker* p_src_tracker,
	RDD::BufferID p_dst, ResourceTracker* p_dst_tracker, RDD::BufferCopyRegion p_region)
{
	// Source tracker is allowed to be null as it could be a read-only buffer.
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_BUFFER_COPY;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->source = p_src;
	command->destination = p_dst;
	command->buffer_copy_region = p_region;

	ResourceTracker* trackers[2] = {p_dst_tracker, p_src_tracker};
	ResourceUsage usages[2] = {RESOURCE_USAGE_COPY_TO, RESOURCE_USAGE_COPY_FROM};
	_add_command_to_graph(
		trackers, usages, p_src_tracker != nullptr ? 2 : 1, command_index, command);
}

void RenderingDeviceGraph::add_buffer_get_data(RDD::BufferID p_src, ResourceTracker* p_src_tracker,
	RDD::BufferID p_dst, RDD::BufferCopyRegion p_region)
{
	// Source tracker is allowed to be null as it could be a read-only buffer.
	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_BUFFER_GET_DATA;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->source = p_src;
	command->destination = p_dst;
	command->buffer_copy_region = p_region;

	if (p_src_tracker != nullptr) {
		ResourceUsage usage = RESOURCE_USAGE_COPY_FROM;
		_add_command_to_graph(&p_src_tracker, &usage, 1, command_index, command);
	}
	else {
		_add_command_to_graph(nullptr, nullptr, 0, command_index, command);
	}
}

void RenderingDeviceGraph::add_buffer_update(RDD::BufferID p_dst, ResourceTracker* p_dst_tracker,
	VectorView<RecordedBufferCopy> p_buffer_copies)
{
	DEV_ASSERT(p_dst_tracker != nullptr);

	size_t buffer_copies_size = p_buffer_copies.size() * sizeof(RecordedBufferCopy);
	uint64_t command_size = sizeof(RecordedCommand) + buffer_copies_size;
	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_BUFFER_UPDATE;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->destination = p_dst;
	command->buffer_copies_count = p_buffer_copies.size();

	RecordedBufferCopy* buffer_copies = command->buffer_copies();
	for (uint32_t i = 0; i < command->buffer_copies_count; i++) {
		buffer_copies[i] = p_buffer_copies[i];
	}

	ResourceUsage buffer_usage = RESOURCE_USAGE_COPY_TO;
	_add_command_to_graph(&p_dst_tracker, &buffer_usage, 1, command_index, command);
}

void RenderingDeviceGraph::add_driver_callback(RDD::DriverCallback p_callback, void* p_userdata,
	VectorView<ResourceTracker*> p_trackers,
	VectorView<RenderingDeviceGraph::ResourceUsage> p_usages)
{
	DEV_ASSERT(p_trackers.size() == p_usages.size());

	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_DRIVER_CALLBACK;
	command->callback = p_callback;
	command->userdata = p_userdata;
	_add_command_to_graph((ResourceTracker**)p_trackers.ptr(), (ResourceUsage*)p_usages.ptr(),
		p_trackers.size(), command_index, command);
}

void RenderingDeviceGraph::add_compute_list_begin(
	RDC::BreadcrumbMarker p_phase, uint32_t p_breadcrumb_data)
{
	compute_instruction_list.clear();
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	compute_instruction_list.breadcrumb = p_breadcrumb_data | (p_phase & ((1 << 16) - 1));
#endif
	compute_instruction_list.index++;
}

void RenderingDeviceGraph::add_compute_list_bind_pipeline(RDD::PipelineID p_pipeline)
{
	ComputeListInstruction* instruction =
		reinterpret_cast<ComputeListInstruction*>(
			_allocate_compute_list_instruction(sizeof(ComputeListInstruction)));
	instruction->type = ComputeListInstruction::TYPE_BIND_PIPELINE;
	instruction->pipeline = p_pipeline;
	compute_instruction_list.stages |= RDD::PIPELINE_STAGE_COMPUTE_SHADER_BIT;
}

void RenderingDeviceGraph::add_compute_list_bind_uniform_set(
	RDD::ShaderID p_shader, RDD::UniformSetID p_uniform_set, uint32_t set_index)
{
	add_compute_list_bind_uniform_sets(p_shader, VectorView(&p_uniform_set, 1), set_index, 1);
}

void RenderingDeviceGraph::add_compute_list_bind_uniform_sets(RDD::ShaderID p_shader,
	VectorView<RDD::UniformSetID> p_uniform_sets, uint32_t p_first_set_index, uint32_t p_set_count)
{
	DEV_ASSERT(p_uniform_sets.size() >= p_set_count);

	uint32_t instruction_size =
		sizeof(ComputeListInstruction) + sizeof(RDD::UniformSetID) * p_set_count;
	ComputeListInstruction* instruction =
		reinterpret_cast<ComputeListInstruction*>(
			_allocate_compute_list_instruction(instruction_size));
	instruction->type = ComputeListInstruction::TYPE_BIND_UNIFORM_SETS;
	instruction->shader = p_shader;
	instruction->first_set_index = p_first_set_index;
	instruction->set_count = p_set_count;
	instruction->dynamic_offsets_mask = driver->uniform_sets_get_dynamic_offsets(
		p_uniform_sets, p_shader, p_first_set_index, p_set_count);

	RDD::UniformSetID* ids = instruction->uniform_set_ids();
	for (uint32_t i = 0; i < p_set_count; i++) {
		ids[i] = p_uniform_sets[i];
	}
}

void RenderingDeviceGraph::add_compute_list_dispatch(
	uint32_t p_x_groups, uint32_t p_y_groups, uint32_t p_z_groups)
{
	ComputeListInstruction* instruction = reinterpret_cast<ComputeListInstruction*>(
		_allocate_compute_list_instruction(sizeof(ComputeListInstruction)));
	instruction->type = ComputeListInstruction::TYPE_DISPATCH;
	instruction->x_groups = p_x_groups;
	instruction->y_groups = p_y_groups;
	instruction->z_groups = p_z_groups;
}

void RenderingDeviceGraph::add_compute_list_dispatch_indirect(
	RDD::BufferID p_buffer, uint32_t p_offset)
{
	ComputeListInstruction* instruction =
		reinterpret_cast<ComputeListInstruction*>(
			_allocate_compute_list_instruction(sizeof(ComputeListInstruction)));
	instruction->type = ComputeListInstruction::TYPE_DISPATCH_INDIRECT;
	instruction->buffer = p_buffer;
	instruction->offset = p_offset;
	compute_instruction_list.stages |= RDD::PIPELINE_STAGE_DRAW_INDIRECT_BIT;
}

void RenderingDeviceGraph::add_compute_list_set_push_constant(
	RDD::ShaderID p_shader, const void* p_data, uint32_t p_data_size)
{
	uint32_t instruction_size = sizeof(ComputeListInstruction) + p_data_size;
	ComputeListInstruction* instruction =
		reinterpret_cast<ComputeListInstruction*>(
			_allocate_compute_list_instruction(instruction_size));
	instruction->type = ComputeListInstruction::TYPE_SET_PUSH_CONSTANT;
	instruction->size = p_data_size;
	instruction->shader = p_shader;
	memcpy(instruction->data(), p_data, p_data_size);
}

void RenderingDeviceGraph::add_compute_list_uniform_set_prepare_for_use(
	RDD::ShaderID p_shader, RDD::UniformSetID p_uniform_set, uint32_t set_index)
{
	ComputeListInstruction* instruction =
		reinterpret_cast<ComputeListInstruction*>(
			_allocate_compute_list_instruction(
				sizeof(ComputeListInstruction)));
	instruction->type = ComputeListInstruction::TYPE_UNIFORM_SET_PREPARE_FOR_USE;
	instruction->shader = p_shader;
	instruction->uniform_set = p_uniform_set;
	instruction->set_index = set_index;
}

void RenderingDeviceGraph::add_compute_list_usage(ResourceTracker* p_tracker, ResourceUsage p_usage)
{
	DEV_ASSERT(p_tracker != nullptr);

	p_tracker->reset_if_outdated(tracking_frame);

	if (p_tracker->compute_list_index != compute_instruction_list.index) {
		compute_instruction_list.command_trackers.push_back(p_tracker);
		compute_instruction_list.command_tracker_usages.push_back(p_usage);
		p_tracker->compute_list_index = compute_instruction_list.index;
		p_tracker->compute_list_usage = p_usage;
	}
#ifdef DEV_ENABLED
	else if (p_tracker->compute_list_usage != p_usage) {
		ERR_FAIL_MSG(vformat("Tracker can't have more than one type of usage in the same compute "
							 "list. Compute list usage is %s and the requested usage is %s.",
			_usage_to_string(p_tracker->compute_list_usage), _usage_to_string(p_usage)));
	}
#endif
}

void RenderingDeviceGraph::add_compute_list_usages(
	VectorView<ResourceTracker*> p_trackers, VectorView<ResourceUsage> p_usages)
{
	DEV_ASSERT(p_trackers.size() == p_usages.size());

	for (uint32_t i = 0; i < p_trackers.size(); i++) {
		add_compute_list_usage(p_trackers[i], p_usages[i]);
	}
}

void RenderingDeviceGraph::add_compute_list_end()
{
	int32_t command_index;
	uint32_t instruction_data_size = compute_instruction_list.data.size();
	uint32_t command_size = sizeof(RecordedCommand) + instruction_data_size;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_COMPUTE_LIST;
	command->self_stages = compute_instruction_list.stages;
	command->instruction_data_size = instruction_data_size;
	memcpy(command->instruction_data(), compute_instruction_list.data.ptr(),
		instruction_data_size);
	_add_command_to_graph(compute_instruction_list.command_trackers.ptr(),
		compute_instruction_list.command_tracker_usages.ptr(),
		compute_instruction_list.command_trackers.size(), command_index, command);
}

void RenderingDeviceGraph::add_draw_list_begin(FramebufferCache* p_framebuffer_cache,
	Rect2i p_region, VectorView<AttachmentOperation> p_attachment_operations,
	VectorView<RDD::RenderPassClearValue> p_attachment_clear_values, uint32_t p_stages,
	uint32_t p_breadcrumb, bool p_split_cmd_buffer)
{
	_add_draw_list_begin(p_framebuffer_cache, RDD::RenderPassID(), RDD::FramebufferID(), p_region,
		p_attachment_operations, p_attachment_clear_values, p_stages, p_breadcrumb,
		p_split_cmd_buffer);
}

void RenderingDeviceGraph::add_draw_list_begin(RDD::RenderPassID p_render_pass,
	RDD::FramebufferID p_framebuffer, Rect2i p_region,
	VectorView<AttachmentOperation> p_attachment_operations,
	VectorView<RDD::RenderPassClearValue> p_attachment_clear_values, uint32_t p_stages,
	uint32_t p_breadcrumb, bool p_split_cmd_buffer)
{
	_add_draw_list_begin(nullptr, p_render_pass, p_framebuffer, p_region, p_attachment_operations,
		p_attachment_clear_values, p_stages, p_breadcrumb, p_split_cmd_buffer);
}

void RenderingDeviceGraph::add_draw_list_bind_index_buffer(
	RDD::BufferID p_buffer, RenderingDeviceCommons::IndexBufferFormat p_format, uint32_t p_offset)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_BIND_INDEX_BUFFER;
	instruction->buffer = p_buffer;
	instruction->format = p_format;
	instruction->offset = p_offset;
	draw_instruction_list.stages |= RDD::PIPELINE_STAGE_VERTEX_INPUT_BIT;
}

void RenderingDeviceGraph::add_draw_list_bind_pipeline(
	RDD::PipelineID p_pipeline, uint32_t p_pipeline_stage_bits)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_BIND_PIPELINE;
	instruction->pipeline = p_pipeline;
	draw_instruction_list.stages = draw_instruction_list.stages | p_pipeline_stage_bits;
}

void RenderingDeviceGraph::add_draw_list_bind_uniform_set(
	RDD::ShaderID p_shader, RDD::UniformSetID p_uniform_set, uint32_t set_index)
{
	add_draw_list_bind_uniform_sets(p_shader, VectorView(&p_uniform_set, 1), set_index, 1);
}

void RenderingDeviceGraph::add_draw_list_bind_uniform_sets(RDD::ShaderID p_shader,
	VectorView<RDD::UniformSetID> p_uniform_sets, uint32_t p_first_index, uint32_t p_set_count)
{
	DEV_ASSERT(p_uniform_sets.size() >= p_set_count);

	uint32_t instruction_size =
		sizeof(DrawListInstruction) + sizeof(RDD::UniformSetID) * p_set_count;
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(instruction_size));
	instruction->type = DrawListInstruction::TYPE_BIND_UNIFORM_SETS;
	instruction->shader = p_shader;
	instruction->first_set_index = p_first_index;
	instruction->set_count = p_set_count;
	instruction->dynamic_offsets_mask = driver->uniform_sets_get_dynamic_offsets(
		p_uniform_sets, p_shader, p_first_index, p_set_count);

	for (uint32_t i = 0; i < p_set_count; i++) {
		instruction->uniform_set_ids()[i] = p_uniform_sets[i];
	}
}

void RenderingDeviceGraph::add_draw_list_bind_vertex_buffers(
	Span<RDD::BufferID> p_vertex_buffers, Span<uint64_t> p_vertex_buffer_offsets)
{
	DEV_ASSERT(p_vertex_buffers.size() == p_vertex_buffer_offsets.size());

	uint32_t instruction_size = sizeof(DrawListInstruction) +
								sizeof(RDD::BufferID) * p_vertex_buffers.size() +
								sizeof(uint64_t) * p_vertex_buffer_offsets.size();
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(instruction_size));
	instruction->type = DrawListInstruction::TYPE_BIND_VERTEX_BUFFERS;
	instruction->vertex_buffers_count = p_vertex_buffers.size();
	instruction->vertex_buffers_dynamic_offsets_mask = driver->buffer_get_dynamic_offsets(p_vertex_buffers);

	RDD::BufferID* vertex_buffers = instruction->vertex_buffers();
	uint64_t* vertex_buffer_offsets = instruction->vertex_buffer_offsets();
	for (uint32_t i = 0; i < instruction->vertex_buffers_count; i++) {
		vertex_buffers[i] = p_vertex_buffers[i];
		vertex_buffer_offsets[i] = p_vertex_buffer_offsets[i];
	}

	if (instruction->vertex_buffers_count > 0) {
		draw_instruction_list.stages |= RDD::PIPELINE_STAGE_VERTEX_INPUT_BIT;
	}
}

void RenderingDeviceGraph::add_draw_list_clear_attachments(
	VectorView<RDD::AttachmentClear> p_attachments_clear,
	VectorView<Rect2i> p_attachments_clear_rect)
{
	uint32_t instruction_size = sizeof(DrawListInstruction) +
								sizeof(RDD::AttachmentClear) * p_attachments_clear.size() +
								sizeof(Rect2i) * p_attachments_clear_rect.size();
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(instruction_size));
	instruction->type = DrawListInstruction::TYPE_CLEAR_ATTACHMENTS;
	instruction->attachments_clear_count = p_attachments_clear.size();
	instruction->attachments_clear_rect_count = p_attachments_clear_rect.size();

	RDD::AttachmentClear* attachments_clear = instruction->attachments_clear();
	Rect2i* attachments_clear_rect = instruction->attachments_clear_rect();
	for (uint32_t i = 0; i < instruction->attachments_clear_count; i++) {
		attachments_clear[i] = p_attachments_clear[i];
	}

	for (uint32_t i = 0; i < instruction->attachments_clear_rect_count; i++) {
		attachments_clear_rect[i] = p_attachments_clear_rect[i];
	}
}

void RenderingDeviceGraph::add_draw_list_draw(uint32_t p_vertex_count, uint32_t p_instance_count)
{
	DrawListInstruction* instruction = reinterpret_cast<DrawListInstruction*>(
		_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_DRAW;
	instruction->vertex_count = p_vertex_count;
	instruction->instance_count = p_instance_count;
}

void RenderingDeviceGraph::add_draw_list_draw_indexed(
	uint32_t p_index_count, uint32_t p_instance_count, uint32_t p_first_index)
{
	DrawListInstruction* instruction = reinterpret_cast<DrawListInstruction*>(
		_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_DRAW_INDEXED;
	instruction->index_count = p_index_count;
	instruction->instance_count = p_instance_count;
	instruction->first_index = p_first_index;
}

void RenderingDeviceGraph::add_draw_list_draw_indirect(
	RDD::BufferID p_buffer, uint32_t p_offset, uint32_t p_draw_count, uint32_t p_stride)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_DRAW_INDIRECT;
	instruction->buffer = p_buffer;
	instruction->offset = p_offset;
	instruction->draw_count = p_draw_count;
	instruction->stride = p_stride;
	draw_instruction_list.stages |= RDD::PIPELINE_STAGE_DRAW_INDIRECT_BIT;
}

void RenderingDeviceGraph::add_draw_list_draw_indexed_indirect(
	RDD::BufferID p_buffer, uint32_t p_offset, uint32_t p_draw_count, uint32_t p_stride)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_DRAW_INDEXED_INDIRECT;
	instruction->buffer = p_buffer;
	instruction->offset = p_offset;
	instruction->draw_count = p_draw_count;
	instruction->stride = p_stride;
	draw_instruction_list.stages |= RDD::PIPELINE_STAGE_DRAW_INDIRECT_BIT;
}

void RenderingDeviceGraph::add_draw_list_execute_commands(RDD::CommandBufferID p_command_buffer)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_EXECUTE_COMMANDS;
	instruction->command_buffer = p_command_buffer;
}

void RenderingDeviceGraph::add_draw_list_next_subpass(RDD::CommandBufferType p_command_buffer_type)
{
	DrawListInstruction* instruction = reinterpret_cast<DrawListInstruction*>(
		_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_NEXT_SUBPASS;
	instruction->command_buffer_type = p_command_buffer_type;
}

void RenderingDeviceGraph::add_draw_list_set_blend_constants(const Color& p_color)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_SET_BLEND_CONSTANTS;
	instruction->color = p_color;
}

void RenderingDeviceGraph::add_draw_list_set_line_width(float p_width)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_SET_LINE_WIDTH;
	instruction->width = p_width;
}

void RenderingDeviceGraph::add_draw_list_set_push_constant(
	RDD::ShaderID p_shader, const void* p_data, uint32_t p_data_size)
{
	uint32_t instruction_size = sizeof(DrawListInstruction) + p_data_size;
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(instruction_size));
	instruction->type = DrawListInstruction::TYPE_SET_PUSH_CONSTANT;
	instruction->size = p_data_size;
	instruction->shader = p_shader;
	memcpy(instruction->data(), p_data, p_data_size);
}

void RenderingDeviceGraph::add_draw_list_set_scissor(Rect2i p_rect)
{
	DrawListInstruction* instruction = reinterpret_cast<DrawListInstruction*>(
		_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_SET_SCISSOR;
	instruction->rect = p_rect;
}

void RenderingDeviceGraph::add_draw_list_set_viewport(Rect2i p_rect)
{
	DrawListInstruction* instruction = reinterpret_cast<DrawListInstruction*>(
		_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_SET_VIEWPORT;
	instruction->rect = p_rect;
}

void RenderingDeviceGraph::add_draw_list_uniform_set_prepare_for_use(
	RDD::ShaderID p_shader, RDD::UniformSetID p_uniform_set, uint32_t set_index)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_UNIFORM_SET_PREPARE_FOR_USE;
	instruction->shader = p_shader;
	instruction->uniform_set = p_uniform_set;
	instruction->set_index = set_index;
}

void RenderingDeviceGraph::add_draw_list_usage(ResourceTracker* p_tracker, ResourceUsage p_usage)
{
	p_tracker->reset_if_outdated(tracking_frame);

	if (p_tracker->draw_list_index != draw_instruction_list.index) {
		draw_instruction_list.command_trackers.push_back(p_tracker);
		draw_instruction_list.command_tracker_usages.push_back(p_usage);
		p_tracker->draw_list_index = draw_instruction_list.index;
		p_tracker->draw_list_usage = p_usage;
	}
#ifdef DEV_ENABLED
	else if (p_tracker->draw_list_usage != p_usage) {
		ERR_FAIL_MSG(vformat("Tracker can't have more than one type of usage in the same draw "
							 "list. Draw list usage is %s and the requested usage is %s.",
			_usage_to_string(p_tracker->draw_list_usage), _usage_to_string(p_usage)));
	}
#endif
}

void RenderingDeviceGraph::add_draw_list_usages(
	VectorView<ResourceTracker*> p_trackers, VectorView<ResourceUsage> p_usages)
{
	DEV_ASSERT(p_trackers.size() == p_usages.size());

	for (uint32_t i = 0; i < p_trackers.size(); i++) {
		add_draw_list_usage(p_trackers[i], p_usages[i]);
	}
}

void RenderingDeviceGraph::add_draw_list_end()
{
	FramebufferCache* framebuffer_cache = draw_instruction_list.framebuffer_cache;
	int32_t command_index;
	uint32_t clear_values_size =
		sizeof(RDD::RenderPassClearValue) * draw_instruction_list.attachment_clear_values.size();
	uint32_t trackers_count = framebuffer_cache != nullptr ? std::get<3>(*framebuffer_cache).size() : 0;
	uint32_t trackers_and_ops_size = (sizeof(ResourceTracker*) + sizeof(RDD::AttachmentLoadOp) +
										 sizeof(RDD::AttachmentStoreOp)) *
									 trackers_count;
	uint32_t instruction_data_size = draw_instruction_list.data.size();
	uint32_t command_size = sizeof(RecordedCommand) + clear_values_size +
							trackers_and_ops_size + instruction_data_size;
	RecordedCommand* command =
		reinterpret_cast<RecordedCommand*>(_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_DRAW_LIST;
	command->self_stages = draw_instruction_list.stages;
	command->framebuffer_cache = framebuffer_cache;
	command->render_pass = draw_instruction_list.render_pass;
	command->framebuffer = draw_instruction_list.framebuffer;
	command->instruction_data_size = instruction_data_size;
	command->command_buffer_type = RDD::COMMAND_BUFFER_TYPE_PRIMARY;
	command->region = draw_instruction_list.region;
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	command->breadcrumb = draw_instruction_list.breadcrumb;
#endif
	command->split_cmd_buffer = draw_instruction_list.split_cmd_buffer;
	command->clear_values_count = draw_instruction_list.attachment_clear_values.size();
	command->trackers_count = trackers_count;

	// Initialize the load and store operations to their default behaviors. The store behavior will
	// be modified if a command depends on the result of this render pass.
	uint32_t attachment_op_count = draw_instruction_list.attachment_operations.size();
	ResourceTracker** trackers = command->trackers();
	RDD::AttachmentLoadOp* load_ops = command->load_ops();
	RDD::AttachmentStoreOp* store_ops = command->store_ops();
	for (uint32_t i = 0; i < command->trackers_count; i++) {
		ResourceTracker* resource_tracker = std::get<3>(*framebuffer_cache)[i];
		if (resource_tracker != nullptr) {
			if (i < command->clear_values_count && i < attachment_op_count &&
				draw_instruction_list.attachment_operations[i] == ATTACHMENT_OPERATION_CLEAR) {
				load_ops[i] = RDD::ATTACHMENT_LOAD_OP_CLEAR;
			}
			else if (i < attachment_op_count && draw_instruction_list.attachment_operations[i] ==
													  ATTACHMENT_OPERATION_IGNORE) {
				load_ops[i] = RDD::ATTACHMENT_LOAD_OP_DONT_CARE;
			}
			else if (resource_tracker->is_discardable) {
				bool resource_has_parent = resource_tracker->parent != nullptr;
				ResourceTracker* search_tracker =
					resource_has_parent ? resource_tracker->parent : resource_tracker;
				search_tracker->reset_if_outdated(tracking_frame);
				bool resource_was_modified_this_frame =
					search_tracker->write_command_or_list_index >= 0;
				load_ops[i] = resource_was_modified_this_frame ? RDD::ATTACHMENT_LOAD_OP_LOAD
															   : RDD::ATTACHMENT_LOAD_OP_DONT_CARE;
			}
			else {
				load_ops[i] = RDD::ATTACHMENT_LOAD_OP_LOAD;
			}

			store_ops[i] = resource_tracker->is_discardable ? RDD::ATTACHMENT_STORE_OP_DONT_CARE
															: RDD::ATTACHMENT_STORE_OP_STORE;
		}
		else {
			load_ops[i] = RDD::ATTACHMENT_LOAD_OP_DONT_CARE;
			store_ops[i] = RDD::ATTACHMENT_STORE_OP_DONT_CARE;
		}

		trackers[i] = resource_tracker;
	}

	RDD::RenderPassClearValue* clear_values = command->clear_values();
	for (uint32_t i = 0; i < command->clear_values_count; i++) {
		clear_values[i] = draw_instruction_list.attachment_clear_values[i];
	}

	memcpy(
		command->draw_list_instruction_data(), draw_instruction_list.data.ptr(), instruction_data_size);
	_add_command_to_graph(draw_instruction_list.command_trackers.ptr(),
		draw_instruction_list.command_tracker_usages.ptr(),
		draw_instruction_list.command_trackers.size(), command_index, command);
}

void RenderingDeviceGraph::add_texture_clear_color(RDD::TextureID p_dst,
	ResourceTracker* p_dst_tracker, const Color& p_color,
	const RDD::TextureSubresourceRange& p_range)
{
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_CLEAR_COLOR;
	command->texture = p_dst;
	command->color = p_color;
	command->range = p_range;

	ResourceUsage usage;
	if (driver_clears_with_copy_engine) {
		command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
		usage = RESOURCE_USAGE_COPY_TO;
	}
	else {
		// If the driver is uncapable of using the copy engine for clearing the image (e.g. D3D12),
		// we must either transition the resource to a render target or a storage image as that's
		// the only two ways it can perform the operation.
		if (p_dst_tracker->texture_usage & RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT) {
			command->self_stages = RDD::PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			usage = RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE;
		}
		else {
			command->self_stages = RDD::PIPELINE_STAGE_CLEAR_STORAGE_BIT;
			usage = RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE;
		}
	}

	_add_command_to_graph(&p_dst_tracker, &usage, 1, command_index, command);
}

void RenderingDeviceGraph::add_texture_clear_depth_stencil(RDD::TextureID p_dst,
	ResourceTracker* p_dst_tracker, float p_depth, uint8_t p_stencil,
	const RDD::TextureSubresourceRange& p_range)
{
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	RecordedCommand* command =
		reinterpret_cast<RecordedCommand*>(
			_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_CLEAR_DEPTH_STENCIL;
	command->texture = p_dst;
	command->depth = p_depth;
	command->stencil = p_stencil;
	command->range = p_range;

	ResourceUsage usage;
	if (driver_clears_with_copy_engine) {
		command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
		usage = RESOURCE_USAGE_COPY_TO;
	}
	else {
		// If the driver is uncapable of using the copy engine for clearing the image (e.g. D3D12),
		// we must transition the resource to a depth stencil as that's the only way it can perform
		// the operation.
		command->self_stages = RDD::PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
									  RDD::PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		usage = RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE;
	}

	_add_command_to_graph(&p_dst_tracker, &usage, 1, command_index, command);
}

void RenderingDeviceGraph::add_texture_copy(RDD::TextureID p_src, ResourceTracker* p_src_tracker,
	RDD::TextureID p_dst, ResourceTracker* p_dst_tracker,
	VectorView<RDD::TextureCopyRegion> p_texture_copy_regions)
{
	DEV_ASSERT(p_src_tracker != nullptr);
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	uint64_t command_size = sizeof(RecordedCommand) +
							p_texture_copy_regions.size() * sizeof(RDD::TextureCopyRegion);
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_COPY;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->from_texture = p_src;
	command->to_texture = p_dst;
	command->texture_copy_regions_count = p_texture_copy_regions.size();

	RDD::TextureCopyRegion* texture_copy_regions = command->texture_copy_regions();
	for (uint32_t i = 0; i < command->texture_copy_regions_count; i++) {
		texture_copy_regions[i] = p_texture_copy_regions[i];
	}

	ResourceTracker* trackers[2] = {p_dst_tracker, p_src_tracker};
	ResourceUsage usages[2] = {RESOURCE_USAGE_COPY_TO, RESOURCE_USAGE_COPY_FROM};
	_add_command_to_graph(trackers, usages, 2, command_index, command);
}

void RenderingDeviceGraph::add_texture_get_data(RDD::TextureID p_src,
	ResourceTracker* p_src_tracker, RDD::BufferID p_dst,
	VectorView<RDD::BufferTextureCopyRegion> p_buffer_texture_copy_regions,
	ResourceTracker* p_dst_tracker)
{
	DEV_ASSERT(p_src_tracker != nullptr);

	int32_t command_index;
	uint64_t command_size =
		sizeof(RecordedCommand) +
		p_buffer_texture_copy_regions.size() * sizeof(RDD::BufferTextureCopyRegion);
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_GET_DATA;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->from_texture = p_src;
	command->to_buffer = p_dst;
	command->buffer_texture_copy_regions_count = p_buffer_texture_copy_regions.size();

	RDD::BufferTextureCopyRegion* buffer_texture_copy_regions =
		command->buffer_texture_copy_regions();
	for (uint32_t i = 0; i < command->buffer_texture_copy_regions_count; i++) {
		buffer_texture_copy_regions[i] = p_buffer_texture_copy_regions[i];
	}

	if (p_dst_tracker != nullptr) {
		// Add the optional destination tracker if it was provided.
		ResourceTracker* trackers[2] = {p_dst_tracker, p_src_tracker};
		ResourceUsage usages[2] = {RESOURCE_USAGE_COPY_TO, RESOURCE_USAGE_COPY_FROM};
		_add_command_to_graph(trackers, usages, 2, command_index, command);
	}
	else {
		ResourceUsage usage = RESOURCE_USAGE_COPY_FROM;
		_add_command_to_graph(&p_src_tracker, &usage, 1, command_index, command);
	}
}

void RenderingDeviceGraph::add_texture_resolve(RDD::TextureID p_src, ResourceTracker* p_src_tracker,
	RDD::TextureID p_dst, ResourceTracker* p_dst_tracker, uint32_t p_src_layer,
	uint32_t p_src_mipmap, uint32_t p_dst_layer, uint32_t p_dst_mipmap)
{
	DEV_ASSERT(p_src_tracker != nullptr);
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_RESOLVE;
	command->self_stages = RDD::PIPELINE_STAGE_RESOLVE_BIT;
	command->from_texture = p_src;
	command->to_texture = p_dst;
	command->src_layer = p_src_layer;
	command->src_mipmap = p_src_mipmap;
	command->dst_layer = p_dst_layer;
	command->dst_mipmap = p_dst_mipmap;

	ResourceTracker* trackers[2] = {p_dst_tracker, p_src_tracker};
	ResourceUsage usages[2] = {RESOURCE_USAGE_RESOLVE_TO, RESOURCE_USAGE_RESOLVE_FROM};
	_add_command_to_graph(trackers, usages, 2, command_index, command);
}

void RenderingDeviceGraph::add_texture_update(RDD::TextureID p_dst, ResourceTracker* p_dst_tracker,
	VectorView<RecordedBufferToTextureCopy> p_buffer_copies,
	VectorView<ResourceTracker*> p_buffer_trackers)
{
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	uint64_t command_size = sizeof(RecordedCommand) +
							p_buffer_copies.size() * sizeof(RecordedBufferToTextureCopy);
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_UPDATE;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->to_texture = p_dst;
	command->buffer_to_texture_copies_count = p_buffer_copies.size();

	RecordedBufferToTextureCopy* buffer_to_texture_copies = command->buffer_to_texture_copies();
	for (uint32_t i = 0; i < command->buffer_to_texture_copies_count; i++) {
		buffer_to_texture_copies[i] = p_buffer_copies[i];
	}

	if (p_buffer_trackers.size() > 0) {
		// Add the optional buffer trackers if they were provided.
		thread_local LocalVector<ResourceTracker*> trackers;
		thread_local LocalVector<ResourceUsage> usages;
		trackers.clear();
		usages.clear();
		for (uint32_t i = 0; i < p_buffer_trackers.size(); i++) {
			trackers.push_back(p_buffer_trackers[i]);
			usages.push_back(RESOURCE_USAGE_COPY_FROM);
		}

		trackers.push_back(p_dst_tracker);
		usages.push_back(RESOURCE_USAGE_COPY_TO);

		_add_command_to_graph(
			trackers.ptr(), usages.ptr(), trackers.size(), command_index, command);
	}
	else {
		ResourceUsage usage = RESOURCE_USAGE_COPY_TO;
		_add_command_to_graph(&p_dst_tracker, &usage, 1, command_index, command);
	}
}

void RenderingDeviceGraph::add_capture_timestamp(RDD::QueryPoolID p_query_pool, uint32_t p_index)
{
	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_CAPTURE_TIMESTAMP;
	command->self_stages = 0;
	command->pool = p_query_pool;
	command->index = p_index;
	_add_command_to_graph(nullptr, nullptr, 0, command_index, command);
}

void RenderingDeviceGraph::add_synchronization()
{
	// Synchronization is only acknowledged if commands have been recorded on the graph already.
	if (command_count > 0) {
		command_synchronization_pending = true;
	}
}

void RenderingDeviceGraph::begin_label(const Span<char>& p_label_name, const Color& p_color)
{
	uint32_t command_label_offset = command_label_chars.size();
	int command_label_size = p_label_name.size();
	command_label_chars.resize(command_label_offset + command_label_size + 1);
	memcpy(&command_label_chars[command_label_offset], p_label_name.ptr(), command_label_size);
	command_label_chars[command_label_offset + command_label_size] = '\0';
	command_label_colors.push_back(p_color);
	command_label_offsets.push_back(command_label_offset);
	command_label_index = command_label_count;
	command_label_count++;
}

void RenderingDeviceGraph::end_label() { command_label_index = -1; }

void RenderingDeviceGraph::end(bool p_reorder_commands, bool p_full_barriers,
	RDD::CommandBufferID& r_command_buffer, CommandBufferPool& r_command_buffer_pool)
{
	if (command_count == 0) {
		// No commands have been logged, do nothing.
		return;
	}

	thread_local LocalVector<RecordedCommandSort> commands_sorted;
	if (p_reorder_commands) {
		thread_local LocalVector<int64_t> command_stack;
		thread_local LocalVector<int32_t> sorted_command_indices;
		thread_local LocalVector<uint32_t> command_degrees;
		int32_t adjacency_list_index = 0;
		int32_t command_index;

		// Count all the incoming connections to every node by traversing their adjacency list.
		command_degrees.resize(command_count);
		memset(command_degrees.ptr(), 0, sizeof(uint32_t) * command_degrees.size());
		for (uint32_t i = 0; i < command_count; i++) {
			const RecordedCommand& recorded_command =
				*reinterpret_cast<const RecordedCommand*>(&command_data[command_data_offsets[i]]);
			adjacency_list_index = recorded_command.adjacent_command_list_index;
			while (adjacency_list_index >= 0) {
				const RecordedCommandListNode& command_list_node =
					command_list_nodes[adjacency_list_index];
				DEV_ASSERT((command_list_node.first != int32_t(i)) &&
						   "Command can't have itself as a dependency.");
				command_degrees[command_list_node.first] += 1;
				adjacency_list_index = command_list_node.second;
			}
		}

		// Push to the stack all nodes that have no incoming connections.
		command_stack.clear();
		for (uint32_t i = 0; i < command_count; i++) {
			if (command_degrees[i] == 0) {
				command_stack.push_back(i);
			}
		}

		sorted_command_indices.clear();
		while (!command_stack.is_empty()) {
			// Pop command from the stack.
			command_index = command_stack[command_stack.size() - 1];
			command_stack.resize(command_stack.size() - 1);

			// Add it to the sorted commands.
			sorted_command_indices.push_back(command_index);

			// Search for its adjacents and lower their degree for every visit. If the degree
			// reaches zero, we push the command to the stack.
			const uint32_t command_data_offset = command_data_offsets[command_index];
			const RecordedCommand& recorded_command =
				*reinterpret_cast<const RecordedCommand*>(&command_data[command_data_offset]);
			adjacency_list_index = recorded_command.adjacent_command_list_index;
			while (adjacency_list_index >= 0) {
				const RecordedCommandListNode& command_list_node =
					command_list_nodes[adjacency_list_index];
				uint32_t& command_degree = command_degrees[command_list_node.first];
				DEV_ASSERT(command_degree > 0);
				command_degree--;
				if (command_degree == 0) {
					command_stack.push_back(command_list_node.first);
				}

				adjacency_list_index = command_list_node.second;
			}
		}

		// Batch buffer, texture, draw lists and compute operations together.
		const uint32_t PriorityTable[] = {
			0, // TYPE_NONE
			6, // TYPE_BOTTOM_LEVEL_ACCELERATION_STRUCTURE_BUILD
			6, // TYPE_TOP_LEVEL_ACCELERATION_STRUCTURE_BUILD
			1, // TYPE_BUFFER_CLEAR
			1, // TYPE_BUFFER_COPY
			1, // TYPE_BUFFER_GET_DATA
			1, // TYPE_BUFFER_UPDATE
			4, // TYPE_COMPUTE_LIST
			7, // TYPE_RAYTRACING_LIST
			3, // TYPE_DRAW_LIST
			2, // TYPE_TEXTURE_CLEAR_COLOR
			2, // TYPE_TEXTURE_CLEAR_DEPTH_STENCIL
			2, // TYPE_TEXTURE_COPY
			2, // TYPE_TEXTURE_GET_DATA
			2, // TYPE_TEXTURE_RESOLVE
			2, // TYPE_TEXTURE_UPDATE
			2, // TYPE_CAPTURE_TIMESTAMP
			5, // TYPE_DRIVER_CALLBACK
		};
		static_assert(std_size(PriorityTable) == RecordedCommand::TYPE_MAX,
			"PriorityTable must have one entry per RecordedCommand::Type");

		commands_sorted.clear();
		commands_sorted.resize(command_count);

		for (uint32_t i = 0; i < command_count; i++) {
			const int32_t sorted_command_index = sorted_command_indices[i];
			const uint32_t command_data_offset = command_data_offsets[sorted_command_index];
			const RecordedCommand recorded_command =
				*reinterpret_cast<const RecordedCommand*>(&command_data[command_data_offset]);
			const uint32_t next_command_level = std::get<0>(commands_sorted[sorted_command_index]) + 1;
			adjacency_list_index = recorded_command.adjacent_command_list_index;
			while (adjacency_list_index >= 0) {
				const RecordedCommandListNode& command_list_node =
					command_list_nodes[adjacency_list_index];
				uint32_t& adjacent_command_level =
					std::get<0>(commands_sorted[command_list_node.first]);
				if (adjacent_command_level < next_command_level) {
					adjacent_command_level = next_command_level;
				}

				adjacency_list_index = command_list_node.second;
			}

			std::get<2>(commands_sorted[sorted_command_index]) = sorted_command_index;
			std::get<1>(commands_sorted[sorted_command_index]) = PriorityTable[recorded_command.type];
		}
	}
	else {
		commands_sorted.clear();
		commands_sorted.resize(command_count);

		for (uint32_t i = 0; i < command_count; i++) {
			std::get<2>(commands_sorted[i]) = i;
		}
	}

	_wait_for_secondary_command_buffer_tasks();

	if (command_count > 0) {
		int32_t current_label_index = -1;
		int32_t current_label_level = -1;
		_run_label_command_change(r_command_buffer, -1, -1, true, true, nullptr, 0,
			current_label_index, current_label_level);

		if (driver_workarounds[0]) {
			// Reset the state of the workaround.
			workarounds_draw_list_found = false;
		}

#if PRINT_DRAW_LIST_STATS
		draw_list_total_size = 0;
#endif

		if (p_reorder_commands) {
#if PRINT_RENDER_GRAPH
			print_line("BEFORE SORT");
			_print_render_commands(commands_sorted.ptr(), command_count);
#endif

			commands_sorted.sort();

#if PRINT_RENDER_GRAPH
			print_line("AFTER SORT");
			_print_render_commands(commands_sorted.ptr(), command_count);
#endif

#if PRINT_COMMAND_RECORDING
			print_line(vformat("Recording %d commands", command_count));
#endif

			uint32_t boosted_priority = 0;
			uint32_t current_level = std::get<0>(commands_sorted[0]);
			uint32_t current_level_start = 0;
			for (uint32_t i = 0; i < command_count; i++) {
				if (current_level != std::get<0>(commands_sorted[i])) {
					RecordedCommandSort* level_command_ptr = &commands_sorted[current_level_start];
					uint32_t level_command_count = i - current_level_start;
					_boost_priority_for_render_commands(
						level_command_ptr, level_command_count, boosted_priority);
					_group_barriers_for_render_commands(
						r_command_buffer, level_command_ptr, level_command_count, p_full_barriers);
					_run_render_commands(current_level, level_command_ptr, level_command_count,
						r_command_buffer, r_command_buffer_pool, current_label_index,
						current_label_level);
					current_level = std::get<0>(commands_sorted[i]);
					current_level_start = i;
				}
			}

			RecordedCommandSort* level_command_ptr = &commands_sorted[current_level_start];
			uint32_t level_command_count = command_count - current_level_start;
			_boost_priority_for_render_commands(
				level_command_ptr, level_command_count, boosted_priority);
			_group_barriers_for_render_commands(
				r_command_buffer, level_command_ptr, level_command_count, p_full_barriers);
			_run_render_commands(current_level, level_command_ptr, level_command_count,
				r_command_buffer, r_command_buffer_pool, current_label_index, current_label_level);

#if PRINT_RENDER_GRAPH
			print_line("COMMANDS", command_count, "LEVELS", current_level + 1);
#endif
		}
		else {
			for (uint32_t i = 0; i < command_count; i++) {
				_group_barriers_for_render_commands(
					r_command_buffer, &commands_sorted[i], 1, p_full_barriers);
				_run_render_commands(i, &commands_sorted[i], 1, r_command_buffer,
					r_command_buffer_pool, current_label_index, current_label_level);
			}
		}

		_run_label_command_change(r_command_buffer, -1, -1, false, false, nullptr, 0,
			current_label_index, current_label_level);

#if PRINT_DRAW_LIST_STATS
		print_line(vformat("Draw list %d bytes", draw_list_total_size));
#endif
#if PRINT_COMMAND_RECORDING
		print_line(vformat("Recorded %d commands", command_count));
#endif
	}

	// Advance the frame counter. It's not necessary to do this if no commands are recorded because
	// that means no secondary command buffers were used.
	frame = (frame + 1) % frames.size();
}

#if PRINT_RESOURCE_TRACKER_TOTAL
static uint32_t resource_tracker_total = 0;
#endif

RenderingDeviceGraph::ResourceTracker* RenderingDeviceGraph::resource_tracker_create()
{
#if PRINT_RESOURCE_TRACKER_TOTAL
	print_line("Resource trackers:", ++resource_tracker_total);
#endif
	return memnew(ResourceTracker);
}

void RenderingDeviceGraph::resource_tracker_free(ResourceTracker* p_tracker)
{
	if (p_tracker == nullptr) {
		return;
	}

	if (p_tracker->in_parent_dirty_list) {
		// Delete the tracker from the parent's dirty linked list.
		if (p_tracker->parent->dirty_shared_list == p_tracker) {
			p_tracker->parent->dirty_shared_list = p_tracker->next_shared;
		}
		else {
			ResourceTracker* node = p_tracker->parent->dirty_shared_list;
			while (node != nullptr) {
				if (node->next_shared == p_tracker) {
					node->next_shared = p_tracker->next_shared;
					node = nullptr;
				}
				else {
					node = node->next_shared;
				}
			}
		}
	}

	memdelete(p_tracker);

#if PRINT_RESOURCE_TRACKER_TOTAL
	print_line("Resource trackers:", --resource_tracker_total);
#endif
}

RenderingDeviceGraph::FramebufferCache* RenderingDeviceGraph::framebuffer_cache_create()
{
	return memnew(FramebufferCache);
}

void RenderingDeviceGraph::framebuffer_cache_free(RDD* p_driver, FramebufferCache* p_cache)
{
	DEV_ASSERT(p_driver != nullptr);

	if (p_cache == nullptr) {
		return;
	}

	for (KeyValue<uint64_t, FramebufferStorage>& E : std::get<4>(*p_cache)) {
		p_driver->framebuffer_free(E.value.first);
		p_driver->render_pass_free(E.value.second);
	}

	memdelete(p_cache);
}

void RenderingDeviceGraph::_add_texture_barrier_to_command(RDD::TextureID p_texture_id,
	uint32_t p_src_access, uint32_t p_dst_access, ResourceUsage p_prev_usage,
	ResourceUsage p_next_usage, RDD::TextureSubresourceRange p_subresources,
	LocalVector<RDD::TextureBarrier>& r_barrier_vector, int32_t& r_barrier_index,
	int32_t& r_barrier_count)
{
	if (!driver_honors_barriers) {
		return;
	}

	if (r_barrier_index < 0) {
		r_barrier_index = r_barrier_vector.size();
	}

	RDD::TextureBarrier texture_barrier;
	texture_barrier.texture = p_texture_id;
	texture_barrier.src_access = p_src_access;
	texture_barrier.dst_access = p_dst_access;
	texture_barrier.prev_layout = _usage_to_image_layout(p_prev_usage);
	texture_barrier.next_layout = _usage_to_image_layout(p_next_usage);
	texture_barrier.subresources = p_subresources;
	r_barrier_vector.push_back(texture_barrier);
	r_barrier_count++;
}

#if USE_BUFFER_BARRIERS
void RenderingDeviceGraph::_add_buffer_barrier_to_command(RDD::BufferID p_buffer_id,
	uint32_t p_src_access, uint32_t p_dst_access, int32_t& r_barrier_index,
	int32_t& r_barrier_count)
{
	if (!driver_honors_barriers) {
		return;
	}

	if (r_barrier_index < 0) {
		r_barrier_index = command_buffer_barriers.size();
	}

	RDD::BufferBarrier buffer_barrier;
	buffer_barrier.buffer = p_buffer_id;
	buffer_barrier.src_access = p_src_access;
	buffer_barrier.dst_access = p_dst_access;
	buffer_barrier.offset = 0;
	buffer_barrier.size = RDD::BUFFER_WHOLE_SIZE;
	command_buffer_barriers.push_back(buffer_barrier);
	r_barrier_count++;
}
#endif

void RenderingDeviceGraph::_add_command_to_graph(ResourceTracker** p_resource_trackers,
	ResourceUsage* p_resource_usages, uint32_t p_resource_count, int32_t p_command_index,
	RecordedCommand* r_command)
{
	// Assign the next stages derived from the stages the command requires first.
	r_command->next_stages = r_command->self_stages;

	if (command_label_index >= 0) {
		// If a label is active, tag the command with the label.
		r_command->label_index = command_label_index;
	}

	if (r_command->type == RecordedCommand::TYPE_CAPTURE_TIMESTAMP) {
		// All previous commands starting from the previous timestamp should be adjacent to this
		// command.
		int32_t start_command_index = uint32_t(MAX(command_timestamp_index, 0));
		for (int32_t i = start_command_index; i < p_command_index; i++) {
			_add_adjacent_command(i, p_command_index, r_command);
		}

		// Make this command the new active timestamp command.
		command_timestamp_index = p_command_index;
	}
	else if (command_timestamp_index >= 0) {
		// Timestamp command should be adjacent to this command.
		_add_adjacent_command(command_timestamp_index, p_command_index, r_command);
	}

	if (command_synchronization_pending) {
		// All previous commands should be adjacent to this command.
		int32_t start_command_index = uint32_t(MAX(command_synchronization_index, 0));
		for (int32_t i = start_command_index; i < p_command_index; i++) {
			_add_adjacent_command(i, p_command_index, r_command);
		}

		command_synchronization_index = p_command_index;
		command_synchronization_pending = false;
	}
	else if (command_synchronization_index >= 0) {
		// Synchronization command should be adjacent to this command.
		_add_adjacent_command(command_synchronization_index, p_command_index, r_command);
	}

	for (uint32_t i = 0; i < p_resource_count; i++) {
		ResourceTracker* resource_tracker = p_resource_trackers[i];
		DEV_ASSERT(resource_tracker != nullptr);

		resource_tracker->reset_if_outdated(tracking_frame);

		resource_tracker->command_index = p_command_index;
		resource_tracker->usage_index = i;
	}

	for (uint32_t i = 0; i < p_resource_count; i++) {
		ResourceTracker* resource_tracker = p_resource_trackers[i];

		const RDD::TextureSubresourceRange& subresources = resource_tracker->texture_subresources;
		const Rect2i resource_tracker_rect(subresources.base_mipmap, subresources.base_layer,
			subresources.mipmap_count, subresources.layer_count);
		Rect2i search_tracker_rect = resource_tracker_rect;

		ResourceUsage new_resource_usage = p_resource_usages[i];
		bool write_usage = _is_write_usage(new_resource_usage);
		uint32_t new_usage_access = _usage_to_access_bits(new_resource_usage);
		bool is_resource_a_slice = resource_tracker->parent != nullptr;
		if (is_resource_a_slice) {
			// This resource depends on a parent resource.
			resource_tracker->parent->reset_if_outdated(tracking_frame);

			// Quit early if the parent is already in this command.
			if (resource_tracker->parent->command_index == p_command_index) {
				DEV_ASSERT(resource_tracker->parent->usage_index != UINT32_MAX);

				ERR_FAIL_COND_MSG(
					p_resource_usages[resource_tracker->parent->usage_index] != new_resource_usage,
					"Using a full texture and its slices at the same time with different usages is "
					"not allowed.");

				continue;
			}

			if (resource_tracker->texture_slice_command_index != p_command_index) {
				// Indicate this slice has been used by this command.
				resource_tracker->texture_slice_command_index = p_command_index;
			}

			if (resource_tracker->parent->usage == RESOURCE_USAGE_NONE) {
				if (resource_tracker->parent->texture_driver_id.id != 0) {
					// If the resource is a texture, we transition it entirely to the layout
					// determined by the first slice that uses it.
					_add_texture_barrier_to_command(resource_tracker->parent->texture_driver_id, 0,
						new_usage_access, RDG::RESOURCE_USAGE_NONE, new_resource_usage,
						resource_tracker->parent->texture_subresources,
						command_normalization_barriers, r_command->normalization_barrier_index,
						r_command->normalization_barrier_count);
				}

				// If the parent hasn't been used yet, we assign the usage of the slice to the
				// entire resource.
				resource_tracker->parent->usage = new_resource_usage;

				// Also assign the usage to the slice and consider it a write operation. Consider
				// the parent's current usage access as its own.
				resource_tracker->usage = new_resource_usage;
				resource_tracker->usage_access = resource_tracker->parent->usage_access;
				write_usage = true;

				// Indicate the area that should be tracked is the entire resource.
				const RDD::TextureSubresourceRange& parent_subresources =
					resource_tracker->parent->texture_subresources;
				search_tracker_rect =
					Rect2i(parent_subresources.base_mipmap, parent_subresources.base_layer,
						parent_subresources.mipmap_count, parent_subresources.layer_count);
			}
			else if (resource_tracker->in_parent_dirty_list) {
				if (resource_tracker->parent->usage == new_resource_usage) {
					// The slice will be transitioned to the resource of the parent and can be
					// deleted from the dirty list.
					ResourceTracker* previous_tracker = nullptr;
					ResourceTracker* current_tracker = resource_tracker->parent->dirty_shared_list;
					bool initialized_dirty_rect = false;
					while (current_tracker != nullptr) {
						current_tracker->reset_if_outdated(tracking_frame);

						if (current_tracker == resource_tracker) {
							current_tracker->in_parent_dirty_list = false;

							if (previous_tracker != nullptr) {
								previous_tracker->next_shared = current_tracker->next_shared;
							}
							else {
								resource_tracker->parent->dirty_shared_list =
									current_tracker->next_shared;
							}

							current_tracker = current_tracker->next_shared;
						}
						else {
							if (initialized_dirty_rect) {
								resource_tracker->parent->texture_slice_or_dirty_rect =
									resource_tracker->parent->texture_slice_or_dirty_rect.merge(
										current_tracker->texture_slice_or_dirty_rect);
							}
							else {
								resource_tracker->parent->texture_slice_or_dirty_rect =
									current_tracker->texture_slice_or_dirty_rect;
								initialized_dirty_rect = true;
							}

							previous_tracker = current_tracker;
							current_tracker = current_tracker->next_shared;
						}
					}
				}
			}
			else {
				if (resource_tracker->parent->dirty_shared_list != nullptr &&
					resource_tracker->parent->texture_slice_or_dirty_rect.intersects(
						resource_tracker->texture_slice_or_dirty_rect)) {
					// There's an intersection with the current dirty area of the parent and the
					// slice. We must verify if the intersection is against a slice that was used in
					// this command or not. Any slice we can find that wasn't used by this command
					// must be reverted to the layout of the parent.
					ResourceTracker* previous_tracker = nullptr;
					ResourceTracker* current_tracker = resource_tracker->parent->dirty_shared_list;
					bool initialized_dirty_rect = false;
					while (current_tracker != nullptr) {
						current_tracker->reset_if_outdated(tracking_frame);

						if (current_tracker->texture_slice_or_dirty_rect.intersects(
								resource_tracker->texture_slice_or_dirty_rect)) {
							if (current_tracker->command_frame == tracking_frame &&
								current_tracker->texture_slice_command_index == p_command_index) {
								ERR_FAIL_MSG(
									"Texture slices that overlap can't be used in the same "
									"command.");
							}
							else {
								// Delete the slice from the dirty list and revert it to the usage
								// of the parent.
								if (current_tracker->texture_driver_id.id != 0) {
									_add_texture_barrier_to_command(
										current_tracker->texture_driver_id,
										current_tracker->usage_access, new_usage_access,
										current_tracker->usage, resource_tracker->parent->usage,
										current_tracker->texture_subresources,
										command_normalization_barriers,
										r_command->normalization_barrier_index,
										r_command->normalization_barrier_count);

									// Merge the area of the slice with the current tracking area of
									// the command and indicate it's a write usage as well.
									search_tracker_rect = search_tracker_rect.merge(
										current_tracker->texture_slice_or_dirty_rect);
									write_usage = true;
								}

								current_tracker->in_parent_dirty_list = false;

								if (previous_tracker != nullptr) {
									previous_tracker->next_shared = current_tracker->next_shared;
								}
								else {
									resource_tracker->parent->dirty_shared_list =
										current_tracker->next_shared;
								}

								current_tracker = current_tracker->next_shared;
							}
						}
						else {
							// Recalculate the dirty rect of the parent so the deleted slices are
							// excluded.
							if (initialized_dirty_rect) {
								resource_tracker->parent->texture_slice_or_dirty_rect =
									resource_tracker->parent->texture_slice_or_dirty_rect.merge(
										current_tracker->texture_slice_or_dirty_rect);
							}
							else {
								resource_tracker->parent->texture_slice_or_dirty_rect =
									current_tracker->texture_slice_or_dirty_rect;
								initialized_dirty_rect = true;
							}

							previous_tracker = current_tracker;
							current_tracker = current_tracker->next_shared;
						}
					}
				}

				// If it wasn't in the list, assume the usage is the same as the parent. Consider
				// the parent's current usage access as its own.
				resource_tracker->usage = resource_tracker->parent->usage;
				resource_tracker->usage_access = resource_tracker->parent->usage_access;

				if (resource_tracker->usage != new_resource_usage) {
					// Insert to the dirty list if the requested usage is different.
					resource_tracker->next_shared = resource_tracker->parent->dirty_shared_list;
					resource_tracker->parent->dirty_shared_list = resource_tracker;
					resource_tracker->in_parent_dirty_list = true;
					if (resource_tracker->parent->dirty_shared_list != nullptr) {
						resource_tracker->parent->texture_slice_or_dirty_rect =
							resource_tracker->parent->texture_slice_or_dirty_rect.merge(
								resource_tracker->texture_slice_or_dirty_rect);
					}
					else {
						resource_tracker->parent->texture_slice_or_dirty_rect =
							resource_tracker->texture_slice_or_dirty_rect;
					}
				}
			}
		}
		else {
			ResourceTracker* current_tracker = resource_tracker->dirty_shared_list;
			if (current_tracker != nullptr) {
				// Consider the usage as write if we must transition any of the slices.
				write_usage = true;
			}

			while (current_tracker != nullptr) {
				current_tracker->reset_if_outdated(tracking_frame);

				if (current_tracker->texture_driver_id.id != 0) {
					// Transition all slices to the layout of the parent resource.
					_add_texture_barrier_to_command(current_tracker->texture_driver_id,
						current_tracker->usage_access, new_usage_access, current_tracker->usage,
						resource_tracker->usage, current_tracker->texture_subresources,
						command_normalization_barriers, r_command->normalization_barrier_index,
						r_command->normalization_barrier_count);
				}

				current_tracker->in_parent_dirty_list = false;
				current_tracker = current_tracker->next_shared;
			}

			resource_tracker->dirty_shared_list = nullptr;
		}

		// Use the resource's parent tracker directly for all search operations.
		bool resource_has_parent = resource_tracker->parent != nullptr;
		ResourceTracker* search_tracker =
			resource_has_parent ? resource_tracker->parent : resource_tracker;
		bool different_usage = resource_tracker->usage != new_resource_usage;
		bool write_usage_after_write =
			(write_usage && search_tracker->write_command_or_list_index >= 0);
		if (different_usage || write_usage_after_write) {
			// A barrier must be pushed if the usage is different or it's a write usage and there
			// was already a command that wrote to this resource previously.
			if (resource_tracker->texture_driver_id.id != 0) {
				if (resource_tracker->usage_access == 0) {
					resource_tracker->usage_access = RDD::BARRIER_ACCESS_MEMORY_WRITE_BIT;
				}

				_add_texture_barrier_to_command(resource_tracker->texture_driver_id,
					resource_tracker->usage_access, new_usage_access, resource_tracker->usage,
					new_resource_usage, resource_tracker->texture_subresources,
					command_transition_barriers, r_command->transition_barrier_index,
					r_command->transition_barrier_count);
			}
			else if (resource_tracker->buffer_driver_id.id != 0) {
#if USE_BUFFER_BARRIERS
				_add_buffer_barrier_to_command(resource_tracker->buffer_driver_id,
					resource_tracker->usage_access, new_usage_access,
					r_command->buffer_barrier_index, r_command->buffer_barrier_count);
#endif
				// Memory barriers are pushed regardless of buffer barriers being used or not.
				r_command->memory_barrier.first =
					r_command->memory_barrier.first | resource_tracker->usage_access;
				r_command->memory_barrier.second =
					r_command->memory_barrier.second | new_usage_access;
			}
			else if (resource_tracker->acceleration_structure_driver_id.id != 0) {
				// Make sure the acceleration structure has been built before accessing it from
				// raytracing shaders.
				r_command->memory_barrier.first =
					r_command->memory_barrier.first | resource_tracker->usage_access;
				r_command->memory_barrier.second =
					r_command->memory_barrier.second | new_usage_access;
			}
			else {
				DEV_ASSERT(
					false && "Resource tracker does not contain a valid buffer or texture ID.");
			}
		}

		// Always update the access of the tracker according to the latest usage.
		resource_tracker->usage_access = new_usage_access;

		// Always accumulate the stages of the tracker with the commands that use it.
		search_tracker->current_frame_stages =
			search_tracker->current_frame_stages | r_command->self_stages;

		if (search_tracker->previous_frame_stages != 0) {
			// Add to the command the stages the tracker was used on in the previous frame.
			r_command->previous_stages =
				r_command->previous_stages | search_tracker->previous_frame_stages;
			search_tracker->previous_frame_stages = 0;
		}

		if (different_usage) {
			// Even if the usage of the resource isn't a write usage explicitly, a different usage
			// implies a transition and it should therefore be considered a write.
			write_usage = write_usage || (resource_tracker->texture_driver_id.id != 0) ||
						  driver_buffers_require_transitions;
			resource_tracker->usage = new_resource_usage;
		}

		bool write_usage_has_partial_coverage =
			!different_usage && _check_command_partial_coverage(resource_tracker, p_command_index);
		if (search_tracker->write_command_or_list_index >= 0) {
			if (search_tracker->write_command_list_enabled) {
				// Make this command adjacent to any commands that wrote to this resource and
				// intersect with the slice if it applies.
				int32_t previous_write_list_index = -1;
				int32_t write_list_index = search_tracker->write_command_or_list_index;
				while (write_list_index >= 0) {
					const RecordedSliceListNode& write_list_node =
						write_slice_list_nodes[write_list_index];
					if (!resource_has_parent ||
						search_tracker_rect.intersects(write_list_node.second.first)) {
						if (write_list_node.first.first == p_command_index) {
							ERR_FAIL_COND_MSG(
								!resource_has_parent, "Command can't have itself as a dependency.");
						}
						else if (!write_list_node.second.second ||
								   _check_command_intersection(resource_tracker,
									   write_list_node.first.first, p_command_index)) {
							_check_discardable_attachment_dependency(
								search_tracker, write_list_node.first.first, p_command_index);

							// Command is dependent on this command. Add this command to the
							// adjacency list of the write command.
							_add_adjacent_command(
								write_list_node.first.first, p_command_index, r_command);

							if (resource_has_parent && write_usage &&
								search_tracker_rect.encloses(write_list_node.second.first) &&
								!write_usage_has_partial_coverage) {
								// Eliminate redundant writes from the list.
								if (previous_write_list_index >= 0) {
									RecordedSliceListNode& previous_list_node =
										write_slice_list_nodes[previous_write_list_index];
									previous_list_node.first.second =
										write_list_node.first.second;
								}
								else {
									search_tracker->write_command_or_list_index =
										write_list_node.first.second;
								}

								write_list_index = write_list_node.first.second;
								continue;
							}
						}
					}

					previous_write_list_index = write_list_index;
					write_list_index = write_list_node.first.second;
				}
			}
			else {
				// The index is just the latest command index that wrote to the resource.
				if (search_tracker->write_command_or_list_index == p_command_index) {
					ERR_FAIL_MSG("Command can't have itself as a dependency.");
				}
				else {
					_check_discardable_attachment_dependency(search_tracker,
						search_tracker->write_command_or_list_index, p_command_index);
					_add_adjacent_command(
						search_tracker->write_command_or_list_index, p_command_index, r_command);
				}
			}
		}

		if (write_usage) {
			bool use_write_list = resource_has_parent || write_usage_has_partial_coverage;
			if (use_write_list) {
				if (!search_tracker->write_command_list_enabled &&
					search_tracker->write_command_or_list_index >= 0) {
					const RDD::TextureSubresourceRange& tracker_subresources =
						search_tracker->texture_subresources;
					Rect2i tracker_rect(tracker_subresources.base_mipmap,
						tracker_subresources.base_layer, tracker_subresources.mipmap_count,
						tracker_subresources.layer_count);
					search_tracker->write_command_or_list_index = _add_to_write_list(
						search_tracker->write_command_or_list_index, tracker_rect, -1, false);
				}

				search_tracker->write_command_or_list_index = _add_to_write_list(p_command_index,
					search_tracker_rect, search_tracker->write_command_or_list_index,
					write_usage_has_partial_coverage);
				search_tracker->write_command_list_enabled = true;
			}
			else {
				search_tracker->write_command_or_list_index = p_command_index;
				search_tracker->write_command_list_enabled = false;
			}

			// We add this command to the adjacency list of all commands that were reading from the
			// entire resource.
			int32_t read_full_command_list_index = search_tracker->read_full_command_list_index;
			while (read_full_command_list_index >= 0) {
				int32_t read_full_command_index =
					command_list_nodes[read_full_command_list_index].first;
				int32_t read_full_next_index =
					command_list_nodes[read_full_command_list_index].second;
				if (read_full_command_index == p_command_index) {
					if (!resource_has_parent) {
						ERR_FAIL_MSG("Command can't have itself as a dependency.");
					}
				}
				else {
					_add_adjacent_command(read_full_command_index, p_command_index, r_command);
				}

				read_full_command_list_index = read_full_next_index;
			}

			if (!use_write_list) {
				search_tracker->read_full_command_list_index = -1;
			}

			// We add this command to the adjacency list of all commands that were reading from
			// resource slices.
			int32_t previous_slice_command_list_index = -1;
			int32_t read_slice_command_list_index = search_tracker->read_slice_command_list_index;
			while (read_slice_command_list_index >= 0) {
				const RecordedSliceListNode& read_list_node =
					read_slice_list_nodes[read_slice_command_list_index];
				if (!use_write_list || search_tracker_rect.encloses(read_list_node.second.first)) {
					if (previous_slice_command_list_index >= 0) {
						read_slice_list_nodes[previous_slice_command_list_index].first.second =
							read_list_node.first.second;
					}
					else {
						DEV_ASSERT(search_tracker->read_slice_command_list_index ==
								   read_slice_command_list_index);
						search_tracker->read_slice_command_list_index =
							read_list_node.first.second;
					}

					read_slice_command_list_index = read_list_node.first.second;
				}
				else {
					previous_slice_command_list_index = read_slice_command_list_index;
					read_slice_command_list_index = read_list_node.first.second;
				}

				if (!resource_has_parent ||
					search_tracker_rect.intersects(read_list_node.second.first)) {
					_add_adjacent_command(read_list_node.first.first, p_command_index, r_command);
				}
			}
		}
		else if (resource_has_parent) {
			search_tracker->read_slice_command_list_index = _add_to_slice_read_list(p_command_index,
				resource_tracker_rect, search_tracker->read_slice_command_list_index);
		}
		else {
			search_tracker->read_full_command_list_index =
				_add_to_command_list(p_command_index, search_tracker->read_full_command_list_index);
		}
	}
}

void RenderingDeviceGraph::_group_barriers_for_render_commands(
	RDD::CommandBufferID p_command_buffer, const RecordedCommandSort* p_sorted_commands,
	uint32_t p_sorted_commands_count, bool p_full_memory_barrier)
{
	if (!driver_honors_barriers) {
		return;
	}

	_clear_barrier_group();
	barrier_group_src_stages = RDD::PIPELINE_STAGE_TOP_OF_PIPE_BIT;
	barrier_group_dst_stages = RDD::PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;

	for (uint32_t i = 0; i < p_sorted_commands_count; i++) {
		const uint32_t command_index = std::get<2>(p_sorted_commands[i]);
		const uint32_t command_data_offset = command_data_offsets[command_index];
		const RecordedCommand* command =
			reinterpret_cast<RecordedCommand*>(&command_data[command_data_offset]);

#if PRINT_COMMAND_RECORDING
		print_line(vformat("Grouping barriers for #%d", command_index));
#endif

		// Merge command's stage bits with the barrier group.
		barrier_group_src_stages = barrier_group_src_stages | command->previous_stages;
		barrier_group_dst_stages = barrier_group_dst_stages | command->next_stages;

		// Merge command's memory barrier bits with the barrier group.
		barrier_group_memory_barrier.first =
			barrier_group_memory_barrier.first | command->memory_barrier.first;
		barrier_group_memory_barrier.second =
			barrier_group_memory_barrier.second | command->memory_barrier.second;

		// Gather texture barriers.
		for (int32_t j = 0; j < command->normalization_barrier_count; j++) {
			const RDD::TextureBarrier& recorded_barrier =
				command_normalization_barriers[command->normalization_barrier_index + j];
			barrier_group_normalization_barriers.push_back(recorded_barrier);
#if PRINT_COMMAND_RECORDING
			print_line(vformat(
				"Normalization Barrier #%d", barrier_group_normalization_barriers.size() - 1));
#endif
		}

		for (int32_t j = 0; j < command->transition_barrier_count; j++) {
			const RDD::TextureBarrier& recorded_barrier =
				command_transition_barriers[command->transition_barrier_index + j];
			barrier_group_transition_barriers.push_back(recorded_barrier);
#if PRINT_COMMAND_RECORDING
			print_line(
				vformat("Transition Barrier #%d", barrier_group_transition_barriers.size() - 1));
#endif
		}

#if USE_BUFFER_BARRIERS
		// Gather buffer barriers.
		for (int32_t j = 0; j < command->buffer_barrier_count; j++) {
			const RDD::BufferBarrier& recorded_barrier =
				command_buffer_barriers[command->buffer_barrier_index + j];
			barrier_group_buffer_barriers.push_back(recorded_barrier);
		}
#endif

	}

	if (p_full_memory_barrier) {
		barrier_group_src_stages = RDD::PIPELINE_STAGE_ALL_COMMANDS_BIT;
		barrier_group_dst_stages = RDD::PIPELINE_STAGE_ALL_COMMANDS_BIT;
		barrier_group_memory_barrier.first =
			RDD::BARRIER_ACCESS_MEMORY_READ_BIT | RDD::BARRIER_ACCESS_MEMORY_WRITE_BIT;
		barrier_group_memory_barrier.second =
			RDD::BARRIER_ACCESS_MEMORY_READ_BIT | RDD::BARRIER_ACCESS_MEMORY_WRITE_BIT;
	}

	const bool is_memory_barrier_empty = (barrier_group_memory_barrier.first == 0) &&
										 (barrier_group_memory_barrier.second == 0);
	const bool are_texture_barriers_empty = barrier_group_normalization_barriers.is_empty() &&
											barrier_group_transition_barriers.is_empty();
#if USE_BUFFER_BARRIERS
	const bool are_buffer_barriers_empty = barrier_group_buffer_barriers.is_empty();
#else
	const bool are_buffer_barriers_empty = true;
#endif
	if (is_memory_barrier_empty && are_texture_barriers_empty && are_buffer_barriers_empty) {
		// Commands don't require synchronization.
		return;
	}

	const VectorView<RDD::MemoryAccessBarrier> memory_barriers =
		!is_memory_barrier_empty ? barrier_group_memory_barrier
								 : VectorView<RDD::MemoryAccessBarrier>();
	const VectorView<RDD::TextureBarrier> texture_barriers =
		barrier_group_normalization_barriers.is_empty() ? barrier_group_transition_barriers
														: barrier_group_normalization_barriers;
#if USE_BUFFER_BARRIERS
	const VectorView<RDD::BufferBarrier> buffer_barriers = !are_buffer_barriers_empty
															   ? barrier_group_buffer_barriers
															   : VectorView<RDD::BufferBarrier>();
#else
	const VectorView<RDD::BufferBarrier> buffer_barriers = VectorView<RDD::BufferBarrier>();
#endif
	driver->command_pipeline_barrier(p_command_buffer, barrier_group_src_stages,
		barrier_group_dst_stages, memory_barriers, buffer_barriers, texture_barriers);

	bool separate_texture_barriers = !barrier_group_normalization_barriers.is_empty() &&
									 !barrier_group_transition_barriers.is_empty();
	if (separate_texture_barriers) {
		driver->command_pipeline_barrier(p_command_buffer, barrier_group_src_stages,
			barrier_group_dst_stages, VectorView<RDD::MemoryAccessBarrier>(),
			VectorView<RDD::BufferBarrier>(), barrier_group_transition_barriers);
	}
}

void RenderingDeviceGraph::_wait_for_secondary_command_buffer_tasks() {}

void RenderingDeviceGraph::initialize(RDD* p_driver,
	RenderPassCreationFunction p_render_pass_creation_function, uint32_t p_frame_count,
	RDD::CommandQueueFamilyID p_secondary_command_queue_family,
	uint32_t p_secondary_command_buffers_per_frame)
{
	driver = p_driver;
	driver_workarounds = p_driver->get_driver_workarounds();
	render_pass_creation_function = p_render_pass_creation_function;
	tracking_frame = 0;

	frames.resize(p_frame_count);

	if (p_secondary_command_buffers_per_frame > 0) {
		for (uint32_t i = 0; i < p_frame_count; i++) {
			frames[i].first.resize(p_secondary_command_buffers_per_frame);
			frames[i].second = 0;

			for (uint32_t j = 0; j < p_secondary_command_buffers_per_frame; j++) {
				frames[i].first[j].second.first.second = driver->command_pool_create(
					p_secondary_command_queue_family, RDD::COMMAND_BUFFER_TYPE_SECONDARY);
				frames[i].first[j].second.first.first =
					driver->command_buffer_create(
						frames[i].first[j].second.first.second);
			}
		}
	}

	driver_honors_barriers = driver->api_trait_get(RDD::API_TRAIT_HONORS_PIPELINE_BARRIERS);
	driver_clears_with_copy_engine = driver->api_trait_get(RDD::API_TRAIT_CLEARS_WITH_COPY_ENGINE);
	driver_buffers_require_transitions =
		driver->api_trait_get(RDD::API_TRAIT_BUFFERS_REQUIRE_TRANSITIONS);
}

#include "servers/display/display_server.h"

#define HAS_WARNING(flag) (warning_flags & flag)

SafeNumeric<int> ShaderLanguage::instance_counter;

String ShaderLanguage::get_operator_text(Operator p_op)
{
	static const char* op_names[OP_MAX] = {"==", "!=", "<", "<=", ">", ">=", "&&", "||", "!", "-",
		"+", "-", "*", "/", "%", "<<", ">>", "=",
		"+=", "-=", "*=", "/=", "%=", "<<=", ">>=", "&=", "|=", "^=", "&", "|", "^", "~", "++",
		"--", "?", ":", "++", "--", "()", "construct", "index", "empty"};

	return op_names[p_op];
}

const char* ShaderLanguage::token_names[TK_MAX] = {
	"EMPTY",
	"IDENTIFIER",
	"TRUE",
	"FALSE",
	"FLOAT_CONSTANT",
	"INT_CONSTANT",
	"UINT_CONSTANT",
	"STRING_CONSTANT",
	"TYPE_VOID",
	"TYPE_BOOL",
	"TYPE_BVEC2",
	"TYPE_BVEC3",
	"TYPE_BVEC4",
	"TYPE_INT",
	"TYPE_IVEC2",
	"TYPE_IVEC3",
	"TYPE_IVEC4",
	"TYPE_UINT",
	"TYPE_UVEC2",
	"TYPE_UVEC3",
	"TYPE_UVEC4",
	"TYPE_FLOAT",
	"TYPE_VEC2",
	"TYPE_VEC3",
	"TYPE_VEC4",
	"TYPE_MAT2",
	"TYPE_MAT3",
	"TYPE_MAT4",
	"TYPE_SAMPLER2D",
	"TYPE_ISAMPLER2D",
	"TYPE_USAMPLER2D",
	"TYPE_SAMPLER2DARRAY",
	"TYPE_ISAMPLER2DARRAY",
	"TYPE_USAMPLER2DARRAY",
	"TYPE_SAMPLER3D",
	"TYPE_ISAMPLER3D",
	"TYPE_USAMPLER3D",
	"TYPE_SAMPLERCUBE",
	"TYPE_SAMPLERCUBEARRAY",
	"TYPE_SAMPLEREXT",
	"INTERPOLATION_FLAT",
	"INTERPOLATION_SMOOTH",
	"CONST",
	"STRUCT",
	"PRECISION_LOW",
	"PRECISION_MID",
	"PRECISION_HIGH",
	"OP_EQUAL",
	"OP_NOT_EQUAL",
	"OP_LESS",
	"OP_LESS_EQUAL",
	"OP_GREATER",
	"OP_GREATER_EQUAL",
	"OP_AND",
	"OP_OR",
	"OP_NOT",
	"OP_ADD",
	"OP_SUB",
	"OP_MUL",
	"OP_DIV",
	"OP_MOD",
	"OP_SHIFT_LEFT",
	"OP_SHIFT_RIGHT",
	"OP_ASSIGN",
	"OP_ASSIGN_ADD",
	"OP_ASSIGN_SUB",
	"OP_ASSIGN_MUL",
	"OP_ASSIGN_DIV",
	"OP_ASSIGN_MOD",
	"OP_ASSIGN_SHIFT_LEFT",
	"OP_ASSIGN_SHIFT_RIGHT",
	"OP_ASSIGN_BIT_AND",
	"OP_ASSIGN_BIT_OR",
	"OP_ASSIGN_BIT_XOR",
	"OP_BIT_AND",
	"OP_BIT_OR",
	"OP_BIT_XOR",
	"OP_BIT_INVERT",
	"OP_INCREMENT",
	"OP_DECREMENT",
	"CF_IF",
	"CF_ELSE",
	"CF_FOR",
	"CF_WHILE",
	"CF_DO",
	"CF_SWITCH",
	"CF_CASE",
	"CF_DEFAULT",
	"CF_BREAK",
	"CF_CONTINUE",
	"CF_RETURN",
	"CF_DISCARD",
	"BRACKET_OPEN",
	"BRACKET_CLOSE",
	"CURLY_BRACKET_OPEN",
	"CURLY_BRACKET_CLOSE",
	"PARENTHESIS_OPEN",
	"PARENTHESIS_CLOSE",
	"QUESTION",
	"COMMA",
	"COLON",
	"SEMICOLON",
	"PERIOD",
	"UNIFORM",
	"UNIFORM_GROUP",
	"INSTANCE",
	"GLOBAL",
	"VARYING",
	"ARG_IN",
	"ARG_OUT",
	"ARG_INOUT",
	"RENDER_MODE",
	"HINT_DEFAULT_WHITE_TEXTURE",
	"HINT_DEFAULT_BLACK_TEXTURE",
	"HINT_DEFAULT_TRANSPARENT_TEXTURE",
	"HINT_NORMAL_TEXTURE",
	"HINT_ROUGHNESS_NORMAL_TEXTURE",
	"HINT_ROUGHNESS_R",
	"HINT_ROUGHNESS_G",
	"HINT_ROUGHNESS_B",
	"HINT_ROUGHNESS_A",
	"HINT_ROUGHNESS_GRAY",
	"HINT_ANISOTROPY_TEXTURE",
	"HINT_SOURCE_COLOR",
	"HINT_COLOR_CONVERSION_DISABLED",
	"HINT_RANGE",
	"HINT_ENUM",
	"HINT_INSTANCE_INDEX",
	"HINT_SCREEN_TEXTURE",
	"HINT_NORMAL_ROUGHNESS_TEXTURE",
	"HINT_DEPTH_TEXTURE",
	"HINT_BLIT_SOURCE0",
	"HINT_BLIT_SOURCE1",
	"HINT_BLIT_SOURCE2",
	"HINT_BLIT_SOURCE3",
	"FILTER_NEAREST",
	"FILTER_LINEAR",
	"FILTER_NEAREST_MIPMAP",
	"FILTER_LINEAR_MIPMAP",
	"FILTER_NEAREST_MIPMAP_ANISOTROPIC",
	"FILTER_LINEAR_MIPMAP_ANISOTROPIC",
	"REPEAT_ENABLE",
	"REPEAT_DISABLE",
	"SHADER_TYPE",
	"CURSOR",
	"ERROR",
	"EOF",
};

String ShaderLanguage::get_token_text(Token p_token)
{
	String name = token_names[p_token.type];
	if (p_token.is_integer_constant() || p_token.type == TK_FLOAT_CONSTANT) {
		name += "(" + rtos(p_token.constant) + ")";
	}
	else if (p_token.type == TK_IDENTIFIER) {
		name += "(" + String(p_token.text) + ")";
	}
	else if (p_token.type == TK_ERROR) {
		name += "(" + String(p_token.text) + ")";
	}

	return name;
}

ShaderLanguage::Token ShaderLanguage::_make_token(TokenType p_type, const String& p_text)
{
	Token tk;
	tk.type = p_type;
	tk.text = p_text;
	tk.line = tk_line;
	if (tk.type == TK_ERROR) {
		_set_error(p_text);
	}
	return tk;
}

enum ContextFlag : uint32_t
{
	CF_UNSPECIFIED = 0U,
	CF_BLOCK = 1U,						// "void test() { <x> }"
	CF_FUNC_DECL_PARAM_SPEC = 2U,		// "void test(<x> int param) {}"
	CF_FUNC_DECL_PARAM_TYPE = 4U,		// "void test(<x> param) {}"
	CF_IF_DECL = 8U,					// "if(<x>) {}"
	CF_BOOLEAN = 16U,					// "bool t = <x>;"
	CF_GLOBAL_SPACE = 32U,				// "struct", "const", "void" etc.
	CF_DATATYPE = 64U,					// "<x> value;"
	CF_UNIFORM_TYPE = 128U,				// "uniform <x> myUniform;"
	CF_VARYING_TYPE = 256U,				// "varying <x> myVarying;"
	CF_PRECISION_MODIFIER = 512U,		// "<x> vec4 a = vec4(0.0, 1.0, 2.0, 3.0);"
	CF_INTERPOLATION_QUALIFIER = 1024U, // "varying <x> vec3 myColor;"
	CF_UNIFORM_KEYWORD = 2048U,			// "uniform"
	CF_CONST_KEYWORD = 4096U,			// "const"
	CF_UNIFORM_QUALIFIER = 8192U,		// "<x> uniform float t;"
	CF_SHADER_TYPE = 16384U,			// "shader_type"
};

const uint32_t KCF_DATATYPE =
	CF_BLOCK | CF_GLOBAL_SPACE | CF_DATATYPE | CF_FUNC_DECL_PARAM_TYPE | CF_UNIFORM_TYPE;
const uint32_t KCF_SAMPLER_DATATYPE = CF_FUNC_DECL_PARAM_TYPE | CF_UNIFORM_TYPE;

const ShaderLanguage::KeyWord ShaderLanguage::keyword_list[] = {
	{TK_TRUE, "true"},
	{TK_FALSE, "false"},

	// data types

	{TK_TYPE_VOID, "void"}, {TK_TYPE_BOOL, "bool"},
	{TK_TYPE_BVEC2, "bvec2"}, {TK_TYPE_BVEC3, "bvec3"},
	{TK_TYPE_BVEC4, "bvec4"}, {TK_TYPE_INT, "int"},
	{TK_TYPE_IVEC2, "ivec2"}, {TK_TYPE_IVEC3, "ivec3"},
	{TK_TYPE_IVEC4, "ivec4"}, {TK_TYPE_UINT, "uint"},
	{TK_TYPE_UVEC2, "uvec2"}, {TK_TYPE_UVEC3, "uvec3"},
	{TK_TYPE_UVEC4, "uvec4"},
	{TK_TYPE_FLOAT, "float"},
	{TK_TYPE_VEC2, "vec2"},
	{TK_TYPE_VEC3, "vec3"},
	{TK_TYPE_VEC4, "vec4"},
	{TK_TYPE_MAT2, "mat2"},
	{TK_TYPE_MAT3, "mat3"},
	{TK_TYPE_MAT4, "mat4"},
	{TK_TYPE_SAMPLER2D, "sampler2D"},
	{TK_TYPE_ISAMPLER2D, "isampler2D"},
	{TK_TYPE_USAMPLER2D, "usampler2D"},
	{TK_TYPE_SAMPLER2DARRAY, "sampler2DArray"},
	{TK_TYPE_ISAMPLER2DARRAY, "isampler2DArray"},
	{TK_TYPE_USAMPLER2DARRAY, "usampler2DArray"},
	{TK_TYPE_SAMPLER3D, "sampler3D"},
	{TK_TYPE_ISAMPLER3D, "isampler3D"},
	{TK_TYPE_USAMPLER3D, "usampler3D"},
	{TK_TYPE_SAMPLERCUBE, "samplerCube"},
	{TK_TYPE_SAMPLERCUBEARRAY, "samplerCubeArray"},
	{TK_TYPE_SAMPLEREXT, "samplerExternalOES"},

	// interpolation qualifiers

	{TK_INTERPOLATION_FLAT, "flat"},
	{TK_INTERPOLATION_SMOOTH, "smooth"},

	// precision modifiers

	{TK_PRECISION_LOW, "lowp"},
	{TK_PRECISION_MID, "mediump"},
	{TK_PRECISION_HIGH, "highp"},

	// global space keywords

	{TK_UNIFORM, "uniform"},
	{TK_UNIFORM_GROUP, "group_uniforms"},
	{TK_VARYING, "varying"},
	{TK_CONST, "const"},
	{TK_STRUCT, "struct"},
	{TK_SHADER_TYPE, "shader_type"},
	{TK_RENDER_MODE, "render_mode"},
	{TK_STENCIL_MODE, "stencil_mode"},

	// uniform qualifiers

	{TK_INSTANCE, "instance"},
	{TK_GLOBAL, "global"},

	// block keywords

	{TK_CF_IF, "if"}, {TK_CF_ELSE, "else"},
	{TK_CF_FOR, "for"}, {TK_CF_WHILE, "while"},
	{TK_CF_DO, "do"}, {TK_CF_SWITCH, "switch"},
	{TK_CF_CASE, "case"}, {TK_CF_DEFAULT, "default"},
	{TK_CF_BREAK, "break"}, {TK_CF_CONTINUE, "continue"},
	{TK_CF_RETURN, "return"},
	{TK_CF_DISCARD, "discard"},

	// function specifier keywords

	{TK_ARG_IN, "in"},
	{TK_ARG_OUT, "out"},
	{TK_ARG_INOUT, "inout"},

	// hints

	{TK_HINT_SOURCE_COLOR, "source_color"},
	{TK_HINT_COLOR_CONVERSION_DISABLED, "color_conversion_disabled"},
	{TK_HINT_RANGE, "hint_range"},
	{TK_HINT_ENUM, "hint_enum"},
	{TK_HINT_INSTANCE_INDEX, "instance_index"},

	// sampler hints

	{TK_HINT_NORMAL_TEXTURE, "hint_normal"},
	{TK_HINT_DEFAULT_WHITE_TEXTURE, "hint_default_white"},
	{TK_HINT_DEFAULT_BLACK_TEXTURE, "hint_default_black"},
	{TK_HINT_DEFAULT_TRANSPARENT_TEXTURE, "hint_default_transparent"},
	{TK_HINT_ANISOTROPY_TEXTURE, "hint_anisotropy"},
	{TK_HINT_ROUGHNESS_R, "hint_roughness_r"},
	{TK_HINT_ROUGHNESS_G, "hint_roughness_g"},
	{TK_HINT_ROUGHNESS_B, "hint_roughness_b"},
	{TK_HINT_ROUGHNESS_A, "hint_roughness_a"},
	{TK_HINT_ROUGHNESS_NORMAL_TEXTURE, "hint_roughness_normal"},
	{TK_HINT_ROUGHNESS_GRAY, "hint_roughness_gray"},
	{TK_HINT_SCREEN_TEXTURE, "hint_screen_texture"},
	{TK_HINT_NORMAL_ROUGHNESS_TEXTURE, "hint_normal_roughness_texture"},
	{TK_HINT_DEPTH_TEXTURE, "hint_depth_texture"},

	{TK_HINT_BLIT_SOURCE0, "hint_blit_source0"},
	{TK_HINT_BLIT_SOURCE1, "hint_blit_source1"},
	{TK_HINT_BLIT_SOURCE2, "hint_blit_source2"},
	{TK_HINT_BLIT_SOURCE3, "hint_blit_source3"},

	{TK_FILTER_NEAREST, "filter_nearest"},
	{TK_FILTER_LINEAR, "filter_linear"},
	{TK_FILTER_NEAREST_MIPMAP, "filter_nearest_mipmap"},
	{TK_FILTER_LINEAR_MIPMAP, "filter_linear_mipmap"},
	{TK_FILTER_NEAREST_MIPMAP_ANISOTROPIC, "filter_nearest_mipmap_anisotropic"},
	{TK_FILTER_LINEAR_MIPMAP_ANISOTROPIC, "filter_linear_mipmap_anisotropic"},
	{TK_REPEAT_ENABLE, "repeat_enable"},
	{TK_REPEAT_DISABLE, "repeat_disable"},

	{TK_ERROR, nullptr}};

ShaderLanguage::Token ShaderLanguage::_get_token()
{
#define GETCHAR(m_idx) (((char_idx + m_idx) < code.length()) ? code[char_idx + m_idx] : char32_t(0))

	while (true) {
		char_idx++;
		switch (GETCHAR(-1)) {
		case 0:
			return _make_token(TK_EOF);
		case 0xFFFF:
			return _make_token(TK_CURSOR); // for completion
		case '\t':
		case '\r':
		case ' ':
			continue;
		case '\n':
			tk_line++;
			continue;
		case '/': {
			switch (GETCHAR(0)) {
			case '*': { // block comment

				char_idx++;
				while (true) {
					if (GETCHAR(0) == 0) {
						return _make_token(TK_EOF);
					}
					if (GETCHAR(0) == '*' && GETCHAR(1) == '/') {
						char_idx += 2;
						break;
					}
					else if (GETCHAR(0) == '\n') {
						tk_line++;
					}

					char_idx++;
				}

			} break;
			case '/': { // line comment skip

				while (true) {
					if (GETCHAR(0) == '\n') {
						tk_line++;
						char_idx++;
						break;
					}
					if (GETCHAR(0) == 0) {
						return _make_token(TK_EOF);
					}
					char_idx++;
				}

			} break;
			case '=': { // diveq

				char_idx++;
				return _make_token(TK_OP_ASSIGN_DIV);

			} break;
			default:
				return _make_token(TK_OP_DIV);
			}

			continue; // a comment, continue to next token
		} break;
		case '=': {
			if (GETCHAR(0) == '=') {
				char_idx++;
				return _make_token(TK_OP_EQUAL);
			}

			return _make_token(TK_OP_ASSIGN);

		} break;
		case '<': {
			if (GETCHAR(0) == '=') {
				char_idx++;
				return _make_token(TK_OP_LESS_EQUAL);
			}
			else if (GETCHAR(0) == '<') {
				char_idx++;
				if (GETCHAR(0) == '=') {
					char_idx++;
					return _make_token(TK_OP_ASSIGN_SHIFT_LEFT);
				}

				return _make_token(TK_OP_SHIFT_LEFT);
			}

			return _make_token(TK_OP_LESS);

		} break;
		case '>': {
			if (GETCHAR(0) == '=') {
				char_idx++;
				return _make_token(TK_OP_GREATER_EQUAL);
			}
			else if (GETCHAR(0) == '>') {
				char_idx++;
				if (GETCHAR(0) == '=') {
					char_idx++;
					return _make_token(TK_OP_ASSIGN_SHIFT_RIGHT);
				}

				return _make_token(TK_OP_SHIFT_RIGHT);
			}

			return _make_token(TK_OP_GREATER);

		} break;
		case '!': {
			if (GETCHAR(0) == '=') {
				char_idx++;
				return _make_token(TK_OP_NOT_EQUAL);
			}

			return _make_token(TK_OP_NOT);

		} break;
		case '"': {
			String _content = "";
			bool _previous_backslash = false;

			while (true) {
				bool _ended = false;
				char32_t c = GETCHAR(0);
				if (c == 0) {
					return _make_token(TK_ERROR, "EOF reached before string termination.");
				}
				switch (c) {
				case '"': {
					if (_previous_backslash) {
						_content += '"';
						_previous_backslash = false;
					}
					else {
						_ended = true;
					}
					break;
				}
				case '\\': {
					if (_previous_backslash) {
						_content += '\\';
					}
					_previous_backslash = !_previous_backslash;
					break;
				}
				case '\n': {
					return _make_token(TK_ERROR, "Unexpected end of string.");
				}
				default: {
					if (!_previous_backslash) {
						_content += c;
					}
					else {
						return _make_token(
							TK_ERROR, "Only \\\" and \\\\ escape characters supported.");
					}
					break;
				}
				}

				char_idx++;
				if (_ended) {
					break;
				}
			}

			return _make_token(TK_STRING_CONSTANT, _content);
		} break;
		// case '\'' //string - no strings in shader
		case '{':
			return _make_token(TK_CURLY_BRACKET_OPEN);
		case '}':
			return _make_token(TK_CURLY_BRACKET_CLOSE);
		case '[':
			return _make_token(TK_BRACKET_OPEN);
		case ']':
			return _make_token(TK_BRACKET_CLOSE);
		case '(':
			return _make_token(TK_PARENTHESIS_OPEN);
		case ')':
			return _make_token(TK_PARENTHESIS_CLOSE);
		case ',':
			return _make_token(TK_COMMA);
		case ';':
			return _make_token(TK_SEMICOLON);
		case '?':
			return _make_token(TK_QUESTION);
		case ':':
			return _make_token(TK_COLON);
		case '^':
			if (GETCHAR(0) == '=') {
				char_idx++;
				return _make_token(TK_OP_ASSIGN_BIT_XOR);
			}
			return _make_token(TK_OP_BIT_XOR);
		case '~':
			return _make_token(TK_OP_BIT_INVERT);
		case '&': {
			if (GETCHAR(0) == '=') {
				char_idx++;
				return _make_token(TK_OP_ASSIGN_BIT_AND);
			}
			else if (GETCHAR(0) == '&') {
				char_idx++;
				return _make_token(TK_OP_AND);
			}
			return _make_token(TK_OP_BIT_AND);
		} break;
		case '|': {
			if (GETCHAR(0) == '=') {
				char_idx++;
				return _make_token(TK_OP_ASSIGN_BIT_OR);
			}
			else if (GETCHAR(0) == '|') {
				char_idx++;
				return _make_token(TK_OP_OR);
			}
			return _make_token(TK_OP_BIT_OR);

		} break;
		case '*': {
			if (GETCHAR(0) == '=') {
				char_idx++;
				return _make_token(TK_OP_ASSIGN_MUL);
			}
			return _make_token(TK_OP_MUL);
		} break;
		case '+': {
			if (GETCHAR(0) == '=') {
				char_idx++;
				return _make_token(TK_OP_ASSIGN_ADD);
			}
			else if (GETCHAR(0) == '+') {
				char_idx++;
				return _make_token(TK_OP_INCREMENT);
			}

			return _make_token(TK_OP_ADD);
		} break;
		case '-': {
			if (GETCHAR(0) == '=') {
				char_idx++;
				return _make_token(TK_OP_ASSIGN_SUB);
			}
			else if (GETCHAR(0) == '-') {
				char_idx++;
				return _make_token(TK_OP_DECREMENT);
			}

			return _make_token(TK_OP_SUB);
		} break;
		case '%': {
			if (GETCHAR(0) == '=') {
				char_idx++;
				return _make_token(TK_OP_ASSIGN_MOD);
			}

			return _make_token(TK_OP_MOD);
		} break;
		case '@': {
			if (GETCHAR(0) == '@' && GETCHAR(1) == '>') {
				char_idx += 2;

				LocalVector<char32_t> incp;
				while (GETCHAR(0) != '\n') {
					incp.push_back(GETCHAR(0));
					char_idx++;
				}
				incp.push_back(0); // Zero end it.
				String include_path(incp.ptr());
				include_positions.write[include_positions.size() - 1].second = tk_line;

				String marker = ">>" + include_path;
				if (!include_markers_handled.has(marker)) {
					include_markers_handled.insert(marker);

					FilePosition fp(include_path, 0);
					tk_line = 0;
					include_positions.push_back(fp);
				}

			}
			else if (GETCHAR(0) == '@' && GETCHAR(1) == '<') {
				char_idx += 2;

				LocalVector<char32_t> incp;
				while (GETCHAR(0) != '\n') {
					incp.push_back(GETCHAR(0));
					char_idx++;
				}
				incp.push_back(0); // Zero end it.
				String include_path(incp.ptr());

				String marker = "<<" + include_path;
				if (!include_markers_handled.has(marker)) {
					include_markers_handled.insert(marker);

					if (include_positions.size() == 1) {
						return _make_token(
							TK_ERROR, "Invalid include exit hint @@< without matching enter hint.");
					}
					include_positions.resize(include_positions.size() - 1); // Pop back.
				}

				tk_line = include_positions[include_positions.size() - 1].second - 1; // Restore line.

			}
			else {
				return _make_token(TK_ERROR, "Invalid include enter/exit hint token (@@> and @@<)");
			}
		} break;
		default: {
			char_idx--; // go back one, since we have no idea what this is

			if (is_digit(GETCHAR(0)) || (GETCHAR(0) == '.' && is_digit(GETCHAR(1)))) {
				// parse number
				bool hexa_found = false;
				bool period_found = false;
				bool exponent_found = false;
				bool float_suffix_found = false;
				bool uint_suffix_found = false;
				bool end_suffix_found = false;

				enum
				{
					CASE_ALL,
					CASE_HEXA_PERIOD,
					CASE_EXPONENT,
					CASE_SIGN_AFTER_EXPONENT,
					CASE_NONE,
					CASE_MAX,
				} lut_case = CASE_ALL;

				static bool suffix_lut[CASE_MAX][127];

				if (!is_const_suffix_lut_initialized) {
					is_const_suffix_lut_initialized = true;

					for (int i = 0; i < 127; i++) {
						char t = char(i);

						suffix_lut[CASE_ALL][i] = t == '.' || t == 'x' || t == 'e' || t == 'f' ||
												  t == 'u' || t == '-' || t == '+';
						suffix_lut[CASE_HEXA_PERIOD][i] = t == 'e' || t == 'f' || t == 'u';
						suffix_lut[CASE_EXPONENT][i] = t == 'f' || t == '-' || t == '+';
						suffix_lut[CASE_SIGN_AFTER_EXPONENT][i] = t == 'f';
						suffix_lut[CASE_NONE][i] = false;
					}
				}

				String str;
				int i = 0;
				bool digit_after_exp = false;

				while (true) {
					const char32_t symbol = String::char_lowercase(GETCHAR(i));
					bool error = false;

					if (is_digit(symbol)) {
						if (exponent_found) {
							digit_after_exp = true;
						}
						if (end_suffix_found) {
							error = true;
						}
					}
					else {
						if (symbol < 0x7F && suffix_lut[lut_case][symbol]) {
							if (symbol == 'x') {
								hexa_found = true;
								lut_case = CASE_HEXA_PERIOD;
							}
							else if (symbol == '.') {
								period_found = true;
								lut_case = CASE_HEXA_PERIOD;
							}
							else if (symbol == 'e' && !hexa_found) {
								exponent_found = true;
								lut_case = CASE_EXPONENT;
							}
							else if (symbol == 'f' && !hexa_found) {
								if (!period_found && !exponent_found) {
									error = true;
								}
								float_suffix_found = true;
								end_suffix_found = true;
								lut_case = CASE_NONE;
							}
							else if (symbol == 'u') {
								uint_suffix_found = true;
								end_suffix_found = true;
								lut_case = CASE_NONE;
							}
							else if (symbol == '-' || symbol == '+') {
								if (exponent_found) {
									lut_case = CASE_SIGN_AFTER_EXPONENT;
								}
								else {
									break;
								}
							}
						}
						else if (!hexa_found || !is_hex_digit(symbol)) {
							if (is_ascii_identifier_char(symbol)) {
								error = true;
							}
							else {
								break;
							}
						}
					}

					if (error) {
						if (hexa_found) {
							return _make_token(TK_ERROR, "Invalid (hexadecimal) numeric constant");
						}
						if (period_found || exponent_found || float_suffix_found) {
							return _make_token(TK_ERROR, "Invalid (float) numeric constant");
						}
						if (uint_suffix_found) {
							return _make_token(
								TK_ERROR, "Invalid (unsigned integer) numeric constant");
						}
						return _make_token(TK_ERROR, "Invalid (integer) numeric constant");
					}
					str += symbol;
					i++;
				}

				char32_t last_char = str[str.length() - 1];

				if (hexa_found) { // Integer (hex).
					if (uint_suffix_found) {
						// Strip the suffix.
						str = str.left(str.length() - 1);

						// Compensate reading cursor position.
						char_idx += 1;
					}
					if (str.size() > 11 || !str.is_valid_hex_number(true)) { // > 0xFFFFFFFF
						return _make_token(TK_ERROR, "Invalid (hexadecimal) numeric constant");
					}
				}
				else if (period_found || exponent_found || float_suffix_found) { // Float
					if (exponent_found &&
						(!digit_after_exp ||
							(!is_digit(last_char) &&
								last_char !=
									'f'))) { // Checks for eg: "2E", "2E-", "2E+" and 0ef, 0e+f,
											 // 0.0ef, 0.0e-f (exponent without digit after it).
						return _make_token(TK_ERROR, "Invalid (float) numeric constant");
					}
					if (period_found) {
						if (float_suffix_found) {
							// checks for eg "1.f" or "1.99f" notations
							if (last_char != 'f') {
								return _make_token(TK_ERROR, "Invalid (float) numeric constant");
							}
						}
						else {
							// checks for eg. "1." or "1.99" notations
							if (last_char != '.' && !is_digit(last_char)) {
								return _make_token(TK_ERROR, "Invalid (float) numeric constant");
							}
						}
					}
					else if (float_suffix_found) {
						// if no period found the float suffix must be the last character, like in
						// "2f" for "2.0"
						if (last_char != 'f') {
							return _make_token(TK_ERROR, "Invalid (float) numeric constant");
						}
					}

					if (float_suffix_found) {
						// Strip the suffix.
						str = str.left(str.length() - 1);
						// Compensate reading cursor position.
						char_idx += 1;
					}

					if (!str.is_valid_float()) {
						return _make_token(TK_ERROR, "Invalid (float) numeric constant");
					}
				}
				else { // Integer
					if (uint_suffix_found) {
						// Strip the suffix.
						str = str.left(str.length() - 1);
						// Compensate reading cursor position.
						char_idx += 1;
					}
					if (!str.is_valid_int()) {
						if (uint_suffix_found) {
							return _make_token(
								TK_ERROR, "Invalid (unsigned integer) numeric constant");
						}
						else {
							return _make_token(TK_ERROR, "Invalid (integer) numeric constant");
						}
					}
				}

				char_idx += str.length();
				Token tk;
				if (period_found || exponent_found || float_suffix_found) {
					tk.type = TK_FLOAT_CONSTANT;
				}
				else if (uint_suffix_found) {
					tk.type = TK_UINT_CONSTANT;
				}
				else {
					tk.type = TK_INT_CONSTANT;
				}

				if (hexa_found) {
					tk.constant = (double)str.hex_to_int();
				}
				else {
					tk.constant = str.to_float();
				}
				tk.line = tk_line;

				return tk;
			}

			if (GETCHAR(0) == '.') {
				// parse period
				char_idx++;
				return _make_token(TK_PERIOD);
			}

			if (is_ascii_identifier_char(GETCHAR(0))) {
				// parse identifier
				String str;

				while (is_ascii_identifier_char(GETCHAR(0))) {
					str += char32_t(GETCHAR(0));
					char_idx++;
				}

				// see if keyword
				// should be converted to a static map
				int idx = 0;

				while (keyword_list[idx].second) {
					if (str == keyword_list[idx].second) {
						return _make_token(keyword_list[idx].first);
					}
					idx++;
				}

				str = str.replace("dus_", "_");

				return _make_token(TK_IDENTIFIER, str);
			}

			if (GETCHAR(0) > 32) {
				return _make_token(TK_ERROR, "Tokenizer: Unknown character #" + itos(GETCHAR(0)) +
												 ": '" + String::chr(GETCHAR(0)) + "'");
			}
			else {
				return _make_token(TK_ERROR, "Tokenizer: Unknown character #" + itos(GETCHAR(0)));
			}

		} break;
		}
	}
	ERR_PRINT("BUG");
	return Token();

#undef GETCHAR
}

bool ShaderLanguage::_lookup_next(Token& r_tk)
{
	TkPos pre_pos = _get_tkpos();
	int line = pre_pos.second;
	_get_token();
	Token tk = _get_token();
	_set_tkpos(pre_pos);
	if (tk.line == line) {
		r_tk = tk;
		return true;
	}
	return false;
}

ShaderLanguage::Token ShaderLanguage::_peek()
{
	TkPos pre_pos = _get_tkpos();
	Token tk = _get_token();
	_set_tkpos(pre_pos);
	return tk;
}

String ShaderLanguage::token_debug(const String& p_code)
{
	clear();

	code = p_code;

	String output;

	Token tk = _get_token();
	while (tk.type != TK_EOF && tk.type != TK_ERROR) {
		output += itos(tk_line) + ": " + get_token_text(tk) + "\n";
		tk = _get_token();
	}

	return output;
}

bool ShaderLanguage::is_token_variable_datatype(TokenType p_type)
{
	return (p_type == TK_TYPE_VOID || p_type == TK_TYPE_BOOL || p_type == TK_TYPE_BVEC2 ||
			p_type == TK_TYPE_BVEC3 || p_type == TK_TYPE_BVEC4 || p_type == TK_TYPE_INT ||
			p_type == TK_TYPE_IVEC2 || p_type == TK_TYPE_IVEC3 || p_type == TK_TYPE_IVEC4 ||
			p_type == TK_TYPE_UINT || p_type == TK_TYPE_UVEC2 || p_type == TK_TYPE_UVEC3 ||
			p_type == TK_TYPE_UVEC4 || p_type == TK_TYPE_FLOAT || p_type == TK_TYPE_VEC2 ||
			p_type == TK_TYPE_VEC3 || p_type == TK_TYPE_VEC4 || p_type == TK_TYPE_MAT2 ||
			p_type == TK_TYPE_MAT3 || p_type == TK_TYPE_MAT4);
}

bool ShaderLanguage::is_token_datatype(TokenType p_type)
{
	return (p_type == TK_TYPE_VOID || p_type == TK_TYPE_BOOL || p_type == TK_TYPE_BVEC2 ||
			p_type == TK_TYPE_BVEC3 || p_type == TK_TYPE_BVEC4 || p_type == TK_TYPE_INT ||
			p_type == TK_TYPE_IVEC2 || p_type == TK_TYPE_IVEC3 || p_type == TK_TYPE_IVEC4 ||
			p_type == TK_TYPE_UINT || p_type == TK_TYPE_UVEC2 || p_type == TK_TYPE_UVEC3 ||
			p_type == TK_TYPE_UVEC4 || p_type == TK_TYPE_FLOAT || p_type == TK_TYPE_VEC2 ||
			p_type == TK_TYPE_VEC3 || p_type == TK_TYPE_VEC4 || p_type == TK_TYPE_MAT2 ||
			p_type == TK_TYPE_MAT3 || p_type == TK_TYPE_MAT4 || p_type == TK_TYPE_SAMPLER2D ||
			p_type == TK_TYPE_ISAMPLER2D || p_type == TK_TYPE_USAMPLER2D ||
			p_type == TK_TYPE_SAMPLER2DARRAY || p_type == TK_TYPE_ISAMPLER2DARRAY ||
			p_type == TK_TYPE_USAMPLER2DARRAY || p_type == TK_TYPE_SAMPLER3D ||
			p_type == TK_TYPE_ISAMPLER3D || p_type == TK_TYPE_USAMPLER3D ||
			p_type == TK_TYPE_SAMPLERCUBE || p_type == TK_TYPE_SAMPLERCUBEARRAY ||
			p_type == TK_TYPE_SAMPLEREXT);
}

ShaderLanguage::DataType ShaderLanguage::get_token_datatype(TokenType p_type)
{
	return DataType(p_type - TK_TYPE_VOID);
}

bool ShaderLanguage::is_token_interpolation(TokenType p_type)
{
	return (p_type == TK_INTERPOLATION_FLAT || p_type == TK_INTERPOLATION_SMOOTH);
}

ShaderLanguage::DataInterpolation ShaderLanguage::get_token_interpolation(TokenType p_type)
{
	if (p_type == TK_INTERPOLATION_FLAT) {
		return INTERPOLATION_FLAT;
	}
	else {
		return INTERPOLATION_SMOOTH;
	}
}

bool ShaderLanguage::is_token_precision(TokenType p_type)
{
	return (
		p_type == TK_PRECISION_LOW || p_type == TK_PRECISION_MID || p_type == TK_PRECISION_HIGH);
}

bool ShaderLanguage::is_token_arg_qual(TokenType p_type)
{
	return (p_type == TK_ARG_IN || p_type == TK_ARG_OUT || p_type == TK_ARG_INOUT);
}

ShaderLanguage::DataPrecision ShaderLanguage::get_token_precision(TokenType p_type)
{
	if (p_type == TK_PRECISION_LOW) {
		return PRECISION_LOWP;
	}
	else if (p_type == TK_PRECISION_HIGH) {
		return PRECISION_HIGHP;
	}
	else {
		return PRECISION_MEDIUMP;
	}
}

String ShaderLanguage::get_precision_name(DataPrecision p_type)
{
	switch (p_type) {
	case PRECISION_LOWP:
		return "lowp";
	case PRECISION_MEDIUMP:
		return "mediump";
	case PRECISION_HIGHP:
		return "highp";
	default:
		break;
	}
	return "";
}

String ShaderLanguage::get_interpolation_name(DataInterpolation p_interpolation)
{
	switch (p_interpolation) {
	case INTERPOLATION_FLAT:
		return "flat";
	case INTERPOLATION_SMOOTH:
		return "smooth";
	default:
		break;
	}
	return "";
}

String ShaderLanguage::get_datatype_name(DataType p_type)
{
	switch (p_type) {
	case TYPE_VOID:
		return "void";
	case TYPE_BOOL:
		return "bool";
	case TYPE_BVEC2:
		return "bvec2";
	case TYPE_BVEC3:
		return "bvec3";
	case TYPE_BVEC4:
		return "bvec4";
	case TYPE_INT:
		return "int";
	case TYPE_IVEC2:
		return "ivec2";
	case TYPE_IVEC3:
		return "ivec3";
	case TYPE_IVEC4:
		return "ivec4";
	case TYPE_UINT:
		return "uint";
	case TYPE_UVEC2:
		return "uvec2";
	case TYPE_UVEC3:
		return "uvec3";
	case TYPE_UVEC4:
		return "uvec4";
	case TYPE_FLOAT:
		return "float";
	case TYPE_VEC2:
		return "vec2";
	case TYPE_VEC3:
		return "vec3";
	case TYPE_VEC4:
		return "vec4";
	case TYPE_MAT2:
		return "mat2";
	case TYPE_MAT3:
		return "mat3";
	case TYPE_MAT4:
		return "mat4";
	case TYPE_SAMPLER2D:
		return "sampler2D";
	case TYPE_ISAMPLER2D:
		return "isampler2D";
	case TYPE_USAMPLER2D:
		return "usampler2D";
	case TYPE_SAMPLER2DARRAY:
		return "sampler2DArray";
	case TYPE_ISAMPLER2DARRAY:
		return "isampler2DArray";
	case TYPE_USAMPLER2DARRAY:
		return "usampler2DArray";
	case TYPE_SAMPLER3D:
		return "sampler3D";
	case TYPE_ISAMPLER3D:
		return "isampler3D";
	case TYPE_USAMPLER3D:
		return "usampler3D";
	case TYPE_SAMPLERCUBE:
		return "samplerCube";
	case TYPE_SAMPLERCUBEARRAY:
		return "samplerCubeArray";
	case TYPE_SAMPLEREXT:
		return "samplerExternalOES";
	case TYPE_STRUCT:
		return "struct";
	case TYPE_MAX:
		return "invalid";
	}

	return "";
}

String ShaderLanguage::get_uniform_hint_name(ShaderNode::Uniform::Hint p_hint)
{
	String result;
	switch (p_hint) {
	case ShaderNode::Uniform::HINT_RANGE: {
		result = "hint_range";
	} break;
	case ShaderNode::Uniform::HINT_ENUM: {
		result = "hint_enum";
	} break;
	case ShaderNode::Uniform::HINT_SOURCE_COLOR: {
		result = "source_color";
	} break;
	case ShaderNode::Uniform::HINT_COLOR_CONVERSION_DISABLED: {
		result = "color_conversion_disabled";
	} break;
	case ShaderNode::Uniform::HINT_NORMAL: {
		result = "hint_normal";
	} break;
	case ShaderNode::Uniform::HINT_ROUGHNESS_NORMAL: {
		result = "hint_roughness_normal";
	} break;
	case ShaderNode::Uniform::HINT_ROUGHNESS_R: {
		result = "hint_roughness_r";
	} break;
	case ShaderNode::Uniform::HINT_ROUGHNESS_G: {
		result = "hint_roughness_g";
	} break;
	case ShaderNode::Uniform::HINT_ROUGHNESS_B: {
		result = "hint_roughness_b";
	} break;
	case ShaderNode::Uniform::HINT_ROUGHNESS_A: {
		result = "hint_roughness_a";
	} break;
	case ShaderNode::Uniform::HINT_ROUGHNESS_GRAY: {
		result = "hint_roughness_gray";
	} break;
	case ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
		result = "hint_default_black";
	} break;
	case ShaderNode::Uniform::HINT_DEFAULT_WHITE: {
		result = "hint_default_white";
	} break;
	case ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
		result = "hint_default_transparent";
	} break;
	case ShaderNode::Uniform::HINT_ANISOTROPY: {
		result = "hint_anisotropy";
	} break;
	case ShaderNode::Uniform::HINT_SCREEN_TEXTURE: {
		result = "hint_screen_texture";
	} break;
	case ShaderNode::Uniform::HINT_NORMAL_ROUGHNESS_TEXTURE: {
		result = "hint_normal_roughness_texture";
	} break;
	case ShaderNode::Uniform::HINT_DEPTH_TEXTURE: {
		result = "hint_depth_texture";
	} break;
	case ShaderNode::Uniform::HINT_BLIT_SOURCE0: {
		result = "hint_blit_source0";
	} break;
	case ShaderNode::Uniform::HINT_BLIT_SOURCE1: {
		result = "hint_blit_source1";
	} break;
	case ShaderNode::Uniform::HINT_BLIT_SOURCE2: {
		result = "hint_blit_source2";
	} break;
	case ShaderNode::Uniform::HINT_BLIT_SOURCE3: {
		result = "hint_blit_source3";
	} break;
	default:
		break;
	}
	return result;
}

String ShaderLanguage::get_texture_filter_name(TextureFilter p_filter)
{
	String result;
	switch (p_filter) {
	case FILTER_NEAREST: {
		result = "filter_nearest";
	} break;
	case FILTER_LINEAR: {
		result = "filter_linear";
	} break;
	case FILTER_NEAREST_MIPMAP: {
		result = "filter_nearest_mipmap";
	} break;
	case FILTER_LINEAR_MIPMAP: {
		result = "filter_linear_mipmap";
	} break;
	case FILTER_NEAREST_MIPMAP_ANISOTROPIC: {
		result = "filter_nearest_mipmap_anisotropic";
	} break;
	case FILTER_LINEAR_MIPMAP_ANISOTROPIC: {
		result = "filter_linear_mipmap_anisotropic";
	} break;
	default: {
	} break;
	}
	return result;
}

String ShaderLanguage::get_texture_repeat_name(TextureRepeat p_repeat)
{
	String result;
	switch (p_repeat) {
	case REPEAT_DISABLE: {
		result = "repeat_disable";
	} break;
	case REPEAT_ENABLE: {
		result = "repeat_enable";
	} break;
	default: {
	} break;
	}
	return result;
}

bool ShaderLanguage::is_token_nonvoid_datatype(TokenType p_type)
{
	return is_token_datatype(p_type) && p_type != TK_TYPE_VOID;
}

void ShaderLanguage::clear()
{
	current_function = String();
	last_name = String();
	last_type = IDENTIFIER_MAX;
	current_uniform_group_name = "";
	current_uniform_hint = ShaderNode::Uniform::HINT_NONE;
	current_uniform_filter = FILTER_DEFAULT;
	current_uniform_repeat = REPEAT_DEFAULT;
	current_uniform_instance_index_defined = false;

	completion_type = COMPLETION_NONE;
	completion_block = nullptr;
	completion_function = String();
	completion_class = TAG_GLOBAL;
	completion_struct = String();
	completion_base = TYPE_VOID;
	completion_base_array = false;

	include_positions.clear();
	include_positions.push_back(FilePosition());

	include_markers_handled.clear();
	calls_info.clear();
	function_overload_count.clear();

#ifdef DEBUG_ENABLED
	keyword_completion_context = CF_UNSPECIFIED;
	used_constants.clear();
	used_varyings.clear();
	used_uniforms.clear();
	used_functions.clear();
	used_structs.clear();
	used_local_vars.clear();
	warnings.clear();
#endif // DEBUG_ENABLED

	error_line = 0;
	tk_line = 1;
	char_idx = 0;
	error_set = false;
	error_str = "";
	is_const_decl = false;
	while (nodes) {
		Node* n = nodes;
		nodes = nodes->next;
		memdelete(n);
	}
}

#ifdef DEBUG_ENABLED
void ShaderLanguage::_parse_used_identifier(
	const String& p_identifier, IdentifierType p_type, const String& p_function)
{
	switch (p_type) {
	case IdentifierType::IDENTIFIER_CONSTANT:
		if (HAS_WARNING(ShaderWarning::UNUSED_CONSTANT_FLAG) && used_constants.has(p_identifier)) {
			used_constants[p_identifier].second = true;
		}
		break;
	case IdentifierType::IDENTIFIER_VARYING:
		if (HAS_WARNING(ShaderWarning::UNUSED_VARYING_FLAG) && used_varyings.has(p_identifier)) {
			if (shader->varyings[p_identifier].stage == ShaderNode::Varying::STAGE_UNKNOWN) {
				used_varyings[p_identifier].second = true;
			}
		}
		break;
	case IdentifierType::IDENTIFIER_UNIFORM:
		if (HAS_WARNING(ShaderWarning::UNUSED_UNIFORM_FLAG) && used_uniforms.has(p_identifier)) {
			used_uniforms[p_identifier].second = true;
		}
		break;
	case IdentifierType::IDENTIFIER_FUNCTION:
		if (HAS_WARNING(ShaderWarning::UNUSED_FUNCTION_FLAG) && used_functions.has(p_identifier)) {
			used_functions[p_identifier].second = true;
		}
		break;
	case IdentifierType::IDENTIFIER_LOCAL_VAR:
		if (HAS_WARNING(ShaderWarning::UNUSED_LOCAL_VARIABLE_FLAG) &&
			used_local_vars.has(p_function) && used_local_vars[p_function].has(p_identifier)) {
			used_local_vars[p_function][p_identifier].second = true;
		}
		break;
	default:
		break;
	}
}
#endif // DEBUG_ENABLED

bool ShaderLanguage::_find_identifier(const BlockNode* p_block, bool p_allow_reassign,
	const FunctionInfo& p_function_info, const String& p_identifier, DataType* r_data_type,
	IdentifierType* r_type, bool* r_is_const, int* r_array_size, String* r_struct_name,
	Vector<Scalar>* r_constant_values)
{
	if (is_shader_inc) {
		for (int i = 0; i < RSE::SHADER_MAX; i++) {
			for (const KeyValue<String, FunctionInfo>& E :
				ShaderTypes::get_functions(RSE::ShaderMode(i))) {
				if ((current_function == E.key || E.key == "global" || E.key == "constants") &&
					E.value.first.first.has(p_identifier)) {
					if (r_data_type) {
						*r_data_type = E.value.first.first[p_identifier].first.first;
					}
					if (r_is_const) {
						*r_is_const = E.value.first.first[p_identifier].first.second;
					}
					if (r_type) {
						*r_type = IDENTIFIER_BUILTIN_VAR;
					}
					return true;
				}
			}
		}
	}
	else {
		if (p_function_info.first.first.has(p_identifier)) {
			if (r_data_type) {
				*r_data_type = p_function_info.first.first[p_identifier].first.first;
			}
			if (r_is_const) {
				*r_is_const = p_function_info.first.first[p_identifier].first.second;
			}
			if (r_constant_values) {
				*r_constant_values = p_function_info.first.first[p_identifier].second;
			}
			if (r_type) {
				*r_type = IDENTIFIER_BUILTIN_VAR;
			}
			return true;
		}
	}

	if (p_function_info.first.second.has(p_identifier)) {
		if (r_data_type) {
			*r_data_type = p_function_info.first.second[p_identifier].second.first;
		}
		if (r_is_const) {
			*r_is_const = true;
		}
		if (r_type) {
			*r_type = IDENTIFIER_FUNCTION;
		}
		return true;
	}

	FunctionNode* function = nullptr;

	while (p_block) {
		if (p_block->variables.has(p_identifier)) {
			if (r_data_type) {
				*r_data_type = p_block->variables[p_identifier].type;
			}
			if (r_is_const) {
				*r_is_const = p_block->variables[p_identifier].is_const;
			}
			if (r_array_size) {
				*r_array_size = p_block->variables[p_identifier].array_size;
			}
			if (r_struct_name) {
				*r_struct_name = p_block->variables[p_identifier].struct_name;
			}
			if (r_constant_values && !p_block->variables[p_identifier].values.is_empty()) {
				*r_constant_values = p_block->variables[p_identifier].values;
			}
			if (r_type) {
				*r_type = IDENTIFIER_LOCAL_VAR;
			}
			return true;
		}

		if (p_block->parent_function) {
			function = p_block->parent_function;
			break;
		}
		else {
			if (p_allow_reassign) {
				break;
			}
			ERR_FAIL_NULL_V(p_block->parent_block, false);
			p_block = p_block->parent_block;
		}
	}

	if (function) {
		for (int i = 0; i < function->func_arguments.size(); i++) {
			if (function->func_arguments[i].name == p_identifier) {
				if (r_data_type) {
					*r_data_type = function->func_arguments[i].type;
				}
				if (r_struct_name) {
					*r_struct_name = function->func_arguments[i].struct_name;
				}
				if (r_array_size) {
					*r_array_size = function->func_arguments[i].array_size;
				}
				if (r_is_const) {
					*r_is_const = function->func_arguments[i].is_const;
				}
				if (r_type) {
					*r_type = IDENTIFIER_FUNCTION_ARGUMENT;
				}
				return true;
			}
		}
	}

	if (shader->varyings.has(p_identifier)) {
		if (r_data_type) {
			*r_data_type = shader->varyings[p_identifier].type;
		}
		if (r_array_size) {
			*r_array_size = shader->varyings[p_identifier].array_size;
		}
		if (r_type) {
			*r_type = IDENTIFIER_VARYING;
		}
		return true;
	}

	if (shader->uniforms.has(p_identifier)) {
		if (r_data_type) {
			*r_data_type = shader->uniforms[p_identifier].type;
		}
		if (r_array_size) {
			*r_array_size = shader->uniforms[p_identifier].array_size;
		}
		if (r_type) {
			*r_type = IDENTIFIER_UNIFORM;
		}
		return true;
	}

	if (shader->constants.has(p_identifier)) {
		if (r_is_const) {
			*r_is_const = true;
		}
		if (r_data_type) {
			*r_data_type = shader->constants[p_identifier].type;
		}
		if (r_array_size) {
			*r_array_size = shader->constants[p_identifier].array_size;
		}
		if (r_struct_name) {
			*r_struct_name = shader->constants[p_identifier].struct_name;
		}
		if (r_constant_values && shader->constants[p_identifier].initializer) {
			Vector<Scalar> values = _get_node_values(
				p_block, p_function_info, shader->constants[p_identifier].initializer);
			if (!values.is_empty()) {
				*r_constant_values = values;
			}
		}
		if (r_type) {
			*r_type = IDENTIFIER_CONSTANT;
		}
		return true;
	}

	for (int i = 0; i < shader->vfunctions.size(); i++) {
		if (!std::get<4>(shader->vfunctions[i])) {
			continue;
		}

		if (std::get<0>(shader->vfunctions[i]) == p_identifier) {
			if (r_data_type) {
				*r_data_type = std::get<2>(shader->vfunctions[i])->return_type;
			}
			if (r_array_size) {
				*r_array_size = std::get<2>(shader->vfunctions[i])->return_array_size;
			}
			if (r_type) {
				*r_type = IDENTIFIER_FUNCTION;
			}
			return true;
		}
	}

	return false;
}

bool ShaderLanguage::_validate_operator(const BlockNode* p_block,
	const FunctionInfo& p_function_info, OperatorNode* p_op, DataType* r_ret_type, int* r_ret_size,
	String* r_ret_struct_name)
{
	bool valid = false;
	DataType ret_type = TYPE_VOID;
	int ret_size = 0;
	String ret_struct_name;

	switch (p_op->op) {
	case OP_EQUAL:
	case OP_NOT_EQUAL: {
		if ((!p_op->arguments[0]->is_indexed() && p_op->arguments[0]->get_array_size() > 0) ||
			(!p_op->arguments[1]->is_indexed() && p_op->arguments[1]->get_array_size() > 0)) {
			break; // don't accept arrays
		}

		DataType na = p_op->arguments[0]->get_datatype();
		DataType nb = p_op->arguments[1]->get_datatype();
		valid = na == nb;
		ret_type = TYPE_BOOL;
	} break;
	case OP_LESS:
	case OP_LESS_EQUAL:
	case OP_GREATER:
	case OP_GREATER_EQUAL: {
		if ((!p_op->arguments[0]->is_indexed() && p_op->arguments[0]->get_array_size() > 0) ||
			(!p_op->arguments[1]->is_indexed() && p_op->arguments[1]->get_array_size() > 0)) {
			break; // don't accept arrays
		}

		DataType na = p_op->arguments[0]->get_datatype();
		DataType nb = p_op->arguments[1]->get_datatype();

		valid = na == nb && (na == TYPE_UINT || na == TYPE_INT || na == TYPE_FLOAT);
		ret_type = TYPE_BOOL;

	} break;
	case OP_AND:
	case OP_OR: {
		if ((!p_op->arguments[0]->is_indexed() && p_op->arguments[0]->get_array_size() > 0) ||
			(!p_op->arguments[1]->is_indexed() && p_op->arguments[1]->get_array_size() > 0)) {
			break; // don't accept arrays
		}

		DataType na = p_op->arguments[0]->get_datatype();
		DataType nb = p_op->arguments[1]->get_datatype();

		valid = na == nb && na == TYPE_BOOL;
		ret_type = TYPE_BOOL;

	} break;
	case OP_NOT: {
		if (!p_op->arguments[0]->is_indexed() && p_op->arguments[0]->get_array_size() > 0) {
			break; // don't accept arrays
		}

		DataType na = p_op->arguments[0]->get_datatype();
		valid = na == TYPE_BOOL;
		ret_type = TYPE_BOOL;

	} break;
	case OP_INCREMENT:
	case OP_DECREMENT:
	case OP_POST_INCREMENT:
	case OP_POST_DECREMENT:
	case OP_NEGATE: {
		if (!p_op->arguments[0]->is_indexed() && p_op->arguments[0]->get_array_size() > 0) {
			break; // don't accept arrays
		}

		DataType na = p_op->arguments[0]->get_datatype();
		valid = na > TYPE_BVEC4 && na < TYPE_MAT2;
		ret_type = na;
	} break;
	case OP_ADD:
	case OP_SUB:
	case OP_MUL:
	case OP_DIV: {
		if ((!p_op->arguments[0]->is_indexed() && p_op->arguments[0]->get_array_size() > 0) ||
			(!p_op->arguments[1]->is_indexed() && p_op->arguments[1]->get_array_size() > 0)) {
			break; // don't accept arrays
		}

		DataType na = p_op->arguments[0]->get_datatype();
		DataType nb = p_op->arguments[1]->get_datatype();

		if (na > nb) {
			// make things easier;
			SWAP(na, nb);
		}

		if (na == nb) {
			valid = (na > TYPE_BVEC4 && na <= TYPE_MAT4);
			ret_type = na;
		}
		else if (na == TYPE_INT && nb == TYPE_IVEC2) {
			valid = true;
			ret_type = TYPE_IVEC2;
		}
		else if (na == TYPE_INT && nb == TYPE_IVEC3) {
			valid = true;
			ret_type = TYPE_IVEC3;
		}
		else if (na == TYPE_INT && nb == TYPE_IVEC4) {
			valid = true;
			ret_type = TYPE_IVEC4;
		}
		else if (na == TYPE_UINT && nb == TYPE_UVEC2) {
			valid = true;
			ret_type = TYPE_UVEC2;
		}
		else if (na == TYPE_UINT && nb == TYPE_UVEC3) {
			valid = true;
			ret_type = TYPE_UVEC3;
		}
		else if (na == TYPE_UINT && nb == TYPE_UVEC4) {
			valid = true;
			ret_type = TYPE_UVEC4;
		}
		else if (na == TYPE_FLOAT && nb == TYPE_VEC2) {
			valid = true;
			ret_type = TYPE_VEC2;
		}
		else if (na == TYPE_FLOAT && nb == TYPE_VEC3) {
			valid = true;
			ret_type = TYPE_VEC3;
		}
		else if (na == TYPE_FLOAT && nb == TYPE_VEC4) {
			valid = true;
			ret_type = TYPE_VEC4;
		}
		else if (na == TYPE_FLOAT && nb == TYPE_MAT2) {
			valid = true;
			ret_type = TYPE_MAT2;
		}
		else if (na == TYPE_FLOAT && nb == TYPE_MAT3) {
			valid = true;
			ret_type = TYPE_MAT3;
		}
		else if (na == TYPE_FLOAT && nb == TYPE_MAT4) {
			valid = true;
			ret_type = TYPE_MAT4;
		}
		else if (p_op->op == OP_MUL && na == TYPE_VEC2 && nb == TYPE_MAT2) {
			valid = true;
			ret_type = TYPE_VEC2;
		}
		else if (p_op->op == OP_MUL && na == TYPE_VEC3 && nb == TYPE_MAT3) {
			valid = true;
			ret_type = TYPE_VEC3;
		}
		else if (p_op->op == OP_MUL && na == TYPE_VEC4 && nb == TYPE_MAT4) {
			valid = true;
			ret_type = TYPE_VEC4;
		}
	} break;
	case OP_ASSIGN_MOD:
	case OP_MOD: {
		/*
		 * The operator modulus (%) operates on signed or unsigned integers or integer vectors. The
		 * operand types must both be signed or both be unsigned. The operands cannot be vectors of
		 * differing size. If one operand is a scalar and the other vector, then the scalar is
		 * applied component-wise to the vector, resulting in the same type as the vector. If both
		 * are vectors of the same size, the result is computed component-wise.
		 */

		if ((!p_op->arguments[0]->is_indexed() && p_op->arguments[0]->get_array_size() > 0) ||
			(!p_op->arguments[1]->is_indexed() && p_op->arguments[1]->get_array_size() > 0)) {
			break; // don't accept arrays
		}

		DataType na = p_op->arguments[0]->get_datatype();
		DataType nb = p_op->arguments[1]->get_datatype();

		if (na == TYPE_INT && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_INT;
		}
		else if (na == TYPE_IVEC2 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC2;
		}
		else if (na == TYPE_IVEC3 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC3;
		}
		else if (na == TYPE_IVEC4 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC4;
		}
		else if (na == TYPE_IVEC2 && nb == TYPE_IVEC2) {
			valid = true;
			ret_type = TYPE_IVEC2;
		}
		else if (na == TYPE_IVEC3 && nb == TYPE_IVEC3) {
			valid = true;
			ret_type = TYPE_IVEC3;
		}
		else if (na == TYPE_IVEC4 && nb == TYPE_IVEC4) {
			valid = true;
			ret_type = TYPE_IVEC4;
			/////
		}
		else if (na == TYPE_UINT && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UINT;
		}
		else if (na == TYPE_UVEC2 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC2;
		}
		else if (na == TYPE_UVEC3 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC3;
		}
		else if (na == TYPE_UVEC4 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC4;
		}
		else if (na == TYPE_UVEC2 && nb == TYPE_UVEC2) {
			valid = true;
			ret_type = TYPE_UVEC2;
		}
		else if (na == TYPE_UVEC3 && nb == TYPE_UVEC3) {
			valid = true;
			ret_type = TYPE_UVEC3;
		}
		else if (na == TYPE_UVEC4 && nb == TYPE_UVEC4) {
			valid = true;
			ret_type = TYPE_UVEC4;
		}
	} break;
	case OP_ASSIGN_SHIFT_LEFT:
	case OP_ASSIGN_SHIFT_RIGHT:
	case OP_SHIFT_LEFT:
	case OP_SHIFT_RIGHT: {
		if ((!p_op->arguments[0]->is_indexed() && p_op->arguments[0]->get_array_size() > 0) ||
			(!p_op->arguments[1]->is_indexed() && p_op->arguments[1]->get_array_size() > 0)) {
			break; // don't accept arrays
		}

		DataType na = p_op->arguments[0]->get_datatype();
		DataType nb = p_op->arguments[1]->get_datatype();

		if (na == TYPE_INT && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_INT;
		}
		else if (na == TYPE_IVEC2 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC2;
		}
		else if (na == TYPE_IVEC3 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC3;
		}
		else if (na == TYPE_IVEC4 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC4;
		}
		else if (na == TYPE_IVEC2 && nb == TYPE_IVEC2) {
			valid = true;
			ret_type = TYPE_IVEC2;
		}
		else if (na == TYPE_IVEC3 && nb == TYPE_IVEC3) {
			valid = true;
			ret_type = TYPE_IVEC3;
		}
		else if (na == TYPE_IVEC4 && nb == TYPE_IVEC4) {
			valid = true;
			ret_type = TYPE_IVEC4;
		}
		else if (na == TYPE_UINT && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UINT;
		}
		else if (na == TYPE_UVEC2 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC2;
		}
		else if (na == TYPE_UVEC3 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC3;
		}
		else if (na == TYPE_UVEC4 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC4;
		}
		else if (na == TYPE_UVEC2 && nb == TYPE_UVEC2) {
			valid = true;
			ret_type = TYPE_UVEC2;
		}
		else if (na == TYPE_UVEC3 && nb == TYPE_UVEC3) {
			valid = true;
			ret_type = TYPE_UVEC3;
		}
		else if (na == TYPE_UVEC4 && nb == TYPE_UVEC4) {
			valid = true;
			ret_type = TYPE_UVEC4;
		}
	} break;
	case OP_ASSIGN: {
		int sa = 0;
		int sb = 0;
		if (!p_op->arguments[0]->is_indexed()) {
			sa = p_op->arguments[0]->get_array_size();
		}
		if (!p_op->arguments[1]->is_indexed()) {
			sb = p_op->arguments[1]->get_array_size();
		}
		if (sa != sb) {
			break; // don't accept arrays if their sizes are not equal
		}

		DataType na = p_op->arguments[0]->get_datatype();
		DataType nb = p_op->arguments[1]->get_datatype();
		if (na == TYPE_STRUCT || nb == TYPE_STRUCT) {
			valid =
				p_op->arguments[0]->get_datatype_name() == p_op->arguments[1]->get_datatype_name();
		}
		else {
			valid = na == nb;
		}
		ret_type = na;
		ret_size = sa;
	} break;
	case OP_ASSIGN_ADD:
	case OP_ASSIGN_SUB:
	case OP_ASSIGN_MUL:
	case OP_ASSIGN_DIV: {
		int sa = 0;
		int sb = 0;
		if (!p_op->arguments[0]->is_indexed()) {
			sa = p_op->arguments[0]->get_array_size();
		}
		if (!p_op->arguments[1]->is_indexed()) {
			sb = p_op->arguments[1]->get_array_size();
		}
		if (sa > 0 || sb > 0) {
			break; // don't accept arrays
		}

		DataType na = p_op->arguments[0]->get_datatype();
		DataType nb = p_op->arguments[1]->get_datatype();

		if (na == nb) {
			valid = (na > TYPE_BVEC4 && na <= TYPE_MAT4);
			ret_type = na;
		}
		else if (na == TYPE_IVEC2 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC2;
		}
		else if (na == TYPE_IVEC3 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC3;
		}
		else if (na == TYPE_IVEC4 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC4;
		}
		else if (na == TYPE_UVEC2 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC2;
		}
		else if (na == TYPE_UVEC3 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC3;
		}
		else if (na == TYPE_UVEC4 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC4;
		}
		else if (na == TYPE_VEC2 && nb == TYPE_FLOAT) {
			valid = true;
			ret_type = TYPE_VEC2;
		}
		else if (na == TYPE_VEC3 && nb == TYPE_FLOAT) {
			valid = true;
			ret_type = TYPE_VEC3;
		}
		else if (na == TYPE_VEC4 && nb == TYPE_FLOAT) {
			valid = true;
			ret_type = TYPE_VEC4;
		}
		else if (na == TYPE_MAT2 && nb == TYPE_FLOAT) {
			valid = true;
			ret_type = TYPE_MAT2;
		}
		else if (na == TYPE_MAT3 && nb == TYPE_FLOAT) {
			valid = true;
			ret_type = TYPE_MAT3;
		}
		else if (na == TYPE_MAT4 && nb == TYPE_FLOAT) {
			valid = true;
			ret_type = TYPE_MAT4;
		}
		else if (p_op->op == OP_ASSIGN_MUL && na == TYPE_VEC2 && nb == TYPE_MAT2) {
			valid = true;
			ret_type = TYPE_VEC2;
		}
		else if (p_op->op == OP_ASSIGN_MUL && na == TYPE_VEC3 && nb == TYPE_MAT3) {
			valid = true;
			ret_type = TYPE_VEC3;
		}
		else if (p_op->op == OP_ASSIGN_MUL && na == TYPE_VEC4 && nb == TYPE_MAT4) {
			valid = true;
			ret_type = TYPE_VEC4;
		}
	} break;
	case OP_ASSIGN_BIT_AND:
	case OP_ASSIGN_BIT_OR:
	case OP_ASSIGN_BIT_XOR:
	case OP_BIT_AND:
	case OP_BIT_OR:
	case OP_BIT_XOR: {
		/*
		 * The bitwise operators and (&), exclusive-or (^), and inclusive-or (|). The operands must
		 * be of type signed or unsigned integers or integer vectors. The operands cannot be vectors
		 * of differing size. If one operand is a scalar and the other a vector, the scalar is
		 * applied component-wise to the vector, resulting in the same type as the vector. The
		 * fundamental types of the operands (signed or unsigned) must match.
		 */

		int sa = 0;
		int sb = 0;
		if (!p_op->arguments[0]->is_indexed()) {
			sa = p_op->arguments[0]->get_array_size();
		}
		if (!p_op->arguments[1]->is_indexed()) {
			sb = p_op->arguments[1]->get_array_size();
		}
		if (sa > 0 || sb > 0) {
			break; // don't accept arrays
		}

		DataType na = p_op->arguments[0]->get_datatype();
		DataType nb = p_op->arguments[1]->get_datatype();

		if (na > nb && p_op->op >= OP_BIT_AND) {
			// can swap for non assign
			SWAP(na, nb);
		}

		if (na == TYPE_INT && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_INT;
		}
		else if (na == TYPE_IVEC2 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC2;
		}
		else if (na == TYPE_IVEC3 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC3;
		}
		else if (na == TYPE_IVEC4 && nb == TYPE_INT) {
			valid = true;
			ret_type = TYPE_IVEC4;
		}
		else if (na == TYPE_IVEC2 && nb == TYPE_IVEC2) {
			valid = true;
			ret_type = TYPE_IVEC2;
		}
		else if (na == TYPE_IVEC3 && nb == TYPE_IVEC3) {
			valid = true;
			ret_type = TYPE_IVEC3;
		}
		else if (na == TYPE_IVEC4 && nb == TYPE_IVEC4) {
			valid = true;
			ret_type = TYPE_IVEC4;
			/////
		}
		else if (na == TYPE_UINT && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UINT;
		}
		else if (na == TYPE_UVEC2 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC2;
		}
		else if (na == TYPE_UVEC3 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC3;
		}
		else if (na == TYPE_UVEC4 && nb == TYPE_UINT) {
			valid = true;
			ret_type = TYPE_UVEC4;
		}
		else if (na == TYPE_UVEC2 && nb == TYPE_UVEC2) {
			valid = true;
			ret_type = TYPE_UVEC2;
		}
		else if (na == TYPE_UVEC3 && nb == TYPE_UVEC3) {
			valid = true;
			ret_type = TYPE_UVEC3;
		}
		else if (na == TYPE_UVEC4 && nb == TYPE_UVEC4) {
			valid = true;
			ret_type = TYPE_UVEC4;
		}
	} break;
	case OP_BIT_INVERT: { // unaries
		if (!p_op->arguments[0]->is_indexed() && p_op->arguments[0]->get_array_size() > 0) {
			break; // don't accept arrays
		}

		DataType na = p_op->arguments[0]->get_datatype();
		valid = na >= TYPE_INT && na < TYPE_FLOAT;
		ret_type = na;
	} break;
	case OP_SELECT_IF: {
		int sa = 0;
		int sb = 0;
		if (!p_op->arguments[1]->is_indexed()) {
			sa = p_op->arguments[1]->get_array_size();
		}
		if (!p_op->arguments[2]->is_indexed()) {
			sb = p_op->arguments[2]->get_array_size();
		}
		if (sa != sb) {
			break; // don't accept arrays if their sizes are not equal
		}

		DataType na = p_op->arguments[0]->get_datatype();
		DataType nb = p_op->arguments[1]->get_datatype();
		DataType nc = p_op->arguments[2]->get_datatype();

		bool is_same = false;
		if (nb == nc) {
			is_same = true;

			if (nb == TYPE_STRUCT) {
				String tb = p_op->arguments[1]->get_datatype_name();
				String tc = p_op->arguments[2]->get_datatype_name();

				if (tb != tc) {
					break;
				}

				ret_struct_name = tb;
			}
		}

		valid = na == TYPE_BOOL && is_same && !is_sampler_type(nb);
		ret_type = nb;
		ret_size = sa;
	} break;
	default: {
		ERR_FAIL_V(false);
	}
	}

	if (r_ret_type) {
		*r_ret_type = ret_type;
	}
	if (r_ret_size) {
		*r_ret_size = ret_size;
	}
	if (r_ret_struct_name) {
		*r_ret_struct_name = ret_struct_name;
	}

	if (valid && (!p_block || p_block->use_op_eval)) {
		// Need to be placed here and not in the `_reduce_expression` because otherwise expressions
		// like `1 + 2 / 2` will not work correctly.
		valid = _eval_operator(p_block, p_function_info, p_op);
	}

	return valid;
}

Vector<ShaderLanguage::Scalar> ShaderLanguage::_get_node_values(
	const BlockNode* p_block, const FunctionInfo& p_function_info, Node* p_node)
{
	Vector<Scalar> result;

	switch (p_node->type) {
	case Node::NODE_TYPE_VARIABLE: {
		_find_identifier(p_block, false, p_function_info, static_cast<VariableNode*>(p_node)->name,
			nullptr, nullptr, nullptr, nullptr, nullptr, &result);
	} break;
	default: {
		result = p_node->get_values();
	} break;
	}

	return result;
}

bool ShaderLanguage::_eval_operator(
	const BlockNode* p_block, const FunctionInfo& p_function_info, OperatorNode* p_op)
{
	bool is_valid = true;

	switch (p_op->op) {
	case OP_EQUAL:
	case OP_NOT_EQUAL:
	case OP_LESS:
	case OP_LESS_EQUAL:
	case OP_GREATER:
	case OP_GREATER_EQUAL:
	case OP_AND:
	case OP_OR:
	case OP_ADD:
	case OP_SUB:
	case OP_MUL:
	case OP_DIV:
	case OP_MOD:
	case OP_SHIFT_LEFT:
	case OP_SHIFT_RIGHT:
	case OP_BIT_AND:
	case OP_BIT_OR:
	case OP_BIT_XOR: {
		DataType a = p_op->arguments[0]->get_datatype();
		DataType b = p_op->arguments[1]->get_datatype();

		bool is_op_vec_transform = false;
		if (p_op->op == OP_MUL) {
			DataType ta = a;
			DataType tb = b;

			if (ta > tb) {
				SWAP(ta, tb);
			}
			if (ta == TYPE_VEC2 && tb == TYPE_MAT2) {
				is_op_vec_transform = true;
			}
			else if (ta == TYPE_VEC3 && tb == TYPE_MAT3) {
				is_op_vec_transform = true;
			}
			else if (ta == TYPE_VEC4 && tb == TYPE_MAT4) {
				is_op_vec_transform = true;
			}
		}

		Vector<Scalar> va = _get_node_values(p_block, p_function_info, p_op->arguments[0]);
		Vector<Scalar> vb = _get_node_values(p_block, p_function_info, p_op->arguments[1]);

		if (is_op_vec_transform) {
			p_op->values = _eval_vector_transform(va, vb, a, b, p_op->get_datatype());
		}
		else {
			p_op->values = _eval_vector(va, vb, a, b, p_op->get_datatype(), p_op->op, is_valid);
		}
	} break;
	case OP_NOT:
	case OP_NEGATE:
	case OP_BIT_INVERT: {
		p_op->values =
			_eval_unary_vector(_get_node_values(p_block, p_function_info, p_op->arguments[0]),
				p_op->get_datatype(), p_op->op);
	} break;
	default: {
	} break;
	}

	return is_valid;
}

ShaderLanguage::Scalar ShaderLanguage::_eval_unary_scalar(
	const Scalar& p_a, Operator p_op, DataType p_ret_type)
{
	Scalar scalar;

	switch (p_op) {
	case OP_NOT: {
		scalar.boolean = !p_a.boolean;
	} break;
	case OP_NEGATE: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			scalar.sint = -p_a.sint;
		}
		else if (p_ret_type >= TYPE_UINT && p_ret_type <= TYPE_UVEC4) {
			// Intentionally wrap the unsigned int value, because GLSL does.
			scalar.uint = 0 - p_a.uint;
		}
		else { // float types
			scalar.real = -scalar.real;
		}
	} break;
	case OP_BIT_INVERT: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			scalar.sint = ~p_a.sint;
		}
		else { // uint types
			scalar.uint = ~p_a.uint;
		}
	} break;
	default: {
	} break;
	}

	return scalar;
}

ShaderLanguage::Scalar ShaderLanguage::_eval_scalar(
	const Scalar& p_a, const Scalar& p_b, Operator p_op, DataType p_ret_type, bool& r_is_valid)
{
	Scalar scalar;

	switch (p_op) {
	case OP_EQUAL: {
		scalar.boolean = p_a.boolean == p_b.boolean;
	} break;
	case OP_NOT_EQUAL: {
		scalar.boolean = p_a.boolean != p_b.boolean;
	} break;
	case OP_LESS: {
		if (p_ret_type == TYPE_INT) {
			scalar.boolean = p_a.sint < p_b.sint;
		}
		else if (p_ret_type == TYPE_UINT) {
			scalar.boolean = p_a.uint < p_b.uint;
		}
		else { // float type
			scalar.boolean = p_a.real < p_b.real;
		}
	} break;
	case OP_LESS_EQUAL: {
		if (p_ret_type == TYPE_INT) {
			scalar.boolean = p_a.sint <= p_b.sint;
		}
		else if (p_ret_type == TYPE_UINT) {
			scalar.boolean = p_a.uint <= p_b.uint;
		}
		else { // float type
			scalar.boolean = p_a.real <= p_b.real;
		}
	} break;
	case OP_GREATER: {
		if (p_ret_type == TYPE_INT) {
			scalar.boolean = p_a.sint > p_b.sint;
		}
		else if (p_ret_type == TYPE_UINT) {
			scalar.boolean = p_a.uint > p_b.uint;
		}
		else { // float type
			scalar.boolean = p_a.real > p_b.real;
		}
	} break;
	case OP_GREATER_EQUAL: {
		if (p_ret_type == TYPE_INT) {
			scalar.boolean = p_a.sint >= p_b.sint;
		}
		else if (p_ret_type == TYPE_UINT) {
			scalar.boolean = p_a.uint >= p_b.uint;
		}
		else { // float type
			scalar.boolean = p_a.real >= p_b.real;
		}
	} break;
	case OP_AND: {
		scalar.boolean = p_a.boolean && p_b.boolean;
	} break;
	case OP_OR: {
		scalar.boolean = p_a.boolean || p_b.boolean;
	} break;
	case OP_ADD: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			scalar.sint = p_a.sint + p_b.sint;
		}
		else if (p_ret_type >= TYPE_UINT && p_ret_type <= TYPE_UVEC4) {
			scalar.uint = p_a.uint + p_b.uint;
		}
		else { // float + matrix types
			scalar.real = p_a.real + p_b.real;
		}
	} break;
	case OP_SUB: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			scalar.sint = p_a.sint - p_b.sint;
		}
		else if (p_ret_type >= TYPE_UINT && p_ret_type <= TYPE_UVEC4) {
			scalar.uint = p_a.uint - p_b.uint;
		}
		else { // float + matrix types
			scalar.real = p_a.real - p_b.real;
		}
	} break;
	case OP_MUL: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			scalar.sint = p_a.sint * p_b.sint;
		}
		else if (p_ret_type >= TYPE_UINT && p_ret_type <= TYPE_UVEC4) {
			scalar.uint = p_a.uint * p_b.uint;
		}
		else { // float + matrix types
			scalar.real = p_a.real * p_b.real;
		}
	} break;
	case OP_DIV: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			if (p_b.sint == 0) {
				_set_error(RTR("Division by zero error."));
				r_is_valid = false;
				break;
			}
			scalar.sint = p_a.sint / p_b.sint;
		}
		else if (p_ret_type == TYPE_UINT && p_ret_type <= TYPE_UVEC4) {
			if (p_b.uint == 0U) {
				_set_error(RTR("Division by zero error."));
				r_is_valid = false;
				break;
			}
			scalar.uint = p_a.uint / p_b.uint;
		}
		else { // float + matrix types
			scalar.real = p_a.real / p_b.real;
		}
	} break;
	case OP_MOD: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			if (p_b.sint == 0) {
				_set_error(RTR("Modulo by zero error."));
				r_is_valid = false;
				break;
			}
			scalar.sint = p_a.sint % p_b.sint;
		}
		else { // uint types
			if (p_b.uint == 0U) {
				_set_error(RTR("Modulo by zero error."));
				r_is_valid = false;
				break;
			}
			scalar.uint = p_a.uint % p_b.uint;
		}
	} break;
	case OP_SHIFT_LEFT: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			scalar.sint = p_a.sint << p_b.sint;
		}
		else { // uint types
			scalar.uint = p_a.uint << p_b.uint;
		}
	} break;
	case OP_SHIFT_RIGHT: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			scalar.sint = p_a.sint >> p_b.sint;
		}
		else { // uint types
			scalar.uint = p_a.uint >> p_b.uint;
		}
	} break;
	case OP_BIT_AND: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			scalar.sint = p_a.sint & p_b.sint;
		}
		else { // uint types
			scalar.uint = p_a.uint & p_b.uint;
		}
	} break;
	case OP_BIT_OR: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			scalar.sint = p_a.sint | p_b.sint;
		}
		else { // uint types
			scalar.uint = p_a.uint | p_b.uint;
		}
	} break;
	case OP_BIT_XOR: {
		if (p_ret_type >= TYPE_INT && p_ret_type <= TYPE_IVEC4) {
			scalar.sint = p_a.sint ^ p_b.sint;
		}
		else { // uint types
			scalar.uint = p_a.uint ^ p_b.uint;
		}
	} break;
	default: {
	} break;
	}

	return scalar;
}

Vector<ShaderLanguage::Scalar> ShaderLanguage::_eval_unary_vector(
	const Vector<Scalar>&
p_va, DataType p_ret_type, Operator p_op)
{
	uint32_t size = get_datatype_component_count(p_ret_type);
	if (p_va.size() != p_ret_type) {
		return Vector<Scalar>(); // Non-evaluable values should not be parsed further.
	}
	Vector<Scalar> value;
	value.resize(size);

	Scalar* w = value.ptrw();
	for (uint32_t i = 0U; i < size; i++) {
		w[i] = _eval_unary_scalar(p_va[i], p_op, p_ret_type);
	}
	return value;
}

Vector<ShaderLanguage::Scalar> ShaderLanguage::_eval_vector(const Vector<Scalar>& p_va,
	const Vector<Scalar>& p_vb, DataType p_left_type, DataType p_right_type, DataType p_ret_type,
	Operator p_op, bool& r_is_valid)
{
	uint32_t left_size = get_datatype_component_count(p_left_type);
	uint32_t right_size = get_datatype_component_count(p_right_type);

	if (p_va.size() != left_size || p_vb.size() != right_size) {
		return Vector<Scalar>(); // Non-evaluable values should not be parsed further.
	}

	uint32_t ret_size = get_datatype_component_count(p_ret_type);
	Vector<Scalar> value;
	value.resize(ret_size);

	Scalar* w = value.ptrw();
	for (uint32_t i = 0U; i < ret_size; i++) {
		w[i] = _eval_scalar(p_va[MIN(i, left_size - 1)], p_vb[MIN(i, right_size - 1)], p_op,
			p_ret_type, r_is_valid);
		if (!r_is_valid) {
			return value;
		}
	}
	return value;
}

Vector<ShaderLanguage::Scalar> ShaderLanguage::_eval_vector_transform(const Vector<Scalar>& p_va,
	const Vector<Scalar>& p_vb, DataType p_left_type, DataType p_right_type, DataType p_ret_type)
{
	uint32_t left_size = get_datatype_component_count(p_left_type);
	uint32_t right_size = get_datatype_component_count(p_right_type);

	if (p_va.size() != left_size || p_vb.size() != right_size) {
		return Vector<Scalar>(); // Non-evaluable values should not be parsed further.
	}

	uint32_t ret_size = get_datatype_component_count(p_ret_type);
	Vector<Scalar> value;
	value.resize_initialized(ret_size);

	Scalar* w = value.ptrw();
	switch (p_ret_type) {
	case TYPE_VEC2: {
		if (left_size == 2) { // v * m
			Vector2 v = Vector2(p_va[0].real, p_va[1].real);

			w[0].real = (p_vb[0].real * v.x + p_vb[1].real * v.y);
			w[1].real = (p_vb[2].real * v.x + p_vb[3].real * v.y);
		}
		else { // m * v
			Vector2 v = Vector2(p_vb[0].real, p_vb[1].real);

			w[0].real = (p_va[0].real * v.x + p_va[2].real * v.y);
			w[1].real = (p_va[1].real * v.x + p_va[3].real * v.y);
		}
	} break;
	case TYPE_VEC3: {
		if (left_size == 3) { // v * m
			Vector3 v = Vector3(p_va[0].real, p_va[1].real, p_va[2].real);

			w[0].real = (p_vb[0].real * v.x + p_vb[1].real * v.y + p_vb[2].real * v.z);
			w[1].real = (p_vb[3].real * v.x + p_vb[4].real * v.y + p_vb[5].real * v.z);
			w[2].real = (p_vb[6].real * v.x + p_vb[7].real * v.y + p_vb[8].real * v.z);
		}
		else { // m * v
			Vector3 v = Vector3(p_vb[0].real, p_vb[1].real, p_vb[2].real);

			w[0].real = (p_va[0].real * v.x + p_va[3].real * v.y + p_va[6].real * v.z);
			w[1].real = (p_va[1].real * v.x + p_va[4].real * v.y + p_va[7].real * v.z);
			w[2].real = (p_va[2].real * v.x + p_va[5].real * v.y + p_va[8].real * v.z);
		}
	} break;
	case TYPE_VEC4: {
		if (left_size == 4) { // v * m
			Vector4 v = Vector4(p_va[0].real, p_va[1].real, p_va[2].real, p_va[3].real);

			w[0].real =
				(p_vb[0].real * v.x + p_vb[1].real * v.y + p_vb[2].real * v.z + p_vb[3].real * v.w);
			w[1].real =
				(p_vb[4].real * v.x + p_vb[5].real * v.y + p_vb[6].real * v.z + p_vb[7].real * v.w);
			w[2].real = (p_vb[8].real * v.x + p_vb[9].real * v.y + p_vb[10].real * v.z +
						 p_vb[11].real * v.w);
			w[3].real = (p_vb[12].real * v.x + p_vb[13].real * v.y + p_vb[14].real * v.z +
						 p_vb[15].real * v.w);
		}
		else { // m * v
			Vector4 v = Vector4(p_vb[0].real, p_vb[1].real, p_vb[2].real, p_vb[3].real);

			w[0].real = (p_va[0].real * v.x + p_va[4].real * v.y + p_va[8].real * v.z +
						 p_va[12].real * v.w);
			w[1].real = (p_va[1].real * v.x + p_va[5].real * v.y + p_va[9].real * v.z +
						 p_va[13].real * v.w);
			w[2].real = (p_va[2].real * v.x + p_va[6].real * v.y + p_va[10].real * v.z +
						 p_va[14].real * v.w);
			w[3].real = (p_va[3].real * v.x + p_va[7].real * v.y + p_va[11].real * v.z +
						 p_va[15].real * v.w);
		}
	} break;
	default: {
	} break;
	}

	return value;
}

const ShaderLanguage::BuiltinFuncDef ShaderLanguage::builtin_func_defs[] = {
	// Constructors.

	{"bvec2", TYPE_BVEC2, {TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec2", TYPE_BVEC2, {TYPE_BOOL, TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec3", TYPE_BVEC3, {TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec3", TYPE_BVEC3, {TYPE_BOOL, TYPE_BOOL, TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec3", TYPE_BVEC3, {TYPE_BVEC2, TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec3", TYPE_BVEC3, {TYPE_BOOL, TYPE_BVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec4", TYPE_BVEC4, {TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec4", TYPE_BVEC4, {TYPE_BOOL, TYPE_BOOL, TYPE_BOOL, TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL,
		false},
	{"bvec4", TYPE_BVEC4, {TYPE_BOOL, TYPE_BVEC2, TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec4", TYPE_BVEC4, {TYPE_BVEC2, TYPE_BOOL, TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec4", TYPE_BVEC4, {TYPE_BOOL, TYPE_BOOL, TYPE_BVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec4", TYPE_BVEC4, {TYPE_BOOL, TYPE_BVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec4", TYPE_BVEC4, {TYPE_BVEC3, TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec4", TYPE_BVEC4, {TYPE_BVEC2, TYPE_BVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"vec2", TYPE_VEC2, {TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec2", TYPE_VEC2, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec3", TYPE_VEC3, {TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec3", TYPE_VEC3, {TYPE_FLOAT, TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec3", TYPE_VEC3, {TYPE_VEC2, TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec3", TYPE_VEC3, {TYPE_FLOAT, TYPE_VEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec4", TYPE_VEC4, {TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec4", TYPE_VEC4, {TYPE_FLOAT, TYPE_FLOAT, TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {""},
		TAG_GLOBAL, false},
	{"vec4", TYPE_VEC4, {TYPE_FLOAT, TYPE_VEC2, TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec4", TYPE_VEC4, {TYPE_VEC2, TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec4", TYPE_VEC4, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec4", TYPE_VEC4, {TYPE_FLOAT, TYPE_VEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec4", TYPE_VEC4, {TYPE_VEC3, TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec4", TYPE_VEC4, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"ivec2", TYPE_IVEC2, {TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec2", TYPE_IVEC2, {TYPE_INT, TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec3", TYPE_IVEC3, {TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec3", TYPE_IVEC3, {TYPE_INT, TYPE_INT, TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec3", TYPE_IVEC3, {TYPE_IVEC2, TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec3", TYPE_IVEC3, {TYPE_INT, TYPE_IVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec4", TYPE_IVEC4, {TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec4", TYPE_IVEC4, {TYPE_INT, TYPE_INT, TYPE_INT, TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL,
		false},
	{"ivec4", TYPE_IVEC4, {TYPE_INT, TYPE_IVEC2, TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec4", TYPE_IVEC4, {TYPE_IVEC2, TYPE_INT, TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec4", TYPE_IVEC4, {TYPE_INT, TYPE_INT, TYPE_IVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec4", TYPE_IVEC4, {TYPE_INT, TYPE_IVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec4", TYPE_IVEC4, {TYPE_IVEC3, TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec4", TYPE_IVEC4, {TYPE_IVEC2, TYPE_IVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"uvec2", TYPE_UVEC2, {TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec2", TYPE_UVEC2, {TYPE_UINT, TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec3", TYPE_UVEC3, {TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec3", TYPE_UVEC3, {TYPE_UINT, TYPE_UINT, TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec3", TYPE_UVEC3, {TYPE_UVEC2, TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec3", TYPE_UVEC3, {TYPE_UINT, TYPE_UVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec4", TYPE_UVEC4, {TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec4", TYPE_UVEC4, {TYPE_UINT, TYPE_UINT, TYPE_UINT, TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL,
		false},
	{"uvec4", TYPE_UVEC4, {TYPE_UINT, TYPE_UVEC2, TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec4", TYPE_UVEC4, {TYPE_UVEC2, TYPE_UINT, TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec4", TYPE_UVEC4, {TYPE_UINT, TYPE_UINT, TYPE_UVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec4", TYPE_UVEC4, {TYPE_UINT, TYPE_UVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec4", TYPE_UVEC4, {TYPE_UVEC3, TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec4", TYPE_UVEC4, {TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"mat2", TYPE_MAT2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"mat3", TYPE_MAT3, {TYPE_VEC3, TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"mat4", TYPE_MAT4, {TYPE_VEC4, TYPE_VEC4, TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {""}, TAG_GLOBAL,
		false},

	{"mat2", TYPE_MAT2, {TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"mat3", TYPE_MAT3, {TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"mat4", TYPE_MAT4, {TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	// Conversion scalars.

	{"int", TYPE_INT, {TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"int", TYPE_INT, {TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"int", TYPE_INT, {TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"int", TYPE_INT, {TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"float", TYPE_FLOAT, {TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"float", TYPE_FLOAT, {TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"float", TYPE_FLOAT, {TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"float", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"uint", TYPE_UINT, {TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uint", TYPE_UINT, {TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uint", TYPE_UINT, {TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uint", TYPE_UINT, {TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"bool", TYPE_BOOL, {TYPE_BOOL, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bool", TYPE_BOOL, {TYPE_INT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bool", TYPE_BOOL, {TYPE_UINT, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bool", TYPE_BOOL, {TYPE_FLOAT, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	// Conversion vectors.

	{"ivec2", TYPE_IVEC2, {TYPE_BVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec2", TYPE_IVEC2, {TYPE_IVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec2", TYPE_IVEC2, {TYPE_UVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec2", TYPE_IVEC2, {TYPE_VEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"vec2", TYPE_VEC2, {TYPE_BVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec2", TYPE_VEC2, {TYPE_IVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec2", TYPE_VEC2, {TYPE_UVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec2", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"uvec2", TYPE_UVEC2, {TYPE_BVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec2", TYPE_UVEC2, {TYPE_IVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec2", TYPE_UVEC2, {TYPE_UVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec2", TYPE_UVEC2, {TYPE_VEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"bvec2", TYPE_BVEC2, {TYPE_BVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec2", TYPE_BVEC2, {TYPE_IVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec2", TYPE_BVEC2, {TYPE_UVEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec2", TYPE_BVEC2, {TYPE_VEC2, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"ivec3", TYPE_IVEC3, {TYPE_BVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec3", TYPE_IVEC3, {TYPE_IVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec3", TYPE_IVEC3, {TYPE_UVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec3", TYPE_IVEC3, {TYPE_VEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"vec3", TYPE_VEC3, {TYPE_BVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec3", TYPE_VEC3, {TYPE_IVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec3", TYPE_VEC3, {TYPE_UVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec3", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"uvec3", TYPE_UVEC3, {TYPE_BVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec3", TYPE_UVEC3, {TYPE_IVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec3", TYPE_UVEC3, {TYPE_UVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec3", TYPE_UVEC3, {TYPE_VEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"bvec3", TYPE_BVEC3, {TYPE_BVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec3", TYPE_BVEC3, {TYPE_IVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec3", TYPE_BVEC3, {TYPE_UVEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec3", TYPE_BVEC3, {TYPE_VEC3, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"ivec4", TYPE_IVEC4, {TYPE_BVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec4", TYPE_IVEC4, {TYPE_IVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec4", TYPE_IVEC4, {TYPE_UVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"ivec4", TYPE_IVEC4, {TYPE_VEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"vec4", TYPE_VEC4, {TYPE_BVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec4", TYPE_VEC4, {TYPE_IVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec4", TYPE_VEC4, {TYPE_UVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"vec4", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"uvec4", TYPE_UVEC4, {TYPE_BVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec4", TYPE_UVEC4, {TYPE_IVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec4", TYPE_UVEC4, {TYPE_UVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"uvec4", TYPE_UVEC4, {TYPE_VEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	{"bvec4", TYPE_BVEC4, {TYPE_BVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec4", TYPE_BVEC4, {TYPE_IVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec4", TYPE_BVEC4, {TYPE_UVEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"bvec4", TYPE_BVEC4, {TYPE_VEC4, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	// Conversion between matrixes.

	{"mat2", TYPE_MAT2, {TYPE_MAT3, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"mat2", TYPE_MAT2, {TYPE_MAT4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"mat3", TYPE_MAT3, {TYPE_MAT2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"mat3", TYPE_MAT3, {TYPE_MAT4, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"mat4", TYPE_MAT4, {TYPE_MAT2, TYPE_VOID}, {""}, TAG_GLOBAL, false},
	{"mat4", TYPE_MAT4, {TYPE_MAT3, TYPE_VOID}, {""}, TAG_GLOBAL, false},

	// Built-ins - trigonometric functions.
	// radians

	{"radians", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"degrees"}, TAG_GLOBAL, false},
	{"radians", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"degrees"}, TAG_GLOBAL, false},
	{"radians", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"degrees"}, TAG_GLOBAL, false},
	{"radians", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"degrees"}, TAG_GLOBAL, false},

	// degrees

	{"degrees", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"radians"}, TAG_GLOBAL, false},
	{"degrees", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"radians"}, TAG_GLOBAL, false},
	{"degrees", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"radians"}, TAG_GLOBAL, false},
	{"degrees", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"radians"}, TAG_GLOBAL, false},

	// sin

	{"sin", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},
	{"sin", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},
	{"sin", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},
	{"sin", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},

	// cos

	{"cos", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},
	{"cos", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},
	{"cos", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},
	{"cos", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},

	// tan

	{"tan", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},
	{"tan", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},
	{"tan", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},
	{"tan", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"angle"}, TAG_GLOBAL, false},

	// asin

	{"asin", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"asin", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"asin", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"asin", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// acos

	{"acos", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"acos", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"acos", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"acos", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// atan

	{"atan", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"y_over_x"}, TAG_GLOBAL, false},
	{"atan", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"y_over_x"}, TAG_GLOBAL, false},
	{"atan", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"y_over_x"}, TAG_GLOBAL, false},
	{"atan", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"y_over_x"}, TAG_GLOBAL, false},
	{"atan", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"y", "x"}, TAG_GLOBAL, false},
	{"atan", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"y", "x"}, TAG_GLOBAL, false},
	{"atan", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"y", "x"}, TAG_GLOBAL, false},
	{"atan", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"y", "x"}, TAG_GLOBAL, false},

	// sinh

	{"sinh", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sinh", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sinh", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sinh", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// cosh

	{"cosh", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"cosh", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"cosh", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"cosh", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// tanh

	{"tanh", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"tanh", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"tanh", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"tanh", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// asinh

	{"asinh", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"asinh", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"asinh", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"asinh", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// acosh

	{"acosh", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"acosh", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"acosh", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"acosh", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// atanh

	{"atanh", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"atanh", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"atanh", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"atanh", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// Builtins - exponential functions.
	// pow

	{"pow", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"x", "y"}, TAG_GLOBAL, false},
	{"pow", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"x", "y"}, TAG_GLOBAL, false},
	{"pow", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"x", "y"}, TAG_GLOBAL, false},
	{"pow", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"x", "y"}, TAG_GLOBAL, false},

	// exp

	{"exp", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"exp", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"exp", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"exp", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// log

	{"log", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"log", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"log", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"log", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// exp2

	{"exp2", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"exp2", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"exp2", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"exp2", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// log2

	{"log2", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"log2", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"log2", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"log2", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// sqrt

	{"sqrt", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sqrt", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sqrt", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sqrt", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// inversesqrt

	{"inversesqrt", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"inversesqrt", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"inversesqrt", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"inversesqrt", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// Built-ins - common functions.
	// abs

	{"abs", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"abs", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"abs", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"abs", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	{"abs", TYPE_INT, {TYPE_INT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"abs", TYPE_IVEC2, {TYPE_IVEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"abs", TYPE_IVEC3, {TYPE_IVEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"abs", TYPE_IVEC4, {TYPE_IVEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// sign

	{"sign", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sign", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sign", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sign", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	{"sign", TYPE_INT, {TYPE_INT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sign", TYPE_IVEC2, {TYPE_IVEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sign", TYPE_IVEC3, {TYPE_IVEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"sign", TYPE_IVEC4, {TYPE_IVEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// floor

	{"floor", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"floor", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"floor", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"floor", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// trunc

	{"trunc", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"trunc", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"trunc", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"trunc", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// round

	{"round", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"round", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"round", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"round", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// roundEven

	{"roundEven", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"roundEven", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"roundEven", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"roundEven", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// ceil

	{"ceil", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"ceil", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"ceil", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"ceil", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// fract

	{"fract", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"fract", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"fract", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"fract", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// mod

	{"mod", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"x", "y"}, TAG_GLOBAL, false},
	{"mod", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"x", "y"}, TAG_GLOBAL, false},
	{"mod", TYPE_VEC2, {TYPE_VEC2, TYPE_FLOAT, TYPE_VOID}, {"x", "y"}, TAG_GLOBAL, false},
	{"mod", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"x", "y"}, TAG_GLOBAL, false},
	{"mod", TYPE_VEC3, {TYPE_VEC3, TYPE_FLOAT, TYPE_VOID}, {"x", "y"}, TAG_GLOBAL, false},
	{"mod", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"x", "y"}, TAG_GLOBAL, false},
	{"mod", TYPE_VEC4, {TYPE_VEC4, TYPE_FLOAT, TYPE_VOID}, {"x", "y"}, TAG_GLOBAL, false},

	// modf

	{"modf", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"x", "i"}, TAG_GLOBAL, false},
	{"modf", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"x", "i"}, TAG_GLOBAL, false},
	{"modf", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"x", "i"}, TAG_GLOBAL, false},
	{"modf", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"x", "i"}, TAG_GLOBAL, false},

	// min

	{"min", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_VEC2, {TYPE_VEC2, TYPE_FLOAT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_VEC3, {TYPE_VEC3, TYPE_FLOAT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_VEC4, {TYPE_VEC4, TYPE_FLOAT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"min", TYPE_INT, {TYPE_INT, TYPE_INT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_IVEC2, {TYPE_IVEC2, TYPE_IVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_IVEC2, {TYPE_IVEC2, TYPE_INT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_IVEC3, {TYPE_IVEC3, TYPE_IVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_IVEC3, {TYPE_IVEC3, TYPE_INT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_IVEC4, {TYPE_IVEC4, TYPE_IVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_IVEC4, {TYPE_IVEC4, TYPE_INT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"min", TYPE_UINT, {TYPE_UINT, TYPE_UINT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_UVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_UVEC2, {TYPE_UVEC2, TYPE_UINT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_UVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_UVEC3, {TYPE_UVEC3, TYPE_UINT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_UVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"min", TYPE_UVEC4, {TYPE_UVEC4, TYPE_UINT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	// max

	{"max", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_VEC2, {TYPE_VEC2, TYPE_FLOAT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_VEC3, {TYPE_VEC3, TYPE_FLOAT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_VEC4, {TYPE_VEC4, TYPE_FLOAT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"max", TYPE_INT, {TYPE_INT, TYPE_INT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_IVEC2, {TYPE_IVEC2, TYPE_IVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_IVEC2, {TYPE_IVEC2, TYPE_INT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_IVEC3, {TYPE_IVEC3, TYPE_IVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_IVEC3, {TYPE_IVEC3, TYPE_INT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_IVEC4, {TYPE_IVEC4, TYPE_IVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_IVEC4, {TYPE_IVEC4, TYPE_INT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"max", TYPE_UINT, {TYPE_UINT, TYPE_UINT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_UVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_UVEC2, {TYPE_UVEC2, TYPE_UINT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_UVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_UVEC3, {TYPE_UVEC3, TYPE_UINT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_UVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"max", TYPE_UVEC4, {TYPE_UVEC4, TYPE_UINT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	// clamp

	{"clamp", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID},
		{"x", "minVal", "maxVal"}, TAG_GLOBAL, false},
	{"clamp", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},
	{"clamp", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},
	{"clamp", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},
	{"clamp", TYPE_VEC2, {TYPE_VEC2, TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},
	{"clamp", TYPE_VEC3, {TYPE_VEC3, TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},
	{"clamp", TYPE_VEC4, {TYPE_VEC4, TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},

	{"clamp", TYPE_INT, {TYPE_INT, TYPE_INT, TYPE_INT, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},
	{"clamp", TYPE_IVEC2, {TYPE_IVEC2, TYPE_IVEC2, TYPE_IVEC2, TYPE_VOID},
		{"x", "minVal", "maxVal"}, TAG_GLOBAL, false},
	{"clamp", TYPE_IVEC3, {TYPE_IVEC3, TYPE_IVEC3, TYPE_IVEC3, TYPE_VOID},
		{"x", "minVal", "maxVal"}, TAG_GLOBAL, false},
	{"clamp", TYPE_IVEC4, {TYPE_IVEC4, TYPE_IVEC4, TYPE_IVEC4, TYPE_VOID},
		{"x", "minVal", "maxVal"}, TAG_GLOBAL, false},
	{"clamp", TYPE_IVEC2, {TYPE_IVEC2, TYPE_INT, TYPE_INT, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},
	{"clamp", TYPE_IVEC3, {TYPE_IVEC3, TYPE_INT, TYPE_INT, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},
	{"clamp", TYPE_IVEC4, {TYPE_IVEC4, TYPE_INT, TYPE_INT, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},

	{"clamp", TYPE_UINT, {TYPE_UINT, TYPE_UINT, TYPE_UINT, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},
	{"clamp", TYPE_UVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID},
		{"x", "minVal", "maxVal"}, TAG_GLOBAL, false},
	{"clamp", TYPE_UVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID},
		{"x", "minVal", "maxVal"}, TAG_GLOBAL, false},
	{"clamp", TYPE_UVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID},
		{"x", "minVal", "maxVal"}, TAG_GLOBAL, false},
	{"clamp", TYPE_UVEC2, {TYPE_UVEC2, TYPE_UINT, TYPE_UINT, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},
	{"clamp", TYPE_UVEC3, {TYPE_UVEC3, TYPE_UINT, TYPE_UINT, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},
	{"clamp", TYPE_UVEC4, {TYPE_UVEC4, TYPE_UINT, TYPE_UINT, TYPE_VOID}, {"x", "minVal", "maxVal"},
		TAG_GLOBAL, false},

	// mix

	{"mix", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"a", "b", "value"},
		TAG_GLOBAL, false},
	{"mix", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_FLOAT, TYPE_VOID}, {"a", "b", "value"},
		TAG_GLOBAL, false},
	{"mix", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_BVEC2, TYPE_VOID}, {"a", "b", "value"},
		TAG_GLOBAL, false},
	{"mix", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b", "value"},
		TAG_GLOBAL, false},
	{"mix", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID}, {"a", "b", "value"},
		TAG_GLOBAL, false},
	{"mix", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_BVEC3, TYPE_VOID}, {"a", "b", "value"},
		TAG_GLOBAL, false},
	{"mix", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b", "value"},
		TAG_GLOBAL, false},
	{"mix", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID}, {"a", "b", "value"},
		TAG_GLOBAL, false},
	{"mix", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_BVEC4, TYPE_VOID}, {"a", "b", "value"},
		TAG_GLOBAL, false},
	{"mix", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b", "value"},
		TAG_GLOBAL, false},

	// step

	{"step", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"edge", "x"}, TAG_GLOBAL, false},
	{"step", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"edge", "x"}, TAG_GLOBAL, false},
	{"step", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"edge", "x"}, TAG_GLOBAL, false},
	{"step", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"edge", "x"}, TAG_GLOBAL, false},
	{"step", TYPE_VEC2, {TYPE_FLOAT, TYPE_VEC2, TYPE_VOID}, {"edge", "x"}, TAG_GLOBAL, false},
	{"step", TYPE_VEC3, {TYPE_FLOAT, TYPE_VEC3, TYPE_VOID}, {"edge", "x"}, TAG_GLOBAL, false},
	{"step", TYPE_VEC4, {TYPE_FLOAT, TYPE_VEC4, TYPE_VOID}, {"edge", "x"}, TAG_GLOBAL, false},

	// smoothstep

	{"smoothstep", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID},
		{"edge0", "edge1", "value"}, TAG_GLOBAL, false},
	{"smoothstep", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"edge0", "edge1", "value"}, TAG_GLOBAL, false},
	{"smoothstep", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VEC3, TYPE_VOID},
		{"edge0", "edge1", "value"}, TAG_GLOBAL, false},
	{"smoothstep", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VEC4, TYPE_VOID},
		{"edge0", "edge1", "value"}, TAG_GLOBAL, false},
	{"smoothstep", TYPE_VEC2, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VEC2, TYPE_VOID},
		{"edge0", "edge1", "value"}, TAG_GLOBAL, false},
	{"smoothstep", TYPE_VEC3, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VEC3, TYPE_VOID},
		{"edge0", "edge1", "value"}, TAG_GLOBAL, false},
	{"smoothstep", TYPE_VEC4, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VEC4, TYPE_VOID},
		{"edge0", "edge1", "value"}, TAG_GLOBAL, false},

	// isnan

	{"isnan", TYPE_BOOL, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"isnan", TYPE_BVEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"isnan", TYPE_BVEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"isnan", TYPE_BVEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// isinf

	{"isinf", TYPE_BOOL, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"isinf", TYPE_BVEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"isinf", TYPE_BVEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"isinf", TYPE_BVEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// floatBitsToInt

	{"floatBitsToInt", TYPE_INT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"floatBitsToInt", TYPE_IVEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"floatBitsToInt", TYPE_IVEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"floatBitsToInt", TYPE_IVEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// floatBitsToUint

	{"floatBitsToUint", TYPE_UINT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"floatBitsToUint", TYPE_UVEC2, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"floatBitsToUint", TYPE_UVEC3, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"floatBitsToUint", TYPE_UVEC4, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// intBitsToFloat

	{"intBitsToFloat", TYPE_FLOAT, {TYPE_INT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"intBitsToFloat", TYPE_VEC2, {TYPE_IVEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"intBitsToFloat", TYPE_VEC3, {TYPE_IVEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"intBitsToFloat", TYPE_VEC4, {TYPE_IVEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// uintBitsToFloat

	{"uintBitsToFloat", TYPE_FLOAT, {TYPE_UINT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"uintBitsToFloat", TYPE_VEC2, {TYPE_UVEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"uintBitsToFloat", TYPE_VEC3, {TYPE_UVEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"uintBitsToFloat", TYPE_VEC4, {TYPE_UVEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// Built-ins - geometric functions.
	// length

	{"length", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"length", TYPE_FLOAT, {TYPE_VEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"length", TYPE_FLOAT, {TYPE_VEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"length", TYPE_FLOAT, {TYPE_VEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// distance

	{"distance", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"distance", TYPE_FLOAT, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"distance", TYPE_FLOAT, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"distance", TYPE_FLOAT, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	// dot

	{"dot", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"dot", TYPE_FLOAT, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"dot", TYPE_FLOAT, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"dot", TYPE_FLOAT, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	// cross

	{"cross", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	// normalize

	{"normalize", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},
	{"normalize", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},
	{"normalize", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},
	{"normalize", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},

	// reflect

	{"reflect", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"I", "N"}, TAG_GLOBAL, false},
	{"reflect", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"I", "N"}, TAG_GLOBAL, false},
	{"reflect", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"I", "N"}, TAG_GLOBAL, false},

	// refract

	{"refract", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_FLOAT, TYPE_VOID}, {"I", "N", "eta"},
		TAG_GLOBAL, false},
	{"refract", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID}, {"I", "N", "eta"},
		TAG_GLOBAL, false},
	{"refract", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID}, {"I", "N", "eta"},
		TAG_GLOBAL, false},

	// faceforward

	{"faceforward", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"N", "I", "Nref"},
		TAG_GLOBAL, false},
	{"faceforward", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"N", "I", "Nref"},
		TAG_GLOBAL, false},
	{"faceforward", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"N", "I", "Nref"},
		TAG_GLOBAL, false},

	// matrixCompMult

	{"matrixCompMult", TYPE_MAT2, {TYPE_MAT2, TYPE_MAT2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"matrixCompMult", TYPE_MAT3, {TYPE_MAT3, TYPE_MAT3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"matrixCompMult", TYPE_MAT4, {TYPE_MAT4, TYPE_MAT4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	// outerProduct

	{"outerProduct", TYPE_MAT2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"c", "r"}, TAG_GLOBAL, false},
	{"outerProduct", TYPE_MAT3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"c", "r"}, TAG_GLOBAL, false},
	{"outerProduct", TYPE_MAT4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"c", "r"}, TAG_GLOBAL, false},

	// transpose

	{"transpose", TYPE_MAT2, {TYPE_MAT2, TYPE_VOID}, {"m"}, TAG_GLOBAL, false},
	{"transpose", TYPE_MAT3, {TYPE_MAT3, TYPE_VOID}, {"m"}, TAG_GLOBAL, false},
	{"transpose", TYPE_MAT4, {TYPE_MAT4, TYPE_VOID}, {"m"}, TAG_GLOBAL, false},

	// determinant

	{"determinant", TYPE_FLOAT, {TYPE_MAT2, TYPE_VOID}, {"m"}, TAG_GLOBAL, false},
	{"determinant", TYPE_FLOAT, {TYPE_MAT3, TYPE_VOID}, {"m"}, TAG_GLOBAL, false},
	{"determinant", TYPE_FLOAT, {TYPE_MAT4, TYPE_VOID}, {"m"}, TAG_GLOBAL, false},

	// inverse

	{"inverse", TYPE_MAT2, {TYPE_MAT2, TYPE_VOID}, {"m"}, TAG_GLOBAL, false},
	{"inverse", TYPE_MAT3, {TYPE_MAT3, TYPE_VOID}, {"m"}, TAG_GLOBAL, false},
	{"inverse", TYPE_MAT4, {TYPE_MAT4, TYPE_VOID}, {"m"}, TAG_GLOBAL, false},

	// lessThan

	{"lessThan", TYPE_BVEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"lessThan", TYPE_BVEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"lessThan", TYPE_BVEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"lessThan", TYPE_BVEC2, {TYPE_IVEC2, TYPE_IVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"lessThan", TYPE_BVEC3, {TYPE_IVEC3, TYPE_IVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"lessThan", TYPE_BVEC4, {TYPE_IVEC4, TYPE_IVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"lessThan", TYPE_BVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"lessThan", TYPE_BVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"lessThan", TYPE_BVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	// greaterThan

	{"greaterThan", TYPE_BVEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"greaterThan", TYPE_BVEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"greaterThan", TYPE_BVEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"greaterThan", TYPE_BVEC2, {TYPE_IVEC2, TYPE_IVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"greaterThan", TYPE_BVEC3, {TYPE_IVEC3, TYPE_IVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"greaterThan", TYPE_BVEC4, {TYPE_IVEC4, TYPE_IVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"greaterThan", TYPE_BVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"greaterThan", TYPE_BVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"greaterThan", TYPE_BVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	// lessThanEqual

	{"lessThanEqual", TYPE_BVEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"lessThanEqual", TYPE_BVEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"lessThanEqual", TYPE_BVEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"lessThanEqual", TYPE_BVEC2, {TYPE_IVEC2, TYPE_IVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},
	{"lessThanEqual", TYPE_BVEC3, {TYPE_IVEC3, TYPE_IVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},
	{"lessThanEqual", TYPE_BVEC4, {TYPE_IVEC4, TYPE_IVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},

	{"lessThanEqual", TYPE_BVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},
	{"lessThanEqual", TYPE_BVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},
	{"lessThanEqual", TYPE_BVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},

	// greaterThanEqual

	{"greaterThanEqual", TYPE_BVEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},
	{"greaterThanEqual", TYPE_BVEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},
	{"greaterThanEqual", TYPE_BVEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},

	{"greaterThanEqual", TYPE_BVEC2, {TYPE_IVEC2, TYPE_IVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},
	{"greaterThanEqual", TYPE_BVEC3, {TYPE_IVEC3, TYPE_IVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},
	{"greaterThanEqual", TYPE_BVEC4, {TYPE_IVEC4, TYPE_IVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},

	{"greaterThanEqual", TYPE_BVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},
	{"greaterThanEqual", TYPE_BVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},
	{"greaterThanEqual", TYPE_BVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL,
		false},

	// equal

	{"equal", TYPE_BVEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"equal", TYPE_BVEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"equal", TYPE_BVEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"equal", TYPE_BVEC2, {TYPE_IVEC2, TYPE_IVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"equal", TYPE_BVEC3, {TYPE_IVEC3, TYPE_IVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"equal", TYPE_BVEC4, {TYPE_IVEC4, TYPE_IVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"equal", TYPE_BVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"equal", TYPE_BVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"equal", TYPE_BVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"equal", TYPE_BVEC2, {TYPE_BVEC2, TYPE_BVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"equal", TYPE_BVEC3, {TYPE_BVEC3, TYPE_BVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"equal", TYPE_BVEC4, {TYPE_BVEC4, TYPE_BVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	// notEqual

	{"notEqual", TYPE_BVEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"notEqual", TYPE_BVEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"notEqual", TYPE_BVEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"notEqual", TYPE_BVEC2, {TYPE_IVEC2, TYPE_IVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"notEqual", TYPE_BVEC3, {TYPE_IVEC3, TYPE_IVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"notEqual", TYPE_BVEC4, {TYPE_IVEC4, TYPE_IVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"notEqual", TYPE_BVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"notEqual", TYPE_BVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"notEqual", TYPE_BVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	{"notEqual", TYPE_BVEC2, {TYPE_BVEC2, TYPE_BVEC2, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"notEqual", TYPE_BVEC3, {TYPE_BVEC3, TYPE_BVEC3, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},
	{"notEqual", TYPE_BVEC4, {TYPE_BVEC4, TYPE_BVEC4, TYPE_VOID}, {"a", "b"}, TAG_GLOBAL, false},

	// any

	{"any", TYPE_BOOL, {TYPE_BVEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"any", TYPE_BOOL, {TYPE_BVEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"any", TYPE_BOOL, {TYPE_BVEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// all

	{"all", TYPE_BOOL, {TYPE_BVEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"all", TYPE_BOOL, {TYPE_BVEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"all", TYPE_BOOL, {TYPE_BVEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// not

	{"not", TYPE_BVEC2, {TYPE_BVEC2, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"not", TYPE_BVEC3, {TYPE_BVEC3, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},
	{"not", TYPE_BVEC4, {TYPE_BVEC4, TYPE_VOID}, {"x"}, TAG_GLOBAL, false},

	// Built-ins: texture functions.
	// textureSize

	{"textureSize", TYPE_IVEC2, {TYPE_SAMPLER2D, TYPE_INT, TYPE_VOID}, {"sampler", "lod"},
		TAG_GLOBAL, false},
	{"textureSize", TYPE_IVEC2, {TYPE_ISAMPLER2D, TYPE_INT, TYPE_VOID}, {"sampler", "lod"},
		TAG_GLOBAL, false},
	{"textureSize", TYPE_IVEC2, {TYPE_USAMPLER2D, TYPE_INT, TYPE_VOID}, {"sampler", "lod"},
		TAG_GLOBAL, false},
	{"textureSize", TYPE_IVEC3, {TYPE_SAMPLER2DARRAY, TYPE_INT, TYPE_VOID}, {"sampler", "lod"},
		TAG_GLOBAL, false},
	{"textureSize", TYPE_IVEC3, {TYPE_ISAMPLER2DARRAY, TYPE_INT, TYPE_VOID}, {"sampler", "lod"},
		TAG_GLOBAL, false},
	{"textureSize", TYPE_IVEC3, {TYPE_USAMPLER2DARRAY, TYPE_INT, TYPE_VOID}, {"sampler", "lod"},
		TAG_GLOBAL, false},
	{"textureSize", TYPE_IVEC3, {TYPE_SAMPLER3D, TYPE_INT, TYPE_VOID}, {"sampler", "lod"},
		TAG_GLOBAL, false},
	{"textureSize", TYPE_IVEC3, {TYPE_ISAMPLER3D, TYPE_INT, TYPE_VOID}, {"sampler", "lod"},
		TAG_GLOBAL, false},
	{"textureSize", TYPE_IVEC3, {TYPE_USAMPLER3D, TYPE_INT, TYPE_VOID}, {"sampler", "lod"},
		TAG_GLOBAL, false},
	{"textureSize", TYPE_IVEC2, {TYPE_SAMPLERCUBE, TYPE_INT, TYPE_VOID}, {"sampler", "lod"},
		TAG_GLOBAL, false},
	{"textureSize", TYPE_IVEC2, {TYPE_SAMPLERCUBEARRAY, TYPE_INT, TYPE_VOID}, {"sampler", "lod"},
		TAG_GLOBAL, false},

	// texture

	{"texture", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC2, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC2, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"texture", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC2, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC2, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"texture", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC2, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC2, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"texture", TYPE_VEC4, {TYPE_SAMPLER2DARRAY, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_VEC4, {TYPE_SAMPLER2DARRAY, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"texture", TYPE_UVEC4, {TYPE_USAMPLER2DARRAY, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_UVEC4, {TYPE_USAMPLER2DARRAY, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"texture", TYPE_IVEC4, {TYPE_ISAMPLER2DARRAY, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_IVEC4, {TYPE_ISAMPLER2DARRAY, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"texture", TYPE_VEC4, {TYPE_SAMPLER3D, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_VEC4, {TYPE_SAMPLER3D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"texture", TYPE_UVEC4, {TYPE_USAMPLER3D, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_UVEC4, {TYPE_USAMPLER3D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"texture", TYPE_IVEC4, {TYPE_ISAMPLER3D, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_IVEC4, {TYPE_ISAMPLER3D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"texture", TYPE_VEC4, {TYPE_SAMPLERCUBE, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_VEC4, {TYPE_SAMPLERCUBE, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"texture", TYPE_VEC4, {TYPE_SAMPLERCUBEARRAY, TYPE_VEC4, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_VEC4, {TYPE_SAMPLERCUBEARRAY, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"texture", TYPE_VEC4, {TYPE_SAMPLEREXT, TYPE_VEC2, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"texture", TYPE_VEC4, {TYPE_SAMPLEREXT, TYPE_VEC2, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},

	// textureProj

	{"textureProj", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"textureProj", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC4, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"textureProj", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"textureProj", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"textureProj", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"textureProj", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC4, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"textureProj", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"textureProj", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"textureProj", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"textureProj", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC4, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"textureProj", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"textureProj", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"textureProj", TYPE_VEC4, {TYPE_SAMPLER3D, TYPE_VEC4, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"textureProj", TYPE_VEC4, {TYPE_SAMPLER3D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"textureProj", TYPE_IVEC4, {TYPE_ISAMPLER3D, TYPE_VEC4, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"textureProj", TYPE_IVEC4, {TYPE_ISAMPLER3D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},
	{"textureProj", TYPE_UVEC4, {TYPE_USAMPLER3D, TYPE_VEC4, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, false},
	{"textureProj", TYPE_UVEC4, {TYPE_USAMPLER3D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "bias"}, TAG_GLOBAL, false},

	// textureLod

	{"textureLod", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC2, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureLod", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC2, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureLod", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC2, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureLod", TYPE_VEC4, {TYPE_SAMPLER2DARRAY, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureLod", TYPE_IVEC4, {TYPE_ISAMPLER2DARRAY, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureLod", TYPE_UVEC4, {TYPE_USAMPLER2DARRAY, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureLod", TYPE_VEC4, {TYPE_SAMPLER3D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureLod", TYPE_IVEC4, {TYPE_ISAMPLER3D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureLod", TYPE_UVEC4, {TYPE_USAMPLER3D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureLod", TYPE_VEC4, {TYPE_SAMPLERCUBE, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureLod", TYPE_VEC4, {TYPE_SAMPLERCUBEARRAY, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},

	// texelFetch

	{"texelFetch", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_IVEC2, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"texelFetch", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_IVEC2, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"texelFetch", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_IVEC2, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"texelFetch", TYPE_VEC4, {TYPE_SAMPLER2DARRAY, TYPE_IVEC3, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"texelFetch", TYPE_IVEC4, {TYPE_ISAMPLER2DARRAY, TYPE_IVEC3, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"texelFetch", TYPE_UVEC4, {TYPE_USAMPLER2DARRAY, TYPE_IVEC3, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"texelFetch", TYPE_VEC4, {TYPE_SAMPLER3D, TYPE_IVEC3, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"texelFetch", TYPE_IVEC4, {TYPE_ISAMPLER3D, TYPE_IVEC3, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"texelFetch", TYPE_UVEC4, {TYPE_USAMPLER3D, TYPE_IVEC3, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},

	// textureProjLod

	{"textureProjLod", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureProjLod", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureProjLod", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureProjLod", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureProjLod", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC3, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureProjLod", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureProjLod", TYPE_VEC4, {TYPE_SAMPLER3D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureProjLod", TYPE_IVEC4, {TYPE_ISAMPLER3D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},
	{"textureProjLod", TYPE_UVEC4, {TYPE_USAMPLER3D, TYPE_VEC4, TYPE_FLOAT, TYPE_VOID},
		{"sampler", "coords", "lod"}, TAG_GLOBAL, false},

	// textureGrad

	{"textureGrad", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC2, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureGrad", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC2, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureGrad", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC2, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureGrad", TYPE_VEC4, {TYPE_SAMPLER2DARRAY, TYPE_VEC3, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureGrad", TYPE_IVEC4, {TYPE_ISAMPLER2DARRAY, TYPE_VEC3, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureGrad", TYPE_UVEC4, {TYPE_USAMPLER2DARRAY, TYPE_VEC3, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureGrad", TYPE_VEC4, {TYPE_SAMPLER3D, TYPE_VEC3, TYPE_VEC3, TYPE_VEC3, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureGrad", TYPE_IVEC4, {TYPE_ISAMPLER3D, TYPE_VEC3, TYPE_VEC3, TYPE_VEC3, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureGrad", TYPE_UVEC4, {TYPE_USAMPLER3D, TYPE_VEC3, TYPE_VEC3, TYPE_VEC3, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureGrad", TYPE_VEC4, {TYPE_SAMPLERCUBE, TYPE_VEC3, TYPE_VEC3, TYPE_VEC3, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureGrad", TYPE_VEC4, {TYPE_SAMPLERCUBEARRAY, TYPE_VEC4, TYPE_VEC3, TYPE_VEC3, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},

	// textureProjGrad

	{"textureProjGrad", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC3, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureProjGrad", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC4, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureProjGrad", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC3, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureProjGrad", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC4, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureProjGrad", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC3, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureProjGrad", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC4, TYPE_VEC2, TYPE_VEC2, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureProjGrad", TYPE_VEC4, {TYPE_SAMPLER3D, TYPE_VEC4, TYPE_VEC3, TYPE_VEC3, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureProjGrad", TYPE_IVEC4, {TYPE_ISAMPLER3D, TYPE_VEC4, TYPE_VEC3, TYPE_VEC3, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},
	{"textureProjGrad", TYPE_UVEC4, {TYPE_USAMPLER3D, TYPE_VEC4, TYPE_VEC3, TYPE_VEC3, TYPE_VOID},
		{"sampler", "coords", "dPdx", "dPdy"}, TAG_GLOBAL, false},

	// textureGather

	{"textureGather", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC2, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, true},
	{"textureGather", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC2, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, true},
	{"textureGather", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC2, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, true},
	{"textureGather", TYPE_VEC4, {TYPE_SAMPLER2D, TYPE_VEC2, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "comp"}, TAG_GLOBAL, true},
	{"textureGather", TYPE_IVEC4, {TYPE_ISAMPLER2D, TYPE_VEC2, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "comp"}, TAG_GLOBAL, true},
	{"textureGather", TYPE_UVEC4, {TYPE_USAMPLER2D, TYPE_VEC2, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "comp"}, TAG_GLOBAL, true},
	{"textureGather", TYPE_VEC4, {TYPE_SAMPLER2DARRAY, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, true},
	{"textureGather", TYPE_IVEC4, {TYPE_ISAMPLER2DARRAY, TYPE_VEC3, TYPE_VOID},
		{"sampler", "coords"}, TAG_GLOBAL, true},
	{"textureGather", TYPE_UVEC4, {TYPE_USAMPLER2DARRAY, TYPE_VEC3, TYPE_VOID},
		{"sampler", "coords"}, TAG_GLOBAL, true},
	{"textureGather", TYPE_VEC4, {TYPE_SAMPLER2DARRAY, TYPE_VEC3, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "comp"}, TAG_GLOBAL, true},
	{"textureGather", TYPE_IVEC4, {TYPE_ISAMPLER2DARRAY, TYPE_VEC3, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "comp"}, TAG_GLOBAL, true},
	{"textureGather", TYPE_UVEC4, {TYPE_USAMPLER2DARRAY, TYPE_VEC3, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "comp"}, TAG_GLOBAL, true},
	{"textureGather", TYPE_VEC4, {TYPE_SAMPLERCUBE, TYPE_VEC3, TYPE_VOID}, {"sampler", "coords"},
		TAG_GLOBAL, true},
	{"textureGather", TYPE_VEC4, {TYPE_SAMPLERCUBE, TYPE_VEC3, TYPE_INT, TYPE_VOID},
		{"sampler", "coords", "comp"}, TAG_GLOBAL, true},

	// textureQueryLod

	{"textureQueryLod", TYPE_VEC2, {TYPE_SAMPLER2D, TYPE_VEC2}, {"sampler", "coords"}, TAG_GLOBAL,
		true},
	{"textureQueryLod", TYPE_VEC2, {TYPE_ISAMPLER2D, TYPE_VEC2}, {"sampler", "coords"}, TAG_GLOBAL,
		true},
	{"textureQueryLod", TYPE_VEC2, {TYPE_USAMPLER2D, TYPE_VEC2}, {"sampler", "coords"}, TAG_GLOBAL,
		true},
	{"textureQueryLod", TYPE_VEC2, {TYPE_SAMPLER2DARRAY, TYPE_VEC2}, {"sampler", "coords"},
		TAG_GLOBAL, true},
	{"textureQueryLod", TYPE_VEC2, {TYPE_ISAMPLER2DARRAY, TYPE_VEC2}, {"sampler", "coords"},
		TAG_GLOBAL, true},
	{"textureQueryLod", TYPE_VEC2, {TYPE_USAMPLER2DARRAY, TYPE_VEC2}, {"sampler", "coords"},
		TAG_GLOBAL, true},
	{"textureQueryLod", TYPE_VEC2, {TYPE_SAMPLER3D, TYPE_VEC3}, {"sampler", "coords"}, TAG_GLOBAL,
		true},
	{"textureQueryLod", TYPE_VEC2, {TYPE_ISAMPLER3D, TYPE_VEC3}, {"sampler", "coords"}, TAG_GLOBAL,
		true},
	{"textureQueryLod", TYPE_VEC2, {TYPE_USAMPLER3D, TYPE_VEC3}, {"sampler", "coords"}, TAG_GLOBAL,
		true},
	{"textureQueryLod", TYPE_VEC2, {TYPE_SAMPLERCUBE, TYPE_VEC3}, {"sampler", "coords"}, TAG_GLOBAL,
		true},

	// textureQueryLevels

	{"textureQueryLevels", TYPE_INT, {TYPE_SAMPLER2D}, {"sampler"}, TAG_GLOBAL, true},
	{"textureQueryLevels", TYPE_INT, {TYPE_ISAMPLER2D}, {"sampler"}, TAG_GLOBAL, true},
	{"textureQueryLevels", TYPE_INT, {TYPE_USAMPLER2D}, {"sampler"}, TAG_GLOBAL, true},
	{"textureQueryLevels", TYPE_INT, {TYPE_SAMPLER2DARRAY}, {"sampler"}, TAG_GLOBAL, true},
	{"textureQueryLevels", TYPE_INT, {TYPE_ISAMPLER2DARRAY}, {"sampler"}, TAG_GLOBAL, true},
	{"textureQueryLevels", TYPE_INT, {TYPE_USAMPLER2DARRAY}, {"sampler"}, TAG_GLOBAL, true},
	{"textureQueryLevels", TYPE_INT, {TYPE_SAMPLER3D}, {"sampler"}, TAG_GLOBAL, true},
	{"textureQueryLevels", TYPE_INT, {TYPE_ISAMPLER3D}, {"sampler"}, TAG_GLOBAL, true},
	{"textureQueryLevels", TYPE_INT, {TYPE_USAMPLER3D}, {"sampler"}, TAG_GLOBAL, true},
	{"textureQueryLevels", TYPE_INT, {TYPE_SAMPLERCUBE}, {"sampler"}, TAG_GLOBAL, true},

	// dFdx

	{"dFdx", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},
	{"dFdx", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},
	{"dFdx", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},
	{"dFdx", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},

	// dFdxCoarse

	{"dFdxCoarse", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"dFdxCoarse", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"dFdxCoarse", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"dFdxCoarse", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},

	// dFdxFine

	{"dFdxFine", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"dFdxFine", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"dFdxFine", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},

	{"dFdxFine", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},

	// dFdy

	{"dFdy", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},
	{"dFdy", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},
	{"dFdy", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},
	{"dFdy", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},

	// dFdyCoarse

	{"dFdyCoarse", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"dFdyCoarse", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"dFdyCoarse", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"dFdyCoarse", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},

	// dFdyFine

	{"dFdyFine", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"dFdyFine", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"dFdyFine", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"dFdyFine", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},

	// fwidth

	{"fwidth", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},
	{"fwidth", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},
	{"fwidth", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},
	{"fwidth", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"p"}, TAG_GLOBAL, false},

	// fwidthCoarse

	{"fwidthCoarse", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"fwidthCoarse", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"fwidthCoarse", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"fwidthCoarse", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},

	// fwidthFine

	{"fwidthFine", TYPE_FLOAT, {TYPE_FLOAT, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"fwidthFine", TYPE_VEC2, {TYPE_VEC2, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"fwidthFine", TYPE_VEC3, {TYPE_VEC3, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},
	{"fwidthFine", TYPE_VEC4, {TYPE_VEC4, TYPE_VOID}, {"p"}, TAG_GLOBAL, true},

	// Sub-functions.
	// array

	{"length", TYPE_INT, {TYPE_VOID}, {""}, TAG_ARRAY, false},

	// Modern functions.
	// fma

	{"fma", TYPE_FLOAT, {TYPE_FLOAT, TYPE_FLOAT, TYPE_FLOAT, TYPE_VOID}, {"a", "b", "c"},
		TAG_GLOBAL, true},
	{"fma", TYPE_VEC2, {TYPE_VEC2, TYPE_VEC2, TYPE_VEC2, TYPE_VOID}, {"a", "b", "c"}, TAG_GLOBAL,
		true},
	{"fma", TYPE_VEC3, {TYPE_VEC3, TYPE_VEC3, TYPE_VEC3, TYPE_VOID}, {"a", "b", "c"}, TAG_GLOBAL,
		true},
	{"fma", TYPE_VEC4, {TYPE_VEC4, TYPE_VEC4, TYPE_VEC4, TYPE_VOID}, {"a", "b", "c"}, TAG_GLOBAL,
		true},

	// Packing/Unpacking functions.

	{"packHalf2x16", TYPE_UINT, {TYPE_VEC2, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},
	{"packUnorm2x16", TYPE_UINT, {TYPE_VEC2, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},
	{"packSnorm2x16", TYPE_UINT, {TYPE_VEC2, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},
	{"packUnorm4x8", TYPE_UINT, {TYPE_VEC4, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},
	{"packSnorm4x8", TYPE_UINT, {TYPE_VEC4, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},

	{"unpackHalf2x16", TYPE_VEC2, {TYPE_UINT, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},
	{"unpackUnorm2x16", TYPE_VEC2, {TYPE_UINT, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},
	{"unpackSnorm2x16", TYPE_VEC2, {TYPE_UINT, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},
	{"unpackUnorm4x8", TYPE_VEC4, {TYPE_UINT, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},
	{"unpackSnorm4x8", TYPE_VEC4, {TYPE_UINT, TYPE_VOID}, {"v"}, TAG_GLOBAL, false},

	// bitfieldExtract

	{"bitfieldExtract", TYPE_INT, {TYPE_INT, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"value", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldExtract", TYPE_IVEC2, {TYPE_IVEC2, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"value", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldExtract", TYPE_IVEC3, {TYPE_IVEC3, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"value", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldExtract", TYPE_IVEC4, {TYPE_IVEC4, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"value", "offset", "bits"}, TAG_GLOBAL, true},

	{"bitfieldExtract", TYPE_UINT, {TYPE_UINT, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"value", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldExtract", TYPE_UVEC2, {TYPE_UVEC2, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"value", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldExtract", TYPE_UVEC3, {TYPE_UVEC3, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"value", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldExtract", TYPE_UVEC4, {TYPE_UVEC4, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"value", "offset", "bits"}, TAG_GLOBAL, true},

	// bitfieldInsert

	{"bitfieldInsert", TYPE_INT, {TYPE_INT, TYPE_INT, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"base", "insert", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldInsert", TYPE_IVEC2, {TYPE_IVEC2, TYPE_IVEC2, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"base", "insert", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldInsert", TYPE_IVEC3, {TYPE_IVEC3, TYPE_IVEC3, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"base", "insert", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldInsert", TYPE_IVEC4, {TYPE_IVEC4, TYPE_IVEC4, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"base", "insert", "offset", "bits"}, TAG_GLOBAL, true},

	{"bitfieldInsert", TYPE_UINT, {TYPE_UINT, TYPE_UINT, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"base", "insert", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldInsert", TYPE_UVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"base", "insert", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldInsert", TYPE_UVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"base", "insert", "offset", "bits"}, TAG_GLOBAL, true},
	{"bitfieldInsert", TYPE_UVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"base", "insert", "offset", "bits"}, TAG_GLOBAL, true},

	// bitfieldReverse

	{"bitfieldReverse", TYPE_INT, {TYPE_INT, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitfieldReverse", TYPE_IVEC2, {TYPE_IVEC2, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitfieldReverse", TYPE_IVEC3, {TYPE_IVEC3, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitfieldReverse", TYPE_IVEC4, {TYPE_IVEC4, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},

	{"bitfieldReverse", TYPE_UINT, {TYPE_UINT, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitfieldReverse", TYPE_UVEC2, {TYPE_UVEC2, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitfieldReverse", TYPE_UVEC3, {TYPE_UVEC3, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitfieldReverse", TYPE_UVEC4, {TYPE_UVEC4, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},

	// bitCount

	{"bitCount", TYPE_INT, {TYPE_INT, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitCount", TYPE_IVEC2, {TYPE_IVEC2, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitCount", TYPE_IVEC3, {TYPE_IVEC3, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitCount", TYPE_IVEC4, {TYPE_IVEC4, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},

	{"bitCount", TYPE_UINT, {TYPE_UINT, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitCount", TYPE_UVEC2, {TYPE_UVEC2, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitCount", TYPE_UVEC3, {TYPE_UVEC3, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"bitCount", TYPE_UVEC4, {TYPE_UVEC4, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},

	// findLSB

	{"findLSB", TYPE_INT, {TYPE_INT, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findLSB", TYPE_IVEC2, {TYPE_IVEC2, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findLSB", TYPE_IVEC3, {TYPE_IVEC3, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findLSB", TYPE_IVEC4, {TYPE_IVEC4, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},

	{"findLSB", TYPE_UINT, {TYPE_UINT, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findLSB", TYPE_UVEC2, {TYPE_UVEC2, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findLSB", TYPE_UVEC3, {TYPE_UVEC3, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findLSB", TYPE_UVEC4, {TYPE_UVEC4, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},

	// findMSB

	{"findMSB", TYPE_INT, {TYPE_INT, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findMSB", TYPE_IVEC2, {TYPE_IVEC2, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findMSB", TYPE_IVEC3, {TYPE_IVEC3, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findMSB", TYPE_IVEC4, {TYPE_IVEC4, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},

	{"findMSB", TYPE_UINT, {TYPE_UINT, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findMSB", TYPE_UVEC2, {TYPE_UVEC2, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findMSB", TYPE_UVEC3, {TYPE_UVEC3, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},
	{"findMSB", TYPE_UVEC4, {TYPE_UVEC4, TYPE_VOID}, {"value"}, TAG_GLOBAL, true},

	// umulExtended

	{"umulExtended", TYPE_VOID, {TYPE_UINT, TYPE_UINT, TYPE_UINT, TYPE_UINT, TYPE_VOID},
		{"x", "y", "msb", "lsb"}, TAG_GLOBAL, true},
	{"umulExtended", TYPE_VOID, {TYPE_UVEC2, TYPE_UVEC2, TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID},
		{"x", "y", "msb", "lsb"}, TAG_GLOBAL, true},
	{"umulExtended", TYPE_VOID, {TYPE_UVEC3, TYPE_UVEC3, TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID},
		{"x", "y", "msb", "lsb"}, TAG_GLOBAL, true},
	{"umulExtended", TYPE_VOID, {TYPE_UVEC4, TYPE_UVEC4, TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID},
		{"x", "y", "msb", "lsb"}, TAG_GLOBAL, true},

	// imulExtended

	{"imulExtended", TYPE_VOID, {TYPE_INT, TYPE_INT, TYPE_INT, TYPE_INT, TYPE_VOID},
		{"x", "y", "msb", "lsb"}, TAG_GLOBAL, true},
	{"imulExtended", TYPE_VOID, {TYPE_IVEC2, TYPE_IVEC2, TYPE_IVEC2, TYPE_IVEC2, TYPE_VOID},
		{"x", "y", "msb", "lsb"}, TAG_GLOBAL, true},
	{"imulExtended", TYPE_VOID, {TYPE_IVEC3, TYPE_IVEC3, TYPE_IVEC3, TYPE_IVEC3, TYPE_VOID},
		{"x", "y", "msb", "lsb"}, TAG_GLOBAL, true},
	{"imulExtended", TYPE_VOID, {TYPE_IVEC4, TYPE_IVEC4, TYPE_IVEC4, TYPE_IVEC4, TYPE_VOID},
		{"x", "y", "msb", "lsb"}, TAG_GLOBAL, true},

	// uaddCarry

	{"uaddCarry", TYPE_UINT, {TYPE_UINT, TYPE_UINT, TYPE_UINT, TYPE_VOID}, {"x", "y", "carry"},
		TAG_GLOBAL, true},
	{"uaddCarry", TYPE_UVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID}, {"x", "y", "carry"},
		TAG_GLOBAL, true},
	{"uaddCarry", TYPE_UVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID}, {"x", "y", "carry"},
		TAG_GLOBAL, true},
	{"uaddCarry", TYPE_UVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID}, {"x", "y", "carry"},
		TAG_GLOBAL, true},

	// usubBorrow

	{"usubBorrow", TYPE_UINT, {TYPE_UINT, TYPE_UINT, TYPE_UINT, TYPE_VOID}, {"x", "y", "borrow"},
		TAG_GLOBAL, true},
	{"usubBorrow", TYPE_UVEC2, {TYPE_UVEC2, TYPE_UVEC2, TYPE_UVEC2, TYPE_VOID},
		{"x", "y", "borrow"}, TAG_GLOBAL, true},
	{"usubBorrow", TYPE_UVEC3, {TYPE_UVEC3, TYPE_UVEC3, TYPE_UVEC3, TYPE_VOID},
		{"x", "y", "borrow"}, TAG_GLOBAL, true},
	{"usubBorrow", TYPE_UVEC4, {TYPE_UVEC4, TYPE_UVEC4, TYPE_UVEC4, TYPE_VOID},
		{"x", "y", "borrow"}, TAG_GLOBAL, true},

	// ldexp

	{"ldexp", TYPE_FLOAT, {TYPE_FLOAT, TYPE_INT, TYPE_VOID}, {"x", "exp"}, TAG_GLOBAL, true},
	{"ldexp", TYPE_VEC2, {TYPE_VEC2, TYPE_IVEC2, TYPE_VOID}, {"x", "exp"}, TAG_GLOBAL, true},
	{"ldexp", TYPE_VEC3, {TYPE_VEC3, TYPE_IVEC3, TYPE_VOID}, {"x", "exp"}, TAG_GLOBAL, true},
	{"ldexp", TYPE_VEC4, {TYPE_VEC4, TYPE_IVEC4, TYPE_VOID}, {"x", "exp"}, TAG_GLOBAL, true},

	// frexp

	{"frexp", TYPE_FLOAT, {TYPE_FLOAT, TYPE_INT, TYPE_VOID}, {"x", "exp"}, TAG_GLOBAL, true},
	{"frexp", TYPE_VEC2, {TYPE_VEC2, TYPE_IVEC2, TYPE_VOID}, {"x", "exp"}, TAG_GLOBAL, true},
	{"frexp", TYPE_VEC3, {TYPE_VEC3, TYPE_IVEC3, TYPE_VOID}, {"x", "exp"}, TAG_GLOBAL, true},
	{"frexp", TYPE_VEC4, {TYPE_VEC4, TYPE_IVEC4, TYPE_VOID}, {"x", "exp"}, TAG_GLOBAL, true},

	{nullptr, TYPE_VOID, {TYPE_VOID}, {""}, TAG_GLOBAL, false}};

static HashSet<String> global_func_set;

const ShaderLanguage::BuiltinFuncOutArgs ShaderLanguage::builtin_func_out_args[] = {
	{"modf", {1, -1}}, {"umulExtended", {2, 3}}, {"imulExtended", {2, 3}}, {"uaddCarry", {2, -1}},
	{"usubBorrow", {2, -1}}, {"ldexp", {1, -1}}, {"frexp", {1, -1}}, {nullptr, {0, -1}}};

const ShaderLanguage::BuiltinFuncConstArgs ShaderLanguage::builtin_func_const_args[] = {
	{"textureGather", {2, 0, 3}}, {nullptr, {0, 0, 0}}};

const char* const ShaderLanguage::frag_only_func_defs[] = {"dFdx",
	"dFdxCoarse", "dFdxFine", "dFdy", "dFdyCoarse", "dFdyFine", "fwidth",
	"fwidthCoarse", "fwidthFine", "textureQueryLod", nullptr};

bool ShaderLanguage::is_const_suffix_lut_initialized = false;

bool ShaderLanguage::_validate_function_call(BlockNode* p_block,
	const FunctionInfo& p_function_info, OperatorNode* p_func, DataType* r_ret_type,
	String* r_ret_type_str, bool* r_is_custom_function)
{
	ERR_FAIL_COND_V(p_func->op != OP_CALL && p_func->op != OP_CONSTRUCT, false);

	Vector<DataType> args;
	Vector<String> args2;
	Vector<int> args3;

	ERR_FAIL_COND_V(p_func->arguments[0]->type != Node::NODE_TYPE_VARIABLE, false);

	String name = static_cast<VariableNode*>(p_func->arguments[0])->name;
	String rname = static_cast<VariableNode*>(p_func->arguments[0])->rname;

	for (int i = 1; i < p_func->arguments.size(); i++) {
		args.push_back(p_func->arguments[i]->get_datatype());
		args2.push_back(p_func->arguments[i]->get_datatype_name());
		args3.push_back(p_func->arguments[i]->get_array_size());
	}

	int argcount = args.size();

	if (stages) {
		// Stage functions can be used in custom functions as well, that why need to check them all.
		for (const KeyValue<String, FunctionInfo>& E : *stages) {
			if (E.value.first.second.has(name)) {
				// Stage-based function.
				const StageFunctionInfo& sf = E.value.first.second[name];
				if (argcount != sf.first.size()) {
					_set_error(vformat(RTR("Invalid number of arguments when calling stage "
										   "function '%s', which expects %d argument(s)."),
						String(name), sf.first.size()));
					return false;
				}
				// Validate arguments.
				for (int i = 0; i < argcount; i++) {
					if (args[i] != sf.first[i].second) {
						_set_error(vformat(RTR("Invalid argument type when calling stage function "
											   "'%s', type expected is '%s'."),
							String(name), get_datatype_name(sf.first[i].second)));
						return false;
					}
				}

				if (r_ret_type) {
					*r_ret_type = sf.second.first;
				}
				if (r_ret_type_str) {
					*r_ret_type_str = "";
				}
				return true;
			}
		}
	}

	bool failed_builtin = false;
	bool unsupported_builtin = false;
	int builtin_idx = 0;

	if (argcount <= 4) {
		// Test builtins.
		int idx = 0;
		int full_match_index = 0;

		while (builtin_func_defs[idx].name) {
			if (completion_class != builtin_func_defs[idx].tag) {
				idx++;
				continue;
			}

			if (name == builtin_func_defs[idx].name) {
				bool fail = false;

				for (int i = 0; i < argcount; i++) {
					if (args[i] != builtin_func_defs[idx].args[i]) {
						fail = true;
						break;
					}
				}

				if (!fail) {
					// Full match.
					full_match_index = idx;
					break;
				}
			}

			idx++;
		}
		idx = full_match_index;

		while (builtin_func_defs[idx].name) {
			if (completion_class != builtin_func_defs[idx].tag) {
				idx++;
				continue;
			}

			if (name == builtin_func_defs[idx].name) {
				failed_builtin = true;
				bool fail = false;
				for (int i = 0; i < argcount; i++) {
					if (p_func->arguments[i + 1]->type == Node::NODE_TYPE_ARRAY) {
						const ArrayNode* anode =
							static_cast<const ArrayNode*>(p_func->arguments[i + 1]);
						if (anode->call_expression == nullptr && !anode->is_indexed()) {
							fail = true;
							break;
						}
					}
					if (get_scalar_type(args[i]) == args[i] &&
						p_func->arguments[i + 1]->type == Node::NODE_TYPE_CONSTANT &&
						convert_constant(static_cast<ConstantNode*>(p_func->arguments[i + 1]),
							builtin_func_defs[idx].args[i])) {
						// All good, but needs implicit conversion later.
					}
					else if (args[i] != builtin_func_defs[idx].args[i]) {
						fail = true;
						break;
					}
				}

				if (!fail) {
					if (Renderer::is_low_end()) {
						if (builtin_func_defs[idx].high_end) {
							fail = true;
							unsupported_builtin = true;
							builtin_idx = idx;
						}
					}
				}

				if (!fail && argcount < 4 && builtin_func_defs[idx].args[argcount] != TYPE_VOID) {
					fail = true; // Make sure the number of arguments matches.
				}

				if (!fail) {
					{
						int constarg_idx = 0;
						while (builtin_func_const_args[constarg_idx].first) {
							if (String(name) == builtin_func_const_args[constarg_idx].first) {
								int arg = builtin_func_const_args[constarg_idx].second[0] + 1;
								if (p_func->arguments.size() <= arg) {
									break;
								}

								int min = builtin_func_const_args[constarg_idx].second[1];
								int max = builtin_func_const_args[constarg_idx].second[2];

								bool error = false;
								Vector<Scalar> values = _get_node_values(
									p_block, p_function_info, p_func->arguments[arg]);
								if (p_func->arguments[arg]->get_datatype() == TYPE_INT &&
									!values.is_empty()) {
									if (values[0].sint < min || values[0].sint > max) {
										error = true;
									}
								}
								else {
									error = true;
								}

								if (error) {
									_set_error(vformat(
										RTR("Expected integer constant within [%d..%d] range."),
										min, max));
									return false;
								}
							}
							constarg_idx++;
						}
					}

					// Make sure it's not an out argument used in the wrong way.
					int outarg_idx = 0;
					while (builtin_func_out_args[outarg_idx].first) {
						if (String(name) == builtin_func_out_args[outarg_idx].first) {
							for (int arg = 0; arg < BUILTIN_FUNC_OUT_MAX_ARGS; arg++) {
								int arg_idx = builtin_func_out_args[outarg_idx].second[arg];
								if (arg_idx == -1) {
									break;
								}
								if (arg_idx < argcount) {
									if (p_func->arguments[arg_idx + 1]->type !=
											Node::NODE_TYPE_VARIABLE &&
										p_func->arguments[arg_idx + 1]->type !=
											Node::NODE_TYPE_MEMBER &&
										p_func->arguments[arg_idx + 1]->type !=
											Node::NODE_TYPE_ARRAY) {
										_set_error(vformat(RTR("Argument %d of function '%s' is "
															   "not a variable, array, or member."),
											arg_idx + 1, String(name)));
										return false;
									}

									if (p_func->arguments[arg_idx + 1]->type ==
										Node::NODE_TYPE_ARRAY) {
										ArrayNode* mn =
											static_cast<ArrayNode*>(p_func->arguments[arg_idx + 1]);
										if (mn->is_const) {
											fail = true;
										}
									}
									else if (p_func->arguments[arg_idx + 1]->type ==
											   Node::NODE_TYPE_MEMBER) {
										MemberNode* mn = static_cast<MemberNode*>(
											p_func->arguments[arg_idx + 1]);
										if (mn->basetype_const) {
											fail = true;
										}
									}
									else { // TYPE_VARIABLE
										VariableNode* vn = static_cast<VariableNode*>(
											p_func->arguments[arg_idx + 1]);
										if (vn->is_const) {
											fail = true;
										}
										else {
											String varname = vn->name;
											if (shader->uniforms.has(varname)) {
												fail = true;
											}
											else {
												if (shader->varyings.has(varname)) {
													_set_error(
														vformat(RTR("Varyings cannot be passed for "
																	"the '%s' parameter."),
															"out"));
													return false;
												}
												if (p_function_info.first.first.has(varname)) {
													BuiltInInfo info =
														p_function_info.first.first[varname];
													if (info.first.second) {
														fail = true;
													}
												}
											}
										}
									}
									if (fail) {
										_set_error(vformat(RTR("A constant value cannot be passed "
															   "for the '%s' parameter."),
											"out"));
										return false;
									}

									String var_name;
									if (p_func->arguments[arg_idx + 1]->type ==
										Node::NODE_TYPE_ARRAY) {
										var_name = static_cast<const ArrayNode*>(
											p_func->arguments[arg_idx + 1])
													   ->name;
									}
									else if (p_func->arguments[arg_idx + 1]->type ==
											   Node::NODE_TYPE_MEMBER) {
										Node* n = static_cast<const MemberNode*>(
											p_func->arguments[arg_idx + 1])
													  ->owner;
										while (n->type == Node::NODE_TYPE_MEMBER) {
											n = static_cast<const MemberNode*>(n)->owner;
										}
										if (n->type != Node::NODE_TYPE_VARIABLE &&
											n->type != Node::NODE_TYPE_ARRAY) {
											_set_error(
												vformat(RTR("Argument %d of function '%s' is not a "
															"variable, array, or member."),
													arg_idx + 1, String(name)));
											return false;
										}
										if (n->type == Node::NODE_TYPE_VARIABLE) {
											var_name = static_cast<const VariableNode*>(n)->name;
										}
										else { // TYPE_ARRAY
											var_name = static_cast<const ArrayNode*>(n)->name;
										}
									}
									else { // TYPE_VARIABLE
										var_name = static_cast<const VariableNode*>(
											p_func->arguments[arg_idx + 1])
													   ->name;
									}
									const BlockNode* b = p_block;
									bool valid = false;
									while (b) {
										if (b->variables.has(var_name) ||
											p_function_info.first.first.has(var_name)) {
											valid = true;
											break;
										}
										if (b->parent_function) {
											for (int i = 0;
												 i < b->parent_function->func_arguments.size(); i++) {
												if (b->parent_function->func_arguments[i].name ==
													var_name) {
													valid = true;
													break;
												}
											}
										}
										b = b->parent_block;
									}

									if (!valid) {
										_set_error(
											vformat(RTR("Argument %d of function '%s' can only "
														"take a local variable, array, or member."),
												arg_idx + 1, String(name)));
										return false;
									}
								}
							}
						}
						outarg_idx++;
					}
					// Implicitly convert values if possible.
					for (int i = 0; i < argcount; i++) {
						if (get_scalar_type(args[i]) != args[i] ||
							args[i] == builtin_func_defs[idx].args[i] ||
							p_func->arguments[i + 1]->type != Node::NODE_TYPE_CONSTANT) {
							// Can't do implicit conversion here.
							continue;
						}

						// This is an implicit conversion.
						ConstantNode* constant =
							static_cast<ConstantNode*>(p_func->arguments[i + 1]);
						ConstantNode* conversion = alloc_node(Node::NODE_TYPE_CONSTANT);

						conversion->datatype = builtin_func_defs[idx].args[i];
						conversion->values.resize(1);

						convert_constant(
							constant, builtin_func_defs[idx].args[i], conversion->values.ptrw());
						p_func->arguments.write[i + 1] = conversion;
					}

					if (r_ret_type) {
						*r_ret_type = builtin_func_defs[idx].rettype;
					}

					return true;
				}
			}

			idx++;
		}
	}

	if (unsupported_builtin) {
		String arglist = "";
		for (int i = 0; i < argcount; i++) {
			if (i > 0) {
				arglist += ", ";
			}
			arglist += get_datatype_name(builtin_func_defs[builtin_idx].args[i]);
		}

		_set_error(
			vformat(RTR("Built-in function \"%s(%s)\" is only supported on high-end platforms."),
				String(name), arglist));
		return false;
	}

	if (failed_builtin) {
		String arg_list;
		for (int i = 0; i < argcount; i++) {
			if (i > 0) {
				arg_list += ",";
			}

			String arg_name;
			if (args[i] == TYPE_STRUCT) {
				arg_name = args2[i];
			}
			else {
				arg_name = get_datatype_name(args[i]);
			}
			if (args3[i] > 0) {
				arg_name += "[";
				arg_name += itos(args3[i]);
				arg_name += "]";
			}
			arg_list += arg_name;
		}
		_set_error(vformat(RTR("Invalid arguments for the built-in function: \"%s(%s)\"."),
			String(name), arg_list));
		return false;
	}

	// try existing functions..

	String exclude_function;
	BlockNode* block = p_block;

	while (block) {
		if (block->parent_function) {
			exclude_function = block->parent_function->name;
		}
		block = block->parent_block;
	}

	if (name == exclude_function) {
		_set_error(RTR("Recursion is not allowed."));
		return false;
	}

	int last_arg_count = 0;
	bool exists = false;
	String arg_list = "";
	bool overload_fail = false;

	using OverloadErrorInfo = Pair<Pair<String, int>, Pair<String, String>>;

	Vector<OverloadErrorInfo> overload_errors;

	for (int i = 0; i < shader->vfunctions.size(); i++) {
		if (rname != std::get<1>(shader->vfunctions[i])) {
			continue;
		}
		exists = true;

		if (!std::get<4>(shader->vfunctions[i])) {
			_set_error(
				vformat(RTR("Function '%s' can't be called from source code."), String(name)));
			return false;
		}

		FunctionNode* pfunc = std::get<2>(shader->vfunctions[i]);
		arg_list.clear();
		for (int j = 0; j < pfunc->func_arguments.size(); j++) {
			if (j > 0) {
				arg_list += ", ";
			}
			String func_arg_name;
			if (pfunc->func_arguments[j].type == TYPE_STRUCT) {
				func_arg_name = pfunc->func_arguments[j].struct_name;
			}
			else {
				func_arg_name = get_datatype_name(pfunc->func_arguments[j].type);
			}
			if (pfunc->func_arguments[j].array_size > 0) {
				func_arg_name += "[";
				func_arg_name += itos(pfunc->func_arguments[j].array_size);
				func_arg_name += "]";
			}
			arg_list += func_arg_name;
		}

		if (pfunc->func_arguments.size() != args.size()) {
			last_arg_count = pfunc->func_arguments.size();
			continue;
		}

		bool fail = false;
		bool use_constant_conversion = function_overload_count[rname] == 0;

		for (int j = 0; j < args.size(); j++) {
			if (use_constant_conversion && get_scalar_type(args[j]) == args[j] &&
				p_func->arguments[j + 1]->type == Node::NODE_TYPE_CONSTANT && args3[j] == 0 &&
				convert_constant(static_cast<ConstantNode*>(p_func->arguments[j + 1]),
					pfunc->func_arguments[j].type)) {
				// all good, but it needs implicit conversion later
			}
			else if (args[j] != pfunc->func_arguments[j].type ||
					   (args[j] == TYPE_STRUCT && args2[j] != pfunc->func_arguments[j].struct_name) ||
					   args3[j] != pfunc->func_arguments[j].array_size) {
				String func_arg_name;
				if (pfunc->func_arguments[j].type == TYPE_STRUCT) {
					func_arg_name = pfunc->func_arguments[j].struct_name;
				}
				else {
					func_arg_name = get_datatype_name(pfunc->func_arguments[j].type);
				}
				if (pfunc->func_arguments[j].array_size > 0) {
					func_arg_name += "[";
					func_arg_name += itos(pfunc->func_arguments[j].array_size);
					func_arg_name += "]";
				}
				String arg_name;
				if (args[j] == TYPE_STRUCT) {
					arg_name = args2[j];
				}
				else {
					arg_name = get_datatype_name(args[j]);
				}
				if (args3[j] > 0) {
					arg_name += "[";
					arg_name += itos(args3[j]);
					arg_name += "]";
				}

				fail = true;
				OverloadErrorInfo err_info;
				err_info.first.first = arg_list;
				err_info.first.second = j + 1;
				err_info.second.first = func_arg_name;
				err_info.second.second = arg_name;
				overload_errors.push_back(err_info);
				overload_fail = true;
				break;
			}
			else {
				overload_fail = false;
			}
		}

		if (!fail) {
			// implicitly convert values if possible
			for (int k = 0; k < args.size(); k++) {
				if (get_scalar_type(args[k]) != args[k] || args[k] == pfunc->func_arguments[k].type ||
					p_func->arguments[k + 1]->type != Node::NODE_TYPE_CONSTANT) {
					// can't do implicit conversion here
					continue;
				}

				// this is an implicit conversion
				ConstantNode* constant = static_cast<ConstantNode*>(p_func->arguments[k + 1]);
				ConstantNode* conversion = alloc_node(Node::NODE_TYPE_CONSTANT);

				conversion->datatype = pfunc->func_arguments[k].type;
				conversion->values.resize(1);

				convert_constant(constant, pfunc->func_arguments[k].type, conversion->values.ptrw());
				p_func->arguments.write[k + 1] = conversion;
			}

			if (r_ret_type) {
				*r_ret_type = pfunc->return_type;
				if (pfunc->return_type == TYPE_STRUCT) {
					*r_ret_type_str = pfunc->return_struct_name;
				}
			}

			if (r_is_custom_function) {
				*r_is_custom_function = true;
			}
			return true;
		}
	}
	if (overload_fail) {
		String err_str;
		if (overload_errors.size() == 1) {
			const OverloadErrorInfo& err_info = overload_errors[0];
			err_str = vformat(
				"No matching function for \"%s(%s)\" call: argument %d should be %s but is %s.",
				String(rname), err_info.first.first, err_info.first.second, err_info.second.first,
				err_info.second.second);
		}
		else {
			err_str = vformat(RTR("No matching function for \"%s\" call:"), String(rname));
			for (const OverloadErrorInfo& err_info : overload_errors) {
				err_str += "\n\t" + vformat(RTR("candidate function \"%s(%s)\" not viable, "
												"argument %d should be %s but is %s."),
										String(rname), err_info.first.first, err_info.first.second,
										err_info.second.first, err_info.second.second);
			}
		}
		_set_error(err_str);
	}

	if (exists) {
		if (last_arg_count > args.size()) {
			_set_error(vformat(
				RTR("Too few arguments for \"%s(%s)\" call. Expected at least %d but received %d."),
				String(rname), arg_list, last_arg_count, args.size()));
		}
		else if (last_arg_count < args.size()) {
			_set_error(vformat(
				RTR("Too many arguments for \"%s(%s)\" call. Expected at most %d but received %d."),
				String(rname), arg_list, last_arg_count, args.size()));
		}
	}

	return false;
}

bool ShaderLanguage::_compare_datatypes(DataType p_datatype_a, String p_datatype_name_a,
	int p_array_size_a, DataType p_datatype_b, String p_datatype_name_b, int p_array_size_b)
{
	bool result = true;

	if (p_datatype_a == TYPE_STRUCT || p_datatype_b == TYPE_STRUCT) {
		if (p_datatype_name_a != p_datatype_name_b) {
			result = false;
		}
	}
	else {
		if (p_datatype_a != p_datatype_b) {
			result = false;
		}
	}

	if (p_array_size_a != p_array_size_b) {
		result = false;
	}

	if (!result) {
		String type_name =
			p_datatype_a == TYPE_STRUCT ? p_datatype_name_a : get_datatype_name(p_datatype_a);
		if (p_array_size_a > 0) {
			type_name += "[";
			type_name += itos(p_array_size_a);
			type_name += "]";
		}

		String type_name2 =
			p_datatype_b == TYPE_STRUCT ? p_datatype_name_b : get_datatype_name(p_datatype_b);
		if (p_array_size_b > 0) {
			type_name2 += "[";
			type_name2 += itos(p_array_size_b);
			type_name2 += "]";
		}

		_set_error(vformat(RTR("Invalid assignment of '%s' to '%s'."), type_name2, type_name));
	}
	return result;
}

bool ShaderLanguage::_compare_datatypes_in_nodes(Node* a, Node* b)
{
	return _compare_datatypes(a->get_datatype(), a->get_datatype_name(), a->get_array_size(),
		b->get_datatype(), b->get_datatype_name(), b->get_array_size());
}

bool ShaderLanguage::_parse_function_arguments(BlockNode* p_block,
	const FunctionInfo& p_function_info, OperatorNode* p_func, int* r_complete_arg)
{
	TkPos pos = _get_tkpos();
	Token tk = _get_token();

	if (tk.type == TK_PARENTHESIS_CLOSE) {
		return true;
	}

	_set_tkpos(pos);

	while (true) {
		if (r_complete_arg) {
			pos = _get_tkpos();
			tk = _get_token();

			if (tk.type == TK_CURSOR) {
				*r_complete_arg = p_func->arguments.size() - 1;
			}
			else {
				_set_tkpos(pos);
			}
		}

		Node* arg = _parse_and_reduce_expression(p_block, p_function_info);

		if (!arg) {
			return false;
		}

		if (is_const_decl && arg->type == Node::NODE_TYPE_VARIABLE) {
			const VariableNode* var = static_cast<const VariableNode*>(arg);
			if (!var->is_const) {
				_set_error(RTR("Expected constant expression."));
				return false;
			}
		}

		p_func->arguments.push_back(arg);

		tk = _get_token();

		if (tk.type == TK_PARENTHESIS_CLOSE) {
			return true;
		}
		else if (tk.type != TK_COMMA) {
			// something is broken
			_set_error(RTR("Expected ',' or ')' after argument."));
			return false;
		}
	}

	return true;
}

bool ShaderLanguage::is_token_operator(TokenType p_type)
{
	return (
		p_type == TK_OP_EQUAL || p_type == TK_OP_NOT_EQUAL || p_type == TK_OP_LESS ||
		p_type == TK_OP_LESS_EQUAL || p_type == TK_OP_GREATER || p_type == TK_OP_GREATER_EQUAL ||
		p_type == TK_OP_AND || p_type == TK_OP_OR || p_type == TK_OP_NOT || p_type == TK_OP_ADD ||
		p_type == TK_OP_SUB || p_type == TK_OP_MUL || p_type == TK_OP_DIV || p_type == TK_OP_MOD ||
		p_type == TK_OP_SHIFT_LEFT || p_type == TK_OP_SHIFT_RIGHT || p_type == TK_OP_ASSIGN ||
		p_type == TK_OP_ASSIGN_ADD || p_type == TK_OP_ASSIGN_SUB || p_type == TK_OP_ASSIGN_MUL ||
		p_type == TK_OP_ASSIGN_DIV || p_type == TK_OP_ASSIGN_MOD ||
		p_type == TK_OP_ASSIGN_SHIFT_LEFT || p_type == TK_OP_ASSIGN_SHIFT_RIGHT ||
		p_type == TK_OP_ASSIGN_BIT_AND || p_type == TK_OP_ASSIGN_BIT_OR ||
		p_type == TK_OP_ASSIGN_BIT_XOR || p_type == TK_OP_BIT_AND || p_type == TK_OP_BIT_OR ||
		p_type == TK_OP_BIT_XOR || p_type == TK_OP_BIT_INVERT || p_type == TK_OP_INCREMENT ||
		p_type == TK_OP_DECREMENT || p_type == TK_QUESTION || p_type == TK_COLON);
}

bool ShaderLanguage::is_token_operator_assign(TokenType p_type)
{
	return (p_type == TK_OP_ASSIGN || p_type == TK_OP_ASSIGN_ADD || p_type == TK_OP_ASSIGN_SUB ||
			p_type == TK_OP_ASSIGN_MUL || p_type == TK_OP_ASSIGN_DIV ||
			p_type == TK_OP_ASSIGN_MOD || p_type == TK_OP_ASSIGN_SHIFT_LEFT ||
			p_type == TK_OP_ASSIGN_SHIFT_RIGHT || p_type == TK_OP_ASSIGN_BIT_AND ||
			p_type == TK_OP_ASSIGN_BIT_OR || p_type == TK_OP_ASSIGN_BIT_XOR);
}

bool ShaderLanguage::is_token_hint(TokenType p_type)
{
	return int(p_type) > int(TK_STENCIL_MODE) && int(p_type) < int(TK_SHADER_TYPE);
}

bool ShaderLanguage::convert_constant(ConstantNode* p_constant, DataType p_to_type, Scalar* p_value)
{
	if (p_constant->datatype == p_to_type) {
		if (p_value) {
			for (int i = 0; i < p_constant->values.size(); i++) {
				p_value[i] = p_constant->values[i];
			}
		}
		return true;
	}
	else if (p_constant->datatype == TYPE_INT && p_to_type == TYPE_FLOAT) {
		if (p_value) {
			p_value->real = p_constant->values[0].sint;
		}
		return true;
	}
	else if (p_constant->datatype == TYPE_UINT && p_to_type == TYPE_FLOAT) {
		if (p_value) {
			p_value->real = p_constant->values[0].uint;
		}
		return true;
	}
	else if (p_constant->datatype == TYPE_INT && p_to_type == TYPE_UINT) {
		if (p_constant->values[0].sint < 0) {
			return false;
		}
		if (p_value) {
			p_value->uint = p_constant->values[0].sint;
		}
		return true;
	}
	else if (p_constant->datatype == TYPE_UINT && p_to_type == TYPE_INT) {
		if (p_constant->values[0].uint > 0x7FFFFFFF) {
			return false;
		}
		if (p_value) {
			p_value->sint = p_constant->values[0].uint;
		}
		return true;
	}
	else if (p_constant->datatype == TYPE_BOOL && p_to_type == TYPE_FLOAT) {
		if (p_value) {
			p_value->real = p_constant->values[0].boolean ? 1.0f : 0.0f;
		}
		return true;
	}
	else if (p_constant->datatype == TYPE_BOOL && p_to_type == TYPE_UINT) {
		if (p_value) {
			p_value->uint = p_constant->values[0].boolean ? 1U : 0U;
		}
		return true;
	}
	else if (p_constant->datatype == TYPE_BOOL && p_to_type == TYPE_INT) {
		if (p_value) {
			p_value->sint = p_constant->values[0].boolean ? 1 : 0;
		}
		return true;
	}
	else {
		return false;
	}
}

bool ShaderLanguage::is_scalar_type(DataType p_type)
{
	return p_type == TYPE_BOOL || p_type == TYPE_INT || p_type == TYPE_UINT || p_type == TYPE_FLOAT;
}

bool ShaderLanguage::is_float_type(DataType p_type)
{
	switch (p_type) {
	case TYPE_FLOAT:
	case TYPE_VEC2:
	case TYPE_VEC3:
	case TYPE_VEC4:
	case TYPE_MAT2:
	case TYPE_MAT3:
	case TYPE_MAT4:
	case TYPE_SAMPLER2D:
	case TYPE_SAMPLER2DARRAY:
	case TYPE_SAMPLER3D:
	case TYPE_SAMPLERCUBE:
	case TYPE_SAMPLERCUBEARRAY: {
		return true;
	}
	default: {
		return false;
	}
	}
}

bool ShaderLanguage::is_sampler_type(DataType p_type)
{
	return p_type > TYPE_MAT4 && p_type < TYPE_STRUCT;
}

bool ShaderLanguage::ShaderLanguage::is_hint_color(ShaderLanguage::ShaderNode::Uniform::Hint p_hint)
{
	return p_hint == ShaderLanguage::ShaderNode::Uniform::HINT_SOURCE_COLOR ||
		   p_hint == ShaderLanguage::ShaderNode::Uniform::HINT_COLOR_CONVERSION_DISABLED;
}

uint32_t ShaderLanguage::get_datatype_size(ShaderLanguage::DataType p_type)
{
	switch (p_type) {
	case TYPE_VOID:
		return 0;
	case TYPE_BOOL:
		return 4;
	case TYPE_BVEC2:
		return 8;
	case TYPE_BVEC3:
		return 12;
	case TYPE_BVEC4:
		return 16;
	case TYPE_INT:
		return 4;
	case TYPE_IVEC2:
		return 8;
	case TYPE_IVEC3:
		return 12;
	case TYPE_IVEC4:
		return 16;
	case TYPE_UINT:
		return 4;
	case TYPE_UVEC2:
		return 8;
	case TYPE_UVEC3:
		return 12;
	case TYPE_UVEC4:
		return 16;
	case TYPE_FLOAT:
		return 4;
	case TYPE_VEC2:
		return 8;
	case TYPE_VEC3:
		return 12;
	case TYPE_VEC4:
		return 16;
	case TYPE_MAT2:
		return 32; // 4 * 4 + 4 * 4
	case TYPE_MAT3:
		return 48; // 4 * 4 + 4 * 4 + 4 * 4
	case TYPE_MAT4:
		return 64;
	case TYPE_SAMPLER2D:
		return 16;
	case TYPE_ISAMPLER2D:
		return 16;
	case TYPE_USAMPLER2D:
		return 16;
	case TYPE_SAMPLER2DARRAY:
		return 16;
	case TYPE_ISAMPLER2DARRAY:
		return 16;
	case TYPE_USAMPLER2DARRAY:
		return 16;
	case TYPE_SAMPLER3D:
		return 16;
	case TYPE_ISAMPLER3D:
		return 16;
	case TYPE_USAMPLER3D:
		return 16;
	case TYPE_SAMPLERCUBE:
		return 16;
	case TYPE_SAMPLERCUBEARRAY:
		return 16;
	case TYPE_SAMPLEREXT:
		return 16;
	case TYPE_STRUCT:
		return 0;
	case TYPE_MAX: {
		ERR_FAIL_V(0);
	};
	}
	ERR_FAIL_V(0);
}

uint32_t ShaderLanguage::get_datatype_component_count(ShaderLanguage::DataType p_type)
{
	switch (p_type) {
	case TYPE_BOOL:
		return 1U;
	case TYPE_BVEC2:
		return 2U;
	case TYPE_BVEC3:
		return 3U;
	case TYPE_BVEC4:
		return 4U;
	case TYPE_INT:
		return 1U;
	case TYPE_IVEC2:
		return 2U;
	case TYPE_IVEC3:
		return 3U;
	case TYPE_IVEC4:
		return 4U;
	case TYPE_UINT:
		return 1U;
	case TYPE_UVEC2:
		return 2U;
	case TYPE_UVEC3:
		return 3U;
	case TYPE_UVEC4:
		return 4U;
	case TYPE_FLOAT:
		return 1U;
	case TYPE_VEC2:
		return 2U;
	case TYPE_VEC3:
		return 3U;
	case TYPE_VEC4:
		return 4U;
	case TYPE_MAT2:
		return 4U;
	case TYPE_MAT3:
		return 9U;
	case TYPE_MAT4:
		return 16U;
	default:
		break;
	}
	return 0U;
}

void ShaderLanguage::get_keyword_list(List<String>* r_keywords)
{
	HashSet<String> kws;

	int idx = 0;

	while (keyword_list[idx].second) {
		kws.insert(keyword_list[idx].second);
		idx++;
	}

	idx = 0;

	while (builtin_func_defs[idx].name) {
		kws.insert(builtin_func_defs[idx].name);

		idx++;
	}

	for (const String& E : kws) {
		r_keywords->push_back(E);
	}
}

bool ShaderLanguage::is_control_flow_keyword(String p_keyword)
{
	return p_keyword == "break" || p_keyword == "case" || p_keyword == "continue" ||
		   p_keyword == "default" || p_keyword == "do" || p_keyword ==
		"else" ||
		   p_keyword == "for" || p_keyword == "if" || p_keyword == "return" ||
		   p_keyword == "switch" || p_keyword == "while";
}

void ShaderLanguage::get_builtin_funcs(List<String>* r_keywords)
{
	HashSet<String> kws;

	int idx = 0;

	while (builtin_func_defs[idx].name) {
		kws.insert(builtin_func_defs[idx].name);

		idx++;
	}

	for (const String& E : kws) {
		r_keywords->push_back(E);
	}
}

ShaderLanguage::DataType ShaderLanguage::get_scalar_type(DataType p_type)
{
	static const DataType scalar_types[] = {
		TYPE_VOID,
		TYPE_BOOL,
		TYPE_BOOL,
		TYPE_BOOL,
		TYPE_BOOL,
		TYPE_INT,
		TYPE_INT,
		TYPE_INT,
		TYPE_INT,
		TYPE_UINT,
		TYPE_UINT,
		TYPE_UINT,
		TYPE_UINT,
		TYPE_FLOAT,
		TYPE_FLOAT,
		TYPE_FLOAT,
		TYPE_FLOAT,
		TYPE_FLOAT,
		TYPE_FLOAT,
		TYPE_FLOAT,
		TYPE_FLOAT,
		TYPE_INT,
		TYPE_UINT,
		TYPE_FLOAT,
		TYPE_INT,
		TYPE_UINT,
		TYPE_FLOAT,
		TYPE_INT,
		TYPE_UINT,
		TYPE_FLOAT,
		TYPE_FLOAT,
		TYPE_FLOAT,
		TYPE_VOID,
	};

	static_assert(std_size(scalar_types) == TYPE_MAX);

	return scalar_types[p_type];
}

int ShaderLanguage::get_cardinality(DataType p_type)
{
	static const int cardinality_table[] = {
		0,
		1,
		2,
		3,
		4,
		1,
		2,
		3,
		4,
		1,
		2,
		3,
		4,
		1,
		2,
		3,
		4,
		4,
		9,
		16,
		1,
		1,
		1,
		1,
		1,
		1,
		1,
		1,
		1,
		1,
		1,
		1,
		1,
	};

	static_assert(std_size(cardinality_table) == TYPE_MAX);

	return cardinality_table[p_type];
}

bool ShaderLanguage::_get_completable_identifier(
	BlockNode* p_block, CompletionType p_type, String& identifier)
{
	identifier = String();

	TkPos pos(0, 0);

	Token tk = _get_token();

	if (tk.type == TK_IDENTIFIER) {
		identifier = tk.text;
		pos = _get_tkpos();
		tk = _get_token();
	}

	if (tk.type == TK_CURSOR) {
		completion_type = p_type;
		completion_line = tk_line;
		completion_block = p_block;

		pos = _get_tkpos();
		tk = _get_token();

		if (tk.type == TK_IDENTIFIER) {
			identifier = identifier + tk.text;
		}
		else {
			_set_tkpos(pos);
		}
		return true;
	}
	else if (identifier != String()) {
		_set_tkpos(pos);
	}

	return false;
}

bool ShaderLanguage::_is_operator_assign(Operator p_op) const
{
	switch (p_op) {
	case OP_ASSIGN:
	case OP_ASSIGN_ADD:
	case OP_ASSIGN_SUB:
	case OP_ASSIGN_MUL:
	case OP_ASSIGN_DIV:
	case OP_ASSIGN_MOD:
	case OP_ASSIGN_SHIFT_LEFT:
	case OP_ASSIGN_SHIFT_RIGHT:
	case OP_ASSIGN_BIT_AND:
	case OP_ASSIGN_BIT_OR:
	case OP_ASSIGN_BIT_XOR:
		return true;
	default:
		return false;
	}
}

bool ShaderLanguage::_validate_varying_assign(ShaderNode::Varying& p_varying, String* r_message)
{
	if (current_function != "vertex" && current_function != "fragment") {
		*r_message =
			vformat(RTR("Varying may not be assigned in the '%s' function."), current_function);
		return false;
	}
	switch (p_varying.stage) {
	case ShaderNode::Varying::STAGE_UNKNOWN: // first assign
		if (current_function == varying_function_names[1]) {
			if (p_varying.type < TYPE_INT) {
				*r_message = vformat(
					RTR("Varying with '%s' data type may only be assigned in the '%s' function."),
					get_datatype_name(p_varying.type), "fragment");
				return false;
			}
			p_varying.stage = ShaderNode::Varying::STAGE_VERTEX;
		}
		else if (current_function == varying_function_names[0]) {
			p_varying.stage = ShaderNode::Varying::STAGE_FRAGMENT;
		}
		break;
	case ShaderNode::Varying::STAGE_VERTEX:
		if (current_function == varying_function_names[0]) {
			*r_message = vformat(RTR("Varyings which assigned in '%s' function may not be "
									 "reassigned in '%s' or '%s'."),
				"vertex", "fragment", "light");
			return false;
		}
		break;
	case ShaderNode::Varying::STAGE_FRAGMENT:
		if (current_function == varying_function_names[1]) {
			*r_message = vformat(RTR("Varyings which assigned in '%s' function may not be "
									 "reassigned in '%s' or '%s'."),
				"fragment", "vertex", "light");
			return false;
		}
		break;
	default:
		break;
	}
	return true;
}

bool ShaderLanguage::_check_node_constness(const Node* p_node) const
{
	switch (p_node->type) {
	case Node::NODE_TYPE_OPERATOR: {
		const OperatorNode* op_node = static_cast<const OperatorNode*>(p_node);
		for (int i = int(op_node->op == OP_CALL); i < op_node->arguments.size(); i++) {
			if (!_check_node_constness(op_node->arguments[i])) {
				return false;
			}
		}
	} break;
	case Node::NODE_TYPE_CONSTANT:
		break;
	case Node::NODE_TYPE_VARIABLE: {
		const VariableNode* var_node = static_cast<const VariableNode*>(p_node);
		if (!var_node->is_const) {
			return false;
		}
	} break;
	case Node::NODE_TYPE_ARRAY: {
		const ArrayNode* arr_node = static_cast<const ArrayNode*>(p_node);
		if (!arr_node->is_const) {
			return false;
		}
	} break;
	default:
		return false;
	}
	return true;
}

bool ShaderLanguage::_check_restricted_func(
	const String& p_name, const String& p_current_function) const
{
	int idx = 0;

	while (frag_only_func_defs[idx]) {
		if (String(frag_only_func_defs[idx]) == p_name) {
			if (is_supported_frag_only_funcs) {
				if (p_current_function == "vertex" && stages->has(p_current_function)) {
					return true;
				}
			}
			else {
				return true;
			}
			break;
		}
		idx++;
	}

	return false;
}

bool ShaderLanguage::_validate_restricted_func(
	const String& p_name, const CallInfo* p_func_info, bool p_is_builtin_hint)
{
	const bool is_in_restricted_function = p_func_info->name == "vertex";

	// No need to check up the hierarchy if it's a built-in.
	if (!p_is_builtin_hint) {
		for (const CallInfo* func_info : p_func_info->calls) {
			if (is_in_restricted_function && func_info->name != p_name) {
				// Skips check for non-called method.
				continue;
			}

			if (!_validate_restricted_func(p_name, func_info)) {
				return false;
			}
		}
	}

	if (!p_func_info->uses_restricted_items.is_empty()) {
		const Pair<String, CallInfo::Item>& first_element =
			p_func_info->uses_restricted_items.get(0);

		if (first_element.second.first == CallInfo::ITEM_TYPE_VARYING) {
			const ShaderNode::Varying& varying = shader->varyings[first_element.first];

			if (varying.stage == ShaderNode::Varying::STAGE_VERTEX) {
				return true;
			}
		}

		_set_tkpos(first_element.second.second);

		if (is_in_restricted_function) {
			_set_error(vformat(RTR("'%s' cannot be used within the '%s' processor function."),
				first_element.first, "vertex"));
		}
		else {
			_set_error(vformat(RTR("'%s' cannot be used here, because '%s' is called by the '%s' "
								   "processor function (which is not allowed)."),
				first_element.first, p_func_info->name, "vertex"));
		}
		return false;
	}

	return true;
}

bool ShaderLanguage::_validate_assign(
	Node* p_node, const FunctionInfo& p_function_info, String* r_message)
{
	if (p_node->type == Node::NODE_TYPE_OPERATOR) {
		OperatorNode* op = static_cast<OperatorNode*>(p_node);

		if (op->op == OP_INDEX) {
			return _validate_assign(op->arguments[0], p_function_info, r_message);

		}
		else if (_is_operator_assign(op->op)) {
			// chained assignment
			return _validate_assign(op->arguments[1], p_function_info, r_message);

		}
		else if (op->op == OP_CALL) {
			if (r_message) {
				*r_message = RTR("Assignment to function.");
			}
			return false;
		}

	}
	else if (p_node->type == Node::NODE_TYPE_MEMBER) {
		MemberNode* member = static_cast<MemberNode*>(p_node);

		if (member->has_swizzling_duplicates) {
			if (r_message) {
				*r_message = RTR("Swizzling assignment contains duplicates.");
			}
			return false;
		}

		return _validate_assign(member->owner, p_function_info, r_message);

	}
	else if (p_node->type == Node::NODE_TYPE_VARIABLE) {
		VariableNode* var = static_cast<VariableNode*>(p_node);

		if (shader->uniforms.has(var->name)) {
			if (r_message) {
				*r_message = RTR("Assignment to uniform.");
			}
			return false;
		}

		if (shader->constants.has(var->name) || var->is_const) {
			if (r_message) {
				*r_message = RTR("Constants cannot be modified.");
			}
			return false;
		}

		if (shader->varyings.has(var->name)) {
			return _validate_varying_assign(shader->varyings[var->name], r_message);
		}

		if (!(p_function_info.first.first.has(var->name) &&
				p_function_info.first.first[var->name].first.second)) {
			return true;
		}
	}
	else if (p_node->type == Node::NODE_TYPE_ARRAY) {
		ArrayNode* arr = static_cast<ArrayNode*>(p_node);

		if (shader->constants.has(arr->name) || arr->is_const) {
			if (r_message) {
				*r_message = RTR("Constants cannot be modified.");
			}
			return false;
		}

		return true;
	}

	if (r_message) {
		*r_message = "Assignment to constant expression.";
	}
	return false;
}

ShaderLanguage::ShaderNode::Uniform::Hint ShaderLanguage::_sanitize_hint(
	ShaderNode::Uniform::Hint p_hint)
{
	if (p_hint == ShaderNode::Uniform::HINT_SCREEN_TEXTURE ||
		p_hint == ShaderNode::Uniform::HINT_NORMAL_ROUGHNESS_TEXTURE ||
		p_hint == ShaderNode::Uniform::HINT_DEPTH_TEXTURE) {
		return p_hint;
	}
	return ShaderNode::Uniform::HINT_NONE;
}

bool ShaderLanguage::_propagate_function_call_sampler_uniform_settings(const String& p_name,
	int p_argument, TextureFilter p_filter, TextureRepeat p_repeat,
	ShaderNode::Uniform::Hint p_hint)
{
	for (int i = 0; i < shader->vfunctions.size(); i++) {
		if (std::get<0>(shader->vfunctions[i]) == p_name) {
			ERR_FAIL_INDEX_V(p_argument, std::get<2>(shader->vfunctions[i])->func_arguments.size(), false);
			FunctionNode::Argument* arg =
				&std::get<2>(shader->vfunctions[i])->func_arguments.write[p_argument];
			if (arg->tex_builtin_check) {
				_set_error(vformat(RTR("Sampler argument %d of function '%s' called more than once "
									   "using both built-ins and uniform textures, this is not "
									   "supported (use either one or the other)."),
					p_argument, String(p_name)));
				return false;
			}
			else if (arg->tex_argument_check) {
				// Was checked, verify that filter, repeat, and hint are the same.
				if (arg->tex_argument_filter == p_filter && arg->tex_argument_repeat == p_repeat &&
					arg->tex_hint == _sanitize_hint(p_hint)) {
					return true;
				}
				else {
					_set_error(vformat(RTR("Sampler argument %d of function '%s' called more than "
										   "once using textures that differ in either filter, "
										   "repeat, or texture hint setting."),
						p_argument, String(p_name)));
					return false;
				}
			}
			else {
				arg->tex_argument_check = true;
				arg->tex_argument_filter = p_filter;
				arg->tex_argument_repeat = p_repeat;
				arg->tex_hint = _sanitize_hint(p_hint);
				for (KeyValue<String, HashSet<int>>& E : arg->tex_argument_connect) {
					for (const int& F : E.value) {
						if (!_propagate_function_call_sampler_uniform_settings(
								E.key, F, p_filter, p_repeat, p_hint)) {
							return false;
						}
					}
				}
				return true;
			}
		}
	}
	ERR_FAIL_V(false); // bug? function not found
}

bool ShaderLanguage::_propagate_function_call_sampler_builtin_reference(
	const String& p_name, int p_argument, const String& p_builtin)
{
	for (int i = 0; i < shader->vfunctions.size(); i++) {
		if (std::get<0>(shader->vfunctions[i]) == p_name) {
			ERR_FAIL_INDEX_V(p_argument, std::get<2>(shader->vfunctions[i])->func_arguments.size(), false);
			FunctionNode::Argument* arg =
				&std::get<2>(shader->vfunctions[i])->func_arguments.write[p_argument];
			if (arg->tex_argument_check) {
				_set_error(vformat(RTR("Sampler argument %d of function '%s' called more than once "
									   "using both built-ins and uniform textures, this is not "
									   "supported (use either one or the other)."),
					p_argument, String(p_name)));
				return false;
			}
			else if (arg->tex_builtin_check) {
				// was checked, verify that the built-in is the same
				if (arg->tex_builtin == p_builtin) {
					return true;
				}
				else {
					_set_error(vformat(RTR("Sampler argument %d of function '%s' called more than "
										   "once using different built-ins. Only calling with the "
										   "same built-in is supported."),
						p_argument, String(p_name)));
					return false;
				}
			}
			else {
				arg->tex_builtin_check = true;
				arg->tex_builtin = p_builtin;

				for (KeyValue<String, HashSet<int>>& E : arg->tex_argument_connect) {
					for (const int& F : E.value) {
						if (!_propagate_function_call_sampler_builtin_reference(
								E.key, F, p_builtin)) {
							return false;
						}
					}
				}
				return true;
			}
		}
	}
	ERR_FAIL_V(false); // bug? function not found
}

Error ShaderLanguage::_parse_array_size(BlockNode* p_block, const FunctionInfo& p_function_info,
	bool p_forbid_unknown_size, Node** r_size_expression, int* r_array_size, bool* r_unknown_size)
{
	bool error = false;
	if (r_array_size != nullptr && *r_array_size > 0) {
		error = true;
	}
	if (r_unknown_size != nullptr && *r_unknown_size) {
		error = true;
	}
	if (error) {
		_set_error(vformat(RTR("Array size is already defined.")));
		return ERR_PARSE_ERROR;
	}

	TkPos pos = _get_tkpos();
	Token tk = _get_token();

	if (tk.type == TK_BRACKET_CLOSE) {
		if (p_forbid_unknown_size) {
			_set_error(vformat(RTR("Unknown array size is forbidden in that context.")));
			return ERR_PARSE_ERROR;
		}
		if (r_unknown_size != nullptr) {
			*r_unknown_size = true;
		}
	}
	else {
		_set_tkpos(pos);

		int array_size = 0;
		Node* expr = _parse_and_reduce_expression(p_block, p_function_info);

		if (expr) {
			Vector<Scalar> values = _get_node_values(p_block, p_function_info, expr);

			if (!values.is_empty()) {
				switch (expr->get_datatype()) {
				case TYPE_INT: {
					array_size = values[0].sint;
				} break;
				case TYPE_UINT: {
					array_size = (int)values[0].uint;
				} break;
				default: {
				} break;
				}
			}

			if (r_size_expression != nullptr) {
				*r_size_expression = expr;
			}
		}

		if (array_size <= 0) {
			_set_error(RTR("Expected a positive integer constant."));
			return ERR_PARSE_ERROR;
		}

		tk = _get_token();
		if (tk.type != TK_BRACKET_CLOSE) {
			_set_expected_error("]");
			return ERR_PARSE_ERROR;
		}

		if (r_array_size != nullptr) {
			*r_array_size = array_size;
		}
	}
	return OK;
}

ShaderLanguage::Node* ShaderLanguage::_parse_array_constructor(
	BlockNode* p_block, const FunctionInfo& p_function_info)
{
	DataType type = TYPE_VOID;
	String struct_name = "";
	int array_size = 0;
	bool auto_size = false;
	bool undefined_size = false;
	Token tk = _get_token();

	if (tk.type == TK_CURLY_BRACKET_OPEN) {
		auto_size = true;
	}
	else {
		if (shader->structs.has(tk.text)) {
			type = TYPE_STRUCT;
			struct_name = tk.text;
		}
		else {
			if (!is_token_variable_datatype(tk.type)) {
				_set_error(RTR("Invalid data type for the array."));
				return nullptr;
			}
			type = get_token_datatype(tk.type);
		}
		tk = _get_token();
		if (tk.type == TK_BRACKET_OPEN) {
			Error error = _parse_array_size(
				p_block, p_function_info, false, nullptr, &array_size, &undefined_size);
			if (error != OK) {
				return nullptr;
			}
			tk = _get_token();
		}
		else {
			_set_expected_error("[");
			return nullptr;
		}
	}

	ArrayConstructNode* an = alloc_node(Node::NODE_TYPE_ARRAY_CONSTRUCT);

	if (tk.type == TK_PARENTHESIS_OPEN || auto_size) { // initialization
		int idx = 0;
		while (true) {
			Node* n = _parse_and_reduce_expression(p_block, p_function_info);
			if (!n) {
				return nullptr;
			}

			// define type by using the first member
			if (auto_size && idx == 0) {
				type = n->get_datatype();
				if (type == TYPE_STRUCT) {
					struct_name = n->get_datatype_name();
				}
			}
			else {
				if (!_compare_datatypes(
						type, struct_name, 0, n->get_datatype(), n->get_datatype_name(), 0)) {
					return nullptr;
				}
			}

			tk = _get_token();
			if (tk.type == TK_COMMA) {
				an->initializer.push_back(n);
			}
			else if (!auto_size && tk.type == TK_PARENTHESIS_CLOSE) {
				an->initializer.push_back(n);
				break;
			}
			else if (auto_size && tk.type == TK_CURLY_BRACKET_CLOSE) {
				an->initializer.push_back(n);
				break;
			}
			else {
				if (auto_size) {
					_set_expected_error("}", ",");
				}
				else {
					_set_expected_error(")", ",");
				}
				return nullptr;
			}
			idx++;
		}
		if (!auto_size && !undefined_size && an->initializer.size() != array_size) {
			_set_error(vformat(RTR("Array size mismatch. Expected %d elements (found %d)."),
				array_size, an->initializer.size()));
			return nullptr;
		}
	}
	else {
		_set_error(RTR("Expected array initialization."));
		return nullptr;
	}

	an->datatype = type;
	an->struct_name = struct_name;
	return an;
}

ShaderLanguage::Node* ShaderLanguage::_parse_array_constructor(BlockNode* p_block,
	const FunctionInfo& p_function_info, DataType p_type, const String& p_struct_name,
	int p_array_size)
{
	DataType type = TYPE_VOID;
	String struct_name = "";
	int array_size = 0;
	bool auto_size = false;
	TkPos prev_pos = _get_tkpos();
	Token tk = _get_token();

	if (tk.type == TK_CURLY_BRACKET_OPEN) {
		auto_size = true;
	}
	else {
		if (shader->structs.has(tk.text)) {
			type = TYPE_STRUCT;
			struct_name = tk.text;
		}
		else {
			if (!is_token_variable_datatype(tk.type)) {
				_set_tkpos(prev_pos);

				Node* n = _parse_and_reduce_expression(p_block, p_function_info);

				if (!n) {
					_set_error(RTR("Invalid data type for the array."));
					return nullptr;
				}

				if (!_compare_datatypes(p_type, p_struct_name, p_array_size, n->get_datatype(),
						n->get_datatype_name(), n->get_array_size())) {
					return nullptr;
				}
				return n;
			}
			type = get_token_datatype(tk.type);
		}
		tk = _get_token();
		if (tk.type == TK_BRACKET_OPEN) {
			bool is_unknown_size = false;
			Error error = _parse_array_size(
				p_block, p_function_info, false, nullptr, &array_size, &is_unknown_size);
			if (error != OK) {
				return nullptr;
			}
			if (is_unknown_size) {
				array_size = p_array_size;
			}
			tk = _get_token();
		}
		else {
			_set_expected_error("[");
			return nullptr;
		}

		if (type != p_type || struct_name != p_struct_name || array_size != p_array_size) {
			String from;
			if (type == TYPE_STRUCT) {
				from += struct_name;
			}
			else {
				from += get_datatype_name(type);
			}
			from += "[";
			from += itos(array_size);
			from += "]'";

			String to;
			if (type == TYPE_STRUCT) {
				to += p_struct_name;
			}
			else {
				to += get_datatype_name(p_type);
			}
			to += "[";
			to += itos(p_array_size);
			to += "]'";

			_set_error(vformat(RTR("Cannot convert from '%s' to '%s'."), from, to));
			return nullptr;
		}
	}

	ArrayConstructNode* an = alloc_node(Node::NODE_TYPE_ARRAY_CONSTRUCT);
	an->datatype = p_type;
	an->struct_name = p_struct_name;

	if (tk.type == TK_PARENTHESIS_OPEN || auto_size) { // initialization
		while (true) {
			Node* n = _parse_and_reduce_expression(p_block, p_function_info);
			if (!n) {
				return nullptr;
			}

			if (!_compare_datatypes(p_type, p_struct_name, 0, n->get_datatype(),
					n->get_datatype_name(), n->get_array_size())) {
				return nullptr;
			}

			tk = _get_token();
			if (tk.type == TK_COMMA) {
				an->initializer.push_back(n);
			}
			else if (!auto_size && tk.type == TK_PARENTHESIS_CLOSE) {
				an->initializer.push_back(n);
				break;
			}
			else if (auto_size && tk.type == TK_CURLY_BRACKET_CLOSE) {
				an->initializer.push_back(n);
				break;
			}
			else {
				if (auto_size) {
					_set_expected_error("}", ",");
				}
				else {
					_set_expected_error(")", ",");
				}
				return nullptr;
			}
		}
		if (an->initializer.size() != p_array_size) {
			_set_error(vformat(RTR("Array size mismatch. Expected %d elements (found %d)."),
				p_array_size, an->initializer.size()));
			return nullptr;
		}
	}
	else {
		_set_error(RTR("Expected array initialization."));
		return nullptr;
	}

	return an;
}

ShaderLanguage::Node* ShaderLanguage::_parse_expression(BlockNode* p_block,
	const FunctionInfo& p_function_info, const ExpressionInfo* p_previous_expression_info)
{
	Vector<Expression> expression;

	// Vector<TokenType> operators;
#ifdef DEBUG_ENABLED
	bool check_position_write =
		check_warnings && HAS_WARNING(ShaderWarning::MAGIC_POSITION_WRITE_FLAG);
	check_position_write = check_position_write && String(shader_type_identifier) == "spatial" &&
						   current_function == "vertex";
#endif

	while (true) {
		Node* expr = nullptr;
		TkPos prepos = _get_tkpos();
		Token tk = _get_token();
		TkPos pos = _get_tkpos();

		bool is_const = false;

		if (tk.type == TK_PARENTHESIS_OPEN) {
			// handle subexpression

			expr = _parse_and_reduce_expression(p_block, p_function_info);
			if (!expr) {
				return nullptr;
			}

			tk = _get_token();

			if (tk.type != TK_PARENTHESIS_CLOSE) {
				_set_error(RTR("Expected ')' in expression."));
				return nullptr;
			}

		}
		else if (tk.type == TK_FLOAT_CONSTANT) {
			ConstantNode* constant = alloc_node(Node::NODE_TYPE_CONSTANT);
			Scalar v;
			v.real = tk.constant;
			constant->values.push_back(v);
			constant->datatype = TYPE_FLOAT;
			expr = constant;

		}
		else if (tk.type == TK_INT_CONSTANT) {
			ConstantNode* constant = alloc_node(Node::NODE_TYPE_CONSTANT);
			Scalar v;
			v.sint = tk.constant;
			constant->values.push_back(v);
			constant->datatype = TYPE_INT;
			expr = constant;

		}
		else if (tk.type == TK_UINT_CONSTANT) {
			ConstantNode* constant = alloc_node(Node::NODE_TYPE_CONSTANT);
			Scalar v;
			v.uint = tk.constant;
			constant->values.push_back(v);
			constant->datatype = TYPE_UINT;
			expr = constant;

		}
		else if (tk.type == TK_TRUE) {
			// handle true constant
			ConstantNode* constant = alloc_node(Node::NODE_TYPE_CONSTANT);
			Scalar v;
			v.boolean = true;
			constant->values.push_back(v);
			constant->datatype = TYPE_BOOL;
			expr = constant;

		}
		else if (tk.type == TK_FALSE) {
			// handle false constant
			ConstantNode* constant = alloc_node(Node::NODE_TYPE_CONSTANT);
			Scalar v;
			v.boolean = false;
			constant->values.push_back(v);
			constant->datatype = TYPE_BOOL;
			expr = constant;

		}
		else if (tk.type == TK_TYPE_VOID) {
			// make sure void is not used in expression
			_set_error(RTR("Void value not allowed in expression."));
			return nullptr;
		}
		else if (is_token_nonvoid_datatype(tk.type) || tk.type == TK_CURLY_BRACKET_OPEN) {
			if (tk.type == TK_CURLY_BRACKET_OPEN) {
				// array constructor

				_set_tkpos(prepos);
				expr = _parse_array_constructor(p_block, p_function_info);
			}
			else {
				DataType datatype;
				DataPrecision precision = PRECISION_DEFAULT;

				if (is_token_precision(tk.type)) {
					precision = get_token_precision(tk.type);
					tk = _get_token();
				}

				datatype = get_token_datatype(tk.type);
				if (precision != PRECISION_DEFAULT &&
					_validate_precision(datatype, precision) != OK) {
					return nullptr;
				}

				tk = _get_token();

				if (tk.type == TK_BRACKET_OPEN) {
					// array constructor

					_set_tkpos(prepos);
					expr = _parse_array_constructor(p_block, p_function_info);
				}
				else {
					if (tk.type != TK_PARENTHESIS_OPEN) {
						_set_error(RTR("Expected '(' after the type name."));
						return nullptr;
					}
					// basic type constructor

					OperatorNode* func = alloc_node(Node::NODE_TYPE_OPERATOR);
					func->op = OP_CONSTRUCT;

					if (precision != PRECISION_DEFAULT) {
						func->return_precision_cache = precision;
					}

					VariableNode* funcname = alloc_node(Node::NODE_TYPE_VARIABLE);
					funcname->name = get_datatype_name(datatype);
					func->arguments.push_back(funcname);

					int carg = -1;

					bool ok = _parse_function_arguments(p_block, p_function_info, func, &carg);

					if (carg >= 0) {
						completion_type = COMPLETION_CALL_ARGUMENTS;
						completion_line = tk_line;
						completion_block = p_block;
						completion_function = funcname->name;
						completion_argument = carg;
					}

					if (!ok) {
						return nullptr;
					}

					if (!_validate_function_call(p_block, p_function_info, func,
							&func->return_cache, &func->struct_name)) {
						_set_error(vformat(RTR("No matching constructor found for: '%s'."),
							String(funcname->name)));
						return nullptr;
					}

					expr = _reduce_expression(p_block, func);
				}
			}
		}
		else if (tk.type == TK_IDENTIFIER) {
			_set_tkpos(prepos);

			String identifier;

			StructNode* pstruct = nullptr;
			bool struct_init = false;

			_get_completable_identifier(p_block, COMPLETION_IDENTIFIER, identifier);

			if (shader->structs.has(identifier)) {
				pstruct = shader->structs[identifier].second;
				struct_init = true;
			}

			tk = _get_token();
			if (tk.type == TK_PARENTHESIS_OPEN) {
				if (struct_init) { // a struct constructor

					const String& name = identifier;

					OperatorNode* func = alloc_node(Node::NODE_TYPE_OPERATOR);
					func->op = OP_STRUCT;
					func->struct_name = name;
					func->return_cache = TYPE_STRUCT;
					VariableNode* funcname = alloc_node(Node::NODE_TYPE_VARIABLE);
					funcname->name = name;
					func->arguments.push_back(funcname);

					for (List<ShaderLanguage::MemberNode*>::Element* E = pstruct->members.front();
						 E; E = E->next()) {
						Node* nexpr;

						if (E->get()->array_size != 0) {
							nexpr = _parse_array_constructor(p_block, p_function_info,
								E->get()->get_datatype(), E->get()->struct_name,
								E->get()->array_size);
							if (!nexpr) {
								return nullptr;
							}
						}
						else {
							nexpr = _parse_and_reduce_expression(p_block, p_function_info);
							if (!nexpr) {
								return nullptr;
							}
							if (!_compare_datatypes_in_nodes(E->get(), nexpr)) {
								return nullptr;
							}
						}

						if (E->next()) {
							tk = _get_token();
							if (tk.type != TK_COMMA) {
								_set_expected_error(",");
								return nullptr;
							}
						}
						func->arguments.push_back(nexpr);
					}
					tk = _get_token();
					if (tk.type != TK_PARENTHESIS_CLOSE) {
						_set_expected_error(")");
						return nullptr;
					}

					expr = func;

				}
				else { // a function call

					// Non-builtin function call is forbidden for constant declaration.
					if (is_const_decl) {
						if (shader->functions.has(identifier)) {
							_set_error(RTR("Expected constant expression."));
							return nullptr;
						}
					}

					const String& rname = identifier;
					String name = identifier;

					OperatorNode* func = alloc_node(Node::NODE_TYPE_OPERATOR);
					func->op = OP_CALL;

					VariableNode* funcname = alloc_node(Node::NODE_TYPE_VARIABLE);
					funcname->name = name;
					funcname->rname = name;

					func->arguments.push_back(funcname);

					int carg = -1;

					bool ok = _parse_function_arguments(p_block, p_function_info, func, &carg);

					// Check if block has a variable with the same name as function to prevent
					// shader crash.
					ShaderLanguage::BlockNode* bnode = p_block;
					while (bnode) {
						if (bnode->variables.has(name)) {
							_set_error(RTR("Expected a function name."));
							return nullptr;
						}
						bnode = bnode->parent_block;
					}

					int64_t arg_count = func->arguments.size();
					int64_t arg_count2 = func->arguments.size() - 1;

					// Test if function was parsed first.
					int function_index = -1;
					for (int i = 0, max_valid_args = 0; i < shader->vfunctions.size(); i++) {
						if (!std::get<4>(shader->vfunctions[i]) ||
							std::get<1>(shader->vfunctions[i]) != rname ||
							arg_count2 != std::get<2>(shader->vfunctions[i])->func_arguments.size()) {
							continue;
						}

						bool found = true;
						int valid_args = 0;

						// Search for correct overload.
						for (int j = 1; j < arg_count; j++) {
							const FunctionNode::Argument& a =
								std::get<2>(shader->vfunctions[i])->func_arguments[j - 1];
							Node* b = func->arguments[j];

							if (a.type == b->get_datatype() &&
								a.array_size == b->get_array_size()) {
								if (a.type == TYPE_STRUCT) {
									if (a.struct_name != b->get_datatype_name()) {
										found = false;

									break;
									}
									else {
										valid_args++;
									}
								}
								else {
									valid_args++;
								}
							}
							else {
								if (function_overload_count[rname] == 0 &&
									get_scalar_type(a.type) == a.type &&
									b->type == Node::NODE_TYPE_CONSTANT && a.array_size == 0 &&
									convert_constant(static_cast<ConstantNode*>(b), a.type)) {
									// Implicit cast if no overloads.
									continue;
								}
								found = false;
								break;
							}
						}

						// Using the best match index for completion hint if the function not found.
						if (valid_args > max_valid_args) {
							name = std::get<0>(shader->vfunctions[i]);
							funcname->name = name;
							max_valid_args = valid_args;
						}

						if (!found) {
							continue;
						}

						// Add to current function as dependency.
						for (int j = 0; j < shader->vfunctions.size(); j++) {
							if (std::get<0>(shader->vfunctions[j]) == current_function) {
								std::get<3>(shader->vfunctions.write[j]).insert(name);
								break;
							}
						}

						name = std::get<0>(shader->vfunctions[i]);
						funcname->name = name;

						// See if texture arguments must connect.
						function_index = i;
						break;
					}

					if (carg >= 0) {
						completion_type = COMPLETION_CALL_ARGUMENTS;
						completion_line = tk_line;
						completion_block = p_block;
						completion_function = funcname->name;
						completion_argument = carg;
					}

					if (!ok) {
						return nullptr;
					}

					if (name != current_function) { // Recursion is not allowed.
						// Register call.
						if (calls_info.has(name)) {
							calls_info[current_function].calls.push_back(&calls_info[name]);
						}

						bool is_builtin = false;

						if (is_supported_frag_only_funcs && stages) {
							for (const KeyValue<String, FunctionInfo>& E : *stages) {
								if (E.value.first.second.has(name)) {
									// Register usage of the restricted stage function.
									calls_info[current_function].uses_restricted_items.push_back(
										Pair<String, CallInfo::Item>(
											name, CallInfo::Item(CallInfo::ITEM_TYPE_BUILTIN,
													  _get_tkpos())));
									is_builtin = true;
									break;
								}
							}
						}

						if (!is_builtin) {
							int idx = 0;
							while (frag_only_func_defs[idx]) {
								if (frag_only_func_defs[idx] == name) {
									// If a built-in function not found for the current shader type,
									// then it shouldn't be parsed further.
									if (!is_supported_frag_only_funcs) {
										_set_error(
											vformat(RTR("Built-in function '%s' is not supported "
														"for the '%s' shader type."),
												name, shader_type_identifier));
										return nullptr;
									}
									// Register usage of the restricted function.
									calls_info[current_function].uses_restricted_items.push_back(
										Pair<String, CallInfo::Item>(
											name, CallInfo::Item(CallInfo::ITEM_TYPE_BUILTIN,
													  _get_tkpos())));
									is_builtin = true;
									break;
								}
								idx++;
							}
						}

						// Recursively checks for the restricted function call.
						if (is_supported_frag_only_funcs && current_function == "vertex" &&
							stages->has(current_function) &&
							!_validate_restricted_func(
								name, &calls_info[current_function], is_builtin)) {
							return nullptr;
						}
					}

					bool is_custom_func = false;
					if (!_validate_function_call(p_block, p_function_info, func,
							&func->return_cache, &func->struct_name, &is_custom_func)) {
						_set_error(vformat(
							RTR("No matching function found for: '%s'."), String(funcname->rname)));
						return nullptr;
					}
					completion_class = TAG_GLOBAL; // reset sub-class
					if (function_index >= 0) {
						// connect texture arguments, so we can cache in the
						// argument what type of filter and repeat to use

						FunctionNode* call_function = std::get<2>(shader->vfunctions[function_index]);
						if (call_function) {
							func->return_cache = call_function->get_datatype();
							func->struct_name = call_function->get_datatype_name();
							func->return_array_size = call_function->get_array_size();

							// get current base function
							FunctionNode* base_function = nullptr;
							{
								BlockNode* b = p_block;

								while (b) {
									if (b->parent_function) {
										base_function = b->parent_function;
										break;
									}
									else {
										b = b->parent_block;
									}
								}
							}

							ERR_FAIL_NULL_V(base_function, nullptr); // Bug, wtf.

							for (int i = 0; i < call_function->func_arguments.size(); i++) {
								int argidx = i + 1;
								if (argidx < arg_count) {
									bool error = false;
									Node* n = func->arguments[argidx];
									ArgumentQualifier arg_qual =
										call_function->func_arguments[i].qualifier;
									bool is_out_arg =
										arg_qual != ArgumentQualifier::ARGUMENT_QUALIFIER_IN;

									if (n->type == Node::NODE_TYPE_VARIABLE ||
										n->type == Node::NODE_TYPE_ARRAY) {
										String varname;

										if (n->type == Node::NODE_TYPE_VARIABLE) {
											VariableNode* vn = static_cast<VariableNode*>(n);
											varname = vn->name;
										}
										else { // TYPE_ARRAY
											ArrayNode* an = static_cast<ArrayNode*>(n);
											varname = an->name;
										}

										if (shader->varyings.has(varname)) {
											switch (shader->varyings[varname].stage) {
											case ShaderNode::Varying::STAGE_UNKNOWN:
												if (is_out_arg) {
													error = true;
												}
												break;
											case ShaderNode::Varying::STAGE_VERTEX:
												if (is_out_arg &&
													current_function != varying_function_names[1]) { // inout/out
													error = true;
												}
												break;
											case ShaderNode::Varying::STAGE_FRAGMENT:
												if (!is_out_arg) {
													if (current_function !=
															varying_function_names[0] &&
														current_function !=
															varying_function_names[2]) {
														error = true;
													}
												}
												else if (current_function !=
														   varying_function_names[0]) { // inout/out
													error = true;
												}
												break;
											default:
												break;
											}

											if (error) {
												_set_error(vformat(
													RTR("Varying '%s' cannot be passed for the "
														"'%s' parameter in that context."),
													varname, _get_qualifier_str(arg_qual)));
												return nullptr;
											}
										}
									}

									bool is_const_arg = call_function->func_arguments[i].is_const;

									if (is_const_arg || is_out_arg) {
										String varname;

										if (n->type == Node::NODE_TYPE_CONSTANT ||
											n->type == Node::NODE_TYPE_OPERATOR ||
											n->type == Node::NODE_TYPE_ARRAY_CONSTRUCT) {
											if (!is_const_arg) {
												error = true;
											}
										}
										else if (n->type == Node::NODE_TYPE_ARRAY) {
											ArrayNode* an = static_cast<ArrayNode*>(n);
											if (!is_const_arg &&
												(an->call_expression != nullptr || an->is_const)) {
												error = true;
											}
											varname = an->name;
										}
										else if (n->type == Node::NODE_TYPE_VARIABLE) {
											VariableNode* vn = static_cast<VariableNode*>(n);
											if (vn->is_const && !is_const_arg) {
												error = true;
											}
											varname = vn->name;
										}
										else if (n->type == Node::NODE_TYPE_MEMBER) {
											MemberNode* mn = static_cast<MemberNode*>(n);
											if (mn->basetype_const && is_out_arg) {
												error = true;
											}
										}
										if (!error && varname != String()) {
											if (shader->constants.has(varname)) {
												error = true;
											}
											else if (shader->uniforms.has(varname)) {
												error = true;
											}
											else if (p_function_info.first.first.has(varname)) {
												BuiltInInfo info =
													p_function_info.first.first[varname];
												if (info.first.second) {
													error = true;
												}
											}
										}

										if (error) {
											_set_error(
												vformat(RTR("A constant value cannot be passed for "
															"the '%s' parameter."),
													_get_qualifier_str(arg_qual)));
											return nullptr;
										}
									}
									if (is_sampler_type(call_function->func_arguments[i].type)) {
										// Let's see where our argument comes from.
										String varname;
										if (n->type == Node::NODE_TYPE_VARIABLE) {
											VariableNode* vn = static_cast<VariableNode*>(n);
											varname = vn->name;
										}
										else if (n->type == Node::NODE_TYPE_ARRAY) {
											ArrayNode* an = static_cast<ArrayNode*>(n);
											varname = an->name;
										}

										if (shader->uniforms.has(varname)) {
											// being sampler, this either comes from a uniform
											ShaderNode::Uniform* u = &shader->uniforms[varname];
											ERR_CONTINUE(
												u->type != call_function->func_arguments[i]
															   .type); // this should have been
																	   // validated previously

											if (RendererCompositor::is_xr_enabled() &&
												is_custom_func) {
												ShaderNode::Uniform::Hint hint = u->hint;

												if (hint ==
														ShaderNode::Uniform::HINT_DEPTH_TEXTURE ||
													hint ==
														ShaderNode::Uniform::HINT_SCREEN_TEXTURE ||
													hint == ShaderNode::Uniform::
																HINT_NORMAL_ROUGHNESS_TEXTURE) {
													_set_error(vformat(
														RTR("Unable to pass a multiview texture "
															"sampler as a parameter to a custom "
															"function. Consider sampling it in the "
															"main function and then passing the "
															"vector result to the custom "
															"function."),
														get_uniform_hint_name(hint)));
													return nullptr;
												}
											}

											// propagate
											if (!_propagate_function_call_sampler_uniform_settings(
													name, i, u->filter, u->repeat, u->hint)) {
												return nullptr;
											}
										}
										else if (p_function_info.first.first.has(varname)) {
											if (is_custom_func && varname == SNAME("RADIANCE")) {
												_set_error(
													RTR("Unable to pass RADIANCE texture sampler "
														"as a parameter to a custom function. "
														"Consider sampling it in the main function "
														"and then passing the vector result to the "
														"custom function."));
												return nullptr;
											}

											// a built-in
											if (!_propagate_function_call_sampler_builtin_reference(
													name, i, varname)) {
												return nullptr;
											}
										}
										else {
											// or this comes from an argument, but nothing else can
											// be a sampler
											bool found = false;
											for (int j = 0; j < base_function->func_arguments.size();
												 j++) {
												if (base_function->func_arguments[j].name == varname) {
													if (!base_function->func_arguments[j]
															 .tex_argument_connect.has(
																 call_function->name)) {
														base_function->func_arguments.write[j]
															.tex_argument_connect[call_function
																					  ->name] =
															HashSet<int>();
													}
													base_function->func_arguments.write[j]
														.tex_argument_connect[call_function->name]
														.insert(i);
													found = true;
													break;
												}
											}
											ERR_CONTINUE(!found);
										}
									}
								}
								else {
									break;
								}
							}
						}
					}
					expr = func;
#ifdef DEBUG_ENABLED
					if (check_warnings && is_custom_func) {
						String func_name;

						if (p_block && p_block->parent_function) {
							func_name = p_block->parent_function->name;
						}

						_parse_used_identifier(
							name, IdentifierType::IDENTIFIER_FUNCTION, func_name);
					}
#endif // DEBUG_ENABLED
				}
			}
			else {
				// an identifier

				last_name = identifier;
				last_type = IDENTIFIER_MAX;
				_set_tkpos(pos);

				DataType data_type = TYPE_MAX;
				IdentifierType ident_type = IDENTIFIER_MAX;
				int array_size = 0;
				String struct_name;
				bool is_local = false;

				if (p_block && p_block->block_tag != SubClassTag::TAG_GLOBAL) {
					int idx = 0;
					bool found = false;

					while (builtin_func_defs[idx].name) {
						if (builtin_func_defs[idx].tag == p_block->block_tag &&
							builtin_func_defs[idx].name == identifier) {
							found = true;
							break;
						}
						idx++;
					}
					if (!found) {
						_set_error(vformat(
							RTR("Unknown identifier in expression: '%s'."), String(identifier)));
						return nullptr;
					}
				}
				else {
					if (!_find_identifier(p_block, false, p_function_info, identifier, &data_type,
							&ident_type, &is_const, &array_size, &struct_name)) {
						if (identifier == "SCREEN_TEXTURE" || identifier == "DEPTH_TEXTURE" ||
							identifier == "NORMAL_ROUGHNESS_TEXTURE") {
							String name = String(identifier);
							String name_lower = name.to_lower();
							_set_error(
								vformat(RTR("%s has been removed in favor of using hint_%s with a "
											"uniform.\nTo continue with minimal code changes add "
											"'uniform sampler2D %s : hint_%s, "
											"filter_linear_mipmap;' near the top of your shader."),
									name, name_lower, name, name_lower));
							return nullptr;
						}
						_set_error(vformat(
							RTR("Unknown identifier in expression: '%s'."), String(identifier)));
						return nullptr;
					}
					if (is_const_decl && !is_const) {
						_set_error(RTR("Expected constant expression."));
						return nullptr;
					}
					if (ident_type == IDENTIFIER_FUNCTION) {
						_set_error(vformat(
							RTR("Can't use function as identifier: '%s'."), String(identifier)));
						return nullptr;
					}
#ifdef DEBUG_ENABLED
					if (check_warnings) {
						String func_name;
						BlockNode* b = p_block;

						while (b) {
							if (b->parent_function) {
								func_name = b->parent_function->name;
								break;
							}
							else {
								b = b->parent_block;
							}
						}

						_parse_used_identifier(identifier, ident_type, func_name);
					}
#endif // DEBUG_ENABLED
					if (ident_type == IDENTIFIER_VARYING) {
						TkPos prev_pos = _get_tkpos();
						Token next_token = _get_token();

						// An array of varyings.
						if (next_token.type == TK_BRACKET_OPEN) {
							_get_token(); // Pass constant.
							_get_token(); // Pass TK_BRACKET_CLOSE.
							next_token = _get_token();
						}
						_set_tkpos(prev_pos);

						ShaderNode::Varying& var = shader->varyings[identifier];
						calls_info[current_function].uses_restricted_items.push_back(
							Pair<String, CallInfo::Item>(identifier,
								CallInfo::Item(CallInfo::ITEM_TYPE_VARYING, prev_pos)));

						String error;
						if (is_token_operator_assign(next_token.type)) {
							if (!_validate_varying_assign(shader->varyings[identifier], &error)) {
								_set_error(error);
								return nullptr;
							}
						}
						else {
							if (var.stage == ShaderNode::Varying::STAGE_UNKNOWN &&
								var.type < TYPE_INT) {
								if (current_function == varying_function_names[1]) {
									_set_error(vformat(RTR("Varying with '%s' data type may only "
														   "be used in the '%s' function."),
										get_datatype_name(var.type), "fragment"));
								}
								else {
									_set_error(vformat(RTR("Varying '%s' must be assigned in the "
														   "'%s' function first."),
										identifier, "fragment"));
								}
								return nullptr;
							}
						}
					}
#ifdef DEBUG_ENABLED
					if (check_position_write && ident_type == IDENTIFIER_BUILTIN_VAR) {
						if (String(identifier) == "POSITION") {
							// Check if the user wrote "POSITION = vec4(VERTEX," and warn if they
							// did.
							TkPos prev_pos = _get_tkpos();
							// Reset the position so compiling can continue as normal.
							_set_tkpos(prev_pos);
						}
					}
#endif // DEBUG_ENABLED
					if (is_const) {
						last_type = IDENTIFIER_CONSTANT;
					}
					else {
						last_type = ident_type;
					}

					is_local = ident_type == IDENTIFIER_LOCAL_VAR ||
							   ident_type == IDENTIFIER_FUNCTION_ARGUMENT;
				}

				Node* index_expression = nullptr;
				Node* call_expression = nullptr;
				Node* assign_expression = nullptr;

				if (array_size > 0) {
					prepos = _get_tkpos();
					tk = _get_token();

					if (tk.type == TK_OP_ASSIGN) {
						if (is_const) {
							_set_error(RTR("Constants cannot be modified."));
							return nullptr;
						}
						assign_expression = _parse_array_constructor(
							p_block, p_function_info, data_type, struct_name, array_size);
						if (!assign_expression) {
							return nullptr;
						}
					}
					else if (tk.type == TK_PERIOD) {
						completion_class = TAG_ARRAY;
						if (p_block != nullptr) {
							p_block->block_tag = SubClassTag::TAG_ARRAY;
						}
						call_expression = _parse_and_reduce_expression(p_block, p_function_info);
						if (p_block != nullptr) {
							p_block->block_tag = SubClassTag::TAG_GLOBAL;
						}
						if (!call_expression) {
							return nullptr;
						}
					}
					else if (tk.type == TK_BRACKET_OPEN) { // indexing
						index_expression = _parse_and_reduce_expression(p_block, p_function_info);
						if (!index_expression) {
							return nullptr;
						}

						if (index_expression->get_array_size() != 0 ||
							(index_expression->get_datatype() != TYPE_INT &&
								index_expression->get_datatype() != TYPE_UINT)) {
							_set_error(RTR("Only integer expressions are allowed for indexing."));
							return nullptr;
						}

						if (index_expression->type == Node::NODE_TYPE_CONSTANT) {
							ConstantNode* cnode = static_cast<ConstantNode*>(index_expression);
							if (cnode) {
								if (!cnode->values.is_empty()) {
									int value = cnode->values[0].sint;
									if (value < 0 || value >= array_size) {
										_set_error(vformat(RTR("Index [%d] out of range [%d..%d]."),
											value, 0, array_size - 1));
										return nullptr;
									}
								}
							}
						}

						tk = _get_token();
						if (tk.type != TK_BRACKET_CLOSE) {
							_set_expected_error("]");
							return nullptr;
						}
					}
					else {
						_set_tkpos(prepos);
					}

					ArrayNode* arrname = alloc_node(Node::NODE_TYPE_ARRAY);
					arrname->name = identifier;
					arrname->datatype_cache = data_type;
					arrname->struct_name = struct_name;
					arrname->index_expression = index_expression;
					arrname->call_expression = call_expression;
					arrname->assign_expression = assign_expression;
					arrname->is_const = is_const;
					arrname->array_size = array_size;
					arrname->is_local = is_local;
					expr = arrname;
				}
				else {
					VariableNode* varname = alloc_node(Node::NODE_TYPE_VARIABLE);
					varname->name = identifier;
					varname->datatype_cache = data_type;
					varname->is_const = is_const;
					varname->struct_name = struct_name;
					varname->is_local = is_local;
					expr = varname;
				}
			}
		}
		else if (tk.type == TK_OP_ADD) {
			continue; // this one does nothing
		}
		else if (tk.type == TK_OP_SUB || tk.type == TK_OP_NOT || tk.type == TK_OP_BIT_INVERT ||
				   tk.type == TK_OP_INCREMENT || tk.type == TK_OP_DECREMENT) {
			Expression e;
			e.is_op = true;

			switch (tk.type) {
			case TK_OP_SUB:
				e.op = OP_NEGATE;
				break;
			case TK_OP_NOT:
				e.op = OP_NOT;
				break;
			case TK_OP_BIT_INVERT:
				e.op = OP_BIT_INVERT;
				break;
			case TK_OP_INCREMENT:
				e.op = OP_INCREMENT;
				break;
			case TK_OP_DECREMENT:
				e.op = OP_DECREMENT;
				break;
			default:
				ERR_FAIL_V(nullptr);
			}

			expression.push_back(e);
			continue;
		}
		else {
			bool valid = false;
			if (p_block && p_block->block_type == BlockNode::BLOCK_TYPE_FOR_EXPRESSION &&
				tk.type == TK_PARENTHESIS_CLOSE) {
				valid = true;
				_set_tkpos(prepos);

				OperatorNode* func = alloc_node(Node::NODE_TYPE_OPERATOR);
				func->op = OP_EMPTY;
				expr = func;
			}
			if (!valid) {
				if (tk.type != TK_SEMICOLON) {
					_set_error(
						vformat(RTR("Expected expression, found: '%s'."), get_token_text(tk)));
					return nullptr;
				}
				else {
					_set_tkpos(prepos);

					OperatorNode* func = alloc_node(Node::NODE_TYPE_OPERATOR);
					func->op = OP_EMPTY;
					expr = func;
				}
			}
		}

		ERR_FAIL_NULL_V(expr, nullptr);

		/* OK now see what's NEXT to the operator.. */

		while (true) {
			TkPos pos2 = _get_tkpos();
			tk = _get_token();

			if (tk.type == TK_CURSOR) {
				// do nothing
			}
			else if (tk.type == TK_PERIOD) {
#ifdef DEBUG_ENABLED
				uint32_t prev_keyword_completion_context = keyword_completion_context;
				keyword_completion_context = CF_UNSPECIFIED;
#endif

				DataType dt = expr->get_datatype();
				String st = expr->get_datatype_name();

				if (!expr->is_indexed() && expr->get_array_size() > 0) {
					completion_class = TAG_ARRAY;
					if (p_block != nullptr) {
						p_block->block_tag = SubClassTag::TAG_ARRAY;
					}
					Node* call_expression = _parse_and_reduce_expression(p_block, p_function_info);
					if (p_block != nullptr) {
						p_block->block_tag = SubClassTag::TAG_GLOBAL;
					}
					if (!call_expression) {
						return nullptr;
					}
					expr = call_expression;
					break;
				}

				String identifier;
				if (_get_completable_identifier(p_block,
						dt == TYPE_STRUCT ? COMPLETION_STRUCT : COMPLETION_INDEX, identifier)) {
					if (dt == TYPE_STRUCT) {
						completion_struct = st;
					}
					else {
						completion_base = dt;
					}
				}

				if (identifier == String()) {
					_set_error(RTR("Expected an identifier as a member."));
					return nullptr;
				}
				String ident = identifier;

				bool ok = true;
				bool repeated = false;
				DataType member_type = TYPE_VOID;
				String member_struct_name = "";
				int array_size = 0;

				RBSet<char> position_symbols;
				RBSet<char> color_symbols;
				RBSet<char> texture_symbols;

				bool mix_error = false;

				switch (dt) {
				case TYPE_STRUCT: {
					ok = false;
					String member_name = String(ident.ptr());
					if (shader->structs.has(st)) {
						StructNode* n = shader->structs[st].second;
						for (const MemberNode* E : n->members) {
							if (String(E->name) == member_name) {
								member_type = E->datatype;
								array_size = E->array_size;
								if (member_type == TYPE_STRUCT) {
									member_struct_name = E->struct_name;
								}
								ok = true;
								break;
							}
						}
					}

				} break;
				case TYPE_BVEC2:
				case TYPE_IVEC2:
				case TYPE_UVEC2:
				case TYPE_VEC2: {
					int l = ident.length();
					if (l == 1) {
						member_type = DataType(dt - 1);
					}
					else if (l == 2) {
						member_type = dt;
					}
					else if (l == 3) {
						member_type = DataType(dt + 1);
					}
					else if (l == 4) {
						member_type = DataType(dt + 2);
					}
					else {
						ok = false;
						break;
					}

					const char32_t* c = ident.ptr();
					for (int i = 0; i < l; i++) {
						switch (c[i]) {
						case 'r':
						case 'g':
							if (position_symbols.size() > 0 || texture_symbols.size() > 0) {
								mix_error = true;
								break;
							}
							if (!color_symbols.has(c[i])) {
								color_symbols.insert(c[i]);
							}
							else {
								repeated = true;
							}
							break;
						case 'x':
						case 'y':
							if (color_symbols.size() > 0 || texture_symbols.size() > 0) {
								mix_error = true;
								break;
							}
							if (!position_symbols.has(c[i])) {
								position_symbols.insert(c[i]);
							}
							else {
								repeated = true;
							}
							break;
						case 's':
						case 't':
							if (color_symbols.size() > 0 || position_symbols.size() > 0) {
								mix_error = true;
								break;
							}
							if (!texture_symbols.has(c[i])) {
								texture_symbols.insert(c[i]);
							}
							else {
								repeated = true;
							}
							break;
						default:
							ok = false;
							break;
						}
					}

				} break;
				case TYPE_BVEC3:
				case TYPE_IVEC3:
				case TYPE_UVEC3:
				case TYPE_VEC3: {
					int l = ident.length();
					if (l == 1) {
						member_type = DataType(dt - 2);
					}
					else if (l == 2) {
						member_type = DataType(dt - 1);
					}
					else if (l == 3) {
						member_type = dt;
					}
					else if (l == 4) {
						member_type = DataType(dt + 1);
					}
					else {
						ok = false;
						break;
					}

					const char32_t* c = ident.ptr();
					for (int i = 0; i < l; i++) {
						switch (c[i]) {
						case 'r':
						case 'g':
						case 'b':
							if (position_symbols.size() > 0 || texture_symbols.size() > 0) {
								mix_error = true;
								break;
							}
							if (!color_symbols.has(c[i])) {
								color_symbols.insert(c[i]);
							}
							else {
								repeated = true;
							}
							break;
						case 'x':
						case 'y':
						case 'z':
							if (color_symbols.size() > 0 || texture_symbols.size() > 0) {
								mix_error = true;
								break;
							}
							if (!position_symbols.has(c[i])) {
								position_symbols.insert(c[i]);
							}
							else {
								repeated = true;
							}
							break;
						case 's':
						case 't':
						case 'p':
							if (color_symbols.size() > 0 || position_symbols.size() > 0) {
								mix_error = true;
								break;
							}
							if (!texture_symbols.has(c[i])) {
								texture_symbols.insert(c[i]);
							}
							else {
								repeated = true;
							}
							break;
						default:
							ok = false;
							break;
						}
					}

				} break;
				case TYPE_BVEC4:
				case TYPE_IVEC4:
				case TYPE_UVEC4:
				case TYPE_VEC4: {
					int l = ident.length();
					if (l == 1) {
						member_type = DataType(dt - 3);
					}
					else if (l == 2) {
						member_type = DataType(dt - 2);
					}
					else if (l == 3) {
						member_type = DataType(dt - 1);
					}
					else if (l == 4) {
						member_type = dt;
					}
					else {
						ok = false;
						break;
					}

					const char32_t* c = ident.ptr();
					for (int i = 0; i < l; i++) {
						switch (c[i]) {
						case 'r':
						case 'g':
						case 'b':
						case 'a':
							if (position_symbols.size() > 0 || texture_symbols.size() > 0) {
								mix_error = true;
								break;
							}
							if (!color_symbols.has(c[i])) {
								color_symbols.insert(c[i]);
							}
							else {
								repeated = true;
							}
							break;
						case 'x':
						case 'y':
						case 'z':
						case 'w':
							if (color_symbols.size() > 0 || texture_symbols.size() > 0) {
								mix_error = true;
								break;
							}
							if (!position_symbols.has(c[i])) {
								position_symbols.insert(c[i]);
							}
							else {
								repeated = true;
							}
							break;
						case 's':
						case 't':
						case 'p':
						case 'q':
							if (color_symbols.size() > 0 || position_symbols.size() > 0) {
								mix_error = true;
								break;
							}
							if (!texture_symbols.has(c[i])) {
								texture_symbols.insert(c[i]);
							}
							else {
								repeated = true;
							}
							break;
						default:
							ok = false;
							break;
						}
					}

				} break;

				default: {
					ok = false;
				}
				}

				if (mix_error) {
					_set_error(vformat(
						RTR("Cannot combine symbols from different sets in expression '.%s'."),
						ident));
					return nullptr;
				}

				if (!ok) {
					_set_error(vformat(RTR("Invalid member for '%s' expression: '.%s'."),
						(dt == TYPE_STRUCT ? st : get_datatype_name(dt)), ident));
					return nullptr;
				}

				MemberNode* mn = alloc_node(Node::NODE_TYPE_MEMBER);
				mn->basetype = dt;
				mn->basetype_const = is_const;
				mn->datatype = member_type;
				mn->base_struct_name = st;
				mn->struct_name = member_struct_name;
				mn->array_size = array_size;
				mn->name = ident;
				mn->owner = expr;
				mn->has_swizzling_duplicates = repeated;

				if (array_size > 0) {
					TkPos prev_pos = _get_tkpos();
					tk = _get_token();
					if (tk.type == TK_OP_ASSIGN) {
						if (last_type == IDENTIFIER_CONSTANT) {
							_set_error(RTR("Constants cannot be modified."));
							return nullptr;
						}
						Node* assign_expression = _parse_array_constructor(
							p_block, p_function_info, member_type, member_struct_name, array_size);
						if (!assign_expression) {
							return nullptr;
						}
						mn->assign_expression = assign_expression;
					}
					else if (tk.type == TK_PERIOD) {
						completion_class = TAG_ARRAY;
						if (p_block != nullptr) {
							p_block->block_tag = SubClassTag::TAG_ARRAY;
						}
						mn->call_expression =
							_parse_and_reduce_expression(p_block, p_function_info);
						if (p_block != nullptr) {
							p_block->block_tag = SubClassTag::TAG_GLOBAL;
						}
						if (!mn->call_expression) {
							return nullptr;
						}
					}
					else if (tk.type == TK_BRACKET_OPEN) {
						Node* index_expression =
							_parse_and_reduce_expression(p_block, p_function_info);
						if (!index_expression) {
							return nullptr;
						}

						if (index_expression->get_array_size() != 0 ||
							(index_expression->get_datatype() != TYPE_INT &&
								index_expression->get_datatype() != TYPE_UINT)) {
							_set_error(RTR("Only integer expressions are allowed for indexing."));
							return nullptr;
						}

						if (index_expression->type == Node::NODE_TYPE_CONSTANT) {
							ConstantNode* cnode = static_cast<ConstantNode*>(index_expression);
							if (cnode) {
								if (!cnode->values.is_empty()) {
									int value = cnode->values[0].sint;
									if (value < 0 || value >= array_size) {
										_set_error(vformat(RTR("Index [%d] out of range [%d..%d]."),
											value, 0, array_size - 1));
										return nullptr;
									}
								}
							}
						}

						tk = _get_token();
						if (tk.type != TK_BRACKET_CLOSE) {
							_set_expected_error("]");
							return nullptr;
						}
						mn->index_expression = index_expression;
					}
					else {
						_set_tkpos(prev_pos);
					}
				}
				expr = mn;

#ifdef DEBUG_ENABLED
				keyword_completion_context = prev_keyword_completion_context;
#endif

				// todo
				// member (period) has priority over any operator
				// creates a subindexing expression in place

				/*}
				else if (tk.type==TK_BRACKET_OPEN) {
				//todo
				//subindexing has priority over any operator
				//creates a subindexing expression in place

	*/
			}
			else if (tk.type == TK_BRACKET_OPEN) {
				Node* index = _parse_and_reduce_expression(p_block, p_function_info);
				if (!index) {
					return nullptr;
				}

				if (index->get_array_size() != 0 ||
					(index->get_datatype() != TYPE_INT && index->get_datatype() != TYPE_UINT)) {
					_set_error(RTR("Only integer expressions are allowed for indexing."));
					return nullptr;
				}

				DataType member_type = TYPE_VOID;
				String member_struct_name;

				if (expr->get_array_size() > 0) {
					if (index->type == Node::NODE_TYPE_CONSTANT) {
						uint32_t index_constant = static_cast<ConstantNode*>(index)->values[0].uint;
						if (index_constant >= (uint32_t)expr->get_array_size()) {
							_set_error(vformat(RTR("Index [%d] out of range [%d..%d]."),
								index_constant, 0, expr->get_array_size() - 1));
							return nullptr;
						}
					}
					member_type = expr->get_datatype();
					if (member_type == TYPE_STRUCT) {
						member_struct_name = expr->get_datatype_name();
					}
				}
				else {
					switch (expr->get_datatype()) {
					case TYPE_BVEC2:
					case TYPE_VEC2:
					case TYPE_IVEC2:
					case TYPE_UVEC2:
					case TYPE_MAT2:
						if (index->type == Node::NODE_TYPE_CONSTANT) {
							uint32_t index_constant =
								static_cast<ConstantNode*>(index)->values[0].uint;
							if (index_constant >= 2) {
								_set_error(vformat(RTR("Index [%d] out of range [%d..%d]."),
									index_constant, 0, 1));
								return nullptr;
							}
						}

						switch (expr->get_datatype()) {
						case TYPE_BVEC2:
							member_type = TYPE_BOOL;
							break;
						case TYPE_VEC2:
							member_type = TYPE_FLOAT;
							break;
						case TYPE_IVEC2:
							member_type = TYPE_INT;
							break;
						case TYPE_UVEC2:
							member_type = TYPE_UINT;
							break;
						case TYPE_MAT2:
							member_type = TYPE_VEC2;
							break;
						default:
							break;
						}

						break;
					case TYPE_BVEC3:
					case TYPE_VEC3:
					case TYPE_IVEC3:
					case TYPE_UVEC3:
					case TYPE_MAT3:
						if (index->type == Node::NODE_TYPE_CONSTANT) {
							uint32_t index_constant =
								static_cast<ConstantNode*>(index)->values[0].uint;
							if (index_constant >= 3) {
								_set_error(vformat(RTR("Index [%d] out of range [%d..%d]."),
									index_constant, 0, 2));
								return nullptr;
							}
						}

						switch (expr->get_datatype()) {
						case TYPE_BVEC3:
							member_type = TYPE_BOOL;
							break;
						case TYPE_VEC3:
							member_type = TYPE_FLOAT;
							break;
						case TYPE_IVEC3:
							member_type = TYPE_INT;
							break;
						case TYPE_UVEC3:
							member_type = TYPE_UINT;
							break;
						case TYPE_MAT3:
							member_type = TYPE_VEC3;
							break;
						default:
							break;
						}
						break;
					case TYPE_BVEC4:
					case TYPE_VEC4:
					case TYPE_IVEC4:
					case TYPE_UVEC4:
					case TYPE_MAT4:
						if (index->type == Node::NODE_TYPE_CONSTANT) {
							uint32_t index_constant =
								static_cast<ConstantNode*>(index)->values[0].uint;
							if (index_constant >= 4) {
								_set_error(vformat(RTR("Index [%d] out of range [%d..%d]."),
									index_constant, 0, 3));
								return nullptr;
							}
						}

						switch (expr->get_datatype()) {
						case TYPE_BVEC4:
							member_type = TYPE_BOOL;
							break;
						case TYPE_VEC4:
							member_type = TYPE_FLOAT;
							break;
						case TYPE_IVEC4:
							member_type = TYPE_INT;
							break;
						case TYPE_UVEC4:
							member_type = TYPE_UINT;
							break;
						case TYPE_MAT4:
							member_type = TYPE_VEC4;
							break;
						default:
							break;
						}
						break;
					default: {
						_set_error(vformat(RTR("An object of type '%s' can't be indexed."),
							(expr->get_datatype() == TYPE_STRUCT
									? expr->get_datatype_name()
									: get_datatype_name(expr->get_datatype()))));
						return nullptr;
					}
					}
				}
				OperatorNode* op = alloc_node(Node::NODE_TYPE_OPERATOR);
				op->op = OP_INDEX;
				op->return_cache = member_type;
				op->struct_name = member_struct_name;
				op->arguments.push_back(expr);
				op->arguments.push_back(index);
				expr = op;

				tk = _get_token();
				if (tk.type != TK_BRACKET_CLOSE) {
					_set_expected_error("]");
					return nullptr;
				}

			}
			else if (tk.type == TK_OP_INCREMENT || tk.type == TK_OP_DECREMENT) {
				OperatorNode* op = alloc_node(Node::NODE_TYPE_OPERATOR);
				op->op = tk.type == TK_OP_DECREMENT ? OP_POST_DECREMENT : OP_POST_INCREMENT;
				op->arguments.push_back(expr);

				if (!_validate_operator(
						p_block, p_function_info, op, &op->return_cache, &op->return_array_size)) {
					_set_error(RTR("Invalid base type for increment/decrement operator."));
					return nullptr;
				}

				String error;
				if (!_validate_assign(expr, p_function_info, &error)) {
					_set_error(error);
					return nullptr;
				}
				expr = op;
			}
			else {
				_set_tkpos(pos2);
				break;
			}
		}

		Expression e;
		e.is_op = false;
		e.node = expr;
		expression.push_back(e);

		pos = _get_tkpos();
		tk = _get_token();

		if (p_previous_expression_info != nullptr &&
			tk.type == p_previous_expression_info->second.first &&
			!p_previous_expression_info->second.second) {
			break;
		}

		if (is_token_operator(tk.type)) {
			Expression o;
			o.is_op = true;

			switch (tk.type) {
			case TK_OP_EQUAL:
				o.op = OP_EQUAL;
				break;
			case TK_OP_NOT_EQUAL:
				o.op = OP_NOT_EQUAL;
				break;
			case TK_OP_LESS:
				o.op = OP_LESS;
				break;
			case TK_OP_LESS_EQUAL:
				o.op = OP_LESS_EQUAL;
				break;
			case TK_OP_GREATER:
				o.op = OP_GREATER;
				break;
			case TK_OP_GREATER_EQUAL:
				o.op = OP_GREATER_EQUAL;
				break;
			case TK_OP_AND:
				o.op = OP_AND;
				break;
			case TK_OP_OR:
				o.op = OP_OR;
				break;
			case TK_OP_ADD:
				o.op = OP_ADD;
				break;
			case TK_OP_SUB:
				o.op = OP_SUB;
				break;
			case TK_OP_MUL:
				o.op = OP_MUL;
				break;
			case TK_OP_DIV:
				o.op = OP_DIV;
				break;
			case TK_OP_MOD:
				o.op = OP_MOD;
				break;
			case TK_OP_SHIFT_LEFT:
				o.op = OP_SHIFT_LEFT;
				break;
			case TK_OP_SHIFT_RIGHT:
				o.op = OP_SHIFT_RIGHT;
				break;
			case TK_OP_ASSIGN:
				o.op = OP_ASSIGN;
				break;
			case TK_OP_ASSIGN_ADD:
				o.op = OP_ASSIGN_ADD;
				break;
			case TK_OP_ASSIGN_SUB:
				o.op = OP_ASSIGN_SUB;
				break;
			case TK_OP_ASSIGN_MUL:
				o.op = OP_ASSIGN_MUL;
				break;
			case TK_OP_ASSIGN_DIV:
				o.op = OP_ASSIGN_DIV;
				break;
			case TK_OP_ASSIGN_MOD:
				o.op = OP_ASSIGN_MOD;
				break;
			case TK_OP_ASSIGN_SHIFT_LEFT:
				o.op = OP_ASSIGN_SHIFT_LEFT;
				break;
			case TK_OP_ASSIGN_SHIFT_RIGHT:
				o.op = OP_ASSIGN_SHIFT_RIGHT;
				break;
			case TK_OP_ASSIGN_BIT_AND:
				o.op = OP_ASSIGN_BIT_AND;
				break;
			case TK_OP_ASSIGN_BIT_OR:
				o.op = OP_ASSIGN_BIT_OR;
				break;
			case TK_OP_ASSIGN_BIT_XOR:
				o.op = OP_ASSIGN_BIT_XOR;
				break;
			case TK_OP_BIT_AND:
				o.op = OP_BIT_AND;
				break;
			case TK_OP_BIT_OR:
				o.op = OP_BIT_OR;
				break;
			case TK_OP_BIT_XOR:
				o.op = OP_BIT_XOR;
				break;
			case TK_QUESTION:
				o.op = OP_SELECT_IF;
				break;
			case TK_COLON:
				o.op = OP_SELECT_ELSE;
				break;
			default: {
				_set_error(
					vformat(RTR("Invalid token for the operator: '%s'."), get_token_text(tk)));
				return nullptr;
			}
			}

			expression.push_back(o);

			if (o.op == OP_SELECT_IF) {
				ExpressionInfo info;
				info.first = &expression;
				info.second.first = TK_COLON;

				expr = _parse_and_reduce_expression(p_block, p_function_info, &info);
				if (!expr) {
					return nullptr;
				}

				expression.push_back({true, {OP_SELECT_ELSE}});

				if (p_previous_expression_info != nullptr) {
					info.second.second = p_previous_expression_info->second.second;
				}
				else {
					info.second.second = true;
				}

				expr = _parse_and_reduce_expression(p_block, p_function_info, &info);
				if (!expr) {
					return nullptr;
				}

				break;
			}
		}
		else {
			_set_tkpos(pos); // something else, so rollback and end
			break;
		}
	}

	/* Reduce the set set of expressions and place them in an operator tree, respecting precedence
	 */

	while (expression.size() > 1) {
		int next_op = -1;
		int min_priority = 0xFFFFF;
		bool is_unary = false;
		bool is_ternary = false;

		for (int i = 0; i < expression.size(); i++) {
			if (!expression[i].is_op) {
				continue;
			}

			bool unary = false;
			bool ternary = false;
			Operator op = expression[i].op;

			int priority;
			switch (op) {
			case OP_EQUAL:
				priority = 8;
				break;
			case OP_NOT_EQUAL:
				priority = 8;
				break;
			case OP_LESS:
				priority = 7;
				break;
			case OP_LESS_EQUAL:
				priority = 7;
				break;
			case OP_GREATER:
				priority = 7;
				break;
			case OP_GREATER_EQUAL:
				priority = 7;
				break;
			case OP_AND:
				priority = 12;
				break;
			case OP_OR:
				priority = 14;
				break;
			case OP_NOT:
				priority = 3;
				unary = true;
				break;
			case OP_NEGATE:
				priority = 3;
				unary = true;
				break;
			case OP_ADD:
				priority = 5;
				break;
			case OP_SUB:
				priority = 5;
				break;
			case OP_MUL:
				priority = 4;
				break;
			case OP_DIV:
				priority = 4;
				break;
			case OP_MOD:
				priority = 4;
				break;
			case OP_SHIFT_LEFT:
				priority = 6;
				break;
			case OP_SHIFT_RIGHT:
				priority = 6;
				break;
			case OP_ASSIGN:
				priority = 16;
				break;
			case OP_ASSIGN_ADD:
				priority = 16;
				break;
			case OP_ASSIGN_SUB:
				priority = 16;
				break;
			case OP_ASSIGN_MUL:
				priority = 16;
				break;
			case OP_ASSIGN_DIV:
				priority = 16;
				break;
			case OP_ASSIGN_MOD:
				priority = 16;
				break;
			case OP_ASSIGN_SHIFT_LEFT:
				priority = 16;
				break;
			case OP_ASSIGN_SHIFT_RIGHT:
				priority = 16;
				break;
			case OP_ASSIGN_BIT_AND:
				priority = 16;
				break;
			case OP_ASSIGN_BIT_OR:
				priority = 16;
				break;
			case OP_ASSIGN_BIT_XOR:
				priority = 16;
				break;
			case OP_BIT_AND:
				priority = 9;
				break;
			case OP_BIT_OR:
				priority = 11;
				break;
			case OP_BIT_XOR:
				priority = 10;
				break;
			case OP_BIT_INVERT:
				priority = 3;
				unary = true;
				break;
			case OP_INCREMENT:
				priority = 3;
				unary = true;
				break;
			case OP_DECREMENT:
				priority = 3;
				unary = true;
				break;
			case OP_SELECT_IF:
				priority = 15;
				ternary = true;
				break;
			case OP_SELECT_ELSE:
				priority = 15;
				ternary = true;
				break;

			default:
				ERR_FAIL_V(nullptr); // unexpected operator
			}

			if (priority < min_priority) {
				// < is used for left to right (default)
				// <= is used for right to left
				next_op = i;
				min_priority = priority;
				is_unary = unary;
				is_ternary = ternary;
			}
		}

		ERR_FAIL_COND_V(next_op == -1, nullptr);

		// OK! create operator..
		if (is_unary) {
			int expr_pos = next_op;
			while (expression[expr_pos].is_op) {
				expr_pos++;
				if (expr_pos == expression.size()) {
					// can happen..
					_set_error(RTR("Unexpected end of expression."));
					return nullptr;
				}
			}

			// consecutively do unary operators
			for (int i = expr_pos - 1; i >= next_op; i--) {
				OperatorNode* op = alloc_node(Node::NODE_TYPE_OPERATOR);
				op->op = expression[i].op;

				String error;
				if ((op->op == OP_INCREMENT || op->op == OP_DECREMENT) &&
					!_validate_assign(expression[i + 1].node, p_function_info, &error)) {
					_set_error(error);
					return nullptr;
				}
				op->arguments.push_back(expression[i + 1].node);

				expression.write[i].is_op = false;
				expression.write[i].node = op;

				if (!_validate_operator(
						p_block, p_function_info, op, &op->return_cache, &op->return_array_size)) {
					if (error_set) {
						return nullptr;
					}

					String at;
					for (int j = 0; j < op->arguments.size(); j++) {
						if (j > 0) {
							at += ", ";
						}
						at += get_datatype_name(op->arguments[j]->get_datatype());
						if (!op->arguments[j]->is_indexed() &&
							op->arguments[j]->get_array_size() > 0) {
							at += "[";
							at += itos(op->arguments[j]->get_array_size());
							at += "]";
						}
					}
					_set_error(vformat(RTR("Invalid arguments to unary operator '%s': %s."),
						get_operator_text(op->op), at));
					return nullptr;
				}
				expression.write[i].node = _reduce_expression(p_block, expression.write[i].node);
				expression.remove_at(i + 1);
			}

		}
		else if (is_ternary) {
			if (next_op < 1 || next_op >= (expression.size() - 1)) {
				_set_parsing_error();
				ERR_FAIL_V(nullptr);
			}

			if (next_op + 2 >= expression.size() || !expression[next_op + 2].is_op ||
				expression[next_op + 2].op != OP_SELECT_ELSE) {
				_set_error(RTR("Missing matching ':' for select operator."));
				return nullptr;
			}

			OperatorNode* op = alloc_node(Node::NODE_TYPE_OPERATOR);
			op->op = expression[next_op].op;
			op->arguments.push_back(expression[next_op - 1].node);
			op->arguments.push_back(expression[next_op + 1].node);
			op->arguments.push_back(expression[next_op + 3].node);

			expression.write[next_op - 1].is_op = false;
			expression.write[next_op - 1].node = op;
			if (!_validate_operator(p_block, p_function_info, op, &op->return_cache,
					&op->return_array_size, &op->struct_name)) {
				if (error_set) {
					return nullptr;
				}

				String at;
				for (int i = 0; i < op->arguments.size(); i++) {
					if (i > 0) {
						at += ", ";
					}
					DataType dt = op->arguments[i]->get_datatype();
					if (dt == TYPE_STRUCT) {
						at += op->arguments[i]->get_datatype_name();
					}
					else {
						at += get_datatype_name(dt);
					}
					if (!op->arguments[i]->is_indexed() && op->arguments[i]->get_array_size() > 0) {
						at += "[";
						at += itos(op->arguments[i]->get_array_size());
						at += "]";
					}
				}
				_set_error(vformat(RTR("Invalid argument to ternary operator: '%s'."), at));
				return nullptr;
			}

			for (int i = 0; i < 4; i++) {
				expression.remove_at(next_op);
			}

		}
		else {
			if (next_op < 1 || next_op >= (expression.size() - 1)) {
				_set_parsing_error();
				ERR_FAIL_V(nullptr);
			}

			OperatorNode* op = alloc_node(Node::NODE_TYPE_OPERATOR);
			op->op = expression[next_op].op;

			if (expression[next_op - 1].is_op) {
				_set_parsing_error();
				ERR_FAIL_V(nullptr);
			}

			if (_is_operator_assign(op->op)) {
				if (p_block && expression[next_op - 1].node->type == Node::NODE_TYPE_VARIABLE) {
					VariableNode* vn = static_cast<VariableNode*>(expression[next_op - 1].node);
					p_block->use_op_eval = vn->is_const;
				}

				String assign_message;
				if (!_validate_assign(
						expression[next_op - 1].node, p_function_info, &assign_message)) {
					_set_error(assign_message);
					return nullptr;
				}
			}

			if (expression[next_op + 1].is_op) {
				// this is not invalid and can really appear
				// but it becomes invalid anyway because no binary op
				// can be followed by a unary op in a valid combination,
				// due to how precedence works, unaries will always disappear first

				_set_parsing_error();
			}

			op->arguments.push_back(expression[next_op - 1].node); // expression goes as left
			op->arguments.push_back(expression[next_op + 1].node); // next expression goes as right
			expression.write[next_op - 1].node = op;

			// replace all 3 nodes by this operator and make it an expression

			if (!_validate_operator(
					p_block, p_function_info, op, &op->return_cache, &op->return_array_size)) {
				if (error_set) {
					return nullptr;
				}

				String at;
				for (int i = 0; i < op->arguments.size(); i++) {
					if (i > 0) {
						at += ", ";
					}
					if (op->arguments[i]->get_datatype() == TYPE_STRUCT) {
						at += op->arguments[i]->get_datatype_name();
					}
					else {
						at += get_datatype_name(op->arguments[i]->get_datatype());
					}
					if (!op->arguments[i]->is_indexed() && op->arguments[i]->get_array_size() > 0) {
						at += "[";
						at += itos(op->arguments[i]->get_array_size());
						at += "]";
					}
				}
				_set_error(vformat(RTR("Invalid arguments to operator '%s': '%s'."),
					get_operator_text(op->op), at));
				return nullptr;
			}

			expression.remove_at(next_op);
			expression.remove_at(next_op);
		}
	}

	if (p_block) {
		p_block->use_op_eval = true;
	}

	if (p_previous_expression_info != nullptr) {
		p_previous_expression_info->first->push_back(expression[0]);
	}

	return expression[0].node;
}

ShaderLanguage::Node* ShaderLanguage::_reduce_expression(
	BlockNode* p_block, ShaderLanguage::Node* p_node)
{
	if (p_node->type != Node::NODE_TYPE_OPERATOR) {
		return p_node;
	}

	// for now only reduce simple constructors
	OperatorNode* op = static_cast<OperatorNode*>(p_node);

	if (op->op == OP_CONSTRUCT) {
		ERR_FAIL_COND_V(op->arguments[0]->type != Node::NODE_TYPE_VARIABLE, p_node);

		DataType type = op->get_datatype();
		DataType base = get_scalar_type(type);
		int cardinality = get_cardinality(type);

		Vector<Scalar> values;

		for (int i = 1; i < op->arguments.size(); i++) {
			op->arguments.write[i] = _reduce_expression(p_block, op->arguments[i]);
			if (op->arguments[i]->type == Node::NODE_TYPE_CONSTANT) {
				ConstantNode* cn = static_cast<ConstantNode*>(op->arguments[i]);

				if (get_scalar_type(cn->datatype) == base) {
					for (int j = 0; j < cn->values.size(); j++) {
						values.push_back(cn->values[j]);
					}
				}
				else if (get_scalar_type(cn->datatype) == cn->datatype) {
					Scalar v;
					if (!convert_constant(cn, base, &v)) {
						return p_node;
					}
					values.push_back(v);
				}
				else {
					return p_node;
				}

			}
			else {
				return p_node;
			}
		}

		if (values.size() == 1) {
			if (type >= TYPE_MAT2 && type <= TYPE_MAT4) {
				Scalar value = values[0];
				Scalar zero;
				zero.real = 0.0f;
				int size = 2 + (type - TYPE_MAT2);

				values.clear();
				for (int i = 0; i < size; i++) {
					for (int j = 0; j < size; j++) {
						values.push_back(i == j ? value : zero);
					}
				}
			}
			else {
				Scalar value = values[0];
				for (int i = 1; i < cardinality; i++) {
					values.push_back(value);
				}
			}
		}
		else if (values.size() != cardinality) {
			ERR_PRINT("Failed to reduce expression, values and cardinality mismatch.");
			return p_node;
		}

		ConstantNode* cn = alloc_node(Node::NODE_TYPE_CONSTANT);
		cn->datatype = op->get_datatype();
		cn->values = values;
		return cn;
	}
	else if (op->op == OP_NEGATE) {
		op->arguments.write[0] = _reduce_expression(p_block, op->arguments[0]);
		if (op->arguments[0]->type == Node::NODE_TYPE_CONSTANT) {
			ConstantNode* cn = static_cast<ConstantNode*>(op->arguments[0]);

			DataType base = get_scalar_type(cn->datatype);

			Vector<Scalar> values;

			for (int i = 0; i < cn->values.size(); i++) {
				Scalar nv;
				switch (base) {
				case TYPE_BOOL: {
					nv.boolean = !cn->values[i].boolean;
				} break;
				case TYPE_INT: {
					nv.sint = -cn->values[i].sint;
				} break;
				case TYPE_UINT: {
					// Intentionally wrap the unsigned int value, because GLSL does.
					nv.uint = 0 - cn->values[i].uint;
				} break;
				case TYPE_FLOAT: {
					nv.real = -cn->values[i].real;
				} break;
				default: {
				}
				}

				values.push_back(nv);
			}

			cn->values = values;
			return cn;
		}
	}

	return p_node;
}

ShaderLanguage::Node* ShaderLanguage::_parse_and_reduce_expression(BlockNode* p_block,
	const FunctionInfo& p_function_info, const ExpressionInfo* p_previous_expression_info)
{
	ShaderLanguage::Node* expr =
		_parse_expression(p_block, p_function_info, p_previous_expression_info);
	if (!expr) { // errored
		return nullptr;
	}

	expr = _reduce_expression(p_block, expr);

	return expr;
}

Error ShaderLanguage::_parse_block(BlockNode* p_block, const FunctionInfo& p_function_info,
	bool p_just_one, bool p_can_break, bool p_can_continue)
{
	while (true) {
		TkPos pos = _get_tkpos();
		Token tk = _get_token();
#ifdef DEBUG_ENABLED
		Token next;
#endif // DEBUG_ENABLED

		if (p_block && p_block->block_type == BlockNode::BLOCK_TYPE_SWITCH) {
			if (tk.type != TK_CF_CASE && tk.type != TK_CF_DEFAULT &&
				tk.type != TK_CURLY_BRACKET_CLOSE) {
				_set_error(vformat(
					RTR("A switch may only contain '%s' and '%s' blocks."), "case", "default"));
				return ERR_PARSE_ERROR;
			}
		}

		bool is_struct = shader->structs.has(tk.text) &&
						 !(p_block && _find_identifier(p_block, false, p_function_info, tk.text));
		bool is_var_init = false;
		bool is_condition = false;

		if (tk.type == TK_CURLY_BRACKET_CLOSE) { // end of block
			if (p_just_one) {
				_set_expected_error("}");
				return ERR_PARSE_ERROR;
			}

			return OK;

		}
		else if (tk.type == TK_CONST || is_token_precision(tk.type) ||
				   is_token_nonvoid_datatype(tk.type) || is_struct) {
			is_var_init = true;

			String struct_name = "";
			if (is_struct) {
				struct_name = tk.text;
#ifdef DEBUG_ENABLED
				if (check_warnings && HAS_WARNING(ShaderWarning::UNUSED_STRUCT_FLAG) &&
					used_structs.has(struct_name)) {
					used_structs[struct_name].second = true;
				}
#endif // DEBUG_ENABLED
			}
#ifdef DEBUG_ENABLED
			uint32_t precision_flag = CF_PRECISION_MODIFIER;

			keyword_completion_context = CF_DATATYPE;
			if (!is_token_precision(tk.type)) {
				if (!is_struct) {
					keyword_completion_context |= precision_flag;
				}
			}
#endif // DEBUG_ENABLED

			bool is_const = false;

			if (tk.type == TK_CONST) {
				is_const = true;
				tk = _get_token();

				if (!is_struct) {
					is_struct = shader->structs.has(tk.text); // check again.
					struct_name = tk.text;
				}
			}

			DataPrecision precision = PRECISION_DEFAULT;
			if (is_token_precision(tk.type)) {
				precision = get_token_precision(tk.type);
				tk = _get_token();

				if (!is_struct) {
					is_struct = shader->structs.has(tk.text); // check again.
				}

#ifdef DEBUG_ENABLED
				if (keyword_completion_context & precision_flag) {
					keyword_completion_context ^= precision_flag;
				}
#endif // DEBUG_ENABLED
			}

#ifdef DEBUG_ENABLED
			if (is_const && _lookup_next(next)) {
				if (is_token_precision(next.type)) {
					keyword_completion_context = CF_UNSPECIFIED;
				}
				if (is_token_datatype(next.type)) {
					keyword_completion_context ^= CF_DATATYPE;
				}
			}
#endif // DEBUG_ENABLED

			if (precision != PRECISION_DEFAULT) {
				if (!is_token_nonvoid_datatype(tk.type)) {
					_set_error(RTR("Expected variable type after precision modifier."));
					return ERR_PARSE_ERROR;
				}
			}

			if (!is_struct) {
				if (!is_token_variable_datatype(tk.type)) {
					_set_error(RTR("Invalid variable type (samplers are not allowed)."));
					return ERR_PARSE_ERROR;
				}
			}

			DataType type = is_struct ? TYPE_STRUCT : get_token_datatype(tk.type);

			if (precision != PRECISION_DEFAULT && _validate_precision(type, precision) != OK) {
				return ERR_PARSE_ERROR;
			}

#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED

			int array_size = 0;
			bool fixed_array_size = false;
			bool first = true;

			VariableDeclarationNode* vdnode = alloc_node(Node::NODE_TYPE_VARIABLE_DECLARATION);
			vdnode->precision = precision;
			if (is_struct) {
				vdnode->struct_name = struct_name;
				vdnode->datatype = TYPE_STRUCT;
			}
			else {
				vdnode->datatype = type;
			};
			vdnode->is_const = is_const;

			do {
				bool unknown_size = false;
				VariableDeclarationNode::Declaration decl;

				tk = _get_token();

				if (first) {
					first = false;

					if (tk.type != TK_IDENTIFIER && tk.type != TK_BRACKET_OPEN) {
						_set_error(RTR("Expected an identifier or '[' after type."));
						return ERR_PARSE_ERROR;
					}

					if (tk.type == TK_BRACKET_OPEN) {
						Error error = _parse_array_size(p_block, p_function_info, false,
							&decl.second.first, &array_size, &unknown_size);
						if (error != OK) {
							return error;
						}
						decl.first.second = array_size;

						fixed_array_size = true;
						tk = _get_token();
					}
				}

				if (tk.type != TK_IDENTIFIER) {
					_set_error(RTR("Expected an identifier."));
					return ERR_PARSE_ERROR;
				}

				String name = tk.text;
				ShaderLanguage::IdentifierType itype;
				if (_find_identifier(p_block, true, p_function_info, name,
						(ShaderLanguage::DataType*)nullptr, &itype)) {
					if (itype != IDENTIFIER_FUNCTION) {
						_set_redefinition_error(String(name));
						return ERR_PARSE_ERROR;
					}
				}
				decl.first.first = name;

#ifdef DEBUG_ENABLED
				if (check_warnings && HAS_WARNING(ShaderWarning::UNUSED_LOCAL_VARIABLE_FLAG) &&
					p_block) {
					FunctionNode* parent_function = nullptr;
					{
						BlockNode* block = p_block;
						while (block && !block->parent_function) {
							block = block->parent_block;
						}
						parent_function = block->parent_function;
					}
					if (parent_function) {
						String func_name = parent_function->name;

						if (!used_local_vars.has(func_name)) {
							used_local_vars.insert(func_name, HashMap<String, Usage>());
						}

						used_local_vars[func_name].insert(name, Usage(tk_line, false));
					}
				}
#endif // DEBUG_ENABLED
				is_const_decl = is_const;

				BlockNode::Variable var;
				var.type = type;
				var.precision = precision;
				var.line = tk_line;
				var.array_size = array_size;
				var.is_const = is_const;
				var.struct_name = struct_name;

				tk = _get_token();

				if (tk.type == TK_BRACKET_OPEN) {
					Error error = _parse_array_size(p_block, p_function_info, false,
						&decl.second.first, &var.array_size, &unknown_size);
					if (error != OK) {
						return error;
					}

					decl.first.second = var.array_size;
					array_size = var.array_size;

					tk = _get_token();
				}
#ifdef DEBUG_ENABLED
				if (var.type == DataType::TYPE_BOOL) {
					keyword_completion_context = CF_BOOLEAN;
				}
#endif // DEBUG_ENABLED
				if (var.array_size > 0 || unknown_size) {
					bool full_def = false;

					if (tk.type == TK_OP_ASSIGN) {
						TkPos prev_pos = _get_tkpos();
						tk = _get_token();

						if (tk.type == TK_IDENTIFIER) { // a function call array initialization
							_set_tkpos(prev_pos);
							Node* n = _parse_and_reduce_expression(p_block, p_function_info);

							if (!n) {
								_set_error(RTR("Expected array initializer."));
								return ERR_PARSE_ERROR;
							}
							else {
								if (unknown_size) {
									decl.first.second = n->get_array_size();
									var.array_size = n->get_array_size();
								}

								if (!_compare_datatypes(var.type, var.struct_name, var.array_size,
										n->get_datatype(), n->get_datatype_name(),
										n->get_array_size())) {
									return ERR_PARSE_ERROR;
								}

								decl.second.second.second = true;
								decl.second.second.first.push_back(n);
							}

							tk = _get_token();
						}
						else {
							if (tk.type != TK_CURLY_BRACKET_OPEN) {
								if (unknown_size) {
									_set_expected_error("{");
									return ERR_PARSE_ERROR;
								}

								full_def = true;

								DataPrecision precision2 = PRECISION_DEFAULT;
								if (is_token_precision(tk.type)) {
									precision2 = get_token_precision(tk.type);
									tk = _get_token();
									if (!is_token_nonvoid_datatype(tk.type)) {
										_set_error(
											RTR("Expected data type after precision modifier."));
										return ERR_PARSE_ERROR;
									}
								}

								DataType type2;
								String struct_name2 = "";

								if (shader->structs.has(tk.text)) {
									type2 = TYPE_STRUCT;
									struct_name2 = tk.text;
								}
								else {
									if (!is_token_variable_datatype(tk.type)) {
										_set_error(RTR("Invalid data type for the array."));
										return ERR_PARSE_ERROR;
									}
									type2 = get_token_datatype(tk.type);
								}

								if (precision2 != PRECISION_DEFAULT &&
									_validate_precision(type2, precision2) != OK) {
									return ERR_PARSE_ERROR;
								}

								int array_size2 = 0;

								tk = _get_token();
								if (tk.type == TK_BRACKET_OPEN) {
									bool is_unknown_size = false;
									Error error = _parse_array_size(p_block, p_function_info, false,
										nullptr, &array_size2, &is_unknown_size);
									if (error != OK) {
										return error;
									}
									if (is_unknown_size) {
										array_size2 = var.array_size;
									}
									tk = _get_token();
								}
								else {
									_set_expected_error("[");
									return ERR_PARSE_ERROR;
								}

								if (precision != precision2 || type != type2 ||
									struct_name != struct_name2 || var.array_size != array_size2) {
									String from;
									if (precision2 != PRECISION_DEFAULT) {
										from += get_precision_name(precision2);
										from += " ";
									}
									if (type2 == TYPE_STRUCT) {
										from += struct_name2;
									}
									else {
										from += get_datatype_name(type2);
									}
									from += "[";
									from += itos(array_size2);
									from += "]'";

									String to;
									if (precision != PRECISION_DEFAULT) {
										to += get_precision_name(precision);
										to += " ";
									}
									if (type == TYPE_STRUCT) {
										to += struct_name;
									}
									else {
										to += get_datatype_name(type);
									}
									to += "[";
									to += itos(var.array_size);
									to += "]'";

									_set_error(vformat(
										RTR("Cannot convert from '%s' to '%s'."), from, to));
									return ERR_PARSE_ERROR;
								}
							}

							bool curly = tk.type == TK_CURLY_BRACKET_OPEN;

							if (unknown_size) {
								if (!curly) {
									_set_expected_error("{");
									return ERR_PARSE_ERROR;
								}
							}
							else {
								if (full_def) {
									if (curly) {
										_set_expected_error("(");
										return ERR_PARSE_ERROR;
									}
								}
							}

							if (tk.type == TK_PARENTHESIS_OPEN || curly) { // initialization
								while (true) {
									Node* n =
										_parse_and_reduce_expression(p_block, p_function_info);
									if (!n) {
										return ERR_PARSE_ERROR;
									}

									if (is_const && n->type == Node::NODE_TYPE_OPERATOR &&
										static_cast<OperatorNode*>(n)->op == OP_CALL) {
										_set_error(RTR("Expected a constant expression."));
										return ERR_PARSE_ERROR;
									}

									if (!_compare_datatypes(var.type, struct_name, 0,
											n->get_datatype(), n->get_datatype_name(), 0)) {
										return ERR_PARSE_ERROR;
									}

									tk = _get_token();
									if (tk.type == TK_COMMA) {
										decl.second.second.first.push_back(n);
										continue;
									}
									else if (!curly && tk.type == TK_PARENTHESIS_CLOSE) {
										decl.second.second.first.push_back(n);
										break;
									}
									else if (curly && tk.type == TK_CURLY_BRACKET_CLOSE) {
										decl.second.second.first.push_back(n);
										break;
									}
									else {
										if (curly) {
											_set_expected_error("}", ",");
										}
										else {
											_set_expected_error(")", ",");
										}
										return ERR_PARSE_ERROR;
									}
								}
								if (unknown_size) {
									decl.first.second = decl.second.second.first.size();
									var.array_size = decl.second.second.first.size();
								}
								else if (decl.second.second.first.size() != var.array_size) {
									_set_error(vformat(RTR("Array size mismatch. Expected %d "
														   "elements (found %d)."),
										var.array_size, decl.second.second.first.size()));
									return ERR_PARSE_ERROR;
								}
								tk = _get_token();
							}
							else {
								_set_expected_error("(");
								return ERR_PARSE_ERROR;
							}
						}
					}
					else {
						if (unknown_size) {
							_set_error(RTR("Expected array initialization."));
							return ERR_PARSE_ERROR;
						}
						if (is_const) {
							_set_error(RTR("Expected initialization of constant."));
							return ERR_PARSE_ERROR;
						}
					}

					array_size = var.array_size;
				}
				else if (tk.type == TK_OP_ASSIGN) {
					p_block->use_op_eval = is_const;

					// Variable created with assignment! Must parse an expression.
					Node* n = _parse_and_reduce_expression(p_block, p_function_info);
					if (!n) {
						return ERR_PARSE_ERROR;
					}
					if (is_const && n->type == Node::NODE_TYPE_OPERATOR &&
						static_cast<OperatorNode*>(n)->op == OP_CALL) {
						OperatorNode* op = static_cast<OperatorNode*>(n);
						for (int i = 1; i < op->arguments.size(); i++) {
							if (!_check_node_constness(op->arguments[i])) {
								_set_error(vformat(RTR("Expected constant expression for argument "
													   "%d of function call after '='."),
									i - 1));
								return ERR_PARSE_ERROR;
							}
						}
					}

					if (is_const) {
						var.values = n->get_values();
					}

					if (!_compare_datatypes(var.type, var.struct_name, var.array_size,
							n->get_datatype(), n->get_datatype_name(), n->get_array_size())) {
						return ERR_PARSE_ERROR;
					}

					decl.second.second.first.push_back(n);
					tk = _get_token();
				}
				else {
					if (is_const) {
						_set_error(RTR("Expected initialization of constant."));
						return ERR_PARSE_ERROR;
					}
				}

				vdnode->declarations.push_back(decl);
				p_block->variables[name] = var;
				is_const_decl = false;

				if (!fixed_array_size) {
					array_size = 0;
				}

				if (tk.type == TK_SEMICOLON) {
					break;
				}
				else if (tk.type != TK_COMMA) {
					_set_expected_error(",", ";");
					return ERR_PARSE_ERROR;
				}
			} while (tk.type == TK_COMMA); // another variable
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_BLOCK;
#endif // DEBUG_ENABLED
			p_block->statements.push_back(static_cast<Node*>(vdnode));
		}
		else if (tk.type == TK_CURLY_BRACKET_OPEN) {
			// a sub block, just because..
			BlockNode* block = alloc_node(Node::NODE_TYPE_BLOCK);
			block->parent_block = p_block;
			if (_parse_block(block, p_function_info, false, p_can_break, p_can_continue) != OK) {
				return ERR_PARSE_ERROR;
			}
			p_block->statements.push_back(block);
		}
		else if (tk.type == TK_CF_IF) {
			// if () {}
			tk = _get_token();
			if (tk.type != TK_PARENTHESIS_OPEN) {
				_set_expected_after_error("(", "if");
				return ERR_PARSE_ERROR;
			}

			ControlFlowNode* cf = alloc_node(Node::NODE_TYPE_CONTROL_FLOW);
			cf->flow_op = FLOW_OP_IF;
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_IF_DECL;
#endif // DEBUG_ENABLED
			Node* n = _parse_and_reduce_expression(p_block, p_function_info);
			if (!n) {
				return ERR_PARSE_ERROR;
			}
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_BLOCK;
#endif // DEBUG_ENABLED

			if (n->get_datatype() != TYPE_BOOL) {
				_set_error(RTR("Expected a boolean expression."));
				return ERR_PARSE_ERROR;
			}

			tk = _get_token();
			if (tk.type != TK_PARENTHESIS_CLOSE) {
				_set_expected_error(")");
				return ERR_PARSE_ERROR;
			}

			BlockNode* block = alloc_node(Node::NODE_TYPE_BLOCK);
			block->parent_block = p_block;
			cf->expressions.push_back(n);
			cf->blocks.push_back(block);
			p_block->statements.push_back(cf);

			Error err = _parse_block(block, p_function_info, true, p_can_break, p_can_continue);
			if (err) {
				return err;
			}

			pos = _get_tkpos();
			tk = _get_token();
			if (tk.type == TK_CF_ELSE) {
				block = alloc_node(Node::NODE_TYPE_BLOCK);
				block->parent_block = p_block;
				cf->blocks.push_back(block);
				err = _parse_block(block, p_function_info, true, p_can_break, p_can_continue);
				if (err) {
					return err;
				}
			}
			else {
				_set_tkpos(pos); // rollback
			}
		}
		else if (tk.type == TK_CF_SWITCH) {
			// switch() {}
			tk = _get_token();
			if (tk.type != TK_PARENTHESIS_OPEN) {
				_set_expected_after_error("(", "switch");
				return ERR_PARSE_ERROR;
			}
			ControlFlowNode* cf = alloc_node(Node::NODE_TYPE_CONTROL_FLOW);
			cf->flow_op = FLOW_OP_SWITCH;
			Node* n = _parse_and_reduce_expression(p_block, p_function_info);
			if (!n) {
				return ERR_PARSE_ERROR;
			}
			const ShaderLanguage::DataType data_type = n->get_datatype();
			if (data_type != TYPE_INT && data_type != TYPE_UINT) {
				_set_error(RTR("Expected an integer or unsigned integer expression."));
				return ERR_PARSE_ERROR;
			}
			tk = _get_token();
			if (tk.type != TK_PARENTHESIS_CLOSE) {
				_set_expected_error(")");
				return ERR_PARSE_ERROR;
			}
			tk = _get_token();
			if (tk.type != TK_CURLY_BRACKET_OPEN) {
				_set_expected_after_error("{", "switch");
				return ERR_PARSE_ERROR;
			}
			BlockNode* switch_block = alloc_node(Node::NODE_TYPE_BLOCK);
			switch_block->block_type = BlockNode::BLOCK_TYPE_SWITCH;
			switch_block->parent_block = p_block;
			switch_block->expected_type = data_type;
			cf->expressions.push_back(n);
			cf->blocks.push_back(switch_block);
			p_block->statements.push_back(cf);

			pos = _get_tkpos();
			tk = _get_token();
			bool has_default = false;
			if (tk.type == TK_CF_CASE || tk.type == TK_CF_DEFAULT) {
				if (tk.type == TK_CF_DEFAULT) {
					has_default = true;
				}
				_set_tkpos(pos);
			}
			else {
				_set_expected_error("case", "default");
				return ERR_PARSE_ERROR;
			}

			while (true) { // Go-through multiple cases.

				if (_parse_block(switch_block, p_function_info, true, true, false) != OK) {
					return ERR_PARSE_ERROR;
				}
				pos = _get_tkpos();
				tk = _get_token();
				if (tk.type == TK_CF_CASE) {
					_set_tkpos(pos);
					continue;
				}
				else if (tk.type == TK_CF_DEFAULT) {
					if (has_default) {
						_set_error(RTR("Default case must be defined only once."));
						return ERR_PARSE_ERROR;
					}
					has_default = true;
					_set_tkpos(pos);
					continue;
				}
				else {
					break;
				}
			}

		}
		else if (tk.type == TK_CF_CASE) {
			// case x : break; | return;

			if (p_block && p_block->block_type == BlockNode::BLOCK_TYPE_CASE) {
				_set_tkpos(pos);
				return OK;
			}

			if (!p_block || (p_block->block_type != BlockNode::BLOCK_TYPE_SWITCH)) {
				_set_error(
					vformat(RTR("'%s' must be placed within a '%s' block."), "case", "switch"));
				return ERR_PARSE_ERROR;
			}

			tk = _get_token();

			int sign = 1;

			if (tk.type == TK_OP_SUB) {
				sign = -1;
				tk = _get_token();
			}

			Node* n = nullptr;

			if (!tk.is_integer_constant()) {
				bool correct_constant_expression = false;

				if (tk.type == TK_IDENTIFIER) {
					DataType data_type;
					bool is_const;

					bool found = _find_identifier(
						p_block, false, p_function_info, tk.text, &data_type, nullptr, &is_const);
					if (!found) {
						_set_error(vformat(
							RTR("Undefined identifier '%s' in a case label."), String(tk.text)));
						return ERR_PARSE_ERROR;
					}
					if (is_const && data_type == p_block->expected_type) {
						correct_constant_expression = true;
					}
				}

				if (!correct_constant_expression) {
					if (p_block->expected_type == TYPE_UINT) {
						_set_error(RTR("Expected an unsigned integer constant."));
					}
					else {
						_set_error(RTR("Expected an integer constant."));
					}
					return ERR_PARSE_ERROR;
				}

				VariableNode* vn = alloc_node(Node::NODE_TYPE_VARIABLE);
				vn->name = tk.text;
				{
					Vector<Scalar> v;
					DataType data_type;

					_find_identifier(p_block, false, p_function_info, vn->name, &data_type, nullptr,
						nullptr, nullptr, nullptr, &v);
					if (data_type == TYPE_INT) {
						if (p_block->constants.has(v[0].sint)) {
							_set_error(vformat(RTR("Duplicated case label: %d."), v[0].sint));
							return ERR_PARSE_ERROR;
						}
						p_block->constants.insert(v[0].sint);
					}
					else {
						if (p_block->constants.has(v[0].uint)) {
							_set_error(vformat(RTR("Duplicated case label: %d."), v[0].uint));
							return ERR_PARSE_ERROR;
						}
						p_block->constants.insert(v[0].uint);
					}
				}
				n = vn;
			}
			else {
				ConstantNode* cn = alloc_node(Node::NODE_TYPE_CONSTANT);
				Scalar v;
				if (p_block->expected_type == TYPE_UINT) {
					if (tk.type != TK_UINT_CONSTANT) {
						_set_error(RTR("Expected an unsigned integer constant."));
						return ERR_PARSE_ERROR;
					}
					v.uint = (uint32_t)tk.constant;
					if (p_block->constants.has(v.uint)) {
						_set_error(vformat(RTR("Duplicated case label: %d."), v.uint));
						return ERR_PARSE_ERROR;
					}
					p_block->constants.insert(v.uint);
					cn->datatype = TYPE_UINT;
				}
				else {
					if (tk.type != TK_INT_CONSTANT) {
						_set_error(RTR("Expected an integer constant."));
						return ERR_PARSE_ERROR;
					}
					v.sint = (int32_t)tk.constant * sign;
					if (p_block->constants.has(v.sint)) {
						_set_error(vformat(RTR("Duplicated case label: %d."), v.sint));
						return ERR_PARSE_ERROR;
					}
					p_block->constants.insert(v.sint);
					cn->datatype = TYPE_INT;
				}
				cn->values.push_back(v);
				n = cn;
			}

			tk = _get_token();

			if (tk.type != TK_COLON) {
				_set_expected_error(":");
				return ERR_PARSE_ERROR;
			}

			ControlFlowNode* cf = alloc_node(Node::NODE_TYPE_CONTROL_FLOW);
			cf->flow_op = FLOW_OP_CASE;

			BlockNode* case_block = alloc_node(Node::NODE_TYPE_BLOCK);
			case_block->block_type = BlockNode::BLOCK_TYPE_CASE;
			case_block->parent_block = p_block;
			cf->expressions.push_back(n);
			cf->blocks.push_back(case_block);
			p_block->statements.push_back(cf);

			Error err = _parse_block(case_block, p_function_info, false, true, false);
			if (err) {
				return err;
			}

			return OK;

		}
		else if (tk.type == TK_CF_DEFAULT) {
			if (p_block && p_block->block_type == BlockNode::BLOCK_TYPE_CASE) {
				_set_tkpos(pos);
				return OK;
			}

			if (!p_block || (p_block->block_type != BlockNode::BLOCK_TYPE_SWITCH)) {
				_set_error(
					vformat(RTR("'%s' must be placed within a '%s' block."), "default", "switch"));
				return ERR_PARSE_ERROR;
			}

			tk = _get_token();

			if (tk.type != TK_COLON) {
				_set_expected_error(":");
				return ERR_PARSE_ERROR;
			}

			ControlFlowNode* cf = alloc_node(Node::NODE_TYPE_CONTROL_FLOW);
			cf->flow_op = FLOW_OP_DEFAULT;

			BlockNode* default_block = alloc_node(Node::NODE_TYPE_BLOCK);
			default_block->block_type = BlockNode::BLOCK_TYPE_DEFAULT;
			default_block->parent_block = p_block;
			cf->blocks.push_back(default_block);
			p_block->statements.push_back(cf);

			Error err = _parse_block(default_block, p_function_info, false, true, false);
			if (err) {
				return err;
			}

			return OK;

		}
		else if (tk.type == TK_CF_DO || tk.type == TK_CF_WHILE) {
			// do {} while()
			// while() {}
			bool is_do = tk.type == TK_CF_DO;

			BlockNode* do_block = nullptr;
			if (is_do) {
				do_block = alloc_node(Node::NODE_TYPE_BLOCK);
				do_block->parent_block = p_block;

				Error err = _parse_block(do_block, p_function_info, true, true, true);
				if (err) {
					return err;
				}

				tk = _get_token();
				if (tk.type != TK_CF_WHILE) {
					_set_expected_after_error("while", "do");
					return ERR_PARSE_ERROR;
				}
			}
			tk = _get_token();

			if (tk.type != TK_PARENTHESIS_OPEN) {
				_set_expected_after_error("(", "while");
				return ERR_PARSE_ERROR;
			}

			ControlFlowNode* cf = alloc_node(Node::NODE_TYPE_CONTROL_FLOW);
			if (is_do) {
				cf->flow_op = FLOW_OP_DO;
			}
			else {
				cf->flow_op = FLOW_OP_WHILE;
			}
			Node* n = _parse_and_reduce_expression(p_block, p_function_info);
			if (!n) {
				return ERR_PARSE_ERROR;
			}

			tk = _get_token();
			if (tk.type != TK_PARENTHESIS_CLOSE) {
				_set_expected_error(")");
				return ERR_PARSE_ERROR;
			}
			if (!is_do) {
				BlockNode* block = alloc_node(Node::NODE_TYPE_BLOCK);
				block->parent_block = p_block;
				cf->expressions.push_back(n);
				cf->blocks.push_back(block);
				p_block->statements.push_back(cf);

				Error err = _parse_block(block, p_function_info, true, true, true);
				if (err) {
					return err;
				}
			}
			else {
				cf->expressions.push_back(n);
				cf->blocks.push_back(do_block);
				p_block->statements.push_back(cf);

				tk = _get_token();
				if (tk.type != TK_SEMICOLON) {
					_set_expected_error(";");
					return ERR_PARSE_ERROR;
				}
			}
		}
		else if (tk.type == TK_CF_FOR) {
			// for() {}
			tk = _get_token();
			if (tk.type != TK_PARENTHESIS_OPEN) {
				_set_expected_after_error("(", "for");
				return ERR_PARSE_ERROR;
			}

			ControlFlowNode* cf = alloc_node(Node::NODE_TYPE_CONTROL_FLOW);
			cf->flow_op = FLOW_OP_FOR;

			BlockNode* init_block = alloc_node(Node::NODE_TYPE_BLOCK);
			init_block->block_type = BlockNode::BLOCK_TYPE_FOR_INIT;
			init_block->parent_block = p_block;
			init_block->single_statement = true;
			cf->blocks.push_back(init_block);

#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_DATATYPE;
#endif // DEBUG_ENABLED
			Error err = _parse_block(init_block, p_function_info, true, false, false);
			if (err != OK) {
				return err;
			}
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED

			BlockNode* condition_block = alloc_node(Node::NODE_TYPE_BLOCK);
			condition_block->block_type = BlockNode::BLOCK_TYPE_FOR_CONDITION;
			condition_block->parent_block = init_block;
			condition_block->single_statement = true;
			condition_block->use_comma_between_statements = true;
			cf->blocks.push_back(condition_block);
			err = _parse_block(condition_block, p_function_info, true, false, false);
			if (err != OK) {
				return err;
			}

			BlockNode* expression_block = alloc_node(Node::NODE_TYPE_BLOCK);
			expression_block->block_type = BlockNode::BLOCK_TYPE_FOR_EXPRESSION;
			expression_block->parent_block = init_block;
			expression_block->single_statement = true;
			expression_block->use_comma_between_statements = true;
			cf->blocks.push_back(expression_block);
			err = _parse_block(expression_block, p_function_info, true, false, false);
			if (err != OK) {
				return err;
			}

			BlockNode* block = alloc_node(Node::NODE_TYPE_BLOCK);
			block->parent_block = init_block;
			cf->blocks.push_back(block);
			p_block->statements.push_back(cf);

#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_BLOCK;
#endif // DEBUG_ENABLED
			err = _parse_block(block, p_function_info, true, true, true);
			if (err != OK) {
				return err;
			}

		}
		else if (tk.type == TK_CF_RETURN) {
			// check return type
			BlockNode* b = p_block;

			while (b && !b->parent_function) {
				b = b->parent_block;
			}

			if (!b) {
				_set_parsing_error();
				return ERR_BUG;
			}

			if (b->parent_function && p_function_info.second.second) {
				_set_error(vformat(RTR("Using '%s' in the '%s' processor function is incorrect."),
					"return", b->parent_function->name));
				return ERR_PARSE_ERROR;
			}

			String return_struct_name = String(b->parent_function->return_struct_name);
			String array_size_string;

			if (b->parent_function->return_array_size > 0) {
				array_size_string = "[" + itos(b->parent_function->return_array_size) + "]";
			}

			ControlFlowNode* flow = alloc_node(Node::NODE_TYPE_CONTROL_FLOW);
			flow->flow_op = FLOW_OP_RETURN;

			pos = _get_tkpos();
			tk = _get_token();
			if (tk.type == TK_SEMICOLON) {
				// all is good
				if (b->parent_function->return_type != TYPE_VOID) {
					_set_error(
						vformat(RTR("Expected '%s' with an expression of type '%s'."), "return",
							(!return_struct_name.is_empty()
									? return_struct_name
									: get_datatype_name(b->parent_function->return_type)) +
								array_size_string));
					return ERR_PARSE_ERROR;
				}
			}
			else {
				if (b->parent_function->return_type == TYPE_VOID) {
					_set_error(vformat(RTR("'%s' function cannot return a value."), "void"));
					return ERR_PARSE_ERROR;
				}

				_set_tkpos(pos); // rollback, wants expression

#ifdef DEBUG_ENABLED
				if (b->parent_function->return_type == DataType::TYPE_BOOL) {
					keyword_completion_context = CF_BOOLEAN;
				}
#endif // DEBUG_ENABLED

				Node* expr = _parse_and_reduce_expression(p_block, p_function_info);
				if (!expr) {
					return ERR_PARSE_ERROR;
				}

				if (b->parent_function->return_type != expr->get_datatype() ||
					b->parent_function->return_array_size != expr->get_array_size() ||
					return_struct_name != expr->get_datatype_name()) {
					_set_error(vformat(RTR("Expected return with an expression of type '%s'."),
						(!return_struct_name.is_empty()
								? return_struct_name
								: get_datatype_name(b->parent_function->return_type)) +
							array_size_string));
					return ERR_PARSE_ERROR;
				}

				tk = _get_token();
				if (tk.type != TK_SEMICOLON) {
					_set_expected_after_error(";", "return");
					return ERR_PARSE_ERROR;
				}

#ifdef DEBUG_ENABLED
				if (b->parent_function->return_type == DataType::TYPE_BOOL) {
					keyword_completion_context = CF_BLOCK;
				}
#endif // DEBUG_ENABLED

				flow->expressions.push_back(expr);
			}

			p_block->statements.push_back(flow);

			BlockNode* block = p_block;
			while (block) {
				if (block->block_type == BlockNode::BLOCK_TYPE_CASE ||
					block->block_type == BlockNode::BLOCK_TYPE_DEFAULT) {
					return OK;
				}
				block = block->parent_block;
			}
		}
		else if (tk.type == TK_CF_DISCARD) {
			if (!is_discard_supported) {
				_set_error(vformat(RTR("Use of '%s' is not supported for the '%s' shader type."),
					"discard", shader_type_identifier));
				return ERR_PARSE_ERROR;
			}

			// check return type
			BlockNode* b = p_block;
			while (b && !b->parent_function) {
				b = b->parent_block;
			}
			if (!b) {
				_set_parsing_error();
				return ERR_BUG;
			}

			if (!b->parent_function->can_discard) {
				_set_error(vformat(RTR("'%s' cannot be used within the '%s' processor function."),
					"discard", b->parent_function->name));
				return ERR_PARSE_ERROR;
			}

			ControlFlowNode* flow = alloc_node(Node::NODE_TYPE_CONTROL_FLOW);
			flow->flow_op = FLOW_OP_DISCARD;

			pos = _get_tkpos();
			tk = _get_token();

			calls_info[b->parent_function->name].uses_restricted_items.push_back(
				Pair<String, CallInfo::Item>(
					"discard", CallInfo::Item(CallInfo::ITEM_TYPE_BUILTIN, pos)));

			if (tk.type != TK_SEMICOLON) {
				_set_expected_after_error(";", "discard");
				return ERR_PARSE_ERROR;
			}

			p_block->statements.push_back(flow);
		}
		else if (tk.type == TK_CF_BREAK) {
			if (!p_can_break) {
				_set_error(vformat(RTR("'%s' is not allowed outside of a loop or '%s' statement."),
					"break", "switch"));
				return ERR_PARSE_ERROR;
			}

			ControlFlowNode* flow = alloc_node(Node::NODE_TYPE_CONTROL_FLOW);
			flow->flow_op = FLOW_OP_BREAK;

			pos = _get_tkpos();
			tk = _get_token();
			if (tk.type != TK_SEMICOLON) {
				_set_expected_after_error(";", "break");
				return ERR_PARSE_ERROR;
			}

			p_block->statements.push_back(flow);

			BlockNode* block = p_block;
			while (block) {
				if (block->block_type == BlockNode::BLOCK_TYPE_CASE ||
					block->block_type == BlockNode::BLOCK_TYPE_DEFAULT) {
					return OK;
				}
				block = block->parent_block;
			}

		}
		else if (tk.type == TK_CF_CONTINUE) {
			if (!p_can_continue) {
				_set_error(vformat(RTR("'%s' is not allowed outside of a loop."), "continue"));
				return ERR_PARSE_ERROR;
			}

			ControlFlowNode* flow = alloc_node(Node::NODE_TYPE_CONTROL_FLOW);
			flow->flow_op = FLOW_OP_CONTINUE;

			pos = _get_tkpos();
			tk = _get_token();
			if (tk.type != TK_SEMICOLON) {
				// all is good
				_set_expected_after_error(";", "continue");
				return ERR_PARSE_ERROR;
			}

			p_block->statements.push_back(flow);

		}
		else {
			// nothing else, so expression
			_set_tkpos(pos); // rollback
			Node* expr = _parse_and_reduce_expression(p_block, p_function_info);
			if (!expr) {
				return ERR_PARSE_ERROR;
			}
			is_condition = expr->get_datatype() == TYPE_BOOL;

			if (expr->type == Node::NODE_TYPE_OPERATOR) {
				OperatorNode* op = static_cast<OperatorNode*>(expr);
				if (op->op == OP_EMPTY) {
					is_var_init = true;
					is_condition = true;
				}
			}

			p_block->statements.push_back(expr);
			tk = _get_token();

			if (p_block->block_type == BlockNode::BLOCK_TYPE_FOR_CONDITION) {
				if (tk.type == TK_COMMA) {
					if (!is_condition) {
						_set_error(
							RTR("The middle expression is expected to have a boolean data type."));
						return ERR_PARSE_ERROR;
					}
					tk = _peek();
					if (tk.type == TK_SEMICOLON) {
						_set_error(
							vformat(RTR("Expected expression, found: '%s'."), get_token_text(tk)));
						return ERR_PARSE_ERROR;
					}
					continue;
				}
				if (tk.type != TK_SEMICOLON) {
					_set_expected_error(",", ";");
					return ERR_PARSE_ERROR;
				}
			}
			else if (p_block->block_type == BlockNode::BLOCK_TYPE_FOR_EXPRESSION) {
				if (tk.type == TK_COMMA) {
					tk = _peek();
					if (tk.type == TK_PARENTHESIS_CLOSE) {
						_set_error(
							vformat(RTR("Expected expression, found: '%s'."), get_token_text(tk)));
						return ERR_PARSE_ERROR;
					}
					continue;
				}
				if (tk.type != TK_PARENTHESIS_CLOSE) {
					_set_expected_error(",", ")");
					return ERR_PARSE_ERROR;
				}
			}
			else if (tk.type != TK_SEMICOLON) {
				_set_expected_error(";");
				return ERR_PARSE_ERROR;
			}
		}

		if (p_block) {
			if (p_block->block_type == BlockNode::BLOCK_TYPE_FOR_INIT && !is_var_init) {
				_set_error(RTR("The left expression is expected to be a variable declaration."));
				return ERR_PARSE_ERROR;
			}
			if (p_block->block_type == BlockNode::BLOCK_TYPE_FOR_CONDITION && !is_condition) {
				_set_error(RTR("The middle expression is expected to have a boolean data type."));
				return ERR_PARSE_ERROR;
			}
		}

		if (p_just_one) {
			break;
		}
	}

	return OK;
}

String ShaderLanguage::_get_shader_type_list(const HashSet<String>& p_shader_types) const
{
	// Return a list of shader types as an human-readable string
	String valid_types;
	for (const String& E : p_shader_types) {
		if (!valid_types.is_empty()) {
			valid_types += ", ";
		}

		valid_types += "'" + E + "'";
	}

	return valid_types;
}

String ShaderLanguage::_get_qualifier_str(ArgumentQualifier p_qualifier) const
{
	switch (p_qualifier) {
	case ArgumentQualifier::ARGUMENT_QUALIFIER_IN:
		return "in";
	case ArgumentQualifier::ARGUMENT_QUALIFIER_OUT:
		return "out";
	case ArgumentQualifier::ARGUMENT_QUALIFIER_INOUT:
		return "inout";
	}
	return "";
}

Error ShaderLanguage::_validate_precision(DataType p_type, DataPrecision p_precision)
{
	switch (p_type) {
	case TYPE_STRUCT: {
		_set_error(RTR("The precision modifier cannot be used on structs."));
		return FAILED;
	} break;
	case TYPE_BOOL:
	case TYPE_BVEC2:
	case TYPE_BVEC3:
	case TYPE_BVEC4: {
		_set_error(RTR("The precision modifier cannot be used on boolean types."));
		return FAILED;
	} break;
	default:
		break;
	}
	return OK;
}

bool ShaderLanguage::_parse_numeric_constant_expression(
	const FunctionInfo& p_function_info, float& r_constant)
{
	ShaderLanguage::Node* expr = _parse_and_reduce_expression(nullptr, p_function_info);
	if (expr == nullptr) {
		return false;
	}

	Vector<Scalar> values;
	if (expr->type == Node::NODE_TYPE_VARIABLE) {
		_find_identifier(nullptr, false, p_function_info, static_cast<VariableNode*>(expr)->name,
			nullptr, nullptr, nullptr, nullptr, nullptr, &values);
	}
	else {
		values = expr->get_values();
	}

	if (values.is_empty()) {
		return false; // To prevent possible crash.
	}

	switch (expr->get_datatype()) {
	case TYPE_FLOAT:
		r_constant = values[0].real;
		break;
	case TYPE_INT:
		r_constant = static_cast<float>(values[0].sint);
		break;
	case TYPE_UINT:
		r_constant = static_cast<float>(values[0].uint);
		break;
	default:
		return false;
	}

	return true;
}

Error ShaderLanguage::_parse_shader(const HashMap<String, FunctionInfo>& p_functions,
	const Vector<ModeInfo>& p_render_modes, const Vector<ModeInfo>& p_stencil_modes,
	const HashSet<String>& p_shader_types)
{
	Token tk;
	TkPos prev_pos;
	Token next;

	if (!is_shader_inc) {
#ifdef DEBUG_ENABLED
		keyword_completion_context = CF_SHADER_TYPE;
#endif // DEBUG_ENABLED
		tk = _get_token();

		if (tk.type != TK_SHADER_TYPE) {
			_set_error(
				vformat(RTR("Expected '%s' at the beginning of shader. Valid types are: %s."),
					"shader_type", _get_shader_type_list(p_shader_types)));
			return ERR_PARSE_ERROR;
		}
#ifdef DEBUG_ENABLED
		keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED

		_get_completable_identifier(nullptr, COMPLETION_SHADER_TYPE, shader_type_identifier);
		if (shader_type_identifier == String()) {
			_set_error(vformat(RTR("Expected an identifier after '%s', indicating the type of "
								   "shader. Valid types are: %s."),
				"shader_type", _get_shader_type_list(p_shader_types)));
			return ERR_PARSE_ERROR;
		}
		if (!p_shader_types.has(shader_type_identifier)) {
			_set_error(vformat(RTR("Invalid shader type. Valid types are: %s"),
				_get_shader_type_list(p_shader_types)));
			return ERR_PARSE_ERROR;
		}
		prev_pos = _get_tkpos();
		tk = _get_token();

		if (tk.type != TK_SEMICOLON) {
			_set_tkpos(prev_pos);
			_set_expected_after_error(";", "shader_type " + String(shader_type_identifier));
			return ERR_PARSE_ERROR;
		}
	}

#ifdef DEBUG_ENABLED
	keyword_completion_context = CF_GLOBAL_SPACE;
#endif // DEBUG_ENABLED
	tk = _get_token();

	int texture_uniforms = 0;
	int texture_binding = 0;
	int uniforms = 0;
	int instance_index = 0;
	int prop_index = 0;
#ifdef DEBUG_ENABLED
	uint64_t uniform_buffer_size = 0;
	uint64_t max_uniform_buffer_size = 65536;
	int uniform_buffer_exceeded_line = -1;
	bool check_device_limit_warnings =
		check_warnings && HAS_WARNING(ShaderWarning::DEVICE_LIMIT_EXCEEDED_FLAG);
#endif // DEBUG_ENABLED
	ShaderNode::Uniform::Scope uniform_scope = ShaderNode::Uniform::SCOPE_LOCAL;

	stages = &p_functions;

	is_discard_supported = shader_type_identifier == "canvas_item" ||
						   shader_type_identifier == "spatial" ||
						   shader_type_identifier == String();
	is_supported_frag_only_funcs = is_discard_supported || shader_type_identifier == "sky" ||
								   shader_type_identifier == String();

	const FunctionInfo& constants =
		p_functions.has("constants") ? p_functions["constants"] : FunctionInfo();

	HashMap<String, String> defined_render_modes;
	HashMap<String, String> defined_stencil_modes;

	while (tk.type != TK_EOF) {
		switch (tk.type) {
		case TK_RENDER_MODE: {
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED
			while (true) {
				Error error = _parse_shader_mode(false, p_render_modes, defined_render_modes);
				if (error != OK) {
					return error;
				}

				tk = _get_token();

				if (tk.type == TK_COMMA) {
					// All good, do nothing.
				}
				else if (tk.type == TK_SEMICOLON) {
					break; // Done.
				}
				else {
					_set_error(vformat(RTR("Unexpected token: '%s'."), get_token_text(tk)));
					return ERR_PARSE_ERROR;
				}
			}
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_GLOBAL_SPACE;
#endif // DEBUG_ENABLED
		} break;
		case TK_STENCIL_MODE: {
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED
			while (true) {
				TkPos pos = _get_tkpos();
				tk = _get_token();

				if (tk.is_integer_constant()) {
					const int reference_value = tk.constant;

					if (shader->stencil_reference != -1) {
						_set_error(vformat(RTR("Duplicated stencil mode reference value: '%s'."),
							reference_value));
						return ERR_PARSE_ERROR;
					}

					if (reference_value < 0) {
						_set_error(
							vformat(RTR("Stencil mode reference value cannot be negative: '%s'."),
								reference_value));
						return ERR_PARSE_ERROR;
					}

					if (reference_value > 255) {
						_set_error(vformat(
							RTR("Stencil mode reference value cannot be greater than 255: '%s'."),
							reference_value));
						return ERR_PARSE_ERROR;
					}

					shader->stencil_reference = reference_value;
				}
				else {
					_set_tkpos(pos);

					Error error = _parse_shader_mode(true, p_stencil_modes, defined_stencil_modes);
					if (error != OK) {
						return error;
					}
				}

				tk = _get_token();

				if (tk.type == TK_COMMA) {
					// all good, do nothing
				}
				else if (tk.type == TK_SEMICOLON) {
					break; // done
				}
				else {
					_set_error(vformat(RTR("Unexpected token: '%s'."), get_token_text(tk)));
					return ERR_PARSE_ERROR;
				}
			}
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_GLOBAL_SPACE;
#endif // DEBUG_ENABLED
		} break;
		case TK_STRUCT: {
			ShaderNode::Struct st;
			DataType type;
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED
			tk = _get_token();
			if (tk.type == TK_IDENTIFIER) {
				st.first = tk.text;
				if (shader->constants.has(st.first) || shader->structs.has(st.first)) {
					_set_redefinition_error(String(st.first));
					return ERR_PARSE_ERROR;
				}
				tk = _get_token();
				if (tk.type != TK_CURLY_BRACKET_OPEN) {
					_set_expected_error("{");
					return ERR_PARSE_ERROR;
				}
			}
			else {
				_set_error(RTR("Expected a struct identifier."));
				return ERR_PARSE_ERROR;
			}

			StructNode* st_node = alloc_node(Node::NODE_TYPE_STRUCT);
			st.second = st_node;

			int member_count = 0;
			HashSet<String> member_names;

			while (true) { // variables list
#ifdef DEBUG_ENABLED
				keyword_completion_context = CF_DATATYPE | CF_PRECISION_MODIFIER;
#endif // DEBUG_ENABLED

				tk = _get_token();
				if (tk.type == TK_CURLY_BRACKET_CLOSE) {
					break;
				}
				String struct_name = "";
				bool struct_dt = false;
				DataPrecision precision = PRECISION_DEFAULT;

				if (tk.type == TK_STRUCT) {
					_set_error(RTR("Nested structs are not allowed."));
					return ERR_PARSE_ERROR;
				}

				if (is_token_precision(tk.type)) {
					precision = get_token_precision(tk.type);
					tk = _get_token();
#ifdef DEBUG_ENABLED
					keyword_completion_context ^= CF_PRECISION_MODIFIER;
#endif // DEBUG_ENABLED
				}

				if (shader->structs.has(tk.text)) {
					struct_name = tk.text;
#ifdef DEBUG_ENABLED
					if (check_warnings && HAS_WARNING(ShaderWarning::UNUSED_STRUCT_FLAG) &&
						used_structs.has(struct_name)) {
						used_structs[struct_name].second = true;
					}
#endif // DEBUG_ENABLED
					struct_dt = true;
				}

				if (!is_token_datatype(tk.type) && !struct_dt) {
					_set_error(RTR("Expected data type."));
					return ERR_PARSE_ERROR;
				}
				else {
					type = struct_dt ? TYPE_STRUCT : get_token_datatype(tk.type);

					if (precision != PRECISION_DEFAULT &&
						_validate_precision(type, precision) != OK) {
						return ERR_PARSE_ERROR;
					}

					if (type == TYPE_VOID || is_sampler_type(type)) {
						_set_error(vformat(
							RTR("A '%s' data type is not allowed here."), get_datatype_name(type)));
						return ERR_PARSE_ERROR;
					}
#ifdef DEBUG_ENABLED
					keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED

					bool first = true;
					bool fixed_array_size = false;
					int array_size = 0;

					do {
						tk = _get_token();

						if (first) {
							first = false;

							if (tk.type != TK_IDENTIFIER && tk.type != TK_BRACKET_OPEN) {
								_set_error(RTR("Expected an identifier or '['."));
								return ERR_PARSE_ERROR;
							}

							if (tk.type == TK_BRACKET_OPEN) {
								Error error = _parse_array_size(
									nullptr, constants, true, nullptr, &array_size, nullptr);
								if (error != OK) {
									return error;
								}
								fixed_array_size = true;
								tk = _get_token();
							}
						}

						if (tk.type != TK_IDENTIFIER) {
							_set_error(RTR("Expected an identifier."));
							return ERR_PARSE_ERROR;
						}

						MemberNode* member = alloc_node(Node::NODE_TYPE_MEMBER);
						member->precision = precision;
						member->datatype = type;
						member->struct_name = struct_name;
						member->name = tk.text;
						member->array_size = array_size;

						if (member_names.has(member->name)) {
							_set_redefinition_error(String(member->name));
							return ERR_PARSE_ERROR;
						}
						member_names.insert(member->name);
						tk = _get_token();

						if (tk.type == TK_BRACKET_OPEN) {
							Error error = _parse_array_size(
								nullptr, constants, true, nullptr, &member->array_size, nullptr);
							if (error != OK) {
								return error;
							}
							tk = _get_token();
						}

						if (!fixed_array_size) {
							array_size = 0;
						}

						if (tk.type != TK_SEMICOLON && tk.type != TK_COMMA) {
							_set_expected_error(",", ";");
							return ERR_PARSE_ERROR;
						}

						st_node->members.push_back(member);
						member_count++;
					} while (tk.type == TK_COMMA); // another member
				}
			}
			if (member_count == 0) {
				_set_error(RTR("Empty structs are not allowed."));
				return ERR_PARSE_ERROR;
			}
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED

			tk = _get_token();
			if (tk.type != TK_SEMICOLON) {
				_set_expected_error(";");
				return ERR_PARSE_ERROR;
			}
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_GLOBAL_SPACE;
#endif // DEBUG_ENABLED

			shader->structs[st.first] = st;
			shader->vstructs.push_back(st); // struct's order is important!
#ifdef DEBUG_ENABLED
			if (check_warnings && HAS_WARNING(ShaderWarning::UNUSED_STRUCT_FLAG)) {
				used_structs.insert(st.first, Usage(tk_line, false));
			}
#endif // DEBUG_ENABLED
		} break;
		case TK_GLOBAL: {
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_UNIFORM_KEYWORD;
			if (_lookup_next(next)) {
				if (next.type == TK_UNIFORM) {
					keyword_completion_context ^= CF_UNIFORM_KEYWORD;
				}
			}
#endif // DEBUG_ENABLED
			tk = _get_token();
			if (tk.type != TK_UNIFORM) {
				_set_expected_after_error("uniform", "global");
				return ERR_PARSE_ERROR;
			}
			uniform_scope = ShaderNode::Uniform::SCOPE_GLOBAL;
		};
			[[fallthrough]];
		case TK_INSTANCE: {
			if (tk.type == TK_INSTANCE) {
#ifdef DEBUG_ENABLED
				keyword_completion_context = CF_UNIFORM_KEYWORD;
				if (_lookup_next(next)) {
					if (next.type == TK_UNIFORM) {
						keyword_completion_context ^= CF_UNIFORM_KEYWORD;
					}
				}
#endif // DEBUG_ENABLED
				if (shader_type_identifier != String() &&
					String(shader_type_identifier) != "spatial" &&
					String(shader_type_identifier) != "canvas_item") {
					_set_error(
						vformat(RTR("Uniform instances are not yet implemented for '%s' shaders."),
							shader_type_identifier));
					return ERR_PARSE_ERROR;
				}
				if (uniform_scope == ShaderNode::Uniform::SCOPE_LOCAL) {
					tk = _get_token();
					if (tk.type != TK_UNIFORM) {
						_set_expected_after_error("uniform", "instance");
						return ERR_PARSE_ERROR;
					}
					uniform_scope = ShaderNode::Uniform::SCOPE_INSTANCE;
				}
			}
		};
			[[fallthrough]];
		case TK_UNIFORM:
		case TK_VARYING: {
			bool is_uniform = tk.type == TK_UNIFORM;
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED
			if (!is_uniform) {
				if (shader_type_identifier == "particles" || shader_type_identifier == "sky" ||
					shader_type_identifier == "fog") {
					_set_error(vformat(
						RTR("Varyings cannot be used in '%s' shaders."), shader_type_identifier));
					return ERR_PARSE_ERROR;
				}
			}
			DataPrecision precision = PRECISION_DEFAULT;
			DataInterpolation interpolation = INTERPOLATION_DEFAULT;
			DataType type;
			String name;
			int array_size = 0;

			tk = _get_token();
#ifdef DEBUG_ENABLED
			bool temp_error = false;
			uint32_t datatype_flag;

			if (!is_uniform) {
				datatype_flag = CF_VARYING_TYPE;
				keyword_completion_context =
					CF_INTERPOLATION_QUALIFIER | CF_PRECISION_MODIFIER | datatype_flag;

				if (_lookup_next(next)) {
					if (is_token_interpolation(next.type)) {
						keyword_completion_context ^= (CF_INTERPOLATION_QUALIFIER | datatype_flag);
					}
					else if (is_token_precision(next.type)) {
						keyword_completion_context ^= (CF_PRECISION_MODIFIER | datatype_flag);
					}
					else if (is_token_datatype(next.type)) {
						keyword_completion_context ^= datatype_flag;
					}
				}
			}
			else {
				datatype_flag = CF_UNIFORM_TYPE;
				keyword_completion_context = CF_PRECISION_MODIFIER | datatype_flag;

				if (_lookup_next(next)) {
					if (is_token_precision(next.type)) {
						keyword_completion_context ^= (CF_PRECISION_MODIFIER | datatype_flag);
					}
					else if (is_token_datatype(next.type)) {
						keyword_completion_context ^= datatype_flag;
					}
				}
			}
#endif // DEBUG_ENABLED

			if (is_token_interpolation(tk.type)) {
				if (is_uniform) {
					_set_error(RTR("Interpolation qualifiers are not supported for uniforms."));
#ifdef DEBUG_ENABLED
					temp_error = true;
#else
					return ERR_PARSE_ERROR;
#endif // DEBUG_ENABLED
				}
				interpolation = get_token_interpolation(tk.type);
				tk = _get_token();
#ifdef DEBUG_ENABLED
				if (keyword_completion_context & CF_INTERPOLATION_QUALIFIER) {
					keyword_completion_context ^= CF_INTERPOLATION_QUALIFIER;
				}
				if (_lookup_next(next)) {
					if (is_token_precision(next.type)) {
						keyword_completion_context ^= CF_PRECISION_MODIFIER;
					}
					else if (is_token_datatype(next.type)) {
						keyword_completion_context ^= datatype_flag;
					}
				}
				if (temp_error) {
					return ERR_PARSE_ERROR;
				}
#endif // DEBUG_ENABLED
			}

			if (is_token_precision(tk.type)) {
				precision = get_token_precision(tk.type);
				tk = _get_token();
#ifdef DEBUG_ENABLED
				if (keyword_completion_context & CF_INTERPOLATION_QUALIFIER) {
					keyword_completion_context ^= CF_INTERPOLATION_QUALIFIER;
				}
				if (keyword_completion_context & CF_PRECISION_MODIFIER) {
					keyword_completion_context ^= CF_PRECISION_MODIFIER;
				}
				if (_lookup_next(next)) {
					if (is_token_datatype(next.type)) {
						keyword_completion_context = CF_UNSPECIFIED;
					}
				}
#endif // DEBUG_ENABLED
			}

			if (shader->structs.has(tk.text)) {
				if (is_uniform) {
					_set_error(vformat(
						RTR("The '%s' data type is not supported for uniforms."), "struct"));
					return ERR_PARSE_ERROR;
				}
				else {
					_set_error(vformat(RTR("The '%s' data type is not allowed here."), "struct"));
					return ERR_PARSE_ERROR;
				}
			}

			if (!is_token_datatype(tk.type)) {
				_set_error(RTR("Expected data type."));
				return ERR_PARSE_ERROR;
			}

			type = get_token_datatype(tk.type);

			if (precision != PRECISION_DEFAULT && _validate_precision(type, precision) != OK) {
				return ERR_PARSE_ERROR;
			}

			if (type == TYPE_VOID) {
				_set_error(vformat(RTR("The '%s' data type is not allowed here."), "void"));
				return ERR_PARSE_ERROR;
			}

			if (!is_uniform && interpolation != INTERPOLATION_DEFAULT && type < TYPE_INT) {
				_set_error(
					vformat(RTR("Interpolation modifier '%s' cannot be used with boolean types."),
						get_interpolation_name(interpolation)));
				return ERR_PARSE_ERROR;
			}

			if (!is_uniform && type > TYPE_MAT4) {
				_set_error(RTR("Invalid data type for varying."));
				return ERR_PARSE_ERROR;
			}

#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED
			tk = _get_token();

			if (tk.type != TK_IDENTIFIER && tk.type != TK_BRACKET_OPEN) {
				_set_error(RTR("Expected an identifier or '['."));
				return ERR_PARSE_ERROR;
			}

			if (tk.type == TK_BRACKET_OPEN) {
				Error error =
					_parse_array_size(nullptr, constants, true, nullptr, &array_size, nullptr);
				if (error != OK) {
					return error;
				}
				tk = _get_token();
			}

			if (tk.type != TK_IDENTIFIER) {
				_set_error(RTR("Expected an identifier."));
				return ERR_PARSE_ERROR;
			}

			prev_pos = _get_tkpos();
			name = tk.text;

			if (_find_identifier(nullptr, false, constants, name)) {
				_set_redefinition_error(String(name));
				return ERR_PARSE_ERROR;
			}

			if (has_builtin(p_functions, name)) {
				_set_redefinition_error(String(name));
				return ERR_PARSE_ERROR;
			}

			if (is_uniform) {
				if (uniform_scope == ShaderNode::Uniform::SCOPE_GLOBAL &&
					Engine::is_editor_hint()) { // Type checking for global uniforms is not allowed
												// outside the editor.
					// validate global uniform
					DataType gvtype = global_shader_uniform_get_type_func(name);
					if (gvtype == TYPE_MAX) {
						_set_error(vformat(RTR("Global uniform '%s' does not exist. Create it in "
											   "Project Settings."),
							String(name)));
						return ERR_PARSE_ERROR;
					}

					if (type != gvtype) {
						_set_error(vformat(RTR("Global uniform '%s' must be of type '%s'."),
							String(name), get_datatype_name(gvtype)));
						return ERR_PARSE_ERROR;
					}
				}
				ShaderNode::Uniform uniform;

				uniform.type = type;
				uniform.scope = uniform_scope;
				uniform.precision = precision;
				uniform.array_size = array_size;
				uniform.group = current_uniform_group_name;

				tk = _get_token();
				if (tk.type == TK_BRACKET_OPEN) {
					Error error = _parse_array_size(
						nullptr, constants, true, nullptr, &uniform.array_size, nullptr);
					if (error != OK) {
						return error;
					}
					tk = _get_token();
				}

				if (is_sampler_type(type)) {
					if (uniform_scope == ShaderNode::Uniform::SCOPE_INSTANCE) {
						_set_error(
							vformat(RTR("The '%s' qualifier is not supported for sampler types."),
								"SCOPE_INSTANCE"));
						return ERR_PARSE_ERROR;
					}
					uniform.texture_order = texture_uniforms++;
					uniform.texture_binding = texture_binding;
					if (uniform.array_size > 0) {
						texture_binding += uniform.array_size;
					}
					else {
						++texture_binding;
					}
					uniform.order = -1;
					uniform.prop_order = prop_index++;
				}
				else {
					if (uniform_scope == ShaderNode::Uniform::SCOPE_INSTANCE &&
						(type == TYPE_MAT2 || type == TYPE_MAT3 || type == TYPE_MAT4)) {
						_set_error(
							vformat(RTR("The '%s' qualifier is not supported for matrix types."),
								"SCOPE_INSTANCE"));
						return ERR_PARSE_ERROR;
					}
					uniform.texture_order = -1;
					if (uniform_scope != ShaderNode::Uniform::SCOPE_INSTANCE) {
						uniform.order = uniforms++;
						uniform.prop_order = prop_index++;
#ifdef DEBUG_ENABLED
						if (check_device_limit_warnings) {
							if (uniform.array_size > 0) {
								int size = get_datatype_size(uniform.type) * uniform.array_size;
								int m = (16 * uniform.array_size);
								if ((size % m) != 0U) {
									size += m - (size % m);
								}
								uniform_buffer_size += size;
							}
							else {
								uniform_buffer_size += get_datatype_size(uniform.type);
							}

							if (uniform_buffer_exceeded_line == -1 &&
								uniform_buffer_size > max_uniform_buffer_size) {
								uniform_buffer_exceeded_line = tk_line;
							}
						}
#endif // DEBUG_ENABLED
					}
				}

				if (uniform.array_size > 0) {
					if (uniform_scope == ShaderNode::Uniform::SCOPE_GLOBAL) {
						_set_error(
							vformat(RTR("The '%s' qualifier is not supported for uniform arrays."),
								"SCOPE_GLOBAL"));
						return ERR_PARSE_ERROR;
					}
					if (uniform_scope == ShaderNode::Uniform::SCOPE_INSTANCE) {
						_set_error(
							vformat(RTR("The '%s' qualifier is not supported for uniform arrays."),
								"SCOPE_INSTANCE"));
						return ERR_PARSE_ERROR;
					}
				}

				int custom_instance_index = -1;

				if (tk.type == TK_COLON) {
					completion_type = COMPLETION_HINT;
					completion_base = type;
					completion_base_array = uniform.array_size > 0;

					// hint
					do {
						tk = _get_token();
						completion_line = tk.line;

						if (!is_token_hint(tk.type)) {
							_set_error(RTR("Expected valid type hint after ':'."));
							return ERR_PARSE_ERROR;
						}

						if (uniform.array_size > 0) {
							static Vector<int> supported_hints = {TK_HINT_SOURCE_COLOR,
								TK_HINT_COLOR_CONVERSION_DISABLED, TK_REPEAT_DISABLE,
								TK_REPEAT_ENABLE, TK_FILTER_LINEAR, TK_FILTER_LINEAR_MIPMAP,
								TK_FILTER_LINEAR_MIPMAP_ANISOTROPIC, TK_FILTER_NEAREST,
								TK_FILTER_NEAREST_MIPMAP, TK_FILTER_NEAREST_MIPMAP_ANISOTROPIC};
							if (!supported_hints.has(tk.type)) {
								_set_error(RTR("This hint is not supported for uniform arrays."));
								return ERR_PARSE_ERROR;
							}
						}

						ShaderNode::Uniform::Hint new_hint = ShaderNode::Uniform::HINT_NONE;
						TextureFilter new_filter = FILTER_DEFAULT;
						TextureRepeat new_repeat = REPEAT_DEFAULT;

						switch (tk.type) {
						case TK_HINT_SOURCE_COLOR: {
							if (type != TYPE_VEC3 && type != TYPE_VEC4 && !is_sampler_type(type)) {
								_set_error(vformat(RTR("Source color hint is for '%s', '%s' or "
													   "sampler types only."),
									"vec3", "vec4"));
								return ERR_PARSE_ERROR;
							}

							if (is_sampler_type(type)) {
								if (uniform.use_color) {
									_set_error(
										vformat(RTR("Duplicated hint: '%s'."), "source_color"));
									return ERR_PARSE_ERROR;
								}
								uniform.use_color = true;
							}
							else {
								new_hint = ShaderNode::Uniform::HINT_SOURCE_COLOR;
							}
						} break;
						case TK_HINT_COLOR_CONVERSION_DISABLED: {
							if (type != TYPE_VEC3 && type != TYPE_VEC4) {
								_set_error(vformat(
									RTR("Source color conversion disabled hint is for '%s', '%s'."),
									"vec3", "vec4"));
								return ERR_PARSE_ERROR;
							}
							if (uniform.hint != ShaderNode::Uniform::HINT_SOURCE_COLOR) {
								_set_error(vformat(RTR("Hint '%s' should be preceded by '%s'."),
									"color_conversion_disabled", "source_color"));
								return ERR_PARSE_ERROR;
							}
							uniform.hint = ShaderNode::Uniform::HINT_NONE;
							new_hint = ShaderNode::Uniform::HINT_COLOR_CONVERSION_DISABLED;
						} break;
						case TK_HINT_DEFAULT_BLACK_TEXTURE: {
							new_hint = ShaderNode::Uniform::HINT_DEFAULT_BLACK;
						} break;
						case TK_HINT_DEFAULT_WHITE_TEXTURE: {
							new_hint = ShaderNode::Uniform::HINT_DEFAULT_WHITE;
						} break;
						case TK_HINT_DEFAULT_TRANSPARENT_TEXTURE: {
							new_hint = ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT;
						} break;
						case TK_HINT_NORMAL_TEXTURE: {
							new_hint = ShaderNode::Uniform::HINT_NORMAL;
						} break;
						case TK_HINT_ROUGHNESS_NORMAL_TEXTURE: {
							new_hint = ShaderNode::Uniform::HINT_ROUGHNESS_NORMAL;
						} break;
						case TK_HINT_ROUGHNESS_R: {
							new_hint = ShaderNode::Uniform::HINT_ROUGHNESS_R;
						} break;
						case TK_HINT_ROUGHNESS_G: {
							new_hint = ShaderNode::Uniform::HINT_ROUGHNESS_G;
						} break;
						case TK_HINT_ROUGHNESS_B: {
							new_hint = ShaderNode::Uniform::HINT_ROUGHNESS_B;
						} break;
						case TK_HINT_ROUGHNESS_A: {
							new_hint = ShaderNode::Uniform::HINT_ROUGHNESS_A;
						} break;
						case TK_HINT_ROUGHNESS_GRAY: {
							new_hint = ShaderNode::Uniform::HINT_ROUGHNESS_GRAY;
						} break;
						case TK_HINT_ANISOTROPY_TEXTURE: {
							new_hint = ShaderNode::Uniform::HINT_ANISOTROPY;
						} break;
						case TK_HINT_RANGE: {
							if (type != TYPE_FLOAT && type != TYPE_INT) {
								_set_error(vformat(
									RTR("Range hint is for '%s' and '%s' only."), "float", "int"));
								return ERR_PARSE_ERROR;
							}

							tk = _get_token();
							if (tk.type != TK_PARENTHESIS_OPEN) {
								_set_expected_after_error("(", "hint_range");
								return ERR_PARSE_ERROR;
							}

							if (!_parse_numeric_constant_expression(
									constants, uniform.hint_range[0])) {
								_set_error(RTR("Expected a valid numeric expression."));
								return ERR_PARSE_ERROR;
							}

							tk = _get_token();

							if (tk.type != TK_COMMA) {
								_set_expected_error(",");
								return ERR_PARSE_ERROR;
							}

							if (!_parse_numeric_constant_expression(
									constants, uniform.hint_range[1])) {
								_set_error(RTR("Expected a valid numeric expression after ','."));
								return ERR_PARSE_ERROR;
							}

							tk = _get_token();

							if (tk.type == TK_COMMA) {
								if (!_parse_numeric_constant_expression(
										constants, uniform.hint_range[2])) {
									_set_error(
										RTR("Expected a valid numeric expression after ','."));
									return ERR_PARSE_ERROR;
								}
								tk = _get_token();
							}
							else {
								if (type == TYPE_INT) {
									uniform.hint_range[2] = 1;
								}
								else {
									uniform.hint_range[2] = 0.001;
								}
							}

							if (tk.type != TK_PARENTHESIS_CLOSE) {
								_set_expected_error(")");
								return ERR_PARSE_ERROR;
							}

							new_hint = ShaderNode::Uniform::HINT_RANGE;
						} break;
						case TK_HINT_ENUM: {
							if (type != TYPE_INT) {
								_set_error(vformat(RTR("Enum hint is for '%s' only."), "int"));
								return ERR_PARSE_ERROR;
							}

							tk = _get_token();
							if (tk.type != TK_PARENTHESIS_OPEN) {
								_set_expected_after_error("(", "hint_enum");
								return ERR_PARSE_ERROR;
							}

							while (true) {
								tk = _get_token();

								if (tk.type != TK_STRING_CONSTANT) {
									_set_error(RTR("Expected a string constant."));
									return ERR_PARSE_ERROR;
								}

								uniform.hint_enum_names.push_back(tk.text);

								tk = _get_token();

								if (tk.type == TK_PARENTHESIS_CLOSE) {
									break;
								}
								else if (tk.type != TK_COMMA) {
									_set_error(RTR("Expected ',' or ')' after string constant."));
									return ERR_PARSE_ERROR;
								}
							}

							new_hint = ShaderNode::Uniform::HINT_ENUM;
						} break;
						case TK_HINT_INSTANCE_INDEX: {
							if (custom_instance_index != -1) {
								_set_error(
									vformat(RTR("Can only specify '%s' once."), "instance_index"));
								return ERR_PARSE_ERROR;
							}

							tk = _get_token();
							if (tk.type != TK_PARENTHESIS_OPEN) {
								_set_expected_after_error("(", "instance_index");
								return ERR_PARSE_ERROR;
							}

							tk = _get_token();

							if (tk.type == TK_OP_SUB) {
								_set_error(RTR("The instance index can't be negative."));
								return ERR_PARSE_ERROR;
							}

							if (!tk.is_integer_constant()) {
								_set_error(RTR("Expected an integer constant."));
								return ERR_PARSE_ERROR;
							}

							custom_instance_index = tk.constant;
							current_uniform_instance_index_defined = true;

							if (custom_instance_index >= MAX_INSTANCE_UNIFORM_INDICES) {
								_set_error(vformat(RTR("Allowed instance uniform indices must be "
													   "within [0..%d] range."),
									MAX_INSTANCE_UNIFORM_INDICES - 1));
								return ERR_PARSE_ERROR;
							}

							tk = _get_token();

							if (tk.type != TK_PARENTHESIS_CLOSE) {
								_set_expected_error(")");
								return ERR_PARSE_ERROR;
							}
						} break;
						case TK_HINT_SCREEN_TEXTURE: {
							new_hint = ShaderNode::Uniform::HINT_SCREEN_TEXTURE;
							--texture_uniforms;
							--texture_binding;
							if (shader_type_identifier != String() &&
								!(String(shader_type_identifier) == "spatial" ||
									String(shader_type_identifier) == "canvas_item")) {
								_set_error(vformat(
									RTR("'hint_screen_texture' is not supported in '%s' shaders."),
									shader_type_identifier));
								return ERR_PARSE_ERROR;
							}
						} break;
						case TK_HINT_NORMAL_ROUGHNESS_TEXTURE: {
							new_hint = ShaderNode::Uniform::HINT_NORMAL_ROUGHNESS_TEXTURE;
							--texture_uniforms;
							--texture_binding;
							if (OS::get_current_rendering_method() !=
								"forward_plus") {
								_set_error(RTR("'hint_normal_roughness_texture' is only available "
											   "when using the Forward+ renderer."));
								return ERR_PARSE_ERROR;
							}
							if (shader_type_identifier != String() &&
								String(shader_type_identifier) != "spatial") {
								_set_error(vformat(RTR("'hint_normal_roughness_texture' is not "
													   "supported in '%s' shaders."),
									shader_type_identifier));
								return ERR_PARSE_ERROR;
							}
						} break;
						case TK_HINT_DEPTH_TEXTURE: {
							new_hint = ShaderNode::Uniform::HINT_DEPTH_TEXTURE;
							--texture_uniforms;
							--texture_binding;
							if (shader_type_identifier != String() &&
								String(shader_type_identifier) != "spatial") {
								_set_error(vformat(
									RTR("'hint_depth_texture' is not supported in '%s' shaders."),
									shader_type_identifier));
								return ERR_PARSE_ERROR;
							}
						} break;
						case TK_HINT_BLIT_SOURCE0: {
							new_hint = ShaderNode::Uniform::HINT_BLIT_SOURCE0;
							--texture_uniforms;
							--texture_binding;
							if (shader_type_identifier != String() &&
								String(shader_type_identifier) != "texture_blit") {
								_set_error(vformat(
									RTR("'hint_blit_source' is not supported in '%s' shaders."),
									shader_type_identifier));
								return ERR_PARSE_ERROR;
							}
						} break;
						case TK_HINT_BLIT_SOURCE1: {
							new_hint = ShaderNode::Uniform::HINT_BLIT_SOURCE1;
							--texture_uniforms;
							--texture_binding;
							if (shader_type_identifier != String() &&
								String(shader_type_identifier) != "texture_blit") {
								_set_error(vformat(
									RTR("'hint_blit_source' is not supported in '%s' shaders."),
									shader_type_identifier));
								return ERR_PARSE_ERROR;
							}
						} break;
						case TK_HINT_BLIT_SOURCE2: {
							new_hint = ShaderNode::Uniform::HINT_BLIT_SOURCE2;
							--texture_uniforms;
							--texture_binding;
							if (shader_type_identifier != String() &&
								String(shader_type_identifier) != "texture_blit") {
								_set_error(vformat(
									RTR("'hint_blit_source' is not supported in '%s' shaders."),
									shader_type_identifier));
								return ERR_PARSE_ERROR;
							}
						} break;
						case TK_HINT_BLIT_SOURCE3: {
							new_hint = ShaderNode::Uniform::HINT_BLIT_SOURCE3;
							--texture_uniforms;
							--texture_binding;
							if (shader_type_identifier != String() &&
								String(shader_type_identifier) != "texture_blit") {
								_set_error(vformat(
									RTR("'hint_blit_source' is not supported in '%s' shaders."),
									shader_type_identifier));
								return ERR_PARSE_ERROR;
							}
						} break;
						case TK_FILTER_NEAREST: {
							new_filter = FILTER_NEAREST;
						} break;
						case TK_FILTER_LINEAR: {
							new_filter = FILTER_LINEAR;
						} break;
						case TK_FILTER_NEAREST_MIPMAP: {
							new_filter = FILTER_NEAREST_MIPMAP;
						} break;
						case TK_FILTER_LINEAR_MIPMAP: {
							new_filter = FILTER_LINEAR_MIPMAP;
						} break;
						case TK_FILTER_NEAREST_MIPMAP_ANISOTROPIC: {
							new_filter = FILTER_NEAREST_MIPMAP_ANISOTROPIC;
						} break;
						case TK_FILTER_LINEAR_MIPMAP_ANISOTROPIC: {
							new_filter = FILTER_LINEAR_MIPMAP_ANISOTROPIC;
						} break;
						case TK_REPEAT_DISABLE: {
							new_repeat = REPEAT_DISABLE;
						} break;
						case TK_REPEAT_ENABLE: {
							new_repeat = REPEAT_ENABLE;
						} break;

						default:
							break;
						}

						bool is_sampler_hint =
							new_hint != ShaderNode::Uniform::HINT_NONE &&
							new_hint != ShaderNode::Uniform::HINT_SOURCE_COLOR &&
							new_hint != ShaderNode::Uniform::HINT_COLOR_CONVERSION_DISABLED &&
							new_hint != ShaderNode::Uniform::HINT_RANGE &&
							new_hint != ShaderNode::Uniform::HINT_ENUM;
						if (((new_filter != FILTER_DEFAULT || new_repeat != REPEAT_DEFAULT) ||
								is_sampler_hint) &&
							!is_sampler_type(type)) {
							_set_error(RTR("This hint is only for sampler types."));
							return ERR_PARSE_ERROR;
						}

						if (new_hint != ShaderNode::Uniform::HINT_NONE) {
							if (uniform.hint != ShaderNode::Uniform::HINT_NONE) {
								if (uniform.hint == new_hint) {
									_set_error(vformat(RTR("Duplicated hint: '%s'."),
										get_uniform_hint_name(new_hint)));
								}
								else {
									_set_error(vformat(RTR("Redefinition of hint: '%s'. The hint "
														   "has already been set to '%s'."),
										get_uniform_hint_name(new_hint),
										get_uniform_hint_name(uniform.hint)));
								}
								return ERR_PARSE_ERROR;
							}
							else {
								uniform.hint = new_hint;
								current_uniform_hint = new_hint;
							}
						}

						if (new_filter != FILTER_DEFAULT) {
							if (uniform.filter != FILTER_DEFAULT) {
								if (uniform.filter == new_filter) {
									_set_error(vformat(RTR("Duplicated filter mode: '%s'."),
										get_texture_filter_name(new_filter)));
								}
								else {
									_set_error(
										vformat(RTR("Redefinition of filter mode: '%s'. The filter "
													"mode has already been set to '%s'."),
											get_texture_filter_name(new_filter),
											get_texture_filter_name(uniform.filter)));
								}
								return ERR_PARSE_ERROR;
							}
							else {
								uniform.filter = new_filter;
								current_uniform_filter = new_filter;
							}
						}

						if (new_repeat != REPEAT_DEFAULT) {
							if (uniform.repeat != REPEAT_DEFAULT) {
								if (uniform.repeat == new_repeat) {
									_set_error(vformat(RTR("Duplicated repeat mode: '%s'."),
										get_texture_repeat_name(new_repeat)));
								}
								else {
									_set_error(
										vformat(RTR("Redefinition of repeat mode: '%s'. The repeat "
													"mode has already been set to '%s'."),
											get_texture_repeat_name(new_repeat),
											get_texture_repeat_name(uniform.repeat)));
								}
								return ERR_PARSE_ERROR;
							}
							else {
								uniform.repeat = new_repeat;
								current_uniform_repeat = new_repeat;
							}
						}

						tk = _get_token();

					} while (tk.type == TK_COMMA);
				}

				if (uniform_scope == ShaderNode::Uniform::SCOPE_INSTANCE) {
					if (custom_instance_index >= 0) {
						uniform.instance_index = custom_instance_index;
					}
					else {
						uniform.instance_index = instance_index++;
						if (instance_index > MAX_INSTANCE_UNIFORM_INDICES) {
							_set_error(vformat(
								RTR("Too many '%s' uniforms in shader, maximum supported is %d."),
								"instance", MAX_INSTANCE_UNIFORM_INDICES));
							return ERR_PARSE_ERROR;
						}
					}
				}

				// reset scope for next uniform

				if (tk.type == TK_OP_ASSIGN) {
					if (uniform.array_size > 0) {
						_set_error(
							RTR("Setting default values to uniform arrays is not supported."));
						return ERR_PARSE_ERROR;
					}

					Node* expr = _parse_and_reduce_expression(nullptr, constants);
					if (!expr) {
						return ERR_PARSE_ERROR;
					}
					if (expr->type != Node::NODE_TYPE_CONSTANT) {
						_set_error(RTR("Expected constant expression after '='."));
						return ERR_PARSE_ERROR;
					}

					ConstantNode* cn = static_cast<ConstantNode*>(expr);

					uniform.default_value.resize(cn->values.size());

					if (!convert_constant(cn, uniform.type, uniform.default_value.ptrw())) {
						_set_error(vformat(RTR("Can't convert constant to '%s'."),
							get_datatype_name(uniform.type)));
						return ERR_PARSE_ERROR;
					}
					tk = _get_token();
				}

				shader->uniforms[name] = uniform;
#ifdef DEBUG_ENABLED
				if (check_warnings && HAS_WARNING(ShaderWarning::UNUSED_UNIFORM_FLAG)) {
					used_uniforms.insert(name, Usage(tk_line, false));
				}
#endif // DEBUG_ENABLED

				// reset scope for next uniform
				uniform_scope = ShaderNode::Uniform::SCOPE_LOCAL;

				if (tk.type != TK_SEMICOLON) {
					_set_expected_error(";");
					return ERR_PARSE_ERROR;
				}

#ifdef DEBUG_ENABLED
				keyword_completion_context = CF_GLOBAL_SPACE;
#endif // DEBUG_ENABLED
				completion_type = COMPLETION_NONE;

				current_uniform_hint = ShaderNode::Uniform::HINT_NONE;
				current_uniform_filter = FILTER_DEFAULT;
				current_uniform_repeat = REPEAT_DEFAULT;
				current_uniform_instance_index_defined = false;
			}
			else { // varying
				ShaderNode::Varying varying;
				varying.type = type;
				varying.precision = precision;
				varying.interpolation = interpolation;
				varying.tkpos = prev_pos;
				varying.array_size = array_size;

				tk = _get_token();
				if (tk.type != TK_SEMICOLON && tk.type != TK_BRACKET_OPEN) {
					if (array_size == 0) {
						_set_expected_error(";", "[");
					}
					else {
						_set_expected_error(";");
					}
					return ERR_PARSE_ERROR;
				}

				if (tk.type == TK_BRACKET_OPEN) {
					Error error = _parse_array_size(
						nullptr, constants, true, nullptr, &varying.array_size, nullptr);
					if (error != OK) {
						return error;
					}
					tk = _get_token();
				}

				shader->varyings[name] = varying;
#ifdef DEBUG_ENABLED
				if (check_warnings && HAS_WARNING(ShaderWarning::UNUSED_VARYING_FLAG)) {
					used_varyings.insert(name, Usage(tk_line, false));
				}
#endif // DEBUG_ENABLED
			}

		} break;
		case TK_UNIFORM_GROUP: {
			tk = _get_token();
			if (tk.type == TK_IDENTIFIER) {
				current_uniform_group_name = tk.text;

				tk = _get_token();
				while (tk.type == TK_PERIOD) {
					tk = _get_token();

					if (tk.type == TK_IDENTIFIER) {
						current_uniform_group_name += "/" + tk.text;
					}
					else {
						_set_error(RTR("Expected an uniform subgroup identifier."));
						return ERR_PARSE_ERROR;
					}

					tk = _get_token();
				}

				if (tk.type != TK_SEMICOLON) {
					_set_expected_error(";", ".");
					return ERR_PARSE_ERROR;
				}
			}
			else {
				if (tk.type != TK_SEMICOLON) {
					if (current_uniform_group_name.is_empty()) {
						_set_error(RTR("Expected an uniform group identifier."));
					}
					else {
						_set_error(RTR("Expected an uniform group identifier or `;`."));
					}
					return ERR_PARSE_ERROR;
				}
				else if (current_uniform_group_name.is_empty()) {
					_set_error(RTR("Group needs to be opened before."));
					return ERR_PARSE_ERROR;
				}
				else {
					current_uniform_group_name = "";
				}
			}
		} break;
		case TK_SHADER_TYPE: {
			_set_error(RTR("Shader type is already defined."));
			return ERR_PARSE_ERROR;
		} break;
		default: {
			// function or constant variable

			bool is_constant = false;
			bool is_struct = false;
			String struct_name;
			DataPrecision precision = PRECISION_DEFAULT;
			DataType type;
			String name;
			int array_size = 0;

			if (tk.type == TK_CONST) {
				is_constant = true;
				tk = _get_token();
			}

			if (is_token_precision(tk.type)) {
				precision = get_token_precision(tk.type);
				tk = _get_token();
			}

			if (shader->structs.has(tk.text)) {
				is_struct = true;
				struct_name = tk.text;
			}
			else {
#ifdef DEBUG_ENABLED
				if (_lookup_next(next)) {
					if (next.type == TK_UNIFORM) {
						keyword_completion_context = CF_UNIFORM_QUALIFIER;
					}
				}
#endif // DEBUG_ENABLED
				if (!is_token_datatype(tk.type)) {
					_set_error(RTR("Expected constant, function, uniform or varying."));
					return ERR_PARSE_ERROR;
				}

				if (!is_token_variable_datatype(tk.type)) {
					if (is_constant) {
						_set_error(RTR("Invalid constant type (samplers are not allowed)."));
					}
					else {
						_set_error(RTR("Invalid function type (samplers are not allowed)."));
					}
					return ERR_PARSE_ERROR;
				}
			}

			if (is_struct) {
				type = TYPE_STRUCT;
			}
			else {
				type = get_token_datatype(tk.type);
			}

			if (precision != PRECISION_DEFAULT && _validate_precision(type, precision) != OK) {
				return ERR_PARSE_ERROR;
			}

			prev_pos = _get_tkpos();
			tk = _get_token();

#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED

			bool unknown_size = false;
			bool fixed_array_size = false;

			if (tk.type == TK_BRACKET_OPEN) {
				Error error = _parse_array_size(
					nullptr, constants, !is_constant, nullptr, &array_size, &unknown_size);
				if (error != OK) {
					return error;
				}
				fixed_array_size = true;
				prev_pos = _get_tkpos();
			}

			_set_tkpos(prev_pos);

			_get_completable_identifier(nullptr, COMPLETION_MAIN_FUNCTION, name);

			if (name == String()) {
				if (is_constant) {
					_set_error(RTR("Expected an identifier or '[' after type."));
				}
				else {
					_set_error(RTR("Expected a function name after type."));
				}
				return ERR_PARSE_ERROR;
			}

			IdentifierType itype;
			if (shader->structs.has(name) ||
				(_find_identifier(nullptr, false, constants, name, nullptr, &itype) &&
					itype != IDENTIFIER_FUNCTION) ||
				has_builtin(p_functions, name, !is_constant)) {
				_set_redefinition_error(String(name));
				return ERR_PARSE_ERROR;
			}

			tk = _get_token();
			if (tk.type != TK_PARENTHESIS_OPEN) {
				if (type == TYPE_VOID) {
					_set_error(RTR("Expected '(' after function identifier."));
					return ERR_PARSE_ERROR;
				}

				// variable
				while (true) {
					ShaderNode::Constant constant;
					constant.name = name;
					constant.type = is_struct ? TYPE_STRUCT : type;
					constant.struct_name = struct_name;
					constant.precision = precision;
					constant.initializer = nullptr;
					constant.array_size = array_size;
					is_const_decl = true;

					if (tk.type == TK_BRACKET_OPEN) {
						Error error = _parse_array_size(nullptr, constants, false, nullptr,
							&constant.array_size, &unknown_size);
						if (error != OK) {
							return error;
						}
						tk = _get_token();
					}

					if (tk.type == TK_OP_ASSIGN) {
						if (!is_constant) {
							_set_error(
								vformat(RTR("Global non-constant variables are not supported. "
											"Expected '%s' keyword before constant definition."),
									"const"));
							return ERR_PARSE_ERROR;
						}

						if (constant.array_size > 0 || unknown_size) {
							bool full_def = false;

							VariableDeclarationNode::Declaration decl;
							decl.first.first = name;
							decl.first.second = constant.array_size;

							tk = _get_token();

							if (tk.type != TK_CURLY_BRACKET_OPEN) {
								if (unknown_size) {
									_set_expected_error("{");
									return ERR_PARSE_ERROR;
								}

								full_def = true;

								DataPrecision precision2 = PRECISION_DEFAULT;
								if (is_token_precision(tk.type)) {
									precision2 = get_token_precision(tk.type);
									tk = _get_token();
									if (!is_token_nonvoid_datatype(tk.type)) {
										_set_error(
											RTR("Expected data type after precision modifier."));
										return ERR_PARSE_ERROR;
									}
								}

								String struct_name2;
								DataType type2;

								if (shader->structs.has(tk.text)) {
									type2 = TYPE_STRUCT;
									struct_name2 = tk.text;
								}
								else {
									if (!is_token_variable_datatype(tk.type)) {
										_set_error(RTR("Invalid data type for the array."));
										return ERR_PARSE_ERROR;
									}
									type2 = get_token_datatype(tk.type);
								}

								int array_size2 = 0;
								tk = _get_token();

								if (tk.type == TK_BRACKET_OPEN) {
									bool is_unknown_size = false;
									Error error = _parse_array_size(nullptr, constants, false,
										nullptr, &array_size2, &is_unknown_size);
									if (error != OK) {
										return error;
									}
									if (is_unknown_size) {
										array_size2 = constant.array_size;
									}
									tk = _get_token();
								}
								else {
									_set_expected_error("[");
									return ERR_PARSE_ERROR;
								}

								if (constant.precision != precision2 || constant.type != type2 ||
									struct_name != struct_name2 ||
									constant.array_size != array_size2) {
									String from;
									if (type2 == TYPE_STRUCT) {
										from += struct_name2;
									}
									else {
										if (precision2 != PRECISION_DEFAULT) {
											from += get_precision_name(precision2);
											from += " ";
										}
										from += get_datatype_name(type2);
									}
									from += "[";
									from += itos(array_size2);
									from += "]'";

									String to;
									if (type == TYPE_STRUCT) {
										to += struct_name;
									}
									else {
										if (precision != PRECISION_DEFAULT) {
											to += get_precision_name(precision);
											to += " ";
										}
										to += get_datatype_name(type);
									}
									to += "[";
									to += itos(constant.array_size);
									to += "]'";

									_set_error(vformat(
										RTR("Cannot convert from '%s' to '%s'."), from, to));
									return ERR_PARSE_ERROR;
								}
							}

							bool curly = tk.type == TK_CURLY_BRACKET_OPEN;

							if (unknown_size) {
								if (!curly) {
									_set_expected_error("{");
									return ERR_PARSE_ERROR;
								}
							}
							else {
								if (full_def) {
									if (curly) {
										_set_expected_error("(");
										return ERR_PARSE_ERROR;
									}
								}
							}

							if (tk.type == TK_PARENTHESIS_OPEN || curly) { // initialization
								while (true) {
									Node* n = _parse_and_reduce_expression(nullptr, constants);
									if (!n) {
										return ERR_PARSE_ERROR;
									}

									if (n->type == Node::NODE_TYPE_OPERATOR &&
										static_cast<OperatorNode*>(n)->op == OP_CALL) {
										_set_error(RTR("Expected constant expression."));
										return ERR_PARSE_ERROR;
									}

									if (!_compare_datatypes(constant.type, struct_name, 0,
											n->get_datatype(), n->get_datatype_name(), 0)) {
										return ERR_PARSE_ERROR;
									}

									tk = _get_token();
									if (tk.type == TK_COMMA) {
										decl.second.second.first.push_back(n);
										continue;
									}
									else if (!curly && tk.type == TK_PARENTHESIS_CLOSE) {
										decl.second.second.first.push_back(n);
										break;
									}
									else if (curly && tk.type == TK_CURLY_BRACKET_CLOSE) {
										decl.second.second.first.push_back(n);
										break;

									}
									else {
										if (curly) {
											_set_expected_error("}", ",");
										}
										else {
											_set_expected_error(")", ",");
										}
										return ERR_PARSE_ERROR;
									}
								}
								if (unknown_size) {
									decl.first.second = decl.second.second.first.size();
									constant.array_size = decl.second.second.first.size();
								}
								else if (decl.second.second.first.size() != constant.array_size) {
									_set_error(vformat(RTR("Array size mismatch. Expected %d "
														   "elements (found %d)."),
										constant.array_size, decl.second.second.first.size()));
									return ERR_PARSE_ERROR;
								}
							}
							else {
								_set_expected_error("(");
								return ERR_PARSE_ERROR;
							}

							array_size = constant.array_size;

							ConstantNode* expr = alloc_node(Node::NODE_TYPE_CONSTANT);

							expr->datatype = constant.type;

							expr->struct_name = constant.struct_name;

							expr->array_size = constant.array_size;

							expr->array_declarations.push_back(decl);

							constant.initializer = static_cast<ConstantNode*>(expr);
						}
						else {
#ifdef DEBUG_ENABLED
							if (constant.type == DataType::TYPE_BOOL) {
								keyword_completion_context = CF_BOOLEAN;
							}
#endif // DEBUG_ENABLED

							// variable created with assignment! must parse an expression
							Node* expr = _parse_and_reduce_expression(nullptr, constants);
							if (!expr) {
								return ERR_PARSE_ERROR;
							}
#ifdef DEBUG_ENABLED
							if (constant.type == DataType::TYPE_BOOL) {
								keyword_completion_context = CF_GLOBAL_SPACE;
							}
#endif // DEBUG_ENABLED
							if (expr->type == Node::NODE_TYPE_OPERATOR &&
								static_cast<OperatorNode*>(expr)->op == OP_CALL) {
								OperatorNode* op = static_cast<OperatorNode*>(expr);
								for (int i = 1; i < op->arguments.size(); i++) {
									if (!_check_node_constness(op->arguments[i])) {
										_set_error(
											vformat(RTR("Expected constant expression for argument "
														"%d of function call after '='."),
												i - 1));
										return ERR_PARSE_ERROR;
									}
								}
							}

							constant.initializer = expr;

							if (!_compare_datatypes(type, struct_name, 0, expr->get_datatype(),
									expr->get_datatype_name(), expr->get_array_size())) {
								return ERR_PARSE_ERROR;
							}
						}
						tk = _get_token();
					}
					else {
						if (constant.array_size > 0 || unknown_size) {
							_set_error(RTR("Expected array initialization."));
							return ERR_PARSE_ERROR;
						}
						else {
							_set_error(RTR("Expected initialization of constant."));
							return ERR_PARSE_ERROR;
						}
					}

					shader->constants[name] = constant;
					shader->vconstants.push_back(constant);
#ifdef DEBUG_ENABLED
					if (check_warnings && HAS_WARNING(ShaderWarning::UNUSED_CONSTANT_FLAG)) {
						used_constants.insert(name, Usage(tk_line, false));
					}
#endif // DEBUG_ENABLED

					if (tk.type == TK_COMMA) {
						tk = _get_token();
						if (tk.type != TK_IDENTIFIER) {
							_set_error(RTR("Expected an identifier after type."));
							return ERR_PARSE_ERROR;
						}

						name = tk.text;
						if (_find_identifier(nullptr, false, constants, name)) {
							_set_redefinition_error(String(name));
							return ERR_PARSE_ERROR;
						}

						if (has_builtin(p_functions, name)) {
							_set_redefinition_error(String(name));
							return ERR_PARSE_ERROR;
						}

						tk = _get_token();

						if (!fixed_array_size) {
							array_size = 0;
						}
						unknown_size = false;

					}
					else if (tk.type == TK_SEMICOLON) {
						is_const_decl = false;
						break;
					}
					else {
						_set_expected_error(",", ";");
						return ERR_PARSE_ERROR;
					}
				}

				break;
			}

			if (is_constant) {
				_set_error(vformat(
					RTR("'%s' qualifier cannot be used with a function return type."), "const"));
				return ERR_PARSE_ERROR;
			}

			FunctionInfo builtins;
			if (p_functions.has(name)) {
				builtins = p_functions[name];
			}

			if (p_functions.has("global")) { // Adds global variables: 'TIME'
				for (const KeyValue<String, BuiltInInfo>& E : p_functions["global"].first.first) {
					builtins.first.first.insert(E.key, E.value);
				}
			}

			if (p_functions.has("constants")) { // Adds global constants: 'PI', 'TAU', 'E'
				for (const KeyValue<String, BuiltInInfo>& E :
					p_functions["constants"].first.first) {
					builtins.first.first.insert(E.key, E.value);
				}
			}

			for (int i = 0; i < shader->vfunctions.size(); i++) {
				if (!std::get<4>(shader->vfunctions[i]) && std::get<0>(shader->vfunctions[i]) == name) {
					_set_redefinition_error(String(name));
					return ERR_PARSE_ERROR;
				}
			}

			ShaderNode::Function function;

			std::get<4>(function) = !p_functions.has(name);
			std::get<0>(function) = name;
			std::get<1>(function) = name;

			FunctionNode* func_node = alloc_node(Node::NODE_TYPE_FUNCTION);
			std::get<2>(function) = func_node;

			func_node->name = name;
			func_node->rname = name;
			func_node->return_type = type;
			func_node->return_struct_name = struct_name;
			func_node->return_precision = precision;
			func_node->return_array_size = array_size;

			if (p_functions.has(name)) {
				func_node->can_discard = p_functions[name].second.first;
			}
			else {
				func_node->can_discard = is_discard_supported; // Allow use it for custom functions
															   // (in supported shader types).
			}

			if (!function_overload_count.has(name)) {
				function_overload_count.insert(name, 0);
			}
			else {
				function_overload_count[name]++;
			}

			func_node->body = alloc_node(Node::NODE_TYPE_BLOCK);
			func_node->body->parent_function = func_node;

			tk = _get_token();

			while (true) {
				if (tk.type == TK_PARENTHESIS_CLOSE) {
					break;
				}
#ifdef DEBUG_ENABLED
				keyword_completion_context = CF_CONST_KEYWORD | CF_FUNC_DECL_PARAM_SPEC |
											 CF_PRECISION_MODIFIER |
											 CF_FUNC_DECL_PARAM_TYPE; // eg. const in mediump float

				if (_lookup_next(next)) {
					if (next.type == TK_CONST) {
						keyword_completion_context = CF_UNSPECIFIED;
					}
					else if (is_token_arg_qual(next.type)) {
						keyword_completion_context = CF_CONST_KEYWORD;
					}
					else if (is_token_precision(next.type)) {
						keyword_completion_context =
							(CF_CONST_KEYWORD | CF_FUNC_DECL_PARAM_SPEC | CF_FUNC_DECL_PARAM_TYPE);
					}
					else if (is_token_datatype(next.type)) {
						keyword_completion_context =
							(CF_CONST_KEYWORD | CF_FUNC_DECL_PARAM_SPEC | CF_PRECISION_MODIFIER);
					}
				}
#endif // DEBUG_ENABLED

				bool param_is_const = false;
				if (tk.type == TK_CONST) {
					param_is_const = true;
					tk = _get_token();
#ifdef DEBUG_ENABLED
					if (keyword_completion_context & CF_CONST_KEYWORD) {
						keyword_completion_context ^= CF_CONST_KEYWORD;
					}

					if (_lookup_next(next)) {
						if (is_token_arg_qual(next.type)) {
							keyword_completion_context = CF_UNSPECIFIED;
						}
						else if (is_token_precision(next.type)) {
							keyword_completion_context =
								(CF_FUNC_DECL_PARAM_SPEC | CF_FUNC_DECL_PARAM_TYPE);
						}
						else if (is_token_datatype(next.type)) {
							keyword_completion_context =
								(CF_FUNC_DECL_PARAM_SPEC | CF_PRECISION_MODIFIER);
						}
					}
#endif // DEBUG_ENABLED
				}

				ArgumentQualifier param_qualifier = ARGUMENT_QUALIFIER_IN;
				if (is_token_arg_qual(tk.type)) {
					bool error = false;
					switch (tk.type) {
					case TK_ARG_IN: {
						param_qualifier = ARGUMENT_QUALIFIER_IN;
					} break;
					case TK_ARG_OUT: {
						if (param_is_const) {
							_set_error(vformat(RTR("The '%s' qualifier cannot be used within a "
												   "function parameter declared with '%s'."),
								"out", "const"));
							error = true;
						}
						param_qualifier = ARGUMENT_QUALIFIER_OUT;
					} break;
					case TK_ARG_INOUT: {
						if (param_is_const) {
							_set_error(vformat(RTR("The '%s' qualifier cannot be used within a "
												   "function parameter declared with '%s'."),
								"inout", "const"));
							error = true;
						}
						param_qualifier = ARGUMENT_QUALIFIER_INOUT;
					} break;
					default:
						error = true;
						break;
					}
					tk = _get_token();
#ifdef DEBUG_ENABLED
					if (keyword_completion_context & CF_CONST_KEYWORD) {
						keyword_completion_context ^= CF_CONST_KEYWORD;
					}
					if (keyword_completion_context & CF_FUNC_DECL_PARAM_SPEC) {
						keyword_completion_context ^= CF_FUNC_DECL_PARAM_SPEC;
					}

					if (_lookup_next(next)) {
						if (is_token_precision(next.type)) {
							keyword_completion_context = CF_FUNC_DECL_PARAM_TYPE;
						}
						else if (is_token_datatype(next.type)) {
							keyword_completion_context = CF_PRECISION_MODIFIER;
						}
					}
#endif // DEBUG_ENABLED
					if (error) {
						return ERR_PARSE_ERROR;
					}
				}

				DataType param_type;
				String param_name;
				String param_struct_name;
				DataPrecision param_precision = PRECISION_DEFAULT;
				int arg_array_size = 0;

				if (is_token_precision(tk.type)) {
					param_precision = get_token_precision(tk.type);
					tk = _get_token();
#ifdef DEBUG_ENABLED
					if (keyword_completion_context & CF_CONST_KEYWORD) {
						keyword_completion_context ^= CF_CONST_KEYWORD;
					}
					if (keyword_completion_context & CF_FUNC_DECL_PARAM_SPEC) {
						keyword_completion_context ^= CF_FUNC_DECL_PARAM_SPEC;
					}
					if (keyword_completion_context & CF_PRECISION_MODIFIER) {
						keyword_completion_context ^= CF_PRECISION_MODIFIER;
					}

					if (_lookup_next(next)) {
						if (is_token_datatype(next.type)) {
							keyword_completion_context = CF_UNSPECIFIED;
						}
					}
#endif // DEBUG_ENABLED
				}

				is_struct = false;

				if (shader->structs.has(tk.text)) {
					is_struct = true;
					param_struct_name = tk.text;
#ifdef DEBUG_ENABLED
					if (check_warnings && HAS_WARNING(ShaderWarning::UNUSED_STRUCT_FLAG) &&
						used_structs.has(param_struct_name)) {
						used_structs[param_struct_name].second = true;
					}
#endif // DEBUG_ENABLED
				}

				if (!is_struct && !is_token_datatype(tk.type)) {
					_set_error(RTR("Expected a valid data type for argument."));
					return ERR_PARSE_ERROR;
				}

				if (param_qualifier == ARGUMENT_QUALIFIER_OUT ||
					param_qualifier == ARGUMENT_QUALIFIER_INOUT) {
					if (is_sampler_type(get_token_datatype(tk.type))) {
						_set_error(RTR("Opaque types cannot be output parameters."));
						return ERR_PARSE_ERROR;
					}
				}

				if (is_struct) {
					param_type = TYPE_STRUCT;
				}
				else {
					param_type = get_token_datatype(tk.type);
					if (param_type == TYPE_VOID) {
						_set_error(RTR("Void type not allowed as argument."));
						return ERR_PARSE_ERROR;
					}
				}

				if (param_precision != PRECISION_DEFAULT &&
					_validate_precision(param_type, param_precision) != OK) {
					return ERR_PARSE_ERROR;
				}
#ifdef DEBUG_ENABLED
				keyword_completion_context = CF_UNSPECIFIED;
#endif // DEBUG_ENABLED
				tk = _get_token();

				if (tk.type == TK_BRACKET_OPEN) {
					Error error = _parse_array_size(
						nullptr, constants, true, nullptr, &arg_array_size, nullptr);
					if (error != OK) {
						return error;
					}
					tk = _get_token();
				}
				if (tk.type != TK_IDENTIFIER) {
					_set_error(RTR("Expected an identifier for argument name."));
					return ERR_PARSE_ERROR;
				}

				param_name = tk.text;

				if (_find_identifier(func_node->body, false, builtins, param_name,
						(ShaderLanguage::DataType*)nullptr, &itype)) {
					if (itype != IDENTIFIER_FUNCTION) {
						_set_redefinition_error(String(param_name));
						return ERR_PARSE_ERROR;
					}
				}

				if (has_builtin(p_functions, param_name)) {
					_set_redefinition_error(String(param_name));
					return ERR_PARSE_ERROR;
				}

				FunctionNode::Argument arg;
				arg.type = param_type;
				arg.name = param_name;
				arg.struct_name = param_struct_name;
				arg.precision = param_precision;
				arg.qualifier = param_qualifier;
				arg.tex_argument_check = false;
				arg.tex_builtin_check = false;
				arg.tex_argument_filter = FILTER_DEFAULT;
				arg.tex_argument_repeat = REPEAT_DEFAULT;
				arg.is_const = param_is_const;

				tk = _get_token();
				if (tk.type == TK_BRACKET_OPEN) {
					Error error = _parse_array_size(
						nullptr, constants, true, nullptr, &arg_array_size, nullptr);
					if (error != OK) {
						return error;
					}
					tk = _get_token();
				}

				arg.array_size = arg_array_size;
				func_node->func_arguments.push_back(arg);

				if (tk.type == TK_COMMA) {
					tk = _get_token();
					// do none and go on
				}
				else if (tk.type != TK_PARENTHESIS_CLOSE) {
					_set_expected_error(",", ")");
					return ERR_PARSE_ERROR;
				}
			}

			// Searches for function index and check for the exact duplicate in overloads.
			int function_index = 0;
			for (int i = 0; i < shader->vfunctions.size(); i++) {
				if (!std::get<4>(shader->vfunctions[i]) || std::get<1>(shader->vfunctions[i]) != name) {
					continue;
				}

				function_index++;

				if (std::get<2>(shader->vfunctions[i])->func_arguments.size() !=
					func_node->func_arguments.size()) {
					continue;
				}

				bool is_same = true;

				for (int j = 0; j < std::get<2>(shader->vfunctions[i])->func_arguments.size(); j++) {
					FunctionNode::Argument a = func_node->func_arguments[j];
					FunctionNode::Argument b = std::get<2>(shader->vfunctions[i])->func_arguments[j];

					if (a.type == b.type && a.array_size == b.array_size) {
						if (a.type == TYPE_STRUCT) {
							is_same = a.struct_name == b.struct_name;
						}
					}
					else {
						is_same = false;
					}

					if (!is_same) {
						break;
					}
				}

				if (is_same) {
					_set_redefinition_error(String(name));
					return ERR_PARSE_ERROR;
				}
			}

			// Creates a fake name for function overload, which will be replaced by the real name by
			// the compiler.
			String name2 = name;
			if (function_index > 0) {
				name2 = vformat("%s@%s", name, itos(function_index + 1));

				std::get<0>(function) = name2;
				func_node->name = name2;
			}

			shader->functions.insert(name2, function);
			shader->vfunctions.push_back(function);

			CallInfo call_info;
			call_info.name = name2;
			calls_info.insert(name2, call_info);

#ifdef DEBUG_ENABLED
			if (check_warnings && HAS_WARNING(ShaderWarning::UNUSED_FUNCTION_FLAG) &&
				!p_functions.has(name)) {
				used_functions.insert(name2, Usage(tk_line, false));
			}
#endif // DEBUG_ENABLED

			if (p_functions.has(name)) {
				// if one of the core functions, make sure they are of the correct form
				if (func_node->func_arguments.size() > 0) {
					_set_error(vformat(RTR("Function '%s' expects no arguments."), String(name)));
					return ERR_PARSE_ERROR;
				}
				if (func_node->return_type != TYPE_VOID) {
					_set_error(vformat(
						RTR("Function '%s' must be of '%s' return type."), String(name), "void"));
					return ERR_PARSE_ERROR;
				}
			}

			// all good let's parse inside the function!
			tk = _get_token();
			if (tk.type != TK_CURLY_BRACKET_OPEN) {
				_set_error(RTR("Expected a '{' to begin function."));
				return ERR_PARSE_ERROR;
			}

			current_function = name2;

#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_BLOCK;
#endif // DEBUG_ENABLED
			Error err = _parse_block(func_node->body, builtins);
			if (err) {
				return err;
			}
#ifdef DEBUG_ENABLED
			keyword_completion_context = CF_GLOBAL_SPACE;
#endif // DEBUG_ENABLED
			if (func_node->return_type != DataType::TYPE_VOID) {
				BlockNode* block = func_node->body;
				if (_find_last_flow_op_in_block(block, FlowOperation::FLOW_OP_RETURN) != OK) {
					_set_error(
						vformat(RTR("Expected at least one '%s' statement in a non-void function."),
							"return"));
					return ERR_PARSE_ERROR;
				}
			}
			current_function = String();
		}
		}

		tk = _get_token();
	}
	uint32_t varying_index = base_varying_index;
	uint32_t max_varyings = 31;
	max_varyings = RendererUtilities::get_maximum_shader_varyings();

	for (const KeyValue<String, ShaderNode::Varying>& kv : shader->varyings) {
		if (kv.value.stage != ShaderNode::Varying::STAGE_FRAGMENT &&
			(kv.value.type > TYPE_BVEC4 && kv.value.type < TYPE_FLOAT) &&
			kv.value.interpolation != INTERPOLATION_FLAT) {
			_set_tkpos(kv.value.tkpos);
			_set_error(vformat(RTR("Varying with integer data type must be declared with `%s` "
								   "interpolation qualifier."),
				"flat"));
			return ERR_PARSE_ERROR;
		}

		if (varying_index + kv.value.get_size() > max_varyings) {
			_set_tkpos(kv.value.tkpos);
			_set_error(
				vformat(RTR("Too many varyings used in shader (%d used, maximum supported is %d)."),
					varying_index + kv.value.get_size(), max_varyings));
			return ERR_PARSE_ERROR;
		}

		varying_index += kv.value.get_size();
	}
	return OK;
}

bool ShaderLanguage::has_builtin(
	const HashMap<String, ShaderLanguage::FunctionInfo>& p_functions, const String& p_name,
	bool p_check_global_funcs)
{
	if (p_check_global_funcs && global_func_set.has(p_name)) {
		return true;
	}

	for (const KeyValue<String, ShaderLanguage::FunctionInfo>& E : p_functions) {
		if (E.value.first.first.has(p_name)) {
			return true;
		}
	}

	return false;
}

Error ShaderLanguage::_find_last_flow_op_in_op(ControlFlowNode* p_flow, FlowOperation p_op)
{
	bool found = false;

	for (int i = p_flow->blocks.size() - 1; i >= 0; i--) {
		if (p_flow->blocks[i]->type == Node::NODE_TYPE_BLOCK) {
			BlockNode* last_block = static_cast<BlockNode*>(p_flow->blocks[i]);
			if (_find_last_flow_op_in_block(last_block, p_op) == OK) {
				found = true;
				break;
			}
		}
	}
	if (found) {
		return OK;
	}
	return FAILED;
}

Error ShaderLanguage::_find_last_flow_op_in_block(BlockNode* p_block, FlowOperation p_op)
{
	bool found = false;

	for (List<ShaderLanguage::Node*>::Element* E = p_block->statements.back(); E; E = E->prev()) {
		if (E->get()->type == Node::NODE_TYPE_CONTROL_FLOW) {
			ControlFlowNode* flow = static_cast<ControlFlowNode*>(E->get());
			if (flow->flow_op == p_op) {
				found = true;
				break;
			}
			else {
				if (_find_last_flow_op_in_op(flow, p_op) == OK) {
					found = true;
					break;
				}
			}
		}
		else if (E->get()->type == Node::NODE_TYPE_BLOCK) {
			BlockNode* block = static_cast<BlockNode*>(E->get());
			if (_find_last_flow_op_in_block(block, p_op) == OK) {
				found = true;
				break;
			}
		}
	}

	if (found) {
		return OK;
	}
	return FAILED;
}

Error ShaderLanguage::_parse_shader_mode(
	bool p_is_stencil, const Vector<ModeInfo>& p_modes, HashMap<String, String>& r_defined_modes)
{
	String mode;
	_get_completable_identifier(
		nullptr, p_is_stencil ? COMPLETION_STENCIL_MODE : COMPLETION_RENDER_MODE, mode);

	if (mode == String()) {
		if (p_is_stencil) {
			_set_error(RTR("Expected an identifier for stencil mode."));
		}
		else {
			_set_error(RTR("Expected an identifier for render mode."));
		}
		return ERR_PARSE_ERROR;
	}

	const String smode = String(mode);

	Vector<String>& current_modes = p_is_stencil ? shader->stencil_modes : shader->render_modes;

	if (current_modes.has(mode)) {
		if (p_is_stencil) {
			_set_error(vformat(RTR("Duplicated stencil mode: '%s'."), smode));
		}
		else {
			_set_error(vformat(RTR("Duplicated render mode: '%s'."), smode));
		}
		return ERR_PARSE_ERROR;
	}

	bool found = false;

	if (is_shader_inc) {
		for (int i = 0; i < RSE::SHADER_MAX; i++) {
			const Vector<ModeInfo> modes =
				p_is_stencil ? ShaderTypes::get_stencil_modes(RSE::ShaderMode(i))
							 : ShaderTypes::get_modes(RSE::ShaderMode(i));

			for (const ModeInfo& info : modes) {
				const String name = String(info.first);

				if (smode.begins_with(name)) {
					if (!info.second.is_empty()) {
						if (info.second.has(smode.substr(name.length() + 1))) {
							found = true;

							if (r_defined_modes.has(name)) {
								if (p_is_stencil) {
									_set_error(
										vformat(RTR("Redefinition of stencil mode: '%s'. The '%s' "
													"mode has already been set to '%s'."),
											smode, name, r_defined_modes[name]));
								}
								else {
									_set_error(
										vformat(RTR("Redefinition of render mode: '%s'. The '%s' "
													"mode has already been set to '%s'."),
											smode, name, r_defined_modes[name]));
								}
								return ERR_PARSE_ERROR;
							}
							r_defined_modes.insert(name, smode);
							break;
						}
					}
					else {
						found = true;
						break;
					}
				}
			}
		}
	}
	else {
		for (const ModeInfo& info : p_modes) {
			const String name = String(info.first);

			if (smode.begins_with(name)) {
				if (!info.second.is_empty()) {
					if (info.second.has(smode.substr(name.length() + 1))) {
						found = true;

						if (r_defined_modes.has(name)) {
							if (p_is_stencil) {
								_set_error(vformat(RTR("Redefinition of stencil mode: '%s'. The "
													   "'%s' mode has already been set to '%s'."),
									smode, name, r_defined_modes[name]));
							}
							else {
								_set_error(vformat(RTR("Redefinition of render mode: '%s'. The "
													   "'%s' mode has already been set to '%s'."),
									smode, name, r_defined_modes[name]));
							}
							return ERR_PARSE_ERROR;
						}
						r_defined_modes.insert(name, smode);
						break;
					}
				}
				else {
					found = true;
					break;
				}
			}
		}
	}

	if (!found) {
		if (p_is_stencil) {
			_set_error(vformat(RTR("Invalid stencil mode: '%s'."), smode));
		}
		else {
			_set_error(vformat(RTR("Invalid render mode: '%s'."), smode));
		}
		return ERR_PARSE_ERROR;
	}

	if (p_is_stencil) {
		shader->stencil_modes.push_back(mode);
	}
	else {
		shader->render_modes.push_back(mode);
	}

	return OK;
}

// skips over whitespace and /* */ and // comments
static int _get_first_ident_pos(const String& p_code)
{
	int idx = 0;

#define GETCHAR(m_idx) (((idx + m_idx) < p_code.length()) ? p_code[idx + m_idx] : char32_t(0))

	while (true) {
		if (GETCHAR(0) == '/' && GETCHAR(1) == '/') {
			idx += 2;
			while (true) {
				if (GETCHAR(0) == 0) {
					return 0;
				}
				if (GETCHAR(0) == '\n') {
					idx++;
					break; // loop
				}
				idx++;
			}
		}
		else if (GETCHAR(0) == '/' && GETCHAR(1) == '*') {
			idx += 2;
			while (true) {
				if (GETCHAR(0) == 0) {
					return 0;
				}
				if (GETCHAR(0) == '*' && GETCHAR(1) == '/') {
					idx += 2;
					break; // loop
				}
				idx++;
			}
		}
		else {
			switch (GETCHAR(0)) {
			case ' ':
			case '\t':
			case '\r':
			case '\n': {
				idx++;
			} break; // switch
			default:
				return idx;
			}
		}
	}

#undef GETCHAR
}

String ShaderLanguage::get_shader_type(const String& p_code)
{
	bool reading_type = false;

	String cur_identifier;

	for (int i = _get_first_ident_pos(p_code); i < p_code.length(); i++) {
		if (p_code[i] == ';') {
			break;

		}
		else if (p_code[i] <= 32) {
			if (!cur_identifier.is_empty()) {
				if (!reading_type) {
					if (cur_identifier != "shader_type") {
						return String();
					}

					reading_type = true;
					cur_identifier = String();
				}
				else {
					return cur_identifier;
				}
			}
		}
		else {
			cur_identifier += String::chr(p_code[i]);
		}
	}

	if (reading_type) {
		return cur_identifier;
	}

	return String();
}

bool ShaderLanguage::is_builtin_func_out_parameter(const String& p_name, int p_param)
{
	int i = 0;
	while (builtin_func_out_args[i].first) {
		if (p_name == builtin_func_out_args[i].first) {
			for (int j = 0; j < BUILTIN_FUNC_OUT_MAX_ARGS; j++) {
				int arg = builtin_func_out_args[i].second[j];
				if (arg == p_param) {
					return true;
				}
				if (arg < 0) {
					return false;
				}
			}
		}
		i++;
	}
	return false;
}

#ifdef DEBUG_ENABLED
List<ShaderWarning>::Element* ShaderLanguage::get_warnings_ptr() { return warnings.front(); }

void ShaderLanguage::enable_warning_checking(bool p_enabled) { check_warnings = p_enabled; }

bool ShaderLanguage::is_warning_checking_enabled() const { return check_warnings; }

void ShaderLanguage::set_warning_flags(uint32_t p_flags) { warning_flags = p_flags; }

uint32_t ShaderLanguage::get_warning_flags() const { return warning_flags; }
#endif // DEBUG_ENABLED

Error ShaderLanguage::compile(const String& p_code, const ShaderCompileInfo& p_info)
{
	clear();
	is_shader_inc = std::get<6>(p_info);

	code = p_code;
	global_shader_uniform_get_type_func = std::get<5>(p_info);

	varying_function_names = std::get<3>(p_info);
	base_varying_index = std::get<7>(p_info);

	nodes = nullptr;

	shader = alloc_node<ShaderNode>();
	Error err = _parse_shader(
		std::get<0>(p_info), std::get<1>(p_info), std::get<2>(p_info), std::get<4>(p_info));

#ifdef DEBUG_ENABLED
	if (check_warnings) {
		_check_warning_accums();
	}
#endif // DEBUG_ENABLED

	if (err != OK) {
		return err;
	}
	return OK;
}

String ShaderLanguage::get_error_text() { return error_str; }

Vector<ShaderLanguage::FilePosition> ShaderLanguage::get_include_positions()
{
	return include_positions;
}

int ShaderLanguage::get_error_line() { return error_line; }

ShaderLanguage::ShaderNode* ShaderLanguage::get_shader() { return shader; }

ShaderLanguage::ShaderLanguage()
{
	nodes = nullptr;
	completion_class = TAG_GLOBAL;

	if (instance_counter.get() == 0) {
		int idx = 0;
		while (builtin_func_defs[idx].name) {
			if (builtin_func_defs[idx].tag == SubClassTag::TAG_GLOBAL) {
				global_func_set.insert(builtin_func_defs[idx].name);
			}
			idx++;
		}
	}
	instance_counter.increment();

#ifdef DEBUG_ENABLED
	warnings_check_map.insert(ShaderWarning::UNUSED_CONSTANT, &used_constants);
	warnings_check_map.insert(ShaderWarning::UNUSED_FUNCTION, &used_functions);
	warnings_check_map.insert(ShaderWarning::UNUSED_STRUCT, &used_structs);
	warnings_check_map.insert(ShaderWarning::UNUSED_UNIFORM, &used_uniforms);
	warnings_check_map.insert(ShaderWarning::UNUSED_VARYING, &used_varyings);

	warnings_check_map2.insert(ShaderWarning::UNUSED_LOCAL_VARIABLE, &used_local_vars);
#endif // DEBUG_ENABLED
}

ShaderLanguage::~ShaderLanguage()
{
	clear();
	instance_counter.decrement();
	if (instance_counter.get() == 0) {
		global_func_set.clear();
	}
}

void ShaderLanguage::_check_warning_accums() {}

void ShaderLanguage::finish() { global_func_set.clear(); }


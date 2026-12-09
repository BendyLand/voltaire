/**************************************************************************/
/*  rendering_rd_textures_meshes.cpp                                      */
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
#include "servers/display/display_server.h"

#ifdef DEV_ENABLED
#include "servers/display/display_server.h"
#endif
#include "servers/display/display_server.h"

#define SL ShaderLanguage

static String _mktab(int p_level) { return String("\t").repeat(p_level); }

static String _typestr(SL::DataType p_type)
{
	String type = ShaderLanguage::get_datatype_name(p_type);
	if (!Renderer::is_low_end() && ShaderLanguage::is_sampler_type(p_type)) {
		type = type.replace(
			"sampler", "texture"); // we use textures instead of samplers in Vulkan GLSL
	}
	return type;
}

static int _get_datatype_alignment(SL::DataType p_type)
{
	switch (p_type) {
	case SL::TYPE_VOID:
		return 0;
	case SL::TYPE_BOOL:
		return 4;
	case SL::TYPE_BVEC2:
		return 8;
	case SL::TYPE_BVEC3:
		return 16;
	case SL::TYPE_BVEC4:
		return 16;
	case SL::TYPE_INT:
		return 4;
	case SL::TYPE_IVEC2:
		return 8;
	case SL::TYPE_IVEC3:
		return 16;
	case SL::TYPE_IVEC4:
		return 16;
	case SL::TYPE_UINT:
		return 4;
	case SL::TYPE_UVEC2:
		return 8;
	case SL::TYPE_UVEC3:
		return 16;
	case SL::TYPE_UVEC4:
		return 16;
	case SL::TYPE_FLOAT:
		return 4;
	case SL::TYPE_VEC2:
		return 8;
	case SL::TYPE_VEC3:
		return 16;
	case SL::TYPE_VEC4:
		return 16;
	case SL::TYPE_MAT2:
		return 16;
	case SL::TYPE_MAT3:
		return 16;
	case SL::TYPE_MAT4:
		return 16;
	case SL::TYPE_SAMPLER2D:
		return 16;
	case SL::TYPE_ISAMPLER2D:
		return 16;
	case SL::TYPE_USAMPLER2D:
		return 16;
	case SL::TYPE_SAMPLER2DARRAY:
		return 16;
	case SL::TYPE_ISAMPLER2DARRAY:
		return 16;
	case SL::TYPE_USAMPLER2DARRAY:
		return 16;
	case SL::TYPE_SAMPLER3D:
		return 16;
	case SL::TYPE_ISAMPLER3D:
		return 16;
	case SL::TYPE_USAMPLER3D:
		return 16;
	case SL::TYPE_SAMPLERCUBE:
		return 16;
	case SL::TYPE_SAMPLERCUBEARRAY:
		return 16;
	case SL::TYPE_SAMPLEREXT:
		return 16;
	case SL::TYPE_STRUCT:
		return 0;
	case SL::TYPE_MAX: {
		ERR_FAIL_V(0);
	}
	}

	ERR_FAIL_V(0);
}

static String _interpstr(SL::DataInterpolation p_interp)
{
	switch (p_interp) {
	case SL::INTERPOLATION_FLAT:
		return "flat ";
	case SL::INTERPOLATION_SMOOTH:
		return "";
	case SL::INTERPOLATION_DEFAULT:
		return "";
	}
	return "";
}

static String _prestr(SL::DataPrecision p_pres, bool p_force_highp = false)
{
	switch (p_pres) {
	case SL::PRECISION_LOWP:
		return "lowp ";
	case SL::PRECISION_MEDIUMP:
		return "mediump ";
	case SL::PRECISION_HIGHP:
		return "highp ";
	case SL::PRECISION_DEFAULT:
		return p_force_highp ? "highp " : "";
	}
	return "";
}

static String _constr(bool p_is_const)
{
	if (p_is_const) {
		return "const ";
	}
	return "";
}

static String _qualstr(SL::ArgumentQualifier p_qual)
{
	switch (p_qual) {
	case SL::ARGUMENT_QUALIFIER_IN:
		return "";
	case SL::ARGUMENT_QUALIFIER_OUT:
		return "out ";
	case SL::ARGUMENT_QUALIFIER_INOUT:
		return "inout ";
	}
	return "";
}

static String _opstr(SL::Operator p_op) { return SL::get_operator_text(p_op); }

static String _mkid(const String& p_id)
{
	String id = "m_" + p_id.replace("__", "_dus_");
	return id.replace("__", "_dus_"); // doubleunderscore is reserved in glsl
}

static String f2sp0(float p_float)
{
	String num = rtos(p_float);
	if (!num.contains_char('.') && !num.contains_char('e')) {
		num += ".0";
	}
	return num;
}

static String get_constant_text(SL::DataType p_type, const Vector<SL::Scalar>& p_values)
{
	switch (p_type) {
	case SL::TYPE_BOOL:
		return p_values[0].boolean ? "true" : "false";
	case SL::TYPE_BVEC2:
	case SL::TYPE_BVEC3:
	case SL::TYPE_BVEC4: {
		String text = "bvec" + itos(p_type - SL::TYPE_BOOL + 1) + "(";
		for (int i = 0; i < p_values.size(); i++) {
			if (i > 0) {
				text += ",";
			}

			text += p_values[i].boolean ? "true" : "false";
		}
		text += ")";
		return text;
	}

	case SL::TYPE_INT:
		return itos(p_values[0].sint);
	case SL::TYPE_IVEC2:
	case SL::TYPE_IVEC3:
	case SL::TYPE_IVEC4: {
		String text = "ivec" + itos(p_type - SL::TYPE_INT + 1) + "(";
		for (int i = 0; i < p_values.size(); i++) {
			if (i > 0) {
				text += ",";
			}

			text += itos(p_values[i].sint);
		}
		text += ")";
		return text;

	} break;
	case SL::TYPE_UINT:
		return itos(p_values[0].uint) + "u";
	case SL::TYPE_UVEC2:
	case SL::TYPE_UVEC3:
	case SL::TYPE_UVEC4: {
		String text = "uvec" + itos(p_type - SL::TYPE_UINT + 1) + "(";
		for (int i = 0; i < p_values.size(); i++) {
			if (i > 0) {
				text += ",";
			}

			text += itos(p_values[i].uint) + "u";
		}
		text += ")";
		return text;
	} break;
	case SL::TYPE_FLOAT:
		return f2sp0(p_values[0].real);
	case SL::TYPE_VEC2:
	case SL::TYPE_VEC3:
	case SL::TYPE_VEC4: {
		String text = "vec" + itos(p_type - SL::TYPE_FLOAT + 1) + "(";
		for (int i = 0; i < p_values.size(); i++) {
			if (i > 0) {
				text += ",";
			}

			text += f2sp0(p_values[i].real);
		}
		text += ")";
		return text;

	} break;
	case SL::TYPE_MAT2:
	case SL::TYPE_MAT3:
	case SL::TYPE_MAT4: {
		String text = "mat" + itos(p_type - SL::TYPE_MAT2 + 2) + "(";
		for (int i = 0; i < p_values.size(); i++) {
			if (i > 0) {
				text += ",";
			}

			text += f2sp0(p_values[i].real);
		}
		text += ")";
		return text;

	} break;
	default:
		ERR_FAIL_V(String());
	}
}

String ShaderCompiler::_get_sampler_name(
	ShaderLanguage::TextureFilter p_filter, ShaderLanguage::TextureRepeat p_repeat)
{
	if (p_filter == ShaderLanguage::FILTER_DEFAULT) {
		ERR_FAIL_COND_V(std::get<4>(actions) == ShaderLanguage::FILTER_DEFAULT, String());
		p_filter = std::get<4>(actions);
	}
	if (p_repeat == ShaderLanguage::REPEAT_DEFAULT) {
		ERR_FAIL_COND_V(std::get<5>(actions) == ShaderLanguage::REPEAT_DEFAULT, String());
		p_repeat = std::get<5>(actions);
	}
	constexpr const char* name_mapping[] = {"SAMPLER_NEAREST_CLAMP", "SAMPLER_LINEAR_CLAMP",
		"SAMPLER_NEAREST_WITH_MIPMAPS_CLAMP", "SAMPLER_LINEAR_WITH_MIPMAPS_CLAMP",
		"SAMPLER_NEAREST_WITH_MIPMAPS_ANISOTROPIC_CLAMP",
		"SAMPLER_LINEAR_WITH_MIPMAPS_ANISOTROPIC_CLAMP", "SAMPLER_NEAREST_REPEAT",
		"SAMPLER_LINEAR_REPEAT", "SAMPLER_NEAREST_WITH_MIPMAPS_REPEAT",
		"SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT", "SAMPLER_NEAREST_WITH_MIPMAPS_ANISOTROPIC_REPEAT",
		"SAMPLER_LINEAR_WITH_MIPMAPS_ANISOTROPIC_REPEAT"};
	return String(name_mapping[p_filter + (p_repeat == ShaderLanguage::REPEAT_ENABLE
												  ? ShaderLanguage::FILTER_DEFAULT
												  : 0)]);
}

void ShaderCompiler::_dump_function_deps(const SL::ShaderNode* p_node, const String& p_for_func,
	const HashMap<String, String>& p_func_code, String& r_to_add, HashSet<String>& added)
{
	int fidx = -1;

	for (int i = 0; i < p_node->vfunctions.size(); i++) {
		if (std::get<0>(p_node->vfunctions[i]) == p_for_func) {
			fidx = i;
			break;
		}
	}

	ERR_FAIL_COND(fidx == -1);

	Vector<String> uses_functions;

	for (const String& E : std::get<3>(p_node->vfunctions[fidx])) {
		uses_functions.push_back(E);
	}
	uses_functions.sort(); // ensure order is deterministic so the
														   // same shader is always produced

	for (int k = 0; k < uses_functions.size(); k++) {
		if (added.has(uses_functions[k])) {
			continue; // was added already
		}

		_dump_function_deps(p_node, uses_functions[k], p_func_code, r_to_add, added);

		SL::FunctionNode* fnode = nullptr;

		for (int i = 0; i < p_node->vfunctions.size(); i++) {
			if (std::get<0>(p_node->vfunctions[i]) == uses_functions[k]) {
				fnode = std::get<2>(p_node->vfunctions[i]);
				break;
			}
		}

		ERR_FAIL_NULL(fnode);

		r_to_add += "\n";

		String header;
		if (fnode->return_type == SL::TYPE_STRUCT) {
			header = _mkid(fnode->return_struct_name);
		}
		else {
			header = _typestr(fnode->return_type);
		}

		if (fnode->return_array_size > 0) {
			header += "[";
			header += itos(fnode->return_array_size);
			header += "]";
		}

		header += " ";
		header += _mkid(fnode->rname);
		header += "(";

		for (int i = 0; i < fnode->func_arguments.size(); i++) {
			if (i > 0) {
				header += ", ";
			}
			header += _constr(fnode->func_arguments[i].is_const);
			if (fnode->func_arguments[i].type == SL::TYPE_STRUCT) {
				header += _qualstr(fnode->func_arguments[i].qualifier) +
						  _mkid(fnode->func_arguments[i].struct_name) + " " +
						  _mkid(fnode->func_arguments[i].name);
			}
			else {
				header += _qualstr(fnode->func_arguments[i].qualifier) +
						  _prestr(fnode->func_arguments[i].precision) +
						  _typestr(fnode->func_arguments[i].type) + " " +
						  _mkid(fnode->func_arguments[i].name);
			}
			if (fnode->func_arguments[i].array_size > 0) {
				header += "[";
				header += itos(fnode->func_arguments[i].array_size);
				header += "]";
			}
		}

		header += ")\n";
		r_to_add += header;
		r_to_add += p_func_code[uses_functions[k]];

		added.insert(uses_functions[k]);
	}
}

static String _get_global_shader_uniform_from_type_and_index(
	const String& p_buffer, const String& p_index, ShaderLanguage::DataType p_type)
{
	switch (p_type) {
	case ShaderLanguage::TYPE_BOOL: {
		return "bool(floatBitsToUint(" + p_buffer + "[" + p_index + "].x))";
	}
	case ShaderLanguage::TYPE_BVEC2: {
		return "bvec2(floatBitsToUint(" + p_buffer + "[" + p_index + "].xy))";
	}
	case ShaderLanguage::TYPE_BVEC3: {
		return "bvec3(floatBitsToUint(" + p_buffer + "[" + p_index + "].xyz))";
	}
	case ShaderLanguage::TYPE_BVEC4: {
		return "bvec4(floatBitsToUint(" + p_buffer + "[" + p_index + "].xyzw))";
	}
	case ShaderLanguage::TYPE_INT: {
		return "floatBitsToInt(" + p_buffer + "[" + p_index + "].x)";
	}
	case ShaderLanguage::TYPE_IVEC2: {
		return "floatBitsToInt(" + p_buffer + "[" + p_index + "].xy)";
	}
	case ShaderLanguage::TYPE_IVEC3: {
		return "floatBitsToInt(" + p_buffer + "[" + p_index + "].xyz)";
	}
	case ShaderLanguage::TYPE_IVEC4: {
		return "floatBitsToInt(" + p_buffer + "[" + p_index + "].xyzw)";
	}
	case ShaderLanguage::TYPE_UINT: {
		return "floatBitsToUint(" + p_buffer + "[" + p_index + "].x)";
	}
	case ShaderLanguage::TYPE_UVEC2: {
		return "floatBitsToUint(" + p_buffer + "[" + p_index + "].xy)";
	}
	case ShaderLanguage::TYPE_UVEC3: {
		return "floatBitsToUint(" + p_buffer + "[" + p_index + "].xyz)";
	}
	case ShaderLanguage::TYPE_UVEC4: {
		return "floatBitsToUint(" + p_buffer + "[" + p_index + "].xyzw)";
	}
	case ShaderLanguage::TYPE_FLOAT: {
		return "(" + p_buffer + "[" + p_index + "].x)";
	}
	case ShaderLanguage::TYPE_VEC2: {
		return "(" + p_buffer + "[" + p_index + "].xy)";
	}
	case ShaderLanguage::TYPE_VEC3: {
		return "(" + p_buffer + "[" + p_index + "].xyz)";
	}
	case ShaderLanguage::TYPE_VEC4: {
		return "(" + p_buffer + "[" + p_index + "].xyzw)";
	}
	case ShaderLanguage::TYPE_MAT2: {
		return "mat2(" + p_buffer + "[" + p_index + "].xy," + p_buffer + "[" + p_index + "+1u].xy)";
	}
	case ShaderLanguage::TYPE_MAT3: {
		return "mat3(" + p_buffer + "[" + p_index + "].xyz," + p_buffer + "[" + p_index +
			   "+1u].xyz," + p_buffer + "[" + p_index + "+2u].xyz)";
	}
	case ShaderLanguage::TYPE_MAT4: {
		return "mat4(" + p_buffer + "[" + p_index + "].xyzw," + p_buffer + "[" + p_index +
			   "+1u].xyzw," + p_buffer + "[" + p_index + "+2u].xyzw," + p_buffer + "[" + p_index +
			   "+3u].xyzw)";
	}
	default: {
		ERR_FAIL_V("void");
	}
	}
}

String ShaderCompiler::_dump_node_code(const SL::Node* p_node, int p_level,
	GeneratedCode& r_gen_code, IdentifierActions& p_actions,
	const DefaultIdentifierActions& p_default_actions, bool p_assigning, bool p_use_scope)
{
	String code;

	switch (p_node->type) {
	case SL::Node::NODE_TYPE_SHADER: {
		SL::ShaderNode* pnode = (SL::ShaderNode*)p_node;

		// Render modes.

		for (int i = 0; i < pnode->render_modes.size(); i++) {
			if (std::get<1>(p_default_actions).has(pnode->render_modes[i]) &&
				!used_rmode_defines.has(pnode->render_modes[i])) {
				std::get<0>(r_gen_code).push_back(
					std::get<1>(p_default_actions)[pnode->render_modes[i]]);
				used_rmode_defines.insert(pnode->render_modes[i]);
			}

			if (std::get<2>(p_actions).has(pnode->render_modes[i])) {
				*std::get<2>(p_actions)[pnode->render_modes[i]] = true;
			}

			if (std::get<1>(p_actions).has(pnode->render_modes[i])) {
				Pair<int*, int>& p = std::get<1>(p_actions)[pnode->render_modes[i]];
				*p.first = p.second;
			}
		}

		// Stencil modes.

		for (int i = 0; i < pnode->stencil_modes.size(); i++) {
			if (std::get<5>(p_actions).has(pnode->stencil_modes[i])) {
				Pair<int*, int>& p = std::get<5>(p_actions)[pnode->stencil_modes[i]];
				*p.first = p.second;
			}
		}

		// Stencil reference value.

		if (std::get<6>(p_actions) && pnode->stencil_reference != -1) {
			*std::get<6>(p_actions) = pnode->stencil_reference;
		}

		// structs

		for (int i = 0; i < pnode->vstructs.size(); i++) {
			SL::StructNode* st = pnode->vstructs[i].second;
			String struct_code;

			struct_code += "struct ";
			struct_code += _mkid(pnode->vstructs[i].first);
			struct_code += " ";
			struct_code += "{\n";
			for (SL::MemberNode* m : st->members) {
				if (m->datatype == SL::TYPE_STRUCT) {
					struct_code += _mkid(m->struct_name);
				}
				else {
					struct_code += _prestr(m->precision);
					struct_code += _typestr(m->datatype);
				}
				struct_code += " ";
				struct_code += _mkid(m->name);
				if (m->array_size > 0) {
					struct_code += "[";
					struct_code += itos(m->array_size);
					struct_code += "]";
				}
				struct_code += ";\n";
			}
			struct_code += "}";
			struct_code += ";\n";

			for (int j = 0; j < STAGE_MAX; j++) {
				std::get<5>(r_gen_code)[j] += struct_code;
			}
		}

		int max_texture_uniforms = 0;
		int max_uniforms = 0;

		for (const KeyValue<String, SL::ShaderNode::Uniform>& E : pnode->uniforms) {
			if (SL::is_sampler_type(E.value.type)) {
				if (E.value.hint == SL::ShaderNode::Uniform::HINT_SCREEN_TEXTURE ||
					E.value.hint == SL::ShaderNode::Uniform::HINT_NORMAL_ROUGHNESS_TEXTURE ||
					E.value.hint == SL::ShaderNode::Uniform::HINT_DEPTH_TEXTURE ||
					E.value.hint == SL::ShaderNode::Uniform::HINT_BLIT_SOURCE0 ||
					E.value.hint == SL::ShaderNode::Uniform::HINT_BLIT_SOURCE1 ||
					E.value.hint == SL::ShaderNode::Uniform::HINT_BLIT_SOURCE2 ||
					E.value.hint == SL::ShaderNode::Uniform::HINT_BLIT_SOURCE3) {
					continue; // Don't create uniforms in the generated code for these.
				}
				max_texture_uniforms++;
			}
			else {
				if (E.value.scope == SL::ShaderNode::Uniform::SCOPE_INSTANCE) {
					continue; // Instances are indexed directly, don't need index uniforms.
				}

				max_uniforms++;
			}
		}

		std::get<1>(r_gen_code).resize(max_texture_uniforms);

		Vector<int> uniform_sizes;
		Vector<int> uniform_alignments;
		Vector<String> uniform_defines;
		uniform_sizes.resize(max_uniforms);
		uniform_alignments.resize(max_uniforms);
		uniform_defines.resize(max_uniforms);
		bool uses_uniforms = false;

		Vector<String> uniform_names;

		for (const KeyValue<String, SL::ShaderNode::Uniform>& E : pnode->uniforms) {
			uniform_names.push_back(E.key);
		}

		uniform_names.sort(); // ensure order is deterministic so
															  // the same shader is always produced

		for (int k = 0; k < uniform_names.size(); k++) {
			const String& uniform_name = uniform_names[k];
			const SL::ShaderNode::Uniform& uniform = pnode->uniforms[uniform_name];

			String ucode;

			if (uniform.scope == SL::ShaderNode::Uniform::SCOPE_INSTANCE) {
				// insert, but don't generate any code.
				std::get<7>(p_actions)->insert(uniform_name, uniform);
				continue; // Instances are indexed directly, don't need index uniforms.
			}

			if (uniform.hint == SL::ShaderNode::Uniform::HINT_SCREEN_TEXTURE ||
				uniform.hint == SL::ShaderNode::Uniform::HINT_NORMAL_ROUGHNESS_TEXTURE ||
				uniform.hint == SL::ShaderNode::Uniform::HINT_DEPTH_TEXTURE ||
				uniform.hint == SL::ShaderNode::Uniform::HINT_BLIT_SOURCE0 ||
				uniform.hint == SL::ShaderNode::Uniform::HINT_BLIT_SOURCE1 ||
				uniform.hint == SL::ShaderNode::Uniform::HINT_BLIT_SOURCE2 ||
				uniform.hint == SL::ShaderNode::Uniform::HINT_BLIT_SOURCE3) {
				continue; // Don't create uniforms in the generated code for these.
			}

			if (SL::is_sampler_type(uniform.type)) {
				// Texture layouts are different for OpenGL GLSL and Vulkan GLSL
				if (!Renderer::is_low_end()) {
					ucode = "layout(set = " + itos(std::get<7>(actions)) + ", binding = " +
							itos(std::get<6>(actions) + uniform.texture_binding) +
							") ";
				}
				ucode += "uniform ";
			}

			bool is_buffer_global = !SL::is_sampler_type(uniform.type) &&
									uniform.scope == SL::ShaderNode::Uniform::SCOPE_GLOBAL;

			if (is_buffer_global) {
				// this is an integer to index the global table
				ucode += _typestr(ShaderLanguage::TYPE_UINT);
			}
			else {
				ucode += _prestr(uniform.precision, ShaderLanguage::is_float_type(uniform.type));
				ucode += _typestr(uniform.type);
			}

			ucode += " " + _mkid(uniform_name);
			if (uniform.array_size > 0) {
				ucode += "[";
				ucode += itos(uniform.array_size);
				ucode += "]";
			}
			ucode += ";\n";
			if (SL::is_sampler_type(uniform.type)) {
				for (int j = 0; j < STAGE_MAX; j++) {
					std::get<5>(r_gen_code)[j] += ucode;
				}

				GeneratedCodeTexture texture;
				std::get<0>(texture) = uniform_name;
				std::get<2>(texture) = uniform.hint;
				std::get<1>(texture) = uniform.type;
				std::get<3>(texture) = uniform.use_color;
				std::get<4>(texture) = uniform.filter;
				std::get<5>(texture) = uniform.repeat;
				std::get<6>(texture) = uniform.scope == ShaderLanguage::ShaderNode::Uniform::SCOPE_GLOBAL;
				std::get<7>(texture) = uniform.array_size;
				if (std::get<6>(texture)) {
					std::get<7>(r_gen_code) = true;
				}

				std::get<1>(r_gen_code).write[uniform.texture_order] = texture;
			}
			else {
				if (!uses_uniforms) {
					uses_uniforms = true;
				}
				uniform_defines.write[uniform.order] = ucode;
				if (is_buffer_global) {
					// globals are indices into the global table
					uniform_sizes.write[uniform.order] =
						ShaderLanguage::get_datatype_size(ShaderLanguage::TYPE_UINT);
					uniform_alignments.write[uniform.order] =
						_get_datatype_alignment(ShaderLanguage::TYPE_UINT);
				}
				else {
					// The following code enforces a 16-byte alignment of uniform arrays.
					if (uniform.array_size > 0) {
						int size =
							ShaderLanguage::get_datatype_size(uniform.type) * uniform.array_size;
						int m = (16 * uniform.array_size);
						if ((size % m) != 0) {
							size += m - (size % m);
						}
						uniform_sizes.write[uniform.order] = size;
						uniform_alignments.write[uniform.order] = 16;
					}
					else {
						uniform_sizes.write[uniform.order] =
							ShaderLanguage::get_datatype_size(uniform.type);
						uniform_alignments.write[uniform.order] =
							_get_datatype_alignment(uniform.type);
					}
				}
			}

			std::get<7>(p_actions)->insert(uniform_name, uniform);
		}

		for (int i = 0; i < max_uniforms; i++) {
			std::get<4>(r_gen_code) += uniform_defines[i];
		}

		// add up
		int offset = 0;
		for (int i = 0; i < uniform_sizes.size(); i++) {
			int align = offset % uniform_alignments[i];

			if (align != 0) {
				offset += uniform_alignments[i] - align;
			}

			std::get<2>(r_gen_code).push_back(offset);

			offset += uniform_sizes[i];
		}

		std::get<3>(r_gen_code) = offset;

		if (std::get<3>(r_gen_code) % 16 != 0) { // UBO sizes must be multiples of 16
			std::get<3>(r_gen_code) += 16 - (std::get<3>(r_gen_code) % 16);
		}

		uint32_t index = std::get<11>(p_default_actions);

		List<Pair<String, SL::ShaderNode::Varying>> var_frag_to_light;

		Vector<String> varying_names;

		for (const KeyValue<String, SL::ShaderNode::Varying>& E : pnode->varyings) {
			varying_names.push_back(E.key);
		}

		varying_names.sort(); // ensure order is deterministic so
															  // the same shader is always produced

		for (int k = 0; k < varying_names.size(); k++) {
			const String& varying_name = varying_names[k];
			const SL::ShaderNode::Varying& varying = pnode->varyings[varying_name];

			if (varying.stage == SL::ShaderNode::Varying::STAGE_FRAGMENT) {
				var_frag_to_light.push_back(
					Pair<String, SL::ShaderNode::Varying>(varying_name, varying));
				fragment_varyings.insert(varying_name);
				continue;
			}
			if (varying.type < SL::TYPE_INT) {
				continue; // Ignore boolean types to prevent crashing (if varying is just declared).
			}

			String vcode;
			String interp_mode = _interpstr(varying.interpolation);
			vcode += _prestr(varying.precision, ShaderLanguage::is_float_type(varying.type));
			vcode += _typestr(varying.type);
			vcode += " " + _mkid(varying_name);
			uint32_t inc = varying.get_size();

			if (varying.array_size > 0) {
				vcode += "[";
				vcode += itos(varying.array_size);
				vcode += "]";
			}

			vcode += ";\n";
			// GLSL ES 3.0 does not allow layout qualifiers for varyings
			if (!Renderer::is_low_end()) {
				std::get<5>(r_gen_code)[STAGE_VERTEX] += "layout(location=" + itos(index) + ") ";
				std::get<5>(r_gen_code)[STAGE_FRAGMENT] += "layout(location=" + itos(index) + ") ";
			}
			std::get<5>(r_gen_code)[STAGE_VERTEX] += interp_mode + "out " + vcode;
			std::get<5>(r_gen_code)[STAGE_FRAGMENT] += interp_mode + "in " + vcode;

			index += inc;
		}

		if (var_frag_to_light.size() > 0) {
			String gcode = "\n\nstruct {\n";
			for (const Pair<String, SL::ShaderNode::Varying>& E : var_frag_to_light) {
				gcode += "\t" + _prestr(E.second.precision) + _typestr(E.second.type) + " " +
						 _mkid(E.first);
				if (E.second.array_size > 0) {
					gcode += "[";
					gcode += itos(E.second.array_size);
					gcode += "]";
				}
				gcode += ";\n";
			}
			gcode += "} frag_to_light;\n";
			std::get<5>(r_gen_code)[STAGE_FRAGMENT] += gcode;
		}

		for (int i = 0; i < pnode->vconstants.size(); i++) {
			const SL::ShaderNode::Constant& cnode = pnode->vconstants[i];
			String gcode;
			gcode += _constr(true);
			gcode += _prestr(cnode.precision, ShaderLanguage::is_float_type(cnode.type));
			if (cnode.type == SL::TYPE_STRUCT) {
				gcode += _mkid(cnode.struct_name);
			}
			else {
				gcode += _typestr(cnode.type);
			}
			gcode += " " + _mkid(String(cnode.name));
			if (cnode.array_size > 0) {
				gcode += "[";
				gcode += itos(cnode.array_size);
				gcode += "]";
			}
			gcode += "=";
			gcode += _dump_node_code(
				cnode.initializer, p_level, r_gen_code, p_actions, p_default_actions, p_assigning);
			gcode += ";\n";
			for (int j = 0; j < STAGE_MAX; j++) {
				std::get<5>(r_gen_code)[j] += gcode;
			}
		}

		HashMap<String, String> function_code;

		// code for functions
		for (int i = 0; i < pnode->vfunctions.size(); i++) {
			SL::FunctionNode* fnode = std::get<2>(pnode->vfunctions[i]);
			function = fnode;
			current_func_name = fnode->name;
			function_code[fnode->name] = _dump_node_code(
				fnode->body, p_level + 1, r_gen_code, p_actions, p_default_actions, p_assigning);
			function = nullptr;
		}

		// place functions in actual code

		HashSet<String> added_funcs_per_stage[STAGE_MAX];

		for (int i = 0; i < pnode->vfunctions.size(); i++) {
			SL::FunctionNode* fnode = std::get<2>(pnode->vfunctions[i]);

			function = fnode;

			current_func_name = fnode->name;

			if (std::get<0>(p_actions).has(fnode->name)) {
				Stage stage = std::get<0>(p_actions)[fnode->name];
				_dump_function_deps(pnode, fnode->name, function_code,
					std::get<5>(r_gen_code)[stage], added_funcs_per_stage[stage]);
				std::get<6>(r_gen_code)[fnode->name] = function_code[fnode->name];
			}

			function = nullptr;
		}

		// code+=dump_node_code(pnode->body,p_level);
	} break;
	case SL::Node::NODE_TYPE_STRUCT: {
	} break;
	case SL::Node::NODE_TYPE_FUNCTION: {
	} break;
	case SL::Node::NODE_TYPE_BLOCK: {
		SL::BlockNode* bnode = (SL::BlockNode*)p_node;

		// variables
		if (!bnode->single_statement) {
			code += _mktab(p_level - 1) + "{\n";
		}

		int i = 0;
		for (List<ShaderLanguage::Node*>::ConstIterator itr = bnode->statements.begin();
			 itr != bnode->statements.end(); ++itr, ++i) {
			String scode = _dump_node_code(
				*itr, p_level, r_gen_code, p_actions, p_default_actions, p_assigning);

			if ((*itr)->type == SL::Node::NODE_TYPE_CONTROL_FLOW || bnode->single_statement) {
				code += scode; // use directly
				if (bnode->use_comma_between_statements && i + 1 < bnode->statements.size()) {
					code += ",";
				}
			}
			else {
				code += _mktab(p_level) + scode + ";\n";
			}
		}
		if (!bnode->single_statement) {
			code += _mktab(p_level - 1) + "}\n";
		}

	} break;
	case SL::Node::NODE_TYPE_VARIABLE_DECLARATION: {
		SL::VariableDeclarationNode* vdnode = (SL::VariableDeclarationNode*)p_node;

		String declaration;
		declaration += _constr(vdnode->is_const);
		if (vdnode->datatype == SL::TYPE_STRUCT) {
			declaration += _mkid(vdnode->struct_name);
		}
		else {
			declaration += _prestr(vdnode->precision) + _typestr(vdnode->datatype);
		}
		declaration += " ";
		for (int i = 0; i < vdnode->declarations.size(); i++) {
			bool is_array = vdnode->declarations[i].first.second > 0;
			if (i > 0) {
				declaration += ",";
			}
			declaration += _mkid(vdnode->declarations[i].first.first);
			if (is_array) {
				declaration += "[";
				if (vdnode->declarations[i].second.first != nullptr) {
					declaration += _dump_node_code(vdnode->declarations[i].second.first, p_level,
						r_gen_code, p_actions, p_default_actions, p_assigning);
				}
				else {
					declaration += itos(vdnode->declarations[i].first.second);
				}
				declaration += "]";
			}

			if (!is_array || vdnode->declarations[i].second.second.second) {
				if (!vdnode->declarations[i].second.second.first.is_empty()) {
					declaration += "=";
					declaration += _dump_node_code(vdnode->declarations[i].second.second.first[0], p_level,
						r_gen_code, p_actions, p_default_actions, p_assigning);
				}
			}
			else {
				int size = vdnode->declarations[i].second.second.first.size();
				if (size > 0) {
					declaration += "=";
					if (vdnode->datatype == SL::TYPE_STRUCT) {
						declaration += _mkid(vdnode->struct_name);
					}
					else {
						declaration += _typestr(vdnode->datatype);
					}
					declaration += "[";
					declaration += itos(size);
					declaration += "]";
					declaration += "(";
					for (int j = 0; j < size; j++) {
						if (j > 0) {
							declaration += ",";
						}
						declaration += _dump_node_code(vdnode->declarations[i].second.second.first[j],
							p_level, r_gen_code, p_actions, p_default_actions, p_assigning);
					}
					declaration += ")";
				}
			}
		}

		code += declaration;
	} break;
	case SL::Node::NODE_TYPE_VARIABLE: {
		SL::VariableNode* vnode = (SL::VariableNode*)p_node;
		bool use_fragment_varying = false;

		if (!vnode->is_local &&
			!(std::get<0>(p_actions).has(current_func_name) &&
				std::get<0>(p_actions)[current_func_name] == STAGE_VERTEX)) {
			if (p_assigning) {
				if (shader->varyings.has(vnode->name)) {
					use_fragment_varying = true;
				}
			}
			else {
				if (fragment_varyings.has(vnode->name)) {
					use_fragment_varying = true;
				}
			}
		}

		if (p_assigning && std::get<4>(p_actions).has(vnode->name)) {
			*std::get<4>(p_actions)[vnode->name] = true;
		}

		if (std::get<2>(p_default_actions).has(vnode->name) &&
			!used_name_defines.has(vnode->name)) {
			String define = std::get<2>(p_default_actions)[vnode->name];
			if (define.begins_with("@")) {
				define = std::get<2>(p_default_actions)[define.substr(1)];
			}
			std::get<0>(r_gen_code).push_back(define);
			used_name_defines.insert(vnode->name);
		}

		if (std::get<3>(p_actions).has(vnode->name) &&
			!used_flag_pointers.has(vnode->name)) {
			*std::get<3>(p_actions)[vnode->name] = true;
			used_flag_pointers.insert(vnode->name);
		}

		if (std::get<0>(p_default_actions).has(vnode->name)) {
			code = std::get<0>(p_default_actions)[vnode->name];
		}
		else {
			bool param_found = false;
			if (function) {
				for (const SL::FunctionNode::Argument& argument : function->func_arguments) {
					if (argument.name == vnode->name) {
						param_found = true;
						break;
					}
				}
			}
			if (!param_found && shader->uniforms.has(vnode->name)) {
				// its a uniform!
				const ShaderLanguage::ShaderNode::Uniform& u = shader->uniforms[vnode->name];
				if (u.is_texture()) {
					String name;
					if (u.hint == ShaderLanguage::ShaderNode::Uniform::HINT_SCREEN_TEXTURE) {
						name = "color_buffer";
						if (u.filter >= ShaderLanguage::FILTER_NEAREST_MIPMAP) {
							std::get<10>(r_gen_code) = true;
						}
						std::get<11>(r_gen_code) = true;
					}
					else if (u.hint ==
							   ShaderLanguage::ShaderNode::Uniform::HINT_NORMAL_ROUGHNESS_TEXTURE) {
						name = "normal_roughness_buffer";
						std::get<13>(r_gen_code) = true;
					}
					else if (u.hint == ShaderLanguage::ShaderNode::Uniform::HINT_DEPTH_TEXTURE) {
						name = "depth_buffer";
						std::get<12>(r_gen_code) = true;
					}
					else if (u.hint == ShaderLanguage::ShaderNode::Uniform::HINT_BLIT_SOURCE0) {
						name = "source0";
					}
					else if (u.hint == ShaderLanguage::ShaderNode::Uniform::HINT_BLIT_SOURCE1) {
						name = "source1";
					}
					else if (u.hint == ShaderLanguage::ShaderNode::Uniform::HINT_BLIT_SOURCE2) {
						name = "source2";
					}
					else if (u.hint == ShaderLanguage::ShaderNode::Uniform::HINT_BLIT_SOURCE3) {
						name = "source3";
					}
					else {
						name = _mkid(vnode->name); // texture, use as is
					}

					code = name;
				}
				else {
					// a scalar or vector
					if (u.scope == ShaderLanguage::ShaderNode::Uniform::SCOPE_GLOBAL) {
						code =
							std::get<8>(actions) + _mkid(vnode->name); // texture, use as is
						// global variable, this means the code points to an index to the global
						// table
						code = _get_global_shader_uniform_from_type_and_index(
							std::get<9>(p_default_actions), code, u.type);
					}
					else if (u.scope == ShaderLanguage::ShaderNode::Uniform::SCOPE_INSTANCE) {
						// instance variable, index it as such
						code = "(" + std::get<10>(p_default_actions) + "+" +
							   itos(u.instance_index) + "u)";
						code = _get_global_shader_uniform_from_type_and_index(
							std::get<9>(p_default_actions), code, u.type);
					}
					else {
						// regular uniform, index from UBO
						code = std::get<8>(actions) + _mkid(vnode->name);
					}
				}

			}
			else {
				if (use_fragment_varying) {
					code = "frag_to_light.";
				}
				code += _mkid(vnode->name); // its something else (local var most likely) use as is
			}
		}

		if (vnode->name == time_name) {
			if (std::get<0>(p_actions).has(current_func_name) &&
				std::get<0>(p_actions)[current_func_name] == STAGE_VERTEX) {
				std::get<9>(r_gen_code) = true;
			}
			if (std::get<0>(p_actions).has(current_func_name) &&
				std::get<0>(p_actions)[current_func_name] == STAGE_FRAGMENT) {
				std::get<8>(r_gen_code) = true;
			}
		}

	} break;
	case SL::Node::NODE_TYPE_ARRAY_CONSTRUCT: {
		SL::ArrayConstructNode* acnode = (SL::ArrayConstructNode*)p_node;
		int sz = acnode->initializer.size();
		if (acnode->datatype == SL::TYPE_STRUCT) {
			code += _mkid(acnode->struct_name);
		}
		else {
			code += _typestr(acnode->datatype);
		}
		code += "[";
		code += itos(acnode->initializer.size());
		code += "]";
		code += "(";
		for (int i = 0; i < sz; i++) {
			code += _dump_node_code(acnode->initializer[i], p_level, r_gen_code, p_actions,
				p_default_actions, p_assigning);
			if (i != sz - 1) {
				code += ", ";
			}
		}
		code += ")";
	} break;
	case SL::Node::NODE_TYPE_ARRAY: {
		SL::ArrayNode* anode = (SL::ArrayNode*)p_node;
		bool use_fragment_varying = false;

		if (!anode->is_local &&
			!(std::get<0>(p_actions).has(current_func_name) &&
				std::get<0>(p_actions)[current_func_name] == STAGE_VERTEX)) {
			if (anode->assign_expression != nullptr && shader->varyings.has(anode->name)) {
				use_fragment_varying = true;
			}
			else {
				if (p_assigning) {
					if (shader->varyings.has(anode->name)) {
						use_fragment_varying = true;
					}
				}
				else {
					if (fragment_varyings.has(anode->name)) {
						use_fragment_varying = true;
					}
				}
			}
		}

		if (p_assigning && std::get<4>(p_actions).has(anode->name)) {
			*std::get<4>(p_actions)[anode->name] = true;
		}

		if (std::get<2>(p_default_actions).has(anode->name) &&
			!used_name_defines.has(anode->name)) {
			String define = std::get<2>(p_default_actions)[anode->name];
			if (define.begins_with("@")) {
				define = std::get<2>(p_default_actions)[define.substr(1)];
			}
			std::get<0>(r_gen_code).push_back(define);
			used_name_defines.insert(anode->name);
		}

		if (std::get<3>(p_actions).has(anode->name) &&
			!used_flag_pointers.has(anode->name)) {
			*std::get<3>(p_actions)[anode->name] = true;
			used_flag_pointers.insert(anode->name);
		}

		if (std::get<0>(p_default_actions).has(anode->name)) {
			code = std::get<0>(p_default_actions)[anode->name];
		}
		else {
			bool param_found = false;
			if (function) {
				for (const SL::FunctionNode::Argument& argument : function->func_arguments) {
					if (argument.name == anode->name) {
						param_found = true;
						break;
					}
				}
			}
			if (!param_found && shader->uniforms.has(anode->name)) {
				// its a uniform!
				const ShaderLanguage::ShaderNode::Uniform& u = shader->uniforms[anode->name];
				if (u.is_texture()) {
					code = _mkid(anode->name); // texture, use as is
				}
				else {
					// a scalar or vector
					if (u.scope == ShaderLanguage::ShaderNode::Uniform::SCOPE_GLOBAL) {
						code =
							std::get<8>(actions) + _mkid(anode->name); // texture, use as is
						// global variable, this means the code points to an index to the global
						// table
						code = _get_global_shader_uniform_from_type_and_index(
							std::get<9>(p_default_actions), code, u.type);
					}
					else if (u.scope == ShaderLanguage::ShaderNode::Uniform::SCOPE_INSTANCE) {
						// instance variable, index it as such
						code = "(" + std::get<10>(p_default_actions) + "+" +
							   itos(u.instance_index) + "u)";
						code = _get_global_shader_uniform_from_type_and_index(
							std::get<9>(p_default_actions), code, u.type);
					}
					else {
						// regular uniform, index from UBO
						code = std::get<8>(actions) + _mkid(anode->name);
					}
				}
			}
			else {
				if (use_fragment_varying) {
					code = "frag_to_light.";
				}
				code += _mkid(anode->name);
			}
		}

		if (anode->call_expression != nullptr) {
			code += ".";
			code += _dump_node_code(anode->call_expression, p_level, r_gen_code, p_actions,
				p_default_actions, p_assigning, false);
		}
		else if (anode->index_expression != nullptr) {
			code += "[";
			code += _dump_node_code(anode->index_expression, p_level, r_gen_code, p_actions,
				p_default_actions, p_assigning);
			code += "]";
		}
		else if (anode->assign_expression != nullptr) {
			code += "=";
			code += _dump_node_code(anode->assign_expression, p_level, r_gen_code, p_actions,
				p_default_actions, true, false);
		}

		if (anode->name == time_name) {
			if (std::get<0>(p_actions).has(current_func_name) &&
				std::get<0>(p_actions)[current_func_name] == STAGE_VERTEX) {
				std::get<9>(r_gen_code) = true;
			}
			if (std::get<0>(p_actions).has(current_func_name) &&
				std::get<0>(p_actions)[current_func_name] == STAGE_FRAGMENT) {
				std::get<8>(r_gen_code) = true;
			}
		}

	} break;
	case SL::Node::NODE_TYPE_CONSTANT: {
		SL::ConstantNode* cnode = (SL::ConstantNode*)p_node;

		if (cnode->array_size == 0) {
			return get_constant_text(cnode->datatype, cnode->values);
		}
		else {
			if (cnode->get_datatype() == SL::TYPE_STRUCT) {
				code += _mkid(cnode->struct_name);
			}
			else {
				code += _typestr(cnode->datatype);
			}
			code += "[";
			code += itos(cnode->array_size);
			code += "]";
			code += "(";
			for (int i = 0; i < cnode->array_size; i++) {
				if (i > 0) {
					code += ",";
				}
				else {
					code += "";
				}
				code += _dump_node_code(cnode->array_declarations[0].second.second.first[i], p_level,
					r_gen_code, p_actions, p_default_actions, p_assigning);
			}
			code += ")";
		}

	} break;
	case SL::Node::NODE_TYPE_OPERATOR: {
		SL::OperatorNode* onode = (SL::OperatorNode*)p_node;

		switch (onode->op) {
		case SL::OP_ASSIGN:
		case SL::OP_ASSIGN_ADD:
		case SL::OP_ASSIGN_SUB:
		case SL::OP_ASSIGN_MUL:
		case SL::OP_ASSIGN_DIV:
		case SL::OP_ASSIGN_SHIFT_LEFT:
		case SL::OP_ASSIGN_SHIFT_RIGHT:
		case SL::OP_ASSIGN_MOD:
		case SL::OP_ASSIGN_BIT_AND:
		case SL::OP_ASSIGN_BIT_OR:
		case SL::OP_ASSIGN_BIT_XOR:
			code = _dump_node_code(onode->arguments[0], p_level, r_gen_code, p_actions,
					   p_default_actions, true) +
				   _opstr(onode->op) +
				   _dump_node_code(onode->arguments[1], p_level, r_gen_code, p_actions,
					   p_default_actions, p_assigning);
			break;
		case SL::OP_BIT_INVERT:
		case SL::OP_NEGATE:
		case SL::OP_NOT:
		case SL::OP_DECREMENT:
		case SL::OP_INCREMENT: {
			const String node_code = _dump_node_code(onode->arguments[0], p_level, r_gen_code,
				p_actions, p_default_actions, p_assigning);

			if (onode->op == SL::OP_NEGATE &&
				node_code.begins_with("-")) { // To prevent writing unary minus twice.
				code = node_code;
			}
			else {
				code = _opstr(onode->op) + node_code;
			}

		} break;
		case SL::OP_POST_DECREMENT:
		case SL::OP_POST_INCREMENT:
			code = _dump_node_code(onode->arguments[0], p_level, r_gen_code, p_actions,
					   p_default_actions, p_assigning) +
				   _opstr(onode->op);
			break;
		case SL::OP_CALL:
		case SL::OP_STRUCT:
		case SL::OP_CONSTRUCT: {
			ERR_FAIL_COND_V(onode->arguments[0]->type != SL::Node::NODE_TYPE_VARIABLE, String());
			const SL::VariableNode* vnode =
				static_cast<const SL::VariableNode*>(onode->arguments[0]);
			const SL::FunctionNode* func = nullptr;
			const bool is_internal_func = internal_functions.has(vnode->name);

			if (!is_internal_func) {
				for (int i = 0; i < shader->vfunctions.size(); i++) {
					if (std::get<0>(shader->vfunctions[i]) == vnode->name) {
						func = std::get<2>(shader->vfunctions[i]);
						break;
					}
				}
			}

			bool is_texture_func = false;
			bool is_screen_texture = false;
			bool is_radiance_texture = false;
			bool texture_func_no_uv = false;
			bool texture_func_returns_data = false;
			bool texture_func_simple = false;

			if (onode->op == SL::OP_STRUCT) {
				code += _mkid(vnode->name);
			}
			else if (onode->op == SL::OP_CONSTRUCT) {
				code += String(vnode->name);
			}
			else {
				if (std::get<3>(p_actions).has(vnode->name) &&
					!used_flag_pointers.has(vnode->name)) {
					*std::get<3>(p_actions)[vnode->name] = true;
					used_flag_pointers.insert(vnode->name);
				}

				if (is_internal_func) {
					code += vnode->name;
					is_texture_func = texture_functions.has(vnode->name);
					texture_func_no_uv =
						(vnode->name == "textureSize" || vnode->name == "textureQueryLevels");
					texture_func_returns_data =
						texture_func_no_uv || vnode->name == "textureQueryLod";
					texture_func_simple = vnode->name == "texture";
				}
				else if (std::get<0>(p_default_actions).has(vnode->name)) {
					code += std::get<0>(p_default_actions)[vnode->name];
				}
				else {
					code += _mkid(vnode->rname);
				}
			}

			code += "(";

			// if color backbuffer, depth backbuffer or normal roughness texture is used,
			// we will add logic to automatically switch between
			// sampler2D and sampler2D array and vec2 UV and vec3 UV.
			bool multiview_uv_needed = false;
			bool is_normal_roughness_texture = false;

			for (int i = 1; i < onode->arguments.size(); i++) {
				if (i > 1) {
					code += ", ";
				}

				bool is_out_qualifier = false;
				if (is_internal_func) {
					is_out_qualifier = SL::is_builtin_func_out_parameter(vnode->name, i - 1);
				}
				else if (func != nullptr) {
					const SL::ArgumentQualifier qualifier = func->func_arguments[i - 1].qualifier;
					is_out_qualifier = qualifier == SL::ARGUMENT_QUALIFIER_OUT ||
									   qualifier == SL::ARGUMENT_QUALIFIER_INOUT;
				}

				if (is_out_qualifier) {
					String name;
					bool found = false;
					{
						const SL::Node* node = onode->arguments[i];

						bool done = false;
						do {
							switch (node->type) {
							case SL::Node::NODE_TYPE_VARIABLE: {
								name = static_cast<const SL::VariableNode*>(node)->name;
								done = true;
								found = true;
							} break;
							case SL::Node::NODE_TYPE_MEMBER: {
								node = static_cast<const SL::MemberNode*>(node)->owner;
							} break;
							default: {
								done = true;
							} break;
							}
						} while (!done);
					}

					if (found && std::get<4>(p_actions).has(name)) {
						*std::get<4>(p_actions)[name] = true;
					}
				}

				String node_code = _dump_node_code(onode->arguments[i], p_level, r_gen_code,
					p_actions, p_default_actions, p_assigning);
				if (is_texture_func && i == 1) {
					// If we're doing a texture lookup we need to check our texture argument
					String texture_uniform;
					bool correct_texture_uniform = false;

					switch (onode->arguments[i]->type) {
					case SL::Node::NODE_TYPE_VARIABLE: {
						const SL::VariableNode* varnode =
							static_cast<const SL::VariableNode*>(onode->arguments[i]);
						texture_uniform = varnode->name;
						correct_texture_uniform = true;
					} break;
					case SL::Node::NODE_TYPE_ARRAY: {
						const SL::ArrayNode* anode =
							static_cast<const SL::ArrayNode*>(onode->arguments[i]);
						texture_uniform = anode->name;
						correct_texture_uniform = true;
					} break;
					default:
						break;
					}

					if (correct_texture_uniform && !Renderer::is_low_end()) {
						// Need to map from texture to sampler in order to sample when using Vulkan
						// GLSL.
						String sampler_name;
						bool is_depth_texture = false;

						if (std::get<3>(actions).has(texture_uniform)) {
							sampler_name = std::get<3>(actions)[texture_uniform];
						}
						else {
							if (shader->uniforms.has(texture_uniform)) {
								const ShaderLanguage::ShaderNode::Uniform& u =
									shader->uniforms[texture_uniform];
								if (u.hint ==
									ShaderLanguage::ShaderNode::Uniform::HINT_SCREEN_TEXTURE) {
									is_screen_texture = true;
								}
								else if (u.hint == ShaderLanguage::ShaderNode::Uniform::
														 HINT_DEPTH_TEXTURE) {
									is_depth_texture = true;
								}
								else if (u.hint == ShaderLanguage::ShaderNode::Uniform::
														 HINT_NORMAL_ROUGHNESS_TEXTURE) {
									is_normal_roughness_texture = true;
								}
								sampler_name = _get_sampler_name(u.filter, u.repeat);
							}
							else {
								bool found = false;

								for (int j = 0; j < function->func_arguments.size(); j++) {
									if (function->func_arguments[j].name == texture_uniform) {
										if (function->func_arguments[j].tex_builtin_check) {
											ERR_CONTINUE(!std::get<3>(actions).has(
												function->func_arguments[j].tex_builtin));
											sampler_name =
												std::get<3>(actions)[function->func_arguments[j]
																			.tex_builtin];
											found = true;
											break;
										}
										if (function->func_arguments[j].tex_argument_check) {
											if (function->func_arguments[j].tex_hint ==
												ShaderLanguage::ShaderNode::Uniform::
													HINT_SCREEN_TEXTURE) {
												is_screen_texture = true;
											}
											else if (function->func_arguments[j].tex_hint ==
													   ShaderLanguage::ShaderNode::Uniform::
														   HINT_DEPTH_TEXTURE) {
												is_depth_texture = true;
											}
											else if (function->func_arguments[j].tex_hint ==
													   ShaderLanguage::ShaderNode::Uniform::
														   HINT_NORMAL_ROUGHNESS_TEXTURE) {
												is_normal_roughness_texture = true;
											}
											sampler_name = _get_sampler_name(
												function->func_arguments[j].tex_argument_filter,
												function->func_arguments[j].tex_argument_repeat);
											found = true;
											break;
										}
									}
								}
								if (!found) {
									// function was most likely unused, so use anything (compiler
									// will remove it anyway)
									sampler_name = _get_sampler_name(ShaderLanguage::FILTER_DEFAULT,
										ShaderLanguage::REPEAT_DEFAULT);
								}
							}
						}

						if (texture_uniform == SNAME("RADIANCE")) {
							is_radiance_texture = true;
						}

						String data_type_name = "";
						if (std::get<13>(actions) &&
							(is_screen_texture || is_depth_texture ||
								is_normal_roughness_texture)) {
							data_type_name = "multiviewSampler";
							multiview_uv_needed = true;
						}
						else if (is_radiance_texture) {
							// We need to use an explicit level of detail to avoid mip mapping
							// artifacts caused by the octahedral discontinuity.
							if (texture_func_simple) {
								code = code.replace("texture(", "textureLod(");
							}
							data_type_name = "sampler2D";
						}
						else {
							data_type_name = ShaderLanguage::get_datatype_name(
								onode->arguments[i]->get_datatype());
						}

						code += data_type_name + "(" + node_code + ", " + sampler_name + ")";
					}
					else if (correct_texture_uniform && Renderer::is_low_end()) {
						// Texture function on low end hardware (i.e. OpenGL).

						if (shader->uniforms.has(texture_uniform)) {
							const ShaderLanguage::ShaderNode::Uniform& u =
								shader->uniforms[texture_uniform];
							if (std::get<13>(actions)) {
								if (u.hint ==
									ShaderLanguage::ShaderNode::Uniform::HINT_SCREEN_TEXTURE) {
									multiview_uv_needed = true;
								}
								else if (u.hint == ShaderLanguage::ShaderNode::Uniform::
														 HINT_DEPTH_TEXTURE) {
									multiview_uv_needed = true;
								}
								else if (u.hint == ShaderLanguage::ShaderNode::Uniform::
														 HINT_NORMAL_ROUGHNESS_TEXTURE) {
									multiview_uv_needed = true;
								}
							}
							if (u.hint ==
								ShaderLanguage::ShaderNode::Uniform::HINT_SCREEN_TEXTURE) {
								is_screen_texture = true;
							}
						}

						code += node_code;
					}
					else {
						code += node_code;
					}
				}
				else if (multiview_uv_needed && !texture_func_no_uv && i == 2) {
					// UV coordinate after using color, depth or normal roughness texture.
					node_code = "multiview_uv(" + node_code + ".xy)";

					code += node_code;
				}
				else if (is_radiance_texture && !texture_func_no_uv && i == 2) {
					node_code = "vec3_to_oct_with_border(" + node_code + ", params.border_size)";

					// Need an explicit level of detail if one isn't provided by the user.
					if (texture_func_simple && onode->arguments.size() == 3) {
						node_code += ", 0.0";
					}

					code += node_code;
				}
				else {
					code += node_code;
				}
			}
			code += ")";
			if (is_screen_texture && !texture_func_returns_data &&
				std::get<12>(actions)) {
				if (Renderer::is_low_end()) {
					code = "(" + code +
						   " / vec4(vec3(scene_data_block.data.luminance_multiplier), 1.0))";
				}
				else {
					code = "(" + code + " * vec4(vec3(sc_luminance_multiplier()), 1.0))";
				}
			}
			if (is_normal_roughness_texture && !texture_func_returns_data) {
				code = "normal_roughness_compatibility(" + code + ")";
			}
		} break;
		case SL::OP_INDEX: {
			code += _dump_node_code(onode->arguments[0], p_level, r_gen_code, p_actions,
				p_default_actions, p_assigning);
			code += "[";
			code += _dump_node_code(onode->arguments[1], p_level, r_gen_code, p_actions,
				p_default_actions, p_assigning);
			code += "]";

		} break;
		case SL::OP_SELECT_IF: {
			code += "(";
			code += _dump_node_code(onode->arguments[0], p_level, r_gen_code, p_actions,
				p_default_actions, p_assigning);
			code += "?";
			code += _dump_node_code(onode->arguments[1], p_level, r_gen_code, p_actions,
				p_default_actions, p_assigning);
			code += ":";
			code += _dump_node_code(onode->arguments[2], p_level, r_gen_code, p_actions,
				p_default_actions, p_assigning);
			code += ")";

		} break;
		case SL::OP_EMPTY: {
			// Semicolon (or empty statement) - ignored.
		} break;

		default: {
			if (p_use_scope) {
				code += "(";
			}
			code += _dump_node_code(onode->arguments[0], p_level, r_gen_code, p_actions,
						p_default_actions, p_assigning) +
					" " + _opstr(onode->op) + " " +
					_dump_node_code(onode->arguments[1], p_level, r_gen_code, p_actions,
						p_default_actions, p_assigning);
			if (p_use_scope) {
				code += ")";
			}
			break;
		}
		}

	} break;
	case SL::Node::NODE_TYPE_CONTROL_FLOW: {
		SL::ControlFlowNode* cfnode = (SL::ControlFlowNode*)p_node;
		if (cfnode->flow_op == SL::FLOW_OP_IF) {
			code += _mktab(p_level) + "if (" +
					_dump_node_code(cfnode->expressions[0], p_level, r_gen_code, p_actions,
						p_default_actions, p_assigning) +
					")\n";
			code += _dump_node_code(cfnode->blocks[0], p_level + 1, r_gen_code, p_actions,
				p_default_actions, p_assigning);
			if (cfnode->blocks.size() == 2) {
				code += _mktab(p_level) +
				"else\n";
				code += _dump_node_code(cfnode->blocks[1], p_level + 1, r_gen_code, p_actions,
					p_default_actions, p_assigning);
			}
		}
		else if (cfnode->flow_op == SL::FLOW_OP_SWITCH) {
			code += _mktab(p_level) + "switch (" +
					_dump_node_code(cfnode->expressions[0], p_level, r_gen_code, p_actions,
						p_default_actions, p_assigning) +
					")\n";
			code += _dump_node_code(cfnode->blocks[0], p_level + 1, r_gen_code, p_actions,
				p_default_actions, p_assigning);
		}
		else if (cfnode->flow_op == SL::FLOW_OP_CASE) {
			code += _mktab(p_level) + "case " +
					_dump_node_code(cfnode->expressions[0], p_level, r_gen_code, p_actions,
						p_default_actions, p_assigning) +
					":\n";
			code += _dump_node_code(cfnode->blocks[0], p_level + 1, r_gen_code, p_actions,
				p_default_actions, p_assigning);
		}
		else if (cfnode->flow_op == SL::FLOW_OP_DEFAULT) {
			code += _mktab(p_level) + "default:\n";
			code += _dump_node_code(cfnode->blocks[0], p_level + 1, r_gen_code, p_actions,
				p_default_actions, p_assigning);
		}
		else if (cfnode->flow_op == SL::FLOW_OP_DO) {
			code += _mktab(p_level) + "do";
			code += _dump_node_code(cfnode->blocks[0], p_level + 1, r_gen_code, p_actions,
				p_default_actions, p_assigning);
			code += _mktab(p_level) + "while (" +
					_dump_node_code(cfnode->expressions[0], p_level, r_gen_code, p_actions,
						p_default_actions, p_assigning) +
					");";
		}
		else if (cfnode->flow_op == SL::FLOW_OP_WHILE) {
			code += _mktab(p_level) + "while (" +
					_dump_node_code(cfnode->expressions[0], p_level, r_gen_code, p_actions,
						p_default_actions, p_assigning) +
					")\n";
			code += _dump_node_code(cfnode->blocks[0], p_level + 1, r_gen_code, p_actions,
				p_default_actions, p_assigning);
		}
		else if (cfnode->flow_op == SL::FLOW_OP_FOR) {
			String left = _dump_node_code(
				cfnode->blocks[0], p_level, r_gen_code, p_actions, p_default_actions, p_assigning);
			String middle = _dump_node_code(
				cfnode->blocks[1], p_level, r_gen_code, p_actions, p_default_actions, p_assigning);
			String right = _dump_node_code(
				cfnode->blocks[2], p_level, r_gen_code, p_actions, p_default_actions, p_assigning);
			code += _mktab(p_level) + "for (" + left + ";" + middle + ";" + right + ")\n";
			code += _dump_node_code(cfnode->blocks[3], p_level + 1, r_gen_code, p_actions,
				p_default_actions, p_assigning);

		}
		else if (cfnode->flow_op == SL::FLOW_OP_RETURN) {
			if (cfnode->expressions.size()) {
				code = "return " +
					   _dump_node_code(cfnode->expressions[0], p_level, r_gen_code, p_actions,
						   p_default_actions, p_assigning) +
					   ";";
			}
			else {
				code = "return;";
			}
		}
		else if (cfnode->flow_op == SL::FLOW_OP_DISCARD) {
			if (std::get<3>(p_actions).has("DISCARD") &&
				!used_flag_pointers.has("DISCARD")) {
				*std::get<3>(p_actions)["DISCARD"] = true;
				used_flag_pointers.insert("DISCARD");
			}

			code = "discard;";
		}
		else if (cfnode->flow_op == SL::FLOW_OP_CONTINUE) {
			code = "continue;";
		}
		else if (cfnode->flow_op == SL::FLOW_OP_BREAK) {
			code = "break;";
		}

	} break;
	case SL::Node::NODE_TYPE_MEMBER: {
		SL::MemberNode* mnode = (SL::MemberNode*)p_node;
		String name;
		if (mnode->basetype == SL::TYPE_STRUCT) {
			name = _mkid(mnode->name);
		}
		else {
			name = mnode->name;
		}
		code = _dump_node_code(
				   mnode->owner, p_level, r_gen_code, p_actions, p_default_actions, p_assigning) +
			   "." + name;
		if (mnode->index_expression != nullptr) {
			code += "[";
			code += _dump_node_code(mnode->index_expression, p_level, r_gen_code, p_actions,
				p_default_actions, p_assigning);
			code += "]";
		}
		else if (mnode->assign_expression != nullptr) {
			code += "=";
			code += _dump_node_code(mnode->assign_expression, p_level, r_gen_code, p_actions,
				p_default_actions, true, false);
		}
		else if (mnode->call_expression != nullptr) {
			code += ".";
			code += _dump_node_code(mnode->call_expression, p_level, r_gen_code, p_actions,
				p_default_actions, p_assigning, false);
		}
	} break;
	}

	return code;
}

ShaderLanguage::DataType ShaderCompiler::_get_global_shader_uniform_type(const String& p_name)
{
	RSE::GlobalShaderParameterType gvt =
		RendererMaterialStorage::global_shader_parameter_get_type(p_name);
	return (ShaderLanguage::DataType)Renderer::global_shader_uniform_type_get_shader_datatype(gvt);
}

Error ShaderCompiler::compile(RSE::ShaderMode p_mode, const String& p_code,
	IdentifierActions* p_actions, const String& p_path, GeneratedCode& r_gen_code)
{
	SL::ShaderCompileInfo info = SL::make_shader_compile_info();
	std::get<0>(info) = ShaderTypes::get_functions(p_mode);
	std::get<1>(info) = ShaderTypes::get_modes(p_mode);
	std::get<2>(info) = ShaderTypes::get_stencil_modes(p_mode);
	std::get<4>(info) = ShaderTypes::get_types();
	std::get<5>(info) = _get_global_shader_uniform_type;
	std::get<7>(info) = std::get<11>(actions);

	Error err = parser.compile(p_code, info);

	if (err != OK) {
		Vector<ShaderLanguage::FilePosition> include_positions = parser.get_include_positions();

		String current;
		HashMap<String, Vector<String>> includes;
		includes[""] = Vector<String>();
		Vector<String> include_stack;
		Vector<String> shader_lines = p_code.split("\n");

		// Reconstruct the files.
		for (int i = 0; i < shader_lines.size(); i++) {
			String l = shader_lines[i];
			if (l.begins_with("@@>")) {
				String inc_path = l.replace_first("@@>", "");

				l = "#include \"" + inc_path + "\"";
				includes[current].append(
					"#include \"" + inc_path + "\""); // Restore the include directive
				include_stack.push_back(current);
				current = inc_path;
				includes[inc_path] = Vector<String>();

			}
			else if (l.begins_with("@@<")) {
				if (include_stack.size()) {
					current = include_stack[include_stack.size() - 1];
					include_stack.resize(include_stack.size() - 1);
				}
			}
			else {
				includes[current].push_back(l);
			}
		}

		String file;
		int line;
		if (include_positions.size() > 1) {
			file = include_positions[include_positions.size() - 1].first;
			line = include_positions[include_positions.size() - 1].second;
		}
		else {
			file = p_path;
			line = parser.get_error_line();
		}

		_err_print_error(nullptr, file.utf8().get_data(), line,
			parser.get_error_text().utf8().get_data(), false, ERR_HANDLER_SHADER);
		return err;
	}

	std::get<0>(r_gen_code).clear();
	std::get<6>(r_gen_code).clear();
	for (int i = 0; i < STAGE_MAX; i++) {
		std::get<5>(r_gen_code)[i] = String();
	}
	std::get<8>(r_gen_code) = false;
	std::get<9>(r_gen_code) = false;
	std::get<7>(r_gen_code) = false;
	std::get<10>(r_gen_code) = false;
	std::get<11>(r_gen_code) = false;
	std::get<12>(r_gen_code) = false;
	std::get<13>(r_gen_code) = false;

	used_name_defines.clear();
	used_rmode_defines.clear();
	used_flag_pointers.clear();
	fragment_varyings.clear();

	shader = parser.get_shader();
	function = nullptr;
	// Return value only relevant within nested calls.
	_ALLOW_DISCARD_ _dump_node_code(shader, 1, r_gen_code, *p_actions, actions, false);

	return OK;
}

void ShaderCompiler::initialize(DefaultIdentifierActions p_actions)
{
	actions = p_actions;

	time_name = "TIME";

	List<String> func_list;

	ShaderLanguage::get_builtin_funcs(&func_list);

	for (const String& E : func_list) {
		internal_functions.insert(E);
	}
	texture_functions.insert("texture");
	texture_functions.insert("textureProj");
	texture_functions.insert("textureLod");
	texture_functions.insert("textureProjLod");
	texture_functions.insert("textureGrad");
	texture_functions.insert("textureProjGrad");
	texture_functions.insert("textureGather");
	texture_functions.insert("textureSize");
	texture_functions.insert("textureQueryLod");
	texture_functions.insert("textureQueryLevels");
	texture_functions.insert("texelFetch");
}

ShaderCompiler::ShaderCompiler() {}
#undef SL

const char32_t CURSOR = 0xFFFF;

// Tokenizer

void ShaderPreprocessor::Tokenizer::add_generated(const ShaderPreprocessor::Token& p_t)
{
	generated.push_back(p_t);
}

char32_t ShaderPreprocessor::Tokenizer::next()
{
	if (index < size) {
		return code[index++];
	}
	return 0;
}

int ShaderPreprocessor::Tokenizer::get_line() const { return line; }

int ShaderPreprocessor::Tokenizer::get_index() const { return index; }

void ShaderPreprocessor::Tokenizer::get_and_clear_generated(LocalVector<char32_t>* r_out)
{
	for (uint32_t i = 0; i < generated.size(); i++) {
		r_out->push_back(generated[i].first);
	}
	generated.clear();
}

void ShaderPreprocessor::Tokenizer::backtrack(char32_t p_what)
{
	while (index >= 0) {
		char32_t c = code[index];
		if (c == p_what) {
			break;
		}
		index--;
	}
}

char32_t ShaderPreprocessor::Tokenizer::peek()
{
	if (index < size) {
		return code[index];
	}
	return 0;
}

int ShaderPreprocessor::Tokenizer::consume_line_continuations(int p_offset)
{
	int skips = 0;

	for (int i = index + p_offset; i < size; i++) {
		char32_t c = code[i];
		if (c == '\\') {
			if (i + 1 < size && code[i + 1] == '\n') {
				// This line ends with "\" and "\n" continuation.
				add_generated(Token('\n', line));
				line++;
				skips++;

				i = i + 2;
				index = i;
			}
			else {
				break;
			}
		}
		else if (!is_whitespace(c)) {
			break;
		}
	}
	return skips;
}

LocalVector<ShaderPreprocessor::Token> ShaderPreprocessor::Tokenizer::advance(char32_t p_what)
{
	LocalVector<ShaderPreprocessor::Token> tokens;

	while (index < size) {
		char32_t c = code[index++];
		if (c == '\\' && consume_line_continuations(-1) > 0) {
			continue;
		}

		if (c == '\n') {
			add_generated(ShaderPreprocessor::Token('\n', line));
			line++;
		}

		tokens.push_back(ShaderPreprocessor::Token(c, line));

		if (c == p_what || c == 0) {
			return tokens;
		}
	}
	return LocalVector<ShaderPreprocessor::Token>();
}

void ShaderPreprocessor::Tokenizer::skip_whitespace()
{
	while (is_char_space(peek())) {
		next();
	}
}

bool ShaderPreprocessor::Tokenizer::consume_empty_line()
{
	// Read until newline and return true if the content was all whitespace/empty.
	return tokens_to_string(advance('\n')).strip_edges().is_empty();
}

String ShaderPreprocessor::Tokenizer::get_identifier(bool* r_is_cursor, bool p_started)
{
	if (r_is_cursor != nullptr) {
		*r_is_cursor = false;
	}

	LocalVector<char32_t> text;

	while (true) {
		char32_t c = peek();
		if (c == '\\' && consume_line_continuations(0) > 0) {
			continue;
		}

		if (is_char_end(c) || c == '(' || c == ')' || c == ',' || c == ';') {
			break;
		}

		if (is_whitespace(c) && p_started) {
			break;
		}
		if (!is_whitespace(c)) {
			p_started = true;
		}

		char32_t n = next();
		if (n == CURSOR) {
			if (r_is_cursor != nullptr) {
				*r_is_cursor = true;
			}
		}
		else {
			if (p_started) {
				text.push_back(n);
			}
		}
	}

	String id = vector_to_string(text);
	if (!id.is_valid_ascii_identifier()) {
		return "";
	}

	return id;
}

String ShaderPreprocessor::Tokenizer::peek_identifier()
{
	const int original = index;
	const int original_line = line;
	String id = get_identifier();
	index = original;
	line = original_line;
	return id;
}

ShaderPreprocessor::Token ShaderPreprocessor::Tokenizer::get_token()
{
	while (index < size) {
		const char32_t c = code[index++];
		const Token t = ShaderPreprocessor::Token(c, line);

		switch (c) {
		case ' ':
		case '\t':
			skip_whitespace();
			return ShaderPreprocessor::Token(' ', line);
		case '\n':
			line++;
			return t;
		default:
			return t;
		}
	}
	return ShaderPreprocessor::Token(char32_t(0), line);
}

ShaderPreprocessor::Tokenizer::Tokenizer(const String& p_code)
{
	code = p_code;
	line = 0;
	index = 0;
	size = code.size();
}

static String _shader_strip_comments(
	const String& p_code, char32_t p_cursor, String& r_error, int& r_error_line)
{
	LocalVector<char32_t> stripped;
	int index = 0;
	int line = 0;
	int comment_line_open = 0;
	int comments_open = 0;
	int strings_open = 0;

	auto peek = [&]() -> char32_t {
		return index < p_code.size() ? p_code[index] : 0;
	};
	auto advance = [&](char32_t p_what) -> bool {
		while (index < p_code.size()) {
			char32_t c = p_code[index++];
			if (c == '\n') {
				line++;
				stripped.push_back('\n');
			}
			if (c == p_what) {
				return true;
			}
		}
		return false;
	};

	while (index < p_code.size()) {
		char32_t c = p_code[index++];

		if (c == p_cursor) {
			stripped.push_back(c);
		}
		else if (c == '"') {
			strings_open = (strings_open <= 0) ? (strings_open + 1) : (strings_open - 1);
			stripped.push_back(c);
		}
		else if (c == '/' && strings_open == 0) {
			char32_t p = peek();
			if (p == '/') {
				advance('\n');
			}
			else if (p == '*') {
				index++;
				comment_line_open = line;
				comments_open++;
				while (advance('*')) {
					if (peek() == '/') {
						comments_open--;
						index++;
						break;
					}
				}
			}
			else {
				stripped.push_back(c);
			}
		}
		else if (c == '*' && strings_open == 0) {
			if (peek() == '/') {
				comment_line_open = line;
				comments_open--;
			}
			else {
				stripped.push_back(c);
			}
		}
		else if (c == '\n') {
			line++;
			stripped.push_back(c);
		}
		else {
			stripped.push_back(c);
		}
	}

	if (comments_open != 0) {
		r_error = "Block comment mismatch";
		r_error_line = comment_line_open;
	}
	else {
		r_error = "";
		r_error_line = -1;
	}
	String result;
	result.resize_uninitialized(stripped.size() + 1);
	for (uint32_t i = 0; i < stripped.size(); i++) {
		result[i] = stripped[i];
	}
	result[stripped.size()] = 0;
	return result;
}



// ShaderPreprocessor

bool ShaderPreprocessor::is_char_word(char32_t p_char)
{
	if ((p_char >= '0' && p_char <= '9') || (p_char >= 'a' && p_char <= 'z') ||
		(p_char >= 'A' && p_char <= 'Z') || p_char == '_') {
		return true;
	}

	return false;
}

bool ShaderPreprocessor::is_char_space(char32_t p_char) { return p_char == ' ' || p_char == '\t'; }

bool ShaderPreprocessor::is_char_end(char32_t p_char) { return p_char == '\n' || p_char == 0; }

String ShaderPreprocessor::vector_to_string(
	const LocalVector<char32_t>& p_v, int p_start, int p_end)
{
	const int stop = (p_end == -1) ? p_v.size() : p_end;
	const int count = stop - p_start;

	String result;
	result.resize_uninitialized(count + 1);
	for (int i = 0; i < count; i++) {
		result[i] = p_v[p_start + i];
	}
	result[count] = 0; // Ensure string is null terminated for length() to work.
	return result;
}

String ShaderPreprocessor::tokens_to_string(const LocalVector<Token>& p_tokens)
{
	LocalVector<char32_t> result;
	for (const Token& token : p_tokens) {
		result.push_back(token.first);
	}
	return vector_to_string(result);
}

void ShaderPreprocessor::process_directive(Tokenizer* p_tokenizer)
{
	bool is_cursor;
	String directive = p_tokenizer->get_identifier(&is_cursor, true);
	if (is_cursor) {
		state->completion_type = COMPLETION_TYPE_DIRECTIVE;
	}

	if (directive == "if") {
		process_if(p_tokenizer);
	}
	else if (directive == "ifdef") {
		process_ifdef(p_tokenizer);
	}
	else if (directive == "ifndef") {
		process_ifndef(p_tokenizer);
	}
	else if (directive == "elif") {
		process_elif(p_tokenizer);
	}
	else if (directive ==
	"else") {
		process_else(p_tokenizer);
	}
	else if (directive == "endif") {
		process_endif(p_tokenizer);
	}
	else if (directive == "error") {
		process_error(p_tokenizer);
	}
	else if (directive == "define") {
		process_define(p_tokenizer);
	}
	else if (directive == "undef") {
		process_undef(p_tokenizer);
	}
	else if (directive == "include") {
		process_include(p_tokenizer);
	}
	else if (directive == "pragma") {
		process_pragma(p_tokenizer);
	}
	else {
		set_error(RTR("Unknown directive."), p_tokenizer->get_line());
	}
}

void ShaderPreprocessor::process_define(Tokenizer* p_tokenizer)
{
	const int line = p_tokenizer->get_line();

	String label = p_tokenizer->get_identifier();
	if (label.is_empty()) {
		set_error(RTR("Invalid macro name."), line);
		return;
	}

	if (state->defines.has(label)) {
		set_error(RTR("Macro redefinition."), line);
		return;
	}

	Vector<String> args;
	if (p_tokenizer->peek() == '(') {
		// Macro has arguments.
		p_tokenizer->get_token();

		while (true) {
			String name = p_tokenizer->get_identifier();
			if (name.is_empty()) {
				set_error(RTR("Invalid argument name."), line);
				return;
			}
			args.push_back(name);

			p_tokenizer->skip_whitespace();
			char32_t next = p_tokenizer->get_token().first;
			if (next == ')') {
				break;
			}
			else if (next != ',') {
				set_error(RTR("Expected a comma in the macro argument list."), line);
				return;
			}
		}
	}

	String body = tokens_to_string(p_tokenizer->advance('\n')).strip_edges();
	if (body.begins_with("##")) {
		set_error(RTR("'##' must not appear at beginning of macro expansion."), line);
		return;
	}
	if (body.ends_with("##")) {
		set_error(RTR("'##' must not appear at end of macro expansion."), line);
		return;
	}

	Define* define = memnew(Define);
	if (!args.is_empty()) {
		define->first.first = args;
	}
	define->first.second = body;
	state->defines[label] = define;
}

void ShaderPreprocessor::process_else(Tokenizer* p_tokenizer)
{
	const int line = p_tokenizer->get_line();

	if (state->current_branch == nullptr || state->current_branch->else_defined) {
		set_error(vformat(RTR("Unmatched '%s' directive."),
		"else"), line);
		return;
	}
	if (state->previous_region != nullptr) {
		state->previous_region->to_line = line - 1;
	}

	if (!p_tokenizer->consume_empty_line()) {
		set_error(vformat(RTR("Invalid '%s' directive."),
		"else"), line);
	}

	bool skip = false;
	for (int i = 0; i < state->current_branch->conditions.size(); i++) {
		if (state->current_branch->conditions[i]) {
			skip = true;
			break;
		}
	}
	state->current_branch->else_defined = true;

	if (state->save_regions) {
		add_region(line + 1, !skip, state->previous_region->parent);
	}

	if (skip) {
		Vector<String> ends;
		ends.push_back("endif");
		// Legacy return value.
		_ALLOW_DISCARD_ next_directive(p_tokenizer, ends);
	}
}

void ShaderPreprocessor::process_endif(Tokenizer* p_tokenizer)
{
	const int line = p_tokenizer->get_line();

	state->condition_depth--;
	if (state->condition_depth < 0) {
		set_error(vformat(RTR("Unmatched '%s' directive."), "endif"), line);
		return;
	}
	if (state->previous_region != nullptr) {
		state->previous_region->to_line = line - 1;
		state->previous_region = state->previous_region->parent;
	}

	if (!p_tokenizer->consume_empty_line()) {
		set_error(vformat(RTR("Invalid '%s' directive."), "endif"), line);
	}

	state->current_branch = state->current_branch->parent;
	state->branches.pop_back();
}

void ShaderPreprocessor::process_error(Tokenizer* p_tokenizer)
{
	const int line = p_tokenizer->get_line();

	const String body = tokens_to_string(p_tokenizer->advance('\n')).strip_edges();
	if (body.is_empty()) {
		set_error(" ", line);
	}
	else {
		set_error(body, line);
	}

	if (!p_tokenizer->consume_empty_line()) {
		set_error(vformat(RTR("Invalid '%s' directive."), "error"), line);
	}
}

void ShaderPreprocessor::process_ifdef(Tokenizer* p_tokenizer)
{
	const int line = p_tokenizer->get_line();
	bool is_cursor = false;

	String label = p_tokenizer->get_identifier(&is_cursor);
	if (label.is_empty()) {
		set_error(RTR("Invalid macro name."), line);
		return;
	}

	if (is_cursor) {
		state->completion_show_defines = true;
	}

	if (!p_tokenizer->consume_empty_line()) {
		set_error(vformat(RTR("Invalid '%s' directive."), "ifdef"), line);
		return;
	}

	bool success = state->defines.has(label);
	start_branch_condition(p_tokenizer, success);

	if (state->save_regions) {
		add_region(line + 1, success, state->previous_region);
	}
}

void ShaderPreprocessor::process_ifndef(Tokenizer* p_tokenizer)
{
	const int line = p_tokenizer->get_line();

	String label = p_tokenizer->get_identifier();
	if (label.is_empty()) {
		set_error(RTR("Invalid macro name."), line);
		return;
	}

	if (!p_tokenizer->consume_empty_line()) {
		set_error(vformat(RTR("Invalid '%s' directive."), "ifndef"), line);
		return;
	}

	bool success = !state->defines.has(label);
	start_branch_condition(p_tokenizer, success);

	if (state->save_regions) {
		add_region(line + 1, success, state->previous_region);
	}
}

void ShaderPreprocessor::process_include(Tokenizer* p_tokenizer)
{
	const int line = p_tokenizer->get_line();

	p_tokenizer->advance('"');
	String path = tokens_to_string(p_tokenizer->advance('"'));
	for (int i = 0; i < path.length(); i++) {
		if (path[i] == '\n') {
			break; // stop parsing
		}
		if (path[i] == CURSOR) {
			state->completion_type = COMPLETION_TYPE_INCLUDE_PATH;
			break;
		}
	}
	path = path.substr(0, path.length() - 1);

	if (path.is_empty() || !p_tokenizer->consume_empty_line()) {
		set_error(RTR("Invalid path."), line);
		return;
	}

	path = path.simplify_path();
	if (path.is_relative_path()) {
		path = state->current_filename.get_base_dir().path_join(path);
	}

	if (!ResourceLoader::exists(path)) {
		set_error(RTR("Shader include file does not exist:") + " " + path, line);
		return;
	}

	Ref<Resource> res = ResourceLoader::load(path);
	if (res.is_null()) {
		set_error(RTR("Shader include load failed. Does the shader include exist? Is there a "
					  "cyclic dependency?"),
			line);
		return;
	}

	Ref<ShaderInclude> shader_inc = res;
	if (shader_inc.is_null()) {
		set_error(RTR("Shader include resource type is wrong."), line);
		return;
	}

	String included = shader_inc->get_code();
	if (!included.is_empty()) {
		uint64_t code_hash = included.hash64();
		if (state->cyclic_include_hashes.find(code_hash)) {
			set_error(RTR("Cyclic include found") + ": " + path, line);
			return;
		}
	}

	state->shader_includes.insert(shader_inc);

	const String real_path = shader_inc->get_path();
	if (state->includes.has(real_path)) {
		// Already included, skip.
		// This is a valid check because 2 separate include paths could use some
		// of the same shared functions from a common shader include.
		return;
	}

	// Mark as included.
	state->includes.insert(real_path);

	state->include_depth++;
	if (state->include_depth > 25) {
		set_error(RTR("Shader max include depth exceeded."), line);
		return;
	}

	String old_filename = state->current_filename;
	state->current_filename = real_path;
	ShaderPreprocessor processor;

	int prev_condition_depth = state->condition_depth;
	state->condition_depth = 0;

	FilePosition fp(state->current_filename, line + 1);
	state->include_positions.push_back(fp);

	String result;
	processor.preprocess(state, included, result);
	add_to_output("@@>" + real_path + "\n"); // Add token for enter include path
	add_to_output(result);
	add_to_output("\n@@<" + real_path + "\n"); // Add token for exit include path.

	// Reset to last include if there are no errors. We want to use this as context.
	if (state->error.is_empty()) {
		state->current_filename = old_filename;
		state->include_positions.pop_back();
	}
	else {
		return;
	}

	state->include_depth--;
	state->condition_depth = prev_condition_depth;
}

void ShaderPreprocessor::process_pragma(Tokenizer* p_tokenizer)
{
	const int line = p_tokenizer->get_line();

	bool is_cursor;
	const String label = p_tokenizer->get_identifier(&is_cursor);
	if (is_cursor) {
		state->completion_type = COMPLETION_TYPE_PRAGMA;
	}

	if (label.is_empty()) {
		set_error(vformat(RTR("Invalid '%s' directive."), "pragma"), line);
		return;
	}

	// Explicitly handle pragma values here.
	// If more pragma options are created, then refactor into a more defined structure.
	if (label == "disable_preprocessor") {
		state->disabled = true;
	}
	else {
		set_error(vformat(RTR("Invalid '%s' directive."), "pragma"), line);
		return;
	}

	if (!p_tokenizer->consume_empty_line()) {
		set_error(vformat(RTR("Invalid '%s' directive."), "pragma"), line);
		return;
	}
}

void ShaderPreprocessor::process_undef(Tokenizer* p_tokenizer)
{
	const int line = p_tokenizer->get_line();
	const String label = p_tokenizer->get_identifier();
	if (label.is_empty() || !p_tokenizer->consume_empty_line()) {
		set_error(vformat(RTR("Invalid '%s' directive."), "undef"), line);
		return;
	}

	if (state->defines.has(label)) {
		if (state->defines[label]->second) {
			set_error(vformat(RTR("Cannot use '%s' on built-in define."), "undef"), line);
			return;
		}

		memdelete(state->defines[label]);
		state->defines.erase(label);
	}
}

void ShaderPreprocessor::add_region(int p_line, bool p_enabled, Region* p_parent_region)
{
	Region region;
	region.file = state->current_filename;
	region.enabled = p_enabled;
	region.from_line = p_line;
	region.parent = p_parent_region;
	state->previous_region = &state->regions[region.file].push_back(region)->get();
}

void ShaderPreprocessor::start_branch_condition(
	Tokenizer* p_tokenizer, bool p_success, bool p_continue)
{
	if (!p_continue) {
		state->condition_depth++;
		state->current_branch =
			&state->branches.push_back(Branch(p_success, state->current_branch))->get();
	}
	else {
		state->current_branch->conditions.push_back(p_success);
	}
	if (!p_success) {
		Vector<String> ends;
		ends.push_back("elif");
		ends.push_back(
		"else");
		ends.push_back("endif");
		// Legacy return value.
		_ALLOW_DISCARD_ next_directive(p_tokenizer, ends);
	}
}

void ShaderPreprocessor::expand_output_macros(int p_start, int p_line_number)
{
	String line = vector_to_string(output, p_start, output.size());

	Error error =
		expand_macros(line, p_line_number - 1, line); // We are already on next line, so -1.
	if (error != OK) {
		return;
	}

	output.resize(p_start);

	add_to_output(line);
}

Error ShaderPreprocessor::expand_condition(const String& p_string, int p_line, String& r_expanded)
{
	// Checks bracket count to be even + check the cursor position.
	{
		int bracket_start_count = 0;
		int bracket_end_count = 0;

		for (int i = 0; i < p_string.size(); i++) {
			switch (p_string[i]) {
			case CURSOR:
				state->completion_type = COMPLETION_TYPE_CONDITION;
				state->completion_show_defines = true;
				break;
			case '(':
				bracket_start_count++;
				break;
			case ')':
				bracket_end_count++;
				break;
			}
		}
		if (bracket_start_count > bracket_end_count) {
			_set_expected_error(")", p_line);
			return FAILED;
		}
		if (bracket_end_count > bracket_start_count) {
			_set_expected_error("(", p_line);
			return FAILED;
		}
	}

	String result = p_string;

	int index = 0;
	int index_start = 0;
	int index_end = 0;

	while (find_match(result, "defined", index, index_start)) {
		bool open_bracket = false;
		bool found_word = false;
		bool word_completed = false;

		LocalVector<char32_t> text;
		int post_bracket_index = -1;
		int size = result.size();

		for (int i = (index_start - 1); i < size; i++) {
			char32_t c = result[i];
			if (c == 0) {
				if (found_word) {
					word_completed = true;
				}
				break;
			}
			char32_t cs[] = {c, '\0'};
			String s = String(cs);
			bool is_space = is_char_space(c);

			if (word_completed) {
				if (c == ')') {
					continue;
				}
				if (c == '|' || c == '&') {
					if (open_bracket) {
						_set_unexpected_token_error(s, p_line);
						return FAILED;
					}
					break;
				}
				else if (!is_space) {
					_set_unexpected_token_error(s, p_line);
					return FAILED;
				}
			}
			else if (is_space) {
				if (found_word && !open_bracket) {
					index_end = i;
					word_completed = true;
				}
			}
			else if (c == '(') {
				if (open_bracket) {
					_set_unexpected_token_error(s, p_line);
					return FAILED;
				}
				open_bracket = true;
			}
			else if (c == ')') {
				if (open_bracket) {
					if (!found_word) {
						_set_unexpected_token_error(s, p_line);
						return FAILED;
					}
					open_bracket = false;
					post_bracket_index = i + 1;
				}
				else {
					index_end = i;
				}
				word_completed = true;
			}
			else if (is_char_word(c)) {
				text.push_back(c);
				found_word = true;
			}
			else {
				_set_unexpected_token_error(s, p_line);
				return FAILED;
			}
		}

		if (word_completed) {
			if (open_bracket) {
				_set_expected_error(")", p_line);
				return FAILED;
			}
			if (post_bracket_index != -1) {
				index_end = post_bracket_index;
			}

			String body = state->defines.has(vector_to_string(text)) ? "true" : "false";
			String temp = result;

			result = result.substr(0, index) + body;
			index_start = result.length();
			if (index_end > 0) {
				result += temp.substr(index_end);
			}
		}
		else {
			set_error(RTR("Invalid macro name."), p_line);
			return FAILED;
		}
	}
	r_expanded = result;
	return OK;
}

Error ShaderPreprocessor::expand_macros(const String& p_string, int p_line, String& r_expanded)
{
	String iterative = p_string;
	int pass_count = 0;
	bool expanded = true;

	while (expanded) {
		expanded = false;

		// As long as we find something to expand, keep going.
		for (const RBMap<String, Define*>::Element* E = state->defines.front(); E; E = E->next()) {
			if (expand_macros_once(iterative, p_line, E, iterative)) {
				expanded = true;
			}
		}

		pass_count++;
		if (pass_count > 50) {
			set_error(RTR("Macro expansion limit exceeded."), p_line);
			break;
		}
	}

	r_expanded = iterative;

	if (!state->error.is_empty()) {
		return FAILED;
	}
	return OK;
}

bool ShaderPreprocessor::expand_macros_once(const String& p_line, int p_line_number,
	const RBMap<String, Define*>::Element* p_define_pair, String& r_expanded)
{
	String result = p_line;

	const String& key = p_define_pair->key();
	const Define* define = p_define_pair->value();

	int index_start = 0;
	int index = 0;
	if (find_match(result, key, index, index_start)) {
		String body = define->first.second;
		if (define->first.first.size() > 0) {
			// Complex macro with arguments.

			int args_start = -1;
			int args_end = -1;
			int brackets_open = 0;
			Vector<String> args;
			for (int i = index_start - 1; i < p_line.length(); i++) {
				bool add_argument = false;
				bool reached_end = false;
				char32_t c = p_line[i];

				if (c == '(') {
					brackets_open++;
					if (brackets_open == 1) {
						args_start = i + 1;
						args_end = -1;
					}
				}
				else if (c == ')') {
					brackets_open--;
					if (brackets_open == 0) {
						args_end = i;
						add_argument = true;
						reached_end = true;
					}
				}
				else if (c == ',') {
					if (brackets_open == 1) {
						args_end = i;
						add_argument = true;
					}
				}

				if (add_argument) {
					if (args_start == -1 || args_end == -1) {
						set_error(RTR("Invalid macro argument list."), p_line_number);
						return false;
					}

					String arg = p_line.substr(args_start, args_end - args_start).strip_edges();
					if (arg.is_empty()) {
						set_error(RTR("Invalid macro argument."), p_line_number);
						return false;
					}
					args.append(arg);

					args_start = args_end + 1;
				}

				if (reached_end) {
					break;
				}
			}

			if (args.size() != define->first.first.size()) {
				set_error(RTR("Invalid macro argument count."), p_line_number);
				return false;
			}

			// Insert macro arguments into the body.
			for (int i = 0; i < args.size(); i++) {
				String arg_name = define->first.first[i];
				int arg_index_start = 0;
				int arg_index = 0;
				while (find_match(body, arg_name, arg_index, arg_index_start)) {
					body = body.substr(0, arg_index) + args[i] +
						   body.substr(arg_index + arg_name.length());
					// Manually reset arg_index_start to where the arg value of the define finishes.
					// This ensures we don't skip the other args of this macro in the string.
					arg_index_start = arg_index + args[i].length() + 1;
				}
			}

			concatenate_macro_body(body);

			result = result.substr(0, index) + " " + body + " " + result.substr(args_end + 1);
		}
		else {
			concatenate_macro_body(body);

			result =
				result.substr(0, index) + " " + body + " " + result.substr(index + key.length());
		}

		r_expanded = result;
		return true;
	}

	return false;
}

bool ShaderPreprocessor::find_match(
	const String& p_string, const String& p_value, int& r_index, int& r_index_start)
{
	// Looks for value in string and then determines if the boundaries
	// are non-word characters. This method semi-emulates \b in regex.
	r_index = p_string.find(p_value, r_index_start);
	while (r_index > -1) {
		if (r_index > 0) {
			if (is_char_word(p_string[r_index - 1])) {
				r_index_start = r_index + 1;
				r_index = p_string.find(p_value, r_index_start);
				continue;
			}
		}

		if (r_index + p_value.length() < p_string.length()) {
			if (is_char_word(p_string[r_index + p_value.length()])) {
				r_index_start = r_index + p_value.length() + 1;
				r_index = p_string.find(p_value, r_index_start);
				continue;
			}
		}

		// Return and shift index start automatically for next call.
		r_index_start = r_index + p_value.length() + 1;
		return true;
	}

	return false;
}

void ShaderPreprocessor::concatenate_macro_body(String& r_body)
{
	int index_start = r_body.find("##");
	while (index_start > -1) {
		int index_end = index_start + 2; // First character after ##.
		// The macro was checked during creation so this should never happen.
		ERR_FAIL_INDEX(index_end, r_body.size());

		// If there more than two # in a row, then it's not a concatenation.
		bool is_concat = true;
		while (index_end <= r_body.length() && r_body[index_end] == '#') {
			index_end++;
			is_concat = false;
		}
		if (!is_concat) {
			index_start = r_body.find("##", index_end);
			continue;
		}

		// Skip whitespace after ##.
		while (index_end < r_body.length() && is_char_space(r_body[index_end])) {
			index_end++;
		}

		// Skip whitespace before ##.
		while (index_start >= 1 && is_char_space(r_body[index_start - 1])) {
			index_start--;
		}

		r_body = r_body.substr(0, index_start) + r_body.substr(index_end);

		index_start = r_body.find("##", index_start);
	}
}

String ShaderPreprocessor::next_directive(
	Tokenizer* p_tokenizer, const Vector<String>& p_directives)
{
	const int line = p_tokenizer->get_line();
	int nesting = 0;

	while (true) {
		p_tokenizer->advance('#');

		String id = p_tokenizer->peek_identifier();
		if (id.is_empty()) {
			break;
		}

		if (nesting == 0) {
			for (int i = 0; i < p_directives.size(); i++) {
				if (p_directives[i] == id) {
					p_tokenizer->backtrack('#');
					return id;
				}
			}
		}

		if (id == "ifdef" || id == "ifndef" || id == "if") {
			nesting++;
		}
		else if (id == "endif") {
			nesting--;
		}
	}

	set_error(RTR("Can't find matching branch directive."), line);
	return "";
}

void ShaderPreprocessor::add_to_output(const String& p_str)
{
	for (int i = 0; i < p_str.length(); i++) {
		output.push_back(p_str[i]);
	}
}

void ShaderPreprocessor::set_error(const String& p_error, int p_line)
{
	if (state->error.is_empty()) {
		state->error = p_error;
		FilePosition fp(state->current_filename, p_line + 1);
		state->include_positions.push_back(fp);
	}
}

ShaderPreprocessor::Define* ShaderPreprocessor::create_define(const String& p_body)
{
	ShaderPreprocessor::Define* define = memnew(Define);
	define->first.second = p_body;
	return define;
}

void ShaderPreprocessor::insert_builtin_define(String p_name, String p_value, State& p_state)
{
	Define* define = memnew(Define);
	define->second = true;
	define->first.second = p_value;
	p_state.defines[p_name] = define;
}

void ShaderPreprocessor::clear_state()
{
	if (state != nullptr) {
		for (const RBMap<String, Define*>::Element* E = state->defines.front(); E; E = E->next()) {
			memdelete(E->get());
		}
		state->defines.clear();
	}
	state = nullptr;
}

Error ShaderPreprocessor::preprocess(State* p_state, const String& p_code, String& r_result)
{
	output.clear();

	state = p_state;

	String error;
	int error_line = -1;
	String stripped = _shader_strip_comments(p_code, CURSOR, error, error_line);
	if (!error.is_empty()) {
		set_error(error, error_line);
		return FAILED;
	}

	// Track code hashes to prevent cyclic include.
	uint64_t code_hash = p_code.hash64();
	state->cyclic_include_hashes.push_back(code_hash);

	Tokenizer p_tokenizer(stripped);
	int last_size = 0;
	bool has_symbols_before_directive = false;

	while (true) {
		const Token& t = p_tokenizer.get_token();

		if (t.first == 0) {
			break;
		}

		// Add autogenerated tokens if there are any.
		p_tokenizer.get_and_clear_generated(&output);

		if (state->disabled) {
			// Preprocessor was disabled.
			// Read the rest of the file into the output.
			output.push_back(t.first);
			continue;
		}

		if (t.first == '#') {
			if (has_symbols_before_directive) {
				set_error(RTR("Invalid symbols placed before directive."), p_tokenizer.get_line());
				state->cyclic_include_hashes.erase(code_hash); // Remove this hash.
				return FAILED;
			}
			process_directive(&p_tokenizer);
		}
		else {
			if (is_char_end(t.first)) {
				expand_output_macros(last_size, p_tokenizer.get_line());
				last_size = output.size();
				has_symbols_before_directive = false;
			}
			else if (!is_char_space(t.first)) {
				has_symbols_before_directive = true;
			}
			output.push_back(t.first);
		}

		if (!state->error.is_empty()) {
			state->cyclic_include_hashes.erase(code_hash); // Remove this hash.
			return FAILED;
		}
	}
	state->cyclic_include_hashes.erase(code_hash); // Remove this hash.

	if (!state->disabled) {
		if (state->condition_depth != 0) {
			set_error(RTR("Unmatched conditional statement."), p_tokenizer.line);
			return FAILED;
		}

		expand_output_macros(last_size, p_tokenizer.get_line());
	}

	r_result = vector_to_string(output);

	return OK;
}

void ShaderPreprocessor::get_keyword_list(
	List<String>* r_keywords, bool p_include_shader_keywords, bool p_ignore_context_keywords)
{
	r_keywords->push_back("define");
	if (!p_ignore_context_keywords) {
		r_keywords->push_back("defined");
	}
	r_keywords->push_back("elif");
	if (p_include_shader_keywords) {
		r_keywords->push_back(
		"else");
	}
	r_keywords->push_back("endif");
	r_keywords->push_back("error");
	if (p_include_shader_keywords) {
		r_keywords->push_back("if");
	}
	r_keywords->push_back("ifdef");
	r_keywords->push_back("ifndef");
	r_keywords->push_back("include");
	r_keywords->push_back("pragma");
	r_keywords->push_back("undef");
}

void ShaderPreprocessor::get_pragma_list(List<String>* r_pragmas)
{
	r_pragmas->push_back("disable_preprocessor");
}

void ShaderPreprocessor::process_if(ShaderPreprocessor::Tokenizer* p_tokenizer) {}

void ShaderPreprocessor::process_elif(ShaderPreprocessor::Tokenizer* p_tokenizer) {}

const HashMap<String, ShaderLanguage::FunctionInfo>& ShaderTypes::get_functions(
	RSE::ShaderMode p_mode)
{
	return shader_modes[p_mode].functions;
}

const Vector<ShaderLanguage::ModeInfo>& ShaderTypes::get_modes(RSE::ShaderMode p_mode)
{
	return shader_modes[p_mode].modes;
}

const Vector<ShaderLanguage::ModeInfo>& ShaderTypes::get_stencil_modes(RSE::ShaderMode p_mode)
{
	return shader_modes[p_mode].stencil_modes;
}

const HashSet<String>& ShaderTypes::get_types() { return shader_types; }

const List<String>& ShaderTypes::get_types_list() { return shader_types_list; }

static ShaderLanguage::BuiltInInfo constt(ShaderLanguage::DataType p_type)
{
	return ShaderLanguage::BuiltInInfo({p_type, true}, Vector<ShaderLanguage::Scalar>());
}

static ShaderLanguage::BuiltInInfo constvt(
	ShaderLanguage::DataType p_type, const Vector<ShaderLanguage::Scalar>& p_values)
{
	return ShaderLanguage::BuiltInInfo({p_type, true}, p_values);
}

void ShaderTypes::initialize()
{
	/*************** SPATIAL ***********************/

	ShaderLanguage::Scalar pi_scalar;
	pi_scalar.real = Math::PI;

	ShaderLanguage::Scalar tau_scalar;
	tau_scalar.real = Math::TAU;

	ShaderLanguage::Scalar e_scalar;
	e_scalar.real = Math::E;

	shader_modes[RSE::SHADER_SPATIAL].functions["global"].first.first["TIME"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SPATIAL].functions["global"].first.first["EXPOSURE"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SPATIAL].functions["global"].first.first["IN_SHADOW_PASS"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SPATIAL].functions["constants"].first.first["PI"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {pi_scalar});
	shader_modes[RSE::SHADER_SPATIAL].functions["constants"].first.first["TAU"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {tau_scalar});
	shader_modes[RSE::SHADER_SPATIAL].functions["constants"].first.first["E"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {e_scalar});
	shader_modes[RSE::SHADER_SPATIAL].functions["constants"].first.first["OUTPUT_IS_SRGB"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SPATIAL].functions["constants"].first.first["CLIP_SPACE_FAR"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SPATIAL].functions["constants"].first.first["IS_MULTIVIEW"] =
		constt(ShaderLanguage::TYPE_BOOL);

	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["VERTEX"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["NORMAL"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["TANGENT"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["BINORMAL"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["POSITION"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["UV"] =
		{{ShaderLanguage::TYPE_VEC2, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["UV2"] =
		{{ShaderLanguage::TYPE_VEC2, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["COLOR"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["POINT_SIZE"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["Z_CLIP_SCALE"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["INSTANCE_ID"] =
		constt(ShaderLanguage::TYPE_INT);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["INSTANCE_CUSTOM"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["VERTEX_ID"] =
		constt(ShaderLanguage::TYPE_INT);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["ROUGHNESS"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["BONE_INDICES"] =
		constt(ShaderLanguage::TYPE_UVEC4);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["BONE_WEIGHTS"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["CUSTOM0"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["CUSTOM1"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["CUSTOM2"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["CUSTOM3"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].second.first = false;
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].second.second = true;

	// builtins
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["MODEL_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["MODEL_NORMAL_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT3);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["VIEW_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["INV_VIEW_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["PROJECTION_MATRIX"] =
		{{ShaderLanguage::TYPE_MAT4, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["INV_PROJECTION_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["MODELVIEW_MATRIX"] =
		{{ShaderLanguage::TYPE_MAT4, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["MODELVIEW_NORMAL_MATRIX"] =
		{{ShaderLanguage::TYPE_MAT3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["VIEWPORT_SIZE"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["MAIN_CAM_INV_VIEW_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);

	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["NODE_POSITION_WORLD"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["CAMERA_POSITION_WORLD"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["CAMERA_DIRECTION_WORLD"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["CAMERA_VISIBLE_LAYERS"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["NODE_POSITION_VIEW"] =
		constt(ShaderLanguage::TYPE_VEC3);

	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["VIEW_INDEX"] =
		constt(ShaderLanguage::TYPE_INT);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["VIEW_MONO_LEFT"] =
		constt(ShaderLanguage::TYPE_INT);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["VIEW_RIGHT"] =
		constt(ShaderLanguage::TYPE_INT);
	shader_modes[RSE::SHADER_SPATIAL].functions["vertex"].first.first["EYE_OFFSET"] =
		constt(ShaderLanguage::TYPE_VEC3);

	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["VERTEX"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["LIGHT_VERTEX"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["FRAGCOORD"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["FRONT_FACING"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["NORMAL"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["TANGENT"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["BINORMAL"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["VIEW"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["NORMAL_MAP"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["NORMAL_MAP_DEPTH"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["BENT_NORMAL_MAP"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["UV"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["UV2"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["COLOR"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["ALBEDO"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["PREMUL_ALPHA_FACTOR"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["ALPHA"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["METALLIC"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["SPECULAR"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["ROUGHNESS"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["RIM"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["RIM_TINT"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["CLEARCOAT"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["CLEARCOAT_ROUGHNESS"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["ANISOTROPY"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["ANISOTROPY_FLOW"] =
		{{ShaderLanguage::TYPE_VEC2, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["SSS_STRENGTH"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["SSS_TRANSMITTANCE_COLOR"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["SSS_TRANSMITTANCE_DEPTH"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["SSS_TRANSMITTANCE_BOOST"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["BACKLIGHT"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["AO"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["AO_LIGHT_AFFECT"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["EMISSION"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["DEPTH"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["SCREEN_UV"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["POINT_COORD"] =
		constt(ShaderLanguage::TYPE_VEC2);

	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["NODE_POSITION_WORLD"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["CAMERA_POSITION_WORLD"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["CAMERA_DIRECTION_WORLD"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["CAMERA_VISIBLE_LAYERS"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["NODE_POSITION_VIEW"] =
		constt(ShaderLanguage::TYPE_VEC3);

	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["VIEW_INDEX"] =
		constt(ShaderLanguage::TYPE_INT);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["VIEW_MONO_LEFT"] =
		constt(ShaderLanguage::TYPE_INT);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["VIEW_RIGHT"] =
		constt(ShaderLanguage::TYPE_INT);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["EYE_OFFSET"] =
		constt(ShaderLanguage::TYPE_VEC3);

	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["MODEL_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["MODEL_NORMAL_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT3);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["VIEW_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["INV_VIEW_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["PROJECTION_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["INV_PROJECTION_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["VIEWPORT_SIZE"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["FOG"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}}; // TODO consider adding to light shader
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["RADIANCE"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["IRRADIANCE"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].second.first = true;
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].second.second = true;

	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["ALPHA_SCISSOR_THRESHOLD"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["ALPHA_HASH_SCALE"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["ALPHA_ANTIALIASING_EDGE"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["fragment"].first.first["ALPHA_TEXTURE_COORDINATE"] =
		{{ShaderLanguage::TYPE_VEC2, false}, {}};

	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["MODEL_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["VIEW_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["INV_VIEW_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["PROJECTION_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["INV_PROJECTION_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["VIEWPORT_SIZE"] =
		constt(ShaderLanguage::TYPE_VEC2);

	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["FRAGCOORD"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["NORMAL"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["UV"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["UV2"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["VIEW"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["SPECULAR_AMOUNT"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["LIGHT"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["LIGHT_COLOR"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["LIGHT_IS_DIRECTIONAL"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["LIGHT_IS_AREA"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SPATIAL]
		.functions["light"]
		.first.first["LIGHT_AREA_DIFFUSE_MULTIPLIER"] = constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL]
		.functions["light"]
		.first.first["LIGHT_AREA_SPECULAR_MULTIPLIER"] = constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["ATTENUATION"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["ALBEDO"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["BACKLIGHT"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["METALLIC"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["ROUGHNESS"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["DIFFUSE_LIGHT"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["SPECULAR_LIGHT"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["ALPHA"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].first.first["SCREEN_UV"] =
		constt(ShaderLanguage::TYPE_VEC2);

	shader_modes[RSE::SHADER_SPATIAL].functions["light"].second.first = true;
	shader_modes[RSE::SHADER_SPATIAL].functions["light"].second.second = true;

	// spatial render modes
	{
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back(
			{PNAME("blend"), {"mix", "add", "sub", "mul", "premul_alpha"}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back(
			{PNAME("depth_draw"), {"opaque", "always", "never"}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("depth_prepass_alpha"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back(
			{PNAME("depth_test"), {"default", "disabled", "inverted"}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("sss_mode_skin"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back(
			{PNAME("cull"), {"back", "front", "disabled"}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("unshaded"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("wireframe"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back(
			{PNAME("diffuse"), {"lambert", "lambert_wrap", "burley", "toon"}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back(
			{PNAME("specular"), {"schlick_ggx", "toon", "disabled"}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("skip_vertex_transform"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("world_vertex_coords"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("ensure_correct_normals"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("shadows_disabled"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("ambient_light_disabled"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("shadow_to_opacity"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("vertex_lighting"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("particle_trails"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("alpha_to_coverage"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("alpha_to_coverage_and_one"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("debug_shadow_splits"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("fog_disabled"), {}});
		shader_modes[RSE::SHADER_SPATIAL].modes.push_back({PNAME("specular_occlusion_disabled"), {}});
		shader_modes[RSE::SHADER_SPATIAL].stencil_modes.push_back({PNAME("read"), {}});
		shader_modes[RSE::SHADER_SPATIAL].stencil_modes.push_back({PNAME("write"), {}});
		shader_modes[RSE::SHADER_SPATIAL].stencil_modes.push_back({PNAME("write_depth_fail"), {}});
		shader_modes[RSE::SHADER_SPATIAL].stencil_modes.push_back(
			{PNAME("compare"), {"always", "less", "equal", "less_or_equal", "greater", "not_equal",
								   "greater_or_equal"}});
	}

	/************ CANVAS ITEM **************************/

	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["global"].first.first["TIME"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["constants"].first.first["PI"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {pi_scalar});
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["constants"].first.first["TAU"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {tau_scalar});
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["constants"].first.first["E"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {e_scalar});

	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["VERTEX"] =
		{{ShaderLanguage::TYPE_VEC2, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["UV"] =
		{{ShaderLanguage::TYPE_VEC2, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["COLOR"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["POINT_SIZE"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};

	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["MODEL_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["CANVAS_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["SCREEN_MATRIX"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["INSTANCE_CUSTOM"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["INSTANCE_ID"] =
		constt(ShaderLanguage::TYPE_INT);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["VERTEX_ID"] =
		constt(ShaderLanguage::TYPE_INT);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["AT_LIGHT_PASS"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["TEXTURE_PIXEL_SIZE"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["CUSTOM0"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].first.first["CUSTOM1"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].second.first = false;
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["vertex"].second.second = true;

	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["VERTEX"] =
		{{ShaderLanguage::TYPE_VEC2, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["SHADOW_VERTEX"] =
		{{ShaderLanguage::TYPE_VEC2, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["LIGHT_VERTEX"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["FRAGCOORD"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["NORMAL"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["NORMAL_MAP"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["NORMAL_MAP_DEPTH"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["UV"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["COLOR"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["TEXTURE"] =
		constt(ShaderLanguage::TYPE_SAMPLER2D);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["TEXTURE_PIXEL_SIZE"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["NORMAL_TEXTURE"] =
		constt(ShaderLanguage::TYPE_SAMPLER2D);
	shader_modes[RSE::SHADER_CANVAS_ITEM]
		.functions["fragment"]
		.first.first["SPECULAR_SHININESS_TEXTURE"] = constt(ShaderLanguage::TYPE_SAMPLER2D);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["SPECULAR_SHININESS"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["SCREEN_UV"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["REGION_RECT"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["SCREEN_PIXEL_SIZE"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["POINT_COORD"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.first["AT_LIGHT_PASS"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].second.first = true;
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].second.second = true;

	{
		ShaderLanguage::StageFunctionInfo func;
		func.second.second = "vertex";
		func.first.push_back(
			Pair<String, ShaderLanguage::DataType>("sdf_pos", ShaderLanguage::TYPE_VEC2));
		func.second.first = ShaderLanguage::TYPE_FLOAT; // whether it could emit
		shader_modes[RSE::SHADER_CANVAS_ITEM].functions["fragment"].first.second["texture_sdf"] =
			func;
		shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.second["texture_sdf"] =
			func;
		func.second.first = ShaderLanguage::TYPE_VEC2; // whether it could emit
		shader_modes[RSE::SHADER_CANVAS_ITEM]
			.functions["fragment"]
			.first.second["sdf_to_screen_uv"] = func;
		shader_modes[RSE::SHADER_CANVAS_ITEM]
			.functions["light"]
			.first.second["sdf_to_screen_uv"] = func;
		shader_modes[RSE::SHADER_CANVAS_ITEM]
			.functions["fragment"]
			.first.second["texture_sdf_normal"] = func;
		shader_modes[RSE::SHADER_CANVAS_ITEM]
			.functions["light"]
			.first.second["texture_sdf_normal"] = func;
	}

	{
		ShaderLanguage::StageFunctionInfo func;
		func.second.second = "vertex";
		func.first.push_back(
			Pair<String, ShaderLanguage::DataType>("uv", ShaderLanguage::TYPE_VEC2));
		func.second.first = ShaderLanguage::TYPE_VEC2; // whether it could emit
		shader_modes[RSE::SHADER_CANVAS_ITEM]
			.functions["fragment"]
			.first.second["screen_uv_to_sdf"] = func;
		shader_modes[RSE::SHADER_CANVAS_ITEM]
			.functions["light"]
			.first.second["screen_uv_to_sdf"] = func;
	}

	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["FRAGCOORD"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["NORMAL"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["COLOR"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["UV"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["SPECULAR_SHININESS"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["LIGHT_COLOR"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["LIGHT_POSITION"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["LIGHT_DIRECTION"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["LIGHT_ENERGY"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["LIGHT_IS_DIRECTIONAL"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["LIGHT_VERTEX"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["LIGHT"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["SHADOW_MODULATE"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["SCREEN_UV"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["TEXTURE"] =
		constt(ShaderLanguage::TYPE_SAMPLER2D);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["TEXTURE_PIXEL_SIZE"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].first.first["POINT_COORD"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].second.first = true;
	shader_modes[RSE::SHADER_CANVAS_ITEM].functions["light"].second.second = true;

	// canvasitem render modes
	{
		shader_modes[RSE::SHADER_CANVAS_ITEM].modes.push_back({PNAME("skip_vertex_transform"), {}});
		shader_modes[RSE::SHADER_CANVAS_ITEM].modes.push_back(
			{PNAME("blend"), {"mix", "add", "sub", "mul", "premul_alpha", "disabled"}});
		shader_modes[RSE::SHADER_CANVAS_ITEM].modes.push_back({PNAME("unshaded"), {}});
		shader_modes[RSE::SHADER_CANVAS_ITEM].modes.push_back({PNAME("light_only"), {}});
		shader_modes[RSE::SHADER_CANVAS_ITEM].modes.push_back({PNAME("world_vertex_coords"), {}});
	}

	/************ PARTICLES **************************/

	shader_modes[RSE::SHADER_PARTICLES].functions["global"].first.first["TIME"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_PARTICLES].functions["constants"].first.first["PI"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {pi_scalar});
	shader_modes[RSE::SHADER_PARTICLES].functions["constants"].first.first["TAU"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {tau_scalar});
	shader_modes[RSE::SHADER_PARTICLES].functions["constants"].first.first["E"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {e_scalar});

	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["COLOR"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["VELOCITY"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["MASS"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["ACTIVE"] =
		{{ShaderLanguage::TYPE_BOOL, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["CUSTOM"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["USERDATA1"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["USERDATA2"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["USERDATA3"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["USERDATA4"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["USERDATA5"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["USERDATA6"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["TRANSFORM"] =
		{{ShaderLanguage::TYPE_MAT4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["LIFETIME"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["DELTA"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["NUMBER"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["INDEX"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["EMISSION_TRANSFORM"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["EMITTER_VELOCITY"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["INTERPOLATE_TO_END"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["RANDOM_SEED"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["FLAG_EMIT_POSITION"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["FLAG_EMIT_ROT_SCALE"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["FLAG_EMIT_VELOCITY"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["FLAG_EMIT_COLOR"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["FLAG_EMIT_CUSTOM"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["RESTART_POSITION"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["RESTART_ROT_SCALE"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["RESTART_VELOCITY"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["RESTART_COLOR"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["RESTART_CUSTOM"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.first["AMOUNT_RATIO"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_PARTICLES].functions["start"].second.second = true;

	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["COLOR"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["VELOCITY"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["MASS"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["ACTIVE"] =
		{{ShaderLanguage::TYPE_BOOL, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["RESTART"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["CUSTOM"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["USERDATA1"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["USERDATA2"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["USERDATA3"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["USERDATA4"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["USERDATA5"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["USERDATA6"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["TRANSFORM"] =
		{{ShaderLanguage::TYPE_MAT4, false}, {}};
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["LIFETIME"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["DELTA"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["NUMBER"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["INDEX"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["EMISSION_TRANSFORM"] =
		constt(ShaderLanguage::TYPE_MAT4);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["EMITTER_VELOCITY"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["INTERPOLATE_TO_END"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["RANDOM_SEED"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["FLAG_EMIT_POSITION"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["FLAG_EMIT_ROT_SCALE"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["FLAG_EMIT_VELOCITY"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["FLAG_EMIT_COLOR"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["FLAG_EMIT_CUSTOM"] =
		constt(ShaderLanguage::TYPE_UINT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["COLLIDED"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["COLLISION_NORMAL"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["COLLISION_DEPTH"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["ATTRACTOR_FORCE"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].first.first["AMOUNT_RATIO"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_PARTICLES].functions["process"].second.second = true;

	{
		ShaderLanguage::StageFunctionInfo emit_vertex_func;
		emit_vertex_func.first.push_back(
			Pair<String, ShaderLanguage::DataType>("xform", ShaderLanguage::TYPE_MAT4));
		emit_vertex_func.first.push_back(
			Pair<String, ShaderLanguage::DataType>("velocity", ShaderLanguage::TYPE_VEC3));
		emit_vertex_func.first.push_back(
			Pair<String, ShaderLanguage::DataType>("color", ShaderLanguage::TYPE_VEC4));
		emit_vertex_func.first.push_back(
			Pair<String, ShaderLanguage::DataType>("custom", ShaderLanguage::TYPE_VEC4));
		emit_vertex_func.first.push_back(
			Pair<String, ShaderLanguage::DataType>("flags", ShaderLanguage::TYPE_UINT));
		emit_vertex_func.second.first = ShaderLanguage::TYPE_BOOL; // whether it could emit
		shader_modes[RSE::SHADER_PARTICLES].functions["start"].first.second["emit_subparticle"] =
			emit_vertex_func;
		shader_modes[RSE::SHADER_PARTICLES]
			.functions["process"]
			.first.second["emit_subparticle"] = emit_vertex_func;
	}

	// particles render modes
	{
		shader_modes[RSE::SHADER_PARTICLES].modes.push_back({PNAME("collision_use_scale"), {}});
		shader_modes[RSE::SHADER_PARTICLES].modes.push_back({PNAME("disable_force"), {}});
		shader_modes[RSE::SHADER_PARTICLES].modes.push_back({PNAME("disable_velocity"), {}});
		shader_modes[RSE::SHADER_PARTICLES].modes.push_back({PNAME("keep_data"), {}});
	}

	/************ SKY **************************/

	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["TIME"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SKY].functions["constants"].first.first["PI"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {pi_scalar});
	shader_modes[RSE::SHADER_SKY].functions["constants"].first.first["TAU"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {tau_scalar});
	shader_modes[RSE::SHADER_SKY].functions["constants"].first.first["E"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {e_scalar});
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["POSITION"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["RADIANCE"] =
		constt(ShaderLanguage::TYPE_SAMPLERCUBE);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["AT_HALF_RES_PASS"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["AT_QUARTER_RES_PASS"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["AT_CUBEMAP_PASS"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT0_ENABLED"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT0_DIRECTION"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT0_ENERGY"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT0_COLOR"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT0_SIZE"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT1_ENABLED"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT1_DIRECTION"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT1_ENERGY"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT1_COLOR"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT1_SIZE"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT2_ENABLED"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT2_DIRECTION"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT2_ENERGY"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT2_COLOR"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT2_SIZE"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT3_ENABLED"] =
		constt(ShaderLanguage::TYPE_BOOL);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT3_DIRECTION"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT3_ENERGY"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT3_COLOR"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SKY].functions["global"].first.first["LIGHT3_SIZE"] =
		constt(ShaderLanguage::TYPE_FLOAT);

	shader_modes[RSE::SHADER_SKY].functions["sky"].first.first["COLOR"] = {{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_SKY].functions["sky"].first.first["ALPHA"] = {{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_SKY].functions["sky"].first.first["EYEDIR"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_SKY].functions["sky"].first.first["SCREEN_UV"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_SKY].functions["sky"].first.first["FRAGCOORD"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SKY].functions["sky"].first.first["SKY_COORDS"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_SKY].functions["sky"].first.first["HALF_RES_COLOR"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SKY].functions["sky"].first.first["QUARTER_RES_COLOR"] =
		constt(ShaderLanguage::TYPE_VEC4);
	shader_modes[RSE::SHADER_SKY].functions["sky"].first.first["FOG"] = {{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_SKY].functions["sky"].second.second = true;

	// sky render modes
	{
		shader_modes[RSE::SHADER_SKY].modes.push_back({PNAME("use_half_res_pass"), {}});
		shader_modes[RSE::SHADER_SKY].modes.push_back({PNAME("use_quarter_res_pass"), {}});
		shader_modes[RSE::SHADER_SKY].modes.push_back({PNAME("disable_fog"), {}});
		shader_modes[RSE::SHADER_SKY].modes.push_back({PNAME("use_debanding"), {}});
	}

	/************ FOG **************************/

	shader_modes[RSE::SHADER_FOG].functions["global"].first.first["TIME"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_FOG].functions["constants"].first.first["PI"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {pi_scalar});
	shader_modes[RSE::SHADER_FOG].functions["constants"].first.first["TAU"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {tau_scalar});
	shader_modes[RSE::SHADER_FOG].functions["constants"].first.first["E"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {e_scalar});

	shader_modes[RSE::SHADER_FOG].functions["fog"].first.first["WORLD_POSITION"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_FOG].functions["fog"].first.first["OBJECT_POSITION"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_FOG].functions["fog"].first.first["UVW"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_FOG].functions["fog"].first.first["SIZE"] =
		constt(ShaderLanguage::TYPE_VEC3);
	shader_modes[RSE::SHADER_FOG].functions["fog"].first.first["SDF"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_FOG].functions["fog"].first.first["ALBEDO"] = {{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_FOG].functions["fog"].first.first["DENSITY"] =
		{{ShaderLanguage::TYPE_FLOAT, false}, {}};
	shader_modes[RSE::SHADER_FOG].functions["fog"].first.first["EMISSION"] =
		{{ShaderLanguage::TYPE_VEC3, false}, {}};
	shader_modes[RSE::SHADER_FOG].functions["fog"].second.second = true;

	/************ TEXTURE_BLIT **************************/

	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["global"].first.first["TIME"] =
		constt(ShaderLanguage::TYPE_FLOAT);
	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["constants"].first.first["PI"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {pi_scalar});
	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["constants"].first.first["TAU"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {tau_scalar});
	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["constants"].first.first["E"] =
		constvt(ShaderLanguage::TYPE_FLOAT, {e_scalar});

	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["blit"].first.first["FRAGCOORD"] =
		constt(ShaderLanguage::TYPE_VEC4);

	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["blit"].first.first["UV"] =
		constt(ShaderLanguage::TYPE_VEC2);
	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["blit"].first.first["MODULATE"] =
		constt(ShaderLanguage::TYPE_VEC4);

	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["blit"].first.first["COLOR0"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["blit"].first.first["COLOR1"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["blit"].first.first["COLOR2"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};
	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["blit"].first.first["COLOR3"] =
		{{ShaderLanguage::TYPE_VEC4, false}, {}};

	shader_modes[RSE::SHADER_TEXTURE_BLIT].functions["blit"].second.second = true;

	// Texture Blit Modes
	{
		shader_modes[RSE::SHADER_TEXTURE_BLIT].modes.push_back(
			{PNAME("blend"), {"mix", "add", "sub", "mul", "disabled"}});
	}

	// Must be kept in sync with the Shader::Mode enum.
	shader_types_list.push_back("spatial");
	shader_types_list.push_back("canvas_item");
	shader_types_list.push_back("particles");
	shader_types_list.push_back("sky");
	shader_types_list.push_back("fog");
	shader_types_list.push_back("texture_blit");
	DEV_ASSERT(shader_types_list.size() == Shader::MODE_MAX);

	for (const String& type : shader_types_list) {
		shader_types.insert(type);
	}
}

void ShaderTypes::finalize()
{
    shader_modes.clear();
    shader_types.clear();
    shader_types_list.clear();
}

#ifdef DEBUG_ENABLED

ShaderWarning::Code ShaderWarning::get_code() const { return code; }

int ShaderWarning::get_line() const { return line; }

const String& ShaderWarning::get_subject() const { return subject; }

String ShaderWarning::get_message() const
{
	switch (code) {
	case FLOAT_COMPARISON:
		return vformat(RTR(
			"Direct floating-point comparison (this may not evaluate to `true` as you expect). "
			"Instead, use `abs(a - b) < 0.0001` for an approximate but predictable comparison."));
	case UNUSED_CONSTANT:
		return vformat(RTR("The const '%s' is declared but never used."), subject);
	case UNUSED_FUNCTION:
		return vformat(RTR("The function '%s' is declared but never used."), subject);
	case UNUSED_STRUCT:
		return vformat(RTR("The struct '%s' is declared but never used."), subject);
	case UNUSED_UNIFORM:
		return vformat(RTR("The uniform '%s' is declared but never used."), subject);
	case UNUSED_VARYING:
		return vformat(RTR("The varying '%s' is declared but never used."), subject);
	case UNUSED_LOCAL_VARIABLE:
		return vformat(RTR("The local variable '%s' is declared but never used."), subject);
	case FORMATTING_ERROR:
		return subject;
	case MAGIC_POSITION_WRITE:
		return vformat(RTR(
			"You are attempting to assign the VERTEX position in model space to the vertex "
			"POSITION in clip space. The definition of clip space changed in version 4.3, so if "
			"this code was written prior to 4.3, it will not continue to work. Consider specifying "
			"the clip space z-component directly i.e. use `vec4(VERTEX.xy, 1.0, 1.0)`."));
	default:
		break;
	}
	return String();
}

String ShaderWarning::get_name() const { return get_name_from_code(code); }

String ShaderWarning::get_name_from_code(Code p_code)
{
	ERR_FAIL_INDEX_V(p_code, WARNING_MAX, String());

	static const char* names[] = {
		PNAME("FLOAT_COMPARISON"),
		PNAME("UNUSED_CONSTANT"),
		PNAME("UNUSED_FUNCTION"),
		PNAME("UNUSED_STRUCT"),
		PNAME("UNUSED_UNIFORM"),
		PNAME("UNUSED_VARYING"),
		PNAME("UNUSED_LOCAL_VARIABLE"),
		PNAME("FORMATTING_ERROR"),
		PNAME("DEVICE_LIMIT_EXCEEDED"),
		PNAME("MAGIC_POSITION_WRITE"),
	};

	static_assert(std_size(names) == WARNING_MAX,
		"Amount of warning types don't match the amount of warning names.");

	return names[(int)p_code];
}

ShaderWarning::Code ShaderWarning::get_code_from_name(const String& p_name)
{
	for (int i = 0; i < WARNING_MAX; i++) {
		if (get_name_from_code((Code)i) == p_name) {
			return (Code)i;
		}
	}

	ERR_FAIL_V_MSG(WARNING_MAX, "Invalid shader warning name: " + p_name);
}

static HashMap<int, uint32_t>* code_to_flags_map = nullptr;

static void init_code_to_flags_map()
{
	code_to_flags_map = memnew((HashMap<int, uint32_t>));
	code_to_flags_map->insert(
		ShaderWarning::FLOAT_COMPARISON, ShaderWarning::FLOAT_COMPARISON_FLAG);
	code_to_flags_map->insert(ShaderWarning::UNUSED_CONSTANT, ShaderWarning::UNUSED_CONSTANT_FLAG);
	code_to_flags_map->insert(ShaderWarning::UNUSED_FUNCTION, ShaderWarning::UNUSED_FUNCTION_FLAG);
	code_to_flags_map->insert(ShaderWarning::UNUSED_STRUCT, ShaderWarning::UNUSED_STRUCT_FLAG);
	code_to_flags_map->insert(ShaderWarning::UNUSED_UNIFORM, ShaderWarning::UNUSED_UNIFORM_FLAG);
	code_to_flags_map->insert(ShaderWarning::UNUSED_VARYING, ShaderWarning::UNUSED_VARYING_FLAG);
	code_to_flags_map->insert(
		ShaderWarning::UNUSED_LOCAL_VARIABLE, ShaderWarning::UNUSED_LOCAL_VARIABLE_FLAG);
	code_to_flags_map->insert(
		ShaderWarning::FORMATTING_ERROR, ShaderWarning::FORMATTING_ERROR_FLAG);
	code_to_flags_map->insert(
		ShaderWarning::DEVICE_LIMIT_EXCEEDED, ShaderWarning::DEVICE_LIMIT_EXCEEDED_FLAG);
	code_to_flags_map->insert(
		ShaderWarning::MAGIC_POSITION_WRITE, ShaderWarning::MAGIC_POSITION_WRITE_FLAG);
}

ShaderWarning::CodeFlags ShaderWarning::get_flags_from_codemap(const HashMap<Code, bool>& p_map)
{
	uint32_t result = 0U;

	if (code_to_flags_map == nullptr) {
		init_code_to_flags_map();
	}

	for (const KeyValue<Code, bool>& E : p_map) {
		if (E.value) {
			ERR_FAIL_COND_V(!code_to_flags_map->has((int)E.key), ShaderWarning::NONE_FLAG);
			result |= (*code_to_flags_map)[(int)E.key];
		}
	}
	return (CodeFlags)result;
}

#endif // DEBUG_ENABLED

HashMap<String, String> ShaderIncludeDB::built_in_includes;

void ShaderIncludeDB::register_built_in_include_file(
	const String& p_filename, const String& p_shader_code)
{
	built_in_includes[p_filename] = p_shader_code;
}

PackedStringArray ShaderIncludeDB::list_built_in_include_files()
{
	PackedStringArray ret;

	for (const KeyValue<String, String>& e : built_in_includes) {
		ret.push_back(e.key);
	}

	return ret;
}

bool ShaderIncludeDB::has_built_in_include_file(const String& p_filename)
{
	return built_in_includes.has(p_filename);
}

String ShaderIncludeDB::get_built_in_include_file(const String& p_filename)
{
	const String* ptr = built_in_includes.getptr(p_filename);

	return ptr ? *ptr : String();
}

String ShaderIncludeDB::parse_include_files(const String& p_code)
{
	// Prevent needless processing if we don't have any includes.
	if (p_code.find("#include ") == -1) {
		return p_code;
	}

	const String include = "#include ";
	String parsed_code;

	Vector<String> lines = p_code.split("\n");
	int line_count = lines.size();
	for (int i = 0; i < line_count; i++) {
		const String& l = lines[i];

		if (l.begins_with(include)) {
			String include_file = l.replace(include, "").strip_edges();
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
						// Just add it back in, this will cause a compile error to alert the user.
						parsed_code += l + "\n";
					}
				}
				else {
					// Include as is.
					parsed_code += l + "\n";
				}
			}
			else {
				// Include as is.
				parsed_code += l + "\n";
			}
		}
		else {
			// Include as is.
			parsed_code += l + "\n";
		}
	}

	return parsed_code;
}


#include "servers/display/display_server.h"

using namespace RendererRD;

void RendererRD::TextureStorage::CanvasTexture::clear_cache()
{
	info_cache[0] = CanvasTextureCache();
	info_cache[1] = CanvasTextureCache();
	if (invalidated_callback != nullptr) {
		invalidated_callback(false, invalidated_callback_userdata);
	}
}

RendererRD::TextureStorage::CanvasTexture::~CanvasTexture()
{
	if (invalidated_callback != nullptr) {
		invalidated_callback(true, invalidated_callback_userdata);
	}
}

void RendererRD::TextureStorage::Texture::cleanup()
{
	if (RD::texture_is_valid(rd_texture_srgb)) {
		// erase this first, as it's a dependency of the one below
		RD::free_rid(rd_texture_srgb);
	}
	if (RD::texture_is_valid(rd_texture)) {
		RD::free_rid(rd_texture);
	}
	memdelete(canvas_texture);
}

void RendererRD::TextureStorage::finalize()
{
	if (rt_sdf_shader_version.is_valid()) {
		rt_sdf_shader.version_free(rt_sdf_shader_version);
		rt_sdf_shader_version = RID();
	}

	free_decal_data();

	if (std::get<0>(decal_atlas).size()) {
		ERR_PRINT("Decal Atlas: " + itos(std::get<0>(decal_atlas).size()) +
				  " textures were not removed from the atlas.");
	}

	if (std::get<1>(decal_atlas).is_valid()) {
		RD::free_rid(std::get<1>(decal_atlas));
	}

	if (std::get<0>(area_light_atlas).size()) {
		ERR_PRINT("Area Light Atlas: " + itos(std::get<0>(area_light_atlas).size()) +
				  " textures were not removed from the atlas.");
	}

	if (std::get<1>(area_light_atlas).is_valid()) {
		RD::free_rid(std::get<1>(area_light_atlas));
	}

	// def textures
	for (int i = 0; i < DEFAULT_RD_TEXTURE_MAX; i++) {
		if (default_rd_textures[i].is_valid()) {
			RD::free_rid(default_rd_textures[i]);
		}
	}
}

void RendererRD::TextureStorage::_tex_blit_shader_initialize()
{
	{
		Vector<String> tex_blit_modes;
		tex_blit_modes.push_back("");											  // Only 1 Output
		tex_blit_modes.push_back("\n#define USE_OUTPUT1\n");					  // 2 Outputs
		tex_blit_modes.push_back("\n#define USE_OUTPUT1\n#define USE_OUTPUT2\n"); // 3 Outputs
		tex_blit_modes.push_back(
			"\n#define USE_OUTPUT1\n#define USE_OUTPUT2\n#define USE_OUTPUT3\n"); // 4 Outputs
		String global_defines;
		global_defines +=
			"\n#define SAMPLERS_BINDING_FIRST_INDEX " + itos(SAMPLERS_BINDING_FIRST_INDEX) + "\n";
		global_defines +=
			"#define MAX_GLOBAL_SHADER_UNIFORMS 256\n"; // TODO: this is arbitrary for now
		tex_blit_shader.initialize(tex_blit_modes, global_defines);
	}
	MaterialStorage::shader_set_data_request_function(
		MaterialStorage::SHADER_TYPE_TEXTURE_BLIT, MaterialStorage::_create_tex_blit_shader_funcs);
	MaterialStorage::material_set_data_request_function(MaterialStorage::SHADER_TYPE_TEXTURE_BLIT,
		MaterialStorage::_create_tex_blit_material_funcs);

	{
		// Setup TextureBlit compiler
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

		std::get<0>(actions)["TIME"] = "data.time";
		std::get<0>(actions)["PI"] = String::num(Math::PI);
		std::get<0>(actions)["TAU"] = String::num(Math::TAU);
		std::get<0>(actions)["E"] = String::num(Math::E);

		std::get<0>(actions)["FRAGCOORD"] = "gl_FragCoord";

		std::get<0>(actions)["UV"] = "uv";
		std::get<0>(actions)["MODULATE"] = "data.modulate";

		std::get<0>(actions)["COLOR0"] = "color0";
		std::get<0>(actions)["COLOR1"] = "color1";
		std::get<0>(actions)["COLOR2"] = "color2";
		std::get<0>(actions)["COLOR3"] = "color3";

		std::get<8>(actions) = "material.";
		std::get<6>(actions) = 1;
		std::get<7>(actions) = 1;

		tex_blit_shader_compiler.initialize(actions);
	}

	{
		// default material and shader for Texture Blit shader
		tex_blit_shader_default_shader = MaterialStorage::shader_allocate();
		MaterialStorage::shader_initialize(tex_blit_shader_default_shader);
		MaterialStorage::shader_set_code(tex_blit_shader_default_shader, R"(
// Default Texture Blit shader.

shader_type texture_blit;
render_mode blend_mix;

uniform sampler2D source_texture0 : hint_blit_source0;
uniform sampler2D source_texture1 : hint_blit_source1;
uniform sampler2D source_texture2 : hint_blit_source2;
uniform sampler2D source_texture3 : hint_blit_source3;

void blit() {
	// Copies from each whole source texture to a rect on each output texture.
	COLOR0 = texture(source_texture0, UV) * MODULATE;
	COLOR1 = texture(source_texture1, UV) * MODULATE;
	COLOR2 = texture(source_texture2, UV) * MODULATE;
	COLOR3 = texture(source_texture3, UV) * MODULATE;
}
)");
		tex_blit_shader_default_material = MaterialStorage::material_allocate();
		MaterialStorage::material_initialize(tex_blit_shader_default_material);
		MaterialStorage::material_set_shader(
			tex_blit_shader_default_material, tex_blit_shader_default_shader);
	}

	tex_blit_shader_initialized = true;
}

void RendererRD::TextureStorage::_tex_blit_shader_free()
{
	if (tex_blit_shader_initialized) {
		print_verbose("Freeing Default Tex_Blit Shader");
		MaterialStorage::material_free(tex_blit_shader_default_material);
		MaterialStorage::shader_free(tex_blit_shader_default_shader);
	}
}

bool RendererRD::TextureStorage::free(RID p_rid)
{
	if (owns_texture(p_rid)) {
		texture_free(p_rid);
		return true;
	}
	else if (owns_canvas_texture(p_rid)) {
		canvas_texture_free(p_rid);
		return true;
	}
	else if (owns_decal(p_rid)) {
		decal_free(p_rid);
		return true;
	}
	else if (owns_decal_instance(p_rid)) {
		decal_instance_free(p_rid);
		return true;
	}
	else if (owns_render_target(p_rid)) {
		render_target_free(p_rid);
		return true;
	}

	return false;
}

RID RendererRD::TextureStorage::canvas_texture_allocate()
{
	return canvas_texture_owner.allocate_rid();
}

void RendererRD::TextureStorage::canvas_texture_initialize(RID p_rid)
{
	canvas_texture_owner.initialize_rid(p_rid);
}

void RendererRD::TextureStorage::canvas_texture_free(RID p_rid)
{
	canvas_texture_owner.free(p_rid);
}

void RendererRD::TextureStorage::canvas_texture_set_channel(
	RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture)
{
	CanvasTexture* ct = canvas_texture_owner.get_or_null(p_canvas_texture);
	ERR_FAIL_NULL(ct);

	switch (p_channel) {
	case RSE::CANVAS_TEXTURE_CHANNEL_DIFFUSE: {
		ct->diffuse = p_texture;
	} break;
	case RSE::CANVAS_TEXTURE_CHANNEL_NORMAL: {
		ct->normal_map = p_texture;
	} break;
	case RSE::CANVAS_TEXTURE_CHANNEL_SPECULAR: {
		ct->specular = p_texture;
	} break;
	}
	ct->clear_cache();
}

void RendererRD::TextureStorage::canvas_texture_set_shading_parameters(
	RID p_canvas_texture, const Color& p_specular_color, float p_shininess)
{
	CanvasTexture* ct = canvas_texture_owner.get_or_null(p_canvas_texture);
	ERR_FAIL_NULL(ct);

	ct->specular_color.r = p_specular_color.r;
	ct->specular_color.g = p_specular_color.g;
	ct->specular_color.b = p_specular_color.b;
	ct->specular_color.a = p_shininess;
}

void RendererRD::TextureStorage::canvas_texture_set_texture_filter(
	RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter)
{
	CanvasTexture* ct = canvas_texture_owner.get_or_null(p_canvas_texture);
	ERR_FAIL_NULL(ct);

	ct->texture_filter = p_filter;
}

void RendererRD::TextureStorage::canvas_texture_set_texture_repeat(
	RID p_canvas_texture, RSE::CanvasItemTextureRepeat p_repeat)
{
	CanvasTexture* ct = canvas_texture_owner.get_or_null(p_canvas_texture);
	ERR_FAIL_NULL(ct);

	ct->texture_repeat = p_repeat;
}

RendererRD::TextureStorage::CanvasTextureInfo RendererRD::TextureStorage::canvas_texture_get_info(
	RID p_texture, RSE::CanvasItemTextureFilter p_base_filter,
	RSE::CanvasItemTextureRepeat p_base_repeat, bool p_use_srgb, bool p_texture_is_data)
{
	CanvasTexture* ct = nullptr;
	Texture* t = get_texture(p_texture);

	if (t) {
		// regular texture
		if (!t->canvas_texture) {
			t->canvas_texture = memnew(CanvasTexture);
			t->canvas_texture->diffuse = p_texture;
		}

		ct = t->canvas_texture;
		if (t->render_target) {
			t->render_target->was_used = true;
		}
	}
	else {
		ct = canvas_texture_owner.get_or_null(p_texture);
	}

	if (!ct) {
		return CanvasTextureInfo(); // invalid texture RID
	}

	RSE::CanvasItemTextureFilter filter =
		ct->texture_filter != RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT ? ct->texture_filter
																	  : p_base_filter;
	ERR_FAIL_COND_V(filter == RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT, CanvasTextureInfo());

	RSE::CanvasItemTextureRepeat repeat =
		ct->texture_repeat != RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT ? ct->texture_repeat
																	  : p_base_repeat;
	ERR_FAIL_COND_V(repeat == RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT, CanvasTextureInfo());

	CanvasTextureCache& ctc = ct->info_cache[int(p_use_srgb)];
	if (!RD::texture_is_valid(ctc[0]) || !RD::texture_is_valid(ctc[1]) ||
		!RD::texture_is_valid(ctc[2])) {
		{ // diffuse
			t = get_texture(ct->diffuse);
			if (!t) {
				ctc[0] = texture_rd_get_default(DEFAULT_RD_TEXTURE_WHITE);
				ct->size_cache = Size2i(1, 1);
			}
			else {
				ctc[0] = t->rd_texture_srgb.is_valid() && p_use_srgb && !p_texture_is_data
								  ? t->rd_texture_srgb
								  : t->rd_texture;
				ct->size_cache = Size2i(t->width_2d, t->height_2d);
				if (t->render_target) {
					t->render_target->was_used = true;
				}
			}
		}
		{ // normal
			t = get_texture(ct->normal_map);
			if (!t) {
				ctc[1] = texture_rd_get_default(DEFAULT_RD_TEXTURE_NORMAL);
				ct->use_normal_cache = false;
			}
			else {
				ctc[1] = t->rd_texture;
				ct->use_normal_cache = true;
				if (t->render_target) {
					t->render_target->was_used = true;
				}
			}
		}
		{ // specular
			t = get_texture(ct->specular);
			if (!t) {
				ctc[2] = texture_rd_get_default(DEFAULT_RD_TEXTURE_WHITE);
				ct->use_specular_cache = false;
			}
			else {
				ctc[2] = t->rd_texture;
				ct->use_specular_cache = true;
				if (t->render_target) {
					t->render_target->was_used = true;
				}
			}
		}
	}

	CanvasTextureInfo res;
	std::get<0>(res) = ctc[0];
	std::get<1>(res) = ctc[1];
	std::get<2>(res) = ctc[2];
	std::get<3>(res) = MaterialStorage::sampler_rd_get_default(filter, repeat);
	std::get<4>(res) = ct->size_cache;
	std::get<5>(res) = ct->specular_color;
	std::get<7>(res) = ct->use_normal_cache;
	std::get<8>(res) = ct->use_specular_cache;

	return res;
}

void RendererRD::TextureStorage::canvas_texture_set_invalidation_callback(
	RID p_canvas_texture, InvalidationCallback p_callback, void* p_userdata)
{
	CanvasTexture* ct = canvas_texture_owner.get_or_null(p_canvas_texture);
	if (!ct) {
		return;
	}

	ct->invalidated_callback = p_callback;
	ct->invalidated_callback_userdata = p_userdata;
}

RID RendererRD::TextureStorage::texture_allocate() { return texture_owner.allocate_rid(); }

void RendererRD::TextureStorage::texture_free(RID p_texture)
{
	Texture* t = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(t);
	ERR_FAIL_COND(t->is_render_target);

	t->cleanup();

	if (t->is_proxy && t->proxy_to.is_valid()) {
		Texture* proxy_to = texture_owner.get_or_null(t->proxy_to);
		if (proxy_to) {
			proxy_to->proxies.erase(p_texture);
		}
	}

	decal_atlas_remove_texture(p_texture);
	area_light_atlas_remove_texture(p_texture);

	for (int i = 0; i < t->proxies.size(); i++) {
		Texture* p = texture_owner.get_or_null(t->proxies[i]);
		ERR_CONTINUE(!p);
		p->proxy_to = RID();
		p->rd_texture = RID();
		p->rd_texture_srgb = RID();
	}

	texture_owner.free(p_texture);
}

void RendererRD::TextureStorage::texture_external_initialize(
	RID p_texture, int p_width, int p_height, uint64_t p_external_buffer)
{
}

void RendererRD::TextureStorage::texture_proxy_initialize(RID p_texture, RID p_base)
{
	Texture* tex = texture_owner.get_or_null(p_base);
	ERR_FAIL_NULL(tex);
	Texture proxy_tex = *tex;

	proxy_tex.rd_view.format_override = tex->rd_format;
	proxy_tex.rd_texture = RD::texture_create_shared(proxy_tex.rd_view, tex->rd_texture);
	if (proxy_tex.rd_texture_srgb.is_valid()) {
		proxy_tex.rd_view.format_override = tex->rd_format_srgb;
		proxy_tex.rd_texture_srgb = RD::texture_create_shared(proxy_tex.rd_view, tex->rd_texture);
	}
	proxy_tex.proxy_to = p_base;
	proxy_tex.is_render_target = false;
	proxy_tex.is_proxy = true;
	proxy_tex.proxies.clear();

	texture_owner.initialize_rid(p_texture, proxy_tex);

	tex->proxies.push_back(p_texture);
}

// Note: We make some big assumptions about format and usage. If developers need more control,
// they should use RD::texture_create_from_extension() instead.
RID RendererRD::TextureStorage::texture_create_from_native_handle(RSE::TextureType p_type,
	Image::Format p_format, uint64_t p_native_handle, int p_width, int p_height, int p_depth,
	int p_layers, RSE::TextureLayeredType p_layered_type)
{
	RDC::TextureType type;
	switch (p_type) {
	case RSE::TEXTURE_TYPE_2D:
		type = RDC::TEXTURE_TYPE_2D;
		break;

	case RSE::TEXTURE_TYPE_3D:
		type = RDC::TEXTURE_TYPE_3D;
		break;

	case RSE::TEXTURE_TYPE_LAYERED:
		if (p_layered_type == RSE::TEXTURE_LAYERED_2D_ARRAY) {
			type = RDC::TEXTURE_TYPE_2D_ARRAY;
		}
		else if (p_layered_type == RSE::TEXTURE_LAYERED_CUBEMAP) {
			type = RDC::TEXTURE_TYPE_CUBE;
		}
		else if (p_layered_type == RSE::TEXTURE_LAYERED_CUBEMAP_ARRAY) {
			type = RDC::TEXTURE_TYPE_CUBE_ARRAY;
		}
		else {
			// Arbitrary fallback.
			type = RDC::TEXTURE_TYPE_2D_ARRAY;
		}
		break;

	default:
		// Arbitrary fallback.
		type = RDC::TEXTURE_TYPE_2D;
	}

	// Only a rough conversion - see note above.
	RDC::DataFormat format;
	switch (p_format) {
	case Image::FORMAT_L8:
	case Image::FORMAT_R8:
		format = RDC::DATA_FORMAT_R8_UNORM;
		break;

	case Image::FORMAT_LA8:
	case Image::FORMAT_RG8:
		format = RDC::DATA_FORMAT_R8G8_UNORM;
		break;

	case Image::FORMAT_RGB8:
		format = RDC::DATA_FORMAT_R8G8B8_UNORM;
		break;

	case Image::FORMAT_RGBA8:
		format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		break;

	case Image::FORMAT_RGBA4444:
		format = RDC::DATA_FORMAT_B4G4R4A4_UNORM_PACK16;
		break;

	case Image::FORMAT_RGB565:
		format = RDC::DATA_FORMAT_B5G6R5_UNORM_PACK16;
		break;

	case Image::FORMAT_RF:
		format = RDC::DATA_FORMAT_R32_SFLOAT;
		break;

	case Image::FORMAT_RGF:
		format = RDC::DATA_FORMAT_R32G32_SFLOAT;
		break;

	case Image::FORMAT_RGBF:
		format = RDC::DATA_FORMAT_R32G32B32_SFLOAT;
		break;

	case Image::FORMAT_RGBAF:
		format = RDC::DATA_FORMAT_R32G32B32_SFLOAT;
		break;

	case Image::FORMAT_RH:
		format = RDC::DATA_FORMAT_R16_SFLOAT;
		break;

	case Image::FORMAT_RGH:
		format = RDC::DATA_FORMAT_R16G16_SFLOAT;
		break;

	case Image::FORMAT_RGBH:
		format = RDC::DATA_FORMAT_R16G16B16_SFLOAT;
		break;

	case Image::FORMAT_RGBAH:
		format = RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
		break;

	case Image::FORMAT_RGBE9995:
		format = RDC::DATA_FORMAT_E5B9G9R9_UFLOAT_PACK32;
		break;

	case Image::FORMAT_DXT1:
		format = RDC::DATA_FORMAT_BC1_RGB_UNORM_BLOCK;
		break;

	case Image::FORMAT_DXT3:
		format = RDC::DATA_FORMAT_BC2_UNORM_BLOCK;
		break;

	case Image::FORMAT_DXT5:
		format = RDC::DATA_FORMAT_BC3_UNORM_BLOCK;
		break;

	case Image::FORMAT_RGTC_R:
		format = RDC::DATA_FORMAT_BC4_UNORM_BLOCK;
		break;

	case Image::FORMAT_RGTC_RG:
		format = RDC::DATA_FORMAT_BC5_UNORM_BLOCK;
		break;

	case Image::FORMAT_BPTC_RGBA:
		format = RDC::DATA_FORMAT_BC7_UNORM_BLOCK;
		break;

	case Image::FORMAT_BPTC_RGBF:
		format = RDC::DATA_FORMAT_BC6H_SFLOAT_BLOCK;
		break;

	case Image::FORMAT_BPTC_RGBFU:
		format = RDC::DATA_FORMAT_BC6H_UFLOAT_BLOCK;
		break;

	case Image::FORMAT_ETC:
		format = RDC::DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_R11:
		format = RDC::DATA_FORMAT_EAC_R11_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_R11S:
		format = RDC::DATA_FORMAT_EAC_R11_SNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RG11:
		format = RDC::DATA_FORMAT_EAC_R11G11_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RG11S:
		format = RDC::DATA_FORMAT_EAC_R11G11_SNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RGB8:
		format = RDC::DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RGBA8:
		format = RDC::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RGB8A1:
		format = RDC::DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RA_AS_RG:
		format = RDC::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK;
		break;

	case Image::FORMAT_DXT5_RA_AS_RG:
		format = RDC::DATA_FORMAT_BC3_UNORM_BLOCK;
		break;

	case Image::FORMAT_ASTC_4x4:
		format = RDC::DATA_FORMAT_ASTC_4x4_UNORM_BLOCK;
		break;

	case Image::FORMAT_ASTC_4x4_HDR:
		format = RDC::DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK;
		break;

	case Image::FORMAT_ASTC_6x6:
		format = RDC::DATA_FORMAT_ASTC_6x6_UNORM_BLOCK;
		break;

	case Image::FORMAT_ASTC_6x6_HDR:
		format = RDC::DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK;
		break;

	case Image::FORMAT_ASTC_8x8:
		format = RDC::DATA_FORMAT_ASTC_8x8_UNORM_BLOCK;
		break;

	case Image::FORMAT_ASTC_8x8_HDR:
		format = RDC::DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK;
		break;

	default:
		// Arbitrary fallback.
		format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	}

	// Assumed to be a color attachment - see note above.
	uint64_t usage_flags =
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;

	RID rd_texture = RD::texture_create_from_extension(type, format, RDC::TEXTURE_SAMPLES_1,
		usage_flags, p_native_handle, p_width, p_height, p_depth, p_layers, 1);

	RID texture = texture_allocate();
	texture_rd_initialize(texture, rd_texture, p_layered_type);

	return texture;
}

void RendererRD::TextureStorage::texture_external_update(
	RID p_texture, int p_width, int p_height, uint64_t p_external_buffer)
{
}

void RendererRD::TextureStorage::texture_proxy_update(RID p_texture, RID p_proxy_to)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);
	ERR_FAIL_COND(!tex->is_proxy);
	Texture* proxy_to = texture_owner.get_or_null(p_proxy_to);
	ERR_FAIL_NULL(proxy_to);
	ERR_FAIL_COND(proxy_to->is_proxy);

	if (tex->proxy_to.is_valid()) {
		// unlink proxy
		if (RD::texture_is_valid(tex->rd_texture)) {
			RD::free_rid(tex->rd_texture);
			tex->rd_texture = RID();
		}
		if (RD::texture_is_valid(tex->rd_texture_srgb)) {
			RD::free_rid(tex->rd_texture_srgb);
			tex->rd_texture_srgb = RID();
		}
		Texture* prev_tex = texture_owner.get_or_null(tex->proxy_to);
		ERR_FAIL_NULL(prev_tex);
		prev_tex->proxies.erase(p_texture);
	}

	// Copy canvas_texture so it doesn't leak.
	CanvasTexture* canvas_texture = tex->canvas_texture;

	*tex = *proxy_to;

	tex->proxy_to = p_proxy_to;
	tex->is_render_target = false;
	tex->is_proxy = true;
	tex->proxies.clear();
	proxy_to->proxies.push_back(p_texture);
	tex->canvas_texture = canvas_texture;

	tex->rd_view.format_override = tex->rd_format;
	tex->rd_texture = RD::texture_create_shared(tex->rd_view, proxy_to->rd_texture);
	if (tex->rd_texture_srgb.is_valid()) {
		tex->rd_view.format_override = tex->rd_format_srgb;
		tex->rd_texture_srgb = RD::texture_create_shared(tex->rd_view, proxy_to->rd_texture);
	}
}

// these two APIs can be used together or in combination with the others.
void RendererRD::TextureStorage::texture_2d_placeholder_initialize(RID p_texture)
{
	texture_2d_initialize(p_texture, texture_2d_placeholder);
}

void RendererRD::TextureStorage::texture_2d_layered_placeholder_initialize(
	RID p_texture, RSE::TextureLayeredType p_layered_type)
{
	if (p_layered_type == RSE::TEXTURE_LAYERED_2D_ARRAY) {
		texture_2d_layered_initialize(p_texture, texture_2d_array_placeholder, p_layered_type);
	}
	else {
		texture_2d_layered_initialize(p_texture, cubemap_placeholder, p_layered_type);
	}
}

void RendererRD::TextureStorage::texture_3d_placeholder_initialize(RID p_texture)
{
	texture_3d_initialize(p_texture, Image::FORMAT_RGBA8, 4, 4, 4, false, texture_3d_placeholder);
}

Ref<Image> RendererRD::TextureStorage::texture_2d_get(RID p_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, Ref<Image>());

#ifdef TOOLS_ENABLED
	if (tex->image_cache_2d.is_valid() && !tex->is_render_target) {
		return tex->image_cache_2d;
	}
#endif
	Vector<uint8_t> data = RD::texture_get_data(tex->rd_texture, 0);
	ERR_FAIL_COND_V(data.is_empty(), Ref<Image>());
	Ref<Image> image;

	// Expand RGB10_A2 into RGBAH.
	if (tex->rd_format == RDC::DATA_FORMAT_A2B10G10R10_UNORM_PACK32) {
		Vector<uint8_t> new_data;
		new_data.resize(data.size() * 2);
		uint16_t* ndp = (uint16_t*)new_data.ptr();

		uint32_t* ptr = (uint32_t*)data.ptr();
		uint32_t num_pixels = data.size() / 4;

		for (uint32_t ofs = 0; ofs < num_pixels; ofs++) {
			uint32_t px = ptr[ofs];
			uint32_t r = (px & 0x3FF);
			uint32_t g = ((px >> 10) & 0x3FF);
			uint32_t b = ((px >> 20) & 0x3FF);
			uint32_t a = ((px >> 30) & 0x3);

			ndp[ofs * 4 + 0] = Math::make_half_float(float(r) / 1023.0);
			ndp[ofs * 4 + 1] = Math::make_half_float(float(g) / 1023.0);
			ndp[ofs * 4 + 2] = Math::make_half_float(float(b) / 1023.0);
			ndp[ofs * 4 + 3] = Math::make_half_float(float(a) / 3.0);
		}
		image = Image::create_from_data(
			tex->width, tex->height, tex->mipmaps > 1, tex->validated_format, new_data);
	}
	else {
		image = Image::create_from_data(
			tex->width, tex->height, tex->mipmaps > 1, tex->validated_format, data);
	}

	if (image->is_empty()) {
		const String& path_str =
			tex->path.is_empty() ? "with no path" : vformat("with path '%s'", tex->path);
		ERR_FAIL_V_MSG(Ref<Image>(), vformat("Texture %s has no data.", path_str));
	}

	if (tex->format != tex->validated_format) {
		image->convert(tex->format);
	}

#ifdef TOOLS_ENABLED
	if (Engine::is_editor_hint() && !tex->is_render_target) {
		tex->image_cache_2d = image;
	}
#endif

	return image;
}

Ref<Image> RendererRD::TextureStorage::texture_2d_layer_get(RID p_texture, int p_layer)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, Ref<Image>());

	Vector<uint8_t> data = RD::texture_get_data(tex->rd_texture, p_layer);
	ERR_FAIL_COND_V(data.is_empty(), Ref<Image>());
	Ref<Image> image = Image::create_from_data(
		tex->width, tex->height, tex->mipmaps > 1, tex->validated_format, data);
	if (image->is_empty()) {
		const String& path_str =
			tex->path.is_empty() ? "with no path" : vformat("with path '%s'", tex->path);
		ERR_FAIL_V_MSG(Ref<Image>(), vformat("Texture %s has no data.", path_str));
	}
	if (tex->format != tex->validated_format) {
		image->convert(tex->format);
	}

	return image;
}

Vector<Ref<Image>> RendererRD::TextureStorage::texture_3d_get(RID p_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, Vector<Ref<Image>>());
	ERR_FAIL_COND_V(tex->type != TextureStorage::TYPE_3D, Vector<Ref<Image>>());

	Vector<uint8_t> all_data = RD::texture_get_data(tex->rd_texture, 0);

	ERR_FAIL_COND_V(all_data.size() != (int)tex->buffer_size_3d, Vector<Ref<Image>>());

	Vector<Ref<Image>> ret;

	for (int i = 0; i < tex->buffer_slices_3d.size(); i++) {
		const Texture::BufferSlice3D& bs = tex->buffer_slices_3d[i];
		ERR_FAIL_COND_V(bs.first.first >= (uint32_t)all_data.size(), Vector<Ref<Image>>());
		ERR_FAIL_COND_V(
			bs.first.first + bs.first.second > (uint32_t)all_data.size(), Vector<Ref<Image>>());
		Vector<uint8_t> sub_region = all_data.slice(bs.first.first, bs.first.first + bs.first.second);

		Ref<Image> img = Image::create_from_data(
			bs.second.width, bs.second.height, false, tex->validated_format, sub_region);
		ERR_FAIL_COND_V(img->is_empty(), Vector<Ref<Image>>());
		if (img->is_empty()) {
			const String& path_str =
				tex->path.is_empty() ? "with no path" : vformat("with path '%s'", tex->path);
			ERR_FAIL_V_MSG(Vector<Ref<Image>>(), vformat("Texture %s has no data.", path_str));
		}
		if (tex->format != tex->validated_format) {
			img->convert(tex->format);
		}

		ret.push_back(img);
	}

	return ret;
}

RID RendererRD::TextureStorage::texture_drawable_get_default_material()
{
	// Return a material with a default Texture_Blit shader for DrawableTexture2D to use
	return tex_blit_shader_default_material;
}

void RendererRD::TextureStorage::texture_replace(RID p_texture, RID p_by_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);
	ERR_FAIL_COND(tex->proxy_to.is_valid()); // can't replace proxy
	Texture* by_tex = texture_owner.get_or_null(p_by_texture);
	ERR_FAIL_NULL(by_tex);
	ERR_FAIL_COND(by_tex->proxy_to.is_valid()); // can't replace proxy

	if (tex == by_tex) {
		return;
	}

	if (tex->rd_texture_srgb.is_valid()) {
		RD::free_rid(tex->rd_texture_srgb);
	}
	RD::free_rid(tex->rd_texture);

	if (tex->canvas_texture) {
		memdelete(tex->canvas_texture);
		tex->canvas_texture = nullptr;
	}

	Vector<RID> proxies_to_update = tex->proxies;
	Vector<RID> proxies_to_redirect = by_tex->proxies;

	*tex = *by_tex;

	tex->proxies = proxies_to_update; // restore proxies, so they can be updated

	if (tex->canvas_texture) {
		tex->canvas_texture->diffuse = p_texture; // update
	}

	for (int i = 0; i < proxies_to_update.size(); i++) {
		texture_proxy_update(proxies_to_update[i], p_texture);
	}
	for (int i = 0; i < proxies_to_redirect.size(); i++) {
		texture_proxy_update(proxies_to_redirect[i], p_texture);
	}
	// delete last, so proxies can be updated
	texture_owner.free(p_by_texture);

	decal_atlas_mark_dirty_on_texture(p_texture);
	area_light_atlas_mark_dirty_on_texture(p_texture);
}

void RendererRD::TextureStorage::texture_set_size_override(RID p_texture, int p_width, int p_height)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);
	ERR_FAIL_COND(tex->type != TextureStorage::TYPE_2D);

	tex->width_2d = p_width;
	tex->height_2d = p_height;
}

void RendererRD::TextureStorage::texture_set_path(RID p_texture, const String& p_path)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);

	tex->path = p_path;
}

String RendererRD::TextureStorage::texture_get_path(RID p_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, String());

	return tex->path;
}

Image::Format RendererRD::TextureStorage::texture_get_format(RID p_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, Image::FORMAT_MAX);

	return tex->format;
}

void RendererRD::TextureStorage::texture_set_detect_3d_callback(
	RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);

	tex->detect_3d_callback_ud = p_userdata;
	tex->detect_3d_callback = p_callback;
}

void RendererRD::TextureStorage::texture_set_detect_normal_callback(
	RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);

	tex->detect_normal_callback_ud = p_userdata;
	tex->detect_normal_callback = p_callback;
}

void RendererRD::TextureStorage::texture_set_detect_roughness_callback(RID p_texture,
	RenderingServerTypes::TextureDetectRoughnessCallback p_callback, void* p_userdata)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);

	tex->detect_roughness_callback_ud = p_userdata;
	tex->detect_roughness_callback = p_callback;
}

void RendererRD::TextureStorage::texture_debug_usage(
	List<RenderingServerTypes::TextureInfo>* r_info)
{
	for (const RID& rid : texture_owner.get_owned_list()) {
		Texture* t = texture_owner.get_or_null(rid);
		if (!t) {
			continue;
		}
		RenderingServerTypes::TextureInfo tinfo;
		std::get<6>(tinfo) = t->path;
		std::get<4>(tinfo) = t->format;
		std::get<1>(tinfo) = t->width;
		std::get<2>(tinfo) = t->height;
		std::get<5>(tinfo) = Image::get_image_data_size(t->width, t->height, t->format, t->mipmaps > 1);
		std::get<7>(tinfo) = static_cast<RSE::TextureType>(t->type);

		switch (t->type) {
		case TextureType::TYPE_3D:
			std::get<3>(tinfo) = t->depth;
			std::get<5>(tinfo) *= t->depth;
			break;

		case TextureType::TYPE_LAYERED:
			std::get<3>(tinfo) = t->layers;
			std::get<5>(tinfo) *= t->layers;
			break;

		default:
			std::get<3>(tinfo) = 0;
			break;
		}

		r_info->push_back(tinfo);
	}
}

void RendererRD::TextureStorage::texture_set_force_redraw_if_visible(RID p_texture, bool p_enable)
{
}

Size2 RendererRD::TextureStorage::texture_size_with_proxy(RID p_proxy)
{
	return texture_2d_get_size(p_proxy);
}

void RendererRD::TextureStorage::texture_rd_initialize(
	RID p_texture, const RID& p_rd_texture, const RSE::TextureLayeredType p_layer_type)
{
	ERR_FAIL_COND(!RD::texture_is_valid(p_rd_texture));

	// TODO : investigate if we can support this, will need to be able to obtain the order and
	// obtain the slice info
	ERR_FAIL_COND_MSG(RD::texture_is_shared(p_rd_texture),
		"Please create the texture object using the original texture");

	RDC::TextureFormat tf = RD::texture_get_format(p_rd_texture);
	ERR_FAIL_COND(!(tf.usage_bits & RDC::TEXTURE_USAGE_SAMPLING_BIT));

	TextureFromRDFormat imfmt = make_texture_from_rd_format();
	_texture_format_from_rd(tf.format, imfmt);
	ERR_FAIL_COND(std::get<2>(imfmt) == Image::FORMAT_MAX);

	Texture texture;

	switch (tf.texture_type) {
	case RDC::TEXTURE_TYPE_2D: {
		ERR_FAIL_COND(tf.array_layers != 1);
		texture.type = RendererRD::TextureStorage::TYPE_2D;
	} break;
	case RDC::TEXTURE_TYPE_2D_ARRAY:
	case RDC::TEXTURE_TYPE_CUBE:
	case RDC::TEXTURE_TYPE_CUBE_ARRAY: {
		// RenderingDevice doesn't distinguish between Array textures and Cube textures
		// this condition covers TextureArrays, TextureCube, and TextureCubeArray.
		ERR_FAIL_COND(tf.array_layers == 1);
		texture.type = RendererRD::TextureStorage::TYPE_LAYERED;
		texture.layered_type = p_layer_type;
	} break;
	case RDC::TEXTURE_TYPE_3D: {
		ERR_FAIL_COND(tf.array_layers != 1);
		texture.type = RendererRD::TextureStorage::TYPE_3D;
	} break;
	default: {
		ERR_FAIL_MSG("This RD texture can't be used as a render texture");
	} break;
	}

	texture.width = tf.width;
	texture.height = tf.height;
	texture.depth = tf.depth;
	texture.layers = tf.array_layers;
	texture.mipmaps = tf.mipmaps;
	texture.format = std::get<2>(imfmt);
	texture.validated_format = texture.format; // ??

	RD::TextureView rd_view;
	rd_view.format_override = std::get<0>(imfmt) == tf.format ? RDC::DATA_FORMAT_MAX : std::get<0>(imfmt);
	rd_view.swizzle_r = std::get<3>(imfmt);
	rd_view.swizzle_g = std::get<4>(imfmt);
	rd_view.swizzle_b = std::get<5>(imfmt);
	rd_view.swizzle_a = std::get<6>(imfmt);

	texture.rd_type = tf.texture_type;
	texture.rd_format = std::get<0>(imfmt);
	texture.rd_format_srgb = std::get<1>(imfmt);
	texture.rd_view = rd_view;

	if (std::get<1>(imfmt) != RDC::DATA_FORMAT_MAX) {
		// Allow creating a shared sRGB texture even if users didn't explicitly add them.
		RD::_texture_ensure_shareable_format(p_rd_texture, texture.rd_format);
		RD::_texture_ensure_shareable_format(p_rd_texture, texture.rd_format_srgb);
	}

	// We create a shared texture here even if our view matches, so we don't obtain ownership.
	texture.rd_texture = RD::texture_create_shared(rd_view, p_rd_texture);
	if (std::get<1>(imfmt) != RDC::DATA_FORMAT_MAX) {
		// The texture supports sRGB override, create it for 3D usage.
		rd_view.format_override =
			std::get<1>(imfmt) == tf.format ? RDC::DATA_FORMAT_MAX : std::get<1>(imfmt);
		texture.rd_format_srgb = std::get<1>(imfmt);
		texture.rd_texture_srgb = RD::texture_create_shared(rd_view, p_rd_texture);
	}

	// TODO figure out what to do with slices

	texture.width_2d = texture.width;
	texture.height_2d = texture.height;
	texture.is_render_target = false;
	texture.is_proxy = false;

	texture_owner.initialize_rid(p_texture, texture);
}

RID RendererRD::TextureStorage::texture_get_rd_texture(RID p_texture, bool p_srgb)
{
	if (p_texture.is_null()) {
		return RID();
	}

	Texture* tex = texture_owner.get_or_null(p_texture);
	if (!tex) {
		return RID();
	}

	return (p_srgb && tex->rd_texture_srgb.is_valid()) ? tex->rd_texture_srgb : tex->rd_texture;
}

uint64_t RendererRD::TextureStorage::texture_get_native_handle(RID p_texture, bool p_srgb)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, 0);

	if (p_srgb && tex->rd_texture_srgb.is_valid()) {
		return RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, tex->rd_texture_srgb);
	}
	else {
		return RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, tex->rd_texture);
	}
}

void RendererRD::TextureStorage::_texture_format_from_rd(
	RDC::DataFormat p_rd_format, TextureFromRDFormat& r_format)
{
	switch (p_rd_format) {
	case RDC::DATA_FORMAT_R8_UNORM: {
		std::get<2>(r_format) = Image::FORMAT_L8;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R8_UNORM;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // luminance
	case RDC::DATA_FORMAT_R8G8_UNORM: {
		std::get<2>(r_format) = Image::FORMAT_LA8;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R8G8_UNORM;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_G;
	} break; // luminance-alpha
	/* already maps to L8/LA8
	case RD::DATA_FORMAT_R8_UNORM: {
		std::get<2>(r_format) = Image::FORMAT_R8;
		std::get<0>(r_format) = RD::DATA_FORMAT_R8_UNORM;
		std::get<3>(r_format) = RD::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RD::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RD::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RD::TEXTURE_SWIZZLE_ONE;
	} break;
	case RD::DATA_FORMAT_R8G8_UNORM: {
		std::get<2>(r_format) = Image::FORMAT_RG8;
		std::get<0>(r_format) = RD::DATA_FORMAT_R8G8_UNORM;
		std::get<3>(r_format) = RD::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RD::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RD::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RD::TEXTURE_SWIZZLE_ONE;
	} break;
	*/
	case RDC::DATA_FORMAT_R8G8B8_UNORM:
	case RDC::DATA_FORMAT_R8G8B8_SRGB: {
		std::get<2>(r_format) = Image::FORMAT_RGB8;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R8G8B8_UNORM;
		std::get<1>(r_format) = RDC::DATA_FORMAT_R8G8B8_SRGB;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break;
	case RDC::DATA_FORMAT_R8G8B8A8_UNORM:
	case RDC::DATA_FORMAT_R8G8B8A8_SRGB: {
		std::get<2>(r_format) = Image::FORMAT_RGBA8;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		std::get<1>(r_format) = RDC::DATA_FORMAT_R8G8B8A8_SRGB;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_B8G8R8A8_UNORM:
	case RDC::DATA_FORMAT_B8G8R8A8_SRGB: {
		std::get<2>(r_format) = Image::FORMAT_RGBA8;
		std::get<0>(r_format) = RDC::DATA_FORMAT_B8G8R8A8_UNORM;
		std::get<1>(r_format) = RDC::DATA_FORMAT_B8G8R8A8_SRGB;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_B4G4R4A4_UNORM_PACK16: {
		std::get<2>(r_format) = Image::FORMAT_RGBA4444;
		std::get<0>(r_format) = RDC::DATA_FORMAT_B4G4R4A4_UNORM_PACK16;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_B; // needs swizzle
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_B5G6R5_UNORM_PACK16: {
		std::get<2>(r_format) = Image::FORMAT_RGB565;
		std::get<0>(r_format) = RDC::DATA_FORMAT_B5G6R5_UNORM_PACK16;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_R32_SFLOAT: {
		std::get<2>(r_format) = Image::FORMAT_RF;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R32_SFLOAT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // float
	case RDC::DATA_FORMAT_R32G32_SFLOAT: {
		std::get<2>(r_format) = Image::FORMAT_RGF;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R32G32_SFLOAT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R32G32B32_SFLOAT: {
		std::get<2>(r_format) = Image::FORMAT_RGBF;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R32G32B32_SFLOAT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R32G32B32A32_SFLOAT: {
		std::get<2>(r_format) = Image::FORMAT_RGBAF;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;

	} break;
	case RDC::DATA_FORMAT_R16_SFLOAT: {
		std::get<2>(r_format) = Image::FORMAT_RH;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16_SFLOAT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break; // half float
	case RDC::DATA_FORMAT_R16G16_SFLOAT: {
		std::get<2>(r_format) = Image::FORMAT_RGH;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16G16_SFLOAT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break;
	case RDC::DATA_FORMAT_R16G16B16_SFLOAT: {
		std::get<2>(r_format) = Image::FORMAT_RGBH;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16_SFLOAT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16G16B16A16_SFLOAT: {
		std::get<2>(r_format) = Image::FORMAT_RGBAH;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;

	} break;
	case RDC::DATA_FORMAT_E5B9G9R9_UFLOAT_PACK32: {
		std::get<2>(r_format) = Image::FORMAT_RGBE9995;
		std::get<0>(r_format) = RDC::DATA_FORMAT_E5B9G9R9_UFLOAT_PACK32;
		// TODO: Need to make a function in Image to swap bits for this.
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_IDENTITY;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_IDENTITY;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_IDENTITY;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_IDENTITY;
	} break;
	case RDC::DATA_FORMAT_BC1_RGB_UNORM_BLOCK:
	case RDC::DATA_FORMAT_BC1_RGB_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_DXT1;
		std::get<0>(r_format) = RDC::DATA_FORMAT_BC1_RGB_UNORM_BLOCK;
		std::get<1>(r_format) = RDC::DATA_FORMAT_BC1_RGB_SRGB_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break; // s3tc bc1
	case RDC::DATA_FORMAT_BC2_UNORM_BLOCK:
	case RDC::DATA_FORMAT_BC2_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_DXT3;
		std::get<0>(r_format) = RDC::DATA_FORMAT_BC2_UNORM_BLOCK;
		std::get<1>(r_format) = RDC::DATA_FORMAT_BC2_SRGB_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;

	} break; // bc2
	case RDC::DATA_FORMAT_BC3_UNORM_BLOCK:
	case RDC::DATA_FORMAT_BC3_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_DXT5;
		std::get<0>(r_format) = RDC::DATA_FORMAT_BC3_UNORM_BLOCK;
		std::get<1>(r_format) = RDC::DATA_FORMAT_BC3_SRGB_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break; // bc3
	case RDC::DATA_FORMAT_BC4_UNORM_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_RGTC_R;
		std::get<0>(r_format) = RDC::DATA_FORMAT_BC4_UNORM_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break;
	case RDC::DATA_FORMAT_BC5_UNORM_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_RGTC_RG;
		std::get<0>(r_format) = RDC::DATA_FORMAT_BC5_UNORM_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break;
	case RDC::DATA_FORMAT_BC7_UNORM_BLOCK:
	case RDC::DATA_FORMAT_BC7_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_BPTC_RGBA;
		std::get<0>(r_format) = RDC::DATA_FORMAT_BC7_UNORM_BLOCK;
		std::get<1>(r_format) = RDC::DATA_FORMAT_BC7_SRGB_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;

	} break; // btpc bc7
	case RDC::DATA_FORMAT_BC6H_SFLOAT_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_BPTC_RGBF;
		std::get<0>(r_format) = RDC::DATA_FORMAT_BC6H_SFLOAT_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // float bc6h
	case RDC::DATA_FORMAT_BC6H_UFLOAT_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_BPTC_RGBFU;
		std::get<0>(r_format) = RDC::DATA_FORMAT_BC6H_UFLOAT_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // unsigned float bc6hu
	case RDC::DATA_FORMAT_EAC_R11_UNORM_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ETC2_R11;
		std::get<0>(r_format) = RDC::DATA_FORMAT_EAC_R11_UNORM_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break; // etc2
	case RDC::DATA_FORMAT_EAC_R11_SNORM_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ETC2_R11S;
		std::get<0>(r_format) = RDC::DATA_FORMAT_EAC_R11_SNORM_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // signed: {} break; NOT srgb.
	case RDC::DATA_FORMAT_EAC_R11G11_UNORM_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ETC2_RG11;
		std::get<0>(r_format) = RDC::DATA_FORMAT_EAC_R11G11_UNORM_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_EAC_R11G11_SNORM_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ETC2_RG11S;
		std::get<0>(r_format) = RDC::DATA_FORMAT_EAC_R11G11_SNORM_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
	case RDC::DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ETC2_RGB8;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK;
		std::get<1>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break;
	case RDC::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
	case RDC::DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ETC2_RGBA8;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK;
		std::get<1>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
	case RDC::DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ETC2_RGB8A1;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK;
		std::get<1>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	/* already maps to FORMAT_ETC2_RGBA8
	case RD::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
	case RD::DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ETC2_RA_AS_RG;
		std::get<0>(r_format) = RD::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK;
		std::get<1>(r_format) = RD::DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK;
		std::get<3>(r_format) = RD::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RD::TEXTURE_SWIZZLE_A;
		std::get<5>(r_format) = RD::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RD::TEXTURE_SWIZZLE_ONE;
	} break;*/
	/* already maps to FORMAT_DXT5
	case RD::DATA_FORMAT_BC3_UNORM_BLOCK:
	case RD::DATA_FORMAT_BC3_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_DXT5_RA_AS_RG;
		std::get<0>(r_format) = RD::DATA_FORMAT_BC3_UNORM_BLOCK;
		std::get<1>(r_format) = RD::DATA_FORMAT_BC3_SRGB_BLOCK;
		std::get<3>(r_format) = RD::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RD::TEXTURE_SWIZZLE_A;
		std::get<5>(r_format) = RD::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RD::TEXTURE_SWIZZLE_ONE;
	} break;
	*/
	case RDC::DATA_FORMAT_ASTC_4x4_UNORM_BLOCK: {
		// Q: Do we do as we do below, just create the sRGB variant?
		std::get<2>(r_format) = Image::FORMAT_ASTC_4x4;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ASTC_4x4_UNORM_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ASTC_4x4_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ASTC_4x4;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ASTC_4x4_UNORM_BLOCK;
		std::get<1>(r_format) = RDC::DATA_FORMAT_ASTC_4x4_SRGB_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;

	} break;
	case RDC::DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ASTC_4x4_HDR;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break; // astc 4x4
	case RDC::DATA_FORMAT_ASTC_6x6_UNORM_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ASTC_6x6;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ASTC_6x6_UNORM_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ASTC_6x6_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ASTC_6x6;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ASTC_6x6_UNORM_BLOCK;
		std::get<1>(r_format) = RDC::DATA_FORMAT_ASTC_6x6_SRGB_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ASTC_6x6_HDR;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break; // astc 8x8
	case RDC::DATA_FORMAT_ASTC_8x8_UNORM_BLOCK: {
		// Q: Do we do as we do below, just create the sRGB variant?
		std::get<2>(r_format) = Image::FORMAT_ASTC_8x8;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ASTC_8x8_UNORM_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ASTC_8x8_SRGB_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ASTC_8x8;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ASTC_8x8_UNORM_BLOCK;
		std::get<1>(r_format) = RDC::DATA_FORMAT_ASTC_8x8_SRGB_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK: {
		std::get<2>(r_format) = Image::FORMAT_ASTC_8x8_HDR;
		std::get<0>(r_format) = RDC::DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break; // astc 8x8
	case RDC::DATA_FORMAT_D16_UNORM: {
		std::get<2>(r_format) = Image::FORMAT_R16;
		std::get<0>(r_format) = RDC::DATA_FORMAT_D16_UNORM;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_D32_SFLOAT: {
		std::get<2>(r_format) = Image::FORMAT_RF;
		std::get<0>(r_format) = RDC::DATA_FORMAT_D32_SFLOAT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16_UNORM: {
		std::get<2>(r_format) = Image::FORMAT_R16;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16_UNORM;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // unorm16
	case RDC::DATA_FORMAT_R16G16_UNORM: {
		std::get<2>(r_format) = Image::FORMAT_RG16;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16G16_UNORM;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16G16B16_UNORM: {
		std::get<2>(r_format) = Image::FORMAT_RGB16;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16_UNORM;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16G16B16A16_UNORM: {
		std::get<2>(r_format) = Image::FORMAT_RGBA16;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16A16_UNORM;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_R16_UINT: {
		std::get<2>(r_format) = Image::FORMAT_R16I;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16_UINT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // uint16
	case RDC::DATA_FORMAT_R16G16_UINT: {
		std::get<2>(r_format) = Image::FORMAT_RG16I;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16G16_UINT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16G16B16_UINT: {
		std::get<2>(r_format) = Image::FORMAT_RGB16I;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16_UINT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16G16B16A16_UINT: {
		std::get<2>(r_format) = Image::FORMAT_RGBA16I;
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16A16_UINT;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;

	default: {
		ERR_FAIL_MSG("Unsupported image format");
	}
	}
}

RID RendererRD::TextureStorage::area_light_atlas_get_texture() { return std::get<1>(area_light_atlas); }

void RendererRD::TextureStorage::area_light_atlas_mark_dirty_on_texture(RID p_texture)
{
	if (std::get<0>(area_light_atlas).has(p_texture)) {
		// belongs to area light atlas..

		std::get<6>(area_light_atlas) = true; // mark it dirty since it was most likely modified
	}
}

void RendererRD::TextureStorage::area_light_atlas_remove_texture(RID p_texture)
{
	if (std::get<0>(area_light_atlas).has(p_texture)) {
		std::get<0>(area_light_atlas).erase(p_texture);
	}
}

void RendererRD::TextureStorage::update_area_light_atlas()
{
	ERR_FAIL_COND(!CopyEffects::is_initialized());

	if (!std::get<6>(area_light_atlas)) {
		return; // nothing to do
	}

	std::get<6>(area_light_atlas) = false;

	if (std::get<1>(area_light_atlas).is_valid()) {
		RD::free_rid(std::get<1>(area_light_atlas));
		std::get<1>(area_light_atlas) = RID();
		std::get<3>(area_light_atlas).clear();
	}

	int border = 1 << (std::get<4>(area_light_atlas) - 1);

	if (std::get<0>(area_light_atlas).size()) {
		// generate atlas
		Vector<TextureAtlasSortItem> itemsv;
		itemsv.resize(std::get<0>(area_light_atlas).size());
		uint32_t base_size = 1;

		int idx = 0;

		for (const KeyValue<RID, TextureAtlasTexture>& E : std::get<0>(area_light_atlas)) {
			TextureAtlasSortItem& si = itemsv.write[idx];

			Texture* src_tex = get_texture(E.key);
			Vector2i b_size = Vector2i(Math::ceil(float(src_tex->width) / border),
				Math::ceil(float(src_tex->height) / border));
			si.size.width = b_size.width + 1;
			si.size.height = b_size.height + 1;

			si.pixel_size =
				b_size * border; // components are either small powers of 2 or N * border
			if (src_tex->width < border) {
				si.pixel_size.width = Math::nearest_power_of_2_templated(src_tex->width);
			}
			if (src_tex->height < border) {
				si.pixel_size.height = Math::nearest_power_of_2_templated(src_tex->height);
			}

			if (base_size < (uint32_t)si.size.width) {
				base_size = Math::nearest_power_of_2_templated(si.size.width);
			}

			si.texture = E.key;
			idx++;
		}

		// sort items by size
		itemsv.sort();

		// attempt to create atlas
		int item_count = itemsv.size();
		TextureAtlasSortItem* items = itemsv.ptrw();

		int atlas_height = 0;

		while (true) {
			Vector<int> v_offsetsv;
			v_offsetsv.resize(base_size);

			int* v_offsets = v_offsetsv.ptrw();
			memset(v_offsets, 0, sizeof(int) * base_size);

			int max_height = 0;

			for (int i = 0; i < item_count; i++) {
				// best fit
				TextureAtlasSortItem& si = items[i];
				int best_idx = -1;
				int best_height = 0x7FFFFFFF;
				for (uint32_t j = 0; j <= base_size - si.size.width; j++) {
					int height = 0;
					for (int k = 0; k < si.size.width; k++) {
						int h = v_offsets[k + j];
						if (h > height) {
							height = h;
							if (height > best_height) {
								break; // already bad
							}
						}
					}

					if (height < best_height) {
						best_height = height;
						best_idx = j;
					}
				}

				// update
				for (int k = 0; k < si.size.width; k++) {
					v_offsets[k + best_idx] = best_height + si.size.height;
				}

				si.pos.x = best_idx;
				si.pos.y = best_height;

				if (si.pos.y + si.size.height > max_height) {
					max_height = si.pos.y + si.size.height;
				}
			}

			if ((uint32_t)max_height <= base_size * 2) {
				atlas_height = max_height;
				break; // good ratio, break;
			}

			base_size *= 2;
		}

		std::get<5>(area_light_atlas).width = base_size * border;
		std::get<5>(area_light_atlas).height = Math::nearest_power_of_2_templated(atlas_height * border);

		for (int i = 0; i < item_count; i++) {
			TextureAtlasTexture* t = std::get<0>(area_light_atlas).getptr(items[i].texture);
			t->second.position = items[i].pos * border;
			t->second.position /= Size2(std::get<5>(area_light_atlas));
			t->second.size = items[i].pixel_size;
			t->second.size /= Size2(std::get<5>(area_light_atlas));
		}
	}
	else {
		// use border as size, so it at least has enough mipmaps
		std::get<5>(area_light_atlas).width = border;
		std::get<5>(area_light_atlas).height = border;
	}

	// blit textures

	RDC::TextureFormat tformat;
	tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	tformat.width = std::get<5>(area_light_atlas).width;
	tformat.height = std::get<5>(area_light_atlas).height;
	tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT |
						 RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT;
	tformat.texture_type = RDC::TEXTURE_TYPE_2D;
	tformat.mipmaps = std::get<4>(area_light_atlas);
	tformat.shareable_formats.push_back(RDC::DATA_FORMAT_R8G8B8A8_UNORM);

	std::get<1>(area_light_atlas) = RD::texture_create(tformat, RDD::TextureView());
	RD::texture_clear(
		std::get<1>(area_light_atlas), Color(0, 0, 0, 0), 0, std::get<4>(area_light_atlas), 0, 1);

	{
		// create the framebuffer

		Size2i s = std::get<5>(area_light_atlas);

		for (int i = 0; i < std::get<4>(area_light_atlas); i++) {
			TextureAtlasMipMap mm;
			mm.first.first = RD::texture_create_shared_from_slice(
				RD::TextureView(), std::get<1>(area_light_atlas), 0, i);
			Vector<RID> fb;
			fb.push_back(mm.first.first);
			mm.first.second = RD::framebuffer_create(fb);
			mm.second = s;
			std::get<3>(area_light_atlas).push_back(mm);

			s = Vector2i(s.width >> 1, s.height >> 1).maxi(1);
		}
	}

	Color clear_color(0, 0, 0, 0);
	if (std::get<0>(area_light_atlas).is_empty()) {
		for (int i = 0; i < std::get<3>(area_light_atlas).size(); i++) {
			const TextureAtlasMipMap& mm = std::get<3>(area_light_atlas)[i];
			RD::texture_clear(mm.first.first, clear_color, 0, 1, 0, 1);
		}
	}
}

void RendererRD::TextureStorage::texture_add_to_area_light_atlas(RID p_texture)
{
	if (!std::get<0>(area_light_atlas).has(p_texture)) {
		std::get<0>(area_light_atlas)[p_texture] = {{1u, 0u}, Rect2()};
		std::get<6>(area_light_atlas) = true;
	}
	else {
		TextureAtlasTexture* t = std::get<0>(area_light_atlas).getptr(p_texture);
		t->first.first++;
	}
}

void RendererRD::TextureStorage::texture_remove_from_area_light_atlas(RID p_texture)
{
	TextureAtlasTexture* t = std::get<0>(area_light_atlas).getptr(p_texture);
	ERR_FAIL_NULL(t);
	t->first.first--;
	if (t->first.first == 0) {
		std::get<0>(area_light_atlas).erase(p_texture);
	}
}

RID RendererRD::TextureStorage::decal_atlas_get_texture() { return std::get<1>(decal_atlas); }

RID RendererRD::TextureStorage::decal_atlas_get_texture_srgb() { return std::get<2>(decal_atlas); }

RID RendererRD::TextureStorage::decal_allocate() { return decal_owner.allocate_rid(); }

void RendererRD::TextureStorage::decal_initialize(RID p_decal)
{
	decal_owner.initialize_rid(p_decal, make_decal());
}

void RendererRD::TextureStorage::decal_free(RID p_rid)
{
	Decal* decal = decal_owner.get_or_null(p_rid);
	for (int i = 0; i < RSE::DECAL_TEXTURE_MAX; i++) {
		if (std::get<2>(*decal)[i].is_valid() && owns_texture(std::get<2>(*decal)[i])) {
			texture_remove_from_decal_atlas(std::get<2>(*decal)[i]);
		}
	}
	std::get<0>(*decal).deleted_notify(p_rid);
	decal_owner.free(p_rid);
}

void RendererRD::TextureStorage::decal_set_size(RID p_decal, const Vector3& p_size)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	std::get<1>(*decal) = p_size;
	std::get<0>(*decal).changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void RendererRD::TextureStorage::decal_set_texture(
	RID p_decal, RSE::DecalTexture p_type, RID p_texture)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	ERR_FAIL_INDEX(p_type, RSE::DECAL_TEXTURE_MAX);

	if (std::get<2>(*decal)[p_type] == p_texture) {
		return;
	}

	ERR_FAIL_COND(p_texture.is_valid() && !owns_texture(p_texture));

	if (std::get<2>(*decal)[p_type].is_valid() && owns_texture(std::get<2>(*decal)[p_type])) {
		texture_remove_from_decal_atlas(std::get<2>(*decal)[p_type]);
	}

	std::get<2>(*decal)[p_type] = p_texture;

	if (std::get<2>(*decal)[p_type].is_valid()) {
		texture_add_to_decal_atlas(std::get<2>(*decal)[p_type]);
	}

	std::get<0>(*decal).changed_notify(Dependency::DEPENDENCY_CHANGED_DECAL);
}

void RendererRD::TextureStorage::decal_set_emission_energy(RID p_decal, float p_energy)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	std::get<3>(*decal) = p_energy;
}

void RendererRD::TextureStorage::decal_set_albedo_mix(RID p_decal, float p_mix)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	std::get<4>(*decal) = p_mix;
}

void RendererRD::TextureStorage::decal_set_modulate(RID p_decal, const Color& p_modulate)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	std::get<5>(*decal) = p_modulate;
}

void RendererRD::TextureStorage::decal_set_cull_mask(RID p_decal, uint32_t p_layers)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	std::get<6>(*decal) = p_layers;
	std::get<0>(*decal).changed_notify(Dependency::DEPENDENCY_CHANGED_CULL_MASK);
}

void RendererRD::TextureStorage::decal_set_distance_fade(
	RID p_decal, bool p_enabled, float p_begin, float p_length)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	std::get<7>(*decal) = p_enabled;
	std::get<8>(*decal) = p_begin;
	std::get<9>(*decal) = p_length;
}

void RendererRD::TextureStorage::decal_set_fade(RID p_decal, float p_above, float p_below)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	std::get<10>(*decal) = p_above;
	std::get<11>(*decal) = p_below;
}

void RendererRD::TextureStorage::decal_set_normal_fade(RID p_decal, float p_fade)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	std::get<12>(*decal) = p_fade;
}

void RendererRD::TextureStorage::decal_atlas_mark_dirty_on_texture(RID p_texture)
{
	if (std::get<0>(decal_atlas).has(p_texture)) {
		// belongs to decal atlas..

		std::get<6>(decal_atlas) = true; // mark it dirty since it was most likely modified
	}
}

void RendererRD::TextureStorage::decal_atlas_remove_texture(RID p_texture)
{
	if (std::get<0>(decal_atlas).has(p_texture)) {
		std::get<0>(decal_atlas).erase(p_texture);
		// there is not much a point of making it dirty, just let it be.
	}
}

AABB RendererRD::TextureStorage::decal_get_aabb(RID p_decal)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL_V(decal, AABB());

	return AABB(-std::get<1>(*decal) / 2, std::get<1>(*decal));
}

uint32_t RendererRD::TextureStorage::decal_get_cull_mask(RID p_decal)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL_V(decal, 0);

	return std::get<6>(*decal);
}

Dependency* RendererRD::TextureStorage::decal_get_dependency(RID p_decal)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL_V(decal, nullptr);

	return &std::get<0>(*decal);
}

void RendererRD::TextureStorage::update_decal_atlas()
{
	ERR_FAIL_COND(!CopyEffects::is_initialized());

	if (!std::get<6>(decal_atlas)) {
		return; // nothing to do
	}

	std::get<6>(decal_atlas) = false;

	if (std::get<1>(decal_atlas).is_valid()) {
		RD::free_rid(std::get<1>(decal_atlas));
		std::get<1>(decal_atlas) = RID();
		std::get<2>(decal_atlas) = RID();
		std::get<3>(decal_atlas).clear();
	}

	int border = 1 << std::get<4>(decal_atlas);

	if (std::get<0>(decal_atlas).size()) {
		// generate atlas
		Vector<TextureAtlasSortItem> itemsv;
		itemsv.resize(std::get<0>(decal_atlas).size());
		uint32_t base_size = 8;

		int idx = 0;

		for (const KeyValue<RID, TextureAtlasTexture>& E : std::get<0>(decal_atlas)) {
			TextureAtlasSortItem& si = itemsv.write[idx];

			Texture* src_tex = get_texture(E.key);

			si.size.width = (src_tex->width / border) + 1;
			si.size.height = (src_tex->height / border) + 1;
			si.pixel_size = Size2i(src_tex->width, src_tex->height);

			if (base_size < (uint32_t)si.size.width) {
				base_size = Math::nearest_power_of_2_templated(si.size.width);
			}

			si.texture = E.key;
			idx++;
		}

		// sort items by size
		itemsv.sort();

		// attempt to create atlas
		int item_count = itemsv.size();
		TextureAtlasSortItem* items = itemsv.ptrw();

		int atlas_height = 0;

		while (true) {
			Vector<int> v_offsetsv;
			v_offsetsv.resize(base_size);

			int* v_offsets = v_offsetsv.ptrw();
			memset(v_offsets, 0, sizeof(int) * base_size);

			// Take border into account for minimum height.
			int max_height = 2;

			for (int i = 0; i < item_count; i++) {
				// best fit
				TextureAtlasSortItem& si = items[i];
				int best_idx = -1;			  // ideal x position
				int best_height = 0x7FFFFFFF; // ideal y position
				for (uint32_t j = 0; j <= base_size - si.size.width; j++) {
					int height = 0;
					for (int k = 0; k < si.size.width; k++) {
						int h = v_offsets[k + j];
						if (h > height) {
							height = h;
							if (height > best_height) {
								break; // already bad
							}
						}
					}

					if (height < best_height) {
						best_height = height;
						best_idx = j;
					}
				}

				// update
				for (int k = 0; k < si.size.width; k++) {
					v_offsets[k + best_idx] = best_height + si.size.height;
				}

				si.pos.x = best_idx;
				si.pos.y = best_height;

				if (si.pos.y + si.size.height > max_height) {
					max_height = si.pos.y + si.size.height;
				}
			}

			if ((uint32_t)max_height <= base_size * 2) {
				atlas_height = max_height;
				break; // good ratio, break;
			}

			base_size *= 2;
		}

		std::get<5>(decal_atlas).width = base_size * border;
		std::get<5>(decal_atlas).height = Math::nearest_power_of_2_templated(atlas_height * border);

		for (int i = 0; i < item_count; i++) {
			TextureAtlasTexture* t = std::get<0>(decal_atlas).getptr(items[i].texture);
			t->second.position = items[i].pos * border + Vector2i(border / 2, border / 2);
			t->second.size = items[i].pixel_size;

			t->second.position /= Size2(std::get<5>(decal_atlas));
			t->second.size /= Size2(std::get<5>(decal_atlas));
		}
	}
	else {
		// use border as size, so it at least has enough mipmaps
		std::get<5>(decal_atlas).width = border;
		std::get<5>(decal_atlas).height = border;
	}

	// blit textures

	RDC::TextureFormat tformat;
	tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	tformat.width = std::get<5>(decal_atlas).width;
	tformat.height = std::get<5>(decal_atlas).height;
	tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT |
						 RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT;
	tformat.texture_type = RDC::TEXTURE_TYPE_2D;
	tformat.mipmaps = std::get<4>(decal_atlas);
	tformat.shareable_formats.push_back(RDC::DATA_FORMAT_R8G8B8A8_UNORM);
	tformat.shareable_formats.push_back(RDC::DATA_FORMAT_R8G8B8A8_SRGB);

	std::get<1>(decal_atlas) = RD::texture_create(tformat, RDD::TextureView());
	RD::texture_clear(std::get<1>(decal_atlas), Color(0, 0, 0, 0), 0, std::get<4>(decal_atlas), 0, 1);

	{
		// create the framebuffer

		Size2i s = std::get<5>(decal_atlas);

		for (int i = 0; i < std::get<4>(decal_atlas); i++) {
			TextureAtlasMipMap mm;
			mm.first.first =
				RD::texture_create_shared_from_slice(RD::TextureView(), std::get<1>(decal_atlas), 0, i);
			Vector<RID> fb;
			fb.push_back(mm.first.first);
			mm.first.second = RD::framebuffer_create(fb);
			mm.second = s;
			std::get<3>(decal_atlas).push_back(mm);

			s = Vector2i(s.width >> 1, s.height >> 1).maxi(1);
		}
		{
			// create the SRGB variant
			RD::TextureView rd_view;
			rd_view.format_override = RDC::DATA_FORMAT_R8G8B8A8_SRGB;
			std::get<2>(decal_atlas) = RD::texture_create_shared(rd_view, std::get<1>(decal_atlas));
		}
	}
}

void RendererRD::TextureStorage::texture_add_to_decal_atlas(RID p_texture, bool p_panorama_to_dp)
{
	if (!std::get<0>(decal_atlas).has(p_texture)) {
		std::get<0>(decal_atlas)[p_texture] = {{1u, p_panorama_to_dp ? 1u : 0u}, Rect2()};
		std::get<6>(decal_atlas) = true;
	}
	else {
		TextureAtlasTexture* t = std::get<0>(decal_atlas).getptr(p_texture);
		t->first.first++;
		if (p_panorama_to_dp) {
			t->first.second++;
		}
	}
}

void RendererRD::TextureStorage::texture_remove_from_decal_atlas(
	RID p_texture, bool p_panorama_to_dp)
{
	TextureAtlasTexture* t = std::get<0>(decal_atlas).getptr(p_texture);
	ERR_FAIL_NULL(t);
	t->first.first--;
	if (p_panorama_to_dp) {
		ERR_FAIL_COND(t->first.second == 0);
		t->first.second--;
	}
	if (t->first.first == 0) {
		std::get<0>(decal_atlas).erase(p_texture);
		// do not mark it dirty, there is no need to since it remains working
	}
}

RID RendererRD::TextureStorage::decal_instance_create(RID p_decal)
{
	DecalInstance di;
	di.first.first = p_decal;
	di.second.second.first = ForwardIDStorage::allocate_forward_id(FORWARD_ID_TYPE_DECAL);
	di.second.second.second = 0xFFFFFFFF;
	return decal_instance_owner.make_rid(di);
}

void RendererRD::TextureStorage::decal_instance_free(RID p_decal_instance)
{
	DecalInstance* di = decal_instance_owner.get_or_null(p_decal_instance);
	ForwardIDStorage::free_forward_id(FORWARD_ID_TYPE_DECAL, di->second.second.first);
	decal_instance_owner.free(p_decal_instance);
}

void RendererRD::TextureStorage::decal_instance_set_transform(
	RID p_decal_instance, const Transform3D& p_transform)
{
	DecalInstance* di = decal_instance_owner.get_or_null(p_decal_instance);
	ERR_FAIL_NULL(di);
	di->first.second = p_transform;
}

void RendererRD::TextureStorage::decal_instance_set_sorting_offset(
	RID p_decal_instance, float p_sorting_offset)
{
	DecalInstance* di = decal_instance_owner.get_or_null(p_decal_instance);
	ERR_FAIL_NULL(di);
	di->second.first = p_sorting_offset;
}

void RendererRD::TextureStorage::free_decal_data()
{
	if (decal_buffer.is_valid()) {
		RD::free_rid(decal_buffer);
		decal_buffer = RID();
	}

	if (decals != nullptr) {
		memdelete_arr(decals);
		decals = nullptr;
	}

	if (decal_sort != nullptr) {
		memdelete_arr(decal_sort);
		decal_sort = nullptr;
	}
}

void RendererRD::TextureStorage::set_max_decals(const uint32_t p_max_decals)
{
	max_decals = p_max_decals;
	uint32_t decal_buffer_size = max_decals * sizeof(DecalData);
	decals = memnew_arr(DecalData, max_decals);
	decal_sort = memnew_arr_template<InstanceSort<DecalInstance, Decal>>(max_decals);
	decal_buffer = RD::storage_buffer_create(decal_buffer_size);
}

void RendererRD::TextureStorage::update_decal_buffer(
	const PagedArray<RID>& p_decals, const Transform3D& p_camera_xform)
{
	Transform3D uv_xform;
	uv_xform.basis.scale(Vector3(2.0, 1.0, 2.0));
	uv_xform.origin = Vector3(-1.0, 0.0, -1.0);

	uint32_t decals_size = p_decals.size();

	decal_count = 0;

	for (uint32_t i = 0; i < decals_size; i++) {
		if (decal_count == max_decals) {
			break;
		}

		DecalInstance* decal_instance = decal_instance_owner.get_or_null(p_decals[i]);
		if (!decal_instance) {
			continue;
		}
		Decal* decal = decal_owner.get_or_null(decal_instance->first.first);

		Transform3D xform = decal_instance->first.second;

		real_t distance = p_camera_xform.origin.distance_to(xform.origin);

		if (std::get<7>(*decal)) {
			float fade_begin = std::get<8>(*decal);
			float fade_length = std::get<9>(*decal);

			if (distance > fade_begin) {
				if (distance > fade_begin + fade_length) {
					continue; // do not use this decal, its invisible
				}
			}
		}

		decal_sort[decal_count].instance = decal_instance;
		decal_sort[decal_count].base = decal;
		decal_sort[decal_count].depth = distance - decal_instance->second.first;
		decal_count++;
	}

	if (decal_count > 0) {
		SortArray<InstanceSort<DecalInstance, Decal>> sort_array;
		sort_array.sort(decal_sort, decal_count);
	}

	bool using_forward_ids = ForwardIDStorage::uses_forward_ids();
	for (uint32_t i = 0; i < decal_count; i++) {
		DecalInstance* decal_instance = decal_sort[i].instance;
		Decal* decal = decal_sort[i].base;

		if (using_forward_ids) {
			ForwardIDStorage::map_forward_id(FORWARD_ID_TYPE_DECAL, decal_instance->second.second.first, i,
				RendererCompositor::get_frame_number());
		}

		decal_instance->second.second.second = std::get<6>(*decal);

		float fade = 1.0;

		if (std::get<7>(*decal)) {
			const real_t distance = decal_sort[i].depth + decal_instance->second.first;
			const float fade_begin = std::get<8>(*decal);
			const float fade_length = std::get<9>(*decal);

			if (distance > fade_begin) {
				// Use `smoothstep()` to make opacity changes more gradual and less noticeable to
				// the player.
				fade =
					Math::smoothstep(0.0f, 1.0f, 1.0f - float(distance - fade_begin) / fade_length);
			}
		}

		DecalData& dd = decals[i];

		Vector3 decal_extents = std::get<1>(*decal) / 2;

		Transform3D scale_xform;
		scale_xform.basis.scale(decal_extents);

		Transform3D xform = decal_instance->first.second;

		Transform3D camera_inverse_xform = p_camera_xform.affine_inverse();

		Transform3D to_decal_xform =
			(camera_inverse_xform * xform * scale_xform * uv_xform).affine_inverse();
		MaterialStorage::store_transform(to_decal_xform, dd.xform);

		Vector3 normal = xform.basis.get_column(Vector3::AXIS_Y).normalized();
		normal = camera_inverse_xform.basis.xform(normal); // camera is normalized, so fine

		dd.normal[0] = normal.x;
		dd.normal[1] = normal.y;
		dd.normal[2] = normal.z;
		dd.normal_fade = std::get<12>(*decal);

		RID albedo_tex = std::get<2>(*decal)[RSE::DECAL_TEXTURE_ALBEDO];
		RID emission_tex = std::get<2>(*decal)[RSE::DECAL_TEXTURE_EMISSION];
		if (albedo_tex.is_valid()) {
			Rect2 rect = decal_atlas_get_texture_rect(albedo_tex);
			dd.albedo_rect[0] = rect.position.x;
			dd.albedo_rect[1] = rect.position.y;
			dd.albedo_rect[2] = rect.size.x;
			dd.albedo_rect[3] = rect.size.y;
		}
		else {
			if (!emission_tex.is_valid()) {
				continue; // no albedo, no emission, no decal.
			}
			dd.albedo_rect[0] = 0;
			dd.albedo_rect[1] = 0;
			dd.albedo_rect[2] = 0;
			dd.albedo_rect[3] = 0;
		}

		RID normal_tex = std::get<2>(*decal)[RSE::DECAL_TEXTURE_NORMAL];

		if (normal_tex.is_valid()) {
			Rect2 rect = decal_atlas_get_texture_rect(normal_tex);
			dd.normal_rect[0] = rect.position.x;
			dd.normal_rect[1] = rect.position.y;
			dd.normal_rect[2] = rect.size.x;
			dd.normal_rect[3] = rect.size.y;

			Basis normal_xform = camera_inverse_xform.basis * xform.basis.orthonormalized();
			MaterialStorage::store_basis_3x4(normal_xform, dd.normal_xform);
		}
		else {
			dd.normal_rect[0] = 0;
			dd.normal_rect[1] = 0;
			dd.normal_rect[2] = 0;
			dd.normal_rect[3] = 0;
		}

		RID orm_tex = std::get<2>(*decal)[RSE::DECAL_TEXTURE_ORM];
		if (orm_tex.is_valid()) {
			Rect2 rect = decal_atlas_get_texture_rect(orm_tex);
			dd.orm_rect[0] = rect.position.x;
			dd.orm_rect[1] = rect.position.y;
			dd.orm_rect[2] = rect.size.x;
			dd.orm_rect[3] = rect.size.y;
		}
		else {
			dd.orm_rect[0] = 0;
			dd.orm_rect[1] = 0;
			dd.orm_rect[2] = 0;
			dd.orm_rect[3] = 0;
		}

		if (emission_tex.is_valid()) {
			Rect2 rect = decal_atlas_get_texture_rect(emission_tex);
			dd.emission_rect[0] = rect.position.x;
			dd.emission_rect[1] = rect.position.y;
			dd.emission_rect[2] = rect.size.x;
			dd.emission_rect[3] = rect.size.y;
		}
		else {
			dd.emission_rect[0] = 0;
			dd.emission_rect[1] = 0;
			dd.emission_rect[2] = 0;
			dd.emission_rect[3] = 0;
		}

		Color modulate = std::get<5>(*decal).srgb_to_linear();
		dd.modulate[0] = modulate.r;
		dd.modulate[1] = modulate.g;
		dd.modulate[2] = modulate.b;
		dd.modulate[3] = modulate.a * fade;
		dd.emission_energy = std::get<3>(*decal) * fade;
		dd.albedo_mix = std::get<4>(*decal);
		dd.mask = std::get<6>(*decal);
		dd.upper_fade = std::get<10>(*decal);
		dd.lower_fade = std::get<11>(*decal);

		// hook for subclass to do further processing.
		if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
			RendererSceneRenderImplementation::RenderForwardClustered::setup_added_decal(xform, decal_extents);
		}
	}

	if (decal_count > 0 && decal_buffer.is_valid()) {
		RD::buffer_update(decal_buffer, 0, sizeof(DecalData) * decal_count, decals);
	}
}

RID RendererRD::TextureStorage::RenderTarget::get_framebuffer()
{
	// We can't resolve into our overridden buffer as it won't be marked as a resolve buffer.
	// This is only applicable when OpenXR is used and 2D rendering is skipped.

	if (msaa != RSE::VIEWPORT_MSAA_DISABLED && overridden_color.is_null()) {
		// Render into our MSAA buffer and resolve into our color buffer.
		return FramebufferCacheRD::get_cache_multiview(view_count, color_multisample, color);
	}
	else {
		// Note that if we're using an overridden color buffer, we're likely cycling through a
		// texture chain. this is where our framebuffer cache comes in clutch..

		return FramebufferCacheRD::get_cache_multiview(
			view_count, overridden_color.is_valid() ? overridden_color : color);
	}
}

void RendererRD::TextureStorage::_clear_render_target(RenderTarget* rt)
{
	// clear overrides, we assume these are freed by the object that created them
	rt->overridden_color = RID();
	rt->overridden_depth = RID();
	rt->overridden_velocity = RID();
	rt->overridden_cached_slices.clear(); // these are automatically freed when their parent
										  // textures are freed so just clear

	// free in reverse dependency order
	if (rt->framebuffer_uniform_set.is_valid()) {
		rt->framebuffer_uniform_set = RID(); // chain deleted
	}

	if (rt->color.is_valid()) {
		RD::free_rid(rt->color);
	}
	rt->color_slices.clear(); // these are automatically freed.

	if (rt->color_multisample.is_valid()) {
		RD::free_rid(rt->color_multisample);
	}

	if (rt->backbuffer.is_valid()) {
		RD::free_rid(rt->backbuffer);
		rt->backbuffer = RID();
		rt->backbuffer_mipmaps.clear();
		rt->backbuffer_uniform_set = RID(); // chain deleted
	}

	_render_target_clear_sdf(rt);

	rt->color = RID();
	rt->color_multisample = RID();
	if (rt->texture.is_valid()) {
		Texture* tex = get_texture(rt->texture);
		tex->render_target = nullptr;
	}
}

void RendererRD::TextureStorage::_update_render_target(RenderTarget* rt)
{
	if (rt->overridden_color.is_valid()) {
		return;
	}

	if (rt->texture.is_null()) {
		rt->texture = texture_allocate();

		Texture tex;
		tex.type = TYPE_2D;
		tex.is_render_target = true;
		tex.render_target = rt;
		tex.path = "Render Target (Internal)";

		texture_owner.initialize_rid(rt->texture, tex);
	}

	_clear_render_target(rt);

	if (rt->size.width == 0 || rt->size.height == 0) {
		return;
	}

	rt->color_format = render_target_get_color_format(rt->use_hdr, false);
	rt->color_format_srgb = render_target_get_color_format(rt->use_hdr, true);

	if (rt->use_hdr) {
		rt->image_format = rt->is_transparent ? Image::FORMAT_RGBAH : Image::FORMAT_RGBH;
	}
	else {
		rt->image_format = rt->is_transparent ? Image::FORMAT_RGBA8 : Image::FORMAT_RGB8;
	}

	RDC::TextureFormat rd_color_attachment_format;
	RDD::TextureView rd_view;
	{ // attempt register
		rd_color_attachment_format.format = rt->color_format;
		rd_color_attachment_format.width = rt->size.width;
		rd_color_attachment_format.height = rt->size.height;
		rd_color_attachment_format.depth = 1;
		rd_color_attachment_format.array_layers =
			rt->view_count; // for stereo we create two (or more) layers, need to see if we can make
							// fallback work like this too if we don't have multiview
		rd_color_attachment_format.mipmaps = 1;
		if (rd_color_attachment_format.array_layers >
			1) { // why are we not using rt->texture_type ??
			rd_color_attachment_format.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;
		}
		else {
			rd_color_attachment_format.texture_type = RDC::TEXTURE_TYPE_2D;
		}
		rd_color_attachment_format.samples = RDC::TEXTURE_SAMPLES_1;
		rd_color_attachment_format.usage_bits = render_target_get_color_usage_bits(false);
		rd_color_attachment_format.shareable_formats.push_back(rt->color_format);
		rd_color_attachment_format.shareable_formats.push_back(rt->color_format_srgb);
		if (rt->msaa != RSE::VIEWPORT_MSAA_DISABLED) {
			rd_color_attachment_format.is_resolve_buffer = true;
		}
	}

	// TODO see if we can lazy create this once we actually use it as we may not need to create this
	// if we have an overridden color buffer...
	rt->color = RD::texture_create(rd_color_attachment_format, rd_view);
	ERR_FAIL_COND(rt->color.is_null());

	if (rt->msaa != RSE::VIEWPORT_MSAA_DISABLED) {
		// Use the texture format of the color attachment for the multisample color attachment.
		RDC::TextureFormat rd_color_multisample_format = rd_color_attachment_format;
		const RDC::TextureSamples texture_samples[RSE::VIEWPORT_MSAA_MAX] = {
			RDC::TEXTURE_SAMPLES_1,
			RDC::TEXTURE_SAMPLES_2,
			RDC::TEXTURE_SAMPLES_4,
			RDC::TEXTURE_SAMPLES_8,
		};
		rd_color_multisample_format.samples = texture_samples[rt->msaa];
		rd_color_multisample_format.usage_bits = render_target_get_color_usage_bits(true);
		RDD::TextureView rd_view_multisample;
		rd_color_multisample_format.is_resolve_buffer = false;
		rd_color_multisample_format.is_discardable = true;
		rt->color_multisample =
			RD::texture_create(rd_color_multisample_format, rd_view_multisample);
		ERR_FAIL_COND(rt->color_multisample.is_null());
	}

	{ // update texture

		Texture* tex = get_texture(rt->texture);

		// free existing textures
		if (RD::texture_is_valid(tex->rd_texture)) {
			RD::free_rid(tex->rd_texture);
		}
		if (RD::texture_is_valid(tex->rd_texture_srgb)) {
			RD::free_rid(tex->rd_texture_srgb);
		}

		tex->rd_texture = RID();
		tex->rd_texture_srgb = RID();
		tex->render_target = rt;

		// create shared textures to the color buffer,
		// so transparent can be supported
		RD::TextureView view;
		view.format_override = rt->color_format;
		if (!rt->is_transparent) {
			view.swizzle_a = RDC::TEXTURE_SWIZZLE_ONE;
		}
		tex->rd_texture = RD::texture_create_shared(view, rt->color);
		if (rt->color_format_srgb != RDC::DATA_FORMAT_MAX) {
			view.format_override = rt->color_format_srgb;
			tex->rd_texture_srgb = RD::texture_create_shared(view, rt->color);
		}
		tex->rd_view = view;
		tex->width = rt->size.width;
		tex->height = rt->size.height;
		tex->width_2d = rt->size.width;
		tex->height_2d = rt->size.height;
		tex->rd_format = rt->color_format;
		tex->rd_format_srgb = rt->color_format_srgb;
		tex->format = rt->image_format;
		tex->validated_format = rt->use_hdr ? Image::FORMAT_RGBAH : Image::FORMAT_RGBA8;
		Vector<RID> proxies = tex->proxies; // make a copy, since update may change it
		for (int i = 0; i < proxies.size(); i++) {
			texture_proxy_update(proxies[i], rt->texture);
		}
	}
}

void RendererRD::TextureStorage::_create_render_target_backbuffer(RenderTarget* rt)
{
	ERR_FAIL_COND(rt->backbuffer.is_valid());

	uint32_t mipmaps_required =
		Image::get_image_required_mipmaps(rt->size.width, rt->size.height, Image::FORMAT_RGBA8);
	RDC::TextureFormat tf;
	tf.format = rt->color_format;
	tf.width = rt->size.width;
	tf.height = rt->size.height;
	tf.texture_type = RDC::TEXTURE_TYPE_2D;
	tf.usage_bits = RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT |
					RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT;
	tf.mipmaps = mipmaps_required;

	rt->backbuffer = RD::texture_create(tf, RDD::TextureView());
	RD::set_resource_name(rt->backbuffer, "Render Target Back Buffer");
	rt->backbuffer_mipmap0 =
		RD::texture_create_shared_from_slice(RD::TextureView(), rt->backbuffer, 0, 0);
	RD::set_resource_name(rt->backbuffer_mipmap0, "Back Buffer slice mipmap 0");

	{
		Vector<RID> fb_tex;
		fb_tex.push_back(rt->backbuffer_mipmap0);
		rt->backbuffer_fb = RD::framebuffer_create(fb_tex);
	}

	if (rt->framebuffer_uniform_set.is_valid() &&
		RD::uniform_set_is_valid(rt->framebuffer_uniform_set)) {
		// the new one will require the backbuffer.
		RD::free_rid(rt->framebuffer_uniform_set);
		rt->framebuffer_uniform_set = RID();
	}
	// create mipmaps
	for (uint32_t i = 1; i < mipmaps_required; i++) {
		RID mipmap = RD::texture_create_shared_from_slice(RD::TextureView(), rt->backbuffer, 0, i);
		RD::set_resource_name(mipmap, "Back Buffer slice mip: " + itos(i));

		rt->backbuffer_mipmaps.push_back(mipmap);
	}
}

RID RendererRD::TextureStorage::render_target_create()
{
	RenderTarget render_target;

	render_target.was_used = false;
	render_target.clear_requested = false;

	_update_render_target(&render_target);
	return render_target_owner.make_rid(render_target);
}

void RendererRD::TextureStorage::render_target_free(RID p_rid)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_rid);

	_clear_render_target(rt);

	if (rt->texture.is_valid()) {
		Texture* tex = get_texture(rt->texture);
		tex->is_render_target = false;
		texture_free(rt->texture);
	}

	render_target_owner.free(p_rid);
}

void RendererRD::TextureStorage::render_target_set_position(RID p_render_target, int p_x, int p_y)
{
	// unused for this render target
}

Point2i RendererRD::TextureStorage::render_target_get_position(RID p_render_target)
{
	// unused for this render target
	return Point2i();
}

void RendererRD::TextureStorage::render_target_set_size(
	RID p_render_target, int p_width, int p_height, uint32_t p_view_count)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	if (rt->size.x != p_width || rt->size.y != p_height || rt->view_count != p_view_count) {
		rt->size.x = p_width;
		rt->size.y = p_height;
		rt->view_count = p_view_count;
		_update_render_target(rt);
	}
}

Size2i RendererRD::TextureStorage::render_target_get_size(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, Size2i());

	return rt->size;
}

RID RendererRD::TextureStorage::render_target_get_texture(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	return rt->texture;
}

void RendererRD::TextureStorage::render_target_set_override(RID p_render_target,
	RID p_color_texture, RID p_depth_texture, RID p_velocity_texture, RID p_velocity_depth_texture)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	rt->overridden_color = p_color_texture;
	rt->overridden_depth = p_depth_texture;
	rt->overridden_velocity = p_velocity_texture;
	rt->overridden_velocity_depth = p_velocity_depth_texture;
}

RID RendererRD::TextureStorage::render_target_get_override_color(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	return rt->overridden_color;
}

RID RendererRD::TextureStorage::render_target_get_override_depth(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	return rt->overridden_depth;
}

RID RendererRD::TextureStorage::render_target_get_override_depth_slice(
	RID p_render_target, const uint32_t p_layer)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	if (rt->overridden_depth.is_null()) {
		return RID();
	}
	else if (rt->view_count == 1) {
		return rt->overridden_depth;
	}
	else {
		RenderTarget::SliceKey key(rt->overridden_depth, p_layer);

		if (!rt->overridden_cached_slices.has(key)) {
			rt->overridden_cached_slices[key] = RD::texture_create_shared_from_slice(
				RD::TextureView(), rt->overridden_depth, p_layer, 0);
		}

		return rt->overridden_cached_slices[key];
	}
}

RID RendererRD::TextureStorage::render_target_get_override_velocity(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	return rt->overridden_velocity;
}

RID RendererRD::TextureStorage::render_target_get_override_velocity_slice(
	RID p_render_target, const uint32_t p_layer)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	if (rt->overridden_velocity.is_null()) {
		return RID();
	}
	else if (rt->view_count == 1) {
		return rt->overridden_velocity;
	}
	else {
		RenderTarget::SliceKey key(rt->overridden_velocity, p_layer);

		if (!rt->overridden_cached_slices.has(key)) {
			rt->overridden_cached_slices[key] = RD::texture_create_shared_from_slice(
				RD::TextureView(), rt->overridden_velocity, p_layer, 0);
		}

		return rt->overridden_cached_slices[key];
	}
}

RID RendererRD::TextureStorage::render_target_get_override_velocity_depth(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	return rt->overridden_velocity_depth;
}

void RendererRD::TextureStorage::render_target_set_render_region(
	RID p_render_target, const Rect2i& p_render_region)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	rt->render_region = p_render_region;
}

Rect2i RendererRD::TextureStorage::render_target_get_render_region(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, Rect2i());

	return rt->render_region;
}

void RendererRD::TextureStorage::render_target_set_subsampled_enabled(
	RID p_render_target, bool p_enabled)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	rt->subsampled_enabled = p_enabled;
}

bool RendererRD::TextureStorage::render_target_is_subsampled_enabled(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, false);

	return rt->subsampled_enabled;
}

void RendererRD::TextureStorage::render_target_set_subsampled_allowed(
	RID p_render_target, bool p_allowed)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	rt->subsampled_allowed = p_allowed;
}

bool RendererRD::TextureStorage::render_target_is_subsampled_allowed(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, false);

	return rt->subsampled_allowed;
}

void RendererRD::TextureStorage::render_target_set_transparent(
	RID p_render_target, bool p_is_transparent)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	rt->is_transparent = p_is_transparent;
	_update_render_target(rt);
}

bool RendererRD::TextureStorage::render_target_get_transparent(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, false);

	return rt->is_transparent;
}

void RendererRD::TextureStorage::render_target_set_direct_to_screen(
	RID p_render_target, bool p_value)
{
}

bool RendererRD::TextureStorage::render_target_get_direct_to_screen(RID p_render_target)
{
	return false;
}

bool RendererRD::TextureStorage::render_target_was_used(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, false);
	return rt->was_used;
}

void RendererRD::TextureStorage::render_target_set_as_unused(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	rt->was_used = false;
}

void RendererRD::TextureStorage::render_target_set_msaa(
	RID p_render_target, RSE::ViewportMSAA p_msaa)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	if (p_msaa == rt->msaa) {
		return;
	}

	rt->msaa = p_msaa;
	_update_render_target(rt);
}

RSE::ViewportMSAA RendererRD::TextureStorage::render_target_get_msaa(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RSE::VIEWPORT_MSAA_DISABLED);

	return rt->msaa;
}

void RendererRD::TextureStorage::render_target_set_msaa_needs_resolve(
	RID p_render_target, bool p_needs_resolve)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	rt->msaa_needs_resolve = p_needs_resolve;
}

bool RendererRD::TextureStorage::render_target_get_msaa_needs_resolve(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, false);

	return rt->msaa_needs_resolve;
}

void RendererRD::TextureStorage::render_target_do_msaa_resolve(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	if (!rt->msaa_needs_resolve) {
		return;
	}
	RD::draw_list_end();
	rt->msaa_needs_resolve = false;
}

void RendererRD::TextureStorage::render_target_set_use_hdr(RID p_render_target, bool p_use_hdr)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	if (p_use_hdr == rt->use_hdr) {
		return;
	}

	rt->use_hdr = p_use_hdr;
	_update_render_target(rt);
}

bool RendererRD::TextureStorage::render_target_is_using_hdr(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, false);

	return rt->use_hdr;
}

void RendererRD::TextureStorage::render_target_set_use_debanding(
	RID p_render_target, bool p_use_debanding)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	rt->use_debanding = p_use_debanding;
}

bool RendererRD::TextureStorage::render_target_is_using_debanding(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, false);

	return rt->use_debanding;
}

RID RendererRD::TextureStorage::render_target_get_rd_framebuffer(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	return rt->get_framebuffer();
}

RID RendererRD::TextureStorage::render_target_get_rd_texture(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	if (rt->overridden_color.is_valid()) {
		return rt->overridden_color;
	}
	else {
		return rt->color;
	}
}

RID RendererRD::TextureStorage::render_target_get_rd_texture_slice(
	RID p_render_target, uint32_t p_layer)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	if (rt->view_count == 1) {
		return rt->color;
	}
	else {
		ERR_FAIL_UNSIGNED_INDEX_V(p_layer, rt->view_count, RID());
		if (rt->color_slices.is_empty()) {
			for (uint32_t v = 0; v < rt->view_count; v++) {
				RID slice =
					RD::texture_create_shared_from_slice(RD::TextureView(), rt->color, v, 0);
				rt->color_slices.push_back(slice);
			}
		}
		return rt->color_slices[p_layer];
	}
}

RID RendererRD::TextureStorage::render_target_get_rd_texture_msaa(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	return rt->color_multisample;
}

RID RendererRD::TextureStorage::render_target_get_rd_backbuffer(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());
	return rt->backbuffer;
}

RID RendererRD::TextureStorage::render_target_get_rd_backbuffer_framebuffer(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	if (!rt->backbuffer.is_valid()) {
		_create_render_target_backbuffer(rt);
	}

	return rt->backbuffer_fb;
}

void RendererRD::TextureStorage::render_target_request_clear(
	RID p_render_target, const Color& p_clear_color)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	rt->clear_requested = true;
	rt->clear_color = p_clear_color;
}

bool RendererRD::TextureStorage::render_target_is_clear_requested(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, false);
	return rt->clear_requested;
}

Color RendererRD::TextureStorage::render_target_get_clear_request_color(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, Color());
	return rt->clear_color;
}

void RendererRD::TextureStorage::render_target_disable_clear_request(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	rt->clear_requested = false;
}

void RendererRD::TextureStorage::render_target_do_clear_request(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	if (!rt->clear_requested) {
		return;
	}
	Vector<Color> clear_colors;
	clear_colors.push_back(rt->use_hdr ? rt->clear_color.srgb_to_linear() : rt->clear_color);
	const Vector<Color> clear_colors_const = clear_colors;

	// Begin a draw list on the render target's framebuffer
	if (rt->rd_framebuffer.is_valid()) {
        RD::DrawListID draw_list = RD::draw_list_begin(
            rt->rd_framebuffer, RenderingDevice::DRAW_CLEAR_COLOR_0, clear_colors);
        if (draw_list != RDC::INVALID_ID) {
            RD::draw_list_end();
        }
    }

	rt->clear_requested = false;
	rt->msaa_needs_resolve = false;
}

void RendererRD::TextureStorage::render_target_set_sdf_size_and_scale(
	RID p_render_target, RSE::ViewportSDFOversize p_size, RSE::ViewportSDFScale p_scale)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	if (rt->sdf_oversize == p_size && rt->sdf_scale == p_scale) {
		return;
	}

	rt->sdf_oversize = p_size;
	rt->sdf_scale = p_scale;

	_render_target_clear_sdf(rt);
}

Rect2i RendererRD::TextureStorage::_render_target_get_sdf_rect(const RenderTarget* rt)
{
	Size2i margin;
	int scale;
	switch (rt->sdf_oversize) {
	case RSE::VIEWPORT_SDF_OVERSIZE_100_PERCENT: {
		scale = 100;
	} break;
	case RSE::VIEWPORT_SDF_OVERSIZE_120_PERCENT: {
		scale = 120;
	} break;
	case RSE::VIEWPORT_SDF_OVERSIZE_150_PERCENT: {
		scale = 150;
	} break;
	case RSE::VIEWPORT_SDF_OVERSIZE_200_PERCENT: {
		scale = 200;
	} break;
	default: {
		ERR_PRINT("Invalid viewport SDF oversize, defaulting to 100%.");
		scale = 100;
	} break;
	}

	margin = (rt->size * scale / 100) - rt->size;

	Rect2i r(Vector2i(), rt->size);
	r.position -= margin;
	r.size += margin * 2;

	return r;
}

Rect2i RendererRD::TextureStorage::render_target_get_sdf_rect(RID p_render_target)
{
	const RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, Rect2i());

	return _render_target_get_sdf_rect(rt);
}

void RendererRD::TextureStorage::render_target_mark_sdf_enabled(RID p_render_target, bool p_enabled)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	rt->sdf_enabled = p_enabled;
}

bool RendererRD::TextureStorage::render_target_is_sdf_enabled(RID p_render_target)
{
	const RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, false);

	return rt->sdf_enabled;
}

RID RendererRD::TextureStorage::render_target_get_sdf_texture(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());
	if (rt->sdf_buffer_read.is_null()) {
		// no texture, create a dummy one for the 2D uniform set
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		memset(pv.ptrw(), 0, 16 * 4);
		Vector<Vector<uint8_t>> vpv;
		vpv.push_back(pv);
		rt->sdf_buffer_read = RD::texture_create(tformat, RDD::TextureView(), vpv);
	}

	return rt->sdf_buffer_read;
}

void RendererRD::TextureStorage::_render_target_clear_sdf(RenderTarget* rt)
{
	if (rt->sdf_buffer_read.is_valid()) {
		RD::free_rid(rt->sdf_buffer_read);
		rt->sdf_buffer_read = RID();
	}
	if (rt->sdf_buffer_write_fb.is_valid()) {
		RD::free_rid(rt->sdf_buffer_write);
		RD::free_rid(rt->sdf_buffer_process[0]);
		RD::free_rid(rt->sdf_buffer_process[1]);
		rt->sdf_buffer_write = RID();
		rt->sdf_buffer_write_fb = RID();
		rt->sdf_buffer_process[0] = RID();
		rt->sdf_buffer_process[1] = RID();
		rt->sdf_buffer_process_uniform_sets[0] = RID();
		rt->sdf_buffer_process_uniform_sets[1] = RID();
	}
}

RID RendererRD::TextureStorage::render_target_get_sdf_framebuffer(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	if (rt->sdf_buffer_write_fb.is_null()) {
		_render_target_allocate_sdf(rt);
	}

	return rt->sdf_buffer_write_fb;
}

void RendererRD::TextureStorage::render_target_sdf_process(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	ERR_FAIL_COND(rt->sdf_buffer_write_fb.is_null());

	RenderTargetSDFPushConstant push_constant;

	Rect2i r = _render_target_get_sdf_rect(rt);

	push_constant.size[0] = r.size.width;
	push_constant.size[1] = r.size.height;
	push_constant.stride = 0;
	push_constant.shift = 0;
	push_constant.base_size[0] = r.size.width;
	push_constant.base_size[1] = r.size.height;

	bool shrink = false;

	switch (rt->sdf_scale) {
	case RSE::VIEWPORT_SDF_SCALE_50_PERCENT: {
		push_constant.size[0] >>= 1;
		push_constant.size[1] >>= 1;
		push_constant.shift = 1;
		shrink = true;
	} break;
	case RSE::VIEWPORT_SDF_SCALE_25_PERCENT: {
		push_constant.size[0] >>= 2;
		push_constant.size[1] >>= 2;
		push_constant.shift = 2;
		shrink = true;
	} break;
	default: {
	};
	}

	RD::ComputeListID compute_list = RD::compute_list_begin();

	RD::compute_list_bind_uniform_set(
		compute_list, rt->sdf_buffer_process_uniform_sets[1], 0); // fill [0]
	RD::compute_list_set_push_constant(
		compute_list, &push_constant, sizeof(RenderTargetSDFPushConstant));

	RD::compute_list_dispatch_threads(
		compute_list, push_constant.size[0], push_constant.size[1], 1);

	int stride =
		Math::nearest_power_of_2_templated(MAX(push_constant.size[0], push_constant.size[1]) / 2);

	RD::compute_list_add_barrier(compute_list);
	bool swap = false;

	// jumpflood
	while (stride > 0) {
		RD::compute_list_bind_uniform_set(
			compute_list, rt->sdf_buffer_process_uniform_sets[swap ? 1 : 0], 0);
		push_constant.stride = stride;
		RD::compute_list_set_push_constant(
			compute_list, &push_constant, sizeof(RenderTargetSDFPushConstant));
		RD::compute_list_dispatch_threads(
			compute_list, push_constant.size[0], push_constant.size[1], 1);
		stride /= 2;
		swap = !swap;
		RD::compute_list_add_barrier(compute_list);
	}

	RD::compute_list_bind_uniform_set(
		compute_list, rt->sdf_buffer_process_uniform_sets[swap ? 1 : 0], 0);
	RD::compute_list_set_push_constant(
		compute_list, &push_constant, sizeof(RenderTargetSDFPushConstant));
	RD::compute_list_dispatch_threads(
		compute_list, push_constant.size[0], push_constant.size[1], 1);

	RD::compute_list_end();
}

void RendererRD::TextureStorage::render_target_copy_to_back_buffer(
	RID p_render_target, const Rect2i& p_region, bool p_gen_mipmaps)
{
	ERR_FAIL_COND(!CopyEffects::is_initialized());

	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	if (!rt->backbuffer.is_valid()) {
		_create_render_target_backbuffer(rt);
	}

	Rect2i region;
	if (p_region == Rect2i()) {
		region.size = rt->size;
	}
	else {
		region = Rect2i(Size2i(), rt->size).intersection(p_region);
		if (region.size == Size2i()) {
			return; // nothing to do
		}
	}

	// TODO figure out stereo support here

	if (RendererSceneRenderRD::_render_buffers_can_be_storage()) {
		CopyEffects::copy_to_rect(
			rt->color, rt->backbuffer_mipmap0, region, false, false, false, !rt->use_hdr, true);
	}
	else {
		Rect2 src_rect = Rect2(region);
		src_rect.position /= Size2(rt->size);
		src_rect.size /= Size2(rt->size);
		CopyEffects::copy_to_fb_rect(rt->color, rt->backbuffer_fb, region, false, false, false,
			false, RID(), false, true, false, false, src_rect);
	}

	if (!p_gen_mipmaps) {
		return;
	}
	RD::draw_command_begin_label("Gaussian Blur Mipmaps");
	// then mipmap blur
	RID prev_texture = rt->color; // use color, not backbuffer, as bb has mipmaps.

	Size2i texture_size = rt->size;

	for (int i = 0; i < rt->backbuffer_mipmaps.size(); i++) {
		region.position.x >>= 1;
		region.position.y >>= 1;
		region.size = Size2i(region.size.x >> 1, region.size.y >> 1).maxi(1);
		texture_size = Size2i(texture_size.x >> 1, texture_size.y >> 1).maxi(1);

		RID mipmap = rt->backbuffer_mipmaps[i];
		if (RendererSceneRenderRD::_render_buffers_can_be_storage()) {
			CopyEffects::gaussian_blur(prev_texture, mipmap, region, texture_size, !rt->use_hdr);
		}
		else {
			CopyEffects::gaussian_blur_raster(prev_texture, mipmap, region, texture_size);
		}
		prev_texture = mipmap;
	}
	RD::draw_command_end_label();
}

void RendererRD::TextureStorage::render_target_clear_back_buffer(
	RID p_render_target, const Rect2i& p_region, const Color& p_color)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	ERR_FAIL_COND(!CopyEffects::is_initialized());

	if (!rt->backbuffer.is_valid()) {
		_create_render_target_backbuffer(rt);
	}

	Rect2i region;
	if (p_region == Rect2i()) {
		region.size = rt->size;
	}
	else {
		region = Rect2i(Size2i(), rt->size).intersection(p_region);
		if (region.size == Size2i()) {
			return; // nothing to do
		}
	}

	// Single texture copy for backbuffer.
	if (RendererSceneRenderRD::_render_buffers_can_be_storage()) {
		CopyEffects::set_color(rt->backbuffer_mipmap0, p_color, region, !rt->use_hdr);
	}
	else {
		CopyEffects::set_color_raster(rt->backbuffer_mipmap0, p_color, region);
	}
}

void RendererRD::TextureStorage::render_target_gen_back_buffer_mipmaps(
	RID p_render_target, const Rect2i& p_region)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	ERR_FAIL_COND(!CopyEffects::is_initialized());

	if (!rt->backbuffer.is_valid()) {
		_create_render_target_backbuffer(rt);
	}

	Rect2i region;
	if (p_region == Rect2i()) {
		region.size = rt->size;
	}
	else {
		region = Rect2i(Size2i(), rt->size).intersection(p_region);
		if (region.size == Size2i()) {
			return; // nothing to do
		}
	}
	RD::draw_command_begin_label("Gaussian Blur Mipmaps Pass 2");
	// then mipmap blur
	RID prev_texture = rt->backbuffer_mipmap0;
	Size2i texture_size = rt->size;

	for (int i = 0; i < rt->backbuffer_mipmaps.size(); i++) {
		region.position.x >>= 1;
		region.position.y >>= 1;
		region.size = Size2i(region.size.x >> 1, region.size.y >> 1).maxi(1);
		texture_size = Size2i(texture_size.x >> 1, texture_size.y >> 1).maxi(1);

		RID mipmap = rt->backbuffer_mipmaps[i];

		if (RendererSceneRenderRD::_render_buffers_can_be_storage()) {
			CopyEffects::gaussian_blur(prev_texture, mipmap, region, texture_size, !rt->use_hdr);
		}
		else {
			CopyEffects::gaussian_blur_raster(prev_texture, mipmap, region, texture_size);
		}
		prev_texture = mipmap;
	}
	RD::draw_command_end_label();
}

RID RendererRD::TextureStorage::render_target_get_framebuffer_uniform_set(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());
	return rt->framebuffer_uniform_set;
}

RID RendererRD::TextureStorage::render_target_get_backbuffer_uniform_set(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());
	return rt->backbuffer_uniform_set;
}

void RendererRD::TextureStorage::render_target_set_framebuffer_uniform_set(
	RID p_render_target, RID p_uniform_set)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	rt->framebuffer_uniform_set = p_uniform_set;
}

void RendererRD::TextureStorage::render_target_set_backbuffer_uniform_set(
	RID p_render_target, RID p_uniform_set)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);
	rt->backbuffer_uniform_set = p_uniform_set;
}

void RendererRD::TextureStorage::render_target_set_vrs_mode(
	RID p_render_target, RSE::ViewportVRSMode p_mode)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	rt->vrs_mode = p_mode;
}

RSE::ViewportVRSMode RendererRD::TextureStorage::render_target_get_vrs_mode(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RSE::VIEWPORT_VRS_DISABLED);

	return rt->vrs_mode;
}

void RendererRD::TextureStorage::render_target_set_vrs_update_mode(
	RID p_render_target, RSE::ViewportVRSUpdateMode p_mode)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	rt->vrs_update_mode = p_mode;
}

RSE::ViewportVRSUpdateMode RendererRD::TextureStorage::render_target_get_vrs_update_mode(
	RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RSE::VIEWPORT_VRS_UPDATE_DISABLED);

	return rt->vrs_update_mode;
}

void RendererRD::TextureStorage::render_target_set_vrs_texture(RID p_render_target, RID p_texture)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL(rt);

	rt->vrs_texture = p_texture;
}

RID RendererRD::TextureStorage::render_target_get_vrs_texture(RID p_render_target)
{
	RenderTarget* rt = render_target_owner.get_or_null(p_render_target);
	ERR_FAIL_NULL_V(rt, RID());

	return rt->vrs_texture;
}

RDC::DataFormat RendererRD::TextureStorage::render_target_get_color_format(
	bool p_use_hdr, bool p_srgb)
{
	if (p_use_hdr) {
		return RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
	}
	else {
		return p_srgb ? RDC::DATA_FORMAT_R8G8B8A8_SRGB : RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	}
}

uint32_t RendererRD::TextureStorage::render_target_get_color_usage_bits(bool p_msaa)
{
	if (p_msaa) {
		return RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
	}
	else {
		// FIXME: Storage bit should only be requested when FSR is required.
		return RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT |
			   RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT;
	}
}

void RendererRD::TextureStorage::_render_target_allocate_sdf(
	RendererRD::TextureStorage::RenderTarget* p_render_target)
{
}

void RendererRD::TextureStorage::texture_drawable_generate_mipmaps(RID p_texture) {}

RendererRD::TextureStorage::TextureType RendererRD::TextureStorage::texture_get_type(RID p_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, TYPE_2D);
	return tex->type;
}

int RendererRD::TextureStorage::texture_get_layers(RID p_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, 0);
	return tex->layers;
}

Size2i RendererRD::TextureStorage::texture_2d_get_size(RID p_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, Size2i());
	return Size2i(tex->width, tex->height);
}

uint32_t RendererRD::TextureStorage::decal_instance_get_forward_id(RID p_decal_instance)
{
	DecalInstance* di = decal_instance_owner.get_or_null(p_decal_instance);
	ERR_FAIL_NULL_V(di, 0);
	return di->second.second.first;
}

using LocalTextureToRDFormat = std::tuple<RDC::DataFormat, RDC::DataFormat, RDC::TextureSwizzle, RDC::TextureSwizzle, RDC::TextureSwizzle, RDC::TextureSwizzle>;
static LocalTextureToRDFormat make_local_texture_to_rd_format()
{
	return LocalTextureToRDFormat(RDC::DATA_FORMAT_MAX, RDC::DATA_FORMAT_MAX, RDC::TEXTURE_SWIZZLE_R, RDC::TEXTURE_SWIZZLE_G, RDC::TEXTURE_SWIZZLE_B, RDC::TEXTURE_SWIZZLE_A);
}

static Ref<Image> _map_image_to_rd_format(
	const Ref<Image>& p_image, LocalTextureToRDFormat& r_format)
{
	Ref<Image> image = p_image;
	switch (p_image->get_format()) {
	case Image::FORMAT_L8: {
		std::get<0>(r_format) = RDC::DATA_FORMAT_R8_UNORM;
		std::get<2>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case Image::FORMAT_LA8: {
		std::get<0>(r_format) = RDC::DATA_FORMAT_R8G8_UNORM;
		std::get<2>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_G;
	} break;
	case Image::FORMAT_R8: {
		std::get<0>(r_format) = RDC::DATA_FORMAT_R8_UNORM;
		std::get<2>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case Image::FORMAT_RG8: {
		std::get<0>(r_format) = RDC::DATA_FORMAT_R8G8_UNORM;
		std::get<2>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case Image::FORMAT_RGB8: {
		image = Ref<Image>(memnew(Image(p_image->get_width(), p_image->get_height(),
			p_image->has_mipmaps(), p_image->get_format(), p_image->get_data())));
		image->convert(Image::FORMAT_RGBA8);
		std::get<0>(r_format) = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		std::get<1>(r_format) = RDC::DATA_FORMAT_R8G8B8A8_SRGB;
		std::get<2>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case Image::FORMAT_RGBA8: {
		std::get<0>(r_format) = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		std::get<1>(r_format) = RDC::DATA_FORMAT_R8G8B8A8_SRGB;
	} break;
	case Image::FORMAT_RGBA4444: {
		std::get<0>(r_format) = RDC::DATA_FORMAT_B4G4R4A4_UNORM_PACK16;
		std::get<2>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case Image::FORMAT_RGB565: {
		std::get<0>(r_format) = RDC::DATA_FORMAT_B5G6R5_UNORM_PACK16;
		std::get<2>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case Image::FORMAT_RF: {
		std::get<0>(r_format) = RDC::DATA_FORMAT_R32_SFLOAT;
		std::get<2>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case Image::FORMAT_RGF: {
		std::get<0>(r_format) = RDC::DATA_FORMAT_R32G32_SFLOAT;
		std::get<2>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		std::get<3>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		std::get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		std::get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case Image::FORMAT_RGBAF: {
		std::get<0>(r_format) = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
	} break;
	case Image::FORMAT_RGBAH: {
		std::get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
	} break;
	default: {
		image = Ref<Image>(memnew(Image(p_image->get_width(), p_image->get_height(),
			p_image->has_mipmaps(), p_image->get_format(), p_image->get_data())));
		image->convert(Image::FORMAT_RGBA8);
		std::get<0>(r_format) = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		std::get<1>(r_format) = RDC::DATA_FORMAT_R8G8B8A8_SRGB;
	} break;
	}
	return image;
}

void RendererRD::TextureStorage::texture_2d_initialize(RID p_texture, const Ref<Image>& p_image)
{
	ERR_FAIL_COND(p_image.is_null() || p_image->is_empty());

	LocalTextureToRDFormat ret_format = make_local_texture_to_rd_format();
	Ref<Image> image = _map_image_to_rd_format(p_image, ret_format);

	Texture texture;
	texture.type = TYPE_2D;
	texture.width = p_image->get_width();
	texture.height = p_image->get_height();
	texture.width_2d = texture.width;
	texture.height_2d = texture.height;
	texture.depth = 1;
	texture.layers = 1;
	texture.mipmaps = image->get_mipmap_count() + 1;
	texture.format = p_image->get_format();
	texture.validated_format = image->get_format();
	texture.image = p_image;
	texture.rd_type = RDC::TEXTURE_TYPE_2D;
	texture.rd_format = std::get<0>(ret_format);
	texture.rd_format_srgb = std::get<1>(ret_format);

	RDC::TextureFormat tf;
	tf.format = texture.rd_format;
	tf.width = texture.width;
	tf.height = texture.height;
	tf.depth = 1;
	tf.array_layers = 1;
	tf.mipmaps = texture.mipmaps;
	tf.texture_type = RDC::TEXTURE_TYPE_2D;
	tf.samples = RDC::TEXTURE_SAMPLES_1;
	tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT |
					RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT;
	if (texture.rd_format_srgb != RDC::DATA_FORMAT_MAX) {
		tf.shareable_formats.push_back(texture.rd_format);
		tf.shareable_formats.push_back(texture.rd_format_srgb);
	}

	RD::TextureView rd_view;
	rd_view.swizzle_r = std::get<2>(ret_format);
	rd_view.swizzle_g = std::get<3>(ret_format);
	rd_view.swizzle_b = std::get<4>(ret_format);
	rd_view.swizzle_a = std::get<5>(ret_format);

	Vector<Vector<uint8_t>> data_slices;
	data_slices.push_back(image->get_data());

	texture.rd_texture = RD::texture_create(tf, rd_view, data_slices);
	ERR_FAIL_COND(texture.rd_texture.is_null());

	if (texture.rd_format_srgb != RDC::DATA_FORMAT_MAX) {
		RD::TextureView srgb_view = rd_view;
		srgb_view.format_override = texture.rd_format_srgb;
		texture.rd_texture_srgb = RD::texture_create_shared(srgb_view, texture.rd_texture);
		if (texture.rd_texture_srgb.is_null()) {
			RD::free_rid(texture.rd_texture);
			ERR_FAIL_COND(texture.rd_texture_srgb.is_null());
		}
	}

	texture.is_render_target = false;
	texture.rd_view = rd_view;
	texture.is_proxy = false;

	texture_owner.initialize_rid(p_texture, texture);
}

void RendererRD::TextureStorage::texture_2d_layered_initialize(
	RID p_texture, const Vector<Ref<Image>>& p_layers, RSE::TextureLayeredType p_layered_type)
{
	ERR_FAIL_COND(p_layers.is_empty());
	Texture texture;
	texture.type = TYPE_LAYERED;
	texture.layered_type = p_layered_type;
	texture.width = p_layers[0]->get_width();
	texture.height = p_layers[0]->get_height();
	texture.layers = p_layers.size();
	texture_owner.initialize_rid(p_texture, texture);
}

void RendererRD::TextureStorage::texture_3d_initialize(RID p_texture, Image::Format p_format,
	int p_width, int p_height, int p_depth, bool p_mipmaps, const Vector<Ref<Image>>& p_data)
{
	Texture texture;
	texture.type = TYPE_3D;
	texture.width = p_width;
	texture.height = p_height;
	texture.depth = p_depth;
	texture.format = p_format;
	texture_owner.initialize_rid(p_texture, texture);
}

void RendererRD::TextureStorage::initialize()
{
	{ // create default textures
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			// Opaque white.
			pv.set(i * 4 + 0, 255);
			pv.set(i * 4 + 1, 255);
			pv.set(i * 4 + 2, 255);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_WHITE] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}

		for (int i = 0; i < 16; i++) {
			// Opaque black.
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_BLACK] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}

		for (int i = 0; i < 16; i++) {
			// Transparent black.
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 0);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_TRANSPARENT] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}

		for (int i = 0; i < 16; i++) {
			// Opaque normal map "flat" color.
			pv.set(i * 4 + 0, 128);
			pv.set(i * 4 + 1, 128);
			pv.set(i * 4 + 2, 255);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_NORMAL] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}

		for (int i = 0; i < 16; i++) {
			// Opaque flowmap "flat" color.
			pv.set(i * 4 + 0, 255);
			pv.set(i * 4 + 1, 128);
			pv.set(i * 4 + 2, 255);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_ANISO] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}

		{
			RDC::TextureFormat tf;
			tf.format = RDC::DATA_FORMAT_D16_UNORM;
			tf.width = 4;
			tf.height = 4;
			tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT |
							RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
			tf.texture_type = RDC::TEXTURE_TYPE_2D;

			Vector<uint8_t> sv;
			sv.resize(16 * 2);
			uint16_t* ptr = (uint16_t*)sv.ptrw();
			for (int i = 0; i < 16; i++) {
				ptr[i] = Math::make_half_float(1.0f);
			}

			default_rd_textures[DEFAULT_RD_TEXTURE_DEPTH] =
				RD::texture_create(tf, RDD::TextureView());
			RD::texture_update(default_rd_textures[DEFAULT_RD_TEXTURE_DEPTH], 0, sv);
		}
	}

	{ // create default black cubemap array
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.array_layers = 6;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_CUBE_ARRAY;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			for (int i = 0; i < 6; i++) {
				vpv.push_back(pv);
			}
			default_rd_textures[DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_BLACK] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
	}

	{ // create default white cubemap array
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.array_layers = 6;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_CUBE_ARRAY;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 255);
			pv.set(i * 4 + 1, 255);
			pv.set(i * 4 + 2, 255);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			for (int i = 0; i < 6; i++) {
				vpv.push_back(pv);
			}
			default_rd_textures[DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_WHITE] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
	}

	{ // create default transparent cubemap array
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.array_layers = 6;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_CUBE_ARRAY;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 0);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			for (int i = 0; i < 6; i++) {
				vpv.push_back(pv);
			}
			default_rd_textures[DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_TRANSPARENT] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
	}

	{ // create default black cubemap
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.array_layers = 6;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_CUBE;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			for (int i = 0; i < 6; i++) {
				vpv.push_back(pv);
			}
			default_rd_textures[DEFAULT_RD_TEXTURE_CUBEMAP_BLACK] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
	}

	{ // create default white cubemap
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.array_layers = 6;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_CUBE;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 255);
			pv.set(i * 4 + 1, 255);
			pv.set(i * 4 + 2, 255);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			for (int i = 0; i < 6; i++) {
				vpv.push_back(pv);
			}
			default_rd_textures[DEFAULT_RD_TEXTURE_CUBEMAP_WHITE] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
	}

	{ // create default transparent cubemap
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.array_layers = 6;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_CUBE;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 0);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			for (int i = 0; i < 6; i++) {
				vpv.push_back(pv);
			}
			default_rd_textures[DEFAULT_RD_TEXTURE_CUBEMAP_TRANSPARENT] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
	}

	{ // create default 3D
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.depth = 4;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_3D;

		Vector<uint8_t> pv;
		pv.resize(64 * 4);
		for (int i = 0; i < 64; i++) {
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_3D_BLACK] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
		for (int i = 0; i < 64; i++) {
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 0);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_3D_TRANSPARENT] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
		for (int i = 0; i < 64; i++) {
			pv.set(i * 4 + 0, 255);
			pv.set(i * 4 + 1, 255);
			pv.set(i * 4 + 2, 255);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_3D_WHITE] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
	}

	{ // Creates a default 2D texture array filled with a white color.
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.array_layers = 1;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 255);
			pv.set(i * 4 + 1, 255);
			pv.set(i * 4 + 2, 255);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
	}

	{ // Creates a default 2D texture array filled with a black color.
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.array_layers = 1;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
	}

	{ // Creates a default 2D texture array filled with a transparent color.
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.array_layers = 1;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 0);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_2D_ARRAY_TRANSPARENT] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
	}

	{ // create default array normal
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.array_layers = 1;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 128);
			pv.set(i * 4 + 1, 128);
			pv.set(i * 4 + 2, 255);
			pv.set(i * 4 + 3, 255);
		}

		{
			Vector<Vector<uint8_t>> vpv;
			vpv.push_back(pv);
			default_rd_textures[DEFAULT_RD_TEXTURE_2D_ARRAY_NORMAL] =
				RD::texture_create(tformat, RDD::TextureView(), vpv);
		}
	}

	{ // create default array depth
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_D16_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.array_layers = 1;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT |
							 RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;

		Vector<uint8_t> sv;
		sv.resize(16 * 2);
		uint16_t* ptr = (uint16_t*)sv.ptrw();
		for (int i = 0; i < 16; i++) {
			ptr[i] = Math::make_half_float(1.0f);
		}

		default_rd_textures[DEFAULT_RD_TEXTURE_2D_ARRAY_DEPTH] =
			RD::texture_create(tformat, RDD::TextureView());
		RD::texture_update(default_rd_textures[DEFAULT_RD_TEXTURE_2D_ARRAY_DEPTH], 0, sv);
	}

	{ // default decal atlas texture
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 255);
		}

		Vector<Vector<uint8_t>> vpv;
		vpv.push_back(pv);
		std::get<1>(decal_atlas) = RD::texture_create(tformat, RDD::TextureView(), vpv);
		std::get<2>(decal_atlas) = std::get<1>(decal_atlas);
	}

	{ // default area light atlas texture
		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tformat.width = 4;
		tformat.height = 4;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D;

		Vector<uint8_t> pv;
		pv.resize(16 * 4);
		for (int i = 0; i < 16; i++) {
			pv.set(i * 4 + 0, 0);
			pv.set(i * 4 + 1, 0);
			pv.set(i * 4 + 2, 0);
			pv.set(i * 4 + 3, 255);
		}

		Vector<Vector<uint8_t>> vpv;
		vpv.push_back(pv);
		std::get<1>(area_light_atlas) = RD::texture_create(tformat, RDD::TextureView(), vpv);
	}

	{
		Vector<String> sdf_modes;
		sdf_modes.push_back("\n#define MODE_LOAD\n");
		sdf_modes.push_back("\n#define MODE_LOAD_SHRINK\n");
		sdf_modes.push_back("\n#define MODE_PROCESS\n");
		sdf_modes.push_back("\n#define MODE_PROCESS_OPTIMIZED\n");
		sdf_modes.push_back("\n#define MODE_STORE\n");
		sdf_modes.push_back("\n#define MODE_STORE_SHRINK\n");

		rt_sdf_shader.initialize(sdf_modes);
		rt_sdf_shader_version = rt_sdf_shader.version_create();
	}

	constexpr int placeholder_size = 4;
	texture_2d_placeholder =
		Image::create_empty(placeholder_size, placeholder_size, false, Image::FORMAT_RGBA8);
	for (int i = 0; i < placeholder_size * placeholder_size; i++) {
		const int x = i % placeholder_size;
		const int y = i / placeholder_size;
		texture_2d_placeholder->set_pixel(
			x, y, (x + y) % 2 == 0 ? Color(1, 0, 1) : Color(0, 0, 0));
	}

	texture_2d_array_placeholder.push_back(texture_2d_placeholder);

	for (int i = 0; i < 6; i++) {
		cubemap_placeholder.push_back(texture_2d_placeholder);
	}

	Ref<Image> texture_2d_placeholder_rotated;
	texture_2d_placeholder_rotated.instantiate();
	texture_2d_placeholder_rotated->copy_internals_from(texture_2d_placeholder);
	texture_2d_placeholder_rotated->rotate_90(CLOCKWISE);
	for (int i = 0; i < 4; i++) {
		texture_3d_placeholder.push_back(
			i % 2 == 0 ? texture_2d_placeholder : texture_2d_placeholder_rotated);
	}
}

void RendererRD::TextureStorage::texture_2d_update(
	RID p_texture, const Ref<Image>& p_image, int p_layer)
{
	ERR_FAIL_COND(p_image.is_null() || p_image->is_empty());

	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);
	ERR_FAIL_COND(tex->is_render_target);
	ERR_FAIL_COND(p_image->get_width() != tex->width || p_image->get_height() != tex->height);
	ERR_FAIL_COND(p_image->get_format() != tex->format);

	if (tex->type == TYPE_LAYERED) {
		ERR_FAIL_INDEX(p_layer, tex->layers);
	}

	tex->image_cache_2d.unref();
	tex->image = p_image;

	LocalTextureToRDFormat f = make_local_texture_to_rd_format();
	Ref<Image> validated = _map_image_to_rd_format(p_image, f);
	RD::texture_update(tex->rd_texture, p_layer, validated->get_data());
}

void RendererRD::TextureStorage::texture_3d_update(RID p_texture, const Vector<Ref<Image>>& p_data)
{
}

void RendererRD::TextureStorage::texture_drawable_initialize(RID p_texture, int p_width,
	int p_height, RenderingServerEnums::TextureDrawableFormat p_format, const Color& p_color,
	bool p_depth)
{
	Texture* texture = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(texture);

	if (texture->rd_texture.is_valid()) {
		free(texture->rd_texture);
		texture->rd_texture = RID();
	}

	RDC::TextureFormat rd_format;
	rd_format.width = p_width;
	rd_format.height = p_height;
	rd_format.depth = 1;
	rd_format.array_layers = 1;
	rd_format.mipmaps = 1;
	rd_format.texture_type = RDC::TEXTURE_TYPE_2D;
	rd_format.samples = RDC::TEXTURE_SAMPLES_1;

	RDD::TextureView rd_view;

	if (p_depth) {
		rd_format.format = RDC::DATA_FORMAT_D32_SFLOAT;
		rd_format.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT |
							   RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
							   RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT;
	}
	else {
		switch (p_format) {
		case RenderingServerEnums::TEXTURE_DRAWABLE_FORMAT_RGBA8: {
			rd_format.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		} break;
		case RenderingServerEnums::TEXTURE_DRAWABLE_FORMAT_RGBA8_SRGB: {
			rd_format.format = RDC::DATA_FORMAT_R8G8B8A8_SRGB;
		} break;
		case RenderingServerEnums::TEXTURE_DRAWABLE_FORMAT_RGBAH: {
			rd_format.format = RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
		} break;
		case RenderingServerEnums::TEXTURE_DRAWABLE_FORMAT_RGBAF: {
			rd_format.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
		} break;
		default: {
			rd_format.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		} break;
		}

		rd_format.usage_bits =
			RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT |
			RDC::TEXTURE_USAGE_STORAGE_BIT | RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT |
			RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;
	}

	Vector<Vector<uint8_t>> initial_data;

	if (!p_depth &&
		(p_color.r != 0.0f || p_color.g != 0.0f || p_color.b != 0.0f || p_color.a != 0.0f)) {
		Vector<uint8_t> buffer;
		buffer.resize(p_width * p_height * 4);
		uint8_t* w = buffer.ptrw();
		uint8_t r = uint8_t(CLAMP(p_color.r * 255.0f, 0.0f, 255.0f));
		uint8_t g = uint8_t(CLAMP(p_color.g * 255.0f, 0.0f, 255.0f));
		uint8_t b = uint8_t(CLAMP(p_color.b * 255.0f, 0.0f, 255.0f));
		uint8_t a = uint8_t(CLAMP(p_color.a * 255.0f, 0.0f, 255.0f));

		for (int i = 0; i < p_width * p_height; i++) {
			w[i * 4 + 0] = r;
			w[i * 4 + 1] = g;
			w[i * 4 + 2] = b;
			w[i * 4 + 3] = a
;
		}
		initial_data.push_back(buffer);
	}

	texture->rd_texture = RD::texture_create(rd_format, rd_view, initial_data);
	ERR_FAIL_COND(texture->rd_texture.is_null());

	texture->width = p_width;
	texture->height = p_height;
	texture->depth = 1;
	texture->layers = 1;
	texture->mipmaps = 1;
	texture->type = TextureType::TYPE_2D;
	texture->rd_type = rd_format.texture_type;
	texture->rd_format = rd_format.format;
	texture->is_render_target = true;
}

void RendererRD::TextureStorage::texture_set_format(RID p_texture, Image::Format p_format) {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

using namespace RendererRD;

bool RendererRD::LightStorage::free(RID p_rid)
{
	if (owns_reflection_probe(p_rid)) {
		reflection_probe_free(p_rid);
		return true;
	}
	else if (owns_reflection_atlas(p_rid)) {
		reflection_atlas_free(p_rid);
		return true;
	}
	else if (owns_reflection_probe_instance(p_rid)) {
		reflection_probe_instance_free(p_rid);
		return true;
	}
	else if (owns_light(p_rid)) {
		light_free(p_rid);
		return true;
	}
	else if (owns_light_instance(p_rid)) {
		light_instance_free(p_rid);
		return true;
	}
	else if (owns_lightmap(p_rid)) {
		lightmap_free(p_rid);
		return true;
	}
	else if (owns_lightmap_instance(p_rid)) {
		lightmap_instance_free(p_rid);
		return true;
	}
	else if (owns_shadow_atlas(p_rid)) {
		shadow_atlas_free(p_rid);
		return true;
	}

	return false;
}

ForwardIDType RendererRD::LightStorage::_light_type_to_forward_id_type(RSE::LightType p_type)
{
	switch (p_type) {
	case RSE::LIGHT_OMNI: {
		return FORWARD_ID_TYPE_OMNI_LIGHT;
	} break;
	case RSE::LIGHT_SPOT: {
		return FORWARD_ID_TYPE_SPOT_LIGHT;
	} break;
	case RSE::LIGHT_AREA: {
		return FORWARD_ID_TYPE_AREA_LIGHT;
	} break;
	default: {
		CRASH_NOW_MSG("Supplied LightType has no equivalent forward type.");
	} break;
	}
	return FORWARD_ID_TYPE_OMNI_LIGHT; // unreachable
}

void RendererRD::LightStorage::_light_initialize(RID p_light, RSE::LightType p_type)
{
	Light light;
	light.type = p_type;

	light.param[RSE::LIGHT_PARAM_ENERGY] = 1.0;
	light.param[RSE::LIGHT_PARAM_INDIRECT_ENERGY] = 1.0;
	light.param[RSE::LIGHT_PARAM_VOLUMETRIC_FOG_ENERGY] = 1.0;
	light.param[RSE::LIGHT_PARAM_SPECULAR] = 0.5;
	light.param[RSE::LIGHT_PARAM_RANGE] = 1.0;
	light.param[RSE::LIGHT_PARAM_SIZE] = 0.0;
	light.param[RSE::LIGHT_PARAM_ATTENUATION] = 1.0;
	light.param[RSE::LIGHT_PARAM_SPOT_ANGLE] = 45;
	light.param[RSE::LIGHT_PARAM_SPOT_ATTENUATION] = 1.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_MAX_DISTANCE] = 0;
	light.param[RSE::LIGHT_PARAM_SHADOW_SPLIT_1_OFFSET] = 0.1;
	light.param[RSE::LIGHT_PARAM_SHADOW_SPLIT_2_OFFSET] = 0.3;
	light.param[RSE::LIGHT_PARAM_SHADOW_SPLIT_3_OFFSET] = 0.6;
	light.param[RSE::LIGHT_PARAM_SHADOW_FADE_START] = 0.8;
	light.param[RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS] = 1.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_BIAS] = 0.02;
	light.param[RSE::LIGHT_PARAM_SHADOW_OPACITY] = 1.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_BLUR] = 0;
	light.param[RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE] = 20.0;
	light.param[RSE::LIGHT_PARAM_TRANSMITTANCE_BIAS] = 0.05;
	light.param[RSE::LIGHT_PARAM_INTENSITY] = p_type == RSE::LIGHT_DIRECTIONAL ? 100000.0 : 1000.0;

	light_owner.initialize_rid(p_light, light);
}

RID RendererRD::LightStorage::directional_light_allocate() { return light_owner.allocate_rid(); }

void RendererRD::LightStorage::directional_light_initialize(RID p_light)
{
	_light_initialize(p_light, RSE::LIGHT_DIRECTIONAL);
}

RID RendererRD::LightStorage::omni_light_allocate() { return light_owner.allocate_rid(); }

void RendererRD::LightStorage::omni_light_initialize(RID p_light)
{
	_light_initialize(p_light, RSE::LIGHT_OMNI);
}

RID RendererRD::LightStorage::spot_light_allocate() { return light_owner.allocate_rid(); }

void RendererRD::LightStorage::spot_light_initialize(RID p_light)
{
	_light_initialize(p_light, RSE::LIGHT_SPOT);
}

RID RendererRD::LightStorage::area_light_allocate() { return light_owner.allocate_rid(); }

void RendererRD::LightStorage::area_light_initialize(RID p_rid)
{
	_light_initialize(p_rid, RSE::LIGHT_AREA);
}

void RendererRD::LightStorage::light_free(RID p_rid)
{
	light_set_projector(p_rid, RID());	  // clear projector
	light_area_set_texture(p_rid, RID()); // clear area texture

	// delete the texture
	Light* light = light_owner.get_or_null(p_rid);
	light->dependency.deleted_notify(p_rid);
	light_owner.free(p_rid);
}

void RendererRD::LightStorage::light_set_color(RID p_light, const Color& p_color)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->color = p_color;
}

void RendererRD::LightStorage::light_set_param(RID p_light, RSE::LightParam p_param, float p_value)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);
	ERR_FAIL_INDEX(p_param, RSE::LIGHT_PARAM_MAX);

	if (light->param[p_param] == p_value) {
		return;
	}

	switch (p_param) {
	case RSE::LIGHT_PARAM_RANGE:
	case RSE::LIGHT_PARAM_SPOT_ANGLE:
	case RSE::LIGHT_PARAM_SHADOW_MAX_DISTANCE:
	case RSE::LIGHT_PARAM_SHADOW_SPLIT_1_OFFSET:
	case RSE::LIGHT_PARAM_SHADOW_SPLIT_2_OFFSET:
	case RSE::LIGHT_PARAM_SHADOW_SPLIT_3_OFFSET:
	case RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS:
	case RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE:
	case RSE::LIGHT_PARAM_SHADOW_BIAS: {
		light->version++;
		light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
	} break;
	case RSE::LIGHT_PARAM_SIZE: {
		if ((light->param[p_param] > CMP_EPSILON) != (p_value > CMP_EPSILON)) {
			// changing from no size to size and the opposite
			light->dependency.changed_notify(
				Dependency::DEPENDENCY_CHANGED_LIGHT_SOFT_SHADOW_AND_PROJECTOR);
		}
	} break;
	default: {
	}
	}

	light->param[p_param] = p_value;
}

void RendererRD::LightStorage::light_set_shadow(RID p_light, bool p_enabled)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);
	light->shadow = p_enabled;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void RendererRD::LightStorage::light_set_projector(RID p_light, RID p_texture)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	if (light->projector == p_texture) {
		return;
	}

	ERR_FAIL_COND(p_texture.is_valid() && !RendererRD::TextureStorage::owns_texture(p_texture));

	if (light->type != RSE::LIGHT_DIRECTIONAL && light->projector.is_valid()) {
		RendererRD::TextureStorage::texture_remove_from_decal_atlas(
			light->projector, light->type == RSE::LIGHT_OMNI);
	}

	light->projector = p_texture;

	if (light->type != RSE::LIGHT_DIRECTIONAL) {
		if (light->projector.is_valid()) {
			RendererRD::TextureStorage::texture_add_to_decal_atlas(
				light->projector, light->type == RSE::LIGHT_OMNI);
		}
		light->dependency.changed_notify(
			Dependency::DEPENDENCY_CHANGED_LIGHT_SOFT_SHADOW_AND_PROJECTOR);
	}
}

void RendererRD::LightStorage::light_set_negative(RID p_light, bool p_enable)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->negative = p_enable;
}

void RendererRD::LightStorage::light_set_cull_mask(RID p_light, uint32_t p_mask)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->cull_mask = p_mask;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_CULL_MASK);
}

void RendererRD::LightStorage::light_set_distance_fade(
	RID p_light, bool p_enabled, float p_begin, float p_shadow, float p_length)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->distance_fade = p_enabled;
	light->distance_fade_begin = p_begin;
	light->distance_fade_shadow = p_shadow;
	light->distance_fade_length = p_length;
}

void RendererRD::LightStorage::light_set_reverse_cull_face_mode(RID p_light, bool p_enabled)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->reverse_cull = p_enabled;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void RendererRD::LightStorage::light_set_shadow_caster_mask(RID p_light, uint32_t p_caster_mask)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->shadow_caster_mask = p_caster_mask;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

uint32_t RendererRD::LightStorage::light_get_shadow_caster_mask(RID p_light)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, 0);

	return light->shadow_caster_mask;
}

void RendererRD::LightStorage::light_set_bake_mode(RID p_light, RSE::LightBakeMode p_bake_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->bake_mode = p_bake_mode;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void RendererRD::LightStorage::light_set_max_sdfgi_cascade(RID p_light, uint32_t p_cascade)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->max_sdfgi_cascade = p_cascade;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void RendererRD::LightStorage::light_omni_set_shadow_mode(
	RID p_light, RSE::LightOmniShadowMode p_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->omni_shadow_mode = p_mode;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);

	if (p_mode == RSE::LIGHT_OMNI_SHADOW_DUAL_PARABOLOID) {
		shadow_dual_paraboloid_used = true;
	}
	else if (p_mode == RSE::LIGHT_OMNI_SHADOW_CUBE) {
		shadow_cubemaps_used = true;
	}
}

RSE::LightOmniShadowMode RendererRD::LightStorage::light_omni_get_shadow_mode(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_OMNI_SHADOW_CUBE);

	return light->omni_shadow_mode;
}

void RendererRD::LightStorage::light_directional_set_shadow_mode(
	RID p_light, RSE::LightDirectionalShadowMode p_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->directional_shadow_mode = p_mode;
	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void RendererRD::LightStorage::light_directional_set_blend_splits(RID p_light, bool p_enable)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->directional_blend_splits = p_enable;
	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

bool RendererRD::LightStorage::light_directional_get_blend_splits(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, false);

	return light->directional_blend_splits;
}

void RendererRD::LightStorage::light_directional_set_sky_mode(
	RID p_light, RSE::LightDirectionalSkyMode p_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->directional_sky_mode = p_mode;
}

RSE::LightDirectionalSkyMode RendererRD::LightStorage::light_directional_get_sky_mode(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_AND_SKY);

	return light->directional_sky_mode;
}

RSE::LightDirectionalShadowMode RendererRD::LightStorage::light_directional_get_shadow_mode(
	RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL);

	return light->directional_shadow_mode;
}

void RendererRD::LightStorage::light_area_set_size(RID p_light, const Vector2& p_size)
{
	Light* light = light_owner.get_or_null(p_light);
	light->area_size = p_size.maxf(0.0f);
	// The range in which objects are illuminated change, so the z-range of the shadow map needs to
	// adjust accordingly.
	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

Vector2 RendererRD::LightStorage::light_area_get_size(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	return light->area_size;
}

void RendererRD::LightStorage::light_area_set_normalize_energy(RID p_light, bool p_enabled)
{
	Light* light = light_owner.get_or_null(p_light);
	light->area_normalize_energy = p_enabled;
}

bool RendererRD::LightStorage::light_area_get_normalize_energy(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	return light->area_normalize_energy;
}

void RendererRD::LightStorage::light_area_set_texture(RID p_light, RID p_texture)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	if (light->area_texture == p_texture) {
		return;
	}

	ERR_FAIL_COND(p_texture.is_valid() && !RendererRD::TextureStorage::owns_texture(p_texture));

	if (light->area_texture.is_valid()) {
		RendererRD::TextureStorage::texture_remove_from_area_light_atlas(light->area_texture);
	}

	light->area_texture = p_texture;

	if (light->area_texture.is_valid()) {
		RendererRD::TextureStorage::texture_add_to_area_light_atlas(light->area_texture);
	}
	light->dependency.changed_notify(
		Dependency::DEPENDENCY_CHANGED_LIGHT_SOFT_SHADOW_AND_PROJECTOR);
}

RID RendererRD::LightStorage::light_area_get_texture(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	return light->area_texture;
}

uint32_t RendererRD::LightStorage::light_get_max_sdfgi_cascade(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, 0);

	return light->max_sdfgi_cascade;
}

RSE::LightBakeMode RendererRD::LightStorage::light_get_bake_mode(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_BAKE_DISABLED);

	return light->bake_mode;
}

uint64_t RendererRD::LightStorage::light_get_version(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, 0);

	return light->version;
}

uint32_t RendererRD::LightStorage::light_get_cull_mask(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, 0);

	return light->cull_mask;
}

AABB RendererRD::LightStorage::light_get_aabb(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, AABB());

	switch (light->type) {
	case RSE::LIGHT_SPOT: {
		float len = light->param[RSE::LIGHT_PARAM_RANGE];
		float angle = Math::deg_to_rad(light->param[RSE::LIGHT_PARAM_SPOT_ANGLE]);

		if (angle > Math::PI * 0.5) {
			// Light casts backwards as well.
			return AABB(Vector3(-1, -1, -1) * len, Vector3(2, 2, 2) * len);
		}

		float size = Math::sin(angle) * len;
		return AABB(Vector3(-size, -size, -len), Vector3(size * 2, size * 2, len));
	};
	case RSE::LIGHT_OMNI: {
		float r = light->param[RSE::LIGHT_PARAM_RANGE];
		return AABB(-Vector3(r, r, r), Vector3(r, r, r) * 2);
	};
	case RSE::LIGHT_AREA: {
		float len = light->param[RSE::LIGHT_PARAM_RANGE];
		float width = light->area_size.x / 2.0 + len;
		float height = light->area_size.y / 2.0 + len;
		return AABB(-Vector3(width, height, 0), Vector3(width * 2, height * 2, -len));
	};
	case RSE::LIGHT_DIRECTIONAL: {
		return AABB();
	};
	}

	ERR_FAIL_V(AABB());
}

Dependency* RendererRD::LightStorage::light_get_dependency(RID p_light)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, nullptr);

	return &light->dependency;
}

RID RendererRD::LightStorage::light_instance_create(RID p_light)
{
	RID li = light_instance_owner.make_rid(LightInstance());

	LightInstance* light_instance = light_instance_owner.get_or_null(li);

	light_instance->self = li;
	light_instance->light = p_light;
	light_instance->light_type = light_get_type(p_light);
	if (light_instance->light_type != RSE::LIGHT_DIRECTIONAL) {
		ForwardIDType forward_id_type = _light_type_to_forward_id_type(light_instance->light_type);
		light_instance->forward_id = ForwardIDStorage::allocate_forward_id(forward_id_type);
	}

	return li;
}

void RendererRD::LightStorage::light_instance_free(RID p_light)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light);

	// remove from shadow atlases..
	for (const RID& E : light_instance->shadow_atlases) {
		ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(E);
		ERR_CONTINUE(!std::get<9>(*shadow_atlas).has(p_light));
		uint32_t key = std::get<9>(*shadow_atlas)[p_light];
		uint32_t q = (key >> QUADRANT_SHIFT) & 0x3;
		uint32_t s = key & SHADOW_INDEX_MASK;

		std::get<0>(std::get<1>(std::get<0>(*shadow_atlas)[q]).write[s]) = RID();

		if (key & OMNI_LIGHT_FLAG) {
			// Omni lights use two atlas spots, make sure to clear the other as well
			std::get<0>(std::get<1>(std::get<0>(*shadow_atlas)[q]).write[s + 1]) = RID();
		}

		std::get<9>(*shadow_atlas).erase(p_light);
	}

	if (light_instance->light_type != RSE::LIGHT_DIRECTIONAL) {
		ForwardIDType forward_id_type = _light_type_to_forward_id_type(light_instance->light_type);
		ForwardIDStorage::free_forward_id(forward_id_type, light_instance->forward_id);
	}
	light_instance_owner.free(p_light);
}

void RendererRD::LightStorage::light_instance_set_transform(
	RID p_light_instance, const Transform3D& p_transform)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	light_instance->transform = p_transform;
}

void RendererRD::LightStorage::light_instance_set_aabb(RID p_light_instance, const AABB& p_aabb)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	light_instance->aabb = p_aabb;
}

void RendererRD::LightStorage::light_instance_set_shadow_transform(RID p_light_instance,
	const Projection& p_projection, const Transform3D& p_transform, float p_far, float p_split,
	int p_pass, float p_shadow_texel_size, float p_bias_scale, float p_range_begin,
	const Vector2& p_uv_scale)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	ERR_FAIL_INDEX(p_pass, 6);

	std::get<0>(light_instance->shadow_transform[p_pass]) = p_projection;
	std::get<1>(light_instance->shadow_transform[p_pass]) = p_transform;
	std::get<2>(light_instance->shadow_transform[p_pass]) = p_far;
	std::get<3>(light_instance->shadow_transform[p_pass]) = p_split;
	std::get<4>(light_instance->shadow_transform[p_pass]) = p_bias_scale;
	std::get<6>(light_instance->shadow_transform[p_pass]) = p_range_begin;
	std::get<5>(light_instance->shadow_transform[p_pass]) = p_shadow_texel_size;
	std::get<8>(light_instance->shadow_transform[p_pass]) = p_uv_scale;
}

void RendererRD::LightStorage::light_instance_mark_visible(RID p_light_instance)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	light_instance->last_scene_pass = RendererSceneRenderRD::get_scene_pass();
}

void RendererRD::LightStorage::free_light_data()
{
	if (directional_light_buffer.is_valid()) {
		RD::free_rid(directional_light_buffer);
		directional_light_buffer = RID();
	}

	if (omni_light_buffer.is_valid()) {
		RD::free_rid(omni_light_buffer);
		omni_light_buffer = RID();
	}

	if (spot_light_buffer.is_valid()) {
		RD::free_rid(spot_light_buffer);
		spot_light_buffer = RID();
	}

	if (area_light_buffer.is_valid()) {
		RD::free_rid(area_light_buffer);
		area_light_buffer = RID();
	}

	if (directional_lights != nullptr) {
		memdelete_arr(directional_lights);
		directional_lights = nullptr;
	}

	if (omni_lights != nullptr) {
		memdelete_arr(omni_lights);
		omni_lights = nullptr;
	}

	if (spot_lights != nullptr) {
		memdelete_arr(spot_lights);
		spot_lights = nullptr;
	}

	if (area_lights != nullptr) {
		memdelete_arr(area_lights);
		area_lights = nullptr;
	}

	if (omni_light_sort != nullptr) {
		memdelete_arr(omni_light_sort);
		omni_light_sort = nullptr;
	}

	if (spot_light_sort != nullptr) {
		memdelete_arr(spot_light_sort);
		spot_light_sort = nullptr;
	}

	if (area_light_sort != nullptr) {
		memdelete_arr(area_light_sort);
		area_light_sort = nullptr;
	}
}

void RendererRD::LightStorage::initialize()
{
	directional_shadow_size = 4096;
	directional_shadow_use_16_bits = true;
	using_lightmap_array = true;

	uint64_t textures_per_stage = RD::limit_get(RDC::LIMIT_MAX_TEXTURES_PER_SHADER_STAGE);
	int lm_count = (textures_per_stage <= 256) ? 32 : 1024;
	lightmap_textures.resize(lm_count);
	shadowmask_textures.resize(lm_count);

	RID default_white_array = TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
	for (int i = 0; i < lm_count; i++) {
		lightmap_textures.write[i] = default_white_array;
		shadowmask_textures.write[i] = default_white_array;
	}
}

void RendererRD::LightStorage::set_max_lights(const uint32_t p_max_lights)
{
	free_light_data();
	max_lights = p_max_lights;

	uint32_t light_buffer_size = max_lights * sizeof(LightData);
	omni_lights = memnew_arr(LightData, max_lights);
	omni_light_buffer = RD::storage_buffer_create(light_buffer_size);
	omni_light_sort = memnew_arr_template<InstanceSort<LightInstance, Light>>(max_lights);

	spot_lights = memnew_arr(LightData, max_lights);
	spot_light_buffer = RD::storage_buffer_create(light_buffer_size);
	spot_light_sort = memnew_arr_template<InstanceSort<LightInstance, Light>>(max_lights);

	area_lights = memnew_arr(LightData, max_lights);
	area_light_buffer = RD::storage_buffer_create(light_buffer_size);
	area_light_sort = memnew_arr_template<InstanceSort<LightInstance, Light>>(max_lights);

	max_directional_lights = RendererSceneRender::MAX_DIRECTIONAL_LIGHTS;
	uint32_t directional_light_buffer_size = max_directional_lights * sizeof(DirectionalLightData);
	directional_lights = memnew_arr(DirectionalLightData, max_directional_lights);
	directional_light_buffer = RD::uniform_buffer_create(directional_light_buffer_size);
}

void RendererRD::LightStorage::update_light_buffers(RenderDataRD* p_render_data,
	const PagedArray<RID>& p_lights, const Transform3D& p_camera_transform, RID p_shadow_atlas,
	bool p_using_shadows, uint32_t& r_directional_light_count, uint32_t& r_positional_light_count,
	bool& r_directional_light_soft_shadows)
{
	Transform3D inverse_transform = p_camera_transform.affine_inverse();

	r_directional_light_count = 0;
	r_positional_light_count = 0;

	omni_light_count = 0;
	spot_light_count = 0;
	area_light_count = 0;

	r_directional_light_soft_shadows = false;

	for (int i = 0; i < (int)p_lights.size(); i++) {
		LightInstance* light_instance = light_instance_owner.get_or_null(p_lights[i]);
		if (!light_instance) {
			continue;
		}
		Light* light = light_owner.get_or_null(light_instance->light);

		ERR_CONTINUE(light == nullptr);

		switch (light->type) {
		case RSE::LIGHT_DIRECTIONAL: {
			if (r_directional_light_count >= max_directional_lights ||
				light->directional_sky_mode == RSE::LIGHT_DIRECTIONAL_SKY_MODE_SKY_ONLY) {
				continue;
			}

			DirectionalLightData& light_data = directional_lights[r_directional_light_count];

			Transform3D light_transform = light_instance->transform;

			Vector3 direction =
				inverse_transform.basis.xform(light_transform.basis.xform(Vector3(0, 0, 1)))
					.normalized();

			light_data.direction[0] = direction.x;
			light_data.direction[1] = direction.y;
			light_data.direction[2] = direction.z;

			float sign = light->negative ? -1 : 1;

			light_data.energy = sign * light->param[RSE::LIGHT_PARAM_ENERGY];

			if (RendererSceneRenderRD::is_using_physical_light_units()) {
				light_data.energy *= light->param[RSE::LIGHT_PARAM_INTENSITY];
			}
			else {
				light_data.energy *= Math::PI;
			}

			if (p_render_data->camera_attributes.is_valid()) {
				light_data.energy *=
					RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
						p_render_data->camera_attributes);
			}

			Color linear_col = light->color.srgb_to_linear();
			light_data.color[0] = linear_col.r;
			light_data.color[1] = linear_col.g;
			light_data.color[2] = linear_col.b;

			light_data.specular = light->param[RSE::LIGHT_PARAM_SPECULAR];
			light_data.volumetric_fog_energy = light->param[RSE::LIGHT_PARAM_VOLUMETRIC_FOG_ENERGY];
			light_data.mask = light->cull_mask;

			float size = light->param[RSE::LIGHT_PARAM_SIZE];

			light_data.size = 1.0 - Math::cos(Math::deg_to_rad(size)); // angle to cosine offset

			light_data.shadow_opacity = (p_using_shadows && light->shadow)
											? light->param[RSE::LIGHT_PARAM_SHADOW_OPACITY]
											: 0.0;

			float angular_diameter = light->param[RSE::LIGHT_PARAM_SIZE];
			if (angular_diameter > 0.0) {
				// I know tan(0) is 0, but let's not risk it with numerical precision.
				// technically this will keep expanding until reaching the sun, but all we care
				// is expand until we reach the radius of the near plane (there can't be more
				// occluders than that)
				angular_diameter = Math::tan(Math::deg_to_rad(angular_diameter));
				if (light->shadow && light->param[RSE::LIGHT_PARAM_SHADOW_BLUR] > 0.0) {
					// Only enable PCSS-like soft shadows if blurring is enabled.
					// Otherwise, performance would decrease with no visual difference.
					r_directional_light_soft_shadows = true;
				}
			}
			else {
				angular_diameter = 0.0;
			}

			light_data.bake_mode = light->bake_mode;

			if (light_data.shadow_opacity > 0.001) {
				RSE::LightDirectionalShadowMode smode = light->directional_shadow_mode;

				light_data.soft_shadow_scale = light->param[RSE::LIGHT_PARAM_SHADOW_BLUR];
				light_data.softshadow_angle = angular_diameter;

				if (angular_diameter <= 0.0) {
					light_data.soft_shadow_scale *= RendererSceneRenderRD::
						directional_shadow_quality_radius_get(); // Only use quality radius
																 // for PCF
				}

				int limit =
					smode == RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL
						? 0
						: (smode == RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS ? 1 : 3);
				light_data.blend_splits = (smode != RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL) &&
										  light->directional_blend_splits;
				for (int j = 0; j < 4; j++) {
					Rect2 atlas_rect = std::get<7>(light_instance->shadow_transform[j]);
					Projection correction;
					correction.set_depth_correction(false, true, false);
					Projection matrix = correction * std::get<0>(light_instance->shadow_transform[j]);
					float split = std::get<3>(light_instance->shadow_transform[MIN(limit, j)]);

					Projection bias;
					bias.set_light_bias();
					Projection rectm;
					rectm.set_light_atlas_rect(atlas_rect);

					Transform3D modelview =
						(inverse_transform * std::get<1>(light_instance->shadow_transform[j]))
							.inverse();

					Projection shadow_mtx = rectm * bias * matrix * modelview;
					light_data.shadow_split_offsets[j] = split;
					float bias_scale = std::get<4>(light_instance->shadow_transform[j]) *
									   light_data.soft_shadow_scale;
					light_data.shadow_bias[j] =
						light->param[RSE::LIGHT_PARAM_SHADOW_BIAS] / 100.0 * bias_scale;
					light_data.shadow_normal_bias[j] =
						light->param[RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS] *
						std::get<5>(light_instance->shadow_transform[j]);
					light_data.shadow_transmittance_bias[j] =
						light->param[RSE::LIGHT_PARAM_TRANSMITTANCE_BIAS] / 100.0 * bias_scale;
					light_data.shadow_z_range[j] = std::get<2>(light_instance->shadow_transform[j]);
					light_data.shadow_range_begin[j] =
						std::get<6>(light_instance->shadow_transform[j]);
					RendererRD::MaterialStorage::store_camera(
						shadow_mtx, light_data.shadow_matrices[j]);

					Vector2 uv_scale = std::get<8>(light_instance->shadow_transform[j]);
					uv_scale *= atlas_rect.size; // adapt to atlas size
					switch (j) {
					case 0: {
						light_data.uv_scale1[0] = uv_scale.x;
						light_data.uv_scale1[1] = uv_scale.y;
					} break;
					case 1: {
						light_data.uv_scale2[0] = uv_scale.x;
						light_data.uv_scale2[1] = uv_scale.y;
					} break;
					case 2: {
						light_data.uv_scale3[0] = uv_scale.x;
						light_data.uv_scale3[1] = uv_scale.y;
					} break;
					case 3: {
						light_data.uv_scale4[0] = uv_scale.x;
						light_data.uv_scale4[1] = uv_scale.y;
					} break;
					}
				}

				float fade_start = light->param[RSE::LIGHT_PARAM_SHADOW_FADE_START];
				light_data.fade_from = -light_data.shadow_split_offsets[3] *
									   MIN(fade_start, 0.999); // using 1.0 would break smoothstep
				light_data.fade_to = -light_data.shadow_split_offsets[3];
			}

			r_directional_light_count++;
		} break;
		case RSE::LIGHT_OMNI: {
			if (omni_light_count >= max_lights) {
				continue;
			}

			Transform3D light_transform = light_instance->transform;
			const real_t distance = p_camera_transform.origin.distance_to(light_transform.origin);

			if (light->distance_fade) {
				const float fade_begin = light->distance_fade_begin;
				const float fade_length = light->distance_fade_length;

				if (distance > fade_begin) {
					if (distance > fade_begin + fade_length) {
						// Out of range, don't draw this light to improve performance.
						continue;
					}
				}
			}

			omni_light_sort[omni_light_count].instance = light_instance;
			omni_light_sort[omni_light_count].base = light;
			omni_light_sort[omni_light_count].depth = distance;
			omni_light_count++;
		} break;
		case RSE::LIGHT_SPOT: {
			if (spot_light_count >= max_lights) {
				continue;
			}

			Transform3D light_transform = light_instance->transform;
			const real_t distance = p_camera_transform.origin.distance_to(light_transform.origin);

			if (light->distance_fade) {
				const float fade_begin = light->distance_fade_begin;
				const float fade_length = light->distance_fade_length;

				if (distance > fade_begin) {
					if (distance > fade_begin + fade_length) {
						// Out of range, don't draw this light to improve performance.
						continue;
					}
				}
			}

			spot_light_sort[spot_light_count].instance = light_instance;
			spot_light_sort[spot_light_count].base = light;
			spot_light_sort[spot_light_count].depth = distance;
			spot_light_count++;
		} break;
		case RSE::LIGHT_AREA: {
			if (area_light_count >= max_lights) {
				continue;
			}

			Transform3D light_transform = light_instance->transform;
			const real_t distance = p_camera_transform.origin.distance_to(light_transform.origin);

			if (light->distance_fade) {
				const float fade_begin = light->distance_fade_begin;
				const float fade_length = light->distance_fade_length;

				if (distance > fade_begin) {
					if (distance > fade_begin + fade_length) {
						// Out of range, don't draw this light, to improve performance.
						continue;
					}
				}
			}

			area_light_sort[area_light_count].instance = light_instance;
			area_light_sort[area_light_count].base = light;
			area_light_sort[area_light_count].depth = distance;
			area_light_count++;
		}
		}

		light_instance->last_pass = RendererCompositor::get_frame_number();
	}

	if (omni_light_count) {
		SortArray<InstanceSort<LightInstance, Light>> sorter;
		sorter.sort(omni_light_sort, omni_light_count);
	}

	if (spot_light_count) {
		SortArray<InstanceSort<LightInstance, Light>> sorter;
		sorter.sort(spot_light_sort, spot_light_count);
	}

	if (area_light_count) {
		SortArray<InstanceSort<LightInstance, Light>> sorter;
		sorter.sort(area_light_sort, area_light_count);
	}

	bool using_forward_ids = ForwardIDStorage::uses_forward_ids();

	for (uint32_t i = 0; i < (omni_light_count + spot_light_count + area_light_count); i++) {
		uint32_t index;
		LightData* light_data_ptr;
		RSE::LightType type;
		LightInstance* light_instance;
		Light* light;
		real_t distance;

		if (i >= omni_light_count + spot_light_count) {
			index = i - (omni_light_count + spot_light_count);
			light_data_ptr = &area_lights[index];
			type = RSE::LIGHT_AREA;
			light_instance = area_light_sort[index].instance;
			light = area_light_sort[index].base;
			distance = area_light_sort[index].depth;
		}
		else if (i >= omni_light_count) {
			index = i - (omni_light_count);
			light_data_ptr = &spot_lights[index];
			type = RSE::LIGHT_SPOT;
			light_instance = spot_light_sort[index].instance;
			light = spot_light_sort[index].base;
			distance = spot_light_sort[index].depth;
		}
		else {
			index = i;
			light_data_ptr = &omni_lights[index];
			type = RSE::LIGHT_OMNI;
			light_instance = omni_light_sort[index].instance;
			light = omni_light_sort[index].base;
			distance = omni_light_sort[index].depth;
		}

		if (using_forward_ids) {
			ForwardIDType forward_id_type =
				_light_type_to_forward_id_type(light_instance->light_type);
			ForwardIDStorage::map_forward_id(
				forward_id_type, light_instance->forward_id, index, light_instance->last_pass);
		}

		LightData& light_data = *light_data_ptr;
		Transform3D light_transform = light_instance->transform;

		float sign = light->negative ? -1 : 1;
		Color linear_col = light->color.srgb_to_linear();

		light_data.attenuation = light->param[RSE::LIGHT_PARAM_ATTENUATION];

		// Reuse fade begin, fade length and distance for shadow LOD determination later.
		float fade_begin = 0.0;
		float fade_shadow = 0.0;
		float fade_length = 0.0;

		float fade = 1.0;
		float shadow_opacity_fade = 1.0;
		if (light->distance_fade) {
			fade_begin = light->distance_fade_begin;
			fade_shadow = light->distance_fade_shadow;
			fade_length = light->distance_fade_length;

			// Use `smoothstep()` to make opacity changes more gradual and less noticeable to the
			// player.
			if (distance > fade_begin) {
				fade =
					Math::smoothstep(0.0f, 1.0f, 1.0f - float(distance - fade_begin) / fade_length);
			}

			if (distance > fade_shadow) {
				shadow_opacity_fade = Math::smoothstep(
					0.0f, 1.0f, 1.0f - float(distance - fade_shadow) / fade_length);
			}
		}

		float energy = sign * light->param[RSE::LIGHT_PARAM_ENERGY] * fade;

		if (RendererSceneRenderRD::is_using_physical_light_units()) {
			energy *= light->param[RSE::LIGHT_PARAM_INTENSITY];

			// Convert from Luminous Power to Luminous Intensity
			if (type == RSE::LIGHT_OMNI) {
				energy *= 1.0 / (Math::PI * 4.0);
			}
			else if (type == RSE::LIGHT_AREA) {
				energy *= 1.0 / (Math::PI * 2.0);
			}
			else {
				// Spot Lights are not physically accurate, Luminous Intensity should change in
				// relation to the cone angle. We make this assumption to keep them easy to control.
				energy *= 1.0 / Math::PI;
			}
		}
		else {
			energy *= Math::PI;
		}

		if (p_render_data->camera_attributes.is_valid()) {
			energy *= RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
				p_render_data->camera_attributes);
		}

		light_data.color[0] = linear_col.r * energy;
		light_data.color[1] = linear_col.g * energy;
		light_data.color[2] = linear_col.b * energy;
		light_data.specular_amount = light->param[RSE::LIGHT_PARAM_SPECULAR] * 2.0;
		light_data.volumetric_fog_energy = light->param[RSE::LIGHT_PARAM_VOLUMETRIC_FOG_ENERGY];
		light_data.bake_mode = light->bake_mode;

		float radius = MAX(0.001, light->param[RSE::LIGHT_PARAM_RANGE]);
		light_data.inv_radius = 1.0 / radius;
		Vector2 area_size = light->area_size;
		Vector3 pos = inverse_transform.xform(light_transform.origin);
		light_data.position[0] = pos.x;
		light_data.position[1] = pos.y;
		light_data.position[2] = pos.z;

		Vector3 direction =
			inverse_transform.basis.xform(light_transform.basis.xform(Vector3(0, 0, -1)))
				.normalized();

		light_data.direction[0] = direction.x;
		light_data.direction[1] = direction.y;
		light_data.direction[2] = direction.z;

		float size = light->param[RSE::LIGHT_PARAM_SIZE];

		light_data.size = size;

		light_data.inv_spot_attenuation = 1.0f / light->param[RSE::LIGHT_PARAM_SPOT_ATTENUATION];
		float spot_angle = light->param[RSE::LIGHT_PARAM_SPOT_ANGLE];
		light_data.cos_spot_angle = Math::cos(Math::deg_to_rad(spot_angle));
		if (type == RSE::LIGHT_AREA) {
			Vector3 area_vec_a =
				inverse_transform.basis.xform(light_transform.basis.xform(Vector3(1, 0, 0)))
					.normalized() *
				area_size.x;
			Vector3 area_vec_b =
				inverse_transform.basis.xform(light_transform.basis.xform(Vector3(0, 1, 0)))
					.normalized() *
				area_size.y;

			light_data.area_width[0] = area_vec_a.x;
			light_data.area_width[1] = area_vec_a.y;
			light_data.area_width[2] = area_vec_a.z;

			light_data.area_height[0] = area_vec_b.x;
			light_data.area_height[1] = area_vec_b.y;
			light_data.area_height[2] = area_vec_b.z;
			light_data.inv_spot_attenuation =
				1.0 / (radius + area_size.length() / 2.0); // center range

			if (light->area_normalize_energy) {
				// normalization to make larger lights output same amount of light as smaller lights
				// with same energy
				float surface_area = area_size.x * area_size.y;
				light_data.color[0] /= surface_area;
				light_data.color[1] /= surface_area;
				light_data.color[2] /= surface_area;
			}
		}
		light_data.mask = light->cull_mask;

		light_data.atlas_rect[0] = 0;
		light_data.atlas_rect[1] = 0;
		light_data.atlas_rect[2] = 0;
		light_data.atlas_rect[3] = 0;

		RID projector = light->projector;

		if (projector.is_valid() && type != RSE::LIGHT_AREA) {
			Rect2 rect = RendererRD::TextureStorage::decal_atlas_get_texture_rect(projector);

			if (type == RSE::LIGHT_SPOT) {
				light_data.projector_rect[0] = rect.position.x;
				light_data.projector_rect[1] =
					rect.position.y + rect.size.height; // flip because shadow is flipped
				light_data.projector_rect[2] = rect.size.width;
				light_data.projector_rect[3] = -rect.size.height;
			}
			else {
				light_data.projector_rect[0] = rect.position.x;
				light_data.projector_rect[1] = rect.position.y;
				light_data.projector_rect[2] = rect.size.width;
				light_data.projector_rect[3] =
					rect.size.height * 0.5; // used by dp, so needs to be half
			}
		}
		else {
			light_data.projector_rect[0] = 0;
			light_data.projector_rect[1] = 0;
			light_data.projector_rect[2] = 0;
			light_data.projector_rect[3] = 0;
		}

		RID area_texture = light->area_texture;
		if (area_texture.is_valid() && type == RSE::LIGHT_AREA) {
			Rect2 rect =
				RendererRD::TextureStorage::area_light_atlas_get_texture_rect(area_texture);
			light_data.projector_rect[0] = rect.position.x;
			light_data.projector_rect[1] = rect.position.y;
			light_data.projector_rect[2] = rect.size.width;
			light_data.projector_rect[3] = rect.size.height;
			Size2i texture_size =
				(rect.size * RendererRD::TextureStorage::area_light_atlas_get_size()).ceil();
			light_data.cos_spot_angle =
				MIN(Math::floor(Math::log2(MAX(MIN(texture_size.x, texture_size.y), 1.0f))),
					RendererRD::TextureStorage::area_light_atlas_get_mipmaps()) -
				1.0f; // max mipmaps
		}

		const bool needs_shadow =
			p_using_shadows && owns_shadow_atlas(p_shadow_atlas) &&
			shadow_atlas_owns_light_instance(p_shadow_atlas, light_instance->self) && light->shadow;

		bool in_shadow_range = true;
		if (needs_shadow && light->distance_fade) {
			if (distance > light->distance_fade_shadow + light->distance_fade_length) {
				// Out of range, don't draw shadows to improve performance.
				in_shadow_range = false;
			}
		}

		if (needs_shadow && in_shadow_range) {
			// fill in the shadow information

			light_data.shadow_opacity =
				light->param[RSE::LIGHT_PARAM_SHADOW_OPACITY] * shadow_opacity_fade;

			float shadow_texel_size =
				light_instance_get_shadow_texel_size(light_instance->self, p_shadow_atlas);
			light_data.shadow_normal_bias =
				light->param[RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS] * shadow_texel_size * 10.0;

			if (type == RSE::LIGHT_SPOT) {
				light_data.shadow_bias = light->param[RSE::LIGHT_PARAM_SHADOW_BIAS] / 100.0;
			}
			else { // omni or area
				light_data.shadow_bias = light->param[RSE::LIGHT_PARAM_SHADOW_BIAS];
			}

			light_data.transmittance_bias = light->param[RSE::LIGHT_PARAM_TRANSMITTANCE_BIAS];

			Vector2i omni_offset;
			Rect2 rect = light_instance_get_shadow_atlas_rect(
				light_instance->self, p_shadow_atlas, omni_offset);

			light_data.atlas_rect[0] = rect.position.x;
			light_data.atlas_rect[1] = rect.position.y;
			light_data.atlas_rect[2] = rect.size.width;
			light_data.atlas_rect[3] = rect.size.height;

			light_data.soft_shadow_scale = light->param[RSE::LIGHT_PARAM_SHADOW_BLUR];

			if (type == RSE::LIGHT_OMNI) {
				Transform3D proj = (inverse_transform * light_transform).inverse();

				RendererRD::MaterialStorage::store_transform(proj, light_data.shadow_matrix);

				if (size > 0.0 && light_data.soft_shadow_scale > 0.0) {
					// Only enable PCSS-like soft shadows if blurring is enabled.
					// Otherwise, performance would decrease with no visual difference.
					light_data.soft_shadow_size = size;
				}
				else {
					light_data.soft_shadow_size = 0.0;
					light_data.soft_shadow_scale *=
						RendererSceneRenderRD::shadows_quality_radius_get(); // Only use quality
																			 // radius for PCF
				}

				light_data.direction[0] = omni_offset.x * float(rect.size.width);
				light_data.direction[1] = omni_offset.y * float(rect.size.height);
			}
			else if (type == RSE::LIGHT_AREA) {
				Transform3D proj = (inverse_transform * light_transform).inverse();

				RendererRD::MaterialStorage::store_transform(proj, light_data.shadow_matrix);

				if (light_data.size > 0.0 && light_data.soft_shadow_scale > 0.0) {
					// Only enable PCSS-like soft shadows if blurring is enabled.
					// Otherwise, performance would decrease with no visual difference.
					light_data.soft_shadow_size = light_data.size;
				}
				else {
					light_data.soft_shadow_size = 0.0;
					light_data.soft_shadow_scale *=
						RendererSceneRenderRD::shadows_quality_radius_get(); // Only use quality
																			 // radius for PCF
				}
			}
			else if (type == RSE::LIGHT_SPOT) {
				Transform3D modelview = (inverse_transform * light_transform).inverse();
				Projection bias;
				bias.set_light_bias();

				Projection correction;
				correction.set_depth_correction(false, true, false);
				Projection cm = correction * std::get<0>(light_instance->shadow_transform[0]);
				Projection shadow_mtx = bias * cm * modelview;
				RendererRD::MaterialStorage::store_camera(shadow_mtx, light_data.shadow_matrix);

				if (size > 0.0 && light_data.soft_shadow_scale > 0.0) {
					// Only enable PCSS-like soft shadows if blurring is enabled.
					// Otherwise, performance would decrease with no visual difference.
					float half_np = cm.get_z_near() * Math::tan(Math::deg_to_rad(spot_angle));
					light_data.soft_shadow_size =
						(size * 0.5 / radius) / (half_np / cm.get_z_near()) * rect.size.width;
				}
				else {
					light_data.soft_shadow_size = 0.0;
					light_data.soft_shadow_scale *=
						RendererSceneRenderRD::shadows_quality_radius_get(); // Only use quality
																			 // radius for PCF
				}
				light_data.shadow_bias *= light_data.soft_shadow_scale;
			}
		}
		else {
			light_data.shadow_opacity = 0.0;
		}

		light_instance->cull_mask = light->cull_mask;

		// hook for subclass to do further processing.
		if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
			RendererSceneRenderImplementation::RenderForwardClustered::setup_added_light(
				type, light_transform, radius, spot_angle, area_size);
		}

		r_positional_light_count++;
	}

	if (omni_light_count && omni_light_buffer.is_valid()) {
		RD::buffer_update(omni_light_buffer, 0, sizeof(LightData) * omni_light_count, omni_lights);
	}
	if (spot_light_count && spot_light_buffer.is_valid()) {
		RD::buffer_update(spot_light_buffer, 0, sizeof(LightData) * spot_light_count, spot_lights);
	}
	if (area_light_count && area_light_buffer.is_valid()) {
		RD::buffer_update(area_light_buffer, 0, sizeof(LightData) * area_light_count, area_lights);
	}
	if (r_directional_light_count && directional_light_buffer.is_valid()) {
		RD::buffer_update(directional_light_buffer, 0, sizeof(DirectionalLightData) * r_directional_light_count, directional_lights);
	}
}

RID RendererRD::LightStorage::reflection_probe_allocate()
{
	return reflection_probe_owner.allocate_rid();
}

void RendererRD::LightStorage::reflection_probe_initialize(RID p_reflection_probe)
{
	reflection_probe_owner.initialize_rid(p_reflection_probe, ReflectionProbe());
}

void RendererRD::LightStorage::reflection_probe_free(RID p_rid)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_rid);
	reflection_probe->dependency.deleted_notify(p_rid);
	reflection_probe_owner.free(p_rid);
}

void RendererRD::LightStorage::reflection_probe_set_update_mode(
	RID p_probe, RSE::ReflectionProbeUpdateMode p_mode)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->update_mode = p_mode;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_intensity(RID p_probe, float p_intensity)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->intensity = p_intensity;
}

void RendererRD::LightStorage::reflection_probe_set_blend_distance(
	RID p_probe, float p_blend_distance)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->blend_distance = p_blend_distance;
}

void RendererRD::LightStorage::reflection_probe_set_ambient_mode(
	RID p_probe, RSE::ReflectionProbeAmbientMode p_mode)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->ambient_mode = p_mode;
}

void RendererRD::LightStorage::reflection_probe_set_ambient_color(RID p_probe, const Color& p_color)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->ambient_color = p_color;
}

void RendererRD::LightStorage::reflection_probe_set_ambient_energy(RID p_probe, float p_energy)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->ambient_color_energy = p_energy;
}

void RendererRD::LightStorage::reflection_probe_set_max_distance(RID p_probe, float p_distance)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->max_distance = p_distance;

	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_size(RID p_probe, const Vector3& p_size)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	if (reflection_probe->size == p_size) {
		return;
	}
	reflection_probe->size = p_size;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_origin_offset(
	RID p_probe, const Vector3& p_offset)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->origin_offset = p_offset;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_as_interior(RID p_probe, bool p_enable)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->interior = p_enable;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_enable_box_projection(
	RID p_probe, bool p_enable)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->box_projection = p_enable;
}

void RendererRD::LightStorage::reflection_probe_set_enable_shadows(RID p_probe, bool p_enable)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->enable_shadows = p_enable;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_cull_mask(RID p_probe, uint32_t p_layers)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->cull_mask = p_layers;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_reflection_mask(RID p_probe, uint32_t p_layers)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->reflection_mask = p_layers;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_resolution(RID p_probe, int p_resolution)
{
	WARN_PRINT_ONCE("reflection_probe_set_resolution is not available in Godot 4. ReflectionProbe "
					"size is configured in the project settings with the "
					"rendering/reflections/reflection_atlas/reflection_size setting.");
}

void RendererRD::LightStorage::reflection_probe_set_mesh_lod_threshold(RID p_probe, float p_ratio)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->mesh_lod_threshold = p_ratio;

	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_baked_exposure(RID p_probe, float p_exposure)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->baked_exposure = p_exposure;
}

AABB RendererRD::LightStorage::reflection_probe_get_aabb(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, AABB());

	AABB aabb;
	aabb.position = -reflection_probe->size / 2;
	aabb.size = reflection_probe->size;

	return aabb;
}

RSE::ReflectionProbeUpdateMode RendererRD::LightStorage::reflection_probe_get_update_mode(
	RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, RSE::REFLECTION_PROBE_UPDATE_ALWAYS);

	return reflection_probe->update_mode;
}

uint32_t RendererRD::LightStorage::reflection_probe_get_cull_mask(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->cull_mask;
}

uint32_t RendererRD::LightStorage::reflection_probe_get_reflection_mask(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->reflection_mask;
}

Vector3 RendererRD::LightStorage::reflection_probe_get_size(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, Vector3());

	return reflection_probe->size;
}

Vector3 RendererRD::LightStorage::reflection_probe_get_origin_offset(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, Vector3());

	return reflection_probe->origin_offset;
}

bool RendererRD::LightStorage::reflection_probe_renders_shadows(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, false);

	return reflection_probe->enable_shadows;
}

float RendererRD::LightStorage::reflection_probe_get_origin_max_distance(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->max_distance;
}

float RendererRD::LightStorage::reflection_probe_get_mesh_lod_threshold(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->mesh_lod_threshold;
}

float RendererRD::LightStorage::reflection_probe_get_baked_exposure(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 1.0);

	return reflection_probe->baked_exposure;
}

float RendererRD::LightStorage::reflection_probe_get_intensity(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->intensity;
}

float RendererRD::LightStorage::reflection_probe_get_blend_distance(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->blend_distance;
}

bool RendererRD::LightStorage::reflection_probe_is_interior(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, false);

	return reflection_probe->interior;
}

bool RendererRD::LightStorage::reflection_probe_is_box_projection(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, false);

	return reflection_probe->box_projection;
}

RSE::ReflectionProbeAmbientMode RendererRD::LightStorage::reflection_probe_get_ambient_mode(
	RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, RSE::REFLECTION_PROBE_AMBIENT_DISABLED);
	return reflection_probe->ambient_mode;
}

Color RendererRD::LightStorage::reflection_probe_get_ambient_color(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, Color());

	return reflection_probe->ambient_color;
}

float RendererRD::LightStorage::reflection_probe_get_ambient_color_energy(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->ambient_color_energy;
}

Dependency* RendererRD::LightStorage::reflection_probe_get_dependency(RID p_probe)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, nullptr);

	return &reflection_probe->dependency;
}

void RendererRD::LightStorage::reflection_atlas_free(RID p_ref_atlas)
{
	if (p_ref_atlas.is_null() || !reflection_atlas_owner.owns(p_ref_atlas)) {
		return;
	}
	reflection_atlas_set_size(p_ref_atlas, 0, 0);
	ReflectionAtlas* ra = reflection_atlas_owner.get_or_null(p_ref_atlas);
	if (ra && std::get<13>(*ra)) {
		memdelete(std::get<13>(*ra));
	}
	reflection_atlas_owner.free(p_ref_atlas);
}

void RendererRD::LightStorage::_reflection_atlas_clear(ReflectionAtlas* p_reflection_atlas)
{
	RD::free_rid(std::get<5>(*p_reflection_atlas));
	std::get<5>(*p_reflection_atlas) = RID();

	RD::free_rid(std::get<10>(*p_reflection_atlas));
	std::get<10>(*p_reflection_atlas) = RID();

	RD::free_rid(std::get<9>(*p_reflection_atlas));
	std::get<9>(*p_reflection_atlas) = RID();

	for (int i = 0; i < std::get<11>(*p_reflection_atlas).size(); i++) {
		std::get<11>(*p_reflection_atlas).write[i].second.clear_reflection_data();
		if (std::get<11>(*p_reflection_atlas)[i].first.is_null()) {
			continue;
		}

		reflection_probe_release_atlas_index(std::get<11>(*p_reflection_atlas)[i].first);
	}

	std::get<11>(*p_reflection_atlas).clear();
}

void RendererRD::LightStorage::reflection_atlas_set_size(
	RID p_ref_atlas, int p_reflection_size, int p_reflection_count)
{
	ReflectionAtlas* ra = reflection_atlas_owner.get_or_null(p_ref_atlas);
	ERR_FAIL_NULL(ra);

	if (std::get<1>(*ra) == p_reflection_size && std::get<0>(*ra) == p_reflection_count) {
		return; // no changes
	}

	if (std::get<13>(*ra)) {
		// only if we're using our cluster
		std::get<13>(*ra)->setup(
			Size2i(std::get<1>(*ra), std::get<1>(*ra)), max_cluster_elements, RID(), RID(), RID());
	}

	std::get<1>(*ra) = p_reflection_size;
	std::get<0>(*ra) = p_reflection_count;

	if (std::get<5>(*ra).is_valid()) {
		_reflection_atlas_clear(ra);
	}

	if (std::get<12>(*ra).is_valid()) {
		std::get<12>(*ra)->cleanup();
	}
}

int RendererRD::LightStorage::reflection_atlas_get_size(RID p_ref_atlas)
{
	ReflectionAtlas* ra = reflection_atlas_owner.get_or_null(p_ref_atlas);
	ERR_FAIL_NULL_V(ra, 0);

	return std::get<1>(*ra);
}

RID RendererRD::LightStorage::reflection_probe_instance_create(RID p_probe)
{
	ReflectionProbeInstance rpi = make_reflection_probe_instance();
	std::get<0>(rpi) = p_probe;
	std::get<5>(rpi) = 1;
	std::get<8>(rpi) = ForwardIDStorage::allocate_forward_id(FORWARD_ID_TYPE_REFLECTION_PROBE);

	return reflection_probe_instance_owner.make_rid(rpi);
}

void RendererRD::LightStorage::reflection_probe_instance_free(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ForwardIDStorage::free_forward_id(FORWARD_ID_TYPE_REFLECTION_PROBE, std::get<8>(*rpi));
	reflection_probe_release_atlas_index(p_instance);
	reflection_probe_instance_owner.free(p_instance);
}

void RendererRD::LightStorage::reflection_probe_instance_set_transform(
	RID p_instance, const Transform3D& p_transform)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(rpi);

	std::get<9>(*rpi) = p_transform;
	std::get<3>(*rpi) = true;
}

bool RendererRD::LightStorage::reflection_probe_has_atlas_index(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	if (std::get<2>(*rpi).is_null()) {
		return false;
	}

	return std::get<1>(*rpi) >= 0;
}

void RendererRD::LightStorage::reflection_probe_release_atlas_index(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(rpi);

	if (std::get<2>(*rpi).is_null()) {
		return; // nothing to release
	}
	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(std::get<2>(*rpi));
	ERR_FAIL_NULL(atlas);
	ERR_FAIL_INDEX(std::get<1>(*rpi), std::get<11>(*atlas).size());
	std::get<11>(*atlas).write[std::get<1>(*rpi)].first = RID();

	// TODO investigate if this is enough? shouldn't we be freeing our textures and framebuffers?

	if (std::get<4>(*rpi)) {
		// We were cancelled mid rendering, trigger refresh.
		std::get<4>(*rpi) = false;
		std::get<3>(*rpi) = true;
		std::get<5>(*rpi) = 1;
	}

	std::get<1>(*rpi) = -1;
	std::get<2>(*rpi) = RID();
}

bool RendererRD::LightStorage::reflection_probe_instance_needs_redraw(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	if (std::get<4>(*rpi)) {
		return false;
	}

	if (std::get<3>(*rpi)) {
		return true;
	}

	if (RendererRD::LightStorage::reflection_probe_get_update_mode(std::get<0>(*rpi)) ==
		RSE::REFLECTION_PROBE_UPDATE_ALWAYS) {
		return true;
	}

	return std::get<1>(*rpi) == -1;
}

bool RendererRD::LightStorage::reflection_probe_instance_has_reflection(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	return std::get<2>(*rpi).is_valid();
}

bool RendererRD::LightStorage::reflection_probe_instance_begin_render(
	RID p_instance, RID p_reflection_atlas)
{
	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_reflection_atlas);

	ERR_FAIL_NULL_V(atlas, false);

	ERR_FAIL_COND_V_MSG(
		std::get<1>(*atlas) < 2, false, "Attempted to render to a reflection atlas of invalid resolution.");
	ERR_FAIL_COND_V_MSG(
		std::get<0>(*atlas) < 1, false, "Attempted to render to a reflection atlas of size < 1.");

	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	if (std::get<12>(*atlas).is_null()) {
		std::get<12>(*atlas).instantiate();
	}

	RD::draw_command_begin_label("Reflection Probe Render");

	const bool update_always = RendererRD::LightStorage::reflection_probe_get_update_mode(
								   std::get<0>(*rpi)) == RSE::REFLECTION_PROBE_UPDATE_ALWAYS;
	if (update_always && std::get<5>(*atlas).is_valid() && std::get<1>(*atlas) != 256) {
		WARN_PRINT("ReflectionProbes set to UPDATE_ALWAYS must have an atlas size of 256. Please "
				   "update the atlas size in the ProjectSettings.");
		reflection_atlas_set_size(p_reflection_atlas, 256, std::get<0>(*atlas));
	}

	// Reflection atlas only allows recreating the texture at a lower resolution when going from not
	// real time to real time, but not the other way around. This can lead to situations where the
	// reflection atlas will be stuck on a lower resolution even if no real-time probes are present.
	// This is intentional behavior until a future solution can accommodate for both quality levels
	// being used simultaneously.
	const int required_real_time_mipmaps = 7;
	const bool switched_to_real_time =
		!std::get<4>(*atlas) && update_always && std::get<5>(*atlas).is_valid();
	const bool real_time_mipmaps_different =
		update_always && std::get<5>(*atlas).is_valid() &&
		std::get<11>(*atlas)[0].second.layers[0].size() != required_real_time_mipmaps;
	if (switched_to_real_time || real_time_mipmaps_different) {
		_reflection_atlas_clear(atlas);
	}

	if (std::get<5>(*atlas).is_null()) {
		ERR_FAIL_COND_V_MSG(
			!RendererRD::CopyEffects::is_initialized(), false, "Effects haven't been initialized");

		int mipmaps = MIN(RendererSceneRenderRD::get_sky()->roughness_layers,
			Image::get_image_required_mipmaps(std::get<1>(*atlas), std::get<1>(*atlas), Image::FORMAT_RGBAH) + 1);
		mipmaps = update_always ? required_real_time_mipmaps : mipmaps;

		// Double size to approximate texel density of cubemaps + add border for proper
		// filtering/mipmapping.
		uint32_t padding_pixels = (1 << (mipmaps - 1));
		std::get<2>(*atlas) = std::get<1>(*atlas) * 2 + padding_pixels * 2;
		std::get<3>(*atlas) = float(padding_pixels) / float(std::get<2>(*atlas));

		bool use_storage =
			!((CopyEffects::get_raster_effects() & CopyEffects::RASTER_EFFECT_OCTMAP) != 0);
		{
			RDC::TextureFormat tf;
			tf.array_layers = std::get<0>(*atlas);
			tf.format = get_reflection_probe_color_format();
			tf.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;
			tf.mipmaps = mipmaps;
			tf.width = std::get<2>(*atlas);
			tf.height = std::get<2>(*atlas);
			tf.usage_bits = get_reflection_probe_color_usage_bits(use_storage);
			std::get<5>(*atlas) = RD::texture_create(tf, RDD::TextureView());
		}
		{
			RDC::TextureFormat tf;
			tf.array_layers = 6;
			tf.format = get_reflection_probe_color_format();
			tf.texture_type = RDC::TEXTURE_TYPE_CUBE;
			tf.width = std::get<1>(*atlas);
			tf.height = std::get<1>(*atlas);
			tf.usage_bits = get_reflection_probe_color_usage_bits(use_storage);
			std::get<6>(*atlas) = RD::texture_create(tf, RDD::TextureView());
		}
		{
			RDC::TextureFormat tf;
			tf.format = get_reflection_probe_depth_format();
			tf.width = std::get<1>(*atlas);
			tf.height = std::get<1>(*atlas);
			tf.usage_bits = get_reflection_probe_depth_usage_bits();
			std::get<9>(*atlas) = RD::texture_create(tf, RDD::TextureView());
		}
		std::get<11>(*atlas).resize(std::get<0>(*atlas));
		for (int i = 0; i < std::get<0>(*atlas); i++) {
			std::get<11>(*atlas).write[i].second.update_reflection_data(std::get<2>(*atlas),
				mipmaps, false, std::get<5>(*atlas), i, update_always,
				RendererSceneRenderRD::get_sky()->roughness_layers,
				RendererSceneRenderRD::_render_buffers_get_preferred_color_format(),
				std::get<3>(*atlas));
		}

		for (int i = 0; i < 6; i++) {
			std::get<7>(*atlas)[i] =
				RD::texture_create_shared_from_slice(RD::TextureView(), std::get<6>(*atlas), i, 0);
			std::get<8>(*atlas)[i] = RendererSceneRenderRD::reflection_probe_create_framebuffer(
				std::get<7>(*atlas)[i], std::get<9>(*atlas));
		}

		Vector<RID> fbs;
		fbs.push_back(std::get<9>(*atlas));
		std::get<10>(*atlas) = RD::framebuffer_create(fbs);

		std::get<12>(*atlas)->configure_for_reflections(Size2i(std::get<1>(*atlas), std::get<1>(*atlas)));
		std::get<4>(*atlas) = update_always;
	}

	if (std::get<1>(*rpi) == -1) {
		for (int i = 0; i < std::get<11>(*atlas).size(); i++) {
			if (std::get<11>(*atlas)[i].first.is_null()) {
				std::get<1>(*rpi) = i;
				break;
			}
		}
		// find the one used last
		if (std::get<1>(*rpi) == -1) {
			// everything is in use, find the one least used via LRU
			uint64_t pass_min = 0;

			for (int i = 0; i < std::get<11>(*atlas).size(); i++) {
				ReflectionProbeInstance* rpi2 =

					reflection_probe_instance_owner.get_or_null(std::get<11>(*atlas)[i].first);
				if (std::get<6>(*rpi2) < pass_min) {
					pass_min = std::get<6>(*rpi2);
					std::get<1>(*rpi) = i;
				}
			}
		}
	}

	if (std::get<1>(*rpi) != -1) { // should we fail if this is still -1 ?
		std::get<11>(*atlas).write[std::get<1>(*rpi)].first = p_instance;
	}

	std::get<2>(*rpi) = p_reflection_atlas;
	std::get<4>(*rpi) = true;
	std::get<3>(*rpi) = false;
	std::get<5>(*rpi) = 1;

	RD::draw_command_end_label();

	return true;
}

bool RendererRD::LightStorage::reflection_probe_instance_end_render(
	RID p_instance, RID p_reflection_atlas)
{
	ERR_FAIL_COND_V_MSG(
		!RendererRD::CopyEffects::is_initialized(), false, "Effects haven't been initialized");

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_reflection_atlas);
	ERR_FAIL_NULL_V(atlas, false);

	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	RD::draw_command_begin_label("Convert reflection probe to octahedral");
	CopyEffects::copy_cubemap_to_octmap(std::get<6>(*atlas),
		std::get<11>(*atlas).write[std::get<1>(*rpi)].second.layers[0][0].first,
		std::get<3>(*atlas));
	RD::draw_command_end_label();

	return true;
}

Ref<RenderSceneBuffers> RendererRD::LightStorage::reflection_probe_atlas_get_render_buffers(
	RID p_reflection_atlas)
{
	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_reflection_atlas);
	ERR_FAIL_NULL_V(atlas, Ref<RenderSceneBuffersRD>());

	return std::get<12>(*atlas);
}

bool RendererRD::LightStorage::reflection_probe_instance_postprocess_step(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);
	ERR_FAIL_COND_V(!std::get<4>(*rpi), false);

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(std::get<2>(*rpi));
	if (!atlas || std::get<1>(*rpi) == -1) {
		// Does not belong to an atlas anymore, cancel (was removed from atlas or atlas changed
		// while rendering).
		std::get<4>(*rpi) = false;
		return false;
	}

	if (RendererRD::LightStorage::reflection_probe_get_update_mode(std::get<0>(*rpi)) ==
		RSE::REFLECTION_PROBE_UPDATE_ALWAYS) {
		// Using real time reflections, all roughness is done in one step
		std::get<11>(*atlas).write[std::get<1>(*rpi)].second.create_reflection_fast_filter(false);
		std::get<4>(*rpi) = false;
		std::get<5>(*rpi) = 1;
		return true;
	}

	std::get<11>(*atlas).write[std::get<1>(*rpi)].second.create_reflection_importance_sample(
		false, std::get<5>(*rpi), RendererSceneRenderRD::get_sky()->sky_ggx_samples_quality);

	std::get<5>(*rpi)++;
	if (std::get<5>(*rpi) ==
		(int)std::get<11>(*atlas)[std::get<1>(*rpi)].second.layers[0].size()) {
		std::get<4>(*rpi) = false;
		std::get<5>(*rpi) = 1;
		return true;
	}

	return false;
}

uint32_t RendererRD::LightStorage::reflection_probe_instance_get_resolution(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, 0);

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(std::get<2>(*rpi));
	ERR_FAIL_NULL_V(atlas, 0);
	return std::get<1>(*atlas);
}

RID RendererRD::LightStorage::reflection_probe_instance_get_framebuffer(RID p_instance, int p_index)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, RID());
	ERR_FAIL_INDEX_V(p_index, 6, RID());

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(std::get<2>(*rpi));
	ERR_FAIL_NULL_V(atlas, RID());
	ERR_FAIL_COND_V_MSG(std::get<1>(*rpi) < 0, RID(),
		"Reflection probe atlas index invalid. Maximum amount of reflection probes in use (" +
			itos(std::get<0>(*atlas)) +
			") may have been exceeded, reflections will not display properly. Consider increasing "
			"Rendering > Reflections > Reflection Atlas > Reflection Count in the Project "
			"Settings.");

	return std::get<8>(*atlas)[p_index];
}

RID RendererRD::LightStorage::reflection_probe_instance_get_depth_framebuffer(
	RID p_instance, int p_index)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, RID());
	ERR_FAIL_INDEX_V(p_index, 6, RID());

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(std::get<2>(*rpi));
	ERR_FAIL_NULL_V(atlas, RID());
	return std::get<10>(*atlas);
}

ClusterBuilderRD* RendererRD::LightStorage::reflection_probe_instance_get_cluster_builder(
	RID p_instance, ClusterBuilderSharedDataRD* p_cluster_builder_shared)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ReflectionAtlas* ra = reflection_atlas_owner.get_or_null(std::get<2>(*rpi));
	if (!ra) {
		ERR_PRINT("reflection probe has no reflection atlas! Bug?");
		return nullptr;
	}
	else {
		if (std::get<13>(*ra) == nullptr) {
			std::get<13>(*ra) = memnew(ClusterBuilderRD);
			std::get<13>(*ra)->set_shared(p_cluster_builder_shared);
			std::get<13>(*ra)->setup(
				Size2i(std::get<1>(*ra), std::get<1>(*ra)), get_max_cluster_elements(), RID(), RID(), RID());
		}
		return std::get<13>(*ra);
	}
}

void RendererRD::LightStorage::free_reflection_data()
{
	if (reflection_buffer.is_valid()) {
		RD::free_rid(reflection_buffer);
		reflection_buffer = RID();
	}

	if (reflections != nullptr) {
		memdelete_arr(reflections);
		reflections = nullptr;
	}

	if (reflection_sort != nullptr) {
		memdelete_arr(reflection_sort);
		reflection_sort = nullptr;
	}
}

void RendererRD::LightStorage::set_max_reflection_probes(const uint32_t p_max_reflection_probes)
{
	max_reflections = p_max_reflection_probes;
	reflections = memnew_arr(ReflectionData, max_reflections);
	reflection_sort = memnew_arr(InstanceSort<ReflectionProbeInstance>, max_reflections);
	reflection_buffer = RD::storage_buffer_create(sizeof(ReflectionData) * max_reflections);
}

void RendererRD::LightStorage::update_reflection_probe_buffer(RenderDataRD* p_render_data,
	const PagedArray<RID>& p_reflections, const Transform3D& p_camera_inverse_transform,
	RID p_environment)
{
	reflection_count = 0;

	for (uint32_t i = 0; i < (uint32_t)p_reflections.size(); i++) {
		if (reflection_count == max_reflections) {
			break;
		}

		ReflectionProbeInstance* rpi =
			reflection_probe_instance_owner.get_or_null(p_reflections[i]);
		if (!rpi) {
			continue;
		}
		ReflectionProbe* probe = reflection_probe_owner.get_or_null(std::get<0>(*rpi));
		Vector3 extents = probe->size / 2;
		float probe_size = extents.length();

		reflection_sort[reflection_count].instance = rpi;
		reflection_sort[reflection_count].depth = -probe_size;
		reflection_count++;
	}

	if (reflection_count > 0) {
		SortArray<InstanceSort<ReflectionProbeInstance>> sort_array;
		sort_array.sort(reflection_sort, reflection_count);
	}

	bool using_forward_ids = ForwardIDStorage::uses_forward_ids();
	for (uint32_t i = 0; i < reflection_count; i++) {
		ReflectionProbeInstance* rpi = reflection_sort[i].instance;

		std::get<6>(*rpi) = RendererCompositor::get_frame_number();

		if (using_forward_ids) {
			ForwardIDStorage::map_forward_id(
				FORWARD_ID_TYPE_REFLECTION_PROBE, std::get<8>(*rpi), i, std::get<6>(*rpi));
		}

		ReflectionProbe* probe = reflection_probe_owner.get_or_null(std::get<0>(*rpi));

		ReflectionData& reflection_ubo = reflections[i];

		Vector3 extents = probe->size / 2;

		std::get<7>(*rpi) = probe->reflection_mask;

		reflection_ubo.box_extents[0] = extents.x;
		reflection_ubo.box_extents[1] = extents.y;
		reflection_ubo.box_extents[2] = extents.z;
		reflection_ubo.index = std::get<1>(*rpi);

		Vector3 origin_offset = probe->origin_offset;

		reflection_ubo.box_offset[0] = origin_offset.x;
		reflection_ubo.box_offset[1] = origin_offset.y;
		reflection_ubo.box_offset[2] = origin_offset.z;
		reflection_ubo.mask = probe->reflection_mask;

		reflection_ubo.intensity = probe->intensity;
		reflection_ubo.blend_distance = probe->blend_distance;
		reflection_ubo.ambient_mode = probe->ambient_mode;

		reflection_ubo.exterior = !probe->interior;
		reflection_ubo.box_project = probe->box_projection;
		reflection_ubo.exposure_normalization = 1.0;

		if (p_render_data->camera_attributes.is_valid()) {
			float exposure =
				RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
					p_render_data->camera_attributes);
			reflection_ubo.exposure_normalization = exposure / probe->baked_exposure;
		}

		Color ambient_linear = probe->ambient_color.srgb_to_linear();
		float interior_ambient_energy = probe->ambient_color_energy;
		reflection_ubo.ambient[0] = ambient_linear.r * interior_ambient_energy;
		reflection_ubo.ambient[1] = ambient_linear.g * interior_ambient_energy;
		reflection_ubo.ambient[2] = ambient_linear.b * interior_ambient_energy;

		Transform3D transform = std::get<9>(*rpi);
		Transform3D proj = (p_camera_inverse_transform * transform).inverse();
		MaterialStorage::store_transform(proj, reflection_ubo.local_matrix);

		// hook for subclass to do further processing.
		if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
			RendererSceneRenderImplementation::RenderForwardClustered::setup_added_reflection_probe(transform, extents);
		}
	}

	if (reflection_count > 0 && reflection_buffer.is_valid()) {
		RD::buffer_update(reflection_buffer, 0, reflection_count * sizeof(ReflectionData), reflections);
	}
}

RDC::DataFormat RendererRD::LightStorage::get_reflection_probe_color_format()
{
	return RendererSceneRenderRD::_render_buffers_get_preferred_color_format();
}

uint32_t RendererRD::LightStorage::get_reflection_probe_color_usage_bits(bool p_storage)
{
	return RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT |
		   (p_storage ? RDC::TEXTURE_USAGE_STORAGE_BIT : 0);
}

RDC::DataFormat RendererRD::LightStorage::get_reflection_probe_depth_format()
{
	return RD::texture_is_format_supported_for_usage(
			   RDC::DATA_FORMAT_D32_SFLOAT, RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)
			   ? RDC::DATA_FORMAT_D32_SFLOAT
			   : RDC::DATA_FORMAT_X8_D24_UNORM_PACK32;
}

uint32_t RendererRD::LightStorage::get_reflection_probe_depth_usage_bits()
{
	return RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT;
}

RID RendererRD::LightStorage::lightmap_allocate() { return lightmap_owner.allocate_rid(); }

void RendererRD::LightStorage::lightmap_initialize(RID p_lightmap)
{
	lightmap_owner.initialize_rid(p_lightmap, Lightmap());
}

void RendererRD::LightStorage::lightmap_free(RID p_rid)
{
	lightmap_set_textures(p_rid, RID(), false);
	Lightmap* lightmap = lightmap_owner.get_or_null(p_rid);
	lightmap->dependency.deleted_notify(p_rid);
	lightmap_owner.free(p_rid);
}

void RendererRD::LightStorage::lightmap_set_textures(
	RID p_lightmap, RID p_light, bool p_uses_spherical_haromics)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	lightmap_array_version++;

	// erase lightmap users
	if (lm->light_texture.is_valid()) {
		TextureStorage::Texture* t = RendererRD::TextureStorage::get_texture(lm->light_texture);
		if (t) {
			t->lightmap_users.erase(p_lightmap);
		}
	}

	TextureStorage::Texture* t = RendererRD::TextureStorage::get_texture(p_light);
	lm->light_texture = p_light;
	lm->uses_spherical_harmonics = p_uses_spherical_haromics;

	RID default_2d_array = RendererRD::TextureStorage::texture_rd_get_default(
		TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
	if (!t) {
		if (using_lightmap_array) {
			if (lm->array_index >= 0) {
				lightmap_textures.write[lm->array_index] = default_2d_array;
				lm->array_index = -1;
			}
		}

		return;
	}

	t->lightmap_users.insert(p_lightmap);
	lm->light_texture_size = Vector2i(t->width, t->height);

	if (using_lightmap_array) {
		if (lm->array_index < 0) {
			// not in array, try to put in array
			for (int i = 0; i < lightmap_textures.size(); i++) {
				if (lightmap_textures[i] == default_2d_array) {
					lm->array_index = i;
					break;
				}
			}
		}
		ERR_FAIL_COND_MSG(lm->array_index < 0,
			"Maximum amount of lightmaps in use (" + itos(lightmap_textures.size()) +
				") has been exceeded, lightmap will not display properly.");

		lightmap_textures.write[lm->array_index] = t->rd_texture;
	}
}

void RendererRD::LightStorage::lightmap_set_probe_bounds(RID p_lightmap, const AABB& p_bounds)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);
	lm->bounds = p_bounds;
}

void RendererRD::LightStorage::lightmap_set_probe_interior(RID p_lightmap, bool p_interior)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);
	lm->interior = p_interior;
}

void RendererRD::LightStorage::lightmap_set_probe_capture_data(RID p_lightmap,
	const PackedVector3Array& p_points, const PackedColorArray& p_point_sh,
	const PackedInt32Array& p_tetrahedra, const PackedInt32Array& p_bsp_tree)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	if (p_points.size()) {
		ERR_FAIL_COND(p_points.size() * 9 != p_point_sh.size());
		ERR_FAIL_COND((p_tetrahedra.size() % 4) != 0);
		ERR_FAIL_COND((p_bsp_tree.size() % 6) != 0);
	}

	lm->points = p_points;
	lm->bsp_tree = p_bsp_tree;
	lm->point_sh = p_point_sh;
	lm->tetrahedra = p_tetrahedra;
}

void RendererRD::LightStorage::lightmap_set_baked_exposure_normalization(
	RID p_lightmap, float p_exposure)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	lm->baked_exposure = p_exposure;
}

PackedVector3Array RendererRD::LightStorage::lightmap_get_probe_capture_points(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, PackedVector3Array());

	return lm->points;
}

PackedColorArray RendererRD::LightStorage::lightmap_get_probe_capture_sh(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, PackedColorArray());
	return lm->point_sh;
}

PackedInt32Array RendererRD::LightStorage::lightmap_get_probe_capture_tetrahedra(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, PackedInt32Array());
	return lm->tetrahedra;
}

PackedInt32Array RendererRD::LightStorage::lightmap_get_probe_capture_bsp_tree(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, PackedInt32Array());
	return lm->bsp_tree;
}

void RendererRD::LightStorage::lightmap_set_probe_capture_update_speed(float p_speed)
{
	lightmap_probe_capture_update_speed = p_speed;
}

Dependency* RendererRD::LightStorage::lightmap_get_dependency(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, nullptr);

	return &lm->dependency;
}

void RendererRD::LightStorage::lightmap_tap_sh_light(
	RID p_lightmap, const Vector3& p_point, Color* r_sh)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	for (int i = 0; i < 9; i++) {
		r_sh[i] = Color(0, 0, 0, 0);
	}

	if (!lm->points.size() || !lm->bsp_tree.size() || !lm->tetrahedra.size()) {
		return;
	}

	static_assert(sizeof(Lightmap::BSP) == 24);

	const Lightmap::BSP* bsp = (const Lightmap::BSP*)lm->bsp_tree.ptr();
	int32_t node = 0;
	while (node >= 0) {
		if (Plane(bsp[node].plane[0], bsp[node].plane[1], bsp[node].plane[2], bsp[node].plane[3])
				.is_point_over(p_point)) {
#ifdef DEBUG_ENABLED
			ERR_FAIL_COND(bsp[node].over >= 0 && bsp[node].over < node);
#endif

			node = bsp[node].over;
		}
		else {
#ifdef DEBUG_ENABLED
			ERR_FAIL_COND(bsp[node].under >= 0 && bsp[node].under < node);
#endif
			node = bsp[node].under;
		}
	}

	if (node == Lightmap::BSP::EMPTY_LEAF) {
		return; // nothing could be done
	}

	node = Math::abs(node) - 1;

	uint32_t* tetrahedron = (uint32_t*)&lm->tetrahedra[node * 4];
	Vector3 points[4] = {lm->points[tetrahedron[0]], lm->points[tetrahedron[1]],
		lm->points[tetrahedron[2]], lm->points[tetrahedron[3]]};
	const Color* sh_colors[4]{&lm->point_sh[tetrahedron[0] * 9], &lm->point_sh[tetrahedron[1] * 9],
		&lm->point_sh[tetrahedron[2] * 9], &lm->point_sh[tetrahedron[3] * 9]};
	Color barycentric = Geometry3D::tetrahedron_get_barycentric_coords(
		points[0], points[1], points[2], points[3], p_point);

	for (int i = 0; i < 4; i++) {
		float c = CLAMP(barycentric[i], 0.0, 1.0);
		for (int j = 0; j < 9; j++) {
			r_sh[j] += sh_colors[i][j] * c;
		}
	}
}

bool RendererRD::LightStorage::lightmap_is_interior(RID p_lightmap)
{
	const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, false);
	return lm->interior;
}

AABB RendererRD::LightStorage::lightmap_get_aabb(RID p_lightmap)
{
	const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, AABB());
	return lm->bounds;
}

void RendererRD::LightStorage::lightmap_set_shadowmask_textures(RID p_lightmap, RID p_shadow)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	// Erase lightmap users from shadow texture.
	if (lm->shadow_texture.is_valid()) {
		TextureStorage::Texture* t = RendererRD::TextureStorage::get_texture(lm->shadow_texture);
		if (t) {
			t->lightmap_users.erase(p_lightmap);
		}
	}

	TextureStorage::Texture* t = RendererRD::TextureStorage::get_texture(p_shadow);
	lm->shadow_texture = p_shadow;

	RID default_2d_array = RendererRD::TextureStorage::texture_rd_get_default(
		TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
	if (!t) {
		if (lm->array_index >= 0) {
			shadowmask_textures.write[lm->array_index] = default_2d_array;
			lm->array_index = -1;
		}

		return;
	}

	t->lightmap_users.insert(p_lightmap);

	if (lm->array_index < 0) {
		// Not in array, try to put in array.
		for (int i = 0; i < shadowmask_textures.size(); i++) {
			if (shadowmask_textures[i] == default_2d_array) {
				lm->array_index = i;
				break;
			}
		}
	}

	ERR_FAIL_COND_MSG(
		lm->array_index < 0, vformat("Maximum amount of shadowmasks in use (%d) has been exceeded, "
									 "shadowmask will not display properly.",
								 shadowmask_textures.size()));

	shadowmask_textures.write[lm->array_index] = t->rd_texture;
}

RSE::ShadowmaskMode RendererRD::LightStorage::lightmap_get_shadowmask_mode(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, RSE::SHADOWMASK_MODE_NONE);

	return lm->shadowmask_mode;
}

void RendererRD::LightStorage::lightmap_set_shadowmask_mode(
	RID p_lightmap, RSE::ShadowmaskMode p_mode)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	lm->shadowmask_mode = p_mode;
}

RID RendererRD::LightStorage::lightmap_instance_create(RID p_lightmap)
{
	return lightmap_instance_owner.make_rid(LightmapInstance(p_lightmap, Transform3D()));
}

void RendererRD::LightStorage::lightmap_instance_free(RID p_lightmap)
{
	lightmap_instance_owner.free(p_lightmap);
}

void RendererRD::LightStorage::lightmap_instance_set_transform(
	RID p_lightmap, const Transform3D& p_transform)
{
	LightmapInstance* li = lightmap_instance_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(li);
	li->second = p_transform;
}

RID RendererRD::LightStorage::shadow_atlas_create()
{
	return shadow_atlas_owner.make_rid(ShadowAtlas());
}

void RendererRD::LightStorage::shadow_atlas_free(RID p_atlas)
{
	if (p_atlas.is_null() || !shadow_atlas_owner.owns(p_atlas)) {
		return;
	}
	shadow_atlas_set_size(p_atlas, 0);
	shadow_atlas_owner.free(p_atlas);
}

void RendererRD::LightStorage::_update_shadow_atlas(ShadowAtlas* shadow_atlas)
{
	if (std::get<3>(*shadow_atlas) > 0 && std::get<5>(*shadow_atlas).is_null()) {
		RDC::TextureFormat tf;
		tf.format = get_shadow_atlas_depth_format(std::get<4>(*shadow_atlas));
		tf.width = std::get<3>(*shadow_atlas);
		tf.height = std::get<3>(*shadow_atlas);
		tf.usage_bits = get_shadow_atlas_depth_usage_bits();

		std::get<5>(*shadow_atlas) = RD::texture_create(tf, RDD::TextureView());
		Vector<RID> fb_tex;
		fb_tex.push_back(std::get<5>(*shadow_atlas));
		std::get<6>(*shadow_atlas) = RD::framebuffer_create(fb_tex);
	}
}

void RendererRD::LightStorage::shadow_atlas_set_size(RID p_atlas, int p_size, bool p_16_bits)
{
	ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_atlas);
	ERR_FAIL_NULL(shadow_atlas);
	ERR_FAIL_COND(p_size < 0);
	p_size = Math::next_power_of_2((uint32_t)p_size);

	if (p_size == std::get<3>(*shadow_atlas) && p_16_bits == std::get<4>(*shadow_atlas)) {
		return;
	}

	// erasing atlas
	if (std::get<5>(*shadow_atlas).is_valid()) {
		RD::free_rid(std::get<5>(*shadow_atlas));
		std::get<5>(*shadow_atlas) = RID();
	}
	for (int i = 0; i < 4; i++) {
		// clear subdivisions
		std::get<1>(std::get<0>(*shadow_atlas)[i]).clear();
		std::get<1>(std::get<0>(*shadow_atlas)[i]).resize(int64_t(
			std::get<0>(std::get<0>(*shadow_atlas)[i]) * std::get<0>(std::get<0>(*shadow_atlas)[i])));
	}

	// erase shadow atlas reference from lights
	for (const KeyValue<RID, uint32_t>& E : std::get<9>(*shadow_atlas)) {
		LightInstance* li = light_instance_owner.get_or_null(E.key);
		ERR_CONTINUE(!li);
		li->shadow_atlases.erase(p_atlas);
	}

	// clear owners
	std::get<9>(*shadow_atlas).clear();

	std::get<3>(*shadow_atlas) = p_size;
	std::get<4>(*shadow_atlas) = p_16_bits;
}

void RendererRD::LightStorage::shadow_atlas_set_quadrant_subdivision(
	RID p_atlas, int p_quadrant, int p_subdivision)
{
	ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_atlas);
	ERR_FAIL_NULL(shadow_atlas);
	ERR_FAIL_INDEX(p_quadrant, 4);
	ERR_FAIL_INDEX(p_subdivision, 16384);

	uint32_t subdiv = Math::next_power_of_2((uint32_t)p_subdivision);
	if (subdiv & 0xaaaaaaaa) { // sqrt(subdiv) must be integer
		subdiv <<= 1;
	}

	subdiv = int(Math::sqrt((float)subdiv));

	// obtain the number that will be x*x

	if (std::get<0>(std::get<0>(*shadow_atlas)[p_quadrant]) == subdiv) {
		return;
	}

	// erase all data from quadrant
	for (int i = 0; i < std::get<1>(std::get<0>(*shadow_atlas)[p_quadrant]).size(); i++) {
		if (std::get<0>(std::get<1>(std::get<0>(*shadow_atlas)[p_quadrant])[i]).is_valid()) {
			std::get<9>(*shadow_atlas).erase(std::get<0>(std::get<1>(std::get<0>(*shadow_atlas)[p_quadrant])[i]));
			LightInstance* li = light_instance_owner.get_or_null(
				std::get<0>(std::get<1>(std::get<0>(*shadow_atlas)[p_quadrant])[i]));
			ERR_CONTINUE(!li);
			li->shadow_atlases.erase(p_atlas);
		}
	}

	std::get<1>(std::get<0>(*shadow_atlas)[p_quadrant]).clear();
	std::get<1>(std::get<0>(*shadow_atlas)[p_quadrant]).resize(subdiv * subdiv);
	std::get<0>(std::get<0>(*shadow_atlas)[p_quadrant]) = subdiv;

	// cache the smallest subdiv (for faster allocation in light update)

	std::get<2>(*shadow_atlas) = 1 << 30;

	for (int i = 0; i < 4; i++) {
		if (std::get<0>(std::get<0>(*shadow_atlas)[i])) {
			std::get<2>(*shadow_atlas) =
				MIN(std::get<2>(*shadow_atlas), std::get<0>(std::get<0>(*shadow_atlas)[i]));
		}
	}

	if (std::get<2>(*shadow_atlas) == 1 << 30) {
		std::get<2>(*shadow_atlas) = 0;
	}

	// resort the size orders, simple bublesort for 4 elements..

	int swaps = 0;
	do {
		swaps = 0;

		for (int i = 0; i < 3; i++) {
			if (std::get<0>(std::get<0>(*shadow_atlas)[std::get<1>(*shadow_atlas)[i]]) <
				std::get<0>(std::get<0>(*shadow_atlas)[std::get<1>(*shadow_atlas)[i + 1]])) {
				SWAP(std::get<1>(*shadow_atlas)[i], std::get<1>(*shadow_atlas)[i + 1]);
				swaps++;
			}
		}
	} while (swaps > 0);
}

bool RendererRD::LightStorage::_shadow_atlas_find_shadow(ShadowAtlas* shadow_atlas,
	int* p_in_quadrants, int p_quadrant_count, int p_current_subdiv, uint64_t p_tick,
	int& r_quadrant, int& r_shadow)
{
	for (int i = p_quadrant_count - 1; i >= 0; i--) {
		int qidx = p_in_quadrants[i];

		if (std::get<0>(std::get<0>(*shadow_atlas)[qidx]) == (uint32_t)p_current_subdiv) {
			return false;
		}

		// look for an empty space
		int sc = std::get<1>(std::get<0>(*shadow_atlas)[qidx]).size();
		const RendererShadowAtlasShadow* sarr = std::get<1>(std::get<0>(*shadow_atlas)[qidx]).ptr();

		int found_free_idx = -1; // found a free one
		int found_used_idx = -1; // found existing one, must steal it
		uint64_t min_pass =
			0; // pass of the existing one, try to use the least recently used one (LRU fashion)

		for (int j = 0; j < sc; j++) {
			if (!std::get<0>(sarr[j]).is_valid()) {
				found_free_idx = j;
				break;
			}

			LightInstance* sli = light_instance_owner.get_or_null(std::get<0>(sarr[j]));
			ERR_CONTINUE(!sli);

			if (sli->last_scene_pass != RendererSceneRenderRD::get_scene_pass()) {
				// was just allocated, don't kill it so soon, wait a bit..
				if (p_tick - std::get<4>(sarr[j]) < shadow_atlas_realloc_tolerance_msec) {
					continue;
				}

				if (found_used_idx == -1 || sli->last_scene_pass < min_pass) {
					found_used_idx = j;
					min_pass = sli->last_scene_pass;
				}
			}
		}

		if (found_free_idx == -1 && found_used_idx == -1) {
			continue; // nothing found
		}

		if (found_free_idx == -1 && found_used_idx != -1) {
			found_free_idx = found_used_idx;
		}

		r_quadrant = qidx;
		r_shadow = found_free_idx;

		return true;
	}

	return false;
}

bool RendererRD::LightStorage::_shadow_atlas_find_omni_shadows(ShadowAtlas* shadow_atlas,
	int* p_in_quadrants, int p_quadrant_count, int p_current_subdiv, uint64_t p_tick,
	int& r_quadrant, int& r_shadow)
{
	for (int i = p_quadrant_count - 1; i >= 0; i--) {
		int qidx = p_in_quadrants[i];

		if (std::get<0>(std::get<0>(*shadow_atlas)[qidx]) == (uint32_t)p_current_subdiv) {
			return false;
		}

		// look for an empty space
		int sc = std::get<1>(std::get<0>(*shadow_atlas)[qidx]).size();
		const RendererShadowAtlasShadow* sarr = std::get<1>(std::get<0>(*shadow_atlas)[qidx]).ptr();

		int found_idx = -1;
		uint64_t min_pass =
			0; // sum of currently selected spots, try to get the least recently used pair

		for (int j = 0; j < sc - 1; j++) {
			uint64_t pass = 0;

			if (std::get<0>(sarr[j]).is_valid()) {
				LightInstance* sli = light_instance_owner.get_or_null(std::get<0>(sarr[j]));
				ERR_CONTINUE(!sli);

				if (sli->last_scene_pass == RendererSceneRenderRD::get_scene_pass()) {
					continue;
				}

				// was just allocated, don't kill it so soon, wait a bit..
				if (p_tick - std::get<4>(sarr[j]) < shadow_atlas_realloc_tolerance_msec) {
					continue;
				}
				pass += sli->last_scene_pass;
			}

			if (std::get<0>(sarr[j + 1]).is_valid()) {
				LightInstance* sli = light_instance_owner.get_or_null(std::get<0>(sarr[j + 1]));
				ERR_CONTINUE(!sli);

				if (sli->last_scene_pass == RendererSceneRenderRD::get_scene_pass()) {
					continue;
				}

				// was just allocated, don't kill it so soon, wait a bit..
				if (p_tick - std::get<4>(sarr[j + 1]) < shadow_atlas_realloc_tolerance_msec) {
					continue;
				}
				pass += sli->last_scene_pass;
			}

			if (found_idx == -1 || pass < min_pass) {
				found_idx = j;
				min_pass = pass;

				// we found two empty spots, no need to check the rest
				if (pass == 0) {
					break;
				}
			}
		}

		if (found_idx == -1) {
			continue; // nothing found
		}

		r_quadrant = qidx;
		r_shadow = found_idx;

		return true;
	}

	return false;
}

bool RendererRD::LightStorage::shadow_atlas_update_light(
	RID p_atlas, RID p_light_instance, float p_coverage, uint64_t p_light_version)
{
	ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_atlas);
	ERR_FAIL_NULL_V(shadow_atlas, false);

	LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL_V(li, false);

	if (std::get<3>(*shadow_atlas) == 0 || std::get<2>(*shadow_atlas) == 0) {
		return false;
	}

	uint32_t quad_size = std::get<3>(*shadow_atlas) >> 1;
	int desired_fit = MIN(quad_size / std::get<2>(*shadow_atlas),
		Math::next_power_of_2(uint32_t(quad_size * p_coverage)));

	int valid_quadrants[4];
	int valid_quadrant_count = 0;
	int best_size = -1;	  // best size found
	int best_subdiv = -1; // subdiv for the best size

	// find the quadrants this fits into, and the best possible size it can fit into
	for (int i = 0; i < 4; i++) {
		int q = std::get<1>(*shadow_atlas)[i];
		int sd = std::get<0>(std::get<0>(*shadow_atlas)[q]);
		if (sd == 0) {
			continue; // unused
		}

		int max_fit = quad_size / sd;

		if (best_size != -1 && max_fit > best_size) {
			break; // too large
		}

		valid_quadrants[valid_quadrant_count++] = q;
		best_subdiv = sd;

		if (max_fit >= desired_fit) {
			best_size = max_fit;
		}
	}

	ERR_FAIL_COND_V(valid_quadrant_count == 0, false);

	uint64_t tick = OS::get_ticks_msec();

	uint32_t old_key = SHADOW_INVALID;
	uint32_t old_quadrant = SHADOW_INVALID;
	uint32_t old_shadow = SHADOW_INVALID;
	int old_subdivision = -1;

	bool should_realloc = false;
	bool should_redraw = false;

	if (std::get<9>(*shadow_atlas).has(p_light_instance)) {
		old_key = std::get<9>(*shadow_atlas)[p_light_instance];
		old_quadrant = (old_key >> QUADRANT_SHIFT) & 0x3;
		old_shadow = old_key & SHADOW_INDEX_MASK;

		should_realloc =
			std::get<0>(std::get<0>(*shadow_atlas)[old_quadrant]) != (uint32_t)best_subdiv &&
			(tick - std::get<4>(std::get<1>(std::get<0>(*shadow_atlas)[old_quadrant])[old_shadow]) >
				shadow_atlas_realloc_tolerance_msec);
		should_redraw =
			std::get<2>(std::get<1>(std::get<0>(*shadow_atlas)[old_quadrant])[old_shadow]) != p_light_version;

		if (!should_realloc) {
			std::get<2>(std::get<1>(std::get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow]) =
				p_light_version;
			// already existing, see if it should redraw or it's just OK
			return should_redraw;
		}

		old_subdivision = std::get<0>(std::get<0>(*shadow_atlas)[old_quadrant]);
	}

	bool is_omni = li->light_type == RSE::LIGHT_OMNI;
	bool found_shadow = false;
	int new_quadrant = -1;
	int new_shadow = -1;

	if (is_omni) {
		found_shadow = _shadow_atlas_find_omni_shadows(shadow_atlas, valid_quadrants,
			valid_quadrant_count, old_subdivision, tick, new_quadrant, new_shadow);
	}
	else {
		found_shadow = _shadow_atlas_find_shadow(shadow_atlas, valid_quadrants,
			valid_quadrant_count, old_subdivision, tick, new_quadrant, new_shadow);
	}

	if (found_shadow) {
		if (old_quadrant != SHADOW_INVALID) {
			std::get<2>(std::get<1>(std::get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow]) = 0;
			std::get<0>(std::get<1>(std::get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow]) = RID();

			if (old_key & OMNI_LIGHT_FLAG) {
				std::get<2>(std::get<1>(std::get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow + 1]) = 0;
				std::get<0>(std::get<1>(std::get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow + 1]) = RID();
			}
		}

		uint32_t new_key = new_quadrant << QUADRANT_SHIFT;
		new_key |= new_shadow;

		RendererShadowAtlasShadow* sh =
			&std::get<1>(std::get<0>(*shadow_atlas)[new_quadrant]).write[new_shadow];
		_shadow_atlas_invalidate_shadow(sh, p_atlas, shadow_atlas, new_quadrant, new_shadow);

		std::get<0>(*sh) = p_light_instance;
		std::get<4>(*sh) = tick;
		std::get<2>(*sh) = p_light_version;

		if (is_omni) {
			new_key |= OMNI_LIGHT_FLAG;

			int new_omni_shadow = new_shadow + 1;
			RendererShadowAtlasShadow* extra_sh =
				&std::get<1>(std::get<0>(*shadow_atlas)[new_quadrant]).write[new_omni_shadow];
			_shadow_atlas_invalidate_shadow(
				extra_sh, p_atlas, shadow_atlas, new_quadrant, new_omni_shadow);

			std::get<0>(*extra_sh) = p_light_instance;
			std::get<4>(*extra_sh) = tick;
			std::get<2>(*extra_sh) = p_light_version;
		}

		li->shadow_atlases.insert(p_atlas);

		// update it in map
		std::get<9>(*shadow_atlas)[p_light_instance] = new_key;
		// make it dirty, as it should redraw anyway
		return true;
	}

	return should_redraw;
}

void RendererRD::LightStorage::_shadow_atlas_invalidate_shadow(
	RendererShadowAtlasShadow* p_shadow, RID p_atlas, ShadowAtlas* p_shadow_atlas,
	uint32_t p_quadrant, uint32_t p_shadow_idx)
{
	if (std::get<0>(*p_shadow).is_valid()) {
		LightInstance* sli = light_instance_owner.get_or_null(std::get<0>(*p_shadow));
		uint32_t old_key = std::get<9>(*p_shadow_atlas)[std::get<0>(*p_shadow)];

		if (old_key & OMNI_LIGHT_FLAG) {
			uint32_t s = old_key & SHADOW_INDEX_MASK;
			uint32_t omni_shadow_idx = p_shadow_idx + (s == (uint32_t)p_shadow_idx ? 1 : -1);
			RendererShadowAtlasShadow* omni_shadow =
				&std::get<1>(std::get<0>(*p_shadow_atlas)[p_quadrant]).write[omni_shadow_idx];
			std::get<2>(*omni_shadow) = 0;
			std::get<0>(*omni_shadow) = RID();
		}

		std::get<9>(*p_shadow_atlas).erase(std::get<0>(*p_shadow));
		std::get<2>(*p_shadow) = 0;
		std::get<0>(*p_shadow) = RID();
		sli->shadow_atlases.erase(p_atlas);
	}
}

void RendererRD::LightStorage::shadow_atlas_update(RID p_atlas)
{
	ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_atlas);
	ERR_FAIL_NULL(shadow_atlas);

	_update_shadow_atlas(shadow_atlas);
}

RDC::DataFormat RendererRD::LightStorage::get_shadow_atlas_depth_format(bool p_16_bits)
{
	return p_16_bits ? RDC::DATA_FORMAT_D16_UNORM : RDC::DATA_FORMAT_D32_SFLOAT;
}

uint32_t RendererRD::LightStorage::get_shadow_atlas_depth_usage_bits()
{
	return RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
}

void RendererRD::LightStorage::update_directional_shadow_atlas()
{
	if (directional_shadow_depth.is_null() && directional_shadow_size > 0) {
		RDC::TextureFormat tf;
		tf.format = get_shadow_atlas_depth_format(directional_shadow_use_16_bits);
		tf.width = directional_shadow_size;
		tf.height = directional_shadow_size;
		tf.usage_bits = get_shadow_atlas_depth_usage_bits();

		directional_shadow_depth = RD::texture_create(tf, RDD::TextureView());
		Vector<RID> fb_tex;
		fb_tex.push_back(directional_shadow_depth);
		directional_shadow_fb = RD::framebuffer_create(fb_tex);
	}
}

void RendererRD::LightStorage::directional_shadow_atlas_set_size(int p_size, bool p_16_bits)
{
	p_size = Math::nearest_power_of_2_templated(p_size);

	if (directional_shadow_size == p_size && directional_shadow_use_16_bits == p_16_bits) {
		return;
	}

	directional_shadow_size = p_size;
	directional_shadow_use_16_bits = p_16_bits;

	if (directional_shadow_depth.is_valid()) {
		RD::free_rid(directional_shadow_depth);
		directional_shadow_depth = RID();
		RendererSceneRenderRD::base_uniforms_changed();
	}
}

void RendererRD::LightStorage::set_directional_shadow_count(int p_count)
{
	directional_shadow_light_count = p_count;
	directional_shadow_current_light = 0;
}

static Rect2i _get_directional_shadow_rect(int p_size, int p_shadow_count, int p_shadow_index)
{
	int split_h = 1;
	int split_v = 1;

	while (split_h * split_v < p_shadow_count) {
		if (split_h == split_v) {
			split_h <<= 1;
		}
		else {
			split_v <<= 1;
		}
	}

	Rect2i rect(0, 0, p_size, p_size);
	rect.size.width /= split_h;
	rect.size.height /= split_v;

	rect.position.x = rect.size.width * (p_shadow_index % split_h);
	rect.position.y = rect.size.height * (p_shadow_index / split_h);

	return rect;
}

Rect2i RendererRD::LightStorage::get_directional_shadow_rect()
{
	return _get_directional_shadow_rect(
		directional_shadow_size, directional_shadow_light_count, directional_shadow_current_light);
}

int RendererRD::LightStorage::get_directional_light_shadow_size(RID p_light_instance)
{
	ERR_FAIL_COND_V(directional_shadow_light_count == 0, 0);

	Rect2i r =
		_get_directional_shadow_rect(directional_shadow_size, directional_shadow_light_count, 0);

	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL_V(light_instance, 0);

	switch (light_directional_get_shadow_mode(light_instance->light)) {
	case RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL:
		break; // none
	case RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS:
		r.size.height /= 2;
		break;
	case RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS:
		r.size /= 2;
		break;
	}

	return MAX(r.size.width, r.size.height);
}

RendererRD::LightStorage::ShadowCubemap* RendererRD::LightStorage::_get_shadow_cubemap(int p_size)
{
	if (!shadow_cubemaps.has(p_size)) {
		ShadowCubemap sc;
		{
			RDC::TextureFormat tf;
			tf.format = get_cubemap_depth_format();
			tf.width = p_size;

			tf.height = p_size;
			tf.texture_type = RDC::TEXTURE_TYPE_CUBE;
			tf.array_layers = 6;
			tf.usage_bits = get_cubemap_depth_usage_bits();
			sc.first = RD::texture_create(tf, RDD::TextureView());
		}

		for (int i = 0; i < 6; i++) {
			RID side_texture =
				RD::texture_create_shared_from_slice(RD::TextureView(), sc.first, i, 0);
			Vector<RID> fbtex;
			fbtex.push_back(side_texture);
			sc.second[i] = RD::framebuffer_create(fbtex);
		}

		shadow_cubemaps[p_size] = sc;
	}

	return &shadow_cubemaps[p_size];
}

RID RendererRD::LightStorage::get_cubemap(int p_size)
{
	ShadowCubemap* cubemap = _get_shadow_cubemap(p_size);

	return cubemap->first;
}

RID RendererRD::LightStorage::get_cubemap_fb(int p_size, int p_pass)
{
	ShadowCubemap* cubemap = _get_shadow_cubemap(p_size);

	return cubemap->second[p_pass];
}

RDC::DataFormat RendererRD::LightStorage::get_cubemap_depth_format()
{
	return RD::texture_is_format_supported_for_usage(
			   RDC::DATA_FORMAT_D32_SFLOAT, RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)
			   ? RDC::DATA_FORMAT_D32_SFLOAT
			   : RDC::DATA_FORMAT_X8_D24_UNORM_PACK32;
}

uint32_t RendererRD::LightStorage::get_cubemap_depth_usage_bits()
{
	return RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT;
}

bool RendererRD::LightStorage::get_shadow_cubemaps_used() { return shadow_cubemaps_used; }

bool RendererRD::LightStorage::get_shadow_dual_paraboloid_used()
{
	return shadow_dual_paraboloid_used;
}

RID RendererRD::LightStorage::reflection_atlas_create() { return RID(); }

void RendererRD::LightStorage::finalize()
{
	free_light_data();
	free_reflection_data();

	if (directional_shadow_depth.is_valid()) {
		RendererRD::LightStorage::free(directional_shadow_depth);
		directional_shadow_depth = RID();
	}

	for (KeyValue<int, ShadowCubemap>& E : shadow_cubemaps) {
		if (E.value.first.is_valid()) {
			RendererRD::LightStorage::free(E.value.first);
		}
	}
	shadow_cubemaps.clear();
}

bool RendererRD::LightStorage::has_directional_shadows(unsigned int p_index) { return false; }

#include "servers/display/display_server.h"

using namespace RendererRD;

bool MeshStorage::free(RID p_rid)
{
	if (owns_mesh(p_rid)) {
		mesh_free(p_rid);
		return true;
	}
	else if (owns_mesh_instance(p_rid)) {
		mesh_instance_free(p_rid);
		return true;
	}
	else if (owns_multimesh(p_rid)) {
		_multimesh_free(p_rid);
		return true;
	}
	else if (owns_skeleton(p_rid)) {
		skeleton_free(p_rid);
		return true;
	}

	return false;
}

RID MeshStorage::mesh_allocate() { return mesh_owner.allocate_rid(); }

void MeshStorage::mesh_initialize(RID p_rid) { mesh_owner.initialize_rid(p_rid, Mesh()); }

void MeshStorage::mesh_free(RID p_rid)
{
	mesh_clear(p_rid);
	mesh_set_shadow_mesh(p_rid, RID());
	Mesh* mesh = mesh_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(mesh);

	mesh->dependency.deleted_notify(p_rid);
	if (mesh->instances.size()) {
		ERR_PRINT("deleting mesh with active instances");
	}
	if (mesh->shadow_owners.size()) {
		for (Mesh* E : mesh->shadow_owners) {
			Mesh* shadow_owner = E;
			shadow_owner->shadow_mesh = RID();
			shadow_owner->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MESH);
		}
	}
	mesh_owner.free(p_rid);
}

void MeshStorage::mesh_set_blend_shape_count(RID p_mesh, int p_blend_shape_count)
{
	ERR_FAIL_COND(p_blend_shape_count < 0);

	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL(mesh);

	ERR_FAIL_COND(mesh->surface_count > 0); // surfaces already exist

	mesh->blend_shape_count = p_blend_shape_count;
}

void MeshStorage::mesh_add_surface(RID p_mesh, const RenderingServerTypes::SurfaceData& p_surface)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL(mesh);

	ERR_FAIL_COND(mesh->surface_count == RSE::MAX_MESH_SURFACES);

#ifdef DEBUG_ENABLED
	// do a validation, to catch errors first
	{
		uint32_t stride = 0;
		uint32_t attrib_stride = 0;
		uint32_t skin_stride = 0;

		for (int i = 0; i < RSE::ARRAY_WEIGHTS; i++) {
			if ((p_surface.format & (1ULL << i))) {
				switch (i) {
				case RSE::ARRAY_VERTEX: {
					if ((p_surface.format & RSE::ARRAY_FLAG_USE_2D_VERTICES) ||
						(p_surface.format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES)) {
						stride += sizeof(float) * 2;
					}
					else {
						stride += sizeof(float) * 3;
					}

				} break;
				case RSE::ARRAY_NORMAL: {
					stride += sizeof(uint16_t) * 2;

				} break;
				case RSE::ARRAY_TANGENT: {
					if (!(p_surface.format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES)) {
						stride += sizeof(uint16_t) * 2;
					}
				} break;
				case RSE::ARRAY_COLOR: {
					attrib_stride += sizeof(uint32_t);
				} break;
				case RSE::ARRAY_TEX_UV: {
					if (p_surface.format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) {
						attrib_stride += sizeof(uint16_t) * 2;
					}
					else {
						attrib_stride += sizeof(float) * 2;
					}

				} break;
				case RSE::ARRAY_TEX_UV2: {
					if (p_surface.format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) {
						attrib_stride += sizeof(uint16_t) * 2;
					}
					else {
						attrib_stride += sizeof(float) * 2;
					}

				} break;
				case RSE::ARRAY_CUSTOM0:
				case RSE::ARRAY_CUSTOM1:
				case RSE::ARRAY_CUSTOM2:
				case RSE::ARRAY_CUSTOM3: {
					int idx = i - RSE::ARRAY_CUSTOM0;
					const uint32_t fmt_shift[RSE::ARRAY_CUSTOM_COUNT] = {
						RSE::ARRAY_FORMAT_CUSTOM0_SHIFT, RSE::ARRAY_FORMAT_CUSTOM1_SHIFT,
						RSE::ARRAY_FORMAT_CUSTOM2_SHIFT, RSE::ARRAY_FORMAT_CUSTOM3_SHIFT};
					uint32_t fmt =
						(p_surface.format >> fmt_shift[idx]) & RSE::ARRAY_FORMAT_CUSTOM_MASK;
					const uint32_t fmtsize[RSE::ARRAY_CUSTOM_MAX] = {4, 4, 4, 8, 4, 8, 12, 16};
					attrib_stride += fmtsize[fmt];

				} break;
				case RSE::ARRAY_WEIGHTS:
				case RSE::ARRAY_BONES: {
					// uses a separate array
					bool use_8 = p_surface.format & RSE::ARRAY_FLAG_USE_8_BONE_WEIGHTS;
					skin_stride += sizeof(int16_t) * (use_8 ? 16 : 8);
				} break;
				}
			}
		}

		int expected_size = stride * p_surface.vertex_count;
		ERR_FAIL_COND_MSG(expected_size != p_surface.vertex_data.size(),
			"Size of vertex data provided (" + itos(p_surface.vertex_data.size()) +
				") does not match expected (" + itos(expected_size) + ")");

		int bs_expected_size = expected_size * mesh->blend_shape_count;

		ERR_FAIL_COND_MSG(bs_expected_size != p_surface.blend_shape_data.size(),
			"Size of blend shape data provided (" + itos(p_surface.blend_shape_data.size()) +
				") does not match expected (" + itos(bs_expected_size) + ")");

		int expected_attrib_size = attrib_stride * p_surface.vertex_count;
		ERR_FAIL_COND_MSG(expected_attrib_size != p_surface.attribute_data.size(),
			"Size of attribute data provided (" + itos(p_surface.attribute_data.size()) +
				") does not match expected (" + itos(expected_attrib_size) + ")");

		if ((p_surface.format & RSE::ARRAY_FORMAT_WEIGHTS) &&
			(p_surface.format & RSE::ARRAY_FORMAT_BONES)) {
			expected_size = skin_stride * p_surface.vertex_count;
			ERR_FAIL_COND_MSG(expected_size != p_surface.skin_data.size(),
				"Size of skin data provided (" + itos(p_surface.skin_data.size()) +
					") does not match expected (" + itos(expected_size) + ")");
		}
	}

#endif

	uint64_t surface_version = p_surface.format & (uint64_t(RSE::ARRAY_FLAG_FORMAT_VERSION_MASK)
													  << RSE::ARRAY_FLAG_FORMAT_VERSION_SHIFT);
	RenderingServerTypes::SurfaceData new_surface = p_surface;
#ifdef DISABLE_DEPRECATED

	ERR_FAIL_COND_MSG(surface_version != RSE::ARRAY_FLAG_FORMAT_CURRENT_VERSION,
		"Surface version provided (" +
			itos(int(surface_version >> RSE::ARRAY_FLAG_FORMAT_VERSION_SHIFT)) +
			") does not match current version (" +
			itos(RSE::ARRAY_FLAG_FORMAT_CURRENT_VERSION >> RSE::ARRAY_FLAG_FORMAT_VERSION_SHIFT) +
			")");

#else

	if (surface_version != uint64_t(RSE::ARRAY_FLAG_FORMAT_CURRENT_VERSION)) {
		Renderer::fix_surface_compatibility(new_surface);
		surface_version = new_surface.format & (RSE::ARRAY_FLAG_FORMAT_VERSION_MASK
												   << RSE::ARRAY_FLAG_FORMAT_VERSION_SHIFT);
		ERR_FAIL_COND_MSG(surface_version != RSE::ARRAY_FLAG_FORMAT_CURRENT_VERSION,
			vformat("Surface version provided (%d) does not match current version (%d).",
				(surface_version >> RSE::ARRAY_FLAG_FORMAT_VERSION_SHIFT) &
					RSE::ARRAY_FLAG_FORMAT_VERSION_MASK,
				(RSE::ARRAY_FLAG_FORMAT_CURRENT_VERSION >> RSE::ARRAY_FLAG_FORMAT_VERSION_SHIFT) &
					RSE::ARRAY_FLAG_FORMAT_VERSION_MASK));
	}
#endif

	Mesh::Surface* s = memnew(Mesh::Surface);

	s->format = new_surface.format;
	s->primitive = new_surface.primitive;

	const bool use_as_storage = (new_surface.skin_data.size() || mesh->blend_shape_count > 0);
	const bool requested_storage_buffer = (new_surface.format & RSE::ARRAY_FLAG_USE_STORAGE_BUFFER);
	const uint32_t as_storage_flag =
		(use_as_storage || requested_storage_buffer) ? RD::BUFFER_CREATION_AS_STORAGE_BIT : 0;
	const uint32_t requested_storage_flag =
		requested_storage_buffer ? RD::BUFFER_CREATION_AS_STORAGE_BIT : 0;

	if (new_surface.vertex_data.size()) {
		// If we have an uncompressed surface that contains normals, but not tangents, we need to
		// differentiate the array from a compressed array in the shader. To do so, we allow the
		// normal to read 4 components out of the buffer But only give it 2 components per normal.
		// So essentially, each vertex reads the next normal in normal.zw. This allows us to avoid
		// adding a shader permutation, and avoid passing dummy tangents. Since the stride is kept
		// small this should still be a net win for bandwidth. If we do this, then the last normal
		// will read past the end of the array. So we need to pad the array with dummy data.
		if (!(new_surface.format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) &&
			(new_surface.format & RSE::ARRAY_FORMAT_NORMAL) &&
			!(new_surface.format & RSE::ARRAY_FORMAT_TANGENT)) {
			// Unfortunately, we need to copy the buffer, which is fine as doing a resize triggers a
			// CoW anyway.
			Vector<uint8_t> new_vertex_data;
			new_vertex_data.resize_initialized(
				new_surface.vertex_data.size() + sizeof(uint16_t) * 2);
			memcpy(new_vertex_data.ptrw(), new_surface.vertex_data.ptr(),
				new_surface.vertex_data.size());
			s->vertex_buffer = RD::vertex_buffer_create(
				new_vertex_data.size(), new_vertex_data, as_storage_flag);
			s->vertex_buffer_size = new_vertex_data.size();
		}
		else {
			s->vertex_buffer = RD::vertex_buffer_create(
				new_surface.vertex_data.size(), new_surface.vertex_data, as_storage_flag);
			s->vertex_buffer_size = new_surface.vertex_data.size();
		}
	}

	if (new_surface.attribute_data.size()) {
		s->attribute_buffer = RD::vertex_buffer_create(
			new_surface.attribute_data.size(), new_surface.attribute_data, requested_storage_flag);
		s->attribute_buffer_size = new_surface.attribute_data.size();
	}
	if (new_surface.skin_data.size()) {
		s->skin_buffer = RD::vertex_buffer_create(
			new_surface.skin_data.size(), new_surface.skin_data, as_storage_flag);
		s->skin_buffer_size = new_surface.skin_data.size();
	}

	s->vertex_count = new_surface.vertex_count;

	if (new_surface.format & RSE::ARRAY_FORMAT_BONES) {
		mesh->has_bone_weights = true;
	}

	if (new_surface.index_count) {
		bool is_index_16 = new_surface.vertex_count <= 65536 && new_surface.vertex_count > 0;

		s->index_buffer = RD::index_buffer_create(new_surface.index_count,
			is_index_16 ? RDC::INDEX_BUFFER_FORMAT_UINT16 : RDC::INDEX_BUFFER_FORMAT_UINT32,
			new_surface.index_data);
		s->index_buffer_size = new_surface.index_data.size();
		s->index_count = new_surface.index_count;
		s->index_array =
			RD::index_array_create(s->index_buffer, 0, s->index_count);
		if (new_surface.lods.size()) {
			s->lods = memnew_arr(Mesh::Surface::LOD, new_surface.lods.size());
			s->lod_count = new_surface.lods.size();

			for (int i = 0; i < new_surface.lods.size(); i++) {
				uint32_t indices = new_surface.lods[i].second.size() / (is_index_16 ? 2 : 4);
				std::get<2>(s->lods[i]) = RD::index_buffer_create(indices,
					is_index_16 ? RDC::INDEX_BUFFER_FORMAT_UINT16 : RDC::INDEX_BUFFER_FORMAT_UINT32,
					new_surface.lods[i].second);
				std::get<3>(s->lods[i]) = new_surface.lods[i].second.size();
				std::get<4>(s->lods[i]) =
					RD::index_array_create(std::get<2>(s->lods[i]), 0, indices);
				std::get<0>(s->lods[i]) = new_surface.lods[i].first;
				std::get<1>(s->lods[i]) = indices;
			}
		}
	}

	ERR_FAIL_COND_MSG(!new_surface.index_count && !new_surface.vertex_count,
		"Meshes must contain a vertex array, an index array, or both");

	s->aabb = new_surface.aabb;
	s->bone_aabbs = new_surface.bone_aabbs; // only really useful for returning them.
	s->mesh_to_skeleton_xform = p_surface.mesh_to_skeleton_xform;

	s->uv_scale = new_surface.uv_scale;

	if (mesh->blend_shape_count > 0) {
		s->blend_shape_buffer = RD::storage_buffer_create(
			new_surface.blend_shape_data.size(), new_surface.blend_shape_data);
		s->blend_shape_buffer_size = new_surface.blend_shape_data.size();
	}

	if (use_as_storage) {
		Vector<RD::Uniform> uniforms;
		{
			RD::Uniform u;
			u.binding = 0;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			if (s->vertex_buffer.is_valid()) {
				u.append_id(s->vertex_buffer);
			}
			else {
				u.append_id(default_rd_storage_buffer);
			}
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 1;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			if (s->skin_buffer.is_valid()) {
				u.append_id(s->skin_buffer);
			}
			else {
				u.append_id(default_rd_storage_buffer);
			}
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 2;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			if (s->blend_shape_buffer.is_valid()) {
				u.append_id(s->blend_shape_buffer);
			}
			else {
				u.append_id(default_rd_storage_buffer);
			}
			uniforms.push_back(u);
		}

		s->uniform_set = RD::uniform_set_create(
			uniforms, skeleton_shader_version_shader[0], SKELETON_UNIFORM_SET_SURFACE);
	}

	if (mesh->surface_count == 0) {
		mesh->aabb = new_surface.aabb;
	}
	else {
		mesh->aabb.merge_with(new_surface.aabb);
	}
	mesh->skeleton_aabb_version = 0;

	s->material = new_surface.material;

	mesh->surfaces = (Mesh::Surface**)memrealloc(
		mesh->surfaces, sizeof(Mesh::Surface*) * (mesh->surface_count + 1));
	mesh->surfaces[mesh->surface_count] = s;
	mesh->surface_count++;

	for (MeshInstance* mi : mesh->instances) {
		_mesh_instance_add_surface(mi, mesh, mesh->surface_count - 1);
	}

	mesh->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MESH);

	for (Mesh* E : mesh->shadow_owners) {
		Mesh* shadow_owner = E;
		shadow_owner->shadow_mesh = RID();
		shadow_owner->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MESH);
	}

	mesh->material_cache.clear();
}

void MeshStorage::_mesh_surface_clear(Mesh* p_mesh, int p_surface)
{
	Mesh::Surface& s = *p_mesh->surfaces[p_surface];

	if (s.vertex_buffer.is_valid()) {
		RD::free_rid(
			s.vertex_buffer); // Clears arrays as dependency automatically, including all versions.
	}
	if (s.attribute_buffer.is_valid()) {
		RD::free_rid(s.attribute_buffer);
	}
	if (s.skin_buffer.is_valid()) {
		RD::free_rid(s.skin_buffer);
	}
	if (s.versions) {
		memfree(s.versions); // reallocs, so free with memfree.
	}

	if (s.index_buffer.is_valid()) {
		RD::free_rid(s.index_buffer);
	}

	if (s.lod_count) {
		for (uint32_t j = 0; j < s.lod_count; j++) {
			RD::free_rid(std::get<2>(s.lods[j]));
		}
		memdelete_arr(s.lods);
	}

	if (s.blend_shape_buffer.is_valid()) {
		RD::free_rid(s.blend_shape_buffer);
	}

	memdelete(p_mesh->surfaces[p_surface]);
}

int MeshStorage::mesh_get_blend_shape_count(RID p_mesh)
{
	const Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, -1);
	return mesh->blend_shape_count;
}

void MeshStorage::mesh_set_blend_shape_mode(RID p_mesh, RSE::BlendShapeMode p_mode)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL(mesh);
	ERR_FAIL_INDEX((int)p_mode, 2);

	mesh->blend_shape_mode = p_mode;
}

RSE::BlendShapeMode MeshStorage::mesh_get_blend_shape_mode(RID p_mesh)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, RSE::BLEND_SHAPE_MODE_NORMALIZED);
	return mesh->blend_shape_mode;
}

RID MeshStorage::mesh_surface_get_vertex_buffer_rd_rid(RID p_mesh, int p_surface)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, RID());
	ERR_FAIL_UNSIGNED_INDEX_V((uint32_t)p_surface, mesh->surface_count, RID());
	return mesh->surfaces[p_surface]->vertex_buffer;
}

RID MeshStorage::mesh_surface_get_attribute_buffer_rd_rid(RID p_mesh, int p_surface)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, RID());
	ERR_FAIL_UNSIGNED_INDEX_V((uint32_t)p_surface, mesh->surface_count, RID());
	return mesh->surfaces[p_surface]->attribute_buffer;
}

RID MeshStorage::mesh_surface_get_skin_buffer_rd_rid(RID p_mesh, int p_surface)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, RID());
	ERR_FAIL_UNSIGNED_INDEX_V((uint32_t)p_surface, mesh->surface_count, RID());
	return mesh->surfaces[p_surface]->skin_buffer;
}

RID MeshStorage::mesh_surface_get_index_buffer_rd_rid(RID p_mesh, int p_surface)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, RID());
	ERR_FAIL_UNSIGNED_INDEX_V((uint32_t)p_surface, mesh->surface_count, RID());
	return mesh->surfaces[p_surface]->index_buffer;
}

void MeshStorage::mesh_surface_set_material(RID p_mesh, int p_surface, RID p_material)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL(mesh);
	ERR_FAIL_UNSIGNED_INDEX((uint32_t)p_surface, mesh->surface_count);
	mesh->surfaces[p_surface]->material = p_material;

	mesh->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
	mesh->material_cache.clear();
}

RID MeshStorage::mesh_surface_get_material(RID p_mesh, int p_surface)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, RID());
	ERR_FAIL_UNSIGNED_INDEX_V((uint32_t)p_surface, mesh->surface_count, RID());

	return mesh->surfaces[p_surface]->material;
}

RenderingServerTypes::SurfaceData MeshStorage::mesh_get_surface(RID p_mesh, int p_surface)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, RenderingServerTypes::SurfaceData());
	ERR_FAIL_UNSIGNED_INDEX_V(
		(uint32_t)p_surface, mesh->surface_count, RenderingServerTypes::SurfaceData());

	Mesh::Surface& s = *mesh->surfaces[p_surface];

	RenderingServerTypes::SurfaceData sd;
	sd.format = s.format;
	if (s.vertex_buffer.is_valid()) {
		sd.vertex_data = RD::buffer_get_data(s.vertex_buffer);
		// When using an uncompressed buffer with normals, but without tangents, we have to trim the
		// padding.
		if (!(s.format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) &&
			(s.format & RSE::ARRAY_FORMAT_NORMAL) && !(s.format & RSE::ARRAY_FORMAT_TANGENT)) {
			sd.vertex_data.resize(sd.vertex_data.size() - sizeof(uint16_t) * 2);
		}
	}
	if (s.attribute_buffer.is_valid()) {
		sd.attribute_data = RD::buffer_get_data(s.attribute_buffer);
	}
	if (s.skin_buffer.is_valid()) {
		sd.skin_data = RD::buffer_get_data(s.skin_buffer);
	}
	sd.vertex_count = s.vertex_count;
	sd.index_count = s.index_count;
	sd.primitive = s.primitive;

	if (sd.index_count) {
		sd.index_data = RD::buffer_get_data(s.index_buffer);
	}
	sd.aabb = s.aabb;
	sd.uv_scale = s.uv_scale;
	for (uint32_t i = 0; i < s.lod_count; i++) {
		RenderingServerTypes::SurfaceData::LOD lod;
		lod.first = std::get<0>(s.lods[i]);
		lod.second = RD::buffer_get_data(std::get<2>(s.lods[i]));
		sd.lods.push_back(lod);
	}

	sd.bone_aabbs = s.bone_aabbs;
	sd.mesh_to_skeleton_xform = s.mesh_to_skeleton_xform;

	if (s.blend_shape_buffer.is_valid()) {
		sd.blend_shape_data = RD::buffer_get_data(s.blend_shape_buffer);
	}

	return sd;
}

int MeshStorage::mesh_get_surface_count(RID p_mesh)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, 0);
	return mesh->surface_count;
}

void MeshStorage::mesh_set_custom_aabb(RID p_mesh, const AABB& p_aabb)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL(mesh);
	mesh->custom_aabb = p_aabb;

	mesh->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

AABB MeshStorage::mesh_get_custom_aabb(RID p_mesh)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, AABB());
	return mesh->custom_aabb;
}

AABB MeshStorage::mesh_get_aabb(RID p_mesh, RID p_skeleton)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, AABB());

	if (mesh->custom_aabb != AABB()) {
		return mesh->custom_aabb;
	}

	Skeleton* skeleton = skeleton_owner.get_or_null(p_skeleton);

	// A mesh can be shared by multiple skeletons and we need to avoid using the AABB from a
	// different skeleton.
	if (!skeleton || skeleton->size == 0 ||
		(mesh->skeleton_aabb_version == skeleton->version &&
			mesh->skeleton_aabb_rid == p_skeleton)) {
		return mesh->aabb;
	}

	AABB aabb;

	for (uint32_t i = 0; i < mesh->surface_count; i++) {
		AABB laabb;
		const Mesh::Surface& surface = *mesh->surfaces[i];
		if ((surface.format & RSE::ARRAY_FORMAT_BONES) && surface.bone_aabbs.size()) {
			int bs = surface.bone_aabbs.size();
			const AABB* skbones = surface.bone_aabbs.ptr();

			int sbs = skeleton->size;
			ERR_CONTINUE(bs > sbs);
			const float* baseptr = skeleton->data.ptr();

			bool found_bone_aabb = false;

			if (skeleton->use_2d) {
				for (int j = 0; j < bs; j++) {
					if (skbones[j].size == Vector3(-1, -1, -1)) {
						continue; // bone is unused
					}

					const float* dataptr = baseptr + j * 8;

					Transform3D mtx;

					mtx.basis.rows[0][0] = dataptr[0];
					mtx.basis.rows[0][1] = dataptr[1];
					mtx.origin.x = dataptr[3];

					mtx.basis.rows[1][0] = dataptr[4];
					mtx.basis.rows[1][1] = dataptr[5];
					mtx.origin.y = dataptr[7];

					// Transform bounds to skeleton's space before applying animation data.
					AABB baabb = surface.mesh_to_skeleton_xform.xform(skbones[j]);
					baabb = mtx.xform(baabb);

					if (!found_bone_aabb) {
						laabb = baabb;
						found_bone_aabb = true;
					}
					else {
						laabb.merge_with(baabb);
					}
				}
			}
			else {
				for (int j = 0; j < bs; j++) {
					if (skbones[j].size == Vector3(-1, -1, -1)) {
						continue; // bone is unused
					}

					const float* dataptr = baseptr + j * 12;

					Transform3D mtx;

					mtx.basis.rows[0][0] = dataptr[0];
					mtx.basis.rows[0][1] = dataptr[1];
					mtx.basis.rows[0][2] = dataptr[2];
					mtx.origin.x = dataptr[3];
					mtx.basis.rows[1][0] = dataptr[4];
					mtx.basis.rows[1][1] = dataptr[5];
					mtx.basis.rows[1][2] = dataptr[6];
					mtx.origin.y = dataptr[7];
					mtx.basis.rows[2][0] = dataptr[8];
					mtx.basis.rows[2][1] = dataptr[9];
					mtx.basis.rows[2][2] = dataptr[10];
					mtx.origin.z = dataptr[11];

					// Transform bounds to skeleton's space before applying animation data.
					AABB baabb = surface.mesh_to_skeleton_xform.xform(skbones[j]);
					baabb = mtx.xform(baabb);

					if (!found_bone_aabb) {
						laabb = baabb;
						found_bone_aabb = true;
					}
					else {
						laabb.merge_with(baabb);
					}
				}
			}

			if (found_bone_aabb) {
				// Transform skeleton bounds back to mesh's space if any animated AABB applied.
				laabb = surface.mesh_to_skeleton_xform.affine_inverse().xform(laabb);
			}

			if (laabb.size == Vector3()) {
				laabb = surface.aabb;
			}
		}
		else {
			laabb = surface.aabb;
		}

		if (i == 0) {
			aabb = laabb;
		}
		else {
			aabb.merge_with(laabb);
		}
	}

	mesh->aabb = aabb;

	mesh->skeleton_aabb_version = skeleton->version;
	mesh->skeleton_aabb_rid = p_skeleton;
	return aabb;
}

void MeshStorage::mesh_set_path(RID p_mesh, const String& p_path)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL(mesh);

	mesh->path = p_path;
}

String MeshStorage::mesh_get_path(RID p_mesh)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, String());

	return mesh->path;
}

void MeshStorage::mesh_set_shadow_mesh(RID p_mesh, RID p_shadow_mesh)
{
	ERR_FAIL_COND_MSG(p_mesh == p_shadow_mesh, "Cannot set a mesh as its own shadow mesh.");
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL(mesh);

	Mesh* shadow_mesh = mesh_owner.get_or_null(mesh->shadow_mesh);
	if (shadow_mesh) {
		shadow_mesh->shadow_owners.erase(mesh);
	}
	mesh->shadow_mesh = p_shadow_mesh;

	shadow_mesh = mesh_owner.get_or_null(mesh->shadow_mesh);

	if (shadow_mesh) {
		shadow_mesh->shadow_owners.insert(mesh);
	}

	mesh->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MESH);
}

void MeshStorage::mesh_clear(RID p_mesh)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL(mesh);

	// Clear instance data before mesh data.
	for (MeshInstance* mi : mesh->instances) {
		_mesh_instance_clear(mi);
	}

	for (uint32_t i = 0; i < mesh->surface_count; i++) {
		_mesh_surface_clear(mesh, i);
	}
	if (mesh->surfaces) {
		memfree(mesh->surfaces);
	}

	mesh->surfaces = nullptr;
	mesh->surface_count = 0;
	mesh->material_cache.clear();
	mesh->has_bone_weights = false;
	mesh->aabb = AABB();
	mesh->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MESH);

	for (Mesh* E : mesh->shadow_owners) {
		Mesh* shadow_owner = E;
		shadow_owner->shadow_mesh = RID();
		shadow_owner->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MESH);
	}
}

void MeshStorage::mesh_surface_remove(RID p_mesh, int p_surface)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL(mesh);
	ERR_FAIL_UNSIGNED_INDEX((uint32_t)p_surface, mesh->surface_count);

	// Clear instance data before mesh data.
	for (MeshInstance* mi : mesh->instances) {
		_mesh_instance_remove_surface(mi, p_surface);
	}

	_mesh_surface_clear(mesh, p_surface);

	if ((uint32_t)p_surface < mesh->surface_count - 1) {
		memmove(mesh->surfaces + p_surface, mesh->surfaces + p_surface + 1,
			sizeof(Mesh::Surface*) * (mesh->surface_count - (p_surface + 1)));
	}
	mesh->surfaces = (Mesh::Surface**)memrealloc(
		mesh->surfaces, sizeof(Mesh::Surface*) * (mesh->surface_count - 1));
	--mesh->surface_count;

	mesh->material_cache.clear();

	mesh->skeleton_aabb_version = 0;

	if (mesh->has_bone_weights) {
		mesh->has_bone_weights = false;
		for (uint32_t i = 0; i < mesh->surface_count; i++) {
			if (mesh->surfaces[i]->format & RSE::ARRAY_FORMAT_BONES) {
				mesh->has_bone_weights = true;
				break;
			}
		}
	}

	if (mesh->surface_count == 0) {
		mesh->aabb = AABB();
	}
	else {
		mesh->aabb = mesh->surfaces[0]->aabb;
		for (uint32_t i = 1; i < mesh->surface_count; i++) {
			mesh->aabb.merge_with(mesh->surfaces[i]->aabb);
		}
	}

	mesh->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MESH);

	for (Mesh* E : mesh->shadow_owners) {
		Mesh* shadow_owner = E;
		shadow_owner->shadow_mesh = RID();
		shadow_owner->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MESH);
	}
}

void MeshStorage::mesh_debug_usage(List<RenderingServerTypes::MeshInfo>* r_info)
{
	for (const RID& mesh_rid : mesh_owner.get_owned_list()) {
		Mesh* mesh = mesh_owner.get_or_null(mesh_rid);
		if (!mesh) {
			continue;
		}
		RenderingServerTypes::MeshInfo mesh_info;
		std::get<0>(mesh_info) = mesh_rid;
		std::get<1>(mesh_info) = mesh->path;

		for (uint32_t surface_index = 0; surface_index < mesh->surface_count; surface_index++) {
			MeshStorage::Mesh::Surface* surface = mesh->surfaces[surface_index];

			std::get<2>(mesh_info) += surface->vertex_buffer_size;
			std::get<3>(mesh_info) += surface->attribute_buffer_size;
			std::get<4>(mesh_info) += surface->skin_buffer_size;
			std::get<5>(mesh_info) += surface->index_buffer_size;
			std::get<6>(mesh_info) += surface->blend_shape_buffer_size;
			std::get<8>(mesh_info) += surface->vertex_count;

			for (uint32_t lod_index = 0; lod_index < surface->lod_count; lod_index++) {
				std::get<7>(mesh_info) += std::get<3>(surface->lods[lod_index]);
			}
		}

		r_info->push_back(mesh_info);
	}
}

bool MeshStorage::mesh_needs_instance(RID p_mesh, bool p_has_skeleton)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, false);

	return mesh->blend_shape_count > 0 || (mesh->has_bone_weights && p_has_skeleton);
}

Dependency* MeshStorage::mesh_get_dependency(RID p_mesh)
{
	Mesh* mesh = mesh_owner.get_or_null(p_mesh);
	ERR_FAIL_NULL_V(mesh, nullptr);

	return &mesh->dependency;
}

RID MeshStorage::mesh_instance_create(RID p_base)
{
	Mesh* mesh = mesh_owner.get_or_null(p_base);
	ERR_FAIL_NULL_V(mesh, RID());

	RID rid = mesh_instance_owner.make_rid();
	MeshInstance* mi = mesh_instance_owner.get_or_null(rid);

	mi->mesh = mesh;

	for (uint32_t i = 0; i < mesh->surface_count; i++) {
		_mesh_instance_add_surface(mi, mesh, i);
	}

	mi->I = mesh->instances.push_back(mi);

	mi->dirty = true;

	return rid;
}

void MeshStorage::mesh_instance_free(RID p_rid)
{
	MeshInstance* mi = mesh_instance_owner.get_or_null(p_rid);
	_mesh_instance_clear(mi);
	mi->mesh->instances.erase(mi->I);
	mi->I = nullptr;

	mesh_instance_owner.free(p_rid);
}

void MeshStorage::mesh_instance_set_skeleton(RID p_mesh_instance, RID p_skeleton)
{
	MeshInstance* mi = mesh_instance_owner.get_or_null(p_mesh_instance);
	if (mi->skeleton == p_skeleton) {
		return;
	}
	mi->skeleton = p_skeleton;
	mi->skeleton_version = 0;
	mi->dirty = true;
}

void MeshStorage::mesh_instance_set_blend_shape_weight(
	RID p_mesh_instance, int p_shape, float p_weight)
{
	MeshInstance* mi = mesh_instance_owner.get_or_null(p_mesh_instance);
	ERR_FAIL_NULL(mi);
	ERR_FAIL_INDEX(p_shape, (int)mi->blend_weights.size());
	mi->blend_weights[p_shape] = p_weight;
	mi->weights_dirty = true;
	// will be eventually updated
}

void MeshStorage::_mesh_instance_clear(MeshInstance* mi)
{
	while (mi->surfaces.size()) {
		_mesh_instance_remove_surface(mi, mi->surfaces.size() - 1);
	}
	mi->dirty = false;
}

void MeshStorage::_mesh_instance_add_surface(MeshInstance* mi, Mesh* mesh, uint32_t p_surface)
{
	if (mesh->blend_shape_count > 0 && mi->blend_weights_buffer.is_null()) {
		mi->blend_weights.resize(mesh->blend_shape_count);
		for (float& weight : mi->blend_weights) {
			weight = 0;
		}
		mi->blend_weights_buffer =
			RD::storage_buffer_create(sizeof(float) * mi->blend_weights.size(),
				mi->blend_weights.span().reinterpret<uint8_t>());
		mi->weights_dirty = true;
	}

	MeshInstance::Surface s;
	if ((mesh->blend_shape_count > 0 ||
			(mesh->surfaces[p_surface]->format & RSE::ARRAY_FORMAT_BONES)) &&
		mesh->surfaces[p_surface]->vertex_buffer_size > 0) {
		_mesh_instance_add_surface_buffer(mi, mesh, &s, p_surface, 0);
	}

	mi->surfaces.push_back(s);
	mi->dirty = true;
}

void MeshStorage::_mesh_instance_add_surface_buffer(MeshInstance* mi, Mesh* mesh,
	MeshInstance::Surface* s, uint32_t p_surface, uint32_t p_buffer_index)
{
	s->vertex_buffer[p_buffer_index] =
		RD::vertex_buffer_create(mesh->surfaces[p_surface]->vertex_buffer_size,
			Vector<uint8_t>(), RD::BUFFER_CREATION_AS_STORAGE_BIT);

	Vector<RD::Uniform> uniforms;
	{
		RD::Uniform u;
		u.binding = 1;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		u.append_id(s->vertex_buffer[p_buffer_index]);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 2;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		if (mi->blend_weights_buffer.is_valid()) {
			u.append_id(mi->blend_weights_buffer);
		}
		else {
			u.append_id(default_rd_storage_buffer);
		}
		uniforms.push_back(u);
	}
	s->uniform_set[p_buffer_index] = RD::uniform_set_create(
		uniforms, skeleton_shader_version_shader[0], SKELETON_UNIFORM_SET_INSTANCE);
}

void MeshStorage::_mesh_instance_remove_surface(MeshInstance* mi, int p_surface)
{
	MeshInstance::Surface& surface = mi->surfaces[p_surface];

	if (surface.versions) {
		for (uint32_t j = 0; j < surface.version_count; j++) {
			RD::free_rid(surface.versions[j].vertex_array);
		}
		memfree(surface.versions);
	}
	for (uint32_t i = 0; i < 2; i++) {
		if (surface.vertex_buffer[i].is_valid()) {
			RD::free_rid(surface.vertex_buffer[i]);
		}
	}

	mi->surfaces.remove_at(p_surface);

	if (mi->surfaces.is_empty()) {
		if (mi->blend_weights_buffer.is_valid()) {
			RD::free_rid(mi->blend_weights_buffer);
			mi->blend_weights_buffer = RID();
		}

		mi->blend_weights.clear();
		mi->weights_dirty = false;
		mi->skeleton_version = 0;
	}
	mi->dirty = true;
}

void MeshStorage::mesh_instance_check_for_update(RID p_mesh_instance)
{
	MeshInstance* mi = mesh_instance_owner.get_or_null(p_mesh_instance);

	bool needs_update = mi->dirty;

	if (mi->weights_dirty && !mi->weight_update_list.in_list()) {
		dirty_mesh_instance_weights.add(&mi->weight_update_list);
		needs_update = true;
	}

	if (mi->array_update_list.in_list()) {
		return;
	}

	if (!needs_update && mi->skeleton.is_valid()) {
		Skeleton* sk = skeleton_owner.get_or_null(mi->skeleton);
		if (sk && sk->version != mi->skeleton_version) {
			needs_update = true;
		}
	}

	if (needs_update) {
		dirty_mesh_instance_arrays.add(&mi->array_update_list);
	}
}

void MeshStorage::mesh_instance_set_canvas_item_transform(
	RID p_mesh_instance, const Transform2D& p_transform)
{
	MeshInstance* mi = mesh_instance_owner.get_or_null(p_mesh_instance);
	mi->canvas_item_transform_2d = p_transform;
}

RD::VertexFormatID MeshStorage::_mesh_surface_generate_vertex_format(uint64_t p_surface_format,
	uint64_t p_input_mask, bool p_instanced_surface, bool p_input_motion_vectors,
	bool p_point_size_emulated, uint32_t& r_position_stride)
{
	Vector<RDC::VertexAttribute> attributes;
	uint32_t normal_tangent_stride = 0;
	uint32_t attribute_stride = 0;
	uint32_t skin_stride = 0;

	r_position_stride = 0;

	for (int i = 0; i < RSE::ARRAY_INDEX; i++) {
		RDC::VertexAttribute vd;
		vd.location = i;

		if (!(p_surface_format & (1ULL << i))) {
			vd.stride = 0;
			switch (i) {
			case RSE::ARRAY_VERTEX:
			case RSE::ARRAY_NORMAL:
				vd.format = RDC::DATA_FORMAT_R32G32B32_SFLOAT;
				break;
			case RSE::ARRAY_TEX_UV:
			case RSE::ARRAY_TEX_UV2:
				vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
				break;
			case RSE::ARRAY_BONES:
				vd.format = RDC::DATA_FORMAT_R32G32B32A32_UINT;
				break;
			case RSE::ARRAY_TANGENT:
			case RSE::ARRAY_COLOR:
			case RSE::ARRAY_CUSTOM0:
			case RSE::ARRAY_CUSTOM1:
			case RSE::ARRAY_CUSTOM2:
			case RSE::ARRAY_CUSTOM3:
			case RSE::ARRAY_WEIGHTS:
				vd.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
				break;
			default:
				DEV_ASSERT(false && "Unknown vertex format element.");
				break;
			}
		}
		else {
			// Mark that it needs a stride set (default uses 0).
			vd.stride = 1;

			switch (i) {
			case RSE::ARRAY_VERTEX: {
				vd.offset = r_position_stride;

				if (p_surface_format & RSE::ARRAY_FLAG_USE_2D_VERTICES) {
					vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
					r_position_stride = sizeof(float) * 2;
				}
				else {
					if (!p_instanced_surface &&
						(p_surface_format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES)) {
						vd.format = RDC::DATA_FORMAT_R16G16B16A16_UNORM;
						r_position_stride = sizeof(uint16_t) * 4;
					}
					else {
						vd.format = RDC::DATA_FORMAT_R32G32B32_SFLOAT;
						r_position_stride = sizeof(float) * 3;
					}
				}

			} break;
			case RSE::ARRAY_NORMAL: {
				vd.offset = 0;

				if (!p_instanced_surface &&
					(p_surface_format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES)) {
					vd.format = RDC::DATA_FORMAT_R16G16_UNORM;
					normal_tangent_stride += sizeof(uint16_t) * 2;
				}
				else {
					vd.format = RDC::DATA_FORMAT_R16G16B16A16_UNORM;
					// A small trick here: if we are uncompressed and we have normals, but no
					// tangents. We need the shader to think there are 4 components to
					// "axis_tangent_attrib". So we give a size of 4, but a stride based on only
					// having 2 elements.
					if (!(p_surface_format & RSE::ARRAY_FORMAT_TANGENT)) {
						normal_tangent_stride += sizeof(uint16_t) * 2;
					}
					else {
						normal_tangent_stride += sizeof(uint16_t) * 4;
					}
				}
			} break;
			case RSE::ARRAY_TANGENT: {
				vd.stride = 0;
				vd.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
			} break;
			case RSE::ARRAY_COLOR: {
				vd.offset = attribute_stride;

				vd.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
				attribute_stride += sizeof(int8_t) * 4;
			} break;
			case RSE::ARRAY_TEX_UV: {
				vd.offset = attribute_stride;
				if (p_surface_format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) {
					vd.format = RDC::DATA_FORMAT_R16G16_UNORM;
					attribute_stride += sizeof(uint16_t) * 2;
				}
				else {
					vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
					attribute_stride += sizeof(float) * 2;
				}

			} break;
			case RSE::ARRAY_TEX_UV2: {
				vd.offset = attribute_stride;
				if (p_surface_format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) {
					vd.format = RDC::DATA_FORMAT_R16G16_UNORM;
					attribute_stride += sizeof(uint16_t) * 2;
				}
				else {
					vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
					attribute_stride += sizeof(float) * 2;
				}
			} break;
			case RSE::ARRAY_CUSTOM0:
			case RSE::ARRAY_CUSTOM1:
			case RSE::ARRAY_CUSTOM2:
			case RSE::ARRAY_CUSTOM3: {
				vd.offset = attribute_stride;

				int idx = i - RSE::ARRAY_CUSTOM0;
				const uint32_t fmt_shift[RSE::ARRAY_CUSTOM_COUNT] = {
					RSE::ARRAY_FORMAT_CUSTOM0_SHIFT, RSE::ARRAY_FORMAT_CUSTOM1_SHIFT,
					RSE::ARRAY_FORMAT_CUSTOM2_SHIFT, RSE::ARRAY_FORMAT_CUSTOM3_SHIFT};
				uint32_t fmt = (p_surface_format >> fmt_shift[idx]) & RSE::ARRAY_FORMAT_CUSTOM_MASK;
				const uint32_t fmtsize[RSE::ARRAY_CUSTOM_MAX] = {4, 4, 4, 8, 4, 8, 12, 16};
				const RDC::DataFormat fmtrd[RSE::ARRAY_CUSTOM_MAX] = {RDC::DATA_FORMAT_R8G8B8A8_UNORM,
					RDC::DATA_FORMAT_R8G8B8A8_SNORM, RDC::DATA_FORMAT_R16G16_SFLOAT,
					RDC::DATA_FORMAT_R16G16B16A16_SFLOAT, RDC::DATA_FORMAT_R32_SFLOAT,
					RDC::DATA_FORMAT_R32G32_SFLOAT, RDC::DATA_FORMAT_R32G32B32_SFLOAT,
					RDC::DATA_FORMAT_R32G32B32A32_SFLOAT};
				vd.format = fmtrd[fmt];
				attribute_stride += fmtsize[fmt];
			} break;
			case RSE::ARRAY_BONES: {
				vd.offset = skin_stride;

				vd.format = RDC::DATA_FORMAT_R16G16B16A16_UINT;
				skin_stride += sizeof(int16_t) * 4;
			} break;
			case RSE::ARRAY_WEIGHTS: {
				vd.offset = skin_stride;

				vd.format = RDC::DATA_FORMAT_R16G16B16A16_UNORM;
				skin_stride += sizeof(int16_t) * 4;
			} break;
			}

			if (p_point_size_emulated) {
				vd.frequency = RDC::VERTEX_FREQUENCY_INSTANCE;
			}
		}

		if (!(p_input_mask & (1ULL << i))) {
			continue; // Shader does not need this, skip it (but computing stride was important
					  // anyway)
		}

		attributes.push_back(vd);

		if (p_input_motion_vectors) {
			// Since the previous vertex, normal and tangent can't be part of the vertex format but
			// they are required when motion vectors are enabled, we opt to push a copy of the
			// vertex attribute with a different location.
			switch (i) {
			case RSE::ARRAY_VERTEX: {
				vd.location = ATTRIBUTE_LOCATION_PREV_VERTEX;
			} break;
			case RSE::ARRAY_NORMAL: {
				vd.location = ATTRIBUTE_LOCATION_PREV_NORMAL;
			} break;
			case RSE::ARRAY_TANGENT: {
				vd.location = ATTRIBUTE_LOCATION_PREV_TANGENT;
			} break;
			}

			if (int(vd.location) != i) {
				attributes.push_back(vd);
			}
		}
	}

	// Update final stride.
	for (int i = 0; i < attributes.size(); i++) {
		if (attributes[i].stride == 0) {
			// Default location.
			continue;
		}

		int loc = attributes[i].location;
		if (loc == RSE::ARRAY_VERTEX || loc == ATTRIBUTE_LOCATION_PREV_VERTEX) {
			attributes.write[i].stride = r_position_stride;
		}
		else if ((loc < RSE::ARRAY_COLOR) || ((loc >= ATTRIBUTE_LOCATION_PREV_NORMAL) &&
												   (loc <= ATTRIBUTE_LOCATION_PREV_TANGENT))) {
			attributes.write[i].stride = normal_tangent_stride;
		}
		else if (loc < RSE::ARRAY_BONES) {
			attributes.write[i].stride = attribute_stride;
		}
		else {
			attributes.write[i].stride = skin_stride;
		}
	}

	return RD::vertex_format_create(attributes);
}

void MeshStorage::_mesh_surface_generate_version_for_input_mask(Mesh::Surface::Version& v,
	Mesh::Surface* s, uint64_t p_input_mask, bool p_input_motion_vectors,
	bool p_point_size_emulated, MeshInstance::Surface* mis, uint32_t p_current_buffer,
	uint32_t p_previous_buffer)
{
	uint32_t position_stride = 0;
	v.vertex_format = _mesh_surface_generate_vertex_format(s->format, p_input_mask, mis != nullptr,
		p_input_motion_vectors, p_point_size_emulated, position_stride);

	Vector<RID> buffers;
	Vector<uint64_t> offsets;
	RID buffer;
	uint64_t offset = 0;
	for (int i = 0; i < RSE::ARRAY_INDEX; i++) {
		offset = 0;

		if (!(s->format & (1ULL << i))) {
			// Not supplied by surface, use default buffers.
			buffer = mesh_default_rd_buffers[i];
		}
		else {
			// Supplied by surface, use buffer.
			switch (i) {
			case RSE::ARRAY_VERTEX:
			case RSE::ARRAY_NORMAL:
				offset = i == RSE::ARRAY_NORMAL ? position_stride * s->vertex_count : 0;
				buffer = mis != nullptr ? mis->vertex_buffer[p_current_buffer] : s->vertex_buffer;
				break;
			case RSE::ARRAY_TANGENT:
				buffer = mesh_default_rd_buffers[i];
				break;
			case RSE::ARRAY_COLOR:
			case RSE::ARRAY_TEX_UV:
			case RSE::ARRAY_TEX_UV2:
			case RSE::ARRAY_CUSTOM0:
			case RSE::ARRAY_CUSTOM1:
			case RSE::ARRAY_CUSTOM2:
			case RSE::ARRAY_CUSTOM3:
				buffer = s->attribute_buffer;
				break;
			case RSE::ARRAY_BONES:
			case RSE::ARRAY_WEIGHTS:
				buffer = s->skin_buffer;
				break;
			}
		}

		if (!(p_input_mask & (1ULL << i))) {
			continue; // Shader does not need this, skip it (but computing stride was important
					  // anyway)
		}

		buffers.push_back(buffer);
		offsets.push_back(offset);

		if (p_input_motion_vectors) {
			// Push the buffer for motion vector inputs.
			if (i == RSE::ARRAY_VERTEX || i == RSE::ARRAY_NORMAL || i == RSE::ARRAY_TANGENT) {
				if (mis && buffer != mesh_default_rd_buffers[i]) {
					buffers.push_back(mis->vertex_buffer[p_previous_buffer]);
				}
				else {
					buffers.push_back(buffer);
				}

				offsets.push_back(offset);
			}
		}
	}

	v.input_mask = p_input_mask;
	v.current_buffer = p_current_buffer;
	v.previous_buffer = p_previous_buffer;
	v.input_motion_vectors = p_input_motion_vectors;
	v.point_size_emulated = p_point_size_emulated;
	v.vertex_array = RD::vertex_array_create(
		p_point_size_emulated ? 0 : s->vertex_count, v.vertex_format, buffers, offsets);
}

RID MeshStorage::_multimesh_allocate() { return multimesh_owner.allocate_rid(); }

void MeshStorage::_multimesh_initialize(RID p_rid)
{
	multimesh_owner.initialize_rid(p_rid, MultiMesh());
}

void MeshStorage::_multimesh_free(RID p_rid)
{
	// Remove from interpolator.
	interpolation_data_notify_free_multimesh(RendererMeshStorage::_interpolation_data, p_rid);
	_update_dirty_multimeshes();
	_multimesh_allocate_data(p_rid, 0, RSE::MULTIMESH_TRANSFORM_2D);
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_rid);
	multimesh->dependency.deleted_notify(p_rid);
	multimesh_owner.free(p_rid);
}

void MeshStorage::_multimesh_allocate_data(RID p_multimesh, int p_instances,
	RSE::MultimeshTransformFormat p_transform_format, bool p_use_colors, bool p_use_custom_data,
	bool p_use_indirect)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL(multimesh);

	if (multimesh->instances == p_instances && multimesh->xform_format == p_transform_format &&
		multimesh->uses_colors == p_use_colors &&
		multimesh->uses_custom_data == p_use_custom_data) {
		return;
	}

	if (multimesh->buffer.is_valid()) {
		RD::free_rid(multimesh->buffer);
		multimesh->buffer = RID();
		multimesh->uniform_set_2d = RID(); // cleared by dependency
		multimesh->uniform_set_3d = RID(); // cleared by dependency
	}

	if (multimesh->data_cache_dirty_regions) {
		memdelete_arr(multimesh->data_cache_dirty_regions);
		multimesh->data_cache_dirty_regions = nullptr;
		multimesh->data_cache_dirty_region_count = 0;
	}

	if (multimesh->previous_data_cache_dirty_regions) {
		memdelete_arr(multimesh->previous_data_cache_dirty_regions);
		multimesh->previous_data_cache_dirty_regions = nullptr;
		multimesh->previous_data_cache_dirty_region_count = 0;
	}

	multimesh->instances = p_instances;
	multimesh->xform_format = p_transform_format;
	multimesh->uses_colors = p_use_colors;
	multimesh->color_offset_cache = p_transform_format == RSE::MULTIMESH_TRANSFORM_2D ? 8 : 12;
	multimesh->uses_custom_data = p_use_custom_data;
	multimesh->custom_data_offset_cache = multimesh->color_offset_cache + (p_use_colors ? 4 : 0);
	multimesh->stride_cache = multimesh->custom_data_offset_cache + (p_use_custom_data ? 4 : 0);
	multimesh->buffer_set = false;

	multimesh->indirect = p_use_indirect;
	multimesh->command_buffer = RID();

	// print_line("allocate, elements: " + itos(p_instances) + " 2D: " + itos(p_transform_format ==
	// RSE::MULTIMESH_TRANSFORM_2D) + " colors " + itos(multimesh->uses_colors) + " data " +
	// itos(multimesh->uses_custom_data) + " stride " + itos(multimesh->stride_cache) + " total size
	// " + itos(multimesh->stride_cache * multimesh->instances));
	multimesh->data_cache = Vector<float>();
	multimesh->aabb = AABB();
	multimesh->aabb_dirty = false;
	multimesh->visible_instances = MIN(multimesh->visible_instances, multimesh->instances);
	multimesh->motion_vectors_current_offset = 0;
	multimesh->motion_vectors_previous_offset = 0;
	multimesh->motion_vectors_last_change = -1;
	multimesh->motion_vectors_enabled = false;

	if (multimesh->instances) {
		uint32_t buffer_size = multimesh->instances * multimesh->stride_cache * sizeof(float);
		LocalVector<uint8_t> zeros;
		zeros.resize_initialized(buffer_size);
		multimesh->buffer = RD::storage_buffer_create(buffer_size, zeros.span());
	}

	multimesh->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MULTIMESH);
}

void MeshStorage::_multimesh_get_motion_vectors_offsets(
	RID p_multimesh, uint32_t& r_current_offset, uint32_t& r_prev_offset)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL(multimesh);
	r_current_offset = multimesh->motion_vectors_current_offset;
	if (!_multimesh_uses_motion_vectors(multimesh)) {
		multimesh->motion_vectors_previous_offset = multimesh->motion_vectors_current_offset;
	}
	r_prev_offset = multimesh->motion_vectors_previous_offset;
}

bool MeshStorage::_multimesh_uses_motion_vectors_offsets(RID p_multimesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, false);
	return _multimesh_uses_motion_vectors(multimesh);
}

int MeshStorage::_multimesh_get_instance_count(RID p_multimesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, 0);
	return multimesh->instances;
}

void MeshStorage::_multimesh_set_mesh(RID p_multimesh, RID p_mesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL(multimesh);
	if (multimesh->mesh == p_mesh) {
		return;
	}
	multimesh->mesh = p_mesh;

	if (multimesh->indirect) {
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(mesh);
		if (mesh->surface_count > 0) {
			if (multimesh->command_buffer.is_valid()) {
				RD::free_rid(multimesh->command_buffer);
			}

			Vector<uint8_t> newVector;
			newVector.resize_initialized(
				sizeof(uint32_t) * INDIRECT_MULTIMESH_COMMAND_STRIDE * mesh->surface_count);

			for (uint32_t i = 0; i < mesh->surface_count; i++) {
				uint32_t count = mesh_surface_get_vertices_drawn_count(mesh->surfaces[i]);
				newVector.set(i * sizeof(uint32_t) * INDIRECT_MULTIMESH_COMMAND_STRIDE,
					static_cast<uint8_t>(count));
				newVector.set(i * sizeof(uint32_t) * INDIRECT_MULTIMESH_COMMAND_STRIDE + 1,
					static_cast<uint8_t>(count >> 8));
				newVector.set(i * sizeof(uint32_t) * INDIRECT_MULTIMESH_COMMAND_STRIDE + 2,
					static_cast<uint8_t>(count >> 16));
				newVector.set(i * sizeof(uint32_t) * INDIRECT_MULTIMESH_COMMAND_STRIDE + 3,
					static_cast<uint8_t>(count >> 24));
			}

			RID newBuffer = RD::storage_buffer_create(
				sizeof(uint32_t) * INDIRECT_MULTIMESH_COMMAND_STRIDE * mesh->surface_count,
				newVector, RD::STORAGE_BUFFER_USAGE_DISPATCH_INDIRECT);
			multimesh->command_buffer = newBuffer;
		}
	}

	if (multimesh->instances == 0) {
		return;
	}

	if (multimesh->data_cache.size()) {
		// we have a data cache, just mark it dirt
		_multimesh_mark_all_dirty(multimesh, false, true);
	}
	else if (multimesh->instances) {
		// need to re-create AABB unfortunately, calling this has a penalty
		if (multimesh->buffer_set) {
			Vector<uint8_t> buffer = RD::buffer_get_data(multimesh->buffer);
			const uint8_t* r = buffer.ptr() + multimesh->motion_vectors_current_offset *
												  multimesh->stride_cache * sizeof(float);
			const float* data = reinterpret_cast<const float*>(r);
			_multimesh_re_create_aabb(multimesh, data, multimesh->instances);
		}
	}

	multimesh->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MESH);
}

#define MULTIMESH_DIRTY_REGION_SIZE 512

void MeshStorage::_multimesh_make_local(MultiMesh* multimesh)
{
	if (multimesh->data_cache.size() > 0) {
		return; // already local
	}

	// this means that the user wants to load/save individual elements,
	// for this, the data must reside on CPU, so just copy it there.
	uint32_t buffer_size = multimesh->instances * multimesh->stride_cache;
	if (multimesh->motion_vectors_enabled) {
		buffer_size *= 2;
	}
	multimesh->data_cache.resize(buffer_size);
	{
		float* w = multimesh->data_cache.ptrw();

		if (multimesh->buffer_set) {
			Vector<uint8_t> buffer = RD::buffer_get_data(multimesh->buffer);
			{
				const uint8_t* r = buffer.ptr();
				memcpy(w, r, buffer.size());
			}
		}
		else {
			memset(w, 0, buffer_size * sizeof(float));
		}
	}
	uint32_t data_cache_dirty_region_count =
		Math::division_round_up(multimesh->instances, MULTIMESH_DIRTY_REGION_SIZE);
	multimesh->data_cache_dirty_regions = memnew_arr(bool, data_cache_dirty_region_count);
	memset(multimesh->data_cache_dirty_regions, 0, data_cache_dirty_region_count * sizeof(bool));
	multimesh->data_cache_dirty_region_count = 0;

	multimesh->previous_data_cache_dirty_regions = memnew_arr(bool, data_cache_dirty_region_count);
	memset(multimesh->previous_data_cache_dirty_regions, 0,
		data_cache_dirty_region_count * sizeof(bool));
	multimesh->previous_data_cache_dirty_region_count = 0;
}

void MeshStorage::_multimesh_update_motion_vectors_data_cache(MultiMesh* multimesh)
{
	ERR_FAIL_COND(multimesh->data_cache.is_empty());

	if (!multimesh->motion_vectors_enabled) {
		return;
	}

	uint32_t frame = RendererCompositor::get_frame_number();
	if (multimesh->motion_vectors_last_change != frame) {
		multimesh->motion_vectors_previous_offset = multimesh->motion_vectors_current_offset;
		multimesh->motion_vectors_current_offset =
			multimesh->instances - multimesh->motion_vectors_current_offset;
		multimesh->motion_vectors_last_change = frame;

		if (multimesh->previous_data_cache_dirty_region_count > 0) {
			uint8_t* data = (uint8_t*)multimesh->data_cache.ptrw();
			uint32_t current_ofs =
				multimesh->motion_vectors_current_offset * multimesh->stride_cache * sizeof(float);
			uint32_t previous_ofs =
				multimesh->motion_vectors_previous_offset * multimesh->stride_cache * sizeof(float);
			uint32_t visible_instances = multimesh->visible_instances >= 0
											 ? multimesh->visible_instances
											 : multimesh->instances;
			uint32_t visible_region_count = visible_instances == 0
												? 0
												: Math::division_round_up(visible_instances,
													  (uint32_t)MULTIMESH_DIRTY_REGION_SIZE);
			uint32_t region_size =
				multimesh->stride_cache * MULTIMESH_DIRTY_REGION_SIZE * sizeof(float);
			uint32_t size =
				multimesh->stride_cache * (uint32_t)multimesh->instances * (uint32_t)sizeof(float);
			for (uint32_t i = 0; i < visible_region_count; i++) {
				if (multimesh->previous_data_cache_dirty_regions[i]) {
					uint32_t offset = i * region_size;
					memcpy(data + current_ofs + offset, data + previous_ofs + offset,
						MIN(region_size, size - offset));
				}
			}
		}
	}
}

bool MeshStorage::_multimesh_uses_motion_vectors(MultiMesh* multimesh)
{
	return (RendererCompositor::get_frame_number() - multimesh->motion_vectors_last_change) < 2;
}

void MeshStorage::_multimesh_mark_dirty(MultiMesh* multimesh, int p_index, bool p_aabb)
{
	uint32_t region_index = p_index / MULTIMESH_DIRTY_REGION_SIZE;
#ifdef DEBUG_ENABLED
	uint32_t data_cache_dirty_region_count =
		Math::division_round_up(multimesh->instances, MULTIMESH_DIRTY_REGION_SIZE);
	ERR_FAIL_UNSIGNED_INDEX(region_index, data_cache_dirty_region_count); // bug
#endif
	if (!multimesh->data_cache_dirty_regions[region_index]) {
		multimesh->data_cache_dirty_regions[region_index] = true;
		multimesh->data_cache_dirty_region_count++;
	}

	if (p_aabb) {
		multimesh->aabb_dirty = true;
	}

	if (!multimesh->dirty) {
		multimesh->dirty_list = multimesh_dirty_list;
		multimesh_dirty_list = multimesh;
		multimesh->dirty = true;
	}
}

void MeshStorage::_multimesh_mark_all_dirty(MultiMesh* multimesh, bool p_data, bool p_aabb)
{
	if (p_data) {
		uint32_t data_cache_dirty_region_count =
			Math::division_round_up(multimesh->instances, MULTIMESH_DIRTY_REGION_SIZE);

		for (uint32_t i = 0; i < data_cache_dirty_region_count; i++) {
			if (!multimesh->data_cache_dirty_regions[i]) {
				multimesh->data_cache_dirty_regions[i] = true;
				multimesh->data_cache_dirty_region_count++;
			}
		}
	}

	if (p_aabb) {
		multimesh->aabb_dirty = true;
	}

	if (!multimesh->dirty) {
		multimesh->dirty_list = multimesh_dirty_list;
		multimesh_dirty_list = multimesh;
		multimesh->dirty = true;
	}
}

void MeshStorage::_multimesh_re_create_aabb(
	MultiMesh* multimesh, const float* p_data, int p_instances)
{
	ERR_FAIL_COND(multimesh->mesh.is_null());
	if (multimesh->custom_aabb != AABB()) {
		return;
	}
	AABB aabb;
	AABB mesh_aabb = mesh_get_aabb(multimesh->mesh);
	for (int i = 0; i < p_instances; i++) {
		const float* data = p_data + multimesh->stride_cache * i;
		Transform3D t;

		if (multimesh->xform_format == RSE::MULTIMESH_TRANSFORM_3D) {
			t.basis.rows[0][0] = data[0];
			t.basis.rows[0][1] = data[1];
			t.basis.rows[0][2] = data[2];
			t.origin.x = data[3];
			t.basis.rows[1][0] = data[4];
			t.basis.rows[1][1] = data[5];
			t.basis.rows[1][2] = data[6];
			t.origin.y = data[7];
			t.basis.rows[2][0] = data[8];
			t.basis.rows[2][1] = data[9];
			t.basis.rows[2][2] = data[10];
			t.origin.z = data[11];

		}
		else {
			t.basis.rows[0][0] = data[0];
			t.basis.rows[0][1] = data[1];
			t.origin.x = data[3];

			t.basis.rows[1][0] = data[4];
			t.basis.rows[1][1] = data[5];
			t.origin.y = data[7];
		}

		if (i == 0) {
			aabb = t.xform(mesh_aabb);
		}
		else {
			aabb.merge_with(t.xform(mesh_aabb));
		}
	}

	multimesh->aabb = aabb;
}

void MeshStorage::_multimesh_instance_set_transform(
	RID p_multimesh, int p_index, const Transform3D& p_transform)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL(multimesh);
	ERR_FAIL_INDEX(p_index, multimesh->instances);
	ERR_FAIL_COND(multimesh->xform_format != RSE::MULTIMESH_TRANSFORM_3D);

	_multimesh_make_local(multimesh);

	bool uses_motion_vectors = (Renderer::viewport->get_num_viewports_with_motion_vectors() > 0) ||
							   (RendererCompositorStorage::get_num_compositor_effects_with_motion_vectors() > 0);

	_multimesh_update_motion_vectors_data_cache(multimesh);

	{
		float* w = multimesh->data_cache.ptrw();

		float* dataptr =
			w + (multimesh->motion_vectors_current_offset + p_index) * multimesh->stride_cache;

		dataptr[0] = p_transform.basis.rows[0][0];
		dataptr[1] = p_transform.basis.rows[0][1];
		dataptr[2] = p_transform.basis.rows[0][2];
		dataptr[3] = p_transform.origin.x;
		dataptr[4] = p_transform.basis.rows[1][0];
		dataptr[5] = p_transform.basis.rows[1][1];
		dataptr[6] = p_transform.basis.rows[1][2];
		dataptr[7] = p_transform.origin.y;
		dataptr[8] = p_transform.basis.rows[2][0];
		dataptr[9] = p_transform.basis.rows[2][1];
		dataptr[10] = p_transform.basis.rows[2][2];
		dataptr[11] = p_transform.origin.z;
	}

	_multimesh_mark_dirty(multimesh, p_index, true);
}

void MeshStorage::_multimesh_instance_set_transform_2d(
	RID p_multimesh, int p_index, const Transform2D& p_transform)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL(multimesh);
	ERR_FAIL_INDEX(p_index, multimesh->instances);
	ERR_FAIL_COND(multimesh->xform_format != RSE::MULTIMESH_TRANSFORM_2D);

	_multimesh_make_local(multimesh);
	_multimesh_update_motion_vectors_data_cache(multimesh);

	{
		float* w = multimesh->data_cache.ptrw();

		float* dataptr =
			w + (multimesh->motion_vectors_current_offset + p_index) * multimesh->stride_cache;

		dataptr[0] = p_transform.columns[0][0];
		dataptr[1] = p_transform.columns[1][0];
		dataptr[2] = 0;
		dataptr[3] = p_transform.columns[2][0];
		dataptr[4] = p_transform.columns[0][1];
		dataptr[5] = p_transform.columns[1][1];
		dataptr[6] = 0;
		dataptr[7] = p_transform.columns[2][1];
	}

	_multimesh_mark_dirty(multimesh, p_index, true);
}

void MeshStorage::_multimesh_instance_set_color(RID p_multimesh, int p_index, const Color& p_color)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL(multimesh);
	ERR_FAIL_INDEX(p_index, multimesh->instances);
	ERR_FAIL_COND(!multimesh->uses_colors);

	_multimesh_make_local(multimesh);
	_multimesh_update_motion_vectors_data_cache(multimesh);

	{
		float* w = multimesh->data_cache.ptrw();

		float* dataptr =
			w + (multimesh->motion_vectors_current_offset + p_index) * multimesh->stride_cache +
			multimesh->color_offset_cache;

		dataptr[0] = p_color.r;
		dataptr[1] = p_color.g;
		dataptr[2] = p_color.b;
		dataptr[3] = p_color.a;
	}

	_multimesh_mark_dirty(multimesh, p_index, false);
}

void MeshStorage::_multimesh_instance_set_custom_data(
	RID p_multimesh, int p_index, const Color& p_color)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL(multimesh);
	ERR_FAIL_INDEX(p_index, multimesh->instances);
	ERR_FAIL_COND(!multimesh->uses_custom_data);

	_multimesh_make_local(multimesh);
	_multimesh_update_motion_vectors_data_cache(multimesh);

	{
		float* w = multimesh->data_cache.ptrw();

		float* dataptr =
			w + (multimesh->motion_vectors_current_offset + p_index) * multimesh->stride_cache +
			multimesh->custom_data_offset_cache;

		dataptr[0] = p_color.r;
		dataptr[1] = p_color.g;
		dataptr[2] = p_color.b;
		dataptr[3] = p_color.a;
	}

	_multimesh_mark_dirty(multimesh, p_index, false);
}

RID MeshStorage::_multimesh_get_mesh(RID p_multimesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, RID());

	return multimesh->mesh;
}

Dependency* MeshStorage::multimesh_get_dependency(RID p_multimesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, nullptr);

	return &multimesh->dependency;
}

Transform3D MeshStorage::_multimesh_instance_get_transform(RID p_multimesh, int p_index)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, Transform3D());
	ERR_FAIL_INDEX_V(p_index, multimesh->instances, Transform3D());
	ERR_FAIL_COND_V(multimesh->xform_format != RSE::MULTIMESH_TRANSFORM_3D, Transform3D());

	_multimesh_make_local(multimesh);

	Transform3D t;
	{
		const float* r = multimesh->data_cache.ptr();

		const float* dataptr =
			r + (multimesh->motion_vectors_current_offset + p_index) * multimesh->stride_cache;

		t.basis.rows[0][0] = dataptr[0];
		t.basis.rows[0][1] = dataptr[1];
		t.basis.rows[0][2] = dataptr[2];
		t.origin.x = dataptr[3];
		t.basis.rows[1][0] = dataptr[4];
		t.basis.rows[1][1] = dataptr[5];
		t.basis.rows[1][2] = dataptr[6];
		t.origin.y = dataptr[7];
		t.basis.rows[2][0] = dataptr[8];
		t.basis.rows[2][1] = dataptr[9];
		t.basis.rows[2][2] = dataptr[10];
		t.origin.z = dataptr[11];
	}

	return t;
}

Transform2D MeshStorage::_multimesh_instance_get_transform_2d(RID p_multimesh, int p_index)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, Transform2D());
	ERR_FAIL_INDEX_V(p_index, multimesh->instances, Transform2D());
	ERR_FAIL_COND_V(multimesh->xform_format != RSE::MULTIMESH_TRANSFORM_2D, Transform2D());

	_multimesh_make_local(multimesh);

	Transform2D t;
	{
		const float* r = multimesh->data_cache.ptr();

		const float* dataptr =
			r + (multimesh->motion_vectors_current_offset + p_index) * multimesh->stride_cache;

		t.columns[0][0] = dataptr[0];
		t.columns[1][0] = dataptr[1];
		t.columns[2][0] = dataptr[3];
		t.columns[0][1] = dataptr[4];
		t.columns[1][1] = dataptr[5];
		t.columns[2][1] = dataptr[7];
	}

	return t;
}

Color MeshStorage::_multimesh_instance_get_color(RID p_multimesh, int p_index)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, Color());
	ERR_FAIL_INDEX_V(p_index, multimesh->instances, Color());
	ERR_FAIL_COND_V(!multimesh->uses_colors, Color());

	_multimesh_make_local(multimesh);

	Color c;
	{
		const float* r = multimesh->data_cache.ptr();

		const float* dataptr =
			r + (multimesh->motion_vectors_current_offset + p_index) * multimesh->stride_cache +
			multimesh->color_offset_cache;

		c.r = dataptr[0];
		c.g = dataptr[1];
		c.b = dataptr[2];
		c.a = dataptr[3];
	}

	return c;
}

Color MeshStorage::_multimesh_instance_get_custom_data(RID p_multimesh, int p_index)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, Color());
	ERR_FAIL_INDEX_V(p_index, multimesh->instances, Color());
	ERR_FAIL_COND_V(!multimesh->uses_custom_data, Color());

	_multimesh_make_local(multimesh);

	Color c;
	{
		const float* r = multimesh->data_cache.ptr();

		const float* dataptr =
			r + (multimesh->motion_vectors_current_offset + p_index) * multimesh->stride_cache +
			multimesh->custom_data_offset_cache;

		c.r = dataptr[0];
		c.g = dataptr[1];
		c.b = dataptr[2];
		c.a = dataptr[3];
	}

	return c;
}

RID MeshStorage::_multimesh_get_command_buffer_rd_rid(RID p_multimesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, RID());
	return multimesh->command_buffer;
}

RID MeshStorage::_multimesh_get_buffer_rd_rid(RID p_multimesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, RID());
	return multimesh->buffer;
}

Vector<float> MeshStorage::_multimesh_get_buffer(RID p_multimesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, Vector<float>());
	if (multimesh->buffer.is_null()) {
		return Vector<float>();
	}
	else {
		Vector<float> ret;
		ret.resize(multimesh->instances * multimesh->stride_cache);
		float* w = ret.ptrw();

		if (multimesh->data_cache.size()) {
			const uint8_t* r =
				(uint8_t*)multimesh->data_cache.ptr() +
				multimesh->motion_vectors_current_offset * multimesh->stride_cache * sizeof(float);
			memcpy(w, r, ret.size() * sizeof(float));
		}
		else {
			Vector<uint8_t> buffer = RD::buffer_get_data(multimesh->buffer);
			const uint8_t* r = buffer.ptr() + multimesh->motion_vectors_current_offset *
												  multimesh->stride_cache * sizeof(float);
			memcpy(w, r, ret.size() * sizeof(float));
		}
		return ret;
	}
}

int MeshStorage::_multimesh_get_visible_instances(RID p_multimesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, 0);
	return multimesh->visible_instances;
}

void MeshStorage::_multimesh_set_custom_aabb(RID p_multimesh, const AABB& p_aabb)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL(multimesh);
	multimesh->custom_aabb = p_aabb;
	multimesh->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

AABB MeshStorage::_multimesh_get_custom_aabb(RID p_multimesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, AABB());
	return multimesh->custom_aabb;
}

AABB MeshStorage::_multimesh_get_aabb(RID p_multimesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V(multimesh, AABB());
	if (multimesh->custom_aabb != AABB()) {
		return multimesh->custom_aabb;
	}

	if (multimesh->aabb_dirty) {
		_update_dirty_multimeshes();
	}
	return multimesh->aabb;
}

RendererMeshStorage::MultiMeshInterpolator* MeshStorage::_multimesh_get_interpolator(RID p_multimesh)
{
	MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
	ERR_FAIL_NULL_V_MSG(multimesh, nullptr, "Multimesh not found: " + itos(p_multimesh.get_id()));

	return &multimesh->interpolator;
}

RID MeshStorage::skeleton_allocate() { return skeleton_owner.allocate_rid(); }

void MeshStorage::skeleton_initialize(RID p_rid)
{
	skeleton_owner.initialize_rid(p_rid, Skeleton());
}

void MeshStorage::skeleton_free(RID p_rid)
{
	_update_dirty_skeletons();
	skeleton_allocate_data(p_rid, 0);
	Skeleton* skeleton = skeleton_owner.get_or_null(p_rid);
	skeleton->dependency.deleted_notify(p_rid);
	skeleton_owner.free(p_rid);
}

void MeshStorage::_skeleton_make_dirty(Skeleton* skeleton)
{
	if (!skeleton->dirty) {
		skeleton->dirty = true;
		skeleton->dirty_list = skeleton_dirty_list;
		skeleton_dirty_list = skeleton;
	}
}

void MeshStorage::skeleton_allocate_data(RID p_skeleton, int p_bones, bool p_2d_skeleton)
{
	Skeleton* skeleton = skeleton_owner.get_or_null(p_skeleton);
	ERR_FAIL_NULL(skeleton);
	ERR_FAIL_COND(p_bones < 0);

	if (skeleton->size == p_bones && skeleton->use_2d == p_2d_skeleton) {
		return;
	}

	skeleton->size = p_bones;
	skeleton->use_2d = p_2d_skeleton;
	skeleton->uniform_set_3d = RID();

	if (skeleton->buffer.is_valid()) {
		RD::free_rid(skeleton->buffer);
		skeleton->buffer = RID();
		skeleton->data.clear();
		skeleton->uniform_set_mi = RID();
	}

	if (skeleton->size) {
		skeleton->data.resize(skeleton->size * (skeleton->use_2d ? 8 : 12));
		skeleton->buffer =
			RD::storage_buffer_create(skeleton->data.size() * sizeof(float));
		memset(skeleton->data.ptr(), 0, skeleton->data.size() * sizeof(float));

		_skeleton_make_dirty(skeleton);

		{
			Vector<RD::Uniform> uniforms;
			{
				RD::Uniform u;
				u.binding = 0;
				u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
				u.append_id(skeleton->buffer);
				uniforms.push_back(u);
			}
			skeleton->uniform_set_mi = RD::uniform_set_create(
				uniforms, skeleton_shader_version_shader[0], SKELETON_UNIFORM_SET_SKELETON);
		}
	}

	skeleton->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_SKELETON_DATA);
}

int MeshStorage::skeleton_get_bone_count(RID p_skeleton)
{
	Skeleton* skeleton = skeleton_owner.get_or_null(p_skeleton);
	ERR_FAIL_NULL_V(skeleton, 0);

	return skeleton->size;
}

void MeshStorage::skeleton_bone_set_transform(
	RID p_skeleton, int p_bone, const Transform3D& p_transform)
{
	Skeleton* skeleton = skeleton_owner.get_or_null(p_skeleton);

	ERR_FAIL_NULL(skeleton);
	ERR_FAIL_INDEX(p_bone, skeleton->size);
	ERR_FAIL_COND(skeleton->use_2d);

	float* dataptr = skeleton->data.ptr() + p_bone * 12;

	dataptr[0] = p_transform.basis.rows[0][0];
	dataptr[1] = p_transform.basis.rows[0][1];
	dataptr[2] = p_transform.basis.rows[0][2];
	dataptr[3] = p_transform.origin.x;
	dataptr[4] = p_transform.basis.rows[1][0];
	dataptr[5] = p_transform.basis.rows[1][1];
	dataptr[6] = p_transform.basis.rows[1][2];
	dataptr[7] = p_transform.origin.y;
	dataptr[8] = p_transform.basis.rows[2][0];
	dataptr[9] = p_transform.basis.rows[2][1];
	dataptr[10] = p_transform.basis.rows[2][2];
	dataptr[11] = p_transform.origin.z;

	_skeleton_make_dirty(skeleton);
}

Transform3D MeshStorage::skeleton_bone_get_transform(RID p_skeleton, int p_bone)
{
	Skeleton* skeleton = skeleton_owner.get_or_null(p_skeleton);

	ERR_FAIL_NULL_V(skeleton, Transform3D());
	ERR_FAIL_INDEX_V(p_bone, skeleton->size, Transform3D());
	ERR_FAIL_COND_V(skeleton->use_2d, Transform3D());

	const float* dataptr = skeleton->data.ptr() + p_bone * 12;

	Transform3D t;

	t.basis.rows[0][0] = dataptr[0];
	t.basis.rows[0][1] = dataptr[1];
	t.basis.rows[0][2] = dataptr[2];
	t.origin.x = dataptr[3];
	t.basis.rows[1][0] = dataptr[4];
	t.basis.rows[1][1] = dataptr[5];
	t.basis.rows[1][2] = dataptr[6];
	t.origin.y = dataptr[7];
	t.basis.rows[2][0] = dataptr[8];
	t.basis.rows[2][1] = dataptr[9];
	t.basis.rows[2][2] = dataptr[10];
	t.origin.z = dataptr[11];

	return t;
}

void MeshStorage::skeleton_bone_set_transform_2d(
	RID p_skeleton, int p_bone, const Transform2D& p_transform)

{
	Skeleton* skeleton = skeleton_owner.get_or_null(p_skeleton);

	ERR_FAIL_NULL(skeleton);
	ERR_FAIL_INDEX(p_bone, skeleton->size);
	ERR_FAIL_COND(!skeleton->use_2d);
	float* dataptr = skeleton->data.ptr() + p_bone * 8;

	dataptr[0] = p_transform.columns[0][0];
	dataptr[1] = p_transform.columns[1][0];
	dataptr[2] = 0;
	dataptr[3] = p_transform.columns[2][0];
	dataptr[4] = p_transform.columns[0][1];
	dataptr[5] = p_transform.columns[1][1];
	dataptr[6] = 0;
	dataptr[7] = p_transform.columns[2][1];

	_skeleton_make_dirty(skeleton);
}

Transform2D MeshStorage::skeleton_bone_get_transform_2d(RID p_skeleton, int p_bone)
{
	Skeleton* skeleton = skeleton_owner.get_or_null(p_skeleton);

	ERR_FAIL_NULL_V(skeleton, Transform2D());
	ERR_FAIL_INDEX_V(p_bone, skeleton->size, Transform2D());
	ERR_FAIL_COND_V(!skeleton->use_2d, Transform2D());

	const float* dataptr = skeleton->data.ptr() + p_bone * 8;

	Transform2D t;
	t.columns[0][0] = dataptr[0];
	t.columns[1][0] = dataptr[1];
	t.columns[2][0] = dataptr[3];
	t.columns[0][1] = dataptr[4];
	t.columns[1][1] = dataptr[5];
	t.columns[2][1] = dataptr[7];

	return t;
}

void MeshStorage::skeleton_set_base_transform_2d(
	RID p_skeleton, const Transform2D& p_base_transform)
{
	Skeleton* skeleton = skeleton_owner.get_or_null(p_skeleton);

	ERR_FAIL_NULL(skeleton);
	ERR_FAIL_COND(!skeleton->use_2d);

	skeleton->base_transform_2d = p_base_transform;
}

void MeshStorage::skeleton_update_dependency(RID p_skeleton, DependencyTracker* p_instance)
{
	Skeleton* skeleton = skeleton_owner.get_or_null(p_skeleton);
	ERR_FAIL_NULL(skeleton);

	p_instance->update_dependency(&skeleton->dependency);
}

void RendererRD::MeshStorage::_update_dirty_multimeshes() {}

void RendererRD::MeshStorage::_update_dirty_skeletons() {}

void RendererRD::MeshStorage::update_mesh_instances() {}

void RendererRD::MeshStorage::_multimesh_set_visible_instances(RID p_multimesh, int p_visible) {}

void RendererRD::MeshStorage::_multimesh_set_buffer(RID p_multimesh, const Vector<float>& p_buffer)
{
}

void RendererRD::MeshStorage::mesh_surface_update_vertex_region(
	RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
}

void RendererRD::MeshStorage::mesh_surface_update_skin_region(
	RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
}

void RendererRD::MeshStorage::mesh_surface_update_index_region(
	RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
}

void RendererRD::MeshStorage::mesh_surface_update_attribute_region(
	RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
}

void RendererRD::MeshStorage::initialize()
{
	default_rd_storage_buffer = RD::storage_buffer_create(sizeof(uint32_t) * 4);

	{
		Vector<uint8_t> buffer;
		{
			buffer.resize(sizeof(float) * 3);
			{
				uint8_t* w = buffer.ptrw();
				float* fptr = reinterpret_cast<float*>(w);
				fptr[0] = 0.0f;
				fptr[1] = 0.0f;
				fptr[2] = 0.0f;
			}
			mesh_default_rd_buffers[DEFAULT_RD_BUFFER_VERTEX] =
				RD::vertex_buffer_create(buffer.size(), buffer);
		}

		{
			buffer.resize(sizeof(float) * 3);
			{
				uint8_t* w = buffer.ptrw();
				float* fptr = reinterpret_cast<float*>(w);
				fptr[0] = 1.0f;
				fptr[1] = 0.0f;
				fptr[2] = 0.0f;
			}
			mesh_default_rd_buffers[DEFAULT_RD_BUFFER_NORMAL] =
				RD::vertex_buffer_create(buffer.size(), buffer);
		}

		{
			buffer.resize(sizeof(float) * 4);
			{
				uint8_t* w = buffer.ptrw();
				float* fptr = reinterpret_cast<float*>(w);
				fptr[0] = 1.0f;
				fptr[1] = 0.0f;
				fptr[2] = 0.0f;
				fptr[3] = 0.0f;
			}
			mesh_default_rd_buffers[DEFAULT_RD_BUFFER_TANGENT] =
				RD::vertex_buffer_create(buffer.size(), buffer);
		}

		{
			buffer.resize(sizeof(float) * 4);
			{
				uint8_t* w = buffer.ptrw();
				float* fptr = reinterpret_cast<float*>(w);
				fptr[0] = 1.0f;
				fptr[1] = 1.0f;
				fptr[2] = 1.0f;
				fptr[3] = 1.0f;
			}
			mesh_default_rd_buffers[DEFAULT_RD_BUFFER_COLOR] =
				RD::vertex_buffer_create(buffer.size(), buffer);
		}

		{
			buffer.resize(sizeof(float) * 2);
			{
				uint8_t* w = buffer.ptrw();
				float* fptr = reinterpret_cast<float*>(w);
				fptr[0] = 0.0f;
				fptr[1] = 0.0f;
			}
			mesh_default_rd_buffers[DEFAULT_RD_BUFFER_TEX_UV] =
				RD::vertex_buffer_create(buffer.size(), buffer);
		}

		{
			buffer.resize(sizeof(float) * 2);
			{
				uint8_t* w = buffer.ptrw();
				float* fptr = reinterpret_cast<float*>(w);
				fptr[0] = 0.0f;
				fptr[1] = 0.0f;
			}
			mesh_default_rd_buffers[DEFAULT_RD_BUFFER_TEX_UV2] =
				RD::vertex_buffer_create(buffer.size(), buffer);
		}

		for (int i = 0; i < RSE::ARRAY_CUSTOM_COUNT; i++) {
			buffer.resize(sizeof(float) * 4);
			{
				uint8_t* w = buffer.ptrw();
				float* fptr = reinterpret_cast<float*>(w);
				fptr[0] = 0.0f;
				fptr[1] = 0.0f;
				fptr[2] = 0.0f;
				fptr[3] = 0.0f;
			}
			mesh_default_rd_buffers[DEFAULT_RD_BUFFER_CUSTOM0 + i] =
				RD::vertex_buffer_create(buffer.size(), buffer);
		}

		{
			buffer.resize(sizeof(uint32_t) * 4);
			{
				uint8_t* w = buffer.ptrw();
				uint32_t* fptr = reinterpret_cast<uint32_t*>(w);
				fptr[0] = 0;
				fptr[1] = 0;
				fptr[2] = 0;
				fptr[3] = 0;
			}
			mesh_default_rd_buffers[DEFAULT_RD_BUFFER_BONES] =
				RD::vertex_buffer_create(buffer.size(), buffer);
		}

		{
			buffer.resize(sizeof(float) * 4);
			{
				uint8_t* w = buffer.ptrw();
				float* fptr = reinterpret_cast<float*>(w);
				fptr[0] = 0.0f;
				fptr[1] = 0.0f;
				fptr[2] = 0.0f;
				fptr[3] = 0.0f;
			}
			mesh_default_rd_buffers[DEFAULT_RD_BUFFER_WEIGHTS] =
				RD::vertex_buffer_create(buffer.size(), buffer);
		}
	}

	{
		Vector<String> skeleton_modes;
		skeleton_modes.push_back("\n#define MODE_2D\n");
		skeleton_modes.push_back("");

		skeleton_shader.initialize(skeleton_modes);
		skeleton_shader_version = skeleton_shader.version_create();
		for (int i = 0; i < SKELETON_SHADER_MODE_MAX; i++) {
			skeleton_shader_version_shader[i] =
				skeleton_shader.version_get_shader(skeleton_shader_version, i);
			skeleton_shader_pipeline[i] =
				RD::compute_pipeline_create(skeleton_shader_version_shader[i]);
		}

		{
			Vector<RD::Uniform> uniforms;
			{
				RD::Uniform u;
				u.binding = 0;
				u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
				u.append_id(default_rd_storage_buffer);
				uniforms.push_back(u);
			}
			skeleton_shader_default_uniform_set = RD::uniform_set_create(
				uniforms, skeleton_shader_version_shader[0], SKELETON_UNIFORM_SET_SKELETON);
		}
	}
}

void RendererRD::MeshStorage::finalize()
{
	for (int i = 0; i < DEFAULT_RD_BUFFER_MAX; i++) {
		if (mesh_default_rd_buffers[i].is_valid()) {
			RD::free_rid(mesh_default_rd_buffers[i]);
			mesh_default_rd_buffers[i] = RID();
		}
	}

	if (true) {
		if (skeleton_shader_version.is_valid()) {
			skeleton_shader.version_free(skeleton_shader_version);
			skeleton_shader_version = RID();
		}
	}

	if (default_rd_storage_buffer.is_valid()) {
		RD::free_rid(default_rd_storage_buffer);
		default_rd_storage_buffer = RID();
	}
}


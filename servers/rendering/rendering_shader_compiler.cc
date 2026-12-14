/**************************************************************************/
/*  rendering_shader_compiler.cc                                          */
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
		if (!tuple_get<4>(shader->vfunctions[i])) {
			continue;
		}

		if (tuple_get<0>(shader->vfunctions[i]) == p_identifier) {
			if (r_data_type) {
				*r_data_type = tuple_get<2>(shader->vfunctions[i])->return_type;
			}
			if (r_array_size) {
				*r_array_size = tuple_get<2>(shader->vfunctions[i])->return_array_size;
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
		if (rname != tuple_get<1>(shader->vfunctions[i])) {
			continue;
		}
		exists = true;

		if (!tuple_get<4>(shader->vfunctions[i])) {
			_set_error(
				vformat(RTR("Function '%s' can't be called from source code."), String(name)));
			return false;
		}

		FunctionNode* pfunc = tuple_get<2>(shader->vfunctions[i]);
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

// ---------------------------------------------------------------------------
// ShaderCompiler
// ---------------------------------------------------------------------------

String ShaderCompiler::_get_sampler_name(
	ShaderLanguage::TextureFilter p_filter, ShaderLanguage::TextureRepeat p_repeat)
{
	if (p_filter == ShaderLanguage::FILTER_DEFAULT) {
		ERR_FAIL_COND_V(tuple_get<4>(actions) == ShaderLanguage::FILTER_DEFAULT, String());
		p_filter = tuple_get<4>(actions);
	}
	if (p_repeat == ShaderLanguage::REPEAT_DEFAULT) {
		ERR_FAIL_COND_V(tuple_get<5>(actions) == ShaderLanguage::REPEAT_DEFAULT, String());
		p_repeat = tuple_get<5>(actions);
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
		if (tuple_get<0>(p_node->vfunctions[i]) == p_for_func) {
			fidx = i;
			break;
		}
	}

	ERR_FAIL_COND(fidx == -1);

	Vector<String> uses_functions;

	for (const String& E : tuple_get<3>(p_node->vfunctions[fidx])) {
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
			if (tuple_get<0>(p_node->vfunctions[i]) == uses_functions[k]) {
				fnode = tuple_get<2>(p_node->vfunctions[i]);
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
			if (tuple_get<1>(p_default_actions).has(pnode->render_modes[i]) &&
				!used_rmode_defines.has(pnode->render_modes[i])) {
				tuple_get<0>(r_gen_code).push_back(
					tuple_get<1>(p_default_actions)[pnode->render_modes[i]]);
				used_rmode_defines.insert(pnode->render_modes[i]);
			}

			if (tuple_get<2>(p_actions).has(pnode->render_modes[i])) {
				*tuple_get<2>(p_actions)[pnode->render_modes[i]] = true;
			}

			if (tuple_get<1>(p_actions).has(pnode->render_modes[i])) {
				Pair<int*, int>& p = tuple_get<1>(p_actions)[pnode->render_modes[i]];
				*p.first = p.second;
			}
		}

		// Stencil modes.

		for (int i = 0; i < pnode->stencil_modes.size(); i++) {
			if (tuple_get<5>(p_actions).has(pnode->stencil_modes[i])) {
				Pair<int*, int>& p = tuple_get<5>(p_actions)[pnode->stencil_modes[i]];
				*p.first = p.second;
			}
		}

		// Stencil reference value.

		if (tuple_get<6>(p_actions) && pnode->stencil_reference != -1) {
			*tuple_get<6>(p_actions) = pnode->stencil_reference;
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
				tuple_get<5>(r_gen_code)[j] += struct_code;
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

		tuple_get<1>(r_gen_code).resize(max_texture_uniforms);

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
				tuple_get<7>(p_actions)->insert(uniform_name, uniform);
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
					ucode = "layout(set = " + itos(tuple_get<7>(actions)) + ", binding = " +
							itos(tuple_get<6>(actions) + uniform.texture_binding) +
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
					tuple_get<5>(r_gen_code)[j] += ucode;
				}

				GeneratedCodeTexture texture;
				tuple_get<0>(texture) = uniform_name;
				tuple_get<2>(texture) = uniform.hint;
				tuple_get<1>(texture) = uniform.type;
				tuple_get<3>(texture) = uniform.use_color;
				tuple_get<4>(texture) = uniform.filter;
				tuple_get<5>(texture) = uniform.repeat;
				tuple_get<6>(texture) = uniform.scope == ShaderLanguage::ShaderNode::Uniform::SCOPE_GLOBAL;
				tuple_get<7>(texture) = uniform.array_size;
				if (tuple_get<6>(texture)) {
					tuple_get<7>(r_gen_code) = true;
				}

				tuple_get<1>(r_gen_code).write[uniform.texture_order] = texture;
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

			tuple_get<7>(p_actions)->insert(uniform_name, uniform);
		}

		for (int i = 0; i < max_uniforms; i++) {
			tuple_get<4>(r_gen_code) += uniform_defines[i];
		}

		// add up
		int offset = 0;
		for (int i = 0; i < uniform_sizes.size(); i++) {
			int align = offset % uniform_alignments[i];

			if (align != 0) {
				offset += uniform_alignments[i] - align;
			}

			tuple_get<2>(r_gen_code).push_back(offset);

			offset += uniform_sizes[i];
		}

		tuple_get<3>(r_gen_code) = offset;

		if (tuple_get<3>(r_gen_code) % 16 != 0) { // UBO sizes must be multiples of 16
			tuple_get<3>(r_gen_code) += 16 - (tuple_get<3>(r_gen_code) % 16);
		}

		uint32_t index = tuple_get<11>(p_default_actions);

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
				tuple_get<5>(r_gen_code)[STAGE_VERTEX] += "layout(location=" + itos(index) + ") ";
				tuple_get<5>(r_gen_code)[STAGE_FRAGMENT] += "layout(location=" + itos(index) + ") ";
			}
			tuple_get<5>(r_gen_code)[STAGE_VERTEX] += interp_mode + "out " + vcode;
			tuple_get<5>(r_gen_code)[STAGE_FRAGMENT] += interp_mode + "in " + vcode;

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
			tuple_get<5>(r_gen_code)[STAGE_FRAGMENT] += gcode;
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
				tuple_get<5>(r_gen_code)[j] += gcode;
			}
		}

		HashMap<String, String> function_code;

		// code for functions
		for (int i = 0; i < pnode->vfunctions.size(); i++) {
			SL::FunctionNode* fnode = tuple_get<2>(pnode->vfunctions[i]);
			function = fnode;
			current_func_name = fnode->name;
			function_code[fnode->name] = _dump_node_code(
				fnode->body, p_level + 1, r_gen_code, p_actions, p_default_actions, p_assigning);
			function = nullptr;
		}

		// place functions in actual code

		HashSet<String> added_funcs_per_stage[STAGE_MAX];

		for (int i = 0; i < pnode->vfunctions.size(); i++) {
			SL::FunctionNode* fnode = tuple_get<2>(pnode->vfunctions[i]);

			function = fnode;

			current_func_name = fnode->name;

			if (tuple_get<0>(p_actions).has(fnode->name)) {
				Stage stage = tuple_get<0>(p_actions)[fnode->name];
				_dump_function_deps(pnode, fnode->name, function_code,
					tuple_get<5>(r_gen_code)[stage], added_funcs_per_stage[stage]);
				tuple_get<6>(r_gen_code)[fnode->name] = function_code[fnode->name];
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
			!(tuple_get<0>(p_actions).has(current_func_name) &&
				tuple_get<0>(p_actions)[current_func_name] == STAGE_VERTEX)) {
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

		if (p_assigning && tuple_get<4>(p_actions).has(vnode->name)) {
			*tuple_get<4>(p_actions)[vnode->name] = true;
		}

		if (tuple_get<2>(p_default_actions).has(vnode->name) &&
			!used_name_defines.has(vnode->name)) {
			String define = tuple_get<2>(p_default_actions)[vnode->name];
			if (define.begins_with("@")) {
				define = tuple_get<2>(p_default_actions)[define.substr(1)];
			}
			tuple_get<0>(r_gen_code).push_back(define);
			used_name_defines.insert(vnode->name);
		}

		if (tuple_get<3>(p_actions).has(vnode->name) &&
			!used_flag_pointers.has(vnode->name)) {
			*tuple_get<3>(p_actions)[vnode->name] = true;
			used_flag_pointers.insert(vnode->name);
		}

		if (tuple_get<0>(p_default_actions).has(vnode->name)) {
			code = tuple_get<0>(p_default_actions)[vnode->name];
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
							tuple_get<10>(r_gen_code) = true;
						}
						tuple_get<11>(r_gen_code) = true;
					}
					else if (u.hint ==
							   ShaderLanguage::ShaderNode::Uniform::HINT_NORMAL_ROUGHNESS_TEXTURE) {
						name = "normal_roughness_buffer";
						tuple_get<13>(r_gen_code) = true;
					}
					else if (u.hint == ShaderLanguage::ShaderNode::Uniform::HINT_DEPTH_TEXTURE) {
						name = "depth_buffer";
						tuple_get<12>(r_gen_code) = true;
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
							tuple_get<8>(actions) + _mkid(vnode->name); // texture, use as is
						// global variable, this means the code points to an index to the global
						// table
						code = _get_global_shader_uniform_from_type_and_index(
							tuple_get<9>(p_default_actions), code, u.type);
					}
					else if (u.scope == ShaderLanguage::ShaderNode::Uniform::SCOPE_INSTANCE) {
						// instance variable, index it as such
						code = "(" + tuple_get<10>(p_default_actions) + "+" +
							   itos(u.instance_index) + "u)";
						code = _get_global_shader_uniform_from_type_and_index(
							tuple_get<9>(p_default_actions), code, u.type);
					}
					else {
						// regular uniform, index from UBO
						code = tuple_get<8>(actions) + _mkid(vnode->name);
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
			if (tuple_get<0>(p_actions).has(current_func_name) &&
				tuple_get<0>(p_actions)[current_func_name] == STAGE_VERTEX) {
				tuple_get<9>(r_gen_code) = true;
			}
			if (tuple_get<0>(p_actions).has(current_func_name) &&
				tuple_get<0>(p_actions)[current_func_name] == STAGE_FRAGMENT) {
				tuple_get<8>(r_gen_code) = true;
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
			!(tuple_get<0>(p_actions).has(current_func_name) &&
				tuple_get<0>(p_actions)[current_func_name] == STAGE_VERTEX)) {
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

		if (p_assigning && tuple_get<4>(p_actions).has(anode->name)) {
			*tuple_get<4>(p_actions)[anode->name] = true;
		}

		if (tuple_get<2>(p_default_actions).has(anode->name) &&
			!used_name_defines.has(anode->name)) {
			String define = tuple_get<2>(p_default_actions)[anode->name];
			if (define.begins_with("@")) {
				define = tuple_get<2>(p_default_actions)[define.substr(1)];
			}
			tuple_get<0>(r_gen_code).push_back(define);
			used_name_defines.insert(anode->name);
		}

		if (tuple_get<3>(p_actions).has(anode->name) &&
			!used_flag_pointers.has(anode->name)) {
			*tuple_get<3>(p_actions)[anode->name] = true;
			used_flag_pointers.insert(anode->name);
		}

		if (tuple_get<0>(p_default_actions).has(anode->name)) {
			code = tuple_get<0>(p_default_actions)[anode->name];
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
							tuple_get<8>(actions) + _mkid(anode->name); // texture, use as is
						// global variable, this means the code points to an index to the global
						// table
						code = _get_global_shader_uniform_from_type_and_index(
							tuple_get<9>(p_default_actions), code, u.type);
					}
					else if (u.scope == ShaderLanguage::ShaderNode::Uniform::SCOPE_INSTANCE) {
						// instance variable, index it as such
						code = "(" + tuple_get<10>(p_default_actions) + "+" +
							   itos(u.instance_index) + "u)";
						code = _get_global_shader_uniform_from_type_and_index(
							tuple_get<9>(p_default_actions), code, u.type);
					}
					else {
						// regular uniform, index from UBO
						code = tuple_get<8>(actions) + _mkid(anode->name);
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
			if (tuple_get<0>(p_actions).has(current_func_name) &&
				tuple_get<0>(p_actions)[current_func_name] == STAGE_VERTEX) {
				tuple_get<9>(r_gen_code) = true;
			}
			if (tuple_get<0>(p_actions).has(current_func_name) &&
				tuple_get<0>(p_actions)[current_func_name] == STAGE_FRAGMENT) {
				tuple_get<8>(r_gen_code) = true;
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
					if (tuple_get<0>(shader->vfunctions[i]) == vnode->name) {
						func = tuple_get<2>(shader->vfunctions[i]);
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
				if (tuple_get<3>(p_actions).has(vnode->name) &&
					!used_flag_pointers.has(vnode->name)) {
					*tuple_get<3>(p_actions)[vnode->name] = true;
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
				else if (tuple_get<0>(p_default_actions).has(vnode->name)) {
					code += tuple_get<0>(p_default_actions)[vnode->name];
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

					if (found && tuple_get<4>(p_actions).has(name)) {
						*tuple_get<4>(p_actions)[name] = true;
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

						if (tuple_get<3>(actions).has(texture_uniform)) {
							sampler_name = tuple_get<3>(actions)[texture_uniform];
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
											ERR_CONTINUE(!tuple_get<3>(actions).has(
												function->func_arguments[j].tex_builtin));
											sampler_name =
												tuple_get<3>(actions)[function->func_arguments[j]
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
						if (tuple_get<13>(actions) &&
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
							if (tuple_get<13>(actions)) {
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
				tuple_get<12>(actions)) {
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
			if (tuple_get<3>(p_actions).has("DISCARD") &&
				!used_flag_pointers.has("DISCARD")) {
				*tuple_get<3>(p_actions)["DISCARD"] = true;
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
	tuple_get<0>(info) = ShaderTypes::get_functions(p_mode);
	tuple_get<1>(info) = ShaderTypes::get_modes(p_mode);
	tuple_get<2>(info) = ShaderTypes::get_stencil_modes(p_mode);
	tuple_get<4>(info) = ShaderTypes::get_types();
	tuple_get<5>(info) = _get_global_shader_uniform_type;
	tuple_get<7>(info) = tuple_get<11>(actions);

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

	tuple_get<0>(r_gen_code).clear();
	tuple_get<6>(r_gen_code).clear();
	for (int i = 0; i < STAGE_MAX; i++) {
		tuple_get<5>(r_gen_code)[i] = String();
	}
	tuple_get<8>(r_gen_code) = false;
	tuple_get<9>(r_gen_code) = false;
	tuple_get<7>(r_gen_code) = false;
	tuple_get<10>(r_gen_code) = false;
	tuple_get<11>(r_gen_code) = false;
	tuple_get<12>(r_gen_code) = false;
	tuple_get<13>(r_gen_code) = false;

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

// ---------------------------------------------------------------------------
// ShaderPreprocessor
// ---------------------------------------------------------------------------

const char32_t CURSOR = 0xFFFF;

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

// ---------------------------------------------------------------------------
// ShaderTypes, ShaderWarning & ShaderIncludeDB
// ---------------------------------------------------------------------------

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



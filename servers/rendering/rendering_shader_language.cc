/**************************************************************************/
/*  rendering_shader_language.cc                                          */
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

// ---------------------------------------------------------------------------
// ShaderLanguage
// ---------------------------------------------------------------------------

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

static HashSet<String> global_func_set;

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
		if (tuple_get<0>(shader->vfunctions[i]) == p_name) {
			ERR_FAIL_INDEX_V(p_argument, tuple_get<2>(shader->vfunctions[i])->func_arguments.size(), false);
			FunctionNode::Argument* arg =
				&tuple_get<2>(shader->vfunctions[i])->func_arguments.write[p_argument];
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
		if (tuple_get<0>(shader->vfunctions[i]) == p_name) {
			ERR_FAIL_INDEX_V(p_argument, tuple_get<2>(shader->vfunctions[i])->func_arguments.size(), false);
			FunctionNode::Argument* arg =
				&tuple_get<2>(shader->vfunctions[i])->func_arguments.write[p_argument];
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
						if (!tuple_get<4>(shader->vfunctions[i]) ||
							tuple_get<1>(shader->vfunctions[i]) != rname ||
							arg_count2 != tuple_get<2>(shader->vfunctions[i])->func_arguments.size()) {
							continue;
						}

						bool found = true;
						int valid_args = 0;

						// Search for correct overload.
						for (int j = 1; j < arg_count; j++) {
							const FunctionNode::Argument& a =
								tuple_get<2>(shader->vfunctions[i])->func_arguments[j - 1];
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
							name = tuple_get<0>(shader->vfunctions[i]);
							funcname->name = name;
							max_valid_args = valid_args;
						}

						if (!found) {
							continue;
						}

						// Add to current function as dependency.
						for (int j = 0; j < shader->vfunctions.size(); j++) {
							if (tuple_get<0>(shader->vfunctions[j]) == current_function) {
								tuple_get<3>(shader->vfunctions.write[j]).insert(name);
								break;
							}
						}

						name = tuple_get<0>(shader->vfunctions[i]);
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

						FunctionNode* call_function = tuple_get<2>(shader->vfunctions[function_index]);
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
				if (!tuple_get<4>(shader->vfunctions[i]) && tuple_get<0>(shader->vfunctions[i]) == name) {
					_set_redefinition_error(String(name));
					return ERR_PARSE_ERROR;
				}
			}

			ShaderNode::Function function;

			tuple_get<4>(function) = !p_functions.has(name);
			tuple_get<0>(function) = name;
			tuple_get<1>(function) = name;

			FunctionNode* func_node = alloc_node(Node::NODE_TYPE_FUNCTION);
			tuple_get<2>(function) = func_node;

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
				if (!tuple_get<4>(shader->vfunctions[i]) || tuple_get<1>(shader->vfunctions[i]) != name) {
					continue;
				}

				function_index++;

				if (tuple_get<2>(shader->vfunctions[i])->func_arguments.size() !=
					func_node->func_arguments.size()) {
					continue;
				}

				bool is_same = true;

				for (int j = 0; j < tuple_get<2>(shader->vfunctions[i])->func_arguments.size(); j++) {
					FunctionNode::Argument a = func_node->func_arguments[j];
					FunctionNode::Argument b = tuple_get<2>(shader->vfunctions[i])->func_arguments[j];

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

				tuple_get<0>(function) = name2;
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
	is_shader_inc = tuple_get<6>(p_info);

	code = p_code;
	global_shader_uniform_get_type_func = tuple_get<5>(p_info);

	varying_function_names = tuple_get<3>(p_info);
	base_varying_index = tuple_get<7>(p_info);

	nodes = nullptr;

	shader = alloc_node<ShaderNode>();
	Error err = _parse_shader(
		tuple_get<0>(p_info), tuple_get<1>(p_info), tuple_get<2>(p_info), tuple_get<4>(p_info));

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


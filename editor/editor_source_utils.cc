/**************************************************************************/
/*  editor_source_utils.cc                                                */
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

#include <cmath>
#include <cstdint>

#include "gameplay/project_build_utils.hh"
#include "editor/editor_source_utils.hh"

#ifdef TOOLS_ENABLED

// ---------------------------------------------------------------------------
// EditorUI: C++ Source Writeback
// ---------------------------------------------------------------------------

namespace EditorSourceSync
{
bool _is_cpp_ident_char(char32_t p_ch)
{
	return (p_ch >= 'a' && p_ch <= 'z') || (p_ch >= 'A' && p_ch <= 'Z') ||
		   (p_ch >= '0' && p_ch <= '9') || p_ch == '_';
}

int _cpp_line_at_offset(const String& p_txt, int p_offset)
{
	int ln = 0;
	int lim = CLAMP(p_offset, 0, p_txt.length());
	for (int i = 0; i < lim; i++) {
		if (p_txt[i] == '\n') {
			ln++;
		}
	}
	return ln;
}

int _skip_cpp_comment_only(const String& p_txt, int p_idx)
{
	const int n = p_txt.length();
	if (p_idx + 1 < n && p_txt[p_idx] == '/') {
		if (p_txt[p_idx + 1] == '/') {
			int i = p_idx + 2;
			while (i < n && p_txt[i] != '\n') {
				i++;
			}
			return i;
		}
		if (p_txt[p_idx + 1] == '*') {
			int i = p_idx + 2;
			while (i + 1 < n && !(p_txt[i] == '*' && p_txt[i + 1] == '/')) {
				i++;
			}
			return (i + 1 < n) ? (i + 2) : n;
		}
	}
	return p_idx;
}

int _skip_cpp_comment_or_literal(const String& p_txt, int p_idx)
{
	const int n = p_txt.length();
	if (p_idx >= n) {
		return p_idx;
	}
	int after_comment = _skip_cpp_comment_only(p_txt, p_idx);
	if (after_comment != p_idx) {
		return after_comment;
	}
	char32_t ch = p_txt[p_idx];
	if (ch == '"' || ch == '\'') {
		int i = p_idx + 1;
		while (i < n) {
			if (p_txt[i] == '\\') {
				i += 2;
				continue;
			}
			if (p_txt[i] == ch) {
				return i + 1;
			}
			i++;
		}
		return n;
	}
	return p_idx;
}

int _find_matching_cpp_delim(
	const String& p_txt, int p_open_idx, char32_t p_open, char32_t p_close)
{
	const int n = p_txt.length();
	if (p_open_idx < 0 || p_open_idx >= n || p_txt[p_open_idx] != p_open) {
		return -1;
	}
	int depth = 1;
	int i = p_open_idx + 1;
	while (i < n) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (p_txt[i] == p_open) {
			depth++;
		} else if (p_txt[i] == p_close) {
			depth--;
			if (depth == 0) {
				return i;
			}
		}
		i++;
	}
	return -1;
}

void _split_cpp_call_args(
	const String& p_txt, int p_open_paren, int p_close_paren, Vector<Pair<int, int>>& r_args)
{
	r_args.clear();
	if (p_open_paren < 0 || p_close_paren <= p_open_paren) {
		return;
	}
	int seg_start = p_open_paren + 1;
	int depth = 0;
	int i = seg_start;
	while (i < p_close_paren) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = MIN(next_i, p_close_paren);
			continue;
		}
		char32_t c = p_txt[i];
		if (c == '(' || c == '[' || c == '{') {
			depth++;
		} else if (c == ')' || c == ']' || c == '}') {
			if (depth > 0) {
				depth--;
			}
		} else if (c == ',' && depth == 0) {
			int a = seg_start;
			int b = i;
			while (a < b && p_txt[a] <= 32) {
				a++;
			}
			while (b > a && p_txt[b - 1] <= 32) {
				b--;
			}
			r_args.push_back(Pair<int, int>(a, b));
			seg_start = i + 1;
		}
		i++;
	}
	int a = seg_start;
	int b = p_close_paren;
	while (a < b && p_txt[a] <= 32) {
		a++;
	}
	while (b > a && p_txt[b - 1] <= 32) {
		b--;
	}
	if (a < b || !r_args.is_empty()) {
		r_args.push_back(Pair<int, int>(a, b));
	}
}

String _format_cpp_float(float p_val, bool p_is_3d)
{
	if (!Math::is_finite(p_val) || Math::abs(p_val) < 0.00005f) {
		return "0.0f";
	}
	String s = p_is_3d ? vformat("%.2f", p_val) : vformat("%.1f", p_val);
	if (p_is_3d && s.ends_with("0") && !s.ends_with(".0")) {
		s = s.substr(0, s.length() - 1);
	}
	if (!s.contains(".")) {
		s += ".0";
	}
	return s + "f";
}

String _format_cpp_color_comp(float p_val)
{
	float c = CLAMP(Math::is_finite(p_val) ? p_val : 0.0f, 0.0f, 1.0f);
	if (c < 0.0005f) {
		return "0.0f";
	}
	return vformat("%.2ff", c);
}

bool _try_parse_cpp_float_literal(const String& p_expr, float& r_val)
{
	String s = p_expr.strip_edges();
	while (s.length() >= 2 && s.begins_with("(") && s.ends_with(")") &&
		   _find_matching_cpp_delim(s, 0, '(', ')') == s.length() - 1) {
		s = s.substr(1, s.length() - 2).strip_edges();
	}
	if (s.ends_with("f") || s.ends_with("F")) {
		s = s.substr(0, s.length() - 1).strip_edges();
	}
	if (s.is_empty()) {
		return false;
	}
	int i = 0;
	if (s[0] == '+' || s[0] == '-') {
		i++;
		while (i < s.length() && s[i] <= 32) {
			i++;
		}
	}
	bool has_digit = false;
	bool has_dot = false;
	bool has_exp = false;
	for (; i < s.length(); i++) {
		char32_t c = s[i];
		if (c >= '0' && c <= '9') {
			has_digit = true;
		} else if (c == '.' && !has_dot && !has_exp) {
			has_dot = true;
		} else if ((c == 'e' || c == 'E') && has_digit && !has_exp) {
			has_exp = true;
			has_digit = false;
			if (i + 1 < s.length() && (s[i + 1] == '+' || s[i + 1] == '-')) {
				i++;
			}
		} else {
			return false;
		}
	}
	if (!has_digit) {
		return false;
	}
	r_val = (float)s.to_float();
	return true;
}

void _collect_project_cpp_files(
	const String& p_project_dir, const String& p_open_file_path, Vector<String>& r_files)
{
	r_files.clear();
	if (!p_open_file_path.is_empty()) {
		String low = p_open_file_path.to_lower();
		if ((low.ends_with(".cc") || low.ends_with(".cpp") || low.ends_with(".cxx") ||
				low.ends_with(".h") || low.ends_with(".hh") || low.ends_with(".hpp")) &&
			FileAccess::exists(p_open_file_path)) {
			r_files.push_back(p_open_file_path);
		}
	}
	String primary_game_cc = p_project_dir.path_join("game.cc");
	if (FileAccess::exists(primary_game_cc) && !r_files.has(primary_game_cc)) {
		r_files.push_back(primary_game_cc);
	}
	String primary_game = p_project_dir.path_join("game.cpp");
	if (FileAccess::exists(primary_game) && !r_files.has(primary_game)) {
		r_files.push_back(primary_game);
	}
	const String dirs[2] = { p_project_dir, p_project_dir.path_join("src") };
	for (int d = 0; d < 2; d++) {
		if (!DirAccess::dir_exists_absolute(dirs[d])) {
			continue;
		}
		Ref<DirAccess> da = DirAccess::open(dirs[d]);
		if (da.is_null()) {
			continue;
		}
		da->list_dir_begin();
		String it = da->get_next();
		while (!it.is_empty()) {
			if (!da->current_is_dir()) {
				String low = it.to_lower();
				if (ProjectBuild::is_native_module_source_name(low) || low.ends_with(".h") ||
					low.ends_with(".hh") || low.ends_with(".hpp")) {
					String fp = dirs[d].path_join(it);
					if (!r_files.has(fp)) {
						r_files.push_back(fp);
					}
				}
			}
			it = da->get_next();
		}
		da->list_dir_end();
	}
}

void _find_cpp_string_literal_hits(
	const String& p_txt, const String& p_target_unquoted, bool p_prefix_match, Vector<int>& r_hits)
{
	r_hits.clear();
	const int n = p_txt.length();
	int i = 0;
	while (i < n) {
		int after_comment = _skip_cpp_comment_only(p_txt, i);
		if (after_comment != i) {
			i = after_comment;
			continue;
		}
		if (p_txt[i] == '\'') {
			i = _skip_cpp_comment_or_literal(p_txt, i);
			continue;
		}
		if (p_txt[i] == '"') {
			int end_q = _skip_cpp_comment_or_literal(p_txt, i);
			if (end_q > i + 1) {
				String inner = p_txt.substr(i + 1, end_q - i - 2);
				if ((!p_prefix_match && inner == p_target_unquoted) ||
					(p_prefix_match && inner.begins_with(p_target_unquoted))) {
					r_hits.push_back(i);
				}
			}
			i = end_q;
			continue;
		}
		i++;
	}
}

void _find_cpp_ident_hits(const String& p_txt, const String& p_ident, Vector<int>& r_hits)
{
	r_hits.clear();
	if (p_ident.is_empty()) {
		return;
	}
	const int n = p_txt.length();
	const int m = p_ident.length();
	int i = 0;
	while (i < n) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (_is_cpp_ident_char(p_txt[i])) {
			int start = i;
			while (i < n && _is_cpp_ident_char(p_txt[i])) {
				i++;
			}
			if (i - start == m && p_txt.substr(start, m) == p_ident) {
				r_hits.push_back(start);
			}
			continue;
		}
		i++;
	}
}

String _extract_trailing_cpp_ident(const String& p_txt, int p_before_idx)
{
	int end = p_before_idx;
	while (end > 0 && p_txt[end - 1] <= 32) {
		end--;
	}
	int start = end;
	while (start > 0 && _is_cpp_ident_char(p_txt[start - 1])) {
		start--;
	}
	return (end > start) ? p_txt.substr(start, end - start) : String();
}

void _analyze_cpp_context_at(const String& p_txt, int p_target_pos, int& r_stmt_start,
	int& r_outer_open_paren, String& r_outer_call_name, String& r_enclosing_fn_name,
	int& r_enclosing_block_open, int& r_enclosing_type_open)
{
	r_stmt_start = 0;
	r_outer_open_paren = -1;
	r_outer_call_name = String();
	r_enclosing_fn_name = String();
	r_enclosing_block_open = -1;
	r_enclosing_type_open = -1;

	const int lim = CLAMP(p_target_pos, 0, p_txt.length());
	Vector<int> brace_stack;
	Vector<String> brace_fn_names;
	Vector<bool> brace_is_type;
	Vector<int> stmt_parens;
	int last_top_paren_open = -1;
	int last_top_paren_close = -1;

	int i = 0;
	while (i < lim) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		char32_t c = p_txt[i];
		if (c == '(') {
			stmt_parens.push_back(i);
		} else if (c == ')') {
			if (!stmt_parens.is_empty()) {
				int popped_open = stmt_parens[stmt_parens.size() - 1];
				stmt_parens.remove_at(stmt_parens.size() - 1);
				if (stmt_parens.is_empty()) {
					last_top_paren_open = popped_open;
					last_top_paren_close = i;
				}
			}
		} else if (c == '{') {
			String fn_name;
			bool is_type_decl = false;
			{
				String prev_tok;
				int ti = r_stmt_start;
				while (ti < i) {
					int nti = _skip_cpp_comment_or_literal(p_txt, ti);
					if (nti != ti) {
						ti = nti;
						continue;
					}
					if (_is_cpp_ident_char(p_txt[ti])) {
						int ts = ti;
						while (ti < i && _is_cpp_ident_char(p_txt[ti])) {
							ti++;
						}
						String tok = p_txt.substr(ts, ti - ts);
						if ((tok == "class" || tok == "struct") && prev_tok != "enum") {
							is_type_decl = true;
							break;
						}
						prev_tok = tok;
						continue;
					}
					ti++;
				}
			}
			if (!is_type_decl && last_top_paren_open >= r_stmt_start &&
				last_top_paren_close > last_top_paren_open) {
				String cand = _extract_trailing_cpp_ident(p_txt, last_top_paren_open);
				if (!cand.is_empty() && cand != "if" && cand != "for" && cand != "while" &&
					cand != "switch" && cand != "catch") {
					fn_name = cand;
				}
			}
			brace_stack.push_back(i);
			brace_fn_names.push_back(fn_name);
			brace_is_type.push_back(is_type_decl);
			stmt_parens.clear();
			last_top_paren_open = -1;
			last_top_paren_close = -1;
			r_stmt_start = i + 1;
		} else if (c == '}') {
			if (!brace_stack.is_empty()) {
				brace_stack.remove_at(brace_stack.size() - 1);
				brace_fn_names.remove_at(brace_fn_names.size() - 1);
				brace_is_type.remove_at(brace_is_type.size() - 1);
			}
			stmt_parens.clear();
			last_top_paren_open = -1;
			last_top_paren_close = -1;
			r_stmt_start = i + 1;
		} else if (c == ';' && stmt_parens.is_empty()) {
			last_top_paren_open = -1;
			last_top_paren_close = -1;
			r_stmt_start = i + 1;
		}
		i++;
	}

	if (!stmt_parens.is_empty()) {
		r_outer_open_paren = stmt_parens[0];
		r_outer_call_name = _extract_trailing_cpp_ident(p_txt, r_outer_open_paren);
	}
	if (!brace_stack.is_empty()) {
		r_enclosing_block_open = brace_stack[brace_stack.size() - 1];
		for (int b = brace_stack.size() - 1; b >= 0; b--) {
			if (r_enclosing_fn_name.is_empty() && !brace_fn_names[b].is_empty()) {
				r_enclosing_fn_name = brace_fn_names[b];
			}
			if (r_enclosing_type_open < 0 && brace_is_type[b]) {
				r_enclosing_type_open = brace_stack[b];
			}
		}
	}
}

int _find_cpp_stmt_semicolon(const String& p_txt, int p_from_idx)
{
	const int n = p_txt.length();
	int depth = 0;
	int i = MAX(0, p_from_idx);
	while (i < n) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		char32_t c = p_txt[i];
		if (c == '(' || c == '[' || c == '{') {
			depth++;
		} else if (c == ')' || c == ']' || c == '}') {
			if (depth == 0 && c == '}') {
				return -1;
			}
			if (depth > 0) {
				depth--;
			}
		} else if (c == ';' && depth == 0) {
			return i;
		}
		i++;
	}
	return -1;
}

String _cpp_line_indent_at(const String& p_txt, int p_idx)
{
	int ls = CLAMP(p_idx, 0, p_txt.length());
	while (ls > 0 && p_txt[ls - 1] != '\n') {
		ls--;
	}
	int le = ls;
	while (le < p_txt.length() && (p_txt[le] == ' ' || p_txt[le] == '\t')) {
		le++;
	}
	return p_txt.substr(ls, le - ls);
}

String _extract_tail_field_ident(const String& p_expr)
{
	String s = p_expr.strip_edges();
	int end = s.length();
	int start = end;
	while (start > 0 && _is_cpp_ident_char(s[start - 1])) {
		start--;
	}
	if (start == end) {
		return String();
	}
	for (int i = 0; i < start; i++) {
		char32_t c = s[i];
		if (!_is_cpp_ident_char(c) && c != '.' && c != '-' && c != '>' && c != ' ' && c != '\t') {
			return String();
		}
	}
	return s.substr(start, end - start);
}

bool _try_rewrite_best_vec_ctor_in_range(String& r_txt, int p_start, int p_end, bool p_is_3d,
	const Vector3& p_old_pos, const Vector3& p_new_pos, bool p_allow_all_symbolic,
	int* r_edit_offset, float* r_best_score = nullptr)
{
	const int n = r_txt.length();
	const int lo = CLAMP(p_start, 0, n);
	const int hi = CLAMP(p_end, lo, n);
	const int dim = p_is_3d ? 3 : 2;
	const float tol = p_is_3d ? 0.38f : 2.8f;

	int best_open = -1;
	int best_close = -1;
	Vector<Pair<int, int>> best_args;
	float best_score = 1e18f;

	int i = lo;
	while (i < hi) {
		int next_i = _skip_cpp_comment_or_literal(r_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (_is_cpp_ident_char(r_txt[i])) {
			int id_start = i;
			while (i < hi && _is_cpp_ident_char(r_txt[i])) {
				i++;
			}
			String tok = r_txt.substr(id_start, i - id_start);
			bool is_vec_ctor =
				p_is_3d ? (tok == "Vector3") : (tok == "Point2" || tok == "Vector2");
			if (!is_vec_ctor) {
				continue;
			}
			int p = i;
			while (p < hi && r_txt[p] <= 32) {
				p++;
			}
			if (p >= hi || r_txt[p] != '(') {
				continue;
			}
			int close_p = _find_matching_cpp_delim(r_txt, p, '(', ')');
			if (close_p < 0 || close_p > hi) {
				continue;
			}
			Vector<Pair<int, int>> args;
			_split_cpp_call_args(r_txt, p, close_p, args);

			int lit_cnt = 0;
			float err_sq = 0.0f;
			bool mismatch = false;
			if (args.is_empty()) {
				lit_cnt = dim;
				for (int k = 0; k < dim; k++) {
					float d = Math::abs(p_old_pos[k]);
					if (d > tol) {
						mismatch = true;
						break;
					}
					err_sq += d * d;
				}
			} else if (args.size() == dim) {
				for (int k = 0; k < dim; k++) {
					String expr = r_txt.substr(args[k].first, args[k].second - args[k].first);
					float lv = 0.0f;
					if (_try_parse_cpp_float_literal(expr, lv)) {
						float d = Math::abs(lv - p_old_pos[k]);
						if (d > tol) {
							mismatch = true;
							break;
						}
						lit_cnt++;
						err_sq += d * d;
					}
				}
			} else {
				mismatch = true;
			}

			if (!mismatch && (lit_cnt > 0 || p_allow_all_symbolic)) {
				float score = err_sq + (float)(dim - lit_cnt) * 0.25f;
				if (score < best_score) {
					best_score = score;
					best_open = p;
					best_close = close_p;
					best_args = args;
				}
			}
			i = close_p + 1;
			continue;
		}
		i++;
	}

	if (best_open < 0) {
		return false;
	}
	if (r_best_score) {
		*r_best_score = best_score;
	}
	if (r_edit_offset) {
		*r_edit_offset = best_open;
	}

	if (best_args.is_empty()) {
		String inside = _format_cpp_float(p_new_pos.x, p_is_3d) + ", " +
						_format_cpp_float(p_new_pos.y, p_is_3d);
		if (p_is_3d) {
			inside += ", " + _format_cpp_float(p_new_pos.z, true);
		}
		r_txt = r_txt.substr(0, best_open + 1) + inside + r_txt.substr(best_close);
		return true;
	}

	const float eps = p_is_3d ? 0.0005f : 0.01f;
	for (int k = dim - 1; k >= 0; k--) {
		float lv = 0.0f;
		String cur_expr = r_txt.substr(best_args[k].first, best_args[k].second - best_args[k].first);
		bool is_lit = _try_parse_cpp_float_literal(cur_expr, lv);
		bool axis_changed = Math::abs(p_new_pos[k] - p_old_pos[k]) > eps ||
							(is_lit && Math::abs(p_new_pos[k] - lv) > eps);
		if (axis_changed) {
			String rep = _format_cpp_float(p_new_pos[k], p_is_3d);
			r_txt = r_txt.substr(0, best_args[k].first) + rep + r_txt.substr(best_args[k].second);
		}
	}
	return true;
}

bool _try_rewrite_color_ctor_in_range(String& r_txt, int p_start, int p_end,
	const Color& p_old_col, const Color& p_new_col, bool p_require_old_match, int* r_edit_offset)
{
	const int n = r_txt.length();
	const int lo = CLAMP(p_start, 0, n);
	const int hi = CLAMP(p_end, lo, n);

	int best_open = -1;
	Vector<Pair<int, int>> best_args;
	float best_err = 1e18f;
	int first_open = -1;
	Vector<Pair<int, int>> first_args;

	int i = lo;
	while (i < hi) {
		int next_i = _skip_cpp_comment_or_literal(r_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (_is_cpp_ident_char(r_txt[i])) {
			int id_start = i;
			while (i < hi && _is_cpp_ident_char(r_txt[i])) {
				i++;
			}
			if (r_txt.substr(id_start, i - id_start) != "Color") {
				continue;
			}
			int p = i;
			while (p < hi && r_txt[p] <= 32) {
				p++;
			}
			if (p >= hi || r_txt[p] != '(') {
				continue;
			}
			int close_p = _find_matching_cpp_delim(r_txt, p, '(', ')');
			if (close_p < 0 || close_p > hi) {
				continue;
			}
			Vector<Pair<int, int>> args;
			_split_cpp_call_args(r_txt, p, close_p, args);
			if (args.size() == 3 || args.size() == 4) {
				if (first_open < 0) {
					first_open = p;
					first_args = args;
				}
				float cr = 0.0f, cg = 0.0f, cb = 0.0f;
				if (_try_parse_cpp_float_literal(
						r_txt.substr(args[0].first, args[0].second - args[0].first), cr) &&
					_try_parse_cpp_float_literal(
						r_txt.substr(args[1].first, args[1].second - args[1].first), cg) &&
					_try_parse_cpp_float_literal(
						r_txt.substr(args[2].first, args[2].second - args[2].first), cb)) {
					float dr = Math::abs(cr - p_old_col.r);
					float dg = Math::abs(cg - p_old_col.g);
					float db = Math::abs(cb - p_old_col.b);
					if (dr <= 0.22f && dg <= 0.22f && db <= 0.22f) {
						float err = dr * dr + dg * dg + db * db;
						if (err < best_err) {
							best_err = err;
							best_open = p;
							best_args = args;
						}
					}
				}
			}
			i = close_p + 1;
			continue;
		}
		i++;
	}

	if (best_open < 0) {
		if (p_require_old_match || first_open < 0) {
			return false;
		}
		best_open = first_open;
		best_args = first_args;
	}

	if (r_edit_offset) {
		*r_edit_offset = best_open;
	}
	const float comps[3] = { p_new_col.r, p_new_col.g, p_new_col.b };
	for (int k = 2; k >= 0; k--) {
		String rep = _format_cpp_color_comp(comps[k]);
		r_txt = r_txt.substr(0, best_args[k].first) + rep + r_txt.substr(best_args[k].second);
	}
	return true;
}

bool _write_updated_cpp_file(const String& p_path, const String& p_txt)
{
	Ref<FileAccess> fa = FileAccess::open(p_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return false;
	}
	fa->store_string(p_txt);
	fa->close();
	return true;
}

bool _rewrite_indirect_cpp_vec_var(String& r_txt, const String& p_tail_ident, bool p_is_3d,
	const Vector3& p_old_pos, const Vector3& p_new_pos, int* r_edit_offset)
{
	if (p_tail_ident.is_empty()) {
		return false;
	}
	Vector<int> id_hits;
	_find_cpp_ident_hits(r_txt, p_tail_ident, id_hits);
	bool any_updated = false;
	for (int h = id_hits.size() - 1; h >= 0; h--) {
		int p = id_hits[h] + p_tail_ident.length();
		while (p < r_txt.length() && r_txt[p] <= 32) {
			p++;
		}
		if (p >= r_txt.length() || r_txt[p] != '=' ||
			(p + 1 < r_txt.length() && r_txt[p + 1] == '=')) {
			continue;
		}
		int semi = _find_cpp_stmt_semicolon(r_txt, p + 1);
		if (semi < 0) {
			continue;
		}
		int edit_off = -1;
		if (_try_rewrite_best_vec_ctor_in_range(
				r_txt, p + 1, semi, p_is_3d, p_old_pos, p_new_pos, true, &edit_off)) {
			if (r_edit_offset) {
				*r_edit_offset = edit_off;
			}
			any_updated = true;
		}
	}
	return any_updated;
}

bool sync_cpp_node_position_in_project(const String& p_project_dir, const String& p_open_file_path,
	const String& p_node_name, bool p_is_3d, const Vector3& p_old_local, const Vector3& p_new_local,
	const Vector3& p_old_global, const Vector3& p_new_global, String* r_mod_file, int* r_mod_line)
{
	if (p_project_dir.is_empty() || p_node_name.is_empty() || p_node_name.begins_with("@")) {
		return false;
	}
	Vector<String> cpp_files;
	_collect_project_cpp_files(p_project_dir, p_open_file_path, cpp_files);
	if (cpp_files.is_empty()) {
		return false;
	}

	String base_unindexed;
	String base_prefix;
	int us_pos = p_node_name.rfind("_");
	if (us_pos >= 3) {
		bool suffix_digits = (us_pos + 1 < p_node_name.length());
		for (int k = us_pos + 1; k < p_node_name.length(); k++) {
			if (p_node_name[k] < '0' || p_node_name[k] > '9') {
				suffix_digits = false;
				break;
			}
		}
		if (suffix_digits) {
			base_unindexed = p_node_name.substr(0, us_pos);
			base_prefix = p_node_name.substr(0, us_pos + 1);
		}
	}

	const String new_local_ctor =
		p_is_3d ? vformat("Vector3(%s, %s, %s)", _format_cpp_float(p_new_local.x, true),
					  _format_cpp_float(p_new_local.y, true), _format_cpp_float(p_new_local.z, true))
				: vformat("Point2(%s, %s)", _format_cpp_float(p_new_local.x, false),
					  _format_cpp_float(p_new_local.y, false));

	for (int pass = 0; pass < 3; pass++) {
		if (pass == 1 && base_unindexed.is_empty()) {
			continue;
		}
		if (pass == 2 && base_prefix.is_empty()) {
			break;
		}
		const String target_lit =
			(pass == 0) ? p_node_name : ((pass == 1) ? base_unindexed : base_prefix);
		const bool is_pref = (pass == 2);
		for (int f = 0; f < cpp_files.size(); f++) {
			Error err = OK;
			String txt = FileAccess::get_file_as_string(cpp_files[f], &err);
			if (err != OK || txt.is_empty()) {
				continue;
			}
			Vector<int> lit_hits;
			_find_cpp_string_literal_hits(txt, target_lit, is_pref, lit_hits);
			if (lit_hits.is_empty()) {
				continue;
			}

			for (int h = 0; h < lit_hits.size(); h++) {
				int hit_pos = lit_hits[h];
				int stmt_start = 0;
				int outer_open_paren = -1;
				String outer_call;
				String enclosing_fn;
				int enclosing_block_open = -1;
				int enclosing_type_open = -1;
				_analyze_cpp_context_at(txt, hit_pos, stmt_start, outer_open_paren, outer_call,
					enclosing_fn, enclosing_block_open, enclosing_type_open);
				if (outer_open_paren < 0) {
					continue;
				}
				int outer_close_paren =
					_find_matching_cpp_delim(txt, outer_open_paren, '(', ')');
				if (outer_close_paren < 0) {
					continue;
				}
				int stmt_semi = _find_cpp_stmt_semicolon(txt, outer_close_paren + 1);

				// Pattern A: set_name("NodeName")
				if (outer_call == "set_name") {
					String lhs = txt.substr(stmt_start, outer_open_paren - stmt_start).strip_edges();
					String recv;
					String op;
					if (lhs.ends_with("->set_name")) {
						recv = lhs.substr(0, lhs.length() - 10).strip_edges();
						op = "->";
					} else if (lhs.ends_with(".set_name")) {
						recv = lhs.substr(0, lhs.length() - 9).strip_edges();
						op = ".";
					}

					if (!recv.is_empty() && stmt_semi > 0) {
						int block_end = (enclosing_block_open >= 0)
											? _find_matching_cpp_delim(txt, enclosing_block_open, '{', '}')
											: txt.length();
						if (block_end < 0) {
							block_end = txt.length();
						}
						int scan_end = MIN(block_end, stmt_semi + 2600);
						const char* setters[3] = {
							"set_position", "set_global_position", "look_at_from_position"
						};
						bool found_any_setter = false;
						for (int s = 0; s < 3; s++) {
							String prefix = recv + op + setters[s];
							int search_from = stmt_semi + 1;
							while (search_from < scan_end) {
								int pos_idx = txt.find(prefix, search_from);
								if (pos_idx < 0 || pos_idx >= scan_end) {
									break;
								}
								if (pos_idx > 0 && _is_cpp_ident_char(txt[pos_idx - 1])) {
									search_from = pos_idx + prefix.length();
									continue;
								}
								int p = pos_idx + prefix.length();
								while (p < scan_end && txt[p] <= 32) {
									p++;
								}
								if (p >= scan_end || txt[p] != '(') {
									search_from = p;
									continue;
								}
								int cp = _find_matching_cpp_delim(txt, p, '(', ')');
								if (cp < 0) {
									break;
								}
								found_any_setter = true;
								Vector<Pair<int, int>> sargs;
								_split_cpp_call_args(txt, p, cp, sargs);
								if (!sargs.is_empty()) {
									const bool is_glob = (s == 1);
									const Vector3& told = is_glob ? p_old_global : p_old_local;
									const Vector3& tnew = is_glob ? p_new_global : p_new_local;
									int edit_off = -1;
									if (_try_rewrite_best_vec_ctor_in_range(txt, sargs[0].first,
											sargs[0].second, p_is_3d, told, tnew, true, &edit_off)) {
										if (_write_updated_cpp_file(cpp_files[f], txt)) {
											if (r_mod_file) *r_mod_file = cpp_files[f];
											if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
											return true;
										}
									}
									String arg0 = txt.substr(
										sargs[0].first, sargs[0].second - sargs[0].first);
									String tail = _extract_tail_field_ident(arg0);
									if (!tail.is_empty() &&
										_rewrite_indirect_cpp_vec_var(
											txt, tail, p_is_3d, told, tnew, &edit_off)) {
										if (_write_updated_cpp_file(cpp_files[f], txt)) {
											if (r_mod_file) *r_mod_file = cpp_files[f];
											if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
											return true;
										}
									}
								}
								search_from = cp + 1;
							}
						}
						if (!found_any_setter && pass == 0) {
							String indent = _cpp_line_indent_at(txt, stmt_start);
							String ins = "\n" + indent + recv + op + "set_position(" + new_local_ctor + ");";
							txt = txt.substr(0, stmt_semi + 1) + ins + txt.substr(stmt_semi + 1);
							if (_write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, stmt_semi + 2);
								return true;
							}
						}
					} else if (recv.is_empty() && enclosing_type_open >= 0 && stmt_semi > 0) {
						// Unqualified set_name("...") inside a C++ Node subclass body (e.g. DefenderShip)
						int type_close =
							_find_matching_cpp_delim(txt, enclosing_type_open, '{', '}');
						if (type_close > enclosing_type_open) {
							Vector<int> sp_hits;
							_find_cpp_ident_hits(txt, "set_position", sp_hits);
							bool updated_in_type = false;
							int last_edit_off = stmt_semi;
							for (int k = sp_hits.size() - 1; k >= 0; k--) {
								int pos_idx = sp_hits[k];
								if (pos_idx < enclosing_type_open || pos_idx >= type_close) {
									continue;
								}
								int p = pos_idx + 12;
								while (p < type_close && txt[p] <= 32) {
									p++;
								}
								if (p >= type_close || txt[p] != '(') {
									continue;
								}
								int cp = _find_matching_cpp_delim(txt, p, '(', ')');
								if (cp < 0 || cp > type_close) {
									continue;
								}
								int edit_off = -1;
								if (_try_rewrite_best_vec_ctor_in_range(txt, p + 1, cp, p_is_3d,
										p_old_local, p_new_local, true, &edit_off)) {
									updated_in_type = true;
									last_edit_off = edit_off;
								}
							}
							if (!updated_in_type && pass == 0) {
								String indent = _cpp_line_indent_at(txt, stmt_start);
								String ins = "\n" + indent + "set_position(" + new_local_ctor + ");";
								txt = txt.substr(0, stmt_semi + 1) + ins + txt.substr(stmt_semi + 1);
								updated_in_type = true;
								last_edit_off = stmt_semi + 2;
							}
							if (updated_in_type && _write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, last_edit_off);
								return true;
							}
						}
					}
				} else if (!outer_call.is_empty()) {
					// Pattern B: Builder/helper call taking "NodeName" alongside Vector3/Point2
					Vector<Pair<int, int>> cargs;
					_split_cpp_call_args(txt, outer_open_paren, outer_close_paren, cargs);
					int vec_arg_cnt = 0;
					for (int a = 0; a < cargs.size(); a++) {
						String as = txt.substr(cargs[a].first, cargs[a].second - cargs[a].first);
						if ((p_is_3d && as.begins_with("Vector3")) ||
							(!p_is_3d && (as.begins_with("Point2") || as.begins_with("Vector2")))) {
							vec_arg_cnt++;
						}
					}
					bool allow_sym = (vec_arg_cnt == 1 && outer_call != "add_box_mesh");
					int edit_off = -1;
					if (_try_rewrite_best_vec_ctor_in_range(txt, hit_pos, outer_close_paren, p_is_3d,
							p_old_local, p_new_local, allow_sym, &edit_off) ||
						_try_rewrite_best_vec_ctor_in_range(txt, hit_pos, outer_close_paren, p_is_3d,
							p_old_global, p_new_global, allow_sym, &edit_off)) {
						if (_write_updated_cpp_file(cpp_files[f], txt)) {
							if (r_mod_file) *r_mod_file = cpp_files[f];
							if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
							return true;
						}
					}
					if (p_is_3d && outer_call == "add_box_mesh" && cargs.size() == 4 &&
						p_old_local.length() <= 0.38f) {
						txt = txt.substr(0, outer_close_paren) + ", " + new_local_ctor +
							  txt.substr(outer_close_paren);
						if (_write_updated_cpp_file(cpp_files[f], txt)) {
							if (r_mod_file) *r_mod_file = cpp_files[f];
							if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, outer_close_paren);
							return true;
						}
					}
				}

				// Pattern C: Factory helper function creating multiple instances (e.g. add_collectible_orb, add_rigid_crate, add_checkpoint)
				if (!enclosing_fn.is_empty() && enclosing_fn != "voltaire_game_init") {
					Vector<int> fn_hits;
					_find_cpp_ident_hits(txt, enclosing_fn, fn_hits);
					int best_call_idx = -1;
					float best_call_score = 1e18f;
					int best_call_open = -1;
					int best_call_close = -1;
					for (int c = 0; c < fn_hits.size(); c++) {
						int p = fn_hits[c] + enclosing_fn.length();
						while (p < txt.length() && txt[p] <= 32) {
							p++;
						}
						if (p >= txt.length() || txt[p] != '(') {
							continue;
						}
						int cp = _find_matching_cpp_delim(txt, p, '(', ')');
						if (cp < 0) {
							continue;
						}
						int after = cp + 1;
						while (after < txt.length() && txt[after] <= 32) {
							after++;
						}
						if (after < txt.length() && txt[after] == '{') {
							continue; // Skip the helper function definition itself
						}
						String probe = txt;
						float sc = 1e18f;
						int dummy_off = -1;
						if (_try_rewrite_best_vec_ctor_in_range(
								probe, p + 1, cp, p_is_3d, p_old_local, p_new_local, false, &dummy_off, &sc)) {
							if (sc < best_call_score) {
								best_call_score = sc;
								best_call_idx = c;
								best_call_open = p;
								best_call_close = cp;
							}
						}
					}
					if (best_call_idx >= 0) {
						int edit_off = -1;
						if (_try_rewrite_best_vec_ctor_in_range(txt, best_call_open + 1,
								best_call_close, p_is_3d, p_old_local, p_new_local, false, &edit_off)) {
							if (_write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
								return true;
							}
						}
					}
				}
			}
		}
	}
	return false;
}

bool _try_update_material_ident_color(String& r_txt, const String& p_mat_tail,
	const Color& p_old_col, const Color& p_new_col, bool p_require_old_match, int* r_edit_offset)
{
	if (p_mat_tail.is_empty()) {
		return false;
	}
	Vector<int> hits;
	_find_cpp_ident_hits(r_txt, p_mat_tail, hits);
	for (int h = 0; h < hits.size(); h++) {
		int p = hits[h] + p_mat_tail.length();
		while (p < r_txt.length() && r_txt[p] <= 32) {
			p++;
		}
		bool is_assign =
			(p < r_txt.length() && r_txt[p] == '=' && (p + 1 >= r_txt.length() || r_txt[p + 1] != '='));
		bool is_albedo = r_txt.substr(p, 13).begins_with("->set_albedo(") ||
						 r_txt.substr(p, 12).begins_with(".set_albedo(");
		if (!is_assign && !is_albedo) {
			continue;
		}
		int semi = _find_cpp_stmt_semicolon(r_txt, p);
		if (semi < 0) {
			continue;
		}
		if (_try_rewrite_color_ctor_in_range(
				r_txt, p, semi, p_old_col, p_new_col, p_require_old_match, r_edit_offset)) {
			return true;
		}
	}
	return false;
}

bool sync_cpp_node_color_in_project(const String& p_project_dir, const String& p_open_file_path,
	const String& p_node_name, bool p_is_3d, const Vector3& p_node_local_pos,
	const Color& p_old_col, const Color& p_new_col, String* r_mod_file, int* r_mod_line)
{
	if (p_project_dir.is_empty() || p_node_name.is_empty() || p_node_name.begins_with("@")) {
		return false;
	}
	Vector<String> cpp_files;
	_collect_project_cpp_files(p_project_dir, p_open_file_path, cpp_files);
	if (cpp_files.is_empty()) {
		return false;
	}

	const String new_col_ctor = vformat("Color(%s, %s, %s, 1.0f)",
		_format_cpp_color_comp(p_new_col.r), _format_cpp_color_comp(p_new_col.g),
		_format_cpp_color_comp(p_new_col.b));

	for (int f = 0; f < cpp_files.size(); f++) {
		Error err = OK;
		String txt = FileAccess::get_file_as_string(cpp_files[f], &err);
		if (err != OK || txt.is_empty()) {
			continue;
		}
		Vector<int> lit_hits;
		_find_cpp_string_literal_hits(txt, p_node_name, false, lit_hits);
		if (lit_hits.is_empty()) {
			int us = p_node_name.rfind("_");
			if (us >= 3 && us + 1 < p_node_name.length()) {
				bool digs = true;
				for (int k = us + 1; k < p_node_name.length(); k++) {
					if (p_node_name[k] < '0' || p_node_name[k] > '9') {
						digs = false;
						break;
					}
				}
				if (digs) {
					_find_cpp_string_literal_hits(txt, p_node_name.substr(0, us), false, lit_hits);
				}
			}
		}
		if (lit_hits.is_empty()) {
			continue;
		}

		for (int h = 0; h < lit_hits.size(); h++) {
			int hit_pos = lit_hits[h];
			int stmt_start = 0;
			int outer_open_paren = -1;
			String outer_call;
			String enclosing_fn;
			int enclosing_block_open = -1;
			int enclosing_type_open = -1;
			_analyze_cpp_context_at(txt, hit_pos, stmt_start, outer_open_paren, outer_call,
				enclosing_fn, enclosing_block_open, enclosing_type_open);
			if (outer_open_paren < 0) {
				continue;
			}
			int outer_close_paren =
				_find_matching_cpp_delim(txt, outer_open_paren, '(', ')');
			if (outer_close_paren < 0) {
				continue;
			}
			int stmt_semi = _find_cpp_stmt_semicolon(txt, outer_close_paren + 1);

			if (outer_call != "set_name" && !outer_call.is_empty()) {
				int edit_off = -1;
				if (_try_rewrite_color_ctor_in_range(txt, outer_open_paren, outer_close_paren,
						p_old_col, p_new_col, false, &edit_off)) {
					if (_write_updated_cpp_file(cpp_files[f], txt)) {
						if (r_mod_file) *r_mod_file = cpp_files[f];
						if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
						return true;
					}
				}
				Vector<Pair<int, int>> cargs;
				_split_cpp_call_args(txt, outer_open_paren, outer_close_paren, cargs);
				for (int req = 1; req >= 0; req--) {
					for (int a = 0; a < cargs.size(); a++) {
						if (cargs[a].first <= hit_pos) {
							continue;
						}
						String tail = _extract_tail_field_ident(
							txt.substr(cargs[a].first, cargs[a].second - cargs[a].first));
						if (!tail.is_empty() &&
							_try_update_material_ident_color(
								txt, tail, p_old_col, p_new_col, req == 1, &edit_off)) {
							if (_write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
								return true;
							}
						}
					}
				}
			} else if (outer_call == "set_name" && stmt_semi > 0) {
				String lhs = txt.substr(stmt_start, outer_open_paren - stmt_start).strip_edges();
				String recv;
				String op;
				if (lhs.ends_with("->set_name")) {
					recv = lhs.substr(0, lhs.length() - 10).strip_edges();
					op = "->";
				} else if (lhs.ends_with(".set_name")) {
					recv = lhs.substr(0, lhs.length() - 9).strip_edges();
					op = ".";
				}

				if (!recv.is_empty()) {
					int block_end = (enclosing_block_open >= 0)
										? _find_matching_cpp_delim(txt, enclosing_block_open, '{', '}')
										: txt.length();
					if (block_end < 0) {
						block_end = txt.length();
					}
					int scan_end = MIN(block_end, stmt_semi + 1500);
					const char* csetters[3] = { "set_color", "set_self_modulate", "set_modulate" };
					for (int s = 0; s < 3; s++) {
						String pref = recv + op + csetters[s];
						int idx = txt.find(pref, stmt_semi + 1);
						if (idx >= 0 && idx < scan_end) {
							int semi = _find_cpp_stmt_semicolon(txt, idx);
							int edit_off = -1;
							if (semi > idx &&
								_try_rewrite_color_ctor_in_range(
									txt, idx, semi, p_old_col, p_new_col, false, &edit_off)) {
								if (_write_updated_cpp_file(cpp_files[f], txt)) {
									if (r_mod_file) *r_mod_file = cpp_files[f];
									if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
									return true;
								}
							}
						}
					}
					String mat_ov_pref = recv + op + "set_material_override";
					int mov_idx = txt.find(mat_ov_pref, stmt_semi + 1);
					if (mov_idx >= 0 && mov_idx < scan_end) {
						int p = mov_idx + mat_ov_pref.length();
						while (p < scan_end && txt[p] <= 32) {
							p++;
						}
						if (p < scan_end && txt[p] == '(') {
							int cp = _find_matching_cpp_delim(txt, p, '(', ')');
							if (cp > p) {
								String tail = _extract_tail_field_ident(txt.substr(p + 1, cp - p - 1));
								int edit_off = -1;
								if (!tail.is_empty() &&
									_try_update_material_ident_color(
										txt, tail, p_old_col, p_new_col, false, &edit_off)) {
									if (_write_updated_cpp_file(cpp_files[f], txt)) {
										if (r_mod_file) *r_mod_file = cpp_files[f];
										if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
										return true;
									}
								}
							}
						}
					}
					// Check nearby sub-block material Color(...) matching old_col (e.g. RunnerCharacter3D -> player_body_mat)
					int nearby_off = -1;
					if (p_is_3d &&
						_try_rewrite_color_ctor_in_range(
							txt, stmt_semi + 1, MIN(block_end, stmt_semi + 950), p_old_col,
							p_new_col, true, &nearby_off)) {
						if (_write_updated_cpp_file(cpp_files[f], txt)) {
							if (r_mod_file) *r_mod_file = cpp_files[f];
							if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, nearby_off);
							return true;
						}
					}
				} else if (enclosing_type_open >= 0) {
					int type_close = _find_matching_cpp_delim(txt, enclosing_type_open, '{', '}');
					if (type_close > enclosing_type_open) {
						const char* csetters[3] = { "set_color", "set_self_modulate", "set_modulate" };
						for (int s = 0; s < 3; s++) {
							Vector<int> chits;
							_find_cpp_ident_hits(txt, csetters[s], chits);
							for (int k = 0; k < chits.size(); k++) {
								if (chits[k] >= enclosing_type_open && chits[k] < type_close) {
									int semi = _find_cpp_stmt_semicolon(txt, chits[k]);
									int edit_off = -1;
									if (semi > chits[k] &&
										_try_rewrite_color_ctor_in_range(
											txt, chits[k], semi, p_old_col, p_new_col, false, &edit_off)) {
										if (_write_updated_cpp_file(cpp_files[f], txt)) {
											if (r_mod_file) *r_mod_file = cpp_files[f];
											if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
											return true;
										}
									}
								}
							}
						}
					}
				}

				// Factory function callsite material match (e.g. add_rigid_crate / add_collectible_orb)
				if (!enclosing_fn.is_empty() && enclosing_fn != "voltaire_game_init") {
					Vector<int> fn_hits;
					_find_cpp_ident_hits(txt, enclosing_fn, fn_hits);
					for (int c = 0; c < fn_hits.size(); c++) {
						int p = fn_hits[c] + enclosing_fn.length();
						while (p < txt.length() && txt[p] <= 32) {
							p++;
						}
						if (p >= txt.length() || txt[p] != '(') {
							continue;
						}
						int cp = _find_matching_cpp_delim(txt, p, '(', ')');
						if (cp < 0) {
							continue;
						}
						int after = cp + 1;
						while (after < txt.length() && txt[after] <= 32) {
							after++;
						}
						if (after < txt.length() && txt[after] == '{') {
							continue;
						}
						String probe = txt;
						if (_try_rewrite_best_vec_ctor_in_range(probe, p + 1, cp, p_is_3d,
								p_node_local_pos, p_node_local_pos, false, nullptr)) {
							Vector<Pair<int, int>> fargs;
							_split_cpp_call_args(txt, p, cp, fargs);
							int edit_off = -1;
							for (int a = 0; a < fargs.size(); a++) {
								String tail = _extract_tail_field_ident(
									txt.substr(fargs[a].first, fargs[a].second - fargs[a].first));
								if (!tail.is_empty() &&
									_try_update_material_ident_color(
										txt, tail, p_old_col, p_new_col, false, &edit_off)) {
									if (_write_updated_cpp_file(cpp_files[f], txt)) {
										if (r_mod_file) *r_mod_file = cpp_files[f];
										if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
										return true;
									}
								}
							}
						}
					}
				}
				if (!p_is_3d) {
					// 2D CanvasItem without existing color call: insert set_self_modulate(Color(...))
					String indent = _cpp_line_indent_at(txt, stmt_start);
					String prefix = recv.is_empty() ? String() : (recv + op);
					String ins = "\n" + indent + prefix + "set_self_modulate(" + new_col_ctor + ");";
					txt = txt.substr(0, stmt_semi + 1) + ins + txt.substr(stmt_semi + 1);
					if (_write_updated_cpp_file(cpp_files[f], txt)) {
						if (r_mod_file) *r_mod_file = cpp_files[f];
						if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, stmt_semi + 2);
						return true;
					}
				}
			}
		}
	}
	return false;
}

} // namespace EditorSourceSync

#endif // TOOLS_ENABLED

/**************************************************************************/
/*  main_loop.cpp                                                         */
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

extern bool s_quit_requested;

/**************************************************************************/

#include <cstdio>

static PrintHandlerList* print_handler_list = nullptr;
static thread_local bool is_printing = false;

static void __print_fallback(const String& p_string, bool p_err, bool p_reentrance)
{
	if (p_reentrance) {
		fprintf(p_err ? stderr : stdout,
			"While attempting to print an error, another error was printed:\n");
	}

	fprintf(p_err ? stderr : stdout, "%s\n", p_string.utf8().get_data());
}

void add_print_handler(PrintHandlerList* p_handler)
{
	_global_lock();
	std::get<2>(*p_handler) = print_handler_list;
	print_handler_list = p_handler;
	_global_unlock();
}

void remove_print_handler(const PrintHandlerList* p_handler)
{
	_global_lock();

	PrintHandlerList* prev = nullptr;
	PrintHandlerList* l = print_handler_list;

	while (l) {
		if (l == p_handler) {
			if (prev) {
				std::get<2>(*prev) = std::get<2>(*l);
			}
			else {
				print_handler_list = static_cast<PrintHandlerList*>(std::get<2>(*l));
			}
			break;
		}
		prev = l;
		l = static_cast<PrintHandlerList*>(std::get<2>(*l));
	}
	// OS::print("print handler list is %p\n",print_handler_list);

	_global_unlock();
	ERR_FAIL_NULL(l);
}

void __print_line(const String& p_string)
{
	if (!CoreGlobals::print_line_enabled) {
		return;
	}

	if (!CoreGlobals::print_ready) {
		__print_fallback(p_string, false, false);
		return;
	}

	if (is_printing) {
		__print_fallback(p_string, false, true);
		return;
	}

	is_printing = true;

	OS::print("%s\n", p_string.utf8().get_data());

	_global_lock();
	PrintHandlerList* l = print_handler_list;
	while (l) {
		std::get<0>(*l)(std::get<1>(*l), p_string, false, false);
		l = static_cast<PrintHandlerList*>(std::get<2>(*l));
	}

	_global_unlock();

	is_printing = false;
}

void __print_line_rich(const String& p_string)
{
	if (!CoreGlobals::print_line_enabled) {
		return;
	}

	// Convert a subset of BBCode tags to ANSI escape codes for correct display in the terminal.
	// Support of those ANSI escape codes varies across terminal emulators,
	// especially for italic and strikethrough.

	String output;
	int pos = 0;
	bool in_named_url = false;
	while (pos <= p_string.length()) {
		int brk_pos = p_string.find_char('[', pos);

		if (brk_pos < 0) {
			brk_pos = p_string.length();
		}

		String txt = brk_pos > pos ? p_string.substr(pos, brk_pos - pos) : "";
		if (brk_pos == p_string.length()) {
			output += txt;
			break;
		}

		int brk_end = p_string.find_char(']', brk_pos + 1);

		if (brk_end == -1) {
			txt += p_string.substr(brk_pos);
			output += txt;
			break;
		}
		pos = brk_end + 1;
		output += txt;

		String tag = p_string.substr(brk_pos + 1, brk_end - brk_pos - 1);
		if (tag == "b") {
			output += "\u001b[1m";
		}
		else if (tag == "/b") {
			output += "\u001b[22m";
		}
		else if (tag == "i") {
			output += "\u001b[3m";
		}
		else if (tag == "/i") {
			output += "\u001b[23m";
		}
		else if (tag == "u") {
			output += "\u001b[4m";
		}
		else if (tag == "/u") {
			output += "\u001b[24m";
		}
		else if (tag == "s") {
			output += "\u001b[9m";
		}
		else if (tag == "/s") {
			output += "\u001b[29m";
		}
		else if (tag == "indent") {
			output += "    ";
		}
		else if (tag == "/indent") {
			output += "";
		}
		else if (tag == "code") {
			output += "\u001b[2m";
		}
		else if (tag == "/code") {
			output += "\u001b[22m";
		}
		else if (tag.begins_with("url=")) {
			// Support named URLs using OSC 8 escape codes:
			// <https://gist.github.com/egmontkob/eb114294efbcd5adb1944c9f3cb5feda>
			in_named_url = true;
			const String url_link = tag.substr(strlen("url="));
			output += vformat("\u001b]8;;%s\u001b\\", url_link);
		}
		else if (tag == "url") {
			output += "";
		}
		else if (tag == "/url") {
			if (in_named_url) {
				output += "\u001b]8;;\u001b\\";
				in_named_url = false;
			}
			else {
				// While it's legal to close an URL that was never opened using OSC 8 escape codes,
				// it would result in the code being printed to unsupported terminal emulators
				// when using unnamed URLs.
				output += "";
			}
		}
		else if (tag == "center") {
			output += "\n\t\t\t";
		}
		else if (tag == "/center") {
			output += "";
		}
		else if (tag == "right") {
			output += "\n\t\t\t\t\t\t";
		}
		else if (tag == "/right") {
			output += "";
		}
		else if (tag.begins_with("color=")) {
			String color_name = tag.trim_prefix("color=");
			if (color_name == "black") {
				output += "\u001b[30m";
			}
			else if (color_name == "red") {
				output += "\u001b[91m";
			}
			else if (color_name == "green") {
				output += "\u001b[92m";
			}
			else if (color_name == "lime") {
				output += "\u001b[92m";
			}
			else if (color_name == "yellow") {
				output += "\u001b[93m";
			}
			else if (color_name == "blue") {
				output += "\u001b[94m";
			}
			else if (color_name == "magenta") {
				output += "\u001b[95m";
			}
			else if (color_name == "pink") {
				output += "\u001b[38;5;218m";
			}
			else if (color_name == "purple") {
				output += "\u001b[38;5;98m";
			}
			else if (color_name == "cyan") {
				output += "\u001b[96m";
			}
			else if (color_name == "white") {
				output += "\u001b[97m";
			}
			else if (color_name == "orange") {
				output += "\u001b[38;5;208m";
			}
			else if (color_name == "gray") {
				output += "\u001b[90m";
			}
			else {
				Color c = Color::from_string(color_name, Color());
				output += vformat("\u001b[38;2;%d;%d;%dm", c.r * 255, c.g * 255, c.b * 255);
			}
		}
		else if (tag == "/color") {
			output += "\u001b[39m";
		}
		else if (tag.begins_with("bgcolor=")) {
			String color_name = tag.trim_prefix("bgcolor=");
			if (color_name == "black") {
				output += "\u001b[40m";
			}
			else if (color_name == "red") {
				output += "\u001b[101m";
			}
			else if (color_name == "green") {
				output += "\u001b[102m";
			}
			else if (color_name == "lime") {
				output += "\u001b[102m";
			}
			else if (color_name == "yellow") {
				output += "\u001b[103m";
			}
			else if (color_name == "blue") {
				output += "\u001b[104m";
			}
			else if (color_name == "magenta") {
				output += "\u001b[105m";
			}
			else if (color_name == "pink") {
				output += "\u001b[48;5;218m";
			}
			else if (color_name == "purple") {
				output += "\u001b[48;5;98m";
			}
			else if (color_name == "cyan") {
				output += "\u001b[106m";
			}
			else if (color_name == "white") {
				output += "\u001b[107m";
			}
			else if (color_name == "orange") {
				output += "\u001b[48;5;208m";
			}
			else if (color_name == "gray") {
				output += "\u001b[100m";
			}
			else {
				Color c = Color::from_string(color_name, Color());
				output += vformat("\u001b[48;2;%d;%d;%dm", c.r * 255, c.g * 255, c.b * 255);
			}
		}
		else if (tag == "/bgcolor") {
			output += "\u001b[49m";
		}
		else if (tag.begins_with("fgcolor=")) {
			String color_name = tag.trim_prefix("fgcolor=");
			if (color_name == "black") {
				output += "\u001b[30;40m";
			}
			else if (color_name == "red") {
				output += "\u001b[91;101m";
			}
			else if (color_name == "green") {
				output += "\u001b[92;102m";
			}
			else if (color_name == "lime") {
				output += "\u001b[92;102m";
			}
			else if (color_name == "yellow") {
				output += "\u001b[93;103m";
			}
			else if (color_name == "blue") {
				output += "\u001b[94;104m";
			}
			else if (color_name == "magenta") {
				output += "\u001b[95;105m";
			}
			else if (color_name == "pink") {
				output += "\u001b[38;5;218;48;5;218m";
			}
			else if (color_name == "purple") {
				output += "\u001b[38;5;98;48;5;98m";
			}
			else if (color_name == "cyan") {
				output += "\u001b[96;106m";
			}
			else if (color_name == "white") {
				output += "\u001b[97;107m";
			}
			else if (color_name == "orange") {
				output += "\u001b[38;5;208;48;5;208m";
			}
			else if (color_name == "gray") {
				output += "\u001b[90;100m";
			}
			else {
				Color c = Color::from_string(color_name, Color());
				output += vformat("\u001b[38;2;%d;%d;%d;48;2;%d;%d;%dm", c.r * 255, c.g * 255,
					c.b * 255, c.r * 255, c.g * 255, c.b * 255);
			}
		}
		else if (tag == "/fgcolor") {
			output += "\u001b[39;49m";
		}
		else {
			output += "[";
			pos = brk_pos + 1;
		}
	}
	output += "\u001b[0m"; // Reset.

	if (!CoreGlobals::print_ready) {
		__print_fallback(output, false, false);
		return;
	}

	if (is_printing) {
		__print_fallback(output, false, true);
		return;
	}

	is_printing = true;

	OS::print_rich("%s\n", output.utf8().get_data());

	_global_lock();
	PrintHandlerList* l = print_handler_list;
	while (l) {
		std::get<0>(*l)(std::get<1>(*l), p_string, false, true);
		l = static_cast<PrintHandlerList*>(std::get<2>(*l));
	}

	_global_unlock();

	is_printing = false;
}

void print_raw(const String& p_string)
{
	if (!CoreGlobals::print_ready) {
		__print_fallback(p_string, false, false);
		return;
	}

	if (is_printing) {
		__print_fallback(p_string, true, true);
		return;
	}

	is_printing = true;

	OS::print("%s", p_string.utf8().get_data());

	is_printing = false;
}

void print_error(const String& p_string)
{
	if (!CoreGlobals::print_error_enabled) {
		return;
	}

	if (!CoreGlobals::print_ready) {
		__print_fallback(p_string, false, false);
		return;
	}

	if (is_printing) {
		__print_fallback(p_string, true, true);
		return;
	}

	is_printing = true;

	OS::printerr("%s\n", p_string.utf8().get_data());

	_global_lock();
	PrintHandlerList* l = print_handler_list;
	while (l) {
		std::get<0>(*l)(std::get<1>(*l), p_string, true, false);
		l = static_cast<PrintHandlerList*>(std::get<2>(*l));
	}

	_global_unlock();

	is_printing = false;
}

bool is_print_verbose_enabled() { return OS::is_stdout_verbose(); }

// string_builder.cpp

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

StringBuilder &StringBuilder::append(const String &p_string) {
	if (p_string.is_empty()) {
		return *this;
	}

	strings.push_back(p_string);
	appended_strings.push_back(-1);

	string_length += p_string.length();

	return *this;
}

StringBuilder &StringBuilder::append(const char *p_cstring) {
	int32_t len = strlen(p_cstring);

	c_strings.push_back(p_cstring);
	appended_strings.push_back(len);

	string_length += len;

	return *this;
}

String StringBuilder::as_string() const {
	if (string_length == 0) {
		return "";
	}

	String string;
	string.resize_uninitialized(string_length + 1);
	char32_t *buffer = string.ptrw();

	int current_position = 0;

	int godot_string_elem = 0;
	int c_string_elem = 0;

	for (uint32_t i = 0; i < appended_strings.size(); i++) {
		const int32_t str_len = appended_strings[i];

		if (str_len == -1) {
			// Godot string
			const String &s = strings[godot_string_elem];

			memcpy(buffer + current_position, s.ptr(), s.length() * sizeof(char32_t));

			current_position += s.length();

			godot_string_elem++;
		} else {
			const char *s = c_strings[c_string_elem];

			for (int32_t j = 0; j < str_len; j++) {
				buffer[current_position + j] = s[j];
			}

			current_position += str_len;

			c_string_elem++;
		}
	}
	buffer[current_position] = 0;

	return string;
}

// fuzzy_search.cpp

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

static const String boundary_chars = "/\\-_. ";

static bool _is_valid_interval(const Vector2i& p_interval)
{
	// Empty intervals are represented as (-1, -1).
	return p_interval.x >= 0 && p_interval.y >= p_interval.x;
}

static Vector2i _extend_interval(const Vector2i& p_a, const Vector2i& p_b)
{
	if (!_is_valid_interval(p_a)) {
		return p_b;
	}
	if (!_is_valid_interval(p_b)) {
		return p_a;
	}
	return Vector2i(MIN(p_a.x, p_b.x), MAX(p_a.y, p_b.y));
}

static bool _is_word_boundary(const String& p_str, int p_index)
{
	if (p_index == -1 || p_index == p_str.size()) {
		return true;
	}
	return boundary_chars.find_char(p_str[p_index]) != -1;
}

static inline int _ftm_get_miss_count(const FuzzyTokenMatch& p_match)
{
	return std::get<1>(p_match) - std::get<0>(p_match);
}

static void _ftm_add_substring(FuzzyTokenMatch& r_match, int p_substring_start, int p_substring_length)
{
	std::get<5>(r_match).append(Vector2i(p_substring_start, p_substring_length));
	std::get<0>(r_match) += p_substring_length;
	Vector2i substring_interval = {p_substring_start, p_substring_start + p_substring_length - 1};
	std::get<3>(r_match) = _extend_interval(std::get<3>(r_match), substring_interval);
}

static bool _ftm_intersects(const FuzzyTokenMatch& p_match, const Vector2i& p_other_interval)
{
	if (!_is_valid_interval(std::get<3>(p_match)) || !_is_valid_interval(p_other_interval)) {
		return false;
	}
	return std::get<3>(p_match).y >= p_other_interval.x && std::get<3>(p_match).x <= p_other_interval.y;
}

static bool _ftm_is_case_insensitive(const FuzzyTokenMatch& p_match, const String& p_original, const String& p_adjusted)
{
	for (const Vector2i& substr : std::get<5>(p_match)) {
		const int end = substr.x + substr.y;
		for (int i = substr.x; i < end; i++) {
			if (p_original[i] != p_adjusted[i]) {
				return true;
			}
		}
	}
	return false;
}

static bool _ftm_try_exact_match(
	const FuzzySearchToken& p_tok, FuzzyTokenMatch& p_match, const String& p_target, int p_offset)
{
	std::get<2>(p_match) = p_tok.first;
	std::get<1>(p_match) = p_tok.second.length();
	int match_idx = p_target.find(p_tok.second, p_offset);
	if (match_idx == -1) {
		return false;
	}
	_ftm_add_substring(p_match, match_idx, p_tok.second.length());
	return true;
}

static bool _ftm_try_fuzzy_match(const FuzzySearchToken& p_tok,
	FuzzyTokenMatch& p_match, const String& p_target, int p_offset, int p_miss_budget)
{
	std::get<2>(p_match) = p_tok.first;
	std::get<1>(p_match) = p_tok.second.length();
	int run_start = -1;
	int run_len = 0;

	for (int i = 0; i < p_tok.second.length(); i++) {
		int new_offset = p_target.find_char(p_tok.second[i], p_offset);
		if (new_offset < 0) {
			p_miss_budget--;
			if (p_miss_budget < 0) {
				return false;
			}
		}
		else {
			if (run_start == -1 || p_offset != new_offset) {
				if (run_start != -1) {
					_ftm_add_substring(p_match, run_start, run_len);
				}
				run_start = new_offset;
				run_len = 1;
			}
			else {
				run_len += 1;
			}
			p_offset = new_offset + 1;
		}
	}

	if (run_start != -1) {
		_ftm_add_substring(p_match, run_start, run_len);
	}

	return true;
}

bool FuzzySearchMatch::_can_add_token_match(const FuzzyTokenMatch& p_match) const
{
	if (_ftm_get_miss_count(p_match) > miss_budget) {
		return false;
	}

	if (_ftm_intersects(p_match, match_interval)) {
		if (token_matches.size() == 1) {
			return false;
		}
		for (const FuzzyTokenMatch& existing_match : token_matches) {
			if (_ftm_intersects(existing_match, std::get<3>(p_match))) {
				return false;
			}
		}
	}

	return true;
}



void FuzzySearchMatch::_score_token_match(FuzzyTokenMatch& p_match, bool p_case_insensitive) const
{
	// This can always be tweaked more. The intuition is that exact matches should almost always
	// be prioritized over broken up matches, and other criteria more or less act as tie breakers.

	std::get<4>(p_match) = -20 * _ftm_get_miss_count(p_match) - (p_case_insensitive ? 3 : 0);

	for (const Vector2i& substring : std::get<5>(p_match)) {
		// Score longer substrings higher than short substrings.
		int substring_score = substring.y * substring.y;
		// Score matches deeper in path higher than shallower matches
		if (substring.x > dir_index) {
			substring_score *= 2;
		}
		// Score matches on a word boundary higher than matches within a word
		if (_is_word_boundary(target, substring.x - 1) ||
			_is_word_boundary(target, substring.x + substring.y)) {
			substring_score += 4;
		}
		// Score exact query matches higher than non-compact subsequence matches
		if (substring.y == std::get<1>(p_match)) {
			substring_score += 100;
		}
		std::get<4>(p_match) += substring_score;
	}
}

void FuzzySearchMatch::_maybe_apply_token_order_score_bonus()
{
	// This adds a small bonus to results which match tokens in the same order they appear in the
	// query.
	if (token_matches.is_empty()) {
		return;
	}

	int* token_range_starts = (int*)alloca(sizeof(int) * token_matches.size());

	for (const FuzzyTokenMatch& match : token_matches) {
		token_range_starts[std::get<2>(match)] = std::get<3>(match).x;
	}

	for (int i = 1; i < token_matches.size(); i++) {
		// Individual tokens can match without a range if the missed-character budget allows for it.
		// If the i'th token matches in this manner, skip ahead so we check neither (i-1, i) nor (i,
		// i+1). It's safe that this skips i=0 since any valid start will be > -1.
		if (token_range_starts[i] == -1) {
			i++;
			continue;
		}
		if (token_range_starts[i - 1] > token_range_starts[i]) {
			return;
		}
	}

	score += 1;
}

void FuzzySearchMatch::_add_token_match(const FuzzyTokenMatch& p_match)
{
	score += std::get<4>(p_match);
	match_interval = _extend_interval(match_interval, std::get<3>(p_match));
	miss_budget -= _ftm_get_miss_count(p_match);
	token_matches.append(p_match);
}

static void remove_low_scores(Vector<Ref<FuzzySearchMatch>>& p_results, float p_cull_score)
{
	// Removes all results with score < p_cull_score in-place.
	int i = 0;
	int j = p_results.size() - 1;
	Ref<FuzzySearchMatch>* results = p_results.ptrw();

	while (true) {
		// Advances i to an element to remove and j to an element to keep.
		while (j >= i && results[j]->get_score() < p_cull_score) {
			j--;
		}
		while (i < j && results[i]->get_score() >= p_cull_score) {
			i++;
		}
		if (i >= j) {
			break;
		}
		results[i++] = results[j--];
	}

	p_results.resize(j + 1);
}

Vector<FuzzySearchToken> FuzzySearch::_get_tokens(const String& p_query) const
{
	Vector<FuzzySearchToken> tokens;

	for (const String& string : p_query.split(" ", false)) {
		tokens.append({
			static_cast<int>(tokens.size()),
			case_sensitive ? string : string.to_lower(),
		});
	}

	auto tok_cmp = [](const FuzzySearchToken& p_left, const FuzzySearchToken& p_right) {
		return p_left.second.length() == p_right.second.length() ? (p_left.first < p_right.first) : (p_left.second.length() > p_right.second.length());
	};
	tokens.sort_custom<decltype(tok_cmp)>(tok_cmp);
	return tokens;
}

void FuzzySearch::_sort_and_filter(Vector<Ref<FuzzySearchMatch>>& p_results) const
{
	if (p_results.is_empty()) {
		return;
	}

	if (filter_low_scores) {
		float avg_score = 0;
		float max_score = 0;

		for (const Ref<FuzzySearchMatch>& result : p_results) {
			avg_score += result->get_score();
			max_score = MAX(max_score, result->get_score());
		}

		avg_score /= p_results.size();
		float cull_score = MIN(filter_cutoff, Math::lerp(avg_score, max_score, filter_factor));
		remove_low_scores(p_results, cull_score);
	}

	auto res_cmp = [](const Ref<FuzzySearchMatch>& p_lhs, const Ref<FuzzySearchMatch>& p_rhs) {
		if (p_lhs->score == p_rhs->score) {
			return p_lhs->target.length() == p_rhs->target.length() ? (p_lhs->target < p_rhs->target) : (p_lhs->target.length() < p_rhs->target.length());
		}
		return p_lhs->score > p_rhs->score;
	};
	SortArray<Ref<FuzzySearchMatch>, decltype(res_cmp)> sorter{ res_cmp };

	if (p_results.size() > max_results) {
		sorter.partial_sort(0, p_results.size(), max_results, p_results.ptrw());
		p_results.resize(max_results);
	}
	else {
		sorter.sort(p_results.ptrw(), p_results.size());
	}
}

void FuzzySearch::set_case_sensitive(bool p_case_sensitive) { case_sensitive = p_case_sensitive; }

bool FuzzySearch::_search_tokens(const Vector<FuzzySearchToken>& p_tokens, const String& p_target,
	Ref<FuzzySearchMatch>& r_result) const
{
	r_result->target = p_target;
	r_result->dir_index = p_target.rfind_char('/');
	r_result->miss_budget = max_misses;
	r_result->token_matches.reserve(p_tokens.size());

	String adjusted_target = case_sensitive ? p_target : p_target.to_lower();

	// For each token, eagerly generate subsequences starting from index 0 and keep the best scoring
	// one which does not conflict with prior token matches. This is not ensured to find the highest
	// scoring combination of matches, or necessarily the highest scoring single subsequence, as it
	// only considers eager subsequences for a given index, and likewise eagerly finds matches for
	// each token in sequence.
	for (const FuzzySearchToken& token : p_tokens) {
		FuzzyTokenMatch best_match = make_fuzzy_token_match();
		int offset = start_offset;

		while (true) {
			FuzzyTokenMatch match = make_fuzzy_token_match();
			if (exact_token_matches) {
				if (!_ftm_try_exact_match(token, match, adjusted_target, offset)) {
					break;
				}
			}
			else {
				if (!_ftm_try_fuzzy_match(token, match, adjusted_target, offset, r_result->miss_budget)) {
					break;
				}
			}
			if (r_result->_can_add_token_match(match)) {
				r_result->_score_token_match(
					match, _ftm_is_case_insensitive(match, p_target, adjusted_target));
				if (std::get<2>(best_match) == -1 || std::get<4>(best_match) < std::get<4>(match)) {
					best_match = match;
				}
			}
			if (_is_valid_interval(std::get<3>(match))) {
				offset = std::get<3>(match).x + 1;
			}
			else {
				break;
			}
		}

		if (std::get<2>(best_match) == -1) {
			return false;
		}

		r_result->_add_token_match(best_match);
	}

	if (r_result->match_interval.x == -1) {
		// Reject matches which rely entirely on misses.
		return false;
	}

	r_result->_maybe_apply_token_order_score_bonus();
	return true;
}

Ref<FuzzySearchMatch> FuzzySearch::search(const String& p_query, const String& p_target) const
{
	Ref<FuzzySearchMatch> result;
	result.instantiate();
	if (_search_tokens(_get_tokens(p_query), p_target, result)) {
		return result;
	}
	return nullptr;
}

Vector<Ref<FuzzySearchMatch>> FuzzySearch::search_all(
	const String& p_query, const PackedStringArray& p_targets) const
{
	Vector<Ref<FuzzySearchMatch>> results;
	const Vector<FuzzySearchToken> tokens = _get_tokens(p_query);

	for (int i = 0; i < p_targets.size(); i++) {
		Ref<FuzzySearchMatch> result;
		result.instantiate();
		result->original_index = i;
		if (_search_tokens(tokens, p_targets[i], result)) {
			results.append(result);
		}
	}

	_sort_and_filter(results);
	return results;
}
#undef vert

#include <cstdlib>
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "main/splash.gen.h"
#include <cstdint>

using MainFrameTime = Pair<Pair<double, int>, double>;
static inline void main_frame_time_clamp_process_step(MainFrameTime& r_ft, double min_process_step, double max_process_step) {
	if (r_ft.first.first < min_process_step) {
		r_ft.first.first = min_process_step;
	} else if (r_ft.first.first > max_process_step) {
		r_ft.first.first = max_process_step;
	}
}

namespace MainTimerSync {
int64_t smooth_delta(int64_t p_delta);
void made_new_estimate();
void update_refresh_rate_estimator(int64_t p_delta);
bool fps_allows_smoothing(int64_t p_delta);

inline constexpr int MEASURE_FPS_OVER_NUM_FRAMES = 64;
inline int64_t _vsync_delta = 16666;
inline int64_t _leftover_time = 0;
inline int64_t _measurement_time = 0;
inline int64_t _measurement_frame_count = 0;
inline int64_t _measurement_end_frame = MEASURE_FPS_OVER_NUM_FRAMES;
inline int64_t _measurement_start_time = 0;
inline bool _measurement_allows_smoothing = true;
inline int32_t _estimated_fps = 0;
inline int32_t _hits_at_estimated = 0;
inline int32_t _hits_above_estimated = 0;
inline int32_t _hits_below_estimated = 0;
inline int32_t _hits_one_above_estimated = 0;
inline int32_t _hits_one_below_estimated = 0;
inline bool _estimate_complete = false;
inline bool _estimate_locked = false;
inline int64_t _estimator_total_delta = 0;
inline int32_t _estimator_delta_readings = 0;

inline uint64_t last_cpu_ticks_usec = 0;
inline uint64_t current_cpu_ticks_usec = 0;
inline double time_accum = 0;
inline double time_deficit = 0;

inline constexpr int CONTROL_STEPS = 12;
inline int accumulated_physics_steps[CONTROL_STEPS] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
inline int typical_physics_steps[CONTROL_STEPS] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
inline int fixed_fps = 0;

double get_physics_jitter_fix();
int get_average_physics_steps(double &p_min, double &p_max);
MainFrameTime advance_core(double p_physics_step, int p_physics_ticks_per_second, double p_process_step);
MainFrameTime advance_checked(double p_physics_step, int p_physics_ticks_per_second, double p_process_step);
double get_cpu_process_step();

void init(uint64_t p_cpu_ticks_usec);
void set_cpu_ticks_usec(uint64_t p_cpu_ticks_usec);
void set_fixed_fps(int p_fixed_fps);
MainFrameTime advance(double p_physics_step, int p_physics_ticks_per_second);
} // namespace MainTimerSync

#define PERF_WARN_OFFLINE_FUNCTION
#define PERF_WARN_PROCESS_SYNC

template <typename T> class TypedArray;

namespace Performance
{
	inline bool _initialized = false;

	int _get_node_count();
	int _get_orphan_node_count();

	inline double _process_time = 0.0;
	inline double _physics_process_time = 0.0;
	inline double _navigation_process_time = 0.0;
	inline uint64_t _monitor_modification_time = 0;
	enum Monitor
	{
		TIME_FPS,
		TIME_PROCESS,
		TIME_PHYSICS_PROCESS,
		TIME_NAVIGATION_PROCESS,
		MEMORY_STATIC,
		MEMORY_STATIC_MAX,
		MEMORY_MESSAGE_BUFFER_MAX,
		OBJECT_COUNT,
		OBJECT_RESOURCE_COUNT,
		OBJECT_NODE_COUNT,
		OBJECT_ORPHAN_NODE_COUNT,
		RENDER_TOTAL_OBJECTS_IN_FRAME,
		RENDER_TOTAL_PRIMITIVES_IN_FRAME,
		RENDER_TOTAL_DRAW_CALLS_IN_FRAME,
		RENDER_VIDEO_MEM_USED,
		RENDER_TEXTURE_MEM_USED,
		RENDER_BUFFER_MEM_USED,
		PHYSICS_2D_ACTIVE_OBJECTS,
		PHYSICS_2D_COLLISION_PAIRS,
		PHYSICS_2D_ISLAND_COUNT,
		PHYSICS_3D_ACTIVE_OBJECTS,
		PHYSICS_3D_COLLISION_PAIRS,
		PHYSICS_3D_ISLAND_COUNT,
		AUDIO_OUTPUT_LATENCY,
		// Deprecated, use the 2D/3D specific ones instead.
		NAVIGATION_ACTIVE_MAPS,
		NAVIGATION_REGION_COUNT,
		NAVIGATION_AGENT_COUNT,
		NAVIGATION_LINK_COUNT,
		NAVIGATION_POLYGON_COUNT,
		NAVIGATION_EDGE_COUNT,
		NAVIGATION_EDGE_MERGE_COUNT,
		NAVIGATION_EDGE_CONNECTION_COUNT,
		NAVIGATION_EDGE_FREE_COUNT,
		NAVIGATION_OBSTACLE_COUNT,
		PIPELINE_COMPILATIONS_CANVAS,
		PIPELINE_COMPILATIONS_MESH,
		PIPELINE_COMPILATIONS_SURFACE,
		PIPELINE_COMPILATIONS_DRAW,
		PIPELINE_COMPILATIONS_SPECIALIZATION,
		NAVIGATION_2D_ACTIVE_MAPS,
		NAVIGATION_2D_REGION_COUNT,
		NAVIGATION_2D_AGENT_COUNT,
		NAVIGATION_2D_LINK_COUNT,
		NAVIGATION_2D_POLYGON_COUNT,
		NAVIGATION_2D_EDGE_COUNT,
		NAVIGATION_2D_EDGE_MERGE_COUNT,
		NAVIGATION_2D_EDGE_CONNECTION_COUNT,
		NAVIGATION_2D_EDGE_FREE_COUNT,
		NAVIGATION_2D_OBSTACLE_COUNT,
#ifndef _3D_DISABLED
		NAVIGATION_3D_ACTIVE_MAPS,
		NAVIGATION_3D_REGION_COUNT,
		NAVIGATION_3D_AGENT_COUNT,
		NAVIGATION_3D_LINK_COUNT,
		NAVIGATION_3D_POLYGON_COUNT,
		NAVIGATION_3D_EDGE_COUNT,
		NAVIGATION_3D_EDGE_MERGE_COUNT,
		NAVIGATION_3D_EDGE_CONNECTION_COUNT,
		NAVIGATION_3D_EDGE_FREE_COUNT,
		NAVIGATION_3D_OBSTACLE_COUNT,
#endif // _3D_DISABLED
		MONITOR_MAX
	};

	enum MonitorType
	{
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_TIME,
		MONITOR_TYPE_PERCENTAGE,
	};

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return _initialized; }

	double get_monitor(Monitor p_monitor);
	String get_monitor_name(Monitor p_monitor);

	MonitorType get_monitor_type(Monitor p_monitor);

	void set_process_time(double p_pt);
	void set_physics_process_time(double p_pt);
	void set_navigation_process_time(double p_pt);

	uint64_t get_monitor_modification_time();
} // namespace Performance

#include "main/splash.gen.h"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// 2D
#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.hh"
#endif // NAVIGATION_2D_DISABLED

#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.hh"
#endif // PHYSICS_2D_DISABLED

// 3D
#ifndef NAVIGATION_3D_DISABLED
#include "servers/display/display_server.hh"
#endif // NAVIGATION_3D_DISABLED

#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.hh"
#endif // PHYSICS_3D_DISABLED

#ifndef XR_DISABLED
#include "servers/display/display_server.hh"
#endif // XR_DISABLED

#ifdef TESTS_ENABLED
#include "servers/display/display_server.hh"
#endif

#ifdef TOOLS_ENABLED
namespace EditorUI
{
	bool is_initialized();
	bool is_playing_live();
	void initialize(RID p_viewport_rid, Size2i p_size, const String& p_project_path,
		const String& p_project_name, bool p_start_playing = false);
	void poll(double p_delta = 0.016);
	void stop_play();
	void finalize();
} // namespace EditorUI

class XMLParser;

namespace DocTools
{
	Error erase_classes(const String& p_dir);
	Error load_classes(const String& p_dir);
	Error save_classes(const String& p_default_path, const HashMap<String, String>& p_class_path,
		bool p_use_relative_schema = true);
	Error _load(Ref<XMLParser> parser);
	Error load_compressed(
		const uint8_t* p_data, int64_t p_compressed_size, int64_t p_uncompressed_size);
	Error load_xml(const uint8_t* p_data, int64_t p_size);
} // namespace DocTools


namespace ProjectManager
{
	inline constexpr int DEFAULT_WINDOW_WIDTH = 1152;
	inline constexpr int DEFAULT_WINDOW_HEIGHT = 648;
	bool is_initialized();
	void initialize(RID p_viewport_rid, Size2i p_size);
	void poll();
	void finalize();
} // namespace ProjectManager
#if defined(TOOLS_ENABLED) && !defined(NO_EDITOR_SPLASH)
#include "main/splash_editor.gen.h"
#endif
#endif // TOOLS_ENABLED

#if defined(STEAMAPI_ENABLED)
namespace SteamTracker {
	void init();
	void shutdown();
} // namespace SteamTracker
#endif

#include "core/version_generated.gen.h" // For mono.
#ifdef MODULE_TEXT_SERVER_ADV_ENABLED
#include "servers/display/display_server.hh"
#endif

#if defined(MODULE_MONO_ENABLED) && defined(TOOLS_ENABLED)
#include "modules/mono/editor/bindings_generator.h"
#endif

#ifdef MODULE_GDSCRIPT_ENABLED
#include "modules/gdscript/gdscript.h"
#if defined(TOOLS_ENABLED) && !defined(GDSCRIPT_NO_LSP)
#include "modules/gdscript/language_server/gdscript_language_server.h"
#endif // TOOLS_ENABLED && !GDSCRIPT_NO_LSP
#endif // MODULE_GDSCRIPT_ENABLED

/* Static members */

// Singletons

// We error out if setup2() doesn't turn this true
static bool _start_success = false;

// Drivers

String display_driver = "";
String tablet_driver = "";
String text_driver = "";
static int text_driver_idx = -1;
static int audio_driver_idx = -1;

// Engine config/tools

static AccessibilityServerEnums::AccessibilityMode accessibility_mode =
	AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_AUTO;
static String accessibility_driver_name;
static bool accessibility_mode_set = false;
static bool single_window = false;
static bool editor = false;
static bool project_manager = false;
static bool cmdline_tool = false;
static String locale;
static String log_file;
static bool show_help = false;
static uint64_t quit_after = 0;
static ProcessID editor_pid = 0;
#ifdef TOOLS_ENABLED
static bool found_project = false;
static bool recovery_mode = false;
static bool auto_build_solutions = false;
static String debug_server_uri;
static bool wait_for_import = false;
static bool restore_editor_window_layout = true;

HashMap<Main::CLIScope, Vector<String>> forwardable_cli_arguments;
#endif
static bool single_threaded_scene = false;

// Display

static DisplayServerEnums::WindowMode window_mode = DisplayServerEnums::WINDOW_MODE_WINDOWED;
static DisplayServerEnums::ScreenOrientation window_orientation =
	DisplayServerEnums::SCREEN_LANDSCAPE;
static DisplayServerEnums::VSyncMode window_vsync_mode = DisplayServerEnums::VSYNC_ENABLED;
static uint32_t window_flags = 0;
static Size2i window_size = Size2i(1152, 648);

static int init_screen = DisplayServerEnums::SCREEN_PRIMARY;
static bool init_fullscreen = false;
static bool init_maximized = false;
static bool init_windowed = false;
static bool init_always_on_top = false;
static bool init_use_custom_pos = false;
static bool init_use_custom_screen = false;
static Vector2 init_custom_pos;
static int64_t init_embed_parent_window_id = 0;
#ifdef TOOLS_ENABLED
static bool init_display_scale_found = false;
static int init_display_scale = 0;
static bool init_custom_scale_found = false;
static float init_custom_scale = 1.0;
static bool init_expand_to_title = false;
static bool init_expand_to_title_found = false;
#endif
static bool use_custom_res = true;
static bool force_res = false;

// Debug

static bool use_debug_profiler = false;
#ifdef DEBUG_ENABLED
static bool debug_collisions = false;
static bool debug_paths = false;
static bool debug_navigation = false;
static bool debug_avoidance = false;
static bool debug_canvas_item_redraw = false;
static bool debug_mute_audio = false;
#endif
static int max_fps = -1;
static int frame_delay = 0;
static int audio_output_latency = 0;
static bool disable_render_loop = false;
static int fixed_fps = -1;
static MovieWriter* movie_writer = nullptr;
static bool disable_vsync = false;
static bool print_fps = false;
#ifdef TOOLS_ENABLED
static bool editor_pseudolocalization = false;
static bool dump_gdextension_interface = false;
static bool dump_gdextension_interface_header = false;
static bool dump_extension_api = false;
static bool include_docs_in_extension_api_dump = false;
static bool validate_extension_api = false;
static String validate_extension_api_file;
#endif
bool profile_gpu = false;

// Constants.

static const String NULL_DISPLAY_DRIVER("headless");
static const String EMBEDDED_DISPLAY_DRIVER("embedded");
static const String NULL_AUDIO_DRIVER("Dummy");

// The length of the longest column in the command-line help we should align to
// (excluding the 2-space left and right margins).
// Currently, this is `--export-release <preset> <path>`.
static const int OPTION_COLUMN_LENGTH = 32;

/* Helper methods */

bool Main::is_cmdline_tool() { return cmdline_tool; }

#ifdef TOOLS_ENABLED
const Vector<String>& Main::get_forwardable_cli_arguments(Main::CLIScope p_scope)
{
	return forwardable_cli_arguments[p_scope];
}
#endif

static String unescape_cmdline(const String& p_str) { return p_str.replace("%20", " "); }

static String get_full_version_string()
{
	String hash = String(VLTR_VERSION_HASH);
	if (!hash.is_empty()) {
		hash = "." + hash.left(9);
	}
	return String(VLTR_VERSION_FULL_BUILD) + hash;
}

#if defined(TOOLS_ENABLED) && defined(MODULE_GDSCRIPT_ENABLED)
static Vector<String> get_files_with_extension(const String& p_root, const String& p_extension)
{
	Vector<String> paths;

	Ref<DirAccess> dir = DirAccess::open(p_root);
	if (dir.is_valid()) {
		dir->list_dir_begin();
		String fn = dir->get_next();
		while (!fn.is_empty()) {
			if (!dir->current_is_hidden() && fn != "." && fn != "..") {
				if (dir->current_is_dir()) {
					paths.append_array(get_files_with_extension(p_root.path_join(fn), p_extension));
				}
				else if (fn.get_extension() == p_extension) {
					paths.append(p_root.path_join(fn));
				}
			}
			fn = dir->get_next();
		}
		dir->list_dir_end();
	}

	return paths;
}
#endif

void finalize_physics()
{
#ifndef PHYSICS_3D_DISABLED
	if (PhysicsServer3D::is_initialized()) {
		PhysicsServer3D::finish();
		PhysicsServer3D::finalize();
	}
#endif // PHYSICS_3D_DISABLED

#ifndef PHYSICS_2D_DISABLED
	if (PhysicsServer2D::is_initialized()) {
		PhysicsServer2D::finish();
		PhysicsServer2D::finalize();
	}
#endif // PHYSICS_2D_DISABLED
}

void finalize_display()
{
	ShaderLanguage::finish();
	Renderer::finalize();
	DisplayServer::finalize();
	AccessibilityServer::finalize();
}

void initialize_theme_db() { ThemeDB::initialize(); }

void finalize_theme_db() { ThemeDB::finalize(); }

// #define DEBUG_INIT
#ifdef DEBUG_INIT
#define MAIN_PRINT(m_txt) __print_line(m_txt)
#else
#define MAIN_PRINT(m_txt)
#endif

void Main::print_header(bool p_rich)
{
	if (VLTR_VERSION_TIMESTAMP > 0) {
		// Version timestamp available.
		if (p_rich) {
			Engine::print_header_rich(
				"\u001b[38;5;39m" + String(VLTR_VERSION_NAME) + "\u001b[0m v" +
				get_full_version_string() + " (" +
				Time::get_datetime_string_from_unix_time(VLTR_VERSION_TIMESTAMP, true) +
				" UTC) - \u001b[4m" + String(VLTR_VERSION_WEBSITE));
		}
		else {
			Engine::print_header(
				String(VLTR_VERSION_NAME) + " v" + get_full_version_string() + " (" +
				Time::get_datetime_string_from_unix_time(VLTR_VERSION_TIMESTAMP, true) +
				" UTC) - " + String(VLTR_VERSION_WEBSITE));
		}
	}
	else {
		if (p_rich) {
			Engine::print_header_rich("\u001b[38;5;39m" + String(VLTR_VERSION_NAME) +
									  "\u001b[0m v" + get_full_version_string() + " - \u001b[4m" +
									  String(VLTR_VERSION_WEBSITE));
		}
		else {
			Engine::print_header(String(VLTR_VERSION_NAME) + " v" + get_full_version_string() +
								 " - " + String(VLTR_VERSION_WEBSITE));
		}
	}
}

/**
 * Prints a copyright notice in the command-line help with colored text. A newline is
 * automatically added at the end.
 */
void Main::print_help_copyright(const char* p_notice)
{
	OS::print("\u001b[90m%s\u001b[0m\n", p_notice);
}

/**
 * Prints a title in the command-line help with colored text. A newline is
 * automatically added at beginning and at the end.
 */
void Main::print_help_title(const char* p_title)
{
	OS::print("\n\u001b[1;93m%s:\u001b[0m\n", p_title);
}

/**
 * Returns the option string with required and optional arguments colored separately from the rest
 * of the option. This color replacement must be done *after* calling `rpad()` for the length
 * padding to be done correctly.
 */
String Main::format_help_option(const char* p_option)
{
	return (String(p_option)
				.rpad(OPTION_COLUMN_LENGTH)
				.replace("[", "\u001b[96m[")
				.replace("]", "]\u001b[0m")
				.replace("<", "\u001b[95m<")
				.replace(">", ">\u001b[0m"));
}

/**
 * Prints an option in the command-line help with colored text. No newline is
 * added at the end. `p_availability` denotes which build types the argument is
 * available in. Support in release export templates implies support in debug
 * export templates and editor. Support in debug export templates implies
 * support in editor.
 */
void Main::print_help_option(
	const char* p_option, const char* p_description, CLIOptionAvailability p_availability)
{
	const bool option_empty = (p_option && !p_option[0]);
	if (!option_empty) {
		const char* availability_badge = "";
		switch (p_availability) {
		case CLI_OPTION_AVAILABILITY_EDITOR:
			availability_badge = "\u001b[1;91mE";
			break;
		case CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG:
			availability_badge = "\u001b[1;94mD";
			break;
		case CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE:
			availability_badge = "\u001b[1;93mX";
			break;
		case CLI_OPTION_AVAILABILITY_TEMPLATE_RELEASE:
			availability_badge = "\u001b[1;92mR";
			break;
		case CLI_OPTION_AVAILABILITY_HIDDEN:
			// Use for multiline option names (but not when the option name is empty).
			availability_badge = " ";
			break;
		}
		OS::print("  \u001b[92m%s  %s\u001b[0m  %s", format_help_option(p_option).utf8().ptr(),
			availability_badge, p_description);
	}
	else {
		// Make continuation lines for descriptions faint if the option name is empty.
		OS::print("  \u001b[92m%s   \u001b[0m  \u001b[90m%s",
			format_help_option(p_option).utf8().ptr(), p_description);
	}
}

void Main::print_help(const char* p_binary)
{
	print_header(true);
	print_help_copyright("Free and open source software under the terms of the MIT license.");
	print_help_copyright("(c) 2014-present Godot Engine contributors. (c) 2007-present Juan "
						 "Linietsky, Ariel Manzur.");

	print_help_title("Usage");
	OS::print("  %s \u001b[96m[options] [path to \"project.vltr\" file]\u001b[0m\n", p_binary);

#if defined(TOOLS_ENABLED)
	print_help_title("Option legend (this build = editor)");
#elif defined(DEBUG_ENABLED)
	print_help_title("Option legend (this build = debug export template)");
#else
	print_help_title("Option legend (this build = release export template)");
#endif

	OS::print("  \u001b[1;92mR\u001b[0m  Available in editor builds, debug export "
			  "templates and release export templates.\n");
#ifdef DEBUG_ENABLED
	OS::print(
		"  \u001b[1;94mD\u001b[0m  Available in editor builds and debug export templates only.\n");
#endif
#if defined(OVERRIDE_PATH_ENABLED)
	OS::print("  \u001b[1;93mX\u001b[0m  Only available in editor builds, and "
			  "export templates compiled with `disable_path_overrides=false`.\n");
#endif
#ifdef TOOLS_ENABLED
	OS::print("  \u001b[1;91mE\u001b[0m  Only available in editor builds.\n");
#endif

	print_help_title("General options");
	print_help_option("-h, --help", "Display this help message.\n");
	print_help_option("--version", "Display the version string.\n");
	print_help_option("-v, --verbose", "Use verbose stdout mode.\n");
	print_help_option(
		"--quiet", "Quiet mode, silences stdout messages. Errors are still displayed.\n");
	print_help_option("--no-header",
		"Do not print engine version and rendering driver/method header on startup.\n");

	print_help_title("Run options");
	print_help_option("--, ++",
		"Separator for user-provided arguments. Following arguments are not used by the "
		"engine, but can be read from `OS.get_cmdline_user_args()`.\n");
#ifdef TOOLS_ENABLED
	print_help_option("-e, --editor", "Start the editor instead of running the scene.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("-p, --project-manager",
		"Start the project manager, even if a project is auto-detected.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--recovery-mode",
		"Start the editor in recovery mode, which disables features that can typically cause "
		"startup crashes, such as tool scripts, editor plugins, GDExtension addons, and others.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--debug-server <uri>",
		"Start the editor debug server (<protocol>://<host/IP>[:port], e.g. "
		"tcp://127.0.0.1:6007)\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--dap-port <port>",
		"Use the specified port for the GDScript Debug Adapter Protocol. Recommended port range "
		"[1024, 49151].\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#if defined(MODULE_GDSCRIPT_ENABLED) && !defined(GDSCRIPT_NO_LSP)
	print_help_option("--lsp-port <port>",
		"Use the specified port for the GDScript Language Server Protocol. Recommended port range "
		"[1024, 49151].\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#endif // MODULE_GDSCRIPT_ENABLED && !GDSCRIPT_NO_LSP
#endif
	print_help_option("--quit", "Quit after the first iteration.\n");
	print_help_option(
		"--quit-after <int>", "Quit after the given number of iterations. Set to 0 to disable.\n");
	print_help_option(
		"-l, --language <locale>", "Use a specific locale (<locale> being a two-letter code).\n");
#if defined(OVERRIDE_PATH_ENABLED)
	print_help_option("--path <directory>",
		"Path to a project (<directory> must contain a \"project.vltr\" file).\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
	print_help_option("--scene <path>",
		"Path or UID of a scene in the project that should be started.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
#endif // defined(OVERRIDE_PATH_ENABLED)
#if defined(OVERRIDE_PATH_ENABLED) || defined(ANDROID_ENABLED) || defined(WEB_ENABLED)
	print_help_option("--main-pack <file>", "Path to a pack (.pck) file to load.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
#endif // defined(OVERRIDE_PATH_ENABLED) || defined(ANDROID_ENABLED) || defined(WEB_ENABLED)

#ifdef DISABLE_DEPRECATED
	print_help_option("--render-thread <mode>", "Render thread mode (\"safe\", \"separate\").\n");
#else
	print_help_option("--render-thread <mode>",
		"Render thread mode (\"unsafe\" [deprecated], \"safe\", \"separate\").\n");
#endif // DISABLE_DEPRECATED
#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
	print_help_option("--remote-fs <address>", "Remote filesystem (<host/IP>[:<port>] address).\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--remote-fs-password <password>", "Password for remote filesystem.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
#endif // defined(DEBUG_ENABLED) || defined (TOOLS_ENABLED)

	print_help_option("--audio-driver <driver>", "Audio driver [");
	for (int i = 0; i < AudioDriverManager::get_driver_count(); i++) {
		if (i > 0) {
			OS::print(", ");
		}
		OS::print("\"%s\"", AudioDriverManager::get_driver(i)->get_name());
	}
	OS::print("].\n");

	print_help_option("--display-driver <driver>", "Display driver (and rendering driver) [");
	for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
		if (i > 0) {
			OS::print(", ");
		}
		OS::print("\"%s\" (", DisplayServer::get_create_function_name(i));
		Vector<String> rd = DisplayServer::get_create_function_rendering_drivers(i);
		for (int j = 0; j < rd.size(); j++) {
			if (j > 0) {
				OS::print(", ");
			}
			OS::print("\"%s\"", rd[j].utf8().get_data());
		}
		OS::print(")");
	}
	OS::print("].\n");
	print_help_option("--audio-output-latency <ms>",
		"Override audio output latency in milliseconds (default is 15 ms).\n");
	print_help_option("", "Lower values make sound playback more reactive but increase CPU usage, "
						  "and may result in audio cracking if the CPU can't keep up.\n");

	print_help_option("--rendering-method <renderer>", "Renderer name. Requires driver support.\n");
	print_help_option(
		"--rendering-driver <driver>", "Rendering driver (depends on display driver).\n");
	print_help_option("--gpu-index <device_index>",
		"Use a specific GPU (only available on the Forward+/Mobile renderers; run with --verbose "
		"to get a list of available devices).\n");
	print_help_option("--text-driver <driver>",
		"Text driver (used for font rendering, bidirectional support and shaping).\n");
	print_help_option("--tablet-driver <driver>", "Pen tablet input driver.\n");
	print_help_option("--headless",
		"Enable headless mode (--display-driver headless --audio-driver Dummy). "
		"Useful for servers and with --script.\n");
	print_help_option("--log-file <file>", "Write output/error log to the specified path instead "
										   "of the default location defined by the project.\n");
	print_help_option("", "<file> path should be absolute or relative to the project directory.\n");
	print_help_option("--write-movie <file>",
		"Write a video to the specified path (usually with .avi or .png extension).\n");
	print_help_option(
		"", "--fixed-fps is forced when enabled, but it can be used to change movie FPS.\n");
	print_help_option(
		"", "--disable-vsync can speed up movie writing but makes interaction more difficult.\n");
	print_help_option("", "--quit-after can be used to specify the number of frames to write.\n");

	print_help_title("Display options");
	print_help_option("-f, --fullscreen", "Request fullscreen mode.\n");
	print_help_option("-m, --maximized", "Request a maximized window.\n");
	print_help_option("-w, --windowed", "Request windowed mode.\n");
	print_help_option("-t, --always-on-top", "Request an always-on-top window.\n");
	print_help_option("--resolution <W>x<H>", "Request window resolution.\n");
	print_help_option("--position <X>,<Y>", "Request window position.\n");
	print_help_option("--screen <N>", "Request window screen.\n");
	print_help_option("--single-window", "Use a single window (no separate subwindows).\n");
#ifndef _3D_DISABLED
	print_help_option(
		"--xr-mode <mode>", "Select XR (Extended Reality) mode [\"default\", \"off\", \"on\"].\n");
#endif
	print_help_option("--wid <window_id>", "Request parented to window.\n");
	print_help_option("--accessibility <mode>",
		"Select accessibility mode ['auto' (when screen reader is "
		"running, default), 'always', 'disabled'].\n");
	print_help_option(
		"--accessibility-driver <driver>", "Select accessibility driver ['accesskit', 'dummy'].\n");

	print_help_title("Debug options");
	print_help_option("-d, --debug", "Debug (local stdout debugger).\n");
	print_help_option("-b, --breakpoints",
		"Breakpoint list as source::line comma-separated pairs, no spaces (use %%20 instead).\n");
	print_help_option(
		"--ignore-error-breaks", "If debugger is connected, prevents sending error breakpoints.\n");
	print_help_option("--profiling", "Enable profiling in the script debugger.\n");
	print_help_option("--gpu-profile",
		"Show a GPU profile of the tasks that took the most time during frame rendering.\n");
	print_help_option("--gpu-validation", "Enable graphics API validation layers for debugging.\n");
#ifdef DEBUG_ENABLED
	print_help_option("--gpu-abort",
		"Abort on graphics API usage errors (usually validation layer errors). May help see the "
		"problem if your system freezes.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
#endif
	print_help_option("--generate-spirv-debug-info",
		"Generate SPIR-V debug information (Vulkan only). This "
		"allows source-level shader debugging with RenderDoc.\n");
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	print_help_option("--extra-gpu-memory-tracking",
		"Enables additional memory tracking (see class reference for "
		"`RenderingDevice.get_driver_and_device_memory_report()` and linked methods). Currently "
		"only implemented for Vulkan. Enabling this feature may cause crashes on some systems due "
		"to buggy drivers or bugs in the Vulkan Loader. See "
		"https://github.com/godotengine/godot/issues/95967\n");
	print_help_option("--accurate-breadcrumbs",
		"Force barriers between breadcrumbs. Useful for narrowing down a command causing GPU "
		"resets. Currently only implemented for Vulkan.\n");
#endif
#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
	print_help_option("--remote-debug <uri>",
		"Remote debug (<protocol>://<host/IP>[:<port>], e.g. tcp://127.0.0.1:6007).\n");
#endif
	print_help_option("--single-threaded-scene",
		"Force scene tree to run in single-threaded mode. Sub-thread "
		"groups are disabled and run on the main thread.\n");
#ifdef DEBUG_ENABLED
	print_help_option("--debug-collisions", "Show collision shapes when running the scene.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--debug-paths", "Show path lines when running the scene.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--debug-navigation", "Show navigation polygons when running the scene.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--debug-avoidance",
		"Show navigation avoidance debug visuals when running the scene.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--debug-stringnames",
		"Print all String allocations to stdout when the engine quits.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--debug-canvas-item-redraw",
		"Display a rectangle each time a canvas item requests a redraw (useful to troubleshoot low "
		"processor mode).\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);

#endif
	print_help_option("--max-fps <fps>",
		"Set a maximum number of frames per second rendered (can be used to "
		"limit power usage). A value of 0 results in unlimited framerate.\n");
	print_help_option("--frame-delay <ms>",
		"Simulate high CPU load (delay each frame by <ms> milliseconds). Do "
		"not use as a FPS limiter; use --max-fps instead.\n");
	print_help_option("--time-scale <scale>",
		"Force time scale (higher values are faster, 1.0 is normal speed).\n");
	print_help_option("--disable-vsync",
		"Forces disabling of vertical synchronization, even if enabled in the project settings. "
		"Does not override driver-level V-Sync enforcement.\n");
	print_help_option("--disable-render-loop",
		"Disable render loop so rendering only occurs when called explicitly from script.\n");
	print_help_option(
		"--disable-crash-handler", "Disable crash handler when supported by the platform code.\n");
	print_help_option("--fixed-fps <fps>", "Force a fixed number of frames per second. This "
										   "setting disables real-time synchronization.\n");
	print_help_option("--delta-smoothing <enable>",
		"Enable or disable frame delta smoothing [\"enable\", \"disable\"].\n");
	print_help_option("--print-fps", "Print the frames per second to the stdout.\n");
#ifdef TOOLS_ENABLED
	print_help_option("--editor-pseudolocalization",
		"Enable pseudolocalization for the editor and the project manager.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#endif

#if defined(OVERRIDE_PATH_ENABLED) || defined(TESTS_ENABLED)
	print_help_title("Standalone tools");
#endif // defined(OVERRIDE_PATH_ENABLED) || defined(TESTS_ENABLED)
#if defined(OVERRIDE_PATH_ENABLED)
	print_help_option(
		"-s, --script <script>", "Run a script.\n", CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
	print_help_option("--main-loop <main_loop_name>",
		"Run a MainLoop specified by its global class name.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
	print_help_option("--check-only", "Only parse for errors and quit (use with --script).\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
#endif // defined(OVERRIDE_PATH_ENABLED)
#ifdef TOOLS_ENABLED
	print_help_option("--import",
		"Starts the editor, waits for any resources to be imported, and then quits.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--export-release <preset> <path>",
		"Export the project in release mode using the given preset and output path. The preset "
		"name should match one defined in \"export_presets.cfg\".\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("", "<path> should be absolute or relative to the project directory, and "
						  "include the filename for the binary (e.g. \"builds/game.exe\").\n");
	print_help_option("", "The target directory must exist.\n");
	print_help_option("--export-debug <preset> <path>",
		"Export the project in debug mode using the given preset and output path. See "
		"--export-release description for other considerations.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--export-pack <preset> <path>",
		"Export the project data only using the given preset and output path. The <path> extension "
		"determines whether it will be in PCK or ZIP format.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--export-patch <preset> <path>",
		"Export pack with changed files only. See --export-pack description for other "
		"considerations.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--patches <paths>",
		"List of patches to use with --export-patch. The list is comma-separated.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--install-android-build-template",
		"Install the Android build template. Used in conjunction with --export-release or "
		"--export-debug.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#ifndef DISABLE_DEPRECATED
	// Commands are long; split the description to a second line.
	print_help_option("--convert-3to4 ", "\n", CLI_OPTION_AVAILABILITY_HIDDEN);
	print_help_option("  [max_file_kb] [max_line_size]",
		"Converts project from Godot 3.x to Godot 4.x.\n", CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--validate-conversion-3to4 ", "\n", CLI_OPTION_AVAILABILITY_HIDDEN);
	print_help_option("  [max_file_kb] [max_line_size]",
		"Shows what elements will be renamed when converting project from Godot 3.x to Godot "
		"4.x.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#endif // DISABLE_DEPRECATED
	print_help_option("--doctool [path]",
		"Dump the engine API reference to the given <path> (defaults to current directory) in XML "
		"format, merging if existing files are found.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--no-docbase", "Disallow dumping the base types (used with --doctool).\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--gdextension-docs",
		"Rather than dumping the engine API, generate API reference from all the GDExtensions "
		"loaded in the current project (used with --doctool).\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#ifdef MODULE_GDSCRIPT_ENABLED
	print_help_option("--gdscript-docs <path>",
		"Rather than dumping the engine API, generate API reference from the inline documentation "
		"in the GDScript files found in <path> (used with --doctool).\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#endif
	print_help_option("--build-solutions",
		"Build the scripting solutions (e.g. for C# projects). Implies --editor and requires a "
		"valid project to edit.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--dump-gdextension-interface",
		"Generate a GDExtension header file \"gdextension_interface.h\" in the current folder. "
		"This file is the base file required to implement a GDExtension.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--dump-gdextension-interface-json",
		"Generate a JSON dump of the GDExtension interface named \"gdextension_interface.json\" in "
		"the current folder.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--dump-extension-api",
		"Generate a JSON dump of the Godot API for GDExtension bindings named "
		"\"extension_api.json\" in the current folder.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--dump-extension-api-with-docs",
		"Generate JSON dump of the Godot API like the previous option, but including "
		"documentation.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--validate-extension-api <path>",
		"Validate an extension API file dumped (with one of the two previous options) from a "
		"previous version of the engine to ensure API compatibility.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option(
		"", "If incompatibilities or errors are detected, the exit code will be non-zero.\n");
	print_help_option("--benchmark", "Benchmark the run time and print it to console.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--benchmark-file <path>",
		"Benchmark the run time and save it to a given file in JSON format. The path should be "
		"absolute.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#endif // TOOLS_ENABLED
#ifdef TESTS_ENABLED
	print_help_option(
		"--test [--help]", "Run unit tests. Use --test --help for more information.\n");
#endif // TESTS_ENABLED
	OS::print("\n");
}

#ifndef TESTS_ENABLED
Error Main::test_setup() { ERR_FAIL_V(ERR_UNAVAILABLE); }

void Main::test_cleanup() {}
#else
// The order is the same as in `Main::setup()`, only core and some editor types
// are initialized here. This also combines `Main::setup2()` initialization.
Error Main::test_setup()
{
	Thread::make_main_thread();

	set_current_thread_safe_for_nodes(true);

	OS::initialize();

	CoreGlobals::print_ready = true;

	engine = memnew(Engine);

	register_core_types();
	register_core_driver_types();

	PackedData::initialize();

	register_core_settings(); // Here globals are present.

	TranslationServer::initialize();
	TextServerManager::initialize();

	if (TextServerManager::is_initialized()) {
		TextServerManager::add_interface(memnew(TextServer(TextServer::KIND_DUMMY)));
	}

	// From `Main::setup2()`.
	register_early_core_singletons();
	initialize_modules(MODULE_INITIALIZATION_LEVEL_CORE);
	register_core_extensions();

	register_core_singletons();

	/** INITIALIZE SERVERS **/
	register_server_types();
#ifndef XR_DISABLED
	XRServer::set_xr_mode(XRServer::XRMODE_OFF); // Skip in tests.
#endif // XR_DISABLED
	initialize_modules(MODULE_INITIALIZATION_LEVEL_SERVERS);

	TranslationServer::setup(); // register translations, load them, etc.
	if (!locale.is_empty()) {
		TranslationServer::set_locale(locale);
	}
	TranslationServer::load_project_translations(TranslationServer::get_main_domain());
	ResourceLoader::load_translation_remaps(); // load remaps for resources

	RasterizerDummy::make_current();
	rendering_server = memnew(Renderer());
	rendering_server->init();
	rendering_server->set_render_loop_enabled(false);

	// Initialize ThemeDB early so that scene types can register their theme items.
	// Default theme will be initialized later, after modules and ScriptServer are ready.
	initialize_theme_db();

#ifndef NAVIGATION_3D_DISABLED
	NavigationServer3D::initialize();
#endif // NAVIGATION_3D_DISABLED
#ifndef NAVIGATION_2D_DISABLED
	NavigationServer2D::initialize();
#endif // NAVIGATION_2D_DISABLED
#ifndef PHYSICS_3D_DISABLED
	PhysicsServer3D::initialize();
#endif // PHYSICS_3D_DISABLED
#ifndef PHYSICS_2D_DISABLED
	PhysicsServer2D::initialize();
#endif // PHYSICS_2D_DISABLED

	register_scene_types();
	register_driver_types();

	register_scene_singletons();

	initialize_modules(MODULE_INITIALIZATION_LEVEL_SCENE);

#ifdef TOOLS_ENABLED
	ClassDB::set_current_api(ClassDB::API_EDITOR);
	register_editor_types();

	initialize_modules(MODULE_INITIALIZATION_LEVEL_EDITOR);

	ClassDB::set_current_api(ClassDB::API_CORE);
#endif
	register_platform_apis();

	// Theme needs modules to be initialized so that sub-resources can be loaded.
	ThemeDB::initialize_theme_noproject();

	ERR_FAIL_COND_V(TextServerManager::get_interface_count() == 0, ERR_CANT_CREATE);

	/* Use one with the most features available. */
	int max_features = 0;
	for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
		uint32_t features = TextServerManager::get_interface(i)->get_features();
		int feature_number = 0;
		while (features) {
			feature_number += features & 1;
			features >>= 1;
		}
		if (feature_number >= max_features) {
			max_features = feature_number;
			text_driver_idx = i;
		}
	}
	if (text_driver_idx >= 0) {
		TextServer* ts = TextServerManager::get_interface(text_driver_idx);
		TextServerManager::set_primary_interface(ts);
		if (ts->has_feature(TextServer::FEATURE_USE_SUPPORT_DATA)) {
			ts->load_support_data("res://" + ts->get_support_data_filename());
		}
	}
	else {
		ERR_FAIL_V_MSG(ERR_CANT_CREATE, "TextServer: Unable to create TextServer interface.");
	}

	ClassDB::set_current_api(ClassDB::API_NONE);

	_start_success = true;

	return OK;
}

// The order is the same as in `Main::cleanup()`.
void Main::test_cleanup()
{
	ERR_FAIL_COND(!_start_success);

	Thread::make_main_thread();

	// Printing in the usual way can become problematic during/after cleanup.
	CoreGlobals::print_ready = false;

	for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
		TextServerManager::get_interface(i)->cleanup();
	}

	ResourceLoader::remove_custom_loaders();
	ResourceSaver::remove_custom_savers();
	PropertyListHelper::clear_base_helpers();

#ifdef TOOLS_ENABLED
	uninitialize_modules(MODULE_INITIALIZATION_LEVEL_EDITOR);
	unregister_editor_types();
#endif

	uninitialize_modules(MODULE_INITIALIZATION_LEVEL_SCENE);

	unregister_platform_apis();
	unregister_driver_types();
	unregister_scene_types();

	finalize_theme_db();

	if (rendering_server) {
		rendering_server->sync();
		rendering_server->global_shader_parameters_clear();
		rendering_server->finish();
		memdelete(rendering_server);
	}

#ifndef NAVIGATION_2D_DISABLED
	NavigationServer2D::finalize();
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
	NavigationServer3D::finalize();
#endif // NAVIGATION_3D_DISABLED

	finalize_physics();

	uninitialize_modules(MODULE_INITIALIZATION_LEVEL_SERVERS);
	unregister_server_types();

	EngineDebugger::deinitialize();
	OS::finalize();

#ifdef MINIZIP_ENABLED
	ZipArchive::finalize();
#endif
	PackedData::finalize();
	TranslationServer::finalize();
	TextServerManager::finalize();

	unregister_core_driver_types();
	unregister_core_extensions();
	uninitialize_modules(MODULE_INITIALIZATION_LEVEL_CORE);

	memdelete(engine);

	unregister_core_types();

	String::cleanup();

	OS::finalize_core();

	Thread::release_main_thread();
}
#endif // TESTS_ENABLED

int Main::test_entrypoint(int argc, char* argv[], bool& tests_need_run)
{
	for (int x = 0; x < argc; x++) {
		// Early return to ignore a possible user-provided "--test" argument.
		if ((strlen(argv[x]) == 2) &&
			((strncmp(argv[x], "--", 2) == 0) || (strncmp(argv[x], "++", 2) == 0))) {
			tests_need_run = false;
			return EXIT_SUCCESS;
		}
		if ((strncmp(argv[x], "--test", 6) == 0) && (strlen(argv[x]) == 6)) {
			tests_need_run = true;
#ifdef TESTS_ENABLED
			// TODO: need to come up with different test contexts.
			// Not every test requires high-level functionality like `ClassDB`.
			test_setup();
			int status = test_main(argc, argv);
			test_cleanup();
			return status;
#else
			ERR_PRINT("`--test` was specified on the command line, but this Godot binary was "
					  "compiled without support for unit tests. Aborting.\n"
					  "To be able to run unit tests, use the `tests=yes` SCons option when "
					  "compiling Godot.\n");
			return EXIT_FAILURE;
#endif
		}
	}
	tests_need_run = false;
	return EXIT_SUCCESS;
}

/* Engine initialization
 *
 * Consists of several methods that are called by each platform's specific main(argc, argv).
 * To fully understand engine init, one should therefore start from the platform's main and
 * see how it calls into the Main class' methods.
 *
 * The initialization is typically done in 3 steps (with the setup2 step triggered either
 * automatically by setup, or manually in the platform's main).
 *
 * - setup(execpath, argc, argv, p_second_phase) is the main entry point for all platforms,
 *   responsible for the initialization of all low level singletons and core types, and parsing
 *   command line arguments to configure things accordingly.
 *   If p_second_phase is true, it will chain into setup2() (default behavior). This is
 *   disabled on some platforms (Android, iOS) which trigger the second step in their own time.
 *
 * - setup2(p_main_tid_override) registers high level servers and singletons, displays the
 *   boot splash, then registers higher level types (scene, editor, etc.).
 *
 * - start() is the last step and that's where command line tools can run, or the main loop
 *   can be created eventually and the project settings put into action. That's also where
 *   the editor node is created, if relevant.
 *   start() does it own argument parsing for a subset of the command line arguments described
 *   in help, it's a bit messy and should be globalized with the setup() parsing somehow.
 */

static String game_lib_path;
String s_initial_launch_cwd;

Error Main::setup(const char* execpath, int argc, char* argv[], bool p_second_phase)
{
	Thread::make_main_thread();
	set_current_thread_safe_for_nodes(true);

	OS::initialize();
	s_initial_launch_cwd = OS::get_cwd();

	CoreGlobals::print_ready = true;

#if !defined(OVERRIDE_PATH_ENABLED) && !defined(TOOLS_ENABLED)
	String old_cwd = OS::get_cwd();
#if defined(MACOS_ENABLED) || defined(APPLE_EMBEDDED_ENABLED)
	String new_cwd = OS::get_bundle_resource_dir();
	if (new_cwd.is_empty() || !new_cwd.is_absolute_path()) {
		new_cwd = OS::get_executable_path().get_base_dir();
	}
#else
	String new_cwd = OS::get_executable_path().get_base_dir();
#endif
	if (!new_cwd.is_empty()) {
		OS::set_cwd(new_cwd);
	}
#endif

	// Benchmark tracking must be done after `OS::initialize()` as on some
	// platforms, it's used to set up the time utilities.
	OS::benchmark_begin_measure("Startup", "Main::Setup");

	MAIN_PRINT("Main: Initialize CORE");

	register_core_types();
	register_core_driver_types();

	MAIN_PRINT("Main: Initialize Globals");

	InputMap::initialize();

	// initialize internal ProjectSettings::Data struct
	ProjectSettings::initialize();

	register_core_settings(); // here globals are present

	TranslationServer::initialize();
	Performance::initialize();

	MAIN_PRINT("Main: Parse CMDLine");

	/* argument parsing and main creation */
	List<String> args;
	List<String> main_args;
	List<String> user_args;
	bool adding_user_args = false;
	List<String> platform_args = OS::get_cmdline_platform_args();

	// Add command line arguments.
	for (int i = 0; i < argc; i++) {
		args.push_back(String::utf8(argv[i]));
	}

	// Add arguments received from macOS LaunchService (URL schemas, file associations).
	for (const String& arg : platform_args) {
		args.push_back(arg);
	}

	List<String>::Element* I = args.front();

	while (I) {
		I->get() = unescape_cmdline(I->get().strip_edges());
		I = I->next();
	}

	String audio_driver = "";
	String project_path = ".";
	String debug_uri = "";
#if defined(TOOLS_ENABLED) && (defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED))
	bool test_rd_creation = false;
	bool test_rd_support = false;
#endif
	bool skip_breakpoints = false;
	bool ignore_error_breaks = false;
	String main_pack;
	bool quiet_stdout = false;
	int separate_thread_render = -1; // Tri-state: -1 = not set, 0 = false, 1 = true.

#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
	String remotefs;
	String remotefs_pass;
#endif

	Vector<String> breakpoints;
	bool delta_smoothing_override = false;
	bool load_shell_env = false;

	String rendering_driver = "";
	String rendering_method = "";
	OS::RenderingSource rendering_driver_source = OS::RenderingSource::RENDERING_SOURCE_DEFAULT;
	OS::RenderingSource rendering_method_source = OS::RenderingSource::RENDERING_SOURCE_DEFAULT;
	String default_renderer = "";
	String default_renderer_mobile = "";
	String renderer_hints = "";

	PackedData::initialize();

#ifdef MINIZIP_ENABLED
	ZipArchive::initialize();
	PackedData::add_pack_source(PACK_SOURCE_ZIP);
#endif

	// Exit error code used in the `goto error` conditions.
	// It's returned as the program exit code. ERR_HELP is special cased and handled as success (0).
	Error exit_err = ERR_INVALID_PARAMETER;

	I = args.front();
	while (I) {
		List<String>::Element* N = I->next();

		const String& arg = I->get();

#ifdef MACOS_ENABLED
		// Ignore the process serial number argument passed by macOS Gatekeeper.
		// Otherwise, Godot would try to open a non-existent project on the first start and abort.
		if (arg.begins_with("-psn_")) {
			I = N;
			continue;
		}
#endif

#ifdef TOOLS_ENABLED
		if (arg == "--debug" || arg == "--verbose" || arg == "--disable-crash-handler") {
			forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(arg);
			forwardable_cli_arguments[CLI_SCOPE_PROJECT].push_back(arg);
		}
		if (arg == "--single-window" || arg == "--editor-pseudolocalization") {
			forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(arg);
		}
		if (arg == "--audio-driver" || arg == "--display-driver" || arg == "--rendering-method" ||
			arg == "--rendering-driver" || arg == "--xr-mode" || arg == "-l" ||
			arg == "--language") {
			if (N) {
				forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(arg);
				forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(N->get());
			}
		}
		// If gpu is specified, both editor and debug instances started from editor will inherit.
		if (arg == "--gpu-index") {
			if (N) {
				const String& next_arg = N->get();
				forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(arg);
				forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(next_arg);
				forwardable_cli_arguments[CLI_SCOPE_PROJECT].push_back(arg);
				forwardable_cli_arguments[CLI_SCOPE_PROJECT].push_back(next_arg);
			}
		}
#endif

		if (adding_user_args) {
			user_args.push_back(arg);
		}
		else if (arg == "-h" || arg == "--help" || arg == "/?") { // display help

			show_help = true;
			exit_err = ERR_HELP; // Hack to force an early exit in `main()` with a success code.
			goto error;

		}
		else if (arg == "--version") {
			__print_line(get_full_version_string());
			exit_err = ERR_HELP; // Hack to force an early exit in `main()` with a success code.
			goto error;

		}
		else if (arg == "--build-game") {
			String build_target = s_initial_launch_cwd.is_empty() ? OS::get_cwd() : s_initial_launch_cwd;
			if (N && !N->get().begins_with("-")) {
				build_target = N->get();
				N = N->next();
			}
			bool ok = GameModule::build_project(build_target);
			exit_err = ok ? ERR_HELP : ERR_COMPILATION_FAILED;
			goto error;
		}
		else if (arg == "-v" || arg == "--verbose") { // verbose output

			OS::_verbose_stdout = true;
		}
		else if (arg == "-q" || arg == "--quiet") { // quieter output

			quiet_stdout = true;

		}
		else if (arg == "--no-header") {
			Engine::_print_header = false;

		}
		else if (arg == "--audio-driver") { // audio driver

			if (N) {
				audio_driver = N->get();

				bool found = false;
				for (int i = 0; i < AudioDriverManager::get_driver_count(); i++) {
					if (audio_driver == AudioDriverManager::get_driver(i)->get_name()) {
						found = true;
					}
				}

				if (!found) {
					OS::print("Unknown audio driver '%s', aborting.\nValid options are ",
						audio_driver.utf8().get_data());

					for (int i = 0; i < AudioDriverManager::get_driver_count(); i++) {
						if (i == AudioDriverManager::get_driver_count() - 1) {
							OS::print(" and ");
						}
						else if (i != 0) {
							OS::print(", ");
						}

						OS::print("'%s'", AudioDriverManager::get_driver(i)->get_name());
					}

					OS::print(".\n");

					goto error;
				}

				N = N->next();
			}
			else {
				OS::print("Missing audio driver argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--audio-output-latency") {
			if (N) {
				audio_output_latency = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing audio output latency argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--text-driver") {
			if (N) {
				text_driver = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing text driver argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--display-driver") { // force video driver

			if (N) {
				display_driver = N->get();

				bool found = false;
				for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
					if (display_driver == DisplayServer::get_create_function_name(i)) {
						found = true;
					}
				}

				if (!found) {
					OS::print("Unknown display driver '%s', aborting.\nValid options are ",
						display_driver.utf8().get_data());

					for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
						if (i == DisplayServer::get_create_function_count() - 1) {
							OS::print(" and ");
						}
						else if (i != 0) {
							OS::print(", ");
						}

						OS::print("'%s'", DisplayServer::get_create_function_name(i));
					}

					OS::print(".\n");

					goto error;
				}

				N = N->next();
			}
			else {
				OS::print("Missing display driver argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--rendering-method") {
			if (N) {
				rendering_method = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing renderer name argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--rendering-driver") {
			if (N) {
				rendering_driver = N->get();
				rendering_driver_source = OS::RenderingSource::RENDERING_SOURCE_COMMANDLINE;
				N = N->next();
			}
			else {
				OS::print("Missing rendering driver argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "-f" || arg == "--fullscreen") { // force fullscreen
			init_fullscreen = true;
			window_mode = DisplayServerEnums::WINDOW_MODE_FULLSCREEN;
		}
		else if (arg == "-m" || arg == "--maximized") { // force maximized window
			init_maximized = true;
			window_mode = DisplayServerEnums::WINDOW_MODE_MAXIMIZED;
		}
		else if (arg == "-w" || arg == "--windowed") { // force windowed window

			init_windowed = true;
		}
		else if (arg == "--gpu-index") {
			if (N) {
				Engine::gpu_idx = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing GPU index argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--gpu-validation") {
			Engine::use_validation_layers = true;
#ifdef DEBUG_ENABLED
		}
		else if (arg == "--gpu-abort") {
			Engine::abort_on_gpu_errors = true;
#endif
		}
		else if (arg == "--generate-spirv-debug-info") {
			Engine::generate_spirv_debug_info = true;
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
		}
		else if (arg == "--extra-gpu-memory-tracking") {
			Engine::extra_gpu_memory_tracking = true;
		}
		else if (arg == "--accurate-breadcrumbs") {
			Engine::accurate_breadcrumbs = true;
#endif
		}
		else if (arg == "--tablet-driver") {
			if (N) {
				tablet_driver = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing tablet driver argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--delta-smoothing") {
			if (N) {
				String string = N->get();
				bool recognized = false;
				if (string == "enable") {
					OS::set_delta_smoothing(true);
					delta_smoothing_override = true;
					recognized = true;
				}
				if (string == "disable") {
					OS::set_delta_smoothing(false);
					delta_smoothing_override = false;
					recognized = true;
				}
				if (!recognized) {
					OS::print("Delta-smoothing argument not recognized, aborting.\n");
					goto error;
				}
				N = N->next();
			}
			else {
				OS::print("Missing delta-smoothing argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--single-window") { // force single window

			single_window = true;
		}
		else if (arg == "--accessibility") {
			if (N) {
				String string = N->get();
				if (string == "auto") {
					accessibility_mode =
						AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_AUTO;
					accessibility_mode_set = true;
				}
				else if (string == "always") {
					accessibility_mode =
						AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_ALWAYS;
					accessibility_mode_set = true;
				}
				else if (string == "disabled") {
					accessibility_mode =
						AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_DISABLED;
					accessibility_mode_set = true;
				}
				else {
					OS::print("Accessibility mode argument not recognized, aborting.\n");
					goto error;
				}
				N = N->next();
			}
			else {
				OS::print("Missing accessibility mode argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--accessibility-driver") {
			if (N) {
				String string = N->get();
				accessibility_driver_name = string;
				N = N->next();
			}
			else {
				OS::print("Missing accessibility driver argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "-t" || arg == "--always-on-top") { // force always-on-top window

			init_always_on_top = true;
		}
		else if (arg == "--resolution") { // force resolution

			if (N) {
				String vm = N->get();

				if (!vm.contains_char('x')) { // invalid parameter format

					OS::print("Invalid resolution '%s', it should be e.g. '1280x720'.\n",
						vm.utf8().get_data());
					goto error;
				}

				int w = vm.get_slicec('x', 0).to_int();
				int h = vm.get_slicec('x', 1).to_int();

				if (w <= 0 || h <= 0) {
					OS::print("Invalid resolution '%s', width and height must be above 0.\n",
						vm.utf8().get_data());
					goto error;
				}

				window_size.width = w;
				window_size.height = h;
				force_res = true;

				N = N->next();
			}
			else {
				OS::print("Missing resolution argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--screen") { // set window screen

			if (N) {
				init_screen = N->get().to_int();
				init_use_custom_screen = true;

				N = N->next();
			}
			else {
				OS::print("Missing screen argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--position") { // set window position

			if (N) {
				String vm = N->get();

				if (!vm.contains_char(',')) { // invalid parameter format

					OS::print("Invalid position '%s', it should be e.g. '80,128'.\n",
						vm.utf8().get_data());
					goto error;
				}

				int x = vm.get_slicec(',', 0).to_int();
				int y = vm.get_slicec(',', 1).to_int();

				init_custom_pos = Point2(x, y);
				init_use_custom_pos = true;

				N = N->next();
			}
			else {
				OS::print("Missing position argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--headless") { // enable headless mode (no audio, no rendering).

			audio_driver = NULL_AUDIO_DRIVER;
			display_driver = NULL_DISPLAY_DRIVER;

		}
		else if (arg == "--embedded") { // Enable embedded mode.
#ifdef MACOS_ENABLED
			display_driver = EMBEDDED_DISPLAY_DRIVER;
#else
			OS::print("--embedded is only supported on macOS, aborting.\n");
			goto error;
#endif
		}
		else if (arg == "--log-file") { // write to log file

			if (N) {
				log_file = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing log file path argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--profiling") { // enable profiling

			use_debug_profiler = true;

		}
		else if (arg == "-l" || arg == "--language") { // language

			if (N) {
				locale = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing language argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--remote-fs") { // remote filesystem

#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
			if (N) {
				remotefs = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing remote filesystem address, aborting.\n");
				goto error;
			}
#else
			ERR_PRINT("`--remote-fs` was specified on the command line, but this Godot binary was "
					  "compiled without debug. Aborting.\n"
					  "To be able to use it, use the `target=template_debug` SCons option when "
					  "compiling Godot.\n");
#endif // defined(DEBUG_ENABLED) || defined (TOOLS_ENABLED)
		}
		else if (arg == "--remote-fs-password") { // remote filesystem password

#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
			if (N) {
				remotefs_pass = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing remote filesystem password, aborting.\n");
				goto error;
			}
#else
			ERR_PRINT("`--remote-fs-password` was specified on the command line, but this Godot "
					  "binary was compiled without debug. Aborting.\n"
					  "To be able to use it, use the `target=template_debug` SCons option when "
					  "compiling Godot.\n");
			goto error;
#endif										   // defined(DEBUG_ENABLED) || defined (TOOLS_ENABLED)
		}
		else if (arg == "--render-thread") { // render thread mode

			if (N) {
				if (N->get() == "safe") {
					separate_thread_render = 0;
#ifndef DISABLE_DEPRECATED
				}
				else if (N->get() == "unsafe") {
					OS::print("The --render-thread unsafe option is unsupported "
							  "in Godot 4 and will be removed.\n");
					separate_thread_render = 0;
#endif
				}
				else if (N->get() == "separate") {
					separate_thread_render = 1;
				}
				else {
					OS::print("Unknown render thread mode, aborting.\n");
#ifdef DISABLE_DEPRECATED
					OS::print("Valid options are 'safe' and 'separate'.\n");
#else
					OS::print("Valid options are 'unsafe', 'safe' and 'separate'.\n");
#endif
					goto error;
				}

				N = N->next();
			}
			else {
				OS::print("Missing render thread mode argument, aborting.\n");
				goto error;
			}
#ifdef TOOLS_ENABLED
		}
		else if (arg == "-e" || arg == "--editor") { // starts editor

			editor = true;
		}
		else if (arg == "-p" || arg == "--project-manager") { // starts project manager
			project_manager = true;
		}
		else if (arg == "--recovery-mode") { // Enables recovery mode.
			recovery_mode = true;
		}
		else if (arg == "--debug-server") {
			if (N) {
				debug_server_uri = N->get();
				if (!debug_server_uri.contains("://")) { // wrong address
					OS::print("Invalid debug server uri. It should be of the form "
							  "<protocol>://<bind_address>:<port>.\n");
					goto error;
				}
				N = N->next();
			}
			else {
				OS::print("Missing remote debug server uri, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--single-threaded-scene") {
			single_threaded_scene = true;
		}
		else if (arg == "--build-solutions") { // Build the scripting solution such C#

			auto_build_solutions = true;
			editor = true;
			cmdline_tool = true;
		}
		else if (arg == "--dump-gdextension-interface") {
			// Register as an editor instance to use low-end fallback if relevant.
			editor = true;
			cmdline_tool = true;
			dump_gdextension_interface_header = true;
			__print_line("Dumping GDExtension interface header file");
			// Hack. Not needed but otherwise we end up detecting that this should
			// run the project instead of a cmdline tool.
			// Needs full refactoring to fix properly.
			main_args.push_back(arg);
		}
		else if (arg == "--dump-gdextension-interface-json") {
			// Register as an editor instance to use low-end fallback if relevant.
			editor = true;
			cmdline_tool = true;
			dump_gdextension_interface = true;
			__print_line("Dumping GDExtension interface json file");
			// Hack. Not needed but otherwise we end up detecting that this should
			// run the project instead of a cmdline tool.
			// Needs full refactoring to fix properly.
			main_args.push_back(arg);
		}
		else if (arg == "--dump-extension-api") {
			// Register as an editor instance to use low-end fallback if relevant.
			editor = true;
			cmdline_tool = true;
			dump_extension_api = true;
			__print_line("Dumping Extension API");
			// Hack. Not needed but otherwise we end up detecting that this should
			// run the project instead of a cmdline tool.
			// Needs full refactoring to fix properly.
			main_args.push_back(arg);
		}
		else if (arg == "--dump-extension-api-with-docs") {
			// Register as an editor instance to use low-end fallback if relevant.
			editor = true;
			cmdline_tool = true;
			dump_extension_api = true;
			include_docs_in_extension_api_dump = true;
			__print_line("Dumping Extension API including documentation");
			// Hack. Not needed but otherwise we end up detecting that this should
			// run the project instead of a cmdline tool.
			// Needs full refactoring to fix properly.
			main_args.push_back(arg);
		}
		else if (arg == "--validate-extension-api") {
			// Register as an editor instance to use low-end fallback if relevant.
			editor = true;
			cmdline_tool = true;
			validate_extension_api = true;
			// Hack. Not needed but otherwise we end up detecting that this should
			// run the project instead of a cmdline tool.
			// Needs full refactoring to fix properly.
			main_args.push_back(arg);

			if (N) {
				validate_extension_api_file = N->get();

				N = N->next();
			}
			else {
				OS::print(
					"Missing file to load argument after --validate-extension-api, aborting.");
				goto error;
			}
		}
		else if (arg == "--import") {
			editor = true;
			cmdline_tool = true;
			wait_for_import = true;
			quit_after = 1;
		}
		else if (arg == "--export-release" || arg == "--export-debug" || arg == "--export-pack" ||
				   arg == "--export-patch") { // Export project
			// Actually handling is done in start().
			editor = true;
			cmdline_tool = true;
			wait_for_import = true;
			main_args.push_back(arg);
		}
		else if (arg == "--patches") {
			if (N) {
				// Actually handling is done in start().
				main_args.push_back(arg);
				main_args.push_back(N->get());

				N = N->next();
			}
			else {
				OS::print("Missing comma-separated list of patches after --patches, aborting.\n");
				goto error;
			}
#ifndef DISABLE_DEPRECATED
		}
		else if (arg == "--export") { // For users used to 3.x syntax.
			OS::print(
				"The Godot 3 --export option was changed to more explicit --export-release / "
				"--export-debug / --export-pack options.\nSee the --help output for details.\n");
			goto error;
		}
		else if (arg == "--convert-3to4" || arg == "--validate-conversion-3to4") {
			cmdline_tool = true;
			main_args.push_back(arg);
#endif // DISABLE_DEPRECATED
		}
		else if (arg == "--doctool") {
			// Actually handling is done in start().
			cmdline_tool = true;

			// `--doctool` implies `--headless` to avoid spawning an unnecessary window
			// and speed up class reference generation.
			audio_driver = NULL_AUDIO_DRIVER;
			display_driver = NULL_DISPLAY_DRIVER;
			main_args.push_back(arg);
#ifdef MODULE_GDSCRIPT_ENABLED
		}
		else if (arg == "--gdscript-docs") {
			if (N) {
				project_path = N->get();
				// Will be handled in start()
				main_args.push_back(arg);
				main_args.push_back(N->get());
				N = N->next();
				// GDScript docgen requires Autoloads, but loading those also creates a main loop.
				// This forces main loop to quit without adding more GDScript-specific exceptions to
				// setup.
				quit_after = 1;
			}
			else {
				OS::print("Missing relative or absolute path to project for "
						  "--gdscript-docs, aborting.\n");
				goto error;
			}
#endif // MODULE_GDSCRIPT_ENABLED
#endif // TOOLS_ENABLED

		}
		else if (arg == "--path") { // set path of project to start or edit
#if defined(OVERRIDE_PATH_ENABLED)
			if (N) {
				String p = N->get();
				if (OS::set_cwd(p) != OK) {
					OS::print(
						"Invalid project path specified: \"%s\", aborting.\n", p.utf8().get_data());
					goto error;
				}
				N = N->next();
			}
			else {
				OS::print("Missing relative or absolute path, aborting.\n");
				goto error;
			}
#else
			ERR_PRINT("`--path` was specified on the command line, but this Godot binary was "
					  "compiled without support for path overrides. Aborting.\n"
					  "To be able to use it, use the `disable_path_overrides=no` SCons option when "
					  "compiling Godot.\n");
			goto error;
#endif								  // defined(OVERRIDE_PATH_ENABLED)
		}
		else if (arg == "--game-lib") {
			if (N) {
				game_lib_path = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing path to dynamic game module for --game-lib, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--quit") { // Auto quit at the end of the first main loop iteration
			quit_after = 1;
#ifdef TOOLS_ENABLED
			wait_for_import = true;
#endif
		}
		else if (arg == "--quit-after") { // Quit after the given number of iterations
			if (N) {

				quit_after = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing number of iterations, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--game-lib") {
			if (N) {
				game_lib_path = N->get();
				main_args.push_back(arg);
				main_args.push_back(game_lib_path);
				N = N->next();
			}
			else {
				OS::print("Missing path to game library after --game-lib, aborting.\n");
				goto error;
			}
		}
		else if (arg.ends_with("project.vltr")) {
#if defined(OVERRIDE_PATH_ENABLED)
			String path;
			String file = arg;
			int sep = MAX(file.rfind_char('/'), file.rfind_char('\\'));
			if (sep == -1) {
				path = ".";
			}
			else {
				path = file.substr(0, sep);
			}
			if (OS::set_cwd(path) == OK) {
				// path already specified, don't override
			}
			else {
				project_path = path;
			}
#ifdef TOOLS_ENABLED
			editor = true;
#endif
#else
			ERR_PRINT("`project.vltr` path was specified on the command line, but this Godot "
					  "binary was compiled without support for path overrides. Aborting.\n"
					  "To be able to use it, use the `disable_path_overrides=no` SCons option when "
					  "compiling Godot.\n");
			goto error;
#endif														// defined(OVERRIDE_PATH_ENABLED)
		}
		else if (arg == "-b" || arg == "--breakpoints") { // add breakpoints

			if (N) {
				String bplist = N->get();
				breakpoints = bplist.split(",");
				N = N->next();
			}
			else {
				OS::print("Missing list of breakpoints, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--max-fps") { // set maximum rendered FPS

			if (N) {
				max_fps = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing maximum FPS argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--frame-delay") { // force frame delay

			if (N) {
				frame_delay = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing frame delay argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--time-scale") { // force time scale

			if (N) {
				Engine::set_time_scale(N->get().to_float());
				N = N->next();
			}
			else {
				OS::print("Missing time scale argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--main-pack") {
// Note: main-pack is always used on web and can't be disabled.
// Note: main-pack can be used on Android so long as it's located within the 'assets' directory
// which is in the executable.
#if defined(OVERRIDE_PATH_ENABLED) || defined(WEB_ENABLED) || defined(ANDROID_ENABLED)
			if (N) {
				main_pack = N->get();
				N = N->next();

#if defined(ANDROID_ENABLED) && !defined(OVERRIDE_PATH_ENABLED)
				// Validate that `main_pack` is located within the 'assets' directory.
				Ref<FileAccess> main_pack_fa = FileAccess::create_for_path(main_pack);
				if (main_pack_fa.is_valid()) {
					if (main_pack_fa->get_access_type() != FileAccess::ACCESS_RESOURCES) {
						ERR_PRINT("--main-pack is attempting to load from outside of the "
								  "executable, but this Godot binary was compiled without support "
								  "for path overrides. Aborting.\n"
								  "To be able to use it, use the `disable_path_overrides=no` SCons "
								  "option when compiling Godot.\n");
						goto error;
					}
				}
				else {
					ERR_PRINT("Invalid path to main pack file, aborting.\n");
					goto error;
				}
#endif // defined(ANDROID_ENABLED) && !defined(OVERRIDE_PATH_ENABLED)
			}
			else {
				OS::print("Missing path to main pack file, aborting.\n");
				goto error;
			}
#else
			ERR_PRINT("`--main-pack` was specified on the command line, but this Godot binary was "
					  "compiled without support for path overrides. Aborting.\n"
					  "To be able to use it, use the `disable_path_overrides=no` SCons option when "
					  "compiling Godot.\n");
			goto error;
#endif // defined(OVERRIDE_PATH_ENABLED) || defined(WEB_ENABLED) || defined(ANDROID_ENABLED)

		}
		else if (arg == "-d" || arg == "--debug") {
			debug_uri = "local://";
			OS::_debug_stdout = true;
#if defined(DEBUG_ENABLED)
		}
		else if (arg == "--debug-collisions") {
			debug_collisions = true;
		}
		else if (arg == "--debug-paths") {
			debug_paths = true;
		}
		else if (arg == "--debug-navigation") {
			debug_navigation = true;
		}
		else if (arg == "--debug-avoidance") {
			debug_avoidance = true;
		}
		else if (arg == "--debug-canvas-item-redraw") {
			debug_canvas_item_redraw = true;
		}
		else if (arg == "--debug-mute-audio") {
			debug_mute_audio = true;
#endif // defined(DEBUG_ENABLED)
#if defined(TOOLS_ENABLED) && (defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED))
		}
		else if (arg == "--test-rd-support") {
			test_rd_support = true;
		}
		else if (arg == "--test-rd-creation") {
			test_rd_creation = true;
#endif // defined(TOOLS_ENABLED) && (defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED))
		}
		else if (arg == "--remote-debug") {
#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
			if (N) {
				debug_uri = N->get();
				if (!debug_uri.contains("://")) { // wrong address
					OS::print("Invalid debug host address, it should be of the "
							  "form <protocol>://<host/IP>:<port>.\n");
					goto error;
				}
				N = N->next();
			}
			else {
				OS::print("Missing remote debug host address, aborting.\n");
				goto error;
			}
#else
			ERR_PRINT("`--remote-debug` was specified on the command line, but this Godot binary "
					  "was compiled without debug. Aborting.\n"
					  "To be able to use it, use the `target=template_debug` SCons option when "
					  "compiling Godot.\n");
			goto error;
#endif										// defined(DEBUG_ENABLED) || defined (TOOLS_ENABLED)
		}
		else if (arg == "--editor-pid") { // not exposed to user
			if (N) {
				editor_pid = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing editor PID argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--disable-render-loop") {
			disable_render_loop = true;
		}
		else if (arg == "--fixed-fps") {
			if (N) {
				fixed_fps = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing fixed-fps argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--write-movie") {
			if (N) {
				Engine::set_write_movie_path(N->get());
				N = N->next();
				if (fixed_fps == -1) {
					fixed_fps = 60;
				}
				OS::_writing_movie = true;
			}
			else {
				OS::print("Missing write-movie argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--disable-vsync") {
			disable_vsync = true;
		}
		else if (arg == "--print-fps") {
			print_fps = true;
#ifdef TOOLS_ENABLED
		}
		else if (arg == "--editor-pseudolocalization") {
			editor_pseudolocalization = true;
			main_args.push_back(arg);
#endif // TOOLS_ENABLED
		}
		else if (arg == "--gpu-profile") {
			profile_gpu = true;
		}
		else if (arg == "--disable-crash-handler") {
			OS::disable_crash_handler();
		}
		else if (arg == "--skip-breakpoints") {
			skip_breakpoints = true;
		}
		else if (I->get() == "--ignore-error-breaks") {
			ignore_error_breaks = true;
#ifndef XR_DISABLED
		}
		else if (arg == "--xr-mode") {
			if (N) {
				String xr_mode = N->get().to_lower();
				N = N->next();
				if (xr_mode == "default") {
					XRServer::set_xr_mode(XRServer::XRMODE_DEFAULT);
				}
				else if (xr_mode == "off") {
					XRServer::set_xr_mode(XRServer::XRMODE_OFF);
				}
				else if (xr_mode == "on") {
					XRServer::set_xr_mode(XRServer::XRMODE_ON);
				}
				else {
					OS::print("Unknown --xr-mode argument \"%s\", aborting.\n",
						xr_mode.ascii().get_data());
					goto error;
				}
			}
			else {
				OS::print("Missing --xr-mode argument, aborting.\n");
				goto error;
			}
#endif // XR_DISABLED
		}
		else if (arg == "--benchmark") {
			OS::set_use_benchmark(true);
		}
		else if (arg == "--benchmark-file") {
			if (N) {
				OS::set_use_benchmark(true);
				String benchmark_file = N->get();
				OS::set_benchmark_file(benchmark_file);
				N = N->next();
			}
			else {
				OS::print("Missing <path> argument for --benchmark-file <path>.\n");
				goto error;
			}
#if defined(TOOLS_ENABLED) && defined(MODULE_GDSCRIPT_ENABLED) && !defined(GDSCRIPT_NO_LSP)
		}
		else if (arg == "--lsp-port") {
			if (N) {
				int port_override = N->get().to_int();
				if (port_override < 0 || port_override > 65535) {
					OS::print(
						"<port> argument for --lsp-port <port> must be between 0 and 65535.\n");
					goto error;
				}
				GDScriptLanguageServer::port_override = port_override;
				N = N->next();
			}
			else {
				OS::print("Missing <port> argument for --lsp-port <port>.\n");
				goto error;
			}
#endif // TOOLS_ENABLED && MODULE_GDSCRIPT_ENABLED && !GDSCRIPT_NO_LSP
#if defined(TOOLS_ENABLED)
		}
		else if (arg == "--dap-port") {
			if (N) {
				int port_override = N->get().to_int();
				if (port_override < 0 || port_override > 65535) {
					OS::print(
						"<port> argument for --dap-port <port> must be between 0 and 65535.\n");
					goto error;
				}
				(void)port_override;
				N = N->next();
			}
			else {
				OS::print("Missing <port> argument for --dap-port <port>.\n");
				goto error;
			}
#endif // TOOLS_ENABLED
		}
		else if (arg == "--wid") {
			if (N) {
				init_embed_parent_window_id = N->get().to_int();
				if (init_embed_parent_window_id == 0) {
					OS::print(
						"<window_id> argument for --wid <window_id> must be different then 0.\n");
					goto error;
				}

				OS::_embedded_in_editor = true;
				Engine::set_embedded_in_editor(true);

				N = N->next();
			}
			else {
				OS::print("Missing <window_id> argument for --wid <window_id>.\n");
				goto error;
			}

		}
		else if (arg == "--" || arg == "++") {
			adding_user_args = true;
		}
		else {
			main_args.push_back(arg);
		}

		I = N;
	}

#ifdef TOOLS_ENABLED
	if (editor && project_manager) {
		OS::print("Error: Command line arguments implied opening both editor and "
				  "project manager, which is not possible. Aborting.\n");
		goto error;
	}
#endif

#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
	// Network file system needs to be configured before globals, since globals are based on the
	// 'project.vltr' file which will only be available through the network if this is enabled
	if (!remotefs.is_empty()) {
		int port;
		if (remotefs.contains_char(':')) {
			port = remotefs.get_slicec(':', 1).to_int();
			remotefs = remotefs.get_slicec(':', 0);
		}
		else {
			port = 6010;
		}
		Error err = OS::setup_remote_filesystem(remotefs, port, remotefs_pass, project_path);

		if (err) {
			OS::printerr(
				"Could not connect to remotefs: %s:%i.\n", remotefs.utf8().get_data(), port);
			goto error;
		}
	}
#endif // defined(DEBUG_ENABLED) || defined (TOOLS_ENABLED)

	OS::_in_editor = editor;
	if (ProjectSettings::setup(project_path, main_pack, false, editor) == OK) {
#ifdef TOOLS_ENABLED
		found_project = true;
#endif
		const VoltaireProjectFile& proj = ProjectSettings::get_project();

		if (!force_res && !project_manager && !editor &&
				proj.config.window_width > 0 && proj.config.window_height > 0) {
			window_size.width = (int)proj.config.window_width;
			window_size.height = (int)proj.config.window_height;
		}
		if (!disable_vsync) {
			window_vsync_mode = (proj.header.flags & PROJECT_FLAG_VSYNC)
										? DisplayServerEnums::VSYNC_ENABLED
										: DisplayServerEnums::VSYNC_DISABLED;
		}
		if (!editor && !project_manager) {
			if (proj.header.flags & PROJECT_FLAG_BORDERLESS) {
				window_flags |= DisplayServerEnums::WINDOW_FLAG_BORDERLESS_BIT;
			}
			if (!(proj.header.flags & PROJECT_FLAG_RESIZABLE)) {
				window_flags |= DisplayServerEnums::WINDOW_FLAG_RESIZE_DISABLED_BIT;
			}
		}
		if (proj.config.physics_ticks_per_second > 0) {
			Engine::set_physics_ticks_per_second((int)proj.config.physics_ticks_per_second);
		}
	}
	else {
#ifdef TOOLS_ENABLED
		editor = false;
#else
		String error_msg = "Error: Couldn't load project data at path \"" +
						   (project_path == "." ? OS::get_cwd() : project_path) +
						   "\". Is the .pck file missing?\n\n";
#if !defined(OVERRIDE_PATH_ENABLED) && !defined(TOOLS_ENABLED)
		String exec_path = OS::get_executable_path();
		String exec_basename = exec_path.get_file().get_basename();

		if (FileAccess::exists(old_cwd.path_join(exec_basename + ".pck"))) {
			error_msg += "\"" + exec_basename +
						 ".pck\" was found in the current working directory. To be able to load a "
						 "project from the CWD, use the `disable_path_overrides=no` SCons option "
						 "when compiling Godot.\n";
		}
		else if (FileAccess::exists(old_cwd.path_join("project.vltr"))) {
			error_msg += "\"project.vltr\" was found in the current working directory. To be able "
						 "to load a project from the CWD, use the `disable_path_overrides=no` "
						 "SCons option when compiling Godot.\n";
		}
		else {
			error_msg += "If you've renamed the executable, the associated .pck file should also "
						 "be renamed to match the executable's name (without the extension).\n";
		}
#else
		error_msg += "If you've renamed the executable, the associated .pck file should also be "
					 "renamed to match the executable's name (without the extension).\n";
#endif
		ERR_PRINT(error_msg);

		OS::alert(error_msg);

		goto error;
#endif
	}

	if (game_lib_path.is_empty() && !project_manager && !OS::_in_editor) {
		String res_dir = ProjectSettings::get_resource_path();
		if (res_dir.is_empty()) {
			res_dir = OS::get_cwd();
		}
		const char* candidates[] = {
#if defined(WINDOWS_ENABLED)
			"bin/game.dll", "game.dll", "bin/libgame.dll", "libgame.dll",
#elif defined(MACOS_ENABLED) || defined(APPLE_EMBEDDED_ENABLED)
			"bin/libgame.dylib", "libgame.dylib", "bin/game.dylib", "game.dylib",
#elif defined(WEB_ENABLED)
			"bin/libgame.wasm", "libgame.wasm", "bin/game.wasm", "game.wasm",
#else
			"bin/libgame.so", "libgame.so",
#endif
		};
		for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
			String cand = res_dir.path_join(candidates[i]);
			if (FileAccess::exists(cand)) {
				game_lib_path = cand;
				break;
			}
		}
	}

#ifdef TOOLS_ENABLED
	if (!project_manager && !editor) {
		// If we didn't find a project, we fall back to the project manager.
		project_manager = !found_project && !cmdline_tool && game_lib_path.is_empty();
	}

	{
		// Synced with
		// https://github.com/baldurk/renderdoc/blob/2b01465c7/renderdoc/driver/vulkan/vk_layer.cpp#L118-L165
		LocalVector<String> layers_to_disable = {
			"DISABLE_RTSS_LAYER",							   // GH-57937.
			"DISABLE_VULKAN_OBS_CAPTURE",					   // GH-103800.
			"DISABLE_VULKAN_OW_OBS_CAPTURE",				   // GH-104154.
			"DISABLE_SAMPLE_LAYER",							   // GH-104154.
			"DISABLE_GAMEPP_LAYER",							   // GH-104154.
			"DISABLE_VK_LAYER_TENCENT_wegame_cross_overlay_1", // GH-104154.
			// "NODEVICE_SELECT", // Kept as it's useful - GH-104592.
			"VK_LAYER_bandicam_helper_DEBUG_1",	  // GH-101480.
			"DISABLE_VK_LAYER_bandicam_helper_1", // GH-101480.
			"DISABLE_VK_LAYER_reshade_1",		  // GH-70849.
			"DISABLE_VK_LAYER_GPUOpen_GRS",		  // GH-104154.
			"DISABLE_LAYER",					  // GH-104154 (fpsmon).
			"DISABLE_MANGOHUD",					  // GH-57403.
			"DISABLE_VKBASALT",
			"DISABLE_FOSSILIZE", // GH-115139.
		};

#if defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED)
		if (editor || project_manager || test_rd_support || test_rd_creation) {
#else
		if (editor || project_manager) {
#endif
			// Disable Vulkan overlays in editor, they cause various issues.
			for (const String& layer_disable : layers_to_disable) {
				OS::set_environment(layer_disable, "1");
			}
		}
		else {
			// Re-allow using Vulkan overlays, disabled while using the editor.
			for (const String& layer_disable : layers_to_disable) {
				OS::unset_environment(layer_disable);
			}
		}
	}
#endif

#if defined(TOOLS_ENABLED) && (defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED))
	if (test_rd_support) {
		// Test Rendering Device creation and exit.

		OS::set_crash_handler_silent();
		if (OS::_test_create_rendering_device(display_driver)) {
			exit_err = ERR_HELP;
		}
		else {
			exit_err = ERR_UNAVAILABLE;
		}
		goto error;
	}
	else if (test_rd_creation) {
		// Test OpenGL context and Rendering Device simultaneous creation and exit.

		OS::set_crash_handler_silent();
		if (OS::_test_create_rendering_device_and_gl(display_driver)) {
			exit_err = ERR_HELP;
		}
		else {
			exit_err = ERR_UNAVAILABLE;
		}
		goto error;
	}
#endif

#ifdef TOOLS_ENABLED
	if (editor) {
		Engine::set_editor_hint(true);
		Engine::set_extension_reloading_enabled(true);

		// Create initialization lock file to detect crashes during startup.
		OS::create_lock_file();

		main_args.push_back("--editor");
		if (!init_windowed && !init_fullscreen) {
			init_maximized = true;
			window_mode = DisplayServerEnums::WINDOW_MODE_MAXIMIZED;
		}
	}

	if (project_manager) {
		Engine::set_project_manager_hint(true);
	}

	if (recovery_mode) {
		if (project_manager || !editor) {
			OS::print("Error: Recovery mode can only be used in the editor. Aborting.\n");
			goto error;
		}

		Engine::set_recovery_mode_hint(true);
	}
#endif

	OS::set_cmdline(execpath, main_args, user_args);

	if (max_fps >= 0) {
		Engine::set_max_fps(max_fps);
	}

	// Initialize user data dir.
	OS::ensure_user_data_dir();

	register_early_core_singletons();
	register_core_extensions(); // core extensions must be registered after globals setup and before
								// display

	if (!editor) {
		ResourceUID::enable_reverse_cache();
	}
	ResourceUID::load_from_cache(true);	   // Load UUIDs from cache.
	ProjectSettings::fix_autoload_paths(); // Handles autoloads saved as UID.

	if (ProjectSettings::has_custom_feature("dedicated_server")) {
		audio_driver = NULL_AUDIO_DRIVER;
		display_driver = NULL_DISPLAY_DRIVER;
	}

#ifdef TOOLS_ENABLED
	if (editor) {
		PackedData::set_disabled(true);
	}
#endif

	// If `--log-file` is used to override the log path, allow creating logs for the project manager
	// or editor and even if file logging is disabled in the Project Settings.
	// `--log-file` can be used with any path (including absolute paths outside the project folder),
	// so check for filesystem access if it's used.
	if (FileAccess::get_create_func(
			!log_file.is_empty() ? FileAccess::ACCESS_FILESYSTEM : FileAccess::ACCESS_USERDATA) &&
		(!log_file.is_empty())) {
		// Don't create logs for the project manager as they would be written to
		// the current working directory, which is inconvenient.
		String base_path;
		int max_files;
		if (!log_file.is_empty()) {
			base_path = log_file;
			// Ensure log file name respects the specified override by disabling log rotation.
			max_files = 1;
		}
		OS::add_logger(memnew(Logger(base_path, max_files)));
	}

	if (main_args.is_empty() && game_lib_path.is_empty()) {
#ifdef TOOLS_ENABLED
		if (!editor && !project_manager && !found_project) {
#endif
			const String error_msg =
				"Error: Can't run project: no main scene defined in the project.\n";
			OS::print("%s", error_msg.utf8().get_data());
			OS::alert(error_msg);
			goto error;
#ifdef TOOLS_ENABLED
		}
#endif
	}

	if (editor || project_manager) {
		Engine::set_editor_hint(true);
		use_custom_res = false;
		InputMap::load_default(); // keys for editor
	}
	else {
		InputMap::load_from_project_settings(); // keys for game
	}

	if (quiet_stdout) {
		CoreGlobals::print_line_enabled = false;
	}

	// Start with RenderingDevice-based backends.
#ifdef RD_ENABLED
	renderer_hints = "forward_plus,mobile";
	default_renderer_mobile = "mobile";
#endif

	// And Compatibility next, or first if Vulkan is disabled.
#ifdef GLES3_ENABLED
	if (!renderer_hints.is_empty()) {
		renderer_hints += ",";
	}
	renderer_hints += "gl_compatibility";
	if (default_renderer_mobile.is_empty()) {
		default_renderer_mobile = "gl_compatibility";
	}
#endif

	// Probe hardware capabilities directly if no rendering driver was explicitly set on CLI.
	if (rendering_driver.is_empty()) {
		String probe_display =
			display_driver.is_empty() ? DisplayServer::get_create_function_name(0) : display_driver;

#if defined(RD_ENABLED) && defined(VULKAN_ENABLED)
		if (OS::_test_create_rendering_device(probe_display)) {
			rendering_driver = "vulkan";
			if (rendering_method.is_empty()) {
				rendering_method = "forward_plus";
			}
		}
#endif

#if defined(GLES3_ENABLED)
		if (rendering_driver.is_empty()) {
			rendering_driver = "opengl3";
			if (rendering_method.is_empty()) {
				rendering_method = "gl_compatibility";
			}
		}
#endif

		if (rendering_driver.is_empty()) {
			OS::print("FATAL: No supported rendering backend detected on this system.\n");
			exit_err = ERR_UNAVAILABLE;
			goto error;
		}
	}

	if (!rendering_method.is_empty()) {
		if (rendering_method != "forward_plus" && rendering_method != "mobile" &&
			rendering_method != "gl_compatibility" && rendering_method != "dummy") {
			OS::print("Unknown rendering method '%s', aborting.\nValid options are ",
				rendering_method.utf8().get_data());

			Vector<String> rendering_method_hints = renderer_hints.split(",");
			rendering_method_hints.push_back("dummy");
			for (int i = 0; i < rendering_method_hints.size(); i++) {
				if (i == rendering_method_hints.size() - 1) {
					OS::print(" and ");
				}
				else if (i != 0) {
					OS::print(", ");
				}
				OS::print("'%s'", rendering_method_hints[i].utf8().get_data());
			}

			OS::print(".\n");
			goto error;
		}
	}
	if (renderer_hints.is_empty()) {
		renderer_hints = "dummy";
	}

	if (!rendering_driver.is_empty()) {
		// As the rendering drivers available may depend on the display driver and renderer
		// selected, we can't do an exhaustive check here, but we can look through all
		// the options in all the display drivers for a match.

		bool found = false;
		for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
			Vector<String> r_drivers = DisplayServer::get_create_function_rendering_drivers(i);

			for (int d = 0; d < r_drivers.size(); d++) {
				if (rendering_driver == r_drivers[d]) {
					found = true;
					break;
				}
			}
		}

		if (!found) {
			OS::print("Unknown rendering driver '%s', aborting.\nValid options are ",
				rendering_driver.utf8().get_data());

			// Deduplicate driver entries, as a rendering driver may be supported by several display
			// servers.
			Vector<String> unique_rendering_drivers;
			for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
				Vector<String> r_drivers = DisplayServer::get_create_function_rendering_drivers(i);

				for (int d = 0; d < r_drivers.size(); d++) {
					if (!unique_rendering_drivers.has(r_drivers[d])) {
						unique_rendering_drivers.append(r_drivers[d]);
					}
				}
			}

			for (int i = 0; i < unique_rendering_drivers.size(); i++) {
				if (i == unique_rendering_drivers.size() - 1) {
					OS::print(" and ");
				}
				else if (i != 0) {
					OS::print(", ");
				}
				OS::print("'%s'", unique_rendering_drivers[i].utf8().get_data());
			}

			OS::print(".\n");

			goto error;
		}

		// Set a default renderer if none selected. Try to choose one that matches the driver.
		if (rendering_method.is_empty()) {
			if (rendering_driver == "dummy") {
				rendering_method = "dummy";
			}
			else if (rendering_driver == "opengl3" || rendering_driver == "opengl3_angle" ||
					   rendering_driver == "opengl3_es") {
				rendering_method = "gl_compatibility";
			}
			else {
				rendering_method = "forward_plus";
			}
		}

		// Now validate whether the selected driver matches with the renderer.
		bool valid_combination = false;
		Vector<String> available_drivers;
		if (rendering_method == "forward_plus" || rendering_method == "mobile") {
#ifdef VULKAN_ENABLED
			available_drivers.push_back("vulkan");
#endif
#ifdef D3D12_ENABLED
			available_drivers.push_back("d3d12");
#endif
#ifdef METAL_ENABLED
			available_drivers.push_back("metal");
#endif
		}
#ifdef GLES3_ENABLED
		if (rendering_method == "gl_compatibility") {
			available_drivers.push_back("opengl3");
			available_drivers.push_back("opengl3_angle");
			available_drivers.push_back("opengl3_es");
		}
#endif
		if (rendering_method == "dummy") {
			available_drivers.push_back("dummy");
		}
		if (available_drivers.is_empty()) {
			OS::print(
				"Unknown renderer name '%s', aborting.\n", rendering_method.utf8().get_data());
			goto error;
		}

		for (int i = 0; i < available_drivers.size(); i++) {
			if (rendering_driver == available_drivers[i]) {
				valid_combination = true;
				break;
			}
		}

		if (!valid_combination) {
			OS::print("Invalid renderer/driver combination '%s' and '%s', "
					  "aborting. %s only supports the following drivers ",
				rendering_method.utf8().get_data(), rendering_driver.utf8().get_data(),
				rendering_method.utf8().get_data());

			for (int d = 0; d < available_drivers.size(); d++) {
				OS::print("'%s', ", available_drivers[d].utf8().get_data());
			}

			OS::print(".\n");

			goto error;
		}
	}

	default_renderer = renderer_hints.get_slicec(',', 0);

	if (rendering_driver.is_empty()) {
		if (rendering_method == "dummy") {
			rendering_driver = "dummy";
		}
	}

	// always convert to lower case for consistency in the code
	rendering_driver = rendering_driver.to_lower();

	OS::set_current_rendering_driver_name(rendering_driver, rendering_driver_source);
	OS::set_current_rendering_method(rendering_method, rendering_method_source);

#ifdef TOOLS_ENABLED
	if (!force_res && project_manager) {
		// Ensure splash screen size matches the project manager window size
		// (see `editor/project_manager.cpp` for defaults).
		window_size.width = ProjectManager::DEFAULT_WINDOW_WIDTH;
		window_size.height = ProjectManager::DEFAULT_WINDOW_HEIGHT;
	}
#endif

#ifdef TOOLS_ENABLED
	if (editor || project_manager) {
		// The editor and project manager always detect and use hiDPI if needed.
		OS::_allow_hidpi = true;
		load_shell_env = true;
	}
#endif
	if (load_shell_env) {
		OS::load_shell_environment();
	}

	if (editor || project_manager) {
		// Editor and project manager cannot run with rendering in a separate thread (they will
		// crash on startup).
		separate_thread_render = 0;
	}
#if !defined(THREADS_ENABLED)
	separate_thread_render = 0;
#endif
	if (separate_thread_render < 0) {
		separate_thread_render = 0;
	}
	OS::_separate_thread_render = (separate_thread_render != 0);

	/* Determine audio and video drivers */

	// Display driver, e.g. X11, Wayland.
	// Make sure that headless is the last one, which it is assumed to be by design.
	DEV_ASSERT(NULL_DISPLAY_DRIVER == DisplayServer::get_create_function_name(
										  DisplayServer::get_create_function_count() - 1));
	if (audio_driver.is_empty()) { // Specified in project.vltr.
		if (project_manager) {
			// The project manager doesn't need to play sound (TTS audio output is not emitted by
			// Godot, but by the system itself). Disable audio output so it doesn't appear in the
			// list of applications outputting sound in the OS. On macOS, this also prevents the
			// project manager from inhibiting suspend.
			audio_driver = "Dummy";
		}
	}

	// Make sure that dummy is the last one, which it is assumed to be by design.
	DEV_ASSERT(
		NULL_AUDIO_DRIVER ==
		AudioDriverManager::get_driver(AudioDriverManager::get_driver_count() - 1)->get_name());
	for (int i = 0; i < AudioDriverManager::get_driver_count(); i++) {
		if (audio_driver == AudioDriverManager::get_driver(i)->get_name()) {
			audio_driver_idx = i;
			break;
		}
	}

	if (audio_driver_idx < 0) {
		// If the requested driver wasn't found, pick the first entry.
		// If all else failed it would be the dummy driver (no sound).
		audio_driver_idx = 0;
	}

	if (Engine::get_write_movie_path() != String()) {
		// Always use dummy driver for audio driver (which is last), also in no threaded mode.
		audio_driver_idx = AudioDriverManager::get_driver_count() - 1;
		AudioDriverManager::get_dummy_driver()->set_use_threads(false);
	}

#if defined(MACOS_ENABLED) || defined(IOS_ENABLED)
	OS::set_environment("MVK_CONFIG_LOG_LEVEL",
		OS::_verbose_stdout ? "3" : "1"); // 1 = Errors only, 3 = Info
#endif

	if (audio_output_latency >= 1) {
		Engine::set_audio_output_latency(audio_output_latency);
	}
	Engine::set_frame_delay(frame_delay);

#if defined(STEAMAPI_ENABLED)
	if (editor || project_manager) {
		SteamTracker::init();
	}
#endif

	OS::benchmark_end_measure("Startup", "Main::Setup");
	if (p_second_phase) {
		exit_err = setup2();
		if (exit_err != OK) {
			goto error;
		}
	}
	return OK;

error:
	text_driver = "";
	display_driver = "";
	audio_driver = "";
	tablet_driver = "";
	Engine::set_write_movie_path(String());
	project_path = "";
	args.clear();
	main_args.clear();

	if (show_help) {
		print_help(execpath);
	}

	if (editor) {
		OS::remove_lock_file();
	}

	Performance::finalize();
	InputMap::finalize();
	TranslationServer::finalize();
#ifdef MINIZIP_ENABLED
	ZipArchive::finalize();
#endif
	PackedData::finalize();

	unregister_core_driver_types();
	unregister_core_extensions();

	unregister_core_types();

	ProjectSettings::finalize();

	OS::_cmdline.clear();
	OS::_user_args.clear();

	OS::benchmark_end_measure("Startup", "Main::Setup");

#if defined(STEAMAPI_ENABLED)
	SteamTracker::shutdown();
#endif

	OS::finalize_core();
	locale = String();

	Thread::release_main_thread();

	return exit_err;
}

Error Main::setup2(bool p_show_boot_logo)
{
	OS::benchmark_begin_measure("Startup", "Main::Setup2");

	Thread::make_main_thread(); // Make whatever thread call this the main thread.
	set_current_thread_safe_for_nodes(true);

	// Don't use rich formatting to prevent ANSI escape codes from being written to log files.
	print_header(false);

#ifdef TOOLS_ENABLED
	int accessibility_mode_editor = 0;
	int tablet_driver_editor = -1;
	if (editor || project_manager || cmdline_tool) {
		OS::benchmark_begin_measure("Startup", "Initialize Early Settings");

		EditorPaths::initialize();
		if (editor || project_manager) {
			EditorSettings::initialize();
		}

		// Editor setting class is not available, load config directly.
		if (!init_use_custom_screen && (editor || project_manager) &&
			EditorPaths::are_paths_valid()) {
			ERR_FAIL_COND_V(!DirAccess::dir_exists_absolute(EditorPaths::get_config_dir()), FAILED);

			String config_file_path = EditorSettings::get_existing_settings_path();
			if (FileAccess::exists(config_file_path)) {
				Error err;
				Ref<FileAccess> f = FileAccess::open(config_file_path, FileAccess::READ, &err);
			}
		}

		if (found_project && EditorPaths::is_self_contained()) {
			if (ProjectSettings::get_resource_path() == OS::get_executable_path().get_base_dir()) {
				ERR_PRINT("You are trying to run a self-contained editor at the same location as a "
						  "project. This is not allowed, since editor files will mix with project "
						  "files.");
				OS::set_exit_code(EXIT_FAILURE);
				return FAILED;
			}
		}

		bool has_command_line_window_override =
			init_use_custom_pos || init_use_custom_screen || init_windowed;
		if (editor && !has_command_line_window_override && restore_editor_window_layout) {
			Ref<ConfigFile> config;
			config.instantiate();
			// Load and amend existing config if it exists.
			Error err = config->load(
				EditorPaths::get_project_settings_dir().path_join("editor_layout.cfg"));
		}

		if (init_screen == EditorSettings::InitialScreen::INITIAL_SCREEN_AUTO) {
			init_screen = DisplayServerEnums::SCREEN_PRIMARY;
		}

		OS::benchmark_end_measure("Startup", "Initialize Early Settings");
	}
#endif

	OS::benchmark_begin_measure("Startup", "Servers");

	TextServerManager::initialize();
	if (TextServerManager::is_initialized()) {
		TextServerManager::add_interface(memnew(TextServer(TextServer::KIND_DUMMY)));
	}

	register_server_types();
	{
		OS::benchmark_begin_measure("Servers", "Modules and Extensions");
#ifdef MODULE_TEXT_SERVER_ADV_ENABLED
		initialize_text_server_adv_module(MODULE_INITIALIZATION_LEVEL_SERVERS);
#endif
		OS::benchmark_end_measure("Servers", "Modules and Extensions");
	}

	/* Initialize Input */

	{
		OS::benchmark_begin_measure("Servers", "Input");

		Input::initialize();
		OS::initialize_joypads();

		OS::benchmark_end_measure("Servers", "Input");
	}

	/* Initialize Display Server */

	{
		OS::benchmark_begin_measure("Servers", "Display");

		int display_driver_idx = -1;

		if (display_driver.is_empty() || display_driver == "default") {
			display_driver_idx = 0;
		}
		else {
			for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
				String name = DisplayServer::get_create_function_name(i);
				if (display_driver == name) {
					display_driver_idx = i;
					break;
				}
			}

			if (display_driver_idx < 0) {
				// If the requested driver wasn't found, pick the first entry.
				// If all else failed it would be the headless server.
				display_driver_idx = 0;
			}
		}

		Vector2i* window_position = nullptr;
		Vector2i position = init_custom_pos;
		if (init_use_custom_pos) {
			window_position = &position;
		}

		DisplayServerEnums::Context context;
		if (editor) {
			context = DisplayServerEnums::CONTEXT_EDITOR;
		}
		else if (project_manager) {
			context = DisplayServerEnums::CONTEXT_PROJECTMAN;
		}
		else {
			context = DisplayServerEnums::CONTEXT_ENGINE;
		}

		if (init_embed_parent_window_id) {
			// Reset flags and other settings to be sure it's borderless and windowed. The position
			// and size should have been initialized correctly from --position and --resolution
			// parameters.
			window_mode = DisplayServerEnums::WINDOW_MODE_WINDOWED;
			window_flags = DisplayServerEnums::WINDOW_FLAG_BORDERLESS_BIT;
		}

#ifdef TOOLS_ENABLED
		if ((project_manager || editor) && init_expand_to_title) {
			window_flags |= DisplayServerEnums::WINDOW_FLAG_EXTEND_TO_TITLE_BIT;
		}
#endif

		if (accessibility_driver_name.is_empty()) {
			accessibility_driver_name = "accesskit";
		}
		if (display_driver == NULL_DISPLAY_DRIVER || display_driver == EMBEDDED_DISPLAY_DRIVER ||
			accessibility_mode ==
				AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_DISABLED) {
			accessibility_driver_name = "dummy";
		}
		int accessibility_driver_idx = -1;

		if (accessibility_driver_name.is_empty() || accessibility_driver_name == "default") {
			accessibility_driver_idx = 0;
		}
		else {
			for (int i = 0; i < AccessibilityServer::get_create_function_count(); i++) {
				String name = AccessibilityServer::get_create_function_name(i);
				if (accessibility_driver_name == name) {
					accessibility_driver_idx = i;
					break;
				}
			}

			if (accessibility_driver_idx < 0) {
				// If the requested driver wasn't found, pick the first entry.
				// If all else failed it would be the headless server.
				accessibility_driver_idx = 0;
			}
		}

		Error err;
		AccessibilityServer::create(accessibility_driver_idx, err);
		if (err != OK || !AccessibilityServer::is_initialized()) {
			String last_name =
				AccessibilityServer::get_create_function_name(accessibility_driver_idx);

			for (int i = 0; i < AccessibilityServer::get_create_function_count(); i++) {
				if (i == accessibility_driver_idx) {
					continue; // Don't try the same twice.
				}
				String name = AccessibilityServer::get_create_function_name(i);
				WARN_VERBOSE(vformat(
					"Accessibility driver %s failed, falling back to %s.", last_name, name));

				AccessibilityServer::create(i, err);
				if (err == OK && AccessibilityServer::is_initialized()) {
					break;
				}
			}
		}
		AccessibilityServer::set_mode(accessibility_mode);

		String rendering_driver = OS::get_current_rendering_driver_name();
		DisplayServer::create(display_driver_idx, rendering_driver, window_mode, window_vsync_mode,
			window_flags, window_position, window_size, init_screen, context,
			init_embed_parent_window_id, err);
		if (err != OK || !DisplayServer::is_initialized()) {
			String last_name = DisplayServer::get_create_function_name(display_driver_idx);

			// We can't use this display server, try other ones as fallback.
			// Skip headless (always last registered) because that's not what users
			// would expect if they didn't request it explicitly.
			for (int i = 0; i < DisplayServer::get_create_function_count() - 1; i++) {
				if (i == display_driver_idx) {
					continue; // Don't try the same twice.
				}
				String name = DisplayServer::get_create_function_name(i);
				WARN_PRINT(
					vformat("Display driver %s failed, falling back to %s.", last_name, name));

				DisplayServer::create(i, rendering_driver, window_mode, window_vsync_mode,
					window_flags, window_position, window_size, init_screen, context,
					init_embed_parent_window_id, err);
				if (err == OK && DisplayServer::is_initialized()) {
					break;
				}
			}
		}

		if (err != OK || !DisplayServer::is_initialized()) {
			ERR_PRINT("Unable to create DisplayServer, all display drivers failed.\nUse "
					  "\"--headless\" command line argument to run the engine in headless mode if "
					  "this is desired (e.g. for continuous integration).");

			DisplayServer::finalize();
			AccessibilityServer::finalize();
			unregister_server_types();

			Input::finalize();
			TextServerManager::finalize();

			return err;
		}

#ifdef TOOLS_ENABLED
		DisplayScale::ensure_loaded();
		if (init_custom_scale_found && init_custom_scale > 0.25f) {
			DisplayScale::set_scale(DisplayScale::LAYER_UI_GLOBAL, init_custom_scale, false);
		} else if (init_display_scale_found && init_display_scale >= 1 && init_display_scale <= 6) {
			static const float k_cli_scales[7] = { 1.0f, 0.75f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
			DisplayScale::set_scale(DisplayScale::LAYER_UI_GLOBAL, k_cli_scales[init_display_scale], false);
		}
		if ((project_manager || editor) && !force_res) {
			const float ui_scale = DisplayScale::get_ui_scale();
			if (Math::abs(ui_scale - 1.0f) > 0.01f) {
				Size2i target_sz(
					(int)Math::round((float)window_size.x * ui_scale),
					(int)Math::round((float)window_size.y * ui_scale));
				Rect2i scr_rect = DisplayServer::screen_get_usable_rect(init_screen);
				if (scr_rect.size.x > 320 && scr_rect.size.y > 240) {
					target_sz.x = MIN(target_sz.x, (int)Math::round((float)scr_rect.size.x * 0.92f));
					target_sz.y = MIN(target_sz.y, (int)Math::round((float)scr_rect.size.y * 0.90f));
				}
				DisplayServer::window_set_size(target_sz, DisplayServerEnums::MAIN_WINDOW_ID);
			}
			if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_SUBWINDOWS) &&
				!DisplayServer::has_feature(DisplayServerEnums::FEATURE_SELF_FITTING_WINDOWS)) {
				Size2 real_size = DisplayServer::window_get_size();
				Rect2i scr_rect = DisplayServer::screen_get_usable_rect(init_screen);
				DisplayServer::window_set_position(
					scr_rect.position + (scr_rect.size - real_size) / 2,
					DisplayServerEnums::MAIN_WINDOW_ID);
			}
		}
#endif
		if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_SUBWINDOWS)) {
			DisplayServer::show_window(DisplayServerEnums::MAIN_WINDOW_ID);
		}

		if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_ORIENTATION)) {
			DisplayServer::screen_set_orientation(window_orientation);
		}

		OS::benchmark_end_measure("Servers", "Display");
	}

	// Max FPS needs to be set after the DisplayServer is created.
	if (RD::data) {
		RD::_set_max_fps(Engine::get_max_fps());
	}

#ifdef TOOLS_ENABLED
	// If the editor is running in windowed mode, ensure the window rect fits
	// the screen in case screen count or position has changed.
	if (editor && init_windowed) {
		// We still need to check we are actually in windowed mode, because
		// certain platform might only support one fullscreen window.
		if (DisplayServer::window_get_mode() == DisplayServerEnums::WINDOW_MODE_WINDOWED) {
			Vector2i current_size = DisplayServer::window_get_size();
			Vector2i current_pos = DisplayServer::window_get_position();
			int screen = DisplayServer::window_get_current_screen();
			Rect2i screen_rect = DisplayServer::screen_get_usable_rect(screen);

			Vector2i adjusted_end = screen_rect.get_end().min(current_pos + current_size);
			Vector2i adjusted_pos = screen_rect.get_position().max(adjusted_end - current_size);
			Vector2i adjusted_size =
				DisplayServer::window_get_min_size().max(adjusted_end - adjusted_pos);

			if (current_pos != adjusted_end || current_size != adjusted_size) {
				DisplayServer::window_set_position(adjusted_pos);
				DisplayServer::window_set_size(adjusted_size);
			}
		}
	}
#endif

	if (print_fps) {
		// Print requested V-Sync mode at startup to diagnose the printed FPS not going above the
		// monitor refresh rate.
		switch (window_vsync_mode) {
		case DisplayServerEnums::VSyncMode::VSYNC_DISABLED:
			__print_line("Requested V-Sync mode: Disabled");
			break;
		case DisplayServerEnums::VSyncMode::VSYNC_ENABLED:
			__print_line(
				"Requested V-Sync mode: Enabled - FPS will likely be capped to the monitor "
				"refresh rate.");
			break;
		case DisplayServerEnums::VSyncMode::VSYNC_ADAPTIVE:
			__print_line("Requested V-Sync mode: Adaptive");
			break;
		case DisplayServerEnums::VSyncMode::VSYNC_MAILBOX:
			__print_line("Requested V-Sync mode: Mailbox");
			break;
		}
	}

	if (OS::_separate_thread_render) {
		WARN_PRINT("The separate rendering thread feature is experimental. Feel free to try it "
				   "since it will eventually become a stable feature.\n"
				   "However, bear in mind that at the moment it can lead to project crashes or "
				   "instability.\n"
				   "So, unless you want to test the engine, set the "
				   "\"rendering/driver/threads/thread_model\" project setting to 'Safe'.");
	}

	/* Initialize Rendering Server */
	{
		OS::benchmark_begin_measure("Servers", "Rendering");

		Renderer::initialize();
		// rendering_server->call_set_use_vsync(OS::_use_vsync);
		Renderer::set_render_loop_enabled(!disable_render_loop);

		OS::benchmark_end_measure("Servers", "Rendering");
	}

#ifdef UNIX_ENABLED
	// Print warning after initializing the renderer but before initializing audio.
	if (OS::get_environment("USER") == "root" &&
		!OS::has_environment("GODOT_SILENCE_ROOT_WARNING")) {
		WARN_PRINT("Started the engine as `root`/superuser. This is a security risk, and "
				   "subsystems like audio may not work correctly.\nSet the environment variable "
				   "`GODOT_SILENCE_ROOT_WARNING` to 1 to silence this warning.");
	}
#endif

	/* Initialize Audio Driver */

	{
		OS::benchmark_begin_measure("Servers", "Audio");

		AudioDriverManager::initialize(audio_driver_idx);

		// Right moment to create and initialize the audio server.
		AudioServer::initialize();
		AudioServer::init();

		OS::benchmark_end_measure("Servers", "Audio");
	}

#ifndef XR_DISABLED
	/* Initialize XR Server */

	{
		OS::benchmark_begin_measure("Servers", "XR");

		XRServer::initialize();

		OS::benchmark_end_measure("Servers", "XR");
	}
#endif // XR_DISABLED

	OS::benchmark_end_measure("Startup", "Servers");

#ifndef WEB_ENABLED
	// Add a blank line for readability.
	Engine::print_header("");
#endif // WEB_ENABLED

	register_core_singletons();

	/* Initialize the main window and boot screen */

	{
		OS::benchmark_begin_measure("Startup", "Setup Window and Boot");

		MAIN_PRINT("Main: Setup Logo");

		if (!init_embed_parent_window_id) {
			if (init_windowed) {
				// do none..
			}
			else if (init_maximized) {
				DisplayServer::window_set_mode(DisplayServerEnums::WINDOW_MODE_MAXIMIZED);
			}
			else if (init_fullscreen) {
				DisplayServer::window_set_mode(DisplayServerEnums::WINDOW_MODE_FULLSCREEN);
			}
			if (init_always_on_top) {
				DisplayServer::window_set_flag(DisplayServerEnums::WINDOW_FLAG_ALWAYS_ON_TOP, true);
			}
		}

		if (p_show_boot_logo) {
			setup_boot_logo();
		}

		MAIN_PRINT("Main: Clear Color");

		DisplayServer::set_early_window_clear_color_override(false);

		MAIN_PRINT("Main: Touch Input");

		OS::benchmark_end_measure("Startup", "Setup Window and Boot");
	}

	MAIN_PRINT("Main: Load Translations and Remaps");

	/* Setup translations and remaps */

	{
		OS::benchmark_begin_measure("Startup", "Translations and Remaps");

		TranslationServer::setup(); // register translations, load them, etc.
		if (!locale.is_empty()) {
			TranslationServer::set_locale(locale);
		}
		TranslationServer::load_project_translations(TranslationServer::get_main_domain());
		ResourceLoader::load_translation_remaps(); // load remaps for resources

		OS::benchmark_end_measure("Startup", "Translations and Remaps");
	}

	MAIN_PRINT("Main: Load TextServer");

	/* Setup Text Server */

	{
		OS::benchmark_begin_measure("Startup", "Text Server");

		/* Enum text drivers */
		String text_driver_options;
		for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
			const String driver_name = TextServerManager::get_interface(i)->get_name();
			if (driver_name == "Dummy") {
				// Dummy text driver cannot draw any text, making the editor unusable if selected.
				continue;
			}
			if (!text_driver_options.is_empty() && !text_driver_options.contains_char(',')) {
				// Not the first option; add a comma before it as a separator for the property hint.
				text_driver_options += ",";
			}
			text_driver_options += driver_name;
		}

		if (!text_driver.is_empty()) {
			/* Load user selected text server. */
			for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
				if (TextServerManager::get_interface(i)->get_short_name() == text_driver ||
					TextServerManager::get_interface(i)->get_name() == text_driver) {
					text_driver_idx = i;
					break;
				}
			}
		}

		if (text_driver_idx < 0) {
			/* If not selected, use one with the most features available. */
			int max_features = 0;
			for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
				uint32_t features = TextServerManager::get_interface(i)->get_features();
				int feature_number = 0;
				while (features) {
					feature_number += features & 1;
					features >>= 1;
				}
				if (feature_number >= max_features) {
					max_features = feature_number;
					text_driver_idx = i;
				}
			}
		}
		if (text_driver_idx >= 0) {
			TextServer* ts = TextServerManager::get_interface(text_driver_idx);
			TextServerManager::set_primary_interface(ts);
			if (ts->has_feature(TextServer::FEATURE_USE_SUPPORT_DATA)) {
				ts->load_support_data("res://" + ts->get_support_data_filename());
			}
		}
		else {
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "TextServer: Unable to create TextServer interface.");
		}

		OS::benchmark_end_measure("Startup", "Text Server");
	}

	MAIN_PRINT("Main: Load Scene Types");

	OS::benchmark_begin_measure("Startup", "Scene");

	// Initialize ThemeDB early so that scene types can register their theme items.
	// Default theme will be initialized later, after modules and ScriptServer are ready.
	initialize_theme_db();

#if !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
	MAIN_PRINT("Main: Load Navigation");
#endif // !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
#ifndef NAVIGATION_3D_DISABLED
	NavigationServer3D::initialize();
#endif // NAVIGATION_3D_DISABLED
#ifndef NAVIGATION_2D_DISABLED
	NavigationServer2D::initialize();
#endif // NAVIGATION_2D_DISABLED

	register_scene_types();
	register_driver_types();

	register_scene_singletons();

	{
		OS::benchmark_begin_measure("Scene", "Modules and Extensions");
		OS::benchmark_end_measure("Scene", "Modules and Extensions");

		// We need to initialize the movie writer here in case
		// one of the user-provided GDExtensions subclasses MovieWriter.
		if (Engine::get_write_movie_path() != String()) {
			movie_writer = MovieWriter::find_writer_for_file(Engine::get_write_movie_path());
			if (movie_writer == nullptr) {
				ERR_PRINT("Can't find movie writer for file type, aborting: " +
						  Engine::get_write_movie_path());
				Engine::set_write_movie_path(String());
			}
		}
	}

	PackedStringArray extensions;
	extensions.push_back("gd");
	extensions.push_back("gdshader");

	OS::benchmark_end_measure("Startup", "Scene");

#ifdef TOOLS_ENABLED
	{
		OS::benchmark_begin_measure("Editor", "Modules and Extensions");
		OS::benchmark_end_measure("Editor", "Modules and Extensions");
	}
#endif

	MAIN_PRINT("Main: Load Platforms");

	OS::benchmark_begin_measure("Startup", "Platforms");

	register_platform_apis();

	OS::benchmark_end_measure("Startup", "Platforms");

	OS::benchmark_begin_measure("Startup", "Finalize Setup");

	CameraServer::initialize();

	MAIN_PRINT("Main: Load Physics");

#ifndef PHYSICS_3D_DISABLED
	PhysicsServer3D::initialize();
#endif // PHYSICS_3D_DISABLED
#ifndef PHYSICS_2D_DISABLED
	PhysicsServer2D::initialize();
#endif // PHYSICS_2D_DISABLED

#if TOOLS_ENABLED

	// Setting up the callback to execute a scan for UIDs on disk when a UID
	// does not exist in the UID cache on startup. This prevents invalid UID errors
	// when opening a project without a UID cache file or with an invalid cache.
	if (editor) {
		ResourceUID::scan_for_uid_on_startup = EditorFileSystem::scan_for_uid;
	}

#endif
	ThemeDB::initialize_theme();
	AudioServer::load_default_bus_layout();
#if defined(MODULE_MONO_ENABLED) && defined(TOOLS_ENABLED)
	// Hacky to have it here, but we don't have good facility yet to let modules
	// register command line options to call at the right time. This needs to happen
	// after init'ing the ScriptServer, but also after init'ing the ThemeDB,
	// for the C# docs generation in the bindings.
	List<String> cmdline_args = OS::get_cmdline_args();
	BindingsGenerator::handle_cmdline_args(cmdline_args);
#endif

	if (!project_manager) {
		// If not running the project manager, and now that the engine is
		// able to load resources, load the global shader variables.
		// If running on editor, don't load the textures because the editor
		// may want to import them first. Editor will reload those later.
		Renderer::global_shader_parameters_load_settings(!editor);
	}

	OS::benchmark_end_measure("Startup", "Finalize Setup");

	_start_success = true;

	MAIN_PRINT("Main: Done");

	OS::benchmark_end_measure("Startup", "Main::Setup2");

	return OK;
}

String Main::get_locale_override() { return locale; }

// everything the main loop needs to know about frame timings

// Return value should be EXIT_SUCCESS if we start successfully
// and should move on to `OS::run`, and EXIT_FAILURE otherwise for
// an early exit with that error code.
int Main::start()
{
	OS::benchmark_begin_measure("Startup", "Main::Start");

	ERR_FAIL_COND_V(!_start_success, EXIT_FAILURE);

	bool has_icon = false;
	String positional_arg;
	String game_path;
	String script;
	String main_loop_type;
	bool check_only = false;

#ifdef TOOLS_ENABLED
	String doc_tool_path;
	bool doc_tool_implicit_cwd = false;
	uint32_t gen_flags = {};
	String _export_preset;
	Vector<String> patches;
	bool export_debug = false;
	bool export_pack_only = false;
	bool install_android_build_template = false;
	bool export_patch = false;
#ifdef MODULE_GDSCRIPT_ENABLED
	String gdscript_docs_path;
#endif
#ifndef DISABLE_DEPRECATED
	bool converting_project = false;
	bool validating_converting_project = false;
#endif // DISABLE_DEPRECATED
#endif // TOOLS_ENABLED

	MainTimerSync::init(OS::get_ticks_usec());
	List<String> args = OS::get_cmdline_args();

	for (List<String>::Element* E = args.front(); E; E = E->next()) {
		// First check parameters that do not have an argument to the right.

		// Doctest Unit Testing Handler
		// Designed to override and pass arguments to the unit test handler.
		if (E->get() == "--check-only") {
			check_only = true;
#ifdef TOOLS_ENABLED
		}
		else if (E->get() == "--no-docbase") {
			gen_flags |= 1;
		}
		else if (E->get() == "--gdextension-docs") {
			gen_flags |= 1;
			gen_flags |= 2;
#ifndef DISABLE_DEPRECATED
		}
		else if (E->get() == "--convert-3to4") {
			converting_project = true;
		}
		else if (E->get() == "--validate-conversion-3to4") {
			validating_converting_project = true;
#endif // DISABLE_DEPRECATED
		}
		else if (E->get() == "-e" || E->get() == "--editor") {
			editor = true;
		}
		else if (E->get() == "-p" || E->get() == "--project-manager") {
			project_manager = true;
		}
		else if (E->get() == "--recovery-mode") {
			recovery_mode = true;
		}
		else if (E->get() == "--install-android-build-template") {
			install_android_build_template = true;
#endif // TOOLS_ENABLED
		}
		else if (E->get() == "--scene") {
#if defined(OVERRIDE_PATH_ENABLED)
			E = E->next();
			if (E) {
				game_path = ResourceUID::ensure_path(E->get());
			}
			else {
				ERR_FAIL_V_MSG(EXIT_FAILURE, "Missing scene path, aborting.");
			}
#else
			ERR_PRINT("`--scene` was specified on the command line, but this Godot binary was "
					  "compiled without support for path overrides. Aborting.\n"
					  "To be able to use it, use the `disable_path_overrides=no` SCons option when "
					  "compiling Godot.\n");
			return EXIT_FAILURE;
#endif // defined(OVERRIDE_PATH_ENABLED)
		}
		else if (E->get().length() && E->get()[0] != '-' && positional_arg.is_empty() &&
				   game_path.is_empty()) {
			positional_arg = E->get();

			String scene_path = ResourceUID::ensure_path(E->get());
			if (scene_path.ends_with(".scn") || scene_path.ends_with(".tscn") ||
				scene_path.ends_with(".escn") || scene_path.ends_with(".res") ||
				scene_path.ends_with(".tres")) {
				// Only consider the positional argument to be a scene path if it ends with
				// a file extension associated with Godot scenes. This makes it possible
				// for projects to parse command-line arguments for custom CLI arguments
				// or other file extensions without trouble. This can be used to implement
				// "drag-and-drop onto executable" logic, which can prove helpful
				// for non-game applications.
#if defined(OVERRIDE_PATH_ENABLED)
				game_path = scene_path;
#else
				ERR_PRINT("Scene path was specified on the command line, but this Godot binary was "
						  "compiled without support for path overrides. Aborting.\n"
						  "To be able to use it, use the `disable_path_overrides=no` SCons option "
						  "when compiling Godot.\n");
				return EXIT_FAILURE;
#endif // defined(OVERRIDE_PATH_ENABLED)
			}
		}
		// Then parameters that have an argument to the right.
		else if (E->next()) {
			bool parsed_pair = true;
			if (E->get() == "-s" || E->get() == "--script") {
				script = E->next()->get();
			}
			else if (E->get() == "--main-loop") {
				main_loop_type = E->next()->get();
#ifdef TOOLS_ENABLED
			}
			else if (E->get() == "--doctool") {
				doc_tool_path = E->next()->get();
				if (doc_tool_path.begins_with("-")) {
					// Assuming other command line arg, so default to cwd.
					doc_tool_path = ".";
					doc_tool_implicit_cwd = true;
					parsed_pair = false;
				}
#ifdef MODULE_GDSCRIPT_ENABLED
			}
			else if (E->get() == "--gdscript-docs") {
				gdscript_docs_path = E->next()->get();
#endif
			}
			else if (E->get() == "--export-release") {
				ERR_FAIL_COND_V_MSG(!editor && !found_project, EXIT_FAILURE,
					"Please provide a valid project path when exporting, aborting.");
				editor = true; // needs editor
				_export_preset = E->next()->get();
			}
			else if (E->get() == "--export-debug") {
				ERR_FAIL_COND_V_MSG(!editor && !found_project, EXIT_FAILURE,
					"Please provide a valid project path when exporting, aborting.");
				editor = true; // needs editor
				_export_preset = E->next()->get();
				export_debug = true;
			}
			else if (E->get() == "--export-pack") {
				ERR_FAIL_COND_V_MSG(!editor && !found_project, EXIT_FAILURE,
					"Please provide a valid project path when exporting, aborting.");
				editor = true;
				_export_preset = E->next()->get();
				export_pack_only = true;
			}
			else if (E->get() == "--export-patch") {
				ERR_FAIL_COND_V_MSG(!editor && !found_project, EXIT_FAILURE,
					"Please provide a valid project path when exporting, aborting.");
				editor = true;
				_export_preset = E->next()->get();
				export_pack_only = true;
				export_patch = true;
			}
			else if (E->get() == "--patches") {
				patches = E->next()->get().split(",", false);
#endif
			}
			else {
				// The parameter does not match anything known, don't skip the next argument
				parsed_pair = false;
			}
			if (parsed_pair) {
				E = E->next();
			}
		}
		else if (E->get().begins_with("--export-")) {
			ERR_FAIL_V_MSG(EXIT_FAILURE, "Missing export preset name, aborting.");
		}
#ifdef TOOLS_ENABLED
		// Handle case where no path is given to --doctool.
		else if (E->get() == "--doctool") {
			doc_tool_path = ".";
			doc_tool_implicit_cwd = true;
		}
#endif
	}

#ifdef TOOLS_ENABLED
#ifdef MODULE_GDSCRIPT_ENABLED
	if (!doc_tool_path.is_empty() && gdscript_docs_path.is_empty()) {
#else
	if (!doc_tool_path.is_empty()) {
#endif
		// Needed to instance editor-only classes for their default values
		Engine::set_editor_hint(true);

		// Translate the class reference only when `-l LOCALE` parameter is given.
		if (!locale.is_empty() && locale != "en") {
			load_doc_translations(locale);
		}

		{
			Ref<DirAccess> da = DirAccess::open(doc_tool_path);
			ERR_FAIL_COND_V_MSG(da.is_null(), EXIT_FAILURE,
				"Argument supplied to --doctool must be a valid directory path.");
			// Ensure that doctool is running in the root dir, but only if
			// user did not manually specify a path as argument.
			if (doc_tool_implicit_cwd) {
				ERR_FAIL_COND_V_MSG(!da->dir_exists("doc"), EXIT_FAILURE,
					"--doctool must be run from the Godot repository's root folder, or specify a "
					"path that points there.");
			}
		}

		Error err;
		HashMap<String, String> doc_data_classes;
		HashSet<String> checked_paths;
		__print_line("Loading docs...");

		const bool gdextension_docs = (gen_flags & 2) != 0;

		if (!gdextension_docs) {
			for (int i = 0; i < _doc_data_class_path_count; i++) {
				// Custom modules are always located by absolute path.
				String path = _doc_data_class_paths[i].path;
				if (path.is_relative_path()) {
					path = doc_tool_path.path_join(path);
				}
				String name = _doc_data_class_paths[i].name;
				doc_data_classes[name] = path;
				if (!checked_paths.has(path)) {
					checked_paths.insert(path);

					// Create the module documentation directory if it doesn't exist
					Ref<DirAccess> da = DirAccess::create_for_path(path);
					err = da->make_dir_recursive(path);
					ERR_FAIL_COND_V_MSG(err != OK, EXIT_FAILURE,
						"Error: Can't create directory: " + path + ": " + itos(err));

					__print_line("Loading docs from: " + path);
					err = DocTools::load_classes(path);
					ERR_FAIL_COND_V_MSG(err != OK, EXIT_FAILURE,
						"Error loading docs from: " + path + ": " + itos(err));
				}
			}
		}

		// For GDExtension docs, use a path that is compatible with Godot modules.
		String index_path = gdextension_docs ? doc_tool_path.path_join("doc_classes")
											 : doc_tool_path.path_join("doc/classes");
		// Create the main documentation directory if it doesn't exist
		Ref<DirAccess> da = DirAccess::create_for_path(index_path);
		err = da->make_dir_recursive(index_path);
		ERR_FAIL_COND_V_MSG(err != OK, EXIT_FAILURE,
			"Error: Can't create index directory: " + index_path + ": " + itos(err));

		__print_line("Loading classes from: " + index_path);
		err = DocTools::load_classes(index_path);
		ERR_FAIL_COND_V_MSG(err != OK, EXIT_FAILURE,
			"Error loading classes from: " + index_path + ": " + itos(err));
		checked_paths.insert(index_path);

		__print_line("Merging docs...");

		for (const String& E : checked_paths) {
			__print_line("Erasing old docs at: " + E);
			err = DocTools::erase_classes(E);
			ERR_FAIL_COND_V_MSG(
				err != OK, EXIT_FAILURE, "Error erasing old docs at: " + E + ": " + itos(err));
		}

		__print_line("Generating new docs...");
		err = DocTools::save_classes(index_path, doc_data_classes, !gdextension_docs);
		ERR_FAIL_COND_V_MSG(err != OK, EXIT_FAILURE, "Error saving new docs:" + itos(err));

		__print_line("Deleting docs cache...");
		String doc_cache_path = EditorPaths::get_cache_dir().path_join("editor_doc_cache-4.5.res");
		if (FileAccess::exists(doc_cache_path)) {
			DirAccess::remove_file_or_error(doc_cache_path);
		}

		return EXIT_SUCCESS;
	}

#ifndef DISABLE_DEPRECATED
	if (converting_project || validating_converting_project) {
		return EXIT_FAILURE;
	}
#endif // DISABLE_DEPRECATED

#endif // TOOLS_ENABLED

#if !defined(OVERRIDE_PATH_ENABLED)
	script = String();
	game_path = String();
	main_loop_type = String();
#endif // defined(OVERRIDE_PATH_ENABLED)
	if (game_path.is_empty() && ProjectSettings::is_project_loaded()) {
		const char* ms = ProjectSettings::get_project().config.main_scene;
		if (ms[0] != '\0') {
			game_path = String::utf8(ms);
		}
	}
#ifdef TOOLS_ENABLED
	if (!editor && !project_manager && !found_project && !cmdline_tool && script.is_empty() &&
		game_path.is_empty() && game_lib_path.is_empty()) {
		// If we end up here, it means we didn't manage to detect what we want to run.
		// Let's throw an error gently. The code leading to this is pretty brittle so
		// this might end up triggered by valid usage, in which case we'll have to
		// fine-tune further.
		OS::alert("Couldn't detect whether to run the editor, the project manager "
				  "or a specific project. Aborting.");
		ERR_FAIL_V_MSG(EXIT_FAILURE, "Couldn't detect whether to run the editor, the project "
									 "manager or a specific project. Aborting.");
	}
#endif

	SceneTree::initialize();
	if (!script.is_empty()) {
		SceneTree::finalize();
		return EXIT_FAILURE;
	}

	if (!SceneTree::is_initialized()) {
		ERR_FAIL_V_MSG(EXIT_FAILURE, "Invalid MainLoop type.");
	}

	if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_ICON) && !has_icon &&
		OS::get_bundle_icon_path().is_empty()) {
		Ref<Image> icon = memnew(Image(app_icon_png));
		DisplayServer::set_icon(icon);
	}

#ifdef MACOS_ENABLED
	// TODO: Used to fix full-screen splash drawing on macOS, processing events before main loop is
	// fully initialized cause issues on Wayland, and has no effect on other platforms.
	if (minimum_time_msec) {
		int64_t minimum_time = 1000 * minimum_time_msec;
		uint64_t prev_time = OS::get_ticks_usec();
		while (minimum_time > 0) {
			DisplayServer::process_events();
			OS::delay_usec(100);

			uint64_t next_time = OS::get_ticks_usec();
			minimum_time -= (next_time - prev_time);
			prev_time = next_time;
		}
	}
	else {
		DisplayServer::process_events();
	}
#endif

	OS::benchmark_end_measure("Startup", "Main::Start");
	OS::benchmark_dump();

	if (ProjectSettings::is_project_loaded()) {
		const VoltaireProjectConfig& cfg = ProjectSettings::get_project().config;
		Renderer::set_default_clear_color(
				Color(cfg.clear_color[0], cfg.clear_color[1], cfg.clear_color[2], cfg.clear_color[3]));
	}
	else {
		Renderer::set_default_clear_color(Color(0.2f, 0.4f, 0.8f, 1.0f));
	}
	SceneTree::initialize_tree();

	Window* root = SceneTree::get_root();
	if (root) {
		root->show();
		Size2i win_size = root->get_size();
		if ((win_size.x <= 0 || win_size.y <= 0) && DisplayServer::is_initialized()) {
			win_size = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
		}
		if (win_size.x <= 0 || win_size.y <= 0) {
			win_size = Size2i(1152, 648);
		}
		bool ran_game_module = false;
		if (!editor && !project_manager &&
			(!game_lib_path.is_empty() || found_project)) {
			const String proj_res = ProjectSettings::get_resource_path();
			if (GameModule::try_autoload_for_project(proj_res, game_lib_path)) {
				root->activate_standalone_viewport(win_size);
				GameModule::initialize_root(root);
				LuaScripting::start_project(proj_res, root, false);
				ran_game_module = true;
			} else if (!game_lib_path.is_empty()) {
				ERR_FAIL_V_MSG(EXIT_FAILURE, "Failed to load --game-lib: " + game_lib_path);
			} else {
				String scene_to_run = game_path.is_empty() ? String("res://main.vscn") : game_path;
				const bool has_vscn = SceneTree::load_vscn_scene(scene_to_run, root) > 0;
				const bool has_lua = LuaScripting::project_has_entry_script(proj_res);
				if (has_vscn || has_lua) {
					root->activate_standalone_viewport(win_size);
					if (ProjectSettings::is_project_loaded()) {
						const VoltaireProjectFile& proj = ProjectSettings::get_project();
						const char* pname = proj.config.project_name;
						if (pname[0] != '\0') {
							root->set_title(String::utf8(pname) + " - Voltaire");
						}
						if ((proj.header.flags & PROJECT_FLAG_USE_3D) == 0 &&
							proj.config.window_width > 0 && proj.config.window_height > 0) {
							root->set_content_scale_size(
								Size2i((int)proj.config.window_width, (int)proj.config.window_height));
							root->set_content_scale_mode(Window::CONTENT_SCALE_MODE_CANVAS_ITEMS);
							root->set_content_scale_aspect(Window::CONTENT_SCALE_ASPECT_KEEP);
						}
					}
					if (has_lua) {
						LuaScripting::start_project(proj_res, root, false);
					}
					ran_game_module = true;
				}
			}
		}
		if (!ran_game_module) {
#ifdef TOOLS_ENABLED
			if (editor) {
				EditorUI::initialize(
					RID(), win_size, ProjectSettings::get_resource_path(), String(), false);
			}
			else if (found_project && !project_manager) {
				EditorUI::initialize(
					RID(), win_size, ProjectSettings::get_resource_path(), String(), true);
			}
			else {
				ProjectManager::initialize(RID(), win_size);
			}
#else
			ProjectManager::initialize(RID(), win_size);
#endif
		}
	}
	else {
		__print_line("Window root failed to be created");
		return EXIT_FAILURE;
	}
	return EXIT_SUCCESS;
}

/* Main iteration
 *
 * This is the iteration of the engine's game loop, advancing the state of physics,
 * rendering and audio.
 * It's called directly by the platform's OS::run method, where the loop is created
 * and monitored.
 *
 * The OS implementation can impact its draw step with the Main::force_redraw() method.
 */

uint64_t Main::last_ticks = 0;
uint32_t Main::frames = 0;
uint32_t Main::hide_print_fps_attempts = 3;
uint32_t Main::frame = 0;
bool Main::force_redraw_requested = false;
int Main::iterating = 0;

bool Main::is_iterating() { return iterating > 0; }

// For performance metrics.
static uint64_t physics_process_max = 0;
static uint64_t process_max = 0;
static uint64_t navigation_process_max = 0;

// Return false means iterating further, returning true means `OS::run`
// will terminate the program. In case of failure, the OS exit code needs
// to be set explicitly here (defaults to EXIT_SUCCESS).
bool Main::iteration()
{
	// Inside RendererCompositorRD::begin_frame or Main::iteration:
	iterating++;

	const uint64_t ticks = OS::get_ticks_usec();
	Engine::_frame_ticks = ticks;
	MainTimerSync::set_cpu_ticks_usec(ticks);
	MainTimerSync::set_fixed_fps(fixed_fps);

	const uint64_t ticks_elapsed = ticks - last_ticks;

	const int physics_ticks_per_second = Engine::get_user_physics_ticks_per_second();
	const double physics_step = 1.0 / physics_ticks_per_second;

	const double time_scale = Engine::get_effective_time_scale();

	MainFrameTime advance = MainTimerSync::advance(physics_step, physics_ticks_per_second);
	double process_step = advance.first.first;
	double scaled_step = process_step * time_scale;

	Engine::_process_step = process_step;
	Engine::_physics_interpolation_fraction = advance.second;

	uint64_t physics_process_ticks = 0;
	uint64_t process_ticks = 0;
#if !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
	uint64_t navigation_process_ticks = 0;
#endif // !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)

	frame += ticks_elapsed;

	last_ticks = ticks;

	const int max_physics_steps = Engine::get_user_max_physics_steps_per_frame();
	if (fixed_fps == -1 && advance.first.second > max_physics_steps) {
		process_step -= (advance.first.second - max_physics_steps) * physics_step;
		advance.first.second = max_physics_steps;
	}

	bool exit = false;

	// process all our active interfaces
#ifndef XR_DISABLED

	XRServer::_process();
#endif // XR_DISABLED

	uint64_t physics_begin = OS::get_ticks_usec();
	Engine::_in_physics = true;

	for (int it = 0; it < advance.first.second; it++) {
		if (Input::is_agile_input_event_flushing()) {
			Input::flush_buffered_events();
		}

		MainLoop::iteration_prepare();
		Engine::_physics_frames++;

#ifndef PHYSICS_3D_DISABLED
		PhysicsServer3D::flush_queries();
#endif
#ifndef PHYSICS_2D_DISABLED
		PhysicsServer2D::flush_queries();
#endif

		if (MainLoop::physics_process(physics_step * time_scale)) {
			exit = true;
			break;
		}

#ifndef NAVIGATION_2D_DISABLED
		uint64_t nav_begin = OS::get_ticks_usec();
		NavigationServer2D::process(physics_step * time_scale);
		navigation_process_ticks += OS::get_ticks_usec() - nav_begin;
#endif
#ifndef NAVIGATION_3D_DISABLED
		uint64_t nav3_begin = OS::get_ticks_usec();
		NavigationServer3D::process(physics_step * time_scale);
		navigation_process_ticks += OS::get_ticks_usec() - nav3_begin;
#endif

#ifndef PHYSICS_3D_DISABLED
		PhysicsServer3D::sync();
		PhysicsServer3D::step(physics_step * time_scale);
		PhysicsServer3D::end_sync();
#endif
#ifndef PHYSICS_2D_DISABLED
		PhysicsServer2D::sync();
		PhysicsServer2D::step(physics_step * time_scale);
		PhysicsServer2D::end_sync();
#endif

		MainLoop::iteration_end();
	}

	Engine::_in_physics = false;
	physics_process_ticks = OS::get_ticks_usec() - physics_begin;
	physics_process_max = MAX(physics_process_ticks, physics_process_max);
#if !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
	navigation_process_max = MAX(navigation_process_ticks, navigation_process_max);
#endif

	if (Input::is_agile_input_event_flushing()) {
		Input::flush_buffered_events();
	}

#ifndef PHYSICS_3D_DISABLED
	PhysicsServer3D::flush_queries();
#endif
#ifndef PHYSICS_2D_DISABLED
	PhysicsServer2D::flush_queries();
#endif

	uint64_t process_begin = OS::get_ticks_usec();

	if (MainLoop::process(process_step * time_scale)) {
		exit = true;
	}
#ifdef TOOLS_ENABLED
	if (exit && EditorUI::is_playing_live()) {
		exit = false;
		SceneTree::clear_quit_request();
		EditorUI::stop_play();
	}
#endif

#ifndef NAVIGATION_2D_DISABLED
	NavigationServer2D::process(process_step * time_scale);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
	NavigationServer3D::process(process_step * time_scale);
#endif // NAVIGATION_3D_DISABLED

	Renderer::sync(); // sync if still drawing from previous frames.

	if (ProjectManager::is_initialized()) {
		ProjectManager::poll();
	}
#ifdef TOOLS_ENABLED
	if (EditorUI::is_initialized()) {
		EditorUI::poll(scaled_step);
	}
#endif
	if (!ProjectManager::is_initialized()
#ifdef TOOLS_ENABLED
		&& !EditorUI::is_initialized()
#endif
		&& DisplayServer::is_initialized()) {
		if (Window* root = SceneTree::get_root()) {
			if (root->get_window_id() == DisplayServerEnums::MAIN_WINDOW_ID) {
				Size2i ds_sz = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
				if (ds_sz.x > 0 && ds_sz.y > 0 && ds_sz != root->get_size()) {
					root->activate_standalone_viewport(ds_sz);
				}
			}
		}
	}

	if (DisplayServer::window_can_draw()) {
		Renderer::draw(true, scaled_step);
	}

	const bool has_pending_resources_for_processing =
		RD::data && RD::has_pending_resources_for_processing();

	process_ticks = OS::get_ticks_usec() - process_begin;
	process_max = MAX(process_ticks, process_max);
	uint64_t frame_time = OS::get_ticks_usec() - ticks;

	AudioServer::update();

	frames++;
	Engine::_process_frames++;

	if (frame > 1000000) {
		// Wait a few seconds before printing FPS, as FPS reporting just after the engine has
		// started is inaccurate.
		if (hide_print_fps_attempts == 0) {
			if (editor || project_manager) {
				if (print_fps) {
					__print_line(vformat(
						"Editor FPS: %d (%s mspf)", frames, rtos(1000.0 / frames).pad_decimals(2)));
				}
			}
			else if (print_fps) {
				__print_line(vformat(
					"Project FPS: %d (%s mspf)", frames, rtos(1000.0 / frames).pad_decimals(2)));
			}
		}
		else {
			hide_print_fps_attempts--;
		}

		Engine::_fps = frames;
		Performance::set_process_time(USEC_TO_SEC(process_max));
		Performance::set_physics_process_time(USEC_TO_SEC(physics_process_max));
		Performance::set_navigation_process_time(USEC_TO_SEC(navigation_process_max));
		process_max = 0;
		physics_process_max = 0;
		navigation_process_max = 0;

		frame %= 1000000;
		frames = 0;
	}

	iterating--;

	if (movie_writer) {
		movie_writer->add_frame();
	}

#ifdef TOOLS_ENABLED
	bool quit_after_timeout = false;
#endif
	if ((quit_after > 0) && (Engine::_process_frames >= quit_after)) {
#ifdef TOOLS_ENABLED
		quit_after_timeout = true;
#endif
		exit = true;
	}

#ifdef TOOLS_ENABLED
	if (wait_for_import && EditorFileSystem::is_initialized() &&
		EditorFileSystem::doing_first_scan()) {
		exit = false;
	}
#endif

	if (fixed_fps != -1) {
		return exit;
	}

	bool wake_for_events = SceneTree::is_initialized() && SceneTree::is_accessibility_enabled();

	OS::add_frame_delay(DisplayServer::window_can_draw(), wake_for_events);

#ifdef TOOLS_ENABLED
	if (auto_build_solutions) {
		auto_build_solutions = false;
		// Only relevant when running the editor.
		if (!editor) {
			OS::set_exit_code(EXIT_FAILURE);
			ERR_FAIL_V_MSG(true, "Command line option --build-solutions was passed, but no project "
								 "is being edited. Aborting.");
		}
		OS::set_exit_code(EXIT_FAILURE);
		ERR_FAIL_V_MSG(true, "Command line option --build-solutions is not supported without a "
							 "registered build callback. Aborting.");
	}
#endif

	return exit;
}

void Main::force_redraw() { force_redraw_requested = true; }

/* Engine deinitialization
 *
 * Responsible for freeing all the memory allocated by previous setup steps,
 * so that the engine closes cleanly without leaking memory or crashing.
 * The order matters as some of those steps are linked with each other.
 */
void Main::cleanup(bool p_force)
{
	Thread::make_main_thread();

	OS::benchmark_begin_measure("Shutdown", "Main::Cleanup");
	if (!p_force) {
		ERR_FAIL_COND(!_start_success);
	}

	// Printing in the usual way can become problematic during/after cleanup.
	CoreGlobals::print_ready = false;

	for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
		TextServerManager::get_interface(i)->cleanup();
	}

	if (movie_writer) {
		movie_writer->end();
	}

	ResourceLoader::clear_thread_load_tasks();

	ResourceLoader::remove_custom_loaders();
	ResourceSaver::remove_custom_savers();
	PropertyListHelper::clear_base_helpers();

	// Remove the lock file if the engine exits successfully. Some automated processes such as
	// --export/--import can bypass and/or finish faster than the existing check to remove the lock
	// file.
	if (OS::get_exit_code() == EXIT_SUCCESS) {
		OS::remove_lock_file();
	}

	OS::delete_main_loop();
	LuaScripting::stop_all();
	GameModule::unload();
	game_lib_path = String();
	s_initial_launch_cwd = String();

#ifndef NAVIGATION_2D_DISABLED
	NavigationServer2D::finalize();
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
	NavigationServer3D::finalize();
#endif // NAVIGATION_3D_DISABLED

	CameraServer::finalize();

	OS::_cmdline.clear();
	OS::_user_args.clear();
	OS::_execpath = "";
	OS::_local_clipboard = "";

	ResourceLoader::clear_translation_remaps();

	// Sync pending commands that may have been queued from a different thread during ScriptServer
	// finalization
	Renderer::sync();

#ifdef TOOLS_ENABLED
	if (EditorUI::is_initialized()) {
		EditorUI::finalize();
	}
#endif
	if (ProjectManager::is_initialized()) {
		ProjectManager::finalize();
	}

	if (ThemeDB::is_initialized()) {
		ThemeDB::finalize_theme();
	}

	// clear global shader variables before scene and other graphics stuff are deinitialized.
	Renderer::global_shader_parameters_clear();

	Renderer::finalize();

#ifndef XR_DISABLED
	if (XRServer::is_initialized()) {
		// Now that we're unregistering properly in plugins we need to keep access to xr_server for
		// a little longer We do however unset our primary interface
		XRServer::set_primary_interface(Ref<XRInterface>());
	}
#endif // XR_DISABLED

	ImageLoader::cleanup();

	unregister_platform_apis();
	unregister_driver_types();
	unregister_scene_types();

	finalize_theme_db();
#ifdef TOOLS_ENABLED
	EditorSettings::finalize();
	EditorPaths::finalize();
#endif
	finalize_physics();
	unregister_server_types();

#ifndef XR_DISABLED
	XRServer::finalize();
#endif // XR_DISABLED

	if (AudioServer::is_initialized()) {
		AudioServer::finish();
		AudioServer::finalize();
	}

	OS::finalize();

	finalize_display();

	Input::finalize();

#ifdef MINIZIP_ENABLED
	ZipArchive::finalize();
#endif
	PackedData::finalize();
	Performance::finalize();
	InputMap::finalize();
	TranslationServer::finalize();
	TextServerManager::finalize();

	if (OS::is_restart_on_exit_set()) {
		// attempt to restart with arguments
		List<String> args = OS::get_restart_on_exit_arguments();
		OS::create_instance(args);
		OS::set_restart_on_exit(false, List<String>()); // clear list (uses memory)
	}

#if defined(STEAMAPI_ENABLED)
	SteamTracker::shutdown();
#endif

	unregister_core_driver_types();
	unregister_core_extensions();

	unregister_core_types();

	OS::benchmark_end_measure("Shutdown", "Main::Cleanup");
	OS::benchmark_dump();

	OS::finalize_core();

	Thread::release_main_thread();
}

void Main::setup_boot_logo() {}

#ifdef MAIN_PRINT
#undef MAIN_PRINT
#endif

#include "servers/display/display_server.hh"

// Uncomment this define to get more debugging logs for the delta smoothing.
// #define GODOT_DEBUG_DELTA_SMOOTHER
#ifdef GODOT_DEBUG_DELTA_SMOOTHER
#include "core/string/string.h"
#endif



/////////////////////////////////

void MainTimerSync::made_new_estimate() {
	_hits_above_estimated = 0;
	_hits_at_estimated = 0;
	_hits_below_estimated = 0;
	_hits_one_above_estimated = 0;
	_hits_one_below_estimated = 0;

	_estimate_complete = false;

#ifdef GODOT_DEBUG_DELTA_SMOOTHER
	print_line("estimated fps " + itos(_estimated_fps));
#endif
}

void MainTimerSync::update_refresh_rate_estimator(int64_t p_delta) {
	// the calling code should prevent 0 or negative values of delta
	// (preventing divide by zero)

	// note that if the estimate gets locked, and something external changes this
	// (e.g. user changes to non-vsync in the OS), then the results may be less than ideal,
	// but usually it will detect this via the FPS measurement and not attempt smoothing.
	// This should be a rare occurrence anyway, and will be cured next time user restarts game.
	if (_estimate_locked) {
		return;
	}

	// First average the delta over NUM_READINGS
	_estimator_total_delta += p_delta;
	_estimator_delta_readings++;

	const int NUM_READINGS = 60;

	if (_estimator_delta_readings < NUM_READINGS) {
		return;
	}

	// use average
	p_delta = _estimator_total_delta / NUM_READINGS;

	// reset the averager for next time
	_estimator_delta_readings = 0;
	_estimator_total_delta = 0;

	///////////////////////////////

	int fps = Math::round(1000000.0 / p_delta);

	// initial estimation, to speed up converging, special case we will estimate the refresh rate
	// from the first average FPS reading
	if (_estimated_fps == 0) {
		// below 50 might be chugging loading stuff, or else
		// dropping loads of frames, so the estimate will be inaccurate
		if (fps >= 50) {
			_estimated_fps = fps;
#ifdef GODOT_DEBUG_DELTA_SMOOTHER
			print_line("initial guess (average measured) refresh rate: " + itos(fps));
#endif
		} else {
			// can't get started until above 50
			return;
		}
	}

	// we hit our exact estimated refresh rate.
	// increase our confidence in the estimate.
	if (fps == _estimated_fps) {
		// note that each hit is an average of NUM_READINGS frames
		_hits_at_estimated++;

		if (_estimate_complete && _hits_at_estimated == 20) {
			_estimate_locked = true;
#ifdef GODOT_DEBUG_DELTA_SMOOTHER
			print_line("estimate LOCKED at " + itos(_estimated_fps) + " fps");
#endif
			return;
		}

		// if we are getting pretty confident in this estimate, decide it is complete
		// (it can still be increased later, and possibly lowered but only for a short time)
		if ((!_estimate_complete) && (_hits_at_estimated > 2)) {
			// when the estimate is complete we turn on smoothing
			if (_estimated_fps) {
				_estimate_complete = true;
				_vsync_delta = 1000000 / _estimated_fps;

#ifdef GODOT_DEBUG_DELTA_SMOOTHER
				print_line("estimate complete. vsync_delta " + itos(_vsync_delta) + ", fps " + itos(_estimated_fps));
#endif
			}
		}

#ifdef GODOT_DEBUG_DELTA_SMOOTHER
		if ((_hits_at_estimated % (400 / NUM_READINGS)) == 0) {
			String sz = "hits at estimated : " + itos(_hits_at_estimated) + ", above : " + itos(_hits_above_estimated) + "( " + itos(_hits_one_above_estimated) + " ), below : " + itos(_hits_below_estimated) + " (" + itos(_hits_one_below_estimated) + " )";

			print_line(sz);
		}
#endif

		return;
	}

	const int SIGNIFICANCE_UP = 1;
	const int SIGNIFICANCE_DOWN = 2;

	// we are not usually interested in slowing the estimate
	// but we may have overshot, so make it possible to reduce
	if (fps < _estimated_fps) {
		// micro changes
		if (fps == (_estimated_fps - 1)) {
			_hits_one_below_estimated++;

			if ((_hits_one_below_estimated > _hits_at_estimated) && (_hits_one_below_estimated > SIGNIFICANCE_DOWN)) {
				_estimated_fps--;
				made_new_estimate();
			}

			return;
		} else {
			_hits_below_estimated++;

			// don't allow large lowering if we are established at a refresh rate, as it will probably be dropped frames
			bool established = _estimate_complete && (_hits_at_estimated > 10);

			// macro changes
			// note there is a large barrier to macro lowering. That is because it is more likely to be dropped frames
			// than mis-estimation of the refresh rate.
			if (!established) {
				if (((_hits_below_estimated / 8) > _hits_at_estimated) && (_hits_below_estimated > SIGNIFICANCE_DOWN)) {
					// decrease the estimate
					_estimated_fps--;
					made_new_estimate();
				}
			}

			return;
		}
	}

	// Changes increasing the estimate.
	// micro changes
	if (fps == (_estimated_fps + 1)) {
		_hits_one_above_estimated++;

		if ((_hits_one_above_estimated > _hits_at_estimated) && (_hits_one_above_estimated > SIGNIFICANCE_UP)) {
			_estimated_fps++;
			made_new_estimate();
		}
		return;
	} else {
		_hits_above_estimated++;

		// macro changes
		if ((_hits_above_estimated > _hits_at_estimated) && (_hits_above_estimated > SIGNIFICANCE_UP)) {
			// increase the estimate
			int change = fps - _estimated_fps;
			change /= 2;
			change = MAX(1, change);

			_estimated_fps += change;
			made_new_estimate();
		}
		return;
	}
}

bool MainTimerSync::fps_allows_smoothing(int64_t p_delta) {
	_measurement_time += p_delta;
	_measurement_frame_count++;

	if (_measurement_frame_count == _measurement_end_frame) {
		// only switch on or off if the estimate is complete
		if (_estimate_complete) {
			int64_t time_passed = _measurement_time - _measurement_start_time;

			// average delta
			time_passed /= MEASURE_FPS_OVER_NUM_FRAMES;

			// estimate fps
			if (time_passed) {
				double fps = 1000000.0 / time_passed;
				double ratio = fps / (double)_estimated_fps;

				if ((ratio > 0.95) && (ratio < 1.05)) {
					_measurement_allows_smoothing = true;
				} else {
					_measurement_allows_smoothing = false;
				}
			}
		} // estimate complete

		// new start time for next iteration
		_measurement_start_time = _measurement_time;
		_measurement_end_frame += MEASURE_FPS_OVER_NUM_FRAMES;
	}

	return _measurement_allows_smoothing;
}

int64_t MainTimerSync::smooth_delta(int64_t p_delta) {
	// Conditions to disable smoothing.
	// Note that vsync is a request, it cannot be relied on, the OS may override this.
	// If the OS turns vsync on without vsync in the app, smoothing will not be enabled.
	// If the OS turns vsync off with sync enabled in the app, the smoothing must detect this
	// via the error metric and switch off.
	// Also only try smoothing if vsync is enabled (classical vsync, not new types) ..
	// This condition is currently checked before calling smooth_delta().
	if (!OS::is_delta_smoothing_enabled() || Engine::is_editor_hint()) {
		return p_delta;
	}

	// only attempt smoothing if vsync is selected
	DisplayServerEnums::VSyncMode vsync_mode = DisplayServer::window_get_vsync_mode(DisplayServerEnums::MAIN_WINDOW_ID);
	if (vsync_mode != DisplayServerEnums::VSYNC_ENABLED) {
		return p_delta;
	}

	// Very important, ignore long deltas and pass them back unmodified.
	// This is to deal with resuming after suspend for long periods.
	if (p_delta > 1000000) {
		return p_delta;
	}

	// keep a running guesstimate of the FPS, and turn off smoothing if
	// conditions not close to the estimated FPS
	if (!fps_allows_smoothing(p_delta)) {
		return p_delta;
	}

	// we can't cope with negative deltas .. OS bug on some hardware
	// and also very small deltas caused by vsync being off.
	// This could possibly be part of a hiccup, this value isn't fixed in stone...
	if (p_delta < 1000) {
		return p_delta;
	}

	// note still some vsync off will still get through to this point...
	// and we need to cope with it by not converging the estimator / and / or not smoothing
	update_refresh_rate_estimator(p_delta);

	// no smoothing until we know what the refresh rate is
	if (!_estimate_complete) {
		return p_delta;
	}

	// accumulate the time we have available to use
	_leftover_time += p_delta;

	// how many vsyncs units can we fit?
	int64_t units = _leftover_time / _vsync_delta;

	// a delta must include minimum 1 vsync
	// (if it is less than that, it is either random error or we are no longer running at the vsync rate,
	// in which case we should switch off delta smoothing, or re-estimate the refresh rate)
	units = MAX(units, 1);

	_leftover_time -= units * _vsync_delta;

	return units * _vsync_delta;
}

/////////////////////////////////////

// returns the fraction of p_physics_step required for the timer to overshoot
// before advance_core considers changing the physics_steps return from
// the typical values as defined by typical_physics_steps
double MainTimerSync::get_physics_jitter_fix() {
	return Engine::get_physics_jitter_fix();
}

// gets our best bet for the average number of physics steps per render frame
// return value: number of frames back this data is consistent
int MainTimerSync::get_average_physics_steps(double &p_min, double &p_max) {
	p_min = typical_physics_steps[0];
	p_max = p_min + 1;

	for (int i = 1; i < CONTROL_STEPS; ++i) {
		const double typical_lower = typical_physics_steps[i];
		const double current_min = typical_lower / (i + 1);
		if (current_min > p_max) {
			return i; // bail out if further restrictions would void the interval
		} else if (current_min > p_min) {
			p_min = current_min;
		}
		const double current_max = (typical_lower + 1) / (i + 1);
		if (current_max < p_min) {
			return i;
		} else if (current_max < p_max) {
			p_max = current_max;
		}
	}

	return CONTROL_STEPS;
}

// advance physics clock by p_process_step, return appropriate number of steps to simulate
MainFrameTime MainTimerSync::advance_core(double p_physics_step, int p_physics_ticks_per_second, double p_process_step) {
	MainFrameTime ret;

	ret.first.first = p_process_step;

	// simple determination of number of physics iteration
	time_accum += ret.first.first;
	ret.first.second = std::floor(time_accum * p_physics_ticks_per_second);

	int min_typical_steps = typical_physics_steps[0];
	int max_typical_steps = min_typical_steps + 1;

	// given the past recorded steps and typical steps to match, calculate bounds for this
	// step to be typical
	bool update_typical = false;

	for (int i = 0; i < CONTROL_STEPS - 1; ++i) {
		int steps_left_to_match_typical = typical_physics_steps[i + 1] - accumulated_physics_steps[i];
		if (steps_left_to_match_typical > max_typical_steps ||
				steps_left_to_match_typical + 1 < min_typical_steps) {
			update_typical = true;
			break;
		}

		if (steps_left_to_match_typical > min_typical_steps) {
			min_typical_steps = steps_left_to_match_typical;
		}
		if (steps_left_to_match_typical + 1 < max_typical_steps) {
			max_typical_steps = steps_left_to_match_typical + 1;
		}
	}

#ifdef DEBUG_ENABLED
	if (max_typical_steps < 0) {
		WARN_PRINT_ONCE("`max_typical_steps` is negative. This could hint at an engine bug or system timer misconfiguration.");
	}
#endif

	// try to keep it consistent with previous iterations
	if (ret.first.second < min_typical_steps) {
		const int max_possible_steps = std::floor((time_accum)*p_physics_ticks_per_second + get_physics_jitter_fix());
		if (max_possible_steps < min_typical_steps) {
			ret.first.second = max_possible_steps;
			update_typical = true;
		} else {
			ret.first.second = min_typical_steps;
		}
	} else if (ret.first.second > max_typical_steps) {
		const int min_possible_steps = std::floor((time_accum)*p_physics_ticks_per_second - get_physics_jitter_fix());
		if (min_possible_steps > max_typical_steps) {
			ret.first.second = min_possible_steps;
			update_typical = true;
		} else {
			ret.first.second = max_typical_steps;
		}
	}

	if (ret.first.second < 0) {
		ret.first.second = 0;
	}

	time_accum -= ret.first.second * p_physics_step;

	// keep track of accumulated step counts
	for (int i = CONTROL_STEPS - 2; i >= 0; --i) {
		accumulated_physics_steps[i + 1] = accumulated_physics_steps[i] + ret.first.second;
	}
	accumulated_physics_steps[0] = ret.first.second;

	if (update_typical) {
		for (int i = CONTROL_STEPS - 1; i >= 0; --i) {
			if (typical_physics_steps[i] > accumulated_physics_steps[i]) {
				typical_physics_steps[i] = accumulated_physics_steps[i];
			} else if (typical_physics_steps[i] < accumulated_physics_steps[i] - 1) {
				typical_physics_steps[i] = accumulated_physics_steps[i] - 1;
			}
		}
	}

	return ret;
}

// calls advance_core, keeps track of deficit it adds to animaption_step, make sure the deficit sum stays close to zero
MainFrameTime MainTimerSync::advance_checked(double p_physics_step, int p_physics_ticks_per_second, double p_process_step) {
	if (fixed_fps != -1) {
		p_process_step = 1.0 / fixed_fps;
	}

	float min_output_step = p_process_step / 8;
	min_output_step = MAX(min_output_step, 1E-6);

	// compensate for last deficit
	p_process_step += time_deficit;

	MainFrameTime ret = advance_core(p_physics_step, p_physics_ticks_per_second, p_process_step);

	// we will do some clamping on ret.first.first and need to sync those changes to time_accum,
	// that's easiest if we just remember their fixed difference now
	const double process_minus_accum = ret.first.first - time_accum;

	// first, least important clamping: keep ret.first.first consistent with typical_physics_steps.
	// this smoothes out the process steps and culls small but quick variations.
	{
		double min_average_physics_steps, max_average_physics_steps;
		int consistent_steps = get_average_physics_steps(min_average_physics_steps, max_average_physics_steps);
		if (consistent_steps > 3) {
			main_frame_time_clamp_process_step(ret, min_average_physics_steps * p_physics_step, max_average_physics_steps * p_physics_step);
		}
	}

	// second clamping: keep abs(time_deficit) < jitter_fix * frame_slise
	double max_clock_deviation = get_physics_jitter_fix() * p_physics_step;
	main_frame_time_clamp_process_step(ret, p_process_step - max_clock_deviation, p_process_step + max_clock_deviation);

	// last clamping: make sure time_accum is between 0 and p_physics_step for consistency between physics and process
	main_frame_time_clamp_process_step(ret, process_minus_accum, process_minus_accum + p_physics_step);

	// all the operations above may have turned ret.p_process_step negative or zero, keep a minimal value
	if (ret.first.first < min_output_step) {
		ret.first.first = min_output_step;
	}

	// restore time_accum
	time_accum = ret.first.first - process_minus_accum;

	// forcing ret.first.first to be positive may trigger a violation of the
	// promise that time_accum is between 0 and p_physics_step
#ifdef DEBUG_ENABLED
	if (time_accum < -1E-7) {
		WARN_PRINT_ONCE("Intermediate value of `time_accum` is negative. This could hint at an engine bug or system timer misconfiguration.");
	}
#endif

	if (time_accum > p_physics_step) {
		const int extra_physics_steps = std::floor(time_accum * p_physics_ticks_per_second);
		time_accum -= extra_physics_steps * p_physics_step;
		ret.first.second += extra_physics_steps;
	}

#ifdef DEBUG_ENABLED
	if (time_accum < -1E-7) {
		WARN_PRINT_ONCE("Final value of `time_accum` is negative. It should always be between 0 and `p_physics_step`. This hints at an engine bug.");
	}
	if (time_accum > p_physics_step + 1E-7) {
		WARN_PRINT_ONCE("Final value of `time_accum` is larger than `p_physics_step`. It should always be between 0 and `p_physics_step`. This hints at an engine bug.");
	}
#endif

	// track deficit
	time_deficit = p_process_step - ret.first.first;

	// p_physics_step is 1.0 / iterations_per_sec
	// i.e. the time in seconds taken by a physics tick
	ret.second = time_accum / p_physics_step;

	return ret;
}

// determine wall clock step since last iteration
double MainTimerSync::get_cpu_process_step() {
	uint64_t cpu_ticks_elapsed = current_cpu_ticks_usec - last_cpu_ticks_usec;
	last_cpu_ticks_usec = current_cpu_ticks_usec;

	cpu_ticks_elapsed = smooth_delta(cpu_ticks_elapsed);

	return cpu_ticks_elapsed / 1000000.0;
}

// start the clock
void MainTimerSync::init(uint64_t p_cpu_ticks_usec) {
	current_cpu_ticks_usec = last_cpu_ticks_usec = p_cpu_ticks_usec;
}

// set measured wall clock time
void MainTimerSync::set_cpu_ticks_usec(uint64_t p_cpu_ticks_usec) {
	current_cpu_ticks_usec = p_cpu_ticks_usec;
}

void MainTimerSync::set_fixed_fps(int p_fixed_fps) {
	fixed_fps = p_fixed_fps;
}

// advance one physics frame, return timesteps to take
MainFrameTime MainTimerSync::advance(double p_physics_step, int p_physics_ticks_per_second) {
	double cpu_process_step = get_cpu_process_step();

	return advance_checked(p_physics_step, p_physics_ticks_per_second, cpu_process_step);
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.hh"
#endif // NAVIGATION_2D_DISABLED

#ifndef NAVIGATION_3D_DISABLED
#include "servers/display/display_server.hh"
#endif // NAVIGATION_3D_DISABLED

#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.hh"
#endif // PHYSICS_2D_DISABLED

#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.hh"
#endif // PHYSICS_3D_DISABLED

int Performance::_get_orphan_node_count()
{
#ifdef DEBUG_ENABLED
	const int total_node_count = Node::total_node_count.get();
	const int orphan_node_count = total_node_count - _get_node_count();
	return orphan_node_count;
#else
	return 0;
#endif
}

String Performance::get_monitor_name(Monitor p_monitor)
{
	ERR_FAIL_INDEX_V(p_monitor, MONITOR_MAX, String());
	static const char* names[MONITOR_MAX] = {
		PNAME("time/fps"),
		PNAME("time/process"),
		PNAME("time/physics_process"),
		PNAME("time/navigation_process"),
		PNAME("memory/static"),
		PNAME("memory/static_max"),
		PNAME("memory/msg_buf_max"),
		PNAME("object/objects"),
		PNAME("object/resources"),
		PNAME("object/nodes"),
		PNAME("object/orphan_nodes"),
		PNAME("raster/total_objects_drawn"),
		PNAME("raster/total_primitives_drawn"),
		PNAME("raster/total_draw_calls"),
		PNAME("video/video_mem"),
		PNAME("video/texture_mem"),
		PNAME("video/buffer_mem"),
		PNAME("physics_2d/active_objects"),
		PNAME("physics_2d/collision_pairs"),
		PNAME("physics_2d/islands"),
		PNAME("physics_3d/active_objects"),
		PNAME("physics_3d/collision_pairs"),
		PNAME("physics_3d/islands"),
		PNAME("audio/driver/output_latency"),
#if !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
		PNAME("navigation/active_maps"),
		PNAME("navigation/regions"),
		PNAME("navigation/agents"),
		PNAME("navigation/links"),
		PNAME("navigation/polygons"),
		PNAME("navigation/edges"),
		PNAME("navigation/edges_merged"),
		PNAME("navigation/edges_connected"),
		PNAME("navigation/edges_free"),
		PNAME("navigation/obstacles"),
#endif // !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
		PNAME("pipeline/compilations_canvas"),
		PNAME("pipeline/compilations_mesh"),
		PNAME("pipeline/compilations_surface"),
		PNAME("pipeline/compilations_draw"),
		PNAME("pipeline/compilations_specialization"),
#ifndef NAVIGATION_2D_DISABLED
		PNAME("navigation_2d/active_maps"),
		PNAME("navigation_2d/regions"),
		PNAME("navigation_2d/agents"),
		PNAME("navigation_2d/links"),
		PNAME("navigation_2d/polygons"),
		PNAME("navigation_2d/edges"),
		PNAME("navigation_2d/edges_merged"),
		PNAME("navigation_2d/edges_connected"),
		PNAME("navigation_2d/edges_free"),
		PNAME("navigation_2d/obstacles"),
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		PNAME("navigation_3d/active_maps"),
		PNAME("navigation_3d/regions"),
		PNAME("navigation_3d/agents"),
		PNAME("navigation_3d/links"),
		PNAME("navigation_3d/polygons"),
		PNAME("navigation_3d/edges"),
		PNAME("navigation_3d/edges_merged"),
		PNAME("navigation_3d/edges_connected"),
		PNAME("navigation_3d/edges_free"),
		PNAME("navigation_3d/obstacles"),
#endif // NAVIGATION_3D_DISABLED
	};
	static_assert(std_size(names) == MONITOR_MAX);

	return names[p_monitor];
}

double Performance::get_monitor(Monitor p_monitor)
{
	int info = 0;

	switch (p_monitor) {
	case TIME_FPS:
		return Engine::get_frames_per_second();
	case TIME_PROCESS:
		return _process_time;
	case TIME_PHYSICS_PROCESS:
		return _physics_process_time;
	case TIME_NAVIGATION_PROCESS:
		return _navigation_process_time;
	case MEMORY_STATIC:
		return Memory::get_mem_usage();
	case MEMORY_STATIC_MAX:
		return Memory::get_mem_max_usage();
	case OBJECT_RESOURCE_COUNT:
		return ResourceCache::get_cached_resource_count();
	case OBJECT_NODE_COUNT:
		return _get_node_count();
	case OBJECT_ORPHAN_NODE_COUNT:
		return _get_orphan_node_count();
	case RENDER_TOTAL_OBJECTS_IN_FRAME:
		return Renderer::get_rendering_info(RSE::RENDERING_INFO_TOTAL_OBJECTS_IN_FRAME);
	case RENDER_TOTAL_PRIMITIVES_IN_FRAME:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME);
	case RENDER_TOTAL_DRAW_CALLS_IN_FRAME:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME);
	case RENDER_VIDEO_MEM_USED:
		return Renderer::get_rendering_info(RSE::RENDERING_INFO_VIDEO_MEM_USED);
	case RENDER_TEXTURE_MEM_USED:
		return Renderer::get_rendering_info(RSE::RENDERING_INFO_TEXTURE_MEM_USED);
	case RENDER_BUFFER_MEM_USED:
		return Renderer::get_rendering_info(RSE::RENDERING_INFO_BUFFER_MEM_USED);
	case PIPELINE_COMPILATIONS_CANVAS:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_CANVAS);
	case PIPELINE_COMPILATIONS_MESH:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_MESH);
	case PIPELINE_COMPILATIONS_SURFACE:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_SURFACE);
	case PIPELINE_COMPILATIONS_DRAW:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_DRAW);
	case PIPELINE_COMPILATIONS_SPECIALIZATION:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_SPECIALIZATION);
#ifndef PHYSICS_2D_DISABLED
	case PHYSICS_2D_ACTIVE_OBJECTS:
		return PhysicsServer2D::get_process_info(PS2DE::INFO_ACTIVE_OBJECTS);
	case PHYSICS_2D_COLLISION_PAIRS:
		return PhysicsServer2D::get_process_info(PS2DE::INFO_COLLISION_PAIRS);
	case PHYSICS_2D_ISLAND_COUNT:
		return PhysicsServer2D::get_process_info(PS2DE::INFO_ISLAND_COUNT);
#else
	case PHYSICS_2D_ACTIVE_OBJECTS:
		return 0;
	case PHYSICS_2D_COLLISION_PAIRS:
		return 0;
	case PHYSICS_2D_ISLAND_COUNT:
		return 0;
#endif // PHYSICS_2D_DISABLED
#ifndef PHYSICS_3D_DISABLED
	case PHYSICS_3D_ACTIVE_OBJECTS:
		return PhysicsServer3D::get_process_info(PS3DE::INFO_ACTIVE_OBJECTS);
	case PHYSICS_3D_COLLISION_PAIRS:
		return PhysicsServer3D::get_process_info(PS3DE::INFO_COLLISION_PAIRS);
	case PHYSICS_3D_ISLAND_COUNT:
		return PhysicsServer3D::get_process_info(PS3DE::INFO_ISLAND_COUNT);
#else
	case PHYSICS_3D_ACTIVE_OBJECTS:
		return 0;
	case PHYSICS_3D_COLLISION_PAIRS:
		return 0;
	case PHYSICS_3D_ISLAND_COUNT:
		return 0;
#endif // PHYSICS_3D_DISABLED

	case AUDIO_OUTPUT_LATENCY:
		return AudioServer::get_output_latency();

		// Deprecated, use the 2D/3D specific ones instead.
	case NAVIGATION_ACTIVE_MAPS:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_ACTIVE_MAPS);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_ACTIVE_MAPS);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_REGION_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_REGION_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_REGION_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_AGENT_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_AGENT_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_AGENT_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_LINK_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_LINK_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_LINK_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_POLYGON_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_POLYGON_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_POLYGON_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_EDGE_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_EDGE_MERGE_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_MERGE_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_MERGE_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_EDGE_CONNECTION_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_CONNECTION_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_CONNECTION_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_EDGE_FREE_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_FREE_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_FREE_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_OBSTACLE_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_OBSTACLE_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_OBSTACLE_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

#ifndef NAVIGATION_2D_DISABLED
	case NAVIGATION_2D_ACTIVE_MAPS:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_ACTIVE_MAPS);
	case NAVIGATION_2D_REGION_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_REGION_COUNT);
	case NAVIGATION_2D_AGENT_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_AGENT_COUNT);
	case NAVIGATION_2D_LINK_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_LINK_COUNT);
	case NAVIGATION_2D_POLYGON_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_POLYGON_COUNT);
	case NAVIGATION_2D_EDGE_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_COUNT);
	case NAVIGATION_2D_EDGE_MERGE_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_MERGE_COUNT);
	case NAVIGATION_2D_EDGE_CONNECTION_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_CONNECTION_COUNT);
	case NAVIGATION_2D_EDGE_FREE_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_FREE_COUNT);
	case NAVIGATION_2D_OBSTACLE_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_OBSTACLE_COUNT);
#endif // NAVIGATION_2D_DISABLED

#ifndef NAVIGATION_3D_DISABLED
	case NAVIGATION_3D_ACTIVE_MAPS:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_ACTIVE_MAPS);
	case NAVIGATION_3D_REGION_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_REGION_COUNT);
	case NAVIGATION_3D_AGENT_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_AGENT_COUNT);
	case NAVIGATION_3D_LINK_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_LINK_COUNT);
	case NAVIGATION_3D_POLYGON_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_POLYGON_COUNT);
	case NAVIGATION_3D_EDGE_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_COUNT);
	case NAVIGATION_3D_EDGE_MERGE_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_MERGE_COUNT);
	case NAVIGATION_3D_EDGE_CONNECTION_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_CONNECTION_COUNT);
	case NAVIGATION_3D_EDGE_FREE_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_FREE_COUNT);
	case NAVIGATION_3D_OBSTACLE_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_OBSTACLE_COUNT);
#endif // NAVIGATION_3D_DISABLED

	default: {
	}
	}

	return 0;
}

Performance::MonitorType Performance::get_monitor_type(Monitor p_monitor)
{
	ERR_FAIL_INDEX_V(p_monitor, MONITOR_MAX, MONITOR_TYPE_QUANTITY);
	// ugly
	static const MonitorType types[MONITOR_MAX] = {
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_TIME,
		MONITOR_TYPE_TIME,
		MONITOR_TYPE_TIME,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_TIME,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
#ifndef _3D_DISABLED
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
#endif // _3D_DISABLED

	};
	static_assert((sizeof(types) / sizeof(MonitorType)) == MONITOR_MAX);

	return types[p_monitor];
}

void Performance::set_process_time(double p_pt) { _process_time = p_pt; }

void Performance::set_physics_process_time(double p_pt) { _physics_process_time = p_pt; }

void Performance::set_navigation_process_time(double p_pt) { _navigation_process_time = p_pt; }

uint64_t Performance::get_monitor_modification_time() { return _monitor_modification_time; }

void Performance::initialize()
{
	_process_time = 0.0;
	_physics_process_time = 0.0;
	_navigation_process_time = 0.0;
	_monitor_modification_time = 0;
	_initialized = true;
}

void Performance::finalize()
{
	_process_time = 0.0;
	_physics_process_time = 0.0;
	_navigation_process_time = 0.0;
	_monitor_modification_time = 0;
	_initialized = false;
}

int Performance::_get_node_count() { return 0; }

#include "servers/display/display_server.hh"

void unregister_android_api()
{
#if !defined(ANDROID_ENABLED)
	JavaClassWrapper::finalize();
#endif
}

#if !defined(ANDROID_ENABLED)

String JavaClass::get_java_class_name() const { return ""; }

Ref<JavaClass> JavaClass::get_java_parent_class() const { return Ref<JavaClass>(); }

bool JavaClass::has_java_method(const String&) const { return false; }

JavaClass::JavaClass() {}

JavaClass::~JavaClass() {}

Ref<JavaClass> JavaObject::get_java_class() const { return Ref<JavaClass>(); }

bool JavaObject::has_java_method(const String&) const { return false; }

void JavaClassWrapper::initialize() {}

void JavaClassWrapper::finalize() {}

Ref<JavaClass> JavaClassWrapper::_wrap(const String&, bool) { return Ref<JavaClass>(); }

void register_android_api() {}

#endif

#include "servers/display/display_server.hh"

#if defined(IOS_ENABLED)

void register_ios_api() {
	godot_apple_embedded_plugins_initialize();
}

void unregister_ios_api() {
	godot_apple_embedded_plugins_deinitialize();
}

#else

void register_ios_api() {}
void unregister_ios_api() {}

#endif // IOS_ENABLED

#include "servers/display/display_server.hh"

#if defined(VISIONOS_ENABLED)

void register_visionos_api() {
	godot_apple_embedded_plugins_initialize();
}

void unregister_visionos_api() {
	godot_apple_embedded_plugins_deinitialize();
}

#else

void register_visionos_api() {}
void unregister_visionos_api() {}

#endif // VISIONOS_ENABLED

#include "servers/display/display_server.hh"

void unregister_web_api() {}

void register_web_api() {}

#if !defined(WEB_ENABLED)

bool JavaScriptBridge::pwa_needs_update() { return false; }

Error JavaScriptBridge::pwa_update() { return ERR_UNAVAILABLE; }

void JavaScriptBridge::force_fs_sync() {}

void JavaScriptBridge::download_buffer(
	Vector<uint8_t> p_arr, const String& p_name, const String& p_mime)
{
}

#endif

#define DEFINE_MAIN_GENERATED_REGISTRIES
#include "main/splash.gen.h"


#ifdef TOOLS_ENABLED
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

static String _get_indent(const String& p_text)
{
	String indent;
	bool has_text = false;
	int line_start = 0;

	for (int i = 0; i < p_text.length(); i++) {
		const char32_t c = p_text[i];
		if (c == '\n') {
			line_start = i + 1;
		}
		else if (c > 32) {
			has_text = true;
			indent = p_text.substr(line_start, i - line_start);
			break; // Indentation of the first line that has text.
		}
	}
	if (!has_text) {
		return p_text;
	}
	return indent;
}

static String _translate_doc_string(const String& p_text)
{
	const String indent = _get_indent(p_text);
	const String message = p_text.dedent().strip_edges();
	const String translated =
		TranslationServer::get_doc_domain()->translate(message, String());
	// No need to restore stripped edges because they'll be stripped again later.
	return translated.indent(indent);
}

Error DocTools::load_classes(const String& p_dir)
{
	Error err;
	Ref<DirAccess> da = DirAccess::open(p_dir, &err);
	if (da.is_null()) {
		return err;
	}

	da->list_dir_begin();
	String path;
	path = da->get_next();
	while (!path.is_empty()) {
		if (!da->current_is_dir() && path.ends_with("xml")) {
			Ref<XMLParser> parser = memnew(XMLParser);
			Error err2 = parser->open(p_dir.path_join(path));
			if (err2) {
				return err2;
			}

			_load(parser);
		}
		path = da->get_next();
	}

	da->list_dir_end();

	return OK;
}

Error DocTools::erase_classes(const String& p_dir)
{
	Error err;
	Ref<DirAccess> da = DirAccess::open(p_dir, &err);
	if (da.is_null()) {
		return err;
	}

	List<String> to_erase;

	da->list_dir_begin();
	String path;
	path = da->get_next();
	while (!path.is_empty()) {
		if (!da->current_is_dir() && path.ends_with("xml")) {
			to_erase.push_back(path);
		}
		path = da->get_next();
	}
	da->list_dir_end();

	while (to_erase.size()) {
		da->remove(to_erase.front()->get());
		to_erase.pop_front();
	}

	return OK;
}

static void _write_string(Ref<FileAccess> f, int p_tablevel, const String& p_string)
{
	if (p_string.is_empty()) {
		return;
	}
	String tab = String("\t").repeat(p_tablevel);
	f->store_string(tab + p_string + "\n");
}

Error DocTools::load_compressed(
	const uint8_t* p_data, int64_t p_compressed_size, int64_t p_uncompressed_size)
{
	Vector<uint8_t> data;
	data.resize(p_uncompressed_size);
	const int64_t ret = Compression::decompress(
		data.ptrw(), p_uncompressed_size, p_data, p_compressed_size, Compression::MODE_DEFLATE);
	ERR_FAIL_COND_V_MSG(ret == -1, ERR_FILE_CORRUPT, "Compressed file is corrupt.");

	Ref<XMLParser> parser = memnew(XMLParser);
	Error err = parser->open_buffer(data);
	if (err) {
		return err;
	}

	_load(parser);

	return OK;
}

Error DocTools::load_xml(const uint8_t* p_data, int64_t p_size)
{
	Ref<XMLParser> parser = memnew(XMLParser);
	Error err = parser->_open_buffer(p_data, p_size);
	if (err) {
		return err;
	}

	_load(parser);

	return OK;
}

Error DocTools::_load(Ref<XMLParser> parser) { return OK; }

Error DocTools::save_classes(const String& p_default_path,
	const HashMap<String, String>& p_class_path, bool p_use_relative_schema)
{
	return OK;
}


#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

bool EditorPaths::are_paths_valid() { return _initialized ? paths_valid : false; }

String EditorPaths::get_data_dir() { return _initialized ? data_dir : String(); }

String EditorPaths::get_config_dir() { return _initialized ? config_dir : String(); }

String EditorPaths::get_cache_dir() { return _initialized ? cache_dir : String(); }

String EditorPaths::get_temp_dir() { return _initialized ? temp_dir : String(); }

String EditorPaths::get_project_data_dir() { return _initialized ? project_data_dir : String(); }

bool EditorPaths::is_self_contained() { return _initialized ? self_contained : false; }

String EditorPaths::get_self_contained_file()
{
	return _initialized ? self_contained_file : String();
}

String EditorPaths::get_export_templates_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_data_dir().path_join(export_templates_folder);
}

String EditorPaths::get_debug_keystore_path()
{
#ifdef ANDROID_ENABLED
	return "assets://keystores/debug.keystore";
#else
	return get_data_dir().path_join("keystores/debug.keystore");
#endif
}

// This returns paths like "res://.godot/editor".
String EditorPaths::get_project_settings_dir()
{
	return get_project_data_dir().path_join("editor");
}

String EditorPaths::get_text_editor_themes_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_config_dir().path_join(text_editor_themes_folder);
}

String EditorPaths::get_script_templates_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_config_dir().path_join(script_templates_folder);
}

String EditorPaths::get_feature_profiles_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_config_dir().path_join(feature_profiles_folder);
}

void EditorPaths::finalize()
{
	if (!_initialized) {
		return;
	}
	paths_valid = false;
	self_contained = false;
	data_dir = String();
	config_dir = String();
	cache_dir = String();
	temp_dir = String();
	project_data_dir = String();
	self_contained_file = String();
	export_templates_folder = String();
	text_editor_themes_folder = String();
	script_templates_folder = String();
	feature_profiles_folder = String();
	_initialized = false;
}

void EditorPaths::initialize()
{
	ERR_FAIL_COND(_initialized);
	_initialized = true;
	paths_valid = false;
	self_contained = false;
	export_templates_folder = "export_templates";
	text_editor_themes_folder = "text_editor_themes";
	script_templates_folder = "script_templates";
	feature_profiles_folder = "feature_profiles";

	project_data_dir = ProjectSettings::get_project_data_path();

	// Self-contained mode if a `._sc_` or `_sc_` file is present in executable dir.
	String exe_path = OS::get_executable_path().get_base_dir();
	Ref<DirAccess> d = DirAccess::create_for_path(exe_path);
	if (d->file_exists(exe_path + "/._sc_")) {
		self_contained = true;
		self_contained_file = exe_path + "/._sc_";
	}
	else if (d->file_exists(exe_path + "/_sc_")) {
		self_contained = true;
		self_contained_file = exe_path + "/_sc_";
	}

	// On macOS, look outside .app bundle, since .app bundle is read-only.
	// Note: This will not work if Gatekeeper path randomization is active.
	if (OS::has_feature("macos") && exe_path.ends_with("MacOS") &&
		exe_path.path_join("..").simplify_path().ends_with("Contents")) {
		exe_path = exe_path.path_join("../../..").simplify_path();
		d = DirAccess::create_for_path(exe_path);
		if (d->file_exists(exe_path + "/._sc_")) {
			self_contained = true;
			self_contained_file = exe_path + "/._sc_";
		}
		else if (d->file_exists(exe_path + "/_sc_")) {
			self_contained = true;
			self_contained_file = exe_path + "/_sc_";
		}
	}

	String data_path;
	String config_path;
	String cache_path;

	if (self_contained) {
		// editor is self contained, all in same folder
		data_path = exe_path;
		data_dir = data_path.path_join("editor_data");
		config_path = exe_path;
		config_dir = data_dir;
		cache_path = exe_path;
		cache_dir = data_dir.path_join("cache");
		temp_dir = data_dir.path_join("temp");
	}
	else {
		// Typically XDG_DATA_HOME or %APPDATA%.
		data_path = OS::get_data_path();
		data_dir = data_path.path_join(OS::get_godot_dir_name());
		// Can be different from data_path e.g. on Linux or macOS.
		config_path = OS::get_config_path();
		config_dir = config_path.path_join(OS::get_godot_dir_name());
		// Can be different from above paths, otherwise a subfolder of data_dir.
		cache_path = OS::get_cache_path();
		if (cache_path == data_path) {
			cache_dir = data_dir.path_join("cache");
		}
		else {
			cache_dir = cache_path.path_join(OS::get_godot_dir_name());
		}
		temp_dir = OS::get_temp_path();
	}

	paths_valid =
		(!data_path.is_empty() && !config_path.is_empty() && !cache_path.is_empty());
	ERR_FAIL_COND_MSG(!paths_valid, "Editor data, config, or cache paths are invalid.");

	// Validate or create each dir and its relevant subdirectories.

	Ref<DirAccess> dir = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);

	// Data dir.
	{
		if (dir->change_dir(data_dir) != OK) {
			dir->make_dir_recursive(data_dir);
			if (dir->change_dir(data_dir) != OK) {
				ERR_PRINT("Could not create editor data directory: " + data_dir);
				paths_valid = false;
			}
		}

		if (!dir->dir_exists(export_templates_folder)) {
			dir->make_dir(export_templates_folder);
		}
	}

	// Config dir.
	{
		if (dir->change_dir(config_dir) != OK) {
			dir->make_dir_recursive(config_dir);
			if (dir->change_dir(config_dir) != OK) {
				ERR_PRINT("Could not create editor config directory: " + config_dir);
				paths_valid = false;
			}
		}

		if (!dir->dir_exists(text_editor_themes_folder)) {
			dir->make_dir(text_editor_themes_folder);
		}
		if (!dir->dir_exists(script_templates_folder)) {
			dir->make_dir(script_templates_folder);
		}
		if (!dir->dir_exists(feature_profiles_folder)) {
			dir->make_dir(feature_profiles_folder);
		}
	}

	// Cache dir.
	{
		if (dir->change_dir(cache_dir) != OK) {
			dir->make_dir_recursive(cache_dir);
			if (dir->change_dir(cache_dir) != OK) {
				ERR_PRINT("Could not create editor cache directory: " + cache_dir);
				paths_valid = false;
			}
		}
	}

	// Temporary dir.
	{
		if (dir->change_dir(temp_dir) != OK) {
			dir->make_dir_recursive(temp_dir);
			if (dir->change_dir(temp_dir) != OK) {
				ERR_PRINT("Could not create editor temporary directory: " + temp_dir);
				paths_valid = false;
			}
		}
	}

	// Validate or create project-specific editor data dir,
	// including shader cache subdir.
	if (Engine::is_project_manager_hint() ||
		(Main::is_cmdline_tool() && !ProjectSettings::is_project_loaded())) {
		// Nothing to create, use shared editor data dir for shader cache.
		Engine::set_shader_cache_path(data_dir);
	}
	else {
		Ref<DirAccess> dir_res = DirAccess::create(DirAccess::ACCESS_RESOURCES);
		if (dir_res->change_dir(project_data_dir) != OK) {
			dir_res->make_dir_recursive(project_data_dir);
			if (dir_res->change_dir(project_data_dir) != OK) {
				ERR_PRINT("Could not create project data directory (" + project_data_dir +
						  ") in: " + dir_res->get_current_dir());
				paths_valid = false;
			}
		}

		// Check that the project data directory `.gdignore` file exists.
		String project_data_gdignore_file_path = project_data_dir.path_join(".gdignore");
		if (!FileAccess::exists(project_data_gdignore_file_path)) {
			// Add an empty .gdignore file to avoid scan.
			Ref<FileAccess> f =
				FileAccess::open(project_data_gdignore_file_path, FileAccess::WRITE);
			if (f.is_valid()) {
				f->store_line("");
			}
			else {
				ERR_PRINT("Failed to create file " + project_data_gdignore_file_path.quote() + ".");
			}
		}

		Engine::set_shader_cache_path(project_data_dir);

		// Editor metadata dir.
		if (!dir_res->dir_exists("editor")) {
			dir_res->make_dir("editor");
		}
		// Imported assets dir.
		String imported_files_path = ProjectSettings::get_imported_files_path();
		if (!dir_res->dir_exists(imported_files_path)) {
			dir_res->make_dir(imported_files_path);
		}
	}
}

#endif // TOOLS_ENABLED
#if defined(STEAMAPI_ENABLED)
#if defined(STEAMAPI_ENABLED)

// SteamTracker is used to load SteamAPI dynamic library and initialize
// the interface, this notifies Steam that Godot editor is running and
// allow tracking of the usage time of child instances of the engine
// (e.g., opened projects).
//
// Currently, SteamAPI is not used by the engine in any way, and is not
// exposed to the scripting APIs.

enum SteamAPIInitResult {
	SteamAPIInitResult_OK = 0,
	SteamAPIInitResult_FailedGeneric = 1,
	SteamAPIInitResult_NoSteamClient = 2,
	SteamAPIInitResult_VersionMismatch = 3,
};

// https://partner.steamgames.com/doc/api/steam_api#SteamAPI_Init
typedef bool (*SteamAPI_InitFunction)();
typedef SteamAPIInitResult (*SteamAPI_InitFlatFunction)(char *r_err_msg);

// https://partner.steamgames.com/doc/api/steam_api#SteamAPI_Shutdown
typedef void (*SteamAPI_ShutdownFunction)();

namespace SteamTracker {
	void init();
	void shutdown();
} // namespace SteamTracker

#endif // STEAMAPI_ENABLED

#endif

#if defined(STEAMAPI_ENABLED)

// https://partner.steamgames.com/doc/sdk/api#initialization_and_shutdown

namespace SteamTracker {
static void *steam_library_handle = nullptr;
static SteamAPI_InitFunction steam_init_function = nullptr;
static SteamAPI_InitFlatFunction steam_init_flat_function = nullptr;
static SteamAPI_ShutdownFunction steam_shutdown_function = nullptr;
static bool steam_initialized = false;
static bool steam_active = false;

void init() {
	steam_active = true;
	String path;
	if (OS::has_feature("linuxbsd")) {
		path = OS::get_executable_path().get_base_dir().path_join("libsteam_api.so");
		if (!FileAccess::exists(path)) {
			path = OS::get_executable_path().get_base_dir().path_join("../lib").path_join("libsteam_api.so");
			if (!FileAccess::exists(path)) {
				return;
			}
		}
	} else if (OS::has_feature("windows")) {
		if (OS::has_feature("64")) {
			path = OS::get_executable_path().get_base_dir().path_join("steam_api64.dll");
		} else {
			path = OS::get_executable_path().get_base_dir().path_join("steam_api.dll");
		}
		if (!FileAccess::exists(path)) {
			return;
		}
	} else if (OS::has_feature("macos")) {
		path = OS::get_executable_path().get_base_dir().path_join("libsteam_api.dylib");
		if (!FileAccess::exists(path)) {
			path = OS::get_executable_path().get_base_dir().path_join("../Frameworks").path_join("libsteam_api.dylib");
			if (!FileAccess::exists(path)) {
				return;
			}
		}
	} else {
		return;
	}

	Error err = OS::open_dynamic_library(path, steam_library_handle);
	if (err != OK) {
		steam_library_handle = nullptr;
		return;
	}
	print_verbose("Loaded SteamAPI library");

	void *symbol_handle = nullptr;
	err = OS::get_dynamic_library_symbol_handle(steam_library_handle, "SteamAPI_InitFlat", symbol_handle, true); // Try new API, 1.59+.
	if (err != OK) {
		err = OS::get_dynamic_library_symbol_handle(steam_library_handle, "SteamAPI_Init", symbol_handle); // Try old API.
		if (err != OK) {
			return;
		}
		steam_init_function = (SteamAPI_InitFunction)symbol_handle;
	} else {
		steam_init_flat_function = (SteamAPI_InitFlatFunction)symbol_handle;
	}

	err = OS::get_dynamic_library_symbol_handle(steam_library_handle, "SteamAPI_Shutdown", symbol_handle);
	if (err != OK) {
		return;
	}
	steam_shutdown_function = (SteamAPI_ShutdownFunction)symbol_handle;

	if (steam_init_flat_function) {
		char err_msg[1024] = {};
		steam_initialized = (steam_init_flat_function(&err_msg[0]) == SteamAPIInitResult_OK);
	} else if (steam_init_function) {
		steam_initialized = steam_init_function();
	}
}

void shutdown() {
	if (!steam_active) {
		return;
	}
	if (steam_shutdown_function && steam_initialized) {
		steam_shutdown_function();
	}
	if (steam_library_handle) {
		OS::close_dynamic_library(steam_library_handle);
	}
	steam_library_handle = nullptr;
	steam_init_function = nullptr;
	steam_init_flat_function = nullptr;
	steam_shutdown_function = nullptr;
	steam_initialized = false;
	steam_active = false;
}
} // namespace SteamTracker

#endif // STEAMAPI_ENABLED

String _detect_voltaire_engine_root()
{
	String env_root = OS::get_environment("VOLTAIRE_ROOT").strip_edges();
	if (!env_root.is_empty() && DirAccess::dir_exists_absolute(env_root)) {
		return env_root.simplify_path();
	}

	auto probe_upwards = [](const String& p_start) -> String {
		if (p_start.is_empty()) {
			return String();
		}
		String cur = p_start.simplify_path();
		for (int depth = 0; depth < 7 && !cur.is_empty(); depth++) {
			if (FileAccess::exists(cur.path_join("build/voltaire.ninja")) ||
				FileAccess::exists(cur.path_join("premake5.lua")) ||
				FileAccess::exists(cur.path_join("scene/main/scene_tree.hh"))) {
				return cur;
			}
			String parent = cur.get_base_dir();
			if (parent.is_empty() || parent == cur) {
				break;
			}
			cur = parent;
		}
		return String();
	};

	String found = probe_upwards(OS::get_executable_path().get_base_dir());
	if (!found.is_empty()) {
		return found;
	}
	found = probe_upwards(s_initial_launch_cwd);
	if (!found.is_empty()) {
		return found;
	}
	return probe_upwards(OS::get_cwd());
}

static void _collect_game_cpp_sources_dir(const String& p_dir, bool p_recurse, Vector<String>& r_out)
{
	if (!DirAccess::dir_exists_absolute(p_dir)) {
		return;
	}
	Ref<DirAccess> da = DirAccess::open(p_dir);
	if (da.is_null()) {
		return;
	}
	Vector<String> files;
	Vector<String> subdirs;
	da->list_dir_begin();
	String item = da->get_next();
	while (!item.is_empty()) {
		if (item != "." && item != "..") {
			if (da->current_is_dir()) {
				if (p_recurse && !item.begins_with(".")) {
					subdirs.push_back(p_dir.path_join(item));
				}
			} else if (item.to_lower().ends_with(".cc") || item.to_lower().ends_with(".cpp") ||
					   item.to_lower().ends_with(".cxx") || item.to_lower().ends_with(".c")) {
				files.push_back(p_dir.path_join(item));
			}
		}
		item = da->get_next();
	}
	da->list_dir_end();
	files.sort();
	subdirs.sort();
	for (int i = 0; i < files.size(); i++) {
		r_out.push_back(files[i]);
	}
	for (int i = 0; i < subdirs.size(); i++) {
		_collect_game_cpp_sources_dir(subdirs[i], true, r_out);
	}
}

static void _split_ninja_shell_flags(const String& p_line, Vector<String>& r_tokens)
{
	String cur;
	bool in_single = false;
	bool in_double = false;
	const int len = p_line.length();
	for (int i = 0; i < len; i++) {
		const char32_t c = p_line[i];
		if (c == '\\' && !in_single && i + 1 < len) {
			const char32_t nxt = p_line[i + 1];
			if (in_double && (nxt == '"' || nxt == '\\' || nxt == '$' || nxt == '`')) {
				cur += String::chr(nxt);
				i++;
				continue;
			}
			if (!in_double) {
				cur += String::chr(nxt);
				i++;
				continue;
			}
		}
		if (c == '\'' && !in_double) {
			in_single = !in_single;
			continue;
		}
		if (c == '"' && !in_single) {
			in_double = !in_double;
			continue;
		}
		if (!in_single && !in_double && (c == ' ' || c == '\t' || c == '\r' || c == '\n')) {
			if (!cur.is_empty()) {
				r_tokens.push_back(cur);
				cur = String();
			}
			continue;
		}
		cur += String::chr(c);
	}
	if (!cur.is_empty()) {
		r_tokens.push_back(cur);
	}
}

static uint64_t _fnv1a_mix_str(uint64_t p_hash, const String& p_str)
{
	CharString utf8 = p_str.utf8();
	const uint8_t* ptr = reinterpret_cast<const uint8_t*>(utf8.get_data());
	const int n = utf8.length();
	for (int i = 0; i < n; i++) {
		p_hash ^= uint64_t(ptr[i]);
		p_hash *= 1099511628211ULL;
	}
	p_hash ^= 0xFFu;
	p_hash *= 1099511628211ULL;
	return p_hash;
}

static uint64_t _fnv1a_mix_u64(uint64_t p_hash, uint64_t p_val)
{
	for (int b = 0; b < 8; b++) {
		p_hash ^= (p_val >> (b * 8)) & 0xFFULL;
		p_hash *= 1099511628211ULL;
	}
	return p_hash;
}

uint64_t _file_mtime_ns(const String& p_path)
{
#if defined(UNIX_ENABLED)
	CharString utf8 = p_path.utf8();
	struct stat st;
	if (::stat(utf8.get_data(), &st) == 0) {
#if defined(__APPLE__)
		return uint64_t(st.st_mtimespec.tv_sec) * 1000000000ULL + uint64_t(st.st_mtimespec.tv_nsec);
#else
		return uint64_t(st.st_mtim.tv_sec) * 1000000000ULL + uint64_t(st.st_mtim.tv_nsec);
#endif
	}
	return 0;
#else
	return FileAccess::exists(p_path) ? FileAccess::get_modified_time(p_path) * 1000000000ULL : 0;
#endif
}

static bool _depfile_inputs_up_to_date(const String& p_dep_path, uint64_t p_obj_mtime_ns)
{
	if (!FileAccess::exists(p_dep_path)) {
		return false;
	}
	String txt = FileAccess::get_file_as_string(p_dep_path);
	int colon = txt.find(":");
	if (colon < 0) {
		return false;
	}
	String rhs = txt.substr(colon + 1).replace("\\\r\n", " ").replace("\\\n", " ");
	Vector<String> deps;
	String cur;
	const int len = rhs.length();
	for (int i = 0; i < len; i++) {
		const char32_t c = rhs[i];
		if (c == '\\' && i + 1 < len && rhs[i + 1] == ' ') {
			cur += " ";
			i++;
			continue;
		}
		if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
			if (!cur.is_empty()) {
				deps.push_back(cur);
				cur = String();
			}
			continue;
		}
		cur += String::chr(c);
	}
	if (!cur.is_empty()) {
		deps.push_back(cur);
	}
	if (deps.is_empty()) {
		return false;
	}
	for (int i = 0; i < deps.size(); i++) {
		const String& dep = deps[i];
		if (dep.ends_with(".gch")) {
			continue;
		}
		uint64_t dep_mt = _file_mtime_ns(dep);
		if (dep_mt == 0 || dep_mt > p_obj_mtime_ns) {
			return false;
		}
	}
	return true;
}

bool _host_supports_cpp_builds()
{
#if defined(WEB_ENABLED) || defined(ANDROID_ENABLED) || defined(IOS_ENABLED) || defined(VISIONOS_ENABLED)
	return false;
#else
	return true;
#endif
}

const char* _primary_game_module_relpath()
{
#if defined(WINDOWS_ENABLED)
	return "bin/game.dll";
#elif defined(MACOS_ENABLED)
	return "bin/libgame.dylib";
#elif defined(WEB_ENABLED)
	return "bin/libgame.wasm";
#elif defined(IOS_ENABLED) || defined(VISIONOS_ENABLED)
	return "Frameworks/libgame.framework";
#else
	return "bin/libgame.so";
#endif
}

const char* _primary_build_script_name()
{
#if defined(WINDOWS_ENABLED)
	return "build_game.bat";
#else
	return "build_game.sh";
#endif
}

static String _voltaire_sdk_cache_base_dir(const String& p_fallback_dir)
{
	const char* env_keys[] = { "TMPDIR", "TEMP", "TMP" };
	for (size_t i = 0; i < sizeof(env_keys) / sizeof(env_keys[0]); i++) {
		String v = OS::get_environment(env_keys[i]).strip_edges();
		if (!v.is_empty() && DirAccess::dir_exists_absolute(v)) {
			return v.simplify_path();
		}
	}
	String cp = OS::get_cache_path().strip_edges();
	if (!cp.is_empty() && DirAccess::dir_exists_absolute(cp)) {
		return cp.simplify_path();
	}
#if defined(UNIX_ENABLED)
	if (DirAccess::dir_exists_absolute("/tmp")) {
		return "/tmp";
	}
#endif
	return p_fallback_dir;
}

namespace GameModule
{
String derive_c_compiler(const String& p_cxx_bin, bool p_use_msvc_cl);
void build_c_compile_args(const Vector<String>& p_sdk_flags, bool p_use_msvc_cl,
	const String& p_clean_dir, const String& p_src, const String& p_obj_path,
	const String& p_dep_path, List<String>& r_args);
bool try_build_foreign_c_abi_project(
	const String& p_clean_dir, const String& p_engine_root, const String& p_out_so, bool& r_attempted);

bool build_project(const String& p_project_dir, const String& p_project_name)
{
	if (!_host_supports_cpp_builds()) {
		OS::printerr("GameModule::build_project: On-device C++ compilation is not available on this platform.\n");
		return false;
	}
	String base_cwd = s_initial_launch_cwd.is_empty() ? OS::get_cwd() : s_initial_launch_cwd;
	String target_dir = p_project_dir.strip_edges();
	if (target_dir.is_empty()) {
		target_dir = base_cwd;
	} else if (target_dir.is_relative_path()) {
		target_dir = base_cwd.path_join(target_dir);
	}
	String clean_dir = target_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir)) {
		OS::printerr("GameModule::build_project: Project directory does not exist: %s\n",
			clean_dir.utf8().get_data());
		return false;
	}

	String vltr_path = clean_dir.path_join("project.vltr");
	if (!FileAccess::exists(vltr_path)) {
		VoltaireProjectFile pf;
		String title = p_project_name.strip_edges();
		if (title.is_empty()) {
			title = clean_dir.get_file();
		}
		vltr_project_init(&pf, title.utf8().get_data(), "res://main.vscn");
		pf.header.flags |= PROJECT_FLAG_USE_3D;
		Ref<FileAccess> vfa = FileAccess::open(vltr_path, FileAccess::WRITE);
		if (vfa.is_valid()) {
			vfa->store_buffer(reinterpret_cast<const uint8_t*>(&pf), sizeof(VoltaireProjectFile));
			vfa->close();
			OS::print("Wrote %s\n", vltr_path.utf8().get_data());
		}
	}

	String engine_root = _detect_voltaire_engine_root();
	if (engine_root.is_empty()) {
		OS::printerr("GameModule::build_project: Could not locate Voltaire engine root. Set VOLTAIRE_ROOT.\n");
		return false;
	}
	String out_dir = clean_dir.path_join("bin");
#if defined(WINDOWS_ENABLED)
	String out_so = out_dir.path_join("game.dll");
#elif defined(MACOS_ENABLED)
	String out_so = out_dir.path_join("libgame.dylib");
#else
	String out_so = out_dir.path_join("libgame.so");
#endif

	Vector<String> sources;
	_collect_game_cpp_sources_dir(clean_dir, false, sources);
	_collect_game_cpp_sources_dir(clean_dir.path_join("src"), true, sources);
	if (sources.is_empty()) {
		bool foreign_attempted = false;
		bool foreign_ok = try_build_foreign_c_abi_project(clean_dir, engine_root, out_so, foreign_attempted);
		if (foreign_attempted) {
			if (foreign_ok) {
				OS::print("Built %s\n", out_so.utf8().get_data());
			}
			return foreign_ok;
		}
		OS::print("No C/C++ or C-ABI module sources found in %s; nothing to compile yet.\n",
			clean_dir.utf8().get_data());
		return true;
	}
	bool any_cpp = false;
	for (int i = 0; i < sources.size(); i++) {
		if (!sources[i].to_lower().ends_with(".c")) {
			any_cpp = true;
			break;
		}
	}

	String raw_cxxflags;
	String ninja_cxx;
	String ninja_path = engine_root.path_join("build/voltaire.ninja");
	if (FileAccess::exists(ninja_path)) {
		Ref<FileAccess> nfa = FileAccess::open(ninja_path, FileAccess::READ);
		if (nfa.is_valid()) {
			while (!nfa->eof_reached()) {
				String ln = nfa->get_line().strip_edges();
				if (raw_cxxflags.is_empty() &&
					(ln.begins_with("cxxflags_voltaire_editor_") ||
						ln.begins_with("cxxflags_voltaire_debug_") ||
						ln.begins_with("cxxflags_voltaire_template_debug_"))) {
					int eq = ln.find("=");
					if (eq >= 0) {
						raw_cxxflags = ln.substr(eq + 1).strip_edges();
					}
				} else if (ninja_cxx.is_empty() && ln.begins_with("command = ") &&
						   (ln.contains("$cxxflags ") || ln.contains("$cxxflags_voltaire_"))) {
					String cmd_rhs = ln.substr(10).strip_edges();
					int sp = cmd_rhs.find(" ");
					if (sp > 0) {
						String cand_cc = cmd_rhs.substr(0, sp).strip_edges();
						if (!cand_cc.begins_with("$")) {
							ninja_cxx = cand_cc;
						}
					}
				}
				if (!raw_cxxflags.is_empty() && !ninja_cxx.is_empty()) {
					break;
				}
			}
		}
	}

	String cxx_bin = OS::get_environment("VOLTAIRE_CXX").strip_edges();
	if (cxx_bin.is_empty() && !ninja_cxx.is_empty()) {
		cxx_bin = ninja_cxx;
	}
	if (cxx_bin.is_empty()) {
		cxx_bin = OS::get_environment("CXX").strip_edges();
	}

	bool use_msvc_cl = false;
#if defined(WINDOWS_ENABLED)
	{
		String low_cc = cxx_bin.to_lower();
		if (low_cc == "cl" || low_cc == "cl.exe" || low_cc.ends_with("/cl.exe") ||
			low_cc.ends_with("\\cl.exe") || (cxx_bin.is_empty() && raw_cxxflags.begins_with("/"))) {
			use_msvc_cl = true;
		}
	}
#endif
	if (cxx_bin.is_empty()) {
		if (use_msvc_cl) {
			cxx_bin = "cl";
		} else {
#if defined(MACOS_ENABLED)
			cxx_bin = "clang++";
#else
			cxx_bin = "g++";
#endif
		}
	}
#if defined(UNIX_ENABLED) && !defined(MACOS_ENABLED)
	if (cxx_bin == "g++") {
		List<String> ver_args;
		ver_args.push_back("--version");
		String ver_out;
		int vrc = 0;
		if (OS::execute("g++", ver_args, &ver_out, &vrc, false) != OK || vrc != 0) {
			cxx_bin = "clang++";
		}
	}
#endif
	const bool is_clang = !use_msvc_cl && cxx_bin.to_lower().contains("clang");

	Vector<String> sdk_flags;
	if (!raw_cxxflags.is_empty()) {
		Vector<String> parsed_tokens;
		_split_ninja_shell_flags(raw_cxxflags, parsed_tokens);
		for (int i = 0; i < parsed_tokens.size(); i++) {
			const String& tok = parsed_tokens[i];
			if (use_msvc_cl) {
				if (tok.begins_with("/I") || tok.begins_with("-I") || tok == "/Zi" ||
					tok == "/Z7" || tok.begins_with("/Fd")) {
					continue;
				}
			} else {
				if (tok.begins_with("-I") || tok == "-g" || tok == "-gdwarf-4" || tok == "-g2") {
					continue;
				}
			}
			sdk_flags.push_back(tok);
		}
	} else if (use_msvc_cl) {
		sdk_flags.push_back("/nologo");
		sdk_flags.push_back("/std:c++17");
		sdk_flags.push_back("/O2");
		sdk_flags.push_back("/w");
		sdk_flags.push_back("/EHsc-");
		sdk_flags.push_back("/GR");
		sdk_flags.push_back("/MD");
		sdk_flags.push_back("/DVOLTAIRE_BUILD");
		sdk_flags.push_back("/DNDEBUG");
		sdk_flags.push_back("/DTHREADS_ENABLED");
		sdk_flags.push_back("/DTOOLS_ENABLED");
		sdk_flags.push_back("/DDEBUG_ENABLED");
		sdk_flags.push_back("/DWINDOWS_ENABLED");
#if defined(REAL_T_IS_DOUBLE)
		sdk_flags.push_back("/DREAL_T_IS_DOUBLE");
#endif
	} else {
		sdk_flags.push_back("-std=gnu++17");
		sdk_flags.push_back("-O2");
		sdk_flags.push_back("-w");
		sdk_flags.push_back("-fno-exceptions");
		sdk_flags.push_back("-DVOLTAIRE_BUILD");
		sdk_flags.push_back("-DNDEBUG");
		sdk_flags.push_back("-DTHREADS_ENABLED");
		sdk_flags.push_back("-DTOOLS_ENABLED");
		sdk_flags.push_back("-DDEBUG_ENABLED");
#if defined(MACOS_ENABLED)
		sdk_flags.push_back("-DMACOS_ENABLED");
		sdk_flags.push_back("-DUNIX_ENABLED");
#elif defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-DWINDOWS_ENABLED");
#else
		sdk_flags.push_back("-DLINUXBSD_ENABLED");
		sdk_flags.push_back("-DUNIX_ENABLED");
#endif
#if defined(REAL_T_IS_DOUBLE)
		sdk_flags.push_back("-DREAL_T_IS_DOUBLE");
#endif
	}

	if (use_msvc_cl) {
		sdk_flags.push_back("/DVOLTAIRE_GAME_MODULE");
		sdk_flags.push_back("/I" + engine_root);
		sdk_flags.push_back("/I" + engine_root.path_join("platform/windows"));
	} else {
		sdk_flags.push_back("-g0");
#if !defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-fPIC");
#endif
#if defined(MACOS_ENABLED)
		if (!sdk_flags.has("-arch")) {
#if defined(__aarch64__) || defined(_M_ARM64)
			sdk_flags.push_back("-arch");
			sdk_flags.push_back("arm64");
#elif defined(__x86_64__) || defined(_M_X64)
			sdk_flags.push_back("-arch");
			sdk_flags.push_back("x86_64");
#endif
		}
#endif
		sdk_flags.push_back("-DVOLTAIRE_GAME_MODULE");
		sdk_flags.push_back("-I" + engine_root);
#if defined(LINUXBSD_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/linuxbsd"));
#elif defined(MACOS_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/macos"));
#elif defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/windows"));
#endif
	}

	uint64_t h = 14695981039346656037ULL;
	h = _fnv1a_mix_str(h, cxx_bin);
	for (int i = 0; i < sdk_flags.size(); i++) {
		h = _fnv1a_mix_str(h, sdk_flags[i]);
	}
	static const char* const k_sdk_headers[] = {
		"core/voltaire_c.h",
		"core/voltaire_game.hh",
		"core/typedefs.hh",
		"core/os/memory.hh",
		"core/os/os.hh",
		"core/io/file_access.hh",
		"core/io/ip.hh",
		"core/io/net_socket.hh",
		"core/math/vector2.hh",
		"core/string/ustring.hh",
		"servers/display/display_server.hh",
		"servers/rendering/rendering_server_types.hh",
		"servers/rendering/rendering_scene_cull.hh",
		"servers/rendering/rendering_materials_rd.hh",
		"servers/rendering/rendering_rd_storage.hh",
		"servers/rendering/rendering_forward_rd.hh",
		"servers/rendering/rendering_backends.hh",
		"servers/rendering/platform_os_drivers.hh",
		"scene/main/scene_tree.hh",
		"scene/main/scene_nodes_2d_3d.hh",
		"scene/main/scene_nodes_3d_gui.hh",
		"scene/main/scene_gui_controls.hh",
	};
	for (size_t i = 0; i < sizeof(k_sdk_headers) / sizeof(k_sdk_headers[0]); i++) {
		String hp = engine_root.path_join(k_sdk_headers[i]);
		uint64_t mt = _file_mtime_ns(hp);
		h = _fnv1a_mix_str(h, k_sdk_headers[i]);
		h = _fnv1a_mix_u64(h, mt);
	}
	String sdk_hash_hex = String::num_uint64(h, 16);

	String obj_dir = out_dir.path_join(".obj_" + sdk_hash_hex);
	DirAccess::make_dir_recursive_absolute(obj_dir);

	String sdk_src_hdr = engine_root.path_join("core/voltaire_game.hh");
	String cache_base = _voltaire_sdk_cache_base_dir(out_dir);
	String pch_dir = cache_base.path_join("voltaire_game_sdk_" + sdk_hash_hex);
	String pch_hdr = pch_dir.path_join("core/voltaire_game.hh");
	String pch_gch = pch_hdr + (is_clang ? ".pch" : ".gch");
	bool has_pch = any_cpp && !use_msvc_cl && FileAccess::exists(pch_gch);
	if (any_cpp && !use_msvc_cl && !has_pch && FileAccess::exists(sdk_src_hdr)) {
		DirAccess::make_dir_recursive_absolute(pch_dir.path_join("core"));
		String hdr_contents = FileAccess::get_file_as_string(sdk_src_hdr);
		{
			Ref<FileAccess> pfa = FileAccess::open(pch_hdr, FileAccess::WRITE);
			if (pfa.is_valid()) {
				pfa->store_string(hdr_contents);
				pfa->close();
			}
		}
		OS::print("Caching Voltaire Game SDK precompiled header (%s) ...\n",
			sdk_hash_hex.utf8().get_data());
		String tmp_gch = pch_gch + ".tmp_" + itos(OS::get_process_id());
		List<String> pch_args;
		pch_args.push_back("-x");
		pch_args.push_back("c++-header");
		for (int i = 0; i < sdk_flags.size(); i++) {
			pch_args.push_back(sdk_flags[i]);
		}
		pch_args.push_back(pch_hdr);
		pch_args.push_back("-o");
		pch_args.push_back(tmp_gch);
		String pipe_out;
		int rc = 0;
		Error err = OS::execute(cxx_bin, pch_args, &pipe_out, &rc, true);
		if (err == OK && rc == 0 && FileAccess::exists(tmp_gch)) {
#if defined(WINDOWS_ENABLED)
			std::remove(pch_gch.utf8().get_data());
#endif
			if (std::rename(tmp_gch.utf8().get_data(), pch_gch.utf8().get_data()) == 0) {
				has_pch = true;
			} else {
				std::remove(tmp_gch.utf8().get_data());
				has_pch = FileAccess::exists(pch_gch);
			}
		} else {
			std::remove(tmp_gch.utf8().get_data());
			if (!pipe_out.is_empty()) {
				OS::printerr("%s\n", pipe_out.utf8().get_data());
			}
		}
	}

	uint64_t pch_mtime = has_pch ? _file_mtime_ns(pch_gch) : 0;
	const char* obj_ext = use_msvc_cl ? ".obj" : ".o";

	Vector<String> obj_paths;
	Vector<int> dirty_indices;
	uint64_t max_obj_mtime = 0;
	String norm_clean = clean_dir.replace("\\", "/");
	for (int i = 0; i < sources.size(); i++) {
		const String& src = sources[i];
		String norm_src = src.replace("\\", "/");
		String rel = norm_src.begins_with(norm_clean + "/")
						 ? norm_src.substr(norm_clean.length() + 1)
						 : norm_src.get_file();
		String safe_name = rel.replace("/", "__").replace("\\", "__") + obj_ext;
		String obj_path = obj_dir.path_join(safe_name);
		String dep_path = obj_path + ".d";
		obj_paths.push_back(obj_path);

		bool up_to_date = false;
		uint64_t obj_mt = _file_mtime_ns(obj_path);
		if (obj_mt > 0) {
			uint64_t src_mt = _file_mtime_ns(src);
			if (obj_mt >= src_mt && (pch_mtime == 0 || obj_mt >= pch_mtime) &&
				(use_msvc_cl || _depfile_inputs_up_to_date(dep_path, obj_mt))) {
				up_to_date = true;
				if (obj_mt > max_obj_mtime) {
					max_obj_mtime = obj_mt;
				}
			}
		}
		if (!up_to_date) {
			dirty_indices.push_back(i);
		}
	}

	uint64_t out_so_mt = _file_mtime_ns(out_so);
	if (dirty_indices.is_empty() && out_so_mt > 0 && out_so_mt >= max_obj_mtime) {
		OS::print("Up to date: %s\n", out_so.utf8().get_data());
		return true;
	}

	OS::print("Building %s (%d/%d source file(s) changed) ...\n",
		out_so.utf8().get_data(), dirty_indices.size(), sources.size());

	const String cc_bin = derive_c_compiler(cxx_bin, use_msvc_cl);
	for (int d = 0; d < dirty_indices.size(); d++) {
		int idx = dirty_indices[d];
		const String& src = sources[idx];
		const String& obj_path = obj_paths[idx];
		String dep_path = obj_path + ".d";
		const bool is_c_src = src.to_lower().ends_with(".c");

		List<String> c_args;
		if (is_c_src) {
			build_c_compile_args(sdk_flags, use_msvc_cl, clean_dir, src, obj_path, dep_path, c_args);
		} else if (use_msvc_cl) {
			for (int i = 0; i < sdk_flags.size(); i++) {
				c_args.push_back(sdk_flags[i]);
			}
			c_args.push_back("/I" + clean_dir);
			c_args.push_back("/c");
			c_args.push_back(src);
			c_args.push_back("/Fo" + obj_path);
		} else {
			if (has_pch) {
				if (is_clang) {
					c_args.push_back("-include-pch");
					c_args.push_back(pch_gch);
				} else {
					c_args.push_back("-I" + pch_dir);
					c_args.push_back("-include");
					c_args.push_back("core/voltaire_game.hh");
				}
			}
			for (int i = 0; i < sdk_flags.size(); i++) {
				c_args.push_back(sdk_flags[i]);
			}
			c_args.push_back("-I" + clean_dir);
			c_args.push_back("-MMD");
			c_args.push_back("-MF");
			c_args.push_back(dep_path);
			c_args.push_back("-c");
			c_args.push_back(src);
			c_args.push_back("-o");
			c_args.push_back(obj_path);
		}

		String pipe_out;
		int rc = 0;
		Error err = OS::execute(is_c_src ? cc_bin : cxx_bin, c_args, &pipe_out, &rc, true);
		if (!pipe_out.strip_edges().is_empty()) {
			OS::printerr("%s\n", pipe_out.utf8().get_data());
		}
		if (err != OK || rc != 0) {
			std::remove(obj_path.utf8().get_data());
			return false;
		}
	}

	String tmp_so = out_so + ".tmp_" + itos(OS::get_process_id());
	List<String> link_args;
	if (use_msvc_cl) {
		link_args.push_back("/nologo");
		link_args.push_back("/LD");
		for (int i = 0; i < obj_paths.size(); i++) {
			link_args.push_back(obj_paths[i]);
		}
		String implib = OS::get_executable_path().get_base_dir().path_join("voltaire.lib");
		if (FileAccess::exists(implib)) {
			link_args.push_back(implib);
		}
		link_args.push_back("/Fe" + tmp_so);
	} else {
#if defined(MACOS_ENABLED)
		link_args.push_back("-dynamiclib");
		link_args.push_back("-Wl,-undefined,dynamic_lookup");
#if defined(__aarch64__) || defined(_M_ARM64)
		link_args.push_back("-arch");
		link_args.push_back("arm64");
#elif defined(__x86_64__) || defined(_M_X64)
		link_args.push_back("-arch");
		link_args.push_back("x86_64");
#endif
#elif defined(WINDOWS_ENABLED)
		link_args.push_back("-shared");
#else
		link_args.push_back("-shared");
		link_args.push_back("-fPIC");
#endif
		for (int i = 0; i < obj_paths.size(); i++) {
			link_args.push_back(obj_paths[i]);
		}
#if defined(WINDOWS_ENABLED)
		String mingw_implib =
			OS::get_executable_path().get_base_dir().path_join("libvoltaire.dll.a");
		if (FileAccess::exists(mingw_implib)) {
			link_args.push_back(mingw_implib);
		}
#endif
		link_args.push_back("-o");
		link_args.push_back(tmp_so);
	}

	String link_out;
	int link_rc = 0;
	Error link_err = OS::execute(any_cpp ? cxx_bin : cc_bin, link_args, &link_out, &link_rc, true);
	if (!link_out.strip_edges().is_empty()) {
		OS::printerr("%s\n", link_out.utf8().get_data());
	}
	if (link_err != OK || link_rc != 0 || !FileAccess::exists(tmp_so)) {
		std::remove(tmp_so.utf8().get_data());
		return false;
	}
#if defined(WINDOWS_ENABLED)
	std::remove(out_so.utf8().get_data());
#endif
	if (std::rename(tmp_so.utf8().get_data(), out_so.utf8().get_data()) != 0) {
		std::remove(tmp_so.utf8().get_data());
		OS::printerr("GameModule::build_project: Failed to move %s into place.\n",
			out_so.utf8().get_data());
		return false;
	}

	OS::print("Built %s\n", out_so.utf8().get_data());
	return true;
}
} // namespace GameModule


namespace GameModule
{
String derive_c_compiler(const String& p_cxx_bin, bool p_use_msvc_cl)
{
	String env_cc = OS::get_environment("VOLTAIRE_CC").strip_edges();
	if (!env_cc.is_empty()) {
		return env_cc;
	}
	if (p_use_msvc_cl) {
		return p_cxx_bin;
	}
	if (p_cxx_bin.ends_with("clang++")) {
		return p_cxx_bin.substr(0, p_cxx_bin.length() - 2);
	}
	if (p_cxx_bin.ends_with("g++")) {
		return p_cxx_bin.substr(0, p_cxx_bin.length() - 3) + "gcc";
	}
	if (p_cxx_bin.ends_with("c++")) {
		return p_cxx_bin.substr(0, p_cxx_bin.length() - 3) + "cc";
	}
	env_cc = OS::get_environment("CC").strip_edges();
	if (!env_cc.is_empty()) {
		return env_cc;
	}
#if defined(MACOS_ENABLED)
	return "clang";
#else
	return "gcc";
#endif
}

void build_c_compile_args(const Vector<String>& p_sdk_flags, bool p_use_msvc_cl,
	const String& p_clean_dir, const String& p_src, const String& p_obj_path,
	const String& p_dep_path, List<String>& r_args)
{
	if (p_use_msvc_cl) {
		for (int i = 0; i < p_sdk_flags.size(); i++) {
			const String& f = p_sdk_flags[i];
			if (f.begins_with("/std:c++") || f.begins_with("/EH") || f.begins_with("/GR")) {
				continue;
			}
			r_args.push_back(f);
		}
		r_args.push_back("/TC");
		r_args.push_back("/I" + p_clean_dir);
		r_args.push_back("/c");
		r_args.push_back(p_src);
		r_args.push_back("/Fo" + p_obj_path);
	} else {
		r_args.push_back("-std=gnu11");
		for (int i = 0; i < p_sdk_flags.size(); i++) {
			const String& f = p_sdk_flags[i];
			if (f.begins_with("-std=") || f == "-fno-rtti" || f == "-frtti" ||
				f == "-fno-exceptions" || f == "-fexceptions" ||
				f.begins_with("-Wsuggest-override") || f.begins_with("-Wno-suggest-override") ||
				f.begins_with("-Wnon-virtual-dtor") || f.begins_with("-Wno-non-virtual-dtor") ||
				f.begins_with("-Woverloaded-virtual") || f.begins_with("-Wno-overloaded-virtual")) {
				continue;
			}
			r_args.push_back(f);
		}
		r_args.push_back("-I" + p_clean_dir);
		r_args.push_back("-MMD");
		r_args.push_back("-MF");
		r_args.push_back(p_dep_path);
		r_args.push_back("-c");
		r_args.push_back(p_src);
		r_args.push_back("-o");
		r_args.push_back(p_obj_path);
	}
}

static bool _copy_file_atomic(const String& p_src, const String& p_dst)
{
	if (!FileAccess::exists(p_src)) {
		return false;
	}
	Error err = OK;
	Vector<uint8_t> bytes = FileAccess::get_file_as_bytes(p_src, &err);
	if (err != OK || bytes.is_empty()) {
		return false;
	}
	String tmp = p_dst + ".tmp_" + itos(OS::get_process_id());
	{
		Ref<FileAccess> fa = FileAccess::open(tmp, FileAccess::WRITE);
		if (fa.is_null()) {
			return false;
		}
		fa->store_buffer(bytes.ptr(), (uint64_t)bytes.size());
		fa->close();
	}
#if defined(WINDOWS_ENABLED)
	std::remove(p_dst.utf8().get_data());
#endif
	if (std::rename(tmp.utf8().get_data(), p_dst.utf8().get_data()) != 0) {
		std::remove(tmp.utf8().get_data());
		return false;
	}
	return true;
}

static String _resolve_user_tool_binary(const char* p_env_var, const char* p_bin_name, const char* p_home_rel)
{
	if (p_env_var && p_env_var[0] != '\0') {
		String ev = OS::get_environment(p_env_var).strip_edges();
		if (!ev.is_empty()) {
			return ev;
		}
	}
	String home = OS::get_environment("HOME").strip_edges();
	if (home.is_empty()) {
		home = OS::get_environment("USERPROFILE").strip_edges();
	}
	if (!home.is_empty() && p_home_rel && p_home_rel[0] != '\0') {
		String cand = home.path_join(p_home_rel);
#if defined(WINDOWS_ENABLED)
		if (!cand.to_lower().ends_with(".exe") && FileAccess::exists(cand + ".exe")) {
			return cand + ".exe";
		}
#endif
		if (FileAccess::exists(cand)) {
			return cand;
		}
	}
	return String::utf8(p_bin_name);
}

bool try_build_foreign_c_abi_project(
	const String& p_clean_dir, const String& p_engine_root, const String& p_out_so, bool& r_attempted)
{
	r_attempted = false;
	DirAccess::make_dir_recursive_absolute(p_out_so.get_base_dir());

	// 1. Odin (*.odin in root)
	bool has_odin = false;
	if (Ref<DirAccess> da = DirAccess::open(p_clean_dir)) {
		da->list_dir_begin();
		String it = da->get_next();
		while (!it.is_empty()) {
			if (!da->current_is_dir() && it.to_lower().ends_with(".odin")) {
				has_odin = true;
				break;
			}
			it = da->get_next();
		}
		da->list_dir_end();
	}
	if (has_odin) {
		r_attempted = true;
		String odin_bin = _resolve_user_tool_binary("ODIN", "odin", ".local/bin/odin");
		OS::print("Building Odin C-ABI module -> %s ...\n", p_out_so.utf8().get_data());
		List<String> args;
		args.push_back("build");
		args.push_back(p_clean_dir);
		args.push_back("-build-mode:dll");
		args.push_back("-out:" + p_out_so);
		String out;
		int rc = 0;
		Error err = OS::execute(odin_bin, args, &out, &rc, true);
		if (!out.strip_edges().is_empty()) {
			OS::printerr("%s\n", out.utf8().get_data());
		}
		return err == OK && rc == 0 && FileAccess::exists(p_out_so);
	}

	// 2. Zig (game.zig / src/game.zig / src/root.zig)
	const char* zig_cands[] = { "game.zig", "src/game.zig", "src/root.zig" };
	for (size_t i = 0; i < sizeof(zig_cands) / sizeof(zig_cands[0]); i++) {
		String zpath = p_clean_dir.path_join(zig_cands[i]);
		if (FileAccess::exists(zpath)) {
			r_attempted = true;
			String zig_bin = _resolve_user_tool_binary("ZIG", "zig", ".local/bin/zig");
			OS::print("Building Zig C-ABI module (%s) -> %s ...\n",
				zig_cands[i], p_out_so.utf8().get_data());
			List<String> args;
			args.push_back("build-lib");
			args.push_back(zpath);
			args.push_back("-dynamic");
			args.push_back("-O");
			args.push_back("ReleaseFast");
			args.push_back("-lc");
			args.push_back("-I" + p_engine_root);
			args.push_back("-femit-bin=" + p_out_so);
			String out;
			int rc = 0;
			Error err = OS::execute(zig_bin, args, &out, &rc, true);
			if (!out.strip_edges().is_empty()) {
				OS::printerr("%s\n", out.utf8().get_data());
			}
			return err == OK && rc == 0 && FileAccess::exists(p_out_so);
		}
	}

	// 3. Rust (Cargo.toml or standalone game.rs / src/lib.rs)
	String cargo_toml = p_clean_dir.path_join("Cargo.toml");
	if (FileAccess::exists(cargo_toml)) {
		r_attempted = true;
		String cargo_bin = _resolve_user_tool_binary("CARGO", "cargo", ".cargo/bin/cargo");
		String target_dir = p_clean_dir.path_join("bin/.cargo_target");
		OS::print("Building Rust cdylib C-ABI module -> %s ...\n", p_out_so.utf8().get_data());
		String out;
		int rc = 0;
		Error err = FAILED;
		for (int attempt = 0; attempt < 2; attempt++) {
			List<String> args;
			args.push_back("build");
			args.push_back("--release");
			if (attempt == 0) {
				args.push_back("--offline");
			}
			args.push_back("--target-dir");
			args.push_back(target_dir);
			args.push_back("--manifest-path");
			args.push_back(cargo_toml);
			out = String();
			rc = 0;
			err = OS::execute(cargo_bin, args, &out, &rc, true);
			if (err == OK && rc == 0) {
				break;
			}
		}
		if (!out.strip_edges().is_empty() && (err != OK || rc != 0)) {
			OS::printerr("%s\n", out.utf8().get_data());
		}
		if (err == OK && rc == 0) {
			String rel_dir = target_dir.path_join("release");
			String ext = p_out_so.get_extension().to_lower();
			if (Ref<DirAccess> da = DirAccess::open(rel_dir)) {
				da->list_dir_begin();
				String it = da->get_next();
				while (!it.is_empty()) {
					if (!da->current_is_dir() && it.get_extension().to_lower() == ext) {
						da->list_dir_end();
						return _copy_file_atomic(rel_dir.path_join(it), p_out_so);
					}
					it = da->get_next();
				}
				da->list_dir_end();
			}
		}
		return false;
	}
	const char* rs_cands[] = { "game.rs", "src/game.rs", "src/lib.rs" };
	for (size_t i = 0; i < sizeof(rs_cands) / sizeof(rs_cands[0]); i++) {
		String rpath = p_clean_dir.path_join(rs_cands[i]);
		if (FileAccess::exists(rpath)) {
			r_attempted = true;
			String rustc_bin = _resolve_user_tool_binary("RUSTC", "rustc", ".cargo/bin/rustc");
			OS::print("Building Rust C-ABI module (%s) -> %s ...\n",
				rs_cands[i], p_out_so.utf8().get_data());
			List<String> args;
			args.push_back("--edition");
			args.push_back("2021");
			args.push_back("--crate-type");
			args.push_back("cdylib");
			args.push_back("-C");
			args.push_back("opt-level=2");
			args.push_back(rpath);
			args.push_back("-o");
			args.push_back(p_out_so);
			String out;
			int rc = 0;
			Error err = OS::execute(rustc_bin, args, &out, &rc, true);
			if (!out.strip_edges().is_empty()) {
				OS::printerr("%s\n", out.utf8().get_data());
			}
			return err == OK && rc == 0 && FileAccess::exists(p_out_so);
		}
	}

	// 4. Nim (game.nim / src/game.nim)
	const char* nim_cands[] = { "game.nim", "src/game.nim" };
	for (size_t i = 0; i < sizeof(nim_cands) / sizeof(nim_cands[0]); i++) {
		String npath = p_clean_dir.path_join(nim_cands[i]);
		if (FileAccess::exists(npath)) {
			r_attempted = true;
			OS::print("Building Nim C-ABI module (%s) -> %s ...\n",
				nim_cands[i], p_out_so.utf8().get_data());
			List<String> args;
			args.push_back("c");
			args.push_back("--app:lib");
			args.push_back("--passC:-I" + p_engine_root);
			args.push_back("-o:" + p_out_so);
			args.push_back(npath);
			String out;
			int rc = 0;
			Error err = OS::execute("nim", args, &out, &rc, true);
			if (!out.strip_edges().is_empty()) {
				OS::printerr("%s\n", out.utf8().get_data());
			}
			return err == OK && rc == 0 && FileAccess::exists(p_out_so);
		}
	}

	// 5. C3 (game.c3 / src/game.c3)
	const char* c3_cands[] = { "game.c3", "src/game.c3" };
	for (size_t i = 0; i < sizeof(c3_cands) / sizeof(c3_cands[0]); i++) {
		String cpath = p_clean_dir.path_join(c3_cands[i]);
		if (FileAccess::exists(cpath)) {
			r_attempted = true;
			OS::print("Building C3 C-ABI module (%s) -> %s ...\n",
				c3_cands[i], p_out_so.utf8().get_data());
			String out_stem = p_out_so.get_basename();
			List<String> args;
			args.push_back("dynamic-lib");
			args.push_back(cpath);
			args.push_back("-o");
			args.push_back(out_stem);
			String out;
			int rc = 0;
			Error err = OS::execute("c3c", args, &out, &rc, true);
			if (!out.strip_edges().is_empty()) {
				OS::printerr("%s\n", out.utf8().get_data());
			}
			return err == OK && rc == 0 && FileAccess::exists(p_out_so);
		}
	}

	return false;
}
} // namespace GameModule

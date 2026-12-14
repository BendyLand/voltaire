/**************************************************************************/
/*  scene_gui_text_editors.cc                                             */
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

#include "core/version_generated.gen.h"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// RichTextLabel
// ---------------------------------------------------------------------------

Rect2i _merge_or_copy_rect(const Rect2i& p_a, const Rect2i& p_b)
{
	if (!p_a.has_area()) {
		return p_b;
	}
	else {
		return p_a.merge(p_b);
	}
}

void RichTextLabel::Item::_clear_children()
{ // Only ever called on main or a paragraph (Line).
	while (subitems.size()) {
		Item* subitem = subitems.front()->get();
		memdelete(subitem);
		subitems.pop_front();
	}
}

RichTextLabel::Item::Item(ItemType p_type) : type(p_type)
{
	switch (p_type) {
	case ITEM_FRAME: {
		frame = memnew(FrameData);
	} break;
	case ITEM_IMAGE: {
		image = memnew(ImageData({{Ref<Texture2D>(), String()}, {{INLINE_ALIGNMENT_CENTER, false}, {IMAGE_UNIT_PIXEL, IMAGE_UNIT_PIXEL}}}, {{Rect2(), {Size2(), Size2()}}, {Color(), String()}}));
	} break;
	case ITEM_TABLE: {
		table = memnew(TableData({{}, {{}, {}}}, {String(), {{-1, 0, 0, 0}, INLINE_ALIGNMENT_TOP}}));
	} break;
	case ITEM_SHAKE:
	case ITEM_WAVE:
	case ITEM_TORNADO:
	case ITEM_RAINBOW:
	case ITEM_PULSE:
	case ITEM_CUSTOMFX: {
		fx = memnew(FXData(make_fx_data()));
	} break;
	case ITEM_FONT_SIZE: {
		font_size = 16;
	} break;
	case ITEM_LIST: {
		text = U"•";
	} break;
	default:
		break;
	}
}

RichTextLabel::Item::~Item()
{
	_clear_children();
	if (rid.is_valid()) {
		items.free(rid);
	}
	switch (type) {
	case ITEM_FRAME: {
		if (frame) {
			memdelete(frame);
		}
	} break;
	case ITEM_IMAGE: {
		if (image) {
			memdelete(image);
		}
	} break;
	case ITEM_TABLE: {
		if (table) {
			memdelete(table);
		}
	} break;
	case ITEM_SHAKE:
	case ITEM_WAVE:
	case ITEM_TORNADO:
	case ITEM_RAINBOW:
	case ITEM_PULSE:
	case ITEM_CUSTOMFX: {
		if (fx) {
			memdelete(fx);
		}
	} break;
	default:
		break;
	}
}

RichTextLabel::Line::~Line()
{
	if (accessibility_line_element.is_valid()) {
		AccessibilityServer::free_element(accessibility_line_element);
		accessibility_line_element = RID();
		accessibility_text_element = RID();
	}
}

RichTextLabel::Item* RichTextLabel::_get_next_item(Item* p_item, bool p_free) const
{
	if (!p_item) {
		return nullptr;
	}
	if (p_free) {
		if (p_item->subitems.size()) {
			return p_item->subitems.front()->get();
		}
		else if (!p_item->parent) {
			return nullptr;
		}
		else if (p_item->E->next()) {
			return p_item->E->next()->get();
		}
		else {
			// Go up until something with a next is found.
			while (p_item->parent && !p_item->E->next()) {
				p_item = p_item->parent;
			}

			if (p_item->parent) {
				return p_item->E->next()->get();
			}
			else {
				return nullptr;
			}
		}

	}
	else {
		if (p_item->subitems.size() && p_item->type != ITEM_TABLE) {
			return p_item->subitems.front()->get();
		}
		else if (p_item->type == ITEM_FRAME) {
			return nullptr;
		}
		else if (p_item->E->next()) {
			return p_item->E->next()->get();
		}
		else {
			// Go up until something with a next is found.
			while (p_item->parent && p_item->type != ITEM_FRAME && !p_item->E->next()) {
				p_item = p_item->parent;
			}

			if (p_item->type != ITEM_FRAME) {
				return p_item->E->next()->get();
			}
			else {
				return nullptr;
			}
		}
	}
}

RichTextLabel::Item* RichTextLabel::_get_prev_item(Item* p_item, bool p_free) const
{
	if (!p_item) {
		return nullptr;
	}
	if (p_free) {
		if (!p_item->parent) {
			return nullptr;
		}
		else if (p_item->E->prev()) {
			p_item = p_item->E->prev()->get();
			while (p_item->subitems.size()) {
				p_item = p_item->subitems.back()->get();
			}
			return p_item;
		}
		else {
			if (p_item->parent) {
				return p_item->parent;
			}
			else {
				return nullptr;
			}
		}

	}
	else {
		if (p_item->type == ITEM_FRAME) {
			return nullptr;
		}
		else if (p_item->E->prev()) {
			p_item = p_item->E->prev()->get();
			while (p_item->subitems.size() && p_item->type != ITEM_TABLE) {
				p_item = p_item->subitems.back()->get();
			}
			return p_item;
		}
		else {
			if (p_item->parent && p_item->type != ITEM_FRAME) {
				return p_item->parent;
			}
			else {
				return nullptr;
			}
		}
	}
}

Rect2 RichTextLabel::_get_text_rect()
{
	return Rect2(tc_normal_style->get_offset(),
		get_size() - tc_normal_style->get_minimum_size());
}

int RichTextLabel::_get_wrap_width(const Rect2& p_text_rect) const
{
	int wrap_width = p_text_rect.get_size().width;
	float combined_maximum_width = get_combined_maximum_size().x;
	if (autowrap_mode != TextServer::AUTOWRAP_OFF && combined_maximum_width > 0.0) {
		int maximum_width =
			int(combined_maximum_width - tc_normal_style->get_minimum_size().width);
		if (maximum_width <= 0) {
			maximum_width = 1;
		}
		wrap_width = MIN(wrap_width, maximum_width);
		wrap_width = MAX(wrap_width, 1);
	}
	return wrap_width;
}

RichTextLabel::Item* RichTextLabel::_get_item_at_pos(
	RichTextLabel::Item* p_item_from, RichTextLabel::Item* p_item_to, int p_position)
{
	int offset = 0;
	for (Item* it = p_item_from; it && it != p_item_to; it = _get_next_item(it)) {
		switch (it->type) {
		case ITEM_TEXT: {
			offset += it->text.length();
			if (offset > p_position) {
				return it;
			}
		} break;
		case ITEM_NEWLINE: {
			offset += 1;
			if (offset == p_position) {
				return it;
			}
		} break;
		case ITEM_IMAGE: {
			offset += 1;
			if (offset > p_position) {
				return it;
			}
		} break;
		case ITEM_TABLE: {
			offset += it->table->second.second.first[3];
		} break;
		default:
			break;
		}
	}
	return p_item_from;
}

String RichTextLabel::_roman(int p_num, bool p_capitalize) const
{
	if (p_num > 3999) {
		return "ERR";
	};
	String s;
	if (p_capitalize) {
		const String roman_M[] = {"", "M", "MM", "MMM"};
		const String roman_C[] = {"", "C", "CC", "CCC", "CD", "D", "DC", "DCC", "DCCC", "CM"};
		const String roman_X[] = {"", "X", "XX", "XXX", "XL", "L", "LX", "LXX", "LXXX", "XC"};
		const String roman_I[] = {"", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX"};
		s = roman_M[p_num / 1000] + roman_C[(p_num % 1000) / 100] + roman_X[(p_num % 100) / 10] +
			roman_I[p_num % 10];
	}
	else {
		const String roman_M[] = {"", "m", "mm", "mmm"};
		const String roman_C[] = {"", "c", "cc", "ccc", "cd", "d", "dc", "dcc", "dccc", "cm"};
		const String roman_X[] = {"", "x", "xx", "xxx", "xl", "l", "lx", "lxx", "lxxx", "xc"};
		const String roman_I[] = {"", "i", "ii", "iii", "iv", "v", "vi", "vii", "viii", "ix"};
		s = roman_M[p_num / 1000] + roman_C[(p_num % 1000) / 100] + roman_X[(p_num % 100) / 10] +
			roman_I[p_num % 10];
	}
	return s;
}

String RichTextLabel::_letters(int p_num, bool p_capitalize) const
{
	uint64_t n = p_num;

	int chars = 0;
	do {
		n = (n - 1) / 26;
		chars++;
	} while (n);

	String s;
	s.resize_uninitialized(chars + 1);
	char32_t* c = s.ptrw();
	c[chars] = 0;
	n = p_num;
	do {
		const char a = (p_capitalize ? 'A' : 'a');
		n = n - 1;
		c[--chars] = a + n % 26;
		n /= 26;
	} while (n);

	return s;
}

String RichTextLabel::_get_prefix(
	Item* p_item, const Vector<int>& p_list_index, const Vector<Item*>& p_list_items)
{
	String prefix;
	int segments = 0;
	for (int i = 0; i < p_list_index.size(); i++) {
		String segment;
		if (p_list_items[i]->list_type == LIST_DOTS) {
			if (segments == 0) {
				prefix = p_list_items[i]->text;
			}
			break;
		}
		prefix = "." + prefix;
		if (p_list_items[i]->list_type == LIST_NUMBERS) {
			segment = itos(p_list_index[i]);
			if (is_localizing_numeral_system()) {
				segment = TranslationServer::format_number(
					segment, _find_language(p_item));
			}
			segments++;
		}
		else if (p_list_items[i]->list_type == LIST_LETTERS) {
			segment = _letters(p_list_index[i], p_list_items[i]->capitalize);
			segments++;
		}
		else if (p_list_items[i]->list_type == LIST_ROMAN) {
			segment = _roman(p_list_index[i], p_list_items[i]->capitalize);
			segments++;
		}
		prefix = segment + prefix;
	}
	return prefix + " ";
}

int RichTextLabel::_get_line_max_width(Item* p_frame, int p_line) const
{
	ERR_FAIL_NULL_V(p_frame, 0);
	FrameData& fr = *p_frame->frame;
	ERR_FAIL_INDEX_V(p_line, (int)fr.lines.size(), 0);

	Line& l = fr.lines[p_line];
	MutexLock lock(l.text_buf->get_mutex());

	int max_width = Math::ceil(l.text_buf->get_non_wrapped_size().x);

	Item* it_to =
		(p_line + 1 < (int)fr.lines.size()) ? fr.lines[p_line + 1].from : nullptr;
	for (Item* it = l.from; it && it != it_to; it = _get_next_item(it)) {
		if (it->type != ITEM_TABLE) {
			continue;
		}

		TableData& table = *it->table;

		// Subtract the table's width recorded in text_buf.
		max_width -= table.second.second.first[1];

		// Recalculate the maximum width of the table.
		const int col_count = table.first.first.size();
		max_width += tc_table_h_separation * col_count;

		// The columns in the nested table have already been calculated in _shape_line().
		for (TableColumn& C : table.first.first) {
			max_width += C.second[2];
		}
	}

	max_width += Math::ceil(fr.padding.position.x + fr.padding.size.x + l.indent);

	return max_width;
}

Size2 RichTextLabel::_get_item_image_final_size(
	Item* p_img, float p_orig_width, float p_base_font_size)
{
	ImageData& img = *p_img->image;
	Size2 new_size(img.second.first.second.second);
	Item* font_size_it = _find_font_size(p_img);

	if (img.first.second.second.first == IMAGE_UNIT_PERCENT) {
		new_size.width = p_orig_width * img.second.first.second.second.width / 100.f;
	}
	else if (img.first.second.second.first == IMAGE_UNIT_EM) {
		new_size.width =
			(font_size_it ? font_size_it->font_size : p_base_font_size) * img.second.first.second.second.width;
	}

	if (img.first.second.second.second == IMAGE_UNIT_PERCENT) {
		new_size.height = p_orig_width * img.second.first.second.second.height / 100.f;
	}
	else if (img.first.second.second.second == IMAGE_UNIT_EM) {
		new_size.height =
			(font_size_it ? font_size_it->font_size : p_base_font_size) * img.second.first.second.second.height;
	}
	return new_size;
}

void RichTextLabel::_update_table_column_width(Item* p_table, int p_available_width)
{
	TableData& tbl = *p_table->table;
	const int col_count = tbl.first.first.size();

	LocalVector<bool> columns_will_stretch;
	columns_will_stretch.resize(col_count);

	int total_ratio = 0; // The total ratio of the columns that will stretch.
	tbl.second.second.first[1] = 0;
	float remaining_width = 0; // The available width of the columns that will stretch.

	for (int i = 0; i < col_count; i++) {
		TableColumn& C = tbl.first.first[i];
		tbl.second.second.first[1] += C.second[1];
		C.second[3] = C.second[1];
		if (C.second[2] > C.second[1]) {
			C.first.second.first = true; // Like a hack.
		}
		columns_will_stretch[i] = C.first.second.first;
		if (columns_will_stretch[i]) {
			remaining_width += C.second[1];
			total_ratio += C.second[0];
		}
	}

	int diff = p_available_width - tbl.second.second.first[1];
	if (diff < 0) {
		diff = 0; // Avoid negative stretch space.
	}
	remaining_width += diff;

	// Resize to max_width if needed and distribute the remaining space.
	bool table_need_fit = true;
	while (table_need_fit) {
		table_need_fit = false;
		float error = 0.0; // Keep track of accumulated error in pixels.

		for (int i = 0; i < col_count; i++) {
			if (!columns_will_stretch[i]) {
				continue;
			}
			TableColumn& C = tbl.first.first[i];

			float final_pixel_size = remaining_width * C.second[0] / total_ratio;
			error += Math::fract(final_pixel_size);

			if (C.first.second.second && final_pixel_size > C.second[2]) {
				columns_will_stretch[i] = false;
				total_ratio -= C.second[0];
				table_need_fit = true;
				remaining_width -= C.second[2];
				C.second[3] = C.second[2];
				break;
			}

			if (final_pixel_size < C.second[1]) {
				// If available stretching area is too small for widget,
				// then remove it from stretching area.
				columns_will_stretch[i] = false;
				total_ratio -= C.second[0];
				table_need_fit = true;
				remaining_width -= C.second[1];
				C.second[3] = C.second[1];
				break;
			}

			C.second[3] = final_pixel_size;
			// Dump accumulated error if one pixel or more.
			if (error >= 1) {
				C.second[3] += 1;
				error -= 1;
			}
		}
	}

	// Recalculate total width.
	tbl.second.second.first[1] = tc_table_h_separation * col_count;
	for (TableColumn& C : tbl.first.first) {
		tbl.second.second.first[1] += C.second[3];
	}
}

void RichTextLabel::_update_table_size(Item* p_table)
{
	TableData& tbl = *p_table->table;
	const int col_count = tbl.first.first.size();

	// Update line width and get total height.
	int idx = 0;
	tbl.second.second.first[2] = 0;
	tbl.first.second.first.clear();
	tbl.first.second.second.clear();

	Vector2 offset =
		Vector2(tc_table_h_separation * 0.5, tc_table_v_separation * 0.5).floor();
	float row_height = 0.0;
	const List<Item*>::Element* prev = p_table->subitems.front();

	for (const List<Item*>::Element* E = prev; E; E = E->next()) {
		ERR_CONTINUE(E->get()->type != ITEM_FRAME); // Children should all be frames.
		FrameData& frame = *E->get()->frame;

		int column = idx % col_count;
		const real_t frame_padding_space = frame.padding.position.x + frame.padding.size.x;

		offset += frame.padding.position;
		float yofs = 0.0;
		float prev_h = 0.0;
		float row_baseline = 0.0;
		for (int i = 0; i < (int)frame.lines.size(); i++) {
			Line& line = frame.lines[i];
			MutexLock sub_lock(line.text_buf->get_mutex());
			line.text_buf->set_width(
				tbl.first.first[column].second[3] - Math::ceil(frame_padding_space + line.indent));
			line.offset.y = prev_h;

			float h = line.text_buf->get_size().y +
					  (line.text_buf->get_line_count() - 1) * tc_line_separation;
			if (i > 0) {
				h += tc_paragraph_separation + tc_line_separation;
			}
			if (frame.min_size_over.y > 0) {
				h = MAX(h, frame.min_size_over.y);
			}
			if (frame.max_size_over.y > 0) {
				h = MIN(h, frame.max_size_over.y);
			}
			yofs += h;
			prev_h = line.offset.y + line.text_buf->get_size().y +
					 line.text_buf->get_line_count() * tc_line_separation +
					 tc_paragraph_separation;

			line.offset += offset;
			row_baseline = MAX(
				row_baseline, line.text_buf->get_line_ascent(line.text_buf->get_line_count() - 1));
		}

		offset -= frame.padding.position;
		offset.x += tbl.first.first[column].second[3] + tc_table_h_separation;

		row_height = MAX(yofs + frame.padding.position.y + frame.padding.size.y, row_height);
		// Add row height after last column of the row or last cell of the table.
		if (column == col_count - 1 || E->next() == nullptr) {
			offset.x = Math::floor(tc_table_h_separation * 0.5);
			row_height += tc_table_v_separation;
			tbl.first.second.first.push_back(row_height);
			tbl.first.second.second.push_back(tbl.second.second.first[2] + row_baseline +
										Math::floor(tc_table_v_separation * 0.5));
			tbl.second.second.first[2] += row_height;
			offset.y += row_height;
			row_height = 0.0;
			prev = E->next();
		}
		idx++;
	}
}

void RichTextLabel::_find_click(Item* p_frame, const Point2i& p_click,
	Item** r_click_frame, int* r_click_line, Item** r_click_item, int* r_click_char,
	bool* r_outside, bool p_meta)
{
	if (r_click_item) {
		*r_click_item = nullptr;
	}
	if (r_click_char != nullptr) {
		*r_click_char = 0;
	}
	if (r_outside != nullptr) {
		*r_outside = true;
	}

	Size2 size = get_size();
	Rect2 text_rect = _get_text_rect();

	int vofs = vscroll->get_value();

	// Search for the first line.
	FrameData& main_fr = *main->frame;
	int to_line = main_fr.first_invalid_line.load();
	int from_line = _find_first_line(0, to_line, vofs);

	int total_height = INT32_MAX;
	if (to_line && vertical_alignment != VERTICAL_ALIGNMENT_TOP) {
		MutexLock lock(main_fr.lines[to_line - 1].text_buf->get_mutex());
		if (tc_line_separation < 0) {
			// Do not apply to the last line to avoid cutting text.
			total_height = main_fr.lines[to_line - 1].offset.y +
						   main_fr.lines[to_line - 1].text_buf->get_size().y +
						   (main_fr.lines[to_line - 1].text_buf->get_line_count() - 1) *
							   tc_line_separation;
		}
		else {
			total_height =
				main_fr.lines[to_line - 1].offset.y +
				main_fr.lines[to_line - 1].text_buf->get_size().y +
				main_fr.lines[to_line - 1].text_buf->get_line_count() * tc_line_separation +
				tc_paragraph_separation;
		}
	}
	float vbegin = 0, vsep = 0;
	if (text_rect.size.y > total_height) {
		switch (vertical_alignment) {
		case VERTICAL_ALIGNMENT_TOP: {
		} break;
		case VERTICAL_ALIGNMENT_CENTER: {
			vbegin = (text_rect.size.y - total_height) / 2;
		} break;
		case VERTICAL_ALIGNMENT_BOTTOM: {
			vbegin = text_rect.size.y - total_height;
		} break;
		case VERTICAL_ALIGNMENT_FILL: {
			int lines = 0;
			for (int l = from_line; l < to_line; l++) {
				MutexLock lock(main_fr.lines[l].text_buf->get_mutex());
				lines += main_fr.lines[l].text_buf->get_line_count();
			}
			if (lines > 1) {
				vsep = (text_rect.size.y - total_height) / (lines - 1);
			}
		} break;
		}
	}

	Point2 ofs =
		text_rect.get_position() + Vector2(0, vbegin + main_fr.lines[from_line].offset.y - vofs);
	while (ofs.y < size.height && from_line < to_line) {
		MutexLock lock(main_fr.lines[from_line].text_buf->get_mutex());
		_find_click_in_line(p_frame, from_line, ofs, text_rect.size.x, vsep, p_click, r_click_frame,
			r_click_line, r_click_item, r_click_char, false, p_meta);
		ofs.y += main_fr.lines[from_line].text_buf->get_size().y +
				 main_fr.lines[from_line].text_buf->get_line_count() *
					 (tc_line_separation + vsep) +
				 (tc_paragraph_separation);
		if (((r_click_item != nullptr) && ((*r_click_item) != nullptr)) ||
			((r_click_frame != nullptr) && ((*r_click_frame) != nullptr))) {
			if (r_outside != nullptr) {
				*r_outside = false;
			}
			return;
		}
		from_line++;
	}
}

void RichTextLabel::_update_fx(RichTextLabel::Item* p_frame, double p_delta_time)
{
	Item* it = p_frame;
	while (it) {
		if (!it->is_fx()) {
			it = _get_next_item(it, true);
			continue;
		}

		FXData& ifx = *it->fx;
		tuple_get<0>(ifx) += p_delta_time;

		if (it->type == ITEM_SHAKE) {
			bool cycle = (tuple_get<0>(ifx) > (1.0f / tuple_get<3>(ifx)));
			if (cycle) {
				tuple_get<0>(ifx) -= (1.0f / tuple_get<3>(ifx));
				_fx_reroll_random(ifx);
			}
		}

		it = _get_next_item(it, true);
	}
}

int RichTextLabel::_find_first_line(int p_from, int p_to, int p_vofs) const
{
	FrameData& main_fr = *main->frame;
	int l = p_from;
	int r = p_to;
	while (l < r) {
		int m = Math::floor(double(l + r) / 2.0);
		MutexLock lock(main_fr.lines[m].text_buf->get_mutex());
		int ofs = _calculate_line_vertical_offset(main_fr.lines[m]);
		if (ofs < p_vofs) {
			l = m + 1;
		}
		else {
			r = m;
		}
	}
	return MIN(l, (int)main_fr.lines.size() - 1);
}

_FORCE_INLINE_ float RichTextLabel::_calculate_line_vertical_offset(
	const RichTextLabel::Line& line) const
{
	return line.get_height(tc_line_separation, tc_paragraph_separation);
}

void RichTextLabel::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_base_scale = get_theme_default_base_scale();
	use_selected_font_color = tc_font_selected_color != Color(0, 0, 0, 0);
}

PackedStringArray RichTextLabel::get_accessibility_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_accessibility_configuration_warnings();

	Item* it = main;
	while (it) {
		if (it->type == ITEM_IMAGE) {
			if (it->image && it->image->first.first.second.strip_edges().is_empty()) {
				warnings.push_back(RTR("Image alternative text must not be empty."));
			}
		}
		it = _get_next_item(it, true);
	}

	return warnings;
}

void RichTextLabel::_invalidate_accessibility()
{
	if (accessibility_scroll_element.is_null()) {
		return;
	}

	Item* it = main;
	while (it) {
		if (it->type == ITEM_FRAME) {
			FrameData& fr = *it->frame;
			for (size_t i = 0; i < fr.lines.size(); i++) {
				if (fr.lines[i].accessibility_line_element.is_valid()) {
					AccessibilityServer::free_element(
						fr.lines[i].accessibility_line_element);
				}
				fr.lines[i].accessibility_line_element = RID();
				fr.lines[i].accessibility_text_element = RID();
			}
		}
		it->accessibility_item_element = RID();
		it = _get_next_item(it, true);
	}
}

RID RichTextLabel::get_focused_accessibility_element() const
{
	if (keyboard_focus_frame && keyboard_focus_item) {
		if (keyboard_focus_on_text) {
			return keyboard_focus_frame->frame->lines[keyboard_focus_line]
				.accessibility_text_element;
		}
		else {
			if (keyboard_focus_item->accessibility_item_element.is_valid()) {
				return keyboard_focus_item->accessibility_item_element;
			}
		}
	}
	else {
		if (!main->frame->lines.is_empty()) {
			return main->frame->lines[0].accessibility_text_element;
		}
	}
	return get_accessibility_element();
}

void RichTextLabel::_prepare_scroll_anchor()
{
	scroll_w = vscroll->get_bound_minimum_size().width;
	vscroll->set_anchor_and_offset(SIDE_LEFT, ANCHOR_END, -scroll_w);
}

void RichTextLabel::_find_frame(Item* p_item, Item** r_frame, int* r_line)
{
	if (r_frame != nullptr) {
		*r_frame = nullptr;
	}
	if (r_line != nullptr) {
		*r_line = 0;
	}

	Item* item = p_item;

	while (item) {
		if (item->parent != nullptr && item->parent->type == ITEM_FRAME) {
			if (r_frame != nullptr) {
				*r_frame = item->parent;
			}
			if (r_line != nullptr) {
				*r_line = item->line;
			}
			return;
		}

		item = item->parent;
	}
}

RichTextLabel::Item* RichTextLabel::_find_indentable(Item* p_item)
{
	Item* indentable = p_item;

	while (indentable) {
		if (indentable->type == ITEM_INDENT || indentable->type == ITEM_LIST) {
			return indentable;
		}
		indentable = indentable->parent;
	}

	return indentable;
}

RichTextLabel::Item* RichTextLabel::_find_font(Item* p_item)
{
	Item* fontitem = p_item;

	while (fontitem) {
		if (fontitem->type == ITEM_FONT) {
			switch (fontitem->def_font) {
			case RTL_NORMAL_FONT: {
				if (fontitem->variation) {
					if (fontitem->font.is_valid() && fontitem->font->get_kind() == Font::KIND_VARIATION) {
						fontitem->font->set_base_font(tc_normal_font);
					}
				}
				else {
					fontitem->font = tc_normal_font;
				}
				if (fontitem->def_size) {
					fontitem->font_size = tc_normal_font_size;
				}
			} break;
			case RTL_BOLD_FONT: {
				if (fontitem->variation) {
					if (fontitem->font.is_valid() && fontitem->font->get_kind() == Font::KIND_VARIATION) {
						fontitem->font->set_base_font(tc_bold_font);
					}
				}
				else {
					fontitem->font = tc_bold_font;
				}
				if (fontitem->def_size) {
					fontitem->font_size = tc_bold_font_size;
				}
			} break;
			case RTL_ITALICS_FONT: {
				if (fontitem->variation) {
					if (fontitem->font.is_valid() && fontitem->font->get_kind() == Font::KIND_VARIATION) {
						fontitem->font->set_base_font(tc_italics_font);
					}
				}
				else {
					fontitem->font = tc_italics_font;
				}
				if (fontitem->def_size) {
					fontitem->font_size = tc_italics_font_size;
				}
			} break;
			case RTL_BOLD_ITALICS_FONT: {
				if (fontitem->variation) {
					if (fontitem->font.is_valid() && fontitem->font->get_kind() == Font::KIND_VARIATION) {
						fontitem->font->set_base_font(tc_bold_italics_font);
					}
				}
				else {
					fontitem->font = tc_bold_italics_font;
				}
				if (fontitem->def_size) {
					fontitem->font_size = tc_bold_italics_font_size;
				}
			} break;
			case RTL_MONO_FONT: {
				if (fontitem->variation) {
					if (fontitem->font.is_valid() && fontitem->font->get_kind() == Font::KIND_VARIATION) {
						fontitem->font->set_base_font(tc_mono_font);
					}
				}
				else {
					fontitem->font = tc_mono_font;
				}
				if (fontitem->def_size) {
					fontitem->font_size = tc_mono_font_size;
				}
			} break;
			default: {
			} break;
			}
			return fontitem;
		}

		fontitem = fontitem->parent;
	}

	return nullptr;
}

RichTextLabel::Item* RichTextLabel::_find_font_size(Item* p_item)
{
	Item* sizeitem = p_item;

	while (sizeitem) {
		if (sizeitem->type == ITEM_FONT_SIZE) {
			return sizeitem;
		}

		sizeitem = sizeitem->parent;
	}

	return nullptr;
}

int RichTextLabel::_find_outline_size(Item* p_item, int p_default)
{
	Item* sizeitem = p_item;

	while (sizeitem) {
		if (sizeitem->type == ITEM_OUTLINE_SIZE) {
			return sizeitem->outline_size;
		}

		sizeitem = sizeitem->parent;
	}

	return p_default;
}

RichTextLabel::Item* RichTextLabel::_find_dc_item(Item* p_item)
{
	Item* item = p_item;

	while (item) {
		if (item->type == ITEM_DROPCAP) {
			return item;
		}
		item = item->parent;
	}

	return nullptr;
}

RichTextLabel::Item* RichTextLabel::_find_list_item(Item* p_item)
{
	Item* item = p_item;

	while (item) {
		if (item->type == ITEM_LIST) {
			return item;
		}
		item = item->parent;
	}

	return nullptr;
}

int RichTextLabel::_find_list(
	Item* p_item, Vector<int>& r_index, Vector<int>& r_count, Vector<Item*>& r_list)
{
	Item* item = p_item;
	Item* prev_item = p_item;

	int level = 0;

	while (item) {
		if (item->type == ITEM_LIST) {
			Item* frame = nullptr;
			int line = -1;
			_find_frame(item, &frame, &line);

			int index = 1;
			int count = 1;
			if (frame != nullptr) {
				FrameData& fr = *frame->frame;
				for (int i = item->line + 1; i < (int)fr.lines.size(); i++) {
					if (_find_list_item(fr.lines[i].from) == item) {
						if (i <= prev_item->line) {
							index++;
						}
						count++;
					}
				}
			}

			r_index.push_back(index);
			r_count.push_back(count);
			r_list.push_back(item);

			prev_item = item;
		}
		level++;
		item = item->parent;
	}

	return level;
}

int RichTextLabel::_find_margin(Item* p_item, const Ref<Font>& p_base_font, int p_base_font_size)
{
	Item* item = p_item;
	while (item && item->subitems.size()) {
		Item* si = item->subitems.front()->get();
		if (si && (si->type == ITEM_INDENT || si->type == ITEM_LIST)) {
			item = si;
		}
		else {
			break;
		}
	}

	float margin = 0.0;

	while (item) {
		if (item->type == ITEM_FRAME) {
			break;
		}

		if (item->type == ITEM_INDENT || item->type == ITEM_LIST) {
			int lvl = item->level;
			Ref<Font> font = p_base_font;
			int font_size = p_base_font_size;

			Item* font_it = _find_font(item);
			if (font_it) {
				if (font_it->font.is_valid()) {
					font = font_it->font;
				}
				if (font_it->font_size > 0) {
					font_size = font_it->font_size;
				}
			}
			Item* font_size_it = _find_font_size(item);
			if (font_size_it && font_size_it->font_size > 0) {
				font_size = font_size_it->font_size;
			}
			if (tab_size > 0) {
				margin += MAX(1, lvl * tab_size *
									 (font->get_char_size(' ', font_size).width +
										 font->get_spacing(TextServer::SPACING_SPACE)));
			}
		}

		item = item->parent;
	}

	return margin;
}

uint32_t RichTextLabel::_find_jst_flags(Item* p_item)
{
	Item* item = p_item;
	while (item) {
		if (item->type == ITEM_PARAGRAPH) {
			return TextServer::JUSTIFICATION_WORD_BOUND | TextServer::JUSTIFICATION_KASHIDA |
				   TextServer::JUSTIFICATION_SKIP_LAST_LINE |
				   TextServer::JUSTIFICATION_DO_NOT_SKIP_SINGLE_LINE;
		}
		item = item->parent;
	}
	return default_jst_flags;
}

PackedFloat32Array RichTextLabel::_find_tab_stops(Item* p_item)
{
	Item* item = p_item;
	while (item) {
		if (item->type == ITEM_PARAGRAPH) {
			return PackedFloat32Array();
		}
		item = item->parent;
	}
	return default_tab_stops;
}

HorizontalAlignment RichTextLabel::_find_alignment(Item* p_item)
{
	Item* item = p_item;
	while (item) {
		if (item->type == ITEM_PARAGRAPH) {
			return HORIZONTAL_ALIGNMENT_LEFT;
		}
		item = item->parent;
	}
	return default_alignment;
}

TextServer::Direction RichTextLabel::_find_direction(Item* p_item)
{
	Item* item = p_item;
	while (item) {
		if (item->type == ITEM_PARAGRAPH) {
			return TextServer::DIRECTION_AUTO;
		}
		item = item->parent;
	}
	if (text_direction == Control::TEXT_DIRECTION_INHERITED) {
		return is_layout_rtl() ? TextServer::DIRECTION_RTL : TextServer::DIRECTION_LTR;
	}
	else {
		return (TextServer::Direction)text_direction;
	}
}

TextServer::StructuredTextParser RichTextLabel::_find_stt(Item* p_item)
{
	Item* item = p_item;
	while (item) {
		if (item->type == ITEM_PARAGRAPH) {
			return TextServer::STRUCTURED_TEXT_DEFAULT;
		}
		item = item->parent;
	}
	return st_parser;
}

Color RichTextLabel::_find_color(Item* p_item, const Color& p_default_color)
{
	Item* item = p_item;

	while (item) {
		if (item->type == ITEM_COLOR) {
			return item->color;
		}

		item = item->parent;
	}

	return p_default_color;
}

Color RichTextLabel::_find_outline_color(Item* p_item, const Color& p_default_color)
{
	Item* item = p_item;

	while (item) {
		if (item->type == ITEM_OUTLINE_COLOR) {
			return item->color;
		}

		item = item->parent;
	}

	return p_default_color;
}

bool RichTextLabel::_find_underline(Item* p_item, Color* r_color)
{
	Item* item = p_item;

	while (item) {
		if (item->type == ITEM_UNDERLINE) {
			if (r_color) {
				*r_color = item->color;
			}
			return true;
		}

		item = item->parent;
	}

	return false;
}

bool RichTextLabel::_find_strikethrough(Item* p_item, Color* r_color)
{
	Item* item = p_item;

	while (item) {
		if (item->type == ITEM_STRIKETHROUGH) {
			if (r_color) {
				*r_color = item->color;
			}
			return true;
		}

		item = item->parent;
	}

	return false;
}

void RichTextLabel::_fetch_item_fx_stack(Item* p_item, Vector<Item*>& r_stack)
{
	Item* item = p_item;
	while (item) {
		if (item->is_fx()) {
			r_stack.push_back(item);
		}

		item = item->parent;
	}
}

void RichTextLabel::_normalize_subtags(Vector<String>& subtags)
{
	for (String& subtag : subtags) {
		subtag = subtag.unquote();
	}
}

bool RichTextLabel::_find_hint(Item* p_item, String* r_description)
{
	Item* item = p_item;

	while (item) {
		if (item->type == ITEM_HINT) {
			if (r_description) {
				*r_description = item->text;
			}
			return true;
		}

		item = item->parent;
	}

	return false;
}

Color RichTextLabel::_find_bgcolor(Item* p_item)
{
	Item* item = p_item;

	while (item) {
		if (item->type == ITEM_BGCOLOR) {
			return item->color;
		}

		item = item->parent;
	}

	return Color(0, 0, 0, 0);
}

Color RichTextLabel::_find_fgcolor(Item* p_item)
{
	Item* item = p_item;

	while (item) {
		if (item->type == ITEM_FGCOLOR) {
			return item->color;
		}

		item = item->parent;
	}

	return Color(0, 0, 0, 0);
}

bool RichTextLabel::_find_layout_subitem(Item* from, Item* to)
{
	if (from && from != to) {
		if (from->type != ITEM_FONT && from->type != ITEM_COLOR && from->type != ITEM_UNDERLINE &&
			from->type != ITEM_STRIKETHROUGH && from->type != ITEM_INDENT) {
			return true;
		}

		for (Item* E : from->subitems) {
			bool layout = _find_layout_subitem(E, to);

			if (layout) {
				return true;
			}
		}
	}

	return false;
}

int RichTextLabel::get_pending_paragraphs() const
{
	int to_line = main->frame->first_invalid_line.load();
	int lines = main->frame->lines.size();

	return lines - to_line;
}

bool RichTextLabel::is_finished() const
{
	const_cast<RichTextLabel*>(this)->_validate_line_caches();

	if (updating.load()) {
		return false;
	}
	FrameData& main_fr = *main->frame;
	return (main_fr.first_invalid_line.load() == (int)main_fr.lines.size() &&
			main_fr.first_resized_line.load() == (int)main_fr.lines.size() &&
			main_fr.first_invalid_font_line.load() == (int)main_fr.lines.size());
}

bool RichTextLabel::is_updating() const { return updating.load() || validating.load(); }

bool RichTextLabel::is_threaded() const { return threaded; }

void RichTextLabel::set_progress_bar_delay(int p_delay_ms) { progress_delay = p_delay_ms; }

int RichTextLabel::get_progress_bar_delay() const { return progress_delay; }

void RichTextLabel::_invalidate_current_line(Item* p_frame)
{
	FrameData& fr = *p_frame->frame;
	if ((int)fr.lines.size() - 1 <= fr.first_invalid_line) {
		fr.first_invalid_line = (int)fr.lines.size() - 1;
		queue_accessibility_update();
	}
}

Size2 RichTextLabel::_get_image_size(
	const Ref<Texture2D>& p_image, float p_width, float p_height, const Rect2& p_region)
{
	Size2 ret;
	if (p_width > 0) {
		ret.width = p_width;
		if (p_height > 0) {
			ret.height = p_height;
		}
		else {
			// calculate height to keep aspect ratio
			if (p_region.has_area()) {
				ret.height = p_region.get_size().height * p_width / p_region.get_size().width;
			}
			else {
				ret.height = p_image->get_height() * p_width / p_image->get_width();
			}
		}
	}
	else {
		if (p_height > 0) {
			ret.height = p_height;
			// calculate width to keep aspect ratio
			if (p_region.has_area()) {
				ret.width = p_region.get_size().width * p_height / p_region.get_size().height;
			}
			else {
				ret.width = p_image->get_width() * p_height / p_image->get_height();
			}
		}
		else {
			if (p_region.has_area()) {
				// if the image has a region, keep the region size
				ret = p_region.get_size();
			}
			else {
				// keep original width and height
				ret = p_image->get_size();
			}
		}
	}
	return ret;
}

void RichTextLabel::_remove_frame(HashSet<Item*>& r_erase_list, Item* p_frame, int p_line,
	bool p_erase, int p_char_offset, int p_line_offset)
{
	FrameData& fr = *p_frame->frame;
	Line& l = fr.lines[p_line];
	Item* it_to =
		(p_line + 1 < (int)fr.lines.size()) ? fr.lines[p_line + 1].from : nullptr;
	if (!p_erase) {
		l.char_offset -= p_char_offset;
	}

	for (Item* it = l.from; it && it != it_to;) {
		Item* next_it = _get_next_item(it);
		it->line -= p_line_offset;
		if (!p_erase) {
			while (r_erase_list.has(it->parent)) {
				it->E->erase();
				it->parent = it->parent->parent;
				it->E = it->parent->subitems.push_back(it);
			}
		}
		if (it->type == ITEM_TABLE) {
			for (List<Item*>::Element* sub_it = it->subitems.front(); sub_it;
				 sub_it = sub_it->next()) {
				ERR_CONTINUE(sub_it->get()->type != ITEM_FRAME); // Children should all be frames.
				Item* frame = sub_it->get();
				for (int i = 0; i < (int)frame->frame->lines.size(); i++) {
					_remove_frame(r_erase_list, frame, i, p_erase, p_char_offset, 0);
				}
				if (p_erase) {
					r_erase_list.insert(frame);
				}
				else {
					frame->char_ofs -= p_char_offset;
				}
			}
		}
		if (p_erase) {
			r_erase_list.insert(it);
		}
		else {
			it->char_ofs -= p_char_offset;
		}
		it = next_it;
	}
}

void RichTextLabel::push_normal()
{
	ERR_FAIL_COND(tc_normal_font.is_null());

	_push_def_font(RTL_NORMAL_FONT);
}

void RichTextLabel::push_bold()
{
	ERR_FAIL_COND(tc_bold_font.is_null());

	Item* item_font = _find_font(current);
	_push_def_font((item_font && item_font->def_font == RTL_ITALICS_FONT) ? RTL_BOLD_ITALICS_FONT
																		  : RTL_BOLD_FONT);
}

void RichTextLabel::push_bold_italics()
{
	ERR_FAIL_COND(tc_bold_italics_font.is_null());

	_push_def_font(RTL_BOLD_ITALICS_FONT);
}

void RichTextLabel::push_italics()
{
	ERR_FAIL_COND(tc_italics_font.is_null());

	Item* item_font = _find_font(current);
	_push_def_font((item_font && item_font->def_font == RTL_BOLD_FONT) ? RTL_BOLD_ITALICS_FONT
																	   : RTL_ITALICS_FONT);
}

void RichTextLabel::push_mono()
{
	ERR_FAIL_COND(tc_mono_font.is_null());

	_push_def_font(RTL_MONO_FONT);
}

int RichTextLabel::get_current_table_column() const
{
	ERR_FAIL_COND_V(current->type != ITEM_TABLE, -1);

	return current->subitems.size() % current->table->first.first.size();
}

int RichTextLabel::get_tab_size() const { return tab_size; }

bool RichTextLabel::is_fit_content_enabled() const { return fit_content; }

bool RichTextLabel::is_meta_underlined() const { return underline_meta; }

bool RichTextLabel::is_hint_underlined() const { return underline_hint; }

void RichTextLabel::set_offset(int p_pixel)
{
	vscroll->set_value(p_pixel);
	queue_accessibility_update();
}

bool RichTextLabel::is_scroll_active() const { return scroll_active; }

void RichTextLabel::set_scroll_follow(bool p_follow)
{
	scroll_follow = p_follow;
	if (!vscroll->is_visible_in_tree() ||
		vscroll->get_value() > (vscroll->get_max() - vscroll->get_page() - 1)) {
		scroll_following = true;
	}
}

bool RichTextLabel::is_scroll_following() const { return scroll_follow; }

void RichTextLabel::_update_follow_vc()
{
	if (!scroll_follow_visible_characters) {
		return;
	}
	int vc = (visible_characters < 0 ? get_total_character_count()
									 : MIN(visible_characters, get_total_character_count())) -
			 1;
	int voff = get_character_line(vc) + 1;
	if (voff <= get_line_count() - 1) {
		follow_vc_pos = get_line_offset(voff) - _get_text_rect().size.y;
	}
	else {
		follow_vc_pos = vscroll->get_max();
	}
	vscroll->scroll_to(follow_vc_pos);
}

void RichTextLabel::set_scroll_follow_visible_characters(bool p_follow)
{
	if (scroll_follow_visible_characters != p_follow) {
		scroll_follow_visible_characters = p_follow;
		_update_follow_vc();
	}
}

bool RichTextLabel::is_scroll_following_visible_characters() const
{
	return scroll_follow_visible_characters;
}

void RichTextLabel::parse_bbcode(const String& p_bbcode)
{
	clear();
	append_text(p_bbcode);
}

String RichTextLabel::_get_tag_value(const String& p_tag)
{
	return p_tag.substr(p_tag.find_char('=') + 1);
}

int RichTextLabel::_find_unquoted(const String& p_src, char32_t p_chr, int p_from)
{
	if (p_from < 0) {
		return -1;
	}

	const int len = p_src.length();
	if (len == 0) {
		return -1;
	}

	const char32_t* src = p_src.get_data();
	bool in_single_quote = false;
	bool in_double_quote = false;
	for (int i = p_from; i < len; i++) {
		if (in_double_quote) {
			if (src[i] == '"') {
				in_double_quote = false;
			}
		}
		else if (in_single_quote) {
			if (src[i] == '\'') {
				in_single_quote = false;
			}
		}
		else {
			if (src[i] == '"') {
				in_double_quote = true;
			}
			else if (src[i] == '\'') {
				in_single_quote = true;
			}
			else if (src[i] == p_chr) {
				return i;
			}
		}
	}

	return -1;
}

Vector<String> RichTextLabel::_split_unquoted(const String& p_src, char32_t p_splitter)
{
	Vector<String> ret;

	if (p_src.is_empty()) {
		return ret;
	}

	int from = 0;
	int len = p_src.length();

	while (true) {
		int end = _find_unquoted(p_src, p_splitter, from);
		if (end < 0) {
			end = len;
		}
		if (end > from) {
			ret.push_back(p_src.substr(from, end - from));
		}
		if (end == len) {
			break;
		}

		from = end + 1;
	}

	return ret;
}

void RichTextLabel::scroll_to_selection()
{
	float line_offset = get_selection_line_offset();
	if (line_offset != -1.0) {
		vscroll->set_value(line_offset);
		queue_accessibility_update();
	}
}

void RichTextLabel::scroll_to_paragraph(int p_paragraph)
{
	_validate_line_caches();

	FrameData& main_fr = *main->frame;
	if (p_paragraph <= 0) {
		vscroll->set_value(0);
	}
	else if (p_paragraph >= main_fr.first_invalid_line.load()) {
		vscroll->set_value(vscroll->get_max());
	}
	else {
		vscroll->set_value(main_fr.lines[p_paragraph].offset.y);
	}
	queue_accessibility_update();
}

int RichTextLabel::get_paragraph_count() const { return main->frame->lines.size(); }

int RichTextLabel::get_visible_paragraph_count() const
{
	if (!is_visible()) {
		return 0;
	}

	const_cast<RichTextLabel*>(this)->_validate_line_caches();
	return visible_paragraph_count;
}

void RichTextLabel::scroll_to_line(int p_line)
{
	if (p_line <= 0) {
		vscroll->set_value(0);
		queue_accessibility_update();
		return;
	}
	_validate_line_caches();

	FrameData& main_fr = *main->frame;
	int line_count = 0;
	int to_line = main_fr.first_invalid_line.load();
	for (int i = 0; i < to_line; i++) {
		MutexLock lock(main_fr.lines[i].text_buf->get_mutex());
		if ((line_count <= p_line) &&
			(line_count + main_fr.lines[i].text_buf->get_line_count() >= p_line)) {
			float line_offset = 0.f;
			for (int j = 0; j < p_line - line_count; j++) {
				line_offset += main_fr.lines[i].text_buf->get_line_ascent(j) +
							   main_fr.lines[i].text_buf->get_line_descent(j) +
							   tc_line_separation;
			}
			vscroll->set_value(main_fr.lines[i].offset.y + line_offset);
			queue_accessibility_update();
			return;
		}
		line_count += main_fr.lines[i].text_buf->get_line_count();
	}
	vscroll->set_value(vscroll->get_max());
	queue_accessibility_update();
}

float RichTextLabel::get_line_offset(int p_line)
{
	_validate_line_caches();

	FrameData& main_fr = *main->frame;
	int line_count = 0;
	int to_line = main_fr.first_invalid_line.load();
	for (int i = 0; i < to_line; i++) {
		MutexLock lock(main_fr.lines[i].text_buf->get_mutex());
		if ((line_count <= p_line) &&
			(p_line <= line_count + main_fr.lines[i].text_buf->get_line_count())) {
			float line_offset = 0.f;
			for (int j = 0; j < p_line - line_count; j++) {
				line_offset += main_fr.lines[i].text_buf->get_line_ascent(j) +
							   main_fr.lines[i].text_buf->get_line_descent(j) +
							   tc_line_separation;
			}
			return main_fr.lines[i].offset.y + line_offset;
		}
		line_count += main_fr.lines[i].text_buf->get_line_count();
	}
	return 0;
}

float RichTextLabel::get_paragraph_offset(int p_paragraph)
{
	_validate_line_caches();

	FrameData& main_fr = *main->frame;
	int to_line = main_fr.first_invalid_line.load();
	if (0 <= p_paragraph && p_paragraph < to_line) {
		return main_fr.lines[p_paragraph].offset.y;
	}
	return 0;
}

int RichTextLabel::get_line_count() const
{
	const_cast<RichTextLabel*>(this)->_validate_line_caches();

	FrameData& main_fr = *main->frame;
	int line_count = 0;
	int to_line = main_fr.first_invalid_line.load();
	for (int i = 0; i < to_line; i++) {
		MutexLock lock(main_fr.lines[i].text_buf->get_mutex());
		line_count += main_fr.lines[i].text_buf->get_line_count();
	}
	return line_count;
}

Vector2i RichTextLabel::get_line_range(int p_line)
{
	const_cast<RichTextLabel*>(this)->_validate_line_caches();

	FrameData& main_fr = *main->frame;
	int line_count = 0;
	int to_line = main_fr.first_invalid_line.load();
	for (int i = 0; i < to_line; i++) {
		MutexLock lock(main_fr.lines[i].text_buf->get_mutex());
		int lc = main_fr.lines[i].text_buf->get_line_count();

		if (p_line < line_count + lc) {
			Vector2i char_offset =
				Vector2i(main_fr.lines[i].char_offset, main_fr.lines[i].char_offset);
			Vector2i line_range = main_fr.lines[i].text_buf->get_line_range(p_line - line_count);
			return char_offset + line_range;
		}

		line_count += lc;
	}
	return Vector2i();
}

int RichTextLabel::get_visible_line_count() const
{
	if (!is_visible()) {
		return 0;
	}
	const_cast<RichTextLabel*>(this)->_validate_line_caches();

	return visible_line_count;
}

void RichTextLabel::set_selection_enabled(bool p_enabled)
{
	if (sel_enabled == p_enabled) {
		return;
	}

	sel_enabled = p_enabled;
	if (!p_enabled) {
		if (sel_active) {
			deselect();
		}
		set_focus_mode(FOCUS_ACCESSIBILITY);
	}
	else {
		set_focus_mode(FOCUS_ALL);
	}
	queue_accessibility_update();
}

void RichTextLabel::set_deselect_on_focus_loss_enabled(const bool p_enabled)
{
	if (deselect_on_focus_loss_enabled == p_enabled) {
		return;
	}

	deselect_on_focus_loss_enabled = p_enabled;
	if (p_enabled && sel_active && !has_focus()) {
		deselect();
	}
}

bool RichTextLabel::_is_click_inside_selection() const
{
	if (sel_active && sel_enabled && sel_click_frame && sel_from_frame &&
		sel_to_frame) {
		const Line& l_click = sel_click_frame->frame->lines[sel_click_line];
		const Line& l_from = sel_from_frame->frame->lines[sel_from_line];
		const Line& l_to = sel_to_frame->frame->lines[sel_to_line];
		return (l_click.char_offset + sel_click_char >=
				   l_from.char_offset + sel_from_char) &&
			   (l_click.char_offset + sel_click_char <= l_to.char_offset + sel_to_char);
	}
	else {
		return false;
	}
}

bool RichTextLabel::_search_table_cell(Item* p_table, List<Item*>::Element* p_cell,
	const String& p_string, bool p_reverse_search, int p_from_line)
{
	ERR_FAIL_COND_V(p_cell->get()->type != ITEM_FRAME, false); // Children should all be frames.
	Item* frame = p_cell->get();
	if (p_from_line < 0) {
		p_from_line = (int)frame->frame->lines.size() - 1;
	}

	if (p_reverse_search) {
		for (int i = p_from_line; i >= 0; i--) {
			if (_search_line(frame, i, p_string, -1, p_reverse_search)) {
				return true;
			}
		}
	}
	else {
		for (int i = p_from_line; i < (int)frame->frame->lines.size(); i++) {
			if (_search_line(frame, i, p_string, 0, p_reverse_search)) {
				return true;
			}
		}
	}

	return false;
}

bool RichTextLabel::_search_table(
	Item* p_table, List<Item*>::Element* p_from, const String& p_string, bool p_reverse_search)
{
	List<Item*>::Element* E = p_from;
	while (E != nullptr) {
		int from_line = p_reverse_search ? -1 : 0;
		if (_search_table_cell(p_table, E, p_string, p_reverse_search, from_line)) {
			return true;
		}
		E = p_reverse_search ? E->prev() : E->next();
	}
	return false;
}

bool RichTextLabel::_search_line(
	Item* p_frame, int p_line, const String& p_string, int p_char_idx, bool p_reverse_search)
{
	ERR_FAIL_NULL_V(p_frame, false);
	FrameData& fr = *p_frame->frame;
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)fr.lines.size(), false);

	Line& l = fr.lines[p_line];

	String txt;
	Item* it_to =
		(p_line + 1 < (int)fr.lines.size()) ? fr.lines[p_line + 1].from : nullptr;
	for (Item* it = l.from; it && it != it_to; it = _get_next_item(it)) {
		switch (it->type) {
		case ITEM_NEWLINE: {
			txt += "\n";
		} break;
		case ITEM_TEXT: {
			txt += it->text;
		} break;
		case ITEM_IMAGE: {
			txt += " ";
		} break;
		case ITEM_TABLE: {
			List<Item*>::Element* E =
				p_reverse_search ? it->subitems.back() : it->subitems.front();
			if (_search_table(it, E, p_string, p_reverse_search)) {
				return true;
			}
		} break;
		default:
			break;
		}
	}

	int sp = -1;
	if (p_reverse_search) {
		sp = txt.rfindn(p_string, p_char_idx);
	}
	else {
		sp = txt.findn(p_string, p_char_idx);
	}

	if (sp != -1) {
		sel_from_frame = p_frame;
		sel_from_line = p_line;
		sel_from_item = _get_item_at_pos(l.from, it_to, sp);
		sel_from_char = sp;
		sel_to_frame = p_frame;
		sel_to_line = p_line;
		sel_to_item = _get_item_at_pos(l.from, it_to, sp + p_string.length());
		sel_to_char = sp + p_string.length();
		sel_active = true;
		queue_accessibility_update();
		return true;
	}

	return false;
}

String RichTextLabel::_get_line_text(Item* p_frame, int p_line) const
{
	String txt;

	ERR_FAIL_NULL_V(p_frame, txt);
	FrameData& fr = *p_frame->frame;
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)fr.lines.size(), txt);

	int start = 0; // Unless the current line is the `from` line.
	if (!sel_from_line_found && p_frame == sel_from_frame) {
		if (p_line < sel_from_line) {
			return txt; // Skip the lines with smaller line numbers in the same `from` frame.
		}
		sel_from_line_found = true;
		start = sel_from_char;
	}
	const bool from_this =
		sel_from_line_found; // Used to detect cases starting from a sub-frame.

	Line& l = fr.lines[p_line];

	Item* it_to =
		(p_line + 1 < (int)fr.lines.size()) ? fr.lines[p_line + 1].from : nullptr;
	for (Item* it = l.from; !sel_to_line_found && it && it != it_to;
		 it = _get_next_item(it)) {
		if (it->type == ITEM_TABLE) {
			for (Item* E : it->subitems) {
				ERR_CONTINUE(E->type != ITEM_FRAME); // Children should all be frames.
				for (int i = 0; !sel_to_line_found && i < (int)E->frame->lines.size(); i++) {
					txt += _get_line_text(E, i);
				}
				if (sel_to_line_found) {
					break;
				}
			}
			continue;
		}
		if (!sel_from_line_found) {
			continue;
		}
		if (it->type == ITEM_DROPCAP) {
			txt += it->text;
		}
		else if (it->type == ITEM_TEXT) {
			txt += it->text;
		}
		else if (it->type == ITEM_NEWLINE) {
			txt += "\n";
		}
		else if (it->type == ITEM_IMAGE) {
			txt += " ";
		}
	}

	if (!sel_from_line_found) {
		return txt;
	}

	int chars = -1; // Unless the current line is the `to` line.
	if (p_frame == sel_to_frame && p_line == sel_to_line) {
		sel_to_line_found = true;

		if (from_this ^ sel_from_line_found) {
			// For cases text from child frame to parent frame is considered to be on the same line,
			// even if the line numbers are different. `start` has been reset to 0.
			chars = sel_to_char - sel_from_char;
		}
		else {
			chars = sel_to_char - start;
		}
	}

	txt = txt.substr(start, chars);

	return txt;
}

void RichTextLabel::set_context_menu_enabled(bool p_enabled) { context_menu_enabled = p_enabled; }

bool RichTextLabel::is_context_menu_enabled() const { return context_menu_enabled; }

void RichTextLabel::set_shortcut_keys_enabled(bool p_enabled) { shortcut_keys_enabled = p_enabled; }

bool RichTextLabel::is_shortcut_keys_enabled() const { return shortcut_keys_enabled; }

PopupMenu* RichTextLabel::get_menu() const
{
	if (!menu) {
		const_cast<RichTextLabel*>(this)->_generate_context_menu();
	}
	return menu;
}

bool RichTextLabel::is_menu_visible() const { return menu && menu->is_visible(); }

bool RichTextLabel::is_selection_enabled() const { return sel_enabled; }

bool RichTextLabel::is_deselect_on_focus_loss_enabled() const
{
	return deselect_on_focus_loss_enabled;
}

void RichTextLabel::set_drag_and_drop_selection_enabled(const bool p_enabled)
{
	drag_and_drop_selection_enabled = p_enabled;
}

bool RichTextLabel::is_drag_and_drop_selection_enabled() const
{
	return drag_and_drop_selection_enabled;
}

int RichTextLabel::get_selection_from() const
{
	if (!sel_active || !sel_enabled) {
		return -1;
	}

	return sel_from_frame->frame->lines[sel_from_line].char_offset +
		   sel_from_char;
}

int RichTextLabel::get_selection_to() const
{
	if (!sel_active || !sel_enabled) {
		return -1;
	}

	return sel_to_frame->frame->lines[sel_to_line].char_offset + sel_to_char - 1;
}

float RichTextLabel::get_selection_line_offset() const
{
	if (sel_active && sel_from_frame && sel_from_line >= 0 &&
		sel_from_line < (int)sel_from_frame->frame->lines.size()) {
		const Line& from_l = sel_from_frame->frame->lines[sel_from_line];
		// Selected frame paragraph offset.
		float line_offset = from_l.offset.y;

		// Add wrapped line offset.
		for (int i = 0; i < from_l.text_buf->get_line_count(); i++) {
			Vector2i range = from_l.text_buf->get_line_range(i);
			if (range.x <= sel_from_char && range.y >= sel_from_char) {
				break;
			}
			line_offset += from_l.text_buf->get_line_ascent(i) +
						   from_l.text_buf->get_line_descent(i) + tc_line_separation;
		}

		// Add nested frame (e.g. table cell) offset.
		Item* it = sel_from_frame;
		while (it->frame->parent_frame != nullptr) {
			line_offset += it->frame->parent_frame->frame->lines[it->line].offset.y;
			it = it->frame->parent_frame;
		}
		return line_offset;
	}

	return -1.0;
}

void RichTextLabel::set_text(const String& p_bbcode)
{
	// Allow clearing the tag stack.
	if (!p_bbcode.is_empty() && text == p_bbcode) {
		return;
	}

	stack_externally_modified = false;

	text = p_bbcode;
	if (text.is_empty()) {
		clear();
	}
	else {
		_apply_translation();
	}
}

String RichTextLabel::get_text() const { return text; }

bool RichTextLabel::is_using_bbcode() const { return use_bbcode; }

String RichTextLabel::get_parsed_text() const
{
	String txt;
	Item* it = main;
	while (it) {
		if (it->type == ITEM_DROPCAP) {
			txt += it->text;
		}
		else if (it->type == ITEM_TEXT) {
			txt += it->text;
		}
		else if (it->type == ITEM_NEWLINE) {
			txt += "\n";
		}
		else if (it->type == ITEM_IMAGE) {
			txt += " ";
		}
		else if (it->type == ITEM_INDENT || it->type == ITEM_LIST) {
			txt += "\t";
		}
		it = _get_next_item(it, true);
	}
	return txt;
}

Control::TextDirection RichTextLabel::get_text_direction() const { return text_direction; }

HorizontalAlignment RichTextLabel::get_horizontal_alignment() const { return default_alignment; }

VerticalAlignment RichTextLabel::get_vertical_alignment() const { return vertical_alignment; }

uint32_t RichTextLabel::get_justification_flags() const { return default_jst_flags; }

PackedFloat32Array RichTextLabel::get_tab_stops() const { return default_tab_stops; }

TextServer::StructuredTextParser RichTextLabel::get_structured_text_bidi_override() const
{
	return st_parser;
}

String RichTextLabel::get_language() const { return language; }

TextServer::AutowrapMode RichTextLabel::get_autowrap_mode() const { return autowrap_mode; }

uint32_t RichTextLabel::get_autowrap_trim_flags() const { return autowrap_flags_trim; }

float RichTextLabel::get_visible_ratio() const { return visible_ratio; }

int RichTextLabel::get_content_height() const
{
	const_cast<RichTextLabel*>(this)->_validate_line_caches();

	FrameData& main_fr = *main->frame;
	int total_height = 0;
	int to_line = main_fr.first_invalid_line.load();
	if (to_line) {
		MutexLock lock(main_fr.lines[to_line - 1].text_buf->get_mutex());
		if (tc_line_separation < 0) {
			// Do not apply to the last line to avoid cutting text.
			total_height = main_fr.lines[to_line - 1].offset.y +
						   main_fr.lines[to_line - 1].text_buf->get_size().y +
						   (main_fr.lines[to_line - 1].text_buf->get_line_count() - 1) *
							   tc_line_separation;
		}
		else {
			total_height =
				main_fr.lines[to_line - 1].offset.y +
				main_fr.lines[to_line - 1].text_buf->get_size().y +
				main_fr.lines[to_line - 1].text_buf->get_line_count() * tc_line_separation +
				tc_paragraph_separation;
		}
	}
	return total_height;
}

Rect2i RichTextLabel::get_visible_content_rect() const { return visible_rect; }

int RichTextLabel::get_content_width() const
{
	const_cast<RichTextLabel*>(this)->_validate_line_caches();

	FrameData& main_fr = *main->frame;
	int total_width = 0;
	int to_line = main_fr.first_invalid_line.load();
	for (int i = 0; i < to_line; i++) {
		MutexLock lock(main_fr.lines[i].text_buf->get_mutex());
		total_width =
			MAX(total_width, main_fr.lines[i].offset.x + main_fr.lines[i].text_buf->get_size().x);
	}
	return total_width;
}

int RichTextLabel::get_line_height(int p_line) const
{
	const_cast<RichTextLabel*>(this)->_validate_line_caches();

	FrameData& main_fr = *main->frame;
	int line_count = 0;
	int to_line = main_fr.first_invalid_line.load();
	for (int i = 0; i < to_line; i++) {
		MutexLock lock(main_fr.lines[i].text_buf->get_mutex());
		int lc = main_fr.lines[i].text_buf->get_line_count();

		if (p_line < line_count + lc) {
			const Ref<TextParagraph> text_buf = main_fr.lines[i].text_buf;
			return text_buf->get_line_ascent(p_line - line_count) +
				   text_buf->get_line_descent(p_line - line_count) + tc_line_separation;
		}
		line_count += lc;
	}
	return 0;
}

int RichTextLabel::get_line_width(int p_line) const
{
	const_cast<RichTextLabel*>(this)->_validate_line_caches();

	FrameData& main_fr = *main->frame;
	int line_count = 0;
	int to_line = main_fr.first_invalid_line.load();
	for (int i = 0; i < to_line; i++) {
		MutexLock lock(main_fr.lines[i].text_buf->get_mutex());
		int lc = main_fr.lines[i].text_buf->get_line_count();

		if (p_line < line_count + lc) {
			return main_fr.lines[i].text_buf->get_line_width(p_line - line_count);
		}
		line_count += lc;
	}
	return 0;
}

TextServer::VisibleCharactersBehavior RichTextLabel::get_visible_characters_behavior() const
{
	return visible_chars_behavior;
}

int RichTextLabel::get_visible_characters() const { return visible_characters; }

int RichTextLabel::get_character_line(int p_char)
{
	_validate_line_caches();

	FrameData& main_fr = *main->frame;
	int line_count = 0;
	int to_line = main_fr.first_invalid_line.load();
	for (int i = 0; i < to_line; i++) {
		MutexLock lock(main_fr.lines[i].text_buf->get_mutex());
		int char_offset = main_fr.lines[i].char_offset;
		int char_count = main_fr.lines[i].char_count;
		if (char_offset <= p_char && p_char < char_offset + char_count) {
			int lc = main_fr.lines[i].text_buf->get_line_count();
			for (int j = 0; j < lc; j++) {
				Vector2i range = main_fr.lines[i].text_buf->get_line_range(j);
				if (char_offset + range.x <= p_char && p_char < char_offset + range.y) {
					break;
				}
				if (char_offset + range.x > p_char && line_count > 0) {
					line_count--; // Character is not rendered and is between the lines (e.g., edge
								  // space).
					break;
				}
				if (j != lc - 1) {
					line_count++;
				}
			}
			return line_count;
		}
		else {
			line_count += main_fr.lines[i].text_buf->get_line_count();
		}
	}
	return -1;
}

int RichTextLabel::get_character_paragraph(int p_char)
{
	_validate_line_caches();

	FrameData& main_fr = *main->frame;
	int to_line = main_fr.first_invalid_line.load();
	for (int i = 0; i < to_line; i++) {
		int char_offset = main_fr.lines[i].char_offset;
		if (char_offset <= p_char && p_char < char_offset + main_fr.lines[i].char_count) {
			return i;
		}
	}
	return -1;
}

int RichTextLabel::get_total_character_count() const
{
	// Note: Do not use line buffer "char_count", it includes only visible characters.
	int tc = 0;
	Item* it = main;
	while (it) {
		if (it->type == ITEM_TEXT) {
			tc += it->text.length();
		}
		else if (it->type == ITEM_NEWLINE) {
			tc++;
		}
		else if (it->type == ITEM_IMAGE) {
			tc++;
		}
		it = _get_next_item(it, true);
	}

	return tc;
}

int RichTextLabel::get_total_glyph_count() const
{
	const_cast<RichTextLabel*>(this)->_validate_line_caches();

	int tg = 0;
	Item* it = main;
	while (it) {
		if (it->type == ITEM_FRAME) {
			FrameData& f = *it->frame;
			for (int i = 0; i < (int)f.lines.size(); i++) {
				MutexLock lock(f.lines[i].text_buf->get_mutex());
				tg += TS->shaped_text_get_glyph_count(f.lines[i].text_buf->get_rid());
			}
		}
		it = _get_next_item(it, true);
	}

	return tg;
}

Size2 RichTextLabel::get_minimum_size() const
{
	Size2 sb_min_size = tc_normal_style->get_minimum_size();
	Size2 min_size;
	bool wrap_with_max_width =
		autowrap_mode != TextServer::AUTOWRAP_OFF && get_combined_maximum_size().x > 0.0;

	if (fit_content) {
		if (!wrap_with_max_width) {
			min_size.x = get_content_width();
		}
		min_size.y = get_content_height();
	}

	if (wrap_with_max_width) {
		const_cast<RichTextLabel*>(this)->_validate_line_caches();

		FrameData& main_fr = *main->frame;
		int natural_width = 0;
		int to_line = main_fr.first_invalid_line.load();
		for (int i = 0; i < to_line; i++) {
			MutexLock lock(main_fr.lines[i].text_buf->get_mutex());
			natural_width = MAX(natural_width,
				int(Math::ceil(main_fr.lines[i].offset.x +
							   main_fr.lines[i].text_buf->get_non_wrapped_size().x)));
		}

		int maximum_width = int(get_combined_maximum_size().x - sb_min_size.width);
		if (maximum_width <= 0) {
			maximum_width = 1;
		}
		min_size.x = MIN(natural_width, maximum_width);
	}

	return sb_min_size +
		   ((autowrap_mode != TextServer::AUTOWRAP_OFF)
				   ? Size2(wrap_with_max_width ? MAX(1, min_size.x) : 1, min_size.height)
				   : min_size);
}

Key RichTextLabel::_get_menu_action_accelerator(const String& p_action)
{
	const List<InputEvent>* events = InputMap::action_get_events(p_action);
	if (!events) {
		return Key::NONE;
	}

	// Use first event in the list for the accelerator.
	const List<InputEvent>::Element* first_event = events->front();
	if (!first_event) {
		return Key::NONE;
	}

	const InputEvent& event = first_event->get();
	if (event.type != InputEventType::KEY) {
		return Key::NONE;
	}

	// Use physical keycode if non-zero
	if (event.key.physical_keycode != Key::NONE) {
		return event.get_physical_keycode_with_modifiers();
	}
	else {
		return event.get_keycode_with_modifiers();
	}
}

void RichTextLabel::menu_option(int p_option)
{
	switch (p_option) {
	case MENU_COPY: {
		String txt = get_selected_text();
		if (txt.is_empty()) {
			txt = get_parsed_text();
		}

		if (!txt.is_empty()) {
			DisplayServer::clipboard_set(txt);
		}
	} break;
	case MENU_SELECT_ALL: {
		select_all();
	} break;
	}
}

void RichTextLabel::add_text(const String& p_text) {}

void RichTextLabel::wait_until_finished() {}

bool RichTextLabel::_validate_line_caches() { return true; }

void RichTextLabel::clear() {}

void RichTextLabel::_push_def_font(DefaultFont p_def_font) {}

void RichTextLabel::deselect() {}

void RichTextLabel::set_use_bbcode(bool) {}

void RichTextLabel::select_all() {}

bool RichTextLabel::search(String const&, bool, bool) { return true; }

RichTextLabel::RichTextLabel(String const&) {}

void RichTextLabel::push_font(Ref<Font> const&, int) {}

String RichTextLabel::get_selected_text() const { return String(); }

void RichTextLabel::_generate_context_menu() {}

String RichTextLabel::_find_language(RichTextLabel::Item*) { return String(); }

float RichTextLabel::_find_click_in_line(RichTextLabel::Item*, int, Vector2 const&, int, float,
	Vector2i const&, RichTextLabel::Item**, int*, RichTextLabel::Item**, int*, bool, bool)
{
	return 0.0;
}

void RichTextLabel::_apply_translation() {}

void RichTextLabel::append_text(String const&) {}

Control::CursorShape RichTextLabel::get_cursor_shape(const Vector2& p_pos) const
{
	return Control::CURSOR_ARROW;
}

#ifndef DISABLE_DEPRECATED

void RichTextLabel::_push_font_bind_compat_79053(const Ref<Font>& p_font, int p_size)
{
	push_font(p_font, p_size);
}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// TextEdit::Text
// ---------------------------------------------------------------------------

void TextEdit::Text::set_font(const Ref<Font>& p_font)
{
	if (font == p_font) {
		return;
	}
	font = p_font;
	is_dirty = true;
}

void TextEdit::Text::set_font_size(int p_font_size)
{
	if (font_size == p_font_size) {
		return;
	}
	font_size = p_font_size;
	is_dirty = true;
}

void TextEdit::Text::set_tab_size(int p_tab_size)
{
	if (tab_size == p_tab_size) {
		return;
	}
	tab_size = p_tab_size;
	tab_size_dirty = true;
}

int TextEdit::Text::get_tab_size() const { return tab_size; }

void TextEdit::Text::set_indent_wrapped_lines(bool p_enabled)
{
	if (indent_wrapped_lines == p_enabled) {
		return;
	}
	indent_wrapped_lines = p_enabled;
	tab_size_dirty = true;
}

bool TextEdit::Text::is_indent_wrapped_lines() const { return indent_wrapped_lines; }

void TextEdit::Text::set_direction_and_language(
	TextServer::Direction p_direction, const String& p_language)
{
	if (direction == p_direction && language == p_language) {
		return;
	}
	direction = p_direction;
	language = p_language;
	is_dirty = true;
}

void TextEdit::Text::set_draw_control_chars(bool p_enabled)
{
	if (draw_control_chars == p_enabled) {
		return;
	}
	draw_control_chars = p_enabled;
	is_dirty = true;
}

int TextEdit::Text::get_line_width(int p_line, int p_wrap_index) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);
	if (p_wrap_index != -1) {
		return text[p_line].data_buf->get_line_width(p_wrap_index);
	}
	return text[p_line].data_buf->get_size().x;
}

int TextEdit::Text::get_max_width() const
{
	if (max_line_width_dirty) {
		int new_max_line_width = 0;
		for (const Line& l : text) {
			if (l.hidden) {
				continue;
			}
			new_max_line_width = MAX(new_max_line_width, l.width);
		}
		max_line_width = new_max_line_width;
	}

	return max_line_width;
}

int TextEdit::Text::get_line_height() const
{
	if (max_line_height_dirty) {
		int new_max_line_height = 0;
		for (const Line& l : text) {
			if (l.hidden) {
				continue;
			}
			new_max_line_height = MAX(new_max_line_height, l.height);
		}
		max_line_height = new_max_line_height;
	}

	return max_line_height;
}

void TextEdit::Text::set_width(float p_width) { width = p_width; }

float TextEdit::Text::get_width() const { return width; }

void TextEdit::Text::set_brk_flags(uint32_t p_flags) { brk_flags = p_flags; }

uint32_t TextEdit::Text::get_brk_flags() const { return brk_flags; }

int TextEdit::Text::get_line_wrap_amount(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);

	return text[p_line].line_count - 1;
}

Vector<Vector2i> TextEdit::Text::get_line_wrap_ranges(int p_line) const
{
	Vector<Vector2i> ret;
	ERR_FAIL_INDEX_V(p_line, text.size(), ret);

	Ref<TextParagraph> data_buf = text[p_line].data_buf;
	int line_count = data_buf->get_line_count();
	for (int i = 0; i < line_count; i++) {
		ret.push_back(data_buf->get_line_range(i));
	}
	return ret;
}

const Ref<TextParagraph> TextEdit::Text::get_line_data(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), Ref<TextParagraph>());
	return text[p_line].data_buf;
}

float TextEdit::Text::get_indent_offset(int p_line, bool p_rtl) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);
	Line& text_line = text.write[p_line];
	if (text_line.indent_ofs < 0.0) {
		int char_count = 0;
		int line_length = text_line.data.size();
		for (int i = 0; i < line_length - 1; i++) {
			if (text_line.data[i] == '\t') {
				char_count++;
			}
			else if (text_line.data[i] == ' ') {
				char_count++;
			}
			else {
				break;
			}
		}
		RID text_rid = text_line.data_buf->get_line_rid(0);
		float offset = (p_rtl) ? TS->shaped_text_get_size(text_rid).x : 0;
		Vector<Vector2> sel = TS->shaped_text_get_selection(text_rid, 0, char_count);
		for (const Vector2 v : sel) {
			if (p_rtl) {
				offset = MIN(v.x, MIN(v.y, offset));
			}
			else {
				offset = MAX(v.x, MAX(v.y, offset));
			}
		}
		text_line.indent_ofs = (p_rtl) ? TS->shaped_text_get_size(text_rid).x - offset : offset;
	}
	return text_line.indent_ofs;
}

_FORCE_INLINE_ const String& TextEdit::Text::operator[](int p_line) const
{
	static const String empty;
	ERR_FAIL_INDEX_V(p_line, text.size(), empty);
	return text[p_line].data;
}

_FORCE_INLINE_ const String& TextEdit::Text::get_text_with_ime(int p_line) const
{
	if (!text[p_line].ime_data.is_empty()) {
		return text[p_line].ime_data;
	}
	else {
		return text[p_line].data;
	}
}

const Vector<RID> TextEdit::Text::get_accessibility_elements(int p_line)
{
	ERR_FAIL_INDEX_V(p_line, text.size(), Vector<RID>());

	return text[p_line].accessibility_text_root_element;
}

void TextEdit::Text::update_accessibility(int p_line, RID p_root)
{
	ERR_FAIL_INDEX(p_line, text.size());

	Line& l = text.write[p_line];
	if (l.accessibility_text_root_element.is_empty()) {
		for (int i = 0; i < l.data_buf->get_line_count(); i++) {
			bool is_last_line =
				(p_line == text.size() - 1) && (i == l.data_buf->get_line_count() - 1);
			RID rid = AccessibilityServer::create_sub_text_edit_elements(
				p_root, l.data_buf->get_line_rid(i), max_line_height, p_line, is_last_line);
			l.accessibility_text_root_element.push_back(rid);
		}
	}
}

void TextEdit::Text::invalidate_all_lines()
{
	for (int i = 0; i < text.size(); i++) {
		if (tab_size_dirty) {
			if (tab_size > 0) {
				Vector<float> tabs;
				tabs.push_back(MAX(1, (font->get_char_size(' ', font_size).width +
										  font->get_spacing(TextServer::SPACING_SPACE)) *
										  tab_size));
				text[i].data_buf->tab_align(tabs);
			}
		}
		invalidate_cache(i, false);
	}
	tab_size_dirty = false;
}

void TextEdit::Text::invalidate_cache(int p_line, bool p_text_changed) {}

void TextEdit::Text::invalidate_font()
{
	if (!is_dirty) {
		return;
	}

	max_line_width_dirty = true;
	max_line_height_dirty = true;

	if (font.is_valid() && font_size > 0) {
		font_height = font->get_height(font_size);
	}

	for (int i = 0; i < text.size(); i++) {
		invalidate_cache(i, false);
	}
	is_dirty = false;
}

void TextEdit::Text::invalidate_all()
{
	if (!is_dirty) {
		return;
	}

	max_line_width_dirty = true;
	max_line_height_dirty = true;

	if (font.is_valid() && font_size > 0) {
		font_height = font->get_height(font_size);
	}

	for (int i = 0; i < text.size(); i++) {
		invalidate_cache(i, true);
	}
	is_dirty = false;
}

void TextEdit::Text::clear()
{
	text.clear();

	max_line_width_dirty = true;
	max_line_height_dirty = true;
	total_visible_line_count = 0;

	Line line;
	line.gutters.resize(gutter_count);
	for (int i = 0; i < gutter_count; i++) {
		line.gutters.write[i] = _make_default_gutter();
	}
	text.insert(0, line);
	invalidate_cache(0, true);
}

int TextEdit::Text::get_total_visible_line_count() const { return total_visible_line_count; }

void TextEdit::Text::set_hidden(int p_line, bool p_hidden)
{
	ERR_FAIL_INDEX(p_line, text.size());

	Line& text_line = text.write[p_line];
	if (text_line.hidden == p_hidden) {
		return;
	}
	text_line.hidden = p_hidden;
	if (p_hidden) {
		total_visible_line_count -= text_line.line_count;
		if (text_line.width == max_line_width) {
			max_line_width_dirty = true;
		}
		if (text_line.height == max_line_height) {
			max_line_height_dirty = true;
		}
	}
	else {
		total_visible_line_count += text_line.line_count;
		max_line_width = MAX(text_line.width, max_line_width);
		max_line_height = MAX(text_line.height, max_line_height);
	}
}

bool TextEdit::Text::is_hidden(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), true);
	return text[p_line].hidden;
}

void TextEdit::Text::remove_range(int p_from_line, int p_to_line)
{
	if (p_from_line == p_to_line) {
		return;
	}

	for (int i = p_from_line + 1; i <= p_to_line; i++) {
		const Line& text_line = text[i];
		if (text_line.hidden) {
			continue;
		}

		if (text_line.height == max_line_height) {
			max_line_height_dirty = true;
		}
		if (text_line.width == max_line_width) {
			max_line_width_dirty = true;
		}
		total_visible_line_count -= text_line.line_count;
	}

	int diff = p_to_line - p_from_line;
	for (int i = p_to_line + 1; i < text.size(); i++) {
		text.write[i - diff] = text[i];
	}
	text.resize(text.size() - diff);

	ERR_FAIL_COND(total_visible_line_count < 0); // BUG
}

void TextEdit::Text::add_gutter(int p_at)
{
	for (int i = 0; i < text.size(); i++) {
		if (p_at < 0 || p_at > gutter_count) {
			text.write[i].gutters.push_back(_make_default_gutter());
		}
		else {
			text.write[i].gutters.insert(p_at, _make_default_gutter());
		}
	}
	gutter_count++;
}

void TextEdit::Text::remove_gutter(int p_gutter)
{
	ERR_FAIL_INDEX(p_gutter, text.size());

	for (int i = 0; i < text.size(); i++) {
		text.write[i].gutters.remove_at(p_gutter);
	}
	gutter_count--;
}

void TextEdit::Text::move_gutters(int p_from_line, int p_to_line)
{
	ERR_FAIL_INDEX(p_from_line, text.size());
	ERR_FAIL_INDEX(p_to_line, text.size());

	text.write[p_to_line].gutters = text[p_from_line].gutters;
	text.write[p_from_line].gutters.clear();
	text.write[p_from_line].gutters.resize(gutter_count);
	for (int i = 0; i < gutter_count; i++) {
		text.write[p_from_line].gutters.write[i] = _make_default_gutter();
	}
}

void TextEdit::Text::set_use_default_word_separators(bool p_enabled)
{
	if (use_default_word_separators == p_enabled) {
		return;
	}
	use_default_word_separators = p_enabled;
	invalidate_all_lines();
}

void TextEdit::Text::set_use_custom_word_separators(bool p_enabled)
{
	if (use_custom_word_separators == p_enabled) {
		return;
	}
	use_custom_word_separators = p_enabled;
	invalidate_all_lines();
}

bool TextEdit::Text::is_default_word_separators_enabled() const
{
	return use_default_word_separators;
}

bool TextEdit::Text::is_custom_word_separators_enabled() const
{
	return use_custom_word_separators;
}

void TextEdit::Text::set_custom_word_separators(const String& p_separators)
{
	if (custom_word_separators == p_separators) {
		return;
	}
	custom_word_separators = p_separators;
	invalidate_all_lines();
}

String TextEdit::Text::get_custom_word_separators() const { return custom_word_separators; }

String TextEdit::Text::get_default_word_separators() const
{
	String concat_separators = "!\"#$%&'()*+,-./:;<=>?@[\\]^`{|}~";
	for (char32_t ch = 0x2000; ch <= 0x206F; ++ch) { // General punctuation block.
		concat_separators += ch;
	}
	for (char32_t ch = 0x3000; ch <= 0x303F; ++ch) { // CJK punctuation block.
		concat_separators += ch;
	}
	return concat_separators;
}

String TextEdit::Text::get_enabled_word_separators() const
{
	String all_separators;
	if (use_default_word_separators) {
		all_separators += get_default_word_separators();
	}
	if (use_custom_word_separators) {
		all_separators += get_custom_word_separators();
	}
	return all_separators;
}

// ---------------------------------------------------------------------------
// TextEdit
// ---------------------------------------------------------------------------

void TextEdit::_selection_changed(int p_caret) {}

void TextEdit::set_text_direction(TextDirection p_text_direction) {}

Ref<StyleBox> TextEdit::_get_current_stylebox() const
{
	return editable ? tc_style_normal : tc_style_readonly;
}

void TextEdit::_draw_selection_handle(Vector2 p_pos) const
{
	Color handle_color = tc_caret_color;
	int line_height = get_line_height();

	int handle_line_width = tc_caret_width * MAX(1, tc_base_scale);
	Renderer::canvas_item_add_line(
		text_ci, p_pos, p_pos + Vector2(0, line_height), handle_color, handle_line_width);

	Vector2 circle_center = p_pos + Vector2(0, line_height + selection_handle_radius);
	Renderer::canvas_item_add_circle(
		text_ci, circle_center, selection_handle_radius, handle_color);
}

bool TextEdit::_is_first_column(int p_line, int p_column) const
{
	bool is_first_column = p_column == 0;
	if (!is_first_column && is_line_wrapped(p_line)) {
		int wrap_index = get_line_wrap_index_at_column(p_line, p_column);
		int wrap_index_last_column = get_line_wrap_index_at_column(p_line, p_column - 1);
		is_first_column = wrap_index != wrap_index_last_column;
	}
	return is_first_column;
}

Vector<Point2i> TextEdit::_get_selection_handles_pos(int p_caret) const
{
	int selection_from_line = get_selection_from_line(p_caret);
	int selection_from_column = get_selection_from_column(p_caret);
	int selection_to_line = get_selection_to_line(p_caret);
	int selection_to_column = get_selection_to_column(p_caret);
	Rect2i start_rect = get_rect_at_line_column(selection_from_line, selection_from_column);
	Rect2i end_rect = get_rect_at_line_column(selection_to_line, selection_to_column);

	Point2i start_pos = start_rect.position;
	if (start_pos.x != -1 && !_is_first_column(selection_from_line, selection_from_column)) {
		start_pos.x += start_rect.size.x;
	}

	Point2i end_pos = end_rect.position;
	if (end_pos.x != -1 && !_is_first_column(selection_to_line, selection_to_column)) {
		end_pos.x += end_rect.size.x;
	}

	Vector<Point2i> result;
	result.push_back(start_pos);
	result.push_back(end_pos);
	return result;
}

void TextEdit::_cancel_inertial_scroll()
{
	set_process_internal(false);
	touch_dragging_deaccel = false;
	drag_speed = Vector2();
	drag_accum = Vector2();
	last_drag_accum = Vector2();
	drag_from = Vector2();
}

void TextEdit::_move_caret_left(bool p_select, bool p_move_by_word)
{
	_push_current_op();
	for (int i = 0; i < get_caret_count(); i++) {
		// Handle selection.
		if (p_select) {
			_pre_shift_selection(i);
		}
		else if (has_selection(i) && !p_move_by_word) {
			// If a selection is active, move caret to start of selection.
			set_caret_line(get_selection_from_line(i), false, true, -1, i);
			set_caret_column(get_selection_from_column(i), i == 0, i);
			deselect(i);
			continue;
		}
		else {
			deselect(i);
		}

		if (get_caret_column(i) == 0) {
			if (get_caret_line(i) == 0) {
				continue;
			}
			// If the caret is at the start of the line, and not on the first line, move it up to
			// the end of the previous line.
			int new_caret_line =
				get_caret_line(i) - get_next_visible_line_offset_from(get_caret_line(i) - 1, -1);
			set_caret_line(new_caret_line, false, true, -1, i);
			set_caret_column(text[get_caret_line(i)].length(), i == 0, i);
		}
		else if (p_move_by_word) {
			int caret_column = get_caret_column(i);
			const PackedInt32Array words =
				TS->shaped_text_get_word_breaks(text.get_line_data(get_caret_line(i))->get_rid());
			if (words.is_empty() || caret_column <= words[0]) {
				// Move to the start when there are no more words.
				caret_column = 0;
			}
			else {
				for (int j = words.size() - 2; j >= 0; j = j - 2) {
					if (words[j] < caret_column) {
						caret_column = words[j];
						break;
					}
				}
			}
			set_caret_column(caret_column, i == 0, i);
		}
		else {
			if (caret_mid_grapheme_enabled) {
				set_caret_column(get_caret_column(i) - 1, i == 0, i);
			}
			else {
				set_caret_column(
					TS->shaped_text_prev_character_pos(
						text.get_line_data(get_caret_line(i))->get_rid(), get_caret_column(i)),
					i == 0, i);
			}
		}
	}
	merge_overlapping_carets();
}

void TextEdit::_move_caret_right(bool p_select, bool p_move_by_word)
{
	_push_current_op();
	for (int i = 0; i < get_caret_count(); i++) {
		// Handle selection.
		if (p_select) {
			_pre_shift_selection(i);
		}
		else if (has_selection(i) && !p_move_by_word) {
			// If a selection is active, move caret to end of selection.
			set_caret_line(get_selection_to_line(i), false, true, -1, i);
			set_caret_column(get_selection_to_column(i), i == 0, i);
			deselect(i);
			continue;
		}
		else {
			deselect(i);
		}

		if (get_caret_column(i) == text[get_caret_line(i)].length()) {
			if (get_caret_line(i) >= text.size() - 1 ||
				get_caret_line(i) == get_last_unhidden_line()) {
				continue;
			}
			// If the caret is at the end of the line, and not on the last line, move it down to the
			// beginning of the next line.
			int new_caret_line =
				get_caret_line(i) + get_next_visible_line_offset_from(get_caret_line(i) + 1, 1);
			set_caret_line(new_caret_line, false, true, -1, i);
			set_caret_column(0, i == 0, i);
		}
		else if (p_move_by_word) {
			int caret_column = get_caret_column(i);
			const PackedInt32Array words =
				TS->shaped_text_get_word_breaks(text.get_line_data(get_caret_line(i))->get_rid());
			if (words.is_empty() || caret_column >= words[words.size() - 1]) {
				// Move to the end when there are no more words.
				caret_column = text[get_caret_line(i)].length();
			}
			else {
				for (int j = 1; j < words.size(); j = j + 2) {
					if (words[j] > caret_column) {
						caret_column = words[j];
						break;
					}
				}
			}
			set_caret_column(caret_column, i == 0, i);
		}
		else {
			if (caret_mid_grapheme_enabled) {
				set_caret_column(get_caret_column(i) + 1, i == 0, i);
			}
			else {
				set_caret_column(
					TS->shaped_text_next_character_pos(
						text.get_line_data(get_caret_line(i))->get_rid(), get_caret_column(i)),
					i == 0, i);
			}
		}
	}
	merge_overlapping_carets();
}

void TextEdit::_move_caret_up(bool p_select)
{
	_push_current_op();
	for (int i = 0; i < get_caret_count(); i++) {
		if (p_select) {
			_pre_shift_selection(i);
		}
		else {
			deselect(i);
		}

		int cur_wrap_index = get_caret_wrap_index(i);
		if (cur_wrap_index > 0) {
			set_caret_line(get_caret_line(i), true, false, cur_wrap_index - 1, i);
		}
		else if (get_caret_line(i) == 0) {
			set_caret_column(0, i == 0, i);
		}
		else {
			int new_line =
				get_caret_line(i) - get_next_visible_line_offset_from(get_caret_line(i) - 1, -1);
			if (is_line_wrapped(new_line)) {
				set_caret_line(new_line, i == 0, false, get_line_wrap_count(new_line), i);
			}
			else {
				set_caret_line(new_line, i == 0, false, 0, i);
			}
		}
	}
	merge_overlapping_carets();
}

void TextEdit::_move_caret_down(bool p_select)
{
	_push_current_op();
	for (int i = 0; i < get_caret_count(); i++) {
		if (p_select) {
			_pre_shift_selection(i);
		}
		else {
			deselect(i);
		}

		int cur_wrap_index = get_caret_wrap_index(i);
		if (cur_wrap_index < get_line_wrap_count(get_caret_line(i))) {
			set_caret_line(get_caret_line(i), i == 0, false, cur_wrap_index + 1, i);
		}
		else if (get_caret_line(i) == get_last_unhidden_line()) {
			set_caret_column(text[get_caret_line(i)].length());
		}
		else {
			int new_line =
				get_caret_line(i) + get_next_visible_line_offset_from(
										CLAMP(get_caret_line(i) + 1, 0, text.size() - 1), 1);
			set_caret_line(new_line, i == 0, false, 0, i);
		}
	}
	merge_overlapping_carets();
}

void TextEdit::_move_caret_to_line_start(bool p_select)
{
	_push_current_op();
	for (int i = 0; i < get_caret_count(); i++) {
		if (p_select) {
			_pre_shift_selection(i);
		}
		else {
			deselect(i);
		}

		// Move caret column to start of wrapped row and then to start of text.
		Vector<String> rows = get_line_wrapped_text(get_caret_line(i));
		int wi = get_caret_wrap_index(i);
		int row_start_col = 0;
		for (int j = 0; j < wi; j++) {
			row_start_col += rows[j].length();
		}
		if (get_caret_column(i) == row_start_col || wi == 0) {
			// Compute whitespace symbols sequence length.
			int current_line_whitespace_len = get_first_non_whitespace_column(get_caret_line(i));
			if (get_caret_column(i) == current_line_whitespace_len) {
				set_caret_column(0, i == 0, i);
			}
			else {
				set_caret_column(current_line_whitespace_len, i == 0, i);
			}
		}
		else {
			set_caret_column(row_start_col, i == 0, i);
		}
	}
	merge_overlapping_carets();
}

void TextEdit::_move_caret_to_line_end(bool p_select)
{
	_push_current_op();
	for (int i = 0; i < get_caret_count(); i++) {
		if (p_select) {
			_pre_shift_selection(i);
		}
		else {
			deselect(i);
		}

		// Move caret column to end of wrapped row and then to end of text.
		Vector<String> rows = get_line_wrapped_text(get_caret_line(i));
		int wi = get_caret_wrap_index(i);
		int row_end_col = -1;
		for (int j = 0; j < wi + 1; j++) {
			row_end_col += rows[j].length();
		}
		if (wi == rows.size() - 1 || get_caret_column(i) == row_end_col) {
			set_caret_column(text[get_caret_line(i)].length(), i == 0, i);
		}
		else {
			set_caret_column(row_end_col, i == 0, i);
		}
	}
	merge_overlapping_carets();
}

void TextEdit::_move_caret_page_up(bool p_select)
{
	_push_current_op();
	for (int i = 0; i < get_caret_count(); i++) {
		if (p_select) {
			_pre_shift_selection(i);
		}
		else {
			deselect(i);
		}

		Point2i next_line = get_next_visible_line_index_offset_from(
			get_caret_line(i), get_caret_wrap_index(i), -get_visible_line_count());
		int n_line = get_caret_line(i) - next_line.x + 1;
		set_caret_line(n_line, i == 0, false, next_line.y, i);
	}
	merge_overlapping_carets();
}

void TextEdit::_move_caret_page_down(bool p_select)
{
	_push_current_op();
	for (int i = 0; i < get_caret_count(); i++) {
		if (p_select) {
			_pre_shift_selection(i);
		}
		else {
			deselect(i);
		}

		Point2i next_line = get_next_visible_line_index_offset_from(
			get_caret_line(i), get_caret_wrap_index(i), get_visible_line_count());
		int n_line = get_caret_line(i) + next_line.x - 1;
		set_caret_line(n_line, i == 0, false, next_line.y, i);
	}
	merge_overlapping_carets();
}

void TextEdit::_move_caret_document_start(bool p_select)
{
	remove_secondary_carets();
	if (p_select) {
		_pre_shift_selection(0);
	}
	else {
		deselect();
	}

	set_caret_line(0, false, true, -1);
	set_caret_column(0);
}

void TextEdit::_move_caret_document_end(bool p_select)
{
	remove_secondary_carets();
	if (p_select) {
		_pre_shift_selection(0);
	}
	else {
		deselect();
	}

	set_caret_line(get_last_unhidden_line(), true, false, -1);
	set_caret_column(text[get_caret_line()].length());
}

bool TextEdit::_clear_carets_and_selection()
{
	_push_current_op();
	if (get_caret_count() > 1) {
		remove_secondary_carets();
		return true;
	}

	if (has_selection()) {
		deselect();
		return true;
	}

	return false;
}

bool TextEdit::_using_placeholder() const
{
	return text.size() == 1 && text[0].is_empty() && ime_text.is_empty();
}

void TextEdit::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_base_scale = get_theme_default_base_scale();
	use_selected_font_color = tc_font_selected_color != Color(0, 0, 0, 0);

	if (text.get_line_height() + tc_line_spacing < 1) {
		WARN_PRINT("Line height is too small, please increase font_size and/or line_spacing");
	}

	// The value was chosen after trying a few different radii.
	// 10.0 provided the best balance between being easy to grab without making the touch area feel
	// too large.
	selection_handle_radius = 10.0 * tc_base_scale;
}

void TextEdit::_close_ime_window()
{
	DisplayServerEnums::WindowID wid =
		get_window() ? get_window()->get_window_id() : DisplayServerEnums::INVALID_WINDOW_ID;
	if (wid == DisplayServerEnums::INVALID_WINDOW_ID ||
		!DisplayServer::has_feature(DisplayServerEnums::FEATURE_IME)) {
		return;
	}
	DisplayServer::window_set_ime_position(Point2(), wid);
	DisplayServer::window_set_ime_active(false, wid);
}

void TextEdit::_update_ime_window_position()
{
	DisplayServerEnums::WindowID wid =
		get_window() ? get_window()->get_window_id() : DisplayServerEnums::INVALID_WINDOW_ID;
	if (wid == DisplayServerEnums::INVALID_WINDOW_ID ||
		!DisplayServer::has_feature(DisplayServerEnums::FEATURE_IME)) {
		return;
	}
	if (!editable) {
		DisplayServer::window_set_ime_active(false, wid);
		return;
	}
	DisplayServer::window_set_ime_active(true, wid);
	Point2 pos = get_global_position() + get_caret_draw_pos();
	if (get_window()->get_embedder()) {
		pos += get_viewport()->get_popup_base_transform().get_origin();
	}
	// Take into account the window's transform.
	pos = get_window()->get_screen_transform().xform(pos);
	// The window will move to the updated position the next time the IME is updated, not
	// immediately.
	DisplayServer::window_set_ime_position(pos, wid);
}

void TextEdit::_caret_changed(int p_caret) {}

void TextEdit::_show_virtual_keyboard()
{
	_update_ime_window_position();

	if (virtual_keyboard_enabled &&
		DisplayServer::has_feature(DisplayServerEnums::FEATURE_VIRTUAL_KEYBOARD)) {
		int caret_start = -1;
		int caret_end = -1;

		if (!has_selection(0)) {
			String full_text = _base_get_text(0, 0, get_caret_line(), get_caret_column());

			caret_start = full_text.length();
		}
		else {
			String pre_text =
				_base_get_text(0, 0, get_selection_from_line(), get_selection_from_column());
			String post_text = get_selected_text(0);

			caret_start = pre_text.length();
			caret_end = caret_start + post_text.length();
		}

		DisplayServer::virtual_keyboard_show(get_text(), get_global_rect(),
			DisplayServerEnums::KEYBOARD_TYPE_MULTILINE, -1, caret_start, caret_end);
	}
}

Size2 TextEdit::get_minimum_size() const
{
	Size2 ms = _get_current_stylebox()->get_minimum_size();
	if (fit_content_height) {
		ms.height += content_size_cache.height;
	}
	if (fit_content_width) {
		ms.width += content_size_cache.width;
	}
	return ms;
}

bool TextEdit::is_text_field() const { return true; }

bool TextEdit::has_ime_text() const { return !ime_text.is_empty(); }

void TextEdit::cancel_ime()
{
	if (!has_ime_text()) {
		_close_ime_window();
		return;
	}
	ime_text = String();
	ime_selection = Vector2i();
	alt_start = false;
	alt_start_no_hold = false;
	_close_ime_window();
	_update_ime_text();
}

bool TextEdit::is_editable() const { return editable; }

Control::TextDirection TextEdit::get_text_direction() const { return text_direction; }

String TextEdit::get_language() const { return language; }

TextServer::StructuredTextParser TextEdit::get_structured_text_bidi_override() const
{
	return st_parser;
}

int TextEdit::get_tab_size() const { return text.get_tab_size(); }

bool TextEdit::is_indent_wrapped_lines() const { return text.is_indent_wrapped_lines(); }

void TextEdit::set_tab_input_mode(bool p_enabled) { tab_input_mode = p_enabled; }

bool TextEdit::get_tab_input_mode() const { return tab_input_mode; }

bool TextEdit::is_overtype_mode_enabled() const { return overtype_mode; }

void TextEdit::set_context_menu_enabled(bool p_enabled) { context_menu_enabled = p_enabled; }

bool TextEdit::is_context_menu_enabled() const { return context_menu_enabled; }

void TextEdit::show_emoji_and_symbol_picker()
{
	_update_ime_window_position();
	DisplayServer::show_emoji_and_symbol_picker();
}

void TextEdit::set_emoji_menu_enabled(bool p_enabled)
{
	if (emoji_menu_enabled != p_enabled) {
		emoji_menu_enabled = p_enabled;
	}
}

bool TextEdit::is_emoji_menu_enabled() const { return emoji_menu_enabled; }

void TextEdit::set_backspace_deletes_composite_character_enabled(bool p_enabled)
{
	backspace_deletes_composite_character_enabled = p_enabled;
}

bool TextEdit::is_backspace_deletes_composite_character_enabled() const
{
	return backspace_deletes_composite_character_enabled;
}

void TextEdit::set_shortcut_keys_enabled(bool p_enabled) { shortcut_keys_enabled = p_enabled; }

bool TextEdit::is_shortcut_keys_enabled() const { return shortcut_keys_enabled; }

void TextEdit::set_virtual_keyboard_enabled(bool p_enabled)
{
	virtual_keyboard_enabled = p_enabled;
}

bool TextEdit::is_virtual_keyboard_enabled() const { return virtual_keyboard_enabled; }

void TextEdit::set_virtual_keyboard_show_on_focus(bool p_show_on_focus)
{
	virtual_keyboard_show_on_focus = p_show_on_focus;
}

bool TextEdit::get_virtual_keyboard_show_on_focus() const { return virtual_keyboard_show_on_focus; }

void TextEdit::set_middle_mouse_paste_enabled(bool p_enabled)
{
	middle_mouse_paste_enabled = p_enabled;
}

bool TextEdit::is_middle_mouse_paste_enabled() const { return middle_mouse_paste_enabled; }

void TextEdit::set_empty_selection_clipboard_enabled(bool p_enabled)
{
	empty_selection_clipboard_enabled = p_enabled;
}

bool TextEdit::is_empty_selection_clipboard_enabled() const
{
	return empty_selection_clipboard_enabled;
}

void TextEdit::set_text(const String& p_text) { _set_text(p_text, false); }

String TextEdit::get_text() const
{
	StringBuilder ret_text;
	const int text_size = text.size();
	for (int i = 0; i < text_size; i++) {
		ret_text += text[i];
		if (i != text_size - 1) {
			ret_text += "\n";
		}
	}
	return ret_text.as_string();
}

int TextEdit::get_line_count() const { return text.size(); }

String TextEdit::get_placeholder() const { return placeholder_text; }

String TextEdit::get_line(int p_line) const
{
	if (p_line < 0 || p_line >= text.size()) {
		return String();
	}
	return text[p_line];
}

String TextEdit::get_line_with_ime(int p_line) const
{
	if (p_line < 0 || p_line >= text.size()) {
		return String();
	}
	return text.get_text_with_ime(p_line);
}

int TextEdit::get_line_width(int p_line, int p_wrap_index) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);
	ERR_FAIL_COND_V(p_wrap_index > get_line_wrap_count(p_line), 0);

	return text.get_line_width(p_line, p_wrap_index);
}

int TextEdit::get_line_height() const
{
	return MAX(text.get_line_height() + tc_line_spacing, 1);
}

int TextEdit::_get_wrapped_indent_level(int p_line, int& r_first_wrap) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);

	const Vector<Vector2i> wr = text.get_line_wrap_ranges(p_line);
	r_first_wrap = 0;

	int tab_count = 0;
	int whitespace_count = 0;
	int line_length = text[p_line].size();
	for (int i = 0; i < line_length - 1; i++) {
		if (r_first_wrap < wr.size() && i >= wr[r_first_wrap].y) {
			tab_count = 0;
			whitespace_count = 0;
			r_first_wrap++;
		}
		if (text[p_line][i] == '\t') {
			tab_count++;
		}
		else if (text[p_line][i] == ' ') {
			whitespace_count++;
		}
		else {
			break;
		}
	}
	return tab_count * text.get_tab_size() + whitespace_count;
}

float TextEdit::_get_wrap_indent_offset(int p_line, int p_wrap_index, bool p_rtl) const
{
	if (!text.is_indent_wrapped_lines()) {
		return 0;
	}
	int first_indent_line = 0;
	_get_wrapped_indent_level(p_line, first_indent_line);
	if (p_wrap_index > first_indent_line) {
		return MIN(text.get_indent_offset(p_line, p_rtl), wrap_at_column * 0.6);
	}
	return 0;
}

int TextEdit::get_indent_level(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);

	int tab_count = 0;
	int whitespace_count = 0;
	int line_length = text[p_line].size();
	for (int i = 0; i < line_length - 1; i++) {
		if (text[p_line][i] == '\t') {
			tab_count++;
		}
		else if (text[p_line][i] == ' ') {
			whitespace_count++;
		}
		else {
			break;
		}
	}
	return tab_count * text.get_tab_size() + whitespace_count;
}

int TextEdit::get_first_non_whitespace_column(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);

	int col = 0;
	while (col < text[p_line].length() && is_whitespace(text[p_line][col])) {
		col++;
	}
	return col;
}

int TextEdit::get_last_unhidden_line() const
{
	// Returns the last line in the text that is not hidden.
	if (!_is_hiding_enabled()) {
		return text.size() - 1;
	}

	int last_line;
	for (last_line = text.size() - 1; last_line > 0; last_line--) {
		if (!_is_line_hidden(last_line)) {
			break;
		}
	}
	return last_line;
}

int TextEdit::get_next_visible_line_offset_from(int p_line_from, int p_visible_amount) const
{
	// Returns the number of lines (hidden and unhidden) from p_line_from to (p_line_from +
	// visible_amount of unhidden lines).
	ERR_FAIL_INDEX_V(p_line_from, text.size(), Math::abs(p_visible_amount));

	if (!_is_hiding_enabled()) {
		return Math::abs(p_visible_amount);
	}

	int num_visible = 0;
	int num_total = 0;
	if (p_visible_amount >= 0) {
		for (int i = p_line_from; i < text.size(); i++) {
			num_total++;
			if (!_is_line_hidden(i)) {
				num_visible++;
			}
			if (num_visible >= p_visible_amount) {
				break;
			}
		}
	}
	else {
		p_visible_amount = Math::abs(p_visible_amount);
		for (int i = p_line_from; i >= 0; i--) {
			num_total++;
			if (!_is_line_hidden(i)) {
				num_visible++;
			}
			if (num_visible >= p_visible_amount) {
				break;
			}
		}
	}
	return num_total;
}

Point2i TextEdit::get_next_visible_line_index_offset_from(
	int p_line_from, int p_wrap_index_from, int p_visible_amount) const
{
	// Returns the number of lines (hidden and unhidden) from (p_line_from + p_wrap_index_from) row
	// to (p_line_from + visible_amount of unhidden and wrapped rows). Wrap index is set to the wrap
	// index of the last line.
	int wrap_index = 0;
	ERR_FAIL_INDEX_V(p_line_from, text.size(), Point2i(Math::abs(p_visible_amount), 0));

	if (!_is_hiding_enabled() && get_line_wrapping_mode() == LineWrappingMode::LINE_WRAPPING_NONE) {
		return Point2i(Math::abs(p_visible_amount), 0);
	}

	int num_visible = 0;
	int num_total = 0;
	if (p_visible_amount == 0) {
		num_total = 0;
		wrap_index = 0;
	}
	else if (p_visible_amount > 0) {
		int i;
		num_visible -= p_wrap_index_from;
		for (i = p_line_from; i < text.size(); i++) {
			num_total++;
			if (!_is_line_hidden(i)) {
				num_visible++;
				num_visible += get_line_wrap_count(i);
			}
			if (num_visible >= p_visible_amount) {
				break;
			}
		}
		wrap_index =
			get_line_wrap_count(MIN(i, text.size() - 1)) - MAX(0, num_visible - p_visible_amount);

		// If we are a hidden line, then we are the last line as we cannot reach "p_visible_amount".
		// This means we need to backtrack to get last visible line.
		// Currently, line 0 cannot be hidden so this should always be valid.
		int line = (p_line_from + num_total) - 1;
		if (_is_line_hidden(line)) {
			Point2i backtrack = get_next_visible_line_index_offset_from(line, 0, -1);
			num_total = num_total - (backtrack.x - 1);
			wrap_index = backtrack.y;
		}
	}
	else {
		p_visible_amount = Math::abs(p_visible_amount);
		int i;
		num_visible -= get_line_wrap_count(p_line_from) - p_wrap_index_from;
		for (i = p_line_from; i >= 0; i--) {
			num_total++;
			if (!_is_line_hidden(i)) {
				num_visible++;
				num_visible += get_line_wrap_count(i);
			}
			if (num_visible >= p_visible_amount) {
				break;
			}
		}
		wrap_index = MAX(0, num_visible - p_visible_amount);
	}
	wrap_index = MAX(wrap_index, 0);
	return Point2i(num_total, wrap_index);
}

void TextEdit::copy(int p_caret) { _copy_internal(p_caret); }

PopupMenu* TextEdit::get_menu() const
{
	if (!menu) {
		const_cast<TextEdit*>(this)->_generate_context_menu();
	}
	return menu;
}

bool TextEdit::is_menu_visible() const { return menu && menu->is_visible(); }

void TextEdit::menu_option(int p_option)
{
	switch (p_option) {
	case MENU_COPY: {
		copy();
	} break;
	case MENU_CLEAR: {
		if (editable) {
			clear();
		}
	} break;
	case MENU_SELECT_ALL: {
		select_all();
	} break;
	case MENU_UNDO: {
		undo();
	} break;
	case MENU_REDO: {
		redo();
	} break;
	case MENU_DIR_INHERITED: {
		set_text_direction(TEXT_DIRECTION_INHERITED);
	} break;
	case MENU_DIR_AUTO: {
		set_text_direction(TEXT_DIRECTION_AUTO);
	} break;
	case MENU_DIR_LTR: {
		set_text_direction(TEXT_DIRECTION_LTR);
	} break;
	case MENU_DIR_RTL: {
		set_text_direction(TEXT_DIRECTION_RTL);
	} break;
	case MENU_DISPLAY_UCC: {
		set_draw_control_chars(!get_draw_control_chars());
	} break;
	case MENU_EMOJI_AND_SYMBOL: {
		show_emoji_and_symbol_picker();
	} break;
	}
}

void TextEdit::start_action(EditAction p_action)
{
	if (current_action != p_action) {
		if (current_action != EditAction::ACTION_NONE) {
			in_action = false;
			pending_action_end = false;
			end_complex_operation();
		}

		if (p_action != EditAction::ACTION_NONE) {
			in_action = true;
			begin_complex_operation();
		}
	}
	else if (current_action != EditAction::ACTION_NONE) {
		pending_action_end = false;
	}
	current_action = p_action;
}

void TextEdit::end_action()
{
	if (current_action != EditAction::ACTION_NONE) {
		pending_action_end = true;
		queue_accessibility_update();
	}
}

TextEdit::EditAction TextEdit::get_current_action() const { return current_action; }

void TextEdit::begin_complex_operation()
{
	_push_current_op();
	if (complex_operation_count == 0) {
		next_operation_is_complex = true;
		tuple_get<0>(current_op) = carets;
	}
	complex_operation_count++;
}

void TextEdit::end_complex_operation()
{
	_push_current_op();

	queue_accessibility_update();

	complex_operation_count = MAX(complex_operation_count - 1, 0);
	if (complex_operation_count > 0) {
		return;
	}
	if (undo_stack.is_empty()) {
		return;
	}

	tuple_get<1>(undo_stack.back()->get()) = carets;
	if (tuple_get<10>(undo_stack.back()->get())) {
		tuple_get<10>(undo_stack.back()->get()) = false;
		return;
	}

	tuple_get<11>(undo_stack.back()->get()) = true;
}

bool TextEdit::has_undo() const
{
	if (undo_stack_pos == nullptr) {
		int pending = tuple_get<2>(current_op) == TEXT_OP_NONE ? 0 : 1;
		return undo_stack.size() + pending > 0;
	}
	return undo_stack_pos != undo_stack.front();
}

bool TextEdit::has_redo() const { return undo_stack_pos != nullptr; }

void TextEdit::deselect(int p_caret) {}

void TextEdit::undo()
{
	if (!editable) {
		return;
	}

	if (in_action) {
		pending_action_end = true;
	}
	_push_current_op();

	if (undo_stack_pos == nullptr) {
		if (undo_stack.is_empty()) {
			return; // Nothing to undo.
		}

		undo_stack_pos = undo_stack.back();

	}
	else if (undo_stack_pos == undo_stack.front()) {
		return; // At the bottom of the undo stack.
	}
	else {
		undo_stack_pos = undo_stack_pos->prev();
	}

	deselect();

	TextOperation op = undo_stack_pos->get();
	_do_text_op(op, true);

	tuple_get<9>(current_op) = tuple_get<8>(op);
	if (tuple_get<11>(undo_stack_pos->get())) {
		// This was part of a complex operation, undo until the chain forward at the start of the
		// complex operation.
		while (true) {
			ERR_BREAK(!undo_stack_pos->prev());
			undo_stack_pos = undo_stack_pos->prev();
			op = undo_stack_pos->get();
			_do_text_op(op, true);
			tuple_get<9>(current_op) = tuple_get<8>(op);
			if (tuple_get<10>(undo_stack_pos->get())) {
				break;
			}
		}
	}

	_update_scrollbars();
	bool dirty_carets = get_caret_count() != tuple_get<0>(undo_stack_pos->get()).size();
	if (!dirty_carets) {
		for (int i = 0; i < get_caret_count(); i++) {
			if (tuple_get<9>(carets[i]) != tuple_get<9>(tuple_get<0>(undo_stack_pos->get())[i]) ||
				tuple_get<10>(carets[i]) != tuple_get<10>(tuple_get<0>(undo_stack_pos->get())[i])) {
				dirty_carets = true;
				break;
			}
		}
	}

	carets = tuple_get<0>(undo_stack_pos->get());

	_unhide_carets();

	if (dirty_carets) {
		_caret_changed();
		_selection_changed();
	}
	adjust_viewport_to_caret();
	queue_accessibility_update();
}

void TextEdit::redo()
{
	if (!editable) {
		return;
	}

	if (in_action) {
		pending_action_end = true;
	}
	_push_current_op();

	if (!has_redo()) {
		return;
	}

	deselect();

	TextOperation op = undo_stack_pos->get();
	_do_text_op(op, false);
	tuple_get<9>(current_op) = tuple_get<9>(op);
	if (tuple_get<10>(undo_stack_pos->get())) {
		// This was part of a complex operation, redo until the chain backward at the end of the
		// complex operation.
		while (true) {
			ERR_BREAK(!undo_stack_pos->next());
			undo_stack_pos = undo_stack_pos->next();
			op = undo_stack_pos->get();
			_do_text_op(op, false);
			tuple_get<9>(current_op) = tuple_get<9>(op);
			if (tuple_get<11>(undo_stack_pos->get())) {
				break;
			}
		}
	}

	_update_scrollbars();
	bool dirty_carets = get_caret_count() != tuple_get<1>(undo_stack_pos->get()).size();
	if (!dirty_carets) {
		for (int i = 0; i < get_caret_count(); i++) {
			if (tuple_get<9>(carets[i]) != tuple_get<9>(tuple_get<1>(undo_stack_pos->get())[i]) ||
				tuple_get<10>(carets[i]) != tuple_get<10>(tuple_get<1>(undo_stack_pos->get())[i])) {
				dirty_carets = true;
				break;
			}
		}
	}

	carets = tuple_get<1>(undo_stack_pos->get());
	undo_stack_pos = undo_stack_pos->next();

	_unhide_carets();

	if (dirty_carets) {
		_caret_changed();
		_selection_changed();
	}
	adjust_viewport_to_caret();
	queue_accessibility_update();
}

void TextEdit::clear_undo_history()
{
	saved_version = 0;
	tuple_get<2>(current_op) = TEXT_OP_NONE;
	undo_stack_pos = nullptr;
	undo_stack.clear();
}

bool TextEdit::is_insert_text_operation() const
{
	return (tuple_get<2>(current_op) == TEXT_OP_INSERT ||
			current_action == EditAction::ACTION_TYPING);
}

void TextEdit::tag_saved_version() { saved_version = get_version(); }

uint32_t TextEdit::get_version() const { return tuple_get<9>(current_op); }

uint32_t TextEdit::get_saved_version() const { return saved_version; }

void TextEdit::set_search_text(const String& p_search_text) { search_text = p_search_text; }

void TextEdit::set_search_flags(uint32_t p_flags) { search_flags = p_flags; }

Point2i TextEdit::search(
	const String& p_key, uint32_t p_search_flags, int p_from_line, int p_from_column) const
{
	if (p_key.is_empty()) {
		return Point2(-1, -1);
	}
	ERR_FAIL_INDEX_V(p_from_line, text.size(), Point2i(-1, -1));
	ERR_FAIL_INDEX_V(p_from_column, text[p_from_line].length() + 1, Point2i(-1, -1));

	const bool key_start_is_symbol = is_symbol(p_key[0]);
	const bool key_end_is_symbol = is_symbol(p_key[p_key.length() - 1]);

	// Search the whole document, starting from the current line.
	// We'll auto-wrap through the start / end to search every line.
	int current_line = p_from_line;
	int current_column = p_from_column;

	if (p_search_flags & SEARCH_BACKWARDS) {
		// `rfind` requires the from index to be within the bounds of the last possible match
		// position.
		current_column = MIN(current_column, text[p_from_line].length() - p_key.length());
	}

	// + 1 because we'll search p_from_line twice - starting from p_from_column, and then again at
	// the very end.
	for (int i = 0; i < text.size() + 1; i++) {
		const String& text_line = text[current_line];

		// Search the current line as often as necessary.
		while (true) {
			if (p_search_flags & SEARCH_BACKWARDS) {
				current_column = (p_search_flags & SEARCH_MATCH_CASE)
									 ? text_line.rfind(p_key, current_column)
									 : text_line.rfindn(p_key, current_column);
			}
			else {
				current_column = (p_search_flags & SEARCH_MATCH_CASE)
									 ? text_line.find(p_key, current_column)
									 : text_line.findn(p_key, current_column);
			}

			if (current_column == -1) {
				break; // Nothing else found on the current line.
			}

			bool is_match = true;

			if (p_search_flags & SEARCH_WHOLE_WORDS) {
				// Validate for whole words.
				if (!key_start_is_symbol && current_column > 0 &&
					!is_symbol(text_line[current_column - 1])) {
					is_match = false;
				}
				else if (!key_end_is_symbol &&
						   current_column + p_key.length() < text_line.length() &&
						   !is_symbol(text_line[current_column + p_key.length()])) {
					is_match = false;
				}
			}

			if (is_match) {
				// Found the string!
				return Point2i(current_column, current_line);
			}

			// Advance past the current occurrence.
			current_column += p_search_flags & SEARCH_BACKWARDS ? -1 : 1;
		}

		// Prepare for next iteration.
		if (p_search_flags & SEARCH_BACKWARDS) {
			current_column = -1;
			current_line--;
			if (current_line < 0) {
				// Searched the whole document backwards; wrap to end.
				current_line = text.size() - 1;
			}
		}
		else {
			current_line++;
			current_column = 0;
			if (current_line == text.size()) {
				// Searched the whole document forwards; wrap to start.
				current_line = 0;
			}
		}
	}

	// Nothing found!
	return Point2i(-1, -1);
}

Point2 TextEdit::get_local_mouse_pos() const
{
	Point2 mp = get_local_mouse_position();
	if (is_layout_rtl()) {
		mp.x = get_size().width - mp.x;
	}
	return mp;
}

String TextEdit::get_word_at_pos(const Vector2& p_pos) const
{
	Point2i pos = get_line_column_at_pos(p_pos, false, false);
	int line = pos.y;
	int col = pos.x;
	return get_word(line, col);
}

String TextEdit::get_word(int p_line, int p_column) const
{
	if (p_line < 0 || p_column < 0) {
		return String();
	}
	ERR_FAIL_INDEX_V(p_line, text.size(), String());

	const String& text_line = text.get_text_with_ime(p_line);
	if (text_line.is_empty()) {
		return String();
	}
	ERR_FAIL_INDEX_V(p_column, text_line.size() + 1, String());

	const PackedInt32Array words =
		TS->shaped_text_get_word_breaks(text.get_line_data(p_line)->get_rid());
	for (int i = 0; i < words.size(); i = i + 2) {
		if (words[i] <= p_column && words[i + 1] >= p_column) {
			return text_line.substr(words[i], words[i + 1] - words[i]);
		}
	}
	return String();
}

Point2i TextEdit::get_line_column_at_pos(
	const Point2i& p_pos, bool p_clamp_line, bool p_clamp_column) const
{
	Ref<StyleBox> style = _get_current_stylebox();
	float rows = p_pos.y - style->get_margin(SIDE_TOP);
	rows /= get_line_height();
	rows += _get_v_scroll_offset();
	int first_vis_line = get_first_visible_line();
	int row = first_vis_line + Math::floor(rows);
	int wrap_index = 0;

	if (get_line_wrapping_mode() != LineWrappingMode::LINE_WRAPPING_NONE || _is_hiding_enabled()) {
		Point2i f_ofs = get_next_visible_line_index_offset_from(
			first_vis_line, first_visible_line_wrap_ofs, rows + (1 * SIGN(rows)));
		wrap_index = f_ofs.y;

		if (rows < 0) {
			row = first_vis_line - (f_ofs.x - 1);
		}
		else {
			row = first_vis_line + (f_ofs.x - 1);
		}
	}

	row = CLAMP(row, 0, text.size() - 1);

	int visible_lines = get_visible_line_count_in_range(first_vis_line, row);
	if (rows > visible_lines) {
		if (p_clamp_line) {
			return Point2i(text[row].length(), row);
		}
		return Point2i(-1, -1);
	}
	int colx =
		p_pos.x - (Math::ceil(style->get_margin(SIDE_LEFT)) + gutters_width + gutter_padding);
	colx += first_visible_col;

	RID text_rid = text.get_line_data(row)->get_line_rid(wrap_index);

	bool rtl = is_layout_rtl();
	const float wrap_indent = _get_wrap_indent_offset(row, wrap_index, rtl);

	if (rtl) {
		colx = TS->shaped_text_get_size(text_rid).x - colx + wrap_indent;
	}
	else {
		colx -= wrap_indent;
	}

	if (!p_clamp_column && (colx < 0 || colx > TS->shaped_text_get_size(text_rid).x)) {
		return Point2i(-1, -1);
	}

	int col = TS->shaped_text_hit_test_position(text_rid, colx);
	if (col == -1) {
		return Point2i(-1, -1);
	}
	if (!caret_mid_grapheme_enabled) {
		col = TS->shaped_text_closest_character_pos(text_rid, col);
	}

	return Point2i(col, row);
}

Point2i TextEdit::get_pos_at_line_column(int p_line, int p_column) const
{
	Rect2i rect = get_rect_at_line_column(p_line, p_column);
	return rect.position.x == -1 ? rect.position : rect.position + Vector2i(0, get_line_height());
}

Rect2i TextEdit::get_rect_at_line_column(int p_line, int p_column) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), Rect2i(-1, -1, 0, 0));
	ERR_FAIL_COND_V(p_column < 0, Rect2i(-1, -1, 0, 0));
	ERR_FAIL_COND_V(p_column > text[p_line].length(), Rect2i(-1, -1, 0, 0));

	if (text.size() == 1 && text[0].is_empty()) {
		// The TextEdit is empty.
		return Rect2i();
	}

	return Rect2i(-1, -1, 0, 0);
}

int TextEdit::get_line_start_margin() const
{
	return Math::ceil(_get_current_stylebox()->get_margin(SIDE_LEFT));
}

int TextEdit::get_minimap_line_at_pos(const Point2i& p_pos) const
{
	float rows = p_pos.y - _get_current_stylebox()->get_margin(SIDE_TOP);
	rows /= (minimap_char_size.y + minimap_line_spacing);
	rows += _get_v_scroll_offset();

	// Calculate visible lines.
	int minimap_visible_lines = get_minimap_visible_lines();
	int visible_rows = get_visible_line_count() + 1;
	int first_vis_line = get_first_visible_line() - 1;
	int draw_amount = visible_rows + 1;
	draw_amount += get_line_wrap_count(first_vis_line + 1);
	int minimap_line_height = (minimap_char_size.y + minimap_line_spacing);

	// Calculate viewport size and y offset.
	int viewport_height = (draw_amount - 1) * minimap_line_height;
	int control_height = _get_control_height() - viewport_height;
	int viewport_offset_y =
		std::round(get_scroll_pos_for_line(first_vis_line + 1) * control_height) /
		((v_scroll->get_max() <= minimap_visible_lines) ? (minimap_visible_lines - draw_amount)
														: (v_scroll->get_max() - draw_amount));

	// Calculate the first line.
	int num_lines_before = std::round((viewport_offset_y) / minimap_line_height);
	int minimap_line = (v_scroll->get_max() <= minimap_visible_lines) ? -1 : first_vis_line;
	if (first_vis_line > 0 && minimap_line >= 0) {
		minimap_line -=
			get_next_visible_line_index_offset_from(first_vis_line, 0, -num_lines_before).x;
		minimap_line -= (minimap_line > 0 && smooth_scroll_enabled ? 1 : 0);
	}

	if (minimap_line < 0) {
		minimap_line = 0;
	}

	int row = minimap_line + Math::floor(rows);
	if (get_line_wrapping_mode() != LineWrappingMode::LINE_WRAPPING_NONE || _is_hiding_enabled()) {
		int f_ofs = get_next_visible_line_index_offset_from(
						minimap_line, first_visible_line_wrap_ofs, rows + (1 * SIGN(rows)))
						.x -
					1;
		if (rows < 0) {
			row = minimap_line - f_ofs;
		}
		else {
			row = minimap_line + f_ofs;
		}
	}

	row = CLAMP(row, 0, text.size() - 1);

	return row;
}

bool TextEdit::is_dragging_cursor() const { return dragging_selection || dragging_minimap; }

bool TextEdit::is_mouse_over_selection(bool p_edges, int p_caret) const
{
	Point2i pos = get_line_column_at_pos(get_local_mouse_pos());
	int line = pos.y;
	int column = pos.x;

	if ((p_caret == -1 && get_selection_at_line_column(line, column, p_edges) != -1) ||
		(p_caret != -1 && _selection_contains(p_caret, line, column, p_edges))) {
		return true;
	}
	return false;
}

TextEdit::CaretType TextEdit::get_caret_type() const { return caret_type; }

bool TextEdit::is_caret_blink_enabled() const { return caret_blink_enabled; }

float TextEdit::get_caret_blink_interval() const { return caret_blink_timer->get_wait_time(); }

bool TextEdit::is_drawing_caret_when_editable_disabled() const
{
	return draw_caret_when_editable_disabled;
}

void TextEdit::set_move_caret_on_right_click_enabled(bool p_enabled)
{
	move_caret_on_right_click = p_enabled;
}

bool TextEdit::is_move_caret_on_right_click_enabled() const { return move_caret_on_right_click; }

void TextEdit::set_caret_mid_grapheme_enabled(bool p_enabled)
{
	caret_mid_grapheme_enabled = p_enabled;
}

bool TextEdit::is_caret_mid_grapheme_enabled() const { return caret_mid_grapheme_enabled; }

void TextEdit::set_multiple_carets_enabled(bool p_enabled)
{
	multi_carets_enabled = p_enabled;
	if (!multi_carets_enabled) {
		remove_secondary_carets();
		multicaret_edit_count = 0;
		multicaret_edit_ignore_carets.clear();
		multicaret_edit_merge_queued = false;
	}
}

bool TextEdit::is_multiple_carets_enabled() const { return multi_carets_enabled; }

int TextEdit::add_caret(int p_line, int p_column)
{
	if (!multi_carets_enabled) {
		return -1;
	}
	_cancel_drag_and_drop_text();

	p_line = CLAMP(p_line, 0, text.size() - 1);
	p_column = CLAMP(p_column, 0, get_line(p_line).length());

	if (!is_in_mulitcaret_edit()) {
		// Carets cannot overlap.
		if (get_selection_at_line_column(p_line, p_column, true, false) != -1) {
			return -1;
		}
	}

	carets.push_back(Caret());
	int new_index = carets.size() - 1;
	set_caret_line(p_line, false, false, -1, new_index);
	set_caret_column(p_column, false, new_index);
	_caret_changed(new_index);

	if (is_in_mulitcaret_edit()) {
		multicaret_edit_ignore_carets.insert(new_index);
		merge_overlapping_carets();
	}
	return new_index;
}

void TextEdit::remove_caret(int p_caret)
{
	ERR_FAIL_COND_MSG(carets.size() <= 1, "The main caret should not be removed.");
	ERR_FAIL_INDEX(p_caret, carets.size());

	_caret_changed(p_caret);
	carets.remove_at(p_caret);

	if (drag_caret_index >= 0) {
		if (p_caret == drag_caret_index) {
			drag_caret_index = -1;
		}
		else if (p_caret < drag_caret_index) {
			drag_caret_index -= 1;
		}
	}
}

void TextEdit::remove_drag_caret()
{
	if (drag_caret_index >= 0) {
		if (drag_caret_index < carets.size()) {
			remove_caret(drag_caret_index);
		}
		drag_caret_index = -1;
	}
}

void TextEdit::remove_secondary_carets()
{
	if (carets.size() == 1) {
		return;
	}

	_caret_changed();
	carets.resize(1);

	if (drag_caret_index >= 0) {
		drag_caret_index = -1;
	}
	queue_accessibility_update();
}

int TextEdit::get_caret_count() const
{
	// Don't include drag caret.
	if (drag_caret_index >= 0) {
		return carets.size() - 1;
	}
	return carets.size();
}

void TextEdit::add_caret_at_carets(bool p_below)
{
	if (!multi_carets_enabled) {
		return;
	}
	const int last_line_max_wrap = get_line_wrap_count(text.size() - 1);

	set_selection_mode(SELECTION_MODE_NONE);

	begin_multicaret_edit();
	int view_target_caret = -1;
	int view_line = p_below ? -1 : INT_MAX;
	int num_carets = get_caret_count();
	for (int i = 0; i < num_carets; i++) {
		const int caret_line = get_caret_line(i);
		const int caret_column = get_caret_column(i);
		bool is_selected =
			has_selection(i) || tuple_get<8>(carets[i]) != tuple_get<3>(carets[i]);
		const int selection_origin_line = get_selection_origin_line(i);
		const int selection_origin_column = get_selection_origin_column(i);
		const int caret_wrap_index = get_caret_wrap_index(i);
		const int selection_origin_wrap_index =
			!is_selected
				? -1
				: get_line_wrap_index_at_column(selection_origin_line, selection_origin_column);

		if (caret_line == 0 && !p_below &&
			(caret_wrap_index == 0 || selection_origin_wrap_index == 0)) {
			// Can't add above the first line.
			continue;
		}
		if (caret_line == text.size() - 1 && p_below &&
			(caret_wrap_index == last_line_max_wrap ||
				selection_origin_wrap_index == last_line_max_wrap)) {
			// Can't add below the last line.
			continue;
		}

		// Add a new caret.
		int new_caret_index = add_caret(caret_line, caret_column);
		ERR_FAIL_COND_MSG(new_caret_index < 0, "Failed to add a caret.");

		// Copy the selection origin and last fit.
		set_selection_origin_line(selection_origin_line, true, -1, new_caret_index);
		set_selection_origin_column(selection_origin_column, new_caret_index);
		tuple_get<8>(carets.write[new_caret_index]) = tuple_get<8>(carets[i]);
		tuple_get<3>(carets.write[new_caret_index]) =
			tuple_get<3>(carets[i]);

		// Move the caret up or down one visible line.
		if (!p_below) {
			// Move caret up.
			if (caret_wrap_index > 0) {
				set_caret_line(caret_line, false, false, caret_wrap_index - 1, new_caret_index);
			}
			else {
				int new_line = caret_line - get_next_visible_line_offset_from(caret_line - 1, -1);
				if (is_line_wrapped(new_line)) {
					set_caret_line(
						new_line, false, false, get_line_wrap_count(new_line), new_caret_index);
				}
				else {
					set_caret_line(new_line, false, false, 0, new_caret_index);
				}
			}
			// Move selection origin up.
			if (is_selected) {
				if (selection_origin_wrap_index > 0) {
					set_selection_origin_line(
						caret_line, false, selection_origin_wrap_index - 1, new_caret_index);
				}
				else {
					int new_line = selection_origin_line -
								   get_next_visible_line_offset_from(selection_origin_line - 1, -1);
					if (is_line_wrapped(new_line)) {
						set_selection_origin_line(
							new_line, false, get_line_wrap_count(new_line), new_caret_index);
					}
					else {
						set_selection_origin_line(new_line, false, 0, new_caret_index);
					}
				}
			}
			if (get_caret_line(new_caret_index) < view_line) {
				view_line = get_caret_line(new_caret_index);
				view_target_caret = new_caret_index;
			}
		}
		else {
			// Move caret down.
			if (caret_wrap_index < get_line_wrap_count(caret_line)) {
				set_caret_line(caret_line, false, false, caret_wrap_index + 1, new_caret_index);
			}
			else {
				int new_line = caret_line + get_next_visible_line_offset_from(
												CLAMP(caret_line + 1, 0, text.size() - 1), 1);
				set_caret_line(new_line, false, false, 0, new_caret_index);
			}
			// Move selection origin down.
			if (is_selected) {
				if (selection_origin_wrap_index < get_line_wrap_count(selection_origin_line)) {
					set_selection_origin_line(selection_origin_line, false,
						selection_origin_wrap_index + 1, new_caret_index);
				}
				else {
					int new_line = selection_origin_line +
								   get_next_visible_line_offset_from(
									   CLAMP(selection_origin_line + 1, 0, text.size() - 1), 1);
					set_selection_origin_line(new_line, false, 0, new_caret_index);
				}
			}
			if (get_caret_line(new_caret_index) > view_line) {
				view_line = get_caret_line(new_caret_index);
				view_target_caret = new_caret_index;
			}
		}
		if (is_selected) {
			// Make sure selection is active.
			select(get_selection_origin_line(new_caret_index),
				get_selection_origin_column(new_caret_index), get_caret_line(new_caret_index),
				get_caret_column(new_caret_index), new_caret_index);
			tuple_get<8>(carets.write[new_caret_index]) = tuple_get<8>(carets[i]);
			tuple_get<3>(carets.write[new_caret_index]) =
				tuple_get<3>(carets[i]);
		}

		bool check_edges = !has_selection(0) || !has_selection(new_caret_index);
		bool will_merge_with_main_caret =
			_selection_contains(0, get_caret_line(new_caret_index),
				get_caret_column(new_caret_index), check_edges, false) ||
			_selection_contains(
				new_caret_index, get_caret_line(0), get_caret_column(0), check_edges, false);
		if (will_merge_with_main_caret) {
			// Move next to the main caret so it stays the main caret after merging.
			Caret new_caret = carets[new_caret_index];
			carets.remove_at(new_caret_index);
			carets.insert(0, new_caret);
			i++;
			num_carets += 1;
		}
	}

	// Show the topmost caret if added above or bottommost caret if added below.
	if (view_target_caret >= 0 && view_target_caret < get_caret_count()) {
		adjust_viewport_to_caret(view_target_caret);
	}

	merge_overlapping_carets();
	end_multicaret_edit();
}

Vector<int> TextEdit::get_sorted_carets(bool p_include_ignored_carets) const
{
	// Returns caret indexes sorted by selection start or caret position from top to bottom of text.
	Vector<Vector3i> caret_line_col_indexes;
	for (int i = 0; i < get_caret_count(); i++) {
		if (!p_include_ignored_carets && multicaret_edit_ignore_caret(i)) {
			continue;
		}
		caret_line_col_indexes.push_back(
			Vector3i(get_selection_from_column(i), get_selection_from_line(i), i));
	}
	auto caret_cmp = [](const Vector3i& a, const Vector3i& b) { return a.y == b.y ? (a.x < b.x) : (a.y < b.y); };
	caret_line_col_indexes.sort_custom<decltype(caret_cmp)>(caret_cmp);
	Vector<int> sorted;
	sorted.resize(caret_line_col_indexes.size());
	for (int i = 0; i < caret_line_col_indexes.size(); i++) {
		sorted.set(i, caret_line_col_indexes[i].z);
	}
	return sorted;
}

void TextEdit::collapse_carets(
	int p_from_line, int p_from_column, int p_to_line, int p_to_column, bool p_inclusive)
{
	// Collapse carets in the selected range to the from position.

	// Clamp the collapse target position.

	int collapse_line = CLAMP(p_from_line, 0, text.size() - 1);
	int collapse_column = CLAMP(p_from_column, 0, text[collapse_line].length());

	// Swap the lines if they are in the wrong order.
	if (p_from_line > p_to_line) {
		SWAP(p_from_line, p_to_line);
		SWAP(p_from_column, p_to_column);
	}
	if (p_from_line == p_to_line && p_from_column > p_to_column) {
		SWAP(p_from_column, p_to_column);
	}
	bool any_collapsed = false;

	// Intentionally includes carets in the multicaret_edit_ignore list so that they are moved
	// together.
	for (int i = 0; i < get_caret_count(); i++) {
		bool is_caret_in = _is_line_col_in_range(get_caret_line(i), get_caret_column(i),
			p_from_line, p_from_column, p_to_line, p_to_column, p_inclusive);
		if (!has_selection(i)) {
			if (is_caret_in) {
				// Caret was in the collapsed area.
				set_caret_line(collapse_line, false, true, -1, i);
				set_caret_column(collapse_column, false, i);
				if (is_in_mulitcaret_edit() && get_caret_count() > 1) {
					multicaret_edit_ignore_carets.insert(i);
				}
				any_collapsed = true;
			}
		}
		else {
			bool is_origin_in =
				_is_line_col_in_range(get_selection_origin_line(i), get_selection_origin_column(i),
					p_from_line, p_from_column, p_to_line, p_to_column, p_inclusive);

			if (is_caret_in && is_origin_in) {
				// Selection was completely encapsulated.
				deselect(i);
				set_caret_line(collapse_line, false, true, -1, i);
				set_caret_column(collapse_column, false, i);
				if (is_in_mulitcaret_edit() && get_caret_count() > 1) {
					multicaret_edit_ignore_carets.insert(i);
				}
				any_collapsed = true;
			}
			else if (is_caret_in) {
				// Only caret was inside.
				set_caret_line(collapse_line, false, true, -1, i);
				set_caret_column(collapse_column, false, i);
				any_collapsed = true;
			}
			else if (is_origin_in) {
				// Only selection origin was inside.
				set_selection_origin_line(collapse_line, true, -1, i);
				set_selection_origin_column(collapse_column, i);
				any_collapsed = true;
			}
		}
		if (!p_inclusive && !any_collapsed) {
			if ((get_caret_line(i) == collapse_line && get_caret_column(i) == collapse_column) ||
				(get_selection_origin_line(i) == collapse_line &&
					get_selection_origin_column(i) == collapse_column)) {
				// Make sure to queue a merge, even if we didn't include it.
				any_collapsed = true;
			}
		}
	}
	if (any_collapsed) {
		merge_overlapping_carets();
	}
}

void TextEdit::merge_overlapping_carets()
{
	if (is_in_mulitcaret_edit()) {
		// Queue merge to be performed the end of the multicaret edit.
		multicaret_edit_merge_queued = true;
		return;
	}

	multicaret_edit_merge_queued = false;
	multicaret_edit_ignore_carets.clear();

	if (get_caret_count() == 1) {
		return;
	}

	Vector<int> sorted_carets = get_sorted_carets(true);
	for (int i = 0; i < sorted_carets.size() - 1; i++) {
		int first_caret = sorted_carets[i];
		int second_caret = sorted_carets[i + 1];

		bool merge_carets;
		if (!has_selection(first_caret) || !has_selection(second_caret)) {
			// Merge if touching.
			merge_carets =
				get_selection_from_line(second_caret) < get_selection_to_line(first_caret) ||
				(get_selection_from_line(second_caret) == get_selection_to_line(first_caret) &&
					get_selection_from_column(second_caret) <=
						get_selection_to_column(first_caret));
		}
		else {
			// Merge two selections if overlapping.
			merge_carets =
				get_selection_from_line(second_caret) < get_selection_to_line(first_caret) ||
				(get_selection_from_line(second_caret) == get_selection_to_line(first_caret) &&
					get_selection_from_column(second_caret) < get_selection_to_column(first_caret));
		}

		if (!merge_carets) {
			continue;
		}

		// Save the newest one for Click + Drag.
		int caret_to_save = first_caret;
		int caret_to_remove = second_caret;
		if (first_caret < second_caret) {
			caret_to_save = second_caret;
			caret_to_remove = first_caret;
		}

		if (get_selection_from_line(caret_to_save) != get_selection_from_line(caret_to_remove) ||
			get_selection_to_line(caret_to_save) != get_selection_to_line(caret_to_remove) ||
			get_selection_from_column(caret_to_save) !=
				get_selection_from_column(caret_to_remove) ||
			get_selection_to_column(caret_to_save) != get_selection_to_column(caret_to_remove)) {
			// Selections are not the same, merge them into one bigger selection.
			int new_from_line = MIN(
				get_selection_from_line(caret_to_remove), get_selection_from_line(caret_to_save));
			int new_to_line =
				MAX(get_selection_to_line(caret_to_remove), get_selection_to_line(caret_to_save));
			int new_from_col;
			int new_to_col;
			if (get_selection_from_line(caret_to_remove) < get_selection_from_line(caret_to_save)) {
				new_from_col = get_selection_from_column(caret_to_remove);
			}
			else if (get_selection_from_line(caret_to_remove) >
					   get_selection_from_line(caret_to_save)) {
				new_from_col = get_selection_from_column(caret_to_save);
			}
			else {
				new_from_col = MIN(get_selection_from_column(caret_to_remove),
					get_selection_from_column(caret_to_save));
			}
			if (get_selection_to_line(caret_to_remove) < get_selection_to_line(caret_to_save)) {
				new_to_col = get_selection_to_column(caret_to_save);
			}
			else if (get_selection_to_line(caret_to_remove) >
					   get_selection_to_line(caret_to_save)) {
				new_to_col = get_selection_to_column(caret_to_remove);
			}
			else {
				new_to_col = MAX(get_selection_to_column(caret_to_remove),
					get_selection_to_column(caret_to_save));
			}

			// Use the direction from the last caret or the saved one.
			int caret_dir_to_copy;
			if (has_selection(caret_to_remove) && has_selection(caret_to_save)) {
				caret_dir_to_copy =
					caret_to_remove == get_caret_count() - 1 ? caret_to_remove : caret_to_save;
			}
			else {
				caret_dir_to_copy =
					!has_selection(caret_to_remove) ? caret_to_save : caret_to_remove;
			}

			if (is_caret_after_selection_origin(caret_dir_to_copy)) {
				select(new_from_line, new_from_col, new_to_line, new_to_col, caret_to_save);
			}
			else {
				select(new_to_line, new_to_col, new_from_line, new_from_col, caret_to_save);
			}
		}

		if (caret_to_save == 0) {
			adjust_viewport_to_caret(caret_to_save);
		}
		remove_caret(caret_to_remove);

		// Update the rest of the sorted list.
		for (int j = i; j < sorted_carets.size(); j++) {
			if (sorted_carets[j] > caret_to_remove) {
				// Shift the index since a caret before it was removed.
				sorted_carets.write[j] -= 1;
			}
		}
		// Remove the caret from the sorted array.
		sorted_carets.remove_at(caret_to_remove == first_caret ? i : i + 1);

		// Process the caret again, since it and the next caret might also overlap.
		i--;
	}
}

void TextEdit::select(
	int p_origin_line, int p_origin_column, int p_caret_line, int p_caret_column, int p_caret)
{
}

// Starts a multicaret edit operation. Call this before iterating over the carets and call
// [end_multicaret_edit] afterwards.
void TextEdit::begin_multicaret_edit()
{
	if (!multi_carets_enabled) {
		return;
	}
	multicaret_edit_count++;
}

void TextEdit::end_multicaret_edit()
{
	if (!multi_carets_enabled) {
		return;
	}
	if (multicaret_edit_count > 0) {
		multicaret_edit_count--;
	}
	if (multicaret_edit_count != 0) {
		return;
	}

	// This was the last multicaret edit operation.
	if (multicaret_edit_merge_queued) {
		merge_overlapping_carets();
	}
	multicaret_edit_ignore_carets.clear();
}

bool TextEdit::is_in_mulitcaret_edit() const { return multicaret_edit_count > 0; }

bool TextEdit::multicaret_edit_ignore_caret(int p_caret) const
{
	return multicaret_edit_ignore_carets.has(p_caret);
}

bool TextEdit::is_caret_visible(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), false);
	return tuple_get<7>(carets[p_caret]);
}

Point2 TextEdit::get_caret_draw_pos(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), Point2(0, 0));
	return tuple_get<6>(carets[p_caret]);
}

void TextEdit::set_caret_line(
	int p_line, bool p_adjust_viewport, bool p_can_be_hidden, int p_wrap_index, int p_caret)
{
	ERR_FAIL_INDEX(p_caret, carets.size());
	if (setting_caret_line) {
		return;
	}

	setting_caret_line = true;
	p_line = CLAMP(p_line, 0, text.size() - 1);

	if (!p_can_be_hidden) {
		if (_is_line_hidden(p_line)) {
			int move_down = get_next_visible_line_offset_from(p_line, 1) - 1;
			if (p_line + move_down <= text.size() - 1 && !_is_line_hidden(p_line + move_down)) {
				p_line += move_down;
			}
			else {
				int move_up = get_next_visible_line_offset_from(p_line, -1) - 1;
				if (p_line - move_up > 0 && !_is_line_hidden(p_line - move_up)) {
					p_line -= move_up;
				}
				else {
					WARN_PRINT("Caret set to hidden line " + itos(p_line) +
							   " and there are no nonhidden lines.");
				}
			}
		}
	}
	bool caret_moved = get_caret_line(p_caret) != p_line;
	tuple_get<9>(carets.write[p_caret]) = p_line;

	int n_col;
	if (p_wrap_index >= 0) {
		// Keep caret in same visual x position it was at previously.
		n_col = _get_char_pos_for_line(tuple_get<8>(carets[p_caret]), p_line, p_wrap_index);
		if (n_col != 0 && get_line_wrapping_mode() != LineWrappingMode::LINE_WRAPPING_NONE &&
			p_wrap_index < get_line_wrap_count(p_line)) {
			// Offset by one to not go past the end of the wrapped line.
			if (n_col >= text.get_line_wrap_ranges(p_line)[p_wrap_index].y) {
				n_col -= 1;
			}
		}
	}
	else {
		// Clamp the column.
		n_col = MIN(get_caret_column(p_caret), get_line(p_line).length());
	}
	caret_moved = (caret_moved || get_caret_column(p_caret) != n_col);
	tuple_get<10>(carets.write[p_caret]) = n_col;

	// Unselect if the caret moved to the selection origin.
	if (p_wrap_index >= 0 && has_selection(p_caret) &&
		get_caret_line(p_caret) == get_selection_origin_line(p_caret) &&
		get_caret_column(p_caret) == get_selection_origin_column(p_caret)) {
		deselect(p_caret);
	}

	if (is_inside_tree() && p_adjust_viewport) {
		adjust_viewport_to_caret(p_caret);
	}

	setting_caret_line = false;

	if (caret_moved) {
		_caret_changed(p_caret);
	}
	queue_accessibility_update();
}

int TextEdit::get_caret_line(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), 0);
	return tuple_get<9>(carets[p_caret]);
}

void TextEdit::set_caret_column(int p_column, bool p_adjust_viewport, int p_caret)
{
	ERR_FAIL_INDEX(p_caret, carets.size());

	p_column = CLAMP(p_column, 0, get_line(get_caret_line(p_caret)).length());

	bool caret_moved = get_caret_column(p_caret) != p_column;
	tuple_get<10>(carets.write[p_caret]) = p_column;

	tuple_get<8>(carets.write[p_caret]) = _get_column_x_offset_for_line(
		get_caret_column(p_caret), get_caret_line(p_caret), get_caret_column(p_caret));

	if (!has_selection(p_caret)) {
		// Set the selection origin last fit x to be the same, so we can tell if there was a
		// selection.
		tuple_get<3>(carets.write[p_caret]) = tuple_get<8>(carets[p_caret]);
	}

	// Unselect if the caret moved to the selection origin.
	if (has_selection(p_caret) && get_caret_line(p_caret) == get_selection_origin_line(p_caret) &&
		get_caret_column(p_caret) == get_selection_origin_column(p_caret)) {
		deselect(p_caret);
	}

	if (is_inside_tree() && p_adjust_viewport) {
		adjust_viewport_to_caret(p_caret);
	}

	if (caret_moved) {
		_caret_changed(p_caret);
	}
	queue_accessibility_update();
}

int TextEdit::get_caret_column(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), 0);
	return tuple_get<10>(carets[p_caret]);
}

int TextEdit::get_caret_wrap_index(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), 0);
	return get_line_wrap_index_at_column(get_caret_line(p_caret), get_caret_column(p_caret));
}

String TextEdit::get_word_under_caret(int p_caret) const
{
	ERR_FAIL_COND_V(p_caret >= carets.size() || p_caret < -1, "");

	StringBuilder selected_text;
	for (int c = 0; c < carets.size(); c++) {
		if (p_caret != -1 && p_caret != c) {
			continue;
		}

		PackedInt32Array words =
			TS->shaped_text_get_word_breaks(text.get_line_data(get_caret_line(c))->get_rid());
		for (int i = 0; i < words.size(); i = i + 2) {
			if (words[i] <= get_caret_column(c) && words[i + 1] >= get_caret_column(c)) {
				selected_text += text[get_caret_line(c)].substr(words[i], words[i + 1] - words[i]);
				if (p_caret == -1 && c != carets.size() - 1) {
					selected_text += "\n";
				}
			}
		}
	}
	return selected_text.as_string();
}

void TextEdit::set_selecting_enabled(bool p_enabled)
{
	if (selecting_enabled == p_enabled) {
		return;
	}

	selecting_enabled = p_enabled;

	if (!selecting_enabled) {
		deselect();
	}
}

bool TextEdit::is_selecting_enabled() const { return selecting_enabled; }

void TextEdit::set_deselect_on_focus_loss_enabled(bool p_enabled)
{
	if (deselect_on_focus_loss_enabled == p_enabled) {
		return;
	}

	deselect_on_focus_loss_enabled = p_enabled;
	if (p_enabled && has_selection() && !has_focus()) {
		deselect();
	}
}

bool TextEdit::is_deselect_on_focus_loss_enabled() const { return deselect_on_focus_loss_enabled; }

void TextEdit::set_drag_and_drop_selection_enabled(bool p_enabled)
{
	drag_and_drop_selection_enabled = p_enabled;
}

bool TextEdit::is_drag_and_drop_selection_enabled() const
{
	return drag_and_drop_selection_enabled;
}

void TextEdit::set_selection_mode(SelectionMode p_mode) { selecting_mode = p_mode; }

TextEdit::SelectionMode TextEdit::get_selection_mode() const { return selecting_mode; }

void TextEdit::select_all()
{
	_push_current_op();
	if (!selecting_enabled) {
		return;
	}

	if (text.size() == 1 && text[0].is_empty()) {
		return;
	}

	remove_secondary_carets();
	set_selection_mode(SelectionMode::SELECTION_MODE_SHIFT);
	select(0, 0, text.size() - 1, text[text.size() - 1].length());
}

void TextEdit::select_word_under_caret(int p_caret)
{
	ERR_FAIL_COND(p_caret >= carets.size() || p_caret < -1);

	_push_current_op();
	if (!selecting_enabled) {
		return;
	}

	if (text.size() == 1 && text[0].is_empty()) {
		return;
	}

	set_selection_mode(SELECTION_MODE_NONE);

	for (int c = 0; c < carets.size(); c++) {
		if (p_caret != -1 && p_caret != c) {
			continue;
		}

		if (has_selection(c)) {
			// Allow toggling selection by pressing the shortcut a second time.
			// This is also usable as a general-purpose "deselect" shortcut after
			// selecting anything.
			deselect(c);
			continue;
		}

		int begin = 0;
		int end = 0;
		const PackedInt32Array words =
			TS->shaped_text_get_word_breaks(text.get_line_data(get_caret_line(c))->get_rid());
		for (int i = 0; i < words.size(); i = i + 2) {
			if ((words[i] <= get_caret_column(c) && words[i + 1] >= get_caret_column(c)) ||
				(i == words.size() - 2 && get_caret_column(c) == words[i + 1])) {
				begin = words[i];
				end = words[i + 1];
				break;
			}
		}

		// No word found.
		if (begin == 0 && end == 0) {
			continue;
		}

		select(get_caret_line(c), begin, get_caret_line(c), end, c);
	}
	merge_overlapping_carets();
}

void TextEdit::add_selection_for_next_occurrence()
{
	if (!selecting_enabled || !is_multiple_carets_enabled()) {
		return;
	}

	if (text.size() == 1 && text[0].is_empty()) {
		return;
	}

	_push_current_op();
	// Always use the last caret, to correctly search for
	// the next occurrence that comes after this caret.
	int caret = get_caret_count() - 1;

	if (!has_selection(caret)) {
		select_word_under_caret(caret);
		return;
	}

	set_selection_mode(SELECTION_MODE_NONE);

	const String& highlighted_text = get_selected_text(caret);
	int column = get_selection_from_column(caret) + 1;
	int line = get_selection_from_line(caret);

	const Point2i next_occurrence = search(highlighted_text, SEARCH_MATCH_CASE, line, column);

	if (next_occurrence.x == -1 || next_occurrence.y == -1) {
		return;
	}

	int to_column = get_selection_to_column(caret) + 1;
	int end = next_occurrence.x + (to_column - column);
	int new_caret = add_caret(next_occurrence.y, end);

	if (new_caret != -1) {
		select(next_occurrence.y, next_occurrence.x, next_occurrence.y, end, new_caret);
		_unhide_carets();
		adjust_viewport_to_caret(new_caret);
		merge_overlapping_carets();
	}
}

void TextEdit::skip_selection_for_next_occurrence()
{
	if (!selecting_enabled) {
		return;
	}

	if (text.size() == 1 && text[0].is_empty()) {
		return;
	}

	set_selection_mode(SELECTION_MODE_NONE);

	// Always use the last caret, to correctly search for
	// the next occurrence that comes after this caret.
	int caret = get_caret_count() - 1;

	// Supports getting the text under caret without selecting it.
	// It allows to use this shortcut to simply jump to the next (under caret) word.
	// Due to const and &(reference) presence, ternary operator is a way to avoid errors and
	// warnings.
	const String& searched_text =
		has_selection(caret) ? get_selected_text(caret) : get_word_under_caret(caret);

	int column = get_selection_from_column(caret) + 1;
	int line = get_selection_from_line(caret);

	const Point2i next_occurrence = search(searched_text, SEARCH_MATCH_CASE, line, column);

	if (next_occurrence.x == -1 || next_occurrence.y == -1) {
		return;
	}

	int to_column = get_selection_to_column(caret) + 1;
	int end = next_occurrence.x + (to_column - column);
	int new_caret = add_caret(next_occurrence.y, end);

	if (new_caret != -1) {
		select(next_occurrence.y, next_occurrence.x, next_occurrence.y, end, new_caret);
		_unhide_carets();
		adjust_viewport_to_caret(new_caret);
		merge_overlapping_carets();
	}

	// Deselect word under previous caret.
	if (has_selection(caret)) {
		select_word_under_caret(caret);
	}

	// Remove previous caret.
	if (get_caret_count() > 1) {
		remove_caret(caret);
	}
}

bool TextEdit::has_selection(int p_caret) const
{
	ERR_FAIL_COND_V(p_caret >= carets.size() || p_caret < -1, false);
	if (p_caret >= 0) {
		return tuple_get<0>(carets[p_caret]);
	}
	for (int i = 0; i < carets.size(); i++) {
		if (tuple_get<0>(carets[i])) {
			return true;
		}
	}
	return false;
}

String TextEdit::get_selected_text(int p_caret)
{
	ERR_FAIL_COND_V(p_caret >= carets.size() || p_caret < -1, "");

	if (p_caret >= 0) {
		if (!has_selection(p_caret)) {
			return "";
		}
		return _base_get_text(get_selection_from_line(p_caret), get_selection_from_column(p_caret),
			get_selection_to_line(p_caret), get_selection_to_column(p_caret));
	}

	StringBuilder selected_text;
	Vector<int> sorted_carets = get_sorted_carets();
	for (int i = 0; i < sorted_carets.size(); i++) {
		int caret_index = sorted_carets[i];

		if (!has_selection(caret_index)) {
			continue;
		}
		if (selected_text.get_string_length() != 0) {
			selected_text += "\n";
		}
		selected_text += _base_get_text(get_selection_from_line(caret_index),
			get_selection_from_column(caret_index), get_selection_to_line(caret_index),
			get_selection_to_column(caret_index));
	}

	return selected_text.as_string();
}

int TextEdit::get_selection_at_line_column(
	int p_line, int p_column, bool p_include_edges, bool p_only_selections) const
{
	// Return the caret index of the found selection, or -1.
	for (int i = 0; i < get_caret_count(); i++) {
		if (_selection_contains(i, p_line, p_column, p_include_edges, p_only_selections)) {
			return i;
		}
	}
	return -1;
}

Vector<Point2i> TextEdit::get_line_ranges_from_carets(
	bool p_only_selections, bool p_merge_adjacent) const
{
	// Get a series of line ranges that cover all lines that have a caret or selection.
	// For each Point2i range, x is the first line and y is the last line.
	Vector<Point2i> ret;
	int last_to_line = INT_MIN;

	Vector<int> sorted_carets = get_sorted_carets();
	for (int i = 0; i < sorted_carets.size(); i++) {
		int caret_index = sorted_carets[i];
		if (p_only_selections && !has_selection(caret_index)) {
			continue;
		}
		Point2i range =
			Point2i(get_selection_from_line(caret_index), get_selection_to_line(caret_index));
		if (has_selection(caret_index) && get_selection_to_column(caret_index) == 0) {
			// Dont include selection end line if it ends at column 0.
			range.y--;
		}
		if (range.x == last_to_line || (p_merge_adjacent && range.x - 1 == last_to_line)) {
			// Merge if starts on the same line or adjacent line.
			ret.write[ret.size() - 1].y = range.y;
		}
		else {
			ret.append(range);
		}
		last_to_line = range.y;
	}
	return ret;
}

void TextEdit::set_selection_origin_line(
	int p_line, bool p_can_be_hidden, int p_wrap_index, int p_caret)
{
	if (!selecting_enabled) {
		return;
	}
	ERR_FAIL_INDEX(p_caret, carets.size());
	p_line = CLAMP(p_line, 0, text.size() - 1);

	if (!p_can_be_hidden) {
		if (_is_line_hidden(p_line)) {
			int move_down = get_next_visible_line_offset_from(p_line, 1) - 1;
			if (p_line + move_down <= text.size() - 1 && !_is_line_hidden(p_line + move_down)) {
				p_line += move_down;
			}
			else {
				int move_up = get_next_visible_line_offset_from(p_line, -1) - 1;
				if (p_line - move_up > 0 && !_is_line_hidden(p_line - move_up)) {
					p_line -= move_up;
				}
				else {
					WARN_PRINT("Selection origin set to hidden line " + itos(p_line) +
							   " and there are no nonhidden lines.");
				}
			}
		}
	}

	bool selection_moved = get_selection_origin_line(p_caret) != p_line;
	tuple_get<1>(carets.write[p_caret]) = p_line;

	int n_col;
	if (p_wrap_index >= 0) {
		// Keep selection origin in same visual x position it was at previously.
		n_col = _get_char_pos_for_line(
			tuple_get<3>(carets[p_caret]), p_line, p_wrap_index);
		if (n_col != 0 && get_line_wrapping_mode() != LineWrappingMode::LINE_WRAPPING_NONE &&
			p_wrap_index < get_line_wrap_count(p_line)) {
			// Offset by one to not go past the end of the wrapped line.
			if (n_col >= text.get_line_wrap_ranges(p_line)[p_wrap_index].y) {
				n_col -= 1;
			}
		}
	}
	else {
		// Clamp the column.
		n_col = MIN(get_selection_origin_column(p_caret), get_line(p_line).length());
	}
	selection_moved = (selection_moved || get_selection_origin_column(p_caret) != n_col);
	tuple_get<2>(carets.write[p_caret]) = n_col;

	// Unselect if the selection origin moved to the caret.
	if (p_wrap_index >= 0 && has_selection(p_caret) &&
		get_caret_line(p_caret) == get_selection_origin_line(p_caret) &&
		get_caret_column(p_caret) == get_selection_origin_column(p_caret)) {
		deselect(p_caret);
	}

	if (selection_moved && has_selection(p_caret)) {
		_selection_changed(p_caret);
	}
}

void TextEdit::set_selection_origin_column(int p_column, int p_caret)
{
	if (!selecting_enabled) {
		return;
	}
	ERR_FAIL_INDEX(p_caret, carets.size());

	p_column = CLAMP(p_column, 0, get_line(get_selection_origin_line(p_caret)).length());

	bool selection_moved = get_selection_origin_column(p_caret) != p_column;

	tuple_get<2>(carets.write[p_caret]) = p_column;

	tuple_get<3>(carets.write[p_caret]) =
		_get_column_x_offset_for_line(get_selection_origin_column(p_caret),
			get_selection_origin_line(p_caret), get_selection_origin_column(p_caret));

	// Unselect if the selection origin moved to the caret.
	if (has_selection(p_caret) && get_caret_line(p_caret) == get_selection_origin_line(p_caret) &&
		get_caret_column(p_caret) == get_selection_origin_column(p_caret)) {
		deselect(p_caret);
	}

	if (get_selection_mode() == SELECTION_MODE_NONE ||
		get_selection_mode() == SELECTION_MODE_SHIFT) {
		tuple_get<4>(carets.write[p_caret]) = p_column;
		tuple_get<5>(carets.write[p_caret]) = p_column;
	}

	if (selection_moved && has_selection(p_caret)) {
		_selection_changed(p_caret);
	}
}

int TextEdit::get_selection_origin_line(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), -1);
	return tuple_get<1>(carets[p_caret]);
}

int TextEdit::get_selection_origin_column(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), -1);
	return tuple_get<2>(carets[p_caret]);
}

int TextEdit::get_next_composite_character_column(int p_line, int p_column) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), -1);
	ERR_FAIL_INDEX_V(p_column, text[p_line].length() + 1, -1);
	if (p_column == text[p_line].length()) {
		return p_column;
	}
	else {
		return TS->shaped_text_next_character_pos(
			text.get_line_data(p_line)->get_rid(), (p_column));
	}
}

int TextEdit::get_previous_composite_character_column(int p_line, int p_column) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), -1);
	ERR_FAIL_INDEX_V(p_column, text[p_line].length() + 1, -1);
	if (p_column == 0) {
		return 0;
	}
	else {
		return TS->shaped_text_prev_character_pos(text.get_line_data(p_line)->get_rid(), p_column);
	}
}

int TextEdit::get_selection_from_line(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), -1);
	if (!has_selection(p_caret)) {
		return tuple_get<9>(carets[p_caret]);
	}
	return MIN(tuple_get<1>(carets[p_caret]), tuple_get<9>(carets[p_caret]));
}

int TextEdit::get_selection_from_column(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), -1);
	if (!has_selection(p_caret)) {
		return tuple_get<10>(carets[p_caret]);
	}
	if (tuple_get<1>(carets[p_caret]) < tuple_get<9>(carets[p_caret])) {
		return tuple_get<2>(carets[p_caret]);
	}
	else if (tuple_get<1>(carets[p_caret]) > tuple_get<9>(carets[p_caret])) {
		return tuple_get<10>(carets[p_caret]);
	}
	else {
		return MIN(tuple_get<2>(carets[p_caret]), tuple_get<10>(carets[p_caret]));
	}
}

int TextEdit::get_selection_to_line(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), -1);
	if (!has_selection(p_caret)) {
		return tuple_get<9>(carets[p_caret]);
	}
	return MAX(tuple_get<1>(carets[p_caret]), tuple_get<9>(carets[p_caret]));
}

int TextEdit::get_selection_to_column(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), -1);
	if (!has_selection(p_caret)) {
		return tuple_get<10>(carets[p_caret]);
	}
	if (tuple_get<1>(carets[p_caret]) < tuple_get<9>(carets[p_caret])) {
		return tuple_get<10>(carets[p_caret]);
	}
	else if (tuple_get<1>(carets[p_caret]) > tuple_get<9>(carets[p_caret])) {
		return tuple_get<2>(carets[p_caret]);
	}
	else {
		return MAX(tuple_get<2>(carets[p_caret]), tuple_get<10>(carets[p_caret]));
	}
}

bool TextEdit::is_caret_after_selection_origin(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), false);
	if (!has_selection(p_caret)) {
		return true;
	}
	return tuple_get<9>(carets[p_caret]) > tuple_get<1>(carets[p_caret]) ||
		   (tuple_get<9>(carets[p_caret]) == tuple_get<1>(carets[p_caret]) &&
			   tuple_get<10>(carets[p_caret]) >= tuple_get<2>(carets[p_caret]));
}

void TextEdit::set_selection_handle_enabled(bool p_enabled)
{
	selection_handle_enabled = p_enabled;
}

bool TextEdit::is_selection_handle_enabled() const { return selection_handle_enabled; }

TextEdit::LineWrappingMode TextEdit::get_line_wrapping_mode() const { return line_wrapping_mode; }

TextServer::AutowrapMode TextEdit::get_autowrap_mode() const { return autowrap_mode; }

bool TextEdit::is_line_wrapped(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), false);
	if (get_line_wrapping_mode() == LineWrappingMode::LINE_WRAPPING_NONE) {
		return false;
	}
	return text.get_line_wrap_amount(p_line) > 0;
}

int TextEdit::get_line_wrap_count(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);

	if (!is_line_wrapped(p_line)) {
		return 0;
	}

	return text.get_line_wrap_amount(p_line);
}

int TextEdit::get_line_wrap_index_at_column(int p_line, int p_column) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);
	ERR_FAIL_COND_V(p_column < 0, 0);
	ERR_FAIL_COND_V(p_column > text.get_text_with_ime(p_line).length(), 0);

	if (!is_line_wrapped(p_line)) {
		return 0;
	}

	// Loop through wraps in the line text until we get to the column.
	const Vector<Vector2i> line_ranges = text.get_line_wrap_ranges(p_line);
	for (int i = 0; i < line_ranges.size(); i++) {
		if (line_ranges[i].y > p_column) {
			return i;
		}
	}
	return line_ranges.is_empty() ? 0 : line_ranges.size() - 1;
}

Vector<String> TextEdit::get_line_wrapped_text(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), Vector<String>());

	Vector<String> lines;
	if (!is_line_wrapped(p_line)) {
		lines.push_back(text.get_text_with_ime(p_line));
		return lines;
	}

	const String& line_text = text.get_text_with_ime(p_line);
	const Vector<Vector2i> line_ranges = text.get_line_wrap_ranges(p_line);
	lines.reserve(line_ranges.size());
	for (int i = 0; i < line_ranges.size(); i++) {
		lines.push_back(line_text.substr(line_ranges[i].x, line_ranges[i].y - line_ranges[i].x));
	}

	return lines;
}

void TextEdit::set_smooth_scroll_enabled(bool p_enabled)
{
	v_scroll->set_smooth_scroll_enabled(p_enabled);
	smooth_scroll_enabled = p_enabled;
}

bool TextEdit::is_smooth_scroll_enabled() const { return smooth_scroll_enabled; }

bool TextEdit::is_scroll_past_end_of_file_enabled() const
{
	return scroll_past_end_of_file_enabled;
}

RID TextEdit::get_text_canvas_item() const { return text_ci; }

ScrollBar* TextEdit::get_v_scroll_bar() const { return v_scroll; }

ScrollBar* TextEdit::get_h_scroll_bar() const { return h_scroll; }

void TextEdit::set_v_scroll(double p_scroll)
{
	v_scroll->set_value(p_scroll);
	int max_v_scroll = v_scroll->get_max() - v_scroll->get_page();
	if (p_scroll >= max_v_scroll - 1.0) {
		_scroll_moved(v_scroll->get_value());
	}
	queue_accessibility_update();
}

double TextEdit::get_v_scroll() const { return v_scroll->get_value(); }

void TextEdit::set_h_scroll(int p_scroll)
{
	if (p_scroll < 0) {
		p_scroll = 0;
	}
	h_scroll->set_value(p_scroll);
	queue_accessibility_update();
}

int TextEdit::get_h_scroll() const { return h_scroll->get_value(); }

void TextEdit::set_v_scroll_speed(float p_speed)
{
	// Prevent setting a vertical scroll speed value under 1.
	ERR_FAIL_COND(p_speed < 1.0);
	v_scroll_speed = p_speed;
}

float TextEdit::get_v_scroll_speed() const { return v_scroll_speed; }

bool TextEdit::is_fit_content_height_enabled() const { return fit_content_height; }

bool TextEdit::is_fit_content_width_enabled() const { return fit_content_width; }

double TextEdit::get_scroll_pos_for_line(int p_line, int p_wrap_index) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);
	ERR_FAIL_COND_V(p_wrap_index < 0, 0);
	ERR_FAIL_COND_V(p_wrap_index > get_line_wrap_count(p_line), 0);

	if (get_line_wrapping_mode() == LineWrappingMode::LINE_WRAPPING_NONE && !_is_hiding_enabled()) {
		return p_line;
	}

	double new_line_scroll_pos = 0.0;
	if (p_line > 0) {
		new_line_scroll_pos = get_visible_line_count_in_range(0, MIN(p_line - 1, text.size() - 1));
	}
	new_line_scroll_pos += p_wrap_index;
	return new_line_scroll_pos;
}

void TextEdit::set_line_as_first_visible(int p_line, int p_wrap_index)
{
	ERR_FAIL_INDEX(p_line, text.size());
	ERR_FAIL_COND(p_wrap_index < 0);
	ERR_FAIL_COND(p_wrap_index > get_line_wrap_count(p_line));
	set_v_scroll(get_scroll_pos_for_line(p_line, p_wrap_index));

	scrolling = false;
	minimap_clicked = false;
}

int TextEdit::get_first_visible_line() const
{
	return CLAMP(first_visible_line, 0, text.size() - 1);
}

void TextEdit::set_line_as_center_visible(int p_line, int p_wrap_index)
{
	ERR_FAIL_INDEX(p_line, text.size());
	ERR_FAIL_COND(p_wrap_index < 0);
	ERR_FAIL_COND(p_wrap_index > get_line_wrap_count(p_line));

	scrolling = false;
	minimap_clicked = false;

	int visible_rows = get_visible_line_count();
	Point2i next_line =
		get_next_visible_line_index_offset_from(p_line, p_wrap_index, (-visible_rows / 2) - 1);
	int first_line = p_line - next_line.x + 1;

	if (first_line < 0) {
		set_v_scroll(0);
		return;
	}
	set_v_scroll(get_scroll_pos_for_line(first_line, next_line.y));
}

void TextEdit::set_line_as_last_visible(int p_line, int p_wrap_index)
{
	ERR_FAIL_INDEX(p_line, text.size());
	ERR_FAIL_COND(p_wrap_index < 0);
	ERR_FAIL_COND(p_wrap_index > get_line_wrap_count(p_line));

	scrolling = false;
	minimap_clicked = false;

	Point2i next_line = get_next_visible_line_index_offset_from(
		p_line, p_wrap_index, -get_visible_line_count() - 1);
	int first_line = p_line - next_line.x + 1;

	// Adding _get_visible_lines_offset is not 100% correct as we end up showing almost p_line + 1,
	// however, it provides a better user experience. Therefore we need to special case < visible
	// line count, else showing line 0 is impossible.
	if (get_visible_line_count_in_range(0, p_line) < get_visible_line_count() + 1) {
		set_v_scroll(0);
		return;
	}
	set_v_scroll(get_scroll_pos_for_line(first_line, next_line.y) + _get_visible_lines_offset());
}

int TextEdit::get_last_full_visible_line() const
{
	int first_vis_line = get_first_visible_line();
	int last_vis_line = 0;
	last_vis_line = first_vis_line +
					get_next_visible_line_index_offset_from(
						first_vis_line, first_visible_line_wrap_ofs, get_visible_line_count())
						.x -
					1;
	last_vis_line = CLAMP(last_vis_line, 0, text.size() - 1);
	return last_vis_line;
}

int TextEdit::get_last_full_visible_line_wrap_index() const
{
	int first_vis_line = get_first_visible_line();
	return get_next_visible_line_index_offset_from(
		first_vis_line, first_visible_line_wrap_ofs, get_visible_line_count())
		.y;
}

int TextEdit::get_visible_line_count() const { return _get_control_height() / get_line_height(); }

int TextEdit::get_visible_line_count_in_range(int p_from_line, int p_to_line) const
{
	ERR_FAIL_INDEX_V(p_from_line, text.size(), 0);
	ERR_FAIL_INDEX_V(p_to_line, text.size(), 0);

	// So we can handle inputs in whatever order.
	if (p_from_line > p_to_line) {
		SWAP(p_from_line, p_to_line);
	}

	// Returns the total number of (lines + wrapped - hidden).
	if (!_is_hiding_enabled() && get_line_wrapping_mode() == LineWrappingMode::LINE_WRAPPING_NONE) {
		return (p_to_line - p_from_line) + 1;
	}

	int total_rows = 0;
	for (int i = p_from_line; i <= p_to_line; i++) {
		if (!text.is_hidden(i)) {
			total_rows++;
			total_rows += get_line_wrap_count(i);
		}
	}
	return total_rows;
}

int TextEdit::get_total_visible_line_count() const { return text.get_total_visible_line_count(); }

bool TextEdit::is_line_in_viewport(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), false);

	int line_wrap = get_line_wrap_index_at_column(p_line, 0);

	int first_vis_line = get_first_visible_line();
	int first_vis_wrap = first_visible_line_wrap_ofs;
	int last_vis_line = get_last_full_visible_line();
	int last_vis_wrap = get_last_full_visible_line_wrap_index();

	if (p_line < first_vis_line || (p_line == first_vis_line && p_line < first_vis_wrap)) {
		// Caret is above screen.
		return false;
	}
	else if (p_line > last_vis_line || (p_line == last_vis_line && line_wrap > last_vis_wrap)) {
		// Caret is below screen.
		return false;
	}
	return true;
}

void TextEdit::adjust_viewport_to_caret(int p_caret)
{
	ERR_FAIL_INDEX(p_caret, carets.size());

	// Move viewport so the caret is visible on the screen vertically.

	int cur_line = get_caret_line(p_caret);
	int cur_wrap = get_caret_wrap_index(p_caret);

	int first_vis_line = get_first_visible_line();
	int first_vis_wrap = first_visible_line_wrap_ofs;
	int last_vis_line = get_last_full_visible_line();
	int last_vis_wrap = get_last_full_visible_line_wrap_index();

	if (cur_line < first_vis_line || (cur_line == first_vis_line && cur_wrap < first_vis_wrap)) {
		// Caret is above screen.
		set_line_as_first_visible(cur_line, cur_wrap);
	}
	else if (cur_line > last_vis_line ||
			   (cur_line == last_vis_line && cur_wrap > last_vis_wrap)) {
		// Caret is below screen.
		set_line_as_last_visible(cur_line, cur_wrap);
	}

	_adjust_viewport_to_caret_horizontally(p_caret, false);
}

void TextEdit::center_viewport_to_caret(int p_caret)
{
	ERR_FAIL_INDEX(p_caret, carets.size());

	// Move viewport so the caret is in the center of the screen vertically.
	scrolling = false;
	minimap_clicked = false;

	set_line_as_center_visible(get_caret_line(p_caret), get_caret_wrap_index(p_caret));

	_adjust_viewport_to_caret_horizontally(p_caret);
}

bool TextEdit::is_drawing_minimap() const { return draw_minimap; }

int TextEdit::get_minimap_width() const { return minimap_width; }

int TextEdit::get_minimap_visible_lines() const
{
	return _get_control_height() / (minimap_char_size.y + minimap_line_spacing);
}

int TextEdit::get_gutter_count() const { return gutters.size(); }

void TextEdit::set_gutter_name(int p_gutter, const String& p_name)
{
	ERR_FAIL_INDEX(p_gutter, gutters.size());
	gutters.write[p_gutter].first.second = p_name;
}

void TextEdit::add_gutter(int p_at)
{
	ERR_FAIL_COND(p_at < -1 || p_at > gutters.size());
	if (p_at < 0 || p_at > gutters.size()) {
		gutters.push_back(_make_default_gutter_info());
	}
	else {
		gutters.insert(p_at, _make_default_gutter_info());
	}
	text.add_gutter(p_at);
	_update_gutter_width();
	queue_redraw();
}

String TextEdit::get_gutter_name(int p_gutter) const
{
	ERR_FAIL_INDEX_V(p_gutter, gutters.size(), "");
	return gutters[p_gutter].first.second;
}

TextEdit::GutterType TextEdit::get_gutter_type(int p_gutter) const
{
	ERR_FAIL_INDEX_V(p_gutter, gutters.size(), GUTTER_TYPE_STRING);
	return gutters[p_gutter].first.first;
}

void TextEdit::set_gutter_width(int p_gutter, int p_width)
{
	ERR_FAIL_INDEX(p_gutter, gutters.size());
	if (gutters[p_gutter].second.first == p_width) {
		return;
	}
	gutters.write[p_gutter].second.first = p_width;
	_update_gutter_width();
}

int TextEdit::get_gutter_width(int p_gutter) const
{
	ERR_FAIL_INDEX_V(p_gutter, gutters.size(), -1);
	return gutters[p_gutter].second.first;
}

int TextEdit::get_total_gutter_width() const { return gutters_width + gutter_padding; }

void TextEdit::set_gutter_draw(int p_gutter, bool p_draw)
{
	ERR_FAIL_INDEX(p_gutter, gutters.size());
	if (gutters[p_gutter].second.second[0] == p_draw) {
		return;
	}
	gutters.write[p_gutter].second.second[0] = p_draw;
	_update_gutter_width();
}

bool TextEdit::is_gutter_drawn(int p_gutter) const
{
	ERR_FAIL_INDEX_V(p_gutter, gutters.size(), false);
	return gutters[p_gutter].second.second[0];
}

bool TextEdit::is_gutter_clickable(int p_gutter) const
{
	ERR_FAIL_INDEX_V(p_gutter, gutters.size(), false);
	return gutters[p_gutter].second.second[1];
}

void TextEdit::set_gutter_overwritable(int p_gutter, bool p_overwritable)
{
	ERR_FAIL_INDEX(p_gutter, gutters.size());
	gutters.write[p_gutter].second.second[2] = p_overwritable;
}

bool TextEdit::is_gutter_overwritable(int p_gutter) const
{
	ERR_FAIL_INDEX_V(p_gutter, gutters.size(), false);
	return gutters[p_gutter].second.second[2];
}

String TextEdit::get_line_gutter_text(int p_line, int p_gutter) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), "");
	ERR_FAIL_INDEX_V(p_gutter, gutters.size(), "");
	return text.get_line_gutter_text(p_line, p_gutter);
}

Ref<Texture2D> TextEdit::get_line_gutter_icon(int p_line, int p_gutter) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), Ref<Texture2D>());
	ERR_FAIL_INDEX_V(p_gutter, gutters.size(), Ref<Texture2D>());
	return text.get_line_gutter_icon(p_line, p_gutter);
}

Color TextEdit::get_line_gutter_item_color(int p_line, int p_gutter) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), Color());
	ERR_FAIL_INDEX_V(p_gutter, gutters.size(), Color());
	return text.get_line_gutter_item_color(p_line, p_gutter);
}

void TextEdit::set_line_gutter_clickable(int p_line, int p_gutter, bool p_clickable)
{
	ERR_FAIL_INDEX(p_line, text.size());
	ERR_FAIL_INDEX(p_gutter, gutters.size());
	text.set_line_gutter_clickable(p_line, p_gutter, p_clickable);
}

bool TextEdit::is_line_gutter_clickable(int p_line, int p_gutter) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), false);
	ERR_FAIL_INDEX_V(p_gutter, gutters.size(), false);
	return text.is_line_gutter_clickable(p_line, p_gutter);
}

Color TextEdit::get_line_background_color(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), Color());
	return text.get_line_background_color(p_line);
}

Ref<CodeHighlighter> TextEdit::get_syntax_highlighter() const { return syntax_highlighter; }

bool TextEdit::is_highlight_current_line_enabled() const { return highlight_current_line; }

bool TextEdit::is_highlight_all_occurrences_enabled() const { return highlight_all_occurrences; }

void TextEdit::set_use_default_word_separators(bool p_enabled)
{
	text.set_use_default_word_separators(p_enabled);
}

bool TextEdit::is_default_word_separators_enabled() const
{
	return text.is_default_word_separators_enabled();
}

// Set word separators. Combine default separators with custom separators if those options are
// enabled.
void TextEdit::set_custom_word_separators(const String& p_separators)
{
	text.set_custom_word_separators(p_separators);
}

bool TextEdit::is_custom_word_separators_enabled() const
{
	return text.is_custom_word_separators_enabled();
}

String TextEdit::get_custom_word_separators() const { return text.get_custom_word_separators(); }

void TextEdit::set_use_custom_word_separators(bool p_enabled)
{
	text.set_use_custom_word_separators(p_enabled);
}

String TextEdit::get_default_word_separators() const { return text.get_default_word_separators(); }

bool TextEdit::get_draw_control_chars() const { return draw_control_chars; }

bool TextEdit::is_drawing_tabs() const { return draw_tabs; }

bool TextEdit::is_drawing_spaces() const { return draw_spaces; }

Color TextEdit::get_font_color() const { return tc_font_color; }

bool TextEdit::_is_hiding_enabled() const { return hiding_enabled; }

bool TextEdit::_is_line_hidden(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), false);
	return text.is_hidden(p_line);
}

void TextEdit::_unhide_carets()
{
	if (!code_mode && !hiding_enabled) {
		return;
	}
	for (int i = 0; i < get_caret_count(); i++) {
		if (_is_line_hidden(get_caret_line(i))) {
			unfold_line(get_caret_line(i));
		}
		if (has_selection(i) && _is_line_hidden(get_selection_origin_line(i))) {
			unfold_line(get_selection_origin_line(i));
		}
	}
}

void TextEdit::_copy_internal(int p_caret)
{
	ERR_FAIL_COND(p_caret >= get_caret_count() || p_caret < -1);
	if (has_selection(p_caret)) {
		DisplayServer::clipboard_set(get_selected_text(p_caret));
		cut_copy_line = "";
		return;
	}

	if (!empty_selection_clipboard_enabled) {
		return;
	}

	// Copy full lines.
	StringBuilder clipboard;
	Vector<Point2i> line_ranges;
	if (p_caret == -1) {
		// When there are multiple carets on a line, only copy it once.
		line_ranges = get_line_ranges_from_carets(false, true);
	}
	else {
		line_ranges.push_back(Point2i(get_caret_line(p_caret), get_caret_line(p_caret)));
	}
	for (Point2i line_range : line_ranges) {
		for (int i = line_range.x; i <= line_range.y; i++) {
			if (text[i].length() != 0) {
				clipboard += _base_get_text(i, 0, i, text[i].length());
			}
			clipboard += "\n";
		}
	}

	String clipboard_string = clipboard.as_string();
	DisplayServer::clipboard_set(clipboard_string);
	// Set the cut copy line so we know to paste as a line.
	if (get_caret_count() == 1) {
		cut_copy_line = clipboard_string;
	}
	else {
		cut_copy_line = "";
	}
}

Key TextEdit::_get_menu_action_accelerator(const String& p_action)
{
	const List<InputEvent>* events = InputMap::action_get_events(p_action);
	if (!events) {
		return Key::NONE;
	}

	// Use first event in the list for the accelerator.
	const List<InputEvent>::Element* first_event = events->front();
	if (!first_event) {
		return Key::NONE;
	}

	const InputEvent& event = first_event->get();
	if (event.type != InputEventType::KEY) {
		return Key::NONE;
	}

	// Use physical keycode if non-zero.
	if (event.key.physical_keycode != Key::NONE) {
		return event.get_physical_keycode_with_modifiers();
	}
	else {
		return event.get_keycode_with_modifiers();
	}
}

void TextEdit::_push_current_op()
{
	if (pending_action_end) {
		start_action(EditAction::ACTION_NONE);
		return;
	}
	if (tuple_get<2>(current_op) == TEXT_OP_NONE) {
		return;
	}

	if (next_operation_is_complex) {
		tuple_get<10>(current_op) = true;
		next_operation_is_complex = false;
	}

	undo_stack.push_back(current_op);
	tuple_get<2>(current_op) = TEXT_OP_NONE;
	tuple_get<7>(current_op) = "";
	tuple_get<10>(current_op) = false;

	if (undo_stack.size() > undo_stack_max_size) {
		undo_stack.pop_front();
	}
}

void TextEdit::_do_text_op(const TextOperation& p_op, bool p_reverse)
{
	ERR_FAIL_COND(tuple_get<2>(p_op) == TEXT_OP_NONE);

	bool insert = tuple_get<2>(p_op) == TEXT_OP_INSERT;
	if (p_reverse) {
		insert = !insert;
	}

	if (insert) {
		int check_line;
		int check_column;
		_base_insert_text(tuple_get<3>(p_op), tuple_get<4>(p_op), tuple_get<7>(p_op), check_line, check_column);
		ERR_FAIL_COND(check_line != tuple_get<5>(p_op));	   // BUG.
		ERR_FAIL_COND(check_column != tuple_get<6>(p_op)); // BUG.
	}
	else {
		_base_remove_text(tuple_get<3>(p_op), tuple_get<4>(p_op), tuple_get<5>(p_op), tuple_get<6>(p_op));
	}
}

void TextEdit::_clear_redo()
{
	if (undo_stack_pos == nullptr) {
		return;
	}

	_push_current_op();

	while (undo_stack_pos) {
		List<TextOperation>::Element* elem = undo_stack_pos;
		undo_stack_pos = undo_stack_pos->next();
		undo_stack.erase(elem);
	}
}

int TextEdit::_get_column_pos_of_word(
	const String& p_key, const String& p_search, uint32_t p_search_flags, int p_from_column) const
{
	int col = -1;

	if (p_key.length() > 0 && p_search.length() > 0) {
		if (p_from_column < 0 || p_from_column > p_search.length()) {
			p_from_column = 0;
		}

		bool key_start_is_symbol = is_symbol(p_key[0]);
		bool key_end_is_symbol = is_symbol(p_key[p_key.length() - 1]);

		while (col == -1 && p_from_column <= p_search.length()) {
			if (p_search_flags & SEARCH_MATCH_CASE) {
				col = p_search.find(p_key, p_from_column);
			}
			else {
				col = p_search.findn(p_key, p_from_column);
			}

			// If not found, just break early to improve performance.
			if (col == -1) {
				break;
			}

			// Whole words only.
			if (col != -1 && p_search_flags & SEARCH_WHOLE_WORDS) {
				p_from_column = col;

				if (!key_start_is_symbol && col > 0 && !is_symbol(p_search[col - 1])) {
					col = -1;
				}
				else if (!key_end_is_symbol && (col + p_key.length()) < p_search.length() &&
						   !is_symbol(p_search[col + p_key.length()])) {
					col = -1;
				}
			}

			p_from_column += 1;
		}
	}
	return col;
}

int TextEdit::_get_char_pos_for_line(int p_px, int p_line, int p_wrap_index) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);
	p_wrap_index = MIN(p_wrap_index, text.get_line_data(p_line)->get_line_count() - 1);

	RID text_rid = text.get_line_data(p_line)->get_line_rid(p_wrap_index);
	const float wrap_indent = _get_wrap_indent_offset(p_line, p_wrap_index, is_layout_rtl());

	if (is_layout_rtl()) {
		p_px = TS->shaped_text_get_size(text_rid).x - p_px + wrap_indent;
	}
	else {
		p_px -= wrap_indent;
	}
	int ofs = TS->shaped_text_hit_test_position(text_rid, p_px);
	if (ofs == -1) {
		return 0;
	}
	if (!caret_mid_grapheme_enabled) {
		ofs = TS->shaped_text_closest_character_pos(text_rid, ofs);
	}
	return ofs;
}

void TextEdit::_set_caret_pos_dirty(bool p_dirty) { caret_pos_dirty = p_dirty; }

int TextEdit::_get_column_x_offset_for_line(int p_char, int p_line, int p_column) const
{
	ERR_FAIL_INDEX_V(p_line, text.size(), 0);

	int wrap_index = 0;
	Vector<Vector2i> wrap_ranges = text.get_line_wrap_ranges(p_line);
	for (int i = 0; i < wrap_ranges.size(); i++) {
		if ((p_char >= wrap_ranges[i].x) &&
			(p_char < wrap_ranges[i].y ||
				(i == wrap_ranges.size() - 1 && p_char == wrap_ranges[i].y))) {
			wrap_index = i;
			break;
		}
	}

	RID text_rid = text.get_line_data(p_line)->get_line_rid(wrap_index);
	bool rtl = is_layout_rtl();
	const float wrap_indent = _get_wrap_indent_offset(p_line, wrap_index, rtl);

	CaretInfo ts_caret = TS->shaped_text_get_carets(text_rid, p_column);
	if ((ts_caret.first.first != Rect2() &&
			(ts_caret.second.first == TextServer::DIRECTION_AUTO ||
				ts_caret.second.first == (TextServer::Direction)input_direction)) ||
		(ts_caret.first.second == Rect2())) {
		return ts_caret.first.first.position.x + (rtl ? -wrap_indent : wrap_indent);
	}
	else {
		return ts_caret.first.second.position.x + (rtl ? -wrap_indent : wrap_indent);
	}
}

bool TextEdit::_is_line_col_in_range(int p_line, int p_column, int p_from_line, int p_from_column,
	int p_to_line, int p_to_column, bool p_include_edges) const
{
	if (p_line >= p_from_line && p_line <= p_to_line &&
		(p_line > p_from_line || p_column > p_from_column) &&
		(p_line < p_to_line || p_column < p_to_column)) {
		return true;
	}
	if (p_include_edges) {
		if ((p_line == p_from_line && p_column == p_from_column) ||
			(p_line == p_to_line && p_column == p_to_column)) {
			return true;
		}
	}
	return false;
}

void TextEdit::_offset_carets_after(int p_old_line, int p_old_column, int p_new_line,
	int p_new_column, bool p_include_selection_begin, bool p_include_selection_end)
{
	// Moves all carets at or after old_line and old_column.
	// Called after deleting or inserting text so that the carets stay with the text they are at.

	int edit_height = p_new_line - p_old_line;
	int edit_size = p_new_column - p_old_column;
	if (edit_height == 0 && edit_size == 0) {
		return;
	}

	// Intentionally includes carets in the multicaret_edit_ignore list so that they are moved
	// together.
	for (int i = 0; i < get_caret_count(); i++) {
		bool selected = has_selection(i);
		bool caret_at_end = selected && is_caret_after_selection_origin(i);
		bool include_caret_at = caret_at_end ? p_include_selection_end : p_include_selection_begin;

		// Move caret.
		int caret_line = get_caret_line(i);
		int caret_column = get_caret_column(i);
		bool caret_after =
			caret_line > p_old_line || (caret_line == p_old_line && caret_column > p_old_column);
		bool caret_at = caret_line == p_old_line && caret_column == p_old_column;
		if (caret_after || (caret_at && include_caret_at)) {
			caret_line += edit_height;
			if (caret_line == p_new_line) {
				caret_column += edit_size;
			}

			if (edit_height != 0) {
				set_caret_line(caret_line, false, true, -1, i);
			}
			set_caret_column(caret_column, false, i);
		}

		// Move selection origin.
		if (!selected) {
			continue;
		}
		bool include_selection_origin_at =
			!caret_at_end ? p_include_selection_end : p_include_selection_begin;

		int selection_origin_line = get_selection_origin_line(i);
		int selection_origin_column = get_selection_origin_column(i);
		bool selection_origin_after =
			selection_origin_line > p_old_line ||
			(selection_origin_line == p_old_line && selection_origin_column > p_old_column);
		bool selection_origin_at =
			selection_origin_line == p_old_line && selection_origin_column == p_old_column;
		if (selection_origin_after || (selection_origin_at && include_selection_origin_at)) {
			selection_origin_line += edit_height;
			if (selection_origin_line == p_new_line) {
				selection_origin_column += edit_size;
			}
			select(selection_origin_line, selection_origin_column, caret_line, caret_column, i);
		}
	}
	if (!p_include_selection_begin && p_include_selection_end && has_selection()) {
		// It is possible that two adjacent selections now overlap.
		merge_overlapping_carets();
	}
}

void TextEdit::_cancel_drag_and_drop_text()
{
	// Cancel the drag operation if drag originated from here.
	if (selection_drag_attempt && get_viewport()) {
		get_viewport()->gui_cancel_drag();
	}
}

void TextEdit::_click_selection_held()
{
	// Update the selection mode on a timer so it is updated when the view scrolls even if the mouse
	// isn't moving.
	if (!Input::is_mouse_button_pressed(MouseButton::LEFT)) {
		click_select_held->stop();
		return;
	}
	click_select_held->stop();
}

void TextEdit::_pre_shift_selection(int p_caret)
{
	if (!selecting_enabled) {
		return;
	}

	set_selection_mode(SelectionMode::SELECTION_MODE_SHIFT);
	if (has_selection(p_caret)) {
		return;
	}
	// Prepare selection to start at current caret position.
	set_selection_origin_line(get_caret_line(p_caret), true, -1, p_caret);
	set_selection_origin_column(get_caret_column(p_caret), p_caret);
	tuple_get<0>(carets.write[p_caret]) = true;
}

bool TextEdit::_selection_contains(
	int p_caret, int p_line, int p_column, bool p_include_edges, bool p_only_selections) const
{
	if (!has_selection(p_caret)) {
		return !p_only_selections && p_line == get_caret_line(p_caret) &&
			   p_column == get_caret_column(p_caret);
	}
	return _is_line_col_in_range(p_line, p_column, get_selection_from_line(p_caret),
		get_selection_from_column(p_caret), get_selection_to_line(p_caret),
		get_selection_to_column(p_caret), p_include_edges);
}

void TextEdit::_update_wrap_at_column(bool p_force)
{
	int new_wrap_at = get_size().width - _get_current_stylebox()->get_minimum_size().width -
					  gutters_width - gutter_padding;
	if (draw_minimap) {
		new_wrap_at -= minimap_width;
	}
	if (v_scroll->is_visible_in_tree()) {
		new_wrap_at -= v_scroll->get_bound_minimum_size().width;
	}
	/* Give it a little more space. */
	new_wrap_at -= tc_wrap_offset;

	if ((wrap_at_column != new_wrap_at) || p_force) {
		wrap_at_column = new_wrap_at;
		if (line_wrapping_mode) {
			uint32_t autowrap_flags = TextServer::BREAK_MANDATORY;
			switch (autowrap_mode) {
			case TextServer::AUTOWRAP_WORD_SMART:
				autowrap_flags = TextServer::BREAK_WORD_BOUND | TextServer::BREAK_ADAPTIVE |
								 TextServer::BREAK_MANDATORY;
				break;
			case TextServer::AUTOWRAP_WORD:
				autowrap_flags = TextServer::BREAK_WORD_BOUND | TextServer::BREAK_MANDATORY;
				break;
			case TextServer::AUTOWRAP_ARBITRARY:
				autowrap_flags = TextServer::BREAK_GRAPHEME_BOUND | TextServer::BREAK_MANDATORY;
				break;
			case TextServer::AUTOWRAP_OFF:
				break;
			}
			text.set_brk_flags(autowrap_flags);
			text.set_width(wrap_at_column);
			text.invalidate_all_lines();
			_update_placeholder();
		}
		else if (text.get_width() != -1) {
			text.set_width(-1);
			text.invalidate_all_lines();
			_update_placeholder();
		}
	}

	// Update viewport.
	int first_vis_line = get_first_visible_line();
	if (is_line_wrapped(first_vis_line)) {
		first_visible_line_wrap_ofs =
			MIN(first_visible_line_wrap_ofs, get_line_wrap_count(first_vis_line));
	}
	else {
		first_visible_line_wrap_ofs = 0;
	}
	set_line_as_first_visible(first_visible_line, first_visible_line_wrap_ofs);
	queue_accessibility_update();
}

int TextEdit::_get_control_height() const
{
	int control_height = get_size().height - _get_current_stylebox()->get_minimum_size().height;
	if (h_scroll->is_visible_in_tree()) {
		control_height -= h_scroll->get_size().height;
	}
	return control_height;
}

void TextEdit::_v_scroll_input()
{
	scrolling = false;
	minimap_clicked = false;
}

double TextEdit::_get_visible_lines_offset() const
{
	double total = _get_control_height();
	total /= (double)get_line_height();
	total = total - std::floor(total);
	total = -CLAMP(total, 0.001, 1) + 1;
	return total;
}

double TextEdit::_get_v_scroll_offset() const
{
	double val = get_v_scroll() - std::floor(get_v_scroll());
	return CLAMP(val, 0, 1);
}

void TextEdit::_scroll_up(real_t p_delta, bool p_animate)
{
	if (scrolling && smooth_scroll_enabled &&
		SIGN(target_v_scroll - v_scroll->get_value()) != SIGN(-p_delta)) {
		scrolling = false;
		minimap_clicked = false;
	}

	if (scrolling) {
		target_v_scroll = (target_v_scroll - p_delta);
	}
	else {
		target_v_scroll = (get_v_scroll() - p_delta);
	}

	if (smooth_scroll_enabled) {
		if (target_v_scroll <= 0) {
			target_v_scroll = 0;
		}
		if (!p_animate || Math::abs(target_v_scroll - v_scroll->get_value()) < 1.0) {
			v_scroll->set_value(target_v_scroll);
			queue_accessibility_update();
		}
		else {
			scrolling = true;
			set_process_internal(true);
		}
	}
	else {
		set_v_scroll(target_v_scroll);
	}
}

void TextEdit::_scroll_down(real_t p_delta, bool p_animate)
{
	if (scrolling && smooth_scroll_enabled &&
		SIGN(target_v_scroll - v_scroll->get_value()) != SIGN(p_delta)) {
		scrolling = false;
		minimap_clicked = false;
	}

	if (scrolling) {
		target_v_scroll = (target_v_scroll + p_delta);
	}
	else {
		target_v_scroll = (get_v_scroll() + p_delta);
	}

	if (smooth_scroll_enabled) {
		double max_v_scroll = v_scroll->get_max() - v_scroll->get_page();
		if (target_v_scroll > max_v_scroll) {
			target_v_scroll = max_v_scroll;
		}
		if (!p_animate || Math::abs(target_v_scroll - v_scroll->get_value()) < 1.0) {
			v_scroll->set_value(target_v_scroll);
			queue_accessibility_update();
		}
		else {
			scrolling = true;
			set_process_internal(true);
		}
	}
	else {
		set_v_scroll(target_v_scroll);
	}
}

void TextEdit::_scroll_lines_up()
{
	scrolling = false;
	minimap_clicked = false;

	// Adjust the vertical scroll.
	set_v_scroll(get_v_scroll() - 1);

	// Adjust the caret to viewport.
	for (int i = 0; i < carets.size(); i++) {
		if (has_selection(i)) {
			continue;
		}

		int last_vis_line = get_last_full_visible_line();
		int last_vis_wrap = get_last_full_visible_line_wrap_index();
		if (get_caret_line(i) > last_vis_line ||
			(get_caret_line(i) == last_vis_line && get_caret_wrap_index(i) > last_vis_wrap)) {
			set_caret_line(last_vis_line, false, false, last_vis_wrap, i);
		}
	}
	merge_overlapping_carets();
}

void TextEdit::_scroll_lines_down()
{
	scrolling = false;
	minimap_clicked = false;

	// Adjust the vertical scroll.
	set_v_scroll(get_v_scroll() + 1);

	// Adjust the caret to viewport.
	for (int i = 0; i < carets.size(); i++) {
		if (has_selection(i)) {
			continue;
		}

		int first_vis_line = get_first_visible_line();
		if (get_caret_line(i) < first_vis_line ||
			(get_caret_line(i) == first_vis_line &&
				get_caret_wrap_index(i) < first_visible_line_wrap_ofs)) {
			set_caret_line(first_vis_line, false, false, first_visible_line_wrap_ofs, i);
		}
	}
	merge_overlapping_carets();
}

void TextEdit::_update_minimap_click()
{
	Point2 mp = get_local_mouse_pos();

	int xmargin_end =
		get_size().width - Math::floor(_get_current_stylebox()->get_margin(SIDE_RIGHT));
	if (!dragging_minimap && (mp.x < xmargin_end - minimap_width || mp.x > xmargin_end)) {
		minimap_clicked = false;
		return;
	}
	minimap_clicked = true;
	dragging_minimap = true;

	int row = get_minimap_line_at_pos(mp);

	if (row >= get_first_visible_line() &&
		(row < get_last_full_visible_line() || row >= (text.size() - 1))) {
		minimap_scroll_ratio = v_scroll->get_as_ratio();
		minimap_scroll_click_pos = mp.y;
		can_drag_minimap = true;
		return;
	}

	Point2i next_line =
		get_next_visible_line_index_offset_from(row, 0, -get_visible_line_count() / 2);
	int first_line = MAX(0, row - next_line.x + 1);
	double delta = get_scroll_pos_for_line(first_line, next_line.y) - get_v_scroll();
	if (delta < 0) {
		_scroll_up(-delta, true);
	}
	else {
		_scroll_down(delta, true);
	}
}

void TextEdit::_update_minimap_drag()
{
	if (!can_drag_minimap) {
		return;
	}

	int control_height = _get_control_height();
	int scroll_height = v_scroll->get_max() * (minimap_char_size.y + minimap_line_spacing);
	if (control_height > scroll_height) {
		control_height = scroll_height;
	}

	Point2 mp = get_local_mouse_pos();

	double diff = (mp.y - minimap_scroll_click_pos) / control_height;
	v_scroll->set_as_ratio(minimap_scroll_ratio + diff);
}

Vector2i TextEdit::_get_hovered_gutter(const Point2& p_mouse_pos) const
{
	int left_margin = get_line_start_margin();
	if (p_mouse_pos.x > left_margin + gutters_width + gutter_padding) {
		return Vector2i(-1, -1);
	}
	int hovered_row = get_line_column_at_pos(p_mouse_pos, false).y;
	if (hovered_row == -1) {
		return Vector2i(-1, -1);
	}
	for (int i = 0; i < gutters.size(); i++) {
		if (!gutters[i].second.second[0] || gutters[i].second.first <= 0) {
			continue;
		}

		if (p_mouse_pos.x >= left_margin && p_mouse_pos.x < left_margin + gutters[i].second.first) {
			return Vector2i(i, hovered_row);
		}

		left_margin += gutters[i].second.first;
	}
	return Vector2i(-1, -1);
}

void TextEdit::_clear_syntax_highlighting_cache() { syntax_highlighting_cache.clear(); }

#ifndef DISABLE_DEPRECATED
Vector<int> TextEdit::get_caret_index_edit_order()
{
	Vector<int> carets_order = get_sorted_carets();
	carets_order.reverse();
	return carets_order;
}

void TextEdit::adjust_carets_after_edit(
	int p_caret, int p_from_line, int p_from_col, int p_to_line, int p_to_col)
{
}

int TextEdit::get_selection_line(int p_caret) const { return get_selection_origin_line(p_caret); }

int TextEdit::get_selection_column(int p_caret) const
{
	return get_selection_origin_column(p_caret);
}
#endif

String TextEdit::_base_get_text(
	int p_from_line, int p_from_column, int p_to_line, int p_to_column) const
{
	ERR_FAIL_INDEX_V(p_from_line, text.size(), String());
	ERR_FAIL_INDEX_V(p_from_column, text[p_from_line].length() + 1, String());
	ERR_FAIL_INDEX_V(p_to_line, text.size(), String());
	ERR_FAIL_INDEX_V(p_to_column, text[p_to_line].length() + 1, String());
	ERR_FAIL_COND_V(p_to_line < p_from_line, String()); // 'from > to'.
	ERR_FAIL_COND_V(
		p_to_line == p_from_line && p_to_column < p_from_column, String()); // 'from > to'.

	StringBuilder ret;

	for (int i = p_from_line; i <= p_to_line; i++) {
		int begin = (i == p_from_line) ? p_from_column : 0;
		int end = (i == p_to_line) ? p_to_column : text[i].length();

		if (i > p_from_line) {
			ret += "\n";
		}
		ret += text[i].substr(begin, end - begin);
	}

	return ret.as_string();
}

void TextEdit::_draw_rect_unfilled(RID p_canvas_item, const Rect2& p_rect, const Color& p_color,
	real_t p_width, bool p_antialiased) const
{
	Rect2 rect = p_rect.abs();

	if (p_width >= rect.size.width || p_width >= rect.size.height) {
		Renderer::canvas_item_add_rect(
			p_canvas_item, rect.grow(0.5f * p_width), p_color, p_antialiased);
	}
	else {
		Vector<Vector2> points;
		points.resize(5);
		points.write[0] = rect.position;
		points.write[1] = rect.position + Vector2(rect.size.x, 0);
		points.write[2] = rect.position + rect.size;
		points.write[3] = rect.position + Vector2(0, rect.size.y);
		points.write[4] = rect.position;

		Vector<Color> colors = {p_color};

		Renderer::canvas_item_add_polyline(
			p_canvas_item, points, colors, p_width, p_antialiased);
	}
}

TextEdit::TextEdit(const String& p_placeholder)
{
	v_scroll = memnew(ScrollBar(VERTICAL));
	add_child(v_scroll, false, INTERNAL_MODE_FRONT);
	h_scroll = memnew(ScrollBar(HORIZONTAL));
	add_child(h_scroll, false, INTERNAL_MODE_FRONT);

	caret_blink_timer = memnew(Timer);
	caret_blink_timer->set_wait_time(0.65);
	add_child(caret_blink_timer, false, INTERNAL_MODE_FRONT);

	idle_detect = memnew(Timer);
	idle_detect->set_wait_time(3);
	idle_detect->set_one_shot(true);
	add_child(idle_detect, false, INTERNAL_MODE_FRONT);

	click_select_held = memnew(Timer);
	click_select_held->set_wait_time(0.05);
	add_child(click_select_held, false, INTERNAL_MODE_FRONT);

	carets.resize(1);
	text.clear();
	placeholder_data_buf.instantiate();
	placeholder_text = p_placeholder;
	editable = true;
	set_focus_mode(FOCUS_ALL);
}

TextEdit::~TextEdit()
{
	_clear_line_number_text_cache();
	if (text_ci.is_valid()) {
		Renderer::free_rid(text_ci);
	}
}

void TextEdit::set_code_mode(bool p_enabled)
{
	if (code_mode == p_enabled) {
		return;
	}
	code_mode = p_enabled;
	if (code_mode) {
		_ensure_code_gutters();
		if (!symbol_tooltip_timer) {
			symbol_tooltip_timer = memnew(Timer);
			symbol_tooltip_timer->set_wait_time(0.5);
			symbol_tooltip_timer->set_one_shot(true);
			add_child(symbol_tooltip_timer, false, INTERNAL_MODE_FRONT);
		}
		if (delimiters.is_empty()) {
			add_string_delimiter("\"", "\"", false);
			add_string_delimiter("'", "'", false);
		}
		if (auto_brace_completion_pairs.is_empty()) {
			add_auto_brace_completion_pair("(", ")");
			add_auto_brace_completion_pair("{", "}");
			add_auto_brace_completion_pair("[", "]");
			add_auto_brace_completion_pair("\"", "\"");
			add_auto_brace_completion_pair("'", "'");
		}
	}
}

void TextEdit::_ensure_code_gutters()
{
	if (main_gutter != -1) {
		return;
	}
	add_gutter(0);
	set_gutter_name(0, "main_gutter");
	set_gutter_draw(0, false);
	set_gutter_type(0, GUTTER_TYPE_CUSTOM);

	add_gutter(1);
	set_gutter_name(1, "line_numbers");
	set_gutter_draw(1, false);
	set_gutter_type(1, GUTTER_TYPE_CUSTOM);
	set_gutter_clickable(1, true);

	add_gutter(2);
	set_gutter_name(2, "fold_gutter");
	set_gutter_draw(2, false);
	set_gutter_type(2, GUTTER_TYPE_CUSTOM);

	_update_gutter_indexes();
}

void TextEdit::_update_scrollbars() {}

void TextEdit::_update_placeholder() {}

void TextEdit::_update_gutter_width() {}

void TextEdit::set_line_background_color(int p_line, Color const& p_color)
{
	ERR_FAIL_INDEX(p_line, text.size());
	text.set_line_background_color(p_line, p_color);
}

void TextEdit::_set_line_as_hidden(int p_line, bool p_hidden)
{
	ERR_FAIL_INDEX(p_line, text.size());
	text.set_hidden(p_line, p_hidden);
}

void TextEdit::_adjust_viewport_to_caret_horizontally(int, bool) {}

void TextEdit::_update_ime_text() {}

void TextEdit::_set_text(String const&, bool) {}

void TextEdit::set_tab_size(int p_size)
{
	ERR_FAIL_COND_MSG(p_size <= 0, "Tab size must be greater than 0.");
	text.set_tab_size(p_size);
}

void TextEdit::set_syntax_highlighter(Ref<CodeHighlighter> p_syntax_highlighter)
{
	if (syntax_highlighter == p_syntax_highlighter) {
		return;
	}
	if (syntax_highlighter.is_valid()) {
		syntax_highlighter->set_text_edit(nullptr);
	}
	syntax_highlighter = p_syntax_highlighter;
	if (syntax_highlighter.is_valid()) {
		syntax_highlighter->set_text_edit(this);
	}
	_clear_syntax_highlighting_cache();
}

void TextEdit::_set_symbol_lookup_word(String const& p_symbol) { lookup_symbol_word = p_symbol; }

void TextEdit::_set_hiding_enabled(bool p_enabled) { hiding_enabled = p_enabled; }

void TextEdit::set_gutter_type(int p_gutter, GutterType p_type)
{
	ERR_FAIL_INDEX(p_gutter, gutters.size());
	gutters.write[p_gutter].first.first = p_type;
}

void TextEdit::set_gutter_clickable(int p_gutter, bool p_clickable)
{
	ERR_FAIL_INDEX(p_gutter, gutters.size());
	gutters.write[p_gutter].second.second[1] = p_clickable;
}

void TextEdit::set_draw_control_chars(bool p_enabled)
{
	draw_control_chars = p_enabled;
	text.set_draw_control_chars(p_enabled);
}

void TextEdit::_scroll_moved(double) {}

Control::CursorShape TextEdit::get_cursor_shape(Vector2 const& p_pos) const
{
	if (code_mode) {
		if (!symbol_lookup_word.is_empty()) {
			return CURSOR_POINTING_HAND;
		}

		if (!is_dragging_cursor()) {
			if ((code_completion_active && code_completion_rect.has_point(p_pos)) ||
				(!is_editable() && (!is_selecting_enabled() || get_line_count() == 0))) {
				return CURSOR_ARROW;
			}

			if (code_completion_active && code_completion_scroll_rect.has_point(p_pos)) {
				return CURSOR_ARROW;
			}

			Point2i pos = get_line_column_at_pos(p_pos, false);
			int line = pos.y;
			int col = pos.x;

			if (line != -1 && is_line_folded(line)) {
				int wrap_index = get_line_wrap_index_at_column(line, col);
				if (wrap_index == get_line_wrap_count(line) &&
					tc_folded_eol_icon.is_valid()) {
					int eol_icon_width = tc_folded_eol_icon->get_width();
					int left_margin = get_total_gutter_width() + eol_icon_width +
									  get_line_width(line, wrap_index) - get_h_scroll();
					if (p_pos.x > left_margin && p_pos.x <= left_margin + eol_icon_width + 3) {
						return CURSOR_POINTING_HAND;
					}
				}
			}
		}
	}
	return Control::get_cursor_shape(p_pos);
}

void TextEdit::_generate_context_menu() {}

void TextEdit::clear() {}

void TextEdit::_base_remove_text(int, int, int, int) {}

void TextEdit::_base_insert_text(int, int, String const&, int&, int&) {}

String TextEdit::_get_accessibility_name() const { return String(); }

void TextEdit::_draw_guidelines() {}

// Code-editing features.

void TextEdit::set_indent_size(const int p_size)
{
	ERR_FAIL_COND_MSG(p_size <= 0, "Indend size must be greater than 0.");
	if (indent_size == p_size) {
		return;
	}

	indent_size = p_size;
	if (indent_using_spaces) {
		indent_text = String(" ").repeat(p_size);
	}
	else {
		indent_text = "\t";
	}
	set_tab_size(p_size);
}

int TextEdit::get_indent_size() const { return indent_size; }

void TextEdit::set_indent_using_spaces(const bool p_use_spaces)
{
	indent_using_spaces = p_use_spaces;
	if (indent_using_spaces) {
		indent_text = String(" ").repeat(indent_size);
	}
	else {
		indent_text = "\t";
	}
}

bool TextEdit::is_indent_using_spaces() const { return indent_using_spaces; }

void TextEdit::set_auto_indent_enabled(bool p_enabled) { auto_indent = p_enabled; }

bool TextEdit::is_auto_indent_enabled() const { return auto_indent; }

void TextEdit::set_auto_indent_prefixes(const Vector<String>& p_prefixes)
{
	auto_indent_prefixes.clear();
	for (int i = 0; i < p_prefixes.size(); i++) {
		const String prefix = p_prefixes[i];
		if (!prefix.is_empty()) {
			auto_indent_prefixes.insert(prefix[0]);
		}
	}
}

Vector<String> TextEdit::get_auto_indent_prefixes() const
{
	Vector<String> prefixes;
	for (const char32_t& E : auto_indent_prefixes) {
		prefixes.push_back(String::chr(E));
	}
	return prefixes;
}

int TextEdit::_calculate_spaces_till_next_left_indent(int p_column) const
{
	int spaces_till_indent = p_column % indent_size;
	if (spaces_till_indent == 0) {
		spaces_till_indent = indent_size;
	}
	return spaces_till_indent;
}

int TextEdit::_calculate_spaces_till_next_right_indent(int p_column) const
{
	return indent_size - p_column % indent_size;
}

void TextEdit::set_auto_brace_completion_enabled(bool p_enabled)
{
	auto_brace_completion_enabled = p_enabled;
}

bool TextEdit::is_auto_brace_completion_enabled() const
{
	return auto_brace_completion_enabled;
}

void TextEdit::set_highlight_matching_braces_enabled(bool p_enabled)
{
	highlight_matching_braces_enabled = p_enabled;
	queue_redraw();
}

bool TextEdit::is_highlight_matching_braces_enabled() const
{
	return highlight_matching_braces_enabled;
}

void TextEdit::add_auto_brace_completion_pair(const String& p_open_key, const String& p_close_key)
{
	ERR_FAIL_COND_MSG(p_open_key.is_empty(), "auto brace completion open key cannot be empty");
	ERR_FAIL_COND_MSG(p_close_key.is_empty(), "auto brace completion close key cannot be empty");

	for (int i = 0; i < p_open_key.length(); i++) {
		ERR_FAIL_COND_MSG(
			!is_symbol(p_open_key[i]), "auto brace completion open key must be a symbol");
	}
	for (int i = 0; i < p_close_key.length(); i++) {
		ERR_FAIL_COND_MSG(
			!is_symbol(p_close_key[i]), "auto brace completion close key must be a symbol");
	}

	int at = 0;
	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		ERR_FAIL_COND_MSG(auto_brace_completion_pairs[i].first == p_open_key,
			"auto brace completion open key '" + p_open_key + "' already exists.");
		if (p_open_key.length() < auto_brace_completion_pairs[i].first.length()) {
			at++;
		}
	}

	auto_brace_completion_pairs.insert(at, BracePair(p_open_key, p_close_key));
}

bool TextEdit::has_auto_brace_completion_open_key(const String& p_open_key) const
{
	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		if (auto_brace_completion_pairs[i].first == p_open_key) {
			return true;
		}
	}
	return false;
}

bool TextEdit::has_auto_brace_completion_close_key(const String& p_close_key) const
{
	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		if (auto_brace_completion_pairs[i].second == p_close_key) {
			return true;
		}
	}
	return false;
}

String TextEdit::get_auto_brace_completion_close_key(const String& p_open_key) const
{
	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		if (auto_brace_completion_pairs[i].first == p_open_key) {
			return auto_brace_completion_pairs[i].second;
		}
	}
	return String();
}

void TextEdit::_update_draw_main_gutter()
{
	_ensure_code_gutters();
	set_gutter_draw(
		main_gutter, draw_breakpoints || draw_bookmarks || draw_executing_lines);
	int main_gutter_width = get_line_height() / (_is_bookmark_only() ? 2 : 1);
	set_gutter_width(main_gutter, main_gutter_width);
}

void TextEdit::set_draw_breakpoints_gutter(bool p_draw)
{
	_ensure_code_gutters();
	draw_breakpoints = p_draw;
	set_gutter_clickable(main_gutter, p_draw);
	_update_draw_main_gutter();
}

bool TextEdit::is_drawing_breakpoints_gutter() const { return draw_breakpoints; }

void TextEdit::set_draw_bookmarks_gutter(bool p_draw)
{
	_ensure_code_gutters();
	draw_bookmarks = p_draw;
	_update_draw_main_gutter();
}

bool TextEdit::is_drawing_bookmarks_gutter() const { return draw_bookmarks; }

void TextEdit::set_draw_executing_lines_gutter(bool p_draw)
{
	_ensure_code_gutters();
	draw_executing_lines = p_draw;
	_update_draw_main_gutter();
}

bool TextEdit::is_drawing_executing_lines_gutter() const { return draw_executing_lines; }

void TextEdit::_main_gutter_draw_callback(int p_line, int p_gutter, const Rect2& p_region)
{
	bool hovering = get_hovered_gutter() == Vector2i(main_gutter, p_line);
	RID ci = get_text_canvas_item();
	if (draw_breakpoints && tc_breakpoint_icon.is_valid()) {
		bool breakpointed = is_line_breakpointed(p_line);
		bool shift_pressed = Input::is_key_pressed(Key::SHIFT);

		if (breakpointed || (hovering && !is_dragging_cursor() && !shift_pressed)) {
			int padding = p_region.size.x / 6;

			Color use_color = tc_breakpoint_color;
			if (hovering && !shift_pressed) {
				use_color = breakpointed ? use_color.lightened(0.3) : use_color.darkened(0.5);
			}
			Rect2 icon_region = p_region;
			icon_region.position += Point2(padding, padding);
			icon_region.size -= Point2(padding, padding) * 2;
			tc_breakpoint_icon->draw_rect(ci, icon_region, false, use_color);
		}
	}

	if (draw_bookmarks && tc_bookmark_icon.is_valid()) {
		bool bookmarked = is_line_bookmarked(p_line);
		bool shift_pressed = Input::is_key_pressed(Key::SHIFT);

		if (bookmarked || (hovering && !is_dragging_cursor() && shift_pressed)) {
			int horizontal_padding = p_region.size.x / (_is_bookmark_only() ? 8 : 2);
			int vertical_padding = p_region.size.y / 4;

			Color use_color = tc_bookmark_color;
			if (hovering && shift_pressed) {
				use_color = bookmarked ? use_color.lightened(0.3) : use_color.darkened(0.5);
			}
			Rect2 icon_region = p_region;
			icon_region.position += Point2(horizontal_padding, 0);
			icon_region.size -= Point2(horizontal_padding * 1.1, vertical_padding);
			tc_bookmark_icon->draw_rect(ci, icon_region, false, use_color);
		}
	}

	if (draw_executing_lines && is_line_executing(p_line) &&
		tc_executing_line_icon.is_valid()) {
		int horizontal_padding = p_region.size.x / 10;
		int vertical_padding = p_region.size.y / 4;

		Rect2 icon_region = p_region;
		icon_region.position += Point2(horizontal_padding, vertical_padding);
		icon_region.size -= Point2(horizontal_padding, vertical_padding) * 2;
		tc_executing_line_icon->draw_rect(
			ci, icon_region, false, tc_executing_line_color);
	}
}

void TextEdit::set_line_as_breakpoint(int p_line, bool p_breakpointed)
{
	ERR_FAIL_INDEX(p_line, get_line_count());
	if (p_breakpointed) {
		breakpointed_lines[p_line] = true;
	}
	else {
		breakpointed_lines.erase(p_line);
	}
	queue_redraw();
}

bool TextEdit::is_line_breakpointed(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, get_line_count(), false);
	return breakpointed_lines.has(p_line) && breakpointed_lines[p_line];
}

void TextEdit::clear_breakpointed_lines()
{
	for (int i = 0; i < get_line_count(); i++) {
		if (is_line_breakpointed(i)) {
			set_line_as_breakpoint(i, false);
		}
	}
}

PackedInt32Array TextEdit::get_breakpointed_lines() const
{
	PackedInt32Array ret;
	for (int i = 0; i < get_line_count(); i++) {
		if (is_line_breakpointed(i)) {
			ret.append(i);
		}
	}
	return ret;
}

void TextEdit::set_line_as_bookmarked(int p_line, bool p_bookmarked)
{
	ERR_FAIL_INDEX(p_line, get_line_count());
	if (p_bookmarked) {
		bookmarked_lines[p_line] = true;
	}
	else {
		bookmarked_lines.erase(p_line);
	}
	queue_redraw();
}

bool TextEdit::is_line_bookmarked(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, get_line_count(), false);
	return bookmarked_lines.has(p_line) && bookmarked_lines[p_line];
}

void TextEdit::clear_bookmarked_lines()
{
	for (int i = 0; i < get_line_count(); i++) {
		if (is_line_bookmarked(i)) {
			set_line_as_bookmarked(i, false);
		}
	}
}

PackedInt32Array TextEdit::get_bookmarked_lines() const
{
	PackedInt32Array ret;
	for (int i = 0; i < get_line_count(); i++) {
		if (is_line_bookmarked(i)) {
			ret.append(i);
		}
	}
	return ret;
}

void TextEdit::set_line_as_executing(int p_line, bool p_executing)
{
	ERR_FAIL_INDEX(p_line, get_line_count());
	if (p_executing) {
		executing_lines[p_line] = true;
	}
	else {
		executing_lines.erase(p_line);
	}
	queue_redraw();
}

bool TextEdit::is_line_executing(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, get_line_count(), false);
	return executing_lines.has(p_line) && executing_lines[p_line];
}

void TextEdit::clear_executing_lines()
{
	for (int i = 0; i < get_line_count(); i++) {
		if (is_line_executing(i)) {
			set_line_as_executing(i, false);
		}
	}
}

PackedInt32Array TextEdit::get_executing_lines() const
{
	PackedInt32Array ret;
	for (int i = 0; i < get_line_count(); i++) {
		if (is_line_executing(i)) {
			ret.append(i);
		}
	}
	return ret;
}

void TextEdit::set_draw_line_numbers(bool p_draw)
{
	_ensure_code_gutters();
	set_gutter_draw(line_number_gutter, p_draw);
}

bool TextEdit::is_draw_line_numbers_enabled() const
{
	return line_number_gutter != -1 && is_gutter_drawn(line_number_gutter);
}

void TextEdit::set_line_numbers_zero_padded(bool p_zero_padded)
{
	String new_line_number_padding = p_zero_padded ? "0" : " ";
	if (line_number_padding == new_line_number_padding) {
		return;
	}
	line_number_padding = new_line_number_padding;
	_clear_line_number_text_cache();
	queue_redraw();
}

bool TextEdit::is_line_numbers_zero_padded() const { return line_number_padding == "0"; }

void TextEdit::set_line_numbers_min_digits(int p_count)
{
	int new_min = MAX(1, p_count);
	if (line_numbers_min_digits == new_min) {
		return;
	}
	line_numbers_min_digits = new_min;
	line_number_digits = MAX(line_number_digits, line_numbers_min_digits);
	_clear_line_number_text_cache();
	_update_line_number_gutter_width();
}

int TextEdit::get_line_numbers_min_digits() const { return line_numbers_min_digits; }

void TextEdit::_clear_line_number_text_cache()
{
	for (const KeyValue<int, RID>& KV : line_number_text_cache) {
		TS->free_rid(KV.value);
	}
	line_number_text_cache.clear();
}

void TextEdit::_update_line_number_gutter_width()
{
	if (line_number_gutter == -1 || tc_font.is_null()) {
		return;
	}
	int width_in_chars =
		line_number_digits +
		(!is_drawing_fold_gutter() ? 1 : 0); // Extra padding if there is no fold gutter.
	set_gutter_width(line_number_gutter,
		width_in_chars * tc_font->get_char_size('0', tc_font_size).width);
}

void TextEdit::set_draw_fold_gutter(bool p_draw)
{
	_ensure_code_gutters();
	set_gutter_draw(fold_gutter, p_draw);
	_update_line_number_gutter_width();
}

bool TextEdit::is_drawing_fold_gutter() const
{
	return fold_gutter != -1 && is_gutter_drawn(fold_gutter);
}

void TextEdit::_fold_gutter_draw_callback(int p_line, int p_gutter, Rect2 p_region)
{
	if (!can_fold_line(p_line) && !is_line_folded(p_line)) {
		set_line_gutter_clickable(p_line, fold_gutter, false);
		return;
	}
	set_line_gutter_clickable(p_line, fold_gutter, true);
	RID ci = get_text_canvas_item();

	int horizontal_padding = p_region.size.x / 10;
	int vertical_padding = p_region.size.y / 6;

	p_region.position += Point2(horizontal_padding, vertical_padding);
	p_region.size -= Point2(horizontal_padding, vertical_padding) * 2;

	bool can_fold = can_fold_line(p_line);

	if (is_line_code_region_start(p_line)) {
		Color region_icon_color = tc_folded_code_region_color;
		region_icon_color.a = MAX(region_icon_color.a, 0.4f);
		if (can_fold) {
			tc_can_fold_code_region_icon->draw_rect(
				ci, p_region, false, region_icon_color);
		}
		else {
			tc_folded_code_region_icon->draw_rect(ci, p_region, false, region_icon_color);
		}
		return;
	}
	if (can_fold) {
		tc_can_fold_icon->draw_rect(ci, p_region, false, tc_code_folding_color);
		return;
	}
	tc_folded_icon->draw_rect(ci, p_region, false, tc_code_folding_color);
}

void TextEdit::set_line_folding_enabled(bool p_enabled)
{
	line_folding_enabled = p_enabled;
	_set_hiding_enabled(p_enabled);
}

bool TextEdit::is_line_folding_enabled() const { return line_folding_enabled; }

bool TextEdit::can_fold_line(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, get_line_count(), false);
	if (!line_folding_enabled) {
		return false;
	}

	if (p_line + 1 >= get_line_count() || get_line(p_line).strip_edges().is_empty()) {
		return false;
	}

	if (_is_line_hidden(p_line) || is_line_folded(p_line)) {
		return false;
	}

	// Check for code region.
	if (is_line_code_region_end(p_line)) {
		return false;
	}
	if (is_line_code_region_start(p_line)) {
		int region_level = 0;
		// Check if there is a valid end region tag.
		for (int next_line = p_line + 1; next_line < get_line_count(); next_line++) {
			if (is_line_code_region_end(next_line)) {
				region_level -= 1;
				if (region_level == -1) {
					return true;
				}
			}
			if (is_line_code_region_start(next_line)) {
				region_level += 1;
			}
		}
		return false;
	}

	/* Check for full multiline line or block strings / comments. */
	int in_comment = is_in_comment(p_line);
	int in_string = (in_comment == -1) ? is_in_string(p_line) : -1;
	if (in_string != -1 || in_comment != -1) {
		if (get_delimiter_start_position(p_line, get_line(p_line).size() - 1).y != p_line) {
			return false;
		}

		int delimiter_end_line = get_delimiter_end_position(p_line, get_line(p_line).size() - 1).y;
		/* No end line, therefore we have a multiline region over the rest of the file. */
		if (delimiter_end_line == -1) {
			return true;
		}
		/* End line is the same therefore we have a block. */
		if (delimiter_end_line == p_line) {
			/* Check we are the start of the block. */
			if (p_line - 1 >= 0) {
				if ((in_string != -1 && is_in_string(p_line - 1) != -1) ||
					(in_comment != -1 && is_in_comment(p_line - 1) != -1 &&
						!is_line_code_region_start(p_line - 1) &&
						!is_line_code_region_end(p_line - 1))) {
					return false;
				}
			}
			/* Check it continues for at least one line. */
			return ((in_string != -1 && is_in_string(p_line + 1) != -1) ||
					(in_comment != -1 && is_in_comment(p_line + 1) != -1 &&
						!is_line_code_region_start(p_line + 1) &&
						!is_line_code_region_end(p_line + 1)));
		}
		return ((in_string != -1 && is_in_string(delimiter_end_line) != -1) ||
				(in_comment != -1 && is_in_comment(delimiter_end_line) != -1));
	}

	/* Otherwise check indent levels. */
	int start_indent = get_indent_level(p_line);
	for (int i = p_line + 1; i < get_line_count(); i++) {
		if (is_in_string(i) != -1 || is_in_comment(i) != -1 ||
			get_line(i).strip_edges().is_empty()) {
			continue;
		}
		return (get_indent_level(i) > start_indent);
	}
	return false;
}

bool TextEdit::_fold_line(int p_line)
{
	ERR_FAIL_INDEX_V(p_line, get_line_count(), false);
	if (!is_line_folding_enabled() || !can_fold_line(p_line)) {
		return false;
	}

	/* Find the last line to be hidden. */
	const int line_count = get_line_count() - 1;
	int end_line = line_count;

	// Fold code region.
	if (is_line_code_region_start(p_line)) {
		int region_level = 0;
		for (int endregion_line = p_line + 1; endregion_line < get_line_count(); endregion_line++) {
			if (is_line_code_region_start(endregion_line)) {
				region_level += 1;
			}
			if (is_line_code_region_end(endregion_line)) {
				region_level -= 1;
				if (region_level == -1) {
					end_line = endregion_line;
					break;
				}
			}
		}
		set_line_background_color(p_line, tc_folded_code_region_color);
	}

	int in_comment = is_in_comment(p_line);
	int in_string = (in_comment == -1) ? is_in_string(p_line) : -1;
	if (!is_line_code_region_start(p_line)) {
		if (in_string != -1 || in_comment != -1) {
			end_line = get_delimiter_end_position(p_line, get_line(p_line).size() - 1).y;
			// End line is the same therefore we have a block of single line delimiters.
			if (end_line == p_line) {
				for (int i = p_line + 1; i <= line_count; i++) {
					if ((in_string != -1 && is_in_string(i) == -1) ||
						(in_comment != -1 && is_in_comment(i) == -1)) {
						break;
					}
					if (in_comment != -1 &&
						(is_line_code_region_start(i) || is_line_code_region_end(i))) {
						// A code region tag should split a comment block, ending it early.
						break;
					}
					end_line = i;
				}
			}
		}
		else {
			int start_indent = get_indent_level(p_line);
			for (int i = p_line + 1; i <= line_count; i++) {
				if (get_line(i).strip_edges().is_empty()) {
					continue;
				}
				if (get_indent_level(i) > start_indent) {
					end_line = i;
					continue;
				}
				if (is_in_string(i) == -1 && is_in_comment(i) == -1) {
					break;
				}
			}
		}
	}

	for (int i = p_line + 1; i <= end_line; i++) {
		_set_line_as_hidden(i, true);
	}

	// Collapse any carets in the hidden area.
	collapse_carets(p_line, get_line(p_line).length(), end_line, get_line(end_line).length(), true);

	return true;
}

bool TextEdit::_unfold_line(int p_line)
{
	ERR_FAIL_INDEX_V(p_line, get_line_count(), false);
	if (!is_line_folded(p_line) && !_is_line_hidden(p_line)) {
		return false;
	}

	int fold_start = p_line;
	for (; fold_start > 0; fold_start--) {
		if (is_line_folded(fold_start)) {
			break;
		}
	}
	fold_start = is_line_folded(fold_start) ? fold_start : p_line;

	for (int i = fold_start + 1; i < get_line_count(); i++) {
		if (!_is_line_hidden(i)) {
			break;
		}
		_set_line_as_hidden(i, false);
		if (is_line_code_region_start(i - 1)) {
			set_line_background_color(i - 1, Color(0.0, 0.0, 0.0, 0.0));
		}
	}
	return true;
}

void TextEdit::fold_line(int p_line)
{
	if (_fold_line(p_line)) {
		queue_redraw();
	}
}

void TextEdit::unfold_line(int p_line)
{
	if (_unfold_line(p_line)) {
		queue_redraw();
	}
}

void TextEdit::fold_all_lines()
{
	bool any_folded = false;
	for (int i = 0; i < get_line_count(); i++) {
		any_folded |= _fold_line(i);
	}
	if (any_folded) {
		queue_redraw();
	}
}

void TextEdit::unfold_all_lines()
{
	bool any_unfolded = false;
	for (int i = 0; i < get_line_count(); i++) {
		any_unfolded |= _unfold_line(i);
	}
	if (any_unfolded) {
		queue_redraw();
	}
}

void TextEdit::toggle_foldable_line(int p_line)
{
	ERR_FAIL_INDEX(p_line, get_line_count());
	if (is_line_folded(p_line)) {
		unfold_line(p_line);
		return;
	}
	fold_line(p_line);
}

void TextEdit::toggle_foldable_lines_at_carets()
{
	begin_multicaret_edit();
	int previous_line = -1;
	Vector<int> sorted = get_sorted_carets();
	for (int caret_idx : sorted) {
		if (multicaret_edit_ignore_caret(caret_idx)) {
			continue;
		}
		int line_idx = get_caret_line(caret_idx);
		if (line_idx != previous_line) {
			toggle_foldable_line(line_idx);
			previous_line = line_idx;
		}
	}
	end_multicaret_edit();
}

int TextEdit::get_folded_line_header(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, get_line_count(), 0);
	// Search for the first non hidden line.
	while (p_line > 0) {
		if (!_is_line_hidden(p_line)) {
			break;
		}
		p_line--;
	}
	return p_line;
}

bool TextEdit::is_line_folded(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, get_line_count(), false);
	return p_line + 1 < get_line_count() && !_is_line_hidden(p_line) && _is_line_hidden(p_line + 1);
}

Vector<int> TextEdit::get_folded_lines_bind() const
{
	Vector<int> folded_lines;
	for (int i = 0; i < get_line_count(); i++) {
		if (is_line_folded(i)) {
			folded_lines.push_back(i);
		}
	}
	return folded_lines;
}

PackedInt32Array TextEdit::get_folded_lines() const
{
	PackedInt32Array folded_lines;
	for (int i = 0; i < get_line_count(); i++) {
		if (is_line_folded(i)) {
			folded_lines.push_back(i);
		}
	}
	return folded_lines;
}

void TextEdit::create_code_region() {}

String TextEdit::get_code_region_start_tag() const { return code_region_start_tag; }

String TextEdit::get_code_region_end_tag() const { return code_region_end_tag; }

void TextEdit::set_code_region_tags(const String& p_start, const String& p_end)
{
	ERR_FAIL_COND_MSG(p_start == p_end, "Starting and ending region tags cannot be identical.");
	ERR_FAIL_COND_MSG(p_start.is_empty(), "Starting region tag cannot be empty.");
	ERR_FAIL_COND_MSG(p_end.is_empty(), "Ending region tag cannot be empty.");
	code_region_start_tag = p_start;
	code_region_end_tag = p_end;
	_update_code_region_tags();
}

bool TextEdit::is_line_code_region_start(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, get_line_count(), false);
	if (code_region_start_string.is_empty()) {
		return false;
	}
	if (is_in_string(p_line) != -1) {
		return false;
	}
	Vector<String> split = get_line(p_line).strip_edges().split_spaces(1);
	return split.size() > 0 && split[0] == code_region_start_string;
}

bool TextEdit::is_line_code_region_end(int p_line) const
{
	ERR_FAIL_INDEX_V(p_line, get_line_count(), false);
	if (code_region_start_string.is_empty()) {
		return false;
	}
	if (is_in_string(p_line) != -1) {
		return false;
	}
	Vector<String> split = get_line(p_line).strip_edges().split_spaces(1);
	return split.size() > 0 && split[0] == code_region_end_string;
}

void TextEdit::add_string_delimiter(
	const String& p_start_key, const String& p_end_key, bool p_line_only)
{
	_add_delimiter(p_start_key, p_end_key, p_line_only, TYPE_STRING);
}

void TextEdit::remove_string_delimiter(const String& p_start_key)
{
	_remove_delimiter(p_start_key, TYPE_STRING);
}

bool TextEdit::has_string_delimiter(const String& p_start_key) const
{
	return _has_delimiter(p_start_key, TYPE_STRING);
}

void TextEdit::set_string_delimiters(const Vector<String>& p_string_delimiters)
{
	_set_delimiters(p_string_delimiters, TYPE_STRING);
}

void TextEdit::clear_string_delimiters() { _clear_delimiters(TYPE_STRING); }

Vector<String> TextEdit::get_string_delimiters() const
{
	return _get_delimiters(TYPE_STRING);
}

int TextEdit::is_in_string(int p_line, int p_column) const
{
	return _is_in_delimiter(p_line, p_column, TYPE_STRING);
}

void TextEdit::add_comment_delimiter(
	const String& p_start_key, const String& p_end_key, bool p_line_only)
{
	_add_delimiter(p_start_key, p_end_key, p_line_only, TYPE_COMMENT);
}

void TextEdit::remove_comment_delimiter(const String& p_start_key)
{
	_remove_delimiter(p_start_key, TYPE_COMMENT);
}

bool TextEdit::has_comment_delimiter(const String& p_start_key) const
{
	return _has_delimiter(p_start_key, TYPE_COMMENT);
}

void TextEdit::set_comment_delimiters(const Vector<String>& p_comment_delimiters)
{
	_set_delimiters(p_comment_delimiters, TYPE_COMMENT);
}

void TextEdit::clear_comment_delimiters() { _clear_delimiters(TYPE_COMMENT); }

Vector<String> TextEdit::get_comment_delimiters() const
{
	return _get_delimiters(TYPE_COMMENT);
}

int TextEdit::is_in_comment(int p_line, int p_column) const
{
	return _is_in_delimiter(p_line, p_column, TYPE_COMMENT);
}

String TextEdit::get_delimiter_start_key(int p_delimiter_idx) const
{
	ERR_FAIL_INDEX_V(p_delimiter_idx, delimiters.size(), "");
	return delimiters[p_delimiter_idx].second.first;
}

String TextEdit::get_delimiter_end_key(int p_delimiter_idx) const
{
	ERR_FAIL_INDEX_V(p_delimiter_idx, delimiters.size(), "");
	return delimiters[p_delimiter_idx].second.second;
}

Point2 TextEdit::get_delimiter_start_position(int p_line, int p_column) const
{
	if (delimiters.is_empty()) {
		return Point2(-1, -1);
	}
	ERR_FAIL_INDEX_V(p_line, get_line_count(), Point2(-1, -1));
	ERR_FAIL_COND_V(p_column - 1 > get_line(p_line).size(), Point2(-1, -1));

	Point2 start_position;
	start_position.y = -1;
	start_position.x = -1;

	bool in_region = ((p_line <= 0 || delimiter_cache[p_line - 1].size() < 1)
							 ? -1
							 : delimiter_cache[p_line - 1].back()->get()) != -1;

	/* Check the keys for this line. */
	for (const KeyValue<int, int>& E : delimiter_cache[p_line]) {
		if (E.key > p_column) {
			break;
		}
		in_region = E.value != -1;
		start_position.x = in_region ? E.key : -1;
	}

	/* Region was found on this line and is not a multiline continuation. */
	int line_length = get_line(p_line).length();
	if (start_position.x != -1 && line_length > 0 && start_position.x != line_length + 1) {
		start_position.y = p_line;
		return start_position;
	}

	/* Not in a region */
	if (!in_region) {
		return start_position;
	}

	/* Region starts on a previous line */
	for (int i = p_line - 1; i >= 0; i--) {
		if (delimiter_cache[i].size() < 1) {
			continue;
		}
		start_position.y = i;
		start_position.x = delimiter_cache[i].back()->key();

		/* Make sure it's not a multiline continuation. */
		line_length = get_line(i).length();
		if (line_length > 0 && start_position.x != line_length + 1) {
			break;
		}
	}
	return start_position;
}

Point2 TextEdit::get_delimiter_end_position(int p_line, int p_column) const
{
	if (delimiters.is_empty()) {
		return Point2(-1, -1);
	}
	ERR_FAIL_INDEX_V(p_line, get_line_count(), Point2(-1, -1));
	ERR_FAIL_COND_V(p_column - 1 > get_line(p_line).size(), Point2(-1, -1));

	Point2 end_position;
	end_position.y = -1;
	end_position.x = -1;

	int region = (p_line <= 0 || delimiter_cache[p_line - 1].size() < 1)
					 ? -1
					 : delimiter_cache[p_line - 1].back()->value();

	/* Check the keys for this line. */
	for (const KeyValue<int, int>& E : delimiter_cache[p_line]) {
		end_position.x = (E.value == -1) ? E.key : -1;
		if (E.key > p_column) {
			break;
		}
		region = E.value;
	}

	/* Region was found on this line and is not a multiline continuation. */
	if (region != -1 && end_position.x != -1 &&
		(delimiters[region].first.second || end_position.x != get_line(p_line).length() + 1)) {
		end_position.y = p_line;
		return end_position;
	}

	/* Not in a region */
	if (region == -1) {
		end_position.x = -1;
		return end_position;
	}

	/* Region ends on a later line */
	for (int i = p_line + 1; i < get_line_count(); i++) {
		if (delimiter_cache[i].size() < 1 || delimiter_cache[i].front()->value() != -1) {
			continue;
		}
		end_position.x = delimiter_cache[i].front()->key();

		/* Make sure it's not a multiline continuation. */
		if (get_line(i).length() > 0 && end_position.x != get_line(i).length() + 1) {
			end_position.y = i;
			break;
		}
		end_position.x = -1;
	}
	return end_position;
}

void TextEdit::set_code_hint(const String& p_hint)
{
	if (code_hint == p_hint) {
		return;
	}
	code_hint = p_hint;
	code_hint_xpos = -0xFFFF;
	queue_redraw();
}

void TextEdit::set_code_hint_draw_below(bool p_below)
{
	if (code_hint_draw_below == p_below) {
		return;
	}
	code_hint_draw_below = p_below;
	queue_redraw();
}

void TextEdit::set_code_completion_enabled(bool p_enable)
{
	code_completion_enabled = p_enable;
}

bool TextEdit::is_code_completion_enabled() const { return code_completion_enabled; }

void TextEdit::set_code_completion_prefixes(const Vector<String>& p_prefixes)
{
	code_completion_prefixes.clear();
	for (int i = 0; i < p_prefixes.size(); i++) {
		const String prefix = p_prefixes[i];
		if (!prefix.is_empty()) {
			code_completion_prefixes.insert(prefix[0]);
		}
	}
}

Vector<String> TextEdit::get_code_completion_prefixes() const
{
	Vector<String> prefixes;
	for (const char32_t& E : code_completion_prefixes) {
		prefixes.push_back(String::chr(E));
	}
	return prefixes;
}

String TextEdit::get_text_for_code_completion() const
{
	StringBuilder completion_text;
	const int text_size = get_line_count();
	for (int i = 0; i < text_size; i++) {
		String line = get_line(i);

		if (i == get_caret_line()) {
			completion_text += line.substr(0, get_caret_column());
			/* Not unicode, represents the caret. */
			completion_text += String::chr(0xFFFF);
			completion_text += line.substr(get_caret_column());
		}
		else {
			completion_text += line;
		}

		if (i != text_size - 1) {
			completion_text += "\n";
		}
	}
	return completion_text.as_string();
}

void TextEdit::request_code_completion(bool) {}

void TextEdit::update_code_completion_options(bool) {}

int TextEdit::get_code_completion_selected_index() const
{
	return (code_completion_active) ? code_completion_current_selected : -1;
}

void TextEdit::set_code_completion_selected_index(int p_index)
{
	if (!code_completion_active) {
		return;
	}
	code_completion_current_selected = p_index;
}

void TextEdit::confirm_code_completion(bool) {}

void TextEdit::cancel_code_completion() { code_completion_active = false; }

void TextEdit::set_line_length_guidelines(Vector<int> p_guideline_columns)
{
	line_length_guideline_columns = p_guideline_columns;
	queue_redraw();
}

Vector<int> TextEdit::get_line_length_guidelines() const
{
	return line_length_guideline_columns;
}

void TextEdit::set_symbol_lookup_on_click_enabled(bool p_enabled)
{
	symbol_lookup_on_click_enabled = p_enabled;
	set_symbol_lookup_word_as_valid(false);
}

bool TextEdit::is_symbol_lookup_on_click_enabled() const
{
	return symbol_lookup_on_click_enabled;
}

String TextEdit::get_text_for_symbol_lookup() const
{
	Point2i mp = get_local_mouse_pos();
	Point2i pos = get_line_column_at_pos(mp, false, false);
	int line = pos.y;
	int col = pos.x;

	if (line == -1) {
		return String();
	}

	return get_text_with_cursor_char(line, col);
}

String TextEdit::get_text_with_cursor_char(int p_line, int p_column) const
{
	const int text_size = get_line_count();
	StringBuilder result;
	for (int i = 0; i < text_size; i++) {
		String line_text = get_line(i);
		if (i == p_line && p_column >= 0 && p_column <= line_text.size()) {
			result += line_text.substr(0, p_column);
			/* Not unicode, represents the cursor. */
			result += String::chr(0xFFFF);
			result += line_text.substr(p_column);
		}
		else {
			result += line_text;
		}

		if (i != text_size - 1) {
			result += "\n";
		}
	}

	return result.as_string();
}

String TextEdit::get_lookup_word(int p_line, int p_column) const
{
	if (p_line < 0 || p_column < 0) {
		return String();
	}
	if (is_in_string(p_line, p_column) != -1) {
		// Return the string in case it is a path.
		Point2 start_pos = get_delimiter_start_position(p_line, p_column);
		Point2 end_pos = get_delimiter_end_position(p_line, p_column);
		int start_line = start_pos.y;
		int start_column = start_pos.x;
		int end_line = end_pos.y;
		int end_column = end_pos.x;
		if (start_line == end_line && start_column >= 0 && end_column >= 0) {
			return get_line(start_line).substr(start_column, end_column - start_column - 1);
		}
	}
	return get_word(p_line, p_column);
}

void TextEdit::set_symbol_lookup_word_as_valid(bool p_valid)
{
	symbol_lookup_word = p_valid ? symbol_lookup_new_word : "";
	symbol_lookup_new_word = "";
	if (lookup_symbol_word != symbol_lookup_word) {
		_set_symbol_lookup_word(symbol_lookup_word);
	}
}

void TextEdit::set_symbol_tooltip_on_hover_enabled(bool p_enabled)
{
	symbol_tooltip_on_hover_enabled = p_enabled;
	if (!p_enabled && symbol_tooltip_timer) {
		symbol_tooltip_timer->stop();
	}
}

bool TextEdit::is_symbol_tooltip_on_hover_enabled() const
{
	return symbol_tooltip_on_hover_enabled;
}

int TextEdit::_get_auto_brace_pair_open_at_pos(int p_line, int p_col)
{
	const String& line = get_line(p_line);
	int caret_col = MIN(p_col, line.length());

	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		const String& open_key = auto_brace_completion_pairs[i].first;
		if (caret_col < open_key.length()) {
			continue;
		}

		bool is_match = true;
		for (int j = 0; j < open_key.length(); j++) {
			if (line[(caret_col - 1) - j] != open_key[(open_key.length() - 1) - j]) {
				is_match = false;
				break;
			}
		}

		if (is_match) {
			return i;
		}
	}
	return -1;
}

int TextEdit::_get_auto_brace_pair_close_at_pos(int p_line, int p_col)
{
	const String& line = get_line(p_line);

	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		if (p_col + auto_brace_completion_pairs[i].second.length() > line.length()) {
			continue;
		}

		bool is_match = true;
		for (int j = 0; j < auto_brace_completion_pairs[i].second.length(); j++) {
			if (line[p_col + j] != auto_brace_completion_pairs[i].second[j]) {
				is_match = false;
				break;
			}
		}

		if (is_match) {
			return i;
		}
	}
	return -1;
}

void TextEdit::_gutter_clicked(int p_line, int p_gutter)
{
	if (!code_mode) {
		return;
	}
	bool shift_pressed = Input::is_key_pressed(Key::SHIFT);

	if (p_gutter == main_gutter) {
		if (draw_breakpoints && !shift_pressed) {
			set_line_as_breakpoint(p_line, !is_line_breakpointed(p_line));
		}
		else if (draw_bookmarks && shift_pressed) {
			set_line_as_bookmarked(p_line, !is_line_bookmarked(p_line));
		}
		return;
	}

	if (p_gutter == line_number_gutter) {
		remove_secondary_carets();
		set_selection_mode(TextEdit::SelectionMode::SELECTION_MODE_LINE);
		if (p_line == get_line_count() - 1) {
			select(p_line, 0, p_line, INT_MAX);
		}
		else {
			select(p_line, 0, p_line + 1, 0);
		}
		return;
	}

	if (p_gutter == fold_gutter) {
		if (is_line_folded(p_line)) {
			unfold_line(p_line);
		}
		else if (can_fold_line(p_line)) {
			fold_line(p_line);
		}
		return;
	}
}

void TextEdit::_update_gutter_indexes()
{
	for (int i = 0; i < get_gutter_count(); i++) {
		if (get_gutter_name(i) == "main_gutter") {
			main_gutter = i;
			continue;
		}

		if (get_gutter_name(i) == "line_numbers") {
			line_number_gutter = i;
			continue;
		}

		if (get_gutter_name(i) == "fold_gutter") {
			fold_gutter = i;
			continue;
		}
	}
}

void TextEdit::_update_code_region_tags()
{
	code_region_start_string = "";
	code_region_end_string = "";

	if (code_region_start_tag.is_empty() || code_region_end_tag.is_empty()) {
		return;
	}

	// A shorter delimiter has higher priority.
	for (int i = delimiters.size() - 1; i >= 0; i--) {
		if (delimiters[i].first.first != DelimiterType::TYPE_COMMENT) {
			continue;
		}
		if (delimiters[i].second.second.is_empty() && delimiters[i].first.second == true) {
			code_region_start_string =
				delimiters[i].second.first + code_region_start_tag;
			code_region_end_string = delimiters[i].second.first + code_region_end_tag;
			return;
		}
	}
}

void TextEdit::_update_delimiter_cache(int p_from_line, int p_to_line)
{
	if (delimiters.is_empty()) {
		return;
	}

	int line_count = get_line_count();
	if (p_to_line == -1) {
		p_to_line = line_count;
	}

	int start_line = MIN(p_from_line, p_to_line);
	int end_line = MAX(p_from_line, p_to_line);

	/* Make sure delimiter_cache has all the lines. */
	if (start_line != end_line) {
		if (p_to_line < p_from_line) {
			for (int i = end_line; i > start_line; i--) {
				delimiter_cache.remove_at(i);
			}
		}
		else {
			for (int i = start_line; i < end_line; i++) {
				delimiter_cache.insert(i, RBMap<int, int>());
			}
		}
	}
	if (delimiter_cache.size() < line_count) {
		delimiter_cache.resize(line_count);
	}

	int in_region = -1;
	for (int i = start_line; i < MIN(end_line + 1, line_count); i++) {
		int current_end_region = (i < 0 || delimiter_cache[i].size() < 1)
									 ? -1
									 : delimiter_cache[i].back()->value();
		in_region = (i <= 0 || delimiter_cache[i - 1].size() < 1)
						? -1
						: delimiter_cache[i - 1].back()->value();

		const String& str = get_line(i);
		const int line_length = str.length();
		delimiter_cache.write[i].clear();

		if (str.length() == 0) {
			if (in_region != -1) {
				delimiter_cache.write[i][0] = in_region;
			}
			if (i == end_line && current_end_region != in_region) {
				end_line++;
				end_line = MIN(end_line, line_count);
			}
			continue;
		}

		int end_region = -1;
		for (int j = 0; j < line_length; j++) {
			int from = j;
			for (; from < line_length; from++) {
				if (str[from] == '\\') {
					from++;
					continue;
				}
				break;
			}

			/* check if we are in entering a region */
			bool same_line = false;
			if (in_region == -1) {
				for (int d = 0; d < delimiters.size(); d++) {
					/* check there is enough room */
					int chars_left = line_length - from;
					int start_key_length = delimiters[d].second.first.length();
					int end_key_length = delimiters[d].second.second.length();
					if (chars_left < start_key_length) {
						continue;
					}

					bool match = true;
					const char32_t* start_key = delimiters[d].second.first.get_data();
					for (int k = 0; k < start_key_length; k++) {
						if (start_key[k] != str[from + k]) {
							match = false;
							break;
						}
					}
					if (!match) {
						continue;
					}
					same_line = true;
					in_region = d;
					delimiter_cache.write[i][from + 1] = d;
					from += start_key_length;

					/* check if it's the whole line */
					if (end_key_length == 0 || delimiters[d].first.second ||
						from + end_key_length > line_length) {
						j = line_length;
						if (delimiters[d].first.second) {
							delimiter_cache.write[i][line_length + 1] = -1;
						}
						else {
							end_region = in_region;
						}
					}
					break;
				}

				if (j == line_length || in_region == -1) {
					continue;
				}
			}

			/* if we are in one find the end key */
			int region_end_index = -1;
			int end_key_length = delimiters[in_region].second.second.length();
			const char32_t* end_key = delimiters[in_region].second.second.get_data();
			for (; from < line_length; from++) {
				if (line_length - from < end_key_length) {
					break;
				}
				if (!is_symbol(str[from])) {
					continue;
				}
				if (str[from] == '\\') {
					from++;
					continue;
				}
				region_end_index = from;
				for (int k = 0; k < end_key_length; k++) {
					if (end_key[k] != str[from + k]) {
						region_end_index = -1;
						break;
					}
				}

				if (region_end_index != -1) {
					break;
				}
			}

			j = from + (end_key_length - 1);
			end_region = (region_end_index == -1) ? in_region : -1;
			if (!same_line || region_end_index != -1) {
				delimiter_cache.write[i][j + 1] = end_region;
			}
			in_region = -1;
		}

		if (i == end_line && current_end_region != end_region) {
			end_line++;
			end_line = MIN(end_line, line_count);
		}
	}
}

int TextEdit::_is_in_delimiter(int p_line, int p_column, DelimiterType p_type) const
{
	if (delimiters.is_empty() || p_line >= delimiter_cache.size()) {
		return -1;
	}
	ERR_FAIL_INDEX_V(p_line, get_line_count(), 0);

	int region = (p_line <= 0 || delimiter_cache[p_line - 1].size() < 1)
					 ? -1
					 : delimiter_cache[p_line - 1].back()->value();
	bool in_region = region != -1 && delimiters[region].first.first == p_type;
	for (RBMap<int, int>::Element* E = delimiter_cache[p_line].front(); E; E = E->next()) {
		/* If column is specified, loop until the key is larger then the column. */
		if (p_column != -1) {
			if (E->key() > p_column) {
				break;
			}
			in_region = E->value() != -1 && delimiters[E->value()].first.first == p_type;
			region = in_region ? E->value() : -1;
			continue;
		}

		/* If no column, calculate if the entire line is a region       */
		/* excluding whitespace.                                       */
		const String line = get_line(p_line);
		if (!in_region) {
			if (E->value() == -1 || delimiters[E->value()].first.first != p_type) {
				break;
			}

			region = E->value();
			in_region = true;
			for (int i = E->key() - 2; i >= 0; i--) {
				if (!is_whitespace(line[i])) {
					return -1;
				}
			}
		}

		if (delimiters[region].first.second) {
			return region;
		}

		int end_col = E->key();
		if (E->value() != -1) {
			if (!E->next()) {
				return region;
			}
			end_col = E->next()->key();
		}

		for (int i = end_col; i < line.length(); i++) {
			if (!is_whitespace(line[i])) {
				return -1;
			}
		}
		return region;
	}
	return in_region ? region : -1;
}

void TextEdit::_add_delimiter(
	const String& p_start_key, const String& p_end_key, bool p_line_only, DelimiterType p_type)
{
	if (!(Engine::is_editor_hint() && p_start_key == "null")) {
		ERR_FAIL_COND_MSG(p_start_key.is_empty(), "delimiter start key cannot be empty");

		for (int i = 0; i < p_start_key.length(); i++) {
			ERR_FAIL_COND_MSG(!is_symbol(p_start_key[i]), "delimiter must start with a symbol");
		}
	}

	if (p_end_key.length() > 0) {
		for (int i = 0; i < p_end_key.length(); i++) {
			ERR_FAIL_COND_MSG(!is_symbol(p_end_key[i]), "delimiter must end with a symbol");
		}
	}

	int at = 0;
	for (int i = 0; i < delimiters.size(); i++) {
		ERR_FAIL_COND_MSG(delimiters[i].second.first == p_start_key,
			"delimiter with start key '" + p_start_key + "' already exists.");
		if (p_start_key.length() < delimiters[i].second.first.length()) {
			at++;
		}
		else {
			break;
		}
	}

	Delimiter delimiter = {{p_type, p_line_only || p_end_key.is_empty()}, {p_start_key, p_end_key}};
	delimiters.insert(at, delimiter);
	if (!setting_delimiters) {
		delimiter_cache.clear();
		_update_delimiter_cache();
	}
	if (p_type == DelimiterType::TYPE_COMMENT) {
		_update_code_region_tags();
	}
}

void TextEdit::_remove_delimiter(const String& p_start_key, DelimiterType p_type)
{
	for (int i = 0; i < delimiters.size(); i++) {
		if (delimiters[i].second.first != p_start_key) {
			continue;
		}

		if (delimiters[i].first.first != p_type) {
			break;
		}

		delimiters.remove_at(i);
		if (!setting_delimiters) {
			delimiter_cache.clear();
			_update_delimiter_cache();
		}
		if (p_type == DelimiterType::TYPE_COMMENT) {
			_update_code_region_tags();
		}

		break;
	}
}

bool TextEdit::_has_delimiter(const String& p_start_key, DelimiterType p_type) const
{
	for (int i = 0; i < delimiters.size(); i++) {
		if (delimiters[i].second.first == p_start_key) {
			return delimiters[i].first.first == p_type;
		}
	}
	return false;
}

void TextEdit::_set_delimiters(const Vector<String>& p_delimiters, DelimiterType p_type)
{
	setting_delimiters = true;
	_clear_delimiters(p_type);
	for (int i = 0; i < p_delimiters.size(); i++) {
		String key = p_delimiters[i];
		if (key.is_empty()) {
			continue;
		}
		const String start_key = key.get_slicec(' ', 0);
		const String end_key = key.get_slice_count(" ") > 1 ? key.get_slicec(' ', 1) : String();
		_add_delimiter(start_key, end_key, end_key.is_empty(), p_type);
	}
	setting_delimiters = false;
	_update_delimiter_cache();
}

Vector<String> TextEdit::_get_delimiters(DelimiterType p_type) const
{
	Vector<String> ret;
	for (int i = 0; i < delimiters.size(); i++) {
		if (delimiters[i].first.first != p_type) {
			continue;
		}
		ret.push_back(delimiters[i].second.first +
					  (delimiters[i].second.second.is_empty() ? "" : " " + delimiters[i].second.second));
	}
	return ret;
}

void TextEdit::_clear_delimiters(DelimiterType p_type)
{
	for (int i = delimiters.size() - 1; i >= 0; i--) {
		if (delimiters[i].first.first == p_type) {
			delimiters.remove_at(i);
		}
	}
	delimiter_cache.clear();
	if (!setting_delimiters) {
		_update_delimiter_cache();
	}
	if (p_type == DelimiterType::TYPE_COMMENT) {
		_update_code_region_tags();
	}
}

void TextEdit::_code_lines_edited_from(int p_from_line, int p_to_line)
{
	_update_delimiter_cache(p_from_line, p_to_line);

	if (p_from_line == p_to_line) {
		return;
	}

	lines_edited_changed += p_to_line - p_from_line;
	lines_edited_from = (lines_edited_from == -1)
								 ? MIN(p_from_line, p_to_line)
								 : MIN(lines_edited_from, MIN(p_from_line, p_to_line));
	lines_edited_to = (lines_edited_to == -1)
							   ? MAX(p_from_line, p_to_line)
							   : MAX(lines_edited_from, MAX(p_from_line, p_to_line));
}

void TextEdit::_code_text_set()
{
	lines_edited_from = 0;
	lines_edited_to = 9999;
	_code_text_changed();
}

void TextEdit::_code_line_col_changed()
{
	if (!code_completion_active) {
		return;
	}

	if (get_caret_line() != code_completion_caret_line ||
		get_caret_column() != code_completion_caret_column) {
		cancel_code_completion();
	}
}

void TextEdit::_code_text_changed() {}

#ifndef DISABLE_DEPRECATED

void TextEdit::_set_selection_mode_bind_compat_86978(
	SelectionMode p_mode, int p_line, int p_column, int p_caret)
{
	set_selection_mode(p_mode);
}

Point2i TextEdit::_get_line_column_at_pos_bind_compat_100913(
	const Point2i& p_pos, bool p_allow_out_of_bounds) const
{
	return get_line_column_at_pos(p_pos, p_allow_out_of_bounds, true);
}

void TextEdit::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED


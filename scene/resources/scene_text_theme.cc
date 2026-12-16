/**************************************************************************/
/*  scene_text_theme.cc                                                   */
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

// ---------------------------------------------------------------------------
// TextParagraph
// ---------------------------------------------------------------------------

RID TextParagraph::get_rid() const { return rid; }

RID TextParagraph::get_line_rid(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), RID());
	return lines_rid[p_line];
}

RID TextParagraph::get_dropcap_rid() const { return dropcap_rid; }

void TextParagraph::clear()
{
	_THREAD_SAFE_METHOD_

	for (const RID& line_rid : lines_rid) {
		TS->free_rid(line_rid);
	}
	lines_rid.clear();
	TS->shaped_text_clear(rid);
	TS->shaped_text_clear(dropcap_rid);
}

Ref<TextParagraph> TextParagraph::duplicate() const
{
	Ref<TextParagraph> copy;
	copy.instantiate();
	if (dropcap_rid.is_valid()) {
		TS->free_rid(copy->dropcap_rid);
		copy->dropcap_rid = TS->shaped_text_duplicate(dropcap_rid);
	}
	copy->dropcap_lines = dropcap_lines;
	copy->dropcap_margins = dropcap_margins;
	if (rid.is_valid()) {
		TS->free_rid(copy->rid);
		copy->rid = TS->shaped_text_duplicate(rid);
	}
	copy->lines_dirty = true;
	copy->line_spacing = line_spacing;
	copy->width = width;
	copy->max_lines_visible = max_lines_visible;
	copy->brk_flags = brk_flags;
	copy->jst_flags = jst_flags;
	copy->el_char = el_char;
	copy->overrun_behavior = overrun_behavior;
	copy->alignment = alignment;
	copy->tab_stops = tab_stops;

	return copy;
}

void TextParagraph::set_preserve_invalid(bool p_enabled)
{
	_THREAD_SAFE_METHOD_

	TS->shaped_text_set_preserve_invalid(rid, p_enabled);
	TS->shaped_text_set_preserve_invalid(dropcap_rid, p_enabled);
	lines_dirty = true;
}

bool TextParagraph::get_preserve_invalid() const
{
	_THREAD_SAFE_METHOD_

	return TS->shaped_text_get_preserve_invalid(rid);
}

void TextParagraph::set_preserve_control(bool p_enabled)
{
	_THREAD_SAFE_METHOD_

	TS->shaped_text_set_preserve_control(rid, p_enabled);
	TS->shaped_text_set_preserve_control(dropcap_rid, p_enabled);
	lines_dirty = true;
}

bool TextParagraph::get_preserve_control() const
{
	_THREAD_SAFE_METHOD_

	return TS->shaped_text_get_preserve_control(rid);
}

void TextParagraph::set_direction(TextServer::Direction p_direction)
{
	_THREAD_SAFE_METHOD_

	TS->shaped_text_set_direction(rid, p_direction);
	TS->shaped_text_set_direction(dropcap_rid, p_direction);
	lines_dirty = true;
}

TextServer::Direction TextParagraph::get_direction() const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	return TS->shaped_text_get_direction(rid);
}

TextServer::Direction TextParagraph::get_inferred_direction() const
{
	_THREAD_SAFE_METHOD_

	const_cast<TextParagraph*>(this)->_shape_lines();
	return TS->shaped_text_get_inferred_direction(rid);
}

void TextParagraph::set_custom_punctuation(const String& p_punct)
{
	_THREAD_SAFE_METHOD_

	TS->shaped_text_set_custom_punctuation(rid, p_punct);
	lines_dirty = true;
}

String TextParagraph::get_custom_punctuation() const
{
	_THREAD_SAFE_METHOD_

	return TS->shaped_text_get_custom_punctuation(rid);
}

void TextParagraph::set_orientation(TextServer::Orientation p_orientation)
{
	_THREAD_SAFE_METHOD_

	TS->shaped_text_set_orientation(rid, p_orientation);
	TS->shaped_text_set_orientation(dropcap_rid, p_orientation);
	lines_dirty = true;
}

TextServer::Orientation TextParagraph::get_orientation() const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	return TS->shaped_text_get_orientation(rid);
}

void TextParagraph::clear_dropcap()
{
	_THREAD_SAFE_METHOD_
	dropcap_margins = Rect2();
	TS->shaped_text_clear(dropcap_rid);
	lines_dirty = true;
}

void TextParagraph::set_alignment(HorizontalAlignment p_alignment)
{
	_THREAD_SAFE_METHOD_

	if (alignment != p_alignment) {
		if (alignment == HORIZONTAL_ALIGNMENT_FILL || p_alignment == HORIZONTAL_ALIGNMENT_FILL) {
			alignment = p_alignment;
			lines_dirty = true;
		}
		else {
			alignment = p_alignment;
		}
	}
}

HorizontalAlignment TextParagraph::get_alignment() const { return alignment; }

void TextParagraph::tab_align(const Vector<float>& p_tab_stops)
{
	_THREAD_SAFE_METHOD_

	tab_stops = p_tab_stops;
	lines_dirty = true;
}

void TextParagraph::set_justification_flags(uint32_t p_flags)
{
	_THREAD_SAFE_METHOD_

	if (jst_flags != p_flags) {
		jst_flags = p_flags;
		lines_dirty = true;
	}
}

uint32_t TextParagraph::get_justification_flags() const { return jst_flags; }

void TextParagraph::set_break_flags(uint32_t p_flags)
{
	_THREAD_SAFE_METHOD_

	if (brk_flags != p_flags) {
		brk_flags = p_flags;
		lines_dirty = true;
	}
}

uint32_t TextParagraph::get_break_flags() const { return brk_flags; }

void TextParagraph::set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior)
{
	_THREAD_SAFE_METHOD_

	if (overrun_behavior != p_behavior) {
		overrun_behavior = p_behavior;
		lines_dirty = true;
	}
}

TextServer::OverrunBehavior TextParagraph::get_text_overrun_behavior() const
{
	return overrun_behavior;
}

void TextParagraph::set_ellipsis_char(const String& p_char)
{
	String c = p_char;
	if (c.length() > 1) {
		WARN_PRINT("Ellipsis must be exactly one character long (" + itos(c.length()) +
				   " characters given).");
		c = c.left(1);
	}
	if (el_char == c) {
		return;
	}
	el_char = c;
	lines_dirty = true;
}

String TextParagraph::get_ellipsis_char() const { return el_char; }

void TextParagraph::set_width(float p_width)
{
	_THREAD_SAFE_METHOD_

	if (width != p_width) {
		width = p_width;
		lines_dirty = true;
	}
}

float TextParagraph::get_width() const { return width; }

Size2 TextParagraph::get_non_wrapped_size() const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	return TS->shaped_text_get_size(rid);
}

Size2 TextParagraph::get_size() const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();

	float h_offset = 0.f;
	float v_offset = 0.f;
	if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
		h_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
		v_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
	}
	else {
		h_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
		v_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
	}

	Size2 size;
	int visible_lines = (max_lines_visible >= 0) ? MIN(max_lines_visible, (int)lines_rid.size())
												 : (int)lines_rid.size();
	for (int i = 0; i < visible_lines; i++) {
		Size2 lsize = TS->shaped_text_get_size(lines_rid[i]);
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			if (h_offset > 0 && i <= dropcap_lines) {
				lsize.x += h_offset;
			}
			size.x = MAX(size.x, lsize.x);
			size.y += lsize.y;
			if (i != visible_lines - 1) {
				size.y += line_spacing;
			}
		}
		else {
			if (h_offset > 0 && i <= dropcap_lines) {
				lsize.y += h_offset;
			}
			size.x += lsize.x;
			size.y = MAX(size.y, lsize.y);
			if (i != visible_lines - 1) {
				size.x += line_spacing;
			}
		}
	}
	if (h_offset > 0) {
		if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
			size.y = MAX(size.y, v_offset);
		}
		else {
			size.x = MAX(size.x, v_offset);
		}
	}
	return size;
}

Vector2i TextParagraph::get_range() const
{
	_THREAD_SAFE_METHOD_

	return TS->shaped_text_get_range(rid);
}

int TextParagraph::get_line_count() const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	return (int)lines_rid.size();
}

void TextParagraph::set_max_lines_visible(int p_lines)
{
	_THREAD_SAFE_METHOD_

	if (p_lines != max_lines_visible) {
		max_lines_visible = p_lines;
		lines_dirty = true;
	}
}

int TextParagraph::get_max_lines_visible() const { return max_lines_visible; }

void TextParagraph::set_line_spacing(float p_spacing)
{
	_THREAD_SAFE_METHOD_

	if (line_spacing != p_spacing) {
		line_spacing = p_spacing;
		lines_dirty = true;
	}
}

float TextParagraph::get_line_spacing() const { return line_spacing; }

Size2 TextParagraph::get_line_size(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), Size2());
	return TS->shaped_text_get_size(lines_rid[p_line]);
}

Vector2i TextParagraph::get_line_range(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), Vector2i());
	return TS->shaped_text_get_range(lines_rid[p_line]);
}

float TextParagraph::get_line_ascent(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), 0.f);
	return TS->shaped_text_get_ascent(lines_rid[p_line]);
}

float TextParagraph::get_line_descent(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), 0.f);
	return TS->shaped_text_get_descent(lines_rid[p_line]);
}

float TextParagraph::get_line_width(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), 0.f);
	return TS->shaped_text_get_width(lines_rid[p_line]);
}

float TextParagraph::get_line_underline_position(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), 0.f);
	return TS->shaped_text_get_underline_position(lines_rid[p_line]);
}

float TextParagraph::get_line_underline_thickness(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), 0.f);
	return TS->shaped_text_get_underline_thickness(lines_rid[p_line]);
}

Size2 TextParagraph::get_dropcap_size() const
{
	_THREAD_SAFE_METHOD_

	return TS->shaped_text_get_size(dropcap_rid) + dropcap_margins.size + dropcap_margins.position;
}

int TextParagraph::get_dropcap_lines() const { return dropcap_lines; }

void TextParagraph::draw(RID p_canvas, const Vector2& p_pos, const Color& p_color,
	const Color& p_dc_color, float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	Vector2 ofs = p_pos;
	float h_offset = 0.f;
	if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
		h_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
	}
	else {
		h_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
	}

	if (h_offset > 0) {
		// Draw dropcap.
		float l_width = width > 0 ? width : get_size().x;
		Vector2 dc_off = ofs;
		if (TS->shaped_text_get_inferred_direction(dropcap_rid) == TextServer::DIRECTION_RTL) {
			if (TS->shaped_text_get_orientation(dropcap_rid) ==
				TextServer::ORIENTATION_HORIZONTAL) {
				dc_off.x += l_width - h_offset;
			}
			else {
				dc_off.y += l_width - h_offset;
			}
		}
		TS->shaped_text_draw(dropcap_rid, p_canvas,
			dc_off + Vector2(0, TS->shaped_text_get_ascent(dropcap_rid) + dropcap_margins.size.y +
									dropcap_margins.position.y / 2),
			-1, -1, p_dc_color, p_oversampling);
	}

	int lines_visible = (max_lines_visible >= 0) ? MIN(max_lines_visible, (int)lines_rid.size())
												 : (int)lines_rid.size();

	for (int i = 0; i < lines_visible; i++) {
		float l_width = width > 0 ? width : get_size().x;
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			ofs.x = p_pos.x;
			ofs.y += TS->shaped_text_get_ascent(lines_rid[i]);
			if (i <= dropcap_lines) {
				if (TS->shaped_text_get_inferred_direction(dropcap_rid) ==
					TextServer::DIRECTION_LTR) {
					ofs.x -= h_offset;
				}
				l_width -= h_offset;
			}
		}
		else {
			ofs.y = p_pos.y;
			ofs.x += TS->shaped_text_get_ascent(lines_rid[i]);
			if (i <= dropcap_lines) {
				if (TS->shaped_text_get_inferred_direction(dropcap_rid) ==
					TextServer::DIRECTION_LTR) {
					ofs.y -= h_offset;
				}
				l_width -= h_offset;
			}
		}
		float line_width = TS->shaped_text_get_width(lines_rid[i]);
		if (l_width > 0) {
			switch (alignment) {
			case HORIZONTAL_ALIGNMENT_FILL:
				if (TS->shaped_text_get_inferred_direction(lines_rid[i]) ==
					TextServer::DIRECTION_RTL) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += l_width - line_width;
					}
					else {
						ofs.y += l_width - line_width;
					}
				}
				break;
			case HORIZONTAL_ALIGNMENT_LEFT:
				break;
			case HORIZONTAL_ALIGNMENT_CENTER: {
				if (line_width <= l_width) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += Math::floor((l_width - line_width) / 2.0);
					}
					else {
						ofs.y += Math::floor((l_width - line_width) / 2.0);
					}
				}
				else if (TS->shaped_text_get_inferred_direction(lines_rid[i]) ==
						   TextServer::DIRECTION_RTL) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += l_width - line_width;
					}
					else {
						ofs.y += l_width - line_width;
					}
				}
			} break;
			case HORIZONTAL_ALIGNMENT_RIGHT: {
				if (TS->shaped_text_get_orientation(lines_rid[i]) ==
					TextServer::ORIENTATION_HORIZONTAL) {
					ofs.x += l_width - line_width;
				}
				else {
					ofs.y += l_width - line_width;
				}
			} break;
			}
		}
		float clip_l;
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			clip_l = MAX(0, p_pos.x - ofs.x);
		}
		else {
			clip_l = MAX(0, p_pos.y - ofs.y);
		}
		TS->shaped_text_draw(
			lines_rid[i], p_canvas, ofs, clip_l, clip_l + l_width, p_color, p_oversampling);
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			ofs.x = p_pos.x;
			ofs.y += TS->shaped_text_get_descent(lines_rid[i]) + line_spacing;
		}
		else {
			ofs.y = p_pos.y;
			ofs.x += TS->shaped_text_get_descent(lines_rid[i]) + line_spacing;
		}
	}
}

void TextParagraph::draw_outline(RID p_canvas, const Vector2& p_pos, int p_outline_size,
	const Color& p_color, const Color& p_dc_color, float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	Vector2 ofs = p_pos;

	float h_offset = 0.f;
	if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
		h_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
	}
	else {
		h_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
	}

	if (h_offset > 0) {
		// Draw dropcap.
		float l_width = width > 0 ? width : get_size().x;
		Vector2 dc_off = ofs;
		if (TS->shaped_text_get_inferred_direction(dropcap_rid) == TextServer::DIRECTION_RTL) {
			if (TS->shaped_text_get_orientation(dropcap_rid) ==
				TextServer::ORIENTATION_HORIZONTAL) {
				dc_off.x += l_width - h_offset;
			}
			else {
				dc_off.y += l_width - h_offset;
			}
		}
		TS->shaped_text_draw_outline(dropcap_rid, p_canvas,
			dc_off + Vector2(dropcap_margins.position.x,
						 TS->shaped_text_get_ascent(dropcap_rid) + dropcap_margins.position.y),
			-1, -1, p_outline_size, p_dc_color, p_oversampling);
	}

	for (int i = 0; i < (int)lines_rid.size(); i++) {
		float l_width = width > 0 ? width : get_size().x;
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			ofs.x = p_pos.x;
			ofs.y += TS->shaped_text_get_ascent(lines_rid[i]);
			if (i <= dropcap_lines) {
				if (TS->shaped_text_get_inferred_direction(dropcap_rid) ==
					TextServer::DIRECTION_LTR) {
					ofs.x -= h_offset;
				}
				l_width -= h_offset;
			}
		}
		else {
			ofs.y = p_pos.y;
			ofs.x += TS->shaped_text_get_ascent(lines_rid[i]);
			if (i <= dropcap_lines) {
				if (TS->shaped_text_get_inferred_direction(dropcap_rid) ==
					TextServer::DIRECTION_LTR) {
					ofs.y -= h_offset;
				}
				l_width -= h_offset;
			}
		}
		float length = TS->shaped_text_get_width(lines_rid[i]);
		if (l_width > 0) {
			switch (alignment) {
			case HORIZONTAL_ALIGNMENT_FILL:
				if (TS->shaped_text_get_inferred_direction(lines_rid[i]) ==
					TextServer::DIRECTION_RTL) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += l_width - length;
					}
					else {
						ofs.y += l_width - length;
					}
				}
				break;
			case HORIZONTAL_ALIGNMENT_LEFT:
				break;
			case HORIZONTAL_ALIGNMENT_CENTER: {
				if (length <= l_width) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += Math::floor((l_width - length) / 2.0);
					}
					else {
						ofs.y += Math::floor((l_width - length) / 2.0);
					}
				}
				else if (TS->shaped_text_get_inferred_direction(lines_rid[i]) ==
						   TextServer::DIRECTION_RTL) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += l_width - length;
					}
					else {
						ofs.y += l_width - length;
					}
				}
			} break;
			case HORIZONTAL_ALIGNMENT_RIGHT: {
				if (TS->shaped_text_get_orientation(lines_rid[i]) ==
					TextServer::ORIENTATION_HORIZONTAL) {
					ofs.x += l_width - length;
				}
				else {
					ofs.y += l_width - length;
				}
			} break;
			}
		}
		float clip_l;
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			clip_l = MAX(0, p_pos.x - ofs.x);
		}
		else {
			clip_l = MAX(0, p_pos.y - ofs.y);
		}
		TS->shaped_text_draw_outline(lines_rid[i], p_canvas, ofs, clip_l, clip_l + l_width,
			p_outline_size, p_color, p_oversampling);
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			ofs.x = p_pos.x;
			ofs.y += TS->shaped_text_get_descent(lines_rid[i]) + line_spacing;
		}
		else {
			ofs.y = p_pos.y;
			ofs.x += TS->shaped_text_get_descent(lines_rid[i]) + line_spacing;
		}
	}
}

int TextParagraph::hit_test(const Point2& p_coords) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	Vector2 ofs;
	if (TS->shaped_text_get_orientation(rid) == TextServer::ORIENTATION_HORIZONTAL) {
		if (ofs.y < 0) {
			return 0;
		}
	}
	else {
		if (ofs.x < 0) {
			return 0;
		}
	}
	for (const RID& line_rid : lines_rid) {
		if (TS->shaped_text_get_orientation(line_rid) == TextServer::ORIENTATION_HORIZONTAL) {
			if ((p_coords.y >= ofs.y) &&
				(p_coords.y <= ofs.y + TS->shaped_text_get_size(line_rid).y)) {
				return TS->shaped_text_hit_test_position(line_rid, p_coords.x);
			}
			ofs.y += TS->shaped_text_get_size(line_rid).y + line_spacing;
		}
		else {
			if ((p_coords.x >= ofs.x) &&
				(p_coords.x <= ofs.x + TS->shaped_text_get_size(line_rid).x)) {
				return TS->shaped_text_hit_test_position(line_rid, p_coords.y);
			}
			ofs.y += TS->shaped_text_get_size(line_rid).x + line_spacing;
		}
	}
	return TS->shaped_text_get_range(rid).y;
}

bool TextParagraph::is_dirty() { return lines_dirty; }

void TextParagraph::draw_dropcap(
	RID p_canvas, const Vector2& p_pos, const Color& p_color, float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	Vector2 ofs = p_pos;
	float h_offset = 0.f;
	if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
		h_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
	}
	else {
		h_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
	}

	if (h_offset > 0) {
		// Draw dropcap.
		float l_width = width > 0 ? width : get_size().x;
		if (TS->shaped_text_get_inferred_direction(dropcap_rid) == TextServer::DIRECTION_RTL) {
			if (TS->shaped_text_get_orientation(dropcap_rid) ==
				TextServer::ORIENTATION_HORIZONTAL) {
				ofs.x += l_width - h_offset;
			}
			else {
				ofs.y += l_width - h_offset;
			}
		}
		TS->shaped_text_draw(dropcap_rid, p_canvas,
			ofs + Vector2(dropcap_margins.position.x,
					  TS->shaped_text_get_ascent(dropcap_rid) + dropcap_margins.position.y),
			-1, -1, p_color, p_oversampling);
	}
}

void TextParagraph::draw_dropcap_outline(RID p_canvas, const Vector2& p_pos, int p_outline_size,
	const Color& p_color, float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	Vector2 ofs = p_pos;
	float h_offset = 0.f;
	if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
		h_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
	}
	else {
		h_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
	}

	if (h_offset > 0) {
		// Draw dropcap.
		float l_width = width > 0 ? width : get_size().x;
		if (TS->shaped_text_get_inferred_direction(dropcap_rid) == TextServer::DIRECTION_RTL) {
			if (TS->shaped_text_get_orientation(dropcap_rid) ==
				TextServer::ORIENTATION_HORIZONTAL) {
				ofs.x += l_width - h_offset;
			}
			else {
				ofs.y += l_width - h_offset;
			}
		}
		TS->shaped_text_draw_outline(dropcap_rid, p_canvas,
			ofs + Vector2(dropcap_margins.position.x,
					  TS->shaped_text_get_ascent(dropcap_rid) + dropcap_margins.position.y),
			-1, -1, p_outline_size, p_color, p_oversampling);
	}
}

void TextParagraph::draw_line(RID p_canvas, const Vector2& p_pos, int p_line, const Color& p_color,
	float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND(p_line < 0 || p_line >= (int)lines_rid.size());

	Vector2 ofs = p_pos;

	if (TS->shaped_text_get_orientation(lines_rid[p_line]) == TextServer::ORIENTATION_HORIZONTAL) {
		ofs.y += TS->shaped_text_get_ascent(lines_rid[p_line]);
	}
	else {
		ofs.x += TS->shaped_text_get_ascent(lines_rid[p_line]);
	}
	return TS->shaped_text_draw(lines_rid[p_line], p_canvas, ofs, -1, -1, p_color, p_oversampling);
}

void TextParagraph::draw_line_outline(RID p_canvas, const Vector2& p_pos, int p_line,
	int p_outline_size, const Color& p_color, float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND(p_line < 0 || p_line >= (int)lines_rid.size());

	Vector2 ofs = p_pos;
	if (TS->shaped_text_get_orientation(lines_rid[p_line]) == TextServer::ORIENTATION_HORIZONTAL) {
		ofs.y += TS->shaped_text_get_ascent(lines_rid[p_line]);
	}
	else {
		ofs.x += TS->shaped_text_get_ascent(lines_rid[p_line]);
	}
	return TS->shaped_text_draw_outline(
		lines_rid[p_line], p_canvas, ofs, -1, -1, p_outline_size, p_color, p_oversampling);
}

TextParagraph::TextParagraph()
{
	rid = TS->create_shaped_text();
	dropcap_rid = TS->create_shaped_text();
}

TextParagraph::~TextParagraph()
{
	for (const RID& line_rid : lines_rid) {
		TS->free_rid(line_rid);
	}
	lines_rid.clear();
	TS->free_rid(rid);
	TS->free_rid(dropcap_rid);
}

void TextParagraph::_shape_lines() const {}

#ifndef DISABLE_DEPRECATED
void TextParagraph::_draw_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, const Color& p_color, const Color& p_dc_color) const
{
	draw(p_canvas, p_pos, p_color, p_dc_color, 0.0);
}

void TextParagraph::_draw_outline_bind_compat_104872(RID p_canvas, const Vector2& p_pos,
	int p_outline_size, const Color& p_color, const Color& p_dc_color) const
{
	draw_outline(p_canvas, p_pos, p_outline_size, p_color, p_dc_color, 0.0);
}

void TextParagraph::_draw_line_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, int p_line, const Color& p_color) const
{
	draw_line(p_canvas, p_pos, p_line, p_color, 0.0);
}

void TextParagraph::_draw_line_outline_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, int p_line, int p_outline_size, const Color& p_color) const
{
	draw_line_outline(p_canvas, p_pos, p_line, p_outline_size, p_color, 0.0);
}

void TextParagraph::_draw_dropcap_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, const Color& p_color) const
{
	draw_dropcap(p_canvas, p_pos, p_color, 0.0);
}

void TextParagraph::_draw_dropcap_outline_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, int p_outline_size, const Color& p_color) const
{
	draw_dropcap_outline(p_canvas, p_pos, p_outline_size, p_color, 0.0);
}

void TextParagraph::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

// ---------------------------------------------------------------------------
// LabelSettings
// ---------------------------------------------------------------------------

void LabelSettings::_font_changed() { emit_changed(); }

void LabelSettings::set_line_spacing(real_t p_spacing)
{
	if (line_spacing != p_spacing) {
		line_spacing = p_spacing;
		emit_changed();
	}
}

real_t LabelSettings::get_line_spacing() const { return line_spacing; }

void LabelSettings::set_paragraph_spacing(real_t p_spacing)
{
	if (paragraph_spacing != p_spacing) {
		paragraph_spacing = p_spacing;
		emit_changed();
	}
}

real_t LabelSettings::get_paragraph_spacing() const { return paragraph_spacing; }

Ref<Font> LabelSettings::get_font() const { return font; }

void LabelSettings::set_font_size(int p_size)
{
	if (font_size != p_size) {
		font_size = p_size;
		emit_changed();
	}
}

int LabelSettings::get_font_size() const { return font_size; }

void LabelSettings::set_font_color(const Color& p_color)
{
	if (font_color != p_color) {
		font_color = p_color;
		emit_changed();
	}
}

Color LabelSettings::get_font_color() const { return font_color; }

void LabelSettings::set_outline_size(int p_size)
{
	if (outline_size != p_size) {
		outline_size = p_size;
		emit_changed();
	}
}

int LabelSettings::get_outline_size() const { return outline_size; }

void LabelSettings::set_outline_color(const Color& p_color)
{
	if (outline_color != p_color) {
		outline_color = p_color;
		emit_changed();
	}
}

Color LabelSettings::get_outline_color() const { return outline_color; }

void LabelSettings::set_shadow_size(int p_size)
{
	if (shadow_size != p_size) {
		shadow_size = p_size;
		emit_changed();
	}
}

int LabelSettings::get_shadow_size() const { return shadow_size; }

void LabelSettings::set_shadow_color(const Color& p_color)
{
	if (shadow_color != p_color) {
		shadow_color = p_color;
		emit_changed();
	}
}

Color LabelSettings::get_shadow_color() const { return shadow_color; }

void LabelSettings::set_shadow_offset(const Vector2& p_offset)
{
	if (shadow_offset != p_offset) {
		shadow_offset = p_offset;
		emit_changed();
	}
}

Vector2 LabelSettings::get_shadow_offset() const { return shadow_offset; }

Vector<LabelSettings::StackedOutlineData> LabelSettings::get_stacked_outline_data() const
{
	return stacked_outline_data;
}

int LabelSettings::get_stacked_outline_count() const { return stacked_outline_data.size(); }

void LabelSettings::set_stacked_outline_size(int p_index, int p_size)
{
	ERR_FAIL_INDEX(p_index, stacked_outline_data.size());
	if (stacked_outline_data[p_index].first != p_size) {
		stacked_outline_data.write[p_index].first = p_size;
		emit_changed();
	}
}

int LabelSettings::get_stacked_outline_size(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, stacked_outline_data.size(), 0);
	return stacked_outline_data[p_index].first;
}

void LabelSettings::set_stacked_outline_color(int p_index, const Color& p_color)
{
	ERR_FAIL_INDEX(p_index, stacked_outline_data.size());
	if (stacked_outline_data[p_index].second != p_color) {
		stacked_outline_data.write[p_index].second = p_color;
		emit_changed();
	}
}

Color LabelSettings::get_stacked_outline_color(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, stacked_outline_data.size(), Color());
	return stacked_outline_data[p_index].second;
}

Vector<LabelSettings::StackedShadowData> LabelSettings::get_stacked_shadow_data() const
{
	return stacked_shadow_data;
}

int LabelSettings::get_stacked_shadow_count() const { return stacked_shadow_data.size(); }

void LabelSettings::set_stacked_shadow_offset(int p_index, const Vector2& p_offset)
{
	ERR_FAIL_INDEX(p_index, stacked_shadow_data.size());
	if (stacked_shadow_data[p_index].first.first != p_offset) {
		stacked_shadow_data.write[p_index].first.first = p_offset;
		emit_changed();
	}
}

Vector2 LabelSettings::get_stacked_shadow_offset(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, stacked_shadow_data.size(), Vector2());
	return stacked_shadow_data[p_index].first.first;
}

void LabelSettings::set_stacked_shadow_color(int p_index, const Color& p_color)
{
	ERR_FAIL_INDEX(p_index, stacked_shadow_data.size());
	if (stacked_shadow_data[p_index].first.second != p_color) {
		stacked_shadow_data.write[p_index].first.second = p_color;
		emit_changed();
	}
}

Color LabelSettings::get_stacked_shadow_color(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, stacked_shadow_data.size(), Color());
	return stacked_shadow_data[p_index].first.second;
}

void LabelSettings::set_stacked_shadow_outline_size(int p_index, int p_size)
{
	ERR_FAIL_INDEX(p_index, stacked_shadow_data.size());
	if (stacked_shadow_data[p_index].second != p_size) {
		stacked_shadow_data.write[p_index].second = p_size;
		emit_changed();
	}
}

int LabelSettings::get_stacked_shadow_outline_size(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, stacked_shadow_data.size(), 0);
	return stacked_shadow_data[p_index].second;
}

// ---------------------------------------------------------------------------
// CodeHighlighter
// ---------------------------------------------------------------------------

void CodeHighlighter::_clear_highlighting_cache() { color_region_cache.clear(); }

void CodeHighlighter::clear_highlighting_cache() { _clear_highlighting_cache(); }

void CodeHighlighter::_update_cache() { font_color = text_edit->get_font_color(); }

void CodeHighlighter::update_cache()
{
	clear_highlighting_cache();

	if (text_edit == nullptr) {
		return;
	}
	_update_cache();
}

void CodeHighlighter::set_text_edit(TextEdit* p_text_edit) { text_edit = p_text_edit; }

TextEdit* CodeHighlighter::get_text_edit() const { return text_edit; }

void CodeHighlighter::add_color_region(
	const String& p_start_key, const String& p_end_key, const Color& p_color, bool p_line_only)
{
	for (int i = 0; i < p_start_key.length(); i++) {
		ERR_FAIL_COND_MSG(!is_symbol(p_start_key[i]), "color regions must start with a symbol");
	}

	if (p_end_key.length() > 0) {
		for (int i = 0; i < p_end_key.length(); i++) {
			ERR_FAIL_COND_MSG(!is_symbol(p_end_key[i]), "color regions must end with a symbol");
		}
	}

	int at = 0;
	for (int i = 0; i < color_regions.size(); i++) {
		ERR_FAIL_COND_MSG(color_regions[i] == p_start_key,
			"color region with start key '" + p_start_key + "' already exists.");
		if (p_start_key.length() < color_regions[i].length()) {
			at++;
		}
	}

	color_regions.insert(at, p_start_key);
	clear_highlighting_cache();
}

void CodeHighlighter::remove_color_region(const String& p_start_key)
{
	color_regions.erase(p_start_key);
	clear_highlighting_cache();
}

bool CodeHighlighter::has_color_region(const String& p_start_key) const
{
	return color_regions.has(p_start_key);
}

void CodeHighlighter::clear_color_regions()
{
	color_regions.clear();
	clear_highlighting_cache();
}

void CodeHighlighter::set_uint_suffix_enabled(bool p_enabled) { uint_suffix_enabled = p_enabled; }

void CodeHighlighter::set_number_color(Color p_color)
{
	number_color = p_color;
	clear_highlighting_cache();
}

Color CodeHighlighter::get_number_color() const { return number_color; }

void CodeHighlighter::set_symbol_color(Color p_color)
{
	symbol_color = p_color;
	clear_highlighting_cache();
}

Color CodeHighlighter::get_symbol_color() const { return symbol_color; }

void CodeHighlighter::set_function_color(Color p_color)
{
	function_color = p_color;
	clear_highlighting_cache();
}

Color CodeHighlighter::get_function_color() const { return function_color; }

void CodeHighlighter::set_member_variable_color(Color p_color)
{
	member_color = p_color;
	clear_highlighting_cache();
}

Color CodeHighlighter::get_member_variable_color() const { return member_color; }

// ---------------------------------------------------------------------------
// Theme
// ---------------------------------------------------------------------------

bool Theme::is_valid_type_name(const String& p_name)
{
	int len = p_name.length();
	const char32_t* str = p_name.ptr();
	for (int i = 0; i < len; i++) {
		if (!is_ascii_identifier_char(str[i])) {
			return false;
		}
	}
	return true;
}

bool Theme::is_valid_item_name(const String& p_name)
{
	if (p_name.is_empty()) {
		return false;
	}
	int len = p_name.length();
	const char32_t* str = p_name.ptr();
	for (int i = 0; i < len; i++) {
		if (!is_ascii_identifier_char(str[i])) {
			return false;
		}
	}
	return true;
}

String Theme::validate_type_name(const String& p_name)
{
	String type_name = p_name.strip_edges();
	int len = type_name.length();
	char32_t* buffer = type_name.ptrw();
	for (int i = 0; i < len; i++) {
		if (!is_ascii_identifier_char(buffer[i])) {
			buffer[i] = '_';
		}
	}
	return type_name;
}

// Fallback values for theme item types, configurable per theme.
void Theme::set_default_base_scale(float p_base_scale)
{
	if (default_base_scale == p_base_scale) {
		return;
	}

	default_base_scale = p_base_scale;

	_emit_theme_changed();
}

float Theme::get_default_base_scale() const { return default_base_scale; }

bool Theme::has_default_base_scale() const { return default_base_scale > 0.0; }

Ref<Font> Theme::get_default_font() const { return default_font; }

bool Theme::has_default_font() const { return default_font.is_valid(); }

void Theme::set_default_font_size(int p_font_size)
{
	if (default_font_size == p_font_size) {
		return;
	}

	default_font_size = p_font_size;

	_emit_theme_changed();
}

int Theme::get_default_font_size() const { return default_font_size; }

bool Theme::has_default_font_size() const { return default_font_size > 0; }

Ref<Texture2D> Theme::get_icon(const String& p_name, const String& p_theme_type) const
{
	if (icon_map.has(p_theme_type) && icon_map[p_theme_type].has(p_name) &&
		icon_map[p_theme_type][p_name].is_valid()) {
		return icon_map[p_theme_type][p_name];
	}
	else {
		return ThemeDB::get_fallback_icon();
	}
}

bool Theme::has_icon(const String& p_name, const String& p_theme_type) const
{
	return (icon_map.has(p_theme_type) && icon_map[p_theme_type].has(p_name) &&
			icon_map[p_theme_type][p_name].is_valid());
}

bool Theme::has_icon_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (icon_map.has(p_theme_type) && icon_map[p_theme_type].has(p_name));
}

void Theme::rename_icon(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!icon_map.has(p_theme_type), "Cannot rename the icon '" + String(p_old_name) +
													   "' because the node type '" +
													   String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(icon_map[p_theme_type].has(p_name),
		"Cannot rename the icon '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!icon_map[p_theme_type].has(p_old_name),
		"Cannot rename the icon '" + String(p_old_name) + "' because it does not exist.");

	icon_map[p_theme_type][p_name] = icon_map[p_theme_type][p_old_name];
	icon_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::get_icon_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!icon_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, Ref<Texture2D>>& E : icon_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_icon_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (icon_map.has(p_theme_type)) {
		return;
	}
	icon_map[p_theme_type] = ThemeIconMap();
}

void Theme::rename_icon_type(const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!icon_map.has(p_old_theme_type) || icon_map.has(p_theme_type)) {
		return;
	}

	icon_map[p_theme_type] = icon_map[p_old_theme_type];
	icon_map.erase(p_old_theme_type);
}

void Theme::get_icon_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeIconMap>& E : icon_map) {
		p_list->push_back(E.key);
	}
}

Ref<StyleBox> Theme::get_stylebox(const String& p_name, const String& p_theme_type) const
{
	if (style_map.has(p_theme_type) && style_map[p_theme_type].has(p_name) &&
		style_map[p_theme_type][p_name].is_valid()) {
		return style_map[p_theme_type][p_name];
	}
	else {
		return ThemeDB::get_fallback_stylebox();
	}
}

bool Theme::has_stylebox(const String& p_name, const String& p_theme_type) const
{
	return (style_map.has(p_theme_type) && style_map[p_theme_type].has(p_name) &&
			style_map[p_theme_type][p_name].is_valid());
}

bool Theme::has_stylebox_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (style_map.has(p_theme_type) && style_map[p_theme_type].has(p_name));
}

void Theme::rename_stylebox(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!style_map.has(p_theme_type),
		"Cannot rename the stylebox '" + String(p_old_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(style_map[p_theme_type].has(p_name),
		"Cannot rename the stylebox '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!style_map[p_theme_type].has(p_old_name),
		"Cannot rename the stylebox '" + String(p_old_name) + "' because it does not exist.");

	style_map[p_theme_type][p_name] = style_map[p_theme_type][p_old_name];
	style_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::get_stylebox_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!style_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, Ref<StyleBox>>& E : style_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_stylebox_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (style_map.has(p_theme_type)) {
		return;
	}
	style_map[p_theme_type] = ThemeStyleMap();
}

void Theme::rename_stylebox_type(const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!style_map.has(p_old_theme_type) || style_map.has(p_theme_type)) {
		return;
	}

	style_map[p_theme_type] = style_map[p_old_theme_type];
	style_map.erase(p_old_theme_type);
}

void Theme::get_stylebox_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeStyleMap>& E : style_map) {
		p_list->push_back(E.key);
	}
}

// Fonts.

Ref<Font> Theme::get_font(const String& p_name, const String& p_theme_type) const
{
	if (font_map.has(p_theme_type) && font_map[p_theme_type].has(p_name) &&
		font_map[p_theme_type][p_name].is_valid()) {
		return font_map[p_theme_type][p_name];
	}
	else if (has_default_font()) {
		return default_font;
	}
	else {
		return ThemeDB::get_fallback_font();
	}
}

bool Theme::has_font(const String& p_name, const String& p_theme_type) const
{
	return ((font_map.has(p_theme_type) && font_map[p_theme_type].has(p_name) &&
				font_map[p_theme_type][p_name].is_valid()) ||
			has_default_font());
}

bool Theme::has_font_no_default(const String& p_name, const String& p_theme_type) const
{
	return (font_map.has(p_theme_type) && font_map[p_theme_type].has(p_name) &&
			font_map[p_theme_type][p_name].is_valid());
}

bool Theme::has_font_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (font_map.has(p_theme_type) && font_map[p_theme_type].has(p_name));
}

void Theme::rename_font(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!font_map.has(p_theme_type), "Cannot rename the font '" + String(p_old_name) +
													   "' because the node type '" +
													   String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(font_map[p_theme_type].has(p_name),
		"Cannot rename the font '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!font_map[p_theme_type].has(p_old_name),
		"Cannot rename the font '" + String(p_old_name) + "' because it does not exist.");

	font_map[p_theme_type][p_name] = font_map[p_theme_type][p_old_name];
	font_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::get_font_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!font_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, Ref<Font>>& E : font_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_font_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (font_map.has(p_theme_type)) {
		return;
	}
	font_map[p_theme_type] = ThemeFontMap();
}

void Theme::rename_font_type(const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!font_map.has(p_old_theme_type) || font_map.has(p_theme_type)) {
		return;
	}

	font_map[p_theme_type] = font_map[p_old_theme_type];
	font_map.erase(p_old_theme_type);
}

void Theme::get_font_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeFontMap>& E : font_map) {
		p_list->push_back(E.key);
	}
}

// Font sizes.
void Theme::set_font_size(const String& p_name, const String& p_theme_type, int p_font_size)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	bool existing = has_font_size_nocheck(p_name, p_theme_type);
	font_size_map[p_theme_type][p_name] = p_font_size;

	_emit_theme_changed(!existing);
}

int Theme::get_font_size(const String& p_name, const String& p_theme_type) const
{
	if (font_size_map.has(p_theme_type) && font_size_map[p_theme_type].has(p_name) &&
		(font_size_map[p_theme_type][p_name] > 0)) {
		return font_size_map[p_theme_type][p_name];
	}
	else if (has_default_font_size()) {
		return default_font_size;
	}
	else {
		return ThemeDB::get_fallback_font_size();
	}
}

bool Theme::has_font_size(const String& p_name, const String& p_theme_type) const
{
	return ((font_size_map.has(p_theme_type) && font_size_map[p_theme_type].has(p_name) &&
				(font_size_map[p_theme_type][p_name] > 0)) ||
			has_default_font_size());
}

bool Theme::has_font_size_no_default(const String& p_name, const String& p_theme_type) const
{
	return (font_size_map.has(p_theme_type) && font_size_map[p_theme_type].has(p_name) &&
			(font_size_map[p_theme_type][p_name] > 0));
}

bool Theme::has_font_size_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (font_size_map.has(p_theme_type) && font_size_map[p_theme_type].has(p_name));
}

void Theme::rename_font_size(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!font_size_map.has(p_theme_type),
		"Cannot rename the font size '" + String(p_old_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(font_size_map[p_theme_type].has(p_name),
		"Cannot rename the font size '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!font_size_map[p_theme_type].has(p_old_name),
		"Cannot rename the font size '" + String(p_old_name) + "' because it does not exist.");

	font_size_map[p_theme_type][p_name] = font_size_map[p_theme_type][p_old_name];
	font_size_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::clear_font_size(const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!font_size_map.has(p_theme_type),
		"Cannot clear the font size '" + String(p_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(!font_size_map[p_theme_type].has(p_name),
		"Cannot clear the font size '" + String(p_name) + "' because it does not exist.");

	font_size_map[p_theme_type].erase(p_name);

	_emit_theme_changed(true);
}

void Theme::get_font_size_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!font_size_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, int>& E : font_size_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_font_size_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (font_size_map.has(p_theme_type)) {
		return;
	}
	font_size_map[p_theme_type] = ThemeFontSizeMap();
}

void Theme::remove_font_size_type(const String& p_theme_type)
{
	if (!font_size_map.has(p_theme_type)) {
		return;
	}

	font_size_map.erase(p_theme_type);
}

void Theme::rename_font_size_type(
	const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!font_size_map.has(p_old_theme_type) || font_size_map.has(p_theme_type)) {
		return;
	}

	font_size_map[p_theme_type] = font_size_map[p_old_theme_type];
	font_size_map.erase(p_old_theme_type);
}

void Theme::get_font_size_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeFontSizeMap>& E : font_size_map) {
		p_list->push_back(E.key);
	}
}

// Colors.
void Theme::set_color(
	const String& p_name, const String& p_theme_type, const Color& p_color)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	bool existing = has_color_nocheck(p_name, p_theme_type);
	color_map[p_theme_type][p_name] = p_color;

	_emit_theme_changed(!existing);
}

Color Theme::get_color(const String& p_name, const String& p_theme_type) const
{
	if (color_map.has(p_theme_type) && color_map[p_theme_type].has(p_name)) {
		return color_map[p_theme_type][p_name];
	}
	else {
		return Color();
	}
}

bool Theme::has_color(const String& p_name, const String& p_theme_type) const
{
	return (color_map.has(p_theme_type) && color_map[p_theme_type].has(p_name));
}

bool Theme::has_color_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (color_map.has(p_theme_type) && color_map[p_theme_type].has(p_name));
}

void Theme::rename_color(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!color_map.has(p_theme_type),
		"Cannot rename the color '" + String(p_old_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(color_map[p_theme_type].has(p_name),
		"Cannot rename the color '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!color_map[p_theme_type].has(p_old_name),
		"Cannot rename the color '" + String(p_old_name) + "' because it does not exist.");

	color_map[p_theme_type][p_name] = color_map[p_theme_type][p_old_name];
	color_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::clear_color(const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!color_map.has(p_theme_type), "Cannot clear the color '" + String(p_name) +
														"' because the node type '" +
														String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(!color_map[p_theme_type].has(p_name),
		"Cannot clear the color '" + String(p_name) + "' because it does not exist.");

	color_map[p_theme_type].erase(p_name);

	_emit_theme_changed(true);
}

void Theme::get_color_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!color_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, Color>& E : color_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_color_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (color_map.has(p_theme_type)) {
		return;
	}
	color_map[p_theme_type] = ThemeColorMap();
}

void Theme::remove_color_type(const String& p_theme_type)
{
	if (!color_map.has(p_theme_type)) {
		return;
	}

	color_map.erase(p_theme_type);
}

void Theme::rename_color_type(const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!color_map.has(p_old_theme_type) || color_map.has(p_theme_type)) {
		return;
	}

	color_map[p_theme_type] = color_map[p_old_theme_type];
	color_map.erase(p_old_theme_type);
}

void Theme::get_color_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeColorMap>& E : color_map) {
		p_list->push_back(E.key);
	}
}

// Theme constants.
void Theme::set_constant(const String& p_name, const String& p_theme_type, int p_constant)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	bool existing = has_constant_nocheck(p_name, p_theme_type);
	constant_map[p_theme_type][p_name] = p_constant;

	_emit_theme_changed(!existing);
}

int Theme::get_constant(const String& p_name, const String& p_theme_type) const
{
	if (constant_map.has(p_theme_type) && constant_map[p_theme_type].has(p_name)) {
		return constant_map[p_theme_type][p_name];
	}
	else {
		return 0;
	}
}

bool Theme::has_constant(const String& p_name, const String& p_theme_type) const
{
	return (constant_map.has(p_theme_type) && constant_map[p_theme_type].has(p_name));
}

bool Theme::has_constant_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (constant_map.has(p_theme_type) && constant_map[p_theme_type].has(p_name));
}

void Theme::rename_constant(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!constant_map.has(p_theme_type),
		"Cannot rename the constant '" + String(p_old_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(constant_map[p_theme_type].has(p_name),
		"Cannot rename the constant '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!constant_map[p_theme_type].has(p_old_name),
		"Cannot rename the constant '" + String(p_old_name) + "' because it does not exist.");

	constant_map[p_theme_type][p_name] = constant_map[p_theme_type][p_old_name];
	constant_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::clear_constant(const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!constant_map.has(p_theme_type),
		"Cannot clear the constant '" + String(p_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(!constant_map[p_theme_type].has(p_name),
		"Cannot clear the constant '" + String(p_name) + "' because it does not exist.");

	constant_map[p_theme_type].erase(p_name);

	_emit_theme_changed(true);
}

void Theme::get_constant_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!constant_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, int>& E : constant_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_constant_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (constant_map.has(p_theme_type)) {
		return;
	}
	constant_map[p_theme_type] = ThemeConstantMap();
}

void Theme::remove_constant_type(const String& p_theme_type)
{
	if (!constant_map.has(p_theme_type)) {
		return;
	}

	constant_map.erase(p_theme_type);
}

void Theme::rename_constant_type(const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!constant_map.has(p_old_theme_type) || constant_map.has(p_theme_type)) {
		return;
	}

	constant_map[p_theme_type] = constant_map[p_old_theme_type];
	constant_map.erase(p_old_theme_type);
}

void Theme::get_constant_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeConstantMap>& E : constant_map) {
		p_list->push_back(E.key);
	}
}

bool Theme::has_theme_item(
	DataType p_data_type, const String& p_name, const String& p_theme_type) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		return has_color(p_name, p_theme_type);
	case DATA_TYPE_CONSTANT:
		return has_constant(p_name, p_theme_type);
	case DATA_TYPE_FONT:
		if (!variation_map.has(p_theme_type)) {
			return has_font(p_name, p_theme_type);
		}
		else {
			return has_font_no_default(p_name, p_theme_type);
		}
	case DATA_TYPE_FONT_SIZE:
		if (!variation_map.has(p_theme_type)) {
			return has_font_size(p_name, p_theme_type);
		}
		else {
			return has_font_size_no_default(p_name, p_theme_type);
		}
	case DATA_TYPE_ICON:
		return has_icon(p_name, p_theme_type);
	case DATA_TYPE_STYLEBOX:
		return has_stylebox(p_name, p_theme_type);
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}

	return false;
}

bool Theme::has_theme_item_nocheck(
	DataType p_data_type, const String& p_name, const String& p_theme_type) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		return has_color_nocheck(p_name, p_theme_type);
	case DATA_TYPE_CONSTANT:
		return has_constant_nocheck(p_name, p_theme_type);
	case DATA_TYPE_FONT:
		return has_font_nocheck(p_name, p_theme_type);
	case DATA_TYPE_FONT_SIZE:
		return has_font_size_nocheck(p_name, p_theme_type);
	case DATA_TYPE_ICON:
		return has_icon_nocheck(p_name, p_theme_type);
	case DATA_TYPE_STYLEBOX:
		return has_stylebox_nocheck(p_name, p_theme_type);
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}

	return false;
}

void Theme::rename_theme_item(DataType p_data_type, const String& p_old_name,
	const String& p_name, const String& p_theme_type)
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		rename_color(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_CONSTANT:
		rename_constant(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_FONT:
		rename_font(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_FONT_SIZE:
		rename_font_size(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_ICON:
		rename_icon(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_STYLEBOX:
		rename_stylebox(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::clear_theme_item(
	DataType p_data_type, const String& p_name, const String& p_theme_type)
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		clear_color(p_name, p_theme_type);
		break;
	case DATA_TYPE_CONSTANT:
		clear_constant(p_name, p_theme_type);
		break;
	case DATA_TYPE_FONT:
		clear_font(p_name, p_theme_type);
		break;
	case DATA_TYPE_FONT_SIZE:
		clear_font_size(p_name, p_theme_type);
		break;
	case DATA_TYPE_ICON:
		clear_icon(p_name, p_theme_type);
		break;
	case DATA_TYPE_STYLEBOX:
		clear_stylebox(p_name, p_theme_type);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::get_theme_item_list(
	DataType p_data_type, const String& p_theme_type, List<String>* p_list) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		get_color_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_CONSTANT:
		get_constant_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_FONT:
		get_font_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_FONT_SIZE:
		get_font_size_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_ICON:
		get_icon_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_STYLEBOX:
		get_stylebox_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::add_theme_item_type(DataType p_data_type, const String& p_theme_type)
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		add_color_type(p_theme_type);
		break;
	case DATA_TYPE_CONSTANT:
		add_constant_type(p_theme_type);
		break;
	case DATA_TYPE_FONT:
		add_font_type(p_theme_type);
		break;
	case DATA_TYPE_FONT_SIZE:
		add_font_size_type(p_theme_type);
		break;
	case DATA_TYPE_ICON:
		add_icon_type(p_theme_type);
		break;
	case DATA_TYPE_STYLEBOX:
		add_stylebox_type(p_theme_type);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::remove_theme_item_type(DataType p_data_type, const String& p_theme_type)
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		remove_color_type(p_theme_type);
		break;
	case DATA_TYPE_CONSTANT:
		remove_constant_type(p_theme_type);
		break;
	case DATA_TYPE_FONT:
		remove_font_type(p_theme_type);
		break;
	case DATA_TYPE_FONT_SIZE:
		remove_font_size_type(p_theme_type);
		break;
	case DATA_TYPE_ICON:
		remove_icon_type(p_theme_type);
		break;
	case DATA_TYPE_STYLEBOX:
		remove_stylebox_type(p_theme_type);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::rename_theme_item_type(
	DataType p_data_type, const String& p_old_theme_type, const String& p_theme_type)
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		rename_color_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_CONSTANT:
		rename_constant_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_FONT:
		rename_font_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_FONT_SIZE:
		rename_font_size_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_ICON:
		rename_icon_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_STYLEBOX:
		rename_stylebox_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::get_theme_item_type_list(DataType p_data_type, List<String>* p_list) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		get_color_type_list(p_list);
		break;
	case DATA_TYPE_CONSTANT:
		get_constant_type_list(p_list);
		break;
	case DATA_TYPE_FONT:
		get_font_type_list(p_list);
		break;
	case DATA_TYPE_FONT_SIZE:
		get_font_size_type_list(p_list);
		break;
	case DATA_TYPE_ICON:
		get_icon_type_list(p_list);
		break;
	case DATA_TYPE_STYLEBOX:
		get_stylebox_type_list(p_list);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

// Theme type variations.
void Theme::set_type_variation(const String& p_theme_type, const String& p_base_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_base_type), vformat("Invalid type name: '%s'", p_base_type));
	ERR_FAIL_COND_MSG(p_theme_type == String(),
		vformat("An empty theme type cannot be marked as a variation of another type (\"%s\").",
			p_base_type));
	ERR_FAIL_COND_MSG(
		p_base_type == String(), "An empty theme type cannot be the base type of a variation. "
									 "Use clear_type_variation() instead if you want to unmark '" +
										 String(p_theme_type) + "' as a variation.");

	if (variation_map.has(p_theme_type)) {
		String old_base = variation_map[p_theme_type];
		variation_base_map[old_base].erase(p_theme_type);
	}

	variation_map[p_theme_type] = p_base_type;
	variation_base_map[p_base_type].push_back(p_theme_type);

	_emit_theme_changed(true);
}

bool Theme::is_type_variation(const String& p_theme_type, const String& p_base_type) const
{
	return (variation_map.has(p_theme_type) && variation_map[p_theme_type] == p_base_type);
}

void Theme::clear_type_variation(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!variation_map.has(p_theme_type), "Cannot clear the type variation '" +
															String(p_theme_type) +
															"' because it does not exist.");

	String base_type = variation_map[p_theme_type];
	variation_base_map[base_type].erase(p_theme_type);
	variation_map.erase(p_theme_type);

	_emit_theme_changed(true);
}

void Theme::_emit_theme_changed(bool p_notify_list_changed) {}

String Theme::get_type_variation_base(const String& p_theme_type) const
{
	if (!variation_map.has(p_theme_type)) {
		return String();
	}

	return variation_map[p_theme_type];
}

void Theme::get_type_variation_list(const String& p_base_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!variation_base_map.has(p_base_type)) {
		return;
	}

	for (const String& E : variation_base_map[p_base_type]) {
		// Prevent infinite loops if variants were set to be cross-dependent (that's still invalid
		// usage, but handling for stability sake).
		if (p_list->find(E)) {
			continue;
		}

		p_list->push_back(E);
		// Continue looking for sub-variations.
		get_type_variation_list(E, p_list);
	}
}

// Theme types.
void Theme::add_type(const String& p_theme_type)
{
	// Add a record to every data type map.
	for (int i = 0; i < Theme::DATA_TYPE_MAX; i++) {
		Theme::DataType dt = (Theme::DataType)i;
		add_theme_item_type(dt, p_theme_type);
	}

	_emit_theme_changed(true);
}

void Theme::remove_type(const String& p_theme_type)
{
	// Gracefully remove the record from every data type map.
	for (int i = 0; i < Theme::DATA_TYPE_MAX; i++) {
		Theme::DataType dt = (Theme::DataType)i;
		remove_theme_item_type(dt, p_theme_type);
	}

	// If type is a variation, remove that connection.
	if (get_type_variation_base(p_theme_type) != String()) {
		clear_type_variation(p_theme_type);
	}

	// If type is a variation base, remove all those connections.
	List<String> names;
	get_type_variation_list(p_theme_type, &names);
	for (const String& E : names) {
		clear_type_variation(E);
	}

	_emit_theme_changed(true);
}

void Theme::rename_type(const String& p_old_theme_type, const String& p_theme_type)
{
	// Gracefully rename the record in every data type map.
	for (int i = 0; i < Theme::DATA_TYPE_MAX; i++) {
		Theme::DataType dt = (Theme::DataType)i;
		rename_theme_item_type(dt, p_old_theme_type, p_theme_type);
	}

	// If type is a variation, replace that connection.
	const String base_type = get_type_variation_base(p_old_theme_type);
	if (base_type != String()) {
		clear_type_variation(p_old_theme_type);
		if (p_theme_type != String()) {
			set_type_variation(p_theme_type, base_type);
		}
	}

	// If type is a variation base, replace all those connections.
	List<String> names;
	get_type_variation_list(p_old_theme_type, &names);
	for (const String& E : names) {
		clear_type_variation(E);
		if (p_theme_type != String()) {
			set_type_variation(E, p_theme_type);
		}
	}

	_emit_theme_changed(true);
}

void Theme::get_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	// This Set guarantees uniqueness.
	// Because each map can have the same type defined, but for this method
	// we only want one occurrence of each type.
	HashSet<String> types;

	// Icons.
	for (const KeyValue<String, ThemeIconMap>& E : icon_map) {
		types.insert(E.key);
	}

	// Styles.
	for (const KeyValue<String, ThemeStyleMap>& E : style_map) {
		types.insert(E.key);
	}

	// Fonts.
	for (const KeyValue<String, ThemeFontMap>& E : font_map) {
		types.insert(E.key);
	}

	// Font sizes.
	for (const KeyValue<String, ThemeFontSizeMap>& E : font_size_map) {
		types.insert(E.key);
	}

	// Colors.
	for (const KeyValue<String, ThemeColorMap>& E : color_map) {
		types.insert(E.key);
	}

	// Constants.
	for (const KeyValue<String, ThemeConstantMap>& E : constant_map) {
		types.insert(E.key);
	}

	// Variations.
	for (const KeyValue<String, String>& E : variation_map) {
		types.insert(E.key);
	}

	for (const String& E : types) {
		p_list->push_back(E);
	}
}

void Theme::get_type_dependencies(
	const String& p_base_type, const String& p_type_variation, Vector<String>& r_result)
{
	// Build the dependency chain for type variations.
	if (p_type_variation != String()) {
		String variation_name = p_type_variation;
		while (variation_name != String()) {
			r_result.push_back(variation_name);
			variation_name = get_type_variation_base(variation_name);

			// If we have reached the base type dependency, it's safe to stop (assuming no funny
			// business was done to the Theme).
			if (variation_name == p_base_type) {
				break;
			}
		}
	}

	// Continue building the chain using native class hierarchy.
	ThemeDB::get_native_type_dependencies(p_base_type, r_result);
}

// Internal methods for getting lists as a Vector of String (compatible with public API).
Vector<String> Theme::_get_icon_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_icon_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_icon_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_icon_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_stylebox_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_stylebox_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_stylebox_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_stylebox_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_font_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_font_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_font_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_font_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_font_size_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_font_size_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_font_size_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_font_size_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_color_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_color_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_color_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_color_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_constant_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_constant_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_constant_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_constant_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_theme_item_list(DataType p_data_type, const String& p_theme_type) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		return _get_color_list(p_theme_type);
	case DATA_TYPE_CONSTANT:
		return _get_constant_list(p_theme_type);
	case DATA_TYPE_FONT:
		return _get_font_list(p_theme_type);
	case DATA_TYPE_FONT_SIZE:
		return _get_font_size_list(p_theme_type);
	case DATA_TYPE_ICON:
		return _get_icon_list(p_theme_type);
	case DATA_TYPE_STYLEBOX:
		return _get_stylebox_list(p_theme_type);
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}

	return Vector<String>();
}

Vector<String> Theme::_get_theme_item_type_list(DataType p_data_type) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		return _get_color_type_list();
	case DATA_TYPE_CONSTANT:
		return _get_constant_type_list();
	case DATA_TYPE_FONT:
		return _get_font_type_list();
	case DATA_TYPE_FONT_SIZE:
		return _get_font_size_type_list();
	case DATA_TYPE_ICON:
		return _get_icon_type_list();
	case DATA_TYPE_STYLEBOX:
		return _get_stylebox_type_list();
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}

	return Vector<String>();
}

Vector<String> Theme::_get_type_variation_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_type_variation_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

void Theme::_freeze_change_propagation() { no_change_propagation = true; }

void Theme::_unfreeze_and_propagate_changes()
{
	no_change_propagation = false;
	_emit_theme_changed(true);
}

void Theme::merge_with(const Ref<Theme>& p_other)
{
	if (p_other.is_null()) {
		return;
	}

	_freeze_change_propagation();

	// Colors.
	{
		for (const KeyValue<String, ThemeColorMap>& E : p_other->color_map) {
			for (const KeyValue<String, Color>& F : E.value) {
				set_color(F.key, E.key, F.value);
			}
		}
	}

	// Constants.
	{
		for (const KeyValue<String, ThemeConstantMap>& E : p_other->constant_map) {
			for (const KeyValue<String, int>& F : E.value) {
				set_constant(F.key, E.key, F.value);
			}
		}
	}

	// Fonts.
	{
		for (const KeyValue<String, ThemeFontMap>& E : p_other->font_map) {
			for (const KeyValue<String, Ref<Font>>& F : E.value) {
				set_font(F.key, E.key, F.value);
			}
		}
	}

	// Font sizes.
	{
		for (const KeyValue<String, ThemeFontSizeMap>& E : p_other->font_size_map) {
			for (const KeyValue<String, int>& F : E.value) {
				set_font_size(F.key, E.key, F.value);
			}
		}
	}

	// Icons.
	{
		for (const KeyValue<String, ThemeIconMap>& E : p_other->icon_map) {
			for (const KeyValue<String, Ref<Texture2D>>& F : E.value) {
				set_icon(F.key, E.key, F.value);
			}
		}
	}

	// Type variations.
	{
		for (const KeyValue<String, String>& E : p_other->variation_map) {
			set_type_variation(E.key, E.value);
		}
	}

	// Defaults.
	if (p_other->has_default_font()) {
		set_default_font(p_other->default_font);
	}
	if (p_other->has_default_font_size()) {
		set_default_font_size(p_other->default_font_size);
	}
	if (p_other->has_default_base_scale()) {
		set_default_base_scale(p_other->default_base_scale);
	}

	_unfreeze_and_propagate_changes();
}

void Theme::reset_state() { clear(); }

Theme::Theme() {}

Theme::~Theme() {}

void Theme::set_icon(String const&, String const&, Ref<Texture2D> const&) {}

void Theme::set_font(String const&, String const&, Ref<Font> const&) {}

void Theme::set_default_font(Ref<Font> const&) {}

void Theme::remove_stylebox_type(String const&) {}

void Theme::remove_icon_type(String const&) {}

void Theme::remove_font_type(String const&) {}

void Theme::clear_stylebox(String const&, String const&) {}

void Theme::clear_icon(String const&, String const&) {}

void Theme::clear_font(String const&, String const&) {}

void Theme::clear() {}

// ---------------------------------------------------------------------------
// StyleBox
// ---------------------------------------------------------------------------

static inline void set_inner_corner_radius(const Rect2 style_rect, const Rect2 inner_rect,
	const real_t corner_radius[4], real_t* inner_corner_radius)
{
	real_t border_left = inner_rect.position.x - style_rect.position.x;
	real_t border_top = inner_rect.position.y - style_rect.position.y;
	real_t border_right = style_rect.size.width - inner_rect.size.width - border_left;
	real_t border_bottom = style_rect.size.height - inner_rect.size.height - border_top;

	inner_corner_radius[0] = MAX(corner_radius[0] - MIN(border_top, border_left), 0);  // Top left.
	inner_corner_radius[1] = MAX(corner_radius[1] - MIN(border_top, border_right), 0); // Top right.
	inner_corner_radius[2] =
		MAX(corner_radius[2] - MIN(border_bottom, border_right), 0); // Bottom right.
	inner_corner_radius[3] =
		MAX(corner_radius[3] - MIN(border_bottom, border_left), 0); // Bottom left.
}

static inline void set_corner_scale(const Rect2& style_rect, const Rect2& inner_rect,
	const real_t corner_radius[4], Point2* inner_scale)
{
	real_t border_left = inner_rect.position.x - style_rect.position.x;
	real_t border_top = inner_rect.position.y - style_rect.position.y;
	real_t border_right = style_rect.size.width - inner_rect.size.width - border_left;
	real_t border_bottom = style_rect.size.height - inner_rect.size.height - border_top;

	// Amount of overflow along an edge.
	// Ex. SIDE_LEFT edge is the overflow between top_left and bottom_left corners.
	// MIN(0,) is to ignore underflow, and negating is to make values positive.
	real_t edge_overflow[4] = {-MIN(0, inner_rect.size.y - corner_radius[CORNER_TOP_LEFT] -
										   corner_radius[CORNER_BOTTOM_LEFT]),
		-MIN(0,
			inner_rect.size.x - corner_radius[CORNER_TOP_LEFT] - corner_radius[CORNER_TOP_RIGHT]),
		-MIN(0, inner_rect.size.y - corner_radius[CORNER_TOP_RIGHT] -
					corner_radius[CORNER_BOTTOM_RIGHT]),
		-MIN(0, inner_rect.size.x - corner_radius[CORNER_BOTTOM_LEFT] -
					corner_radius[CORNER_BOTTOM_RIGHT])};

	// Sums of borders.
	real_t hb_sum = border_left + border_right;
	real_t vb_sum = border_top + border_bottom;

	// Ratio of each side to the sum of itself and opposite side.
	// Since overflow only happens with opposite borders, you only need to get the ratio of each
	// border relative to the sum of involved borders.
	real_t ratios[4] = {// Prevent divide by 0 errors.
		hb_sum > 0 ? (border_left / hb_sum) : 0, vb_sum > 0 ? (border_top / vb_sum) : 0,
		hb_sum > 0 ? (border_right / hb_sum) : 0, vb_sum > 0 ? (border_bottom / vb_sum) : 0};

	// Raw amount each corner should shrink.
	Point2 corner_reduction[4] = {
		Point2(edge_overflow[SIDE_TOP] * ratios[SIDE_LEFT],
			edge_overflow[SIDE_LEFT] * ratios[SIDE_TOP]),
		Point2(edge_overflow[SIDE_TOP] * ratios[SIDE_RIGHT],
			edge_overflow[SIDE_RIGHT] * ratios[SIDE_TOP]),
		Point2(edge_overflow[SIDE_BOTTOM] * ratios[SIDE_RIGHT],
			edge_overflow[SIDE_RIGHT] * ratios[SIDE_BOTTOM]),
		Point2(edge_overflow[SIDE_BOTTOM] * ratios[SIDE_LEFT],
			edge_overflow[SIDE_LEFT] * ratios[SIDE_BOTTOM]),
	};

	// Corner Radii as Point2s.
	Point2 pcr[4] = {
		Point2(corner_radius[0], corner_radius[0]),
		Point2(corner_radius[1], corner_radius[1]),
		Point2(corner_radius[2], corner_radius[2]),
		Point2(corner_radius[3], corner_radius[3]),
	};

	// If corner radii are too small, they won't shrink the full amount.
	// Adjacent corners will have to shrink the leftovers if they can.
	// Minf(0) is to ignore non-leftovers, and negating is to make values positive.
	Point2 leftovers[4] = {
		-((pcr[0] - corner_reduction[0]).minf(0)),
		-((pcr[1] - corner_reduction[1]).minf(0)),
		-((pcr[2] - corner_reduction[2]).minf(0)),
		-((pcr[3] - corner_reduction[3]).minf(0)),
	};

	// New shrunken radii after distributing the leftovers.
	Point2 distributed[4] = {
		((pcr[0] - corner_reduction[0] - leftovers[3] - leftovers[1]).maxf(0)),
		((pcr[1] - corner_reduction[1] - leftovers[0] - leftovers[2]).maxf(0)),
		((pcr[2] - corner_reduction[2] - leftovers[1] - leftovers[3]).maxf(0)),
		((pcr[3] - corner_reduction[3] - leftovers[2] - leftovers[0]).maxf(0)),
	};

	// How much the curve should scale to achieve the shrunken radii.
	for (int i = 0; i < 4; i++) {
		// Unshrinkable is how much is still left over, even after distributing leftovers.
		// Exclude it from the final scale.
		Point2 unshrinkable =
			(leftovers[(i + 1) % 4] + leftovers[(i + 4 - 1) % 4] - distributed[i]).maxf(0);
		inner_scale[i] = distributed[i] / (pcr[i] - unshrinkable).maxf(FLT_EPSILON);
	}
}

static inline void draw_rounded_rectangle(Vector<Vector2>& verts, Vector<int>& indices,
	Vector<Color>& colors, const Rect2& style_rect, const real_t corner_radius[4],
	const Rect2& ring_rect, const Rect2& inner_rect, const Color& inner_color,
	const Color& outer_color, const int corner_detail, const Vector2& skew, bool is_filled = false)
{
	int vert_offset = verts.size();
	int adapted_corner_detail = (corner_radius[0] > 0) || (corner_radius[1] > 0) ||
										(corner_radius[2] > 0) || (corner_radius[3] > 0)
									? corner_detail
									: 1;

	bool draw_border = !is_filled;

	real_t ring_corner_radius[4];
	set_inner_corner_radius(style_rect, ring_rect, corner_radius, ring_corner_radius);

	Point2 ring_scale[4];
	set_corner_scale(style_rect, ring_rect, ring_corner_radius, ring_scale);

	// Corner radius center points.
	Vector<Point2> outer_points = {
		ring_rect.position +
			Vector2(ring_corner_radius[0], ring_corner_radius[0]) * ring_scale[0], // tl
		Point2(ring_rect.position.x + ring_rect.size.x - ring_corner_radius[1] * ring_scale[1].x,
			ring_rect.position.y + ring_corner_radius[1] * ring_scale[1].y), // tr
		ring_rect.position + ring_rect.size -
			Vector2(ring_corner_radius[2], ring_corner_radius[2]) * ring_scale[2], // br
		Point2(ring_rect.position.x + ring_corner_radius[3] * ring_scale[3].x,
			ring_rect.position.y + ring_rect.size.y - ring_corner_radius[3] * ring_scale[3].y) // bl
	};

	real_t inner_corner_radius[4];
	set_inner_corner_radius(style_rect, inner_rect, corner_radius, inner_corner_radius);

	Point2 inner_scale[4];
	set_corner_scale(style_rect, inner_rect, inner_corner_radius, inner_scale);

	Vector<Point2> inner_points = {
		inner_rect.position +
			Vector2(inner_corner_radius[0], inner_corner_radius[0]) * inner_scale[0], // tl
		Point2(
			inner_rect.position.x + inner_rect.size.x - inner_corner_radius[1] * inner_scale[1].x,
			inner_rect.position.y + inner_corner_radius[1] * inner_scale[1].y), // tr
		inner_rect.position + inner_rect.size -
			Vector2(inner_corner_radius[2], inner_corner_radius[2]) * inner_scale[2], // br
		Point2(inner_rect.position.x + inner_corner_radius[3] * inner_scale[3].x,
			inner_rect.position.y + inner_rect.size.y -
				inner_corner_radius[3] * inner_scale[3].y) // bl
	};

	// Calculate the vertices.

	// If the center is filled, we do not draw the border and directly use the inner ring as
	// reference. Because all calls to this method either draw a ring or a filled rounded rectangle,
	// but not both.
	const real_t quarter_arc_rad = Math::PI / 2.0;
	const Point2 style_rect_center = style_rect.get_center();

	const int colors_size = colors.size();
	const int verts_size = verts.size();
	const int new_verts_amount = (adapted_corner_detail + 1) * (draw_border ? 8 : 4);

	colors.resize(colors_size + new_verts_amount);
	verts.resize(verts_size + new_verts_amount);
	Color* colors_ptr = colors.ptrw();
	Vector2* verts_ptr = verts.ptrw();

	for (int corner_idx = 0; corner_idx < 4; corner_idx++) {
		for (int detail = 0; detail <= adapted_corner_detail; detail++) {
			int idx_ofs = (adapted_corner_detail + 1) * corner_idx + detail;
			if (draw_border) {
				idx_ofs *= 2;
			}

			const real_t pt_angle =
				(corner_idx + detail / (double)adapted_corner_detail) * quarter_arc_rad + Math::PI;
			const real_t angle_cosine = Math::cos(pt_angle);
			const real_t angle_sine = Math::sin(pt_angle);

			{
				const real_t x =
					inner_corner_radius[corner_idx] * angle_cosine * inner_scale[corner_idx].x +
					inner_points[corner_idx].x;
				const real_t y =
					inner_corner_radius[corner_idx] * angle_sine * inner_scale[corner_idx].y +
					inner_points[corner_idx].y;
				const float x_skew = -skew.x * (y - style_rect_center.y);
				const float y_skew = -skew.y * (x - style_rect_center.x);
				verts_ptr[verts_size + idx_ofs] = Vector2(x + x_skew, y + y_skew);
				colors_ptr[colors_size + idx_ofs] = inner_color;
			}

			if (draw_border) {
				const real_t x =
					ring_corner_radius[corner_idx] * angle_cosine * ring_scale[corner_idx].x +
					outer_points[corner_idx].x;
				const real_t y =
					ring_corner_radius[corner_idx] * angle_sine * ring_scale[corner_idx].y +
					outer_points[corner_idx].y;
				const float x_skew = -skew.x * (y - style_rect_center.y);
				const float y_skew = -skew.y * (x - style_rect_center.x);
				verts_ptr[verts_size + idx_ofs + 1] = Vector2(x + x_skew, y + y_skew);
				colors_ptr[colors_size + idx_ofs + 1] = outer_color;
			}
		}
	}

	int ring_vert_count = verts.size() - vert_offset;

	// Fill the indices and the colors for the border.

	if (draw_border) {
		int indices_size = indices.size();
		indices.resize(indices_size + ring_vert_count * 3);
		int* indices_ptr = indices.ptrw();

		for (int i = 0; i < ring_vert_count; i++) {
			int idx_ofs = indices_size + i * 3;
			indices_ptr[idx_ofs] = vert_offset + i % ring_vert_count;
			indices_ptr[idx_ofs + 1] = vert_offset + (i + 2) % ring_vert_count;
			indices_ptr[idx_ofs + 2] = vert_offset + (i + 1) % ring_vert_count;
		}
	}

	if (is_filled) {
		// Compute the triangles pattern to draw the rounded rectangle.
		// Consists of vertical stripes of two triangles each.

		int stripes_count = ring_vert_count / 2 - 1;
		int last_vert_id = ring_vert_count - 1;

		int indices_size = indices.size();
		indices.resize(indices_size + stripes_count * 6);
		int* indices_ptr = indices.ptrw();

		for (int i = 0; i < stripes_count; i++) {
			int idx_ofs = indices_size + i * 6;
			// Polygon 1.
			indices_ptr[idx_ofs] = vert_offset + i;
			indices_ptr[idx_ofs + 1] = vert_offset + last_vert_id - i - 1;
			indices_ptr[idx_ofs + 2] = vert_offset + i + 1;
			// Polygon 2.
			indices_ptr[idx_ofs + 3] = vert_offset + i;
			indices_ptr[idx_ofs + 4] = vert_offset + last_vert_id - i;
			indices_ptr[idx_ofs + 5] = vert_offset + last_vert_id - i - 1;
		}
	}
}

static inline void adapt_values(int p_index_a, int p_index_b, real_t* adapted_values,
	const real_t* p_values, const real_t p_width, const real_t p_max_a, const real_t p_max_b)
{
	real_t value_a = p_values[p_index_a];
	real_t value_b = p_values[p_index_b];
	real_t factor = MIN(1.0, p_width / (value_a + value_b));
	adapted_values[p_index_a] = MIN(MIN(value_a * factor, p_max_a), adapted_values[p_index_a]);
	adapted_values[p_index_b] = MIN(MIN(value_b * factor, p_max_b), adapted_values[p_index_b]);
}

void StyleBox::set_style_type(StyleType p_type)
{
	if (style_type == p_type) {
		return;
	}
	style_type = p_type;
	emit_changed();
}

float StyleBox::get_style_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0.0);

	switch (style_type) {
	case STYLE_EMPTY:
		return 0.0;
	case STYLE_FLAT:
		return border_width[p_side];
	case STYLE_TEXTURE:
		return texture_margin[p_side];
	case STYLE_LINE:
		if (vertical) {
			if (p_side == SIDE_LEFT || p_side == SIDE_RIGHT) {
				return thickness / 2.0;
			}
		}
		else if (p_side == SIDE_TOP || p_side == SIDE_BOTTOM) {
			return thickness / 2.0;
		}
		return 0.0;
	}
	return 0.0;
}

Size2 StyleBox::get_minimum_size() const
{
	Size2 min_size = Size2(get_margin(SIDE_LEFT) + get_margin(SIDE_RIGHT),
		get_margin(SIDE_TOP) + get_margin(SIDE_BOTTOM));
	Size2 custom_size;
	if (min_size.x < custom_size.x) {
		min_size.x = custom_size.x;
	}
	if (min_size.y < custom_size.y) {
		min_size.y = custom_size.y;
	}

	return min_size;
}

void StyleBox::set_content_margin(Side p_side, float p_value)
{
	ERR_FAIL_INDEX((int)p_side, 4);

	content_margin[p_side] = p_value;
	emit_changed();
}

void StyleBox::set_content_margin_all(float p_value)
{
	for (int i = 0; i < 4; i++) {
		content_margin[i] = p_value;
	}
	emit_changed();
}

void StyleBox::set_content_margin_individual(
	float p_left, float p_top, float p_right, float p_bottom)
{
	content_margin[SIDE_LEFT] = p_left;
	content_margin[SIDE_TOP] = p_top;
	content_margin[SIDE_RIGHT] = p_right;
	content_margin[SIDE_BOTTOM] = p_bottom;
	emit_changed();
}

float StyleBox::get_content_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0.0);

	return content_margin[p_side];
}

float StyleBox::get_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0.0);

	if (content_margin[p_side] < 0) {
		return get_style_margin(p_side);
	}
	else {
		return content_margin[p_side];
	}
}

Point2 StyleBox::get_offset() const { return Point2(get_margin(SIDE_LEFT), get_margin(SIDE_TOP)); }

CanvasItem* StyleBox::get_current_item_drawn() const
{
	return CanvasItem::get_current_item_drawn();
}

StyleBox::StyleBox(StyleType p_type) : style_type(p_type)
{
	for (int i = 0; i < 4; i++) {
		content_margin[i] = -1;
	}
}

Rect2 StyleBox::get_draw_rect(const Rect2& p_rect) const
{
	switch (style_type) {
	case STYLE_FLAT: {
		Rect2 draw_rect = p_rect.grow_individual(expand_margin[SIDE_LEFT], expand_margin[SIDE_TOP],
			expand_margin[SIDE_RIGHT], expand_margin[SIDE_BOTTOM]);

		if (shadow_size > 0) {
			Rect2 shadow_rect = draw_rect.grow(shadow_size);
			shadow_rect.position += shadow_offset;
			draw_rect = draw_rect.merge(shadow_rect);
		}

		return draw_rect;
	}
	case STYLE_TEXTURE:
		return p_rect.grow_individual(expand_margin[SIDE_LEFT], expand_margin[SIDE_TOP],
			expand_margin[SIDE_RIGHT], expand_margin[SIDE_BOTTOM]);
	case STYLE_EMPTY:
	case STYLE_LINE:
	default:
		return p_rect;
	}
}

void StyleBox::draw(RID p_canvas_item, const Rect2& p_rect) const
{
	switch (style_type) {
	case STYLE_EMPTY:
		return;
	case STYLE_FLAT:
		_draw_flat(p_canvas_item, p_rect);
		return;
	case STYLE_TEXTURE:
		_draw_texture(p_canvas_item, p_rect);
		return;
	case STYLE_LINE:
		_draw_line(p_canvas_item, p_rect);
		return;
	}
}

bool StyleBox::test_mask(const Vector2& p_point, const Rect2& p_rect) const { return true; }

// Shared STYLE_FLAT / STYLE_TEXTURE properties.

void StyleBox::set_expand_margin(Side p_side, float p_size)
{
	ERR_FAIL_INDEX((int)p_side, 4);
	expand_margin[p_side] = p_size;
	emit_changed();
}

void StyleBox::set_expand_margin_all(float p_expand_margin_size)
{
	for (int i = 0; i < 4; i++) {
		expand_margin[i] = p_expand_margin_size;
	}
	emit_changed();
}

void StyleBox::set_expand_margin_individual(
	float p_left, float p_top, float p_right, float p_bottom)
{
	expand_margin[SIDE_LEFT] = p_left;
	expand_margin[SIDE_TOP] = p_top;
	expand_margin[SIDE_RIGHT] = p_right;
	expand_margin[SIDE_BOTTOM] = p_bottom;
	emit_changed();
}

float StyleBox::get_expand_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0.0);
	return expand_margin[p_side];
}

void StyleBox::set_draw_center(bool p_enabled)
{
	draw_center = p_enabled;
	emit_changed();
}

bool StyleBox::is_draw_center_enabled() const { return draw_center; }

// STYLE_FLAT properties & drawing.

void StyleBox::set_bg_color(const Color& p_color)
{
	bg_color = p_color;
	emit_changed();
}

Color StyleBox::get_bg_color() const { return bg_color; }

void StyleBox::set_border_color(const Color& p_color)
{
	border_color = p_color;
	emit_changed();
}

Color StyleBox::get_border_color() const { return border_color; }

void StyleBox::set_border_width_all(int p_size)
{
	border_width[0] = p_size;
	border_width[1] = p_size;
	border_width[2] = p_size;
	border_width[3] = p_size;
	emit_changed();
}

int StyleBox::get_border_width_min() const
{
	return MIN(MIN(border_width[0], border_width[1]), MIN(border_width[2], border_width[3]));
}

void StyleBox::set_border_width(Side p_side, int p_width)
{
	ERR_FAIL_INDEX((int)p_side, 4);
	border_width[p_side] = p_width;
	emit_changed();
}

int StyleBox::get_border_width(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0);
	return border_width[p_side];
}

void StyleBox::set_border_blend(bool p_blend)
{
	blend_border = p_blend;
	emit_changed();
}

bool StyleBox::get_border_blend() const { return blend_border; }

void StyleBox::set_corner_radius(const Corner p_corner, const int radius)
{
	ERR_FAIL_INDEX((int)p_corner, 4);
	corner_radius[p_corner] = radius;
	emit_changed();
}

void StyleBox::set_corner_radius_all(int radius)
{
	for (int i = 0; i < 4; i++) {
		corner_radius[i] = radius;
	}

	emit_changed();
}

void StyleBox::set_corner_radius_individual(const int radius_top_left,
	const int radius_top_right, const int radius_bottom_right, const int radius_bottom_left)
{
	corner_radius[0] = radius_top_left;
	corner_radius[1] = radius_top_right;
	corner_radius[2] = radius_bottom_right;
	corner_radius[3] = radius_bottom_left;

	emit_changed();
}

int StyleBox::get_corner_radius(const Corner p_corner) const
{
	ERR_FAIL_INDEX_V((int)p_corner, 4, 0);
	return corner_radius[p_corner];
}

void StyleBox::set_corner_detail(const int& p_corner_detail)
{
	corner_detail = CLAMP(p_corner_detail, 1, 20);
	emit_changed();
}

int StyleBox::get_corner_detail() const { return corner_detail; }

void StyleBox::set_skew(Vector2 p_skew)
{
	skew = p_skew;
	emit_changed();
}

Vector2 StyleBox::get_skew() const { return skew; }

void StyleBox::set_shadow_color(const Color& p_color)
{
	shadow_color = p_color;
	emit_changed();
}

Color StyleBox::get_shadow_color() const { return shadow_color; }

void StyleBox::set_shadow_size(const int& p_size)
{
	shadow_size = p_size;
	emit_changed();
}

int StyleBox::get_shadow_size() const { return shadow_size; }

void StyleBox::set_shadow_offset(const Point2& p_offset)
{
	shadow_offset = p_offset;
	emit_changed();
}

Point2 StyleBox::get_shadow_offset() const { return shadow_offset; }

void StyleBox::set_anti_aliased(const bool& p_anti_aliased)
{
	anti_aliased = p_anti_aliased;
	emit_changed();
}

bool StyleBox::is_anti_aliased() const { return anti_aliased; }

void StyleBox::set_aa_size(const real_t p_aa_size)
{
	aa_size = CLAMP(p_aa_size, 0.01, 10);
	emit_changed();
}

real_t StyleBox::get_aa_size() const { return aa_size; }

void StyleBox::_draw_flat(RID p_canvas_item, const Rect2& p_rect) const
{
	bool draw_border = (border_width[0] > 0) || (border_width[1] > 0) || (border_width[2] > 0) ||
					   (border_width[3] > 0);
	bool draw_shadow = (shadow_size > 0);
	if (!draw_border && !draw_center && !draw_shadow) {
		return;
	}

	Rect2 style_rect = p_rect.grow_individual(expand_margin[SIDE_LEFT], expand_margin[SIDE_TOP],
		expand_margin[SIDE_RIGHT], expand_margin[SIDE_BOTTOM]);
	if (Math::is_zero_approx(style_rect.size.width) ||
		Math::is_zero_approx(style_rect.size.height)) {
		return;
	}

	const bool rounded_corners = (corner_radius[0] > 0) || (corner_radius[1] > 0) ||
								 (corner_radius[2] > 0) || (corner_radius[3] > 0);
	// Only enable antialiasing if it is actually needed. This improves performance
	// and maximizes sharpness for non-skewed StyleBoxes with sharp corners.
	const bool aa_on = (rounded_corners || !skew.is_zero_approx()) && anti_aliased;

	const bool blend_on = blend_border && draw_border;

	Color border_color_alpha = Color(border_color.r, border_color.g, border_color.b, 0);
	Color border_color_blend = (draw_center ? bg_color : border_color_alpha);
	Color border_color_inner = blend_on ? border_color_blend : border_color;

	// Adapt borders (prevent weird overlapping/glitchy drawings).
	real_t width = MAX(style_rect.size.width, 0);
	real_t height = MAX(style_rect.size.height, 0);
	real_t adapted_border[4] = {1000000.0, 1000000.0, 1000000.0, 1000000.0};
	adapt_values(SIDE_TOP, SIDE_BOTTOM, adapted_border, border_width, height, height, height);
	adapt_values(SIDE_LEFT, SIDE_RIGHT, adapted_border, border_width, width, width, width);

	// Adapt corners (prevent weird overlapping/glitchy drawings).
	real_t adapted_corner[4] = {1000000.0, 1000000.0, 1000000.0, 1000000.0};
	adapt_values(CORNER_TOP_RIGHT, CORNER_BOTTOM_RIGHT, adapted_corner, corner_radius, height,
		height - adapted_border[SIDE_BOTTOM], height - adapted_border[SIDE_TOP]);
	adapt_values(CORNER_TOP_LEFT, CORNER_BOTTOM_LEFT, adapted_corner, corner_radius, height,
		height - adapted_border[SIDE_BOTTOM], height - adapted_border[SIDE_TOP]);
	adapt_values(CORNER_TOP_LEFT, CORNER_TOP_RIGHT, adapted_corner, corner_radius, width,
		width - adapted_border[SIDE_RIGHT], width - adapted_border[SIDE_LEFT]);
	adapt_values(CORNER_BOTTOM_LEFT, CORNER_BOTTOM_RIGHT, adapted_corner, corner_radius, width,
		width - adapted_border[SIDE_RIGHT], width - adapted_border[SIDE_LEFT]);

	Rect2 infill_rect = style_rect.grow_individual(-adapted_border[SIDE_LEFT],
		-adapted_border[SIDE_TOP], -adapted_border[SIDE_RIGHT], -adapted_border[SIDE_BOTTOM]);

	Rect2 border_style_rect = style_rect;

	real_t aa_size_scaled = 1.0f;
	if (aa_on) {
		real_t scale_factor = TextServer::get_current_drawn_item_oversampling();
		if (scale_factor == 0.0) {
			scale_factor = 1.0;
		}

		// Adjust AA feather size to account for the 2D scale factor, so that
		// antialiasing doesn't become blurry at viewport resolutions higher
		// than the default when using the `canvas_items` stretch mode
		// (or when using `oversampling` values different than `1.0`).
		aa_size_scaled = aa_size / scale_factor;
	}

	if (aa_on) {
		for (int i = 0; i < 4; i++) {
			if (border_width[i] > 0) {
				border_style_rect = border_style_rect.grow_side((Side)i, -aa_size_scaled);
			}
		}
	}

	Vector<Point2> verts;
	Vector<int> indices;
	Vector<Color> colors;
	Vector<Point2> uvs;

	// Create shadow.
	if (draw_shadow) {
		Rect2 shadow_inner_rect = style_rect;
		shadow_inner_rect.position += shadow_offset;

		Rect2 shadow_rect = style_rect.grow(shadow_size);
		shadow_rect.position += shadow_offset;

		Color shadow_color_transparent = Color(shadow_color.r, shadow_color.g, shadow_color.b, 0);

		draw_rounded_rectangle(verts, indices, colors, shadow_inner_rect, adapted_corner,
			shadow_rect, shadow_inner_rect, shadow_color, shadow_color_transparent, corner_detail,
			skew);

		if (draw_center) {
			draw_rounded_rectangle(verts, indices, colors, shadow_inner_rect, adapted_corner,
				shadow_inner_rect, shadow_inner_rect, shadow_color, shadow_color, corner_detail,
				skew, true);
		}
	}

	// Create border (no AA).
	if (draw_border && !aa_on) {
		draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
			border_style_rect, infill_rect, border_color_inner, border_color, corner_detail, skew);
	}

	// Create infill (no AA).
	if (draw_center && (!aa_on || blend_on)) {
		draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
			infill_rect, infill_rect, bg_color, bg_color, corner_detail, skew, true);
	}

	if (aa_on) {
		real_t aa_border_width[4];
		real_t aa_border_width_half[4];
		real_t aa_fill_width[4];
		real_t aa_fill_width_half[4];

		if (draw_border) {
			for (int i = 0; i < 4; i++) {
				if (border_width[i] > 0) {
					aa_border_width[i] = aa_size_scaled;
					aa_border_width_half[i] = aa_size_scaled * 0.5;
					aa_fill_width[i] = 0;
					aa_fill_width_half[i] = 0;
				}
				else {
					aa_border_width[i] = 0;
					aa_border_width_half[i] = 0;
					aa_fill_width[i] = aa_size_scaled;
					aa_fill_width_half[i] = aa_size_scaled * 0.5;
				}
			}
		}
		else {
			for (int i = 0; i < 4; i++) {
				aa_border_width[i] = 0;
				aa_border_width_half[i] = 0;
				aa_fill_width[i] = aa_size_scaled;
				aa_fill_width_half[i] = aa_size_scaled * 0.5;
			}
		}

		if (draw_center) {
			// Infill rect, transparent side of antialiasing gradient (base infill rect enlarged by
			// AA size)
			Rect2 infill_rect_aa_transparent = infill_rect.grow_individual(
				aa_fill_width_half[SIDE_LEFT], aa_fill_width_half[SIDE_TOP],
				aa_fill_width_half[SIDE_RIGHT], aa_fill_width_half[SIDE_BOTTOM]);
			// Infill rect, colored side of antialiasing gradient (base infill rect shrunk by AA
			// size)
			Rect2 infill_rect_aa_colored = infill_rect_aa_transparent.grow_individual(
				-aa_fill_width[SIDE_LEFT], -aa_fill_width[SIDE_TOP], -aa_fill_width[SIDE_RIGHT],
				-aa_fill_width[SIDE_BOTTOM]);
			if (!blend_on) {
				// Create center fill, not antialiased yet
				draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
					infill_rect_aa_colored, infill_rect_aa_colored, bg_color, bg_color,
					corner_detail, skew, true);
			}
			if (!blend_on || !draw_border) {
				Color alpha_bg = Color(bg_color.r, bg_color.g, bg_color.b, 0);
				// Add antialiasing on the center fill
				draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
					infill_rect_aa_transparent, infill_rect_aa_colored, bg_color, alpha_bg,
					corner_detail, skew);
			}
		}

		if (draw_border) {
			// Inner border rect, fully colored side of antialiasing gradient (base inner rect
			// enlarged by AA size)
			Rect2 inner_rect_aa_colored = infill_rect.grow_individual(
				aa_border_width_half[SIDE_LEFT], aa_border_width_half[SIDE_TOP],
				aa_border_width_half[SIDE_RIGHT], aa_border_width_half[SIDE_BOTTOM]);
			// Inner border rect, transparent side of antialiasing gradient (base inner rect shrunk
			// by AA size)
			Rect2 inner_rect_aa_transparent = inner_rect_aa_colored.grow_individual(
				-aa_border_width[SIDE_LEFT], -aa_border_width[SIDE_TOP],
				-aa_border_width[SIDE_RIGHT], -aa_border_width[SIDE_BOTTOM]);
			// Outer border rect, transparent side of antialiasing gradient (base outer rect
			// enlarged by AA size)
			Rect2 outer_rect_aa_transparent = style_rect.grow_individual(
				aa_border_width_half[SIDE_LEFT], aa_border_width_half[SIDE_TOP],
				aa_border_width_half[SIDE_RIGHT], aa_border_width_half[SIDE_BOTTOM]);
			// Outer border rect, colored side of antialiasing gradient (base outer rect shrunk by
			// AA size)
			Rect2 outer_rect_aa_colored = border_style_rect.grow_individual(
				aa_border_width_half[SIDE_LEFT], aa_border_width_half[SIDE_TOP],
				aa_border_width_half[SIDE_RIGHT], aa_border_width_half[SIDE_BOTTOM]);

			// Create border ring, not antialiased yet
			draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
				outer_rect_aa_colored, ((blend_on) ? infill_rect : inner_rect_aa_colored),
				border_color_inner, border_color, corner_detail, skew);
			if (!blend_on) {
				// Add antialiasing on the ring inner border
				draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
					inner_rect_aa_colored, inner_rect_aa_transparent, border_color_blend,
					border_color, corner_detail, skew);
			}
			// Add antialiasing on the ring outer border
			draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
				outer_rect_aa_transparent, outer_rect_aa_colored, border_color, border_color_alpha,
				corner_detail, skew);
		}
	}

	// Compute UV coordinates.
	Rect2 uv_rect = style_rect.grow(aa_on ? aa_size_scaled : 0);
	uvs.resize(verts.size());
	Point2* uvs_ptr = uvs.ptrw();
	for (int i = 0; i < verts.size(); i++) {
		uvs_ptr[i].x = (verts[i].x - uv_rect.position.x) / uv_rect.size.width;
		uvs_ptr[i].y = (verts[i].y - uv_rect.position.y) / uv_rect.size.height;
	}

	// Draw stylebox.
	Renderer::canvas_item_add_triangle_array(p_canvas_item, indices, verts, colors, uvs);
}

// STYLE_TEXTURE properties & drawing.

void StyleBox::set_texture(Ref<Texture2D> p_texture)
{
	if (texture == p_texture) {
		return;
	}
	texture = p_texture;
	emit_changed();
}

Ref<Texture2D> StyleBox::get_texture() const { return texture; }

void StyleBox::set_texture_margin(Side p_side, float p_size)
{
	ERR_FAIL_INDEX((int)p_side, 4);

	texture_margin[p_side] = p_size;
	emit_changed();
}

void StyleBox::set_texture_margin_all(float p_size)
{
	for (int i = 0; i < 4; i++) {
		texture_margin[i] = p_size;
	}
	emit_changed();
}

void StyleBox::set_texture_margin_individual(
	float p_left, float p_top, float p_right, float p_bottom)
{
	texture_margin[SIDE_LEFT] = p_left;
	texture_margin[SIDE_TOP] = p_top;
	texture_margin[SIDE_RIGHT] = p_right;
	texture_margin[SIDE_BOTTOM] = p_bottom;
	emit_changed();
}

float StyleBox::get_texture_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0.0);

	return texture_margin[p_side];
}

void StyleBox::set_region_rect(const Rect2& p_region_rect)
{
	if (region_rect == p_region_rect) {
		return;
	}

	region_rect = p_region_rect;
	emit_changed();
}

Rect2 StyleBox::get_region_rect() const { return region_rect; }

void StyleBox::set_h_axis_stretch_mode(AxisStretchMode p_mode)
{
	ERR_FAIL_INDEX((int)p_mode, 3);
	axis_h = p_mode;
	emit_changed();
}

StyleBox::AxisStretchMode StyleBox::get_h_axis_stretch_mode() const { return axis_h; }

void StyleBox::set_v_axis_stretch_mode(AxisStretchMode p_mode)
{
	ERR_FAIL_INDEX((int)p_mode, 3);
	axis_v = p_mode;
	emit_changed();
}

StyleBox::AxisStretchMode StyleBox::get_v_axis_stretch_mode() const { return axis_v; }

void StyleBox::set_modulate(const Color& p_modulate)
{
	if (modulate == p_modulate) {
		return;
	}
	modulate = p_modulate;
	emit_changed();
}

Color StyleBox::get_modulate() const { return modulate; }

void StyleBox::_draw_texture(RID p_canvas_item, const Rect2& p_rect) const
{
	if (texture.is_null()) {
		return;
	}

	Rect2 rect = p_rect;
	Rect2 src_rect = region_rect;

	texture->get_rect_region(rect, src_rect, rect, src_rect);

	rect.position.x -= expand_margin[SIDE_LEFT];
	rect.position.y -= expand_margin[SIDE_TOP];
	rect.size.x += expand_margin[SIDE_LEFT] + expand_margin[SIDE_RIGHT];
	rect.size.y += expand_margin[SIDE_TOP] + expand_margin[SIDE_BOTTOM];

	Vector2 start_offset = Vector2(texture_margin[SIDE_LEFT], texture_margin[SIDE_TOP]);
	Vector2 end_offset = Vector2(texture_margin[SIDE_RIGHT], texture_margin[SIDE_BOTTOM]);

	Renderer::canvas_item_add_nine_patch(p_canvas_item, rect, src_rect,
		texture->get_scaled_rid(), start_offset, end_offset, RSE::NinePatchAxisMode(axis_h),
		RSE::NinePatchAxisMode(axis_v), draw_center, modulate);
}

// STYLE_LINE properties & drawing.

void StyleBox::set_color(const Color& p_color)
{
	color = p_color;
	emit_changed();
}

Color StyleBox::get_color() const { return color; }

void StyleBox::set_thickness(int p_thickness)
{
	thickness = p_thickness;
	emit_changed();
}

int StyleBox::get_thickness() const { return thickness; }

void StyleBox::set_vertical(bool p_vertical)
{
	vertical = p_vertical;
	emit_changed();
}

bool StyleBox::is_vertical() const { return vertical; }

void StyleBox::set_grow_end(float p_grow_end)
{
	grow_end = p_grow_end;
	emit_changed();
}

float StyleBox::get_grow_end() const { return grow_end; }

void StyleBox::set_grow_begin(float p_grow_begin)
{
	grow_begin = p_grow_begin;
	emit_changed();
}

float StyleBox::get_grow_begin() const { return grow_begin; }

void StyleBox::_draw_line(RID p_canvas_item, const Rect2& p_rect) const
{
	Rect2i r = p_rect;

	if (vertical) {
		r.position.y -= grow_begin;
		r.size.y += (grow_begin + grow_end);
		r.size.x = thickness;
	}
	else {
		r.position.x -= grow_begin;
		r.size.x += (grow_begin + grow_end);
		r.size.y = thickness;
	}

	Renderer::canvas_item_add_rect(p_canvas_item, r, color);
}

// ---------------------------------------------------------------------------
// LuaScripting
// ---------------------------------------------------------------------------
// Dynamically loaded at runtime in Editor / Debug builds so shipped
// production release builds carry zero Lua runtime dependency or bloat.

#if (defined(TOOLS_ENABLED) || defined(DEBUG_ENABLED)) && !defined(WEB_ENABLED)
#if defined(WINDOWS_ENABLED) || defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(UNIX_ENABLED) || defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
#include <dlfcn.h>
#define VOLTAIRE_LUA_POSIX_DL 1
#endif
#endif

namespace LuaScripting
{

static LogCallback s_log_callback = nullptr;

void set_log_callback(LogCallback p_cb)
{
	s_log_callback = p_cb;
}

#if (defined(TOOLS_ENABLED) || defined(DEBUG_ENABLED)) && (defined(VOLTAIRE_LUA_POSIX_DL) || defined(WINDOWS_ENABLED) || defined(_WIN32))

using LuaStatePtr = void*;
using LuaCFunction = int (*)(void*);

// Lua C API type tags (identical across Lua 5.1, 5.2, 5.3, 5.4, and LuaJIT)
constexpr int VLUA_OK = 0;
constexpr int VLUA_TNIL = 0;
constexpr int VLUA_TBOOLEAN = 1;
constexpr int VLUA_TNUMBER = 3;
constexpr int VLUA_TSTRING = 4;
constexpr int VLUA_TTABLE = 5;
constexpr int VLUA_TFUNCTION = 6;
constexpr int VLUA_TUSERDATA = 7;

static void* s_lua_lib_handle = nullptr;
static bool s_lua_load_attempted = false;
static bool s_lua_api_ready = false;
static String s_lua_lib_name;
static int s_lua_abi_gen = 54; // 54 = Lua 5.4, 52 = Lua 5.2/5.3, 51 = Lua 5.1/LuaJIT
static int s_lua_registry_idx = -1001000;
static int s_lua_globals_idx = -10002;

// Dynamically bound Lua C API function pointers
static LuaStatePtr (*fn_luaL_newstate)() = nullptr;
static void (*fn_luaL_openlibs)(LuaStatePtr) = nullptr;
static void (*fn_lua_close)(LuaStatePtr) = nullptr;
static int (*fn_lua_gettop)(LuaStatePtr) = nullptr;
static void (*fn_lua_settop)(LuaStatePtr, int) = nullptr;
static void (*fn_lua_pushvalue)(LuaStatePtr, int) = nullptr;
static int (*fn_lua_type)(LuaStatePtr, int) = nullptr;
static int (*fn_lua_rawequal)(LuaStatePtr, int, int) = nullptr;
static void (*fn_lua_pushnil)(LuaStatePtr) = nullptr;
static void (*fn_lua_pushnumber)(LuaStatePtr, double) = nullptr;
static void (*fn_lua_pushboolean)(LuaStatePtr, int) = nullptr;
static void (*fn_lua_pushlstring)(LuaStatePtr, const char*, size_t) = nullptr;
static void (*fn_lua_pushstring)(LuaStatePtr, const char*) = nullptr;
static void (*fn_lua_pushcclosure)(LuaStatePtr, LuaCFunction, int) = nullptr;
static const char* (*fn_lua_tolstring)(LuaStatePtr, int, size_t*) = nullptr;
static int (*fn_lua_toboolean)(LuaStatePtr, int) = nullptr;
static double (*fn_lua_tonumberx)(LuaStatePtr, int, int*) = nullptr;
static double (*fn_lua_tonumber51)(LuaStatePtr, int) = nullptr;
static void (*fn_lua_createtable)(LuaStatePtr, int, int) = nullptr;
static void (*fn_lua_getfield)(LuaStatePtr, int, const char*) = nullptr;
static void (*fn_lua_setfield)(LuaStatePtr, int, const char*) = nullptr;
static void (*fn_lua_rawgeti)(LuaStatePtr, int, int64_t) = nullptr;
static void (*fn_lua_rawseti)(LuaStatePtr, int, int64_t) = nullptr;
static void (*fn_lua_getglobal)(LuaStatePtr, const char*) = nullptr;
static void (*fn_lua_setglobal)(LuaStatePtr, const char*) = nullptr;
static int (*fn_lua_setmetatable)(LuaStatePtr, int) = nullptr;
static int (*fn_lua_getmetatable)(LuaStatePtr, int) = nullptr;
static void* (*fn_lua_touserdata)(LuaStatePtr, int) = nullptr;
static void* (*fn_lua_newuserdatauv)(LuaStatePtr, size_t, int) = nullptr;
static void* (*fn_lua_newuserdata51)(LuaStatePtr, size_t) = nullptr;
static int (*fn_luaL_newmetatable)(LuaStatePtr, const char*) = nullptr;
static int (*fn_luaL_ref)(LuaStatePtr, int) = nullptr;
static void (*fn_luaL_unref)(LuaStatePtr, int, int) = nullptr;
static int (*fn_luaL_loadbufferx)(LuaStatePtr, const char*, size_t, const char*, const char*) = nullptr;
static int (*fn_luaL_loadbuffer51)(LuaStatePtr, const char*, size_t, const char*) = nullptr;
static int (*fn_lua_pcallk)(LuaStatePtr, int, int, int, intptr_t, void*) = nullptr;
static int (*fn_lua_pcall51)(LuaStatePtr, int, int, int) = nullptr;
static void (*fn_luaL_traceback)(LuaStatePtr, LuaStatePtr, const char*, int) = nullptr;

// Active VM & scene state
static LuaStatePtr s_vm = nullptr;
static String s_active_project_dir;
static String s_active_entry_script;
static bool s_project_script_loaded = false;
static double s_elapsed_time = 0.0;

// Crash-proof monotonic uint64_t handle <-> Node* mapping
static uint64_t s_next_node_handle = 1;
static HashMap<Node*, uint64_t> s_ptr_to_handle;
static HashMap<uint64_t, Node*> s_handle_to_ptr;
static LocalVector<uint64_t> s_project_spawned_handles;
static uint64_t s_overlay_node_handle = 0;

// Per-node script instance state: (lua_registry_ref, (initialized, script_path))
using NodeInstanceEntry = Pair<int, Pair<bool, String>>;
static HashMap<uint64_t, NodeInstanceEntry> s_node_instances;

// Edge-triggered key state tracking for voltaire.key_just_pressed(...)
static HashSet<int> s_prev_keys_down;
static HashSet<int> s_curr_keys_down;

static void _lua_emit_log(const String& p_msg)
{
	__print_line(p_msg);
	if (s_log_callback) {
		s_log_callback(p_msg);
	}
}

static void* _raw_dl_open(const char* p_name)
{
#if defined(VOLTAIRE_LUA_POSIX_DL)
	return dlopen(p_name, RTLD_NOW | RTLD_LOCAL);
#elif defined(WINDOWS_ENABLED) || defined(_WIN32)
	return reinterpret_cast<void*>(LoadLibraryA(p_name));
#else
	(void)p_name;
	return nullptr;
#endif
}

static void* _raw_dl_sym(void* p_lib, const char* p_sym)
{
#if defined(VOLTAIRE_LUA_POSIX_DL)
	return dlsym(p_lib, p_sym);
#elif defined(WINDOWS_ENABLED) || defined(_WIN32)
	return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(p_lib), p_sym));
#else
	(void)p_lib;
	(void)p_sym;
	return nullptr;
#endif
}

static void _raw_dl_close(void* p_lib)
{
	if (!p_lib) {
		return;
	}
#if defined(VOLTAIRE_LUA_POSIX_DL)
	dlclose(p_lib);
#elif defined(WINDOWS_ENABLED) || defined(_WIN32)
	FreeLibrary(reinterpret_cast<HMODULE>(p_lib));
#endif
}

template <typename T>
static bool _bind_sym(void* p_lib, const char* p_name, T& r_out)
{
	void* s = _raw_dl_sym(p_lib, p_name);
	r_out = reinterpret_cast<T>(s);
	return s != nullptr;
}

static bool _try_bind_lua_library(void* p_lib)
{
	if (!p_lib) {
		return false;
	}
	if (!_bind_sym(p_lib, "luaL_newstate", fn_luaL_newstate) ||
		!_bind_sym(p_lib, "luaL_openlibs", fn_luaL_openlibs) ||
		!_bind_sym(p_lib, "lua_close", fn_lua_close) ||
		!_bind_sym(p_lib, "lua_gettop", fn_lua_gettop) ||
		!_bind_sym(p_lib, "lua_settop", fn_lua_settop) ||
		!_bind_sym(p_lib, "lua_pushvalue", fn_lua_pushvalue) ||
		!_bind_sym(p_lib, "lua_type", fn_lua_type) ||
		!_bind_sym(p_lib, "lua_rawequal", fn_lua_rawequal) ||
		!_bind_sym(p_lib, "lua_pushnil", fn_lua_pushnil) ||
		!_bind_sym(p_lib, "lua_pushnumber", fn_lua_pushnumber) ||
		!_bind_sym(p_lib, "lua_pushboolean", fn_lua_pushboolean) ||
		!_bind_sym(p_lib, "lua_pushlstring", fn_lua_pushlstring) ||
		!_bind_sym(p_lib, "lua_pushstring", fn_lua_pushstring) ||
		!_bind_sym(p_lib, "lua_pushcclosure", fn_lua_pushcclosure) ||
		!_bind_sym(p_lib, "lua_tolstring", fn_lua_tolstring) ||
		!_bind_sym(p_lib, "lua_toboolean", fn_lua_toboolean) ||
		!_bind_sym(p_lib, "lua_createtable", fn_lua_createtable) ||
		!_bind_sym(p_lib, "lua_getfield", fn_lua_getfield) ||
		!_bind_sym(p_lib, "lua_setfield", fn_lua_setfield) ||
		!_bind_sym(p_lib, "lua_rawgeti", fn_lua_rawgeti) ||
		!_bind_sym(p_lib, "lua_rawseti", fn_lua_rawseti) ||
		!_bind_sym(p_lib, "lua_setmetatable", fn_lua_setmetatable) ||
		!_bind_sym(p_lib, "lua_getmetatable", fn_lua_getmetatable) ||
		!_bind_sym(p_lib, "lua_touserdata", fn_lua_touserdata) ||
		!_bind_sym(p_lib, "luaL_newmetatable", fn_luaL_newmetatable) ||
		!_bind_sym(p_lib, "luaL_ref", fn_luaL_ref) ||
		!_bind_sym(p_lib, "luaL_unref", fn_luaL_unref)) {
		return false;
	}

	_bind_sym(p_lib, "lua_tonumberx", fn_lua_tonumberx);
	_bind_sym(p_lib, "lua_tonumber", fn_lua_tonumber51);
	_bind_sym(p_lib, "lua_getglobal", fn_lua_getglobal);
	_bind_sym(p_lib, "lua_setglobal", fn_lua_setglobal);
	_bind_sym(p_lib, "lua_newuserdatauv", fn_lua_newuserdatauv);
	_bind_sym(p_lib, "lua_newuserdata", fn_lua_newuserdata51);
	_bind_sym(p_lib, "luaL_loadbufferx", fn_luaL_loadbufferx);
	_bind_sym(p_lib, "luaL_loadbuffer", fn_luaL_loadbuffer51);
	_bind_sym(p_lib, "lua_pcallk", fn_lua_pcallk);
	_bind_sym(p_lib, "lua_pcall", fn_lua_pcall51);
	_bind_sym(p_lib, "luaL_traceback", fn_luaL_traceback);

	if (!fn_lua_tonumberx && !fn_lua_tonumber51) {
		return false;
	}
	if (!fn_luaL_loadbufferx && !fn_luaL_loadbuffer51) {
		return false;
	}
	if (!fn_lua_pcallk && !fn_lua_pcall51) {
		return false;
	}
	if (!fn_lua_newuserdatauv && !fn_lua_newuserdata51) {
		return false;
	}

	if (fn_lua_newuserdatauv) {
		s_lua_abi_gen = 54;
		s_lua_registry_idx = -1001000;
	} else if (fn_lua_pcallk) {
		s_lua_abi_gen = 52;
		s_lua_registry_idx = -1001000;
	} else {
		s_lua_abi_gen = 51;
		s_lua_registry_idx = -10000;
		s_lua_globals_idx = -10002;
	}
	return true;
}

static bool _ensure_lua_library_loaded()
{
	if (s_lua_api_ready) {
		return true;
	}
	if (s_lua_load_attempted) {
		return false;
	}
	s_lua_load_attempted = true;

	Vector<String> candidates;
	String env_override = OS::get_environment("VOLTAIRE_LUA_LIB").strip_edges();
	if (!env_override.is_empty()) {
		candidates.push_back(env_override);
	}

	String exe_dir = OS::get_executable_path().get_base_dir();
#if defined(WINDOWS_ENABLED) || defined(_WIN32)
	static const char* const k_names[] = {
		"lua54.dll", "liblua54.dll", "lua5.4.dll",
		"lua53.dll", "liblua53.dll", "lua51.dll", "luajit.dll", "lua.dll"
	};
#elif defined(__APPLE__)
	static const char* const k_names[] = {
		"liblua.5.4.dylib", "liblua5.4.dylib", "/opt/homebrew/lib/liblua.dylib",
		"/usr/local/lib/liblua.dylib", "liblua.5.3.dylib",
		"libluajit-5.1.2.dylib", "libluajit-5.1.dylib", "liblua.dylib"
	};
#else
	static const char* const k_names[] = {
		"liblua5.4.so.0", "liblua5.4.so", "liblua-5.4.so", "liblua.so.5.4",
		"liblua5.3.so.0", "liblua5.3.so", "liblua-5.3.so", "liblua.so.5.3",
		"liblua5.2.so.0", "liblua5.2.so",
		"libluajit-5.1.so.2", "libluajit-5.1.so",
		"liblua5.1.so.0", "liblua5.1.so", "liblua.so"
	};
#endif

	for (size_t i = 0; i < sizeof(k_names) / sizeof(k_names[0]); i++) {
		if (!exe_dir.is_empty() && k_names[i][0] != '/') {
			String bundled = exe_dir.path_join(k_names[i]);
			if (FileAccess::exists(bundled)) {
				candidates.push_back(bundled);
			}
		}
		candidates.push_back(String::utf8(k_names[i]));
	}

	for (int i = 0; i < candidates.size(); i++) {
		CharString cstr = candidates[i].utf8();
		void* lib = _raw_dl_open(cstr.get_data());
		if (!lib) {
			continue;
		}
		if (_try_bind_lua_library(lib)) {
			s_lua_lib_handle = lib;
			s_lua_lib_name = candidates[i];
			s_lua_api_ready = true;
			return true;
		}
		_raw_dl_close(lib);
	}

	_lua_emit_log("[Lua] Could not find a host Lua shared library (liblua5.4 / liblua5.3 / libluajit). Set VOLTAIRE_LUA_LIB or install liblua5.4-0.");
	return false;
}

// Thin ABI-unified Lua stack wrappers
static inline void _vlua_pop(LuaStatePtr L, int p_n)
{
	fn_lua_settop(L, -p_n - 1);
}

static inline int _vlua_abs_idx(LuaStatePtr L, int p_idx)
{
	if (p_idx > 0 || p_idx <= s_lua_registry_idx) {
		return p_idx;
	}
	return fn_lua_gettop(L) + p_idx + 1;
}

static inline double _vlua_tonumber(LuaStatePtr L, int p_idx, double p_default = 0.0)
{
	if (fn_lua_type(L, p_idx) != VLUA_TNUMBER) {
		return p_default;
	}
	if (fn_lua_tonumberx) {
		return fn_lua_tonumberx(L, p_idx, nullptr);
	}
	return fn_lua_tonumber51(L, p_idx);
}

static inline String _vlua_tostring(LuaStatePtr L, int p_idx, const String& p_default = String())
{
	int t = fn_lua_type(L, p_idx);
	if (t != VLUA_TSTRING && t != VLUA_TNUMBER) {
		return p_default;
	}
	size_t len = 0;
	const char* s = fn_lua_tolstring(L, p_idx, &len);
	return s ? String::utf8(s, (int)len) : p_default;
}

static inline void _vlua_push_string(LuaStatePtr L, const String& p_str)
{
	CharString cs = p_str.utf8();
	fn_lua_pushlstring(L, cs.get_data(), (size_t)cs.length());
}

static inline void _vlua_push_cfunc(LuaStatePtr L, LuaCFunction p_fn)
{
	fn_lua_pushcclosure(L, p_fn, 0);
}

static inline void _vlua_getglobal(LuaStatePtr L, const char* p_name)
{
	if (fn_lua_getglobal) {
		fn_lua_getglobal(L, p_name);
	} else {
		fn_lua_getfield(L, s_lua_globals_idx, p_name);
	}
}

static inline void _vlua_setglobal(LuaStatePtr L, const char* p_name)
{
	if (fn_lua_setglobal) {
		fn_lua_setglobal(L, p_name);
	} else {
		fn_lua_setfield(L, s_lua_globals_idx, p_name);
	}
}

static inline void* _vlua_newuserdata(LuaStatePtr L, size_t p_sz)
{
	if (fn_lua_newuserdatauv) {
		return fn_lua_newuserdatauv(L, p_sz, 0);
	}
	return fn_lua_newuserdata51(L, p_sz);
}

static inline int _vlua_loadbuffer(LuaStatePtr L, const char* p_buf, size_t p_sz, const char* p_name)
{
	if (fn_luaL_loadbufferx) {
		return fn_luaL_loadbufferx(L, p_buf, p_sz, p_name, "t");
	}
	return fn_luaL_loadbuffer51(L, p_buf, p_sz, p_name);
}

static int _lua_traceback_msgh(LuaStatePtr L)
{
	size_t len = 0;
	const char* msg = fn_lua_tolstring(L, 1, &len);
	if (fn_luaL_traceback) {
		fn_luaL_traceback(L, L, msg ? msg : "(Lua runtime error)", 1);
		return 1;
	}
	if (!msg) {
		fn_lua_pushstring(L, "(Lua runtime error)");
	}
	return 1;
}

static bool _vlua_pcall_logged(LuaStatePtr L, int p_nargs, int p_nresults, const char* p_context)
{
	const int func_idx = fn_lua_gettop(L) - p_nargs;
	_vlua_push_cfunc(L, &_lua_traceback_msgh);
	// Move error handler beneath function + args using insert replacement:
	// Stack currently: [..., func, arg1..argN, msgh]
	// Save msgh in a temporary slot or push before func when possible; since lua_insert
	// changed to lua_rotate in 5.3, we simply call without msgh if nargs > 4, or rebuild stack cleanly!
	_vlua_pop(L, 1);

	int status = 0;
	if (fn_lua_pcallk) {
		status = fn_lua_pcallk(L, p_nargs, p_nresults, 0, 0, nullptr);
	} else {
		status = fn_lua_pcall51(L, p_nargs, p_nresults, 0);
	}
	(void)func_idx;
	if (status != VLUA_OK) {
		String err_msg = _vlua_tostring(L, -1, "Unknown Lua error");
		_vlua_pop(L, 1);
		_lua_emit_log(String("[Lua Error] (") + String::utf8(p_context) + "): " + err_msg);
		return false;
	}
	return true;
}

// Call a function where msgh WAS pushed directly beneath the function at `p_msgh_idx`
static bool _vlua_pcall_with_msgh(LuaStatePtr L, int p_nargs, int p_nresults, int p_msgh_idx, const char* p_context)
{
	int status = 0;
	if (fn_lua_pcallk) {
		status = fn_lua_pcallk(L, p_nargs, p_nresults, p_msgh_idx, 0, nullptr);
	} else {
		status = fn_lua_pcall51(L, p_nargs, p_nresults, p_msgh_idx);
	}
	if (status != VLUA_OK) {
		String err_msg = _vlua_tostring(L, -1, "Unknown Lua error");
		_vlua_pop(L, 1); // pop error
		_vlua_pop(L, 1); // pop msgh
		_lua_emit_log(String("[Lua Error] (") + String::utf8(p_context) + "): " + err_msg);
		return false;
	}
	// If p_nresults == 0, msgh is now on top of stack
	if (p_nresults == 0) {
		_vlua_pop(L, 1);
	}
	return true;
}

// ---------------------------------------------------------------------------
// LuaScripting: Crash-Proof Node Handle Management
// ---------------------------------------------------------------------------

static constexpr const char* k_node_metatable = "Voltaire.Node";

static uint64_t _register_node_handle(Node* p_node)
{
	if (!p_node) {
		return 0;
	}
	if (const uint64_t* existing = s_ptr_to_handle.getptr(p_node)) {
		return *existing;
	}
	uint64_t h = s_next_node_handle++;
	s_ptr_to_handle[p_node] = h;
	s_handle_to_ptr[h] = p_node;
	return h;
}

static Node* _resolve_node_handle(uint64_t p_handle)
{
	if (p_handle == 0) {
		return nullptr;
	}
	Node** pp = s_handle_to_ptr.getptr(p_handle);
	return pp ? *pp : nullptr;
}

static void _push_node(LuaStatePtr L, Node* p_node)
{
	if (!p_node) {
		fn_lua_pushnil(L);
		return;
	}
	uint64_t h = _register_node_handle(p_node);
	uint64_t* ud = static_cast<uint64_t*>(_vlua_newuserdata(L, sizeof(uint64_t)));
	*ud = h;
	fn_lua_getfield(L, s_lua_registry_idx, k_node_metatable);
	fn_lua_setmetatable(L, -2);
}

static uint64_t _extract_node_handle(LuaStatePtr L, int p_idx)
{
	int abs_i = _vlua_abs_idx(L, p_idx);
	int tp = fn_lua_type(L, abs_i);
	if (tp == VLUA_TTABLE) {
		// Support passing `self` table from per-node scripts interchangeably with `self.node` userdata!
		fn_lua_getfield(L, abs_i, "__node_ud");
		uint64_t h = _extract_node_handle(L, -1);
		_vlua_pop(L, 1);
		return h;
	}
	if (tp != VLUA_TUSERDATA) {
		return 0;
	}
	void* raw = fn_lua_touserdata(L, abs_i);
	if (!raw || !fn_lua_getmetatable(L, abs_i)) {
		return 0;
	}
	fn_lua_getfield(L, s_lua_registry_idx, k_node_metatable);
	bool matches = fn_lua_rawequal(L, -1, -2) != 0;
	_vlua_pop(L, 2);
	return matches ? *static_cast<uint64_t*>(raw) : 0;
}

static Node* _extract_node(LuaStatePtr L, int p_idx)
{
	return _resolve_node_handle(_extract_node_handle(L, p_idx));
}

static String _describe_node_type(Node* p_node)
{
	if (!p_node) {
		return "DestroyedNode";
	}
	if (node_as_window(p_node)) {
		return "Window";
	}
	if (node_as_camera_3d(p_node)) {
		return "Camera3D";
	}
	if (node_as_light_3d(p_node)) {
		return "Light3D";
	}
	if (node_as_world_environment(p_node)) {
		return "WorldEnvironment";
	}
	if (node_as_physics_body_3d(p_node)) {
		return "PhysicsBody3D";
	}
	if (node_as_mesh_instance_3d(p_node)) {
		return "MeshInstance3D";
	}
	if (node_as_node_3d(p_node)) {
		return "Node3D";
	}
	if (node_as_physics_body_2d(p_node)) {
		return "PhysicsBody2D";
	}
	if (node_as_sprite_2d(p_node)) {
		return "Sprite2D";
	}
	if (node_as_node_2d(p_node)) {
		return "Node2D";
	}
	if (node_as_control(p_node)) {
		return "Control";
	}
	return "Node";
}

// ---------------------------------------------------------------------------
// LuaScripting: Visual & Material Helpers for Spawners
// ---------------------------------------------------------------------------

static void _draw_lua_colored_box2d(CanvasItem* p_item)
{
	if (!p_item) {
		return;
	}
	Size2 sz = p_item->get_custom_draw_size();
	if (sz.x > 0.0f && sz.y > 0.0f) {
		p_item->draw_rect(Rect2(-sz * 0.5f, sz), Color(1.0f, 1.0f, 1.0f, 1.0f));
	}
}

static void _draw_lua_project_overlay(CanvasItem* p_item)
{
	if (!p_item || !s_vm || !s_project_script_loaded) {
		return;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	_vlua_getglobal(s_vm, "draw");
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		_vlua_pop(s_vm, 1);
		_vlua_getglobal(s_vm, "_draw");
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	_push_node(s_vm, p_item);
	_vlua_pcall_with_msgh(s_vm, 1, 0, msgh_idx, "draw");
	fn_lua_settop(s_vm, top0);
}

static void _draw_lua_node_instance(CanvasItem* p_item)
{
	if (!p_item || !s_vm) {
		return;
	}
	const uint64_t* hp = s_ptr_to_handle.getptr(p_item);
	if (!hp) {
		return;
	}
	const NodeInstanceEntry* inst = s_node_instances.getptr(*hp);
	if (!inst) {
		return;
	}

	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	fn_lua_rawgeti(s_vm, s_lua_registry_idx, inst->first);
	if (fn_lua_type(s_vm, -1) != VLUA_TTABLE) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	const int self_idx = fn_lua_gettop(s_vm);
	fn_lua_getfield(s_vm, self_idx, "draw");
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		_vlua_pop(s_vm, 1);
		fn_lua_getfield(s_vm, self_idx, "_draw");
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	fn_lua_pushvalue(s_vm, self_idx);
	if (fn_lua_pcallk) {
		if (fn_lua_pcallk(s_vm, 1, 0, msgh_idx, 0, nullptr) != VLUA_OK) {
			String err = _vlua_tostring(s_vm, -1, "Unknown Lua draw error");
			_lua_emit_log("[Lua Error] (node draw): " + err);
		}
	} else {
		if (fn_lua_pcall51(s_vm, 1, 0, msgh_idx) != VLUA_OK) {
			String err = _vlua_tostring(s_vm, -1, "Unknown Lua draw error");
			_lua_emit_log("[Lua Error] (node draw): " + err);
		}
	}
	fn_lua_settop(s_vm, top0);
}

static Ref<StandardMaterial3D> _make_or_update_pbr_mat(MeshInstance3D* p_mi,
	const Color& p_albedo, float p_roughness, float p_metallic,
	const Color& p_emission, float p_emission_energy, bool p_update_pbr_params)
{
	Ref<StandardMaterial3D> mat;
	if (p_mi) {
		mat = p_mi->get_material_override();
	}
	if (mat.is_null() || !mat->is_standard_material_3d()) {
		mat.instantiate();
		mat->set_roughness(0.42f);
		mat->set_metallic(0.08f);
	} else if (p_mi && mat->get_reference_count() > 2) {
		Ref<StandardMaterial3D> unique_mat;
		unique_mat.instantiate();
		unique_mat->set_roughness(mat->get_roughness());
		unique_mat->set_metallic(mat->get_metallic());
		if (mat->get_feature(StandardMaterial3D::FEATURE_EMISSION)) {
			unique_mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
			unique_mat->set_emission(mat->get_emission());
			unique_mat->set_emission_energy_multiplier(mat->get_emission_energy_multiplier());
		}
		mat = unique_mat;
	}
	mat->set_albedo(p_albedo);
	if (p_update_pbr_params) {
		mat->set_roughness(CLAMP(p_roughness, 0.0f, 1.0f));
		mat->set_metallic(CLAMP(p_metallic, 0.0f, 1.0f));
		if (p_emission.r > 0.0f || p_emission.g > 0.0f || p_emission.b > 0.0f) {
			mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
			mat->set_emission(p_emission);
			mat->set_emission_energy_multiplier(p_emission_energy);
		} else {
			mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, false);
		}
	}
	if (p_mi) {
		p_mi->set_material_override(mat);
	}
	return mat;
}

static MeshInstance3D* _find_first_mesh_instance3d(Node* p_node)
{
	if (!p_node) {
		return nullptr;
	}
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(p_node)) {
		return mi;
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		if (MeshInstance3D* found = _find_first_mesh_instance3d(p_node->get_child(i, false))) {
			return found;
		}
	}
	return nullptr;
}

static Node* _default_spawn_parent(LuaStatePtr L, int p_opt_idx)
{
	if (p_opt_idx > 0 && fn_lua_gettop(L) >= p_opt_idx) {
		int tp = fn_lua_type(L, p_opt_idx);
		if (tp == VLUA_TUSERDATA || tp == VLUA_TTABLE) {
			if (Node* explicit_parent = _extract_node(L, p_opt_idx)) {
				return explicit_parent;
			}
		}
	}
	return SceneTree::get_root();
}

static void _attach_spawned_node(Node* p_node, Node* p_parent)
{
	if (!p_node) {
		return;
	}
	uint64_t h = _register_node_handle(p_node);
	if (p_parent && p_parent != p_node) {
		p_parent->add_child(p_node);
	}
	if (s_project_script_loaded) {
		s_project_spawned_handles.push_back(h);
	}
}

// ---------------------------------------------------------------------------
// LuaScripting: Key Name Resolution
// ---------------------------------------------------------------------------

static Key _parse_lua_key(LuaStatePtr L, int p_idx)
{
	if (fn_lua_type(L, p_idx) == VLUA_TNUMBER) {
		return static_cast<Key>((int)_vlua_tonumber(L, p_idx, 0));
	}
	String k = _vlua_tostring(L, p_idx).strip_edges().to_upper();
	if (k.is_empty()) {
		return Key::NONE;
	}
	if (k.length() == 1) {
		char32_t c = k[0];
		if (c >= 'A' && c <= 'Z') {
			return static_cast<Key>((int)Key::A + (int)(c - 'A'));
		}
		if (c >= '0' && c <= '9') {
			return static_cast<Key>((int)Key::KEY_0 + (int)(c - '0'));
		}
	}
	if (k == "SPACE" || k == " ") {
		return Key::SPACE;
	}
	if (k == "UP") {
		return Key::UP;
	}
	if (k == "DOWN") {
		return Key::DOWN;
	}
	if (k == "LEFT") {
		return Key::LEFT;
	}
	if (k == "RIGHT") {
		return Key::RIGHT;
	}
	if (k == "SHIFT") {
		return Key::SHIFT;
	}
	if (k == "CTRL" || k == "CONTROL") {
		return Key::CTRL;
	}
	if (k == "ALT") {
		return Key::ALT;
	}
	if (k == "TAB") {
		return Key::TAB;
	}
	if (k == "ENTER" || k == "RETURN") {
		return Key::ENTER;
	}
	if (k == "ESC" || k == "ESCAPE") {
		return Key::ESCAPE;
	}
	if (k == "BACKSPACE") {
		return Key::BACKSPACE;
	}
	if (k.length() >= 2 && k[0] == 'F') {
		int fn_num = k.substr(1).to_int();
		if (fn_num >= 1 && fn_num <= 12) {
			return static_cast<Key>((int)Key::F1 + (fn_num - 1));
		}
	}
	return Key::NONE;
}

// ---------------------------------------------------------------------------
// LuaScripting: Voltaire.Node Lua Methods
// ---------------------------------------------------------------------------

static int _l_node_tostring(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (!n) {
		_vlua_push_string(L, "<Node:freed>");
		return 1;
	}
	_vlua_push_string(L, vformat("<%s:%s>", _describe_node_type(n), n->get_name()));
	return 1;
}

static int _l_node_is_valid(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	fn_lua_pushboolean(L, n != nullptr ? 1 : 0);
	return 1;
}

static int _l_node_get_name(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	_vlua_push_string(L, n ? n->get_name() : String());
	return 1;
}

static int _l_node_set_name(LuaStatePtr L)
{
	if (Node* n = _extract_node(L, 1)) {
		n->set_name(_vlua_tostring(L, 2, "Node"));
	}
	return 0;
}

static int _l_node_get_type(LuaStatePtr L)
{
	_vlua_push_string(L, _describe_node_type(_extract_node(L, 1)));
	return 1;
}

static int _l_node_get_parent(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	_push_node(L, n ? n->get_parent() : nullptr);
	return 1;
}

static int _l_node_get_child_count(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	fn_lua_pushnumber(L, n ? (double)n->get_child_count(false) : 0.0);
	return 1;
}

static int _l_node_get_child(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	int idx = (int)_vlua_tonumber(L, 2, 1.0) - 1; // 1-based Lua index
	if (!n || idx < 0 || idx >= n->get_child_count(false)) {
		fn_lua_pushnil(L);
		return 1;
	}
	_push_node(L, n->get_child(idx, false));
	return 1;
}

static int _l_node_get_children(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	int cnt = n ? n->get_child_count(false) : 0;
	fn_lua_createtable(L, cnt, 0);
	for (int i = 0; i < cnt; i++) {
		_push_node(L, n->get_child(i, false));
		fn_lua_rawseti(L, -2, (int64_t)(i + 1));
	}
	return 1;
}

static int _l_node_find_child(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String pat = _vlua_tostring(L, 2);
	if (!n || pat.is_empty()) {
		fn_lua_pushnil(L);
		return 1;
	}
	_push_node(L, n->find_child(pat, true, false));
	return 1;
}

static int _l_node_get_node(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String path = _vlua_tostring(L, 2);
	if (!n || path.is_empty()) {
		fn_lua_pushnil(L);
		return 1;
	}
	Node* found = n->get_node_or_null(NodePath(path));
	if (!found && !path.contains_char('/')) {
		found = n->find_child(path, true, false);
	}
	_push_node(L, found);
	return 1;
}

static int _l_node_add_child(LuaStatePtr L)
{
	Node* parent = _extract_node(L, 1);
	Node* child = _extract_node(L, 2);
	if (parent && child && parent != child) {
		if (child->get_parent()) {
			child->reparent(parent);
		} else {
			parent->add_child(child);
		}
	}
	return 0;
}

static int _l_node_add_to_group(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String grp = _vlua_tostring(L, 2);
	if (n && !grp.is_empty()) {
		n->add_to_group(grp);
	}
	return 0;
}

static int _l_node_is_in_group(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String grp = _vlua_tostring(L, 2);
	fn_lua_pushboolean(L, (n && !grp.is_empty() && n->is_in_group(grp)) ? 1 : 0);
	return 1;
}

static int _l_node_attach_script(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String path = _vlua_tostring(L, 2);
	if (!n || path.is_empty()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	Error err = n->set_script_path(path);
	if (err == OK && n->is_inside_tree() && is_lua_node_script(n->get_script_path(), n->get_script_source())) {
		notify_node(n, Node::NOTIFICATION_READY, 0.0);
	}
	fn_lua_pushboolean(L, err == OK ? 1 : 0);
	return 1;
}

static int _l_node_queue_free(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (n && !node_as_window(n)) {
		n->queue_free();
	}
	return 0;
}

static int _l_node_get_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 p = n3->get_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		fn_lua_pushnumber(L, p.z);
		return 3;
	}
	if (Node2D* n2 = node_as_node_2d(n)) {
		Point2 p = n2->get_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		return 2;
	}
	if (Control* ctrl = node_as_control(n)) {
		Point2 p = ctrl->get_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		return 2;
	}
	fn_lua_pushnumber(L, 0.0);
	fn_lua_pushnumber(L, 0.0);
	return 2;
}

static int _l_node_set_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float z = (float)_vlua_tonumber(L, 4, 0.0);
	if (Node3D* n3 = node_as_node_3d(n)) {
		n3->set_position(Vector3(x, y, z));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->set_position(Point2(x, y));
	} else if (Control* ctrl = node_as_control(n)) {
		ctrl->set_position(Point2(x, y));
	}
	return 0;
}

static int _l_node_get_global_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 p = n3->get_global_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		fn_lua_pushnumber(L, p.z);
		return 3;
	}
	if (Node2D* n2 = node_as_node_2d(n)) {
		Point2 p = n2->get_global_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		return 2;
	}
	fn_lua_pushnumber(L, 0.0);
	fn_lua_pushnumber(L, 0.0);
	return 2;
}

static int _l_node_set_global_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float z = (float)_vlua_tonumber(L, 4, 0.0);
	if (Node3D* n3 = node_as_node_3d(n)) {
		n3->set_global_position(Vector3(x, y, z));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->set_global_position(Point2(x, y));
	}
	return 0;
}

static int _l_node_translate(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float dx = (float)_vlua_tonumber(L, 2, 0.0);
	float dy = (float)_vlua_tonumber(L, 3, 0.0);
	float dz = (float)_vlua_tonumber(L, 4, 0.0);
	if (Node3D* n3 = node_as_node_3d(n)) {
		n3->set_position(n3->get_position() + Vector3(dx, dy, dz));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->translate(Vector2(dx, dy));
	}
	return 0;
}

static int _l_node_get_rotation(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 r = n3->get_rotation();
		fn_lua_pushnumber(L, r.x);
		fn_lua_pushnumber(L, r.y);
		fn_lua_pushnumber(L, r.z);
		return 3;
	}
	if (Node2D* n2 = node_as_node_2d(n)) {
		fn_lua_pushnumber(L, n2->get_rotation());
		return 1;
	}
	fn_lua_pushnumber(L, 0.0);
	return 1;
}

static int _l_node_set_rotation(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		float rx = (float)_vlua_tonumber(L, 2, 0.0);
		float ry = (float)_vlua_tonumber(L, 3, 0.0);
		float rz = (float)_vlua_tonumber(L, 4, 0.0);
		n3->set_rotation(Vector3(rx, ry, rz));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->set_rotation((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_get_rotation_degrees(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 r = n3->get_rotation_degrees();
		fn_lua_pushnumber(L, r.x);
		fn_lua_pushnumber(L, r.y);
		fn_lua_pushnumber(L, r.z);
		return 3;
	}
	if (Node2D* n2 = node_as_node_2d(n)) {
		fn_lua_pushnumber(L, n2->get_rotation_degrees());
		return 1;
	}
	fn_lua_pushnumber(L, 0.0);
	return 1;
}

static int _l_node_set_rotation_degrees(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		float rx = (float)_vlua_tonumber(L, 2, 0.0);
		float ry = (float)_vlua_tonumber(L, 3, 0.0);
		float rz = (float)_vlua_tonumber(L, 4, 0.0);
		n3->set_rotation_degrees(Vector3(rx, ry, rz));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->set_rotation_degrees((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_rotate(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float rad = (float)_vlua_tonumber(L, 2, 0.0);
	if (Node2D* n2 = node_as_node_2d(n)) {
		n2->rotate(rad);
	} else if (Node3D* n3 = node_as_node_3d(n)) {
		n3->rotate_y(rad);
	}
	return 0;
}

static int _l_node_rotate_x(LuaStatePtr L)
{
	if (Node3D* n3 = node_as_node_3d(_extract_node(L, 1))) {
		n3->rotate_x((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_rotate_y(LuaStatePtr L)
{
	if (Node3D* n3 = node_as_node_3d(_extract_node(L, 1))) {
		n3->rotate_y((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_rotate_z(LuaStatePtr L)
{
	if (Node3D* n3 = node_as_node_3d(_extract_node(L, 1))) {
		n3->rotate_z((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_look_at(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 target(
			(float)_vlua_tonumber(L, 2, 0.0),
			(float)_vlua_tonumber(L, 3, 0.0),
			(float)_vlua_tonumber(L, 4, 0.0));
		if (!n3->get_global_position().is_equal_approx(target)) {
			n3->look_at(target);
		}
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->look_at(Point2((float)_vlua_tonumber(L, 2, 0.0), (float)_vlua_tonumber(L, 3, 0.0)));
	}
	return 0;
}

static int _l_node_look_at_from(LuaStatePtr L)
{
	if (Node3D* n3 = node_as_node_3d(_extract_node(L, 1))) {
		Vector3 pos(
			(float)_vlua_tonumber(L, 2, 0.0),
			(float)_vlua_tonumber(L, 3, 5.0),
			(float)_vlua_tonumber(L, 4, 8.0));
		Vector3 target(
			(float)_vlua_tonumber(L, 5, 0.0),
			(float)_vlua_tonumber(L, 6, 0.0),
			(float)_vlua_tonumber(L, 7, 0.0));
		if (!pos.is_equal_approx(target)) {
			n3->look_at_from_position(pos, target);
		} else {
			n3->set_position(pos);
		}
	}
	return 0;
}

static int _l_node_get_scale(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 s = n3->get_scale();
		fn_lua_pushnumber(L, s.x);
		fn_lua_pushnumber(L, s.y);
		fn_lua_pushnumber(L, s.z);
		return 3;
	}
	if (Node2D* n2 = node_as_node_2d(n)) {
		Size2 s = n2->get_scale();
		fn_lua_pushnumber(L, s.x);
		fn_lua_pushnumber(L, s.y);
		return 2;
	}
	fn_lua_pushnumber(L, 1.0);
	fn_lua_pushnumber(L, 1.0);
	return 2;
}

static int _l_node_set_scale(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float sx = (float)_vlua_tonumber(L, 2, 1.0);
	if (Node3D* n3 = node_as_node_3d(n)) {
		float sy = (fn_lua_gettop(L) >= 3) ? (float)_vlua_tonumber(L, 3, sx) : sx;
		float sz = (fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, sx) : sx;
		n3->set_scale(Vector3(sx, sy, sz));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		float sy = (fn_lua_gettop(L) >= 3) ? (float)_vlua_tonumber(L, 3, sx) : sx;
		n2->set_scale(Size2(sx, sy));
	}
	return 0;
}

static int _l_node_set_visible(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool vis = fn_lua_toboolean(L, 2) != 0;
	if (CanvasItem* ci = node_as_canvas_item(n)) {
		ci->set_visible(vis);
	} else if (Node3D* n3 = node_as_node_3d(n)) {
		n3->set_visible(vis);
	}
	return 0;
}

static int _l_node_is_visible(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool vis = true;
	if (CanvasItem* ci = node_as_canvas_item(n)) {
		vis = ci->is_visible();
	} else if (Node3D* n3 = node_as_node_3d(n)) {
		vis = n3->is_visible();
	}
	fn_lua_pushboolean(L, vis ? 1 : 0);
	return 1;
}

static int _l_node_set_color(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (!n) {
		return 0;
	}
	Color col(
		(float)_vlua_tonumber(L, 2, 1.0),
		(float)_vlua_tonumber(L, 3, 1.0),
		(float)_vlua_tonumber(L, 4, 1.0),
		(fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 1.0) : 1.0f);
	if (CanvasItem* ci = node_as_canvas_item(n)) {
		ci->set_self_modulate(col);
		ci->queue_redraw();
	} else if (Light3D* lt = node_as_light_3d(n)) {
		lt->set_color(col);
	} else if (MeshInstance3D* mi = _find_first_mesh_instance3d(n)) {
		_make_or_update_pbr_mat(mi, col, 0.42f, 0.08f, Color(), 1.0f, false);
	}
	return 0;
}

static int _l_node_set_material(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	MeshInstance3D* mi = _find_first_mesh_instance3d(n);
	if (!mi) {
		return 0;
	}
	Color albedo(
		(float)_vlua_tonumber(L, 2, 0.8),
		(float)_vlua_tonumber(L, 3, 0.8),
		(float)_vlua_tonumber(L, 4, 0.8),
		1.0f);
	float rough = (fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 0.42) : 0.42f;
	float metal = (fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.08) : 0.08f;
	Color em(
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.0) : 0.0f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.0) : 0.0f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.0) : 0.0f,
		1.0f);
	float em_energy = (fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 1.0) : 1.0f;
	_make_or_update_pbr_mat(mi, albedo, rough, metal, em, em_energy, true);
	return 0;
}

static int _l_node_set_size(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float w = (float)_vlua_tonumber(L, 2, 64.0);
	float h = (float)_vlua_tonumber(L, 3, w);
	if (Control* ctrl = node_as_control(n)) {
		ctrl->set_size(Size2(w, h));
	} else if (CanvasItem* ci = node_as_canvas_item(n)) {
		ci->set_custom_draw_size(Size2(w, h));
		if (!ci->draw_callback && !node_as_sprite_2d(ci)) {
			ci->draw_callback = &_draw_lua_colored_box2d;
		}
		ci->queue_redraw();
	} else if (MeshInstance3D* mi = _find_first_mesh_instance3d(n)) {
		float d = (fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, w) : w;
		Ref<PrimitiveMesh> pm = mi->get_mesh();
		if (pm.is_valid()) {
			pm->set_size(Vector3(w, h, d));
		}
	}
	return 0;
}

static int _l_node_set_z_index(LuaStatePtr L)
{
	if (CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1))) {
		ci->set_z_index((int)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_queue_redraw(LuaStatePtr L)
{
	if (CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1))) {
		ci->queue_redraw();
	}
	return 0;
}

static int _l_node_draw_rect(LuaStatePtr L)
{
	CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1));
	if (!ci) {
		return 0;
	}
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float w = (float)_vlua_tonumber(L, 4, 32.0);
	float h = (float)_vlua_tonumber(L, 5, 32.0);
	Color col(
		(float)_vlua_tonumber(L, 6, 1.0),
		(float)_vlua_tonumber(L, 7, 1.0),
		(float)_vlua_tonumber(L, 8, 1.0),
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
	bool filled = (fn_lua_gettop(L) >= 10) ? (fn_lua_toboolean(L, 10) != 0) : true;
	float line_w = (fn_lua_gettop(L) >= 11) ? (float)_vlua_tonumber(L, 11, -1.0) : -1.0f;
	ci->draw_rect(Rect2(Point2(x, y), Size2(w, h)), col, filled, line_w);
	return 0;
}

static int _l_node_draw_circle(LuaStatePtr L)
{
	CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1));
	if (!ci) {
		return 0;
	}
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float rad = MAX(0.5f, (float)_vlua_tonumber(L, 4, 12.0));
	Color col(
		(float)_vlua_tonumber(L, 5, 1.0),
		(float)_vlua_tonumber(L, 6, 1.0),
		(float)_vlua_tonumber(L, 7, 1.0),
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 1.0) : 1.0f);
	ci->draw_circle(Point2(x, y), rad, col);
	return 0;
}

static int _l_node_draw_line(LuaStatePtr L)
{
	CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1));
	if (!ci) {
		return 0;
	}
	Point2 a((float)_vlua_tonumber(L, 2, 0.0), (float)_vlua_tonumber(L, 3, 0.0));
	Point2 b((float)_vlua_tonumber(L, 4, 0.0), (float)_vlua_tonumber(L, 5, 0.0));
	Color col(
		(float)_vlua_tonumber(L, 6, 1.0),
		(float)_vlua_tonumber(L, 7, 1.0),
		(float)_vlua_tonumber(L, 8, 1.0),
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
	float width = (fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 1.5) : 1.5f;
	ci->draw_line(a, b, col, width);
	return 0;
}

static int _l_node_draw_text(LuaStatePtr L)
{
	CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1));
	if (!ci || !ThemeDB::is_initialized()) {
		return 0;
	}
	Ref<Font> font = ThemeDB::get_fallback_font();
	if (font.is_null()) {
		return 0;
	}
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	String text = _vlua_tostring(L, 4);
	int fsize = MAX(8, (int)_vlua_tonumber(L, 5, 16.0));
	Color col(
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.94) : 0.94f,
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.97) : 0.97f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 1.0) : 1.0f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
	ci->draw_string(font.ptr(), Point2(x, y), text, HORIZONTAL_ALIGNMENT_LEFT, -1.0f, fsize, col);
	return 0;
}

static int _l_node_get_velocity(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		Vector3 v = b3->get_velocity();
		fn_lua_pushnumber(L, v.x);
		fn_lua_pushnumber(L, v.y);
		fn_lua_pushnumber(L, v.z);
		return 3;
	}
	if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		Vector2 v = b2->get_velocity();
		fn_lua_pushnumber(L, v.x);
		fn_lua_pushnumber(L, v.y);
		return 2;
	}
	fn_lua_pushnumber(L, 0.0);
	fn_lua_pushnumber(L, 0.0);
	return 2;
}

static int _l_node_set_velocity(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float vx = (float)_vlua_tonumber(L, 2, 0.0);
	float vy = (float)_vlua_tonumber(L, 3, 0.0);
	float vz = (float)_vlua_tonumber(L, 4, 0.0);
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		b3->set_velocity(Vector3(vx, vy, vz));
	} else if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		b2->set_velocity(Vector2(vx, vy));
	}
	return 0;
}

static int _l_node_move_and_slide(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool collided = false;
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		collided = b3->move_and_slide();
	} else if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		collided = b2->move_and_slide();
	}
	fn_lua_pushboolean(L, collided ? 1 : 0);
	return 1;
}

static int _l_node_is_on_floor(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool on_floor = false;
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		on_floor = b3->is_on_floor();
	} else if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		on_floor = b2->is_on_floor();
	}
	fn_lua_pushboolean(L, on_floor ? 1 : 0);
	return 1;
}

static int _l_node_is_on_wall(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool on_wall = false;
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		on_wall = b3->is_on_wall();
	} else if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		on_wall = b2->is_on_wall();
	}
	fn_lua_pushboolean(L, on_wall ? 1 : 0);
	return 1;
}

static int _l_node_apply_force(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float fx = (float)_vlua_tonumber(L, 2, 0.0);
	float fy = (float)_vlua_tonumber(L, 3, 0.0);
	float fz = (float)_vlua_tonumber(L, 4, 0.0);
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		b3->apply_central_force(Vector3(fx, fy, fz));
	} else if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		b2->apply_central_force(Vector2(fx, fy));
	}
	return 0;
}

// ---------------------------------------------------------------------------
// LuaScripting: Global `print` & `voltaire.*` Module
// ---------------------------------------------------------------------------

static int _l_global_print(LuaStatePtr L)
{
	int nargs = fn_lua_gettop(L);
	String line;
	for (int i = 1; i <= nargs; i++) {
		if (i > 1) {
			line += " ";
		}
		int tp = fn_lua_type(L, i);
		if (tp == VLUA_TNIL) {
			line += "nil";
		} else if (tp == VLUA_TBOOLEAN) {
			line += fn_lua_toboolean(L, i) ? "true" : "false";
		} else if (tp == VLUA_TSTRING || tp == VLUA_TNUMBER) {
			line += _vlua_tostring(L, i);
		} else if (Node* n = _extract_node(L, i)) {
			line += vformat("<%s:%s>", _describe_node_type(n), n->get_name());
		} else {
			_vlua_getglobal(L, "tostring");
			if (fn_lua_type(L, -1) == VLUA_TFUNCTION) {
				fn_lua_pushvalue(L, i);
				if ((fn_lua_pcallk ? fn_lua_pcallk(L, 1, 1, 0, 0, nullptr) : fn_lua_pcall51(L, 1, 1, 0)) == VLUA_OK) {
					line += _vlua_tostring(L, -1, "<value>");
				}
				_vlua_pop(L, 1);
			} else {
				_vlua_pop(L, 1);
				line += "<value>";
			}
		}
	}
	_lua_emit_log("[Lua] " + line);
	return 0;
}

static int _l_voltaire_root(LuaStatePtr L)
{
	_push_node(L, SceneTree::get_root());
	return 1;
}

static int _l_voltaire_get_node(LuaStatePtr L)
{
	Window* root = SceneTree::get_root();
	String path = _vlua_tostring(L, 1);
	if (!root || path.is_empty()) {
		fn_lua_pushnil(L);
		return 1;
	}
	Node* found = root->get_node_or_null(NodePath(path));
	if (!found && !path.contains_char('/')) {
		found = root->find_child(path, true, false);
	}
	_push_node(L, found);
	return 1;
}

static int _l_voltaire_get_nodes_in_group(LuaStatePtr L)
{
	String grp = _vlua_tostring(L, 1);
	Vector<Node*> nodes = grp.is_empty() ? Vector<Node*>() : SceneTree::get_nodes_in_group(grp);
	fn_lua_createtable(L, nodes.size(), 0);
	for (int i = 0; i < nodes.size(); i++) {
		_push_node(L, nodes[i]);
		fn_lua_rawseti(L, -2, (int64_t)(i + 1));
	}
	return 1;
}

static int _l_voltaire_key_down(LuaStatePtr L)
{
	if (!Input::is_initialized() || SceneTree::is_editor_preview()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	Key k = _parse_lua_key(L, 1);
	bool down = (k != Key::NONE) && Input::is_key_pressed(k);
	if (down) {
		s_curr_keys_down.insert((int)k);
	}
	fn_lua_pushboolean(L, down ? 1 : 0);
	return 1;
}

static int _l_voltaire_key_just_pressed(LuaStatePtr L)
{
	if (!Input::is_initialized() || SceneTree::is_editor_preview()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	Key k = _parse_lua_key(L, 1);
	bool down = (k != Key::NONE) && Input::is_key_pressed(k);
	if (down) {
		s_curr_keys_down.insert((int)k);
	}
	bool just = down && !s_prev_keys_down.has((int)k);
	fn_lua_pushboolean(L, just ? 1 : 0);
	return 1;
}

static int _l_voltaire_mouse_pos(LuaStatePtr L)
{
	Point2 mp = Input::is_initialized() ? Input::get_mouse_position() : Point2();
	fn_lua_pushnumber(L, mp.x);
	fn_lua_pushnumber(L, mp.y);
	return 2;
}

static int _l_voltaire_mouse_down(LuaStatePtr L)
{
	if (!Input::is_initialized() || SceneTree::is_editor_preview()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	MouseButton btn = MouseButton::LEFT;
	if (fn_lua_gettop(L) >= 1) {
		if (fn_lua_type(L, 1) == VLUA_TNUMBER) {
			int bi = (int)_vlua_tonumber(L, 1, 1.0);
			if (bi == 2) {
				btn = MouseButton::RIGHT;
			} else if (bi == 3) {
				btn = MouseButton::MIDDLE;
			}
		} else {
			String bs = _vlua_tostring(L, 1).to_lower();
			if (bs == "right") {
				btn = MouseButton::RIGHT;
			} else if (bs == "middle") {
				btn = MouseButton::MIDDLE;
			}
		}
	}
	fn_lua_pushboolean(L, Input::is_mouse_button_pressed(btn) ? 1 : 0);
	return 1;
}

static int _l_voltaire_window_size(LuaStatePtr L)
{
	Size2 sz(1152.0f, 648.0f);
	if (Window* root = SceneTree::get_root()) {
		Size2 vsz = root->get_visible_rect().size;
		if (vsz.x > 0.0f && vsz.y > 0.0f) {
			sz = vsz;
		} else {
			Size2i rsz = root->get_size();
			if (rsz.x > 0 && rsz.y > 0) {
				sz = Size2((float)rsz.x, (float)rsz.y);
			}
		}
	} else if (!SceneTree::is_editor_preview() && DisplayServer::is_initialized()) {
		Size2i dsz = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
		if (dsz.x > 0 && dsz.y > 0) {
			sz = Size2((float)dsz.x, (float)dsz.y);
		}
	}
	fn_lua_pushnumber(L, (double)sz.x);
	fn_lua_pushnumber(L, (double)sz.y);
	return 2;
}

static int _l_voltaire_time(LuaStatePtr L)
{
	fn_lua_pushnumber(L, s_elapsed_time);
	return 1;
}

static int _l_voltaire_is_editor_preview(LuaStatePtr L)
{
	fn_lua_pushboolean(L, SceneTree::is_editor_preview() ? 1 : 0);
	return 1;
}

static int _l_voltaire_set_title(LuaStatePtr L)
{
	if (!SceneTree::is_editor_preview()) {
		if (Window* root = SceneTree::get_root()) {
			root->set_title(_vlua_tostring(L, 1, "Voltaire Prototype"));
		}
	}
	return 0;
}

static int _l_voltaire_set_clear_color(LuaStatePtr L)
{
	Color col(
		(float)_vlua_tonumber(L, 1, 0.08),
		(float)_vlua_tonumber(L, 2, 0.10),
		(float)_vlua_tonumber(L, 3, 0.15),
		(fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, 1.0) : 1.0f);
	Renderer::set_default_clear_color(col);
	return 0;
}

static int _l_voltaire_quit(LuaStatePtr L)
{
	(void)L;
	if (!SceneTree::is_editor_preview()) {
		SceneTree::quit(EXIT_SUCCESS);
	}
	return 0;
}

static int _l_voltaire_setup_environment(LuaStatePtr L)
{
	Window* root = SceneTree::get_root();
	if (!root) {
		fn_lua_pushnil(L);
		return 1;
	}
	Color bg(
		(fn_lua_gettop(L) >= 1) ? (float)_vlua_tonumber(L, 1, 0.07) : 0.07f,
		(fn_lua_gettop(L) >= 2) ? (float)_vlua_tonumber(L, 2, 0.11) : 0.11f,
		(fn_lua_gettop(L) >= 3) ? (float)_vlua_tonumber(L, 3, 0.18) : 0.18f,
		1.0f);
	Color amb(
		(fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, 0.58) : 0.58f,
		(fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 0.68) : 0.68f,
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.84) : 0.84f,
		1.0f);
	float amb_energy = (fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.65) : 0.65f;

	Ref<Environment> env;
	env.instantiate();
	env->set_background(Environment::BG_COLOR);
	env->set_bg_color(bg);
	env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
	env->set_ambient_light_color(amb);
	env->set_ambient_light_energy(amb_energy);

	WorldEnvironment* we = memnew(WorldEnvironment);
	we->set_name("LuaWorldEnvironment");
	we->set_environment(env);
	_attach_spawned_node(we, root);
	_push_node(L, we);
	return 1;
}

static int _l_voltaire_spawn_node2d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Node2D");
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float w = (fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, 0.0) : 0.0f;
	float h = (fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, w) : w;

	Node2D* n = memnew(Node2D);
	n->set_name(name);
	n->set_position(Point2(x, y));
	if (w > 0.0f && h > 0.0f) {
		Color col(
			(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.20) : 0.20f,
			(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.78) : 0.78f,
			(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.96) : 0.96f,
			(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
		n->set_custom_draw_size(Size2(w, h));
		n->set_self_modulate(col);
		n->draw_callback = &_draw_lua_colored_box2d;
	}
	_attach_spawned_node(n, _default_spawn_parent(L, 10));
	if (w > 0.0f && h > 0.0f) {
		n->queue_redraw();
	}
	_push_node(L, n);
	return 1;
}

static int _l_voltaire_spawn_sprite2d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Sprite2D");
	String tex_path = _vlua_tostring(L, 2);
	float x = (float)_vlua_tonumber(L, 3, 0.0);
	float y = (float)_vlua_tonumber(L, 4, 0.0);
	float w = (fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 64.0) : 64.0f;
	float h = (fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, w) : w;

	Ref<ImageTexture> tex;
	if (!tex_path.is_empty()) {
		String resolved = tex_path;
		if (resolved.begins_with("res://") || !FileAccess::exists(resolved)) {
			String gp = ProjectSettings::globalize_path(tex_path);
			if (FileAccess::exists(gp)) {
				resolved = gp;
			}
		}
		if (FileAccess::exists(resolved)) {
			Ref<Image> img;
			img.instantiate();
			if (ImageLoader::load_image(resolved, img) == OK && img.is_valid() && !img->is_empty()) {
				tex = ImageTexture::create_from_image(img);
			}
		}
	}

	if (tex.is_valid()) {
		Sprite2D* sp = memnew(Sprite2D);
		sp->set_name(name);
		sp->set_texture(tex);
		sp->set_position(Point2(x, y));
		if (w > 0.0f && h > 0.0f && tex->get_width() > 0 && tex->get_height() > 0) {
			sp->set_scale(Size2(w / (float)tex->get_width(), h / (float)tex->get_height()));
		}
		_attach_spawned_node(sp, _default_spawn_parent(L, 7));
		_push_node(L, sp);
		return 1;
	}

	Node2D* fallback = memnew(Node2D);
	fallback->set_name(name);
	fallback->set_position(Point2(x, y));
	fallback->set_custom_draw_size(Size2(MAX(8.0f, w), MAX(8.0f, h)));
	fallback->set_self_modulate(Color(0.20f, 0.78f, 0.96f, 1.0f));
	fallback->draw_callback = &_draw_lua_colored_box2d;
	_attach_spawned_node(fallback, _default_spawn_parent(L, 7));
	fallback->queue_redraw();
	_push_node(L, fallback);
	return 1;
}

static int _l_voltaire_spawn_body2d(LuaStatePtr L)
{
	String mode_s = _vlua_tostring(L, 1, "static").to_lower();
	String name = _vlua_tostring(L, 2, "Body2D");
	float x = (float)_vlua_tonumber(L, 3, 0.0);
	float y = (float)_vlua_tonumber(L, 4, 0.0);
	float w = MAX(4.0f, (float)_vlua_tonumber(L, 5, 64.0));
	float h = MAX(4.0f, (float)_vlua_tonumber(L, 6, 64.0));
	Color col(
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.25) : 0.25f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.82) : 0.82f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.56) : 0.56f,
		1.0f);

	PhysicsBody2D::BodyMode bm = PhysicsBody2D::MODE_STATIC;
	if (mode_s == "character" || mode_s == "player") {
		bm = PhysicsBody2D::MODE_CHARACTER;
	} else if (mode_s == "rigid" || mode_s == "dynamic") {
		bm = PhysicsBody2D::MODE_RIGID;
	} else if (mode_s == "animatable" || mode_s == "kinematic") {
		bm = PhysicsBody2D::MODE_ANIMATABLE;
	}

	PhysicsBody2D* b = memnew(PhysicsBody2D(bm));
	b->set_name(name);
	b->set_position(Point2(x, y));

	CollisionShape2D* cs = memnew(CollisionShape2D);
	Ref<Shape2D> sh = memnew(Shape2D(Shape2D::SHAPE_RECTANGLE));
	sh->set_size(Size2(w, h));
	cs->set_shape(sh);
	b->add_child(cs);

	b->set_custom_draw_size(Size2(w, h));
	b->set_self_modulate(col);
	b->draw_callback = &_draw_lua_colored_box2d;
	_attach_spawned_node(b, _default_spawn_parent(L, 10));
	b->queue_redraw();
	_push_node(L, b);
	return 1;
}

static int _l_voltaire_spawn_node3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Node3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 0.0),
		(float)_vlua_tonumber(L, 4, 0.0));
	Node3D* n = memnew(Node3D);
	n->set_name(name);
	n->set_position(pos);
	_attach_spawned_node(n, _default_spawn_parent(L, 5));
	_push_node(L, n);
	return 1;
}

static PhysicsBody3D::BodyMode _parse_body3d_mode(const String& p_mode, bool& r_is_body)
{
	String m = p_mode.strip_edges().to_lower();
	r_is_body = true;
	if (m == "static") {
		return PhysicsBody3D::MODE_STATIC;
	}
	if (m == "character" || m == "player") {
		return PhysicsBody3D::MODE_CHARACTER;
	}
	if (m == "rigid" || m == "dynamic") {
		return PhysicsBody3D::MODE_RIGID;
	}
	if (m == "animatable" || m == "kinematic") {
		return PhysicsBody3D::MODE_ANIMATABLE;
	}
	r_is_body = false;
	return PhysicsBody3D::MODE_STATIC;
}

static int _l_voltaire_spawn_box3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Box3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 0.0),
		(float)_vlua_tonumber(L, 4, 0.0));
	float sx = (fn_lua_gettop(L) >= 5) ? MAX(0.02f, (float)_vlua_tonumber(L, 5, 1.0)) : 1.0f;
	float sy = (fn_lua_gettop(L) >= 6) ? MAX(0.02f, (float)_vlua_tonumber(L, 6, sx)) : sx;
	float sz = (fn_lua_gettop(L) >= 7) ? MAX(0.02f, (float)_vlua_tonumber(L, 7, sx)) : sx;
	Color col(
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.22) : 0.22f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.78) : 0.78f,
		(fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 0.96) : 0.96f,
		1.0f);

	bool is_body = false;
	PhysicsBody3D::BodyMode bm = PhysicsBody3D::MODE_STATIC;
	if (fn_lua_gettop(L) >= 11 && fn_lua_type(L, 11) == VLUA_TSTRING) {
		bm = _parse_body3d_mode(_vlua_tostring(L, 11), is_body);
	}

	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> box = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
	box->set_size(Vector3(sx, sy, sz));
	mi->set_mesh(box);
	_make_or_update_pbr_mat(mi, col, 0.42f, 0.08f, Color(), 1.0f, true);

	if (is_body) {
		PhysicsBody3D* body = memnew(PhysicsBody3D(bm));
		body->set_name(name);
		body->set_position(pos);

		CollisionShape3D* cs = memnew(CollisionShape3D);
		Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_BOX));
		sh->set_size(Vector3(sx, sy, sz));
		cs->set_shape(sh);
		body->add_child(cs);

		mi->set_name("Mesh");
		body->add_child(mi);
		_attach_spawned_node(body, _default_spawn_parent(L, 12));
		_push_node(L, body);
		return 1;
	}

	mi->set_name(name);
	mi->set_position(pos);
	_attach_spawned_node(mi, _default_spawn_parent(L, 12));
	_push_node(L, mi);
	return 1;
}

static int _l_voltaire_spawn_sphere3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Sphere3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 0.0),
		(float)_vlua_tonumber(L, 4, 0.0));
	float rad = (fn_lua_gettop(L) >= 5) ? MAX(0.02f, (float)_vlua_tonumber(L, 5, 0.5)) : 0.5f;
	Color col(
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.96) : 0.96f,
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.72) : 0.72f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.24) : 0.24f,
		1.0f);

	bool is_body = false;
	PhysicsBody3D::BodyMode bm = PhysicsBody3D::MODE_STATIC;
	if (fn_lua_gettop(L) >= 9 && fn_lua_type(L, 9) == VLUA_TSTRING) {
		bm = _parse_body3d_mode(_vlua_tostring(L, 9), is_body);
	}

	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> sph = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
	sph->set_radius(rad);
	sph->set_height(rad * 2.0f);
	mi->set_mesh(sph);
	_make_or_update_pbr_mat(mi, col, 0.30f, 0.15f, Color(), 1.0f, true);

	if (is_body) {
		PhysicsBody3D* body = memnew(PhysicsBody3D(bm));
		body->set_name(name);
		body->set_position(pos);

		CollisionShape3D* cs = memnew(CollisionShape3D);
		Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_SPHERE));
		sh->set_radius(rad);
		cs->set_shape(sh);
		body->add_child(cs);

		mi->set_name("Mesh");
		body->add_child(mi);
		_attach_spawned_node(body, _default_spawn_parent(L, 10));
		_push_node(L, body);
		return 1;
	}

	mi->set_name(name);
	mi->set_position(pos);
	_attach_spawned_node(mi, _default_spawn_parent(L, 10));
	_push_node(L, mi);
	return 1;
}

static int _l_voltaire_spawn_light3d(LuaStatePtr L)
{
	String kind_s = _vlua_tostring(L, 1, "directional").to_lower();
	String name = _vlua_tostring(L, 2, "Light3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 3, 8.0),
		(float)_vlua_tonumber(L, 4, 14.0),
		(float)_vlua_tonumber(L, 5, 10.0));
	float energy = (fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 1.35) : 1.35f;
	Color col(
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 1.0) : 1.0f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.97) : 0.97f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.92) : 0.92f,
		1.0f);
	float range = (fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 14.0) : 14.0f;

	RSE::LightType lt_type = RSE::LIGHT_DIRECTIONAL;
	if (kind_s == "omni" || kind_s == "point") {
		lt_type = RSE::LIGHT_OMNI;
	} else if (kind_s == "spot") {
		lt_type = RSE::LIGHT_SPOT;
	}

	Light3D* lt = memnew(Light3D(lt_type));
	lt->set_name(name);
	lt->set_color(col);
	lt->set_param(Light3D::PARAM_ENERGY, energy);
	if (lt_type == RSE::LIGHT_DIRECTIONAL) {
		lt->set_shadow(true);
		_attach_spawned_node(lt, _default_spawn_parent(L, 11));
		if (!pos.is_zero_approx()) {
			lt->look_at_from_position(pos, Vector3(0.0f, 0.0f, 0.0f));
		}
	} else {
		lt->set_param(Light3D::PARAM_RANGE, MAX(0.5f, range));
		lt->set_position(pos);
		_attach_spawned_node(lt, _default_spawn_parent(L, 11));
	}
	_push_node(L, lt);
	return 1;
}

static int _l_voltaire_spawn_camera3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Camera3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 6.0),
		(float)_vlua_tonumber(L, 4, 10.0));
	Vector3 target(
		(fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 0.0) : 0.0f,
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 1.0) : 1.0f,
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.0) : 0.0f);
	float fov = (fn_lua_gettop(L) >= 8) ? CLAMP((float)_vlua_tonumber(L, 8, 66.0), 25.0f, 120.0f) : 66.0f;

	Camera3D* cam = memnew(Camera3D);
	cam->set_name(name);
	cam->set_perspective(fov, 0.1f, 350.0f);
	_attach_spawned_node(cam, _default_spawn_parent(L, 9));
	if (!pos.is_equal_approx(target)) {
		cam->look_at_from_position(pos, target);
	} else {
		cam->set_position(pos);
	}
	if (!SceneTree::is_editor_preview()) {
		cam->make_current();
	}
	_push_node(L, cam);
	return 1;
}

// ---------------------------------------------------------------------------
// LuaScripting: VM Initialization & Package Path Setup
// ---------------------------------------------------------------------------

static void _register_method_entry(LuaStatePtr L, const char* p_name, LuaCFunction p_fn)
{
	_vlua_push_cfunc(L, p_fn);
	fn_lua_setfield(L, -2, p_name);
}

// Per-node `self` instance table __index fallback:
// 1. Check Voltaire.Node method table so `self:translate(...)`, `self:set_color(...)` work directly!
// 2. Fallback to global `_G` so `print(...)`, `voltaire.*`, `math.*` work inside node scripts!
static int _l_node_self_index(LuaStatePtr L)
{
	// arg 1 = self table, arg 2 = key
	fn_lua_getfield(L, s_lua_registry_idx, "Voltaire.NodeMethods");
	if (fn_lua_type(L, -1) == VLUA_TTABLE) {
		size_t klen = 0;
		const char* kstr = fn_lua_tolstring(L, 2, &klen);
		if (kstr) {
			fn_lua_getfield(L, -1, kstr);
			if (fn_lua_type(L, -1) != VLUA_TNIL) {
				return 1;
			}
			_vlua_pop(L, 1);
		}
	}
	_vlua_pop(L, 1);

	size_t klen = 0;
	const char* kstr = fn_lua_tolstring(L, 2, &klen);
	if (kstr) {
		_vlua_getglobal(L, kstr);
		return 1;
	}
	fn_lua_pushnil(L);
	return 1;
}

static void _configure_lua_package_path(LuaStatePtr L, const String& p_project_dir)
{
	if (!L || p_project_dir.is_empty()) {
		return;
	}
	_vlua_getglobal(L, "package");
	if (fn_lua_type(L, -1) == VLUA_TTABLE) {
		fn_lua_getfield(L, -1, "path");
		String cur_path = _vlua_tostring(L, -1);
		_vlua_pop(L, 1);

		String proj = p_project_dir.replace("\\", "/");
		String prefix = proj + "/?.lua;" + proj + "/?/init.lua;" + proj + "/scripts/?.lua;";
		if (!cur_path.begins_with(prefix)) {
			_vlua_push_string(L, prefix + cur_path);
			fn_lua_setfield(L, -2, "path");
		}
	}
	_vlua_pop(L, 1);
}

static bool _ensure_vm(const String& p_project_dir)
{
	if (s_vm) {
		if (!p_project_dir.is_empty()) {
			_configure_lua_package_path(s_vm, p_project_dir);
		}
		return true;
	}
	if (!_ensure_lua_library_loaded()) {
		return false;
	}

	s_vm = fn_luaL_newstate();
	if (!s_vm) {
		_lua_emit_log("[Lua Error] Failed to allocate lua_State.");
		return false;
	}
	fn_luaL_openlibs(s_vm);

	// 1. Register Node method dictionary in registry ("Voltaire.NodeMethods")
	fn_lua_createtable(s_vm, 0, 44);
	_register_method_entry(s_vm, "is_valid", &_l_node_is_valid);
	_register_method_entry(s_vm, "get_name", &_l_node_get_name);
	_register_method_entry(s_vm, "set_name", &_l_node_set_name);
	_register_method_entry(s_vm, "get_type", &_l_node_get_type);
	_register_method_entry(s_vm, "get_parent", &_l_node_get_parent);
	_register_method_entry(s_vm, "get_child_count", &_l_node_get_child_count);
	_register_method_entry(s_vm, "get_child", &_l_node_get_child);
	_register_method_entry(s_vm, "get_children", &_l_node_get_children);
	_register_method_entry(s_vm, "find_child", &_l_node_find_child);
	_register_method_entry(s_vm, "get_node", &_l_node_get_node);
	_register_method_entry(s_vm, "add_child", &_l_node_add_child);
	_register_method_entry(s_vm, "add_to_group", &_l_node_add_to_group);
	_register_method_entry(s_vm, "is_in_group", &_l_node_is_in_group);
	_register_method_entry(s_vm, "attach_script", &_l_node_attach_script);
	_register_method_entry(s_vm, "queue_free", &_l_node_queue_free);
	_register_method_entry(s_vm, "free", &_l_node_queue_free);
	_register_method_entry(s_vm, "get_position", &_l_node_get_position);
	_register_method_entry(s_vm, "set_position", &_l_node_set_position);
	_register_method_entry(s_vm, "get_global_position", &_l_node_get_global_position);
	_register_method_entry(s_vm, "set_global_position", &_l_node_set_global_position);
	_register_method_entry(s_vm, "translate", &_l_node_translate);
	_register_method_entry(s_vm, "get_rotation", &_l_node_get_rotation);
	_register_method_entry(s_vm, "set_rotation", &_l_node_set_rotation);
	_register_method_entry(s_vm, "get_rotation_degrees", &_l_node_get_rotation_degrees);
	_register_method_entry(s_vm, "set_rotation_degrees", &_l_node_set_rotation_degrees);
	_register_method_entry(s_vm, "rotate", &_l_node_rotate);
	_register_method_entry(s_vm, "rotate_x", &_l_node_rotate_x);
	_register_method_entry(s_vm, "rotate_y", &_l_node_rotate_y);
	_register_method_entry(s_vm, "rotate_z", &_l_node_rotate_z);
	_register_method_entry(s_vm, "look_at", &_l_node_look_at);
	_register_method_entry(s_vm, "look_at_from", &_l_node_look_at_from);
	_register_method_entry(s_vm, "get_scale", &_l_node_get_scale);
	_register_method_entry(s_vm, "set_scale", &_l_node_set_scale);
	_register_method_entry(s_vm, "set_visible", &_l_node_set_visible);
	_register_method_entry(s_vm, "is_visible", &_l_node_is_visible);
	_register_method_entry(s_vm, "set_color", &_l_node_set_color);
	_register_method_entry(s_vm, "set_material", &_l_node_set_material);
	_register_method_entry(s_vm, "set_size", &_l_node_set_size);
	_register_method_entry(s_vm, "set_z_index", &_l_node_set_z_index);
	_register_method_entry(s_vm, "queue_redraw", &_l_node_queue_redraw);
	_register_method_entry(s_vm, "draw_rect", &_l_node_draw_rect);
	_register_method_entry(s_vm, "draw_circle", &_l_node_draw_circle);
	_register_method_entry(s_vm, "draw_line", &_l_node_draw_line);
	_register_method_entry(s_vm, "draw_text", &_l_node_draw_text);
	_register_method_entry(s_vm, "get_velocity", &_l_node_get_velocity);
	_register_method_entry(s_vm, "set_velocity", &_l_node_set_velocity);
	_register_method_entry(s_vm, "move_and_slide", &_l_node_move_and_slide);
	_register_method_entry(s_vm, "is_on_floor", &_l_node_is_on_floor);
	_register_method_entry(s_vm, "is_on_wall", &_l_node_is_on_wall);
	_register_method_entry(s_vm, "apply_force", &_l_node_apply_force);

	// Build "Voltaire.Node" userdata metatable with __index = NodeMethods and __tostring
	fn_luaL_newmetatable(s_vm, k_node_metatable);
	_vlua_push_cfunc(s_vm, &_l_node_tostring);
	fn_lua_setfield(s_vm, -2, "__tostring");
	fn_lua_pushvalue(s_vm, -2); // duplicate NodeMethods table
	fn_lua_setfield(s_vm, -2, "__index");
	_vlua_pop(s_vm, 1); // pop metatable

	// Store NodeMethods in registry for per-node `self` metatable lookup
	fn_lua_setfield(s_vm, s_lua_registry_idx, "Voltaire.NodeMethods");

	// Build "Voltaire.NodeSelf" metatable for per-node script instance tables
	fn_luaL_newmetatable(s_vm, "Voltaire.NodeSelf");
	_vlua_push_cfunc(s_vm, &_l_node_self_index);
	fn_lua_setfield(s_vm, -2, "__index");
	_vlua_pop(s_vm, 1);

	// 2. Override global `print` so logs appear directly in Voltaire's Editor OUTPUT console
	_vlua_push_cfunc(s_vm, &_l_global_print);
	_vlua_setglobal(s_vm, "print");

	// 3. Register global `voltaire` API table (and short alias `vltr`)
	fn_lua_createtable(s_vm, 0, 24);
	_register_method_entry(s_vm, "root", &_l_voltaire_root);
	_register_method_entry(s_vm, "get_node", &_l_voltaire_get_node);
	_register_method_entry(s_vm, "get_nodes_in_group", &_l_voltaire_get_nodes_in_group);
	_register_method_entry(s_vm, "key_down", &_l_voltaire_key_down);
	_register_method_entry(s_vm, "is_key_pressed", &_l_voltaire_key_down);
	_register_method_entry(s_vm, "key_just_pressed", &_l_voltaire_key_just_pressed);
	_register_method_entry(s_vm, "mouse_pos", &_l_voltaire_mouse_pos);
	_register_method_entry(s_vm, "mouse_down", &_l_voltaire_mouse_down);
	_register_method_entry(s_vm, "window_size", &_l_voltaire_window_size);
	_register_method_entry(s_vm, "time", &_l_voltaire_time);
	_register_method_entry(s_vm, "is_editor_preview", &_l_voltaire_is_editor_preview);
	_register_method_entry(s_vm, "set_title", &_l_voltaire_set_title);
	_register_method_entry(s_vm, "set_clear_color", &_l_voltaire_set_clear_color);
	_register_method_entry(s_vm, "quit", &_l_voltaire_quit);
	_register_method_entry(s_vm, "setup_environment", &_l_voltaire_setup_environment);
	_register_method_entry(s_vm, "spawn_node2d", &_l_voltaire_spawn_node2d);
	_register_method_entry(s_vm, "spawn_sprite2d", &_l_voltaire_spawn_sprite2d);
	_register_method_entry(s_vm, "spawn_body2d", &_l_voltaire_spawn_body2d);
	_register_method_entry(s_vm, "spawn_node3d", &_l_voltaire_spawn_node3d);
	_register_method_entry(s_vm, "spawn_box3d", &_l_voltaire_spawn_box3d);
	_register_method_entry(s_vm, "spawn_sphere3d", &_l_voltaire_spawn_sphere3d);
	_register_method_entry(s_vm, "spawn_light3d", &_l_voltaire_spawn_light3d);
	_register_method_entry(s_vm, "spawn_camera3d", &_l_voltaire_spawn_camera3d);

	fn_lua_pushvalue(s_vm, -1);
	_vlua_setglobal(s_vm, "vltr");
	_vlua_setglobal(s_vm, "voltaire");

	if (!p_project_dir.is_empty()) {
		_configure_lua_package_path(s_vm, p_project_dir);
	}
	return true;
}

static void _ensure_project_overlay_node(Window* p_root)
{
	if (!p_root || !s_vm) {
		return;
	}
	_vlua_getglobal(s_vm, "draw");
	bool has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
	_vlua_pop(s_vm, 1);
	if (!has_draw) {
		_vlua_getglobal(s_vm, "_draw");
		has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
		_vlua_pop(s_vm, 1);
	}
	if (!has_draw) {
		return;
	}

	Node2D* overlay = node_as_node_2d(_resolve_node_handle(s_overlay_node_handle));
	if (!overlay) {
		overlay = memnew(Node2D);
		overlay->set_name("LuaOverlay2D");
		overlay->set_z_index(25);
		overlay->draw_callback = &_draw_lua_project_overlay;
		s_overlay_node_handle = _register_node_handle(overlay);
		p_root->add_child(overlay);
	}
	overlay->queue_redraw();
}

static bool _call_optional_global_1arg_node(const char* p_fn1, const char* p_fn2, const char* p_fn3, Node* p_arg)
{
	if (!s_vm) {
		return false;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	const char* names[3] = { p_fn1, p_fn2, p_fn3 };
	const char* picked = nullptr;
	for (int i = 0; i < 3; i++) {
		if (!names[i]) {
			continue;
		}
		_vlua_getglobal(s_vm, names[i]);
		if (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION) {
			picked = names[i];
			break;
		}
		_vlua_pop(s_vm, 1);
	}
	if (!picked) {
		fn_lua_settop(s_vm, top0);
		return false;
	}
	_push_node(s_vm, p_arg);
	bool ok = _vlua_pcall_with_msgh(s_vm, 1, 0, msgh_idx, picked);
	fn_lua_settop(s_vm, top0);
	return ok;
}

static void _call_optional_global_dt(const char* p_fn1, const char* p_fn2, double p_delta)
{
	if (!s_vm || !s_project_script_loaded) {
		return;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	const char* picked = p_fn1;
	_vlua_getglobal(s_vm, p_fn1);
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		_vlua_pop(s_vm, 1);
		_vlua_getglobal(s_vm, p_fn2);
		picked = p_fn2;
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	fn_lua_pushnumber(s_vm, p_delta);
	_vlua_pcall_with_msgh(s_vm, 1, 0, msgh_idx, picked);
	fn_lua_settop(s_vm, top0);
}

// ---------------------------------------------------------------------------
// LuaScripting: Public LuaScripting Lifecycle API
// ---------------------------------------------------------------------------

bool is_available()
{
	return _ensure_lua_library_loaded();
}

String get_loaded_library_name()
{
	_ensure_lua_library_loaded();
	return s_lua_lib_name;
}

bool project_has_entry_script(const String& p_project_dir, String* r_script_path)
{
	if (p_project_dir.is_empty()) {
		return false;
	}
	// Check if project.vltr specifies a .lua main scene/script
	if (ProjectSettings::is_project_loaded()) {
		String cfg = String::utf8(ProjectSettings::get_project().config.main_scene).strip_edges();
		if (cfg.to_lower().ends_with(".lua")) {
			String rel = cfg.begins_with("res://") ? cfg.substr(6) : cfg;
			String full = p_project_dir.path_join(rel);
			if (FileAccess::exists(full)) {
				if (r_script_path) {
					*r_script_path = full;
				}
				return true;
			}
		}
	}

	static const char* const k_candidates[] = {
		"game.lua", "main.lua", "scripts/game.lua", "scripts/main.lua"
	};
	for (size_t i = 0; i < sizeof(k_candidates) / sizeof(k_candidates[0]); i++) {
		String full = p_project_dir.path_join(k_candidates[i]);
		if (FileAccess::exists(full)) {
			if (r_script_path) {
				*r_script_path = full;
			}
			return true;
		}
	}
	return false;
}

static void _clear_previous_project_spawns()
{
	for (uint32_t i = 0; i < s_project_spawned_handles.size(); i++) {
		Node* n = _resolve_node_handle(s_project_spawned_handles[i]);
		if (n && !node_as_window(n)) {
			if (n->get_parent()) {
				n->get_parent()->remove_child(n);
			}
			memdelete(n);
		}
	}
	s_project_spawned_handles.clear();

	if (Node* ov = _resolve_node_handle(s_overlay_node_handle)) {
		if (ov->get_parent()) {
			ov->get_parent()->remove_child(ov);
		}
		memdelete(ov);
	}
	s_overlay_node_handle = 0;
}

static bool _load_and_run_chunk(const String& p_path, const String& p_source)
{
	if (!s_vm) {
		return false;
	}
	CharString src_utf8 = p_source.utf8();
	String chunk_label = "@" + p_path.get_file();
	CharString label_utf8 = chunk_label.utf8();

	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	if (_vlua_loadbuffer(s_vm, src_utf8.get_data(), (size_t)src_utf8.length(), label_utf8.get_data()) != VLUA_OK) {
		String err = _vlua_tostring(s_vm, -1, "Syntax error");
		fn_lua_settop(s_vm, top0);
		_lua_emit_log("[Lua Syntax Error] (" + p_path.get_file() + "): " + err);
		return false;
	}
	bool ok = _vlua_pcall_with_msgh(s_vm, 0, 0, msgh_idx, p_path.get_file().utf8().get_data());
	fn_lua_settop(s_vm, top0);
	return ok;
}

bool start_project(const String& p_project_dir, Window* p_root, bool p_is_preview)
{
	(void)p_is_preview;
	String entry_path;
	if (!p_root || !project_has_entry_script(p_project_dir, &entry_path)) {
		return false;
	}
	Error err = OK;
	String src = FileAccess::get_file_as_string(entry_path, &err);
	if (err != OK) {
		_lua_emit_log("[Lua Error] Could not read " + entry_path);
		return false;
	}

	// Start with a clean project script state while keeping any already-attached per-node scripts intact
	_clear_previous_project_spawns();
	s_project_script_loaded = false;
	s_active_project_dir = p_project_dir;
	s_active_entry_script = entry_path;
	s_elapsed_time = 0.0;

	if (!_ensure_vm(p_project_dir)) {
		return false;
	}

	// Clear previous global callbacks before evaluating entry script
	static const char* const k_lifecycle_fns[] = {
		"init", "ready", "_ready", "process", "_process",
		"physics_process", "_physics_process", "draw", "_draw", "on_reload"
	};
	for (size_t i = 0; i < sizeof(k_lifecycle_fns) / sizeof(k_lifecycle_fns[0]); i++) {
		fn_lua_pushnil(s_vm);
		_vlua_setglobal(s_vm, k_lifecycle_fns[i]);
	}

	s_project_script_loaded = true;
	if (!_load_and_run_chunk(entry_path, src)) {
		s_project_script_loaded = false;
		return false;
	}

	_call_optional_global_1arg_node("init", "ready", "_ready", p_root);
	_ensure_project_overlay_node(p_root);
	return true;
}

static bool _compile_node_instance_methods(uint64_t p_handle, const String& p_label, const String& p_source);
static void _call_node_instance_method(uint64_t p_handle, const char* p_fn1, const char* p_fn2, bool p_has_dt, double p_dt);

bool reload_project(const String& p_project_dir, Window* p_root, bool p_is_preview)
{
	bool reloaded_any = false;

	// 1. Hot-reload any active per-node .lua scripts from disk in-place (preserving `self` fields!)
	LocalVector<uint64_t> active_handles;
	for (const KeyValue<uint64_t, NodeInstanceEntry>& E : s_node_instances) {
		active_handles.push_back(E.key);
	}
	for (uint32_t i = 0; i < active_handles.size(); i++) {
		uint64_t h = active_handles[i];
		Node* n = _resolve_node_handle(h);
		NodeInstanceEntry* entry = s_node_instances.getptr(h);
		if (!n || !entry || entry->second.second.is_empty()) {
			continue;
		}
		String spath = entry->second.second;
		Error err = OK;
		String src = FileAccess::get_file_as_string(spath, &err);
		if (err != OK) {
			src = FileAccess::get_file_as_string(ProjectSettings::globalize_path(spath), &err);
		}
		if (err == OK && !src.is_empty()) {
			n->set_script_source(src);
			if (_compile_node_instance_methods(h, spath, src)) {
				_call_node_instance_method(h, "on_reload", nullptr, false, 0.0);
				reloaded_any = true;
			}
		}
	}

	// 2. Hot-reload project entry script (game.lua / main.lua)
	String entry_path;
	if (p_root && project_has_entry_script(p_project_dir, &entry_path)) {
		if (!s_vm || !s_project_script_loaded || p_is_preview) {
			return start_project(p_project_dir, p_root, p_is_preview) || reloaded_any;
		}
		Error err = OK;
		String src = FileAccess::get_file_as_string(entry_path, &err);
		if (err != OK) {
			return reloaded_any;
		}

		// Re-run chunk in active VM; if script defines `on_reload(root)`, keep live scene & state;
		// otherwise rebuild spawned nodes cleanly via `init(root)`!
		if (!_load_and_run_chunk(entry_path, src)) {
			return reloaded_any;
		}
		_vlua_getglobal(s_vm, "on_reload");
		bool has_on_reload = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
		_vlua_pop(s_vm, 1);

		if (has_on_reload) {
			_call_optional_global_1arg_node("on_reload", nullptr, nullptr, p_root);
			_ensure_project_overlay_node(p_root);
		} else {
			_clear_previous_project_spawns();
			_call_optional_global_1arg_node("init", "ready", "_ready", p_root);
			_ensure_project_overlay_node(p_root);
		}
		reloaded_any = true;
	}

	return reloaded_any;
}

void process_tick(double p_delta)
{
	if (!s_vm) {
		return;
	}
	s_elapsed_time += p_delta;
	if (s_project_script_loaded) {
		_call_optional_global_dt("process", "_process", p_delta);
		if (Node2D* ov = node_as_node_2d(_resolve_node_handle(s_overlay_node_handle))) {
			ov->queue_redraw();
		}
	}
	s_prev_keys_down = s_curr_keys_down;
	s_curr_keys_down.clear();
}

void physics_tick(double p_delta)
{
	if (!s_vm || !s_project_script_loaded) {
		return;
	}
	_call_optional_global_dt("physics_process", "_physics_process", p_delta);
}

void stop_all()
{
	s_project_script_loaded = false;
	s_active_project_dir = String();
	s_active_entry_script = String();
	s_elapsed_time = 0.0;
	s_project_spawned_handles.clear();
	s_overlay_node_handle = 0;
	s_node_instances.clear();
	s_ptr_to_handle.clear();
	s_handle_to_ptr.clear();
	s_prev_keys_down.clear();
	s_curr_keys_down.clear();

	if (s_vm) {
		fn_lua_close(s_vm);
		s_vm = nullptr;
	}
}

// ---------------------------------------------------------------------------
// LuaScripting: Per-Node `.lua` Script Support
// ---------------------------------------------------------------------------

bool is_lua_node_script(const String& p_script_path, const String& p_script_source)
{
	if (p_script_path.to_lower().ends_with(".lua")) {
		return true;
	}
	String trimmed = p_script_source.strip_edges();
	if (trimmed.begins_with("--")) {
		return true;
	}
	if (trimmed.contains("function ") && trimmed.contains("end")) {
		return true;
	}
	return false;
}

static bool _compile_node_instance_methods(uint64_t p_handle, const String& p_label, const String& p_source)
{
	if (!s_vm) {
		return false;
	}
	Node* node = _resolve_node_handle(p_handle);
	NodeInstanceEntry* entry = s_node_instances.getptr(p_handle);
	if (!node || !entry) {
		return false;
	}

	// Wrap the node script inside `return function(_ENV) ... end` (Lua 5.2+) or `setfenv` compatible
	// loader? Even simpler and 100% unified across Lua 5.1/LuaJIT AND Lua 5.2/5.3/5.4:
	// Support BOTH styles in node scripts:
	//   Style A: `local M = {} function M:ready() ... end return M`
	//   Style B: `function ready(self) ... end function process(self, dt) ... end`
	// By snapshotting the 6 lifecycle names around chunk execution, copying any newly defined
	// lifecycle functions or returned module table methods onto the node's isolated `self` table!
	const int top0 = fn_lua_gettop(s_vm);
	static const char* const k_node_fns[] = {
		"ready", "_ready", "process", "_process",
		"physics_process", "_physics_process", "draw", "_draw", "on_reload"
	};
	constexpr int k_fn_count = (int)(sizeof(k_node_fns) / sizeof(k_node_fns[0]));
	int saved_refs[k_fn_count];
	for (int i = 0; i < k_fn_count; i++) {
		_vlua_getglobal(s_vm, k_node_fns[i]);
		saved_refs[i] = fn_luaL_ref(s_vm, s_lua_registry_idx);
		fn_lua_pushnil(s_vm);
		_vlua_setglobal(s_vm, k_node_fns[i]);
	}

	CharString src_utf8 = p_source.utf8();
	String chunk_name = "@" + (p_label.is_empty() ? node->get_name() : p_label.get_file());
	CharString name_utf8 = chunk_name.utf8();

	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	bool ok = true;
	if (_vlua_loadbuffer(s_vm, src_utf8.get_data(), (size_t)src_utf8.length(), name_utf8.get_data()) != VLUA_OK) {
		String err = _vlua_tostring(s_vm, -1, "Syntax error");
		_lua_emit_log("[Lua Syntax Error] (" + chunk_name.substr(1) + "): " + err);
		ok = false;
	} else {
		int rc = fn_lua_pcallk ? fn_lua_pcallk(s_vm, 0, 1, msgh_idx, 0, nullptr)
							   : fn_lua_pcall51(s_vm, 0, 1, msgh_idx);
		if (rc != VLUA_OK) {
			String err = _vlua_tostring(s_vm, -1, "Runtime error");
			_lua_emit_log("[Lua Error] (" + chunk_name.substr(1) + "): " + err);
			ok = false;
		}
	}

	if (ok) {
		const int ret_idx = fn_lua_gettop(s_vm);
		const bool returned_table = (fn_lua_type(s_vm, ret_idx) == VLUA_TTABLE);

		fn_lua_rawgeti(s_vm, s_lua_registry_idx, entry->first);
		const int self_idx = fn_lua_gettop(s_vm);

		for (int i = 0; i < k_fn_count; i++) {
			bool copied = false;
			if (returned_table) {
				fn_lua_getfield(s_vm, ret_idx, k_node_fns[i]);
				if (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION) {
					fn_lua_setfield(s_vm, self_idx, k_node_fns[i]);
					copied = true;
				} else {
					_vlua_pop(s_vm, 1);
				}
			}
			if (!copied) {
				_vlua_getglobal(s_vm, k_node_fns[i]);
				if (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION) {
					fn_lua_setfield(s_vm, self_idx, k_node_fns[i]);
				} else {
					_vlua_pop(s_vm, 1);
				}
			}
		}

		// Hook CanvasItem draw_callback if node script defines draw / _draw
		if (CanvasItem* ci = node_as_canvas_item(node)) {
			fn_lua_getfield(s_vm, self_idx, "draw");
			bool has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
			_vlua_pop(s_vm, 1);
			if (!has_draw) {
				fn_lua_getfield(s_vm, self_idx, "_draw");
				has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
				_vlua_pop(s_vm, 1);
			}
			if (has_draw) {
				ci->draw_callback = &_draw_lua_node_instance;
				ci->queue_redraw();
			}
		}
	}

	// Restore previous globals so project-level game.lua globals are never clobbered!
	for (int i = 0; i < k_fn_count; i++) {
		fn_lua_rawgeti(s_vm, s_lua_registry_idx, saved_refs[i]);
		_vlua_setglobal(s_vm, k_node_fns[i]);
		fn_luaL_unref(s_vm, s_lua_registry_idx, saved_refs[i]);
	}

	fn_lua_settop(s_vm, top0);
	return ok;
}

static bool _ensure_node_instance(Node* p_node)
{
	if (!p_node) {
		return false;
	}
	uint64_t h = _register_node_handle(p_node);
	if (s_node_instances.has(h)) {
		return true;
	}
	String proj_dir = s_active_project_dir.is_empty() ? ProjectSettings::get_resource_path() : s_active_project_dir;
	if (!_ensure_vm(proj_dir)) {
		return false;
	}

	const int top0 = fn_lua_gettop(s_vm);
	fn_lua_createtable(s_vm, 0, 8);
	_push_node(s_vm, p_node);
	fn_lua_pushvalue(s_vm, -1);
	fn_lua_setfield(s_vm, -3, "node");
	fn_lua_setfield(s_vm, -2, "__node_ud");
	fn_lua_getfield(s_vm, s_lua_registry_idx, "Voltaire.NodeSelf");
	fn_lua_setmetatable(s_vm, -2);

	int ref_id = fn_luaL_ref(s_vm, s_lua_registry_idx);
	fn_lua_settop(s_vm, top0);

	s_node_instances[h] = NodeInstanceEntry(ref_id, Pair<bool, String>(false, p_node->get_script_path()));
	return _compile_node_instance_methods(h, p_node->get_script_path(), p_node->get_script_source());
}

static void _call_node_instance_method(uint64_t p_handle, const char* p_fn1, const char* p_fn2, bool p_has_dt, double p_dt)
{
	if (!s_vm) {
		return;
	}
	NodeInstanceEntry* entry = s_node_instances.getptr(p_handle);
	if (!entry) {
		return;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	fn_lua_rawgeti(s_vm, s_lua_registry_idx, entry->first);
	if (fn_lua_type(s_vm, -1) != VLUA_TTABLE) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	const int self_idx = fn_lua_gettop(s_vm);
	const char* picked = p_fn1;
	fn_lua_getfield(s_vm, self_idx, p_fn1);
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION && p_fn2) {
		_vlua_pop(s_vm, 1);
		fn_lua_getfield(s_vm, self_idx, p_fn2);
		picked = p_fn2;
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}

	fn_lua_pushvalue(s_vm, self_idx);
	int nargs = 1;
	if (p_has_dt) {
		fn_lua_pushnumber(s_vm, p_dt);
		nargs = 2;
	}
	int rc = fn_lua_pcallk ? fn_lua_pcallk(s_vm, nargs, 0, msgh_idx, 0, nullptr)
						   : fn_lua_pcall51(s_vm, nargs, 0, msgh_idx);
	if (rc != VLUA_OK) {
		String err = _vlua_tostring(s_vm, -1, "Runtime error");
		_lua_emit_log(String("[Lua Error] (") + String::utf8(picked) + "): " + err);
	}
	fn_lua_settop(s_vm, top0);
}

void notify_node(Node* p_node, int p_what, double p_delta)
{
	if (!p_node) {
		return;
	}
	if (p_what == Node::NOTIFICATION_EXIT_TREE) {
		if (const uint64_t* hp = s_ptr_to_handle.getptr(p_node)) {
			if (NodeInstanceEntry* entry = s_node_instances.getptr(*hp)) {
				if (s_vm && entry->first >= 0) {
					fn_luaL_unref(s_vm, s_lua_registry_idx, entry->first);
				}
				s_node_instances.erase(*hp);
			}
		}
		return;
	}

	if (!_ensure_node_instance(p_node)) {
		return;
	}
	const uint64_t* hp = s_ptr_to_handle.getptr(p_node);
	if (!hp) {
		return;
	}
	NodeInstanceEntry* entry = s_node_instances.getptr(*hp);
	if (!entry) {
		return;
	}

	if (!entry->second.first) {
		entry->second.first = true;
		_call_node_instance_method(*hp, "ready", "_ready", false, 0.0);
	}

	if (SceneTree::is_editor_preview()) {
		return;
	}

	if (p_what == Node::NOTIFICATION_PROCESS) {
		_call_node_instance_method(*hp, "process", "_process", true, p_delta);
		if (CanvasItem* ci = node_as_canvas_item(p_node)) {
			if (ci->draw_callback == &_draw_lua_node_instance) {
				ci->queue_redraw();
			}
		}
	} else if (p_what == Node::NOTIFICATION_PHYSICS_PROCESS) {
		_call_node_instance_method(*hp, "physics_process", "_physics_process", true, p_delta);
	}
}

void on_node_destroyed(Node* p_node)
{
	if (!p_node) {
		return;
	}
	uint64_t* hp = s_ptr_to_handle.getptr(p_node);
	if (!hp) {
		return;
	}
	uint64_t h = *hp;
	if (NodeInstanceEntry* entry = s_node_instances.getptr(h)) {
		if (s_vm && entry->first >= 0) {
			fn_luaL_unref(s_vm, s_lua_registry_idx, entry->first);
		}
		s_node_instances.erase(h);
	}
	if (s_overlay_node_handle == h) {
		s_overlay_node_handle = 0;
	}
	s_handle_to_ptr.erase(h);
	s_ptr_to_handle.erase(p_node);
}

#else // Production Release builds (no TOOLS_ENABLED / DEBUG_ENABLED) or Web

bool is_available() { return false; }
String get_loaded_library_name() { return String(); }
bool project_has_entry_script(const String&, String*) { return false; }
bool start_project(const String&, Window*, bool) { return false; }
bool reload_project(const String&, Window*, bool) { return false; }
void process_tick(double) {}
void physics_tick(double) {}
void stop_all() {}
bool is_lua_node_script(const String&, const String&) { return false; }
void notify_node(Node*, int, double) {}
void on_node_destroyed(Node*) {}

#endif

} // namespace LuaScripting

// ---------------------------------------------------------------------------
// VoltaireCApi
// ---------------------------------------------------------------------------

#include "core/voltaire_c.h"

namespace VoltaireCApi
{
// Per-node 2D immediate draw callback registration for the C99 ABI.
struct DrawCbEntry
{
	VltrDraw2DFn draw_fn = nullptr;
	void* user_data = nullptr;
};

// Per-node keyboard and mouse event callback registration for the C99 ABI.
struct InputCbEntry
{
	VltrKeyEventFn key_fn = nullptr;
	VltrMouseButtonEventFn mouse_button_fn = nullptr;
	VltrMouseMotionEventFn mouse_motion_fn = nullptr;
	void* user_data = nullptr;
};

// Per-node hardware-instanced MultiMesh3D state and reusable upload buffer.
struct MultiMesh3DEntry
{
	MultiMeshInstance3D* mmi = nullptr;
	Ref<MultiMesh> multimesh;
	Vector<float> upload_buffer;
	int32_t max_instances = 0;
	int32_t stride = 12;
};

static uint64_t s_next_node_handle = 1;
static uint64_t s_next_res_handle = 1;
static HashMap<Node*, uint64_t> s_ptr_to_handle;
static HashMap<uint64_t, Node*> s_handle_to_ptr;
static HashMap<uint64_t, Ref<Resource>> s_resources;
static HashMap<uint64_t, DrawCbEntry> s_draw_callbacks;
static HashMap<uint64_t, InputCbEntry> s_input_callbacks;
static HashMap<uint64_t, MultiMesh3DEntry> s_multimesh_entries;

uint64_t register_node(Node* p_node)
{
	if (!p_node) {
		return VLTR_NULL_NODE;
	}
	if (const uint64_t* existing = s_ptr_to_handle.getptr(p_node)) {
		return *existing;
	}
	uint64_t h = s_next_node_handle++;
	s_ptr_to_handle[p_node] = h;
	s_handle_to_ptr[h] = p_node;
	return h;
}

Node* resolve_node(VltrNode p_handle)
{
	if (p_handle == 0) {
		return nullptr;
	}
	Node** pp = s_handle_to_ptr.getptr(p_handle);
	return pp ? *pp : nullptr;
}

static VltrResource register_resource(const Ref<Resource>& p_res)
{
	if (p_res.is_null()) {
		return VLTR_NULL_RES;
	}
	uint64_t h = s_next_res_handle++;
	s_resources[h] = p_res;
	return h;
}

static Ref<Resource> resolve_resource(VltrResource p_handle)
{
	if (p_handle == 0) {
		return Ref<Resource>();
	}
	const Ref<Resource>* rp = s_resources.getptr(p_handle);
	return rp ? *rp : Ref<Resource>();
}

static Node* resolve_parent_or_root(VltrNode p_parent)
{
	if (p_parent != 0) {
		if (Node* pn = resolve_node(p_parent)) {
			return pn;
		}
	}
	return SceneTree::get_root();
}

static void attach_to_parent(Node* p_child, VltrNode p_parent, const char* p_name)
{
	if (!p_child) {
		return;
	}
	if (p_name && p_name[0] != '\0') {
		p_child->set_name(String::utf8(p_name));
	}
	if (Node* parent = resolve_parent_or_root(p_parent)) {
		parent->add_child(p_child);
	}
}

static void _c_canvas_draw_thunk(CanvasItem* p_item)
{
	if (!p_item) {
		return;
	}
	const uint64_t* hp = s_ptr_to_handle.getptr(p_item);
	if (!hp) {
		return;
	}
	const DrawCbEntry* cb = s_draw_callbacks.getptr(*hp);
	if (cb && cb->draw_fn) {
		cb->draw_fn(*hp, cb->user_data);
	}
}

static void _c_node_input_thunk(Node* p_node, const InputEvent& p_ev, void* p_ud)
{
	(void)p_ud;
	if (!p_node) {
		return;
	}
	const uint64_t* hp = s_ptr_to_handle.getptr(p_node);
	if (!hp) {
		return;
	}
	const InputCbEntry* cb = s_input_callbacks.getptr(*hp);
	if (!cb) {
		return;
	}
	void* user_data = cb->user_data;
	if (p_ev.type == InputEventType::KEY) {
		if (VltrKeyEventFn kfn = cb->key_fn) {
			int32_t kc = static_cast<int32_t>(
				(p_ev.key.keycode != Key::NONE) ? p_ev.key.keycode : p_ev.key.physical_keycode);
			kfn(kc, p_ev.pressed, p_ev.key.echo, user_data);
		}
	} else if (p_ev.type == InputEventType::MOUSE_BUTTON) {
		if (VltrMouseButtonEventFn bfn = cb->mouse_button_fn) {
			bfn(static_cast<int32_t>(p_ev.mouse_button.button_index), p_ev.pressed,
				p_ev.mouse_button.position.x, p_ev.mouse_button.position.y, user_data);
		}
	} else if (p_ev.type == InputEventType::MOUSE_MOTION) {
		if (VltrMouseMotionEventFn mfn = cb->mouse_motion_fn) {
			mfn(p_ev.mouse_motion.position.x, p_ev.mouse_motion.position.y,
				p_ev.mouse_motion.relative.x, p_ev.mouse_motion.relative.y, user_data);
		}
	}
}

void on_node_destroyed(Node* p_node)
{
	if (!p_node) {
		return;
	}
	if (uint64_t* hp = s_ptr_to_handle.getptr(p_node)) {
		uint64_t h = *hp;
		s_draw_callbacks.erase(h);
		s_input_callbacks.erase(h);
		s_multimesh_entries.erase(h);
		s_handle_to_ptr.erase(h);
		s_ptr_to_handle.erase(p_node);
	}
}

void reset_session()
{
	s_draw_callbacks.clear();
	s_input_callbacks.clear();
	s_multimesh_entries.clear();
	s_resources.clear();
	s_handle_to_ptr.clear();
	s_ptr_to_handle.clear();
}
} // namespace VoltaireCApi

extern "C" {

// ---------------------------------------------------------------------------
// VoltaireCApi: Core, Window & Input
// ---------------------------------------------------------------------------

VLTR_API uint32_t vltr_abi_version(void)
{
	return VLTR_ABI_VERSION;
}

VLTR_API void vltr_log(const char* utf8_msg)
{
	if (utf8_msg) {
		__print_line(String::utf8(utf8_msg));
	}
}

VLTR_API void vltr_log_error(const char* utf8_msg)
{
	if (utf8_msg) {
		ERR_PRINT(String::utf8(utf8_msg));
	}
}

VLTR_API double vltr_time_seconds(void)
{
	return static_cast<double>(OS::get_ticks_usec()) * 1e-6;
}

VLTR_API uint64_t vltr_time_usec(void)
{
	return OS::get_ticks_usec();
}

VLTR_API bool vltr_is_editor_preview(void)
{
	return SceneTree::is_editor_preview();
}

VLTR_API void vltr_quit(void)
{
	SceneTree::quit();
}

VLTR_API VltrNode vltr_root(void)
{
	return VoltaireCApi::register_node(SceneTree::get_root());
}

VLTR_API void vltr_window_set_title(const char* utf8_title)
{
	if (!utf8_title) {
		return;
	}
	if (Window* root = SceneTree::get_root()) {
		root->set_title(String::utf8(utf8_title));
	}
}

VLTR_API void vltr_window_get_size(float* r_width, float* r_height)
{
	Size2 sz(1152.0f, 648.0f);
	if (Window* root = SceneTree::get_root()) {
		Size2 vsz = root->get_visible_rect().size;
		if (vsz.x > 0.0f && vsz.y > 0.0f) {
			sz = vsz;
		} else {
			Size2i rsz = root->get_size();
			if (rsz.x > 0 && rsz.y > 0) {
				sz = Size2((float)rsz.x, (float)rsz.y);
			}
		}
	}
	if (r_width) {
		*r_width = sz.x;
	}
	if (r_height) {
		*r_height = sz.y;
	}
}

VLTR_API void vltr_viewport_set_msaa_3d(int32_t samples)
{
	if (Window* root = SceneTree::get_root()) {
		Viewport::MSAA mode = Viewport::MSAA_DISABLED;
		if (samples >= 8) {
			mode = Viewport::MSAA_8X;
		} else if (samples >= 4) {
			mode = Viewport::MSAA_4X;
		} else if (samples >= 2) {
			mode = Viewport::MSAA_2X;
		}
		root->set_msaa_3d(mode);
	}
}

VLTR_API bool vltr_key_down(int32_t keycode)
{
	if (!Input::is_initialized() || keycode <= 0) {
		return false;
	}
	if (keycode >= 'a' && keycode <= 'z') {
		keycode -= 32;
	}
	return Input::is_key_pressed(static_cast<Key>(keycode));
}

VLTR_API bool vltr_mouse_down(int32_t button)
{
	if (!Input::is_initialized() || button <= 0) {
		return false;
	}
	return (static_cast<int>(Input::get_mouse_button_mask()) & (1 << (button - 1))) != 0;
}

VLTR_API void vltr_mouse_position(float* r_x, float* r_y)
{
	Point2 mp;
	if (Window* root = SceneTree::get_root()) {
		mp = root->get_mouse_position();
	}
	if (r_x) {
		*r_x = mp.x;
	}
	if (r_y) {
		*r_y = mp.y;
	}
}

VLTR_API void vltr_node_set_key_callback(VltrNode node, VltrKeyEventFn fn, void* user_data)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n) {
		return;
	}
	VoltaireCApi::InputCbEntry entry;
	if (const VoltaireCApi::InputCbEntry* prev = VoltaireCApi::s_input_callbacks.getptr(node)) {
		entry = *prev;
	}
	entry.key_fn = fn;
	entry.user_data = user_data;
	VoltaireCApi::s_input_callbacks[node] = entry;
	n->set_input_callback(&VoltaireCApi::_c_node_input_thunk, nullptr);
}

VLTR_API void vltr_node_set_mouse_callbacks(
	VltrNode node, VltrMouseButtonEventFn button_fn, VltrMouseMotionEventFn motion_fn, void* user_data)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n) {
		return;
	}
	VoltaireCApi::InputCbEntry entry;
	if (const VoltaireCApi::InputCbEntry* prev = VoltaireCApi::s_input_callbacks.getptr(node)) {
		entry = *prev;
	}
	entry.mouse_button_fn = button_fn;
	entry.mouse_motion_fn = motion_fn;
	entry.user_data = user_data;
	VoltaireCApi::s_input_callbacks[node] = entry;
	n->set_input_callback(&VoltaireCApi::_c_node_input_thunk, nullptr);
}

// ---------------------------------------------------------------------------
// VoltaireCApi: Scene Tree & Generic Node Operations
// ---------------------------------------------------------------------------

VLTR_API bool vltr_node_is_valid(VltrNode node)
{
	return VoltaireCApi::resolve_node(node) != nullptr;
}

VLTR_API VltrNode vltr_node_create(const char* name, VltrNode parent)
{
	Node* n = memnew(Node);
	VoltaireCApi::attach_to_parent(n, parent, name);
	return VoltaireCApi::register_node(n);
}

VLTR_API VltrNode vltr_node_find(VltrNode from_or_zero, const char* path)
{
	if (!path || path[0] == '\0') {
		return VLTR_NULL_NODE;
	}
	Node* base = (from_or_zero != 0) ? VoltaireCApi::resolve_node(from_or_zero) : SceneTree::get_root();
	if (!base) {
		return VLTR_NULL_NODE;
	}
	Node* found = base->get_node_or_null(NodePath(String::utf8(path)));
	return VoltaireCApi::register_node(found);
}

VLTR_API VltrNode vltr_node_get_parent(VltrNode node)
{
	Node* n = VoltaireCApi::resolve_node(node);
	return n ? VoltaireCApi::register_node(n->get_parent()) : VLTR_NULL_NODE;
}

VLTR_API int32_t vltr_node_get_child_count(VltrNode node)
{
	Node* n = VoltaireCApi::resolve_node(node);
	return n ? static_cast<int32_t>(n->get_child_count(false)) : 0;
}

VLTR_API VltrNode vltr_node_get_child(VltrNode node, int32_t index)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n || index < 0 || index >= n->get_child_count(false)) {
		return VLTR_NULL_NODE;
	}
	return VoltaireCApi::register_node(n->get_child(index, false));
}

VLTR_API void vltr_node_add_child(VltrNode parent, VltrNode child)
{
	Node* p = VoltaireCApi::resolve_node(parent);
	Node* c = VoltaireCApi::resolve_node(child);
	if (!p || !c || p == c) {
		return;
	}
	if (c->get_parent()) {
		c->reparent(p, false);
	} else {
		p->add_child(c);
	}
}

VLTR_API void vltr_node_set_name(VltrNode node, const char* name)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (n && name) {
		n->set_name(String::utf8(name));
	}
}

VLTR_API int32_t vltr_node_get_name(VltrNode node, char* out_buf, int32_t buf_cap)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n) {
		if (out_buf && buf_cap > 0) {
			out_buf[0] = '\0';
		}
		return 0;
	}
	CharString utf8 = String(n->get_name()).utf8();
	int32_t len = static_cast<int32_t>(utf8.length());
	if (out_buf && buf_cap > 0) {
		int32_t copy_n = MIN(len, buf_cap - 1);
		if (copy_n > 0) {
			memcpy(out_buf, utf8.get_data(), (size_t)copy_n);
		}
		out_buf[copy_n] = '\0';
	}
	return len;
}

VLTR_API void vltr_node_set_visible(VltrNode node, bool visible)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n) {
		return;
	}
	if (Node3D* n3 = node_as_node_3d(n)) {
		n3->set_visible(visible);
	} else if (CanvasItem* ci = node_as_canvas_item(n)) {
		ci->set_visible(visible);
	}
}

VLTR_API bool vltr_node_is_visible(VltrNode node)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n) {
		return false;
	}
	if (Node3D* n3 = node_as_node_3d(n)) {
		return n3->is_visible();
	}
	if (CanvasItem* ci = node_as_canvas_item(n)) {
		return ci->is_visible();
	}
	return true;
}

VLTR_API void vltr_node_destroy(VltrNode node)
{
	if (Node* n = VoltaireCApi::resolve_node(node)) {
		if (n != SceneTree::get_root()) {
			n->queue_free();
		}
	}
}

// ---------------------------------------------------------------------------
// VoltaireCApi: 2D Nodes, Immediate Canvas Drawing, Sprites & 2D Physics
// ---------------------------------------------------------------------------

VLTR_API VltrNode vltr_node2d_create(const char* name, VltrNode parent)
{
	Node2D* n = memnew(Node2D);
	VoltaireCApi::attach_to_parent(n, parent, name);
	return VoltaireCApi::register_node(n);
}

VLTR_API void vltr_node2d_set_position(VltrNode node, float x, float y)
{
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		n->set_position(Point2(x, y));
	}
}

VLTR_API void vltr_node2d_get_position(VltrNode node, float* r_x, float* r_y)
{
	Point2 p;
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		p = n->get_position();
	}
	if (r_x) *r_x = p.x;
	if (r_y) *r_y = p.y;
}

VLTR_API void vltr_node2d_set_global_position(VltrNode node, float x, float y)
{
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		n->set_global_position(Point2(x, y));
	}
}

VLTR_API void vltr_node2d_get_global_position(VltrNode node, float* r_x, float* r_y)
{
	Point2 p;
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		p = n->get_global_position();
	}
	if (r_x) *r_x = p.x;
	if (r_y) *r_y = p.y;
}

VLTR_API void vltr_node2d_set_rotation(VltrNode node, float radians)
{
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		n->set_rotation(radians);
	}
}

VLTR_API float vltr_node2d_get_rotation(VltrNode node)
{
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		return n->get_rotation();
	}
	return 0.0f;
}

VLTR_API void vltr_node2d_set_scale(VltrNode node, float sx, float sy)
{
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		n->set_scale(Size2(sx, sy));
	}
}

VLTR_API void vltr_node2d_set_z_index(VltrNode node, int32_t z_index)
{
	if (CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(node))) {
		ci->set_z_index(z_index);
	}
}

VLTR_API void vltr_node2d_set_draw_callback(VltrNode node, VltrDraw2DFn fn, void* user_data)
{
	CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(node));
	if (!ci) {
		return;
	}
	if (fn) {
		VoltaireCApi::DrawCbEntry entry;
		entry.draw_fn = fn;
		entry.user_data = user_data;
		VoltaireCApi::s_draw_callbacks[node] = entry;
		ci->draw_callback = &VoltaireCApi::_c_canvas_draw_thunk;
		ci->queue_redraw();
	} else {
		VoltaireCApi::s_draw_callbacks.erase(node);
		ci->draw_callback = nullptr;
		ci->queue_redraw();
	}
}

VLTR_API void vltr_node2d_queue_redraw(VltrNode node)
{
	if (CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(node))) {
		ci->queue_redraw();
	}
}

VLTR_API void vltr_draw_rect(VltrNode canvas, float x, float y, float w, float h,
	float r, float g, float b, float a, bool filled, float stroke_width)
{
	if (CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(canvas))) {
		ci->draw_rect(Rect2(Point2(x, y), Size2(w, h)), Color(r, g, b, a), filled, filled ? -1.0f : stroke_width);
	}
}

VLTR_API void vltr_draw_circle(VltrNode canvas, float x, float y, float radius,
	float r, float g, float b, float a)
{
	if (CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(canvas))) {
		ci->draw_circle(Point2(x, y), radius, Color(r, g, b, a));
	}
}

VLTR_API void vltr_draw_line(VltrNode canvas, float x1, float y1, float x2, float y2,
	float r, float g, float b, float a, float width)
{
	if (CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(canvas))) {
		ci->draw_line(Point2(x1, y1), Point2(x2, y2), Color(r, g, b, a), width);
	}
}

VLTR_API void vltr_draw_text(VltrNode canvas, float x, float y, const char* utf8_text,
	int32_t font_size, float r, float g, float b, float a)
{
	if (!utf8_text) {
		return;
	}
	CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(canvas));
	Ref<Font> font = ThemeDB::is_initialized() ? ThemeDB::get_fallback_font() : Ref<Font>();
	if (ci && font.is_valid()) {
		ci->draw_string(font.ptr(), Point2(x, y), String::utf8(utf8_text),
			HORIZONTAL_ALIGNMENT_LEFT, -1.0f, MAX(8, font_size), Color(r, g, b, a));
	}
}

VLTR_API void vltr_draw_texture_rect(VltrNode canvas, VltrResource texture,
	float x, float y, float w, float h, float r, float g, float b, float a)
{
	CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(canvas));
	Ref<Texture2D> tex = VoltaireCApi::resolve_resource(texture);
	if (ci && tex.is_valid()) {
		ci->draw_texture_rect(tex.ptr(), Rect2(Point2(x, y), Size2(w, h)), false, Color(r, g, b, a));
	}
}

VLTR_API VltrResource vltr_texture2d_load(const char* res_or_abs_path)
{
	if (!res_or_abs_path || res_or_abs_path[0] == '\0') {
		return VLTR_NULL_RES;
	}
	String path = String::utf8(res_or_abs_path);
	String resolved = path.begins_with("res://") ? ProjectSettings::globalize_path(path) : path;
	if (!FileAccess::exists(resolved)) {
		resolved = ProjectSettings::globalize_path("res://" + path);
	}
	if (!FileAccess::exists(resolved)) {
		return VLTR_NULL_RES;
	}
	Ref<Image> img = Image::load_from_file(resolved);
	if (img.is_null() || img->is_empty()) {
		return VLTR_NULL_RES;
	}
	Ref<ImageTexture> tex = ImageTexture::create_from_image(img);
	return VoltaireCApi::register_resource(tex);
}

VLTR_API VltrNode vltr_sprite2d_create(const char* name, VltrResource texture, VltrNode parent)
{
	Sprite2D* sp = memnew(Sprite2D);
	Ref<Texture2D> tex = VoltaireCApi::resolve_resource(texture);
	if (tex.is_valid()) {
		sp->set_texture(tex);
	}
	VoltaireCApi::attach_to_parent(sp, parent, name);
	return VoltaireCApi::register_node(sp);
}

VLTR_API VltrNode vltr_body2d_create_box(const char* name, int32_t body_mode,
	float x, float y, float w, float h, VltrNode parent)
{
	PhysicsBody2D::BodyMode mode = static_cast<PhysicsBody2D::BodyMode>(CLAMP(body_mode, 0, 3));
	PhysicsBody2D* body = memnew(PhysicsBody2D(mode));
	body->set_position(Point2(x, y));
	CollisionShape2D* cs = memnew(CollisionShape2D);
	Ref<Shape2D> rect = memnew(Shape2D(Shape2D::SHAPE_RECTANGLE));
	rect->set_size(Size2(MAX(0.01f, w), MAX(0.01f, h)));
	cs->set_shape(rect);
	body->add_child(cs);
	VoltaireCApi::attach_to_parent(body, parent, name);
	return VoltaireCApi::register_node(body);
}

VLTR_API VltrNode vltr_body2d_create_circle(const char* name, int32_t body_mode,
	float x, float y, float radius, VltrNode parent)
{
	PhysicsBody2D::BodyMode mode = static_cast<PhysicsBody2D::BodyMode>(CLAMP(body_mode, 0, 3));
	PhysicsBody2D* body = memnew(PhysicsBody2D(mode));
	body->set_position(Point2(x, y));
	CollisionShape2D* cs = memnew(CollisionShape2D);
	Ref<Shape2D> circle = memnew(Shape2D(Shape2D::SHAPE_CIRCLE));
	circle->set_radius(MAX(0.01f, radius));
	cs->set_shape(circle);
	body->add_child(cs);
	VoltaireCApi::attach_to_parent(body, parent, name);
	return VoltaireCApi::register_node(body);
}

VLTR_API void vltr_body2d_set_velocity(VltrNode body, float vx, float vy)
{
	if (PhysicsBody2D* b = node_as_physics_body_2d(VoltaireCApi::resolve_node(body))) {
		b->set_velocity(Vector2(vx, vy));
	}
}

VLTR_API void vltr_body2d_get_velocity(VltrNode body, float* r_vx, float* r_vy)
{
	Vector2 v;
	if (PhysicsBody2D* b = node_as_physics_body_2d(VoltaireCApi::resolve_node(body))) {
		v = b->get_velocity();
	}
	if (r_vx) *r_vx = v.x;
	if (r_vy) *r_vy = v.y;
}

VLTR_API bool vltr_body2d_move_and_slide(VltrNode body)
{
	if (PhysicsBody2D* b = node_as_physics_body_2d(VoltaireCApi::resolve_node(body))) {
		return b->move_and_slide();
	}
	return false;
}

VLTR_API bool vltr_body2d_is_on_floor(VltrNode body)
{
	if (PhysicsBody2D* b = node_as_physics_body_2d(VoltaireCApi::resolve_node(body))) {
		return b->is_on_floor();
	}
	return false;
}

// ---------------------------------------------------------------------------
// VoltaireCApi: 3D World, Environment, Lights, Camera3D, PBR Materials & Jolt Physics
// ---------------------------------------------------------------------------

VLTR_API VltrNode vltr_node3d_create(const char* name, VltrNode parent)
{
	Node3D* n = memnew(Node3D);
	VoltaireCApi::attach_to_parent(n, parent, name);
	return VoltaireCApi::register_node(n);
}

VLTR_API void vltr_node3d_set_position(VltrNode node, float x, float y, float z)
{
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		n->set_position(Vector3(x, y, z));
	}
}

VLTR_API void vltr_node3d_get_position(VltrNode node, float* r_x, float* r_y, float* r_z)
{
	Vector3 p;
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		p = n->get_position();
	}
	if (r_x) *r_x = p.x;
	if (r_y) *r_y = p.y;
	if (r_z) *r_z = p.z;
}

VLTR_API void vltr_node3d_set_global_position(VltrNode node, float x, float y, float z)
{
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		n->set_global_position(Vector3(x, y, z));
	}
}

VLTR_API void vltr_node3d_get_global_position(VltrNode node, float* r_x, float* r_y, float* r_z)
{
	Vector3 p;
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		p = n->get_global_position();
	}
	if (r_x) *r_x = p.x;
	if (r_y) *r_y = p.y;
	if (r_z) *r_z = p.z;
}

VLTR_API void vltr_node3d_set_rotation(VltrNode node, float rx, float ry, float rz)
{
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		n->set_rotation(Vector3(rx, ry, rz));
	}
}

VLTR_API void vltr_node3d_get_rotation(VltrNode node, float* r_rx, float* r_ry, float* r_rz)
{
	Vector3 r;
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		r = n->get_rotation();
	}
	if (r_rx) *r_rx = r.x;
	if (r_ry) *r_ry = r.y;
	if (r_rz) *r_rz = r.z;
}

VLTR_API void vltr_node3d_set_scale(VltrNode node, float sx, float sy, float sz)
{
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		n->set_scale(Vector3(sx, sy, sz));
	}
}

VLTR_API void vltr_node3d_look_at_from(VltrNode node,
	float eye_x, float eye_y, float eye_z, float target_x, float target_y, float target_z)
{
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		n->look_at_from_position(Vector3(eye_x, eye_y, eye_z), Vector3(target_x, target_y, target_z));
	}
}

VLTR_API VltrNode vltr_environment_create(const char* name,
	float bg_r, float bg_g, float bg_b,
	float amb_r, float amb_g, float amb_b, float amb_energy, VltrNode parent)
{
	Ref<Environment> env;
	env.instantiate();
	env->set_background(Environment::BG_COLOR);
	env->set_bg_color(Color(bg_r, bg_g, bg_b, 1.0f));
	env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
	env->set_ambient_light_color(Color(amb_r, amb_g, amb_b, 1.0f));
	env->set_ambient_light_energy(amb_energy);
	env->set_tonemapper(Environment::TONE_MAPPER_FILMIC);

	WorldEnvironment* we = memnew(WorldEnvironment);
	we->set_environment(env);
	VoltaireCApi::attach_to_parent(we, parent, (name && name[0]) ? name : "WorldEnvironment");
	return VoltaireCApi::register_node(we);
}

VLTR_API VltrNode vltr_camera3d_create(const char* name,
	float fov_deg, float near_z, float far_z, bool make_current, VltrNode parent)
{
	Camera3D* cam = memnew(Camera3D);
	cam->set_perspective(fov_deg, MAX(0.01f, near_z), MAX(1.0f, far_z));
	VoltaireCApi::attach_to_parent(cam, parent, (name && name[0]) ? name : "Camera3D");
	if (make_current) {
		cam->make_current();
	}
	return VoltaireCApi::register_node(cam);
}

VLTR_API void vltr_camera3d_set_current(VltrNode camera, bool current)
{
	if (Camera3D* cam = node_as_camera_3d(VoltaireCApi::resolve_node(camera))) {
		if (current) {
			cam->make_current();
		} else {
			cam->clear_current();
		}
	}
}

VLTR_API VltrNode vltr_light3d_create_directional(const char* name,
	float r, float g, float b, float energy, bool shadows, VltrNode parent)
{
	Light3D* sun = memnew(Light3D(RSE::LIGHT_DIRECTIONAL));
	sun->set_color(Color(r, g, b, 1.0f));
	sun->set_param(Light3D::PARAM_ENERGY, energy);
	sun->set_shadow(shadows);
	if (shadows) {
		sun->set_param(Light3D::PARAM_SHADOW_MAX_DISTANCE, 240.0f);
	}
	VoltaireCApi::attach_to_parent(sun, parent, (name && name[0]) ? name : "DirectionalLight3D");
	return VoltaireCApi::register_node(sun);
}

VLTR_API VltrNode vltr_light3d_create_omni(const char* name,
	float x, float y, float z, float r, float g, float b, float energy, float range, VltrNode parent)
{
	Light3D* omni = memnew(Light3D(RSE::LIGHT_OMNI));
	omni->set_position(Vector3(x, y, z));
	omni->set_color(Color(r, g, b, 1.0f));
	omni->set_param(Light3D::PARAM_ENERGY, energy);
	omni->set_param(Light3D::PARAM_RANGE, MAX(0.1f, range));
	VoltaireCApi::attach_to_parent(omni, parent, (name && name[0]) ? name : "OmniLight3D");
	return VoltaireCApi::register_node(omni);
}

VLTR_API void vltr_light3d_set_color_energy(VltrNode light, float r, float g, float b, float energy)
{
	if (Light3D* l = node_as_light_3d(VoltaireCApi::resolve_node(light))) {
		l->set_color(Color(r, g, b, 1.0f));
		l->set_param(Light3D::PARAM_ENERGY, energy);
	}
}

VLTR_API VltrResource vltr_material3d_create(
	float r, float g, float b, float roughness, float metallic,
	float em_r, float em_g, float em_b, float em_energy)
{
	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	mat->set_albedo(Color(r, g, b, 1.0f));
	mat->set_roughness(CLAMP(roughness, 0.0f, 1.0f));
	mat->set_metallic(CLAMP(metallic, 0.0f, 1.0f));
	if (em_r > 0.0f || em_g > 0.0f || em_b > 0.0f) {
		mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
		mat->set_emission(Color(em_r, em_g, em_b, 1.0f));
		mat->set_emission_energy_multiplier(em_energy);
	}
	return VoltaireCApi::register_resource(mat);
}

VLTR_API void vltr_material3d_set_albedo(VltrResource mat, float r, float g, float b, float a)
{
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		m->set_albedo(Color(r, g, b, a));
	}
}

VLTR_API void vltr_material3d_set_emission(VltrResource mat, float r, float g, float b, float energy)
{
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		const bool enable = (r > 0.0f || g > 0.0f || b > 0.0f) && energy > 0.0f;
		m->set_feature(StandardMaterial3D::FEATURE_EMISSION, enable);
		if (enable) {
			m->set_emission(Color(r, g, b, 1.0f));
			m->set_emission_energy_multiplier(energy);
		}
	}
}

VLTR_API void vltr_material3d_set_vertex_color(VltrResource mat, bool enable, bool unshaded)
{
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		m->set_flag(StandardMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, enable);
		m->set_flag(StandardMaterial3D::FLAG_SRGB_VERTEX_COLOR, enable);
		m->set_shading_mode(unshaded
			? StandardMaterial3D::SHADING_MODE_UNSHADED
			: StandardMaterial3D::SHADING_MODE_PER_PIXEL);
	}
}

static void _apply_material_to_node3d(Node* p_node, const Ref<StandardMaterial3D>& p_mat)
{
	if (!p_node) {
		return;
	}
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(p_node)) {
		mi->set_material_override(p_mat);
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		if (MeshInstance3D* child_mi = node_as_mesh_instance_3d(p_node->get_child(i, false))) {
			child_mi->set_material_override(p_mat);
		}
	}
}

VLTR_API void vltr_node3d_set_material(VltrNode mesh_or_body, VltrResource mat)
{
	Node* n = VoltaireCApi::resolve_node(mesh_or_body);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (VoltaireCApi::MultiMesh3DEntry* mme = VoltaireCApi::s_multimesh_entries.getptr(mesh_or_body)) {
		if (mme->mmi) {
			mme->mmi->render_instance.set_material_override(m);
		}
		return;
	}
	_apply_material_to_node3d(n, m);
}

VLTR_API void vltr_node3d_set_cast_shadows(VltrNode mesh_or_multimesh, bool cast_shadows)
{
	const RenderInstance3D::ShadowCastingSetting setting = cast_shadows
		? RenderInstance3D::SHADOW_CASTING_SETTING_ON
		: RenderInstance3D::SHADOW_CASTING_SETTING_OFF;
	if (VoltaireCApi::MultiMesh3DEntry* mme =
			VoltaireCApi::s_multimesh_entries.getptr(mesh_or_multimesh)) {
		if (mme->mmi) {
			mme->mmi->render_instance.set_cast_shadows_setting(setting);
		}
		return;
	}
	Node* n = VoltaireCApi::resolve_node(mesh_or_multimesh);
	if (!n) {
		return;
	}
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(n)) {
		mi->set_cast_shadows_setting(setting);
	}
	for (int i = 0; i < n->get_child_count(false); i++) {
		if (MeshInstance3D* child_mi = node_as_mesh_instance_3d(n->get_child(i, false))) {
			child_mi->set_cast_shadows_setting(setting);
		}
	}
}

VLTR_API VltrNode vltr_mesh3d_create_box(
	const char* name, float sx, float sy, float sz, VltrResource mat, VltrNode parent)
{
	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> box = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
	box->set_size(Vector3(MAX(0.005f, sx), MAX(0.005f, sy), MAX(0.005f, sz)));
	mi->set_mesh(box);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	VoltaireCApi::attach_to_parent(mi, parent, name);
	return VoltaireCApi::register_node(mi);
}

VLTR_API VltrNode vltr_mesh3d_create_sphere(
	const char* name, float radius, VltrResource mat, VltrNode parent)
{
	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> sph = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
	float r = MAX(0.005f, radius);
	sph->set_radius(r);
	sph->set_height(r * 2.0f);
	mi->set_mesh(sph);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	VoltaireCApi::attach_to_parent(mi, parent, name);
	return VoltaireCApi::register_node(mi);
}

VLTR_API VltrNode vltr_mesh3d_create_capsule(
	const char* name, float radius, float height, VltrResource mat, VltrNode parent)
{
	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> cap = memnew(PrimitiveMesh(PrimitiveMesh::MESH_CAPSULE));
	float r = MAX(0.005f, radius);
	cap->set_radius(r);
	cap->set_height(MAX(r * 2.0f, height));
	mi->set_mesh(cap);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	VoltaireCApi::attach_to_parent(mi, parent, name);
	return VoltaireCApi::register_node(mi);
}

static VltrNode _create_multimesh3d_node(const char* name, int32_t max_instances,
	const Ref<PrimitiveMesh>& p_mesh, bool use_colors, VltrResource mat, VltrNode parent)
{
	const int32_t clamped_max = MAX(1, max_instances);
	const int32_t stride = use_colors ? 16 : 12;

	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		p_mesh->set_material(m);
	}

	Ref<MultiMesh> mm = memnew(MultiMesh);
	mm->set_transform_format(MultiMesh::TRANSFORM_3D);
	mm->set_use_colors(use_colors);
	mm->set_use_custom_data(false);
	mm->set_physics_interpolated(false);
	mm->set_mesh(p_mesh);
	mm->set_instance_count(clamped_max);
	mm->set_visible_instance_count(0);
	mm->set_custom_aabb(AABB(Vector3(-4096.0f, -4096.0f, -4096.0f), Vector3(8192.0f, 8192.0f, 8192.0f)));

	MultiMeshInstance3D* mmi = memnew(MultiMeshInstance3D);
	mmi->set_physics_interpolation_mode(Node::PHYSICS_INTERPOLATION_MODE_OFF);
	mmi->set_multimesh(mm);
	mmi->render_instance.set_extra_cull_margin(4096.0f);
	mmi->render_instance.set_ignore_occlusion_culling(true);
	if (m.is_valid()) {
		mmi->render_instance.set_material_override(m);
	}
	VoltaireCApi::attach_to_parent(mmi, parent, name);
	VltrNode handle = VoltaireCApi::register_node(mmi);

	VoltaireCApi::MultiMesh3DEntry entry;
	entry.mmi = mmi;
	entry.multimesh = mm;
	entry.max_instances = clamped_max;
	entry.stride = stride;
	entry.upload_buffer.resize(clamped_max * stride);
	memset(entry.upload_buffer.ptrw(), 0, static_cast<size_t>(clamped_max * stride) * sizeof(float));
	VoltaireCApi::s_multimesh_entries[handle] = entry;
	return handle;
}

VLTR_API VltrNode vltr_multimesh3d_create_box(const char* name, int32_t max_instances,
	float sx, float sy, float sz, bool use_colors, VltrResource mat, VltrNode parent)
{
	Ref<PrimitiveMesh> box = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
	box->set_size(Vector3(MAX(0.005f, sx), MAX(0.005f, sy), MAX(0.005f, sz)));
	return _create_multimesh3d_node(name, max_instances, box, use_colors, mat, parent);
}

VLTR_API VltrNode vltr_multimesh3d_create_sphere(const char* name, int32_t max_instances,
	float radius, bool use_colors, VltrResource mat, VltrNode parent)
{
	Ref<PrimitiveMesh> sph = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
	float r = MAX(0.005f, radius);
	sph->set_radius(r);
	sph->set_height(r * 2.0f);
	sph->set_radial_segments(10);
	sph->set_rings(5);
	return _create_multimesh3d_node(name, max_instances, sph, use_colors, mat, parent);
}

VLTR_API VltrNode vltr_multimesh3d_create_prism(const char* name, int32_t max_instances,
	float sx, float sy, float sz, bool use_colors, VltrResource mat, VltrNode parent)
{
	Ref<PrimitiveMesh> prism = memnew(PrimitiveMesh(PrimitiveMesh::MESH_PRISM));
	prism->set_size(Vector3(MAX(0.005f, sx), MAX(0.005f, sy), MAX(0.005f, sz)));
	return _create_multimesh3d_node(name, max_instances, prism, use_colors, mat, parent);
}

VLTR_API void vltr_multimesh3d_set_visible_count(VltrNode multimesh_node, int32_t visible_count)
{
	if (VoltaireCApi::MultiMesh3DEntry* e = VoltaireCApi::s_multimesh_entries.getptr(multimesh_node)) {
		if (e->multimesh.is_valid()) {
			int32_t clamped = visible_count < 0 ? -1 : MIN(visible_count, e->max_instances);
			e->multimesh->set_visible_instance_count(clamped);
		}
	}
}

VLTR_API void vltr_multimesh3d_set_buffer(
	VltrNode multimesh_node, const float* buffer_data, int32_t float_count)
{
	if (!buffer_data || float_count <= 0) {
		return;
	}
	VoltaireCApi::MultiMesh3DEntry* e = VoltaireCApi::s_multimesh_entries.getptr(multimesh_node);
	if (!e || e->multimesh.is_null() || e->stride <= 0) {
		return;
	}
	const int32_t cap_floats = e->max_instances * e->stride;
	if (e->upload_buffer.size() != cap_floats) {
		e->upload_buffer.resize(cap_floats);
	}
	const int32_t active_instances = MIN(float_count / e->stride, e->max_instances);
	const int32_t copy_floats = active_instances * e->stride;
	if (copy_floats > 0) {
		memcpy(e->upload_buffer.ptrw(), buffer_data, static_cast<size_t>(copy_floats) * sizeof(float));
	}
	e->multimesh->set_visible_instance_count(active_instances);
	Renderer::multimesh_set_buffer(e->multimesh->get_rid(), e->upload_buffer);
}

VLTR_API VltrNode vltr_body3d_create_box(const char* name, int32_t body_mode,
	float x, float y, float z, float sx, float sy, float sz, VltrResource mat, VltrNode parent)
{
	PhysicsBody3D::BodyMode mode = static_cast<PhysicsBody3D::BodyMode>(CLAMP(body_mode, 0, 3));
	PhysicsBody3D* body = memnew(PhysicsBody3D(mode));
	body->set_position(Vector3(x, y, z));
	Vector3 sz_vec(MAX(0.01f, sx), MAX(0.01f, sy), MAX(0.01f, sz));

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> box_sh = memnew(Shape3D(Shape3D::SHAPE_BOX));
	box_sh->set_size(sz_vec);
	cs->set_shape(box_sh);
	body->add_child(cs);

	MeshInstance3D* mi = memnew(MeshInstance3D);
	mi->set_name("BodyMesh");
	Ref<PrimitiveMesh> box_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
	box_mesh->set_size(sz_vec);
	mi->set_mesh(box_mesh);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	body->add_child(mi);

	VoltaireCApi::attach_to_parent(body, parent, name);
	return VoltaireCApi::register_node(body);
}

VLTR_API VltrNode vltr_body3d_create_sphere(const char* name, int32_t body_mode,
	float x, float y, float z, float radius, VltrResource mat, VltrNode parent)
{
	PhysicsBody3D::BodyMode mode = static_cast<PhysicsBody3D::BodyMode>(CLAMP(body_mode, 0, 3));
	PhysicsBody3D* body = memnew(PhysicsBody3D(mode));
	body->set_position(Vector3(x, y, z));
	float r = MAX(0.01f, radius);

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_SPHERE));
	sh->set_radius(r);
	cs->set_shape(sh);
	body->add_child(cs);

	MeshInstance3D* mi = memnew(MeshInstance3D);
	mi->set_name("BodyMesh");
	Ref<PrimitiveMesh> sph_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
	sph_mesh->set_radius(r);
	sph_mesh->set_height(r * 2.0f);
	mi->set_mesh(sph_mesh);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	body->add_child(mi);

	VoltaireCApi::attach_to_parent(body, parent, name);
	return VoltaireCApi::register_node(body);
}

VLTR_API VltrNode vltr_body3d_create_capsule(const char* name, int32_t body_mode,
	float x, float y, float z, float radius, float height, VltrResource mat, VltrNode parent)
{
	PhysicsBody3D::BodyMode mode = static_cast<PhysicsBody3D::BodyMode>(CLAMP(body_mode, 0, 3));
	PhysicsBody3D* body = memnew(PhysicsBody3D(mode));
	body->set_position(Vector3(x, y, z));
	if (mode == PhysicsBody3D::MODE_CHARACTER) {
		body->set_floor_snap_length(0.30f);
	}
	float r = MAX(0.01f, radius);
	float h = MAX(r * 2.0f, height);

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_CAPSULE));
	sh->set_radius(r);
	sh->set_height(h);
	cs->set_shape(sh);
	body->add_child(cs);

	MeshInstance3D* mi = memnew(MeshInstance3D);
	mi->set_name("BodyMesh");
	Ref<PrimitiveMesh> cap_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_CAPSULE));
	cap_mesh->set_radius(r);
	cap_mesh->set_height(h);
	mi->set_mesh(cap_mesh);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	body->add_child(mi);

	VoltaireCApi::attach_to_parent(body, parent, name);
	return VoltaireCApi::register_node(body);
}

VLTR_API void vltr_body3d_set_velocity(VltrNode body, float vx, float vy, float vz)
{
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		b->set_velocity(Vector3(vx, vy, vz));
	}
}

VLTR_API void vltr_body3d_get_velocity(VltrNode body, float* r_vx, float* r_vy, float* r_vz)
{
	Vector3 v;
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		v = b->get_velocity();
	}
	if (r_vx) *r_vx = v.x;
	if (r_vy) *r_vy = v.y;
	if (r_vz) *r_vz = v.z;
}

VLTR_API bool vltr_body3d_move_and_slide(VltrNode body)
{
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		return b->move_and_slide();
	}
	return false;
}

VLTR_API bool vltr_body3d_is_on_floor(VltrNode body)
{
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		return b->is_on_floor();
	}
	return false;
}

VLTR_API void vltr_body3d_set_mass(VltrNode body, float mass)
{
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		b->set_mass(MAX(0.001f, mass));
	}
}

VLTR_API void vltr_body3d_apply_impulse(VltrNode body, float ix, float iy, float iz)
{
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		b->apply_central_impulse(Vector3(ix, iy, iz));
	}
}

VLTR_API void vltr_physics_flush_transforms(void)
{
	SceneTree::flush_transform_notifications();
}

// ---------------------------------------------------------------------------
// VoltaireCApi: Cross-Platform Runtime Function Loader (passed to vltr_game_init)
// ---------------------------------------------------------------------------

VLTR_API VltrProc vltr_get_proc_address(const char* proc_name)
{
	if (!proc_name || proc_name[0] == '\0') {
		return nullptr;
	}
#define VLTR_PROC_ENTRY(m_sym) \
	if (strcmp(proc_name, #m_sym) == 0) { \
		return reinterpret_cast<VltrProc>(&m_sym); \
	}

	VLTR_PROC_ENTRY(vltr_abi_version)
	VLTR_PROC_ENTRY(vltr_get_proc_address)
	VLTR_PROC_ENTRY(vltr_log)
	VLTR_PROC_ENTRY(vltr_log_error)
	VLTR_PROC_ENTRY(vltr_time_seconds)
	VLTR_PROC_ENTRY(vltr_time_usec)
	VLTR_PROC_ENTRY(vltr_is_editor_preview)
	VLTR_PROC_ENTRY(vltr_quit)
	VLTR_PROC_ENTRY(vltr_root)
	VLTR_PROC_ENTRY(vltr_window_set_title)
	VLTR_PROC_ENTRY(vltr_window_get_size)
	VLTR_PROC_ENTRY(vltr_viewport_set_msaa_3d)
	VLTR_PROC_ENTRY(vltr_key_down)
	VLTR_PROC_ENTRY(vltr_mouse_down)
	VLTR_PROC_ENTRY(vltr_mouse_position)
	VLTR_PROC_ENTRY(vltr_node_set_key_callback)
	VLTR_PROC_ENTRY(vltr_node_set_mouse_callbacks)
	VLTR_PROC_ENTRY(vltr_node_is_valid)
	VLTR_PROC_ENTRY(vltr_node_create)
	VLTR_PROC_ENTRY(vltr_node_find)
	VLTR_PROC_ENTRY(vltr_node_get_parent)
	VLTR_PROC_ENTRY(vltr_node_get_child_count)
	VLTR_PROC_ENTRY(vltr_node_get_child)
	VLTR_PROC_ENTRY(vltr_node_add_child)
	VLTR_PROC_ENTRY(vltr_node_set_name)
	VLTR_PROC_ENTRY(vltr_node_get_name)
	VLTR_PROC_ENTRY(vltr_node_set_visible)
	VLTR_PROC_ENTRY(vltr_node_is_visible)
	VLTR_PROC_ENTRY(vltr_node_destroy)
	VLTR_PROC_ENTRY(vltr_node2d_create)
	VLTR_PROC_ENTRY(vltr_node2d_set_position)
	VLTR_PROC_ENTRY(vltr_node2d_get_position)
	VLTR_PROC_ENTRY(vltr_node2d_set_global_position)
	VLTR_PROC_ENTRY(vltr_node2d_get_global_position)
	VLTR_PROC_ENTRY(vltr_node2d_set_rotation)
	VLTR_PROC_ENTRY(vltr_node2d_get_rotation)
	VLTR_PROC_ENTRY(vltr_node2d_set_scale)
	VLTR_PROC_ENTRY(vltr_node2d_set_z_index)
	VLTR_PROC_ENTRY(vltr_node2d_set_draw_callback)
	VLTR_PROC_ENTRY(vltr_node2d_queue_redraw)
	VLTR_PROC_ENTRY(vltr_draw_rect)
	VLTR_PROC_ENTRY(vltr_draw_circle)
	VLTR_PROC_ENTRY(vltr_draw_line)
	VLTR_PROC_ENTRY(vltr_draw_text)
	VLTR_PROC_ENTRY(vltr_draw_texture_rect)
	VLTR_PROC_ENTRY(vltr_texture2d_load)
	VLTR_PROC_ENTRY(vltr_sprite2d_create)
	VLTR_PROC_ENTRY(vltr_body2d_create_box)
	VLTR_PROC_ENTRY(vltr_body2d_create_circle)
	VLTR_PROC_ENTRY(vltr_body2d_set_velocity)
	VLTR_PROC_ENTRY(vltr_body2d_get_velocity)
	VLTR_PROC_ENTRY(vltr_body2d_move_and_slide)
	VLTR_PROC_ENTRY(vltr_body2d_is_on_floor)
	VLTR_PROC_ENTRY(vltr_node3d_create)
	VLTR_PROC_ENTRY(vltr_node3d_set_position)
	VLTR_PROC_ENTRY(vltr_node3d_get_position)
	VLTR_PROC_ENTRY(vltr_node3d_set_global_position)
	VLTR_PROC_ENTRY(vltr_node3d_get_global_position)
	VLTR_PROC_ENTRY(vltr_node3d_set_rotation)
	VLTR_PROC_ENTRY(vltr_node3d_get_rotation)
	VLTR_PROC_ENTRY(vltr_node3d_set_scale)
	VLTR_PROC_ENTRY(vltr_node3d_look_at_from)
	VLTR_PROC_ENTRY(vltr_environment_create)
	VLTR_PROC_ENTRY(vltr_camera3d_create)
	VLTR_PROC_ENTRY(vltr_camera3d_set_current)
	VLTR_PROC_ENTRY(vltr_light3d_create_directional)
	VLTR_PROC_ENTRY(vltr_light3d_create_omni)
	VLTR_PROC_ENTRY(vltr_light3d_set_color_energy)
	VLTR_PROC_ENTRY(vltr_material3d_create)
	VLTR_PROC_ENTRY(vltr_material3d_set_albedo)
	VLTR_PROC_ENTRY(vltr_material3d_set_emission)
	VLTR_PROC_ENTRY(vltr_material3d_set_vertex_color)
	VLTR_PROC_ENTRY(vltr_node3d_set_material)
	VLTR_PROC_ENTRY(vltr_node3d_set_cast_shadows)
	VLTR_PROC_ENTRY(vltr_mesh3d_create_box)
	VLTR_PROC_ENTRY(vltr_mesh3d_create_sphere)
	VLTR_PROC_ENTRY(vltr_mesh3d_create_capsule)
	VLTR_PROC_ENTRY(vltr_multimesh3d_create_box)
	VLTR_PROC_ENTRY(vltr_multimesh3d_create_sphere)
	VLTR_PROC_ENTRY(vltr_multimesh3d_create_prism)
	VLTR_PROC_ENTRY(vltr_multimesh3d_set_visible_count)
	VLTR_PROC_ENTRY(vltr_multimesh3d_set_buffer)
	VLTR_PROC_ENTRY(vltr_body3d_create_box)
	VLTR_PROC_ENTRY(vltr_body3d_create_sphere)
	VLTR_PROC_ENTRY(vltr_body3d_create_capsule)
	VLTR_PROC_ENTRY(vltr_body3d_set_velocity)
	VLTR_PROC_ENTRY(vltr_body3d_get_velocity)
	VLTR_PROC_ENTRY(vltr_body3d_move_and_slide)
	VLTR_PROC_ENTRY(vltr_body3d_is_on_floor)
	VLTR_PROC_ENTRY(vltr_body3d_set_mass)
	VLTR_PROC_ENTRY(vltr_body3d_apply_impulse)
	VLTR_PROC_ENTRY(vltr_physics_flush_transforms)
#undef VLTR_PROC_ENTRY
	return nullptr;
}

} // extern "C"

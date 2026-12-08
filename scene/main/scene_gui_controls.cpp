/**************************************************************************/
/*  scene_gui_controls.cpp                                                */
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

// --- item_list.cpp ---

String ItemList::get_item_text(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), String());
	return items[p_idx].text;
}

Control::TextDirection ItemList::get_item_text_direction(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), TEXT_DIRECTION_INHERITED);
	return items[p_idx].text_direction;
}

String ItemList::get_item_language(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), "");
	return items[p_idx].language;
}

Node::AutoTranslateMode ItemList::get_item_auto_translate_mode(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), AUTO_TRANSLATE_MODE_INHERIT);
	return items[p_idx].auto_translate_mode;
}

void ItemList::set_item_tooltip_enabled(int p_idx, const bool p_enabled)
{
	if (p_idx < 0) {
		p_idx += get_item_count();
	}
	ERR_FAIL_INDEX(p_idx, items.size());
	if (items[p_idx].tooltip_enabled != p_enabled) {
		items.write[p_idx].tooltip_enabled = p_enabled;
		items.write[p_idx].accessibility_item_dirty = true;
		queue_accessibility_update();
	}
}

bool ItemList::is_item_tooltip_enabled(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].tooltip_enabled;
}

String ItemList::get_item_tooltip(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), String());
	return items[p_idx].tooltip;
}

Ref<Texture2D> ItemList::get_item_icon(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Ref<Texture2D>());

	return items[p_idx].icon;
}

bool ItemList::is_item_icon_transposed(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);

	return items[p_idx].icon_transposed;
}

Rect2 ItemList::get_item_icon_region(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Rect2());

	return items[p_idx].icon_region;
}

Color ItemList::get_item_icon_modulate(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Color());

	return items[p_idx].icon_modulate;
}

Color ItemList::get_item_custom_bg_color(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Color());

	return items[p_idx].custom_bg;
}

Color ItemList::get_item_custom_fg_color(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Color());

	return items[p_idx].custom_fg;
}

Rect2 ItemList::get_item_rect(int p_idx, bool p_expand) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Rect2());

	Rect2 ret = items[p_idx].rect_cache;
	if (p_expand && p_idx % current_columns == current_columns - 1) {
		int width = get_size().width - tc_panel_style->get_minimum_size().width;
		if (scroll_bar_v->is_visible()) {
			width -=
				scroll_bar_v->get_bound_minimum_size().width + tc_scroll_bar_h_separation;
		}
		ret.size.width = width - ret.position.x;
	}
	ret.position += tc_panel_style->get_offset();
	return ret;
}

void ItemList::set_item_selectable(int p_idx, bool p_selectable)
{
	if (p_idx < 0) {
		p_idx += get_item_count();
	}
	ERR_FAIL_INDEX(p_idx, items.size());

	items.write[p_idx].selectable = p_selectable;
	items.write[p_idx].accessibility_item_dirty = true;
	queue_accessibility_update();
}

bool ItemList::is_item_selectable(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].selectable;
}

bool ItemList::is_item_disabled(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].disabled;
}

bool ItemList::is_selected(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);

	return items[p_idx].selected;
}

int ItemList::get_current() const { return current; }

int ItemList::get_item_count() const { return items.size(); }

int ItemList::get_fixed_column_width() const { return fixed_column_width; }

bool ItemList::is_same_column_width() const { return same_column_width; }

int ItemList::get_max_text_lines() const { return max_text_lines; }

int ItemList::get_max_columns() const { return max_columns; }

ItemList::SelectMode ItemList::get_select_mode() const { return select_mode; }

ItemList::IconMode ItemList::get_icon_mode() const { return icon_mode; }

Size2i ItemList::get_fixed_icon_size() const { return fixed_icon_size; }

Size2 ItemList::Item::get_icon_size() const
{
	if (icon.is_null()) {
		return Size2();
	}

	Size2 size_result = Size2(icon_region.size).abs();
	if (icon_region.size.x == 0 || icon_region.size.y == 0) {
		size_result = icon->get_size();
	}

	if (icon_transposed) {
		Size2 size_tmp = size_result;
		size_result.x = size_tmp.y;
		size_result.y = size_tmp.x;
	}

	return size_result;
}

void ItemList::center_on_current(bool p_center_verically, bool p_center_horizontally)
{
	if (current < 0 || current >= items.size()) {
		return;
	}

	ERR_FAIL_COND_MSG(!p_center_verically && !p_center_horizontally,
		"At least one of the parameters must be true.");

	Rect2 r = items[current].rect_cache;

	if (p_center_verically) {
		int from_v = scroll_bar_v->get_value();
		int to_v = from_v + scroll_bar_v->get_page();
		int item_center_y = r.position.y + r.size.y / 2;
		int viewport_center_y = (from_v + to_v) / 2;

		int offset_y = item_center_y - viewport_center_y;
		scroll_bar_v->set_value(scroll_bar_v->get_value() + offset_y);
	}

	if (p_center_horizontally) {
		int from_h = scroll_bar_h->get_value();
		int to_h = from_h + scroll_bar_h->get_page();
		int item_center_x = r.position.x + r.size.x / 2;
		int viewport_center_x = (from_h + to_h) / 2;

		int offset_x = item_center_x - viewport_center_x;
		scroll_bar_h->set_value(scroll_bar_h->get_value() + offset_x);
	}
}

static Rect2 _adjust_to_max_size(Size2 p_size, Size2 p_max_size)
{
	Size2 size = p_max_size;
	int tex_width = p_size.width * size.height / p_size.height;
	int tex_height = size.height;

	if (tex_width > size.width) {
		tex_width = size.width;
		tex_height = p_size.height * tex_width / p_size.width;
	}

	int ofs_x = (size.width - tex_width) / 2;
	int ofs_y = (size.height - tex_height) / 2;

	return Rect2(ofs_x, ofs_y, tex_width, tex_height);
}

RID ItemList::get_focused_accessibility_element() const
{
	if (current == -1) {
		return get_accessibility_element();
	}
	else {
		const Item& item = items[current];
		return item.accessibility_item_element;
	}
}

int ItemList::get_item_at_position(const Point2& p_pos, bool p_exact) const
{
	Vector2 pos = p_pos;
	pos -= tc_panel_style->get_offset();
	pos.y += scroll_bar_v->get_value();
	pos.x += scroll_bar_h->get_value();

	if (is_layout_rtl()) {
		pos.x = get_size().width - pos.x - scroll_bar_h->get_value() -
				tc_panel_style->get_margin(SIDE_LEFT) -
				tc_panel_style->get_margin(SIDE_RIGHT);
	}

	int closest = -1;
	int closest_dist = 0x7FFFFFFF;

	for (int i = 0; i < items.size(); i++) {
		Rect2 rc = items[i].rect_cache;

		if (i % current_columns ==
			current_columns -
				1) { // Make sure you can still select the last item when clicking past the column.
			if (is_layout_rtl()) {
				rc.size.width = get_size().width - scroll_bar_h->get_value() + rc.position.x;
			}
			else {
				rc.size.width = get_size().width + scroll_bar_h->get_value() - rc.position.x;
			}
		}

		if (rc.size.x < 0) {
			continue; // Skip negative item sizes, because they are off screen.
		}

		if (rc.has_point(pos)) {
			closest = i;

			break;
		}

		float dist = rc.distance_to(pos);
		if (!p_exact && dist < closest_dist) {
			closest = i;
			closest_dist = dist;
		}
	}

	return closest;
}

bool ItemList::is_pos_at_end_of_items(const Point2& p_pos) const
{
	if (items.is_empty()) {
		return true;
	}

	Vector2 pos = p_pos;
	pos -= tc_panel_style->get_offset();
	pos.y += scroll_bar_v->get_value();

	if (is_layout_rtl()) {
		pos.x = get_size().width - pos.x;
	}

	Rect2 endrect = items[items.size() - 1].rect_cache;
	return (pos.y > endrect.position.y + endrect.size.y);
}

Node::AutoTranslateMode ItemList::get_tooltip_auto_translate_mode_at(const Point2& p_at) const
{
	int closest = get_item_at_position(p_at, true);
	if (closest != -1) {
		return items[closest].auto_translate_mode;
	}
	return Control::get_tooltip_auto_translate_mode_at(p_at);
}

void ItemList::set_allow_rmb_select(bool p_allow) { allow_rmb_select = p_allow; }

bool ItemList::get_allow_rmb_select() const { return allow_rmb_select; }

void ItemList::set_allow_reselect(bool p_allow) { allow_reselect = p_allow; }

bool ItemList::get_allow_reselect() const { return allow_reselect; }

void ItemList::set_allow_search(bool p_allow) { allow_search = p_allow; }

bool ItemList::get_allow_search() const { return allow_search; }

real_t ItemList::get_icon_scale() const { return icon_scale; }

Vector<int> ItemList::get_selected_items()
{
	Vector<int> selected;
	for (int i = 0; i < items.size(); i++) {
		if (items[i].selected) {
			selected.push_back(i);
			if (select_mode == SELECT_SINGLE) {
				break;
			}
		}
	}
	return selected;
}

bool ItemList::is_anything_selected()
{
	for (int i = 0; i < items.size(); i++) {
		if (items[i].selected) {
			return true;
		}
	}

	return false;
}

Size2 ItemList::get_minimum_size() const
{
	Size2 min_size;
	if (auto_width) {
		min_size.x = auto_width_value;
	}

	if (auto_height) {
		min_size.y = auto_height_value;
	}
	return min_size;
}

void ItemList::set_autoscroll_to_bottom(const bool p_enable) { do_autoscroll_to_bottom = p_enable; }

bool ItemList::has_auto_width() const { return auto_width; }

bool ItemList::has_auto_height() const { return auto_height; }

TextServer::OverrunBehavior ItemList::get_text_overrun_behavior() const
{
	return text_overrun_behavior;
}

bool ItemList::has_wraparound_items() const { return wraparound_items; }

ItemList::ScrollHintMode ItemList::get_scroll_hint_mode() const { return scroll_hint_mode; }

bool ItemList::is_scroll_hint_tiled() { return tile_scroll_hint; }

ItemList::~ItemList() {}

void ItemList::set_item_icon(int p_idx, const Ref<Texture2D>& p_icon) {}

void ItemList::deselect_all() {}

void ItemList::set_scroll_hint_mode(ItemList::ScrollHintMode) {}

void ItemList::set_fixed_column_width(int) {}

void ItemList::set_fixed_icon_size(Vector2i const&) {}

void ItemList::select(int, bool) {}

void ItemList::set_current(int) {}

void ItemList::ensure_current_is_visible() {}

void ItemList::clear() {}

int ItemList::add_item(String const&, Ref<Texture2D> const&, bool) {}

void ItemList::set_icon_scale(float) {}

ItemList::ItemList() {}

// --- texture_rect.cpp ---

Size2 TextureRect::get_minimum_size() const
{
	if (texture.is_valid()) {
		switch (expand_mode) {
		case EXPAND_KEEP_SIZE: {
			return texture->get_size();
		} break;
		case EXPAND_IGNORE_SIZE: {
			return Size2();
		} break;
		case EXPAND_FIT_WIDTH: {
			return Size2(get_size().y, 0);
		} break;
		case EXPAND_FIT_WIDTH_PROPORTIONAL: {
			real_t ratio = real_t(texture->get_width()) / texture->get_height();
			return Size2(get_size().y * ratio, 0);
		} break;
		case EXPAND_FIT_HEIGHT: {
			return Size2(0, get_size().x);
		} break;
		case EXPAND_FIT_HEIGHT_PROPORTIONAL: {
			real_t ratio = real_t(texture->get_height()) / texture->get_width();
			return Size2(0, get_size().x * ratio);
		} break;
		}
	}
	return Size2();
}

PackedStringArray TextureRect::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();

	if (stretch_mode == STRETCH_TILE) {
		Ref<AtlasTexture> at = texture;
		while (at.is_valid() && !at->is_animated()) {
			if (at->get_margin() != Rect2()) {
				warnings.push_back(vformat(RTR("STRETCH_TILE mode is not supported for an "
											   "AtlasTexture with non-zero margin.")));
				break;
			}
			at = at->get_atlas();
		}
	}

	return warnings;
}

Ref<Texture2D> TextureRect::get_texture() const { return texture; }

TextureRect::ExpandMode TextureRect::get_expand_mode() const { return expand_mode; }

void TextureRect::set_expand_mode(ExpandMode p_mode) {}

TextureRect::StretchMode TextureRect::get_stretch_mode() const { return stretch_mode; }

bool TextureRect::is_flipped_h() const { return hflip; }

bool TextureRect::is_flipped_v() const { return vflip; }

TextureRect::TextureRect() { set_mouse_filter(MOUSE_FILTER_PASS); }

TextureRect::~TextureRect() {}

void TextureRect::set_texture(const Ref<Texture2D>& p_tex) {}

void TextureRect::set_stretch_mode(StretchMode p_mode) {}

// --- nine_patch_rect.cpp ---

void NinePatchRect::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		if (texture.is_null()) {
			return;
		}

		Rect2 rect = Rect2(Point2(), get_size());
		Rect2 src_rect = region_rect;

		texture->get_rect_region(rect, src_rect, rect, src_rect);

		RID ci = get_canvas_item();
		Renderer::canvas_item_add_nine_patch(ci, rect, src_rect,
			texture->get_scaled_rid(), Vector2(margin[SIDE_LEFT], margin[SIDE_TOP]),
			Vector2(margin[SIDE_RIGHT], margin[SIDE_BOTTOM]), RSE::NinePatchAxisMode(axis_h),
			RSE::NinePatchAxisMode(axis_v), draw_center);
	} break;
	}
}

Size2 NinePatchRect::get_minimum_size() const
{
	return Size2(margin[SIDE_LEFT] + margin[SIDE_RIGHT], margin[SIDE_TOP] + margin[SIDE_BOTTOM]);
}

Ref<Texture2D> NinePatchRect::get_texture() const { return texture; }

int NinePatchRect::get_patch_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0);
	return margin[p_side];
}

void NinePatchRect::set_region_rect(const Rect2& p_region_rect)
{
	if (region_rect == p_region_rect) {
		return;
	}

	region_rect = p_region_rect;

	item_rect_changed();
}

Rect2 NinePatchRect::get_region_rect() const { return region_rect; }

bool NinePatchRect::is_draw_center_enabled() const { return draw_center; }

NinePatchRect::AxisStretchMode NinePatchRect::get_h_axis_stretch_mode() const { return axis_h; }

NinePatchRect::AxisStretchMode NinePatchRect::get_v_axis_stretch_mode() const { return axis_v; }

NinePatchRect::NinePatchRect() { set_mouse_filter(MOUSE_FILTER_IGNORE); }

NinePatchRect::~NinePatchRect() {}

// --- reference_rect.cpp ---

void ReferenceRect::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		if (!is_inside_tree()) {
			return;
		}
		if (Engine::is_editor_hint() || !editor_only) {
			draw_rect(Rect2(Point2(), get_size()), border_color, false, border_width);
		}
	} break;
	}
}

Color ReferenceRect::get_border_color() const { return border_color; }

float ReferenceRect::get_border_width() const { return border_width; }

bool ReferenceRect::get_editor_only() const { return editor_only; }

// --- video_stream_player.cpp ---

class VideoStreamPlayer : public Control
{
	Ref<VideoStreamPlayback> playback;
	Ref<VideoStream> stream;

	int sp_get_channel_count() const;
	bool mix(AudioFrame* p_buffer, int p_frames);

	Ref<Texture2D> texture;
	Size2 texture_size;
	void texture_changed(const Ref<Texture2D>& p_texture);

	AudioRBResampler resampler;
	Vector<AudioFrame> mix_buffer;
	int wait_resampler = 0;
	int wait_resampler_limit = 2;

	bool paused = false;
	bool paused_from_tree = false;
	bool autoplay = false;
	float volume = 1.0;
	float speed_scale = 1.0;
	bool expand = false;
	bool loop = false;
	bool first_frame = false;
	int buffering_ms = 500;
	int audio_track = 0;
	int bus_index = 0;

	String bus;

	void _mix_audio();
	static int _audio_mix_callback(void* p_udata, const float* p_data, int p_frames);
	static void _mix_audios(void* p_self);

protected:
	void _notification(int p_notification);
	VOLTAIRE_NOTIFICATION(VideoStreamPlayer, Control)

public:
	Size2 get_minimum_size() const override;
	void set_expand(bool p_expand);
	bool has_expand() const;

	Ref<Texture2D> get_video_texture() const;

	void set_stream(const Ref<VideoStream>& p_stream);
	Ref<VideoStream> get_stream() const;

	void play();
	void stop();
	bool is_playing() const;

	void set_loop(bool p_loop);
	bool has_loop() const;

	void set_paused(bool p_paused);
	bool is_paused() const;

	void set_volume(float p_vol);
	float get_volume() const;

	void set_volume_db(float p_db);
	float get_volume_db() const;

	void set_speed_scale(float p_speed_scale);
	float get_speed_scale() const;

	String get_stream_name() const;
	double get_stream_length() const;
	double get_stream_position() const;
	void set_stream_position(double p_position);

	void set_autoplay(bool p_enable);
	bool has_autoplay() const;

	void set_audio_track(int p_track);
	int get_audio_track() const;

	void set_buffering_msec(int p_msec);
	int get_buffering_msec() const;

	void set_bus(const String& p_bus);
	String get_bus() const;

	~VideoStreamPlayer();
};

class VirtualJoystick : public Control
{
public:
	enum JoystickMode
	{
		JOYSTICK_FIXED,
		JOYSTICK_DYNAMIC,
		JOYSTICK_FOLLOWING,
	};

	enum VisibilityMode
	{
		VISIBILITY_ALWAYS,
		VISIBILITY_WHEN_TOUCHED,
	};

private:
	JoystickMode joystick_mode = JOYSTICK_FIXED;
	float joystick_size = 100.0f;
	float tip_size = 50.0f;
	float deadzone_ratio = 0.0f;
	float clampzone_ratio = 1.0f;
	Vector2 initial_offset_ratio = Vector2(0.5, 0.5);
	String action_left = "ui_left";
	String action_right = "ui_right";
	String action_up = "ui_up";
	String action_down = "ui_down";
	VisibilityMode visibility = VISIBILITY_ALWAYS;

		Ref<StyleBox> tc_normal_joystick;
		Ref<StyleBox> tc_normal_tip;
		Ref<StyleBox> tc_pressed_joystick;
		Ref<StyleBox> tc_pressed_tip;

	bool is_pressed = false;
	bool has_input = false;
	bool has_moved = false;
	Vector2 raw_input_vector;
	Vector2 input_vector;
	bool is_flick_canceled = false;
	int touch_index = -1;

	Vector2 joystick_pos;
	Vector2 tip_pos;

	void _update_joystick(const Vector2& p_pos);
	void _handle_input_actions();
	void _reset();

protected:
	virtual void gui_input(const InputEvent& p_event);
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(VirtualJoystick, Control)

public:
	Vector2 get_joystick_position() const;

	void set_joystick_mode(JoystickMode p_mode);
	JoystickMode get_joystick_mode() const;

	void set_joystick_size(float p_size);
	float get_joystick_size() const;

	void set_tip_size(float p_size);
	float get_tip_size() const;

	void set_deadzone_ratio(float p_ratio);
	float get_deadzone_ratio() const;

	void set_clampzone_ratio(float p_ratio);
	float get_clampzone_ratio() const;

	void set_initial_offset_ratio(const Vector2& p_ratio);
	Vector2 get_initial_offset_ratio() const;

	void set_action_left(const String& p_action);
	String get_action_left() const;
	void set_action_right(const String& p_action);
	String get_action_right() const;
	void set_action_up(const String& p_action);
	String get_action_up() const;
	void set_action_down(const String& p_action);
	String get_action_down() const;

	void set_visibility_mode(VisibilityMode p_mode);
	VisibilityMode get_visibility_mode() const;
};

int VideoStreamPlayer::sp_get_channel_count() const
{
	if (playback.is_null()) {
		return 0;
	}

	return playback->get_channels();
}

bool VideoStreamPlayer::mix(AudioFrame* p_buffer, int p_frames)
{
	// Check the amount resampler can really handle.
	// If it cannot, wait "wait_resampler_phase_limit" times.
	// This mechanism contributes to smoother pause/unpause operation.
	if (p_frames <= resampler.get_num_of_ready_frames() || wait_resampler_limit <= wait_resampler) {
		wait_resampler = 0;
		return resampler.mix(p_buffer, p_frames);
	}
	wait_resampler++;
	return false;
}

// Called from main thread (e.g. VideoStreamPlayback::update).
int VideoStreamPlayer::_audio_mix_callback(void* p_udata, const float* p_data, int p_frames)
{
	ERR_FAIL_NULL_V(p_udata, 0);
	ERR_FAIL_NULL_V(p_data, 0);

	VideoStreamPlayer* vp = static_cast<VideoStreamPlayer*>(p_udata);

	int todo = MIN(vp->resampler.get_writer_space(), p_frames);

	float* wb = vp->resampler.get_write_buffer();
	int c = vp->resampler.get_channel_count();

	for (int i = 0; i < todo * c; i++) {
		wb[i] = p_data[i];
	}
	vp->resampler.write(todo);

	return todo;
}

void VideoStreamPlayer::_mix_audios(void* p_self)
{
	ERR_FAIL_NULL(p_self);
	static_cast<VideoStreamPlayer*>(p_self)->_mix_audio();
}

// Called from audio thread
void VideoStreamPlayer::_mix_audio()
{
	if (stream.is_null()) {
		return;
	}
	if (playback.is_null() || !playback->is_playing() || playback->is_paused()) {
		return;
	}

	AudioFrame* buffer = mix_buffer.ptrw();
	int buffer_size = mix_buffer.size();

	// Resample
	if (!mix(buffer, buffer_size)) {
		return;
	}

	AudioFrame vol = AudioFrame(volume, volume);

	int cc = AudioServer::get_channel_count();

	if (cc == 1) {
		AudioFrame* target =
			AudioServer::thread_get_channel_mix_buffer(bus_index, 0);
		ERR_FAIL_NULL(target);

		for (int j = 0; j < buffer_size; j++) {
			target[j] += buffer[j] * vol;
		}

	}
	else {
		AudioFrame* targets[4];

		for (int k = 0; k < cc; k++) {
			targets[k] = AudioServer::thread_get_channel_mix_buffer(bus_index, k);
			ERR_FAIL_NULL(targets[k]);
		}

		for (int j = 0; j < buffer_size; j++) {
			AudioFrame frame = buffer[j] * vol;
			for (int k = 0; k < cc; k++) {
				targets[k][j] += frame;
			}
		}
	}
}

Size2 VideoStreamPlayer::get_minimum_size() const
{
	if (!expand && texture.is_valid()) {
		return texture_size;
	}
	else {
		return Size2();
	}
}

bool VideoStreamPlayer::has_expand() const { return expand; }

void VideoStreamPlayer::set_loop(bool p_loop) { loop = p_loop; }

bool VideoStreamPlayer::has_loop() const { return loop; }

Ref<VideoStream> VideoStreamPlayer::get_stream() const { return stream; }

void VideoStreamPlayer::play()
{
	ERR_FAIL_COND(!is_inside_tree());
	if (playback.is_null()) {
		return;
	}
	playback->play();
	set_process_internal(true);
	first_frame = true;

	if (!can_process()) {
		_notification(NOTIFICATION_PAUSED);
	}
}

void VideoStreamPlayer::stop()
{
	if (!is_inside_tree()) {
		return;
	}
	if (playback.is_null()) {
		return;
	}

	playback->stop();
	resampler.flush();
	set_process_internal(false);
}

bool VideoStreamPlayer::is_playing() const
{
	if (playback.is_null()) {
		return false;
	}

	return playback->is_playing();
}

void VideoStreamPlayer::set_paused(bool p_paused)
{
	if (paused == p_paused) {
		return;
	}

	paused = p_paused;
	if (!p_paused && !can_process()) {
		paused_from_tree = true;
		return;
	}
	else if (p_paused && paused_from_tree) {
		paused_from_tree = false;
		return;
	}

	if (playback.is_valid()) {
		playback->set_paused(p_paused);
		set_process_internal(!p_paused);
	}
}

bool VideoStreamPlayer::is_paused() const { return paused; }

void VideoStreamPlayer::set_buffering_msec(int p_msec) { buffering_ms = p_msec; }

int VideoStreamPlayer::get_buffering_msec() const { return buffering_ms; }

void VideoStreamPlayer::set_audio_track(int p_track)
{
	audio_track = p_track;
	if (stream.is_valid()) {
		stream->set_audio_track(audio_track);
	}
	if (playback.is_valid()) {
		playback->set_audio_track(audio_track);
	}
}

int VideoStreamPlayer::get_audio_track() const { return audio_track; }

void VideoStreamPlayer::set_volume(float p_vol) { volume = p_vol; }

float VideoStreamPlayer::get_volume() const { return volume; }

void VideoStreamPlayer::set_volume_db(float p_db)
{
	if (p_db < -79) {
		set_volume(0);
	}
	else {
		set_volume(Math::db_to_linear(p_db));
	}
}

float VideoStreamPlayer::get_volume_db() const
{
	if (volume == 0) {
		return -80;
	}
	else {
		return Math::linear_to_db(volume);
	}
}

void VideoStreamPlayer::set_speed_scale(float p_speed_scale)
{
	ERR_FAIL_COND(p_speed_scale < 0.0);
	speed_scale = p_speed_scale;
}

float VideoStreamPlayer::get_speed_scale() const { return speed_scale; }

String VideoStreamPlayer::get_stream_name() const
{
	if (stream.is_null()) {
		return "<No Stream>";
	}
	return stream->get_name();
}

double VideoStreamPlayer::get_stream_length() const
{
	if (playback.is_null()) {
		return 0;
	}
	return playback->get_length();
}

double VideoStreamPlayer::get_stream_position() const
{
	if (playback.is_null()) {
		return 0;
	}
	return playback->get_playback_position();
}

void VideoStreamPlayer::set_stream_position(double p_position)
{
	if (playback.is_valid()) {
		resampler.flush();
		playback->seek(p_position);
		first_frame = true;
	}
}

Ref<Texture2D> VideoStreamPlayer::get_video_texture() const
{
	if (playback.is_valid()) {
		return playback->get_texture();
	}

	return Ref<Texture2D>();
}

void VideoStreamPlayer::set_autoplay(bool p_enable) { autoplay = p_enable; }

bool VideoStreamPlayer::has_autoplay() const { return autoplay; }

void VideoStreamPlayer::set_bus(const String& p_bus)
{
	// If audio is active, must lock this.
	AudioServer::lock();
	bus = p_bus;
	AudioServer::unlock();
}

String VideoStreamPlayer::get_bus() const
{
	for (int i = 0; i < AudioServer::get_bus_count(); i++) {
		if (AudioServer::get_bus_name(i) == bus) {
			return bus;
		}
	}
	return SceneString(Master);
}

VideoStreamPlayer::~VideoStreamPlayer()
{
	// Not necessary here, but make in consistent with other "stream_player" classes.
	resampler.clear();
}

void VideoStreamPlayer::_notification(int) {}

// --- virtual_joystick.cpp ---

void VirtualJoystick::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		if (!Engine::is_editor_hint() && visibility == VISIBILITY_WHEN_TOUCHED &&
			!is_pressed) {
			return;
		}

		Rect2 rect_joystick = Rect2(joystick_pos - Vector2(0.5, 0.5) * joystick_size,
			Vector2(joystick_size, joystick_size));
		draw_style_box(
			is_pressed ? tc_pressed_joystick.ptr() : tc_normal_joystick.ptr(),
			rect_joystick);

		Rect2 rect_tip = Rect2(tip_pos - Vector2(0.5, 0.5) * tip_size, Vector2(tip_size, tip_size));
		draw_style_box(
			is_pressed ? tc_pressed_tip.ptr() : tc_normal_tip.ptr(), rect_tip);
	} break;

	case NOTIFICATION_ENTER_TREE: {
		joystick_pos = get_size() * initial_offset_ratio;
		tip_pos = joystick_pos;
	} break;

	case NOTIFICATION_RESIZED: {
		_reset();
	} break;
	}
}

void VirtualJoystick::_reset() {}

void VirtualJoystick::_handle_input_actions()
{
	if (input_vector.x >= 0.0f && Input::is_action_pressed(action_left)) {
		Input::action_release(action_left);
	}
	if (input_vector.x <= 0.0f && Input::is_action_pressed(action_right)) {
		Input::action_release(action_right);
	}
	if (input_vector.y >= 0.0f && Input::is_action_pressed(action_up)) {
		Input::action_release(action_up);
	}
	if (input_vector.y <= 0.0f && Input::is_action_pressed(action_down)) {
		Input::action_release(action_down);
	}

	if (input_vector.x < 0.0f) {
		Input::action_press(action_left, -input_vector.x);
	}
	else if (input_vector.x > 0.0f) {
		Input::action_press(action_right, input_vector.x);
	}
	if (input_vector.y < 0.0f) {
		Input::action_press(action_up, -input_vector.y);
	}
	else if (input_vector.y > 0.0f) {
		Input::action_press(action_down, input_vector.y);
	}
}

Vector2 VirtualJoystick::get_joystick_position() const { return joystick_pos; }

void VirtualJoystick::set_joystick_size(float p_size)
{
	if (joystick_size == p_size) {
		return;
	}
	joystick_size = p_size;
	_reset();
}

float VirtualJoystick::get_joystick_size() const { return joystick_size; }

void VirtualJoystick::set_tip_size(float p_size)
{
	if (tip_size == p_size) {
		return;
	}
	tip_size = p_size;
	_reset();
}

float VirtualJoystick::get_tip_size() const { return tip_size; }

float VirtualJoystick::get_deadzone_ratio() const { return deadzone_ratio; }

float VirtualJoystick::get_clampzone_ratio() const { return clampzone_ratio; }

void VirtualJoystick::set_initial_offset_ratio(const Vector2& p_ratio)
{
	if (initial_offset_ratio == p_ratio) {
		return;
	}
	initial_offset_ratio = p_ratio;
	_reset();
}

Vector2 VirtualJoystick::get_initial_offset_ratio() const { return initial_offset_ratio; }

void VirtualJoystick::set_joystick_mode(JoystickMode p_mode) { joystick_mode = p_mode; }

VirtualJoystick::JoystickMode VirtualJoystick::get_joystick_mode() const { return joystick_mode; }

void VirtualJoystick::set_action_left(const String& p_action) { action_left = p_action; }

String VirtualJoystick::get_action_left() const { return action_left; }

void VirtualJoystick::set_action_right(const String& p_action) { action_right = p_action; }

String VirtualJoystick::get_action_right() const { return action_right; }

void VirtualJoystick::set_action_up(const String& p_action) { action_up = p_action; }

String VirtualJoystick::get_action_up() const { return action_up; }

void VirtualJoystick::set_action_down(const String& p_action) { action_down = p_action; }

String VirtualJoystick::get_action_down() const { return action_down; }

void VirtualJoystick::set_visibility_mode(VisibilityMode p_mode) { visibility = p_mode; }

VirtualJoystick::VisibilityMode VirtualJoystick::get_visibility_mode() const { return visibility; }

#include "core/version_generated.gen.h"
#include "servers/display/display_server.h"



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

Rect2i _merge_or_copy_rect(const Rect2i& p_a, const Rect2i& p_b)
{
	if (!p_a.has_area()) {
		return p_b;
	}
	else {
		return p_a.merge(p_b);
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
			// Nothing.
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
		std::get<0>(ifx) += p_delta_time;

		if (it->type == ITEM_SHAKE) {
			bool cycle = (std::get<0>(ifx) > (1.0f / std::get<3>(ifx)));
			if (cycle) {
				std::get<0>(ifx) -= (1.0f / std::get<3>(ifx));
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
					Ref<FontVariation> fc = fontitem->font;
					if (fc.is_valid()) {
						fc->set_base_font(tc_normal_font);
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
					Ref<FontVariation> fc = fontitem->font;
					if (fc.is_valid()) {
						fc->set_base_font(tc_bold_font);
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
					Ref<FontVariation> fc = fontitem->font;
					if (fc.is_valid()) {
						fc->set_base_font(tc_italics_font);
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
					Ref<FontVariation> fc = fontitem->font;
					if (fc.is_valid()) {
						fc->set_base_font(tc_bold_italics_font);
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
					Ref<FontVariation> fc = fontitem->font;
					if (fc.is_valid()) {
						fc->set_base_font(tc_mono_font);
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
		// custom width
		ret.width = p_width;
		if (p_height > 0) {
			// custom height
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
			// custom height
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
		return txt; // Empty.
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

// --- rich_text_label.compat.inc ---

#ifndef DISABLE_DEPRECATED

void RichTextLabel::_push_font_bind_compat_79053(const Ref<Font>& p_font, int p_size)
{
	push_font(p_font, p_size);
}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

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

void TextEdit::_selection_changed(int p_caret) {}

void TextEdit::set_text_direction(TextDirection p_text_direction) {}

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
		std::get<0>(current_op) = carets;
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

	std::get<1>(undo_stack.back()->get()) = carets;
	if (std::get<10>(undo_stack.back()->get())) {
		std::get<10>(undo_stack.back()->get()) = false;
		return;
	}

	std::get<11>(undo_stack.back()->get()) = true;
}

bool TextEdit::has_undo() const
{
	if (undo_stack_pos == nullptr) {
		int pending = std::get<2>(current_op) == TEXT_OP_NONE ? 0 : 1;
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

	std::get<9>(current_op) = std::get<8>(op);
	if (std::get<11>(undo_stack_pos->get())) {
		// This was part of a complex operation, undo until the chain forward at the start of the
		// complex operation.
		while (true) {
			ERR_BREAK(!undo_stack_pos->prev());
			undo_stack_pos = undo_stack_pos->prev();
			op = undo_stack_pos->get();
			_do_text_op(op, true);
			std::get<9>(current_op) = std::get<8>(op);
			if (std::get<10>(undo_stack_pos->get())) {
				break;
			}
		}
	}

	_update_scrollbars();
	bool dirty_carets = get_caret_count() != std::get<0>(undo_stack_pos->get()).size();
	if (!dirty_carets) {
		for (int i = 0; i < get_caret_count(); i++) {
			if (std::get<9>(carets[i]) != std::get<9>(std::get<0>(undo_stack_pos->get())[i]) ||
				std::get<10>(carets[i]) != std::get<10>(std::get<0>(undo_stack_pos->get())[i])) {
				dirty_carets = true;
				break;
			}
		}
	}

	carets = std::get<0>(undo_stack_pos->get());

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
		return; // Nothing to do.
	}

	deselect();

	TextOperation op = undo_stack_pos->get();
	_do_text_op(op, false);
	std::get<9>(current_op) = std::get<9>(op);
	if (std::get<10>(undo_stack_pos->get())) {
		// This was part of a complex operation, redo until the chain backward at the end of the
		// complex operation.
		while (true) {
			ERR_BREAK(!undo_stack_pos->next());
			undo_stack_pos = undo_stack_pos->next();
			op = undo_stack_pos->get();
			_do_text_op(op, false);
			std::get<9>(current_op) = std::get<9>(op);
			if (std::get<11>(undo_stack_pos->get())) {
				break;
			}
		}
	}

	_update_scrollbars();
	bool dirty_carets = get_caret_count() != std::get<1>(undo_stack_pos->get()).size();
	if (!dirty_carets) {
		for (int i = 0; i < get_caret_count(); i++) {
			if (std::get<9>(carets[i]) != std::get<9>(std::get<1>(undo_stack_pos->get())[i]) ||
				std::get<10>(carets[i]) != std::get<10>(std::get<1>(undo_stack_pos->get())[i])) {
				dirty_carets = true;
				break;
			}
		}
	}

	carets = std::get<1>(undo_stack_pos->get());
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
	std::get<2>(current_op) = TEXT_OP_NONE;
	undo_stack_pos = nullptr;
	undo_stack.clear();
}

bool TextEdit::is_insert_text_operation() const
{
	return (std::get<2>(current_op) == TEXT_OP_INSERT ||
			current_action == EditAction::ACTION_TYPING);
}

void TextEdit::tag_saved_version() { saved_version = get_version(); }

uint32_t TextEdit::get_version() const { return std::get<9>(current_op); }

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
			has_selection(i) || std::get<8>(carets[i]) != std::get<3>(carets[i]);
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
		std::get<8>(carets.write[new_caret_index]) = std::get<8>(carets[i]);
		std::get<3>(carets.write[new_caret_index]) =
			std::get<3>(carets[i]);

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
			std::get<8>(carets.write[new_caret_index]) = std::get<8>(carets[i]);
			std::get<3>(carets.write[new_caret_index]) =
				std::get<3>(carets[i]);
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
	return std::get<7>(carets[p_caret]);
}

Point2 TextEdit::get_caret_draw_pos(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), Point2(0, 0));
	return std::get<6>(carets[p_caret]);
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
	std::get<9>(carets.write[p_caret]) = p_line;

	int n_col;
	if (p_wrap_index >= 0) {
		// Keep caret in same visual x position it was at previously.
		n_col = _get_char_pos_for_line(std::get<8>(carets[p_caret]), p_line, p_wrap_index);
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
	std::get<10>(carets.write[p_caret]) = n_col;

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
	return std::get<9>(carets[p_caret]);
}

void TextEdit::set_caret_column(int p_column, bool p_adjust_viewport, int p_caret)
{
	ERR_FAIL_INDEX(p_caret, carets.size());

	p_column = CLAMP(p_column, 0, get_line(get_caret_line(p_caret)).length());

	bool caret_moved = get_caret_column(p_caret) != p_column;
	std::get<10>(carets.write[p_caret]) = p_column;

	std::get<8>(carets.write[p_caret]) = _get_column_x_offset_for_line(
		get_caret_column(p_caret), get_caret_line(p_caret), get_caret_column(p_caret));

	if (!has_selection(p_caret)) {
		// Set the selection origin last fit x to be the same, so we can tell if there was a
		// selection.
		std::get<3>(carets.write[p_caret]) = std::get<8>(carets[p_caret]);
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
	return std::get<10>(carets[p_caret]);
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
		return std::get<0>(carets[p_caret]);
	}
	for (int i = 0; i < carets.size(); i++) {
		if (std::get<0>(carets[i])) {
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
	std::get<1>(carets.write[p_caret]) = p_line;

	int n_col;
	if (p_wrap_index >= 0) {
		// Keep selection origin in same visual x position it was at previously.
		n_col = _get_char_pos_for_line(
			std::get<3>(carets[p_caret]), p_line, p_wrap_index);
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
	std::get<2>(carets.write[p_caret]) = n_col;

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

	std::get<2>(carets.write[p_caret]) = p_column;

	std::get<3>(carets.write[p_caret]) =
		_get_column_x_offset_for_line(get_selection_origin_column(p_caret),
			get_selection_origin_line(p_caret), get_selection_origin_column(p_caret));

	// Unselect if the selection origin moved to the caret.
	if (has_selection(p_caret) && get_caret_line(p_caret) == get_selection_origin_line(p_caret) &&
		get_caret_column(p_caret) == get_selection_origin_column(p_caret)) {
		deselect(p_caret);
	}

	if (get_selection_mode() == SELECTION_MODE_NONE ||
		get_selection_mode() == SELECTION_MODE_SHIFT) {
		std::get<4>(carets.write[p_caret]) = p_column;
		std::get<5>(carets.write[p_caret]) = p_column;
	}

	if (selection_moved && has_selection(p_caret)) {
		_selection_changed(p_caret);
	}
}

int TextEdit::get_selection_origin_line(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), -1);
	return std::get<1>(carets[p_caret]);
}

int TextEdit::get_selection_origin_column(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), -1);
	return std::get<2>(carets[p_caret]);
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
		return std::get<9>(carets[p_caret]);
	}
	return MIN(std::get<1>(carets[p_caret]), std::get<9>(carets[p_caret]));
}

int TextEdit::get_selection_from_column(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), -1);
	if (!has_selection(p_caret)) {
		return std::get<10>(carets[p_caret]);
	}
	if (std::get<1>(carets[p_caret]) < std::get<9>(carets[p_caret])) {
		return std::get<2>(carets[p_caret]);
	}
	else if (std::get<1>(carets[p_caret]) > std::get<9>(carets[p_caret])) {
		return std::get<10>(carets[p_caret]);
	}
	else {
		return MIN(std::get<2>(carets[p_caret]), std::get<10>(carets[p_caret]));
	}
}

int TextEdit::get_selection_to_line(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), -1);
	if (!has_selection(p_caret)) {
		return std::get<9>(carets[p_caret]);
	}
	return MAX(std::get<1>(carets[p_caret]), std::get<9>(carets[p_caret]));
}

int TextEdit::get_selection_to_column(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), -1);
	if (!has_selection(p_caret)) {
		return std::get<10>(carets[p_caret]);
	}
	if (std::get<1>(carets[p_caret]) < std::get<9>(carets[p_caret])) {
		return std::get<10>(carets[p_caret]);
	}
	else if (std::get<1>(carets[p_caret]) > std::get<9>(carets[p_caret])) {
		return std::get<2>(carets[p_caret]);
	}
	else {
		return MAX(std::get<2>(carets[p_caret]), std::get<10>(carets[p_caret]));
	}
}

bool TextEdit::is_caret_after_selection_origin(int p_caret) const
{
	ERR_FAIL_INDEX_V(p_caret, carets.size(), false);
	if (!has_selection(p_caret)) {
		return true;
	}
	return std::get<9>(carets[p_caret]) > std::get<1>(carets[p_caret]) ||
		   (std::get<9>(carets[p_caret]) == std::get<1>(carets[p_caret]) &&
			   std::get<10>(carets[p_caret]) >= std::get<2>(carets[p_caret]));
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

void TextEdit::Text::set_custom_word_separators(const String& p_separators)
{
	if (custom_word_separators == p_separators) {
		return;
	}
	custom_word_separators = p_separators;
	invalidate_all_lines();
}

bool TextEdit::is_custom_word_separators_enabled() const
{
	return text.is_custom_word_separators_enabled();
}

String TextEdit::get_custom_word_separators() const { return text.get_custom_word_separators(); }

// Enable or disable custom word separators.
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
	if (std::get<2>(current_op) == TEXT_OP_NONE) {
		return; // Nothing to do.
	}

	if (next_operation_is_complex) {
		std::get<10>(current_op) = true;
		next_operation_is_complex = false;
	}

	undo_stack.push_back(current_op);
	std::get<2>(current_op) = TEXT_OP_NONE;
	std::get<7>(current_op) = "";
	std::get<10>(current_op) = false;

	if (undo_stack.size() > undo_stack_max_size) {
		undo_stack.pop_front();
	}
}

void TextEdit::_do_text_op(const TextOperation& p_op, bool p_reverse)
{
	ERR_FAIL_COND(std::get<2>(p_op) == TEXT_OP_NONE);

	bool insert = std::get<2>(p_op) == TEXT_OP_INSERT;
	if (p_reverse) {
		insert = !insert;
	}

	if (insert) {
		int check_line;
		int check_column;
		_base_insert_text(std::get<3>(p_op), std::get<4>(p_op), std::get<7>(p_op), check_line, check_column);
		ERR_FAIL_COND(check_line != std::get<5>(p_op));	   // BUG.
		ERR_FAIL_COND(check_column != std::get<6>(p_op)); // BUG.
	}
	else {
		_base_remove_text(std::get<3>(p_op), std::get<4>(p_op), std::get<5>(p_op), std::get<6>(p_op));
	}
}

void TextEdit::_clear_redo()
{
	if (undo_stack_pos == nullptr) {
		return; // Nothing to clear.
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
	std::get<0>(carets.write[p_caret]) = true;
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

/* Code Mode / CodeFeatures implementation */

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

					/* search the line */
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
			/* search the line */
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

// --- text_edit.compat.inc ---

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


#include "servers/display/display_server.h"
#include "core/io/packet_peer_udp.h"
#include "servers/display/display_server.h"

#ifdef TOOLS_ENABLED

#endif

void Node2D::_set_xform_dirty(bool p_dirty) const
{
	if (is_group_processing()) {
		if (p_dirty) {
			xform_dirty.mt.set();
		}
		else {
			xform_dirty.mt.clear();
		}
	}
	else {
		xform_dirty.st = p_dirty;
	}
}

void Node2D::_update_xform_values() const
{
	rotation = transform.get_rotation();
	skew = transform.get_skew();
	position = transform.columns[2];
	scale = transform.get_scale();
	_set_xform_dirty(false);
}

void Node2D::reparent(Node* p_parent, bool p_keep_global_transform)
{
	ERR_THREAD_GUARD;
	if (p_keep_global_transform) {
		Transform2D temp = get_global_transform();
		Node::reparent(p_parent);
		set_global_transform(temp);
	}
	else {
		Node::reparent(p_parent);
	}
}

void Node2D::set_position(const Point2& p_pos)
{
	ERR_THREAD_GUARD;
	if (_is_xform_dirty()) {
		_update_xform_values();
	}
	position = p_pos;
	_update_transform();
}

void Node2D::set_rotation(real_t p_radians)
{
	ERR_THREAD_GUARD;
	if (_is_xform_dirty()) {
		_update_xform_values();
	}
	rotation = p_radians;
	_update_transform();
}

void Node2D::set_rotation_degrees(real_t p_degrees)
{
	ERR_THREAD_GUARD;
	set_rotation(Math::deg_to_rad(p_degrees));
}

void Node2D::set_skew(real_t p_radians)
{
	ERR_THREAD_GUARD;
	if (_is_xform_dirty()) {
		_update_xform_values();
	}
	skew = p_radians;
	_update_transform();
}

void Node2D::set_scale(const Size2& p_scale)
{
	ERR_THREAD_GUARD;
	if (_is_xform_dirty()) {
		_update_xform_values();
	}
	scale = p_scale;
	// Avoid having 0 scale values, can lead to errors in physics and rendering.
	if (Math::is_zero_approx(scale.x)) {
		scale.x = CMP_EPSILON;
	}
	if (Math::is_zero_approx(scale.y)) {
		scale.y = CMP_EPSILON;
	}
	_update_transform();
}

Point2 Node2D::get_position() const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	if (_is_xform_dirty()) {
		_update_xform_values();
	}

	return position;
}

real_t Node2D::get_rotation() const
{
	ERR_READ_THREAD_GUARD_V(0);
	if (_is_xform_dirty()) {
		_update_xform_values();
	}

	return rotation;
}

real_t Node2D::get_rotation_degrees() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return Math::rad_to_deg(get_rotation());
}

real_t Node2D::get_skew() const
{
	ERR_READ_THREAD_GUARD_V(0);
	if (_is_xform_dirty()) {
		_update_xform_values();
	}

	return skew;
}

Size2 Node2D::get_scale() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	if (_is_xform_dirty()) {
		_update_xform_values();
	}

	return scale;
}

Transform2D Node2D::get_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	return transform;
}

void Node2D::rotate(real_t p_radians)
{
	ERR_THREAD_GUARD;
	set_rotation(get_rotation() + p_radians);
}

void Node2D::translate(const Vector2& p_amount)
{
	ERR_THREAD_GUARD;
	set_position(get_position() + p_amount);
}

void Node2D::global_translate(const Vector2& p_amount)
{
	ERR_THREAD_GUARD;
	set_global_position(get_global_position() + p_amount);
}

void Node2D::apply_scale(const Size2& p_amount)
{
	ERR_THREAD_GUARD;
	set_scale(get_scale() * p_amount);
}

void Node2D::move_x(real_t p_delta, bool p_scaled)
{
	ERR_THREAD_GUARD;
	Transform2D t = get_transform();
	Vector2 m = t[0];
	if (!p_scaled) {
		m.normalize();
	}
	set_position(t[2] + m * p_delta);
}

void Node2D::move_y(real_t p_delta, bool p_scaled)
{
	ERR_THREAD_GUARD;
	Transform2D t = get_transform();
	Vector2 m = t[1];
	if (!p_scaled) {
		m.normalize();
	}
	set_position(t[2] + m * p_delta);
}

Point2 Node2D::get_global_position() const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	return get_global_transform().get_origin();
}

void Node2D::set_global_position(const Point2& p_pos)
{
	ERR_THREAD_GUARD;
	CanvasItem* parent = get_parent_item();
	if (parent) {
		Transform2D inv = parent->get_global_transform().affine_inverse();
		set_position(inv.xform(p_pos));
	}
	else {
		set_position(p_pos);
	}
}

real_t Node2D::get_global_rotation() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return get_global_transform().get_rotation();
}

real_t Node2D::get_global_rotation_degrees() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return Math::rad_to_deg(get_global_rotation());
}

real_t Node2D::get_global_skew() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return get_global_transform().get_skew();
}

void Node2D::set_global_rotation(const real_t p_radians)
{
	ERR_THREAD_GUARD;
	CanvasItem* parent = get_parent_item();
	if (parent) {
		Transform2D parent_global_transform = parent->get_global_transform();
		Transform2D new_transform = parent_global_transform * get_transform();
		new_transform.set_rotation(p_radians);
		new_transform = parent_global_transform.affine_inverse() * new_transform;
		set_rotation(new_transform.get_rotation());
	}
	else {
		set_rotation(p_radians);
	}
}

void Node2D::set_global_rotation_degrees(const real_t p_degrees)
{
	ERR_THREAD_GUARD;
	set_global_rotation(Math::deg_to_rad(p_degrees));
}

void Node2D::set_global_skew(const real_t p_radians)
{
	ERR_THREAD_GUARD;
	CanvasItem* parent = get_parent_item();
	if (parent) {
		Transform2D parent_global_transform = parent->get_global_transform();
		Transform2D new_transform = parent_global_transform * get_transform();
		new_transform.set_skew(p_radians);
		new_transform = parent_global_transform.affine_inverse() * new_transform;
		set_skew(new_transform.get_skew());
	}
	else {
		set_skew(p_radians);
	}
}

Size2 Node2D::get_global_scale() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return get_global_transform().get_scale();
}

void Node2D::set_global_scale(const Size2& p_scale)
{
	ERR_THREAD_GUARD;
	CanvasItem* parent = get_parent_item();
	if (parent) {
		Transform2D parent_global_transform = parent->get_global_transform();
		Transform2D new_transform = parent_global_transform * get_transform();
		new_transform.set_scale(p_scale);
		new_transform = parent_global_transform.affine_inverse() * new_transform;
		set_scale(new_transform.get_scale());
	}
	else {
		set_scale(p_scale);
	}
}

void Node2D::set_global_transform(const Transform2D& p_transform)
{
	ERR_THREAD_GUARD;
	CanvasItem* parent = get_parent_item();
	if (parent) {
		set_transform(parent->get_global_transform().affine_inverse() * p_transform);
	}
	else {
		set_transform(p_transform);
	}
}

void Node2D::look_at(const Vector2& p_pos)
{
	ERR_THREAD_GUARD;
	rotate(get_angle_to(p_pos));
}

real_t Node2D::get_angle_to(const Vector2& p_pos) const
{
	ERR_READ_THREAD_GUARD_V(0);
	return (to_local(p_pos) * get_scale()).angle();
}

Point2 Node2D::to_local(const Point2& p_global) const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	return get_global_transform().affine_inverse().xform(p_global);
}

Point2 Node2D::to_global(const Point2& p_local) const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	return get_global_transform().xform(p_local);
}

void Node2D::_notification(int p_what) { (void)p_what; }

void Node2D::_update_transform()
{
	transform = Transform2D(rotation, scale, skew, position);
	_set_xform_dirty(false);
	_set_global_invalid(true);
	auto propagate_invalid = [](auto& self, CanvasItem* p_item) -> void {
		Span<Node*> children = p_item->iterate_children<true>();
		for (uint32_t i = 0; i < children.size(); i++) {
			CanvasItem* ci = dynamic_cast<CanvasItem*>(children[i]);
			if (ci && !ci->is_set_as_top_level()) {
				ci->_set_global_invalid(true);
				ci->_notify_transform_deferred();
				self(self, ci);
			}
		}
	};
	propagate_invalid(propagate_invalid, this);
	if (!_is_using_identity_transform()) {
		Renderer::canvas_item_set_transform(get_canvas_item(), transform);
	}
	if (is_inside_tree()) {
		if (!is_block_transform_notify_enabled()) {
			_notify_transform_deferred();
		}
		notification(NOTIFICATION_LOCAL_TRANSFORM_CHANGED);
	}
}

void Node2D::set_transform(const Transform2D& p_transform)
{
	ERR_THREAD_GUARD;
	transform = p_transform;
	_set_xform_dirty(true);
	_set_global_invalid(true);
	auto propagate_invalid = [](auto& self, CanvasItem* p_item) -> void {
		Span<Node*> children = p_item->iterate_children<true>();
		for (uint32_t i = 0; i < children.size(); i++) {
			CanvasItem* ci = dynamic_cast<CanvasItem*>(children[i]);
			if (ci && !ci->is_set_as_top_level()) {
				ci->_set_global_invalid(true);
				ci->_notify_transform_deferred();
				self(self, ci);
			}
		}
	};
	propagate_invalid(propagate_invalid, this);
	if (!_is_using_identity_transform()) {
		Renderer::canvas_item_set_transform(get_canvas_item(), transform);
	}
	if (is_inside_tree()) {
		if (!is_block_transform_notify_enabled()) {
			_notify_transform_deferred();
		}
		notification(NOTIFICATION_LOCAL_TRANSFORM_CHANGED);
	}
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void Camera2D::_update_process_callback()
{
	if (is_physics_interpolated_and_enabled()) {
		set_process_internal(is_current());
		set_physics_process_internal(is_current());

#ifdef TOOLS_ENABLED
		if (process_callback == CAMERA2D_PROCESS_IDLE) {
			WARN_PRINT_ONCE(
				"Camera2D overridden to physics process mode due to use of physics interpolation.");
		}
#endif
	}
	else if (is_part_of_edited_scene()) {
		set_process_internal(false);
		set_physics_process_internal(false);
	}
	else {
		if (process_callback == CAMERA2D_PROCESS_IDLE) {
			set_process_internal(true);
			set_physics_process_internal(false);
		}
		else {
			set_process_internal(false);
			set_physics_process_internal(true);
		}
	}
}

void Camera2D::set_zoom(const Vector2& p_zoom)
{
	// Setting zoom to zero causes 'affine_invert' issues.
	ERR_FAIL_COND_MSG(Math::is_zero_approx(p_zoom.x) || Math::is_zero_approx(p_zoom.y),
		"Zoom level must be different from 0 (can be negative).");

	zoom = p_zoom;
	zoom_scale = Vector2(1, 1) / zoom;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;
	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

Vector2 Camera2D::get_zoom() const { return zoom; }

void Camera2D::_ensure_update_interpolation_data()
{
	// The "curr -> previous" update can either occur
	// on NOTIFICATION_INTERNAL_PHYSICS_PROCESS, OR
	// on NOTIFICATION_TRANSFORM_CHANGED,
	// if NOTIFICATION_TRANSFORM_CHANGED takes place earlier than
	// NOTIFICATION_INTERNAL_PHYSICS_PROCESS on a tick.
	// This is to ensure that the data keeps flowing, but the new data
	// doesn't overwrite before prev has been set.

	// Keep the data flowing.
	uint64_t tick = Engine::get_physics_frames();
	if (_interpolation_data.second.first != tick) {
		_interpolation_data.first.second = _interpolation_data.first.first;
		_interpolation_data.second.first = tick;
	}
}

void Camera2D::set_offset(const Vector2& p_offset)
{
	if (offset == p_offset) {
		return;
	}
	offset = p_offset;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;
	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

Vector2 Camera2D::get_offset() const { return offset; }

void Camera2D::set_anchor_mode(AnchorMode p_anchor_mode)
{
	if (anchor_mode == p_anchor_mode) {
		return;
	}
	anchor_mode = p_anchor_mode;
	_update_scroll();
}

Camera2D::AnchorMode Camera2D::get_anchor_mode() const { return anchor_mode; }

void Camera2D::set_ignore_rotation(bool p_ignore)
{
	if (ignore_rotation == p_ignore) {
		return;
	}
	ignore_rotation = p_ignore;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;

	// Reset back to zero so it matches the camera rotation when ignore_rotation is enabled.
	if (ignore_rotation) {
		camera_angle = 0.0;
	}

	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

bool Camera2D::is_ignoring_rotation() const { return ignore_rotation; }

void Camera2D::set_limit_enabled(bool p_limit_enabled)
{
	if (limit_enabled == p_limit_enabled) {
		return;
	}
	limit_enabled = p_limit_enabled;
	_update_scroll();
}

bool Camera2D::is_limit_enabled() const { return limit_enabled; }

void Camera2D::set_process_callback(Camera2DProcessCallback p_mode)
{
	if (process_callback == p_mode) {
		return;
	}

	process_callback = p_mode;
	_update_process_callback();
}

void Camera2D::set_enabled(bool p_enabled)
{
	if (enabled == p_enabled) {
		return;
	}
	enabled = p_enabled;

	if (!is_inside_tree()) {
		return;
	}

	if (enabled && !viewport->get_camera_2d()) {
		make_current();
	}
	else if (!enabled && is_current()) {
		clear_current();
	}
}

bool Camera2D::is_enabled() const { return enabled; }

Camera2D::Camera2DProcessCallback Camera2D::get_process_callback() const
{
	return process_callback;
}

void Camera2D::set_limit_rect(const Rect2i& p_limit_rect)
{
	const Point2i limit_rect_end = p_limit_rect.get_end();
	set_limit(SIDE_LEFT, p_limit_rect.position.x);
	set_limit(SIDE_TOP, p_limit_rect.position.y);
	set_limit(SIDE_RIGHT, limit_rect_end.x);
	set_limit(SIDE_BOTTOM, limit_rect_end.y);
}

Rect2i Camera2D::get_limit_rect() const
{
	return Rect2i(limit[SIDE_LEFT], limit[SIDE_TOP], limit[SIDE_RIGHT] - limit[SIDE_LEFT],
		limit[SIDE_BOTTOM] - limit[SIDE_TOP]);
}

void Camera2D::set_limit(Side p_side, int p_limit)
{
	ERR_FAIL_INDEX((int)p_side, 4);
	if (limit[p_side] == p_limit) {
		return;
	}
	limit[p_side] = p_limit;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;
	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

int Camera2D::get_limit(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0);
	return limit[p_side];
}

void Camera2D::set_limit_smoothing_enabled(bool p_enabled)
{
	if (limit_smoothing_enabled == p_enabled) {
		return;
	}
	limit_smoothing_enabled = p_enabled;
	_update_scroll();
}

bool Camera2D::is_limit_smoothing_enabled() const { return limit_smoothing_enabled; }

real_t Camera2D::get_drag_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0);
	return drag_margin[p_side];
}

Vector2 Camera2D::get_camera_position() const { return camera_pos; }

void Camera2D::force_update_scroll() { _update_scroll(); }

void Camera2D::reset_smoothing()
{
	_update_scroll();
	smoothed_camera_pos = camera_pos;
}

void Camera2D::set_position_smoothing_speed(real_t p_speed)
{
	if (position_smoothing_speed == p_speed) {
		return;
	}
	position_smoothing_speed = MAX(0, p_speed);
	_update_process_callback();
}

real_t Camera2D::get_position_smoothing_speed() const { return position_smoothing_speed; }

void Camera2D::set_rotation_smoothing_speed(real_t p_speed)
{
	if (rotation_smoothing_speed == p_speed) {
		return;
	}
	rotation_smoothing_speed = MAX(0, p_speed);
	_update_process_callback();
}

real_t Camera2D::get_rotation_smoothing_speed() const { return rotation_smoothing_speed; }

void Camera2D::set_rotation_smoothing_enabled(bool p_enabled)
{
	if (rotation_smoothing_enabled == p_enabled) {
		return;
	}
	rotation_smoothing_enabled = p_enabled;
}

bool Camera2D::is_rotation_smoothing_enabled() const { return rotation_smoothing_enabled; }

Point2 Camera2D::get_camera_screen_center() const { return camera_screen_center; }

real_t Camera2D::get_screen_rotation() const { return camera_angle; }

Size2 Camera2D::_get_camera_screen_size() const
{
	if (is_part_of_edited_scene()) {
		return Size2(GLOBAL_GET_CACHED(real_t, "display/window/size/viewport_width"),
			GLOBAL_GET_CACHED(real_t, "display/window/size/viewport_height"));
	}
	ERR_FAIL_NULL_V(viewport, Size2());
	return viewport->get_visible_rect().size;
}

void Camera2D::set_drag_horizontal_enabled(bool p_enabled) { drag_horizontal_enabled = p_enabled; }

bool Camera2D::is_drag_horizontal_enabled() const { return drag_horizontal_enabled; }

void Camera2D::set_drag_vertical_enabled(bool p_enabled) { drag_vertical_enabled = p_enabled; }

bool Camera2D::is_drag_vertical_enabled() const { return drag_vertical_enabled; }

void Camera2D::set_drag_vertical_offset(real_t p_offset)
{
	if (drag_vertical_offset == p_offset) {
		return;
	}
	drag_vertical_offset = p_offset;
	drag_vertical_offset_changed = true;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;
	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

real_t Camera2D::get_drag_vertical_offset() const { return drag_vertical_offset; }

void Camera2D::set_drag_horizontal_offset(real_t p_offset)
{
	if (drag_horizontal_offset == p_offset) {
		return;
	}
	drag_horizontal_offset = p_offset;
	drag_horizontal_offset_changed = true;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;
	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

real_t Camera2D::get_drag_horizontal_offset() const { return drag_horizontal_offset; }

void Camera2D::set_position_smoothing_enabled(bool p_enabled)
{
	if (position_smoothing_enabled == p_enabled) {
		return;
	}
	position_smoothing_enabled = p_enabled;
}

bool Camera2D::is_position_smoothing_enabled() const { return position_smoothing_enabled; }

Node* Camera2D::get_custom_viewport() const { return custom_viewport; }

bool Camera2D::is_screen_drawing_enabled() const { return screen_drawing_enabled; }

bool Camera2D::is_limit_drawing_enabled() const { return limit_drawing_enabled; }

bool Camera2D::is_margin_drawing_enabled() const { return margin_drawing_enabled; }

Camera2D::Camera2D()
{
	set_notify_transform(true);
	set_hide_clip_children(true);
}

void Camera2D::_update_scroll() {}

bool Camera2D::is_current() const { return viewport && viewport->get_camera_2d() == this; }

void Camera2D::make_current() {}

void Camera2D::clear_current() {}

Transform2D Camera2D::get_camera_transform() { return Transform2D(); }

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

real_t CanvasGroup::get_fit_margin() const { return fit_margin; }

real_t CanvasGroup::get_clear_margin() const { return clear_margin; }

void CanvasGroup::set_use_mipmaps(bool p_use_mipmaps)
{
	use_mipmaps = p_use_mipmaps;
	Renderer::canvas_item_set_canvas_group_mode(get_canvas_item(),
		RSE::CANVAS_GROUP_MODE_TRANSPARENT, clear_margin, true, fit_margin, use_mipmaps);
}

bool CanvasGroup::is_using_mipmaps() const { return use_mipmaps; }

CanvasGroup::CanvasGroup()
{
	set_fit_margin(10.0); // sets things
}

CanvasGroup::~CanvasGroup()
{
	Renderer::canvas_item_set_canvas_group_mode(
		get_canvas_item(), RSE::CANVAS_GROUP_MODE_DISABLED);
}

PackedStringArray CanvasGroup::get_configuration_warnings() const { return PackedStringArray(); }

void CanvasGroup::set_fit_margin(float) {}

#include "servers/display/display_server.h"

class CanvasModulate : public Node2D
{
	Color color = Color(1, 1, 1, 1);

	// CanvasModulate is in canvas-specific modulate group when both in canvas and visible in tree.
	// Exactly one CanvasModulate in each such non-empty group is active.
	bool is_in_canvas = false;
	bool was_visible_in_tree = false; // Relevant only when in canvas.
	bool is_active = false;

	void _on_in_canvas_visibility_changed(bool p_new_visibility);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CanvasModulate, Node2D)

public:
	void set_color(const Color& p_color);
	Color get_color() const;

	PackedStringArray get_configuration_warnings() const override;

	CanvasModulate();
	~CanvasModulate();
};

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void CanvasModulate::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_CANVAS: {
		is_in_canvas = true;
		bool visible_in_tree = is_visible_in_tree();
		if (visible_in_tree) {
			_on_in_canvas_visibility_changed(true);
		}
		was_visible_in_tree = visible_in_tree;
	} break;

	case NOTIFICATION_EXIT_CANVAS: {
		is_in_canvas = false;
		if (was_visible_in_tree) {
			_on_in_canvas_visibility_changed(false);
		}
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
		if (!is_in_canvas) {
			return;
		}

		bool visible_in_tree = is_visible_in_tree();
		if (visible_in_tree == was_visible_in_tree) {
			return;
		}

		_on_in_canvas_visibility_changed(visible_in_tree);

		was_visible_in_tree = visible_in_tree;
	} break;
	}
}

void CanvasModulate::set_color(const Color& p_color)
{
	color = p_color;
	if (is_active) {
		Renderer::canvas_set_modulate(get_canvas(), color);
	}
}

Color CanvasModulate::get_color() const { return color; }

PackedStringArray CanvasModulate::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (is_in_canvas && is_visible_in_tree()) {
		Vector<Node*> nodes =
			SceneTree::get_nodes_in_group("_canvas_modulate_" + itos(get_canvas().get_id()));

		if (nodes.size() > 1) {
			warnings.push_back(
				RTR("Only one visible CanvasModulate is allowed per canvas.\nWhen there are more "
					"than one, only one of them will be active. Which one is undefined."));
		}
	}

	return warnings;
}

CanvasModulate::CanvasModulate() {}

CanvasModulate::~CanvasModulate() {}

void CanvasModulate::_on_in_canvas_visibility_changed(bool) {}

#include "servers/display/display_server.h"

class BackBufferCopy : public Node2D
{
public:
	enum CopyMode
	{
		COPY_MODE_DISABLED,
		COPY_MODE_RECT,
		COPY_MODE_VIEWPORT
	};

private:
	Rect2 rect = Rect2(-100, -100, 200, 200);
	CopyMode copy_mode = COPY_MODE_RECT;

	void _update_copy_mode();

public:
#ifdef DEBUG_ENABLED
	Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void set_rect(const Rect2& p_rect);
	Rect2 get_rect() const;
	Rect2 get_anchorable_rect() const override;

	void set_copy_mode(CopyMode p_mode);
	CopyMode get_copy_mode() const;

	BackBufferCopy();
	~BackBufferCopy();
};

#include "servers/display/display_server.h"

void BackBufferCopy::_update_copy_mode()
{
	switch (copy_mode) {
	case COPY_MODE_DISABLED: {
		Renderer::canvas_item_set_copy_to_backbuffer(get_canvas_item(), false, Rect2());
	} break;
	case COPY_MODE_RECT: {
		Renderer::canvas_item_set_copy_to_backbuffer(get_canvas_item(), true, rect);
	} break;
	case COPY_MODE_VIEWPORT: {
		Renderer::canvas_item_set_copy_to_backbuffer(get_canvas_item(), true, Rect2());

	} break;
	}
}

#ifdef DEBUG_ENABLED
Rect2 BackBufferCopy::_edit_get_rect() const { return rect; }

bool BackBufferCopy::_edit_use_rect() const { return true; }
#endif // DEBUG_ENABLED

Rect2 BackBufferCopy::get_anchorable_rect() const { return rect; }

void BackBufferCopy::set_rect(const Rect2& p_rect)
{
	rect = p_rect;
	_update_copy_mode();
	item_rect_changed();
}

Rect2 BackBufferCopy::get_rect() const { return rect; }

void BackBufferCopy::set_copy_mode(CopyMode p_mode)
{
	copy_mode = p_mode;
	_update_copy_mode();
}

BackBufferCopy::CopyMode BackBufferCopy::get_copy_mode() const { return copy_mode; }

BackBufferCopy::BackBufferCopy()
{
	_update_copy_mode();
	set_hide_clip_children(true);
}

BackBufferCopy::~BackBufferCopy() {}

#include "servers/display/display_server.h"

class Marker2D : public Node2D
{
	real_t gizmo_extents = 10.0;

	void _draw_cross();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Marker2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void set_gizmo_extents(real_t p_extents);
	real_t get_gizmo_extents() const;

	Marker2D();
};

void Marker2D::_draw_cross()
{
	const real_t extents = get_gizmo_extents();

	PackedVector2Array points = {
		Point2(+extents, 0),
		Point2(),
		Point2(),
		Point2(-extents, 0),
		Point2(0, +extents),
		Point2(),
		Point2(),
		Point2(0, -extents),
	};

	// Use the axis color which is brighter for the positive axis.
	// Use a darkened axis color for the negative axis.
	// This makes it possible to see in which direction the Marker3D node is rotated
	// (which can be important depending on how it's used).
	// Axis colors are taken from `axis_x_color` and `axis_y_color` (defined in
	// `editor/themes/editor_theme_manager.cpp`).
	const Color color_x = Color(0.96, 0.20, 0.32);
	const Color color_y = Color(0.53, 0.84, 0.01);
	PackedColorArray colors = {
		color_x,
		color_x.darkened(0.5),
		color_y,
		color_y.darkened(0.5),
	};

	draw_multiline_colors(points, colors);
}

#ifdef DEBUG_ENABLED
Rect2 Marker2D::_edit_get_rect() const
{
	real_t extents = get_gizmo_extents();
	return Rect2(Point2(-extents, -extents), Size2(extents * 2, extents * 2));
}

bool Marker2D::_edit_use_rect() const { return false; }
#endif // DEBUG_ENABLED

void Marker2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		if (!is_inside_tree()) {
			break;
		}
		if (Engine::is_editor_hint()) {
			_draw_cross();
		}
	} break;
	}
}

real_t Marker2D::get_gizmo_extents() const { return gizmo_extents; }

Marker2D::Marker2D() { set_hide_clip_children(true); }

#include "servers/display/display_server.h"

class RemoteTransform2D : public Node2D
{
	NodePath remote_node;

	bool use_global_coordinates = true;
	bool update_remote_position = true;
	bool update_remote_rotation = true;
	bool update_remote_scale = true;

	void _update_remote();
	void _update_cache();
	// void _node_exited_scene();
protected:

public:
	NodePath get_remote_node() const;

	void set_use_global_coordinates(const bool p_enable);
	bool get_use_global_coordinates() const;

	void set_update_position(const bool p_update);
	bool get_update_position() const;

	void set_update_rotation(const bool p_update);
	bool get_update_rotation() const;

	void set_update_scale(const bool p_update);
	bool get_update_scale() const;

	void force_update_cache();

	PackedStringArray get_configuration_warnings() const override;

	RemoteTransform2D();
};

NodePath RemoteTransform2D::get_remote_node() const { return remote_node; }

void RemoteTransform2D::set_use_global_coordinates(const bool p_enable)
{
	if (use_global_coordinates == p_enable) {
		return;
	}

	use_global_coordinates = p_enable;
	set_notify_transform(use_global_coordinates);
	set_notify_local_transform(!use_global_coordinates);
	_update_remote();
}

bool RemoteTransform2D::get_use_global_coordinates() const { return use_global_coordinates; }

void RemoteTransform2D::set_update_position(const bool p_update)
{
	if (update_remote_position == p_update) {
		return;
	}
	update_remote_position = p_update;
	_update_remote();
}

bool RemoteTransform2D::get_update_position() const { return update_remote_position; }

void RemoteTransform2D::set_update_rotation(const bool p_update)
{
	if (update_remote_rotation == p_update) {
		return;
	}
	update_remote_rotation = p_update;
	_update_remote();
}

bool RemoteTransform2D::get_update_rotation() const { return update_remote_rotation; }

void RemoteTransform2D::set_update_scale(const bool p_update)
{
	if (update_remote_scale == p_update) {
		return;
	}
	update_remote_scale = p_update;
	_update_remote();
}

bool RemoteTransform2D::get_update_scale() const { return update_remote_scale; }

void RemoteTransform2D::force_update_cache() { _update_cache(); }

PackedStringArray RemoteTransform2D::get_configuration_warnings() const { return PackedStringArray(); }

RemoteTransform2D::RemoteTransform2D()
{
	set_notify_transform(use_global_coordinates);
	set_notify_local_transform(!use_global_coordinates);
	set_hide_clip_children(true);
}

void RemoteTransform2D::_update_remote() {}

void RemoteTransform2D::_update_cache() {}

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

#ifdef TOOLS_ENABLED
void VisibleOnScreenNotifier2D::_edit_set_rect(const Rect2& p_edit_rect) { set_rect(p_edit_rect); }
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
Rect2 VisibleOnScreenNotifier2D::_edit_get_rect() const { return rect; }

bool VisibleOnScreenNotifier2D::_edit_use_rect() const { return show_rect; }
#endif // DEBUG_ENABLED

void VisibleOnScreenNotifier2D::set_rect(const Rect2& p_rect)
{
	rect = p_rect;
	queue_redraw();
}

Rect2 VisibleOnScreenNotifier2D::get_rect() const { return rect; }

void VisibleOnScreenNotifier2D::set_show_rect(bool p_show_rect)
{
	show_rect = p_show_rect;
	queue_redraw();
}

bool VisibleOnScreenNotifier2D::is_showing_rect() const { return show_rect; }

bool VisibleOnScreenNotifier2D::is_on_screen() const { return on_screen; }

void VisibleOnScreenNotifier2D::set_enabler_enabled(bool p_enabled)
{
	enabler_enabled = p_enabled;
	if (enabler_enabled && is_inside_tree()) {
		_update_enable_mode(on_screen);
	}
}

void VisibleOnScreenNotifier2D::set_enable_mode(EnableMode p_mode)
{
	enable_mode = p_mode;
	if (enabler_enabled && is_inside_tree()) {
		_update_enable_mode(on_screen);
	}
}

void VisibleOnScreenNotifier2D::set_enable_node_path(const NodePath& p_path)
{
	enable_node_path = p_path;
}

void VisibleOnScreenNotifier2D::_visibility_enter()
{
	on_screen = true;
	if (enabler_enabled) {
		_update_enable_mode(true);
	}
}

void VisibleOnScreenNotifier2D::_visibility_exit()
{
	on_screen = false;
	if (enabler_enabled) {
		_update_enable_mode(false);
	}
}

void VisibleOnScreenNotifier2D::_update_enable_mode(bool p_enable)
{
	if (Engine::is_editor_hint()) {
		return;
	}
	Node* node = get_node_or_null(enable_node_path);
	if (!node) {
		return;
	}
	if (p_enable) {
		switch (enable_mode) {
		case ENABLE_MODE_INHERIT:
			node->set_process_mode(PROCESS_MODE_INHERIT);
			break;
		case ENABLE_MODE_ALWAYS:
			node->set_process_mode(PROCESS_MODE_ALWAYS);
			break;
		case ENABLE_MODE_WHEN_PAUSED:
			node->set_process_mode(PROCESS_MODE_WHEN_PAUSED);
			break;
		}
	}
	else {
		node->set_process_mode(PROCESS_MODE_DISABLED);
	}
}

void VisibleOnScreenNotifier2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE:
	case NOTIFICATION_EXIT_TREE: {
		on_screen = false;
	} break;
	}
}

VisibleOnScreenNotifier2D::VisibleOnScreenNotifier2D(bool p_enabler) : enabler_enabled(p_enabler)
{
	rect = Rect2(-10, -10, 20, 20);
	set_hide_clip_children(true);
}

#include "servers/display/display_server.h"

void AudioListener2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		if (!is_part_of_edited_scene() && current) {
			make_current();
		}
	} break;

	case NOTIFICATION_EXIT_TREE: {
		if (!is_part_of_edited_scene()) {
			if (is_current()) {
				clear_current();
				current = true; // Keep it true.
			}
			else {
				current = false;
			}
		}
	} break;
	}
}

void AudioListener2D::make_current()
{
	current = true;
	if (!is_inside_tree()) {
		return;
	}
	get_viewport()->_audio_listener_2d_set(this);
}

void AudioListener2D::clear_current()
{
	current = false;
	if (!is_inside_tree()) {
		return;
	}
	get_viewport()->_audio_listener_2d_remove(this);
}

bool AudioListener2D::is_current() const
{
	if (is_inside_tree() && !is_part_of_edited_scene()) {
		return get_viewport()->get_audio_listener_2d() == this;
	}
	else {
		return current;
	}
}

AudioListener2D::AudioListener2D() { set_hide_clip_children(true); }

// --- audio_stream_player_2d.compat.inc ---
#ifndef DISABLE_DEPRECATED

#include "servers/display/display_server.h"

bool AudioStreamPlayer2D::_is_autoplay_enabled_bind_compat_86907() { return is_autoplay_enabled(); }

void AudioStreamPlayer2D::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_2D_DISABLED

void AudioStreamPlayer2D::_notification(int p_what)
{
	internal->notification(p_what);

	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		AudioServer::add_listener_changed_callback(_listener_changed_cb, this);
	} break;

	case NOTIFICATION_EXIT_TREE: {
		AudioServer::remove_listener_changed_callback(_listener_changed_cb, this);
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		// Update anything related to position first, if possible of course.
		if (setplay.get() > 0 ||
			(internal->active.is_set() &&
				last_mix_count != AudioServer::get_mix_count()) ||
			force_update_panning) {
			force_update_panning = false;
			_update_panning();
		}

		if (setplayback.is_valid() && setplay.get() >= 0) {
			internal->active.set();
			AudioServer::start_playback_stream(setplayback, _get_actual_bus(),
				volume_vector, setplay.get(), internal->pitch_scale);
			setplayback.unref();
			setplay.set(-1);
		}

		if (!internal->stream_playbacks.is_empty() && internal->active.is_set()) {
			internal->process();
		}
		internal->ensure_playback_limit();
	} break;
	}
}

// Interacts with PhysicsServer2D, so can only be called during _physics_process
void AudioStreamPlayer2D::_update_panning()
{
	if (!internal->active.is_set() || internal->stream.is_null()) {
		return;
	}

	Ref<World2D> world_2d = get_world_2d();
	ERR_FAIL_COND(world_2d.is_null());

	Vector2 global_pos = get_global_position();

	HashSet<Viewport*> viewports(world_2d->get_viewports());

	volume_vector.resize(4);
	volume_vector.write[0] = AudioFrame(0, 0);
	volume_vector.write[1] = AudioFrame(0, 0);
	volume_vector.write[2] = AudioFrame(0, 0);
	volume_vector.write[3] = AudioFrame(0, 0);

	String actual_bus = _get_actual_bus();

	for (Viewport* vp : viewports) {
		if (!vp->is_audio_listener_2d()) {
			continue;
		}
		// compute matrix to convert to screen
		Vector2 screen_size = vp->get_visible_rect().size;
		Vector2 listener_in_global;
		Vector2 relative_to_listener;

		// screen in global is used for attenuation
		AudioListener2D* listener = vp->get_audio_listener_2d();
		Transform2D full_canvas_transform =
			vp->get_global_canvas_transform() * vp->get_canvas_transform();
		if (listener) {
			listener_in_global = listener->get_global_position();
			relative_to_listener =
				(global_pos - listener_in_global).rotated(-listener->get_global_rotation());
			relative_to_listener *=
				full_canvas_transform
					.get_scale(); // Default listener scales with canvas size, do the same here.
		}
		else {
			listener_in_global = full_canvas_transform.affine_inverse().xform(screen_size * 0.5);
			relative_to_listener = full_canvas_transform.xform(global_pos) - screen_size * 0.5;
		}

		float dist =
			global_pos.distance_to(listener_in_global); // Distance to listener, or screen if none.

		if (dist > max_distance) {
			continue; // Can't hear this sound in this viewport.
		}

		float multiplier = Math::pow(1.0f - dist / max_distance, attenuation);
		multiplier *= Math::db_to_linear(internal->volume_db); // Also apply player volume!

		float pan = relative_to_listener.x / screen_size.x;
		// Don't let the panning effect extend (too far) beyond the screen.
		pan = CLAMP(pan, -1, 1);

		// Bake in a constant factor here to allow the project setting defaults for 2d and 3d to be
		// normalized to 1.0.
		pan *= panning_strength * cached_global_panning_strength * 0.5f;

		pan = CLAMP(pan + 0.5, 0.0, 1.0);

		float l = 1.0 - pan;
		float r = pan;

		const AudioFrame& prev_sample = volume_vector[0];
		AudioFrame new_sample = AudioFrame(l, r) * multiplier;

		volume_vector.write[0] =
			AudioFrame(MAX(prev_sample[0], new_sample[0]), MAX(prev_sample[1], new_sample[1]));
	}

	for (const Ref<AudioStreamPlayback>& playback : internal->stream_playbacks) {
		AudioServer::set_playback_bus_exclusive(
			playback, actual_bus, volume_vector);
	}

	for (const Ref<AudioStreamPlayback>& playback : internal->stream_playbacks) {
		AudioServer::set_playback_pitch_scale(playback, internal->pitch_scale);
		if (playback->get_is_sample() && playback->get_sample_playback().is_valid()) {
			Ref<AudioSamplePlayback> sample_playback = playback->get_sample_playback();
			AudioServer::update_sample_playback_pitch_scale(
				sample_playback, internal->pitch_scale);
		}
	}

	last_mix_count = AudioServer::get_mix_count();
}

void AudioStreamPlayer2D::set_stream(Ref<AudioStream> p_stream) { internal->set_stream(p_stream); }

Ref<AudioStream> AudioStreamPlayer2D::get_stream() const { return internal->stream; }

void AudioStreamPlayer2D::set_volume_db(float p_volume)
{
	ERR_FAIL_COND_MSG(Math::is_nan(p_volume), "Volume can't be set to NaN.");
	internal->volume_db = p_volume;
}

float AudioStreamPlayer2D::get_volume_db() const { return internal->volume_db; }

void AudioStreamPlayer2D::set_volume_linear(float p_volume)
{
	set_volume_db(Math::linear_to_db(p_volume));
}

float AudioStreamPlayer2D::get_volume_linear() const { return Math::db_to_linear(get_volume_db()); }

void AudioStreamPlayer2D::set_pitch_scale(float p_pitch_scale)
{
	internal->set_pitch_scale(p_pitch_scale);
}

float AudioStreamPlayer2D::get_pitch_scale() const { return internal->pitch_scale; }

void AudioStreamPlayer2D::play(float p_from_pos)
{
	Ref<AudioStreamPlayback> stream_playback = internal->play_basic();
	if (stream_playback.is_null()) {
		return;
	}
	setplayback = stream_playback;
	setplay.set(p_from_pos);

	// Sample handling.
	if (stream_playback->get_is_sample() && stream_playback->get_sample_playback().is_valid()) {
		Ref<AudioSamplePlayback> sample_playback = stream_playback->get_sample_playback();
		sample_playback->offset = p_from_pos;
		sample_playback->bus = _get_actual_bus();

		AudioServer::start_sample_playback(sample_playback);
	}
}

void AudioStreamPlayer2D::seek(float p_seconds) { internal->seek(p_seconds); }

void AudioStreamPlayer2D::stop()
{
	setplay.set(-1);
	internal->stop_basic();
}

bool AudioStreamPlayer2D::is_playing() const
{
	if (setplay.get() >= 0) {
		return true; // play() has been called this frame, but no playback exists just yet.
	}
	return internal->is_playing();
}

float AudioStreamPlayer2D::get_playback_position()
{
	if (setplay.get() >= 0) {
		return setplay.get(); // play() has been called this frame, but no playback exists just yet.
	}
	return internal->get_playback_position();
}

void AudioStreamPlayer2D::set_bus(const String& p_bus)
{
	internal->bus = p_bus; // This will be pushed to the audio server during the next physics
						   // timestep, which is fast enough.
}

String AudioStreamPlayer2D::get_bus() const { return internal->get_bus(); }

void AudioStreamPlayer2D::set_autoplay(bool p_enable) { internal->autoplay = p_enable; }

bool AudioStreamPlayer2D::is_autoplay_enabled() const { return internal->autoplay; }

void AudioStreamPlayer2D::_set_playing(bool p_enable) { internal->set_playing(p_enable); }

void AudioStreamPlayer2D::set_max_distance(float p_pixels)
{
	ERR_FAIL_COND(p_pixels <= 0.0);
	max_distance = p_pixels;
}

float AudioStreamPlayer2D::get_max_distance() const { return max_distance; }

void AudioStreamPlayer2D::set_attenuation(float p_curve) { attenuation = p_curve; }

float AudioStreamPlayer2D::get_attenuation() const { return attenuation; }

void AudioStreamPlayer2D::set_area_mask(uint32_t p_mask) { area_mask = p_mask; }

uint32_t AudioStreamPlayer2D::get_area_mask() const { return area_mask; }

void AudioStreamPlayer2D::set_stream_paused(bool p_pause) { internal->set_stream_paused(p_pause); }

bool AudioStreamPlayer2D::get_stream_paused() const { return internal->get_stream_paused(); }

bool AudioStreamPlayer2D::has_stream_playback() { return internal->has_stream_playback(); }

Ref<AudioStreamPlayback> AudioStreamPlayer2D::get_stream_playback()
{
	return internal->get_stream_playback();
}

void AudioStreamPlayer2D::set_max_polyphony(int p_max_polyphony)
{
	internal->set_max_polyphony(p_max_polyphony);
}

int AudioStreamPlayer2D::get_max_polyphony() const { return internal->max_polyphony; }

void AudioStreamPlayer2D::set_panning_strength(float p_panning_strength)
{
	ERR_FAIL_COND_MSG(p_panning_strength < 0, "Panning strength must be a positive number.");
	panning_strength = p_panning_strength;
}

float AudioStreamPlayer2D::get_panning_strength() const { return panning_strength; }

AudioServer::PlaybackType AudioStreamPlayer2D::get_playback_type() const
{
	return internal->get_playback_type();
}

void AudioStreamPlayer2D::set_playback_type(AudioServer::PlaybackType p_playback_type)
{
	internal->set_playback_type(p_playback_type);
}

AudioStreamPlayer2D::AudioStreamPlayer2D() { internal = memnew(AudioStreamPlayerInternal); }

AudioStreamPlayer2D::~AudioStreamPlayer2D()
{
	if (internal) {
		memdelete(internal);
		internal = nullptr;
	}
}

String AudioStreamPlayer2D::_get_actual_bus()
{
	return internal ? internal->get_bus() : SceneString(Master);
}

#include "servers/display/display_server.h"
// --- cpu_particles_2d.compat.inc ---
#ifndef DISABLE_DEPRECATED
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

class RandomNumberGenerator;

class CPUParticles2D : public Node2D
{
public:
	enum DrawOrder
	{
		DRAW_ORDER_INDEX,
		DRAW_ORDER_LIFETIME,
	};

	enum Parameter
	{
		PARAM_INITIAL_LINEAR_VELOCITY,
		PARAM_ANGULAR_VELOCITY,
		PARAM_ORBIT_VELOCITY,
		PARAM_LINEAR_ACCEL,
		PARAM_RADIAL_ACCEL,
		PARAM_TANGENTIAL_ACCEL,
		PARAM_DAMPING,
		PARAM_ANGLE,
		PARAM_SCALE,
		PARAM_HUE_VARIATION,
		PARAM_ANIM_SPEED,
		PARAM_ANIM_OFFSET,
		PARAM_MAX
	};

	enum ParticleFlags
	{
		PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY,
		PARTICLE_FLAG_ROTATE_Y,	 // Unused, but exposed for consistency with 3D.
		PARTICLE_FLAG_DISABLE_Z, // Unused, but exposed for consistency with 3D.
		PARTICLE_FLAG_MAX
	};

	enum EmissionShape
	{
		EMISSION_SHAPE_POINT,
		EMISSION_SHAPE_SPHERE,
		EMISSION_SHAPE_SPHERE_SURFACE,
		EMISSION_SHAPE_RECTANGLE,
		EMISSION_SHAPE_POINTS,
		EMISSION_SHAPE_DIRECTED_POINTS,
		EMISSION_SHAPE_RING,
		EMISSION_SHAPE_MAX,
	};

private:
	bool emitting = false;
	bool active = false;

	using Particle = std::tuple<Transform2D, Color, std::array<real_t, 4>, real_t, Vector2, bool, real_t, real_t, real_t, real_t, Color, double, double, Color, uint32_t>;

	double time = 0.0;
	double frame_remainder = 0.0;
	int cycle = 0;
	bool do_redraw = false;

	RID mesh;
	RID multimesh;

	Vector<Particle> particles;
	Vector<float> particle_data;
	Vector<int> particle_order;


	//

	bool one_shot = false;

	double lifetime = 1.0;
	double pre_process_time = 0.0;
	real_t _request_process_time = 0.0;
	real_t _request_process_time_residual = 0.0;
	real_t explosiveness_ratio = 0.0;
	real_t randomness_ratio = 0.0;
	double lifetime_randomness = 0.0;
	double speed_scale = 1.0;
	bool local_coords = false;
	int fixed_fps = 0;
	bool fractional_delta = true;
	uint32_t seed = 0;
	bool use_fixed_seed = false;

	Transform2D inv_emission_transform;

#ifdef TOOLS_ENABLED
	bool show_gizmos = false;
#endif

	DrawOrder draw_order = DRAW_ORDER_INDEX;

	Ref<Texture2D> texture;

	////////

	Vector2 direction = Vector2(1, 0);
	real_t spread = 45.0;

	real_t parameters_min[PARAM_MAX] = {};
	real_t parameters_max[PARAM_MAX] = {};

	Ref<Curve> curve_parameters[PARAM_MAX];
	Color color;
	Ref<Gradient> color_ramp;
	Ref<Gradient> color_initial_ramp;

	bool particle_flags[PARTICLE_FLAG_MAX];

	EmissionShape emission_shape = EMISSION_SHAPE_POINT;
	real_t emission_sphere_radius = 1.0;
	Vector2 emission_rect_extents = Vector2(1, 1);
	Vector<Vector2> emission_points;
	Vector<Vector2> emission_normals;
	Vector<Color> emission_colors;
	real_t emission_ring_inner_radius = 0.8;
	real_t emission_ring_radius = 1.0;

	Ref<Curve> scale_curve_x;
	Ref<Curve> scale_curve_y;
	bool split_scale = false;

	Vector2 gravity = Vector2(0, 980);

	Ref<RandomNumberGenerator> rng;

	void _update_internal();
	void _particles_process(double p_delta);
	void _update_particle_data_buffer();
	void _set_emitting();

	Mutex update_mutex;

	bool interpolated_follow = false;
	Transform2D global_xform_curr;
	Transform2D global_xform_prev;

	void _update_render_thread();

	void _update_mesh_texture();

	void _set_do_redraw(bool p_do_redraw);

	void _texture_changed();

	void _refresh_interpolation_state();

protected:
#ifdef TOOLS_ENABLED
	void _draw_emission_gizmo();
#endif

#ifndef DISABLE_DEPRECATED
	void _restart_bind_compat_92089();
	void _request_particles_process_bind_compat_109142(real_t p_time);
	static void _bind_compatibility_methods();
#endif

public:
	void set_emitting(bool p_emitting);
	void set_amount(int p_amount);
	void set_lifetime(double p_lifetime);
	void set_one_shot(bool p_one_shot);
	void set_pre_process_time(double p_time);
	void set_explosiveness_ratio(real_t p_ratio);
	void set_randomness_ratio(real_t p_ratio);
	void set_lifetime_randomness(double p_random);
	void set_use_local_coordinates(bool p_enable);
	void set_speed_scale(double p_scale);

	bool is_emitting() const;
	int get_amount() const;
	double get_lifetime() const;
	bool get_one_shot() const;
	double get_pre_process_time() const;
	real_t get_explosiveness_ratio() const;
	real_t get_randomness_ratio() const;
	double get_lifetime_randomness() const;
	bool get_use_local_coordinates() const;
	double get_speed_scale() const;

	void set_fixed_fps(int p_count);
	int get_fixed_fps() const;

	void set_fractional_delta(bool p_enable);
	bool get_fractional_delta() const;

	void set_draw_order(DrawOrder p_order);
	DrawOrder get_draw_order() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

	void set_use_fixed_seed(bool p_use_fixed_seed);
	bool get_use_fixed_seed() const;

	void set_seed(uint32_t p_seed);
#ifdef TOOLS_ENABLED
	void set_show_gizmos(bool p_show_gizmos);
#endif
	uint32_t get_seed() const;

	void request_particles_process(
		real_t p_requested_process_time, real_t p_requested_process_time_residual = 0.);

	///////////////////

	void set_direction(Vector2 p_direction);
	Vector2 get_direction() const;

	void set_spread(real_t p_spread);
	real_t get_spread() const;

	real_t get_param_min(Parameter p_param) const;

	real_t get_param_max(Parameter p_param) const;

	Ref<Curve> get_param_curve(Parameter p_param) const;

	void set_color(const Color& p_color);
	Color get_color() const;

	void set_color_ramp(const Ref<Gradient>& p_ramp);
	Ref<Gradient> get_color_ramp() const;

	void set_color_initial_ramp(const Ref<Gradient>& p_ramp);
	Ref<Gradient> get_color_initial_ramp() const;

	void set_particle_flag(ParticleFlags p_particle_flag, bool p_enable);
	bool get_particle_flag(ParticleFlags p_particle_flag) const;

	void set_emission_shape(EmissionShape p_shape);
	void set_emission_sphere_radius(real_t p_radius);
	void set_emission_rect_extents(Vector2 p_extents);
	void set_emission_points(const Vector<Vector2>& p_points);
	void set_emission_normals(const Vector<Vector2>& p_normals);
	void set_emission_colors(const Vector<Color>& p_colors);
	void set_emission_ring_inner_radius(real_t p_inner_radius);
	void set_emission_ring_radius(real_t p_ring_radius);
	void set_scale_curve_x(Ref<Curve> p_scale_curve);
	void set_scale_curve_y(Ref<Curve> p_scale_curve);
	void set_split_scale(bool p_split_scale);

	EmissionShape get_emission_shape() const;
	real_t get_emission_sphere_radius() const;
	Vector2 get_emission_rect_extents() const;
	Vector<Vector2> get_emission_points() const;
	Vector<Vector2> get_emission_normals() const;
	Vector<Color> get_emission_colors() const;
	real_t get_emission_ring_inner_radius() const;
	real_t get_emission_ring_radius() const;
	Ref<Curve> get_scale_curve_x() const;
	Ref<Curve> get_scale_curve_y() const;
	bool get_split_scale();

	void set_gravity(const Vector2& p_gravity);
	Vector2 get_gravity() const;

	PackedStringArray get_configuration_warnings() const override;

	void restart(bool p_keep_seed = false);

	void convert_from_particles(Node* p_particles);

	CPUParticles2D() = default;
	~CPUParticles2D();
};

void CPUParticles2D::_restart_bind_compat_92089() { restart(false); }

void CPUParticles2D::_request_particles_process_bind_compat_109142(real_t p_time)
{
	request_particles_process(p_time, 0.);
}

void CPUParticles2D::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"

class GPUParticles2D : public Node2D
{
public:
	enum DrawOrder
	{
		DRAW_ORDER_INDEX,
		DRAW_ORDER_LIFETIME,
		DRAW_ORDER_REVERSE_LIFETIME,
	};

private:
	RID particles;

	bool emitting = false;
	bool active = false;
	bool signal_canceled = false;
	bool one_shot = false;
	int amount = 0;
	float amount_ratio = 1.0;
	double lifetime = 0.0;
	double pre_process_time = 0.0;
	real_t explosiveness_ratio = 0.0;
	real_t randomness_ratio = 0.0;
	double speed_scale = 0.0;
	Rect2 visibility_rect;
	bool local_coords = false;
	int fixed_fps = 0;
	bool fractional_delta = false;
	bool interpolate = true;
	float interp_to_end_factor = 0;
	Vector3 previous_velocity;
	Vector2 previous_position;
	uint32_t seed = 0;
	bool use_fixed_seed = false;
#ifdef TOOLS_ENABLED
	bool show_gizmos = false;
#endif
	Ref<Material> process_material;

	DrawOrder draw_order = DRAW_ORDER_LIFETIME;

	Ref<Texture2D> texture;

	void _update_particle_emission_transform();

	NodePath sub_emitter;
	real_t collision_base_size = 1.0;

	bool trail_enabled = false;
	double trail_lifetime = 0.3;
	int trail_sections = 8;
	int trail_section_subdivisions = 4;

	double time = 0.0;
	double emission_time = 0.0;
	double active_time = 0.0;

	RID mesh;

	void _attach_sub_emitter();

	void _texture_changed();

protected:
#ifdef TOOLS_ENABLED
	void _draw_emission_gizmo();
#endif
	void _update_collision_size();

#ifndef DISABLE_DEPRECATED
	void _restart_bind_compat_92089();
	void _request_particles_process_bind_compat_109142(real_t p_time);
	static void _bind_compatibility_methods();
#endif

public:
	void set_emitting(bool p_emitting);
	void set_amount(int p_amount);
	void set_lifetime(double p_lifetime);
	void set_one_shot(bool p_enable);
	void set_pre_process_time(double p_time);
	void set_explosiveness_ratio(real_t p_ratio);
	void set_randomness_ratio(real_t p_ratio);
	void set_visibility_rect(const Rect2& p_visibility_rect);
	void set_use_local_coordinates(bool p_enable);
	void set_process_material(const Ref<Material>& p_material);
	void set_speed_scale(double p_scale);
	void set_collision_base_size(real_t p_ratio);
	void set_trail_enabled(bool p_enabled);
	void set_trail_lifetime(double p_seconds);
	void set_trail_sections(int p_sections);
	void set_trail_section_subdivisions(int p_subdivisions);
	void set_interp_to_end(float p_interp);
	void request_particles_process(
		real_t p_requested_process_time, real_t p_requested_process_time_residual);

#ifdef TOOLS_ENABLED
	void set_show_gizmos(bool p_show_gizmos);
#endif

	bool is_emitting() const;
	int get_amount() const;
	double get_lifetime() const;
	bool get_one_shot() const;
	double get_pre_process_time() const;
	real_t get_explosiveness_ratio() const;
	real_t get_randomness_ratio() const;
	Rect2 get_visibility_rect() const;
	bool get_use_local_coordinates() const;
	Ref<Material> get_process_material() const;
	double get_speed_scale() const;

	real_t get_collision_base_size() const;
	bool is_trail_enabled() const;
	double get_trail_lifetime() const;
	int get_trail_sections() const;
	int get_trail_section_subdivisions() const;
	float get_interp_to_end() const;

	void set_fixed_fps(int p_count);
	int get_fixed_fps() const;

	void set_fractional_delta(bool p_enable);
	bool get_fractional_delta() const;

	void set_interpolate(bool p_enable);
	bool get_interpolate() const;

	void set_draw_order(DrawOrder p_order);
	DrawOrder get_draw_order() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

	void set_amount_ratio(float p_ratio);
	float get_amount_ratio() const;

	PackedStringArray get_configuration_warnings() const override;

	NodePath get_sub_emitter() const;

	void set_use_fixed_seed(bool p_use_fixed_seed);
	bool get_use_fixed_seed() const;

	void set_seed(uint32_t p_seed);
	uint32_t get_seed() const;

	enum EmitFlags
	{
		EMIT_FLAG_POSITION = RSE::PARTICLES_EMIT_FLAG_POSITION,
		EMIT_FLAG_ROTATION_SCALE = RSE::PARTICLES_EMIT_FLAG_ROTATION_SCALE,
		EMIT_FLAG_VELOCITY = RSE::PARTICLES_EMIT_FLAG_VELOCITY,
		EMIT_FLAG_COLOR = RSE::PARTICLES_EMIT_FLAG_COLOR,
		EMIT_FLAG_CUSTOM = RSE::PARTICLES_EMIT_FLAG_CUSTOM
	};

	void emit_particle(const Transform2D& p_transform, const Vector2& p_velocity,
		const Color& p_color, const Color& p_custom, uint32_t p_emit_flags);

	void restart(bool p_keep_seed = false);
	Rect2 capture_rect() const;
	void convert_from_particles(Node* p_particles);

	GPUParticles2D();
	~GPUParticles2D();
};

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void CPUParticles2D::set_emitting(bool p_emitting)
{
	if (emitting == p_emitting) {
		return;
	}

	if (p_emitting && !use_fixed_seed && one_shot) {
		set_seed(Math::rand());
	}

	emitting = p_emitting;
	if (emitting) {
		_set_emitting();
	}
}

void CPUParticles2D::_set_emitting()
{
	active = true;
	set_process_internal(true);
	// first update before rendering to avoid one frame delay after emitting starts
	if (time == 0) {
		_update_internal();
	}
}

void CPUParticles2D::set_amount(int p_amount)
{
	ERR_FAIL_COND_MSG(p_amount < 1, "Amount of particles must be greater than 0.");

	particles.resize(p_amount);
	{
		Particle* w = particles.ptrw();

		for (int i = 0; i < p_amount; i++) {
			std::get<5>(w[i]) = false;
		}
	}

	particle_data.resize((8 + 4 + 4) * p_amount);
	Renderer::multimesh_allocate_data(
		multimesh, p_amount, RSE::MULTIMESH_TRANSFORM_2D, true, true);

	particle_order.resize(p_amount);
}

void CPUParticles2D::set_lifetime(double p_lifetime)
{
	ERR_FAIL_COND_MSG(p_lifetime <= 0, "Particles lifetime must be greater than 0.");
	lifetime = p_lifetime;
}

void CPUParticles2D::set_one_shot(bool p_one_shot) { one_shot = p_one_shot; }

void CPUParticles2D::set_pre_process_time(double p_time) { pre_process_time = p_time; }

void CPUParticles2D::set_explosiveness_ratio(real_t p_ratio) { explosiveness_ratio = p_ratio; }

void CPUParticles2D::set_randomness_ratio(real_t p_ratio) { randomness_ratio = p_ratio; }

void CPUParticles2D::set_lifetime_randomness(double p_random) { lifetime_randomness = p_random; }

void CPUParticles2D::set_speed_scale(double p_scale) { speed_scale = p_scale; }

bool CPUParticles2D::is_emitting() const { return emitting; }

int CPUParticles2D::get_amount() const { return particles.size(); }

double CPUParticles2D::get_lifetime() const { return lifetime; }

bool CPUParticles2D::get_one_shot() const { return one_shot; }

double CPUParticles2D::get_pre_process_time() const { return pre_process_time; }

real_t CPUParticles2D::get_explosiveness_ratio() const { return explosiveness_ratio; }

real_t CPUParticles2D::get_randomness_ratio() const { return randomness_ratio; }

double CPUParticles2D::get_lifetime_randomness() const { return lifetime_randomness; }

bool CPUParticles2D::get_use_local_coordinates() const { return local_coords; }

double CPUParticles2D::get_speed_scale() const { return speed_scale; }

void CPUParticles2D::set_draw_order(DrawOrder p_order) { draw_order = p_order; }

CPUParticles2D::DrawOrder CPUParticles2D::get_draw_order() const { return draw_order; }

void CPUParticles2D::_refresh_interpolation_state()
{
	if (!is_inside_tree()) {
		return;
	}

	// The logic for whether to do an interpolated follow.
	// This is rather complex, but basically:
	// If project setting interpolation is ON and this particle system is in global mode,
	// we will follow the INTERPOLATED position rather than the actual position.
	// This is so that particles aren't generated AHEAD of the interpolated parent.
	bool follow = !local_coords && SceneTree::is_physics_interpolation_enabled();

	if (follow == interpolated_follow) {
		return;
	}

	interpolated_follow = follow;

	set_physics_process_internal(interpolated_follow);
}

Ref<Texture2D> CPUParticles2D::get_texture() const { return texture; }

void CPUParticles2D::set_fixed_fps(int p_count) { fixed_fps = p_count; }

int CPUParticles2D::get_fixed_fps() const { return fixed_fps; }

void CPUParticles2D::set_fractional_delta(bool p_enable) { fractional_delta = p_enable; }

bool CPUParticles2D::get_fractional_delta() const { return fractional_delta; }

void CPUParticles2D::restart(bool p_keep_seed)
{
	time = 0;
	frame_remainder = 0;
	cycle = 0;
	emitting = false;

	{
		int pc = particles.size();
		Particle* w = particles.ptrw();

		for (int i = 0; i < pc; i++) {
			std::get<5>(w[i]) = false;
		}
	}
	if (!p_keep_seed && !use_fixed_seed) {
		seed = Math::rand();
	}

	emitting = true;
	_set_emitting();
}

void CPUParticles2D::set_direction(Vector2 p_direction) { direction = p_direction; }

Vector2 CPUParticles2D::get_direction() const { return direction; }

void CPUParticles2D::set_spread(real_t p_spread) { spread = p_spread; }

real_t CPUParticles2D::get_spread() const { return spread; }

real_t CPUParticles2D::get_param_min(Parameter p_param) const
{
	ERR_FAIL_INDEX_V(p_param, PARAM_MAX, 0);

	return parameters_min[p_param];
}

real_t CPUParticles2D::get_param_max(Parameter p_param) const
{
	ERR_FAIL_INDEX_V(p_param, PARAM_MAX, 0);

	return parameters_max[p_param];
}

static void _adjust_curve_range_2d(const Ref<Curve>& p_curve, real_t p_min, real_t p_max)
{
	Ref<Curve> curve = p_curve;
	if (curve.is_null()) {
		return;
	}

	curve->ensure_default_setup(p_min, p_max);
}

Ref<Curve> CPUParticles2D::get_param_curve(Parameter p_param) const
{
	ERR_FAIL_INDEX_V(p_param, PARAM_MAX, Ref<Curve>());

	return curve_parameters[p_param];
}

void CPUParticles2D::set_color(const Color& p_color) { color = p_color; }

Color CPUParticles2D::get_color() const { return color; }

void CPUParticles2D::set_color_ramp(const Ref<Gradient>& p_ramp) { color_ramp = p_ramp; }

Ref<Gradient> CPUParticles2D::get_color_ramp() const { return color_ramp; }

void CPUParticles2D::set_color_initial_ramp(const Ref<Gradient>& p_ramp)
{
	color_initial_ramp = p_ramp;
}

Ref<Gradient> CPUParticles2D::get_color_initial_ramp() const { return color_initial_ramp; }

void CPUParticles2D::set_particle_flag(ParticleFlags p_particle_flag, bool p_enable)
{
	ERR_FAIL_INDEX(p_particle_flag, PARTICLE_FLAG_MAX);
	particle_flags[p_particle_flag] = p_enable;
}

bool CPUParticles2D::get_particle_flag(ParticleFlags p_particle_flag) const
{
	ERR_FAIL_INDEX_V(p_particle_flag, PARTICLE_FLAG_MAX, false);
	return particle_flags[p_particle_flag];
}

void CPUParticles2D::set_emission_points(const Vector<Vector2>& p_points)
{
	emission_points = p_points;
}

void CPUParticles2D::set_emission_normals(const Vector<Vector2>& p_normals)
{
	emission_normals = p_normals;
}

void CPUParticles2D::set_emission_colors(const Vector<Color>& p_colors)
{
	emission_colors = p_colors;
}

void CPUParticles2D::set_emission_ring_inner_radius(real_t p_inner_radius)
{
	emission_ring_inner_radius = p_inner_radius;
}

void CPUParticles2D::set_emission_ring_radius(real_t p_ring_radius)
{
	emission_ring_radius = p_ring_radius;
}

real_t CPUParticles2D::get_emission_sphere_radius() const { return emission_sphere_radius; }

Vector2 CPUParticles2D::get_emission_rect_extents() const { return emission_rect_extents; }

Vector<Vector2> CPUParticles2D::get_emission_points() const { return emission_points; }

Vector<Vector2> CPUParticles2D::get_emission_normals() const { return emission_normals; }

Vector<Color> CPUParticles2D::get_emission_colors() const { return emission_colors; }

real_t CPUParticles2D::get_emission_ring_inner_radius() const { return emission_ring_inner_radius; }

real_t CPUParticles2D::get_emission_ring_radius() const { return emission_ring_radius; }

CPUParticles2D::EmissionShape CPUParticles2D::get_emission_shape() const { return emission_shape; }

void CPUParticles2D::set_gravity(const Vector2& p_gravity) { gravity = p_gravity; }

Vector2 CPUParticles2D::get_gravity() const { return gravity; }

void CPUParticles2D::set_scale_curve_x(Ref<Curve> p_scale_curve) { scale_curve_x = p_scale_curve; }

void CPUParticles2D::set_scale_curve_y(Ref<Curve> p_scale_curve) { scale_curve_y = p_scale_curve; }

Ref<Curve> CPUParticles2D::get_scale_curve_x() const { return scale_curve_x; }

Ref<Curve> CPUParticles2D::get_scale_curve_y() const { return scale_curve_y; }

bool CPUParticles2D::get_split_scale() { return split_scale; }

void CPUParticles2D::set_use_fixed_seed(bool p_use_fixed_seed)
{
	if (p_use_fixed_seed == use_fixed_seed) {
		return;
	}
	use_fixed_seed = p_use_fixed_seed;
}

bool CPUParticles2D::get_use_fixed_seed() const { return use_fixed_seed; }

void CPUParticles2D::set_seed(uint32_t p_seed) { seed = p_seed; }

uint32_t CPUParticles2D::get_seed() const { return seed; }

void CPUParticles2D::request_particles_process(
	real_t p_request_process_time, real_t p_request_process_time_residual)
{
	_request_process_time = p_request_process_time;
	_request_process_time_residual = p_request_process_time_residual;
	_update_internal();
}

static uint32_t idhash(uint32_t x)
{
	x = ((x >> uint32_t(16)) ^ x) * uint32_t(0x45d9f3b);
	x = ((x >> uint32_t(16)) ^ x) * uint32_t(0x45d9f3b);
	x = (x >> uint32_t(16)) ^ x;
	return x;
}

static real_t rand_from_seed(uint32_t& seed)
{
	int k;
	int s = int(seed);
	if (s == 0) {
		s = 305420679;
	}
	k = s / 127773;
	s = 16807 * (s - k * 127773) - 2836 * k;
	if (s < 0) {
		s += 2147483647;
	}
	seed = uint32_t(s);
	return (seed % uint32_t(65536)) / 65535.0;
}

void CPUParticles2D::_update_internal()
{
	if (particles.is_empty() || !is_visible_in_tree()) {
		_set_do_redraw(false);
		return;
	}

	// Change update mode?
	_refresh_interpolation_state();

	double delta = get_process_delta_time();
	if (!active && !emitting) {
		set_process_internal(false);
		_set_do_redraw(false);

		// reset variables
		time = 0;
		frame_remainder = 0;
		cycle = 0;
		return;
	}

	_set_do_redraw(true);
	{
		float todo = time == 0 ? pre_process_time : 0;
		todo = todo > _request_process_time ? todo : _request_process_time;
		todo = todo > _request_process_time_residual ? todo : _request_process_time_residual;

		if (todo > 0.0) {
			real_t frame_time;
			if (fixed_fps > 0) {
				frame_time = 1.0 / fixed_fps;
			}
			else {
				frame_time = 1.0 / 30.0;
			}

			float tmp_scale = speed_scale;
			// We need this otherwise the speed scale of the particle system influences the `todo`.
			speed_scale = 1.0;
			if (time == 0) {
				todo = pre_process_time;
				while (todo > 0.0) {
					_particles_process(frame_time > todo ? todo : frame_time);
					todo -= frame_time;
				}
			}
			if (_request_process_time > 0.0) {
				todo = _request_process_time;
				emitting = true;
				while (todo > 0.0) {
					_particles_process(frame_time > todo ? todo : frame_time);
					todo -= frame_time;
				}
			}
			if (_request_process_time_residual > 0.0) {
				emitting = false;
				todo = _request_process_time_residual;
				while (todo > 0.0) {
					_particles_process(frame_time > todo ? todo : frame_time);
					todo -= frame_time;
				}
			}
			speed_scale = tmp_scale;
		}
		_request_process_time = 0;
		_request_process_time_residual = 0;
	}
	double frame_time;
	if (fixed_fps > 0) {
		frame_time = 1.0 / fixed_fps;
	}
	else {
		frame_time = 1.0 / 30.0;
	}
	if (fixed_fps > 0) {
		double decr = frame_time;

		double ldelta = delta;
		if (ldelta > 0.1) { // avoid recursive stalls if fps goes below 10
			ldelta = 0.1;
		}
		else if (ldelta < 0.0) {
			ldelta = 0.0;
		}
		double todo = frame_remainder + ldelta;

		while (todo >= frame_time) {
			_particles_process(frame_time);
			todo -= decr;
		}
		frame_remainder = todo;

	}
	else {
		_particles_process(delta);
	}

	_update_particle_data_buffer();
}

void CPUParticles2D::_particles_process(double p_delta)
{
	p_delta *= speed_scale;

	int pcount = particles.size();
	Particle* w = particles.ptrw();

	Particle* parray = w;

	double prev_time = time;
	time += p_delta;
	if (time > lifetime) {
		time = Math::fmod(time, lifetime);
		cycle++;
		if (one_shot && cycle > 0) {
			set_emitting(false);
		}
	}

	Transform2D emission_xform;
	Transform2D velocity_xform;
	if (!local_coords) {
		if (!interpolated_follow) {
			emission_xform = get_global_transform();
		}
		else {
			TransformInterpolator::interpolate_transform_2d(global_xform_prev,
				global_xform_curr, emission_xform,
				Engine::get_physics_interpolation_fraction());
		}
		velocity_xform = emission_xform;
		velocity_xform[2] = Vector2();
	}

	double system_phase = time / lifetime;

	bool should_be_active = false;
	for (int i = 0; i < pcount; i++) {
		Particle& p = parray[i];

		if (!emitting && !std::get<5>(p)) {
			continue;
		}

		double local_delta = p_delta;

		// The phase is a ratio between 0 (birth) and 1 (end of life) for each particle.
		// While we use time in tests later on, for randomness we use the phase as done in the
		// original shader code, and we later multiply by lifetime to get the time.
		double restart_phase = double(i) / double(pcount);

		if (randomness_ratio > 0.0) {
			uint32_t _seed = cycle;
			if (restart_phase >= system_phase) {
				_seed -= uint32_t(1);
			}
			_seed *= uint32_t(pcount);
			_seed += uint32_t(i);
			double random = double(idhash(_seed) % uint32_t(65536)) / 65536.0;
			restart_phase += randomness_ratio * random * 1.0 / double(pcount);
		}

		restart_phase *= (1.0 - explosiveness_ratio);
		double restart_time = restart_phase * lifetime;
		bool restart = false;

		if (time > prev_time) {
			// restart_time >= prev_time is used so particles emit in the first frame they are
			// processed

			if (restart_time >= prev_time && restart_time < time) {
				restart = true;
				if (fractional_delta) {
					local_delta = time - restart_time;
				}
			}

		}
		else if (local_delta > 0.0) {
			if (restart_time >= prev_time) {
				restart = true;
				if (fractional_delta) {
					local_delta = lifetime - restart_time + time;
				}

			}
			else if (restart_time < time) {
				restart = true;
				if (fractional_delta) {
					local_delta = time - restart_time;
				}
			}
		}

		if (std::get<11>(p) * (1.0 - explosiveness_ratio) > std::get<12>(p)) {
			restart = true;
		}

		float tv = 0.0;

		if (restart) {
			if (!emitting) {
				std::get<5>(p) = false;
				continue;
			}
			std::get<5>(p) = true;

			/*real_t tex_linear_velocity = 0;
			if (curve_parameters[PARAM_INITIAL_LINEAR_VELOCITY].is_valid()) {
				tex_linear_velocity = curve_parameters[PARAM_INITIAL_LINEAR_VELOCITY]->sample(0);
			}*/

			real_t tex_angle = 1.0;
			if (curve_parameters[PARAM_ANGLE].is_valid()) {
				tex_angle = curve_parameters[PARAM_ANGLE]->sample(tv);
			}

			real_t tex_anim_offset = 1.0;
			if (curve_parameters[PARAM_ANGLE].is_valid()) {
				tex_anim_offset = curve_parameters[PARAM_ANGLE]->sample(tv);
			}

			std::get<14>(p) = seed + uint32_t(i) + i + cycle;
			rng->set_seed(std::get<14>(p));

			std::get<6>(p) = rng->randf();
			std::get<7>(p) = rng->randf();
			std::get<8>(p) = rng->randf();
			std::get<9>(p) = rng->randf();

			if (color_initial_ramp.is_valid()) {
				std::get<10>(p) = color_initial_ramp->get_color_at_offset(rng->randf());
			}
			else {
				std::get<10>(p) = Color(1, 1, 1, 1);
			}

			real_t angle1_rad =
				direction.angle() + Math::deg_to_rad((rng->randf() * 2.0 - 1.0) * spread);
			Vector2 rot = Vector2(Math::cos(angle1_rad), Math::sin(angle1_rad));
			std::get<4>(p) = rot * Math::lerp(parameters_min[PARAM_INITIAL_LINEAR_VELOCITY],
								   parameters_max[PARAM_INITIAL_LINEAR_VELOCITY], rng->randf());

			real_t base_angle = tex_angle * Math::lerp(parameters_min[PARAM_ANGLE],
												parameters_max[PARAM_ANGLE], std::get<6>(p));
			std::get<3>(p) = Math::deg_to_rad(base_angle);

			std::get<2>(p)[0] = 0.0; // unused
			std::get<2>(p)[1] = 0.0; // phase [0..1]
			std::get<2>(p)[2] =
				tex_anim_offset * Math::lerp(parameters_min[PARAM_ANIM_OFFSET],
									  parameters_max[PARAM_ANIM_OFFSET], std::get<9>(p));
			std::get<2>(p)[3] = (1.0 - rng->randf() * lifetime_randomness);
			std::get<0>(p) = Transform2D();
			std::get<11>(p) = 0;
			std::get<12>(p) = lifetime * std::get<2>(p)[3];
			std::get<13>(p) = Color(1, 1, 1, 1);

			switch (emission_shape) {
			case EMISSION_SHAPE_POINT: {
				// do none
			} break;
			case EMISSION_SHAPE_SPHERE: {
				real_t t = Math::TAU * rng->randf();
				real_t radius = emission_sphere_radius * rng->randf();
				std::get<0>(p)[2] = Vector2(Math::cos(t), Math::sin(t)) * radius;
			} break;
			case EMISSION_SHAPE_SPHERE_SURFACE: {
				real_t s = rng->randf(), t = Math::TAU * rng->randf();
				real_t radius = emission_sphere_radius * Math::sqrt(1.0 - s * s);
				std::get<0>(p)[2] = Vector2(Math::cos(t), Math::sin(t)) * radius;
			} break;
			case EMISSION_SHAPE_RECTANGLE: {
				std::get<0>(p)[2] = Vector2(rng->randf() * 2.0 - 1.0, rng->randf() * 2.0 - 1.0) *
								 emission_rect_extents;
			} break;
			case EMISSION_SHAPE_POINTS:
			case EMISSION_SHAPE_DIRECTED_POINTS: {
				int pc = emission_points.size();
				if (pc == 0) {
					break;
				}

				int random_idx = Math::rand() % pc;

				std::get<0>(p)[2] = emission_points.get(random_idx);

				if (emission_shape == EMISSION_SHAPE_DIRECTED_POINTS &&
					emission_normals.size() == pc) {
					Vector2 normal = emission_normals.get(random_idx);
					Transform2D m2;
					m2.columns[0] = normal;
					m2.columns[1] = normal.orthogonal();
					std::get<4>(p) = m2.basis_xform(std::get<4>(p));
				}

				if (emission_colors.size() == pc) {
					std::get<13>(p) = emission_colors.get(random_idx);
				}
			} break;
			case EMISSION_SHAPE_RING: {
				real_t t = Math::TAU * Math::randf();
				real_t outer_sq = emission_ring_radius * emission_ring_radius;
				real_t inner_sq = emission_ring_inner_radius * emission_ring_inner_radius;
				real_t radius = Math::sqrt(Math::randf() * (outer_sq - inner_sq) + inner_sq);
				std::get<0>(p)[2] = Vector2(Math::cos(t), Math::sin(t)) * radius;
			} break;
			case EMISSION_SHAPE_MAX: { // Max value for validity check.
				break;
			}
			}

			if (!local_coords) {
				std::get<4>(p) = velocity_xform.xform(std::get<4>(p));
				std::get<0>(p) = emission_xform * std::get<0>(p);
			}

		}
		else if (!std::get<5>(p)) {
			continue;
		}
		else if (std::get<11>(p) >= std::get<12>(p)) {
			std::get<5>(p) = false;
			tv = 1.0;
		}
		else {
			uint32_t _seed = std::get<14>(p);
			std::get<11>(p) += local_delta;
			std::get<2>(p)[1] = std::get<11>(p) / lifetime;
			tv = std::get<11>(p) / std::get<12>(p);

			real_t tex_linear_velocity = 1.0;
			if (curve_parameters[PARAM_INITIAL_LINEAR_VELOCITY].is_valid()) {
				tex_linear_velocity = curve_parameters[PARAM_INITIAL_LINEAR_VELOCITY]->sample(tv);
			}

			real_t tex_orbit_velocity = 1.0;
			if (curve_parameters[PARAM_ORBIT_VELOCITY].is_valid()) {
				tex_orbit_velocity = curve_parameters[PARAM_ORBIT_VELOCITY]->sample(tv);
			}

			real_t tex_angular_velocity = 1.0;
			if (curve_parameters[PARAM_ANGULAR_VELOCITY].is_valid()) {
				tex_angular_velocity = curve_parameters[PARAM_ANGULAR_VELOCITY]->sample(tv);
			}

			real_t tex_linear_accel = 1.0;
			if (curve_parameters[PARAM_LINEAR_ACCEL].is_valid()) {
				tex_linear_accel = curve_parameters[PARAM_LINEAR_ACCEL]->sample(tv);
			}

			real_t tex_tangential_accel = 1.0;
			if (curve_parameters[PARAM_TANGENTIAL_ACCEL].is_valid()) {
				tex_tangential_accel = curve_parameters[PARAM_TANGENTIAL_ACCEL]->sample(tv);
			}

			real_t tex_radial_accel = 1.0;
			if (curve_parameters[PARAM_RADIAL_ACCEL].is_valid()) {
				tex_radial_accel = curve_parameters[PARAM_RADIAL_ACCEL]->sample(tv);
			}

			real_t tex_damping = 1.0;
			if (curve_parameters[PARAM_DAMPING].is_valid()) {
				tex_damping = curve_parameters[PARAM_DAMPING]->sample(tv);
			}

			real_t tex_angle = 1.0;
			if (curve_parameters[PARAM_ANGLE].is_valid()) {
				tex_angle = curve_parameters[PARAM_ANGLE]->sample(tv);
			}
			real_t tex_anim_speed = 1.0;
			if (curve_parameters[PARAM_ANIM_SPEED].is_valid()) {
				tex_anim_speed = curve_parameters[PARAM_ANIM_SPEED]->sample(tv);
			}

			real_t tex_anim_offset = 1.0;
			if (curve_parameters[PARAM_ANIM_OFFSET].is_valid()) {
				tex_anim_offset = curve_parameters[PARAM_ANIM_OFFSET]->sample(tv);
			}

			Vector2 force = gravity;
			Vector2 pos = std::get<0>(p)[2];

			// apply linear acceleration
			force += std::get<4>(p).length() > 0.0f
						 ? std::get<4>(p).normalized() * tex_linear_accel *
							   Math::lerp(parameters_min[PARAM_LINEAR_ACCEL],
								   parameters_max[PARAM_LINEAR_ACCEL], rand_from_seed(_seed))
						 : Vector2();
			// apply radial acceleration
			Vector2 org = emission_xform[2];
			Vector2 diff = pos - org;
			force += diff.length() > 0.0f
						 ? diff.normalized() *
							   (tex_radial_accel)*Math::lerp(parameters_min[PARAM_RADIAL_ACCEL],
								   parameters_max[PARAM_RADIAL_ACCEL], rand_from_seed(_seed))
						 : Vector2();
			// apply tangential acceleration;
			Vector2 yx = Vector2(diff.y, diff.x);
			force +=
				yx.length() > 0.0f
					? (yx * Vector2(-1.0f, 1.0f)).normalized() *
						  (tex_tangential_accel * Math::lerp(parameters_min[PARAM_TANGENTIAL_ACCEL],
													  parameters_max[PARAM_TANGENTIAL_ACCEL],
													  rand_from_seed(_seed)))
					: Vector2();
			// apply attractor forces
			std::get<4>(p) += force * local_delta;
			// orbit velocity
			real_t orbit_amount = tex_orbit_velocity *
								  Math::lerp(parameters_min[PARAM_ORBIT_VELOCITY],
									  parameters_max[PARAM_ORBIT_VELOCITY], rand_from_seed(_seed));
			if (orbit_amount != 0.0) {
				real_t ang = orbit_amount * local_delta * Math::TAU;
				// Not sure why the ParticleProcessMaterial code uses a clockwise rotation matrix,
				// but we use -ang here to reproduce its behavior.
				Transform2D rot = Transform2D(-ang, Vector2());
				std::get<0>(p)[2] -= diff;
				std::get<0>(p)[2] += rot.basis_xform(diff);
			}
			if (curve_parameters[PARAM_INITIAL_LINEAR_VELOCITY].is_valid()) {
				std::get<4>(p) = std::get<4>(p).normalized() * tex_linear_velocity;
			}

			if (parameters_max[PARAM_DAMPING] + tex_damping > 0.0) {
				real_t v = std::get<4>(p).length();
				real_t damp =
					tex_damping * Math::lerp(parameters_min[PARAM_DAMPING],
									  parameters_max[PARAM_DAMPING], rand_from_seed(_seed));
				v -= damp * local_delta;
				if (v < 0.0) {
					std::get<4>(p) = Vector2();
				}
				else {
					std::get<4>(p) = std::get<4>(p).normalized() * v;
				}
			}
			real_t base_angle = (tex_angle)*Math::lerp(
				parameters_min[PARAM_ANGLE], parameters_max[PARAM_ANGLE], std::get<6>(p));
			base_angle += std::get<2>(p)[1] * lifetime * tex_angular_velocity *
						  Math::lerp(parameters_min[PARAM_ANGULAR_VELOCITY],
							  parameters_max[PARAM_ANGULAR_VELOCITY], rand_from_seed(_seed));
			std::get<3>(p) = Math::deg_to_rad(base_angle); // angle
			std::get<2>(p)[2] =
				tex_anim_offset * Math::lerp(parameters_min[PARAM_ANIM_OFFSET],
									  parameters_max[PARAM_ANIM_OFFSET], std::get<9>(p)) +
				tv * tex_anim_speed *
					Math::lerp(parameters_min[PARAM_ANIM_SPEED], parameters_max[PARAM_ANIM_SPEED],
						rand_from_seed(_seed));
		}
		// apply color
		// apply hue rotation

		Vector2 tex_scale = Vector2(1.0, 1.0);
		if (split_scale) {
			if (scale_curve_x.is_valid()) {
				tex_scale.x = scale_curve_x->sample(tv);
			}
			else {
				tex_scale.x = 1.0;
			}
			if (scale_curve_y.is_valid()) {
				tex_scale.y = scale_curve_y->sample(tv);
			}
			else {
				tex_scale.y = 1.0;
			}
		}
		else {
			if (curve_parameters[PARAM_SCALE].is_valid()) {
				real_t tmp_scale = curve_parameters[PARAM_SCALE]->sample(tv);
				tex_scale.x = tmp_scale;
				tex_scale.y = tmp_scale;
			}
		}

		real_t tex_hue_variation = 0.0;
		if (curve_parameters[PARAM_HUE_VARIATION].is_valid()) {
			tex_hue_variation = curve_parameters[PARAM_HUE_VARIATION]->sample(tv);
		}

		real_t hue_rot_angle = (tex_hue_variation)*Math::TAU *
							   Math::lerp(parameters_min[PARAM_HUE_VARIATION],
								   parameters_max[PARAM_HUE_VARIATION], std::get<8>(p));
		real_t hue_rot_c = Math::cos(hue_rot_angle);
		real_t hue_rot_s = Math::sin(hue_rot_angle);

		Basis hue_rot_mat;
		{
			Basis mat1(0.299, 0.587, 0.114, 0.299, 0.587, 0.114, 0.299, 0.587, 0.114);
			Basis mat2(0.701, -0.587, -0.114, -0.299, 0.413, -0.114, -0.300, -0.588, 0.886);
			Basis mat3(0.168, 0.330, -0.497, -0.328, 0.035, 0.292, 1.250, -1.050, -0.203);

			for (int j = 0; j < 3; j++) {
				hue_rot_mat[j] = mat1[j] + mat2[j] * hue_rot_c + mat3[j] * hue_rot_s;
			}
		}

		if (color_ramp.is_valid()) {
			std::get<1>(p) = color_ramp->get_color_at_offset(tv) * color;
		}
		else {
			std::get<1>(p) = color;
		}

		Vector3 color_rgb = hue_rot_mat.xform_inv(Vector3(std::get<1>(p).r, std::get<1>(p).g, std::get<1>(p).b));
		std::get<1>(p).r = color_rgb.x;
		std::get<1>(p).g = color_rgb.y;
		std::get<1>(p).b = color_rgb.z;

		std::get<1>(p) *= std::get<13>(p) * std::get<10>(p);

		if (particle_flags[PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY]) {
			if (std::get<4>(p).length() > 0.0f) {
				std::get<0>(p).columns[1] = std::get<4>(p);
			}

			std::get<0>(p).columns[1] = std::get<0>(p).columns[1].normalized();
			std::get<0>(p).columns[0] = std::get<0>(p).columns[1].orthogonal();
		}
		else {
			std::get<0>(p).columns[0] = Vector2(Math::cos(std::get<3>(p)), -Math::sin(std::get<3>(p)));
			std::get<0>(p).columns[1] = Vector2(Math::sin(std::get<3>(p)), Math::cos(std::get<3>(p)));
		}

		// scale by scale
		Vector2 base_scale = tex_scale * Math::lerp(parameters_min[PARAM_SCALE],
											 parameters_max[PARAM_SCALE], std::get<7>(p));
		if (base_scale.x < 0.00001) {
			base_scale.x = 0.00001;
		}
		if (base_scale.y < 0.00001) {
			base_scale.y = 0.00001;
		}
		std::get<0>(p).columns[0] *= base_scale.x;
		std::get<0>(p).columns[1] *= base_scale.y;

		std::get<0>(p)[2] += std::get<4>(p) * local_delta;

		should_be_active = true;
	}
	if (!Math::is_equal_approx(time, 0.0) && active && !should_be_active) {
		active = false;
	}
}

void CPUParticles2D::_update_particle_data_buffer()
{
	MutexLock lock(update_mutex);

	int pc = particles.size();

	int* ow;
	int* order = nullptr;

	float* w = particle_data.ptrw();
	const Particle* r = particles.ptr();
	float* ptr = w;

	if (draw_order != DRAW_ORDER_INDEX) {
		ow = particle_order.ptrw();
		order = ow;

		for (int i = 0; i < pc; i++) {
			order[i] = i;
		}
		if (draw_order == DRAW_ORDER_LIFETIME) {
			auto life_cmp = [r](int p_a, int p_b) { return std::get<11>(r[p_a]) > std::get<11>(r[p_b]); };
			SortArray<int, decltype(life_cmp)> sorter{ life_cmp };
			sorter.sort(order, pc);
		}
	}

	for (int i = 0; i < pc; i++) {
		int idx = order ? order[i] : i;

		Transform2D t = std::get<0>(r[idx]);

		if (!local_coords) {
			t = inv_emission_transform * t;
		}

		if (std::get<5>(r[idx])) {
			ptr[0] = t.columns[0][0];
			ptr[1] = t.columns[1][0];
			ptr[2] = 0;
			ptr[3] = t.columns[2][0];
			ptr[4] = t.columns[0][1];
			ptr[5] = t.columns[1][1];
			ptr[6] = 0;
			ptr[7] = t.columns[2][1];

		}
		else {
			memset(ptr, 0, sizeof(float) * 8);
		}

		Color c = std::get<1>(r[idx]);

		ptr[8] = c.r;
		ptr[9] = c.g;
		ptr[10] = c.b;
		ptr[11] = c.a;

		ptr[12] = std::get<2>(r[idx])[0];
		ptr[13] = std::get<2>(r[idx])[1];
		ptr[14] = std::get<2>(r[idx])[2];
		ptr[15] = std::get<2>(r[idx])[3];

		ptr += 16;
	}
}

void CPUParticles2D::_update_render_thread()
{
	MutexLock lock(update_mutex);

	Renderer::multimesh_set_buffer(multimesh, particle_data);
}

#ifdef TOOLS_ENABLED
void CPUParticles2D::_draw_emission_gizmo()
{
	Color emission_ring_color = Color(0.8, 0.7, 0.4, 0.4);
	Transform2D gizmo_transform;
	if (!local_coords) {
		gizmo_transform = get_global_transform();
	}

	draw_set_transform_matrix(gizmo_transform);

	switch (emission_shape) {
	case CPUParticles2D::EMISSION_SHAPE_RECTANGLE:
		draw_rect(
			Rect2(-emission_rect_extents, emission_rect_extents * 2.0), emission_ring_color, false);
		break;
	case CPUParticles2D::EMISSION_SHAPE_SPHERE:
	case CPUParticles2D::EMISSION_SHAPE_SPHERE_SURFACE:
		draw_circle(Vector2(), emission_sphere_radius, emission_ring_color, false);
		break;
	default:

		break;
	}
}
#endif

CPUParticles2D::~CPUParticles2D()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(multimesh);
	Renderer::free_rid(mesh);
}

void CPUParticles2D::_set_do_redraw(bool p_do_redraw) {}

PackedStringArray CPUParticles2D::get_configuration_warnings() const { return PackedStringArray(); }

// --- gpu_particles_2d.compat.inc ---
#ifndef DISABLE_DEPRECATED

void GPUParticles2D::_restart_bind_compat_92089() { restart(false); }

void GPUParticles2D::_request_particles_process_bind_compat_109142(real_t p_time)
{
	request_particles_process(p_time, 0.);
}

void GPUParticles2D::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"

void GPUParticles2D::set_emitting(bool p_emitting)
{
	// Do not return even if `p_emitting == emitting` because `emitting` is just an approximation.

	if (p_emitting && p_emitting != emitting && !use_fixed_seed && one_shot) {
		set_seed(Math::rand());
	}
	if (p_emitting && one_shot) {
		if (!active && !emitting) {
			// Last cycle ended.
			active = true;
			time = 0;
			signal_canceled = false;
			emission_time = lifetime;
			active_time = lifetime * (2 - explosiveness_ratio);
		}
		else {
			signal_canceled = true;
		}
		set_process_internal(true);
	}
	else if (!p_emitting) {
		if (one_shot) {
			set_process_internal(true);
		}
		else {
			set_process_internal(false);
		}
	}

	emitting = p_emitting;
	Renderer::particles_set_emitting(particles, p_emitting);
}

void GPUParticles2D::set_amount(int p_amount)
{
	ERR_FAIL_COND_MSG(p_amount < 1, "Amount of particles cannot be smaller than 1.");
	amount = p_amount;
	Renderer::particles_set_amount(particles, amount);
}

void GPUParticles2D::set_lifetime(double p_lifetime)
{
	ERR_FAIL_COND_MSG(p_lifetime <= 0, "Particles lifetime must be greater than 0.");
	lifetime = p_lifetime;
	Renderer::particles_set_lifetime(particles, lifetime);
}

void GPUParticles2D::set_one_shot(bool p_enable)
{
	one_shot = p_enable;
	Renderer::particles_set_one_shot(particles, one_shot);

	if (is_emitting()) {
		set_process_internal(true);
		if (!one_shot) {
			Renderer::particles_restart(particles);
		}
	}

	if (!one_shot) {
		set_process_internal(false);
	}
}

void GPUParticles2D::set_pre_process_time(double p_time)
{
	pre_process_time = p_time;
	Renderer::particles_set_pre_process_time(particles, pre_process_time);
}

void GPUParticles2D::set_explosiveness_ratio(real_t p_ratio)
{
	explosiveness_ratio = p_ratio;
	Renderer::particles_set_explosiveness_ratio(particles, explosiveness_ratio);
}

void GPUParticles2D::set_randomness_ratio(real_t p_ratio)
{
	randomness_ratio = p_ratio;
	Renderer::particles_set_randomness_ratio(particles, randomness_ratio);
}

void GPUParticles2D::set_use_local_coordinates(bool p_enable)
{
	local_coords = p_enable;
	Renderer::particles_set_use_local_coordinates(particles, local_coords);
	set_notify_transform(!p_enable);
	if (!p_enable && is_inside_tree()) {
		_update_particle_emission_transform();
	}
}

void GPUParticles2D::_update_particle_emission_transform()
{
	Transform2D xf2d = get_global_transform();
	Transform3D xf;
	xf.basis.set_column(0, Vector3(xf2d.columns[0].x, xf2d.columns[0].y, 0));
	xf.basis.set_column(1, Vector3(xf2d.columns[1].x, xf2d.columns[1].y, 0));
	xf.set_origin(Vector3(xf2d.get_origin().x, xf2d.get_origin().y, 0));

	Renderer::particles_set_emission_transform(particles, xf);
}

void GPUParticles2D::set_interp_to_end(float p_interp)
{
	interp_to_end_factor = CLAMP(p_interp, 0.0, 1.0);
	Renderer::particles_set_interp_to_end(particles, interp_to_end_factor);
}

bool GPUParticles2D::is_trail_enabled() const { return trail_enabled; }

double GPUParticles2D::get_trail_lifetime() const { return trail_lifetime; }

void GPUParticles2D::_update_collision_size()
{
	real_t csize = collision_base_size;

	if (texture.is_valid()) {
		csize *=
			(texture->get_width() + texture->get_height()) / 4.0; // half size since its a radius
	}

	Renderer::particles_set_collision_base_size(particles, csize);
}

void GPUParticles2D::set_collision_base_size(real_t p_size)
{
	collision_base_size = p_size;
	_update_collision_size();
}

real_t GPUParticles2D::get_collision_base_size() const { return collision_base_size; }

void GPUParticles2D::set_speed_scale(double p_scale)
{
	speed_scale = p_scale;
	Renderer::particles_set_speed_scale(particles, p_scale);
}

bool GPUParticles2D::is_emitting() const { return emitting; }

int GPUParticles2D::get_amount() const { return amount; }

double GPUParticles2D::get_lifetime() const { return lifetime; }

int GPUParticles2D::get_trail_sections() const { return trail_sections; }

int GPUParticles2D::get_trail_section_subdivisions() const { return trail_section_subdivisions; }

bool GPUParticles2D::get_one_shot() const { return one_shot; }

double GPUParticles2D::get_pre_process_time() const { return pre_process_time; }

real_t GPUParticles2D::get_explosiveness_ratio() const { return explosiveness_ratio; }

real_t GPUParticles2D::get_randomness_ratio() const { return randomness_ratio; }

Rect2 GPUParticles2D::get_visibility_rect() const { return visibility_rect; }

bool GPUParticles2D::get_use_local_coordinates() const { return local_coords; }

Ref<Material> GPUParticles2D::get_process_material() const { return process_material; }

double GPUParticles2D::get_speed_scale() const { return speed_scale; }

void GPUParticles2D::set_draw_order(DrawOrder p_order)
{
	draw_order = p_order;
	Renderer::particles_set_draw_order(particles, RSE::ParticlesDrawOrder(p_order));
}

GPUParticles2D::DrawOrder GPUParticles2D::get_draw_order() const { return draw_order; }

void GPUParticles2D::set_fixed_fps(int p_count)
{
	fixed_fps = p_count;
	Renderer::particles_set_fixed_fps(particles, p_count);
}

int GPUParticles2D::get_fixed_fps() const { return fixed_fps; }

void GPUParticles2D::set_fractional_delta(bool p_enable)
{
	fractional_delta = p_enable;
	Renderer::particles_set_fractional_delta(particles, p_enable);
}

bool GPUParticles2D::get_fractional_delta() const { return fractional_delta; }

void GPUParticles2D::set_interpolate(bool p_enable)
{
	interpolate = p_enable;
	Renderer::particles_set_interpolate(particles, p_enable);
}

bool GPUParticles2D::get_interpolate() const { return interpolate; }

float GPUParticles2D::get_interp_to_end() const { return interp_to_end_factor; }

void GPUParticles2D::set_use_fixed_seed(bool p_use_fixed_seed)
{
	if (p_use_fixed_seed == use_fixed_seed) {
		return;
	}
	use_fixed_seed = p_use_fixed_seed;
}

bool GPUParticles2D::get_use_fixed_seed() const { return use_fixed_seed; }

void GPUParticles2D::set_seed(uint32_t p_seed)
{
	seed = p_seed;
	Renderer::particles_set_seed(particles, p_seed);
}

uint32_t GPUParticles2D::get_seed() const { return seed; }

void GPUParticles2D::request_particles_process(
	real_t p_requested_process_time, real_t p_request_process_time_residual)
{
	Renderer::particles_request_process_time(
		particles, p_requested_process_time, p_request_process_time_residual);
	if (p_requested_process_time > 0.0) {
		emitting = true;
		Renderer::particles_set_emitting(particles, true);
	}
	if (p_request_process_time_residual > 0.0) {
		emitting = false;
	}
}

Rect2 GPUParticles2D::capture_rect() const
{
	AABB aabb = Renderer::particles_get_current_aabb(particles);
	Rect2 r;
	r.position.x = aabb.position.x;
	r.position.y = aabb.position.y;
	r.size.x = aabb.size.x;
	r.size.y = aabb.size.y;
	return r;
}

Ref<Texture2D> GPUParticles2D::get_texture() const { return texture; }

void GPUParticles2D::emit_particle(const Transform2D& p_transform2d, const Vector2& p_velocity2d,
	const Color& p_color, const Color& p_custom, uint32_t p_emit_flags)
{
	Transform3D emit_transform;
	emit_transform.basis.set_column(
		0, Vector3(p_transform2d.columns[0].x, p_transform2d.columns[0].y, 0));
	emit_transform.basis.set_column(
		1, Vector3(p_transform2d.columns[1].x, p_transform2d.columns[1].y, 0));
	emit_transform.set_origin(
		Vector3(p_transform2d.get_origin().x, p_transform2d.get_origin().y, 0));
	Vector3 velocity = Vector3(p_velocity2d.x, p_velocity2d.y, 0);

	Renderer::particles_emit(
		particles, emit_transform, velocity, p_color, p_custom, p_emit_flags);
}

NodePath GPUParticles2D::get_sub_emitter() const { return sub_emitter; }

void GPUParticles2D::set_amount_ratio(float p_ratio)
{
	amount_ratio = p_ratio;
	Renderer::particles_set_amount_ratio(particles, p_ratio);
}

float GPUParticles2D::get_amount_ratio() const { return amount_ratio; }

void GPUParticles2D::restart(bool p_keep_seed)
{
	if (!p_keep_seed && !use_fixed_seed) {
		set_seed(Math::rand());
	}
	Renderer::particles_restart(particles);
	Renderer::particles_set_emitting(particles, true);

	emitting = true;
	active = true;
	signal_canceled = false;
	time = 0;
	emission_time = lifetime;
	active_time = lifetime * (2 - explosiveness_ratio);
	if (one_shot) {
		set_process_internal(true);
	}
}

#ifdef TOOLS_ENABLED
void GPUParticles2D::_draw_emission_gizmo()
{
	Ref<ParticleProcessMaterial> pm = process_material;
	Color emission_ring_color = Color(0.8, 0.7, 0.4, 0.4);
	if (pm.is_null()) {
		return;
	}
	draw_set_transform(
		Vector2(pm->get_emission_shape_offset().x, pm->get_emission_shape_offset().y), 0.0,
		Vector2(pm->get_emission_shape_scale().x, pm->get_emission_shape_scale().y));

	switch (pm->get_emission_shape()) {
	case ParticleProcessMaterial::EmissionShape::EMISSION_SHAPE_BOX: {
		Vector2 extents2d =
			Vector2(pm->get_emission_box_extents().x, pm->get_emission_box_extents().y);
		draw_rect(Rect2(-extents2d, extents2d * 2.0), emission_ring_color, false);
		break;
	}
	case ParticleProcessMaterial::EmissionShape::EMISSION_SHAPE_SPHERE:
	case ParticleProcessMaterial::EmissionShape::EMISSION_SHAPE_SPHERE_SURFACE: {
		draw_circle(Vector2(), pm->get_emission_sphere_radius(), emission_ring_color, false);
		break;
	}
	case ParticleProcessMaterial::EmissionShape::EMISSION_SHAPE_RING: {
		Vector3 ring_axis = pm->get_emission_ring_axis();
		if (ring_axis.is_equal_approx(Vector3(0.0, 0.0, 1.0)) || ring_axis.is_zero_approx()) {
			draw_circle(
				Vector2(), pm->get_emission_ring_inner_radius(), emission_ring_color, false);
			draw_circle(Vector2(), pm->get_emission_ring_radius(), emission_ring_color, false);
		}
		else {
			Vector2 a = Vector2(
				pm->get_emission_ring_height() / -2.0, pm->get_emission_ring_radius() / -1.0);
			Vector2 b = Vector2(
				-a.x, MIN(a.y + std::tan((90.0 - pm->get_emission_ring_cone_angle()) * 0.01745329) *
									pm->get_emission_ring_height(),
						  0.0));
			Vector2 c = Vector2(b.x, -b.y);
			Vector2 d = Vector2(a.x, -a.y);
			if (ring_axis.is_equal_approx(Vector3(1.0, 0.0, 0.0))) {
				Vector<Vector2> pos = {a, b, b, c, c, d, d, a};
				draw_multiline(pos, emission_ring_color);
			}
			else if (ring_axis.is_equal_approx(Vector3(0.0, 1.0, 0.0))) {
				a = Vector2(a.y, a.x);
				b = Vector2(b.y, b.x);
				c = Vector2(c.y, c.x);
				d = Vector2(d.y, d.x);
				Vector<Vector2> pos = {a, b, b, c, c, d, d, a};
				draw_multiline(pos, emission_ring_color);
			}
		}
		break;
	}
	default: {
		break;
	}
	}
}
#endif

GPUParticles2D::GPUParticles2D()
{
	particles = Renderer::particles_create();
	Renderer::particles_set_mode(particles, RSE::PARTICLES_MODE_2D);

	mesh = Renderer::mesh_create();
	Renderer::particles_set_draw_passes(particles, 1);
	Renderer::particles_set_draw_pass_mesh(particles, 0, mesh);

	one_shot = false; // Needed so that set_emitting doesn't access uninitialized values
	set_emitting(true);
	set_one_shot(false);
	set_seed(Math::rand());
	set_use_fixed_seed(false);
	set_amount(8);
	set_amount_ratio(1.0);
	set_lifetime(1);
	set_fixed_fps(0);
	set_fractional_delta(true);
	set_interpolate(true);
	set_pre_process_time(0);
	set_explosiveness_ratio(0);
	set_randomness_ratio(0);
	set_visibility_rect(Rect2(Vector2(-100, -100), Vector2(200, 200)));
	set_use_local_coordinates(false);
	set_draw_order(DRAW_ORDER_LIFETIME);
	set_speed_scale(1);
	set_fixed_fps(30);
	set_collision_base_size(collision_base_size);
}

GPUParticles2D::~GPUParticles2D()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(particles);
	Renderer::free_rid(mesh);
}

PackedStringArray GPUParticles2D::get_configuration_warnings() const { return PackedStringArray(); }

void GPUParticles2D::set_visibility_rect(const Rect2& p_visibility_rect) {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

Line2D::Line2D() {}

#ifdef DEBUG_ENABLED
Rect2 Line2D::_edit_get_rect() const
{
	if (_points.is_empty()) {
		return Rect2(0, 0, 0, 0);
	}
	Vector2 min = _points[0];
	Vector2 max = min;
	for (int i = 1; i < _points.size(); i++) {
		min = min.min(_points[i]);
		max = max.max(_points[i]);
	}
	return Rect2(min, max - min).grow(_width);
}

bool Line2D::_edit_use_rect() const { return true; }

bool Line2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	const real_t d = _width / 2 + p_tolerance;
	const Vector2* points = _points.ptr();
	for (int i = 0; i < _points.size() - 1; i++) {
		Vector2 p = Geometry2D::get_closest_point_to_segment(p_point, points[i], points[i + 1]);
		if (p_point.distance_to(p) <= d) {
			return true;
		}
	}
	// Closing segment between the first and last point.
	if (_closed && _points.size() > 2) {
		Vector2 p = Geometry2D::get_closest_point_to_segment(
			p_point, points[0], points[_points.size() - 1]);
		if (p_point.distance_to(p) <= d) {
			return true;
		}
	}

	return false;
}
#endif

bool Line2D::is_closed() const { return _closed; }

float Line2D::get_width() const { return _width; }

Ref<Curve> Line2D::get_curve() const { return _curve; }

Vector<Vector2> Line2D::get_points() const { return _points; }

Vector2 Line2D::get_point_position(int i) const
{
	ERR_FAIL_INDEX_V(i, _points.size(), Vector2());
	return _points.get(i);
}

int Line2D::get_point_count() const { return _points.size(); }

Color Line2D::get_default_color() const { return _default_color; }

Ref<Gradient> Line2D::get_gradient() const { return _gradient; }

Ref<Texture2D> Line2D::get_texture() const { return _texture; }

Line2D::LineTextureMode Line2D::get_texture_mode() const { return _texture_mode; }

Line2D::LineJointMode Line2D::get_joint_mode() const { return _joint_mode; }

Line2D::LineCapMode Line2D::get_begin_cap_mode() const { return _begin_cap_mode; }

Line2D::LineCapMode Line2D::get_end_cap_mode() const { return _end_cap_mode; }

void Line2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		_draw();
	} break;
	}
}

float Line2D::get_sharp_limit() const { return _sharp_limit; }

int Line2D::get_round_precision() const { return _round_precision; }

bool Line2D::get_antialiased() const { return _antialiased; }

void Line2D::_draw() {}

#include "servers/display/display_server.h"


#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifdef DEBUG_ENABLED
Rect2 Path2D::_edit_get_rect() const
{
	if (curve.is_null() || curve->get_point_count() == 0) {
		return Rect2(0, 0, 0, 0);
	}

	Rect2 aabb = Rect2(curve->get_point_position(0), Vector2(0, 0));

	for (int i = 0; i < curve->get_point_count(); i++) {
		for (int j = 0; j <= 8; j++) {
			real_t frac = j / 8.0;
			Vector2 p = curve->sample(i, frac);
			aabb.expand_to(p);
		}
	}

	return aabb;
}

bool Path2D::_edit_use_rect() const { return curve.is_valid() && curve->get_point_count() != 0; }

bool Path2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	if (curve.is_null()) {
		return false;
	}

	for (int i = 0; i < curve->get_point_count(); i++) {
		Vector2 segment_a = curve->get_point_position(i);

		for (int j = 1; j <= 8; j++) {
			real_t frac = j / 8.0;
			const Vector2 segment_b = curve->sample(i, frac);

			Vector2 p = Geometry2D::get_closest_point_to_segment(p_point, segment_a, segment_b);
			if (p.distance_to(p_point) <= p_tolerance) {
				return true;
			}

			segment_a = segment_b;
		}
	}

	return false;
}
#endif

void Path2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
#ifdef DEBUG_ENABLED
		_debug_create();
#endif
	} break;

	case NOTIFICATION_EXIT_TREE: {
#ifdef DEBUG_ENABLED
		_debug_free();
#endif
	} break;
	// Draw the curve if path debugging is enabled.
	case NOTIFICATION_DRAW: {
#ifdef DEBUG_ENABLED
		_debug_update();
#endif
	} break;
	}
}

#ifdef DEBUG_ENABLED
void Path2D::_debug_create()
{
	ERR_FAIL_NULL(Renderer::data);

	if (debug_mesh_rid.is_null()) {
		debug_mesh_rid = Renderer::mesh_create();
	}

	if (debug_instance.is_null()) {
		debug_instance = Renderer::instance_create();
	}

	Renderer::instance_set_base(debug_instance, debug_mesh_rid);
	Renderer::instance_geometry_set_cast_shadows_setting(
		debug_instance, RSE::SHADOW_CASTING_SETTING_OFF);
}

void Path2D::_debug_free()
{
	ERR_FAIL_NULL(Renderer::data);

	if (debug_instance.is_valid()) {
		Renderer::free_rid(debug_instance);
		debug_instance = RID();
	}
	if (debug_mesh_rid.is_valid()) {
		Renderer::free_rid(debug_mesh_rid);
		debug_mesh_rid = RID();
	}
}

#endif // DEBUG_ENABLED

Ref<Curve2D> Path2D::get_curve() const { return curve; }

void PathFollow2D::_update_transform()
{
	if (!path) {
		return;
	}

	Ref<Curve2D> c = path->get_curve();
	if (c.is_null()) {
		return;
	}

	real_t path_length = c->get_baked_length();
	if (path_length == 0) {
		return;
	}

	if (rotates) {
		Transform2D xform = c->sample_baked_with_rotation(progress, cubic);
		xform.translate_local(h_offset, v_offset);
		set_rotation(xform[0].angle());
		set_position(xform[2]);
	}
	else {
		Vector2 pos = c->sample_baked(progress, cubic);
		pos.x += h_offset;
		pos.y += v_offset;
		set_position(pos);
	}
}

void PathFollow2D::set_cubic_interpolation_enabled(bool p_enabled) { cubic = p_enabled; }

bool PathFollow2D::is_cubic_interpolation_enabled() const { return cubic; }

void PathFollow2D::set_progress(real_t p_progress)
{
	ERR_FAIL_COND(!std::isfinite(p_progress));
	progress = p_progress;
	if (path) {
		if (path->get_curve().is_valid()) {
			real_t path_length = path->get_curve()->get_baked_length();

			if (loop && path_length) {
				progress = Math::fposmod(progress, path_length);
				if (!Math::is_zero_approx(p_progress) && Math::is_zero_approx(progress)) {
					progress = path_length;
				}
			}
			else {
				progress = CLAMP(progress, 0, path_length);
			}
		}

		_update_transform();
	}
}

void PathFollow2D::set_h_offset(real_t p_h_offset)
{
	h_offset = p_h_offset;
	if (path) {
		_update_transform();
	}
}

real_t PathFollow2D::get_h_offset() const { return h_offset; }

void PathFollow2D::set_v_offset(real_t p_v_offset)
{
	v_offset = p_v_offset;
	if (path) {
		_update_transform();
	}
}

real_t PathFollow2D::get_v_offset() const { return v_offset; }

real_t PathFollow2D::get_progress() const { return progress; }

void PathFollow2D::set_progress_ratio(real_t p_ratio)
{
	ERR_FAIL_NULL_MSG(path, "Can only set progress ratio on a PathFollow2D that is the child of a "
							"Path2D which is itself part of the scene tree.");
	ERR_FAIL_COND_MSG(path->get_curve().is_null(),
		"Can't set progress ratio on a PathFollow2D that does not have a Curve.");
	ERR_FAIL_COND_MSG(!path->get_curve()->get_baked_length(),
		"Can't set progress ratio on a PathFollow2D that has a 0 length curve.");
	set_progress(p_ratio * path->get_curve()->get_baked_length());
}

real_t PathFollow2D::get_progress_ratio() const
{
	if (path && path->get_curve().is_valid() && path->get_curve()->get_baked_length()) {
		return get_progress() / path->get_curve()->get_baked_length();
	}
	else {
		return 0;
	}
}

void PathFollow2D::set_rotation_enabled(bool p_enabled)
{
	rotates = p_enabled;
	_update_transform();
}

bool PathFollow2D::is_rotation_enabled() const { return rotates; }

void PathFollow2D::set_loop(bool p_loop) { loop = p_loop; }

bool PathFollow2D::has_loop() const { return loop; }

void Path2D::_debug_update() {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void Parallax2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		group_name = "__cameras_" + itos(get_viewport_rid().get_id());
		add_to_group(group_name);
		_update_repeat();
		_update_scroll();
	} break;

	case NOTIFICATION_READY: {
		_update_process();
	} break;

	case NOTIFICATION_INTERNAL_PROCESS: {
		Point2 offset = scroll_offset;
		offset += autoscroll * get_process_delta_time();

		if (repeat_size.x) {
			offset.x = Math::fposmod(offset.x, repeat_size.x);
		}

		if (repeat_size.y) {
			offset.y = Math::fposmod(offset.y, repeat_size.y);
		}

		scroll_offset = offset;
		_update_scroll();
	} break;

	case NOTIFICATION_EXIT_TREE: {
		remove_from_group(group_name);
	} break;
	}
}

#ifdef TOOLS_ENABLED
void Parallax2D::_edit_set_position(const Point2& p_position)
{
	// Avoids early return for grid snap compatibility
	scroll_offset = p_position;
	_update_scroll();
}
#endif // TOOLS_ENABLED

void Parallax2D::_camera_moved(
	const Transform2D& p_transform, const Point2& p_screen_offset, const Point2& p_adj_screen_pos)
{
	if (!ignore_camera_scroll) {
		if (get_viewport() && get_viewport()->is_snap_2d_transforms_to_pixel_enabled()) {
			Size2 vps = get_viewport_rect().size;
			Vector2 offset;
			offset.x = ((int)vps.width % 2) ? 0.0 : 0.5;
			offset.y = ((int)vps.height % 2) ? 0.0 : 0.5;
			set_screen_offset((p_adj_screen_pos + offset).floor());
		}
		else {
			set_screen_offset(p_adj_screen_pos);
		}
	}
}

void Parallax2D::_update_process()
{
	set_process_internal(!Engine::is_editor_hint() &&
						 (repeat_size.x || repeat_size.y) && (autoscroll.x || autoscroll.y));
}

void Parallax2D::_update_scroll()
{
	if (!is_inside_tree()) {
		return;
	}

	Point2 scroll_ofs = screen_offset;

	if (!Engine::is_editor_hint()) {
		Size2 vps = get_viewport_rect().size;

		if (limit_begin.x <= limit_end.x - vps.x) {
			scroll_ofs.x = CLAMP(scroll_ofs.x, limit_begin.x, limit_end.x - vps.x);
		}
		if (limit_begin.y <= limit_end.y - vps.y) {
			scroll_ofs.y = CLAMP(scroll_ofs.y, limit_begin.y, limit_end.y - vps.y);
		}
	}

	scroll_ofs *= scroll_scale;

	if (repeat_size.x) {
		real_t mod = Math::fposmod(scroll_ofs.x - scroll_offset.x, repeat_size.x * get_scale().x);
		scroll_ofs.x = screen_offset.x - mod;
	}
	else {
		scroll_ofs.x = screen_offset.x + scroll_offset.x - scroll_ofs.x;
	}

	if (repeat_size.y) {
		real_t mod = Math::fposmod(scroll_ofs.y - scroll_offset.y, repeat_size.y * get_scale().y);
		scroll_ofs.y = screen_offset.y - mod;
	}
	else {
		scroll_ofs.y = screen_offset.y + scroll_offset.y - scroll_ofs.y;
	}

	if (!follow_viewport) {
		scroll_ofs -= screen_offset;
	}

	set_position(scroll_ofs);
}

void Parallax2D::_update_repeat()
{
	if (!is_inside_tree()) {
		return;
	}

	Renderer::canvas_set_item_repeat(
		get_canvas_item(), repeat_size, repeat_times);
	Renderer::canvas_item_set_interpolated(get_canvas_item(), false);
}

void Parallax2D::set_scroll_scale(const Size2& p_scale) { scroll_scale = p_scale; }

Size2 Parallax2D::get_scroll_scale() const { return scroll_scale; }

void Parallax2D::set_repeat_size(const Size2& p_repeat_size)
{
	if (p_repeat_size == repeat_size) {
		return;
	}

	repeat_size = p_repeat_size.maxf(0);

	_update_process();
	_update_repeat();
	_update_scroll();
}

Size2 Parallax2D::get_repeat_size() const { return repeat_size; }

void Parallax2D::set_repeat_times(int p_repeat_times)
{
	if (p_repeat_times == repeat_times) {
		return;
	}

	repeat_times = MAX(p_repeat_times, 1);

	_update_repeat();
}

int Parallax2D::get_repeat_times() const { return repeat_times; }

void Parallax2D::set_scroll_offset(const Point2& p_offset)
{
	if (p_offset == scroll_offset) {
		return;
	}

	scroll_offset = p_offset;

	_update_scroll();
}

Point2 Parallax2D::get_scroll_offset() const { return scroll_offset; }

void Parallax2D::set_autoscroll(const Point2& p_autoscroll)
{
	if (p_autoscroll == autoscroll) {
		return;
	}

	autoscroll = p_autoscroll;

	_update_process();
	_update_scroll();
}

Point2 Parallax2D::get_autoscroll() const { return autoscroll; }

void Parallax2D::set_screen_offset(const Point2& p_offset)
{
	if (p_offset == screen_offset) {
		return;
	}

	screen_offset = p_offset;

	_update_scroll();
}

Point2 Parallax2D::get_screen_offset() const { return screen_offset; }

void Parallax2D::set_limit_begin(const Point2& p_offset) { limit_begin = p_offset; }

Point2 Parallax2D::get_limit_begin() const { return limit_begin; }

void Parallax2D::set_limit_end(const Point2& p_offset) { limit_end = p_offset; }

Point2 Parallax2D::get_limit_end() const { return limit_end; }

void Parallax2D::set_follow_viewport(bool p_follow) { follow_viewport = p_follow; }

bool Parallax2D::get_follow_viewport() { return follow_viewport; }

void Parallax2D::set_ignore_camera_scroll(bool p_ignore) { ignore_camera_scroll = p_ignore; }

bool Parallax2D::is_ignore_camera_scroll() { return ignore_camera_scroll; }

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void ParallaxLayer::set_motion_scale(const Size2& p_scale)
{
	motion_scale = p_scale;
	CanvasLayer* pb = dynamic_cast<CanvasLayer*>(get_parent());
	if (pb && pb->is_parallax_enabled() && is_inside_tree()) {
		Vector2 ofs = pb->get_final_offset();
		real_t scale = pb->get_scroll_scale();
		set_base_offset_and_scale(ofs, scale);
	}
}

Size2 ParallaxLayer::get_motion_scale() const { return motion_scale; }

void ParallaxLayer::set_motion_offset(const Size2& p_offset)
{
	motion_offset = p_offset;
	CanvasLayer* pb = dynamic_cast<CanvasLayer*>(get_parent());
	if (pb && pb->is_parallax_enabled() && is_inside_tree()) {
		Vector2 ofs = pb->get_final_offset();
		real_t scale = pb->get_scroll_scale();
		set_base_offset_and_scale(ofs, scale);
	}
}

Size2 ParallaxLayer::get_motion_offset() const { return motion_offset; }

void ParallaxLayer::set_mirroring(const Size2& p_mirroring)
{
	mirroring = p_mirroring.maxf(0);

	_update_mirroring();
}

Size2 ParallaxLayer::get_mirroring() const { return mirroring; }

void ParallaxLayer::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		orig_offset = get_position();
		orig_scale = get_scale();
		_update_mirroring();
	} break;

	case NOTIFICATION_EXIT_TREE: {
		if (Engine::is_editor_hint()) {
			break;
		}

		set_position(orig_offset);
		set_scale(orig_scale);
	} break;
	}
}

void ParallaxLayer::set_base_offset_and_scale(const Point2& p_offset, real_t p_scale)
{
	if (!is_inside_tree()) {
		return;
	}
	if (Engine::is_editor_hint()) {
		return;
	}

	Point2 new_ofs = p_offset * motion_scale + motion_offset * p_scale + orig_offset * p_scale;

	if (mirroring.x) {
		real_t den = mirroring.x * p_scale;
		new_ofs.x -= den * std::ceil(new_ofs.x / den);
	}

	if (mirroring.y) {
		real_t den = mirroring.y * p_scale;
		new_ofs.y -= den * std::ceil(new_ofs.y / den);
	}

	set_position(new_ofs);
	set_scale(Vector2(1, 1) * p_scale * orig_scale);

	_update_mirroring();
}

PackedStringArray ParallaxLayer::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	const CanvasLayer* pb = dynamic_cast<const CanvasLayer*>(get_parent());
	if (!pb || !pb->is_parallax_enabled()) {
		warnings.push_back(
			RTR("ParallaxLayer node only works when set as child of a parallax CanvasLayer node."));
	}

	return warnings;
}

void ParallaxLayer::_update_mirroring() {}

#include "servers/display/display_server.h"

class Light2D : public Node2D
{
public:
	enum LightType
	{
		LIGHT_POINT,
		LIGHT_DIRECTIONAL,
	};

	enum ShadowFilter
	{
		SHADOW_FILTER_NONE,
		SHADOW_FILTER_PCF5,
		SHADOW_FILTER_PCF13,
		SHADOW_FILTER_MAX
	};

	enum BlendMode
	{
		BLEND_MODE_ADD,
		BLEND_MODE_SUB,
		BLEND_MODE_MIX,
	};

private:
	LightType light_type = LIGHT_POINT;
	RID canvas_light;
	bool enabled = true;
	bool editor_only = false;
	bool shadow = false;
	Color color = Color(1, 1, 1);
	Color shadow_color = Color(0, 0, 0, 0);
	real_t height = 0.0;
	real_t energy = 1.0;
	int z_min = -1024;
	int z_max = 1024;
	int layer_min = 0;
	int layer_max = 0;
	int item_mask = 1;
	int item_shadow_mask = 1;
	real_t shadow_smooth = 0.0;
	ShadowFilter shadow_filter = SHADOW_FILTER_NONE;
	BlendMode blend_mode = BLEND_MODE_ADD;

	// Point light parameters
	real_t _scale = 1.0;
	Ref<Texture2D> texture;
	Vector2 texture_offset;

	// Directional light parameters
	real_t max_distance = 10000.0;

	void _update_light_visibility();

	virtual void owner_changed_notify() override;
	virtual void _physics_interpolated_changed() override;

protected:
	_FORCE_INLINE_ RID _get_light() const { return canvas_light; }

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Light2D, Node2D)

public:
#ifdef TOOLS_ENABLED
	virtual void _edit_set_pivot(const Point2& p_pivot) override;
	virtual Point2 _edit_get_pivot() const override;
	virtual bool _edit_use_pivot() const override;
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	virtual Rect2 get_anchorable_rect() const override;

	void set_light_type(LightType p_type);
	LightType get_light_type() const { return light_type; }

	void set_enabled(bool p_enabled);
	bool is_enabled() const;

	void set_editor_only(bool p_editor_only);
	bool is_editor_only() const;

	void set_color(const Color& p_color);
	Color get_color() const;

	void set_height(real_t p_height);
	real_t get_height() const;

	void set_energy(real_t p_energy);
	real_t get_energy() const;

	void set_z_range_min(int p_min_z);
	int get_z_range_min() const;

	void set_z_range_max(int p_max_z);
	int get_z_range_max() const;

	void set_layer_range_min(int p_min_layer);
	int get_layer_range_min() const;

	void set_layer_range_max(int p_max_layer);
	int get_layer_range_max() const;

	void set_item_cull_mask(int p_mask);
	int get_item_cull_mask() const;

	void set_item_shadow_cull_mask(int p_mask);
	int get_item_shadow_cull_mask() const;

	void set_shadow_enabled(bool p_enabled);
	bool is_shadow_enabled() const;

	void set_shadow_filter(ShadowFilter p_filter);
	ShadowFilter get_shadow_filter() const;

	void set_shadow_color(const Color& p_shadow_color);
	Color get_shadow_color() const;

	void set_shadow_smooth(real_t p_amount);
	real_t get_shadow_smooth() const;

	void set_blend_mode(BlendMode p_mode);
	BlendMode get_blend_mode() const;

	// Point parameters
	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

	void set_texture_offset(const Vector2& p_offset);
	Vector2 get_texture_offset() const;

	void set_texture_scale(real_t p_scale);
	real_t get_texture_scale() const;

	// Directional parameters
	void set_max_distance(real_t p_distance);
	real_t get_max_distance() const;

	virtual PackedStringArray get_configuration_warnings() const override;

	Light2D(LightType p_type = LIGHT_POINT);
	~Light2D();
};

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void Light2D::owner_changed_notify()
{
	_update_light_visibility();
}

void Light2D::_update_light_visibility()
{
	if (!is_inside_tree()) {
		return;
	}

	bool editor_ok = true;

#ifdef TOOLS_ENABLED
	if (editor_only) {
		if (!Engine::is_editor_hint()) {
			editor_ok = false;
		}
		else {
			editor_ok = (SceneTree::get_edited_scene_root() &&
						 (this == SceneTree::get_edited_scene_root() ||
							 get_owner() == SceneTree::get_edited_scene_root()));
		}
	}
#else
	if (editor_only) {
		editor_ok = false;
	}
#endif // TOOLS_ENABLED

	Renderer::canvas_light_set_enabled(
		canvas_light, enabled && is_visible_in_tree() && editor_ok);
}

void Light2D::set_light_type(LightType p_type)
{
	light_type = p_type;
	if (!canvas_light.is_valid() || !Renderer::data) {
		return;
	}
	if (light_type == LIGHT_POINT) {
		Renderer::canvas_light_set_mode(canvas_light, RSE::CANVAS_LIGHT_MODE_POINT);
	}
	else {
		Renderer::canvas_light_set_mode(canvas_light, RSE::CANVAS_LIGHT_MODE_DIRECTIONAL);
		Renderer::canvas_light_set_directional_distance(canvas_light, max_distance);
	}
}

void Light2D::set_enabled(bool p_enabled)
{
	enabled = p_enabled;
	_update_light_visibility();
}

bool Light2D::is_enabled() const { return enabled; }

void Light2D::set_editor_only(bool p_editor_only)
{
	editor_only = p_editor_only;
	_update_light_visibility();
}

bool Light2D::is_editor_only() const { return editor_only; }

void Light2D::set_color(const Color& p_color)
{
	color = p_color;
	Renderer::canvas_light_set_color(canvas_light, color);
}

Color Light2D::get_color() const { return color; }

void Light2D::set_height(real_t p_height)
{
	height = p_height;
	Renderer::canvas_light_set_height(canvas_light, height);
}

real_t Light2D::get_height() const { return height; }

void Light2D::set_energy(real_t p_energy)
{
	energy = p_energy;
	Renderer::canvas_light_set_energy(canvas_light, energy);
}

real_t Light2D::get_energy() const { return energy; }

void Light2D::set_z_range_min(int p_min_z)
{
	z_min = p_min_z;
	Renderer::canvas_light_set_z_range(canvas_light, z_min, z_max);
}

int Light2D::get_z_range_min() const { return z_min; }

void Light2D::set_z_range_max(int p_max_z)
{
	z_max = p_max_z;
	Renderer::canvas_light_set_z_range(canvas_light, z_min, z_max);
}

int Light2D::get_z_range_max() const { return z_max; }

void Light2D::set_layer_range_min(int p_min_layer)
{
	layer_min = p_min_layer;
	Renderer::canvas_light_set_layer_range(canvas_light, layer_min, layer_max);
}

int Light2D::get_layer_range_min() const { return layer_min; }

void Light2D::set_layer_range_max(int p_max_layer)
{
	layer_max = p_max_layer;
	Renderer::canvas_light_set_layer_range(canvas_light, layer_min, layer_max);
}

int Light2D::get_layer_range_max() const { return layer_max; }

void Light2D::set_item_cull_mask(int p_mask)
{
	item_mask = p_mask;
	Renderer::canvas_light_set_item_cull_mask(canvas_light, item_mask);
}

int Light2D::get_item_cull_mask() const { return item_mask; }

void Light2D::set_item_shadow_cull_mask(int p_mask)
{
	item_shadow_mask = p_mask;
	Renderer::canvas_light_set_item_shadow_cull_mask(canvas_light, item_shadow_mask);
}

int Light2D::get_item_shadow_cull_mask() const { return item_shadow_mask; }

void Light2D::set_shadow_enabled(bool p_enabled)
{
	shadow = p_enabled;
	Renderer::canvas_light_set_shadow_enabled(canvas_light, shadow);
}

bool Light2D::is_shadow_enabled() const { return shadow; }

void Light2D::set_shadow_filter(ShadowFilter p_filter)
{
	ERR_FAIL_INDEX(p_filter, SHADOW_FILTER_MAX);
	shadow_filter = p_filter;
	Renderer::canvas_light_set_shadow_filter(
		canvas_light, RSE::CanvasLightShadowFilter(p_filter));
}

Light2D::ShadowFilter Light2D::get_shadow_filter() const { return shadow_filter; }

void Light2D::set_shadow_color(const Color& p_shadow_color)
{
	shadow_color = p_shadow_color;
	Renderer::canvas_light_set_shadow_color(canvas_light, shadow_color);
}

Color Light2D::get_shadow_color() const { return shadow_color; }

void Light2D::set_blend_mode(BlendMode p_mode)
{
	blend_mode = p_mode;
	Renderer::canvas_light_set_blend_mode(canvas_light, RSE::CanvasLightBlendMode(p_mode));
}

Light2D::BlendMode Light2D::get_blend_mode() const { return blend_mode; }

void Light2D::_physics_interpolated_changed()
{
	Renderer::canvas_light_set_interpolated(canvas_light, is_physics_interpolated());
}

void Light2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_CANVAS: {
		Renderer::canvas_light_attach_to_canvas(canvas_light, get_canvas());
		_update_light_visibility();
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		Renderer::canvas_light_set_transform(canvas_light, get_global_transform());
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
		_update_light_visibility();
	} break;

	case NOTIFICATION_RESET_PHYSICS_INTERPOLATION: {
		if (is_visible_in_tree() && is_physics_interpolated_and_enabled()) {
			Renderer::canvas_light_set_transform(canvas_light, get_global_transform());
			Renderer::canvas_light_reset_physics_interpolation(canvas_light);
		}
	} break;

	case NOTIFICATION_EXIT_CANVAS: {
		Renderer::canvas_light_attach_to_canvas(canvas_light, RID());
		_update_light_visibility();
	} break;
	}
}

void Light2D::set_shadow_smooth(real_t p_amount)
{
	shadow_smooth = p_amount;
	Renderer::canvas_light_set_shadow_smooth(canvas_light, shadow_smooth);
}

real_t Light2D::get_shadow_smooth() const { return shadow_smooth; }

#ifdef TOOLS_ENABLED
void Light2D::_edit_set_pivot(const Point2& p_pivot)
{
	if (light_type == LIGHT_POINT) {
		set_position(get_transform().xform(p_pivot));
		set_texture_offset(get_texture_offset() - p_pivot);
	}
}

Point2 Light2D::_edit_get_pivot() const { return Vector2(); }

bool Light2D::_edit_use_pivot() const { return light_type == LIGHT_POINT; }
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
Rect2 Light2D::_edit_get_rect() const
{
	if (light_type != LIGHT_POINT || texture.is_null()) {
		return Rect2();
	}
	Size2 s = texture->get_size() * _scale;
	return Rect2(texture_offset - s / 2.0, s);
}

bool Light2D::_edit_use_rect() const { return light_type == LIGHT_POINT && texture.is_valid(); }
#endif // DEBUG_ENABLED

Rect2 Light2D::get_anchorable_rect() const
{
	if (light_type != LIGHT_POINT || texture.is_null()) {
		return Rect2();
	}
	Size2 s = texture->get_size() * _scale;
	return Rect2(texture_offset - s / 2.0, s);
}

void Light2D::set_texture(const Ref<Texture2D>& p_texture)
{
	texture = p_texture;
	if (canvas_light.is_valid() && Renderer::data) {
		Renderer::canvas_light_set_texture(
			canvas_light, texture.is_valid() ? texture->get_rid() : RID());
	}
	item_rect_changed();
}

Ref<Texture2D> Light2D::get_texture() const { return texture; }

void Light2D::set_texture_offset(const Vector2& p_offset)
{
	texture_offset = p_offset;
	Renderer::canvas_light_set_texture_offset(canvas_light, texture_offset);
	item_rect_changed();
}

Vector2 Light2D::get_texture_offset() const { return texture_offset; }

void Light2D::set_texture_scale(real_t p_scale)
{
	_scale = p_scale;
	if (_scale == 0) {
		_scale = CMP_EPSILON;
	}
	Renderer::canvas_light_set_texture_scale(canvas_light, _scale);
	item_rect_changed();
}

real_t Light2D::get_texture_scale() const { return _scale; }

void Light2D::set_max_distance(real_t p_distance)
{
	max_distance = p_distance;
	if (light_type == LIGHT_DIRECTIONAL) {
		Renderer::canvas_light_set_directional_distance(canvas_light, max_distance);
	}
}

real_t Light2D::get_max_distance() const { return max_distance; }

PackedStringArray Light2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (light_type == LIGHT_POINT && texture.is_null()) {
		warnings.push_back(RTR(
			"A texture with the shape of the light must be supplied to the \"Texture\" property."));
	}

	return warnings;
}

Light2D::Light2D(LightType p_type) : light_type(p_type)
{
	if (Renderer::data) {
		canvas_light = Renderer::canvas_light_create();
		set_light_type(p_type);
	}
	set_notify_transform(true);
	set_hide_clip_children(true);
}

Light2D::~Light2D()
{
	if (canvas_light.is_valid() && Renderer::data) {
		Renderer::free_rid(canvas_light);
	}
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#define LINE_GRAB_WIDTH 8

#ifdef DEBUG_ENABLED
Rect2 OccluderPolygon2D::_edit_get_rect() const
{
	if (rect_cache_dirty) {
		if (closed) {
			const Vector2* r = polygon.ptr();
			item_rect = Rect2();
			for (int i = 0; i < polygon.size(); i++) {
				Vector2 pos = r[i];
				if (i == 0) {
					item_rect.position = pos;
				}
				else {
					item_rect.expand_to(pos);
				}
			}
			rect_cache_dirty = false;
		}
		else {
			if (polygon.is_empty()) {
				item_rect = Rect2();
			}
			else {
				Vector2 d = Vector2(LINE_GRAB_WIDTH, LINE_GRAB_WIDTH);
				item_rect = Rect2(polygon[0] - d, 2 * d);
				for (int i = 1; i < polygon.size(); i++) {
					item_rect.expand_to(polygon[i] - d);
					item_rect.expand_to(polygon[i] + d);
				}
			}
		}
	}

	return item_rect;
}

#endif // DEBUG_ENABLED

void OccluderPolygon2D::set_polygon(const Vector<Vector2>& p_polygon)
{
	polygon = p_polygon;
	rect_cache_dirty = true;
	Renderer::canvas_occluder_polygon_set_shape(occ_polygon, p_polygon, closed);
	emit_changed();
	update_configuration_warning();
}

Vector<Vector2> OccluderPolygon2D::get_polygon() const { return polygon; }

void OccluderPolygon2D::set_closed(bool p_closed)
{
	if (closed == p_closed) {
		return;
	}
	closed = p_closed;
	if (polygon.size()) {
		Renderer::canvas_occluder_polygon_set_shape(occ_polygon, polygon, closed);
	}
	emit_changed();
}

bool OccluderPolygon2D::is_closed() const { return closed; }

void OccluderPolygon2D::set_cull_mode(CullMode p_mode)
{
	cull = p_mode;
	Renderer::canvas_occluder_polygon_set_cull_mode(
		occ_polygon, RSE::CanvasOccluderPolygonCullMode(p_mode));
}

OccluderPolygon2D::CullMode OccluderPolygon2D::get_cull_mode() const { return cull; }

RID OccluderPolygon2D::get_rid() const { return occ_polygon; }

OccluderPolygon2D::OccluderPolygon2D()
{
	occ_polygon = Renderer::canvas_occluder_polygon_create();
}

OccluderPolygon2D::~OccluderPolygon2D()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(occ_polygon);
}

void LightOccluder2D::_physics_interpolated_changed()
{
	Renderer::canvas_light_occluder_set_interpolated(
		occluder, is_physics_interpolated());
}

#ifdef DEBUG_ENABLED
Rect2 LightOccluder2D::_edit_get_rect() const
{
	return occluder_polygon.is_valid() ? occluder_polygon->_edit_get_rect() : Rect2();
}

bool LightOccluder2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	return occluder_polygon.is_valid()
			   ? occluder_polygon->_edit_is_selected_on_click(p_point, p_tolerance)
			   : false;
}
#endif // DEBUG_ENABLED

Ref<OccluderPolygon2D> LightOccluder2D::get_occluder_polygon() const { return occluder_polygon; }

void LightOccluder2D::set_occluder_light_mask(int p_mask)
{
	mask = p_mask;
	Renderer::canvas_light_occluder_set_light_mask(occluder, p_mask);
}

int LightOccluder2D::get_occluder_light_mask() const { return mask; }

PackedStringArray LightOccluder2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (occluder_polygon.is_null()) {
		warnings.push_back(
			RTR("An occluder polygon must be set (or drawn) for this occluder to take effect."));
	}

	if (occluder_polygon.is_valid() && occluder_polygon->get_polygon().is_empty()) {
		warnings.push_back(
			RTR("The occluder polygon for this occluder is empty. Please draw a polygon."));
	}

	return warnings;
}

void LightOccluder2D::set_as_sdf_collision(bool p_enable)
{
	sdf_collision = p_enable;
	Renderer::canvas_light_occluder_set_as_sdf_collision(occluder, sdf_collision);
}

bool LightOccluder2D::is_set_as_sdf_collision() const { return sdf_collision; }

LightOccluder2D::LightOccluder2D()
{
	occluder = Renderer::canvas_light_occluder_create();

	set_notify_transform(true);
	set_as_sdf_collision(true);
}

LightOccluder2D::~LightOccluder2D()
{
	ERR_FAIL_NULL(Renderer::data);

	Renderer::free_rid(occluder);
}

bool OccluderPolygon2D::_edit_is_selected_on_click(const Vector2& p_point, double p_tolerance) const
{
	return false;
}

void LightOccluder2D::set_occluder_polygon(Ref<OccluderPolygon2D> const&) {}

#undef LINE_GRAB_WIDTH

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifdef DEBUG_ENABLED
bool Sprite2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	return is_pixel_opaque(p_point);
}

Rect2 Sprite2D::_edit_get_rect() const { return get_rect(); }

bool Sprite2D::_edit_use_rect() const { return texture.is_valid(); }
#endif // DEBUG_ENABLED

Rect2 Sprite2D::get_anchorable_rect() const { return get_rect(); }

void Sprite2D::_get_rects(Rect2& r_src_rect, Rect2& r_dst_rect, bool& r_filter_clip_enabled) const
{
	Rect2 base_rect;

	if (region_enabled) {
		r_filter_clip_enabled = region_filter_clip_enabled;
		base_rect = region_rect;
	}
	else {
		r_filter_clip_enabled = false;
		base_rect = Rect2(0, 0, texture->get_width(), texture->get_height());
	}

	Size2 frame_size = base_rect.size / Size2(hframes, vframes);
	Point2 frame_offset = Point2(frame % hframes, frame / hframes);
	frame_offset *= frame_size;

	r_src_rect.size = frame_size;
	r_src_rect.position = base_rect.position + frame_offset;

	Point2 dest_offset = offset;
	if (centered) {
		dest_offset -= frame_size / 2;
	}

	if (get_viewport() && get_viewport()->is_snap_2d_transforms_to_pixel_enabled()) {
		dest_offset = (dest_offset + Point2(0.5, 0.5)).floor();
	}

	r_dst_rect = Rect2(dest_offset, frame_size);

	if (hflip) {
		r_dst_rect.size.x = -r_dst_rect.size.x;
	}
	if (vflip) {
		r_dst_rect.size.y = -r_dst_rect.size.y;
	}
}

Point2 Sprite2D::_get_rect_offset(const Size2i& p_size) const
{
	Point2 ofs = offset;
	if (centered) {
		ofs -= Size2(p_size) / 2;
	}

	if (get_viewport() && get_viewport()->is_snap_2d_transforms_to_pixel_enabled()) {
		ofs = (ofs + Point2(0.5, 0.5)).floor();
	}

	return ofs;
}

Sprite2D::Sprite2D() {}

void Sprite2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ACCESSIBILITY_UPDATE: {
		RID ae = get_accessibility_element();
		ERR_FAIL_COND(ae.is_null());

		Rect2 dst_rect = get_rect();

		AccessibilityServer::update_set_role(
			ae, AccessibilityServerEnums::AccessibilityRole::ROLE_IMAGE);
		AccessibilityServer::update_set_transform(ae, get_transform());
		AccessibilityServer::update_set_bounds(ae, dst_rect);
	} break;

	case NOTIFICATION_DRAW: {
		if (texture.is_null()) {
			return;
		}

		RID ci = get_canvas_item();

		Rect2 src_rect, dst_rect;
		bool filter_clip_enabled;
		_get_rects(src_rect, dst_rect, filter_clip_enabled);

		texture->draw_rect_region(
			ci, dst_rect, src_rect, Color(1, 1, 1), false, filter_clip_enabled);
	} break;
	}
}

Ref<Texture2D> Sprite2D::get_texture() const { return texture; }

bool Sprite2D::is_centered() const { return centered; }

Point2 Sprite2D::get_offset() const { return offset; }

bool Sprite2D::is_flipped_h() const { return hflip; }

bool Sprite2D::is_flipped_v() const { return vflip; }

bool Sprite2D::is_region_enabled() const { return region_enabled; }

void Sprite2D::set_region_rect(const Rect2& p_region_rect)
{
	if (region_rect == p_region_rect) {
		return;
	}

	region_rect = p_region_rect;

	if (region_enabled) {
		item_rect_changed();
	}
}

Rect2 Sprite2D::get_region_rect() const { return region_rect; }

bool Sprite2D::is_region_filter_clip_enabled() const { return region_filter_clip_enabled; }

int Sprite2D::get_frame() const { return frame; }

void Sprite2D::set_frame_coords(const Vector2i& p_coord)
{
	ERR_FAIL_INDEX(p_coord.x, hframes);
	ERR_FAIL_INDEX(p_coord.y, vframes);

	set_frame(p_coord.y * hframes + p_coord.x);
}

Vector2i Sprite2D::get_frame_coords() const { return Vector2i(frame % hframes, frame / hframes); }

int Sprite2D::get_vframes() const { return vframes; }

int Sprite2D::get_hframes() const { return hframes; }

bool Sprite2D::is_pixel_opaque(const Point2& p_point) const
{
	if (texture.is_null()) {
		return false;
	}

	if (texture->get_size().width == 0 || texture->get_size().height == 0) {
		return false;
	}

	Rect2 src_rect, dst_rect;
	bool filter_clip_enabled;
	_get_rects(src_rect, dst_rect, filter_clip_enabled);
	dst_rect.size = dst_rect.size.abs();

	if (!dst_rect.has_point(p_point)) {
		return false;
	}

	Vector2 q = (p_point - dst_rect.position) / dst_rect.size;
	if (hflip) {
		q.x = 1.0f - q.x;
	}
	if (vflip) {
		q.y = 1.0f - q.y;
	}
	q = q * src_rect.size + src_rect.position;
	TextureRepeat repeat_mode = get_texture_repeat_in_tree();
	bool is_repeat = repeat_mode == TEXTURE_REPEAT_ENABLED || repeat_mode == TEXTURE_REPEAT_MIRROR;
	bool is_mirrored_repeat = repeat_mode == TEXTURE_REPEAT_MIRROR;
	if (is_repeat) {
		int mirror_x = 0;
		int mirror_y = 0;
		if (is_mirrored_repeat) {
			mirror_x = (int)(q.x / texture->get_size().width);
			mirror_y = (int)(q.y / texture->get_size().height);
		}
		q.x = Math::fmod(q.x, texture->get_size().width);
		q.y = Math::fmod(q.y, texture->get_size().height);
		if (mirror_x % 2 == 1) {
			q.x = texture->get_size().width - q.x - 1;
		}
		if (mirror_y % 2 == 1) {
			q.y = texture->get_size().height - q.y - 1;
		}
	}
	else {
		q = q.min(texture->get_size() - Vector2(1, 1));
	}

	return texture->is_pixel_opaque((int)q.x, (int)q.y);
}

bool Sprite2D::is_editor_region_rect_draggable() const
{
	return hframes <= 1 && vframes <= 1 && region_enabled;
}

Rect2 Sprite2D::get_rect() const
{
	if (texture.is_null()) {
		return Rect2(0, 0, 1, 1);
	}

	Size2i s;

	if (region_enabled) {
		s = region_rect.size;
	}
	else {
		s = texture->get_size();
	}

	s = s / Point2(hframes, vframes);

	Point2 ofs = _get_rect_offset(s);

	if (s == Size2(0, 0)) {
		s = Size2(1, 1);
	}

	return Rect2(ofs, s);
}

void Sprite2D::set_texture(const Ref<Texture2D>& p_texture)
{
	if (p_texture == texture) {
		return;
	}
	texture = p_texture;
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_centered(bool p_center)
{
	if (centered == p_center) {
		return;
	}
	centered = p_center;
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_offset(const Point2& p_offset)
{
	if (offset == p_offset) {
		return;
	}
	offset = p_offset;
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_flip_h(bool p_flip)
{
	if (hflip == p_flip) {
		return;
	}
	hflip = p_flip;
	queue_redraw();
}

void Sprite2D::set_flip_v(bool p_flip)
{
	if (vflip == p_flip) {
		return;
	}
	vflip = p_flip;
	queue_redraw();
}

void Sprite2D::set_region_enabled(bool p_enabled)
{
	if (region_enabled == p_enabled) {
		return;
	}
	region_enabled = p_enabled;
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_region_filter_clip_enabled(bool p_enabled)
{
	if (region_filter_clip_enabled == p_enabled) {
		return;
	}
	region_filter_clip_enabled = p_enabled;
	queue_redraw();
}

void Sprite2D::set_frame(int p_frame)
{
	ERR_FAIL_INDEX(p_frame, vframes * hframes);
	if (frame == p_frame) {
		return;
	}
	frame = p_frame;
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_vframes(int p_amount)
{
	ERR_FAIL_COND_MSG(p_amount < 1, "Amount of vframes cannot be smaller than 1.");
	if (vframes == p_amount) {
		return;
	}
	vframes = p_amount;
	if (frame >= vframes * hframes) {
		frame = 0;
	}
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_hframes(int p_amount)
{
	ERR_FAIL_COND_MSG(p_amount < 1, "Amount of hframes cannot be smaller than 1.");
	if (hframes == p_amount) {
		return;
	}
	hframes = p_amount;
	if (frame >= vframes * hframes) {
		frame = 0;
	}
	queue_redraw();
	item_rect_changed();
}

#include "servers/display/display_server.h"

class AnimatedSprite2D : public Node2D
{
	Ref<SpriteFrames> frames;
	String autoplay;

	bool playing = false;
	String animation = SceneString(default_);
	int frame = 0;
	float speed_scale = 1.0;
	float custom_speed_scale = 1.0;

	bool centered = true;
	Point2 offset;

	real_t frame_speed_scale = 1.0;
	real_t frame_progress = 0.0;

	bool hflip = false;
	bool vflip = false;

	double _get_frame_duration();
	void _calc_frame_speed_scale();
	void _stop_internal(bool p_reset);

	Rect2 _get_rect() const;

protected:

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	virtual Rect2 get_anchorable_rect() const override;

	void set_sprite_frames(const Ref<SpriteFrames>& p_frames);
	Ref<SpriteFrames> get_sprite_frames() const;

	void play_backwards(const String& p_name = String());
	void pause();
	void stop();

	bool is_playing() const;

	void set_animation(const String& p_name);
	String get_animation() const;

	void set_autoplay(const String& p_name);
	String get_autoplay() const;

	void set_frame(int p_frame);
	int get_frame() const;

	void set_frame_progress(real_t p_progress);
	real_t get_frame_progress() const;

	void set_speed_scale(float p_speed_scale);
	float get_speed_scale() const;
	float get_playing_speed() const;

	void set_centered(bool p_center);
	bool is_centered() const;

	void set_offset(const Point2& p_offset);
	Point2 get_offset() const;

	void set_flip_h(bool p_flip);
	bool is_flipped_h() const;

	void set_flip_v(bool p_flip);
	bool is_flipped_v() const;

	PackedStringArray get_configuration_warnings() const override;

#ifdef TOOLS_ENABLED
	virtual void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif // TOOLS_ENABLED

	AnimatedSprite2D();
};

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifdef DEBUG_ENABLED
Rect2 AnimatedSprite2D::_edit_get_rect() const { return _get_rect(); }

bool AnimatedSprite2D::_edit_use_rect() const
{
	if (frames.is_null() || !frames->has_animation(animation)) {
		return false;
	}
	if (frame < 0 || frame >= frames->get_frame_count(animation)) {
		return false;
	}

	Ref<Texture2D> t;
	if (!animation.is_empty()) {
		t = frames->get_frame_texture(animation, frame);
	}
	return t.is_valid();
}
#endif // DEBUG_ENABLED

Rect2 AnimatedSprite2D::get_anchorable_rect() const { return _get_rect(); }

Rect2 AnimatedSprite2D::_get_rect() const
{
	if (frames.is_null() || !frames->has_animation(animation)) {
		return Rect2();
	}
	if (frame < 0 || frame >= frames->get_frame_count(animation)) {
		return Rect2();
	}

	Ref<Texture2D> t;
	if (!animation.is_empty()) {
		t = frames->get_frame_texture(animation, frame);
	}
	if (t.is_null()) {
		return Rect2();
	}
	Size2 s = t->get_size();

	Point2 ofs = offset;
	if (centered) {
		ofs -= s / 2;
	}

	if (s == Size2(0, 0)) {
		s = Size2(1, 1);
	}

	return Rect2(ofs, s);
}

Ref<SpriteFrames> AnimatedSprite2D::get_sprite_frames() const { return frames; }

int AnimatedSprite2D::get_frame() const { return frame; }

void AnimatedSprite2D::set_frame_progress(real_t p_progress) { frame_progress = p_progress; }

real_t AnimatedSprite2D::get_frame_progress() const { return frame_progress; }

void AnimatedSprite2D::set_speed_scale(float p_speed_scale) { speed_scale = p_speed_scale; }

float AnimatedSprite2D::get_speed_scale() const { return speed_scale; }

float AnimatedSprite2D::get_playing_speed() const
{
	if (!playing) {
		return 0;
	}
	return speed_scale * custom_speed_scale;
}

bool AnimatedSprite2D::is_centered() const { return centered; }

Point2 AnimatedSprite2D::get_offset() const { return offset; }

bool AnimatedSprite2D::is_flipped_h() const { return hflip; }

bool AnimatedSprite2D::is_flipped_v() const { return vflip; }

bool AnimatedSprite2D::is_playing() const { return playing; }

void AnimatedSprite2D::set_autoplay(const String& p_name)
{
	if (is_inside_tree() && !Engine::is_editor_hint()) {
		WARN_PRINT("Setting autoplay after the node has been added to the scene has no effect.");
	}

	autoplay = p_name;
}

String AnimatedSprite2D::get_autoplay() const { return autoplay; }

void AnimatedSprite2D::pause() { _stop_internal(false); }

void AnimatedSprite2D::stop() { _stop_internal(true); }

double AnimatedSprite2D::_get_frame_duration()
{
	if (frames.is_valid() && frames->has_animation(animation)) {
		return frames->get_frame_duration(animation, frame);
	}
	return 1.0;
}

void AnimatedSprite2D::_calc_frame_speed_scale()
{
	frame_speed_scale = 1.0 / _get_frame_duration();
}

String AnimatedSprite2D::get_animation() const { return animation; }

PackedStringArray AnimatedSprite2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (frames.is_null()) {
		warnings.push_back(
			RTR("A SpriteFrames resource must be created or set in the \"Sprite Frames\" property "
				"in order for AnimatedSprite2D to display frames."));
	}
	return warnings;
}

#ifdef TOOLS_ENABLED
void AnimatedSprite2D::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) const
{
	const String pf = p_function;
	if (p_idx == 0 && frames.is_valid()) {
		if (pf == "play" || pf == "play_backwards" || pf == "set_animation" ||
			pf == "set_autoplay") {
			List<String> al;
			frames->get_animation_list(&al);
			for (const String& name : al) {
				r_options->push_back(String(name).quote());
			}
		}
	}
	Node2D::get_argument_options(p_function, p_idx, r_options);
}
#endif // TOOLS_ENABLED

AnimatedSprite2D::AnimatedSprite2D() {}

void AnimatedSprite2D::_stop_internal(bool) {}

#include "servers/display/display_server.h"

class NavigationPolygon;
class NavigationMeshSourceGeometryData2D;

class MeshInstance2D : public Node2D
{
	Ref<Mesh> mesh;

	Ref<Texture2D> texture;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(MeshInstance2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void set_mesh(const Ref<Mesh>& p_mesh);
	Ref<Mesh> get_mesh() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

private:
	static RID _navmesh_source_geometry_parser;

public:
#ifndef NAVIGATION_2D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_2D_DISABLED

	virtual PackedStringArray get_configuration_warnings() const override;
};

#ifndef NAVIGATION_2D_DISABLED
#include <thirdparty/clipper2/include/clipper2/clipper.h>
#include "servers/display/display_server.h"
#endif // NAVIGATION_2D_DISABLED

RID MeshInstance2D::_navmesh_source_geometry_parser;

void MeshInstance2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		if (mesh.is_valid()) {
			draw_mesh(mesh.ptr(), texture);
		}
	} break;
	}
}

Ref<Mesh> MeshInstance2D::get_mesh() const { return mesh; }

Ref<Texture2D> MeshInstance2D::get_texture() const { return texture; }

#ifdef DEBUG_ENABLED
Rect2 MeshInstance2D::_edit_get_rect() const
{
	if (mesh.is_valid()) {
		AABB aabb = mesh->get_aabb();
		return Rect2(aabb.position.x, aabb.position.y, aabb.size.x, aabb.size.y);
	}

	return Node2D::_edit_get_rect();
}

bool MeshInstance2D::_edit_use_rect() const { return mesh.is_valid(); }
#endif // DEBUG_ENABLED

PackedStringArray MeshInstance2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (mesh.is_null()) {
		warnings.push_back(RTR("MeshInstance2D requires a Mesh to render anything. Please add a "
							   "mesh resource for it!"));
	}
	return warnings;
}

#include "servers/display/display_server.h"

class NavigationPolygon;
class NavigationMeshSourceGeometryData2D;

class MultiMeshInstance2D : public Node2D
{
	Ref<MultiMesh> multimesh;

	Ref<Texture2D> texture;

	void _refresh_interpolated();

protected:
	virtual void _physics_interpolated_changed() override;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(MultiMeshInstance2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
#endif // DEBUG_ENABLED

	void set_multimesh(const Ref<MultiMesh>& p_multimesh);
	Ref<MultiMesh> get_multimesh() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

private:
	static RID _navmesh_source_geometry_parser;

public:
#ifndef NAVIGATION_2D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_2D_DISABLED

	MultiMeshInstance2D() = default;
	~MultiMeshInstance2D() = default;
};

#ifndef NAVIGATION_2D_DISABLED
#include <thirdparty/clipper2/include/clipper2/clipper.h>
#include "servers/display/display_server.h"
#endif // NAVIGATION_2D_DISABLED

RID MultiMeshInstance2D::_navmesh_source_geometry_parser;

void MultiMeshInstance2D::_refresh_interpolated()
{
	if (is_inside_tree() && multimesh.is_valid()) {
		bool interpolated = is_physics_interpolated_and_enabled();
		multimesh->set_physics_interpolated(interpolated);
	}
}

void MultiMeshInstance2D::_physics_interpolated_changed()
{
	CanvasItem::_physics_interpolated_changed();
	_refresh_interpolated();
}

void MultiMeshInstance2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_refresh_interpolated();
		break;
	}
	case NOTIFICATION_DRAW: {
		if (multimesh.is_valid()) {
			draw_multimesh(multimesh.ptr(), texture);
		}
	} break;
	}
}

Ref<MultiMesh> MultiMeshInstance2D::get_multimesh() const { return multimesh; }

Ref<Texture2D> MultiMeshInstance2D::get_texture() const { return texture; }

#ifdef DEBUG_ENABLED
Rect2 MultiMeshInstance2D::_edit_get_rect() const
{
	if (multimesh.is_valid()) {
		AABB aabb = multimesh->get_aabb();
		return Rect2(aabb.position.x, aabb.position.y, aabb.size.x, aabb.size.y);
	}

	return Node2D::_edit_get_rect();
}
#endif // DEBUG_ENABLED

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.h"

RID Polygon2D::_navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

#ifdef TOOLS_ENABLED

void Polygon2D::_edit_set_pivot(const Point2& p_pivot)
{
	set_position(get_transform().xform(p_pivot));
	set_offset(get_offset() - p_pivot);
}

Point2 Polygon2D::_edit_get_pivot() const { return Vector2(); }

bool Polygon2D::_edit_use_pivot() const { return true; }
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
Rect2 Polygon2D::_edit_get_rect() const
{
	if (rect_cache_dirty) {
		int l = polygon.size();
		const Vector2* r = polygon.ptr();
		item_rect = Rect2();
		for (int i = 0; i < l; i++) {
			Vector2 pos = r[i] + offset;
			if (i == 0) {
				item_rect.position = pos;
			}
			else {
				item_rect.expand_to(pos);
			}
		}
		rect_cache_dirty = false;
	}

	return item_rect;
}

bool Polygon2D::_edit_use_rect() const { return polygon.size() > 0; }

#endif // DEBUG_ENABLED

Vector<Vector2> Polygon2D::get_polygon() const { return polygon; }

void Polygon2D::set_internal_vertex_count(int p_count) { internal_vertices = p_count; }

int Polygon2D::get_internal_vertex_count() const { return internal_vertices; }

Vector<Vector2> Polygon2D::get_uv() const { return uv; }

Color Polygon2D::get_color() const { return color; }

Vector<Color> Polygon2D::get_vertex_colors() const { return vertex_colors; }

Ref<Texture2D> Polygon2D::get_texture() const { return texture; }

Vector2 Polygon2D::get_texture_offset() const { return tex_ofs; }

real_t Polygon2D::get_texture_rotation() const { return tex_rot; }

Size2 Polygon2D::get_texture_scale() const { return tex_scale; }

bool Polygon2D::get_invert() const { return invert; }

bool Polygon2D::get_antialiased() const { return antialiased; }

real_t Polygon2D::get_invert_border() const { return invert_border; }

Vector2 Polygon2D::get_offset() const { return offset; }

void Polygon2D::add_bone(const NodePath& p_path, const Vector<float>& p_weights)
{
	bone_weights.push_back(Bone(p_path, p_weights));
}

int Polygon2D::get_bone_count() const { return bone_weights.size(); }

NodePath Polygon2D::get_bone_path(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, bone_weights.size(), NodePath());
	return bone_weights[p_index].first;
}

const Vector<float>& Polygon2D::get_bone_weights(int p_index) const
{
	static const Vector<float> EMPTY;
	ERR_FAIL_INDEX_V(p_index, bone_weights.size(), EMPTY);
	return bone_weights[p_index].second;
}

void Polygon2D::erase_bone(int p_idx)
{
	ERR_FAIL_INDEX(p_idx, bone_weights.size());
	bone_weights.remove_at(p_idx);
}

void Polygon2D::clear_bones() { bone_weights.clear(); }

NodePath Polygon2D::get_skeleton() const { return skeleton; }

Polygon2D::Polygon2D() { mesh = Renderer::mesh_create(); }

Polygon2D::~Polygon2D()
{
	// This will free the internally-allocated mesh instance, if allocated.
	ERR_FAIL_NULL(Renderer::data);
	Renderer::canvas_item_attach_skeleton(get_canvas_item(), RID());
	Renderer::free_rid(mesh);
}

void Polygon2D::set_offset(const Vector2& p_offset) {}

bool Polygon2D::_edit_is_selected_on_click(const Vector2& p_point, double p_tolerance) const
{
	return false;
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifdef TOOLS_ENABLED
#include "servers/display/display_server.h"
#endif // TOOLS_ENABLED

#ifdef TOOLS_ENABLED
bool Bone2D::_editor_get_show_bone_gizmo() const { return _editor_show_bone_gizmo; }
#endif // TOOLS_ENABLED

Transform2D Bone2D::get_rest() const { return rest; }

Transform2D Bone2D::get_skeleton_rest() const
{
	if (parent_bone) {
		return parent_bone->get_skeleton_rest() * rest;
	}
	else {
		return rest;
	}
}

void Bone2D::apply_rest() { set_transform(rest); }

int Bone2D::get_index_in_skeleton() const
{
	ERR_FAIL_NULL_V(skeleton, -1);
	skeleton->_update_bone_setup();
	return skeleton_index;
}

PackedStringArray Bone2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (!skeleton) {
		if (parent_bone) {
			warnings.push_back(RTR("This Bone2D chain should end at a Skeleton2D node."));
		}
		else {
			warnings.push_back(
				RTR("A Bone2D only works with a Skeleton2D or another Bone2D as parent node."));
		}
	}

	if (rest == Transform2D(0, 0, 0, 0, 0, 0)) {
		warnings.push_back(
			RTR("This bone lacks a proper REST pose. Go to the Skeleton2D node and set one."));
	}

	return warnings;
}

bool Bone2D::get_autocalculate_length_and_angle() const { return autocalculate_length_and_angle; }

real_t Bone2D::get_length() const { return length; }

real_t Bone2D::get_bone_angle() const { return bone_angle; }

Bone2D::Bone2D()
{
	skeleton = nullptr;
	parent_bone = nullptr;
	skeleton_index = -1;
	length = 16;
	bone_angle = 0;
	autocalculate_length_and_angle = true;
	set_notify_local_transform(true);
	set_hide_clip_children(true);
	// this is a clever hack so the bone knows no rest has been set yet, allowing to show an error.
	for (int i = 0; i < 3; i++) {
		rest[i] = Vector2(0, 0);
	}
	copy_transform_to_cache = true;
}

Bone2D::~Bone2D()
{
#ifdef TOOLS_ENABLED
	if (!editor_gizmo_rid.is_null()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(editor_gizmo_rid);
	}
#endif // TOOLS_ENABLED
}

//////////////////////////////////////

void Skeleton2D::_update_transform()
{
	if (bone_setup_dirty) {
		_update_bone_setup();
		return; // above will update transform anyway
	}
	if (!transform_dirty) {
		return;
	}

	transform_dirty = false;

	for (uint32_t i = 0; i < bones.size(); i++) {
		ERR_CONTINUE(std::get<1>(bones[i]) >= (int)i);
		if (std::get<1>(bones[i]) >= 0) {
			std::get<2>(bones[i]) =
				std::get<2>(bones[std::get<1>(bones[i])]) * std::get<0>(bones[i])->get_transform();
		}
		else {
			std::get<2>(bones[i]) = std::get<0>(bones[i])->get_transform();
		}
	}

	for (uint32_t i = 0; i < bones.size(); i++) {
		Transform2D final_xform = std::get<2>(bones[i]) * std::get<3>(bones[i]);
		Renderer::skeleton_bone_set_transform_2d(skeleton, i, final_xform);
	}
}

int Skeleton2D::get_bone_count() const
{
	ERR_FAIL_COND_V(!is_inside_tree(), 0);

	if (bone_setup_dirty) {
		// TODO: Is this necessary? It doesn't seem to change bones.size()
		const_cast<Skeleton2D*>(this)->_update_bone_setup();
	}

	return bones.size();
}

Bone2D* Skeleton2D::get_bone(int p_idx)
{
	ERR_FAIL_COND_V(!is_inside_tree(), nullptr);
	ERR_FAIL_INDEX_V(p_idx, (int)bones.size(), nullptr);

	return std::get<0>(bones[p_idx]);
}

void Skeleton2D::_update_process_mode()
{
	bool process = modification_stack.is_valid() && is_inside_tree();
	if (!process) {
		// We might have another reason to process.
		process = is_physics_interpolated_and_enabled() && is_visible_in_tree();
	}

	set_process_internal(process);
	set_physics_process_internal(process);
}

void Skeleton2D::_ensure_update_interpolation_data()
{
	uint64_t tick = Engine::get_physics_frames();

	if (_interpolation_data.second.first != tick) {
		_interpolation_data.first.second = _interpolation_data.first.first;
		_interpolation_data.second.first = tick;
	}
}

void Skeleton2D::_physics_interpolated_changed() { _update_process_mode(); }

void Skeleton2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_READY: {
		if (bone_setup_dirty) {
			_update_bone_setup();
		}
		if (transform_dirty) {
			_update_transform();
		}
		request_ready();
	} break;

	case NOTIFICATION_ENTER_TREE: {
		_update_process_mode();

		if (is_physics_interpolated_and_enabled()) {
			_interpolation_data.first.first = get_global_transform();
			_interpolation_data.first.second = _interpolation_data.first.first;
		}
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		if (is_physics_interpolated_and_enabled()) {
			_ensure_update_interpolation_data();
			if (Engine::is_in_physics_frame()) {
				_interpolation_data.first.first = get_global_transform();
			}
		}
		else {
			Renderer::skeleton_set_base_transform_2d(skeleton, get_global_transform());
		}
	} break;

	case NOTIFICATION_RESET_PHYSICS_INTERPOLATION: {
		_interpolation_data.first.first = get_global_transform();
		_interpolation_data.first.second = _interpolation_data.first.first;
	} break;

	case NOTIFICATION_INTERNAL_PROCESS: {
		if (is_physics_interpolated_and_enabled()) {
			Transform2D res;
			TransformInterpolator::interpolate_transform_2d(_interpolation_data.first.second,
				_interpolation_data.first.first, res,
				Engine::get_physics_interpolation_fraction());
			Renderer::skeleton_set_base_transform_2d(skeleton, res);
		}
		if (modification_stack.is_valid()) {
			execute_modifications(get_process_delta_time(),
				SkeletonModificationStack2D::EXECUTION_MODE::execution_mode_process);
		}
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (is_physics_interpolated_and_enabled()) {
			_ensure_update_interpolation_data();
			_interpolation_data.first.first = get_global_transform();
		}
		if (modification_stack.is_valid()) {
			execute_modifications(get_physics_process_delta_time(),
				SkeletonModificationStack2D::EXECUTION_MODE::execution_mode_physics_process);
		}
	} break;

	case NOTIFICATION_POST_ENTER_TREE: {
		set_modification_stack(modification_stack);
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
		_update_process_mode();
	} break;

#ifdef TOOLS_ENABLED
	case NOTIFICATION_DRAW: {
		if (Engine::is_editor_hint()) {
			if (modification_stack.is_valid()) {
				modification_stack->draw_editor_gizmos();
			}
		}
	} break;
#endif // TOOLS_ENABLED
	}
}

RID Skeleton2D::get_skeleton() const { return skeleton; }

void Skeleton2D::set_bone_local_pose_override(
	int p_bone_idx, Transform2D p_override, real_t p_amount, bool p_persistent)
{
	ERR_FAIL_INDEX_MSG(p_bone_idx, (int)bones.size(), "Bone index is out of range!");
	std::get<4>(bones[p_bone_idx]) = p_override;
	std::get<5>(bones[p_bone_idx]) = p_amount;
	std::get<6>(bones[p_bone_idx]) = p_persistent;
}

Transform2D Skeleton2D::get_bone_local_pose_override(int p_bone_idx)
{
	ERR_FAIL_INDEX_V_MSG(
		p_bone_idx, (int)bones.size(), Transform2D(), "Bone index is out of range!");
	return std::get<4>(bones[p_bone_idx]);
}

void Skeleton2D::set_modification_stack(Ref<SkeletonModificationStack2D> p_stack)
{
	if (modification_stack.is_valid()) {
		modification_stack->is_setup = false;
		modification_stack->set_skeleton(nullptr);
	}
	modification_stack = p_stack;
	if (modification_stack.is_valid() && is_inside_tree()) {
		modification_stack->set_skeleton(this);
		modification_stack->setup();

#ifdef TOOLS_ENABLED
		modification_stack->set_editor_gizmos_dirty(true);
#endif // TOOLS_ENABLED
	}
	_update_process_mode();
}

Ref<SkeletonModificationStack2D> Skeleton2D::get_modification_stack() const
{
	return modification_stack;
}

Skeleton2D::Skeleton2D()
{
	skeleton = Renderer::skeleton_create();
	set_notify_transform(true);
	set_hide_clip_children(true);
}

Skeleton2D::~Skeleton2D()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(skeleton);
}

void Skeleton2D::_update_bone_setup() {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

class Control;
#ifndef NAVIGATION_2D_DISABLED
class NavigationMeshSourceGeometryData2D;
#endif // NAVIGATION_2D_DISABLED
class TileMapLayer;
class TerrainConstraint;

enum TileMapDataFormat
{
	TILE_MAP_DATA_FORMAT_1 = 0,
	TILE_MAP_DATA_FORMAT_2,
	TILE_MAP_DATA_FORMAT_3,
	TILE_MAP_DATA_FORMAT_MAX,
};

class TileMap : public Node2D
{
public:
	// Kept for compatibility, but should use TileMapLayer::VisibilityMode instead.
	enum VisibilityMode
	{
		VISIBILITY_MODE_DEFAULT,
		VISIBILITY_MODE_FORCE_SHOW,
		VISIBILITY_MODE_FORCE_HIDE,
	};

private:
	// A compatibility enum to specify how is the data if formatted.
	mutable TileMapDataFormat format = TileMapDataFormat::TILE_MAP_DATA_FORMAT_3;

	// Properties.
	Ref<TileSet> tile_set;
	int rendering_quadrant_size = 16;
	bool collision_animatable = false;
	VisibilityMode collision_visibility_mode = VISIBILITY_MODE_DEFAULT;
#ifndef NAVIGATION_2D_DISABLED
	VisibilityMode navigation_visibility_mode = VISIBILITY_MODE_DEFAULT;
#endif // NAVIGATION_2D_DISABLED

	// Layers.
	LocalVector<TileMapLayer*> layers;

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	// Transforms for collision_animatable.
	Transform2D last_valid_transform;
	Transform2D new_transform;

	void _emit_changed();

	// Kept for compatibility with TileMap. With TileMapLayers as individual nodes, the format is
	// stored directly in the array.
	void _set_tile_map_data_using_compatibility_format(
		int p_layer, TileMapDataFormat p_format, const Vector<int>& p_data);
	Vector<int> _get_tile_map_data_using_compatibility_format(int p_layer) const;
	void _set_layer_tile_data(int p_layer, const PackedInt32Array& p_data);

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(TileMap, Node2D)

#ifndef DISABLE_DEPRECATED
	Rect2i _get_used_rect_bind_compat_78328();
	void _set_quadrant_size_bind_compat_81070(int p_quadrant_size);
	int _get_quadrant_size_bind_compat_81070() const;
	VisibilityMode _get_collision_visibility_mode_bind_compat_87115();
#ifndef NAVIGATION_2D_DISABLED
	VisibilityMode _get_navigation_visibility_mode_bind_compat_87115();
#endif // NAVIGATION_2D_DISABLED

	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
#endif // DEBUG_ENABLED

#ifndef DISABLE_DEPRECATED
	void force_update(int p_layer);
#endif // DISABLE_DEPRECATED

	void set_rendering_quadrant_size(int p_size);
	int get_rendering_quadrant_size() const;

	// Accessors.
	void set_tileset(const Ref<TileSet>& p_tileset);
	Ref<TileSet> get_tileset() const;

	// Layers management.
	int get_layers_count() const;
	void add_layer(int p_to_pos);
	void move_layer(int p_layer, int p_to_pos);
	void remove_layer(int p_layer);

	void set_layer_name(int p_layer, String p_name);
	String get_layer_name(int p_layer) const;
	void set_layer_enabled(int p_layer, bool p_visible);
	bool is_layer_enabled(int p_layer) const;
	void set_layer_modulate(int p_layer, Color p_modulate);
	Color get_layer_modulate(int p_layer) const;
	bool is_layer_y_sort_enabled(int p_layer) const;
	int get_layer_y_sort_origin(int p_layer) const;
	void set_layer_z_index(int p_layer, int p_z_index);
	int get_layer_z_index(int p_layer) const;
#ifndef NAVIGATION_2D_DISABLED
	void set_layer_navigation_enabled(int p_layer, bool p_enabled);
	bool is_layer_navigation_enabled(int p_layer) const;
	void set_layer_navigation_map(int p_layer, RID p_map);
	RID get_layer_navigation_map(int p_layer) const;
#endif // NAVIGATION_2D_DISABLED

	void set_collision_animatable(bool p_collision_animatable);
	bool is_collision_animatable() const;

	// Debug visibility modes.
	void set_collision_visibility_mode(VisibilityMode p_show_collision);
	VisibilityMode get_collision_visibility_mode() const;

#ifndef NAVIGATION_2D_DISABLED
	void set_navigation_visibility_mode(VisibilityMode p_show_navigation);
	VisibilityMode get_navigation_visibility_mode() const;
#endif // NAVIGATION_2D_DISABLED

	// Cells accessors.
	void set_cell(int p_layer, const Vector2i& p_coords, int p_source_id = TileSet::INVALID_SOURCE,
		const Vector2i p_atlas_coords = TileSetSource::INVALID_ATLAS_COORDS,
		int p_alternative_tile = 0);
	void erase_cell(int p_layer, const Vector2i& p_coords);
	int get_cell_source_id(int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	Vector2i get_cell_atlas_coords(
		int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	int get_cell_alternative_tile(
		int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	// Helper method to make accessing the data easier.
	TileData* get_cell_tile_data(
		int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;

	bool is_cell_flipped_h(int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	bool is_cell_flipped_v(int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	bool is_cell_transposed(
		int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;

	// Patterns.
	Ref<TileMapPattern> get_pattern(int p_layer, TypedArray<Vector2i> p_coords_array);
	Vector2i map_pattern(const Vector2i& p_position_in_tilemap, const Vector2i& p_coords_in_pattern,
		Ref<TileMapPattern> p_pattern);
	void set_pattern(int p_layer, const Vector2i& p_position, const Ref<TileMapPattern> p_pattern);

	// Terrains (Not exposed).
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_constraints(int p_layer,
		const Vector<Vector2i>& p_to_replace, int p_terrain_set,
		const RBSet<TerrainConstraint>& p_constraints);
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_connect(int p_layer,
		const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true);
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_path(int p_layer,
		const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true);
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_pattern(int p_layer,
		const Vector<Vector2i>& p_coords_array, int p_terrain_set,
		TileSet::TerrainsPattern p_terrains_pattern, bool p_ignore_empty_terrains = true);

	// Terrains (exposed).
	void set_cells_terrain_connect(int p_layer, TypedArray<Vector2i> p_cells, int p_terrain_set,
		int p_terrain, bool p_ignore_empty_terrains = true);
	void set_cells_terrain_path(int p_layer, TypedArray<Vector2i> p_path, int p_terrain_set,
		int p_terrain, bool p_ignore_empty_terrains = true);

	// Not exposed to users.
	TileMapCell get_cell(int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	int get_effective_quadrant_size(int p_layer) const;

	Vector2 map_to_local(const Vector2i& p_pos) const;
	Vector2i local_to_map(const Vector2& p_pos) const;
	bool is_existing_neighbor(TileSet::CellNeighbor p_cell_neighbor) const;
	Vector2i get_neighbor_cell(
		const Vector2i& p_coords, TileSet::CellNeighbor p_cell_neighbor) const;

	TypedArray<Vector2i> get_used_cells(int p_layer) const;
	TypedArray<Vector2i> get_used_cells_by_id(int p_layer,
		int p_source_id = TileSet::INVALID_SOURCE,
		const Vector2i p_atlas_coords = TileSetSource::INVALID_ATLAS_COORDS,
		int p_alternative_tile = TileSetSource::INVALID_TILE_ALTERNATIVE) const;
	Rect2i get_used_rect() const;

	// Override some methods of the CanvasItem class to pass the changes to the quadrants
	// CanvasItems.
	virtual void set_light_mask(int p_light_mask) override;
	virtual void set_self_modulate(const Color& p_self_modulate) override;
	virtual void set_texture_filter(CanvasItem::TextureFilter p_texture_filter) override;
	virtual void set_texture_repeat(CanvasItem::TextureRepeat p_texture_repeat) override;

#ifndef PHYSICS_2D_DISABLED
	// For finding tiles from collision.
	Vector2i get_coords_for_body_rid(RID p_physics_body);
	// For getting their layers as well.
	int get_layer_for_body_rid(RID p_physics_body);
#endif // PHYSICS_2D_DISABLED

	// Fixing and clearing methods.
	void fix_invalid_tiles();

#ifdef TOOLS_ENABLED
	// Moving layers outside of TileMap.
	TileMapLayer* duplicate_layer_from_internal(int p_layer);
#endif // TOOLS_ENABLED

	// Clears tiles from a given layer.
	void clear_layer(int p_layer);
	void clear();

	// Force a TileMap update.
	void update_internals();
	void notify_runtime_tile_data_update(int p_layer = -1);

	// Helpers?
	TypedArray<Vector2i> get_surrounding_cells(const Vector2i& p_coords);

	// Configuration warnings.
	PackedStringArray get_configuration_warnings() const override;

#ifndef NAVIGATION_2D_DISABLED
private:
	static RID _navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

#ifndef NAVIGATION_2D_DISABLED
public:
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_2D_DISABLED

	TileMap();
};

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_3D_DISABLED

#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.h"
RID TileMapLayer::_navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

Vector2i TileMapLayer::_coords_to_quadrant_coords(
	const Vector2i& p_coords, const int p_quadrant_size) const
{
	return Vector2i(p_coords.x > 0 ? p_coords.x / p_quadrant_size
								   : (p_coords.x - (p_quadrant_size - 1)) / p_quadrant_size,
		p_coords.y > 0 ? p_coords.y / p_quadrant_size
					   : (p_coords.y - (p_quadrant_size - 1)) / p_quadrant_size);
}

#ifdef DEBUG_ENABLED
constexpr int TILE_MAP_DEBUG_QUADRANT_SIZE = 16;

void TileMapLayer::_debug_update(bool) {}

#endif // DEBUG_ENABLED

Color TileMapLayer::_highlight_color(const Color& p_modulate) const
{
	if (highlight_mode == HIGHLIGHT_MODE_BELOW) {
		return p_modulate.darkened(0.5);
	}
	if (highlight_mode == HIGHLIGHT_MODE_ABOVE) {
		Color c = p_modulate.darkened(0.5);
		c.a *= 0.3;
		return c;
	}
	return p_modulate;
}

void TileMapLayer::_rendering_notification(int p_what)
{
	if (p_what == NOTIFICATION_TRANSFORM_CHANGED || p_what == NOTIFICATION_ENTER_CANVAS ||
		p_what == NOTIFICATION_VISIBILITY_CHANGED) {
		if (tile_set.is_valid()) {
			Transform2D tilemap_xform = get_global_transform();
			for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
				const CellData& cell_data = kv.value;
				for (const LocalVector<RID>& polygons : cell_data.occluders) {
					for (const RID& rid : polygons) {
						if (rid.is_null()) {
							continue;
						}
						Transform2D xform(0, tile_set->map_to_local(kv.key));
						Renderer::canvas_light_occluder_attach_to_canvas(rid, get_canvas());
						Renderer::canvas_light_occluder_set_transform(rid, tilemap_xform * xform);
					}
				}
			}
		}
	}
	else if (p_what == NOTIFICATION_RESET_PHYSICS_INTERPOLATION) {
		if (is_physics_interpolated_and_enabled() && is_visible_in_tree()) {
			for (const KeyValue<Vector2i, Ref<RenderingQuadrant>>& kv : rendering_quadrant_map) {
				for (const RID& ci : kv.value->canvas_items) {
					if (ci.is_valid()) {
						Renderer::canvas_item_reset_physics_interpolation(ci);
					}
				}
			}
		}
	}
}

void TileMapLayer::_rendering_occluders_clear_cell(CellData& r_cell_data)
{
	// Free the occluders.
	for (const LocalVector<RID>& polygons : r_cell_data.occluders) {
		for (const RID& rid : polygons) {
			Renderer::free_rid(rid);
		}
	}
	r_cell_data.occluders.clear();
}

#ifndef NAVIGATION_2D_DISABLED

void TileMapLayer::_navigation_update(bool p_force_cleanup)
{
	ERR_FAIL_COND(!NavigationServer2D::is_initialized());

	// Check if we should cleanup everything.
	bool forced_cleanup = p_force_cleanup || !enabled || !navigation_enabled || !is_inside_tree() ||
						  tile_set.is_null();
	if (forced_cleanup && _navigation_was_cleaned_up) {
		return;
	}

	// ----------- Layer level processing -----------
	// All this processing is kept for compatibility with the TileMap node.
	// Otherwise, layers shall use the World2D navigation map or define a custom one with
	// set_navigation_map(...).
	if (tile_map_node) {
		if (forced_cleanup) {
			if (navigation_map_override.is_valid()) {
				NavigationServer2D::free_rid(navigation_map_override);
				navigation_map_override = RID();
			}
		}
		else {
			// Update navigation maps.
			if (!navigation_map_override.is_valid()) {
				if (layer_index_in_tile_map_node > 0) {
					// Create a dedicated map for each layer.
					RID new_layer_map = NavigationServer2D::map_create();
					// Set the default NavigationPolygon cell_size on the new map as a mismatch
					// causes an error.
					NavigationServer2D::map_set_cell_size(new_layer_map, NavigationDefaults2D::NAV_MESH_CELL_SIZE);
					NavigationServer2D::map_set_active(new_layer_map, true);
					navigation_map_override = new_layer_map;
				}
			}
		}
	}

	// ----------- Navigation regions processing -----------
	if (forced_cleanup) {
		// Clean everything.
		for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
			_navigation_clear_cell(kv.value);
		}
	}
	else {
		if (_navigation_was_cleaned_up || dirty_flags[DIRTY_FLAGS_TILE_SET] ||
			dirty_flags[DIRTY_FLAGS_LAYER_IN_TREE] ||
			dirty_flags[DIRTY_FLAGS_LAYER_NAVIGATION_MAP]) {
			// Update all cells.
			for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
				_navigation_update_cell(kv.value);
			}
		}
		else {
			// Update dirty cells.
			for (SelfList<CellData>* cell_data_list_element = dirty_cell_list.first();
				 cell_data_list_element; cell_data_list_element = cell_data_list_element->next()) {
				CellData& cell_data = *cell_data_list_element->self();
				_navigation_update_cell(cell_data);
			}
		}
	}

	// -----------
	// Mark the navigation state as up to date.
	_navigation_was_cleaned_up = forced_cleanup;
}

void TileMapLayer::_navigation_notification(int p_what)
{
	if (p_what == NOTIFICATION_TRANSFORM_CHANGED) {
		if (tile_set.is_valid()) {
			Transform2D tilemap_xform = get_global_transform();
			for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
				const CellData& cell_data = kv.value;
				// Update navigation regions transform.
				for (const RID& region : cell_data.navigation_regions) {
					if (!region.is_valid()) {
						continue;
					}
					Transform2D tile_transform;
					tile_transform.set_origin(tile_set->map_to_local(kv.key));
					NavigationServer2D::region_set_transform(
						region, tilemap_xform * tile_transform);
				}
			}
		}
	}
}

void TileMapLayer::_navigation_clear_cell(CellData& r_cell_data)
{
	// Clear navigation shapes.
	for (uint32_t i = 0; i < r_cell_data.navigation_regions.size(); i++) {
		const RID& region = r_cell_data.navigation_regions[i];
		if (region.is_valid()) {
			NavigationServer2D::region_set_map(region, RID());
			NavigationServer2D::free_rid(region);
		}
	}
	r_cell_data.navigation_regions.clear();
}

#ifdef DEBUG_ENABLED

#endif // DEBUG_ENABLED
#endif // NAVIGATION_2D_DISABLED

void TileMapLayer::_scenes_update(bool p_force_cleanup)
{
	// Check if we should cleanup everything.
	bool forced_cleanup = p_force_cleanup || !enabled || !is_inside_tree() || tile_set.is_null();
	if (forced_cleanup && _scenes_was_cleaned_up) {
		return;
	}

	if (forced_cleanup) {
		// Clean everything.
		for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
			_scenes_clear_cell(kv.value);
		}
	}
	else {
		if (_scenes_was_cleaned_up || dirty_flags[DIRTY_FLAGS_TILE_SET] ||
			dirty_flags[DIRTY_FLAGS_LAYER_IN_TREE] ||
			dirty_flags[DIRTY_FLAGS_LAYER_HIGHLIGHT_MODE]) {
			// Update all cells.
			for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
				_scenes_update_cell(kv.value);
			}
		}
		else {
			// Update dirty cells.
			for (SelfList<CellData>* cell_data_list_element = dirty_cell_list.first();
				 cell_data_list_element; cell_data_list_element = cell_data_list_element->next()) {
				CellData& cell_data = *cell_data_list_element->self();
				_scenes_update_cell(cell_data);
			}
		}
	}

	// -----------
	// Mark the scenes state as up to date.
	_scenes_was_cleaned_up = forced_cleanup;
}

void TileMapLayer::_scenes_clear_cell(CellData& r_cell_data)
{
	// Cleanup existing scene.
	Node* node = nullptr;
	if (tile_map_node) {
		// Compatibility with TileMap.
		node = tile_map_node->get_node_or_null(r_cell_data.scene);
	}
	else {
		node = get_node_or_null(r_cell_data.scene);
	}
	if (node) {
		node->queue_free();
	}
	r_cell_data.scene = "";
}

#ifdef DEBUG_ENABLED

#endif // DEBUG_ENABLED

void TileMapLayer::_set_scene_transform_with_alternative(
	Node2D* p_scene, const Vector2& p_cell_position, const int p_alternative_id)
{
	// Determine the transformations based on the alternative ID.
	bool transform_flip_h = p_alternative_id & TileSetAtlasSource::TRANSFORM_FLIP_H;
	bool transform_flip_v = p_alternative_id & TileSetAtlasSource::TRANSFORM_FLIP_V;
	bool transform_transpose = p_alternative_id & TileSetAtlasSource::TRANSFORM_TRANSPOSE;

	int axis_h = transform_transpose ? 1 : 0;
	int axis_v = 1 - axis_h;

	Transform2D xform;
	xform[axis_h].x = transform_flip_h ? -1.0f : 1.0f;
	xform[axis_h].y = 0.0f;
	xform[axis_v].x = 0.0f;
	xform[axis_v].y = transform_flip_v ? -1.0f : 1.0f;
	xform.set_origin(p_cell_position);

	p_scene->set_transform(xform * p_scene->get_transform());
}

/////////////////////////////////////////////////////////////////////

void TileMapLayer::_build_runtime_update_tile_data(bool p_force_cleanup)
{
	// Check if we should cleanup everything.
	bool forced_cleanup =
		p_force_cleanup || !enabled || tile_set.is_null() || !is_visible_in_tree();
	if (!forced_cleanup) {
		if (_runtime_update_tile_data_was_cleaned_up || dirty_flags[DIRTY_FLAGS_TILE_SET]) {
			_runtime_update_needs_all_cells_cleaned_up = true;
			for (KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
				_build_runtime_update_tile_data_for_cell(E.value, false);
			}
		}
		else if (dirty_flags[DIRTY_FLAGS_LAYER_RUNTIME_UPDATE]) {
			for (KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
				_build_runtime_update_tile_data_for_cell(E.value, false, true);
			}
		}
		else {
			for (SelfList<CellData>* cell_data_list_element = dirty_cell_list.first();
				 cell_data_list_element; cell_data_list_element = cell_data_list_element->next()) {
				CellData& cell_data = *cell_data_list_element->self();
				_build_runtime_update_tile_data_for_cell(cell_data, false);
			}
		}
	}

	// -----------
	// Mark the tile data state as up to date.
	_runtime_update_tile_data_was_cleaned_up = forced_cleanup;
}

void TileMapLayer::_clear_runtime_update_tile_data()
{
	if (_runtime_update_needs_all_cells_cleaned_up) {
		for (KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
			_clear_runtime_update_tile_data_for_cell(E.value);
		}
		_runtime_update_needs_all_cells_cleaned_up = false;
	}
	else {
		for (SelfList<CellData>* cell_data_list_element = dirty_cell_list.first();
			 cell_data_list_element; cell_data_list_element = cell_data_list_element->next()) {
			CellData& r_cell_data = *cell_data_list_element->self();
			_clear_runtime_update_tile_data_for_cell(r_cell_data);
		}
	}
}

void TileMapLayer::_clear_runtime_update_tile_data_for_cell(CellData& r_cell_data)
{
	// Clear the runtime tile data.
	if (r_cell_data.runtime_tile_data_cache) {
		memdelete(r_cell_data.runtime_tile_data_cache);
		r_cell_data.runtime_tile_data_cache = nullptr;
	}
}

TileSet::TerrainsPattern TileMapLayer::_get_best_terrain_pattern_for_constraints(int p_terrain_set,
	const Vector2i& p_position, const RBSet<TerrainConstraint>& p_constraints,
	TileSet::TerrainsPattern p_current_pattern) const
{
	if (tile_set.is_null()) {
		return TileSet::TerrainsPattern();
	}
	// Returns all tiles compatible with the given constraints.
	RBMap<TileSet::TerrainsPattern, int> terrain_pattern_score;
	RBSet<TileSet::TerrainsPattern> pattern_set = tile_set->get_terrains_pattern_set(p_terrain_set);
	ERR_FAIL_COND_V(pattern_set.is_empty(), TileSet::TerrainsPattern());
	for (TileSet::TerrainsPattern& terrain_pattern : pattern_set) {
		int score = 0;

		// Check the center bit constraint.
		TerrainConstraint terrain_constraint =
			TerrainConstraint(tile_set, p_position, terrain_pattern.get_terrain());
		const RBSet<TerrainConstraint>::Element* in_set_constraint_element =
			p_constraints.find(terrain_constraint);
		if (in_set_constraint_element) {
			if (in_set_constraint_element->get().get_terrain() !=
				terrain_constraint.get_terrain()) {
				score += in_set_constraint_element->get().get_priority();
			}
		}
		else if (p_current_pattern.get_terrain() != terrain_pattern.get_terrain()) {
			continue; // Ignore a pattern that cannot keep bits without constraints unmodified.
		}

		// Check the surrounding bits
		bool invalid_pattern = false;
		for (int i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(i);
			if (tile_set->is_valid_terrain_peering_bit(p_terrain_set, bit)) {
				// Check if the bit is compatible with the constraints.
				TerrainConstraint terrain_bit_constraint = TerrainConstraint(
					tile_set, p_position, bit, terrain_pattern.get_terrain_peering_bit(bit));
				in_set_constraint_element = p_constraints.find(terrain_bit_constraint);
				if (in_set_constraint_element) {
					if (in_set_constraint_element->get().get_terrain() !=
						terrain_bit_constraint.get_terrain()) {
						score += in_set_constraint_element->get().get_priority();
					}
				}
				else if (p_current_pattern.get_terrain_peering_bit(bit) !=
						   terrain_pattern.get_terrain_peering_bit(bit)) {
					invalid_pattern = true; // Ignore a pattern that cannot keep bits without
											// constraints unmodified.
					break;
				}
			}
		}
		if (invalid_pattern) {
			continue;
		}

		terrain_pattern_score[terrain_pattern] = score;
	}

	// Compute the minimum score.
	TileSet::TerrainsPattern min_score_pattern = p_current_pattern;
	int min_score = INT32_MAX;
	for (KeyValue<TileSet::TerrainsPattern, int> E : terrain_pattern_score) {
		if (E.value < min_score) {
			min_score_pattern = E.key;
			min_score = E.value;
		}
	}

	return min_score_pattern;
}

RBSet<TerrainConstraint> TileMapLayer::_get_terrain_constraints_from_added_pattern(
	const Vector2i& p_position, int p_terrain_set,
	TileSet::TerrainsPattern p_terrains_pattern) const
{
	if (tile_set.is_null()) {
		return RBSet<TerrainConstraint>();
	}

	// Compute the constraints needed from the surrounding tiles.
	RBSet<TerrainConstraint> output;
	output.insert(TerrainConstraint(tile_set, p_position, p_terrains_pattern.get_terrain()));

	for (uint32_t i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) {
		TileSet::CellNeighbor side = TileSet::CellNeighbor(i);
		if (tile_set->is_valid_terrain_peering_bit(p_terrain_set, side)) {
			TerrainConstraint c = TerrainConstraint(
				tile_set, p_position, side, p_terrains_pattern.get_terrain_peering_bit(side));
			output.insert(c);
		}
	}

	return output;
}

RBSet<TerrainConstraint> TileMapLayer::_get_terrain_constraints_from_painted_cells_list(
	const RBSet<Vector2i>& p_painted, int p_terrain_set, bool p_ignore_empty_terrains) const
{
	if (tile_set.is_null()) {
		return RBSet<TerrainConstraint>();
	}

	ERR_FAIL_INDEX_V(p_terrain_set, tile_set->get_terrain_sets_count(), RBSet<TerrainConstraint>());

	// Build a set of dummy constraints to get the constrained points.
	RBSet<TerrainConstraint> dummy_constraints;
	for (const Vector2i& E : p_painted) {
		for (int i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) { // Iterates over neighbor bits.
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(i);
			if (tile_set->is_valid_terrain_peering_bit(p_terrain_set, bit)) {
				dummy_constraints.insert(TerrainConstraint(tile_set, E, bit, -1));
			}
		}
	}

	// For each constrained point, we get all overlapping tiles, and select the most adequate
	// terrain for it.
	RBSet<TerrainConstraint> constraints;
	for (const TerrainConstraint& E_constraint : dummy_constraints) {
		HashMap<int, int> terrain_count;

		// Count the number of occurrences per terrain.
		HashMap<Vector2i, TileSet::CellNeighbor> overlapping_terrain_bits =
			E_constraint.get_overlapping_coords_and_peering_bits();
		for (const KeyValue<Vector2i, TileSet::CellNeighbor>& E_overlapping :
			overlapping_terrain_bits) {
			TileData* neighbor_tile_data = nullptr;
			TileMapCell neighbor_cell = get_cell(E_overlapping.key);
			if (neighbor_cell._i16[0] != TileSet::INVALID_SOURCE) {
				Ref<TileSetSource> source = tile_set->get_source(neighbor_cell._i16[0]);
				Ref<TileSetAtlasSource> atlas_source = source;
				if (atlas_source.is_valid()) {
					TileData* tile_data = atlas_source->get_tile_data(
						neighbor_cell.get_atlas_coords(), neighbor_cell._i16[3]);
					if (tile_data && tile_data->get_terrain_set() == p_terrain_set) {
						neighbor_tile_data = tile_data;
					}
				}
			}

			int terrain = neighbor_tile_data ? neighbor_tile_data->get_terrain_peering_bit(
												   TileSet::CellNeighbor(E_overlapping.value))
											 : -1;
			if (!p_ignore_empty_terrains || terrain >= 0) {
				if (!terrain_count.has(terrain)) {
					terrain_count[terrain] = 0;
				}
				terrain_count[terrain] += 1;
			}
		}

		// Get the terrain with the max number of occurrences.
		int max = 0;
		int max_terrain = -1;
		for (const KeyValue<int, int>& E_terrain_count : terrain_count) {
			if (E_terrain_count.value > max) {
				max = E_terrain_count.value;
				max_terrain = E_terrain_count.key;
			}
		}

		// Set the adequate terrain.
		if (max > 0) {
			TerrainConstraint c = E_constraint;
			c.set_terrain(max_terrain);
			constraints.insert(c);
		}
	}

	// Add the centers as constraints.
	for (Vector2i E_coords : p_painted) {
		TileData* tile_data = nullptr;
		TileMapCell cell = get_cell(E_coords);
		if (cell._i16[0] != TileSet::INVALID_SOURCE) {
			Ref<TileSetSource> source = tile_set->get_source(cell._i16[0]);
			Ref<TileSetAtlasSource> atlas_source = source;
			if (atlas_source.is_valid()) {
				tile_data =
					atlas_source->get_tile_data(cell.get_atlas_coords(), cell._i16[3]);
			}
		}

		int terrain = (tile_data && tile_data->get_terrain_set() == p_terrain_set)
						  ? tile_data->get_terrain()
						  : -1;
		if (!p_ignore_empty_terrains || terrain >= 0) {
			constraints.insert(TerrainConstraint(tile_set, E_coords, terrain));
		}
	}

	return constraints;
}

void TileMapLayer::_update_notify_local_transform()
{
	bool notify = is_using_kinematic_bodies() || is_y_sort_enabled();
	if (!notify) {
		if (is_y_sort_enabled()) {
			notify = true;
		}
	}
	set_notify_local_transform(notify);
}

void TileMapLayer::_deferred_internal_update()
{
	// Other updates.
	if (!pending_update) {
		return;
	}

	// Update dirty quadrants on layers.
	_internal_update(false);
}

void TileMapLayer::_internal_update(bool p_force_cleanup)
{
	// Find TileData that need a runtime modification.
	// This may add cells to the dirty list if a runtime modification has been notified.
	_build_runtime_update_tile_data(p_force_cleanup);

	// Callback for implementing custom subsystems.
	// This may add to the dirty list if some cells are changed inside _update_cells.
	_update_cells_callback(p_force_cleanup);

	// Update all subsystems.
	_rendering_update(p_force_cleanup);
#ifndef PHYSICS_2D_DISABLED
	_physics_update(p_force_cleanup);
#endif // PHYSICS_2D_DISABLED
#ifndef NAVIGATION_2D_DISABLED
	_navigation_update(p_force_cleanup);
#endif // NAVIGATION_2D_DISABLED
	_scenes_update(p_force_cleanup);
#ifdef DEBUG_ENABLED
	_debug_update(p_force_cleanup);
#endif // DEBUG_ENABLED

	_clear_runtime_update_tile_data();

	// Clear the "what is dirty" flags.
	for (int i = 0; i < DIRTY_FLAGS_MAX; i++) {
		dirty_flags[i] = false;
	}

	// List the cells to delete definitely.
	Vector<Vector2i> to_delete;
	for (SelfList<CellData>* cell_data_list_element = dirty_cell_list.first();
		 cell_data_list_element; cell_data_list_element = cell_data_list_element->next()) {
		CellData& cell_data = *cell_data_list_element->self();
		// Select the cell from tile_map if it is invalid.
		if (cell_data.cell._i16[0] == TileSet::INVALID_SOURCE) {
			to_delete.push_back(cell_data.coords);
		}
	}

	// Remove cells that are empty after the cleanup.
	for (const Vector2i& coords : to_delete) {
		tile_map_layer_data.erase(coords);
	}

	// Clear the dirty cells list.
	dirty_cell_list.clear();

	pending_update = false;
}

void TileMapLayer::_physics_interpolated_changed()
{
	bool interpolated = is_physics_interpolated();
	bool needs_reset = interpolated && is_visible_in_tree();

	for (const KeyValue<Vector2i, Ref<RenderingQuadrant>>& kv : rendering_quadrant_map) {
		for (const RID& ci : kv.value->canvas_items) {
			if (ci.is_valid()) {
				Renderer::canvas_item_set_interpolated(ci, interpolated);
				if (needs_reset) {
					Renderer::canvas_item_reset_physics_interpolation(ci);
				}
			}
		}
	}

	for (const KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
		for (const LocalVector<RID>& polygons : E.value.occluders) {
			for (const RID& occluder_id : polygons) {
				if (occluder_id.is_valid()) {
					Renderer::canvas_light_occluder_set_interpolated(occluder_id, interpolated);
					if (needs_reset) {
						Renderer::canvas_light_occluder_reset_physics_interpolation(occluder_id);
					}
				}
			}
		}
	}
}

#ifdef TOOLS_ENABLED
bool TileMapLayer::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	return tile_set.is_valid() &&
		   get_cell_source_id(local_to_map(p_point)) != TileSet::INVALID_SOURCE;
}
#endif

Rect2 TileMapLayer::get_rect(bool& r_changed) const
{
	if (tile_set.is_null()) {
		r_changed = rect_cache != Rect2();
		return Rect2();
	}

	// Compute the displayed area of the tilemap.
	r_changed = false;
#ifdef DEBUG_ENABLED

	if (rect_cache_dirty) {
		Rect2 r_total;
		bool first = true;
		for (const KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
			Rect2 r;
			r.position = tile_set->map_to_local(E.key);
			r.size = Size2();
			if (first) {
				r_total = r;
				first = false;
			}
			else {
				r_total = r_total.merge(r);
			}
		}

		r_changed = rect_cache != r_total;

		rect_cache = r_total;
		rect_cache_dirty = false;
	}
#endif
	return rect_cache;
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMapLayer::terrain_fill_constraints(
	const Vector<Vector2i>& p_to_replace, int p_terrain_set,
	const RBSet<TerrainConstraint>& p_constraints) const
{
	return HashMap<Vector2i, TileSet::TerrainsPattern>();
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMapLayer::terrain_fill_connect(
	const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
	bool p_ignore_empty_terrains) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), (HashMap<Vector2i, TileSet::TerrainsPattern>()));
	ERR_FAIL_INDEX_V(p_terrain_set, tile_set->get_terrain_sets_count(),
		(HashMap<Vector2i, TileSet::TerrainsPattern>()));

	// Build list and set of tiles that can be modified (painted and their surroundings).
	Vector<Vector2i> can_modify_list;
	RBSet<Vector2i> can_modify_set;
	RBSet<Vector2i> painted_set;
	for (int i = p_coords_array.size() - 1; i >= 0; i--) {
		const Vector2i& coords = p_coords_array[i];
		can_modify_list.push_back(coords);
		can_modify_set.insert(coords);
		painted_set.insert(coords);
	}
	for (Vector2i coords : p_coords_array) {
		// Find the adequate neighbor.
		for (int j = 0; j < TileSet::CELL_NEIGHBOR_MAX; j++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(j);
			if (tile_set->is_existing_neighbor(bit)) {
				Vector2i neighbor = tile_set->get_neighbor_cell(coords, bit);
				if (!can_modify_set.has(neighbor)) {
					can_modify_list.push_back(neighbor);
					can_modify_set.insert(neighbor);
				}
			}
		}
	}

	// Build a set, out of the possibly modified tiles, of the one with a center bit that is set (or
	// will be) to the painted terrain.
	RBSet<Vector2i> cells_with_terrain_center_bit;
	for (Vector2i coords : can_modify_set) {
		bool connect = false;
		if (painted_set.has(coords)) {
			connect = true;
		}
		else {
			// Get the center bit of the cell.
			TileData* tile_data = nullptr;
			TileMapCell cell = get_cell(coords);
			if (cell._i16[0] != TileSet::INVALID_SOURCE) {
				Ref<TileSetSource> source = tile_set->get_source(cell._i16[0]);
				Ref<TileSetAtlasSource> atlas_source = source;
				if (atlas_source.is_valid()) {
					tile_data =
						atlas_source->get_tile_data(cell.get_atlas_coords(), cell._i16[3]);
				}
			}

			if (tile_data && tile_data->get_terrain_set() == p_terrain_set &&
				tile_data->get_terrain() == p_terrain) {
				connect = true;
			}
		}
		if (connect) {
			cells_with_terrain_center_bit.insert(coords);
		}
	}

	RBSet<TerrainConstraint> constraints;

	// Add new constraints from the path drawn.
	for (Vector2i coords : p_coords_array) {
		// Constraints on the center bit.
		TerrainConstraint c = TerrainConstraint(tile_set, coords, p_terrain);
		c.set_priority(10);
		constraints.insert(c);

		// Constraints on the connecting bits.
		for (int j = 0; j < TileSet::CELL_NEIGHBOR_MAX; j++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(j);
			if (tile_set->is_valid_terrain_peering_bit(p_terrain_set, bit)) {
				c = TerrainConstraint(tile_set, coords, bit, p_terrain);
				c.set_priority(10);
				if ((int(bit) % 2) == 0) {
					// Side peering bits: add the constraint if the center is of the same terrain.
					Vector2i neighbor = tile_set->get_neighbor_cell(coords, bit);
					if (cells_with_terrain_center_bit.has(neighbor)) {
						constraints.insert(c);
					}
				}
				else {
					// Corner peering bits: add the constraint if all tiles on the constraint has
					// the same center bit.
					HashMap<Vector2i, TileSet::CellNeighbor> overlapping_terrain_bits =
						c.get_overlapping_coords_and_peering_bits();
					bool valid = true;
					for (KeyValue<Vector2i, TileSet::CellNeighbor> kv : overlapping_terrain_bits) {
						if (!cells_with_terrain_center_bit.has(kv.key)) {
							valid = false;
							break;
						}
					}
					if (valid) {
						constraints.insert(c);
					}
				}
			}
		}
	}

	// Fills in the constraint list from existing tiles.
	for (TerrainConstraint c : _get_terrain_constraints_from_painted_cells_list(
			 painted_set, p_terrain_set, p_ignore_empty_terrains)) {
		constraints.insert(c);
	}

	// Fill the terrains.
	return terrain_fill_constraints(can_modify_list, p_terrain_set, constraints);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMapLayer::terrain_fill_path(
	const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
	bool p_ignore_empty_terrains) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), (HashMap<Vector2i, TileSet::TerrainsPattern>()));
	ERR_FAIL_INDEX_V(p_terrain_set, tile_set->get_terrain_sets_count(),
		(HashMap<Vector2i, TileSet::TerrainsPattern>()));
	HashMap<Vector2i, TileSet::TerrainsPattern> output;

	// Make sure the path is correct and build the peering bit list while doing it.
	Vector<TileSet::CellNeighbor> neighbor_list;
	for (int i = 0; i < p_coords_array.size() - 1; i++) {
		// Find the adequate neighbor.
		TileSet::CellNeighbor found_bit = TileSet::CELL_NEIGHBOR_MAX;
		for (int j = 0; j < TileSet::CELL_NEIGHBOR_MAX; j++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(j);
			if (tile_set->is_existing_neighbor(bit)) {
				if (tile_set->get_neighbor_cell(p_coords_array[i], bit) == p_coords_array[i + 1]) {
					found_bit = bit;
					break;
				}
			}
		}
		ERR_FAIL_COND_V_MSG(found_bit == TileSet::CELL_NEIGHBOR_MAX, output,
			vformat("Invalid terrain path, %s is not a neighboring tile of %s",
				p_coords_array[i + 1], p_coords_array[i]));
		neighbor_list.push_back(found_bit);
	}

	// Build list and set of tiles that can be modified (painted and their surroundings).
	Vector<Vector2i> can_modify_list;
	RBSet<Vector2i> can_modify_set;
	RBSet<Vector2i> painted_set;
	for (int i = p_coords_array.size() - 1; i >= 0; i--) {
		const Vector2i& coords = p_coords_array[i];
		can_modify_list.push_back(coords);
		can_modify_set.insert(coords);
		painted_set.insert(coords);
	}
	for (Vector2i coords : p_coords_array) {
		// Find the adequate neighbor.
		for (int j = 0; j < TileSet::CELL_NEIGHBOR_MAX; j++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(j);
			if (tile_set->is_valid_terrain_peering_bit(p_terrain_set, bit)) {
				Vector2i neighbor = tile_set->get_neighbor_cell(coords, bit);
				if (!can_modify_set.has(neighbor)) {
					can_modify_list.push_back(neighbor);
					can_modify_set.insert(neighbor);
				}
			}
		}
	}

	RBSet<TerrainConstraint> constraints;

	// Add new constraints from the path drawn.
	for (Vector2i coords : p_coords_array) {
		// Constraints on the center bit.
		TerrainConstraint c = TerrainConstraint(tile_set, coords, p_terrain);
		c.set_priority(10);
		constraints.insert(c);
	}
	for (int i = 0; i < p_coords_array.size() - 1; i++) {
		// Constraints on the peering bits.
		TerrainConstraint c =
			TerrainConstraint(tile_set, p_coords_array[i], neighbor_list[i], p_terrain);
		c.set_priority(10);
		constraints.insert(c);
	}

	// Fills in the constraint list from existing tiles.
	for (TerrainConstraint c : _get_terrain_constraints_from_painted_cells_list(
			 painted_set, p_terrain_set, p_ignore_empty_terrains)) {
		constraints.insert(c);
	}

	// Fill the terrains.
	return terrain_fill_constraints(can_modify_list, p_terrain_set, constraints);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMapLayer::terrain_fill_pattern(
	const Vector<Vector2i>& p_coords_array, int p_terrain_set,
	TileSet::TerrainsPattern p_terrains_pattern, bool p_ignore_empty_terrains) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), (HashMap<Vector2i, TileSet::TerrainsPattern>()));
	ERR_FAIL_INDEX_V(p_terrain_set, tile_set->get_terrain_sets_count(),
		(HashMap<Vector2i, TileSet::TerrainsPattern>()));

	// Build list and set of tiles that can be modified (painted and their surroundings).
	Vector<Vector2i> can_modify_list;
	RBSet<Vector2i> can_modify_set;
	RBSet<Vector2i> painted_set;
	for (int i = p_coords_array.size() - 1; i >= 0; i--) {
		const Vector2i& coords = p_coords_array[i];
		can_modify_list.push_back(coords);
		can_modify_set.insert(coords);
		painted_set.insert(coords);
	}
	for (Vector2i coords : p_coords_array) {
		// Find the adequate neighbor.
		for (int j = 0; j < TileSet::CELL_NEIGHBOR_MAX; j++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(j);
			if (tile_set->is_existing_neighbor(bit)) {
				Vector2i neighbor = tile_set->get_neighbor_cell(coords, bit);
				if (!can_modify_set.has(neighbor)) {
					can_modify_list.push_back(neighbor);
					can_modify_set.insert(neighbor);
				}
			}
		}
	}

	// Add constraint by the new ones.
	RBSet<TerrainConstraint> constraints;

	// Add new constraints from the path drawn.
	for (Vector2i coords : p_coords_array) {
		// Constraints on the center bit.
		RBSet<TerrainConstraint> added_constraints =
			_get_terrain_constraints_from_added_pattern(coords, p_terrain_set, p_terrains_pattern);
		for (TerrainConstraint c : added_constraints) {
			c.set_priority(10);
			constraints.insert(c);
		}
	}

	// Fills in the constraint list from modified tiles border.
	for (TerrainConstraint c : _get_terrain_constraints_from_painted_cells_list(
			 painted_set, p_terrain_set, p_ignore_empty_terrains)) {
		constraints.insert(c);
	}

	// Fill the terrains.
	return terrain_fill_constraints(can_modify_list, p_terrain_set, constraints);
}

TileMapCell TileMapLayer::get_cell(const Vector2i& p_coords) const
{
	if (!tile_map_layer_data.has(p_coords)) {
		return TileMapCell();
	}
	else {
		return tile_map_layer_data.find(p_coords)->value.cell;
	}
}

void TileMapLayer::compute_transformed_tile_dest_rect(Rect2& r_dest_rect, bool& r_transpose,
	const Vector2& p_position, const Vector2& p_dest_rect_size, const TileData* p_tile_data,
	int p_alternative_tile)
{
	DEV_ASSERT(p_tile_data);
	// Conceptually the order of transformations is (starting from the tile centered at the origin):
	// - Per TileSet-tile transforms (transpose then flips).
	// - Translation so texture origin is at the origin.
	// - Per TileMapLayer-cell transforms (transpose then flips).
	// - Translation to target position.

	const bool tile_transpose = p_tile_data->get_transpose();
	const bool tile_flip_h = p_tile_data->get_flip_h();
	const bool tile_flip_v = p_tile_data->get_flip_v();

	const Vector2 texture_origin = p_tile_data->get_texture_origin();

	const bool cell_transpose = bool(p_alternative_tile & TileSetAtlasSource::TRANSFORM_TRANSPOSE);
	const bool cell_flip_h = bool(p_alternative_tile & TileSetAtlasSource::TRANSFORM_FLIP_H);
	const bool cell_flip_v = bool(p_alternative_tile & TileSetAtlasSource::TRANSFORM_FLIP_V);

	const bool final_transpose = tile_transpose != cell_transpose;
	const bool final_flip_h = cell_flip_h != (cell_transpose ? tile_flip_v : tile_flip_h);
	const bool final_flip_v = cell_flip_v != (cell_transpose ? tile_flip_h : tile_flip_v);

	// Rect draw commands swap the size based on the passed transpose, so the size is left
	// non-tranposed here. Position calculations need to use transposed size though.
	Rect2 dest_rect;
	dest_rect.size = p_dest_rect_size;
	dest_rect.size.x += FP_ADJUST;
	dest_rect.size.y += FP_ADJUST;
	Vector2 transposed_size =
		final_transpose ? Vector2(dest_rect.size.y, dest_rect.size.x) : dest_rect.size;
	if (final_flip_h) {
		dest_rect.size.x = -dest_rect.size.x;
	}
	if (final_flip_v) {
		dest_rect.size.y = -dest_rect.size.y;
	}

	dest_rect.position = -0.5f * transposed_size;
	dest_rect.position -=
		cell_transpose ? Vector2(texture_origin.y, texture_origin.x) : texture_origin;
	if (cell_flip_h) {
		dest_rect.position.x = -(dest_rect.position.x + transposed_size.x);
	}
	if (cell_flip_v) {
		dest_rect.position.y = -(dest_rect.position.y + transposed_size.y);
	}
	dest_rect.position += p_position;

	r_dest_rect = dest_rect;
	r_transpose = final_transpose;
}

void TileMapLayer::set_cell(const Vector2i& p_coords, int p_source_id,
	const Vector2i& p_atlas_coords, int p_alternative_tile)
{
	// Set the current cell tile (using integer position).
	Vector2i pk(p_coords);
	HashMap<Vector2i, CellData>::Iterator E = tile_map_layer_data.find(pk);

	int source_id = p_source_id;
	Vector2i atlas_coords = p_atlas_coords;
	int alternative_tile = p_alternative_tile;

	if ((source_id == TileSet::INVALID_SOURCE ||
			atlas_coords == TileSetSource::INVALID_ATLAS_COORDS ||
			alternative_tile == TileSetSource::INVALID_TILE_ALTERNATIVE) &&
		(source_id != TileSet::INVALID_SOURCE ||
			atlas_coords != TileSetSource::INVALID_ATLAS_COORDS ||
			alternative_tile != TileSetSource::INVALID_TILE_ALTERNATIVE)) {
		source_id = TileSet::INVALID_SOURCE;
		atlas_coords = TileSetSource::INVALID_ATLAS_COORDS;
		alternative_tile = TileSetSource::INVALID_TILE_ALTERNATIVE;
	}

	if (!E) {
		if (source_id == TileSet::INVALID_SOURCE) {
			return; // Nothing to do, the tile is already empty.
		}

		// Insert a new cell in the tile map.
		CellData new_cell_data;
		new_cell_data.coords = pk;
		E = tile_map_layer_data.insert(pk, new_cell_data);
	}
	else {
		if (E->value.cell._i16[0] == source_id &&
			E->value.cell.get_atlas_coords() == atlas_coords &&
			E->value.cell._i16[3] == alternative_tile) {
			return; // Nothing changed.
		}
	}

	TileMapCell& c = E->value.cell;
	c._i16[0] = source_id;
	c.set_atlas_coords(atlas_coords);
	c._i16[3] = alternative_tile;

	// Make the given cell dirty.
	if (!E->value.dirty_list_element.in_list()) {
		dirty_cell_list.add(&(E->value.dirty_list_element));
	}
	_queue_internal_update();

	used_rect_cache_dirty = true;
}

void TileMapLayer::erase_cell(const Vector2i& p_coords)
{
	set_cell(p_coords, TileSet::INVALID_SOURCE, TileSetSource::INVALID_ATLAS_COORDS,
		TileSetSource::INVALID_TILE_ALTERNATIVE);
}

void TileMapLayer::clear()
{
	// Remove all tiles.
	for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
		erase_cell(kv.key);
	}
	used_rect_cache_dirty = true;
}

int TileMapLayer::get_cell_source_id(const Vector2i& p_coords) const
{
	// Get a cell source id from position.
	HashMap<Vector2i, CellData>::ConstIterator E = tile_map_layer_data.find(p_coords);

	if (!E) {
		return TileSet::INVALID_SOURCE;
	}

	return E->value.cell._i16[0];
}

Vector2i TileMapLayer::get_cell_atlas_coords(const Vector2i& p_coords) const
{
	// Get a cell source id from position.
	HashMap<Vector2i, CellData>::ConstIterator E = tile_map_layer_data.find(p_coords);

	if (!E) {
		return TileSetSource::INVALID_ATLAS_COORDS;
	}

	return E->value.cell.get_atlas_coords();
}

int TileMapLayer::get_cell_alternative_tile(const Vector2i& p_coords) const
{
	// Get a cell source id from position.
	HashMap<Vector2i, CellData>::ConstIterator E = tile_map_layer_data.find(p_coords);

	if (!E) {
		return TileSetSource::INVALID_TILE_ALTERNATIVE;
	}

	return E->value.cell._i16[3];
}

TileData* TileMapLayer::get_cell_tile_data(const Vector2i& p_coords) const
{
	int source_id = get_cell_source_id(p_coords);
	if (source_id == TileSet::INVALID_SOURCE) {
		return nullptr;
	}

	Ref<TileSetAtlasSource> source = tile_set->get_source(source_id);
	if (source.is_valid()) {
		return source->get_tile_data(
			get_cell_atlas_coords(p_coords), get_cell_alternative_tile(p_coords));
	}

	return nullptr;
}

Rect2i TileMapLayer::get_used_rect() const
{
	// Return the rect of the currently used area.
	if (used_rect_cache_dirty) {
		used_rect_cache = Rect2i();

		bool first = true;
		for (const KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
			const TileMapCell& c = E.value.cell;
			if (c._i16[0] == TileSet::INVALID_SOURCE) {
				continue;
			}
			if (first) {
				used_rect_cache = Rect2i(E.key, Size2i());
				first = false;
			}
			else {
				used_rect_cache.expand_to(E.key);
			}
		}
		if (!first) {
			// Only if we have at least one cell.
			// The cache expands to top-left coordinate, so we add one full tile.
			used_rect_cache.size += Vector2i(1, 1);
		}
		used_rect_cache_dirty = false;
	}

	return used_rect_cache;
}

bool TileMapLayer::is_cell_flipped_h(const Vector2i& p_coords) const
{
	return get_cell_alternative_tile(p_coords) & TileSetAtlasSource::TRANSFORM_FLIP_H;
}

bool TileMapLayer::is_cell_flipped_v(const Vector2i& p_coords) const
{
	return get_cell_alternative_tile(p_coords) & TileSetAtlasSource::TRANSFORM_FLIP_V;
}

bool TileMapLayer::is_cell_transposed(const Vector2i& p_coords) const
{
	return get_cell_alternative_tile(p_coords) & TileSetAtlasSource::TRANSFORM_TRANSPOSE;
}

#ifndef PHYSICS_2D_DISABLED
bool TileMapLayer::has_body_rid(RID p_physics_body) const
{
	return bodies_coords.has(p_physics_body);
}

Vector2i TileMapLayer::get_coords_for_body_rid(RID p_physics_body) const
{
	const Vector2i* found = bodies_coords.getptr(p_physics_body);
	ERR_FAIL_NULL_V(found, Vector2i());
	return *found;
}
#endif // PHYSICS_2D_DISABLED

void TileMapLayer::update_internals() { _internal_update(false); }

Vector2i TileMapLayer::map_pattern(const Vector2i& p_position_in_tilemap,
	const Vector2i& p_coords_in_pattern, Ref<TileMapPattern> p_pattern)
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->map_pattern(p_position_in_tilemap, p_coords_in_pattern, p_pattern);
}

Vector2i TileMapLayer::get_neighbor_cell(
	const Vector2i& p_coords, TileSet::CellNeighbor p_cell_neighbor) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->get_neighbor_cell(p_coords, p_cell_neighbor);
}

Vector2 TileMapLayer::map_to_local(const Vector2i& p_pos) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2());
	return tile_set->map_to_local(p_pos);
}

Vector2i TileMapLayer::local_to_map(const Vector2& p_pos) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->local_to_map(p_pos);
}

bool TileMapLayer::is_enabled() const { return enabled; }

Ref<TileSet> TileMapLayer::get_tile_set() const { return tile_set; }

void TileMapLayer::set_highlight_mode(HighlightMode p_highlight_mode)
{
	if (p_highlight_mode == highlight_mode) {
		return;
	}
	highlight_mode = p_highlight_mode;
	dirty_flags[DIRTY_FLAGS_LAYER_HIGHLIGHT_MODE] = true;
	_queue_internal_update();
}

TileMapLayer::HighlightMode TileMapLayer::get_highlight_mode() const { return highlight_mode; }

void TileMapLayer::set_tile_map_data_from_array(const Vector<uint8_t>& p_data)
{
	if (p_data.is_empty()) {
		clear();
		return;
	}

	const int cell_data_struct_size = 12;

	int size = p_data.size();
	const uint8_t* ptr = p_data.ptr();

	// Index in the array.
	int index = 0;

	// First extract the data version.
	ERR_FAIL_COND_MSG(size < 2, "Corrupted tile map data: not enough bytes.");
	uint16_t format = decode_uint16(&ptr[index]);
	index += 2;
	ERR_FAIL_COND_MSG(format >= TileMapLayerDataFormat::TILE_MAP_LAYER_DATA_FORMAT_MAX,
		vformat("Unsupported tile map data format: %s. Expected format ID lower or equal to: %s",
			format, TileMapLayerDataFormat::TILE_MAP_LAYER_DATA_FORMAT_MAX - 1));

	// Clear the TileMap.
	clear();

	while (index < size) {
		ERR_FAIL_COND_MSG(index + cell_data_struct_size > size,
			vformat("Corrupted tile map data: tiles might be missing."));

		// Get a pointer at the start of the cell data.
		const uint8_t* cell_data_ptr = &ptr[index];

		// Extracts position in TileMap.
		int16_t x = decode_uint16(&cell_data_ptr[0]);
		int16_t y = decode_uint16(&cell_data_ptr[2]);

		// Extracts the tile identifiers.
		uint16_t source_id = decode_uint16(&cell_data_ptr[4]);
		uint16_t atlas_coords_x = decode_uint16(&cell_data_ptr[6]);
		uint16_t atlas_coords_y = decode_uint16(&cell_data_ptr[8]);
		uint16_t alternative_tile = decode_uint16(&cell_data_ptr[10]);

		set_cell(
			Vector2i(x, y), source_id, Vector2i(atlas_coords_x, atlas_coords_y), alternative_tile);
		index += cell_data_struct_size;
	}
}

Vector<uint8_t> TileMapLayer::get_tile_map_data_as_array() const
{
	const int cell_data_struct_size = 12;

	Vector<uint8_t> tile_map_data_array;
	if (tile_map_layer_data.is_empty()) {
		return tile_map_data_array;
	}

	tile_map_data_array.resize(2 + tile_map_layer_data.size() * cell_data_struct_size);
	uint8_t* ptr = tile_map_data_array.ptrw();

	// Index in the array.
	int index = 0;

	// Save the version.
	encode_uint16(TileMapLayerDataFormat::TILE_MAP_LAYER_DATA_FORMAT_MAX - 1, &ptr[index]);
	index += 2;

	// Save in highest format.
	for (const KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
		// Get a pointer at the start of the cell data.
		uint8_t* cell_data_ptr = (uint8_t*)&ptr[index];

		// Store position in TileMap.
		encode_uint16((int16_t)(E.key.x), &cell_data_ptr[0]);
		encode_uint16((int16_t)(E.key.y), &cell_data_ptr[2]);

		// Store the tile identifiers.
		encode_uint16(E.value.cell._i16[0], &cell_data_ptr[4]);
		encode_uint16(E.value.cell._i16[1], &cell_data_ptr[6]);
		encode_uint16(E.value.cell._i16[2], &cell_data_ptr[8]);
		encode_uint16(E.value.cell._i16[3], &cell_data_ptr[10]);

		index += cell_data_struct_size;
	}

	return tile_map_data_array;
}

int TileMapLayer::get_y_sort_origin() const { return y_sort_origin; }

bool TileMapLayer::is_x_draw_order_reversed() const { return x_draw_order_reversed; }

int TileMapLayer::get_rendering_quadrant_size() const { return rendering_quadrant_size; }

bool TileMapLayer::is_collision_enabled() const { return collision_enabled; }

bool TileMapLayer::is_using_kinematic_bodies() const { return use_kinematic_bodies; }

TileMapLayer::DebugVisibilityMode TileMapLayer::get_collision_visibility_mode() const
{
	return collision_visibility_mode;
}

int TileMapLayer::get_physics_quadrant_size() const { return physics_quadrant_size; }

bool TileMapLayer::is_occlusion_enabled() const { return occlusion_enabled; }

#ifndef NAVIGATION_2D_DISABLED

bool TileMapLayer::is_navigation_enabled() const { return navigation_enabled; }

RID TileMapLayer::get_navigation_map() const
{
	if (navigation_map_override.is_valid()) {
		return navigation_map_override;
	}
	else if (is_inside_tree()) {
		return get_world_2d()->get_navigation_map();
	}
	return RID();
}

TileMapLayer::DebugVisibilityMode TileMapLayer::get_navigation_visibility_mode() const
{
	return navigation_visibility_mode;
}

#endif // NAVIGATION_2D_DISABLED

TileMapLayer::TileMapLayer() { set_notify_transform(true); }

TileMapLayer::~TileMapLayer()
{
	clear();
	_internal_update(true);
}

HashMap<Vector2i, TileSet::CellNeighbor>
TerrainConstraint::get_overlapping_coords_and_peering_bits() const
{
	ERR_FAIL_COND_V(is_center_bit(), (HashMap<Vector2i, TileSet::CellNeighbor>()));
	ERR_FAIL_COND_V(tile_set.is_null(), (HashMap<Vector2i, TileSet::CellNeighbor>()));
	HashMap<Vector2i, TileSet::CellNeighbor> output;

	TileSet::TileShape shape = tile_set->get_tile_shape();
	if (shape == TileSet::TILE_SHAPE_SQUARE) {
		switch (bit) {
		case 1:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_RIGHT_SIDE;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_LEFT_SIDE;
			break;
		case 2:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER;
			output[tile_set->get_neighbor_cell(
				base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER)] =
				TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER;
			break;
		case 3:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_SIDE;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_SIDE;
			break;
		default:
			ERR_FAIL_V(output);
		}
	}
	else if (shape == TileSet::TILE_SHAPE_ISOMETRIC) {
		switch (bit) {
		case 1:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE;
			break;
		case 2:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_CORNER;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_LEFT_CORNER;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_CORNER)] = TileSet::CELL_NEIGHBOR_TOP_CORNER;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE)] = TileSet::CELL_NEIGHBOR_RIGHT_CORNER;
			break;
		case 3:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE;
			break;
		default:
			ERR_FAIL_V(output);
		}
	}
	else {
		// Half offset shapes.
		TileSet::TileOffsetAxis offset_axis = tile_set->get_tile_offset_axis();
		if (offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
			switch (bit) {
			case 1:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_RIGHT_SIDE;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_LEFT_SIDE;
				break;
			case 2:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_CORNER;
				break;
			case 3:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE;
				break;
			case 4:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_CORNER;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER;
				break;
			case 5:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE;
				break;
			default:
				ERR_FAIL_V(output);
			}
		}
		else {
			switch (bit) {
			case 1:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_RIGHT_CORNER;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE)] =
					TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER;
				break;
			case 2:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE;
				break;
			case 3:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_LEFT_CORNER;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER;
				break;
			case 4:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_SIDE;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_SIDE;
				break;
			case 5:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE;
				break;
			default:
				ERR_FAIL_V(output);
			}
		}
	}
	return output;
}

TerrainConstraint::TerrainConstraint(
	Ref<TileSet> p_tile_set, const Vector2i& p_position, int p_terrain)
{
	ERR_FAIL_COND(p_tile_set.is_null());
	tile_set = p_tile_set;
	bit = 0;
	base_cell_coords = p_position;
	terrain = p_terrain;
}

TerrainConstraint::TerrainConstraint(Ref<TileSet> p_tile_set, const Vector2i& p_position,
	const TileSet::CellNeighbor& p_bit, int p_terrain)
{
	// The way we build the constraint make it easy to detect conflicting constraints.
	ERR_FAIL_COND(p_tile_set.is_null());
	tile_set = p_tile_set;

	TileSet::TileShape shape = tile_set->get_tile_shape();
	if (shape == TileSet::TILE_SHAPE_SQUARE) {
		switch (p_bit) {
		case TileSet::CELL_NEIGHBOR_RIGHT_SIDE:
			bit = 1;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
			bit = 2;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_SIDE:
			bit = 3;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_LEFT_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_LEFT_SIDE:
			bit = 1;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_LEFT_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_SIDE:
			bit = 3;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_SIDE);
			break;
		default:
			ERR_FAIL();
			break;
		}
	}
	else if (shape == TileSet::TILE_SHAPE_ISOMETRIC) {
		switch (p_bit) {
		case TileSet::CELL_NEIGHBOR_RIGHT_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
			bit = 1;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_CORNER:
			bit = 2;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
			bit = 3;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_LEFT_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
			bit = 1;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_CORNER);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
			bit = 3;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE);
			break;
		default:
			ERR_FAIL();
			break;
		}
	}
	else {
		// Half-offset shapes.
		TileSet::TileOffsetAxis offset_axis = tile_set->get_tile_offset_axis();
		if (offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
			switch (p_bit) {
			case TileSet::CELL_NEIGHBOR_RIGHT_SIDE:
				bit = 1;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
				bit = 2;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
				bit = 3;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_CORNER:
				bit = 4;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
				bit = 5;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
				bit = 2;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_LEFT_SIDE:
				bit = 1;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
				bit = 4;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
				bit = 3;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_CORNER:
				bit = 2;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
				bit = 5;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
				bit = 4;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE);
				break;
			default:
				ERR_FAIL();
				break;
			}
		}
		else {
			switch (p_bit) {
			case TileSet::CELL_NEIGHBOR_RIGHT_CORNER:
				bit = 1;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
				bit = 2;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
				bit = 3;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_SIDE:
				bit = 4;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
				bit = 1;
				base_cell_coords = tile_set->get_neighbor_cell(
					p_position, TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
				bit = 5;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_LEFT_CORNER:
				bit = 3;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
				bit = 2;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
				bit = 1;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_SIDE:
				bit = 4;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
				bit = 3;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
				bit = 5;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE);
				break;
			default:
				ERR_FAIL();
				break;
			}
		}
	}
	terrain = p_terrain;
}

void TileMapLayer::_build_runtime_update_tile_data_for_cell(CellData&, bool, bool) {}

void TileMapLayer::_scenes_update_cell(CellData&) {}

void TileMapLayer::_queue_internal_update() {}

void TileMapLayer::notify_runtime_tile_data_update() {}

void TileMapLayer::_navigation_update_cell(CellData&) {}

void TileMapLayer::draw_tile(
	RID, Vector2 const&, Ref<TileSet>, int, Vector2i const&, int, int, TileData const*, float)
{
}

void TileMapLayer::_update_cells_callback(bool) {}

void TileMapLayer::set_use_kinematic_bodies(bool) {}

void TileMapLayer::set_rendering_quadrant_size(int) {}

void TileMapLayer::set_pattern(Vector2i const&, Ref<TileMapPattern>) {}

void TileMapLayer::set_navigation_visibility_mode(TileMapLayer::DebugVisibilityMode) {}

void TileMapLayer::set_navigation_map(RID) {}

void TileMapLayer::set_navigation_enabled(bool) {}

void TileMapLayer::set_enabled(bool) {}

void TileMapLayer::set_collision_visibility_mode(TileMapLayer::DebugVisibilityMode) {}

void TileMapLayer::_scenes_draw_cell_debug(RID const&, Vector2 const&, CellData const&) {}

void TileMapLayer::_rendering_update(bool) {}

void TileMapLayer::_rendering_draw_cell_debug(RID const&, Vector2 const&, CellData const&) {}

void TileMapLayer::_physics_update(bool) {}

void TileMapLayer::_navigation_draw_cell_debug(RID const&, Vector2 const&, CellData const&) {}

void TileMapLayer::fix_invalid_tiles() {}

void TileMapLayer::_update_self_texture_repeat(RSE::CanvasItemTextureRepeat p_texture_repeat) {}

void TileMapLayer::_update_self_texture_filter(RSE::CanvasItemTextureFilter p_texture_filter) {}

void TileMapLayer::set_z_index(int p_z_index) {}

void TileMapLayer::set_y_sort_enabled(bool p_y_sort_enabled) {}

void TileMapLayer::set_self_modulate(const Color& p_self_modulate) {}

void TileMapLayer::set_light_mask(int p_light_mask) {}

// --- tile_map.compat.inc ---
#ifndef DISABLE_DEPRECATED

Rect2i TileMap::_get_used_rect_bind_compat_78328() { return get_used_rect(); }

void TileMap::_set_quadrant_size_bind_compat_81070(int p_quadrant_size)
{
	set_rendering_quadrant_size(p_quadrant_size);
}

int TileMap::_get_quadrant_size_bind_compat_81070() const { return get_rendering_quadrant_size(); }

TileMap::VisibilityMode TileMap::_get_collision_visibility_mode_bind_compat_87115()
{
	return get_collision_visibility_mode();
}

#ifndef NAVIGATION_2D_DISABLED
TileMap::VisibilityMode TileMap::_get_navigation_visibility_mode_bind_compat_87115()
{
	return get_navigation_visibility_mode();
}
#endif // NAVIGATION_2D_DISABLED

void TileMap::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.h"
#endif // NAVIGATION_2D_DISABLED

#define TILEMAP_CALL_FOR_LAYER(layer, function, ...)                                               \
	if (layer < 0) {                                                                               \
		layer = layers.size() + layer;                                                             \
	};                                                                                             \
	ERR_FAIL_INDEX(layer, (int)layers.size());                                                     \
	layers[layer]->function(__VA_ARGS__);

#define TILEMAP_CALL_FOR_LAYER_V(layer, err_value, function, ...)                                  \
	if (layer < 0) {                                                                               \
		layer = layers.size() + layer;                                                             \
	};                                                                                             \
	ERR_FAIL_INDEX_V(layer, (int)layers.size(), err_value);                                        \
	return layers[layer]->function(__VA_ARGS__);

#ifndef NAVIGATION_2D_DISABLED
RID TileMap::_navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

Vector<int> TileMap::_get_tile_map_data_using_compatibility_format(int p_layer) const
{
	ERR_FAIL_INDEX_V(p_layer, (int)layers.size(), Vector<int>());

	// Export tile data to raw format.
	const HashMap<Vector2i, CellData> tile_map_layer_data(
		layers[p_layer]->get_tile_map_layer_data());
	Vector<int> tile_data;
	tile_data.resize(tile_map_layer_data.size() * 3);
	int* w = tile_data.ptrw();

	// Save in highest format.

	int idx = 0;
	for (const KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
		uint8_t* ptr = (uint8_t*)&w[idx];
		encode_uint16((int16_t)(E.key.x), &ptr[0]);
		encode_uint16((int16_t)(E.key.y), &ptr[2]);
		encode_uint16(E.value.cell._i16[0], &ptr[4]);
		encode_uint16(E.value.cell._i16[1], &ptr[6]);
		encode_uint16(E.value.cell._i16[2], &ptr[8]);
		encode_uint16(E.value.cell._i16[3], &ptr[10]);
		idx += 3;
	}

	return tile_data;
}

void TileMap::_set_layer_tile_data(int p_layer, const PackedInt32Array& p_data)
{
	_set_tile_map_data_using_compatibility_format(p_layer, format, p_data);
}

void TileMap::_notification(int p_what)
{
	switch (p_what) {
	case TileMap::NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		// This is only executed when collision_animatable is enabled.

		bool in_editor = false;
#ifdef TOOLS_ENABLED
		in_editor = Engine::is_editor_hint();
#endif // TOOLS_ENABLED
		if (is_inside_tree() && collision_animatable && !in_editor) {
			// Update transform on the physics tick when in animatable mode.
			last_valid_transform = new_transform;
			set_notify_local_transform(false);
			set_global_transform(new_transform);
			set_notify_local_transform(true);
		}
	} break;

	case TileMap::NOTIFICATION_LOCAL_TRANSFORM_CHANGED: {
		// This is only executed when collision_animatable is enabled.

		bool in_editor = false;
#ifdef TOOLS_ENABLED
		in_editor = Engine::is_editor_hint();
#endif // TOOLS_ENABLED

		if (is_inside_tree() && collision_animatable && !in_editor) {
			// Store last valid transform.
			new_transform = get_global_transform();

			// ... but then revert changes.
			set_notify_local_transform(false);
			set_global_transform(last_valid_transform);
			set_notify_local_transform(true);
		}
	} break;
	}
}

#ifndef DISABLE_DEPRECATED
// Deprecated methods.
void TileMap::force_update(int p_layer)
{
	notify_runtime_tile_data_update(p_layer);
	update_internals();
}
#endif // DISABLE_DEPRECATED

void TileMap::set_rendering_quadrant_size(int p_size)
{
	ERR_FAIL_COND_MSG(p_size < 1, "TileMapQuadrant size cannot be smaller than 1.");

	rendering_quadrant_size = p_size;
	for (TileMapLayer* layer : layers) {
		layer->set_rendering_quadrant_size(p_size);
	}
	_emit_changed();
}

int TileMap::get_rendering_quadrant_size() const { return rendering_quadrant_size; }

Ref<TileSet> TileMap::get_tileset() const { return tile_set; }

int TileMap::get_layers_count() const { return layers.size(); }

void TileMap::set_layer_name(int p_layer, String p_name)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_name, p_name);
}

String TileMap::get_layer_name(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, "", get_name);
}

void TileMap::set_layer_enabled(int p_layer, bool p_enabled)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_enabled, p_enabled);
}

bool TileMap::is_layer_enabled(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, false, is_enabled);
}

void TileMap::set_layer_modulate(int p_layer, Color p_modulate)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_modulate, p_modulate);
}

Color TileMap::get_layer_modulate(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, Color(), get_modulate);
}

bool TileMap::is_layer_y_sort_enabled(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, false, is_y_sort_enabled);
}

int TileMap::get_layer_y_sort_origin(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, 0, get_y_sort_origin);
}

void TileMap::set_layer_z_index(int p_layer, int p_z_index)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_z_index, p_z_index);
}

int TileMap::get_layer_z_index(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, 0, get_z_index);
}

#ifndef NAVIGATION_2D_DISABLED
void TileMap::set_layer_navigation_enabled(int p_layer, bool p_enabled)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_navigation_enabled, p_enabled);
}

bool TileMap::is_layer_navigation_enabled(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, false, is_navigation_enabled);
}

void TileMap::set_layer_navigation_map(int p_layer, RID p_map)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_navigation_map, p_map);
}

RID TileMap::get_layer_navigation_map(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, RID(), get_navigation_map);
}
#endif // NAVIGATION_2D_DISABLED

void TileMap::set_collision_animatable(bool p_collision_animatable)
{
	if (collision_animatable == p_collision_animatable) {
		return;
	}
	collision_animatable = p_collision_animatable;
	set_notify_local_transform(p_collision_animatable);
	set_physics_process_internal(p_collision_animatable);
	for (TileMapLayer* layer : layers) {
		layer->set_use_kinematic_bodies(layer);
	}
}

bool TileMap::is_collision_animatable() const { return collision_animatable; }

void TileMap::set_collision_visibility_mode(TileMap::VisibilityMode p_show_collision)
{
	if (collision_visibility_mode == p_show_collision) {
		return;
	}
	collision_visibility_mode = p_show_collision;
	for (TileMapLayer* layer : layers) {
		layer->set_collision_visibility_mode(TileMapLayer::DebugVisibilityMode(p_show_collision));
	}
	_emit_changed();
}

TileMap::VisibilityMode TileMap::get_collision_visibility_mode() const
{
	return collision_visibility_mode;
}

#ifndef NAVIGATION_2D_DISABLED
void TileMap::set_navigation_visibility_mode(TileMap::VisibilityMode p_show_navigation)
{
	if (navigation_visibility_mode == p_show_navigation) {
		return;
	}
	navigation_visibility_mode = p_show_navigation;
	for (TileMapLayer* layer : layers) {
		layer->set_navigation_visibility_mode(TileMapLayer::DebugVisibilityMode(p_show_navigation));
	}
	_emit_changed();
}

TileMap::VisibilityMode TileMap::get_navigation_visibility_mode() const
{
	return navigation_visibility_mode;
}
#endif // NAVIGATION_2D_DISABLED

void TileMap::set_cell(int p_layer, const Vector2i& p_coords, int p_source_id,
	const Vector2i p_atlas_coords, int p_alternative_tile)
{
	TILEMAP_CALL_FOR_LAYER(
		p_layer, set_cell, p_coords, p_source_id, p_atlas_coords, p_alternative_tile);
}

void TileMap::erase_cell(int p_layer, const Vector2i& p_coords)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_cell, p_coords, TileSet::INVALID_SOURCE,
		TileSetSource::INVALID_ATLAS_COORDS, TileSetSource::INVALID_TILE_ALTERNATIVE);
}

bool TileMap::is_cell_flipped_h(int p_layer, const Vector2i& p_coords, bool p_use_proxies) const
{
	return get_cell_alternative_tile(p_layer, p_coords, p_use_proxies) &
		   TileSetAtlasSource::TRANSFORM_FLIP_H;
}

bool TileMap::is_cell_flipped_v(int p_layer, const Vector2i& p_coords, bool p_use_proxies) const
{
	return get_cell_alternative_tile(p_layer, p_coords, p_use_proxies) &
		   TileSetAtlasSource::TRANSFORM_FLIP_V;
}

bool TileMap::is_cell_transposed(int p_layer, const Vector2i& p_coords, bool p_use_proxies) const
{
	return get_cell_alternative_tile(p_layer, p_coords, p_use_proxies) &
		   TileSetAtlasSource::TRANSFORM_TRANSPOSE;
}

Vector2i TileMap::map_pattern(const Vector2i& p_position_in_tilemap,
	const Vector2i& p_coords_in_pattern, Ref<TileMapPattern> p_pattern)
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->map_pattern(p_position_in_tilemap, p_coords_in_pattern, p_pattern);
}

void TileMap::set_pattern(
	int p_layer, const Vector2i& p_position, const Ref<TileMapPattern> p_pattern)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_pattern, p_position, p_pattern);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMap::terrain_fill_constraints(int p_layer,
	const Vector<Vector2i>& p_to_replace, int p_terrain_set,
	const RBSet<TerrainConstraint>& p_constraints)
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, (HashMap<Vector2i, TileSet::TerrainsPattern>()),
		terrain_fill_constraints, p_to_replace, p_terrain_set, p_constraints);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMap::terrain_fill_connect(int p_layer,
	const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
	bool p_ignore_empty_terrains)
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, (HashMap<Vector2i, TileSet::TerrainsPattern>()),
		terrain_fill_connect, p_coords_array, p_terrain_set, p_terrain, p_ignore_empty_terrains);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMap::terrain_fill_path(int p_layer,
	const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
	bool p_ignore_empty_terrains)
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, (HashMap<Vector2i, TileSet::TerrainsPattern>()),
		terrain_fill_path, p_coords_array, p_terrain_set, p_terrain, p_ignore_empty_terrains);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMap::terrain_fill_pattern(int p_layer,
	const Vector<Vector2i>& p_coords_array, int p_terrain_set,
	TileSet::TerrainsPattern p_terrains_pattern, bool p_ignore_empty_terrains)
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, (HashMap<Vector2i, TileSet::TerrainsPattern>()),
		terrain_fill_pattern, p_coords_array, p_terrain_set, p_terrains_pattern,
		p_ignore_empty_terrains);
}

TileMapCell TileMap::get_cell(int p_layer, const Vector2i& p_coords, bool p_use_proxies) const
{
	if (p_use_proxies) {
		WARN_DEPRECATED_MSG("use_proxies is deprecated.");
	}
	TILEMAP_CALL_FOR_LAYER_V(p_layer, TileMapCell(), get_cell, p_coords);
}

#ifndef PHYSICS_2D_DISABLED
Vector2i TileMap::get_coords_for_body_rid(RID p_physics_body)
{
	for (const TileMapLayer* layer : layers) {
		if (layer->has_body_rid(p_physics_body)) {
			return layer->get_coords_for_body_rid(p_physics_body);
		}
	}
	ERR_FAIL_V_MSG(
		Vector2i(), vformat("No tiles for the given body RID %d.", p_physics_body.get_id()));
}

int TileMap::get_layer_for_body_rid(RID p_physics_body)
{
	for (uint32_t i = 0; i < layers.size(); i++) {
		if (layers[i]->has_body_rid(p_physics_body)) {
			return i;
		}
	}
	ERR_FAIL_V_MSG(-1, vformat("No tiles for the given body RID %d.", p_physics_body.get_id()));
}
#endif // PHYSICS_2D_DISABLED

void TileMap::fix_invalid_tiles()
{
	for (TileMapLayer* layer : layers) {
		layer->fix_invalid_tiles();
	}
}

void TileMap::clear_layer(int p_layer) { TILEMAP_CALL_FOR_LAYER(p_layer, clear) }

void TileMap::clear()
{
	for (TileMapLayer* layer : layers) {
		layer->clear();
	}
}

void TileMap::update_internals()
{
	for (TileMapLayer* layer : layers) {
		layer->update_internals();
	}
}

void TileMap::notify_runtime_tile_data_update(int p_layer)
{
	if (p_layer >= 0) {
		TILEMAP_CALL_FOR_LAYER(p_layer, notify_runtime_tile_data_update);
	}
	else {
		for (TileMapLayer* layer : layers) {
			layer->notify_runtime_tile_data_update();
		}
	}
}

#ifdef DEBUG_ENABLED
Rect2 TileMap::_edit_get_rect() const
{
	// Return the visible rect of the tilemap.
	if (layers.is_empty()) {
		return Rect2();
	}

	bool any_changed = false;
	bool changed = false;
	Rect2 rect = layers[0]->get_rect(changed);
	any_changed |= changed;
	for (uint32_t i = 1; i < layers.size(); i++) {
		rect = rect.merge(layers[i]->get_rect(changed));
		any_changed |= changed;
	}
	const_cast<TileMap*>(this)->item_rect_changed(any_changed);
	return rect;
}
#endif // DEBUG_ENABLED

Vector2 TileMap::map_to_local(const Vector2i& p_pos) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2());
	return tile_set->map_to_local(p_pos);
}

Vector2i TileMap::local_to_map(const Vector2& p_pos) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->local_to_map(p_pos);
}

bool TileMap::is_existing_neighbor(TileSet::CellNeighbor p_cell_neighbor) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), false);
	return tile_set->is_existing_neighbor(p_cell_neighbor);
}

Vector2i TileMap::get_neighbor_cell(
	const Vector2i& p_coords, TileSet::CellNeighbor p_cell_neighbor) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->get_neighbor_cell(p_coords, p_cell_neighbor);
}

Rect2i TileMap::get_used_rect() const
{
	// Return the visible rect of the tilemap.
	bool first = true;
	Rect2i rect = Rect2i();
	for (const TileMapLayer* layer : layers) {
		Rect2i layer_rect = layer->get_used_rect();
		if (layer_rect == Rect2i()) {
			continue;
		}
		if (first) {
			rect = layer_rect;
			first = false;
		}
		else {
			rect = rect.merge(layer_rect);
		}
	}
	return rect;
}

// --- Override some methods of the CanvasItem class to pass the changes to the quadrants
// CanvasItems ---

void TileMap::set_light_mask(int p_light_mask)
{
	// Set light mask for occlusion and applies it to all layers too.
	CanvasItem::set_light_mask(p_light_mask);
	for (TileMapLayer* layer : layers) {
		layer->set_light_mask(p_light_mask);
	}
}

void TileMap::set_self_modulate(const Color& p_self_modulate)
{
	// Set self_modulation and applies it to all layers too.
	CanvasItem::set_self_modulate(p_self_modulate);
	for (TileMapLayer* layer : layers) {
		layer->set_self_modulate(p_self_modulate);
	}
}

void TileMap::set_texture_filter(TextureFilter p_texture_filter)
{
	// Set a default texture filter and applies it to all layers too.
	CanvasItem::set_texture_filter(p_texture_filter);
	for (TileMapLayer* layer : layers) {
		layer->set_texture_filter(p_texture_filter);
	}
}

void TileMap::set_texture_repeat(CanvasItem::TextureRepeat p_texture_repeat)
{
	// Set a default texture repeat and applies it to all layers too.
	CanvasItem::set_texture_repeat(p_texture_repeat);
	for (TileMapLayer* layer : layers) {
		layer->set_texture_repeat(p_texture_repeat);
	}
}

PackedStringArray TileMap::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	warnings.push_back(
		RTR("The TileMap node is deprecated as it is superseded by the use of multiple "
			"TileMapLayer nodes.\nTo convert a TileMap to a set of TileMapLayer nodes, open the "
			"TileMap bottom panel with this node selected, click the toolbox icon in the top-right "
			"corner and choose \"Extract TileMap layers as individual TileMapLayer nodes\"."));

	// Retrieve the set of Z index values with a Y-sorted layer.
	RBSet<int> y_sorted_z_index;
	for (const TileMapLayer* layer : layers) {
		if (layer->is_y_sort_enabled()) {
			y_sorted_z_index.insert(layer->get_z_index());
		}
	}

	// Check if we have a non-sorted layer in a Z-index with a Y-sorted layer.
	for (const TileMapLayer* layer : layers) {
		if (!layer->is_y_sort_enabled() && y_sorted_z_index.has(layer->get_z_index())) {
			warnings.push_back(
				RTR("A Y-sorted layer has the same Z-index value as a not Y-sorted layer.\nThis "
					"may lead to unwanted behaviors, as a layer that is not Y-sorted will be "
					"Y-sorted as a whole with tiles from Y-sorted layers."));
			break;
		}
	}

	if (!is_y_sort_enabled()) {
		// Check if Y-sort is enabled on a layer but not on the node.
		for (const TileMapLayer* layer : layers) {
			if (layer->is_y_sort_enabled()) {
				warnings.push_back(RTR("A TileMap layer is set as Y-sorted, but Y-sort is not "
									   "enabled on the TileMap node itself."));
				break;
			}
		}
	}
	else {
		// Check if Y-sort is enabled on the node, but not on any of the layers.
		bool need_warning = true;
		for (const TileMapLayer* layer : layers) {
			if (layer->is_y_sort_enabled()) {
				need_warning = false;
				break;
			}
		}
		if (need_warning) {
			warnings.push_back(
				RTR("The TileMap node is set as Y-sorted, but Y-sort is not enabled on any of the "
					"TileMap's layers.\nThis may lead to unwanted behaviors, as a layer that is "
					"not Y-sorted will be Y-sorted as a whole."));
		}
	}

	// Check if we are in isometric mode without Y-sort enabled.
	if (tile_set.is_valid() && tile_set->get_tile_shape() == TileSet::TILE_SHAPE_ISOMETRIC) {
		bool warn = !is_y_sort_enabled();
		if (!warn) {
			for (const TileMapLayer* layer : layers) {
				if (!layer->is_y_sort_enabled()) {
					warn = true;
					break;
				}
			}
		}
		if (warn) {
			warnings.push_back(RTR("Isometric TileSet will likely not look as intended without "
								   "Y-sort enabled for the TileMap and all of its layers."));
		}
	}
	return warnings;
}

#undef TILEMAP_CALL_FOR_LAYER
#undef TILEMAP_CALL_FOR_LAYER_V

int TileMap::get_cell_alternative_tile(int, Vector2i const&, bool) const {}

void TileMap::_emit_changed() {}

void TileMap::_set_tile_map_data_using_compatibility_format(int, TileMapDataFormat, Vector<int> const&) {}

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

class PhysicsBody2D;

class Joint2D : public Node2D {
public:
	enum JointType {
		JOINT_PIN,
		JOINT_GROOVE,
		JOINT_DAMPED_SPRING,
	};

private:
	JointType joint_type = JOINT_PIN;
	RID joint;
	RID ba, bb;

	NodePath a;
	NodePath b;
	real_t bias = 0.0f;
	bool exclude_from_collision = true;
	bool configured = false;
	String warning;

	// Pin parameters.
	real_t softness = 0.0f;
	real_t angular_limit_lower = 0.0f;
	real_t angular_limit_upper = 0.0f;
	real_t motor_target_velocity = 0.0f;
	bool motor_enabled = false;
	bool angular_limit_enabled = false;

	// Groove & Spring parameters.
	real_t length = 50.0f;
	real_t initial_offset = 25.0f;
	real_t rest_length = 0.0f;
	real_t stiffness = 20.0f;
	real_t damping = 1.0f;

	void _disconnect_signals();
	void _update_joint(bool p_only_free = false);
	void _configure_joint(RID p_joint, PhysicsBody2D *body_a, PhysicsBody2D *body_b);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Joint2D, Node2D)
	_FORCE_INLINE_ bool is_configured() const { return configured; }

public:
	Joint2D(JointType p_type = JOINT_PIN);
	~Joint2D();

	void set_joint_type(JointType p_type);
	JointType get_joint_type() const { return joint_type; }

	virtual PackedStringArray get_configuration_warnings() const override;

	void set_node_a(const NodePath &p_node_a);
	NodePath get_node_a() const;

	void set_node_b(const NodePath &p_node_b);
	NodePath get_node_b() const;

	void set_bias(real_t p_bias);
	real_t get_bias() const;

	void set_exclude_nodes_from_collision(bool p_enable);
	bool get_exclude_nodes_from_collision() const;

	// Pin parameters.
	void set_softness(real_t p_softness);
	real_t get_softness() const { return softness; }
	void set_angular_limit_lower(real_t p_angular_limit_lower);
	real_t get_angular_limit_lower() const { return angular_limit_lower; }
	void set_angular_limit_upper(real_t p_angular_limit_upper);
	real_t get_angular_limit_upper() const { return angular_limit_upper; }
	void set_motor_target_velocity(real_t p_motor_target_velocity);
	real_t get_motor_target_velocity() const { return motor_target_velocity; }
	void set_motor_enabled(bool p_motor_enabled);
	bool is_motor_enabled() const { return motor_enabled; }
	void set_angular_limit_enabled(bool p_angular_limit_enabled);
	bool is_angular_limit_enabled() const { return angular_limit_enabled; }

	// Groove & DampedSpring parameters.
	void set_length(real_t p_length);
	real_t get_length() const { return length; }
	void set_initial_offset(real_t p_initial_offset);
	real_t get_initial_offset() const { return initial_offset; }
	void set_rest_length(real_t p_rest_length);
	real_t get_rest_length() const { return rest_length; }
	void set_stiffness(real_t p_stiffness);
	real_t get_stiffness() const { return stiffness; }
	void set_damping(real_t p_damping);
	real_t get_damping() const { return damping; }

	RID get_rid() const { return joint; }
};

#include "servers/display/display_server.h"

PhysicsBody2D::PhysicsBody2D(BodyMode p_mode) :
		mode(p_mode) {
	collision_state.init(false, PS2DE::BODY_MODE_STATIC);
	set_notify_transform(true);
	_apply_server_body_mode();
	if (mode == MODE_PHYSICAL_BONE) {
		PhysicsServer2D::body_set_collision_layer(get_rid(), 0);
		PhysicsServer2D::body_set_collision_mask(get_rid(), 0);
		PhysicsServer2D::body_set_mode(get_rid(), PS2DE::BODY_MODE_STATIC);
	}
}

PhysicsBody2D::~PhysicsBody2D() {
	collision_state.free_rid();
}

void PhysicsBody2D::set_body_mode(BodyMode p_mode) {
	if (mode == p_mode) {
		return;
	}
	mode = p_mode;
	_apply_server_body_mode();
	update_configuration_warnings();
}

void PhysicsBody2D::_apply_server_body_mode() {
	switch (mode) {
		case MODE_STATIC: {
			collision_state.set_body_mode(this, PS2DE::BODY_MODE_STATIC);
		} break;
		case MODE_ANIMATABLE:
		case MODE_CHARACTER: {
			collision_state.set_body_mode(this, PS2DE::BODY_MODE_KINEMATIC);
		} break;
		case MODE_RIGID:
		case MODE_PHYSICAL_BONE: {
			if (mode == MODE_PHYSICAL_BONE && !pbs_internal_simulate_physics) {
				collision_state.set_body_mode(this, PS2DE::BODY_MODE_STATIC);
				break;
			}
			if (freeze) {
				collision_state.set_body_mode(this, freeze_mode == FREEZE_MODE_STATIC ? PS2DE::BODY_MODE_STATIC : PS2DE::BODY_MODE_KINEMATIC);
			} else if (lock_rotation) {
				collision_state.set_body_mode(this, PS2DE::BODY_MODE_RIGID_LINEAR);
			} else {
				collision_state.set_body_mode(this, PS2DE::BODY_MODE_RIGID);
			}
		} break;
	}
}

void PhysicsBody2D::_reload_physics_characteristics() {}

void PhysicsBody2D::_body_state_changed_callback(void *p_instance, PhysicsDirectBodyState2D *p_state) {
	PhysicsBody2D *body = static_cast<PhysicsBody2D *>(p_instance);
	body->_body_state_changed(p_state);
}

void PhysicsBody2D::_body_state_changed(PhysicsDirectBodyState2D *p_state) {
	if (mode == MODE_ANIMATABLE) {
		if (!sync_to_physics) {
			return;
		}
		last_valid_transform = p_state->get_transform();
		set_notify_local_transform(false);
		set_global_transform(last_valid_transform);
		set_notify_local_transform(true);
		return;
	}

	linear_velocity = p_state->get_linear_velocity();
	angular_velocity = p_state->get_angular_velocity();
	sleeping = p_state->is_sleeping();
	contact_count = p_state->get_contact_count();

	Transform2D new_xform = p_state->get_transform();
	if (new_xform != get_global_transform()) {
		set_block_transform_notify(true);
		set_global_transform(new_xform);
		set_block_transform_notify(false);
	}
}

void PhysicsBody2D::_notification(int p_what) {
	collision_state.handle_notification(this, p_what);

	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
#ifdef TOOLS_ENABLED
			if (Engine::is_editor_hint() && (mode == MODE_RIGID || mode == MODE_PHYSICAL_BONE)) {
				set_notify_local_transform(true);
			}
#endif
			if (mode == MODE_RIGID || mode == MODE_ANIMATABLE) {
				set_physics_process_internal(true);
			}
		} break;
		case NOTIFICATION_READY: {
			if (mode == MODE_PHYSICAL_BONE) {
				if (pbs_simulate_physics) {
					_start_bone_physics_simulation();
				} else {
					_stop_bone_physics_simulation();
				}
				set_physics_process_internal(true);
			}
		} break;
		case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
			if (mode == MODE_RIGID && !freeze) {
				PhysicsDirectBodyState2D *st = PhysicsServer2D::body_get_direct_state(get_rid());
				if (st) {
					_body_state_changed(st);
				}
			} else if (mode == MODE_PHYSICAL_BONE) {
				if (pbs_follow_bone_when_simulating) {
					_position_at_bone2d();
				}
				if (pbs_child_joint && pbs_auto_configure_joint) {
					pbs_child_joint->set_global_position(get_global_position());
				}
			}
		} break;
	}
}

// Common motion & exceptions.

bool PhysicsBody2D::move_and_collide(const PS2DT::MotionParameters &p_parameters, PS2DT::MotionResult &r_result, bool p_test_only, bool p_cancel_sliding) {
	bool colliding = PhysicsServer2D::body_test_motion(get_rid(), p_parameters, &r_result);

	if (p_cancel_sliding) {
		real_t motion_length = std::get<0>(p_parameters).length();
		real_t precision = 0.001f;
		if (colliding) {
			precision += motion_length * (std::get<7>(r_result) - std::get<6>(r_result));
			if (std::get<5>(r_result) > std::get<1>(p_parameters) + precision) {
				p_cancel_sliding = false;
			}
		}
		if (p_cancel_sliding) {
			Vector2 motion_normal;
			if (motion_length > CMP_EPSILON) {
				motion_normal = std::get<0>(p_parameters) / motion_length;
			}
			real_t projected_length = std::get<0>(r_result).dot(motion_normal);
			Vector2 recovery = std::get<0>(r_result) - motion_normal * projected_length;
			if (recovery.length() < std::get<1>(p_parameters) + precision) {
				std::get<0>(r_result) = motion_normal * projected_length;
				std::get<1>(r_result) = std::get<0>(p_parameters) - std::get<0>(r_result);
			}
		}
	}

	if (!p_test_only) {
		Transform2D gt = get_global_transform();
		gt.columns[2] += std::get<0>(r_result);
		set_global_transform(gt);
	}
	return colliding;
}

bool PhysicsBody2D::test_move(const Transform2D &p_from, const Vector2 &p_motion, PS2DT::MotionResult *r_result, real_t p_margin, bool p_recovery_as_collision) {
	(void)p_from;
	ERR_FAIL_COND_V(!is_inside_tree(), false);
	PS2DT::MotionResult temp_result;
	PS2DT::MotionResult *r = r_result ? r_result : &temp_result;
	PS2DT::MotionParameters parameters = PS2DT::make_motion_params();
	std::get<0>(parameters) = p_motion;
	std::get<1>(parameters) = p_margin;
	std::get<4>(parameters) = p_recovery_as_collision;
	return PhysicsServer2D::body_test_motion(get_rid(), parameters, r);
}

Vector2 PhysicsBody2D::get_gravity() const {
	PhysicsDirectBodyState2D *state = PhysicsServer2D::body_get_direct_state(get_rid());
	ERR_FAIL_NULL_V(state, Vector2());
	return state->get_total_gravity();
}

void PhysicsBody2D::add_collision_exception_with(Node *rp_node) {
	ERR_FAIL_NULL(rp_node);
	PhysicsBody2D *other = dynamic_cast<PhysicsBody2D *>(rp_node);
	ERR_FAIL_NULL_MSG(other, "Collision exception target must be a PhysicsBody2D.");
	PhysicsServer2D::body_add_collision_exception(get_rid(), other->get_rid());
}

void PhysicsBody2D::remove_collision_exception_with(Node *rp_node) {
	ERR_FAIL_NULL(rp_node);
	PhysicsBody2D *other = dynamic_cast<PhysicsBody2D *>(rp_node);
	ERR_FAIL_NULL_MSG(other, "Collision exception target must be a PhysicsBody2D.");
	PhysicsServer2D::body_remove_collision_exception(get_rid(), other->get_rid());
}

// Static / Animatable API.

void PhysicsBody2D::set_physics_material_override(const Ref<PhysicsMaterial> &p_physics_material_override) {
	physics_material_override = p_physics_material_override;
	_reload_physics_characteristics();
}

void PhysicsBody2D::set_constant_linear_velocity(const Vector2 &p_vel) {
	constant_linear_velocity = p_vel;
}

void PhysicsBody2D::set_constant_angular_velocity(real_t p_vel) {
	constant_angular_velocity = p_vel;
}

void PhysicsBody2D::set_sync_to_physics(bool p_enable) {
	sync_to_physics = p_enable;
	collision_state.only_update_transform_changes = p_enable && (mode == MODE_ANIMATABLE);
}

// RigidBody API.

void PhysicsBody2D::set_lock_rotation_enabled(bool p_lock_rotation) {
	if (lock_rotation == p_lock_rotation) {
		return;
	}
	lock_rotation = p_lock_rotation;
	_apply_server_body_mode();
}

void PhysicsBody2D::set_freeze_enabled(bool p_freeze) {
	if (freeze == p_freeze) {
		return;
	}
	freeze = p_freeze;
	_apply_server_body_mode();
}

void PhysicsBody2D::set_freeze_mode(FreezeMode p_freeze_mode) {
	if (freeze_mode == p_freeze_mode) {
		return;
	}
	freeze_mode = p_freeze_mode;
	_apply_server_body_mode();
}

void PhysicsBody2D::set_mass(real_t p_mass) {
	ERR_FAIL_COND(p_mass <= 0);
	mass = p_mass;
}

void PhysicsBody2D::set_inertia(real_t p_inertia) {
	ERR_FAIL_COND(p_inertia < 0);
	inertia = p_inertia;
}

void PhysicsBody2D::set_center_of_mass_mode(CenterOfMassMode p_mode) {
	if (center_of_mass_mode == p_mode) {
		return;
	}
	center_of_mass_mode = p_mode;
	if (center_of_mass_mode == CENTER_OF_MASS_MODE_AUTO) {
		PhysicsServer2D::body_reset_mass_properties(get_rid());
	}
}

void PhysicsBody2D::set_center_of_mass(const Vector2 &p_center_of_mass) {
	center_of_mass = p_center_of_mass;
}

void PhysicsBody2D::set_gravity_scale(real_t p_gravity_scale) {
	gravity_scale = p_gravity_scale;
}

void PhysicsBody2D::set_linear_damp_mode(DampMode p_mode) {
	linear_damp_mode = p_mode;
}

void PhysicsBody2D::set_angular_damp_mode(DampMode p_mode) {
	angular_damp_mode = p_mode;
}

void PhysicsBody2D::set_linear_damp(real_t p_linear_damp) {
	linear_damp = p_linear_damp;
}

void PhysicsBody2D::set_angular_damp(real_t p_angular_damp) {
	angular_damp = p_angular_damp;
}

void PhysicsBody2D::set_linear_velocity(const Vector2 &p_velocity) {
	linear_velocity = p_velocity;
}

void PhysicsBody2D::set_axis_velocity(const Vector2 &p_axis) {
	PhysicsServer2D::body_set_axis_velocity(get_rid(), p_axis);
}

void PhysicsBody2D::set_angular_velocity(real_t p_velocity) {
	angular_velocity = p_velocity;
}

void PhysicsBody2D::set_use_custom_integrator(bool p_enable) {
	if (custom_integrator == p_enable) {
		return;
	}
	custom_integrator = p_enable;
	PhysicsServer2D::body_set_omit_force_integration(get_rid(), p_enable);
}

void PhysicsBody2D::set_sleeping(bool p_sleeping) {
	sleeping = p_sleeping;
}

void PhysicsBody2D::set_can_sleep(bool p_active) {
	can_sleep = p_active;
}

void PhysicsBody2D::set_max_contacts_reported(int p_amount) {
	ERR_FAIL_INDEX_MSG(p_amount, PS2DC::MAX_CONTACTS_REPORTED_2D_MAX, "Max contacts reported is too high.");
	max_contacts_reported = p_amount;
	PhysicsServer2D::body_set_max_contacts_reported(get_rid(), p_amount);
}

void PhysicsBody2D::set_continuous_collision_detection_mode(CCDMode p_mode) {
	ccd_mode = p_mode;
	PhysicsServer2D::body_set_continuous_collision_detection_mode(get_rid(), PS2DE::CCDMode(p_mode));
}

void PhysicsBody2D::apply_central_impulse(const Vector2 &p_impulse) {
	PhysicsServer2D::body_apply_central_impulse(get_rid(), p_impulse);
}

void PhysicsBody2D::apply_impulse(const Vector2 &p_impulse, const Vector2 &p_position) {
	PhysicsServer2D::body_apply_impulse(get_rid(), p_impulse, p_position);
}

void PhysicsBody2D::apply_torque_impulse(real_t p_torque) {
	PhysicsServer2D::body_apply_torque_impulse(get_rid(), p_torque);
}

void PhysicsBody2D::apply_central_force(const Vector2 &p_force) {
	PhysicsServer2D::body_apply_central_force(get_rid(), p_force);
}

void PhysicsBody2D::apply_force(const Vector2 &p_force, const Vector2 &p_position) {
	PhysicsServer2D::body_apply_force(get_rid(), p_force, p_position);
}

void PhysicsBody2D::apply_torque(real_t p_torque) {
	PhysicsServer2D::body_apply_torque(get_rid(), p_torque);
}

void PhysicsBody2D::add_constant_central_force(const Vector2 &p_force) {
	PhysicsServer2D::body_add_constant_central_force(get_rid(), p_force);
}

void PhysicsBody2D::add_constant_force(const Vector2 &p_force, const Vector2 &p_position) {
	PhysicsServer2D::body_add_constant_force(get_rid(), p_force, p_position);
}

void PhysicsBody2D::add_constant_torque(real_t p_torque) {
	PhysicsServer2D::body_add_constant_torque(get_rid(), p_torque);
}

void PhysicsBody2D::set_constant_force(const Vector2 &p_force) {
	PhysicsServer2D::body_set_constant_force(get_rid(), p_force);
}

Vector2 PhysicsBody2D::get_constant_force() const {
	return PhysicsServer2D::body_get_constant_force(get_rid());
}

void PhysicsBody2D::set_constant_torque(real_t p_torque) {
	PhysicsServer2D::body_set_constant_torque(get_rid(), p_torque);
}

real_t PhysicsBody2D::get_constant_torque() const {
	return PhysicsServer2D::body_get_constant_torque(get_rid());
}

// CharacterMover2D API.

bool PhysicsBody2D::move_and_slide() {
	double delta = Engine::is_in_physics_frame() ? get_physics_process_delta_time() : get_process_delta_time();
	if (Math::is_zero_approx(delta)) {
		return false;
	}
	cm_previous_position = get_global_transform().columns[2];
	cm_motion_results.clear();
	cm_on_floor = false;
	cm_on_wall = false;
	cm_on_ceiling = false;
	cm_last_motion = Vector2();

	Vector2 motion = cm_velocity * delta;
	for (int slide = 0; slide < cm_max_slides && !motion.is_zero_approx(); slide++) {
		PS2DT::MotionParameters params = PS2DT::make_motion_params();
		std::get<0>(params) = motion;
		std::get<1>(params) = cm_margin;
		PS2DT::MotionResult res;
		if (!move_and_collide(params, res, false, false)) {
			cm_last_motion = motion;
			break;
		}
		cm_motion_results.push_back(res);
		cm_last_motion = std::get<0>(res);
		if (cm_motion_mode == MOTION_MODE_GROUNDED && !cm_up_direction.is_zero_approx()) {
			real_t angle = Math::acos(CLAMP(std::get<3>(res).dot(cm_up_direction), -1.0f, 1.0f));
			if (angle <= cm_floor_max_angle + 0.01f) {
				cm_on_floor = true;
				cm_floor_normal = std::get<3>(res);
			} else if (Math::acos(CLAMP(std::get<3>(res).dot(-cm_up_direction), -1.0f, 1.0f)) <= cm_floor_max_angle + 0.01f) {
				cm_on_ceiling = true;
			} else {
				cm_on_wall = true;
				cm_wall_normal = std::get<3>(res);
			}
		}
		motion = std::get<1>(res).slide(std::get<3>(res));
		cm_velocity = cm_velocity.slide(std::get<3>(res));
	}
	cm_real_velocity = (get_global_transform().columns[2] - cm_previous_position) / delta;
	return !cm_motion_results.is_empty();
}

void PhysicsBody2D::apply_floor_snap() {
	if (cm_on_floor || cm_up_direction.is_zero_approx()) {
		return;
	}
	real_t len = MAX(cm_floor_snap_length, cm_margin);
	PS2DT::MotionParameters params = PS2DT::make_motion_params();
	std::get<0>(params) = -cm_up_direction * len;
	std::get<1>(params) = cm_margin;
	std::get<4>(params) = true;
	PS2DT::MotionResult res;
	if (move_and_collide(params, res, true, false)) {
		real_t angle = Math::acos(CLAMP(std::get<3>(res).dot(cm_up_direction), -1.0f, 1.0f));
		if (angle <= cm_floor_max_angle + 0.01f) {
			cm_on_floor = true;
			cm_floor_normal = std::get<3>(res);
			Transform2D gt = get_global_transform();
			gt.columns[2] += cm_up_direction * cm_up_direction.dot(std::get<0>(res));
			set_global_transform(gt);
		}
	}
}

void PhysicsBody2D::set_up_direction(const Vector2 &p_up_direction) {
	ERR_FAIL_COND_MSG(p_up_direction == Vector2(), "up_direction can't be equal to Vector2.ZERO.");
	cm_up_direction = p_up_direction.normalized();
}

real_t PhysicsBody2D::get_floor_angle(const Vector2 &p_up_direction) const {
	ERR_FAIL_COND_V(p_up_direction == Vector2(), 0);
	return Math::acos(cm_floor_normal.dot(p_up_direction));
}

PS2DT::MotionResult PhysicsBody2D::get_slide_collision(int p_bounce) const {
	ERR_FAIL_INDEX_V(p_bounce, cm_motion_results.size(), PS2DT::MotionResult());
	return cm_motion_results[p_bounce];
}

void PhysicsBody2D::set_max_slides(int p_max_slides) {
	ERR_FAIL_COND(p_max_slides < 1);
	cm_max_slides = p_max_slides;
}

void PhysicsBody2D::set_floor_snap_length(real_t p_len) {
	ERR_FAIL_COND(p_len < 0);
	cm_floor_snap_length = p_len;
}

// PhysicalBoneState2D API.

void PhysicsBody2D::_position_at_bone2d() {
	if (pbs_parent_skeleton) {
		Bone2D *bone_to_use = pbs_parent_skeleton->get_bone(pbs_bone2d_index);
		ERR_FAIL_NULL(bone_to_use);
		set_global_transform(bone_to_use->get_global_transform());
	}
}

void PhysicsBody2D::_start_bone_physics_simulation() {
	if (pbs_internal_simulate_physics) {
		return;
	}
	_position_at_bone2d();
	PhysicsServer2D::body_set_collision_layer(get_rid(), get_collision_layer());
	PhysicsServer2D::body_set_collision_mask(get_rid(), get_collision_mask());
	PhysicsServer2D::body_set_collision_priority(get_rid(), get_collision_priority());
	pbs_internal_simulate_physics = true;
	_apply_server_body_mode();
	set_physics_process_internal(true);
}

void PhysicsBody2D::_stop_bone_physics_simulation() {
	if (pbs_internal_simulate_physics) {
		pbs_internal_simulate_physics = false;
		_position_at_bone2d();
		set_physics_process_internal(false);
		PhysicsServer2D::body_set_collision_layer(get_rid(), 0);
		PhysicsServer2D::body_set_collision_mask(get_rid(), 0);
		PhysicsServer2D::body_set_collision_priority(get_rid(), 1.0);
		PhysicsServer2D::body_set_mode(get_rid(), PS2DE::BODY_MODE_STATIC);
	}
}

void PhysicsBody2D::set_auto_configure_joint(bool p_auto_configure) {
	pbs_auto_configure_joint = p_auto_configure;
}

void PhysicsBody2D::set_simulate_physics(bool p_simulate) {
	if (pbs_simulate_physics == p_simulate) {
		return;
	}
	pbs_simulate_physics = p_simulate;
	if (pbs_simulate_physics) {
		_start_bone_physics_simulation();
	} else {
		_stop_bone_physics_simulation();
	}
}

void PhysicsBody2D::set_follow_bone_when_simulating(bool p_follow) {
	pbs_follow_bone_when_simulating = p_follow;
	if (pbs_internal_simulate_physics) {
		_stop_bone_physics_simulation();
		_start_bone_physics_simulation();
	}
}

PackedStringArray PhysicsBody2D::get_configuration_warnings() const {
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (!collision_state.has_any_shapes()) {
		warnings.push_back(RTR("This node has no shape, so it can't collide or interact with other objects.\nAdd inline shapes or a CollisionShape2D / CollisionPolygon2D child."));
	}
	if (SceneTree::is_fti_enabled_in_project() && !is_physics_interpolated()) {
		warnings.push_back(RTR("PhysicsBody2D will not work correctly on a non-interpolated branch of the SceneTree."));
	}
	if (mode == MODE_RIGID) {
		Transform2D t = get_transform();
		if (Math::abs(t.columns[0].length() - 1.0) > 0.05 || Math::abs(t.columns[1].length() - 1.0) > 0.05) {
			warnings.push_back(RTR("Size changes to a rigid PhysicsBody2D will be overridden by the physics engine when running."));
		}
	}
	return warnings;
}

#include "servers/display/display_server.h"

void CollisionState2D::init(bool p_area, PS2DE::BodyMode p_mode) {
	area = p_area;
	body_mode = p_mode;
	if (area) {
		rid = PhysicsServer2D::area_create();
	} else {
		rid = PhysicsServer2D::body_create();
		PhysicsServer2D::body_set_mode(rid, body_mode);
	}
}

void CollisionState2D::free_rid() {
	if (rid.is_valid() && PhysicsServer2D::is_initialized()) {
		PhysicsServer2D::free_rid(rid);
	}
	rid = RID();
}

void CollisionState2D::handle_notification(Node2D *p_owner, int p_what) {
	switch (p_what) {
		case Node::NOTIFICATION_ENTER_TREE: {
			p_owner->set_notify_transform(true);
			if (area) {
				PhysicsServer2D::area_set_transform(rid, p_owner->get_global_transform());
			} else {
				PhysicsDirectBodyState2D *st = PhysicsServer2D::body_get_direct_state(rid);
				if (st) {
					st->set_transform(p_owner->get_global_transform());
				}
			}
			if (p_owner->is_enabled()) {
				RID space = p_owner->get_world_2d()->get_space();
				if (area) {
					PhysicsServer2D::area_set_space(rid, space);
				} else {
					PhysicsServer2D::body_set_space(rid, space);
				}
			}
			update_pickable(p_owner);
		} break;
		case CanvasItem::NOTIFICATION_TRANSFORM_CHANGED: {
			if (!only_update_transform_changes) {
				if (area) {
					PhysicsServer2D::area_set_transform(rid, p_owner->get_global_transform());
				} else if (!p_owner->is_block_transform_notify_enabled()) {
					PhysicsDirectBodyState2D *st = PhysicsServer2D::body_get_direct_state(rid);
					if (st) {
						st->set_transform(p_owner->get_global_transform());
					}
				}
			}
		} break;
		case CanvasItem::NOTIFICATION_VISIBILITY_CHANGED: {
			update_pickable(p_owner);
		} break;
		case Node::NOTIFICATION_EXIT_TREE: {
			if (callback_lock == 0) {
				if (area) {
					PhysicsServer2D::area_set_space(rid, RID());
				} else {
					PhysicsServer2D::body_set_space(rid, RID());
				}
			}
		} break;
		case Node::NOTIFICATION_DISABLED: {
			apply_disabled(p_owner);
		} break;
		case Node::NOTIFICATION_ENABLED: {
			apply_enabled(p_owner);
		} break;
	}
}

void CollisionState2D::set_collision_layer(uint32_t p_layer) {
	collision_layer = p_layer;
	if (area) {
		PhysicsServer2D::area_set_collision_layer(rid, p_layer);
	} else {
		PhysicsServer2D::body_set_collision_layer(rid, p_layer);
	}
}

void CollisionState2D::set_collision_mask(uint32_t p_mask) {
	collision_mask = p_mask;
	if (area) {
		PhysicsServer2D::area_set_collision_mask(rid, p_mask);
	} else {
		PhysicsServer2D::body_set_collision_mask(rid, p_mask);
	}
}

void CollisionState2D::set_collision_layer_value(int p_layer_number, bool p_value) {
	ERR_FAIL_COND_MSG(p_layer_number < 1 || p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t layer_new = collision_layer;
	if (p_value) {
		layer_new |= 1 << (p_layer_number - 1);
	} else {
		layer_new &= ~(1 << (p_layer_number - 1));
	}
	set_collision_layer(layer_new);
}

bool CollisionState2D::get_collision_layer_value(int p_layer_number) const {
	ERR_FAIL_COND_V_MSG(p_layer_number < 1 || p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return collision_layer & (1 << (p_layer_number - 1));
}

void CollisionState2D::set_collision_mask_value(int p_layer_number, bool p_value) {
	ERR_FAIL_COND_MSG(p_layer_number < 1 || p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = collision_mask;
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	} else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_collision_mask(mask);
}

bool CollisionState2D::get_collision_mask_value(int p_layer_number) const {
	ERR_FAIL_COND_V_MSG(p_layer_number < 1 || p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return collision_mask & (1 << (p_layer_number - 1));
}

void CollisionState2D::set_collision_priority(real_t p_priority) {
	collision_priority = p_priority;
	if (!area) {
		PhysicsServer2D::body_set_collision_priority(rid, p_priority);
	}
}

void CollisionState2D::set_disable_mode(Node2D *p_owner, DisableMode p_mode) {
	if (disable_mode == p_mode) {
		return;
	}
	bool disabled = p_owner->is_inside_tree() && !p_owner->is_enabled();
	if (disabled) {
		apply_enabled(p_owner);
	}
	disable_mode = p_mode;
	if (disabled) {
		apply_disabled(p_owner);
	}
}

void CollisionState2D::apply_disabled(Node2D *p_owner) {
	switch (disable_mode) {
		case DISABLE_MODE_REMOVE: {
			if (p_owner->is_inside_tree()) {
				if (callback_lock > 0) {
					ERR_PRINT("Disabling a collision node during a physics callback is not allowed.");
				} else {
					if (area) {
						PhysicsServer2D::area_set_space(rid, RID());
					} else {
						PhysicsServer2D::body_set_space(rid, RID());
					}
				}
			}
		} break;
		case DISABLE_MODE_MAKE_STATIC: {
			if (!area && (body_mode != PS2DE::BODY_MODE_STATIC)) {
				PhysicsServer2D::body_set_mode(rid, PS2DE::BODY_MODE_STATIC);
			}
		} break;
		case DISABLE_MODE_KEEP_ACTIVE: {
		} break;
	}
}

void CollisionState2D::apply_enabled(Node2D *p_owner) {
	switch (disable_mode) {
		case DISABLE_MODE_REMOVE: {
			if (p_owner->is_inside_tree()) {
				RID space = p_owner->get_world_2d()->get_space();
				if (area) {
					PhysicsServer2D::area_set_space(rid, space);
				} else {
					PhysicsServer2D::body_set_space(rid, space);
				}
			}
		} break;
		case DISABLE_MODE_MAKE_STATIC: {
			if (!area && (body_mode != PS2DE::BODY_MODE_STATIC)) {
				PhysicsServer2D::body_set_mode(rid, body_mode);
			}
		} break;
		case DISABLE_MODE_KEEP_ACTIVE: {
		} break;
	}
}

void CollisionState2D::set_body_mode(const Node2D *p_owner, PS2DE::BodyMode p_mode) {
	ERR_FAIL_COND(area);
	if (body_mode == p_mode) {
		return;
	}
	body_mode = p_mode;
	if (p_owner->is_inside_tree() && !p_owner->is_enabled() && (disable_mode == DISABLE_MODE_MAKE_STATIC)) {
		return;
	}
	PhysicsServer2D::body_set_mode(rid, p_mode);
}

void CollisionState2D::set_pickable(const Node2D *p_owner, bool p_enabled) {
	if (pickable == p_enabled) {
		return;
	}
	pickable = p_enabled;
	update_pickable(p_owner);
}

void CollisionState2D::update_pickable(const Node2D *p_owner) {
	if (!p_owner->is_inside_tree()) {
		return;
	}
	bool is_pick = pickable && p_owner->is_visible_in_tree();
	if (area) {
		PhysicsServer2D::area_set_pickable(rid, is_pick);
	} else {
		PhysicsServer2D::body_set_pickable(rid, is_pick);
	}
}

// Inline shape slots.

int CollisionState2D::add_inline_shape(const Ref<Shape2D> &p_shape, const Transform2D &p_xform, bool p_disabled) {
	ShapeSlot slot;
	slot.first.first = p_xform;
	slot.first.second = p_shape;
	slot.second.first = p_disabled;
	slot.second.second = create_shape_owner();
	shape_owner_set_transform(slot.second.second, p_xform);
	shape_owner_set_disabled(slot.second.second, p_disabled);
	if (p_shape.is_valid()) {
		shape_owner_add_shape(slot.second.second, const_cast<Shape2D *>(p_shape.ptr()));
	}
	int idx = (int)inline_shapes.size();
	inline_shapes.push_back(slot);
	return idx;
}

void CollisionState2D::set_inline_shape(int p_index, const Ref<Shape2D> &p_shape) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	ShapeSlot &slot = inline_shapes[p_index];
	slot.first.second = p_shape;
	shape_owner_clear_shapes(slot.second.second);
	if (p_shape.is_valid()) {
		shape_owner_add_shape(slot.second.second, const_cast<Shape2D *>(p_shape.ptr()));
	}
}

Ref<Shape2D> CollisionState2D::get_inline_shape(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)inline_shapes.size(), Ref<Shape2D>());
	return inline_shapes[p_index].first.second;
}

void CollisionState2D::set_inline_shape_transform(int p_index, const Transform2D &p_xform) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	inline_shapes[p_index].first.first = p_xform;
	shape_owner_set_transform(inline_shapes[p_index].second.second, p_xform);
}

Transform2D CollisionState2D::get_inline_shape_transform(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)inline_shapes.size(), Transform2D());
	return inline_shapes[p_index].first.first;
}

void CollisionState2D::set_inline_shape_disabled(int p_index, bool p_disabled) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	inline_shapes[p_index].second.first = p_disabled;
	shape_owner_set_disabled(inline_shapes[p_index].second.second, p_disabled);
}

bool CollisionState2D::is_inline_shape_disabled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)inline_shapes.size(), false);
	return inline_shapes[p_index].second.first;
}

void CollisionState2D::remove_inline_shape(int p_index) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	remove_shape_owner(inline_shapes[p_index].second.second);
	inline_shapes.remove_at(p_index);
}

void CollisionState2D::clear_inline_shapes() {
	for (uint32_t i = 0; i < inline_shapes.size(); i++) {
		remove_shape_owner(inline_shapes[i].second.second);
	}
	inline_shapes.clear();
}

// Shape owners.

uint32_t CollisionState2D::create_shape_owner(Node *p_owner) {
	uint32_t id = next_owner_id++;
	ShapeData sd = make_shape_data(p_owner);
	shapes[id] = sd;
	return id;
}

void CollisionState2D::remove_shape_owner(uint32_t p_owner) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	shape_owner_clear_shapes(p_owner);
	shapes.erase(p_owner);
}

void CollisionState2D::get_shape_owners(List<uint32_t> *r_owners) const {
	for (const KeyValue<uint32_t, ShapeData> &E : shapes) {
		r_owners->push_back(E.key);
	}
}

PackedInt32Array CollisionState2D::get_shape_owners_array() const {
	PackedInt32Array ret;
	for (const KeyValue<uint32_t, ShapeData> &E : shapes) {
		ret.push_back(E.key);
	}
	return ret;
}

void CollisionState2D::shape_owner_set_transform(uint32_t p_owner, const Transform2D &p_transform) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	std::get<0>(sd) = p_transform;
	for (int i = 0; i < std::get<2>(sd).size(); i++) {
		if (area) {
			PhysicsServer2D::area_set_shape_transform(rid, std::get<2>(sd)[i].second, std::get<0>(sd));
		} else {
			PhysicsServer2D::body_set_shape_transform(rid, std::get<2>(sd)[i].second, std::get<0>(sd));
		}
	}
}

Transform2D CollisionState2D::shape_owner_get_transform(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), Transform2D());
	return std::get<0>(shapes[p_owner]);
}

void CollisionState2D::shape_owner_set_disabled(uint32_t p_owner, bool p_disabled) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	std::get<3>(sd) = p_disabled;
	for (int i = 0; i < std::get<2>(sd).size(); i++) {
		if (area) {
			PhysicsServer2D::area_set_shape_disabled(rid, std::get<2>(sd)[i].second, p_disabled);
		} else {
			PhysicsServer2D::body_set_shape_disabled(rid, std::get<2>(sd)[i].second, p_disabled);
		}
	}
}

bool CollisionState2D::is_shape_owner_disabled(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), false);
	return std::get<3>(shapes[p_owner]);
}

void CollisionState2D::shape_owner_set_one_way_collision(uint32_t p_owner, bool p_enable) {
	if (area) {
		return;
	}
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	std::get<4>(sd) = p_enable;
	for (int i = 0; i < std::get<2>(sd).size(); i++) {
		PhysicsServer2D::body_set_shape_as_one_way_collision(rid, std::get<2>(sd)[i].second, std::get<4>(sd), std::get<5>(sd), std::get<6>(sd));
	}
}

bool CollisionState2D::is_shape_owner_one_way_collision_enabled(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), false);
	return std::get<4>(shapes[p_owner]);
}

void CollisionState2D::shape_owner_set_one_way_collision_margin(uint32_t p_owner, real_t p_margin) {
	if (area) {
		return;
	}
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	std::get<5>(sd) = p_margin;
	for (int i = 0; i < std::get<2>(sd).size(); i++) {
		PhysicsServer2D::body_set_shape_as_one_way_collision(rid, std::get<2>(sd)[i].second, std::get<4>(sd), std::get<5>(sd), std::get<6>(sd));
	}
}

real_t CollisionState2D::get_shape_owner_one_way_collision_margin(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), 0);
	return std::get<5>(shapes[p_owner]);
}

void CollisionState2D::shape_owner_set_one_way_collision_direction(uint32_t p_owner, const Vector2 &p_direction) {
	if (area) {
		return;
	}
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	std::get<6>(sd) = p_direction.normalized();
	for (int i = 0; i < std::get<2>(sd).size(); i++) {
		PhysicsServer2D::body_set_shape_as_one_way_collision(rid, std::get<2>(sd)[i].second, std::get<4>(sd), std::get<5>(sd), std::get<6>(sd));
	}
}

Vector2 CollisionState2D::get_shape_owner_one_way_collision_direction(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), Vector2());
	return std::get<6>(shapes[p_owner]);
}

void CollisionState2D::shape_owner_add_shape(uint32_t p_owner, Shape2D *rp_shape) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ERR_FAIL_NULL(rp_shape);
	ShapeData &sd = shapes[p_owner];
	ShapeEntry s(rp_shape, total_subshapes);
	if (area) {
		PhysicsServer2D::area_add_shape(rid, rp_shape->get_rid(), std::get<0>(sd), std::get<3>(sd));
	} else {
		PhysicsServer2D::body_add_shape(rid, rp_shape->get_rid(), std::get<0>(sd), std::get<3>(sd));
		if (std::get<4>(sd)) {
			PhysicsServer2D::body_set_shape_as_one_way_collision(rid, s.second, std::get<4>(sd), std::get<5>(sd), std::get<6>(sd));
		}
	}
	std::get<2>(sd).push_back(s);
	total_subshapes++;
}

int CollisionState2D::shape_owner_get_shape_count(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), 0);
	return std::get<2>(shapes[p_owner]).size();
}

Ref<Shape2D> CollisionState2D::shape_owner_get_shape(uint32_t p_owner, int p_shape) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), Ref<Shape2D>());
	ERR_FAIL_INDEX_V(p_shape, std::get<2>(shapes[p_owner]).size(), Ref<Shape2D>());
	return std::get<2>(shapes[p_owner])[p_shape].first;
}

int CollisionState2D::shape_owner_get_shape_index(uint32_t p_owner, int p_shape) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), -1);
	ERR_FAIL_INDEX_V(p_shape, std::get<2>(shapes[p_owner]).size(), -1);
	return std::get<2>(shapes[p_owner])[p_shape].second;
}

void CollisionState2D::shape_owner_remove_shape(uint32_t p_owner, int p_shape) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ERR_FAIL_INDEX(p_shape, std::get<2>(shapes[p_owner]).size());

	int index_to_remove = std::get<2>(shapes[p_owner])[p_shape].second;
	if (area) {
		PhysicsServer2D::area_remove_shape(rid, index_to_remove);
	} else {
		PhysicsServer2D::body_remove_shape(rid, index_to_remove);
	}

	std::get<2>(shapes[p_owner]).remove_at(p_shape);

	for (KeyValue<uint32_t, ShapeData> &E : shapes) {
		for (int i = 0; i < std::get<2>(E.value).size(); i++) {
			if (std::get<2>(E.value)[i].second > index_to_remove) {
				std::get<2>(E.value).write[i].second -= 1;
			}
		}
	}
	total_subshapes--;
}

void CollisionState2D::shape_owner_clear_shapes(uint32_t p_owner) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	while (shape_owner_get_shape_count(p_owner) > 0) {
		shape_owner_remove_shape(p_owner, 0);
	}
}

uint32_t CollisionState2D::shape_find_owner(int p_shape_index) const {
	ERR_FAIL_INDEX_V(p_shape_index, total_subshapes, UINT32_MAX);
	for (const KeyValue<uint32_t, ShapeData> &E : shapes) {
		for (int i = 0; i < std::get<2>(E.value).size(); i++) {
			if (std::get<2>(E.value)[i].second == p_shape_index) {
				return E.key;
			}
		}
	}
	ERR_FAIL_V_MSG(UINT32_MAX, "Can't find owner for shape index " + itos(p_shape_index) + ".");
}

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

Area2D::Area2D() {
	collision_state.init(true);
	set_notify_transform(true);
	set_monitoring(true);
	set_monitorable(true);
}

Area2D::~Area2D() {
	collision_state.free_rid();
}

void Area2D::_notification(int p_what) {
	collision_state.handle_notification(this, p_what);
	if (p_what == NOTIFICATION_EXIT_TREE || p_what == NOTIFICATION_DISABLED) {
		_clear_monitoring();
	}
}

void Area2D::set_gravity_space_override_mode(SpaceOverride p_mode) {
	gravity_space_override = p_mode;
}

Area2D::SpaceOverride Area2D::get_gravity_space_override_mode() const {
	return gravity_space_override;
}

void Area2D::set_gravity_is_point(bool p_enabled) {
	gravity_is_point = p_enabled;
}

bool Area2D::is_gravity_a_point() const {
	return gravity_is_point;
}

void Area2D::set_gravity_point_unit_distance(real_t p_scale) {
	gravity_point_unit_distance = p_scale;
}

real_t Area2D::get_gravity_point_unit_distance() const {
	return gravity_point_unit_distance;
}

void Area2D::set_gravity_point_center(const Vector2 &p_center) {
	gravity_vec = p_center;
}

const Vector2 &Area2D::get_gravity_point_center() const {
	return gravity_vec;
}

void Area2D::set_gravity_direction(const Vector2 &p_direction) {
	gravity_vec = p_direction;
}

const Vector2 &Area2D::get_gravity_direction() const {
	return gravity_vec;
}

void Area2D::set_gravity(real_t p_gravity) {
	gravity = p_gravity;
}

real_t Area2D::get_gravity() const {
	return gravity;
}

void Area2D::set_linear_damp_space_override_mode(SpaceOverride p_mode) {
	linear_damp_space_override = p_mode;
}

Area2D::SpaceOverride Area2D::get_linear_damp_space_override_mode() const {
	return linear_damp_space_override;
}

void Area2D::set_angular_damp_space_override_mode(SpaceOverride p_mode) {
	angular_damp_space_override = p_mode;
}

Area2D::SpaceOverride Area2D::get_angular_damp_space_override_mode() const {
	return angular_damp_space_override;
}

void Area2D::set_linear_damp(real_t p_linear_damp) {
	linear_damp = p_linear_damp;
}

real_t Area2D::get_linear_damp() const {
	return linear_damp;
}

void Area2D::set_angular_damp(real_t p_angular_damp) {
	angular_damp = p_angular_damp;
}

real_t Area2D::get_angular_damp() const {
	return angular_damp;
}

void Area2D::set_priority(int p_priority) {
	priority = p_priority;
}

int Area2D::get_priority() const {
	return priority;
}

void Area2D::set_monitoring(bool p_enable) {
	if (p_enable == monitoring) {
		return;
	}
	monitoring = p_enable;
	if (!monitoring) {
		_clear_monitoring();
	}
}

bool Area2D::is_monitoring() const {
	return monitoring;
}

void Area2D::set_monitorable(bool p_enable) {
	ERR_FAIL_COND_MSG(locked || (is_inside_tree() && PhysicsServer2D::is_flushing_queries()),
			"Function blocked during in/out signal. Use set_deferred(\"monitorable\", true/false).");
	if (p_enable == monitorable) {
		return;
	}
	monitorable = p_enable;
	PhysicsServer2D::area_set_monitorable(get_rid(), monitorable);
}

bool Area2D::is_monitorable() const {
	return monitorable;
}

bool Area2D::has_overlapping_bodies() const {
	return false;
}

bool Area2D::has_overlapping_areas() const {
	return false;
}

bool Area2D::overlaps_area(Node *rp_area) const {
	return false;
}

bool Area2D::overlaps_body(Node *rp_body) const {
	return false;
}

void Area2D::set_audio_bus_override(bool p_override) {
	audio_bus_override = p_override;
}

bool Area2D::is_overriding_audio_bus() const {
	return audio_bus_override;
}

void Area2D::set_audio_bus_name(const String &p_audio_bus) {
	audio_bus = p_audio_bus;
}

String Area2D::get_audio_bus_name() const {
	for (int i = 0; i < AudioServer::get_bus_count(); i++) {
		if (AudioServer::get_bus_name(i) == audio_bus) {
			return audio_bus;
		}
	}
	return SceneString(Master);
}

void Area2D::_clear_monitoring() {}

PackedStringArray Area2D::get_configuration_warnings() const {
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (!collision_state.has_any_shapes()) {
		warnings.push_back(RTR("This node has no shape, so it can't collide or interact with other objects.\nAdd inline shapes or a CollisionShape2D / CollisionPolygon2D child."));
	}
	return warnings;
}

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

void CollisionShape2D::_update_in_shape_owner(bool p_xform_only) {
	if (!collision_state) {
		return;
	}
	collision_state->shape_owner_set_transform(owner_id, get_transform());
	if (p_xform_only) {
		return;
	}
	collision_state->shape_owner_set_disabled(owner_id, disabled);
	collision_state->shape_owner_set_one_way_collision(owner_id, one_way_collision);
	collision_state->shape_owner_set_one_way_collision_margin(owner_id, one_way_collision_margin);
	collision_state->shape_owner_set_one_way_collision_direction(owner_id, one_way_collision_direction);
}

void CollisionShape2D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_PARENTED: {
			Node2D *parent_2d = dynamic_cast<Node2D *>(get_parent());
			collision_state = parent_2d ? parent_2d->get_collision_state_2d() : nullptr;
			if (collision_state) {
				owner_id = collision_state->create_shape_owner(this);
				if (shape.is_valid()) {
					collision_state->shape_owner_add_shape(owner_id, shape.ptr());
				}
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_ENTER_TREE: {
			if (collision_state) {
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_LOCAL_TRANSFORM_CHANGED: {
			if (collision_state) {
				_update_in_shape_owner(true);
			}
		} break;
		case NOTIFICATION_UNPARENTED: {
			if (collision_state) {
				collision_state->remove_shape_owner(owner_id);
			}
			owner_id = 0;
			collision_state = nullptr;
		} break;
	}
}

void CollisionShape2D::_shape_changed() {
	queue_redraw();
}

void CollisionShape2D::set_shape(const Ref<Shape2D> &p_shape) {
	if (shape == p_shape) {
		return;
	}
	shape = p_shape;
	queue_redraw();
	if (collision_state) {
		collision_state->shape_owner_clear_shapes(owner_id);
		if (shape.is_valid()) {
			collision_state->shape_owner_add_shape(owner_id, shape.ptr());
		}
		_update_in_shape_owner();
	}
	update_configuration_warnings();
}

Ref<Shape2D> CollisionShape2D::get_shape() const {
	return shape;
}

bool CollisionShape2D::_edit_is_selected_on_click(const Point2 &p_point, double p_tolerance) const {
	if (shape.is_null()) {
		return false;
	}
	return shape->_edit_is_selected_on_click(p_point, p_tolerance);
}

void CollisionShape2D::set_disabled(bool p_disabled) {
	disabled = p_disabled;
	queue_redraw();
	if (collision_state) {
		collision_state->shape_owner_set_disabled(owner_id, p_disabled);
	}
}

bool CollisionShape2D::is_disabled() const {
	return disabled;
}

void CollisionShape2D::set_one_way_collision(bool p_enable) {
	one_way_collision = p_enable;
	queue_redraw();
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision(owner_id, p_enable);
	}
}

bool CollisionShape2D::is_one_way_collision_enabled() const {
	return one_way_collision;
}

void CollisionShape2D::set_one_way_collision_margin(real_t p_margin) {
	one_way_collision_margin = p_margin;
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision_margin(owner_id, one_way_collision_margin);
	}
}

real_t CollisionShape2D::get_one_way_collision_margin() const {
	return one_way_collision_margin;
}

void CollisionShape2D::set_one_way_collision_direction(const Vector2 &p_direction) {
	one_way_collision_direction = p_direction;
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision_direction(owner_id, one_way_collision_direction);
	}
}

Vector2 CollisionShape2D::get_one_way_collision_direction() const {
	return one_way_collision_direction;
}

Color CollisionShape2D::_get_default_debug_color() const {
	return SceneTree::get_debug_collisions_color();
}

void CollisionShape2D::set_debug_color(const Color &p_color) {
	debug_color = p_color;
	queue_redraw();
}

Color CollisionShape2D::get_debug_color() const {
	return debug_color;
}

#ifdef DEBUG_ENABLED
bool CollisionShape2D::_property_can_revert(const String &p_name) const {
	return p_name == "debug_color";
}
#endif // DEBUG_ENABLED

CollisionShape2D::CollisionShape2D() {
	set_notify_local_transform(true);
	set_hide_clip_children(true);
	debug_color = _get_default_debug_color();
}

PackedStringArray CollisionShape2D::get_configuration_warnings() const {
	return PackedStringArray();
}

#include "servers/display/display_server.h"

class CollisionPolygon2D : public Node2D {
public:
	enum BuildMode {
		BUILD_SOLIDS,
		BUILD_SEGMENTS,
	};

protected:
	Rect2 aabb = Rect2(-10, -10, 20, 20);
	BuildMode build_mode = BUILD_SOLIDS;
	Vector<Point2> polygon;
	uint32_t owner_id = 0;
	CollisionState2D *collision_state = nullptr;
	bool disabled = false;
	bool one_way_collision = false;
	real_t one_way_collision_margin = 1.0f;
	Vector2 one_way_collision_direction = Vector2(0.0f, 1.0f);

	Vector<Vector<Vector2>> _decompose_in_convex();
	void _build_polygon();
	void _update_in_shape_owner(bool p_xform_only = false);
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CollisionPolygon2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
	virtual bool _edit_is_selected_on_click(const Point2 &p_point, double p_tolerance) const override;
#endif

	void set_build_mode(BuildMode p_mode);
	BuildMode get_build_mode() const;

	void set_polygon(const Vector<Point2> &p_polygon);
	Vector<Point2> get_polygon() const;

	PackedStringArray get_configuration_warnings() const override;

	void set_disabled(bool p_disabled);
	bool is_disabled() const;

	void set_one_way_collision(bool p_enable);
	bool is_one_way_collision_enabled() const;

	void set_one_way_collision_margin(real_t p_margin);
	real_t get_one_way_collision_margin() const;

	void set_one_way_collision_direction(const Vector2 &p_direction);
	Vector2 get_one_way_collision_direction() const;

	CollisionPolygon2D();
};

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void CollisionPolygon2D::_build_polygon() {
	if (!collision_state) {
		return;
	}
	collision_state->shape_owner_clear_shapes(owner_id);

	if (build_mode == BUILD_SOLIDS) {
		if (polygon.size() < 3) {
			return;
		}
		Vector<Vector<Vector2>> decomp = _decompose_in_convex();
		for (int i = 0; i < decomp.size(); i++) {
			Ref<Shape2D> convex = memnew(Shape2D(Shape2D::SHAPE_CONVEX_POLYGON));
			convex->set_points(decomp[i]);
			collision_state->shape_owner_add_shape(owner_id, convex.ptr());
		}
	} else {
		if (polygon.size() < 2) {
			return;
		}
		Ref<Shape2D> concave = memnew(Shape2D(Shape2D::SHAPE_CONCAVE_POLYGON));
		Vector<Vector2> segments;
		segments.resize(polygon.size() * 2);
		Vector2 *w = segments.ptrw();
		for (int i = 0; i < polygon.size(); i++) {
			w[(i << 1) + 0] = polygon[i];
			w[(i << 1) + 1] = polygon[(i + 1) % polygon.size()];
		}
		concave->set_segments(segments);
		collision_state->shape_owner_add_shape(owner_id, concave.ptr());
	}
}

Vector<Vector<Vector2>> CollisionPolygon2D::_decompose_in_convex() {
	return Geometry2D::decompose_polygon_in_convex(polygon);
}

void CollisionPolygon2D::_update_in_shape_owner(bool p_xform_only) {
	if (!collision_state) {
		return;
	}
	collision_state->shape_owner_set_transform(owner_id, get_transform());
	if (p_xform_only) {
		return;
	}
	collision_state->shape_owner_set_disabled(owner_id, disabled);
	collision_state->shape_owner_set_one_way_collision(owner_id, one_way_collision);
	collision_state->shape_owner_set_one_way_collision_margin(owner_id, one_way_collision_margin);
	collision_state->shape_owner_set_one_way_collision_direction(owner_id, one_way_collision_direction);
}

void CollisionPolygon2D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_PARENTED: {
			Node2D *parent_2d = dynamic_cast<Node2D *>(get_parent());
			collision_state = parent_2d ? parent_2d->get_collision_state_2d() : nullptr;
			if (collision_state) {
				owner_id = collision_state->create_shape_owner(this);
				_build_polygon();
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_ENTER_TREE: {
			if (collision_state) {
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_LOCAL_TRANSFORM_CHANGED: {
			if (collision_state) {
				_update_in_shape_owner(true);
			}
		} break;
		case NOTIFICATION_UNPARENTED: {
			if (collision_state) {
				collision_state->remove_shape_owner(owner_id);
			}
			owner_id = 0;
			collision_state = nullptr;
		} break;
	}
}

void CollisionPolygon2D::set_polygon(const Vector<Point2> &p_polygon) {
	polygon = p_polygon;
	if (collision_state) {
		_build_polygon();
		_update_in_shape_owner();
	}
	queue_redraw();
}

Vector<Point2> CollisionPolygon2D::get_polygon() const {
	return polygon;
}

void CollisionPolygon2D::set_build_mode(BuildMode p_mode) {
	ERR_FAIL_INDEX((int)p_mode, 2);
	build_mode = p_mode;
	if (collision_state) {
		_build_polygon();
		_update_in_shape_owner();
	}
	queue_redraw();
}

CollisionPolygon2D::BuildMode CollisionPolygon2D::get_build_mode() const {
	return build_mode;
}

#ifdef DEBUG_ENABLED
Rect2 CollisionPolygon2D::_edit_get_rect() const {
	return aabb;
}

bool CollisionPolygon2D::_edit_use_rect() const {
	return true;
}

bool CollisionPolygon2D::_edit_is_selected_on_click(const Vector2 &p_point, double p_tolerance) const {
	return false;
}
#endif

void CollisionPolygon2D::set_disabled(bool p_disabled) {
	disabled = p_disabled;
	queue_redraw();
	if (collision_state) {
		collision_state->shape_owner_set_disabled(owner_id, p_disabled);
	}
}

bool CollisionPolygon2D::is_disabled() const {
	return disabled;
}

void CollisionPolygon2D::set_one_way_collision(bool p_enable) {
	one_way_collision = p_enable;
	queue_redraw();
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision(owner_id, p_enable);
	}
}

bool CollisionPolygon2D::is_one_way_collision_enabled() const {
	return one_way_collision;
}

void CollisionPolygon2D::set_one_way_collision_margin(real_t p_margin) {
	one_way_collision_margin = p_margin;
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision_margin(owner_id, one_way_collision_margin);
	}
}

real_t CollisionPolygon2D::get_one_way_collision_margin() const {
	return one_way_collision_margin;
}

void CollisionPolygon2D::set_one_way_collision_direction(const Vector2 &p_direction) {
	one_way_collision_direction = p_direction;
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision_direction(owner_id, one_way_collision_direction);
	}
}

Vector2 CollisionPolygon2D::get_one_way_collision_direction() const {
	return one_way_collision_direction;
}

CollisionPolygon2D::CollisionPolygon2D() {
	set_notify_local_transform(true);
	set_hide_clip_children(true);
}

PackedStringArray CollisionPolygon2D::get_configuration_warnings() const {
	return PackedStringArray();
}

#include "servers/display/display_server.h"

class RayCast2D : public Node2D
{
	bool enabled = true;
	bool collided = false;
	RID against_rid;
	int against_shape = 0;
	Vector2 collision_point;
	Vector2 collision_normal;
	HashSet<RID> exclude;
	uint32_t collision_mask = 1;
	bool exclude_parent_body = true;

	Vector2 target_position = Vector2(0, 50);

	bool collide_with_areas = false;
	bool collide_with_bodies = true;

	bool hit_from_inside = false;

	void _draw_debug_shape();

protected:
	void _update_raycast_state();

public:
	void set_collide_with_areas(bool p_clip);
	bool is_collide_with_areas_enabled() const;

	void set_collide_with_bodies(bool p_clip);
	bool is_collide_with_bodies_enabled() const;

	void set_hit_from_inside(bool p_enable);
	bool is_hit_from_inside_enabled() const;

	void set_enabled(bool p_enabled);
	bool is_enabled() const;

	void set_target_position(const Vector2& p_point);
	Vector2 get_target_position() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_exclude_parent_body(bool p_exclude_parent_body);
	bool get_exclude_parent_body() const;

	void force_raycast_update();

	bool is_colliding() const;
	RID get_collider_rid() const;
	int get_collider_shape() const;
	Vector2 get_collision_point() const;
	Vector2 get_collision_normal() const;

	void add_exception_rid(const RID& p_rid);
	void add_exception(const Node2D* rp_node);
	void remove_exception_rid(const RID& p_rid);
	void remove_exception(const Node2D* rp_node);
	void clear_exceptions();

	RayCast2D();
};

#include "servers/display/display_server.h"

Vector2 RayCast2D::get_target_position() const { return target_position; }

void RayCast2D::set_collision_mask(uint32_t p_mask) { collision_mask = p_mask; }

uint32_t RayCast2D::get_collision_mask() const { return collision_mask; }

void RayCast2D::set_collision_mask_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = get_collision_mask();
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	}
	else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_collision_mask(mask);
}

bool RayCast2D::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

bool RayCast2D::is_colliding() const { return collided; }

RID RayCast2D::get_collider_rid() const { return against_rid; }

int RayCast2D::get_collider_shape() const { return against_shape; }

Vector2 RayCast2D::get_collision_point() const { return collision_point; }

Vector2 RayCast2D::get_collision_normal() const { return collision_normal; }

bool RayCast2D::is_enabled() const { return enabled; }

bool RayCast2D::get_exclude_parent_body() const { return exclude_parent_body; }

void RayCast2D::_draw_debug_shape()
{
	Color draw_col = collided ? Color(1.0, 0.01, 0) : SceneTree::get_debug_collisions_color();
	if (!enabled) {
		const float g = draw_col.get_v();
		draw_col.r = g;
		draw_col.g = g;
		draw_col.b = g;
	}

	// Draw an arrow indicating where the RayCast is pointing to
	const real_t max_arrow_size = 6;
	const real_t line_width = 1.4;
	bool no_line = target_position.length() < line_width;
	real_t arrow_size = CLAMP(target_position.length() * 2 / 3, line_width, max_arrow_size);

	if (no_line) {
		arrow_size = target_position.length();
	}
	else {
		draw_line(Vector2(), target_position - target_position.normalized() * arrow_size, draw_col,
			line_width);
	}

	Transform2D xf;
	xf.rotate(target_position.angle());
	xf.translate_local(Vector2(no_line ? 0 : target_position.length() - arrow_size, 0));

	Vector<Vector2> pts = {xf.xform(Vector2(arrow_size, 0)), xf.xform(Vector2(0, 0.5 * arrow_size)),
		xf.xform(Vector2(0, -0.5 * arrow_size))};

	Vector<Color> cols = {draw_col, draw_col, draw_col};

	draw_primitive(pts, cols, Vector<Vector2>());
}

void RayCast2D::force_raycast_update() { _update_raycast_state(); }

void RayCast2D::add_exception_rid(const RID& p_rid) { exclude.insert(p_rid); }

void RayCast2D::add_exception(const Node2D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState2D* cs = rp_node->get_collision_state_2d();
	ERR_FAIL_NULL(cs);
	add_exception_rid(cs->rid);
}

void RayCast2D::remove_exception_rid(const RID& p_rid) { exclude.erase(p_rid); }

void RayCast2D::remove_exception(const Node2D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState2D* cs = rp_node->get_collision_state_2d();
	ERR_FAIL_NULL(cs);
	remove_exception_rid(cs->rid);
}

void RayCast2D::set_collide_with_areas(bool p_enabled) { collide_with_areas = p_enabled; }

bool RayCast2D::is_collide_with_areas_enabled() const { return collide_with_areas; }

void RayCast2D::set_collide_with_bodies(bool p_enabled) { collide_with_bodies = p_enabled; }

bool RayCast2D::is_collide_with_bodies_enabled() const { return collide_with_bodies; }

void RayCast2D::set_hit_from_inside(bool p_enabled) { hit_from_inside = p_enabled; }

bool RayCast2D::is_hit_from_inside_enabled() const { return hit_from_inside; }

RayCast2D::RayCast2D() { set_hide_clip_children(true); }

void RayCast2D::_update_raycast_state() {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

class ShapeCast2D : public Node2D
{
	bool enabled = true;

	Ref<Shape2D> shape;
	RID shape_rid;
	Vector2 target_position = Vector2(0, 50);

	HashSet<RID> exclude;
	real_t margin = 0.0;
	uint32_t collision_mask = 1;
	bool exclude_parent_body = true;
	bool collide_with_areas = false;
	bool collide_with_bodies = true;

	// Result
	int max_results = 32;
	Vector<PS2DT::ShapeRestInfo> result;
	bool collided = false;
	real_t collision_safe_fraction = 1.0;
	real_t collision_unsafe_fraction = 1.0;

	void _shape_changed();

protected:
	void _update_shapecast_state();

public:
	void set_collide_with_areas(bool p_clip);
	bool is_collide_with_areas_enabled() const;

	void set_collide_with_bodies(bool p_clip);
	bool is_collide_with_bodies_enabled() const;

	void set_enabled(bool p_enabled);
	bool is_enabled() const;

	void set_shape(const Ref<Shape2D>& p_shape);
	Ref<Shape2D> get_shape() const;

	void set_target_position(const Vector2& p_point);
	Vector2 get_target_position() const;

	void set_margin(real_t p_margin);
	real_t get_margin() const;

	void set_max_results(int p_max_results);
	int get_max_results() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_exclude_parent_body(bool p_exclude_parent_body);
	bool get_exclude_parent_body() const;

	void force_shapecast_update();
	bool is_colliding() const;

	int get_collision_count() const;
	RID get_collider_rid(int p_idx) const;
	int get_collider_shape(int p_idx) const;
	Vector2 get_collision_point(int p_idx) const;
	Vector2 get_collision_normal(int p_idx) const;

	real_t get_closest_collision_safe_fraction() const;
	real_t get_closest_collision_unsafe_fraction() const;

	void add_exception_rid(const RID& p_rid);
	void add_exception(const Node2D* rp_node);
	void remove_exception(const Node2D* rp_node);
	void remove_exception_rid(const RID& p_rid);
	void clear_exceptions();

	PackedStringArray get_configuration_warnings() const override;

	ShapeCast2D();
};

Vector2 ShapeCast2D::get_target_position() const { return target_position; }

void ShapeCast2D::set_margin(real_t p_margin) { margin = p_margin; }

real_t ShapeCast2D::get_margin() const { return margin; }

void ShapeCast2D::set_max_results(int p_max_results) { max_results = p_max_results; }

int ShapeCast2D::get_max_results() const { return max_results; }

void ShapeCast2D::set_collision_mask(uint32_t p_mask) { collision_mask = p_mask; }

uint32_t ShapeCast2D::get_collision_mask() const { return collision_mask; }

void ShapeCast2D::set_collision_mask_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = get_collision_mask();
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	}
	else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_collision_mask(mask);
}

bool ShapeCast2D::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

int ShapeCast2D::get_collision_count() const { return result.size(); }

bool ShapeCast2D::is_colliding() const { return collided; }

RID ShapeCast2D::get_collider_rid(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), RID(), "No collider RID found.");
	return std::get<2>(result[p_idx]);
}

int ShapeCast2D::get_collider_shape(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), -1, "No collider shape found.");
	return std::get<3>(result[p_idx]);
}

Vector2 ShapeCast2D::get_collision_point(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), Vector2(), "No collision point found.");
	return std::get<0>(result[p_idx]);
}

Vector2 ShapeCast2D::get_collision_normal(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), Vector2(), "No collision normal found.");
	return std::get<1>(result[p_idx]);
}

real_t ShapeCast2D::get_closest_collision_safe_fraction() const { return collision_safe_fraction; }

real_t ShapeCast2D::get_closest_collision_unsafe_fraction() const
{
	return collision_unsafe_fraction;
}

bool ShapeCast2D::is_enabled() const { return enabled; }

Ref<Shape2D> ShapeCast2D::get_shape() const { return shape; }

bool ShapeCast2D::get_exclude_parent_body() const { return exclude_parent_body; }

void ShapeCast2D::force_shapecast_update() { _update_shapecast_state(); }

void ShapeCast2D::add_exception_rid(const RID& p_rid) { exclude.insert(p_rid); }

void ShapeCast2D::add_exception(const Node2D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState2D* cs = rp_node->get_collision_state_2d();
	ERR_FAIL_NULL(cs);
	add_exception_rid(cs->rid);
}

void ShapeCast2D::remove_exception_rid(const RID& p_rid) { exclude.erase(p_rid); }

void ShapeCast2D::remove_exception(const Node2D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState2D* cs = rp_node->get_collision_state_2d();
	ERR_FAIL_NULL(cs);
	remove_exception_rid(cs->rid);
}

void ShapeCast2D::clear_exceptions() { exclude.clear(); }

void ShapeCast2D::set_collide_with_areas(bool p_clip) { collide_with_areas = p_clip; }

bool ShapeCast2D::is_collide_with_areas_enabled() const { return collide_with_areas; }

void ShapeCast2D::set_collide_with_bodies(bool p_clip) { collide_with_bodies = p_clip; }

bool ShapeCast2D::is_collide_with_bodies_enabled() const { return collide_with_bodies; }

PackedStringArray ShapeCast2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (shape.is_null()) {
		warnings.push_back(
			RTR("This node cannot interact with other objects unless a Shape2D is assigned."));
	}
	return warnings;
}

ShapeCast2D::ShapeCast2D() { set_hide_clip_children(true); }

void ShapeCast2D::_update_shapecast_state() {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

class TouchScreenButton : public Node2D
{
public:
	enum VisibilityMode
	{
		VISIBILITY_ALWAYS,
		VISIBILITY_TOUCHSCREEN_ONLY
	};

private:
	Ref<Texture2D> texture_normal;
	Ref<Texture2D> texture_pressed;
	Ref<BitMap> bitmask;
	Ref<Shape2D> shape;
	bool shape_centered = true;
	bool shape_visible = true;

	Ref<Shape2D> unit_rect;

	String action;
	bool passby_press = false;
	int finger_pressed = -1;

	VisibilityMode visibility = VISIBILITY_ALWAYS;

	virtual void input(const InputEvent& p_event) override;

	bool _is_point_inside(const Point2& p_point);

	void _press(int p_finger_pressed);
	void _release(bool p_exiting_tree = false);

protected:

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void set_texture_normal(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture_normal() const;

	void set_texture_pressed(const Ref<Texture2D>& p_texture_pressed);
	Ref<Texture2D> get_texture_pressed() const;

	void set_bitmask(const Ref<BitMap>& p_bitmask);
	Ref<BitMap> get_bitmask() const;

	void set_shape(const Ref<Shape2D>& p_shape);
	Ref<Shape2D> get_shape() const;

	void set_shape_centered(bool p_shape_centered);
	bool is_shape_centered() const;

	void set_shape_visible(bool p_shape_visible);
	bool is_shape_visible() const;

	void set_action(const String& p_action);
	String get_action() const;

	void set_passby_press(bool p_enable);
	bool is_passby_press_enabled() const;

	void set_visibility_mode(VisibilityMode p_mode);
	VisibilityMode get_visibility_mode() const;

	bool is_pressed() const;

	virtual Rect2 get_anchorable_rect() const override;

	TouchScreenButton();
};

Ref<Texture2D> TouchScreenButton::get_texture_normal() const { return texture_normal; }

Ref<Texture2D> TouchScreenButton::get_texture_pressed() const { return texture_pressed; }

void TouchScreenButton::set_bitmask(const Ref<BitMap>& p_bitmask) { bitmask = p_bitmask; }

Ref<BitMap> TouchScreenButton::get_bitmask() const { return bitmask; }

Ref<Shape2D> TouchScreenButton::get_shape() const { return shape; }

bool TouchScreenButton::is_shape_visible() const { return shape_visible; }

bool TouchScreenButton::is_shape_centered() const { return shape_centered; }

bool TouchScreenButton::is_pressed() const { return finger_pressed != -1; }

void TouchScreenButton::set_action(const String& p_action) { action = p_action; }

String TouchScreenButton::get_action() const { return action; }

bool TouchScreenButton::_is_point_inside(const Point2& p_point)
{
	Point2 coord = (get_global_transform_with_canvas()).affine_inverse().xform(p_point);

	bool touched = false;
	bool check_rect = true;

	if (shape.is_valid()) {
		check_rect = false;

		Vector2 pos;
		if (shape_centered && texture_normal.is_valid()) {
			pos = texture_normal->get_size() * 0.5;
		}

		touched = shape->collide(Transform2D().translated_local(pos), unit_rect.ptr(),
			Transform2D(0, coord + Vector2(0.5, 0.5)));
	}

	if (bitmask.is_valid()) {
		check_rect = false;
		if (!touched && Rect2(Point2(), bitmask->get_size()).has_point(coord)) {
			if (bitmask->get_bitv(coord)) {
				touched = true;
			}
		}
	}

	if (!touched && check_rect) {
		if (texture_normal.is_valid()) {
			touched = Rect2(Size2(), texture_normal->get_size()).has_point(coord);
		}
	}

	return touched;
}

#ifdef DEBUG_ENABLED
Rect2 TouchScreenButton::_edit_get_rect() const
{
	if (texture_normal.is_null()) {
		return CanvasItem::_edit_get_rect();
	}

	return Rect2(Size2(), texture_normal->get_size());
}

bool TouchScreenButton::_edit_use_rect() const { return texture_normal.is_valid(); }
#endif // DEBUG_ENABLED

Rect2 TouchScreenButton::get_anchorable_rect() const
{
	if (texture_normal.is_null()) {
		return CanvasItem::get_anchorable_rect();
	}

	return Rect2(Size2(), texture_normal->get_size());
}

TouchScreenButton::VisibilityMode TouchScreenButton::get_visibility_mode() const
{
	return visibility;
}

void TouchScreenButton::set_passby_press(bool p_enable) { passby_press = p_enable; }

bool TouchScreenButton::is_passby_press_enabled() const { return passby_press; }

TouchScreenButton::TouchScreenButton()
{
	unit_rect = memnew(Shape2D(Shape2D::SHAPE_RECTANGLE));
	unit_rect->set_size(Vector2(1, 1));
}

void TouchScreenButton::input(const InputEvent& p_event) {}

#include "servers/display/display_server.h"

Joint2D::Joint2D(JointType p_type) :
		joint_type(p_type) {
	joint = PhysicsServer2D::joint_create();
	set_hide_clip_children(true);
}

Joint2D::~Joint2D() {
	ERR_FAIL_COND(!PhysicsServer2D::is_initialized());
	PhysicsServer2D::free_rid(joint);
}

void Joint2D::set_joint_type(JointType p_type) {
	if (joint_type == p_type) {
		return;
	}
	if (is_configured()) {
		_disconnect_signals();
	}
	_update_joint(true);
	joint_type = p_type;
	_update_joint();
	queue_redraw();
}

void Joint2D::set_node_a(const NodePath &p_node_a) {
	if (a == p_node_a) {
		return;
	}
	if (is_configured()) {
		_disconnect_signals();
	}
	a = p_node_a;
	_update_joint();
}

NodePath Joint2D::get_node_a() const {
	return a;
}

void Joint2D::set_node_b(const NodePath &p_node_b) {
	if (b == p_node_b) {
		return;
	}
	if (is_configured()) {
		_disconnect_signals();
	}
	b = p_node_b;
	_update_joint();
}

NodePath Joint2D::get_node_b() const {
	return b;
}

void Joint2D::_disconnect_signals() {}

void Joint2D::_update_joint(bool p_only_free) {
	warning = String();
	if (ba.is_valid() && bb.is_valid() && exclude_from_collision) {
		PhysicsServer2D::body_remove_collision_exception(ba, bb);
	}
	ba = RID();
	bb = RID();
	configured = false;

	if (p_only_free || !is_inside_tree()) {
		PhysicsServer2D::joint_clear(joint);
		update_configuration_warnings();
		return;
	}

	Node *node_a = a.is_empty() ? nullptr : get_node_or_null(a);
	Node *node_b = b.is_empty() ? nullptr : get_node_or_null(b);

	PhysicsBody2D *body_a = dynamic_cast<PhysicsBody2D *>(node_a);
	PhysicsBody2D *body_b = dynamic_cast<PhysicsBody2D *>(node_b);

	if (!body_a && body_b) {
		SWAP(body_a, body_b);
	}

	if (!body_a || (joint_type != JOINT_PIN && !body_b)) {
		PhysicsServer2D::joint_clear(joint);
		update_configuration_warnings();
		return;
	}

	_configure_joint(joint, body_a, body_b);
	PhysicsServer2D::joint_set_param(joint, PS2DE::JOINT_PARAM_BIAS, bias);

	ba = body_a->get_rid();
	bb = body_b ? body_b->get_rid() : RID();
	if (ba.is_valid() && bb.is_valid() && exclude_from_collision) {
		PhysicsServer2D::body_add_collision_exception(ba, bb);
	}
	configured = true;
	update_configuration_warnings();
}

void Joint2D::_configure_joint(RID p_joint, PhysicsBody2D *body_a, PhysicsBody2D *body_b) {
	switch (joint_type) {
		case JOINT_PIN: {
			PhysicsServer2D::joint_make_pin(p_joint, get_global_position(), body_a->get_rid(), body_b ? body_b->get_rid() : RID());
			PhysicsServer2D::pin_joint_set_param(p_joint, PS2DE::PIN_JOINT_SOFTNESS, softness);
			PhysicsServer2D::pin_joint_set_param(p_joint, PS2DE::PIN_JOINT_LIMIT_UPPER, angular_limit_upper);
			PhysicsServer2D::pin_joint_set_param(p_joint, PS2DE::PIN_JOINT_LIMIT_LOWER, angular_limit_lower);
			PhysicsServer2D::pin_joint_set_param(p_joint, PS2DE::PIN_JOINT_MOTOR_TARGET_VELOCITY, motor_target_velocity);
			PhysicsServer2D::pin_joint_set_flag(p_joint, PS2DE::PIN_JOINT_FLAG_MOTOR_ENABLED, motor_enabled);
			PhysicsServer2D::pin_joint_set_flag(p_joint, PS2DE::PIN_JOINT_FLAG_ANGULAR_LIMIT_ENABLED, angular_limit_enabled);
		} break;
		case JOINT_GROOVE: {
			Transform2D gt = get_global_transform();
			Vector2 groove_A1 = gt.get_origin();
			Vector2 groove_A2 = gt.xform(Vector2(0, length));
			Vector2 anchor_B = gt.xform(Vector2(0, initial_offset));
			PhysicsServer2D::joint_make_groove(p_joint, groove_A1, groove_A2, anchor_B, body_a->get_rid(), body_b->get_rid());
		} break;
		case JOINT_DAMPED_SPRING: {
			Transform2D gt = get_global_transform();
			Vector2 anchor_A = gt.get_origin();
			Vector2 anchor_B = gt.xform(Vector2(0, length));
			PhysicsServer2D::joint_make_damped_spring(p_joint, anchor_A, anchor_B, body_a->get_rid(), body_b->get_rid());
			if (rest_length) {
				PhysicsServer2D::damped_spring_joint_set_param(p_joint, PS2DE::DAMPED_SPRING_REST_LENGTH, rest_length);
			}
			PhysicsServer2D::damped_spring_joint_set_param(p_joint, PS2DE::DAMPED_SPRING_STIFFNESS, stiffness);
			PhysicsServer2D::damped_spring_joint_set_param(p_joint, PS2DE::DAMPED_SPRING_DAMPING, damping);
		} break;
	}
}

void Joint2D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_POST_ENTER_TREE: {
			if (is_configured()) {
				_disconnect_signals();
			}
			_update_joint();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			if (is_configured()) {
				_disconnect_signals();
			}
			_update_joint(true);
		} break;
		case NOTIFICATION_DRAW: {
			if (!is_inside_tree()) {
				break;
			}
			if (!Engine::is_editor_hint() && !SceneTree::is_debugging_collisions_hint()) {
				break;
			}
			if (joint_type == JOINT_PIN) {
				draw_line(Point2(-10, 0), Point2(+10, 0), Color(0.7, 0.6, 0.0, 0.5), 3);
				draw_line(Point2(0, -10), Point2(0, +10), Color(0.7, 0.6, 0.0, 0.5), 3);
			} else {
				draw_line(Point2(-10, 0), Point2(+10, 0), Color(0.7, 0.6, 0.0, 0.5), 3);
				draw_line(Point2(-10, length), Point2(+10, length), Color(0.7, 0.6, 0.0, 0.5), 3);
				draw_line(Point2(0, 0), Point2(0, length), Color(0.7, 0.6, 0.0, 0.5), 3);
				if (joint_type == JOINT_GROOVE) {
					draw_line(Point2(-10, initial_offset), Point2(+10, initial_offset), Color(0.8, 0.8, 0.9, 0.5), 5);
				}
			}
		} break;
	}
}

void Joint2D::set_bias(real_t p_bias) {
	bias = p_bias;
	if (joint.is_valid()) {
		PhysicsServer2D::joint_set_param(joint, PS2DE::JOINT_PARAM_BIAS, bias);
	}
}

real_t Joint2D::get_bias() const {
	return bias;
}

void Joint2D::set_exclude_nodes_from_collision(bool p_enable) {
	if (exclude_from_collision == p_enable) {
		return;
	}
	if (is_configured()) {
		_disconnect_signals();
	}
	_update_joint(true);
	exclude_from_collision = p_enable;
	_update_joint();
}

bool Joint2D::get_exclude_nodes_from_collision() const {
	return exclude_from_collision;
}

void Joint2D::set_softness(real_t p_softness) {
	softness = p_softness;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_param(joint, PS2DE::PIN_JOINT_SOFTNESS, p_softness);
	}
}

void Joint2D::set_angular_limit_lower(real_t p_angular_limit_lower) {
	angular_limit_lower = p_angular_limit_lower;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_param(joint, PS2DE::PIN_JOINT_LIMIT_LOWER, p_angular_limit_lower);
	}
}

void Joint2D::set_angular_limit_upper(real_t p_angular_limit_upper) {
	angular_limit_upper = p_angular_limit_upper;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_param(joint, PS2DE::PIN_JOINT_LIMIT_UPPER, p_angular_limit_upper);
	}
}

void Joint2D::set_motor_target_velocity(real_t p_motor_target_velocity) {
	motor_target_velocity = p_motor_target_velocity;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_param(joint, PS2DE::PIN_JOINT_MOTOR_TARGET_VELOCITY, p_motor_target_velocity);
	}
}

void Joint2D::set_motor_enabled(bool p_motor_enabled) {
	motor_enabled = p_motor_enabled;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_flag(joint, PS2DE::PIN_JOINT_FLAG_MOTOR_ENABLED, p_motor_enabled);
	}
}

void Joint2D::set_angular_limit_enabled(bool p_angular_limit_enabled) {
	angular_limit_enabled = p_angular_limit_enabled;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_flag(joint, PS2DE::PIN_JOINT_FLAG_ANGULAR_LIMIT_ENABLED, p_angular_limit_enabled);
	}
}

void Joint2D::set_length(real_t p_length) {
	length = p_length;
	queue_redraw();
	if (is_configured() && joint_type != JOINT_PIN) {
		_update_joint();
	}
}

void Joint2D::set_initial_offset(real_t p_initial_offset) {
	initial_offset = p_initial_offset;
	queue_redraw();
	if (is_configured() && joint_type == JOINT_GROOVE) {
		_update_joint();
	}
}

void Joint2D::set_rest_length(real_t p_rest_length) {
	rest_length = p_rest_length;
	if (is_configured() && joint_type == JOINT_DAMPED_SPRING) {
		PhysicsServer2D::damped_spring_joint_set_param(joint, PS2DE::DAMPED_SPRING_REST_LENGTH, p_rest_length ? p_rest_length : length);
	}
}

void Joint2D::set_stiffness(real_t p_stiffness) {
	stiffness = p_stiffness;
	if (is_configured() && joint_type == JOINT_DAMPED_SPRING) {
		PhysicsServer2D::damped_spring_joint_set_param(joint, PS2DE::DAMPED_SPRING_STIFFNESS, p_stiffness);
	}
}

void Joint2D::set_damping(real_t p_damping) {
	damping = p_damping;
	if (is_configured() && joint_type == JOINT_DAMPED_SPRING) {
		PhysicsServer2D::damped_spring_joint_set_param(joint, PS2DE::DAMPED_SPRING_DAMPING, p_damping);
	}
}

PackedStringArray Joint2D::get_configuration_warnings() const {
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (!warning.is_empty()) {
		warnings.push_back(warning);
	}
	return warnings;
}

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

RID Shape2D::_create_shape_rid(ShapeType p_type)
{
	switch (p_type) {
	case SHAPE_WORLD_BOUNDARY:
		return PhysicsServer2D::world_boundary_shape_create();
	case SHAPE_SEPARATION_RAY:
		return PhysicsServer2D::separation_ray_shape_create();
	case SHAPE_SEGMENT:
		return PhysicsServer2D::segment_shape_create();
	case SHAPE_CIRCLE:
		return PhysicsServer2D::circle_shape_create();
	case SHAPE_RECTANGLE:
		return PhysicsServer2D::rectangle_shape_create();
	case SHAPE_CAPSULE:
		return PhysicsServer2D::capsule_shape_create();
	case SHAPE_CONVEX_POLYGON:
		return PhysicsServer2D::convex_polygon_shape_create();
	case SHAPE_CONCAVE_POLYGON:
		return PhysicsServer2D::concave_polygon_shape_create();
	}
	return RID();
}

void physics_2d_sync_shape_params(RID p_shape, int p_type, const Vector2& p_normal,
	real_t p_distance, real_t p_length, bool p_slide_on_slope, const Vector2& p_a,
	const Vector2& p_b, real_t p_radius, real_t p_height, const Size2& p_size,
	const Vector<Vector2>& p_points, const Vector<Vector2>& p_segments);

void Shape2D::_update_shape()
{
	if (shape.is_valid() && PhysicsServer2D::is_initialized()) {
		physics_2d_sync_shape_params(shape, (int)shape_type, normal, distance, length,
			slide_on_slope, a, b, radius, height, size, points, segments);
	}
	emit_changed();
}

void Shape2D::set_shape_type(ShapeType p_type)
{
	if (shape_type == p_type) {
		return;
	}
	if (shape.is_valid() && PhysicsServer2D::is_initialized()) {
		PhysicsServer2D::free_rid(shape);
	}
	shape_type = p_type;
	shape = _create_shape_rid(shape_type);
	if (custom_bias != 0.0) {
		PhysicsServer2D::shape_set_custom_solver_bias(shape, custom_bias);
	}
	_update_shape();
}

RID Shape2D::get_rid() const { return shape; }

// World boundary

void Shape2D::set_normal(const Vector2& p_normal)
{
	ERR_FAIL_COND(p_normal.is_zero_approx());
	if (normal == p_normal) {
		return;
	}
	normal = p_normal;
	_update_shape();
}

Vector2 Shape2D::get_normal() const { return normal; }

void Shape2D::set_distance(real_t p_distance)
{
	if (distance == p_distance) {
		return;
	}
	distance = p_distance;
	_update_shape();
}

real_t Shape2D::get_distance() const { return distance; }

// Separation ray

void Shape2D::set_length(real_t p_length)
{
	if (length == p_length) {
		return;
	}
	length = p_length;
	_update_shape();
}

real_t Shape2D::get_length() const { return length; }

void Shape2D::set_slide_on_slope(bool p_active)
{
	if (slide_on_slope == p_active) {
		return;
	}
	slide_on_slope = p_active;
	_update_shape();
}

bool Shape2D::get_slide_on_slope() const { return slide_on_slope; }

// Segment

void Shape2D::set_a(const Vector2& p_a)
{
	if (a == p_a) {
		return;
	}
	a = p_a;
	_update_shape();
}

Vector2 Shape2D::get_a() const { return a; }

void Shape2D::set_b(const Vector2& p_b)
{
	if (b == p_b) {
		return;
	}
	b = p_b;
	_update_shape();
}

Vector2 Shape2D::get_b() const { return b; }

// Circle / Capsule

Vector<Vector2> Shape2D::_get_capsule_points() const
{
	Vector<Vector2> capsule_points;
	const real_t turn_step = Math::TAU / 24.0;
	for (int i = 0; i < 24; i++) {
		Vector2 ofs =
			Vector2(0, (i > 6 && i <= 18) ? -height * 0.5f + radius : height * 0.5f - radius);

		capsule_points.push_back(
			Vector2(Math::sin(i * turn_step), Math::cos(i * turn_step)) * radius + ofs);
		if (i == 6 || i == 18) {
			capsule_points.push_back(
				Vector2(Math::sin(i * turn_step), Math::cos(i * turn_step)) * radius - ofs);
		}
	}

	return capsule_points;
}

void Shape2D::set_radius(real_t p_radius)
{
	ERR_FAIL_COND_MSG(p_radius < 0.0f, "Shape2D radius cannot be negative.");
	if (radius == p_radius) {
		return;
	}
	radius = p_radius;
	if (shape_type == SHAPE_CAPSULE && height < radius * 2.0f) {
		height = radius * 2.0f;
	}
	_update_shape();
}

real_t Shape2D::get_radius() const { return radius; }

void Shape2D::set_height(real_t p_height)
{
	ERR_FAIL_COND_MSG(p_height < 0.0f, "Shape2D height cannot be negative.");
	if (height == p_height) {
		return;
	}
	height = p_height;
	if (shape_type == SHAPE_CAPSULE && radius > height * 0.5f) {
		radius = height * 0.5f;
	}
	_update_shape();
}

real_t Shape2D::get_height() const { return height; }

void Shape2D::set_mid_height(real_t p_mid_height)
{
	ERR_FAIL_COND_MSG(p_mid_height < 0.0f, "Shape2D mid-height cannot be negative.");
	height = p_mid_height + radius * 2.0f;
	_update_shape();
}

real_t Shape2D::get_mid_height() const { return height - radius * 2.0f; }

// Rectangle

void Shape2D::set_size(const Size2& p_size)
{
	ERR_FAIL_COND_MSG(p_size.x < 0 || p_size.y < 0, "Shape2D size cannot be negative.");
	if (size == p_size) {
		return;
	}
	size = p_size;
	_update_shape();
}

Size2 Shape2D::get_size() const { return size; }

// Convex polygon

void Shape2D::set_point_cloud(const Vector<Vector2>& p_points)
{
	Vector<Point2> hull = Geometry2D::convex_hull(p_points);
	ERR_FAIL_COND(hull.size() < 3);
	set_points(hull);
}

void Shape2D::set_points(const Vector<Vector2>& p_points)
{
	points = p_points;
	_update_shape();
}

Vector<Vector2> Shape2D::get_points() const { return points; }

// Concave polygon

void Shape2D::set_segments(const Vector<Vector2>& p_segments)
{
	segments = p_segments;
	_update_shape();
}

Vector<Vector2> Shape2D::get_segments() const { return segments; }

// Solver bias & collision

void Shape2D::set_custom_solver_bias(real_t p_bias)
{
	custom_bias = p_bias;
	PhysicsServer2D::shape_set_custom_solver_bias(shape, custom_bias);
}

real_t Shape2D::get_custom_solver_bias() const { return custom_bias; }

bool Shape2D::collide_with_motion(const Transform2D& p_local_xform, const Vector2& p_local_motion,
	Shape2D* rp_shape, const Transform2D& p_shape_xform,
	const Vector2& p_shape_motion)
{
	int r;
	return PhysicsServer2D::shape_collide(get_rid(), p_local_xform, p_local_motion,
		rp_shape->get_rid(), p_shape_xform, p_shape_motion, nullptr, 0, r);
}

bool Shape2D::collide(
	const Transform2D& p_local_xform, Shape2D* rp_shape, const Transform2D& p_shape_xform)
{
	int r;
	return PhysicsServer2D::shape_collide(get_rid(), p_local_xform, Vector2(),
		rp_shape->get_rid(), p_shape_xform, Vector2(), nullptr, 0, r);
}

PackedVector2Array Shape2D::collide_with_motion_and_get_contacts(const Transform2D& p_local_xform,
	const Vector2& p_local_motion, Shape2D* rp_shape, const Transform2D& p_shape_xform,
	const Vector2& p_shape_motion)
{
	const int max_contacts = 16;
	Vector2 result[max_contacts * 2];
	int contacts = 0;

	if (!PhysicsServer2D::shape_collide(get_rid(), p_local_xform, p_local_motion,
			rp_shape->get_rid(), p_shape_xform, p_shape_motion, result, max_contacts, contacts)) {
		return PackedVector2Array();
	}

	PackedVector2Array results;
	results.resize(contacts * 2);
	for (int i = 0; i < contacts * 2; i++) {
		results.write[i] = result[i];
	}

	return results;
}

PackedVector2Array Shape2D::collide_and_get_contacts(const Transform2D& p_local_xform,
	Shape2D* rp_shape, const Transform2D& p_shape_xform)
{
	const int max_contacts = 16;
	Vector2 result[max_contacts * 2];
	int contacts = 0;

	if (!PhysicsServer2D::shape_collide(get_rid(), p_local_xform, Vector2(),
			rp_shape->get_rid(), p_shape_xform, Vector2(), result, max_contacts, contacts)) {
		return PackedVector2Array();
	}

	PackedVector2Array results;
	results.resize(contacts * 2);
	for (int i = 0; i < contacts * 2; i++) {
		results.write[i] = result[i];
	}

	return results;
}

// Selection, drawing, bounds

bool Shape2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	switch (shape_type) {
	case SHAPE_WORLD_BOUNDARY: {
		const Vector2 shape_center = distance * normal;
		const Vector2 ortho_segment_a = shape_center - normal.orthogonal() * 100;
		const Vector2 ortho_segment_b = shape_center + normal.orthogonal() * 100;
		const Vector2 ortho_closest =
			Geometry2D::get_closest_point_to_segment(p_point, ortho_segment_a, ortho_segment_b);
		if (p_point.distance_to(ortho_closest) < p_tolerance) {
			return true;
		}
		const Vector2 normal_segment_a = shape_center;
		const Vector2 normal_segment_b = shape_center + normal * 30;
		const Vector2 normal_closest =
			Geometry2D::get_closest_point_to_segment(p_point, normal_segment_a, normal_segment_b);
		if (p_point.distance_to(normal_closest) < p_tolerance) {
			return true;
		}
		return false;
	}
	case SHAPE_SEGMENT: {
		Vector2 closest = Geometry2D::get_closest_point_to_segment(p_point, a, b);
		return p_point.distance_to(closest) < p_tolerance;
	}
	case SHAPE_CIRCLE: {
		return p_point.length() < radius + p_tolerance;
	}
	case SHAPE_CAPSULE: {
		return Geometry2D::is_point_in_polygon(p_point, _get_capsule_points());
	}
	case SHAPE_CONVEX_POLYGON: {
		return Geometry2D::is_point_in_polygon(p_point, points);
	}
	case SHAPE_CONCAVE_POLYGON: {
		int len = segments.size();
		if (len == 0 || (len % 2) == 1) {
			return false;
		}
		const Vector2* r = segments.ptr();
		for (int i = 0; i < len; i += 2) {
			Vector2 closest = Geometry2D::get_closest_point_to_segment(p_point, r[i], r[i + 1]);
			if (p_point.distance_to(closest) < p_tolerance) {
				return true;
			}
		}
		return false;
	}
	case SHAPE_SEPARATION_RAY:
	case SHAPE_RECTANGLE:
	default:
		return get_rect().has_point(p_point);
	}
}

void Shape2D::draw(const RID& p_to_rid, const Color& p_color)
{
	switch (shape_type) {
	case SHAPE_WORLD_BOUNDARY: {
		Vector2 point = distance * normal;
		real_t line_width = 3.0;

		PackedVector2Array line_points = {point - normal.orthogonal() * 100,
			point - normal.orthogonal() * 60, point + normal.orthogonal() * 60,
			point + normal.orthogonal() * 100};

		Color transparent_color = Color(p_color, 0);
		PackedColorArray line_colors = {transparent_color, p_color, p_color, transparent_color};

		Renderer::canvas_item_add_polyline(p_to_rid, line_points, line_colors, line_width);

		Color arrow_color = p_color.inverted();

		Transform2D xf;
		xf.rotate(normal.angle());

		Vector<Vector2> arrow_points = {
			xf.xform(Vector2(distance + line_width / 2, -2.5)),
			xf.xform(Vector2(distance + 20, -2.5)),
			xf.xform(Vector2(distance + 20, -10)),
			xf.xform(Vector2(distance + 40, 0)),
			xf.xform(Vector2(distance + 20, 10)),
			xf.xform(Vector2(distance + 20, 2.5)),
			xf.xform(Vector2(distance + line_width / 2, 2.5)),
		};

		Renderer::canvas_item_add_polyline(
			p_to_rid, arrow_points, {arrow_color}, line_width / 2);
	} break;

	case SHAPE_SEPARATION_RAY: {
		const Vector2 target_position = Vector2(0, length);

		const float max_arrow_size = 6;
		const float line_width = 1.4;
		bool no_line = target_position.length() < line_width;
		float arrow_size = CLAMP(target_position.length() * 2 / 3, line_width, max_arrow_size);

		if (no_line) {
			arrow_size = target_position.length();
		}
		else {
			Renderer::canvas_item_add_line(p_to_rid, Vector2(),
				target_position - target_position.normalized() * arrow_size, p_color, line_width);
		}

		Transform2D xf;
		xf.rotate(target_position.angle());
		xf.translate_local(Vector2(no_line ? 0 : target_position.length() - arrow_size, 0));

		Vector<Vector2> pts = {xf.xform(Vector2(arrow_size, 0)),
			xf.xform(Vector2(0, 0.5 * arrow_size)),
			xf.xform(Vector2(0, -0.5 * arrow_size))};

		Vector<Color> cols = {p_color, p_color, p_color};

		Renderer::canvas_item_add_primitive(p_to_rid, pts, cols, Vector<Point2>(), RID());
	} break;

	case SHAPE_SEGMENT: {
		Renderer::canvas_item_add_line(p_to_rid, a, b, p_color, 3);
	} break;

	case SHAPE_CIRCLE: {
		Vector<Vector2> circle_points;
		circle_points.resize(24);

		const real_t turn_step = Math::TAU / 24.0;
		for (int i = 0; i < 24; i++) {
			circle_points.write[i] =
				Vector2(Math::cos(i * turn_step), Math::sin(i * turn_step)) * radius;
		}

		Vector<Color> col = {p_color};
		Renderer::canvas_item_add_polygon(p_to_rid, circle_points, col);

		if (is_collision_outline_enabled()) {
			circle_points.push_back(circle_points[0]);
			col = {Color(p_color, 1.0)};
			Renderer::canvas_item_add_polyline(p_to_rid, circle_points, col);
		}
	} break;

	case SHAPE_RECTANGLE: {
		Renderer::canvas_item_add_rect(
			p_to_rid, Rect2(-size * 0.5, size), p_color);
		if (is_collision_outline_enabled()) {
			Vector<Vector2> stroke_points;
			stroke_points.resize(5);
			stroke_points.write[0] = -size * 0.5;
			stroke_points.write[1] = Vector2(size.x, -size.y) * 0.5;
			stroke_points.write[2] = size * 0.5;
			stroke_points.write[3] = Vector2(-size.x, size.y) * 0.5;
			stroke_points.write[4] = -size * 0.5;

			Vector<Color> stroke_colors = {Color(p_color, 1.0)};

			Renderer::canvas_item_add_polyline(
				p_to_rid, stroke_points, stroke_colors);
		}
	} break;

	case SHAPE_CAPSULE: {
		Vector<Vector2> capsule_points = _get_capsule_points();
		Vector<Color> col = {p_color};
		Renderer::canvas_item_add_polygon(p_to_rid, capsule_points, col);

		if (is_collision_outline_enabled()) {
			capsule_points.push_back(capsule_points[0]);
			col = {Color(p_color, 1.0f)};
			Renderer::canvas_item_add_polyline(p_to_rid, capsule_points, col);
		}
	} break;

	case SHAPE_CONVEX_POLYGON: {
		if (points.size() < 3) {
			return;
		}

		Vector<Color> col = {p_color};
		Renderer::canvas_item_add_polygon(p_to_rid, points, col);

		if (is_collision_outline_enabled()) {
			col = {Color(p_color, 1.0)};
			Renderer::canvas_item_add_polyline(p_to_rid, points, col);
			Renderer::canvas_item_add_line(
				p_to_rid, points[points.size() - 1], points[0], Color(p_color, 1.0));
		}
	} break;

	case SHAPE_CONCAVE_POLYGON: {
		int len = segments.size();
		if (len == 0 || (len % 2) == 1) {
			return;
		}

		const Vector2* r = segments.ptr();
		for (int i = 0; i < len; i += 2) {
			Renderer::canvas_item_add_line(
				p_to_rid, r[i], r[i + 1], p_color, 2);
		}
	} break;
	}
}

Rect2 Shape2D::get_rect() const
{
	switch (shape_type) {
	case SHAPE_WORLD_BOUNDARY: {
		Vector2 point = distance * normal;
		Vector2 l1[2] = {point - normal.orthogonal() * 100, point + normal.orthogonal() * 100};
		Vector2 l2[2] = {point, point + normal * 30};
		Rect2 rect;
		rect.position = l1[0];
		rect.expand_to(l1[1]);
		rect.expand_to(l2[0]);
		rect.expand_to(l2[1]);
		return rect;
	}
	case SHAPE_SEPARATION_RAY: {
		Rect2 rect;
		rect.position = Vector2();
		rect.expand_to(Vector2(0, length));
		rect = rect.grow(Math::SQRT12 * 4);
		return rect;
	}
	case SHAPE_SEGMENT: {
		Rect2 rect;
		rect.position = a;
		rect.expand_to(b);
		return rect;
	}
	case SHAPE_CIRCLE: {
		Rect2 rect;
		rect.position = -Point2(radius, radius);
		rect.size = Point2(radius, radius) * 2.0;
		return rect;
	}
	case SHAPE_RECTANGLE: {
		return Rect2(-size * 0.5, size);
	}
	case SHAPE_CAPSULE: {
		const Vector2 half_size = Vector2(radius, height * 0.5f);
		return Rect2(-half_size, half_size * 2.0f);
	}
	case SHAPE_CONVEX_POLYGON: {
		Rect2 rect;
		for (int i = 0; i < points.size(); i++) {
			if (i == 0) {
				rect.position = points[i];
			}
			else {
				rect.expand_to(points[i]);
			}
		}
		return rect;
	}
	case SHAPE_CONCAVE_POLYGON: {
		int len = segments.size();
		if (len == 0) {
			return Rect2();
		}
		Rect2 rect;
		const Vector2* r = segments.ptr();
		for (int i = 0; i < len; i++) {
			if (i == 0) {
				rect.position = r[i];
			}
			else {
				rect.expand_to(r[i]);
			}
		}
		return rect;
	}
	}
	return Rect2();
}

real_t Shape2D::get_enclosing_radius() const
{
	switch (shape_type) {
	case SHAPE_WORLD_BOUNDARY:
		return distance;
	case SHAPE_SEPARATION_RAY:
		return length;
	case SHAPE_SEGMENT:
		return (a + b).length();
	case SHAPE_CIRCLE:
		return radius;
	case SHAPE_RECTANGLE:
		return size.length() / 2;
	case SHAPE_CAPSULE:
		return height * 0.5f;
	case SHAPE_CONVEX_POLYGON: {
		real_t r = 0.0;
		for (int i = 0; i < points.size(); i++) {
			r = MAX(points[i].length_squared(), r);
		}
		return Math::sqrt(r);
	}
	case SHAPE_CONCAVE_POLYGON: {
		const Vector2* read = segments.ptr();
		real_t r = 0.0;
		for (int i = 0; i < segments.size(); i++) {
			r = MAX(read[i].length_squared(), r);
		}
		return Math::sqrt(r);
	}
	}
	return 0.0;
}

bool Shape2D::is_collision_outline_enabled()
{
	return GLOBAL_GET_CACHED(bool, "debug/shapes/collision/draw_2d_outlines");
}

Shape2D::Shape2D(ShapeType p_type) : shape_type(p_type)
{
	shape = _create_shape_rid(shape_type);
	_update_shape();
}

Shape2D::~Shape2D()
{
	ERR_FAIL_COND(!PhysicsServer2D::is_initialized());
	PhysicsServer2D::free_rid(shape);
}

#if !defined(NAVIGATION_2D_DISABLED)
#include "servers/display/display_server.h"

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void NavigationAgent2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_POST_ENTER_TREE: {
		// need to use POST_ENTER_TREE cause with normal ENTER_TREE not all required Nodes are
		// ready. cannot use READY as ready does not get called if Node is re-added to SceneTree
		set_agent_parent(get_parent());
		set_physics_process_internal(true);

		if (agent_parent && avoidance_enabled) {
			NavigationServer2D::agent_set_position(
				agent, agent_parent->get_global_position());
		}

#ifdef DEBUG_ENABLED
		if (NavigationServer2D::get_debug_enabled()) {
			debug_path_dirty = true;
		}
#endif // DEBUG_ENABLED

	} break;

	case NOTIFICATION_PARENTED: {
		if (is_inside_tree() && (get_parent() != agent_parent)) {
			// only react to PARENTED notifications when already inside_tree and parent changed,
			// e.g. users switch nodes around PARENTED notification fires also when Node is added in
			// scripts to a parent this would spam transforms fails and world fails while Node is
			// outside SceneTree when node gets reparented when joining the tree POST_ENTER_TREE
			// takes care of this
			set_agent_parent(get_parent());
			set_physics_process_internal(true);
		}
	} break;

	case NOTIFICATION_UNPARENTED: {
		// if agent has no parent no point in processing it until reparented
		set_agent_parent(nullptr);
		set_physics_process_internal(false);
	} break;

	case NOTIFICATION_EXIT_TREE: {
		set_agent_parent(nullptr);
		set_physics_process_internal(false);

#ifdef DEBUG_ENABLED
		if (debug_path_instance.is_valid()) {
			Renderer::canvas_item_set_visible(debug_path_instance, false);
		}
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_SUSPENDED:
	case NOTIFICATION_PAUSED: {
		if (agent_parent) {
			NavigationServer2D::agent_set_paused(
				get_rid(), !agent_parent->can_process());
		}
	} break;

	case NOTIFICATION_UNSUSPENDED: {
		if (SceneTree::is_paused()) {
			break;
		}
		[[fallthrough]];
	}

	case NOTIFICATION_UNPAUSED: {
		if (agent_parent) {
			NavigationServer2D::agent_set_paused(
				get_rid(), !agent_parent->can_process());
		}
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (agent_parent && avoidance_enabled) {
			NavigationServer2D::agent_set_position(
				agent, agent_parent->get_global_position());
		}
		if (agent_parent && target_position_submitted) {
			if (velocity_submitted) {
				velocity_submitted = false;
				if (avoidance_enabled) {
					NavigationServer2D::agent_set_velocity(agent, velocity);
				}
			}
			if (velocity_forced_submitted) {
				velocity_forced_submitted = false;
				if (avoidance_enabled) {
					NavigationServer2D::agent_set_velocity_forced(
						agent, velocity_forced);
				}
			}
		}
#ifdef DEBUG_ENABLED
		if (debug_path_dirty) {
			_update_debug_path();
		}
#endif // DEBUG_ENABLED
	} break;
	}
}

bool NavigationAgent2D::get_avoidance_enabled() const { return avoidance_enabled; }

void NavigationAgent2D::set_navigation_layers(uint32_t p_navigation_layers)
{
	if (navigation_layers == p_navigation_layers) {
		return;
	}

	navigation_layers = p_navigation_layers;

	if (target_position_submitted) {
		_request_repath();
	}
}

uint32_t NavigationAgent2D::get_navigation_layers() const { return navigation_layers; }

void NavigationAgent2D::set_navigation_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Navigation layer number must be between 1 and 32 inclusive.");
	uint32_t _navigation_layers = get_navigation_layers();
	if (p_value) {
		_navigation_layers |= 1 << (p_layer_number - 1);
	}
	else {
		_navigation_layers &= ~(1 << (p_layer_number - 1));
	}
	set_navigation_layers(_navigation_layers);
}

bool NavigationAgent2D::get_navigation_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Navigation layer number must be between 1 and 32 inclusive.");
	return get_navigation_layers() & (1 << (p_layer_number - 1));
}

void NavigationAgent2D::set_pathfinding_algorithm(
	const NavigationPathQueryParameters2D::PathfindingAlgorithm p_pathfinding_algorithm)
{
	if (pathfinding_algorithm == p_pathfinding_algorithm) {
		return;
	}

	pathfinding_algorithm = p_pathfinding_algorithm;

	navigation_query->set_pathfinding_algorithm(pathfinding_algorithm);
}

void NavigationAgent2D::set_path_postprocessing(
	const NavigationPathQueryParameters2D::PathPostProcessing p_path_postprocessing)
{
	if (path_postprocessing == p_path_postprocessing) {
		return;
	}

	path_postprocessing = p_path_postprocessing;

	navigation_query->set_path_postprocessing(path_postprocessing);
}

void NavigationAgent2D::set_simplify_path(bool p_enabled)
{
	simplify_path = p_enabled;
	navigation_query->set_simplify_path(simplify_path);
}

bool NavigationAgent2D::get_simplify_path() const { return simplify_path; }

void NavigationAgent2D::set_simplify_epsilon(real_t p_epsilon)
{
	simplify_epsilon = MAX(0.0, p_epsilon);
	navigation_query->set_simplify_epsilon(simplify_epsilon);
}

real_t NavigationAgent2D::get_simplify_epsilon() const { return simplify_epsilon; }

void NavigationAgent2D::set_path_return_max_length(float p_length)
{
	path_return_max_length = MAX(0.0, p_length);
	navigation_query->set_path_return_max_length(path_return_max_length);
}

float NavigationAgent2D::get_path_return_max_length() const { return path_return_max_length; }

void NavigationAgent2D::set_path_return_max_radius(float p_radius)
{
	path_return_max_radius = MAX(0.0, p_radius);
	navigation_query->set_path_return_max_radius(path_return_max_radius);
}

float NavigationAgent2D::get_path_return_max_radius() const { return path_return_max_radius; }

void NavigationAgent2D::set_path_search_max_polygons(int p_max_polygons)
{
	path_search_max_polygons = p_max_polygons;
	navigation_query->set_path_search_max_polygons(path_search_max_polygons);
}

int NavigationAgent2D::get_path_search_max_polygons() const { return path_search_max_polygons; }

void NavigationAgent2D::set_path_search_max_distance(float p_distance)
{
	path_search_max_distance = MAX(0.0, p_distance);
	navigation_query->set_path_search_max_distance(path_search_max_distance);
}

float NavigationAgent2D::get_path_search_max_distance() const { return path_search_max_distance; }

float NavigationAgent2D::get_path_length() const { return navigation_result->get_path_length(); }

void NavigationAgent2D::set_path_metadata_flags(uint32_t p_path_metadata_flags)
{
	if (path_metadata_flags == p_path_metadata_flags) {
		return;
	}

	path_metadata_flags = p_path_metadata_flags;
}

void NavigationAgent2D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}

	map_override = p_navigation_map;

	NavigationServer2D::agent_set_map(agent, map_override);
	if (target_position_submitted) {
		_request_repath();
	}
}

RID NavigationAgent2D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (agent_parent != nullptr) {
		return agent_parent->get_world_2d()->get_navigation_map();
	}
	return RID();
}

void NavigationAgent2D::set_path_desired_distance(real_t p_path_desired_distance)
{
	if (Math::is_equal_approx(path_desired_distance, p_path_desired_distance)) {
		return;
	}

	path_desired_distance = p_path_desired_distance;
}

void NavigationAgent2D::set_target_desired_distance(real_t p_target_desired_distance)
{
	if (Math::is_equal_approx(target_desired_distance, p_target_desired_distance)) {
		return;
	}

	target_desired_distance = p_target_desired_distance;
}

void NavigationAgent2D::set_radius(real_t p_radius)
{
	ERR_FAIL_COND_MSG(p_radius < 0.0, "Radius must be positive.");
	if (Math::is_equal_approx(radius, p_radius)) {
		return;
	}

	radius = p_radius;

	NavigationServer2D::agent_set_radius(agent, radius);
}

void NavigationAgent2D::set_neighbor_distance(real_t p_distance)
{
	if (Math::is_equal_approx(neighbor_distance, p_distance)) {
		return;
	}

	neighbor_distance = p_distance;

	NavigationServer2D::agent_set_neighbor_distance(agent, neighbor_distance);
}

void NavigationAgent2D::set_max_neighbors(int p_count)
{
	if (max_neighbors == p_count) {
		return;
	}

	max_neighbors = p_count;

	NavigationServer2D::agent_set_max_neighbors(agent, max_neighbors);
}

void NavigationAgent2D::set_time_horizon_agents(real_t p_time_horizon)
{
	ERR_FAIL_COND_MSG(p_time_horizon < 0.0, "Time horizon must be positive.");
	if (Math::is_equal_approx(time_horizon_agents, p_time_horizon)) {
		return;
	}
	time_horizon_agents = p_time_horizon;
	NavigationServer2D::agent_set_time_horizon_agents(agent, time_horizon_agents);
}

void NavigationAgent2D::set_time_horizon_obstacles(real_t p_time_horizon)
{
	ERR_FAIL_COND_MSG(p_time_horizon < 0.0, "Time horizon must be positive.");
	if (Math::is_equal_approx(time_horizon_obstacles, p_time_horizon)) {
		return;
	}
	time_horizon_obstacles = p_time_horizon;
	NavigationServer2D::agent_set_time_horizon_obstacles(
		agent, time_horizon_obstacles);
}

void NavigationAgent2D::set_max_speed(real_t p_max_speed)
{
	ERR_FAIL_COND_MSG(p_max_speed < 0.0, "Max speed must be positive.");
	if (Math::is_equal_approx(max_speed, p_max_speed)) {
		return;
	}
	max_speed = p_max_speed;

	NavigationServer2D::agent_set_max_speed(agent, max_speed);
}

void NavigationAgent2D::set_path_max_distance(real_t p_path_max_distance)
{
	if (Math::is_equal_approx(path_max_distance, p_path_max_distance)) {
		return;
	}

	path_max_distance = p_path_max_distance;
}

real_t NavigationAgent2D::get_path_max_distance() { return path_max_distance; }

void NavigationAgent2D::set_target_position(Vector2 p_position)
{
	// Intentionally not checking for equality of the parameter, as we want to update the path even
	// if the target position is the same in case the world changed. Revisit later when the
	// navigation server can update the path without requesting a new path.

	target_position = p_position;
	target_position_submitted = true;

	_request_repath();
}

Vector2 NavigationAgent2D::get_target_position() const { return target_position; }

Vector2 NavigationAgent2D::get_next_path_position()
{
	_update_navigation();

	const Vector<Vector2>& navigation_path = navigation_result->get_path();
	if (navigation_path.is_empty()) {
		ERR_FAIL_NULL_V_MSG(agent_parent, Vector2(), "The agent has no parent.");
		return agent_parent->get_global_position();
	}
	else {
		return navigation_path[navigation_path_index];
	}
}

real_t NavigationAgent2D::distance_to_target() const
{
	ERR_FAIL_NULL_V_MSG(agent_parent, 0.0, "The agent has no parent.");
	return agent_parent->get_global_position().distance_to(target_position);
}

bool NavigationAgent2D::is_target_reached() const { return target_reached; }

bool NavigationAgent2D::is_target_reachable()
{
	_update_navigation();
	return _is_target_reachable();
}

bool NavigationAgent2D::_is_target_reachable() const
{
	return target_desired_distance >= _get_final_position().distance_to(target_position);
}

bool NavigationAgent2D::is_navigation_finished()
{
	_update_navigation();
	return navigation_finished;
}

Vector2 NavigationAgent2D::get_final_position()
{
	_update_navigation();
	return _get_final_position();
}

Vector2 NavigationAgent2D::_get_final_position() const
{
	const Vector<Vector2>& navigation_path = navigation_result->get_path();
	if (navigation_path.is_empty()) {
		return Vector2();
	}
	return navigation_path[navigation_path.size() - 1];
}

void NavigationAgent2D::set_velocity_forced(Vector2 p_velocity)
{
	// Intentionally not checking for equality of the parameter.
	// We need to always submit the velocity to the navigation server, even when it is the same, in
	// order to run avoidance every frame. Revisit later when the navigation server can update
	// avoidance without users resubmitting the velocity.

	velocity_forced = p_velocity;
	velocity_forced_submitted = true;
}

void NavigationAgent2D::set_velocity(const Vector2 p_velocity)
{
	velocity = p_velocity;
	velocity_submitted = true;
}

void NavigationAgent2D::_advance_waypoints(const Vector2& p_origin)
{
	if (last_waypoint_reached) {
		return;
	}

	// Advance to the farthest possible waypoint.
	while (_is_within_waypoint_distance(p_origin)) {
		_trigger_waypoint_reached();

		if (_is_last_waypoint()) {
			last_waypoint_reached = true;
			break;
		}

		_move_to_next_waypoint();
	}
}

void NavigationAgent2D::_request_repath()
{
	navigation_result->reset();
	target_reached = false;
	navigation_finished = false;
	last_waypoint_reached = false;
}

bool NavigationAgent2D::_is_last_waypoint() const
{
	return navigation_path_index == navigation_result->get_path().size() - 1;
}

void NavigationAgent2D::_move_to_next_waypoint() { navigation_path_index += 1; }

bool NavigationAgent2D::_is_within_waypoint_distance(const Vector2& p_origin) const
{
	const Vector<Vector2>& navigation_path = navigation_result->get_path();
	return p_origin.distance_to(navigation_path[navigation_path_index]) < path_desired_distance;
}

bool NavigationAgent2D::_is_within_target_distance(const Vector2& p_origin) const
{
	return p_origin.distance_to(target_position) < target_desired_distance;
}

void NavigationAgent2D::_transition_to_navigation_finished()
{
	navigation_finished = true;
	target_position_submitted = false;

	if (avoidance_enabled) {
		NavigationServer2D::agent_set_position(
			agent, agent_parent->get_global_position());
		NavigationServer2D::agent_set_velocity(agent, Vector2(0.0, 0.0));
		NavigationServer2D::agent_set_velocity_forced(agent, Vector2(0.0, 0.0));
	}
}

void NavigationAgent2D::set_avoidance_layers(uint32_t p_layers)
{
	avoidance_layers = p_layers;
	NavigationServer2D::agent_set_avoidance_layers(get_rid(), avoidance_layers);
}

uint32_t NavigationAgent2D::get_avoidance_layers() const { return avoidance_layers; }

void NavigationAgent2D::set_avoidance_mask(uint32_t p_mask)
{
	avoidance_mask = p_mask;
	NavigationServer2D::agent_set_avoidance_mask(get_rid(), p_mask);
}

uint32_t NavigationAgent2D::get_avoidance_mask() const { return avoidance_mask; }

void NavigationAgent2D::set_avoidance_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Avoidance layer number must be between 1 and 32 inclusive.");
	uint32_t avoidance_layers_new = get_avoidance_layers();
	if (p_value) {
		avoidance_layers_new |= 1 << (p_layer_number - 1);
	}
	else {
		avoidance_layers_new &= ~(1 << (p_layer_number - 1));
	}
	set_avoidance_layers(avoidance_layers_new);
}

bool NavigationAgent2D::get_avoidance_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	return get_avoidance_layers() & (1 << (p_layer_number - 1));
}

void NavigationAgent2D::set_avoidance_mask_value(int p_mask_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_mask_number < 1, "Avoidance mask number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_mask_number > 32, "Avoidance mask number must be between 1 and 32 inclusive.");
	uint32_t mask = get_avoidance_mask();
	if (p_value) {
		mask |= 1 << (p_mask_number - 1);
	}
	else {
		mask &= ~(1 << (p_mask_number - 1));
	}
	set_avoidance_mask(mask);
}

bool NavigationAgent2D::get_avoidance_mask_value(int p_mask_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_mask_number < 1, false, "Avoidance mask number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_mask_number > 32, false, "Avoidance mask number must be between 1 and 32 inclusive.");
	return get_avoidance_mask() & (1 << (p_mask_number - 1));
}

void NavigationAgent2D::set_avoidance_priority(real_t p_priority)
{
	ERR_FAIL_COND_MSG(
		p_priority < 0.0, "Avoidance priority must be between 0.0 and 1.0 inclusive.");
	ERR_FAIL_COND_MSG(
		p_priority > 1.0, "Avoidance priority must be between 0.0 and 1.0 inclusive.");
	avoidance_priority = p_priority;
	NavigationServer2D::agent_set_avoidance_priority(get_rid(), p_priority);
}

real_t NavigationAgent2D::get_avoidance_priority() const { return avoidance_priority; }

////////DEBUG////////////////////////////////////////////////////////////

void NavigationAgent2D::set_debug_enabled(bool p_enabled)
{
#ifdef DEBUG_ENABLED
	if (debug_enabled == p_enabled) {
		return;
	}

	debug_enabled = p_enabled;
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

bool NavigationAgent2D::get_debug_enabled() const { return debug_enabled; }

void NavigationAgent2D::set_debug_use_custom(bool p_enabled)
{
#ifdef DEBUG_ENABLED
	if (debug_use_custom == p_enabled) {
		return;
	}

	debug_use_custom = p_enabled;
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

bool NavigationAgent2D::get_debug_use_custom() const { return debug_use_custom; }

void NavigationAgent2D::set_debug_path_custom_color(Color p_color)
{
#ifdef DEBUG_ENABLED
	if (debug_path_custom_color == p_color) {
		return;
	}

	debug_path_custom_color = p_color;
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

Color NavigationAgent2D::get_debug_path_custom_color() const { return debug_path_custom_color; }

void NavigationAgent2D::set_debug_path_custom_point_size(float p_point_size)
{
#ifdef DEBUG_ENABLED
	if (Math::is_equal_approx(debug_path_custom_point_size, p_point_size)) {
		return;
	}

	debug_path_custom_point_size = MAX(0.0, p_point_size);
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

float NavigationAgent2D::get_debug_path_custom_point_size() const
{
	return debug_path_custom_point_size;
}

void NavigationAgent2D::set_debug_path_custom_line_width(float p_line_width)
{
#ifdef DEBUG_ENABLED
	if (Math::is_equal_approx(debug_path_custom_line_width, p_line_width)) {
		return;
	}

	debug_path_custom_line_width = p_line_width;
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

float NavigationAgent2D::get_debug_path_custom_line_width() const
{
	return debug_path_custom_line_width;
}

#ifdef DEBUG_ENABLED
void NavigationAgent2D::_navigation_debug_changed() { debug_path_dirty = true; }

void NavigationAgent2D::_update_debug_path()
{
	if (!debug_path_dirty) {
		return;
	}
	debug_path_dirty = false;

	if (!debug_path_instance.is_valid()) {
		debug_path_instance = Renderer::canvas_item_create();
	}

	Renderer::canvas_item_clear(debug_path_instance);

	if (!(debug_enabled &&
			NavigationServer2D::get_debug_navigation_enable_agent_paths())) {
		return;
	}

	if (!(agent_parent && agent_parent->is_inside_tree())) {
		return;
	}

	Renderer::canvas_item_set_parent(
		debug_path_instance, agent_parent->get_canvas());
	Renderer::canvas_item_set_z_index(
		debug_path_instance, RSE::CANVAS_ITEM_Z_MAX - 1);
	Renderer::canvas_item_set_visible(
		debug_path_instance, agent_parent->is_visible_in_tree());

	const Vector<Vector2>& navigation_path = navigation_result->get_path();

	if (navigation_path.size() <= 1) {
		return;
	}

	Color debug_path_color =
		NavigationServer2D::get_debug_navigation_agent_path_color();
	if (debug_use_custom) {
		debug_path_color = debug_path_custom_color;
	}

	Vector<Color> debug_path_colors;
	debug_path_colors.resize(navigation_path.size());
	debug_path_colors.fill(debug_path_color);

	Renderer::canvas_item_add_polyline(debug_path_instance, navigation_path,
		debug_path_colors, debug_path_custom_line_width, false);

	if (debug_path_custom_point_size <= 0.0) {
		return;
	}

	float point_size =
		NavigationServer2D::get_debug_navigation_agent_path_point_size();
	float half_point_size = point_size * 0.5;

	if (debug_use_custom) {
		point_size = debug_path_custom_point_size;
		half_point_size = debug_path_custom_point_size * 0.5;
	}

	for (int i = 0; i < navigation_path.size(); i++) {
		const Vector2& vert = navigation_path[i];
		Rect2 path_point_rect =
			Rect2(vert.x - half_point_size, vert.y - half_point_size, point_size, point_size);
		Renderer::canvas_item_add_rect(
			debug_path_instance, path_point_rect, debug_path_color);
	}
}
#endif // DEBUG_ENABLED

void NavigationAgent2D::_update_navigation() {}

void NavigationAgent2D::set_agent_parent(Node*) {}

void NavigationAgent2D::_trigger_waypoint_reached() {}

void NavigationLink2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_link_enter_navigation_map();
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		_link_update_transform();
	} break;

	case NOTIFICATION_EXIT_TREE: {
		_link_exit_navigation_map();
	} break;
	case NOTIFICATION_DRAW: {
#ifdef DEBUG_ENABLED
		_update_debug_mesh();
#endif // DEBUG_ENABLED
	} break;
	}
}

#ifdef DEBUG_ENABLED
Rect2 NavigationLink2D::_edit_get_rect() const
{
	if (!is_inside_tree()) {
		return Rect2();
	}

	real_t radius = NavigationServer2D::map_get_link_connection_radius(
		get_world_2d()->get_navigation_map());

	Rect2 rect(get_start_position(), Size2());
	rect.expand_to(get_end_position());
	rect.grow_by(radius);
	return rect;
}

bool NavigationLink2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	Vector2 closest_point =
		Geometry2D::get_closest_point_to_segment(p_point, get_start_position(), get_end_position());
	return p_point.distance_to(closest_point) < p_tolerance;
}
#endif // DEBUG_ENABLED

RID NavigationLink2D::get_rid() const { return link; }

void NavigationLink2D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}

	map_override = p_navigation_map;

	NavigationServer2D::link_set_map(link, map_override);
}

RID NavigationLink2D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (is_inside_tree()) {
		return get_world_2d()->get_navigation_map();
	}
	return RID();
}

void NavigationLink2D::set_navigation_layers(uint32_t p_navigation_layers)
{
	if (navigation_layers == p_navigation_layers) {
		return;
	}

	navigation_layers = p_navigation_layers;

	NavigationServer2D::link_set_navigation_layers(link, navigation_layers);
}

void NavigationLink2D::set_navigation_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Navigation layer number must be between 1 and 32 inclusive.");

	uint32_t _navigation_layers = get_navigation_layers();

	if (p_value) {
		_navigation_layers |= 1 << (p_layer_number - 1);
	}
	else {
		_navigation_layers &= ~(1 << (p_layer_number - 1));
	}

	set_navigation_layers(_navigation_layers);
}

bool NavigationLink2D::get_navigation_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Navigation layer number must be between 1 and 32 inclusive.");

	return get_navigation_layers() & (1 << (p_layer_number - 1));
}

void NavigationLink2D::set_global_start_position(Vector2 p_position)
{
	if (is_inside_tree()) {
		set_start_position(to_local(p_position));
	}
	else {
		set_start_position(p_position);
	}
}

Vector2 NavigationLink2D::get_global_start_position() const
{
	if (is_inside_tree()) {
		return to_global(start_position);
	}
	else {
		return start_position;
	}
}

void NavigationLink2D::set_global_end_position(Vector2 p_position)
{
	if (is_inside_tree()) {
		set_end_position(to_local(p_position));
	}
	else {
		set_end_position(p_position);
	}
}

Vector2 NavigationLink2D::get_global_end_position() const
{
	if (is_inside_tree()) {
		return to_global(end_position);
	}
	else {
		return end_position;
	}
}

void NavigationLink2D::set_enter_cost(real_t p_enter_cost)
{
	ERR_FAIL_COND_MSG(p_enter_cost < 0.0, "The enter_cost must be positive.");
	if (Math::is_equal_approx(enter_cost, p_enter_cost)) {
		return;
	}

	enter_cost = p_enter_cost;

	NavigationServer2D::link_set_enter_cost(link, enter_cost);
}

void NavigationLink2D::set_travel_cost(real_t p_travel_cost)
{
	ERR_FAIL_COND_MSG(p_travel_cost < 0.0, "The travel_cost must be positive.");
	if (Math::is_equal_approx(travel_cost, p_travel_cost)) {
		return;
	}

	travel_cost = p_travel_cost;

	NavigationServer2D::link_set_travel_cost(link, travel_cost);
}

PackedStringArray NavigationLink2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (start_position.is_equal_approx(end_position)) {
		warnings.push_back(RTR("NavigationLink2D start position should be different than the end "
							   "position to be useful."));
	}

	return warnings;
}

void NavigationLink2D::_link_exit_navigation_map()
{
	NavigationServer2D::link_set_map(link, RID());
}

#ifdef DEBUG_ENABLED
void NavigationLink2D::_update_debug_mesh()
{
	if (!is_inside_tree()) {
		return;
	}

	if (!Engine::is_editor_hint() &&
		!NavigationServer2D::get_debug_enabled()) {
		return;
	}

	Color color;
	if (enabled) {
		color = NavigationServer2D::get_debug_navigation_link_connection_color();
	}
	else {
		color = NavigationServer2D::get_debug_navigation_link_connection_disabled_color();
	}

	real_t radius = NavigationServer2D::map_get_link_connection_radius(
		get_world_2d()->get_navigation_map());

	draw_line(get_start_position(), get_end_position(), color);
	draw_arc(get_start_position(), radius, 0, Math::TAU, 10, color);
	draw_arc(get_end_position(), radius, 0, Math::TAU, 10, color);

	const Vector2 link_segment = end_position - start_position;
	const float arror_len = 5.0;

	{
		Vector2 anchor = start_position + (link_segment * 0.75);
		Vector2 direction = start_position.direction_to(end_position);
		Vector2 arrow_dir = -direction.orthogonal();
		draw_line(anchor, anchor + (arrow_dir - direction) * arror_len, color);

		arrow_dir = direction.orthogonal();
		draw_line(anchor, anchor + (arrow_dir - direction) * arror_len, color);
	}

	if (is_bidirectional()) {
		Vector2 anchor = start_position + (link_segment * 0.25);
		Vector2 direction = end_position.direction_to(start_position);
		Vector2 arrow_dir = -direction.orthogonal();
		draw_line(anchor, anchor + (arrow_dir - direction) * arror_len, color);

		arrow_dir = direction.orthogonal();
		draw_line(anchor, anchor + (arrow_dir - direction) * arror_len, color);
	}
}
#endif // DEBUG_ENABLED

NavigationLink2D::NavigationLink2D()
{
	link = NavigationServer2D::link_create();

	NavigationServer2D::link_set_enter_cost(link, enter_cost);
	NavigationServer2D::link_set_travel_cost(link, travel_cost);
	NavigationServer2D::link_set_navigation_layers(link, navigation_layers);
	NavigationServer2D::link_set_bidirectional(link, bidirectional);
	NavigationServer2D::link_set_enabled(link, enabled);

	set_notify_transform(true);
	set_hide_clip_children(true);
}

NavigationLink2D::~NavigationLink2D()
{
	ERR_FAIL_COND(!NavigationServer2D::is_initialized());
	NavigationServer2D::free_rid(link);
	link = RID();
}

void NavigationLink2D::set_start_position(Vector2) {}

void NavigationLink2D::set_end_position(Vector2) {}

void NavigationLink2D::_link_update_transform() {}

void NavigationLink2D::_link_enter_navigation_map() {}

RID NavigationObstacle2D::_navmesh_source_geometry_parser;

void NavigationObstacle2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_POST_ENTER_TREE: {
		if (map_override.is_valid()) {
			_update_map(map_override);
		}
		else if (is_inside_tree()) {
			_update_map(get_world_2d()->get_navigation_map());
		}
		else {
			_update_map(RID());
		}
		previous_transform = get_global_transform();
		// need to trigger map controlled agent assignment somehow for the fake_agent since
		// obstacles use no callback like regular agents
		NavigationServer2D::obstacle_set_avoidance_enabled(
			obstacle, avoidance_enabled);
		_update_transform();
		set_physics_process_internal(true);
#ifdef DEBUG_ENABLED
		Renderer::canvas_item_set_parent(
			debug_canvas_item, get_world_2d()->get_canvas());
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_EXIT_TREE: {
		set_physics_process_internal(false);
		_update_map(RID());
#ifdef DEBUG_ENABLED
		Renderer::canvas_item_set_parent(debug_canvas_item, RID());
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_SUSPENDED:
	case NOTIFICATION_PAUSED: {
		if (!can_process()) {
			map_before_pause = map_current;
			_update_map(RID());
		}
		else if (can_process() && !(map_before_pause == RID())) {
			_update_map(map_before_pause);
			map_before_pause = RID();
		}
		NavigationServer2D::obstacle_set_paused(obstacle, !can_process());
	} break;

	case NOTIFICATION_UNSUSPENDED: {
		if (SceneTree::is_paused()) {
			break;
		}
		[[fallthrough]];
	}

	case NOTIFICATION_UNPAUSED: {
		if (!can_process()) {
			map_before_pause = map_current;
			_update_map(RID());
		}
		else if (can_process() && !(map_before_pause == RID())) {
			_update_map(map_before_pause);
			map_before_pause = RID();
		}
		NavigationServer2D::obstacle_set_paused(obstacle, !can_process());
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
#ifdef DEBUG_ENABLED
		Renderer::canvas_item_set_visible(debug_canvas_item, is_visible_in_tree());
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (is_inside_tree()) {
			_update_transform();

			if (velocity_submitted) {
				velocity_submitted = false;
				// only update if there is a noticeable change, else the rvo agent preferred
				// velocity stays the same
				if (!previous_velocity.is_equal_approx(velocity)) {
					NavigationServer2D::obstacle_set_velocity(obstacle, velocity);
				}
				previous_velocity = velocity;
			}
		}
	} break;

	case NOTIFICATION_DRAW: {
#ifdef DEBUG_ENABLED
		if (is_inside_tree()) {
			bool is_debug_enabled = false;
			if (Engine::is_editor_hint()) {
				is_debug_enabled = true;
			}
			else if (NavigationServer2D::get_debug_enabled() &&
					   NavigationServer2D::get_debug_avoidance_enabled()) {
				is_debug_enabled = true;
			}

			if (is_debug_enabled) {
				Renderer::canvas_item_clear(debug_canvas_item);
				Renderer::canvas_item_set_transform(debug_canvas_item, Transform2D());
				_update_fake_agent_radius_debug();
				_update_static_obstacle_debug();
			}
		}
#endif // DEBUG_ENABLED
	} break;
	}
}

NavigationObstacle2D::NavigationObstacle2D()
{
	obstacle = NavigationServer2D::obstacle_create();

	NavigationServer2D::obstacle_set_radius(obstacle, radius);
	NavigationServer2D::obstacle_set_vertices(obstacle, vertices);
	NavigationServer2D::obstacle_set_avoidance_layers(obstacle, avoidance_layers);
	NavigationServer2D::obstacle_set_avoidance_enabled(
		obstacle, avoidance_enabled);

#ifdef DEBUG_ENABLED
	debug_canvas_item = Renderer::canvas_item_create();
	debug_mesh_rid = Renderer::mesh_create();
#endif // DEBUG_ENABLED
}

NavigationObstacle2D::~NavigationObstacle2D()
{
	ERR_FAIL_COND(!NavigationServer2D::is_initialized());

	NavigationServer2D::free_rid(obstacle);
	obstacle = RID();

#ifdef DEBUG_ENABLED
	if (debug_mesh_rid.is_valid()) {
		Renderer::free_rid(debug_mesh_rid);
		debug_mesh_rid = RID();
	}
	if (debug_canvas_item.is_valid()) {
		Renderer::free_rid(debug_canvas_item);
		debug_canvas_item = RID();
	}
#endif // DEBUG_ENABLED
}

void NavigationObstacle2D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}
	map_override = p_navigation_map;
	_update_map(map_override);
}

RID NavigationObstacle2D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (is_inside_tree()) {
		return get_world_2d()->get_navigation_map();
	}
	return RID();
}

void NavigationObstacle2D::set_avoidance_layers(uint32_t p_layers)
{
	if (avoidance_layers == p_layers) {
		return;
	}
	avoidance_layers = p_layers;
	NavigationServer2D::obstacle_set_avoidance_layers(obstacle, avoidance_layers);
}

uint32_t NavigationObstacle2D::get_avoidance_layers() const { return avoidance_layers; }

void NavigationObstacle2D::set_avoidance_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Avoidance layer number must be between 1 and 32 inclusive.");
	uint32_t avoidance_layers_new = get_avoidance_layers();
	if (p_value) {
		avoidance_layers_new |= 1 << (p_layer_number - 1);
	}
	else {
		avoidance_layers_new &= ~(1 << (p_layer_number - 1));
	}
	set_avoidance_layers(avoidance_layers_new);
}

bool NavigationObstacle2D::get_avoidance_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	return get_avoidance_layers() & (1 << (p_layer_number - 1));
}

bool NavigationObstacle2D::get_avoidance_enabled() const { return avoidance_enabled; }

void NavigationObstacle2D::set_velocity(const Vector2 p_velocity)
{
	velocity = p_velocity;
	velocity_submitted = true;
}

void NavigationObstacle2D::set_affect_navigation_mesh(bool p_enabled)
{
	affect_navigation_mesh = p_enabled;
}

bool NavigationObstacle2D::get_affect_navigation_mesh() const { return affect_navigation_mesh; }

void NavigationObstacle2D::set_carve_navigation_mesh(bool p_enabled)
{
	carve_navigation_mesh = p_enabled;
}

bool NavigationObstacle2D::get_carve_navigation_mesh() const { return carve_navigation_mesh; }

PackedStringArray NavigationObstacle2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	const Vector2 global_scale = get_global_scale();
	if (global_scale.x < 0.001 || global_scale.y < 0.001) {
		warnings.push_back(RTR("NavigationObstacle2D does not support negative or zero scaling."));
	}

	if (radius > 0.0 && !get_global_transform().is_conformal()) {
		warnings.push_back(
			RTR("The agent radius can only be scaled uniformly. The largest value along the two "
				"axes of the global scale will be used to scale the radius. This value may change "
				"in unexpected ways when the node is rotated."));
	}

	if (radius > 0.0 && get_global_skew() != 0.0) {
		warnings.push_back(RTR("Skew has no effect on the agent radius."));
	}

	return warnings;
}

void NavigationObstacle2D::_update_map(RID p_map)
{
	map_current = p_map;
	NavigationServer2D::obstacle_set_map(obstacle, p_map);
}

#ifdef DEBUG_ENABLED
void NavigationObstacle2D::_update_fake_agent_radius_debug()
{
	if (radius > 0.0 && NavigationServer2D::get_debug_navigation_avoidance_enable_obstacles_radius()) {
		Color debug_radius_color = NavigationServer2D::get_debug_navigation_avoidance_obstacles_radius_color();
		// Prevent non-positive scaling.
		const Vector2 safe_scale = get_global_scale().abs().maxf(0.001);
		// Agent radius is a scalar value and does not support non-uniform scaling, choose the
		// largest axis.
		const float scaling_max_value = safe_scale[safe_scale.max_axis_index()];
		Renderer::canvas_item_add_circle(debug_canvas_item, get_global_position(),
			scaling_max_value * radius, debug_radius_color);
	}
}
#endif // DEBUG_ENABLED

void NavigationObstacle2D::_update_transform() {}

#ifdef DEBUG_ENABLED
void NavigationObstacle2D::_update_static_obstacle_debug() {}
#endif // DEBUG_ENABLED

RID NavigationRegion2D::get_rid() const { return region; }

bool NavigationRegion2D::is_enabled() const { return enabled; }

void NavigationRegion2D::set_use_edge_connections(bool p_enabled)
{
	if (use_edge_connections == p_enabled) {
		return;
	}

	use_edge_connections = p_enabled;

	NavigationServer2D::region_set_use_edge_connections(
		region, use_edge_connections);
}

bool NavigationRegion2D::get_use_edge_connections() const { return use_edge_connections; }

void NavigationRegion2D::set_navigation_layers(uint32_t p_navigation_layers)
{
	if (navigation_layers == p_navigation_layers) {
		return;
	}

	navigation_layers = p_navigation_layers;

	NavigationServer2D::region_set_navigation_layers(region, navigation_layers);
}

uint32_t NavigationRegion2D::get_navigation_layers() const { return navigation_layers; }

void NavigationRegion2D::set_navigation_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Navigation layer number must be between 1 and 32 inclusive.");

	uint32_t _navigation_layers = get_navigation_layers();

	if (p_value) {
		_navigation_layers |= 1 << (p_layer_number - 1);
	}
	else {
		_navigation_layers &= ~(1 << (p_layer_number - 1));
	}

	set_navigation_layers(_navigation_layers);
}

bool NavigationRegion2D::get_navigation_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Navigation layer number must be between 1 and 32 inclusive.");

	return get_navigation_layers() & (1 << (p_layer_number - 1));
}

void NavigationRegion2D::set_enter_cost(real_t p_enter_cost)
{
	ERR_FAIL_COND_MSG(p_enter_cost < 0.0, "The enter_cost must be positive.");
	if (Math::is_equal_approx(enter_cost, p_enter_cost)) {
		return;
	}

	enter_cost = p_enter_cost;

	NavigationServer2D::region_set_enter_cost(region, enter_cost);
}

real_t NavigationRegion2D::get_enter_cost() const { return enter_cost; }

void NavigationRegion2D::set_travel_cost(real_t p_travel_cost)
{
	ERR_FAIL_COND_MSG(p_travel_cost < 0.0, "The travel_cost must be positive.");
	if (Math::is_equal_approx(travel_cost, p_travel_cost)) {
		return;
	}

	travel_cost = p_travel_cost;

	NavigationServer2D::region_set_travel_cost(region, travel_cost);
}

real_t NavigationRegion2D::get_travel_cost() const { return travel_cost; }

RID NavigationRegion2D::get_region_rid() const { return get_rid(); }

#ifdef DEBUG_ENABLED
Rect2 NavigationRegion2D::_edit_get_rect() const
{
	return navigation_polygon.is_valid() ? navigation_polygon->_edit_get_rect() : Rect2();
}

bool NavigationRegion2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	return navigation_polygon.is_valid()
			   ? navigation_polygon->_edit_is_selected_on_click(p_point, p_tolerance)
			   : false;
}
#endif // DEBUG_ENABLED

void NavigationRegion2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_region_enter_navigation_map();
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		_region_update_transform();
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
#ifdef DEBUG_ENABLED
		_set_debug_visible(is_visible_in_tree());
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_EXIT_TREE: {
		_region_exit_navigation_map();
#ifdef DEBUG_ENABLED
		_set_debug_visible(false);
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_DRAW: {
#ifdef DEBUG_ENABLED
		if (is_inside_tree() &&
			(Engine::is_editor_hint() ||
				(NavigationServer2D::get_debug_enabled() &&
					NavigationServer2D::get_debug_navigation_enabled())) &&
			navigation_polygon.is_valid()) {
			_update_debug_mesh();
			_update_debug_edge_connections_mesh();
			_update_debug_baking_rect();
		}
#endif // DEBUG_ENABLED
	} break;
	}
}

Ref<NavigationPolygon> NavigationRegion2D::get_navigation_polygon() const
{
	return navigation_polygon;
}

void NavigationRegion2D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}

	map_override = p_navigation_map;

	NavigationServer2D::region_set_map(region, map_override);
}

RID NavigationRegion2D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (is_inside_tree()) {
		return get_world_2d()->get_navigation_map();
	}
	return RID();
}

PackedStringArray NavigationRegion2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (is_visible_in_tree() && is_inside_tree()) {
		if (navigation_polygon.is_null()) {
			warnings.push_back(RTR("A NavigationPolygon resource must be set or created for this "
								   "node to work. Please set a property or draw a polygon."));
		}
	}

	return warnings;
}

void NavigationRegion2D::_region_exit_navigation_map()
{
	NavigationServer2D::region_set_map(region, RID());
}

#ifdef DEBUG_ENABLED
void NavigationRegion2D::_update_debug_edge_connections_mesh()
{
	bool enable_edge_connections =
		use_edge_connections && NavigationServer2D::get_debug_navigation_enable_edge_connections() &&
		NavigationServer2D::map_get_use_edge_connections(get_world_2d()->get_navigation_map());

	if (enable_edge_connections) {
		Color debug_edge_connection_color = NavigationServer2D::get_debug_navigation_edge_connection_color();
		// Draw the region edge connections.
		Transform2D xform = get_global_transform();
		real_t radius =
			NavigationServer2D::map_get_edge_connection_margin(get_world_2d()->get_navigation_map()) / 2.0;
		for (int i = 0; i < NavigationServer2D::region_get_connections_count(region); i++) {
			// Two main points
			Vector2 a = NavigationServer2D::region_get_connection_pathway_start(region, i);
			a = xform.affine_inverse().xform(a);
			Vector2 b = NavigationServer2D::region_get_connection_pathway_end(region, i);
			b = xform.affine_inverse().xform(b);
			draw_line(a, b, debug_edge_connection_color);

			// Draw a circle to illustrate the margins.
			real_t angle = a.angle_to_point(b);
			draw_arc(a, radius, angle + Math::PI / 2.0, angle - Math::PI / 2.0 + Math::TAU, 10,
				debug_edge_connection_color);
			draw_arc(b, radius, angle - Math::PI / 2.0, angle + Math::PI / 2.0, 10,
				debug_edge_connection_color);
		}
	}
}
#endif // DEBUG_ENABLED

#ifdef DEBUG_ENABLED
void NavigationRegion2D::_update_debug_baking_rect()
{
	Rect2 baking_rect = get_navigation_polygon()->get_baking_rect();
	if (baking_rect.has_area()) {
		Vector2 baking_rect_offset = get_navigation_polygon()->get_baking_rect_offset();
		Rect2 debug_baking_rect = Rect2(baking_rect.position.x + baking_rect_offset.x,
			baking_rect.position.y + baking_rect_offset.y, baking_rect.size.x, baking_rect.size.y);
		Color debug_baking_rect_color = Color(0.8, 0.5, 0.7, 0.1);
		draw_rect(debug_baking_rect, debug_baking_rect_color);
	}
}
#endif // DEBUG_ENABLED

#ifdef DEBUG_ENABLED
void NavigationRegion2D::_set_debug_visible(bool p_visible)
{
	ERR_FAIL_NULL(Renderer::data);
	if (debug_instance_rid.is_valid()) {
		Renderer::canvas_item_set_visible(debug_instance_rid, p_visible);
	}
}
#endif // DEBUG_ENABLED

void NavigationRegion2D::_update_bounds()
{
	if (navigation_polygon.is_null()) {
		bounds = Rect2();
		return;
	}

	const Vector<Vector2>& vertices = navigation_polygon->get_vertices();
	if (vertices.is_empty()) {
		bounds = Rect2();
		return;
	}

	const Transform2D gt = is_inside_tree() ? get_global_transform() : get_transform();

	Rect2 new_bounds;
	new_bounds.position = gt.xform(vertices[0]);

	for (const Vector2& vertex : vertices) {
		new_bounds.expand_to(gt.xform(vertex));
	}
	bounds = new_bounds;
}

#ifdef DEBUG_ENABLED
void NavigationRegion2D::_update_debug_mesh() {}
#endif // DEBUG_ENABLED

void NavigationRegion2D::set_navigation_polygon(Ref<NavigationPolygon> const&) {}

void NavigationRegion2D::_region_update_transform() {}

void NavigationRegion2D::_region_enter_navigation_map() {}

NavigationRegion2D::NavigationRegion2D()
{
	set_notify_transform(true);
}

NavigationAgent2D::NavigationAgent2D() {}
NavigationAgent2D::~NavigationAgent2D() {}
PackedStringArray NavigationAgent2D::get_configuration_warnings() const { return PackedStringArray(); }

NavigationRegion2D::~NavigationRegion2D()
{
	if (NavigationServer2D::is_initialized() && region.is_valid()) {
		NavigationServer2D::free_rid(region);
		region = RID();
	}
#ifdef DEBUG_ENABLED
	if (Renderer::data) {
		if (debug_instance_rid.is_valid()) {
			Renderer::free_rid(debug_instance_rid);
			debug_instance_rid = RID();
		}
		if (debug_mesh_rid.is_valid()) {
			Renderer::free_rid(debug_mesh_rid);
			debug_mesh_rid = RID();
		}
	}
#endif // DEBUG_ENABLED
}

#include <thirdparty/misc/polypartition.h>
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

NavigationPolygon::NavigationPolygon() :
		cell_size(NavigationDefaults2D::NAV_MESH_CELL_SIZE) {
}

#ifdef DEBUG_ENABLED
Rect2 NavigationPolygon::_edit_get_rect() const
{
	RWLockRead read_lock(rwlock);
	if (rect_cache_dirty) {
		item_rect = Rect2();
		bool first = true;

		for (int i = 0; i < outlines.size(); i++) {
			const Vector<Vector2>& outline = outlines[i];
			const int outline_size = outline.size();
			if (outline_size < 3) {
				continue;
			}
			const Vector2* p = outline.ptr();
			for (int j = 0; j < outline_size; j++) {
				if (first) {
					item_rect = Rect2(p[j], Vector2(0, 0));
					first = false;
				}
				else {
					item_rect.expand_to(p[j]);
				}
			}
		}

		rect_cache_dirty = false;
	}
	return item_rect;
}

#endif // DEBUG_ENABLED

void NavigationPolygon::set_vertices(const Vector<Vector2>& p_vertices)
{
	RWLockWrite write_lock(rwlock);
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
	vertices = p_vertices;
	rect_cache_dirty = true;
}

const Vector<Vector2>& NavigationPolygon::get_vertices() const
{
	RWLockRead read_lock(rwlock);
	return vertices;
}

void NavigationPolygon::add_polygon(const Vector<int>& p_polygon)
{
	RWLockWrite write_lock(rwlock);
	polygons.push_back(p_polygon);
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

void NavigationPolygon::add_outline_at_index(const Vector<Vector2>& p_outline, int p_index)
{
	RWLockWrite write_lock(rwlock);
	outlines.insert(p_index, p_outline);
	rect_cache_dirty = true;
}

int NavigationPolygon::get_polygon_count() const
{
	RWLockRead read_lock(rwlock);
	return polygons.size();
}

Vector<int> NavigationPolygon::get_polygon(int p_idx)
{
	RWLockRead read_lock(rwlock);
	ERR_FAIL_INDEX_V(p_idx, polygons.size(), Vector<int>());
	return polygons[p_idx];
}

void NavigationPolygon::clear_polygons()
{
	RWLockWrite write_lock(rwlock);
	polygons.clear();
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

void NavigationPolygon::clear()
{
	RWLockWrite write_lock(rwlock);
	polygons.clear();
	vertices.clear();
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

void NavigationPolygon::set_data(
	const Vector<Vector2>& p_vertices, const Vector<Vector<int>>& p_polygons)
{
	RWLockWrite write_lock(rwlock);
	vertices = p_vertices;
	polygons = p_polygons;
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

void NavigationPolygon::set_data(const Vector<Vector2>& p_vertices,
	const Vector<Vector<int>>& p_polygons, const Vector<Vector<Vector2>>& p_outlines)
{
	RWLockWrite write_lock(rwlock);
	vertices = p_vertices;
	polygons = p_polygons;
	outlines = p_outlines;
	rect_cache_dirty = true;
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

void NavigationPolygon::get_data(Vector<Vector2>& r_vertices, Vector<Vector<int>>& r_polygons)
{
	RWLockRead read_lock(rwlock);
	r_vertices = vertices;
	r_polygons = polygons;
}

void NavigationPolygon::get_data(Vector<Vector2>& r_vertices, Vector<Vector<int>>& r_polygons,
	Vector<Vector<Vector2>>& r_outlines)
{
	RWLockRead read_lock(rwlock);
	r_vertices = vertices;
	r_polygons = polygons;
	r_outlines = outlines;
}

Ref<NavigationMesh> NavigationPolygon::get_navigation_mesh()
{
	MutexLock lock(navigation_mesh_generation);

	if (navigation_mesh.is_null()) {
		navigation_mesh.instantiate();
		Vector<Vector3> verts;
		Vector<Vector<int>> polys;
		{
			verts.resize(get_vertices().size());
			Vector3* w = verts.ptrw();

			const Vector2* r = get_vertices().ptr();

			for (int i(0); i < get_vertices().size(); i++) {
				w[i] = Vector3(r[i].x, 0.0, r[i].y);
			}
		}

		for (int i(0); i < get_polygon_count(); i++) {
			polys.push_back(get_polygon(i));
		}

		navigation_mesh->set_data(verts, polys);
		navigation_mesh->set_cell_size(
			cell_size); // Needed to not fail the cell size check on the server
	}

	return navigation_mesh;
}

void NavigationPolygon::set_outlines(const Vector<Vector<Vector2>>& p_outlines)
{
	RWLockWrite write_lock(rwlock);
	outlines = p_outlines;
	rect_cache_dirty = true;
}

Vector<Vector<Vector2>> NavigationPolygon::get_outlines() const
{
	RWLockRead read_lock(rwlock);
	return outlines;
}

void NavigationPolygon::set_polygons(const Vector<Vector<int>>& p_polygons)
{
	RWLockWrite write_lock(rwlock);
	polygons = p_polygons;
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

Vector<Vector<int>> NavigationPolygon::get_polygons() const
{
	RWLockRead read_lock(rwlock);
	return polygons;
}

void NavigationPolygon::add_outline(const Vector<Vector2>& p_outline)
{
	RWLockWrite write_lock(rwlock);
	outlines.push_back(p_outline);
	rect_cache_dirty = true;
}

int NavigationPolygon::get_outline_count() const
{
	RWLockRead read_lock(rwlock);
	return outlines.size();
}

void NavigationPolygon::set_outline(int p_idx, const Vector<Vector2>& p_outline)
{
	RWLockWrite write_lock(rwlock);
	ERR_FAIL_INDEX(p_idx, outlines.size());
	outlines.write[p_idx] = p_outline;
	rect_cache_dirty = true;
}

void NavigationPolygon::remove_outline(int p_idx)
{
	RWLockWrite write_lock(rwlock);
	ERR_FAIL_INDEX(p_idx, outlines.size());
	outlines.remove_at(p_idx);
	rect_cache_dirty = true;
}

Vector<Vector2> NavigationPolygon::get_outline(int p_idx) const
{
	RWLockRead read_lock(rwlock);
	ERR_FAIL_INDEX_V(p_idx, outlines.size(), Vector<Vector2>());
	return outlines[p_idx];
}

void NavigationPolygon::clear_outlines()
{
	RWLockWrite write_lock(rwlock);
	outlines.clear();
	rect_cache_dirty = true;
}

#ifndef DISABLE_DEPRECATED
void NavigationPolygon::make_polygons_from_outlines()
{
	RWLockWrite write_lock(rwlock);
	WARN_PRINT("Function make_polygons_from_outlines() is deprecated."
			   "\nUse NavigationServer2D.parse_source_geometry_data() and "
			   "NavigationServer2D.bake_from_source_geometry_data() instead.");

	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
	List<TPPLPoly> in_poly, out_poly;

	Vector2 outside_point(-1e10, -1e10);

	for (int i = 0; i < outlines.size(); i++) {
		Vector<Vector2> ol = outlines[i];
		int olsize = ol.size();
		if (olsize < 3) {
			continue;
		}
		const Vector2* r = ol.ptr();
		for (int j = 0; j < olsize; j++) {
			outside_point = outside_point.max(r[j]);
		}
	}

	outside_point += Vector2(0.7239784, 0.819238); // avoid precision issues

	for (int i = 0; i < outlines.size(); i++) {
		Vector<Vector2> ol = outlines[i];
		int olsize = ol.size();
		if (olsize < 3) {
			continue;
		}
		const Vector2* r = ol.ptr();

		int interscount = 0;
		// test if this is an outer outline
		for (int k = 0; k < outlines.size(); k++) {
			if (i == k) {
				continue; // no self intersect
			}

			Vector<Vector2> ol2 = outlines[k];
			int olsize2 = ol2.size();
			if (olsize2 < 3) {
				continue;
			}
			const Vector2* r2 = ol2.ptr();

			for (int l = 0; l < olsize2; l++) {
				if (Geometry2D::segment_intersects_segment(
						r[0], outside_point, r2[l], r2[(l + 1) % olsize2], nullptr)) {
					interscount++;
				}
			}
		}

		bool outer = (interscount % 2) == 0;

		TPPLPoly tp;
		tp.Init(olsize);
		for (int j = 0; j < olsize; j++) {
			tp[j] = r[j];
		}

		if (outer) {
			tp.SetOrientation(TPPL_ORIENTATION_CCW);
		}
		else {
			tp.SetOrientation(TPPL_ORIENTATION_CW);
			tp.SetHole(true);
		}

		in_poly.push_back(tp);
	}

	TPPLPartition tpart;
	if (tpart.ConvexPartition_HM(&in_poly, &out_poly) == 0) { // failed!
		ERR_PRINT("NavigationPolygon: Convex partition failed! Failed to convert outlines to a "
				  "valid NavigationPolygon."
				  "\nNavigationPolygon outlines can not overlap vertices or edges inside same "
				  "outline or with other outlines or have any intersections."
				  "\nAdd the outmost and largest outline first. To add holes inside this outline "
				  "add the smaller outlines with same winding order.");
		return;
	}

	polygons.clear();
	vertices.clear();

	HashMap<Vector2, int> points;
	for (const TPPLPoly& tp : out_poly) {
		Vector<int> p;

		for (int64_t i = 0; i < tp.GetNumPoints(); i++) {
			HashMap<Vector2, int>::Iterator E = points.find(tp[i]);
			if (!E) {
				E = points.insert(tp[i], vertices.size());
				vertices.push_back(tp[i]);
			}
			p.push_back(E->value);
		}

		polygons.push_back(p);
	}

	emit_changed();
}
#endif // DISABLE_DEPRECATED

void NavigationPolygon::set_cell_size(real_t p_cell_size)
{
	cell_size = p_cell_size;
	get_navigation_mesh()->set_cell_size(cell_size);
}

real_t NavigationPolygon::get_cell_size() const { return cell_size; }

void NavigationPolygon::set_border_size(real_t p_value)
{
	ERR_FAIL_COND(p_value < 0.0);
	border_size = p_value;
}

real_t NavigationPolygon::get_border_size() const { return border_size; }

void NavigationPolygon::set_sample_partition_type(SamplePartitionType p_value)
{
	ERR_FAIL_INDEX(p_value, SAMPLE_PARTITION_MAX);
	partition_type = p_value;
}

NavigationPolygon::SamplePartitionType NavigationPolygon::get_sample_partition_type() const
{
	return partition_type;
}

NavigationPolygon::ParsedGeometryType NavigationPolygon::get_parsed_geometry_type() const
{
	return parsed_geometry_type;
}

void NavigationPolygon::set_parsed_collision_mask(uint32_t p_mask)
{
	parsed_collision_mask = p_mask;
}

uint32_t NavigationPolygon::get_parsed_collision_mask() const { return parsed_collision_mask; }

void NavigationPolygon::set_parsed_collision_mask_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = get_parsed_collision_mask();
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	}
	else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_parsed_collision_mask(mask);
}

bool NavigationPolygon::get_parsed_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_parsed_collision_mask() & (1 << (p_layer_number - 1));
}

NavigationPolygon::SourceGeometryMode NavigationPolygon::get_source_geometry_mode() const
{
	return source_geometry_mode;
}

void NavigationPolygon::set_source_geometry_group_name(const String& p_group_name)
{
	source_geometry_group_name = p_group_name;
}

String NavigationPolygon::get_source_geometry_group_name() const
{
	return source_geometry_group_name;
}

void NavigationPolygon::set_agent_radius(real_t p_value)
{
	ERR_FAIL_COND(p_value < 0);
	agent_radius = p_value;
}

real_t NavigationPolygon::get_agent_radius() const { return agent_radius; }

void NavigationPolygon::set_baking_rect(const Rect2& p_rect)
{
	baking_rect = p_rect;
	emit_changed();
}

Rect2 NavigationPolygon::get_baking_rect() const { return baking_rect; }

void NavigationPolygon::set_baking_rect_offset(const Vector2& p_rect_offset)
{
	baking_rect_offset = p_rect_offset;
	emit_changed();
}

Vector2 NavigationPolygon::get_baking_rect_offset() const { return baking_rect_offset; }

bool NavigationPolygon::_edit_is_selected_on_click(Vector2 const&, double) const { return false; }

// --- navigation_mesh_source_geometry_data_2d.cpp ---

#include "servers/display/display_server.h"

void NavigationMeshSourceGeometryData2D::clear()
{
	RWLockWrite write_lock(geometry_rwlock);
	traversable_outlines.clear();
	obstruction_outlines.clear();
	_projected_obstructions.clear();
	bounds_dirty = true;
}

bool NavigationMeshSourceGeometryData2D::has_data()
{
	RWLockRead read_lock(geometry_rwlock);
	return traversable_outlines.size();
}

void NavigationMeshSourceGeometryData2D::clear_projected_obstructions()
{
	RWLockWrite write_lock(geometry_rwlock);
	_projected_obstructions.clear();
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData2D::_set_traversable_outlines(
	const Vector<Vector<Vector2>>& p_traversable_outlines)
{
	RWLockWrite write_lock(geometry_rwlock);
	traversable_outlines = p_traversable_outlines;
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData2D::_set_obstruction_outlines(
	const Vector<Vector<Vector2>>& p_obstruction_outlines)
{
	RWLockWrite write_lock(geometry_rwlock);
	obstruction_outlines = p_obstruction_outlines;
	bounds_dirty = true;
}

const Vector<Vector<Vector2>>& NavigationMeshSourceGeometryData2D::_get_traversable_outlines() const
{
	RWLockRead read_lock(geometry_rwlock);
	return traversable_outlines;
}

const Vector<Vector<Vector2>>& NavigationMeshSourceGeometryData2D::_get_obstruction_outlines() const
{
	RWLockRead read_lock(geometry_rwlock);
	return obstruction_outlines;
}

void NavigationMeshSourceGeometryData2D::_add_traversable_outline(
	const Vector<Vector2>& p_shape_outline)
{
	if (p_shape_outline.size() > 1) {
		RWLockWrite write_lock(geometry_rwlock);
		traversable_outlines.push_back(p_shape_outline);
		bounds_dirty = true;
	}
}

void NavigationMeshSourceGeometryData2D::_add_obstruction_outline(
	const Vector<Vector2>& p_shape_outline)
{
	if (p_shape_outline.size() > 1) {
		RWLockWrite write_lock(geometry_rwlock);
		obstruction_outlines.push_back(p_shape_outline);
		bounds_dirty = true;
	}
}

void NavigationMeshSourceGeometryData2D::add_traversable_outline(
	const PackedVector2Array& p_shape_outline)
{
	if (p_shape_outline.size() > 1) {
		RWLockWrite write_lock(geometry_rwlock);
		Vector<Vector2> traversable_outline;
		traversable_outline.resize(p_shape_outline.size());
		for (int i = 0; i < p_shape_outline.size(); i++) {
			traversable_outline.write[i] = p_shape_outline[i];
		}
		traversable_outlines.push_back(traversable_outline);
		bounds_dirty = true;
	}
}

void NavigationMeshSourceGeometryData2D::add_obstruction_outline(
	const PackedVector2Array& p_shape_outline)
{
	if (p_shape_outline.size() > 1) {
		RWLockWrite write_lock(geometry_rwlock);
		Vector<Vector2> obstruction_outline;
		obstruction_outline.resize(p_shape_outline.size());
		for (int i = 0; i < p_shape_outline.size(); i++) {
			obstruction_outline.write[i] = p_shape_outline[i];
		}
		obstruction_outlines.push_back(obstruction_outline);
		bounds_dirty = true;
	}
}

void NavigationMeshSourceGeometryData2D::merge(
	const Ref<NavigationMeshSourceGeometryData2D>& p_other_geometry)
{
	ERR_FAIL_COND(p_other_geometry.is_null());

	Vector<Vector<Vector2>> other_traversable_outlines;
	Vector<Vector<Vector2>> other_obstruction_outlines;
	Vector<ProjectedObstruction> other_projected_obstructions;

	p_other_geometry->get_data(
		other_traversable_outlines, other_obstruction_outlines, other_projected_obstructions);

	RWLockWrite write_lock(geometry_rwlock);
	traversable_outlines.append_array(other_traversable_outlines);
	obstruction_outlines.append_array(other_obstruction_outlines);
	_projected_obstructions.append_array(other_projected_obstructions);
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData2D::add_projected_obstruction(
	const Vector<Vector2>& p_vertices, bool p_carve)
{
	ERR_FAIL_COND(p_vertices.size() < 2);

	ProjectedObstruction projected_obstruction;
	projected_obstruction.first.first.resize(p_vertices.size() * 2);
	projected_obstruction.first.second = p_carve;

	float* obstruction_vertices_ptrw = projected_obstruction.first.first.ptrw();

	int vertex_index = 0;
	for (const Vector2& vertex : p_vertices) {
		obstruction_vertices_ptrw[vertex_index++] = vertex.x;
		obstruction_vertices_ptrw[vertex_index++] = vertex.y;
	}

	RWLockWrite write_lock(geometry_rwlock);
	_projected_obstructions.push_back(projected_obstruction);
	bounds_dirty = true;
}

Vector<NavigationMeshSourceGeometryData2D::ProjectedObstruction>
NavigationMeshSourceGeometryData2D::_get_projected_obstructions() const
{
	RWLockRead read_lock(geometry_rwlock);
	return _projected_obstructions;
}

void NavigationMeshSourceGeometryData2D::set_data(
	const Vector<Vector<Vector2>>& p_traversable_outlines,
	const Vector<Vector<Vector2>>& p_obstruction_outlines,
	Vector<ProjectedObstruction>& p_projected_obstructions)
{
	RWLockWrite write_lock(geometry_rwlock);
	traversable_outlines = p_traversable_outlines;
	obstruction_outlines = p_obstruction_outlines;
	_projected_obstructions = p_projected_obstructions;
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData2D::get_data(Vector<Vector<Vector2>>& r_traversable_outlines,
	Vector<Vector<Vector2>>& r_obstruction_outlines,
	Vector<ProjectedObstruction>& r_projected_obstructions)
{
	RWLockRead read_lock(geometry_rwlock);
	r_traversable_outlines = traversable_outlines;
	r_obstruction_outlines = obstruction_outlines;
	r_projected_obstructions = _projected_obstructions;
}

Rect2 NavigationMeshSourceGeometryData2D::get_bounds()
{
	geometry_rwlock.read_lock();

	if (bounds_dirty) {
		geometry_rwlock.read_unlock();
		RWLockWrite write_lock(geometry_rwlock);

		bounds_dirty = false;
		bounds = Rect2();
		bool first_vertex = true;

		for (const Vector<Vector2>& traversable_outline : traversable_outlines) {
			for (const Vector2& traversable_point : traversable_outline) {
				if (first_vertex) {
					first_vertex = false;
					bounds.position = traversable_point;
				}
				else {
					bounds.expand_to(traversable_point);
				}
			}
		}

		for (const Vector<Vector2>& obstruction_outline : obstruction_outlines) {
			for (const Vector2& obstruction_point : obstruction_outline) {
				if (first_vertex) {
					first_vertex = false;
					bounds.position = obstruction_point;
				}
				else {
					bounds.expand_to(obstruction_point);
				}
			}
		}

		for (const ProjectedObstruction& projected_obstruction : _projected_obstructions) {
			for (int i = 0; i < projected_obstruction.first.first.size() / 2; i++) {
				const Vector2 vertex = Vector2(projected_obstruction.first.first[i * 2],
					projected_obstruction.first.first[i * 2 + 1]);
				if (first_vertex) {
					first_vertex = false;
					bounds.position = vertex;
				}
				else {
					bounds.expand_to(vertex);
				}
			}
		}
	}
	else {
		geometry_rwlock.read_unlock();
	}

	RWLockRead read_lock(geometry_rwlock);
	return bounds;
}

// --- polygon_path_finder.cpp ---

#include "servers/display/display_server.h"

class PolygonPathFinder : public Resource {

	using Point = Pair<Pair<Vector2, HashSet<int>>, Pair<Pair<float, float>, int>>;

	union Edge {
		int32_t points[2];
		uint64_t key = 0;

		_FORCE_INLINE_ bool operator==(const Edge &p_edge) const {
			return key == p_edge.key;
		}
		_FORCE_INLINE_ static uint32_t hash(const Edge &p_edge) {
			return hash_one_uint64(p_edge.key);
		}

		Edge(int a = 0, int b = 0) {
			if (a > b) {
				SWAP(a, b);
			}
			points[0] = a;
			points[1] = b;
		}
	};

	Vector2 outside_point;
	Rect2 bounds;

	Vector<Point> points;
	HashSet<Edge, Edge> edges;

	bool _is_point_inside(const Vector2 &p_point) const;

public:
	void setup(const Vector<Vector2> &p_points, const Vector<int> &p_connections);
	Vector<Vector2> find_path(const Vector2 &p_from, const Vector2 &p_to);

	void set_point_penalty(int p_point, float p_penalty);
	float get_point_penalty(int p_point) const;

	bool is_point_inside(const Vector2 &p_point) const;
	Vector2 get_closest_point(const Vector2 &p_point) const;
	Vector<Vector2> get_intersections(const Vector2 &p_from, const Vector2 &p_to) const;
	Rect2 get_bounds() const;

	PolygonPathFinder();
};

bool PolygonPathFinder::_is_point_inside(const Vector2& p_point) const
{
	int crosses = 0;

	for (const Edge& E : edges) {
		const Edge& e = E;

		Vector2 a = points[e.points[0]].first.first;
		Vector2 b = points[e.points[1]].first.first;

		if (Geometry2D::segment_intersects_segment(a, b, p_point, outside_point, nullptr)) {
			crosses++;
		}
	}

	return crosses & 1;
}

void PolygonPathFinder::setup(const Vector<Vector2>& p_points, const Vector<int>& p_connections)
{
	ERR_FAIL_COND(p_connections.size() & 1);

	points.clear();
	edges.clear();

	// insert points

	int point_count = p_points.size();
	points.resize(point_count + 2);
	bounds = Rect2();

	for (int i = 0; i < p_points.size(); i++) {
		points.write[i].first.first = p_points[i];
		points.write[i].second.first.second = 0;

		outside_point = i == 0 ? p_points[0] : p_points[i].max(outside_point);

		if (i == 0) {
			bounds.position = points[i].first.first;
		}
		else {
			bounds.expand_to(points[i].first.first);
		}
	}

	outside_point.x += 20.451 + Math::randf() * 10.2039;
	outside_point.y += 21.193 + Math::randf() * 12.5412;

	// insert edges (which are also connections)

	for (int i = 0; i < p_connections.size(); i += 2) {
		Edge e(p_connections[i], p_connections[i + 1]);
		ERR_FAIL_INDEX(e.points[0], point_count);
		ERR_FAIL_INDEX(e.points[1], point_count);
		points.write[p_connections[i]].first.second.insert(p_connections[i + 1]);
		points.write[p_connections[i + 1]].first.second.insert(p_connections[i]);
		edges.insert(e);
	}

	// fill the remaining connections based on visibility

	for (int i = 0; i < point_count; i++) {
		for (int j = i + 1; j < point_count; j++) {
			if (edges.has(Edge(i, j))) {
				continue; // if in edge ignore
			}

			Vector2 from = points[i].first.first;
			Vector2 to = points[j].first.first;

			if (!_is_point_inside(
					from * 0.5 + to * 0.5)) { // connection between points in inside space
				continue;
			}

			bool valid = true;

			for (const Edge& E : edges) {
				const Edge& e = E;
				if (e.points[0] == i || e.points[1] == i || e.points[0] == j || e.points[1] == j) {
					continue;
				}

				Vector2 a = points[e.points[0]].first.first;
				Vector2 b = points[e.points[1]].first.first;

				if (Geometry2D::segment_intersects_segment(a, b, from, to, nullptr)) {
					valid = false;
					break;
				}
			}

			if (valid) {
				points.write[i].first.second.insert(j);
				points.write[j].first.second.insert(i);
			}
		}
	}
}

Vector<Vector2> PolygonPathFinder::find_path(const Vector2& p_from, const Vector2& p_to)
{
	Vector<Vector2> path;

	Vector2 from = p_from;
	Vector2 to = p_to;
	Edge ignore_from_edge(-1, -1);
	Edge ignore_to_edge(-1, -1);

	if (!_is_point_inside(from)) {
		float closest_dist = 1e20f;
		Vector2 closest_point;

		for (const Edge& E : edges) {
			const Edge& e = E;
			const Vector2 segment_a = points[e.points[0]].first.first;
			const Vector2 segment_b = points[e.points[1]].first.first;
			Vector2 closest = Geometry2D::get_closest_point_to_segment(from, segment_a, segment_b);
			float d = from.distance_squared_to(closest);

			if (d < closest_dist) {
				ignore_from_edge = E;
				closest_dist = d;
				closest_point = closest;
			}
		}

		from = closest_point;
	};

	if (!_is_point_inside(to)) {
		float closest_dist = 1e20f;
		Vector2 closest_point;

		for (const Edge& E : edges) {
			const Edge& e = E;
			const Vector2 segment_a = points[e.points[0]].first.first;
			const Vector2 segment_b = points[e.points[1]].first.first;
			Vector2 closest = Geometry2D::get_closest_point_to_segment(to, segment_a, segment_b);
			float d = to.distance_squared_to(closest);

			if (d < closest_dist) {
				ignore_to_edge = E;
				closest_dist = d;
				closest_point = closest;
			}
		}

		to = closest_point;
	};

	// test direct connection
	{
		bool can_see_eachother = true;

		for (const Edge& E : edges) {
			const Edge& e = E;
			if (e.points[0] == ignore_from_edge.points[0] &&
				e.points[1] == ignore_from_edge.points[1]) {
				continue;
			}
			if (e.points[0] == ignore_to_edge.points[0] &&
				e.points[1] == ignore_to_edge.points[1]) {
				continue;
			}

			Vector2 a = points[e.points[0]].first.first;
			Vector2 b = points[e.points[1]].first.first;

			if (Geometry2D::segment_intersects_segment(a, b, from, to, nullptr)) {
				can_see_eachother = false;
				break;
			}
		}

		if (can_see_eachother) {
			path.push_back(from);
			path.push_back(to);
			return path;
		}
	}

	// add to graph

	int aidx = points.size() - 2;
	int bidx = points.size() - 1;
	points.write[aidx].first.first = from;
	points.write[bidx].first.first = to;
	points.write[aidx].second.first.first = 0;
	points.write[bidx].second.first.first = 0;
	points.write[aidx].second.second = -1;
	points.write[bidx].second.second = -1;
	points.write[aidx].second.first.second = 0;
	points.write[bidx].second.first.second = 0;

	for (int i = 0; i < points.size() - 2; i++) {
		bool valid_a = true;
		bool valid_b = true;
		points.write[i].second.second = -1;
		points.write[i].second.first.first = 0;

		if (!_is_point_inside(from * 0.5 + points[i].first.first * 0.5)) {
			valid_a = false;
		}

		if (!_is_point_inside(to * 0.5 + points[i].first.first * 0.5)) {
			valid_b = false;
		}

		for (const Edge& E : edges) {
			const Edge& e = E;

			if (e.points[0] == i || e.points[1] == i) {
				continue;
			}

			Vector2 a = points[e.points[0]].first.first;
			Vector2 b = points[e.points[1]].first.first;

			if (valid_a) {
				if (e.points[0] != ignore_from_edge.points[1] &&
					e.points[1] != ignore_from_edge.points[1] &&
					e.points[0] != ignore_from_edge.points[0] &&
					e.points[1] != ignore_from_edge.points[0]) {
					if (Geometry2D::segment_intersects_segment(
							a, b, from, points[i].first.first, nullptr)) {
						valid_a = false;
					}
				}
			}

			if (valid_b) {
				if (e.points[0] != ignore_to_edge.points[1] &&
					e.points[1] != ignore_to_edge.points[1] &&
					e.points[0] != ignore_to_edge.points[0] &&
					e.points[1] != ignore_to_edge.points[0]) {
					if (Geometry2D::segment_intersects_segment(a, b, to, points[i].first.first, nullptr)) {
						valid_b = false;
					}
				}
			}

			if (!valid_a && !valid_b) {
				break;
			}
		}

		if (valid_a) {
			points.write[i].first.second.insert(aidx);
			points.write[aidx].first.second.insert(i);
		}

		if (valid_b) {
			points.write[i].first.second.insert(bidx);
			points.write[bidx].first.second.insert(i);
		}
	}
	// solve graph

	HashSet<int> open_list;

	points.write[aidx].second.first.first = 0;
	points.write[aidx].second.second = aidx;
	for (const int& E : points[aidx].first.second) {
		open_list.insert(E);
		points.write[E].second.first.first = from.distance_to(points[E].first.first);
		points.write[E].second.second = aidx;
	}

	bool found_route = false;

	while (true) {
		if (open_list.is_empty()) {
			print_verbose("Open list empty.");
			break;
		}
		// check open list

		int least_cost_point = -1;
		float least_cost = 1e30;

		// this could be faster (cache previous results)
		for (const int& E : open_list) {
			const Point& p = points[E];
			float cost = p.second.first.first;
			cost += p.first.first.distance_to(to);
			cost += p.second.first.second;

			if (cost < least_cost) {
				least_cost_point = E;
				least_cost = cost;
			}
		}

		const Point& np = points[least_cost_point];
		// open the neighbors for search

		for (const int& E : np.first.second) {
			Point& p = points.write[E];
			float distance = np.first.first.distance_to(p.first.first) + np.second.first.first;

			if (p.second.second != -1) {
				// oh this was visited already, can we win the cost?

				if (p.second.first.first > distance) {
					p.second.second = least_cost_point; // reassign previous
					p.second.first.first = distance;
				}
			}
			else {
				// add to open neighbors

				p.second.second = least_cost_point;
				p.second.first.first = distance;
				open_list.insert(E);

				if (E == bidx) {
					// oh my reached end! stop algorithm
					found_route = true;
					break;
				}
			}
		}

		if (found_route) {
			break;
		}

		open_list.erase(least_cost_point);
	}

	if (found_route) {
		int at = bidx;
		path.push_back(points[at].first.first);
		do {
			at = points[at].second.second;
			path.push_back(points[at].first.first);
		} while (at != aidx);

		path.reverse();
	}

	for (int i = 0; i < points.size() - 2; i++) {
		points.write[i].first.second.erase(aidx);
		points.write[i].first.second.erase(bidx);
		points.write[i].second.second = -1;
		points.write[i].second.first.first = 0;
	}

	points.write[aidx].first.second.clear();
	points.write[aidx].second.second = -1;
	points.write[aidx].second.first.first = 0;
	points.write[bidx].first.second.clear();
	points.write[bidx].second.second = -1;
	points.write[bidx].second.first.first = 0;

	return path;
}

bool PolygonPathFinder::is_point_inside(const Vector2& p_point) const
{
	return _is_point_inside(p_point);
}

Vector2 PolygonPathFinder::get_closest_point(const Vector2& p_point) const
{
	float closest_dist = 1e20f;
	Vector2 closest_point;

	for (const Edge& E : edges) {
		const Edge& e = E;
		const Vector2 segment_a = points[e.points[0]].first.first;
		const Vector2 segment_b = points[e.points[1]].first.first;
		Vector2 closest = Geometry2D::get_closest_point_to_segment(p_point, segment_a, segment_b);
		float d = p_point.distance_squared_to(closest);

		if (d < closest_dist) {
			closest_dist = d;
			closest_point = closest;
		}
	}

	ERR_FAIL_COND_V(Math::is_equal_approx(closest_dist, 1e20f), Vector2());

	return closest_point;
}

Vector<Vector2> PolygonPathFinder::get_intersections(
	const Vector2& p_from, const Vector2& p_to) const
{
	Vector<Vector2> inters;

	for (const Edge& E : edges) {
		Vector2 a = points[E.points[0]].first.first;
		Vector2 b = points[E.points[1]].first.first;

		Vector2 res;
		if (Geometry2D::segment_intersects_segment(a, b, p_from, p_to, &res)) {
			inters.push_back(res);
		}
	}

	return inters;
}

Rect2 PolygonPathFinder::get_bounds() const { return bounds; }

void PolygonPathFinder::set_point_penalty(int p_point, float p_penalty)
{
	ERR_FAIL_INDEX(p_point, points.size() - 2);
	points.write[p_point].second.first.second = p_penalty;
}

float PolygonPathFinder::get_point_penalty(int p_point) const
{
	ERR_FAIL_INDEX_V(p_point, points.size() - 2, 0);
	return points[p_point].second.first.second;
}

PolygonPathFinder::PolygonPathFinder() {}
#endif // !defined(NAVIGATION_2D_DISABLED)

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifdef TOOLS_ENABLED
void Control::_edit_set_position(const Point2& p_position)
{
	ERR_FAIL_COND_MSG(
		!Engine::is_editor_hint(), "This function can only be used from editor plugins.");
	set_position(p_position, false);
}

Point2 Control::_edit_get_position() const { return get_position(); }

void Control::_edit_set_scale(const Size2& p_scale) { set_scale(p_scale); }

Size2 Control::_edit_get_scale() const { return data.scale; }

void Control::_edit_set_rect(const Rect2& p_edit_rect)
{
	ERR_FAIL_COND_MSG(
		!Engine::is_editor_hint(), "This function can only be used from editor plugins.");
	Vector2 rect_new_pos_in_parent_space = get_transform().xform(p_edit_rect.position);
	set_size(p_edit_rect.size, false);
	set_position(rect_new_pos_in_parent_space - _get_internal_transform().get_origin(), false);
}

void Control::_edit_set_rotation(real_t p_rotation) { set_rotation(p_rotation); }

real_t Control::_edit_get_rotation() const { return get_rotation(); }

bool Control::_edit_use_rotation() const { return true; }

void Control::_edit_set_pivot(const Point2& p_pivot)
{
	Vector2 delta_pivot = p_pivot - get_pivot_offset();
	Vector2 move = Vector2(
		(std::cos(data.rotation) - 1.0) * delta_pivot.x - std::sin(data.rotation) * delta_pivot.y,
		std::sin(data.rotation) * delta_pivot.x + (std::cos(data.rotation) - 1.0) * delta_pivot.y);
	set_position(get_position() + move);
	set_pivot_offset(p_pivot);
	set_pivot_offset_ratio(Vector2());
}

Point2 Control::_edit_get_pivot() const { return get_combined_pivot_offset(); }

bool Control::_edit_use_pivot() const { return true; }

Size2 Control::_edit_get_minimum_size() const { return get_combined_minimum_size(); }
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
Rect2 Control::_edit_get_rect() const { return Rect2(Point2(), get_size()); }

bool Control::_edit_use_rect() const { return true; }
#endif // DEBUG_ENABLED

void Control::reparent(Node* p_parent, bool p_keep_global_transform)
{
	ERR_MAIN_THREAD_GUARD;
	if (p_keep_global_transform) {
		Transform2D temp = get_global_transform();
		Node::reparent(p_parent);
		set_global_position(temp.get_origin());
	}
	else {
		Node::reparent(p_parent);
	}
}

int Control::root_layout_direction = 0;

void Control::set_root_layout_direction(int p_root_dir) { root_layout_direction = p_root_dir; }

PackedStringArray Control::get_configuration_warnings() const
{
	ERR_READ_THREAD_GUARD_V(PackedStringArray());
	PackedStringArray warnings = CanvasItem::get_configuration_warnings();

	if (data.mouse_filter == MOUSE_FILTER_IGNORE && !data.tooltip.is_empty()) {
		warnings.push_back(
			RTR("The Hint Tooltip won't be displayed as the control's Mouse Filter is set to "
				"\"Ignore\". To solve this, set the Mouse Filter to \"Stop\" or \"Pass\"."));
	}

	return warnings;
}

String Control::_get_accessibility_name() const
{
	if (get_parent_control()) {
		String container_info = get_parent_control()->get_accessibility_container_name(this);
		return container_info.is_empty() ? get_accessibility_name()
										 : get_accessibility_name() + " " + container_info;
	}
	else {
		return get_accessibility_name();
	}
}

bool Control::is_text_field() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return false;
}

String Control::properties_managed_by_container[] = {"offset_left", "offset_top", "offset_right",
	"offset_bottom", "anchor_left", "anchor_top", "anchor_right", "anchor_bottom", "position",
	"rotation", "scale", "size"};

bool Control::_property_can_revert(const String& p_name) const
{
	if (p_name == "layout_mode" || p_name == "anchors_preset") {
		return true;
	}

	return false;
}

Control* Control::get_parent_control() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return data.parent_control;
}

Window* Control::get_parent_window() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return data.parent_window;
}

Rect2 Control::get_parent_anchorable_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	if (!is_inside_tree()) {
		return Rect2();
	}

	Rect2 parent_rect;
	if (data.parent_canvas_item) {
		parent_rect = data.parent_canvas_item->get_anchorable_rect();
	}
	else {
#ifdef TOOLS_ENABLED
		Node* edited_scene_root = SceneTree::get_edited_scene_root();
		Node* scene_root_parent = edited_scene_root ? edited_scene_root->get_parent() : nullptr;
		if (scene_root_parent && get_viewport() == scene_root_parent->get_viewport()) {
			parent_rect.size =
				Size2(GLOBAL_GET_CACHED(real_t, "display/window/size/viewport_width"),
					GLOBAL_GET_CACHED(real_t, "display/window/size/viewport_height"));
		}
		else {
			Viewport* vp = get_viewport();
			if (!vp && SceneTree::is_initialized()) {
				vp = SceneTree::get_root();
			}

			if (vp) {
				parent_rect = vp->get_visible_rect();
			}
			else {
				return Rect2();
			}
		}
#else
		parent_rect = get_viewport()->get_visible_rect();
#endif // TOOLS_ENABLED
	}
	return parent_rect;
}

Size2 Control::get_parent_area_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return get_parent_anchorable_rect().size;
}

Transform2D Control::_get_internal_transform() const
{
	// T(pivot_offset) * R(rotation) * S(scale) * T(-pivot_offset)
	Transform2D xform(data.rotation, data.scale, 0.0f, get_combined_pivot_offset());
	xform.translate_local(-get_combined_pivot_offset());

	return xform;
}

void Control::_update_canvas_item_transform()
{
	Transform2D xform = _get_internal_transform();
	xform[2] += get_position();

	// We use a little workaround to avoid flickering when moving the pivot with _edit_set_pivot()
	if (is_inside_tree() && Math::abs(Math::sin(data.rotation * 4.0f)) < 0.00001f &&
		get_viewport()->is_snap_controls_to_pixels_enabled()) {
		xform[2] = (xform[2] + Vector2(0.5, 0.5)).floor();
	}

	Renderer::canvas_item_set_transform(get_canvas_item(), xform);
}

Transform2D Control::get_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	Transform2D xform = _get_internal_transform();
	xform[2] += get_position();
	return xform;
}

void Control::_top_level_changed_on_parent()
{
	// Update root control status.
	_notification(NOTIFICATION_EXIT_CANVAS);
	_notification(NOTIFICATION_ENTER_CANVAS);
}

void Control::_set_anchor(Side p_side, real_t p_anchor) { set_anchor(p_side, p_anchor); }

void Control::set_anchor(
	Side p_side, real_t p_anchor, bool p_keep_offset, bool p_push_opposite_anchor)
{
}

real_t Control::get_anchor(Side p_side) const
{
	ERR_READ_THREAD_GUARD_V(0);
	ERR_FAIL_INDEX_V(int(p_side), 4, 0.0);

	return data.anchor[p_side];
}

void Control::set_offset(Side p_side, real_t p_value)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_side, 4);
	if (data.offset[p_side] == p_value) {
		return;
	}

	data.offset[p_side] = p_value;
	_size_changed();
}

real_t Control::get_offset(Side p_side) const
{
	ERR_READ_THREAD_GUARD_V(0);
	ERR_FAIL_INDEX_V((int)p_side, 4, 0);

	return data.offset[p_side];
}

void Control::set_anchor_and_offset(
	Side p_side, real_t p_anchor, real_t p_pos, bool p_push_opposite_anchor)
{
	ERR_MAIN_THREAD_GUARD;
	set_anchor(p_side, p_anchor, false, p_push_opposite_anchor);
	set_offset(p_side, p_pos);
}

void Control::set_begin(const Point2& p_point)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!std::isfinite(p_point.x) || !std::isfinite(p_point.y));
	if (data.offset[0] == p_point.x && data.offset[1] == p_point.y) {
		return;
	}

	data.offset[0] = p_point.x;
	data.offset[1] = p_point.y;
	_size_changed();
}

Point2 Control::get_begin() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return Point2(data.offset[0], data.offset[1]);
}

void Control::set_end(const Point2& p_point)
{
	ERR_MAIN_THREAD_GUARD;
	if (data.offset[2] == p_point.x && data.offset[3] == p_point.y) {
		return;
	}

	data.offset[2] = p_point.x;
	data.offset[3] = p_point.y;
	_size_changed();
}

Point2 Control::get_end() const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	return Point2(data.offset[2], data.offset[3]);
}

void Control::set_h_grow_direction(GrowDirection p_direction)
{
	ERR_MAIN_THREAD_GUARD;
	if (data.h_grow == p_direction) {
		return;
	}

	ERR_FAIL_INDEX((int)p_direction, 3);

	data.h_grow = p_direction;
	_size_changed();
}

Control::GrowDirection Control::get_h_grow_direction() const
{
	ERR_READ_THREAD_GUARD_V(GROW_DIRECTION_BEGIN);
	return data.h_grow;
}

void Control::set_v_grow_direction(GrowDirection p_direction)
{
	ERR_MAIN_THREAD_GUARD;
	if (data.v_grow == p_direction) {
		return;
	}

	ERR_FAIL_INDEX((int)p_direction, 3);

	data.v_grow = p_direction;
	_size_changed();
}

Control::GrowDirection Control::get_v_grow_direction() const
{
	ERR_READ_THREAD_GUARD_V(GROW_DIRECTION_BEGIN);
	return data.v_grow;
}

void Control::_compute_layout_rect(Rect2 p_rect, bool p_keep_offsets)
{
	Size2 parent_rect_size = get_parent_anchorable_rect().size;
	if (p_keep_offsets) {
		// If computing anchors, we need to ensure the parent rect size is valid to avoid division
		// by zero.
		ERR_FAIL_COND(parent_rect_size.x == 0.0f);
		ERR_FAIL_COND(parent_rect_size.y == 0.0f);
	}

	real_t x = p_rect.position.x;
	real_t y = p_rect.position.y;

	if (_get_layout_mode() != LayoutMode::LAYOUT_MODE_CONTAINER) {
		float left_grow_factor = (data.h_grow == GROW_DIRECTION_BEGIN) ? 1.0f
								 : (data.h_grow == GROW_DIRECTION_END) ? 0.0f
																	   : 0.5f;
		float top_grow_factor = (data.v_grow == GROW_DIRECTION_BEGIN) ? 1.0f
								: (data.v_grow == GROW_DIRECTION_END) ? 0.0f
																	  : 0.5f;

		Size2 size_diff = p_rect.size - data.size_cache;

		x -= size_diff.x * (is_layout_rtl() ? (1.0f - left_grow_factor) : left_grow_factor);
		y -= size_diff.y * top_grow_factor;
	}

	if (is_layout_rtl()) {
		x = parent_rect_size.x - x - p_rect.size.x;
	}

	if (p_keep_offsets) {
		data.anchor[0] = (x - data.offset[0]) / parent_rect_size.x;
		data.anchor[1] = (y - data.offset[1]) / parent_rect_size.y;
		data.anchor[2] = (x + p_rect.size.x - data.offset[2]) / parent_rect_size.x;
		data.anchor[3] = (y + p_rect.size.y - data.offset[3]) / parent_rect_size.y;
	}
	else {
		data.offset[0] = x - (data.anchor[0] * parent_rect_size.x);
		data.offset[1] = y - (data.anchor[1] * parent_rect_size.y);
		data.offset[2] = x + p_rect.size.x - (data.anchor[2] * parent_rect_size.x);
		data.offset[3] = y + p_rect.size.y - (data.anchor[3] * parent_rect_size.y);
	}
}

int Control::_get_anchors_layout_preset() const
{
	// If this is a layout mode that doesn't rely on anchors, avoid excessive checks.
	if (data.stored_layout_mode != LayoutMode::LAYOUT_MODE_UNCONTROLLED &&
		data.stored_layout_mode != LayoutMode::LAYOUT_MODE_ANCHORS) {
		return LayoutPreset::PRESET_TOP_LEFT;
	}

	// If the custom preset was selected by user, use it.
	if (data.stored_use_custom_anchors) {
		return -1;
	}

	// Check anchors to determine if the current state matches a preset, or not.

	float left = get_anchor(SIDE_LEFT);
	float right = get_anchor(SIDE_RIGHT);
	float top = get_anchor(SIDE_TOP);
	float bottom = get_anchor(SIDE_BOTTOM);

	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_BEGIN && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_BEGIN) {
		return (int)LayoutPreset::PRESET_TOP_LEFT;
	}
	if (left == (float)ANCHOR_END && right == (float)ANCHOR_END && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_BEGIN) {
		return (int)LayoutPreset::PRESET_TOP_RIGHT;
	}
	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_BEGIN && top == (float)ANCHOR_END &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_BOTTOM_LEFT;
	}
	if (left == (float)ANCHOR_END && right == (float)ANCHOR_END && top == (float)ANCHOR_END &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_BOTTOM_RIGHT;
	}

	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_BEGIN && top == 0.5 &&
		bottom == 0.5) {
		return (int)LayoutPreset::PRESET_CENTER_LEFT;
	}
	if (left == (float)ANCHOR_END && right == (float)ANCHOR_END && top == 0.5 && bottom == 0.5) {
		return (int)LayoutPreset::PRESET_CENTER_RIGHT;
	}
	if (left == 0.5 && right == 0.5 && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_BEGIN) {
		return (int)LayoutPreset::PRESET_CENTER_TOP;
	}
	if (left == 0.5 && right == 0.5 && top == (float)ANCHOR_END && bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_CENTER_BOTTOM;
	}
	if (left == 0.5 && right == 0.5 && top == 0.5 && bottom == 0.5) {
		return (int)LayoutPreset::PRESET_CENTER;
	}

	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_BEGIN && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_LEFT_WIDE;
	}
	if (left == (float)ANCHOR_END && right == (float)ANCHOR_END && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_RIGHT_WIDE;
	}
	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_END && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_BEGIN) {
		return (int)LayoutPreset::PRESET_TOP_WIDE;
	}
	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_END && top == (float)ANCHOR_END &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_BOTTOM_WIDE;
	}

	if (left == 0.5 && right == 0.5 && top == (float)ANCHOR_BEGIN && bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_VCENTER_WIDE;
	}
	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_END && top == 0.5 && bottom == 0.5) {
		return (int)LayoutPreset::PRESET_HCENTER_WIDE;
	}

	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_END && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_FULL_RECT;
	}

	// Does not match any preset, return "Custom".
	return -1;
}

void Control::set_anchors_preset(LayoutPreset p_preset, bool p_keep_offsets)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_preset, 16);

	// Left
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_BOTTOM_LEFT:
	case PRESET_CENTER_LEFT:
	case PRESET_TOP_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_LEFT_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_anchor(SIDE_LEFT, ANCHOR_BEGIN, p_keep_offsets);
		break;

	case PRESET_CENTER_TOP:
	case PRESET_CENTER_BOTTOM:
	case PRESET_CENTER:
	case PRESET_VCENTER_WIDE:
		set_anchor(SIDE_LEFT, 0.5, p_keep_offsets);
		break;

	case PRESET_TOP_RIGHT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_RIGHT:
	case PRESET_RIGHT_WIDE:
		set_anchor(SIDE_LEFT, ANCHOR_END, p_keep_offsets);
		break;
	}

	// Top
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_TOP_RIGHT:
	case PRESET_CENTER_TOP:
	case PRESET_LEFT_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_TOP_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_anchor(SIDE_TOP, ANCHOR_BEGIN, p_keep_offsets);
		break;

	case PRESET_CENTER_LEFT:
	case PRESET_CENTER_RIGHT:
	case PRESET_CENTER:
	case PRESET_HCENTER_WIDE:
		set_anchor(SIDE_TOP, 0.5, p_keep_offsets);
		break;

	case PRESET_BOTTOM_LEFT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_BOTTOM:
	case PRESET_BOTTOM_WIDE:
		set_anchor(SIDE_TOP, ANCHOR_END, p_keep_offsets);
		break;
	}

	// Right
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_BOTTOM_LEFT:
	case PRESET_CENTER_LEFT:
	case PRESET_LEFT_WIDE:
		set_anchor(SIDE_RIGHT, ANCHOR_BEGIN, p_keep_offsets);
		break;

	case PRESET_CENTER_TOP:
	case PRESET_CENTER_BOTTOM:
	case PRESET_CENTER:
	case PRESET_VCENTER_WIDE:
		set_anchor(SIDE_RIGHT, 0.5, p_keep_offsets);
		break;

	case PRESET_TOP_RIGHT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_RIGHT:
	case PRESET_TOP_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_anchor(SIDE_RIGHT, ANCHOR_END, p_keep_offsets);
		break;
	}

	// Bottom
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_TOP_RIGHT:
	case PRESET_CENTER_TOP:
	case PRESET_TOP_WIDE:
		set_anchor(SIDE_BOTTOM, ANCHOR_BEGIN, p_keep_offsets);
		break;

	case PRESET_CENTER_LEFT:
	case PRESET_CENTER_RIGHT:
	case PRESET_CENTER:
	case PRESET_HCENTER_WIDE:
		set_anchor(SIDE_BOTTOM, 0.5, p_keep_offsets);
		break;

	case PRESET_BOTTOM_LEFT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_BOTTOM:
	case PRESET_LEFT_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_anchor(SIDE_BOTTOM, ANCHOR_END, p_keep_offsets);
		break;
	}
}

void Control::set_offsets_preset(
	LayoutPreset p_preset, LayoutPresetMode p_resize_mode, int p_margin)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_preset, 16);
	ERR_FAIL_INDEX((int)p_resize_mode, 4);

	// Calculate the size if the node is not resized
	Size2 min_size = get_minimum_size();
	Size2 new_size = get_size();
	if (p_resize_mode == PRESET_MODE_MINSIZE || p_resize_mode == PRESET_MODE_KEEP_HEIGHT) {
		new_size.x = min_size.x;
	}
	if (p_resize_mode == PRESET_MODE_MINSIZE || p_resize_mode == PRESET_MODE_KEEP_WIDTH) {
		new_size.y = min_size.y;
	}

	Rect2 parent_rect = get_parent_anchorable_rect();

	real_t x = parent_rect.size.x;
	if (is_layout_rtl()) {
		x = parent_rect.size.x - x - new_size.x;
	}
	// Left
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_BOTTOM_LEFT:
	case PRESET_CENTER_LEFT:
	case PRESET_TOP_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_LEFT_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		data.offset[0] = x * (0.0 - data.anchor[0]) + p_margin + parent_rect.position.x;
		break;

	case PRESET_CENTER_TOP:
	case PRESET_CENTER_BOTTOM:
	case PRESET_CENTER:
	case PRESET_VCENTER_WIDE:
		data.offset[0] = x * (0.5 - data.anchor[0]) - new_size.x / 2 + parent_rect.position.x;
		break;

	case PRESET_TOP_RIGHT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_RIGHT:
	case PRESET_RIGHT_WIDE:
		data.offset[0] =
			x * (1.0 - data.anchor[0]) - new_size.x - p_margin + parent_rect.position.x;
		break;
	}

	// Top
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_TOP_RIGHT:
	case PRESET_CENTER_TOP:
	case PRESET_LEFT_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_TOP_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_FULL_RECT:
		data.offset[1] =
			parent_rect.size.y * (0.0 - data.anchor[1]) + p_margin + parent_rect.position.y;
		break;

	case PRESET_CENTER_LEFT:
	case PRESET_CENTER_RIGHT:
	case PRESET_CENTER:
	case PRESET_HCENTER_WIDE:
		data.offset[1] =
			parent_rect.size.y * (0.5 - data.anchor[1]) - new_size.y / 2 + parent_rect.position.y;
		break;

	case PRESET_BOTTOM_LEFT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_BOTTOM:
	case PRESET_BOTTOM_WIDE:
		data.offset[1] = parent_rect.size.y * (1.0 - data.anchor[1]) - new_size.y - p_margin +
						 parent_rect.position.y;
		break;
	}

	// Right
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_BOTTOM_LEFT:
	case PRESET_CENTER_LEFT:
	case PRESET_LEFT_WIDE:
		data.offset[2] =
			x * (0.0 - data.anchor[2]) + new_size.x + p_margin + parent_rect.position.x;
		break;

	case PRESET_CENTER_TOP:
	case PRESET_CENTER_BOTTOM:
	case PRESET_CENTER:
	case PRESET_VCENTER_WIDE:
		data.offset[2] = x * (0.5 - data.anchor[2]) + new_size.x / 2 + parent_rect.position.x;
		break;

	case PRESET_TOP_RIGHT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_RIGHT:
	case PRESET_TOP_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		data.offset[2] = x * (1.0 - data.anchor[2]) - p_margin + parent_rect.position.x;
		break;
	}

	// Bottom
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_TOP_RIGHT:
	case PRESET_CENTER_TOP:
	case PRESET_TOP_WIDE:
		data.offset[3] = parent_rect.size.y * (0.0 - data.anchor[3]) + new_size.y + p_margin +
						 parent_rect.position.y;
		break;

	case PRESET_CENTER_LEFT:
	case PRESET_CENTER_RIGHT:
	case PRESET_CENTER:
	case PRESET_HCENTER_WIDE:
		data.offset[3] =
			parent_rect.size.y * (0.5 - data.anchor[3]) + new_size.y / 2 + parent_rect.position.y;
		break;

	case PRESET_BOTTOM_LEFT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_BOTTOM:
	case PRESET_LEFT_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_FULL_RECT:
		data.offset[3] =
			parent_rect.size.y * (1.0 - data.anchor[3]) - p_margin + parent_rect.position.y;
		break;
	}

	_size_changed();
}

void Control::set_anchors_and_offsets_preset(
	LayoutPreset p_preset, LayoutPresetMode p_resize_mode, int p_margin)
{
	ERR_MAIN_THREAD_GUARD;
	set_anchors_preset(p_preset);
	set_offsets_preset(p_preset, p_resize_mode, p_margin);
}

void Control::set_grow_direction_preset(LayoutPreset p_preset)
{
	ERR_MAIN_THREAD_GUARD;
	// Select correct horizontal grow direction.
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_BOTTOM_LEFT:
	case PRESET_CENTER_LEFT:
	case PRESET_LEFT_WIDE:
		set_h_grow_direction(GrowDirection::GROW_DIRECTION_END);
		break;
	case PRESET_TOP_RIGHT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_RIGHT:
	case PRESET_RIGHT_WIDE:
		set_h_grow_direction(GrowDirection::GROW_DIRECTION_BEGIN);
		break;
	case PRESET_CENTER_TOP:
	case PRESET_CENTER_BOTTOM:
	case PRESET_CENTER:
	case PRESET_TOP_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_h_grow_direction(GrowDirection::GROW_DIRECTION_BOTH);
		break;
	}

	// Select correct vertical grow direction.
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_TOP_RIGHT:
	case PRESET_CENTER_TOP:
	case PRESET_TOP_WIDE:
		set_v_grow_direction(GrowDirection::GROW_DIRECTION_END);
		break;

	case PRESET_BOTTOM_LEFT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_BOTTOM:
	case PRESET_BOTTOM_WIDE:
		set_v_grow_direction(GrowDirection::GROW_DIRECTION_BEGIN);
		break;

	case PRESET_CENTER_LEFT:
	case PRESET_CENTER_RIGHT:
	case PRESET_CENTER:
	case PRESET_LEFT_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_v_grow_direction(GrowDirection::GROW_DIRECTION_BOTH);
		break;
	}
}

void Control::_set_position(const Point2& p_point) { set_position(p_point); }

void Control::set_position(const Point2& p_point, bool p_keep_offsets)
{
	ERR_MAIN_THREAD_GUARD;

#ifdef TOOLS_ENABLED
	// Can't compute anchors, set position directly and return immediately.
	if (saving && !is_inside_tree()) {
		data.pos_cache = p_point;
		return;
	}
#endif // TOOLS_ENABLED

	_compute_layout_rect(Rect2(p_point, data.size_cache), p_keep_offsets);
	_size_changed();
}

Size2 Control::get_position() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return data.pos_cache;
}

void Control::_set_global_position(const Point2& p_point) { set_global_position(p_point); }

void Control::set_global_position(const Point2& p_point, bool p_keep_offsets)
{
	ERR_MAIN_THREAD_GUARD;
	// (parent_global_transform * T(new_position) * internal_transform).origin ==
	// new_global_position (T(new_position) * internal_transform).origin ==
	// new_position_in_parent_space new_position == new_position_in_parent_space -
	// internal_transform.origin
	Point2 position_in_parent_space =
		data.parent_canvas_item
			? data.parent_canvas_item->get_global_transform().affine_inverse().xform(p_point)
			: p_point;
	set_position(position_in_parent_space - _get_internal_transform().get_origin(), p_keep_offsets);
}

Point2 Control::get_global_position() const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	return get_global_transform().get_origin();
}

Point2 Control::get_screen_position() const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	ERR_FAIL_COND_V(!is_inside_tree(), Point2());
	return get_screen_transform().get_origin();
}

void Control::_set_size(const Size2& p_size)
{
#ifdef DEBUG_ENABLED
	if (data.size_warning && (data.anchor[SIDE_LEFT] != data.anchor[SIDE_RIGHT] ||
								 data.anchor[SIDE_TOP] != data.anchor[SIDE_BOTTOM])) {
		WARN_PRINT(
			"Nodes with non-equal opposite anchors will have their size overridden after _ready(). "
			"\nIf you want to set size, change the anchors or consider using set_deferred().");
	}
#endif // DEBUG_ENABLED
	set_size(p_size);
}

void Control::set_size(const Size2& p_size, bool p_keep_offsets)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!std::isfinite(p_size.x) || !std::isfinite(p_size.y));
	Size2 new_size = p_size;
	Size2 min = get_combined_minimum_size();
	if (new_size.x < min.x) {
		new_size.x = min.x;
	}
	if (new_size.y < min.y) {
		new_size.y = min.y;
	}

	Size2 max = get_combined_maximum_size();
	if (max.x >= 0 && new_size.x > max.x) {
		new_size.x = max.x;
	}
	if (max.y >= 0 && new_size.y > max.y) {
		new_size.y = max.y;
	}

#ifdef TOOLS_ENABLED
	// Can't compute anchors, set size directly and return immediately.
	if (saving && !is_inside_tree()) {
		data.size_cache = new_size;
		return;
	}
#endif // TOOLS_ENABLED

	data.size_cache = new_size;
	data.expanded_by_desired_size = false;

	_compute_layout_rect(Rect2(data.pos_cache, new_size), p_keep_offsets);
	_size_changed();
}

Size2 Control::get_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return data.size_cache;
}

void Control::reset_size()
{
	ERR_MAIN_THREAD_GUARD;
	set_size(Size2());
}

void Control::set_rect(const Rect2& p_rect)
{
	ERR_MAIN_THREAD_GUARD;
	for (int i = 0; i < 4; i++) {
		data.anchor[i] = ANCHOR_BEGIN;
	}

	_compute_layout_rect(p_rect);
	if (is_inside_tree()) {
		_size_changed();
	}
}

Rect2 Control::get_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	Transform2D xform = get_transform();
	return Rect2(xform.get_origin(), xform.get_scale() * get_size());
}

Rect2 Control::get_global_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	Transform2D xform = get_global_transform();
	return Rect2(xform.get_origin(), xform.get_scale() * get_size());
}

Rect2 Control::get_screen_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	ERR_FAIL_COND_V(!is_inside_tree(), Rect2());

	Transform2D xform = get_screen_transform();
	return Rect2(xform.get_origin(), xform.get_scale() * get_size());
}

Rect2 Control::get_anchorable_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	return Rect2(Point2(), get_size());
}

Vector2 Control::get_scale() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return data.scale;
}

void Control::set_rotation_degrees(real_t p_degrees)
{
	ERR_MAIN_THREAD_GUARD;
	set_rotation(Math::deg_to_rad(p_degrees));
}

real_t Control::get_rotation() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return data.rotation;
}

real_t Control::get_rotation_degrees() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return Math::rad_to_deg(get_rotation());
}

Vector2 Control::get_pivot_offset_ratio() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return data.pivot_offset_ratio;
}

Vector2 Control::get_pivot_offset() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return data.pivot_offset;
}

Vector2 Control::get_combined_pivot_offset() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return data.pivot_offset + data.pivot_offset_ratio * get_size();
}

void Control::set_propagate_maximum_size(bool p_propagate)
{
	ERR_MAIN_THREAD_GUARD;
	if (data.propagate_maximum_size == p_propagate) {
		return;
	}
	data.propagate_maximum_size = p_propagate;
	update_maximum_size();
}

bool Control::is_propagating_maximum_size()
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.propagate_maximum_size;
}

void Control::set_block_maximum_size_adjust(bool p_block)
{
	ERR_MAIN_THREAD_GUARD;
	data.block_maximum_size_adjust = p_block;
}

Size2 Control::get_custom_maximum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return data.custom_maximum_size;
}

Size2 Control::get_maximum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	Vector2 ms = Vector2(-1, -1);
	return ms;
}

void Control::_update_maximum_size_cache() const
{
	Size2 maxsize = get_maximum_size();
	if (data.custom_maximum_size.x >= 0) {
		if (maxsize.x >= 0) {
			maxsize.x = MIN(maxsize.x, data.custom_maximum_size.x);
		}
		else {
			maxsize.x = data.custom_maximum_size.x;
		}
	}
	if (data.custom_maximum_size.y >= 0) {
		if (maxsize.y >= 0) {
			maxsize.y = MIN(maxsize.y, data.custom_maximum_size.y);
		}
		else {
			maxsize.y = data.custom_maximum_size.y;
		}
	}

	if (data.parent_maximum_size_cache.x >= 0) {
		if (maxsize.x >= 0) {
			maxsize.x = MIN(maxsize.x, data.parent_maximum_size_cache.x);
		}
		else {
			maxsize.x = data.parent_maximum_size_cache.x;
		}
	}
	if (data.parent_maximum_size_cache.y >= 0) {
		if (maxsize.y >= 0) {
			maxsize.y = MIN(maxsize.y, data.parent_maximum_size_cache.y);
		}
		else {
			maxsize.y = data.parent_maximum_size_cache.y;
		}
	}

	data.maximum_size_cache = maxsize;
	data.maximum_size_valid = true;
}

Size2 Control::get_combined_maximum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	if (!data.maximum_size_valid) {
		_update_maximum_size_cache();
	}
	return data.maximum_size_cache;
}

Size2 Control::get_inner_combined_maximum_size() const { return get_combined_maximum_size(); }

void Control::set_parent_maximum_size_cache(const Size2& p_parent_max)
{
	const Size2 normalized = p_parent_max.maxf(-1.0f);
	if (data.parent_maximum_size_cache == normalized) {
		return;
	}
	data.parent_maximum_size_cache = normalized;
	update_maximum_size();
}

void Control::set_block_minimum_size_adjust(bool p_block)
{
	ERR_MAIN_THREAD_GUARD;
	data.block_minimum_size_adjust = p_block;
}

Size2 Control::get_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	Vector2 ms;
	return ms;
}

void Control::set_custom_minimum_size(const Size2& p_custom) {}

Size2 Control::get_custom_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return data.custom_minimum_size;
}

void Control::_update_desired_size_cache() const
{
	Size2 desired_size = get_desired_size();

	data.desired_size_cache = desired_size;
	data.desired_size_valid = true;
}

Size2 Control::get_bound_desired_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	if (!data.desired_size_valid) {
		_update_desired_size_cache();
	}
	Size2 desired_size = data.desired_size_cache;
	desired_size = desired_size.max(get_combined_minimum_size());
	Size2 max_size = get_combined_maximum_size();
	if (max_size.x >= 0) {
		desired_size.x = MIN(desired_size.x, max_size.x);
	}
	if (max_size.y >= 0) {
		desired_size.y = MIN(desired_size.y, max_size.y);
	}
	return desired_size;
}

Size2 Control::get_desired_size() const { return Size2(); }

void Control::grow_to_desired_size()
{
	ERR_MAIN_THREAD_GUARD;
	if (!is_inside_tree()) {
		return;
	}

	Size2 desired_size = get_bound_desired_size();
	if (desired_size <= get_combined_minimum_size()) {
		return;
	}

	if (data.expanded_by_desired_size) {
		set_size(desired_size);
		data.expanded_by_desired_size = true;
	}
	else if (desired_size.x > get_size().x || desired_size.y > get_size().y) {
		set_size(desired_size);
		data.expanded_by_desired_size = true;
	}
}

bool Control::is_expanded_by_desired_size() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.expanded_by_desired_size;
}

bool Control::is_layout_pending() const
{
	ERR_MAIN_THREAD_GUARD_V(false);
	return data.layout_pending;
}

bool Control::is_layout_pending_in_tree() const
{
	ERR_MAIN_THREAD_GUARD_V(false);
	const Control* current_node = this;
	while (current_node != nullptr) {
		if (current_node->is_layout_pending()) {
			return true;
		}
		current_node = current_node->get_parent_control();
	}
	return false;
}

void Control::layout_pending_start()
{
	ERR_MAIN_THREAD_GUARD;
	data.layout_pending = true;
}

Control* Control::get_layout_pending_control_in_tree() const
{
	Control* current_node = const_cast<Control*>(this);
	while (current_node != nullptr) {
		if (current_node->is_layout_pending()) {
			return current_node;
		}
		current_node = current_node->get_parent_control();
	}
	return nullptr;
}

void Control::_update_minimum_size_cache() const
{
	Size2 minsize = get_minimum_size();
	minsize = minsize.max(data.custom_minimum_size);

	data.minimum_size_cache = minsize;
	data.minimum_size_valid = true;

	// Keep the desired size cache in sync so it will update if needed when the minimum size
	// changes. This is needed for get_bound_desired_size to work correctly.
	data.desired_size_valid = false;
}

Size2 Control::get_combined_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	if (!data.minimum_size_valid) {
		_update_minimum_size_cache();
	}
	return data.minimum_size_cache;
}

Size2 Control::get_bound_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	Size2 min_size = get_combined_minimum_size();
	Size2 max_size = get_combined_maximum_size();

	if (max_size.x >= 0 && min_size.x > max_size.x) {
		min_size.x = max_size.x;
	}
	if (max_size.y >= 0 && min_size.y > max_size.y) {
		min_size.y = max_size.y;
	}

	return min_size;
}

void Control::_clear_size_warning() { data.size_warning = false; }

void Control::set_h_size_flags(uint32_t p_flags) {}

uint32_t Control::get_h_size_flags() const
{
	ERR_READ_THREAD_GUARD_V(SIZE_EXPAND_FILL);
	return data.h_size_flags;
}

void Control::set_v_size_flags(uint32_t p_flags) {}

uint32_t Control::get_v_size_flags() const
{
	ERR_READ_THREAD_GUARD_V(SIZE_EXPAND_FILL);
	return data.v_size_flags;
}

real_t Control::get_stretch_ratio() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return data.expand;
}

bool Control::is_offset_transform_enabled() const { return false; }

Vector2 Control::get_offset_transform_position() const { return Vector2(); }

Vector2 Control::get_offset_transform_position_ratio() const { return Vector2(); }

Vector2 Control::get_offset_transform_scale() const { return Vector2(1, 1); }

real_t Control::get_offset_transform_rotation() const { return 0.0; }

Vector2 Control::get_offset_transform_pivot() const { return Vector2(); }

Vector2 Control::get_offset_transform_pivot_ratio() const { return Vector2(0.5, 0.5); }

bool Control::is_offset_transform_visual_only() const { return true; }

Transform2D Control::get_offset_transform() const { return Transform2D(); }

void Control::accept_event()
{
	ERR_MAIN_THREAD_GUARD;
	if (is_inside_tree()) {
		get_viewport()->_gui_accept_event();
	}
}

bool Control::has_point(const Point2& p_point) const
{
	ERR_READ_THREAD_GUARD_V(false);
	return Rect2(Point2(), get_size()).has_point(p_point);
}

void Control::set_mouse_filter(MouseFilter p_filter) {}

Control::MouseFilter Control::get_mouse_filter() const
{
	ERR_READ_THREAD_GUARD_V(MOUSE_FILTER_IGNORE);
	return data.mouse_filter;
}

Control::MouseFilter Control::get_mouse_filter_with_override() const
{
	ERR_READ_THREAD_GUARD_V(MOUSE_FILTER_IGNORE);
	if (!_is_mouse_filter_enabled()) {
		return MOUSE_FILTER_IGNORE;
	}
	return data.mouse_filter;
}

void Control::set_mouse_behavior_recursive(MouseBehaviorRecursive p_mouse_behavior_recursive)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_mouse_behavior_recursive, 3);
	if (data.mouse_behavior_recursive == p_mouse_behavior_recursive) {
		return;
	}
	data.mouse_behavior_recursive = p_mouse_behavior_recursive;
	_update_mouse_behavior_recursive();
}

Control::MouseBehaviorRecursive Control::get_mouse_behavior_recursive() const
{
	ERR_READ_THREAD_GUARD_V(MOUSE_BEHAVIOR_INHERITED);
	return data.mouse_behavior_recursive;
}

bool Control::_is_mouse_filter_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (data.mouse_behavior_recursive == MOUSE_BEHAVIOR_INHERITED) {
		if (data.parent_control) {
			return data.parent_mouse_behavior_recursive_enabled;
		}
		return true;
	}
	return data.mouse_behavior_recursive == MOUSE_BEHAVIOR_ENABLED;
}

void Control::_update_mouse_behavior_recursive()
{
	if (data.mouse_behavior_recursive == MOUSE_BEHAVIOR_INHERITED) {
		if (data.parent_control) {
			_propagate_mouse_behavior_recursive_recursively(
				data.parent_control->_is_mouse_filter_enabled(), false);
		}
		else {
			_propagate_mouse_behavior_recursive_recursively(true, false);
		}
	}
	else {
		_propagate_mouse_behavior_recursive_recursively(
			data.mouse_behavior_recursive == MOUSE_BEHAVIOR_ENABLED, false);
	}
	if (get_viewport()) {
		get_viewport()->_gui_update_mouse_over();
	}
}

void Control::set_force_pass_scroll_events(bool p_force_pass_scroll_events)
{
	ERR_MAIN_THREAD_GUARD;
	data.force_pass_scroll_events = p_force_pass_scroll_events;
}

bool Control::is_force_pass_scroll_events() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.force_pass_scroll_events;
}

void Control::warp_mouse(const Point2& p_position)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());
	get_viewport()->warp_mouse(get_global_transform_with_canvas().xform(p_position));
}

void Control::accessibility_drop()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());
	ERR_FAIL_COND(!get_viewport()->gui_is_dragging());

	get_viewport()->gui_perform_drop_at(Vector2(Math::INF, Math::INF), this);

	queue_accessibility_update();
}

String Control::get_accessibility_container_name(const Node* p_node) const
{
	String ret;
	if (data.parent_control) {
		ret = data.parent_control->get_accessibility_container_name(this);
	}
	return ret;
}

void Control::set_accessibility_description(const String& p_description)
{
	ERR_THREAD_GUARD
	if (data.accessibility_description != p_description) {
		data.accessibility_description = p_description;
		queue_accessibility_update();
	}
}

void Control::set_accessibility_live(AccessibilityServerEnums::AccessibilityLiveMode p_mode)
{
	ERR_THREAD_GUARD
	if (data.accessibility_live != p_mode) {
		data.accessibility_live = p_mode;
		queue_accessibility_update();
	}
}

AccessibilityServerEnums::AccessibilityLiveMode Control::get_accessibility_live() const
{
	return data.accessibility_live;
}

void Control::set_drag_preview(Control* p_control)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());
	ERR_FAIL_COND(!get_viewport()->gui_is_dragging());
	get_viewport()->_gui_set_drag_preview(this, p_control);
}

bool Control::is_drag_successful() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return is_inside_tree() && get_viewport()->gui_is_drag_successful();
}

void Control::set_focus_mode(FocusMode p_focus_mode)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_focus_mode, 4);

	if (is_inside_tree() && p_focus_mode == FOCUS_NONE && data.focus_mode != FOCUS_NONE &&
		has_focus()) {
		release_focus();
	}

	if (data.focus_mode == p_focus_mode) {
		return;
	}
	data.focus_mode = p_focus_mode;
	queue_accessibility_update();
}

Control::FocusMode Control::get_focus_mode() const
{
	ERR_READ_THREAD_GUARD_V(FOCUS_NONE);
	return data.focus_mode;
}

Control::FocusMode Control::get_focus_mode_with_override() const
{
	ERR_READ_THREAD_GUARD_V(FOCUS_NONE);
	if (!_is_focus_mode_enabled()) {
		return FOCUS_NONE;
	}
	return data.focus_mode;
}

void Control::set_focus_behavior_recursive(FocusBehaviorRecursive p_focus_behavior_recursive)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_focus_behavior_recursive, 3);
	if (data.focus_behavior_recursive == p_focus_behavior_recursive) {
		return;
	}
	data.focus_behavior_recursive = p_focus_behavior_recursive;
	_update_focus_behavior_recursive();
	queue_accessibility_update();
}

Control::FocusBehaviorRecursive Control::get_focus_behavior_recursive() const
{
	ERR_READ_THREAD_GUARD_V(FOCUS_BEHAVIOR_INHERITED);
	return data.focus_behavior_recursive;
}

void Control::add_child_notify(Node* p_child) {}

void Control::remove_child_notify(Node* p_child) {}

bool Control::_is_focusable() const
{
	bool ac_enabled = is_inside_tree() && SceneTree::is_accessibility_enabled();
	return (is_visible_in_tree() &&
			((get_focus_mode_with_override() == FOCUS_ALL) ||
				(get_focus_mode_with_override() == FOCUS_CLICK) ||
				(ac_enabled && get_focus_mode_with_override() == FOCUS_ACCESSIBILITY)));
}

bool Control::_is_focus_mode_enabled() const
{
	if (data.focus_behavior_recursive == FOCUS_BEHAVIOR_INHERITED) {
		if (data.parent_control) {
			return data.parent_focus_behavior_recursive_enabled;
		}
		return true;
	}
	return data.focus_behavior_recursive == FOCUS_BEHAVIOR_ENABLED;
}

void Control::_update_focus_behavior_recursive()
{
	if (data.focus_behavior_recursive == FOCUS_BEHAVIOR_INHERITED) {
		Control* parent = get_parent_control();
		if (parent) {
			_propagate_focus_behavior_recursive_recursively(
				parent->_is_focus_mode_enabled(), false);
		}
		else {
			_propagate_focus_behavior_recursive_recursively(true, false);
		}
	}
	else {
		_propagate_focus_behavior_recursive_recursively(
			data.focus_behavior_recursive == FOCUS_BEHAVIOR_ENABLED, false);
	}
}

bool Control::has_focus(bool p_ignore_hidden_focus) const
{
	ERR_READ_THREAD_GUARD_V(false);
	return is_inside_tree() && get_viewport()->_gui_control_has_focus(this, p_ignore_hidden_focus);
}

void Control::grab_focus(bool p_hide_focus)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());

	if (get_focus_mode_with_override() == FOCUS_ACCESSIBILITY) {
		if (!SceneTree::is_accessibility_enabled()) {
			WARN_PRINT(
				"This control can grab focus only when screen reader is active. Use "
				"set_focus_mode() and set_focus_behavior_recursive() to allow a control to get "
				"focus. Use get_tree().is_accessibility_enabled() to check screen-reader state.");
			return;
		}
	}

	if (get_focus_mode_with_override() == FOCUS_NONE) {
		WARN_PRINT("This control can't grab focus. Use set_focus_mode() and "
				   "set_focus_behavior_recursive() to allow a control to get focus.");
		return;
	}

	get_viewport()->_gui_control_grab_focus(this, p_hide_focus);
}

void Control::grab_click_focus()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());

	get_viewport()->_gui_grab_click_focus(this);
}

void Control::release_focus()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());

	if (!has_focus()) {
		return;
	}

	get_viewport()->gui_release_focus();
}

void Control::set_focus_neighbor(Side p_side, const NodePath& p_neighbor)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_side, 4);
	data.focus_neighbor[p_side] = p_neighbor;
}

NodePath Control::get_focus_neighbor(Side p_side) const
{
	ERR_READ_THREAD_GUARD_V(NodePath());
	ERR_FAIL_INDEX_V((int)p_side, 4, NodePath());
	return data.focus_neighbor[p_side];
}

void Control::set_focus_next(const NodePath& p_next)
{
	ERR_MAIN_THREAD_GUARD;
	data.focus_next = p_next;
}

NodePath Control::get_focus_next() const
{
	ERR_READ_THREAD_GUARD_V(NodePath());
	return data.focus_next;
}

void Control::set_focus_previous(const NodePath& p_prev)
{
	ERR_MAIN_THREAD_GUARD;
	data.focus_prev = p_prev;
}

NodePath Control::get_focus_previous() const
{
	ERR_READ_THREAD_GUARD_V(NodePath());
	return data.focus_prev;
}

#define MAX_NEIGHBOR_SEARCH_COUNT 512

Control* Control::find_valid_focus_neighbor(Side p_side) const
{
	return const_cast<Control*>(this)->_get_focus_neighbor(p_side);
}

void Control::set_default_cursor_shape(CursorShape p_shape)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(int(p_shape), DisplayServerEnums::CURSOR_MAX);

	if (data.default_cursor == p_shape) {
		return;
	}
	data.default_cursor = p_shape;

	if (!is_inside_tree()) {
		return;
	}
	if (!get_global_rect().has_point(get_global_mouse_position())) {
		return;
	}

	// Display the new cursor shape instantly.
	get_viewport()->update_mouse_cursor_state();
}

Control::CursorShape Control::get_default_cursor_shape() const
{
	ERR_READ_THREAD_GUARD_V(CURSOR_ARROW);
	return data.default_cursor;
}

Control::CursorShape Control::get_cursor_shape(const Point2& p_pos) const
{
	ERR_READ_THREAD_GUARD_V(CURSOR_ARROW);
	return data.default_cursor;
}

bool Control::is_visibility_clip_disabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.disable_visibility_clip;
}

bool Control::is_clipping_contents()
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.clip_contents;
}

void Control::_theme_changed()
{
	if (is_inside_tree()) {
		data.theme_owner->propagate_theme_changed(this, this, true, false);
	}
}

void Control::_invalidate_theme_cache()
{
	data.theme_icon_cache.clear();
	data.theme_style_cache.clear();
	data.theme_font_cache.clear();
	data.theme_font_size_cache.clear();
	data.theme_color_cache.clear();
	data.theme_constant_cache.clear();
}

void Control::_update_theme_item_cache()
{
	ThemeDB::update_class_instance_items(this);
}

void Control::set_theme_owner_node(Node* p_node)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_owner->set_owner_node(p_node);
}

Node* Control::get_theme_owner_node() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return data.theme_owner->get_owner_node();
}

bool Control::has_theme_owner_node() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.theme_owner->has_owner_node();
}

void Control::set_theme_context(ThemeContext* p_context, bool p_propagate)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_owner->set_owner_context(p_context, p_propagate);
}

Ref<Theme> Control::get_theme() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Theme>());
	return data.theme;
}

void Control::set_theme_type_variation(const String& p_theme_type) {}

String Control::get_theme_type_variation() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return data.theme_type_variation;
}

#ifdef TOOLS_ENABLED
Ref<Texture2D> Control::get_editor_theme_icon(const String& p_name) const
{
	return get_theme_icon(p_name, SNAME("EditorIcons"));
}
#endif // TOOLS_ENABLED

void Control::add_theme_style_override(const String& p_name, StyleBox* rp_style) {}

void Control::add_theme_font_override(const String& p_name, Font* rp_font) {}

void Control::add_theme_font_size_override(const String& p_name, int p_font_size)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_font_size_override[p_name] = p_font_size;
	_notify_theme_override_changed();
}

void Control::add_theme_color_override(const String& p_name, const Color& p_color)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_color_override[p_name] = p_color;
	_notify_theme_override_changed();
}

Color Control::get_theme_color(const String& p_name, const String& p_theme_type) const
{
	return Color();
}

void Control::add_theme_constant_override(const String& p_name, int p_constant)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_constant_override[p_name] = p_constant;
	_notify_theme_override_changed();
}

void Control::remove_theme_font_size_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_font_size_override.erase(p_name);
	_notify_theme_override_changed();
}

int Control::get_theme_font_size(const String& p_name, const String& p_theme_type) const
{
	return 0;
}

Ref<StyleBox> Control::get_theme_stylebox(
	const String& p_name, const String& p_theme_type) const
{
	Ref<StyleBox> sb = memnew(StyleBox);
	return sb;
}

Ref<Font> Control::get_theme_font(const String& p_name, const String& p_theme_type) const
{
	Ref<Font> font = memnew(Font);
	return font;
}

void Control::remove_theme_color_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_color_override.erase(p_name);
	_notify_theme_override_changed();
}

int Control::get_theme_constant(const String& p_name, const String& p_theme_type) const
{
	return 0;
}

void Control::remove_theme_constant_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_constant_override.erase(p_name);
	_notify_theme_override_changed();
}

bool Control::has_theme_icon_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<Texture2D>* tex = data.theme_icon_override.getptr(p_name);
	return tex != nullptr;
}

bool Control::has_theme_stylebox_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<StyleBox>* style = data.theme_style_override.getptr(p_name);
	return style != nullptr;
}

bool Control::has_theme_font_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<Font>* font = data.theme_font_override.getptr(p_name);
	return font != nullptr;
}

bool Control::has_theme_font_size_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const int* font_size = data.theme_font_size_override.getptr(p_name);
	return font_size != nullptr;
}

bool Control::has_theme_color_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Color* color = data.theme_color_override.getptr(p_name);
	return color != nullptr;
}

bool Control::has_theme_constant_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const int* constant = data.theme_constant_override.getptr(p_name);
	return constant != nullptr;
}

bool Control::has_theme_stylebox(const String& p_name, const String& p_theme_type) const
{
	return true;
}

float Control::get_theme_default_base_scale() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return data.theme_owner->get_theme_default_base_scale();
}

Ref<Font> Control::get_theme_default_font() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Font>());
	return data.theme_owner->get_theme_default_font();
}

int Control::get_theme_default_font_size() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return data.theme_owner->get_theme_default_font_size();
}

void Control::begin_bulk_theme_override()
{
	ERR_MAIN_THREAD_GUARD;
	data.bulk_theme_override = true;
}

void Control::end_bulk_theme_override()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!data.bulk_theme_override);

	data.bulk_theme_override = false;
	_notify_theme_override_changed();
}

void Control::set_layout_direction(Control::LayoutDirection p_direction)
{
	ERR_MAIN_THREAD_GUARD;
	if (data.layout_dir == p_direction) {
		return;
	}
	ERR_FAIL_INDEX(p_direction, LAYOUT_DIRECTION_MAX);

	data.layout_dir = p_direction;

	propagate_notification(NOTIFICATION_LAYOUT_DIRECTION_CHANGED);
}

bool Control::is_layout_rtl() const { return false; }

void Control::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) const
{
}

Control* Control::make_custom_tooltip(const String& p_text) const
{
	Control* c = memnew(Control);
	return c;
}

Control::LayoutDirection Control::get_layout_direction() const
{
	ERR_READ_THREAD_GUARD_V(LAYOUT_DIRECTION_INHERITED);
	return data.layout_dir;
}

bool Control::is_localizing_numeral_system() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.localize_numeral_system;
}

#ifndef DISABLE_DEPRECATED
void Control::set_auto_translate(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	set_auto_translate_mode(p_enable ? AUTO_TRANSLATE_MODE_ALWAYS : AUTO_TRANSLATE_MODE_DISABLED);
}

bool Control::is_auto_translating() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return can_auto_translate();
}
#endif // DISABLE_DEPRECATED

void Control::set_tooltip_auto_translate_mode(AutoTranslateMode p_mode)
{
	ERR_MAIN_THREAD_GUARD;
	data.tooltip_auto_translate_mode = p_mode;
}

Node::AutoTranslateMode Control::get_tooltip_auto_translate_mode() const
{
	ERR_READ_THREAD_GUARD_V(AUTO_TRANSLATE_MODE_INHERIT);
	return data.tooltip_auto_translate_mode;
}

Node::AutoTranslateMode Control::get_tooltip_auto_translate_mode_at(const Vector2& p_at) const
{
	ERR_READ_THREAD_GUARD_V(AUTO_TRANSLATE_MODE_INHERIT);
	return get_tooltip_auto_translate_mode();
}

String Control::get_tooltip_text() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return data.tooltip;
}

void Control::set_translation_context(const String& p_context)
{
	ERR_MAIN_THREAD_GUARD;
	data.translation_context = p_context;
}

String Control::get_translation_context() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return data.translation_context;
}

String Control::_get_translation_context_with_override(const String& p_context) const
{
	if (p_context.is_empty()) {
		return data.translation_context;
	}
	return p_context;
}

String Control::accessibility_get_contextual_info() const
{
	ERR_READ_THREAD_GUARD_V(String());
	String ret;
	return ret;
}


void Control::_size_changed() {}

void Control::_notify_theme_override_changed() {}

Ref<Texture2D> Control::get_theme_icon(
	const String& p_name, const String& p_theme_type) const
{
	Ref<Texture2D> t = memnew(Texture2D);
	return t;
}

void Control::set_stretch_ratio(real_t p_ratio) {}

bool Control::has_theme_icon(String const&, String const&) const {}

void Control::add_theme_icon_override(String const&, Texture2D*) {}

void Control::set_shortcut_context(Node const*) {}

void Control::_propagate_mouse_behavior_recursive_recursively(bool, bool) {}

void Control::_propagate_focus_behavior_recursive_recursively(bool, bool) {}

String Control::get_accessibility_name() const { return String(); }

void Control::update_maximum_size() {}

void Control::set_rotation(float) {}

void Control::set_clip_contents(bool) {}

void Control::remove_theme_style_override(String const&) {}

void Control::_notification(int) {}

void Control::set_theme(Ref<Theme> const&) {}

void Control::set_scale(Vector2 const&) {}

void Control::set_pivot_offset(Vector2 const&) {}

void Control::set_pivot_offset_ratio(Vector2 const&) {}

void Control::set_offset_transform_visual_only(bool) {}

void Control::set_offset_transform_scale(Vector2 const&) {}

void Control::set_offset_transform_pivot_ratio(Vector2 const&) {}

void Control::set_offset_transform_enabled(bool) {}

bool Control::has_theme_color(String const&, String const&) const { return false; }

PackedStringArray Control::get_accessibility_configuration_warnings() const
{
	return PackedStringArray();
}

Control::LayoutMode Control::_get_layout_mode() const
{
	if (data.stored_layout_mode != LAYOUT_MODE_UNCONTROLLED) {
		return data.stored_layout_mode;
	}
	if (!is_inside_tree()) {
		return LAYOUT_MODE_POSITION;
	}
	if (data.anchor[SIDE_LEFT] != 0.0 || data.anchor[SIDE_TOP] != 0.0 ||
		data.anchor[SIDE_RIGHT] != 0.0 || data.anchor[SIDE_BOTTOM] != 0.0) {
		return LAYOUT_MODE_ANCHORS;
	}
	return LAYOUT_MODE_POSITION;
}

Control* Control::_get_focus_neighbor(Side, int) { return nullptr; }

void Control::update_minimum_size()
{
	data.minimum_size_valid = false;
}

void Control::set_layout_type(LayoutType p_type)
{
	if (layout_type == p_type) {
		return;
	}
	layout_type = p_type;
	if (p_type != LAYOUT_NONE) {
		set_mouse_filter(MOUSE_FILTER_PASS);
	}
	queue_sort();
	update_minimum_size();
}

void Control::queue_sort()
{
	if (!is_inside_tree() || layout_pending_sort) {
		return;
	}
	layout_pending_sort = true;
}

void Control::fit_child_in_rect(Control* p_child, const Rect2& p_rect)
{
	ERR_FAIL_NULL(p_child);
	ERR_FAIL_COND(p_child->get_parent() != this);
	p_child->set_rect(p_rect);
}

Control* Control::as_sortable_control(
	Node* p_node, SortableVisibilityMode p_visibility_mode) const
{
	Control* c = dynamic_cast<Control*>(p_node);
	if (!c || c->is_set_as_top_level()) {
		return nullptr;
	}
	if (p_visibility_mode == SORTABLE_VISIBILITY_VISIBLE && !c->is_visible()) {
		return nullptr;
	}
	if (p_visibility_mode == SORTABLE_VISIBILITY_VISIBLE_IN_TREE &&
		!c->is_visible_in_tree()) {
		return nullptr;
	}
	return c;
}

Control* Control::add_spacer(bool p_begin)
{
	Control* c = memnew(Control);
	c->set_mouse_filter(MOUSE_FILTER_PASS);
	if (layout_orientation == VERTICAL) {
		c->set_v_size_flags(SIZE_EXPAND_FILL);
	}
	else {
		c->set_h_size_flags(SIZE_EXPAND_FILL);
	}
	add_child(c);
	if (p_begin) {
		move_child(c, 0);
	}
	return c;
}

Control* Control::create_box(Orientation p_orientation, AlignmentMode p_alignment)
{
	Control* c = memnew(Control);
	c->layout_type = LAYOUT_BOX;
	c->layout_orientation = p_orientation;
	c->layout_alignment = p_alignment;
	c->set_mouse_filter(MOUSE_FILTER_PASS);
	return c;
}

Control* Control::create_grid(int p_columns)
{
	Control* c = memnew(Control);
	c->layout_type = LAYOUT_GRID;
	c->layout_columns = MAX(1, p_columns);
	c->set_mouse_filter(MOUSE_FILTER_PASS);
	return c;
}

Control* Control::create_flow(Orientation p_orientation)
{
	Control* c = memnew(Control);
	c->layout_type = LAYOUT_FLOW;
	c->layout_orientation = p_orientation;
	c->set_mouse_filter(MOUSE_FILTER_PASS);
	return c;
}

Control* Control::create_margin(int p_left, int p_top, int p_right, int p_bottom)
{
	Control* c = memnew(Control);
	c->layout_type = LAYOUT_MARGIN;
	c->layout_margins[SIDE_LEFT] = p_left;
	c->layout_margins[SIDE_TOP] = p_top;
	c->layout_margins[SIDE_RIGHT] = p_right;
	c->layout_margins[SIDE_BOTTOM] = p_bottom;
	c->set_mouse_filter(MOUSE_FILTER_PASS);
	return c;
}

Vector<int> Control::get_allowed_size_flags_horizontal() const
{
	return {SIZE_FILL, SIZE_EXPAND, SIZE_SHRINK_BEGIN, SIZE_SHRINK_CENTER, SIZE_SHRINK_END};
}

Vector<int> Control::get_allowed_size_flags_vertical() const
{
	return {SIZE_FILL, SIZE_EXPAND, SIZE_SHRINK_BEGIN, SIZE_SHRINK_CENTER, SIZE_SHRINK_END};
}

// --- control.compat.inc ---

#ifndef DISABLE_DEPRECATED

bool Control::_has_focus_bind_compat_110250() const { return has_focus(false); }

void Control::_grab_focus_bind_compat_110250() { return grab_focus(false); }

void Control::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

Button::DrawMode Button::get_draw_mode() const
{
	if (disabled) {
		return DRAW_DISABLED;
	}

	if (in_shortcut_feedback) {
		return DRAW_HOVER_PRESSED;
	}

	if (!press_attempt && hovering) {
		if (button_pressed) {
			return DRAW_HOVER_PRESSED;
		}
		return DRAW_HOVER;
	}
	else {
		bool pressing;
		if (press_attempt) {
			pressing = (pressing_inside || keep_pressed_outside);
			if (button_pressed) {
				pressing = !pressing;
			}
		}
		else {
			pressing = button_pressed;
		}

		return pressing ? DRAW_PRESSED : DRAW_NORMAL;
	}
}

void Button::set_style(Style p_style)
{
	if (style == p_style) {
		return;
	}
	style = p_style;
	if (style == STYLE_CHECK_BOX || style == STYLE_CHECK_BUTTON) {
		set_toggle_mode(true);
	}
	else if (style == STYLE_LINK) {
		if (link_text_buf.is_null()) {
			link_text_buf.instantiate();
		}
		set_focus_mode(FOCUS_ACCESSIBILITY);
		set_default_cursor_shape(CURSOR_POINTING_HAND);
	}
	update_minimum_size();
	queue_redraw();
	queue_accessibility_update();
}

void Button::set_pressed(bool p_pressed)
{
	if (!toggle_mode) {
		return;
	}
	if (button_pressed == p_pressed) {
		return;
	}
	button_pressed = p_pressed;
	queue_redraw();
	queue_accessibility_update();
}

void Button::set_pressed_no_signal(bool p_pressed)
{
	if (button_pressed == p_pressed) {
		return;
	}
	button_pressed = p_pressed;
	queue_redraw();
}

void Button::set_toggle_mode(bool p_on)
{
	if (!p_on) {
		set_pressed(false);
	}
	toggle_mode = p_on;
	queue_accessibility_update();
	update_configuration_warnings();
}

void Button::set_disabled(bool p_disabled)
{
	if (disabled == p_disabled) {
		return;
	}
	disabled = p_disabled;
	if (p_disabled) {
		if (!toggle_mode) {
			button_pressed = false;
		}
		press_attempt = false;
		pressing_inside = false;
	}
	queue_redraw();
	queue_accessibility_update();
}

void Button::set_shortcut_in_tooltip(bool p_on)
{
	if (shortcut_in_tooltip != p_on) {
		shortcut_in_tooltip = p_on;
		queue_accessibility_update();
	}
}

void Button::set_shortcut(const Ref<Shortcut>& p_shortcut)
{
	if (shortcut != p_shortcut) {
		shortcut = p_shortcut;
		set_process_shortcut_input(shortcut.is_valid());
		queue_accessibility_update();
	}
}

void Button::set_button_group(const Ref<ButtonGroup>& p_group)
{
	if (button_group.is_valid()) {
		button_group->buttons.erase(this);
	}
	button_group = p_group;
	if (button_group.is_valid()) {
		button_group->buttons.insert(this);
	}
	queue_redraw();
	update_configuration_warnings();
}

void Button::pressed()
{
	if (style == STYLE_LINK && !uri.is_empty()) {
		OS::shell_open(uri);
	}
}

void Button::toggled(bool p_pressed) {}

void Button::set_uri(const String& p_uri)
{
	if (uri != p_uri) {
		uri = p_uri;
		queue_accessibility_update();
	}
}

void Button::set_swatch_color(const Color& p_color)
{
	swatch_color = p_color;
	queue_redraw();
	queue_accessibility_update();
}

bool Button::has_point(const Point2& p_point) const
{
	if (style == STYLE_TEXTURE && tex_click_mask.is_valid()) {
		Point2 point = p_point;
		Rect2 rect;
		Size2 mask_size = tex_click_mask->get_size();

		if (!tex_position_rect.has_area()) {
			rect.size = mask_size;
		}
		else if (tex_tile) {
			rect.size = mask_size;
			if (tex_position_rect.has_point(point)) {
				int cols = (int)Math::ceil(tex_position_rect.size.x / mask_size.x);
				int rows = (int)Math::ceil(tex_position_rect.size.y / mask_size.y);
				int col = (int)(point.x / mask_size.x) % cols;
				int row = (int)(point.y / mask_size.y) % rows;
				point.x -= mask_size.x * col;
				point.y -= mask_size.y * row;
			}
		}
		else {
			Point2 ofs = tex_position_rect.position;
			Size2 scale = mask_size / tex_position_rect.size;

			if (tex_stretch_mode == STRETCH_KEEP_ASPECT_COVERED) {
				float min = MIN(scale.x, scale.y);
				scale.x = min;
				scale.y = min;
				ofs -= tex_texture_region.position / min;
			}

			point -= ofs;
			point *= scale;

			rect.position = tex_texture_region.position.maxf(0);
			rect.size = mask_size.min(tex_texture_region.size);
		}

		if (!rect.has_point(point)) {
			return false;
		}

		Point2i p = point;
		return tex_click_mask->get_bitv(p);
	}

	ERR_READ_THREAD_GUARD_V(false);
	Rect2 rect = Rect2(Point2(), get_size()).grow(click_margin);
	return rect.has_area() && rect.has_point(p_point);
}

Control::CursorShape Button::get_cursor_shape(const Point2& p_pos) const
{
	if (style == STYLE_LINK) {
		return is_disabled() ? CURSOR_ARROW : get_default_cursor_shape();
	}
	return Control::get_cursor_shape(p_pos);
}

PackedStringArray Button::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();

	if (button_group.is_valid() && !toggle_mode) {
		warnings.push_back(RTR("ButtonGroup is intended to be used only with buttons that have "
							   "toggle_mode set to true."));
	}

	return warnings;
}

Size2 Button::_get_check_icon_size() const
{
	Size2 tex_size;
	if (style == STYLE_CHECK_BOX) {
		const Ref<Texture2D> candidates[] = {tc_checked, tc_unchecked,
			tc_radio_checked, tc_radio_unchecked, tc_checked_disabled,
			tc_unchecked_disabled, tc_radio_checked_disabled,
			tc_radio_unchecked_disabled};
		for (const Ref<Texture2D>& tex : candidates) {
			if (tex.is_valid()) {
				tex_size = tex_size.max(tex->get_size());
			}
		}
	}
	else if (style == STYLE_CHECK_BUTTON) {
		Ref<Texture2D> on_tex = is_layout_rtl()
									? (is_disabled() ? tc_checked_disabled_mirrored
													 : tc_checked_mirrored)
									: (is_disabled() ? tc_checked_disabled
													 : tc_checked);
		Ref<Texture2D> off_tex = is_layout_rtl()
									 ? (is_disabled() ? tc_unchecked_disabled_mirrored
													  : tc_unchecked_mirrored)
									 : (is_disabled() ? tc_unchecked_disabled
													  : tc_unchecked);
		if (on_tex.is_valid()) {
			tex_size = on_tex->get_size();
		}
		if (off_tex.is_valid()) {
			tex_size = tex_size.max(off_tex->get_size());
		}
	}
	return _fit_icon_size(tex_size);
}

Size2 Button::get_minimum_size() const
{
	if (style == STYLE_LINK) {
		Size2 minsize = link_text_buf.is_valid() ? link_text_buf->get_size() : Size2();
		if (overrun_behavior != TextServer::OVERRUN_NO_TRIMMING) {
			minsize.width = 0;
		}
		return minsize;
	}

	if (style == STYLE_TEXTURE) {
		Size2 rscale = Control::get_minimum_size();
		if (!tex_ignore_texture_size) {
			if (tex_normal.is_valid()) {
				rscale = tex_normal->get_size();
			}
			else if (tex_pressed.is_valid()) {
				rscale = tex_pressed->get_size();
			}
			else if (tex_hover.is_valid()) {
				rscale = tex_hover->get_size();
			}
			else if (tex_click_mask.is_valid()) {
				rscale = tex_click_mask->get_size();
			}
			else {
				rscale = Size2();
			}
		}
		return rscale.abs();
	}

	if (style == STYLE_COLOR_SWATCH) {
		return Control::get_minimum_size();
	}

	Ref<Texture2D> _icon = icon;
	if (_icon.is_null() && has_theme_icon(SNAME("icon"))) {
		_icon = tc_icon;
	}

	Size2 minsize = get_minimum_size_for_text_and_icon("", _icon);

	if (style == STYLE_CHECK_BOX || style == STYLE_CHECK_BUTTON) {
		const Size2 tex_size = _get_check_icon_size();
		if (tex_size.width > 0 || tex_size.height > 0) {
			const Size2 padding = _get_largest_stylebox_size();
			Size2 content_size = minsize - padding;
			if (content_size.width > 0 && tex_size.width > 0) {
				content_size.width += MAX(0, tc_h_separation);
			}
			content_size.width += tex_size.width;
			content_size.height = MAX(content_size.height, tex_size.height);
			minsize = content_size + padding;
		}
	}

	return minsize;
}

void Button::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ACCESSIBILITY_UPDATE: {
		RID ae = get_accessibility_element();
		ERR_FAIL_COND(ae.is_null());

		if (style == STYLE_CHECK_BOX) {
			AccessibilityServer::update_set_role(ae,
				is_radio() ? AccessibilityServerEnums::AccessibilityRole::ROLE_RADIO_BUTTON
						   : AccessibilityServerEnums::AccessibilityRole::ROLE_CHECK_BOX);
		}
		else if (style == STYLE_CHECK_BUTTON) {
			AccessibilityServer::update_set_role(
				ae, AccessibilityServerEnums::AccessibilityRole::ROLE_CHECK_BUTTON);
		}
		else {
			AccessibilityServer::update_set_role(
				ae, AccessibilityServerEnums::AccessibilityRole::ROLE_BUTTON);
			if (style == STYLE_COLOR_SWATCH) {
				AccessibilityServer::update_set_color_value(ae, swatch_color);
			}
		}
	} break;

	case NOTIFICATION_THEME_CHANGED:
	case NOTIFICATION_LAYOUT_DIRECTION_CHANGED:
	case NOTIFICATION_TRANSLATION_CHANGED: {
		if (style == STYLE_CHECK_BOX) {
			const float w = _get_check_icon_size().width;
			_set_internal_margin(SIDE_LEFT, is_layout_rtl() ? 0.f : w);
			_set_internal_margin(SIDE_RIGHT, is_layout_rtl() ? w : 0.f);
		}
		else if (style == STYLE_CHECK_BUTTON) {
			const float w = _get_check_icon_size().width;
			_set_internal_margin(SIDE_LEFT, is_layout_rtl() ? w : 0.f);
			_set_internal_margin(SIDE_RIGHT, is_layout_rtl() ? 0.f : w);
		}
	} break;

	case NOTIFICATION_DRAW: {
		if (style == STYLE_TEXTURE) {
			DrawMode draw_mode = get_draw_mode();
			Ref<Texture2D> texdraw;

			switch (draw_mode) {
			case DRAW_NORMAL:
				texdraw = tex_normal;
				break;
			case DRAW_HOVER_PRESSED:
			case DRAW_PRESSED:
				texdraw = tex_pressed.is_valid()
							  ? tex_pressed
							  : (tex_hover.is_valid() ? tex_hover : tex_normal);
				break;
			case DRAW_HOVER:
				texdraw = tex_hover.is_valid()
							  ? tex_hover
							  : ((tex_pressed.is_valid() && is_pressed()) ? tex_pressed
																			   : tex_normal);
				break;
			case DRAW_DISABLED:
				texdraw = tex_disabled.is_valid() ? tex_disabled : tex_normal;
				break;
			}

			Point2 ofs;
			Size2 size;
			bool draw_focus = (has_focus(true) && tex_focused.is_valid());
			bool draw_focus_only = draw_focus && texdraw.is_null();
			if (draw_focus_only) {
				texdraw = tex_focused;
			}

			if (texdraw.is_valid() || tex_click_mask.is_valid()) {
				const Size2 texdraw_size = texdraw.is_valid()
											   ? texdraw->get_size()
											   : Size2(tex_click_mask->get_size());
				size = texdraw_size;
				tex_texture_region = Rect2(Point2(), texdraw_size);
				tex_tile = false;

				switch (tex_stretch_mode) {
				case STRETCH_KEEP:
					break;
				case STRETCH_SCALE:
					size = get_size();
					break;
				case STRETCH_TILE:
					size = get_size();
					tex_tile = true;
					break;
				case STRETCH_KEEP_CENTERED:
					ofs = (get_size() - texdraw_size) / 2;
					break;
				case STRETCH_KEEP_ASPECT_CENTERED:
				case STRETCH_KEEP_ASPECT: {
					Size2 _size = get_size();
					float tex_width = texdraw_size.width * _size.height / texdraw_size.height;
					float tex_height = _size.height;
					if (tex_width > _size.width) {
						tex_width = _size.width;
						tex_height = texdraw_size.height * tex_width / texdraw_size.width;
					}
					if (tex_stretch_mode == STRETCH_KEEP_ASPECT_CENTERED) {
						ofs.x = (_size.width - tex_width) / 2;
						ofs.y = (_size.height - tex_height) / 2;
					}
					size.width = tex_width;
					size.height = tex_height;
				} break;
				case STRETCH_KEEP_ASPECT_COVERED: {
					size = get_size();
					Size2 scale_size = size / texdraw_size;
					float scale = MAX(scale_size.width, scale_size.height);
					Size2 scaled_tex_size = texdraw_size * scale;
					Point2 ofs2 = ((scaled_tex_size - size) / scale).abs() / 2.0f;
					tex_texture_region = Rect2(ofs2, size / scale);
				} break;
				}

				tex_position_rect = Rect2(ofs, size);
				size.width *= tex_hflip ? -1.0f : 1.0f;
				size.height *= tex_vflip ? -1.0f : 1.0f;

				if (!draw_focus_only && texdraw.is_valid()) {
					if (tex_tile) {
						draw_texture_rect(texdraw.ptr(), Rect2(ofs, size), true);
					}
					else {
						draw_texture_rect_region(
							texdraw.ptr(), Rect2(ofs, size), tex_texture_region);
					}
				}
			}
			else {
				tex_position_rect = Rect2();
			}

			if (draw_focus) {
				draw_texture_rect(tex_focused.ptr(), Rect2(ofs, size), false);
			}
		}
		else if (style == STYLE_COLOR_SWATCH) {
			draw_rect(Rect2(Point2(), get_size()), swatch_color);
		}
	} break;
	}
}

void Button::_set_internal_margin(Side p_side, float p_value)
{
	_internal_margin[p_side] = p_value;
}

String Button::_get_translated_text(const String& p_text) const { return String(); }

void Button::_queue_update_size_cache() {}

void Button::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_max_style_size = Vector2();
	tc_style_margin_left = 0;
	tc_style_margin_right = 0;
	tc_style_margin_top = 0;
	tc_style_margin_bottom = 0;

	const bool rtl = is_layout_rtl();
	if (rtl && has_theme_stylebox(SNAME("normal_mirrored"))) {
		_update_style_margins(tc_normal_mirrored);
	}
	else if (tc_normal.is_valid()) {
		_update_style_margins(tc_normal);
	}
	if (has_theme_stylebox("hover_pressed")) {
		if (rtl && has_theme_stylebox(SNAME("hover_pressed_mirrored"))) {
			_update_style_margins(tc_hover_pressed_mirrored);
		}
		else if (tc_hover_pressed.is_valid()) {
			_update_style_margins(tc_hover_pressed);
		}
	}
	if (rtl && has_theme_stylebox(SNAME("pressed_mirrored"))) {
		_update_style_margins(tc_pressed_mirrored);
	}
	else if (tc_pressed.is_valid()) {
		_update_style_margins(tc_pressed);
	}
	if (rtl && has_theme_stylebox(SNAME("hover_mirrored"))) {
		_update_style_margins(tc_hover_mirrored);
	}
	else if (tc_hover.is_valid()) {
		_update_style_margins(tc_hover);
	}
	if (rtl && has_theme_stylebox(SNAME("disabled_mirrored"))) {
		_update_style_margins(tc_disabled_mirrored);
	}
	else if (tc_disabled.is_valid()) {
		_update_style_margins(tc_disabled);
	}
	tc_max_style_size = tc_max_style_size.max(
		Vector2(tc_style_margin_left + tc_style_margin_right,
			tc_style_margin_top + tc_style_margin_bottom));
}

Size2 Button::_get_largest_stylebox_size() const { return tc_max_style_size; }

Ref<StyleBox> Button::_get_current_stylebox() const
{
	Ref<StyleBox> stylebox = tc_normal;
	const bool rtl = is_layout_rtl();

	switch (get_draw_mode()) {
	case DRAW_NORMAL: {
		stylebox = (rtl && has_theme_stylebox(SNAME("normal_mirrored")))
					   ? tc_normal_mirrored
					   : tc_normal;
	} break;

	case DRAW_HOVER_PRESSED: {
		if (has_theme_stylebox("hover_pressed")) {
			stylebox = (rtl && has_theme_stylebox(SNAME("hover_pressed_mirrored")))
						   ? tc_hover_pressed_mirrored
						   : tc_hover_pressed;
			break;
		}
	}
		[[fallthrough]];
	case DRAW_PRESSED: {
		stylebox = (rtl && has_theme_stylebox(SNAME("pressed_mirrored")))
					   ? tc_pressed_mirrored
					   : tc_pressed;
	} break;

	case DRAW_HOVER: {
		stylebox = (rtl && has_theme_stylebox(SNAME("hover_mirrored")))
					   ? tc_hover_mirrored
					   : tc_hover;
	} break;

	case DRAW_DISABLED: {
		stylebox = (rtl && has_theme_stylebox(SNAME("disabled_mirrored")))
					   ? tc_disabled_mirrored
					   : tc_disabled;
	} break;
	}

	return stylebox;
}

String Button::_get_accessibility_name() const
{
	const String& ac_name = Control::_get_accessibility_name();
	if (!xl_text.is_empty() && ac_name.is_empty()) {
		return xl_text;
	}
	else if (!xl_text.is_empty() && !ac_name.is_empty() && ac_name != xl_text) {
		return ac_name + ": " + xl_text;
	}
	else if (xl_text.is_empty() && ac_name.is_empty() && !get_tooltip_text().is_empty()) {
		return get_tooltip_text();
	}
	else {
		return ac_name;
	}
}

Size2 Button::_fit_icon_size(const Size2& p_size) const
{
	int max_width = tc_icon_max_width;
	Size2 icon_size = p_size;

	if (max_width > 0 && icon_size.width > max_width) {
		icon_size.height = icon_size.height * max_width / icon_size.width;
		icon_size.width = max_width;
	}

	return icon_size;
}

Size2 Button::get_minimum_size_for_text_and_icon(const String& p_text, Ref<Texture2D> p_icon) const
{
	Ref<TextParagraph> paragraph;
	if (p_text.is_empty()) {
		paragraph = text_buf;
	}
	else {
		paragraph.instantiate();
		_shape(paragraph, p_text);
	}

	Size2 minsize = paragraph.is_valid() ? paragraph->get_size() : Size2();
	if (clip_text || overrun_behavior != TextServer::OVERRUN_NO_TRIMMING ||
		autowrap_mode != TextServer::AUTOWRAP_OFF) {
		minsize.width = 0;
	}

	if (!expand_icon && p_icon.is_valid()) {
		Size2 icon_size = _fit_icon_size(p_icon->get_size());
		if (vertical_icon_alignment == VERTICAL_ALIGNMENT_CENTER) {
			minsize.height = MAX(minsize.height, icon_size.height);
		}
		else {
			minsize.height += icon_size.height;
		}

		if (horizontal_icon_alignment != HORIZONTAL_ALIGNMENT_CENTER) {
			minsize.width += icon_size.width;
			if (!xl_text.is_empty() || !p_text.is_empty()) {
				minsize.width += MAX(0, tc_h_separation);
			}
		}
		else {
			minsize.width = MAX(minsize.width, icon_size.width);
		}
	}

	if ((!xl_text.is_empty() || !p_text.is_empty()) && tc_font.is_valid()) {
		float font_height = tc_font->get_height(tc_font_size);
		if (vertical_icon_alignment == VERTICAL_ALIGNMENT_CENTER) {
			minsize.height = MAX(font_height, minsize.height);
		}
		else {
			minsize.height += font_height;
		}
	}

	Ref<StyleBox> sb = _get_current_stylebox();
	Size2 sb_size = tc_align_to_largest_stylebox
						? _get_largest_stylebox_size()
						: (sb.is_valid() ? sb->get_minimum_size() : Size2());
	return sb_size + minsize;
}

TextServer::OverrunBehavior Button::get_text_overrun_behavior() const { return overrun_behavior; }

String Button::get_text() const { return text; }

void Button::set_text(const String& p_text)
{
	if (text == p_text) {
		return;
	}
	text = p_text;
	xl_text = p_text;
	update_minimum_size();
	queue_redraw();
}

TextServer::AutowrapMode Button::get_autowrap_mode() const { return autowrap_mode; }
void Button::set_autowrap_mode(TextServer::AutowrapMode p_mode) { autowrap_mode = p_mode; }
void Button::set_autowrap_trim_flags(uint32_t p_flags) { autowrap_flags_trim = p_flags; }
uint32_t Button::get_autowrap_trim_flags() const { return autowrap_flags_trim; }
void Button::set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior)
{
	overrun_behavior = p_behavior;
}
void Button::set_text_direction(TextDirection p_text_direction)
{
	text_direction = p_text_direction;
}
Control::TextDirection Button::get_text_direction() const { return text_direction; }
void Button::set_language(const String& p_language) { language = p_language; }
String Button::get_language() const { return language; }

void Button::_update_style_margins(const Ref<StyleBox>& p_stylebox)
{
	if (p_stylebox.is_null()) {
		return;
	}
	tc_max_style_size = tc_max_style_size.max(p_stylebox->get_minimum_size());
	tc_style_margin_left =
		MAX(tc_style_margin_left, p_stylebox->get_margin(SIDE_LEFT));
	tc_style_margin_right =
		MAX(tc_style_margin_right, p_stylebox->get_margin(SIDE_RIGHT));
	tc_style_margin_top =
		MAX(tc_style_margin_top, p_stylebox->get_margin(SIDE_TOP));
	tc_style_margin_bottom =
		MAX(tc_style_margin_bottom, p_stylebox->get_margin(SIDE_BOTTOM));
}

Ref<Texture2D> Button::get_button_icon() const { return icon; }
void Button::set_expand_icon(bool p_enabled) { expand_icon = p_enabled; }
bool Button::is_expand_icon() const { return expand_icon; }
void Button::set_flat(bool p_enabled) { flat = p_enabled; }
bool Button::is_flat() const { return flat; }
void Button::set_clip_text(bool p_enabled) { clip_text = p_enabled; }
bool Button::get_clip_text() const { return clip_text; }
void Button::set_text_alignment(HorizontalAlignment p_alignment) { alignment = p_alignment; }
HorizontalAlignment Button::get_text_alignment() const { return alignment; }
void Button::set_icon_alignment(HorizontalAlignment p_alignment)
{
	horizontal_icon_alignment = p_alignment;
}
void Button::set_vertical_icon_alignment(VerticalAlignment p_alignment)
{
	vertical_icon_alignment = p_alignment;
}
HorizontalAlignment Button::get_icon_alignment() const { return horizontal_icon_alignment; }
VerticalAlignment Button::get_vertical_icon_alignment() const { return vertical_icon_alignment; }

void Button::_shape(Ref<TextParagraph>, String) const {}

Button::Button(const String& p_text, Style p_style)
{
	set_focus_mode(FOCUS_ALL);
	text_buf.instantiate();
	text_buf->set_break_flags(TextServer::BREAK_MANDATORY | autowrap_flags_trim);
	set_mouse_filter(MOUSE_FILTER_STOP);
	set_style(p_style);
	set_text(p_text);
}

Button::~Button()
{
	if (button_group.is_valid()) {
		button_group->buttons.erase(this);
	}
}

void ButtonGroup::get_buttons(List<Button*>* r_buttons)
{
	for (Button* E : buttons) {
		r_buttons->push_back(E);
	}
}

Button* ButtonGroup::get_pressed_button()
{
	for (Button* E : buttons) {
		if (E->is_pressed()) {
			return E;
		}
	}
	return nullptr;
}

ButtonGroup::ButtonGroup() { set_local_to_scene(true); }

// --- menu_button.cpp ---

void MenuButton::pressed()
{
	if (popup && popup->is_visible()) {
		popup->hide();
		return;
	}

	show_popup();
}

PopupMenu* MenuButton::get_popup() const { return popup; }

void MenuButton::set_switch_on_hover(bool p_enabled) { switch_on_hover = p_enabled; }

bool MenuButton::is_switch_on_hover() { return switch_on_hover; }

int MenuButton::get_item_count() const { return popup ? popup->get_item_count() : 0; }

void MenuButton::set_disable_shortcuts(bool p_disabled) { disable_shortcuts = p_disabled; }

#ifdef TOOLS_ENABLED
PackedStringArray MenuButton::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();
	if (popup) {
		warnings.append_array(popup->get_configuration_warnings());
	}
	return warnings;
}
#endif

MenuButton::MenuButton(const String& p_text)
{
	button = memnew(Button(p_text));
	button->set_flat(true);
	button->set_anchors_and_offsets_preset(PRESET_FULL_RECT);
	add_child(button, false, INTERNAL_MODE_FRONT);

	popup = memnew(PopupMenu);
	popup->hide();
	add_child(popup, false, INTERNAL_MODE_FRONT);
}

MenuButton::~MenuButton() {}

void MenuButton::show_popup() {}

// --- option_button.cpp ---

static const int NONE_SELECTED = -1;

Size2 OptionButton::get_minimum_size() const
{
	Size2 minsize = fit_to_longest_item
						? _cached_size
						: (button ? button->get_minimum_size() : Size2());

	if (has_theme_icon(SNAME("arrow")) && tc_arrow_icon.is_valid()) {
		const Size2 padding = tc_normal.is_valid()
								  ? tc_normal->get_minimum_size()
								  : Size2();
		const Size2 arrow_size = tc_arrow_icon->get_size();

		Size2 content_size = minsize - padding;
		content_size.width += arrow_size.width + MAX(0, tc_h_separation);
		content_size.height = MAX(content_size.height, arrow_size.height);

		minsize = content_size + padding;
	}

	if (fit_to_longest_item && popup) {
		minsize.width = MAX(minsize.width, popup->get_contents_minimum_size().width);
	}

	return minsize;
}

void OptionButton::_selected(int p_which) { _select(p_which, true); }

void OptionButton::pressed()
{
	if (popup && popup->is_visible()) {
		popup->hide();
		return;
	}

	show_popup();
}

void OptionButton::add_icon_item(const Ref<Texture2D>& p_icon, const String& p_label, int p_id)
{
	bool first_selectable = !has_selectable_items();
	if (first_selectable) {
		select(get_item_count() - 1);
	}
	_queue_update_size_cache();
}

void OptionButton::add_item(const String& p_label, int p_id)
{
	bool first_selectable = !has_selectable_items();
	if (first_selectable) {
		select(get_item_count() - 1);
	}
	_queue_update_size_cache();
}

void OptionButton::set_item_text(int p_idx, const String& p_text)
{
	if (current == p_idx) {
		set_text(p_text);
	}
	_queue_update_size_cache();
}

void OptionButton::set_item_id(int p_idx, int p_id) {}

void OptionButton::set_item_tooltip(int p_idx, const String& p_tooltip) {}

void OptionButton::set_item_auto_translate_mode(int p_idx, AutoTranslateMode p_mode)
{
	if (!popup) {
		return;
	}
	if (p_idx < 0) {
		p_idx += get_item_count();
	}
	if (popup->get_item_auto_translate_mode(p_idx) == p_mode) {
		return;
	}
	if (current == p_idx) {
		set_text(popup->get_item_text(p_idx));
	}
	_queue_update_size_cache();
}

String OptionButton::get_item_text(int p_idx) const
{
	return popup ? popup->get_item_text(p_idx) : String();
}

Ref<Texture2D> OptionButton::get_item_icon(int p_idx) const
{
	return popup ? popup->get_item_icon(p_idx) : Ref<Texture2D>();
}

int OptionButton::get_item_id(int p_idx) const
{
	if (p_idx == NONE_SELECTED || !popup) {
		return NONE_SELECTED;
	}

	return popup->get_item_id(p_idx);
}

int OptionButton::get_item_index(int p_id) const
{
	return popup ? popup->get_item_index(p_id) : -1;
}

String OptionButton::get_item_tooltip(int p_idx) const
{
	return popup ? popup->get_item_tooltip(p_idx) : String();
}

Node::AutoTranslateMode OptionButton::get_item_auto_translate_mode(int p_idx) const
{
	return popup ? popup->get_item_auto_translate_mode(p_idx) : AUTO_TRANSLATE_MODE_INHERIT;
}

bool OptionButton::is_item_disabled(int p_idx) const
{
	return popup ? popup->is_item_disabled(p_idx) : false;
}

bool OptionButton::is_item_separator(int p_idx) const
{
	return popup ? popup->is_item_separator(p_idx) : false;
}

bool OptionButton::has_selectable_items() const
{
	for (int i = 0; i < get_item_count(); i++) {
		if (!is_item_disabled(i) && !is_item_separator(i)) {
			return true;
		}
	}
	return false;
}

int OptionButton::get_selectable_item(bool p_from_last) const
{
	if (!p_from_last) {
		for (int i = 0; i < get_item_count(); i++) {
			if (!is_item_disabled(i) && !is_item_separator(i)) {
				return i;
			}
		}
	}
	else {
		for (int i = get_item_count() - 1; i >= 0; i--) {
			if (!is_item_disabled(i) && !is_item_separator(i)) {
				return i;
			}
		}
	}
	return -1;
}

int OptionButton::get_item_count() const { return popup ? popup->get_item_count() : 0; }

void OptionButton::set_fit_to_longest_item(bool p_fit)
{
	if (p_fit == fit_to_longest_item) {
		return;
	}
	fit_to_longest_item = p_fit;

	_refresh_size_cache();
}

bool OptionButton::is_fit_to_longest_item() const { return fit_to_longest_item; }

void OptionButton::set_allow_reselect(bool p_allow) { allow_reselect = p_allow; }

bool OptionButton::get_allow_reselect() const { return allow_reselect; }

bool OptionButton::is_search_bar_enabled() const
{
	return popup ? popup->is_search_bar_enabled() : false;
}

int OptionButton::get_search_bar_min_item_count() const
{
	return popup ? popup->get_search_bar_min_item_count() : 0;
}

void OptionButton::set_search_bar_fuzzy_search_enabled(bool p_enabled)
{
	if (popup) {
		popup->set_search_bar_fuzzy_search_enabled(p_enabled);
	}
}

bool OptionButton::is_search_bar_fuzzy_search_enabled() const
{
	return popup ? popup->is_search_bar_fuzzy_search_enabled() : false;
}

void OptionButton::set_search_bar_fuzzy_search_max_misses(int p_max_misses)
{
	if (popup) {
		popup->set_search_bar_fuzzy_search_max_misses(p_max_misses);
	}
}

int OptionButton::get_search_bar_fuzzy_search_max_misses() const
{
	return popup ? popup->get_search_bar_fuzzy_search_max_misses() : 0;
}

void OptionButton::add_separator(const String& p_text) {}

void OptionButton::_select_int(int p_which)
{
	if (p_which < NONE_SELECTED || !popup) {
		return;
	}
	if (p_which >= popup->get_item_count()) {
		if (!initialized) {
			queued_current = p_which;
		}
		return;
	}
	_select(p_which, false);
}

void OptionButton::select(int p_idx) { _select(p_idx, false); }

int OptionButton::get_selected() const { return current; }

int OptionButton::get_selected_id() const { return get_item_id(current); }

void OptionButton::remove_item(int p_idx)
{
	if (current == p_idx) {
		_select(NONE_SELECTED);
	}
	_queue_update_size_cache();
}

PopupMenu* OptionButton::get_popup() const { return popup; }

void OptionButton::show_popup()
{
	if (!get_viewport() || !popup) {
		return;
	}

	if (current != NONE_SELECTED && !popup->is_item_disabled(current)) {
		popup->scroll_to_item(current);
	}
	else {
		for (int i = 0; i < popup->get_item_count(); i++) {
			if (!popup->is_item_disabled(i)) {
				popup->scroll_to_item(i);
				break;
			}
		}
	}

	Rect2 rect = get_screen_rect();
	rect.position.y += rect.size.height;
	if (get_viewport()->is_embedding_subwindows() && popup->get_force_native()) {
		Transform2D xform = get_viewport()->get_popup_base_transform_native();
		rect = xform.xform(rect);
	}
	rect.size.height = 0;
	popup->set_min_size(Size2(0, 0));
	popup->popup(rect);
}

void OptionButton::set_disable_shortcuts(bool p_disabled) { disable_shortcuts = p_disabled; }

#ifdef TOOLS_ENABLED
PackedStringArray OptionButton::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();
	if (popup) {
		warnings.append_array(popup->get_configuration_warnings());
	}
	return warnings;
}
#endif

OptionButton::OptionButton(const String& p_text)
{
	button = memnew(Button(p_text));
	button->set_anchors_and_offsets_preset(PRESET_FULL_RECT);
	add_child(button, false, INTERNAL_MODE_FRONT);

	popup = memnew(PopupMenu);
	popup->hide();
	add_child(popup, false, INTERNAL_MODE_FRONT);
}

OptionButton::~OptionButton() {}

void OptionButton::_select(int p_which, bool p_emit) {}

void OptionButton::set_item_icon(int p_idx, const Ref<Texture2D>& p_icon) {}

void OptionButton::clear() {}

void OptionButton::_refresh_size_cache() {}

void OptionButton::_queue_update_size_cache() {}

String OptionButton::_get_translated_text(const String& p_text) const { return p_text; }

// --- menu_bar.cpp ---

bool MenuBar::is_native_menu() const
{
#ifdef TOOLS_ENABLED
	if (is_part_of_edited_scene()) {
		return false;
	}
#endif

	return (
		NativeMenu::has_feature(NativeMenu::FEATURE_GLOBAL_MENU) && prefer_native);
}

void MenuBar::unbind_global_menu()
{
	if (global_menu_tag.is_empty()) {
		return;
	}

	RID main_menu = NativeMenu::get_system_menu(NativeMenu::MAIN_MENU_ID);

	Vector<PopupMenu*> popups = _get_popups();
	for (int i = menu_cache.size() - 1; i >= 0; i--) {
		if (!popups[i]->is_system_menu()) {
			if (std::get<5>(menu_cache[i]).is_valid()) {
				int item_idx =
					NativeMenu::find_item_index_with_submenu(main_menu, std::get<5>(menu_cache[i]));
				if (item_idx >= 0) {
					NativeMenu::remove_item(main_menu, item_idx);
				}
			}
			popups[i]->unbind_global_menu();
			std::get<5>(menu_cache.write[i]) = RID();
		}
		std::get<6>(menu_cache.write[i]) = NativeMenu::INVALID_MENU_ID;
	}

	global_menu_tag = String();
}

int MenuBar::_get_index_at_point(const Point2& p_point) const
{
	Ref<StyleBox> style = tc_normal;
	int offset = 0;
	Point2 point = p_point;
	if (is_layout_rtl()) {
		point.x = get_size().x - point.x;
	}

	for (int i = 0; i < menu_cache.size(); i++) {
		if (std::get<3>(menu_cache[i])) {
			continue;
		}
		Size2 size = std::get<2>(menu_cache[i])->get_size() + style->get_minimum_size();
		if (point.x > offset && point.x < offset + size.x) {
			if (point.y > 0 && point.y < size.y) {
				return i;
			}
		}
		offset += size.x + tc_h_separation;
	}
	return -1;
}

Rect2 MenuBar::_get_menu_item_rect(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, menu_cache.size(), Rect2());

	Ref<StyleBox> style = tc_normal;

	int offset = 0;
	for (int i = 0; i < p_index; i++) {
		if (std::get<3>(menu_cache[i])) {
			continue;
		}
		Size2 size = std::get<2>(menu_cache[i])->get_size() + style->get_minimum_size();
		offset += size.x + tc_h_separation;
	}

	Size2 size = std::get<2>(menu_cache[p_index])->get_size() + style->get_minimum_size();
	if (is_layout_rtl()) {
		return Rect2(Point2(get_size().x - offset - size.x, 0), size);
	}
	else {
		return Rect2(Point2(offset, 0), size);
	}
}

void MenuBar::_draw_menu_item(int p_index)
{
	ERR_FAIL_INDEX(p_index, menu_cache.size());

	RID ci = get_canvas_item();
	bool hovered = (focused_menu == p_index);
	bool pressed = (active_menu == p_index);
	bool rtl = is_layout_rtl();

	if (std::get<3>(menu_cache[p_index])) {
		return;
	}

	Color color;
	Ref<StyleBox> style;
	Rect2 item_rect = _get_menu_item_rect(p_index);

	if (std::get<4>(menu_cache[p_index])) {
		if (rtl && has_theme_stylebox(SNAME("disabled_mirrored"))) {
			style = tc_disabled_mirrored;
		}
		else {
			style = tc_disabled;
		}
		if (!flat) {
			style->draw(ci, item_rect);
		}
		color = tc_font_disabled_color;
	}
	else if (hovered && pressed && has_theme_stylebox("hover_pressed")) {
		if (rtl && has_theme_stylebox(SNAME("hover_pressed_mirrored"))) {
			style = tc_hover_pressed_mirrored;
		}
		else {
			style = tc_hover_pressed;
		}
		if (!flat) {
			style->draw(ci, item_rect);
		}
		if (has_theme_color(SNAME("font_hover_pressed_color"))) {
			color = tc_font_hover_pressed_color;
		}
	}
	else if (pressed) {
		if (rtl && has_theme_stylebox(SNAME("pressed_mirrored"))) {
			style = tc_pressed_mirrored;
		}
		else {
			style = tc_pressed;
		}
		if (!flat) {
			style->draw(ci, item_rect);
		}
		if (has_theme_color(SNAME("font_pressed_color"))) {
			color = tc_font_pressed_color;
		}
		else {
			color = tc_font_color;
		}
	}
	else if (hovered) {
		if (rtl && has_theme_stylebox(SNAME("hover_mirrored"))) {
			style = tc_hover_mirrored;
		}
		else {
			style = tc_hover;
		}
		if (!flat) {
			style->draw(ci, item_rect);
		}
		color = tc_font_hover_color;
	}
	else {
		if (rtl && has_theme_stylebox(SNAME("normal_mirrored"))) {
			style = tc_normal_mirrored;
		}
		else {
			style = tc_normal;
		}
		if (!flat) {
			style->draw(ci, item_rect);
		}
		// Focus colors only take precedence over normal state.
		if (has_focus(true)) {
			color = tc_font_focus_color;
		}
		else {
			color = tc_font_color;
		}
	}

	Point2 text_ofs =
		item_rect.position + Point2(style->get_margin(SIDE_LEFT), style->get_margin(SIDE_TOP));

	Color font_outline_color = tc_font_outline_color;
	int outline_size = tc_outline_size;
	if (outline_size > 0 && font_outline_color.a > 0) {
		std::get<2>(menu_cache[p_index])->draw_outline(ci, text_ofs, outline_size, font_outline_color);
	}
	std::get<2>(menu_cache[p_index])->draw(ci, text_ofs, color);
}

int MenuBar::get_menu_idx_from_control(PopupMenu* p_child) const
{
	ERR_FAIL_NULL_V(p_child, -1);
	ERR_FAIL_COND_V(p_child->get_parent() != this, -1);

	Vector<PopupMenu*> popups = _get_popups();
	for (int i = 0; i < popups.size(); i++) {
		if (popups[i] == p_child) {
			return i;
		}
	}

	return -1;
}

void MenuBar::set_switch_on_hover(bool p_enabled) { switch_on_hover = p_enabled; }

bool MenuBar::is_switch_on_hover() { return switch_on_hover; }

void MenuBar::set_disable_shortcuts(bool p_disabled) { disable_shortcuts = p_disabled; }

Control::TextDirection MenuBar::get_text_direction() const { return text_direction; }

String MenuBar::get_language() const { return language; }

bool MenuBar::is_flat() const { return flat; }

void MenuBar::set_start_index(int p_index)
{
	if (start_index != p_index) {
		start_index = p_index;
		if (!global_menu_tag.is_empty()) {
			unbind_global_menu();
			bind_global_menu();
		}
	}
}

int MenuBar::get_start_index() const { return start_index; }

void MenuBar::set_prefer_global_menu(bool p_enabled)
{
	if (prefer_native != p_enabled) {
		prefer_native = p_enabled;
		if (prefer_native) {
			bind_global_menu
();
		}
		else {
			unbind_global_menu();
		}
	}
}

bool MenuBar::is_prefer_global_menu() const { return prefer_native; }

Size2 MenuBar::get_minimum_size() const
{
	if (is_native_menu()) {
		return Size2();
	}

	Ref<StyleBox> style = tc_normal;

	Vector2 size;
	for (int i = 0; i < menu_cache.size(); i++) {
		if (std::get<3>(menu_cache[i])) {
			continue;
		}
		Size2 sz = std::get<2>(menu_cache[i])->get_size() + style->get_minimum_size();
		size.y = MAX(size.y, sz.y);
		size.x += sz.x;
	}
	if (menu_cache.size() > 1) {
		size.x += tc_h_separation * (menu_cache.size() - 1);
	}
	return size;
}

int MenuBar::get_menu_count() const { return menu_cache.size(); }

String MenuBar::get_menu_title(int p_menu) const
{
	ERR_FAIL_INDEX_V(p_menu, menu_cache.size(), String());
	return std::get<0>(menu_cache[p_menu]);
}

String MenuBar::get_menu_tooltip(int p_menu) const
{
	ERR_FAIL_INDEX_V(p_menu, menu_cache.size(), String());
	return std::get<1>(menu_cache[p_menu]);
}

void MenuBar::set_menu_disabled(int p_menu, bool p_disabled)
{
	ERR_FAIL_INDEX(p_menu, menu_cache.size());
	std::get<4>(menu_cache.write[p_menu]) = p_disabled;
	if (!global_menu_tag.is_empty() && std::get<5>(menu_cache[p_menu]).is_valid()) {
		RID main_menu = NativeMenu::get_system_menu(NativeMenu::MAIN_MENU_ID);
		int item_idx =
			NativeMenu::find_item_index_with_submenu(main_menu, std::get<5>(menu_cache[p_menu]));
		if (item_idx >= 0) {
			NativeMenu::set_item_disabled(main_menu, item_idx, p_disabled);
		}
	}
}

bool MenuBar::is_menu_disabled(int p_menu) const
{
	ERR_FAIL_INDEX_V(p_menu, menu_cache.size(), false);
	return std::get<4>(menu_cache[p_menu]);
}

bool MenuBar::is_menu_hidden(int p_menu) const
{
	ERR_FAIL_INDEX_V(p_menu, menu_cache.size(), false);
	return std::get<3>(menu_cache[p_menu]);
}

PopupMenu* MenuBar::get_menu_popup(int p_idx) const
{
	Vector<PopupMenu*> controls = _get_popups();
	if (p_idx >= 0 && p_idx < controls.size()) {
		return controls[p_idx];
	}
	else {
		return nullptr;
	}
}

String MenuBar::get_tooltip(const Point2& p_pos) const
{
	int index = _get_index_at_point(p_pos);
	if (index >= 0 && index < menu_cache.size()) {
		return std::get<1>(menu_cache[index]);
	}
	else {
		return String();
	}
}

MenuBar::MenuBar()
{
	set_focus_mode(FOCUS_ACCESSIBILITY);
	set_process_shortcut_input(true);
}

Vector<PopupMenu*> MenuBar::_get_popups() const {}

void MenuBar::bind_global_menu() {}

void MenuBar::add_child_notify(Node* p_child) {}

void MenuBar::remove_child_notify(Node* p_child) {}

void MenuBar::move_child_notify(Node* p_child) {}

#include <cmath>
#include <thirdparty/misc/r128.h>
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

class ProgressBar : public Control
{
	bool show_percentage = true;
	bool indeterminate = false;
	bool editor_preview_indeterminate = false;

		Ref<StyleBox> tc_background_style;
		Ref<StyleBox> tc_fill_style;

		Ref<Font> tc_font;
		int tc_font_size = 0;
		Color tc_font_color;
		int tc_font_outline_size = 0;
		Color tc_font_outline_color;

protected:

	double indeterminate_min_speed = 200.0;

public:
	enum FillMode
	{
		FILL_BEGIN_TO_END,
		FILL_END_TO_BEGIN,
		FILL_TOP_TO_BOTTOM,
		FILL_BOTTOM_TO_TOP,
		FILL_MODE_MAX
	};

	NumericRange range = make_numeric_range();

	double get_value() const { return std::get<0>(range); }
	double get_min() const { return std::get<1>(range); }
	double get_max() const { return std::get<2>(range); }
	double get_step() const { return std::get<3>(range); }
	double get_page() const { return std::get<4>(range); }
	double get_as_ratio() const { return num_range_get_as_ratio(range); }

	void set_value(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_value_no_signal(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
	}

	void set_min(double p_min)
	{
		if (num_range_set_min(range, p_min)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_max(double p_max)
	{
		if (num_range_set_max(range, p_max)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_step(double p_step)
	{
		if (num_range_set_step(range, p_step)) {
			queue_accessibility_update();
		}
	}

	void set_page(double p_page)
	{
		if (num_range_set_page(range, p_page)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_as_ratio(double p_value)
	{
		if (num_range_set_as_ratio(range, p_value)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_fill_mode(int p_fill);
	int get_fill_mode();

	void set_show_percentage(bool p_visible);
	bool is_percentage_shown() const;

	void set_indeterminate(bool p_indeterminate);
	bool is_indeterminate() const;

	void set_editor_preview_indeterminate(bool p_indeterminate_preview);
	bool is_editor_preview_indeterminate_enabled() const;

	Size2 get_minimum_size() const override;
	PackedStringArray get_configuration_warnings() const override
	{
		PackedStringArray warnings = Control::get_configuration_warnings();
		num_range_append_configuration_warnings(range, warnings);
		return warnings;
	}

	ProgressBar();

private:
	float _indeterminate_fill_progress = 0;

	FillMode mode = FILL_BEGIN_TO_END;
};

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

double num_range_snapped_r128(double p_value, double p_step)
{
	if (p_step == 0.0) {
		return p_value;
	}
	if (p_value > (1e18 * p_step) || p_value < -(1e18 * p_step)) {
		return Math::snapped(p_value, p_step);
	}
	const int decimals = MIN(18, 14 - Math::floor(std::log10(MAX(Math::abs(p_value), p_step))));
	const double scale = Math::pow(10.0, decimals);
	p_value *= scale;
	p_step *= scale;
	String step_str = String::num(p_step);
	String value_str = String::num(p_value);
	R128 step_r128;
	R128 value_r128;
	const R128 half_r128 = R128(0.5);
	r128FromString(&step_r128, step_str.ascii().get_data(), nullptr);
	r128FromString(&value_r128, value_str.ascii().get_data(), nullptr);
	r128Div(&value_r128, &value_r128, &step_r128);
	r128Add(&value_r128, &value_r128, &half_r128);
	r128Floor(&value_r128, &value_r128);
	r128Mul(&value_r128, &value_r128, &step_r128);
	if (scale != 1.0) {
		const R128 scale_r128 = R128(scale);
		r128Div(&value_r128, &value_r128, &scale_r128);
	}
	return (double)value_r128;
}

double num_range_calc_value(const NumericRange& r_r, double p_val, double p_step)
{
	if (Math::is_nan(p_val)) {
		return p_val;
	}

	if (p_step > 0) {
		if (Math::abs(std::get<1>(r_r)) > p_step * 1e14) {
			p_val = num_range_snapped_r128(p_val, p_step);
		}
		else {
			p_val = num_range_snapped_r128(p_val - std::get<1>(r_r), p_step) + std::get<1>(r_r);
		}
	}

	if (std::get<8>(r_r)) {
		p_val = Math::round(p_val);
	}

	if (!std::get<6>(r_r) && p_val > std::get<2>(r_r) - std::get<4>(r_r)) {
		p_val = std::get<2>(r_r) - std::get<4>(r_r);
	}

	if (!std::get<7>(r_r) && p_val < std::get<1>(r_r)) {
		p_val = std::get<1>(r_r);
	}
	return p_val;
}

bool num_range_set_value(NumericRange& r_r, double p_val)
{
	double prev_val = std::get<0>(r_r);
	std::get<0>(r_r) = num_range_calc_value(r_r, p_val, std::get<3>(r_r));
	return std::get<0>(r_r) != prev_val && !(Math::is_nan(std::get<0>(r_r)) && Math::is_nan(prev_val));
}

bool num_range_set_min(NumericRange& r_r, double p_min)
{
	if (std::get<1>(r_r) == p_min) {
		return false;
	}
	std::get<1>(r_r) = p_min;
	std::get<2>(r_r) = MAX(std::get<2>(r_r), std::get<1>(r_r));
	std::get<4>(r_r) = CLAMP(std::get<4>(r_r), 0.0, std::get<2>(r_r) - std::get<1>(r_r));
	std::get<0>(r_r) = num_range_calc_value(r_r, std::get<0>(r_r), std::get<3>(r_r));
	return true;
}

bool num_range_set_max(NumericRange& r_r, double p_max)
{
	double max_validated = MAX(p_max, std::get<1>(r_r));
	if (std::get<2>(r_r) == max_validated) {
		return false;
	}
	std::get<2>(r_r) = max_validated;
	std::get<4>(r_r) = CLAMP(std::get<4>(r_r), 0.0, std::get<2>(r_r) - std::get<1>(r_r));
	std::get<0>(r_r) = num_range_calc_value(r_r, std::get<0>(r_r), std::get<3>(r_r));
	return true;
}

bool num_range_set_step(NumericRange& r_r, double p_step)
{
	if (std::get<3>(r_r) == p_step) {
		return false;
	}
	std::get<3>(r_r) = p_step;
	return true;
}

bool num_range_set_page(NumericRange& r_r, double p_page)
{
	double page_validated = CLAMP(p_page, 0.0, std::get<2>(r_r) - std::get<1>(r_r));
	if (std::get<4>(r_r) == page_validated) {
		return false;
	}
	std::get<4>(r_r) = page_validated;
	std::get<0>(r_r) = num_range_calc_value(r_r, std::get<0>(r_r), std::get<3>(r_r));
	return true;
}

bool num_range_set_as_ratio(NumericRange& r_r, double p_ratio)
{
	double v;
	if (std::get<5>(r_r) && std::get<1>(r_r) >= 0) {
		double exp_min = std::get<1>(r_r) == 0 ? 0.0 : Math::log(std::get<1>(r_r)) / Math::log(2.0);
		double exp_max = Math::log(std::get<2>(r_r)) / Math::log(2.0);
		v = Math::pow(2.0, exp_min + (exp_max - exp_min) * p_ratio);
	}
	else {
		double percent = (std::get<2>(r_r) - std::get<1>(r_r)) * p_ratio;
		if (std::get<3>(r_r) > 0) {
			double steps = std::round(percent / std::get<3>(r_r));
			v = steps * std::get<3>(r_r) + std::get<1>(r_r);
		}
		else {
			v = percent + std::get<1>(r_r);
		}
	}
	v = CLAMP(v, std::get<1>(r_r), std::get<2>(r_r));
	return num_range_set_value(r_r, v);
}

double num_range_get_as_ratio(const NumericRange& r_r)
{
	if (Math::is_equal_approx(std::get<2>(r_r), std::get<1>(r_r))) {
		return 1.0;
	}

	if (std::get<5>(r_r) && std::get<1>(r_r) >= 0) {
		double exp_min = std::get<1>(r_r) == 0 ? 0.0 : Math::log(std::get<1>(r_r)) / Math::log(2.0);
		double exp_max = Math::log(std::get<2>(r_r)) / Math::log(2.0);
		double clamped = CLAMP(std::get<0>(r_r), std::get<1>(r_r), std::get<2>(r_r));
		double v = Math::log(clamped) / Math::log(2.0);
		return CLAMP((v - exp_min) / (exp_max - exp_min), 0.0, 1.0);
	}
	else {
		double clamped = CLAMP(std::get<0>(r_r), std::get<1>(r_r), std::get<2>(r_r));
		return CLAMP((clamped - std::get<1>(r_r)) / (std::get<2>(r_r) - std::get<1>(r_r)), 0.0, 1.0);
	}
}

void num_range_append_configuration_warnings(const NumericRange& r_r, PackedStringArray& r_warnings)
{
	if (std::get<5>(r_r) && std::get<1>(r_r) < 0) {
		r_warnings.push_back(
			RTR("If \"Exp Edit\" is enabled, \"Min Value\" must be greater or equal to 0."));
	}
}

// --- progress_bar.cpp ---

Size2 ProgressBar::get_minimum_size() const
{
	Size2 minimum_size = tc_background_style->get_minimum_size();
	minimum_size = minimum_size.max(tc_fill_style->get_minimum_size());
	if (show_percentage) {
		String txt = "100%";
		TextLine tl = TextLine(txt, tc_font, tc_font_size);
		minimum_size.height = MAX(minimum_size.height,
			tc_background_style->get_minimum_size().height + tl.get_size().y);
	}
	else { // this is needed, else the progressbar will collapse
		minimum_size = minimum_size.maxf(1);
	}
	return minimum_size;
}

int ProgressBar::get_fill_mode() { return mode; }

bool ProgressBar::is_percentage_shown() const { return show_percentage; }

bool ProgressBar::is_indeterminate() const { return indeterminate; }

bool ProgressBar::is_editor_preview_indeterminate_enabled() const
{
	return editor_preview_indeterminate;
}

ProgressBar::ProgressBar()
{
	set_v_size_flags(0);
	set_step(0.01);
}


/**************************************************************************/
/*  display_text_server.hh                                                */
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

#pragma once
#ifndef SERVERS_DISPLAY_TEXT_SERVER_HH
#define SERVERS_DISPLAY_TEXT_SERVER_HH

#include <cstdint>
#include <initializer_list>

#include "core/typedefs.hh"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/os/condition_variable.hh"
#include "core/math/vector2.hh"
#include "core/string/ustring.hh"
#include "core/math/math_3d.hh"
#include "core/templates/list.hh"
#include "core/templates/rb_set.hh"
#include "core/templates/hash_map.hh"
#include "core/io/resource.hh"
#include "core/math/geometry.hh"
#include "core/io/ip.hh"
#include "core/io/file_access.hh"
#include "core/io/resource_io.hh"
#include "core/io/net_socket.hh"
#include "core/os/os.hh"

class Texture2D;
class RenderingContextDriver;

namespace DisplayServerEnums
{

/* MAIN */

enum Context
{
	CONTEXT_EDITOR,
	CONTEXT_PROJECTMAN,
	CONTEXT_ENGINE,
};

enum Feature
{
#ifndef DISABLE_DEPRECATED
	FEATURE_GLOBAL_MENU,
#endif
	FEATURE_SUBWINDOWS,
	FEATURE_TOUCHSCREEN,
	FEATURE_MOUSE,
	FEATURE_MOUSE_WARP,
	FEATURE_CLIPBOARD,
	FEATURE_VIRTUAL_KEYBOARD,
	FEATURE_CURSOR_SHAPE,
	FEATURE_CUSTOM_CURSOR_SHAPE,
	FEATURE_NATIVE_DIALOG,
	FEATURE_IME,
	FEATURE_WINDOW_TRANSPARENCY,
	FEATURE_HIDPI,
	FEATURE_ICON,
	FEATURE_NATIVE_ICON,
	FEATURE_ORIENTATION,
	FEATURE_SWAP_BUFFERS,
	FEATURE_KEEP_SCREEN_ON,
	FEATURE_CLIPBOARD_PRIMARY,
	FEATURE_TEXT_TO_SPEECH,
	FEATURE_EXTEND_TO_TITLE,
	FEATURE_SCREEN_CAPTURE,
	FEATURE_STATUS_INDICATOR,
	FEATURE_NATIVE_HELP,
	FEATURE_NATIVE_DIALOG_INPUT,
	FEATURE_NATIVE_DIALOG_FILE,
	FEATURE_NATIVE_DIALOG_FILE_EXTRA,
	FEATURE_WINDOW_DRAG,
	FEATURE_SCREEN_EXCLUDE_FROM_CAPTURE,
	FEATURE_WINDOW_EMBEDDING,
	FEATURE_NATIVE_DIALOG_FILE_MIME,
	FEATURE_EMOJI_AND_SYMBOL_PICKER,
	FEATURE_NATIVE_COLOR_PICKER,
	FEATURE_SELF_FITTING_WINDOWS,
	FEATURE_ACCESSIBILITY_SCREEN_READER,
	FEATURE_HDR_OUTPUT,
	FEATURE_PIP_MODE,
};

/* RENDERING DEVICE */

enum RenderingDeviceCreationStatus
{
	UNKNOWN,
	SUCCESS,
	FAILURE,
};

/* TTS */

enum TTSUtteranceEvent
{
	TTS_UTTERANCE_STARTED,
	TTS_UTTERANCE_ENDED,
	TTS_UTTERANCE_CANCELED,
	TTS_UTTERANCE_BOUNDARY,
	TTS_UTTERANCE_MAX,
};

/* MOUSE */

// Keep synced with InputClassEnums::MouseMode enum.
enum MouseMode
{
	MOUSE_MODE_VISIBLE,			// Input::MouseMode::MOUSE_MODE_VISIBLE
	MOUSE_MODE_HIDDEN,			// Input::MouseMode::MOUSE_MODE_HIDDEN
	MOUSE_MODE_CAPTURED,		// Input::MouseMode::MOUSE_MODE_CAPTURED
	MOUSE_MODE_CONFINED,		// Input::MouseMode::MOUSE_MODE_CONFINED
	MOUSE_MODE_CONFINED_HIDDEN, // Input::MouseMode::MOUSE_MODE_CONFINED_HIDDEN
	MOUSE_MODE_MAX,				// Input::MouseMode::MOUSE_MODE_MAX
};

// Keep synced with InputClassEnums and Control enums.
#undef CursorShape

enum CursorShape
{
	CURSOR_ARROW,
	CURSOR_IBEAM,
	CURSOR_POINTING_HAND,
	CURSOR_CROSS,
	CURSOR_WAIT,
	CURSOR_BUSY,
	CURSOR_DRAG,
	CURSOR_CAN_DROP,
	CURSOR_FORBIDDEN,
	CURSOR_VSIZE,
	CURSOR_HSIZE,
	CURSOR_BDIAGSIZE,
	CURSOR_FDIAGSIZE,
	CURSOR_MOVE,
	CURSOR_VSPLIT,
	CURSOR_HSPLIT,
	CURSOR_HELP,
	CURSOR_MAX
};

/* KEYBOARD */

// Keep synced with LineEdit::VirtualKeyboardType enum.
enum VirtualKeyboardType
{
	KEYBOARD_TYPE_DEFAULT,
	KEYBOARD_TYPE_MULTILINE,
	KEYBOARD_TYPE_NUMBER,
	KEYBOARD_TYPE_NUMBER_DECIMAL,
	KEYBOARD_TYPE_PHONE,
	KEYBOARD_TYPE_EMAIL_ADDRESS,
	KEYBOARD_TYPE_PASSWORD,
	KEYBOARD_TYPE_URL
};

/* SCREEN */

// Keep synced with EditorSettings::InitialScreen enum.
enum
{
	INVALID_SCREEN = -1,
	SCREEN_WITH_MOUSE_FOCUS = -4,
	SCREEN_WITH_KEYBOARD_FOCUS = -3,
	SCREEN_PRIMARY = -2,
	SCREEN_OF_MAIN_WINDOW = -1, // Note: for the main window, determine screen from position.
};

// Keep the ScreenOrientation enum values in sync with the `display/window/handheld/orientation`
// project setting hint.
enum ScreenOrientation
{
	SCREEN_LANDSCAPE,
	SCREEN_PORTRAIT,
	SCREEN_REVERSE_LANDSCAPE,
	SCREEN_REVERSE_PORTRAIT,
	SCREEN_SENSOR_LANDSCAPE,
	SCREEN_SENSOR_PORTRAIT,
	SCREEN_SENSOR,
};

/* WINDOW */

typedef int WindowID;

enum
{
	MAIN_WINDOW_ID = 0,
	INVALID_WINDOW_ID = -1,
	INVALID_INDICATOR_ID = -1
};

enum HandleType
{
	DISPLAY_HANDLE,
	WINDOW_HANDLE,
	WINDOW_VIEW,
	OPENGL_CONTEXT,
	EGL_DISPLAY,
	EGL_CONFIG,
	GLX_VISUALID,
	GLX_FBCONFIG,
};

enum WindowMode
{
	WINDOW_MODE_WINDOWED,
	WINDOW_MODE_MINIMIZED,
	WINDOW_MODE_MAXIMIZED,
	WINDOW_MODE_FULLSCREEN,
	WINDOW_MODE_EXCLUSIVE_FULLSCREEN,
};

enum WindowFlags
{
	WINDOW_FLAG_RESIZE_DISABLED,
	WINDOW_FLAG_BORDERLESS,
	WINDOW_FLAG_ALWAYS_ON_TOP,
	WINDOW_FLAG_TRANSPARENT,
	WINDOW_FLAG_NO_FOCUS,
	WINDOW_FLAG_POPUP,
	WINDOW_FLAG_EXTEND_TO_TITLE,
	WINDOW_FLAG_MOUSE_PASSTHROUGH,
	WINDOW_FLAG_SHARP_CORNERS,
	WINDOW_FLAG_EXCLUDE_FROM_CAPTURE,
	WINDOW_FLAG_POPUP_WM_HINT,
	WINDOW_FLAG_MINIMIZE_DISABLED,
	WINDOW_FLAG_MAXIMIZE_DISABLED,
	WINDOW_FLAG_MAX,
};

// Separate enum otherwise we get warnings in switches not handling all values.
enum WindowFlagsBit
{
	WINDOW_FLAG_RESIZE_DISABLED_BIT = (1 << WINDOW_FLAG_RESIZE_DISABLED),
	WINDOW_FLAG_BORDERLESS_BIT = (1 << WINDOW_FLAG_BORDERLESS),
	WINDOW_FLAG_ALWAYS_ON_TOP_BIT = (1 << WINDOW_FLAG_ALWAYS_ON_TOP),
	WINDOW_FLAG_TRANSPARENT_BIT = (1 << WINDOW_FLAG_TRANSPARENT),
	WINDOW_FLAG_NO_FOCUS_BIT = (1 << WINDOW_FLAG_NO_FOCUS),
	WINDOW_FLAG_POPUP_BIT = (1 << WINDOW_FLAG_POPUP),
	WINDOW_FLAG_EXTEND_TO_TITLE_BIT = (1 << WINDOW_FLAG_EXTEND_TO_TITLE),
	WINDOW_FLAG_MOUSE_PASSTHROUGH_BIT = (1 << WINDOW_FLAG_MOUSE_PASSTHROUGH),
	WINDOW_FLAG_SHARP_CORNERS_BIT = (1 << WINDOW_FLAG_SHARP_CORNERS),
	WINDOW_FLAG_EXCLUDE_FROM_CAPTURE_BIT = (1 << WINDOW_FLAG_EXCLUDE_FROM_CAPTURE),
	WINDOW_FLAG_POPUP_WM_HINT_BIT = (1 << WINDOW_FLAG_POPUP_WM_HINT),
	WINDOW_FLAG_MINIMIZE_DISABLED_BIT = (1 << WINDOW_FLAG_MINIMIZE_DISABLED),
	WINDOW_FLAG_MAXIMIZE_DISABLED_BIT = (1 << WINDOW_FLAG_MAXIMIZE_DISABLED),
};

enum WindowEvent
{
	WINDOW_EVENT_MOUSE_ENTER,
	WINDOW_EVENT_MOUSE_EXIT,
	WINDOW_EVENT_FOCUS_IN,
	WINDOW_EVENT_FOCUS_OUT,
	WINDOW_EVENT_CLOSE_REQUEST,
	WINDOW_EVENT_GO_BACK_REQUEST,
	WINDOW_EVENT_DPI_CHANGE,
	WINDOW_EVENT_TITLEBAR_CHANGE,
	WINDOW_EVENT_FORCE_CLOSE,
	WINDOW_EVENT_OUTPUT_MAX_LINEAR_VALUE_CHANGED,
};

enum WindowResizeEdge
{
	WINDOW_EDGE_TOP_LEFT,
	WINDOW_EDGE_TOP,
	WINDOW_EDGE_TOP_RIGHT,
	WINDOW_EDGE_LEFT,
	WINDOW_EDGE_RIGHT,
	WINDOW_EDGE_BOTTOM_LEFT,
	WINDOW_EDGE_BOTTOM,
	WINDOW_EDGE_BOTTOM_RIGHT,
	WINDOW_EDGE_MAX,
};

// Keep the VSyncMode enum values in sync with the `display/window/vsync/vsync_mode`
// project setting hint.
enum VSyncMode
{
	VSYNC_DISABLED,
	VSYNC_ENABLED,
	VSYNC_ADAPTIVE,
	VSYNC_MAILBOX
};

enum ProgressState
{
	PROGRESS_STATE_NOPROGRESS,
	PROGRESS_STATE_INDETERMINATE,
	PROGRESS_STATE_NORMAL,
	PROGRESS_STATE_ERROR,
	PROGRESS_STATE_PAUSED,
};

/* DIALOGS */

enum FileDialogMode
{
	FILE_DIALOG_MODE_OPEN_FILE,
	FILE_DIALOG_MODE_OPEN_FILES,
	FILE_DIALOG_MODE_OPEN_DIR,
	FILE_DIALOG_MODE_OPEN_ANY,
	FILE_DIALOG_MODE_SAVE_FILE,
	FILE_DIALOG_MODE_SAVE_MAX
};

/* STATUS INDICATOR */

typedef int IndicatorID;

#ifndef DISABLE_DEPRECATED

/* ACCESSIBILITY */

enum AccessibilityRole
{
	ROLE_UNKNOWN,
	ROLE_DEFAULT_BUTTON,
	ROLE_AUDIO,
	ROLE_VIDEO,
	ROLE_STATIC_TEXT,
	ROLE_CONTAINER,
	ROLE_PANEL,
	ROLE_BUTTON,
	ROLE_LINK,
	ROLE_CHECK_BOX,
	ROLE_RADIO_BUTTON,
	ROLE_CHECK_BUTTON,
	ROLE_SCROLL_BAR,
	ROLE_SCROLL_VIEW,
	ROLE_SPLITTER,
	ROLE_SLIDER,
	ROLE_SPIN_BUTTON,
	ROLE_PROGRESS_INDICATOR,
	ROLE_TEXT_FIELD,
	ROLE_MULTILINE_TEXT_FIELD,
	ROLE_COLOR_PICKER,
	ROLE_TABLE,
	ROLE_CELL,
	ROLE_ROW,
	ROLE_ROW_GROUP,
	ROLE_ROW_HEADER,
	ROLE_COLUMN_HEADER,
	ROLE_TREE,
	ROLE_TREE_ITEM,
	ROLE_LIST,
	ROLE_LIST_ITEM,
	ROLE_LIST_BOX,
	ROLE_LIST_BOX_OPTION,
	ROLE_TAB_BAR,
	ROLE_TAB,
	ROLE_TAB_PANEL,
	ROLE_MENU_BAR,
	ROLE_MENU,
	ROLE_MENU_ITEM,
	ROLE_MENU_ITEM_CHECK_BOX,
	ROLE_MENU_ITEM_RADIO,
	ROLE_IMAGE,
	ROLE_WINDOW,
	ROLE_TITLE_BAR,
	ROLE_DIALOG,
	ROLE_TOOLTIP,
	ROLE_REGION,
	ROLE_TEXT_RUN,
};

enum AccessibilityPopupType
{
	POPUP_MENU,
	POPUP_LIST,
	POPUP_TREE,
	POPUP_DIALOG,
};

enum AccessibilityFlags
{
	FLAG_HIDDEN,
	FLAG_MULTISELECTABLE,
	FLAG_REQUIRED,
	FLAG_VISITED,
	FLAG_BUSY,
	FLAG_MODAL,
	FLAG_TOUCH_PASSTHROUGH,
	FLAG_READONLY,
	FLAG_DISABLED,
	FLAG_CLIPS_CHILDREN,
};

enum AccessibilityAction
{
	ACTION_CLICK,
	ACTION_FOCUS,
	ACTION_BLUR,
	ACTION_COLLAPSE,
	ACTION_EXPAND,
	ACTION_DECREMENT,
	ACTION_INCREMENT,
	ACTION_HIDE_TOOLTIP,
	ACTION_SHOW_TOOLTIP,
	ACTION_SET_TEXT_SELECTION,
	ACTION_REPLACE_SELECTED_TEXT,
	ACTION_SCROLL_BACKWARD,
	ACTION_SCROLL_DOWN,
	ACTION_SCROLL_FORWARD,
	ACTION_SCROLL_LEFT,
	ACTION_SCROLL_RIGHT,
	ACTION_SCROLL_UP,
	ACTION_SCROLL_INTO_VIEW,
	ACTION_SCROLL_TO_POINT,
	ACTION_SET_SCROLL_OFFSET,
	ACTION_SET_VALUE,
	ACTION_SHOW_CONTEXT_MENU,
	ACTION_CUSTOM,
};

enum AccessibilityLiveMode
{
	LIVE_OFF,
	LIVE_POLITE,
	LIVE_ASSERTIVE,
};

enum AccessibilityScrollUnit
{
	SCROLL_UNIT_ITEM,
	SCROLL_UNIT_PAGE,
};

enum AccessibilityScrollHint
{
	SCROLL_HINT_TOP_LEFT,
	SCROLL_HINT_BOTTOM_RIGHT,
	SCROLL_HINT_TOP_EDGE,
	SCROLL_HINT_BOTTOM_EDGE,
	SCROLL_HINT_LEFT_EDGE,
	SCROLL_HINT_RIGHT_EDGE,
};

#endif // DISABLE_DEPRECATED

} // namespace DisplayServerEnums

// Buffered keyboard event shared by macOS and Web DisplayServer drivers.
struct DisplayServerKeyEvent
{
	DisplayServerEnums::WindowID window_id = DisplayServerEnums::INVALID_WINDOW_ID;
	unsigned int macos_state = 0;
	bool pressed = false;
	bool echo = false;
	bool raw = false;
	Key keycode = Key::NONE;
	Key physical_keycode = Key::NONE;
	Key key_label = Key::NONE;
	uint32_t unicode = 0;
	KeyLocation location = KeyLocation::UNSPECIFIED;
	int modifiers = 0;
};
inline DisplayServerKeyEvent make_display_server_key_event()
{
	return DisplayServerKeyEvent();
}

class Texture2D;

#undef CursorShape

namespace InputClassEnums
{
enum MouseMode : int;
enum CursorShape : int;
} // namespace InputClassEnums

// Queued text-to-speech utterance request shared across platform TTS drivers.
struct TTSUtterance
{
	String text;
	String voice;
	int volume = 50;
	float pitch = 1.f;
	float rate = 1.f;
	int64_t id = 0;
};
inline TTSUtterance make_tts_utterance()
{
	return TTSUtterance();
}

class DisplayServer;

class DisplayServerDriver
{
public:
	DisplayServerDriver();
	virtual ~DisplayServerDriver();

	virtual String get_name() const = 0;

	virtual void set_context(DisplayServerEnums::Context p_context);
	virtual void set_native_icon(const String& p_filename);
	virtual void set_icon(const Ref<Image>& p_icon);

	virtual bool has_feature(DisplayServerEnums::Feature p_feature) const = 0;

	virtual void process_events() = 0;
	virtual void force_process_and_drop_events();

	virtual void release_rendering_thread();
	virtual void swap_buffers();

	virtual void beep() const;

	/* GLOBAL MENU */

public:
	/* TTS */
public:
	virtual bool tts_is_speaking() const;
	virtual bool tts_is_paused() const;
	virtual PackedStringArray tts_get_voices_for_language(const String& p_language) const;

	virtual void tts_speak(const String& p_text, const String& p_voice, int p_volume = 50,
		float p_pitch = 1.f, float p_rate = 1.f, int64_t p_utterance_id = 0,
		bool p_interrupt = false);
	virtual void tts_pause();
	virtual void tts_resume();
	virtual void tts_stop();

	virtual void tts_post_utterance_event(
		DisplayServerEnums::TTSUtteranceEvent p_event, int64_t p_id, int p_pos = 0);

	/* THEME */

	virtual bool is_dark_mode_supported() const { return false; }

	virtual bool is_dark_mode() const { return false; }

	virtual Color get_accent_color() const { return Color(0, 0, 0, 0); }

	virtual Color get_base_color() const { return Color(0, 0, 0, 0); }

	/* MOUSE */

protected:
	static Ref<Image> _get_cursor_image_from_resource(
		const Ref<Resource>& p_cursor, const Vector2& p_hotspot);

public:
	virtual void mouse_set_mode(DisplayServerEnums::MouseMode p_mode);
	virtual DisplayServerEnums::MouseMode mouse_get_mode() const;
	virtual void mouse_set_mode_override(DisplayServerEnums::MouseMode p_mode);
	virtual DisplayServerEnums::MouseMode mouse_get_mode_override() const;
	virtual void mouse_set_mode_override_enabled(bool p_override_enabled);
	virtual bool mouse_is_mode_override_enabled() const;

	virtual void warp_mouse(const Point2i& p_position);
	virtual Point2i mouse_get_position() const;
	virtual uint32_t mouse_get_button_state() const;

	virtual void cursor_set_shape(DisplayServerEnums::CursorShape p_shape);
	virtual DisplayServerEnums::CursorShape cursor_get_shape() const;
	virtual void cursor_set_custom_image(const Ref<Resource>& p_cursor,
		DisplayServerEnums::CursorShape p_shape = DisplayServerEnums::CURSOR_ARROW,
		const Vector2& p_hotspot = Vector2());

	/* KEYBOARD */

	virtual Point2i ime_get_selection() const;
	virtual String ime_get_text() const;

	virtual void virtual_keyboard_show(const String& p_existing_text,
		const Rect2& p_screen_rect = Rect2(),
		DisplayServerEnums::VirtualKeyboardType p_type = DisplayServerEnums::KEYBOARD_TYPE_DEFAULT,
		int p_max_length = -1, int p_cursor_start = -1, int p_cursor_end = -1);
	virtual void virtual_keyboard_hide();

	// Returns height of the currently shown virtual keyboard (0 if keyboard is hidden).
	virtual int virtual_keyboard_get_height() const;

	virtual bool has_hardware_keyboard() const;

	virtual int keyboard_get_layout_count() const;
	virtual int keyboard_get_current_layout() const;
	virtual void keyboard_set_current_layout(int p_index);
	virtual String keyboard_get_layout_language(int p_index) const;
	virtual String keyboard_get_layout_name(int p_index) const;
	virtual Key keyboard_get_keycode_from_physical(Key p_keycode) const;
	virtual Key keyboard_get_label_from_physical(Key p_keycode) const;

	/* TABLET */

	virtual int tablet_get_driver_count() const { return 1; }

	virtual String tablet_get_driver_name(int p_driver) const { return "default"; }

	virtual String tablet_get_current_driver() const { return "default"; }

	virtual void tablet_set_current_driver(const String& p_driver) {}

	/* CLIPBOARD */

	virtual void clipboard_set(const String& p_text);
	virtual String clipboard_get() const;
	virtual Ref<Image> clipboard_get_image() const;
	virtual bool clipboard_has() const;
	virtual bool clipboard_has_image() const;
	virtual void clipboard_set_primary(const String& p_text);
	virtual String clipboard_get_primary() const;

	/* SCREEN */

	static constexpr float SCREEN_REFRESH_RATE_FALLBACK = -1.0f;

	virtual Rect2i get_display_safe_area(
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const
	{
		return screen_get_usable_rect(p_screen);
	}

	int _get_screen_index(int p_screen) const
	{
		switch (p_screen) {
		case DisplayServerEnums::SCREEN_WITH_MOUSE_FOCUS: {
			const Rect2i rect = Rect2i(mouse_get_position(), Vector2i(1, 1));
			return get_screen_from_rect(rect);
		} break;
		case DisplayServerEnums::SCREEN_WITH_KEYBOARD_FOCUS: {
			return get_keyboard_focus_screen();
		} break;
		case DisplayServerEnums::SCREEN_PRIMARY: {
			return get_primary_screen();
		} break;
		case DisplayServerEnums::SCREEN_OF_MAIN_WINDOW: {
			return window_get_current_screen(DisplayServerEnums::MAIN_WINDOW_ID);
		} break;
		default: {
			return p_screen;
		} break;
		}
	}

	virtual int get_screen_count() const = 0;
	virtual int get_primary_screen() const = 0;

	virtual int get_keyboard_focus_screen() const { return get_primary_screen(); }

	virtual int get_screen_from_rect(const Rect2& p_rect) const;
	virtual Point2i screen_get_position(
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const = 0;
	virtual Size2i screen_get_size(
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const = 0;
	virtual Rect2i screen_get_usable_rect(
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const = 0;
	virtual int screen_get_dpi(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const = 0;
	virtual float screen_get_scale(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const;

	virtual float screen_get_max_scale() const
	{
		float max_scale = 1.f;
		int screen_count = get_screen_count();
		for (int i = 0; i < screen_count; i++) {
			max_scale = std::fmax(max_scale, screen_get_scale(i));
		}
		return max_scale;
	}

	virtual float screen_get_refresh_rate(
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const = 0;

	virtual Color screen_get_pixel(const Point2i& p_position) const { return Color(); }

	virtual Ref<Image> screen_get_image(
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const
	{
		return Ref<Image>();
	}

	virtual Ref<Image> screen_get_image_rect(const Rect2i& p_rect) const { return Ref<Image>(); }

	virtual bool is_touchscreen_available() const;

	virtual void screen_set_orientation(DisplayServerEnums::ScreenOrientation p_orientation,
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);
	virtual DisplayServerEnums::ScreenOrientation screen_get_orientation(
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const;

	virtual void screen_set_keep_on(bool p_enable); // disable screensaver
	virtual bool screen_is_kept_on() const;

	/* WINDOW */

protected:
	static bool _get_window_early_clear_override(Color& r_color);

public:
	virtual Vector<DisplayServerEnums::WindowID> get_window_list() const = 0;

	virtual DisplayServerEnums::WindowID create_sub_window(DisplayServerEnums::WindowMode p_mode,
		DisplayServerEnums::VSyncMode p_vsync_mode, uint32_t p_flags,
		const Rect2i& p_rect = Rect2i(), bool p_exclusive = false,
		DisplayServerEnums::WindowID p_transient_parent = DisplayServerEnums::INVALID_WINDOW_ID);
	virtual void show_window(DisplayServerEnums::WindowID p_id);
	virtual void delete_sub_window(DisplayServerEnums::WindowID p_id);

	virtual DisplayServerEnums::WindowID window_get_active_popup() const
	{
		return DisplayServerEnums::INVALID_WINDOW_ID;
	}

	virtual void window_set_popup_safe_rect(
		DisplayServerEnums::WindowID p_window, const Rect2i& p_rect)
	{
	}

	virtual Rect2i window_get_popup_safe_rect(DisplayServerEnums::WindowID p_window) const
	{
		return Rect2i();
	}

	virtual int64_t window_get_native_handle(DisplayServerEnums::HandleType p_handle_type,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const;

	virtual DisplayServerEnums::WindowID get_window_at_screen_position(
		const Point2i& p_position) const = 0;

	virtual void window_set_title(const String& p_title,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) = 0;

	virtual Size2i window_get_title_size(const String& p_title,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const
	{
		return Size2i();
	}

	virtual void window_set_mouse_passthrough(const Vector<Vector2>& p_region,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);

	virtual int window_get_current_screen(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;
	virtual void window_set_current_screen(int p_screen,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) = 0;

	virtual Point2i window_get_position(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;
	virtual Point2i window_get_position_with_decorations(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;
	virtual void window_set_position(const Point2i& p_position,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) = 0;

	virtual void window_set_transient(
		DisplayServerEnums::WindowID p_window, DisplayServerEnums::WindowID p_parent) = 0;
	virtual void window_set_exclusive(DisplayServerEnums::WindowID p_window, bool p_exclusive);

	virtual void window_set_max_size(const Size2i p_size,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) = 0;
	virtual Size2i window_get_max_size(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;

	virtual void window_set_min_size(const Size2i p_size,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) = 0;
	virtual Size2i window_get_min_size(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;

	virtual void window_set_size(const Size2i p_size,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) = 0;
	virtual Size2i window_get_size(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;
	virtual Size2i window_get_size_with_decorations(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;

	virtual float window_get_scale(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const
	{
		int screen = window_get_current_screen(p_window);
		return screen_get_scale(screen);
	}

	virtual void window_set_mode(DisplayServerEnums::WindowMode p_mode,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) = 0;
	virtual DisplayServerEnums::WindowMode window_get_mode(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;

	virtual void window_set_vsync_mode(DisplayServerEnums::VSyncMode p_vsync_mode,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	virtual DisplayServerEnums::VSyncMode window_get_vsync_mode(
		DisplayServerEnums::WindowID p_window) const;

	virtual bool window_is_hdr_output_supported(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const;

	virtual void window_request_hdr_output(const bool p_enable,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	virtual bool window_is_hdr_output_requested(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const;
	virtual bool window_is_hdr_output_enabled(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const;

	virtual void window_set_hdr_output_reference_luminance(const float p_reference_luminance,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	virtual float window_get_hdr_output_reference_luminance(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const;
	virtual float window_get_hdr_output_current_reference_luminance(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const;

	virtual void window_set_hdr_output_max_luminance(const float p_max_luminance,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	virtual float window_get_hdr_output_max_luminance(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const;
	virtual float window_get_hdr_output_current_max_luminance(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const;

	virtual void window_set_icon(const Ref<Image>& p_icon,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID)
	{
	}

	virtual float window_get_output_max_linear_value(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const;

	virtual bool window_is_maximize_allowed(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;

	virtual void window_set_flag(DisplayServerEnums::WindowFlags p_flag, bool p_enabled,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) = 0;
	virtual bool window_get_flag(DisplayServerEnums::WindowFlags p_flag,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;

	virtual void window_request_attention(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) = 0;

	virtual void window_set_taskbar_progress_value(
		float p_value, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID)
	{
	}

	virtual void window_set_taskbar_progress_state(DisplayServerEnums::ProgressState p_state,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID)
	{
	}

	virtual void window_move_to_foreground(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) = 0;
	virtual bool window_is_focused(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;

	virtual DisplayServerEnums::WindowID get_focused_window() const;

	virtual void window_set_window_buttons_offset(const Vector2i& p_offset,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID)
	{
	}

	virtual Vector3i window_get_safe_title_margins(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const
	{
		return Vector3i();
	}

	virtual bool window_can_draw(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const = 0;

	virtual bool can_any_window_draw() const = 0;

	virtual void window_set_ime_active(const bool p_active,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	virtual void window_set_ime_position(const Point2i& p_pos,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);

	virtual bool window_maximize_on_title_dbl_click() const { return false; }

	virtual bool window_minimize_on_title_dbl_click() const { return false; }

	virtual void window_start_drag(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID)
	{
	}

	virtual void window_set_color(const Color& p_color) {}

	virtual void window_start_resize(DisplayServerEnums::WindowResizeEdge p_edge,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID)
	{
	}

	// necessary for GL focus, may be able to use one of the existing functions for this, not sure
	// yet
	virtual void gl_window_make_current(DisplayServerEnums::WindowID p_window_id);

	virtual bool is_window_transparency_available() const { return false; }

	/* PROCESS */

	virtual void enable_for_stealing_focus(ProcessID pid);

	virtual Error embed_process(DisplayServerEnums::WindowID p_window, ProcessID p_pid,
		const Rect2i& p_rect, bool p_visible, bool p_grab_focus);
	virtual Error request_close_embedded_process(ProcessID p_pid);
	virtual Error remove_embedded_process(ProcessID p_pid);
	virtual ProcessID get_focused_process_id();

	/* DIALOGS */

	virtual bool get_swap_cancel_ok();

	virtual void show_emoji_and_symbol_picker() const;

	/* STATUS INDICATOR */

	virtual void status_indicator_set_icon(
		DisplayServerEnums::IndicatorID p_id, const Ref<Texture2D>& p_icon);
	virtual void status_indicator_set_tooltip(
		DisplayServerEnums::IndicatorID p_id, const String& p_tooltip);
	virtual void status_indicator_set_menu(
		DisplayServerEnums::IndicatorID p_id, const RID& p_menu_rid);
	virtual Rect2 status_indicator_get_rect(DisplayServerEnums::IndicatorID p_id) const;
	virtual void delete_status_indicator(DisplayServerEnums::IndicatorID p_id);

	/* OUTPUT */

public:
	/* PICTURE_IN_PICTURE */
	virtual bool is_in_pip_mode(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID)
	{
		return false;
	}

	virtual void pip_mode_enter(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID)
	{
	}

	virtual void pip_mode_set_aspect_ratio(int p_numerator, int p_denominator,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID)
	{
	}

	virtual void pip_mode_set_auto_enter_on_background(bool p_auto_enter_on_background,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID)
	{
	}

	/* ACCESSIBILITY */

public:
	virtual int accessibility_should_increase_contrast() const { return -1; }

	virtual int accessibility_should_reduce_animation() const { return -1; }

	virtual int accessibility_should_reduce_transparency() const { return -1; }

	virtual int accessibility_screen_reader_active() const { return -1; }

#ifndef DISABLE_DEPRECATED
	virtual RID accessibility_create_element(
		DisplayServerEnums::WindowID p_window_id, DisplayServerEnums::AccessibilityRole p_role);
	virtual RID accessibility_create_sub_element(const RID& p_parent_rid,
		DisplayServerEnums::AccessibilityRole p_role, int p_insert_pos = -1);
	virtual RID accessibility_create_sub_text_edit_elements(const RID& p_parent_rid,
		const RID& p_shaped_text, float p_min_height, int p_insert_pos = -1,
		bool p_is_last_line = false);
	virtual bool accessibility_has_element(const RID& p_id) const;
	virtual void accessibility_free_element(const RID& p_id);

	virtual void accessibility_update_set_focus(const RID& p_id);
	virtual RID accessibility_get_window_root(DisplayServerEnums::WindowID p_window_id) const;

	virtual void accessibility_set_window_rect(
		DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out, const Rect2& p_rect_in);
	virtual void accessibility_set_window_focused(
		DisplayServerEnums::WindowID p_window_id, bool p_focused);
	virtual void accessibility_window_activation_completed(DisplayServerEnums::WindowID
			p_window_id); // Note: internal method used by Window, do not expose.
	virtual void accessibility_window_deactivation_completed(DisplayServerEnums::WindowID
			p_window_id); // Note: internal method used by Window, do not expose.

	virtual void accessibility_update_set_role(
		const RID& p_id, DisplayServerEnums::AccessibilityRole p_role);
	virtual void accessibility_update_set_name(const RID& p_id, const String& p_name);
	virtual void accessibility_update_set_extra_info(
		const RID& p_id, const String& p_name_extra_info);
	virtual void accessibility_update_set_description(const RID& p_id, const String& p_description);
	virtual void accessibility_update_set_value(const RID& p_id, const String& p_value);
	virtual void accessibility_update_set_tooltip(const RID& p_id, const String& p_tooltip);
	virtual void accessibility_update_set_bounds(const RID& p_id, const Rect2& p_rect);
	virtual void accessibility_update_set_transform(
		const RID& p_id, const Transform2D& p_transform);
	virtual void accessibility_update_add_child(const RID& p_id, const RID& p_child_id);
	virtual void accessibility_update_add_related_controls(
		const RID& p_id, const RID& p_related_id);
	virtual void accessibility_update_add_related_details(const RID& p_id, const RID& p_related_id);
	virtual void accessibility_update_add_related_described_by(
		const RID& p_id, const RID& p_related_id);
	virtual void accessibility_update_add_related_flow_to(const RID& p_id, const RID& p_related_id);
	virtual void accessibility_update_add_related_labeled_by(
		const RID& p_id, const RID& p_related_id);
	virtual void accessibility_update_add_related_radio_group(
		const RID& p_id, const RID& p_related_id);
	virtual void accessibility_update_set_active_descendant(const RID& p_id, const RID& p_other_id);
	virtual void accessibility_update_set_next_on_line(const RID& p_id, const RID& p_other_id);
	virtual void accessibility_update_set_previous_on_line(const RID& p_id, const RID& p_other_id);
	virtual void accessibility_update_set_member_of(const RID& p_id, const RID& p_group_id);
	virtual void accessibility_update_set_in_page_link_target(
		const RID& p_id, const RID& p_other_id);
	virtual void accessibility_update_set_error_message(const RID& p_id, const RID& p_other_id);
	virtual void accessibility_update_set_live(
		const RID& p_id, DisplayServerEnums::AccessibilityLiveMode p_live);
	virtual void accessibility_update_add_custom_action(
		const RID& p_id, int p_action_id, const String& p_action_description);
	virtual void accessibility_update_set_table_row_count(const RID& p_id, int p_count);
	virtual void accessibility_update_set_table_column_count(const RID& p_id, int p_count);
	virtual void accessibility_update_set_table_row_index(const RID& p_id, int p_index);
	virtual void accessibility_update_set_table_column_index(const RID& p_id, int p_index);
	virtual void accessibility_update_set_table_cell_position(
		const RID& p_id, int p_row_index, int p_column_index);
	virtual void accessibility_update_set_table_cell_span(
		const RID& p_id, int p_row_span, int p_column_span);
	virtual void accessibility_update_set_list_item_count(const RID& p_id, int p_size);
	virtual void accessibility_update_set_list_item_index(const RID& p_id, int p_index);
	virtual void accessibility_update_set_list_item_level(const RID& p_id, int p_level);
	virtual void accessibility_update_set_list_item_selected(const RID& p_id, bool p_selected);
	virtual void accessibility_update_set_list_item_expanded(const RID& p_id, bool p_expanded);
	virtual void accessibility_update_set_popup_type(
		const RID& p_id, DisplayServerEnums::AccessibilityPopupType p_popup);
	virtual void accessibility_update_set_checked(const RID& p_id, bool p_checekd);
	virtual void accessibility_update_set_num_value(const RID& p_id, double p_position);
	virtual void accessibility_update_set_num_range(const RID& p_id, double p_min, double p_max);
	virtual void accessibility_update_set_num_step(const RID& p_id, double p_step);
	virtual void accessibility_update_set_num_jump(const RID& p_id, double p_jump);
	virtual void accessibility_update_set_scroll_x(const RID& p_id, double p_position);
	virtual void accessibility_update_set_scroll_x_range(
		const RID& p_id, double p_min, double p_max);
	virtual void accessibility_update_set_scroll_y(const RID& p_id, double p_position);
	virtual void accessibility_update_set_scroll_y_range(
		const RID& p_id, double p_min, double p_max);
	virtual void accessibility_update_set_text_decorations(
		const RID& p_id, bool p_underline, bool p_strikethrough, bool p_overline);
	virtual void accessibility_update_set_text_align(const RID& p_id, HorizontalAlignment p_align);
	virtual void accessibility_update_set_text_selection(const RID& p_id,
		const RID& p_text_start_id, int p_start_char, const RID& p_text_end_id, int p_end_char);
	virtual void accessibility_update_set_flag(
		const RID& p_id, DisplayServerEnums::AccessibilityFlags p_flag, bool p_value);
	virtual void accessibility_update_set_classname(const RID& p_id, const String& p_classname);
	virtual void accessibility_update_set_placeholder(const RID& p_id, const String& p_placeholder);
	virtual void accessibility_update_set_language(const RID& p_id, const String& p_language);
	virtual void accessibility_update_set_text_orientation(const RID& p_id, bool p_vertical);
	virtual void accessibility_update_set_list_orientation(const RID& p_id, bool p_vertical);
	virtual void accessibility_update_set_shortcut(const RID& p_id, const String& p_shortcut);
	virtual void accessibility_update_set_url(const RID& p_id, const String& p_url);
	virtual void accessibility_update_set_role_description(
		const RID& p_id, const String& p_description);
	virtual void accessibility_update_set_state_description(
		const RID& p_id, const String& p_description);
	virtual void accessibility_update_set_color_value(const RID& p_id, const Color& p_color);
	virtual void accessibility_update_set_background_color(const RID& p_id, const Color& p_color);
	virtual void accessibility_update_set_foreground_color(const RID& p_id, const Color& p_color);
#endif // DISABLE_DEPRECATED
	virtual int get_display_rotation() const { return 0; }
};

class DisplayServer final
{
	friend class DisplayServerDriver;
public:
	static inline RenderingContextDriver* (*create_default_rendering_context)() = nullptr;
private:

	enum
	{
		MAX_SERVERS = 64
	};

public:
	typedef DisplayServerDriver* (*CreateFunction)(const String&, DisplayServerEnums::WindowMode,
		DisplayServerEnums::VSyncMode, uint32_t, const Point2i*, const Size2i&, int p_screen,
		DisplayServerEnums::Context, int64_t p_parent_window, Error& r_error);
	typedef Vector<String> (*GetRenderingDriversFunction)();

private:
	static const char* server_create_names[MAX_SERVERS];
	static CreateFunction server_create_functions[MAX_SERVERS];
	static GetRenderingDriversFunction server_get_drivers_functions[MAX_SERVERS];
	static int server_create_count;

	static bool window_early_clear_override_enabled;
	static Color window_early_clear_override_color;

	static void _bind_driver(DisplayServerDriver* p_driver);
	static void _unbind_driver(DisplayServerDriver* p_driver);

	static void _input_set_mouse_mode(InputClassEnums::MouseMode p_mode);
	static InputClassEnums::MouseMode _input_get_mouse_mode();
	static void _input_set_mouse_mode_override(InputClassEnums::MouseMode p_mode);
	static InputClassEnums::MouseMode _input_get_mouse_mode_override();
	static void _input_set_mouse_mode_override_enabled(bool p_enabled);
	static bool _input_is_mouse_mode_override_enabled();
	static void _input_warp(const Vector2& p_to_pos);
	static InputClassEnums::CursorShape _input_get_current_cursor_shape();
	static void _input_set_custom_mouse_cursor_func(
		const Ref<Resource>& p_image, InputClassEnums::CursorShape p_shape, const Vector2& p_hotspot);

#ifndef DISABLE_DEPRECATED
	static RID _accessibility_create_sub_text_edit_elements_bind_compat_113459(
		const RID& p_parent_rid, const RID& p_shaped_text, float p_min_height,
		int p_insert_pos = -1);
#endif

public:
	DisplayServer() = delete;

	static constexpr float SCREEN_REFRESH_RATE_FALLBACK =
		DisplayServerDriver::SCREEN_REFRESH_RATE_FALLBACK;

	static inline DisplayServerDriver* driver = nullptr;

	static void register_create_function(
		const char* p_name, CreateFunction p_function, GetRenderingDriversFunction p_get_drivers);
	static int get_create_function_count();
	static const char* get_create_function_name(int p_index);
	static Vector<String> get_create_function_rendering_drivers(int p_index);
	static DisplayServerDriver* create(int p_index, const String& p_rendering_driver,
		DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode,
		uint32_t p_flags, const Vector2i* p_position, const Vector2i& p_resolution, int p_screen,
		DisplayServerEnums::Context p_context, int64_t p_parent_window, Error& r_error);
	static void finalize();
	_FORCE_INLINE_ static bool is_initialized() { return driver != nullptr; }
	_FORCE_INLINE_ static DisplayServerDriver* get_driver() { return driver; }
	template <typename T> _FORCE_INLINE_ static T* driver_as()
	{
		return dynamic_cast<T*>(driver);
	}

	static Error init_rendering_device();

	static inline DisplayServerEnums::RenderingDeviceCreationStatus created_rendering_device =
		DisplayServerEnums::RenderingDeviceCreationStatus::UNKNOWN;
	static bool can_create_rendering_device();

	static inline DisplayServerEnums::RenderingDeviceCreationStatus supported_rendering_device =
		DisplayServerEnums::RenderingDeviceCreationStatus::UNKNOWN;
	static bool is_rendering_device_supported();

	static void set_early_window_clear_color_override(
		bool p_enabled, Color p_color = Color(0, 0, 0, 0));

	static String get_name();
	static void set_context(DisplayServerEnums::Context p_context);
	static void set_native_icon(const String& p_filename);
	static void set_icon(const Ref<Image>& p_icon);
	static bool has_feature(DisplayServerEnums::Feature p_feature);
	static void process_events();
	static void force_process_and_drop_events();
	static void release_rendering_thread();
	static void swap_buffers();
	static void beep();
	static bool tts_is_speaking();
	static bool tts_is_paused();
	static PackedStringArray tts_get_voices_for_language(const String& p_language);
	static void tts_speak(const String& p_text, const String& p_voice, int p_volume = 50, float p_pitch = 1.f, float p_rate = 1.f, int64_t p_utterance_id = 0, bool p_interrupt = false);
	static void tts_pause();
	static void tts_resume();
	static void tts_stop();
	static void tts_post_utterance_event(DisplayServerEnums::TTSUtteranceEvent p_event, int64_t p_id, int p_pos = 0);
	static bool is_dark_mode_supported();
	static bool is_dark_mode();
	static Color get_accent_color();
	static Color get_base_color();
	static void mouse_set_mode(DisplayServerEnums::MouseMode p_mode);
	static DisplayServerEnums::MouseMode mouse_get_mode();
	static void mouse_set_mode_override(DisplayServerEnums::MouseMode p_mode);
	static DisplayServerEnums::MouseMode mouse_get_mode_override();
	static void mouse_set_mode_override_enabled(bool p_override_enabled);
	static bool mouse_is_mode_override_enabled();
	static void warp_mouse(const Point2i& p_position);
	static Point2i mouse_get_position();
	static uint32_t mouse_get_button_state();
	static void cursor_set_shape(DisplayServerEnums::CursorShape p_shape);
	static DisplayServerEnums::CursorShape cursor_get_shape();
	static void cursor_set_custom_image(const Ref<Resource>& p_cursor, DisplayServerEnums::CursorShape p_shape = DisplayServerEnums::CURSOR_ARROW, const Vector2& p_hotspot = Vector2());
	static Point2i ime_get_selection();
	static String ime_get_text();
	static void virtual_keyboard_show(const String& p_existing_text, const Rect2& p_screen_rect = Rect2(), DisplayServerEnums::VirtualKeyboardType p_type = DisplayServerEnums::KEYBOARD_TYPE_DEFAULT, int p_max_length = -1, int p_cursor_start = -1, int p_cursor_end = -1);
	static void virtual_keyboard_hide();
	static int virtual_keyboard_get_height();
	static bool has_hardware_keyboard();
	static int keyboard_get_layout_count();
	static int keyboard_get_current_layout();
	static void keyboard_set_current_layout(int p_index);
	static String keyboard_get_layout_language(int p_index);
	static String keyboard_get_layout_name(int p_index);
	static Key keyboard_get_keycode_from_physical(Key p_keycode);
	static Key keyboard_get_label_from_physical(Key p_keycode);
	static int tablet_get_driver_count();
	static String tablet_get_driver_name(int p_driver);
	static String tablet_get_current_driver();
	static void tablet_set_current_driver(const String& p_driver);
	static void clipboard_set(const String& p_text);
	static String clipboard_get();
	static Ref<Image> clipboard_get_image();
	static bool clipboard_has();
	static bool clipboard_has_image();
	static void clipboard_set_primary(const String& p_text);
	static String clipboard_get_primary();
	static Rect2i get_display_safe_area(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);
	static int get_screen_count();
	static int get_primary_screen();
	static int get_keyboard_focus_screen();
	static int get_screen_from_rect(const Rect2& p_rect);
	static Point2i screen_get_position(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);
	static Size2i screen_get_size(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);
	static Rect2i screen_get_usable_rect(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);
	static int screen_get_dpi(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);
	static float screen_get_scale(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);
	static float screen_get_max_scale();
	static float screen_get_refresh_rate(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);
	static Color screen_get_pixel(const Point2i& p_position);
	static Ref<Image> screen_get_image(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);
	static Ref<Image> screen_get_image_rect(const Rect2i& p_rect);
	static bool is_touchscreen_available();
	static void screen_set_orientation(DisplayServerEnums::ScreenOrientation p_orientation, int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);
	static DisplayServerEnums::ScreenOrientation screen_get_orientation(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);
	static void screen_set_keep_on(bool p_enable);
	static bool screen_is_kept_on();
	static Vector<DisplayServerEnums::WindowID> get_window_list();
	static DisplayServerEnums::WindowID create_sub_window(DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode, uint32_t p_flags, const Rect2i& p_rect = Rect2i(), bool p_exclusive = false, DisplayServerEnums::WindowID p_transient_parent = DisplayServerEnums::INVALID_WINDOW_ID);
	static void show_window(DisplayServerEnums::WindowID p_id);
	static void delete_sub_window(DisplayServerEnums::WindowID p_id);
	static DisplayServerEnums::WindowID window_get_active_popup();
	static void window_set_popup_safe_rect(DisplayServerEnums::WindowID p_window, const Rect2i& p_rect);
	static Rect2i window_get_popup_safe_rect(DisplayServerEnums::WindowID p_window);
	static int64_t window_get_native_handle(DisplayServerEnums::HandleType p_handle_type, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static DisplayServerEnums::WindowID get_window_at_screen_position(const Point2i& p_position);
	static void window_set_title(const String& p_title, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static Size2i window_get_title_size(const String& p_title, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_mouse_passthrough(const Vector<Vector2>& p_region, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static int window_get_current_screen(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_current_screen(int p_screen, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static Point2i window_get_position(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static Point2i window_get_position_with_decorations(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_position(const Point2i& p_position, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_transient(DisplayServerEnums::WindowID p_window, DisplayServerEnums::WindowID p_parent);
	static void window_set_exclusive(DisplayServerEnums::WindowID p_window, bool p_exclusive);
	static void window_set_max_size(const Size2i p_size, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static Size2i window_get_max_size(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_min_size(const Size2i p_size, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static Size2i window_get_min_size(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_size(const Size2i p_size, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static Size2i window_get_size(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static Size2i window_get_size_with_decorations(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static float window_get_scale(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_mode(DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static DisplayServerEnums::WindowMode window_get_mode(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_vsync_mode(DisplayServerEnums::VSyncMode p_vsync_mode, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static DisplayServerEnums::VSyncMode window_get_vsync_mode(DisplayServerEnums::WindowID p_window);
	static bool window_is_hdr_output_supported(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_request_hdr_output(const bool p_enable, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static bool window_is_hdr_output_requested(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static bool window_is_hdr_output_enabled(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_hdr_output_reference_luminance(const float p_reference_luminance, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static float window_get_hdr_output_reference_luminance(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static float window_get_hdr_output_current_reference_luminance(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_hdr_output_max_luminance(const float p_max_luminance, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static float window_get_hdr_output_max_luminance(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static float window_get_hdr_output_current_max_luminance(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_icon(const Ref<Image>& p_icon, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static float window_get_output_max_linear_value(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static bool window_is_maximize_allowed(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_flag(DisplayServerEnums::WindowFlags p_flag, bool p_enabled, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static bool window_get_flag(DisplayServerEnums::WindowFlags p_flag, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_request_attention(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_taskbar_progress_value(float p_value, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_taskbar_progress_state(DisplayServerEnums::ProgressState p_state, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_move_to_foreground(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static bool window_is_focused(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static DisplayServerEnums::WindowID get_focused_window();
	static void window_set_window_buttons_offset(const Vector2i& p_offset, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static Vector3i window_get_safe_title_margins(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static bool window_can_draw(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static bool can_any_window_draw();
	static void window_set_ime_active(const bool p_active, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_ime_position(const Point2i& p_pos, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static bool window_maximize_on_title_dbl_click();
	static bool window_minimize_on_title_dbl_click();
	static void window_start_drag(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void window_set_color(const Color& p_color);
	static void window_start_resize(DisplayServerEnums::WindowResizeEdge p_edge, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void gl_window_make_current(DisplayServerEnums::WindowID p_window_id);
	static bool is_window_transparency_available();
	static void enable_for_stealing_focus(ProcessID pid);
	static Error embed_process(DisplayServerEnums::WindowID p_window, ProcessID p_pid, const Rect2i& p_rect, bool p_visible, bool p_grab_focus);
	static Error request_close_embedded_process(ProcessID p_pid);
	static Error remove_embedded_process(ProcessID p_pid);
	static ProcessID get_focused_process_id();
	static bool get_swap_cancel_ok();
	static void show_emoji_and_symbol_picker();
	static void status_indicator_set_icon(DisplayServerEnums::IndicatorID p_id, const Ref<Texture2D>& p_icon);
	static void status_indicator_set_tooltip(DisplayServerEnums::IndicatorID p_id, const String& p_tooltip);
	static void status_indicator_set_menu(DisplayServerEnums::IndicatorID p_id, const RID& p_menu_rid);
	static Rect2 status_indicator_get_rect(DisplayServerEnums::IndicatorID p_id);
	static void delete_status_indicator(DisplayServerEnums::IndicatorID p_id);
	static bool is_in_pip_mode(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void pip_mode_enter(DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void pip_mode_set_aspect_ratio(int p_numerator, int p_denominator, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static void pip_mode_set_auto_enter_on_background(bool p_auto_enter_on_background, DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID);
	static int accessibility_should_increase_contrast();
	static int accessibility_should_reduce_animation();
	static int accessibility_should_reduce_transparency();
	static int accessibility_screen_reader_active();

#ifndef DISABLE_DEPRECATED
	static RID accessibility_create_element(DisplayServerEnums::WindowID p_window_id, DisplayServerEnums::AccessibilityRole p_role);
	static RID accessibility_create_sub_element(const RID& p_parent_rid, DisplayServerEnums::AccessibilityRole p_role, int p_insert_pos = -1);
	static RID accessibility_create_sub_text_edit_elements(const RID& p_parent_rid, const RID& p_shaped_text, float p_min_height, int p_insert_pos = -1, bool p_is_last_line = false);
	static bool accessibility_has_element(const RID& p_id);
	static void accessibility_free_element(const RID& p_id);
	static void accessibility_update_set_focus(const RID& p_id);
	static RID accessibility_get_window_root(DisplayServerEnums::WindowID p_window_id);
	static void accessibility_set_window_rect(DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out, const Rect2& p_rect_in);
	static void accessibility_set_window_focused(DisplayServerEnums::WindowID p_window_id, bool p_focused);
	static void accessibility_window_activation_completed(DisplayServerEnums::WindowID p_window_id);
	static void accessibility_window_deactivation_completed(DisplayServerEnums::WindowID p_window_id);
	static void accessibility_update_set_role(const RID& p_id, DisplayServerEnums::AccessibilityRole p_role);
	static void accessibility_update_set_name(const RID& p_id, const String& p_name);
	static void accessibility_update_set_extra_info(const RID& p_id, const String& p_name_extra_info);
	static void accessibility_update_set_description(const RID& p_id, const String& p_description);
	static void accessibility_update_set_value(const RID& p_id, const String& p_value);
	static void accessibility_update_set_tooltip(const RID& p_id, const String& p_tooltip);
	static void accessibility_update_set_bounds(const RID& p_id, const Rect2& p_rect);
	static void accessibility_update_set_transform(const RID& p_id, const Transform2D& p_transform);
	static void accessibility_update_add_child(const RID& p_id, const RID& p_child_id);
	static void accessibility_update_add_related_controls(const RID& p_id, const RID& p_related_id);
	static void accessibility_update_add_related_details(const RID& p_id, const RID& p_related_id);
	static void accessibility_update_add_related_described_by(const RID& p_id, const RID& p_related_id);
	static void accessibility_update_add_related_flow_to(const RID& p_id, const RID& p_related_id);
	static void accessibility_update_add_related_labeled_by(const RID& p_id, const RID& p_related_id);
	static void accessibility_update_add_related_radio_group(const RID& p_id, const RID& p_related_id);
	static void accessibility_update_set_active_descendant(const RID& p_id, const RID& p_other_id);
	static void accessibility_update_set_next_on_line(const RID& p_id, const RID& p_other_id);
	static void accessibility_update_set_previous_on_line(const RID& p_id, const RID& p_other_id);
	static void accessibility_update_set_member_of(const RID& p_id, const RID& p_group_id);
	static void accessibility_update_set_in_page_link_target(const RID& p_id, const RID& p_other_id);
	static void accessibility_update_set_error_message(const RID& p_id, const RID& p_other_id);
	static void accessibility_update_set_live(const RID& p_id, DisplayServerEnums::AccessibilityLiveMode p_live);
	static void accessibility_update_add_custom_action(const RID& p_id, int p_action_id, const String& p_action_description);
	static void accessibility_update_set_table_row_count(const RID& p_id, int p_count);
	static void accessibility_update_set_table_column_count(const RID& p_id, int p_count);
	static void accessibility_update_set_table_row_index(const RID& p_id, int p_index);
	static void accessibility_update_set_table_column_index(const RID& p_id, int p_index);
	static void accessibility_update_set_table_cell_position(const RID& p_id, int p_row_index, int p_column_index);
	static void accessibility_update_set_table_cell_span(const RID& p_id, int p_row_span, int p_column_span);
	static void accessibility_update_set_list_item_count(const RID& p_id, int p_size);
	static void accessibility_update_set_list_item_index(const RID& p_id, int p_index);
	static void accessibility_update_set_list_item_level(const RID& p_id, int p_level);
	static void accessibility_update_set_list_item_selected(const RID& p_id, bool p_selected);
	static void accessibility_update_set_list_item_expanded(const RID& p_id, bool p_expanded);
	static void accessibility_update_set_popup_type(const RID& p_id, DisplayServerEnums::AccessibilityPopupType p_popup);
	static void accessibility_update_set_checked(const RID& p_id, bool p_checekd);
	static void accessibility_update_set_num_value(const RID& p_id, double p_position);
	static void accessibility_update_set_num_range(const RID& p_id, double p_min, double p_max);
	static void accessibility_update_set_num_step(const RID& p_id, double p_step);
	static void accessibility_update_set_num_jump(const RID& p_id, double p_jump);
	static void accessibility_update_set_scroll_x(const RID& p_id, double p_position);
	static void accessibility_update_set_scroll_x_range(const RID& p_id, double p_min, double p_max);
	static void accessibility_update_set_scroll_y(const RID& p_id, double p_position);
	static void accessibility_update_set_scroll_y_range(const RID& p_id, double p_min, double p_max);
	static void accessibility_update_set_text_decorations(const RID& p_id, bool p_underline, bool p_strikethrough, bool p_overline);
	static void accessibility_update_set_text_align(const RID& p_id, HorizontalAlignment p_align);
	static void accessibility_update_set_text_selection(const RID& p_id, const RID& p_text_start_id, int p_start_char, const RID& p_text_end_id, int p_end_char);
	static void accessibility_update_set_flag(const RID& p_id, DisplayServerEnums::AccessibilityFlags p_flag, bool p_value);
	static void accessibility_update_set_classname(const RID& p_id, const String& p_classname);
	static void accessibility_update_set_placeholder(const RID& p_id, const String& p_placeholder);
	static void accessibility_update_set_language(const RID& p_id, const String& p_language);
	static void accessibility_update_set_text_orientation(const RID& p_id, bool p_vertical);
	static void accessibility_update_set_list_orientation(const RID& p_id, bool p_vertical);
	static void accessibility_update_set_shortcut(const RID& p_id, const String& p_shortcut);
	static void accessibility_update_set_url(const RID& p_id, const String& p_url);
	static void accessibility_update_set_role_description(const RID& p_id, const String& p_description);
	static void accessibility_update_set_state_description(const RID& p_id, const String& p_description);
	static void accessibility_update_set_color_value(const RID& p_id, const Color& p_color);
	static void accessibility_update_set_background_color(const RID& p_id, const Color& p_color);
	static void accessibility_update_set_foreground_color(const RID& p_id, const Color& p_color);
#endif // DISABLE_DEPRECATED
};

struct InputEvent;

class DisplayServerHeadless : public DisplayServerDriver
{
private:
	friend class DisplayServer;

	static Vector<String> get_rendering_drivers_func()
	{
		Vector<String> drivers;
		drivers.push_back("dummy");
		return drivers;
	}

	static DisplayServerDriver* create_func(const String& p_rendering_driver,
		DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode,
		uint32_t p_flags, const Vector2i* p_position, const Vector2i& p_resolution, int p_screen,
		DisplayServerEnums::Context p_context, int64_t p_parent_window, Error& r_error);

	static void _dispatch_input_events(const InputEvent& p_event);
	void _dispatch_input_event(const InputEvent& p_event);

public:
	bool has_feature(DisplayServerEnums::Feature p_feature) const override { return false; }

	String get_name() const override { return "headless"; }

	// Stub implementations to prevent warnings from being printed for methods
	// that don't affect the project's behavior in headless mode.

	int get_screen_count() const override { return 0; }

	int get_primary_screen() const override { return 0; }

	Point2i screen_get_position(
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const override
	{
		return Point2i();
	}

	Size2i screen_get_size(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const override
	{
		return Size2i();
	}

	Rect2i screen_get_usable_rect(
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const override
	{
		return Rect2i();
	}

	int screen_get_dpi(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const override
	{
		return 96; /* 0 might cause issues */
	}

	float screen_get_scale(int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const override
	{
		return 1;
	}

	float screen_get_max_scale() const override { return 1; }

	float screen_get_refresh_rate(
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) const override
	{
		return SCREEN_REFRESH_RATE_FALLBACK;
	}

	void screen_set_orientation(DisplayServerEnums::ScreenOrientation p_orientation,
		int p_screen = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) override
	{
	}

	void screen_set_keep_on(bool p_enable) override {}

	Vector<DisplayServerEnums::WindowID> get_window_list() const override
	{
		return Vector<DisplayServerEnums::WindowID>();
	}

	DisplayServerEnums::WindowID create_sub_window(DisplayServerEnums::WindowMode p_mode,
		DisplayServerEnums::VSyncMode p_vsync_mode, uint32_t p_flags,
		const Rect2i& p_rect = Rect2i(), bool p_exclusive = false,
		DisplayServerEnums::WindowID p_transient_parent =
			DisplayServerEnums::INVALID_WINDOW_ID) override
	{
		return 0;
	}

	void show_window(DisplayServerEnums::WindowID p_id) override {}

	void delete_sub_window(DisplayServerEnums::WindowID p_id) override {}

	DisplayServerEnums::WindowID get_window_at_screen_position(
		const Point2i& p_position) const override
	{
		return 0;
	}

	void window_set_title(const String& p_title,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	void window_set_mouse_passthrough(const Vector<Vector2>& p_region,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	int window_get_current_screen(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return DisplayServerEnums::INVALID_SCREEN;
	}

	void window_set_current_screen(int p_screen,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	Point2i window_get_position(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return Point2i();
	}

	Point2i window_get_position_with_decorations(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return Point2i();
	}

	void window_set_position(const Point2i& p_position,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	void window_set_transient(
		DisplayServerEnums::WindowID p_window, DisplayServerEnums::WindowID p_parent) override
	{
	}

	void window_set_max_size(const Size2i p_size,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	Size2i window_get_max_size(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return Size2i();
	}

	void window_set_min_size(const Size2i p_size,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	Size2i window_get_min_size(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return Size2i();
	}

	void window_set_size(const Size2i p_size,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	Size2i window_get_size(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return Size2i();
	}

	Size2i window_get_size_with_decorations(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return Size2i();
	}

	void window_set_mode(DisplayServerEnums::WindowMode p_mode,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	DisplayServerEnums::WindowMode window_get_mode(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return DisplayServerEnums::WINDOW_MODE_MINIMIZED;
	}

	void window_set_vsync_mode(DisplayServerEnums::VSyncMode p_vsync_mode,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	DisplayServerEnums::VSyncMode window_get_vsync_mode(
		DisplayServerEnums::WindowID p_window) const override
	{
		return DisplayServerEnums::VSyncMode::VSYNC_ENABLED;
	}

	bool window_is_maximize_allowed(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return false;
	}

	void window_set_flag(DisplayServerEnums::WindowFlags p_flag, bool p_enabled,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	bool window_get_flag(DisplayServerEnums::WindowFlags p_flag,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return false;
	}

	void window_request_attention(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	void window_set_taskbar_progress_value(float p_value,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	void window_set_taskbar_progress_state(DisplayServerEnums::ProgressState p_state,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	void window_move_to_foreground(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	bool window_is_focused(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return true;
	}

	bool window_can_draw(
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return false;
	}

	bool can_any_window_draw() const override { return false; }

	void window_set_ime_active(const bool p_active,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	void window_set_ime_position(const Point2i& p_pos,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) override
	{
	}

	int64_t window_get_native_handle(DisplayServerEnums::HandleType p_handle_type,
		DisplayServerEnums::WindowID p_window = DisplayServerEnums::MAIN_WINDOW_ID) const override
	{
		return 0;
	}

	void process_events() override;

	void set_native_icon(const String& p_filename) override {}

	void set_icon(const Ref<Image>& p_icon) override {}

	bool tts_is_speaking() const override { return false; }

	bool tts_is_paused() const override { return false; }

	void tts_speak(const String& p_text, const String& p_voice, int p_volume = 50,
		float p_pitch = 1.0f, float p_rate = 1.0f, int64_t p_utterance_id = 0,
		bool p_interrupt = false) override
	{
	}

	void tts_pause() override {}

	void tts_resume() override {}

	void tts_stop() override {}

	void mouse_set_mode(DisplayServerEnums::MouseMode p_mode) override {}

	void mouse_set_mode_override(DisplayServerEnums::MouseMode p_mode) override {}

	void mouse_set_mode_override_enabled(bool p_override_enabled) override {}

	Point2i mouse_get_position() const override { return Point2i(); }

	void clipboard_set(const String& p_text) override {}

	void clipboard_set_primary(const String& p_text) override {}

	void virtual_keyboard_show(const String& p_existing_text, const Rect2& p_screen_rect = Rect2(),
		DisplayServerEnums::VirtualKeyboardType p_type = DisplayServerEnums::KEYBOARD_TYPE_DEFAULT,
		int p_max_length = -1, int p_cursor_start = -1, int p_cursor_end = -1) override
	{
	}

	void virtual_keyboard_hide() override {}

	void cursor_set_shape(DisplayServerEnums::CursorShape p_shape) override {}

	void cursor_set_custom_image(const Ref<Resource>& p_cursor,
		DisplayServerEnums::CursorShape p_shape = DisplayServerEnums::CURSOR_ARROW,
		const Vector2& p_hotspot = Vector2()) override
	{
	}

	void release_rendering_thread() override {}

	void swap_buffers() override {}

	void status_indicator_set_icon(
		DisplayServerEnums::IndicatorID p_id, const Ref<Texture2D>& p_icon) override
	{
	}

	void status_indicator_set_tooltip(
		DisplayServerEnums::IndicatorID p_id, const String& p_tooltip) override
	{
	}

	void delete_status_indicator(DisplayServerEnums::IndicatorID p_id) override {}

	DisplayServerHeadless();
	~DisplayServerHeadless();
};


class Texture2D;

namespace NativeMenuEnums
{
enum Feature
{
	FEATURE_GLOBAL_MENU,
	FEATURE_POPUP_MENU,
	FEATURE_OPEN_CLOSE_CALLBACK,
	FEATURE_HOVER_CALLBACK,
	FEATURE_KEY_CALLBACK,
};

enum SystemMenus
{
	INVALID_MENU_ID,
	MAIN_MENU_ID,
	APPLICATION_MENU_ID,
	WINDOW_MENU_ID,
	HELP_MENU_ID,
	DOCK_MENU_ID,
};
} // namespace NativeMenuEnums

class NativeMenuDriver
{
public:
	using Feature = NativeMenuEnums::Feature;
	using SystemMenus = NativeMenuEnums::SystemMenus;

	static constexpr Feature FEATURE_GLOBAL_MENU = NativeMenuEnums::FEATURE_GLOBAL_MENU;
	static constexpr Feature FEATURE_POPUP_MENU = NativeMenuEnums::FEATURE_POPUP_MENU;
	static constexpr Feature FEATURE_OPEN_CLOSE_CALLBACK =
		NativeMenuEnums::FEATURE_OPEN_CLOSE_CALLBACK;
	static constexpr Feature FEATURE_HOVER_CALLBACK = NativeMenuEnums::FEATURE_HOVER_CALLBACK;
	static constexpr Feature FEATURE_KEY_CALLBACK = NativeMenuEnums::FEATURE_KEY_CALLBACK;

	static constexpr SystemMenus INVALID_MENU_ID = NativeMenuEnums::INVALID_MENU_ID;
	static constexpr SystemMenus MAIN_MENU_ID = NativeMenuEnums::MAIN_MENU_ID;
	static constexpr SystemMenus APPLICATION_MENU_ID = NativeMenuEnums::APPLICATION_MENU_ID;
	static constexpr SystemMenus WINDOW_MENU_ID = NativeMenuEnums::WINDOW_MENU_ID;
	static constexpr SystemMenus HELP_MENU_ID = NativeMenuEnums::HELP_MENU_ID;
	static constexpr SystemMenus DOCK_MENU_ID = NativeMenuEnums::DOCK_MENU_ID;

	virtual bool has_feature(Feature p_feature) const;

	virtual bool has_system_menu(SystemMenus p_menu_id) const;
	virtual RID get_system_menu(SystemMenus p_menu_id) const;
	virtual String get_system_menu_name(SystemMenus p_menu_id) const;

	virtual String get_system_menu_text(SystemMenus p_menu_id) const;
	virtual void set_system_menu_text(SystemMenus p_menu_id, const String& p_name);

	virtual RID create_menu();
	virtual bool has_menu(const RID& p_rid) const;
	virtual void free_menu(const RID& p_rid);

	virtual Size2 get_size(const RID& p_rid) const;
	virtual void popup(const RID& p_rid, const Vector2i& p_position);

	virtual void set_interface_direction(const RID& p_rid, bool p_is_rtl);

	virtual void set_minimum_width(const RID& p_rid, float p_width);
	virtual float get_minimum_width(const RID& p_rid) const;

	virtual bool is_opened(const RID& p_rid) const;

	virtual int add_separator(const RID& p_rid, int p_index = -1);

	virtual int find_item_index_with_text(const RID& p_rid, const String& p_text) const;
	virtual int find_item_index_with_submenu(const RID& p_rid, const RID& p_submenu_rid) const;

	virtual bool is_item_checked(const RID& p_rid, int p_idx) const;
	virtual bool is_item_indeterminate(const RID& p_rid, int p_idx) const;
	virtual bool is_item_checkable(const RID& p_rid, int p_idx) const;
	virtual bool is_item_radio_checkable(const RID& p_rid, int p_idx) const;
	virtual String get_item_text(const RID& p_rid, int p_idx) const;
	virtual RID get_item_submenu(const RID& p_rid, int p_idx) const;
	virtual Key get_item_accelerator(const RID& p_rid, int p_idx) const;
	virtual bool is_item_disabled(const RID& p_rid, int p_idx) const;
	virtual bool is_item_hidden(const RID& p_rid, int p_idx) const;
	virtual String get_item_tooltip(const RID& p_rid, int p_idx) const;
	virtual int get_item_state(const RID& p_rid, int p_idx) const;
	virtual int get_item_max_states(const RID& p_rid, int p_idx) const;
	virtual Ref<Texture2D> get_item_icon(const RID& p_rid, int p_idx) const;
	virtual int get_item_indentation_level(const RID& p_rid, int p_idx) const;

	virtual void set_item_checked(const RID& p_rid, int p_idx, bool p_checked);
	virtual void set_item_indeterminate(const RID& p_rid, int p_idx, bool p_indeterminate);
	virtual void set_item_checkable(const RID& p_rid, int p_idx, bool p_checkable);
	virtual void set_item_radio_checkable(const RID& p_rid, int p_idx, bool p_checkable);
	virtual void set_item_text(const RID& p_rid, int p_idx, const String& p_text);
	virtual void set_item_submenu(const RID& p_rid, int p_idx, const RID& p_submenu_rid);
	virtual void set_item_accelerator(const RID& p_rid, int p_idx, Key p_keycode);
	virtual void set_item_disabled(const RID& p_rid, int p_idx, bool p_disabled);
	virtual void set_item_hidden(const RID& p_rid, int p_idx, bool p_hidden);
	virtual void set_item_tooltip(const RID& p_rid, int p_idx, const String& p_tooltip);
	virtual void set_item_state(const RID& p_rid, int p_idx, int p_state);
	virtual void set_item_max_states(const RID& p_rid, int p_idx, int p_max_states);
	virtual void set_item_icon(const RID& p_rid, int p_idx, const Ref<Texture2D>& p_icon);
	virtual void set_item_indentation_level(const RID& p_rid, int p_idx, int p_level);
	virtual int set_item_index(const RID& p_rid, int p_idx, int p_target_idx);

	virtual int get_item_count(const RID& p_rid) const;
	virtual bool is_system_menu(const RID& p_rid) const;

	virtual void remove_item(const RID& p_rid, int p_idx);
	virtual void clear(const RID& p_rid);

	NativeMenuDriver();
	virtual ~NativeMenuDriver();
};

namespace NativeMenu
{
	void _bind_driver(NativeMenuDriver* p_driver);
	void _unbind_driver(NativeMenuDriver* p_driver);

	using Feature = NativeMenuEnums::Feature;
	using SystemMenus = NativeMenuEnums::SystemMenus;

	inline constexpr Feature FEATURE_GLOBAL_MENU = NativeMenuEnums::FEATURE_GLOBAL_MENU;
	inline constexpr Feature FEATURE_POPUP_MENU = NativeMenuEnums::FEATURE_POPUP_MENU;
	inline constexpr Feature FEATURE_OPEN_CLOSE_CALLBACK =
		NativeMenuEnums::FEATURE_OPEN_CLOSE_CALLBACK;
	inline constexpr Feature FEATURE_HOVER_CALLBACK = NativeMenuEnums::FEATURE_HOVER_CALLBACK;
	inline constexpr Feature FEATURE_KEY_CALLBACK = NativeMenuEnums::FEATURE_KEY_CALLBACK;

	inline constexpr SystemMenus INVALID_MENU_ID = NativeMenuEnums::INVALID_MENU_ID;
	inline constexpr SystemMenus MAIN_MENU_ID = NativeMenuEnums::MAIN_MENU_ID;
	inline constexpr SystemMenus APPLICATION_MENU_ID = NativeMenuEnums::APPLICATION_MENU_ID;
	inline constexpr SystemMenus WINDOW_MENU_ID = NativeMenuEnums::WINDOW_MENU_ID;
	inline constexpr SystemMenus HELP_MENU_ID = NativeMenuEnums::HELP_MENU_ID;
	inline constexpr SystemMenus DOCK_MENU_ID = NativeMenuEnums::DOCK_MENU_ID;

	inline NativeMenuDriver* driver = nullptr;

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return driver != nullptr; }
	_FORCE_INLINE_ NativeMenuDriver* get_driver() { return driver; }
	template <typename T> _FORCE_INLINE_ T* driver_as()
	{
		return dynamic_cast<T*>(driver);
	}

	bool has_feature(Feature p_feature);

	bool has_system_menu(SystemMenus p_menu_id);
	RID get_system_menu(SystemMenus p_menu_id);
	String get_system_menu_name(SystemMenus p_menu_id);

	String get_system_menu_text(SystemMenus p_menu_id);
	void set_system_menu_text(SystemMenus p_menu_id, const String& p_name);

	RID create_menu();
	bool has_menu(const RID& p_rid);
	void free_menu(const RID& p_rid);

	Size2 get_size(const RID& p_rid);
	void popup(const RID& p_rid, const Vector2i& p_position);

	void set_interface_direction(const RID& p_rid, bool p_is_rtl);

	void set_minimum_width(const RID& p_rid, float p_width);
	float get_minimum_width(const RID& p_rid);

	bool is_opened(const RID& p_rid);

	int add_separator(const RID& p_rid, int p_index = -1);

	int find_item_index_with_text(const RID& p_rid, const String& p_text);
	int find_item_index_with_submenu(const RID& p_rid, const RID& p_submenu_rid);

	bool is_item_checked(const RID& p_rid, int p_idx);
	bool is_item_indeterminate(const RID& p_rid, int p_idx);
	bool is_item_checkable(const RID& p_rid, int p_idx);
	bool is_item_radio_checkable(const RID& p_rid, int p_idx);
	String get_item_text(const RID& p_rid, int p_idx);
	RID get_item_submenu(const RID& p_rid, int p_idx);
	Key get_item_accelerator(const RID& p_rid, int p_idx);
	bool is_item_disabled(const RID& p_rid, int p_idx);
	bool is_item_hidden(const RID& p_rid, int p_idx);
	String get_item_tooltip(const RID& p_rid, int p_idx);
	int get_item_state(const RID& p_rid, int p_idx);
	int get_item_max_states(const RID& p_rid, int p_idx);
	Ref<Texture2D> get_item_icon(const RID& p_rid, int p_idx);
	int get_item_indentation_level(const RID& p_rid, int p_idx);

	void set_item_checked(const RID& p_rid, int p_idx, bool p_checked);
	void set_item_indeterminate(const RID& p_rid, int p_idx, bool p_indeterminate);
	void set_item_checkable(const RID& p_rid, int p_idx, bool p_checkable);
	void set_item_radio_checkable(const RID& p_rid, int p_idx, bool p_checkable);
	void set_item_text(const RID& p_rid, int p_idx, const String& p_text);
	void set_item_submenu(const RID& p_rid, int p_idx, const RID& p_submenu_rid);
	void set_item_accelerator(const RID& p_rid, int p_idx, Key p_keycode);
	void set_item_disabled(const RID& p_rid, int p_idx, bool p_disabled);
	void set_item_hidden(const RID& p_rid, int p_idx, bool p_hidden);
	void set_item_tooltip(const RID& p_rid, int p_idx, const String& p_tooltip);
	void set_item_state(const RID& p_rid, int p_idx, int p_state);
	void set_item_max_states(const RID& p_rid, int p_idx, int p_max_states);
	void set_item_icon(const RID& p_rid, int p_idx, const Ref<Texture2D>& p_icon);
	void set_item_indentation_level(const RID& p_rid, int p_idx, int p_level);
	int set_item_index(const RID& p_rid, int p_idx, int p_target_idx);

	int get_item_count(const RID& p_rid);
	bool is_system_menu(const RID& p_rid);

	void remove_item(const RID& p_rid, int p_idx);
	void clear(const RID& p_rid);
} // namespace NativeMenu

namespace AccessibilityServerEnums {

enum AccessibilityMode {
	ACCESSIBILITY_AUTO,
	ACCESSIBILITY_ALWAYS,
	ACCESSIBILITY_DISABLED,
};

enum AccessibilityRole {
	ROLE_UNKNOWN,
	ROLE_DEFAULT_BUTTON,
	ROLE_AUDIO,
	ROLE_VIDEO,
	ROLE_STATIC_TEXT,
	ROLE_CONTAINER,
	ROLE_PANEL,
	ROLE_BUTTON,
	ROLE_LINK,
	ROLE_CHECK_BOX,
	ROLE_RADIO_BUTTON,
	ROLE_CHECK_BUTTON,
	ROLE_SCROLL_BAR,
	ROLE_SCROLL_VIEW,
	ROLE_SPLITTER,
	ROLE_SLIDER,
	ROLE_SPIN_BUTTON,
	ROLE_PROGRESS_INDICATOR,
	ROLE_TEXT_FIELD,
	ROLE_MULTILINE_TEXT_FIELD,
	ROLE_COLOR_PICKER,
	ROLE_TABLE,
	ROLE_CELL,
	ROLE_ROW,
	ROLE_ROW_GROUP,
	ROLE_ROW_HEADER,
	ROLE_COLUMN_HEADER,
	ROLE_TREE,
	ROLE_TREE_ITEM,
	ROLE_LIST,
	ROLE_LIST_ITEM,
	ROLE_LIST_BOX,
	ROLE_LIST_BOX_OPTION,
	ROLE_TAB_BAR,
	ROLE_TAB,
	ROLE_TAB_PANEL,
	ROLE_MENU_BAR,
	ROLE_MENU,
	ROLE_MENU_ITEM,
	ROLE_MENU_ITEM_CHECK_BOX,
	ROLE_MENU_ITEM_RADIO,
	ROLE_IMAGE,
	ROLE_WINDOW,
	ROLE_TITLE_BAR,
	ROLE_DIALOG,
	ROLE_TOOLTIP,
	ROLE_REGION,
	ROLE_TEXT_RUN,
};

enum AccessibilityPopupType {
	POPUP_MENU,
	POPUP_LIST,
	POPUP_TREE,
	POPUP_DIALOG,
};

enum AccessibilityFlags {
	FLAG_HIDDEN,
	FLAG_MULTISELECTABLE,
	FLAG_REQUIRED,
	FLAG_VISITED,
	FLAG_BUSY,
	FLAG_MODAL,
	FLAG_TOUCH_PASSTHROUGH,
	FLAG_READONLY,
	FLAG_DISABLED,
	FLAG_CLIPS_CHILDREN,
};

enum AccessibilityAction {
	ACTION_CLICK,
	ACTION_FOCUS,
	ACTION_BLUR,
	ACTION_COLLAPSE,
	ACTION_EXPAND,
	ACTION_DECREMENT,
	ACTION_INCREMENT,
	ACTION_HIDE_TOOLTIP,
	ACTION_SHOW_TOOLTIP,
	ACTION_SET_TEXT_SELECTION,
	ACTION_REPLACE_SELECTED_TEXT,
	ACTION_SCROLL_BACKWARD,
	ACTION_SCROLL_DOWN,
	ACTION_SCROLL_FORWARD,
	ACTION_SCROLL_LEFT,
	ACTION_SCROLL_RIGHT,
	ACTION_SCROLL_UP,
	ACTION_SCROLL_INTO_VIEW,
	ACTION_SCROLL_TO_POINT,
	ACTION_SET_SCROLL_OFFSET,
	ACTION_SET_VALUE,
	ACTION_SHOW_CONTEXT_MENU,
	ACTION_CUSTOM,
};

enum AccessibilityLiveMode {
	LIVE_OFF,
	LIVE_POLITE,
	LIVE_ASSERTIVE,
};

enum AccessibilityScrollUnit {
	SCROLL_UNIT_ITEM,
	SCROLL_UNIT_PAGE,
};

enum AccessibilityScrollHint {
	SCROLL_HINT_TOP_LEFT,
	SCROLL_HINT_BOTTOM_RIGHT,
	SCROLL_HINT_TOP_EDGE,
	SCROLL_HINT_BOTTOM_EDGE,
	SCROLL_HINT_LEFT_EDGE,
	SCROLL_HINT_RIGHT_EDGE,
};

}; // namespace AccessibilityServerEnums

/**
 * Accessibility server state and API.
 */
namespace AccessibilityServer
{
	struct AccessibilityKitState;

	typedef AccessibilityKitState* (*CreateFunction)(Error& r_error);
	typedef void (*DestroyFunction)(AccessibilityKitState* p_state);

	inline bool active = false;
	inline AccessibilityKitState* kit_state = nullptr;
	inline DestroyFunction destroy_func = nullptr;
	inline AccessibilityServerEnums::AccessibilityMode accessibility_mode =
		AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_AUTO;

	enum
	{
		MAX_SERVERS = 64
	};

	inline AccessibilityKitState* create_dummy(Error& r_error)
	{
		r_error = OK;
		return nullptr;
	}

	inline Pair<const char*, CreateFunction> server_create_functions[MAX_SERVERS] = {
		{"dummy", &create_dummy}
	};
	inline int server_create_count = 1;

	void register_create_function(
		const char* p_name, CreateFunction p_function, DestroyFunction p_destroy = nullptr);
	int get_create_function_count();
	const char* get_create_function_name(int p_index);
	bool create(int p_index, Error& r_error);
	void finalize();

	_FORCE_INLINE_ bool is_initialized() { return active; }
	_FORCE_INLINE_ AccessibilityKitState* get_kit_state() { return kit_state; }

	_FORCE_INLINE_ AccessibilityServerEnums::AccessibilityMode get_mode()
	{
		return accessibility_mode;
	}

	inline void set_mode(AccessibilityServerEnums::AccessibilityMode p_mode)
	{
		accessibility_mode = p_mode;
	}

	bool is_supported();

	bool window_create(DisplayServerEnums::WindowID p_window_id, void* p_handle);
	void window_destroy(DisplayServerEnums::WindowID p_window_id);

	RID create_element(
		DisplayServerEnums::WindowID p_window_id, AccessibilityServerEnums::AccessibilityRole p_role);
	RID create_sub_element(const RID& p_parent_rid,
		AccessibilityServerEnums::AccessibilityRole p_role, int p_insert_pos = -1);
	RID create_sub_text_edit_elements(const RID& p_parent_rid, const RID& p_shaped_text,
		float p_min_height, int p_insert_pos = -1, bool p_is_last_line = false);
	bool has_element(const RID& p_id);
	void free_element(const RID& p_id);

	RID get_window_root(DisplayServerEnums::WindowID p_window_id);
	void update_set_focus(const RID& p_id);

	void set_window_rect(
		DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out, const Rect2& p_rect_in);
	void set_window_focused(DisplayServerEnums::WindowID p_window_id, bool p_focused);
	void window_activation_completed(DisplayServerEnums::WindowID p_window_id);
	void window_deactivation_completed(DisplayServerEnums::WindowID p_window_id);

	void update_set_role(
		const RID& p_id, AccessibilityServerEnums::AccessibilityRole p_role);
	void update_set_name(const RID& p_id, const String& p_name);
	void update_set_braille_label(const RID& p_id, const String& p_name);
	void update_set_braille_role_description(const RID& p_id, const String& p_description);
	void update_set_extra_info(const RID& p_id, const String& p_name_extra_info);
	void update_set_description(const RID& p_id, const String& p_description);
	void update_set_value(const RID& p_id, const String& p_value);
	void update_set_tooltip(const RID& p_id, const String& p_tooltip);
	void update_set_bounds(const RID& p_id, const Rect2& p_rect);
	void update_set_transform(const RID& p_id, const Transform2D& p_transform);
	void update_add_child(const RID& p_id, const RID& p_child_id);
	void update_add_related_controls(const RID& p_id, const RID& p_related_id);
	void update_add_related_details(const RID& p_id, const RID& p_related_id);
	void update_add_related_described_by(const RID& p_id, const RID& p_related_id);
	void update_add_related_flow_to(const RID& p_id, const RID& p_related_id);
	void update_add_related_labeled_by(const RID& p_id, const RID& p_related_id);
	void update_add_related_radio_group(const RID& p_id, const RID& p_related_id);
	void update_set_active_descendant(const RID& p_id, const RID& p_other_id);
	void update_set_next_on_line(const RID& p_id, const RID& p_other_id);
	void update_set_previous_on_line(const RID& p_id, const RID& p_other_id);
	void update_set_member_of(const RID& p_id, const RID& p_group_id);
	void update_set_in_page_link_target(const RID& p_id, const RID& p_other_id);
	void update_set_error_message(const RID& p_id, const RID& p_other_id);
	void update_set_live(
		const RID& p_id, AccessibilityServerEnums::AccessibilityLiveMode p_live);
	void update_add_custom_action(
		const RID& p_id, int p_action_id, const String& p_action_description);
	void update_set_table_row_count(const RID& p_id, int p_count);
	void update_set_table_column_count(const RID& p_id, int p_count);
	void update_set_table_row_index(const RID& p_id, int p_index);
	void update_set_table_column_index(const RID& p_id, int p_index);
	void update_set_table_cell_position(const RID& p_id, int p_row_index, int p_column_index);
	void update_set_table_cell_span(const RID& p_id, int p_row_span, int p_column_span);
	void update_set_list_item_count(const RID& p_id, int p_size);
	void update_set_list_item_index(const RID& p_id, int p_index);
	void update_set_list_item_level(const RID& p_id, int p_level);
	void update_set_list_item_selected(const RID& p_id, bool p_selected);
	void update_set_list_item_expanded(const RID& p_id, bool p_expanded);
	void update_set_popup_type(
		const RID& p_id, AccessibilityServerEnums::AccessibilityPopupType p_popup);
	void update_set_checked(const RID& p_id, bool p_checekd);
	void update_set_num_value(const RID& p_id, double p_position);
	void update_set_num_range(const RID& p_id, double p_min, double p_max);
	void update_set_num_step(const RID& p_id, double p_step);
	void update_set_num_jump(const RID& p_id, double p_jump);
	void update_set_scroll_x(const RID& p_id, double p_position);
	void update_set_scroll_x_range(const RID& p_id, double p_min, double p_max);
	void update_set_scroll_y(const RID& p_id, double p_position);
	void update_set_scroll_y_range(const RID& p_id, double p_min, double p_max);
	void update_set_text_decorations(const RID& p_id, bool p_underline, bool p_strikethrough,
		bool p_overline, const Color& p_color);
	void update_set_text_align(const RID& p_id, HorizontalAlignment p_align);
	void update_set_text_selection(const RID& p_id, const RID& p_text_start_id,
		int p_start_char, const RID& p_text_end_id, int p_end_char);
	void update_set_flag(
		const RID& p_id, AccessibilityServerEnums::AccessibilityFlags p_flag, bool p_value);
	void update_set_classname(const RID& p_id, const String& p_classname);
	void update_set_placeholder(const RID& p_id, const String& p_placeholder);
	void update_set_language(const RID& p_id, const String& p_language);
	void update_set_text_orientation(const RID& p_id, bool p_vertical);
	void update_set_list_orientation(const RID& p_id, bool p_vertical);
	void update_set_shortcut(const RID& p_id, const String& p_shortcut);
	void update_set_url(const RID& p_id, const String& p_url);
	void update_set_role_description(const RID& p_id, const String& p_description);
	void update_set_state_description(const RID& p_id, const String& p_description);
	void update_set_color_value(const RID& p_id, const Color& p_color);
	void update_set_background_color(const RID& p_id, const Color& p_color);
	void update_set_foreground_color(const RID& p_id, const Color& p_color);
} // namespace AccessibilityServer



template <typename T> class TypedArray;

struct Glyph;

#define OT_TAG(m_c1, m_c2, m_c3, m_c4)                                                             \
	((int32_t)((((uint32_t)(m_c1)&0xff) << 24) | (((uint32_t)(m_c2)&0xff) << 16) |                 \
			   (((uint32_t)(m_c3)&0xff) << 8) | ((uint32_t)(m_c4)&0xff)))

/**
 * Tagged text server supporting dummy and ICU/HarfBuzz/FreeType shaping backends.
 */
struct TextServer
{
	enum Kind
	{
		KIND_DUMMY = 0,
		KIND_ADVANCED = 1,
	};

	struct AdvancedState;

	Kind kind = KIND_DUMMY;
	AdvancedState* adv = nullptr;

	enum FontAntialiasing
	{
		FONT_ANTIALIASING_NONE,
		FONT_ANTIALIASING_GRAY,
		FONT_ANTIALIASING_LCD,
	};

	enum FontLCDSubpixelLayout
	{
		FONT_LCD_SUBPIXEL_LAYOUT_NONE,
		FONT_LCD_SUBPIXEL_LAYOUT_HRGB,
		FONT_LCD_SUBPIXEL_LAYOUT_HBGR,
		FONT_LCD_SUBPIXEL_LAYOUT_VRGB,
		FONT_LCD_SUBPIXEL_LAYOUT_VBGR,
		FONT_LCD_SUBPIXEL_LAYOUT_MAX,
	};

	enum Direction
	{
		DIRECTION_AUTO,
		DIRECTION_LTR,
		DIRECTION_RTL,
		DIRECTION_INHERITED,
	};
	using CaretInfo = Pair<Pair<Rect2, Rect2>, Pair<Direction, Direction>>;

	enum Orientation
	{
		ORIENTATION_HORIZONTAL,
		ORIENTATION_VERTICAL
	};

	enum JustificationFlag
	{
		JUSTIFICATION_NONE = 0,
		JUSTIFICATION_KASHIDA = 1 << 0,
		JUSTIFICATION_WORD_BOUND = 1 << 1,
		JUSTIFICATION_TRIM_EDGE_SPACES = 1 << 2,
		JUSTIFICATION_AFTER_LAST_TAB = 1 << 3,
		JUSTIFICATION_CONSTRAIN_ELLIPSIS = 1 << 4,
		JUSTIFICATION_SKIP_LAST_LINE = 1 << 5,
		JUSTIFICATION_SKIP_LAST_LINE_WITH_VISIBLE_CHARS = 1 << 6,
		JUSTIFICATION_DO_NOT_SKIP_SINGLE_LINE = 1 << 7,
	};

	enum VisibleCharactersBehavior
	{
		VC_CHARS_BEFORE_SHAPING,
		VC_CHARS_AFTER_SHAPING,
		VC_GLYPHS_AUTO,
		VC_GLYPHS_LTR,
		VC_GLYPHS_RTL,
	};

	enum AutowrapMode
	{
		AUTOWRAP_OFF,
		AUTOWRAP_ARBITRARY,
		AUTOWRAP_WORD,
		AUTOWRAP_WORD_SMART
	};

	enum LineBreakFlag
	{
		BREAK_NONE = 0,
		BREAK_MANDATORY = 1 << 0,
		BREAK_WORD_BOUND = 1 << 1,
		BREAK_GRAPHEME_BOUND = 1 << 2,
		BREAK_ADAPTIVE = 1 << 3,
#ifndef DISABLE_DEPRECATED
		BREAK_TRIM_EDGE_SPACES = 1 << 4,
#else
	// RESERVED = 1 << 4,
#endif
		BREAK_TRIM_INDENT = 1 << 5,
		BREAK_TRIM_START_EDGE_SPACES = 1 << 6,
		BREAK_TRIM_END_EDGE_SPACES = 1 << 7,

		BREAK_TRIM_MASK =
			BREAK_TRIM_INDENT | BREAK_TRIM_START_EDGE_SPACES | BREAK_TRIM_END_EDGE_SPACES,
	};

	enum OverrunBehavior
	{
		OVERRUN_NO_TRIMMING,
		OVERRUN_TRIM_CHAR,
		OVERRUN_TRIM_WORD,
		OVERRUN_TRIM_ELLIPSIS,
		OVERRUN_TRIM_WORD_ELLIPSIS,
		OVERRUN_TRIM_ELLIPSIS_FORCE,
		OVERRUN_TRIM_WORD_ELLIPSIS_FORCE,
	};

	enum TextOverrunFlag
	{
		OVERRUN_NO_TRIM = 0,
		OVERRUN_TRIM = 1 << 0,
		OVERRUN_TRIM_WORD_ONLY = 1 << 1,
		OVERRUN_ADD_ELLIPSIS = 1 << 2,
		OVERRUN_ENFORCE_ELLIPSIS = 1 << 3,
		OVERRUN_JUSTIFICATION_AWARE = 1 << 4,
		OVERRUN_SHORT_STRING_ELLIPSIS = 1 << 5,
	};

	enum GraphemeFlag
	{
		GRAPHEME_IS_VALID = 1 << 0,		 // Grapheme is valid.
		GRAPHEME_IS_RTL = 1 << 1,		 // Grapheme is right-to-left.
		GRAPHEME_IS_VIRTUAL = 1 << 2,	 // Grapheme is not part of source string (added by
										 // fit_to_width function, do not affect caret movement).
		GRAPHEME_IS_SPACE = 1 << 3,		 // Is whitespace (for justification and word breaks).
		GRAPHEME_IS_BREAK_HARD = 1 << 4, // Is line break (mandatory break, e.g. "\n").
		GRAPHEME_IS_BREAK_SOFT = 1 << 5, // Is line break (optional break, e.g. space).
		GRAPHEME_IS_TAB = 1 << 6,		 // Is tab or vertical tab.
		GRAPHEME_IS_ELONGATION = 1 << 7, // Elongation (e.g. kashida), grapheme can be duplicated or
										 // truncated to fit line to width.
		GRAPHEME_IS_PUNCTUATION = 1 << 8, // Punctuation, except underscore (can be used as word
										  // break, but not line break or justifiction).
		GRAPHEME_IS_UNDERSCORE = 1 << 9,  // Underscore (can be used as word break).
		GRAPHEME_IS_CONNECTED = 1 << 10,  // Connected to previous grapheme.
		GRAPHEME_IS_SAFE_TO_INSERT_TATWEEL =
			1 << 11, // It is safe to insert a U+0640 before this grapheme for elongation.
		GRAPHEME_IS_EMBEDDED_OBJECT =
			1 << 12, // Grapheme is an object replacement character for the embedded object.
		GRAPHEME_IS_SOFT_HYPHEN = 1 << 13, // Grapheme is a soft hyphen.
	};

	enum Hinting
	{
		HINTING_NONE,
		HINTING_LIGHT,
		HINTING_NORMAL
	};

	enum SubpixelPositioning
	{
		SUBPIXEL_POSITIONING_DISABLED = 0,
		SUBPIXEL_POSITIONING_AUTO = 1,
		SUBPIXEL_POSITIONING_ONE_HALF = 2,
		SUBPIXEL_POSITIONING_ONE_QUARTER = 3,

		SUBPIXEL_POSITIONING_ONE_HALF_MAX_SIZE = 20,
		SUBPIXEL_POSITIONING_ONE_QUARTER_MAX_SIZE = 16,
	};

	enum Feature
	{
		FEATURE_SIMPLE_LAYOUT = 1 << 0,
		FEATURE_BIDI_LAYOUT = 1 << 1,
		FEATURE_VERTICAL_LAYOUT = 1 << 2,
		FEATURE_SHAPING = 1 << 3,
		FEATURE_KASHIDA_JUSTIFICATION = 1 << 4,
		FEATURE_BREAK_ITERATORS = 1 << 5,
		FEATURE_FONT_BITMAP = 1 << 6,
		FEATURE_FONT_DYNAMIC = 1 << 7,
		FEATURE_FONT_MSDF = 1 << 8,
		FEATURE_FONT_SYSTEM = 1 << 9,
		FEATURE_FONT_VARIABLE = 1 << 10,
		FEATURE_CONTEXT_SENSITIVE_CASE_CONVERSION = 1 << 11,
		FEATURE_USE_SUPPORT_DATA = 1 << 12,
		FEATURE_UNICODE_IDENTIFIERS = 1 << 13,
		FEATURE_UNICODE_SECURITY = 1 << 14,
	};

	enum ContourPointTag
	{
		CONTOUR_CURVE_TAG_ON = 0x01,
		CONTOUR_CURVE_TAG_OFF_CONIC = 0x00,
		CONTOUR_CURVE_TAG_OFF_CUBIC = 0x02
	};

	enum SpacingType
	{
		SPACING_GLYPH,
		SPACING_SPACE,
		SPACING_TOP,
		SPACING_BOTTOM,
		SPACING_MAX,
	};

	enum FontStyle
	{
		FONT_BOLD = 1 << 0,
		FONT_ITALIC = 1 << 1,
		FONT_FIXED_WIDTH = 1 << 2,
	};

	enum StructuredTextParser
	{
		STRUCTURED_TEXT_DEFAULT,
		STRUCTURED_TEXT_URI,
		STRUCTURED_TEXT_FILE,
		STRUCTURED_TEXT_EMAIL,
		STRUCTURED_TEXT_LIST,
		STRUCTURED_TEXT_GDSCRIPT,
		STRUCTURED_TEXT_CUSTOM
	};

	enum FixedSizeScaleMode
	{
		FIXED_SIZE_SCALE_DISABLE,
		FIXED_SIZE_SCALE_INTEGER_ONLY,
		FIXED_SIZE_SCALE_ENABLED,
	};

	void _draw_hex_code_box_number(const RID& p_canvas, int64_t p_size, const Vector2& p_pos,
		uint8_t p_index, const Color& p_color) const;

	static double vp_oversampling;
	HashMap<char32_t, char32_t> diacritics_map;
	void _diacritics_map_add(const String& p_from, char32_t p_to);
	void _init_diacritics_map();

#ifndef DISABLE_DEPRECATED
	void _font_draw_glyph_bind_compat_104872(const RID& p_font, const RID& p_canvas, int64_t p_size,
		const Vector2& p_pos, int64_t p_index, const Color& p_color = Color(1, 1, 1)) const;
	void _font_draw_glyph_outline_bind_compat_104872(const RID& p_font, const RID& p_canvas,
		int64_t p_size, int64_t p_outline_size, const Vector2& p_pos, int64_t p_index,
		const Color& p_color = Color(1, 1, 1)) const;
	void _shaped_text_draw_bind_compat_104872(const RID& p_shaped, const RID& p_canvas,
		const Vector2& p_pos, double p_clip_l = -1.0, double p_clip_r = -1.0,
		const Color& p_color = Color(1, 1, 1)) const;
	void _shaped_text_draw_outline_bind_compat_104872(const RID& p_shaped, const RID& p_canvas,
		const Vector2& p_pos, double p_clip_l = -1.0, double p_clip_r = -1.0,
		int64_t p_outline_size = 1, const Color& p_color = Color(1, 1, 1)) const;
	PackedInt32Array _shaped_text_get_word_breaks_bind_compat_90732(const RID& p_shaped,
		uint32_t p_grapheme_flags = GRAPHEME_IS_SPACE | GRAPHEME_IS_PUNCTUATION) const;
	static void _bind_compatibility_methods();
#endif

	static uint32_t get_overrun_flags_from_behavior(OverrunBehavior p_behavior);

	bool has_feature(Feature p_feature) const;
	String get_name() const;
	String get_short_name() const;
	int64_t get_features() const;
	void free_rid(const RID& p_rid);
	bool has(const RID& p_rid);
	bool load_support_data(const String& p_filename);
	String get_support_data_filename() const;
	String get_support_data_info() const;
	bool save_support_data(const String& p_filename) const;
	PackedByteArray get_support_data() const;
	bool is_locale_using_support_data(const String& p_locale) const;
	bool is_locale_right_to_left(const String& p_locale) const;
	int64_t name_to_tag(const String& p_name) const;
	String tag_to_name(int64_t p_tag) const;

	/* Font interface */

	RID create_font();
	RID create_font_linked_variation(const RID& p_font_rid);
	void font_set_data(const RID& p_font_rid, const PackedByteArray& p_data);
	void font_set_data_ptr(const RID& p_font_rid, const uint8_t* p_data_ptr, int64_t p_data_size);
	void font_set_face_index(const RID& p_font_rid, int64_t p_index);
	int64_t font_get_face_index(const RID& p_font_rid) const;
	int64_t font_get_face_count(const RID& p_font_rid) const;
	void font_set_style(const RID& p_font_rid, uint32_t p_style);
	uint32_t font_get_style(const RID& p_font_rid) const;
	void font_set_name(const RID& p_font_rid, const String& p_name);
	String font_get_name(const RID& p_font_rid) const;
	void font_set_style_name(const RID& p_font_rid, const String& p_name);
	String font_get_style_name(const RID& p_font_rid) const;
	void font_set_weight(const RID& p_font_rid, int64_t p_weight);
	int64_t font_get_weight(const RID& p_font_rid) const;
	void font_set_stretch(const RID& p_font_rid, int64_t p_stretch);
	int64_t font_get_stretch(const RID& p_font_rid) const;
	void font_set_antialiasing(const RID& p_font_rid, FontAntialiasing p_antialiasing);
	FontAntialiasing font_get_antialiasing(const RID& p_font_rid) const;
	void font_set_disable_embedded_bitmaps(const RID& p_font_rid, bool p_disable_embedded_bitmaps);
	bool font_get_disable_embedded_bitmaps(const RID& p_font_rid) const;
	void font_set_generate_mipmaps(const RID& p_font_rid, bool p_generate_mipmaps);
	bool font_get_generate_mipmaps(const RID& p_font_rid) const;
	void font_set_multichannel_signed_distance_field(const RID& p_font_rid, bool p_msdf);
	bool font_is_multichannel_signed_distance_field(const RID& p_font_rid) const;
	void font_set_msdf_pixel_range(const RID& p_font_rid, int64_t p_msdf_pixel_range);
	int64_t font_get_msdf_pixel_range(const RID& p_font_rid) const;
	void font_set_msdf_size(const RID& p_font_rid, int64_t p_msdf_size);
	int64_t font_get_msdf_size(const RID& p_font_rid) const;
	void font_set_fixed_size(const RID& p_font_rid, int64_t p_fixed_size);
	int64_t font_get_fixed_size(const RID& p_font_rid) const;
	void font_set_fixed_size_scale_mode(
		const RID& p_font_rid, FixedSizeScaleMode p_fixed_size_scale);
	FixedSizeScaleMode font_get_fixed_size_scale_mode(const RID& p_font_rid) const;
	void font_set_allow_system_fallback(const RID& p_font_rid, bool p_allow_system_fallback);
	bool font_is_allow_system_fallback(const RID& p_font_rid) const;
	void font_clear_system_fallback_cache();
	void font_set_force_autohinter(const RID& p_font_rid, bool p_force_autohinter);
	bool font_is_force_autohinter(const RID& p_font_rid) const;
	void font_set_modulate_color_glyphs(const RID& p_font_rid, bool p_modulate);
	bool font_is_modulate_color_glyphs(const RID& p_font_rid) const;
	int64_t font_get_palette_count(const RID& p_font_rid) const { return 0; }
	String font_get_palette_name(const RID& p_font_rid, int64_t p_index) const { return String(); }
	Vector<Color> font_get_palette_colors(const RID& p_font_rid, int64_t p_index) const { return Vector<Color>(); }
	void font_set_palette_custom_colors(const RID& p_font_rid, const Vector<Color>& p_colors) {}
	Vector<Color> font_get_palette_custom_colors(const RID& p_font_rid) const { return Vector<Color>(); }
	int64_t font_get_used_palette(const RID& p_font_rid) const { return 0; }
	void font_set_used_palette(const RID& p_font_rid, int64_t p_index) {}
	void font_set_hinting(const RID& p_font_rid, Hinting p_hinting);
	Hinting font_get_hinting(const RID& p_font_rid) const;
	void font_set_subpixel_positioning(const RID& p_font_rid, SubpixelPositioning p_subpixel);
	SubpixelPositioning font_get_subpixel_positioning(const RID& p_font_rid) const;
	void font_set_keep_rounding_remainders(const RID& p_font_rid, bool p_keep_rounding_remainders);
	bool font_get_keep_rounding_remainders(const RID& p_font_rid) const;
	void font_set_embolden(const RID& p_font_rid, double p_strength);
	double font_get_embolden(const RID& p_font_rid) const;
	void font_set_spacing(const RID& p_font_rid, SpacingType p_spacing, int64_t p_value);
	int64_t font_get_spacing(const RID& p_font_rid, SpacingType p_spacing) const;
	void font_set_baseline_offset(const RID& p_font_rid, double p_baseline_offset);
	double font_get_baseline_offset(const RID& p_font_rid) const;
	void font_set_transform(const RID& p_font_rid, const Transform2D& p_transform);
	Transform2D font_get_transform(const RID& p_font_rid) const;
	void font_set_oversampling(const RID& p_font_rid, double p_oversampling);
	double font_get_oversampling(const RID& p_font_rid) const;
	Vector<Vector2i> font_get_size_cache_list(const RID& p_font_rid) const { return Vector<Vector2i>(); }
	void font_clear_size_cache(const RID& p_font_rid);
	void font_remove_size_cache(const RID& p_font_rid, const Vector2i& p_size);
	void font_set_ascent(const RID& p_font_rid, int64_t p_size, double p_ascent);
	double font_get_ascent(const RID& p_font_rid, int64_t p_size) const;
	void font_set_descent(const RID& p_font_rid, int64_t p_size, double p_descent);
	double font_get_descent(const RID& p_font_rid, int64_t p_size) const;
	void font_set_underline_position(
		const RID& p_font_rid, int64_t p_size, double p_underline_position);
	double font_get_underline_position(const RID& p_font_rid, int64_t p_size) const;
	void font_set_underline_thickness(
		const RID& p_font_rid, int64_t p_size, double p_underline_thickness);
	double font_get_underline_thickness(const RID& p_font_rid, int64_t p_size) const;
	void font_set_scale(const RID& p_font_rid, int64_t p_size, double p_scale);
	double font_get_scale(const RID& p_font_rid, int64_t p_size) const;
	int64_t font_get_texture_count(const RID& p_font_rid, const Vector2i& p_size) const;
	void font_clear_textures(const RID& p_font_rid, const Vector2i& p_size);
	void font_remove_texture(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_texture_index);
	void font_set_texture_image(const RID& p_font_rid, const Vector2i& p_size,
		int64_t p_texture_index, const Ref<Image>& p_image);
	Ref<Image> font_get_texture_image(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_texture_index) const;
	void font_set_texture_offsets(const RID& p_font_rid, const Vector2i& p_size,
		int64_t p_texture_index, const PackedInt32Array& p_offset) {}
	PackedInt32Array font_get_texture_offsets(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_texture_index) const { return PackedInt32Array(); }
	PackedInt32Array font_get_glyph_list(
		const RID& p_font_rid, const Vector2i& p_size) const { return PackedInt32Array(); }
	void font_clear_glyphs(const RID& p_font_rid, const Vector2i& p_size) {}
	void font_remove_glyph(const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) {}
	Vector2 font_get_glyph_advance(
		const RID& p_font_rid, int64_t p_size, int64_t p_glyph) const;
	void font_set_glyph_advance(
		const RID& p_font_rid, int64_t p_size, int64_t p_glyph, const Vector2& p_advance);
	Vector2 font_get_glyph_offset(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	void font_set_glyph_offset(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph, const Vector2& p_offset);
	Vector2 font_get_glyph_size(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	void font_set_glyph_size(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph, const Vector2& p_gl_size);
	Rect2 font_get_glyph_uv_rect(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	void font_set_glyph_uv_rect(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph, const Rect2& p_uv_rect);
	int64_t font_get_glyph_texture_idx(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	void font_set_glyph_texture_idx(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph, int64_t p_texture_idx);
	RID font_get_glyph_texture_rid(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	Size2 font_get_glyph_texture_size(
		const RID& p_font_rid, const Vector2i& p_size, int64_t p_glyph) const;
	void font_clear_kerning_map(const RID& p_font_rid, int64_t p_size);
	void font_remove_kerning(
		const RID& p_font_rid, int64_t p_size, const Vector2i& p_glyph_pair);
	void font_set_kerning(const RID& p_font_rid, int64_t p_size,
		const Vector2i& p_glyph_pair, const Vector2& p_kerning);
	Vector2 font_get_kerning(
		const RID& p_font_rid, int64_t p_size, const Vector2i& p_glyph_pair) const;
	int64_t font_get_glyph_index(
		const RID& p_font_rid, int64_t p_size, int64_t p_char, int64_t p_variation_selector) const;
	int64_t font_get_char_from_glyph_index(
		const RID& p_font_rid, int64_t p_size, int64_t p_glyph_index) const;
	bool font_has_char(const RID& p_font_rid, int64_t p_char) const;
	String font_get_supported_chars(const RID& p_font_rid) const;
	PackedInt32Array font_get_supported_glyphs(const RID& p_font_rid) const;
	void font_render_range(
		const RID& p_font, const Vector2i& p_size, int64_t p_start, int64_t p_end);
	void font_render_glyph(const RID& p_font_rid, const Vector2i& p_size, int64_t p_index);
	void font_draw_glyph(const RID& p_font, const RID& p_canvas, int64_t p_size,
		const Vector2& p_pos, int64_t p_index, const Color& p_color = Color(1, 1, 1),
		float p_oversampling = 0.0) const;
	void font_draw_glyph_outline(const RID& p_font, const RID& p_canvas, int64_t p_size,
		int64_t p_outline_size, const Vector2& p_pos, int64_t p_index,
		const Color& p_color = Color(1, 1, 1), float p_oversampling = 0.0) const;
	bool font_is_language_supported(const RID& p_font_rid, const String& p_language) const;
	void font_set_language_support_override(
		const RID& p_font_rid, const String& p_language, bool p_supported) {}
	bool font_get_language_support_override(const RID& p_font_rid, const String& p_language) { return false; }
	void font_remove_language_support_override(const RID& p_font_rid, const String& p_language) {}
	PackedStringArray font_get_language_support_overrides(const RID& p_font_rid) { return PackedStringArray(); }
	bool font_is_script_supported(const RID& p_font_rid, const String& p_script) const;
	void font_set_script_support_override(
		const RID& p_font_rid, const String& p_script, bool p_supported) {}
	bool font_get_script_support_override(const RID& p_font_rid, const String& p_script) { return false; }
	void font_remove_script_support_override(const RID& p_font_rid, const String& p_script) {}
	PackedStringArray font_get_script_support_overrides(const RID& p_font_rid) { return PackedStringArray(); }

#ifndef DISABLE_DEPRECATED
	double font_get_global_oversampling() const { return 1.0; }
	void font_set_global_oversampling(double p_oversampling) {}
#endif
	void reference_oversampling_level(double p_oversampling);
	void unreference_oversampling_level(double p_oversampling);

	Vector2 get_hex_code_box_size(int64_t p_size, int64_t p_index) const;
	void draw_hex_code_box(const RID& p_canvas, int64_t p_size, const Vector2& p_pos,
		int64_t p_index, const Color& p_color) const;

	/* Shaped text buffer interface */

	RID create_shaped_text(
		Direction p_direction = DIRECTION_AUTO, Orientation p_orientation = ORIENTATION_HORIZONTAL) { return RID(); }
	void shaped_text_clear(const RID& p_shaped) {}
	RID shaped_text_duplicate(const RID& p_shaped) { return RID(); }
	void shaped_text_set_direction(const RID& p_shaped, Direction p_direction = DIRECTION_AUTO) {}
	Direction shaped_text_get_direction(const RID& p_shaped) const { return DIRECTION_AUTO; }
	Direction shaped_text_get_inferred_direction(const RID& p_shaped) const { return DIRECTION_AUTO; }
	void shaped_text_set_custom_punctuation(const RID& p_shaped, const String& p_punct) {}
	String shaped_text_get_custom_punctuation(const RID& p_shaped) const { return String(); }
	void shaped_text_set_custom_ellipsis(const RID& p_shaped, int64_t p_char) {}
	int64_t shaped_text_get_custom_ellipsis(const RID& p_shaped) const { return 0; }
	void shaped_text_set_orientation(const RID& p_shaped, Orientation p_orientation = ORIENTATION_HORIZONTAL) {}
	Orientation shaped_text_get_orientation(const RID& p_shaped) const { return ORIENTATION_HORIZONTAL; }
	void shaped_text_set_preserve_invalid(const RID& p_shaped, bool p_enabled) {}
	bool shaped_text_get_preserve_invalid(const RID& p_shaped) const { return false; }
	void shaped_text_set_preserve_control(const RID& p_shaped, bool p_enabled) {}
	bool shaped_text_get_preserve_control(const RID& p_shaped) const { return false; }
	void shaped_text_set_spacing(const RID& p_shaped, SpacingType p_spacing, int64_t p_value) {}
	int64_t shaped_text_get_spacing(const RID& p_shaped, SpacingType p_spacing) const { return 0; }
	String shaped_get_text(const RID& p_shaped) const { return String(); }
	int64_t shaped_get_span_count(const RID& p_shaped) const { return 0; }
	String shaped_get_span_text(const RID& p_shaped, int64_t p_index) const { return String(); }
	int64_t shaped_get_run_count(const RID& p_shaped) const { return 0; }
	String shaped_get_run_text(const RID& p_shaped, int64_t p_index) const { return String(); }
	Vector2i shaped_get_run_range(const RID& p_shaped, int64_t p_index) const { return Vector2i(); }
	Vector2i shaped_get_run_glyph_range(const RID& p_shaped, int64_t p_index) const { return Vector2i(); }
	RID shaped_get_run_font_rid(const RID& p_shaped, int64_t p_index) const { return RID(); }
	int shaped_get_run_font_size(const RID& p_shaped, int64_t p_index) const { return 0; }
	String shaped_get_run_language(const RID& p_shaped, int64_t p_index) const { return String(); }
	Direction shaped_get_run_direction(const RID& p_shaped, int64_t p_index) const { return DIRECTION_AUTO; }
	RID shaped_text_substr(const RID& p_shaped, int64_t p_start, int64_t p_length) const { return RID(); }
	RID shaped_text_get_parent(const RID& p_shaped) const { return RID(); }
	double shaped_text_fit_to_width(const RID& p_shaped, double p_width,
		uint32_t p_jst_flags = JUSTIFICATION_WORD_BOUND | JUSTIFICATION_KASHIDA) { return 0.0; }
	double shaped_text_tab_align(const RID& p_shaped, const PackedFloat32Array& p_tab_stops) { return 0.0; }
	bool shaped_text_shape(const RID& p_shaped) { return false; }
	bool shaped_text_update_breaks(const RID& p_shaped) { return false; }
	bool shaped_text_update_justification_ops(const RID& p_shaped) { return false; }
	bool shaped_text_is_ready(const RID& p_shaped) const { return false; }
	bool shaped_text_has_visible_chars(const RID& p_shaped) const;
	const Glyph* shaped_text_get_glyphs(const RID& p_shaped) const { return nullptr; }
	const Glyph* shaped_text_sort_logical(const RID& p_shaped) { return nullptr; }
	int64_t shaped_text_get_glyph_count(const RID& p_shaped) const { return 0; }
	Vector2i shaped_text_get_range(const RID& p_shaped) const { return Vector2i(); }

	PackedInt32Array shaped_text_get_line_breaks_adv(const RID& p_shaped,
		const PackedFloat32Array& p_width, int64_t p_start = 0, bool p_once = true,
		uint32_t p_break_flags = BREAK_MANDATORY | BREAK_WORD_BOUND) const;
	PackedInt32Array shaped_text_get_line_breaks(const RID& p_shaped, double p_width,
		int64_t p_start = 0, uint32_t p_break_flags = BREAK_MANDATORY | BREAK_WORD_BOUND) const;
	PackedInt32Array shaped_text_get_word_breaks(const RID& p_shaped,
		uint32_t p_grapheme_flags = GRAPHEME_IS_SPACE | GRAPHEME_IS_PUNCTUATION,
		uint32_t p_skip_grapheme_flags = GRAPHEME_IS_VIRTUAL) const;
	PackedInt32Array shaped_text_get_character_breaks(const RID& p_shaped) const { return PackedInt32Array(); }
	PackedInt32Array string_get_word_breaks(
		const String& p_string, const String& p_language = "", int64_t p_chars_per_line = 0) const { return PackedInt32Array(); }
	String string_to_upper(const String& p_string, const String& p_language = "") const { return String(); }
	String string_to_lower(const String& p_string, const String& p_language = "") const { return String(); }
	String string_to_title(const String& p_string, const String& p_language = "") const { return String(); }
	int64_t shaped_text_get_trim_pos(const RID& p_shaped) const { return -1; }
	int64_t shaped_text_get_ellipsis_pos(const RID& p_shaped) const { return -1; }
	const Glyph* shaped_text_get_ellipsis_glyphs(const RID& p_shaped) const { return nullptr; }
	int64_t shaped_text_get_ellipsis_glyph_count(const RID& p_shaped) const { return -1; }
	void shaped_text_overrun_trim_to_width(const RID& p_shaped, double p_width, uint32_t p_trim_flags) {}
	Size2 shaped_text_get_size(const RID& p_shaped) const { return Size2(); }
	double shaped_text_get_ascent(const RID& p_shaped) const { return 0.0; }
	double shaped_text_get_descent(const RID& p_shaped) const { return 0.0; }
	double shaped_text_get_width(const RID& p_shaped) const { return 0.0; }
	double shaped_text_get_underline_position(const RID& p_shaped) const { return 0.0; }
	double shaped_text_get_underline_thickness(const RID& p_shaped) const { return 0.0; }
	Direction shaped_text_get_dominant_direction_in_range(
		const RID& p_shaped, int64_t p_start, int64_t p_end) const;
	CaretInfo shaped_text_get_carets(const RID& p_shaped, int64_t p_position) const;
	Vector<Vector2> shaped_text_get_selection(
		const RID& p_shaped, int64_t p_start, int64_t p_end) const;
	int64_t shaped_text_hit_test_grapheme(const RID& p_shaped, double p_coords) const;
	int64_t shaped_text_hit_test_position(const RID& p_shaped, double p_coords) const;
	Vector2 shaped_text_get_grapheme_bounds(const RID& p_shaped, int64_t p_pos) const;
	int64_t shaped_text_next_grapheme_pos(const RID& p_shaped, int64_t p_pos) const;
	int64_t shaped_text_prev_grapheme_pos(const RID& p_shaped, int64_t p_pos) const;
	int64_t shaped_text_next_character_pos(const RID& p_shaped, int64_t p_pos) const;
	int64_t shaped_text_prev_character_pos(const RID& p_shaped, int64_t p_pos) const;
	int64_t shaped_text_closest_character_pos(const RID& p_shaped, int64_t p_pos) const;

	void shaped_text_draw(const RID& p_shaped, const RID& p_canvas, const Vector2& p_pos,
		double p_clip_l = -1.0, double p_clip_r = -1.0, const Color& p_color = Color(1, 1, 1),
		float p_oversampling = 0.0) const;
	void shaped_text_draw_outline(const RID& p_shaped, const RID& p_canvas,
		const Vector2& p_pos, double p_clip_l = -1.0, double p_clip_r = -1.0,
		int64_t p_outline_size = 1, const Color& p_color = Color(1, 1, 1),
		float p_oversampling = 0.0) const;

#ifdef DEBUG_ENABLED
	void debug_print_glyph(int p_idx, const Glyph& p_glyph) const;
	void shaped_text_debug_print(const RID& p_shaped) const;
#endif

#ifndef DISABLE_DEPRECATED
	String format_number(const String& p_string, const String& p_language = "") const;
	String parse_number(const String& p_string, const String& p_language = "") const;
	String percent_sign(const String& p_language = "") const;
#endif // DISABLE_DEPRECATED

	PackedInt32Array string_get_character_breaks(
		const String& p_string, const String& p_language = "") const;
	int64_t is_confusable(const String& p_string, const PackedStringArray& p_dict) const { return -1; }
	bool spoof_check(const String& p_string) const { return false; }
	String strip_diacritics(const String& p_string) const;
	bool is_valid_identifier(const String& p_string) const;
	bool is_valid_letter(uint64_t p_unicode) const;

	static void set_current_drawn_item_oversampling(double p_vp_oversampling)
	{
		vp_oversampling = p_vp_oversampling;
	}

	static double get_current_drawn_item_oversampling() { return vp_oversampling; }

	void cleanup();

	explicit TextServer(Kind p_kind = KIND_DUMMY);
	~TextServer();
};

struct Glyph
{
	int start = -1; // Start offset in the source string.
	int end = -1;	// End offset in the source string.

	uint8_t count = 0;	// Number of glyphs in the grapheme, set in the first glyph only.
	uint8_t repeat = 1; // Draw multiple times in the row.
	uint16_t flags = 0; // Grapheme flags (valid, rtl, virtual), set in the first glyph only.

	float x_off = 0.f; // Offset from the origin of the glyph on baseline.
	float y_off = 0.f;
	float advance =
		0.f; // Advance to the next glyph along baseline(x for horizontal layout, y for vertical).

	RID font_rid;	   // Font resource.
	int font_size = 0; // Font size.
	int32_t index = 0; // Glyph index (font specific) or UTF-32 codepoint (for the invalid glyphs).

	int span_index = -1;

	bool operator==(const Glyph& p_a) const;
	bool operator!=(const Glyph& p_a) const;

	bool operator<(const Glyph& p_a) const;
	bool operator>(const Glyph& p_a) const;
};

using CaretInfo = TextServer::CaretInfo;

namespace TextServerManager
{
// Text server registry state.
struct Data
{
	TextServer* primary = nullptr;
	Vector<TextServer*> servers;
};

inline Data* data = nullptr;

void initialize();
void finalize();
_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

void add_interface(TextServer* p_interface);
void remove_interface(TextServer* p_interface);
int get_interface_count();
TextServer* get_interface(int p_index);
TextServer* find_interface(const String& p_name);

_FORCE_INLINE_ TextServer* get_primary_interface()
{
	return data ? data->primary : nullptr;
}

void set_primary_interface(TextServer* p_primary_interface);
} // namespace TextServerManager

#define TS TextServerManager::get_primary_interface()

/*************************************************************************/

#endif // SERVERS_DISPLAY_TEXT_SERVER_HH

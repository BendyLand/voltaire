/**************************************************************************/
/*  display_server.hh                                                     */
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

#ifndef SERVERS_DISPLAY_SERVER_H
#define SERVERS_DISPLAY_SERVER_H

#include "core/os/os.hh"
#include "core/io/net_socket.hh"
#include "core/io/ip.hh"
#include "core/os/os.hh"
#include "core/io/ip.hh"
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
};

class DisplayServer final
{
	friend class DisplayServerDriver;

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

#include "core/os/os.hh"
#include "core/io/ip.hh"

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

#include "core/io/ip.hh"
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

#include "core/math/vector2.hh"
#include "core/typedefs.hh"

static _FORCE_INLINE_ float undenormalize(float p_value) {
	union {
		uint32_t i;
		float f;
	} v;

	v.f = p_value;

	// original: return (v.i & 0x7f800000) == 0 ? 0.0f : f;
	// version from Tim Blechmann:
	return (v.i & 0x7f800000) < 0x08000000 ? 0.0f : p_value;
}

static const float AUDIO_PEAK_OFFSET = 0.0000000001f;
static const float AUDIO_MIN_PEAK_DB = -200.0f; // linear_to_db(AUDIO_PEAK_OFFSET)

struct AudioFrame {
	// Left and right samples.
	float left = 0.0f;
	float right = 0.0f;

	constexpr float &operator[](int p_idx) {
		// The pointer math below assumes that the elements are placed back-to-back, like an array.
		// This is always true in practice, but technically not guaranteed; we safety-check it here.
		static_assert(offsetof(AudioFrame, left) == 0 * sizeof(float));
		static_assert(offsetof(AudioFrame, right) == 1 * sizeof(float));
		static_assert(sizeof(AudioFrame) == 2 * sizeof(float));

		DEV_ASSERT((unsigned int)p_idx < 2);
		return (&left)[p_idx];
	}
	constexpr const float &operator[](int p_idx) const {
		DEV_ASSERT((unsigned int)p_idx < 2);
		return (&left)[p_idx];
	}

	constexpr AudioFrame operator+(const AudioFrame &p_frame) const { return AudioFrame(left + p_frame.left, right + p_frame.right); }
	constexpr AudioFrame operator-(const AudioFrame &p_frame) const { return AudioFrame(left - p_frame.left, right - p_frame.right); }
	constexpr AudioFrame operator*(const AudioFrame &p_frame) const { return AudioFrame(left * p_frame.left, right * p_frame.right); }
	constexpr AudioFrame operator/(const AudioFrame &p_frame) const { return AudioFrame(left / p_frame.left, right / p_frame.right); }

	constexpr AudioFrame operator+(float p_sample) const { return AudioFrame(left + p_sample, right + p_sample); }
	constexpr AudioFrame operator-(float p_sample) const { return AudioFrame(left - p_sample, right - p_sample); }
	constexpr AudioFrame operator*(float p_sample) const { return AudioFrame(left * p_sample, right * p_sample); }
	constexpr AudioFrame operator/(float p_sample) const { return AudioFrame(left / p_sample, right / p_sample); }

	constexpr void operator+=(const AudioFrame &p_frame) {
		left += p_frame.left;
		right += p_frame.right;
	}
	constexpr void operator-=(const AudioFrame &p_frame) {
		left -= p_frame.left;
		right -= p_frame.right;
	}
	constexpr void operator*=(const AudioFrame &p_frame) {
		left *= p_frame.left;
		right *= p_frame.right;
	}
	constexpr void operator/=(const AudioFrame &p_frame) {
		left /= p_frame.left;
		right /= p_frame.right;
	}

	constexpr void operator+=(float p_sample) {
		left += p_sample;
		right += p_sample;
	}
	constexpr void operator-=(float p_sample) {
		left -= p_sample;
		right -= p_sample;
	}
	constexpr void operator*=(float p_sample) {
		left *= p_sample;
		right *= p_sample;
	}
	constexpr void operator/=(float p_sample) {
		left /= p_sample;
		right /= p_sample;
	}

	_ALWAYS_INLINE_ void undenormalize() {
		left = ::undenormalize(left);
		right = ::undenormalize(right);
	}

	_FORCE_INLINE_ AudioFrame lerp(const AudioFrame &p_b, float p_t) const {
		AudioFrame res = *this;

		res.left += (p_t * (p_b.left - left));
		res.right += (p_t * (p_b.right - right));

		return res;
	}

	constexpr explicit operator Vector2() const {
		return Vector2(left, right);
	}

	constexpr AudioFrame() = default;

	constexpr AudioFrame(float p_left, float p_right) :
			left(p_left), right(p_right) {}
	constexpr explicit AudioFrame(const Vector2 &p_v2) :
			left(p_v2.x), right(p_v2.y) {}
};

constexpr AudioFrame operator*(float p_scalar, const AudioFrame &p_frame) {
	return AudioFrame(p_frame.left * p_scalar, p_frame.right * p_scalar);
}

constexpr AudioFrame operator*(int32_t p_scalar, const AudioFrame &p_frame) {
	return AudioFrame(p_frame.left * p_scalar, p_frame.right * p_scalar);
}

constexpr AudioFrame operator*(int64_t p_scalar, const AudioFrame &p_frame) {
	return AudioFrame(p_frame.left * p_scalar, p_frame.right * p_scalar);
}

template <>
inline constexpr bool is_zero_constructible_v<AudioFrame> = true;

#include "core/os/memory.hh"
#include "core/typedefs.hh"

#include <initializer_list>

// Design goals for these classes:
// - Accessing this list with an iterator will never result in a use-after free,
//   even if the element being accessed has been logically removed from the list on
//   another thread.
// - Logical deletion from the list will not result in deallocation at that time,
//   instead the node will be deallocated at a later time when it is safe to do so.
// - No blocking synchronization primitives will be used.

// This is used in very specific areas of the engine where it's critical that these guarantees are held.

template <typename T, typename A = DefaultAllocator>
class SafeList {
	struct SafeListNode {
		Atomic<SafeListNode *> next = nullptr;

		// If the node is logically deleted, this pointer will typically point
		// to the previous list item in time that was also logically deleted.
		Atomic<SafeListNode *> graveyard_next = nullptr;

		void (*deletion_fn)(T) = nullptr;

		T val;
	};

	static_assert(std::is_trivially_copyable_v<T> && sizeof(T) <= sizeof(void *));

	Atomic<SafeListNode *> head = nullptr;
	Atomic<SafeListNode *> graveyard_head = nullptr;

	Atomic<unsigned int> active_iterator_count = 0;

public:
	class Iterator {
		friend class SafeList;

		SafeListNode *cursor = nullptr;
		SafeList *list = nullptr;

		Iterator(SafeListNode *p_cursor, SafeList *p_list) :
				cursor(p_cursor), list(p_list) {
			list->active_iterator_count++;
		}

	public:
		Iterator(const Iterator &p_other) :
				cursor(p_other.cursor), list(p_other.list) {
			list->active_iterator_count++;
		}

		~Iterator() {
			list->active_iterator_count--;
		}

	public:
		T &operator*() {
			return cursor->val;
		}

		Iterator &operator++() {
			cursor = cursor->next;
			return *this;
		}

		// These two operators are mostly useful for comparisons to nullptr.
		bool operator==(const void *p_other) const {
			return cursor == p_other;
		}

		bool operator!=(const void *p_other) const {
			return cursor != p_other;
		}

		// These two allow easy range-based for loops.
		bool operator==(const Iterator &p_other) const {
			return cursor == p_other.cursor;
		}

		bool operator!=(const Iterator &p_other) const {
			return cursor != p_other.cursor;
		}
	};

public:
	// Calling this will cause an allocation.
	void insert(T p_value) {
		SafeListNode *new_node = memnew_allocator(SafeListNode, A);
		new_node->val = p_value;
		SafeListNode *expected_head = nullptr;
		do {
			expected_head = head.load();
			new_node->next.store(expected_head);
		} while (!head.compare_exchange_strong(/* expected= */ expected_head, /* new= */ new_node));
	}

	Iterator find(T p_value) {
		for (Iterator it = begin(); it != end(); ++it) {
			if (*it == p_value) {
				return it;
			}
		}
		return end();
	}

	void erase(T p_value, void (*p_deletion_fn)(T)) {
		Iterator tmp = find(p_value);
		erase(tmp, p_deletion_fn);
	}

	void erase(T p_value) {
		Iterator tmp = find(p_value);
		erase(tmp, nullptr);
	}

	void erase(Iterator &p_iterator, void (*p_deletion_fn)(T)) {
		p_iterator.cursor->deletion_fn = p_deletion_fn;
		erase(p_iterator);
	}

	void erase(Iterator &p_iterator) {
		if (find(p_iterator.cursor->val) == nullptr) {
			// Not in the list, nothing to do.
			return;
		}
		// First, remove the node from the list.
		while (true) {
			Iterator prev = begin();
			SafeListNode *expected_head = prev.cursor;
			for (; prev != end(); ++prev) {
				if (prev.cursor && prev.cursor->next.load() == p_iterator.cursor) {
					break;
				}
			}
			if (prev != end()) {
				// There exists a node before this.
				prev.cursor->next.store(p_iterator.cursor->next.load());
				// Done.
				break;
			} else {
				if (head.compare_exchange_strong(/* expected= */ expected_head, /* new= */ p_iterator.cursor->next.load())) {
					// Successfully reassigned the head pointer before another thread changed it to something else.
					break;
				}
				// Fall through upon failure, try again.
			}
		}
		// Then queue it for deletion by putting it in the node graveyard.
		// Don't touch `next` because an iterator might still be pointing at this node.
		SafeListNode *expected_head = nullptr;
		do {
			expected_head = graveyard_head.load();
			p_iterator.cursor->graveyard_next.store(expected_head);
		} while (!graveyard_head.compare_exchange_strong(/* expected= */ expected_head, /* new= */ p_iterator.cursor));
	}

	Iterator begin() {
		return Iterator(head.load(), this);
	}

	Iterator end() {
		return Iterator(nullptr, this);
	}

	// Calling this will cause zero to many deallocations.
	bool maybe_cleanup() {
		SafeListNode *cursor = nullptr;
		SafeListNode *new_graveyard_head = nullptr;
		do {
			// The access order here is theoretically important.
			cursor = graveyard_head.load();
			if (active_iterator_count.load() != 0) {
				// It's not safe to clean up with an active iterator, because that iterator
				// could be pointing to an element that we want to delete.
				return false;
			}
			// Any iterator created after this point will never point to a deleted node.
			// Swap it out with the current graveyard head.
		} while (!graveyard_head.compare_exchange_strong(/* expected= */ cursor, /* new= */ new_graveyard_head));
		// Our graveyard list is now unreachable by any active iterators,
		// detached from the main graveyard head and ready for deletion.
		while (cursor) {
			SafeListNode *tmp = cursor;
			cursor = cursor->graveyard_next;
			if (tmp->deletion_fn) {
				tmp->deletion_fn(tmp->val);
			}
			memdelete_allocator<SafeListNode, A>(tmp);
		}
		return true;
	}

	_FORCE_INLINE_ SafeList() {}
	_FORCE_INLINE_ SafeList(std::initializer_list<T> p_init) {
		for (const T &E : p_init) {
			insert(E);
		}
	}

	~SafeList() {
#ifdef DEBUG_ENABLED
		if (!maybe_cleanup()) {
			ERR_PRINT("There are still iterators around when destructing a SafeList. Memory will be leaked. This is a bug.");
		}
#else
		maybe_cleanup();
#endif
	}
};

#include "core/io/ip.hh"

struct AudioEffectState;

class AudioEffectInstance final
{
	VOLTAIRE_REFCOUNT_BODY(AudioEffectInstance)

public:
	AudioEffectState* state = nullptr;

	void process(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	bool process_silence() const;

	static Ref<AudioEffectInstance> create(AudioEffectState* p_state);

	~AudioEffectInstance();
};

struct AudioEffectConfig;

class AudioEffect final : public Resource
{
public:
	enum Type
	{
		EFFECT_AMPLIFY,
		EFFECT_CAPTURE,
		EFFECT_CHORUS,
		EFFECT_COMPRESSOR,
		EFFECT_DELAY,
		EFFECT_DISTORTION,
		EFFECT_EQ,
		EFFECT_FILTER,
		EFFECT_HARD_LIMITER,
		EFFECT_LIMITER,
		EFFECT_PANNER,
		EFFECT_PHASER,
		EFFECT_PITCH_SHIFT,
		EFFECT_RECORD,
		EFFECT_REVERB,
		EFFECT_SPECTRUM_ANALYZER,
		EFFECT_STEREO_ENHANCE,
	};

private:
	Type effect_type = EFFECT_AMPLIFY;
	AudioEffectConfig* config = nullptr;

	void _init_config(Type p_type);
	void _free_config();

public:
	Type get_effect_type() const { return effect_type; }
	void set_effect_type(Type p_type);

	AudioEffectConfig* get_config() const { return config; }

	Ref<AudioEffectInstance> instantiate();

	AudioEffect(Type p_type = EFFECT_AMPLIFY);
	AudioEffect(const AudioEffect&) = delete;
	AudioEffect& operator=(const AudioEffect&) = delete;
	~AudioEffect();
};

#include "core/typedefs.hh"

class AudioFilterSW {
public:
	using Coeffs = FixedArray<double, 5>;

	enum Mode {
		BANDPASS,
		HIGHPASS,
		LOWPASS,
		NOTCH,
		PEAK,
		BANDLIMIT,
		LOWSHELF,
		HIGHSHELF
	};

	class Processor { // Simple filter processor.
		AudioFilterSW *filter = nullptr;
		Coeffs coeffs;
		// History.
		float ha1 = 0.0f;
		float ha2 = 0.0f;
		float hb1 = 0.0f;
		float hb2 = 0.0f;
		Coeffs incr_coeffs;

	public:
		void set_filter(AudioFilterSW *p_filter, bool p_clear_history = true);
		void process(float *p_samples, int p_amount, int p_stride = 1, bool p_interpolate = false);
		void update_coeffs(int p_interp_buffer_len = 0);
		_ALWAYS_INLINE_ void process_one(float &p_sample);
		_ALWAYS_INLINE_ void process_one_interp(float &p_sample);

		Processor();
	};

private:
	float cutoff = 5000.0f;
	float resonance = 0.5f;
	float gain = 1.0f;
	float sampling_rate = 44100.0f;
	int stages = 1;
	Mode mode = LOWPASS;

public:
	float get_response(float p_freq, Coeffs *p_coeffs);

	void set_mode(Mode p_mode);
	void set_cutoff(float p_cutoff);
	void set_resonance(float p_resonance);
	void set_gain(float p_gain);
	void set_sampling_rate(float p_srate);
	void set_stages(int p_stages); //adjust for multiple stages

	void prepare_coefficients(Coeffs *p_coeffs);

	AudioFilterSW() {}
};

/* inline methods */

void AudioFilterSW::Processor::process_one(float &p_sample) {
	float pre = p_sample;
	p_sample = (p_sample * coeffs[2] + hb1 * coeffs[3] + hb2 * coeffs[4] + ha1 * coeffs[0] + ha2 * coeffs[1]);
	ha2 = ha1;
	hb2 = hb1;
	hb1 = pre;
	ha1 = p_sample;
}

void AudioFilterSW::Processor::process_one_interp(float &p_sample) {
	float pre = p_sample;
	p_sample = (p_sample * coeffs[2] + hb1 * coeffs[3] + hb2 * coeffs[4] + ha1 * coeffs[0] + ha2 * coeffs[1]);
	ha2 = ha1;
	hb2 = hb1;
	hb1 = pre;
	ha1 = p_sample;

	coeffs[2] += incr_coeffs[2];
	coeffs[3] += incr_coeffs[3];
	coeffs[4] += incr_coeffs[4];
	coeffs[0] += incr_coeffs[0];
	coeffs[1] += incr_coeffs[1];
}

#include "core/os/mutex.hh"
#include "core/os/memory.hh"

class AudioSample;
class AudioStream;
class AudioStreamPlayback;
class AudioSamplePlayback;

class AudioDriver
{
	uint64_t _last_mix_time = 0;
	uint64_t _last_mix_frames = 0;

	Thread _dummy_thread;
	Mutex _dummy_mutex;
	int32_t* _dummy_samples_in = nullptr;
	static void _dummy_thread_func(void* p_udata);
	uint32_t _dummy_buffer_frames = 4096;
	int32_t _dummy_mix_rate = -1;
	int _dummy_speaker_mode = 0;
	int _dummy_channels = 0;
	SafeFlag _dummy_active;
	SafeFlag _dummy_exit_thread;
	bool _dummy_use_threads = true;

#ifdef DEBUG_ENABLED
	SafeNumeric<uint64_t> prof_ticks;
	SafeNumeric<uint64_t> prof_time;
#endif

protected:
	Vector<int32_t> input_buffer;
	unsigned int input_position = 0;
	unsigned int input_size = 0;

	void audio_server_process(int p_frames, int32_t* p_buffer, bool p_update_mix_time = true);
	void update_mix_time(int p_frames);
	void input_buffer_init(int driver_buffer_frames);
	void input_buffer_write(int32_t sample);

	int _get_configured_mix_rate();

#ifdef DEBUG_ENABLED
	void start_counting_ticks();
	void stop_counting_ticks();
#else
	_FORCE_INLINE_ void start_counting_ticks() {}

	_FORCE_INLINE_ void stop_counting_ticks() {}
#endif

public:
	double get_time_since_last_mix(); // useful for video -> audio sync
	double get_time_to_next_mix();

	enum SpeakerMode
	{
		SPEAKER_MODE_STEREO,
		SPEAKER_SURROUND_31,
		SPEAKER_SURROUND_51,
		SPEAKER_SURROUND_71,
	};

	// Virtual API to implement (defaults provide the Dummy driver implementation).

	virtual const char* get_name() const { return "Dummy"; }

	virtual Error init();
	virtual void start();
	virtual int get_mix_rate() const;

	virtual int get_input_mix_rate() const { return get_mix_rate(); }

	virtual SpeakerMode get_speaker_mode() const;

	virtual float get_latency() { return 0; }

	virtual void lock();
	virtual void unlock();
	virtual void finish();

	void set_use_threads(bool p_use_threads);
	void set_speaker_mode(SpeakerMode p_mode);
	void set_mix_rate(int p_rate);
	uint32_t get_channels() const;
	void mix_audio(int p_frames, int32_t* p_buffer);

	virtual PackedStringArray get_output_device_list();
	virtual String get_output_device();

	virtual void set_output_device(const String& p_name) {}

	virtual Error input_start() { return FAILED; }

	virtual Error input_stop() { return FAILED; }

	virtual PackedStringArray get_input_device_list();

	virtual String get_input_device() { return "Default"; }

	virtual void set_input_device(const String& p_name) {}

	//

	SpeakerMode get_speaker_mode_by_total_channels(int p_channels) const;
	int get_total_channels_by_speaker_mode(SpeakerMode) const;

	Vector<int32_t> get_input_buffer() { return input_buffer; }

	unsigned int get_input_position() { return input_position; }

	unsigned int get_input_size() { return input_size; }

#ifdef DEBUG_ENABLED
	uint64_t get_profiling_time() const { return prof_time.get(); }

	void reset_profiling_time() { prof_time.set(0); }
#endif

	// Samples handling.
	virtual bool is_stream_registered_as_sample(const Ref<AudioStream>& p_stream) const
	{
		return false;
	}

	virtual void register_sample(const Ref<AudioSample>& p_sample) {}

	virtual void unregister_sample(const Ref<AudioSample>& p_sample) {}

	virtual void start_sample_playback(const Ref<AudioSamplePlayback>& p_playback) {}

	virtual void stop_sample_playback(const Ref<AudioSamplePlayback>& p_playback) {}

	virtual void set_sample_playback_pause(
		const Ref<AudioSamplePlayback>& p_playback, bool p_paused)
	{
	}

	virtual bool is_sample_playback_active(const Ref<AudioSamplePlayback>& p_playback)
	{
		return false;
	}

	virtual double get_sample_playback_position(const Ref<AudioSamplePlayback>& p_playback)
	{
		return false;
	}

	virtual void update_sample_playback_pitch_scale(
		const Ref<AudioSamplePlayback>& p_playback, float p_pitch_scale = 0.0f)
	{
	}

	virtual void set_sample_playback_bus_volumes_linear(const Ref<AudioSamplePlayback>& p_playback,
		const HashMap<String, Vector<AudioFrame>>& p_bus_volumes)
	{
	}

	virtual void set_sample_bus_count(int p_count) {}

	virtual void remove_sample_bus(int p_bus) {}

	virtual void add_sample_bus(int p_at_pos = -1) {}

	virtual void move_sample_bus(int p_bus, int p_to_pos) {}

	virtual void set_sample_bus_send(int p_bus, const String& p_send) {}

	virtual void set_sample_bus_volume_db(int p_bus, float p_volume_db) {}

	virtual void set_sample_bus_solo(int p_bus, bool p_enable) {}

	virtual void set_sample_bus_mute(int p_bus, bool p_enable) {}

	AudioDriver() {}

	virtual ~AudioDriver() {}
};

namespace AudioDriverManager
{
inline constexpr int MAX_DRIVERS = 10;
inline constexpr int DEFAULT_MIX_RATE = 44100;

extern AudioDriver* drivers[MAX_DRIVERS];
extern int driver_count;
extern AudioDriver dummy_driver;
extern AudioDriver* active_driver;

void add_driver(AudioDriver* p_driver);
void initialize(int p_driver);
int get_driver_count();
AudioDriver* get_driver(int p_driver);

_FORCE_INLINE_ AudioDriver* get_active_driver() { return active_driver; }
void set_active_driver(AudioDriver* p_driver);
_FORCE_INLINE_ AudioDriver* get_dummy_driver() { return &dummy_driver; }
} // namespace AudioDriverManager


class AudioServer final
{
public:
	// re-expose this here, as AudioDriver is not exposed to script
	enum SpeakerMode
	{
		SPEAKER_MODE_STEREO,
		SPEAKER_SURROUND_31,
		SPEAKER_SURROUND_51,
		SPEAKER_SURROUND_71,
	};

	enum PlaybackType
	{
		PLAYBACK_TYPE_DEFAULT,
		PLAYBACK_TYPE_STREAM,
		PLAYBACK_TYPE_SAMPLE,
		PLAYBACK_TYPE_MAX
	};

	enum
	{
		AUDIO_DATA_INVALID_ID = -1,
		MAX_CHANNELS_PER_BUS = 4,
		MAX_BUSES_PER_PLAYBACK = 6,
		LOOKAHEAD_BUFFER_SIZE = 64,
	};

	typedef void (*AudioCallback)(void* p_userdata);

private:

	// Stereo channel buffer and effect instance state for an AudioServer mix bus.
	struct BusChannel
	{
		bool used = false;
		bool active = false;
		AudioFrame peak_volume = AudioFrame(0, 0);
		Vector<AudioFrame> buffer;
		Vector<Ref<AudioEffectInstance>> effect_instances;
		uint64_t last_mix_with_audio = 0;
	};

	// Audio effect slot attached to an AudioServer mix bus.
	struct BusEffect
	{
		Ref<AudioEffect> effect;
		bool enabled = false;
		uint64_t prof_time = 0;
	};

	// Mix bus state (routing, solo/mute/bypass flags, channels, and effect chain).
	struct Bus
	{
		String name;
		bool solo = false;
		bool mute = false;
		bool bypass = false;
		bool soloed = false;
		Vector<BusChannel> channels;
		Vector<BusEffect> effects;
		float volume_db = 0.0f;
		String send;
		int index_cache = 0;
	};

	using AudioStreamPlaybackBusDetails = Pair<FixedArray<bool, MAX_BUSES_PER_PLAYBACK>, Pair<FixedArray<String, MAX_BUSES_PER_PLAYBACK>, FixedArray<FixedArray<AudioFrame, MAX_CHANNELS_PER_BUS>, MAX_BUSES_PER_PLAYBACK>>>;

	struct AudioStreamPlaybackListNode
	{
		// The state machine for audio stream playbacks is as follows:
		// 1. The playback is created and added to the playback list in the playing state.
		// 2. The playback is (maybe) paused, and the state is set to FADE_OUT_TO_PAUSE.
		// 2.1. The playback is mixed after being paused, and the audio server thread atomically
		// sets the state to PAUSED after performing a brief fade-out.
		// 3. The playback is (maybe) deleted, and the state is set to FADE_OUT_TO_DELETION.
		// 3.1. The playback is mixed after being deleted, and the audio server thread atomically
		// sets the state to AWAITING_DELETION after performing a brief fade-out. 		NOTE: The playback
		// is not deallocated at this time because allocation and deallocation are not
		// realtime-safe.
		// 4. The playback is removed and deallocated on the main thread using the SafeList
		// maybe_cleanup method.
		enum PlaybackState
		{
			PAUSED = 0,	 // Paused. Keep this stream playback around though so it can be restarted.
			PLAYING = 1, // Playing. Fading may still be necessary if volume changes!
			FADE_OUT_TO_PAUSE = 2,	  // About to pause.
			FADE_OUT_TO_DELETION = 3, // About to stop.
			AWAITING_DELETION = 4,
		};

		// If zero or positive, a place in the stream to seek to during the next mix.
		SafeNumeric<float> setseek;
		SafeNumeric<float> pitch_scale;
		SafeNumeric<float> highshelf_gain;
		SafeNumeric<float>
			attenuation_filter_cutoff_hz; // This isn't used unless highshelf_gain is nonzero.
		AudioFilterSW::Processor filter_process[8];
		// Updating this ref after the list node is created breaks consistency guarantees, don't do
		// it!
		Ref<AudioStreamPlayback> stream_playback;
		// Playback state determines the fate of a particular AudioStreamListNode during the mix
		// step. Must be atomically replaced.
		Atomic<PlaybackState> state = AWAITING_DELETION;
		// This data should only ever be modified by an atomic replacement of the pointer.
		Atomic<AudioStreamPlaybackBusDetails*> bus_details = nullptr;
		// Previous bus details should only be accessed on the audio thread.
		AudioStreamPlaybackBusDetails* prev_bus_details = nullptr;
		// The next few samples are stored here so we have some time to fade audio out if it ends
		// abruptly at the beginning of the next mix.
		AudioFrame lookahead[LOOKAHEAD_BUFFER_SIZE];
	};

	using CallbackItem = Pair<AudioCallback, void*>;

	struct Data
	{
		uint64_t mix_time = 0;
		int mix_size = 0;

		uint32_t buffer_size = 0;
		uint64_t mix_count = 0;
		uint64_t mix_frames = 0;
#ifdef DEBUG_ENABLED
		SafeNumeric<uint64_t> prof_time;
#endif

		float channel_disable_threshold_db = 0.0f;
		uint32_t channel_disable_frames = 0;

		int channel_count = 0;
		int to_mix = 0;

		float playback_speed_scale = 1.0f;

		bool tag_used_audio_streams = false;

#ifdef DEBUG_ENABLED
		bool debug_mute = false;
#endif // DEBUG_ENABLED

		bool input_device_active = false;
		int input_buffer_ofs = 0;

		SafeList<AudioStreamPlaybackListNode*> playback_list;
		SafeList<AudioStreamPlaybackBusDetails*> bus_details_graveyard;
		SafeList<AudioStreamPlaybackBusDetails*> bus_details_graveyard_frame_old;

		Vector<Vector<AudioFrame>> temp_buffer; // temp_buffer for each level
		Vector<AudioFrame> mix_buffer;
		Vector<Bus*> buses;
		HashMap<String, Bus*> bus_map;

		SafeList<CallbackItem*> update_callback_list;
		SafeList<CallbackItem*> mix_callback_list;
		SafeList<CallbackItem*> listener_changed_callback_list;

		LocalVector<Ref<AudioSamplePlayback>> sample_playback_list;
	};

	static inline Data* data = nullptr;

	static void _delete_stream_playback(Ref<AudioStreamPlayback> p_playback);
	static void _delete_stream_playback_list_node(AudioStreamPlaybackListNode* p_node);

	static void _cleanup_lists();
	static void _update_bus_effects(int p_bus);
	static void init_channels_and_buffers();

	static void _mix_step();
	static void _mix_step_for_channel(AudioFrame* p_out_buf, AudioFrame* p_source_buf,
		AudioFrame p_vol_start, AudioFrame p_vol_final, float p_attenuation_filter_cutoff_hz,
		float p_highshelf_gain, AudioFilterSW::Processor* p_processor_l,
		AudioFilterSW::Processor* p_processor_r);

	// Should only be called on the main thread.
	static AudioStreamPlaybackListNode* _find_playback_list_node(Ref<AudioStreamPlayback> p_playback);

	friend class AudioDriver;
	static void _driver_process(int p_frames, int32_t* p_buffer);

protected:

public:
	static _FORCE_INLINE_ int get_channel_count()
	{
		switch (get_speaker_mode()) {
		case SPEAKER_MODE_STEREO:
			return 1;
		case SPEAKER_SURROUND_31:
			return 2;
		case SPEAKER_SURROUND_51:
			return 3;
		case SPEAKER_SURROUND_71:
			return 4;
		}
		ERR_FAIL_V(1);
	}

	// Do not use from outside audio thread.
	static bool thread_has_channel_mix_buffer(int p_bus, int p_buffer);
	static AudioFrame* thread_get_channel_mix_buffer(int p_bus, int p_buffer);
	static int thread_get_mix_buffer_size();
	static int thread_find_bus_index(const String& p_name);

#ifdef DEBUG_ENABLED
	static void set_debug_mute(bool p_mute);
	static bool get_debug_mute();
#endif // DEBUG_ENABLED

	static void set_bus_count(int p_count);
	static int get_bus_count();

	static void remove_bus(int p_index);
	static void add_bus(int p_at_pos = -1);

	static void move_bus(int p_bus, int p_to_pos);

	static void set_bus_name(int p_bus, const String& p_name);
	static String get_bus_name(int p_bus);
	static int get_bus_index(const String& p_bus_name);

	static int get_bus_channels(int p_bus);

	static void set_bus_volume_db(int p_bus, float p_volume_db);
	static float get_bus_volume_db(int p_bus);

	static void set_bus_volume_linear(int p_bus, float p_volume_linear);
	static float get_bus_volume_linear(int p_bus);

	static void set_bus_send(int p_bus, const String& p_send);
	static String get_bus_send(int p_bus);

	static void set_bus_solo(int p_bus, bool p_enable);
	static bool is_bus_solo(int p_bus);

	static void set_bus_mute(int p_bus, bool p_enable);
	static bool is_bus_mute(int p_bus);

	static void set_bus_bypass_effects(int p_bus, bool p_enable);
	static bool is_bus_bypassing_effects(int p_bus);

	static void add_bus_effect(int p_bus, const Ref<AudioEffect>& p_effect, int p_at_pos = -1);
	static void remove_bus_effect(int p_bus, int p_effect);

	static int get_bus_effect_count(int p_bus);
	static Ref<AudioEffect> get_bus_effect(int p_bus, int p_effect);
	static Ref<AudioEffectInstance> get_bus_effect_instance(int p_bus, int p_effect, int p_channel = 0);

	static void swap_bus_effects(int p_bus, int p_effect, int p_by_effect);

	static void set_bus_effect_enabled(int p_bus, int p_effect, bool p_enabled);
	static bool is_bus_effect_enabled(int p_bus, int p_effect);

	static float get_bus_peak_volume_left_db(int p_bus, int p_channel);
	static float get_bus_peak_volume_right_db(int p_bus, int p_channel);

	static bool is_bus_channel_active(int p_bus, int p_channel);

	static void set_playback_speed_scale(float p_scale);
	static float get_playback_speed_scale();

	// Convenience method.
	static void start_playback_stream(Ref<AudioStreamPlayback> p_playback, const String& p_bus,
		Vector<AudioFrame> p_volume_db_vector, float p_start_time = 0, float p_pitch_scale = 1);
	// Expose all parameters.
	static void start_playback_stream(Ref<AudioStreamPlayback> p_playback,
		const HashMap<String, Vector<AudioFrame>>& p_bus_volumes, float p_start_time = 0,
		float p_pitch_scale = 1, float p_highshelf_gain = 0, float p_attenuation_cutoff_hz = 0);
	static void stop_playback_stream(Ref<AudioStreamPlayback> p_playback);

	static void set_playback_bus_exclusive(
		Ref<AudioStreamPlayback> p_playback, const String& p_bus, Vector<AudioFrame> p_volumes);
	static void set_playback_bus_volumes_linear(Ref<AudioStreamPlayback> p_playback,
		const HashMap<String, Vector<AudioFrame>>& p_bus_volumes);
	static void set_playback_all_bus_volumes_linear(
		Ref<AudioStreamPlayback> p_playback, Vector<AudioFrame> p_volumes);
	static void set_playback_pitch_scale(Ref<AudioStreamPlayback> p_playback, float p_pitch_scale);
	static void set_playback_paused(Ref<AudioStreamPlayback> p_playback, bool p_paused);
	static void set_playback_highshelf_params(
		Ref<AudioStreamPlayback> p_playback, float p_gain, float p_attenuation_cutoff_hz);

	static bool is_playback_active(Ref<AudioStreamPlayback> p_playback);
	static float get_playback_position(Ref<AudioStreamPlayback> p_playback);
	static bool is_playback_paused(Ref<AudioStreamPlayback> p_playback);

	static uint64_t get_mix_count();
	static uint64_t get_mixed_frames();

	static String get_driver_name();

	static void notify_listener_changed();

	static void init();
	static void finish();
	static void update();
	static void load_default_bus_layout();

	/* MISC config */

	static void lock();
	static void unlock();

	static SpeakerMode get_speaker_mode();
	static float get_mix_rate();
	static float get_input_mix_rate();

	static float read_output_peak_db();

	static double get_output_latency();
	static double get_time_to_next_mix();
	static double get_time_since_last_mix();

	static void add_listener_changed_callback(AudioCallback p_callback, void* p_userdata);
	static void remove_listener_changed_callback(AudioCallback p_callback, void* p_userdata);

	static void add_update_callback(AudioCallback p_callback, void* p_userdata);
	static void remove_update_callback(AudioCallback p_callback, void* p_userdata);

	static void add_mix_callback(AudioCallback p_callback, void* p_userdata);
	static void remove_mix_callback(AudioCallback p_callback, void* p_userdata);

	static PackedStringArray get_output_device_list();
	static String get_output_device();
	static void set_output_device(const String& p_name);

	static PackedStringArray get_input_device_list();
	static String get_input_device();
	static void set_input_device(const String& p_name);
	static Error set_input_device_active(bool p_is_active);
	static int get_input_frames_available();
	static int get_input_buffer_length_frames();
	static PackedVector2Array get_input_frames(int p_frames);

	static void set_enable_tagging_used_audio_streams(bool p_enable);

#ifdef TOOLS_ENABLED
	static void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options);
#endif

	static PlaybackType get_default_playback_type();

	static bool is_stream_registered_as_sample(const Ref<AudioStream>& p_stream);
	static void register_stream_as_sample(const Ref<AudioStream>& p_stream);
	static void unregister_stream_as_sample(const Ref<AudioStream>& p_stream);
	static void register_sample(const Ref<AudioSample>& p_sample);
	static void unregister_sample(const Ref<AudioSample>& p_sample);
	static void start_sample_playback(const Ref<AudioSamplePlayback>& p_playback);
	static void stop_sample_playback(const Ref<AudioSamplePlayback>& p_playback);
	static void set_sample_playback_pause(const Ref<AudioSamplePlayback>& p_playback, bool p_paused);
	static bool is_sample_playback_active(const Ref<AudioSamplePlayback>& p_playback);
	static double get_sample_playback_position(const Ref<AudioSamplePlayback>& p_playback);
	static void update_sample_playback_pitch_scale(
		const Ref<AudioSamplePlayback>& p_playback, float p_pitch_scale = 0.0f);

	static void initialize();
	static void finalize();
	_FORCE_INLINE_ static bool is_initialized() { return data != nullptr; }

	AudioServer() = delete;
	AudioServer(const AudioServer&) = delete;
	AudioServer& operator=(const AudioServer&) = delete;
	~AudioServer() = delete;
};


#include "core/os/mutex.hh"
#include "core/os/memory.hh"



#include "core/os/memory.hh"
#include "core/typedefs.hh"

struct AudioRBResampler {
	uint32_t rb_bits;
	uint32_t rb_len;
	uint32_t rb_mask;
	uint32_t read_buff_len;
	uint32_t channels;
	uint32_t src_mix_rate;
	uint32_t target_mix_rate;
	double playback_speed = 1.0;

	SafeNumeric<int> rb_read_pos;
	SafeNumeric<int> rb_write_pos;

	int32_t offset; //contains the fractional remainder of the resampler
	enum {
		MIX_FRAC_BITS = 13,
		MIX_FRAC_LEN = (1 << MIX_FRAC_BITS),
		MIX_FRAC_MASK = MIX_FRAC_LEN - 1,
	};

	float *read_buf = nullptr;
	float *rb = nullptr;

	template <int C>
	uint32_t _resample(AudioFrame *p_dest, int p_todo, int32_t p_increment);

public:
	_FORCE_INLINE_ void flush() {
		rb_read_pos.set(0);
		rb_write_pos.set(0);
		offset = 0;
	}

	_FORCE_INLINE_ bool is_ready() const {
		return rb != nullptr;
	}

	_FORCE_INLINE_ int get_total() const {
		return rb_len - 1;
	}

	_FORCE_INLINE_ int get_writer_space() const {
		int space, r, w;

		r = rb_read_pos.get();
		w = rb_write_pos.get();

		if (r == w) {
			space = rb_len - 1;
		} else if (w < r) {
			space = r - w - 1;
		} else {
			space = (rb_len - w) + (r - 1);
		}

		return space;
	}

	_FORCE_INLINE_ int get_reader_space() const {
		int space, r, w;

		r = rb_read_pos.get();
		w = rb_write_pos.get();

		if (r == w) {
			space = 0;
		} else if (w < r) {
			space = rb_len - r + w;
		} else {
			space = w - r;
		}

		return space;
	}

	_FORCE_INLINE_ bool has_data() const {
		return rb && rb_read_pos.get() != rb_write_pos.get();
	}

	_FORCE_INLINE_ float *get_write_buffer() { return read_buf; }
	_FORCE_INLINE_ void write(uint32_t p_frames) {
		ERR_FAIL_COND(p_frames >= rb_len);

		int wp = rb_write_pos.get();

		switch (channels) {
			case 1: {
				for (uint32_t i = 0; i < p_frames; i++) {
					rb[wp] = read_buf[i];
					wp = (wp + 1) & rb_mask;
				}
			} break;
			case 2: {
				for (uint32_t i = 0; i < p_frames; i++) {
					rb[(wp << 1) + 0] = read_buf[(i << 1) + 0];
					rb[(wp << 1) + 1] = read_buf[(i << 1) + 1];
					wp = (wp + 1) & rb_mask;
				}
			} break;
			case 4: {
				for (uint32_t i = 0; i < p_frames; i++) {
					rb[(wp << 2) + 0] = read_buf[(i << 2) + 0];
					rb[(wp << 2) + 1] = read_buf[(i << 2) + 1];
					rb[(wp << 2) + 2] = read_buf[(i << 2) + 2];
					rb[(wp << 2) + 3] = read_buf[(i << 2) + 3];
					wp = (wp + 1) & rb_mask;
				}
			} break;
			case 6: {
				for (uint32_t i = 0; i < p_frames; i++) {
					rb[(wp * 6) + 0] = read_buf[(i * 6) + 0];
					rb[(wp * 6) + 1] = read_buf[(i * 6) + 1];
					rb[(wp * 6) + 2] = read_buf[(i * 6) + 2];
					rb[(wp * 6) + 3] = read_buf[(i * 6) + 3];
					rb[(wp * 6) + 4] = read_buf[(i * 6) + 4];
					rb[(wp * 6) + 5] = read_buf[(i * 6) + 5];
					wp = (wp + 1) & rb_mask;
				}
			} break;
			case 8: {
				for (uint32_t i = 0; i < p_frames; i++) {
					rb[(wp << 3) + 0] = read_buf[(i << 3) + 0];
					rb[(wp << 3) + 1] = read_buf[(i << 3) + 1];
					rb[(wp << 3) + 2] = read_buf[(i << 3) + 2];
					rb[(wp << 3) + 3] = read_buf[(i << 3) + 3];
					rb[(wp << 3) + 4] = read_buf[(i << 3) + 4];
					rb[(wp << 3) + 5] = read_buf[(i << 3) + 5];
					rb[(wp << 3) + 6] = read_buf[(i << 3) + 6];
					rb[(wp << 3) + 7] = read_buf[(i << 3) + 7];
					wp = (wp + 1) & rb_mask;
				}
			} break;
		}

		rb_write_pos.set(wp);
	}

	int get_channel_count() const;

	Error setup(int p_channels, int p_src_mix_rate, int p_target_mix_rate, int p_buffer_msec, int p_minbuff_needed = -1);
	void clear();
	bool mix(AudioFrame *p_dest, int p_frames);
	int get_num_of_ready_frames();
	void set_playback_speed(double p_playback_speed);
	double get_playback_speed() const;

	AudioRBResampler();
	~AudioRBResampler();
};

#include "core/io/ip.hh"
#include "core/string/ustring.hh"
#include "core/io/ip.hh"

class AudioStream;

class AudioSamplePlayback final
{
	VOLTAIRE_REFCOUNT_BODY(AudioSamplePlayback)

public:
	Ref<AudioStream> stream;
	Ref<AudioStreamPlayback> stream_playback;

	float offset = 0.0f;
	float pitch_scale = 1.0;
	Vector<AudioFrame> volume_vector;
	String bus;
};

class AudioSample final
{
	VOLTAIRE_REFCOUNT_BODY(AudioSample)

public:
	enum LoopMode
	{
		LOOP_DISABLED,
		LOOP_FORWARD,
		LOOP_PINGPONG,
		LOOP_BACKWARD,
	};

	Ref<AudioStream> stream;
	Vector<AudioFrame> data;
	int num_channels = 1;
	int sample_rate = 44100;
	LoopMode loop_mode = LOOP_DISABLED;
	int loop_begin = 0;
	int loop_end = 0;
};

///////////

#include <thirdparty/misc/qoa.h>

class OggPacketSequence;

/**
 * Tagged audio stream resource supporting generator, polyphonic, WAV, MP3, Ogg Vorbis, and
 * interactive streams.
 */
class AudioStream final : public Resource
{
public:
	enum Kind
	{
		KIND_EMPTY,
		KIND_GENERATOR,
		KIND_POLYPHONIC,
		KIND_WAV,
		KIND_MP3,
		KIND_OGG_VORBIS,
		KIND_INTERACTIVE,
	};

	// KIND_GENERATOR enums
	enum SourceMode
	{
		SOURCE_BUFFER,
		SOURCE_MICROPHONE,
	};

	enum GeneratorMixRate
	{
		MIX_RATE_OUTPUT,
		MIX_RATE_INPUT,
		MIX_RATE_CUSTOM,
		MIX_RATE_MAX,
	};

	// KIND_POLYPHONIC enums
	enum PolyphonicMode
	{
		MODE_POLYPHONIC,
		MODE_RANDOMIZER,
	};

	enum RandomizerPlaybackMode
	{
		PLAYBACK_RANDOM_NO_REPEATS,
		PLAYBACK_RANDOM,
		PLAYBACK_SEQUENTIAL,
	};

	// KIND_WAV enums
	enum WAVFormat
	{
		FORMAT_8_BITS,
		FORMAT_16_BITS,
		FORMAT_IMA_ADPCM,
		FORMAT_QOA,
	};

	enum WAVLoopMode
	{
		LOOP_DISABLED,
		LOOP_FORWARD,
		LOOP_PINGPONG,
		LOOP_BACKWARD,
	};

	// KIND_INTERACTIVE enums
	enum InteractiveMode
	{
		MODE_CLIPS,
		MODE_PLAYLIST,
		MODE_SYNCHRONIZED,
	};

	enum TransitionFromTime
	{
		TRANSITION_FROM_TIME_IMMEDIATE,
		TRANSITION_FROM_TIME_NEXT_BEAT,
		TRANSITION_FROM_TIME_NEXT_BAR,
		TRANSITION_FROM_TIME_END,
		TRANSITION_FROM_TIME_MAX,
	};

	enum TransitionToTime
	{
		TRANSITION_TO_TIME_SAME_POSITION,
		TRANSITION_TO_TIME_START,
		TRANSITION_TO_TIME_PREVIOUS_POSITION,
		TRANSITION_TO_TIME_MAX,
	};

	enum FadeMode
	{
		FADE_DISABLED,
		FADE_IN,
		FADE_OUT,
		FADE_CROSS,
		FADE_AUTOMATIC,
		FADE_MAX,
	};

	enum AutoAdvanceMode
	{
		AUTO_ADVANCE_DISABLED,
		AUTO_ADVANCE_ENABLED,
		AUTO_ADVANCE_RETURN_TO_HOLD,
	};

	enum
	{
		CLIP_ANY = -1,
		MAX_TAGGED_OFFSETS = 8,
	};

	/* Procedural ring-buffer or live microphone stream configuration (KIND_GENERATOR). */
	struct GeneratorData
	{
		SourceMode source_mode = SOURCE_BUFFER;
		GeneratorMixRate mix_rate_mode = MIX_RATE_CUSTOM;
		float mix_rate = 44100.0f;
		float buffer_len = 0.5f;
		HashSet<AudioStreamPlayback*> playbacks;
	};

	/* Polyphonic multi-voice mixer and weighted randomizer stream pool data (KIND_POLYPHONIC). */
	struct PolyphonicData
	{
		using PoolEntry = Pair<Ref<AudioStream>, float>;

		PolyphonicMode mode = MODE_POLYPHONIC;
		int polyphony = 32;
		AudioServer::PlaybackType playback_type = AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT;
		HashSet<AudioStreamPlayback*> playbacks;
		Vector<PoolEntry> audio_stream_pool;
		float random_pitch_scale = 1.0f;
		float random_volume_offset_db = 0.0f;
		Ref<AudioStream> last_playback;
		RandomizerPlaybackMode playback_mode = PLAYBACK_RANDOM_NO_REPEATS;
	};

	/* Raw PCM / IMA-ADPCM / QOA wave sample buffer and loop range data (KIND_WAV). */
	struct WAVData
	{
		WAVFormat format = FORMAT_8_BITS;
		WAVLoopMode loop_mode = LOOP_DISABLED;
		bool stereo = false;
		int64_t loop_begin = 0;
		int64_t loop_end = 0;
		uint32_t mix_rate = 44100;
		TightLocalVector<uint8_t, uint64_t> data;
	};

	/* Opaque MP3 / Ogg Vorbis compressed stream payload & beat metadata (KIND_MP3, KIND_OGG_VORBIS). */
	struct CompressedData;

	/* Opaque interactive clips, transitions, playlist & synchronized stream data (KIND_INTERACTIVE). */
	struct InteractiveData;

private:
	friend class AudioStreamPlayback;

	Kind kind = KIND_EMPTY;

	uint64_t tagged_frame = 0;
	uint64_t offset_count = 0;
	float tagged_offsets[MAX_TAGGED_OFFSETS] = {};

	GeneratorData* gen_data = nullptr;
	PolyphonicData* poly_data = nullptr;
	WAVData* wav_data = nullptr;
	CompressedData* comp_data = nullptr;
	InteractiveData* inter_data = nullptr;

	Ref<AudioStreamPlayback> _instance_playback_random();
	Ref<AudioStreamPlayback> _instance_playback_no_repeats();
	Ref<AudioStreamPlayback> _instance_playback_sequential();

	void _init_interactive_data();
	void _free_interactive_data();
	void _set_interactive_loop(bool p_loop);
	Ref<AudioStreamPlayback> _instantiate_interactive_playback();
	double _get_interactive_bpm() const;
	int _get_interactive_beat_count() const;
	int _get_interactive_bar_beats() const;
	bool _has_interactive_loop() const;
	double _get_interactive_length() const;

	void _init_compressed_data();
	void _free_compressed_data();
	Ref<AudioStreamPlayback> _instantiate_compressed_playback();
	void _set_mp3_data(const Vector<uint8_t>& p_data);
	Vector<uint8_t> _get_mp3_data() const;
	void _set_compressed_loop(bool p_enable);
	double _get_compressed_bpm() const;
	bool _has_compressed_loop() const;
	int _get_compressed_bar_beats() const;
	int _get_compressed_beat_count() const;
	double _get_compressed_length() const;

public:
	Kind get_kind() const { return kind; }

	Ref<AudioStreamPlayback> instantiate_playback();

	double get_bpm() const;
	bool has_loop() const;
	int get_bar_beats() const;
	int get_beat_count() const;

	double get_length() const;
	bool is_monophonic() const;
	String get_stream_name() const;

	void tag_used(float p_offset);
	uint64_t get_tagged_frame() const;
	uint32_t get_tagged_frame_count() const;
	float get_tagged_frame_offset(int p_index) const;

	bool can_be_sampled() const;
	Ref<AudioSample> generate_sample() const;
	bool is_meta_stream() const;

	// Shared / cross-kind setters & getters (WAV / Generator / MP3 / Ogg / Interactive)
	void set_mix_rate(float p_mix_rate);
	float get_mix_rate() const;
	void set_data(const Vector<uint8_t>& p_data);
	Vector<uint8_t> get_data() const;
	void set_loop(bool p_enable);

	// KIND_GENERATOR API
	void set_source_mode(SourceMode p_mode);
	SourceMode get_source_mode() const;
	float _get_target_rate() const;
	void set_mix_rate_mode(GeneratorMixRate p_mix_rate_mode);
	GeneratorMixRate get_mix_rate_mode() const;
	void set_buffer_length(float p_seconds);
	float get_buffer_length() const;

	// KIND_POLYPHONIC API
	void set_polyphonic_mode(PolyphonicMode p_mode);
	PolyphonicMode get_polyphonic_mode() const;
	void set_polyphony(int p_voices);
	int get_polyphony() const;
	void add_stream(int p_index, Ref<AudioStream> p_stream, float p_weight = 1.0f);
	void move_stream(int p_index_from, int p_index_to);
	void remove_stream(int p_index);
	void set_stream(int p_index, Ref<AudioStream> p_stream);
	Ref<AudioStream> get_stream(int p_index) const;
	void set_stream_probability_weight(int p_index, float p_weight);
	float get_stream_probability_weight(int p_index) const;
	void set_streams_count(int p_count);
	int get_streams_count() const;
	void set_random_pitch_semitones(float p_pitch_semitones);
	float get_random_pitch_semitones() const;
	void set_random_pitch(float p_pitch_scale);
	float get_random_pitch() const;
	void set_random_volume_offset_db(float p_volume_offset_db);
	float get_random_volume_offset_db() const;
	void set_playback_mode(RandomizerPlaybackMode p_playback_mode);
	RandomizerPlaybackMode get_playback_mode() const;

	// KIND_WAV API
	void set_format(WAVFormat p_format);
	WAVFormat get_format() const;
	void set_loop_mode(WAVLoopMode p_loop_mode);
	WAVLoopMode get_loop_mode() const;
	void set_loop_begin(int p_frame);
	int get_loop_begin() const;
	void set_loop_end(int p_frame);
	int get_loop_end() const;
	void set_stereo(bool p_enable);
	bool is_stereo() const;
	Error save_to_wav(const String& p_path);

	// KIND_MP3 / KIND_OGG_VORBIS API
	static Ref<AudioStream> load_mp3_from_buffer(const Vector<uint8_t>& p_stream_data);
	static Ref<AudioStream> load_mp3_from_file(const String& p_path);
	static Ref<AudioStream> load_ogg_vorbis_from_buffer(const Vector<uint8_t>& p_stream_data);
	static Ref<AudioStream> load_ogg_vorbis_from_file(const String& p_path);
	void set_loop_offset(double p_seconds);
	double get_loop_offset() const;
	void set_bpm(double p_bpm);
	void set_beat_count(int p_beat_count);
	void set_bar_beats(int p_bar_beats);
	void set_packet_sequence(Ref<OggPacketSequence> p_packet_sequence);
	Ref<OggPacketSequence> get_packet_sequence() const;

	// KIND_INTERACTIVE API
	void set_interactive_mode(InteractiveMode p_mode);
	InteractiveMode get_interactive_mode() const;
	void set_clip_count(int p_count);
	int get_clip_count() const;
	void set_initial_clip(int p_clip);
	int get_initial_clip() const;
	void set_clip_name(int p_clip, const String& p_name);
	String get_clip_name(int p_clip) const;
	void set_clip_stream(int p_clip, const Ref<AudioStream>& p_stream);
	Ref<AudioStream> get_clip_stream(int p_clip) const;
	void set_clip_auto_advance(int p_clip, AutoAdvanceMode p_mode);
	AutoAdvanceMode get_clip_auto_advance(int p_clip) const;
	void set_clip_auto_advance_next_clip(int p_clip, int p_index);
	int get_clip_auto_advance_next_clip(int p_clip) const;
	void add_transition(int p_from_clip, int p_to_clip, TransitionFromTime p_from_time,
		TransitionToTime p_to_time, FadeMode p_fade_mode, float p_fade_beats,
		bool p_use_filler_flip = false, int p_filler_clip = -1, bool p_hold_previous = false);
	TransitionFromTime get_transition_from_time(int p_from_clip, int p_to_clip) const;
	TransitionToTime get_transition_to_time(int p_from_clip, int p_to_clip) const;
	FadeMode get_transition_fade_mode(int p_from_clip, int p_to_clip) const;
	float get_transition_fade_beats(int p_from_clip, int p_to_clip) const;
	bool is_transition_using_filler_clip(int p_from_clip, int p_to_clip) const;
	int get_transition_filler_clip(int p_from_clip, int p_to_clip) const;
	bool is_transition_holding_previous(int p_from_clip, int p_to_clip) const;
	bool has_transition(int p_from_clip, int p_to_clip) const;
	void erase_transition(int p_from_clip, int p_to_clip);
	PackedInt32Array get_transition_list() const;
	void set_stream_count(int p_count);
	int get_stream_count() const;
	void set_fade_time(float p_time);
	float get_fade_time() const;
	void set_shuffle(bool p_shuffle);
	bool get_shuffle() const;
	void set_list_stream(int p_stream_index, Ref<AudioStream> p_stream);
	Ref<AudioStream> get_list_stream(int p_stream_index) const;
	void set_sync_stream(int p_stream_index, Ref<AudioStream> p_stream);
	Ref<AudioStream> get_sync_stream(int p_stream_index) const;
	void set_sync_stream_volume(int p_stream_index, float p_db);
	float get_sync_stream_volume(int p_stream_index) const;
#ifdef TOOLS_ENABLED
	String _get_streams_hint() const;
#endif

	static void _compress_ima_adpcm(const Vector<float>& p_data, Vector<uint8_t>& r_dst_data)
	{
		static const int16_t _ima_adpcm_step_table[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19,
			21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
			157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724,
			796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
			3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487,
			12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

		static const int8_t _ima_adpcm_index_table[16] = {
			-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

		int datalen = p_data.size();
		int datamax = datalen;
		if (datalen & 1) {
			datalen++;
		}

		r_dst_data.resize(datalen / 2 + 4);
		uint8_t* w = r_dst_data.ptrw();

		int i, step_idx = 0, prev = 0;
		uint8_t* out = w;
		const float* in = p_data.ptr();

		*(out++) = 0;
		*(out++) = 0;
		*(out++) = 0;
		*(out++) = 0;

		for (i = 0; i < datalen; i++) {
			int step, diff, vpdiff, mask;
			uint8_t nibble;
			int16_t xm_sample = (i >= datamax) ? 0 : CLAMP(in[i] * 32767.0, -32768, 32767);

			diff = (int)xm_sample - prev;
			nibble = 0;
			step = _ima_adpcm_step_table[step_idx];
			vpdiff = step >> 3;
			if (diff < 0) {
				nibble = 8;
				diff = -diff;
			}
			mask = 4;
			while (mask) {
				if (diff >= step) {
					nibble |= mask;
					diff -= step;
					vpdiff += step;
				}
				step >>= 1;
				mask >>= 1;
			}

			if (nibble & 8) {
				prev -= vpdiff;
			} else {
				prev += vpdiff;
			}
			prev = CLAMP(prev, -32768, 32767);
			step_idx = CLAMP(step_idx + _ima_adpcm_index_table[nibble], 0, 88);

			if (i & 1) {
				*out |= nibble << 4;
				out++;
			} else {
				*out = nibble;
			}
		}
	}

	static void _compress_qoa(
		const Vector<float>& p_data, Vector<uint8_t>& dst_data, qoa_desc* p_desc)
	{
		uint32_t frames_len = (p_desc->samples + QOA_FRAME_LEN - 1) / QOA_FRAME_LEN *
							  (QOA_LMS_LEN * 4 * p_desc->channels + 8);
		uint32_t slices_len =
			(p_desc->samples + QOA_SLICE_LEN - 1) / QOA_SLICE_LEN * 8 * p_desc->channels;
		dst_data.resize(8 + frames_len + slices_len);

		for (uint32_t c = 0; c < p_desc->channels; c++) {
			memset(p_desc->lms[c].history, 0, sizeof(p_desc->lms[c].history));
			memset(p_desc->lms[c].weights, 0, sizeof(p_desc->lms[c].weights));
			p_desc->lms[c].weights[2] = -(1 << 13);
			p_desc->lms[c].weights[3] = (1 << 14);
		}

		TightLocalVector<int16_t> data16;
		data16.resize(QOA_FRAME_LEN * p_desc->channels);

		uint8_t* dst_ptr = dst_data.ptrw();
		dst_ptr += qoa_encode_header(p_desc, dst_data.ptrw());

		uint32_t frame_len = QOA_FRAME_LEN;
		for (uint32_t s = 0; s < p_desc->samples; s += frame_len) {
			frame_len = MIN(frame_len, p_desc->samples - s);
			for (uint32_t i = 0; i < frame_len * p_desc->channels; i++) {
				data16[i] = CLAMP(p_data[s * p_desc->channels + i] * 32767.0, -32768, 32767);
			}
			dst_ptr += qoa_encode_frame(data16.ptr(), p_desc, frame_len, dst_ptr);
		}
	}

	explicit AudioStream(Kind p_kind = KIND_EMPTY);
	~AudioStream();
};

/**
 * Tagged audio stream playback state for active stream instances.
 */
class AudioStreamPlayback final
{
	VOLTAIRE_REFCOUNT_BODY(AudioStreamPlayback)

public:
	enum Kind
	{
		KIND_EMPTY,
		KIND_GENERATOR,
		KIND_POLYPHONIC,
		KIND_WAV,
		KIND_COMPRESSED,
		KIND_INTERACTIVE,
	};

	typedef int64_t PolyphonicID;

	enum
	{
		INVALID_ID = -1,
		FP_BITS = 16, // fixed-point fraction bits used for cubic resampling
		FP_LEN = (1 << FP_BITS),
		FP_MASK = FP_LEN - 1,
		INTERNAL_BUFFER_LEN = 128,
		CUBIC_INTERP_HISTORY = 4,
	};

	/* Procedural ring-buffer & microphone playback state (KIND_GENERATOR). */
	struct GeneratorState
	{
		Ref<AudioStream> generator;
		RingBuffer<AudioFrame> buffer;
		int skips = 0;
		bool active = false;
		bool using_microphone = false;
		float mixed = 0.0f;
		unsigned int input_ofs = 0;
	};

	/* Single active voice slot inside a polyphonic mixer (KIND_POLYPHONIC). */
	struct PolyphonicVoice
	{
		SafeFlag active;
		SafeFlag pending_play;
		SafeFlag finish_request;
		float play_offset = 0.0f;
		float pitch_scale = 1.0f;
		Ref<AudioStream> stream;
		Ref<AudioStreamPlayback> stream_playback;
		float prev_volume_db = 0.0f;
		float volume_db = 0.0f;
		uint32_t id = 0;

		PolyphonicVoice() : active(false), pending_play(false), finish_request(false) {}
	};

	/* Polyphonic multi-voice mixer & randomizer playback state (KIND_POLYPHONIC). */
	struct PolyphonicState
	{
		AudioStream::PolyphonicMode mode = AudioStream::MODE_POLYPHONIC;
		Ref<AudioStream> parent_stream;
		LocalVector<PolyphonicVoice> streams;
		AudioFrame mix_buffer[INTERNAL_BUFFER_LEN];
		bool active = false;
		uint32_t id_counter = 1;
		Ref<AudioStreamPlayback> randomizer_playback;
		Ref<AudioStreamPlayback> randomizer_playing;
		float pitch_scale = 1.0f;
		float volume_scale = 1.0f;
	};

	/* Raw PCM / IMA-ADPCM / QOA wave sample decoder state (KIND_WAV). */
	struct WAVState
	{
		int16_t ima_step_index[2] = {};
		int32_t ima_predictor[2] = {};
		int16_t ima_loop_step_index[2] = {};
		int32_t ima_loop_predictor[2] = {};
		int32_t ima_last_nibble[2] = {};
		int32_t ima_loop_pos[2] = {};
		int32_t ima_window_ofs[2] = {};
		qoa_desc qoa_desc_val = {};
		uint64_t qoa_data_ofs = 0;
		uint32_t qoa_frame_len = 0;
		TightLocalVector<int16_t> qoa_dec;
		int64_t offset = 0;
		int8_t sign = 1;
		bool active = false;
		Ref<AudioStream> base;
	};

	/* Opaque MP3 / Ogg Vorbis streaming decoder state (KIND_COMPRESSED). */
	struct CompressedState;

	/* Opaque interactive clips, playlist & synchronized mixer state (KIND_INTERACTIVE). */
	struct InteractiveState;

private:
	friend class AudioStream;

	Kind kind = KIND_EMPTY;

	// Cubic resampler buffer state (used by KIND_GENERATOR, KIND_WAV, KIND_COMPRESSED)
	AudioFrame internal_buffer[INTERNAL_BUFFER_LEN + CUBIC_INTERP_HISTORY];
	unsigned int internal_buffer_end = (unsigned int)-1;
	uint64_t mix_offset = 0;

	// Hardware sample playback association
	bool _is_sample = false;
	Ref<AudioSamplePlayback> sample_playback;

	GeneratorState* gen_state = nullptr;
	PolyphonicState* poly_state = nullptr;
	WAVState* wav_state = nullptr;
	CompressedState* comp_state = nullptr;
	InteractiveState* inter_state = nullptr;

	void begin_resample();
	int _mix_resampled(AudioFrame* p_buffer, float p_rate_scale, int p_frames);
	int _mix_internal(AudioFrame* p_buffer, int p_frames);
	int _mix_wav_internal(AudioFrame* p_buffer, int p_frames);
	void _start_wav(double p_from_pos);
	void _seek_wav(double p_time);

	template <typename Depth, bool is_stereo, bool is_ima_adpcm, bool is_qoa>
	void _decode_wav_samples(const Depth* p_src, AudioFrame* p_dst, int64_t& p_offset,
		int8_t& p_increment, uint32_t p_amount);

	PolyphonicVoice* _find_polyphonic_stream(int64_t p_id);
	const PolyphonicVoice* _find_polyphonic_stream(int64_t p_id) const;

	void _init_compressed_state();
	void _free_compressed_state();
	int _mix_compressed_internal(AudioFrame* p_buffer, int p_frames);
	float _get_compressed_sampling_rate() const;
	void _start_compressed(double p_from_pos);
	void _stop_compressed();
	bool _is_compressed_playing() const;
	int _get_compressed_loop_count() const;
	double _get_compressed_playback_position() const;
	void _seek_compressed(double p_time);
	void _tag_compressed_streams();

	void _init_interactive_state();
	void _free_interactive_state();
	void _update_interactive_playback_instances();
	void _start_interactive(double p_from_pos);
	void _stop_interactive();
	void _seek_interactive(double p_time);
	int _mix_interactive(AudioFrame* p_buffer, float p_rate_scale, int p_frames);
	void _tag_interactive_streams();
	int _get_interactive_loop_count() const;
	double _get_interactive_playback_position() const;
	bool _is_interactive_playing() const;

protected:
	PackedVector2Array _mix_audio_bind(float p_rate_scale, int p_frames);

public:
	Kind get_kind() const { return kind; }

	void start(double p_from_pos = 0.0);
	void stop();
	bool is_playing() const;

	int get_loop_count() const;

	double get_playback_position() const;
	void seek(double p_time);

	void tag_used_streams();

	int mix(AudioFrame* p_buffer, float p_rate_scale, int p_frames);
	float get_stream_sampling_rate() const;

	void set_is_sample(bool p_is_sample) { _is_sample = p_is_sample; }
	bool get_is_sample() const { return _is_sample; }
	Ref<AudioSamplePlayback> get_sample_playback() const { return sample_playback; }
	void set_sample_playback(const Ref<AudioSamplePlayback>& p_playback);

	Vector<AudioFrame> mix_audio(float p_rate_scale, int p_frames);
	void start_playback(double p_from_pos = 0.0);
	void stop_playback();
	void seek_playback(double p_time);

	// KIND_GENERATOR playback API
	bool push_frame(const Vector2& p_frame);
	bool can_push_buffer(int p_frames) const;
	bool push_buffer(const PackedVector2Array& p_frames);
	int get_frames_available() const;
	int get_skips() const;
	void clear_buffer();

	// KIND_POLYPHONIC playback API
	PolyphonicID play_stream(const Ref<AudioStream>& p_stream, float p_from_offset = 0.0f,
		float p_volume_db = 0.0f, float p_pitch_scale = 1.0f,
		AudioServer::PlaybackType p_playback_type =
			AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT,
		const String& p_bus = "Master");
	void set_stream_volume(PolyphonicID p_stream_id, float p_volume_db);
	void set_stream_pitch_scale(PolyphonicID p_stream_id, float p_pitch_scale);
	bool is_stream_playing(PolyphonicID p_stream_id) const;
	void stop_stream(PolyphonicID p_stream_id);

	// KIND_INTERACTIVE playback API
	void switch_to_clip_by_name(const String& p_name);
	void switch_to_clip(int p_index);
	int get_current_clip_index() const;

	explicit AudioStreamPlayback(Kind p_kind = KIND_EMPTY);
	~AudioStreamPlayback();
};

#include "servers/display/text_texture_theme.hh"

#include "servers/rendering/rendering_server_types.hh"
#include "servers/rendering/rendering_scene_cull.hh"
#include "servers/rendering/rendering_materials_rd.hh"
#if !defined(VOLTAIRE_GAME_MODULE) && defined(VOLTAIRE_BACKEND_DRIVERS)
#include "servers/rendering/rendering_rd_storage.hh"
#include "servers/rendering/rendering_forward_rd.hh"
#include "servers/rendering/rendering_backends.hh"
#include "servers/rendering/platform_os_drivers.hh"
#endif

#endif // SERVERS_DISPLAY_SERVER_H


#ifdef WANT_OPENXR_PLATFORM_INC
#undef WANT_OPENXR_PLATFORM_INC
#ifndef OPENXR_PLATFORM_INC_EMITTED
#define OPENXR_PLATFORM_INC_EMITTED
// In various places we need to include platform definitions but we can't
// include these in our normal header files as we'll end up with issues.

// IWYU pragma: begin_keep

#ifdef VULKAN_ENABLED
#endif

#ifdef X11_ENABLED
#define Window OpenXRX11Window
#define Font OpenXRX11Font
#define Time OpenXRX11Time
#endif

#ifdef VULKAN_ENABLED
#define XR_USE_GRAPHICS_API_VULKAN
#endif // VULKAN_ENABLED

#ifdef METAL_ENABLED
#define XR_USE_GRAPHICS_API_METAL
#endif // METAL_ENABLED

#if defined(GLES3_ENABLED) && !defined(MACOS_ENABLED)
#ifdef ANDROID_ENABLED
#define XR_USE_GRAPHICS_API_OPENGL_ES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES3/gl3ext.h>
#else
#define XR_USE_GRAPHICS_API_OPENGL
#endif // ANDROID_ENABLED
#if defined(LINUXBSD_ENABLED) && defined(EGL_ENABLED)
#ifdef GLAD_ENABLED
#include <thirdparty/glad/glad/egl.h>
#else
#include <EGL/egl.h>
#endif // GLAD_ENABLED
#endif // defined(LINUXBSD_ENABLED) && defined(EGL_ENABLED)
#ifdef X11_ENABLED
#define GL_GLEXT_PROTOTYPES 1
#define GL3_PROTOTYPES 1
#include <thirdparty/glad/glad/gl.h>
#include <thirdparty/glad/glad/glx.h>
#endif // X11_ENABLED
#endif // defined(GLES3_ENABLED) && !defined(MACOS_ENABLED)

#ifdef D3D12_ENABLED
#define XR_USE_GRAPHICS_API_D3D12
#endif // D3D12_ENABLED

#ifdef X11_ENABLED
#include <X11/Xlib.h>
#endif // X11_ENABLED

#ifdef WINDOWS_ENABLED
#define COM_NO_WINDOWS_H
#include <objbase.h>
#include <unknwn.h> // codespell:ignore unknwn
#endif // WINDOWS_ENABLED

#ifdef ANDROID_ENABLED
// The jobject type from jni.h is used by openxr_platform.h on Android.
#include <jni.h>
#endif // ANDROID_ENABLED

// Include platform dependent structs.
#include <openxr/openxr_platform.h>

#ifdef X11_ENABLED
#undef Time
#undef Font
#undef Window
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef None
#undef None
#endif
#ifdef Status
#undef Status
#endif
#ifdef Bool
#undef Bool
#endif
#ifdef True
#undef True
#endif
#ifdef False
#undef False
#endif
#ifdef Always
#undef Always
#endif
#endif // X11_ENABLED

// IWYU pragma: end_keep


#if defined(D3D12_ENABLED)
#ifdef D3D12_ENABLED

#include "core/string/ustring.hh"

// Always include this as late as possible.

class OpenXRD3D12Extension final
{
public:

	static HashMap<String, bool*> get_requested_extensions(XrVersion p_version);

	static void on_instance_created(const XrInstance p_instance);
	static void* set_session_create_and_get_next_pointer(void* p_next_pointer);

	static D3D_FEATURE_LEVEL get_feature_level();
	static LUID get_adapter_luid();
	static void set_device(ID3D12Device* p_device);
	static void set_command_queue(ID3D12CommandQueue* p_queue);
	static void cleanup_device();

	static void get_usable_swapchain_formats(Vector<int64_t>& p_usable_swap_chains);
	static void get_usable_depth_formats(Vector<int64_t>& p_usable_swap_chains);
	static String get_swapchain_format_name(int64_t p_swapchain_format);
	static bool get_swapchain_image_data(XrSwapchain p_swapchain, int64_t p_swapchain_format,
		uint32_t p_width, uint32_t p_height, uint32_t p_sample_count, uint32_t p_array_size,
		void** r_swapchain_graphics_data);
	static void cleanup_swapchain_graphics_data(void** p_swapchain_graphics_data);
	static bool create_projection_fov(
		const XrFovf p_fov, double p_z_near, double p_z_far, Projection& r_camera_matrix);
	static RID get_texture(void* p_swapchain_graphics_data, int p_image_index);
	static RID get_density_map(void* p_swapchain_graphics_data, int p_image_index)
	{
		return RID();
	}

private:

	static XrGraphicsBindingD3D12KHR graphics_binding_d3d12;

	using SwapchainGraphicsData = OpenXRSwapchainGraphicsData;

	EXT_PROTO_XRRESULT_FUNC3(xrGetD3D12GraphicsRequirementsKHR, (XrInstance), p_instance, (XrSystemId), p_system_id, (XrGraphicsRequirementsD3D12KHR *), p_graphics_requirements)
	EXT_PROTO_XRRESULT_FUNC4(xrEnumerateSwapchainImages, (XrSwapchain), p_swapchain, (uint32_t), p_image_capacity_input, (uint32_t *), p_image_count_output, (XrSwapchainImageBaseHeader *), p_images)

public:
	using Data = Pair<Microsoft::WRL::ComPtr<ID3D12Device>, Microsoft::WRL::ComPtr<ID3D12CommandQueue>>;

	static inline Data* data = nullptr;

	static void initialize();
	static void finalize();
	_FORCE_INLINE_ static bool is_initialized() { return data != nullptr; }

	OpenXRD3D12Extension() = delete;
	OpenXRD3D12Extension(const OpenXRD3D12Extension&) = delete;
	OpenXRD3D12Extension& operator=(const OpenXRD3D12Extension&) = delete;
	~OpenXRD3D12Extension() = delete;
};

#endif // D3D12_ENABLED
#endif // defined(D3D12_ENABLED)

#endif // OPENXR_PLATFORM_INC_EMITTED
#endif // WANT_OPENXR_PLATFORM_INC

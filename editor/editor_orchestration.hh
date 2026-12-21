/**************************************************************************/
/*  editor_orchestration.hh                                               */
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
#ifndef EDITOR_ORCHESTRATION_HH
#define EDITOR_ORCHESTRATION_HH

#include "scene/main/scene_tree.hh"
#include "gameplay/project_build_utils.hh"
#include "gameplay/gameplay_runtime.hh"
#include "editor/editor_data_importers.hh"
#include "editor/editor_ui_widgets.hh"
#include "editor/editor_source_utils.hh"
#include "editor/editor_tools_modals.hh"

#if defined(TOOLS_ENABLED) && !defined(VOLTAIRE_GAME_MODULE)

namespace ProjectManager
{
	inline constexpr int DEFAULT_WINDOW_WIDTH = 1152;
	inline constexpr int DEFAULT_WINDOW_HEIGHT = 648;
	bool is_initialized();
	void initialize(RID p_viewport_rid, Size2i p_size);
	void poll();
	void finalize();
} // namespace ProjectManager

namespace EditorUI
{
	bool is_initialized();
	bool is_playing_live();
	void initialize(RID p_viewport_rid, Size2i p_size, const String& p_project_path,
		const String& p_project_name, bool p_start_playing = false);
	void poll(double p_delta = 0.016);
	void stop_play();
	void finalize();
	void add_log(const String& p_msg);
} // namespace EditorUI

#elif !defined(TOOLS_ENABLED)

namespace ProjectManager
{
	inline bool is_initialized() { return false; }
	inline void initialize(RID, Size2i) {}
	inline void poll() {}
	inline void finalize() {}
} // namespace ProjectManager

#endif // defined(TOOLS_ENABLED) && !defined(VOLTAIRE_GAME_MODULE)

#endif // EDITOR_ORCHESTRATION_HH

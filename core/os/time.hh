/**************************************************************************/
/*  time.hh                                                               */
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
#ifndef CORE_OS_TIME_HH
#define CORE_OS_TIME_HH

#include "core/typedefs.hh"
#include "core/string/ustring.hh"

// Kept separate from core/os/os.hh so X11 platform translation units can include
// <X11/X.h> (which defines `typedef unsigned long Time;`) without symbol conflicts.
class Time final
{
public:
	static String get_datetime_string_from_unix_time(
		int64_t p_unix_time_val, bool p_use_space = false);
	static String get_date_string_from_unix_time(int64_t p_unix_time_val);
	static String get_time_string_from_unix_time(int64_t p_unix_time_val);
	static int64_t get_unix_time_from_datetime_string(const String& p_datetime);
	static String get_offset_string_from_offset_minutes(int64_t p_offset_minutes);

	static String get_datetime_string_from_system(bool p_utc = false, bool p_use_space = false);
	static String get_date_string_from_system(bool p_utc = false);
	static String get_time_string_from_system(bool p_utc = false);
	static double get_unix_time_from_system();
	static uint64_t get_ticks_msec();
	static uint64_t get_ticks_usec();

	Time() = delete;
	Time(const Time&) = delete;
	Time& operator=(const Time&) = delete;
	~Time() = delete;
};

#endif // CORE_OS_TIME_HH

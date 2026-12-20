/**************************************************************************/
/*  unix_audio_image_drivers.cc                                           */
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

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "core/version_generated.gen.h"
#include "core/os/os.hh"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/io/file_access.hh"
#include "core/io/resource_io.hh"
#include "core/io/net_socket.hh"
#include "core/io/ip.hh"
#include "servers/display/display_server.hh"
#include "drivers/unix_and_audio_drivers.hh"

// ---------------------------------------------------------------------------
// Unix OS Core (OS_Unix)
// ---------------------------------------------------------------------------

#if defined(UNIX_ENABLED)

#ifdef UNIX_ENABLED

void init_thread_posix();

#ifndef UNIX_SOCKET_UNAVAILABLE
#if defined(UNIX_ENABLED) && !defined(UNIX_SOCKET_UNAVAILABLE)

void _ip_unix_resolve_hostname(
	List<IPAddress>& r_addresses, const String& p_hostname, IP::Type p_type = IP::TYPE_ANY);
void _ip_unix_get_local_interfaces(HashMap<String, IP::Interface_Info>* r_interfaces);

#endif // UNIX_ENABLED
#endif

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <mach/host_info.h>
#include <mach/mach.h>
#include <mach/mach_host.h>
#include <mach/mach_time.h>
#include <sys/sysctl.h>
#endif

#if defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
#include <sys/param.h>
#include <sys/sysctl.h>
#endif

#if defined(__FreeBSD__)
#include <kvm.h>
#endif

#if defined(__OpenBSD__)
#include <sys/swap.h>
#include <uvm/uvmexp.h>
#endif

#if defined(__NetBSD__)
#include <uvm/uvm_extern.h>
#endif

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <dlfcn.h>
#include <poll.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef RTLD_DEEPBIND
#define RTLD_DEEPBIND 0
#endif

#ifndef ASAN_ENABLED
#define GODOT_DLOPEN_MODE RTLD_NOW | RTLD_DEEPBIND
#else
#define GODOT_DLOPEN_MODE RTLD_NOW
#endif

#if defined(MACOS_ENABLED) || (defined(__ANDROID_API__) && __ANDROID_API__ >= 28)
// Random location for getentropy. Fitting.
#include <sys/random.h>
#define UNIX_GET_ENTROPY
#elif defined(__FreeBSD__) || defined(__OpenBSD__) ||                                              \
	(defined(__GLIBC_MINOR__) && (__GLIBC__ == 2 && __GLIBC_MINOR__ >= 26))
// In <unistd.h>.
// One day... (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 700)
// https://publications.opengroup.org/standards/unix/c211
#define UNIX_GET_ENTROPY
#endif

#if !defined(UNIX_GET_ENTROPY) && !defined(NO_URANDOM)
#include <fcntl.h>
#endif

/// Clock Setup function (used by get_ticks_usec)
static uint64_t _clock_start = 0;
#if defined(__APPLE__)
static double _clock_scale = 0;

static void _setup_clock()
{
	mach_timebase_info_data_t info;
	kern_return_t ret = mach_timebase_info(&info);
	ERR_FAIL_COND_MSG(ret != 0, "OS CLOCK IS NOT WORKING!");
	_clock_scale = ((double)info.numer / (double)info.denom) / 1000.0;
	_clock_start = mach_absolute_time() * _clock_scale;
}
#else
#if defined(CLOCK_MONOTONIC_RAW) && !defined(WEB_ENABLED) // This is a better clock on Linux.
#define GODOT_CLOCK CLOCK_MONOTONIC_RAW
#else
#define GODOT_CLOCK CLOCK_MONOTONIC
#endif
static void _setup_clock()
{
	struct timespec tv_now = {0, 0};
	ERR_FAIL_COND_MSG(clock_gettime(GODOT_CLOCK, &tv_now) != 0, "OS CLOCK IS NOT WORKING!");
	_clock_start = ((uint64_t)tv_now.tv_nsec / 1000L) + (uint64_t)tv_now.tv_sec * 1000000L;
}
#endif

struct sigaction old_action;

static void handle_interrupt(int sig)
{
	// Ensure we call the old action if it was configured.
	if (old_action.sa_handler && old_action.sa_handler != SIG_IGN &&
		old_action.sa_handler != SIG_DFL) {
		old_action.sa_handler(sig);
	}
}

void OS_Unix::initialize_debugging()
{
	struct sigaction action;
	memset(&action, 0, sizeof(action));
	action.sa_handler = handle_interrupt;
	sigaction(SIGINT, &action, &old_action);
}

int OS_Unix::unix_initialize_audio(int p_audio_driver) { return 0; }

void OS_Unix::initialize_core()
{
#ifdef THREADS_ENABLED
	init_thread_posix();
#endif

	FileAccess::make_default<FileAccessUnix>(FileAccess::ACCESS_RESOURCES);
	FileAccess::make_default<FileAccessUnix>(FileAccess::ACCESS_USERDATA);
	FileAccess::make_default<FileAccessUnix>(FileAccess::ACCESS_FILESYSTEM);
	FileAccess::make_default<FileAccessPipe>(FileAccess::ACCESS_PIPE);
	DirAccess::make_default<DirAccessUnix>(DirAccess::ACCESS_RESOURCES);
	DirAccess::make_default<DirAccessUnix>(DirAccess::ACCESS_USERDATA);
	DirAccess::make_default<DirAccessUnix>(DirAccess::ACCESS_FILESYSTEM);

#ifndef UNIX_SOCKET_UNAVAILABLE
	NetSocketUnix::make_default();
	IP::bind(&_ip_unix_resolve_hostname, &_ip_unix_get_local_interfaces);
#endif
	process_map = memnew((HashMap<ProcessID, ProcessInfo>));

	_setup_clock();
}

void OS_Unix::finalize_core()
{
    if (process_map) {
        memdelete(process_map);
        process_map = nullptr;
    }
#ifndef UNIX_SOCKET_UNAVAILABLE
	IP::finalize();
	IP::reset_backend();
	NetSocketUnix::cleanup();
#endif
}

Vector<String> OS_Unix::get_video_adapter_driver_info() { return Vector<String>(); }

String OS_Unix::get_stdin_string(int64_t p_buffer_size)
{
	Vector<uint8_t> data;
	data.resize(p_buffer_size);
	if (fgets((char*)data.ptrw(), data.size(), stdin)) {
		return String::utf8((char*)data.ptr()).replace("\r\n", "\n").rstrip("\n");
	}
	return String();
}

PackedByteArray OS_Unix::get_stdin_buffer(int64_t p_buffer_size)
{
	Vector<uint8_t> data;
	data.resize(p_buffer_size);
	size_t sz = fread((void*)data.ptrw(), 1, data.size(), stdin);
	if (sz > 0) {
		data.resize(sz);
		return data;
	}
	return PackedByteArray();
}

OS::StdHandleType OS_Unix::get_stdin_type()
{
	int h = fileno(stdin);
	if (h == -1) {
		return OS::STD_HANDLE_INVALID;
	}

	if (isatty(h)) {
		return OS::STD_HANDLE_CONSOLE;
	}
	struct stat statbuf;
	if (fstat(h, &statbuf) < 0) {
		return OS::STD_HANDLE_UNKNOWN;
	}
	if (S_ISFIFO(statbuf.st_mode)) {
		return OS::STD_HANDLE_PIPE;
	}
	else if (S_ISREG(statbuf.st_mode) || S_ISLNK(statbuf.st_mode)) {
		return OS::STD_HANDLE_FILE;
	}
	return OS::STD_HANDLE_UNKNOWN;
}

OS::StdHandleType OS_Unix::get_stdout_type()
{
	int h = fileno(stdout);
	if (h == -1) {
		return OS::STD_HANDLE_INVALID;
	}

	if (isatty(h)) {
		return OS::STD_HANDLE_CONSOLE;
	}
	struct stat statbuf;
	if (fstat(h, &statbuf) < 0) {
		return OS::STD_HANDLE_UNKNOWN;
	}
	if (S_ISFIFO(statbuf.st_mode)) {
		return OS::STD_HANDLE_PIPE;
	}
	else if (S_ISREG(statbuf.st_mode) || S_ISLNK(statbuf.st_mode)) {
		return OS::STD_HANDLE_FILE;
	}
	return OS::STD_HANDLE_UNKNOWN;
}

OS::StdHandleType OS_Unix::get_stderr_type()
{
	int h = fileno(stderr);
	if (h == -1) {
		return OS::STD_HANDLE_INVALID;
	}

	if (isatty(h)) {
		return OS::STD_HANDLE_CONSOLE;
	}
	struct stat statbuf;
	if (fstat(h, &statbuf) < 0) {
		return OS::STD_HANDLE_UNKNOWN;
	}
	if (S_ISFIFO(statbuf.st_mode)) {
		return OS::STD_HANDLE_PIPE;
	}
	else if (S_ISREG(statbuf.st_mode) || S_ISLNK(statbuf.st_mode)) {
		return OS::STD_HANDLE_FILE;
	}
	return OS::STD_HANDLE_UNKNOWN;
}

Error OS_Unix::get_entropy(uint8_t* r_buffer, int p_bytes)
{
#if defined(UNIX_GET_ENTROPY)
	int left = p_bytes;
	int ofs = 0;
	do {
		int chunk = MIN(left, 256);
		ERR_FAIL_COND_V(getentropy(r_buffer + ofs, chunk), FAILED);
		left -= chunk;
		ofs += chunk;
	} while (left > 0);
// Define this yourself if you don't want to fall back to /dev/urandom.
#elif !defined(NO_URANDOM)
	int r = open("/dev/urandom", O_RDONLY);
	ERR_FAIL_COND_V(r < 0, FAILED);
	int left = p_bytes;
	do {
		ssize_t ret = read(r, r_buffer, p_bytes);
		ERR_FAIL_COND_V(ret <= 0, FAILED);
		left -= ret;
	} while (left > 0);
#else
	return ERR_UNAVAILABLE;
#endif
	return OK;
}

String OS_Unix::get_name() { return "Unix"; }

String OS_Unix::get_distribution_name() { return ""; }

String OS_Unix::get_version() { return ""; }

String OS_Unix::get_temp_path() { return "/tmp"; }

double OS_Unix::get_unix_time()
{
	struct timeval tv_now;
	gettimeofday(&tv_now, nullptr);
	return (double)tv_now.tv_sec + double(tv_now.tv_usec) / 1000000;
}

OS::DateTime OS_Unix::get_datetime(bool p_utc)
{
	time_t t = time(nullptr);
	struct tm lt;
	if (p_utc) {
		gmtime_r(&t, &lt);
	}
	else {
		localtime_r(&t, &lt);
	}
	OS::DateTime ret;
	ret.year = 1900 + lt.tm_year;
	ret.month = (Month)(lt.tm_mon + 1);
	ret.day = (uint8_t)lt.tm_mday;
	ret.weekday = (Weekday)lt.tm_wday;
	ret.hour = (uint8_t)lt.tm_hour;
	ret.minute = (uint8_t)lt.tm_min;
	ret.second = (uint8_t)lt.tm_sec;
	ret.dst = (bool)lt.tm_isdst;

	return ret;
}

OS::TimeZoneInfo OS_Unix::get_time_zone_info()
{
	time_t t = time(nullptr);
	struct tm lt;
	localtime_r(&t, &lt);
	char name[16];
	strftime(name, 16, "%Z", &lt);
	name[15] = 0;
	OS::TimeZoneInfo ret;
	ret.second = name;

	char bias_buf[16];
	strftime(bias_buf, 16, "%z", &lt);
	int bias;
	bias_buf[15] = 0;
	sscanf(bias_buf, "%d", &bias);

	// convert from ISO 8601 (1 minute=1, 1 hour=100) to minutes
	int hour = (int)bias / 100;
	int minutes = bias % 100;
	if (bias < 0) {
		ret.first = hour * 60 - minutes;
	}
	else {
		ret.first = hour * 60 + minutes;
	}

	return ret;
}

void OS_Unix::delay_usec(uint32_t p_usec)
{
	struct timespec requested = {
		static_cast<time_t>(p_usec / 1000000), (static_cast<long>(p_usec) % 1000000) * 1000};
	struct timespec remaining;
	while (nanosleep(&requested, &remaining) == -1 && errno == EINTR) {
		requested.tv_sec = remaining.tv_sec;
		requested.tv_nsec = remaining.tv_nsec;
	}
}

uint64_t OS_Unix::get_ticks_usec()
{
#if defined(__APPLE__)
	uint64_t longtime = mach_absolute_time() * _clock_scale;
#else
	// Unchecked return. Static analyzers might complain.
	// If _setup_clock() succeeded, we assume clock_gettime() works.
	struct timespec tv_now = {0, 0};
	clock_gettime(GODOT_CLOCK, &tv_now);
	uint64_t longtime = ((uint64_t)tv_now.tv_nsec / 1000L) + (uint64_t)tv_now.tv_sec * 1000000L;
#endif
	longtime -= _clock_start;

	return longtime;
}

#if !defined(__GLIBC__) && !defined(WEB_ENABLED)
void OS_Unix::_load_iconv()
{
#if defined(MACOS_ENABLED) || defined(IOS_ENABLED)
	String iconv_lib_aliases[] = {"/usr/lib/libiconv.2.dylib"};
	String iconv_func_aliases[] = {"iconv"};
	String charset_lib_aliases[] = {"/usr/lib/libcharset.1.dylib"};
#else
	String iconv_lib_aliases[] = {"", "libiconv.2.so", "libiconv.so"};
	String iconv_func_aliases[] = {"libiconv", "iconv", "bsd_iconv", "rpl_iconv"};
	String charset_lib_aliases[] = {"", "libcharset.1.so", "libcharset.so"};
#endif

	for (size_t i = 0; i < sizeof(iconv_lib_aliases) / sizeof(iconv_lib_aliases[0]); i++) {
		void* iconv_lib = iconv_lib_aliases[i].is_empty()
							  ? RTLD_NEXT
							  : dlopen(iconv_lib_aliases[i].utf8().get_data(), RTLD_NOW);
		if (iconv_lib) {
			for (size_t j = 0; j < sizeof(iconv_func_aliases) / sizeof(iconv_func_aliases[0]);
				 j++) {
				gd_iconv_open = (PIConvOpen)dlsym(
					iconv_lib, (iconv_func_aliases[j] + "_open").utf8().get_data());
				gd_iconv = (PIConv)dlsym(iconv_lib, (iconv_func_aliases[j]).utf8().get_data());
				gd_iconv_close = (PIConvClose)dlsym(
					iconv_lib, (iconv_func_aliases[j] + "_close").utf8().get_data());
				if (gd_iconv_open && gd_iconv && gd_iconv_close) {
					break;
				}
			}
			if (gd_iconv_open && gd_iconv && gd_iconv_close) {
				break;
			}
			if (!iconv_lib_aliases[i].is_empty()) {
				dlclose(iconv_lib);
			}
		}
	}

	for (size_t i = 0; i < sizeof(charset_lib_aliases) / sizeof(charset_lib_aliases[0]); i++) {
		void* cs_lib = charset_lib_aliases[i].is_empty()
						   ? RTLD_NEXT
						   : dlopen(charset_lib_aliases[i].utf8().get_data(), RTLD_NOW);
		if (cs_lib) {
			gd_locale_charset = (PIConvLocaleCharset)dlsym(cs_lib, "locale_charset");
			if (gd_locale_charset) {
				break;
			}
			if (!charset_lib_aliases[i].is_empty()) {
				dlclose(cs_lib);
			}
		}
	}
	_iconv_ok = gd_iconv_open && gd_iconv && gd_iconv_close && gd_locale_charset;
}
#endif

String OS_Unix::multibyte_to_string(const String& p_encoding, const PackedByteArray& p_array)
{
	ERR_FAIL_COND_V_MSG(!_iconv_ok, String(), "Conversion failed: Unable to load libiconv");

	LocalVector<char> chars;
#if defined(__GLIBC__) || defined(WEB_ENABLED)
	gd_iconv_t ctx = gd_iconv_open(
		"UTF-8", p_encoding.is_empty() ? nl_langinfo(CODESET) : p_encoding.utf8().get_data());
#else
	gd_iconv_t ctx = gd_iconv_open(
		"UTF-8", p_encoding.is_empty() ? gd_locale_charset() : p_encoding.utf8().get_data());
#endif
	ERR_FAIL_COND_V_MSG(ctx == (gd_iconv_t)(-1), String(), "Conversion failed: Unknown encoding");

	char* in_ptr = (char*)p_array.ptr();
	size_t in_size = p_array.size();

	chars.resize(in_size);
	char* out_ptr = (char*)chars.ptr();
	size_t out_size = chars.size();

	while (gd_iconv(ctx, &in_ptr, &in_size, &out_ptr, &out_size) == (size_t)-1) {
		if (errno != E2BIG) {
			gd_iconv_close(ctx);
			ERR_FAIL_V_MSG(String(), vformat("Conversion failed: %d - %s", errno, strerror(errno)));
		}
		int64_t rate = (chars.size()) / (p_array.size() - in_size);
		size_t oldpos = chars.size() - out_size;
		chars.resize(chars.size() + in_size * rate);
		out_ptr = (char*)chars.ptr() + oldpos;
		out_size = chars.size() - oldpos;
	}
	chars.resize(chars.size() - out_size);
	gd_iconv_close(ctx);

	return String::utf8((const char*)chars.ptr(), chars.size());
}

PackedByteArray OS_Unix::string_to_multibyte(const String& p_encoding, const String& p_string)
{
	ERR_FAIL_COND_V_MSG(
		!_iconv_ok, PackedByteArray(), "Conversion failed: Unable to load libiconv");

	CharString charstr = p_string.utf8();

	PackedByteArray ret;
#if defined(__GLIBC__) || defined(WEB_ENABLED)
	gd_iconv_t ctx = gd_iconv_open(
		p_encoding.is_empty() ? nl_langinfo(CODESET) : p_encoding.utf8().get_data(), "UTF-8");
#else
	gd_iconv_t ctx = gd_iconv_open(
		p_encoding.is_empty() ? gd_locale_charset() : p_encoding.utf8().get_data(), "UTF-8");
#endif
	ERR_FAIL_COND_V_MSG(
		ctx == (gd_iconv_t)(-1), PackedByteArray(), "Conversion failed: Unknown encoding");

	char* in_ptr = (char*)charstr.ptr();
	size_t in_size = charstr.size();

	ret.resize(in_size);
	char* out_ptr = (char*)ret.ptrw();
	size_t out_size = ret.size();

	while (gd_iconv(ctx, &in_ptr, &in_size, &out_ptr, &out_size) == (size_t)-1) {
		if (errno != E2BIG) {
			gd_iconv_close(ctx);
			ERR_FAIL_V_MSG(
				PackedByteArray(), vformat("Conversion failed: %d - %s", errno, strerror(errno)));
		}
		int64_t rate = (ret.size()) / (charstr.size() - in_size);
		size_t oldpos = ret.size() - out_size;
		ret.resize(ret.size() + in_size * rate);
		out_ptr = (char*)ret.ptrw() + oldpos;
		out_size = ret.size() - oldpos;
	}
	ret.resize(ret.size() - out_size);
	gd_iconv_close(ctx);

	return ret;
}

int OS_Unix::_wait_for_pid_completion(const pid_t p_pid, int* r_status, int p_options, pid_t* r_pid)
{
	while (true) {
		pid_t pid = waitpid(p_pid, r_status, p_options);
		if (pid != -1) {
			// When `p_options` has `WNOHANG`, 0 can be returned if the process is still running.
			if (r_pid) {
				*r_pid = pid;
			}
			return 0;
		}
		const int error = errno;
		if (error == EINTR) {
			// We're in a debugger, should call waitpid again.
			// See https://stackoverflow.com/a/45472920/730797.
			continue;
		}
		return error;
	}
}

bool OS_Unix::_check_pid_is_running(const pid_t p_pid, int* r_status)
{
	ProcessInfo* pi = process_map->getptr(p_pid);

	if (pi && !pi->first) {
		// Can return cached value.
		if (r_status) {
			*r_status = pi->second;
		}
		return false;
	}

	pid_t pid = -1;
	int status = 0;
	const int result = _wait_for_pid_completion(p_pid, &status, WNOHANG, &pid);
	if (result == 0 && pid == 0) {
		// Thread is still running.
		return true;
	}
	ERR_FAIL_COND_V_MSG(result != 0 && errno == ECHILD, false,
		vformat(
			"The process %d does not exist or is not a child of the calling process.", (int)p_pid));
	ERR_FAIL_COND_V_MSG(result != 0, false,
		vformat("waitpid for process %d failed with errno: %d", (int)p_pid, errno));

	// Thread exited normally.
	status = WIFEXITED(status) ? WEXITSTATUS(status) : status;

	if (pi) {
		pi->first = false;
		pi->second = status;
	}

	if (r_status) {
		*r_status = status;
	}

	return false;
}

Error OS_Unix::execute(const String& p_path, const List<String>& p_arguments, String* r_pipe,
	int* r_exitcode, bool read_stderr, Mutex* p_pipe_mutex, bool p_open_console)
{
#ifdef __EMSCRIPTEN__
	// Don't compile this code at all to avoid undefined references.
	// Actual virtual call goes to OS_Web.
	ERR_FAIL_V(ERR_BUG);
#else
	if (r_pipe) {
		String command = "\"" + p_path + "\"";
		for (const String& arg : p_arguments) {
			command += String(" \"") + arg + "\"";
		}
		if (read_stderr) {
			command += " 2>&1"; // Include stderr
		}
		else {
			command += " 2>/dev/null"; // Silence stderr
		}

		FILE* f = popen(command.utf8().get_data(), "r");
		ERR_FAIL_NULL_V_MSG(f, ERR_CANT_OPEN, "Cannot create pipe from command: " + command + ".");
		char buf[65535];
		while (fgets(buf, 65535, f)) {
			if (p_pipe_mutex) {
				p_pipe_mutex->lock();
			}
			String pipe_out;
			if (pipe_out.append_utf8(buf) == OK) {
				(*r_pipe) += pipe_out;
			}
			else {
				(*r_pipe) += String(buf); // If not valid UTF-8 try decode as Latin-1
			}
			if (p_pipe_mutex) {
				p_pipe_mutex->unlock();
			}
		}
		int rv = pclose(f);

		if (r_exitcode) {
			*r_exitcode = WEXITSTATUS(rv);
		}
		return OK;
	}

	pid_t pid = fork();
	ERR_FAIL_COND_V(pid < 0, ERR_CANT_FORK);

	if (pid == 0) {
		// The child process
		Vector<CharString> cs;
		cs.push_back(p_path.utf8());
		for (const String& arg : p_arguments) {
			cs.push_back(arg.utf8());
		}

		Vector<char*> args;
		for (int i = 0; i < cs.size(); i++) {
			args.push_back((char*)cs[i].get_data());
		}
		args.push_back(0);

		execvp(p_path.utf8().get_data(), &args[0]);
		// The execvp() function only returns if an error occurs.
		fprintf(stderr, "Could not create child process: %s\n", p_path.utf8().get_data());
		raise(SIGKILL);
	}

	int status = 0;
	const int result = _wait_for_pid_completion(pid, &status, 0);
	if (r_exitcode) {
		*r_exitcode = WIFEXITED(status) ? WEXITSTATUS(status) : status;
	}
	return result ? FAILED : OK;
#endif
}

Error OS_Unix::create_process(const String& p_path, const List<String>& p_arguments,
	ProcessID* r_child_id, bool p_open_console)
{
#ifdef __EMSCRIPTEN__
	// Don't compile this code at all to avoid undefined references.
	// Actual virtual call goes to OS_Web.
	ERR_FAIL_V(ERR_BUG);
#else
	pid_t pid = fork();
	ERR_FAIL_COND_V(pid < 0, ERR_CANT_FORK);

	if (pid == 0) {
		// The new process
		// Create a new session-ID so parent won't wait for it.
		// This ensures the process won't go zombie at the end.
		setsid();

		Vector<CharString> cs;
		cs.push_back(p_path.utf8());
		for (const String& arg : p_arguments) {
			cs.push_back(arg.utf8());
		}

		Vector<char*> args;
		for (int i = 0; i < cs.size(); i++) {
			args.push_back((char*)cs[i].get_data());
		}
		args.push_back(0);

		execvp(p_path.utf8().get_data(), &args[0]);
		// The execvp() function only returns if an error occurs.
		fprintf(stderr, "Could not create child process: %s\n", p_path.utf8().get_data());
		raise(SIGKILL);
	}

	ProcessInfo pi(true, -1);
	process_map_mutex.lock();
	process_map->insert(pid, pi);
	process_map_mutex.unlock();

	if (r_child_id) {
		*r_child_id = pid;
	}
	return OK;
#endif
}

Error OS_Unix::kill(const ProcessID& p_pid)
{
	int ret = ::kill(p_pid, SIGKILL);
	if (!ret) {
		// avoid zombie process
		int st;
		_wait_for_pid_completion(p_pid, &st, 0);
	}
	return ret ? ERR_INVALID_PARAMETER : OK;
}

int OS_Unix::get_process_id() { return getpid(); }

bool OS_Unix::is_process_running(const ProcessID& p_pid)
{
	MutexLock lock(process_map_mutex);
	return _check_pid_is_running(p_pid, nullptr);
}

int OS_Unix::get_process_exit_code(const ProcessID& p_pid)
{
	MutexLock lock(process_map_mutex);

	int exit_code = 0;
	if (_check_pid_is_running(p_pid, &exit_code)) {
		// Thread is still running
		return -1;
	}

	return exit_code;
}

String OS_Unix::get_locale()
{
	if (!has_environment("LANG")) {
		return "en";
	}

	String locale = get_environment("LANG");
	int tp = locale.find_char('.');
	if (tp != -1) {
		locale = locale.substr(0, tp);
	}
	return locale;
}

Error OS_Unix::open_dynamic_library(
	const String& p_path, void*& p_library_handle, OS::GDExtensionData* p_data)
{
	String path = p_path;

	if (FileAccess::exists(path) && path.is_relative_path()) {
		// dlopen expects a slash, in this case a leading ./ for it to be interpreted as a relative
		// path,
		//  otherwise it will end up searching various system directories for the lib instead and
		//  finally failing.
		path = "./" + path;
	}

	if (!FileAccess::exists(path)) {
		// This code exists so GDExtension can load .so files from within the executable path.
		path = get_executable_path().get_base_dir().path_join(p_path.get_file());
	}

	if (!FileAccess::exists(path)) {
		// This code exists so GDExtension can load .so files from a standard unix location.
		path =
			get_executable_path().get_base_dir().path_join("../lib").path_join(p_path.get_file());
	}

	ERR_FAIL_COND_V_MSG(!FileAccess::exists(path), ERR_FILE_NOT_FOUND,
		vformat("Can't open dynamic library, file not found: '%s'.", p_path));

	p_library_handle = dlopen(path.utf8().get_data(), GODOT_DLOPEN_MODE);
	ERR_FAIL_NULL_V_MSG(p_library_handle, ERR_CANT_OPEN,
		vformat("Can't open dynamic library: %s. Error: %s.", p_path, dlerror()));

	if (p_data != nullptr && p_data->first.second != nullptr) {
		*p_data->first.second = path;
	}

	return OK;
}

Error OS_Unix::close_dynamic_library(void* p_library_handle)
{
	if (dlclose(p_library_handle)) {
		return FAILED;
	}
	return OK;
}

Error OS_Unix::get_dynamic_library_symbol_handle(
	void* p_library_handle, const String& p_name, void*& p_symbol_handle, bool p_optional)
{
	const char* error;
	dlerror(); // Clear existing errors

	p_symbol_handle = dlsym(p_library_handle, p_name.utf8().get_data());

	error = dlerror();
	if (error != nullptr) {
		ERR_FAIL_COND_V_MSG(!p_optional, ERR_CANT_RESOLVE,
			"Can't resolve symbol " + p_name + ". Error: " + error + ".");

		return ERR_CANT_RESOLVE;
	}
	return OK;
}

Error OS_Unix::set_cwd(const String& p_cwd)
{
	if (chdir(p_cwd.utf8().get_data()) != 0) {
		return ERR_CANT_OPEN;
	}

	return OK;
}

String OS_Unix::get_cwd()
{
	String dir;
	char real_current_dir_name[2048];
	ERR_FAIL_NULL_V(getcwd(real_current_dir_name, 2048), ".");
	if (dir.append_utf8(real_current_dir_name) != OK) {
		dir = real_current_dir_name;
	}
	return dir;
}

bool OS_Unix::has_environment(const String& p_var)
{
	return getenv(p_var.utf8().get_data()) != nullptr;
}

String OS_Unix::get_environment(const String& p_var)
{
	const char* val = getenv(p_var.utf8().get_data());
	if (val == nullptr) { // Not set; return empty string
		return "";
	}
	String s;
	if (s.append_utf8(val) == OK) {
		return s;
	}
	return String(val); // Not valid UTF-8, so return as-is
}

void OS_Unix::set_environment(const String& p_var, const String& p_value)
{
	ERR_FAIL_COND_MSG(p_var.is_empty() || p_var.contains_char('='),
		vformat("Invalid environment variable name '%s', cannot be empty or include '='.", p_var));
	int err = setenv(p_var.utf8().get_data(), p_value.utf8().get_data(), /* overwrite: */ 1);
	ERR_FAIL_COND_MSG(err != 0,
		vformat("Failed setting environment variable '%s', the system is out of memory.", p_var));
}

void OS_Unix::unset_environment(const String& p_var)
{
	ERR_FAIL_COND_MSG(p_var.is_empty() || p_var.contains_char('='),
		vformat("Invalid environment variable name '%s', cannot be empty or include '='.", p_var));
	unsetenv(p_var.utf8().get_data());
}

String OS_Unix::get_user_data_dir(const String& p_user_dir)
{
	return OS::get_data_path().path_join(p_user_dir);
}

String OS_Unix::get_executable_path()
{
#ifdef __linux__
	// fix for running from a symlink
	char buf[PATH_MAX];
	memset(buf, 0, PATH_MAX);
	ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf));
	String b;
	if (len > 0) {
		b.append_utf8(buf, len);
	}
	if (b.is_empty()) {
		WARN_PRINT("Couldn't get executable path from /proc/self/exe, using argv[0]");
		return OS::_execpath;
	}
	return b;
#elif defined(__OpenBSD__)
	char resolved_path[MAXPATHLEN];

	realpath(OS::_execpath.utf8().get_data(), resolved_path);

	return String(resolved_path);
#elif defined(__NetBSD__)
	int mib[4] = {CTL_KERN, KERN_PROC_ARGS, -1, KERN_PROC_PATHNAME};
	char buf[MAXPATHLEN];
	size_t len = sizeof(buf);
	if (sysctl(mib, 4, buf, &len, nullptr, 0) != 0) {
		WARN_PRINT("Couldn't get executable path from sysctl");
		return OS::_execpath;
	}

	// NetBSD does not always return a normalized path. For example if argv[0] is "./a.out" then
	// executable path is "/home/netbsd/./a.out". Normalize with realpath:
	char resolved_path[MAXPATHLEN];

	realpath(buf, resolved_path);

	return String(resolved_path);
#elif defined(__FreeBSD__)
	int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1};
	char buf[MAXPATHLEN];
	size_t len = sizeof(buf);
	if (sysctl(mib, 4, buf, &len, nullptr, 0) != 0) {
		WARN_PRINT("Couldn't get executable path from sysctl");
		return OS::_execpath;
	}

	return String::utf8(buf);
#elif defined(__APPLE__)
	char temp_path[1];
	uint32_t buff_size = 1;
	_NSGetExecutablePath(temp_path, &buff_size);

	char* resolved_path = new char[buff_size + 1];

	if (_NSGetExecutablePath(resolved_path, &buff_size) == 1) {
		WARN_PRINT("MAXPATHLEN is too small");
	}

	String path = String::utf8(resolved_path);
	delete[] resolved_path;

	return path;
#else
	ERR_PRINT("Warning, don't know how to obtain executable path on this OS! Please override this function properly.");
	return OS::_execpath;
#endif
}

String OS_Unix::expand_path(const String& p_path)
{
	String path = p_path;

	if (path.begins_with("~/") || path == "~") {
		String home = get_environment("HOME");
		if (!home.is_empty()) {
			path = home + path.substr(1);
		}
	}

	return path;
}

void OS_Unix::initialize()
{
#if !defined(__GLIBC__) && !defined(WEB_ENABLED)
	_load_iconv();
#endif

	Vector<Logger*> loggers;
	loggers.push_back(memnew(Logger));
	OS::_set_logger(memnew(Logger(loggers)));
}

#endif

#ifdef RTLD_DEEPBIND
#undef RTLD_DEEPBIND
#endif
#ifdef GODOT_DLOPEN_MODE
#undef GODOT_DLOPEN_MODE
#endif
#ifdef UNIX_GET_ENTROPY
#undef UNIX_GET_ENTROPY
#endif
#ifdef GODOT_CLOCK
#undef GODOT_CLOCK
#endif

// ---------------------------------------------------------------------------
// Unix Directory Access (DirAccessUnix)
// ---------------------------------------------------------------------------

#if defined(UNIX_ENABLED)

#include "core/templates/list.hh"

#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#ifdef __linux__
#include <sys/statfs.h>
#endif
#include <sys/statvfs.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>

#if __has_include(<mntent.h>)
#include <mntent.h>
#endif

String DirAccessUnix::fix_path(const String &p_path) const {
	return DirAccess::fix_path(p_path, _owner ? _owner->get_access_type() : DirAccess::ACCESS_FILESYSTEM).simplify_path();
}

Error DirAccessUnix::list_dir_begin() {
	list_dir_end(); //close any previous dir opening!

	dir_stream = opendir(current_dir.utf8().get_data());
	if (!dir_stream) {
		return ERR_CANT_OPEN; //error!
	}

	return OK;
}

bool DirAccessUnix::file_exists(String p_file) {
	GLOBAL_LOCK_FUNCTION

	if (p_file.is_relative_path()) {
		p_file = current_dir.path_join(p_file);
	}

	p_file = fix_path(p_file);

	struct stat flags = {};
	bool success = (stat(p_file.utf8().get_data(), &flags) == 0);

	if (success && S_ISDIR(flags.st_mode)) {
		success = false;
	}

	return success;
}

bool DirAccessUnix::dir_exists(String p_dir) {
	GLOBAL_LOCK_FUNCTION

	if (p_dir.is_relative_path()) {
		p_dir = get_current_dir().path_join(p_dir);
	}

	p_dir = fix_path(p_dir);

	struct stat flags = {};
	bool success = (stat(p_dir.utf8().get_data(), &flags) == 0);

	return (success && S_ISDIR(flags.st_mode));
}

bool DirAccessUnix::is_readable(String p_dir) {
	GLOBAL_LOCK_FUNCTION

	if (p_dir.is_relative_path()) {
		p_dir = get_current_dir().path_join(p_dir);
	}

	p_dir = fix_path(p_dir);
	return (access(p_dir.utf8().get_data(), R_OK) == 0);
}

bool DirAccessUnix::is_writable(String p_dir) {
	GLOBAL_LOCK_FUNCTION

	if (p_dir.is_relative_path()) {
		p_dir = get_current_dir().path_join(p_dir);
	}

	p_dir = fix_path(p_dir);
	return (access(p_dir.utf8().get_data(), W_OK) == 0);
}

uint64_t DirAccessUnix::get_modified_time(String p_file) {
	if (p_file.is_relative_path()) {
		p_file = current_dir.path_join(p_file);
	}

	p_file = fix_path(p_file);

	struct stat flags = {};
	bool success = (stat(p_file.utf8().get_data(), &flags) == 0);

	if (success) {
		return flags.st_mtime;
	} else {
		ERR_FAIL_V(0);
	}
	return 0;
}

String DirAccessUnix::get_next() {
	if (!dir_stream) {
		return "";
	}

	dirent *entry = readdir(dir_stream);

	if (entry == nullptr) {
		list_dir_end();
		return "";
	}

	String fname = fix_unicode_name(entry->d_name);

	// Look at d_type to determine if the entry is a directory, unless
	// its type is unknown (the file system does not support it) or if
	// the type is a link, in that case we want to resolve the link to
	// known if it points to a directory. stat() will resolve the link
	// for us.
	if (entry->d_type == DT_UNKNOWN || entry->d_type == DT_LNK) {
		String f = current_dir.path_join(fname);

		struct stat flags = {};
		if (stat(f.utf8().get_data(), &flags) == 0) {
			_cisdir = S_ISDIR(flags.st_mode);
		} else {
			_cisdir = false;
		}
	} else {
		_cisdir = (entry->d_type == DT_DIR);
	}

	_cishidden = is_hidden(fname);

	return fname;
}

bool DirAccessUnix::current_is_dir() const {
	return _cisdir;
}

bool DirAccessUnix::current_is_hidden() const {
	return _cishidden;
}

void DirAccessUnix::list_dir_end() {
	if (dir_stream) {
		closedir(dir_stream);
	}
	dir_stream = nullptr;
	_cisdir = false;
}

#if __has_include(<mntent.h>) && defined(LINUXBSD_ENABLED)
static bool _filter_drive(struct mntent *mnt) {
	// Ignore devices that don't point to /dev
	if (strncmp(mnt->mnt_fsname, "/dev", 4) != 0) {
		return false;
	}

	// Accept devices mounted at common locations
	if (strncmp(mnt->mnt_dir, "/media", 6) == 0 ||
			strncmp(mnt->mnt_dir, "/mnt", 4) == 0 ||
			strncmp(mnt->mnt_dir, "/home", 5) == 0 ||
			strncmp(mnt->mnt_dir, "/run/media", 10) == 0) {
		return true;
	}

	// Ignore everything else
	return false;
}
#endif

static void _get_drives(List<String> *list) {
	// Add root.
	list->push_back("/");

#if __has_include(<mntent.h>) && defined(LINUXBSD_ENABLED)
	// Check /etc/mtab for the list of mounted partitions.
	FILE *mtab = setmntent("/etc/mtab", "r");
	if (mtab) {
		struct mntent mnt;
		char strings[4096];

		while (getmntent_r(mtab, &mnt, strings, sizeof(strings))) {
			if (mnt.mnt_dir != nullptr && _filter_drive(&mnt)) {
				// Avoid duplicates
				String name = String::utf8(mnt.mnt_dir);
				if (!list->find(name)) {
					list->push_back(name);
				}
			}
		}

		endmntent(mtab);
	}
#endif

	// Add $HOME.
	const char *home = getenv("HOME");
	if (home) {
		// Only add if it's not a duplicate
		String home_name = String::utf8(home);
		if (!list->find(home_name)) {
			list->push_back(home_name);
		}

		// Check GTK+3 bookmarks for both XDG locations (Documents, Downloads, etc.)
		// and potential user-defined bookmarks.
		char path[1024];
		snprintf(path, 1024, "%s/.config/gtk-3.0/bookmarks", home);
		FILE *fd = fopen(path, "r");
		if (fd) {
			char string[1024];
			while (fgets(string, 1024, fd)) {
				// Parse only file:// links
				if (strncmp(string, "file://", 7) == 0) {
					// Strip any unwanted edges on the strings and push_back if it's not a duplicate.
					String fpath = String::utf8(string + 7).strip_edges().split_spaces()[0].uri_file_decode();
					if (!list->find(fpath)) {
						list->push_back(fpath);
					}
				}
			}

			fclose(fd);
		}

		// Add Desktop dir.
		String dpath = OS::get_system_dir(OS::SystemDir::SYSTEM_DIR_DESKTOP);
		if (dpath.length() > 0 && !list->find(dpath)) {
			list->push_back(dpath);
		}
	}

	list->sort();
}

#ifndef MACOS_ENABLED
int DirAccessUnix::get_drive_count() {
	List<String> list;
	_get_drives(&list);

	return list.size();
}

String DirAccessUnix::get_drive(int p_drive) {
	List<String> list;
	_get_drives(&list);

	ERR_FAIL_INDEX_V(p_drive, list.size(), "");

	return list.get(p_drive);
}
#endif

int DirAccessUnix::get_current_drive() {
	int drive = 0;
	int max_length = -1;
	const String path = get_current_dir().to_lower();
	for (int i = 0; i < get_drive_count(); i++) {
		const String d = get_drive(i).to_lower();
		if (max_length < d.length() && path.begins_with(d)) {
			max_length = d.length();
			drive = i;
		}
	}
	return drive;
}

bool DirAccessUnix::drives_are_shortcuts() {
	return true;
}

Error DirAccessUnix::make_dir(String p_dir) {
	GLOBAL_LOCK_FUNCTION

	if (p_dir.is_relative_path()) {
		p_dir = get_current_dir().path_join(p_dir);
	}

	p_dir = fix_path(p_dir);

	bool success = (mkdir(p_dir.utf8().get_data(), S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH) == 0);
	int err = errno;

	if (success) {
		return OK;
	}

	if (err == EEXIST) {
		return ERR_ALREADY_EXISTS;
	}

	return ERR_CANT_CREATE;
}

Error DirAccessUnix::change_dir(String p_dir) {
	GLOBAL_LOCK_FUNCTION

	p_dir = fix_path(p_dir);

	// prev_dir is the directory we are changing out of
	String prev_dir;
	char real_current_dir_name[2048];
	ERR_FAIL_NULL_V(getcwd(real_current_dir_name, 2048), ERR_BUG);
	if (prev_dir.append_utf8(real_current_dir_name) != OK) {
		prev_dir = real_current_dir_name; //no utf8, maybe latin?
	}

	// try_dir is the directory we are trying to change into
	String try_dir = "";
	if (p_dir.is_relative_path()) {
		String next_dir = current_dir.path_join(p_dir);
		next_dir = next_dir.simplify_path();
		try_dir = next_dir;
	} else {
		try_dir = p_dir;
	}

	bool worked = (chdir(try_dir.utf8().get_data()) == 0); // we can only give this utf8
	if (!worked) {
		return ERR_INVALID_PARAMETER;
	}

	String base = _owner ? _owner->_get_root_path() : String();
	if (!base.is_empty() && !try_dir.begins_with(base)) {
		ERR_FAIL_NULL_V(getcwd(real_current_dir_name, 2048), ERR_BUG);
		String new_dir;
		new_dir.append_utf8(real_current_dir_name);

		if (!new_dir.begins_with(base)) {
			try_dir = current_dir; //revert
		}
	}

	// the directory exists, so set current_dir to try_dir
	current_dir = try_dir;
	ERR_FAIL_COND_V(chdir(prev_dir.utf8().get_data()) != 0, ERR_BUG);
	return OK;
}

String DirAccessUnix::get_current_dir(bool p_include_drive) const {
	String base = _owner ? _owner->_get_root_path() : String();
	if (!base.is_empty()) {
		String root_str = _owner ? _owner->_get_root_string() : String();
		String bd = current_dir.replace_first(base, "");
		if (bd.begins_with("/")) {
			return root_str + bd.substr(1);
		} else {
			return root_str + bd;
		}
	}
	return current_dir;
}

Error DirAccessUnix::rename(String p_path, String p_new_path) {
	if (p_path.is_relative_path()) {
		p_path = get_current_dir().path_join(p_path);
	}

	p_path = fix_path(p_path);
	if (p_path.ends_with("/")) {
		p_path = p_path.left(-1);
	}

	if (p_new_path.is_relative_path()) {
		p_new_path = get_current_dir().path_join(p_new_path);
	}

	p_new_path = fix_path(p_new_path);
	if (p_new_path.ends_with("/")) {
		p_new_path = p_new_path.left(-1);
	}

	int res = ::rename(p_path.utf8().get_data(), p_new_path.utf8().get_data());
	if (res != 0 && errno == EXDEV) { // Cross-device move, use copy and remove.
		Error err = _owner ? _owner->copy(p_path, p_new_path) : DirAccess::copy_absolute(p_path, p_new_path);
		if (err != OK) {
			return err;
		}
		return remove(p_path);
	} else {
		return (res == 0) ? OK : FAILED;
	}
}

Error DirAccessUnix::remove(String p_path) {
	if (p_path.is_relative_path()) {
		p_path = get_current_dir().path_join(p_path);
	}

	p_path = fix_path(p_path);
	if (p_path.ends_with("/")) {
		p_path = p_path.left(-1);
	}

	struct stat flags = {};
	if (lstat(p_path.utf8().get_data(), &flags) != 0) {
		return FAILED;
	}

	int err;
	if (S_ISDIR(flags.st_mode) && !is_link(p_path)) {
		err = ::rmdir(p_path.utf8().get_data());
	} else {
		err = ::unlink(p_path.utf8().get_data());
	}
	if (err != 0) {
		return FAILED;
	}
	if (remove_notification_func != nullptr) {
		remove_notification_func(p_path);
	}
	return OK;
}

bool DirAccessUnix::is_link(String p_file) {
	if (p_file.is_relative_path()) {
		p_file = get_current_dir().path_join(p_file);
	}

	p_file = fix_path(p_file);
	if (p_file.ends_with("/")) {
		p_file = p_file.left(-1);
	}

	struct stat flags = {};
	if (lstat(p_file.utf8().get_data(), &flags) != 0) {
		return false;
	}

	return S_ISLNK(flags.st_mode);
}

String DirAccessUnix::read_link(String p_file) {
	if (p_file.is_relative_path()) {
		p_file = get_current_dir().path_join(p_file);
	}

	p_file = fix_path(p_file);
	if (p_file.ends_with("/")) {
		p_file = p_file.left(-1);
	}

	char buf[PATH_MAX];
	memset(buf, 0, PATH_MAX);
	ssize_t len = readlink(p_file.utf8().get_data(), buf, sizeof(buf));
	String link;
	if (len > 0) {
		link.append_utf8(buf, len);
	}
	return link;
}

Error DirAccessUnix::create_link(String p_source, String p_target) {
	if (p_target.is_relative_path()) {
		p_target = get_current_dir().path_join(p_target);
	}

	p_source = fix_path(p_source);
	p_target = fix_path(p_target);

	if (symlink(p_source.utf8().get_data(), p_target.utf8().get_data()) == 0) {
		return OK;
	} else {
		return FAILED;
	}
}

uint64_t DirAccessUnix::get_space_left() {
	struct statvfs vfs;
	if (statvfs(current_dir.utf8().get_data(), &vfs) != 0) {
		return 0;
	}

	return (uint64_t)vfs.f_bavail * (uint64_t)vfs.f_frsize;
}

#ifndef MACOS_ENABLED
String DirAccessUnix::get_filesystem_type() const {
#ifdef __linux__
	struct statfs fs;
	if (statfs(current_dir.utf8().get_data(), &fs) != 0) {
		return "";
	}
	switch (static_cast<unsigned int>(fs.f_type)) {
		case 0x0000adf5:
			return "ADFS";
		case 0x0000adff:
			return "AFFS";
		case 0x5346414f:
			return "AFS";
		case 0x00000187:
			return "AUTOFS";
		case 0x00c36400:
			return "CEPH";
		case 0x73757245:
			return "CODA";
		case 0x28cd3d45:
			return "CRAMFS";
		case 0x453dcd28:
			return "CRAMFS";
		case 0x64626720:
			return "DEBUGFS";
		case 0x73636673:
			return "SECURITYFS";
		case 0xf97cff8c:
			return "SELINUX";
		case 0x43415d53:
			return "SMACK";
		case 0x858458f6:
			return "RAMFS";
		case 0x01021994:
			return "TMPFS";
		case 0x958458f6:
			return "HUGETLBFS";
		case 0x73717368:
			return "SQUASHFS";
		case 0x0000f15f:
			return "ECRYPTFS";
		case 0x00414a53:
			return "EFS";
		case 0xe0f5e1e2:
			return "EROFS";
		case 0x0000ef53:
			return "EXTFS";
		case 0xabba1974:
			return "XENFS";
		case 0x9123683e:
			return "BTRFS";
		case 0x00003434:
			return "NILFS";
		case 0xf2f52010:
			return "F2FS";
		case 0xf995e849:
			return "HPFS";
		case 0x00009660:
			return "ISOFS";
		case 0x000072b6:
			return "JFFS2";
		case 0x58465342:
			return "XFS";
		case 0x6165676c:
			return "PSTOREFS";
		case 0xde5e81e4:
			return "EFIVARFS";
		case 0x00c0ffee:
			return "HOSTFS";
		case 0x794c7630:
			return "OVERLAYFS";
		case 0x65735546:
			return "FUSE";
		case 0xca451a4e:
			return "BCACHEFS";
		case 0x00004d44:
			return "FAT32";
		case 0x2011bab0:
			return "EXFAT";
		case 0x0000564c:
			return "NCP";
		case 0x00006969:
			return "NFS";
		case 0x7461636f:
			return "OCFS2";
		case 0x00009fa1:
			return "OPENPROM";
		case 0x0000002f:
			return "QNX4";
		case 0x68191122:
			return "QNX6";
		case 0x6b414653:
			return "AFS";
		case 0x52654973:
			return "REISERFS";
		case 0x0000517b:
			return "SMB";
		case 0xff534d42:
			return "CIFS";
		case 0x0027e0eb:
			return "CGROUP";
		case 0x63677270:
			return "CGROUP2";
		case 0x07655821:
			return "RDTGROUP";
		case 0x74726163:
			return "TRACEFS";
		case 0x01021997:
			return "V9FS";
		case 0x62646576:
			return "BDEVFS";
		case 0x64646178:
			return "DAXFS";
		case 0x42494e4d:
			return "BINFMTFS";
		case 0x00001cd1:
			return "DEVPTS";
		case 0x6c6f6f70:
			return "BINDERFS";
		case 0x0bad1dea:
			return "FUTEXFS";
		case 0x50495045:
			return "PIPEFS";
		case 0x00009fa0:
			return "PROC";
		case 0x534f434b:
			return "SOCKFS";
		case 0x62656572:
			return "SYSFS";
		case 0x00009fa2:
			return "USBDEVICE";
		case 0x11307854:
			return "MTD_INODE";
		case 0x09041934:
			return "ANON_INODE";
		case 0x73727279:
			return "BTRFS";
		case 0x6e736673:
			return "NSFS";
		case 0xcafe4a11:
			return "BPF_FS";
		case 0x5a3c69f0:
			return "AAFS";
		case 0x5a4f4653:
			return "ZONEFS";
		case 0x15013346:
			return "UDF";
		case 0x444d4142:
			return "DMA_BUF";
		case 0x454d444d:
			return "DEVMEM";
		case 0x5345434d:
			return "SECRETMEM";
		case 0x50494446:
			return "PID_FS";
		default:
			return "";
	}
#else
	return ""; //TODO this should be implemented
#endif
}

bool DirAccessUnix::is_hidden(const String &p_name) {
	return p_name != "." && p_name != ".." && p_name.begins_with(".");
}

bool DirAccessUnix::is_case_sensitive(const String &p_path) const {
#if defined(LINUXBSD_ENABLED)
	String f = p_path;
	if (!f.is_absolute_path()) {
		f = get_current_dir().path_join(f);
	}
	f = fix_path(f);

	int fd = ::open(f.utf8().get_data(), O_RDONLY | O_NONBLOCK);
	if (fd) {
		long flags = 0;
		if (ioctl(fd, _IOR('f', 1, long), &flags) >= 0) {
			::close(fd);
			return !(flags & 0x40000000 /* FS_CASEFOLD_FL */);
		}
		::close(fd);
	}
#endif
	return true;
}
#endif

bool DirAccessUnix::is_equivalent(const String &p_path_a, const String &p_path_b) const {
	String f1 = fix_path(p_path_a);
	struct stat st1 = {};
	int err = stat(f1.utf8().get_data(), &st1);
	if (err) {
		return DirAccess::is_equivalent(p_path_a, p_path_b);
	}

	String f2 = fix_path(p_path_b);
	struct stat st2 = {};
	err = stat(f2.utf8().get_data(), &st2);
	if (err) {
		return DirAccess::is_equivalent(p_path_a, p_path_b);
	}

	return (st1.st_dev == st2.st_dev) && (st1.st_ino == st2.st_ino);
}

DirAccessUnix::DirAccessUnix(DirAccess *p_owner) : _owner(p_owner) {
	dir_stream = nullptr;
	_cisdir = false;

	/* determine drive count */

	// set current directory to an absolute path of the current directory
	char real_current_dir_name[2048];
	ERR_FAIL_NULL(getcwd(real_current_dir_name, 2048));
	current_dir.clear();
	if (current_dir.append_utf8(real_current_dir_name) != OK) {
		current_dir = real_current_dir_name;
	}

	change_dir(current_dir);
}

DirAccessUnix::RemoveNotificationFunc DirAccessUnix::remove_notification_func = nullptr;

DirAccessUnix::~DirAccessUnix() {
	list_dir_end();
}

static const DirAccessOps *_get_dir_access_unix_ops() {
	static const DirAccessOps s_ops = []() {
		DirAccessOps o;
		o.list_dir_begin = [](void *d) { return static_cast<DirAccessUnix *>(d)->list_dir_begin(); };
		o.get_next = [](void *d) { return static_cast<DirAccessUnix *>(d)->get_next(); };
		o.current_is_dir = [](const void *d) { return static_cast<const DirAccessUnix *>(d)->current_is_dir(); };
		o.current_is_hidden = [](const void *d) { return static_cast<const DirAccessUnix *>(d)->current_is_hidden(); };
		o.list_dir_end = [](void *d) { static_cast<DirAccessUnix *>(d)->list_dir_end(); };
		o.get_drive_count = [](void *d) { return static_cast<DirAccessUnix *>(d)->get_drive_count(); };
		o.get_drive = [](void *d, int idx) { return static_cast<DirAccessUnix *>(d)->get_drive(idx); };
		o.get_current_drive = [](void *d) { return static_cast<DirAccessUnix *>(d)->get_current_drive(); };
		o.drives_are_shortcuts = [](void *d) { return static_cast<DirAccessUnix *>(d)->drives_are_shortcuts(); };
		o.change_dir = [](void *d, String p) { return static_cast<DirAccessUnix *>(d)->change_dir(p); };
		o.get_current_dir = [](const void *d, bool inc) { return static_cast<const DirAccessUnix *>(d)->get_current_dir(inc); };
		o.make_dir = [](void *d, String p) { return static_cast<DirAccessUnix *>(d)->make_dir(p); };
		o.file_exists = [](void *d, String p) { return static_cast<DirAccessUnix *>(d)->file_exists(p); };
		o.dir_exists = [](void *d, String p) { return static_cast<DirAccessUnix *>(d)->dir_exists(p); };
		o.is_readable = [](void *d, String p) { return static_cast<DirAccessUnix *>(d)->is_readable(p); };
		o.is_writable = [](void *d, String p) { return static_cast<DirAccessUnix *>(d)->is_writable(p); };
		o.get_space_left = [](void *d) { return static_cast<DirAccessUnix *>(d)->get_space_left(); };
		o.rename = [](void *d, String from, String to) { return static_cast<DirAccessUnix *>(d)->rename(from, to); };
		o.remove = [](void *d, String n) { return static_cast<DirAccessUnix *>(d)->remove(n); };
		o.is_link = [](void *d, String f) { return static_cast<DirAccessUnix *>(d)->is_link(f); };
		o.read_link = [](void *d, String f) { return static_cast<DirAccessUnix *>(d)->read_link(f); };
		o.create_link = [](void *d, String s, String t) { return static_cast<DirAccessUnix *>(d)->create_link(s, t); };
		o.get_filesystem_type = [](const void *d) { return static_cast<const DirAccessUnix *>(d)->get_filesystem_type(); };
		o.is_case_sensitive = [](const void *d, const String &p) { return static_cast<const DirAccessUnix *>(d)->is_case_sensitive(p); };
#ifdef MACOS_ENABLED
		o.is_bundle = [](const void *d, const String &f) { return static_cast<const DirAccessUnix *>(d)->is_bundle(f); };
#endif
		o.is_equivalent = [](const void *d, const String &a, const String &b) { return static_cast<const DirAccessUnix *>(d)->is_equivalent(a, b); };
		o.destroy_backend = [](void *d) { memdelete(static_cast<DirAccessUnix *>(d)); };
		return o;
	}();
	return &s_ops;
}

Ref<DirAccess> DirAccessUnix::create() {
	Ref<DirAccess> da;
	da.instantiate();
	DirAccessUnix *backend = memnew(DirAccessUnix(da.ptr()));
	da->_bind_backend(_get_dir_access_unix_ops(), backend);
	return da;
}

#endif // UNIX_ENABLED

// ---------------------------------------------------------------------------
// Unix File Access (FileAccessUnix)
// ---------------------------------------------------------------------------

#if defined(UNIX_ENABLED)

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#if !defined(__FreeBSD__) && !defined(__OpenBSD__) && !defined(__NetBSD__) && !defined(WEB_ENABLED)
#include <sys/xattr.h>
#endif
#include <unistd.h>

#include <cerrno>
#include <cstdlib>

String FileAccessUnix::fix_path(const String &p_path) const {
	return FileAccess::fix_path(p_path, _owner ? _owner->get_access_type() : FileAccess::ACCESS_FILESYSTEM);
}

void FileAccessUnix::check_errors(bool p_write) const {
	ERR_FAIL_NULL_MSG(f, "File must be opened before use.");

	last_error = OK;
	if (ferror(f)) {
		if (p_write) {
			last_error = ERR_FILE_CANT_WRITE;
		} else {
			last_error = ERR_FILE_CANT_READ;
		}
	}
	if (!p_write && feof(f)) {
		last_error = ERR_FILE_EOF;
	}
}

Error FileAccessUnix::open_internal(const String &p_path, int p_mode_flags) {
	_close();

	path_src = p_path;
	path = fix_path(p_path);

	ERR_FAIL_COND_V_MSG(f, ERR_ALREADY_IN_USE, "File is already in use.");
	const char *mode_string;

	if (p_mode_flags == FileAccess::READ) {
		mode_string = "rb";
	} else if (p_mode_flags == FileAccess::WRITE) {
		mode_string = "wb";
	} else if (p_mode_flags == FileAccess::READ_WRITE) {
		mode_string = "rb+";
	} else if (p_mode_flags == FileAccess::WRITE_READ) {
		mode_string = "wb+";
	} else {
		return ERR_INVALID_PARAMETER;
	}

	/* pretty much every implementation that uses fopen as primary
	   backend (unix-compatible mostly) supports utf8 encoding */

	struct stat st = {};
	int err = stat(path.utf8().get_data(), &st);
	if (!err) {
		switch (st.st_mode & S_IFMT) {
			case S_IFLNK:
			case S_IFREG:
				break;
			default:
				return ERR_FILE_CANT_OPEN;
		}
	}

#if defined(TOOLS_ENABLED)
	if (p_mode_flags & FileAccess::READ) {
		String real_path = get_real_path();
		if (real_path != path) {
			// Don't warn on symlinks, since they can be used to simply share addons on multiple projects.
			if (real_path.to_lower() == path.to_lower()) {
				// The File system is case insensitive, but other platforms can be sensitive to it
				// To ease cross-platform development, we issue a warning if users try to access
				// a file using the wrong case (which *works* on Windows and macOS, but won't on other
				// platforms).
				WARN_PRINT(vformat("Case mismatch opening requested file '%s', stored as '%s' in the filesystem. This file will not open when exported to other case-sensitive platforms.", path, real_path));
			}
		}
	}
#endif

	if (FileAccess::is_backup_save_enabled() && (p_mode_flags == FileAccess::WRITE)) {
		// Set save path to the symlink target, not the link itself.
		String link;
		bool is_link = false;
		{
			CharString cs = path.utf8();
			struct stat lst = {};
			if (lstat(cs.get_data(), &lst) == 0) {
				is_link = S_ISLNK(lst.st_mode);
			}
			if (is_link) {
				char buf[PATH_MAX];
				memset(buf, 0, PATH_MAX);
				ssize_t len = readlink(cs.get_data(), buf, sizeof(buf));
				if (len > 0) {
					link.append_utf8(buf, len);
				}
				if (!link.is_absolute_path()) {
					link = path.get_base_dir().path_join(link);
				}
			}
		}
		save_path = is_link ? link : path;

		// Create a temporary file in the same directory as the target file.
		path = path + "-XXXXXX";
		CharString cs = path.utf8();
		int fd = mkstemp(cs.ptrw());
		if (fd == -1) {
			last_error = ERR_FILE_CANT_OPEN;
			return last_error;
		}

		struct stat file_stat = {};
		int error = stat(save_path.utf8().get_data(), &file_stat);
		if (!error) {
			fchmod(fd, file_stat.st_mode & 0xFFF); // Mask to remove file type
		} else {
			fchmod(fd, 0644); // Fallback permissions
		}

		path = String::utf8(cs.ptr());

		f = fdopen(fd, mode_string);
		if (f == nullptr) {
			// Delete temp file and close descriptor if open failed.
			::unlink(cs.ptr());
			::close(fd);
			last_error = ERR_FILE_CANT_OPEN;
			return last_error;
		}
	} else {
		f = fopen(path.utf8().get_data(), mode_string);
	}

	if (f == nullptr) {
		switch (errno) {
			case ENOENT: {
				last_error = ERR_FILE_NOT_FOUND;
			} break;
			default: {
				last_error = ERR_FILE_CANT_OPEN;
			} break;
		}
		return last_error;
	}

	// Set close on exec to avoid leaking it to subprocesses.
	int fd = fileno(f);

	if (fd != -1) {
		int opts = fcntl(fd, F_GETFD);
		fcntl(fd, F_SETFD, opts | FD_CLOEXEC);
	}

	last_error = OK;
	flags = p_mode_flags;
	return OK;
}

void FileAccessUnix::_close() {
	if (!f) {
		return;
	}

	fclose(f);
	f = nullptr;

	if (close_notification_func) {
		close_notification_func(path, flags);
	}

	if (!save_path.is_empty()) {
		int rename_error = rename(path.utf8().get_data(), save_path.utf8().get_data());

		if (rename_error && FileAccess::close_fail_notify) {
			FileAccess::close_fail_notify(save_path);
		}

		save_path = "";
		ERR_FAIL_COND(rename_error != 0);
	}
}

bool FileAccessUnix::is_open() const {
	return (f != nullptr);
}

String FileAccessUnix::get_path() const {
	return path_src;
}

String FileAccessUnix::get_path_absolute() const {
	return path;
}

#if defined(TOOLS_ENABLED)
String FileAccessUnix::get_real_path() const {
	char *resolved_path = ::realpath(path.utf8().get_data(), nullptr);

	if (!resolved_path) {
		return path;
	}

	String result;
	Error parse_ok = result.append_utf8(resolved_path);
	::free(resolved_path);

	if (parse_ok != OK) {
		return path;
	}

	return result.simplify_path();
}
#endif

void FileAccessUnix::seek(uint64_t p_position) {
	ERR_FAIL_NULL_MSG(f, "File must be opened before use.");

	if (fseeko(f, p_position, SEEK_SET)) {
		check_errors();
	}
}

void FileAccessUnix::seek_end(int64_t p_position) {
	ERR_FAIL_NULL_MSG(f, "File must be opened before use.");

	if (fseeko(f, p_position, SEEK_END)) {
		check_errors();
	}
}

uint64_t FileAccessUnix::get_position() const {
	ERR_FAIL_NULL_V_MSG(f, 0, "File must be opened before use.");

	int64_t pos = ftello(f);
	if (pos < 0) {
		check_errors();
		ERR_FAIL_V(0);
	}
	return pos;
}

uint64_t FileAccessUnix::get_length() const {
	ERR_FAIL_NULL_V_MSG(f, 0, "File must be opened before use.");

	int64_t pos = ftello(f);
	ERR_FAIL_COND_V(pos < 0, 0);
	ERR_FAIL_COND_V(fseeko(f, 0, SEEK_END), 0);
	int64_t size = ftello(f);
	ERR_FAIL_COND_V(size < 0, 0);
	ERR_FAIL_COND_V(fseeko(f, pos, SEEK_SET), 0);

	return size;
}

bool FileAccessUnix::eof_reached() const {
	return feof(f);
}

uint64_t FileAccessUnix::get_buffer(uint8_t *p_dst, uint64_t p_length) const {
	ERR_FAIL_NULL_V_MSG(f, -1, "File must be opened before use.");
	ERR_FAIL_COND_V(!p_dst && p_length > 0, -1);

	uint64_t read = fread(p_dst, 1, p_length, f);
	check_errors();

	return read;
}

Error FileAccessUnix::get_error() const {
	return last_error;
}

Error FileAccessUnix::resize(int64_t p_length) {
	ERR_FAIL_NULL_V_MSG(f, FAILED, "File must be opened before use.");
	int res = ::ftruncate(fileno(f), p_length);
	switch (res) {
		case 0:
			return OK;
		case EBADF:
			return ERR_FILE_CANT_OPEN;
		case EFBIG:
			return ERR_OUT_OF_MEMORY;
		case EINVAL:
			return ERR_INVALID_PARAMETER;
		default:
			return FAILED;
	}
}

void FileAccessUnix::flush() {
	ERR_FAIL_NULL_MSG(f, "File must be opened before use.");
	fflush(f);
}

bool FileAccessUnix::store_buffer(const uint8_t *p_src, uint64_t p_length) {
	ERR_FAIL_NULL_V_MSG(f, false, "File must be opened before use.");
	ERR_FAIL_COND_V(!p_src && p_length > 0, false);
	bool res = fwrite(p_src, 1, p_length, f) == p_length;
	check_errors(true);
	return res;
}

bool FileAccessUnix::file_exists(const String &p_path) {
	struct stat st = {};
	const CharString filename_utf8 = fix_path(p_path).utf8();

	// Does the name exist at all?
	if (stat(filename_utf8.get_data(), &st)) {
		return false;
	}

	// See if we have access to the file
	if (access(filename_utf8.get_data(), F_OK)) {
		return false;
	}

	// See if this is a regular file
	switch (st.st_mode & S_IFMT) {
		case S_IFLNK:
		case S_IFREG:
			return true;
		default:
			return false;
	}
}

uint64_t FileAccessUnix::_get_modified_time(const String &p_file) {
	String file = fix_path(p_file);
	struct stat st = {};
	int err = stat(file.utf8().get_data(), &st);

	if (!err) {
		uint64_t modified_time = 0;
		if ((st.st_mode & S_IFMT) == S_IFLNK || (st.st_mode & S_IFMT) == S_IFREG || (st.st_mode & S_IFDIR) == S_IFDIR) {
			modified_time = st.st_mtime;
		}
#ifdef ANDROID_ENABLED
		// Workaround for GH-101007
		//FIXME: After saving, all timestamps (st_mtime, st_ctime, st_atime) are set to the same value.
		// After exporting or after some time, only 'modified_time' resets to a past timestamp.
		uint64_t created_time = st.st_ctime;
		if (modified_time < created_time) {
			modified_time = created_time;
		}
#endif
		return modified_time;
	} else {
		return 0;
	}
}

uint64_t FileAccessUnix::_get_access_time(const String &p_file) {
	String file = fix_path(p_file);
	struct stat st = {};
	int err = stat(file.utf8().get_data(), &st);

	if (!err) {
		if ((st.st_mode & S_IFMT) == S_IFLNK || (st.st_mode & S_IFMT) == S_IFREG || (st.st_mode & S_IFDIR) == S_IFDIR) {
			return st.st_atime;
		}
	}
	ERR_FAIL_V_MSG(0, "Failed to get access time for: " + p_file + "");
}

int64_t FileAccessUnix::_get_size(const String &p_file) {
	String file = fix_path(p_file);
	struct stat st = {};
	int err = stat(file.utf8().get_data(), &st);

	if (!err) {
		if ((st.st_mode & S_IFMT) == S_IFLNK || (st.st_mode & S_IFMT) == S_IFREG) {
			return st.st_size;
		}
	}
	ERR_FAIL_V_MSG(-1, "Failed to get size for: " + p_file + "");
}

uint32_t FileAccessUnix::_get_unix_permissions(const String &p_file) {
	String file = fix_path(p_file);
	struct stat status = {};
	int err = stat(file.utf8().get_data(), &status);

	if (!err) {
		return status.st_mode & 0xFFF; //only permissions
	} else {
		ERR_FAIL_V_MSG(0, "Failed to get unix permissions for: " + p_file + ".");
	}
}

Error FileAccessUnix::_set_unix_permissions(const String &p_file, uint32_t p_permissions) {
	String file = fix_path(p_file);

	int err = chmod(file.utf8().get_data(), p_permissions);
	if (!err) {
		return OK;
	}

	return FAILED;
}

bool FileAccessUnix::_get_hidden_attribute(const String &p_file) {
#if defined(__FreeBSD__) || defined(__NetBSD__) || defined(__APPLE__)
	String file = fix_path(p_file);

	struct stat st = {};
	int err = stat(file.utf8().get_data(), &st);
	ERR_FAIL_COND_V_MSG(err, false, "Failed to get attributes for: " + p_file);

	return (st.st_flags & UF_HIDDEN);
#else
	return false;
#endif
}

Error FileAccessUnix::_set_hidden_attribute(const String &p_file, bool p_hidden) {
#if defined(__FreeBSD__) || defined(__NetBSD__) || defined(__APPLE__)
	String file = fix_path(p_file);

	struct stat st = {};
	int err = stat(file.utf8().get_data(), &st);
	ERR_FAIL_COND_V_MSG(err, FAILED, "Failed to get attributes for: " + p_file);

	if (p_hidden) {
		err = chflags(file.utf8().get_data(), st.st_flags | UF_HIDDEN);
	} else {
		err = chflags(file.utf8().get_data(), st.st_flags & ~UF_HIDDEN);
	}
	ERR_FAIL_COND_V_MSG(err, FAILED, "Failed to set attributes for: " + p_file);
	return OK;
#else
	return ERR_UNAVAILABLE;
#endif
}

bool FileAccessUnix::_get_read_only_attribute(const String &p_file) {
#if defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__APPLE__)
	String file = fix_path(p_file);

	struct stat st = {};
	int err = stat(file.utf8().get_data(), &st);
	ERR_FAIL_COND_V_MSG(err, false, "Failed to get attributes for: " + p_file);

	return st.st_flags & UF_IMMUTABLE;
#else
	return false;
#endif
}

Error FileAccessUnix::_set_read_only_attribute(const String &p_file, bool p_ro) {
#if defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__APPLE__)
	String file = fix_path(p_file);

	struct stat st = {};
	int err = stat(file.utf8().get_data(), &st);
	ERR_FAIL_COND_V_MSG(err, FAILED, "Failed to get attributes for: " + p_file);

	if (p_ro) {
		err = chflags(file.utf8().get_data(), st.st_flags | UF_IMMUTABLE);
	} else {
		err = chflags(file.utf8().get_data(), st.st_flags & ~UF_IMMUTABLE);
	}
	ERR_FAIL_COND_V_MSG(err, FAILED, "Failed to set attributes for: " + p_file);
	return OK;
#else
	return ERR_UNAVAILABLE;
#endif
}

PackedByteArray FileAccessUnix::_get_extended_attribute(const String &p_file, const String &p_attribute_name) {
	ERR_FAIL_COND_V(p_attribute_name.is_empty(), PackedByteArray());

	PackedByteArray data;
#if defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(WEB_ENABLED)
	// Not supported.
#elif defined(__APPLE__)
	String file = fix_path(p_file);
	CharString attr_name = p_attribute_name.utf8();
	ssize_t attr_size = getxattr(file.utf8().get_data(), attr_name.get_data(), nullptr, 0, 0, 0);
	if (attr_size <= 0) {
		return PackedByteArray();
	}

	data.resize(attr_size);
	attr_size = getxattr(file.utf8().get_data(), attr_name.get_data(), (void *)data.ptrw(), data.size(), 0, 0);
	ERR_FAIL_COND_V_MSG(attr_size != data.size(), PackedByteArray(), "Failed to set extended attributes for: " + p_file);
#else
	String file = fix_path(p_file);
	CharString attr_name = ("user." + p_attribute_name).utf8();
	ssize_t attr_size = getxattr(file.utf8().get_data(), attr_name.get_data(), nullptr, 0);
	if (attr_size <= 0) {
		return PackedByteArray();
	}

	data.resize(attr_size);
	attr_size = getxattr(file.utf8().get_data(), attr_name.get_data(), (void *)data.ptrw(), data.size());
	ERR_FAIL_COND_V_MSG(attr_size != data.size(), PackedByteArray(), "Failed to set extended attributes for: " + p_file);
#endif
	return data;
}

Error FileAccessUnix::_set_extended_attribute(const String &p_file, const String &p_attribute_name, const PackedByteArray &p_data) {
	ERR_FAIL_COND_V(p_attribute_name.is_empty(), FAILED);

#if defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(WEB_ENABLED)
	// Not supported.
#elif defined(__APPLE__)
	String file = fix_path(p_file);
	int err = setxattr(file.utf8().get_data(), p_attribute_name.utf8().get_data(), (const void *)p_data.ptr(), p_data.size(), 0, 0);
	if (err != 0) {
		return FAILED;
	}
#else
	String file = fix_path(p_file);
	int err = setxattr(file.utf8().get_data(), ("user." + p_attribute_name).utf8().get_data(), (const void *)p_data.ptr(), p_data.size(), 0);
	if (err != 0) {
		return FAILED;
	}
#endif
	return OK;
}

Error FileAccessUnix::_remove_extended_attribute(const String &p_file, const String &p_attribute_name) {
	ERR_FAIL_COND_V(p_attribute_name.is_empty(), FAILED);

#if defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(WEB_ENABLED)
	// Not supported.
#elif defined(__APPLE__)
	String file = fix_path(p_file);
	int err = removexattr(file.utf8().get_data(), p_attribute_name.utf8().get_data(), 0);
	if (err != 0) {
		return FAILED;
	}
#else
	String file = fix_path(p_file);
	int err = removexattr(file.utf8().get_data(), ("user." + p_attribute_name).utf8().get_data());
	if (err != 0) {
		return FAILED;
	}
#endif
	return OK;
}

PackedStringArray FileAccessUnix::_get_extended_attributes_list(const String &p_file) {
	PackedStringArray ret;
#if defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(WEB_ENABLED)
	// Not supported.
#elif defined(__APPLE__)
	String file = fix_path(p_file);
	size_t size = listxattr(file.utf8().get_data(), nullptr, 0, 0);
	if (size > 0) {
		PackedByteArray data;
		data.resize(size);
		listxattr(file.utf8().get_data(), (char *)data.ptrw(), data.size(), 0);
		int64_t start = 0;
		for (int64_t x = 0; x < data.size(); x++) {
			if (x != start && data[x] == 0) {
				ret.push_back(String::utf8((const char *)(data.ptr() + start), x - start));
				start = x + 1;
			}
		}
	}
#else
	String file = fix_path(p_file);
	size_t size = listxattr(file.utf8().get_data(), nullptr, 0);
	if (size > 0) {
		PackedByteArray data;
		data.resize(size);
		listxattr(file.utf8().get_data(), (char *)data.ptrw(), data.size());
		int64_t start = 0;
		for (int64_t x = 0; x < data.size(); x++) {
			if (x != start && data[x] == 0) {
				String name = String::utf8((const char *)(data.ptr() + start), x - start);
				if (name.begins_with("user.")) {
					ret.push_back(name.trim_prefix("user."));
				}
				start = x + 1;
			}
		}
	}
#endif
	return ret;
}

void FileAccessUnix::close() {
	_close();
}

FileAccessUnix::CloseNotificationFunc FileAccessUnix::close_notification_func = nullptr;

FileAccessUnix::~FileAccessUnix() {
	_close();
}

static const FileAccessOps *_get_file_access_unix_ops() {
	static const FileAccessOps s_ops = []() {
		FileAccessOps o;
		o.open_internal = [](void *d, const String &p, int m) { return static_cast<FileAccessUnix *>(d)->open_internal(p, m); };
		o.is_open = [](const void *d) { return static_cast<const FileAccessUnix *>(d)->is_open(); };
		o.get_path = [](const void *d) { return static_cast<const FileAccessUnix *>(d)->get_path(); };
		o.get_path_absolute = [](const void *d) { return static_cast<const FileAccessUnix *>(d)->get_path_absolute(); };
#if defined(TOOLS_ENABLED)
		o.get_real_path = [](const void *d) { return static_cast<const FileAccessUnix *>(d)->get_real_path(); };
#endif
		o.seek = [](void *d, uint64_t p) { static_cast<FileAccessUnix *>(d)->seek(p); };
		o.seek_end = [](void *d, int64_t p) { static_cast<FileAccessUnix *>(d)->seek_end(p); };
		o.get_position = [](const void *d) { return static_cast<const FileAccessUnix *>(d)->get_position(); };
		o.get_length = [](const void *d) { return static_cast<const FileAccessUnix *>(d)->get_length(); };
		o.eof_reached = [](const void *d) { return static_cast<const FileAccessUnix *>(d)->eof_reached(); };
		o.get_buffer = [](const void *d, uint8_t *dst, uint64_t len) { return static_cast<const FileAccessUnix *>(d)->get_buffer(dst, len); };
		o.get_error = [](const void *d) { return static_cast<const FileAccessUnix *>(d)->get_error(); };
		o.resize = [](void *d, int64_t len) { return static_cast<FileAccessUnix *>(d)->resize(len); };
		o.flush = [](void *d) { static_cast<FileAccessUnix *>(d)->flush(); };
		o.store_buffer = [](void *d, const uint8_t *src, uint64_t len) { return static_cast<FileAccessUnix *>(d)->store_buffer(src, len); };
		o.close = [](void *d) { static_cast<FileAccessUnix *>(d)->close(); };
		o.file_exists = [](void *d, const String &n) { return static_cast<FileAccessUnix *>(d)->file_exists(n); };
		o.get_modified_time = [](void *d, const String &f) { return static_cast<FileAccessUnix *>(d)->_get_modified_time(f); };
		o.get_access_time = [](void *d, const String &f) { return static_cast<FileAccessUnix *>(d)->_get_access_time(f); };
		o.get_size = [](void *d, const String &f) { return static_cast<FileAccessUnix *>(d)->_get_size(f); };
		o.get_unix_permissions = [](void *d, const String &f) { return static_cast<FileAccessUnix *>(d)->_get_unix_permissions(f); };
		o.set_unix_permissions = [](void *d, const String &f, uint32_t perm) { return static_cast<FileAccessUnix *>(d)->_set_unix_permissions(f, perm); };
		o.get_hidden_attribute = [](void *d, const String &f) { return static_cast<FileAccessUnix *>(d)->_get_hidden_attribute(f); };
		o.set_hidden_attribute = [](void *d, const String &f, bool h) { return static_cast<FileAccessUnix *>(d)->_set_hidden_attribute(f, h); };
		o.get_read_only_attribute = [](void *d, const String &f) { return static_cast<FileAccessUnix *>(d)->_get_read_only_attribute(f); };
		o.set_read_only_attribute = [](void *d, const String &f, bool ro) { return static_cast<FileAccessUnix *>(d)->_set_read_only_attribute(f, ro); };
		o.get_extended_attribute = [](void *d, const String &f, const String &a) { return static_cast<FileAccessUnix *>(d)->_get_extended_attribute(f, a); };
		o.set_extended_attribute = [](void *d, const String &f, const String &a, const Vector<uint8_t> &v) { return static_cast<FileAccessUnix *>(d)->_set_extended_attribute(f, a, v); };
		o.remove_extended_attribute = [](void *d, const String &f, const String &a) { return static_cast<FileAccessUnix *>(d)->_remove_extended_attribute(f, a); };
		o.get_extended_attributes_list = [](void *d, const String &f) { return static_cast<FileAccessUnix *>(d)->_get_extended_attributes_list(f); };
		o.destroy_backend = [](void *d) { memdelete(static_cast<FileAccessUnix *>(d)); };
		return o;
	}();
	return &s_ops;
}

Ref<FileAccess> FileAccessUnix::create() {
	Ref<FileAccess> fa;
	fa.instantiate();
	FileAccessUnix *backend = memnew(FileAccessUnix);
	backend->_owner = fa.ptr();
	fa->_bind_backend(_get_file_access_unix_ops(), backend);
	return fa;
}

#endif // UNIX_ENABLED

// ---------------------------------------------------------------------------
// Unix Pipe Access (FileAccessPipe)
// ---------------------------------------------------------------------------

#if defined(UNIX_ENABLED)

#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>

#ifndef _GNU_SOURCE
typedef typeof(void(int)) *sighandler_t;
#endif

Error FileAccessPipe::open_existing(int p_rfd, int p_wfd, bool p_blocking) {
	// Open pipe using handles created by pipe(fd) call in the OS.execute_with_pipe.
	_close();

	path_src = String();
	unlink_on_close = false;
	ERR_FAIL_COND_V_MSG(fd[0] >= 0 || fd[1] >= 0, ERR_ALREADY_IN_USE, "Pipe is already in use.");
	fd[0] = p_rfd;
	fd[1] = p_wfd;

	if (!p_blocking) {
		fcntl(fd[0], F_SETFL, fcntl(fd[0], F_GETFL) | O_NONBLOCK);
		fcntl(fd[1], F_SETFL, fcntl(fd[1], F_GETFL) | O_NONBLOCK);
	}

	last_error = OK;
	return OK;
}

Error FileAccessPipe::open_internal(const String &p_path, int p_mode_flags) {
	_close();

	path_src = p_path;
	ERR_FAIL_COND_V_MSG(fd[0] >= 0 || fd[1] >= 0, ERR_ALREADY_IN_USE, "Pipe is already in use.");

	path = String("/tmp/") + p_path.replace("pipe://", "").replace_char('/', '_');
	const CharString path_utf8 = path.utf8();

	struct stat st = {};
	int err = stat(path_utf8.get_data(), &st);
	if (err) {
		if (mkfifo(path_utf8.get_data(), 0600) != 0) {
			last_error = ERR_FILE_CANT_OPEN;
			return last_error;
		}
		unlink_on_close = true;
	} else {
		ERR_FAIL_COND_V_MSG(!S_ISFIFO(st.st_mode), ERR_ALREADY_IN_USE, "Pipe name is already used by file.");
	}

	int f = ::open(path_utf8.get_data(), O_RDWR | O_CLOEXEC | O_NONBLOCK);
	if (f < 0) {
		switch (errno) {
			case ENOENT: {
				last_error = ERR_FILE_NOT_FOUND;
			} break;
			default: {
				last_error = ERR_FILE_CANT_OPEN;
			} break;
		}
		return last_error;
	}

	// Set close on exec to avoid leaking it to subprocesses.
	fd[0] = f;
	fd[1] = f;

	last_error = OK;
	return OK;
}

void FileAccessPipe::_close() {
	if (fd[0] < 0) {
		return;
	}

	if (fd[1] != fd[0]) {
		::close(fd[1]);
	}
	::close(fd[0]);
	fd[0] = -1;
	fd[1] = -1;

	if (unlink_on_close) {
		::unlink(path.utf8().ptr());
	}
	unlink_on_close = false;
}

bool FileAccessPipe::is_open() const {
	return (fd[0] >= 0 || fd[1] >= 0);
}

String FileAccessPipe::get_path() const {
	return path_src;
}

String FileAccessPipe::get_path_absolute() const {
	return path_src;
}

uint64_t FileAccessPipe::get_length() const {
	ERR_FAIL_COND_V_MSG(fd[0] < 0, 0, "Pipe must be opened before use.");

	int buf_rem = 0;
	ERR_FAIL_COND_V(ioctl(fd[0], FIONREAD, &buf_rem) != 0, 0);
	return buf_rem;
}

uint64_t FileAccessPipe::get_buffer(uint8_t *p_dst, uint64_t p_length) const {
	ERR_FAIL_COND_V_MSG(fd[0] < 0, -1, "Pipe must be opened before use.");
	ERR_FAIL_COND_V(!p_dst && p_length > 0, -1);

	ssize_t read = ::read(fd[0], p_dst, p_length);
	if (read == -1) {
		last_error = ERR_FILE_CANT_READ;
		read = 0;
	} else if (read != (ssize_t)p_length) {
		last_error = ERR_FILE_CANT_READ;
	} else {
		last_error = OK;
	}
	return read;
}

Error FileAccessPipe::get_error() const {
	return last_error;
}

bool FileAccessPipe::store_buffer(const uint8_t *p_src, uint64_t p_length) {
	ERR_FAIL_COND_V_MSG(fd[1] < 0, false, "Pipe must be opened before use.");
	ERR_FAIL_COND_V(!p_src && p_length > 0, false);

	sighandler_t sig_pipe = signal(SIGPIPE, SIG_IGN);
	ssize_t ret = ::write(fd[1], p_src, p_length);
	signal(SIGPIPE, sig_pipe);

	if (ret != (ssize_t)p_length) {
		last_error = ERR_FILE_CANT_WRITE;
		return false;
	} else {
		last_error = OK;
		return true;
	}
}

void FileAccessPipe::close() {
	_close();
}

FileAccessPipe::~FileAccessPipe() {
	_close();
}

#endif // UNIX_ENABLED

// ---------------------------------------------------------------------------
// Unix IP Resolution & BSD Sockets (IP_Unix & NetSocket)
// ---------------------------------------------------------------------------

#if defined(UNIX_ENABLED) && !defined(UNIX_SOCKET_UNAVAILABLE)

#include <netdb.h>

#ifdef ANDROID_ENABLED
// We could drop this file once we up our API level to 24,
// where the NDK's ifaddrs.h supports to needed getifaddrs.
#include <thirdparty/misc/ifaddrs-android.h>
#else
#ifdef __FreeBSD__
#include <sys/types.h>
#endif
#include <ifaddrs.h>
#endif

#include <arpa/inet.h>
#include <sys/socket.h>

#ifdef __FreeBSD__
#include <netinet/in.h>
#endif

#include <net/if.h> // Order is important on OpenBSD, leave as last.

static IPAddress _unix_sockaddr2ip(struct sockaddr *p_addr) {
	IPAddress ip;

	if (p_addr->sa_family == AF_INET) {
		struct sockaddr_in *addr = (struct sockaddr_in *)p_addr;
		ip.set_ipv4((uint8_t *)&(addr->sin_addr));
	} else if (p_addr->sa_family == AF_INET6) {
		struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)p_addr;
		ip.set_ipv6(addr6->sin6_addr.s6_addr);
	}

	return ip;
}

void _ip_unix_resolve_hostname(
	List<IPAddress>& r_addresses, const String& p_hostname, IP::Type p_type)
{
	struct addrinfo hints;
	struct addrinfo* result = nullptr;

	memset(&hints, 0, sizeof(struct addrinfo));
	if (p_type == IP::TYPE_IPV4) {
		hints.ai_family = AF_INET;
	}
	else if (p_type == IP::TYPE_IPV6) {
		hints.ai_family = AF_INET6;
		hints.ai_flags = 0;
	}
	else {
		hints.ai_family = AF_UNSPEC;
		hints.ai_flags = AI_ADDRCONFIG;
	}
	hints.ai_flags &= ~AI_NUMERICHOST;

	int s = getaddrinfo(p_hostname.utf8().get_data(), nullptr, &hints, &result);
	if (s != 0) {
		print_verbose("getaddrinfo failed! Cannot resolve hostname.");
		return;
	}

	if (result == nullptr || result->ai_addr == nullptr) {
		print_verbose("Invalid response from getaddrinfo.");
		if (result) {
			freeaddrinfo(result);
		}
		return;
	}

	struct addrinfo *next = result;

	do {
		if (next->ai_addr == nullptr) {
			next = next->ai_next;
			continue;
		}
		IPAddress ip = _unix_sockaddr2ip(next->ai_addr);
		if (ip.is_valid() && !r_addresses.find(ip)) {
			r_addresses.push_back(ip);
		}
		next = next->ai_next;
	} while (next);

	freeaddrinfo(result);
}

void _ip_unix_get_local_interfaces(HashMap<String, IP::Interface_Info>* r_interfaces)
{
	struct ifaddrs* ifAddrStruct = nullptr;
	struct ifaddrs* ifa = nullptr;
	int family;

	getifaddrs(&ifAddrStruct);

	for (ifa = ifAddrStruct; ifa != nullptr; ifa = ifa->ifa_next) {
		if (!ifa->ifa_addr) {
			continue;
		}

		family = ifa->ifa_addr->sa_family;

		if (family != AF_INET && family != AF_INET6) {
			continue;
		}

		HashMap<String, IP::Interface_Info>::Iterator E = r_interfaces->find(ifa->ifa_name);
		if (!E) {
			IP::Interface_Info info;
			info.first.first = ifa->ifa_name;
			info.first.second = ifa->ifa_name;
			info.second.first = String::num_uint64(if_nametoindex(ifa->ifa_name));
			E = r_interfaces->insert(ifa->ifa_name, info);
			ERR_CONTINUE(!E);
		}

		IP::Interface_Info& info = E->value;
		info.second.second.push_front(_unix_sockaddr2ip(ifa->ifa_addr));
	}

	if (ifAddrStruct != nullptr) {
		freeifaddrs(ifAddrStruct);
	}
}



#endif // UNIX_ENABLED

// Some proprietary Unix-derived platforms don't expose Unix sockets
// so this allows skipping this file to reimplement this API differently.
#if defined(UNIX_ENABLED) && !defined(UNIX_SOCKET_UNAVAILABLE)

#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>

#ifdef WEB_ENABLED
#include <arpa/inet.h>
#endif

// BSD calls this flag IPV6_JOIN_GROUP
#if !defined(IPV6_ADD_MEMBERSHIP) && defined(IPV6_JOIN_GROUP)
#define IPV6_ADD_MEMBERSHIP IPV6_JOIN_GROUP
#endif
#if !defined(IPV6_DROP_MEMBERSHIP) && defined(IPV6_LEAVE_GROUP)
#define IPV6_DROP_MEMBERSHIP IPV6_LEAVE_GROUP
#endif

static size_t _unixsock_set_addr_storage(struct sockaddr_storage *p_addr, const IPAddress &p_ip, uint16_t p_port, IP::Type p_ip_type) {
	memset(p_addr, 0, sizeof(struct sockaddr_storage));
	if (p_ip_type == IP::TYPE_IPV6 || p_ip_type == IP::TYPE_ANY) { // IPv6 socket.

		// IPv6 only socket with IPv4 address.
		ERR_FAIL_COND_V(!p_ip.is_wildcard() && p_ip_type == IP::TYPE_IPV6 && p_ip.is_ipv4(), 0);

		struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)p_addr;
		addr6->sin6_family = AF_INET6;
		addr6->sin6_port = htons(p_port);
		if (p_ip.is_valid()) {
			memcpy(&addr6->sin6_addr.s6_addr, p_ip.get_ipv6(), 16);
		} else {
			addr6->sin6_addr = in6addr_any;
		}
		return sizeof(sockaddr_in6);
	} else { // IPv4 socket.

		// IPv4 socket with IPv6 address.
		ERR_FAIL_COND_V(!p_ip.is_wildcard() && !p_ip.is_ipv4(), 0);

		struct sockaddr_in *addr4 = (struct sockaddr_in *)p_addr;
		addr4->sin_family = AF_INET;
		addr4->sin_port = htons(p_port); // Short, network byte order.

		if (p_ip.is_valid()) {
			memcpy(&addr4->sin_addr.s_addr, p_ip.get_ipv4(), 4);
		} else {
			addr4->sin_addr.s_addr = INADDR_ANY;
		}

		return sizeof(sockaddr_in);
	}
}

static socklen_t _unixsock_set_sockaddr(struct sockaddr_un *p_addr, const CharString &p_path) {
	memset(p_addr, 0, sizeof(struct sockaddr_un));
	p_addr->sun_family = AF_UNIX;

	// Path must not exceed maximum path length for Unix domain socket
	size_t path_len = p_path.length();
	ERR_FAIL_COND_V(path_len >= sizeof(p_addr->sun_path) - 1, 0);

	// Regular file system socket
	memcpy(p_addr->sun_path, p_path.get_data(), path_len);
	p_addr->sun_path[path_len] = '\0';
	return sizeof(struct sockaddr_un);
}

static void _unixsock_set_ip_port(struct sockaddr_storage *p_addr, IPAddress *r_ip, uint16_t *r_port) {
	if (p_addr->ss_family == AF_INET) {
		struct sockaddr_in *addr4 = (struct sockaddr_in *)p_addr;
		if (r_ip) {
			r_ip->set_ipv4((uint8_t *)&(addr4->sin_addr.s_addr));
		}
		if (r_port) {
			*r_port = ntohs(addr4->sin_port);
		}
	} else if (p_addr->ss_family == AF_INET6) {
		struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)p_addr;
		if (r_ip) {
			r_ip->set_ipv6(addr6->sin6_addr.s6_addr);
		}
		if (r_port) {
			*r_port = ntohs(addr6->sin6_port);
		}
	}
}

Ref<NetSocket> NetSocket::_create_func() {
	return memnew(NetSocket);
}

void NetSocket::make_default() {
	_create = _create_func;
}

void NetSocket::cleanup() {
}

NetSocket::NetSocket() {
}

NetSocket::~NetSocket() {
	close();
}

// Silence a warning reported in GH-27594.
// EAGAIN and EWOULDBLOCK have the same value on most platforms, but it's not guaranteed.
VLTR_GCC_WARNING_PUSH_AND_IGNORE("-Wlogical-op")

NetSocket::NetError NetSocket::_get_socket_error() const {
	if (errno == EISCONN) {
		return ERR_NET_IS_CONNECTED;
	}
	if (errno == EINPROGRESS || errno == EALREADY) {
		return ERR_NET_IN_PROGRESS;
	}
	if (errno == EAGAIN || errno == EWOULDBLOCK) {
		return ERR_NET_WOULD_BLOCK;
	}
	if (errno == EADDRINUSE || errno == EINVAL || errno == EADDRNOTAVAIL) {
		return ERR_NET_ADDRESS_INVALID_OR_UNAVAILABLE;
	}
	if (errno == EACCES) {
		return ERR_NET_UNAUTHORIZED;
	}
	if (errno == ENOBUFS) {
		return ERR_NET_BUFFER_TOO_SMALL;
	}
	print_verbose("Socket error: " + itos(errno) + ".");
	return ERR_NET_OTHER;
}

VLTR_GCC_WARNING_POP

bool NetSocket::_can_use_ip(const IPAddress &p_ip, const bool p_for_bind) const {
	if (p_for_bind && !(p_ip.is_valid() || p_ip.is_wildcard())) {
		return false;
	} else if (!p_for_bind && !p_ip.is_valid()) {
		return false;
	}
	// Check if socket support this IP type.
	IP::Type type = p_ip.is_ipv4() ? IP::TYPE_IPV4 : IP::TYPE_IPV6;
	return !(_ip_type != IP::TYPE_ANY && !p_ip.is_wildcard() && _ip_type != type);
}

bool NetSocket::_can_use_path(const CharString &p_path) const {
	// Path must not exceed maximum path length for Unix domain socket
	return !p_path.is_empty() && (size_t)p_path.length() < sizeof(((sockaddr_un *)nullptr)->sun_path);
}

_FORCE_INLINE_ Error NetSocket::_change_multicast_group(IPAddress p_ip, String p_if_name, bool p_add) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(_family != Family::INET, ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(!_can_use_ip(p_ip, false), ERR_INVALID_PARAMETER);

	// Need to force level and af_family to IP(v4) when using dual stacking and provided multicast group is IPv4.
	IP::Type type = _ip_type == IP::TYPE_ANY && p_ip.is_ipv4() ? IP::TYPE_IPV4 : _ip_type;
	// This needs to be the proper level for the multicast group, no matter if the socket is dual stacking.
	int level = type == IP::TYPE_IPV4 ? IPPROTO_IP : IPPROTO_IPV6;
	int ret = -1;

	IPAddress if_ip;
	uint32_t if_v6id = 0;
	HashMap<String, IP::Interface_Info> if_info;
	IP::get_local_interfaces(&if_info);
	for (KeyValue<String, IP::Interface_Info> &E : if_info) {
		IP::Interface_Info &c = E.value;
		if (c.first.first != p_if_name) {
			continue;
		}

		if_v6id = (uint32_t)c.second.first.to_int();
		if (type == IP::TYPE_IPV6) {
			break; // IPv6 uses index.
		}

		for (const IPAddress &F : c.second.second) {
			if (!F.is_ipv4()) {
				continue; // Wrong IP type.
			}
			if_ip = F;
			break;
		}
		break;
	}

	if (level == IPPROTO_IP) {
		ERR_FAIL_COND_V(!if_ip.is_valid(), ERR_INVALID_PARAMETER);
		struct ip_mreq greq;
		int sock_opt = p_add ? IP_ADD_MEMBERSHIP : IP_DROP_MEMBERSHIP;
		memcpy(&greq.imr_multiaddr, p_ip.get_ipv4(), 4);
		memcpy(&greq.imr_interface, if_ip.get_ipv4(), 4);
		ret = setsockopt(_sock, level, sock_opt, (const char *)&greq, sizeof(greq));
	} else {
		struct ipv6_mreq greq;
		int sock_opt = p_add ? IPV6_ADD_MEMBERSHIP : IPV6_DROP_MEMBERSHIP;
		memcpy(&greq.ipv6mr_multiaddr, p_ip.get_ipv6(), 16);
		greq.ipv6mr_interface = if_v6id;
		ret = setsockopt(_sock, level, sock_opt, (const char *)&greq, sizeof(greq));
	}
	ERR_FAIL_COND_V(ret != 0, FAILED);

	return OK;
}

void NetSocket::_set_socket(int p_sock, IP::Type p_ip_type, bool p_is_stream) {
	_sock = p_sock;
	_ip_type = p_ip_type;
	_is_stream = p_is_stream;
	// Disable descriptor sharing with subprocesses.
	_set_close_exec_enabled(true);
}

void NetSocket::_set_close_exec_enabled(bool p_enabled) {
	// Enable close on exec to avoid sharing with subprocesses. Off by default on Windows.
	int opts = fcntl(_sock, F_GETFD);
	fcntl(_sock, F_SETFD, opts | FD_CLOEXEC);
}

Error NetSocket::_inet_open(Type p_sock_type, IP::Type &r_ip_type) {
	ERR_FAIL_COND_V(r_ip_type > IP::TYPE_ANY || r_ip_type < IP::TYPE_NONE, ERR_INVALID_PARAMETER);

#if defined(__OpenBSD__)
	// OpenBSD does not support dual stacking, fallback to IPv4 only.
	if (r_ip_type == IP::TYPE_ANY) {
		r_ip_type = IP::TYPE_IPV4;
	}
#endif

	int family = r_ip_type == IP::TYPE_IPV4 ? AF_INET : AF_INET6;
	int protocol = p_sock_type == TYPE_TCP ? IPPROTO_TCP : IPPROTO_UDP;
	int type = p_sock_type == TYPE_TCP ? SOCK_STREAM : SOCK_DGRAM;
	_sock = socket(family, type, protocol);

	if (_sock == -1 && r_ip_type == IP::TYPE_ANY) {
		// Careful here, changing the referenced parameter so the caller knows that we are using an IPv4 socket
		// in place of a dual stack one, and further calls to _set_sock_addr will work as expected.
		r_ip_type = IP::TYPE_IPV4;
		family = AF_INET;
		_sock = socket(family, type, protocol);
	}

	ERR_FAIL_COND_V(_sock == -1, FAILED);
	_ip_type = r_ip_type;
	_family = Family::INET;

	if (family == AF_INET6) {
		// Select IPv4 over IPv6 mapping.
		set_ipv6_only_enabled(r_ip_type != IP::TYPE_ANY);
	}

	if (protocol == IPPROTO_UDP) {
		// Make sure to disable broadcasting for UDP sockets.
		// Depending on the OS, this option might or might not be enabled by default. Let's normalize it.
		set_broadcasting_enabled(false);
	}

	_is_stream = p_sock_type == TYPE_TCP;

	// Disable descriptor sharing with subprocesses.
	_set_close_exec_enabled(true);

#if defined(SO_NOSIGPIPE)
	// Disable SIGPIPE (should only be relevant to stream sockets, but seems to affect UDP too on iOS).
	int par = 1;
	if (setsockopt(_sock, SOL_SOCKET, SO_NOSIGPIPE, &par, sizeof(int)) != 0) {
		print_verbose("Unable to turn off SIGPIPE on socket.");
	}
#endif
	return OK;
}

Error NetSocket::_unix_open() {
	_sock = socket(AF_UNIX, SOCK_STREAM, 0);
	ERR_FAIL_COND_V(_sock == -1, FAILED);

	_family = Family::UNIX;

	_set_close_exec_enabled(true);

#if defined(SO_NOSIGPIPE)
	// Disable SIGPIPE (should only be relevant to stream sockets, but seems to affect UDP too on iOS).
	int par = 1;
	if (setsockopt(_sock, SOL_SOCKET, SO_NOSIGPIPE, &par, sizeof(int)) != 0) {
		print_verbose("Unable to turn off SIGPIPE on socket.");
	}
#endif

	return OK;
}

Error NetSocket::open(NetSocket::Family p_family, NetSocket::Type p_sock_type, IP::Type &r_ip_type) {
	ERR_FAIL_COND_V(is_open(), ERR_ALREADY_IN_USE);

	switch (p_family) {
		case Family::INET:
			return _inet_open(p_sock_type, r_ip_type);
		case Family::UNIX:
			return _unix_open();
		case Family::NONE:
		default:
			return ERR_INVALID_PARAMETER;
	}
}

void NetSocket::close() {
	if (_sock != -1) {
		::close(_sock);

		if (_family == Family::UNIX) {
			if (_unlink_on_close) {
				::unlink(_unix_path.get_data());
				_unlink_on_close = false;
				_unix_path = CharString();
			}
		}
	}

	_sock = -1;
	_family = Family::NONE;
	_ip_type = IP::TYPE_NONE;
	_is_stream = false;
	if (multicast_lock_release_fn) {
		if (wants_broadcast) {
			multicast_lock_release_fn();
		}
		if (multicast_groups) {
			multicast_lock_release_fn();
		}
	}
	wants_broadcast = false;
	multicast_groups = 0;
}

Error NetSocket::_inet_bind(IPAddress p_addr, uint16_t p_port) {
	ERR_FAIL_COND_V(!_can_use_ip(p_addr, true), ERR_INVALID_PARAMETER);

	sockaddr_storage addr;
	size_t addr_size = _unixsock_set_addr_storage(&addr, p_addr, p_port, _ip_type);

	if (::bind(_sock, (struct sockaddr *)&addr, addr_size) != 0) {
		NetError err = _get_socket_error();
		print_verbose("Failed to bind socket. Error: " + itos(err) + ".");
		close();
		return ERR_UNAVAILABLE;
	}

	return OK;
}

Error NetSocket::_unix_bind(const CharString &p_path) {
	ERR_FAIL_COND_V(p_path.is_empty(), ERR_INVALID_PARAMETER);

	struct sockaddr_un addr;
	socklen_t addr_size = _unixsock_set_sockaddr(&addr, p_path);
	ERR_FAIL_COND_V(addr_size == 0, ERR_INVALID_PARAMETER);

	// If the socket file exists, attempt to remove it.
	if (access(p_path.get_data(), F_OK) == 0) {
		// Check if it's a socket
		struct stat st;
		if (stat(p_path.get_data(), &st) == 0) {
			if (S_ISSOCK(st.st_mode)) {
				// It is a socket, try to remove it.
				if (unlink(p_path.get_data()) != 0) {
					// Failed to remove existing socket file.
					return FAILED;
				}
			} else {
				// It's not a socket, don't remove it.
				return ERR_ALREADY_EXISTS;
			}
		}
	}

	_unlink_on_close = true;

	if (::bind(_sock, (struct sockaddr *)&addr, addr_size) != 0) {
		NetError err = _get_socket_error();
		print_verbose("Failed to bind socket. Error: " + itos(err) + ".");
		close();
		switch (err) {
			case ERR_NET_UNAUTHORIZED:
				return ERR_UNAUTHORIZED;
			default:
				return ERR_UNAVAILABLE;
		}
	}

	return OK;
}

Error NetSocket::bind(NetSocket::Address p_addr) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(_family != p_addr.get_family(), ERR_INVALID_PARAMETER);
	switch (p_addr.get_family()) {
		case Family::INET: {
			return _inet_bind(p_addr.ip(), p_addr.port());
		}
		case Family::UNIX: {
			_unix_path = p_addr.get_path();
			return _unix_bind(_unix_path);
		}
		case Family::NONE:
		default:
			return ERR_INVALID_PARAMETER;
	}
}

Error NetSocket::listen(int p_max_pending) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);

	if (::listen(_sock, p_max_pending) != 0) {
		_get_socket_error();
		print_verbose("Failed to listen from socket.");
		close();
		return FAILED;
	}

	return OK;
}

Error NetSocket::_inet_connect_to_host(IPAddress p_host, uint16_t p_port) {
	ERR_FAIL_COND_V(!_can_use_ip(p_host, false), ERR_INVALID_PARAMETER);

	struct sockaddr_storage addr;
	size_t addr_size = _unixsock_set_addr_storage(&addr, p_host, p_port, _ip_type);

	if (::connect(_sock, (struct sockaddr *)&addr, addr_size) != 0) {
		NetError err = _get_socket_error();

		switch (err) {
			// We are already connected.
			case ERR_NET_IS_CONNECTED:
				return OK;
			// Still waiting to connect, try again in a while.
			case ERR_NET_WOULD_BLOCK:
			case ERR_NET_IN_PROGRESS:
				return ERR_BUSY;
			default:
				print_verbose("Connection to remote host failed.");
				close();
				return FAILED;
		}
	}

	return OK;
}

Error NetSocket::_unix_connect_to_host(const CharString &p_path) {
	ERR_FAIL_COND_V(!_can_use_path(p_path), ERR_INVALID_PARAMETER);

	struct sockaddr_un addr;
	socklen_t addr_size = _unixsock_set_sockaddr(&addr, p_path);
	ERR_FAIL_COND_V(addr_size == 0, ERR_INVALID_PARAMETER);

	if (::connect(_sock, (struct sockaddr *)&addr, addr_size) != 0) {
		NetError err = _get_socket_error();
		switch (err) {
			case ERR_NET_ADDRESS_INVALID_OR_UNAVAILABLE:
				return ERR_INVALID_PARAMETER;
			// Still waiting to connect, try again in a while.
			case ERR_NET_WOULD_BLOCK:
			case ERR_NET_IN_PROGRESS:
				return ERR_BUSY;
			case ERR_NET_UNAUTHORIZED:
				return ERR_UNAUTHORIZED;
			default:
				print_verbose("Connection to host failed.");
				close();
				return FAILED;
		}
	}

	return OK;
}

Error NetSocket::connect_to_host(NetSocket::Address p_addr) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(_family != p_addr.get_family(), ERR_INVALID_PARAMETER);

	switch (p_addr.get_family()) {
		case Family::INET:
			return _inet_connect_to_host(p_addr.ip(), p_addr.port());
		case Family::UNIX:
			return _unix_connect_to_host(p_addr.get_path());
		case Family::NONE:
		default:
			return ERR_INVALID_PARAMETER;
	}
}

Error NetSocket::poll(PollType p_type, int p_timeout) const {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);

	struct pollfd pfd;
	pfd.fd = _sock;
	pfd.events = POLLIN;
	pfd.revents = 0;

	switch (p_type) {
		case POLL_TYPE_IN:
			pfd.events = POLLIN;
			break;
		case POLL_TYPE_OUT:
			pfd.events = POLLOUT;
			break;
		case POLL_TYPE_IN_OUT:
			pfd.events = POLLOUT | POLLIN;
	}

	int ret = ::poll(&pfd, 1, p_timeout);

	if (ret < 0 || pfd.revents & POLLERR) {
		_get_socket_error();
		print_verbose("Error when polling socket.");
		return FAILED;
	}

	if (ret == 0) {
		return ERR_BUSY;
	}

	return OK;
}

Error NetSocket::recv(uint8_t *p_buffer, int p_len, int &r_read) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);

	r_read = ::recv(_sock, p_buffer, p_len, 0);

	if (r_read < 0) {
		NetError err = _get_socket_error();
		if (err == ERR_NET_WOULD_BLOCK) {
			return ERR_BUSY;
		}

		if (err == ERR_NET_BUFFER_TOO_SMALL) {
			return ERR_OUT_OF_MEMORY;
		}

		return FAILED;
	}

	return OK;
}

Error NetSocket::recvfrom(uint8_t *p_buffer, int p_len, int &r_read, IPAddress &r_ip, uint16_t &r_port, bool p_peek) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(_family != Family::INET, ERR_UNAVAILABLE);

	struct sockaddr_storage from;
	socklen_t len = sizeof(struct sockaddr_storage);
	memset(&from, 0, len);

	r_read = ::recvfrom(_sock, p_buffer, p_len, p_peek ? MSG_PEEK : 0, (struct sockaddr *)&from, &len);

	if (r_read < 0) {
		NetError err = _get_socket_error();
		if (err == ERR_NET_WOULD_BLOCK) {
			return ERR_BUSY;
		}

		if (err == ERR_NET_BUFFER_TOO_SMALL) {
			return ERR_OUT_OF_MEMORY;
		}

		return FAILED;
	}

	if (from.ss_family == AF_INET) {
		struct sockaddr_in *sin_from = (struct sockaddr_in *)&from;
		r_ip.set_ipv4((uint8_t *)&sin_from->sin_addr);
		r_port = ntohs(sin_from->sin_port);
	} else if (from.ss_family == AF_INET6) {
		struct sockaddr_in6 *s6_from = (struct sockaddr_in6 *)&from;
		r_ip.set_ipv6((uint8_t *)&s6_from->sin6_addr);
		r_port = ntohs(s6_from->sin6_port);
	} else {
		// Unsupported socket family, should never happen.
		ERR_FAIL_V(FAILED);
	}

	return OK;
}

Error NetSocket::send(const uint8_t *p_buffer, int p_len, int &r_sent) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);

	int flags = 0;
#ifdef MSG_NOSIGNAL
	if (_is_stream || _family == Family::UNIX) {
		flags = MSG_NOSIGNAL;
	}
#endif
	r_sent = ::send(_sock, p_buffer, p_len, flags);

	if (r_sent < 0) {
		NetError err = _get_socket_error();
		if (err == ERR_NET_WOULD_BLOCK) {
			return ERR_BUSY;
		}
		if (err == ERR_NET_BUFFER_TOO_SMALL) {
			return ERR_OUT_OF_MEMORY;
		}

		return FAILED;
	}

	return OK;
}

Error NetSocket::sendto(const uint8_t *p_buffer, int p_len, int &r_sent, IPAddress p_ip, uint16_t p_port) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(_family != Family::INET, ERR_UNAVAILABLE);

	struct sockaddr_storage addr;
	size_t addr_size = _unixsock_set_addr_storage(&addr, p_ip, p_port, _ip_type);
	r_sent = ::sendto(_sock, p_buffer, p_len, 0, (struct sockaddr *)&addr, addr_size);

	if (r_sent < 0) {
		NetError err = _get_socket_error();
		if (err == ERR_NET_WOULD_BLOCK) {
			return ERR_BUSY;
		}
		if (err == ERR_NET_BUFFER_TOO_SMALL) {
			return ERR_OUT_OF_MEMORY;
		}

		return FAILED;
	}

	return OK;
}

Error NetSocket::set_broadcasting_enabled(bool p_enabled) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);
	// IPv6 has no broadcast support.
	if (_ip_type == IP::TYPE_IPV6) {
		return ERR_UNAVAILABLE;
	}

	int par = p_enabled ? 1 : 0;
	if (setsockopt(_sock, SOL_SOCKET, SO_BROADCAST, &par, sizeof(int)) != 0) {
		WARN_PRINT("Unable to change broadcast setting.");
		return FAILED;
	}
	if (p_enabled != wants_broadcast) {
		if (p_enabled && multicast_lock_acquire_fn) {
			multicast_lock_acquire_fn();
		} else if (!p_enabled && multicast_lock_release_fn) {
			multicast_lock_release_fn();
		}
		wants_broadcast = p_enabled;
	}
	return OK;
}

void NetSocket::set_blocking_enabled(bool p_enabled) {
	ERR_FAIL_COND(!is_open());

	int ret = 0;
	int opts = fcntl(_sock, F_GETFL);
	if (p_enabled) {
		ret = fcntl(_sock, F_SETFL, opts & ~O_NONBLOCK);
	} else {
		ret = fcntl(_sock, F_SETFL, opts | O_NONBLOCK);
	}

	if (ret != 0) {
		WARN_PRINT("Unable to change non-block mode.");
	}
}

void NetSocket::set_ipv6_only_enabled(bool p_enabled) {
	ERR_FAIL_COND(!is_open());
	// This option is only available in IPv6 sockets.
	ERR_FAIL_COND(_ip_type == IP::TYPE_IPV4);

	int par = p_enabled ? 1 : 0;
	if (setsockopt(_sock, IPPROTO_IPV6, IPV6_V6ONLY, &par, sizeof(int)) != 0) {
		WARN_PRINT("Unable to change IPv4 address mapping over IPv6 option.");
	}
}

void NetSocket::set_tcp_no_delay_enabled(bool p_enabled) {
	ERR_FAIL_COND(!is_open());
	ERR_FAIL_COND(!_is_stream); // Not TCP.

	int par = p_enabled ? 1 : 0;
	if (setsockopt(_sock, IPPROTO_TCP, TCP_NODELAY, &par, sizeof(int)) < 0) {
		WARN_PRINT("Unable to set TCP no delay option.");
	}
}

void NetSocket::set_reuse_address_enabled(bool p_enabled) {
	ERR_FAIL_COND(!is_open());

	int par = p_enabled ? 1 : 0;
	if (setsockopt(_sock, SOL_SOCKET, SO_REUSEADDR, &par, sizeof(int)) < 0) {
		WARN_PRINT("Unable to set socket REUSEADDR option.");
	}
}

bool NetSocket::is_open() const {
	return _sock != -1;
}

int NetSocket::get_available_bytes() const {
	ERR_FAIL_COND_V(!is_open(), -1);

	int len;
	int ret = ioctl(_sock, FIONREAD, &len);
	if (ret == -1) {
		_get_socket_error();
		print_verbose("Error when checking available bytes on socket.");
		return -1;
	}
	return len;
}

Error NetSocket::_inet_get_socket_address(IPAddress *r_ip, uint16_t *r_port) const {
	struct sockaddr_storage saddr;
	socklen_t len = sizeof(saddr);
	if (getsockname(_sock, (struct sockaddr *)&saddr, &len) != 0) {
		_get_socket_error();
		print_verbose("Error when reading local socket address.");
		return FAILED;
	}
	_unixsock_set_ip_port(&saddr, r_ip, r_port);
	return OK;
}

Error NetSocket::get_socket_address(NetSocket::Address *r_addr) const {
	ERR_FAIL_COND_V(!is_open(), FAILED);
	switch (_family) {
		case Family::INET: {
			IPAddress ip;
			uint16_t port = 0;
			Error res = _inet_get_socket_address(&ip, &port);
			ERR_FAIL_COND_V(res != OK, res);
			if (r_addr) {
				Address addr(ip, port);
				*r_addr = addr;
			}
		} break;
		case Family::UNIX: {
			if (r_addr) {
				*r_addr = Address(_unix_path);
			}
		} break;
		case Family::NONE:
		default:
			return FAILED;
	}

	return OK;
}

Ref<NetSocket> NetSocket::_inet_accept(IPAddress &r_ip, uint16_t &r_port) {
	struct sockaddr_storage their_addr;
	socklen_t size = sizeof(their_addr);
	int fd = ::accept(_sock, (struct sockaddr *)&their_addr, &size);
	if (fd == -1) {
		_get_socket_error();
		print_verbose("Error when accepting socket connection.");
		return Ref<NetSocket>();
	}

	_unixsock_set_ip_port(&their_addr, &r_ip, &r_port);

	Ref<NetSocket> ns;
	ns.instantiate();
	ns->_set_socket(fd, _ip_type, _is_stream);
	ns->set_blocking_enabled(false);
	return Ref<NetSocket>(ns);
}

Ref<NetSocket> NetSocket::_unix_accept() {
	struct sockaddr_un addr;
	socklen_t addr_len = sizeof(addr);

	int fd = ::accept(_sock, (struct sockaddr *)&addr, &addr_len);
	if (fd == -1) {
		_get_socket_error();
		print_verbose("Error when accepting socket connection.");
		return Ref<NetSocket>();
	}

	Ref<NetSocket> ret = memnew(NetSocket);
	ret->_sock = fd;
	ret->_family = _family;
	ret->_unix_path = _unix_path;
	ret->set_blocking_enabled(false);
	return Ref<NetSocket>(ret);
}

Ref<NetSocket> NetSocket::accept(NetSocket::Address &r_addr) {
	Ref<NetSocket> out;
	ERR_FAIL_COND_V(!is_open(), out);

	switch (_family) {
		case Family::INET: {
			IPAddress ip;
			uint16_t port;
			out = _inet_accept(ip, port);
			if (out.is_valid()) {
				r_addr = Address(ip, port);
			}
		} break;
		case Family::UNIX: {
			out = _unix_accept();
		} break;
		case Family::NONE:
		default:
			break;
	}
	return out;
}

Error NetSocket::join_multicast_group(const IPAddress &p_multi_address, const String &p_if_name) {
	Error err = _change_multicast_group(p_multi_address, p_if_name, true);
	if (err != OK) {
		return err;
	}
	if (!multicast_groups && multicast_lock_acquire_fn) {
		multicast_lock_acquire_fn();
	}
	multicast_groups++;
	return OK;
}

Error NetSocket::leave_multicast_group(const IPAddress &p_multi_address, const String &p_if_name) {
	Error err = _change_multicast_group(p_multi_address, p_if_name, false);
	if (err != OK) {
		return err;
	}
	ERR_FAIL_COND_V(multicast_groups == 0, ERR_BUG);
	multicast_groups--;
	if (!multicast_groups && multicast_lock_release_fn) {
		multicast_lock_release_fn();
	}
	return OK;
}

#endif // UNIX_ENABLED && !UNIX_SOCKET_UNAVAILABLE

#ifdef IPV6_ADD_MEMBERSHIP
#undef IPV6_ADD_MEMBERSHIP
#endif
#ifdef IPV6_DROP_MEMBERSHIP
#undef IPV6_DROP_MEMBERSHIP
#endif

// ---------------------------------------------------------------------------
// Posix Thread Naming
// ---------------------------------------------------------------------------

#if defined(UNIX_ENABLED)

#if defined(PLATFORM_THREAD_OVERRIDE) && defined(__APPLE__)
void init_thread_posix() {
}
#else

#ifdef PTHREAD_BSD_SET_NAME
#include <pthread_np.h>
#endif

static Error _unix_thread_set_name(const String &p_name) {
#ifdef PTHREAD_NO_RENAME
	return ERR_UNAVAILABLE;

#else

#ifdef PTHREAD_RENAME_SELF

	// check if thread is the same as caller
	int err = pthread_setname_np(p_name.utf8().get_data());

#else

	pthread_t running_thread = pthread_self();
#ifdef PTHREAD_BSD_SET_NAME
	pthread_set_name_np(running_thread, p_name.utf8().get_data());
	int err = 0; // Open/FreeBSD ignore errors in this function
#elif defined(PTHREAD_NETBSD_SET_NAME)
	int err = pthread_setname_np(running_thread, "%s", const_cast<char *>(p_name.utf8().get_data()));
#else
	int err = pthread_setname_np(running_thread, p_name.utf8().get_data());
#endif // PTHREAD_BSD_SET_NAME

#endif // PTHREAD_RENAME_SELF

	return err == 0 ? OK : ERR_INVALID_PARAMETER;

#endif // PTHREAD_NO_RENAME
}

void init_thread_posix() {
	Thread::_set_platform_functions(_unix_thread_set_name);
}

#endif // PLATFORM_THREAD_OVERRIDE && __APPLE__

#endif // UNIX_ENABLED
#endif // defined(UNIX_ENABLED)

// ---------------------------------------------------------------------------
// ALSA Audio Driver (AudioDriverALSA)
// ---------------------------------------------------------------------------

#ifdef ALSA_ENABLED

#ifdef SOWRAP_ENABLED
#ifndef DYLIBLOAD_WRAPPER_ASOUND
#define DYLIBLOAD_WRAPPER_ASOUND
// This file is generated. Do not edit!
// see https://github.com/hpvb/dynload-wrapper for details
// generated by generate-wrapper.py 0.3 on 2023-01-12 10:26:13
// flags: generate-wrapper.py --include ./thirdparty/linuxbsd_headers/alsa/asoundlib.h --sys-include "thirdparty/linuxbsd_headers/alsa/asoundlib.h" --soname libasound.so.2 --init-name asound --omit-prefix snd_pcm_sw_params_set_tstamp_type --omit-prefix snd_pcm_status_get_audio_htstamp_report --omit-prefix snd_pcm_sw_params_get_tstamp_type --omit-prefix snd_pcm_status_set_audio_htstamp_config --output-header ./drivers/alsa/asound-so_wrap.h --output-implementation ./drivers/alsa/asound-so_wrap.c
//
#include <stdint.h>

#define snd_asoundlib_version snd_asoundlib_version_dylibloader_orig_asound
#define snd_dlopen snd_dlopen_dylibloader_orig_asound
#define snd_dlsym snd_dlsym_dylibloader_orig_asound
#define snd_dlclose snd_dlclose_dylibloader_orig_asound
#define snd_async_add_handler snd_async_add_handler_dylibloader_orig_asound
#define snd_async_del_handler snd_async_del_handler_dylibloader_orig_asound
#define snd_async_handler_get_fd snd_async_handler_get_fd_dylibloader_orig_asound
#define snd_async_handler_get_signo snd_async_handler_get_signo_dylibloader_orig_asound
#define snd_async_handler_get_callback_private snd_async_handler_get_callback_private_dylibloader_orig_asound
#define snd_shm_area_create snd_shm_area_create_dylibloader_orig_asound
#define snd_shm_area_share snd_shm_area_share_dylibloader_orig_asound
#define snd_shm_area_destroy snd_shm_area_destroy_dylibloader_orig_asound
#define snd_user_file snd_user_file_dylibloader_orig_asound
#define snd_input_stdio_open snd_input_stdio_open_dylibloader_orig_asound
#define snd_input_stdio_attach snd_input_stdio_attach_dylibloader_orig_asound
#define snd_input_buffer_open snd_input_buffer_open_dylibloader_orig_asound
#define snd_input_close snd_input_close_dylibloader_orig_asound
#define snd_input_scanf snd_input_scanf_dylibloader_orig_asound
#define snd_input_gets snd_input_gets_dylibloader_orig_asound
#define snd_input_getc snd_input_getc_dylibloader_orig_asound
#define snd_input_ungetc snd_input_ungetc_dylibloader_orig_asound
#define snd_output_stdio_open snd_output_stdio_open_dylibloader_orig_asound
#define snd_output_stdio_attach snd_output_stdio_attach_dylibloader_orig_asound
#define snd_output_buffer_open snd_output_buffer_open_dylibloader_orig_asound
#define snd_output_buffer_string snd_output_buffer_string_dylibloader_orig_asound
#define snd_output_close snd_output_close_dylibloader_orig_asound
#define snd_output_printf snd_output_printf_dylibloader_orig_asound
#define snd_output_vprintf snd_output_vprintf_dylibloader_orig_asound
#define snd_output_puts snd_output_puts_dylibloader_orig_asound
#define snd_output_putc snd_output_putc_dylibloader_orig_asound
#define snd_output_flush snd_output_flush_dylibloader_orig_asound
#define snd_strerror snd_strerror_dylibloader_orig_asound
#define snd_lib_error_set_handler snd_lib_error_set_handler_dylibloader_orig_asound
#define snd_lib_error_set_local snd_lib_error_set_local_dylibloader_orig_asound
#define snd_config_top snd_config_top_dylibloader_orig_asound
#define snd_config_load snd_config_load_dylibloader_orig_asound
#define snd_config_load_override snd_config_load_override_dylibloader_orig_asound
#define snd_config_save snd_config_save_dylibloader_orig_asound
#define snd_config_update snd_config_update_dylibloader_orig_asound
#define snd_config_update_r snd_config_update_r_dylibloader_orig_asound
#define snd_config_update_free snd_config_update_free_dylibloader_orig_asound
#define snd_config_update_free_global snd_config_update_free_global_dylibloader_orig_asound
#define snd_config_update_ref snd_config_update_ref_dylibloader_orig_asound
#define snd_config_ref snd_config_ref_dylibloader_orig_asound
#define snd_config_unref snd_config_unref_dylibloader_orig_asound
#define snd_config_search snd_config_search_dylibloader_orig_asound
#define snd_config_searchv snd_config_searchv_dylibloader_orig_asound
#define snd_config_search_definition snd_config_search_definition_dylibloader_orig_asound
#define snd_config_expand snd_config_expand_dylibloader_orig_asound
#define snd_config_evaluate snd_config_evaluate_dylibloader_orig_asound
#define snd_config_add snd_config_add_dylibloader_orig_asound
#define snd_config_delete snd_config_delete_dylibloader_orig_asound
#define snd_config_delete_compound_members snd_config_delete_compound_members_dylibloader_orig_asound
#define snd_config_copy snd_config_copy_dylibloader_orig_asound
#define snd_config_make snd_config_make_dylibloader_orig_asound
#define snd_config_make_integer snd_config_make_integer_dylibloader_orig_asound
#define snd_config_make_integer64 snd_config_make_integer64_dylibloader_orig_asound
#define snd_config_make_real snd_config_make_real_dylibloader_orig_asound
#define snd_config_make_string snd_config_make_string_dylibloader_orig_asound
#define snd_config_make_pointer snd_config_make_pointer_dylibloader_orig_asound
#define snd_config_make_compound snd_config_make_compound_dylibloader_orig_asound
#define snd_config_imake_integer snd_config_imake_integer_dylibloader_orig_asound
#define snd_config_imake_integer64 snd_config_imake_integer64_dylibloader_orig_asound
#define snd_config_imake_real snd_config_imake_real_dylibloader_orig_asound
#define snd_config_imake_string snd_config_imake_string_dylibloader_orig_asound
#define snd_config_imake_safe_string snd_config_imake_safe_string_dylibloader_orig_asound
#define snd_config_imake_pointer snd_config_imake_pointer_dylibloader_orig_asound
#define snd_config_get_type snd_config_get_type_dylibloader_orig_asound
#define snd_config_set_id snd_config_set_id_dylibloader_orig_asound
#define snd_config_set_integer snd_config_set_integer_dylibloader_orig_asound
#define snd_config_set_integer64 snd_config_set_integer64_dylibloader_orig_asound
#define snd_config_set_real snd_config_set_real_dylibloader_orig_asound
#define snd_config_set_string snd_config_set_string_dylibloader_orig_asound
#define snd_config_set_ascii snd_config_set_ascii_dylibloader_orig_asound
#define snd_config_set_pointer snd_config_set_pointer_dylibloader_orig_asound
#define snd_config_get_id snd_config_get_id_dylibloader_orig_asound
#define snd_config_get_integer snd_config_get_integer_dylibloader_orig_asound
#define snd_config_get_integer64 snd_config_get_integer64_dylibloader_orig_asound
#define snd_config_get_real snd_config_get_real_dylibloader_orig_asound
#define snd_config_get_ireal snd_config_get_ireal_dylibloader_orig_asound
#define snd_config_get_string snd_config_get_string_dylibloader_orig_asound
#define snd_config_get_ascii snd_config_get_ascii_dylibloader_orig_asound
#define snd_config_get_pointer snd_config_get_pointer_dylibloader_orig_asound
#define snd_config_test_id snd_config_test_id_dylibloader_orig_asound
#define snd_config_iterator_first snd_config_iterator_first_dylibloader_orig_asound
#define snd_config_iterator_next snd_config_iterator_next_dylibloader_orig_asound
#define snd_config_iterator_end snd_config_iterator_end_dylibloader_orig_asound
#define snd_config_iterator_entry snd_config_iterator_entry_dylibloader_orig_asound
#define snd_config_get_bool_ascii snd_config_get_bool_ascii_dylibloader_orig_asound
#define snd_config_get_bool snd_config_get_bool_dylibloader_orig_asound
#define snd_config_get_ctl_iface_ascii snd_config_get_ctl_iface_ascii_dylibloader_orig_asound
#define snd_config_get_ctl_iface snd_config_get_ctl_iface_dylibloader_orig_asound
#define snd_names_list snd_names_list_dylibloader_orig_asound
#define snd_names_list_free snd_names_list_free_dylibloader_orig_asound
#define snd_pcm_open snd_pcm_open_dylibloader_orig_asound
#define snd_pcm_open_lconf snd_pcm_open_lconf_dylibloader_orig_asound
#define snd_pcm_open_fallback snd_pcm_open_fallback_dylibloader_orig_asound
#define snd_pcm_close snd_pcm_close_dylibloader_orig_asound
#define snd_pcm_name snd_pcm_name_dylibloader_orig_asound
#define snd_pcm_type snd_pcm_type_dylibloader_orig_asound
#define snd_pcm_stream snd_pcm_stream_dylibloader_orig_asound
#define snd_pcm_poll_descriptors_count snd_pcm_poll_descriptors_count_dylibloader_orig_asound
#define snd_pcm_poll_descriptors snd_pcm_poll_descriptors_dylibloader_orig_asound
#define snd_pcm_poll_descriptors_revents snd_pcm_poll_descriptors_revents_dylibloader_orig_asound
#define snd_pcm_nonblock snd_pcm_nonblock_dylibloader_orig_asound
#define snd_async_add_pcm_handler snd_async_add_pcm_handler_dylibloader_orig_asound
#define snd_async_handler_get_pcm snd_async_handler_get_pcm_dylibloader_orig_asound
#define snd_pcm_info snd_pcm_info_dylibloader_orig_asound
#define snd_pcm_hw_params_current snd_pcm_hw_params_current_dylibloader_orig_asound
#define snd_pcm_hw_params snd_pcm_hw_params_dylibloader_orig_asound
#define snd_pcm_hw_free snd_pcm_hw_free_dylibloader_orig_asound
#define snd_pcm_sw_params_current snd_pcm_sw_params_current_dylibloader_orig_asound
#define snd_pcm_sw_params snd_pcm_sw_params_dylibloader_orig_asound
#define snd_pcm_prepare snd_pcm_prepare_dylibloader_orig_asound
#define snd_pcm_reset snd_pcm_reset_dylibloader_orig_asound
#define snd_pcm_status snd_pcm_status_dylibloader_orig_asound
#define snd_pcm_start snd_pcm_start_dylibloader_orig_asound
#define snd_pcm_drop snd_pcm_drop_dylibloader_orig_asound
#define snd_pcm_drain snd_pcm_drain_dylibloader_orig_asound
#define snd_pcm_pause snd_pcm_pause_dylibloader_orig_asound
#define snd_pcm_state snd_pcm_state_dylibloader_orig_asound
#define snd_pcm_hwsync snd_pcm_hwsync_dylibloader_orig_asound
#define snd_pcm_delay snd_pcm_delay_dylibloader_orig_asound
#define snd_pcm_resume snd_pcm_resume_dylibloader_orig_asound
#define snd_pcm_htimestamp snd_pcm_htimestamp_dylibloader_orig_asound
#define snd_pcm_avail snd_pcm_avail_dylibloader_orig_asound
#define snd_pcm_avail_update snd_pcm_avail_update_dylibloader_orig_asound
#define snd_pcm_avail_delay snd_pcm_avail_delay_dylibloader_orig_asound
#define snd_pcm_rewindable snd_pcm_rewindable_dylibloader_orig_asound
#define snd_pcm_rewind snd_pcm_rewind_dylibloader_orig_asound
#define snd_pcm_forwardable snd_pcm_forwardable_dylibloader_orig_asound
#define snd_pcm_forward snd_pcm_forward_dylibloader_orig_asound
#define snd_pcm_writei snd_pcm_writei_dylibloader_orig_asound
#define snd_pcm_readi snd_pcm_readi_dylibloader_orig_asound
#define snd_pcm_writen snd_pcm_writen_dylibloader_orig_asound
#define snd_pcm_readn snd_pcm_readn_dylibloader_orig_asound
#define snd_pcm_wait snd_pcm_wait_dylibloader_orig_asound
#define snd_pcm_link snd_pcm_link_dylibloader_orig_asound
#define snd_pcm_unlink snd_pcm_unlink_dylibloader_orig_asound
#define snd_pcm_query_chmaps snd_pcm_query_chmaps_dylibloader_orig_asound
#define snd_pcm_query_chmaps_from_hw snd_pcm_query_chmaps_from_hw_dylibloader_orig_asound
#define snd_pcm_free_chmaps snd_pcm_free_chmaps_dylibloader_orig_asound
#define snd_pcm_get_chmap snd_pcm_get_chmap_dylibloader_orig_asound
#define snd_pcm_set_chmap snd_pcm_set_chmap_dylibloader_orig_asound
#define snd_pcm_chmap_type_name snd_pcm_chmap_type_name_dylibloader_orig_asound
#define snd_pcm_chmap_name snd_pcm_chmap_name_dylibloader_orig_asound
#define snd_pcm_chmap_long_name snd_pcm_chmap_long_name_dylibloader_orig_asound
#define snd_pcm_chmap_print snd_pcm_chmap_print_dylibloader_orig_asound
#define snd_pcm_chmap_from_string snd_pcm_chmap_from_string_dylibloader_orig_asound
#define snd_pcm_chmap_parse_string snd_pcm_chmap_parse_string_dylibloader_orig_asound
#define snd_pcm_recover snd_pcm_recover_dylibloader_orig_asound
#define snd_pcm_set_params snd_pcm_set_params_dylibloader_orig_asound
#define snd_pcm_get_params snd_pcm_get_params_dylibloader_orig_asound
#define snd_pcm_info_sizeof snd_pcm_info_sizeof_dylibloader_orig_asound
#define snd_pcm_info_malloc snd_pcm_info_malloc_dylibloader_orig_asound
#define snd_pcm_info_free snd_pcm_info_free_dylibloader_orig_asound
#define snd_pcm_info_copy snd_pcm_info_copy_dylibloader_orig_asound
#define snd_pcm_info_get_device snd_pcm_info_get_device_dylibloader_orig_asound
#define snd_pcm_info_get_subdevice snd_pcm_info_get_subdevice_dylibloader_orig_asound
#define snd_pcm_info_get_stream snd_pcm_info_get_stream_dylibloader_orig_asound
#define snd_pcm_info_get_card snd_pcm_info_get_card_dylibloader_orig_asound
#define snd_pcm_info_get_id snd_pcm_info_get_id_dylibloader_orig_asound
#define snd_pcm_info_get_name snd_pcm_info_get_name_dylibloader_orig_asound
#define snd_pcm_info_get_subdevice_name snd_pcm_info_get_subdevice_name_dylibloader_orig_asound
#define snd_pcm_info_get_class snd_pcm_info_get_class_dylibloader_orig_asound
#define snd_pcm_info_get_subclass snd_pcm_info_get_subclass_dylibloader_orig_asound
#define snd_pcm_info_get_subdevices_count snd_pcm_info_get_subdevices_count_dylibloader_orig_asound
#define snd_pcm_info_get_subdevices_avail snd_pcm_info_get_subdevices_avail_dylibloader_orig_asound
#define snd_pcm_info_get_sync snd_pcm_info_get_sync_dylibloader_orig_asound
#define snd_pcm_info_set_device snd_pcm_info_set_device_dylibloader_orig_asound
#define snd_pcm_info_set_subdevice snd_pcm_info_set_subdevice_dylibloader_orig_asound
#define snd_pcm_info_set_stream snd_pcm_info_set_stream_dylibloader_orig_asound
#define snd_pcm_hw_params_any snd_pcm_hw_params_any_dylibloader_orig_asound
#define snd_pcm_hw_params_can_mmap_sample_resolution snd_pcm_hw_params_can_mmap_sample_resolution_dylibloader_orig_asound
#define snd_pcm_hw_params_is_double snd_pcm_hw_params_is_double_dylibloader_orig_asound
#define snd_pcm_hw_params_is_batch snd_pcm_hw_params_is_batch_dylibloader_orig_asound
#define snd_pcm_hw_params_is_block_transfer snd_pcm_hw_params_is_block_transfer_dylibloader_orig_asound
#define snd_pcm_hw_params_is_monotonic snd_pcm_hw_params_is_monotonic_dylibloader_orig_asound
#define snd_pcm_hw_params_can_overrange snd_pcm_hw_params_can_overrange_dylibloader_orig_asound
#define snd_pcm_hw_params_can_pause snd_pcm_hw_params_can_pause_dylibloader_orig_asound
#define snd_pcm_hw_params_can_resume snd_pcm_hw_params_can_resume_dylibloader_orig_asound
#define snd_pcm_hw_params_is_half_duplex snd_pcm_hw_params_is_half_duplex_dylibloader_orig_asound
#define snd_pcm_hw_params_is_joint_duplex snd_pcm_hw_params_is_joint_duplex_dylibloader_orig_asound
#define snd_pcm_hw_params_can_sync_start snd_pcm_hw_params_can_sync_start_dylibloader_orig_asound
#define snd_pcm_hw_params_can_disable_period_wakeup snd_pcm_hw_params_can_disable_period_wakeup_dylibloader_orig_asound
#define snd_pcm_hw_params_supports_audio_wallclock_ts snd_pcm_hw_params_supports_audio_wallclock_ts_dylibloader_orig_asound
#define snd_pcm_hw_params_supports_audio_ts_type snd_pcm_hw_params_supports_audio_ts_type_dylibloader_orig_asound
#define snd_pcm_hw_params_get_rate_numden snd_pcm_hw_params_get_rate_numden_dylibloader_orig_asound
#define snd_pcm_hw_params_get_sbits snd_pcm_hw_params_get_sbits_dylibloader_orig_asound
#define snd_pcm_hw_params_get_fifo_size snd_pcm_hw_params_get_fifo_size_dylibloader_orig_asound
#define snd_pcm_hw_params_sizeof snd_pcm_hw_params_sizeof_dylibloader_orig_asound
#define snd_pcm_hw_params_malloc snd_pcm_hw_params_malloc_dylibloader_orig_asound
#define snd_pcm_hw_params_free snd_pcm_hw_params_free_dylibloader_orig_asound
#define snd_pcm_hw_params_copy snd_pcm_hw_params_copy_dylibloader_orig_asound
#define snd_pcm_hw_params_get_access snd_pcm_hw_params_get_access_dylibloader_orig_asound
#define snd_pcm_hw_params_test_access snd_pcm_hw_params_test_access_dylibloader_orig_asound
#define snd_pcm_hw_params_set_access snd_pcm_hw_params_set_access_dylibloader_orig_asound
#define snd_pcm_hw_params_set_access_first snd_pcm_hw_params_set_access_first_dylibloader_orig_asound
#define snd_pcm_hw_params_set_access_last snd_pcm_hw_params_set_access_last_dylibloader_orig_asound
#define snd_pcm_hw_params_set_access_mask snd_pcm_hw_params_set_access_mask_dylibloader_orig_asound
#define snd_pcm_hw_params_get_access_mask snd_pcm_hw_params_get_access_mask_dylibloader_orig_asound
#define snd_pcm_hw_params_get_format snd_pcm_hw_params_get_format_dylibloader_orig_asound
#define snd_pcm_hw_params_test_format snd_pcm_hw_params_test_format_dylibloader_orig_asound
#define snd_pcm_hw_params_set_format snd_pcm_hw_params_set_format_dylibloader_orig_asound
#define snd_pcm_hw_params_set_format_first snd_pcm_hw_params_set_format_first_dylibloader_orig_asound
#define snd_pcm_hw_params_set_format_last snd_pcm_hw_params_set_format_last_dylibloader_orig_asound
#define snd_pcm_hw_params_set_format_mask snd_pcm_hw_params_set_format_mask_dylibloader_orig_asound
#define snd_pcm_hw_params_get_format_mask snd_pcm_hw_params_get_format_mask_dylibloader_orig_asound
#define snd_pcm_hw_params_get_subformat snd_pcm_hw_params_get_subformat_dylibloader_orig_asound
#define snd_pcm_hw_params_test_subformat snd_pcm_hw_params_test_subformat_dylibloader_orig_asound
#define snd_pcm_hw_params_set_subformat snd_pcm_hw_params_set_subformat_dylibloader_orig_asound
#define snd_pcm_hw_params_set_subformat_first snd_pcm_hw_params_set_subformat_first_dylibloader_orig_asound
#define snd_pcm_hw_params_set_subformat_last snd_pcm_hw_params_set_subformat_last_dylibloader_orig_asound
#define snd_pcm_hw_params_set_subformat_mask snd_pcm_hw_params_set_subformat_mask_dylibloader_orig_asound
#define snd_pcm_hw_params_get_subformat_mask snd_pcm_hw_params_get_subformat_mask_dylibloader_orig_asound
#define snd_pcm_hw_params_get_channels snd_pcm_hw_params_get_channels_dylibloader_orig_asound
#define snd_pcm_hw_params_get_channels_min snd_pcm_hw_params_get_channels_min_dylibloader_orig_asound
#define snd_pcm_hw_params_get_channels_max snd_pcm_hw_params_get_channels_max_dylibloader_orig_asound
#define snd_pcm_hw_params_test_channels snd_pcm_hw_params_test_channels_dylibloader_orig_asound
#define snd_pcm_hw_params_set_channels snd_pcm_hw_params_set_channels_dylibloader_orig_asound
#define snd_pcm_hw_params_set_channels_min snd_pcm_hw_params_set_channels_min_dylibloader_orig_asound
#define snd_pcm_hw_params_set_channels_max snd_pcm_hw_params_set_channels_max_dylibloader_orig_asound
#define snd_pcm_hw_params_set_channels_minmax snd_pcm_hw_params_set_channels_minmax_dylibloader_orig_asound
#define snd_pcm_hw_params_set_channels_near snd_pcm_hw_params_set_channels_near_dylibloader_orig_asound
#define snd_pcm_hw_params_set_channels_first snd_pcm_hw_params_set_channels_first_dylibloader_orig_asound
#define snd_pcm_hw_params_set_channels_last snd_pcm_hw_params_set_channels_last_dylibloader_orig_asound
#define snd_pcm_hw_params_get_rate snd_pcm_hw_params_get_rate_dylibloader_orig_asound
#define snd_pcm_hw_params_get_rate_min snd_pcm_hw_params_get_rate_min_dylibloader_orig_asound
#define snd_pcm_hw_params_get_rate_max snd_pcm_hw_params_get_rate_max_dylibloader_orig_asound
#define snd_pcm_hw_params_test_rate snd_pcm_hw_params_test_rate_dylibloader_orig_asound
#define snd_pcm_hw_params_set_rate snd_pcm_hw_params_set_rate_dylibloader_orig_asound
#define snd_pcm_hw_params_set_rate_min snd_pcm_hw_params_set_rate_min_dylibloader_orig_asound
#define snd_pcm_hw_params_set_rate_max snd_pcm_hw_params_set_rate_max_dylibloader_orig_asound
#define snd_pcm_hw_params_set_rate_minmax snd_pcm_hw_params_set_rate_minmax_dylibloader_orig_asound
#define snd_pcm_hw_params_set_rate_near snd_pcm_hw_params_set_rate_near_dylibloader_orig_asound
#define snd_pcm_hw_params_set_rate_first snd_pcm_hw_params_set_rate_first_dylibloader_orig_asound
#define snd_pcm_hw_params_set_rate_last snd_pcm_hw_params_set_rate_last_dylibloader_orig_asound
#define snd_pcm_hw_params_set_rate_resample snd_pcm_hw_params_set_rate_resample_dylibloader_orig_asound
#define snd_pcm_hw_params_get_rate_resample snd_pcm_hw_params_get_rate_resample_dylibloader_orig_asound
#define snd_pcm_hw_params_set_export_buffer snd_pcm_hw_params_set_export_buffer_dylibloader_orig_asound
#define snd_pcm_hw_params_get_export_buffer snd_pcm_hw_params_get_export_buffer_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_wakeup snd_pcm_hw_params_set_period_wakeup_dylibloader_orig_asound
#define snd_pcm_hw_params_get_period_wakeup snd_pcm_hw_params_get_period_wakeup_dylibloader_orig_asound
#define snd_pcm_hw_params_get_period_time snd_pcm_hw_params_get_period_time_dylibloader_orig_asound
#define snd_pcm_hw_params_get_period_time_min snd_pcm_hw_params_get_period_time_min_dylibloader_orig_asound
#define snd_pcm_hw_params_get_period_time_max snd_pcm_hw_params_get_period_time_max_dylibloader_orig_asound
#define snd_pcm_hw_params_test_period_time snd_pcm_hw_params_test_period_time_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_time snd_pcm_hw_params_set_period_time_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_time_min snd_pcm_hw_params_set_period_time_min_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_time_max snd_pcm_hw_params_set_period_time_max_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_time_minmax snd_pcm_hw_params_set_period_time_minmax_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_time_near snd_pcm_hw_params_set_period_time_near_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_time_first snd_pcm_hw_params_set_period_time_first_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_time_last snd_pcm_hw_params_set_period_time_last_dylibloader_orig_asound
#define snd_pcm_hw_params_get_period_size snd_pcm_hw_params_get_period_size_dylibloader_orig_asound
#define snd_pcm_hw_params_get_period_size_min snd_pcm_hw_params_get_period_size_min_dylibloader_orig_asound
#define snd_pcm_hw_params_get_period_size_max snd_pcm_hw_params_get_period_size_max_dylibloader_orig_asound
#define snd_pcm_hw_params_test_period_size snd_pcm_hw_params_test_period_size_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_size snd_pcm_hw_params_set_period_size_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_size_min snd_pcm_hw_params_set_period_size_min_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_size_max snd_pcm_hw_params_set_period_size_max_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_size_minmax snd_pcm_hw_params_set_period_size_minmax_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_size_near snd_pcm_hw_params_set_period_size_near_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_size_first snd_pcm_hw_params_set_period_size_first_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_size_last snd_pcm_hw_params_set_period_size_last_dylibloader_orig_asound
#define snd_pcm_hw_params_set_period_size_integer snd_pcm_hw_params_set_period_size_integer_dylibloader_orig_asound
#define snd_pcm_hw_params_get_periods snd_pcm_hw_params_get_periods_dylibloader_orig_asound
#define snd_pcm_hw_params_get_periods_min snd_pcm_hw_params_get_periods_min_dylibloader_orig_asound
#define snd_pcm_hw_params_get_periods_max snd_pcm_hw_params_get_periods_max_dylibloader_orig_asound
#define snd_pcm_hw_params_test_periods snd_pcm_hw_params_test_periods_dylibloader_orig_asound
#define snd_pcm_hw_params_set_periods snd_pcm_hw_params_set_periods_dylibloader_orig_asound
#define snd_pcm_hw_params_set_periods_min snd_pcm_hw_params_set_periods_min_dylibloader_orig_asound
#define snd_pcm_hw_params_set_periods_max snd_pcm_hw_params_set_periods_max_dylibloader_orig_asound
#define snd_pcm_hw_params_set_periods_minmax snd_pcm_hw_params_set_periods_minmax_dylibloader_orig_asound
#define snd_pcm_hw_params_set_periods_near snd_pcm_hw_params_set_periods_near_dylibloader_orig_asound
#define snd_pcm_hw_params_set_periods_first snd_pcm_hw_params_set_periods_first_dylibloader_orig_asound
#define snd_pcm_hw_params_set_periods_last snd_pcm_hw_params_set_periods_last_dylibloader_orig_asound
#define snd_pcm_hw_params_set_periods_integer snd_pcm_hw_params_set_periods_integer_dylibloader_orig_asound
#define snd_pcm_hw_params_get_buffer_time snd_pcm_hw_params_get_buffer_time_dylibloader_orig_asound
#define snd_pcm_hw_params_get_buffer_time_min snd_pcm_hw_params_get_buffer_time_min_dylibloader_orig_asound
#define snd_pcm_hw_params_get_buffer_time_max snd_pcm_hw_params_get_buffer_time_max_dylibloader_orig_asound
#define snd_pcm_hw_params_test_buffer_time snd_pcm_hw_params_test_buffer_time_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_time snd_pcm_hw_params_set_buffer_time_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_time_min snd_pcm_hw_params_set_buffer_time_min_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_time_max snd_pcm_hw_params_set_buffer_time_max_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_time_minmax snd_pcm_hw_params_set_buffer_time_minmax_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_time_near snd_pcm_hw_params_set_buffer_time_near_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_time_first snd_pcm_hw_params_set_buffer_time_first_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_time_last snd_pcm_hw_params_set_buffer_time_last_dylibloader_orig_asound
#define snd_pcm_hw_params_get_buffer_size snd_pcm_hw_params_get_buffer_size_dylibloader_orig_asound
#define snd_pcm_hw_params_get_buffer_size_min snd_pcm_hw_params_get_buffer_size_min_dylibloader_orig_asound
#define snd_pcm_hw_params_get_buffer_size_max snd_pcm_hw_params_get_buffer_size_max_dylibloader_orig_asound
#define snd_pcm_hw_params_test_buffer_size snd_pcm_hw_params_test_buffer_size_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_size snd_pcm_hw_params_set_buffer_size_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_size_min snd_pcm_hw_params_set_buffer_size_min_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_size_max snd_pcm_hw_params_set_buffer_size_max_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_size_minmax snd_pcm_hw_params_set_buffer_size_minmax_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_size_near snd_pcm_hw_params_set_buffer_size_near_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_size_first snd_pcm_hw_params_set_buffer_size_first_dylibloader_orig_asound
#define snd_pcm_hw_params_set_buffer_size_last snd_pcm_hw_params_set_buffer_size_last_dylibloader_orig_asound
#define snd_pcm_hw_params_get_min_align snd_pcm_hw_params_get_min_align_dylibloader_orig_asound
#define snd_pcm_sw_params_sizeof snd_pcm_sw_params_sizeof_dylibloader_orig_asound
#define snd_pcm_sw_params_malloc snd_pcm_sw_params_malloc_dylibloader_orig_asound
#define snd_pcm_sw_params_free snd_pcm_sw_params_free_dylibloader_orig_asound
#define snd_pcm_sw_params_copy snd_pcm_sw_params_copy_dylibloader_orig_asound
#define snd_pcm_sw_params_get_boundary snd_pcm_sw_params_get_boundary_dylibloader_orig_asound
#define snd_pcm_sw_params_set_tstamp_mode snd_pcm_sw_params_set_tstamp_mode_dylibloader_orig_asound
#define snd_pcm_sw_params_get_tstamp_mode snd_pcm_sw_params_get_tstamp_mode_dylibloader_orig_asound
#define snd_pcm_sw_params_set_avail_min snd_pcm_sw_params_set_avail_min_dylibloader_orig_asound
#define snd_pcm_sw_params_get_avail_min snd_pcm_sw_params_get_avail_min_dylibloader_orig_asound
#define snd_pcm_sw_params_set_period_event snd_pcm_sw_params_set_period_event_dylibloader_orig_asound
#define snd_pcm_sw_params_get_period_event snd_pcm_sw_params_get_period_event_dylibloader_orig_asound
#define snd_pcm_sw_params_set_start_threshold snd_pcm_sw_params_set_start_threshold_dylibloader_orig_asound
#define snd_pcm_sw_params_get_start_threshold snd_pcm_sw_params_get_start_threshold_dylibloader_orig_asound
#define snd_pcm_sw_params_set_stop_threshold snd_pcm_sw_params_set_stop_threshold_dylibloader_orig_asound
#define snd_pcm_sw_params_get_stop_threshold snd_pcm_sw_params_get_stop_threshold_dylibloader_orig_asound
#define snd_pcm_sw_params_set_silence_threshold snd_pcm_sw_params_set_silence_threshold_dylibloader_orig_asound
#define snd_pcm_sw_params_get_silence_threshold snd_pcm_sw_params_get_silence_threshold_dylibloader_orig_asound
#define snd_pcm_sw_params_set_silence_size snd_pcm_sw_params_set_silence_size_dylibloader_orig_asound
#define snd_pcm_sw_params_get_silence_size snd_pcm_sw_params_get_silence_size_dylibloader_orig_asound
#define snd_pcm_access_mask_sizeof snd_pcm_access_mask_sizeof_dylibloader_orig_asound
#define snd_pcm_access_mask_malloc snd_pcm_access_mask_malloc_dylibloader_orig_asound
#define snd_pcm_access_mask_free snd_pcm_access_mask_free_dylibloader_orig_asound
#define snd_pcm_access_mask_copy snd_pcm_access_mask_copy_dylibloader_orig_asound
#define snd_pcm_access_mask_none snd_pcm_access_mask_none_dylibloader_orig_asound
#define snd_pcm_access_mask_any snd_pcm_access_mask_any_dylibloader_orig_asound
#define snd_pcm_access_mask_test snd_pcm_access_mask_test_dylibloader_orig_asound
#define snd_pcm_access_mask_empty snd_pcm_access_mask_empty_dylibloader_orig_asound
#define snd_pcm_access_mask_set snd_pcm_access_mask_set_dylibloader_orig_asound
#define snd_pcm_access_mask_reset snd_pcm_access_mask_reset_dylibloader_orig_asound
#define snd_pcm_format_mask_sizeof snd_pcm_format_mask_sizeof_dylibloader_orig_asound
#define snd_pcm_format_mask_malloc snd_pcm_format_mask_malloc_dylibloader_orig_asound
#define snd_pcm_format_mask_free snd_pcm_format_mask_free_dylibloader_orig_asound
#define snd_pcm_format_mask_copy snd_pcm_format_mask_copy_dylibloader_orig_asound
#define snd_pcm_format_mask_none snd_pcm_format_mask_none_dylibloader_orig_asound
#define snd_pcm_format_mask_any snd_pcm_format_mask_any_dylibloader_orig_asound
#define snd_pcm_format_mask_test snd_pcm_format_mask_test_dylibloader_orig_asound
#define snd_pcm_format_mask_empty snd_pcm_format_mask_empty_dylibloader_orig_asound
#define snd_pcm_format_mask_set snd_pcm_format_mask_set_dylibloader_orig_asound
#define snd_pcm_format_mask_reset snd_pcm_format_mask_reset_dylibloader_orig_asound
#define snd_pcm_subformat_mask_sizeof snd_pcm_subformat_mask_sizeof_dylibloader_orig_asound
#define snd_pcm_subformat_mask_malloc snd_pcm_subformat_mask_malloc_dylibloader_orig_asound
#define snd_pcm_subformat_mask_free snd_pcm_subformat_mask_free_dylibloader_orig_asound
#define snd_pcm_subformat_mask_copy snd_pcm_subformat_mask_copy_dylibloader_orig_asound
#define snd_pcm_subformat_mask_none snd_pcm_subformat_mask_none_dylibloader_orig_asound
#define snd_pcm_subformat_mask_any snd_pcm_subformat_mask_any_dylibloader_orig_asound
#define snd_pcm_subformat_mask_test snd_pcm_subformat_mask_test_dylibloader_orig_asound
#define snd_pcm_subformat_mask_empty snd_pcm_subformat_mask_empty_dylibloader_orig_asound
#define snd_pcm_subformat_mask_set snd_pcm_subformat_mask_set_dylibloader_orig_asound
#define snd_pcm_subformat_mask_reset snd_pcm_subformat_mask_reset_dylibloader_orig_asound
#define snd_pcm_status_sizeof snd_pcm_status_sizeof_dylibloader_orig_asound
#define snd_pcm_status_malloc snd_pcm_status_malloc_dylibloader_orig_asound
#define snd_pcm_status_free snd_pcm_status_free_dylibloader_orig_asound
#define snd_pcm_status_copy snd_pcm_status_copy_dylibloader_orig_asound
#define snd_pcm_status_get_state snd_pcm_status_get_state_dylibloader_orig_asound
#define snd_pcm_status_get_trigger_tstamp snd_pcm_status_get_trigger_tstamp_dylibloader_orig_asound
#define snd_pcm_status_get_trigger_htstamp snd_pcm_status_get_trigger_htstamp_dylibloader_orig_asound
#define snd_pcm_status_get_tstamp snd_pcm_status_get_tstamp_dylibloader_orig_asound
#define snd_pcm_status_get_htstamp snd_pcm_status_get_htstamp_dylibloader_orig_asound
#define snd_pcm_status_get_audio_htstamp snd_pcm_status_get_audio_htstamp_dylibloader_orig_asound
#define snd_pcm_status_get_driver_htstamp snd_pcm_status_get_driver_htstamp_dylibloader_orig_asound
#define snd_pcm_status_get_delay snd_pcm_status_get_delay_dylibloader_orig_asound
#define snd_pcm_status_get_avail snd_pcm_status_get_avail_dylibloader_orig_asound
#define snd_pcm_status_get_avail_max snd_pcm_status_get_avail_max_dylibloader_orig_asound
#define snd_pcm_status_get_overrange snd_pcm_status_get_overrange_dylibloader_orig_asound
#define snd_pcm_type_name snd_pcm_type_name_dylibloader_orig_asound
#define snd_pcm_stream_name snd_pcm_stream_name_dylibloader_orig_asound
#define snd_pcm_access_name snd_pcm_access_name_dylibloader_orig_asound
#define snd_pcm_format_name snd_pcm_format_name_dylibloader_orig_asound
#define snd_pcm_format_description snd_pcm_format_description_dylibloader_orig_asound
#define snd_pcm_subformat_name snd_pcm_subformat_name_dylibloader_orig_asound
#define snd_pcm_subformat_description snd_pcm_subformat_description_dylibloader_orig_asound
#define snd_pcm_format_value snd_pcm_format_value_dylibloader_orig_asound
#define snd_pcm_tstamp_mode_name snd_pcm_tstamp_mode_name_dylibloader_orig_asound
#define snd_pcm_state_name snd_pcm_state_name_dylibloader_orig_asound
#define snd_pcm_dump snd_pcm_dump_dylibloader_orig_asound
#define snd_pcm_dump_hw_setup snd_pcm_dump_hw_setup_dylibloader_orig_asound
#define snd_pcm_dump_sw_setup snd_pcm_dump_sw_setup_dylibloader_orig_asound
#define snd_pcm_dump_setup snd_pcm_dump_setup_dylibloader_orig_asound
#define snd_pcm_hw_params_dump snd_pcm_hw_params_dump_dylibloader_orig_asound
#define snd_pcm_sw_params_dump snd_pcm_sw_params_dump_dylibloader_orig_asound
#define snd_pcm_status_dump snd_pcm_status_dump_dylibloader_orig_asound
#define snd_pcm_mmap_begin snd_pcm_mmap_begin_dylibloader_orig_asound
#define snd_pcm_mmap_commit snd_pcm_mmap_commit_dylibloader_orig_asound
#define snd_pcm_mmap_writei snd_pcm_mmap_writei_dylibloader_orig_asound
#define snd_pcm_mmap_readi snd_pcm_mmap_readi_dylibloader_orig_asound
#define snd_pcm_mmap_writen snd_pcm_mmap_writen_dylibloader_orig_asound
#define snd_pcm_mmap_readn snd_pcm_mmap_readn_dylibloader_orig_asound
#define snd_pcm_format_signed snd_pcm_format_signed_dylibloader_orig_asound
#define snd_pcm_format_unsigned snd_pcm_format_unsigned_dylibloader_orig_asound
#define snd_pcm_format_linear snd_pcm_format_linear_dylibloader_orig_asound
#define snd_pcm_format_float snd_pcm_format_float_dylibloader_orig_asound
#define snd_pcm_format_little_endian snd_pcm_format_little_endian_dylibloader_orig_asound
#define snd_pcm_format_big_endian snd_pcm_format_big_endian_dylibloader_orig_asound
#define snd_pcm_format_cpu_endian snd_pcm_format_cpu_endian_dylibloader_orig_asound
#define snd_pcm_format_width snd_pcm_format_width_dylibloader_orig_asound
#define snd_pcm_format_physical_width snd_pcm_format_physical_width_dylibloader_orig_asound
#define snd_pcm_build_linear_format snd_pcm_build_linear_format_dylibloader_orig_asound
#define snd_pcm_format_size snd_pcm_format_size_dylibloader_orig_asound
#define snd_pcm_format_silence snd_pcm_format_silence_dylibloader_orig_asound
#define snd_pcm_format_silence_16 snd_pcm_format_silence_16_dylibloader_orig_asound
#define snd_pcm_format_silence_32 snd_pcm_format_silence_32_dylibloader_orig_asound
#define snd_pcm_format_silence_64 snd_pcm_format_silence_64_dylibloader_orig_asound
#define snd_pcm_format_set_silence snd_pcm_format_set_silence_dylibloader_orig_asound
#define snd_pcm_bytes_to_frames snd_pcm_bytes_to_frames_dylibloader_orig_asound
#define snd_pcm_frames_to_bytes snd_pcm_frames_to_bytes_dylibloader_orig_asound
#define snd_pcm_bytes_to_samples snd_pcm_bytes_to_samples_dylibloader_orig_asound
#define snd_pcm_samples_to_bytes snd_pcm_samples_to_bytes_dylibloader_orig_asound
#define snd_pcm_area_silence snd_pcm_area_silence_dylibloader_orig_asound
#define snd_pcm_areas_silence snd_pcm_areas_silence_dylibloader_orig_asound
#define snd_pcm_area_copy snd_pcm_area_copy_dylibloader_orig_asound
#define snd_pcm_areas_copy snd_pcm_areas_copy_dylibloader_orig_asound
#define snd_pcm_hook_get_pcm snd_pcm_hook_get_pcm_dylibloader_orig_asound
#define snd_pcm_hook_get_private snd_pcm_hook_get_private_dylibloader_orig_asound
#define snd_pcm_hook_set_private snd_pcm_hook_set_private_dylibloader_orig_asound
#define snd_pcm_hook_add snd_pcm_hook_add_dylibloader_orig_asound
#define snd_pcm_hook_remove snd_pcm_hook_remove_dylibloader_orig_asound
#define snd_pcm_meter_get_bufsize snd_pcm_meter_get_bufsize_dylibloader_orig_asound
#define snd_pcm_meter_get_channels snd_pcm_meter_get_channels_dylibloader_orig_asound
#define snd_pcm_meter_get_rate snd_pcm_meter_get_rate_dylibloader_orig_asound
#define snd_pcm_meter_get_now snd_pcm_meter_get_now_dylibloader_orig_asound
#define snd_pcm_meter_get_boundary snd_pcm_meter_get_boundary_dylibloader_orig_asound
#define snd_pcm_meter_add_scope snd_pcm_meter_add_scope_dylibloader_orig_asound
#define snd_pcm_meter_search_scope snd_pcm_meter_search_scope_dylibloader_orig_asound
#define snd_pcm_scope_malloc snd_pcm_scope_malloc_dylibloader_orig_asound
#define snd_pcm_scope_set_ops snd_pcm_scope_set_ops_dylibloader_orig_asound
#define snd_pcm_scope_set_name snd_pcm_scope_set_name_dylibloader_orig_asound
#define snd_pcm_scope_get_name snd_pcm_scope_get_name_dylibloader_orig_asound
#define snd_pcm_scope_get_callback_private snd_pcm_scope_get_callback_private_dylibloader_orig_asound
#define snd_pcm_scope_set_callback_private snd_pcm_scope_set_callback_private_dylibloader_orig_asound
#define snd_pcm_scope_s16_open snd_pcm_scope_s16_open_dylibloader_orig_asound
#define snd_pcm_scope_s16_get_channel_buffer snd_pcm_scope_s16_get_channel_buffer_dylibloader_orig_asound
#define snd_spcm_init snd_spcm_init_dylibloader_orig_asound
#define snd_spcm_init_duplex snd_spcm_init_duplex_dylibloader_orig_asound
#define snd_spcm_init_get_params snd_spcm_init_get_params_dylibloader_orig_asound
#define snd_pcm_start_mode_name snd_pcm_start_mode_name_dylibloader_orig_asound
#define snd_pcm_xrun_mode_name snd_pcm_xrun_mode_name_dylibloader_orig_asound
#define snd_pcm_sw_params_set_start_mode snd_pcm_sw_params_set_start_mode_dylibloader_orig_asound
#define snd_pcm_sw_params_get_start_mode snd_pcm_sw_params_get_start_mode_dylibloader_orig_asound
#define snd_pcm_sw_params_set_xrun_mode snd_pcm_sw_params_set_xrun_mode_dylibloader_orig_asound
#define snd_pcm_sw_params_get_xrun_mode snd_pcm_sw_params_get_xrun_mode_dylibloader_orig_asound
#define snd_pcm_sw_params_set_xfer_align snd_pcm_sw_params_set_xfer_align_dylibloader_orig_asound
#define snd_pcm_sw_params_get_xfer_align snd_pcm_sw_params_get_xfer_align_dylibloader_orig_asound
#define snd_pcm_sw_params_set_sleep_min snd_pcm_sw_params_set_sleep_min_dylibloader_orig_asound
#define snd_pcm_sw_params_get_sleep_min snd_pcm_sw_params_get_sleep_min_dylibloader_orig_asound
#define snd_pcm_hw_params_get_tick_time snd_pcm_hw_params_get_tick_time_dylibloader_orig_asound
#define snd_pcm_hw_params_get_tick_time_min snd_pcm_hw_params_get_tick_time_min_dylibloader_orig_asound
#define snd_pcm_hw_params_get_tick_time_max snd_pcm_hw_params_get_tick_time_max_dylibloader_orig_asound
#define snd_pcm_hw_params_test_tick_time snd_pcm_hw_params_test_tick_time_dylibloader_orig_asound
#define snd_pcm_hw_params_set_tick_time snd_pcm_hw_params_set_tick_time_dylibloader_orig_asound
#define snd_pcm_hw_params_set_tick_time_min snd_pcm_hw_params_set_tick_time_min_dylibloader_orig_asound
#define snd_pcm_hw_params_set_tick_time_max snd_pcm_hw_params_set_tick_time_max_dylibloader_orig_asound
#define snd_pcm_hw_params_set_tick_time_minmax snd_pcm_hw_params_set_tick_time_minmax_dylibloader_orig_asound
#define snd_pcm_hw_params_set_tick_time_near snd_pcm_hw_params_set_tick_time_near_dylibloader_orig_asound
#define snd_pcm_hw_params_set_tick_time_first snd_pcm_hw_params_set_tick_time_first_dylibloader_orig_asound
#define snd_pcm_hw_params_set_tick_time_last snd_pcm_hw_params_set_tick_time_last_dylibloader_orig_asound
#define snd_rawmidi_open snd_rawmidi_open_dylibloader_orig_asound
#define snd_rawmidi_open_lconf snd_rawmidi_open_lconf_dylibloader_orig_asound
#define snd_rawmidi_close snd_rawmidi_close_dylibloader_orig_asound
#define snd_rawmidi_poll_descriptors_count snd_rawmidi_poll_descriptors_count_dylibloader_orig_asound
#define snd_rawmidi_poll_descriptors snd_rawmidi_poll_descriptors_dylibloader_orig_asound
#define snd_rawmidi_poll_descriptors_revents snd_rawmidi_poll_descriptors_revents_dylibloader_orig_asound
#define snd_rawmidi_nonblock snd_rawmidi_nonblock_dylibloader_orig_asound
#define snd_rawmidi_info_sizeof snd_rawmidi_info_sizeof_dylibloader_orig_asound
#define snd_rawmidi_info_malloc snd_rawmidi_info_malloc_dylibloader_orig_asound
#define snd_rawmidi_info_free snd_rawmidi_info_free_dylibloader_orig_asound
#define snd_rawmidi_info_copy snd_rawmidi_info_copy_dylibloader_orig_asound
#define snd_rawmidi_info_get_device snd_rawmidi_info_get_device_dylibloader_orig_asound
#define snd_rawmidi_info_get_subdevice snd_rawmidi_info_get_subdevice_dylibloader_orig_asound
#define snd_rawmidi_info_get_stream snd_rawmidi_info_get_stream_dylibloader_orig_asound
#define snd_rawmidi_info_get_card snd_rawmidi_info_get_card_dylibloader_orig_asound
#define snd_rawmidi_info_get_flags snd_rawmidi_info_get_flags_dylibloader_orig_asound
#define snd_rawmidi_info_get_id snd_rawmidi_info_get_id_dylibloader_orig_asound
#define snd_rawmidi_info_get_name snd_rawmidi_info_get_name_dylibloader_orig_asound
#define snd_rawmidi_info_get_subdevice_name snd_rawmidi_info_get_subdevice_name_dylibloader_orig_asound
#define snd_rawmidi_info_get_subdevices_count snd_rawmidi_info_get_subdevices_count_dylibloader_orig_asound
#define snd_rawmidi_info_get_subdevices_avail snd_rawmidi_info_get_subdevices_avail_dylibloader_orig_asound
#define snd_rawmidi_info_set_device snd_rawmidi_info_set_device_dylibloader_orig_asound
#define snd_rawmidi_info_set_subdevice snd_rawmidi_info_set_subdevice_dylibloader_orig_asound
#define snd_rawmidi_info_set_stream snd_rawmidi_info_set_stream_dylibloader_orig_asound
#define snd_rawmidi_info snd_rawmidi_info_dylibloader_orig_asound
#define snd_rawmidi_params_sizeof snd_rawmidi_params_sizeof_dylibloader_orig_asound
#define snd_rawmidi_params_malloc snd_rawmidi_params_malloc_dylibloader_orig_asound
#define snd_rawmidi_params_free snd_rawmidi_params_free_dylibloader_orig_asound
#define snd_rawmidi_params_copy snd_rawmidi_params_copy_dylibloader_orig_asound
#define snd_rawmidi_params_set_buffer_size snd_rawmidi_params_set_buffer_size_dylibloader_orig_asound
#define snd_rawmidi_params_get_buffer_size snd_rawmidi_params_get_buffer_size_dylibloader_orig_asound
#define snd_rawmidi_params_set_avail_min snd_rawmidi_params_set_avail_min_dylibloader_orig_asound
#define snd_rawmidi_params_get_avail_min snd_rawmidi_params_get_avail_min_dylibloader_orig_asound
#define snd_rawmidi_params_set_no_active_sensing snd_rawmidi_params_set_no_active_sensing_dylibloader_orig_asound
#define snd_rawmidi_params_get_no_active_sensing snd_rawmidi_params_get_no_active_sensing_dylibloader_orig_asound
#define snd_rawmidi_params snd_rawmidi_params_dylibloader_orig_asound
#define snd_rawmidi_params_current snd_rawmidi_params_current_dylibloader_orig_asound
#define snd_rawmidi_status_sizeof snd_rawmidi_status_sizeof_dylibloader_orig_asound
#define snd_rawmidi_status_malloc snd_rawmidi_status_malloc_dylibloader_orig_asound
#define snd_rawmidi_status_free snd_rawmidi_status_free_dylibloader_orig_asound
#define snd_rawmidi_status_copy snd_rawmidi_status_copy_dylibloader_orig_asound
#define snd_rawmidi_status_get_tstamp snd_rawmidi_status_get_tstamp_dylibloader_orig_asound
#define snd_rawmidi_status_get_avail snd_rawmidi_status_get_avail_dylibloader_orig_asound
#define snd_rawmidi_status_get_xruns snd_rawmidi_status_get_xruns_dylibloader_orig_asound
#define snd_rawmidi_status snd_rawmidi_status_dylibloader_orig_asound
#define snd_rawmidi_drain snd_rawmidi_drain_dylibloader_orig_asound
#define snd_rawmidi_drop snd_rawmidi_drop_dylibloader_orig_asound
#define snd_rawmidi_write snd_rawmidi_write_dylibloader_orig_asound
#define snd_rawmidi_read snd_rawmidi_read_dylibloader_orig_asound
#define snd_rawmidi_name snd_rawmidi_name_dylibloader_orig_asound
#define snd_rawmidi_type snd_rawmidi_type_dylibloader_orig_asound
#define snd_rawmidi_stream snd_rawmidi_stream_dylibloader_orig_asound
#define snd_timer_query_open snd_timer_query_open_dylibloader_orig_asound
#define snd_timer_query_open_lconf snd_timer_query_open_lconf_dylibloader_orig_asound
#define snd_timer_query_close snd_timer_query_close_dylibloader_orig_asound
#define snd_timer_query_next_device snd_timer_query_next_device_dylibloader_orig_asound
#define snd_timer_query_info snd_timer_query_info_dylibloader_orig_asound
#define snd_timer_query_params snd_timer_query_params_dylibloader_orig_asound
#define snd_timer_query_status snd_timer_query_status_dylibloader_orig_asound
#define snd_timer_open snd_timer_open_dylibloader_orig_asound
#define snd_timer_open_lconf snd_timer_open_lconf_dylibloader_orig_asound
#define snd_timer_close snd_timer_close_dylibloader_orig_asound
#define snd_async_add_timer_handler snd_async_add_timer_handler_dylibloader_orig_asound
#define snd_async_handler_get_timer snd_async_handler_get_timer_dylibloader_orig_asound
#define snd_timer_poll_descriptors_count snd_timer_poll_descriptors_count_dylibloader_orig_asound
#define snd_timer_poll_descriptors snd_timer_poll_descriptors_dylibloader_orig_asound
#define snd_timer_poll_descriptors_revents snd_timer_poll_descriptors_revents_dylibloader_orig_asound
#define snd_timer_info snd_timer_info_dylibloader_orig_asound
#define snd_timer_params snd_timer_params_dylibloader_orig_asound
#define snd_timer_status snd_timer_status_dylibloader_orig_asound
#define snd_timer_start snd_timer_start_dylibloader_orig_asound
#define snd_timer_stop snd_timer_stop_dylibloader_orig_asound
#define snd_timer_continue snd_timer_continue_dylibloader_orig_asound
#define snd_timer_read snd_timer_read_dylibloader_orig_asound
#define snd_timer_id_sizeof snd_timer_id_sizeof_dylibloader_orig_asound
#define snd_timer_id_malloc snd_timer_id_malloc_dylibloader_orig_asound
#define snd_timer_id_free snd_timer_id_free_dylibloader_orig_asound
#define snd_timer_id_copy snd_timer_id_copy_dylibloader_orig_asound
#define snd_timer_id_set_class snd_timer_id_set_class_dylibloader_orig_asound
#define snd_timer_id_get_class snd_timer_id_get_class_dylibloader_orig_asound
#define snd_timer_id_set_sclass snd_timer_id_set_sclass_dylibloader_orig_asound
#define snd_timer_id_get_sclass snd_timer_id_get_sclass_dylibloader_orig_asound
#define snd_timer_id_set_card snd_timer_id_set_card_dylibloader_orig_asound
#define snd_timer_id_get_card snd_timer_id_get_card_dylibloader_orig_asound
#define snd_timer_id_set_device snd_timer_id_set_device_dylibloader_orig_asound
#define snd_timer_id_get_device snd_timer_id_get_device_dylibloader_orig_asound
#define snd_timer_id_set_subdevice snd_timer_id_set_subdevice_dylibloader_orig_asound
#define snd_timer_id_get_subdevice snd_timer_id_get_subdevice_dylibloader_orig_asound
#define snd_timer_ginfo_sizeof snd_timer_ginfo_sizeof_dylibloader_orig_asound
#define snd_timer_ginfo_malloc snd_timer_ginfo_malloc_dylibloader_orig_asound
#define snd_timer_ginfo_free snd_timer_ginfo_free_dylibloader_orig_asound
#define snd_timer_ginfo_copy snd_timer_ginfo_copy_dylibloader_orig_asound
#define snd_timer_ginfo_set_tid snd_timer_ginfo_set_tid_dylibloader_orig_asound
#define snd_timer_ginfo_get_tid snd_timer_ginfo_get_tid_dylibloader_orig_asound
#define snd_timer_ginfo_get_flags snd_timer_ginfo_get_flags_dylibloader_orig_asound
#define snd_timer_ginfo_get_card snd_timer_ginfo_get_card_dylibloader_orig_asound
#define snd_timer_ginfo_get_id snd_timer_ginfo_get_id_dylibloader_orig_asound
#define snd_timer_ginfo_get_name snd_timer_ginfo_get_name_dylibloader_orig_asound
#define snd_timer_ginfo_get_resolution snd_timer_ginfo_get_resolution_dylibloader_orig_asound
#define snd_timer_ginfo_get_resolution_min snd_timer_ginfo_get_resolution_min_dylibloader_orig_asound
#define snd_timer_ginfo_get_resolution_max snd_timer_ginfo_get_resolution_max_dylibloader_orig_asound
#define snd_timer_ginfo_get_clients snd_timer_ginfo_get_clients_dylibloader_orig_asound
#define snd_timer_info_sizeof snd_timer_info_sizeof_dylibloader_orig_asound
#define snd_timer_info_malloc snd_timer_info_malloc_dylibloader_orig_asound
#define snd_timer_info_free snd_timer_info_free_dylibloader_orig_asound
#define snd_timer_info_copy snd_timer_info_copy_dylibloader_orig_asound
#define snd_timer_info_is_slave snd_timer_info_is_slave_dylibloader_orig_asound
#define snd_timer_info_get_card snd_timer_info_get_card_dylibloader_orig_asound
#define snd_timer_info_get_id snd_timer_info_get_id_dylibloader_orig_asound
#define snd_timer_info_get_name snd_timer_info_get_name_dylibloader_orig_asound
#define snd_timer_info_get_resolution snd_timer_info_get_resolution_dylibloader_orig_asound
#define snd_timer_params_sizeof snd_timer_params_sizeof_dylibloader_orig_asound
#define snd_timer_params_malloc snd_timer_params_malloc_dylibloader_orig_asound
#define snd_timer_params_free snd_timer_params_free_dylibloader_orig_asound
#define snd_timer_params_copy snd_timer_params_copy_dylibloader_orig_asound
#define snd_timer_params_set_auto_start snd_timer_params_set_auto_start_dylibloader_orig_asound
#define snd_timer_params_get_auto_start snd_timer_params_get_auto_start_dylibloader_orig_asound
#define snd_timer_params_set_exclusive snd_timer_params_set_exclusive_dylibloader_orig_asound
#define snd_timer_params_get_exclusive snd_timer_params_get_exclusive_dylibloader_orig_asound
#define snd_timer_params_set_early_event snd_timer_params_set_early_event_dylibloader_orig_asound
#define snd_timer_params_get_early_event snd_timer_params_get_early_event_dylibloader_orig_asound
#define snd_timer_params_set_ticks snd_timer_params_set_ticks_dylibloader_orig_asound
#define snd_timer_params_get_ticks snd_timer_params_get_ticks_dylibloader_orig_asound
#define snd_timer_params_set_queue_size snd_timer_params_set_queue_size_dylibloader_orig_asound
#define snd_timer_params_get_queue_size snd_timer_params_get_queue_size_dylibloader_orig_asound
#define snd_timer_params_set_filter snd_timer_params_set_filter_dylibloader_orig_asound
#define snd_timer_params_get_filter snd_timer_params_get_filter_dylibloader_orig_asound
#define snd_timer_status_sizeof snd_timer_status_sizeof_dylibloader_orig_asound
#define snd_timer_status_malloc snd_timer_status_malloc_dylibloader_orig_asound
#define snd_timer_status_free snd_timer_status_free_dylibloader_orig_asound
#define snd_timer_status_copy snd_timer_status_copy_dylibloader_orig_asound
#define snd_timer_status_get_timestamp snd_timer_status_get_timestamp_dylibloader_orig_asound
#define snd_timer_status_get_resolution snd_timer_status_get_resolution_dylibloader_orig_asound
#define snd_timer_status_get_lost snd_timer_status_get_lost_dylibloader_orig_asound
#define snd_timer_status_get_overrun snd_timer_status_get_overrun_dylibloader_orig_asound
#define snd_timer_status_get_queue snd_timer_status_get_queue_dylibloader_orig_asound
#define snd_timer_info_get_ticks snd_timer_info_get_ticks_dylibloader_orig_asound
#define snd_hwdep_open snd_hwdep_open_dylibloader_orig_asound
#define snd_hwdep_close snd_hwdep_close_dylibloader_orig_asound
#define snd_hwdep_poll_descriptors snd_hwdep_poll_descriptors_dylibloader_orig_asound
#define snd_hwdep_poll_descriptors_count snd_hwdep_poll_descriptors_count_dylibloader_orig_asound
#define snd_hwdep_poll_descriptors_revents snd_hwdep_poll_descriptors_revents_dylibloader_orig_asound
#define snd_hwdep_nonblock snd_hwdep_nonblock_dylibloader_orig_asound
#define snd_hwdep_info snd_hwdep_info_dylibloader_orig_asound
#define snd_hwdep_dsp_status snd_hwdep_dsp_status_dylibloader_orig_asound
#define snd_hwdep_dsp_load snd_hwdep_dsp_load_dylibloader_orig_asound
#define snd_hwdep_ioctl snd_hwdep_ioctl_dylibloader_orig_asound
#define snd_hwdep_write snd_hwdep_write_dylibloader_orig_asound
#define snd_hwdep_read snd_hwdep_read_dylibloader_orig_asound
#define snd_hwdep_info_sizeof snd_hwdep_info_sizeof_dylibloader_orig_asound
#define snd_hwdep_info_malloc snd_hwdep_info_malloc_dylibloader_orig_asound
#define snd_hwdep_info_free snd_hwdep_info_free_dylibloader_orig_asound
#define snd_hwdep_info_copy snd_hwdep_info_copy_dylibloader_orig_asound
#define snd_hwdep_info_get_device snd_hwdep_info_get_device_dylibloader_orig_asound
#define snd_hwdep_info_get_card snd_hwdep_info_get_card_dylibloader_orig_asound
#define snd_hwdep_info_get_id snd_hwdep_info_get_id_dylibloader_orig_asound
#define snd_hwdep_info_get_name snd_hwdep_info_get_name_dylibloader_orig_asound
#define snd_hwdep_info_get_iface snd_hwdep_info_get_iface_dylibloader_orig_asound
#define snd_hwdep_info_set_device snd_hwdep_info_set_device_dylibloader_orig_asound
#define snd_hwdep_dsp_status_sizeof snd_hwdep_dsp_status_sizeof_dylibloader_orig_asound
#define snd_hwdep_dsp_status_malloc snd_hwdep_dsp_status_malloc_dylibloader_orig_asound
#define snd_hwdep_dsp_status_free snd_hwdep_dsp_status_free_dylibloader_orig_asound
#define snd_hwdep_dsp_status_copy snd_hwdep_dsp_status_copy_dylibloader_orig_asound
#define snd_hwdep_dsp_status_get_version snd_hwdep_dsp_status_get_version_dylibloader_orig_asound
#define snd_hwdep_dsp_status_get_id snd_hwdep_dsp_status_get_id_dylibloader_orig_asound
#define snd_hwdep_dsp_status_get_num_dsps snd_hwdep_dsp_status_get_num_dsps_dylibloader_orig_asound
#define snd_hwdep_dsp_status_get_dsp_loaded snd_hwdep_dsp_status_get_dsp_loaded_dylibloader_orig_asound
#define snd_hwdep_dsp_status_get_chip_ready snd_hwdep_dsp_status_get_chip_ready_dylibloader_orig_asound
#define snd_hwdep_dsp_image_sizeof snd_hwdep_dsp_image_sizeof_dylibloader_orig_asound
#define snd_hwdep_dsp_image_malloc snd_hwdep_dsp_image_malloc_dylibloader_orig_asound
#define snd_hwdep_dsp_image_free snd_hwdep_dsp_image_free_dylibloader_orig_asound
#define snd_hwdep_dsp_image_copy snd_hwdep_dsp_image_copy_dylibloader_orig_asound
#define snd_hwdep_dsp_image_get_index snd_hwdep_dsp_image_get_index_dylibloader_orig_asound
#define snd_hwdep_dsp_image_get_name snd_hwdep_dsp_image_get_name_dylibloader_orig_asound
#define snd_hwdep_dsp_image_get_image snd_hwdep_dsp_image_get_image_dylibloader_orig_asound
#define snd_hwdep_dsp_image_get_length snd_hwdep_dsp_image_get_length_dylibloader_orig_asound
#define snd_hwdep_dsp_image_set_index snd_hwdep_dsp_image_set_index_dylibloader_orig_asound
#define snd_hwdep_dsp_image_set_name snd_hwdep_dsp_image_set_name_dylibloader_orig_asound
#define snd_hwdep_dsp_image_set_image snd_hwdep_dsp_image_set_image_dylibloader_orig_asound
#define snd_hwdep_dsp_image_set_length snd_hwdep_dsp_image_set_length_dylibloader_orig_asound
#define snd_card_load snd_card_load_dylibloader_orig_asound
#define snd_card_next snd_card_next_dylibloader_orig_asound
#define snd_card_get_index snd_card_get_index_dylibloader_orig_asound
#define snd_card_get_name snd_card_get_name_dylibloader_orig_asound
#define snd_card_get_longname snd_card_get_longname_dylibloader_orig_asound
#define snd_device_name_hint snd_device_name_hint_dylibloader_orig_asound
#define snd_device_name_free_hint snd_device_name_free_hint_dylibloader_orig_asound
#define snd_device_name_get_hint snd_device_name_get_hint_dylibloader_orig_asound
#define snd_ctl_open snd_ctl_open_dylibloader_orig_asound
#define snd_ctl_open_lconf snd_ctl_open_lconf_dylibloader_orig_asound
#define snd_ctl_open_fallback snd_ctl_open_fallback_dylibloader_orig_asound
#define snd_ctl_close snd_ctl_close_dylibloader_orig_asound
#define snd_ctl_nonblock snd_ctl_nonblock_dylibloader_orig_asound
#define snd_async_add_ctl_handler snd_async_add_ctl_handler_dylibloader_orig_asound
#define snd_async_handler_get_ctl snd_async_handler_get_ctl_dylibloader_orig_asound
#define snd_ctl_poll_descriptors_count snd_ctl_poll_descriptors_count_dylibloader_orig_asound
#define snd_ctl_poll_descriptors snd_ctl_poll_descriptors_dylibloader_orig_asound
#define snd_ctl_poll_descriptors_revents snd_ctl_poll_descriptors_revents_dylibloader_orig_asound
#define snd_ctl_subscribe_events snd_ctl_subscribe_events_dylibloader_orig_asound
#define snd_ctl_card_info snd_ctl_card_info_dylibloader_orig_asound
#define snd_ctl_elem_list snd_ctl_elem_list_dylibloader_orig_asound
#define snd_ctl_elem_info snd_ctl_elem_info_dylibloader_orig_asound
#define snd_ctl_elem_read snd_ctl_elem_read_dylibloader_orig_asound
#define snd_ctl_elem_write snd_ctl_elem_write_dylibloader_orig_asound
#define snd_ctl_elem_lock snd_ctl_elem_lock_dylibloader_orig_asound
#define snd_ctl_elem_unlock snd_ctl_elem_unlock_dylibloader_orig_asound
#define snd_ctl_elem_tlv_read snd_ctl_elem_tlv_read_dylibloader_orig_asound
#define snd_ctl_elem_tlv_write snd_ctl_elem_tlv_write_dylibloader_orig_asound
#define snd_ctl_elem_tlv_command snd_ctl_elem_tlv_command_dylibloader_orig_asound
#define snd_ctl_hwdep_next_device snd_ctl_hwdep_next_device_dylibloader_orig_asound
#define snd_ctl_hwdep_info snd_ctl_hwdep_info_dylibloader_orig_asound
#define snd_ctl_pcm_next_device snd_ctl_pcm_next_device_dylibloader_orig_asound
#define snd_ctl_pcm_info snd_ctl_pcm_info_dylibloader_orig_asound
#define snd_ctl_pcm_prefer_subdevice snd_ctl_pcm_prefer_subdevice_dylibloader_orig_asound
#define snd_ctl_rawmidi_next_device snd_ctl_rawmidi_next_device_dylibloader_orig_asound
#define snd_ctl_rawmidi_info snd_ctl_rawmidi_info_dylibloader_orig_asound
#define snd_ctl_rawmidi_prefer_subdevice snd_ctl_rawmidi_prefer_subdevice_dylibloader_orig_asound
#define snd_ctl_set_power_state snd_ctl_set_power_state_dylibloader_orig_asound
#define snd_ctl_get_power_state snd_ctl_get_power_state_dylibloader_orig_asound
#define snd_ctl_read snd_ctl_read_dylibloader_orig_asound
#define snd_ctl_wait snd_ctl_wait_dylibloader_orig_asound
#define snd_ctl_name snd_ctl_name_dylibloader_orig_asound
#define snd_ctl_type snd_ctl_type_dylibloader_orig_asound
#define snd_ctl_elem_type_name snd_ctl_elem_type_name_dylibloader_orig_asound
#define snd_ctl_elem_iface_name snd_ctl_elem_iface_name_dylibloader_orig_asound
#define snd_ctl_event_type_name snd_ctl_event_type_name_dylibloader_orig_asound
#define snd_ctl_event_elem_get_mask snd_ctl_event_elem_get_mask_dylibloader_orig_asound
#define snd_ctl_event_elem_get_numid snd_ctl_event_elem_get_numid_dylibloader_orig_asound
#define snd_ctl_event_elem_get_id snd_ctl_event_elem_get_id_dylibloader_orig_asound
#define snd_ctl_event_elem_get_interface snd_ctl_event_elem_get_interface_dylibloader_orig_asound
#define snd_ctl_event_elem_get_device snd_ctl_event_elem_get_device_dylibloader_orig_asound
#define snd_ctl_event_elem_get_subdevice snd_ctl_event_elem_get_subdevice_dylibloader_orig_asound
#define snd_ctl_event_elem_get_name snd_ctl_event_elem_get_name_dylibloader_orig_asound
#define snd_ctl_event_elem_get_index snd_ctl_event_elem_get_index_dylibloader_orig_asound
#define snd_ctl_elem_list_alloc_space snd_ctl_elem_list_alloc_space_dylibloader_orig_asound
#define snd_ctl_elem_list_free_space snd_ctl_elem_list_free_space_dylibloader_orig_asound
#define snd_ctl_ascii_elem_id_get snd_ctl_ascii_elem_id_get_dylibloader_orig_asound
#define snd_ctl_ascii_elem_id_parse snd_ctl_ascii_elem_id_parse_dylibloader_orig_asound
#define snd_ctl_ascii_value_parse snd_ctl_ascii_value_parse_dylibloader_orig_asound
#define snd_ctl_elem_id_sizeof snd_ctl_elem_id_sizeof_dylibloader_orig_asound
#define snd_ctl_elem_id_malloc snd_ctl_elem_id_malloc_dylibloader_orig_asound
#define snd_ctl_elem_id_free snd_ctl_elem_id_free_dylibloader_orig_asound
#define snd_ctl_elem_id_clear snd_ctl_elem_id_clear_dylibloader_orig_asound
#define snd_ctl_elem_id_copy snd_ctl_elem_id_copy_dylibloader_orig_asound
#define snd_ctl_elem_id_get_numid snd_ctl_elem_id_get_numid_dylibloader_orig_asound
#define snd_ctl_elem_id_get_interface snd_ctl_elem_id_get_interface_dylibloader_orig_asound
#define snd_ctl_elem_id_get_device snd_ctl_elem_id_get_device_dylibloader_orig_asound
#define snd_ctl_elem_id_get_subdevice snd_ctl_elem_id_get_subdevice_dylibloader_orig_asound
#define snd_ctl_elem_id_get_name snd_ctl_elem_id_get_name_dylibloader_orig_asound
#define snd_ctl_elem_id_get_index snd_ctl_elem_id_get_index_dylibloader_orig_asound
#define snd_ctl_elem_id_set_numid snd_ctl_elem_id_set_numid_dylibloader_orig_asound
#define snd_ctl_elem_id_set_interface snd_ctl_elem_id_set_interface_dylibloader_orig_asound
#define snd_ctl_elem_id_set_device snd_ctl_elem_id_set_device_dylibloader_orig_asound
#define snd_ctl_elem_id_set_subdevice snd_ctl_elem_id_set_subdevice_dylibloader_orig_asound
#define snd_ctl_elem_id_set_name snd_ctl_elem_id_set_name_dylibloader_orig_asound
#define snd_ctl_elem_id_set_index snd_ctl_elem_id_set_index_dylibloader_orig_asound
#define snd_ctl_card_info_sizeof snd_ctl_card_info_sizeof_dylibloader_orig_asound
#define snd_ctl_card_info_malloc snd_ctl_card_info_malloc_dylibloader_orig_asound
#define snd_ctl_card_info_free snd_ctl_card_info_free_dylibloader_orig_asound
#define snd_ctl_card_info_clear snd_ctl_card_info_clear_dylibloader_orig_asound
#define snd_ctl_card_info_copy snd_ctl_card_info_copy_dylibloader_orig_asound
#define snd_ctl_card_info_get_card snd_ctl_card_info_get_card_dylibloader_orig_asound
#define snd_ctl_card_info_get_id snd_ctl_card_info_get_id_dylibloader_orig_asound
#define snd_ctl_card_info_get_driver snd_ctl_card_info_get_driver_dylibloader_orig_asound
#define snd_ctl_card_info_get_name snd_ctl_card_info_get_name_dylibloader_orig_asound
#define snd_ctl_card_info_get_longname snd_ctl_card_info_get_longname_dylibloader_orig_asound
#define snd_ctl_card_info_get_mixername snd_ctl_card_info_get_mixername_dylibloader_orig_asound
#define snd_ctl_card_info_get_components snd_ctl_card_info_get_components_dylibloader_orig_asound
#define snd_ctl_event_sizeof snd_ctl_event_sizeof_dylibloader_orig_asound
#define snd_ctl_event_malloc snd_ctl_event_malloc_dylibloader_orig_asound
#define snd_ctl_event_free snd_ctl_event_free_dylibloader_orig_asound
#define snd_ctl_event_clear snd_ctl_event_clear_dylibloader_orig_asound
#define snd_ctl_event_copy snd_ctl_event_copy_dylibloader_orig_asound
#define snd_ctl_event_get_type snd_ctl_event_get_type_dylibloader_orig_asound
#define snd_ctl_elem_list_sizeof snd_ctl_elem_list_sizeof_dylibloader_orig_asound
#define snd_ctl_elem_list_malloc snd_ctl_elem_list_malloc_dylibloader_orig_asound
#define snd_ctl_elem_list_free snd_ctl_elem_list_free_dylibloader_orig_asound
#define snd_ctl_elem_list_clear snd_ctl_elem_list_clear_dylibloader_orig_asound
#define snd_ctl_elem_list_copy snd_ctl_elem_list_copy_dylibloader_orig_asound
#define snd_ctl_elem_list_set_offset snd_ctl_elem_list_set_offset_dylibloader_orig_asound
#define snd_ctl_elem_list_get_used snd_ctl_elem_list_get_used_dylibloader_orig_asound
#define snd_ctl_elem_list_get_count snd_ctl_elem_list_get_count_dylibloader_orig_asound
#define snd_ctl_elem_list_get_id snd_ctl_elem_list_get_id_dylibloader_orig_asound
#define snd_ctl_elem_list_get_numid snd_ctl_elem_list_get_numid_dylibloader_orig_asound
#define snd_ctl_elem_list_get_interface snd_ctl_elem_list_get_interface_dylibloader_orig_asound
#define snd_ctl_elem_list_get_device snd_ctl_elem_list_get_device_dylibloader_orig_asound
#define snd_ctl_elem_list_get_subdevice snd_ctl_elem_list_get_subdevice_dylibloader_orig_asound
#define snd_ctl_elem_list_get_name snd_ctl_elem_list_get_name_dylibloader_orig_asound
#define snd_ctl_elem_list_get_index snd_ctl_elem_list_get_index_dylibloader_orig_asound
#define snd_ctl_elem_info_sizeof snd_ctl_elem_info_sizeof_dylibloader_orig_asound
#define snd_ctl_elem_info_malloc snd_ctl_elem_info_malloc_dylibloader_orig_asound
#define snd_ctl_elem_info_free snd_ctl_elem_info_free_dylibloader_orig_asound
#define snd_ctl_elem_info_clear snd_ctl_elem_info_clear_dylibloader_orig_asound
#define snd_ctl_elem_info_copy snd_ctl_elem_info_copy_dylibloader_orig_asound
#define snd_ctl_elem_info_get_type snd_ctl_elem_info_get_type_dylibloader_orig_asound
#define snd_ctl_elem_info_is_readable snd_ctl_elem_info_is_readable_dylibloader_orig_asound
#define snd_ctl_elem_info_is_writable snd_ctl_elem_info_is_writable_dylibloader_orig_asound
#define snd_ctl_elem_info_is_volatile snd_ctl_elem_info_is_volatile_dylibloader_orig_asound
#define snd_ctl_elem_info_is_inactive snd_ctl_elem_info_is_inactive_dylibloader_orig_asound
#define snd_ctl_elem_info_is_locked snd_ctl_elem_info_is_locked_dylibloader_orig_asound
#define snd_ctl_elem_info_is_tlv_readable snd_ctl_elem_info_is_tlv_readable_dylibloader_orig_asound
#define snd_ctl_elem_info_is_tlv_writable snd_ctl_elem_info_is_tlv_writable_dylibloader_orig_asound
#define snd_ctl_elem_info_is_tlv_commandable snd_ctl_elem_info_is_tlv_commandable_dylibloader_orig_asound
#define snd_ctl_elem_info_is_owner snd_ctl_elem_info_is_owner_dylibloader_orig_asound
#define snd_ctl_elem_info_is_user snd_ctl_elem_info_is_user_dylibloader_orig_asound
#define snd_ctl_elem_info_get_owner snd_ctl_elem_info_get_owner_dylibloader_orig_asound
#define snd_ctl_elem_info_get_count snd_ctl_elem_info_get_count_dylibloader_orig_asound
#define snd_ctl_elem_info_get_min snd_ctl_elem_info_get_min_dylibloader_orig_asound
#define snd_ctl_elem_info_get_max snd_ctl_elem_info_get_max_dylibloader_orig_asound
#define snd_ctl_elem_info_get_step snd_ctl_elem_info_get_step_dylibloader_orig_asound
#define snd_ctl_elem_info_get_min64 snd_ctl_elem_info_get_min64_dylibloader_orig_asound
#define snd_ctl_elem_info_get_max64 snd_ctl_elem_info_get_max64_dylibloader_orig_asound
#define snd_ctl_elem_info_get_step64 snd_ctl_elem_info_get_step64_dylibloader_orig_asound
#define snd_ctl_elem_info_get_items snd_ctl_elem_info_get_items_dylibloader_orig_asound
#define snd_ctl_elem_info_set_item snd_ctl_elem_info_set_item_dylibloader_orig_asound
#define snd_ctl_elem_info_get_item_name snd_ctl_elem_info_get_item_name_dylibloader_orig_asound
#define snd_ctl_elem_info_get_dimensions snd_ctl_elem_info_get_dimensions_dylibloader_orig_asound
#define snd_ctl_elem_info_get_dimension snd_ctl_elem_info_get_dimension_dylibloader_orig_asound
#define snd_ctl_elem_info_set_dimension snd_ctl_elem_info_set_dimension_dylibloader_orig_asound
#define snd_ctl_elem_info_get_id snd_ctl_elem_info_get_id_dylibloader_orig_asound
#define snd_ctl_elem_info_get_numid snd_ctl_elem_info_get_numid_dylibloader_orig_asound
#define snd_ctl_elem_info_get_interface snd_ctl_elem_info_get_interface_dylibloader_orig_asound
#define snd_ctl_elem_info_get_device snd_ctl_elem_info_get_device_dylibloader_orig_asound
#define snd_ctl_elem_info_get_subdevice snd_ctl_elem_info_get_subdevice_dylibloader_orig_asound
#define snd_ctl_elem_info_get_name snd_ctl_elem_info_get_name_dylibloader_orig_asound
#define snd_ctl_elem_info_get_index snd_ctl_elem_info_get_index_dylibloader_orig_asound
#define snd_ctl_elem_info_set_id snd_ctl_elem_info_set_id_dylibloader_orig_asound
#define snd_ctl_elem_info_set_numid snd_ctl_elem_info_set_numid_dylibloader_orig_asound
#define snd_ctl_elem_info_set_interface snd_ctl_elem_info_set_interface_dylibloader_orig_asound
#define snd_ctl_elem_info_set_device snd_ctl_elem_info_set_device_dylibloader_orig_asound
#define snd_ctl_elem_info_set_subdevice snd_ctl_elem_info_set_subdevice_dylibloader_orig_asound
#define snd_ctl_elem_info_set_name snd_ctl_elem_info_set_name_dylibloader_orig_asound
#define snd_ctl_elem_info_set_index snd_ctl_elem_info_set_index_dylibloader_orig_asound
#define snd_ctl_add_integer_elem_set snd_ctl_add_integer_elem_set_dylibloader_orig_asound
#define snd_ctl_add_integer64_elem_set snd_ctl_add_integer64_elem_set_dylibloader_orig_asound
#define snd_ctl_add_boolean_elem_set snd_ctl_add_boolean_elem_set_dylibloader_orig_asound
#define snd_ctl_add_enumerated_elem_set snd_ctl_add_enumerated_elem_set_dylibloader_orig_asound
#define snd_ctl_add_bytes_elem_set snd_ctl_add_bytes_elem_set_dylibloader_orig_asound
#define snd_ctl_elem_add_integer snd_ctl_elem_add_integer_dylibloader_orig_asound
#define snd_ctl_elem_add_integer64 snd_ctl_elem_add_integer64_dylibloader_orig_asound
#define snd_ctl_elem_add_boolean snd_ctl_elem_add_boolean_dylibloader_orig_asound
#define snd_ctl_elem_add_enumerated snd_ctl_elem_add_enumerated_dylibloader_orig_asound
#define snd_ctl_elem_add_iec958 snd_ctl_elem_add_iec958_dylibloader_orig_asound
#define snd_ctl_elem_remove snd_ctl_elem_remove_dylibloader_orig_asound
#define snd_ctl_elem_value_sizeof snd_ctl_elem_value_sizeof_dylibloader_orig_asound
#define snd_ctl_elem_value_malloc snd_ctl_elem_value_malloc_dylibloader_orig_asound
#define snd_ctl_elem_value_free snd_ctl_elem_value_free_dylibloader_orig_asound
#define snd_ctl_elem_value_clear snd_ctl_elem_value_clear_dylibloader_orig_asound
#define snd_ctl_elem_value_copy snd_ctl_elem_value_copy_dylibloader_orig_asound
#define snd_ctl_elem_value_compare snd_ctl_elem_value_compare_dylibloader_orig_asound
#define snd_ctl_elem_value_get_id snd_ctl_elem_value_get_id_dylibloader_orig_asound
#define snd_ctl_elem_value_get_numid snd_ctl_elem_value_get_numid_dylibloader_orig_asound
#define snd_ctl_elem_value_get_interface snd_ctl_elem_value_get_interface_dylibloader_orig_asound
#define snd_ctl_elem_value_get_device snd_ctl_elem_value_get_device_dylibloader_orig_asound
#define snd_ctl_elem_value_get_subdevice snd_ctl_elem_value_get_subdevice_dylibloader_orig_asound
#define snd_ctl_elem_value_get_name snd_ctl_elem_value_get_name_dylibloader_orig_asound
#define snd_ctl_elem_value_get_index snd_ctl_elem_value_get_index_dylibloader_orig_asound
#define snd_ctl_elem_value_set_id snd_ctl_elem_value_set_id_dylibloader_orig_asound
#define snd_ctl_elem_value_set_numid snd_ctl_elem_value_set_numid_dylibloader_orig_asound
#define snd_ctl_elem_value_set_interface snd_ctl_elem_value_set_interface_dylibloader_orig_asound
#define snd_ctl_elem_value_set_device snd_ctl_elem_value_set_device_dylibloader_orig_asound
#define snd_ctl_elem_value_set_subdevice snd_ctl_elem_value_set_subdevice_dylibloader_orig_asound
#define snd_ctl_elem_value_set_name snd_ctl_elem_value_set_name_dylibloader_orig_asound
#define snd_ctl_elem_value_set_index snd_ctl_elem_value_set_index_dylibloader_orig_asound
#define snd_ctl_elem_value_get_boolean snd_ctl_elem_value_get_boolean_dylibloader_orig_asound
#define snd_ctl_elem_value_get_integer snd_ctl_elem_value_get_integer_dylibloader_orig_asound
#define snd_ctl_elem_value_get_integer64 snd_ctl_elem_value_get_integer64_dylibloader_orig_asound
#define snd_ctl_elem_value_get_enumerated snd_ctl_elem_value_get_enumerated_dylibloader_orig_asound
#define snd_ctl_elem_value_get_byte snd_ctl_elem_value_get_byte_dylibloader_orig_asound
#define snd_ctl_elem_value_set_boolean snd_ctl_elem_value_set_boolean_dylibloader_orig_asound
#define snd_ctl_elem_value_set_integer snd_ctl_elem_value_set_integer_dylibloader_orig_asound
#define snd_ctl_elem_value_set_integer64 snd_ctl_elem_value_set_integer64_dylibloader_orig_asound
#define snd_ctl_elem_value_set_enumerated snd_ctl_elem_value_set_enumerated_dylibloader_orig_asound
#define snd_ctl_elem_value_set_byte snd_ctl_elem_value_set_byte_dylibloader_orig_asound
#define snd_ctl_elem_set_bytes snd_ctl_elem_set_bytes_dylibloader_orig_asound
#define snd_ctl_elem_value_get_bytes snd_ctl_elem_value_get_bytes_dylibloader_orig_asound
#define snd_ctl_elem_value_get_iec958 snd_ctl_elem_value_get_iec958_dylibloader_orig_asound
#define snd_ctl_elem_value_set_iec958 snd_ctl_elem_value_set_iec958_dylibloader_orig_asound
#define snd_tlv_parse_dB_info snd_tlv_parse_dB_info_dylibloader_orig_asound
#define snd_tlv_get_dB_range snd_tlv_get_dB_range_dylibloader_orig_asound
#define snd_tlv_convert_to_dB snd_tlv_convert_to_dB_dylibloader_orig_asound
#define snd_tlv_convert_from_dB snd_tlv_convert_from_dB_dylibloader_orig_asound
#define snd_ctl_get_dB_range snd_ctl_get_dB_range_dylibloader_orig_asound
#define snd_ctl_convert_to_dB snd_ctl_convert_to_dB_dylibloader_orig_asound
#define snd_ctl_convert_from_dB snd_ctl_convert_from_dB_dylibloader_orig_asound
#define snd_hctl_compare_fast snd_hctl_compare_fast_dylibloader_orig_asound
#define snd_hctl_open snd_hctl_open_dylibloader_orig_asound
#define snd_hctl_open_ctl snd_hctl_open_ctl_dylibloader_orig_asound
#define snd_hctl_close snd_hctl_close_dylibloader_orig_asound
#define snd_hctl_nonblock snd_hctl_nonblock_dylibloader_orig_asound
#define snd_hctl_poll_descriptors_count snd_hctl_poll_descriptors_count_dylibloader_orig_asound
#define snd_hctl_poll_descriptors snd_hctl_poll_descriptors_dylibloader_orig_asound
#define snd_hctl_poll_descriptors_revents snd_hctl_poll_descriptors_revents_dylibloader_orig_asound
#define snd_hctl_get_count snd_hctl_get_count_dylibloader_orig_asound
#define snd_hctl_set_compare snd_hctl_set_compare_dylibloader_orig_asound
#define snd_hctl_first_elem snd_hctl_first_elem_dylibloader_orig_asound
#define snd_hctl_last_elem snd_hctl_last_elem_dylibloader_orig_asound
#define snd_hctl_find_elem snd_hctl_find_elem_dylibloader_orig_asound
#define snd_hctl_set_callback snd_hctl_set_callback_dylibloader_orig_asound
#define snd_hctl_set_callback_private snd_hctl_set_callback_private_dylibloader_orig_asound
#define snd_hctl_get_callback_private snd_hctl_get_callback_private_dylibloader_orig_asound
#define snd_hctl_load snd_hctl_load_dylibloader_orig_asound
#define snd_hctl_free snd_hctl_free_dylibloader_orig_asound
#define snd_hctl_handle_events snd_hctl_handle_events_dylibloader_orig_asound
#define snd_hctl_name snd_hctl_name_dylibloader_orig_asound
#define snd_hctl_wait snd_hctl_wait_dylibloader_orig_asound
#define snd_hctl_ctl snd_hctl_ctl_dylibloader_orig_asound
#define snd_hctl_elem_next snd_hctl_elem_next_dylibloader_orig_asound
#define snd_hctl_elem_prev snd_hctl_elem_prev_dylibloader_orig_asound
#define snd_hctl_elem_info snd_hctl_elem_info_dylibloader_orig_asound
#define snd_hctl_elem_read snd_hctl_elem_read_dylibloader_orig_asound
#define snd_hctl_elem_write snd_hctl_elem_write_dylibloader_orig_asound
#define snd_hctl_elem_tlv_read snd_hctl_elem_tlv_read_dylibloader_orig_asound
#define snd_hctl_elem_tlv_write snd_hctl_elem_tlv_write_dylibloader_orig_asound
#define snd_hctl_elem_tlv_command snd_hctl_elem_tlv_command_dylibloader_orig_asound
#define snd_hctl_elem_get_hctl snd_hctl_elem_get_hctl_dylibloader_orig_asound
#define snd_hctl_elem_get_id snd_hctl_elem_get_id_dylibloader_orig_asound
#define snd_hctl_elem_get_numid snd_hctl_elem_get_numid_dylibloader_orig_asound
#define snd_hctl_elem_get_interface snd_hctl_elem_get_interface_dylibloader_orig_asound
#define snd_hctl_elem_get_device snd_hctl_elem_get_device_dylibloader_orig_asound
#define snd_hctl_elem_get_subdevice snd_hctl_elem_get_subdevice_dylibloader_orig_asound
#define snd_hctl_elem_get_name snd_hctl_elem_get_name_dylibloader_orig_asound
#define snd_hctl_elem_get_index snd_hctl_elem_get_index_dylibloader_orig_asound
#define snd_hctl_elem_set_callback snd_hctl_elem_set_callback_dylibloader_orig_asound
#define snd_hctl_elem_get_callback_private snd_hctl_elem_get_callback_private_dylibloader_orig_asound
#define snd_hctl_elem_set_callback_private snd_hctl_elem_set_callback_private_dylibloader_orig_asound
#define snd_sctl_build snd_sctl_build_dylibloader_orig_asound
#define snd_sctl_free snd_sctl_free_dylibloader_orig_asound
#define snd_sctl_install snd_sctl_install_dylibloader_orig_asound
#define snd_sctl_remove snd_sctl_remove_dylibloader_orig_asound
#define snd_mixer_open snd_mixer_open_dylibloader_orig_asound
#define snd_mixer_close snd_mixer_close_dylibloader_orig_asound
#define snd_mixer_first_elem snd_mixer_first_elem_dylibloader_orig_asound
#define snd_mixer_last_elem snd_mixer_last_elem_dylibloader_orig_asound
#define snd_mixer_handle_events snd_mixer_handle_events_dylibloader_orig_asound
#define snd_mixer_attach snd_mixer_attach_dylibloader_orig_asound
#define snd_mixer_attach_hctl snd_mixer_attach_hctl_dylibloader_orig_asound
#define snd_mixer_detach snd_mixer_detach_dylibloader_orig_asound
#define snd_mixer_detach_hctl snd_mixer_detach_hctl_dylibloader_orig_asound
#define snd_mixer_get_hctl snd_mixer_get_hctl_dylibloader_orig_asound
#define snd_mixer_poll_descriptors_count snd_mixer_poll_descriptors_count_dylibloader_orig_asound
#define snd_mixer_poll_descriptors snd_mixer_poll_descriptors_dylibloader_orig_asound
#define snd_mixer_poll_descriptors_revents snd_mixer_poll_descriptors_revents_dylibloader_orig_asound
#define snd_mixer_load snd_mixer_load_dylibloader_orig_asound
#define snd_mixer_free snd_mixer_free_dylibloader_orig_asound
#define snd_mixer_wait snd_mixer_wait_dylibloader_orig_asound
#define snd_mixer_set_compare snd_mixer_set_compare_dylibloader_orig_asound
#define snd_mixer_set_callback snd_mixer_set_callback_dylibloader_orig_asound
#define snd_mixer_get_callback_private snd_mixer_get_callback_private_dylibloader_orig_asound
#define snd_mixer_set_callback_private snd_mixer_set_callback_private_dylibloader_orig_asound
#define snd_mixer_get_count snd_mixer_get_count_dylibloader_orig_asound
#define snd_mixer_class_unregister snd_mixer_class_unregister_dylibloader_orig_asound
#define snd_mixer_elem_next snd_mixer_elem_next_dylibloader_orig_asound
#define snd_mixer_elem_prev snd_mixer_elem_prev_dylibloader_orig_asound
#define snd_mixer_elem_set_callback snd_mixer_elem_set_callback_dylibloader_orig_asound
#define snd_mixer_elem_get_callback_private snd_mixer_elem_get_callback_private_dylibloader_orig_asound
#define snd_mixer_elem_set_callback_private snd_mixer_elem_set_callback_private_dylibloader_orig_asound
#define snd_mixer_elem_get_type snd_mixer_elem_get_type_dylibloader_orig_asound
#define snd_mixer_class_register snd_mixer_class_register_dylibloader_orig_asound
#define snd_mixer_elem_new snd_mixer_elem_new_dylibloader_orig_asound
#define snd_mixer_elem_add snd_mixer_elem_add_dylibloader_orig_asound
#define snd_mixer_elem_remove snd_mixer_elem_remove_dylibloader_orig_asound
#define snd_mixer_elem_free snd_mixer_elem_free_dylibloader_orig_asound
#define snd_mixer_elem_info snd_mixer_elem_info_dylibloader_orig_asound
#define snd_mixer_elem_value snd_mixer_elem_value_dylibloader_orig_asound
#define snd_mixer_elem_attach snd_mixer_elem_attach_dylibloader_orig_asound
#define snd_mixer_elem_detach snd_mixer_elem_detach_dylibloader_orig_asound
#define snd_mixer_elem_empty snd_mixer_elem_empty_dylibloader_orig_asound
#define snd_mixer_elem_get_private snd_mixer_elem_get_private_dylibloader_orig_asound
#define snd_mixer_class_sizeof snd_mixer_class_sizeof_dylibloader_orig_asound
#define snd_mixer_class_malloc snd_mixer_class_malloc_dylibloader_orig_asound
#define snd_mixer_class_free snd_mixer_class_free_dylibloader_orig_asound
#define snd_mixer_class_copy snd_mixer_class_copy_dylibloader_orig_asound
#define snd_mixer_class_get_mixer snd_mixer_class_get_mixer_dylibloader_orig_asound
#define snd_mixer_class_get_event snd_mixer_class_get_event_dylibloader_orig_asound
#define snd_mixer_class_get_private snd_mixer_class_get_private_dylibloader_orig_asound
#define snd_mixer_class_get_compare snd_mixer_class_get_compare_dylibloader_orig_asound
#define snd_mixer_class_set_event snd_mixer_class_set_event_dylibloader_orig_asound
#define snd_mixer_class_set_private snd_mixer_class_set_private_dylibloader_orig_asound
#define snd_mixer_class_set_private_free snd_mixer_class_set_private_free_dylibloader_orig_asound
#define snd_mixer_class_set_compare snd_mixer_class_set_compare_dylibloader_orig_asound
#define snd_mixer_selem_channel_name snd_mixer_selem_channel_name_dylibloader_orig_asound
#define snd_mixer_selem_register snd_mixer_selem_register_dylibloader_orig_asound
#define snd_mixer_selem_get_id snd_mixer_selem_get_id_dylibloader_orig_asound
#define snd_mixer_selem_get_name snd_mixer_selem_get_name_dylibloader_orig_asound
#define snd_mixer_selem_get_index snd_mixer_selem_get_index_dylibloader_orig_asound
#define snd_mixer_find_selem snd_mixer_find_selem_dylibloader_orig_asound
#define snd_mixer_selem_is_active snd_mixer_selem_is_active_dylibloader_orig_asound
#define snd_mixer_selem_is_playback_mono snd_mixer_selem_is_playback_mono_dylibloader_orig_asound
#define snd_mixer_selem_has_playback_channel snd_mixer_selem_has_playback_channel_dylibloader_orig_asound
#define snd_mixer_selem_is_capture_mono snd_mixer_selem_is_capture_mono_dylibloader_orig_asound
#define snd_mixer_selem_has_capture_channel snd_mixer_selem_has_capture_channel_dylibloader_orig_asound
#define snd_mixer_selem_get_capture_group snd_mixer_selem_get_capture_group_dylibloader_orig_asound
#define snd_mixer_selem_has_common_volume snd_mixer_selem_has_common_volume_dylibloader_orig_asound
#define snd_mixer_selem_has_playback_volume snd_mixer_selem_has_playback_volume_dylibloader_orig_asound
#define snd_mixer_selem_has_playback_volume_joined snd_mixer_selem_has_playback_volume_joined_dylibloader_orig_asound
#define snd_mixer_selem_has_capture_volume snd_mixer_selem_has_capture_volume_dylibloader_orig_asound
#define snd_mixer_selem_has_capture_volume_joined snd_mixer_selem_has_capture_volume_joined_dylibloader_orig_asound
#define snd_mixer_selem_has_common_switch snd_mixer_selem_has_common_switch_dylibloader_orig_asound
#define snd_mixer_selem_has_playback_switch snd_mixer_selem_has_playback_switch_dylibloader_orig_asound
#define snd_mixer_selem_has_playback_switch_joined snd_mixer_selem_has_playback_switch_joined_dylibloader_orig_asound
#define snd_mixer_selem_has_capture_switch snd_mixer_selem_has_capture_switch_dylibloader_orig_asound
#define snd_mixer_selem_has_capture_switch_joined snd_mixer_selem_has_capture_switch_joined_dylibloader_orig_asound
#define snd_mixer_selem_has_capture_switch_exclusive snd_mixer_selem_has_capture_switch_exclusive_dylibloader_orig_asound
#define snd_mixer_selem_ask_playback_vol_dB snd_mixer_selem_ask_playback_vol_dB_dylibloader_orig_asound
#define snd_mixer_selem_ask_capture_vol_dB snd_mixer_selem_ask_capture_vol_dB_dylibloader_orig_asound
#define snd_mixer_selem_ask_playback_dB_vol snd_mixer_selem_ask_playback_dB_vol_dylibloader_orig_asound
#define snd_mixer_selem_ask_capture_dB_vol snd_mixer_selem_ask_capture_dB_vol_dylibloader_orig_asound
#define snd_mixer_selem_get_playback_volume snd_mixer_selem_get_playback_volume_dylibloader_orig_asound
#define snd_mixer_selem_get_capture_volume snd_mixer_selem_get_capture_volume_dylibloader_orig_asound
#define snd_mixer_selem_get_playback_dB snd_mixer_selem_get_playback_dB_dylibloader_orig_asound
#define snd_mixer_selem_get_capture_dB snd_mixer_selem_get_capture_dB_dylibloader_orig_asound
#define snd_mixer_selem_get_playback_switch snd_mixer_selem_get_playback_switch_dylibloader_orig_asound
#define snd_mixer_selem_get_capture_switch snd_mixer_selem_get_capture_switch_dylibloader_orig_asound
#define snd_mixer_selem_set_playback_volume snd_mixer_selem_set_playback_volume_dylibloader_orig_asound
#define snd_mixer_selem_set_capture_volume snd_mixer_selem_set_capture_volume_dylibloader_orig_asound
#define snd_mixer_selem_set_playback_dB snd_mixer_selem_set_playback_dB_dylibloader_orig_asound
#define snd_mixer_selem_set_capture_dB snd_mixer_selem_set_capture_dB_dylibloader_orig_asound
#define snd_mixer_selem_set_playback_volume_all snd_mixer_selem_set_playback_volume_all_dylibloader_orig_asound
#define snd_mixer_selem_set_capture_volume_all snd_mixer_selem_set_capture_volume_all_dylibloader_orig_asound
#define snd_mixer_selem_set_playback_dB_all snd_mixer_selem_set_playback_dB_all_dylibloader_orig_asound
#define snd_mixer_selem_set_capture_dB_all snd_mixer_selem_set_capture_dB_all_dylibloader_orig_asound
#define snd_mixer_selem_set_playback_switch snd_mixer_selem_set_playback_switch_dylibloader_orig_asound
#define snd_mixer_selem_set_capture_switch snd_mixer_selem_set_capture_switch_dylibloader_orig_asound
#define snd_mixer_selem_set_playback_switch_all snd_mixer_selem_set_playback_switch_all_dylibloader_orig_asound
#define snd_mixer_selem_set_capture_switch_all snd_mixer_selem_set_capture_switch_all_dylibloader_orig_asound
#define snd_mixer_selem_get_playback_volume_range snd_mixer_selem_get_playback_volume_range_dylibloader_orig_asound
#define snd_mixer_selem_get_playback_dB_range snd_mixer_selem_get_playback_dB_range_dylibloader_orig_asound
#define snd_mixer_selem_set_playback_volume_range snd_mixer_selem_set_playback_volume_range_dylibloader_orig_asound
#define snd_mixer_selem_get_capture_volume_range snd_mixer_selem_get_capture_volume_range_dylibloader_orig_asound
#define snd_mixer_selem_get_capture_dB_range snd_mixer_selem_get_capture_dB_range_dylibloader_orig_asound
#define snd_mixer_selem_set_capture_volume_range snd_mixer_selem_set_capture_volume_range_dylibloader_orig_asound
#define snd_mixer_selem_is_enumerated snd_mixer_selem_is_enumerated_dylibloader_orig_asound
#define snd_mixer_selem_is_enum_playback snd_mixer_selem_is_enum_playback_dylibloader_orig_asound
#define snd_mixer_selem_is_enum_capture snd_mixer_selem_is_enum_capture_dylibloader_orig_asound
#define snd_mixer_selem_get_enum_items snd_mixer_selem_get_enum_items_dylibloader_orig_asound
#define snd_mixer_selem_get_enum_item_name snd_mixer_selem_get_enum_item_name_dylibloader_orig_asound
#define snd_mixer_selem_get_enum_item snd_mixer_selem_get_enum_item_dylibloader_orig_asound
#define snd_mixer_selem_set_enum_item snd_mixer_selem_set_enum_item_dylibloader_orig_asound
#define snd_mixer_selem_id_sizeof snd_mixer_selem_id_sizeof_dylibloader_orig_asound
#define snd_mixer_selem_id_malloc snd_mixer_selem_id_malloc_dylibloader_orig_asound
#define snd_mixer_selem_id_free snd_mixer_selem_id_free_dylibloader_orig_asound
#define snd_mixer_selem_id_copy snd_mixer_selem_id_copy_dylibloader_orig_asound
#define snd_mixer_selem_id_get_name snd_mixer_selem_id_get_name_dylibloader_orig_asound
#define snd_mixer_selem_id_get_index snd_mixer_selem_id_get_index_dylibloader_orig_asound
#define snd_mixer_selem_id_set_name snd_mixer_selem_id_set_name_dylibloader_orig_asound
#define snd_mixer_selem_id_set_index snd_mixer_selem_id_set_index_dylibloader_orig_asound
#define snd_seq_open snd_seq_open_dylibloader_orig_asound
#define snd_seq_open_lconf snd_seq_open_lconf_dylibloader_orig_asound
#define snd_seq_name snd_seq_name_dylibloader_orig_asound
#define snd_seq_type snd_seq_type_dylibloader_orig_asound
#define snd_seq_close snd_seq_close_dylibloader_orig_asound
#define snd_seq_poll_descriptors_count snd_seq_poll_descriptors_count_dylibloader_orig_asound
#define snd_seq_poll_descriptors snd_seq_poll_descriptors_dylibloader_orig_asound
#define snd_seq_poll_descriptors_revents snd_seq_poll_descriptors_revents_dylibloader_orig_asound
#define snd_seq_nonblock snd_seq_nonblock_dylibloader_orig_asound
#define snd_seq_client_id snd_seq_client_id_dylibloader_orig_asound
#define snd_seq_get_output_buffer_size snd_seq_get_output_buffer_size_dylibloader_orig_asound
#define snd_seq_get_input_buffer_size snd_seq_get_input_buffer_size_dylibloader_orig_asound
#define snd_seq_set_output_buffer_size snd_seq_set_output_buffer_size_dylibloader_orig_asound
#define snd_seq_set_input_buffer_size snd_seq_set_input_buffer_size_dylibloader_orig_asound
#define snd_seq_system_info_sizeof snd_seq_system_info_sizeof_dylibloader_orig_asound
#define snd_seq_system_info_malloc snd_seq_system_info_malloc_dylibloader_orig_asound
#define snd_seq_system_info_free snd_seq_system_info_free_dylibloader_orig_asound
#define snd_seq_system_info_copy snd_seq_system_info_copy_dylibloader_orig_asound
#define snd_seq_system_info_get_queues snd_seq_system_info_get_queues_dylibloader_orig_asound
#define snd_seq_system_info_get_clients snd_seq_system_info_get_clients_dylibloader_orig_asound
#define snd_seq_system_info_get_ports snd_seq_system_info_get_ports_dylibloader_orig_asound
#define snd_seq_system_info_get_channels snd_seq_system_info_get_channels_dylibloader_orig_asound
#define snd_seq_system_info_get_cur_clients snd_seq_system_info_get_cur_clients_dylibloader_orig_asound
#define snd_seq_system_info_get_cur_queues snd_seq_system_info_get_cur_queues_dylibloader_orig_asound
#define snd_seq_system_info snd_seq_system_info_dylibloader_orig_asound
#define snd_seq_client_info_sizeof snd_seq_client_info_sizeof_dylibloader_orig_asound
#define snd_seq_client_info_malloc snd_seq_client_info_malloc_dylibloader_orig_asound
#define snd_seq_client_info_free snd_seq_client_info_free_dylibloader_orig_asound
#define snd_seq_client_info_copy snd_seq_client_info_copy_dylibloader_orig_asound
#define snd_seq_client_info_get_client snd_seq_client_info_get_client_dylibloader_orig_asound
#define snd_seq_client_info_get_type snd_seq_client_info_get_type_dylibloader_orig_asound
#define snd_seq_client_info_get_name snd_seq_client_info_get_name_dylibloader_orig_asound
#define snd_seq_client_info_get_broadcast_filter snd_seq_client_info_get_broadcast_filter_dylibloader_orig_asound
#define snd_seq_client_info_get_error_bounce snd_seq_client_info_get_error_bounce_dylibloader_orig_asound
#define snd_seq_client_info_get_card snd_seq_client_info_get_card_dylibloader_orig_asound
#define snd_seq_client_info_get_pid snd_seq_client_info_get_pid_dylibloader_orig_asound
#define snd_seq_client_info_get_event_filter snd_seq_client_info_get_event_filter_dylibloader_orig_asound
#define snd_seq_client_info_get_num_ports snd_seq_client_info_get_num_ports_dylibloader_orig_asound
#define snd_seq_client_info_get_event_lost snd_seq_client_info_get_event_lost_dylibloader_orig_asound
#define snd_seq_client_info_set_client snd_seq_client_info_set_client_dylibloader_orig_asound
#define snd_seq_client_info_set_name snd_seq_client_info_set_name_dylibloader_orig_asound
#define snd_seq_client_info_set_broadcast_filter snd_seq_client_info_set_broadcast_filter_dylibloader_orig_asound
#define snd_seq_client_info_set_error_bounce snd_seq_client_info_set_error_bounce_dylibloader_orig_asound
#define snd_seq_client_info_set_event_filter snd_seq_client_info_set_event_filter_dylibloader_orig_asound
#define snd_seq_client_info_event_filter_clear snd_seq_client_info_event_filter_clear_dylibloader_orig_asound
#define snd_seq_client_info_event_filter_add snd_seq_client_info_event_filter_add_dylibloader_orig_asound
#define snd_seq_client_info_event_filter_del snd_seq_client_info_event_filter_del_dylibloader_orig_asound
#define snd_seq_client_info_event_filter_check snd_seq_client_info_event_filter_check_dylibloader_orig_asound
#define snd_seq_get_client_info snd_seq_get_client_info_dylibloader_orig_asound
#define snd_seq_get_any_client_info snd_seq_get_any_client_info_dylibloader_orig_asound
#define snd_seq_set_client_info snd_seq_set_client_info_dylibloader_orig_asound
#define snd_seq_query_next_client snd_seq_query_next_client_dylibloader_orig_asound
#define snd_seq_client_pool_sizeof snd_seq_client_pool_sizeof_dylibloader_orig_asound
#define snd_seq_client_pool_malloc snd_seq_client_pool_malloc_dylibloader_orig_asound
#define snd_seq_client_pool_free snd_seq_client_pool_free_dylibloader_orig_asound
#define snd_seq_client_pool_copy snd_seq_client_pool_copy_dylibloader_orig_asound
#define snd_seq_client_pool_get_client snd_seq_client_pool_get_client_dylibloader_orig_asound
#define snd_seq_client_pool_get_output_pool snd_seq_client_pool_get_output_pool_dylibloader_orig_asound
#define snd_seq_client_pool_get_input_pool snd_seq_client_pool_get_input_pool_dylibloader_orig_asound
#define snd_seq_client_pool_get_output_room snd_seq_client_pool_get_output_room_dylibloader_orig_asound
#define snd_seq_client_pool_get_output_free snd_seq_client_pool_get_output_free_dylibloader_orig_asound
#define snd_seq_client_pool_get_input_free snd_seq_client_pool_get_input_free_dylibloader_orig_asound
#define snd_seq_client_pool_set_output_pool snd_seq_client_pool_set_output_pool_dylibloader_orig_asound
#define snd_seq_client_pool_set_input_pool snd_seq_client_pool_set_input_pool_dylibloader_orig_asound
#define snd_seq_client_pool_set_output_room snd_seq_client_pool_set_output_room_dylibloader_orig_asound
#define snd_seq_get_client_pool snd_seq_get_client_pool_dylibloader_orig_asound
#define snd_seq_set_client_pool snd_seq_set_client_pool_dylibloader_orig_asound
#define snd_seq_port_info_sizeof snd_seq_port_info_sizeof_dylibloader_orig_asound
#define snd_seq_port_info_malloc snd_seq_port_info_malloc_dylibloader_orig_asound
#define snd_seq_port_info_free snd_seq_port_info_free_dylibloader_orig_asound
#define snd_seq_port_info_copy snd_seq_port_info_copy_dylibloader_orig_asound
#define snd_seq_port_info_get_client snd_seq_port_info_get_client_dylibloader_orig_asound
#define snd_seq_port_info_get_port snd_seq_port_info_get_port_dylibloader_orig_asound
#define snd_seq_port_info_get_addr snd_seq_port_info_get_addr_dylibloader_orig_asound
#define snd_seq_port_info_get_name snd_seq_port_info_get_name_dylibloader_orig_asound
#define snd_seq_port_info_get_capability snd_seq_port_info_get_capability_dylibloader_orig_asound
#define snd_seq_port_info_get_type snd_seq_port_info_get_type_dylibloader_orig_asound
#define snd_seq_port_info_get_midi_channels snd_seq_port_info_get_midi_channels_dylibloader_orig_asound
#define snd_seq_port_info_get_midi_voices snd_seq_port_info_get_midi_voices_dylibloader_orig_asound
#define snd_seq_port_info_get_synth_voices snd_seq_port_info_get_synth_voices_dylibloader_orig_asound
#define snd_seq_port_info_get_read_use snd_seq_port_info_get_read_use_dylibloader_orig_asound
#define snd_seq_port_info_get_write_use snd_seq_port_info_get_write_use_dylibloader_orig_asound
#define snd_seq_port_info_get_port_specified snd_seq_port_info_get_port_specified_dylibloader_orig_asound
#define snd_seq_port_info_get_timestamping snd_seq_port_info_get_timestamping_dylibloader_orig_asound
#define snd_seq_port_info_get_timestamp_real snd_seq_port_info_get_timestamp_real_dylibloader_orig_asound
#define snd_seq_port_info_get_timestamp_queue snd_seq_port_info_get_timestamp_queue_dylibloader_orig_asound
#define snd_seq_port_info_set_client snd_seq_port_info_set_client_dylibloader_orig_asound
#define snd_seq_port_info_set_port snd_seq_port_info_set_port_dylibloader_orig_asound
#define snd_seq_port_info_set_addr snd_seq_port_info_set_addr_dylibloader_orig_asound
#define snd_seq_port_info_set_name snd_seq_port_info_set_name_dylibloader_orig_asound
#define snd_seq_port_info_set_capability snd_seq_port_info_set_capability_dylibloader_orig_asound
#define snd_seq_port_info_set_type snd_seq_port_info_set_type_dylibloader_orig_asound
#define snd_seq_port_info_set_midi_channels snd_seq_port_info_set_midi_channels_dylibloader_orig_asound
#define snd_seq_port_info_set_midi_voices snd_seq_port_info_set_midi_voices_dylibloader_orig_asound
#define snd_seq_port_info_set_synth_voices snd_seq_port_info_set_synth_voices_dylibloader_orig_asound
#define snd_seq_port_info_set_port_specified snd_seq_port_info_set_port_specified_dylibloader_orig_asound
#define snd_seq_port_info_set_timestamping snd_seq_port_info_set_timestamping_dylibloader_orig_asound
#define snd_seq_port_info_set_timestamp_real snd_seq_port_info_set_timestamp_real_dylibloader_orig_asound
#define snd_seq_port_info_set_timestamp_queue snd_seq_port_info_set_timestamp_queue_dylibloader_orig_asound
#define snd_seq_create_port snd_seq_create_port_dylibloader_orig_asound
#define snd_seq_delete_port snd_seq_delete_port_dylibloader_orig_asound
#define snd_seq_get_port_info snd_seq_get_port_info_dylibloader_orig_asound
#define snd_seq_get_any_port_info snd_seq_get_any_port_info_dylibloader_orig_asound
#define snd_seq_set_port_info snd_seq_set_port_info_dylibloader_orig_asound
#define snd_seq_query_next_port snd_seq_query_next_port_dylibloader_orig_asound
#define snd_seq_port_subscribe_sizeof snd_seq_port_subscribe_sizeof_dylibloader_orig_asound
#define snd_seq_port_subscribe_malloc snd_seq_port_subscribe_malloc_dylibloader_orig_asound
#define snd_seq_port_subscribe_free snd_seq_port_subscribe_free_dylibloader_orig_asound
#define snd_seq_port_subscribe_copy snd_seq_port_subscribe_copy_dylibloader_orig_asound
#define snd_seq_port_subscribe_get_sender snd_seq_port_subscribe_get_sender_dylibloader_orig_asound
#define snd_seq_port_subscribe_get_dest snd_seq_port_subscribe_get_dest_dylibloader_orig_asound
#define snd_seq_port_subscribe_get_queue snd_seq_port_subscribe_get_queue_dylibloader_orig_asound
#define snd_seq_port_subscribe_get_exclusive snd_seq_port_subscribe_get_exclusive_dylibloader_orig_asound
#define snd_seq_port_subscribe_get_time_update snd_seq_port_subscribe_get_time_update_dylibloader_orig_asound
#define snd_seq_port_subscribe_get_time_real snd_seq_port_subscribe_get_time_real_dylibloader_orig_asound
#define snd_seq_port_subscribe_set_sender snd_seq_port_subscribe_set_sender_dylibloader_orig_asound
#define snd_seq_port_subscribe_set_dest snd_seq_port_subscribe_set_dest_dylibloader_orig_asound
#define snd_seq_port_subscribe_set_queue snd_seq_port_subscribe_set_queue_dylibloader_orig_asound
#define snd_seq_port_subscribe_set_exclusive snd_seq_port_subscribe_set_exclusive_dylibloader_orig_asound
#define snd_seq_port_subscribe_set_time_update snd_seq_port_subscribe_set_time_update_dylibloader_orig_asound
#define snd_seq_port_subscribe_set_time_real snd_seq_port_subscribe_set_time_real_dylibloader_orig_asound
#define snd_seq_get_port_subscription snd_seq_get_port_subscription_dylibloader_orig_asound
#define snd_seq_subscribe_port snd_seq_subscribe_port_dylibloader_orig_asound
#define snd_seq_unsubscribe_port snd_seq_unsubscribe_port_dylibloader_orig_asound
#define snd_seq_query_subscribe_sizeof snd_seq_query_subscribe_sizeof_dylibloader_orig_asound
#define snd_seq_query_subscribe_malloc snd_seq_query_subscribe_malloc_dylibloader_orig_asound
#define snd_seq_query_subscribe_free snd_seq_query_subscribe_free_dylibloader_orig_asound
#define snd_seq_query_subscribe_copy snd_seq_query_subscribe_copy_dylibloader_orig_asound
#define snd_seq_query_subscribe_get_client snd_seq_query_subscribe_get_client_dylibloader_orig_asound
#define snd_seq_query_subscribe_get_port snd_seq_query_subscribe_get_port_dylibloader_orig_asound
#define snd_seq_query_subscribe_get_root snd_seq_query_subscribe_get_root_dylibloader_orig_asound
#define snd_seq_query_subscribe_get_type snd_seq_query_subscribe_get_type_dylibloader_orig_asound
#define snd_seq_query_subscribe_get_index snd_seq_query_subscribe_get_index_dylibloader_orig_asound
#define snd_seq_query_subscribe_get_num_subs snd_seq_query_subscribe_get_num_subs_dylibloader_orig_asound
#define snd_seq_query_subscribe_get_addr snd_seq_query_subscribe_get_addr_dylibloader_orig_asound
#define snd_seq_query_subscribe_get_queue snd_seq_query_subscribe_get_queue_dylibloader_orig_asound
#define snd_seq_query_subscribe_get_exclusive snd_seq_query_subscribe_get_exclusive_dylibloader_orig_asound
#define snd_seq_query_subscribe_get_time_update snd_seq_query_subscribe_get_time_update_dylibloader_orig_asound
#define snd_seq_query_subscribe_get_time_real snd_seq_query_subscribe_get_time_real_dylibloader_orig_asound
#define snd_seq_query_subscribe_set_client snd_seq_query_subscribe_set_client_dylibloader_orig_asound
#define snd_seq_query_subscribe_set_port snd_seq_query_subscribe_set_port_dylibloader_orig_asound
#define snd_seq_query_subscribe_set_root snd_seq_query_subscribe_set_root_dylibloader_orig_asound
#define snd_seq_query_subscribe_set_type snd_seq_query_subscribe_set_type_dylibloader_orig_asound
#define snd_seq_query_subscribe_set_index snd_seq_query_subscribe_set_index_dylibloader_orig_asound
#define snd_seq_query_port_subscribers snd_seq_query_port_subscribers_dylibloader_orig_asound
#define snd_seq_queue_info_sizeof snd_seq_queue_info_sizeof_dylibloader_orig_asound
#define snd_seq_queue_info_malloc snd_seq_queue_info_malloc_dylibloader_orig_asound
#define snd_seq_queue_info_free snd_seq_queue_info_free_dylibloader_orig_asound
#define snd_seq_queue_info_copy snd_seq_queue_info_copy_dylibloader_orig_asound
#define snd_seq_queue_info_get_queue snd_seq_queue_info_get_queue_dylibloader_orig_asound
#define snd_seq_queue_info_get_name snd_seq_queue_info_get_name_dylibloader_orig_asound
#define snd_seq_queue_info_get_owner snd_seq_queue_info_get_owner_dylibloader_orig_asound
#define snd_seq_queue_info_get_locked snd_seq_queue_info_get_locked_dylibloader_orig_asound
#define snd_seq_queue_info_get_flags snd_seq_queue_info_get_flags_dylibloader_orig_asound
#define snd_seq_queue_info_set_name snd_seq_queue_info_set_name_dylibloader_orig_asound
#define snd_seq_queue_info_set_owner snd_seq_queue_info_set_owner_dylibloader_orig_asound
#define snd_seq_queue_info_set_locked snd_seq_queue_info_set_locked_dylibloader_orig_asound
#define snd_seq_queue_info_set_flags snd_seq_queue_info_set_flags_dylibloader_orig_asound
#define snd_seq_create_queue snd_seq_create_queue_dylibloader_orig_asound
#define snd_seq_alloc_named_queue snd_seq_alloc_named_queue_dylibloader_orig_asound
#define snd_seq_alloc_queue snd_seq_alloc_queue_dylibloader_orig_asound
#define snd_seq_free_queue snd_seq_free_queue_dylibloader_orig_asound
#define snd_seq_get_queue_info snd_seq_get_queue_info_dylibloader_orig_asound
#define snd_seq_set_queue_info snd_seq_set_queue_info_dylibloader_orig_asound
#define snd_seq_query_named_queue snd_seq_query_named_queue_dylibloader_orig_asound
#define snd_seq_get_queue_usage snd_seq_get_queue_usage_dylibloader_orig_asound
#define snd_seq_set_queue_usage snd_seq_set_queue_usage_dylibloader_orig_asound
#define snd_seq_queue_status_sizeof snd_seq_queue_status_sizeof_dylibloader_orig_asound
#define snd_seq_queue_status_malloc snd_seq_queue_status_malloc_dylibloader_orig_asound
#define snd_seq_queue_status_free snd_seq_queue_status_free_dylibloader_orig_asound
#define snd_seq_queue_status_copy snd_seq_queue_status_copy_dylibloader_orig_asound
#define snd_seq_queue_status_get_queue snd_seq_queue_status_get_queue_dylibloader_orig_asound
#define snd_seq_queue_status_get_events snd_seq_queue_status_get_events_dylibloader_orig_asound
#define snd_seq_queue_status_get_tick_time snd_seq_queue_status_get_tick_time_dylibloader_orig_asound
#define snd_seq_queue_status_get_real_time snd_seq_queue_status_get_real_time_dylibloader_orig_asound
#define snd_seq_queue_status_get_status snd_seq_queue_status_get_status_dylibloader_orig_asound
#define snd_seq_get_queue_status snd_seq_get_queue_status_dylibloader_orig_asound
#define snd_seq_queue_tempo_sizeof snd_seq_queue_tempo_sizeof_dylibloader_orig_asound
#define snd_seq_queue_tempo_malloc snd_seq_queue_tempo_malloc_dylibloader_orig_asound
#define snd_seq_queue_tempo_free snd_seq_queue_tempo_free_dylibloader_orig_asound
#define snd_seq_queue_tempo_copy snd_seq_queue_tempo_copy_dylibloader_orig_asound
#define snd_seq_queue_tempo_get_queue snd_seq_queue_tempo_get_queue_dylibloader_orig_asound
#define snd_seq_queue_tempo_get_tempo snd_seq_queue_tempo_get_tempo_dylibloader_orig_asound
#define snd_seq_queue_tempo_get_ppq snd_seq_queue_tempo_get_ppq_dylibloader_orig_asound
#define snd_seq_queue_tempo_get_skew snd_seq_queue_tempo_get_skew_dylibloader_orig_asound
#define snd_seq_queue_tempo_get_skew_base snd_seq_queue_tempo_get_skew_base_dylibloader_orig_asound
#define snd_seq_queue_tempo_set_tempo snd_seq_queue_tempo_set_tempo_dylibloader_orig_asound
#define snd_seq_queue_tempo_set_ppq snd_seq_queue_tempo_set_ppq_dylibloader_orig_asound
#define snd_seq_queue_tempo_set_skew snd_seq_queue_tempo_set_skew_dylibloader_orig_asound
#define snd_seq_queue_tempo_set_skew_base snd_seq_queue_tempo_set_skew_base_dylibloader_orig_asound
#define snd_seq_get_queue_tempo snd_seq_get_queue_tempo_dylibloader_orig_asound
#define snd_seq_set_queue_tempo snd_seq_set_queue_tempo_dylibloader_orig_asound
#define snd_seq_queue_timer_sizeof snd_seq_queue_timer_sizeof_dylibloader_orig_asound
#define snd_seq_queue_timer_malloc snd_seq_queue_timer_malloc_dylibloader_orig_asound
#define snd_seq_queue_timer_free snd_seq_queue_timer_free_dylibloader_orig_asound
#define snd_seq_queue_timer_copy snd_seq_queue_timer_copy_dylibloader_orig_asound
#define snd_seq_queue_timer_get_queue snd_seq_queue_timer_get_queue_dylibloader_orig_asound
#define snd_seq_queue_timer_get_type snd_seq_queue_timer_get_type_dylibloader_orig_asound
#define snd_seq_queue_timer_get_id snd_seq_queue_timer_get_id_dylibloader_orig_asound
#define snd_seq_queue_timer_get_resolution snd_seq_queue_timer_get_resolution_dylibloader_orig_asound
#define snd_seq_queue_timer_set_type snd_seq_queue_timer_set_type_dylibloader_orig_asound
#define snd_seq_queue_timer_set_id snd_seq_queue_timer_set_id_dylibloader_orig_asound
#define snd_seq_queue_timer_set_resolution snd_seq_queue_timer_set_resolution_dylibloader_orig_asound
#define snd_seq_get_queue_timer snd_seq_get_queue_timer_dylibloader_orig_asound
#define snd_seq_set_queue_timer snd_seq_set_queue_timer_dylibloader_orig_asound
#define snd_seq_free_event snd_seq_free_event_dylibloader_orig_asound
#define snd_seq_event_length snd_seq_event_length_dylibloader_orig_asound
#define snd_seq_event_output snd_seq_event_output_dylibloader_orig_asound
#define snd_seq_event_output_buffer snd_seq_event_output_buffer_dylibloader_orig_asound
#define snd_seq_event_output_direct snd_seq_event_output_direct_dylibloader_orig_asound
#define snd_seq_event_input snd_seq_event_input_dylibloader_orig_asound
#define snd_seq_event_input_pending snd_seq_event_input_pending_dylibloader_orig_asound
#define snd_seq_drain_output snd_seq_drain_output_dylibloader_orig_asound
#define snd_seq_event_output_pending snd_seq_event_output_pending_dylibloader_orig_asound
#define snd_seq_extract_output snd_seq_extract_output_dylibloader_orig_asound
#define snd_seq_drop_output snd_seq_drop_output_dylibloader_orig_asound
#define snd_seq_drop_output_buffer snd_seq_drop_output_buffer_dylibloader_orig_asound
#define snd_seq_drop_input snd_seq_drop_input_dylibloader_orig_asound
#define snd_seq_drop_input_buffer snd_seq_drop_input_buffer_dylibloader_orig_asound
#define snd_seq_remove_events_sizeof snd_seq_remove_events_sizeof_dylibloader_orig_asound
#define snd_seq_remove_events_malloc snd_seq_remove_events_malloc_dylibloader_orig_asound
#define snd_seq_remove_events_free snd_seq_remove_events_free_dylibloader_orig_asound
#define snd_seq_remove_events_copy snd_seq_remove_events_copy_dylibloader_orig_asound
#define snd_seq_remove_events_get_condition snd_seq_remove_events_get_condition_dylibloader_orig_asound
#define snd_seq_remove_events_get_queue snd_seq_remove_events_get_queue_dylibloader_orig_asound
#define snd_seq_remove_events_get_time snd_seq_remove_events_get_time_dylibloader_orig_asound
#define snd_seq_remove_events_get_dest snd_seq_remove_events_get_dest_dylibloader_orig_asound
#define snd_seq_remove_events_get_channel snd_seq_remove_events_get_channel_dylibloader_orig_asound
#define snd_seq_remove_events_get_event_type snd_seq_remove_events_get_event_type_dylibloader_orig_asound
#define snd_seq_remove_events_get_tag snd_seq_remove_events_get_tag_dylibloader_orig_asound
#define snd_seq_remove_events_set_condition snd_seq_remove_events_set_condition_dylibloader_orig_asound
#define snd_seq_remove_events_set_queue snd_seq_remove_events_set_queue_dylibloader_orig_asound
#define snd_seq_remove_events_set_time snd_seq_remove_events_set_time_dylibloader_orig_asound
#define snd_seq_remove_events_set_dest snd_seq_remove_events_set_dest_dylibloader_orig_asound
#define snd_seq_remove_events_set_channel snd_seq_remove_events_set_channel_dylibloader_orig_asound
#define snd_seq_remove_events_set_event_type snd_seq_remove_events_set_event_type_dylibloader_orig_asound
#define snd_seq_remove_events_set_tag snd_seq_remove_events_set_tag_dylibloader_orig_asound
#define snd_seq_remove_events snd_seq_remove_events_dylibloader_orig_asound
#define snd_seq_set_bit snd_seq_set_bit_dylibloader_orig_asound
#define snd_seq_unset_bit snd_seq_unset_bit_dylibloader_orig_asound
#define snd_seq_change_bit snd_seq_change_bit_dylibloader_orig_asound
#define snd_seq_get_bit snd_seq_get_bit_dylibloader_orig_asound
#define snd_seq_control_queue snd_seq_control_queue_dylibloader_orig_asound
#define snd_seq_create_simple_port snd_seq_create_simple_port_dylibloader_orig_asound
#define snd_seq_delete_simple_port snd_seq_delete_simple_port_dylibloader_orig_asound
#define snd_seq_connect_from snd_seq_connect_from_dylibloader_orig_asound
#define snd_seq_connect_to snd_seq_connect_to_dylibloader_orig_asound
#define snd_seq_disconnect_from snd_seq_disconnect_from_dylibloader_orig_asound
#define snd_seq_disconnect_to snd_seq_disconnect_to_dylibloader_orig_asound
#define snd_seq_set_client_name snd_seq_set_client_name_dylibloader_orig_asound
#define snd_seq_set_client_event_filter snd_seq_set_client_event_filter_dylibloader_orig_asound
#define snd_seq_set_client_pool_output snd_seq_set_client_pool_output_dylibloader_orig_asound
#define snd_seq_set_client_pool_output_room snd_seq_set_client_pool_output_room_dylibloader_orig_asound
#define snd_seq_set_client_pool_input snd_seq_set_client_pool_input_dylibloader_orig_asound
#define snd_seq_sync_output_queue snd_seq_sync_output_queue_dylibloader_orig_asound
#define snd_seq_parse_address snd_seq_parse_address_dylibloader_orig_asound
#define snd_seq_reset_pool_output snd_seq_reset_pool_output_dylibloader_orig_asound
#define snd_seq_reset_pool_input snd_seq_reset_pool_input_dylibloader_orig_asound
#define snd_midi_event_new snd_midi_event_new_dylibloader_orig_asound
#define snd_midi_event_resize_buffer snd_midi_event_resize_buffer_dylibloader_orig_asound
#define snd_midi_event_free snd_midi_event_free_dylibloader_orig_asound
#define snd_midi_event_init snd_midi_event_init_dylibloader_orig_asound
#define snd_midi_event_reset_encode snd_midi_event_reset_encode_dylibloader_orig_asound
#define snd_midi_event_reset_decode snd_midi_event_reset_decode_dylibloader_orig_asound
#define snd_midi_event_no_status snd_midi_event_no_status_dylibloader_orig_asound
#define snd_midi_event_encode snd_midi_event_encode_dylibloader_orig_asound
#define snd_midi_event_encode_byte snd_midi_event_encode_byte_dylibloader_orig_asound
#define snd_midi_event_decode snd_midi_event_decode_dylibloader_orig_asound
#include <thirdparty/linuxbsd_headers/alsa/asoundlib.h> // IWYU pragma: export.
#undef snd_asoundlib_version
#undef snd_dlopen
#undef snd_dlsym
#undef snd_dlclose
#undef snd_async_add_handler
#undef snd_async_del_handler
#undef snd_async_handler_get_fd
#undef snd_async_handler_get_signo
#undef snd_async_handler_get_callback_private
#undef snd_shm_area_create
#undef snd_shm_area_share
#undef snd_shm_area_destroy
#undef snd_user_file
#undef snd_input_stdio_open
#undef snd_input_stdio_attach
#undef snd_input_buffer_open
#undef snd_input_close
#undef snd_input_scanf
#undef snd_input_gets
#undef snd_input_getc
#undef snd_input_ungetc
#undef snd_output_stdio_open
#undef snd_output_stdio_attach
#undef snd_output_buffer_open
#undef snd_output_buffer_string
#undef snd_output_close
#undef snd_output_printf
#undef snd_output_vprintf
#undef snd_output_puts
#undef snd_output_putc
#undef snd_output_flush
#undef snd_strerror
#undef snd_lib_error_set_handler
#undef snd_lib_error_set_local
#undef snd_config_top
#undef snd_config_load
#undef snd_config_load_override
#undef snd_config_save
#undef snd_config_update
#undef snd_config_update_r
#undef snd_config_update_free
#undef snd_config_update_free_global
#undef snd_config_update_ref
#undef snd_config_ref
#undef snd_config_unref
#undef snd_config_search
#undef snd_config_searchv
#undef snd_config_search_definition
#undef snd_config_expand
#undef snd_config_evaluate
#undef snd_config_add
#undef snd_config_delete
#undef snd_config_delete_compound_members
#undef snd_config_copy
#undef snd_config_make
#undef snd_config_make_integer
#undef snd_config_make_integer64
#undef snd_config_make_real
#undef snd_config_make_string
#undef snd_config_make_pointer
#undef snd_config_make_compound
#undef snd_config_imake_integer
#undef snd_config_imake_integer64
#undef snd_config_imake_real
#undef snd_config_imake_string
#undef snd_config_imake_safe_string
#undef snd_config_imake_pointer
#undef snd_config_get_type
#undef snd_config_set_id
#undef snd_config_set_integer
#undef snd_config_set_integer64
#undef snd_config_set_real
#undef snd_config_set_string
#undef snd_config_set_ascii
#undef snd_config_set_pointer
#undef snd_config_get_id
#undef snd_config_get_integer
#undef snd_config_get_integer64
#undef snd_config_get_real
#undef snd_config_get_ireal
#undef snd_config_get_string
#undef snd_config_get_ascii
#undef snd_config_get_pointer
#undef snd_config_test_id
#undef snd_config_iterator_first
#undef snd_config_iterator_next
#undef snd_config_iterator_end
#undef snd_config_iterator_entry
#undef snd_config_get_bool_ascii
#undef snd_config_get_bool
#undef snd_config_get_ctl_iface_ascii
#undef snd_config_get_ctl_iface
#undef snd_names_list
#undef snd_names_list_free
#undef snd_pcm_open
#undef snd_pcm_open_lconf
#undef snd_pcm_open_fallback
#undef snd_pcm_close
#undef snd_pcm_name
#undef snd_pcm_type
#undef snd_pcm_stream
#undef snd_pcm_poll_descriptors_count
#undef snd_pcm_poll_descriptors
#undef snd_pcm_poll_descriptors_revents
#undef snd_pcm_nonblock
#undef snd_async_add_pcm_handler
#undef snd_async_handler_get_pcm
#undef snd_pcm_info
#undef snd_pcm_hw_params_current
#undef snd_pcm_hw_params
#undef snd_pcm_hw_free
#undef snd_pcm_sw_params_current
#undef snd_pcm_sw_params
#undef snd_pcm_prepare
#undef snd_pcm_reset
#undef snd_pcm_status
#undef snd_pcm_start
#undef snd_pcm_drop
#undef snd_pcm_drain
#undef snd_pcm_pause
#undef snd_pcm_state
#undef snd_pcm_hwsync
#undef snd_pcm_delay
#undef snd_pcm_resume
#undef snd_pcm_htimestamp
#undef snd_pcm_avail
#undef snd_pcm_avail_update
#undef snd_pcm_avail_delay
#undef snd_pcm_rewindable
#undef snd_pcm_rewind
#undef snd_pcm_forwardable
#undef snd_pcm_forward
#undef snd_pcm_writei
#undef snd_pcm_readi
#undef snd_pcm_writen
#undef snd_pcm_readn
#undef snd_pcm_wait
#undef snd_pcm_link
#undef snd_pcm_unlink
#undef snd_pcm_query_chmaps
#undef snd_pcm_query_chmaps_from_hw
#undef snd_pcm_free_chmaps
#undef snd_pcm_get_chmap
#undef snd_pcm_set_chmap
#undef snd_pcm_chmap_type_name
#undef snd_pcm_chmap_name
#undef snd_pcm_chmap_long_name
#undef snd_pcm_chmap_print
#undef snd_pcm_chmap_from_string
#undef snd_pcm_chmap_parse_string
#undef snd_pcm_recover
#undef snd_pcm_set_params
#undef snd_pcm_get_params
#undef snd_pcm_info_sizeof
#undef snd_pcm_info_malloc
#undef snd_pcm_info_free
#undef snd_pcm_info_copy
#undef snd_pcm_info_get_device
#undef snd_pcm_info_get_subdevice
#undef snd_pcm_info_get_stream
#undef snd_pcm_info_get_card
#undef snd_pcm_info_get_id
#undef snd_pcm_info_get_name
#undef snd_pcm_info_get_subdevice_name
#undef snd_pcm_info_get_class
#undef snd_pcm_info_get_subclass
#undef snd_pcm_info_get_subdevices_count
#undef snd_pcm_info_get_subdevices_avail
#undef snd_pcm_info_get_sync
#undef snd_pcm_info_set_device
#undef snd_pcm_info_set_subdevice
#undef snd_pcm_info_set_stream
#undef snd_pcm_hw_params_any
#undef snd_pcm_hw_params_can_mmap_sample_resolution
#undef snd_pcm_hw_params_is_double
#undef snd_pcm_hw_params_is_batch
#undef snd_pcm_hw_params_is_block_transfer
#undef snd_pcm_hw_params_is_monotonic
#undef snd_pcm_hw_params_can_overrange
#undef snd_pcm_hw_params_can_pause
#undef snd_pcm_hw_params_can_resume
#undef snd_pcm_hw_params_is_half_duplex
#undef snd_pcm_hw_params_is_joint_duplex
#undef snd_pcm_hw_params_can_sync_start
#undef snd_pcm_hw_params_can_disable_period_wakeup
#undef snd_pcm_hw_params_supports_audio_wallclock_ts
#undef snd_pcm_hw_params_supports_audio_ts_type
#undef snd_pcm_hw_params_get_rate_numden
#undef snd_pcm_hw_params_get_sbits
#undef snd_pcm_hw_params_get_fifo_size
#undef snd_pcm_hw_params_sizeof
#undef snd_pcm_hw_params_malloc
#undef snd_pcm_hw_params_free
#undef snd_pcm_hw_params_copy
#undef snd_pcm_hw_params_get_access
#undef snd_pcm_hw_params_test_access
#undef snd_pcm_hw_params_set_access
#undef snd_pcm_hw_params_set_access_first
#undef snd_pcm_hw_params_set_access_last
#undef snd_pcm_hw_params_set_access_mask
#undef snd_pcm_hw_params_get_access_mask
#undef snd_pcm_hw_params_get_format
#undef snd_pcm_hw_params_test_format
#undef snd_pcm_hw_params_set_format
#undef snd_pcm_hw_params_set_format_first
#undef snd_pcm_hw_params_set_format_last
#undef snd_pcm_hw_params_set_format_mask
#undef snd_pcm_hw_params_get_format_mask
#undef snd_pcm_hw_params_get_subformat
#undef snd_pcm_hw_params_test_subformat
#undef snd_pcm_hw_params_set_subformat
#undef snd_pcm_hw_params_set_subformat_first
#undef snd_pcm_hw_params_set_subformat_last
#undef snd_pcm_hw_params_set_subformat_mask
#undef snd_pcm_hw_params_get_subformat_mask
#undef snd_pcm_hw_params_get_channels
#undef snd_pcm_hw_params_get_channels_min
#undef snd_pcm_hw_params_get_channels_max
#undef snd_pcm_hw_params_test_channels
#undef snd_pcm_hw_params_set_channels
#undef snd_pcm_hw_params_set_channels_min
#undef snd_pcm_hw_params_set_channels_max
#undef snd_pcm_hw_params_set_channels_minmax
#undef snd_pcm_hw_params_set_channels_near
#undef snd_pcm_hw_params_set_channels_first
#undef snd_pcm_hw_params_set_channels_last
#undef snd_pcm_hw_params_get_rate
#undef snd_pcm_hw_params_get_rate_min
#undef snd_pcm_hw_params_get_rate_max
#undef snd_pcm_hw_params_test_rate
#undef snd_pcm_hw_params_set_rate
#undef snd_pcm_hw_params_set_rate_min
#undef snd_pcm_hw_params_set_rate_max
#undef snd_pcm_hw_params_set_rate_minmax
#undef snd_pcm_hw_params_set_rate_near
#undef snd_pcm_hw_params_set_rate_first
#undef snd_pcm_hw_params_set_rate_last
#undef snd_pcm_hw_params_set_rate_resample
#undef snd_pcm_hw_params_get_rate_resample
#undef snd_pcm_hw_params_set_export_buffer
#undef snd_pcm_hw_params_get_export_buffer
#undef snd_pcm_hw_params_set_period_wakeup
#undef snd_pcm_hw_params_get_period_wakeup
#undef snd_pcm_hw_params_get_period_time
#undef snd_pcm_hw_params_get_period_time_min
#undef snd_pcm_hw_params_get_period_time_max
#undef snd_pcm_hw_params_test_period_time
#undef snd_pcm_hw_params_set_period_time
#undef snd_pcm_hw_params_set_period_time_min
#undef snd_pcm_hw_params_set_period_time_max
#undef snd_pcm_hw_params_set_period_time_minmax
#undef snd_pcm_hw_params_set_period_time_near
#undef snd_pcm_hw_params_set_period_time_first
#undef snd_pcm_hw_params_set_period_time_last
#undef snd_pcm_hw_params_get_period_size
#undef snd_pcm_hw_params_get_period_size_min
#undef snd_pcm_hw_params_get_period_size_max
#undef snd_pcm_hw_params_test_period_size
#undef snd_pcm_hw_params_set_period_size
#undef snd_pcm_hw_params_set_period_size_min
#undef snd_pcm_hw_params_set_period_size_max
#undef snd_pcm_hw_params_set_period_size_minmax
#undef snd_pcm_hw_params_set_period_size_near
#undef snd_pcm_hw_params_set_period_size_first
#undef snd_pcm_hw_params_set_period_size_last
#undef snd_pcm_hw_params_set_period_size_integer
#undef snd_pcm_hw_params_get_periods
#undef snd_pcm_hw_params_get_periods_min
#undef snd_pcm_hw_params_get_periods_max
#undef snd_pcm_hw_params_test_periods
#undef snd_pcm_hw_params_set_periods
#undef snd_pcm_hw_params_set_periods_min
#undef snd_pcm_hw_params_set_periods_max
#undef snd_pcm_hw_params_set_periods_minmax
#undef snd_pcm_hw_params_set_periods_near
#undef snd_pcm_hw_params_set_periods_first
#undef snd_pcm_hw_params_set_periods_last
#undef snd_pcm_hw_params_set_periods_integer
#undef snd_pcm_hw_params_get_buffer_time
#undef snd_pcm_hw_params_get_buffer_time_min
#undef snd_pcm_hw_params_get_buffer_time_max
#undef snd_pcm_hw_params_test_buffer_time
#undef snd_pcm_hw_params_set_buffer_time
#undef snd_pcm_hw_params_set_buffer_time_min
#undef snd_pcm_hw_params_set_buffer_time_max
#undef snd_pcm_hw_params_set_buffer_time_minmax
#undef snd_pcm_hw_params_set_buffer_time_near
#undef snd_pcm_hw_params_set_buffer_time_first
#undef snd_pcm_hw_params_set_buffer_time_last
#undef snd_pcm_hw_params_get_buffer_size
#undef snd_pcm_hw_params_get_buffer_size_min
#undef snd_pcm_hw_params_get_buffer_size_max
#undef snd_pcm_hw_params_test_buffer_size
#undef snd_pcm_hw_params_set_buffer_size
#undef snd_pcm_hw_params_set_buffer_size_min
#undef snd_pcm_hw_params_set_buffer_size_max
#undef snd_pcm_hw_params_set_buffer_size_minmax
#undef snd_pcm_hw_params_set_buffer_size_near
#undef snd_pcm_hw_params_set_buffer_size_first
#undef snd_pcm_hw_params_set_buffer_size_last
#undef snd_pcm_hw_params_get_min_align
#undef snd_pcm_sw_params_sizeof
#undef snd_pcm_sw_params_malloc
#undef snd_pcm_sw_params_free
#undef snd_pcm_sw_params_copy
#undef snd_pcm_sw_params_get_boundary
#undef snd_pcm_sw_params_set_tstamp_mode
#undef snd_pcm_sw_params_get_tstamp_mode
#undef snd_pcm_sw_params_set_avail_min
#undef snd_pcm_sw_params_get_avail_min
#undef snd_pcm_sw_params_set_period_event
#undef snd_pcm_sw_params_get_period_event
#undef snd_pcm_sw_params_set_start_threshold
#undef snd_pcm_sw_params_get_start_threshold
#undef snd_pcm_sw_params_set_stop_threshold
#undef snd_pcm_sw_params_get_stop_threshold
#undef snd_pcm_sw_params_set_silence_threshold
#undef snd_pcm_sw_params_get_silence_threshold
#undef snd_pcm_sw_params_set_silence_size
#undef snd_pcm_sw_params_get_silence_size
#undef snd_pcm_access_mask_sizeof
#undef snd_pcm_access_mask_malloc
#undef snd_pcm_access_mask_free
#undef snd_pcm_access_mask_copy
#undef snd_pcm_access_mask_none
#undef snd_pcm_access_mask_any
#undef snd_pcm_access_mask_test
#undef snd_pcm_access_mask_empty
#undef snd_pcm_access_mask_set
#undef snd_pcm_access_mask_reset
#undef snd_pcm_format_mask_sizeof
#undef snd_pcm_format_mask_malloc
#undef snd_pcm_format_mask_free
#undef snd_pcm_format_mask_copy
#undef snd_pcm_format_mask_none
#undef snd_pcm_format_mask_any
#undef snd_pcm_format_mask_test
#undef snd_pcm_format_mask_empty
#undef snd_pcm_format_mask_set
#undef snd_pcm_format_mask_reset
#undef snd_pcm_subformat_mask_sizeof
#undef snd_pcm_subformat_mask_malloc
#undef snd_pcm_subformat_mask_free
#undef snd_pcm_subformat_mask_copy
#undef snd_pcm_subformat_mask_none
#undef snd_pcm_subformat_mask_any
#undef snd_pcm_subformat_mask_test
#undef snd_pcm_subformat_mask_empty
#undef snd_pcm_subformat_mask_set
#undef snd_pcm_subformat_mask_reset
#undef snd_pcm_status_sizeof
#undef snd_pcm_status_malloc
#undef snd_pcm_status_free
#undef snd_pcm_status_copy
#undef snd_pcm_status_get_state
#undef snd_pcm_status_get_trigger_tstamp
#undef snd_pcm_status_get_trigger_htstamp
#undef snd_pcm_status_get_tstamp
#undef snd_pcm_status_get_htstamp
#undef snd_pcm_status_get_audio_htstamp
#undef snd_pcm_status_get_driver_htstamp
#undef snd_pcm_status_get_delay
#undef snd_pcm_status_get_avail
#undef snd_pcm_status_get_avail_max
#undef snd_pcm_status_get_overrange
#undef snd_pcm_type_name
#undef snd_pcm_stream_name
#undef snd_pcm_access_name
#undef snd_pcm_format_name
#undef snd_pcm_format_description
#undef snd_pcm_subformat_name
#undef snd_pcm_subformat_description
#undef snd_pcm_format_value
#undef snd_pcm_tstamp_mode_name
#undef snd_pcm_state_name
#undef snd_pcm_dump
#undef snd_pcm_dump_hw_setup
#undef snd_pcm_dump_sw_setup
#undef snd_pcm_dump_setup
#undef snd_pcm_hw_params_dump
#undef snd_pcm_sw_params_dump
#undef snd_pcm_status_dump
#undef snd_pcm_mmap_begin
#undef snd_pcm_mmap_commit
#undef snd_pcm_mmap_writei
#undef snd_pcm_mmap_readi
#undef snd_pcm_mmap_writen
#undef snd_pcm_mmap_readn
#undef snd_pcm_format_signed
#undef snd_pcm_format_unsigned
#undef snd_pcm_format_linear
#undef snd_pcm_format_float
#undef snd_pcm_format_little_endian
#undef snd_pcm_format_big_endian
#undef snd_pcm_format_cpu_endian
#undef snd_pcm_format_width
#undef snd_pcm_format_physical_width
#undef snd_pcm_build_linear_format
#undef snd_pcm_format_size
#undef snd_pcm_format_silence
#undef snd_pcm_format_silence_16
#undef snd_pcm_format_silence_32
#undef snd_pcm_format_silence_64
#undef snd_pcm_format_set_silence
#undef snd_pcm_bytes_to_frames
#undef snd_pcm_frames_to_bytes
#undef snd_pcm_bytes_to_samples
#undef snd_pcm_samples_to_bytes
#undef snd_pcm_area_silence
#undef snd_pcm_areas_silence
#undef snd_pcm_area_copy
#undef snd_pcm_areas_copy
#undef snd_pcm_hook_get_pcm
#undef snd_pcm_hook_get_private
#undef snd_pcm_hook_set_private
#undef snd_pcm_hook_add
#undef snd_pcm_hook_remove
#undef snd_pcm_meter_get_bufsize
#undef snd_pcm_meter_get_channels
#undef snd_pcm_meter_get_rate
#undef snd_pcm_meter_get_now
#undef snd_pcm_meter_get_boundary
#undef snd_pcm_meter_add_scope
#undef snd_pcm_meter_search_scope
#undef snd_pcm_scope_malloc
#undef snd_pcm_scope_set_ops
#undef snd_pcm_scope_set_name
#undef snd_pcm_scope_get_name
#undef snd_pcm_scope_get_callback_private
#undef snd_pcm_scope_set_callback_private
#undef snd_pcm_scope_s16_open
#undef snd_pcm_scope_s16_get_channel_buffer
#undef snd_spcm_init
#undef snd_spcm_init_duplex
#undef snd_spcm_init_get_params
#undef snd_pcm_start_mode_name
#undef snd_pcm_xrun_mode_name
#undef snd_pcm_sw_params_set_start_mode
#undef snd_pcm_sw_params_get_start_mode
#undef snd_pcm_sw_params_set_xrun_mode
#undef snd_pcm_sw_params_get_xrun_mode
#undef snd_pcm_sw_params_set_xfer_align
#undef snd_pcm_sw_params_get_xfer_align
#undef snd_pcm_sw_params_set_sleep_min
#undef snd_pcm_sw_params_get_sleep_min
#undef snd_pcm_hw_params_get_tick_time
#undef snd_pcm_hw_params_get_tick_time_min
#undef snd_pcm_hw_params_get_tick_time_max
#undef snd_pcm_hw_params_test_tick_time
#undef snd_pcm_hw_params_set_tick_time
#undef snd_pcm_hw_params_set_tick_time_min
#undef snd_pcm_hw_params_set_tick_time_max
#undef snd_pcm_hw_params_set_tick_time_minmax
#undef snd_pcm_hw_params_set_tick_time_near
#undef snd_pcm_hw_params_set_tick_time_first
#undef snd_pcm_hw_params_set_tick_time_last
#undef snd_rawmidi_open
#undef snd_rawmidi_open_lconf
#undef snd_rawmidi_close
#undef snd_rawmidi_poll_descriptors_count
#undef snd_rawmidi_poll_descriptors
#undef snd_rawmidi_poll_descriptors_revents
#undef snd_rawmidi_nonblock
#undef snd_rawmidi_info_sizeof
#undef snd_rawmidi_info_malloc
#undef snd_rawmidi_info_free
#undef snd_rawmidi_info_copy
#undef snd_rawmidi_info_get_device
#undef snd_rawmidi_info_get_subdevice
#undef snd_rawmidi_info_get_stream
#undef snd_rawmidi_info_get_card
#undef snd_rawmidi_info_get_flags
#undef snd_rawmidi_info_get_id
#undef snd_rawmidi_info_get_name
#undef snd_rawmidi_info_get_subdevice_name
#undef snd_rawmidi_info_get_subdevices_count
#undef snd_rawmidi_info_get_subdevices_avail
#undef snd_rawmidi_info_set_device
#undef snd_rawmidi_info_set_subdevice
#undef snd_rawmidi_info_set_stream
#undef snd_rawmidi_info
#undef snd_rawmidi_params_sizeof
#undef snd_rawmidi_params_malloc
#undef snd_rawmidi_params_free
#undef snd_rawmidi_params_copy
#undef snd_rawmidi_params_set_buffer_size
#undef snd_rawmidi_params_get_buffer_size
#undef snd_rawmidi_params_set_avail_min
#undef snd_rawmidi_params_get_avail_min
#undef snd_rawmidi_params_set_no_active_sensing
#undef snd_rawmidi_params_get_no_active_sensing
#undef snd_rawmidi_params
#undef snd_rawmidi_params_current
#undef snd_rawmidi_status_sizeof
#undef snd_rawmidi_status_malloc
#undef snd_rawmidi_status_free
#undef snd_rawmidi_status_copy
#undef snd_rawmidi_status_get_tstamp
#undef snd_rawmidi_status_get_avail
#undef snd_rawmidi_status_get_xruns
#undef snd_rawmidi_status
#undef snd_rawmidi_drain
#undef snd_rawmidi_drop
#undef snd_rawmidi_write
#undef snd_rawmidi_read
#undef snd_rawmidi_name
#undef snd_rawmidi_type
#undef snd_rawmidi_stream
#undef snd_timer_query_open
#undef snd_timer_query_open_lconf
#undef snd_timer_query_close
#undef snd_timer_query_next_device
#undef snd_timer_query_info
#undef snd_timer_query_params
#undef snd_timer_query_status
#undef snd_timer_open
#undef snd_timer_open_lconf
#undef snd_timer_close
#undef snd_async_add_timer_handler
#undef snd_async_handler_get_timer
#undef snd_timer_poll_descriptors_count
#undef snd_timer_poll_descriptors
#undef snd_timer_poll_descriptors_revents
#undef snd_timer_info
#undef snd_timer_params
#undef snd_timer_status
#undef snd_timer_start
#undef snd_timer_stop
#undef snd_timer_continue
#undef snd_timer_read
#undef snd_timer_id_sizeof
#undef snd_timer_id_malloc
#undef snd_timer_id_free
#undef snd_timer_id_copy
#undef snd_timer_id_set_class
#undef snd_timer_id_get_class
#undef snd_timer_id_set_sclass
#undef snd_timer_id_get_sclass
#undef snd_timer_id_set_card
#undef snd_timer_id_get_card
#undef snd_timer_id_set_device
#undef snd_timer_id_get_device
#undef snd_timer_id_set_subdevice
#undef snd_timer_id_get_subdevice
#undef snd_timer_ginfo_sizeof
#undef snd_timer_ginfo_malloc
#undef snd_timer_ginfo_free
#undef snd_timer_ginfo_copy
#undef snd_timer_ginfo_set_tid
#undef snd_timer_ginfo_get_tid
#undef snd_timer_ginfo_get_flags
#undef snd_timer_ginfo_get_card
#undef snd_timer_ginfo_get_id
#undef snd_timer_ginfo_get_name
#undef snd_timer_ginfo_get_resolution
#undef snd_timer_ginfo_get_resolution_min
#undef snd_timer_ginfo_get_resolution_max
#undef snd_timer_ginfo_get_clients
#undef snd_timer_info_sizeof
#undef snd_timer_info_malloc
#undef snd_timer_info_free
#undef snd_timer_info_copy
#undef snd_timer_info_is_slave
#undef snd_timer_info_get_card
#undef snd_timer_info_get_id
#undef snd_timer_info_get_name
#undef snd_timer_info_get_resolution
#undef snd_timer_params_sizeof
#undef snd_timer_params_malloc
#undef snd_timer_params_free
#undef snd_timer_params_copy
#undef snd_timer_params_set_auto_start
#undef snd_timer_params_get_auto_start
#undef snd_timer_params_set_exclusive
#undef snd_timer_params_get_exclusive
#undef snd_timer_params_set_early_event
#undef snd_timer_params_get_early_event
#undef snd_timer_params_set_ticks
#undef snd_timer_params_get_ticks
#undef snd_timer_params_set_queue_size
#undef snd_timer_params_get_queue_size
#undef snd_timer_params_set_filter
#undef snd_timer_params_get_filter
#undef snd_timer_status_sizeof
#undef snd_timer_status_malloc
#undef snd_timer_status_free
#undef snd_timer_status_copy
#undef snd_timer_status_get_timestamp
#undef snd_timer_status_get_resolution
#undef snd_timer_status_get_lost
#undef snd_timer_status_get_overrun
#undef snd_timer_status_get_queue
#undef snd_timer_info_get_ticks
#undef snd_hwdep_open
#undef snd_hwdep_close
#undef snd_hwdep_poll_descriptors
#undef snd_hwdep_poll_descriptors_count
#undef snd_hwdep_poll_descriptors_revents
#undef snd_hwdep_nonblock
#undef snd_hwdep_info
#undef snd_hwdep_dsp_status
#undef snd_hwdep_dsp_load
#undef snd_hwdep_ioctl
#undef snd_hwdep_write
#undef snd_hwdep_read
#undef snd_hwdep_info_sizeof
#undef snd_hwdep_info_malloc
#undef snd_hwdep_info_free
#undef snd_hwdep_info_copy
#undef snd_hwdep_info_get_device
#undef snd_hwdep_info_get_card
#undef snd_hwdep_info_get_id
#undef snd_hwdep_info_get_name
#undef snd_hwdep_info_get_iface
#undef snd_hwdep_info_set_device
#undef snd_hwdep_dsp_status_sizeof
#undef snd_hwdep_dsp_status_malloc
#undef snd_hwdep_dsp_status_free
#undef snd_hwdep_dsp_status_copy
#undef snd_hwdep_dsp_status_get_version
#undef snd_hwdep_dsp_status_get_id
#undef snd_hwdep_dsp_status_get_num_dsps
#undef snd_hwdep_dsp_status_get_dsp_loaded
#undef snd_hwdep_dsp_status_get_chip_ready
#undef snd_hwdep_dsp_image_sizeof
#undef snd_hwdep_dsp_image_malloc
#undef snd_hwdep_dsp_image_free
#undef snd_hwdep_dsp_image_copy
#undef snd_hwdep_dsp_image_get_index
#undef snd_hwdep_dsp_image_get_name
#undef snd_hwdep_dsp_image_get_image
#undef snd_hwdep_dsp_image_get_length
#undef snd_hwdep_dsp_image_set_index
#undef snd_hwdep_dsp_image_set_name
#undef snd_hwdep_dsp_image_set_image
#undef snd_hwdep_dsp_image_set_length
#undef snd_card_load
#undef snd_card_next
#undef snd_card_get_index
#undef snd_card_get_name
#undef snd_card_get_longname
#undef snd_device_name_hint
#undef snd_device_name_free_hint
#undef snd_device_name_get_hint
#undef snd_ctl_open
#undef snd_ctl_open_lconf
#undef snd_ctl_open_fallback
#undef snd_ctl_close
#undef snd_ctl_nonblock
#undef snd_async_add_ctl_handler
#undef snd_async_handler_get_ctl
#undef snd_ctl_poll_descriptors_count
#undef snd_ctl_poll_descriptors
#undef snd_ctl_poll_descriptors_revents
#undef snd_ctl_subscribe_events
#undef snd_ctl_card_info
#undef snd_ctl_elem_list
#undef snd_ctl_elem_info
#undef snd_ctl_elem_read
#undef snd_ctl_elem_write
#undef snd_ctl_elem_lock
#undef snd_ctl_elem_unlock
#undef snd_ctl_elem_tlv_read
#undef snd_ctl_elem_tlv_write
#undef snd_ctl_elem_tlv_command
#undef snd_ctl_hwdep_next_device
#undef snd_ctl_hwdep_info
#undef snd_ctl_pcm_next_device
#undef snd_ctl_pcm_info
#undef snd_ctl_pcm_prefer_subdevice
#undef snd_ctl_rawmidi_next_device
#undef snd_ctl_rawmidi_info
#undef snd_ctl_rawmidi_prefer_subdevice
#undef snd_ctl_set_power_state
#undef snd_ctl_get_power_state
#undef snd_ctl_read
#undef snd_ctl_wait
#undef snd_ctl_name
#undef snd_ctl_type
#undef snd_ctl_elem_type_name
#undef snd_ctl_elem_iface_name
#undef snd_ctl_event_type_name
#undef snd_ctl_event_elem_get_mask
#undef snd_ctl_event_elem_get_numid
#undef snd_ctl_event_elem_get_id
#undef snd_ctl_event_elem_get_interface
#undef snd_ctl_event_elem_get_device
#undef snd_ctl_event_elem_get_subdevice
#undef snd_ctl_event_elem_get_name
#undef snd_ctl_event_elem_get_index
#undef snd_ctl_elem_list_alloc_space
#undef snd_ctl_elem_list_free_space
#undef snd_ctl_ascii_elem_id_get
#undef snd_ctl_ascii_elem_id_parse
#undef snd_ctl_ascii_value_parse
#undef snd_ctl_elem_id_sizeof
#undef snd_ctl_elem_id_malloc
#undef snd_ctl_elem_id_free
#undef snd_ctl_elem_id_clear
#undef snd_ctl_elem_id_copy
#undef snd_ctl_elem_id_get_numid
#undef snd_ctl_elem_id_get_interface
#undef snd_ctl_elem_id_get_device
#undef snd_ctl_elem_id_get_subdevice
#undef snd_ctl_elem_id_get_name
#undef snd_ctl_elem_id_get_index
#undef snd_ctl_elem_id_set_numid
#undef snd_ctl_elem_id_set_interface
#undef snd_ctl_elem_id_set_device
#undef snd_ctl_elem_id_set_subdevice
#undef snd_ctl_elem_id_set_name
#undef snd_ctl_elem_id_set_index
#undef snd_ctl_card_info_sizeof
#undef snd_ctl_card_info_malloc
#undef snd_ctl_card_info_free
#undef snd_ctl_card_info_clear
#undef snd_ctl_card_info_copy
#undef snd_ctl_card_info_get_card
#undef snd_ctl_card_info_get_id
#undef snd_ctl_card_info_get_driver
#undef snd_ctl_card_info_get_name
#undef snd_ctl_card_info_get_longname
#undef snd_ctl_card_info_get_mixername
#undef snd_ctl_card_info_get_components
#undef snd_ctl_event_sizeof
#undef snd_ctl_event_malloc
#undef snd_ctl_event_free
#undef snd_ctl_event_clear
#undef snd_ctl_event_copy
#undef snd_ctl_event_get_type
#undef snd_ctl_elem_list_sizeof
#undef snd_ctl_elem_list_malloc
#undef snd_ctl_elem_list_free
#undef snd_ctl_elem_list_clear
#undef snd_ctl_elem_list_copy
#undef snd_ctl_elem_list_set_offset
#undef snd_ctl_elem_list_get_used
#undef snd_ctl_elem_list_get_count
#undef snd_ctl_elem_list_get_id
#undef snd_ctl_elem_list_get_numid
#undef snd_ctl_elem_list_get_interface
#undef snd_ctl_elem_list_get_device
#undef snd_ctl_elem_list_get_subdevice
#undef snd_ctl_elem_list_get_name
#undef snd_ctl_elem_list_get_index
#undef snd_ctl_elem_info_sizeof
#undef snd_ctl_elem_info_malloc
#undef snd_ctl_elem_info_free
#undef snd_ctl_elem_info_clear
#undef snd_ctl_elem_info_copy
#undef snd_ctl_elem_info_get_type
#undef snd_ctl_elem_info_is_readable
#undef snd_ctl_elem_info_is_writable
#undef snd_ctl_elem_info_is_volatile
#undef snd_ctl_elem_info_is_inactive
#undef snd_ctl_elem_info_is_locked
#undef snd_ctl_elem_info_is_tlv_readable
#undef snd_ctl_elem_info_is_tlv_writable
#undef snd_ctl_elem_info_is_tlv_commandable
#undef snd_ctl_elem_info_is_owner
#undef snd_ctl_elem_info_is_user
#undef snd_ctl_elem_info_get_owner
#undef snd_ctl_elem_info_get_count
#undef snd_ctl_elem_info_get_min
#undef snd_ctl_elem_info_get_max
#undef snd_ctl_elem_info_get_step
#undef snd_ctl_elem_info_get_min64
#undef snd_ctl_elem_info_get_max64
#undef snd_ctl_elem_info_get_step64
#undef snd_ctl_elem_info_get_items
#undef snd_ctl_elem_info_set_item
#undef snd_ctl_elem_info_get_item_name
#undef snd_ctl_elem_info_get_dimensions
#undef snd_ctl_elem_info_get_dimension
#undef snd_ctl_elem_info_set_dimension
#undef snd_ctl_elem_info_get_id
#undef snd_ctl_elem_info_get_numid
#undef snd_ctl_elem_info_get_interface
#undef snd_ctl_elem_info_get_device
#undef snd_ctl_elem_info_get_subdevice
#undef snd_ctl_elem_info_get_name
#undef snd_ctl_elem_info_get_index
#undef snd_ctl_elem_info_set_id
#undef snd_ctl_elem_info_set_numid
#undef snd_ctl_elem_info_set_interface
#undef snd_ctl_elem_info_set_device
#undef snd_ctl_elem_info_set_subdevice
#undef snd_ctl_elem_info_set_name
#undef snd_ctl_elem_info_set_index
#undef snd_ctl_add_integer_elem_set
#undef snd_ctl_add_integer64_elem_set
#undef snd_ctl_add_boolean_elem_set
#undef snd_ctl_add_enumerated_elem_set
#undef snd_ctl_add_bytes_elem_set
#undef snd_ctl_elem_add_integer
#undef snd_ctl_elem_add_integer64
#undef snd_ctl_elem_add_boolean
#undef snd_ctl_elem_add_enumerated
#undef snd_ctl_elem_add_iec958
#undef snd_ctl_elem_remove
#undef snd_ctl_elem_value_sizeof
#undef snd_ctl_elem_value_malloc
#undef snd_ctl_elem_value_free
#undef snd_ctl_elem_value_clear
#undef snd_ctl_elem_value_copy
#undef snd_ctl_elem_value_compare
#undef snd_ctl_elem_value_get_id
#undef snd_ctl_elem_value_get_numid
#undef snd_ctl_elem_value_get_interface
#undef snd_ctl_elem_value_get_device
#undef snd_ctl_elem_value_get_subdevice
#undef snd_ctl_elem_value_get_name
#undef snd_ctl_elem_value_get_index
#undef snd_ctl_elem_value_set_id
#undef snd_ctl_elem_value_set_numid
#undef snd_ctl_elem_value_set_interface
#undef snd_ctl_elem_value_set_device
#undef snd_ctl_elem_value_set_subdevice
#undef snd_ctl_elem_value_set_name
#undef snd_ctl_elem_value_set_index
#undef snd_ctl_elem_value_get_boolean
#undef snd_ctl_elem_value_get_integer
#undef snd_ctl_elem_value_get_integer64
#undef snd_ctl_elem_value_get_enumerated
#undef snd_ctl_elem_value_get_byte
#undef snd_ctl_elem_value_set_boolean
#undef snd_ctl_elem_value_set_integer
#undef snd_ctl_elem_value_set_integer64
#undef snd_ctl_elem_value_set_enumerated
#undef snd_ctl_elem_value_set_byte
#undef snd_ctl_elem_set_bytes
#undef snd_ctl_elem_value_get_bytes
#undef snd_ctl_elem_value_get_iec958
#undef snd_ctl_elem_value_set_iec958
#undef snd_tlv_parse_dB_info
#undef snd_tlv_get_dB_range
#undef snd_tlv_convert_to_dB
#undef snd_tlv_convert_from_dB
#undef snd_ctl_get_dB_range
#undef snd_ctl_convert_to_dB
#undef snd_ctl_convert_from_dB
#undef snd_hctl_compare_fast
#undef snd_hctl_open
#undef snd_hctl_open_ctl
#undef snd_hctl_close
#undef snd_hctl_nonblock
#undef snd_hctl_poll_descriptors_count
#undef snd_hctl_poll_descriptors
#undef snd_hctl_poll_descriptors_revents
#undef snd_hctl_get_count
#undef snd_hctl_set_compare
#undef snd_hctl_first_elem
#undef snd_hctl_last_elem
#undef snd_hctl_find_elem
#undef snd_hctl_set_callback
#undef snd_hctl_set_callback_private
#undef snd_hctl_get_callback_private
#undef snd_hctl_load
#undef snd_hctl_free
#undef snd_hctl_handle_events
#undef snd_hctl_name
#undef snd_hctl_wait
#undef snd_hctl_ctl
#undef snd_hctl_elem_next
#undef snd_hctl_elem_prev
#undef snd_hctl_elem_info
#undef snd_hctl_elem_read
#undef snd_hctl_elem_write
#undef snd_hctl_elem_tlv_read
#undef snd_hctl_elem_tlv_write
#undef snd_hctl_elem_tlv_command
#undef snd_hctl_elem_get_hctl
#undef snd_hctl_elem_get_id
#undef snd_hctl_elem_get_numid
#undef snd_hctl_elem_get_interface
#undef snd_hctl_elem_get_device
#undef snd_hctl_elem_get_subdevice
#undef snd_hctl_elem_get_name
#undef snd_hctl_elem_get_index
#undef snd_hctl_elem_set_callback
#undef snd_hctl_elem_get_callback_private
#undef snd_hctl_elem_set_callback_private
#undef snd_sctl_build
#undef snd_sctl_free
#undef snd_sctl_install
#undef snd_sctl_remove
#undef snd_mixer_open
#undef snd_mixer_close
#undef snd_mixer_first_elem
#undef snd_mixer_last_elem
#undef snd_mixer_handle_events
#undef snd_mixer_attach
#undef snd_mixer_attach_hctl
#undef snd_mixer_detach
#undef snd_mixer_detach_hctl
#undef snd_mixer_get_hctl
#undef snd_mixer_poll_descriptors_count
#undef snd_mixer_poll_descriptors
#undef snd_mixer_poll_descriptors_revents
#undef snd_mixer_load
#undef snd_mixer_free
#undef snd_mixer_wait
#undef snd_mixer_set_compare
#undef snd_mixer_set_callback
#undef snd_mixer_get_callback_private
#undef snd_mixer_set_callback_private
#undef snd_mixer_get_count
#undef snd_mixer_class_unregister
#undef snd_mixer_elem_next
#undef snd_mixer_elem_prev
#undef snd_mixer_elem_set_callback
#undef snd_mixer_elem_get_callback_private
#undef snd_mixer_elem_set_callback_private
#undef snd_mixer_elem_get_type
#undef snd_mixer_class_register
#undef snd_mixer_elem_new
#undef snd_mixer_elem_add
#undef snd_mixer_elem_remove
#undef snd_mixer_elem_free
#undef snd_mixer_elem_info
#undef snd_mixer_elem_value
#undef snd_mixer_elem_attach
#undef snd_mixer_elem_detach
#undef snd_mixer_elem_empty
#undef snd_mixer_elem_get_private
#undef snd_mixer_class_sizeof
#undef snd_mixer_class_malloc
#undef snd_mixer_class_free
#undef snd_mixer_class_copy
#undef snd_mixer_class_get_mixer
#undef snd_mixer_class_get_event
#undef snd_mixer_class_get_private
#undef snd_mixer_class_get_compare
#undef snd_mixer_class_set_event
#undef snd_mixer_class_set_private
#undef snd_mixer_class_set_private_free
#undef snd_mixer_class_set_compare
#undef snd_mixer_selem_channel_name
#undef snd_mixer_selem_register
#undef snd_mixer_selem_get_id
#undef snd_mixer_selem_get_name
#undef snd_mixer_selem_get_index
#undef snd_mixer_find_selem
#undef snd_mixer_selem_is_active
#undef snd_mixer_selem_is_playback_mono
#undef snd_mixer_selem_has_playback_channel
#undef snd_mixer_selem_is_capture_mono
#undef snd_mixer_selem_has_capture_channel
#undef snd_mixer_selem_get_capture_group
#undef snd_mixer_selem_has_common_volume
#undef snd_mixer_selem_has_playback_volume
#undef snd_mixer_selem_has_playback_volume_joined
#undef snd_mixer_selem_has_capture_volume
#undef snd_mixer_selem_has_capture_volume_joined
#undef snd_mixer_selem_has_common_switch
#undef snd_mixer_selem_has_playback_switch
#undef snd_mixer_selem_has_playback_switch_joined
#undef snd_mixer_selem_has_capture_switch
#undef snd_mixer_selem_has_capture_switch_joined
#undef snd_mixer_selem_has_capture_switch_exclusive
#undef snd_mixer_selem_ask_playback_vol_dB
#undef snd_mixer_selem_ask_capture_vol_dB
#undef snd_mixer_selem_ask_playback_dB_vol
#undef snd_mixer_selem_ask_capture_dB_vol
#undef snd_mixer_selem_get_playback_volume
#undef snd_mixer_selem_get_capture_volume
#undef snd_mixer_selem_get_playback_dB
#undef snd_mixer_selem_get_capture_dB
#undef snd_mixer_selem_get_playback_switch
#undef snd_mixer_selem_get_capture_switch
#undef snd_mixer_selem_set_playback_volume
#undef snd_mixer_selem_set_capture_volume
#undef snd_mixer_selem_set_playback_dB
#undef snd_mixer_selem_set_capture_dB
#undef snd_mixer_selem_set_playback_volume_all
#undef snd_mixer_selem_set_capture_volume_all
#undef snd_mixer_selem_set_playback_dB_all
#undef snd_mixer_selem_set_capture_dB_all
#undef snd_mixer_selem_set_playback_switch
#undef snd_mixer_selem_set_capture_switch
#undef snd_mixer_selem_set_playback_switch_all
#undef snd_mixer_selem_set_capture_switch_all
#undef snd_mixer_selem_get_playback_volume_range
#undef snd_mixer_selem_get_playback_dB_range
#undef snd_mixer_selem_set_playback_volume_range
#undef snd_mixer_selem_get_capture_volume_range
#undef snd_mixer_selem_get_capture_dB_range
#undef snd_mixer_selem_set_capture_volume_range
#undef snd_mixer_selem_is_enumerated
#undef snd_mixer_selem_is_enum_playback
#undef snd_mixer_selem_is_enum_capture
#undef snd_mixer_selem_get_enum_items
#undef snd_mixer_selem_get_enum_item_name
#undef snd_mixer_selem_get_enum_item
#undef snd_mixer_selem_set_enum_item
#undef snd_mixer_selem_id_sizeof
#undef snd_mixer_selem_id_malloc
#undef snd_mixer_selem_id_free
#undef snd_mixer_selem_id_copy
#undef snd_mixer_selem_id_get_name
#undef snd_mixer_selem_id_get_index
#undef snd_mixer_selem_id_set_name
#undef snd_mixer_selem_id_set_index
#undef snd_seq_open
#undef snd_seq_open_lconf
#undef snd_seq_name
#undef snd_seq_type
#undef snd_seq_close
#undef snd_seq_poll_descriptors_count
#undef snd_seq_poll_descriptors
#undef snd_seq_poll_descriptors_revents
#undef snd_seq_nonblock
#undef snd_seq_client_id
#undef snd_seq_get_output_buffer_size
#undef snd_seq_get_input_buffer_size
#undef snd_seq_set_output_buffer_size
#undef snd_seq_set_input_buffer_size
#undef snd_seq_system_info_sizeof
#undef snd_seq_system_info_malloc
#undef snd_seq_system_info_free
#undef snd_seq_system_info_copy
#undef snd_seq_system_info_get_queues
#undef snd_seq_system_info_get_clients
#undef snd_seq_system_info_get_ports
#undef snd_seq_system_info_get_channels
#undef snd_seq_system_info_get_cur_clients
#undef snd_seq_system_info_get_cur_queues
#undef snd_seq_system_info
#undef snd_seq_client_info_sizeof
#undef snd_seq_client_info_malloc
#undef snd_seq_client_info_free
#undef snd_seq_client_info_copy
#undef snd_seq_client_info_get_client
#undef snd_seq_client_info_get_type
#undef snd_seq_client_info_get_name
#undef snd_seq_client_info_get_broadcast_filter
#undef snd_seq_client_info_get_error_bounce
#undef snd_seq_client_info_get_card
#undef snd_seq_client_info_get_pid
#undef snd_seq_client_info_get_event_filter
#undef snd_seq_client_info_get_num_ports
#undef snd_seq_client_info_get_event_lost
#undef snd_seq_client_info_set_client
#undef snd_seq_client_info_set_name
#undef snd_seq_client_info_set_broadcast_filter
#undef snd_seq_client_info_set_error_bounce
#undef snd_seq_client_info_set_event_filter
#undef snd_seq_client_info_event_filter_clear
#undef snd_seq_client_info_event_filter_add
#undef snd_seq_client_info_event_filter_del
#undef snd_seq_client_info_event_filter_check
#undef snd_seq_get_client_info
#undef snd_seq_get_any_client_info
#undef snd_seq_set_client_info
#undef snd_seq_query_next_client
#undef snd_seq_client_pool_sizeof
#undef snd_seq_client_pool_malloc
#undef snd_seq_client_pool_free
#undef snd_seq_client_pool_copy
#undef snd_seq_client_pool_get_client
#undef snd_seq_client_pool_get_output_pool
#undef snd_seq_client_pool_get_input_pool
#undef snd_seq_client_pool_get_output_room
#undef snd_seq_client_pool_get_output_free
#undef snd_seq_client_pool_get_input_free
#undef snd_seq_client_pool_set_output_pool
#undef snd_seq_client_pool_set_input_pool
#undef snd_seq_client_pool_set_output_room
#undef snd_seq_get_client_pool
#undef snd_seq_set_client_pool
#undef snd_seq_port_info_sizeof
#undef snd_seq_port_info_malloc
#undef snd_seq_port_info_free
#undef snd_seq_port_info_copy
#undef snd_seq_port_info_get_client
#undef snd_seq_port_info_get_port
#undef snd_seq_port_info_get_addr
#undef snd_seq_port_info_get_name
#undef snd_seq_port_info_get_capability
#undef snd_seq_port_info_get_type
#undef snd_seq_port_info_get_midi_channels
#undef snd_seq_port_info_get_midi_voices
#undef snd_seq_port_info_get_synth_voices
#undef snd_seq_port_info_get_read_use
#undef snd_seq_port_info_get_write_use
#undef snd_seq_port_info_get_port_specified
#undef snd_seq_port_info_get_timestamping
#undef snd_seq_port_info_get_timestamp_real
#undef snd_seq_port_info_get_timestamp_queue
#undef snd_seq_port_info_set_client
#undef snd_seq_port_info_set_port
#undef snd_seq_port_info_set_addr
#undef snd_seq_port_info_set_name
#undef snd_seq_port_info_set_capability
#undef snd_seq_port_info_set_type
#undef snd_seq_port_info_set_midi_channels
#undef snd_seq_port_info_set_midi_voices
#undef snd_seq_port_info_set_synth_voices
#undef snd_seq_port_info_set_port_specified
#undef snd_seq_port_info_set_timestamping
#undef snd_seq_port_info_set_timestamp_real
#undef snd_seq_port_info_set_timestamp_queue
#undef snd_seq_create_port
#undef snd_seq_delete_port
#undef snd_seq_get_port_info
#undef snd_seq_get_any_port_info
#undef snd_seq_set_port_info
#undef snd_seq_query_next_port
#undef snd_seq_port_subscribe_sizeof
#undef snd_seq_port_subscribe_malloc
#undef snd_seq_port_subscribe_free
#undef snd_seq_port_subscribe_copy
#undef snd_seq_port_subscribe_get_sender
#undef snd_seq_port_subscribe_get_dest
#undef snd_seq_port_subscribe_get_queue
#undef snd_seq_port_subscribe_get_exclusive
#undef snd_seq_port_subscribe_get_time_update
#undef snd_seq_port_subscribe_get_time_real
#undef snd_seq_port_subscribe_set_sender
#undef snd_seq_port_subscribe_set_dest
#undef snd_seq_port_subscribe_set_queue
#undef snd_seq_port_subscribe_set_exclusive
#undef snd_seq_port_subscribe_set_time_update
#undef snd_seq_port_subscribe_set_time_real
#undef snd_seq_get_port_subscription
#undef snd_seq_subscribe_port
#undef snd_seq_unsubscribe_port
#undef snd_seq_query_subscribe_sizeof
#undef snd_seq_query_subscribe_malloc
#undef snd_seq_query_subscribe_free
#undef snd_seq_query_subscribe_copy
#undef snd_seq_query_subscribe_get_client
#undef snd_seq_query_subscribe_get_port
#undef snd_seq_query_subscribe_get_root
#undef snd_seq_query_subscribe_get_type
#undef snd_seq_query_subscribe_get_index
#undef snd_seq_query_subscribe_get_num_subs
#undef snd_seq_query_subscribe_get_addr
#undef snd_seq_query_subscribe_get_queue
#undef snd_seq_query_subscribe_get_exclusive
#undef snd_seq_query_subscribe_get_time_update
#undef snd_seq_query_subscribe_get_time_real
#undef snd_seq_query_subscribe_set_client
#undef snd_seq_query_subscribe_set_port
#undef snd_seq_query_subscribe_set_root
#undef snd_seq_query_subscribe_set_type
#undef snd_seq_query_subscribe_set_index
#undef snd_seq_query_port_subscribers
#undef snd_seq_queue_info_sizeof
#undef snd_seq_queue_info_malloc
#undef snd_seq_queue_info_free
#undef snd_seq_queue_info_copy
#undef snd_seq_queue_info_get_queue
#undef snd_seq_queue_info_get_name
#undef snd_seq_queue_info_get_owner
#undef snd_seq_queue_info_get_locked
#undef snd_seq_queue_info_get_flags
#undef snd_seq_queue_info_set_name
#undef snd_seq_queue_info_set_owner
#undef snd_seq_queue_info_set_locked
#undef snd_seq_queue_info_set_flags
#undef snd_seq_create_queue
#undef snd_seq_alloc_named_queue
#undef snd_seq_alloc_queue
#undef snd_seq_free_queue
#undef snd_seq_get_queue_info
#undef snd_seq_set_queue_info
#undef snd_seq_query_named_queue
#undef snd_seq_get_queue_usage
#undef snd_seq_set_queue_usage
#undef snd_seq_queue_status_sizeof
#undef snd_seq_queue_status_malloc
#undef snd_seq_queue_status_free
#undef snd_seq_queue_status_copy
#undef snd_seq_queue_status_get_queue
#undef snd_seq_queue_status_get_events
#undef snd_seq_queue_status_get_tick_time
#undef snd_seq_queue_status_get_real_time
#undef snd_seq_queue_status_get_status
#undef snd_seq_get_queue_status
#undef snd_seq_queue_tempo_sizeof
#undef snd_seq_queue_tempo_malloc
#undef snd_seq_queue_tempo_free
#undef snd_seq_queue_tempo_copy
#undef snd_seq_queue_tempo_get_queue
#undef snd_seq_queue_tempo_get_tempo
#undef snd_seq_queue_tempo_get_ppq
#undef snd_seq_queue_tempo_get_skew
#undef snd_seq_queue_tempo_get_skew_base
#undef snd_seq_queue_tempo_set_tempo
#undef snd_seq_queue_tempo_set_ppq
#undef snd_seq_queue_tempo_set_skew
#undef snd_seq_queue_tempo_set_skew_base
#undef snd_seq_get_queue_tempo
#undef snd_seq_set_queue_tempo
#undef snd_seq_queue_timer_sizeof
#undef snd_seq_queue_timer_malloc
#undef snd_seq_queue_timer_free
#undef snd_seq_queue_timer_copy
#undef snd_seq_queue_timer_get_queue
#undef snd_seq_queue_timer_get_type
#undef snd_seq_queue_timer_get_id
#undef snd_seq_queue_timer_get_resolution
#undef snd_seq_queue_timer_set_type
#undef snd_seq_queue_timer_set_id
#undef snd_seq_queue_timer_set_resolution
#undef snd_seq_get_queue_timer
#undef snd_seq_set_queue_timer
#undef snd_seq_free_event
#undef snd_seq_event_length
#undef snd_seq_event_output
#undef snd_seq_event_output_buffer
#undef snd_seq_event_output_direct
#undef snd_seq_event_input
#undef snd_seq_event_input_pending
#undef snd_seq_drain_output
#undef snd_seq_event_output_pending
#undef snd_seq_extract_output
#undef snd_seq_drop_output
#undef snd_seq_drop_output_buffer
#undef snd_seq_drop_input
#undef snd_seq_drop_input_buffer
#undef snd_seq_remove_events_sizeof
#undef snd_seq_remove_events_malloc
#undef snd_seq_remove_events_free
#undef snd_seq_remove_events_copy
#undef snd_seq_remove_events_get_condition
#undef snd_seq_remove_events_get_queue
#undef snd_seq_remove_events_get_time
#undef snd_seq_remove_events_get_dest
#undef snd_seq_remove_events_get_channel
#undef snd_seq_remove_events_get_event_type
#undef snd_seq_remove_events_get_tag
#undef snd_seq_remove_events_set_condition
#undef snd_seq_remove_events_set_queue
#undef snd_seq_remove_events_set_time
#undef snd_seq_remove_events_set_dest
#undef snd_seq_remove_events_set_channel
#undef snd_seq_remove_events_set_event_type
#undef snd_seq_remove_events_set_tag
#undef snd_seq_remove_events
#undef snd_seq_set_bit
#undef snd_seq_unset_bit
#undef snd_seq_change_bit
#undef snd_seq_get_bit
#undef snd_seq_control_queue
#undef snd_seq_create_simple_port
#undef snd_seq_delete_simple_port
#undef snd_seq_connect_from
#undef snd_seq_connect_to
#undef snd_seq_disconnect_from
#undef snd_seq_disconnect_to
#undef snd_seq_set_client_name
#undef snd_seq_set_client_event_filter
#undef snd_seq_set_client_pool_output
#undef snd_seq_set_client_pool_output_room
#undef snd_seq_set_client_pool_input
#undef snd_seq_sync_output_queue
#undef snd_seq_parse_address
#undef snd_seq_reset_pool_output
#undef snd_seq_reset_pool_input
#undef snd_midi_event_new
#undef snd_midi_event_resize_buffer
#undef snd_midi_event_free
#undef snd_midi_event_init
#undef snd_midi_event_reset_encode
#undef snd_midi_event_reset_decode
#undef snd_midi_event_no_status
#undef snd_midi_event_encode
#undef snd_midi_event_encode_byte
#undef snd_midi_event_decode
#ifdef __cplusplus
extern "C" {
#endif
#define snd_asoundlib_version snd_asoundlib_version_dylibloader_wrapper_asound
#define snd_dlopen snd_dlopen_dylibloader_wrapper_asound
#define snd_dlsym snd_dlsym_dylibloader_wrapper_asound
#define snd_dlclose snd_dlclose_dylibloader_wrapper_asound
#define snd_async_add_handler snd_async_add_handler_dylibloader_wrapper_asound
#define snd_async_del_handler snd_async_del_handler_dylibloader_wrapper_asound
#define snd_async_handler_get_fd snd_async_handler_get_fd_dylibloader_wrapper_asound
#define snd_async_handler_get_signo snd_async_handler_get_signo_dylibloader_wrapper_asound
#define snd_async_handler_get_callback_private snd_async_handler_get_callback_private_dylibloader_wrapper_asound
#define snd_shm_area_create snd_shm_area_create_dylibloader_wrapper_asound
#define snd_shm_area_share snd_shm_area_share_dylibloader_wrapper_asound
#define snd_shm_area_destroy snd_shm_area_destroy_dylibloader_wrapper_asound
#define snd_user_file snd_user_file_dylibloader_wrapper_asound
#define snd_input_stdio_open snd_input_stdio_open_dylibloader_wrapper_asound
#define snd_input_stdio_attach snd_input_stdio_attach_dylibloader_wrapper_asound
#define snd_input_buffer_open snd_input_buffer_open_dylibloader_wrapper_asound
#define snd_input_close snd_input_close_dylibloader_wrapper_asound
#define snd_input_scanf snd_input_scanf_dylibloader_wrapper_asound
#define snd_input_gets snd_input_gets_dylibloader_wrapper_asound
#define snd_input_getc snd_input_getc_dylibloader_wrapper_asound
#define snd_input_ungetc snd_input_ungetc_dylibloader_wrapper_asound
#define snd_output_stdio_open snd_output_stdio_open_dylibloader_wrapper_asound
#define snd_output_stdio_attach snd_output_stdio_attach_dylibloader_wrapper_asound
#define snd_output_buffer_open snd_output_buffer_open_dylibloader_wrapper_asound
#define snd_output_buffer_string snd_output_buffer_string_dylibloader_wrapper_asound
#define snd_output_close snd_output_close_dylibloader_wrapper_asound
#define snd_output_printf snd_output_printf_dylibloader_wrapper_asound
#define snd_output_vprintf snd_output_vprintf_dylibloader_wrapper_asound
#define snd_output_puts snd_output_puts_dylibloader_wrapper_asound
#define snd_output_putc snd_output_putc_dylibloader_wrapper_asound
#define snd_output_flush snd_output_flush_dylibloader_wrapper_asound
#define snd_strerror snd_strerror_dylibloader_wrapper_asound
#define snd_lib_error_set_handler snd_lib_error_set_handler_dylibloader_wrapper_asound
#define snd_lib_error_set_local snd_lib_error_set_local_dylibloader_wrapper_asound
#define snd_config_top snd_config_top_dylibloader_wrapper_asound
#define snd_config_load snd_config_load_dylibloader_wrapper_asound
#define snd_config_load_override snd_config_load_override_dylibloader_wrapper_asound
#define snd_config_save snd_config_save_dylibloader_wrapper_asound
#define snd_config_update snd_config_update_dylibloader_wrapper_asound
#define snd_config_update_r snd_config_update_r_dylibloader_wrapper_asound
#define snd_config_update_free snd_config_update_free_dylibloader_wrapper_asound
#define snd_config_update_free_global snd_config_update_free_global_dylibloader_wrapper_asound
#define snd_config_update_ref snd_config_update_ref_dylibloader_wrapper_asound
#define snd_config_ref snd_config_ref_dylibloader_wrapper_asound
#define snd_config_unref snd_config_unref_dylibloader_wrapper_asound
#define snd_config_search snd_config_search_dylibloader_wrapper_asound
#define snd_config_searchv snd_config_searchv_dylibloader_wrapper_asound
#define snd_config_search_definition snd_config_search_definition_dylibloader_wrapper_asound
#define snd_config_expand snd_config_expand_dylibloader_wrapper_asound
#define snd_config_evaluate snd_config_evaluate_dylibloader_wrapper_asound
#define snd_config_add snd_config_add_dylibloader_wrapper_asound
#define snd_config_delete snd_config_delete_dylibloader_wrapper_asound
#define snd_config_delete_compound_members snd_config_delete_compound_members_dylibloader_wrapper_asound
#define snd_config_copy snd_config_copy_dylibloader_wrapper_asound
#define snd_config_make snd_config_make_dylibloader_wrapper_asound
#define snd_config_make_integer snd_config_make_integer_dylibloader_wrapper_asound
#define snd_config_make_integer64 snd_config_make_integer64_dylibloader_wrapper_asound
#define snd_config_make_real snd_config_make_real_dylibloader_wrapper_asound
#define snd_config_make_string snd_config_make_string_dylibloader_wrapper_asound
#define snd_config_make_pointer snd_config_make_pointer_dylibloader_wrapper_asound
#define snd_config_make_compound snd_config_make_compound_dylibloader_wrapper_asound
#define snd_config_imake_integer snd_config_imake_integer_dylibloader_wrapper_asound
#define snd_config_imake_integer64 snd_config_imake_integer64_dylibloader_wrapper_asound
#define snd_config_imake_real snd_config_imake_real_dylibloader_wrapper_asound
#define snd_config_imake_string snd_config_imake_string_dylibloader_wrapper_asound
#define snd_config_imake_safe_string snd_config_imake_safe_string_dylibloader_wrapper_asound
#define snd_config_imake_pointer snd_config_imake_pointer_dylibloader_wrapper_asound
#define snd_config_get_type snd_config_get_type_dylibloader_wrapper_asound
#define snd_config_set_id snd_config_set_id_dylibloader_wrapper_asound
#define snd_config_set_integer snd_config_set_integer_dylibloader_wrapper_asound
#define snd_config_set_integer64 snd_config_set_integer64_dylibloader_wrapper_asound
#define snd_config_set_real snd_config_set_real_dylibloader_wrapper_asound
#define snd_config_set_string snd_config_set_string_dylibloader_wrapper_asound
#define snd_config_set_ascii snd_config_set_ascii_dylibloader_wrapper_asound
#define snd_config_set_pointer snd_config_set_pointer_dylibloader_wrapper_asound
#define snd_config_get_id snd_config_get_id_dylibloader_wrapper_asound
#define snd_config_get_integer snd_config_get_integer_dylibloader_wrapper_asound
#define snd_config_get_integer64 snd_config_get_integer64_dylibloader_wrapper_asound
#define snd_config_get_real snd_config_get_real_dylibloader_wrapper_asound
#define snd_config_get_ireal snd_config_get_ireal_dylibloader_wrapper_asound
#define snd_config_get_string snd_config_get_string_dylibloader_wrapper_asound
#define snd_config_get_ascii snd_config_get_ascii_dylibloader_wrapper_asound
#define snd_config_get_pointer snd_config_get_pointer_dylibloader_wrapper_asound
#define snd_config_test_id snd_config_test_id_dylibloader_wrapper_asound
#define snd_config_iterator_first snd_config_iterator_first_dylibloader_wrapper_asound
#define snd_config_iterator_next snd_config_iterator_next_dylibloader_wrapper_asound
#define snd_config_iterator_end snd_config_iterator_end_dylibloader_wrapper_asound
#define snd_config_iterator_entry snd_config_iterator_entry_dylibloader_wrapper_asound
#define snd_config_get_bool_ascii snd_config_get_bool_ascii_dylibloader_wrapper_asound
#define snd_config_get_bool snd_config_get_bool_dylibloader_wrapper_asound
#define snd_config_get_ctl_iface_ascii snd_config_get_ctl_iface_ascii_dylibloader_wrapper_asound
#define snd_config_get_ctl_iface snd_config_get_ctl_iface_dylibloader_wrapper_asound
#define snd_names_list snd_names_list_dylibloader_wrapper_asound
#define snd_names_list_free snd_names_list_free_dylibloader_wrapper_asound
#define snd_pcm_open snd_pcm_open_dylibloader_wrapper_asound
#define snd_pcm_open_lconf snd_pcm_open_lconf_dylibloader_wrapper_asound
#define snd_pcm_open_fallback snd_pcm_open_fallback_dylibloader_wrapper_asound
#define snd_pcm_close snd_pcm_close_dylibloader_wrapper_asound
#define snd_pcm_name snd_pcm_name_dylibloader_wrapper_asound
#define snd_pcm_type snd_pcm_type_dylibloader_wrapper_asound
#define snd_pcm_stream snd_pcm_stream_dylibloader_wrapper_asound
#define snd_pcm_poll_descriptors_count snd_pcm_poll_descriptors_count_dylibloader_wrapper_asound
#define snd_pcm_poll_descriptors snd_pcm_poll_descriptors_dylibloader_wrapper_asound
#define snd_pcm_poll_descriptors_revents snd_pcm_poll_descriptors_revents_dylibloader_wrapper_asound
#define snd_pcm_nonblock snd_pcm_nonblock_dylibloader_wrapper_asound
#define snd_async_add_pcm_handler snd_async_add_pcm_handler_dylibloader_wrapper_asound
#define snd_async_handler_get_pcm snd_async_handler_get_pcm_dylibloader_wrapper_asound
#define snd_pcm_info snd_pcm_info_dylibloader_wrapper_asound
#define snd_pcm_hw_params_current snd_pcm_hw_params_current_dylibloader_wrapper_asound
#define snd_pcm_hw_params snd_pcm_hw_params_dylibloader_wrapper_asound
#define snd_pcm_hw_free snd_pcm_hw_free_dylibloader_wrapper_asound
#define snd_pcm_sw_params_current snd_pcm_sw_params_current_dylibloader_wrapper_asound
#define snd_pcm_sw_params snd_pcm_sw_params_dylibloader_wrapper_asound
#define snd_pcm_prepare snd_pcm_prepare_dylibloader_wrapper_asound
#define snd_pcm_reset snd_pcm_reset_dylibloader_wrapper_asound
#define snd_pcm_status snd_pcm_status_dylibloader_wrapper_asound
#define snd_pcm_start snd_pcm_start_dylibloader_wrapper_asound
#define snd_pcm_drop snd_pcm_drop_dylibloader_wrapper_asound
#define snd_pcm_drain snd_pcm_drain_dylibloader_wrapper_asound
#define snd_pcm_pause snd_pcm_pause_dylibloader_wrapper_asound
#define snd_pcm_state snd_pcm_state_dylibloader_wrapper_asound
#define snd_pcm_hwsync snd_pcm_hwsync_dylibloader_wrapper_asound
#define snd_pcm_delay snd_pcm_delay_dylibloader_wrapper_asound
#define snd_pcm_resume snd_pcm_resume_dylibloader_wrapper_asound
#define snd_pcm_htimestamp snd_pcm_htimestamp_dylibloader_wrapper_asound
#define snd_pcm_avail snd_pcm_avail_dylibloader_wrapper_asound
#define snd_pcm_avail_update snd_pcm_avail_update_dylibloader_wrapper_asound
#define snd_pcm_avail_delay snd_pcm_avail_delay_dylibloader_wrapper_asound
#define snd_pcm_rewindable snd_pcm_rewindable_dylibloader_wrapper_asound
#define snd_pcm_rewind snd_pcm_rewind_dylibloader_wrapper_asound
#define snd_pcm_forwardable snd_pcm_forwardable_dylibloader_wrapper_asound
#define snd_pcm_forward snd_pcm_forward_dylibloader_wrapper_asound
#define snd_pcm_writei snd_pcm_writei_dylibloader_wrapper_asound
#define snd_pcm_readi snd_pcm_readi_dylibloader_wrapper_asound
#define snd_pcm_writen snd_pcm_writen_dylibloader_wrapper_asound
#define snd_pcm_readn snd_pcm_readn_dylibloader_wrapper_asound
#define snd_pcm_wait snd_pcm_wait_dylibloader_wrapper_asound
#define snd_pcm_link snd_pcm_link_dylibloader_wrapper_asound
#define snd_pcm_unlink snd_pcm_unlink_dylibloader_wrapper_asound
#define snd_pcm_query_chmaps snd_pcm_query_chmaps_dylibloader_wrapper_asound
#define snd_pcm_query_chmaps_from_hw snd_pcm_query_chmaps_from_hw_dylibloader_wrapper_asound
#define snd_pcm_free_chmaps snd_pcm_free_chmaps_dylibloader_wrapper_asound
#define snd_pcm_get_chmap snd_pcm_get_chmap_dylibloader_wrapper_asound
#define snd_pcm_set_chmap snd_pcm_set_chmap_dylibloader_wrapper_asound
#define snd_pcm_chmap_type_name snd_pcm_chmap_type_name_dylibloader_wrapper_asound
#define snd_pcm_chmap_name snd_pcm_chmap_name_dylibloader_wrapper_asound
#define snd_pcm_chmap_long_name snd_pcm_chmap_long_name_dylibloader_wrapper_asound
#define snd_pcm_chmap_print snd_pcm_chmap_print_dylibloader_wrapper_asound
#define snd_pcm_chmap_from_string snd_pcm_chmap_from_string_dylibloader_wrapper_asound
#define snd_pcm_chmap_parse_string snd_pcm_chmap_parse_string_dylibloader_wrapper_asound
#define snd_pcm_recover snd_pcm_recover_dylibloader_wrapper_asound
#define snd_pcm_set_params snd_pcm_set_params_dylibloader_wrapper_asound
#define snd_pcm_get_params snd_pcm_get_params_dylibloader_wrapper_asound
#define snd_pcm_info_sizeof snd_pcm_info_sizeof_dylibloader_wrapper_asound
#define snd_pcm_info_malloc snd_pcm_info_malloc_dylibloader_wrapper_asound
#define snd_pcm_info_free snd_pcm_info_free_dylibloader_wrapper_asound
#define snd_pcm_info_copy snd_pcm_info_copy_dylibloader_wrapper_asound
#define snd_pcm_info_get_device snd_pcm_info_get_device_dylibloader_wrapper_asound
#define snd_pcm_info_get_subdevice snd_pcm_info_get_subdevice_dylibloader_wrapper_asound
#define snd_pcm_info_get_stream snd_pcm_info_get_stream_dylibloader_wrapper_asound
#define snd_pcm_info_get_card snd_pcm_info_get_card_dylibloader_wrapper_asound
#define snd_pcm_info_get_id snd_pcm_info_get_id_dylibloader_wrapper_asound
#define snd_pcm_info_get_name snd_pcm_info_get_name_dylibloader_wrapper_asound
#define snd_pcm_info_get_subdevice_name snd_pcm_info_get_subdevice_name_dylibloader_wrapper_asound
#define snd_pcm_info_get_class snd_pcm_info_get_class_dylibloader_wrapper_asound
#define snd_pcm_info_get_subclass snd_pcm_info_get_subclass_dylibloader_wrapper_asound
#define snd_pcm_info_get_subdevices_count snd_pcm_info_get_subdevices_count_dylibloader_wrapper_asound
#define snd_pcm_info_get_subdevices_avail snd_pcm_info_get_subdevices_avail_dylibloader_wrapper_asound
#define snd_pcm_info_get_sync snd_pcm_info_get_sync_dylibloader_wrapper_asound
#define snd_pcm_info_set_device snd_pcm_info_set_device_dylibloader_wrapper_asound
#define snd_pcm_info_set_subdevice snd_pcm_info_set_subdevice_dylibloader_wrapper_asound
#define snd_pcm_info_set_stream snd_pcm_info_set_stream_dylibloader_wrapper_asound
#define snd_pcm_hw_params_any snd_pcm_hw_params_any_dylibloader_wrapper_asound
#define snd_pcm_hw_params_can_mmap_sample_resolution snd_pcm_hw_params_can_mmap_sample_resolution_dylibloader_wrapper_asound
#define snd_pcm_hw_params_is_double snd_pcm_hw_params_is_double_dylibloader_wrapper_asound
#define snd_pcm_hw_params_is_batch snd_pcm_hw_params_is_batch_dylibloader_wrapper_asound
#define snd_pcm_hw_params_is_block_transfer snd_pcm_hw_params_is_block_transfer_dylibloader_wrapper_asound
#define snd_pcm_hw_params_is_monotonic snd_pcm_hw_params_is_monotonic_dylibloader_wrapper_asound
#define snd_pcm_hw_params_can_overrange snd_pcm_hw_params_can_overrange_dylibloader_wrapper_asound
#define snd_pcm_hw_params_can_pause snd_pcm_hw_params_can_pause_dylibloader_wrapper_asound
#define snd_pcm_hw_params_can_resume snd_pcm_hw_params_can_resume_dylibloader_wrapper_asound
#define snd_pcm_hw_params_is_half_duplex snd_pcm_hw_params_is_half_duplex_dylibloader_wrapper_asound
#define snd_pcm_hw_params_is_joint_duplex snd_pcm_hw_params_is_joint_duplex_dylibloader_wrapper_asound
#define snd_pcm_hw_params_can_sync_start snd_pcm_hw_params_can_sync_start_dylibloader_wrapper_asound
#define snd_pcm_hw_params_can_disable_period_wakeup snd_pcm_hw_params_can_disable_period_wakeup_dylibloader_wrapper_asound
#define snd_pcm_hw_params_supports_audio_wallclock_ts snd_pcm_hw_params_supports_audio_wallclock_ts_dylibloader_wrapper_asound
#define snd_pcm_hw_params_supports_audio_ts_type snd_pcm_hw_params_supports_audio_ts_type_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_rate_numden snd_pcm_hw_params_get_rate_numden_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_sbits snd_pcm_hw_params_get_sbits_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_fifo_size snd_pcm_hw_params_get_fifo_size_dylibloader_wrapper_asound
#define snd_pcm_hw_params_sizeof snd_pcm_hw_params_sizeof_dylibloader_wrapper_asound
#define snd_pcm_hw_params_malloc snd_pcm_hw_params_malloc_dylibloader_wrapper_asound
#define snd_pcm_hw_params_free snd_pcm_hw_params_free_dylibloader_wrapper_asound
#define snd_pcm_hw_params_copy snd_pcm_hw_params_copy_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_access snd_pcm_hw_params_get_access_dylibloader_wrapper_asound
#define snd_pcm_hw_params_test_access snd_pcm_hw_params_test_access_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_access snd_pcm_hw_params_set_access_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_access_first snd_pcm_hw_params_set_access_first_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_access_last snd_pcm_hw_params_set_access_last_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_access_mask snd_pcm_hw_params_set_access_mask_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_access_mask snd_pcm_hw_params_get_access_mask_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_format snd_pcm_hw_params_get_format_dylibloader_wrapper_asound
#define snd_pcm_hw_params_test_format snd_pcm_hw_params_test_format_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_format snd_pcm_hw_params_set_format_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_format_first snd_pcm_hw_params_set_format_first_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_format_last snd_pcm_hw_params_set_format_last_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_format_mask snd_pcm_hw_params_set_format_mask_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_format_mask snd_pcm_hw_params_get_format_mask_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_subformat snd_pcm_hw_params_get_subformat_dylibloader_wrapper_asound
#define snd_pcm_hw_params_test_subformat snd_pcm_hw_params_test_subformat_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_subformat snd_pcm_hw_params_set_subformat_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_subformat_first snd_pcm_hw_params_set_subformat_first_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_subformat_last snd_pcm_hw_params_set_subformat_last_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_subformat_mask snd_pcm_hw_params_set_subformat_mask_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_subformat_mask snd_pcm_hw_params_get_subformat_mask_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_channels snd_pcm_hw_params_get_channels_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_channels_min snd_pcm_hw_params_get_channels_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_channels_max snd_pcm_hw_params_get_channels_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_test_channels snd_pcm_hw_params_test_channels_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_channels snd_pcm_hw_params_set_channels_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_channels_min snd_pcm_hw_params_set_channels_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_channels_max snd_pcm_hw_params_set_channels_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_channels_minmax snd_pcm_hw_params_set_channels_minmax_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_channels_near snd_pcm_hw_params_set_channels_near_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_channels_first snd_pcm_hw_params_set_channels_first_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_channels_last snd_pcm_hw_params_set_channels_last_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_rate snd_pcm_hw_params_get_rate_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_rate_min snd_pcm_hw_params_get_rate_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_rate_max snd_pcm_hw_params_get_rate_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_test_rate snd_pcm_hw_params_test_rate_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_rate snd_pcm_hw_params_set_rate_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_rate_min snd_pcm_hw_params_set_rate_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_rate_max snd_pcm_hw_params_set_rate_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_rate_minmax snd_pcm_hw_params_set_rate_minmax_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_rate_near snd_pcm_hw_params_set_rate_near_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_rate_first snd_pcm_hw_params_set_rate_first_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_rate_last snd_pcm_hw_params_set_rate_last_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_rate_resample snd_pcm_hw_params_set_rate_resample_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_rate_resample snd_pcm_hw_params_get_rate_resample_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_export_buffer snd_pcm_hw_params_set_export_buffer_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_export_buffer snd_pcm_hw_params_get_export_buffer_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_wakeup snd_pcm_hw_params_set_period_wakeup_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_period_wakeup snd_pcm_hw_params_get_period_wakeup_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_period_time snd_pcm_hw_params_get_period_time_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_period_time_min snd_pcm_hw_params_get_period_time_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_period_time_max snd_pcm_hw_params_get_period_time_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_test_period_time snd_pcm_hw_params_test_period_time_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_time snd_pcm_hw_params_set_period_time_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_time_min snd_pcm_hw_params_set_period_time_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_time_max snd_pcm_hw_params_set_period_time_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_time_minmax snd_pcm_hw_params_set_period_time_minmax_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_time_near snd_pcm_hw_params_set_period_time_near_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_time_first snd_pcm_hw_params_set_period_time_first_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_time_last snd_pcm_hw_params_set_period_time_last_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_period_size snd_pcm_hw_params_get_period_size_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_period_size_min snd_pcm_hw_params_get_period_size_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_period_size_max snd_pcm_hw_params_get_period_size_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_test_period_size snd_pcm_hw_params_test_period_size_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_size snd_pcm_hw_params_set_period_size_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_size_min snd_pcm_hw_params_set_period_size_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_size_max snd_pcm_hw_params_set_period_size_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_size_minmax snd_pcm_hw_params_set_period_size_minmax_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_size_near snd_pcm_hw_params_set_period_size_near_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_size_first snd_pcm_hw_params_set_period_size_first_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_size_last snd_pcm_hw_params_set_period_size_last_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_period_size_integer snd_pcm_hw_params_set_period_size_integer_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_periods snd_pcm_hw_params_get_periods_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_periods_min snd_pcm_hw_params_get_periods_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_periods_max snd_pcm_hw_params_get_periods_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_test_periods snd_pcm_hw_params_test_periods_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_periods snd_pcm_hw_params_set_periods_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_periods_min snd_pcm_hw_params_set_periods_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_periods_max snd_pcm_hw_params_set_periods_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_periods_minmax snd_pcm_hw_params_set_periods_minmax_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_periods_near snd_pcm_hw_params_set_periods_near_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_periods_first snd_pcm_hw_params_set_periods_first_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_periods_last snd_pcm_hw_params_set_periods_last_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_periods_integer snd_pcm_hw_params_set_periods_integer_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_buffer_time snd_pcm_hw_params_get_buffer_time_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_buffer_time_min snd_pcm_hw_params_get_buffer_time_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_buffer_time_max snd_pcm_hw_params_get_buffer_time_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_test_buffer_time snd_pcm_hw_params_test_buffer_time_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_time snd_pcm_hw_params_set_buffer_time_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_time_min snd_pcm_hw_params_set_buffer_time_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_time_max snd_pcm_hw_params_set_buffer_time_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_time_minmax snd_pcm_hw_params_set_buffer_time_minmax_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_time_near snd_pcm_hw_params_set_buffer_time_near_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_time_first snd_pcm_hw_params_set_buffer_time_first_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_time_last snd_pcm_hw_params_set_buffer_time_last_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_buffer_size snd_pcm_hw_params_get_buffer_size_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_buffer_size_min snd_pcm_hw_params_get_buffer_size_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_buffer_size_max snd_pcm_hw_params_get_buffer_size_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_test_buffer_size snd_pcm_hw_params_test_buffer_size_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_size snd_pcm_hw_params_set_buffer_size_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_size_min snd_pcm_hw_params_set_buffer_size_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_size_max snd_pcm_hw_params_set_buffer_size_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_size_minmax snd_pcm_hw_params_set_buffer_size_minmax_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_size_near snd_pcm_hw_params_set_buffer_size_near_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_size_first snd_pcm_hw_params_set_buffer_size_first_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_buffer_size_last snd_pcm_hw_params_set_buffer_size_last_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_min_align snd_pcm_hw_params_get_min_align_dylibloader_wrapper_asound
#define snd_pcm_sw_params_sizeof snd_pcm_sw_params_sizeof_dylibloader_wrapper_asound
#define snd_pcm_sw_params_malloc snd_pcm_sw_params_malloc_dylibloader_wrapper_asound
#define snd_pcm_sw_params_free snd_pcm_sw_params_free_dylibloader_wrapper_asound
#define snd_pcm_sw_params_copy snd_pcm_sw_params_copy_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_boundary snd_pcm_sw_params_get_boundary_dylibloader_wrapper_asound
#define snd_pcm_sw_params_set_tstamp_mode snd_pcm_sw_params_set_tstamp_mode_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_tstamp_mode snd_pcm_sw_params_get_tstamp_mode_dylibloader_wrapper_asound
#define snd_pcm_sw_params_set_avail_min snd_pcm_sw_params_set_avail_min_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_avail_min snd_pcm_sw_params_get_avail_min_dylibloader_wrapper_asound
#define snd_pcm_sw_params_set_period_event snd_pcm_sw_params_set_period_event_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_period_event snd_pcm_sw_params_get_period_event_dylibloader_wrapper_asound
#define snd_pcm_sw_params_set_start_threshold snd_pcm_sw_params_set_start_threshold_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_start_threshold snd_pcm_sw_params_get_start_threshold_dylibloader_wrapper_asound
#define snd_pcm_sw_params_set_stop_threshold snd_pcm_sw_params_set_stop_threshold_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_stop_threshold snd_pcm_sw_params_get_stop_threshold_dylibloader_wrapper_asound
#define snd_pcm_sw_params_set_silence_threshold snd_pcm_sw_params_set_silence_threshold_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_silence_threshold snd_pcm_sw_params_get_silence_threshold_dylibloader_wrapper_asound
#define snd_pcm_sw_params_set_silence_size snd_pcm_sw_params_set_silence_size_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_silence_size snd_pcm_sw_params_get_silence_size_dylibloader_wrapper_asound
#define snd_pcm_access_mask_sizeof snd_pcm_access_mask_sizeof_dylibloader_wrapper_asound
#define snd_pcm_access_mask_malloc snd_pcm_access_mask_malloc_dylibloader_wrapper_asound
#define snd_pcm_access_mask_free snd_pcm_access_mask_free_dylibloader_wrapper_asound
#define snd_pcm_access_mask_copy snd_pcm_access_mask_copy_dylibloader_wrapper_asound
#define snd_pcm_access_mask_none snd_pcm_access_mask_none_dylibloader_wrapper_asound
#define snd_pcm_access_mask_any snd_pcm_access_mask_any_dylibloader_wrapper_asound
#define snd_pcm_access_mask_test snd_pcm_access_mask_test_dylibloader_wrapper_asound
#define snd_pcm_access_mask_empty snd_pcm_access_mask_empty_dylibloader_wrapper_asound
#define snd_pcm_access_mask_set snd_pcm_access_mask_set_dylibloader_wrapper_asound
#define snd_pcm_access_mask_reset snd_pcm_access_mask_reset_dylibloader_wrapper_asound
#define snd_pcm_format_mask_sizeof snd_pcm_format_mask_sizeof_dylibloader_wrapper_asound
#define snd_pcm_format_mask_malloc snd_pcm_format_mask_malloc_dylibloader_wrapper_asound
#define snd_pcm_format_mask_free snd_pcm_format_mask_free_dylibloader_wrapper_asound
#define snd_pcm_format_mask_copy snd_pcm_format_mask_copy_dylibloader_wrapper_asound
#define snd_pcm_format_mask_none snd_pcm_format_mask_none_dylibloader_wrapper_asound
#define snd_pcm_format_mask_any snd_pcm_format_mask_any_dylibloader_wrapper_asound
#define snd_pcm_format_mask_test snd_pcm_format_mask_test_dylibloader_wrapper_asound
#define snd_pcm_format_mask_empty snd_pcm_format_mask_empty_dylibloader_wrapper_asound
#define snd_pcm_format_mask_set snd_pcm_format_mask_set_dylibloader_wrapper_asound
#define snd_pcm_format_mask_reset snd_pcm_format_mask_reset_dylibloader_wrapper_asound
#define snd_pcm_subformat_mask_sizeof snd_pcm_subformat_mask_sizeof_dylibloader_wrapper_asound
#define snd_pcm_subformat_mask_malloc snd_pcm_subformat_mask_malloc_dylibloader_wrapper_asound
#define snd_pcm_subformat_mask_free snd_pcm_subformat_mask_free_dylibloader_wrapper_asound
#define snd_pcm_subformat_mask_copy snd_pcm_subformat_mask_copy_dylibloader_wrapper_asound
#define snd_pcm_subformat_mask_none snd_pcm_subformat_mask_none_dylibloader_wrapper_asound
#define snd_pcm_subformat_mask_any snd_pcm_subformat_mask_any_dylibloader_wrapper_asound
#define snd_pcm_subformat_mask_test snd_pcm_subformat_mask_test_dylibloader_wrapper_asound
#define snd_pcm_subformat_mask_empty snd_pcm_subformat_mask_empty_dylibloader_wrapper_asound
#define snd_pcm_subformat_mask_set snd_pcm_subformat_mask_set_dylibloader_wrapper_asound
#define snd_pcm_subformat_mask_reset snd_pcm_subformat_mask_reset_dylibloader_wrapper_asound
#define snd_pcm_status_sizeof snd_pcm_status_sizeof_dylibloader_wrapper_asound
#define snd_pcm_status_malloc snd_pcm_status_malloc_dylibloader_wrapper_asound
#define snd_pcm_status_free snd_pcm_status_free_dylibloader_wrapper_asound
#define snd_pcm_status_copy snd_pcm_status_copy_dylibloader_wrapper_asound
#define snd_pcm_status_get_state snd_pcm_status_get_state_dylibloader_wrapper_asound
#define snd_pcm_status_get_trigger_tstamp snd_pcm_status_get_trigger_tstamp_dylibloader_wrapper_asound
#define snd_pcm_status_get_trigger_htstamp snd_pcm_status_get_trigger_htstamp_dylibloader_wrapper_asound
#define snd_pcm_status_get_tstamp snd_pcm_status_get_tstamp_dylibloader_wrapper_asound
#define snd_pcm_status_get_htstamp snd_pcm_status_get_htstamp_dylibloader_wrapper_asound
#define snd_pcm_status_get_audio_htstamp snd_pcm_status_get_audio_htstamp_dylibloader_wrapper_asound
#define snd_pcm_status_get_driver_htstamp snd_pcm_status_get_driver_htstamp_dylibloader_wrapper_asound
#define snd_pcm_status_get_delay snd_pcm_status_get_delay_dylibloader_wrapper_asound
#define snd_pcm_status_get_avail snd_pcm_status_get_avail_dylibloader_wrapper_asound
#define snd_pcm_status_get_avail_max snd_pcm_status_get_avail_max_dylibloader_wrapper_asound
#define snd_pcm_status_get_overrange snd_pcm_status_get_overrange_dylibloader_wrapper_asound
#define snd_pcm_type_name snd_pcm_type_name_dylibloader_wrapper_asound
#define snd_pcm_stream_name snd_pcm_stream_name_dylibloader_wrapper_asound
#define snd_pcm_access_name snd_pcm_access_name_dylibloader_wrapper_asound
#define snd_pcm_format_name snd_pcm_format_name_dylibloader_wrapper_asound
#define snd_pcm_format_description snd_pcm_format_description_dylibloader_wrapper_asound
#define snd_pcm_subformat_name snd_pcm_subformat_name_dylibloader_wrapper_asound
#define snd_pcm_subformat_description snd_pcm_subformat_description_dylibloader_wrapper_asound
#define snd_pcm_format_value snd_pcm_format_value_dylibloader_wrapper_asound
#define snd_pcm_tstamp_mode_name snd_pcm_tstamp_mode_name_dylibloader_wrapper_asound
#define snd_pcm_state_name snd_pcm_state_name_dylibloader_wrapper_asound
#define snd_pcm_dump snd_pcm_dump_dylibloader_wrapper_asound
#define snd_pcm_dump_hw_setup snd_pcm_dump_hw_setup_dylibloader_wrapper_asound
#define snd_pcm_dump_sw_setup snd_pcm_dump_sw_setup_dylibloader_wrapper_asound
#define snd_pcm_dump_setup snd_pcm_dump_setup_dylibloader_wrapper_asound
#define snd_pcm_hw_params_dump snd_pcm_hw_params_dump_dylibloader_wrapper_asound
#define snd_pcm_sw_params_dump snd_pcm_sw_params_dump_dylibloader_wrapper_asound
#define snd_pcm_status_dump snd_pcm_status_dump_dylibloader_wrapper_asound
#define snd_pcm_mmap_begin snd_pcm_mmap_begin_dylibloader_wrapper_asound
#define snd_pcm_mmap_commit snd_pcm_mmap_commit_dylibloader_wrapper_asound
#define snd_pcm_mmap_writei snd_pcm_mmap_writei_dylibloader_wrapper_asound
#define snd_pcm_mmap_readi snd_pcm_mmap_readi_dylibloader_wrapper_asound
#define snd_pcm_mmap_writen snd_pcm_mmap_writen_dylibloader_wrapper_asound
#define snd_pcm_mmap_readn snd_pcm_mmap_readn_dylibloader_wrapper_asound
#define snd_pcm_format_signed snd_pcm_format_signed_dylibloader_wrapper_asound
#define snd_pcm_format_unsigned snd_pcm_format_unsigned_dylibloader_wrapper_asound
#define snd_pcm_format_linear snd_pcm_format_linear_dylibloader_wrapper_asound
#define snd_pcm_format_float snd_pcm_format_float_dylibloader_wrapper_asound
#define snd_pcm_format_little_endian snd_pcm_format_little_endian_dylibloader_wrapper_asound
#define snd_pcm_format_big_endian snd_pcm_format_big_endian_dylibloader_wrapper_asound
#define snd_pcm_format_cpu_endian snd_pcm_format_cpu_endian_dylibloader_wrapper_asound
#define snd_pcm_format_width snd_pcm_format_width_dylibloader_wrapper_asound
#define snd_pcm_format_physical_width snd_pcm_format_physical_width_dylibloader_wrapper_asound
#define snd_pcm_build_linear_format snd_pcm_build_linear_format_dylibloader_wrapper_asound
#define snd_pcm_format_size snd_pcm_format_size_dylibloader_wrapper_asound
#define snd_pcm_format_silence snd_pcm_format_silence_dylibloader_wrapper_asound
#define snd_pcm_format_silence_16 snd_pcm_format_silence_16_dylibloader_wrapper_asound
#define snd_pcm_format_silence_32 snd_pcm_format_silence_32_dylibloader_wrapper_asound
#define snd_pcm_format_silence_64 snd_pcm_format_silence_64_dylibloader_wrapper_asound
#define snd_pcm_format_set_silence snd_pcm_format_set_silence_dylibloader_wrapper_asound
#define snd_pcm_bytes_to_frames snd_pcm_bytes_to_frames_dylibloader_wrapper_asound
#define snd_pcm_frames_to_bytes snd_pcm_frames_to_bytes_dylibloader_wrapper_asound
#define snd_pcm_bytes_to_samples snd_pcm_bytes_to_samples_dylibloader_wrapper_asound
#define snd_pcm_samples_to_bytes snd_pcm_samples_to_bytes_dylibloader_wrapper_asound
#define snd_pcm_area_silence snd_pcm_area_silence_dylibloader_wrapper_asound
#define snd_pcm_areas_silence snd_pcm_areas_silence_dylibloader_wrapper_asound
#define snd_pcm_area_copy snd_pcm_area_copy_dylibloader_wrapper_asound
#define snd_pcm_areas_copy snd_pcm_areas_copy_dylibloader_wrapper_asound
#define snd_pcm_hook_get_pcm snd_pcm_hook_get_pcm_dylibloader_wrapper_asound
#define snd_pcm_hook_get_private snd_pcm_hook_get_private_dylibloader_wrapper_asound
#define snd_pcm_hook_set_private snd_pcm_hook_set_private_dylibloader_wrapper_asound
#define snd_pcm_hook_add snd_pcm_hook_add_dylibloader_wrapper_asound
#define snd_pcm_hook_remove snd_pcm_hook_remove_dylibloader_wrapper_asound
#define snd_pcm_meter_get_bufsize snd_pcm_meter_get_bufsize_dylibloader_wrapper_asound
#define snd_pcm_meter_get_channels snd_pcm_meter_get_channels_dylibloader_wrapper_asound
#define snd_pcm_meter_get_rate snd_pcm_meter_get_rate_dylibloader_wrapper_asound
#define snd_pcm_meter_get_now snd_pcm_meter_get_now_dylibloader_wrapper_asound
#define snd_pcm_meter_get_boundary snd_pcm_meter_get_boundary_dylibloader_wrapper_asound
#define snd_pcm_meter_add_scope snd_pcm_meter_add_scope_dylibloader_wrapper_asound
#define snd_pcm_meter_search_scope snd_pcm_meter_search_scope_dylibloader_wrapper_asound
#define snd_pcm_scope_malloc snd_pcm_scope_malloc_dylibloader_wrapper_asound
#define snd_pcm_scope_set_ops snd_pcm_scope_set_ops_dylibloader_wrapper_asound
#define snd_pcm_scope_set_name snd_pcm_scope_set_name_dylibloader_wrapper_asound
#define snd_pcm_scope_get_name snd_pcm_scope_get_name_dylibloader_wrapper_asound
#define snd_pcm_scope_get_callback_private snd_pcm_scope_get_callback_private_dylibloader_wrapper_asound
#define snd_pcm_scope_set_callback_private snd_pcm_scope_set_callback_private_dylibloader_wrapper_asound
#define snd_pcm_scope_s16_open snd_pcm_scope_s16_open_dylibloader_wrapper_asound
#define snd_pcm_scope_s16_get_channel_buffer snd_pcm_scope_s16_get_channel_buffer_dylibloader_wrapper_asound
#define snd_spcm_init snd_spcm_init_dylibloader_wrapper_asound
#define snd_spcm_init_duplex snd_spcm_init_duplex_dylibloader_wrapper_asound
#define snd_spcm_init_get_params snd_spcm_init_get_params_dylibloader_wrapper_asound
#define snd_pcm_start_mode_name snd_pcm_start_mode_name_dylibloader_wrapper_asound
#define snd_pcm_xrun_mode_name snd_pcm_xrun_mode_name_dylibloader_wrapper_asound
#define snd_pcm_sw_params_set_start_mode snd_pcm_sw_params_set_start_mode_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_start_mode snd_pcm_sw_params_get_start_mode_dylibloader_wrapper_asound
#define snd_pcm_sw_params_set_xrun_mode snd_pcm_sw_params_set_xrun_mode_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_xrun_mode snd_pcm_sw_params_get_xrun_mode_dylibloader_wrapper_asound
#define snd_pcm_sw_params_set_xfer_align snd_pcm_sw_params_set_xfer_align_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_xfer_align snd_pcm_sw_params_get_xfer_align_dylibloader_wrapper_asound
#define snd_pcm_sw_params_set_sleep_min snd_pcm_sw_params_set_sleep_min_dylibloader_wrapper_asound
#define snd_pcm_sw_params_get_sleep_min snd_pcm_sw_params_get_sleep_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_tick_time snd_pcm_hw_params_get_tick_time_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_tick_time_min snd_pcm_hw_params_get_tick_time_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_get_tick_time_max snd_pcm_hw_params_get_tick_time_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_test_tick_time snd_pcm_hw_params_test_tick_time_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_tick_time snd_pcm_hw_params_set_tick_time_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_tick_time_min snd_pcm_hw_params_set_tick_time_min_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_tick_time_max snd_pcm_hw_params_set_tick_time_max_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_tick_time_minmax snd_pcm_hw_params_set_tick_time_minmax_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_tick_time_near snd_pcm_hw_params_set_tick_time_near_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_tick_time_first snd_pcm_hw_params_set_tick_time_first_dylibloader_wrapper_asound
#define snd_pcm_hw_params_set_tick_time_last snd_pcm_hw_params_set_tick_time_last_dylibloader_wrapper_asound
#define snd_rawmidi_open snd_rawmidi_open_dylibloader_wrapper_asound
#define snd_rawmidi_open_lconf snd_rawmidi_open_lconf_dylibloader_wrapper_asound
#define snd_rawmidi_close snd_rawmidi_close_dylibloader_wrapper_asound
#define snd_rawmidi_poll_descriptors_count snd_rawmidi_poll_descriptors_count_dylibloader_wrapper_asound
#define snd_rawmidi_poll_descriptors snd_rawmidi_poll_descriptors_dylibloader_wrapper_asound
#define snd_rawmidi_poll_descriptors_revents snd_rawmidi_poll_descriptors_revents_dylibloader_wrapper_asound
#define snd_rawmidi_nonblock snd_rawmidi_nonblock_dylibloader_wrapper_asound
#define snd_rawmidi_info_sizeof snd_rawmidi_info_sizeof_dylibloader_wrapper_asound
#define snd_rawmidi_info_malloc snd_rawmidi_info_malloc_dylibloader_wrapper_asound
#define snd_rawmidi_info_free snd_rawmidi_info_free_dylibloader_wrapper_asound
#define snd_rawmidi_info_copy snd_rawmidi_info_copy_dylibloader_wrapper_asound
#define snd_rawmidi_info_get_device snd_rawmidi_info_get_device_dylibloader_wrapper_asound
#define snd_rawmidi_info_get_subdevice snd_rawmidi_info_get_subdevice_dylibloader_wrapper_asound
#define snd_rawmidi_info_get_stream snd_rawmidi_info_get_stream_dylibloader_wrapper_asound
#define snd_rawmidi_info_get_card snd_rawmidi_info_get_card_dylibloader_wrapper_asound
#define snd_rawmidi_info_get_flags snd_rawmidi_info_get_flags_dylibloader_wrapper_asound
#define snd_rawmidi_info_get_id snd_rawmidi_info_get_id_dylibloader_wrapper_asound
#define snd_rawmidi_info_get_name snd_rawmidi_info_get_name_dylibloader_wrapper_asound
#define snd_rawmidi_info_get_subdevice_name snd_rawmidi_info_get_subdevice_name_dylibloader_wrapper_asound
#define snd_rawmidi_info_get_subdevices_count snd_rawmidi_info_get_subdevices_count_dylibloader_wrapper_asound
#define snd_rawmidi_info_get_subdevices_avail snd_rawmidi_info_get_subdevices_avail_dylibloader_wrapper_asound
#define snd_rawmidi_info_set_device snd_rawmidi_info_set_device_dylibloader_wrapper_asound
#define snd_rawmidi_info_set_subdevice snd_rawmidi_info_set_subdevice_dylibloader_wrapper_asound
#define snd_rawmidi_info_set_stream snd_rawmidi_info_set_stream_dylibloader_wrapper_asound
#define snd_rawmidi_info snd_rawmidi_info_dylibloader_wrapper_asound
#define snd_rawmidi_params_sizeof snd_rawmidi_params_sizeof_dylibloader_wrapper_asound
#define snd_rawmidi_params_malloc snd_rawmidi_params_malloc_dylibloader_wrapper_asound
#define snd_rawmidi_params_free snd_rawmidi_params_free_dylibloader_wrapper_asound
#define snd_rawmidi_params_copy snd_rawmidi_params_copy_dylibloader_wrapper_asound
#define snd_rawmidi_params_set_buffer_size snd_rawmidi_params_set_buffer_size_dylibloader_wrapper_asound
#define snd_rawmidi_params_get_buffer_size snd_rawmidi_params_get_buffer_size_dylibloader_wrapper_asound
#define snd_rawmidi_params_set_avail_min snd_rawmidi_params_set_avail_min_dylibloader_wrapper_asound
#define snd_rawmidi_params_get_avail_min snd_rawmidi_params_get_avail_min_dylibloader_wrapper_asound
#define snd_rawmidi_params_set_no_active_sensing snd_rawmidi_params_set_no_active_sensing_dylibloader_wrapper_asound
#define snd_rawmidi_params_get_no_active_sensing snd_rawmidi_params_get_no_active_sensing_dylibloader_wrapper_asound
#define snd_rawmidi_params snd_rawmidi_params_dylibloader_wrapper_asound
#define snd_rawmidi_params_current snd_rawmidi_params_current_dylibloader_wrapper_asound
#define snd_rawmidi_status_sizeof snd_rawmidi_status_sizeof_dylibloader_wrapper_asound
#define snd_rawmidi_status_malloc snd_rawmidi_status_malloc_dylibloader_wrapper_asound
#define snd_rawmidi_status_free snd_rawmidi_status_free_dylibloader_wrapper_asound
#define snd_rawmidi_status_copy snd_rawmidi_status_copy_dylibloader_wrapper_asound
#define snd_rawmidi_status_get_tstamp snd_rawmidi_status_get_tstamp_dylibloader_wrapper_asound
#define snd_rawmidi_status_get_avail snd_rawmidi_status_get_avail_dylibloader_wrapper_asound
#define snd_rawmidi_status_get_xruns snd_rawmidi_status_get_xruns_dylibloader_wrapper_asound
#define snd_rawmidi_status snd_rawmidi_status_dylibloader_wrapper_asound
#define snd_rawmidi_drain snd_rawmidi_drain_dylibloader_wrapper_asound
#define snd_rawmidi_drop snd_rawmidi_drop_dylibloader_wrapper_asound
#define snd_rawmidi_write snd_rawmidi_write_dylibloader_wrapper_asound
#define snd_rawmidi_read snd_rawmidi_read_dylibloader_wrapper_asound
#define snd_rawmidi_name snd_rawmidi_name_dylibloader_wrapper_asound
#define snd_rawmidi_type snd_rawmidi_type_dylibloader_wrapper_asound
#define snd_rawmidi_stream snd_rawmidi_stream_dylibloader_wrapper_asound
#define snd_timer_query_open snd_timer_query_open_dylibloader_wrapper_asound
#define snd_timer_query_open_lconf snd_timer_query_open_lconf_dylibloader_wrapper_asound
#define snd_timer_query_close snd_timer_query_close_dylibloader_wrapper_asound
#define snd_timer_query_next_device snd_timer_query_next_device_dylibloader_wrapper_asound
#define snd_timer_query_info snd_timer_query_info_dylibloader_wrapper_asound
#define snd_timer_query_params snd_timer_query_params_dylibloader_wrapper_asound
#define snd_timer_query_status snd_timer_query_status_dylibloader_wrapper_asound
#define snd_timer_open snd_timer_open_dylibloader_wrapper_asound
#define snd_timer_open_lconf snd_timer_open_lconf_dylibloader_wrapper_asound
#define snd_timer_close snd_timer_close_dylibloader_wrapper_asound
#define snd_async_add_timer_handler snd_async_add_timer_handler_dylibloader_wrapper_asound
#define snd_async_handler_get_timer snd_async_handler_get_timer_dylibloader_wrapper_asound
#define snd_timer_poll_descriptors_count snd_timer_poll_descriptors_count_dylibloader_wrapper_asound
#define snd_timer_poll_descriptors snd_timer_poll_descriptors_dylibloader_wrapper_asound
#define snd_timer_poll_descriptors_revents snd_timer_poll_descriptors_revents_dylibloader_wrapper_asound
#define snd_timer_info snd_timer_info_dylibloader_wrapper_asound
#define snd_timer_params snd_timer_params_dylibloader_wrapper_asound
#define snd_timer_status snd_timer_status_dylibloader_wrapper_asound
#define snd_timer_start snd_timer_start_dylibloader_wrapper_asound
#define snd_timer_stop snd_timer_stop_dylibloader_wrapper_asound
#define snd_timer_continue snd_timer_continue_dylibloader_wrapper_asound
#define snd_timer_read snd_timer_read_dylibloader_wrapper_asound
#define snd_timer_id_sizeof snd_timer_id_sizeof_dylibloader_wrapper_asound
#define snd_timer_id_malloc snd_timer_id_malloc_dylibloader_wrapper_asound
#define snd_timer_id_free snd_timer_id_free_dylibloader_wrapper_asound
#define snd_timer_id_copy snd_timer_id_copy_dylibloader_wrapper_asound
#define snd_timer_id_set_class snd_timer_id_set_class_dylibloader_wrapper_asound
#define snd_timer_id_get_class snd_timer_id_get_class_dylibloader_wrapper_asound
#define snd_timer_id_set_sclass snd_timer_id_set_sclass_dylibloader_wrapper_asound
#define snd_timer_id_get_sclass snd_timer_id_get_sclass_dylibloader_wrapper_asound
#define snd_timer_id_set_card snd_timer_id_set_card_dylibloader_wrapper_asound
#define snd_timer_id_get_card snd_timer_id_get_card_dylibloader_wrapper_asound
#define snd_timer_id_set_device snd_timer_id_set_device_dylibloader_wrapper_asound
#define snd_timer_id_get_device snd_timer_id_get_device_dylibloader_wrapper_asound
#define snd_timer_id_set_subdevice snd_timer_id_set_subdevice_dylibloader_wrapper_asound
#define snd_timer_id_get_subdevice snd_timer_id_get_subdevice_dylibloader_wrapper_asound
#define snd_timer_ginfo_sizeof snd_timer_ginfo_sizeof_dylibloader_wrapper_asound
#define snd_timer_ginfo_malloc snd_timer_ginfo_malloc_dylibloader_wrapper_asound
#define snd_timer_ginfo_free snd_timer_ginfo_free_dylibloader_wrapper_asound
#define snd_timer_ginfo_copy snd_timer_ginfo_copy_dylibloader_wrapper_asound
#define snd_timer_ginfo_set_tid snd_timer_ginfo_set_tid_dylibloader_wrapper_asound
#define snd_timer_ginfo_get_tid snd_timer_ginfo_get_tid_dylibloader_wrapper_asound
#define snd_timer_ginfo_get_flags snd_timer_ginfo_get_flags_dylibloader_wrapper_asound
#define snd_timer_ginfo_get_card snd_timer_ginfo_get_card_dylibloader_wrapper_asound
#define snd_timer_ginfo_get_id snd_timer_ginfo_get_id_dylibloader_wrapper_asound
#define snd_timer_ginfo_get_name snd_timer_ginfo_get_name_dylibloader_wrapper_asound
#define snd_timer_ginfo_get_resolution snd_timer_ginfo_get_resolution_dylibloader_wrapper_asound
#define snd_timer_ginfo_get_resolution_min snd_timer_ginfo_get_resolution_min_dylibloader_wrapper_asound
#define snd_timer_ginfo_get_resolution_max snd_timer_ginfo_get_resolution_max_dylibloader_wrapper_asound
#define snd_timer_ginfo_get_clients snd_timer_ginfo_get_clients_dylibloader_wrapper_asound
#define snd_timer_info_sizeof snd_timer_info_sizeof_dylibloader_wrapper_asound
#define snd_timer_info_malloc snd_timer_info_malloc_dylibloader_wrapper_asound
#define snd_timer_info_free snd_timer_info_free_dylibloader_wrapper_asound
#define snd_timer_info_copy snd_timer_info_copy_dylibloader_wrapper_asound
#define snd_timer_info_is_slave snd_timer_info_is_slave_dylibloader_wrapper_asound
#define snd_timer_info_get_card snd_timer_info_get_card_dylibloader_wrapper_asound
#define snd_timer_info_get_id snd_timer_info_get_id_dylibloader_wrapper_asound
#define snd_timer_info_get_name snd_timer_info_get_name_dylibloader_wrapper_asound
#define snd_timer_info_get_resolution snd_timer_info_get_resolution_dylibloader_wrapper_asound
#define snd_timer_params_sizeof snd_timer_params_sizeof_dylibloader_wrapper_asound
#define snd_timer_params_malloc snd_timer_params_malloc_dylibloader_wrapper_asound
#define snd_timer_params_free snd_timer_params_free_dylibloader_wrapper_asound
#define snd_timer_params_copy snd_timer_params_copy_dylibloader_wrapper_asound
#define snd_timer_params_set_auto_start snd_timer_params_set_auto_start_dylibloader_wrapper_asound
#define snd_timer_params_get_auto_start snd_timer_params_get_auto_start_dylibloader_wrapper_asound
#define snd_timer_params_set_exclusive snd_timer_params_set_exclusive_dylibloader_wrapper_asound
#define snd_timer_params_get_exclusive snd_timer_params_get_exclusive_dylibloader_wrapper_asound
#define snd_timer_params_set_early_event snd_timer_params_set_early_event_dylibloader_wrapper_asound
#define snd_timer_params_get_early_event snd_timer_params_get_early_event_dylibloader_wrapper_asound
#define snd_timer_params_set_ticks snd_timer_params_set_ticks_dylibloader_wrapper_asound
#define snd_timer_params_get_ticks snd_timer_params_get_ticks_dylibloader_wrapper_asound
#define snd_timer_params_set_queue_size snd_timer_params_set_queue_size_dylibloader_wrapper_asound
#define snd_timer_params_get_queue_size snd_timer_params_get_queue_size_dylibloader_wrapper_asound
#define snd_timer_params_set_filter snd_timer_params_set_filter_dylibloader_wrapper_asound
#define snd_timer_params_get_filter snd_timer_params_get_filter_dylibloader_wrapper_asound
#define snd_timer_status_sizeof snd_timer_status_sizeof_dylibloader_wrapper_asound
#define snd_timer_status_malloc snd_timer_status_malloc_dylibloader_wrapper_asound
#define snd_timer_status_free snd_timer_status_free_dylibloader_wrapper_asound
#define snd_timer_status_copy snd_timer_status_copy_dylibloader_wrapper_asound
#define snd_timer_status_get_timestamp snd_timer_status_get_timestamp_dylibloader_wrapper_asound
#define snd_timer_status_get_resolution snd_timer_status_get_resolution_dylibloader_wrapper_asound
#define snd_timer_status_get_lost snd_timer_status_get_lost_dylibloader_wrapper_asound
#define snd_timer_status_get_overrun snd_timer_status_get_overrun_dylibloader_wrapper_asound
#define snd_timer_status_get_queue snd_timer_status_get_queue_dylibloader_wrapper_asound
#define snd_timer_info_get_ticks snd_timer_info_get_ticks_dylibloader_wrapper_asound
#define snd_hwdep_open snd_hwdep_open_dylibloader_wrapper_asound
#define snd_hwdep_close snd_hwdep_close_dylibloader_wrapper_asound
#define snd_hwdep_poll_descriptors snd_hwdep_poll_descriptors_dylibloader_wrapper_asound
#define snd_hwdep_poll_descriptors_count snd_hwdep_poll_descriptors_count_dylibloader_wrapper_asound
#define snd_hwdep_poll_descriptors_revents snd_hwdep_poll_descriptors_revents_dylibloader_wrapper_asound
#define snd_hwdep_nonblock snd_hwdep_nonblock_dylibloader_wrapper_asound
#define snd_hwdep_info snd_hwdep_info_dylibloader_wrapper_asound
#define snd_hwdep_dsp_status snd_hwdep_dsp_status_dylibloader_wrapper_asound
#define snd_hwdep_dsp_load snd_hwdep_dsp_load_dylibloader_wrapper_asound
#define snd_hwdep_ioctl snd_hwdep_ioctl_dylibloader_wrapper_asound
#define snd_hwdep_write snd_hwdep_write_dylibloader_wrapper_asound
#define snd_hwdep_read snd_hwdep_read_dylibloader_wrapper_asound
#define snd_hwdep_info_sizeof snd_hwdep_info_sizeof_dylibloader_wrapper_asound
#define snd_hwdep_info_malloc snd_hwdep_info_malloc_dylibloader_wrapper_asound
#define snd_hwdep_info_free snd_hwdep_info_free_dylibloader_wrapper_asound
#define snd_hwdep_info_copy snd_hwdep_info_copy_dylibloader_wrapper_asound
#define snd_hwdep_info_get_device snd_hwdep_info_get_device_dylibloader_wrapper_asound
#define snd_hwdep_info_get_card snd_hwdep_info_get_card_dylibloader_wrapper_asound
#define snd_hwdep_info_get_id snd_hwdep_info_get_id_dylibloader_wrapper_asound
#define snd_hwdep_info_get_name snd_hwdep_info_get_name_dylibloader_wrapper_asound
#define snd_hwdep_info_get_iface snd_hwdep_info_get_iface_dylibloader_wrapper_asound
#define snd_hwdep_info_set_device snd_hwdep_info_set_device_dylibloader_wrapper_asound
#define snd_hwdep_dsp_status_sizeof snd_hwdep_dsp_status_sizeof_dylibloader_wrapper_asound
#define snd_hwdep_dsp_status_malloc snd_hwdep_dsp_status_malloc_dylibloader_wrapper_asound
#define snd_hwdep_dsp_status_free snd_hwdep_dsp_status_free_dylibloader_wrapper_asound
#define snd_hwdep_dsp_status_copy snd_hwdep_dsp_status_copy_dylibloader_wrapper_asound
#define snd_hwdep_dsp_status_get_version snd_hwdep_dsp_status_get_version_dylibloader_wrapper_asound
#define snd_hwdep_dsp_status_get_id snd_hwdep_dsp_status_get_id_dylibloader_wrapper_asound
#define snd_hwdep_dsp_status_get_num_dsps snd_hwdep_dsp_status_get_num_dsps_dylibloader_wrapper_asound
#define snd_hwdep_dsp_status_get_dsp_loaded snd_hwdep_dsp_status_get_dsp_loaded_dylibloader_wrapper_asound
#define snd_hwdep_dsp_status_get_chip_ready snd_hwdep_dsp_status_get_chip_ready_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_sizeof snd_hwdep_dsp_image_sizeof_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_malloc snd_hwdep_dsp_image_malloc_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_free snd_hwdep_dsp_image_free_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_copy snd_hwdep_dsp_image_copy_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_get_index snd_hwdep_dsp_image_get_index_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_get_name snd_hwdep_dsp_image_get_name_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_get_image snd_hwdep_dsp_image_get_image_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_get_length snd_hwdep_dsp_image_get_length_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_set_index snd_hwdep_dsp_image_set_index_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_set_name snd_hwdep_dsp_image_set_name_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_set_image snd_hwdep_dsp_image_set_image_dylibloader_wrapper_asound
#define snd_hwdep_dsp_image_set_length snd_hwdep_dsp_image_set_length_dylibloader_wrapper_asound
#define snd_card_load snd_card_load_dylibloader_wrapper_asound
#define snd_card_next snd_card_next_dylibloader_wrapper_asound
#define snd_card_get_index snd_card_get_index_dylibloader_wrapper_asound
#define snd_card_get_name snd_card_get_name_dylibloader_wrapper_asound
#define snd_card_get_longname snd_card_get_longname_dylibloader_wrapper_asound
#define snd_device_name_hint snd_device_name_hint_dylibloader_wrapper_asound
#define snd_device_name_free_hint snd_device_name_free_hint_dylibloader_wrapper_asound
#define snd_device_name_get_hint snd_device_name_get_hint_dylibloader_wrapper_asound
#define snd_ctl_open snd_ctl_open_dylibloader_wrapper_asound
#define snd_ctl_open_lconf snd_ctl_open_lconf_dylibloader_wrapper_asound
#define snd_ctl_open_fallback snd_ctl_open_fallback_dylibloader_wrapper_asound
#define snd_ctl_close snd_ctl_close_dylibloader_wrapper_asound
#define snd_ctl_nonblock snd_ctl_nonblock_dylibloader_wrapper_asound
#define snd_async_add_ctl_handler snd_async_add_ctl_handler_dylibloader_wrapper_asound
#define snd_async_handler_get_ctl snd_async_handler_get_ctl_dylibloader_wrapper_asound
#define snd_ctl_poll_descriptors_count snd_ctl_poll_descriptors_count_dylibloader_wrapper_asound
#define snd_ctl_poll_descriptors snd_ctl_poll_descriptors_dylibloader_wrapper_asound
#define snd_ctl_poll_descriptors_revents snd_ctl_poll_descriptors_revents_dylibloader_wrapper_asound
#define snd_ctl_subscribe_events snd_ctl_subscribe_events_dylibloader_wrapper_asound
#define snd_ctl_card_info snd_ctl_card_info_dylibloader_wrapper_asound
#define snd_ctl_elem_list snd_ctl_elem_list_dylibloader_wrapper_asound
#define snd_ctl_elem_info snd_ctl_elem_info_dylibloader_wrapper_asound
#define snd_ctl_elem_read snd_ctl_elem_read_dylibloader_wrapper_asound
#define snd_ctl_elem_write snd_ctl_elem_write_dylibloader_wrapper_asound
#define snd_ctl_elem_lock snd_ctl_elem_lock_dylibloader_wrapper_asound
#define snd_ctl_elem_unlock snd_ctl_elem_unlock_dylibloader_wrapper_asound
#define snd_ctl_elem_tlv_read snd_ctl_elem_tlv_read_dylibloader_wrapper_asound
#define snd_ctl_elem_tlv_write snd_ctl_elem_tlv_write_dylibloader_wrapper_asound
#define snd_ctl_elem_tlv_command snd_ctl_elem_tlv_command_dylibloader_wrapper_asound
#define snd_ctl_hwdep_next_device snd_ctl_hwdep_next_device_dylibloader_wrapper_asound
#define snd_ctl_hwdep_info snd_ctl_hwdep_info_dylibloader_wrapper_asound
#define snd_ctl_pcm_next_device snd_ctl_pcm_next_device_dylibloader_wrapper_asound
#define snd_ctl_pcm_info snd_ctl_pcm_info_dylibloader_wrapper_asound
#define snd_ctl_pcm_prefer_subdevice snd_ctl_pcm_prefer_subdevice_dylibloader_wrapper_asound
#define snd_ctl_rawmidi_next_device snd_ctl_rawmidi_next_device_dylibloader_wrapper_asound
#define snd_ctl_rawmidi_info snd_ctl_rawmidi_info_dylibloader_wrapper_asound
#define snd_ctl_rawmidi_prefer_subdevice snd_ctl_rawmidi_prefer_subdevice_dylibloader_wrapper_asound
#define snd_ctl_set_power_state snd_ctl_set_power_state_dylibloader_wrapper_asound
#define snd_ctl_get_power_state snd_ctl_get_power_state_dylibloader_wrapper_asound
#define snd_ctl_read snd_ctl_read_dylibloader_wrapper_asound
#define snd_ctl_wait snd_ctl_wait_dylibloader_wrapper_asound
#define snd_ctl_name snd_ctl_name_dylibloader_wrapper_asound
#define snd_ctl_type snd_ctl_type_dylibloader_wrapper_asound
#define snd_ctl_elem_type_name snd_ctl_elem_type_name_dylibloader_wrapper_asound
#define snd_ctl_elem_iface_name snd_ctl_elem_iface_name_dylibloader_wrapper_asound
#define snd_ctl_event_type_name snd_ctl_event_type_name_dylibloader_wrapper_asound
#define snd_ctl_event_elem_get_mask snd_ctl_event_elem_get_mask_dylibloader_wrapper_asound
#define snd_ctl_event_elem_get_numid snd_ctl_event_elem_get_numid_dylibloader_wrapper_asound
#define snd_ctl_event_elem_get_id snd_ctl_event_elem_get_id_dylibloader_wrapper_asound
#define snd_ctl_event_elem_get_interface snd_ctl_event_elem_get_interface_dylibloader_wrapper_asound
#define snd_ctl_event_elem_get_device snd_ctl_event_elem_get_device_dylibloader_wrapper_asound
#define snd_ctl_event_elem_get_subdevice snd_ctl_event_elem_get_subdevice_dylibloader_wrapper_asound
#define snd_ctl_event_elem_get_name snd_ctl_event_elem_get_name_dylibloader_wrapper_asound
#define snd_ctl_event_elem_get_index snd_ctl_event_elem_get_index_dylibloader_wrapper_asound
#define snd_ctl_elem_list_alloc_space snd_ctl_elem_list_alloc_space_dylibloader_wrapper_asound
#define snd_ctl_elem_list_free_space snd_ctl_elem_list_free_space_dylibloader_wrapper_asound
#define snd_ctl_ascii_elem_id_get snd_ctl_ascii_elem_id_get_dylibloader_wrapper_asound
#define snd_ctl_ascii_elem_id_parse snd_ctl_ascii_elem_id_parse_dylibloader_wrapper_asound
#define snd_ctl_ascii_value_parse snd_ctl_ascii_value_parse_dylibloader_wrapper_asound
#define snd_ctl_elem_id_sizeof snd_ctl_elem_id_sizeof_dylibloader_wrapper_asound
#define snd_ctl_elem_id_malloc snd_ctl_elem_id_malloc_dylibloader_wrapper_asound
#define snd_ctl_elem_id_free snd_ctl_elem_id_free_dylibloader_wrapper_asound
#define snd_ctl_elem_id_clear snd_ctl_elem_id_clear_dylibloader_wrapper_asound
#define snd_ctl_elem_id_copy snd_ctl_elem_id_copy_dylibloader_wrapper_asound
#define snd_ctl_elem_id_get_numid snd_ctl_elem_id_get_numid_dylibloader_wrapper_asound
#define snd_ctl_elem_id_get_interface snd_ctl_elem_id_get_interface_dylibloader_wrapper_asound
#define snd_ctl_elem_id_get_device snd_ctl_elem_id_get_device_dylibloader_wrapper_asound
#define snd_ctl_elem_id_get_subdevice snd_ctl_elem_id_get_subdevice_dylibloader_wrapper_asound
#define snd_ctl_elem_id_get_name snd_ctl_elem_id_get_name_dylibloader_wrapper_asound
#define snd_ctl_elem_id_get_index snd_ctl_elem_id_get_index_dylibloader_wrapper_asound
#define snd_ctl_elem_id_set_numid snd_ctl_elem_id_set_numid_dylibloader_wrapper_asound
#define snd_ctl_elem_id_set_interface snd_ctl_elem_id_set_interface_dylibloader_wrapper_asound
#define snd_ctl_elem_id_set_device snd_ctl_elem_id_set_device_dylibloader_wrapper_asound
#define snd_ctl_elem_id_set_subdevice snd_ctl_elem_id_set_subdevice_dylibloader_wrapper_asound
#define snd_ctl_elem_id_set_name snd_ctl_elem_id_set_name_dylibloader_wrapper_asound
#define snd_ctl_elem_id_set_index snd_ctl_elem_id_set_index_dylibloader_wrapper_asound
#define snd_ctl_card_info_sizeof snd_ctl_card_info_sizeof_dylibloader_wrapper_asound
#define snd_ctl_card_info_malloc snd_ctl_card_info_malloc_dylibloader_wrapper_asound
#define snd_ctl_card_info_free snd_ctl_card_info_free_dylibloader_wrapper_asound
#define snd_ctl_card_info_clear snd_ctl_card_info_clear_dylibloader_wrapper_asound
#define snd_ctl_card_info_copy snd_ctl_card_info_copy_dylibloader_wrapper_asound
#define snd_ctl_card_info_get_card snd_ctl_card_info_get_card_dylibloader_wrapper_asound
#define snd_ctl_card_info_get_id snd_ctl_card_info_get_id_dylibloader_wrapper_asound
#define snd_ctl_card_info_get_driver snd_ctl_card_info_get_driver_dylibloader_wrapper_asound
#define snd_ctl_card_info_get_name snd_ctl_card_info_get_name_dylibloader_wrapper_asound
#define snd_ctl_card_info_get_longname snd_ctl_card_info_get_longname_dylibloader_wrapper_asound
#define snd_ctl_card_info_get_mixername snd_ctl_card_info_get_mixername_dylibloader_wrapper_asound
#define snd_ctl_card_info_get_components snd_ctl_card_info_get_components_dylibloader_wrapper_asound
#define snd_ctl_event_sizeof snd_ctl_event_sizeof_dylibloader_wrapper_asound
#define snd_ctl_event_malloc snd_ctl_event_malloc_dylibloader_wrapper_asound
#define snd_ctl_event_free snd_ctl_event_free_dylibloader_wrapper_asound
#define snd_ctl_event_clear snd_ctl_event_clear_dylibloader_wrapper_asound
#define snd_ctl_event_copy snd_ctl_event_copy_dylibloader_wrapper_asound
#define snd_ctl_event_get_type snd_ctl_event_get_type_dylibloader_wrapper_asound
#define snd_ctl_elem_list_sizeof snd_ctl_elem_list_sizeof_dylibloader_wrapper_asound
#define snd_ctl_elem_list_malloc snd_ctl_elem_list_malloc_dylibloader_wrapper_asound
#define snd_ctl_elem_list_free snd_ctl_elem_list_free_dylibloader_wrapper_asound
#define snd_ctl_elem_list_clear snd_ctl_elem_list_clear_dylibloader_wrapper_asound
#define snd_ctl_elem_list_copy snd_ctl_elem_list_copy_dylibloader_wrapper_asound
#define snd_ctl_elem_list_set_offset snd_ctl_elem_list_set_offset_dylibloader_wrapper_asound
#define snd_ctl_elem_list_get_used snd_ctl_elem_list_get_used_dylibloader_wrapper_asound
#define snd_ctl_elem_list_get_count snd_ctl_elem_list_get_count_dylibloader_wrapper_asound
#define snd_ctl_elem_list_get_id snd_ctl_elem_list_get_id_dylibloader_wrapper_asound
#define snd_ctl_elem_list_get_numid snd_ctl_elem_list_get_numid_dylibloader_wrapper_asound
#define snd_ctl_elem_list_get_interface snd_ctl_elem_list_get_interface_dylibloader_wrapper_asound
#define snd_ctl_elem_list_get_device snd_ctl_elem_list_get_device_dylibloader_wrapper_asound
#define snd_ctl_elem_list_get_subdevice snd_ctl_elem_list_get_subdevice_dylibloader_wrapper_asound
#define snd_ctl_elem_list_get_name snd_ctl_elem_list_get_name_dylibloader_wrapper_asound
#define snd_ctl_elem_list_get_index snd_ctl_elem_list_get_index_dylibloader_wrapper_asound
#define snd_ctl_elem_info_sizeof snd_ctl_elem_info_sizeof_dylibloader_wrapper_asound
#define snd_ctl_elem_info_malloc snd_ctl_elem_info_malloc_dylibloader_wrapper_asound
#define snd_ctl_elem_info_free snd_ctl_elem_info_free_dylibloader_wrapper_asound
#define snd_ctl_elem_info_clear snd_ctl_elem_info_clear_dylibloader_wrapper_asound
#define snd_ctl_elem_info_copy snd_ctl_elem_info_copy_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_type snd_ctl_elem_info_get_type_dylibloader_wrapper_asound
#define snd_ctl_elem_info_is_readable snd_ctl_elem_info_is_readable_dylibloader_wrapper_asound
#define snd_ctl_elem_info_is_writable snd_ctl_elem_info_is_writable_dylibloader_wrapper_asound
#define snd_ctl_elem_info_is_volatile snd_ctl_elem_info_is_volatile_dylibloader_wrapper_asound
#define snd_ctl_elem_info_is_inactive snd_ctl_elem_info_is_inactive_dylibloader_wrapper_asound
#define snd_ctl_elem_info_is_locked snd_ctl_elem_info_is_locked_dylibloader_wrapper_asound
#define snd_ctl_elem_info_is_tlv_readable snd_ctl_elem_info_is_tlv_readable_dylibloader_wrapper_asound
#define snd_ctl_elem_info_is_tlv_writable snd_ctl_elem_info_is_tlv_writable_dylibloader_wrapper_asound
#define snd_ctl_elem_info_is_tlv_commandable snd_ctl_elem_info_is_tlv_commandable_dylibloader_wrapper_asound
#define snd_ctl_elem_info_is_owner snd_ctl_elem_info_is_owner_dylibloader_wrapper_asound
#define snd_ctl_elem_info_is_user snd_ctl_elem_info_is_user_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_owner snd_ctl_elem_info_get_owner_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_count snd_ctl_elem_info_get_count_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_min snd_ctl_elem_info_get_min_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_max snd_ctl_elem_info_get_max_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_step snd_ctl_elem_info_get_step_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_min64 snd_ctl_elem_info_get_min64_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_max64 snd_ctl_elem_info_get_max64_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_step64 snd_ctl_elem_info_get_step64_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_items snd_ctl_elem_info_get_items_dylibloader_wrapper_asound
#define snd_ctl_elem_info_set_item snd_ctl_elem_info_set_item_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_item_name snd_ctl_elem_info_get_item_name_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_dimensions snd_ctl_elem_info_get_dimensions_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_dimension snd_ctl_elem_info_get_dimension_dylibloader_wrapper_asound
#define snd_ctl_elem_info_set_dimension snd_ctl_elem_info_set_dimension_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_id snd_ctl_elem_info_get_id_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_numid snd_ctl_elem_info_get_numid_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_interface snd_ctl_elem_info_get_interface_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_device snd_ctl_elem_info_get_device_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_subdevice snd_ctl_elem_info_get_subdevice_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_name snd_ctl_elem_info_get_name_dylibloader_wrapper_asound
#define snd_ctl_elem_info_get_index snd_ctl_elem_info_get_index_dylibloader_wrapper_asound
#define snd_ctl_elem_info_set_id snd_ctl_elem_info_set_id_dylibloader_wrapper_asound
#define snd_ctl_elem_info_set_numid snd_ctl_elem_info_set_numid_dylibloader_wrapper_asound
#define snd_ctl_elem_info_set_interface snd_ctl_elem_info_set_interface_dylibloader_wrapper_asound
#define snd_ctl_elem_info_set_device snd_ctl_elem_info_set_device_dylibloader_wrapper_asound
#define snd_ctl_elem_info_set_subdevice snd_ctl_elem_info_set_subdevice_dylibloader_wrapper_asound
#define snd_ctl_elem_info_set_name snd_ctl_elem_info_set_name_dylibloader_wrapper_asound
#define snd_ctl_elem_info_set_index snd_ctl_elem_info_set_index_dylibloader_wrapper_asound
#define snd_ctl_add_integer_elem_set snd_ctl_add_integer_elem_set_dylibloader_wrapper_asound
#define snd_ctl_add_integer64_elem_set snd_ctl_add_integer64_elem_set_dylibloader_wrapper_asound
#define snd_ctl_add_boolean_elem_set snd_ctl_add_boolean_elem_set_dylibloader_wrapper_asound
#define snd_ctl_add_enumerated_elem_set snd_ctl_add_enumerated_elem_set_dylibloader_wrapper_asound
#define snd_ctl_add_bytes_elem_set snd_ctl_add_bytes_elem_set_dylibloader_wrapper_asound
#define snd_ctl_elem_add_integer snd_ctl_elem_add_integer_dylibloader_wrapper_asound
#define snd_ctl_elem_add_integer64 snd_ctl_elem_add_integer64_dylibloader_wrapper_asound
#define snd_ctl_elem_add_boolean snd_ctl_elem_add_boolean_dylibloader_wrapper_asound
#define snd_ctl_elem_add_enumerated snd_ctl_elem_add_enumerated_dylibloader_wrapper_asound
#define snd_ctl_elem_add_iec958 snd_ctl_elem_add_iec958_dylibloader_wrapper_asound
#define snd_ctl_elem_remove snd_ctl_elem_remove_dylibloader_wrapper_asound
#define snd_ctl_elem_value_sizeof snd_ctl_elem_value_sizeof_dylibloader_wrapper_asound
#define snd_ctl_elem_value_malloc snd_ctl_elem_value_malloc_dylibloader_wrapper_asound
#define snd_ctl_elem_value_free snd_ctl_elem_value_free_dylibloader_wrapper_asound
#define snd_ctl_elem_value_clear snd_ctl_elem_value_clear_dylibloader_wrapper_asound
#define snd_ctl_elem_value_copy snd_ctl_elem_value_copy_dylibloader_wrapper_asound
#define snd_ctl_elem_value_compare snd_ctl_elem_value_compare_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_id snd_ctl_elem_value_get_id_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_numid snd_ctl_elem_value_get_numid_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_interface snd_ctl_elem_value_get_interface_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_device snd_ctl_elem_value_get_device_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_subdevice snd_ctl_elem_value_get_subdevice_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_name snd_ctl_elem_value_get_name_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_index snd_ctl_elem_value_get_index_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_id snd_ctl_elem_value_set_id_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_numid snd_ctl_elem_value_set_numid_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_interface snd_ctl_elem_value_set_interface_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_device snd_ctl_elem_value_set_device_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_subdevice snd_ctl_elem_value_set_subdevice_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_name snd_ctl_elem_value_set_name_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_index snd_ctl_elem_value_set_index_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_boolean snd_ctl_elem_value_get_boolean_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_integer snd_ctl_elem_value_get_integer_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_integer64 snd_ctl_elem_value_get_integer64_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_enumerated snd_ctl_elem_value_get_enumerated_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_byte snd_ctl_elem_value_get_byte_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_boolean snd_ctl_elem_value_set_boolean_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_integer snd_ctl_elem_value_set_integer_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_integer64 snd_ctl_elem_value_set_integer64_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_enumerated snd_ctl_elem_value_set_enumerated_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_byte snd_ctl_elem_value_set_byte_dylibloader_wrapper_asound
#define snd_ctl_elem_set_bytes snd_ctl_elem_set_bytes_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_bytes snd_ctl_elem_value_get_bytes_dylibloader_wrapper_asound
#define snd_ctl_elem_value_get_iec958 snd_ctl_elem_value_get_iec958_dylibloader_wrapper_asound
#define snd_ctl_elem_value_set_iec958 snd_ctl_elem_value_set_iec958_dylibloader_wrapper_asound
#define snd_tlv_parse_dB_info snd_tlv_parse_dB_info_dylibloader_wrapper_asound
#define snd_tlv_get_dB_range snd_tlv_get_dB_range_dylibloader_wrapper_asound
#define snd_tlv_convert_to_dB snd_tlv_convert_to_dB_dylibloader_wrapper_asound
#define snd_tlv_convert_from_dB snd_tlv_convert_from_dB_dylibloader_wrapper_asound
#define snd_ctl_get_dB_range snd_ctl_get_dB_range_dylibloader_wrapper_asound
#define snd_ctl_convert_to_dB snd_ctl_convert_to_dB_dylibloader_wrapper_asound
#define snd_ctl_convert_from_dB snd_ctl_convert_from_dB_dylibloader_wrapper_asound
#define snd_hctl_compare_fast snd_hctl_compare_fast_dylibloader_wrapper_asound
#define snd_hctl_open snd_hctl_open_dylibloader_wrapper_asound
#define snd_hctl_open_ctl snd_hctl_open_ctl_dylibloader_wrapper_asound
#define snd_hctl_close snd_hctl_close_dylibloader_wrapper_asound
#define snd_hctl_nonblock snd_hctl_nonblock_dylibloader_wrapper_asound
#define snd_hctl_poll_descriptors_count snd_hctl_poll_descriptors_count_dylibloader_wrapper_asound
#define snd_hctl_poll_descriptors snd_hctl_poll_descriptors_dylibloader_wrapper_asound
#define snd_hctl_poll_descriptors_revents snd_hctl_poll_descriptors_revents_dylibloader_wrapper_asound
#define snd_hctl_get_count snd_hctl_get_count_dylibloader_wrapper_asound
#define snd_hctl_set_compare snd_hctl_set_compare_dylibloader_wrapper_asound
#define snd_hctl_first_elem snd_hctl_first_elem_dylibloader_wrapper_asound
#define snd_hctl_last_elem snd_hctl_last_elem_dylibloader_wrapper_asound
#define snd_hctl_find_elem snd_hctl_find_elem_dylibloader_wrapper_asound
#define snd_hctl_set_callback snd_hctl_set_callback_dylibloader_wrapper_asound
#define snd_hctl_set_callback_private snd_hctl_set_callback_private_dylibloader_wrapper_asound
#define snd_hctl_get_callback_private snd_hctl_get_callback_private_dylibloader_wrapper_asound
#define snd_hctl_load snd_hctl_load_dylibloader_wrapper_asound
#define snd_hctl_free snd_hctl_free_dylibloader_wrapper_asound
#define snd_hctl_handle_events snd_hctl_handle_events_dylibloader_wrapper_asound
#define snd_hctl_name snd_hctl_name_dylibloader_wrapper_asound
#define snd_hctl_wait snd_hctl_wait_dylibloader_wrapper_asound
#define snd_hctl_ctl snd_hctl_ctl_dylibloader_wrapper_asound
#define snd_hctl_elem_next snd_hctl_elem_next_dylibloader_wrapper_asound
#define snd_hctl_elem_prev snd_hctl_elem_prev_dylibloader_wrapper_asound
#define snd_hctl_elem_info snd_hctl_elem_info_dylibloader_wrapper_asound
#define snd_hctl_elem_read snd_hctl_elem_read_dylibloader_wrapper_asound
#define snd_hctl_elem_write snd_hctl_elem_write_dylibloader_wrapper_asound
#define snd_hctl_elem_tlv_read snd_hctl_elem_tlv_read_dylibloader_wrapper_asound
#define snd_hctl_elem_tlv_write snd_hctl_elem_tlv_write_dylibloader_wrapper_asound
#define snd_hctl_elem_tlv_command snd_hctl_elem_tlv_command_dylibloader_wrapper_asound
#define snd_hctl_elem_get_hctl snd_hctl_elem_get_hctl_dylibloader_wrapper_asound
#define snd_hctl_elem_get_id snd_hctl_elem_get_id_dylibloader_wrapper_asound
#define snd_hctl_elem_get_numid snd_hctl_elem_get_numid_dylibloader_wrapper_asound
#define snd_hctl_elem_get_interface snd_hctl_elem_get_interface_dylibloader_wrapper_asound
#define snd_hctl_elem_get_device snd_hctl_elem_get_device_dylibloader_wrapper_asound
#define snd_hctl_elem_get_subdevice snd_hctl_elem_get_subdevice_dylibloader_wrapper_asound
#define snd_hctl_elem_get_name snd_hctl_elem_get_name_dylibloader_wrapper_asound
#define snd_hctl_elem_get_index snd_hctl_elem_get_index_dylibloader_wrapper_asound
#define snd_hctl_elem_set_callback snd_hctl_elem_set_callback_dylibloader_wrapper_asound
#define snd_hctl_elem_get_callback_private snd_hctl_elem_get_callback_private_dylibloader_wrapper_asound
#define snd_hctl_elem_set_callback_private snd_hctl_elem_set_callback_private_dylibloader_wrapper_asound
#define snd_sctl_build snd_sctl_build_dylibloader_wrapper_asound
#define snd_sctl_free snd_sctl_free_dylibloader_wrapper_asound
#define snd_sctl_install snd_sctl_install_dylibloader_wrapper_asound
#define snd_sctl_remove snd_sctl_remove_dylibloader_wrapper_asound
#define snd_mixer_open snd_mixer_open_dylibloader_wrapper_asound
#define snd_mixer_close snd_mixer_close_dylibloader_wrapper_asound
#define snd_mixer_first_elem snd_mixer_first_elem_dylibloader_wrapper_asound
#define snd_mixer_last_elem snd_mixer_last_elem_dylibloader_wrapper_asound
#define snd_mixer_handle_events snd_mixer_handle_events_dylibloader_wrapper_asound
#define snd_mixer_attach snd_mixer_attach_dylibloader_wrapper_asound
#define snd_mixer_attach_hctl snd_mixer_attach_hctl_dylibloader_wrapper_asound
#define snd_mixer_detach snd_mixer_detach_dylibloader_wrapper_asound
#define snd_mixer_detach_hctl snd_mixer_detach_hctl_dylibloader_wrapper_asound
#define snd_mixer_get_hctl snd_mixer_get_hctl_dylibloader_wrapper_asound
#define snd_mixer_poll_descriptors_count snd_mixer_poll_descriptors_count_dylibloader_wrapper_asound
#define snd_mixer_poll_descriptors snd_mixer_poll_descriptors_dylibloader_wrapper_asound
#define snd_mixer_poll_descriptors_revents snd_mixer_poll_descriptors_revents_dylibloader_wrapper_asound
#define snd_mixer_load snd_mixer_load_dylibloader_wrapper_asound
#define snd_mixer_free snd_mixer_free_dylibloader_wrapper_asound
#define snd_mixer_wait snd_mixer_wait_dylibloader_wrapper_asound
#define snd_mixer_set_compare snd_mixer_set_compare_dylibloader_wrapper_asound
#define snd_mixer_set_callback snd_mixer_set_callback_dylibloader_wrapper_asound
#define snd_mixer_get_callback_private snd_mixer_get_callback_private_dylibloader_wrapper_asound
#define snd_mixer_set_callback_private snd_mixer_set_callback_private_dylibloader_wrapper_asound
#define snd_mixer_get_count snd_mixer_get_count_dylibloader_wrapper_asound
#define snd_mixer_class_unregister snd_mixer_class_unregister_dylibloader_wrapper_asound
#define snd_mixer_elem_next snd_mixer_elem_next_dylibloader_wrapper_asound
#define snd_mixer_elem_prev snd_mixer_elem_prev_dylibloader_wrapper_asound
#define snd_mixer_elem_set_callback snd_mixer_elem_set_callback_dylibloader_wrapper_asound
#define snd_mixer_elem_get_callback_private snd_mixer_elem_get_callback_private_dylibloader_wrapper_asound
#define snd_mixer_elem_set_callback_private snd_mixer_elem_set_callback_private_dylibloader_wrapper_asound
#define snd_mixer_elem_get_type snd_mixer_elem_get_type_dylibloader_wrapper_asound
#define snd_mixer_class_register snd_mixer_class_register_dylibloader_wrapper_asound
#define snd_mixer_elem_new snd_mixer_elem_new_dylibloader_wrapper_asound
#define snd_mixer_elem_add snd_mixer_elem_add_dylibloader_wrapper_asound
#define snd_mixer_elem_remove snd_mixer_elem_remove_dylibloader_wrapper_asound
#define snd_mixer_elem_free snd_mixer_elem_free_dylibloader_wrapper_asound
#define snd_mixer_elem_info snd_mixer_elem_info_dylibloader_wrapper_asound
#define snd_mixer_elem_value snd_mixer_elem_value_dylibloader_wrapper_asound
#define snd_mixer_elem_attach snd_mixer_elem_attach_dylibloader_wrapper_asound
#define snd_mixer_elem_detach snd_mixer_elem_detach_dylibloader_wrapper_asound
#define snd_mixer_elem_empty snd_mixer_elem_empty_dylibloader_wrapper_asound
#define snd_mixer_elem_get_private snd_mixer_elem_get_private_dylibloader_wrapper_asound
#define snd_mixer_class_sizeof snd_mixer_class_sizeof_dylibloader_wrapper_asound
#define snd_mixer_class_malloc snd_mixer_class_malloc_dylibloader_wrapper_asound
#define snd_mixer_class_free snd_mixer_class_free_dylibloader_wrapper_asound
#define snd_mixer_class_copy snd_mixer_class_copy_dylibloader_wrapper_asound
#define snd_mixer_class_get_mixer snd_mixer_class_get_mixer_dylibloader_wrapper_asound
#define snd_mixer_class_get_event snd_mixer_class_get_event_dylibloader_wrapper_asound
#define snd_mixer_class_get_private snd_mixer_class_get_private_dylibloader_wrapper_asound
#define snd_mixer_class_get_compare snd_mixer_class_get_compare_dylibloader_wrapper_asound
#define snd_mixer_class_set_event snd_mixer_class_set_event_dylibloader_wrapper_asound
#define snd_mixer_class_set_private snd_mixer_class_set_private_dylibloader_wrapper_asound
#define snd_mixer_class_set_private_free snd_mixer_class_set_private_free_dylibloader_wrapper_asound
#define snd_mixer_class_set_compare snd_mixer_class_set_compare_dylibloader_wrapper_asound
#define snd_mixer_selem_channel_name snd_mixer_selem_channel_name_dylibloader_wrapper_asound
#define snd_mixer_selem_register snd_mixer_selem_register_dylibloader_wrapper_asound
#define snd_mixer_selem_get_id snd_mixer_selem_get_id_dylibloader_wrapper_asound
#define snd_mixer_selem_get_name snd_mixer_selem_get_name_dylibloader_wrapper_asound
#define snd_mixer_selem_get_index snd_mixer_selem_get_index_dylibloader_wrapper_asound
#define snd_mixer_find_selem snd_mixer_find_selem_dylibloader_wrapper_asound
#define snd_mixer_selem_is_active snd_mixer_selem_is_active_dylibloader_wrapper_asound
#define snd_mixer_selem_is_playback_mono snd_mixer_selem_is_playback_mono_dylibloader_wrapper_asound
#define snd_mixer_selem_has_playback_channel snd_mixer_selem_has_playback_channel_dylibloader_wrapper_asound
#define snd_mixer_selem_is_capture_mono snd_mixer_selem_is_capture_mono_dylibloader_wrapper_asound
#define snd_mixer_selem_has_capture_channel snd_mixer_selem_has_capture_channel_dylibloader_wrapper_asound
#define snd_mixer_selem_get_capture_group snd_mixer_selem_get_capture_group_dylibloader_wrapper_asound
#define snd_mixer_selem_has_common_volume snd_mixer_selem_has_common_volume_dylibloader_wrapper_asound
#define snd_mixer_selem_has_playback_volume snd_mixer_selem_has_playback_volume_dylibloader_wrapper_asound
#define snd_mixer_selem_has_playback_volume_joined snd_mixer_selem_has_playback_volume_joined_dylibloader_wrapper_asound
#define snd_mixer_selem_has_capture_volume snd_mixer_selem_has_capture_volume_dylibloader_wrapper_asound
#define snd_mixer_selem_has_capture_volume_joined snd_mixer_selem_has_capture_volume_joined_dylibloader_wrapper_asound
#define snd_mixer_selem_has_common_switch snd_mixer_selem_has_common_switch_dylibloader_wrapper_asound
#define snd_mixer_selem_has_playback_switch snd_mixer_selem_has_playback_switch_dylibloader_wrapper_asound
#define snd_mixer_selem_has_playback_switch_joined snd_mixer_selem_has_playback_switch_joined_dylibloader_wrapper_asound
#define snd_mixer_selem_has_capture_switch snd_mixer_selem_has_capture_switch_dylibloader_wrapper_asound
#define snd_mixer_selem_has_capture_switch_joined snd_mixer_selem_has_capture_switch_joined_dylibloader_wrapper_asound
#define snd_mixer_selem_has_capture_switch_exclusive snd_mixer_selem_has_capture_switch_exclusive_dylibloader_wrapper_asound
#define snd_mixer_selem_ask_playback_vol_dB snd_mixer_selem_ask_playback_vol_dB_dylibloader_wrapper_asound
#define snd_mixer_selem_ask_capture_vol_dB snd_mixer_selem_ask_capture_vol_dB_dylibloader_wrapper_asound
#define snd_mixer_selem_ask_playback_dB_vol snd_mixer_selem_ask_playback_dB_vol_dylibloader_wrapper_asound
#define snd_mixer_selem_ask_capture_dB_vol snd_mixer_selem_ask_capture_dB_vol_dylibloader_wrapper_asound
#define snd_mixer_selem_get_playback_volume snd_mixer_selem_get_playback_volume_dylibloader_wrapper_asound
#define snd_mixer_selem_get_capture_volume snd_mixer_selem_get_capture_volume_dylibloader_wrapper_asound
#define snd_mixer_selem_get_playback_dB snd_mixer_selem_get_playback_dB_dylibloader_wrapper_asound
#define snd_mixer_selem_get_capture_dB snd_mixer_selem_get_capture_dB_dylibloader_wrapper_asound
#define snd_mixer_selem_get_playback_switch snd_mixer_selem_get_playback_switch_dylibloader_wrapper_asound
#define snd_mixer_selem_get_capture_switch snd_mixer_selem_get_capture_switch_dylibloader_wrapper_asound
#define snd_mixer_selem_set_playback_volume snd_mixer_selem_set_playback_volume_dylibloader_wrapper_asound
#define snd_mixer_selem_set_capture_volume snd_mixer_selem_set_capture_volume_dylibloader_wrapper_asound
#define snd_mixer_selem_set_playback_dB snd_mixer_selem_set_playback_dB_dylibloader_wrapper_asound
#define snd_mixer_selem_set_capture_dB snd_mixer_selem_set_capture_dB_dylibloader_wrapper_asound
#define snd_mixer_selem_set_playback_volume_all snd_mixer_selem_set_playback_volume_all_dylibloader_wrapper_asound
#define snd_mixer_selem_set_capture_volume_all snd_mixer_selem_set_capture_volume_all_dylibloader_wrapper_asound
#define snd_mixer_selem_set_playback_dB_all snd_mixer_selem_set_playback_dB_all_dylibloader_wrapper_asound
#define snd_mixer_selem_set_capture_dB_all snd_mixer_selem_set_capture_dB_all_dylibloader_wrapper_asound
#define snd_mixer_selem_set_playback_switch snd_mixer_selem_set_playback_switch_dylibloader_wrapper_asound
#define snd_mixer_selem_set_capture_switch snd_mixer_selem_set_capture_switch_dylibloader_wrapper_asound
#define snd_mixer_selem_set_playback_switch_all snd_mixer_selem_set_playback_switch_all_dylibloader_wrapper_asound
#define snd_mixer_selem_set_capture_switch_all snd_mixer_selem_set_capture_switch_all_dylibloader_wrapper_asound
#define snd_mixer_selem_get_playback_volume_range snd_mixer_selem_get_playback_volume_range_dylibloader_wrapper_asound
#define snd_mixer_selem_get_playback_dB_range snd_mixer_selem_get_playback_dB_range_dylibloader_wrapper_asound
#define snd_mixer_selem_set_playback_volume_range snd_mixer_selem_set_playback_volume_range_dylibloader_wrapper_asound
#define snd_mixer_selem_get_capture_volume_range snd_mixer_selem_get_capture_volume_range_dylibloader_wrapper_asound
#define snd_mixer_selem_get_capture_dB_range snd_mixer_selem_get_capture_dB_range_dylibloader_wrapper_asound
#define snd_mixer_selem_set_capture_volume_range snd_mixer_selem_set_capture_volume_range_dylibloader_wrapper_asound
#define snd_mixer_selem_is_enumerated snd_mixer_selem_is_enumerated_dylibloader_wrapper_asound
#define snd_mixer_selem_is_enum_playback snd_mixer_selem_is_enum_playback_dylibloader_wrapper_asound
#define snd_mixer_selem_is_enum_capture snd_mixer_selem_is_enum_capture_dylibloader_wrapper_asound
#define snd_mixer_selem_get_enum_items snd_mixer_selem_get_enum_items_dylibloader_wrapper_asound
#define snd_mixer_selem_get_enum_item_name snd_mixer_selem_get_enum_item_name_dylibloader_wrapper_asound
#define snd_mixer_selem_get_enum_item snd_mixer_selem_get_enum_item_dylibloader_wrapper_asound
#define snd_mixer_selem_set_enum_item snd_mixer_selem_set_enum_item_dylibloader_wrapper_asound
#define snd_mixer_selem_id_sizeof snd_mixer_selem_id_sizeof_dylibloader_wrapper_asound
#define snd_mixer_selem_id_malloc snd_mixer_selem_id_malloc_dylibloader_wrapper_asound
#define snd_mixer_selem_id_free snd_mixer_selem_id_free_dylibloader_wrapper_asound
#define snd_mixer_selem_id_copy snd_mixer_selem_id_copy_dylibloader_wrapper_asound
#define snd_mixer_selem_id_get_name snd_mixer_selem_id_get_name_dylibloader_wrapper_asound
#define snd_mixer_selem_id_get_index snd_mixer_selem_id_get_index_dylibloader_wrapper_asound
#define snd_mixer_selem_id_set_name snd_mixer_selem_id_set_name_dylibloader_wrapper_asound
#define snd_mixer_selem_id_set_index snd_mixer_selem_id_set_index_dylibloader_wrapper_asound
#define snd_seq_open snd_seq_open_dylibloader_wrapper_asound
#define snd_seq_open_lconf snd_seq_open_lconf_dylibloader_wrapper_asound
#define snd_seq_name snd_seq_name_dylibloader_wrapper_asound
#define snd_seq_type snd_seq_type_dylibloader_wrapper_asound
#define snd_seq_close snd_seq_close_dylibloader_wrapper_asound
#define snd_seq_poll_descriptors_count snd_seq_poll_descriptors_count_dylibloader_wrapper_asound
#define snd_seq_poll_descriptors snd_seq_poll_descriptors_dylibloader_wrapper_asound
#define snd_seq_poll_descriptors_revents snd_seq_poll_descriptors_revents_dylibloader_wrapper_asound
#define snd_seq_nonblock snd_seq_nonblock_dylibloader_wrapper_asound
#define snd_seq_client_id snd_seq_client_id_dylibloader_wrapper_asound
#define snd_seq_get_output_buffer_size snd_seq_get_output_buffer_size_dylibloader_wrapper_asound
#define snd_seq_get_input_buffer_size snd_seq_get_input_buffer_size_dylibloader_wrapper_asound
#define snd_seq_set_output_buffer_size snd_seq_set_output_buffer_size_dylibloader_wrapper_asound
#define snd_seq_set_input_buffer_size snd_seq_set_input_buffer_size_dylibloader_wrapper_asound
#define snd_seq_system_info_sizeof snd_seq_system_info_sizeof_dylibloader_wrapper_asound
#define snd_seq_system_info_malloc snd_seq_system_info_malloc_dylibloader_wrapper_asound
#define snd_seq_system_info_free snd_seq_system_info_free_dylibloader_wrapper_asound
#define snd_seq_system_info_copy snd_seq_system_info_copy_dylibloader_wrapper_asound
#define snd_seq_system_info_get_queues snd_seq_system_info_get_queues_dylibloader_wrapper_asound
#define snd_seq_system_info_get_clients snd_seq_system_info_get_clients_dylibloader_wrapper_asound
#define snd_seq_system_info_get_ports snd_seq_system_info_get_ports_dylibloader_wrapper_asound
#define snd_seq_system_info_get_channels snd_seq_system_info_get_channels_dylibloader_wrapper_asound
#define snd_seq_system_info_get_cur_clients snd_seq_system_info_get_cur_clients_dylibloader_wrapper_asound
#define snd_seq_system_info_get_cur_queues snd_seq_system_info_get_cur_queues_dylibloader_wrapper_asound
#define snd_seq_system_info snd_seq_system_info_dylibloader_wrapper_asound
#define snd_seq_client_info_sizeof snd_seq_client_info_sizeof_dylibloader_wrapper_asound
#define snd_seq_client_info_malloc snd_seq_client_info_malloc_dylibloader_wrapper_asound
#define snd_seq_client_info_free snd_seq_client_info_free_dylibloader_wrapper_asound
#define snd_seq_client_info_copy snd_seq_client_info_copy_dylibloader_wrapper_asound
#define snd_seq_client_info_get_client snd_seq_client_info_get_client_dylibloader_wrapper_asound
#define snd_seq_client_info_get_type snd_seq_client_info_get_type_dylibloader_wrapper_asound
#define snd_seq_client_info_get_name snd_seq_client_info_get_name_dylibloader_wrapper_asound
#define snd_seq_client_info_get_broadcast_filter snd_seq_client_info_get_broadcast_filter_dylibloader_wrapper_asound
#define snd_seq_client_info_get_error_bounce snd_seq_client_info_get_error_bounce_dylibloader_wrapper_asound
#define snd_seq_client_info_get_card snd_seq_client_info_get_card_dylibloader_wrapper_asound
#define snd_seq_client_info_get_pid snd_seq_client_info_get_pid_dylibloader_wrapper_asound
#define snd_seq_client_info_get_event_filter snd_seq_client_info_get_event_filter_dylibloader_wrapper_asound
#define snd_seq_client_info_get_num_ports snd_seq_client_info_get_num_ports_dylibloader_wrapper_asound
#define snd_seq_client_info_get_event_lost snd_seq_client_info_get_event_lost_dylibloader_wrapper_asound
#define snd_seq_client_info_set_client snd_seq_client_info_set_client_dylibloader_wrapper_asound
#define snd_seq_client_info_set_name snd_seq_client_info_set_name_dylibloader_wrapper_asound
#define snd_seq_client_info_set_broadcast_filter snd_seq_client_info_set_broadcast_filter_dylibloader_wrapper_asound
#define snd_seq_client_info_set_error_bounce snd_seq_client_info_set_error_bounce_dylibloader_wrapper_asound
#define snd_seq_client_info_set_event_filter snd_seq_client_info_set_event_filter_dylibloader_wrapper_asound
#define snd_seq_client_info_event_filter_clear snd_seq_client_info_event_filter_clear_dylibloader_wrapper_asound
#define snd_seq_client_info_event_filter_add snd_seq_client_info_event_filter_add_dylibloader_wrapper_asound
#define snd_seq_client_info_event_filter_del snd_seq_client_info_event_filter_del_dylibloader_wrapper_asound
#define snd_seq_client_info_event_filter_check snd_seq_client_info_event_filter_check_dylibloader_wrapper_asound
#define snd_seq_get_client_info snd_seq_get_client_info_dylibloader_wrapper_asound
#define snd_seq_get_any_client_info snd_seq_get_any_client_info_dylibloader_wrapper_asound
#define snd_seq_set_client_info snd_seq_set_client_info_dylibloader_wrapper_asound
#define snd_seq_query_next_client snd_seq_query_next_client_dylibloader_wrapper_asound
#define snd_seq_client_pool_sizeof snd_seq_client_pool_sizeof_dylibloader_wrapper_asound
#define snd_seq_client_pool_malloc snd_seq_client_pool_malloc_dylibloader_wrapper_asound
#define snd_seq_client_pool_free snd_seq_client_pool_free_dylibloader_wrapper_asound
#define snd_seq_client_pool_copy snd_seq_client_pool_copy_dylibloader_wrapper_asound
#define snd_seq_client_pool_get_client snd_seq_client_pool_get_client_dylibloader_wrapper_asound
#define snd_seq_client_pool_get_output_pool snd_seq_client_pool_get_output_pool_dylibloader_wrapper_asound
#define snd_seq_client_pool_get_input_pool snd_seq_client_pool_get_input_pool_dylibloader_wrapper_asound
#define snd_seq_client_pool_get_output_room snd_seq_client_pool_get_output_room_dylibloader_wrapper_asound
#define snd_seq_client_pool_get_output_free snd_seq_client_pool_get_output_free_dylibloader_wrapper_asound
#define snd_seq_client_pool_get_input_free snd_seq_client_pool_get_input_free_dylibloader_wrapper_asound
#define snd_seq_client_pool_set_output_pool snd_seq_client_pool_set_output_pool_dylibloader_wrapper_asound
#define snd_seq_client_pool_set_input_pool snd_seq_client_pool_set_input_pool_dylibloader_wrapper_asound
#define snd_seq_client_pool_set_output_room snd_seq_client_pool_set_output_room_dylibloader_wrapper_asound
#define snd_seq_get_client_pool snd_seq_get_client_pool_dylibloader_wrapper_asound
#define snd_seq_set_client_pool snd_seq_set_client_pool_dylibloader_wrapper_asound
#define snd_seq_port_info_sizeof snd_seq_port_info_sizeof_dylibloader_wrapper_asound
#define snd_seq_port_info_malloc snd_seq_port_info_malloc_dylibloader_wrapper_asound
#define snd_seq_port_info_free snd_seq_port_info_free_dylibloader_wrapper_asound
#define snd_seq_port_info_copy snd_seq_port_info_copy_dylibloader_wrapper_asound
#define snd_seq_port_info_get_client snd_seq_port_info_get_client_dylibloader_wrapper_asound
#define snd_seq_port_info_get_port snd_seq_port_info_get_port_dylibloader_wrapper_asound
#define snd_seq_port_info_get_addr snd_seq_port_info_get_addr_dylibloader_wrapper_asound
#define snd_seq_port_info_get_name snd_seq_port_info_get_name_dylibloader_wrapper_asound
#define snd_seq_port_info_get_capability snd_seq_port_info_get_capability_dylibloader_wrapper_asound
#define snd_seq_port_info_get_type snd_seq_port_info_get_type_dylibloader_wrapper_asound
#define snd_seq_port_info_get_midi_channels snd_seq_port_info_get_midi_channels_dylibloader_wrapper_asound
#define snd_seq_port_info_get_midi_voices snd_seq_port_info_get_midi_voices_dylibloader_wrapper_asound
#define snd_seq_port_info_get_synth_voices snd_seq_port_info_get_synth_voices_dylibloader_wrapper_asound
#define snd_seq_port_info_get_read_use snd_seq_port_info_get_read_use_dylibloader_wrapper_asound
#define snd_seq_port_info_get_write_use snd_seq_port_info_get_write_use_dylibloader_wrapper_asound
#define snd_seq_port_info_get_port_specified snd_seq_port_info_get_port_specified_dylibloader_wrapper_asound
#define snd_seq_port_info_get_timestamping snd_seq_port_info_get_timestamping_dylibloader_wrapper_asound
#define snd_seq_port_info_get_timestamp_real snd_seq_port_info_get_timestamp_real_dylibloader_wrapper_asound
#define snd_seq_port_info_get_timestamp_queue snd_seq_port_info_get_timestamp_queue_dylibloader_wrapper_asound
#define snd_seq_port_info_set_client snd_seq_port_info_set_client_dylibloader_wrapper_asound
#define snd_seq_port_info_set_port snd_seq_port_info_set_port_dylibloader_wrapper_asound
#define snd_seq_port_info_set_addr snd_seq_port_info_set_addr_dylibloader_wrapper_asound
#define snd_seq_port_info_set_name snd_seq_port_info_set_name_dylibloader_wrapper_asound
#define snd_seq_port_info_set_capability snd_seq_port_info_set_capability_dylibloader_wrapper_asound
#define snd_seq_port_info_set_type snd_seq_port_info_set_type_dylibloader_wrapper_asound
#define snd_seq_port_info_set_midi_channels snd_seq_port_info_set_midi_channels_dylibloader_wrapper_asound
#define snd_seq_port_info_set_midi_voices snd_seq_port_info_set_midi_voices_dylibloader_wrapper_asound
#define snd_seq_port_info_set_synth_voices snd_seq_port_info_set_synth_voices_dylibloader_wrapper_asound
#define snd_seq_port_info_set_port_specified snd_seq_port_info_set_port_specified_dylibloader_wrapper_asound
#define snd_seq_port_info_set_timestamping snd_seq_port_info_set_timestamping_dylibloader_wrapper_asound
#define snd_seq_port_info_set_timestamp_real snd_seq_port_info_set_timestamp_real_dylibloader_wrapper_asound
#define snd_seq_port_info_set_timestamp_queue snd_seq_port_info_set_timestamp_queue_dylibloader_wrapper_asound
#define snd_seq_create_port snd_seq_create_port_dylibloader_wrapper_asound
#define snd_seq_delete_port snd_seq_delete_port_dylibloader_wrapper_asound
#define snd_seq_get_port_info snd_seq_get_port_info_dylibloader_wrapper_asound
#define snd_seq_get_any_port_info snd_seq_get_any_port_info_dylibloader_wrapper_asound
#define snd_seq_set_port_info snd_seq_set_port_info_dylibloader_wrapper_asound
#define snd_seq_query_next_port snd_seq_query_next_port_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_sizeof snd_seq_port_subscribe_sizeof_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_malloc snd_seq_port_subscribe_malloc_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_free snd_seq_port_subscribe_free_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_copy snd_seq_port_subscribe_copy_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_get_sender snd_seq_port_subscribe_get_sender_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_get_dest snd_seq_port_subscribe_get_dest_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_get_queue snd_seq_port_subscribe_get_queue_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_get_exclusive snd_seq_port_subscribe_get_exclusive_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_get_time_update snd_seq_port_subscribe_get_time_update_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_get_time_real snd_seq_port_subscribe_get_time_real_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_set_sender snd_seq_port_subscribe_set_sender_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_set_dest snd_seq_port_subscribe_set_dest_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_set_queue snd_seq_port_subscribe_set_queue_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_set_exclusive snd_seq_port_subscribe_set_exclusive_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_set_time_update snd_seq_port_subscribe_set_time_update_dylibloader_wrapper_asound
#define snd_seq_port_subscribe_set_time_real snd_seq_port_subscribe_set_time_real_dylibloader_wrapper_asound
#define snd_seq_get_port_subscription snd_seq_get_port_subscription_dylibloader_wrapper_asound
#define snd_seq_subscribe_port snd_seq_subscribe_port_dylibloader_wrapper_asound
#define snd_seq_unsubscribe_port snd_seq_unsubscribe_port_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_sizeof snd_seq_query_subscribe_sizeof_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_malloc snd_seq_query_subscribe_malloc_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_free snd_seq_query_subscribe_free_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_copy snd_seq_query_subscribe_copy_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_get_client snd_seq_query_subscribe_get_client_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_get_port snd_seq_query_subscribe_get_port_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_get_root snd_seq_query_subscribe_get_root_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_get_type snd_seq_query_subscribe_get_type_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_get_index snd_seq_query_subscribe_get_index_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_get_num_subs snd_seq_query_subscribe_get_num_subs_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_get_addr snd_seq_query_subscribe_get_addr_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_get_queue snd_seq_query_subscribe_get_queue_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_get_exclusive snd_seq_query_subscribe_get_exclusive_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_get_time_update snd_seq_query_subscribe_get_time_update_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_get_time_real snd_seq_query_subscribe_get_time_real_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_set_client snd_seq_query_subscribe_set_client_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_set_port snd_seq_query_subscribe_set_port_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_set_root snd_seq_query_subscribe_set_root_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_set_type snd_seq_query_subscribe_set_type_dylibloader_wrapper_asound
#define snd_seq_query_subscribe_set_index snd_seq_query_subscribe_set_index_dylibloader_wrapper_asound
#define snd_seq_query_port_subscribers snd_seq_query_port_subscribers_dylibloader_wrapper_asound
#define snd_seq_queue_info_sizeof snd_seq_queue_info_sizeof_dylibloader_wrapper_asound
#define snd_seq_queue_info_malloc snd_seq_queue_info_malloc_dylibloader_wrapper_asound
#define snd_seq_queue_info_free snd_seq_queue_info_free_dylibloader_wrapper_asound
#define snd_seq_queue_info_copy snd_seq_queue_info_copy_dylibloader_wrapper_asound
#define snd_seq_queue_info_get_queue snd_seq_queue_info_get_queue_dylibloader_wrapper_asound
#define snd_seq_queue_info_get_name snd_seq_queue_info_get_name_dylibloader_wrapper_asound
#define snd_seq_queue_info_get_owner snd_seq_queue_info_get_owner_dylibloader_wrapper_asound
#define snd_seq_queue_info_get_locked snd_seq_queue_info_get_locked_dylibloader_wrapper_asound
#define snd_seq_queue_info_get_flags snd_seq_queue_info_get_flags_dylibloader_wrapper_asound
#define snd_seq_queue_info_set_name snd_seq_queue_info_set_name_dylibloader_wrapper_asound
#define snd_seq_queue_info_set_owner snd_seq_queue_info_set_owner_dylibloader_wrapper_asound
#define snd_seq_queue_info_set_locked snd_seq_queue_info_set_locked_dylibloader_wrapper_asound
#define snd_seq_queue_info_set_flags snd_seq_queue_info_set_flags_dylibloader_wrapper_asound
#define snd_seq_create_queue snd_seq_create_queue_dylibloader_wrapper_asound
#define snd_seq_alloc_named_queue snd_seq_alloc_named_queue_dylibloader_wrapper_asound
#define snd_seq_alloc_queue snd_seq_alloc_queue_dylibloader_wrapper_asound
#define snd_seq_free_queue snd_seq_free_queue_dylibloader_wrapper_asound
#define snd_seq_get_queue_info snd_seq_get_queue_info_dylibloader_wrapper_asound
#define snd_seq_set_queue_info snd_seq_set_queue_info_dylibloader_wrapper_asound
#define snd_seq_query_named_queue snd_seq_query_named_queue_dylibloader_wrapper_asound
#define snd_seq_get_queue_usage snd_seq_get_queue_usage_dylibloader_wrapper_asound
#define snd_seq_set_queue_usage snd_seq_set_queue_usage_dylibloader_wrapper_asound
#define snd_seq_queue_status_sizeof snd_seq_queue_status_sizeof_dylibloader_wrapper_asound
#define snd_seq_queue_status_malloc snd_seq_queue_status_malloc_dylibloader_wrapper_asound
#define snd_seq_queue_status_free snd_seq_queue_status_free_dylibloader_wrapper_asound
#define snd_seq_queue_status_copy snd_seq_queue_status_copy_dylibloader_wrapper_asound
#define snd_seq_queue_status_get_queue snd_seq_queue_status_get_queue_dylibloader_wrapper_asound
#define snd_seq_queue_status_get_events snd_seq_queue_status_get_events_dylibloader_wrapper_asound
#define snd_seq_queue_status_get_tick_time snd_seq_queue_status_get_tick_time_dylibloader_wrapper_asound
#define snd_seq_queue_status_get_real_time snd_seq_queue_status_get_real_time_dylibloader_wrapper_asound
#define snd_seq_queue_status_get_status snd_seq_queue_status_get_status_dylibloader_wrapper_asound
#define snd_seq_get_queue_status snd_seq_get_queue_status_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_sizeof snd_seq_queue_tempo_sizeof_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_malloc snd_seq_queue_tempo_malloc_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_free snd_seq_queue_tempo_free_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_copy snd_seq_queue_tempo_copy_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_get_queue snd_seq_queue_tempo_get_queue_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_get_tempo snd_seq_queue_tempo_get_tempo_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_get_ppq snd_seq_queue_tempo_get_ppq_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_get_skew snd_seq_queue_tempo_get_skew_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_get_skew_base snd_seq_queue_tempo_get_skew_base_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_set_tempo snd_seq_queue_tempo_set_tempo_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_set_ppq snd_seq_queue_tempo_set_ppq_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_set_skew snd_seq_queue_tempo_set_skew_dylibloader_wrapper_asound
#define snd_seq_queue_tempo_set_skew_base snd_seq_queue_tempo_set_skew_base_dylibloader_wrapper_asound
#define snd_seq_get_queue_tempo snd_seq_get_queue_tempo_dylibloader_wrapper_asound
#define snd_seq_set_queue_tempo snd_seq_set_queue_tempo_dylibloader_wrapper_asound
#define snd_seq_queue_timer_sizeof snd_seq_queue_timer_sizeof_dylibloader_wrapper_asound
#define snd_seq_queue_timer_malloc snd_seq_queue_timer_malloc_dylibloader_wrapper_asound
#define snd_seq_queue_timer_free snd_seq_queue_timer_free_dylibloader_wrapper_asound
#define snd_seq_queue_timer_copy snd_seq_queue_timer_copy_dylibloader_wrapper_asound
#define snd_seq_queue_timer_get_queue snd_seq_queue_timer_get_queue_dylibloader_wrapper_asound
#define snd_seq_queue_timer_get_type snd_seq_queue_timer_get_type_dylibloader_wrapper_asound
#define snd_seq_queue_timer_get_id snd_seq_queue_timer_get_id_dylibloader_wrapper_asound
#define snd_seq_queue_timer_get_resolution snd_seq_queue_timer_get_resolution_dylibloader_wrapper_asound
#define snd_seq_queue_timer_set_type snd_seq_queue_timer_set_type_dylibloader_wrapper_asound
#define snd_seq_queue_timer_set_id snd_seq_queue_timer_set_id_dylibloader_wrapper_asound
#define snd_seq_queue_timer_set_resolution snd_seq_queue_timer_set_resolution_dylibloader_wrapper_asound
#define snd_seq_get_queue_timer snd_seq_get_queue_timer_dylibloader_wrapper_asound
#define snd_seq_set_queue_timer snd_seq_set_queue_timer_dylibloader_wrapper_asound
#define snd_seq_free_event snd_seq_free_event_dylibloader_wrapper_asound
#define snd_seq_event_length snd_seq_event_length_dylibloader_wrapper_asound
#define snd_seq_event_output snd_seq_event_output_dylibloader_wrapper_asound
#define snd_seq_event_output_buffer snd_seq_event_output_buffer_dylibloader_wrapper_asound
#define snd_seq_event_output_direct snd_seq_event_output_direct_dylibloader_wrapper_asound
#define snd_seq_event_input snd_seq_event_input_dylibloader_wrapper_asound
#define snd_seq_event_input_pending snd_seq_event_input_pending_dylibloader_wrapper_asound
#define snd_seq_drain_output snd_seq_drain_output_dylibloader_wrapper_asound
#define snd_seq_event_output_pending snd_seq_event_output_pending_dylibloader_wrapper_asound
#define snd_seq_extract_output snd_seq_extract_output_dylibloader_wrapper_asound
#define snd_seq_drop_output snd_seq_drop_output_dylibloader_wrapper_asound
#define snd_seq_drop_output_buffer snd_seq_drop_output_buffer_dylibloader_wrapper_asound
#define snd_seq_drop_input snd_seq_drop_input_dylibloader_wrapper_asound
#define snd_seq_drop_input_buffer snd_seq_drop_input_buffer_dylibloader_wrapper_asound
#define snd_seq_remove_events_sizeof snd_seq_remove_events_sizeof_dylibloader_wrapper_asound
#define snd_seq_remove_events_malloc snd_seq_remove_events_malloc_dylibloader_wrapper_asound
#define snd_seq_remove_events_free snd_seq_remove_events_free_dylibloader_wrapper_asound
#define snd_seq_remove_events_copy snd_seq_remove_events_copy_dylibloader_wrapper_asound
#define snd_seq_remove_events_get_condition snd_seq_remove_events_get_condition_dylibloader_wrapper_asound
#define snd_seq_remove_events_get_queue snd_seq_remove_events_get_queue_dylibloader_wrapper_asound
#define snd_seq_remove_events_get_time snd_seq_remove_events_get_time_dylibloader_wrapper_asound
#define snd_seq_remove_events_get_dest snd_seq_remove_events_get_dest_dylibloader_wrapper_asound
#define snd_seq_remove_events_get_channel snd_seq_remove_events_get_channel_dylibloader_wrapper_asound
#define snd_seq_remove_events_get_event_type snd_seq_remove_events_get_event_type_dylibloader_wrapper_asound
#define snd_seq_remove_events_get_tag snd_seq_remove_events_get_tag_dylibloader_wrapper_asound
#define snd_seq_remove_events_set_condition snd_seq_remove_events_set_condition_dylibloader_wrapper_asound
#define snd_seq_remove_events_set_queue snd_seq_remove_events_set_queue_dylibloader_wrapper_asound
#define snd_seq_remove_events_set_time snd_seq_remove_events_set_time_dylibloader_wrapper_asound
#define snd_seq_remove_events_set_dest snd_seq_remove_events_set_dest_dylibloader_wrapper_asound
#define snd_seq_remove_events_set_channel snd_seq_remove_events_set_channel_dylibloader_wrapper_asound
#define snd_seq_remove_events_set_event_type snd_seq_remove_events_set_event_type_dylibloader_wrapper_asound
#define snd_seq_remove_events_set_tag snd_seq_remove_events_set_tag_dylibloader_wrapper_asound
#define snd_seq_remove_events snd_seq_remove_events_dylibloader_wrapper_asound
#define snd_seq_set_bit snd_seq_set_bit_dylibloader_wrapper_asound
#define snd_seq_unset_bit snd_seq_unset_bit_dylibloader_wrapper_asound
#define snd_seq_change_bit snd_seq_change_bit_dylibloader_wrapper_asound
#define snd_seq_get_bit snd_seq_get_bit_dylibloader_wrapper_asound
#define snd_seq_control_queue snd_seq_control_queue_dylibloader_wrapper_asound
#define snd_seq_create_simple_port snd_seq_create_simple_port_dylibloader_wrapper_asound
#define snd_seq_delete_simple_port snd_seq_delete_simple_port_dylibloader_wrapper_asound
#define snd_seq_connect_from snd_seq_connect_from_dylibloader_wrapper_asound
#define snd_seq_connect_to snd_seq_connect_to_dylibloader_wrapper_asound
#define snd_seq_disconnect_from snd_seq_disconnect_from_dylibloader_wrapper_asound
#define snd_seq_disconnect_to snd_seq_disconnect_to_dylibloader_wrapper_asound
#define snd_seq_set_client_name snd_seq_set_client_name_dylibloader_wrapper_asound
#define snd_seq_set_client_event_filter snd_seq_set_client_event_filter_dylibloader_wrapper_asound
#define snd_seq_set_client_pool_output snd_seq_set_client_pool_output_dylibloader_wrapper_asound
#define snd_seq_set_client_pool_output_room snd_seq_set_client_pool_output_room_dylibloader_wrapper_asound
#define snd_seq_set_client_pool_input snd_seq_set_client_pool_input_dylibloader_wrapper_asound
#define snd_seq_sync_output_queue snd_seq_sync_output_queue_dylibloader_wrapper_asound
#define snd_seq_parse_address snd_seq_parse_address_dylibloader_wrapper_asound
#define snd_seq_reset_pool_output snd_seq_reset_pool_output_dylibloader_wrapper_asound
#define snd_seq_reset_pool_input snd_seq_reset_pool_input_dylibloader_wrapper_asound
#define snd_midi_event_new snd_midi_event_new_dylibloader_wrapper_asound
#define snd_midi_event_resize_buffer snd_midi_event_resize_buffer_dylibloader_wrapper_asound
#define snd_midi_event_free snd_midi_event_free_dylibloader_wrapper_asound
#define snd_midi_event_init snd_midi_event_init_dylibloader_wrapper_asound
#define snd_midi_event_reset_encode snd_midi_event_reset_encode_dylibloader_wrapper_asound
#define snd_midi_event_reset_decode snd_midi_event_reset_decode_dylibloader_wrapper_asound
#define snd_midi_event_no_status snd_midi_event_no_status_dylibloader_wrapper_asound
#define snd_midi_event_encode snd_midi_event_encode_dylibloader_wrapper_asound
#define snd_midi_event_encode_byte snd_midi_event_encode_byte_dylibloader_wrapper_asound
#define snd_midi_event_decode snd_midi_event_decode_dylibloader_wrapper_asound
extern const char* (*snd_asoundlib_version_dylibloader_wrapper_asound)( void);
extern void* (*snd_dlopen_dylibloader_wrapper_asound)(const char*, int);
extern void* (*snd_dlsym_dylibloader_wrapper_asound)( void*,const char*,const char*);
extern int (*snd_dlclose_dylibloader_wrapper_asound)( void*);
extern int (*snd_async_add_handler_dylibloader_wrapper_asound)( snd_async_handler_t**, int, snd_async_callback_t, void*);
extern int (*snd_async_del_handler_dylibloader_wrapper_asound)( snd_async_handler_t*);
extern int (*snd_async_handler_get_fd_dylibloader_wrapper_asound)( snd_async_handler_t*);
extern int (*snd_async_handler_get_signo_dylibloader_wrapper_asound)( snd_async_handler_t*);
extern void* (*snd_async_handler_get_callback_private_dylibloader_wrapper_asound)( snd_async_handler_t*);
extern struct snd_shm_area* (*snd_shm_area_create_dylibloader_wrapper_asound)( int, void*);
extern struct snd_shm_area* (*snd_shm_area_share_dylibloader_wrapper_asound)(struct snd_shm_area*);
extern int (*snd_shm_area_destroy_dylibloader_wrapper_asound)(struct snd_shm_area*);
extern int (*snd_user_file_dylibloader_wrapper_asound)(const char*, char**);
extern int (*snd_input_stdio_open_dylibloader_wrapper_asound)( snd_input_t**,const char*,const char*);
extern int (*snd_input_stdio_attach_dylibloader_wrapper_asound)( snd_input_t**, FILE*, int);
extern int (*snd_input_buffer_open_dylibloader_wrapper_asound)( snd_input_t**,const char*, ssize_t);
extern int (*snd_input_close_dylibloader_wrapper_asound)( snd_input_t*);
extern int (*snd_input_scanf_dylibloader_wrapper_asound)( snd_input_t*,const char*,...);
extern char* (*snd_input_gets_dylibloader_wrapper_asound)( snd_input_t*, char*, size_t);
extern int (*snd_input_getc_dylibloader_wrapper_asound)( snd_input_t*);
extern int (*snd_input_ungetc_dylibloader_wrapper_asound)( snd_input_t*, int);
extern int (*snd_output_stdio_open_dylibloader_wrapper_asound)( snd_output_t**,const char*,const char*);
extern int (*snd_output_stdio_attach_dylibloader_wrapper_asound)( snd_output_t**, FILE*, int);
extern int (*snd_output_buffer_open_dylibloader_wrapper_asound)( snd_output_t**);
extern size_t (*snd_output_buffer_string_dylibloader_wrapper_asound)( snd_output_t*, char**);
extern int (*snd_output_close_dylibloader_wrapper_asound)( snd_output_t*);
extern int (*snd_output_printf_dylibloader_wrapper_asound)( snd_output_t*,const char*,...);
extern int (*snd_output_vprintf_dylibloader_wrapper_asound)( snd_output_t*,const char*, va_list);
extern int (*snd_output_puts_dylibloader_wrapper_asound)( snd_output_t*,const char*);
extern int (*snd_output_putc_dylibloader_wrapper_asound)( snd_output_t*, int);
extern int (*snd_output_flush_dylibloader_wrapper_asound)( snd_output_t*);
extern const char* (*snd_strerror_dylibloader_wrapper_asound)( int);
extern int (*snd_lib_error_set_handler_dylibloader_wrapper_asound)( snd_lib_error_handler_t);
extern snd_local_error_handler_t (*snd_lib_error_set_local_dylibloader_wrapper_asound)( snd_local_error_handler_t);
extern int (*snd_config_top_dylibloader_wrapper_asound)( snd_config_t**);
extern int (*snd_config_load_dylibloader_wrapper_asound)( snd_config_t*, snd_input_t*);
extern int (*snd_config_load_override_dylibloader_wrapper_asound)( snd_config_t*, snd_input_t*);
extern int (*snd_config_save_dylibloader_wrapper_asound)( snd_config_t*, snd_output_t*);
extern int (*snd_config_update_dylibloader_wrapper_asound)( void);
extern int (*snd_config_update_r_dylibloader_wrapper_asound)( snd_config_t**, snd_config_update_t**,const char*);
extern int (*snd_config_update_free_dylibloader_wrapper_asound)( snd_config_update_t*);
extern int (*snd_config_update_free_global_dylibloader_wrapper_asound)( void);
extern int (*snd_config_update_ref_dylibloader_wrapper_asound)( snd_config_t**);
extern void (*snd_config_ref_dylibloader_wrapper_asound)( snd_config_t*);
extern void (*snd_config_unref_dylibloader_wrapper_asound)( snd_config_t*);
extern int (*snd_config_search_dylibloader_wrapper_asound)( snd_config_t*,const char*, snd_config_t**);
extern int (*snd_config_searchv_dylibloader_wrapper_asound)( snd_config_t*, snd_config_t**,...);
extern int (*snd_config_search_definition_dylibloader_wrapper_asound)( snd_config_t*,const char*,const char*, snd_config_t**);
extern int (*snd_config_expand_dylibloader_wrapper_asound)( snd_config_t*, snd_config_t*,const char*, snd_config_t*, snd_config_t**);
extern int (*snd_config_evaluate_dylibloader_wrapper_asound)( snd_config_t*, snd_config_t*, snd_config_t*, snd_config_t**);
extern int (*snd_config_add_dylibloader_wrapper_asound)( snd_config_t*, snd_config_t*);
extern int (*snd_config_delete_dylibloader_wrapper_asound)( snd_config_t*);
extern int (*snd_config_delete_compound_members_dylibloader_wrapper_asound)(const snd_config_t*);
extern int (*snd_config_copy_dylibloader_wrapper_asound)( snd_config_t**, snd_config_t*);
extern int (*snd_config_make_dylibloader_wrapper_asound)( snd_config_t**,const char*, snd_config_type_t);
extern int (*snd_config_make_integer_dylibloader_wrapper_asound)( snd_config_t**,const char*);
extern int (*snd_config_make_integer64_dylibloader_wrapper_asound)( snd_config_t**,const char*);
extern int (*snd_config_make_real_dylibloader_wrapper_asound)( snd_config_t**,const char*);
extern int (*snd_config_make_string_dylibloader_wrapper_asound)( snd_config_t**,const char*);
extern int (*snd_config_make_pointer_dylibloader_wrapper_asound)( snd_config_t**,const char*);
extern int (*snd_config_make_compound_dylibloader_wrapper_asound)( snd_config_t**,const char*, int);
extern int (*snd_config_imake_integer_dylibloader_wrapper_asound)( snd_config_t**,const char*,const long);
extern int (*snd_config_imake_integer64_dylibloader_wrapper_asound)( snd_config_t**,const char*,const long long);
extern int (*snd_config_imake_real_dylibloader_wrapper_asound)( snd_config_t**,const char*,const double);
extern int (*snd_config_imake_string_dylibloader_wrapper_asound)( snd_config_t**,const char*,const char*);
extern int (*snd_config_imake_safe_string_dylibloader_wrapper_asound)( snd_config_t**,const char*,const char*);
extern int (*snd_config_imake_pointer_dylibloader_wrapper_asound)( snd_config_t**,const char*,const void*);
extern snd_config_type_t (*snd_config_get_type_dylibloader_wrapper_asound)(const snd_config_t*);
extern int (*snd_config_set_id_dylibloader_wrapper_asound)( snd_config_t*,const char*);
extern int (*snd_config_set_integer_dylibloader_wrapper_asound)( snd_config_t*, long);
extern int (*snd_config_set_integer64_dylibloader_wrapper_asound)( snd_config_t*, long long);
extern int (*snd_config_set_real_dylibloader_wrapper_asound)( snd_config_t*, double);
extern int (*snd_config_set_string_dylibloader_wrapper_asound)( snd_config_t*,const char*);
extern int (*snd_config_set_ascii_dylibloader_wrapper_asound)( snd_config_t*,const char*);
extern int (*snd_config_set_pointer_dylibloader_wrapper_asound)( snd_config_t*,const void*);
extern int (*snd_config_get_id_dylibloader_wrapper_asound)(const snd_config_t*,const char**);
extern int (*snd_config_get_integer_dylibloader_wrapper_asound)(const snd_config_t*, long*);
extern int (*snd_config_get_integer64_dylibloader_wrapper_asound)(const snd_config_t*, long long*);
extern int (*snd_config_get_real_dylibloader_wrapper_asound)(const snd_config_t*, double*);
extern int (*snd_config_get_ireal_dylibloader_wrapper_asound)(const snd_config_t*, double*);
extern int (*snd_config_get_string_dylibloader_wrapper_asound)(const snd_config_t*,const char**);
extern int (*snd_config_get_ascii_dylibloader_wrapper_asound)(const snd_config_t*, char**);
extern int (*snd_config_get_pointer_dylibloader_wrapper_asound)(const snd_config_t*,const void**);
extern int (*snd_config_test_id_dylibloader_wrapper_asound)(const snd_config_t*,const char*);
extern snd_config_iterator_t (*snd_config_iterator_first_dylibloader_wrapper_asound)(const snd_config_t*);
extern snd_config_iterator_t (*snd_config_iterator_next_dylibloader_wrapper_asound)(const snd_config_iterator_t);
extern snd_config_iterator_t (*snd_config_iterator_end_dylibloader_wrapper_asound)(const snd_config_t*);
extern snd_config_t* (*snd_config_iterator_entry_dylibloader_wrapper_asound)(const snd_config_iterator_t);
extern int (*snd_config_get_bool_ascii_dylibloader_wrapper_asound)(const char*);
extern int (*snd_config_get_bool_dylibloader_wrapper_asound)(const snd_config_t*);
extern int (*snd_config_get_ctl_iface_ascii_dylibloader_wrapper_asound)(const char*);
extern int (*snd_config_get_ctl_iface_dylibloader_wrapper_asound)(const snd_config_t*);
extern int (*snd_names_list_dylibloader_wrapper_asound)(const char*, snd_devname_t**);
extern void (*snd_names_list_free_dylibloader_wrapper_asound)( snd_devname_t*);
extern int (*snd_pcm_open_dylibloader_wrapper_asound)( snd_pcm_t**,const char*, snd_pcm_stream_t, int);
extern int (*snd_pcm_open_lconf_dylibloader_wrapper_asound)( snd_pcm_t**,const char*, snd_pcm_stream_t, int, snd_config_t*);
extern int (*snd_pcm_open_fallback_dylibloader_wrapper_asound)( snd_pcm_t**, snd_config_t*,const char*,const char*, snd_pcm_stream_t, int);
extern int (*snd_pcm_close_dylibloader_wrapper_asound)( snd_pcm_t*);
extern const char* (*snd_pcm_name_dylibloader_wrapper_asound)( snd_pcm_t*);
extern snd_pcm_type_t (*snd_pcm_type_dylibloader_wrapper_asound)( snd_pcm_t*);
extern snd_pcm_stream_t (*snd_pcm_stream_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_poll_descriptors_count_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_poll_descriptors_dylibloader_wrapper_asound)( snd_pcm_t*,struct pollfd*, unsigned int);
extern int (*snd_pcm_poll_descriptors_revents_dylibloader_wrapper_asound)( snd_pcm_t*,struct pollfd*, unsigned int, unsigned short*);
extern int (*snd_pcm_nonblock_dylibloader_wrapper_asound)( snd_pcm_t*, int);
extern int (*snd_async_add_pcm_handler_dylibloader_wrapper_asound)( snd_async_handler_t**, snd_pcm_t*, snd_async_callback_t, void*);
extern snd_pcm_t* (*snd_async_handler_get_pcm_dylibloader_wrapper_asound)( snd_async_handler_t*);
extern int (*snd_pcm_info_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_info_t*);
extern int (*snd_pcm_hw_params_current_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_free_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_sw_params_current_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*);
extern int (*snd_pcm_sw_params_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*);
extern int (*snd_pcm_prepare_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_reset_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_status_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_status_t*);
extern int (*snd_pcm_start_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_drop_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_drain_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_pause_dylibloader_wrapper_asound)( snd_pcm_t*, int);
extern snd_pcm_state_t (*snd_pcm_state_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_hwsync_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_delay_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sframes_t*);
extern int (*snd_pcm_resume_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_htimestamp_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_uframes_t*, snd_htimestamp_t*);
extern snd_pcm_sframes_t (*snd_pcm_avail_dylibloader_wrapper_asound)( snd_pcm_t*);
extern snd_pcm_sframes_t (*snd_pcm_avail_update_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_avail_delay_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sframes_t*, snd_pcm_sframes_t*);
extern snd_pcm_sframes_t (*snd_pcm_rewindable_dylibloader_wrapper_asound)( snd_pcm_t*);
extern snd_pcm_sframes_t (*snd_pcm_rewind_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_uframes_t);
extern snd_pcm_sframes_t (*snd_pcm_forwardable_dylibloader_wrapper_asound)( snd_pcm_t*);
extern snd_pcm_sframes_t (*snd_pcm_forward_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_uframes_t);
extern snd_pcm_sframes_t (*snd_pcm_writei_dylibloader_wrapper_asound)( snd_pcm_t*,const void*, snd_pcm_uframes_t);
extern snd_pcm_sframes_t (*snd_pcm_readi_dylibloader_wrapper_asound)( snd_pcm_t*, void*, snd_pcm_uframes_t);
extern snd_pcm_sframes_t (*snd_pcm_writen_dylibloader_wrapper_asound)( snd_pcm_t*, void**, snd_pcm_uframes_t);
extern snd_pcm_sframes_t (*snd_pcm_readn_dylibloader_wrapper_asound)( snd_pcm_t*, void**, snd_pcm_uframes_t);
extern int (*snd_pcm_wait_dylibloader_wrapper_asound)( snd_pcm_t*, int);
extern int (*snd_pcm_link_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_t*);
extern int (*snd_pcm_unlink_dylibloader_wrapper_asound)( snd_pcm_t*);
extern snd_pcm_chmap_query_t** (*snd_pcm_query_chmaps_dylibloader_wrapper_asound)( snd_pcm_t*);
extern snd_pcm_chmap_query_t** (*snd_pcm_query_chmaps_from_hw_dylibloader_wrapper_asound)( int, int, int, snd_pcm_stream_t);
extern void (*snd_pcm_free_chmaps_dylibloader_wrapper_asound)( snd_pcm_chmap_query_t**);
extern snd_pcm_chmap_t* (*snd_pcm_get_chmap_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_set_chmap_dylibloader_wrapper_asound)( snd_pcm_t*,const snd_pcm_chmap_t*);
extern const char* (*snd_pcm_chmap_type_name_dylibloader_wrapper_asound)(enum snd_pcm_chmap_type);
extern const char* (*snd_pcm_chmap_name_dylibloader_wrapper_asound)(enum snd_pcm_chmap_position);
extern const char* (*snd_pcm_chmap_long_name_dylibloader_wrapper_asound)(enum snd_pcm_chmap_position);
extern int (*snd_pcm_chmap_print_dylibloader_wrapper_asound)(const snd_pcm_chmap_t*, size_t, char*);
extern unsigned int (*snd_pcm_chmap_from_string_dylibloader_wrapper_asound)(const char*);
extern snd_pcm_chmap_t* (*snd_pcm_chmap_parse_string_dylibloader_wrapper_asound)(const char*);
extern int (*snd_pcm_recover_dylibloader_wrapper_asound)( snd_pcm_t*, int, int);
extern int (*snd_pcm_set_params_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_format_t, snd_pcm_access_t, unsigned int, unsigned int, int, unsigned int);
extern int (*snd_pcm_get_params_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_uframes_t*, snd_pcm_uframes_t*);
extern size_t (*snd_pcm_info_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_pcm_info_malloc_dylibloader_wrapper_asound)( snd_pcm_info_t**);
extern void (*snd_pcm_info_free_dylibloader_wrapper_asound)( snd_pcm_info_t*);
extern void (*snd_pcm_info_copy_dylibloader_wrapper_asound)( snd_pcm_info_t*,const snd_pcm_info_t*);
extern unsigned int (*snd_pcm_info_get_device_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern unsigned int (*snd_pcm_info_get_subdevice_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern snd_pcm_stream_t (*snd_pcm_info_get_stream_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern int (*snd_pcm_info_get_card_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern const char* (*snd_pcm_info_get_id_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern const char* (*snd_pcm_info_get_name_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern const char* (*snd_pcm_info_get_subdevice_name_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern snd_pcm_class_t (*snd_pcm_info_get_class_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern snd_pcm_subclass_t (*snd_pcm_info_get_subclass_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern unsigned int (*snd_pcm_info_get_subdevices_count_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern unsigned int (*snd_pcm_info_get_subdevices_avail_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern snd_pcm_sync_id_t (*snd_pcm_info_get_sync_dylibloader_wrapper_asound)(const snd_pcm_info_t*);
extern void (*snd_pcm_info_set_device_dylibloader_wrapper_asound)( snd_pcm_info_t*, unsigned int);
extern void (*snd_pcm_info_set_subdevice_dylibloader_wrapper_asound)( snd_pcm_info_t*, unsigned int);
extern void (*snd_pcm_info_set_stream_dylibloader_wrapper_asound)( snd_pcm_info_t*, snd_pcm_stream_t);
extern int (*snd_pcm_hw_params_any_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_can_mmap_sample_resolution_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_is_double_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_is_batch_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_is_block_transfer_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_is_monotonic_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_can_overrange_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_can_pause_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_can_resume_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_is_half_duplex_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_is_joint_duplex_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_can_sync_start_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_can_disable_period_wakeup_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_supports_audio_wallclock_ts_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_supports_audio_ts_type_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, int);
extern int (*snd_pcm_hw_params_get_rate_numden_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, unsigned int*);
extern int (*snd_pcm_hw_params_get_sbits_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_get_fifo_size_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*);
extern size_t (*snd_pcm_hw_params_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_pcm_hw_params_malloc_dylibloader_wrapper_asound)( snd_pcm_hw_params_t**);
extern void (*snd_pcm_hw_params_free_dylibloader_wrapper_asound)( snd_pcm_hw_params_t*);
extern void (*snd_pcm_hw_params_copy_dylibloader_wrapper_asound)( snd_pcm_hw_params_t*,const snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_get_access_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, snd_pcm_access_t*);
extern int (*snd_pcm_hw_params_test_access_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_access_t);
extern int (*snd_pcm_hw_params_set_access_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_access_t);
extern int (*snd_pcm_hw_params_set_access_first_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_access_t*);
extern int (*snd_pcm_hw_params_set_access_last_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_access_t*);
extern int (*snd_pcm_hw_params_set_access_mask_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_access_mask_t*);
extern int (*snd_pcm_hw_params_get_access_mask_dylibloader_wrapper_asound)( snd_pcm_hw_params_t*, snd_pcm_access_mask_t*);
extern int (*snd_pcm_hw_params_get_format_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, snd_pcm_format_t*);
extern int (*snd_pcm_hw_params_test_format_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_format_t);
extern int (*snd_pcm_hw_params_set_format_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_format_t);
extern int (*snd_pcm_hw_params_set_format_first_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_format_t*);
extern int (*snd_pcm_hw_params_set_format_last_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_format_t*);
extern int (*snd_pcm_hw_params_set_format_mask_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_format_mask_t*);
extern void (*snd_pcm_hw_params_get_format_mask_dylibloader_wrapper_asound)( snd_pcm_hw_params_t*, snd_pcm_format_mask_t*);
extern int (*snd_pcm_hw_params_get_subformat_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, snd_pcm_subformat_t*);
extern int (*snd_pcm_hw_params_test_subformat_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_subformat_t);
extern int (*snd_pcm_hw_params_set_subformat_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_subformat_t);
extern int (*snd_pcm_hw_params_set_subformat_first_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_subformat_t*);
extern int (*snd_pcm_hw_params_set_subformat_last_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_subformat_t*);
extern int (*snd_pcm_hw_params_set_subformat_mask_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_subformat_mask_t*);
extern void (*snd_pcm_hw_params_get_subformat_mask_dylibloader_wrapper_asound)( snd_pcm_hw_params_t*, snd_pcm_subformat_mask_t*);
extern int (*snd_pcm_hw_params_get_channels_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_get_channels_min_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_get_channels_max_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_test_channels_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int);
extern int (*snd_pcm_hw_params_set_channels_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int);
extern int (*snd_pcm_hw_params_set_channels_min_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_set_channels_max_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_set_channels_minmax_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, unsigned int*);
extern int (*snd_pcm_hw_params_set_channels_near_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_set_channels_first_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_set_channels_last_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_get_rate_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_rate_min_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_rate_max_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_test_rate_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int, int);
extern int (*snd_pcm_hw_params_set_rate_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int, int);
extern int (*snd_pcm_hw_params_set_rate_min_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_rate_max_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_rate_minmax_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_rate_near_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_rate_first_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_rate_last_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_rate_resample_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int);
extern int (*snd_pcm_hw_params_get_rate_resample_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_set_export_buffer_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int);
extern int (*snd_pcm_hw_params_get_export_buffer_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_set_period_wakeup_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int);
extern int (*snd_pcm_hw_params_get_period_wakeup_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_get_period_time_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_period_time_min_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_period_time_max_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_test_period_time_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int, int);
extern int (*snd_pcm_hw_params_set_period_time_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int, int);
extern int (*snd_pcm_hw_params_set_period_time_min_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_period_time_max_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_period_time_minmax_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_period_time_near_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_period_time_first_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_period_time_last_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_period_size_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, snd_pcm_uframes_t*, int*);
extern int (*snd_pcm_hw_params_get_period_size_min_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, snd_pcm_uframes_t*, int*);
extern int (*snd_pcm_hw_params_get_period_size_max_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, snd_pcm_uframes_t*, int*);
extern int (*snd_pcm_hw_params_test_period_size_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t, int);
extern int (*snd_pcm_hw_params_set_period_size_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t, int);
extern int (*snd_pcm_hw_params_set_period_size_min_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*, int*);
extern int (*snd_pcm_hw_params_set_period_size_max_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*, int*);
extern int (*snd_pcm_hw_params_set_period_size_minmax_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*, int*, snd_pcm_uframes_t*, int*);
extern int (*snd_pcm_hw_params_set_period_size_near_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*, int*);
extern int (*snd_pcm_hw_params_set_period_size_first_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*, int*);
extern int (*snd_pcm_hw_params_set_period_size_last_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*, int*);
extern int (*snd_pcm_hw_params_set_period_size_integer_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_get_periods_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_periods_min_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_periods_max_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_test_periods_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int, int);
extern int (*snd_pcm_hw_params_set_periods_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int, int);
extern int (*snd_pcm_hw_params_set_periods_min_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_periods_max_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_periods_minmax_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_periods_near_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_periods_first_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_periods_last_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_periods_integer_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*);
extern int (*snd_pcm_hw_params_get_buffer_time_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_buffer_time_min_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_buffer_time_max_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_test_buffer_time_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int, int);
extern int (*snd_pcm_hw_params_set_buffer_time_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int, int);
extern int (*snd_pcm_hw_params_set_buffer_time_min_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_buffer_time_max_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_buffer_time_minmax_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_buffer_time_near_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_buffer_time_first_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_buffer_time_last_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_buffer_size_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_hw_params_get_buffer_size_min_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_hw_params_get_buffer_size_max_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_hw_params_test_buffer_size_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t);
extern int (*snd_pcm_hw_params_set_buffer_size_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t);
extern int (*snd_pcm_hw_params_set_buffer_size_min_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_hw_params_set_buffer_size_max_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_hw_params_set_buffer_size_minmax_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_hw_params_set_buffer_size_near_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_hw_params_set_buffer_size_first_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_hw_params_set_buffer_size_last_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_hw_params_get_min_align_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, snd_pcm_uframes_t*);
extern size_t (*snd_pcm_sw_params_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_pcm_sw_params_malloc_dylibloader_wrapper_asound)( snd_pcm_sw_params_t**);
extern void (*snd_pcm_sw_params_free_dylibloader_wrapper_asound)( snd_pcm_sw_params_t*);
extern void (*snd_pcm_sw_params_copy_dylibloader_wrapper_asound)( snd_pcm_sw_params_t*,const snd_pcm_sw_params_t*);
extern int (*snd_pcm_sw_params_get_boundary_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_sw_params_set_tstamp_mode_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*, snd_pcm_tstamp_t);
extern int (*snd_pcm_sw_params_get_tstamp_mode_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*, snd_pcm_tstamp_t*);
extern int (*snd_pcm_sw_params_set_avail_min_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*, snd_pcm_uframes_t);
extern int (*snd_pcm_sw_params_get_avail_min_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_sw_params_set_period_event_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*, int);
extern int (*snd_pcm_sw_params_get_period_event_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*, int*);
extern int (*snd_pcm_sw_params_set_start_threshold_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*, snd_pcm_uframes_t);
extern int (*snd_pcm_sw_params_get_start_threshold_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_sw_params_set_stop_threshold_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*, snd_pcm_uframes_t);
extern int (*snd_pcm_sw_params_get_stop_threshold_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_sw_params_set_silence_threshold_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*, snd_pcm_uframes_t);
extern int (*snd_pcm_sw_params_get_silence_threshold_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_sw_params_set_silence_size_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*, snd_pcm_uframes_t);
extern int (*snd_pcm_sw_params_get_silence_size_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*, snd_pcm_uframes_t*);
extern size_t (*snd_pcm_access_mask_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_pcm_access_mask_malloc_dylibloader_wrapper_asound)( snd_pcm_access_mask_t**);
extern void (*snd_pcm_access_mask_free_dylibloader_wrapper_asound)( snd_pcm_access_mask_t*);
extern void (*snd_pcm_access_mask_copy_dylibloader_wrapper_asound)( snd_pcm_access_mask_t*,const snd_pcm_access_mask_t*);
extern void (*snd_pcm_access_mask_none_dylibloader_wrapper_asound)( snd_pcm_access_mask_t*);
extern void (*snd_pcm_access_mask_any_dylibloader_wrapper_asound)( snd_pcm_access_mask_t*);
extern int (*snd_pcm_access_mask_test_dylibloader_wrapper_asound)(const snd_pcm_access_mask_t*, snd_pcm_access_t);
extern int (*snd_pcm_access_mask_empty_dylibloader_wrapper_asound)(const snd_pcm_access_mask_t*);
extern void (*snd_pcm_access_mask_set_dylibloader_wrapper_asound)( snd_pcm_access_mask_t*, snd_pcm_access_t);
extern void (*snd_pcm_access_mask_reset_dylibloader_wrapper_asound)( snd_pcm_access_mask_t*, snd_pcm_access_t);
extern size_t (*snd_pcm_format_mask_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_pcm_format_mask_malloc_dylibloader_wrapper_asound)( snd_pcm_format_mask_t**);
extern void (*snd_pcm_format_mask_free_dylibloader_wrapper_asound)( snd_pcm_format_mask_t*);
extern void (*snd_pcm_format_mask_copy_dylibloader_wrapper_asound)( snd_pcm_format_mask_t*,const snd_pcm_format_mask_t*);
extern void (*snd_pcm_format_mask_none_dylibloader_wrapper_asound)( snd_pcm_format_mask_t*);
extern void (*snd_pcm_format_mask_any_dylibloader_wrapper_asound)( snd_pcm_format_mask_t*);
extern int (*snd_pcm_format_mask_test_dylibloader_wrapper_asound)(const snd_pcm_format_mask_t*, snd_pcm_format_t);
extern int (*snd_pcm_format_mask_empty_dylibloader_wrapper_asound)(const snd_pcm_format_mask_t*);
extern void (*snd_pcm_format_mask_set_dylibloader_wrapper_asound)( snd_pcm_format_mask_t*, snd_pcm_format_t);
extern void (*snd_pcm_format_mask_reset_dylibloader_wrapper_asound)( snd_pcm_format_mask_t*, snd_pcm_format_t);
extern size_t (*snd_pcm_subformat_mask_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_pcm_subformat_mask_malloc_dylibloader_wrapper_asound)( snd_pcm_subformat_mask_t**);
extern void (*snd_pcm_subformat_mask_free_dylibloader_wrapper_asound)( snd_pcm_subformat_mask_t*);
extern void (*snd_pcm_subformat_mask_copy_dylibloader_wrapper_asound)( snd_pcm_subformat_mask_t*,const snd_pcm_subformat_mask_t*);
extern void (*snd_pcm_subformat_mask_none_dylibloader_wrapper_asound)( snd_pcm_subformat_mask_t*);
extern void (*snd_pcm_subformat_mask_any_dylibloader_wrapper_asound)( snd_pcm_subformat_mask_t*);
extern int (*snd_pcm_subformat_mask_test_dylibloader_wrapper_asound)(const snd_pcm_subformat_mask_t*, snd_pcm_subformat_t);
extern int (*snd_pcm_subformat_mask_empty_dylibloader_wrapper_asound)(const snd_pcm_subformat_mask_t*);
extern void (*snd_pcm_subformat_mask_set_dylibloader_wrapper_asound)( snd_pcm_subformat_mask_t*, snd_pcm_subformat_t);
extern void (*snd_pcm_subformat_mask_reset_dylibloader_wrapper_asound)( snd_pcm_subformat_mask_t*, snd_pcm_subformat_t);
extern size_t (*snd_pcm_status_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_pcm_status_malloc_dylibloader_wrapper_asound)( snd_pcm_status_t**);
extern void (*snd_pcm_status_free_dylibloader_wrapper_asound)( snd_pcm_status_t*);
extern void (*snd_pcm_status_copy_dylibloader_wrapper_asound)( snd_pcm_status_t*,const snd_pcm_status_t*);
extern snd_pcm_state_t (*snd_pcm_status_get_state_dylibloader_wrapper_asound)(const snd_pcm_status_t*);
extern void (*snd_pcm_status_get_trigger_tstamp_dylibloader_wrapper_asound)(const snd_pcm_status_t*, snd_timestamp_t*);
extern void (*snd_pcm_status_get_trigger_htstamp_dylibloader_wrapper_asound)(const snd_pcm_status_t*, snd_htimestamp_t*);
extern void (*snd_pcm_status_get_tstamp_dylibloader_wrapper_asound)(const snd_pcm_status_t*, snd_timestamp_t*);
extern void (*snd_pcm_status_get_htstamp_dylibloader_wrapper_asound)(const snd_pcm_status_t*, snd_htimestamp_t*);
extern void (*snd_pcm_status_get_audio_htstamp_dylibloader_wrapper_asound)(const snd_pcm_status_t*, snd_htimestamp_t*);
extern void (*snd_pcm_status_get_driver_htstamp_dylibloader_wrapper_asound)(const snd_pcm_status_t*, snd_htimestamp_t*);
extern snd_pcm_sframes_t (*snd_pcm_status_get_delay_dylibloader_wrapper_asound)(const snd_pcm_status_t*);
extern snd_pcm_uframes_t (*snd_pcm_status_get_avail_dylibloader_wrapper_asound)(const snd_pcm_status_t*);
extern snd_pcm_uframes_t (*snd_pcm_status_get_avail_max_dylibloader_wrapper_asound)(const snd_pcm_status_t*);
extern snd_pcm_uframes_t (*snd_pcm_status_get_overrange_dylibloader_wrapper_asound)(const snd_pcm_status_t*);
extern const char* (*snd_pcm_type_name_dylibloader_wrapper_asound)( snd_pcm_type_t);
extern const char* (*snd_pcm_stream_name_dylibloader_wrapper_asound)(const snd_pcm_stream_t);
extern const char* (*snd_pcm_access_name_dylibloader_wrapper_asound)(const snd_pcm_access_t);
extern const char* (*snd_pcm_format_name_dylibloader_wrapper_asound)(const snd_pcm_format_t);
extern const char* (*snd_pcm_format_description_dylibloader_wrapper_asound)(const snd_pcm_format_t);
extern const char* (*snd_pcm_subformat_name_dylibloader_wrapper_asound)(const snd_pcm_subformat_t);
extern const char* (*snd_pcm_subformat_description_dylibloader_wrapper_asound)(const snd_pcm_subformat_t);
extern snd_pcm_format_t (*snd_pcm_format_value_dylibloader_wrapper_asound)(const char*);
extern const char* (*snd_pcm_tstamp_mode_name_dylibloader_wrapper_asound)(const snd_pcm_tstamp_t);
extern const char* (*snd_pcm_state_name_dylibloader_wrapper_asound)(const snd_pcm_state_t);
extern int (*snd_pcm_dump_dylibloader_wrapper_asound)( snd_pcm_t*, snd_output_t*);
extern int (*snd_pcm_dump_hw_setup_dylibloader_wrapper_asound)( snd_pcm_t*, snd_output_t*);
extern int (*snd_pcm_dump_sw_setup_dylibloader_wrapper_asound)( snd_pcm_t*, snd_output_t*);
extern int (*snd_pcm_dump_setup_dylibloader_wrapper_asound)( snd_pcm_t*, snd_output_t*);
extern int (*snd_pcm_hw_params_dump_dylibloader_wrapper_asound)( snd_pcm_hw_params_t*, snd_output_t*);
extern int (*snd_pcm_sw_params_dump_dylibloader_wrapper_asound)( snd_pcm_sw_params_t*, snd_output_t*);
extern int (*snd_pcm_status_dump_dylibloader_wrapper_asound)( snd_pcm_status_t*, snd_output_t*);
extern int (*snd_pcm_mmap_begin_dylibloader_wrapper_asound)( snd_pcm_t*,const snd_pcm_channel_area_t**, snd_pcm_uframes_t*, snd_pcm_uframes_t*);
extern snd_pcm_sframes_t (*snd_pcm_mmap_commit_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_uframes_t, snd_pcm_uframes_t);
extern snd_pcm_sframes_t (*snd_pcm_mmap_writei_dylibloader_wrapper_asound)( snd_pcm_t*,const void*, snd_pcm_uframes_t);
extern snd_pcm_sframes_t (*snd_pcm_mmap_readi_dylibloader_wrapper_asound)( snd_pcm_t*, void*, snd_pcm_uframes_t);
extern snd_pcm_sframes_t (*snd_pcm_mmap_writen_dylibloader_wrapper_asound)( snd_pcm_t*, void**, snd_pcm_uframes_t);
extern snd_pcm_sframes_t (*snd_pcm_mmap_readn_dylibloader_wrapper_asound)( snd_pcm_t*, void**, snd_pcm_uframes_t);
extern int (*snd_pcm_format_signed_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern int (*snd_pcm_format_unsigned_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern int (*snd_pcm_format_linear_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern int (*snd_pcm_format_float_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern int (*snd_pcm_format_little_endian_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern int (*snd_pcm_format_big_endian_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern int (*snd_pcm_format_cpu_endian_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern int (*snd_pcm_format_width_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern int (*snd_pcm_format_physical_width_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern snd_pcm_format_t (*snd_pcm_build_linear_format_dylibloader_wrapper_asound)( int, int, int, int);
extern ssize_t (*snd_pcm_format_size_dylibloader_wrapper_asound)( snd_pcm_format_t, size_t);
extern uint8_t (*snd_pcm_format_silence_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern uint16_t (*snd_pcm_format_silence_16_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern uint32_t (*snd_pcm_format_silence_32_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern uint64_t (*snd_pcm_format_silence_64_dylibloader_wrapper_asound)( snd_pcm_format_t);
extern int (*snd_pcm_format_set_silence_dylibloader_wrapper_asound)( snd_pcm_format_t, void*, unsigned int);
extern snd_pcm_sframes_t (*snd_pcm_bytes_to_frames_dylibloader_wrapper_asound)( snd_pcm_t*, ssize_t);
extern ssize_t (*snd_pcm_frames_to_bytes_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sframes_t);
extern long (*snd_pcm_bytes_to_samples_dylibloader_wrapper_asound)( snd_pcm_t*, ssize_t);
extern ssize_t (*snd_pcm_samples_to_bytes_dylibloader_wrapper_asound)( snd_pcm_t*, long);
extern int (*snd_pcm_area_silence_dylibloader_wrapper_asound)(const snd_pcm_channel_area_t*, snd_pcm_uframes_t, unsigned int, snd_pcm_format_t);
extern int (*snd_pcm_areas_silence_dylibloader_wrapper_asound)(const snd_pcm_channel_area_t*, snd_pcm_uframes_t, unsigned int, snd_pcm_uframes_t, snd_pcm_format_t);
extern int (*snd_pcm_area_copy_dylibloader_wrapper_asound)(const snd_pcm_channel_area_t*, snd_pcm_uframes_t,const snd_pcm_channel_area_t*, snd_pcm_uframes_t, unsigned int, snd_pcm_format_t);
extern int (*snd_pcm_areas_copy_dylibloader_wrapper_asound)(const snd_pcm_channel_area_t*, snd_pcm_uframes_t,const snd_pcm_channel_area_t*, snd_pcm_uframes_t, unsigned int, snd_pcm_uframes_t, snd_pcm_format_t);
extern snd_pcm_t* (*snd_pcm_hook_get_pcm_dylibloader_wrapper_asound)( snd_pcm_hook_t*);
extern void* (*snd_pcm_hook_get_private_dylibloader_wrapper_asound)( snd_pcm_hook_t*);
extern void (*snd_pcm_hook_set_private_dylibloader_wrapper_asound)( snd_pcm_hook_t*, void*);
extern int (*snd_pcm_hook_add_dylibloader_wrapper_asound)( snd_pcm_hook_t**, snd_pcm_t*, snd_pcm_hook_type_t, snd_pcm_hook_func_t, void*);
extern int (*snd_pcm_hook_remove_dylibloader_wrapper_asound)( snd_pcm_hook_t*);
extern snd_pcm_uframes_t (*snd_pcm_meter_get_bufsize_dylibloader_wrapper_asound)( snd_pcm_t*);
extern unsigned int (*snd_pcm_meter_get_channels_dylibloader_wrapper_asound)( snd_pcm_t*);
extern unsigned int (*snd_pcm_meter_get_rate_dylibloader_wrapper_asound)( snd_pcm_t*);
extern snd_pcm_uframes_t (*snd_pcm_meter_get_now_dylibloader_wrapper_asound)( snd_pcm_t*);
extern snd_pcm_uframes_t (*snd_pcm_meter_get_boundary_dylibloader_wrapper_asound)( snd_pcm_t*);
extern int (*snd_pcm_meter_add_scope_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_scope_t*);
extern snd_pcm_scope_t* (*snd_pcm_meter_search_scope_dylibloader_wrapper_asound)( snd_pcm_t*,const char*);
extern int (*snd_pcm_scope_malloc_dylibloader_wrapper_asound)( snd_pcm_scope_t**);
extern void (*snd_pcm_scope_set_ops_dylibloader_wrapper_asound)( snd_pcm_scope_t*,const snd_pcm_scope_ops_t*);
extern void (*snd_pcm_scope_set_name_dylibloader_wrapper_asound)( snd_pcm_scope_t*,const char*);
extern const char* (*snd_pcm_scope_get_name_dylibloader_wrapper_asound)( snd_pcm_scope_t*);
extern void* (*snd_pcm_scope_get_callback_private_dylibloader_wrapper_asound)( snd_pcm_scope_t*);
extern void (*snd_pcm_scope_set_callback_private_dylibloader_wrapper_asound)( snd_pcm_scope_t*, void*);
extern int (*snd_pcm_scope_s16_open_dylibloader_wrapper_asound)( snd_pcm_t*,const char*, snd_pcm_scope_t**);
extern int16_t* (*snd_pcm_scope_s16_get_channel_buffer_dylibloader_wrapper_asound)( snd_pcm_scope_t*, unsigned int);
extern int (*snd_spcm_init_dylibloader_wrapper_asound)( snd_pcm_t*, unsigned int, unsigned int, snd_pcm_format_t, snd_pcm_subformat_t, snd_spcm_latency_t, snd_pcm_access_t, snd_spcm_xrun_type_t);
extern int (*snd_spcm_init_duplex_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_t*, unsigned int, unsigned int, snd_pcm_format_t, snd_pcm_subformat_t, snd_spcm_latency_t, snd_pcm_access_t, snd_spcm_xrun_type_t, snd_spcm_duplex_type_t);
extern int (*snd_spcm_init_get_params_dylibloader_wrapper_asound)( snd_pcm_t*, unsigned int*, snd_pcm_uframes_t*, snd_pcm_uframes_t*);
extern const char* (*snd_pcm_start_mode_name_dylibloader_wrapper_asound)( snd_pcm_start_t);
extern const char* (*snd_pcm_xrun_mode_name_dylibloader_wrapper_asound)( snd_pcm_xrun_t);
extern int (*snd_pcm_sw_params_set_start_mode_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*, snd_pcm_start_t);
extern snd_pcm_start_t (*snd_pcm_sw_params_get_start_mode_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*);
extern int (*snd_pcm_sw_params_set_xrun_mode_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*, snd_pcm_xrun_t);
extern snd_pcm_xrun_t (*snd_pcm_sw_params_get_xrun_mode_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*);
extern int (*snd_pcm_sw_params_set_xfer_align_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*, snd_pcm_uframes_t);
extern int (*snd_pcm_sw_params_get_xfer_align_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*, snd_pcm_uframes_t*);
extern int (*snd_pcm_sw_params_set_sleep_min_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_sw_params_t*, unsigned int);
extern int (*snd_pcm_sw_params_get_sleep_min_dylibloader_wrapper_asound)(const snd_pcm_sw_params_t*, unsigned int*);
extern int (*snd_pcm_hw_params_get_tick_time_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_tick_time_min_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_get_tick_time_max_dylibloader_wrapper_asound)(const snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_test_tick_time_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int, int);
extern int (*snd_pcm_hw_params_set_tick_time_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int, int);
extern int (*snd_pcm_hw_params_set_tick_time_min_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_tick_time_max_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_tick_time_minmax_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_tick_time_near_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_tick_time_first_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_pcm_hw_params_set_tick_time_last_dylibloader_wrapper_asound)( snd_pcm_t*, snd_pcm_hw_params_t*, unsigned int*, int*);
extern int (*snd_rawmidi_open_dylibloader_wrapper_asound)( snd_rawmidi_t**, snd_rawmidi_t**,const char*, int);
extern int (*snd_rawmidi_open_lconf_dylibloader_wrapper_asound)( snd_rawmidi_t**, snd_rawmidi_t**,const char*, int, snd_config_t*);
extern int (*snd_rawmidi_close_dylibloader_wrapper_asound)( snd_rawmidi_t*);
extern int (*snd_rawmidi_poll_descriptors_count_dylibloader_wrapper_asound)( snd_rawmidi_t*);
extern int (*snd_rawmidi_poll_descriptors_dylibloader_wrapper_asound)( snd_rawmidi_t*,struct pollfd*, unsigned int);
extern int (*snd_rawmidi_poll_descriptors_revents_dylibloader_wrapper_asound)( snd_rawmidi_t*,struct pollfd*, unsigned int, unsigned short*);
extern int (*snd_rawmidi_nonblock_dylibloader_wrapper_asound)( snd_rawmidi_t*, int);
extern size_t (*snd_rawmidi_info_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_rawmidi_info_malloc_dylibloader_wrapper_asound)( snd_rawmidi_info_t**);
extern void (*snd_rawmidi_info_free_dylibloader_wrapper_asound)( snd_rawmidi_info_t*);
extern void (*snd_rawmidi_info_copy_dylibloader_wrapper_asound)( snd_rawmidi_info_t*,const snd_rawmidi_info_t*);
extern unsigned int (*snd_rawmidi_info_get_device_dylibloader_wrapper_asound)(const snd_rawmidi_info_t*);
extern unsigned int (*snd_rawmidi_info_get_subdevice_dylibloader_wrapper_asound)(const snd_rawmidi_info_t*);
extern snd_rawmidi_stream_t (*snd_rawmidi_info_get_stream_dylibloader_wrapper_asound)(const snd_rawmidi_info_t*);
extern int (*snd_rawmidi_info_get_card_dylibloader_wrapper_asound)(const snd_rawmidi_info_t*);
extern unsigned int (*snd_rawmidi_info_get_flags_dylibloader_wrapper_asound)(const snd_rawmidi_info_t*);
extern const char* (*snd_rawmidi_info_get_id_dylibloader_wrapper_asound)(const snd_rawmidi_info_t*);
extern const char* (*snd_rawmidi_info_get_name_dylibloader_wrapper_asound)(const snd_rawmidi_info_t*);
extern const char* (*snd_rawmidi_info_get_subdevice_name_dylibloader_wrapper_asound)(const snd_rawmidi_info_t*);
extern unsigned int (*snd_rawmidi_info_get_subdevices_count_dylibloader_wrapper_asound)(const snd_rawmidi_info_t*);
extern unsigned int (*snd_rawmidi_info_get_subdevices_avail_dylibloader_wrapper_asound)(const snd_rawmidi_info_t*);
extern void (*snd_rawmidi_info_set_device_dylibloader_wrapper_asound)( snd_rawmidi_info_t*, unsigned int);
extern void (*snd_rawmidi_info_set_subdevice_dylibloader_wrapper_asound)( snd_rawmidi_info_t*, unsigned int);
extern void (*snd_rawmidi_info_set_stream_dylibloader_wrapper_asound)( snd_rawmidi_info_t*, snd_rawmidi_stream_t);
extern int (*snd_rawmidi_info_dylibloader_wrapper_asound)( snd_rawmidi_t*, snd_rawmidi_info_t*);
extern size_t (*snd_rawmidi_params_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_rawmidi_params_malloc_dylibloader_wrapper_asound)( snd_rawmidi_params_t**);
extern void (*snd_rawmidi_params_free_dylibloader_wrapper_asound)( snd_rawmidi_params_t*);
extern void (*snd_rawmidi_params_copy_dylibloader_wrapper_asound)( snd_rawmidi_params_t*,const snd_rawmidi_params_t*);
extern int (*snd_rawmidi_params_set_buffer_size_dylibloader_wrapper_asound)( snd_rawmidi_t*, snd_rawmidi_params_t*, size_t);
extern size_t (*snd_rawmidi_params_get_buffer_size_dylibloader_wrapper_asound)(const snd_rawmidi_params_t*);
extern int (*snd_rawmidi_params_set_avail_min_dylibloader_wrapper_asound)( snd_rawmidi_t*, snd_rawmidi_params_t*, size_t);
extern size_t (*snd_rawmidi_params_get_avail_min_dylibloader_wrapper_asound)(const snd_rawmidi_params_t*);
extern int (*snd_rawmidi_params_set_no_active_sensing_dylibloader_wrapper_asound)( snd_rawmidi_t*, snd_rawmidi_params_t*, int);
extern int (*snd_rawmidi_params_get_no_active_sensing_dylibloader_wrapper_asound)(const snd_rawmidi_params_t*);
extern int (*snd_rawmidi_params_dylibloader_wrapper_asound)( snd_rawmidi_t*, snd_rawmidi_params_t*);
extern int (*snd_rawmidi_params_current_dylibloader_wrapper_asound)( snd_rawmidi_t*, snd_rawmidi_params_t*);
extern size_t (*snd_rawmidi_status_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_rawmidi_status_malloc_dylibloader_wrapper_asound)( snd_rawmidi_status_t**);
extern void (*snd_rawmidi_status_free_dylibloader_wrapper_asound)( snd_rawmidi_status_t*);
extern void (*snd_rawmidi_status_copy_dylibloader_wrapper_asound)( snd_rawmidi_status_t*,const snd_rawmidi_status_t*);
extern void (*snd_rawmidi_status_get_tstamp_dylibloader_wrapper_asound)(const snd_rawmidi_status_t*, snd_htimestamp_t*);
extern size_t (*snd_rawmidi_status_get_avail_dylibloader_wrapper_asound)(const snd_rawmidi_status_t*);
extern size_t (*snd_rawmidi_status_get_xruns_dylibloader_wrapper_asound)(const snd_rawmidi_status_t*);
extern int (*snd_rawmidi_status_dylibloader_wrapper_asound)( snd_rawmidi_t*, snd_rawmidi_status_t*);
extern int (*snd_rawmidi_drain_dylibloader_wrapper_asound)( snd_rawmidi_t*);
extern int (*snd_rawmidi_drop_dylibloader_wrapper_asound)( snd_rawmidi_t*);
extern ssize_t (*snd_rawmidi_write_dylibloader_wrapper_asound)( snd_rawmidi_t*,const void*, size_t);
extern ssize_t (*snd_rawmidi_read_dylibloader_wrapper_asound)( snd_rawmidi_t*, void*, size_t);
extern const char* (*snd_rawmidi_name_dylibloader_wrapper_asound)( snd_rawmidi_t*);
extern snd_rawmidi_type_t (*snd_rawmidi_type_dylibloader_wrapper_asound)( snd_rawmidi_t*);
extern snd_rawmidi_stream_t (*snd_rawmidi_stream_dylibloader_wrapper_asound)( snd_rawmidi_t*);
extern int (*snd_timer_query_open_dylibloader_wrapper_asound)( snd_timer_query_t**,const char*, int);
extern int (*snd_timer_query_open_lconf_dylibloader_wrapper_asound)( snd_timer_query_t**,const char*, int, snd_config_t*);
extern int (*snd_timer_query_close_dylibloader_wrapper_asound)( snd_timer_query_t*);
extern int (*snd_timer_query_next_device_dylibloader_wrapper_asound)( snd_timer_query_t*, snd_timer_id_t*);
extern int (*snd_timer_query_info_dylibloader_wrapper_asound)( snd_timer_query_t*, snd_timer_ginfo_t*);
extern int (*snd_timer_query_params_dylibloader_wrapper_asound)( snd_timer_query_t*, snd_timer_gparams_t*);
extern int (*snd_timer_query_status_dylibloader_wrapper_asound)( snd_timer_query_t*, snd_timer_gstatus_t*);
extern int (*snd_timer_open_dylibloader_wrapper_asound)( snd_timer_t**,const char*, int);
extern int (*snd_timer_open_lconf_dylibloader_wrapper_asound)( snd_timer_t**,const char*, int, snd_config_t*);
extern int (*snd_timer_close_dylibloader_wrapper_asound)( snd_timer_t*);
extern int (*snd_async_add_timer_handler_dylibloader_wrapper_asound)( snd_async_handler_t**, snd_timer_t*, snd_async_callback_t, void*);
extern snd_timer_t* (*snd_async_handler_get_timer_dylibloader_wrapper_asound)( snd_async_handler_t*);
extern int (*snd_timer_poll_descriptors_count_dylibloader_wrapper_asound)( snd_timer_t*);
extern int (*snd_timer_poll_descriptors_dylibloader_wrapper_asound)( snd_timer_t*,struct pollfd*, unsigned int);
extern int (*snd_timer_poll_descriptors_revents_dylibloader_wrapper_asound)( snd_timer_t*,struct pollfd*, unsigned int, unsigned short*);
extern int (*snd_timer_info_dylibloader_wrapper_asound)( snd_timer_t*, snd_timer_info_t*);
extern int (*snd_timer_params_dylibloader_wrapper_asound)( snd_timer_t*, snd_timer_params_t*);
extern int (*snd_timer_status_dylibloader_wrapper_asound)( snd_timer_t*, snd_timer_status_t*);
extern int (*snd_timer_start_dylibloader_wrapper_asound)( snd_timer_t*);
extern int (*snd_timer_stop_dylibloader_wrapper_asound)( snd_timer_t*);
extern int (*snd_timer_continue_dylibloader_wrapper_asound)( snd_timer_t*);
extern ssize_t (*snd_timer_read_dylibloader_wrapper_asound)( snd_timer_t*, void*, size_t);
extern size_t (*snd_timer_id_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_timer_id_malloc_dylibloader_wrapper_asound)( snd_timer_id_t**);
extern void (*snd_timer_id_free_dylibloader_wrapper_asound)( snd_timer_id_t*);
extern void (*snd_timer_id_copy_dylibloader_wrapper_asound)( snd_timer_id_t*,const snd_timer_id_t*);
extern void (*snd_timer_id_set_class_dylibloader_wrapper_asound)( snd_timer_id_t*, int);
extern int (*snd_timer_id_get_class_dylibloader_wrapper_asound)( snd_timer_id_t*);
extern void (*snd_timer_id_set_sclass_dylibloader_wrapper_asound)( snd_timer_id_t*, int);
extern int (*snd_timer_id_get_sclass_dylibloader_wrapper_asound)( snd_timer_id_t*);
extern void (*snd_timer_id_set_card_dylibloader_wrapper_asound)( snd_timer_id_t*, int);
extern int (*snd_timer_id_get_card_dylibloader_wrapper_asound)( snd_timer_id_t*);
extern void (*snd_timer_id_set_device_dylibloader_wrapper_asound)( snd_timer_id_t*, int);
extern int (*snd_timer_id_get_device_dylibloader_wrapper_asound)( snd_timer_id_t*);
extern void (*snd_timer_id_set_subdevice_dylibloader_wrapper_asound)( snd_timer_id_t*, int);
extern int (*snd_timer_id_get_subdevice_dylibloader_wrapper_asound)( snd_timer_id_t*);
extern size_t (*snd_timer_ginfo_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_timer_ginfo_malloc_dylibloader_wrapper_asound)( snd_timer_ginfo_t**);
extern void (*snd_timer_ginfo_free_dylibloader_wrapper_asound)( snd_timer_ginfo_t*);
extern void (*snd_timer_ginfo_copy_dylibloader_wrapper_asound)( snd_timer_ginfo_t*,const snd_timer_ginfo_t*);
extern int (*snd_timer_ginfo_set_tid_dylibloader_wrapper_asound)( snd_timer_ginfo_t*, snd_timer_id_t*);
extern snd_timer_id_t* (*snd_timer_ginfo_get_tid_dylibloader_wrapper_asound)( snd_timer_ginfo_t*);
extern unsigned int (*snd_timer_ginfo_get_flags_dylibloader_wrapper_asound)( snd_timer_ginfo_t*);
extern int (*snd_timer_ginfo_get_card_dylibloader_wrapper_asound)( snd_timer_ginfo_t*);
extern char* (*snd_timer_ginfo_get_id_dylibloader_wrapper_asound)( snd_timer_ginfo_t*);
extern char* (*snd_timer_ginfo_get_name_dylibloader_wrapper_asound)( snd_timer_ginfo_t*);
extern unsigned long (*snd_timer_ginfo_get_resolution_dylibloader_wrapper_asound)( snd_timer_ginfo_t*);
extern unsigned long (*snd_timer_ginfo_get_resolution_min_dylibloader_wrapper_asound)( snd_timer_ginfo_t*);
extern unsigned long (*snd_timer_ginfo_get_resolution_max_dylibloader_wrapper_asound)( snd_timer_ginfo_t*);
extern unsigned int (*snd_timer_ginfo_get_clients_dylibloader_wrapper_asound)( snd_timer_ginfo_t*);
extern size_t (*snd_timer_info_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_timer_info_malloc_dylibloader_wrapper_asound)( snd_timer_info_t**);
extern void (*snd_timer_info_free_dylibloader_wrapper_asound)( snd_timer_info_t*);
extern void (*snd_timer_info_copy_dylibloader_wrapper_asound)( snd_timer_info_t*,const snd_timer_info_t*);
extern int (*snd_timer_info_is_slave_dylibloader_wrapper_asound)( snd_timer_info_t*);
extern int (*snd_timer_info_get_card_dylibloader_wrapper_asound)( snd_timer_info_t*);
extern const char* (*snd_timer_info_get_id_dylibloader_wrapper_asound)( snd_timer_info_t*);
extern const char* (*snd_timer_info_get_name_dylibloader_wrapper_asound)( snd_timer_info_t*);
extern long (*snd_timer_info_get_resolution_dylibloader_wrapper_asound)( snd_timer_info_t*);
extern size_t (*snd_timer_params_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_timer_params_malloc_dylibloader_wrapper_asound)( snd_timer_params_t**);
extern void (*snd_timer_params_free_dylibloader_wrapper_asound)( snd_timer_params_t*);
extern void (*snd_timer_params_copy_dylibloader_wrapper_asound)( snd_timer_params_t*,const snd_timer_params_t*);
extern int (*snd_timer_params_set_auto_start_dylibloader_wrapper_asound)( snd_timer_params_t*, int);
extern int (*snd_timer_params_get_auto_start_dylibloader_wrapper_asound)( snd_timer_params_t*);
extern int (*snd_timer_params_set_exclusive_dylibloader_wrapper_asound)( snd_timer_params_t*, int);
extern int (*snd_timer_params_get_exclusive_dylibloader_wrapper_asound)( snd_timer_params_t*);
extern int (*snd_timer_params_set_early_event_dylibloader_wrapper_asound)( snd_timer_params_t*, int);
extern int (*snd_timer_params_get_early_event_dylibloader_wrapper_asound)( snd_timer_params_t*);
extern void (*snd_timer_params_set_ticks_dylibloader_wrapper_asound)( snd_timer_params_t*, long);
extern long (*snd_timer_params_get_ticks_dylibloader_wrapper_asound)( snd_timer_params_t*);
extern void (*snd_timer_params_set_queue_size_dylibloader_wrapper_asound)( snd_timer_params_t*, long);
extern long (*snd_timer_params_get_queue_size_dylibloader_wrapper_asound)( snd_timer_params_t*);
extern void (*snd_timer_params_set_filter_dylibloader_wrapper_asound)( snd_timer_params_t*, unsigned int);
extern unsigned int (*snd_timer_params_get_filter_dylibloader_wrapper_asound)( snd_timer_params_t*);
extern size_t (*snd_timer_status_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_timer_status_malloc_dylibloader_wrapper_asound)( snd_timer_status_t**);
extern void (*snd_timer_status_free_dylibloader_wrapper_asound)( snd_timer_status_t*);
extern void (*snd_timer_status_copy_dylibloader_wrapper_asound)( snd_timer_status_t*,const snd_timer_status_t*);
extern snd_htimestamp_t (*snd_timer_status_get_timestamp_dylibloader_wrapper_asound)( snd_timer_status_t*);
extern long (*snd_timer_status_get_resolution_dylibloader_wrapper_asound)( snd_timer_status_t*);
extern long (*snd_timer_status_get_lost_dylibloader_wrapper_asound)( snd_timer_status_t*);
extern long (*snd_timer_status_get_overrun_dylibloader_wrapper_asound)( snd_timer_status_t*);
extern long (*snd_timer_status_get_queue_dylibloader_wrapper_asound)( snd_timer_status_t*);
extern long (*snd_timer_info_get_ticks_dylibloader_wrapper_asound)( snd_timer_info_t*);
extern int (*snd_hwdep_open_dylibloader_wrapper_asound)( snd_hwdep_t**,const char*, int);
extern int (*snd_hwdep_close_dylibloader_wrapper_asound)( snd_hwdep_t*);
extern int (*snd_hwdep_poll_descriptors_dylibloader_wrapper_asound)( snd_hwdep_t*,struct pollfd*, unsigned int);
extern int (*snd_hwdep_poll_descriptors_count_dylibloader_wrapper_asound)( snd_hwdep_t*);
extern int (*snd_hwdep_poll_descriptors_revents_dylibloader_wrapper_asound)( snd_hwdep_t*,struct pollfd*, unsigned int, unsigned short*);
extern int (*snd_hwdep_nonblock_dylibloader_wrapper_asound)( snd_hwdep_t*, int);
extern int (*snd_hwdep_info_dylibloader_wrapper_asound)( snd_hwdep_t*, snd_hwdep_info_t*);
extern int (*snd_hwdep_dsp_status_dylibloader_wrapper_asound)( snd_hwdep_t*, snd_hwdep_dsp_status_t*);
extern int (*snd_hwdep_dsp_load_dylibloader_wrapper_asound)( snd_hwdep_t*, snd_hwdep_dsp_image_t*);
extern int (*snd_hwdep_ioctl_dylibloader_wrapper_asound)( snd_hwdep_t*, unsigned int, void*);
extern ssize_t (*snd_hwdep_write_dylibloader_wrapper_asound)( snd_hwdep_t*,const void*, size_t);
extern ssize_t (*snd_hwdep_read_dylibloader_wrapper_asound)( snd_hwdep_t*, void*, size_t);
extern size_t (*snd_hwdep_info_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_hwdep_info_malloc_dylibloader_wrapper_asound)( snd_hwdep_info_t**);
extern void (*snd_hwdep_info_free_dylibloader_wrapper_asound)( snd_hwdep_info_t*);
extern void (*snd_hwdep_info_copy_dylibloader_wrapper_asound)( snd_hwdep_info_t*,const snd_hwdep_info_t*);
extern unsigned int (*snd_hwdep_info_get_device_dylibloader_wrapper_asound)(const snd_hwdep_info_t*);
extern int (*snd_hwdep_info_get_card_dylibloader_wrapper_asound)(const snd_hwdep_info_t*);
extern const char* (*snd_hwdep_info_get_id_dylibloader_wrapper_asound)(const snd_hwdep_info_t*);
extern const char* (*snd_hwdep_info_get_name_dylibloader_wrapper_asound)(const snd_hwdep_info_t*);
extern snd_hwdep_iface_t (*snd_hwdep_info_get_iface_dylibloader_wrapper_asound)(const snd_hwdep_info_t*);
extern void (*snd_hwdep_info_set_device_dylibloader_wrapper_asound)( snd_hwdep_info_t*, unsigned int);
extern size_t (*snd_hwdep_dsp_status_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_hwdep_dsp_status_malloc_dylibloader_wrapper_asound)( snd_hwdep_dsp_status_t**);
extern void (*snd_hwdep_dsp_status_free_dylibloader_wrapper_asound)( snd_hwdep_dsp_status_t*);
extern void (*snd_hwdep_dsp_status_copy_dylibloader_wrapper_asound)( snd_hwdep_dsp_status_t*,const snd_hwdep_dsp_status_t*);
extern unsigned int (*snd_hwdep_dsp_status_get_version_dylibloader_wrapper_asound)(const snd_hwdep_dsp_status_t*);
extern const char* (*snd_hwdep_dsp_status_get_id_dylibloader_wrapper_asound)(const snd_hwdep_dsp_status_t*);
extern unsigned int (*snd_hwdep_dsp_status_get_num_dsps_dylibloader_wrapper_asound)(const snd_hwdep_dsp_status_t*);
extern unsigned int (*snd_hwdep_dsp_status_get_dsp_loaded_dylibloader_wrapper_asound)(const snd_hwdep_dsp_status_t*);
extern unsigned int (*snd_hwdep_dsp_status_get_chip_ready_dylibloader_wrapper_asound)(const snd_hwdep_dsp_status_t*);
extern size_t (*snd_hwdep_dsp_image_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_hwdep_dsp_image_malloc_dylibloader_wrapper_asound)( snd_hwdep_dsp_image_t**);
extern void (*snd_hwdep_dsp_image_free_dylibloader_wrapper_asound)( snd_hwdep_dsp_image_t*);
extern void (*snd_hwdep_dsp_image_copy_dylibloader_wrapper_asound)( snd_hwdep_dsp_image_t*,const snd_hwdep_dsp_image_t*);
extern unsigned int (*snd_hwdep_dsp_image_get_index_dylibloader_wrapper_asound)(const snd_hwdep_dsp_image_t*);
extern const char* (*snd_hwdep_dsp_image_get_name_dylibloader_wrapper_asound)(const snd_hwdep_dsp_image_t*);
extern const void* (*snd_hwdep_dsp_image_get_image_dylibloader_wrapper_asound)(const snd_hwdep_dsp_image_t*);
extern size_t (*snd_hwdep_dsp_image_get_length_dylibloader_wrapper_asound)(const snd_hwdep_dsp_image_t*);
extern void (*snd_hwdep_dsp_image_set_index_dylibloader_wrapper_asound)( snd_hwdep_dsp_image_t*, unsigned int);
extern void (*snd_hwdep_dsp_image_set_name_dylibloader_wrapper_asound)( snd_hwdep_dsp_image_t*,const char*);
extern void (*snd_hwdep_dsp_image_set_image_dylibloader_wrapper_asound)( snd_hwdep_dsp_image_t*, void*);
extern void (*snd_hwdep_dsp_image_set_length_dylibloader_wrapper_asound)( snd_hwdep_dsp_image_t*, size_t);
extern int (*snd_card_load_dylibloader_wrapper_asound)( int);
extern int (*snd_card_next_dylibloader_wrapper_asound)( int*);
extern int (*snd_card_get_index_dylibloader_wrapper_asound)(const char*);
extern int (*snd_card_get_name_dylibloader_wrapper_asound)( int, char**);
extern int (*snd_card_get_longname_dylibloader_wrapper_asound)( int, char**);
extern int (*snd_device_name_hint_dylibloader_wrapper_asound)( int,const char*, void***);
extern int (*snd_device_name_free_hint_dylibloader_wrapper_asound)( void**);
extern char* (*snd_device_name_get_hint_dylibloader_wrapper_asound)(const void*,const char*);
extern int (*snd_ctl_open_dylibloader_wrapper_asound)( snd_ctl_t**,const char*, int);
extern int (*snd_ctl_open_lconf_dylibloader_wrapper_asound)( snd_ctl_t**,const char*, int, snd_config_t*);
extern int (*snd_ctl_open_fallback_dylibloader_wrapper_asound)( snd_ctl_t**, snd_config_t*,const char*,const char*, int);
extern int (*snd_ctl_close_dylibloader_wrapper_asound)( snd_ctl_t*);
extern int (*snd_ctl_nonblock_dylibloader_wrapper_asound)( snd_ctl_t*, int);
extern int (*snd_async_add_ctl_handler_dylibloader_wrapper_asound)( snd_async_handler_t**, snd_ctl_t*, snd_async_callback_t, void*);
extern snd_ctl_t* (*snd_async_handler_get_ctl_dylibloader_wrapper_asound)( snd_async_handler_t*);
extern int (*snd_ctl_poll_descriptors_count_dylibloader_wrapper_asound)( snd_ctl_t*);
extern int (*snd_ctl_poll_descriptors_dylibloader_wrapper_asound)( snd_ctl_t*,struct pollfd*, unsigned int);
extern int (*snd_ctl_poll_descriptors_revents_dylibloader_wrapper_asound)( snd_ctl_t*,struct pollfd*, unsigned int, unsigned short*);
extern int (*snd_ctl_subscribe_events_dylibloader_wrapper_asound)( snd_ctl_t*, int);
extern int (*snd_ctl_card_info_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_card_info_t*);
extern int (*snd_ctl_elem_list_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_list_t*);
extern int (*snd_ctl_elem_info_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_read_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_value_t*);
extern int (*snd_ctl_elem_write_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_value_t*);
extern int (*snd_ctl_elem_lock_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_id_t*);
extern int (*snd_ctl_elem_unlock_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_id_t*);
extern int (*snd_ctl_elem_tlv_read_dylibloader_wrapper_asound)( snd_ctl_t*,const snd_ctl_elem_id_t*, unsigned int*, unsigned int);
extern int (*snd_ctl_elem_tlv_write_dylibloader_wrapper_asound)( snd_ctl_t*,const snd_ctl_elem_id_t*,const unsigned int*);
extern int (*snd_ctl_elem_tlv_command_dylibloader_wrapper_asound)( snd_ctl_t*,const snd_ctl_elem_id_t*,const unsigned int*);
extern int (*snd_ctl_hwdep_next_device_dylibloader_wrapper_asound)( snd_ctl_t*, int*);
extern int (*snd_ctl_hwdep_info_dylibloader_wrapper_asound)( snd_ctl_t*, snd_hwdep_info_t*);
extern int (*snd_ctl_pcm_next_device_dylibloader_wrapper_asound)( snd_ctl_t*, int*);
extern int (*snd_ctl_pcm_info_dylibloader_wrapper_asound)( snd_ctl_t*, snd_pcm_info_t*);
extern int (*snd_ctl_pcm_prefer_subdevice_dylibloader_wrapper_asound)( snd_ctl_t*, int);
extern int (*snd_ctl_rawmidi_next_device_dylibloader_wrapper_asound)( snd_ctl_t*, int*);
extern int (*snd_ctl_rawmidi_info_dylibloader_wrapper_asound)( snd_ctl_t*, snd_rawmidi_info_t*);
extern int (*snd_ctl_rawmidi_prefer_subdevice_dylibloader_wrapper_asound)( snd_ctl_t*, int);
extern int (*snd_ctl_set_power_state_dylibloader_wrapper_asound)( snd_ctl_t*, unsigned int);
extern int (*snd_ctl_get_power_state_dylibloader_wrapper_asound)( snd_ctl_t*, unsigned int*);
extern int (*snd_ctl_read_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_event_t*);
extern int (*snd_ctl_wait_dylibloader_wrapper_asound)( snd_ctl_t*, int);
extern const char* (*snd_ctl_name_dylibloader_wrapper_asound)( snd_ctl_t*);
extern snd_ctl_type_t (*snd_ctl_type_dylibloader_wrapper_asound)( snd_ctl_t*);
extern const char* (*snd_ctl_elem_type_name_dylibloader_wrapper_asound)( snd_ctl_elem_type_t);
extern const char* (*snd_ctl_elem_iface_name_dylibloader_wrapper_asound)( snd_ctl_elem_iface_t);
extern const char* (*snd_ctl_event_type_name_dylibloader_wrapper_asound)( snd_ctl_event_type_t);
extern unsigned int (*snd_ctl_event_elem_get_mask_dylibloader_wrapper_asound)(const snd_ctl_event_t*);
extern unsigned int (*snd_ctl_event_elem_get_numid_dylibloader_wrapper_asound)(const snd_ctl_event_t*);
extern void (*snd_ctl_event_elem_get_id_dylibloader_wrapper_asound)(const snd_ctl_event_t*, snd_ctl_elem_id_t*);
extern snd_ctl_elem_iface_t (*snd_ctl_event_elem_get_interface_dylibloader_wrapper_asound)(const snd_ctl_event_t*);
extern unsigned int (*snd_ctl_event_elem_get_device_dylibloader_wrapper_asound)(const snd_ctl_event_t*);
extern unsigned int (*snd_ctl_event_elem_get_subdevice_dylibloader_wrapper_asound)(const snd_ctl_event_t*);
extern const char* (*snd_ctl_event_elem_get_name_dylibloader_wrapper_asound)(const snd_ctl_event_t*);
extern unsigned int (*snd_ctl_event_elem_get_index_dylibloader_wrapper_asound)(const snd_ctl_event_t*);
extern int (*snd_ctl_elem_list_alloc_space_dylibloader_wrapper_asound)( snd_ctl_elem_list_t*, unsigned int);
extern void (*snd_ctl_elem_list_free_space_dylibloader_wrapper_asound)( snd_ctl_elem_list_t*);
extern char* (*snd_ctl_ascii_elem_id_get_dylibloader_wrapper_asound)( snd_ctl_elem_id_t*);
extern int (*snd_ctl_ascii_elem_id_parse_dylibloader_wrapper_asound)( snd_ctl_elem_id_t*,const char*);
extern int (*snd_ctl_ascii_value_parse_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_value_t*, snd_ctl_elem_info_t*,const char*);
extern size_t (*snd_ctl_elem_id_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_ctl_elem_id_malloc_dylibloader_wrapper_asound)( snd_ctl_elem_id_t**);
extern void (*snd_ctl_elem_id_free_dylibloader_wrapper_asound)( snd_ctl_elem_id_t*);
extern void (*snd_ctl_elem_id_clear_dylibloader_wrapper_asound)( snd_ctl_elem_id_t*);
extern void (*snd_ctl_elem_id_copy_dylibloader_wrapper_asound)( snd_ctl_elem_id_t*,const snd_ctl_elem_id_t*);
extern unsigned int (*snd_ctl_elem_id_get_numid_dylibloader_wrapper_asound)(const snd_ctl_elem_id_t*);
extern snd_ctl_elem_iface_t (*snd_ctl_elem_id_get_interface_dylibloader_wrapper_asound)(const snd_ctl_elem_id_t*);
extern unsigned int (*snd_ctl_elem_id_get_device_dylibloader_wrapper_asound)(const snd_ctl_elem_id_t*);
extern unsigned int (*snd_ctl_elem_id_get_subdevice_dylibloader_wrapper_asound)(const snd_ctl_elem_id_t*);
extern const char* (*snd_ctl_elem_id_get_name_dylibloader_wrapper_asound)(const snd_ctl_elem_id_t*);
extern unsigned int (*snd_ctl_elem_id_get_index_dylibloader_wrapper_asound)(const snd_ctl_elem_id_t*);
extern void (*snd_ctl_elem_id_set_numid_dylibloader_wrapper_asound)( snd_ctl_elem_id_t*, unsigned int);
extern void (*snd_ctl_elem_id_set_interface_dylibloader_wrapper_asound)( snd_ctl_elem_id_t*, snd_ctl_elem_iface_t);
extern void (*snd_ctl_elem_id_set_device_dylibloader_wrapper_asound)( snd_ctl_elem_id_t*, unsigned int);
extern void (*snd_ctl_elem_id_set_subdevice_dylibloader_wrapper_asound)( snd_ctl_elem_id_t*, unsigned int);
extern void (*snd_ctl_elem_id_set_name_dylibloader_wrapper_asound)( snd_ctl_elem_id_t*,const char*);
extern void (*snd_ctl_elem_id_set_index_dylibloader_wrapper_asound)( snd_ctl_elem_id_t*, unsigned int);
extern size_t (*snd_ctl_card_info_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_ctl_card_info_malloc_dylibloader_wrapper_asound)( snd_ctl_card_info_t**);
extern void (*snd_ctl_card_info_free_dylibloader_wrapper_asound)( snd_ctl_card_info_t*);
extern void (*snd_ctl_card_info_clear_dylibloader_wrapper_asound)( snd_ctl_card_info_t*);
extern void (*snd_ctl_card_info_copy_dylibloader_wrapper_asound)( snd_ctl_card_info_t*,const snd_ctl_card_info_t*);
extern int (*snd_ctl_card_info_get_card_dylibloader_wrapper_asound)(const snd_ctl_card_info_t*);
extern const char* (*snd_ctl_card_info_get_id_dylibloader_wrapper_asound)(const snd_ctl_card_info_t*);
extern const char* (*snd_ctl_card_info_get_driver_dylibloader_wrapper_asound)(const snd_ctl_card_info_t*);
extern const char* (*snd_ctl_card_info_get_name_dylibloader_wrapper_asound)(const snd_ctl_card_info_t*);
extern const char* (*snd_ctl_card_info_get_longname_dylibloader_wrapper_asound)(const snd_ctl_card_info_t*);
extern const char* (*snd_ctl_card_info_get_mixername_dylibloader_wrapper_asound)(const snd_ctl_card_info_t*);
extern const char* (*snd_ctl_card_info_get_components_dylibloader_wrapper_asound)(const snd_ctl_card_info_t*);
extern size_t (*snd_ctl_event_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_ctl_event_malloc_dylibloader_wrapper_asound)( snd_ctl_event_t**);
extern void (*snd_ctl_event_free_dylibloader_wrapper_asound)( snd_ctl_event_t*);
extern void (*snd_ctl_event_clear_dylibloader_wrapper_asound)( snd_ctl_event_t*);
extern void (*snd_ctl_event_copy_dylibloader_wrapper_asound)( snd_ctl_event_t*,const snd_ctl_event_t*);
extern snd_ctl_event_type_t (*snd_ctl_event_get_type_dylibloader_wrapper_asound)(const snd_ctl_event_t*);
extern size_t (*snd_ctl_elem_list_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_ctl_elem_list_malloc_dylibloader_wrapper_asound)( snd_ctl_elem_list_t**);
extern void (*snd_ctl_elem_list_free_dylibloader_wrapper_asound)( snd_ctl_elem_list_t*);
extern void (*snd_ctl_elem_list_clear_dylibloader_wrapper_asound)( snd_ctl_elem_list_t*);
extern void (*snd_ctl_elem_list_copy_dylibloader_wrapper_asound)( snd_ctl_elem_list_t*,const snd_ctl_elem_list_t*);
extern void (*snd_ctl_elem_list_set_offset_dylibloader_wrapper_asound)( snd_ctl_elem_list_t*, unsigned int);
extern unsigned int (*snd_ctl_elem_list_get_used_dylibloader_wrapper_asound)(const snd_ctl_elem_list_t*);
extern unsigned int (*snd_ctl_elem_list_get_count_dylibloader_wrapper_asound)(const snd_ctl_elem_list_t*);
extern void (*snd_ctl_elem_list_get_id_dylibloader_wrapper_asound)(const snd_ctl_elem_list_t*, unsigned int, snd_ctl_elem_id_t*);
extern unsigned int (*snd_ctl_elem_list_get_numid_dylibloader_wrapper_asound)(const snd_ctl_elem_list_t*, unsigned int);
extern snd_ctl_elem_iface_t (*snd_ctl_elem_list_get_interface_dylibloader_wrapper_asound)(const snd_ctl_elem_list_t*, unsigned int);
extern unsigned int (*snd_ctl_elem_list_get_device_dylibloader_wrapper_asound)(const snd_ctl_elem_list_t*, unsigned int);
extern unsigned int (*snd_ctl_elem_list_get_subdevice_dylibloader_wrapper_asound)(const snd_ctl_elem_list_t*, unsigned int);
extern const char* (*snd_ctl_elem_list_get_name_dylibloader_wrapper_asound)(const snd_ctl_elem_list_t*, unsigned int);
extern unsigned int (*snd_ctl_elem_list_get_index_dylibloader_wrapper_asound)(const snd_ctl_elem_list_t*, unsigned int);
extern size_t (*snd_ctl_elem_info_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_ctl_elem_info_malloc_dylibloader_wrapper_asound)( snd_ctl_elem_info_t**);
extern void (*snd_ctl_elem_info_free_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*);
extern void (*snd_ctl_elem_info_clear_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*);
extern void (*snd_ctl_elem_info_copy_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*,const snd_ctl_elem_info_t*);
extern snd_ctl_elem_type_t (*snd_ctl_elem_info_get_type_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_is_readable_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_is_writable_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_is_volatile_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_is_inactive_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_is_locked_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_is_tlv_readable_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_is_tlv_writable_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_is_tlv_commandable_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_is_owner_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_is_user_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern pid_t (*snd_ctl_elem_info_get_owner_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern unsigned int (*snd_ctl_elem_info_get_count_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern long (*snd_ctl_elem_info_get_min_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern long (*snd_ctl_elem_info_get_max_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern long (*snd_ctl_elem_info_get_step_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern long long (*snd_ctl_elem_info_get_min64_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern long long (*snd_ctl_elem_info_get_max64_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern long long (*snd_ctl_elem_info_get_step64_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern unsigned int (*snd_ctl_elem_info_get_items_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern void (*snd_ctl_elem_info_set_item_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*, unsigned int);
extern const char* (*snd_ctl_elem_info_get_item_name_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_get_dimensions_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern int (*snd_ctl_elem_info_get_dimension_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*, unsigned int);
extern int (*snd_ctl_elem_info_set_dimension_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*,const int [4]);
extern void (*snd_ctl_elem_info_get_id_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*, snd_ctl_elem_id_t*);
extern unsigned int (*snd_ctl_elem_info_get_numid_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern snd_ctl_elem_iface_t (*snd_ctl_elem_info_get_interface_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern unsigned int (*snd_ctl_elem_info_get_device_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern unsigned int (*snd_ctl_elem_info_get_subdevice_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern const char* (*snd_ctl_elem_info_get_name_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern unsigned int (*snd_ctl_elem_info_get_index_dylibloader_wrapper_asound)(const snd_ctl_elem_info_t*);
extern void (*snd_ctl_elem_info_set_id_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*,const snd_ctl_elem_id_t*);
extern void (*snd_ctl_elem_info_set_numid_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*, unsigned int);
extern void (*snd_ctl_elem_info_set_interface_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*, snd_ctl_elem_iface_t);
extern void (*snd_ctl_elem_info_set_device_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*, unsigned int);
extern void (*snd_ctl_elem_info_set_subdevice_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*, unsigned int);
extern void (*snd_ctl_elem_info_set_name_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*,const char*);
extern void (*snd_ctl_elem_info_set_index_dylibloader_wrapper_asound)( snd_ctl_elem_info_t*, unsigned int);
extern int (*snd_ctl_add_integer_elem_set_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_info_t*, unsigned int, unsigned int, long, long, long);
extern int (*snd_ctl_add_integer64_elem_set_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_info_t*, unsigned int, unsigned int, long long, long long, long long);
extern int (*snd_ctl_add_boolean_elem_set_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_info_t*, unsigned int, unsigned int);
extern int (*snd_ctl_add_enumerated_elem_set_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_info_t*, unsigned int, unsigned int, unsigned int,const char* []);
extern int (*snd_ctl_add_bytes_elem_set_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_info_t*, unsigned int, unsigned int);
extern int (*snd_ctl_elem_add_integer_dylibloader_wrapper_asound)( snd_ctl_t*,const snd_ctl_elem_id_t*, unsigned int, long, long, long);
extern int (*snd_ctl_elem_add_integer64_dylibloader_wrapper_asound)( snd_ctl_t*,const snd_ctl_elem_id_t*, unsigned int, long long, long long, long long);
extern int (*snd_ctl_elem_add_boolean_dylibloader_wrapper_asound)( snd_ctl_t*,const snd_ctl_elem_id_t*, unsigned int);
extern int (*snd_ctl_elem_add_enumerated_dylibloader_wrapper_asound)( snd_ctl_t*,const snd_ctl_elem_id_t*, unsigned int, unsigned int,const char* []);
extern int (*snd_ctl_elem_add_iec958_dylibloader_wrapper_asound)( snd_ctl_t*,const snd_ctl_elem_id_t*);
extern int (*snd_ctl_elem_remove_dylibloader_wrapper_asound)( snd_ctl_t*, snd_ctl_elem_id_t*);
extern size_t (*snd_ctl_elem_value_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_ctl_elem_value_malloc_dylibloader_wrapper_asound)( snd_ctl_elem_value_t**);
extern void (*snd_ctl_elem_value_free_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*);
extern void (*snd_ctl_elem_value_clear_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*);
extern void (*snd_ctl_elem_value_copy_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*,const snd_ctl_elem_value_t*);
extern int (*snd_ctl_elem_value_compare_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*,const snd_ctl_elem_value_t*);
extern void (*snd_ctl_elem_value_get_id_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*, snd_ctl_elem_id_t*);
extern unsigned int (*snd_ctl_elem_value_get_numid_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*);
extern snd_ctl_elem_iface_t (*snd_ctl_elem_value_get_interface_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*);
extern unsigned int (*snd_ctl_elem_value_get_device_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*);
extern unsigned int (*snd_ctl_elem_value_get_subdevice_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*);
extern const char* (*snd_ctl_elem_value_get_name_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*);
extern unsigned int (*snd_ctl_elem_value_get_index_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*);
extern void (*snd_ctl_elem_value_set_id_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*,const snd_ctl_elem_id_t*);
extern void (*snd_ctl_elem_value_set_numid_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*, unsigned int);
extern void (*snd_ctl_elem_value_set_interface_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*, snd_ctl_elem_iface_t);
extern void (*snd_ctl_elem_value_set_device_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*, unsigned int);
extern void (*snd_ctl_elem_value_set_subdevice_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*, unsigned int);
extern void (*snd_ctl_elem_value_set_name_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*,const char*);
extern void (*snd_ctl_elem_value_set_index_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*, unsigned int);
extern int (*snd_ctl_elem_value_get_boolean_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*, unsigned int);
extern long (*snd_ctl_elem_value_get_integer_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*, unsigned int);
extern long long (*snd_ctl_elem_value_get_integer64_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*, unsigned int);
extern unsigned int (*snd_ctl_elem_value_get_enumerated_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*, unsigned int);
extern unsigned char (*snd_ctl_elem_value_get_byte_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*, unsigned int);
extern void (*snd_ctl_elem_value_set_boolean_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*, unsigned int, long);
extern void (*snd_ctl_elem_value_set_integer_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*, unsigned int, long);
extern void (*snd_ctl_elem_value_set_integer64_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*, unsigned int, long long);
extern void (*snd_ctl_elem_value_set_enumerated_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*, unsigned int, unsigned int);
extern void (*snd_ctl_elem_value_set_byte_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*, unsigned int, unsigned char);
extern void (*snd_ctl_elem_set_bytes_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*, void*, size_t);
extern const void* (*snd_ctl_elem_value_get_bytes_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*);
extern void (*snd_ctl_elem_value_get_iec958_dylibloader_wrapper_asound)(const snd_ctl_elem_value_t*, snd_aes_iec958_t*);
extern void (*snd_ctl_elem_value_set_iec958_dylibloader_wrapper_asound)( snd_ctl_elem_value_t*,const snd_aes_iec958_t*);
extern int (*snd_tlv_parse_dB_info_dylibloader_wrapper_asound)( unsigned int*, unsigned int, unsigned int**);
extern int (*snd_tlv_get_dB_range_dylibloader_wrapper_asound)( unsigned int*, long, long, long*, long*);
extern int (*snd_tlv_convert_to_dB_dylibloader_wrapper_asound)( unsigned int*, long, long, long, long*);
extern int (*snd_tlv_convert_from_dB_dylibloader_wrapper_asound)( unsigned int*, long, long, long, long*, int);
extern int (*snd_ctl_get_dB_range_dylibloader_wrapper_asound)( snd_ctl_t*,const snd_ctl_elem_id_t*, long*, long*);
extern int (*snd_ctl_convert_to_dB_dylibloader_wrapper_asound)( snd_ctl_t*,const snd_ctl_elem_id_t*, long, long*);
extern int (*snd_ctl_convert_from_dB_dylibloader_wrapper_asound)( snd_ctl_t*,const snd_ctl_elem_id_t*, long, long*, int);
extern int (*snd_hctl_compare_fast_dylibloader_wrapper_asound)(const snd_hctl_elem_t*,const snd_hctl_elem_t*);
extern int (*snd_hctl_open_dylibloader_wrapper_asound)( snd_hctl_t**,const char*, int);
extern int (*snd_hctl_open_ctl_dylibloader_wrapper_asound)( snd_hctl_t**, snd_ctl_t*);
extern int (*snd_hctl_close_dylibloader_wrapper_asound)( snd_hctl_t*);
extern int (*snd_hctl_nonblock_dylibloader_wrapper_asound)( snd_hctl_t*, int);
extern int (*snd_hctl_poll_descriptors_count_dylibloader_wrapper_asound)( snd_hctl_t*);
extern int (*snd_hctl_poll_descriptors_dylibloader_wrapper_asound)( snd_hctl_t*,struct pollfd*, unsigned int);
extern int (*snd_hctl_poll_descriptors_revents_dylibloader_wrapper_asound)( snd_hctl_t*,struct pollfd*, unsigned int, unsigned short*);
extern unsigned int (*snd_hctl_get_count_dylibloader_wrapper_asound)( snd_hctl_t*);
extern int (*snd_hctl_set_compare_dylibloader_wrapper_asound)( snd_hctl_t*, snd_hctl_compare_t);
extern snd_hctl_elem_t* (*snd_hctl_first_elem_dylibloader_wrapper_asound)( snd_hctl_t*);
extern snd_hctl_elem_t* (*snd_hctl_last_elem_dylibloader_wrapper_asound)( snd_hctl_t*);
extern snd_hctl_elem_t* (*snd_hctl_find_elem_dylibloader_wrapper_asound)( snd_hctl_t*,const snd_ctl_elem_id_t*);
extern void (*snd_hctl_set_callback_dylibloader_wrapper_asound)( snd_hctl_t*, snd_hctl_callback_t);
extern void (*snd_hctl_set_callback_private_dylibloader_wrapper_asound)( snd_hctl_t*, void*);
extern void* (*snd_hctl_get_callback_private_dylibloader_wrapper_asound)( snd_hctl_t*);
extern int (*snd_hctl_load_dylibloader_wrapper_asound)( snd_hctl_t*);
extern int (*snd_hctl_free_dylibloader_wrapper_asound)( snd_hctl_t*);
extern int (*snd_hctl_handle_events_dylibloader_wrapper_asound)( snd_hctl_t*);
extern const char* (*snd_hctl_name_dylibloader_wrapper_asound)( snd_hctl_t*);
extern int (*snd_hctl_wait_dylibloader_wrapper_asound)( snd_hctl_t*, int);
extern snd_ctl_t* (*snd_hctl_ctl_dylibloader_wrapper_asound)( snd_hctl_t*);
extern snd_hctl_elem_t* (*snd_hctl_elem_next_dylibloader_wrapper_asound)( snd_hctl_elem_t*);
extern snd_hctl_elem_t* (*snd_hctl_elem_prev_dylibloader_wrapper_asound)( snd_hctl_elem_t*);
extern int (*snd_hctl_elem_info_dylibloader_wrapper_asound)( snd_hctl_elem_t*, snd_ctl_elem_info_t*);
extern int (*snd_hctl_elem_read_dylibloader_wrapper_asound)( snd_hctl_elem_t*, snd_ctl_elem_value_t*);
extern int (*snd_hctl_elem_write_dylibloader_wrapper_asound)( snd_hctl_elem_t*, snd_ctl_elem_value_t*);
extern int (*snd_hctl_elem_tlv_read_dylibloader_wrapper_asound)( snd_hctl_elem_t*, unsigned int*, unsigned int);
extern int (*snd_hctl_elem_tlv_write_dylibloader_wrapper_asound)( snd_hctl_elem_t*,const unsigned int*);
extern int (*snd_hctl_elem_tlv_command_dylibloader_wrapper_asound)( snd_hctl_elem_t*,const unsigned int*);
extern snd_hctl_t* (*snd_hctl_elem_get_hctl_dylibloader_wrapper_asound)( snd_hctl_elem_t*);
extern void (*snd_hctl_elem_get_id_dylibloader_wrapper_asound)(const snd_hctl_elem_t*, snd_ctl_elem_id_t*);
extern unsigned int (*snd_hctl_elem_get_numid_dylibloader_wrapper_asound)(const snd_hctl_elem_t*);
extern snd_ctl_elem_iface_t (*snd_hctl_elem_get_interface_dylibloader_wrapper_asound)(const snd_hctl_elem_t*);
extern unsigned int (*snd_hctl_elem_get_device_dylibloader_wrapper_asound)(const snd_hctl_elem_t*);
extern unsigned int (*snd_hctl_elem_get_subdevice_dylibloader_wrapper_asound)(const snd_hctl_elem_t*);
extern const char* (*snd_hctl_elem_get_name_dylibloader_wrapper_asound)(const snd_hctl_elem_t*);
extern unsigned int (*snd_hctl_elem_get_index_dylibloader_wrapper_asound)(const snd_hctl_elem_t*);
extern void (*snd_hctl_elem_set_callback_dylibloader_wrapper_asound)( snd_hctl_elem_t*, snd_hctl_elem_callback_t);
extern void* (*snd_hctl_elem_get_callback_private_dylibloader_wrapper_asound)(const snd_hctl_elem_t*);
extern void (*snd_hctl_elem_set_callback_private_dylibloader_wrapper_asound)( snd_hctl_elem_t*, void*);
extern int (*snd_sctl_build_dylibloader_wrapper_asound)( snd_sctl_t**, snd_ctl_t*, snd_config_t*, snd_config_t*, int);
extern int (*snd_sctl_free_dylibloader_wrapper_asound)( snd_sctl_t*);
extern int (*snd_sctl_install_dylibloader_wrapper_asound)( snd_sctl_t*);
extern int (*snd_sctl_remove_dylibloader_wrapper_asound)( snd_sctl_t*);
extern int (*snd_mixer_open_dylibloader_wrapper_asound)( snd_mixer_t**, int);
extern int (*snd_mixer_close_dylibloader_wrapper_asound)( snd_mixer_t*);
extern snd_mixer_elem_t* (*snd_mixer_first_elem_dylibloader_wrapper_asound)( snd_mixer_t*);
extern snd_mixer_elem_t* (*snd_mixer_last_elem_dylibloader_wrapper_asound)( snd_mixer_t*);
extern int (*snd_mixer_handle_events_dylibloader_wrapper_asound)( snd_mixer_t*);
extern int (*snd_mixer_attach_dylibloader_wrapper_asound)( snd_mixer_t*,const char*);
extern int (*snd_mixer_attach_hctl_dylibloader_wrapper_asound)( snd_mixer_t*, snd_hctl_t*);
extern int (*snd_mixer_detach_dylibloader_wrapper_asound)( snd_mixer_t*,const char*);
extern int (*snd_mixer_detach_hctl_dylibloader_wrapper_asound)( snd_mixer_t*, snd_hctl_t*);
extern int (*snd_mixer_get_hctl_dylibloader_wrapper_asound)( snd_mixer_t*,const char*, snd_hctl_t**);
extern int (*snd_mixer_poll_descriptors_count_dylibloader_wrapper_asound)( snd_mixer_t*);
extern int (*snd_mixer_poll_descriptors_dylibloader_wrapper_asound)( snd_mixer_t*,struct pollfd*, unsigned int);
extern int (*snd_mixer_poll_descriptors_revents_dylibloader_wrapper_asound)( snd_mixer_t*,struct pollfd*, unsigned int, unsigned short*);
extern int (*snd_mixer_load_dylibloader_wrapper_asound)( snd_mixer_t*);
extern void (*snd_mixer_free_dylibloader_wrapper_asound)( snd_mixer_t*);
extern int (*snd_mixer_wait_dylibloader_wrapper_asound)( snd_mixer_t*, int);
extern int (*snd_mixer_set_compare_dylibloader_wrapper_asound)( snd_mixer_t*, snd_mixer_compare_t);
extern void (*snd_mixer_set_callback_dylibloader_wrapper_asound)( snd_mixer_t*, snd_mixer_callback_t);
extern void* (*snd_mixer_get_callback_private_dylibloader_wrapper_asound)(const snd_mixer_t*);
extern void (*snd_mixer_set_callback_private_dylibloader_wrapper_asound)( snd_mixer_t*, void*);
extern unsigned int (*snd_mixer_get_count_dylibloader_wrapper_asound)(const snd_mixer_t*);
extern int (*snd_mixer_class_unregister_dylibloader_wrapper_asound)( snd_mixer_class_t*);
extern snd_mixer_elem_t* (*snd_mixer_elem_next_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern snd_mixer_elem_t* (*snd_mixer_elem_prev_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern void (*snd_mixer_elem_set_callback_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_elem_callback_t);
extern void* (*snd_mixer_elem_get_callback_private_dylibloader_wrapper_asound)(const snd_mixer_elem_t*);
extern void (*snd_mixer_elem_set_callback_private_dylibloader_wrapper_asound)( snd_mixer_elem_t*, void*);
extern snd_mixer_elem_type_t (*snd_mixer_elem_get_type_dylibloader_wrapper_asound)(const snd_mixer_elem_t*);
extern int (*snd_mixer_class_register_dylibloader_wrapper_asound)( snd_mixer_class_t*, snd_mixer_t*);
extern int (*snd_mixer_elem_new_dylibloader_wrapper_asound)( snd_mixer_elem_t**, snd_mixer_elem_type_t, int, void*, void*);
extern int (*snd_mixer_elem_add_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_class_t*);
extern int (*snd_mixer_elem_remove_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern void (*snd_mixer_elem_free_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_elem_info_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_elem_value_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_elem_attach_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_hctl_elem_t*);
extern int (*snd_mixer_elem_detach_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_hctl_elem_t*);
extern int (*snd_mixer_elem_empty_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern void* (*snd_mixer_elem_get_private_dylibloader_wrapper_asound)(const snd_mixer_elem_t*);
extern size_t (*snd_mixer_class_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_mixer_class_malloc_dylibloader_wrapper_asound)( snd_mixer_class_t**);
extern void (*snd_mixer_class_free_dylibloader_wrapper_asound)( snd_mixer_class_t*);
extern void (*snd_mixer_class_copy_dylibloader_wrapper_asound)( snd_mixer_class_t*,const snd_mixer_class_t*);
extern snd_mixer_t* (*snd_mixer_class_get_mixer_dylibloader_wrapper_asound)(const snd_mixer_class_t*);
extern snd_mixer_event_t (*snd_mixer_class_get_event_dylibloader_wrapper_asound)(const snd_mixer_class_t*);
extern void* (*snd_mixer_class_get_private_dylibloader_wrapper_asound)(const snd_mixer_class_t*);
extern snd_mixer_compare_t (*snd_mixer_class_get_compare_dylibloader_wrapper_asound)(const snd_mixer_class_t*);
extern int (*snd_mixer_class_set_event_dylibloader_wrapper_asound)( snd_mixer_class_t*, snd_mixer_event_t);
extern int (*snd_mixer_class_set_private_dylibloader_wrapper_asound)( snd_mixer_class_t*, void*);
extern int (*snd_mixer_class_set_private_free_dylibloader_wrapper_asound)( snd_mixer_class_t*, void*);
extern int (*snd_mixer_class_set_compare_dylibloader_wrapper_asound)( snd_mixer_class_t*, snd_mixer_compare_t);
extern const char* (*snd_mixer_selem_channel_name_dylibloader_wrapper_asound)( snd_mixer_selem_channel_id_t);
extern int (*snd_mixer_selem_register_dylibloader_wrapper_asound)( snd_mixer_t*,struct snd_mixer_selem_regopt*, snd_mixer_class_t**);
extern void (*snd_mixer_selem_get_id_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_id_t*);
extern const char* (*snd_mixer_selem_get_name_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern unsigned int (*snd_mixer_selem_get_index_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern snd_mixer_elem_t* (*snd_mixer_find_selem_dylibloader_wrapper_asound)( snd_mixer_t*,const snd_mixer_selem_id_t*);
extern int (*snd_mixer_selem_is_active_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_is_playback_mono_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_playback_channel_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t);
extern int (*snd_mixer_selem_is_capture_mono_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_capture_channel_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t);
extern int (*snd_mixer_selem_get_capture_group_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_common_volume_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_playback_volume_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_playback_volume_joined_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_capture_volume_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_capture_volume_joined_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_common_switch_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_playback_switch_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_playback_switch_joined_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_capture_switch_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_capture_switch_joined_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_has_capture_switch_exclusive_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_ask_playback_vol_dB_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long, long*);
extern int (*snd_mixer_selem_ask_capture_vol_dB_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long, long*);
extern int (*snd_mixer_selem_ask_playback_dB_vol_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long, int, long*);
extern int (*snd_mixer_selem_ask_capture_dB_vol_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long, int, long*);
extern int (*snd_mixer_selem_get_playback_volume_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, long*);
extern int (*snd_mixer_selem_get_capture_volume_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, long*);
extern int (*snd_mixer_selem_get_playback_dB_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, long*);
extern int (*snd_mixer_selem_get_capture_dB_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, long*);
extern int (*snd_mixer_selem_get_playback_switch_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, int*);
extern int (*snd_mixer_selem_get_capture_switch_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, int*);
extern int (*snd_mixer_selem_set_playback_volume_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, long);
extern int (*snd_mixer_selem_set_capture_volume_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, long);
extern int (*snd_mixer_selem_set_playback_dB_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, long, int);
extern int (*snd_mixer_selem_set_capture_dB_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, long, int);
extern int (*snd_mixer_selem_set_playback_volume_all_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long);
extern int (*snd_mixer_selem_set_capture_volume_all_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long);
extern int (*snd_mixer_selem_set_playback_dB_all_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long, int);
extern int (*snd_mixer_selem_set_capture_dB_all_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long, int);
extern int (*snd_mixer_selem_set_playback_switch_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, int);
extern int (*snd_mixer_selem_set_capture_switch_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, int);
extern int (*snd_mixer_selem_set_playback_switch_all_dylibloader_wrapper_asound)( snd_mixer_elem_t*, int);
extern int (*snd_mixer_selem_set_capture_switch_all_dylibloader_wrapper_asound)( snd_mixer_elem_t*, int);
extern int (*snd_mixer_selem_get_playback_volume_range_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long*, long*);
extern int (*snd_mixer_selem_get_playback_dB_range_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long*, long*);
extern int (*snd_mixer_selem_set_playback_volume_range_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long, long);
extern int (*snd_mixer_selem_get_capture_volume_range_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long*, long*);
extern int (*snd_mixer_selem_get_capture_dB_range_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long*, long*);
extern int (*snd_mixer_selem_set_capture_volume_range_dylibloader_wrapper_asound)( snd_mixer_elem_t*, long, long);
extern int (*snd_mixer_selem_is_enumerated_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_is_enum_playback_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_is_enum_capture_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_get_enum_items_dylibloader_wrapper_asound)( snd_mixer_elem_t*);
extern int (*snd_mixer_selem_get_enum_item_name_dylibloader_wrapper_asound)( snd_mixer_elem_t*, unsigned int, size_t, char*);
extern int (*snd_mixer_selem_get_enum_item_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, unsigned int*);
extern int (*snd_mixer_selem_set_enum_item_dylibloader_wrapper_asound)( snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, unsigned int);
extern size_t (*snd_mixer_selem_id_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_mixer_selem_id_malloc_dylibloader_wrapper_asound)( snd_mixer_selem_id_t**);
extern void (*snd_mixer_selem_id_free_dylibloader_wrapper_asound)( snd_mixer_selem_id_t*);
extern void (*snd_mixer_selem_id_copy_dylibloader_wrapper_asound)( snd_mixer_selem_id_t*,const snd_mixer_selem_id_t*);
extern const char* (*snd_mixer_selem_id_get_name_dylibloader_wrapper_asound)(const snd_mixer_selem_id_t*);
extern unsigned int (*snd_mixer_selem_id_get_index_dylibloader_wrapper_asound)(const snd_mixer_selem_id_t*);
extern void (*snd_mixer_selem_id_set_name_dylibloader_wrapper_asound)( snd_mixer_selem_id_t*,const char*);
extern void (*snd_mixer_selem_id_set_index_dylibloader_wrapper_asound)( snd_mixer_selem_id_t*, unsigned int);
extern int (*snd_seq_open_dylibloader_wrapper_asound)( snd_seq_t**,const char*, int, int);
extern int (*snd_seq_open_lconf_dylibloader_wrapper_asound)( snd_seq_t**,const char*, int, int, snd_config_t*);
extern const char* (*snd_seq_name_dylibloader_wrapper_asound)( snd_seq_t*);
extern snd_seq_type_t (*snd_seq_type_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_seq_close_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_seq_poll_descriptors_count_dylibloader_wrapper_asound)( snd_seq_t*, short);
extern int (*snd_seq_poll_descriptors_dylibloader_wrapper_asound)( snd_seq_t*,struct pollfd*, unsigned int, short);
extern int (*snd_seq_poll_descriptors_revents_dylibloader_wrapper_asound)( snd_seq_t*,struct pollfd*, unsigned int, unsigned short*);
extern int (*snd_seq_nonblock_dylibloader_wrapper_asound)( snd_seq_t*, int);
extern int (*snd_seq_client_id_dylibloader_wrapper_asound)( snd_seq_t*);
extern size_t (*snd_seq_get_output_buffer_size_dylibloader_wrapper_asound)( snd_seq_t*);
extern size_t (*snd_seq_get_input_buffer_size_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_seq_set_output_buffer_size_dylibloader_wrapper_asound)( snd_seq_t*, size_t);
extern int (*snd_seq_set_input_buffer_size_dylibloader_wrapper_asound)( snd_seq_t*, size_t);
extern size_t (*snd_seq_system_info_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_seq_system_info_malloc_dylibloader_wrapper_asound)( snd_seq_system_info_t**);
extern void (*snd_seq_system_info_free_dylibloader_wrapper_asound)( snd_seq_system_info_t*);
extern void (*snd_seq_system_info_copy_dylibloader_wrapper_asound)( snd_seq_system_info_t*,const snd_seq_system_info_t*);
extern int (*snd_seq_system_info_get_queues_dylibloader_wrapper_asound)(const snd_seq_system_info_t*);
extern int (*snd_seq_system_info_get_clients_dylibloader_wrapper_asound)(const snd_seq_system_info_t*);
extern int (*snd_seq_system_info_get_ports_dylibloader_wrapper_asound)(const snd_seq_system_info_t*);
extern int (*snd_seq_system_info_get_channels_dylibloader_wrapper_asound)(const snd_seq_system_info_t*);
extern int (*snd_seq_system_info_get_cur_clients_dylibloader_wrapper_asound)(const snd_seq_system_info_t*);
extern int (*snd_seq_system_info_get_cur_queues_dylibloader_wrapper_asound)(const snd_seq_system_info_t*);
extern int (*snd_seq_system_info_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_system_info_t*);
extern size_t (*snd_seq_client_info_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_seq_client_info_malloc_dylibloader_wrapper_asound)( snd_seq_client_info_t**);
extern void (*snd_seq_client_info_free_dylibloader_wrapper_asound)( snd_seq_client_info_t*);
extern void (*snd_seq_client_info_copy_dylibloader_wrapper_asound)( snd_seq_client_info_t*,const snd_seq_client_info_t*);
extern int (*snd_seq_client_info_get_client_dylibloader_wrapper_asound)(const snd_seq_client_info_t*);
extern snd_seq_client_type_t (*snd_seq_client_info_get_type_dylibloader_wrapper_asound)(const snd_seq_client_info_t*);
extern const char* (*snd_seq_client_info_get_name_dylibloader_wrapper_asound)( snd_seq_client_info_t*);
extern int (*snd_seq_client_info_get_broadcast_filter_dylibloader_wrapper_asound)(const snd_seq_client_info_t*);
extern int (*snd_seq_client_info_get_error_bounce_dylibloader_wrapper_asound)(const snd_seq_client_info_t*);
extern int (*snd_seq_client_info_get_card_dylibloader_wrapper_asound)(const snd_seq_client_info_t*);
extern int (*snd_seq_client_info_get_pid_dylibloader_wrapper_asound)(const snd_seq_client_info_t*);
extern const unsigned char* (*snd_seq_client_info_get_event_filter_dylibloader_wrapper_asound)(const snd_seq_client_info_t*);
extern int (*snd_seq_client_info_get_num_ports_dylibloader_wrapper_asound)(const snd_seq_client_info_t*);
extern int (*snd_seq_client_info_get_event_lost_dylibloader_wrapper_asound)(const snd_seq_client_info_t*);
extern void (*snd_seq_client_info_set_client_dylibloader_wrapper_asound)( snd_seq_client_info_t*, int);
extern void (*snd_seq_client_info_set_name_dylibloader_wrapper_asound)( snd_seq_client_info_t*,const char*);
extern void (*snd_seq_client_info_set_broadcast_filter_dylibloader_wrapper_asound)( snd_seq_client_info_t*, int);
extern void (*snd_seq_client_info_set_error_bounce_dylibloader_wrapper_asound)( snd_seq_client_info_t*, int);
extern void (*snd_seq_client_info_set_event_filter_dylibloader_wrapper_asound)( snd_seq_client_info_t*, unsigned char*);
extern void (*snd_seq_client_info_event_filter_clear_dylibloader_wrapper_asound)( snd_seq_client_info_t*);
extern void (*snd_seq_client_info_event_filter_add_dylibloader_wrapper_asound)( snd_seq_client_info_t*, int);
extern void (*snd_seq_client_info_event_filter_del_dylibloader_wrapper_asound)( snd_seq_client_info_t*, int);
extern int (*snd_seq_client_info_event_filter_check_dylibloader_wrapper_asound)( snd_seq_client_info_t*, int);
extern int (*snd_seq_get_client_info_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_client_info_t*);
extern int (*snd_seq_get_any_client_info_dylibloader_wrapper_asound)( snd_seq_t*, int, snd_seq_client_info_t*);
extern int (*snd_seq_set_client_info_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_client_info_t*);
extern int (*snd_seq_query_next_client_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_client_info_t*);
extern size_t (*snd_seq_client_pool_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_seq_client_pool_malloc_dylibloader_wrapper_asound)( snd_seq_client_pool_t**);
extern void (*snd_seq_client_pool_free_dylibloader_wrapper_asound)( snd_seq_client_pool_t*);
extern void (*snd_seq_client_pool_copy_dylibloader_wrapper_asound)( snd_seq_client_pool_t*,const snd_seq_client_pool_t*);
extern int (*snd_seq_client_pool_get_client_dylibloader_wrapper_asound)(const snd_seq_client_pool_t*);
extern size_t (*snd_seq_client_pool_get_output_pool_dylibloader_wrapper_asound)(const snd_seq_client_pool_t*);
extern size_t (*snd_seq_client_pool_get_input_pool_dylibloader_wrapper_asound)(const snd_seq_client_pool_t*);
extern size_t (*snd_seq_client_pool_get_output_room_dylibloader_wrapper_asound)(const snd_seq_client_pool_t*);
extern size_t (*snd_seq_client_pool_get_output_free_dylibloader_wrapper_asound)(const snd_seq_client_pool_t*);
extern size_t (*snd_seq_client_pool_get_input_free_dylibloader_wrapper_asound)(const snd_seq_client_pool_t*);
extern void (*snd_seq_client_pool_set_output_pool_dylibloader_wrapper_asound)( snd_seq_client_pool_t*, size_t);
extern void (*snd_seq_client_pool_set_input_pool_dylibloader_wrapper_asound)( snd_seq_client_pool_t*, size_t);
extern void (*snd_seq_client_pool_set_output_room_dylibloader_wrapper_asound)( snd_seq_client_pool_t*, size_t);
extern int (*snd_seq_get_client_pool_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_client_pool_t*);
extern int (*snd_seq_set_client_pool_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_client_pool_t*);
extern size_t (*snd_seq_port_info_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_seq_port_info_malloc_dylibloader_wrapper_asound)( snd_seq_port_info_t**);
extern void (*snd_seq_port_info_free_dylibloader_wrapper_asound)( snd_seq_port_info_t*);
extern void (*snd_seq_port_info_copy_dylibloader_wrapper_asound)( snd_seq_port_info_t*,const snd_seq_port_info_t*);
extern int (*snd_seq_port_info_get_client_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern int (*snd_seq_port_info_get_port_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern const snd_seq_addr_t* (*snd_seq_port_info_get_addr_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern const char* (*snd_seq_port_info_get_name_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern unsigned int (*snd_seq_port_info_get_capability_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern unsigned int (*snd_seq_port_info_get_type_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern int (*snd_seq_port_info_get_midi_channels_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern int (*snd_seq_port_info_get_midi_voices_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern int (*snd_seq_port_info_get_synth_voices_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern int (*snd_seq_port_info_get_read_use_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern int (*snd_seq_port_info_get_write_use_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern int (*snd_seq_port_info_get_port_specified_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern int (*snd_seq_port_info_get_timestamping_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern int (*snd_seq_port_info_get_timestamp_real_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern int (*snd_seq_port_info_get_timestamp_queue_dylibloader_wrapper_asound)(const snd_seq_port_info_t*);
extern void (*snd_seq_port_info_set_client_dylibloader_wrapper_asound)( snd_seq_port_info_t*, int);
extern void (*snd_seq_port_info_set_port_dylibloader_wrapper_asound)( snd_seq_port_info_t*, int);
extern void (*snd_seq_port_info_set_addr_dylibloader_wrapper_asound)( snd_seq_port_info_t*,const snd_seq_addr_t*);
extern void (*snd_seq_port_info_set_name_dylibloader_wrapper_asound)( snd_seq_port_info_t*,const char*);
extern void (*snd_seq_port_info_set_capability_dylibloader_wrapper_asound)( snd_seq_port_info_t*, unsigned int);
extern void (*snd_seq_port_info_set_type_dylibloader_wrapper_asound)( snd_seq_port_info_t*, unsigned int);
extern void (*snd_seq_port_info_set_midi_channels_dylibloader_wrapper_asound)( snd_seq_port_info_t*, int);
extern void (*snd_seq_port_info_set_midi_voices_dylibloader_wrapper_asound)( snd_seq_port_info_t*, int);
extern void (*snd_seq_port_info_set_synth_voices_dylibloader_wrapper_asound)( snd_seq_port_info_t*, int);
extern void (*snd_seq_port_info_set_port_specified_dylibloader_wrapper_asound)( snd_seq_port_info_t*, int);
extern void (*snd_seq_port_info_set_timestamping_dylibloader_wrapper_asound)( snd_seq_port_info_t*, int);
extern void (*snd_seq_port_info_set_timestamp_real_dylibloader_wrapper_asound)( snd_seq_port_info_t*, int);
extern void (*snd_seq_port_info_set_timestamp_queue_dylibloader_wrapper_asound)( snd_seq_port_info_t*, int);
extern int (*snd_seq_create_port_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_port_info_t*);
extern int (*snd_seq_delete_port_dylibloader_wrapper_asound)( snd_seq_t*, int);
extern int (*snd_seq_get_port_info_dylibloader_wrapper_asound)( snd_seq_t*, int, snd_seq_port_info_t*);
extern int (*snd_seq_get_any_port_info_dylibloader_wrapper_asound)( snd_seq_t*, int, int, snd_seq_port_info_t*);
extern int (*snd_seq_set_port_info_dylibloader_wrapper_asound)( snd_seq_t*, int, snd_seq_port_info_t*);
extern int (*snd_seq_query_next_port_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_port_info_t*);
extern size_t (*snd_seq_port_subscribe_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_seq_port_subscribe_malloc_dylibloader_wrapper_asound)( snd_seq_port_subscribe_t**);
extern void (*snd_seq_port_subscribe_free_dylibloader_wrapper_asound)( snd_seq_port_subscribe_t*);
extern void (*snd_seq_port_subscribe_copy_dylibloader_wrapper_asound)( snd_seq_port_subscribe_t*,const snd_seq_port_subscribe_t*);
extern const snd_seq_addr_t* (*snd_seq_port_subscribe_get_sender_dylibloader_wrapper_asound)(const snd_seq_port_subscribe_t*);
extern const snd_seq_addr_t* (*snd_seq_port_subscribe_get_dest_dylibloader_wrapper_asound)(const snd_seq_port_subscribe_t*);
extern int (*snd_seq_port_subscribe_get_queue_dylibloader_wrapper_asound)(const snd_seq_port_subscribe_t*);
extern int (*snd_seq_port_subscribe_get_exclusive_dylibloader_wrapper_asound)(const snd_seq_port_subscribe_t*);
extern int (*snd_seq_port_subscribe_get_time_update_dylibloader_wrapper_asound)(const snd_seq_port_subscribe_t*);
extern int (*snd_seq_port_subscribe_get_time_real_dylibloader_wrapper_asound)(const snd_seq_port_subscribe_t*);
extern void (*snd_seq_port_subscribe_set_sender_dylibloader_wrapper_asound)( snd_seq_port_subscribe_t*,const snd_seq_addr_t*);
extern void (*snd_seq_port_subscribe_set_dest_dylibloader_wrapper_asound)( snd_seq_port_subscribe_t*,const snd_seq_addr_t*);
extern void (*snd_seq_port_subscribe_set_queue_dylibloader_wrapper_asound)( snd_seq_port_subscribe_t*, int);
extern void (*snd_seq_port_subscribe_set_exclusive_dylibloader_wrapper_asound)( snd_seq_port_subscribe_t*, int);
extern void (*snd_seq_port_subscribe_set_time_update_dylibloader_wrapper_asound)( snd_seq_port_subscribe_t*, int);
extern void (*snd_seq_port_subscribe_set_time_real_dylibloader_wrapper_asound)( snd_seq_port_subscribe_t*, int);
extern int (*snd_seq_get_port_subscription_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_port_subscribe_t*);
extern int (*snd_seq_subscribe_port_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_port_subscribe_t*);
extern int (*snd_seq_unsubscribe_port_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_port_subscribe_t*);
extern size_t (*snd_seq_query_subscribe_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_seq_query_subscribe_malloc_dylibloader_wrapper_asound)( snd_seq_query_subscribe_t**);
extern void (*snd_seq_query_subscribe_free_dylibloader_wrapper_asound)( snd_seq_query_subscribe_t*);
extern void (*snd_seq_query_subscribe_copy_dylibloader_wrapper_asound)( snd_seq_query_subscribe_t*,const snd_seq_query_subscribe_t*);
extern int (*snd_seq_query_subscribe_get_client_dylibloader_wrapper_asound)(const snd_seq_query_subscribe_t*);
extern int (*snd_seq_query_subscribe_get_port_dylibloader_wrapper_asound)(const snd_seq_query_subscribe_t*);
extern const snd_seq_addr_t* (*snd_seq_query_subscribe_get_root_dylibloader_wrapper_asound)(const snd_seq_query_subscribe_t*);
extern snd_seq_query_subs_type_t (*snd_seq_query_subscribe_get_type_dylibloader_wrapper_asound)(const snd_seq_query_subscribe_t*);
extern int (*snd_seq_query_subscribe_get_index_dylibloader_wrapper_asound)(const snd_seq_query_subscribe_t*);
extern int (*snd_seq_query_subscribe_get_num_subs_dylibloader_wrapper_asound)(const snd_seq_query_subscribe_t*);
extern const snd_seq_addr_t* (*snd_seq_query_subscribe_get_addr_dylibloader_wrapper_asound)(const snd_seq_query_subscribe_t*);
extern int (*snd_seq_query_subscribe_get_queue_dylibloader_wrapper_asound)(const snd_seq_query_subscribe_t*);
extern int (*snd_seq_query_subscribe_get_exclusive_dylibloader_wrapper_asound)(const snd_seq_query_subscribe_t*);
extern int (*snd_seq_query_subscribe_get_time_update_dylibloader_wrapper_asound)(const snd_seq_query_subscribe_t*);
extern int (*snd_seq_query_subscribe_get_time_real_dylibloader_wrapper_asound)(const snd_seq_query_subscribe_t*);
extern void (*snd_seq_query_subscribe_set_client_dylibloader_wrapper_asound)( snd_seq_query_subscribe_t*, int);
extern void (*snd_seq_query_subscribe_set_port_dylibloader_wrapper_asound)( snd_seq_query_subscribe_t*, int);
extern void (*snd_seq_query_subscribe_set_root_dylibloader_wrapper_asound)( snd_seq_query_subscribe_t*,const snd_seq_addr_t*);
extern void (*snd_seq_query_subscribe_set_type_dylibloader_wrapper_asound)( snd_seq_query_subscribe_t*, snd_seq_query_subs_type_t);
extern void (*snd_seq_query_subscribe_set_index_dylibloader_wrapper_asound)( snd_seq_query_subscribe_t*, int);
extern int (*snd_seq_query_port_subscribers_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_query_subscribe_t*);
extern size_t (*snd_seq_queue_info_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_seq_queue_info_malloc_dylibloader_wrapper_asound)( snd_seq_queue_info_t**);
extern void (*snd_seq_queue_info_free_dylibloader_wrapper_asound)( snd_seq_queue_info_t*);
extern void (*snd_seq_queue_info_copy_dylibloader_wrapper_asound)( snd_seq_queue_info_t*,const snd_seq_queue_info_t*);
extern int (*snd_seq_queue_info_get_queue_dylibloader_wrapper_asound)(const snd_seq_queue_info_t*);
extern const char* (*snd_seq_queue_info_get_name_dylibloader_wrapper_asound)(const snd_seq_queue_info_t*);
extern int (*snd_seq_queue_info_get_owner_dylibloader_wrapper_asound)(const snd_seq_queue_info_t*);
extern int (*snd_seq_queue_info_get_locked_dylibloader_wrapper_asound)(const snd_seq_queue_info_t*);
extern unsigned int (*snd_seq_queue_info_get_flags_dylibloader_wrapper_asound)(const snd_seq_queue_info_t*);
extern void (*snd_seq_queue_info_set_name_dylibloader_wrapper_asound)( snd_seq_queue_info_t*,const char*);
extern void (*snd_seq_queue_info_set_owner_dylibloader_wrapper_asound)( snd_seq_queue_info_t*, int);
extern void (*snd_seq_queue_info_set_locked_dylibloader_wrapper_asound)( snd_seq_queue_info_t*, int);
extern void (*snd_seq_queue_info_set_flags_dylibloader_wrapper_asound)( snd_seq_queue_info_t*, unsigned int);
extern int (*snd_seq_create_queue_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_queue_info_t*);
extern int (*snd_seq_alloc_named_queue_dylibloader_wrapper_asound)( snd_seq_t*,const char*);
extern int (*snd_seq_alloc_queue_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_seq_free_queue_dylibloader_wrapper_asound)( snd_seq_t*, int);
extern int (*snd_seq_get_queue_info_dylibloader_wrapper_asound)( snd_seq_t*, int, snd_seq_queue_info_t*);
extern int (*snd_seq_set_queue_info_dylibloader_wrapper_asound)( snd_seq_t*, int, snd_seq_queue_info_t*);
extern int (*snd_seq_query_named_queue_dylibloader_wrapper_asound)( snd_seq_t*,const char*);
extern int (*snd_seq_get_queue_usage_dylibloader_wrapper_asound)( snd_seq_t*, int);
extern int (*snd_seq_set_queue_usage_dylibloader_wrapper_asound)( snd_seq_t*, int, int);
extern size_t (*snd_seq_queue_status_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_seq_queue_status_malloc_dylibloader_wrapper_asound)( snd_seq_queue_status_t**);
extern void (*snd_seq_queue_status_free_dylibloader_wrapper_asound)( snd_seq_queue_status_t*);
extern void (*snd_seq_queue_status_copy_dylibloader_wrapper_asound)( snd_seq_queue_status_t*,const snd_seq_queue_status_t*);
extern int (*snd_seq_queue_status_get_queue_dylibloader_wrapper_asound)(const snd_seq_queue_status_t*);
extern int (*snd_seq_queue_status_get_events_dylibloader_wrapper_asound)(const snd_seq_queue_status_t*);
extern snd_seq_tick_time_t (*snd_seq_queue_status_get_tick_time_dylibloader_wrapper_asound)(const snd_seq_queue_status_t*);
extern const snd_seq_real_time_t* (*snd_seq_queue_status_get_real_time_dylibloader_wrapper_asound)(const snd_seq_queue_status_t*);
extern unsigned int (*snd_seq_queue_status_get_status_dylibloader_wrapper_asound)(const snd_seq_queue_status_t*);
extern int (*snd_seq_get_queue_status_dylibloader_wrapper_asound)( snd_seq_t*, int, snd_seq_queue_status_t*);
extern size_t (*snd_seq_queue_tempo_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_seq_queue_tempo_malloc_dylibloader_wrapper_asound)( snd_seq_queue_tempo_t**);
extern void (*snd_seq_queue_tempo_free_dylibloader_wrapper_asound)( snd_seq_queue_tempo_t*);
extern void (*snd_seq_queue_tempo_copy_dylibloader_wrapper_asound)( snd_seq_queue_tempo_t*,const snd_seq_queue_tempo_t*);
extern int (*snd_seq_queue_tempo_get_queue_dylibloader_wrapper_asound)(const snd_seq_queue_tempo_t*);
extern unsigned int (*snd_seq_queue_tempo_get_tempo_dylibloader_wrapper_asound)(const snd_seq_queue_tempo_t*);
extern int (*snd_seq_queue_tempo_get_ppq_dylibloader_wrapper_asound)(const snd_seq_queue_tempo_t*);
extern unsigned int (*snd_seq_queue_tempo_get_skew_dylibloader_wrapper_asound)(const snd_seq_queue_tempo_t*);
extern unsigned int (*snd_seq_queue_tempo_get_skew_base_dylibloader_wrapper_asound)(const snd_seq_queue_tempo_t*);
extern void (*snd_seq_queue_tempo_set_tempo_dylibloader_wrapper_asound)( snd_seq_queue_tempo_t*, unsigned int);
extern void (*snd_seq_queue_tempo_set_ppq_dylibloader_wrapper_asound)( snd_seq_queue_tempo_t*, int);
extern void (*snd_seq_queue_tempo_set_skew_dylibloader_wrapper_asound)( snd_seq_queue_tempo_t*, unsigned int);
extern void (*snd_seq_queue_tempo_set_skew_base_dylibloader_wrapper_asound)( snd_seq_queue_tempo_t*, unsigned int);
extern int (*snd_seq_get_queue_tempo_dylibloader_wrapper_asound)( snd_seq_t*, int, snd_seq_queue_tempo_t*);
extern int (*snd_seq_set_queue_tempo_dylibloader_wrapper_asound)( snd_seq_t*, int, snd_seq_queue_tempo_t*);
extern size_t (*snd_seq_queue_timer_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_seq_queue_timer_malloc_dylibloader_wrapper_asound)( snd_seq_queue_timer_t**);
extern void (*snd_seq_queue_timer_free_dylibloader_wrapper_asound)( snd_seq_queue_timer_t*);
extern void (*snd_seq_queue_timer_copy_dylibloader_wrapper_asound)( snd_seq_queue_timer_t*,const snd_seq_queue_timer_t*);
extern int (*snd_seq_queue_timer_get_queue_dylibloader_wrapper_asound)(const snd_seq_queue_timer_t*);
extern snd_seq_queue_timer_type_t (*snd_seq_queue_timer_get_type_dylibloader_wrapper_asound)(const snd_seq_queue_timer_t*);
extern const snd_timer_id_t* (*snd_seq_queue_timer_get_id_dylibloader_wrapper_asound)(const snd_seq_queue_timer_t*);
extern unsigned int (*snd_seq_queue_timer_get_resolution_dylibloader_wrapper_asound)(const snd_seq_queue_timer_t*);
extern void (*snd_seq_queue_timer_set_type_dylibloader_wrapper_asound)( snd_seq_queue_timer_t*, snd_seq_queue_timer_type_t);
extern void (*snd_seq_queue_timer_set_id_dylibloader_wrapper_asound)( snd_seq_queue_timer_t*,const snd_timer_id_t*);
extern void (*snd_seq_queue_timer_set_resolution_dylibloader_wrapper_asound)( snd_seq_queue_timer_t*, unsigned int);
extern int (*snd_seq_get_queue_timer_dylibloader_wrapper_asound)( snd_seq_t*, int, snd_seq_queue_timer_t*);
extern int (*snd_seq_set_queue_timer_dylibloader_wrapper_asound)( snd_seq_t*, int, snd_seq_queue_timer_t*);
extern int (*snd_seq_free_event_dylibloader_wrapper_asound)( snd_seq_event_t*);
extern ssize_t (*snd_seq_event_length_dylibloader_wrapper_asound)( snd_seq_event_t*);
extern int (*snd_seq_event_output_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_event_t*);
extern int (*snd_seq_event_output_buffer_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_event_t*);
extern int (*snd_seq_event_output_direct_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_event_t*);
extern int (*snd_seq_event_input_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_event_t**);
extern int (*snd_seq_event_input_pending_dylibloader_wrapper_asound)( snd_seq_t*, int);
extern int (*snd_seq_drain_output_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_seq_event_output_pending_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_seq_extract_output_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_event_t**);
extern int (*snd_seq_drop_output_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_seq_drop_output_buffer_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_seq_drop_input_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_seq_drop_input_buffer_dylibloader_wrapper_asound)( snd_seq_t*);
extern size_t (*snd_seq_remove_events_sizeof_dylibloader_wrapper_asound)( void);
extern int (*snd_seq_remove_events_malloc_dylibloader_wrapper_asound)( snd_seq_remove_events_t**);
extern void (*snd_seq_remove_events_free_dylibloader_wrapper_asound)( snd_seq_remove_events_t*);
extern void (*snd_seq_remove_events_copy_dylibloader_wrapper_asound)( snd_seq_remove_events_t*,const snd_seq_remove_events_t*);
extern unsigned int (*snd_seq_remove_events_get_condition_dylibloader_wrapper_asound)(const snd_seq_remove_events_t*);
extern int (*snd_seq_remove_events_get_queue_dylibloader_wrapper_asound)(const snd_seq_remove_events_t*);
extern const snd_seq_timestamp_t* (*snd_seq_remove_events_get_time_dylibloader_wrapper_asound)(const snd_seq_remove_events_t*);
extern const snd_seq_addr_t* (*snd_seq_remove_events_get_dest_dylibloader_wrapper_asound)(const snd_seq_remove_events_t*);
extern int (*snd_seq_remove_events_get_channel_dylibloader_wrapper_asound)(const snd_seq_remove_events_t*);
extern int (*snd_seq_remove_events_get_event_type_dylibloader_wrapper_asound)(const snd_seq_remove_events_t*);
extern int (*snd_seq_remove_events_get_tag_dylibloader_wrapper_asound)(const snd_seq_remove_events_t*);
extern void (*snd_seq_remove_events_set_condition_dylibloader_wrapper_asound)( snd_seq_remove_events_t*, unsigned int);
extern void (*snd_seq_remove_events_set_queue_dylibloader_wrapper_asound)( snd_seq_remove_events_t*, int);
extern void (*snd_seq_remove_events_set_time_dylibloader_wrapper_asound)( snd_seq_remove_events_t*,const snd_seq_timestamp_t*);
extern void (*snd_seq_remove_events_set_dest_dylibloader_wrapper_asound)( snd_seq_remove_events_t*,const snd_seq_addr_t*);
extern void (*snd_seq_remove_events_set_channel_dylibloader_wrapper_asound)( snd_seq_remove_events_t*, int);
extern void (*snd_seq_remove_events_set_event_type_dylibloader_wrapper_asound)( snd_seq_remove_events_t*, int);
extern void (*snd_seq_remove_events_set_tag_dylibloader_wrapper_asound)( snd_seq_remove_events_t*, int);
extern int (*snd_seq_remove_events_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_remove_events_t*);
extern void (*snd_seq_set_bit_dylibloader_wrapper_asound)( int, void*);
extern void (*snd_seq_unset_bit_dylibloader_wrapper_asound)( int, void*);
extern int (*snd_seq_change_bit_dylibloader_wrapper_asound)( int, void*);
extern int (*snd_seq_get_bit_dylibloader_wrapper_asound)( int, void*);
extern int (*snd_seq_control_queue_dylibloader_wrapper_asound)( snd_seq_t*, int, int, int, snd_seq_event_t*);
extern int (*snd_seq_create_simple_port_dylibloader_wrapper_asound)( snd_seq_t*,const char*, unsigned int, unsigned int);
extern int (*snd_seq_delete_simple_port_dylibloader_wrapper_asound)( snd_seq_t*, int);
extern int (*snd_seq_connect_from_dylibloader_wrapper_asound)( snd_seq_t*, int, int, int);
extern int (*snd_seq_connect_to_dylibloader_wrapper_asound)( snd_seq_t*, int, int, int);
extern int (*snd_seq_disconnect_from_dylibloader_wrapper_asound)( snd_seq_t*, int, int, int);
extern int (*snd_seq_disconnect_to_dylibloader_wrapper_asound)( snd_seq_t*, int, int, int);
extern int (*snd_seq_set_client_name_dylibloader_wrapper_asound)( snd_seq_t*,const char*);
extern int (*snd_seq_set_client_event_filter_dylibloader_wrapper_asound)( snd_seq_t*, int);
extern int (*snd_seq_set_client_pool_output_dylibloader_wrapper_asound)( snd_seq_t*, size_t);
extern int (*snd_seq_set_client_pool_output_room_dylibloader_wrapper_asound)( snd_seq_t*, size_t);
extern int (*snd_seq_set_client_pool_input_dylibloader_wrapper_asound)( snd_seq_t*, size_t);
extern int (*snd_seq_sync_output_queue_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_seq_parse_address_dylibloader_wrapper_asound)( snd_seq_t*, snd_seq_addr_t*,const char*);
extern int (*snd_seq_reset_pool_output_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_seq_reset_pool_input_dylibloader_wrapper_asound)( snd_seq_t*);
extern int (*snd_midi_event_new_dylibloader_wrapper_asound)( size_t, snd_midi_event_t**);
extern int (*snd_midi_event_resize_buffer_dylibloader_wrapper_asound)( snd_midi_event_t*, size_t);
extern void (*snd_midi_event_free_dylibloader_wrapper_asound)( snd_midi_event_t*);
extern void (*snd_midi_event_init_dylibloader_wrapper_asound)( snd_midi_event_t*);
extern void (*snd_midi_event_reset_encode_dylibloader_wrapper_asound)( snd_midi_event_t*);
extern void (*snd_midi_event_reset_decode_dylibloader_wrapper_asound)( snd_midi_event_t*);
extern void (*snd_midi_event_no_status_dylibloader_wrapper_asound)( snd_midi_event_t*, int);
extern long (*snd_midi_event_encode_dylibloader_wrapper_asound)( snd_midi_event_t*,const unsigned char*, long, snd_seq_event_t*);
extern int (*snd_midi_event_encode_byte_dylibloader_wrapper_asound)( snd_midi_event_t*, int, snd_seq_event_t*);
extern long (*snd_midi_event_decode_dylibloader_wrapper_asound)( snd_midi_event_t*, unsigned char*, long,const snd_seq_event_t*);
int initialize_asound(int verbose);
#ifdef __cplusplus
}
#endif
#endif
#else
#include <alsa/asoundlib.h>
#endif

#include <cerrno>

#if defined(PULSEAUDIO_ENABLED) && defined(SOWRAP_ENABLED)
extern "C" {
extern int initialize_pulse(int verbose);
}
#endif

Error AudioDriverALSA::init_output_device() {
	mix_rate = _get_configured_mix_rate();

	speaker_mode = SPEAKER_MODE_STEREO;
	channels = 2;

	// If there is a specified output device check that it is really present
	if (output_device_name != "Default") {
		PackedStringArray list = get_output_device_list();
		if (!list.has(output_device_name)) {
			output_device_name = "Default";
			new_output_device = "Default";
		}
	}

	int status;
	snd_pcm_hw_params_t *hwparams;
	snd_pcm_sw_params_t *swparams;

#define CHECK_FAIL(m_cond) \
	if (m_cond) { \
		fprintf(stderr, "ALSA ERR: %s\n", snd_strerror(status)); \
		if (pcm_handle) { \
			snd_pcm_close(pcm_handle); \
			pcm_handle = nullptr; \
		} \
		ERR_FAIL_COND_V(m_cond, ERR_CANT_OPEN); \
	}

	//todo, add
	//6 chans - "plug:surround51"
	//4 chans - "plug:surround40";

	if (output_device_name == "Default") {
		status = snd_pcm_open(&pcm_handle, "default", SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK);
	} else {
		String device = output_device_name;
		int pos = device.find_char(';');
		if (pos != -1) {
			device = device.substr(0, pos);
		}
		status = snd_pcm_open(&pcm_handle, device.utf8().get_data(), SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK);
	}

	ERR_FAIL_COND_V(status < 0, ERR_CANT_OPEN);

	snd_pcm_hw_params_alloca(&hwparams); // NOLINT(modernize-use-bool-literals)

	status = snd_pcm_hw_params_any(pcm_handle, hwparams);
	CHECK_FAIL(status < 0);

	status = snd_pcm_hw_params_set_access(pcm_handle, hwparams, SND_PCM_ACCESS_RW_INTERLEAVED);
	CHECK_FAIL(status < 0);

	//not interested in anything else
	status = snd_pcm_hw_params_set_format(pcm_handle, hwparams, SND_PCM_FORMAT_S16_LE);
	CHECK_FAIL(status < 0);

	//todo: support 4 and 6
	status = snd_pcm_hw_params_set_channels(pcm_handle, hwparams, 2);
	CHECK_FAIL(status < 0);

	status = snd_pcm_hw_params_set_rate_near(pcm_handle, hwparams, &mix_rate, nullptr);
	CHECK_FAIL(status < 0);

	// In ALSA the period size seems to be the one that will determine the actual latency
	// Ref: https://www.alsa-project.org/main/index.php/FramesPeriods
	unsigned int periods = 2;
	int latency = Engine::get_audio_output_latency();
	buffer_frames = Math::closest_power_of_2(latency * mix_rate / 1000);
	buffer_size = buffer_frames * periods;
	period_size = buffer_frames;

	// set buffer size from project settings
	status = snd_pcm_hw_params_set_buffer_size_near(pcm_handle, hwparams, &buffer_size);
	CHECK_FAIL(status < 0);

	status = snd_pcm_hw_params_set_period_size_near(pcm_handle, hwparams, &period_size, nullptr);
	CHECK_FAIL(status < 0);

	print_verbose("Audio buffer frames: " + itos(period_size) + " calculated latency: " + itos(period_size * 1000 / mix_rate) + "ms");

	status = snd_pcm_hw_params_set_periods_near(pcm_handle, hwparams, &periods, nullptr);
	CHECK_FAIL(status < 0);

	status = snd_pcm_hw_params(pcm_handle, hwparams);
	CHECK_FAIL(status < 0);

	snd_pcm_sw_params_alloca(&swparams); // NOLINT(modernize-use-bool-literals)

	status = snd_pcm_sw_params_current(pcm_handle, swparams);
	CHECK_FAIL(status < 0);

	status = snd_pcm_sw_params_set_avail_min(pcm_handle, swparams, period_size);
	CHECK_FAIL(status < 0);

	status = snd_pcm_sw_params_set_start_threshold(pcm_handle, swparams, 1);
	CHECK_FAIL(status < 0);

	status = snd_pcm_sw_params(pcm_handle, swparams);
	CHECK_FAIL(status < 0);

	samples_in.resize(period_size * channels);
	samples_out.resize(period_size * channels);

	return OK;
}

Error AudioDriverALSA::init() {
#ifdef SOWRAP_ENABLED
#ifdef DEBUG_ENABLED
	int dylibloader_verbose = 1;
#else
	int dylibloader_verbose = 0;
#endif
#ifdef PULSEAUDIO_ENABLED
	// On pulse enabled systems Alsa will silently use pulse.
	// It doesn't matter if this fails as that likely means there is no pulse
	initialize_pulse(dylibloader_verbose);
#endif

	if (initialize_asound(dylibloader_verbose)) {
		return ERR_CANT_OPEN;
	}
#endif
	bool ver_ok = false;
	String version = String::utf8(snd_asoundlib_version());
	Vector<String> ver_parts = version.split(".");
	if (ver_parts.size() >= 2) {
		ver_ok = ((ver_parts[0].to_int() == 1 && ver_parts[1].to_int() >= 1)) || (ver_parts[0].to_int() > 1); // 1.1.0
	}
	print_verbose(vformat("ALSA %s detected.", version));
	if (!ver_ok) {
		print_verbose("Unsupported ALSA library version!");
		return ERR_CANT_OPEN;
	}

	active.clear();
	exit_thread.clear();

	Error err = init_output_device();
	if (err == OK) {
		thread.start(AudioDriverALSA::thread_func, this);
	}

	return err;
}

void AudioDriverALSA::thread_func(void *p_udata) {
	AudioDriverALSA *ad = static_cast<AudioDriverALSA *>(p_udata);

	while (!ad->exit_thread.is_set()) {
		ad->lock();
		ad->start_counting_ticks();

		if (!ad->active.is_set()) {
			ad->samples_out.fill(0);

		} else {
			ad->audio_server_process(ad->period_size, ad->samples_in.ptrw());

			int16_t *out_ptr = ad->samples_out.ptrw();
			for (uint64_t i = 0; i < ad->period_size * ad->channels; i++) {
				out_ptr[i] = ad->samples_in[i] >> 16;
			}
		}

		int todo = ad->period_size;
		int total = 0;

		while (todo && !ad->exit_thread.is_set()) {
			int16_t *src = (int16_t *)ad->samples_out.ptr();
			int wrote = snd_pcm_writei(ad->pcm_handle, (void *)(src + (total * ad->channels)), todo);

			if (wrote > 0) {
				total += wrote;
				todo -= wrote;
			} else if (wrote == -EAGAIN) {
				ad->stop_counting_ticks();
				ad->unlock();

				OS::delay_usec(1000);

				ad->lock();
				ad->start_counting_ticks();
			} else {
				wrote = snd_pcm_recover(ad->pcm_handle, wrote, 0);
				if (wrote < 0) {
					ERR_PRINT("ALSA: Failed and can't recover: " + String(snd_strerror(wrote)));
					ad->active.clear();
					ad->exit_thread.set();
				}
			}
		}

		// User selected a new output device, finish the current one so we'll init the new device.
		if (ad->output_device_name != ad->new_output_device) {
			ad->output_device_name = ad->new_output_device;
			ad->finish_output_device();

			Error err = ad->init_output_device();
			if (err != OK) {
				ERR_PRINT("ALSA: init_output_device error");
				ad->output_device_name = "Default";
				ad->new_output_device = "Default";

				err = ad->init_output_device();
				if (err != OK) {
					ad->active.clear();
					ad->exit_thread.set();
				}
			}
		}

		ad->stop_counting_ticks();
		ad->unlock();
	}
}

void AudioDriverALSA::start() {
	active.set();
}

int AudioDriverALSA::get_mix_rate() const {
	return mix_rate;
}

AudioDriver::SpeakerMode AudioDriverALSA::get_speaker_mode() const {
	return speaker_mode;
}

PackedStringArray AudioDriverALSA::get_output_device_list() {
	PackedStringArray list;

	list.push_back("Default");

	void **hints;

	if (snd_device_name_hint(-1, "pcm", &hints) < 0) {
		return list;
	}

	for (void **n = hints; *n != nullptr; n++) {
		char *name = snd_device_name_get_hint(*n, "NAME");
		char *desc = snd_device_name_get_hint(*n, "DESC");

		if (name != nullptr && !strncmp(name, "plughw", 6)) {
			if (desc) {
				list.push_back(String::utf8(name) + ";" + String::utf8(desc));
			} else {
				list.push_back(String::utf8(name));
			}
		}

		if (desc != nullptr) {
			free(desc);
		}
		if (name != nullptr) {
			free(name);
		}
	}
	snd_device_name_free_hint(hints);

	return list;
}

String AudioDriverALSA::get_output_device() {
	return output_device_name;
}

void AudioDriverALSA::set_output_device(const String &p_name) {
	lock();
	new_output_device = p_name;
	unlock();
}

void AudioDriverALSA::lock() {
	mutex.lock();
}

void AudioDriverALSA::unlock() {
	mutex.unlock();
}

void AudioDriverALSA::finish_output_device() {
	if (pcm_handle) {
		snd_pcm_close(pcm_handle);
		pcm_handle = nullptr;
	}
}

void AudioDriverALSA::finish() {
	exit_thread.set();
	if (thread.is_started()) {
		thread.wait_to_finish();
	}

	finish_output_device();
}

static const AudioDriverOps k_audio_driver_alsa_ops = {
	[](void *p_ud) { return static_cast<AudioDriverALSA *>(p_ud)->get_name(); },
	[](void *p_ud) { return static_cast<AudioDriverALSA *>(p_ud)->init(); },
	[](void *p_ud) { static_cast<AudioDriverALSA *>(p_ud)->start(); },
	[](void *p_ud) { return static_cast<AudioDriverALSA *>(p_ud)->get_mix_rate(); },
	nullptr,
	[](void *p_ud) { return static_cast<AudioDriverALSA *>(p_ud)->get_speaker_mode(); },
	nullptr,
	[](void *p_ud) { static_cast<AudioDriverALSA *>(p_ud)->lock(); },
	[](void *p_ud) { static_cast<AudioDriverALSA *>(p_ud)->unlock(); },
	[](void *p_ud) { static_cast<AudioDriverALSA *>(p_ud)->finish(); },
	[](void *p_ud) { return static_cast<AudioDriverALSA *>(p_ud)->get_output_device_list(); },
	[](void *p_ud) { return static_cast<AudioDriverALSA *>(p_ud)->get_output_device(); },
	[](void *p_ud, const String &p_name) { static_cast<AudioDriverALSA *>(p_ud)->set_output_device(p_name); },
};

AudioDriverALSA::AudioDriverALSA() {
	base.ops = &k_audio_driver_alsa_ops;
	base.userdata = this;
}

#endif // ALSA_ENABLED

// ---------------------------------------------------------------------------
// ALSA Sequencer MIDI Driver (MIDIDriverALSAMidi)
// ---------------------------------------------------------------------------

#ifdef ALSAMIDI_ENABLED

#ifdef SOWRAP_ENABLED

#else
#include <alsa/asoundlib.h>
#endif

#include <cerrno>

static void _alsa_midi_read_parser(MIDIDriver::Parser& p_parser)
{
	int read_count;
	do {
		uint8_t buffer[32];
		read_count = snd_rawmidi_read(static_cast<snd_rawmidi_t*>(p_parser.backend_ptr), buffer, sizeof(buffer));

		if (read_count < 0) {
			if (read_count != -EAGAIN) {
				ERR_PRINT("snd_rawmidi_read error: " + String(snd_strerror(read_count)));
			}
		} else {
			for (int i = 0; i < read_count; i++) {
				p_parser.parse_fragment(buffer[i]);
			}
		}
	} while (read_count > 0);
}

static void _alsa_midi_thread_func(void* p_udata)
{
	(void)p_udata;
	if (!MIDIDriver::data) {
		return;
	}

	while (!MIDIDriver::data->exit_thread.is_set()) {
		MIDIDriver::data->mutex.lock();
		for (MIDIDriver::Parser& conn : MIDIDriver::data->alsa_inputs) {
			_alsa_midi_read_parser(conn);
		}
		MIDIDriver::data->mutex.unlock();

		OS::delay_usec(1000);
	}
}

void MIDIDriverALSAMidi::initialize()
{
	if (MIDIDriver::data) {
		MIDIDriver::data->exit_thread.clear();
	}
}

void MIDIDriverALSAMidi::finalize()
{
	close();
}

Error MIDIDriverALSAMidi::open()
{
	ERR_FAIL_NULL_V(MIDIDriver::data, ERR_UNCONFIGURED);
	void** hints;

	if (snd_device_name_hint(-1, "rawmidi", &hints) < 0) {
		return ERR_CANT_OPEN;
	}

	MIDIDriver::data->mutex.lock();
	int device_index = 0;
	for (void** n = hints; *n != nullptr; n++) {
		char* name = snd_device_name_get_hint(*n, "NAME");

		if (name != nullptr) {
			snd_rawmidi_t* midi_in;
			int ret = snd_rawmidi_open(&midi_in, nullptr, name, SND_RAWMIDI_NONBLOCK);
			if (ret >= 0) {
				snd_rawmidi_info_t* info;
				snd_rawmidi_info_malloc(&info);
				snd_rawmidi_info(midi_in, info);
				MIDIDriver::add_connected_input(snd_rawmidi_info_get_name(info));
				snd_rawmidi_info_free(info);

				MIDIDriver::data->alsa_inputs.push_back(MIDIDriver::Parser(device_index, midi_in));
				device_index++;
			}
		}

		if (name != nullptr) {
			free(name);
		}
	}
	snd_device_name_free_hint(hints);
	MIDIDriver::data->mutex.unlock();

	MIDIDriver::data->exit_thread.clear();
	MIDIDriver::data->thread.start(_alsa_midi_thread_func, nullptr);

	return OK;
}

void MIDIDriverALSAMidi::close()
{
	if (!MIDIDriver::data) {
		return;
	}
	MIDIDriver::data->exit_thread.set();
	if (MIDIDriver::data->thread.is_started()) {
		MIDIDriver::data->thread.wait_to_finish();
		for (const MIDIDriver::Parser& conn : MIDIDriver::data->alsa_inputs) {
			snd_rawmidi_close(static_cast<snd_rawmidi_t*>(conn.backend_ptr));
		}
	}
	MIDIDriver::data->alsa_inputs.clear();
	MIDIDriver::clear_connected_inputs();
}

#endif // ALSAMIDI_ENABLED

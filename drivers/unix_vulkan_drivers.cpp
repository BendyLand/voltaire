/**************************************************************************/
/*  unix_vulkan_drivers.cpp                                               */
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

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "core/version_generated.gen.h"
#include "core/os/os.h"
#include "core/os/memory.h"
#include "core/os/mutex.h"
#include "core/io/file_access.h"
#include "core/io/net_socket.h"
#include "core/io/packet_peer_dtls.h"
#include "core/io/packet_peer_udp.h"
#include "core/io/ip.h"
#include "scene/main/scene_tree.h"
#include "servers/display/display_server.h"

#if defined(UNIX_ENABLED)
#include "servers/display/display_server.h"

#ifdef UNIX_ENABLED

#include "servers/display/display_server.h"


void init_thread_posix();

#ifndef UNIX_SOCKET_UNAVAILABLE
#if defined(UNIX_ENABLED) && !defined(UNIX_SOCKET_UNAVAILABLE)

void _ip_unix_resolve_hostname(
	List<IPAddress>& r_addresses, const String& p_hostname, IP::Type p_type = IP::TYPE_ANY);
void _ip_unix_get_local_interfaces(HashMap<String, IP::Interface_Info>* r_interfaces);

#endif // UNIX_ENABLED

#include "servers/display/display_server.h"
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
	OS::DateTime ret(1900 + lt.tm_year, (Month)(lt.tm_mon + 1), (uint8_t)lt.tm_mday,
		(Weekday)lt.tm_wday, (uint8_t)lt.tm_hour, (uint8_t)lt.tm_min, (uint8_t)lt.tm_sec,
		(bool)lt.tm_isdst);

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
		return OS::get_executable_path();
	}
	return b;
#elif defined(__OpenBSD__)
	char resolved_path[MAXPATHLEN];

	realpath(OS::get_executable_path().utf8().get_data(), resolved_path);

	return String(resolved_path);
#elif defined(__NetBSD__)
	int mib[4] = {CTL_KERN, KERN_PROC_ARGS, -1, KERN_PROC_PATHNAME};
	char buf[MAXPATHLEN];
	size_t len = sizeof(buf);
	if (sysctl(mib, 4, buf, &len, nullptr, 0) != 0) {
		WARN_PRINT("Couldn't get executable path from sysctl");
		return OS::get_executable_path();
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
		return OS::get_executable_path();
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
	ERR_PRINT("Warning, don't know how to obtain executable path on this OS! Please override t
		his "
			  "function properly.");
	return OS::get_executable_path();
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
	OS::_set_logger(memnew(CompositeLogger(loggers)));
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

#include "servers/display/display_server.h"

#if defined(UNIX_ENABLED)

#include "core/templates/list.h"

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
	return DirAccess::fix_path(p_path).simplify_path();
}

Error DirAccessUnix::list_dir_begin() {
	list_dir_end(); //close any previous dir opening!

	//char real_current_dir_name[2048]; //is this enough?!
	//getcwd(real_current_dir_name,2048);
	//chdir(current_path.utf8().get_data());
	dir_stream = opendir(current_dir.utf8().get_data());
	//chdir(real_current_dir_name);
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

	String base = _get_root_path();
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
	String base = _get_root_path();
	if (!base.is_empty()) {
		String bd = current_dir.replace_first(base, "");
		if (bd.begins_with("/")) {
			return _get_root_string() + bd.substr(1);
		} else {
			return _get_root_string() + bd;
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
		Error err = OK;
		err = copy(p_path, p_new_path);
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

DirAccessUnix::DirAccessUnix() {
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

#endif // UNIX_ENABLED

#include "servers/display/display_server.h"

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
	//printf("opening %s, %i\n", path.utf8().get_data(), Memory::get_static_mem_usage());

	ERR_FAIL_COND_V_MSG(f, ERR_ALREADY_IN_USE, "File is already in use.");
	const char *mode_string;

	if (p_mode_flags == READ) {
		mode_string = "rb";
	} else if (p_mode_flags == WRITE) {
		mode_string = "wb";
	} else if (p_mode_flags == READ_WRITE) {
		mode_string = "rb+";
	} else if (p_mode_flags == WRITE_READ) {
		mode_string = "wb+";
	} else {
		return ERR_INVALID_PARAMETER;
	}

	/* pretty much every implementation that uses fopen as primary
	   backend (unix-compatible mostly) supports utf8 encoding */

	//printf("opening %s as %s\n", p_path.utf8().get_data(), path.utf8().get_data());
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
	if (p_mode_flags & READ) {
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

	if (is_backup_save_enabled() && (p_mode_flags == WRITE)) {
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

		if (rename_error && close_fail_notify) {
			close_fail_notify(save_path);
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

#endif // UNIX_ENABLED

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

#include "servers/display/display_server.h"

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

#ifdef VULKAN_ENABLED

#include <thirdparty/misc/smolv.h>
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifdef DEBUG_ENABLED
#ifndef _MSC_VER
#define _DEBUG
#endif
#endif
#include <drivers/vulkan/godot_vulkan.h>
#include <thirdparty/re-spirv/re-spirv.h>
#include <thirdparty/vulkan/vk_mem_alloc.h>

class FileAccess;

// Design principles:
// - Vulkan structs are zero-initialized and fields not requiring a non-zero value are omitted
// (except in cases where expresivity reasons apply).
class RenderingDeviceDriverVulkan : public RenderingDeviceDriver
{
	struct SwapChain;
	using CommandQueue = std::tuple<LocalVector<VkSemaphore>, LocalVector<SwapChain*>, LocalVector<uint32_t>, LocalVector<uint32_t>, LocalVector<uint32_t>, LocalVector<Pair<void*, uint32_t>>, uint32_t, uint32_t>;
	using RenderPassInfo = Pair<VkRenderPass, bool>;
	using Framebuffer = Pair<Pair<VkFramebuffer, uint32_t>, Pair<VkImage, Pair<VkImageSubresourceRange, bool>>>;
	using CommandBufferInfo = Pair<VkCommandBuffer, Pair<Framebuffer*, RenderPassInfo*>>;
	using Queue = Pair<Pair<VkQueue, uint32_t>, BinaryMutex>;

	uint32_t subgroup_capabilities_size = 0;
	uint32_t subgroup_capabilities_min_size = 0;
	uint32_t subgroup_capabilities_max_size = 0;
	VkShaderStageFlags subgroup_capabilities_supported_stages = 0;
	VkSubgroupFeatureFlags subgroup_capabilities_supported_operations = 0;
	VkBool32 subgroup_capabilities_quad_operations_in_all_stages = false;
	bool subgroup_capabilities_size_control_is_supported = false;
	uint32_t subgroup_capabilities_supported_stages_flags_rd() const;
	String subgroup_capabilities_supported_stages_desc() const;
	uint32_t subgroup_capabilities_supported_operations_flags_rd() const;
	String subgroup_capabilities_supported_operations_desc() const;

	bool shader_capabilities_shader_float16_is_supported = false;
	bool shader_capabilities_shader_int8_is_supported = false;

	bool storage_buffer_capabilities_storage_buffer_16_bit_access_is_supported = false;
	bool storage_buffer_capabilities_uniform_and_storage_buffer_16_bit_access_is_supported = false;
	bool storage_buffer_capabilities_storage_push_constant_16_is_supported = false;
	bool storage_buffer_capabilities_storage_input_output_16 = false;

	bool acceleration_structure_capabilities_acceleration_structure_support = false;
	uint32_t acceleration_structure_capabilities_min_acceleration_structure_scratch_offset_alignment = 0;

	bool raytracing_capabilities_raytracing_pipeline_support = false;
	uint32_t raytracing_capabilities_shader_group_handle_size = 0;
	uint32_t raytracing_capabilities_shader_group_handle_alignment = 0;
	uint32_t raytracing_capabilities_shader_group_handle_size_aligned = 0;
	uint32_t raytracing_capabilities_shader_group_base_alignment = 0;
	bool raytracing_capabilities_validation = false;

	PFN_vkCreateSwapchainKHR device_functions_CreateSwapchainKHR = nullptr;
	PFN_vkDestroySwapchainKHR device_functions_DestroySwapchainKHR = nullptr;
	PFN_vkGetSwapchainImagesKHR device_functions_GetSwapchainImagesKHR = nullptr;
	PFN_vkAcquireNextImageKHR device_functions_AcquireNextImageKHR = nullptr;
	PFN_vkQueuePresentKHR device_functions_QueuePresentKHR = nullptr;
	PFN_vkCreateRenderPass2KHR device_functions_CreateRenderPass2KHR = nullptr;
	PFN_vkCmdEndRenderPass2KHR device_functions_EndRenderPass2KHR = nullptr;
	PFN_vkCmdDebugMarkerBeginEXT device_functions_CmdDebugMarkerBeginEXT = nullptr;
	PFN_vkCmdDebugMarkerEndEXT device_functions_CmdDebugMarkerEndEXT = nullptr;
	PFN_vkCmdDebugMarkerInsertEXT device_functions_CmdDebugMarkerInsertEXT = nullptr;
	PFN_vkDebugMarkerSetObjectNameEXT device_functions_DebugMarkerSetObjectNameEXT = nullptr;
	PFN_vkGetDeviceFaultInfoEXT device_functions_GetDeviceFaultInfoEXT = nullptr;
	PFN_vkCreateAccelerationStructureKHR device_functions_CreateAccelerationStructureKHR = nullptr;
	PFN_vkDestroyAccelerationStructureKHR device_functions_DestroyAccelerationStructureKHR = nullptr;
	PFN_vkGetAccelerationStructureBuildSizesKHR device_functions_GetAccelerationStructureBuildSizesKHR = nullptr;
	PFN_vkCmdBuildAccelerationStructuresKHR device_functions_CmdBuildAccelerationStructuresKHR = nullptr;
	PFN_vkCreateRayTracingPipelinesKHR device_functions_CreateRaytracingPipelinesKHR = nullptr;
	PFN_vkGetRayTracingShaderGroupHandlesKHR device_functions_GetRayTracingShaderGroupHandlesKHR = nullptr;
	PFN_vkCmdTraceRaysKHR device_functions_CmdTraceRaysKHR = nullptr;

	// Debug marker extensions.
	VkDebugReportObjectTypeEXT _convert_to_debug_report_objectType(VkObjectType p_object_type);

	VkDevice vk_device = VK_NULL_HANDLE;
	RenderingContextDriverVulkan* context_driver = nullptr;
	RenderingContextDriver::Device context_device = {};
	uint32_t frame_count = 1;
	VkPhysicalDevice physical_device = VK_NULL_HANDLE;
	VkPhysicalDeviceProperties physical_device_properties = {};
	VkPhysicalDeviceFeatures physical_device_features = {};
	VkPhysicalDeviceFeatures requested_device_features = {};
	HashMap<CharString, bool> requested_device_extensions;
	HashSet<CharString> enabled_device_extension_names;
	TightLocalVector<TightLocalVector<Queue>> queue_families;
	TightLocalVector<VkQueueFamilyProperties> queue_family_properties;
	RDD::Capabilities device_capabilities = {DEVICE_UNKNOWN, {1, 0}};
	MultiviewCapabilities multiview_capabilities;
	FragmentShadingRateCapabilities fsr_capabilities;
	FragmentDensityMapCapabilities fdm_capabilities;
	RenderingShaderContainerFormat shader_container_format;
	bool buffer_device_address_support = false;
	bool vulkan_memory_model_support = false;
	bool vulkan_memory_model_device_scope_support = false;
	bool ray_query_support = false;
	bool pipeline_cache_control_support = false;
	bool device_fault_support = false;
	bool framebuffer_depth_resolve = false;
#if defined(VK_TRACK_DEVICE_MEMORY)
	bool device_memory_report_support = false;
#endif
#if defined(SWAPPY_FRAME_PACING_ENABLED)
	// Swappy frame pacer for Android.
	bool swappy_frame_pacer_enable = false;
	uint8_t swappy_mode =
		2; // See default value for display/window/frame_pacing/android/swappy_mode.
#endif
	LocalVector<VmaAllocation> pending_flushes_allocations;
	LocalVector<VkDeviceSize> pending_flushes_offsets;
	LocalVector<VkDeviceSize> pending_flushes_sizes;
	Ref<FileAccess> pipeline_statistics_file_access;
	Mutex pipeline_statistics_file_access_mutex;
	RDC::DriverWorkarounds driver_workarounds = {};

	void _register_requested_device_extension(const CharString& p_extension_name, bool p_required);
	Error _initialize_device_extensions();
	void _check_driver_workarounds(const VkPhysicalDeviceProperties& p_device_properties,
		const VkPhysicalDeviceDriverPropertiesKHR* p_driver_properties);
	void _get_device_properties();
	Error _check_device_features();
	Error _check_device_capabilities();
	void _choose_vrs_capabilities();
	Error _add_queue_create_info(LocalVector<VkDeviceQueueCreateInfo>& r_queue_create_info);
	Error _initialize_device(const LocalVector<VkDeviceQueueCreateInfo>& p_queue_create_info);
	Error _initialize_allocator();
	Error _initialize_pipeline_cache();
	VkResult _create_render_pass(VkDevice p_device, const VkRenderPassCreateInfo2* p_create_info,
		const VkAllocationCallbacks* p_allocator, VkRenderPass* p_render_pass);
	bool _release_image_semaphore(
		CommandQueue* p_command_queue, uint32_t p_semaphore_index, bool p_release_on_swap_chain);
	bool _recreate_image_semaphore(
		CommandQueue* p_command_queue, uint32_t p_semaphore_index, bool p_release_on_swap_chain);
	void _set_object_name(
		VkObjectType p_object_type, uint64_t p_object_handle, String p_object_name);

public:
	Error initialize(uint32_t p_device_index, uint32_t p_frame_count) override final;

private:
	VmaAllocator allocator = nullptr;
	HashMap<uint32_t, VmaPool> small_allocs_pools;

	VmaPool _find_or_create_small_allocs_pool(uint32_t p_mem_type_index);

private:
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	// It's a circular buffer.
	BufferID breadcrumb_buffer;
	uint32_t breadcrumb_offset = 0u;
	uint32_t breadcrumb_id = 0u;
#endif

public:
	using BufferInfo = std::tuple<VkBuffer, VmaAllocation, uint64_t, uint64_t, VkBufferView, uint32_t, uint8_t*, uint64_t>;
	static inline BufferInfo make_buffer_info()
	{
		return BufferInfo(VK_NULL_HANDLE, nullptr, UINT64_MAX, 0, VK_NULL_HANDLE, UINT32_MAX, nullptr, 0);
	}
	static inline bool buffer_is_dynamic(const BufferInfo& p_buf) { return std::get<5>(p_buf) != UINT32_MAX; }

	virtual BufferID buffer_create(uint64_t p_size, uint32_t p_usage,
		MemoryAllocationType p_allocation_type, uint64_t p_frames_drawn) override final;
	virtual bool buffer_set_texel_format(BufferID p_buffer, RDC::DataFormat p_format) override final;
	virtual void buffer_free(BufferID p_buffer) override final;
	virtual uint64_t buffer_get_allocation_size(BufferID p_buffer) override final;
	virtual uint8_t* buffer_map(BufferID p_buffer) override final;
	virtual void buffer_unmap(BufferID p_buffer) override final;
	virtual uint8_t* buffer_persistent_map_advance(
		BufferID p_buffer, uint64_t p_frames_drawn) override final;
	virtual uint64_t buffer_get_dynamic_offsets(Span<BufferID> p_buffers) override final;
	virtual void buffer_flush(BufferID p_buffer) override final;
	virtual uint64_t buffer_get_device_address(BufferID p_buffer) override final;

	struct TextureInfo
	{
		VkImage vk_image = VK_NULL_HANDLE;
		VkImageView vk_view = VK_NULL_HANDLE;
		RDC::DataFormat rd_format = RDC::DATA_FORMAT_MAX;
		VkImageCreateInfo vk_create_info = {};
		VkImageViewCreateInfo vk_view_create_info = {};

		VmaAllocation alloc_handle = nullptr;
		VmaAllocationInfo alloc_info = {};

		bool is_subsampled = false;
#ifdef DEBUG_ENABLED
		bool created_from_extension = false;
		bool transient = false;
#endif
	};

	VkSampleCountFlagBits _ensure_supported_sample_count(RDC::TextureSamples p_requested_sample_count);

public:
	virtual TextureID texture_create(
		const RDC::TextureFormat& p_format, const TextureView& p_view) override final;
	virtual TextureID texture_create_from_extension(uint64_t p_native_texture, RDC::TextureType p_type,
		RDC::DataFormat p_format, uint32_t p_array_layers, bool p_depth_stencil,
		uint32_t p_mipmaps) override final;
	virtual TextureID texture_create_shared(
		TextureID p_original_texture, const TextureView& p_view) override final;
	virtual TextureID texture_create_shared_from_slice(TextureID p_original_texture,
		const TextureView& p_view, RDC::TextureSliceType p_slice_type, uint32_t p_layer,
		uint32_t p_layers, uint32_t p_mipmap, uint32_t p_mipmaps) override final;
	virtual void texture_free(TextureID p_texture) override final;
	virtual uint64_t texture_get_allocation_size(TextureID p_texture) override final;
	virtual void texture_get_copyable_layout(TextureID p_texture,
		const TextureSubresource& p_subresource, TextureCopyableLayout* r_layout) override final;
	virtual Vector<uint8_t> texture_get_data(TextureID p_texture, uint32_t p_layer) override final;
	virtual uint32_t texture_get_usages_supported_by_format(
		RDC::DataFormat p_format, bool p_cpu_readable) override final;
	virtual bool texture_can_make_shared_with_format(
		TextureID p_texture, RDC::DataFormat p_format, bool& r_raw_reinterpretation) override final;

public:
	virtual SamplerID sampler_create(const RDC::SamplerState& p_state) final override;
	virtual void sampler_free(SamplerID p_sampler) final override;
	virtual bool sampler_is_format_supported_for_filter(
		RDC::DataFormat p_format, RDC::SamplerFilter p_filter) override final;

private:
	using VertexFormatInfo = Pair<Pair<TightLocalVector<VkVertexInputBindingDescription>, TightLocalVector<VkVertexInputAttributeDescription>>, VkPipelineVertexInputStateCreateInfo>;

public:
	virtual VertexFormatID vertex_format_create(Span<RDC::VertexAttribute> p_vertex_attribs,
		const RDC::VertexAttributeBindingsMap& p_vertex_bindings) override final;
	virtual void vertex_format_free(VertexFormatID p_vertex_format) override final;

	virtual void command_pipeline_barrier(CommandBufferID p_cmd_buffer,
		uint32_t p_dst_stages,
		VectorView<MemoryAccessBarrier> p_memory_barriers,
		VectorView<BufferBarrier> p_buffer_barriers, VectorView<TextureBarrier> p_texture_barriers) final;

private:
	using Fence = Pair<VkFence, CommandQueue*>;

public:
	virtual FenceID fence_create() override final;
	virtual Error fence_wait(FenceID p_fence) override final;
	virtual void fence_free(FenceID p_fence) override final;

	virtual SemaphoreID semaphore_create() override final;
	virtual void semaphore_free(SemaphoreID p_semaphore) override final;

	virtual CommandQueueFamilyID command_queue_family_get(
		uint32_t p_cmd_queue_family_bits,
		RenderingContextDriver::SurfaceID p_surface = 0) override final;
private:


public:
	virtual CommandQueueID command_queue_create(CommandQueueFamilyID p_cmd_queue_family,
		bool p_identify_as_main_queue = false) override final;
	virtual Error command_queue_execute_and_present(CommandQueueID p_cmd_queue,
		VectorView<SemaphoreID> p_wait_semaphores, VectorView<CommandBufferID> p_cmd_buffers,
		VectorView<SemaphoreID> p_cmd_semaphores, FenceID p_cmd_fence,
		VectorView<SwapChainID> p_swap_chains) override final;
	virtual void command_queue_free(CommandQueueID p_cmd_queue) override final;

private:
	using CommandPool = Pair<Pair<VkCommandPool, CommandBufferType>, LocalVector<CommandBufferInfo*>>;

public:
	virtual CommandPoolID command_pool_create(CommandQueueFamilyID p_cmd_queue_family,
		CommandBufferType p_cmd_buffer_type) override final;
	virtual bool command_pool_reset(CommandPoolID p_cmd_pool) override final;
	virtual void command_pool_free(CommandPoolID p_cmd_pool) override final;


public:
	virtual CommandBufferID command_buffer_create(CommandPoolID p_cmd_pool) override final;
	virtual bool command_buffer_begin(CommandBufferID p_cmd_buffer) override final;
	virtual bool command_buffer_begin_secondary(CommandBufferID p_cmd_buffer,
		RenderPassID p_render_pass, uint32_t p_subpass, FramebufferID p_framebuffer) override final;
	virtual void command_buffer_end(CommandBufferID p_cmd_buffer) override final;
	virtual void command_buffer_execute_secondary(CommandBufferID p_cmd_buffer,
		VectorView<CommandBufferID> p_secondary_cmd_buffers) override final;

private:
	struct SwapChain
	{
		VkSwapchainKHR vk_swapchain = VK_NULL_HANDLE;
		RenderingContextDriver::SurfaceID surface = RenderingContextDriver::SurfaceID();
		VkFormat format = VK_FORMAT_UNDEFINED;
		VkColorSpaceKHR color_space = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
		RDC::ColorSpace rdd_color_space = RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB;
		TightLocalVector<VkImage> images;
		TightLocalVector<VkImageView> image_views;
		TightLocalVector<VkSemaphore> present_semaphores;
		TightLocalVector<FramebufferID> framebuffers;
		LocalVector<CommandQueue*> command_queues_acquired;
		LocalVector<uint32_t> command_queues_acquired_semaphores;
		RenderPassID render_pass;
		int pre_transform_rotation_degrees = 0;
		uint32_t image_index = 0;
#ifdef ANDROID_ENABLED
		uint64_t refresh_duration = 0;
#endif
	};

	bool _determine_swap_chain_format(RenderingContextDriver::SurfaceID p_surface,
		VkFormat& r_format, VkColorSpaceKHR& r_color_space, RDC::ColorSpace& r_rdd_color_space);
	void _swap_chain_release(SwapChain* p_swap_chain);

public:
	virtual SwapChainID swap_chain_create(
		RenderingContextDriver::SurfaceID p_surface) override final;
	virtual Error swap_chain_resize(CommandQueueID p_cmd_queue, SwapChainID p_swap_chain,
		uint32_t p_desired_framebuffer_count) override final;
	virtual FramebufferID swap_chain_acquire_framebuffer(CommandQueueID p_cmd_queue,
		SwapChainID p_swap_chain, bool& r_resize_required) override final;
	virtual RenderPassID swap_chain_get_render_pass(SwapChainID p_swap_chain) override final;
	virtual int swap_chain_get_pre_rotation_degrees(SwapChainID p_swap_chain) override final;
	virtual RDC::DataFormat swap_chain_get_format(SwapChainID p_swap_chain) override final;
	virtual RDC::ColorSpace swap_chain_get_color_space(SwapChainID p_swap_chain) override final;
	virtual bool swap_chain_get_hdr_output_supported(SwapChainID p_swap_chain) override final;
	virtual void swap_chain_set_max_fps(SwapChainID p_swap_chain, int p_max_fps) override final;
	virtual void swap_chain_free(SwapChainID p_swap_chain) override final;


public:
	virtual FramebufferID framebuffer_create(RenderPassID p_render_pass,
		VectorView<TextureID> p_attachments, uint32_t p_width, uint32_t p_height) override final;
	virtual void framebuffer_free(FramebufferID p_framebuffer) override final;

private:
	using ShaderInfo = std::tuple<String, VkShaderStageFlags, TightLocalVector<VkPipelineShaderStageCreateInfo>, TightLocalVector<VkDescriptorSetLayout>, TightLocalVector<respv::Shader>, TightLocalVector<Vector<uint8_t>>, TightLocalVector<uint64_t>, VkPipelineLayout>;

public:
	virtual ShaderID shader_create_from_container(
		const Ref<RenderingShaderContainer>& p_shader_container,
		const Vector<ImmutableSampler>& p_immutable_samplers) override final;
	virtual void shader_free(ShaderID p_shader) override final;

	virtual void shader_destroy_modules(ShaderID p_shader) override final;

	// Descriptor sets require allocation from a pool.
	// The documentation on how to use pools properly
	// is scarce, and the documentation is strange.
	//
	// Basically, you can mix and match pools as you
	// like, but you'll run into fragmentation issues.
	// Because of this, the recommended approach is to
	// create a pool for every descriptor set type, as
	// this prevents fragmentation.
	//
	// This is implemented here as a having a list of
	// pools (each can contain up to 64 sets) for each
	// set layout. The amount of sets for each type
	// is used as the key.

private:
	static const uint32_t MAX_UNIFORM_POOL_ELEMENT = 65535;

	using DescriptorSetPoolKey = std::array<uint16_t, RDC::UNIFORM_TYPE_MAX>;

	using DescriptorSetPools = RBMap<DescriptorSetPoolKey, HashMap<VkDescriptorPool, uint32_t>>;
	DescriptorSetPools descriptor_set_pools;
	uint32_t max_descriptor_sets_per_pool = 64;

	HashMap<int, DescriptorSetPools> linear_descriptor_set_pools;
	bool linear_descriptor_pools_enabled = true;
	VkDescriptorPool _descriptor_set_pool_create(
		const DescriptorSetPoolKey& p_key, bool p_linear_pool);
	void _descriptor_set_pool_unreference(DescriptorSetPools::Iterator p_pool_sets_it,
		VkDescriptorPool p_vk_descriptor_pool, int p_linear_pool_index);

	// Global flag to toggle usage of immutable sampler when creating pipeline layouts.
	// It cannot change after creating the PSOs, since we need to skipping samplers when creating
	// uniform sets.
	bool immutable_samplers_enabled = true;

	using UniformSetInfo = Pair<Pair<VkDescriptorSet, Pair<VkDescriptorPool, VkDescriptorPool>>, Pair<DescriptorSetPools::Iterator, TightLocalVector<const BufferInfo*, uint32_t>>>;

	bool adreno_5xx_empty_descriptor_set_layout_workaround = false;

public:
	virtual UniformSetID uniform_set_create(VectorView<BoundUniform> p_uniforms, ShaderID p_shader,
		uint32_t p_set_index, int p_linear_pool_index) override final;
	virtual void linear_uniform_set_pools_reset(int p_linear_pool_index) override final;
	virtual void uniform_set_free(UniformSetID p_uniform_set) override final;
	virtual bool uniform_sets_have_linear_pools() const override final;
	virtual uint32_t uniform_sets_get_dynamic_offsets(VectorView<UniformSetID> p_uniform_sets,
		ShaderID p_shader, uint32_t p_first_set_index, uint32_t p_set_count) const override final;

	// ----- COMMANDS -----

	virtual void command_uniform_set_prepare_for_use(CommandBufferID p_cmd_buffer,
		UniformSetID p_uniform_set, ShaderID p_shader, uint32_t p_set_index) override final;

	/******************/
	/**** TRANSFER ****/
	/******************/

	virtual void command_clear_buffer(CommandBufferID p_cmd_buffer, BufferID p_buffer,
		uint64_t p_offset, uint64_t p_size) override final;
	virtual void command_copy_buffer(CommandBufferID p_cmd_buffer, BufferID p_src_buffer,
		BufferID p_dst_buffer, VectorView<BufferCopyRegion> p_regions) override final;

	virtual void command_copy_texture(CommandBufferID p_cmd_buffer, TextureID p_src_texture,
		TextureLayout p_src_texture_layout, TextureID p_dst_texture,
		TextureLayout p_dst_texture_layout, VectorView<TextureCopyRegion> p_regions) override final;
	virtual void command_resolve_texture(CommandBufferID p_cmd_buffer, TextureID p_src_texture,
		TextureLayout p_src_texture_layout, uint32_t p_src_layer, uint32_t p_src_mipmap,
		TextureID p_dst_texture, TextureLayout p_dst_texture_layout, uint32_t p_dst_layer,
		uint32_t p_dst_mipmap) override final;
	virtual void command_clear_color_texture(CommandBufferID p_cmd_buffer, TextureID p_texture,
		TextureLayout p_texture_layout, const Color& p_color,
		const TextureSubresourceRange& p_subresources) override final;
	virtual void command_clear_depth_stencil_texture(CommandBufferID p_cmd_buffer,
		TextureID p_texture, TextureLayout p_texture_layout, float p_depth, uint8_t p_stencil,
		const TextureSubresourceRange& p_subresources) override final;

	virtual void command_copy_buffer_to_texture(CommandBufferID p_cmd_buffer, BufferID p_src_buffer,
		TextureID p_dst_texture, TextureLayout p_dst_texture_layout,
		VectorView<BufferTextureCopyRegion> p_regions) override final;
	virtual void command_copy_texture_to_buffer(CommandBufferID p_cmd_buffer,
		TextureID p_src_texture, TextureLayout p_src_texture_layout, BufferID p_dst_buffer,
		VectorView<BufferTextureCopyRegion> p_regions) override final;

	/******************/
	/**** PIPELINE ****/
	/******************/
private:
	struct PipelineCacheHeader
	{
		uint32_t magic = 0;
		uint32_t data_size = 0;
		uint64_t data_hash = 0;
		uint32_t vendor_id = 0;
		uint32_t device_id = 0;
		uint32_t driver_version = 0;
		uint8_t uuid[VK_UUID_SIZE] = {};
		uint8_t driver_abi = 0;
	};

	static int caching_instance_count;
	String pipelines_cache_file_path;
	size_t pipelines_cache_current_size = 0;
	Vector<uint8_t> pipelines_cache_buffer;
	VkPipelineCache pipelines_cache_vk_cache = VK_NULL_HANDLE;
	String pipeline_cache_id;
	HashMap<uint64_t, bool> has_comp_alpha;

public:
	virtual void pipeline_free(PipelineID p_pipeline) override final;

	// ----- BINDING -----

	virtual void command_bind_push_constants(CommandBufferID p_cmd_buffer, ShaderID p_shader,
		uint32_t p_first_index, VectorView<uint32_t> p_data) override final;

	// ----- CACHE -----

	virtual bool pipeline_cache_create(const Vector<uint8_t>& p_data) override final;
	virtual void pipeline_cache_free() override final;
	virtual size_t pipeline_cache_query_size() override final;
	virtual Vector<uint8_t> pipeline_cache_serialize() override final;

	/*******************/
	/**** RENDERING ****/
	/*******************/

private:
	// ----- SUBPASS -----



public:
	virtual RenderPassID render_pass_create(VectorView<Attachment> p_attachments,
		VectorView<Subpass> p_subpasses, VectorView<SubpassDependency> p_subpass_dependencies,
		uint32_t p_view_count,
		AttachmentReference p_fragment_density_map_attachment) override final;
	virtual void render_pass_free(RenderPassID p_render_pass) override final;

	// ----- COMMANDS -----

	virtual void command_begin_render_pass(CommandBufferID p_cmd_buffer, RenderPassID p_render_pass,
		FramebufferID p_framebuffer, CommandBufferType p_cmd_buffer_type, const Rect2i& p_rect,
		VectorView<RenderPassClearValue> p_clear_values) override final;
	virtual void command_end_render_pass(CommandBufferID p_cmd_buffer) override final;
	virtual void command_next_render_subpass(
		CommandBufferID p_cmd_buffer, CommandBufferType p_cmd_buffer_type) override final;
	virtual void command_render_set_viewport(
		CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_viewports) override final;
	virtual void command_render_set_scissor(
		CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_scissors) override final;
	virtual void command_render_clear_attachments(CommandBufferID p_cmd_buffer,
		VectorView<AttachmentClear> p_attachment_clears, VectorView<Rect2i> p_rects) override final;

	// Binding.
	virtual void command_bind_render_pipeline(
		CommandBufferID p_cmd_buffer, PipelineID p_pipeline) override final;
	virtual void command_bind_render_uniform_sets(CommandBufferID p_cmd_buffer,
		VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index,
		uint32_t p_set_count, uint32_t p_dynamic_offsets) override final;

	// Drawing.
	virtual void command_render_draw(CommandBufferID p_cmd_buffer, uint32_t p_vertex_count,
		uint32_t p_instance_count, uint32_t p_base_vertex,
		uint32_t p_first_instance) override final;
	virtual void command_render_draw_indexed(CommandBufferID p_cmd_buffer, uint32_t p_index_count,
		uint32_t p_instance_count, uint32_t p_first_index, int32_t p_vertex_offset,
		uint32_t p_first_instance) override final;
	virtual void command_render_draw_indexed_indirect(CommandBufferID p_cmd_buffer,
		BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count,
		uint32_t p_stride) override final;
	virtual void command_render_draw_indexed_indirect_count(CommandBufferID p_cmd_buffer,
		BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer,
		uint64_t p_count_buffer_offset, uint32_t p_max_draw_count,
		uint32_t p_stride) override final;
	virtual void command_render_draw_indirect(CommandBufferID p_cmd_buffer,
		BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count,
		uint32_t p_stride) override final;
	virtual void command_render_draw_indirect_count(CommandBufferID p_cmd_buffer,
		BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer,
		uint64_t p_count_buffer_offset, uint32_t p_max_draw_count,
		uint32_t p_stride) override final;

	// Buffer binding.
	virtual void command_render_bind_vertex_buffers(CommandBufferID p_cmd_buffer,
		uint32_t p_binding_count, const BufferID* p_buffers, const uint64_t* p_offsets,
		uint64_t p_dynamic_offsets) override final;
	virtual void command_render_bind_index_buffer(CommandBufferID p_cmd_buffer, BufferID p_buffer,
		RDC::IndexBufferFormat p_format, uint64_t p_offset) override final;

	// Dynamic state.
	virtual void command_render_set_blend_constants(
		CommandBufferID p_cmd_buffer, const Color& p_constants) override final;
	virtual void command_render_set_line_width(
		CommandBufferID p_cmd_buffer, float p_width) override final;

	// ----- PIPELINE -----

	virtual PipelineID render_pipeline_create(ShaderID p_shader, VertexFormatID p_vertex_format,
		RDC::RenderPrimitive p_render_primitive, RDC::PipelineRasterizationState p_rasterization_state,
		RDC::PipelineMultisampleState p_multisample_state,
		RDC::PipelineDepthStencilState p_depth_stencil_state, RDC::PipelineColorBlendState p_blend_state,
		VectorView<int32_t> p_color_attachments,
		uint32_t p_dynamic_state, RenderPassID p_render_pass,
		uint32_t p_render_subpass,
		VectorView<RDC::PipelineSpecializationConstant> p_specialization_constants) override final;

	virtual void command_bind_compute_pipeline(
		CommandBufferID p_cmd_buffer, PipelineID p_pipeline) override final;
	virtual void command_bind_compute_uniform_sets(CommandBufferID p_cmd_buffer,
		VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index,
		uint32_t p_set_count, uint32_t p_dynamic_offsets) override final;
	virtual void command_compute_dispatch(CommandBufferID p_cmd_buffer, uint32_t p_x_groups,
		uint32_t p_y_groups, uint32_t p_z_groups) override final;
	virtual void command_compute_dispatch_indirect(
		CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset) override final;
	virtual PipelineID compute_pipeline_create(ShaderID p_shader,
		VectorView<RDC::PipelineSpecializationConstant> p_specialization_constants) override final;

	/*****************/
	/**** QUERIES ****/
	/*****************/

	// ----- TIMESTAMP -----

	// Basic.
	virtual QueryPoolID timestamp_query_pool_create(uint32_t p_query_count) override final;
	virtual void timestamp_query_pool_free(QueryPoolID p_pool_id) override final;
	virtual void timestamp_query_pool_get_results(
		QueryPoolID p_pool_id, uint32_t p_query_count, uint64_t* r_results) override final;

	virtual uint64_t timestamp_query_result_to_time(uint64_t p_result) override final;

	// Commands.
	virtual void command_timestamp_query_pool_reset(
		CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_query_count) override final;
	virtual void command_timestamp_write(
		CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_index) override final;

	/****************/
	/**** LABELS ****/
	/****************/

	virtual void command_begin_label(CommandBufferID p_cmd_buffer, const char* p_label_name,
		const Color& p_color) override final;
	virtual void command_end_label(CommandBufferID p_cmd_buffer) override final;

	/****************/
	/**** DEBUG *****/
	/****************/
	virtual void command_insert_breadcrumb(
		CommandBufferID p_cmd_buffer, uint32_t p_data) override final;
	void print_lost_device_info();
	void on_device_lost() const;
	static String get_vulkan_result(VkResult err);

	virtual void begin_segment(uint32_t p_frame_index, uint32_t p_frames_drawn) override final;
	virtual void end_segment() override final;
	virtual void set_object_name(
		ObjectType p_type, ID p_driver_id, const String& p_name) override final;
	virtual uint64_t get_resource_native_handle(
		RDC::DriverResource p_type, ID p_driver_id) override final;
	virtual uint64_t get_total_memory_used() override final;
	virtual uint64_t get_lazily_memory_used() override final;
	virtual uint64_t limit_get(RDC::Limit p_limit) override final;
	virtual uint64_t api_trait_get(ApiTrait p_trait) override final;
	virtual bool has_feature(RDC::Features p_feature) override final;
	virtual const MultiviewCapabilities& get_multiview_capabilities() override final;
	virtual const FragmentShadingRateCapabilities&
	get_fragment_shading_rate_capabilities() override final;
	virtual const FragmentDensityMapCapabilities&
	get_fragment_density_map_capabilities() override final;
	virtual String get_api_name() const override final;
	virtual String get_api_version() const override final;
	virtual String get_pipeline_cache_uuid() const override final;
	virtual const Capabilities& get_capabilities() const override final;
	virtual const RenderingShaderContainerFormat&
	get_shader_container_format() const override final;

	virtual bool is_composite_alpha_supported(CommandQueueID p_queue) const override final;

	virtual RDC::DriverWorkarounds get_driver_workarounds() const override final;

private:
	using VersatileResource = VersatileResourceTemplate<BufferInfo, TextureInfo, VertexFormatInfo,
		ShaderInfo, UniformSetInfo, RenderPassInfo, CommandBufferInfo>;
	PagedAllocator<VersatileResource, true> resources_allocator;

public:
	RenderingDeviceDriverVulkan(RenderingContextDriverVulkan* p_context_driver);
	virtual ~RenderingDeviceDriverVulkan();
};

using VKC = RenderingContextDriverVulkan;

#if defined(SWAPPY_FRAME_PACING_ENABLED)
#include <thirdparty/swappy-frame-pacing/swappyVk.h>
#include "servers/display/display_server.h"
#endif

#define ARRAY_SIZE(a) std_size(a)

// Disable raytracing support on macOS and iOS due to MoltenVK limitations.
#if !(defined(MACOS_ENABLED) || defined(IOS_ENABLED))
#define VULKAN_RAYTRACING_ENABLED 1
#else
#define VULKAN_RAYTRACING_ENABLED 0
#endif

#define PRINT_NATIVE_COMMANDS 0

// Enable the use of re-spirv for optimizing shaders after applying specialization constants.
#define RESPV_ENABLED 1

// Only enable function inlining for re-spirv when dealing with a shader that uses specialization
// constants.
#define RESPV_ONLY_INLINE_SHADERS_WITH_SPEC_CONSTANTS 1

// Print additional information about every shader optimized with re-spirv.
#define RESPV_VERBOSE 0

// Disable dead code elimination when using re-spirv.
#define RESPV_DONT_REMOVE_DEAD_CODE 0

// Record numerous statistics about pipeline creation such as time and shader sizes. When combined
// with enabling and disabling re-spirv, this can be used to measure its effects.
#define RECORD_PIPELINE_STATISTICS 0

#if RECORD_PIPELINE_STATISTICS
#define RECORD_PIPELINE_STATISTICS_PATH "./pipelines.csv"
#endif

#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
static const uint32_t BREADCRUMB_BUFFER_ENTRIES = 512u;
#endif

static const uint32_t MAX_DYNAMIC_BUFFERS = 8u; // Minimum guaranteed by Vulkan.

static const VkFormat RD_TO_VK_FORMAT[RDC::DATA_FORMAT_MAX] = {
	VK_FORMAT_R4G4_UNORM_PACK8,
	VK_FORMAT_R4G4B4A4_UNORM_PACK16,
	VK_FORMAT_B4G4R4A4_UNORM_PACK16,
	VK_FORMAT_R5G6B5_UNORM_PACK16,
	VK_FORMAT_B5G6R5_UNORM_PACK16,
	VK_FORMAT_R5G5B5A1_UNORM_PACK16,
	VK_FORMAT_B5G5R5A1_UNORM_PACK16,
	VK_FORMAT_A1R5G5B5_UNORM_PACK16,
	VK_FORMAT_R8_UNORM,
	VK_FORMAT_R8_SNORM,
	VK_FORMAT_R8_USCALED,
	VK_FORMAT_R8_SSCALED,
	VK_FORMAT_R8_UINT,
	VK_FORMAT_R8_SINT,
	VK_FORMAT_R8_SRGB,
	VK_FORMAT_R8G8_UNORM,
	VK_FORMAT_R8G8_SNORM,
	VK_FORMAT_R8G8_USCALED,
	VK_FORMAT_R8G8_SSCALED,
	VK_FORMAT_R8G8_UINT,
	VK_FORMAT_R8G8_SINT,
	VK_FORMAT_R8G8_SRGB,
	VK_FORMAT_R8G8B8_UNORM,
	VK_FORMAT_R8G8B8_SNORM,
	VK_FORMAT_R8G8B8_USCALED,
	VK_FORMAT_R8G8B8_SSCALED,
	VK_FORMAT_R8G8B8_UINT,
	VK_FORMAT_R8G8B8_SINT,
	VK_FORMAT_R8G8B8_SRGB,
	VK_FORMAT_B8G8R8_UNORM,
	VK_FORMAT_B8G8R8_SNORM,
	VK_FORMAT_B8G8R8_USCALED,
	VK_FORMAT_B8G8R8_SSCALED,
	VK_FORMAT_B8G8R8_UINT,
	VK_FORMAT_B8G8R8_SINT,
	VK_FORMAT_B8G8R8_SRGB,
	VK_FORMAT_R8G8B8A8_UNORM,
	VK_FORMAT_R8G8B8A8_SNORM,
	VK_FORMAT_R8G8B8A8_USCALED,
	VK_FORMAT_R8G8B8A8_SSCALED,
	VK_FORMAT_R8G8B8A8_UINT,
	VK_FORMAT_R8G8B8A8_SINT,
	VK_FORMAT_R8G8B8A8_SRGB,
	VK_FORMAT_B8G8R8A8_UNORM,
	VK_FORMAT_B8G8R8A8_SNORM,
	VK_FORMAT_B8G8R8A8_USCALED,
	VK_FORMAT_B8G8R8A8_SSCALED,
	VK_FORMAT_B8G8R8A8_UINT,
	VK_FORMAT_B8G8R8A8_SINT,
	VK_FORMAT_B8G8R8A8_SRGB,
	VK_FORMAT_A8B8G8R8_UNORM_PACK32,
	VK_FORMAT_A8B8G8R8_SNORM_PACK32,
	VK_FORMAT_A8B8G8R8_USCALED_PACK32,
	VK_FORMAT_A8B8G8R8_SSCALED_PACK32,
	VK_FORMAT_A8B8G8R8_UINT_PACK32,
	VK_FORMAT_A8B8G8R8_SINT_PACK32,
	VK_FORMAT_A8B8G8R8_SRGB_PACK32,
	VK_FORMAT_A2R10G10B10_UNORM_PACK32,
	VK_FORMAT_A2R10G10B10_SNORM_PACK32,
	VK_FORMAT_A2R10G10B10_USCALED_PACK32,
	VK_FORMAT_A2R10G10B10_SSCALED_PACK32,
	VK_FORMAT_A2R10G10B10_UINT_PACK32,
	VK_FORMAT_A2R10G10B10_SINT_PACK32,
	VK_FORMAT_A2B10G10R10_UNORM_PACK32,
	VK_FORMAT_A2B10G10R10_SNORM_PACK32,
	VK_FORMAT_A2B10G10R10_USCALED_PACK32,
	VK_FORMAT_A2B10G10R10_SSCALED_PACK32,
	VK_FORMAT_A2B10G10R10_UINT_PACK32,
	VK_FORMAT_A2B10G10R10_SINT_PACK32,
	VK_FORMAT_R16_UNORM,
	VK_FORMAT_R16_SNORM,
	VK_FORMAT_R16_USCALED,
	VK_FORMAT_R16_SSCALED,
	VK_FORMAT_R16_UINT,
	VK_FORMAT_R16_SINT,
	VK_FORMAT_R16_SFLOAT,
	VK_FORMAT_R16G16_UNORM,
	VK_FORMAT_R16G16_SNORM,
	VK_FORMAT_R16G16_USCALED,
	VK_FORMAT_R16G16_SSCALED,
	VK_FORMAT_R16G16_UINT,
	VK_FORMAT_R16G16_SINT,
	VK_FORMAT_R16G16_SFLOAT,
	VK_FORMAT_R16G16B16_UNORM,
	VK_FORMAT_R16G16B16_SNORM,
	VK_FORMAT_R16G16B16_USCALED,
	VK_FORMAT_R16G16B16_SSCALED,
	VK_FORMAT_R16G16B16_UINT,
	VK_FORMAT_R16G16B16_SINT,
	VK_FORMAT_R16G16B16_SFLOAT,
	VK_FORMAT_R16G16B16A16_UNORM,
	VK_FORMAT_R16G16B16A16_SNORM,
	VK_FORMAT_R16G16B16A16_USCALED,
	VK_FORMAT_R16G16B16A16_SSCALED,
	VK_FORMAT_R16G16B16A16_UINT,
	VK_FORMAT_R16G16B16A16_SINT,
	VK_FORMAT_R16G16B16A16_SFLOAT,
	VK_FORMAT_R32_UINT,
	VK_FORMAT_R32_SINT,
	VK_FORMAT_R32_SFLOAT,
	VK_FORMAT_R32G32_UINT,
	VK_FORMAT_R32G32_SINT,
	VK_FORMAT_R32G32_SFLOAT,
	VK_FORMAT_R32G32B32_UINT,
	VK_FORMAT_R32G32B32_SINT,
	VK_FORMAT_R32G32B32_SFLOAT,
	VK_FORMAT_R32G32B32A32_UINT,
	VK_FORMAT_R32G32B32A32_SINT,
	VK_FORMAT_R32G32B32A32_SFLOAT,
	VK_FORMAT_R64_UINT,
	VK_FORMAT_R64_SINT,
	VK_FORMAT_R64_SFLOAT,
	VK_FORMAT_R64G64_UINT,
	VK_FORMAT_R64G64_SINT,
	VK_FORMAT_R64G64_SFLOAT,
	VK_FORMAT_R64G64B64_UINT,
	VK_FORMAT_R64G64B64_SINT,
	VK_FORMAT_R64G64B64_SFLOAT,
	VK_FORMAT_R64G64B64A64_UINT,
	VK_FORMAT_R64G64B64A64_SINT,
	VK_FORMAT_R64G64B64A64_SFLOAT,
	VK_FORMAT_B10G11R11_UFLOAT_PACK32,
	VK_FORMAT_E5B9G9R9_UFLOAT_PACK32,
	VK_FORMAT_D16_UNORM,
	VK_FORMAT_X8_D24_UNORM_PACK32,
	VK_FORMAT_D32_SFLOAT,
	VK_FORMAT_S8_UINT,
	VK_FORMAT_D16_UNORM_S8_UINT,
	VK_FORMAT_D24_UNORM_S8_UINT,
	VK_FORMAT_D32_SFLOAT_S8_UINT,
	VK_FORMAT_BC1_RGB_UNORM_BLOCK,
	VK_FORMAT_BC1_RGB_SRGB_BLOCK,
	VK_FORMAT_BC1_RGBA_UNORM_BLOCK,
	VK_FORMAT_BC1_RGBA_SRGB_BLOCK,
	VK_FORMAT_BC2_UNORM_BLOCK,
	VK_FORMAT_BC2_SRGB_BLOCK,
	VK_FORMAT_BC3_UNORM_BLOCK,
	VK_FORMAT_BC3_SRGB_BLOCK,
	VK_FORMAT_BC4_UNORM_BLOCK,
	VK_FORMAT_BC4_SNORM_BLOCK,
	VK_FORMAT_BC5_UNORM_BLOCK,
	VK_FORMAT_BC5_SNORM_BLOCK,
	VK_FORMAT_BC6H_UFLOAT_BLOCK,
	VK_FORMAT_BC6H_SFLOAT_BLOCK,
	VK_FORMAT_BC7_UNORM_BLOCK,
	VK_FORMAT_BC7_SRGB_BLOCK,
	VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK,
	VK_FORMAT_ETC2_R8G8B8_SRGB_BLOCK,
	VK_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK,
	VK_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK,
	VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK,
	VK_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK,
	VK_FORMAT_EAC_R11_UNORM_BLOCK,
	VK_FORMAT_EAC_R11_SNORM_BLOCK,
	VK_FORMAT_EAC_R11G11_UNORM_BLOCK,
	VK_FORMAT_EAC_R11G11_SNORM_BLOCK,
	VK_FORMAT_ASTC_4x4_UNORM_BLOCK,
	VK_FORMAT_ASTC_4x4_SRGB_BLOCK,
	VK_FORMAT_ASTC_5x4_UNORM_BLOCK,
	VK_FORMAT_ASTC_5x4_SRGB_BLOCK,
	VK_FORMAT_ASTC_5x5_UNORM_BLOCK,
	VK_FORMAT_ASTC_5x5_SRGB_BLOCK,
	VK_FORMAT_ASTC_6x5_UNORM_BLOCK,
	VK_FORMAT_ASTC_6x5_SRGB_BLOCK,
	VK_FORMAT_ASTC_6x6_UNORM_BLOCK,
	VK_FORMAT_ASTC_6x6_SRGB_BLOCK,
	VK_FORMAT_ASTC_8x5_UNORM_BLOCK,
	VK_FORMAT_ASTC_8x5_SRGB_BLOCK,
	VK_FORMAT_ASTC_8x6_UNORM_BLOCK,
	VK_FORMAT_ASTC_8x6_SRGB_BLOCK,
	VK_FORMAT_ASTC_8x8_UNORM_BLOCK,
	VK_FORMAT_ASTC_8x8_SRGB_BLOCK,
	VK_FORMAT_ASTC_10x5_UNORM_BLOCK,
	VK_FORMAT_ASTC_10x5_SRGB_BLOCK,
	VK_FORMAT_ASTC_10x6_UNORM_BLOCK,
	VK_FORMAT_ASTC_10x6_SRGB_BLOCK,
	VK_FORMAT_ASTC_10x8_UNORM_BLOCK,
	VK_FORMAT_ASTC_10x8_SRGB_BLOCK,
	VK_FORMAT_ASTC_10x10_UNORM_BLOCK,
	VK_FORMAT_ASTC_10x10_SRGB_BLOCK,
	VK_FORMAT_ASTC_12x10_UNORM_BLOCK,
	VK_FORMAT_ASTC_12x10_SRGB_BLOCK,
	VK_FORMAT_ASTC_12x12_UNORM_BLOCK,
	VK_FORMAT_ASTC_12x12_SRGB_BLOCK,
	VK_FORMAT_G8B8G8R8_422_UNORM,
	VK_FORMAT_B8G8R8G8_422_UNORM,
	VK_FORMAT_G8_B8_R8_3PLANE_420_UNORM,
	VK_FORMAT_G8_B8R8_2PLANE_420_UNORM,
	VK_FORMAT_G8_B8_R8_3PLANE_422_UNORM,
	VK_FORMAT_G8_B8R8_2PLANE_422_UNORM,
	VK_FORMAT_G8_B8_R8_3PLANE_444_UNORM,
	VK_FORMAT_R10X6_UNORM_PACK16,
	VK_FORMAT_R10X6G10X6_UNORM_2PACK16,
	VK_FORMAT_R10X6G10X6B10X6A10X6_UNORM_4PACK16,
	VK_FORMAT_G10X6B10X6G10X6R10X6_422_UNORM_4PACK16,
	VK_FORMAT_B10X6G10X6R10X6G10X6_422_UNORM_4PACK16,
	VK_FORMAT_G10X6_B10X6_R10X6_3PLANE_420_UNORM_3PACK16,
	VK_FORMAT_G10X6_B10X6R10X6_2PLANE_420_UNORM_3PACK16,
	VK_FORMAT_G10X6_B10X6_R10X6_3PLANE_422_UNORM_3PACK16,
	VK_FORMAT_G10X6_B10X6R10X6_2PLANE_422_UNORM_3PACK16,
	VK_FORMAT_G10X6_B10X6_R10X6_3PLANE_444_UNORM_3PACK16,
	VK_FORMAT_R12X4_UNORM_PACK16,
	VK_FORMAT_R12X4G12X4_UNORM_2PACK16,
	VK_FORMAT_R12X4G12X4B12X4A12X4_UNORM_4PACK16,
	VK_FORMAT_G12X4B12X4G12X4R12X4_422_UNORM_4PACK16,
	VK_FORMAT_B12X4G12X4R12X4G12X4_422_UNORM_4PACK16,
	VK_FORMAT_G12X4_B12X4_R12X4_3PLANE_420_UNORM_3PACK16,
	VK_FORMAT_G12X4_B12X4R12X4_2PLANE_420_UNORM_3PACK16,
	VK_FORMAT_G12X4_B12X4_R12X4_3PLANE_422_UNORM_3PACK16,
	VK_FORMAT_G12X4_B12X4R12X4_2PLANE_422_UNORM_3PACK16,
	VK_FORMAT_G12X4_B12X4_R12X4_3PLANE_444_UNORM_3PACK16,
	VK_FORMAT_G16B16G16R16_422_UNORM,
	VK_FORMAT_B16G16R16G16_422_UNORM,
	VK_FORMAT_G16_B16_R16_3PLANE_420_UNORM,
	VK_FORMAT_G16_B16R16_2PLANE_420_UNORM,
	VK_FORMAT_G16_B16_R16_3PLANE_422_UNORM,
	VK_FORMAT_G16_B16R16_2PLANE_422_UNORM,
	VK_FORMAT_G16_B16_R16_3PLANE_444_UNORM,
	VK_FORMAT_ASTC_4x4_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_5x4_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_5x5_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_6x5_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_6x6_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_8x5_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_8x6_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_8x8_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_10x5_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_10x6_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_10x8_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_10x10_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_12x10_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_12x12_SFLOAT_BLOCK,
};

static VkImageLayout RD_TO_VK_LAYOUT[RDD::TEXTURE_LAYOUT_MAX] = {
	VK_IMAGE_LAYOUT_UNDEFINED,						  // TEXTURE_LAYOUT_UNDEFINED
	VK_IMAGE_LAYOUT_GENERAL,						  // TEXTURE_LAYOUT_GENERAL
	VK_IMAGE_LAYOUT_GENERAL,						  // TEXTURE_LAYOUT_STORAGE_OPTIMAL
	VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,		  // TEXTURE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
	VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, // TEXTURE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
	VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, // TEXTURE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL
	VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,		 // TEXTURE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
	VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,			 // TEXTURE_LAYOUT_COPY_SRC_OPTIMAL
	VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,			 // TEXTURE_LAYOUT_COPY_DST_OPTIMAL
	VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,			 // TEXTURE_LAYOUT_RESOLVE_SRC_OPTIMAL
	VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,			 // TEXTURE_LAYOUT_RESOLVE_DST_OPTIMAL
	VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL_KHR, // TEXTURE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL
	VK_IMAGE_LAYOUT_FRAGMENT_DENSITY_MAP_OPTIMAL_EXT, // TEXTURE_LAYOUT_FRAGMENT_DENSITY_MAP_ATTACHMENT_OPTIMAL
};

static VkPipelineStageFlags _rd_to_vk_pipeline_stages(uint32_t p_stages)
{
	VkPipelineStageFlags vk_flags = 0;
	if (Utils::has_flag(p_stages, RDD::PIPELINE_STAGE_COPY_BIT) ||
		Utils::has_flag(p_stages, RDD::PIPELINE_STAGE_RESOLVE_BIT)) {
		// Transfer has been split into copy and resolve bits. Clear them and merge them into one
		// bit.
		vk_flags = Utils::set_flag(vk_flags, VK_PIPELINE_STAGE_TRANSFER_BIT);
		p_stages = Utils::clear_flag(p_stages, RDD::PIPELINE_STAGE_COPY_BIT);
		p_stages = Utils::clear_flag(p_stages, RDD::PIPELINE_STAGE_RESOLVE_BIT);
	}

	if (Utils::has_flag(p_stages, RDD::PIPELINE_STAGE_CLEAR_STORAGE_BIT)) {
		// Vulkan should never use this as API_TRAIT_CLEAR_RESOURCES_WITH_VIEWS is not specified.
		// Therefore, storage is never cleared with an explicit command.
		p_stages = Utils::clear_flag(p_stages, RDD::PIPELINE_STAGE_CLEAR_STORAGE_BIT);
	}

	// The rest of the flags have compatible numeric values with Vulkan.
	return VkPipelineStageFlags(int64_t(p_stages)) | vk_flags;
}

static VkAccessFlags _rd_to_vk_access_flags(uint32_t p_access)
{
	VkAccessFlags vk_flags = 0;
	if (Utils::has_flag(p_access, RDD::BARRIER_ACCESS_COPY_READ_BIT) ||
		Utils::has_flag(p_access, RDD::BARRIER_ACCESS_RESOLVE_READ_BIT)) {
		vk_flags = Utils::set_flag(vk_flags, VK_ACCESS_TRANSFER_READ_BIT);
		p_access = Utils::clear_flag(p_access, RDD::BARRIER_ACCESS_COPY_READ_BIT);
		p_access = Utils::clear_flag(p_access, RDD::BARRIER_ACCESS_RESOLVE_READ_BIT);
	}

	if (Utils::has_flag(p_access, RDD::BARRIER_ACCESS_COPY_WRITE_BIT) ||
		Utils::has_flag(p_access, RDD::BARRIER_ACCESS_RESOLVE_WRITE_BIT)) {
		vk_flags = Utils::set_flag(vk_flags, VK_ACCESS_TRANSFER_WRITE_BIT);
		p_access = Utils::clear_flag(p_access, RDD::BARRIER_ACCESS_COPY_WRITE_BIT);
		p_access = Utils::clear_flag(p_access, RDD::BARRIER_ACCESS_RESOLVE_WRITE_BIT);
	}

	if (Utils::has_flag(p_access, RDD::BARRIER_ACCESS_STORAGE_CLEAR_BIT)) {
		// Vulkan should never use this as API_TRAIT_CLEAR_RESOURCES_WITH_VIEWS is not specified.
		// Therefore, storage is never cleared with an explicit command.
		p_access = Utils::clear_flag(p_access, RDD::BARRIER_ACCESS_STORAGE_CLEAR_BIT);
	}

	// The rest of the flags have compatible numeric values with Vulkan.
	return VkAccessFlags(int64_t(p_access)) | vk_flags;
}

// RDD::CompareOperator == VkCompareOp.
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_NEVER, VK_COMPARE_OP_NEVER));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_LESS, VK_COMPARE_OP_LESS));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_EQUAL, VK_COMPARE_OP_EQUAL));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_LESS_OR_EQUAL, VK_COMPARE_OP_LESS_OR_EQUAL));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_GREATER, VK_COMPARE_OP_GREATER));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_NOT_EQUAL, VK_COMPARE_OP_NOT_EQUAL));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_GREATER_OR_EQUAL, VK_COMPARE_OP_GREATER_OR_EQUAL));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_ALWAYS, VK_COMPARE_OP_ALWAYS));

static_assert(ARRAYS_COMPATIBLE_FIELDWISE(Rect2i, VkRect2D));

uint32_t RenderingDeviceDriverVulkan::subgroup_capabilities_supported_stages_flags_rd() const
{
	uint32_t flags = 0;

	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_VERTEX_BIT) {
		flags += RDC::SHADER_STAGE_VERTEX_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT) {
		flags += RDC::SHADER_STAGE_TESSELATION_CONTROL_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT) {
		flags += RDC::SHADER_STAGE_TESSELATION_EVALUATION_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_GEOMETRY_BIT) {
		// FIXME: Add shader stage geometry bit.
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_FRAGMENT_BIT) {
		flags += RDC::SHADER_STAGE_FRAGMENT_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_COMPUTE_BIT) {
		flags += RDC::SHADER_STAGE_COMPUTE_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_RAYGEN_BIT_KHR) {
		flags += RDC::SHADER_STAGE_RAYGEN_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_ANY_HIT_BIT_KHR) {
		flags += RDC::SHADER_STAGE_ANY_HIT_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR) {
		flags += RDC::SHADER_STAGE_CLOSEST_HIT_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_MISS_BIT_KHR) {
		flags += RDC::SHADER_STAGE_MISS_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_INTERSECTION_BIT_KHR) {
		flags += RDC::SHADER_STAGE_INTERSECTION_BIT;
	}

	return flags;
}

String RenderingDeviceDriverVulkan::subgroup_capabilities_supported_stages_desc() const
{
	String res;

	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_VERTEX_BIT) {
		res += ", STAGE_VERTEX";
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT) {
		res += ", STAGE_TESSELLATION_CONTROL";
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT) {
		res += ", STAGE_TESSELLATION_EVALUATION";
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_GEOMETRY_BIT) {
		res += ", STAGE_GEOMETRY";
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_FRAGMENT_BIT) {
		res += ", STAGE_FRAGMENT";
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_COMPUTE_BIT) {
		res += ", STAGE_COMPUTE";
	}

	// These are not defined on Android GRMBL.
	if (subgroup_capabilities_supported_stages & 0x00000100 /* VK_SHADER_STAGE_RAYGEN_BIT_KHR */) {
		res += ", STAGE_RAYGEN_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00000200 /* VK_SHADER_STAGE_ANY_HIT_BIT_KHR */) {
		res += ", STAGE_ANY_HIT_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00000400 /* VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR */) {
		res += ", STAGE_CLOSEST_HIT_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00000800 /* VK_SHADER_STAGE_MISS_BIT_KHR */) {
		res += ", STAGE_MISS_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00001000 /* VK_SHADER_STAGE_INTERSECTION_BIT_KHR */) {
		res += ", STAGE_INTERSECTION_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00002000 /* VK_SHADER_STAGE_CALLABLE_BIT_KHR */) {
		res += ", STAGE_CALLABLE_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00000040 /* VK_SHADER_STAGE_TASK_BIT_NV */) {
		res += ", STAGE_TASK_NV";
	}
	if (subgroup_capabilities_supported_stages & 0x00000080 /* VK_SHADER_STAGE_MESH_BIT_NV */) {
		res += ", STAGE_MESH_NV";
	}

	return res.substr(2); // Remove first ", ".
}

uint32_t RenderingDeviceDriverVulkan::subgroup_capabilities_supported_operations_flags_rd() const
{
	uint32_t flags = 0;

	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_BASIC_BIT) {
		flags += RDC::SUBGROUP_BASIC_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_VOTE_BIT) {
		flags += RDC::SUBGROUP_VOTE_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_ARITHMETIC_BIT) {
		flags += RDC::SUBGROUP_ARITHMETIC_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_BALLOT_BIT) {
		flags += RDC::SUBGROUP_BALLOT_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_SHUFFLE_BIT) {
		flags += RDC::SUBGROUP_SHUFFLE_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_SHUFFLE_RELATIVE_BIT) {
		flags += RDC::SUBGROUP_SHUFFLE_RELATIVE_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_CLUSTERED_BIT) {
		flags += RDC::SUBGROUP_CLUSTERED_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_QUAD_BIT) {
		flags += RDC::SUBGROUP_QUAD_BIT;
	}

	return flags;
}

String RenderingDeviceDriverVulkan::subgroup_capabilities_supported_operations_desc() const
{
	String res;

	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_BASIC_BIT) {
		res += ", FEATURE_BASIC";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_VOTE_BIT) {
		res += ", FEATURE_VOTE";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_ARITHMETIC_BIT) {
		res += ", FEATURE_ARITHMETIC";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_BALLOT_BIT) {
		res += ", FEATURE_BALLOT";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_SHUFFLE_BIT) {
		res += ", FEATURE_SHUFFLE";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_SHUFFLE_RELATIVE_BIT) {
		res += ", FEATURE_SHUFFLE_RELATIVE";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_CLUSTERED_BIT) {
		res += ", FEATURE_CLUSTERED";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_QUAD_BIT) {
		res += ", FEATURE_QUAD";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_PARTITIONED_BIT_NV) {
		res += ", FEATURE_PARTITIONED_NV";
	}

	return res.substr(2); // Remove first ", ".
}

void RenderingDeviceDriverVulkan::_register_requested_device_extension(
	const CharString& p_extension_name, bool p_required)
{
	ERR_FAIL_COND(requested_device_extensions.has(p_extension_name));
	requested_device_extensions[p_extension_name] = p_required;
}

Error RenderingDeviceDriverVulkan::_initialize_device_extensions()
{
	enabled_device_extension_names.clear();

	_register_requested_device_extension(VK_KHR_SWAPCHAIN_EXTENSION_NAME, true);
	_register_requested_device_extension(VK_KHR_MULTIVIEW_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_EXT_FRAGMENT_DENSITY_MAP_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_EXT_FRAGMENT_DENSITY_MAP_2_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_QCOM_FRAGMENT_DENSITY_MAP_OFFSET_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_STORAGE_BUFFER_STORAGE_CLASS_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_16BIT_STORAGE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_IMAGE_FORMAT_LIST_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_MAINTENANCE_2_EXTENSION_NAME, false);
	_register_requested_device_extension(
		VK_EXT_PIPELINE_CREATION_CACHE_CONTROL_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_EXT_SUBGROUP_SIZE_CONTROL_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_EXT_ASTC_DECODE_MODE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_VULKAN_MEMORY_MODEL_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_EXT_TEXTURE_COMPRESSION_ASTC_HDR_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_DEPTH_STENCIL_RESOLVE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_NV_RAY_TRACING_VALIDATION_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME, false);

	// We don't actually use this extension, but some runtime components on some platforms
	// can and will fill the validation layers with useless info otherwise if not enabled.
	_register_requested_device_extension(VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME, false);

	if (Engine::is_generate_spirv_debug_info_enabled()) {
		_register_requested_device_extension(VK_KHR_SHADER_NON_SEMANTIC_INFO_EXTENSION_NAME, true);
	}

#if defined(VK_TRACK_DEVICE_MEMORY)
	if (Engine::is_extra_gpu_memory_tracking_enabled()) {
		_register_requested_device_extension(VK_EXT_DEVICE_MEMORY_REPORT_EXTENSION_NAME, false);
	}
#endif
	_register_requested_device_extension(VK_EXT_DEVICE_FAULT_EXTENSION_NAME, false);

	{
		// Debug marker extensions.
		// Should be last element in the array.
#ifdef DEV_ENABLED
		bool want_debug_markers = true;
#else
		bool want_debug_markers = OS::is_stdout_verbose();
#endif
		if (want_debug_markers) {
			_register_requested_device_extension(VK_EXT_DEBUG_MARKER_EXTENSION_NAME, false);
		}
	}

	_register_requested_device_extension(VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME, false);

	uint32_t device_extension_count = 0;
	VkResult err = vkEnumerateDeviceExtensionProperties(
		physical_device, nullptr, &device_extension_count, nullptr);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan device extension count (VkResult error %d).", err));
	ERR_FAIL_COND_V_MSG(device_extension_count == 0, ERR_CANT_CREATE,
		"Couldn't find any Vulkan device extensions. Do you have a compatible Vulkan installable "
		"client driver (ICD) installed?");

	TightLocalVector<VkExtensionProperties> device_extensions;
	device_extensions.resize(device_extension_count);
	err = vkEnumerateDeviceExtensionProperties(
		physical_device, nullptr, &device_extension_count, device_extensions.ptr());
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan device extension properties (VkResult error %d).", err));

#if defined(SWAPPY_FRAME_PACING_ENABLED)
	if (swappy_frame_pacer_enable) {
		char** swappy_required_extensions;
		uint32_t swappy_required_extensions_count = 0;
		// Determine number of extensions required by Swappy frame pacer.
		SwappyVk_determineDeviceExtensions(physical_device, device_extension_count,
			device_extensions.ptr(), &swappy_required_extensions_count, nullptr);

		if (swappy_required_extensions_count < device_extension_count) {
			// Determine the actual extensions.
			swappy_required_extensions =
				(char**)malloc(swappy_required_extensions_count * sizeof(char*));
			char* pRequiredExtensionsData =
				(char*)malloc(swappy_required_extensions_count * (VK_MAX_EXTENSION_NAME_SIZE + 1));
			for (uint32_t i = 0; i < swappy_required_extensions_count; i++) {
				swappy_required_extensions[i] =
					&pRequiredExtensionsData[i * (VK_MAX_EXTENSION_NAME_SIZE + 1)];
			}
			SwappyVk_determineDeviceExtensions(physical_device, device_extension_count,
				device_extensions.ptr(), &swappy_required_extensions_count,
				swappy_required_extensions);

			// Enable extensions requested by Swappy.
			for (uint32_t i = 0; i < swappy_required_extensions_count; i++) {
				CharString extension_name(swappy_required_extensions[i]);
				if (requested_device_extensions.has(extension_name)) {
					enabled_device_extension_names.insert(extension_name);
				}
			}

			free(pRequiredExtensionsData);
			free(swappy_required_extensions);
		}
	}
#endif

#ifdef DEV_ENABLED
	for (uint32_t i = 0; i < device_extension_count; i++) {
		print_verbose(String("Vulkan: Found device extension ") +
					  String::utf8(device_extensions[i].extensionName));
	}
#endif

	// Enable all extensions that are supported and requested.
	for (uint32_t i = 0; i < device_extension_count; i++) {
		CharString extension_name(device_extensions[i].extensionName);
		if (requested_device_extensions.has(extension_name)) {
			enabled_device_extension_names.insert(extension_name);
		}
	}

	// Now check our requested extensions.
	for (KeyValue<CharString, bool>& requested_extension : requested_device_extensions) {
		if (!enabled_device_extension_names.has(requested_extension.key)) {
			if (requested_extension.value) {
				ERR_FAIL_V_MSG(ERR_BUG, String("Required Vulkan device extension ") +
											String::utf8(requested_extension.key) +
											String(" not found."));
			}
			else {
				print_verbose(String("Optional Vulkan device extension ") +
							  String::utf8(requested_extension.key) + String(" not found"));
			}
		}
	}

	return OK;
}

void RenderingDeviceDriverVulkan::_check_driver_workarounds(
	const VkPhysicalDeviceProperties& p_device_properties,
	const VkPhysicalDeviceDriverPropertiesKHR* p_driver_properties)
{
	// Workaround a driver bug on Adreno 5XX GPUs that causes a crash when
	// there are empty descriptor set layouts placed between non-empty ones.
	adreno_5xx_empty_descriptor_set_layout_workaround =
		p_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM &&
		p_device_properties.deviceID >= 0x5000000 && p_device_properties.deviceID < 0x6000000;

	// Workaround for the Adreno 6XX family of devices.
	//
	// There's a known issue with the Vulkan driver in this family of devices where it'll crash if a
	// dynamic state for drawing is used in a command buffer before a dispatch call is issued. As
	// both dynamic scissor and viewport are basic requirements for the engine to not bake this
	// state into the PSO, the only known way to fix this issue is to reset the command buffer
	// entirely.
	//
	// As the render graph has no built in limitations of whether it'll issue compute work before
	// anything needs to draw on the frame, and there's no guarantee that compute work will never be
	// dependent on rasterization in the future, this workaround will end recording on the current
	// command buffer any time a compute list is encountered after a draw list was executed. A new
	// command buffer will be created afterwards and the appropriate synchronization primitives will
	// be inserted.
	//
	// Executing this workaround has the added cost of synchronization between all the command
	// buffers that are created as well as all the individual submissions. This performance hit is
	// accepted for the sake of being able to support these devices without limiting the design of
	// the renderer.
	//
	// This bug was fixed in driver version 512.503.0, so we only enabled it on devices older than
	// this.
	//
	driver_workarounds[0] =
		p_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM &&
		p_device_properties.deviceID >= 0x6000000 && // Adreno 6xx
		p_device_properties.driverVersion < VK_MAKE_VERSION(512, 503, 0) &&
		strstr(p_device_properties.deviceName, "Turnip") == nullptr;

	// Don't print pipeline compilation errors on Adreno 660, as they are expected to happen on this
	// device with ubershaders. Unhandled error cases will still pop up elsewhere in RD. (eg. when
	// attempting to bind an invalid pipeline.)
	driver_workarounds[1] =
		p_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM &&
		p_device_properties.deviceID == 0x6060001 && // Adreno 660
		strstr(p_device_properties.deviceName, "Turnip") == nullptr;

	// Workaround a driver bug on Adreno 730 GPUs that keeps leaking memory on each call to
	// vkResetDescriptorPool. Which eventually run out of memory. In such case we should not be
	// using linear allocated pools Bug introduced in driver 512.597.0 and fixed in 512.671.0.
	// Confirmed by Qualcomm.
	if (linear_descriptor_pools_enabled) {
		const uint32_t reset_descriptor_pool_broken_driver_begin = VK_MAKE_VERSION(512u, 597u, 0u);
		const uint32_t reset_descriptor_pool_fixed_driver_begin = VK_MAKE_VERSION(512u, 671u, 0u);

		linear_descriptor_pools_enabled =
			p_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM &&
			(p_device_properties.driverVersion < reset_descriptor_pool_broken_driver_begin ||
				p_device_properties.driverVersion > reset_descriptor_pool_fixed_driver_begin);
	}

	if (p_driver_properties != nullptr) {
		// Workaround for Adreno drivers where ubershaders with a lot of constant literals crash the
		// compiler.
		driver_workarounds[2] =
			p_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM &&
			strstr(p_driver_properties->driverInfo, "Compiler Version: EV031.32.02.") != nullptr;
	}
}

void RenderingDeviceDriverVulkan::_get_device_properties()
{
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();

	if (functions.GetPhysicalDeviceProperties2 != nullptr &&
		enabled_device_extension_names.has(VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME)) {
		VkPhysicalDeviceProperties2KHR device_props = {};
		device_props.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2_KHR;

		VkPhysicalDeviceDriverPropertiesKHR driver_props = {};
		driver_props.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES_KHR;
		device_props.pNext = &driver_props;

		functions.GetPhysicalDeviceProperties2(physical_device, &device_props);
		physical_device_properties = device_props.properties;

		_check_driver_workarounds(physical_device_properties, &driver_props);

	}
	else {
		vkGetPhysicalDeviceProperties(physical_device, &physical_device_properties);

		_check_driver_workarounds(physical_device_properties, nullptr);
	}
}

Error RenderingDeviceDriverVulkan::_check_device_features()
{
	vkGetPhysicalDeviceFeatures(physical_device, &physical_device_features);

	// Check for required features.
	if (!physical_device_features.imageCubeArray || !physical_device_features.independentBlend) {
		String error_string = vformat("Your GPU (%s) does not support the following features which "
									  "are required to use Vulkan-based renderers in Godot:\n\n",
			context_device.name);
		if (!physical_device_features.imageCubeArray) {
			error_string += "- No support for image cube arrays.\n";
		}
		if (!physical_device_features.independentBlend) {
			error_string += "- No support for independentBlend.\n";
		}
		error_string += "\nThis is usually a hardware limitation, so updating graphics drivers "
						"won't help in most cases.";

#if defined(ANDROID_ENABLED) || defined(IOS_ENABLED)
		// Android/iOS platform ports currently don't exit themselves when this method returns
		// `ERR_CANT_CREATE`.
		OS::alert(
			error_string + "\nClick OK to exit (black screen will be visible).");
#else
		OS::alert(error_string + "\nClick OK to exit.");
#endif

		return ERR_CANT_CREATE;
	}

	// Opt-in to the features we actually need/use. These can be changed in the future.
	// We do this for multiple reasons:
	//
	//	1. Certain features (like sparse* stuff) cause unnecessary internal driver allocations.
	//	2. Others like shaderStorageImageMultisample are a huge red flag
	//	   (MSAA + Storage is rarely needed).
	//	3. Most features when turned off aren't actually off (we just promise the driver not to use
	//them) 	   and it is validation what will complain. This allows us to target a minimum baseline.
	//
	// TODO: Allow the user to override these settings (i.e. turn off more stuff) using profiles
	// so they can target a broad range of HW. For example Mali HW does not have
	// shaderClipDistance/shaderCullDistance; thus validation would complain if such feature is
	// used; allowing them to fix the problem without even owning Mali HW to test on.
	//
	// The excluded features are:
	// - robustBufferAccess (can hamper performance on some hardware)
	// - occlusionQueryPrecise
	// - pipelineStatisticsQuery
	// - shaderStorageImageMultisample (unsupported by Intel Arc, prevents from using MSAA storage
	// accidentally)
	// - shaderResourceResidency
	// - sparseBinding (we don't use sparse features and enabling them cause extra internal
	// allocations inside the Vulkan driver we don't need)
	// - sparseResidencyBuffer
	// - sparseResidencyImage2D
	// - sparseResidencyImage3D
	// - sparseResidency2Samples
	// - sparseResidency4Samples
	// - sparseResidency8Samples
	// - sparseResidency16Samples
	// - sparseResidencyAliased
	// - inheritedQueries

#define VK_DEVICEFEATURE_ENABLE_IF(x)                                                              \
	if (physical_device_features.x) {                                                              \
		requested_device_features.x = physical_device_features.x;                                  \
	} \
	else                                                                                         \
		((void)0)

	requested_device_features = {};
	VK_DEVICEFEATURE_ENABLE_IF(fullDrawIndexUint32);
	VK_DEVICEFEATURE_ENABLE_IF(imageCubeArray);
	VK_DEVICEFEATURE_ENABLE_IF(independentBlend);
	VK_DEVICEFEATURE_ENABLE_IF(geometryShader);
	VK_DEVICEFEATURE_ENABLE_IF(tessellationShader);
	VK_DEVICEFEATURE_ENABLE_IF(sampleRateShading);
	VK_DEVICEFEATURE_ENABLE_IF(dualSrcBlend);
	VK_DEVICEFEATURE_ENABLE_IF(logicOp);
	VK_DEVICEFEATURE_ENABLE_IF(multiDrawIndirect);
	VK_DEVICEFEATURE_ENABLE_IF(drawIndirectFirstInstance);
	VK_DEVICEFEATURE_ENABLE_IF(depthClamp);
	VK_DEVICEFEATURE_ENABLE_IF(depthBiasClamp);
	VK_DEVICEFEATURE_ENABLE_IF(fillModeNonSolid);
	VK_DEVICEFEATURE_ENABLE_IF(depthBounds);
	VK_DEVICEFEATURE_ENABLE_IF(wideLines);
	VK_DEVICEFEATURE_ENABLE_IF(largePoints);
	VK_DEVICEFEATURE_ENABLE_IF(alphaToOne);
	VK_DEVICEFEATURE_ENABLE_IF(multiViewport);
	VK_DEVICEFEATURE_ENABLE_IF(samplerAnisotropy);
	VK_DEVICEFEATURE_ENABLE_IF(textureCompressionETC2);
	VK_DEVICEFEATURE_ENABLE_IF(textureCompressionASTC_LDR);
	VK_DEVICEFEATURE_ENABLE_IF(textureCompressionBC);
	VK_DEVICEFEATURE_ENABLE_IF(vertexPipelineStoresAndAtomics);
	VK_DEVICEFEATURE_ENABLE_IF(fragmentStoresAndAtomics);
	VK_DEVICEFEATURE_ENABLE_IF(shaderTessellationAndGeometryPointSize);
	VK_DEVICEFEATURE_ENABLE_IF(shaderImageGatherExtended);
	VK_DEVICEFEATURE_ENABLE_IF(shaderStorageImageExtendedFormats);
	VK_DEVICEFEATURE_ENABLE_IF(shaderStorageImageReadWithoutFormat);
	VK_DEVICEFEATURE_ENABLE_IF(shaderStorageImageWriteWithoutFormat);
	VK_DEVICEFEATURE_ENABLE_IF(shaderUniformBufferArrayDynamicIndexing);
	VK_DEVICEFEATURE_ENABLE_IF(shaderSampledImageArrayDynamicIndexing);
	VK_DEVICEFEATURE_ENABLE_IF(shaderStorageBufferArrayDynamicIndexing);
	VK_DEVICEFEATURE_ENABLE_IF(shaderStorageImageArrayDynamicIndexing);
	VK_DEVICEFEATURE_ENABLE_IF(shaderClipDistance);
	VK_DEVICEFEATURE_ENABLE_IF(shaderCullDistance);
	VK_DEVICEFEATURE_ENABLE_IF(shaderFloat64);
	VK_DEVICEFEATURE_ENABLE_IF(shaderInt64);
	VK_DEVICEFEATURE_ENABLE_IF(shaderInt16);
	VK_DEVICEFEATURE_ENABLE_IF(shaderResourceMinLod);
	VK_DEVICEFEATURE_ENABLE_IF(variableMultisampleRate);

	return OK;
}

static uint32_t _align_up(uint32_t size, uint32_t alignment)
{
	return (size + (alignment - 1)) & ~(alignment - 1);
}

Error RenderingDeviceDriverVulkan::_check_device_capabilities()
{
	// Fill device family and version.
	device_capabilities.first = DEVICE_VULKAN;
	device_capabilities.second.first = VK_API_VERSION_MAJOR(physical_device_properties.apiVersion);
	device_capabilities.second.second = VK_API_VERSION_MINOR(physical_device_properties.apiVersion);

	// Cache extension availability we query often.
	framebuffer_depth_resolve =
		enabled_device_extension_names.has(VK_KHR_DEPTH_STENCIL_RESOLVE_EXTENSION_NAME);

	bool use_fdm_offsets = false;
	if (VulkanHooks::is_bound()) {
		use_fdm_offsets = VulkanHooks::use_fragment_density_offsets();
	}

	// References:
	// https://www.khronos.org/registry/vulkan/specs/1.2-extensions/man/html/VK_KHR_multiview.html
	// https://www.khronos.org/blog/vulkan-subgroup-tutorial
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (functions.GetPhysicalDeviceFeatures2 != nullptr) {
		// We must check that the corresponding extension is present before assuming a feature as
		// enabled. See also: https://github.com/godotengine/godot/issues/65409

		void* next_features = nullptr;
		VkPhysicalDeviceVulkan12Features device_features_vk_1_2 = {};
		VkPhysicalDeviceShaderFloat16Int8FeaturesKHR shader_features = {};
		VkPhysicalDeviceBufferDeviceAddressFeaturesKHR buffer_device_address_features = {};
		VkPhysicalDeviceVulkanMemoryModelFeaturesKHR vulkan_memory_model_features = {};
		VkPhysicalDeviceFragmentShadingRateFeaturesKHR fsr_features = {};
		VkPhysicalDeviceFragmentDensityMapFeaturesEXT fdm_features = {};
		VkPhysicalDeviceFragmentDensityMapOffsetFeaturesQCOM fdmo_features_qcom = {};
		VkPhysicalDevice16BitStorageFeaturesKHR storage_feature = {};
		VkPhysicalDeviceMultiviewFeatures multiview_features = {};
		VkPhysicalDevicePipelineCreationCacheControlFeatures pipeline_cache_control_features = {};
		VkPhysicalDeviceVulkanMemoryModelFeatures memory_model_features = {};
		VkPhysicalDeviceAccelerationStructureFeaturesKHR acceleration_structure_features = {};
		VkPhysicalDeviceRayTracingPipelineFeaturesKHR raytracing_pipeline_features = {};
		VkPhysicalDeviceSynchronization2FeaturesKHR sync_2_features = {};
		VkPhysicalDeviceRayTracingValidationFeaturesNV raytracing_validation_features = {};

		const bool use_1_2_features = physical_device_properties.apiVersion >= VK_API_VERSION_1_2;
		if (use_1_2_features) {
			device_features_vk_1_2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
			device_features_vk_1_2.pNext = next_features;
			next_features = &device_features_vk_1_2;
		}
		else {
			if (enabled_device_extension_names.has(VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME)) {
				shader_features.sType =
					VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES_KHR;
				shader_features.pNext = next_features;
				next_features = &shader_features;
			}
			if (enabled_device_extension_names.has(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME)) {
				buffer_device_address_features.sType =
					VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES_KHR;
				buffer_device_address_features.pNext = next_features;
				next_features = &buffer_device_address_features;
			}
			if (enabled_device_extension_names.has(VK_KHR_VULKAN_MEMORY_MODEL_EXTENSION_NAME)) {
				vulkan_memory_model_features.sType =
					VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_MEMORY_MODEL_FEATURES_KHR;
				vulkan_memory_model_features.pNext = next_features;
				next_features = &vulkan_memory_model_features;
			}
		}

		if (enabled_device_extension_names.has(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME)) {
			fsr_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR;
			fsr_features.pNext = next_features;
			next_features = &fsr_features;
		}

		if (enabled_device_extension_names.has(VK_EXT_FRAGMENT_DENSITY_MAP_EXTENSION_NAME)) {
			fdm_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_FEATURES_EXT;
			fdm_features.pNext = next_features;
			next_features = &fdm_features;
		}

		if (use_fdm_offsets && enabled_device_extension_names.has(
								   VK_QCOM_FRAGMENT_DENSITY_MAP_OFFSET_EXTENSION_NAME)) {
			fdmo_features_qcom.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_OFFSET_FEATURES_QCOM;
			fdmo_features_qcom.pNext = next_features;
			next_features = &fdmo_features_qcom;
		}

		if (enabled_device_extension_names.has(VK_KHR_16BIT_STORAGE_EXTENSION_NAME)) {
			storage_feature.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_16BIT_STORAGE_FEATURES_KHR;
			storage_feature.pNext = next_features;
			next_features = &storage_feature;
		}

		if (enabled_device_extension_names.has(VK_KHR_MULTIVIEW_EXTENSION_NAME)) {
			multiview_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES;
			multiview_features.pNext = next_features;
			next_features = &multiview_features;
		}

		if (enabled_device_extension_names.has(
				VK_EXT_PIPELINE_CREATION_CACHE_CONTROL_EXTENSION_NAME)) {
			pipeline_cache_control_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CREATION_CACHE_CONTROL_FEATURES;
			pipeline_cache_control_features.pNext = next_features;
			next_features = &pipeline_cache_control_features;
		}

		if (enabled_device_extension_names.has(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME)) {
			memory_model_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_MEMORY_MODEL_FEATURES;
			memory_model_features.pNext = next_features;
			next_features = &memory_model_features;
		}

		if (enabled_device_extension_names.has(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME)) {
			acceleration_structure_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
			acceleration_structure_features.pNext = next_features;
			next_features = &acceleration_structure_features;
		}

		if (enabled_device_extension_names.has(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME)) {
			raytracing_pipeline_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR;
			raytracing_pipeline_features.pNext = next_features;
			next_features = &raytracing_pipeline_features;
		}

		if (enabled_device_extension_names.has(VK_NV_RAY_TRACING_VALIDATION_EXTENSION_NAME)) {
			raytracing_validation_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_VALIDATION_FEATURES_NV;
			raytracing_validation_features.pNext = next_features;
			next_features = &raytracing_validation_features;
		}

		if (enabled_device_extension_names.has(VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME)) {
			sync_2_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES;
			sync_2_features.pNext = next_features;
			next_features = &sync_2_features;
		}

		VkPhysicalDeviceFeatures2 device_features_2 = {};
		device_features_2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
		device_features_2.pNext = next_features;
		functions.GetPhysicalDeviceFeatures2(physical_device, &device_features_2);

		if (use_1_2_features) {
#ifdef MACOS_ENABLED
			ERR_FAIL_COND_V_MSG(!device_features_vk_1_2.shaderSampledImageArrayNonUniformIndexing,
				ERR_CANT_CREATE,
				"Your GPU doesn't support shaderSampledImageArrayNonUniformIndexing which is "
				"required to use the Vulkan-based renderers in Godot.");
#endif
			if (enabled_device_extension_names.has(VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME)) {
				shader_capabilities_shader_float16_is_supported =
					device_features_vk_1_2.shaderFloat16;
				shader_capabilities_shader_int8_is_supported = device_features_vk_1_2.shaderInt8;
			}
			if (enabled_device_extension_names.has(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME)) {
				buffer_device_address_support = device_features_vk_1_2.bufferDeviceAddress;
			}
			if (enabled_device_extension_names.has(VK_KHR_VULKAN_MEMORY_MODEL_EXTENSION_NAME)) {
				vulkan_memory_model_support = device_features_vk_1_2.vulkanMemoryModel;
				vulkan_memory_model_device_scope_support =
					device_features_vk_1_2.vulkanMemoryModelDeviceScope;
			}
		}
		else {
			if (enabled_device_extension_names.has(VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME)) {
				shader_capabilities_shader_float16_is_supported = shader_features.shaderFloat16;
				shader_capabilities_shader_int8_is_supported = shader_features.shaderInt8;
			}
			if (enabled_device_extension_names.has(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME)) {
				buffer_device_address_support = buffer_device_address_features.bufferDeviceAddress;
			}
			if (enabled_device_extension_names.has(VK_KHR_VULKAN_MEMORY_MODEL_EXTENSION_NAME)) {
				vulkan_memory_model_support = vulkan_memory_model_features.vulkanMemoryModel;
				vulkan_memory_model_device_scope_support =
					vulkan_memory_model_features.vulkanMemoryModelDeviceScope;
			}
		}

		if (enabled_device_extension_names.has(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME)) {
			std::get<3>(fsr_capabilities) = fsr_features.pipelineFragmentShadingRate;
			std::get<4>(fsr_capabilities) = fsr_features.primitiveFragmentShadingRate;
			std::get<5>(fsr_capabilities) = fsr_features.attachmentFragmentShadingRate;
		}

		if (enabled_device_extension_names.has(VK_EXT_FRAGMENT_DENSITY_MAP_EXTENSION_NAME)) {
			std::get<3>(fdm_capabilities) = fdm_features.fragmentDensityMap;
			std::get<4>(fdm_capabilities) = fdm_features.fragmentDensityMapDynamic;
			std::get<5>(fdm_capabilities) =
				fdm_features.fragmentDensityMapNonSubsampledImages;
		}

		if (enabled_device_extension_names.has(
				VK_QCOM_FRAGMENT_DENSITY_MAP_OFFSET_EXTENSION_NAME)) {
			std::get<7>(fdm_capabilities) = fdmo_features_qcom.fragmentDensityMapOffset;
		}

		// Multiple VRS techniques can't co-exist during the existence of one device, so we must
		// choose one at creation time and only report one of them as available.
		_choose_vrs_capabilities();

		if (enabled_device_extension_names.has(VK_KHR_MULTIVIEW_EXTENSION_NAME)) {
			multiview_capabilities.first.first = multiview_features.multiview;
			multiview_capabilities.first.second.first =
				multiview_features.multiviewGeometryShader;
			multiview_capabilities.first.second.second =
				multiview_features.multiviewTessellationShader;
		}

		if (enabled_device_extension_names.has(VK_KHR_16BIT_STORAGE_EXTENSION_NAME)) {
			storage_buffer_capabilities_storage_buffer_16_bit_access_is_supported =
				storage_feature.storageBuffer16BitAccess;
			storage_buffer_capabilities_uniform_and_storage_buffer_16_bit_access_is_supported =
				storage_feature.uniformAndStorageBuffer16BitAccess;
			storage_buffer_capabilities_storage_push_constant_16_is_supported =
				storage_feature.storagePushConstant16;
			storage_buffer_capabilities_storage_input_output_16 =
				storage_feature.storageInputOutput16;
		}

		if (enabled_device_extension_names.has(
				VK_EXT_PIPELINE_CREATION_CACHE_CONTROL_EXTENSION_NAME)) {
			pipeline_cache_control_support =
				pipeline_cache_control_features.pipelineCreationCacheControl;
		}

		if (enabled_device_extension_names.has(VK_EXT_DEVICE_FAULT_EXTENSION_NAME)) {
			device_fault_support = true;
		}
#if defined(VK_TRACK_DEVICE_MEMORY)
		if (enabled_device_extension_names.has(VK_EXT_DEVICE_MEMORY_REPORT_EXTENSION_NAME)) {
			device_memory_report_support = true;
		}
#endif

		if (enabled_device_extension_names.has(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME)) {
			acceleration_structure_capabilities_acceleration_structure_support =
				acceleration_structure_features.accelerationStructure;
		}

		if (enabled_device_extension_names.has(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME)) {
			raytracing_capabilities_raytracing_pipeline_support =
				raytracing_pipeline_features.rayTracingPipeline;
			raytracing_capabilities_validation =
				raytracing_validation_features.rayTracingValidation;
		}
	}

	if (functions.GetPhysicalDeviceProperties2 != nullptr) {
		void* next_properties = nullptr;
		VkPhysicalDeviceFragmentShadingRatePropertiesKHR fsr_properties = {};
		VkPhysicalDeviceFragmentDensityMapPropertiesEXT fdm_properties = {};
		VkPhysicalDeviceFragmentDensityMapOffsetPropertiesQCOM fdmo_properties = {};
		VkPhysicalDeviceMultiviewProperties multiview_properties = {};
		VkPhysicalDeviceSubgroupProperties subgroup_properties = {};
		VkPhysicalDeviceSubgroupSizeControlProperties subgroup_size_control_properties = {};
		VkPhysicalDeviceAccelerationStructurePropertiesKHR acceleration_structure_properties = {};
		VkPhysicalDeviceRayTracingPipelinePropertiesKHR raytracing_properties = {};
		VkPhysicalDeviceProperties2 physical_device_properties_2 = {};

		const bool use_1_1_properties = physical_device_properties.apiVersion >= VK_API_VERSION_1_1;
		if (use_1_1_properties) {
			subgroup_properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES;
			subgroup_properties.pNext = next_properties;
			next_properties = &subgroup_properties;

			subgroup_capabilities_size_control_is_supported =
				enabled_device_extension_names.has(VK_EXT_SUBGROUP_SIZE_CONTROL_EXTENSION_NAME);
			if (subgroup_capabilities_size_control_is_supported) {
				subgroup_size_control_properties.sType =
					VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_PROPERTIES;
				subgroup_size_control_properties.pNext = next_properties;
				next_properties = &subgroup_size_control_properties;
			}
		}

		if (multiview_capabilities.first.first) {
			multiview_properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_PROPERTIES;
			multiview_properties.pNext = next_properties;
			next_properties = &multiview_properties;
		}

		if (std::get<5>(fsr_capabilities)) {
			fsr_properties.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_PROPERTIES_KHR;
			fsr_properties.pNext = next_properties;
			next_properties = &fsr_properties;
		}

		if (std::get<3>(fdm_capabilities)) {
			fdm_properties.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_PROPERTIES_EXT;
			fdm_properties.pNext = next_properties;
			next_properties = &fdm_properties;
		}

		if (std::get<7>(fdm_capabilities)) {
			fdmo_properties.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_OFFSET_PROPERTIES_QCOM;
			fdmo_properties.pNext = next_properties;
			next_properties = &fdmo_properties;
		}

		if (acceleration_structure_capabilities_acceleration_structure_support) {
			acceleration_structure_properties.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;
			acceleration_structure_properties.pNext = next_properties;
			next_properties = &acceleration_structure_properties;
		}

		if (raytracing_capabilities_raytracing_pipeline_support) {
			raytracing_properties.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR;
			raytracing_properties.pNext = next_properties;
			next_properties = &raytracing_properties;
		}

		physical_device_properties_2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
		physical_device_properties_2.pNext = next_properties;
		functions.GetPhysicalDeviceProperties2(physical_device, &physical_device_properties_2);

		subgroup_capabilities_size = subgroup_properties.subgroupSize;
		subgroup_capabilities_min_size = subgroup_properties.subgroupSize;
		subgroup_capabilities_max_size = subgroup_properties.subgroupSize;
		subgroup_capabilities_supported_stages = subgroup_properties.supportedStages;
		subgroup_capabilities_supported_operations = subgroup_properties.supportedOperations;

		// Note: quadOperationsInAllStages will be true if:
		// - supportedStages has VK_SHADER_STAGE_ALL_GRAPHICS + VK_SHADER_STAGE_COMPUTE_BIT.
		// - supportedOperations has VK_SUBGROUP_FEATURE_QUAD_BIT.
		subgroup_capabilities_quad_operations_in_all_stages =
			subgroup_properties.quadOperationsInAllStages;

		if (subgroup_capabilities_size_control_is_supported &&
			(subgroup_size_control_properties.requiredSubgroupSizeStages &
				VK_SHADER_STAGE_COMPUTE_BIT)) {
			subgroup_capabilities_min_size = subgroup_size_control_properties.minSubgroupSize;
			subgroup_capabilities_max_size = subgroup_size_control_properties.maxSubgroupSize;
		}

		if (std::get<3>(fsr_capabilities) || std::get<4>(fsr_capabilities) ||
			std::get<5>(fsr_capabilities)) {
			print_verbose("- Vulkan Fragment Shading Rate supported:");
			if (std::get<3>(fsr_capabilities)) {
				print_verbose("  Pipeline fragment shading rate");
			}
			if (std::get<4>(fsr_capabilities)) {
				print_verbose("  Primitive fragment shading rate");
			}
			if (std::get<5>(fsr_capabilities)) {
				// TODO: Expose these somehow to the end user.
				std::get<0>(fsr_capabilities).x =
					fsr_properties.minFragmentShadingRateAttachmentTexelSize.width;
				std::get<0>(fsr_capabilities).y =
					fsr_properties.minFragmentShadingRateAttachmentTexelSize.height;
				std::get<1>(fsr_capabilities).x =
					fsr_properties.maxFragmentShadingRateAttachmentTexelSize.width;
				std::get<1>(fsr_capabilities).y =
					fsr_properties.maxFragmentShadingRateAttachmentTexelSize.height;
				std::get<2>(fsr_capabilities).x =
					fsr_properties.maxFragmentSize.width; // either 4 or 8
				std::get<2>(fsr_capabilities).y =
					fsr_properties.maxFragmentSize.height; // generally the same as width

				print_verbose(
					String("  Attachment fragment shading rate") + String(", min texel size: (") +
					itos(std::get<0>(fsr_capabilities).x) + String(", ") +
					itos(std::get<0>(fsr_capabilities).y) + String(")") +
					String(", max texel size: (") + itos(std::get<1>(fsr_capabilities).x) +
					String(", ") + itos(std::get<1>(fsr_capabilities).y) + String(")") +
					String(", max fragment size: (") + itos(std::get<2>(fsr_capabilities).x) +
					String(", ") + itos(std::get<2>(fsr_capabilities).y) + String(")"));
			}

		}
		else {
			print_verbose("- Vulkan Variable Rate Shading not supported");
		}

		if (std::get<3>(fdm_capabilities) ||
			std::get<4>(fdm_capabilities) ||
			std::get<5>(fdm_capabilities)) {
			std::get<0>(fdm_capabilities).x = fdm_properties.minFragmentDensityTexelSize.width;
			std::get<0>(fdm_capabilities).y = fdm_properties.minFragmentDensityTexelSize.height;
			std::get<1>(fdm_capabilities).x = fdm_properties.maxFragmentDensityTexelSize.width;
			std::get<1>(fdm_capabilities).y = fdm_properties.maxFragmentDensityTexelSize.height;
			std::get<6>(fdm_capabilities) = fdm_properties.fragmentDensityInvocations;

			print_verbose(String("- Vulkan Fragment Density Map supported") +
						  String(", min texel size: (") + itos(std::get<0>(fdm_capabilities).x) +
						  String(", ") + itos(std::get<0>(fdm_capabilities).y) + String(")") +
						  String(", max texel size: (") + itos(std::get<1>(fdm_capabilities).x) +
						  String(", ") + itos(std::get<1>(fdm_capabilities).y) + String(")"));

			if (std::get<4>(fdm_capabilities)) {
				print_verbose("  - dynamic fragment density map supported");
			}

			if (std::get<5>(fdm_capabilities)) {
				print_verbose("  - non-subsampled images supported");
			}
		}
		else {
			print_verbose("- Vulkan Fragment Density Map not supported");
		}

		if (std::get<7>(fdm_capabilities)) {
			print_verbose("- Vulkan Fragment Density Map Offset supported");

			std::get<2>(fdm_capabilities).x =
				fdmo_properties.fragmentDensityOffsetGranularity.width;
			std::get<2>(fdm_capabilities).y =
				fdmo_properties.fragmentDensityOffsetGranularity.height;

			print_verbose(vformat("  Offset granularity: (%d, %d)",
				std::get<2>(fdm_capabilities).x, std::get<2>(fdm_capabilities).y));
		}
		else if (use_fdm_offsets) {
			print_verbose("- Vulkan Fragment Density Map Offset not supported");
		}

		if (multiview_capabilities.first.first) {
			multiview_capabilities.second.first = multiview_properties.maxMultiviewViewCount;
			multiview_capabilities.second.second =
				multiview_properties.maxMultiviewInstanceIndex;

			print_verbose("- Vulkan multiview supported:");
			print_verbose("  max view count: " + itos(multiview_capabilities.second.first));
			print_verbose("  max instances: " + itos(multiview_capabilities.second.second));
		}
		else {
			print_verbose("- Vulkan multiview not supported");
		}

		print_verbose("- Vulkan subgroup:");
		print_verbose("  size: " + itos(subgroup_capabilities_size));
		print_verbose("  min size: " + itos(subgroup_capabilities_min_size));
		print_verbose("  max size: " + itos(subgroup_capabilities_max_size));
		print_verbose("  stages: " + subgroup_capabilities_supported_stages_desc());
		print_verbose("  supported ops: " + subgroup_capabilities_supported_operations_desc());
		if (subgroup_capabilities_quad_operations_in_all_stages) {
			print_verbose("  quad operations in all stages");
		}

		if (acceleration_structure_capabilities_acceleration_structure_support) {
			print_verbose("- Vulkan Acceleration Structure supported");
			acceleration_structure_capabilities_min_acceleration_structure_scratch_offset_alignment =
				acceleration_structure_properties.minAccelerationStructureScratchOffsetAlignment;
			print_verbose("  min acceleration structure scratch offset alignment: " +
						  itos(acceleration_structure_capabilities_min_acceleration_structure_scratch_offset_alignment));
		}
		else {
			print_verbose("- Vulkan Acceleration Structure not supported");
		}

		if (raytracing_capabilities_raytracing_pipeline_support) {
			raytracing_capabilities_shader_group_handle_size =
				raytracing_properties.shaderGroupHandleSize;
			raytracing_capabilities_shader_group_handle_alignment =
				raytracing_properties.shaderGroupHandleAlignment;
			raytracing_capabilities_shader_group_handle_size_aligned =
				_align_up(raytracing_capabilities_shader_group_handle_size,
					raytracing_capabilities_shader_group_handle_alignment);
			raytracing_capabilities_shader_group_base_alignment =
				raytracing_properties.shaderGroupBaseAlignment;

			print_verbose("- Vulkan Raytracing supported");
			print_verbose("  shader group handle size: " +
						  itos(raytracing_capabilities_shader_group_handle_size));
			print_verbose("  shader group handle alignment: " +
						  itos(raytracing_capabilities_shader_group_handle_alignment));
			print_verbose("  shader group handle size aligned: " +
						  itos(raytracing_capabilities_shader_group_handle_size_aligned));
			print_verbose("  shader group base alignment: " +
						  itos(raytracing_capabilities_shader_group_base_alignment));
		}
		else {
			print_verbose("- Vulkan Raytracing not supported");
		}
	}

	return OK;
}

void RenderingDeviceDriverVulkan::_choose_vrs_capabilities()
{
	bool prefer_fdm_on_qualcomm =
		physical_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM;
	if (std::get<3>(fdm_capabilities) &&
		(!std::get<5>(fsr_capabilities) || prefer_fdm_on_qualcomm)) {
		// If available, we prefer using fragment density maps on Qualcomm as they adjust tile
		// distribution when using this technique. Performance as a result is higher than when using
		// fragment shading rate.
		fsr_capabilities = FragmentShadingRateCapabilities();
	}
	else if (std::get<5>(fsr_capabilities)) {
		// Disable any possibility of fragment density maps being used.
		fdm_capabilities = FragmentDensityMapCapabilities();
	}
	else {
		// Do not report or enable any VRS capabilities if attachment is not supported.
		fsr_capabilities = FragmentShadingRateCapabilities();
		fdm_capabilities = FragmentDensityMapCapabilities();
	}
}

Error RenderingDeviceDriverVulkan::_add_queue_create_info(
	LocalVector<VkDeviceQueueCreateInfo>& r_queue_create_info)
{
	uint32_t queue_family_count = queue_family_properties.size();
	queue_families.resize(queue_family_count);

	VkQueueFlags queue_flags_mask =
		VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT;
	const uint32_t max_queue_count_per_family = 1;
	static const float queue_priorities[max_queue_count_per_family] = {};
	for (uint32_t i = 0; i < queue_family_count; i++) {
		if ((queue_family_properties[i].queueFlags & queue_flags_mask) == 0) {
			// We ignore creating queues in families that don't support any of the operations we
			// require.
			continue;
		}

		VkDeviceQueueCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		create_info.queueFamilyIndex = i;
		create_info.queueCount =
			MIN(queue_family_properties[i].queueCount, max_queue_count_per_family);
		create_info.pQueuePriorities = queue_priorities;
		r_queue_create_info.push_back(create_info);

		// Prepare the vectors where the queues will be filled out.
		queue_families[i].resize(create_info.queueCount);
	}

	return OK;
}

Error RenderingDeviceDriverVulkan::_initialize_device(
	const LocalVector<VkDeviceQueueCreateInfo>& p_queue_create_info)
{
	TightLocalVector<const char*> enabled_extension_names;
	enabled_extension_names.reserve(enabled_device_extension_names.size());
	for (const CharString& extension_name : enabled_device_extension_names) {
		enabled_extension_names.push_back(extension_name.ptr());
	}

	void* create_info_next = nullptr;
	VkPhysicalDeviceShaderFloat16Int8FeaturesKHR shader_features = {};
	shader_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES_KHR;
	shader_features.pNext = create_info_next;
	shader_features.shaderFloat16 = shader_capabilities_shader_float16_is_supported;
	shader_features.shaderInt8 = shader_capabilities_shader_int8_is_supported;
	create_info_next = &shader_features;

	VkPhysicalDeviceBufferDeviceAddressFeaturesKHR buffer_device_address_features = {};
	if (buffer_device_address_support) {
		buffer_device_address_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES_KHR;
		buffer_device_address_features.pNext = create_info_next;
		buffer_device_address_features.bufferDeviceAddress = buffer_device_address_support;
		create_info_next = &buffer_device_address_features;
	}

	VkPhysicalDeviceVulkanMemoryModelFeaturesKHR vulkan_memory_model_features = {};
	if (vulkan_memory_model_support && vulkan_memory_model_device_scope_support) {
		vulkan_memory_model_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_MEMORY_MODEL_FEATURES_KHR;
		vulkan_memory_model_features.pNext = create_info_next;
		vulkan_memory_model_features.vulkanMemoryModel = vulkan_memory_model_support;
		vulkan_memory_model_features.vulkanMemoryModelDeviceScope =
			vulkan_memory_model_device_scope_support;
		create_info_next = &vulkan_memory_model_features;
	}

	VkPhysicalDeviceFragmentShadingRateFeaturesKHR fsr_features = {};
	if (std::get<3>(fsr_capabilities) || std::get<4>(fsr_capabilities) ||
		std::get<5>(fsr_capabilities)) {
		fsr_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR;
		fsr_features.pNext = create_info_next;
		fsr_features.pipelineFragmentShadingRate = std::get<3>(fsr_capabilities);
		fsr_features.primitiveFragmentShadingRate = std::get<4>(fsr_capabilities);
		fsr_features.attachmentFragmentShadingRate = std::get<5>(fsr_capabilities);
		create_info_next = &fsr_features;
	}

	VkPhysicalDeviceFragmentDensityMapFeaturesEXT fdm_features = {};
	if (std::get<3>(fdm_capabilities) || std::get<4>(fdm_capabilities) ||
		std::get<5>(fdm_capabilities)) {
		fdm_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_FEATURES_EXT;
		fdm_features.pNext = create_info_next;
		fdm_features.fragmentDensityMap = std::get<3>(fdm_capabilities);
		fdm_features.fragmentDensityMapDynamic = std::get<4>(fdm_capabilities);
		fdm_features.fragmentDensityMapNonSubsampledImages =
			std::get<5>(fdm_capabilities);
		create_info_next = &fdm_features;
	}

	VkPhysicalDeviceFragmentDensityMapOffsetFeaturesQCOM fdm_offset_features = {};
	if (std::get<7>(fdm_capabilities)) {
		fdm_offset_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_OFFSET_FEATURES_QCOM;
		fdm_offset_features.pNext = create_info_next;
		fdm_offset_features.fragmentDensityMapOffset = VK_TRUE;
		create_info_next = &fdm_offset_features;
	}

	VkPhysicalDevicePipelineCreationCacheControlFeatures pipeline_cache_control_features = {};
	if (pipeline_cache_control_support) {
		pipeline_cache_control_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CREATION_CACHE_CONTROL_FEATURES;
		pipeline_cache_control_features.pNext = create_info_next;
		pipeline_cache_control_features.pipelineCreationCacheControl =
			pipeline_cache_control_support;
		create_info_next = &pipeline_cache_control_features;
	}

	VkPhysicalDeviceFaultFeaturesEXT device_fault_features = {};
	if (device_fault_support) {
		device_fault_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FAULT_FEATURES_EXT;
		device_fault_features.pNext = create_info_next;
		create_info_next = &device_fault_features;
	}

#if defined(VK_TRACK_DEVICE_MEMORY)
	VkDeviceDeviceMemoryReportCreateInfoEXT memory_report_info = {};
	if (device_memory_report_support) {
		memory_report_info.sType = VK_STRUCTURE_TYPE_DEVICE_DEVICE_MEMORY_REPORT_CREATE_INFO_EXT;
		memory_report_info.pfnUserCallback = RenderingContextDriverVulkan::memory_report_callback;
		memory_report_info.pNext = create_info_next;
		memory_report_info.flags = 0;
		memory_report_info.pUserData = this;

		create_info_next = &memory_report_info;
	}
#endif

	VkPhysicalDeviceAccelerationStructureFeaturesKHR acceleration_structure_features = {};
	if (acceleration_structure_capabilities_acceleration_structure_support) {
		acceleration_structure_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
		acceleration_structure_features.pNext = create_info_next;
		acceleration_structure_features.accelerationStructure =
			acceleration_structure_capabilities_acceleration_structure_support;
		create_info_next = &acceleration_structure_features;
	}

	VkPhysicalDeviceRayTracingPipelineFeaturesKHR raytracing_pipeline_features = {};
	if (raytracing_capabilities_raytracing_pipeline_support) {
		raytracing_pipeline_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR;
		raytracing_pipeline_features.pNext = create_info_next;
		raytracing_pipeline_features.rayTracingPipeline =
			raytracing_capabilities_raytracing_pipeline_support;
		create_info_next = &raytracing_pipeline_features;
	}

	VkPhysicalDeviceRayTracingValidationFeaturesNV raytracing_validation_features = {};
	if (raytracing_capabilities_validation) {
		raytracing_validation_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_VALIDATION_FEATURES_NV;
		raytracing_validation_features.pNext = create_info_next;
		raytracing_validation_features.rayTracingValidation = raytracing_capabilities_validation;
		create_info_next = &raytracing_validation_features;
	}

	VkPhysicalDeviceVulkan11Features vulkan_1_1_features = {};
	VkPhysicalDevice16BitStorageFeaturesKHR storage_features = {};
	VkPhysicalDeviceMultiviewFeatures multiview_features = {};
	const bool enable_1_2_features = physical_device_properties.apiVersion >= VK_API_VERSION_1_2;
	if (enable_1_2_features) {
		// In Vulkan 1.2 and newer we use a newer struct to enable various features.
		vulkan_1_1_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
		vulkan_1_1_features.pNext = create_info_next;
		vulkan_1_1_features.storageBuffer16BitAccess =
			storage_buffer_capabilities_storage_buffer_16_bit_access_is_supported;
		vulkan_1_1_features.uniformAndStorageBuffer16BitAccess =
			storage_buffer_capabilities_uniform_and_storage_buffer_16_bit_access_is_supported;
		vulkan_1_1_features.storagePushConstant16 =
			storage_buffer_capabilities_storage_push_constant_16_is_supported;
		vulkan_1_1_features.storageInputOutput16 =
			storage_buffer_capabilities_storage_input_output_16;
		vulkan_1_1_features.multiview = multiview_capabilities.first.first;
		vulkan_1_1_features.multiviewGeometryShader =
			multiview_capabilities.first.second.first;
		vulkan_1_1_features.multiviewTessellationShader =
			multiview_capabilities.first.second.second;
		vulkan_1_1_features.variablePointersStorageBuffer = 0;
		vulkan_1_1_features.variablePointers = 0;
		vulkan_1_1_features.protectedMemory = 0;
		vulkan_1_1_features.samplerYcbcrConversion = 0;
		vulkan_1_1_features.shaderDrawParameters = 0;
		create_info_next = &vulkan_1_1_features;
	}
	else {
		// On Vulkan 1.0 and 1.1 we use our older structs to initialize these features.
		storage_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_16BIT_STORAGE_FEATURES_KHR;
		storage_features.pNext = create_info_next;
		storage_features.storageBuffer16BitAccess =
			storage_buffer_capabilities_storage_buffer_16_bit_access_is_supported;
		storage_features.uniformAndStorageBuffer16BitAccess =
			storage_buffer_capabilities_uniform_and_storage_buffer_16_bit_access_is_supported;
		storage_features.storagePushConstant16 =
			storage_buffer_capabilities_storage_push_constant_16_is_supported;
		storage_features.storageInputOutput16 = storage_buffer_capabilities_storage_input_output_16;
		create_info_next = &storage_features;

		const bool enable_1_1_features =
			physical_device_properties.apiVersion >= VK_API_VERSION_1_1;
		if (enable_1_1_features) {
			multiview_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES;
			multiview_features.pNext = create_info_next;
			multiview_features.multiview = multiview_capabilities.first.first;
			multiview_features.multiviewGeometryShader =
				multiview_capabilities.first.second.first;
			multiview_features.multiviewTessellationShader =
				multiview_capabilities.first.second.second;
			create_info_next = &multiview_features;
		}
	}

	VkDeviceCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	create_info.pNext = create_info_next;
	create_info.queueCreateInfoCount = p_queue_create_info.size();
	create_info.pQueueCreateInfos = p_queue_create_info.ptr();
	create_info.enabledExtensionCount = enabled_extension_names.size();
	create_info.ppEnabledExtensionNames = enabled_extension_names.ptr();
	create_info.pEnabledFeatures = &requested_device_features;

	if (VulkanHooks::is_bound()) {
		bool device_created = VulkanHooks::create_vulkan_device(&create_info, &vk_device);
		ERR_FAIL_COND_V_MSG(!device_created, ERR_CANT_CREATE,
			"Couldn't create a Vulkan device through VulkanHooks.");
	}
	else {
		VkResult err = vkCreateDevice(physical_device, &create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DEVICE), &vk_device);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
			vformat("Couldn't create Vulkan device (VkResult error %d).", err));
	}

	for (uint32_t i = 0; i < queue_families.size(); i++) {
		for (uint32_t j = 0; j < queue_families[i].size(); j++) {
			vkGetDeviceQueue(vk_device, i, j, &queue_families[i][j].first.first);
		}
	}

	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (functions.GetDeviceProcAddr != nullptr) {
		device_functions_CreateSwapchainKHR = PFN_vkCreateSwapchainKHR(
			functions.GetDeviceProcAddr(vk_device, "vkCreateSwapchainKHR"));
		device_functions_DestroySwapchainKHR = PFN_vkDestroySwapchainKHR(
			functions.GetDeviceProcAddr(vk_device, "vkDestroySwapchainKHR"));
		device_functions_GetSwapchainImagesKHR = PFN_vkGetSwapchainImagesKHR(
			functions.GetDeviceProcAddr(vk_device, "vkGetSwapchainImagesKHR"));
		device_functions_AcquireNextImageKHR = PFN_vkAcquireNextImageKHR(
			functions.GetDeviceProcAddr(vk_device, "vkAcquireNextImageKHR"));
		device_functions_QueuePresentKHR =
			PFN_vkQueuePresentKHR(functions.GetDeviceProcAddr(vk_device, "vkQueuePresentKHR"));

		if (enabled_device_extension_names.has(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME)) {
			device_functions_CreateRenderPass2KHR = PFN_vkCreateRenderPass2KHR(
				functions.GetDeviceProcAddr(vk_device, "vkCreateRenderPass2KHR"));
			device_functions_EndRenderPass2KHR = PFN_vkCmdEndRenderPass2KHR(
				functions.GetDeviceProcAddr(vk_device, "vkCmdEndRenderPass2KHR"));
		}

		// Debug marker extensions.
		if (enabled_device_extension_names.has(VK_EXT_DEBUG_MARKER_EXTENSION_NAME)) {
			device_functions_CmdDebugMarkerBeginEXT =
				(PFN_vkCmdDebugMarkerBeginEXT)functions.GetDeviceProcAddr(
					vk_device, "vkCmdDebugMarkerBeginEXT");
			device_functions_CmdDebugMarkerEndEXT =
				(PFN_vkCmdDebugMarkerEndEXT)functions.GetDeviceProcAddr(
					vk_device, "vkCmdDebugMarkerEndEXT");
			device_functions_CmdDebugMarkerInsertEXT =
				(PFN_vkCmdDebugMarkerInsertEXT)functions.GetDeviceProcAddr(
					vk_device, "vkCmdDebugMarkerInsertEXT");
			device_functions_DebugMarkerSetObjectNameEXT =
				(PFN_vkDebugMarkerSetObjectNameEXT)functions.GetDeviceProcAddr(
					vk_device, "vkDebugMarkerSetObjectNameEXT");
		}

		// Debug device fault extension.
		if (device_fault_support) {
			device_functions_GetDeviceFaultInfoEXT =
				(PFN_vkGetDeviceFaultInfoEXT)functions.GetDeviceProcAddr(
					vk_device, "vkGetDeviceFaultInfoEXT");
		}

		// Device raytracing extensions.
		if (enabled_device_extension_names.has(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME)) {
			device_functions_CreateAccelerationStructureKHR = PFN_vkCreateAccelerationStructureKHR(
				functions.GetDeviceProcAddr(vk_device, "vkCreateAccelerationStructureKHR"));
			device_functions_DestroyAccelerationStructureKHR =
				PFN_vkDestroyAccelerationStructureKHR(
					functions.GetDeviceProcAddr(vk_device, "vkDestroyAccelerationStructureKHR"));
			device_functions_GetAccelerationStructureBuildSizesKHR =
				PFN_vkGetAccelerationStructureBuildSizesKHR(functions.GetDeviceProcAddr(
					vk_device, "vkGetAccelerationStructureBuildSizesKHR"));
			device_functions_CmdBuildAccelerationStructuresKHR =
				PFN_vkCmdBuildAccelerationStructuresKHR(
					functions.GetDeviceProcAddr(vk_device, "vkCmdBuildAccelerationStructuresKHR"));
		}

		if (enabled_device_extension_names.has(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME)) {
			device_functions_CreateRaytracingPipelinesKHR = PFN_vkCreateRayTracingPipelinesKHR(
				functions.GetDeviceProcAddr(vk_device, "vkCreateRayTracingPipelinesKHR"));
			device_functions_GetRayTracingShaderGroupHandlesKHR =
				PFN_vkGetRayTracingShaderGroupHandlesKHR(
					functions.GetDeviceProcAddr(vk_device, "vkGetRayTracingShaderGroupHandlesKHR"));
			device_functions_CmdTraceRaysKHR =
				PFN_vkCmdTraceRaysKHR(functions.GetDeviceProcAddr(vk_device, "vkCmdTraceRaysKHR"));
		}
	}

	return OK;
}

Error RenderingDeviceDriverVulkan::_initialize_allocator()
{
	VmaAllocatorCreateInfo allocator_info = {};
	allocator_info.physicalDevice = physical_device;
	allocator_info.device = vk_device;
	allocator_info.instance = context_driver->instance_get();
	const bool use_1_3_features = physical_device_properties.apiVersion >= VK_API_VERSION_1_3;
	if (use_1_3_features) {
		allocator_info.flags = Utils::set_flag(allocator_info.flags, VMA_ALLOCATOR_CREATE_KHR_MAINTENANCE5_BIT);
	}
	if (buffer_device_address_support) {
		allocator_info.flags = Utils::set_flag(allocator_info.flags, VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT);
	}
	VkResult err = vmaCreateAllocator(&allocator_info, &allocator);
	ERR_FAIL_COND_V_MSG(err, ERR_CANT_CREATE,
		vformat("Couldn't create Vulkan memory allocator (VkResult error %d).", err));

	return OK;
}

Error RenderingDeviceDriverVulkan::_initialize_pipeline_cache()
{
	pipelines_cache_buffer.resize(sizeof(PipelineCacheHeader));
	PipelineCacheHeader* header = (PipelineCacheHeader*)(pipelines_cache_buffer.ptrw());
	*header = {};
	header->magic = 868 + VK_PIPELINE_CACHE_HEADER_VERSION_ONE;
	header->device_id = physical_device_properties.deviceID;
	header->vendor_id = physical_device_properties.vendorID;
	header->driver_version = physical_device_properties.driverVersion;
	memcpy(header->uuid, physical_device_properties.pipelineCacheUUID, VK_UUID_SIZE);
	header->driver_abi = sizeof(void*);

	pipeline_cache_id =
		String::hex_encode_buffer(physical_device_properties.pipelineCacheUUID, VK_UUID_SIZE);
	pipeline_cache_id += "-driver-" + itos(physical_device_properties.driverVersion);

	return OK;
}

static void _convert_subpass_attachments(const VkAttachmentReference2* p_attachment_references_2,
	uint32_t p_attachment_references_count,
	TightLocalVector<VkAttachmentReference>& r_attachment_references)
{
	r_attachment_references.resize(p_attachment_references_count);
	for (uint32_t i = 0; i < p_attachment_references_count; i++) {
		// Ignore sType, pNext and aspectMask (which is currently unused).
		r_attachment_references[i].attachment = p_attachment_references_2[i].attachment;
		r_attachment_references[i].layout = p_attachment_references_2[i].layout;
	}
}

VkResult RenderingDeviceDriverVulkan::_create_render_pass(VkDevice p_device,
	const VkRenderPassCreateInfo2* p_create_info, const VkAllocationCallbacks* p_allocator,
	VkRenderPass* p_render_pass)
{
	if (device_functions_CreateRenderPass2KHR != nullptr) {
		return device_functions_CreateRenderPass2KHR(
			p_device, p_create_info, p_allocator, p_render_pass);
	}
	else {
		// Compatibility fallback with regular create render pass but by converting the inputs from
		// the newer version to the older one.
		TightLocalVector<VkAttachmentDescription> attachments;
		attachments.resize(p_create_info->attachmentCount);
		for (uint32_t i = 0; i < p_create_info->attachmentCount; i++) {
			// Ignores sType and pNext from the attachment.
			const VkAttachmentDescription2& src = p_create_info->pAttachments[i];
			VkAttachmentDescription& dst = attachments[i];
			dst.flags = src.flags;
			dst.format = src.format;
			dst.samples = src.samples;
			dst.loadOp = src.loadOp;
			dst.storeOp = src.storeOp;
			dst.stencilLoadOp = src.stencilLoadOp;
			dst.stencilStoreOp = src.stencilStoreOp;
			dst.initialLayout = src.initialLayout;
			dst.finalLayout = src.finalLayout;
		}

		const uint32_t attachment_vectors_per_subpass = 4;
		TightLocalVector<TightLocalVector<VkAttachmentReference>> subpasses_attachments;
		TightLocalVector<VkSubpassDescription> subpasses;
		subpasses_attachments.resize(p_create_info->subpassCount * attachment_vectors_per_subpass);
		subpasses.resize(p_create_info->subpassCount);

		for (uint32_t i = 0; i < p_create_info->subpassCount; i++) {
			const uint32_t vector_base_index = i * attachment_vectors_per_subpass;
			const uint32_t input_attachments_index = vector_base_index + 0;
			const uint32_t color_attachments_index = vector_base_index + 1;
			const uint32_t resolve_attachments_index = vector_base_index + 2;
			const uint32_t depth_attachment_index = vector_base_index + 3;
			_convert_subpass_attachments(p_create_info->pSubpasses[i].pInputAttachments,
				p_create_info->pSubpasses[i].inputAttachmentCount,
				subpasses_attachments[input_attachments_index]);
			_convert_subpass_attachments(p_create_info->pSubpasses[i].pColorAttachments,
				p_create_info->pSubpasses[i].colorAttachmentCount,
				subpasses_attachments[color_attachments_index]);
			_convert_subpass_attachments(p_create_info->pSubpasses[i].pResolveAttachments,
				(p_create_info->pSubpasses[i].pResolveAttachments != nullptr)
					? p_create_info->pSubpasses[i].colorAttachmentCount
					: 0,
				subpasses_attachments[resolve_attachments_index]);
			_convert_subpass_attachments(p_create_info->pSubpasses[i].pDepthStencilAttachment,
				(p_create_info->pSubpasses[i].pDepthStencilAttachment != nullptr) ? 1 : 0,
				subpasses_attachments[depth_attachment_index]);

			// Ignores sType and pNext from the subpass.
			const VkSubpassDescription2& src_subpass = p_create_info->pSubpasses[i];
			VkSubpassDescription& dst_subpass = subpasses[i];
			dst_subpass.flags = src_subpass.flags;
			dst_subpass.pipelineBindPoint = src_subpass.pipelineBindPoint;
			dst_subpass.inputAttachmentCount = src_subpass.inputAttachmentCount;
			dst_subpass.pInputAttachments = subpasses_attachments[input_attachments_index].ptr();
			dst_subpass.colorAttachmentCount = src_subpass.colorAttachmentCount;
			dst_subpass.pColorAttachments = subpasses_attachments[color_attachments_index].ptr();
			dst_subpass.pResolveAttachments =
				subpasses_attachments[resolve_attachments_index].ptr();
			dst_subpass.pDepthStencilAttachment =
				subpasses_attachments[depth_attachment_index].ptr();
			dst_subpass.preserveAttachmentCount = src_subpass.preserveAttachmentCount;
			dst_subpass.pPreserveAttachments = src_subpass.pPreserveAttachments;
		}

		TightLocalVector<VkSubpassDependency> dependencies;
		dependencies.resize(p_create_info->dependencyCount);

		for (uint32_t i = 0; i < p_create_info->dependencyCount; i++) {
			// Ignores sType and pNext from the dependency, and viewMask which is currently unused.
			const VkSubpassDependency2& src_dependency = p_create_info->pDependencies[i];
			VkSubpassDependency& dst_dependency = dependencies[i];
			dst_dependency.srcSubpass = src_dependency.srcSubpass;
			dst_dependency.dstSubpass = src_dependency.dstSubpass;
			dst_dependency.srcStageMask = src_dependency.srcStageMask;
			dst_dependency.dstStageMask = src_dependency.dstStageMask;
			dst_dependency.srcAccessMask = src_dependency.srcAccessMask;
			dst_dependency.dstAccessMask = src_dependency.dstAccessMask;
			dst_dependency.dependencyFlags = src_dependency.dependencyFlags;
		}

		VkRenderPassCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
		create_info.pNext = p_create_info->pNext;
		create_info.flags = p_create_info->flags;
		create_info.attachmentCount = attachments.size();
		create_info.pAttachments = attachments.ptr();
		create_info.subpassCount = subpasses.size();
		create_info.pSubpasses = subpasses.ptr();
		create_info.dependencyCount = dependencies.size();
		create_info.pDependencies = dependencies.ptr();
		return vkCreateRenderPass(vk_device, &create_info, p_allocator, p_render_pass);
	}
}

bool RenderingDeviceDriverVulkan::_release_image_semaphore(
	CommandQueue* p_command_queue, uint32_t p_semaphore_index, bool p_release_on_swap_chain)
{
	SwapChain* swap_chain = std::get<1>(*p_command_queue)[p_semaphore_index];
	if (swap_chain != nullptr) {
		// Clear the swap chain from the command queue's vector.
		std::get<1>(*p_command_queue)[p_semaphore_index] = nullptr;

		if (p_release_on_swap_chain) {
			// Remove the acquired semaphore from the swap chain's vectors.
			for (uint32_t i = 0; i < swap_chain->command_queues_acquired.size(); i++) {
				if (swap_chain->command_queues_acquired[i] == p_command_queue &&
					swap_chain->command_queues_acquired_semaphores[i] == p_semaphore_index) {
					swap_chain->command_queues_acquired.remove_at(i);
					swap_chain->command_queues_acquired_semaphores.remove_at(i);
					break;
				}
			}
		}

		return true;
	}

	return false;
}

bool RenderingDeviceDriverVulkan::_recreate_image_semaphore(
	CommandQueue* p_command_queue, uint32_t p_semaphore_index, bool p_release_on_swap_chain)
{
	_release_image_semaphore(p_command_queue, p_semaphore_index, p_release_on_swap_chain);

	VkSemaphore semaphore;
	VkSemaphoreCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	VkResult err = vkCreateSemaphore(vk_device, &create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE), &semaphore);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, false,
		vformat("Couldn't create Vulkan semaphore (VkResult error %d).", err));

	// Indicate the semaphore is free again and destroy the previous one before storing the new one.
	vkDestroySemaphore(vk_device, std::get<0>(*p_command_queue)[p_semaphore_index],
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE));

	std::get<0>(*p_command_queue)[p_semaphore_index] = semaphore;
	std::get<4>(*p_command_queue).push_back(p_semaphore_index);

	return true;
}

// Debug marker extensions.
VkDebugReportObjectTypeEXT RenderingDeviceDriverVulkan::_convert_to_debug_report_objectType(
	VkObjectType p_object_type)
{
	switch (p_object_type) {
	case VK_OBJECT_TYPE_UNKNOWN:
		return VK_DEBUG_REPORT_OBJECT_TYPE_UNKNOWN_EXT;
	case VK_OBJECT_TYPE_INSTANCE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_INSTANCE_EXT;
	case VK_OBJECT_TYPE_PHYSICAL_DEVICE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_PHYSICAL_DEVICE_EXT;
	case VK_OBJECT_TYPE_DEVICE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DEVICE_EXT;
	case VK_OBJECT_TYPE_QUEUE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_QUEUE_EXT;
	case VK_OBJECT_TYPE_SEMAPHORE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SEMAPHORE_EXT;
	case VK_OBJECT_TYPE_COMMAND_BUFFER:
		return VK_DEBUG_REPORT_OBJECT_TYPE_COMMAND_BUFFER_EXT;
	case VK_OBJECT_TYPE_FENCE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_FENCE_EXT;
	case VK_OBJECT_TYPE_DEVICE_MEMORY:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DEVICE_MEMORY_EXT;
	case VK_OBJECT_TYPE_BUFFER:
		return VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_EXT;
	case VK_OBJECT_TYPE_IMAGE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_IMAGE_EXT;
	case VK_OBJECT_TYPE_EVENT:
		return VK_DEBUG_REPORT_OBJECT_TYPE_EVENT_EXT;
	case VK_OBJECT_TYPE_QUERY_POOL:
		return VK_DEBUG_REPORT_OBJECT_TYPE_QUERY_POOL_EXT;
	case VK_OBJECT_TYPE_BUFFER_VIEW:
		return VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_VIEW_EXT;
	case VK_OBJECT_TYPE_IMAGE_VIEW:
		return VK_DEBUG_REPORT_OBJECT_TYPE_IMAGE_VIEW_EXT;
	case VK_OBJECT_TYPE_SHADER_MODULE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SHADER_MODULE_EXT;
	case VK_OBJECT_TYPE_PIPELINE_CACHE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_PIPELINE_CACHE_EXT;
	case VK_OBJECT_TYPE_PIPELINE_LAYOUT:
		return VK_DEBUG_REPORT_OBJECT_TYPE_PIPELINE_LAYOUT_EXT;
	case VK_OBJECT_TYPE_RENDER_PASS:
		return VK_DEBUG_REPORT_OBJECT_TYPE_RENDER_PASS_EXT;
	case VK_OBJECT_TYPE_PIPELINE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_PIPELINE_EXT;
	case VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT_EXT;
	case VK_OBJECT_TYPE_SAMPLER:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SAMPLER_EXT;
	case VK_OBJECT_TYPE_DESCRIPTOR_POOL:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_POOL_EXT;
	case VK_OBJECT_TYPE_DESCRIPTOR_SET:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_SET_EXT;
	case VK_OBJECT_TYPE_FRAMEBUFFER:
		return VK_DEBUG_REPORT_OBJECT_TYPE_FRAMEBUFFER_EXT;
	case VK_OBJECT_TYPE_COMMAND_POOL:
		return VK_DEBUG_REPORT_OBJECT_TYPE_COMMAND_POOL_EXT;
	case VK_OBJECT_TYPE_SAMPLER_YCBCR_CONVERSION:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SAMPLER_YCBCR_CONVERSION_EXT;
	case VK_OBJECT_TYPE_DESCRIPTOR_UPDATE_TEMPLATE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_UPDATE_TEMPLATE_EXT;
	case VK_OBJECT_TYPE_SURFACE_KHR:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SURFACE_KHR_EXT;
	case VK_OBJECT_TYPE_SWAPCHAIN_KHR:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SWAPCHAIN_KHR_EXT;
	case VK_OBJECT_TYPE_DISPLAY_KHR:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DISPLAY_KHR_EXT;
	case VK_OBJECT_TYPE_DISPLAY_MODE_KHR:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DISPLAY_MODE_KHR_EXT;
	case VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT_EXT;
	case VK_OBJECT_TYPE_CU_MODULE_NVX:
		return VK_DEBUG_REPORT_OBJECT_TYPE_CU_MODULE_NVX_EXT;
	case VK_OBJECT_TYPE_CU_FUNCTION_NVX:
		return VK_DEBUG_REPORT_OBJECT_TYPE_CU_FUNCTION_NVX_EXT;
	case VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_KHR:
		return VK_DEBUG_REPORT_OBJECT_TYPE_ACCELERATION_STRUCTURE_KHR_EXT;
	case VK_OBJECT_TYPE_VALIDATION_CACHE_EXT:
		return VK_DEBUG_REPORT_OBJECT_TYPE_VALIDATION_CACHE_EXT_EXT;
	case VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_NV:
		return VK_DEBUG_REPORT_OBJECT_TYPE_ACCELERATION_STRUCTURE_NV_EXT;
	default:
		break;
	}

	return VK_DEBUG_REPORT_OBJECT_TYPE_UNKNOWN_EXT;
}

void RenderingDeviceDriverVulkan::_set_object_name(
	VkObjectType p_object_type, uint64_t p_object_handle, String p_object_name)
{
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (functions.SetDebugUtilsObjectNameEXT != nullptr) {
		CharString obj_data = p_object_name.utf8();
		VkDebugUtilsObjectNameInfoEXT name_info;
		name_info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
		name_info.pNext = nullptr;
		name_info.objectType = p_object_type;
		name_info.objectHandle = p_object_handle;
		name_info.pObjectName = obj_data.get_data();
		functions.SetDebugUtilsObjectNameEXT(vk_device, &name_info);
	}
	else if (functions.DebugMarkerSetObjectNameEXT != nullptr) {
		// Debug marker extensions.
		CharString obj_data = p_object_name.utf8();
		VkDebugMarkerObjectNameInfoEXT name_info;
		name_info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
		name_info.pNext = nullptr;
		name_info.objectType = _convert_to_debug_report_objectType(p_object_type);
		name_info.object = p_object_handle;
		name_info.pObjectName = obj_data.get_data();
		functions.DebugMarkerSetObjectNameEXT(vk_device, &name_info);
	}
}

Error RenderingDeviceDriverVulkan::initialize(uint32_t p_device_index, uint32_t p_frame_count)
{
	context_device = context_driver->device_get(p_device_index);
	physical_device = context_driver->physical_device_get(p_device_index);
	frame_count = p_frame_count;

	// Copy the queue family properties the context already retrieved.
	uint32_t queue_family_count = context_driver->queue_family_get_count(p_device_index);
	queue_family_properties.resize(queue_family_count);
	for (uint32_t i = 0; i < queue_family_count; i++) {
		queue_family_properties[i] = context_driver->queue_family_get(p_device_index, i);
	}

	Error err = _initialize_device_extensions();
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan device extensions. This may be caused by an incompatible or "
		"outdated graphics driver.");

	_get_device_properties();

	err = _check_device_features();
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan device features. This may be caused by an incompatible or "
		"outdated graphics driver.");

	err = _check_device_capabilities();
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan device capabilities. This may be caused by an incompatible or "
		"outdated graphics driver.");

	LocalVector<VkDeviceQueueCreateInfo> queue_create_info;
	err = _add_queue_create_info(queue_create_info);
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan device queue. This may be caused by an incompatible or "
		"outdated graphics driver.");

	err = _initialize_device(queue_create_info);
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan device. This may be caused by an incompatible or outdated "
		"graphics driver.");

	err = _initialize_allocator();
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan memory allocator. This may be caused by an incompatible or "
		"outdated graphics driver.");

	err = _initialize_pipeline_cache();
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan pipeline cache. This may be caused by an incompatible or "
		"outdated graphics driver.");

#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	breadcrumb_buffer = buffer_create(2u * sizeof(uint32_t) * BREADCRUMB_BUFFER_ENTRIES,
		BufferUsageBits::BUFFER_USAGE_TRANSFER_TO_BIT,
		MemoryAllocationType::MEMORY_ALLOCATION_TYPE_CPU, UINT64_MAX);
#endif

#if defined(SWAPPY_FRAME_PACING_ENABLED)
	swappy_frame_pacer_enable =
		GLOBAL_GET("display/window/frame_pacing/android/enable_frame_pacing");
	swappy_mode = GLOBAL_GET("display/window/frame_pacing/android/swappy_mode");

	if (VulkanHooks::is_bound()) {
		// Hooks control device creation & possibly presentation
		// (e.g. OpenXR) thus it's too risky to use Swappy.
		swappy_frame_pacer_enable = false;
		OS::print(
			"VulkanHooks detected (e.g. OpenXR): Force-disabling Swappy Frame Pacing.\n");
	}
#endif

	shader_container_format.set_debug_info_enabled(
		Engine::is_generate_spirv_debug_info_enabled());

#if RECORD_PIPELINE_STATISTICS
	pipeline_statistics_file_access =
		FileAccess::open(RECORD_PIPELINE_STATISTICS_PATH, FileAccess::WRITE);
	ERR_FAIL_NULL_V_MSG(pipeline_statistics_file_access, ERR_CANT_CREATE,
		"Couldn't write Vulkan pipeline statistics file.");

	pipeline_statistics_file_access->store_csv_line(
		{"name", "hash", "stage", "spec", "glslang", "re-spirv", "time"});
	pipeline_statistics_file_access->flush();
#endif

	return OK;
}

static const uint32_t SMALL_ALLOCATION_MAX_SIZE = 4096;

VmaPool RenderingDeviceDriverVulkan::_find_or_create_small_allocs_pool(uint32_t p_mem_type_index)
{
	if (small_allocs_pools.has(p_mem_type_index)) {
		return small_allocs_pools[p_mem_type_index];
	}

	print_verbose(
		"Creating VMA small objects pool for memory type index " + itos(p_mem_type_index));

	VmaPoolCreateInfo pci = {};
	pci.memoryTypeIndex = p_mem_type_index;
	pci.flags = 0;
	pci.blockSize = 0;
	pci.minBlockCount = 0;
	pci.maxBlockCount = SIZE_MAX;
	pci.priority = 0.5f;
	pci.minAllocationAlignment = 0;
	pci.pMemoryAllocateNext = nullptr;
	VmaPool pool = VK_NULL_HANDLE;
	VkResult res = vmaCreatePool(allocator, &pci, &pool);
	small_allocs_pools[p_mem_type_index] =
		pool; // Don't try to create it again if failed the first time.
	ERR_FAIL_COND_V_MSG(res, pool,
		vformat("Couldn't create Vulkan memory allocator pool (VkResult error %d)", res));

	return pool;
}

// RDD::BufferUsageBits == VkBufferUsageFlagBits.
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_TRANSFER_FROM_BIT, VK_BUFFER_USAGE_TRANSFER_SRC_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_TRANSFER_TO_BIT, VK_BUFFER_USAGE_TRANSFER_DST_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_TEXEL_BIT, VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_UNIFORM_BIT, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_STORAGE_BIT, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_INDEX_BIT, VK_BUFFER_USAGE_INDEX_BUFFER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_VERTEX_BIT, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_INDIRECT_BIT, VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BUFFER_USAGE_SHADER_BINDING_TABLE_BIT, VK_BUFFER_USAGE_SHADER_BINDING_TABLE_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BUFFER_USAGE_DEVICE_ADDRESS_BIT, VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT,
	VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT,
	VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR));

RDD::BufferID RenderingDeviceDriverVulkan::buffer_create(uint64_t p_size,
	uint32_t p_usage, MemoryAllocationType p_allocation_type,
	uint64_t p_frames_drawn)
{
	uint32_t alignment = 16u; // 16 bytes is reasonable.
	if (Utils::has_flag(p_usage, BUFFER_USAGE_UNIFORM_BIT)) {
		// Some GPUs (e.g. NVIDIA) have absurdly high alignments, like 256 bytes.
		alignment =
			MAX(alignment, physical_device_properties.limits.minUniformBufferOffsetAlignment);
	}
	if (Utils::has_flag(p_usage, BUFFER_USAGE_STORAGE_BIT)) {
		// This shouldn't be a problem since it's often <= 16 bytes. But do it just in case.
		alignment =
			MAX(alignment, physical_device_properties.limits.minStorageBufferOffsetAlignment);
	}
	// Align the size. This is specially important for BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT buffers.
	// For the rest, it should work thanks to VMA taking care of the details. But still align just
	// in case.
	p_size = STEPIFY(p_size, alignment);

	const size_t original_size = p_size;
	if (Utils::has_flag(p_usage, BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT)) {
		p_size = p_size * frame_count;
	}
	VkBufferCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	create_info.size = p_size;
	uint32_t usage = p_usage;
	usage &= ~(BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT);
	create_info.usage = VkBufferUsageFlags(usage);
	create_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	VmaMemoryUsage vma_usage = VMA_MEMORY_USAGE_UNKNOWN;
	uint32_t vma_flags_to_remove = 0;

	VmaAllocationCreateInfo alloc_create_info = {};
	switch (p_allocation_type) {
	case MEMORY_ALLOCATION_TYPE_CPU: {
		bool is_src = Utils::has_flag(p_usage, BUFFER_USAGE_TRANSFER_FROM_BIT);
		bool is_dst = Utils::has_flag(p_usage, BUFFER_USAGE_TRANSFER_TO_BIT);
		if (is_src && !is_dst) {
			// Looks like a staging buffer: CPU maps, writes sequentially, then GPU copies to VRAM.
			alloc_create_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
			alloc_create_info.preferredFlags = Utils::set_flag(alloc_create_info.preferredFlags, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
			vma_flags_to_remove = Utils::set_flag(vma_flags_to_remove, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
		}
		if (is_dst && !is_src) {
			// Looks like a readback buffer: GPU copies from VRAM, then CPU maps and reads.
			alloc_create_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT;
			alloc_create_info.preferredFlags = Utils::set_flag(alloc_create_info.preferredFlags, VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
			vma_flags_to_remove = Utils::set_flag(vma_flags_to_remove, VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
		}
		vma_usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
		alloc_create_info.requiredFlags =
			(VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
	} break;
	case MEMORY_ALLOCATION_TYPE_GPU: {
		vma_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
		if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
			// We must set it right now or else vmaFindMemoryTypeIndexForBufferInfo will use wrong
			// parameters.
			alloc_create_info.usage = vma_usage;
		}
		if (Utils::has_flag(p_usage, BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT)) {
			alloc_create_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
		}
		alloc_create_info.preferredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
		if (p_size <= SMALL_ALLOCATION_MAX_SIZE) {
			uint32_t mem_type_index = 0;
			vmaFindMemoryTypeIndexForBufferInfo(
				allocator, &create_info, &alloc_create_info, &mem_type_index);
			alloc_create_info.pool = _find_or_create_small_allocs_pool(mem_type_index);
		}
	} break;
	}

	VkBuffer vk_buffer = VK_NULL_HANDLE;
	VmaAllocation allocation = nullptr;
	VmaAllocationInfo alloc_info = {};

	if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
		alloc_create_info.preferredFlags &= ~vma_flags_to_remove;
		alloc_create_info.usage = vma_usage;
		VkResult err = vmaCreateBuffer(
			allocator, &create_info, &alloc_create_info, &vk_buffer, &allocation, &alloc_info);
		ERR_FAIL_COND_V_MSG(err, BufferID(),
			vformat("Can't create buffer of size: %d (VkResult error %d).", p_size, err));
	}
	else {
		VkResult err = vkCreateBuffer(vk_device, &create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_BUFFER), &vk_buffer);
		ERR_FAIL_COND_V_MSG(err, BufferID(),
			vformat("Can't create buffer of size: %d (VkResult error %d).", p_size, err));
		err = vmaAllocateMemoryForBuffer(
			allocator, vk_buffer, &alloc_create_info, &allocation, &alloc_info);
		ERR_FAIL_COND_V_MSG(err, BufferID(),
			vformat(
				"Can't allocate memory for buffer of size: %d (VkResult error %d).", p_size, err));
		err = vmaBindBufferMemory2(allocator, allocation, 0, vk_buffer, nullptr);
		ERR_FAIL_COND_V_MSG(err, BufferID(),
			vformat("Can't bind memory to buffer of size: %d (VkResult error %d).", p_size, err));
	}

	// Bookkeep.
	BufferInfo* buf_info;
	if (Utils::has_flag(p_usage, BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT)) {
		void* persistent_ptr = nullptr;
		VkResult err = vmaMapMemory(allocator, allocation, &persistent_ptr);
		ERR_FAIL_COND_V_MSG(err, BufferID(),
			vformat("Couldn't map Vulkan buffer memory (VkResult error %d).", err));

		BufferInfo* dyn_buffer =
			VersatileResource::allocate<BufferInfo>(resources_allocator);
		*dyn_buffer = make_buffer_info();
		buf_info = dyn_buffer;
#ifdef DEBUG_ENABLED
		std::get<7>(*dyn_buffer) = p_frames_drawn - 1ul;
#endif
		std::get<5>(*dyn_buffer) = 0u;
		std::get<6>(*dyn_buffer) = (uint8_t*)persistent_ptr;
	}
	else {
		buf_info = VersatileResource::allocate<BufferInfo>(resources_allocator);
		*buf_info = make_buffer_info();
	}
	std::get<0>(*buf_info) = vk_buffer;
	std::get<1>(*buf_info) = allocation;
	std::get<2>(*buf_info) = alloc_info.size;
	std::get<3>(*buf_info) = original_size;

	return BufferID(buf_info);
}

bool RenderingDeviceDriverVulkan::buffer_set_texel_format(BufferID p_buffer, RDC::DataFormat p_format)
{
	BufferInfo* buf_info = (BufferInfo*)p_buffer.id;

	DEV_ASSERT(!std::get<4>(*buf_info));

	VkBufferViewCreateInfo view_create_info = {};
	view_create_info.sType = VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO;
	view_create_info.buffer = std::get<0>(*buf_info);
	view_create_info.format = RD_TO_VK_FORMAT[p_format];
	view_create_info.range = std::get<2>(*buf_info);

	VkResult res = vkCreateBufferView(vk_device, &view_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_BUFFER_VIEW), &std::get<4>(*buf_info));
	ERR_FAIL_COND_V_MSG(
		res, false, vformat("Couldn't create Vulkan buffer view (VkResult error %d).", res));

	return true;
}

void RenderingDeviceDriverVulkan::buffer_free(BufferID p_buffer)
{
	BufferInfo* buf_info = (BufferInfo*)p_buffer.id;
	if (std::get<4>(*buf_info)) {
		vkDestroyBufferView(vk_device, std::get<4>(*buf_info),
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_BUFFER_VIEW));
	}

	if (buffer_is_dynamic(*buf_info)) {
		vmaUnmapMemory(allocator, std::get<1>(*buf_info));
	}

	if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
		vmaDestroyBuffer(allocator, std::get<0>(*buf_info), std::get<1>(*buf_info));
	}
	else {
		vkDestroyBuffer(
			vk_device, std::get<0>(*buf_info), VKC::get_allocation_callbacks(VK_OBJECT_TYPE_BUFFER));
		vmaFreeMemory(allocator, std::get<1>(*buf_info));
	}

	if (buffer_is_dynamic(*buf_info)) {
		VersatileResource::free(resources_allocator, (BufferInfo*)buf_info);
	}
	else {
		VersatileResource::free(resources_allocator, buf_info);
	}
}

uint64_t RenderingDeviceDriverVulkan::buffer_get_allocation_size(BufferID p_buffer)
{
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	return std::get<2>(*buf_info);
}

uint8_t* RenderingDeviceDriverVulkan::buffer_map(BufferID p_buffer)
{
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	ERR_FAIL_COND_V_MSG(buffer_is_dynamic(*buf_info), nullptr,
		"Buffer must NOT have BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT. Use "
		"buffer_persistent_map_advance() instead.");
	void* data_ptr = nullptr;
	VkResult err = vmaMapMemory(allocator, std::get<1>(*buf_info), &data_ptr);
	ERR_FAIL_COND_V_MSG(
		err, nullptr, vformat("Couldn't map buffer memory (VkResult error %d).", err));
	return (uint8_t*)data_ptr;
}

void RenderingDeviceDriverVulkan::buffer_unmap(BufferID p_buffer)
{
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	vmaUnmapMemory(allocator, std::get<1>(*buf_info));
}

uint8_t* RenderingDeviceDriverVulkan::buffer_persistent_map_advance(
	BufferID p_buffer, uint64_t p_frames_drawn)
{
	BufferInfo* buf_info = (BufferInfo*)p_buffer.id;
	ERR_FAIL_COND_V_MSG(!buffer_is_dynamic(*buf_info), nullptr,
		"Buffer must have BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT. Use buffer_map() instead.");
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_V_MSG(std::get<7>(*buf_info) == p_frames_drawn, nullptr,
		"Buffers with BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT must only be mapped once per frame. "
		"Otherwise there could be race conditions with the GPU. Amalgamate all data uploading into "
		"one map(), use an extra buffer, or remove the bit.");
	std::get<7>(*buf_info) = p_frames_drawn;
#endif
	std::get<5>(*buf_info) = (std::get<5>(*buf_info) + 1u) % frame_count;
	return std::get<6>(*buf_info) + std::get<5>(*buf_info) * std::get<3>(*buf_info);
}

uint64_t RenderingDeviceDriverVulkan::buffer_get_dynamic_offsets(Span<BufferID> p_buffers)
{
	uint64_t mask = 0u;
	uint64_t shift = 0u;

	for (const BufferID& buf : p_buffers) {
		const BufferInfo* buf_info = (const BufferInfo*)buf.id;
		if (!buffer_is_dynamic(*buf_info)) {
			continue;
		}
		mask = Utils::set_flag(mask, (std::get<5>(*buf_info) << shift));
		// We can encode the frame index in 2 bits since frame_count won't be > 4.
		shift += 2UL;
	}

	return mask;
}

void RenderingDeviceDriverVulkan::buffer_flush(BufferID p_buffer)
{
	BufferInfo* buf_info = (BufferInfo*)p_buffer.id;

	VkMemoryPropertyFlags mem_props_flags;
	vmaGetAllocationMemoryProperties(allocator, std::get<1>(*buf_info), &mem_props_flags);

	const bool needs_flushing = !(mem_props_flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

	if (needs_flushing) {
		if (buffer_is_dynamic(*buf_info)) {
			pending_flushes_allocations.push_back(std::get<1>(*buf_info));
			pending_flushes_offsets.push_back(std::get<5>(*buf_info) * std::get<3>(*buf_info));
			pending_flushes_sizes.push_back(std::get<3>(*buf_info));
		}
		else {
			pending_flushes_allocations.push_back(std::get<1>(*buf_info));
			pending_flushes_offsets.push_back(0u);
			pending_flushes_sizes.push_back(VK_WHOLE_SIZE);
		}
	}
}

uint64_t RenderingDeviceDriverVulkan::buffer_get_device_address(BufferID p_buffer)
{
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	VkBufferDeviceAddressInfo address_info = {};
	address_info.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
	address_info.pNext = nullptr;
	address_info.buffer = std::get<0>(*buf_info);
	return vkGetBufferDeviceAddress(vk_device, &address_info);
}

static const VkImageType RD_TEX_TYPE_TO_VK_IMG_TYPE[RDC::TEXTURE_TYPE_MAX] = {
	VK_IMAGE_TYPE_1D,
	VK_IMAGE_TYPE_2D,
	VK_IMAGE_TYPE_3D,
	VK_IMAGE_TYPE_2D,
	VK_IMAGE_TYPE_1D,
	VK_IMAGE_TYPE_2D,
	VK_IMAGE_TYPE_2D,
};

static const VkSampleCountFlagBits RD_TO_VK_SAMPLE_COUNT[RDC::TEXTURE_SAMPLES_MAX] = {
	VK_SAMPLE_COUNT_1_BIT,
	VK_SAMPLE_COUNT_2_BIT,
	VK_SAMPLE_COUNT_4_BIT,
	VK_SAMPLE_COUNT_8_BIT,
	VK_SAMPLE_COUNT_16_BIT,
	VK_SAMPLE_COUNT_32_BIT,
	VK_SAMPLE_COUNT_64_BIT,
};

// RDD::TextureType == VkImageViewType.
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_1D, VK_IMAGE_VIEW_TYPE_1D));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_3D, VK_IMAGE_VIEW_TYPE_3D));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_CUBE, VK_IMAGE_VIEW_TYPE_CUBE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_1D_ARRAY, VK_IMAGE_VIEW_TYPE_1D_ARRAY));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_2D_ARRAY, VK_IMAGE_VIEW_TYPE_2D_ARRAY));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_CUBE_ARRAY, VK_IMAGE_VIEW_TYPE_CUBE_ARRAY));

// RDC::TextureSwizzle == VkComponentSwizzle.
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ZERO));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_ONE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_R, VK_COMPONENT_SWIZZLE_R));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_G, VK_COMPONENT_SWIZZLE_G));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_B, VK_COMPONENT_SWIZZLE_B));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_A, VK_COMPONENT_SWIZZLE_A));

// RDC::TextureAspectBits == VkImageAspectFlagBits.
static_assert(ENUM_MEMBERS_EQUAL(RDD::TEXTURE_ASPECT_COLOR_BIT, VK_IMAGE_ASPECT_COLOR_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::TEXTURE_ASPECT_DEPTH_BIT, VK_IMAGE_ASPECT_DEPTH_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::TEXTURE_ASPECT_STENCIL_BIT, VK_IMAGE_ASPECT_STENCIL_BIT));

VkSampleCountFlagBits RenderingDeviceDriverVulkan::_ensure_supported_sample_count(
	RDC::TextureSamples p_requested_sample_count)
{
	VkSampleCountFlags sample_count_flags =
		(physical_device_properties.limits.framebufferColorSampleCounts &
			physical_device_properties.limits.framebufferDepthSampleCounts);

	if ((sample_count_flags & RD_TO_VK_SAMPLE_COUNT[p_requested_sample_count])) {
		// The requested sample count is supported.
		return RD_TO_VK_SAMPLE_COUNT[p_requested_sample_count];
	}
	else {
		// Find the closest lower supported sample count.
		VkSampleCountFlagBits sample_count = RD_TO_VK_SAMPLE_COUNT[p_requested_sample_count];
		while (sample_count > VK_SAMPLE_COUNT_1_BIT) {
			if (sample_count_flags & sample_count) {
				return sample_count;
			}
			sample_count = (VkSampleCountFlagBits)(sample_count >> 1);
		}
	}
	return VK_SAMPLE_COUNT_1_BIT;
}

RDD::TextureID RenderingDeviceDriverVulkan::texture_create(
	const RDC::TextureFormat& p_format, const TextureView& p_view)
{
	VkImageCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;

	if (p_format.shareable_formats.size()) {
		create_info.flags = Utils::set_flag(create_info.flags, VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT);

		if (enabled_device_extension_names.has(VK_KHR_IMAGE_FORMAT_LIST_EXTENSION_NAME)) {
			VkFormat* vk_allowed_formats =
				ALLOCA_ARRAY(VkFormat, p_format.shareable_formats.size());
			for (int i = 0; i < p_format.shareable_formats.size(); i++) {
				vk_allowed_formats[i] = RD_TO_VK_FORMAT[p_format.shareable_formats[i]];
			}

			VkImageFormatListCreateInfoKHR* format_list_create_info =
				ALLOCA_SINGLE(VkImageFormatListCreateInfoKHR);
			*format_list_create_info = {};
			format_list_create_info->sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO_KHR;
			format_list_create_info->viewFormatCount = p_format.shareable_formats.size();
			format_list_create_info->pViewFormats = vk_allowed_formats;

			create_info.pNext = format_list_create_info;
		}
	}

	if (p_format.texture_type == RDC::TEXTURE_TYPE_CUBE ||
		p_format.texture_type == RDC::TEXTURE_TYPE_CUBE_ARRAY) {
		create_info.flags = Utils::set_flag(create_info.flags, VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT);
	}

	bool use_subsampled_images =
		VulkanHooks::is_bound() && VulkanHooks::use_subsampled_images();
	if (std::get<3>(fdm_capabilities) && use_subsampled_images && p_format.is_subsampled &&
		(p_format.usage_bits &
			(RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
				RDC::TEXTURE_USAGE_INPUT_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT))) {
		create_info.flags = Utils::set_flag(create_info.flags, VK_IMAGE_CREATE_SUBSAMPLED_BIT_EXT);
	}

	if (std::get<7>(fdm_capabilities) &&
		(p_format.usage_bits &
			(RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
				RDC::TEXTURE_USAGE_INPUT_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT |
				RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT))) {
		create_info.flags = Utils::set_flag(create_info.flags, VK_IMAGE_CREATE_FRAGMENT_DENSITY_MAP_OFFSET_BIT_QCOM);
	}

	create_info.imageType = RD_TEX_TYPE_TO_VK_IMG_TYPE[p_format.texture_type];

	create_info.format = RD_TO_VK_FORMAT[p_format.format];

	create_info.extent.width = p_format.width;
	create_info.extent.height = p_format.height;
	create_info.extent.depth = p_format.depth;

	create_info.mipLevels = p_format.mipmaps;
	create_info.arrayLayers = p_format.array_layers;

	create_info.samples = _ensure_supported_sample_count(p_format.samples);
	create_info.tiling = (p_format.usage_bits & RDC::TEXTURE_USAGE_CPU_READ_BIT)
							 ? VK_IMAGE_TILING_LINEAR
							 : VK_IMAGE_TILING_OPTIMAL;

	// Usage.
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_SAMPLING_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_SAMPLED_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_STORAGE_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_STORAGE_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
	}
	if ((p_format.usage_bits & (RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
								   RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT))) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_INPUT_ATTACHMENT_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT) &&
		(p_format.usage_bits & TEXTURE_USAGE_VRS_FRAGMENT_SHADING_RATE_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT) &&
		(p_format.usage_bits & TEXTURE_USAGE_VRS_FRAGMENT_DENSITY_MAP_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_FRAGMENT_DENSITY_MAP_BIT_EXT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_CAN_UPDATE_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_TRANSFER_DST_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_TRANSFER_DST_BIT);
	}

	create_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	create_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

	// Allocate memory.

	uint32_t width = 0, height = 0;
	uint32_t image_size = RDC::get_image_format_required_size(p_format.format, p_format.width,
		p_format.height, p_format.depth, p_format.mipmaps, &width, &height);

	VmaAllocationCreateInfo alloc_create_info = {};
	alloc_create_info.flags = (p_format.usage_bits & RDC::TEXTURE_USAGE_CPU_READ_BIT)
								  ? VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT
								  : 0;

	if (p_format.usage_bits & RDC::TEXTURE_USAGE_TRANSIENT_BIT) {
		uint32_t memory_type_index = 0;
		VmaAllocationCreateInfo lazy_memory_requirements = alloc_create_info;
		lazy_memory_requirements.usage = VMA_MEMORY_USAGE_GPU_LAZILY_ALLOCATED;
		VkResult result = vmaFindMemoryTypeIndex(
			allocator, UINT32_MAX, &lazy_memory_requirements, &memory_type_index);
		if (VK_SUCCESS == result) {
			alloc_create_info = lazy_memory_requirements;
			create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT);
			// VUID-VkImageCreateInfo-usage-00963 :
			// If usage includes VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
			// then bits other than VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
			// VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, and VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT
			// must not be set.
			create_info.usage &=
				(VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
					VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
					VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT);
		}
		else {
			alloc_create_info.preferredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
		}
	}
	else if (p_format.usage_bits & RDC::TEXTURE_USAGE_CPU_READ_BIT) {
		alloc_create_info.preferredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
	}
	else {
		alloc_create_info.preferredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
	}

	if (image_size <= SMALL_ALLOCATION_MAX_SIZE) {
		uint32_t mem_type_index = 0;
		vmaFindMemoryTypeIndexForImageInfo(
			allocator, &create_info, &alloc_create_info, &mem_type_index);
		alloc_create_info.pool = _find_or_create_small_allocs_pool(mem_type_index);
	}

	// Create.

	VkImage vk_image = VK_NULL_HANDLE;
	VmaAllocation allocation = nullptr;
	VmaAllocationInfo alloc_info = {};

	if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
		alloc_create_info.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
		VkResult err = vmaCreateImage(
			allocator, &create_info, &alloc_create_info, &vk_image, &allocation, &alloc_info);
		ERR_FAIL_COND_V_MSG(err, TextureID(),
			vformat("Couldn't create Vulkan image in memory for use with extra GPU memory tracking "
					"(VkResult error %d).",
				err));
	}
	else {
		VkResult err = vkCreateImage(vk_device, &create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE), &vk_image);
		ERR_FAIL_COND_V_MSG(
			err, TextureID(), vformat("Couldn't create Vulkan image (VkResult error %d).", err));
		err = vmaAllocateMemoryForImage(
			allocator, vk_image, &alloc_create_info, &allocation, &alloc_info);
		ERR_FAIL_COND_V_MSG(err, TextureID(),
			vformat("Couldn't allocate memory for Vulkan image (VkResult error %d).", err));
		err = vmaBindImageMemory2(allocator, allocation, 0, vk_image, nullptr);
		ERR_FAIL_COND_V_MSG(err, TextureID(),
			vformat("Couldn't bind memory to Vulkan image (VkResult error %d).", err));
	}

	// Create view.

	VkImageViewCreateInfo image_view_create_info = {};
	image_view_create_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	image_view_create_info.image = vk_image;
	image_view_create_info.viewType = (VkImageViewType)p_format.texture_type;
	image_view_create_info.format = RD_TO_VK_FORMAT[p_view.format];
	image_view_create_info.components.r = (VkComponentSwizzle)p_view.swizzle_r;
	image_view_create_info.components.g = (VkComponentSwizzle)p_view.swizzle_g;
	image_view_create_info.components.b = (VkComponentSwizzle)p_view.swizzle_b;
	image_view_create_info.components.a = (VkComponentSwizzle)p_view.swizzle_a;
	image_view_create_info.subresourceRange.levelCount = create_info.mipLevels;
	image_view_create_info.subresourceRange.layerCount = create_info.arrayLayers;
	if ((p_format.usage_bits & (RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
								   RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT))) {
		image_view_create_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
	}
	else {
		image_view_create_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	}

	VkImageViewASTCDecodeModeEXT decode_mode;
	if (enabled_device_extension_names.has(VK_EXT_ASTC_DECODE_MODE_EXTENSION_NAME)) {
		if (image_view_create_info.format >= VK_FORMAT_ASTC_4x4_UNORM_BLOCK &&
			image_view_create_info.format <= VK_FORMAT_ASTC_12x12_SRGB_BLOCK) {
			decode_mode.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_ASTC_DECODE_MODE_EXT;
			decode_mode.pNext = nullptr;
			decode_mode.decodeMode = VK_FORMAT_R8G8B8A8_UNORM;
			image_view_create_info.pNext = &decode_mode;
		}
	}

	VkImageView vk_image_view = VK_NULL_HANDLE;
	VkResult err = vkCreateImageView(vk_device, &image_view_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW), &vk_image_view);
	if (err) {
		if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
			vmaDestroyImage(allocator, vk_image, allocation);
		}
		else {
			vkDestroyImage(
				vk_device, vk_image, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE));
			vmaFreeMemory(allocator, allocation);
		}

		ERR_FAIL_COND_V_MSG(err, TextureID(),
			vformat("Couldn't create Vulkan image view (VkResult error %d).", err));
	}

	// Bookkeep.

	TextureInfo* tex_info = VersatileResource::allocate<TextureInfo>(resources_allocator);
	tex_info->vk_image = vk_image;
	tex_info->vk_view = vk_image_view;
	tex_info->rd_format = p_format.format;
	tex_info->vk_create_info = create_info;
	tex_info->vk_view_create_info = image_view_create_info;
	tex_info->alloc_handle = allocation;
	tex_info->is_subsampled = Utils::has_flag(create_info.flags, VK_IMAGE_CREATE_SUBSAMPLED_BIT_EXT);
#ifdef DEBUG_ENABLED
	tex_info->transient = Utils::has_flag(p_format.usage_bits, RDC::TEXTURE_USAGE_TRANSIENT_BIT);
#endif
	vmaGetAllocationInfo(allocator, tex_info->alloc_handle, &tex_info->alloc_info);

#if PRINT_NATIVE_COMMANDS
	print_line(
		vformat("vkCreateImageView: 0x%uX for 0x%uX", uint64_t(vk_image_view), uint64_t(vk_image)));
#endif

	return TextureID(tex_info);
}

RDD::TextureID RenderingDeviceDriverVulkan::texture_create_from_extension(uint64_t p_native_texture,
	RDC::TextureType p_type, RDC::DataFormat p_format, uint32_t p_array_layers, bool p_depth_stencil,
	uint32_t p_mipmaps)
{
	VkImage vk_image = (VkImage)p_native_texture;

	// We only need to create a view into the already existing natively-provided texture.

	VkImageViewCreateInfo image_view_create_info = {};
	image_view_create_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	image_view_create_info.image = vk_image;
	image_view_create_info.viewType = (VkImageViewType)p_type;
	image_view_create_info.format = RD_TO_VK_FORMAT[p_format];
	image_view_create_info.components.r = VK_COMPONENT_SWIZZLE_R;
	image_view_create_info.components.g = VK_COMPONENT_SWIZZLE_G;
	image_view_create_info.components.b = VK_COMPONENT_SWIZZLE_B;
	image_view_create_info.components.a = VK_COMPONENT_SWIZZLE_A;
	image_view_create_info.subresourceRange.baseMipLevel = 0;
	image_view_create_info.subresourceRange.levelCount = p_mipmaps;
	image_view_create_info.subresourceRange.layerCount = p_array_layers;
	image_view_create_info.subresourceRange.aspectMask =
		p_depth_stencil ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;

	VkImageView vk_image_view = VK_NULL_HANDLE;
	VkResult err = vkCreateImageView(vk_device, &image_view_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW), &vk_image_view);
	if (err) {
		ERR_FAIL_COND_V_MSG(err, TextureID(),
			vformat("Couldn't create Vulkan image view for extension texture (VkResult error %d).",
				err));
	}

	// Bookkeep.

	TextureInfo* tex_info = VersatileResource::allocate<TextureInfo>(resources_allocator);
	tex_info->vk_view = vk_image_view;
	tex_info->rd_format = p_format;
	tex_info->vk_view_create_info = image_view_create_info;
#ifdef DEBUG_ENABLED
	tex_info->created_from_extension = true;
#endif
	return TextureID(tex_info);
}

RDD::TextureID RenderingDeviceDriverVulkan::texture_create_shared(
	TextureID p_original_texture, const TextureView& p_view)
{
	const TextureInfo* owner_tex_info = (const TextureInfo*)p_original_texture.id;
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_V(
		!owner_tex_info->alloc_handle && !owner_tex_info->created_from_extension, TextureID());
#endif
	VkImageViewCreateInfo image_view_create_info = owner_tex_info->vk_view_create_info;
	image_view_create_info.format = RD_TO_VK_FORMAT[p_view.format];
	image_view_create_info.components.r = (VkComponentSwizzle)p_view.swizzle_r;
	image_view_create_info.components.g = (VkComponentSwizzle)p_view.swizzle_g;
	image_view_create_info.components.b = (VkComponentSwizzle)p_view.swizzle_b;
	image_view_create_info.components.a = (VkComponentSwizzle)p_view.swizzle_a;

	if (enabled_device_extension_names.has(VK_KHR_MAINTENANCE_2_EXTENSION_NAME)) {
		// May need to make VK_KHR_maintenance2 mandatory and thus has Vulkan 1.1 be our minimum
		// supported version if we require setting this information. Vulkan 1.0 may simply not care.
		if (image_view_create_info.format != owner_tex_info->vk_view_create_info.format) {
			VkImageViewUsageCreateInfo* usage_info = ALLOCA_SINGLE(VkImageViewUsageCreateInfo);
			*usage_info = {};
			usage_info->sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO;
			usage_info->usage = owner_tex_info->vk_create_info.usage;

			// Certain features may not be available for the format of the view.
			{
				VkFormatProperties properties = {};
				vkGetPhysicalDeviceFormatProperties(
					physical_device, RD_TO_VK_FORMAT[p_view.format], &properties);
				const VkFormatFeatureFlags& supported_flags =
					owner_tex_info->vk_create_info.tiling == VK_IMAGE_TILING_LINEAR
						? properties.linearTilingFeatures
						: properties.optimalTilingFeatures;
				if ((usage_info->usage & VK_IMAGE_USAGE_STORAGE_BIT) &&
					!(supported_flags & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT)) {
					usage_info->usage = Utils::clear_flag(usage_info->usage, VK_IMAGE_USAGE_STORAGE_BIT);
				}
				if ((usage_info->usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) &&
					!(supported_flags & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT)) {
					usage_info->usage = Utils::clear_flag(usage_info->usage, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
				}
			}

			image_view_create_info.pNext = usage_info;
		}
	}

	VkImageView new_vk_image_view = VK_NULL_HANDLE;
	VkResult err = vkCreateImageView(vk_device, &image_view_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW), &new_vk_image_view);
	ERR_FAIL_COND_V_MSG(err, TextureID(),
		vformat("Couldn't create Vulkan image view for shared texture (VkResult error %d).", err));

	// Bookkeep.

	TextureInfo* tex_info = VersatileResource::allocate<TextureInfo>(resources_allocator);
	*tex_info = *owner_tex_info;
	tex_info->vk_view = new_vk_image_view;
	tex_info->vk_view_create_info = image_view_create_info;
	tex_info->alloc_handle = nullptr;
	tex_info->alloc_info = {};

#if PRINT_NATIVE_COMMANDS
	print_line(vformat("vkCreateImageView: 0x%uX for 0x%uX", uint64_t(new_vk_image_view),
		uint64_t(owner_tex_info->vk_view_create_info.image)));
#endif

	return TextureID(tex_info);
}

RDD::TextureID RenderingDeviceDriverVulkan::texture_create_shared_from_slice(
	TextureID p_original_texture, const TextureView& p_view, RDC::TextureSliceType p_slice_type,
	uint32_t p_layer, uint32_t p_layers, uint32_t p_mipmap, uint32_t p_mipmaps)
{
	const TextureInfo* owner_tex_info = (const TextureInfo*)p_original_texture.id;
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_V(
		!owner_tex_info->alloc_handle && !owner_tex_info->created_from_extension, TextureID());
#endif

	VkImageViewCreateInfo image_view_create_info = owner_tex_info->vk_view_create_info;
	switch (p_slice_type) {
	case RDC::TEXTURE_SLICE_2D: {
		image_view_create_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
	} break;
	case RDC::TEXTURE_SLICE_3D: {
		image_view_create_info.viewType = VK_IMAGE_VIEW_TYPE_3D;
	} break;
	case RDC::TEXTURE_SLICE_CUBEMAP: {
		image_view_create_info.viewType = VK_IMAGE_VIEW_TYPE_CUBE;
	} break;
	case RDC::TEXTURE_SLICE_2D_ARRAY: {
		image_view_create_info.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
	} break;
	default: {
		return TextureID(nullptr);
	}
	}
	image_view_create_info.format = RD_TO_VK_FORMAT[p_view.format];
	image_view_create_info.components.r = (VkComponentSwizzle)p_view.swizzle_r;
	image_view_create_info.components.g = (VkComponentSwizzle)p_view.swizzle_g;
	image_view_create_info.components.b = (VkComponentSwizzle)p_view.swizzle_b;
	image_view_create_info.components.a = (VkComponentSwizzle)p_view.swizzle_a;
	image_view_create_info.subresourceRange.baseMipLevel = p_mipmap;
	image_view_create_info.subresourceRange.levelCount = p_mipmaps;
	image_view_create_info.subresourceRange.baseArrayLayer = p_layer;
	image_view_create_info.subresourceRange.layerCount = p_layers;

	VkImageView new_vk_image_view = VK_NULL_HANDLE;
	VkResult err = vkCreateImageView(vk_device, &image_view_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW), &new_vk_image_view);
	ERR_FAIL_COND_V_MSG(err, TextureID(),
		vformat(
			"Couldn't create Vulkan image view for shared texture from slice (VkResult error %d).",
			err));

	// Bookkeep.

	TextureInfo* tex_info = VersatileResource::allocate<TextureInfo>(resources_allocator);
	*tex_info = *owner_tex_info;
	tex_info->vk_view = new_vk_image_view;
	tex_info->vk_view_create_info = image_view_create_info;
	tex_info->alloc_handle = nullptr;
	tex_info->alloc_info = {};

#if PRINT_NATIVE_COMMANDS
	print_line(vformat("vkCreateImageView: 0x%uX for 0x%uX (%d %d %d %d)",
		uint64_t(new_vk_image_view), uint64_t(owner_tex_info->vk_view_create_info.image), p_mipmap,
		p_mipmaps, p_layer, p_layers));
#endif

	return TextureID(tex_info);
}

void RenderingDeviceDriverVulkan::texture_free(TextureID p_texture)
{
	TextureInfo* tex_info = (TextureInfo*)p_texture.id;
	vkDestroyImageView(
		vk_device, tex_info->vk_view, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW));
	if (tex_info->alloc_handle) {
		if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
			vmaDestroyImage(
				allocator, tex_info->vk_view_create_info.image, tex_info->alloc_handle);
		}
		else {
			vkDestroyImage(vk_device, tex_info->vk_image,
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_BUFFER));
			vmaFreeMemory(allocator, tex_info->alloc_handle);
		}
	}
	VersatileResource::free(resources_allocator, tex_info);
}

uint64_t RenderingDeviceDriverVulkan::texture_get_allocation_size(TextureID p_texture)
{
	const TextureInfo* tex_info = (const TextureInfo*)p_texture.id;
	return tex_info->alloc_info.size;
}

void RenderingDeviceDriverVulkan::texture_get_copyable_layout(
	TextureID p_texture, const TextureSubresource& p_subresource, TextureCopyableLayout* r_layout)
{
	const TextureInfo* tex_info = (const TextureInfo*)p_texture.id;

	uint32_t w = MAX(1u, tex_info->vk_create_info.extent.width >> p_subresource.second.second);
	uint32_t h = MAX(1u, tex_info->vk_create_info.extent.height >> p_subresource.second.second);
	uint32_t d = MAX(1u, tex_info->vk_create_info.extent.depth >> p_subresource.second.second);

	uint32_t bw = 0, bh = 0;
	RDC::get_compressed_image_format_block_dimensions(tex_info->rd_format, bw, bh);

	uint32_t sbw = 0, sbh = 0;
	*r_layout = {};
	r_layout->first = RDC::get_image_format_required_size(tex_info->rd_format, w, h, d, 1, &sbw, &sbh);
	r_layout->second = r_layout->first / ((sbh / bh) * d);
}

Vector<uint8_t> RenderingDeviceDriverVulkan::texture_get_data(TextureID p_texture, uint32_t p_layer)
{
	const TextureInfo* tex = (const TextureInfo*)p_texture.id;

	RDC::DataFormat tex_format = tex->rd_format;
	uint32_t tex_width = tex->vk_create_info.extent.width;
	uint32_t tex_height = tex->vk_create_info.extent.height;
	uint32_t tex_depth = tex->vk_create_info.extent.depth;
	uint32_t tex_mipmaps = tex->vk_create_info.mipLevels;

	uint32_t width, height, depth;
	uint32_t tight_mip_size = RDC::get_image_format_required_size(
		tex_format, tex_width, tex_height, tex_depth, tex_mipmaps, &width, &height, &depth);

	Vector<uint8_t> image_data;
	image_data.resize(tight_mip_size);

	uint32_t blockw, blockh;
	RDC::get_compressed_image_format_block_dimensions(tex_format, blockw, blockh);
	uint32_t block_size = RDC::get_compressed_image_format_block_byte_size(tex_format);
	uint32_t pixel_size = RDC::get_image_format_pixel_size(tex_format);

	void* data_ptr = nullptr;
	VkResult err = vmaMapMemory(allocator, tex->alloc_handle, &data_ptr);
	ERR_FAIL_COND_V_MSG(err, Vector<uint8_t>(),
		vformat("Couldn't map Vulkan memory for texture (VkResult error %d).", err));

	{
		uint8_t* w = image_data.ptrw();

		uint32_t mipmap_offset = 0;
		for (uint32_t mm_i = 0; mm_i < tex_mipmaps; mm_i++) {
			uint32_t image_total = RDC::get_image_format_required_size(
				tex_format, tex_width, tex_height, tex_depth, mm_i + 1, &width, &height, &depth);

			uint8_t* write_ptr_mipmap = w + mipmap_offset;
			tight_mip_size = image_total - mipmap_offset;

			VkImageSubresource vk_subres = {};
			vk_subres.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			vk_subres.arrayLayer = p_layer;
			vk_subres.mipLevel = mm_i;

			VkSubresourceLayout vk_layout = {};
			vkGetImageSubresourceLayout(
				vk_device, tex->vk_view_create_info.image, &vk_subres, &vk_layout);

			for (uint32_t z = 0; z < depth; z++) {
				uint8_t* write_ptr = write_ptr_mipmap + z * tight_mip_size / depth;
				const uint8_t* slice_read_ptr =
					(uint8_t*)data_ptr + vk_layout.offset + z * vk_layout.depthPitch;

				if (block_size > 1) {
					// Compressed.
					uint32_t line_width = (block_size * (width / blockw));
					for (uint32_t y = 0; y < height / blockh; y++) {
						const uint8_t* rptr = slice_read_ptr + y * vk_layout.rowPitch;
						uint8_t* wptr = write_ptr + y * line_width;

						memcpy(wptr, rptr, line_width);
					}
				}
				else {
					// Uncompressed.
					for (uint32_t y = 0; y < height; y++) {
						const uint8_t* rptr = slice_read_ptr + y * vk_layout.rowPitch;
						uint8_t* wptr = write_ptr + y * pixel_size * width;
						memcpy(wptr, rptr, (uint64_t)pixel_size * width);
					}
				}
			}

			mipmap_offset = image_total;
		}
	}

	vmaUnmapMemory(allocator, tex->alloc_handle);

	return image_data;
}

uint32_t RenderingDeviceDriverVulkan::texture_get_usages_supported_by_format(
	RDC::DataFormat p_format, bool p_cpu_readable)
{
	if (p_format >= RDC::DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK &&
		p_format <= RDC::DATA_FORMAT_ASTC_12x12_SFLOAT_BLOCK &&
		!enabled_device_extension_names.has(VK_EXT_TEXTURE_COMPRESSION_ASTC_HDR_EXTENSION_NAME)) {
		// Formats that were introduced later with extensions must not reach
		// vkGetPhysicalDeviceFormatProperties if the extension isn't available. This means it's not
		// supported.
		return 0;
	}
	VkFormatProperties properties = {};
	vkGetPhysicalDeviceFormatProperties(physical_device, RD_TO_VK_FORMAT[p_format], &properties);

	const VkFormatFeatureFlags& flags =
		p_cpu_readable ? properties.linearTilingFeatures : properties.optimalTilingFeatures;

	// Everything supported by default makes an all-or-nothing check easier for the caller.
	uint32_t supported = INT64_MAX;

	if (!(flags & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_SAMPLING_BIT);
	}
	if (!(flags & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT)) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT);
	}
	if (!(flags & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT);
	}
	if (!(flags & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT)) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_STORAGE_BIT);
	}
	if (!(flags & VK_FORMAT_FEATURE_STORAGE_IMAGE_ATOMIC_BIT)) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_STORAGE_ATOMIC_BIT);
	}
	if (p_format != RDC::DATA_FORMAT_R8_UINT && p_format != RDC::DATA_FORMAT_R8G8_UNORM) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT);
	}

	return supported;
}

bool RenderingDeviceDriverVulkan::texture_can_make_shared_with_format(
	TextureID p_texture, RDC::DataFormat p_format, bool& r_raw_reinterpretation)
{
	r_raw_reinterpretation = false;
	return true;
}

// RDD::SamplerRepeatMode == VkSamplerAddressMode.
static_assert(ENUM_MEMBERS_EQUAL(RDC::SAMPLER_REPEAT_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_REPEAT_MODE_MIRRORED_REPEAT, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_BORDER, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_REPEAT_MODE_MIRROR_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_MIRROR_CLAMP_TO_EDGE));

// RDC::SamplerBorderColor == VkBorderColor.
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK, VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_INT_TRANSPARENT_BLACK, VK_BORDER_COLOR_INT_TRANSPARENT_BLACK));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_FLOAT_OPAQUE_BLACK, VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_INT_OPAQUE_BLACK, VK_BORDER_COLOR_INT_OPAQUE_BLACK));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_FLOAT_OPAQUE_WHITE, VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_INT_OPAQUE_WHITE, VK_BORDER_COLOR_INT_OPAQUE_WHITE));

RDD::SamplerID RenderingDeviceDriverVulkan::sampler_create(const RDC::SamplerState& p_state)
{
	VkSamplerCreateInfo sampler_create_info = {};
	sampler_create_info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
	sampler_create_info.pNext = nullptr;
	sampler_create_info.flags = 0;
	sampler_create_info.magFilter =
		p_state.mag_filter == RDC::SAMPLER_FILTER_LINEAR ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
	sampler_create_info.minFilter =
		p_state.min_filter == RDC::SAMPLER_FILTER_LINEAR ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
	sampler_create_info.mipmapMode = p_state.mip_filter == RDC::SAMPLER_FILTER_LINEAR
										 ? VK_SAMPLER_MIPMAP_MODE_LINEAR
										 : VK_SAMPLER_MIPMAP_MODE_NEAREST;
	sampler_create_info.addressModeU = (VkSamplerAddressMode)p_state.repeat_u;
	sampler_create_info.addressModeV = (VkSamplerAddressMode)p_state.repeat_v;
	sampler_create_info.addressModeW = (VkSamplerAddressMode)p_state.repeat_w;
	sampler_create_info.mipLodBias = p_state.lod_bias;
	sampler_create_info.anisotropyEnable =
		p_state.use_anisotropy && (physical_device_features.samplerAnisotropy == VK_TRUE);
	sampler_create_info.maxAnisotropy = p_state.anisotropy_max;
	sampler_create_info.compareEnable = p_state.enable_compare;
	sampler_create_info.compareOp = (VkCompareOp)p_state.compare_op;
	sampler_create_info.minLod = p_state.min_lod;
	sampler_create_info.maxLod = p_state.max_lod;
	sampler_create_info.borderColor = (VkBorderColor)p_state.border_color;
	sampler_create_info.unnormalizedCoordinates = p_state.unnormalized_uvw;

	VkSampler vk_sampler = VK_NULL_HANDLE;
	VkResult res = vkCreateSampler(vk_device, &sampler_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SAMPLER), &vk_sampler);
	ERR_FAIL_COND_V_MSG(
		res, SamplerID(), vformat("Couldn't create Vulkan sampler (VkResult error %d).", res));

	return SamplerID(vk_sampler);
}

void RenderingDeviceDriverVulkan::sampler_free(SamplerID p_sampler)
{
	vkDestroySampler(
		vk_device, (VkSampler)p_sampler.id, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SAMPLER));
}

bool RenderingDeviceDriverVulkan::sampler_is_format_supported_for_filter(
	RDC::DataFormat p_format, RDC::SamplerFilter p_filter)
{
	switch (p_filter) {
	case RDC::SAMPLER_FILTER_NEAREST: {
		return true;
	}
	case RDC::SAMPLER_FILTER_LINEAR: {
		VkFormatProperties properties = {};
		vkGetPhysicalDeviceFormatProperties(
			physical_device, RD_TO_VK_FORMAT[p_format], &properties);
		return (
			properties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);
	}
	}
	return false;
}

RDD::VertexFormatID RenderingDeviceDriverVulkan::vertex_format_create(
	Span<RDC::VertexAttribute> p_vertex_attribs, const RDC::VertexAttributeBindingsMap& p_vertex_bindings)
{
	// Pre-bookkeep.
	VertexFormatInfo* vf_info = VersatileResource::allocate<VertexFormatInfo>(resources_allocator);

	vf_info->first.first.reserve(p_vertex_bindings.size());
	for (const RDC::VertexAttributeBindingsMap::KV& E : p_vertex_bindings) {
		const RDC::VertexAttributeBinding& binding = E.value;
		VkVertexInputBindingDescription vk_binding = {};
		vk_binding.binding = E.key;
		vk_binding.stride = binding.first;
		vk_binding.inputRate = binding.second == RDC::VERTEX_FREQUENCY_INSTANCE
								   ? VK_VERTEX_INPUT_RATE_INSTANCE
								   : VK_VERTEX_INPUT_RATE_VERTEX;
		vf_info->first.first.push_back(vk_binding);
	}
	vf_info->first.second.resize(p_vertex_attribs.size());
	for (uint32_t i = 0; i < p_vertex_attribs.size(); i++) {
		vf_info->first.second[i] = {};
		vf_info->first.second[i].binding = p_vertex_attribs[i].binding;
		vf_info->first.second[i].location = p_vertex_attribs[i].location;
		vf_info->first.second[i].format = RD_TO_VK_FORMAT[p_vertex_attribs[i].format];
		vf_info->first.second[i].offset = p_vertex_attribs[i].offset;
	}

	vf_info->second = {};
	vf_info->second.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
	vf_info->second.vertexBindingDescriptionCount = vf_info->first.first.size();
	vf_info->second.pVertexBindingDescriptions = vf_info->first.first.ptr();
	vf_info->second.vertexAttributeDescriptionCount = vf_info->first.second.size();
	vf_info->second.pVertexAttributeDescriptions = vf_info->first.second.ptr();

	return VertexFormatID(vf_info);
}

void RenderingDeviceDriverVulkan::vertex_format_free(VertexFormatID p_vertex_format)
{
	VertexFormatInfo* vf_info = (VertexFormatInfo*)p_vertex_format.id;
	VersatileResource::free(resources_allocator, vf_info);
}

// RDD::PipelineStageBits == VkPipelineStageFlagBits.
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_DRAW_INDIRECT_BIT, VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_VERTEX_INPUT_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_VERTEX_SHADER_BIT, VK_PIPELINE_STAGE_VERTEX_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_TESSELLATION_CONTROL_SHADER_BIT,
	VK_PIPELINE_STAGE_TESSELLATION_CONTROL_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_TESSELLATION_EVALUATION_SHADER_BIT,
	VK_PIPELINE_STAGE_TESSELLATION_EVALUATION_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_GEOMETRY_SHADER_BIT, VK_PIPELINE_STAGE_GEOMETRY_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
	VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_ALL_GRAPHICS_BIT, VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT,
	VK_PIPELINE_STAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_FRAGMENT_DENSITY_PROCESS_BIT,
	VK_PIPELINE_STAGE_FRAGMENT_DENSITY_PROCESS_BIT_EXT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_RAY_TRACING_SHADER_BIT, VK_PIPELINE_STAGE_RAY_TRACING_SHADER_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT,
	VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR));

// RDD::BarrierAccessBits == VkAccessFlagBits.
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BARRIER_ACCESS_INDIRECT_COMMAND_READ_BIT, VK_ACCESS_INDIRECT_COMMAND_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_INDEX_READ_BIT, VK_ACCESS_INDEX_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BARRIER_ACCESS_VERTEX_ATTRIBUTE_READ_BIT, VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_UNIFORM_READ_BIT, VK_ACCESS_UNIFORM_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BARRIER_ACCESS_INPUT_ATTACHMENT_READ_BIT, VK_ACCESS_INPUT_ATTACHMENT_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_SHADER_READ_BIT, VK_ACCESS_SHADER_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_WRITE_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BARRIER_ACCESS_COLOR_ATTACHMENT_READ_BIT, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BARRIER_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT,
	VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
	VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_HOST_READ_BIT, VK_ACCESS_HOST_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_HOST_WRITE_BIT, VK_ACCESS_HOST_WRITE_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_MEMORY_READ_BIT, VK_ACCESS_MEMORY_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_MEMORY_WRITE_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_FRAGMENT_SHADING_RATE_ATTACHMENT_READ_BIT,
	VK_ACCESS_FRAGMENT_SHADING_RATE_ATTACHMENT_READ_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_FRAGMENT_DENSITY_MAP_ATTACHMENT_READ_BIT,
	VK_ACCESS_FRAGMENT_DENSITY_MAP_READ_BIT_EXT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_ACCELERATION_STRUCTURE_READ_BIT,
	VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT,
	VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR));

static VkPipelineStageFlags _remove_pipeline_stage_shader_bits(VkPipelineStageFlags p_flags)
{
	p_flags &=
		~(VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_TESSELLATION_CONTROL_SHADER_BIT |
			VK_PIPELINE_STAGE_TESSELLATION_EVALUATION_SHADER_BIT |
			VK_PIPELINE_STAGE_GEOMETRY_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
			VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
	return p_flags;
}

void RenderingDeviceDriverVulkan::command_pipeline_barrier(CommandBufferID p_cmd_buffer,
	uint32_t p_dst_stages,
	VectorView<MemoryAccessBarrier> p_memory_barriers, VectorView<BufferBarrier> p_buffer_barriers,
	VectorView<TextureBarrier> p_texture_barriers)
{
	VkMemoryBarrier* vk_memory_barriers = ALLOCA_ARRAY(VkMemoryBarrier, p_memory_barriers.size());
	for (uint32_t i = 0; i < p_memory_barriers.size(); i++) {
		vk_memory_barriers[i] = {};
		vk_memory_barriers[i].sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
		vk_memory_barriers[i].srcAccessMask =
			_rd_to_vk_access_flags(p_memory_barriers[i].first) &
			~VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
		vk_memory_barriers[i].dstAccessMask =
			_rd_to_vk_access_flags(p_memory_barriers[i].second) &
			~VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
	}

	VkBufferMemoryBarrier* vk_buffer_barriers =
		ALLOCA_ARRAY(VkBufferMemoryBarrier, p_buffer_barriers.size());
	for (uint32_t i = 0; i < p_buffer_barriers.size(); i++) {
		vk_buffer_barriers[i] = {};
		vk_buffer_barriers[i].sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
		vk_buffer_barriers[i].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		vk_buffer_barriers[i].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		vk_buffer_barriers[i].srcAccessMask =
			_rd_to_vk_access_flags(p_buffer_barriers[i].src_access) &
			~VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
		vk_buffer_barriers[i].dstAccessMask =
			_rd_to_vk_access_flags(p_buffer_barriers[i].dst_access) &
			~VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
		vk_buffer_barriers[i].buffer =
			std::get<0>(*((const BufferInfo*)p_buffer_barriers[i].buffer.id));
		vk_buffer_barriers[i].offset = p_buffer_barriers[i].offset;
		vk_buffer_barriers[i].size = p_buffer_barriers[i].size;
	}

	VkImageMemoryBarrier* vk_image_barriers =
		ALLOCA_ARRAY(VkImageMemoryBarrier, p_texture_barriers.size());
	for (uint32_t i = 0; i < p_texture_barriers.size(); i++) {
		const TextureInfo* tex_info = (const TextureInfo*)p_texture_barriers[i].texture.id;
		vk_image_barriers[i] = {};
		vk_image_barriers[i].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
		vk_image_barriers[i].srcAccessMask =
			_rd_to_vk_access_flags(p_texture_barriers[i].src_access);
		vk_image_barriers[i].dstAccessMask =
			_rd_to_vk_access_flags(p_texture_barriers[i].dst_access);
		vk_image_barriers[i].oldLayout = RD_TO_VK_LAYOUT[p_texture_barriers[i].prev_layout];
		vk_image_barriers[i].newLayout = RD_TO_VK_LAYOUT[p_texture_barriers[i].next_layout];
		vk_image_barriers[i].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		vk_image_barriers[i].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		vk_image_barriers[i].image = tex_info->vk_view_create_info.image;
		vk_image_barriers[i].subresourceRange.aspectMask =
			(VkImageAspectFlags)p_texture_barriers[i].subresources.aspect;
		vk_image_barriers[i].subresourceRange.baseMipLevel =
			p_texture_barriers[i].subresources.base_mipmap;
		vk_image_barriers[i].subresourceRange.levelCount =
			p_texture_barriers[i].subresources.mipmap_count;
		vk_image_barriers[i].subresourceRange.baseArrayLayer =
			p_texture_barriers[i].subresources.base_layer;
		vk_image_barriers[i].subresourceRange.layerCount =
			p_texture_barriers[i].subresources.layer_count;
	}

	VkPipelineStageFlags src_stage_flags = _rd_to_vk_pipeline_stages(p_dst_stages);
	VkPipelineStageFlags dst_stage_flags = _rd_to_vk_pipeline_stages(p_dst_stages);

#if PRINT_NATIVE_COMMANDS
	print_line(
		vformat("vkCmdPipelineBarrier MEMORY %d BUFFER %d TEXTURE %d",
			p_memory_barriers.size(), p_buffer_barriers.size(), p_texture_barriers.size()));
	for (uint32_t i = 0; i < p_memory_barriers.size(); i++) {
		print_line(vformat("  VkMemoryBarrier #%d src 0x%uX dst 0x%uX", i,
			vk_memory_barriers[i].srcAccessMask, vk_memory_barriers[i].dstAccessMask));
	}

	for (uint32_t i = 0; i < p_buffer_barriers.size(); i++) {
		print_line(vformat("  VkBufferMemoryBarrier #%d src 0x%uX dst 0x%uX buffer 0x%ux", i,
			vk_buffer_barriers[i].srcAccessMask, vk_buffer_barriers[i].dstAccessMask,
			uint64_t(vk_buffer_barriers[i].buffer)));
	}

	for (uint32_t i = 0; i < p_texture_barriers.size(); i++) {
		print_line(vformat("  VkImageMemoryBarrier #%d src 0x%uX dst 0x%uX image 0x%ux old %d new "
						   "%d (%d %d %d %d)",
			i, vk_image_barriers[i].srcAccessMask, vk_image_barriers[i].dstAccessMask,
			uint64_t(vk_image_barriers[i].image), vk_image_barriers[i].oldLayout,
			vk_image_barriers[i].newLayout, vk_image_barriers[i].subresourceRange.baseMipLevel,
			vk_image_barriers[i].subresourceRange.levelCount,
			vk_image_barriers[i].subresourceRange.baseArrayLayer,
			vk_image_barriers[i].subresourceRange.layerCount));
	}

#endif

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdPipelineBarrier(command_buffer->first, src_stage_flags, dst_stage_flags, 0,
		p_memory_barriers.size(), vk_memory_barriers, p_buffer_barriers.size(), vk_buffer_barriers,
		p_texture_barriers.size(), vk_image_barriers);

}

RDD::FenceID RenderingDeviceDriverVulkan::fence_create()
{
	VkFence vk_fence = VK_NULL_HANDLE;
	VkFenceCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	VkResult err = vkCreateFence(
		vk_device, &create_info, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_FENCE), &vk_fence);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FenceID(),
		vformat("Couldn't create Vulkan fence (VkResult error %d).", err));

	Fence* fence = memnew(Fence);
	fence->first = vk_fence;
	fence->second = nullptr;
	return FenceID(fence);
}

Error RenderingDeviceDriverVulkan::fence_wait(FenceID p_fence)
{
	Fence* fence = (Fence*)(p_fence.id);
	VkResult fence_status = vkGetFenceStatus(vk_device, fence->first);
	if (fence_status == VK_NOT_READY) {
		VkResult err = vkWaitForFences(vk_device, 1, &fence->first, VK_TRUE, UINT64_MAX);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FAILED,
			vformat("Couldn't wait for Vulkan fence (VkResult error %d).", err));
	}

	VkResult err = vkResetFences(vk_device, 1, &fence->first);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FAILED,
		vformat("Couldn't reset Vulkan fence (VkResult error %d).", err));

	if (fence->second != nullptr) {
		// Release all semaphores that the command queue associated to the fence waited on the last
		// time it was submitted.
		LocalVector<Pair<void*, uint32_t>>& pairs =
			std::get<5>(*fence->second);
		uint32_t i = 0;
		while (i < pairs.size()) {
			if (pairs[i].first == fence) {
				_release_image_semaphore(fence->second, pairs[i].second, true);
				std::get<4>(*fence->second).push_back(pairs[i].second);
				pairs.remove_at(i);
			}
			else {
				i++;
			}
		}

		fence->second = nullptr;
	}

	return OK;
}

void RenderingDeviceDriverVulkan::fence_free(FenceID p_fence)
{
	Fence* fence = (Fence*)(p_fence.id);
	vkDestroyFence(vk_device, fence->first, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_FENCE));
	memdelete(fence);
}

RDD::SemaphoreID RenderingDeviceDriverVulkan::semaphore_create()
{
	VkSemaphore semaphore = VK_NULL_HANDLE;
	VkSemaphoreCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	VkResult err = vkCreateSemaphore(vk_device, &create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE), &semaphore);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, SemaphoreID(),
		vformat("Couldn't create Vulkan semaphore (VkResult error %d).", err));

	return SemaphoreID(semaphore);
}

void RenderingDeviceDriverVulkan::semaphore_free(SemaphoreID p_semaphore)
{
	vkDestroySemaphore(vk_device, VkSemaphore(p_semaphore.id),
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE));
}

RDD::CommandQueueID RenderingDeviceDriverVulkan::command_queue_create(
	CommandQueueFamilyID p_cmd_queue_family, bool p_identify_as_main_queue)
{
	DEV_ASSERT(p_cmd_queue_family.id != 0);

	// Make a virtual queue on top of a real queue. Use the queue from the family with the least
	// amount of virtual queues created.
	uint32_t family_index = p_cmd_queue_family.id - 1;
	TightLocalVector<Queue>& queue_family = queue_families[family_index];
	uint32_t picked_queue_index = UINT_MAX;
	uint32_t picked_virtual_count = UINT_MAX;
	for (uint32_t i = 0; i < queue_family.size(); i++) {
		if (queue_family[i].first.second < picked_virtual_count) {
			picked_queue_index = i;
			picked_virtual_count = queue_family[i].first.second;
		}
	}

	ERR_FAIL_COND_V_MSG(picked_queue_index >= queue_family.size(), CommandQueueID(),
		"Couldn't find a Vulkan command queue in the picked family.");

#if defined(SWAPPY_FRAME_PACING_ENABLED)
	if (swappy_frame_pacer_enable) {
		VkQueue selected_queue;
		vkGetDeviceQueue(vk_device, family_index, picked_queue_index, &selected_queue);
		SwappyVk_setQueueFamilyIndex(vk_device, selected_queue, family_index);
	}
#endif

	// Create the virtual queue.
	CommandQueue* command_queue = memnew(CommandQueue);
	std::get<6>(*command_queue) = family_index;
	std::get<7>(*command_queue) = picked_queue_index;
	queue_family[picked_queue_index].first.second++;

	// If is was identified as the main queue and a hook is active, indicate it as such to the hook.
	if (p_identify_as_main_queue && VulkanHooks::is_bound()) {
		VulkanHooks::set_direct_queue_family_and_index(family_index, picked_queue_index);
	}

	return CommandQueueID(command_queue);
}

Error RenderingDeviceDriverVulkan::command_queue_execute_and_present(CommandQueueID p_cmd_queue,
	VectorView<SemaphoreID> p_wait_semaphores, VectorView<CommandBufferID> p_cmd_buffers,
	VectorView<SemaphoreID> p_cmd_semaphores, FenceID p_cmd_fence,
	VectorView<SwapChainID> p_swap_chains)
{
	DEV_ASSERT(p_cmd_queue.id != 0);

	VkResult err;
	CommandQueue* command_queue = (CommandQueue*)(p_cmd_queue.id);
	Queue& device_queue = queue_families[std::get<6>(*command_queue)][std::get<7>(*command_queue)];
	Fence* fence = (Fence*)(p_cmd_fence.id);
	VkFence vk_fence = (fence != nullptr) ? fence->first : VK_NULL_HANDLE;

	thread_local LocalVector<VkSemaphore> wait_semaphores;
	thread_local LocalVector<VkPipelineStageFlags> wait_semaphores_stages;
	wait_semaphores.clear();
	wait_semaphores_stages.clear();

	if (!std::get<2>(*command_queue).is_empty()) {
		for (uint32_t i = 0; i < std::get<2>(*command_queue).size(); i++) {
			VkSemaphore wait_semaphore =
				std::get<0>(*command_queue)[std::get<2>(*command_queue)[i]];
			wait_semaphores.push_back(wait_semaphore);
			wait_semaphores_stages.push_back(VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
		}

		std::get<2>(*command_queue).clear();
	}

	for (uint32_t i = 0; i < p_wait_semaphores.size(); i++) {
		// FIXME: Allow specifying the stage mask in more detail.
		wait_semaphores.push_back(VkSemaphore(p_wait_semaphores[i].id));
		wait_semaphores_stages.push_back(VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);
	}

	if (!pending_flushes_allocations.is_empty()) {
		// We must do this now, even if p_cmd_buffers is empty; because afterwards
		// pending_flushes_allocations could become dangling. We cannot delay this call for the next
		// frame(s).
		err = vmaFlushAllocations(allocator, pending_flushes_allocations.size(),
			pending_flushes_allocations.ptr(), pending_flushes_offsets.ptr(),
			pending_flushes_sizes.ptr());
		pending_flushes_allocations.clear();
		pending_flushes_offsets.clear();
		pending_flushes_sizes.clear();
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FAILED,
			vformat("Couldn't flush Vulkan memory allocations (VkResult error %d).", err));
	}

	if (p_cmd_buffers.size() > 0) {
		thread_local LocalVector<VkCommandBuffer> command_buffers;
		thread_local LocalVector<VkSemaphore> present_semaphores;
		thread_local LocalVector<VkSemaphore> signal_semaphores;
		command_buffers.clear();
		present_semaphores.clear();
		signal_semaphores.clear();

		for (uint32_t i = 0; i < p_cmd_buffers.size(); i++) {
			const CommandBufferInfo* command_buffer =
				(const CommandBufferInfo*)(p_cmd_buffers[i].id);
			command_buffers.push_back(command_buffer->first);
		}

		for (uint32_t i = 0; i < p_cmd_semaphores.size(); i++) {
			signal_semaphores.push_back(VkSemaphore(p_cmd_semaphores[i].id));
		}

		for (uint32_t i = 0; i < p_swap_chains.size(); i++) {
			const SwapChain* swap_chain = (const SwapChain*)(p_swap_chains[i].id);
			VkSemaphore semaphore = swap_chain->present_semaphores[swap_chain->image_index];
			present_semaphores.push_back(semaphore);
			signal_semaphores.push_back(semaphore);
		}

		VkSubmitInfo submit_info = {};
		submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
		submit_info.waitSemaphoreCount = wait_semaphores.size();
		submit_info.pWaitSemaphores = wait_semaphores.ptr();
		submit_info.pWaitDstStageMask = wait_semaphores_stages.ptr();
		submit_info.commandBufferCount = command_buffers.size();
		submit_info.pCommandBuffers = command_buffers.ptr();
		submit_info.signalSemaphoreCount = signal_semaphores.size();
		submit_info.pSignalSemaphores = signal_semaphores.ptr();

		device_queue.second.lock();
		err = vkQueueSubmit(device_queue.first.first, 1, &submit_info, vk_fence);
		device_queue.second.unlock();

		if (err == VK_ERROR_DEVICE_LOST) {
			print_lost_device_info();
			CRASH_NOW_MSG(
				"Vulkan device was lost. This could be due to a driver issue, a hardware issue, or "
				"the driver resetting itself because it was unresponsive for too long (TDR).");
		}
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FAILED,
			vformat("Couldn't submit to Vulkan queue (VkResult error %d).", err));

		if (fence != nullptr && !std::get<3>(*command_queue).is_empty()) {
			fence->second = command_queue;

			// Indicate to the fence that it should release the semaphores that were waited on this
			// submission the next time the fence is waited on.
			for (uint32_t i = 0; i < std::get<3>(*command_queue).size(); i++) {
				std::get<5>(*command_queue).push_back(
					{fence, std::get<3>(*command_queue)[i]});
			}

			std::get<3>(*command_queue).clear();
		}

		if (!present_semaphores.is_empty()) {
			// If command buffers were executed, swap chains must wait on the present semaphore used
			// by the command queue.
			wait_semaphores = present_semaphores;
		}
	}

	if (p_swap_chains.size() > 0) {
		thread_local LocalVector<VkSwapchainKHR> swapchains;
		thread_local LocalVector<uint32_t> image_indices;
		thread_local LocalVector<VkResult> results;
		swapchains.clear();
		image_indices.clear();

		for (uint32_t i = 0; i < p_swap_chains.size(); i++) {
			SwapChain* swap_chain = (SwapChain*)(p_swap_chains[i].id);
			swapchains.push_back(swap_chain->vk_swapchain);
			DEV_ASSERT(swap_chain->image_index < swap_chain->images.size());
			image_indices.push_back(swap_chain->image_index);
		}

		results.resize(swapchains.size());

		VkPresentInfoKHR present_info = {};
        present_info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present_info.waitSemaphoreCount = wait_semaphores.size();
        present_info.pWaitSemaphores = wait_semaphores.ptr();
		present_info.swapchainCount = swapchains.size();
		present_info.pSwapchains = swapchains.ptr();
		present_info.pImageIndices = image_indices.ptr();
		present_info.pResults = results.ptr();

		device_queue.second.lock();
#if defined(SWAPPY_FRAME_PACING_ENABLED)
		if (swappy_frame_pacer_enable) {
			err = SwappyVk_queuePresent(device_queue.first.first, &present_info);
		}
		else {
			printf("[VK] QueuePresentKHR called for window %d\n", (int)p_window);
			err = device_functions_QueuePresentKHR(device_queue.first.first, &present_info);
			printf("[VK] QueuePresentKHR result = %d\n", (int)err);
		}
#else
		err = device_functions_QueuePresentKHR(device_queue.first.first, &present_info);
#endif

		device_queue.second.unlock();

		// Set the index to an invalid value. If any of the swap chains returned out of date,
		// indicate it should be resized the next time it's acquired.
		bool any_result_is_out_of_date = false;
		for (uint32_t i = 0; i < p_swap_chains.size(); i++) {
			SwapChain* swap_chain = (SwapChain*)(p_swap_chains[i].id);
			swap_chain->image_index = UINT_MAX;
			if (results[i] == VK_ERROR_OUT_OF_DATE_KHR) {
				context_driver->surface_set_needs_resize(swap_chain->surface, true);
				any_result_is_out_of_date = true;
			}
		}

		if (any_result_is_out_of_date || err == VK_ERROR_OUT_OF_DATE_KHR) {
			// It is possible for presentation to fail with out of date while acquire might've
			// succeeded previously. This case will be considered a silent failure as it can be
			// triggered easily by resizing a window in the OS natively.
			return FAILED;
		}

		// Handling VK_SUBOPTIMAL_KHR the same as VK_SUCCESS is completely intentional.
		//
		// Godot does not currently support native rotation in Android when creating the swap chain.
		// It intentionally uses VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR instead of the current
		// transform bits available in the surface capabilities. Choosing the transform that leads
		// to optimal presentation leads to distortion that makes the application unusable, as the
		// rotation of all the content is not handled at the moment.
		//
		// VK_SUBOPTIMAL_KHR is accepted as a successful case even if it's not the most efficient
		// solution to work around this problem. This behavior should not be changed unless the swap
		// chain recreation uses the current transform bits, as it'll lead to very low performance
		// in Android by entering an endless loop where it'll always resize the swap chain every
		// frame.

		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS && err != VK_SUBOPTIMAL_KHR, FAILED,
			"Couldn't present to Vulkan queue (VkResult error " + get_vulkan_result(err) + ").");
	}

	return OK;
}

void RenderingDeviceDriverVulkan::command_queue_free(CommandQueueID p_cmd_queue)
{
	DEV_ASSERT(p_cmd_queue);

	CommandQueue* command_queue = (CommandQueue*)(p_cmd_queue.id);

	// Erase all the semaphores used for image acquisition.
	for (VkSemaphore semaphore : std::get<0>(*command_queue)) {
		vkDestroySemaphore(
			vk_device, semaphore, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE));
	}

	// Retrieve the queue family corresponding to the virtual queue.
	DEV_ASSERT(std::get<6>(*command_queue) < queue_families.size());
	TightLocalVector<Queue>& queue_family = queue_families[std::get<6>(*command_queue)];

	// Decrease the virtual queue count.
	DEV_ASSERT(std::get<7>(*command_queue) < queue_family.size());
	DEV_ASSERT(queue_family[std::get<7>(*command_queue)].first.second > 0);
	queue_family[std::get<7>(*command_queue)].first.second--;

	// Destroy the virtual queue structure.
	memdelete(command_queue);
}

RDD::CommandPoolID RenderingDeviceDriverVulkan::command_pool_create(
	CommandQueueFamilyID p_cmd_queue_family, CommandBufferType p_cmd_buffer_type)
{
	DEV_ASSERT(p_cmd_queue_family.id != 0);

	uint32_t family_index = p_cmd_queue_family.id - 1;
	VkCommandPoolCreateInfo cmd_pool_info = {};
	cmd_pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	cmd_pool_info.queueFamilyIndex = family_index;

	if (!RDC::command_pool_reset_enabled) {
		cmd_pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
	}

	VkCommandPool vk_command_pool = VK_NULL_HANDLE;
	VkResult res = vkCreateCommandPool(vk_device, &cmd_pool_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_COMMAND_POOL), &vk_command_pool);
	ERR_FAIL_COND_V_MSG(res, CommandPoolID(),
		vformat("Couldn't create Vulkan command pool (VkResult error %d).", res));

	CommandPool* command_pool = memnew(CommandPool);
	command_pool->first.first = vk_command_pool;
	command_pool->first.second = p_cmd_buffer_type;
	return CommandPoolID(command_pool);
}

bool RenderingDeviceDriverVulkan::command_pool_reset(CommandPoolID p_cmd_pool)
{
	DEV_ASSERT(p_cmd_pool);

	CommandPool* command_pool = (CommandPool*)(p_cmd_pool.id);
	VkResult err = vkResetCommandPool(vk_device, command_pool->first.first, 0);
	ERR_FAIL_COND_V_MSG(
		err, false, vformat("Couldn't reset Vulkan command pool (VkResult error %d).", err));

	return true;
}

void RenderingDeviceDriverVulkan::command_pool_free(CommandPoolID p_cmd_pool)
{
	DEV_ASSERT(p_cmd_pool);

	CommandPool* command_pool = (CommandPool*)(p_cmd_pool.id);
	for (CommandBufferInfo* command_buffer : command_pool->second) {
		VersatileResource::free(resources_allocator, command_buffer);
	}

	vkDestroyCommandPool(vk_device, command_pool->first.first,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_COMMAND_POOL));
	memdelete(command_pool);
}

RDD::CommandBufferID RenderingDeviceDriverVulkan::command_buffer_create(CommandPoolID p_cmd_pool)
{
	DEV_ASSERT(p_cmd_pool);

	CommandPool* command_pool = (CommandPool*)(p_cmd_pool.id);
	VkCommandBufferAllocateInfo cmd_buf_info = {};
	cmd_buf_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	cmd_buf_info.commandPool = command_pool->first.first;
	cmd_buf_info.commandBufferCount = 1;

	if (command_pool->first.second == COMMAND_BUFFER_TYPE_SECONDARY) {
		cmd_buf_info.level = VK_COMMAND_BUFFER_LEVEL_SECONDARY;
	}
	else {
		cmd_buf_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	}

	VkCommandBuffer vk_command_buffer = VK_NULL_HANDLE;
	VkResult err = vkAllocateCommandBuffers(vk_device, &cmd_buf_info, &vk_command_buffer);
	ERR_FAIL_COND_V_MSG(err, CommandBufferID(),
		vformat("Couldn't allocate Vulkan command buffer (VkResult error %d).", err));

	CommandBufferInfo* command_buffer =
		VersatileResource::allocate<CommandBufferInfo>(resources_allocator);
	command_buffer->first = vk_command_buffer;
	command_pool->second.push_back(command_buffer);
	return CommandBufferID(command_buffer);
}

bool RenderingDeviceDriverVulkan::command_buffer_begin(CommandBufferID p_cmd_buffer)
{
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);

	VkCommandBufferBeginInfo cmd_buf_begin_info = {};
	cmd_buf_begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	cmd_buf_begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

	VkResult err = vkBeginCommandBuffer(command_buffer->first, &cmd_buf_begin_info);
	ERR_FAIL_COND_V_MSG(
		err, false, vformat("Couldn't begin Vulkan command buffer (VkResult error %d).", err));

	return true;
}

bool RenderingDeviceDriverVulkan::command_buffer_begin_secondary(CommandBufferID p_cmd_buffer,
	RenderPassID p_render_pass, uint32_t p_subpass, FramebufferID p_framebuffer)
{
	Framebuffer* framebuffer = (Framebuffer*)(p_framebuffer.id);
	RenderPassInfo* render_pass = (RenderPassInfo*)(p_render_pass.id);
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);

	VkCommandBufferInheritanceInfo inheritance_info = {};
	inheritance_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO;
	inheritance_info.renderPass = render_pass->first;
	inheritance_info.subpass = p_subpass;
	inheritance_info.framebuffer = framebuffer->first.first;

	VkCommandBufferBeginInfo cmd_buf_begin_info = {};
	cmd_buf_begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	cmd_buf_begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT |
							   VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT;
	cmd_buf_begin_info.pInheritanceInfo = &inheritance_info;

	VkResult err = vkBeginCommandBuffer(command_buffer->first, &cmd_buf_begin_info);
	ERR_FAIL_COND_V_MSG(
		err, false, vformat("Couldn't begin Vulkan command buffer (VkResult error %d).", err));

	return true;
}

void RenderingDeviceDriverVulkan::command_buffer_end(CommandBufferID p_cmd_buffer)
{
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);
	vkEndCommandBuffer(command_buffer->first);
}

void RenderingDeviceDriverVulkan::command_buffer_execute_secondary(
	CommandBufferID p_cmd_buffer, VectorView<CommandBufferID> p_secondary_cmd_buffers)
{
	thread_local LocalVector<VkCommandBuffer> secondary_command_buffers;
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);
	secondary_command_buffers.resize(p_secondary_cmd_buffers.size());
	for (uint32_t i = 0; i < p_secondary_cmd_buffers.size(); i++) {
		CommandBufferInfo* secondary_command_buffer =
			(CommandBufferInfo*)(p_secondary_cmd_buffers[i].id);
		secondary_command_buffers[i] = secondary_command_buffer->first;
	}

	vkCmdExecuteCommands(command_buffer->first, p_secondary_cmd_buffers.size(),
		secondary_command_buffers.ptr());
}

using FormatCandidate = Pair<Pair<VkFormat, VkColorSpaceKHR>, RDC::ColorSpace>;

bool RenderingDeviceDriverVulkan::_determine_swap_chain_format(
	RenderingContextDriver::SurfaceID p_surface, VkFormat& r_format, VkColorSpaceKHR& r_color_space,
	RDC::ColorSpace& r_rdd_color_space)
{
	DEV_ASSERT(p_surface != 0);

	RenderingContextDriverVulkan::Surface* surface =
		(RenderingContextDriverVulkan::Surface*)(p_surface);
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();

	// Retrieve the formats supported by the surface.
	uint32_t format_count = 0;
	TightLocalVector<VkSurfaceFormatKHR> formats;
	// Loop until we get the full format list. This shouldn't have to loop more than twice on most
	// systems.
	while (true) {
		VkResult err = functions.GetPhysicalDeviceSurfaceFormatsKHR(
			physical_device, std::get<0>(*surface), &format_count, nullptr);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, false,
			vformat("Couldn't retrieve Vulkan surface formats (VkResult error %d).", err));

		formats.resize(format_count);
		err = functions.GetPhysicalDeviceSurfaceFormatsKHR(
			physical_device, std::get<0>(*surface), &format_count, formats.ptr());
		if (err == VK_SUCCESS) {
			break;
		}

		ERR_FAIL_COND_V_MSG(err != VK_INCOMPLETE, false,
			vformat("Couldn't retrieve Vulkan surface formats (VkResult error %d).", err));
	}
	formats.resize(format_count);

	// If the format list includes just one entry of VK_FORMAT_UNDEFINED, the surface has no
	// preferred format.
	if (format_count == 1 && formats[0].format == VK_FORMAT_UNDEFINED) {
		r_format = VK_FORMAT_B8G8R8A8_UNORM;
		r_color_space = formats[0].colorSpace;
		return true;
	}

	bool colorspace_supported = context_driver->is_colorspace_supported();
	bool hdr_output_requested = context_driver->surface_get_hdr_output_enabled(p_surface);

	// Determine which formats to prefer based on the requested capabilities.
	FixedVector<FormatCandidate, 6> preferred_formats;
	if (hdr_output_requested) {
		// Our preferred HDR format is 16-bit float + extended linear.
		if (context_driver->is_colorspace_externally_managed()) {
			// When the colorspace is managed externally to the driver we need to disable its color
			// management. The colorspace which disables color management is
			// VK_COLOR_SPACE_PASS_THROUGH_EXT.
			preferred_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_PASS_THROUGH_EXT}, RDC::COLOR_SPACE_REC709_LINEAR});

			// SRGB_NONLINEAR_KHR is required for some NVIDIA drivers that support HDR output but do
			// not support PASS_THROUGH_EXT.
			preferred_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}, RDC::COLOR_SPACE_REC709_LINEAR});
		}
		else if (colorspace_supported) {
			preferred_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT}, RDC::COLOR_SPACE_REC709_LINEAR});
		}
	}

	// Some drivers may use wp-color-management even when performing SDR.
	// https://github.com/godotengine/godot/pull/102987#discussion_r2913373482
	if (context_driver->is_colorspace_externally_managed()) {
		preferred_formats.push_back({{VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_PASS_THROUGH_EXT}, RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB});
		preferred_formats.push_back({{VK_FORMAT_R8G8B8A8_UNORM, VK_COLOR_SPACE_PASS_THROUGH_EXT}, RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB});
	}

	// These formats are always considered for SDR.
	preferred_formats.push_back({{VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}, RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB});
	preferred_formats.push_back({{VK_FORMAT_R8G8B8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}, RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB});

	bool found = false;
	for (const FormatCandidate& candidate : preferred_formats) {
		for (uint32_t i = 0; i < format_count; i++) {
			if (formats[i].format == candidate.first.first &&
				formats[i].colorSpace == candidate.first.second) {
				r_format = formats[i].format;
				r_color_space = formats[i].colorSpace;
				r_rdd_color_space = candidate.second;
				found = true;
				break;
			}
		}

		if (found) {
			break;
		}
	}

	// Warnings for when HDR capabilities are requested but not found.
	if (hdr_output_requested) {
		if (!colorspace_supported && !context_driver->is_colorspace_externally_managed()) {
			WARN_PRINT("HDR output requested but the vulkan driver does not support "
					   "VK_EXT_swapchain_colorspace, falling back to SDR.");
		}

		if (r_rdd_color_space == RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB) {
			WARN_PRINT("HDR output requested but no HDR compatible format was found, falling back "
					   "to SDR.");
		}
	}

	return found;
}

void RenderingDeviceDriverVulkan::_swap_chain_release(SwapChain* swap_chain)
{
	// Destroy views and framebuffers associated to the swapchain's images.
	for (FramebufferID framebuffer : swap_chain->framebuffers) {
		framebuffer_free(framebuffer);
	}

	for (VkImageView view : swap_chain->image_views) {
		vkDestroyImageView(
			vk_device, view, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW));
	}

	swap_chain->image_index = UINT_MAX;
	swap_chain->images.clear();
	swap_chain->image_views.clear();
	swap_chain->framebuffers.clear();

	if (swap_chain->vk_swapchain != VK_NULL_HANDLE) {
#if defined(SWAPPY_FRAME_PACING_ENABLED)
		if (swappy_frame_pacer_enable) {
			// Swappy has a bug where the ANativeWindow will be leaked if we call
			// SwappyVk_destroySwapchain, so we must release it by hand.
			SwappyVk_setWindow(vk_device, swap_chain->vk_swapchain, nullptr);
			SwappyVk_destroySwapchain(vk_device, swap_chain->vk_swapchain);
		}
#endif
		device_functions_DestroySwapchainKHR(vk_device, swap_chain->vk_swapchain,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SWAPCHAIN_KHR));
		swap_chain->vk_swapchain = VK_NULL_HANDLE;
	}

	if (swap_chain->render_pass.id != 0) {
		render_pass_free(swap_chain->render_pass);
		swap_chain->render_pass = RenderPassID();
	}

	for (uint32_t i = 0; i < swap_chain->command_queues_acquired.size(); i++) {
		_recreate_image_semaphore(swap_chain->command_queues_acquired[i],
			swap_chain->command_queues_acquired_semaphores[i], false);
	}

	swap_chain->command_queues_acquired.clear();
	swap_chain->command_queues_acquired_semaphores.clear();

	for (VkSemaphore semaphore : swap_chain->present_semaphores) {
		vkDestroySemaphore(
			vk_device, semaphore, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE));
	}

	swap_chain->present_semaphores.clear();
}

RenderingDeviceDriver::SwapChainID RenderingDeviceDriverVulkan::swap_chain_create(
	RenderingContextDriver::SurfaceID p_surface)
{
	DEV_ASSERT(p_surface != 0);

	// Create an empty swap chain until it is resized.
	SwapChain* swap_chain = memnew(SwapChain);
	swap_chain->surface = p_surface;
	return SwapChainID(swap_chain);
}

RDD::CommandQueueFamilyID RenderingDeviceDriverVulkan::command_queue_family_get(
		uint32_t p_cmd_queue_family_bits,
		RenderingContextDriver::SurfaceID p_surface)
{
	VkQueueFlags required_flags = 0;
	if (p_cmd_queue_family_bits & RDD::COMMAND_QUEUE_FAMILY_GRAPHICS_BIT) {
		required_flags = Utils::set_flag(required_flags, VK_QUEUE_GRAPHICS_BIT);
	}
	if (p_cmd_queue_family_bits & RDD::COMMAND_QUEUE_FAMILY_COMPUTE_BIT) {
		required_flags = Utils::set_flag(required_flags, VK_QUEUE_COMPUTE_BIT);
	}
	if (p_cmd_queue_family_bits & RDD::COMMAND_QUEUE_FAMILY_TRANSFER_BIT) {
		required_flags = Utils::set_flag(required_flags, VK_QUEUE_TRANSFER_BIT);
	}

	uint32_t picked_family_index = UINT_MAX;
	uint32_t picked_queue_flags_count = UINT_MAX;

	for (uint32_t i = 0; i < queue_family_properties.size(); i++) {
		if (queue_families[i].is_empty()) {
			// Ignore empty queue families.
			continue;
		}

		// Ensure the queue family supports every required functional capability.
		if ((queue_family_properties[i].queueFlags & required_flags) != required_flags) {
			continue;
		}

		// Present is not an explicit bitflag in VkQueueFlags; it must be queried against the surface.
		if (p_surface != 0 &&
				!context_driver->queue_family_supports_present(physical_device, i, p_surface)) {
			continue;
		}

		// Count the set bits to prefer dedicated queues with the least extraneous functionality.
		uint32_t queue_flags_count = 0;
		for (uint32_t j = 0; j < 32; j++) {
			if (queue_family_properties[i].queueFlags & (1u << j)) {
				queue_flags_count++;
			}
		}

		if (queue_flags_count < picked_queue_flags_count) {
			picked_family_index = i;
			picked_queue_flags_count = queue_flags_count;
		}
	}

	if (picked_family_index >= queue_family_properties.size()) {
		return CommandQueueFamilyID();
	}

	// 0 represents an invalid ID; offset by 1.
	return CommandQueueFamilyID(picked_family_index + 1);
}

Error RenderingDeviceDriverVulkan::swap_chain_resize(
	CommandQueueID p_cmd_queue, SwapChainID p_swap_chain, uint32_t p_desired_framebuffer_count)
{
	DEV_ASSERT(p_cmd_queue.id != 0);
	DEV_ASSERT(p_swap_chain.id != 0);

	CommandQueue* command_queue = (CommandQueue*)(p_cmd_queue.id);
	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);

	// Release all current contents of the swap chain.
	_swap_chain_release(swap_chain);

	// Validate if the command queue being used supports creating the swap chain for this surface.
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (!context_driver->queue_family_supports_present(
			physical_device, std::get<6>(*command_queue), swap_chain->surface)) {
		ERR_FAIL_V_MSG(ERR_CANT_CREATE, "Surface is not supported by device. Did the GPU go "
										"offline? Was the window created on another monitor? Check"
										"previous errors and try launching with --gpu-validation.");
	}

	// Retrieve the surface's capabilities.
	RenderingContextDriverVulkan::Surface* surface =
		(RenderingContextDriverVulkan::Surface*)(swap_chain->surface);
	VkSurfaceCapabilitiesKHR surface_capabilities = {};
	VkResult err = functions.GetPhysicalDeviceSurfaceCapabilitiesKHR(
		physical_device, std::get<0>(*surface), &surface_capabilities);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan surface capabilities (VkResult error %d).", err));

	// No swapchain yet, this is the first time we're creating it.
	if (!swap_chain->vk_swapchain) {
		if (surface_capabilities.currentExtent.width == 0xFFFFFFFF) {
			// The current extent is currently undefined, so the current surface width and height
			// will be clamped to the surface's capabilities. We make sure to overwrite
			// surface_capabilities.currentExtent.width so that the same check further below does
			// not set extent.width = CLAMP( std::get<1>(*surface), ... ) on the first run of this
			// function, because that'd be potentially unswapped.
			surface_capabilities.currentExtent.width =
				CLAMP(std::get<1>(*surface), surface_capabilities.minImageExtent.width,
					surface_capabilities.maxImageExtent.width);
			surface_capabilities.currentExtent.height =
				CLAMP(std::get<2>(*surface), surface_capabilities.minImageExtent.height,
					surface_capabilities.maxImageExtent.height);
		}

		// We must SWAP() only once otherwise we'll keep ping-ponging between
		// the right and wrong resolutions after multiple calls to swap_chain_resize().
		if (surface_capabilities.currentTransform & VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR ||
			surface_capabilities.currentTransform & VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR) {
			// Swap to get identity width and height.
			SWAP(surface_capabilities.currentExtent.width,
				surface_capabilities.currentExtent.height);
		}
	}

	VkExtent2D extent;
	if (surface_capabilities.currentExtent.width == 0xFFFFFFFF) {
		// The current extent is currently undefined, so the current surface width and height will
		// be clamped to the surface's capabilities. We can only be here on the second call to
		// swap_chain_resize(), by which time std::get<1>(*surface) & std::get<2>(*surface) should already be
		// swapped if needed.
		extent.width = CLAMP(std::get<1>(*surface), surface_capabilities.minImageExtent.width,
			surface_capabilities.maxImageExtent.width);
		extent.height = CLAMP(std::get<2>(*surface), surface_capabilities.minImageExtent.height,
			surface_capabilities.maxImageExtent.height);
	}
	else {
		// Grab the dimensions from the current extent.
		extent = surface_capabilities.currentExtent;
		std::get<1>(*surface) = extent.width;
		std::get<2>(*surface) = extent.height;
	}

	if (std::get<1>(*surface) == 0 || std::get<2>(*surface) == 0) {
		// The surface doesn't have valid dimensions, so we can't create a swap chain.
		return ERR_SKIP;
	}

	// Find what present modes are supported.
	TightLocalVector<VkPresentModeKHR> present_modes;
	uint32_t present_modes_count = 0;
	err = functions.GetPhysicalDeviceSurfacePresentModesKHR(
		physical_device, std::get<0>(*surface), &present_modes_count, nullptr);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan surface present modes (VkResult error %d).", err));

	present_modes.resize(present_modes_count);
	err = functions.GetPhysicalDeviceSurfacePresentModesKHR(
		physical_device, std::get<0>(*surface), &present_modes_count, present_modes.ptr());
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan surface present modes (VkResult error %d).", err));

	// Choose the present mode based on the display server setting.
	VkPresentModeKHR present_mode = VkPresentModeKHR::VK_PRESENT_MODE_FIFO_KHR;
	String present_mode_name = "Enabled";
	switch (std::get<3>(*surface)) {
	case DisplayServerEnums::VSYNC_MAILBOX:
		present_mode = VK_PRESENT_MODE_MAILBOX_KHR;
		present_mode_name = "Mailbox";
		break;
	case DisplayServerEnums::VSYNC_ADAPTIVE:
		present_mode = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
		present_mode_name = "Adaptive";
		break;
	case DisplayServerEnums::VSYNC_ENABLED:
		present_mode = VK_PRESENT_MODE_FIFO_KHR;
		present_mode_name = "Enabled";
		break;
	case DisplayServerEnums::VSYNC_DISABLED:
		present_mode = VK_PRESENT_MODE_IMMEDIATE_KHR;
		present_mode_name = "Disabled";
		break;
	}

	bool present_mode_available = present_modes.has(present_mode);
	if (!present_mode_available) {
		// Present mode is not available, fall back to FIFO which is guaranteed to be supported.
		WARN_PRINT(vformat(
			"The requested V-Sync mode %s is not available. Falling back to V-Sync mode Enabled.",
			present_mode_name));
		std::get<3>(*surface) = DisplayServerEnums::VSYNC_ENABLED;
		present_mode = VkPresentModeKHR::VK_PRESENT_MODE_FIFO_KHR;
	}

	// Clamp the desired image count to the surface's capabilities.
	uint32_t desired_swapchain_images =
		MAX(p_desired_framebuffer_count, surface_capabilities.minImageCount);
	if (surface_capabilities.maxImageCount > 0) {
		// Only clamp to the max image count if it's defined. A max image count of 0 means there's
		// no upper limit to the amount of images.
		desired_swapchain_images =
			MIN(desired_swapchain_images, surface_capabilities.maxImageCount);
	}

	// Refer to the comment in command_queue_present() for more details.
	VkSurfaceTransformFlagBitsKHR surface_transform_bits = surface_capabilities.currentTransform;

	VkCompositeAlphaFlagBitsKHR composite_alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	if (OS::is_layered_allowed() ||
		!(surface_capabilities.supportedCompositeAlpha & composite_alpha)) {
		// Find a supported composite alpha mode - one of these is guaranteed to be set.
		VkCompositeAlphaFlagBitsKHR composite_alpha_flags[4] = {
			VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
			VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR};

		for (uint32_t i = 0; i < ARRAY_SIZE(composite_alpha_flags); i++) {
			if (surface_capabilities.supportedCompositeAlpha & composite_alpha_flags[i]) {
				composite_alpha = composite_alpha_flags[i];
				break;
			}
		}
		has_comp_alpha[(uint64_t)p_cmd_queue.id] =
			(composite_alpha != VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR);
	}

	// Determine the format and color space for the swap chain.
	VkFormat format = VK_FORMAT_UNDEFINED;
	VkColorSpaceKHR color_space = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
	RDC::ColorSpace rdc_color_space = RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB;
	if (!_determine_swap_chain_format(swap_chain->surface, format, color_space, rdc_color_space)) {
		ERR_FAIL_V_MSG(ERR_CANT_CREATE, "Vulkan surface did not return any valid formats.");
	}
	else {
		swap_chain->format = format;
		swap_chain->color_space = color_space;
		swap_chain->rdd_color_space = rdc_color_space;
	}

	VkSwapchainCreateInfoKHR swap_create_info = {};
	swap_create_info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	swap_create_info.surface = std::get<0>(*surface);
	swap_create_info.minImageCount = desired_swapchain_images;
	swap_create_info.imageFormat = swap_chain->format;
	swap_create_info.imageColorSpace = swap_chain->color_space;
	swap_create_info.imageExtent = extent;
	swap_create_info.imageArrayLayers = 1;
	swap_create_info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	swap_create_info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	swap_create_info.preTransform = surface_transform_bits;
	switch (swap_create_info.preTransform) {
	case VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR:
		swap_chain->pre_transform_rotation_degrees = 0;
		break;
	case VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR:
		swap_chain->pre_transform_rotation_degrees = 90;
		break;
	case VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR:
		swap_chain->pre_transform_rotation_degrees = 180;
		break;
	case VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR:
		swap_chain->pre_transform_rotation_degrees = 270;
		break;
	default:
		WARN_PRINT("Unexpected swap_create_info.preTransform = " +
				   itos(swap_create_info.preTransform) + ".");
		swap_chain->pre_transform_rotation_degrees = 0;
		break;
	}
	swap_create_info.compositeAlpha = composite_alpha;
	swap_create_info.presentMode = present_mode;
	swap_create_info.clipped = true;
	err = device_functions_CreateSwapchainKHR(vk_device, &swap_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SWAPCHAIN_KHR), &swap_chain->vk_swapchain);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't create Vulkan swapchain (VkResult error %d).", err));

#if defined(SWAPPY_FRAME_PACING_ENABLED)
	if (swappy_frame_pacer_enable) {
		SwappyVk_initAndGetRefreshCycleDuration(get_jni_env(),
			OS_Android::get_godot_java()->get_activity(),
			physical_device, vk_device, swap_chain->vk_swapchain, &swap_chain->refresh_duration);
		SwappyVk_setWindow(vk_device, swap_chain->vk_swapchain,
			OS_Android::get_native_window());
		SwappyVk_setSwapIntervalNS(
			vk_device, swap_chain->vk_swapchain, swap_chain->refresh_duration);

		enum SwappyModes
		{
			PIPELINE_FORCED_ON,
			AUTO_FPS_PIPELINE_FORCED_ON,
			AUTO_FPS_AUTO_PIPELINE,
		};

		switch (swappy_mode) {
		case PIPELINE_FORCED_ON:
			SwappyVk_setAutoSwapInterval(true);
			SwappyVk_setAutoPipelineMode(true);
			break;
		case AUTO_FPS_PIPELINE_FORCED_ON:
			SwappyVk_setAutoSwapInterval(true);
			SwappyVk_setAutoPipelineMode(false);
			break;
		case AUTO_FPS_AUTO_PIPELINE:
			SwappyVk_setAutoSwapInterval(false);
			SwappyVk_setAutoPipelineMode(false);
			break;
		}
	}
#endif

	uint32_t image_count = 0;
	err = device_functions_GetSwapchainImagesKHR(
		vk_device, swap_chain->vk_swapchain, &image_count, nullptr);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan swapchain images (VkResult error %d).", err));

	swap_chain->images.resize(image_count);
	err = device_functions_GetSwapchainImagesKHR(
		vk_device, swap_chain->vk_swapchain, &image_count, swap_chain->images.ptr());
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan swapchain images (VkResult error %d).", err));

	VkImageViewCreateInfo view_create_info = {};
	view_create_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	view_create_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
	view_create_info.format = swap_chain->format;
	view_create_info.components.r = VK_COMPONENT_SWIZZLE_R;
	view_create_info.components.g = VK_COMPONENT_SWIZZLE_G;
	view_create_info.components.b = VK_COMPONENT_SWIZZLE_B;
	view_create_info.components.a = VK_COMPONENT_SWIZZLE_A;
	view_create_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	view_create_info.subresourceRange.levelCount = 1;
	view_create_info.subresourceRange.layerCount = 1;

	swap_chain->image_views.reserve(image_count);

	VkImageView image_view;
	for (uint32_t i = 0; i < image_count; i++) {
		view_create_info.image = swap_chain->images[i];
		err = vkCreateImageView(vk_device, &view_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW), &image_view);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
			vformat(
				"Couldn't create Vulkan image view for swapchain image (VkResult error %d).", err));

		swap_chain->image_views.push_back(image_view);
	}

	swap_chain->framebuffers.reserve(image_count);

	// Create the render pass for the chosen format.
	VkAttachmentDescription2KHR attachment = {};
	attachment.sType = VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2_KHR;
	attachment.format = format;
	attachment.samples = VK_SAMPLE_COUNT_1_BIT;
	attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

	VkAttachmentReference2KHR color_reference = {};
	color_reference.sType = VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2_KHR;
	color_reference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

	VkSubpassDescription2KHR subpass = {};
	subpass.sType = VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2_KHR;
	subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subpass.colorAttachmentCount = 1;
	subpass.pColorAttachments = &color_reference;

	VkRenderPassCreateInfo2KHR pass_info = {};
	pass_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2_KHR;
	pass_info.attachmentCount = 1;
	pass_info.pAttachments = &attachment;
	pass_info.subpassCount = 1;
	pass_info.pSubpasses = &subpass;

	VkRenderPass vk_render_pass = VK_NULL_HANDLE;
	err = _create_render_pass(vk_device, &pass_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_RENDER_PASS), &vk_render_pass);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't create Vulkan render pass for swapchain (VkResult error %d).", err));

	RenderPassInfo* render_pass_info =
		VersatileResource::allocate<RenderPassInfo>(resources_allocator);
	render_pass_info->first = vk_render_pass;
	render_pass_info->second = false;

	DEV_ASSERT(swap_chain->render_pass.id == 0);
	swap_chain->render_pass = RenderPassID(render_pass_info);

	VkFramebufferCreateInfo fb_create_info = {};
	fb_create_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
	fb_create_info.renderPass = vk_render_pass;
	fb_create_info.attachmentCount = 1;
	fb_create_info.width = std::get<1>(*surface);
	fb_create_info.height = std::get<2>(*surface);
	fb_create_info.layers = 1;

	VkFramebuffer vk_framebuffer;
	for (uint32_t i = 0; i < image_count; i++) {
		fb_create_info.pAttachments = &swap_chain->image_views[i];
		err = vkCreateFramebuffer(vk_device, &fb_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_FRAMEBUFFER), &vk_framebuffer);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
			vformat("Couldn't create Vulkan framebuffer for swapchain image (VkResult error %d).",
				err));

		Framebuffer* framebuffer = memnew(Framebuffer);
		framebuffer->first.first = vk_framebuffer;
		framebuffer->second.first = swap_chain->images[i];
		framebuffer->second.second.first = view_create_info.subresourceRange;
		swap_chain->framebuffers.push_back(RDD::FramebufferID(framebuffer));
	}

	VkSemaphore vk_semaphore = VK_NULL_HANDLE;
	for (uint32_t i = 0; i < image_count; i++) {
		VkSemaphoreCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

		err = vkCreateSemaphore(vk_device, &create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE), &vk_semaphore);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FAILED,
			vformat(
				"Couldn't create Vulkan semaphore for swapchain image (VkResult error %d).", err));

		swap_chain->present_semaphores.push_back(vk_semaphore);
	}

	// Once everything's been created correctly, indicate the surface no longer needs to be resized.
	context_driver->surface_set_needs_resize(swap_chain->surface, false);

	return OK;
}

RDD::FramebufferID RenderingDeviceDriverVulkan::swap_chain_acquire_framebuffer(
	CommandQueueID p_cmd_queue, SwapChainID p_swap_chain, bool& r_resize_required)
{
	DEV_ASSERT(p_cmd_queue);
	DEV_ASSERT(p_swap_chain);

	CommandQueue* command_queue = (CommandQueue*)(p_cmd_queue.id);
	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	if ((swap_chain->vk_swapchain == VK_NULL_HANDLE) ||
		context_driver->surface_get_needs_resize(swap_chain->surface)) {
		// The surface does not have a valid swap chain or it indicates it requires a resize.
		r_resize_required = true;
		return FramebufferID();
	}

	VkResult err;
	VkSemaphore semaphore = VK_NULL_HANDLE;
	uint32_t semaphore_index = 0;
	if (std::get<4>(*command_queue).is_empty()) {
		// Add a new semaphore if none are free.
		VkSemaphoreCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
		err = vkCreateSemaphore(vk_device, &create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE), &semaphore);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FramebufferID(),
			vformat("Couldn't create Vulkan semaphore for acquiring swapchain image (VkResult "
					"error %d).",
				err));

		semaphore_index = std::get<0>(*command_queue).size();
		std::get<0>(*command_queue).push_back(semaphore);
		std::get<1>(*command_queue).push_back(swap_chain);
	}
	else {
		// Pick a free semaphore.
		uint32_t free_index = std::get<4>(*command_queue).size() - 1;
		semaphore_index = std::get<4>(*command_queue)[free_index];
		std::get<1>(*command_queue)[semaphore_index] = swap_chain;
		std::get<4>(*command_queue).remove_at(free_index);
		semaphore = std::get<0>(*command_queue)[semaphore_index];
	}

	// Store in the swap chain the acquired semaphore.
	swap_chain->command_queues_acquired.push_back(command_queue);
	swap_chain->command_queues_acquired_semaphores.push_back(semaphore_index);

	err = device_functions_AcquireNextImageKHR(vk_device, swap_chain->vk_swapchain, UINT64_MAX,
		semaphore, VK_NULL_HANDLE, &swap_chain->image_index);
	if (err == VK_ERROR_OUT_OF_DATE_KHR) {
		// Out of date leaves the semaphore in a signaled state that will never finish, so it's
		// necessary to recreate it.
		bool semaphore_recreated = _recreate_image_semaphore(command_queue, semaphore_index, true);
		ERR_FAIL_COND_V_MSG(!semaphore_recreated, FramebufferID(),
			"Couldn't recreate Vulkan semaphore after swapchain becoming out of date.");

		// Swap chain is out of date and must be recreated.
		r_resize_required = true;
		return FramebufferID();
	}
	else if (err != VK_SUCCESS && err != VK_SUBOPTIMAL_KHR) {
		// Swap chain failed to present but the reason is unknown.
		// Refer to the comment in command_queue_present() as to why VK_SUBOPTIMAL_KHR is handled
		// the same as VK_SUCCESS.
		return FramebufferID();
	}

	// Indicate the command queue should wait on these semaphores on the next submission and that it
	// should indicate they're free again on the next fence.
	std::get<2>(*command_queue).push_back(semaphore_index);
	std::get<3>(*command_queue).push_back(semaphore_index);

	// Return the corresponding framebuffer to the new current image.
	FramebufferID framebuffer_id = swap_chain->framebuffers[swap_chain->image_index];
	Framebuffer* framebuffer = (Framebuffer*)(framebuffer_id.id);
	framebuffer->second.second.second = true;
	return framebuffer_id;
}

RDD::RenderPassID RenderingDeviceDriverVulkan::swap_chain_get_render_pass(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	return swap_chain->render_pass;
}

int RenderingDeviceDriverVulkan::swap_chain_get_pre_rotation_degrees(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	return swap_chain->pre_transform_rotation_degrees;
}

RDC::DataFormat RenderingDeviceDriverVulkan::swap_chain_get_format(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	switch (swap_chain->format) {
	case VK_FORMAT_B8G8R8A8_UNORM:
		return RDC::DATA_FORMAT_B8G8R8A8_UNORM;
	case VK_FORMAT_R8G8B8A8_UNORM:
		return RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	case VK_FORMAT_R16G16B16A16_SFLOAT:
		return RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
	default:
		DEV_ASSERT(false && "Unknown swap chain format.");
		return RDC::DATA_FORMAT_MAX;
	}
}

RDC::ColorSpace RenderingDeviceDriverVulkan::swap_chain_get_color_space(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	return swap_chain->rdd_color_space;
}

bool RenderingDeviceDriverVulkan::swap_chain_get_hdr_output_supported(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	RenderingContextDriverVulkan::Surface* surface =
		(RenderingContextDriverVulkan::Surface*)(swap_chain->surface);
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();

	// Retrieve the formats supported by the surface.
	uint32_t format_count = 0;
	TightLocalVector<VkSurfaceFormatKHR> formats;
	while (true) {
		VkResult err = functions.GetPhysicalDeviceSurfaceFormatsKHR(
			physical_device, std::get<0>(*surface), &format_count, nullptr);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, false,
			vformat("Couldn't retrieve Vulkan surface formats (VkResult error %d).", err));

		formats.resize(format_count);
		err = functions.GetPhysicalDeviceSurfaceFormatsKHR(
			physical_device, std::get<0>(*surface), &format_count, formats.ptr());
		if (err == VK_SUCCESS) {
			break;
		}

		ERR_FAIL_COND_V_MSG(err != VK_INCOMPLETE, false,
			vformat("Couldn't retrieve Vulkan surface formats (VkResult error %d).", err));
	}
	formats.resize(format_count);

	// If the format list includes just one entry of VK_FORMAT_UNDEFINED, the surface has no
	// preferred format. Just to be safe, we assume this means HDR will not be supported.
	if (format_count == 1 && formats[0].format == VK_FORMAT_UNDEFINED) {
		return false;
	}

	bool colorspace_supported = context_driver->is_colorspace_supported();

	// Determine which formats to prefer based on the requested capabilities.
	// Our preferred HDR format is 16-bit float + extended linear.
	FixedVector<FormatCandidate, 2> hdr_formats;
	if (context_driver->is_colorspace_externally_managed()) {
		// When the colorspace is managed externally to the driver we need to disable its color
		// management. The colorspace which disables color management is
		// VK_COLOR_SPACE_PASS_THROUGH_EXT.
		hdr_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_PASS_THROUGH_EXT}, RDC::COLOR_SPACE_REC709_LINEAR});

		// SRGB_NONLINEAR_KHR is required for some NVIDIA drivers that support HDR output but do not
		// support PASS_THROUGH_EXT.
		hdr_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}, RDC::COLOR_SPACE_REC709_LINEAR});
	}
	else if (colorspace_supported) {
		hdr_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT}, RDC::COLOR_SPACE_REC709_LINEAR});
	}
	else {
		return false;
	}

	for (const FormatCandidate& candidate : hdr_formats) {
		for (uint32_t i = 0; i < format_count; i++) {
			if (formats[i].format == candidate.first.first &&
				formats[i].colorSpace == candidate.first.second) {
				return true;
			}
		}
	}

	return false;
}

void RenderingDeviceDriverVulkan::swap_chain_set_max_fps(SwapChainID p_swap_chain, int p_max_fps)
{
	DEV_ASSERT(p_swap_chain.id != 0);

#ifdef SWAPPY_FRAME_PACING_ENABLED
	if (!swappy_frame_pacer_enable) {
		return;
	}

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	if (swap_chain->vk_swapchain != VK_NULL_HANDLE) {
		const uint64_t max_time =
			p_max_fps > 0 ? uint64_t((1000.0 * 1000.0 * 1000.0) / p_max_fps) : 0;
		SwappyVk_setSwapIntervalNS(
			vk_device, swap_chain->vk_swapchain, MAX(swap_chain->refresh_duration, max_time));
	}
#endif
}

void RenderingDeviceDriverVulkan::swap_chain_free(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	_swap_chain_release(swap_chain);

	memdelete(swap_chain);
}

RDD::FramebufferID RenderingDeviceDriverVulkan::framebuffer_create(RenderPassID p_render_pass,
	VectorView<TextureID> p_attachments, uint32_t p_width, uint32_t p_height)
{
	RenderPassInfo* render_pass = (RenderPassInfo*)(p_render_pass.id);

	uint32_t fragment_density_map_offsets_layers = 0;
	VkImageView* vk_img_views = ALLOCA_ARRAY(VkImageView, p_attachments.size());
	for (uint32_t i = 0; i < p_attachments.size(); i++) {
		const TextureInfo* texture = (const TextureInfo*)p_attachments[i].id;
		vk_img_views[i] = texture->vk_view;
	}

	VkFramebufferCreateInfo framebuffer_create_info = {};
	framebuffer_create_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
	framebuffer_create_info.renderPass = render_pass->first;
	framebuffer_create_info.attachmentCount = p_attachments.size();
	framebuffer_create_info.pAttachments = vk_img_views;
	framebuffer_create_info.width = p_width;
	framebuffer_create_info.height = p_height;
	framebuffer_create_info.layers = 1;

	VkFramebuffer vk_framebuffer = VK_NULL_HANDLE;
	VkResult err = vkCreateFramebuffer(vk_device, &framebuffer_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_FRAMEBUFFER), &vk_framebuffer);
	ERR_FAIL_COND_V_MSG(err, FramebufferID(),
		vformat("Couldn't create Vulkan framebuffer (VkResult error %d).", err));

#if PRINT_NATIVE_COMMANDS
	print_line(vformat("vkCreateFramebuffer 0x%uX with %d attachments", uint64_t(vk_framebuffer),
		p_attachments.size()));
	for (uint32_t i = 0; i < p_attachments.size(); i++) {
		const TextureInfo* attachment_info = (const TextureInfo*)p_attachments[i].id;
		print_line(vformat("  Attachment #%d: IMAGE 0x%uX VIEW 0x%uX", i,
			uint64_t(attachment_info->vk_view_create_info.image),
			uint64_t(attachment_info->vk_view)));
	}
#endif

	Framebuffer* framebuffer = memnew(Framebuffer);
	framebuffer->first.first = vk_framebuffer;
	framebuffer->first.second = fragment_density_map_offsets_layers;
	return FramebufferID(framebuffer);
}

void RenderingDeviceDriverVulkan::framebuffer_free(FramebufferID p_framebuffer)
{
	Framebuffer* framebuffer = (Framebuffer*)(p_framebuffer.id);
	vkDestroyFramebuffer(vk_device, framebuffer->first.first,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_FRAMEBUFFER));
	memdelete(framebuffer);
}

static VkShaderStageFlagBits RD_STAGE_TO_VK_SHADER_STAGE_BITS[RDC::SHADER_STAGE_MAX] = {
	VK_SHADER_STAGE_VERTEX_BIT,
	VK_SHADER_STAGE_FRAGMENT_BIT,
	VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT,
	VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT,
	VK_SHADER_STAGE_COMPUTE_BIT,
	VK_SHADER_STAGE_RAYGEN_BIT_KHR,
	VK_SHADER_STAGE_ANY_HIT_BIT_KHR,
	VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR,
	VK_SHADER_STAGE_MISS_BIT_KHR,
	VK_SHADER_STAGE_INTERSECTION_BIT_KHR,
};

RDD::ShaderID RenderingDeviceDriverVulkan::shader_create_from_container(
	const Ref<RenderingShaderContainer>& p_shader_container,
	const Vector<ImmutableSampler>& p_immutable_samplers)
{
	RDC::ShaderReflection shader_refl = p_shader_container->get_shader_reflection();
	ShaderInfo shader_info;
	std::get<0>(shader_info) = p_shader_container->shader_name.get_data();

	for (uint32_t i = 0; i < RDC::SHADER_STAGE_MAX; i++) {
		if ((shader_refl.push_constant_stages & ((RDC::ShaderStage)(1 << i))) != 0) {
			std::get<1>(shader_info) = Utils::set_flag(std::get<1>(shader_info), RD_STAGE_TO_VK_SHADER_STAGE_BITS[i]);
		}
	}

	// Set bindings.
	Vector<Vector<VkDescriptorSetLayoutBinding>> vk_set_bindings;
	vk_set_bindings.resize(shader_refl.uniform_sets.size());
	for (uint32_t i = 0; i < shader_refl.uniform_sets.size(); i++) {
		for (uint32_t j = 0; j < shader_refl.uniform_sets[i].size(); j++) {
			const RDC::ShaderUniform& uniform = shader_refl.uniform_sets[i][j];
			VkDescriptorSetLayoutBinding layout_binding = {};
			layout_binding.binding = uniform.binding;
			layout_binding.descriptorCount = 1;
			for (uint32_t k = 0; k < RDC::SHADER_STAGE_MAX; k++) {
				if ((uniform.stages & (RDC::ShaderStage(1U << k))) != 0) {
					layout_binding.stageFlags = Utils::set_flag(layout_binding.stageFlags, RD_STAGE_TO_VK_SHADER_STAGE_BITS[k]);
				}
			}

			switch (uniform.type) {
			case RDC::UNIFORM_TYPE_SAMPLER: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
				layout_binding.descriptorCount = uniform.length;
				// Immutable samplers: here they get set in the layoutbinding, given that they will
				// not be changed later.
				int immutable_bind_index = -1;
				if (immutable_samplers_enabled && p_immutable_samplers.size() > 0) {
					for (int k = 0; k < p_immutable_samplers.size(); k++) {
						if (p_immutable_samplers[k].first.second == layout_binding.binding) {
							immutable_bind_index = k;
							break;
						}
					}
					if (immutable_bind_index >= 0) {
						layout_binding.pImmutableSamplers =
							(VkSampler*)&p_immutable_samplers[immutable_bind_index].second[0].id;
					}
				}
			} break;
			case RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				layout_binding.descriptorCount = uniform.length;
			} break;
			case RDC::UNIFORM_TYPE_TEXTURE: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
				layout_binding.descriptorCount = uniform.length;
			} break;
			case RDC::UNIFORM_TYPE_IMAGE: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
				layout_binding.descriptorCount = uniform.length;
			} break;
			case RDC::UNIFORM_TYPE_TEXTURE_BUFFER: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
				layout_binding.descriptorCount = uniform.length;
			} break;
			case RDC::UNIFORM_TYPE_IMAGE_BUFFER: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER;
			} break;
			case RDC::UNIFORM_TYPE_UNIFORM_BUFFER: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			} break;
			case RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
			} break;
			case RDC::UNIFORM_TYPE_STORAGE_BUFFER: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			} break;
			case RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
			} break;
			case RDC::UNIFORM_TYPE_INPUT_ATTACHMENT: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
			} break;
			case RDC::UNIFORM_TYPE_ACCELERATION_STRUCTURE: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
			} break;
			default: {
				DEV_ASSERT(false);
			}
			}

			vk_set_bindings.write[i].push_back(layout_binding);
		}
	}

	// Modules.
	VkResult res;
	String error_text;
	Vector<uint8_t> decompressed_code;
	VkShaderModule vk_module;
	PackedByteArray decoded_spirv;
	const bool use_respv =
		(RESPV_ENABLED == 1) && !shader_container_format.get_debug_info_enabled();
	const bool store_respv = use_respv && !shader_refl.specialization_constants.is_empty();
	const int64_t stage_count = shader_refl.stages_vector.size();
	std::get<2>(shader_info).reserve(stage_count);
	std::get<6>(shader_info).reserve(stage_count);

#if RECORD_PIPELINE_STATISTICS
	std::get<5>(shader_info).reserve(stage_count);
#endif

	if (store_respv) {
		std::get<4>(shader_info).reserve(stage_count);
	}

	for (int i = 0; i < stage_count; i++) {
		const RenderingShaderContainer::Shader& shader = p_shader_container->shaders[i];
		bool requires_decompression = (shader.code_decompressed_size > 0);
		if (requires_decompression) {
			decompressed_code.resize(shader.code_decompressed_size);
			bool decompressed = p_shader_container->decompress_code(
				shader.code_compressed_bytes.ptr(), shader.code_compressed_bytes.size(),
				shader.code_compression_flags, decompressed_code.ptrw(), decompressed_code.size());
			if (!decompressed) {
				error_text = vformat("Failed to decompress code on shader stage %s.",
					String(RDC::SHADER_STAGE_NAMES[shader_refl.stages_vector[i]]));
				break;
			}
		}

		const uint8_t* smolv_input =
			requires_decompression ? decompressed_code.ptr() : shader.code_compressed_bytes.ptr();
		uint32_t smolv_input_size =
			requires_decompression ? decompressed_code.size() : shader.code_compressed_bytes.size();
		if (shader.code_compression_flags &
			RenderingShaderContainer::COMPRESSION_FLAG_SMOLV) {
			decoded_spirv.resize(smolv::GetDecodedBufferSize(smolv_input, smolv_input_size));
			if (decoded_spirv.is_empty()) {
				error_text = vformat("Malformed smolv input on shader stage %s.",
					String(RDC::SHADER_STAGE_NAMES[shader_refl.stages_vector[i]]));
				break;
			}

			if (!smolv::Decode(
					smolv_input, smolv_input_size, decoded_spirv.ptrw(), decoded_spirv.size())) {
				error_text = vformat("Malformed smolv input on shader stage %s.",
					String(RDC::SHADER_STAGE_NAMES[shader_refl.stages_vector[i]]));
				break;
			}
		}
		else {
			decoded_spirv.resize(smolv_input_size);
			memcpy(decoded_spirv.ptrw(), smolv_input, decoded_spirv.size());
		}

		std::get<6>(shader_info).push_back(decoded_spirv.size());

		if (use_respv) {
			const bool inline_data =
				store_respv || (RESPV_ONLY_INLINE_SHADERS_WITH_SPEC_CONSTANTS == 0);
			respv::Shader respv_shader(decoded_spirv.ptr(), decoded_spirv.size(), inline_data);
			if (respv_shader.empty()) {
#if RESPV_VERBOSE
				print_line("re-spirv failed to parse the shader, skipping optimization.");
#endif
				if (store_respv) {
					std::get<4>(shader_info).push_back(respv::Shader());
				}
			}
			else if (store_respv) {
				std::get<4>(shader_info).push_back(respv_shader);
			}
			else {
				std::vector<uint8_t> respv_optimized_data;
				if (respv::Optimizer::run(respv_shader, nullptr, 0, respv_optimized_data)) {
#if RESPV_VERBOSE
					print_line(vformat("re-spirv transformed the shader from %d bytes to %d bytes.",
						decoded_spirv.size(), respv_optimized_data.size()));
#endif
					decoded_spirv.resize(respv_optimized_data.size());
					memcpy(decoded_spirv.ptrw(), respv_optimized_data.data(),
						respv_optimized_data.size());
				}
				else {
#if RESPV_VERBOSE
					print_line("re-spirv failed to optimize the shader.");
#endif
				}
			}
		}

#if RECORD_PIPELINE_STATISTICS
		std::get<5>(shader_info).push_back(decoded_spirv);
#endif

		VkShaderModuleCreateInfo shader_module_create_info = {};
		shader_module_create_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
		shader_module_create_info.codeSize = decoded_spirv.size();
		shader_module_create_info.pCode = (const uint32_t*)(decoded_spirv.ptr());

		res = vkCreateShaderModule(vk_device, &shader_module_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SHADER_MODULE), &vk_module);
		if (res != VK_SUCCESS) {
			error_text = vformat("Error (%d) creating module for shader stage %s.", res,
				String(RDC::SHADER_STAGE_NAMES[shader_refl.stages_vector[i]]));
			break;
		}

		VkPipelineShaderStageCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		create_info.stage = RD_STAGE_TO_VK_SHADER_STAGE_BITS[shader_refl.stages_vector[i]];
		create_info.module = vk_module;
		create_info.pName = "main";
		std::get<2>(shader_info).push_back(create_info);
	}

	// Descriptor sets.
	if (error_text.is_empty()) {
		// For Adreno 5XX driver bug.
		VkDescriptorSetLayoutBinding placeholder_binding = {};
		placeholder_binding.binding = 0;
		placeholder_binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		placeholder_binding.descriptorCount = 1;
		placeholder_binding.stageFlags = VK_SHADER_STAGE_ALL;

		for (uint32_t i = 0; i < shader_refl.uniform_sets.size(); i++) {
			// Empty ones are fine if they were not used according to spec (binding count will be
			// 0).
			VkDescriptorSetLayoutCreateInfo layout_create_info = {};
			layout_create_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
			layout_create_info.bindingCount = vk_set_bindings[i].size();
			layout_create_info.pBindings = vk_set_bindings[i].ptr();

			// ...not so fine on Adreno 5XX.
			if (adreno_5xx_empty_descriptor_set_layout_workaround &&
				layout_create_info.bindingCount == 0) {
				layout_create_info.bindingCount = 1;
				layout_create_info.pBindings = &placeholder_binding;
			}

			VkDescriptorSetLayout layout = VK_NULL_HANDLE;
			res = vkCreateDescriptorSetLayout(vk_device, &layout_create_info,
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT), &layout);
			if (res) {
				error_text =
					vformat("Error (%d) creating descriptor set layout for set %d.", res, i);
				break;
			}

			std::get<3>(shader_info).push_back(layout);
		}
	}

	if (error_text.is_empty()) {
		// Pipeline layout.
		VkPipelineLayoutCreateInfo pipeline_layout_create_info = {};
		pipeline_layout_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
		pipeline_layout_create_info.setLayoutCount = std::get<3>(shader_info).size();
		pipeline_layout_create_info.pSetLayouts = std::get<3>(shader_info).ptr();

		if (shader_refl.push_constant_size > 0) {
			VkPushConstantRange* push_constant_range = ALLOCA_SINGLE(VkPushConstantRange);
			*push_constant_range = {};
			push_constant_range->stageFlags = std::get<1>(shader_info);
			push_constant_range->size = shader_refl.push_constant_size;
			pipeline_layout_create_info.pushConstantRangeCount = 1;
			pipeline_layout_create_info.pPushConstantRanges = push_constant_range;
		}

		res = vkCreatePipelineLayout(vk_device, &pipeline_layout_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE_LAYOUT),
			&std::get<7>(shader_info));
		if (res != VK_SUCCESS) {
			error_text =
				vformat("Couldn't create Vulkan pipeline layout (VkResult error %d).", res);
		}
	}

	if (!error_text.is_empty()) {
		// Clean up if failed.
		for (uint32_t i = 0; i < std::get<2>(shader_info).size(); i++) {
			vkDestroyShaderModule(vk_device, std::get<2>(shader_info)[i].module,
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SHADER_MODULE));
		}
		for (uint32_t i = 0; i < std::get<3>(shader_info).size(); i++) {
			vkDestroyDescriptorSetLayout(vk_device, std::get<3>(shader_info)[i],
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT));
		}

		ERR_FAIL_V_MSG(ShaderID(), error_text);
	}

	// Bookkeep.
	ShaderInfo* shader_info_ptr = VersatileResource::allocate<ShaderInfo>(resources_allocator);
	*shader_info_ptr = shader_info;
	return ShaderID(shader_info_ptr);
}

void RenderingDeviceDriverVulkan::shader_free(ShaderID p_shader)
{
	ShaderInfo* shader_info = (ShaderInfo*)p_shader.id;

	for (uint32_t i = 0; i < std::get<3>(*shader_info).size(); i++) {
		vkDestroyDescriptorSetLayout(vk_device, std::get<3>(*shader_info)[i],
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT));
	}

	vkDestroyPipelineLayout(vk_device, std::get<7>(*shader_info),
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE_LAYOUT));

	shader_destroy_modules(p_shader);

	VersatileResource::free(resources_allocator, shader_info);
}

void RenderingDeviceDriverVulkan::shader_destroy_modules(ShaderID p_shader)
{
	ShaderInfo* si = (ShaderInfo*)p_shader.id;

	for (uint32_t i = 0; i < std::get<2>(*si).size(); i++) {
		if (std::get<2>(*si)[i].module) {
			vkDestroyShaderModule(vk_device, std::get<2>(*si)[i].module,
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SHADER_MODULE));
			std::get<2>(*si)[i].module = VK_NULL_HANDLE;
		}
	}
	std::get<2>(*si).clear();
}

VkDescriptorPool RenderingDeviceDriverVulkan::_descriptor_set_pool_create(
	const DescriptorSetPoolKey& p_key, bool p_linear_pool)
{
	// Here comes more vulkan API strangeness.
	VkDescriptorPoolSize* vk_sizes = ALLOCA_ARRAY(VkDescriptorPoolSize, RDC::UNIFORM_TYPE_MAX);
	uint32_t vk_sizes_count = 0;
	{
		VkDescriptorPoolSize* curr_vk_size = vk_sizes;
		if (p_key[RDC::UNIFORM_TYPE_SAMPLER]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_SAMPLER;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_SAMPLER] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			curr_vk_size->descriptorCount = p_key[RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE] *
											max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_TEXTURE]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_TEXTURE] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_IMAGE]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_IMAGE] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_TEXTURE_BUFFER] ||
			p_key[RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE_BUFFER]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
			curr_vk_size->descriptorCount =
				(p_key[RDC::UNIFORM_TYPE_TEXTURE_BUFFER] +
					p_key[RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE_BUFFER]) *
				max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_IMAGE_BUFFER]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_IMAGE_BUFFER] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_UNIFORM_BUFFER]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_UNIFORM_BUFFER] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC] *
				max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_STORAGE_BUFFER]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_STORAGE_BUFFER] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC] *
				max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_INPUT_ATTACHMENT]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_INPUT_ATTACHMENT] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_ACCELERATION_STRUCTURE]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_ACCELERATION_STRUCTURE] *
				max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		DEV_ASSERT(vk_sizes_count <= UNIFORM_TYPE_MAX);
	}

	VkDescriptorPoolCreateInfo descriptor_set_pool_create_info = {};
	descriptor_set_pool_create_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	if (linear_descriptor_pools_enabled && p_linear_pool) {
		descriptor_set_pool_create_info.flags = 0;
	}
	else {
		descriptor_set_pool_create_info.flags =
			VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT; // Can't think how somebody may NOT
															   // need this flag.
	}
	descriptor_set_pool_create_info.maxSets = max_descriptor_sets_per_pool;
	descriptor_set_pool_create_info.poolSizeCount = vk_sizes_count;
	descriptor_set_pool_create_info.pPoolSizes = vk_sizes;
	VkDescriptorPool vk_pool = VK_NULL_HANDLE;
	VkResult res = vkCreateDescriptorPool(vk_device, &descriptor_set_pool_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_POOL), &vk_pool);
	if (res) {
		ERR_FAIL_COND_V_MSG(res, VK_NULL_HANDLE,
			vformat("Couldn't create Vulkan descriptor pool (VkResult error %d).", res));
	}

	return vk_pool;
}

void RenderingDeviceDriverVulkan::_descriptor_set_pool_unreference(
	DescriptorSetPools::Iterator p_pool_sets_it, VkDescriptorPool p_vk_descriptor_pool,
	int p_linear_pool_index)
{
	HashMap<VkDescriptorPool, uint32_t>::Iterator pool_rcs_it =
		p_pool_sets_it->value.find(p_vk_descriptor_pool);
	pool_rcs_it->value--;
	if (pool_rcs_it->value == 0) {
		vkDestroyDescriptorPool(vk_device, p_vk_descriptor_pool,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_POOL));
		p_pool_sets_it->value.erase(p_vk_descriptor_pool);
		if (p_pool_sets_it->value.is_empty()) {
			if (linear_descriptor_pools_enabled && p_linear_pool_index >= 0) {
				linear_descriptor_set_pools[p_linear_pool_index].remove(p_pool_sets_it);
			}
			else {
				descriptor_set_pools.remove(p_pool_sets_it);
			}
		}
	}
}

RDD::UniformSetID RenderingDeviceDriverVulkan::uniform_set_create(
	VectorView<BoundUniform> p_uniforms, ShaderID p_shader, uint32_t p_set_index,
	int p_linear_pool_index)
{
	if (!linear_descriptor_pools_enabled) {
		p_linear_pool_index = -1;
	}
	DescriptorSetPoolKey pool_key = {};

	// We first gather dynamic arrays in a local array because TightLocalVector's
	// growth is not efficient when the number of elements is unknown.
	const BufferInfo* dynamic_buffers[MAX_DYNAMIC_BUFFERS];
	uint32_t num_dynamic_buffers = 0u;

	// Immutable samplers will be skipped so we need to track the number of vk_writes used.
	VkWriteDescriptorSet* vk_writes = ALLOCA_ARRAY(VkWriteDescriptorSet, p_uniforms.size());
	uint32_t writes_amount = 0;
	for (uint32_t i = 0; i < p_uniforms.size(); i++) {
		const BoundUniform& uniform = p_uniforms[i];

		vk_writes[writes_amount] = {};
		vk_writes[writes_amount].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;

		bool add_write = true;
		uint32_t num_descriptors = 1;

		switch (uniform.type) {
		case RDC::UNIFORM_TYPE_SAMPLER: {
			num_descriptors = uniform.ids.size();

			if (uniform.immutable_sampler && immutable_samplers_enabled) {
				add_write = false;
			}
			else {
				VkDescriptorImageInfo* vk_img_infos =
					ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);

				for (uint32_t j = 0; j < num_descriptors; j++) {
					vk_img_infos[j] = {};
					vk_img_infos[j].sampler = (VkSampler)uniform.ids[j].id;
					vk_img_infos[j].imageView = VK_NULL_HANDLE;
					vk_img_infos[j].imageLayout = VK_IMAGE_LAYOUT_UNDEFINED;
				}

				vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
				vk_writes[writes_amount].pImageInfo = vk_img_infos;
			}
		} break;
		case RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE: {
			num_descriptors = uniform.ids.size() / 2;
			VkDescriptorImageInfo* vk_img_infos =
				ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);

			for (uint32_t j = 0; j < num_descriptors; j++) {
#ifdef DEBUG_ENABLED
				if (((const TextureInfo*)uniform.ids[j * 2 + 1].id)->transient) {
					ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT texture must not be used for sampling "
							  "in a shader.");
				}
#endif
				vk_img_infos[j] = {};
				vk_img_infos[j].sampler = (VkSampler)uniform.ids[j * 2 + 0].id;
				vk_img_infos[j].imageView =
					((const TextureInfo*)uniform.ids[j * 2 + 1].id)->vk_view;
				vk_img_infos[j].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			vk_writes[writes_amount].pImageInfo = vk_img_infos;
		} break;
		case RDC::UNIFORM_TYPE_TEXTURE: {
			num_descriptors = uniform.ids.size();
			VkDescriptorImageInfo* vk_img_infos =
				ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);

			for (uint32_t j = 0; j < num_descriptors; j++) {
#ifdef DEBUG_ENABLED
				if (((const TextureInfo*)uniform.ids[j].id)->transient) {
					ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT texture must not be used for sampling "
							  "in a shader.");
				}
#endif
				vk_img_infos[j] = {};
				vk_img_infos[j].imageView = ((const TextureInfo*)uniform.ids[j].id)->vk_view;
				vk_img_infos[j].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
			vk_writes[writes_amount].pImageInfo = vk_img_infos;
		} break;
		case RDC::UNIFORM_TYPE_IMAGE: {
			num_descriptors = uniform.ids.size();
			VkDescriptorImageInfo* vk_img_infos =
				ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);

			for (uint32_t j = 0; j < num_descriptors; j++) {
#ifdef DEBUG_ENABLED
				if (((const TextureInfo*)uniform.ids[j].id)->transient) {
					ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT texture must not be used for sampling "
							  "in a shader.");
				}
#endif
				vk_img_infos[j] = {};
				vk_img_infos[j].imageView = ((const TextureInfo*)uniform.ids[j].id)->vk_view;
				vk_img_infos[j].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
			vk_writes[writes_amount].pImageInfo = vk_img_infos;
		} break;
		case RDC::UNIFORM_TYPE_TEXTURE_BUFFER: {
			num_descriptors = uniform.ids.size();
			VkDescriptorBufferInfo* vk_buf_infos =
				ALLOCA_ARRAY(VkDescriptorBufferInfo, num_descriptors);
			VkBufferView* vk_buf_views = ALLOCA_ARRAY(VkBufferView, num_descriptors);

			for (uint32_t j = 0; j < num_descriptors; j++) {
				const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[j].id;
				vk_buf_infos[j] = {};
				vk_buf_infos[j].buffer = std::get<0>(*buf_info);
				vk_buf_infos[j].range = std::get<3>(*buf_info);

				vk_buf_views[j] = std::get<4>(*buf_info);
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
			vk_writes[writes_amount].pBufferInfo = vk_buf_infos;
			vk_writes[writes_amount].pTexelBufferView = vk_buf_views;
		} break;
		case RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE_BUFFER: {
			num_descriptors = uniform.ids.size() / 2;
			VkDescriptorImageInfo* vk_img_infos =
				ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);
			VkDescriptorBufferInfo* vk_buf_infos =
				ALLOCA_ARRAY(VkDescriptorBufferInfo, num_descriptors);
			VkBufferView* vk_buf_views = ALLOCA_ARRAY(VkBufferView, num_descriptors);

			for (uint32_t j = 0; j < num_descriptors; j++) {
				vk_img_infos[j] = {};
				vk_img_infos[j].sampler = (VkSampler)uniform.ids[j * 2 + 0].id;

				const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[j * 2 + 1].id;
				vk_buf_infos[j] = {};
				vk_buf_infos[j].buffer = std::get<0>(*buf_info);
				vk_buf_infos[j].range = std::get<3>(*buf_info);

				vk_buf_views[j] = std::get<4>(*buf_info);
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
			vk_writes[writes_amount].pImageInfo = vk_img_infos;
			vk_writes[writes_amount].pBufferInfo = vk_buf_infos;
			vk_writes[writes_amount].pTexelBufferView = vk_buf_views;
		} break;
		case RDC::UNIFORM_TYPE_IMAGE_BUFFER: {
			CRASH_NOW_MSG("Unimplemented!"); // TODO.
		} break;
		case RDC::UNIFORM_TYPE_UNIFORM_BUFFER: {
			const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[0].id;
			VkDescriptorBufferInfo* vk_buf_info = ALLOCA_SINGLE(VkDescriptorBufferInfo);
			*vk_buf_info = {};
			vk_buf_info->buffer = std::get<0>(*buf_info);
			vk_buf_info->range = std::get<3>(*buf_info);

			ERR_FAIL_COND_V_MSG(buffer_is_dynamic(*buf_info), UniformSetID(),
				"Sent a buffer with BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT but binding (" +
					itos(uniform.binding) + "), set (" + itos(p_set_index) +
					") is UNIFORM_TYPE_UNIFORM_BUFFER instead of "
					"UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC.");

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			vk_writes[writes_amount].pBufferInfo = vk_buf_info;
		} break;
		case RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC: {
			const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[0].id;
			VkDescriptorBufferInfo* vk_buf_info = ALLOCA_SINGLE(VkDescriptorBufferInfo);
			*vk_buf_info = {};
			vk_buf_info->buffer = std::get<0>(*buf_info);
			vk_buf_info->range = std::get<3>(*buf_info);

			ERR_FAIL_COND_V_MSG(!buffer_is_dynamic(*buf_info), UniformSetID(),
				"Sent a buffer without BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT but binding (" +
					itos(uniform.binding) + "), set (" + itos(p_set_index) +
					") is UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC instead of "
					"UNIFORM_TYPE_UNIFORM_BUFFER.");
			ERR_FAIL_COND_V_MSG(num_dynamic_buffers >= MAX_DYNAMIC_BUFFERS, UniformSetID(),
				"Uniform set exceeded the limit of dynamic/persistent buffers. (" +
					itos(MAX_DYNAMIC_BUFFERS) + ").");

			dynamic_buffers[num_dynamic_buffers++] = buf_info;
			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
			vk_writes[writes_amount].pBufferInfo = vk_buf_info;
		} break;
		case RDC::UNIFORM_TYPE_STORAGE_BUFFER: {
			const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[0].id;
			VkDescriptorBufferInfo* vk_buf_info = ALLOCA_SINGLE(VkDescriptorBufferInfo);
			*vk_buf_info = {};
			vk_buf_info->buffer = std::get<0>(*buf_info);
			vk_buf_info->range = std::get<3>(*buf_info);

			ERR_FAIL_COND_V_MSG(buffer_is_dynamic(*buf_info), UniformSetID(),
				"Sent a buffer with BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT but binding (" +
					itos(uniform.binding) + "), set (" + itos(p_set_index) +
					") is UNIFORM_TYPE_STORAGE_BUFFER instead of "
					"UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC.");

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			vk_writes[writes_amount].pBufferInfo = vk_buf_info;
		} break;
		case RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC: {
			const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[0].id;
			VkDescriptorBufferInfo* vk_buf_info = ALLOCA_SINGLE(VkDescriptorBufferInfo);
			*vk_buf_info = {};
			vk_buf_info->buffer = std::get<0>(*buf_info);
			vk_buf_info->range = std::get<3>(*buf_info);

			ERR_FAIL_COND_V_MSG(!buffer_is_dynamic(*buf_info), UniformSetID(),
				"Sent a buffer without BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT but binding (" +
					itos(uniform.binding) + "), set (" + itos(p_set_index) +
					") is UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC instead of "
					"UNIFORM_TYPE_STORAGE_BUFFER.");
			ERR_FAIL_COND_V_MSG(num_dynamic_buffers >= MAX_DYNAMIC_BUFFERS, UniformSetID(),
				"Uniform set exceeded the limit of dynamic/persistent buffers. (" +
					itos(MAX_DYNAMIC_BUFFERS) + ").");

			dynamic_buffers[num_dynamic_buffers++] = buf_info;
			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
			vk_writes[writes_amount].pBufferInfo = vk_buf_info;
		} break;
		case RDC::UNIFORM_TYPE_INPUT_ATTACHMENT: {
			num_descriptors = uniform.ids.size();
			VkDescriptorImageInfo* vk_img_infos =
				ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);

			for (uint32_t j = 0; j < uniform.ids.size(); j++) {
				vk_img_infos[j] = {};
				vk_img_infos[j].imageView = ((const TextureInfo*)uniform.ids[j].id)->vk_view;
				vk_img_infos[j].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
			vk_writes[writes_amount].pImageInfo = vk_img_infos;
		} break;
		case RDC::UNIFORM_TYPE_ACCELERATION_STRUCTURE: {
			DEV_ASSERT(false);
		} break;
		default: {
			DEV_ASSERT(false);
		}
		}

		if (add_write) {
			vk_writes[writes_amount].dstBinding = uniform.binding;
			vk_writes[writes_amount].descriptorCount = num_descriptors;
			writes_amount++;
		}

		ERR_FAIL_COND_V_MSG(pool_key[uniform.type] == MAX_UNIFORM_POOL_ELEMENT,
			UniformSetID(),
			"Uniform set reached the limit of bindings for the same type (" +
				itos(MAX_UNIFORM_POOL_ELEMENT) + ").");
		pool_key[uniform.type] += num_descriptors;
	}

	bool linear_pool = p_linear_pool_index >= 0;
	DescriptorSetPools::Iterator pool_sets_it =
		linear_pool ? linear_descriptor_set_pools[p_linear_pool_index].find(pool_key)
					: descriptor_set_pools.find(pool_key);
	if (!pool_sets_it) {
		if (linear_pool) {
			pool_sets_it = linear_descriptor_set_pools[p_linear_pool_index].insert(
				pool_key, HashMap<VkDescriptorPool, uint32_t>());
		}
		else {
			pool_sets_it =
				descriptor_set_pools.insert(pool_key, HashMap<VkDescriptorPool, uint32_t>());
		}
	}

	VkDescriptorSetAllocateInfo descriptor_set_allocate_info = {};
	descriptor_set_allocate_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
	descriptor_set_allocate_info.descriptorSetCount = 1;
	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;
	descriptor_set_allocate_info.pSetLayouts = &std::get<3>(*shader_info)[p_set_index];

	VkDescriptorSet vk_descriptor_set = VK_NULL_HANDLE;
	for (KeyValue<VkDescriptorPool, uint32_t>& E : pool_sets_it->value) {
		if (E.value < max_descriptor_sets_per_pool) {
			descriptor_set_allocate_info.descriptorPool = E.key;
			VkResult res = vkAllocateDescriptorSets(
				vk_device, &descriptor_set_allocate_info, &vk_descriptor_set);

			// Break early on success.
			if (res == VK_SUCCESS) {
				break;
			}

			// "Fragmented pool" and "out of memory pool" errors are handled by creating more pools.
			// Any other error is unexpected.
			if (res != VK_ERROR_FRAGMENTED_POOL && res != VK_ERROR_OUT_OF_POOL_MEMORY) {
				ERR_FAIL_V_MSG(UniformSetID(),
					vformat("Couldn't allocate Vulkan descriptor sets (VkResult error %d).", res));
			}
		}
	}

	// Create a new pool when no allocations could be made from the existing pools.
	if (vk_descriptor_set == VK_NULL_HANDLE) {
		descriptor_set_allocate_info.descriptorPool =
			_descriptor_set_pool_create(pool_key, linear_pool);
		VkResult res =
			vkAllocateDescriptorSets(vk_device, &descriptor_set_allocate_info, &vk_descriptor_set);

		// All errors are unexpected at this stage.
		if (res) {
			vkDestroyDescriptorPool(vk_device, descriptor_set_allocate_info.descriptorPool,
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_POOL));
			ERR_FAIL_V_MSG(UniformSetID(),
				vformat("Couldn't allocate Vulkan descriptor sets (VkResult error %d).", res));
		}
	}

	DEV_ASSERT(descriptor_set_allocate_info.descriptorPool != VK_NULL_HANDLE &&
			   vk_descriptor_set != VK_NULL_HANDLE);
	pool_sets_it->value[descriptor_set_allocate_info.descriptorPool]++;

	for (uint32_t i = 0; i < writes_amount; i++) {
		vk_writes[i].dstSet = vk_descriptor_set;
	}
	vkUpdateDescriptorSets(vk_device, writes_amount, vk_writes, 0, nullptr);

	// Bookkeep.

	UniformSetInfo* usi = VersatileResource::allocate<UniformSetInfo>(resources_allocator);
	usi->first.first = vk_descriptor_set;
	if (p_linear_pool_index >= 0) {
		usi->first.second.second = descriptor_set_allocate_info.descriptorPool;
	}
	else {
		usi->first.second.first = descriptor_set_allocate_info.descriptorPool;
	}
	usi->second.first = pool_sets_it;
	usi->second.second.resize(num_dynamic_buffers);
	for (uint32_t i = 0u; i < num_dynamic_buffers; ++i) {
		usi->second.second[i] = dynamic_buffers[i];
	}

	return UniformSetID(usi);
}

void RenderingDeviceDriverVulkan::uniform_set_free(UniformSetID p_uniform_set)
{
	UniformSetInfo* usi = (UniformSetInfo*)p_uniform_set.id;

	if (usi->first.second.second) {
		// Nothing to do. All sets are freed at once using vkResetDescriptorPool.
		//
		// We can NOT decrease the reference count (i.e. call _descriptor_set_pool_unreference())
		// because the pool is linear (i.e. the freed set can't be recycled) and further calls to
		// _descriptor_set_pool_find_or_create() need usi->second.first->value to stay so that we
		// can tell if the pool has ran out of space and we need to create a new pool.
	}
	else {
		vkFreeDescriptorSets(vk_device, usi->first.second.first, 1, &usi->first.first);
		_descriptor_set_pool_unreference(usi->second.first, usi->first.second.first, -1);
	}

	VersatileResource::free(resources_allocator, usi);
}

bool RenderingDeviceDriverVulkan::uniform_sets_have_linear_pools() const { return true; }

uint32_t RenderingDeviceDriverVulkan::uniform_sets_get_dynamic_offsets(
	VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index,
	uint32_t p_set_count) const
{
	uint32_t mask = 0u;
	uint32_t shift = 0u;
#ifdef DEV_ENABLED
	uint32_t curr_dynamic_offset = 0u;
#endif

	for (uint32_t i = 0; i < p_set_count; i++) {
		const UniformSetInfo* usi = (const UniformSetInfo*)p_uniform_sets[i].id;
		// At this point this assert should already have been validated.
		DEV_ASSERT(curr_dynamic_offset + usi->second.second.size() <= MAX_DYNAMIC_BUFFERS);

		for (const BufferInfo* dynamic_buffer : usi->second.second) {
			DEV_ASSERT(std::get<5>(*dynamic_buffer) < 16u);
			mask = Utils::set_flag(mask, (std::get<5>(*dynamic_buffer) << shift));
			shift += 4u;
		}
#ifdef DEV_ENABLED
		curr_dynamic_offset += usi->second.second.size();
#endif
	}

	return mask;
}

void RenderingDeviceDriverVulkan::linear_uniform_set_pools_reset(int p_linear_pool_index)
{
	if (linear_descriptor_pools_enabled) {
		DescriptorSetPools& pools_to_reset = linear_descriptor_set_pools[p_linear_pool_index];
		DescriptorSetPools::Iterator curr_pool = pools_to_reset.begin();

		while (curr_pool != pools_to_reset.end()) {
			HashMap<VkDescriptorPool, uint32_t>::Iterator curr_pair = curr_pool->value.begin();
			while (curr_pair != curr_pool->value.end()) {
				vkResetDescriptorPool(vk_device, curr_pair->key, 0);
				curr_pair->value = 0;
				++curr_pair;
			}
			++curr_pool;
		}
	}
}

void RenderingDeviceDriverVulkan::command_uniform_set_prepare_for_use(CommandBufferID p_cmd_buffer,
	UniformSetID p_uniform_set, ShaderID p_shader, uint32_t p_set_index)
{
}

static_assert(ARRAYS_COMPATIBLE_FIELDWISE(RDD::BufferCopyRegion, VkBufferCopy));

static void _texture_subresource_range_to_vk(
	const RDD::TextureSubresourceRange& p_subresources, VkImageSubresourceRange* r_vk_subreources)
{
	*r_vk_subreources = {};
	r_vk_subreources->aspectMask = (VkImageAspectFlags)p_subresources.aspect;
	r_vk_subreources->baseMipLevel = p_subresources.base_mipmap;
	r_vk_subreources->levelCount = p_subresources.mipmap_count;
	r_vk_subreources->baseArrayLayer = p_subresources.base_layer;
	r_vk_subreources->layerCount = p_subresources.layer_count;
}

static void _texture_subresource_layers_to_vk(
	const RDD::TextureSubresourceLayers& p_subresources, VkImageSubresourceLayers* r_vk_subreources)
{
	*r_vk_subreources = {};
	r_vk_subreources->aspectMask = (VkImageAspectFlags)p_subresources[0];
	r_vk_subreources->mipLevel = p_subresources[1];
	r_vk_subreources->baseArrayLayer = p_subresources[2];
	r_vk_subreources->layerCount = p_subresources[3];
}

static void _buffer_texture_copy_region_to_vk(const RDD::BufferTextureCopyRegion& p_copy_region,
	uint32_t p_buffer_row_length, VkBufferImageCopy* r_vk_copy_region)
{
	*r_vk_copy_region = {};
	r_vk_copy_region->bufferOffset = p_copy_region.buffer_offset;
	r_vk_copy_region->bufferRowLength = p_buffer_row_length;
	r_vk_copy_region->imageSubresource.aspectMask =
		(VkImageAspectFlags)(1 << p_copy_region.texture_subresource.first);
	r_vk_copy_region->imageSubresource.mipLevel = p_copy_region.texture_subresource.second.second;
	r_vk_copy_region->imageSubresource.baseArrayLayer = p_copy_region.texture_subresource.second.first;
	r_vk_copy_region->imageSubresource.layerCount = 1;
	r_vk_copy_region->imageOffset.x = p_copy_region.texture_offset.x;
	r_vk_copy_region->imageOffset.y = p_copy_region.texture_offset.y;
	r_vk_copy_region->imageOffset.z = p_copy_region.texture_offset.z;
	r_vk_copy_region->imageExtent.width = p_copy_region.texture_region_size.x;
	r_vk_copy_region->imageExtent.height = p_copy_region.texture_region_size.y;
	r_vk_copy_region->imageExtent.depth = p_copy_region.texture_region_size.z;
}

static void _texture_copy_region_to_vk(
	const RDD::TextureCopyRegion& p_copy_region, VkImageCopy* r_vk_copy_region)
{
	*r_vk_copy_region = {};
	_texture_subresource_layers_to_vk(
		p_copy_region.src_subresources, &r_vk_copy_region->srcSubresource);
	r_vk_copy_region->srcOffset.x = p_copy_region.src_offset.x;
	r_vk_copy_region->srcOffset.y = p_copy_region.src_offset.y;
	r_vk_copy_region->srcOffset.z = p_copy_region.src_offset.z;
	_texture_subresource_layers_to_vk(
		p_copy_region.dst_subresources, &r_vk_copy_region->dstSubresource);
	r_vk_copy_region->dstOffset.x = p_copy_region.dst_offset.x;
	r_vk_copy_region->dstOffset.y = p_copy_region.dst_offset.y;
	r_vk_copy_region->dstOffset.z = p_copy_region.dst_offset.z;
	r_vk_copy_region->extent.width = p_copy_region.size.x;
	r_vk_copy_region->extent.height = p_copy_region.size.y;
	r_vk_copy_region->extent.depth = p_copy_region.size.z;
}

void RenderingDeviceDriverVulkan::command_clear_buffer(
	CommandBufferID p_cmd_buffer, BufferID p_buffer, uint64_t p_offset, uint64_t p_size)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	vkCmdFillBuffer(command_buffer->first, std::get<0>(*buf_info), p_offset, p_size, 0);
}

void RenderingDeviceDriverVulkan::command_copy_buffer(CommandBufferID p_cmd_buffer,
	BufferID p_src_buffer, BufferID p_dst_buffer, VectorView<BufferCopyRegion> p_regions)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* src_buf_info = (const BufferInfo*)p_src_buffer.id;
	const BufferInfo* dst_buf_info = (const BufferInfo*)p_dst_buffer.id;
	vkCmdCopyBuffer(command_buffer->first, std::get<0>(*src_buf_info),
		std::get<0>(*dst_buf_info), p_regions.size(), (const VkBufferCopy*)p_regions.ptr());
}

void RenderingDeviceDriverVulkan::command_copy_texture(CommandBufferID p_cmd_buffer,
	TextureID p_src_texture, TextureLayout p_src_texture_layout, TextureID p_dst_texture,
	TextureLayout p_dst_texture_layout, VectorView<TextureCopyRegion> p_regions)
{
	VkImageCopy* vk_copy_regions = ALLOCA_ARRAY(VkImageCopy, p_regions.size());
	for (uint32_t i = 0; i < p_regions.size(); i++) {
		_texture_copy_region_to_vk(p_regions[i], &vk_copy_regions[i]);
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const TextureInfo* src_tex_info = (const TextureInfo*)p_src_texture.id;
	const TextureInfo* dst_tex_info = (const TextureInfo*)p_dst_texture.id;

#ifdef DEBUG_ENABLED
	if (src_tex_info->transient) {
		ERR_PRINT(
			"TEXTURE_USAGE_TRANSIENT_BIT p_src_texture must not be used in command_copy_texture.");
	}
	if (dst_tex_info->transient) {
		ERR_PRINT(
			"TEXTURE_USAGE_TRANSIENT_BIT p_dst_texture must not be used in command_copy_texture.");
	}
#endif

	vkCmdCopyImage(command_buffer->first, src_tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_src_texture_layout], dst_tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_dst_texture_layout], p_regions.size(), vk_copy_regions);
}

void RenderingDeviceDriverVulkan::command_resolve_texture(CommandBufferID p_cmd_buffer,
	TextureID p_src_texture, TextureLayout p_src_texture_layout, uint32_t p_src_layer,
	uint32_t p_src_mipmap, TextureID p_dst_texture, TextureLayout p_dst_texture_layout,
	uint32_t p_dst_layer, uint32_t p_dst_mipmap)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const TextureInfo* src_tex_info = (const TextureInfo*)p_src_texture.id;
	const TextureInfo* dst_tex_info = (const TextureInfo*)p_dst_texture.id;

	VkImageResolve vk_resolve = {};
	vk_resolve.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	vk_resolve.srcSubresource.mipLevel = p_src_mipmap;
	vk_resolve.srcSubresource.baseArrayLayer = p_src_layer;
	vk_resolve.srcSubresource.layerCount = 1;
	vk_resolve.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	vk_resolve.dstSubresource.mipLevel = p_dst_mipmap;
	vk_resolve.dstSubresource.baseArrayLayer = p_dst_layer;
	vk_resolve.dstSubresource.layerCount = 1;
	vk_resolve.extent.width = MAX(1u, src_tex_info->vk_create_info.extent.width >> p_src_mipmap);
	vk_resolve.extent.height = MAX(1u, src_tex_info->vk_create_info.extent.height >> p_src_mipmap);
	vk_resolve.extent.depth = MAX(1u, src_tex_info->vk_create_info.extent.depth >> p_src_mipmap);

#ifdef DEBUG_ENABLED
	if (src_tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_src_texture must not be used in "
				  "command_resolve_texture. Use a resolve store action pass instead.");
	}
	if (dst_tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_dst_texture must not be used in "
				  "command_resolve_texture.");
	}
#endif

	vkCmdResolveImage(command_buffer->first, src_tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_src_texture_layout], dst_tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_dst_texture_layout], 1, &vk_resolve);
}

void RenderingDeviceDriverVulkan::command_clear_color_texture(CommandBufferID p_cmd_buffer,
	TextureID p_texture, TextureLayout p_texture_layout, const Color& p_color,
	const TextureSubresourceRange& p_subresources)
{
	VkClearColorValue vk_color = {};
	memcpy(&vk_color.float32, p_color.as_float4_buffer(), sizeof(VkClearColorValue::float32));

	VkImageSubresourceRange vk_subresources = {};
	_texture_subresource_range_to_vk(p_subresources, &vk_subresources);

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const TextureInfo* tex_info = (const TextureInfo*)p_texture.id;
#ifdef DEBUG_ENABLED
	if (tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_texture must not be used in "
				  "command_clear_color_texture. Use a clear store action pass instead.");
	}
#endif
	vkCmdClearColorImage(command_buffer->first, tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_texture_layout], &vk_color, 1, &vk_subresources);
}

void RenderingDeviceDriverVulkan::command_clear_depth_stencil_texture(CommandBufferID p_cmd_buffer,
	TextureID p_texture, TextureLayout p_texture_layout, float p_depth, uint8_t p_stencil,
	const TextureSubresourceRange& p_subresources)
{
	VkClearDepthStencilValue vk_depth_stencil = {};
	vk_depth_stencil.depth = p_depth;
	vk_depth_stencil.stencil = p_stencil;

	VkImageSubresourceRange vk_subresources = {};
	_texture_subresource_range_to_vk(p_subresources, &vk_subresources);

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const TextureInfo* tex_info = (const TextureInfo*)p_texture.id;
#ifdef DEBUG_ENABLED
	if (tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_texture must not be used in "
				  "command_clear_depth_stencil_texture. Use a clear store action pass instead.");
	}
#endif
	vkCmdClearDepthStencilImage(command_buffer->first,
		tex_info->vk_view_create_info.image, RD_TO_VK_LAYOUT[p_texture_layout], &vk_depth_stencil,
		1, &vk_subresources);
}

void RenderingDeviceDriverVulkan::command_copy_buffer_to_texture(CommandBufferID p_cmd_buffer,
	BufferID p_src_buffer, TextureID p_dst_texture, TextureLayout p_dst_texture_layout,
	VectorView<BufferTextureCopyRegion> p_regions)
{
	const TextureInfo* tex_info = (const TextureInfo*)p_dst_texture.id;

	if (tex_info->is_subsampled) {
		// Subsampled images can't be copied into, only used as attachments to a framebuffer.
		return;
	}

	uint32_t pixel_size = RDC::get_image_format_pixel_size(tex_info->rd_format);
	uint32_t block_size = RDC::get_compressed_image_format_block_byte_size(tex_info->rd_format);
	uint32_t block_w, block_h;
	RDC::get_compressed_image_format_block_dimensions(tex_info->rd_format, block_w, block_h);

	VkBufferImageCopy* vk_copy_regions = ALLOCA_ARRAY(VkBufferImageCopy, p_regions.size());
	for (uint32_t i = 0; i < p_regions.size(); i++) {
		_buffer_texture_copy_region_to_vk(p_regions[i],
			p_regions[i].row_pitch * block_w / (pixel_size * block_size), &vk_copy_regions[i]);
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_src_buffer.id;
#ifdef DEBUG_ENABLED
	if (tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_dst_texture must not be used in "
				  "command_copy_buffer_to_texture.");
	}
#endif
	vkCmdCopyBufferToImage(command_buffer->first, std::get<0>(*buf_info),
		tex_info->vk_view_create_info.image, RD_TO_VK_LAYOUT[p_dst_texture_layout],
		p_regions.size(), vk_copy_regions);
}

void RenderingDeviceDriverVulkan::command_copy_texture_to_buffer(CommandBufferID p_cmd_buffer,
	TextureID p_src_texture, TextureLayout p_src_texture_layout, BufferID p_dst_buffer,
	VectorView<BufferTextureCopyRegion> p_regions)
{
	const TextureInfo* tex_info = (const TextureInfo*)p_src_texture.id;

	uint32_t pixel_size = RDC::get_image_format_pixel_size(tex_info->rd_format);
	uint32_t block_size = RDC::get_compressed_image_format_block_byte_size(tex_info->rd_format);
	uint32_t block_w, block_h;
	RDC::get_compressed_image_format_block_dimensions(tex_info->rd_format, block_w, block_h);

	VkBufferImageCopy* vk_copy_regions = ALLOCA_ARRAY(VkBufferImageCopy, p_regions.size());
	for (uint32_t i = 0; i < p_regions.size(); i++) {
		_buffer_texture_copy_region_to_vk(p_regions[i],
			p_regions[i].row_pitch * block_w / (pixel_size * block_size), &vk_copy_regions[i]);
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_dst_buffer.id;
#ifdef DEBUG_ENABLED
	if (tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_src_texture must not be used in "
				  "command_copy_texture_to_buffer.");
	}
#endif
	vkCmdCopyImageToBuffer(command_buffer->first, tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_src_texture_layout], std::get<0>(*buf_info), p_regions.size(),
		vk_copy_regions);
}

void RenderingDeviceDriverVulkan::pipeline_free(PipelineID p_pipeline)
{
	vkDestroyPipeline(vk_device, (VkPipeline)p_pipeline.id,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE));
}

void RenderingDeviceDriverVulkan::command_bind_push_constants(CommandBufferID p_cmd_buffer,
	ShaderID p_shader, uint32_t p_dst_first_index, VectorView<uint32_t> p_data)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;
	vkCmdPushConstants(command_buffer->first, std::get<7>(*shader_info),
		std::get<1>(*shader_info), p_dst_first_index * sizeof(uint32_t),
		p_data.size() * sizeof(uint32_t), p_data.ptr());
}

int RenderingDeviceDriverVulkan::caching_instance_count = 0;

bool RenderingDeviceDriverVulkan::pipeline_cache_create(const Vector<uint8_t>& p_data)
{
	if (caching_instance_count) {
		WARN_PRINT("There's already a RenderingDeviceDriverVulkan instance doing PSO caching. Only "
				   "one can at the same time. This one won't.");
		return false;
	}
	caching_instance_count++;

	pipelines_cache_current_size = 0;
	pipelines_cache_buffer.resize(sizeof(PipelineCacheHeader));

	// Parse.
	{
		if (p_data.is_empty()) {
			// No pre-existing cache, just create it.
		}
		else if (p_data.size() <= (int)sizeof(PipelineCacheHeader)) {
			print_verbose("Invalid/corrupt Vulkan pipelines cache. Existing shader pipeline cache "
						  "will be ignored, which may result in stuttering during gameplay.");
		}
		else {
			const PipelineCacheHeader* loaded_header =
				reinterpret_cast<const PipelineCacheHeader*>(p_data.ptr());
			if (loaded_header->magic != 868 + VK_PIPELINE_CACHE_HEADER_VERSION_ONE) {
				print_verbose(
					"Invalid Vulkan pipelines cache magic number. Existing shader pipeline cache "
					"will be ignored, which may result in stuttering during gameplay.");
			}
			else {
				const uint8_t* loaded_buffer_start = p_data.ptr() + sizeof(PipelineCacheHeader);
				uint32_t loaded_buffer_size = p_data.size() - sizeof(PipelineCacheHeader);
				const PipelineCacheHeader* current_header =
					(PipelineCacheHeader*)pipelines_cache_buffer.ptr();
				if (loaded_header->data_hash !=
						hash_murmur3_buffer(loaded_buffer_start, loaded_buffer_size) ||
					loaded_header->data_size != loaded_buffer_size ||
					loaded_header->vendor_id != current_header->vendor_id ||
					loaded_header->device_id != current_header->device_id ||
					loaded_header->driver_version != current_header->driver_version ||
					memcmp(loaded_header->uuid, current_header->uuid, VK_UUID_SIZE) != 0 ||
					loaded_header->driver_abi != current_header->driver_abi) {
					print_verbose("Invalid Vulkan pipelines cache header. This may be due to an "
								  "engine change, GPU change or graphics driver version change. "
								  "Existing shader pipeline cache will be ignored, which may "
								  "result in stuttering during gameplay.");
				}
				else {
					pipelines_cache_current_size = loaded_buffer_size;
					pipelines_cache_buffer = p_data;
				}
			}
		}
	}

	// Create.
	{
		VkPipelineCacheCreateInfo cache_info = {};
		cache_info.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
		cache_info.initialDataSize = pipelines_cache_buffer.size() - sizeof(PipelineCacheHeader);
		cache_info.pInitialData = pipelines_cache_buffer.ptr() + sizeof(PipelineCacheHeader);

		VkResult err = vkCreatePipelineCache(vk_device, &cache_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE_CACHE),
			&pipelines_cache_vk_cache);
		if (err != VK_SUCCESS) {
			WARN_PRINT("vkCreatePipelinecache failed with error " + itos(err) + ".");
			return false;
		}
	}

	return true;
}

void RenderingDeviceDriverVulkan::pipeline_cache_free()
{
	DEV_ASSERT(pipelines_cache_vk_cache);

	vkDestroyPipelineCache(vk_device, pipelines_cache_vk_cache,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE_CACHE));
	pipelines_cache_vk_cache = VK_NULL_HANDLE;

	DEV_ASSERT(caching_instance_count > 0);
	caching_instance_count--;
}

size_t RenderingDeviceDriverVulkan::pipeline_cache_query_size()
{
	DEV_ASSERT(pipelines_cache_vk_cache);

	// FIXME:
	// We're letting the cache grow unboundedly. We may want to set at limit and see if
	// implementations use LRU or the like. If we do, we won't be able to assume any longer that the
	// cache is dirty if, and only if, it has grown.
	VkResult err = vkGetPipelineCacheData(
		vk_device, pipelines_cache_vk_cache, &pipelines_cache_current_size, nullptr);
	ERR_FAIL_COND_V_MSG(
		err, 0, vformat("Couldn't get Vulkan pipeline cache data (VkResult error %d).", err));

	return pipelines_cache_current_size;
}

Vector<uint8_t> RenderingDeviceDriverVulkan::pipeline_cache_serialize()
{
	DEV_ASSERT(pipelines_cache_vk_cache);

	pipelines_cache_buffer.resize(pipelines_cache_current_size + sizeof(PipelineCacheHeader));

	VkResult err = vkGetPipelineCacheData(vk_device, pipelines_cache_vk_cache,
		&pipelines_cache_current_size, pipelines_cache_buffer.ptrw() + sizeof(PipelineCacheHeader));
	// Incomplete is OK because the cache may have grown since the size was queried (unless when
	// exiting).
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS && err != VK_INCOMPLETE, Vector<uint8_t>(),
		vformat("Couldn't get Vulkan pipeline cache data (VkResult error %d).", err));

	// The real buffer size may now be bigger than the updated current_size.
	// We take into account the new size but keep the buffer resized in a worst-case fashion.

	PipelineCacheHeader* header = (PipelineCacheHeader*)pipelines_cache_buffer.ptrw();
	header->data_size = pipelines_cache_current_size;
	header->data_hash = hash_murmur3_buffer(
		pipelines_cache_buffer.ptr() + sizeof(PipelineCacheHeader), pipelines_cache_current_size);

	return pipelines_cache_buffer;
}

// RDD::AttachmentLoadOp == VkAttachmentLoadOp.
static_assert(ENUM_MEMBERS_EQUAL(RDD::ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_LOAD_OP_LOAD));
static_assert(ENUM_MEMBERS_EQUAL(RDD::ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_LOAD_OP_CLEAR));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_LOAD_OP_DONT_CARE));

// RDD::AttachmentStoreOp == VkAttachmentStoreOp.
static_assert(ENUM_MEMBERS_EQUAL(RDD::ATTACHMENT_STORE_OP_STORE, VK_ATTACHMENT_STORE_OP_STORE));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::ATTACHMENT_STORE_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE));

// Assuming Vulkan and RDD's are backed by uint32_t in:
// - VkSubpassDescription2::pPreserveAttachments and RDD::Subpass::preserve_attachments.
// - VkRenderPassCreateInfo2KHR::pCorrelatedViewMasks and p_view_correlation_mask.

static void _attachment_reference_to_vk(const RDD::AttachmentReference& p_attachment_reference,
	VkAttachmentReference2KHR* r_vk_attachment_reference)
{
	*r_vk_attachment_reference = {};
	r_vk_attachment_reference->sType = VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2_KHR;
	r_vk_attachment_reference->attachment = p_attachment_reference.attachment;
	r_vk_attachment_reference->layout = RD_TO_VK_LAYOUT[p_attachment_reference.layout];
	r_vk_attachment_reference->aspectMask = (VkImageAspectFlags)p_attachment_reference.aspect;
}

RDD::RenderPassID RenderingDeviceDriverVulkan::render_pass_create(
	VectorView<Attachment> p_attachments, VectorView<Subpass> p_subpasses,
	VectorView<SubpassDependency> p_subpass_dependencies, uint32_t p_view_count,
	AttachmentReference p_fragment_density_map_attachment)
{
	// These are only used if we use multiview but we need to define them in scope.
	const uint32_t view_mask = (1 << p_view_count) - 1;
	const uint32_t correlation_mask = (1 << p_view_count) - 1;

	VkAttachmentDescription2KHR* vk_attachments =
		ALLOCA_ARRAY(VkAttachmentDescription2KHR, p_attachments.size());
	for (uint32_t i = 0; i < p_attachments.size(); i++) {
		vk_attachments[i] = {};
		vk_attachments[i].sType = VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2_KHR;
		vk_attachments[i].format = RD_TO_VK_FORMAT[p_attachments[i].format];
		vk_attachments[i].samples = _ensure_supported_sample_count(p_attachments[i].samples);
		vk_attachments[i].loadOp = (VkAttachmentLoadOp)p_attachments[i].load_op;
		vk_attachments[i].storeOp = (VkAttachmentStoreOp)p_attachments[i].store_op;
		vk_attachments[i].stencilLoadOp = (VkAttachmentLoadOp)p_attachments[i].stencil_load_op;
		vk_attachments[i].stencilStoreOp = (VkAttachmentStoreOp)p_attachments[i].stencil_store_op;
		vk_attachments[i].initialLayout = RD_TO_VK_LAYOUT[p_attachments[i].initial_layout];
		vk_attachments[i].finalLayout = RD_TO_VK_LAYOUT[p_attachments[i].final_layout];
	}

	VkSubpassDescription2KHR* vk_subpasses =
		ALLOCA_ARRAY(VkSubpassDescription2KHR, p_subpasses.size());
	for (uint32_t i = 0; i < p_subpasses.size(); i++) {
		VkAttachmentReference2KHR* vk_subpass_input_attachments =
			ALLOCA_ARRAY(VkAttachmentReference2KHR, p_subpasses[i].input_references.size());
		for (uint32_t j = 0; j < p_subpasses[i].input_references.size(); j++) {
			_attachment_reference_to_vk(
				p_subpasses[i].input_references[j], &vk_subpass_input_attachments[j]);
		}

		VkAttachmentReference2KHR* vk_subpass_color_attachments =
			ALLOCA_ARRAY(VkAttachmentReference2KHR, p_subpasses[i].color_references.size());
		for (uint32_t j = 0; j < p_subpasses[i].color_references.size(); j++) {
			_attachment_reference_to_vk(
				p_subpasses[i].color_references[j], &vk_subpass_color_attachments[j]);
		}

		VkAttachmentReference2KHR* vk_subpass_resolve_attachments =
			ALLOCA_ARRAY(VkAttachmentReference2KHR, p_subpasses[i].resolve_references.size());
		for (uint32_t j = 0; j < p_subpasses[i].resolve_references.size(); j++) {
			_attachment_reference_to_vk(
				p_subpasses[i].resolve_references[j], &vk_subpass_resolve_attachments[j]);
		}

		VkAttachmentReference2KHR* vk_subpass_depth_stencil_attachment = nullptr;
		if (p_subpasses[i].depth_stencil_reference.attachment != AttachmentReference::UNUSED) {
			vk_subpass_depth_stencil_attachment = ALLOCA_SINGLE(VkAttachmentReference2KHR);
			_attachment_reference_to_vk(
				p_subpasses[i].depth_stencil_reference, vk_subpass_depth_stencil_attachment);
		}

		vk_subpasses[i] = {};
		vk_subpasses[i].sType = VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2_KHR;
		vk_subpasses[i].pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		vk_subpasses[i].viewMask = p_view_count == 1 ? 0 : view_mask;
		vk_subpasses[i].inputAttachmentCount = p_subpasses[i].input_references.size();
		vk_subpasses[i].pInputAttachments = vk_subpass_input_attachments;
		vk_subpasses[i].colorAttachmentCount = p_subpasses[i].color_references.size();
		vk_subpasses[i].pColorAttachments = vk_subpass_color_attachments;
		vk_subpasses[i].pResolveAttachments = vk_subpass_resolve_attachments;
		vk_subpasses[i].pDepthStencilAttachment = vk_subpass_depth_stencil_attachment;
		vk_subpasses[i].preserveAttachmentCount = p_subpasses[i].preserve_attachments.size();
		vk_subpasses[i].pPreserveAttachments = p_subpasses[i].preserve_attachments.ptr();

		// Fragment shading rate.
		if (std::get<5>(fsr_capabilities) &&
			p_subpasses[i].fragment_shading_rate_reference.attachment !=
				AttachmentReference::UNUSED) {
			VkAttachmentReference2KHR* vk_subpass_fsr_attachment =
				ALLOCA_SINGLE(VkAttachmentReference2KHR);
			*vk_subpass_fsr_attachment = {};
			vk_subpass_fsr_attachment->sType = VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2_KHR;
			vk_subpass_fsr_attachment->attachment =
				p_subpasses[i].fragment_shading_rate_reference.attachment;
			vk_subpass_fsr_attachment->layout =
				VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL_KHR;

			VkFragmentShadingRateAttachmentInfoKHR* vk_fsr_info =
				ALLOCA_SINGLE(VkFragmentShadingRateAttachmentInfoKHR);
			*vk_fsr_info = {};
			vk_fsr_info->sType = VK_STRUCTURE_TYPE_FRAGMENT_SHADING_RATE_ATTACHMENT_INFO_KHR;
			vk_fsr_info->pNext = vk_subpasses[i].pNext;
			vk_fsr_info->pFragmentShadingRateAttachment = vk_subpass_fsr_attachment;
			vk_fsr_info->shadingRateAttachmentTexelSize.width =
				p_subpasses[i].fragment_shading_rate_texel_size.x;
			vk_fsr_info->shadingRateAttachmentTexelSize.height =
				p_subpasses[i].fragment_shading_rate_texel_size.y;

			vk_subpasses[i].pNext = vk_fsr_info;
		}

		// Depth resolve.
		if (framebuffer_depth_resolve &&
			p_subpasses[i].depth_resolve_reference.attachment != AttachmentReference::UNUSED) {
			VkAttachmentReference2KHR* vk_subpass_depth_resolve_attachment =
				ALLOCA_SINGLE(VkAttachmentReference2KHR);
			*vk_subpass_depth_resolve_attachment = {};
			vk_subpass_depth_resolve_attachment->sType =
				VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2_KHR;
			vk_subpass_depth_resolve_attachment->attachment =
				p_subpasses[i].depth_resolve_reference.attachment;
			vk_subpass_depth_resolve_attachment->layout =
				VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

			VkSubpassDescriptionDepthStencilResolveKHR* vk_depth_resolve_info =
				ALLOCA_SINGLE(VkSubpassDescriptionDepthStencilResolveKHR);
			*vk_depth_resolve_info = {};
			vk_depth_resolve_info->sType =
				VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_DEPTH_STENCIL_RESOLVE;
			vk_depth_resolve_info->pNext = vk_subpasses[i].pNext;
			vk_depth_resolve_info->depthResolveMode = VK_RESOLVE_MODE_MAX_BIT_KHR;
			vk_depth_resolve_info->stencilResolveMode =
				VK_RESOLVE_MODE_NONE_KHR; // we don't resolve our stencil (for now)
			vk_depth_resolve_info->pDepthStencilResolveAttachment =
				vk_subpass_depth_resolve_attachment;

			vk_subpasses[i].pNext = vk_depth_resolve_info;
		}
	}

	VkSubpassDependency2KHR* vk_subpass_dependencies =
		ALLOCA_ARRAY(VkSubpassDependency2KHR, p_subpass_dependencies.size());
	for (uint32_t i = 0; i < p_subpass_dependencies.size(); i++) {
		vk_subpass_dependencies[i] = {};
		vk_subpass_dependencies[i].sType = VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2;
		vk_subpass_dependencies[i].srcSubpass = p_subpass_dependencies[i].src_subpass;
		vk_subpass_dependencies[i].dstSubpass = p_subpass_dependencies[i].dst_subpass;
		vk_subpass_dependencies[i].srcStageMask =
			_rd_to_vk_pipeline_stages(p_subpass_dependencies[i].src_stages);
		vk_subpass_dependencies[i].dstStageMask =
			_rd_to_vk_pipeline_stages(p_subpass_dependencies[i].dst_stages);
		vk_subpass_dependencies[i].srcAccessMask =
			_rd_to_vk_access_flags(p_subpass_dependencies[i].src_access);
		vk_subpass_dependencies[i].dstAccessMask =
			_rd_to_vk_access_flags(p_subpass_dependencies[i].dst_access);
	}

	VkRenderPassCreateInfo2KHR create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2_KHR;
	create_info.attachmentCount = p_attachments.size();
	create_info.pAttachments = vk_attachments;
	create_info.subpassCount = p_subpasses.size();
	create_info.pSubpasses = vk_subpasses;
	create_info.dependencyCount = p_subpass_dependencies.size();
	create_info.pDependencies = vk_subpass_dependencies;
	create_info.correlatedViewMaskCount = p_view_count == 1 ? 0 : 1;
	create_info.pCorrelatedViewMasks = p_view_count == 1 ? nullptr : &correlation_mask;

	// Multiview.
	if (p_view_count > 1 && device_functions_CreateRenderPass2KHR == nullptr) {
		// This is only required when not using vkCreateRenderPass2.
		// We add it if vkCreateRenderPass2KHR is not supported,
		// resulting this in being passed to our vkCreateRenderPass fallback.

		uint32_t* vk_view_masks = ALLOCA_ARRAY(uint32_t, p_subpasses.size());
		for (uint32_t i = 0; i < p_subpasses.size(); i++) {
			vk_view_masks[i] = view_mask;
		}

		VkRenderPassMultiviewCreateInfo* multiview_create_info =
			ALLOCA_SINGLE(VkRenderPassMultiviewCreateInfo);
		*multiview_create_info = {};
		multiview_create_info->sType = VK_STRUCTURE_TYPE_RENDER_PASS_MULTIVIEW_CREATE_INFO;
		multiview_create_info->subpassCount = p_subpasses.size();
		multiview_create_info->pViewMasks = vk_view_masks;
		multiview_create_info->correlationMaskCount = 1;
		multiview_create_info->pCorrelationMasks = &correlation_mask;

		create_info.pNext = multiview_create_info;
	}

	// Fragment density map.
	bool uses_fragment_density_map =
		std::get<3>(fdm_capabilities) &&
		p_fragment_density_map_attachment.attachment != AttachmentReference::UNUSED;
	if (uses_fragment_density_map) {
		VkRenderPassFragmentDensityMapCreateInfoEXT* vk_fdm_info =
			ALLOCA_SINGLE(VkRenderPassFragmentDensityMapCreateInfoEXT);
		vk_fdm_info->sType = VK_STRUCTURE_TYPE_RENDER_PASS_FRAGMENT_DENSITY_MAP_CREATE_INFO_EXT;
		vk_fdm_info->fragmentDensityMapAttachment.attachment =
			p_fragment_density_map_attachment.attachment;
		vk_fdm_info->fragmentDensityMapAttachment.layout =
			RD_TO_VK_LAYOUT[p_fragment_density_map_attachment.layout];
		vk_fdm_info->pNext = create_info.pNext;
		create_info.pNext = vk_fdm_info;
	}

	VkRenderPass vk_render_pass = VK_NULL_HANDLE;
	VkResult res = _create_render_pass(vk_device, &create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_RENDER_PASS), &vk_render_pass);
	ERR_FAIL_COND_V_MSG(res, RenderPassID(),
		vformat("Couldn't create Vulkan render pass (VkResult error %d).", res));

	RenderPassInfo* render_pass = VersatileResource::allocate<RenderPassInfo>(resources_allocator);
	render_pass->first = vk_render_pass;
	render_pass->second = uses_fragment_density_map;
	return RenderPassID(render_pass);
}

void RenderingDeviceDriverVulkan::render_pass_free(RenderPassID p_render_pass)
{
	RenderPassInfo* render_pass = (RenderPassInfo*)(p_render_pass.id);
	vkDestroyRenderPass(vk_device, render_pass->first,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_RENDER_PASS));
	VersatileResource::free<RenderPassInfo>(resources_allocator, render_pass);
}

static_assert(ARRAYS_COMPATIBLE_FIELDWISE(RDD::RenderPassClearValue, VkClearValue));

void RenderingDeviceDriverVulkan::command_begin_render_pass(CommandBufferID p_cmd_buffer,
	RenderPassID p_render_pass, FramebufferID p_framebuffer, CommandBufferType p_cmd_buffer_type,
	const Rect2i& p_rect, VectorView<RenderPassClearValue> p_clear_values)
{
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);
	RenderPassInfo* render_pass = (RenderPassInfo*)(p_render_pass.id);
	Framebuffer* framebuffer = (Framebuffer*)(p_framebuffer.id);

	ERR_FAIL_NULL(command_buffer);
	ERR_FAIL_COND(command_buffer->first == VK_NULL_HANDLE);
	ERR_FAIL_NULL(render_pass);
	ERR_FAIL_COND(render_pass->first == VK_NULL_HANDLE);
	ERR_FAIL_NULL(framebuffer);
	ERR_FAIL_COND(framebuffer->first.first == VK_NULL_HANDLE);

	if (p_rect.size.x <= 0 || p_rect.size.y <= 0) {
		return;
	}

	if (framebuffer->second.second.second) {
		if (framebuffer->second.first != VK_NULL_HANDLE) {
			VkImageMemoryBarrier image_barrier = {};
			image_barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			image_barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
			image_barrier.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			image_barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			image_barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			image_barrier.image = framebuffer->second.first;
			image_barrier.subresourceRange = framebuffer->second.second.first;
			if (image_barrier.subresourceRange.aspectMask == 0) {
				image_barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
				image_barrier.subresourceRange.levelCount = 1;
				image_barrier.subresourceRange.layerCount = 1;
			}
			vkCmdPipelineBarrier(command_buffer->first,
				VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
				VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 0, nullptr, 0, nullptr, 1,
				&image_barrier);
		}
		framebuffer->second.second.second = false;
	}

	VkRenderPassBeginInfo render_pass_begin = {};
	render_pass_begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	render_pass_begin.renderPass = render_pass->first;
	render_pass_begin.framebuffer = framebuffer->first.first;

	render_pass_begin.renderArea.offset.x = p_rect.position.x;
	render_pass_begin.renderArea.offset.y = p_rect.position.y;
	render_pass_begin.renderArea.extent.width = p_rect.size.x;
	render_pass_begin.renderArea.extent.height = p_rect.size.y;

	render_pass_begin.clearValueCount = p_clear_values.size();
	render_pass_begin.pClearValues =
		(p_clear_values.size() > 0) ? (const VkClearValue*)p_clear_values.ptr() : nullptr;

	vkCmdBeginRenderPass(command_buffer->first, &render_pass_begin,
		(p_cmd_buffer_type == COMMAND_BUFFER_TYPE_SECONDARY)
			? VK_SUBPASS_CONTENTS_SECONDARY_COMMAND_BUFFERS
			: VK_SUBPASS_CONTENTS_INLINE);
}

void RenderingDeviceDriverVulkan::command_end_render_pass(CommandBufferID p_cmd_buffer)
{
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);
	DEV_ASSERT(command_buffer->second.first != nullptr && "A framebuffer must be active.");
	DEV_ASSERT(command_buffer->second.second != nullptr && "A render pass must be active.");

	if (device_functions_EndRenderPass2KHR != nullptr && std::get<7>(fdm_capabilities) &&
		command_buffer->second.second->second) {
		LocalVector<VkOffset2D> fragment_density_offsets;
		if (VulkanHooks::is_bound()) {
			VulkanHooks::get_fragment_density_offsets(
				fragment_density_offsets, std::get<2>(fdm_capabilities));
		}
		if (fragment_density_offsets.size() > 0) {
			VkSubpassFragmentDensityMapOffsetEndInfoQCOM offset_info = {};
			offset_info.sType = VK_STRUCTURE_TYPE_SUBPASS_FRAGMENT_DENSITY_MAP_OFFSET_END_INFO_QCOM;
			offset_info.pFragmentDensityOffsets = fragment_density_offsets.ptr();
			offset_info.fragmentDensityOffsetCount = fragment_density_offsets.size();

			VkSubpassEndInfo subpass_end_info = {};
			subpass_end_info.sType = VK_STRUCTURE_TYPE_SUBPASS_END_INFO;
			subpass_end_info.pNext = &offset_info;

			device_functions_EndRenderPass2KHR(
				command_buffer->first, &subpass_end_info);
		}
		else {
			vkCmdEndRenderPass(command_buffer->first);
		}
	}
	else {
		if (command_buffer->second.second == nullptr) {
	        return;
	    }
		vkCmdEndRenderPass(command_buffer->first);
	}
	command_buffer->second.second = nullptr;
	command_buffer->second.first = nullptr;

#if PRINT_NATIVE_COMMANDS
	print_line("vkCmdEndRenderPass");
#endif
}

void RenderingDeviceDriverVulkan::command_next_render_subpass(
	CommandBufferID p_cmd_buffer, CommandBufferType p_cmd_buffer_type)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	VkSubpassContents vk_subpass_contents = p_cmd_buffer_type == COMMAND_BUFFER_TYPE_PRIMARY
												? VK_SUBPASS_CONTENTS_INLINE
												: VK_SUBPASS_CONTENTS_SECONDARY_COMMAND_BUFFERS;
	vkCmdNextSubpass(command_buffer->first, vk_subpass_contents);
}

void RenderingDeviceDriverVulkan::command_render_set_viewport(
	CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_viewports)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	VkViewport* vk_viewports = ALLOCA_ARRAY(VkViewport, p_viewports.size());
	for (uint32_t i = 0; i < p_viewports.size(); i++) {
		vk_viewports[i] = {};
		vk_viewports[i].x = p_viewports[i].position.x;
		vk_viewports[i].y = p_viewports[i].position.y;
		vk_viewports[i].width = p_viewports[i].size.x;
		vk_viewports[i].height = p_viewports[i].size.y;
		vk_viewports[i].minDepth = 0.0f;
		vk_viewports[i].maxDepth = 1.0f;
	}
	vkCmdSetViewport(command_buffer->first, 0, p_viewports.size(), vk_viewports);
}

void RenderingDeviceDriverVulkan::command_render_set_scissor(
	CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_scissors)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdSetScissor(
		command_buffer->first, 0, p_scissors.size(), (VkRect2D*)p_scissors.ptr());
}

void RenderingDeviceDriverVulkan::command_render_clear_attachments(CommandBufferID p_cmd_buffer,
	VectorView<AttachmentClear> p_attachment_clears, VectorView<Rect2i> p_rects)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;

	VkClearAttachment* vk_clears = ALLOCA_ARRAY(VkClearAttachment, p_attachment_clears.size());
	for (uint32_t i = 0; i < p_attachment_clears.size(); i++) {
		vk_clears[i] = {};
		memcpy(&vk_clears[i].clearValue, &p_attachment_clears[i].value, sizeof(VkClearValue));
		vk_clears[i].colorAttachment = p_attachment_clears[i].color_attachment;
		vk_clears[i].aspectMask = p_attachment_clears[i].aspect;
	}

	VkClearRect* vk_rects = ALLOCA_ARRAY(VkClearRect, p_rects.size());
	for (uint32_t i = 0; i < p_rects.size(); i++) {
		vk_rects[i] = {};
		vk_rects[i].rect.offset.x = p_rects[i].position.x;
		vk_rects[i].rect.offset.y = p_rects[i].position.y;
		vk_rects[i].rect.extent.width = p_rects[i].size.x;
		vk_rects[i].rect.extent.height = p_rects[i].size.y;
		vk_rects[i].baseArrayLayer = 0;
		vk_rects[i].layerCount = 1;
	}

	vkCmdClearAttachments(command_buffer->first, p_attachment_clears.size(), vk_clears,
		p_rects.size(), vk_rects);
}

void RenderingDeviceDriverVulkan::command_bind_render_pipeline(
	CommandBufferID p_cmd_buffer, PipelineID p_pipeline)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdBindPipeline(command_buffer->first, VK_PIPELINE_BIND_POINT_GRAPHICS,
		(VkPipeline)p_pipeline.id);
}

void RenderingDeviceDriverVulkan::command_bind_render_uniform_sets(CommandBufferID p_cmd_buffer,
	VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index,
	uint32_t p_set_count, uint32_t p_dynamic_offsets)
{
	if (p_set_count == 0) {
		return;
	}

	thread_local LocalVector<VkDescriptorSet> sets;
	sets.clear();
	sets.resize(p_set_count);

	uint32_t dynamic_offsets[MAX_DYNAMIC_BUFFERS];
	uint32_t shift = 0u;
	uint32_t curr_dynamic_offset = 0u;

	for (uint32_t i = 0; i < p_set_count; i++) {
		const UniformSetInfo* usi = (const UniformSetInfo*)p_uniform_sets[i].id;

		sets[i] = usi->first.first;

		// At this point this assert should already have been validated.
		DEV_ASSERT(curr_dynamic_offset + usi->second.second.size() <= MAX_DYNAMIC_BUFFERS);

		const uint32_t dynamic_offset_count = usi->second.second.size();
		for (uint32_t j = 0u; j < dynamic_offset_count; ++j) {
			const uint32_t frame_idx = (p_dynamic_offsets >> shift) & 0xFu;
			shift += 4u;
			dynamic_offsets[curr_dynamic_offset++] =
				uint32_t(frame_idx * std::get<3>(*usi->second.second[j]));
		}
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;
	vkCmdBindDescriptorSets(command_buffer->first, VK_PIPELINE_BIND_POINT_GRAPHICS,
		std::get<7>(*shader_info), p_first_set_index, p_set_count, &sets[0],
		curr_dynamic_offset, dynamic_offsets);
}

void RenderingDeviceDriverVulkan::command_render_draw(CommandBufferID p_cmd_buffer,
	uint32_t p_vertex_count, uint32_t p_instance_count, uint32_t p_base_vertex,
	uint32_t p_first_instance)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdDraw(command_buffer->first, p_vertex_count, p_instance_count, p_base_vertex,
		p_first_instance);
}

void RenderingDeviceDriverVulkan::command_render_draw_indexed(CommandBufferID p_cmd_buffer,
	uint32_t p_index_count, uint32_t p_instance_count, uint32_t p_first_index,
	int32_t p_vertex_offset, uint32_t p_first_instance)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdDrawIndexed(command_buffer->first, p_index_count, p_instance_count,
		p_first_index, p_vertex_offset, p_first_instance);
}

void RenderingDeviceDriverVulkan::command_render_draw_indexed_indirect(CommandBufferID p_cmd_buffer,
	BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count, uint32_t p_stride)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_indirect_buffer.id;
	vkCmdDrawIndexedIndirect(
		command_buffer->first, std::get<0>(*buf_info), p_offset, p_draw_count, p_stride);
}

void RenderingDeviceDriverVulkan::command_render_draw_indexed_indirect_count(
	CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset,
	BufferID p_count_buffer, uint64_t p_count_buffer_offset, uint32_t p_max_draw_count,
	uint32_t p_stride)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* indirect_buf_info = (const BufferInfo*)p_indirect_buffer.id;
	const BufferInfo* count_buf_info = (const BufferInfo*)p_count_buffer.id;
	vkCmdDrawIndexedIndirectCount(command_buffer->first, std::get<0>(*indirect_buf_info),
		p_offset, std::get<0>(*count_buf_info), p_count_buffer_offset, p_max_draw_count, p_stride);
}

void RenderingDeviceDriverVulkan::command_render_draw_indirect(CommandBufferID p_cmd_buffer,
	BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count, uint32_t p_stride)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_indirect_buffer.id;
	vkCmdDrawIndirect(
		command_buffer->first, std::get<0>(*buf_info), p_offset, p_draw_count, p_stride);
}

void RenderingDeviceDriverVulkan::command_render_draw_indirect_count(CommandBufferID p_cmd_buffer,
	BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer,
	uint64_t p_count_buffer_offset, uint32_t p_max_draw_count, uint32_t p_stride)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* indirect_buf_info = (const BufferInfo*)p_indirect_buffer.id;
	const BufferInfo* count_buf_info = (const BufferInfo*)p_count_buffer.id;
	vkCmdDrawIndirectCount(command_buffer->first, std::get<0>(*indirect_buf_info),
		p_offset, std::get<0>(*count_buf_info), p_count_buffer_offset, p_max_draw_count, p_stride);
}

void RenderingDeviceDriverVulkan::command_render_bind_vertex_buffers(CommandBufferID p_cmd_buffer,
	uint32_t p_binding_count, const BufferID* p_buffers, const uint64_t* p_offsets,
	uint64_t p_dynamic_offsets)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	VkBuffer* vk_buffers = ALLOCA_ARRAY(VkBuffer, p_binding_count);
	uint64_t* vk_offsets = ALLOCA_ARRAY(uint64_t, p_binding_count);
	for (uint32_t i = 0; i < p_binding_count; i++) {
		const BufferInfo* buf_info = (const BufferInfo*)p_buffers[i].id;
		uint64_t offset = p_offsets[i];
		if (buffer_is_dynamic(*buf_info)) {
			uint64_t frame_idx = p_dynamic_offsets & 0x3; // Assuming max 4 frames.
			p_dynamic_offsets >>= 2;
			offset += frame_idx * std::get<3>(*buf_info);
		}
		vk_buffers[i] = std::get<0>(*((const BufferInfo*)p_buffers[i].id));
		vk_offsets[i] = offset;
	}
	vkCmdBindVertexBuffers(
		command_buffer->first, 0, p_binding_count, vk_buffers, vk_offsets);
}

void RenderingDeviceDriverVulkan::command_render_bind_index_buffer(
	CommandBufferID p_cmd_buffer, BufferID p_buffer, RDC::IndexBufferFormat p_format, uint64_t p_offset)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	vkCmdBindIndexBuffer(command_buffer->first, std::get<0>(*buf_info), p_offset,
		p_format == RDC::INDEX_BUFFER_FORMAT_UINT16 ? VK_INDEX_TYPE_UINT16 : VK_INDEX_TYPE_UINT32);
}

void RenderingDeviceDriverVulkan::command_render_set_blend_constants(
	CommandBufferID p_cmd_buffer, const Color& p_constants)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdSetBlendConstants(command_buffer->first, p_constants.as_float4_buffer());
}

void RenderingDeviceDriverVulkan::command_render_set_line_width(
	CommandBufferID p_cmd_buffer, float p_width)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdSetLineWidth(command_buffer->first, p_width);
}

static const VkPrimitiveTopology RD_TO_VK_PRIMITIVE[RDC::RENDER_PRIMITIVE_MAX] = {
	VK_PRIMITIVE_TOPOLOGY_POINT_LIST,
	VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
	VK_PRIMITIVE_TOPOLOGY_LINE_LIST_WITH_ADJACENCY,
	VK_PRIMITIVE_TOPOLOGY_LINE_STRIP,
	VK_PRIMITIVE_TOPOLOGY_LINE_STRIP_WITH_ADJACENCY,
	VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
	VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST_WITH_ADJACENCY,
	VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
	VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP_WITH_ADJACENCY,
	VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
	VK_PRIMITIVE_TOPOLOGY_PATCH_LIST,
};

// RDD::PolygonCullMode == VkCullModeFlagBits.
static_assert(ENUM_MEMBERS_EQUAL(RDC::POLYGON_CULL_DISABLED, VK_CULL_MODE_NONE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::POLYGON_CULL_FRONT, VK_CULL_MODE_FRONT_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDC::POLYGON_CULL_BACK, VK_CULL_MODE_BACK_BIT));

// RDC::StencilOperation == VkStencilOp.
static_assert(ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_KEEP, VK_STENCIL_OP_KEEP));
static_assert(ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_ZERO, VK_STENCIL_OP_ZERO));
static_assert(ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_REPLACE, VK_STENCIL_OP_REPLACE));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_INCREMENT_AND_CLAMP, VK_STENCIL_OP_INCREMENT_AND_CLAMP));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_DECREMENT_AND_CLAMP, VK_STENCIL_OP_DECREMENT_AND_CLAMP));
static_assert(ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_INVERT, VK_STENCIL_OP_INVERT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_INCREMENT_AND_WRAP, VK_STENCIL_OP_INCREMENT_AND_WRAP));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_DECREMENT_AND_WRAP, VK_STENCIL_OP_DECREMENT_AND_WRAP));

// RDC::LogicOperation == VkLogicOp.
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_CLEAR, VK_LOGIC_OP_CLEAR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_AND, VK_LOGIC_OP_AND));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_AND_REVERSE, VK_LOGIC_OP_AND_REVERSE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_COPY, VK_LOGIC_OP_COPY));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_AND_INVERTED, VK_LOGIC_OP_AND_INVERTED));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_NO_OP, VK_LOGIC_OP_NO_OP));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_XOR, VK_LOGIC_OP_XOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_OR, VK_LOGIC_OP_OR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_NOR, VK_LOGIC_OP_NOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_EQUIVALENT, VK_LOGIC_OP_EQUIVALENT));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_INVERT, VK_LOGIC_OP_INVERT));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_OR_REVERSE, VK_LOGIC_OP_OR_REVERSE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_COPY_INVERTED, VK_LOGIC_OP_COPY_INVERTED));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_OR_INVERTED, VK_LOGIC_OP_OR_INVERTED));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_NAND, VK_LOGIC_OP_NAND));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_SET, VK_LOGIC_OP_SET));

// RDC::BlendFactor == VkBlendFactor.
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ZERO));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_SRC_COLOR));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ONE_MINUS_SRC_COLOR, VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_DST_COLOR, VK_BLEND_FACTOR_DST_COLOR));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ONE_MINUS_DST_COLOR, VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_SRC_ALPHA));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_DST_ALPHA, VK_BLEND_FACTOR_DST_ALPHA));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ONE_MINUS_DST_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_CONSTANT_COLOR, VK_BLEND_FACTOR_CONSTANT_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_CONSTANT_ALPHA, VK_BLEND_FACTOR_CONSTANT_ALPHA));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_SRC_ALPHA_SATURATE, VK_BLEND_FACTOR_SRC_ALPHA_SATURATE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_SRC1_COLOR, VK_BLEND_FACTOR_SRC1_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::BLEND_FACTOR_ONE_MINUS_SRC1_COLOR, VK_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_SRC1_ALPHA, VK_BLEND_FACTOR_SRC1_ALPHA));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA));

// RDC::BlendOperation == VkBlendOp.
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_OP_ADD, VK_BLEND_OP_ADD));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_OP_SUBTRACT, VK_BLEND_OP_SUBTRACT));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_OP_REVERSE_SUBTRACT, VK_BLEND_OP_REVERSE_SUBTRACT));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_OP_MINIMUM, VK_BLEND_OP_MIN));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_OP_MAXIMUM, VK_BLEND_OP_MAX));

RDD::PipelineID RenderingDeviceDriverVulkan::render_pipeline_create(ShaderID p_shader,
	VertexFormatID p_vertex_format, RDC::RenderPrimitive p_render_primitive,
	RDC::PipelineRasterizationState p_rasterization_state, RDC::PipelineMultisampleState p_multisample_state,
	RDC::PipelineDepthStencilState p_depth_stencil_state, RDC::PipelineColorBlendState p_blend_state,
	VectorView<int32_t> p_color_attachments, uint32_t p_dynamic_state,
	RenderPassID p_render_pass, uint32_t p_render_subpass,
	VectorView<RDC::PipelineSpecializationConstant> p_specialization_constants)
{
	// Vertex.
	const VkPipelineVertexInputStateCreateInfo* vertex_input_state_create_info = nullptr;
	if (p_vertex_format.id) {
		const VertexFormatInfo* vf_info = (const VertexFormatInfo*)p_vertex_format.id;
		vertex_input_state_create_info = &vf_info->second;
	}
	else {
		VkPipelineVertexInputStateCreateInfo* null_vertex_input_state =
			ALLOCA_SINGLE(VkPipelineVertexInputStateCreateInfo);
		*null_vertex_input_state = {};
		null_vertex_input_state->sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
		vertex_input_state_create_info = null_vertex_input_state;
	}

	// Input assembly.
	VkPipelineInputAssemblyStateCreateInfo input_assembly_create_info = {};
	input_assembly_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	input_assembly_create_info.topology = RD_TO_VK_PRIMITIVE[p_render_primitive];
	input_assembly_create_info.primitiveRestartEnable =
		(p_render_primitive == RDC::RENDER_PRIMITIVE_TRIANGLE_STRIPS_WITH_RESTART_INDEX);

	// Tessellation.
	VkPipelineTessellationStateCreateInfo tessellation_create_info = {};
	tessellation_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_TESSELLATION_STATE_CREATE_INFO;
	ERR_FAIL_COND_V_MSG(physical_device_properties.limits.maxTessellationPatchSize > 0 &&
							(p_rasterization_state.patch_control_points < 1 ||
								p_rasterization_state.patch_control_points >
									physical_device_properties.limits.maxTessellationPatchSize),
		PipelineID(),
		vformat("Invalid Vulkan tessellation patch control point count: %d. It must be between 1 "
				"and %d.",
			p_rasterization_state.patch_control_points,
			physical_device_properties.limits.maxTessellationPatchSize));
	tessellation_create_info.patchControlPoints = p_rasterization_state.patch_control_points;

	// Viewport.
	VkPipelineViewportStateCreateInfo viewport_state_create_info = {};
	viewport_state_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	viewport_state_create_info.viewportCount =
		1; // If VR extensions are supported at some point, this will have to be customizable in the
		   // framebuffer format.
	viewport_state_create_info.scissorCount = 1;

	// Rasterization.
	VkPipelineRasterizationStateCreateInfo rasterization_state_create_info = {};
	rasterization_state_create_info.sType =
		VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
	rasterization_state_create_info.depthClampEnable = p_rasterization_state.enable_depth_clamp;
	rasterization_state_create_info.rasterizerDiscardEnable =
		p_rasterization_state.discard_primitives;
	rasterization_state_create_info.polygonMode =
		p_rasterization_state.wireframe ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
	rasterization_state_create_info.cullMode = (RDC::PolygonCullMode)p_rasterization_state.cull_mode;
	rasterization_state_create_info.frontFace =
		(p_rasterization_state.front_face == RDC::POLYGON_FRONT_FACE_CLOCKWISE
				? VK_FRONT_FACE_CLOCKWISE
				: VK_FRONT_FACE_COUNTER_CLOCKWISE);
	rasterization_state_create_info.depthBiasEnable = p_rasterization_state.depth_bias_enabled;
	rasterization_state_create_info.depthBiasConstantFactor =
		p_rasterization_state.depth_bias_constant_factor;
	rasterization_state_create_info.depthBiasClamp = p_rasterization_state.depth_bias_clamp;
	rasterization_state_create_info.depthBiasSlopeFactor =
		p_rasterization_state.depth_bias_slope_factor;
	rasterization_state_create_info.lineWidth = p_rasterization_state.line_width;

	// Multisample.
	VkPipelineMultisampleStateCreateInfo multisample_state_create_info = {};
	multisample_state_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
	multisample_state_create_info.rasterizationSamples =
		_ensure_supported_sample_count(std::get<0>(p_multisample_state));
	multisample_state_create_info.sampleShadingEnable = std::get<1>(p_multisample_state);
	multisample_state_create_info.minSampleShading = std::get<2>(p_multisample_state);
	if (std::get<3>(p_multisample_state).size()) {
		static_assert(ARRAYS_COMPATIBLE(uint32_t, VkSampleMask));
		multisample_state_create_info.pSampleMask = std::get<3>(p_multisample_state).ptr();
	}
	else {
		multisample_state_create_info.pSampleMask = nullptr;
	}
	multisample_state_create_info.alphaToCoverageEnable =
		std::get<4>(p_multisample_state);
	multisample_state_create_info.alphaToOneEnable = std::get<5>(p_multisample_state);

	// Depth stencil.

	VkPipelineDepthStencilStateCreateInfo depth_stencil_state_create_info = {};
	depth_stencil_state_create_info.sType =
		VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
	depth_stencil_state_create_info.depthTestEnable = p_depth_stencil_state.enable_depth_test;
	depth_stencil_state_create_info.depthWriteEnable = p_depth_stencil_state.enable_depth_write;
	depth_stencil_state_create_info.depthCompareOp =
		(VkCompareOp)p_depth_stencil_state.depth_compare_operator;
	depth_stencil_state_create_info.depthBoundsTestEnable =
		p_depth_stencil_state.enable_depth_range;
	depth_stencil_state_create_info.stencilTestEnable = p_depth_stencil_state.enable_stencil;

	depth_stencil_state_create_info.front.failOp = (VkStencilOp)std::get<0>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.passOp = (VkStencilOp)std::get<1>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.depthFailOp =
		(VkStencilOp)std::get<2>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.compareOp =
		(VkCompareOp)std::get<3>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.compareMask = std::get<4>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.writeMask = std::get<5>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.reference = std::get<6>(p_depth_stencil_state.front_op);

	depth_stencil_state_create_info.back.failOp = (VkStencilOp)std::get<0>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.passOp = (VkStencilOp)std::get<1>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.depthFailOp =
		(VkStencilOp)std::get<2>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.compareOp =
		(VkCompareOp)std::get<3>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.compareMask = std::get<4>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.writeMask = std::get<5>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.reference = std::get<6>(p_depth_stencil_state.back_op);

	depth_stencil_state_create_info.minDepthBounds = p_depth_stencil_state.depth_range_min;
	depth_stencil_state_create_info.maxDepthBounds = p_depth_stencil_state.depth_range_max;

	// Blend state.

	VkPipelineColorBlendStateCreateInfo color_blend_state_create_info = {};
	color_blend_state_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	color_blend_state_create_info.logicOpEnable = p_blend_state.enable_logic_op;
	color_blend_state_create_info.logicOp = (VkLogicOp)p_blend_state.logic_op;

	VkPipelineColorBlendAttachmentState* vk_attachment_states =
		ALLOCA_ARRAY(VkPipelineColorBlendAttachmentState, p_color_attachments.size());
	{
		for (uint32_t i = 0; i < p_color_attachments.size(); i++) {
			vk_attachment_states[i] = {};
			if (p_color_attachments[i] != RDC::ATTACHMENT_UNUSED) {
				vk_attachment_states[i].blendEnable = p_blend_state.attachments[i].enable_blend;

				vk_attachment_states[i].srcColorBlendFactor =
					(VkBlendFactor)p_blend_state.attachments[i].src_color_blend_factor;
				vk_attachment_states[i].dstColorBlendFactor =
					(VkBlendFactor)p_blend_state.attachments[i].dst_color_blend_factor;
				vk_attachment_states[i].colorBlendOp =
					(VkBlendOp)p_blend_state.attachments[i].color_blend_op;

				vk_attachment_states[i].srcAlphaBlendFactor =
					(VkBlendFactor)p_blend_state.attachments[i].src_alpha_blend_factor;
				vk_attachment_states[i].dstAlphaBlendFactor =
					(VkBlendFactor)p_blend_state.attachments[i].dst_alpha_blend_factor;
				vk_attachment_states[i].alphaBlendOp =
					(VkBlendOp)p_blend_state.attachments[i].alpha_blend_op;

				if (p_blend_state.attachments[i].write_r) {
					vk_attachment_states[i].colorWriteMask = Utils::set_flag(vk_attachment_states[i].colorWriteMask, VK_COLOR_COMPONENT_R_BIT);
				}
				if (p_blend_state.attachments[i].write_g) {
					vk_attachment_states[i].colorWriteMask = Utils::set_flag(vk_attachment_states[i].colorWriteMask, VK_COLOR_COMPONENT_G_BIT);
				}
				if (p_blend_state.attachments[i].write_b) {
					vk_attachment_states[i].colorWriteMask = Utils::set_flag(vk_attachment_states[i].colorWriteMask, VK_COLOR_COMPONENT_B_BIT);
				}
				if (p_blend_state.attachments[i].write_a) {
					vk_attachment_states[i].colorWriteMask = Utils::set_flag(vk_attachment_states[i].colorWriteMask, VK_COLOR_COMPONENT_A_BIT);
				}
			}
		}
	}
	color_blend_state_create_info.attachmentCount = p_color_attachments.size();
	color_blend_state_create_info.pAttachments = vk_attachment_states;

	color_blend_state_create_info.blendConstants[0] = p_blend_state.blend_constant.r;
	color_blend_state_create_info.blendConstants[1] = p_blend_state.blend_constant.g;
	color_blend_state_create_info.blendConstants[2] = p_blend_state.blend_constant.b;
	color_blend_state_create_info.blendConstants[3] = p_blend_state.blend_constant.a;

	// Dynamic state.

	VkPipelineDynamicStateCreateInfo dynamic_state_create_info = {};
	dynamic_state_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;

	static const uint32_t MAX_DYN_STATE_COUNT = 9;
	VkDynamicState* vk_dynamic_states = ALLOCA_ARRAY(VkDynamicState, MAX_DYN_STATE_COUNT);
	uint32_t vk_dynamic_states_count = 0;

	vk_dynamic_states[vk_dynamic_states_count] =
		VK_DYNAMIC_STATE_VIEWPORT; // Viewport and scissor are always dynamic.
	vk_dynamic_states_count++;
	vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_SCISSOR;
	vk_dynamic_states_count++;
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_LINE_WIDTH)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_LINE_WIDTH;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_DEPTH_BIAS)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_DEPTH_BIAS;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_BLEND_CONSTANTS)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_BLEND_CONSTANTS;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_DEPTH_BOUNDS)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_DEPTH_BOUNDS;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_STENCIL_COMPARE_MASK)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_STENCIL_WRITE_MASK)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_STENCIL_WRITE_MASK;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_STENCIL_REFERENCE)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_STENCIL_REFERENCE;
		vk_dynamic_states_count++;
	}
	DEV_ASSERT(vk_dynamic_states_count <= MAX_DYN_STATE_COUNT);

	dynamic_state_create_info.dynamicStateCount = vk_dynamic_states_count;
	dynamic_state_create_info.pDynamicStates = vk_dynamic_states;

	void* graphics_pipeline_nextptr = nullptr;

	if (std::get<5>(fsr_capabilities)) {
		// Fragment shading rate.
		// If FSR is used, this defines how the different FSR types are combined.
		// combinerOps[0] decides how we use the output of pipeline and primitive (drawcall) FSR.
		// combinerOps[1] decides how we use the output of combinerOps[0] and our attachment FSR.

		VkPipelineFragmentShadingRateStateCreateInfoKHR* fsr_create_info =
			ALLOCA_SINGLE(VkPipelineFragmentShadingRateStateCreateInfoKHR);
		*fsr_create_info = {};
		fsr_create_info->sType =
			VK_STRUCTURE_TYPE_PIPELINE_FRAGMENT_SHADING_RATE_STATE_CREATE_INFO_KHR;
		fsr_create_info->fragmentSize = {4, 4};
		fsr_create_info->combinerOps[0] =
			VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR; // We don't use pipeline/primitive FSR so
														   // this really doesn't matter.
		fsr_create_info->combinerOps[1] =
			VK_FRAGMENT_SHADING_RATE_COMBINER_OP_REPLACE_KHR; // Always use the outcome of
															  // attachment FSR if enabled.

		graphics_pipeline_nextptr = fsr_create_info;
	}

	// Finally, pipeline create info.

	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;

	VkGraphicsPipelineCreateInfo pipeline_create_info = {};

	pipeline_create_info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	pipeline_create_info.pNext = graphics_pipeline_nextptr;
	pipeline_create_info.stageCount = std::get<2>(*shader_info).size();

	ERR_FAIL_COND_V_MSG(pipeline_create_info.stageCount == 0, PipelineID(),
		"Can't create Vulkan pipeline without shader module. Make sure shader modules are "
		"destroyed only after all associated pipelines are created.");
	VkPipelineShaderStageCreateInfo* vk_pipeline_stages =
		ALLOCA_ARRAY(VkPipelineShaderStageCreateInfo, std::get<2>(*shader_info).size());

	thread_local std::vector<uint8_t> respv_optimized_data;
	thread_local LocalVector<respv::SpecConstant> respv_spec_constants;
	thread_local LocalVector<VkShaderModule> respv_shader_modules;
	thread_local LocalVector<VkSpecializationMapEntry> specialization_entries;

#if RECORD_PIPELINE_STATISTICS
	thread_local LocalVector<uint64_t> respv_run_time;
	thread_local LocalVector<uint64_t> respv_size;
	uint32_t stage_count = std::get<2>(*shader_info).size();
	respv_run_time.clear();
	respv_size.clear();
	respv_run_time.resize_initialized(stage_count);
	respv_size.resize_initialized(stage_count);
#endif

	respv_shader_modules.clear();
	specialization_entries.clear();

	for (uint32_t i = 0; i < std::get<2>(*shader_info).size(); i++) {
		vk_pipeline_stages[i] = std::get<2>(*shader_info)[i];

		if (p_specialization_constants.size()) {
			bool use_pipeline_spec_constants = true;
			if ((i < std::get<4>(*shader_info).size()) &&
				!std::get<4>(*shader_info)[i].empty()) {
#if RECORD_PIPELINE_STATISTICS
				uint64_t respv_start_time = OS::get_ticks_usec();
#endif
				// Attempt to optimize the shader using re-spirv before relying on the driver.
				respv_spec_constants.resize(p_specialization_constants.size());
				for (uint32_t j = 0; j < p_specialization_constants.size(); j++) {
					respv_spec_constants[j].specId = p_specialization_constants[j].constant_id;
					respv_spec_constants[j].values.resize(1);
					respv_spec_constants[j].values[0] = p_specialization_constants[j].int_value;
				}

				respv::Options respv_options;
#if RESPV_DONT_REMOVE_DEAD_CODE
				respv_options.removeDeadCode = false;
#endif
				if (respv::Optimizer::run(std::get<4>(*shader_info)[i],
						respv_spec_constants.ptr(), respv_spec_constants.size(),
						respv_optimized_data, respv_options)) {
#if RESPV_VERBOSE
					String spec_constants;
					for (uint32_t j = 0; j < p_specialization_constants.size(); j++) {
						spec_constants +=
							vformat("%d: %d", p_specialization_constants[j].constant_id,
								p_specialization_constants[j].int_value);
						if (j < p_specialization_constants.size() - 1) {
							spec_constants += ", ";
						}
					}

					print_line(vformat("re-spirv transformed the shader from %d bytes to %d bytes "
									   "with constants %s (%d).",
						std::get<4>(*shader_info)[i].inlinedSpirvWords.size() *
							sizeof(uint32_t),
						respv_optimized_data.size(), spec_constants, p_shader.id));
#endif

					// Create the shader module with the optimized output.
					VkShaderModule shader_module = VK_NULL_HANDLE;
					VkShaderModuleCreateInfo shader_module_create_info = {};
					shader_module_create_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
					shader_module_create_info.pCode =
						(const uint32_t*)(respv_optimized_data.data());
					shader_module_create_info.codeSize = respv_optimized_data.size();
					VkResult err = vkCreateShaderModule(vk_device, &shader_module_create_info,
						VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SHADER_MODULE),
						&shader_module);
					if (err == VK_SUCCESS) {
						// Replace the module used in the creation info.
						vk_pipeline_stages[i].module = shader_module;
						respv_shader_modules.push_back(shader_module);
						use_pipeline_spec_constants = false;
					}

#if RECORD_PIPELINE_STATISTICS
					respv_run_time[i] = OS::get_ticks_usec() - respv_start_time;
					respv_size[i] = respv_optimized_data.size();
#endif
				}
				else {
#if RESPV_VERBOSE
					print_line("re-spirv failed to optimize the shader.");
#endif
				}
			}

			if (use_pipeline_spec_constants) {
				// Use specialization constants through the driver.
				if (specialization_entries.is_empty()) {
					specialization_entries.resize(p_specialization_constants.size());
					for (uint32_t j = 0; j < p_specialization_constants.size(); j++) {
						specialization_entries[j] = {};
						specialization_entries[j].constantID =
							p_specialization_constants[j].constant_id;
						specialization_entries[j].offset =
							(const char*)&p_specialization_constants[j].int_value -
							(const char*)p_specialization_constants.ptr();
						specialization_entries[j].size = sizeof(uint32_t);
					}
				}

				VkSpecializationInfo* specialization_info = ALLOCA_SINGLE(VkSpecializationInfo);
				*specialization_info = {};
				specialization_info->dataSize =
					p_specialization_constants.size() * sizeof(RDC::PipelineSpecializationConstant);
				specialization_info->pData = p_specialization_constants.ptr();
				specialization_info->mapEntryCount = specialization_entries.size();
				specialization_info->pMapEntries = specialization_entries.ptr();

				vk_pipeline_stages[i].pSpecializationInfo = specialization_info;
			}
		}
	}

	const RenderPassInfo* render_pass = (const RenderPassInfo*)(p_render_pass.id);
	pipeline_create_info.pStages = vk_pipeline_stages;
	pipeline_create_info.pVertexInputState = vertex_input_state_create_info;
	pipeline_create_info.pInputAssemblyState = &input_assembly_create_info;
	pipeline_create_info.pTessellationState = &tessellation_create_info;
	pipeline_create_info.pViewportState = &viewport_state_create_info;
	pipeline_create_info.pRasterizationState = &rasterization_state_create_info;
	pipeline_create_info.pMultisampleState = &multisample_state_create_info;
	pipeline_create_info.pDepthStencilState = &depth_stencil_state_create_info;
	pipeline_create_info.pColorBlendState = &color_blend_state_create_info;
	pipeline_create_info.pDynamicState = &dynamic_state_create_info;
	pipeline_create_info.layout = std::get<7>(*shader_info);
	pipeline_create_info.renderPass = render_pass->first;
	pipeline_create_info.subpass = p_render_subpass;

#if RECORD_PIPELINE_STATISTICS
	uint64_t pipeline_start_time = OS::get_ticks_usec();
#endif

	VkPipeline vk_pipeline = VK_NULL_HANDLE;
	VkResult err =
		vkCreateGraphicsPipelines(vk_device, pipelines_cache_vk_cache, 1, &pipeline_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE), &vk_pipeline);

	// Don't print error for VK_ERROR_UNKNOWN on Adreno 660.
	if (unlikely(err == VK_ERROR_UNKNOWN &&
				 driver_workarounds[1])) {
		return PipelineID();
	}

	ERR_FAIL_COND_V_MSG(err, PipelineID(),
		vformat("Couldn't create Vulkan graphics pipelines (VkResult error %d).", err));

#if RECORD_PIPELINE_STATISTICS
	{
		MutexLock lock(pipeline_statistics_file_access_mutex);
		uint64_t pipeline_creation_time =
			OS::get_ticks_usec() - pipeline_start_time;
		for (uint32_t i = 0; i < std::get<2>(*shader_info).size(); i++) {
			PackedStringArray csv_array = {std::get<0>(*shader_info),
				String::num_uint64(hash_murmur3_buffer(std::get<5>(*shader_info)[i].ptr(),
					std::get<5>(*shader_info)[i].size())),
				String::num_uint64(i), String::num_uint64(respv_size[i] > 0),
				String::num_uint64(std::get<6>(*shader_info)[i]),
				String::num_uint64(
					respv_size[i] > 0 ? respv_size[i] : std::get<5>(*shader_info)[i].size()),
				String::num_uint64(respv_run_time[i] + pipeline_creation_time)};

			pipeline_statistics_file_access->store_csv_line(csv_array);
		}

		pipeline_statistics_file_access->flush();
	}
#endif

	// Destroy any modules created temporarily by re-spirv.
	for (VkShaderModule vk_module : respv_shader_modules) {
		vkDestroyShaderModule(
			vk_device, vk_module, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SHADER_MODULE));
	}

	return PipelineID(vk_pipeline);
}

// RDD::AccelerationStructureFlagBits == VkBuildAccelerationStructureFlagBitsKHR.
static_assert(ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT,
	VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT,
	VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT,
	VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT,
	VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_LOW_MEMORY_BIT,
	VK_BUILD_ACCELERATION_STRUCTURE_LOW_MEMORY_BIT_KHR));

// RDC::AccelerationStructureGeometryBits == VkGeometryFlagsKHR.
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::ACCELERATION_STRUCTURE_GEOMETRY_OPAQUE_BIT, VK_GEOMETRY_OPAQUE_BIT_KHR));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT,
		VK_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT_KHR));

void RenderingDeviceDriverVulkan::command_bind_compute_pipeline(
	CommandBufferID p_cmd_buffer, PipelineID p_pipeline)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdBindPipeline(command_buffer->first, VK_PIPELINE_BIND_POINT_COMPUTE,
		(VkPipeline)p_pipeline.id);
}

void RenderingDeviceDriverVulkan::command_bind_compute_uniform_sets(CommandBufferID p_cmd_buffer,
	VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index,
	uint32_t p_set_count, uint32_t p_dynamic_offsets)
{
	if (p_set_count == 0) {
		return;
	}

	thread_local LocalVector<VkDescriptorSet> sets;
	sets.clear();
	sets.resize(p_set_count);

	uint32_t dynamic_offsets[MAX_DYNAMIC_BUFFERS];
	uint32_t shift = 0u;
	uint32_t curr_dynamic_offset = 0u;

	for (uint32_t i = 0; i < p_set_count; i++) {
		const UniformSetInfo* usi = (const UniformSetInfo*)p_uniform_sets[i].id;

		sets[i] = usi->first.first;

		// At this point this assert should already have been validated.
		DEV_ASSERT(curr_dynamic_offset + usi->second.second.size() <= MAX_DYNAMIC_BUFFERS);

		const uint32_t dynamic_offset_count = usi->second.second.size();
		for (uint32_t j = 0u; j < dynamic_offset_count; ++j) {
			const uint32_t frame_idx = (p_dynamic_offsets >> shift) & 0xFu;
			shift += 4u;
			dynamic_offsets[curr_dynamic_offset++] =
				uint32_t(frame_idx * std::get<3>(*usi->second.second[j]));
		}
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;
	vkCmdBindDescriptorSets(command_buffer->first, VK_PIPELINE_BIND_POINT_COMPUTE,
		std::get<7>(*shader_info), p_first_set_index, p_set_count, &sets[0],
		curr_dynamic_offset, dynamic_offsets);
}

void RenderingDeviceDriverVulkan::command_compute_dispatch(
	CommandBufferID p_cmd_buffer, uint32_t p_x_groups, uint32_t p_y_groups, uint32_t p_z_groups)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdDispatch(command_buffer->first, p_x_groups, p_y_groups, p_z_groups);
}

void RenderingDeviceDriverVulkan::command_compute_dispatch_indirect(
	CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_indirect_buffer.id;
	vkCmdDispatchIndirect(command_buffer->first, std::get<0>(*buf_info), p_offset);
}

RDD::PipelineID RenderingDeviceDriverVulkan::compute_pipeline_create(
	ShaderID p_shader, VectorView<RDC::PipelineSpecializationConstant> p_specialization_constants)
{
	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;

	VkComputePipelineCreateInfo pipeline_create_info = {};
	pipeline_create_info.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
	pipeline_create_info.stage = std::get<2>(*shader_info)[0];
	pipeline_create_info.layout = std::get<7>(*shader_info);

	if (p_specialization_constants.size()) {
		VkSpecializationMapEntry* specialization_map_entries =
			ALLOCA_ARRAY(VkSpecializationMapEntry, p_specialization_constants.size());
		for (uint32_t i = 0; i < p_specialization_constants.size(); i++) {
			specialization_map_entries[i] = {};
			specialization_map_entries[i].constantID = p_specialization_constants[i].constant_id;
			specialization_map_entries[i].offset =
				(const char*)&p_specialization_constants[i].int_value -
				(const char*)p_specialization_constants.ptr();
			specialization_map_entries[i].size = sizeof(uint32_t);
		}

		VkSpecializationInfo* specialization_info = ALLOCA_SINGLE(VkSpecializationInfo);
		*specialization_info = {};
		specialization_info->dataSize =
			p_specialization_constants.size() * sizeof(RDC::PipelineSpecializationConstant);
		specialization_info->pData = p_specialization_constants.ptr();
		specialization_info->mapEntryCount = p_specialization_constants.size();
		specialization_info->pMapEntries = specialization_map_entries;

		pipeline_create_info.stage.pSpecializationInfo = specialization_info;
	}

	VkPipeline vk_pipeline = VK_NULL_HANDLE;
	VkResult err =
		vkCreateComputePipelines(vk_device, pipelines_cache_vk_cache, 1, &pipeline_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE), &vk_pipeline);
	ERR_FAIL_COND_V_MSG(err, PipelineID(),
		vformat("Couldn't create Vulkan compute pipelines (VkResult error %d).", err));

	return PipelineID(vk_pipeline);
}

RDD::QueryPoolID RenderingDeviceDriverVulkan::timestamp_query_pool_create(uint32_t p_query_count)
{
	VkQueryPoolCreateInfo query_pool_create_info = {};
	query_pool_create_info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
	query_pool_create_info.queryType = VK_QUERY_TYPE_TIMESTAMP;
	query_pool_create_info.queryCount = p_query_count;

	VkQueryPool vk_query_pool = VK_NULL_HANDLE;
	vkCreateQueryPool(vk_device, &query_pool_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_QUERY_POOL), &vk_query_pool);
	return RDD::QueryPoolID(vk_query_pool);
}

void RenderingDeviceDriverVulkan::timestamp_query_pool_free(QueryPoolID p_pool_id)
{
	vkDestroyQueryPool(vk_device, (VkQueryPool)p_pool_id.id,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_QUERY_POOL));
}

void RenderingDeviceDriverVulkan::timestamp_query_pool_get_results(
	QueryPoolID p_pool_id, uint32_t p_query_count, uint64_t* r_results)
{
	vkGetQueryPoolResults(vk_device, (VkQueryPool)p_pool_id.id, 0, p_query_count,
		sizeof(uint64_t) * p_query_count, r_results, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
}

uint64_t RenderingDeviceDriverVulkan::timestamp_query_result_to_time(uint64_t p_result)
{
	// This sucks because timestampPeriod multiplier is a float, while the timestamp is 64 bits
	// nanosecs. So, in cases like nvidia which give you enormous numbers and 1 as multiplier,
	// multiplying is next to impossible. Need to do 128 bits fixed point multiplication to get the
	// right value.

	auto mult64to128 = [](uint64_t u, uint64_t v, uint64_t& h, uint64_t& l) {
		uint64_t u1 = (u & 0xffffffff);
		uint64_t v1 = (v & 0xffffffff);
		uint64_t t = (u1 * v1);
		uint64_t w3 = (t & 0xffffffff);
		uint64_t k = (t >> 32);

		u >>= 32;
		t = (u * v1) + k;
		k = (t & 0xffffffff);
		uint64_t w1 = (t >> 32);

		v >>= 32;
		t = (u1 * v) + k;
		k = (t >> 32);

		h = (u * v) + w1 + k;
		l = (t << 32) + w3;
	};

	uint64_t shift_bits = 16;
	uint64_t h = 0, l = 0;
	mult64to128(p_result,
		uint64_t(
			double(physical_device_properties.limits.timestampPeriod) * double(1 << shift_bits)),
		h, l);
	l >>= shift_bits;
	l = Utils::set_flag(l, (h << (64 - shift_bits)));

	return l;
}

void RenderingDeviceDriverVulkan::command_timestamp_query_pool_reset(
	CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_query_count)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdResetQueryPool(
		command_buffer->first, (VkQueryPool)p_pool_id.id, 0, p_query_count);
}

void RenderingDeviceDriverVulkan::command_timestamp_write(
	CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_index)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdWriteTimestamp(command_buffer->first, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
		(VkQueryPool)p_pool_id.id, p_index);
}

void RenderingDeviceDriverVulkan::command_begin_label(
	CommandBufferID p_cmd_buffer, const char* p_label_name, const Color& p_color)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (!functions.CmdBeginDebugUtilsLabelEXT) {
		if (functions.CmdDebugMarkerBeginEXT) {
			// Debug marker extensions.
			VkDebugMarkerMarkerInfoEXT marker;
			marker.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
			marker.pNext = nullptr;
			marker.pMarkerName = p_label_name;
			marker.color[0] = p_color[0];
			marker.color[1] = p_color[1];
			marker.color[2] = p_color[2];
			marker.color[3] = p_color[3];
			functions.CmdDebugMarkerBeginEXT(command_buffer->first, &marker);
		}
		return;
	}
	VkDebugUtilsLabelEXT label;
	label.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
	label.pNext = nullptr;
	label.pLabelName = p_label_name;
	label.color[0] = p_color[0];
	label.color[1] = p_color[1];
	label.color[2] = p_color[2];
	label.color[3] = p_color[3];
	functions.CmdBeginDebugUtilsLabelEXT(command_buffer->first, &label);
}

void RenderingDeviceDriverVulkan::command_end_label(CommandBufferID p_cmd_buffer)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (!functions.CmdEndDebugUtilsLabelEXT) {
		if (functions.CmdDebugMarkerEndEXT) {
			// Debug marker extensions.
			functions.CmdDebugMarkerEndEXT(command_buffer->first);
		}
		return;
	}
	functions.CmdEndDebugUtilsLabelEXT(command_buffer->first);
}

void RenderingDeviceDriverVulkan::command_insert_breadcrumb(
	CommandBufferID p_cmd_buffer, uint32_t p_data)
{
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	if (p_data == RDC::BreadcrumbMarker::NONE) {
		return;
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	if (Engine::is_accurate_breadcrumbs_enabled()) {
		// Force a full barrier so commands are not executed in parallel.
		// This will mean that the last breadcrumb to see was actually the
		// last (group of) command to be executed (hence, the one causing the crash).
		VkMemoryBarrier memoryBarrier;
		memoryBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
		memoryBarrier.pNext = nullptr;
		memoryBarrier.srcAccessMask =
			VK_ACCESS_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_INDEX_READ_BIT |
			VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_UNIFORM_READ_BIT |
			VK_ACCESS_INPUT_ATTACHMENT_READ_BIT | VK_ACCESS_SHADER_READ_BIT |
			VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
			VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT |
			VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_HOST_READ_BIT | VK_ACCESS_HOST_WRITE_BIT;
		memoryBarrier.dstAccessMask =
			VK_ACCESS_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_INDEX_READ_BIT |
			VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_UNIFORM_READ_BIT |
			VK_ACCESS_INPUT_ATTACHMENT_READ_BIT | VK_ACCESS_SHADER_READ_BIT |
			VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
			VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT |
			VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_HOST_READ_BIT | VK_ACCESS_HOST_WRITE_BIT;

		vkCmdPipelineBarrier(command_buffer->first, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
			VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1u, &memoryBarrier, 0u, nullptr, 0u, nullptr);
	}

	// We write to a circular buffer. If you're getting barrier sync errors here,
	// increase the value of BREADCRUMB_BUFFER_ENTRIES.
	vkCmdFillBuffer(command_buffer->first,
		std::get<0>(*((BufferInfo*)breadcrumb_buffer.id)), breadcrumb_offset, sizeof(uint32_t),
		breadcrumb_id++);
	vkCmdFillBuffer(command_buffer->first,
		std::get<0>(*((BufferInfo*)breadcrumb_buffer.id)), breadcrumb_offset + sizeof(uint32_t),
		sizeof(uint32_t), p_data);
	breadcrumb_offset += sizeof(uint32_t) * 2u;
	if (breadcrumb_offset >= BREADCRUMB_BUFFER_ENTRIES * sizeof(uint32_t) * 2u) {
		breadcrumb_offset = 0u;
	}
#endif
}

void RenderingDeviceDriverVulkan::on_device_lost() const
{
	if (device_functions_GetDeviceFaultInfoEXT == nullptr) {
		_err_print_error(FUNCTION_STR, __FILE__, __LINE__, "VK_EXT_device_fault not available.");
		return;
	}

	VkDeviceFaultCountsEXT fault_counts = {};
	fault_counts.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_COUNTS_EXT;
	VkResult vkres = device_functions_GetDeviceFaultInfoEXT(vk_device, &fault_counts, nullptr);

	if (vkres != VK_SUCCESS) {
		_err_print_error(FUNCTION_STR, __FILE__, __LINE__,
			"vkGetDeviceFaultInfoEXT returned " + itos(vkres) +
				" when getting fault count, skipping VK_EXT_device_fault report...");
		return;
	}

	String err_msg;
	VkDeviceFaultInfoEXT fault_info = {};
	fault_info.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_INFO_EXT;
	fault_info.pVendorInfos =
		fault_counts.vendorInfoCount
			? (VkDeviceFaultVendorInfoEXT*)memalloc(
				  fault_counts.vendorInfoCount * sizeof(VkDeviceFaultVendorInfoEXT))
			: nullptr;
	fault_info.pAddressInfos =
		fault_counts.addressInfoCount
			? (VkDeviceFaultAddressInfoEXT*)memalloc(
				  fault_counts.addressInfoCount * sizeof(VkDeviceFaultAddressInfoEXT))
			: nullptr;
	fault_counts.vendorBinarySize = 0;
	vkres = device_functions_GetDeviceFaultInfoEXT(vk_device, &fault_counts, &fault_info);
	if (vkres != VK_SUCCESS) {
		_err_print_error(FUNCTION_STR, __FILE__, __LINE__,
			"vkGetDeviceFaultInfoEXT returned " + itos(vkres) +
				" when getting fault info, skipping VK_EXT_device_fault report...");
	}
	else {
		err_msg += "** Report from VK_EXT_device_fault **";
		err_msg += "\nDescription: " + String(fault_info.description);
		err_msg += "\nVendor infos:";
		for (uint32_t vd = 0; vd < fault_counts.vendorInfoCount; ++vd) {
			const VkDeviceFaultVendorInfoEXT* vendor_info = &fault_info.pVendorInfos[vd];
			err_msg += "\nInfo " + itos(vd);
			err_msg += "\n   Description: " + String(vendor_info->description);
			err_msg += "\n   Fault code : " + itos(vendor_info->vendorFaultCode);
			err_msg += "\n   Fault data : " + itos(vendor_info->vendorFaultData);
		}

		static constexpr const char* addressTypeNames[] = {
			"NONE",
			"READ_INVALID",
			"WRITE_INVALID",
			"EXECUTE_INVALID",
			"INSTRUCTION_POINTER_UNKNOWN",
			"INSTRUCTION_POINTER_INVALID",
			"INSTRUCTION_POINTER_FAULT",
		};
		err_msg += "\nAddresses info:";
		for (uint32_t ad = 0; ad < fault_counts.addressInfoCount; ++ad) {
			const VkDeviceFaultAddressInfoEXT* addr_info = &fault_info.pAddressInfos[ad];
			// From
			// https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkDeviceFaultAddressInfoEXT.html
			const VkDeviceAddress lower =
				(addr_info->reportedAddress & ~(addr_info->addressPrecision - 1));
			const VkDeviceAddress upper =
				(addr_info->reportedAddress | (addr_info->addressPrecision - 1));
			err_msg += "\nInfo " + itos(ad);
			err_msg += "\n   Type            : " + String(addressTypeNames[addr_info->addressType]);
			err_msg += "\n   Reported address: " + itos(addr_info->reportedAddress);
			err_msg += "\n   Lower address   : " + itos(lower);
			err_msg += "\n   Upper address   : " + itos(upper);
			err_msg += "\n   Precision       : " + itos(addr_info->addressPrecision);
		}
	}

	_err_print_error(FUNCTION_STR, __FILE__, __LINE__, err_msg);

	if (fault_info.pVendorInfos) {
		memfree(fault_info.pVendorInfos);
	}
	if (fault_info.pAddressInfos) {
		memfree(fault_info.pAddressInfos);
	}

	_err_print_error(
		FUNCTION_STR, __FILE__, __LINE__, context_driver->get_driver_and_device_memory_report());
}

void RenderingDeviceDriverVulkan::print_lost_device_info()
{
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	{
		String error_msg =
			"Printing last known breadcrumbs in reverse order (last executed first).";
		if (!Engine::is_accurate_breadcrumbs_enabled()) {
			error_msg += "\nSome of them might be inaccurate. Try running with "
						 "--accurate-breadcrumbs for precise information.";
		}
		_err_print_error(FUNCTION_STR, __FILE__, __LINE__, error_msg);
	}

	uint8_t* breadcrumb_ptr = nullptr;
	VkResult map_result = VK_SUCCESS;

	vmaFlushAllocation(allocator, std::get<1>(*((BufferInfo*)breadcrumb_buffer.id)), 0,
		BREADCRUMB_BUFFER_ENTRIES * sizeof(uint32_t) * 2u);
	vmaInvalidateAllocation(allocator, std::get<1>(*((BufferInfo*)breadcrumb_buffer.id)), 0,
		BREADCRUMB_BUFFER_ENTRIES * sizeof(uint32_t) * 2u);
	{
		void* ptr = nullptr;
		map_result =
			vmaMapMemory(allocator, std::get<1>(*((BufferInfo*)breadcrumb_buffer.id)), &ptr);
		breadcrumb_ptr = reinterpret_cast<uint8_t*>(ptr);
	}

	if (breadcrumb_ptr && map_result == VK_SUCCESS) {
		uint32_t last_breadcrumb_offset = 0;
		{
			_err_print_error_asap(
				"Searching last breadcrumb. We've sent up to ID: " + itos(breadcrumb_id - 1u));

			// Scan the whole buffer to find the offset with the highest ID.
			// That means that was the last one to be written.
			//
			// We use "breadcrumb_id - id" to account for wraparound.
			// e.g. breadcrumb_id = 2 and id = 4294967294; then 2 - 4294967294 = 4.
			// The one with the smallest difference is the closest to breadcrumb_id, which means
			// it's the last written command.
			uint32_t biggest_id = 0u;
			uint32_t smallest_id_diff = std::numeric_limits<uint32_t>::max();
			const uint32_t* breadcrumb_ptr32 = reinterpret_cast<const uint32_t*>(breadcrumb_ptr);
			for (size_t i = 0u; i < BREADCRUMB_BUFFER_ENTRIES; ++i) {
				const uint32_t id = breadcrumb_ptr32[i * 2u];
				const uint32_t id_diff = breadcrumb_id - id;
				if (id_diff < smallest_id_diff) {
					biggest_id = i;
					smallest_id_diff = id_diff;
				}
			}

			_err_print_error_asap(
				"Last breadcrumb ID found: " + itos(breadcrumb_ptr32[biggest_id * 2u]));

			last_breadcrumb_offset = biggest_id * sizeof(uint32_t) * 2u;
		}

		const size_t entries_to_print = 8u; // Note: The value is arbitrary.
		for (size_t i = 0u; i < entries_to_print; ++i) {
			const uint32_t last_breadcrumb = *reinterpret_cast<uint32_t*>(
				breadcrumb_ptr + last_breadcrumb_offset + sizeof(uint32_t));
			const uint32_t phase = last_breadcrumb & uint32_t(~((1 << 16) - 1));
			const uint32_t user_data = last_breadcrumb & ((1 << 16) - 1);
			String error_msg = "Last known breadcrumb: ";

			switch (phase) {
			case RDC::BreadcrumbMarker::ALPHA_PASS:
				error_msg += "ALPHA_PASS";
				break;
			case RDC::BreadcrumbMarker::BLIT_PASS:
				error_msg += "BLIT_PASS";
				break;
			case RDC::BreadcrumbMarker::DEBUG_PASS:
				error_msg += "DEBUG_PASS";
				break;
			case RDC::BreadcrumbMarker::LIGHTMAPPER_PASS:
				error_msg += "LIGHTMAPPER_PASS";
				break;
			case RDC::BreadcrumbMarker::OPAQUE_PASS:
				error_msg += "OPAQUE_PASS";
				break;
			case RDC::BreadcrumbMarker::POST_PROCESSING_PASS:
				error_msg += "POST_PROCESSING_PASS";
				break;
			case RDC::BreadcrumbMarker::REFLECTION_PROBES:
				error_msg += "REFLECTION_PROBES";
				break;
			case RDC::BreadcrumbMarker::SHADOW_PASS_CUBE:
				error_msg += "SHADOW_PASS_CUBE";
				break;
			case RDC::BreadcrumbMarker::SHADOW_PASS_DIRECTIONAL:
				error_msg += "SHADOW_PASS_DIRECTIONAL";
				break;
			case RDC::BreadcrumbMarker::SKY_PASS:
				error_msg += "SKY_PASS";
				break;
			case RDC::BreadcrumbMarker::TRANSPARENT_PASS:
				error_msg += "TRANSPARENT_PASS";
				break;
			case RDC::BreadcrumbMarker::UI_PASS:
				error_msg += "UI_PASS";
				break;
			default:
				error_msg += "UNKNOWN_BREADCRUMB(" + itos((uint32_t)phase) + ')';
				break;
			}

			if (user_data != 0) {
				error_msg += " | User data: " + itos(user_data);
			}

			_err_print_error_asap(error_msg);

			if (last_breadcrumb_offset == 0u) {
				// Decrement last_breadcrumb_idx, wrapping underflow.
				last_breadcrumb_offset = BREADCRUMB_BUFFER_ENTRIES * sizeof(uint32_t) * 2u;
			}
			last_breadcrumb_offset -= sizeof(uint32_t) * 2u;
		}

		vmaUnmapMemory(allocator, std::get<1>(*((BufferInfo*)breadcrumb_buffer.id)));
		breadcrumb_ptr = nullptr;
	}
	else {
		_err_print_error(FUNCTION_STR, __FILE__, __LINE__,
			"Couldn't map breadcrumb buffer. VkResult = " + itos(map_result));
	}
#endif
	on_device_lost();
}

inline String RenderingDeviceDriverVulkan::get_vulkan_result(VkResult err)
{
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	if (err == VK_ERROR_OUT_OF_HOST_MEMORY) {
		return "VK_ERROR_OUT_OF_HOST_MEMORY";
	}
	else if (err == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
		return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
	}
	else if (err == VK_ERROR_DEVICE_LOST) {
		return "VK_ERROR_DEVICE_LOST";
	}
	else if (err == VK_ERROR_SURFACE_LOST_KHR) {
		return "VK_ERROR_SURFACE_LOST_KHR";
	}
	else if (err == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT) {
		return "VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT";
	}
#endif
	return itos(err);
}

void RenderingDeviceDriverVulkan::begin_segment(uint32_t p_frame_index, uint32_t p_frames_drawn)
{
	// Per-frame segments are not required in Vulkan.
}

void RenderingDeviceDriverVulkan::end_segment()
{
	// Per-frame segments are not required in Vulkan.
}

void RenderingDeviceDriverVulkan::set_object_name(
	ObjectType p_type, ID p_driver_id, const String& p_name)
{
	switch (p_type) {
	case OBJECT_TYPE_TEXTURE: {
		const TextureInfo* tex_info = (const TextureInfo*)p_driver_id.id;
		if (tex_info->alloc_handle) {
			_set_object_name(
				VK_OBJECT_TYPE_IMAGE, (uint64_t)tex_info->vk_view_create_info.image, p_name);
		}
		_set_object_name(VK_OBJECT_TYPE_IMAGE_VIEW, (uint64_t)tex_info->vk_view, p_name + " View");
	} break;
	case OBJECT_TYPE_SAMPLER: {
		_set_object_name(VK_OBJECT_TYPE_SAMPLER, p_driver_id.id, p_name);
	} break;
	case OBJECT_TYPE_BUFFER: {
		const BufferInfo* buf_info = (const BufferInfo*)p_driver_id.id;
		_set_object_name(VK_OBJECT_TYPE_BUFFER, (uint64_t)std::get<0>(*buf_info), p_name);
		if (std::get<4>(*buf_info)) {
			_set_object_name(
				VK_OBJECT_TYPE_BUFFER_VIEW, (uint64_t)std::get<4>(*buf_info), p_name + " View");
		}
	} break;
	case OBJECT_TYPE_SHADER: {
		const ShaderInfo* shader_info = (const ShaderInfo*)p_driver_id.id;
		for (uint32_t i = 0; i < std::get<3>(*shader_info).size(); i++) {
			_set_object_name(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT,
				(uint64_t)std::get<3>(*shader_info)[i], p_name);
		}
		_set_object_name(VK_OBJECT_TYPE_PIPELINE_LAYOUT, (uint64_t)std::get<7>(*shader_info),
			p_name + " Pipeline Layout");
	} break;
	case OBJECT_TYPE_UNIFORM_SET: {
		const UniformSetInfo* usi = (const UniformSetInfo*)p_driver_id.id;
		_set_object_name(VK_OBJECT_TYPE_DESCRIPTOR_SET, (uint64_t)usi->first.first, p_name);
	} break;
	case OBJECT_TYPE_PIPELINE: {
		_set_object_name(VK_OBJECT_TYPE_PIPELINE, (uint64_t)p_driver_id.id, p_name);
	} break;
	case OBJECT_TYPE_ACCELERATION_STRUCTURE: {
		DEV_ASSERT(false);
	} break;
	case OBJECT_TYPE_RAYTRACING_PIPELINE: {
		_set_object_name(VK_OBJECT_TYPE_PIPELINE, (uint64_t)p_driver_id.id, p_name);
	} break;
	default: {
		DEV_ASSERT(false);
	}
	}
}

uint64_t RenderingDeviceDriverVulkan::get_resource_native_handle(
	RDC::DriverResource p_type, ID p_driver_id)
{
	switch (p_type) {
	case RDC::DRIVER_RESOURCE_LOGICAL_DEVICE: {
		return (uint64_t)vk_device;
	}
	case RDC::DRIVER_RESOURCE_PHYSICAL_DEVICE: {
		return (uint64_t)physical_device;
	}
	case RDC::DRIVER_RESOURCE_TOPMOST_OBJECT: {
		return (uint64_t)context_driver->instance_get();
	}
	case RDC::DRIVER_RESOURCE_COMMAND_QUEUE: {
		const CommandQueue* queue_info = (const CommandQueue*)p_driver_id.id;
		return (uint64_t)queue_families[std::get<6>(*queue_info)][std::get<7>(*queue_info)].first.first;
	}
	case RDC::DRIVER_RESOURCE_QUEUE_FAMILY: {
		return uint32_t(p_driver_id.id) - 1;
	}
	case RDC::DRIVER_RESOURCE_TEXTURE: {
		const TextureInfo* tex_info = (const TextureInfo*)p_driver_id.id;
		return (uint64_t)tex_info->vk_view_create_info.image;
	}
	case RDC::DRIVER_RESOURCE_TEXTURE_VIEW: {
		const TextureInfo* tex_info = (const TextureInfo*)p_driver_id.id;
		return (uint64_t)tex_info->vk_view;
	}
	case RDC::DRIVER_RESOURCE_TEXTURE_DATA_FORMAT: {
		const TextureInfo* tex_info = (const TextureInfo*)p_driver_id.id;
		return (uint64_t)tex_info->vk_view_create_info.format;
	}
	case RDC::DRIVER_RESOURCE_SAMPLER:
	case RDC::DRIVER_RESOURCE_UNIFORM_SET:
	case RDC::DRIVER_RESOURCE_BUFFER:
	case RDC::DRIVER_RESOURCE_COMPUTE_PIPELINE:
	case RDC::DRIVER_RESOURCE_RENDER_PIPELINE: {
		return p_driver_id.id;
	}
	default: {
		return 0;
	}
	}
}

uint64_t RenderingDeviceDriverVulkan::get_total_memory_used()
{
	const VkPhysicalDeviceMemoryProperties* memory_properties = nullptr;
	vmaGetMemoryProperties(allocator, &memory_properties);

	VmaBudget* budgets = ALLOCA_ARRAY(VmaBudget, memory_properties->memoryHeapCount);
	vmaGetHeapBudgets(allocator, budgets);

	uint64_t total_memory_used = 0;
	for (uint32_t i = 0; i < memory_properties->memoryHeapCount; i++) {
		total_memory_used += budgets[i].statistics.allocationBytes;
	}

	return total_memory_used;
}

uint64_t RenderingDeviceDriverVulkan::get_lazily_memory_used()
{
	return vmaCalculateLazilyAllocatedBytes(allocator);
}

uint64_t RenderingDeviceDriverVulkan::limit_get(RDC::Limit p_limit)
{
	const VkPhysicalDeviceLimits& limits = physical_device_properties.limits;
	uint64_t safe_unbounded = ((uint64_t)1 << 30);
	switch (p_limit) {
	case RDC::LIMIT_MAX_BOUND_UNIFORM_SETS:
		return limits.maxBoundDescriptorSets;
	case RDC::LIMIT_MAX_FRAMEBUFFER_COLOR_ATTACHMENTS:
		return limits.maxColorAttachments;
	case RDC::LIMIT_MAX_TEXTURES_PER_UNIFORM_SET:
		return limits.maxDescriptorSetSampledImages;
	case RDC::LIMIT_MAX_SAMPLERS_PER_UNIFORM_SET:
		return limits.maxDescriptorSetSamplers;
	case RDC::LIMIT_MAX_STORAGE_BUFFERS_PER_UNIFORM_SET:
		return limits.maxDescriptorSetStorageBuffers;
	case RDC::LIMIT_MAX_STORAGE_IMAGES_PER_UNIFORM_SET:
		return limits.maxDescriptorSetStorageImages;
	case RDC::LIMIT_MAX_UNIFORM_BUFFERS_PER_UNIFORM_SET:
		return limits.maxDescriptorSetUniformBuffers;
	case RDC::LIMIT_MAX_DRAW_INDEXED_INDEX:
		return limits.maxDrawIndexedIndexValue;
	case RDC::LIMIT_MAX_FRAMEBUFFER_HEIGHT:
		return limits.maxFramebufferHeight;
	case RDC::LIMIT_MAX_FRAMEBUFFER_WIDTH:
		return limits.maxFramebufferWidth;
	case RDC::LIMIT_MAX_TEXTURE_ARRAY_LAYERS:
		return limits.maxImageArrayLayers;
	case RDC::LIMIT_MAX_TEXTURE_SIZE_1D:
		return limits.maxImageDimension1D;
	case RDC::LIMIT_MAX_TEXTURE_SIZE_2D:
		return limits.maxImageDimension2D;
	case RDC::LIMIT_MAX_TEXTURE_SIZE_3D:
		return limits.maxImageDimension3D;
	case RDC::LIMIT_MAX_TEXTURE_SIZE_CUBE:
		return limits.maxImageDimensionCube;
	case RDC::LIMIT_MAX_TEXTURES_PER_SHADER_STAGE:
		return limits.maxPerStageDescriptorSampledImages;
	case RDC::LIMIT_MAX_SAMPLERS_PER_SHADER_STAGE:
		return limits.maxPerStageDescriptorSamplers;
	case RDC::LIMIT_MAX_STORAGE_BUFFERS_PER_SHADER_STAGE:
		return limits.maxPerStageDescriptorStorageBuffers;
	case RDC::LIMIT_MAX_STORAGE_IMAGES_PER_SHADER_STAGE:
		return limits.maxPerStageDescriptorStorageImages;
	case RDC::LIMIT_MAX_UNIFORM_BUFFERS_PER_SHADER_STAGE:
		return limits.maxPerStageDescriptorUniformBuffers;
	case RDC::LIMIT_MAX_PUSH_CONSTANT_SIZE:
		return limits.maxPushConstantsSize;
	case RDC::LIMIT_MAX_UNIFORM_BUFFER_SIZE:
		return limits.maxUniformBufferRange;
	case RDC::LIMIT_MAX_VERTEX_INPUT_ATTRIBUTE_OFFSET:
		return limits.maxVertexInputAttributeOffset;
	case RDC::LIMIT_MAX_VERTEX_INPUT_ATTRIBUTES:
		return limits.maxVertexInputAttributes;
	case RDC::LIMIT_MAX_VERTEX_INPUT_BINDINGS:
		return limits.maxVertexInputBindings;
	case RDC::LIMIT_MAX_VERTEX_INPUT_BINDING_STRIDE:
		return limits.maxVertexInputBindingStride;
	case RDC::LIMIT_MIN_UNIFORM_BUFFER_OFFSET_ALIGNMENT:
		return limits.minUniformBufferOffsetAlignment;
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_X:
		return limits.maxComputeWorkGroupCount[0];
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Y:
		return limits.maxComputeWorkGroupCount[1];
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Z:
		return limits.maxComputeWorkGroupCount[2];
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_INVOCATIONS:
		return limits.maxComputeWorkGroupInvocations;
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_X:
		return limits.maxComputeWorkGroupSize[0];
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_Y:
		return limits.maxComputeWorkGroupSize[1];
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_Z:
		return limits.maxComputeWorkGroupSize[2];
	case RDC::LIMIT_MAX_COMPUTE_SHARED_MEMORY_SIZE:
		return limits.maxComputeSharedMemorySize;
	case RDC::LIMIT_MAX_VIEWPORT_DIMENSIONS_X:
		return limits.maxViewportDimensions[0];
	case RDC::LIMIT_MAX_VIEWPORT_DIMENSIONS_Y:
		return limits.maxViewportDimensions[1];
	case RDC::LIMIT_SUBGROUP_SIZE:
		return subgroup_capabilities_size;
	case RDC::LIMIT_SUBGROUP_MIN_SIZE:
		return subgroup_capabilities_min_size;
	case RDC::LIMIT_SUBGROUP_MAX_SIZE:
		return subgroup_capabilities_max_size;
	case RDC::LIMIT_SUBGROUP_IN_SHADERS:
		return subgroup_capabilities_supported_stages_flags_rd();
	case RDC::LIMIT_SUBGROUP_OPERATIONS:
		return subgroup_capabilities_supported_operations_flags_rd();
	case RDC::LIMIT_MAX_SHADER_VARYINGS:
		// The Vulkan spec states that built in varyings like gl_FragCoord should count against
		// this, but in practice, that doesn't seem to be the case. The validation layers don't even
		// complain.
		return MIN(limits.maxVertexOutputComponents / 4, limits.maxFragmentInputComponents / 4);
	default: {
#ifdef DEV_ENABLED
		WARN_PRINT("Returning maximum value for unknown limit " + itos(p_limit) + ".");
#endif
		return safe_unbounded;
	}
	}
}

uint64_t RenderingDeviceDriverVulkan::api_trait_get(ApiTrait p_trait)
{
	switch (p_trait) {
	case API_TRAIT_TEXTURE_TRANSFER_ALIGNMENT:
		return (uint64_t)MAX(
			(uint64_t)16, physical_device_properties.limits.optimalBufferCopyOffsetAlignment);
	case API_TRAIT_SHADER_CHANGE_INVALIDATION:
		return (uint64_t)SHADER_CHANGE_INVALIDATION_INCOMPATIBLE_SETS_PLUS_CASCADE;
	case API_TRAIT_ACCELERATION_STRUCTURE_INSTANCE_SIZE:
		return sizeof(VkAccelerationStructureInstanceKHR);
	case API_TRAIT_SHADER_GROUP_HANDLE_SIZE:
		return raytracing_capabilities_shader_group_handle_size;
	case API_TRAIT_SHADER_GROUP_HANDLE_ALIGNMENT:
		return raytracing_capabilities_shader_group_handle_alignment;
	case API_TRAIT_SHADER_GROUP_BASE_ALIGNMENT:
		return raytracing_capabilities_shader_group_base_alignment;
	default:
		return RenderingDeviceDriver::api_trait_get(p_trait);
	}
}

bool RenderingDeviceDriverVulkan::has_feature(RDC::Features p_feature)
{
	switch (p_feature) {
	case RDC::SUPPORTS_HALF_FLOAT:
		return shader_capabilities_shader_float16_is_supported &&
			   physical_device_features.shaderInt16 &&
			   storage_buffer_capabilities_storage_buffer_16_bit_access_is_supported;
	case RDC::SUPPORTS_FRAGMENT_SHADER_WITH_ONLY_SIDE_EFFECTS:
		return true;
	case RDC::SUPPORTS_BUFFER_DEVICE_ADDRESS:
		return buffer_device_address_support;
	case RDC::SUPPORTS_IMAGE_ATOMIC_32_BIT:
#if (defined(MACOS_ENABLED) || defined(APPLE_EMBEDDED_ENABLED))
		// MoltenVK has previously had issues with 32-bit atomics on images.
		return false;
#else
		return true;
#endif
	case RDC::SUPPORTS_VULKAN_MEMORY_MODEL:
		return vulkan_memory_model_support && vulkan_memory_model_device_scope_support;
	case RDC::SUPPORTS_FRAMEBUFFER_DEPTH_RESOLVE:
		return framebuffer_depth_resolve;
	case RDC::SUPPORTS_POINT_SIZE:
		return true;
	case RDC::SUPPORTS_RAY_QUERY:
		return acceleration_structure_capabilities_acceleration_structure_support &&
			   ray_query_support;
	case RDC::SUPPORTS_RAYTRACING_PIPELINE:
		return acceleration_structure_capabilities_acceleration_structure_support &&
			   raytracing_capabilities_raytracing_pipeline_support;
	case RDC::SUPPORTS_HDR_OUTPUT:
#if defined(WINDOWS_ENABLED)
		// When using a Vulkan swapchain on Windows, some configurations
		// involving integrated GPU hardware do not function correctly
		// with HDR output.
		return false;
#elif defined(APPLE_EMBEDDED_ENABLED)
		// HDR output with Vulkan currently does not function correctly on iOS. (Tested on iPhone 13
		// Pro, iOS 26.3.1(a))
		return false;
#else
		return context_driver->is_colorspace_supported();
#endif // defined(WINDOWS_ENABLED)
	default:
		return false;
	}
}

const RDD::MultiviewCapabilities& RenderingDeviceDriverVulkan::get_multiview_capabilities()
{
	return multiview_capabilities;
}

const RDD::FragmentShadingRateCapabilities&
RenderingDeviceDriverVulkan::get_fragment_shading_rate_capabilities()
{
	return fsr_capabilities;
}

const RDD::FragmentDensityMapCapabilities&
RenderingDeviceDriverVulkan::get_fragment_density_map_capabilities()
{
	return fdm_capabilities;
}

String RenderingDeviceDriverVulkan::get_api_name() const { return "Vulkan"; }

String RenderingDeviceDriverVulkan::get_api_version() const
{
	uint32_t api_version = physical_device_properties.apiVersion;
	return vformat("%d.%d.%d", VK_API_VERSION_MAJOR(api_version), VK_API_VERSION_MINOR(api_version),
		VK_API_VERSION_PATCH(api_version));
}

String RenderingDeviceDriverVulkan::get_pipeline_cache_uuid() const { return pipeline_cache_id; }

const RDD::Capabilities& RenderingDeviceDriverVulkan::get_capabilities() const
{
	return device_capabilities;
}

const RenderingShaderContainerFormat&
RenderingDeviceDriverVulkan::get_shader_container_format() const
{
	return shader_container_format;
}

bool RenderingDeviceDriverVulkan::is_composite_alpha_supported(CommandQueueID p_queue) const
{
	if (has_comp_alpha.has((uint64_t)p_queue.id)) {
		return has_comp_alpha[(uint64_t)p_queue.id];
	}
	return false;
}

RDC::DriverWorkarounds RenderingDeviceDriverVulkan::get_driver_workarounds() const
{
	return driver_workarounds;
}

RenderingDeviceDriverVulkan::RenderingDeviceDriverVulkan(
	RenderingContextDriverVulkan* p_context_driver)
{
	DEV_ASSERT(p_context_driver != nullptr);
	context_driver = p_context_driver;
}

RenderingDeviceDriverVulkan::~RenderingDeviceDriverVulkan()
{
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	if (breadcrumb_buffer != BufferID()) {
		buffer_free(breadcrumb_buffer);
	}
#endif

	while (small_allocs_pools.size()) {
		HashMap<uint32_t, VmaPool>::Iterator E = small_allocs_pools.begin();
		vmaDestroyPool(allocator, E->value);
		small_allocs_pools.remove(E);
	}
	vmaDestroyAllocator(allocator);

	// Destroy linearly allocated descriptor pools.
	for (KeyValue<int, DescriptorSetPools>& pool_map : linear_descriptor_set_pools) {
		for (KeyValue<DescriptorSetPoolKey, HashMap<VkDescriptorPool, uint32_t>> pools :
			pool_map.value) {
			for (KeyValue<VkDescriptorPool, uint32_t> descriptor_pool : pools.value) {
				vkDestroyDescriptorPool(vk_device, descriptor_pool.key,
					VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_POOL));
			}
		}
	}

	if (vk_device != VK_NULL_HANDLE) {
		vkDestroyDevice(vk_device, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DEVICE));
	}
}

#ifdef ARRAY_SIZE
#undef ARRAY_SIZE
#endif
#ifdef VULKAN_RAYTRACING_ENABLED
#undef VULKAN_RAYTRACING_ENABLED
#endif
#ifdef PRINT_NATIVE_COMMANDS
#undef PRINT_NATIVE_COMMANDS
#endif
#ifdef RESPV_ENABLED
#undef RESPV_ENABLED
#endif
#ifdef RESPV_ONLY_INLINE_SHADERS_WITH_SPEC_CONSTANTS
#undef RESPV_ONLY_INLINE_SHADERS_WITH_SPEC_CONSTANTS
#endif
#ifdef RESPV_VERBOSE
#undef RESPV_VERBOSE
#endif
#ifdef RESPV_DONT_REMOVE_DEAD_CODE
#undef RESPV_DONT_REMOVE_DEAD_CODE
#endif
#ifdef RECORD_PIPELINE_STATISTICS
#undef RECORD_PIPELINE_STATISTICS
#endif
#ifdef RECORD_PIPELINE_STATISTICS_PATH
#undef RECORD_PIPELINE_STATISTICS_PATH
#endif
#ifdef VK_DEVICEFEATURE_ENABLE_IF
#undef VK_DEVICEFEATURE_ENABLE_IF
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
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef KeyPress
#undef KeyPress
#endif
#ifdef KeyRelease
#undef KeyRelease
#endif
#ifdef FocusIn
#undef FocusIn
#endif
#ifdef FocusOut
#undef FocusOut
#endif
#ifdef Expose
#undef Expose
#endif
#ifdef FontChange
#undef FontChange
#endif
#ifdef Unsorted
#undef Unsorted
#endif
#ifdef Always
#undef Always
#endif
#ifdef Above
#undef Above
#endif
#ifdef Below
#undef Below
#endif

#ifdef VULKAN_ENABLED

#include "servers/display/display_server.h"

#ifndef DEV_ENABLED
#endif

#include <vk_enum_string_helper.h>

#if defined(VK_TRACK_DRIVER_MEMORY)
/*************************************************/
// Driver memory tracking
/*************************************************/
// Total driver memory and allocation amount.
SafeNumeric<size_t> driver_memory_total_memory;
SafeNumeric<size_t> driver_memory_total_alloc_count;
// Amount of driver memory for every object type.
SafeNumeric<size_t>
	driver_memory_tracker[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT]
						 [RenderingContextDriverVulkan::VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT];
// Amount of allocations for every object type.
SafeNumeric<uint32_t> driver_memory_allocation_count
	[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT]
	[RenderingContextDriverVulkan::VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT];
#endif

#if defined(VK_TRACK_DEVICE_MEMORY)
/*************************************************/
// Device memory report
/*************************************************/
// Total device memory and allocation amount.
HashMap<uint64_t, size_t> memory_report_table;
// Total memory and allocation amount.
SafeNumeric<uint64_t> memory_report_total_memory;
SafeNumeric<uint64_t> memory_report_total_alloc_count;
// Amount of device memory for every object type.
SafeNumeric<size_t>
	memory_report_mem_usage[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT];
// Amount of device memory allocations for every object type.
SafeNumeric<size_t>
	memory_report_allocation_count[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT];
#endif

const char* RenderingContextDriverVulkan::get_tracked_object_name(uint32_t p_type_index) const
{
#if defined(VK_TRACK_DRIVER_MEMORY) || defined(VK_TRACK_DEVICE_MEMORY)
	static constexpr const char* vkTrackedObjectTypeNames[] = {"UNKNOWN", "INSTANCE",
		"PHYSICAL_DEVICE", "DEVICE", "QUEUE", "SEMAPHORE", "COMMAND_BUFFER", "FENCE",
		"DEVICE_MEMORY", "BUFFER", "IMAGE", "EVENT", "QUERY_POOL", "BUFFER_VIEW", "IMAGE_VIEW",
		"SHADER_MODULE", "PIPELINE_CACHE", "PIPELINE_LAYOUT", "RENDER_PASS", "PIPELINE",
		"DESCRIPTOR_SET_LAYOUT", "SAMPLER", "DESCRIPTOR_POOL", "DESCRIPTOR_SET", "FRAMEBUFFER",
		"COMMAND_POOL", "DESCRIPTOR_UPDATE_TEMPLATE_KHR", "SURFACE_KHR", "SWAPCHAIN_KHR",
		"DEBUG_UTILS_MESSENGER_EXT", "DEBUG_REPORT_CALLBACK_EXT", "ACCELERATION_STRUCTURE",
		"VMA_BUFFER_OR_IMAGE"};

	return vkTrackedObjectTypeNames[p_type_index];
#else
	return "VK_TRACK_*_MEMORY disabled at build time";
#endif
}

#if defined(VK_TRACK_DRIVER_MEMORY) || defined(VK_TRACK_DEVICE_MEMORY)
uint64_t RenderingContextDriverVulkan::get_tracked_object_type_count() const
{
	return VK_TRACKED_OBJECT_TYPE_COUNT;
}
#endif

#if defined(VK_TRACK_DRIVER_MEMORY) || defined(VK_TRACK_DEVICE_MEMORY)
RenderingContextDriverVulkan::VkTrackedObjectType vk_object_to_tracked_object(VkObjectType p_type)
{
	if (p_type > VK_OBJECT_TYPE_COMMAND_POOL &&
		p_type != (VkObjectType)RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_VMA) {
		switch (p_type) {
		case VK_OBJECT_TYPE_DESCRIPTOR_UPDATE_TEMPLATE:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_DESCRIPTOR_UPDATE_TEMPLATE_KHR;
		case VK_OBJECT_TYPE_SURFACE_KHR:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_SURFACE;
		case VK_OBJECT_TYPE_SWAPCHAIN_KHR:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_SWAPCHAIN;
		case VK_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT;
		case VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT;
		case VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_KHR:
		case VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_NV:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_ACCELERATION_STRUCTURE;
		default:
			_err_print_error(FUNCTION_STR, __FILE__, __LINE__,
				"Unknown VkObjectType enum value " + itos((uint32_t)p_type) +
					".Please add it to VkTrackedObjectType, switch statement in "
					"vk_object_to_tracked_object and get_tracked_object_name.",
				(int)p_type);
			return (RenderingContextDriverVulkan::VkTrackedObjectType)VK_OBJECT_TYPE_UNKNOWN;
		}
	}

	return (RenderingContextDriverVulkan::VkTrackedObjectType)p_type;
}
#endif

#if defined(VK_TRACK_DEVICE_MEMORY)
uint64_t RenderingContextDriverVulkan::get_device_total_memory() const
{
	return memory_report_total_memory.get();
}

uint64_t RenderingContextDriverVulkan::get_device_allocation_count() const
{
	return memory_report_total_alloc_count.get();
}

uint64_t RenderingContextDriverVulkan::get_device_memory_by_object_type(uint32_t p_type) const
{
	return memory_report_mem_usage[p_type].get();
}

uint64_t RenderingContextDriverVulkan::get_device_allocs_by_object_type(uint32_t p_type) const
{
	return memory_report_allocation_count[p_type].get();
}
#endif

#if defined(VK_TRACK_DRIVER_MEMORY)
uint64_t RenderingContextDriverVulkan::get_driver_total_memory() const
{
	return driver_memory_total_memory.get();
}

uint64_t RenderingContextDriverVulkan::get_driver_allocation_count() const
{
	return driver_memory_total_alloc_count.get();
}

uint64_t RenderingContextDriverVulkan::get_driver_memory_by_object_type(uint32_t p_type) const
{
	uint64_t ret = 0;
	for (uint32_t i = 0; i < VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT; i++) {
		ret += driver_memory_tracker[p_type][i].get();
	}

	return ret;
}

uint64_t RenderingContextDriverVulkan::get_driver_allocs_by_object_type(uint32_t p_type) const
{
	uint64_t ret = 0;
	for (uint32_t i = 0; i < VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT; i++) {
		ret += driver_memory_allocation_count[p_type][i].get();
	}

	return ret;
}
#endif

#if defined(VK_TRACK_DEVICE_MEMORY)
void RenderingContextDriverVulkan::memory_report_callback(
	const VkDeviceMemoryReportCallbackDataEXT* p_callback_data, void* p_user_data)
{
	if (!p_callback_data) {
		return;
	}
	const RenderingContextDriverVulkan::VkTrackedObjectType obj_type =
		vk_object_to_tracked_object(p_callback_data->objectType);
	uint64_t obj_id = p_callback_data->memoryObjectId;

	if (p_callback_data->type == VK_DEVICE_MEMORY_REPORT_EVENT_TYPE_ALLOCATE_EXT) {
		// Realloc, update size
		if (memory_report_table.has(obj_id)) {
			memory_report_total_memory.sub(memory_report_table[obj_id]);
			memory_report_mem_usage[obj_type].sub(memory_report_table[obj_id]);

			memory_report_total_memory.add(p_callback_data->size);
			memory_report_mem_usage[obj_type].add(p_callback_data->size);

			memory_report_table[p_callback_data->memoryObjectId] = p_callback_data->size;
		}
		else {
			memory_report_table[obj_id] = p_callback_data->size;

			memory_report_total_alloc_count.increment();
			memory_report_allocation_count[obj_type].increment();
			memory_report_mem_usage[obj_type].add(p_callback_data->size);
			memory_report_total_memory.add(p_callback_data->size);
		}
	}
	else if (p_callback_data->type == VK_DEVICE_MEMORY_REPORT_EVENT_TYPE_FREE_EXT) {
		if (memory_report_table.has(obj_id)) {
			memory_report_total_alloc_count.decrement();
			memory_report_allocation_count[obj_type].decrement();
			memory_report_mem_usage[obj_type].sub(p_callback_data->size);
			memory_report_total_memory.sub(p_callback_data->size);

			memory_report_table.remove(memory_report_table.find(obj_id));
		}
	}
}
#endif

VkAllocationCallbacks* RenderingContextDriverVulkan::get_allocation_callbacks(VkObjectType p_type)
{
#if !defined(VK_TRACK_DRIVER_MEMORY)
	return nullptr;
#else
	if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
		return nullptr;
	}

#ifdef _MSC_VER
#define LAMBDA_VK_CALL_CONV
#else
#define LAMBDA_VK_CALL_CONV VKAPI_PTR
#endif

	using TrackedMemHeader = Pair<size_t, Pair<VkSystemAllocationScope, VkTrackedObjectType>>;

	VkAllocationCallbacks tracking_callbacks = {
		// Allocation function
		nullptr,
		[](void* p_user_data, size_t size, size_t alignment,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV -> void* {
			static constexpr size_t tracking_data_size = 32;
			VkTrackedObjectType type = static_cast<VkTrackedObjectType>(
				*reinterpret_cast<VkTrackedObjectType*>(p_user_data));

			driver_memory_total_memory.add(size);
			driver_memory_total_alloc_count.increment();
			driver_memory_tracker[type][allocation_scope].add(size);
			driver_memory_allocation_count[type][allocation_scope].increment();

			alignment = MAX(alignment, tracking_data_size);

			uint8_t* ret = reinterpret_cast<uint8_t*>(
				Memory::alloc_aligned_static(size + alignment, alignment));
			if (ret == nullptr) {
				return nullptr;
			}

			// Track allocation
			TrackedMemHeader* header = reinterpret_cast<TrackedMemHeader*>(ret);
			header->first = size;
			header->second.first = allocation_scope;
			header->second.second = type;
			*reinterpret_cast<size_t*>(ret + alignment - sizeof(size_t)) = alignment;

			// Return first available chunk of memory
			return ret + alignment;
		},

		// Reallocation function
		[](void* p_user_data, void* p_original, size_t size, size_t alignment,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV -> void* {
			if (p_original == nullptr) {
				VkObjectType type =
					static_cast<VkObjectType>(*reinterpret_cast<uint32_t*>(p_user_data));
				return get_allocation_callbacks(type)->pfnAllocation(
					p_user_data, size, alignment, allocation_scope);
			}

			uint8_t* mem = reinterpret_cast<uint8_t*>(p_original);
			// Retrieve alignment
			alignment = *reinterpret_cast<size_t*>(mem - sizeof(size_t));
			// Retrieve allocation data
			TrackedMemHeader* header = reinterpret_cast<TrackedMemHeader*>(mem - alignment);

			// Update allocation size
			driver_memory_total_memory.sub(header->first);
			driver_memory_total_memory.add(size);
			driver_memory_tracker[header->second.second][header->second.first].sub(header->first);
			driver_memory_tracker[header->second.second][header->second.first].add(size);

			uint8_t* ret = reinterpret_cast<uint8_t*>(Memory::realloc_aligned_static(
				header, size + alignment, header->first + alignment, alignment));
			if (ret == nullptr) {
				return nullptr;
			}
			// Update tracker
			header = reinterpret_cast<TrackedMemHeader*>(ret);
			header->first = size;
			return ret + alignment;
		},

		// Free function
		[](void* p_user_data, void* p_memory) LAMBDA_VK_CALL_CONV {
			if (!p_memory) {
				return;
			}

			uint8_t* mem = reinterpret_cast<uint8_t*>(p_memory);
			size_t alignment = *reinterpret_cast<size_t*>(mem - sizeof(size_t));
			TrackedMemHeader* header = reinterpret_cast<TrackedMemHeader*>(mem - alignment);

			driver_memory_total_alloc_count.decrement();
			driver_memory_total_memory.sub(header->first);
			driver_memory_tracker[header->second.second][header->second.first].sub(header->first);
			driver_memory_allocation_count[header->second.second][header->second.first].decrement();

			Memory::free_aligned_static(header);
		},
		// Internal allocation / deallocation. We don't track them as they cannot really be
		// controlled or optimized by the programmer.
		[](void* p_user_data, size_t size, VkInternalAllocationType allocation_type,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV {},
		[](void* p_user_data, size_t size, VkInternalAllocationType allocation_type,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV {},
	};

	// Create a callback per object type
	static VkAllocationCallbacks object_callbacks[VK_TRACKED_OBJECT_TYPE_COUNT] = {};
	static uint32_t object_user_data[VK_TRACKED_OBJECT_TYPE_COUNT] = {};

	// Only build the first time
	if (!object_callbacks[0].pfnAllocation) {
		for (uint32_t c = 0; c < VK_TRACKED_OBJECT_TYPE_COUNT; ++c) {
			object_callbacks[c] = tracking_callbacks;
			object_user_data[c] = c;
			object_callbacks[c].pUserData = &object_user_data[c];

			for (uint32_t i = 0; i < VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT; i++) {
				driver_memory_tracker[c][i].set(0);
				driver_memory_allocation_count[c][i].set(0);
			}
		}
	}

	uint32_t type_index = vk_object_to_tracked_object(p_type);
	return &object_callbacks[type_index];
#endif
}

RenderingContextDriverVulkan::RenderingContextDriverVulkan(SurfaceMode p_surface_mode) :
		surface_mode(p_surface_mode)
{
#ifdef WINDOWS_ENABLED
	if (surface_mode != SURFACE_NONE) {
		OS::set_environment("DISABLE_LAYER_AMD_SWITCHABLE_GRAPHICS_1", "1");
	}
#endif
}

RenderingContextDriverVulkan::~RenderingContextDriverVulkan()
{
	if (debug_messenger != VK_NULL_HANDLE && functions.DestroyDebugUtilsMessengerEXT != nullptr) {
		functions.DestroyDebugUtilsMessengerEXT(instance, debug_messenger,
			get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT));
	}

	if (debug_report != VK_NULL_HANDLE && functions.DestroyDebugReportCallbackEXT != nullptr) {
		functions.DestroyDebugReportCallbackEXT(instance, debug_report,
			get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT));
	}

	if (instance != VK_NULL_HANDLE) {
		vkDestroyInstance(instance, get_allocation_callbacks(VK_OBJECT_TYPE_INSTANCE));
	}
}

Error RenderingContextDriverVulkan::_initialize_vulkan_version()
{
	// https://www.khronos.org/registry/vulkan/specs/1.2-extensions/man/html/VkApplicationInfo.html#_description
	// For Vulkan 1.0 vkEnumerateInstanceVersion is not available, including not in the loader we
	// compile against on Android.
	typedef VkResult(VKAPI_PTR * _vkEnumerateInstanceVersion)(uint32_t*);
	_vkEnumerateInstanceVersion func =
		(_vkEnumerateInstanceVersion)vkGetInstanceProcAddr(nullptr, "vkEnumerateInstanceVersion");
	if (func != nullptr) {
		uint32_t api_version;
		VkResult res = func(&api_version);
		if (res == VK_SUCCESS) {
			instance_api_version = api_version;
		}
		else {
			// According to the documentation this shouldn't fail with anything except a memory
			// allocation error in which case we're in deep trouble anyway.
			ERR_FAIL_V(ERR_CANT_CREATE);
		}
	}
	else {
		__print_line("vkEnumerateInstanceVersion not available, assuming Vulkan 1.0.");
		instance_api_version = VK_API_VERSION_1_0;
	}

	return OK;
}

void RenderingContextDriverVulkan::_register_requested_instance_extension(
	const CharString& p_extension_name, bool p_required)
{
	ERR_FAIL_COND(requested_instance_extensions.has(p_extension_name));
	requested_instance_extensions[p_extension_name] = p_required;
}

Error RenderingContextDriverVulkan::_initialize_instance_extensions()
{
	enabled_instance_extension_names.clear();

	// The surface extension and the platform-specific surface extension are core requirements.
	_register_requested_instance_extension(VK_KHR_SURFACE_EXTENSION_NAME, true);
	if (_get_platform_surface_extension()) {
		_register_requested_instance_extension(_get_platform_surface_extension(), true);
	}

	if (_use_validation_layers()) {
		_register_requested_instance_extension(VK_EXT_DEBUG_REPORT_EXTENSION_NAME, false);
	}

	// This extension allows us to use the properties2 features to query additional device
	// capabilities.
	_register_requested_instance_extension(
		VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME, false);

	// This extension allows us to use colorspaces other than SRGB.
	_register_requested_instance_extension(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME, false);

#if defined(USE_VOLK) && (defined(MACOS_ENABLED) || defined(IOS_ENABLED))
	_register_requested_instance_extension(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME, true);
#endif

	// Only enable debug utils in verbose mode or DEV_ENABLED.
	// End users would get spammed with messages of varying verbosity due to the
	// mess that thirdparty layers/extensions and drivers seem to leave in their
	// wake, making the Windows registry a bottomless pit of broken layer JSON.
#ifdef DEV_ENABLED
	bool want_debug_utils = true;
#else
	bool want_debug_utils = OS::is_stdout_verbose();
#endif
	if (want_debug_utils) {
		_register_requested_instance_extension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME, false);
	}

	// Load instance extensions that are available.
	uint32_t instance_extension_count = 0;
	VkResult err =
		vkEnumerateInstanceExtensionProperties(nullptr, &instance_extension_count, nullptr);
	ERR_FAIL_COND_V(err != VK_SUCCESS && err != VK_INCOMPLETE, ERR_CANT_CREATE);
	ERR_FAIL_COND_V_MSG(
		instance_extension_count == 0, ERR_CANT_CREATE, "No instance extensions were found.");

	TightLocalVector<VkExtensionProperties> instance_extensions;
	instance_extensions.resize(instance_extension_count);
	err = vkEnumerateInstanceExtensionProperties(
		nullptr, &instance_extension_count, instance_extensions.ptr());
	if (err != VK_SUCCESS && err != VK_INCOMPLETE) {
		ERR_FAIL_V(ERR_CANT_CREATE);
	}

#ifdef DEV_ENABLED
	for (uint32_t i = 0; i < instance_extension_count; i++) {
		print_verbose(String("Vulkan: Found instance extension ") +
					  String::utf8(instance_extensions[i].extensionName) + String("."));
	}
#endif

	// Enable all extensions that are supported and requested.
	for (uint32_t i = 0; i < instance_extension_count; i++) {
		CharString extension_name(instance_extensions[i].extensionName);
		if (requested_instance_extensions.has(extension_name)) {
			enabled_instance_extension_names.insert(extension_name);
		}
	}

	// Now check our requested extensions.
	for (KeyValue<CharString, bool>& requested_extension : requested_instance_extensions) {
		if (!enabled_instance_extension_names.has(requested_extension.key)) {
			if (requested_extension.value) {
				ERR_FAIL_V_MSG(ERR_BUG, String("Required Vulkan instance extension ") +
											String::utf8(requested_extension.key) +
											String(" not found."));
			}
			else {
				print_verbose(String("Optional Vulkan instance extension ") +
							  String::utf8(requested_extension.key) + String(" not found."));
			}
		}
	}

	return OK;
}

Error RenderingContextDriverVulkan::_find_validation_layers(
	TightLocalVector<const char*>& r_layer_names) const
{
	r_layer_names.clear();

	uint32_t instance_layer_count = 0;
	VkResult err = vkEnumerateInstanceLayerProperties(&instance_layer_count, nullptr);
	ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);
	if (instance_layer_count > 0) {
		TightLocalVector<VkLayerProperties> layer_properties;
		layer_properties.resize(instance_layer_count);
		err = vkEnumerateInstanceLayerProperties(&instance_layer_count, layer_properties.ptr());
		ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);

		// Preferred set of validation layers.
		const std::initializer_list<const char*> preferred = {"VK_LAYER_KHRONOS_validation"};

		// Alternative (deprecated, removed in SDK 1.1.126.0) set of validation layers.
		const std::initializer_list<const char*> lunarg = {"VK_LAYER_LUNARG_standard_validation"};

		// Alternative (deprecated, removed in SDK 1.1.121.1) set of validation layers.
		const std::initializer_list<const char*> google = {"VK_LAYER_GOOGLE_threading",
			"VK_LAYER_LUNARG_parameter_validation", "VK_LAYER_LUNARG_object_tracker",
			"VK_LAYER_LUNARG_core_validation", "VK_LAYER_GOOGLE_unique_objects"};

		// Verify all the layers of the list are present.
		for (const std::initializer_list<const char*>& list : {preferred, lunarg, google}) {
			bool layers_found = false;
			for (const char* layer_name : list) {
				layers_found = false;

				for (const VkLayerProperties& properties : layer_properties) {
					if (!strcmp(properties.layerName, layer_name)) {
						layers_found = true;
						break;
					}
				}

				if (!layers_found) {
					break;
				}
			}

			if (layers_found) {
				r_layer_names.reserve(list.size());
				for (const char* layer_name : list) {
					r_layer_names.push_back(layer_name);
				}

				break;
			}
		}
	}

	return OK;
}

VKAPI_ATTR VkBool32 VKAPI_CALL RenderingContextDriverVulkan::_debug_messenger_callback(
	VkDebugUtilsMessageSeverityFlagBitsEXT p_message_severity,
	VkDebugUtilsMessageTypeFlagsEXT p_message_type,
	const VkDebugUtilsMessengerCallbackDataEXT* p_callback_data, void* p_user_data)
{
	// This error needs to be ignored because the AMD allocator will mix up memory types on IGP
	// processors.
	if (strstr(p_callback_data->pMessage, "Mapping an image with layout") != nullptr &&
		strstr(p_callback_data->pMessage,
			"can result in undefined behavior if this memory is used by the device") != nullptr) {
		return VK_FALSE;
	}
	// This needs to be ignored because Validator is wrong here.
	if (strstr(p_callback_data->pMessage, "Invalid SPIR-V binary version 1.3") != nullptr) {
		return VK_FALSE;
	}
	// This needs to be ignored because Validator is wrong here.
	if (strstr(p_callback_data->pMessage, "Shader requires flag") != nullptr) {
		return VK_FALSE;
	}

	// This needs to be ignored because Validator is wrong here.
	if (strstr(p_callback_data->pMessage, "SPIR-V module not valid: Pointer operand") != nullptr &&
		strstr(p_callback_data->pMessage, "must be a memory object") != nullptr) {
		return VK_FALSE;
	}

	// Suppress warning about incompatible drivers (-9), even though this should arguably be the
	// loader's responsibility. This was generating noise on Linux when Mesa Dozen is provided.
	if (strstr(p_callback_data->pMessage,
			"Received return code -9 from call to vkCreateInstance in ICD") != nullptr &&
		strstr(p_callback_data->pMessage, "Skipping this driver") != nullptr) {
		return VK_FALSE;
	}

	if (p_callback_data->pMessageIdName &&
		strstr(p_callback_data->pMessageIdName,
			"UNASSIGNED-CoreValidation-DrawState-ClearCmdBeforeDraw") != nullptr) {
		return VK_FALSE;
	}

	String type_string;
	switch (p_message_type) {
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT):
		type_string = "GENERAL";
		break;
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT):
		type_string = "VALIDATION";
		break;
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT):
		type_string = "PERFORMANCE";
		break;
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT &
		  VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT):
		type_string = "VALIDATION|PERFORMANCE";
		break;
	}

	String objects_string;
	if (p_callback_data->objectCount > 0) {
		objects_string = "\n\tObjects - " + String::num_int64(p_callback_data->objectCount);
		for (uint32_t object = 0; object < p_callback_data->objectCount; ++object) {
			objects_string += "\n\t\tObject[" + String::num_int64(object) + "]" + " - " +
							  string_VkObjectType(p_callback_data->pObjects[object].objectType) +
							  ", Handle " +
							  String::num_int64(p_callback_data->pObjects[object].objectHandle);

			if (p_callback_data->pObjects[object].pObjectName != nullptr &&
				strlen(p_callback_data->pObjects[object].pObjectName) > 0) {
				objects_string +=
					", Name \"" + String(p_callback_data->pObjects[object].pObjectName) + "\"";
			}
		}
	}

	String labels_string;
	if (p_callback_data->cmdBufLabelCount > 0) {
		labels_string =
			"\n\tCommand Buffer Labels - " + String::num_int64(p_callback_data->cmdBufLabelCount);
		for (uint32_t cmd_buf_label = 0; cmd_buf_label < p_callback_data->cmdBufLabelCount;
			 ++cmd_buf_label) {
			labels_string += "\n\t\tLabel[" + String::num_int64(cmd_buf_label) + "]" + " - " +
							 p_callback_data->pCmdBufLabels[cmd_buf_label].pLabelName + "{ ";

			for (int color_idx = 0; color_idx < 4; ++color_idx) {
				labels_string +=
					String::num(p_callback_data->pCmdBufLabels[cmd_buf_label].color[color_idx]);
				if (color_idx < 3) {
					labels_string += ", ";
				}
			}

			labels_string += " }";
		}
	}

	String error_message(type_string + " - Message Id Number: " +
						 String::num_int64(p_callback_data->messageIdNumber) +
						 " | Message Id Name: " + p_callback_data->pMessageIdName + "\n\t" +
						 p_callback_data->pMessage + objects_string + labels_string);

	// Convert VK severity to our own log macros.
	// Note: Which severity we receive depends on what's set in VkDebugUtilsMessengerCreateInfoEXT,
	// we don't enable everything by default.
	switch (p_message_severity) {
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
		print_verbose(error_message);
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
		__print_line(error_message);
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
		WARN_PRINT(error_message);
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
		ERR_PRINT(error_message);
		CRASH_COND_MSG(Engine::is_abort_on_gpu_errors_enabled(),
			"Crashing, because abort on GPU errors is enabled.");
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_FLAG_BITS_MAX_ENUM_EXT:
		break; // Shouldn't happen, only handling to make compilers happy.
	}

	return VK_FALSE;
}

VKAPI_ATTR VkBool32 VKAPI_CALL RenderingContextDriverVulkan::_debug_report_callback(
	VkDebugReportFlagsEXT p_flags, VkDebugReportObjectTypeEXT p_object_type, uint64_t p_object,
	size_t p_location, int32_t p_message_code, const char* p_layer_prefix, const char* p_message,
	void* p_user_data)
{
	String debug_message =
		String("Vulkan Debug Report: object - ") + String::num_int64(p_object) + "\n" + p_message;

	switch (p_flags) {
	case VK_DEBUG_REPORT_DEBUG_BIT_EXT:
	case VK_DEBUG_REPORT_INFORMATION_BIT_EXT:
		__print_line(debug_message);
		break;
	case VK_DEBUG_REPORT_WARNING_BIT_EXT:
	case VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT:
		WARN_PRINT(debug_message);
		break;
	case VK_DEBUG_REPORT_ERROR_BIT_EXT:
		ERR_PRINT(debug_message);
		break;
	}

	return VK_FALSE;
}

Error RenderingContextDriverVulkan::_initialize_instance()
{
	Error err;
	TightLocalVector<const char*> enabled_extension_names;
	enabled_extension_names.reserve(enabled_instance_extension_names.size());
	for (const CharString& extension_name : enabled_instance_extension_names) {
		enabled_extension_names.push_back(extension_name.ptr());
	}

	// We'll set application version to the Vulkan version we're developing against, even if our
	// instance is based on an older Vulkan version, devices can still support newer versions of
	// Vulkan. The exception is when we're on Vulkan 1.0, we should not set this to anything
	// but 1.0. Note that this value is only used by validation layers to warn us about version
	// issues.
	uint32_t application_api_version =
		instance_api_version == VK_API_VERSION_1_0 ? VK_API_VERSION_1_0 : VK_API_VERSION_1_2;

	VkApplicationInfo app_info = {};
	app_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	app_info.pEngineName = VLTR_VERSION_NAME;
	app_info.engineVersion =
		VK_MAKE_VERSION(VLTR_VERSION_MAJOR, VLTR_VERSION_MINOR, VLTR_VERSION_PATCH);
	app_info.apiVersion = application_api_version;

	TightLocalVector<const char*> enabled_layer_names;
	if (_use_validation_layers()) {
		err = _find_validation_layers(enabled_layer_names);
		ERR_FAIL_COND_V(err != OK, err);
	}

	VkInstanceCreateInfo instance_info = {};
	instance_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;

#if defined(USE_VOLK) && (defined(MACOS_ENABLED) || defined(IOS_ENABLED))
	instance_info.flags = VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
#endif

	instance_info.pApplicationInfo = &app_info;
	instance_info.enabledExtensionCount = enabled_extension_names.size();
	instance_info.ppEnabledExtensionNames = enabled_extension_names.ptr();
	instance_info.enabledLayerCount = enabled_layer_names.size();
	instance_info.ppEnabledLayerNames = enabled_layer_names.ptr();

	// This is info for a temp callback to use during CreateInstance. After the instance is created,
	// we use the instance-based function to register the final callback.
	VkDebugUtilsMessengerCreateInfoEXT debug_messenger_create_info = {};
	VkDebugReportCallbackCreateInfoEXT debug_report_callback_create_info = {};
	const bool has_debug_utils_extension =
		enabled_instance_extension_names.has(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
	const bool has_debug_report_extension =
		enabled_instance_extension_names.has(VK_EXT_DEBUG_REPORT_EXTENSION_NAME);
	if (has_debug_utils_extension) {
		debug_messenger_create_info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
		debug_messenger_create_info.pNext = nullptr;
		debug_messenger_create_info.flags = 0;
		debug_messenger_create_info.messageSeverity =
			VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
			VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
		debug_messenger_create_info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
												  VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
												  VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
		debug_messenger_create_info.pfnUserCallback = _debug_messenger_callback;
		debug_messenger_create_info.pUserData = this;
		instance_info.pNext = &debug_messenger_create_info;
	}
	else if (has_debug_report_extension) {
		debug_report_callback_create_info.sType =
			VK_STRUCTURE_TYPE_DEBUG_REPORT_CALLBACK_CREATE_INFO_EXT;
		debug_report_callback_create_info.flags =
			VK_DEBUG_REPORT_INFORMATION_BIT_EXT | VK_DEBUG_REPORT_WARNING_BIT_EXT |
			VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT | VK_DEBUG_REPORT_ERROR_BIT_EXT |
			VK_DEBUG_REPORT_DEBUG_BIT_EXT;
		debug_report_callback_create_info.pfnCallback = _debug_report_callback;
		debug_report_callback_create_info.pUserData = this;
		instance_info.pNext = &debug_report_callback_create_info;
	}

	err = _create_vulkan_instance(&instance_info, &instance);
	ERR_FAIL_COND_V(err != OK, err);

#ifdef USE_VOLK
	volkLoadInstance(instance);
#endif

	// Physical device.
	if (enabled_instance_extension_names.has(
			VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME)) {
		functions.GetPhysicalDeviceFeatures2 = PFN_vkGetPhysicalDeviceFeatures2(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceFeatures2"));
		functions.GetPhysicalDeviceProperties2 = PFN_vkGetPhysicalDeviceProperties2(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceProperties2"));

		// In Vulkan 1.0, the functions might be accessible under their original extension names.
		if (functions.GetPhysicalDeviceFeatures2 == nullptr) {
			functions.GetPhysicalDeviceFeatures2 = PFN_vkGetPhysicalDeviceFeatures2(
				vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceFeatures2KHR"));
		}

		if (functions.GetPhysicalDeviceProperties2 == nullptr) {
			functions.GetPhysicalDeviceProperties2 = PFN_vkGetPhysicalDeviceProperties2(
				vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceProperties2KHR"));
		}
	}

	// Device.
	functions.GetDeviceProcAddr =
		PFN_vkGetDeviceProcAddr(vkGetInstanceProcAddr(instance, "vkGetDeviceProcAddr"));

	// Surfaces.
	functions.GetPhysicalDeviceSurfaceSupportKHR = PFN_vkGetPhysicalDeviceSurfaceSupportKHR(
		vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceSupportKHR"));
	functions.GetPhysicalDeviceSurfaceFormatsKHR = PFN_vkGetPhysicalDeviceSurfaceFormatsKHR(
		vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceFormatsKHR"));
	functions.GetPhysicalDeviceSurfaceCapabilitiesKHR =
		PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR"));
	functions.GetPhysicalDeviceSurfacePresentModesKHR =
		PFN_vkGetPhysicalDeviceSurfacePresentModesKHR(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfacePresentModesKHR"));

	// Debug utils and report.
	if (has_debug_utils_extension) {
		// Setup VK_EXT_debug_utils function pointers always (we use them for debug labels and
		// names).
		functions.CreateDebugUtilsMessengerEXT =
			(PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
				instance, "vkCreateDebugUtilsMessengerEXT");
		functions.DestroyDebugUtilsMessengerEXT =
			(PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
				instance, "vkDestroyDebugUtilsMessengerEXT");
		functions.CmdBeginDebugUtilsLabelEXT =
			(PFN_vkCmdBeginDebugUtilsLabelEXT)vkGetInstanceProcAddr(
				instance, "vkCmdBeginDebugUtilsLabelEXT");
		functions.CmdEndDebugUtilsLabelEXT = (PFN_vkCmdEndDebugUtilsLabelEXT)vkGetInstanceProcAddr(
			instance, "vkCmdEndDebugUtilsLabelEXT");
		functions.SetDebugUtilsObjectNameEXT =
			(PFN_vkSetDebugUtilsObjectNameEXT)vkGetInstanceProcAddr(
				instance, "vkSetDebugUtilsObjectNameEXT");

		if (!functions.debug_util_functions_available()) {
			ERR_FAIL_V_MSG(ERR_CANT_CREATE,
				"GetProcAddr: Failed to init VK_EXT_debug_utils\nGetProcAddr: Failure");
		}

		VkResult res = functions.CreateDebugUtilsMessengerEXT(instance,
			&debug_messenger_create_info,
			get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT), &debug_messenger);
		switch (res) {
		case VK_SUCCESS:
			break;
		case VK_ERROR_OUT_OF_HOST_MEMORY:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugUtilsMessengerEXT: out of host "
											"memory\nCreateDebugUtilsMessengerEXT Failure");
			break;
		default:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugUtilsMessengerEXT: unknown "
											"failure\nCreateDebugUtilsMessengerEXT Failure");
			break;
		}
	}
	else if (has_debug_report_extension) {
		functions.CreateDebugReportCallbackEXT =
			(PFN_vkCreateDebugReportCallbackEXT)vkGetInstanceProcAddr(
				instance, "vkCreateDebugReportCallbackEXT");
		functions.DebugReportMessageEXT =
			(PFN_vkDebugReportMessageEXT)vkGetInstanceProcAddr(instance, "vkDebugReportMessageEXT");
		functions.DestroyDebugReportCallbackEXT =
			(PFN_vkDestroyDebugReportCallbackEXT)vkGetInstanceProcAddr(
				instance, "vkDestroyDebugReportCallbackEXT");

		if (!functions.debug_report_functions_available()) {
			ERR_FAIL_V_MSG(ERR_CANT_CREATE,
				"GetProcAddr: Failed to init VK_EXT_debug_report\nGetProcAddr: Failure");
		}

		VkResult res =
			functions.CreateDebugReportCallbackEXT(instance, &debug_report_callback_create_info,
				get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT), &debug_report);
		switch (res) {
		case VK_SUCCESS:
			break;
		case VK_ERROR_OUT_OF_HOST_MEMORY:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugReportCallbackEXT: out of host "
											"memory\nCreateDebugReportCallbackEXT Failure");
			break;
		default:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugReportCallbackEXT: unknown "
											"failure\nCreateDebugReportCallbackEXT Failure");
			break;
		}
	}

	return OK;
}

Error RenderingContextDriverVulkan::_initialize_devices()
{
	if (VulkanHooks::is_bound()) {
		VkPhysicalDevice physical_device;
		bool device_retrieved = VulkanHooks::get_physical_device(&physical_device);
		ERR_FAIL_COND_V(!device_retrieved, ERR_CANT_CREATE);

		// When a hook is active, pretend the device returned by the hook is the only device
		// available.
		driver_devices.resize(1);
		physical_devices.resize(1);
		device_queue_families.resize(1);
		physical_devices[0] = physical_device;

	}
	else {
		uint32_t physical_device_count = 0;
		VkResult err = vkEnumeratePhysicalDevices(instance, &physical_device_count, nullptr);
		ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);
		ERR_FAIL_COND_V_MSG(physical_device_count == 0, ERR_CANT_CREATE,
			"vkEnumeratePhysicalDevices reported zero accessible devices.\n\nDo you have a "
			"compatible Vulkan installable client driver (ICD) "
			"installed?\nvkEnumeratePhysicalDevices Failure.");

		driver_devices.resize(physical_device_count);
		physical_devices.resize(physical_device_count);
		device_queue_families.resize(physical_device_count);
		err = vkEnumeratePhysicalDevices(instance, &physical_device_count, physical_devices.ptr());
		ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);
	}

	// Fill the list of driver devices with the properties from the physical devices.
	for (uint32_t i = 0; i < physical_devices.size(); i++) {
		VkPhysicalDeviceProperties props;
		vkGetPhysicalDeviceProperties(physical_devices[i], &props);

		Device& driver_device = driver_devices[i];
		driver_device.name = String::utf8(props.deviceName);
		driver_device.vendor = props.vendorID;
		driver_device.type = DeviceType(props.deviceType);

		uint32_t queue_family_properties_count = 0;
		vkGetPhysicalDeviceQueueFamilyProperties(
			physical_devices[i], &queue_family_properties_count, nullptr);

		if (queue_family_properties_count > 0) {
			device_queue_families[i].resize(queue_family_properties_count);
			vkGetPhysicalDeviceQueueFamilyProperties(physical_devices[i],
				&queue_family_properties_count, device_queue_families[i].ptr());
		}
	}

	return OK;
}

bool RenderingContextDriverVulkan::_use_validation_layers() const
{
#ifdef ANDROID_ENABLED
	TightLocalVector<const char*> layer_names;
	Error err = _find_validation_layers(layer_names);
	return (err == OK) && !layer_names.is_empty();
#else
	return Engine::is_validation_layers_enabled();
#endif
}

Error RenderingContextDriverVulkan::_create_vulkan_instance(
	const VkInstanceCreateInfo* p_create_info, VkInstance* r_instance)
{
	if (VulkanHooks::is_bound()) {
		return VulkanHooks::create_vulkan_instance(p_create_info, r_instance)
				   ? OK
				   : ERR_CANT_CREATE;
	}
	else {
		VkResult err = vkCreateInstance(
			p_create_info, get_allocation_callbacks(VK_OBJECT_TYPE_INSTANCE), r_instance);
		ERR_FAIL_COND_V_MSG(err == VK_ERROR_INCOMPATIBLE_DRIVER, ERR_CANT_CREATE,
			"Cannot find a compatible Vulkan installable client driver (ICD).\n\n"
			"vkCreateInstance Failure");
		ERR_FAIL_COND_V_MSG(err == VK_ERROR_EXTENSION_NOT_PRESENT, ERR_CANT_CREATE,
			"Cannot find a specified extension library.\n"
			"Make sure your layers path is set appropriately.\n"
			"vkCreateInstance Failure");
		ERR_FAIL_COND_V_MSG(err, ERR_CANT_CREATE,
			"vkCreateInstance failed.\n\n"
			"Do you have a compatible Vulkan installable client driver (ICD) installed?\n"
			"Please look at the Getting Started guide for additional information.\n"
			"vkCreateInstance Failure");
	}

	return OK;
}

Error RenderingContextDriverVulkan::initialize()
{
	Error err;

#ifdef USE_VOLK
	if (volkInitialize() != VK_SUCCESS) {
		return FAILED;
	}
#endif

	err = _initialize_vulkan_version();
	ERR_FAIL_COND_V(err != OK, err);

	err = _initialize_instance_extensions();
	ERR_FAIL_COND_V(err != OK, err);

	err = _initialize_instance();
	ERR_FAIL_COND_V(err != OK, err);

	err = _initialize_devices();
	ERR_FAIL_COND_V(err != OK, err);

	return OK;
}

const RenderingContextDriver::Device& RenderingContextDriverVulkan::device_get(
	uint32_t p_device_index) const
{
	DEV_ASSERT(p_device_index < driver_devices.size());
	return driver_devices[p_device_index];
}

uint32_t RenderingContextDriverVulkan::device_get_count() const { return driver_devices.size(); }

bool RenderingContextDriverVulkan::device_supports_present(
	uint32_t p_device_index, SurfaceID p_surface) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());

	// Check if any of the queues supported by the device supports presenting to the window's
	// surface.
	const VkPhysicalDevice physical_device = physical_devices[p_device_index];
	const DeviceQueueFamilies& queue_families = device_queue_families[p_device_index];
	for (uint32_t i = 0; i < queue_families.size(); i++) {
		if ((queue_families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
			queue_family_supports_present(physical_device, i, p_surface)) {
			return true;
		}
	}

	return false;
}

RenderingDeviceDriver* RenderingContextDriverVulkan::driver_create()
{
	return memnew(RenderingDeviceDriverVulkan(this));
}

void RenderingContextDriverVulkan::driver_free(RenderingDeviceDriver* p_driver)
{
	memdelete(p_driver);
}

#if !defined(LINUXBSD_ENABLED) && !defined(WINDOWS_ENABLED) && !defined(ANDROID_ENABLED) && !defined(MACOS_ENABLED) && !defined(APPLE_EMBEDDED_ENABLED)
const char* RenderingContextDriverVulkan::_get_platform_surface_extension() const
{
	return nullptr;
}

RenderingContextDriver::SurfaceID RenderingContextDriverVulkan::surface_create(
	const void* p_platform_data)
{
	(void)p_platform_data;
	return SurfaceID();
}
#endif

void RenderingContextDriverVulkan::surface_set_size(
	SurfaceID p_surface, uint32_t p_width, uint32_t p_height)
{
	Surface* surface = (Surface*)(p_surface);
	std::get<1>(*surface) = p_width;
	std::get<2>(*surface) = p_height;
	std::get<4>(*surface) = true;
}

void RenderingContextDriverVulkan::surface_set_vsync_mode(
	SurfaceID p_surface, DisplayServerEnums::VSyncMode p_vsync_mode)
{
	Surface* surface = (Surface*)(p_surface);
	std::get<3>(*surface) = p_vsync_mode;
	std::get<4>(*surface) = true;
}

DisplayServerEnums::VSyncMode RenderingContextDriverVulkan::surface_get_vsync_mode(
	SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return std::get<3>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_enabled(
	SurfaceID p_surface, bool p_enabled)
{
	Surface* surface = (Surface*)(p_surface);
	std::get<5>(*surface) = p_enabled;
	std::get<4>(*surface) = true;
}

bool RenderingContextDriverVulkan::surface_get_hdr_output_enabled(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return std::get<5>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_reference_luminance(
	SurfaceID p_surface, float p_reference_luminance)
{
	Surface* surface = (Surface*)(p_surface);
	std::get<6>(*surface) = p_reference_luminance;
}

float RenderingContextDriverVulkan::surface_get_hdr_output_reference_luminance(
	SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return std::get<6>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_max_luminance(
	SurfaceID p_surface, float p_max_luminance)
{
	Surface* surface = (Surface*)(p_surface);
	std::get<7>(*surface) = p_max_luminance;
}

float RenderingContextDriverVulkan::surface_get_hdr_output_max_luminance(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return std::get<7>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_linear_luminance_scale(
	SurfaceID p_surface, float p_linear_luminance_scale)
{
	Surface* surface = (Surface*)(p_surface);
	std::get<8>(*surface) = p_linear_luminance_scale;
}

float RenderingContextDriverVulkan::surface_get_hdr_output_linear_luminance_scale(
	SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return std::get<8>(*surface);
}

float RenderingContextDriverVulkan::surface_get_hdr_output_max_value(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return MAX(std::get<7>(*surface) / MAX(std::get<6>(*surface), 1.0f), 1.0f);
}

uint32_t RenderingContextDriverVulkan::surface_get_width(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return std::get<1>(*surface);
}

uint32_t RenderingContextDriverVulkan::surface_get_height(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return std::get<2>(*surface);
}

void RenderingContextDriverVulkan::surface_set_needs_resize(
	SurfaceID p_surface, bool p_needs_resize)
{
	Surface* surface = (Surface*)(p_surface);
	std::get<4>(*surface) = p_needs_resize;
}

bool RenderingContextDriverVulkan::surface_get_needs_resize(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return std::get<4>(*surface);
}

void RenderingContextDriverVulkan::surface_destroy(SurfaceID p_surface)
{
	Surface* surface = (Surface*)(p_surface);
	vkDestroySurfaceKHR(
		instance, std::get<0>(*surface), get_allocation_callbacks(VK_OBJECT_TYPE_SURFACE_KHR));
	memdelete(surface);
}

bool RenderingContextDriverVulkan::is_debug_utils_enabled() const
{
	return enabled_instance_extension_names.has(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
}

bool RenderingContextDriverVulkan::is_colorspace_supported() const
{
	return enabled_instance_extension_names.has(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);
}

VkInstance RenderingContextDriverVulkan::instance_get() const { return instance; }

VkPhysicalDevice RenderingContextDriverVulkan::physical_device_get(uint32_t p_device_index) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());
	return physical_devices[p_device_index];
}

uint32_t RenderingContextDriverVulkan::queue_family_get_count(uint32_t p_device_index) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());
	return device_queue_families[p_device_index].size();
}

VkQueueFamilyProperties RenderingContextDriverVulkan::queue_family_get(
	uint32_t p_device_index, uint32_t p_queue_family_index) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());
	DEV_ASSERT(p_queue_family_index < queue_family_get_count(p_device_index));
	return device_queue_families[p_device_index][p_queue_family_index];
}

bool RenderingContextDriverVulkan::queue_family_supports_present(
		VkPhysicalDevice p_physical_device, uint32_t p_queue_family_index, SurfaceID p_surface) const
{
	DEV_ASSERT(p_physical_device != VK_NULL_HANDLE);
	DEV_ASSERT(p_surface != 0);

	Surface *surface = (Surface *)(p_surface);
	VkBool32 present_supported = VK_FALSE;
	VkResult err = vkGetPhysicalDeviceSurfaceSupportKHR(
			p_physical_device, p_queue_family_index, std::get<0>(*surface), &present_supported);

	return (err == VK_SUCCESS) && (present_supported == VK_TRUE);
}

const RenderingContextDriverVulkan::Functions& RenderingContextDriverVulkan::functions_get() const
{
	return functions;
}

#endif // VULKAN_ENABLED

#ifdef LAMBDA_VK_CALL_CONV
#undef LAMBDA_VK_CALL_CONV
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
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef KeyPress
#undef KeyPress
#endif
#ifdef KeyRelease
#undef KeyRelease
#endif
#ifdef FocusIn
#undef FocusIn
#endif
#ifdef FocusOut
#undef FocusOut
#endif
#ifdef Expose
#undef Expose
#endif
#ifdef FontChange
#undef FontChange
#endif
#ifdef Unsorted
#undef Unsorted
#endif
#ifdef Always
#undef Always
#endif
#ifdef Above
#undef Above
#endif
#ifdef Below
#undef Below
#endif

#include <thirdparty/misc/smolv.h>
#include "servers/display/display_server.h"

// RenderingShaderContainer default (Vulkan/SPIR-V) implementation

uint32_t RenderingShaderContainer::_format() const { return 0x43565053; }

uint32_t RenderingShaderContainer::_format_version() const { return FORMAT_VERSION; }

bool RenderingShaderContainer::_set_code_from_spirv(const ReflectShader& p_shader)
{
	const LocalVector<ReflectShaderStage>& p_spirv = p_shader.shader_stages;

	PackedByteArray code_bytes;
	shaders.resize(p_spirv.size());
	for (uint64_t i = 0; i < p_spirv.size(); i++) {
		RenderingShaderContainer::Shader& shader = shaders.ptrw()[i];
		if (debug_info_enabled) {
			// Store SPIR-V as is when debug info is required.
			shader.code_compressed_bytes = p_spirv[i].spirv_data();
			shader.code_compression_flags = 0;
			shader.code_decompressed_size = 0;
		}
		else {
			// Encode into smolv.
			Span<uint8_t> spirv = p_spirv[i].spirv().reinterpret<uint8_t>();
			smolv::ByteArray smolv_bytes;
			bool smolv_encoded = smolv::Encode(
				spirv.ptr(), spirv.size(), smolv_bytes, smolv::kEncodeFlagStripDebugInfo);
			ERR_FAIL_COND_V_MSG(!smolv_encoded, false, "Failed to compress SPIR-V into smolv.");

			code_bytes.resize(smolv_bytes.size());
			memcpy(code_bytes.ptrw(), smolv_bytes.data(), code_bytes.size());

			// Compress.
			uint32_t compressed_size = 0;
			shader.code_decompressed_size = code_bytes.size();
			shader.code_compressed_bytes.resize(code_bytes.size());

			bool compressed = compress_code(code_bytes.ptr(), code_bytes.size(),
				shader.code_compressed_bytes.ptrw(), &compressed_size,
				&shader.code_compression_flags);
			ERR_FAIL_COND_V_MSG(!compressed, false,
				vformat("Failed to compress native code to native for SPIR-V #%d.", i));

			shader.code_compressed_bytes.resize(compressed_size);

			// Indicate it uses smolv for compression.
			shader.code_compression_flags |= COMPRESSION_FLAG_SMOLV;
		}

		shader.shader_stage = p_spirv[i].shader_stage;
	}

	return true;
}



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
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef KeyPress
#undef KeyPress
#endif
#ifdef KeyRelease
#undef KeyRelease
#endif
#ifdef FocusIn
#undef FocusIn
#endif
#ifdef FocusOut
#undef FocusOut
#endif
#ifdef Expose
#undef Expose
#endif
#ifdef FontChange
#undef FontChange
#endif
#ifdef Unsorted
#undef Unsorted
#endif
#ifdef Always
#undef Always
#endif
#ifdef Above
#undef Above
#endif
#ifdef Below
#undef Below
#endif

#include "servers/display/display_server.h"

void VulkanHooks::reset()
{
	create_vulkan_instance = &_default_create_vulkan_instance;
	get_physical_device = &_default_get_physical_device;
	create_vulkan_device = &_default_create_vulkan_device;
	set_direct_queue_family_and_index = &_default_set_direct_queue_family_and_index;
	use_fragment_density_offsets = &_default_use_fragment_density_offsets;
	get_fragment_density_offsets = &_default_get_fragment_density_offsets;
	use_subsampled_images = &_default_use_subsampled_images;
	_is_bound = false;
}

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
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef KeyPress
#undef KeyPress
#endif
#ifdef KeyRelease
#undef KeyRelease
#endif
#ifdef FocusIn
#undef FocusIn
#endif
#ifdef FocusOut
#undef FocusOut
#endif
#ifdef Expose
#undef Expose
#endif
#ifdef FontChange
#undef FontChange
#endif
#ifdef Unsorted
#undef Unsorted
#endif
#ifdef Always
#undef Always
#endif
#ifdef Above
#undef Above
#endif
#ifdef Below
#undef Below
#endif
#endif // VULKAN_ENABLED


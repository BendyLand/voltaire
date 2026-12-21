/**************************************************************************/
/*  audio_media_servers.cc                                                */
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
#include "core/os/time.hh"
#include "core/os/os.hh"
#include "core/string/ustring.hh"
#include "core/math/vector2.hh"
#include "core/templates/rb_set.hh"
#include "core/io/file_access.hh"
#include "core/io/resource_io.hh"
#include "core/io/net_socket.hh"
#include "core/io/ip.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// MovieWriter
// ---------------------------------------------------------------------------

MovieWriter* MovieWriter::writers[MovieWriter::MAX_WRITERS];
uint32_t MovieWriter::writer_count = 0;

MovieWriter::MovieWriter(Format p_format) : format(p_format) {}

void MovieWriter::add_writer(MovieWriter* p_writer)
{
	ERR_FAIL_COND(writer_count == MAX_WRITERS);
	writers[writer_count++] = p_writer;
}

MovieWriter* MovieWriter::find_writer_for_file(const String& p_file)
{
	for (int32_t i = writer_count - 1; i >= 0; i--) {
		if (writers[i]->handles_file(p_file)) {
			return writers[i];
		}
	}
	return nullptr;
}

bool MovieWriter::handles_file(const String& p_path) const
{
	switch (format) {
	case FORMAT_PNG_WAV:
		return p_path.has_extension("png");
	case FORMAT_OGV:
		return p_path.has_extension("ogv");
	case FORMAT_MJPEG:
		return p_path.has_extension("avi");
	}
	return false;
}

void MovieWriter::get_supported_extensions(List<String>* r_extensions) const
{
	switch (format) {
	case FORMAT_PNG_WAV:
		r_extensions->push_back("png");
		break;
	case FORMAT_OGV:
		r_extensions->push_back("ogv");
		break;
	case FORMAT_MJPEG:
		r_extensions->push_back("avi");
		break;
	}
}

String MovieWriter::zeros_str(uint32_t p_index)
{
	char zeros[MAX_TRAILING_ZEROS + 1];
	for (uint32_t i = 0; i < MAX_TRAILING_ZEROS; i++) {
		uint32_t idx = MAX_TRAILING_ZEROS - i - 1;
		uint32_t digit = (p_index / uint32_t(Math::pow(double(10), double(idx)))) % 10;
		zeros[i] = '0' + digit;
	}
	zeros[MAX_TRAILING_ZEROS] = 0;
	return zeros;
}

Error MovieWriter::write_begin(
	const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path)
{
	switch (format) {
	case FORMAT_OGV:
#if defined(MODULE_THEORA_ENABLED) && defined(TOOLS_ENABLED)
		return _write_begin_ogv(p_movie_size, p_fps, p_base_path);
#else
		return ERR_UNAVAILABLE;
#endif
	case FORMAT_MJPEG:
#if defined(MODULE_JPG_ENABLED)
		return _write_begin_mjpeg(p_movie_size, p_fps, p_base_path);
#else
		return ERR_UNAVAILABLE;
#endif
	case FORMAT_PNG_WAV:
		break;
	}

	base_path = p_base_path.get_basename();
	if (base_path.is_relative_path()) {
		base_path = "res://" + base_path;
	}
	{
		uint32_t idx = 0;
		Ref<DirAccess> d = DirAccess::open(base_path.get_base_dir());
		ERR_FAIL_COND_V(d.is_null(), FAILED);
		String file = base_path.get_file();
		while (true) {
			String path = file + zeros_str(idx) + ".png";
			if (d->remove(path) != OK) {
				break;
			}
			idx++;
		}
	}

	f = FileAccess::open(base_path + ".wav", FileAccess::WRITE_READ);
	ERR_FAIL_COND_V(f.is_null(), ERR_CANT_OPEN);
	fps = p_fps;

	f->store_buffer((const uint8_t*)"RIFF", 4);
	int total_size = 4 + 8 + 16 + 8;
	f->store_32(total_size);
	f->store_buffer((const uint8_t*)"WAVE", 4);
	f->store_buffer((const uint8_t*)"fmt ", 4);

	uint32_t channels = 2;
	switch (speaker_mode) {
	case AudioServer::SPEAKER_MODE_STEREO: channels = 2; break;
	case AudioServer::SPEAKER_SURROUND_31: channels = 4; break;
	case AudioServer::SPEAKER_SURROUND_51: channels = 6; break;
	case AudioServer::SPEAKER_SURROUND_71: channels = 8; break;
	}

	f->store_32(16);
	f->store_16(1);
	f->store_16(channels);
	f->store_32(mix_rate);

	int bits_per_sample = 32;
	int blockalign = bits_per_sample / 8 * channels;
	int bytes_per_sec = mix_rate * blockalign;
	audio_block_size = (mix_rate / fps) * blockalign;

	f->store_32(bytes_per_sec);
	f->store_16(blockalign);
	f->store_16(bits_per_sample);
	f->store_buffer((const uint8_t*)"data", 4);
	f->store_32(0);
	wav_data_size_pos = f->get_position();
	return OK;
}

Error MovieWriter::write_frame(const Ref<Image>& p_image, const int32_t* p_audio_data)
{
	switch (format) {
	case FORMAT_OGV:
#if defined(MODULE_THEORA_ENABLED) && defined(TOOLS_ENABLED)
		return _write_frame_ogv(p_image, p_audio_data);
#else
		return ERR_UNAVAILABLE;
#endif
	case FORMAT_MJPEG:
#if defined(MODULE_JPG_ENABLED)
		return _write_frame_mjpeg(p_image, p_audio_data);
#else
		return ERR_UNAVAILABLE;
#endif
	case FORMAT_PNG_WAV:
		break;
	}

	ERR_FAIL_COND_V(f.is_null(), ERR_UNCONFIGURED);
	Vector<uint8_t> png_buffer = p_image->save_png_to_buffer();
	Ref<FileAccess> fi = FileAccess::open(base_path + zeros_str(frame_count) + ".png", FileAccess::WRITE);
	fi->store_buffer(png_buffer.ptr(), png_buffer.size());
	f->store_buffer((const uint8_t*)p_audio_data, audio_block_size);
	frame_count++;
	return OK;
}

void MovieWriter::write_end()
{
	switch (format) {
	case FORMAT_OGV:
#if defined(MODULE_THEORA_ENABLED) && defined(TOOLS_ENABLED)
		_write_end_ogv();
#endif
		return;
	case FORMAT_MJPEG:
#if defined(MODULE_JPG_ENABLED)
		_write_end_mjpeg();
#endif
		return;
	case FORMAT_PNG_WAV:
		break;
	}

	if (f.is_valid()) {
		uint32_t total_size = 4 + 8 + 16 + 8;
		uint32_t datasize = f->get_position() - wav_data_size_pos;
		f->seek(4);
		f->store_32(total_size + datasize);
		f->seek(0x28);
		f->store_32(datasize);
		f.unref();
	}
}

void MovieWriter::add_frame()
{
	const int movie_time_seconds = Engine::get_frames_drawn() / fps;
	const int frame_remainder = Engine::get_frames_drawn() % fps;
	const String movie_time =
		vformat("%s:%s:%s:%s", String::num(movie_time_seconds / 3600, 0).pad_zeros(2),
			String::num((movie_time_seconds % 3600) / 60, 0).pad_zeros(2),
			String::num(movie_time_seconds % 60, 0).pad_zeros(2),
			String::num(frame_remainder, 0).pad_zeros(2));

	if (DisplayServer::is_initialized()) {
		DisplayServer::window_set_title(vformat("MovieWriter: Frame %d (time: %s) - %s",
			Engine::get_frames_drawn(), movie_time, project_name), DisplayServerEnums::MAIN_WINDOW_ID);
	}

	RID main_vp_rid = Renderer::viewport_find_from_screen_attachment(
		DisplayServerEnums::MAIN_WINDOW_ID);
	RID main_vp_texture = Renderer::viewport_get_texture(main_vp_rid);
	Ref<Image> vp_tex = Renderer::texture_2d_get(main_vp_texture);

	if (vp_tex->get_size() != movie_size) {
		// Resize the texture to the output resolution if it differs from the current viewport size.
		// This ensures all frames have the same resolution, as not all video formats and players
		// support resolution changes during playback.

		const float src_aspect = vp_tex->get_size().aspect();
		const float dst_aspect = movie_size.aspect();

		int crop_width = vp_tex->get_size().width;
		int crop_height = vp_tex->get_size().height;
		int crop_x = 0;
		int crop_y = 0;

		// If the aspect ratio differs, crop the image to cover the base resolution's aspect ratio
		// in a way similar to `TextureRect.STRETCH_KEEP_ASPECT_COVERED`.
		if (src_aspect > dst_aspect) {
			// Source is wider, crop horizontally.
			crop_width = int(vp_tex->get_size().height * dst_aspect);
			crop_x = (vp_tex->get_size().width - crop_width) / 2;
			vp_tex->crop_from_point(crop_x, crop_y, crop_width, crop_height);
		}
		else if (src_aspect < dst_aspect) {
			// Source is taller, crop vertically.
			crop_height = int(vp_tex->get_size().width / dst_aspect);
			crop_y = (vp_tex->get_size().height - crop_height) / 2;
			vp_tex->crop_from_point(crop_x, crop_y, crop_width, crop_height);
		}

		vp_tex->resize(movie_size.width, movie_size.height, Image::INTERPOLATE_BILINEAR);
	}

	if (Renderer::viewport_is_using_hdr_2d(main_vp_rid)) {
		vp_tex->convert(Image::FORMAT_RGBA8);
		vp_tex->linear_to_srgb();
	}

	Renderer::viewport_set_measure_render_time(main_vp_rid, true);
	cpu_time +=
		Renderer::viewport_get_measured_render_time_cpu(main_vp_rid);
	cpu_time += Renderer::get_frame_setup_time_cpu();
	gpu_time +=
		Renderer::viewport_get_measured_render_time_gpu(main_vp_rid);

	AudioDriverManager::get_dummy_driver()->mix_audio(mix_rate / fps, audio_mix_buffer.ptr());

	uint64_t encoding_start_usec = Time::get_ticks_usec();
	write_frame(vp_tex, audio_mix_buffer.ptr());
	uint64_t encoding_end_usec = Time::get_ticks_usec();
	encoding_time_usec += encoding_end_usec - encoding_start_usec;
}

void MovieWriter::end() { write_end(); }

// ---------------------------------------------------------------------------
// AudioDriver & AudioDriverManager
// ---------------------------------------------------------------------------

#ifdef DEBUG_ENABLED
void AudioDriver::start_counting_ticks() { prof_ticks.set(OS::get_ticks_usec()); }

void AudioDriver::stop_counting_ticks()
{
	prof_time.add(OS::get_ticks_usec() - prof_ticks.get());
}
#endif // DEBUG_ENABLED

void AudioDriver::audio_server_process(int p_frames, int32_t* p_buffer, bool p_update_mix_time)
{
	if (p_update_mix_time) {
		update_mix_time(p_frames);
	}

	if (AudioServer::is_initialized()) {
		AudioServer::_driver_process(p_frames, p_buffer);
	}
}

void AudioDriver::update_mix_time(int p_frames)
{
	_last_mix_frames = p_frames;
	if (OS::is_initialized()) {
		_last_mix_time = OS::get_ticks_usec();
	}
}

double AudioDriver::get_time_since_last_mix()
{
	lock();
	uint64_t last_mix_time = _last_mix_time;
	unlock();
	return (OS::get_ticks_usec() - last_mix_time) / 1000000.0;
}

double AudioDriver::get_time_to_next_mix()
{
	lock();
	uint64_t last_mix_time = _last_mix_time;
	uint64_t last_mix_frames = _last_mix_frames;
	unlock();
	double total = (OS::get_ticks_usec() - last_mix_time) / 1000000.0;
	double mix_buffer = last_mix_frames / (double)get_mix_rate();
	return mix_buffer - total;
}

void AudioDriver::input_buffer_init(int driver_buffer_frames)
{
	const int input_buffer_channels = 2;
	input_buffer.resize(driver_buffer_frames * input_buffer_channels * 4);
	input_position = 0;
	input_size = 0;
}

void AudioDriver::input_buffer_write(int32_t sample)
{
	if ((int)input_position < input_buffer.size()) {
		input_buffer.write[input_position++] = sample;
		if ((int)input_position >= input_buffer.size()) {
			input_position = 0;
		}
		if ((int)input_size < input_buffer.size()) {
			input_size++;
		}
	}
	else {
		// This protection was added in GH-26505 due to a "possible crash".
		// This cannot have happened unless two non-locked threads entered function simultaneously,
		// which was possible when multiple calls to `AudioDriver::input_start()` did not raise an
		// error condition.
		WARN_PRINT("input_buffer_write: Invalid input_position=" + itos(input_position) +
				   " input_buffer.size()=" + itos(input_buffer.size()));
	}
}

AudioDriver::SpeakerMode AudioDriver::get_speaker_mode_by_total_channels(int p_channels) const
{
	switch (p_channels) {
	case 4:
		return SPEAKER_SURROUND_31;
	case 6:
		return SPEAKER_SURROUND_51;
	case 8:
		return SPEAKER_SURROUND_71;
	}

	// Default to STEREO
	return SPEAKER_MODE_STEREO;
}

int AudioDriver::get_total_channels_by_speaker_mode(AudioDriver::SpeakerMode p_mode) const
{
	switch (p_mode) {
	case SPEAKER_MODE_STEREO:
		return 2;
	case SPEAKER_SURROUND_31:
		return 4;
	case SPEAKER_SURROUND_51:
		return 6;
	case SPEAKER_SURROUND_71:
		return 8;
	}

	ERR_FAIL_V(2);
}

const char* AudioDriver::get_name() const
{
	return (ops && ops->get_name) ? ops->get_name(userdata) : "Dummy";
}

PackedStringArray AudioDriver::get_output_device_list()
{
	if (ops && ops->get_output_device_list) {
		return ops->get_output_device_list(userdata);
	}
	PackedStringArray list;
	list.push_back("Default");
	return list;
}

String AudioDriver::get_output_device()
{
	return (ops && ops->get_output_device) ? ops->get_output_device(userdata) : String("Default");
}

void AudioDriver::set_output_device(const String& p_name)
{
	if (ops && ops->set_output_device) {
		ops->set_output_device(userdata, p_name);
	}
}

Error AudioDriver::input_start()
{
	return (ops && ops->input_start) ? ops->input_start(userdata) : FAILED;
}

Error AudioDriver::input_stop()
{
	return (ops && ops->input_stop) ? ops->input_stop(userdata) : FAILED;
}

PackedStringArray AudioDriver::get_input_device_list()
{
	if (ops && ops->get_input_device_list) {
		return ops->get_input_device_list(userdata);
	}
	PackedStringArray list;
	list.push_back("Default");
	return list;
}

String AudioDriver::get_input_device()
{
	return (ops && ops->get_input_device) ? ops->get_input_device(userdata) : String("Default");
}

void AudioDriver::set_input_device(const String& p_name)
{
	if (ops && ops->set_input_device) {
		ops->set_input_device(userdata, p_name);
	}
}

Error AudioDriver::init() {
	if (ops && ops->init) {
		return ops->init(userdata);
	}
	_dummy_active.clear();
	_dummy_exit_thread.clear();
	_dummy_samples_in = nullptr;

	if (_dummy_mix_rate == -1) {
		_dummy_mix_rate = _get_configured_mix_rate();
	}

	_dummy_channels = get_channels();
	_dummy_samples_in = memnew_arr(int32_t, size_t(_dummy_buffer_frames) * _dummy_channels);

	if (_dummy_use_threads) {
		_dummy_thread.start(AudioDriver::_dummy_thread_func, this);
	}

	return OK;
}

void AudioDriver::_dummy_thread_func(void *p_udata) {
	AudioDriver *ad = static_cast<AudioDriver *>(p_udata);

	uint64_t usdelay = (ad->_dummy_buffer_frames / float(ad->_dummy_mix_rate)) * 1000000;

	while (!ad->_dummy_exit_thread.is_set()) {
		if (ad->_dummy_active.is_set()) {
			ad->lock();
			ad->start_counting_ticks();

			ad->audio_server_process(ad->_dummy_buffer_frames, ad->_dummy_samples_in);

			ad->stop_counting_ticks();
			ad->unlock();
		}

		OS::delay_usec(usdelay);
	}
}

void AudioDriver::start() {
	if (ops && ops->start) {
		ops->start(userdata);
		return;
	}
	_dummy_active.set();
}

int AudioDriver::get_mix_rate() const {
	return (ops && ops->get_mix_rate) ? ops->get_mix_rate(userdata) : _dummy_mix_rate;
}

int AudioDriver::get_input_mix_rate() const {
	return (ops && ops->get_input_mix_rate) ? ops->get_input_mix_rate(userdata) : get_mix_rate();
}

AudioDriver::SpeakerMode AudioDriver::get_speaker_mode() const {
	return (ops && ops->get_speaker_mode) ? ops->get_speaker_mode(userdata) : SpeakerMode(_dummy_speaker_mode);
}

float AudioDriver::get_latency() {
	return (ops && ops->get_latency) ? ops->get_latency(userdata) : 0.0f;
}

void AudioDriver::lock() {
	if (ops && ops->lock) {
		ops->lock(userdata);
		return;
	}
	_dummy_mutex.lock();
}

void AudioDriver::unlock() {
	if (ops && ops->unlock) {
		ops->unlock(userdata);
		return;
	}
	_dummy_mutex.unlock();
}

void AudioDriver::set_use_threads(bool p_use_threads) {
	_dummy_use_threads = p_use_threads;
}

void AudioDriver::set_speaker_mode(SpeakerMode p_mode) {
	_dummy_speaker_mode = p_mode;
}

void AudioDriver::set_mix_rate(int p_rate) {
	_dummy_mix_rate = p_rate;
}

uint32_t AudioDriver::get_channels() const {
	static const int channels_for_mode[4] = { 2, 4, 8, 16 };
	return channels_for_mode[_dummy_speaker_mode];
}

void AudioDriver::mix_audio(int p_frames, int32_t *p_buffer) {
	ERR_FAIL_COND(!_dummy_active.is_set()); // If not active, should not mix.
	ERR_FAIL_COND(_dummy_use_threads == true); // If using threads, this will not work well.

	uint32_t todo = p_frames;
	while (todo) {
		uint32_t to_mix = MIN(_dummy_buffer_frames, todo);
		lock();
		audio_server_process(to_mix, _dummy_samples_in);
		unlock();

		uint32_t total_samples = to_mix * _dummy_channels;

		for (uint32_t i = 0; i < total_samples; i++) {
			p_buffer[i] = _dummy_samples_in[i];
		}

		todo -= to_mix;
		p_buffer += total_samples;
	}
}

void AudioDriver::finish() {
	if (ops && ops->finish) {
		ops->finish(userdata);
		return;
	}
	if (_dummy_use_threads) {
		_dummy_exit_thread.set();
		if (_dummy_thread.is_started()) {
			_dummy_thread.wait_to_finish();
		}
	}

	if (_dummy_samples_in) {
		memdelete_arr(_dummy_samples_in);
		_dummy_samples_in = nullptr;
	}
}

bool AudioDriver::is_stream_registered_as_sample(const Ref<AudioStream>& p_stream) const {
	return (ops && ops->is_stream_registered_as_sample) ? ops->is_stream_registered_as_sample(userdata, p_stream) : false;
}

void AudioDriver::register_sample(const Ref<AudioSample>& p_sample) {
	if (ops && ops->register_sample) {
		ops->register_sample(userdata, p_sample);
	}
}

void AudioDriver::unregister_sample(const Ref<AudioSample>& p_sample) {
	if (ops && ops->unregister_sample) {
		ops->unregister_sample(userdata, p_sample);
	}
}

void AudioDriver::start_sample_playback(const Ref<AudioSamplePlayback>& p_playback) {
	if (ops && ops->start_sample_playback) {
		ops->start_sample_playback(userdata, p_playback);
	}
}

void AudioDriver::stop_sample_playback(const Ref<AudioSamplePlayback>& p_playback) {
	if (ops && ops->stop_sample_playback) {
		ops->stop_sample_playback(userdata, p_playback);
	}
}

void AudioDriver::set_sample_playback_pause(const Ref<AudioSamplePlayback>& p_playback, bool p_paused) {
	if (ops && ops->set_sample_playback_pause) {
		ops->set_sample_playback_pause(userdata, p_playback, p_paused);
	}
}

double AudioDriver::get_sample_playback_position(const Ref<AudioSamplePlayback>& p_playback) {
	return (ops && ops->get_sample_playback_position) ? ops->get_sample_playback_position(userdata, p_playback) : 0.0;
}

void AudioDriver::update_sample_playback_pitch_scale(const Ref<AudioSamplePlayback>& p_playback, float p_pitch_scale) {
	if (ops && ops->update_sample_playback_pitch_scale) {
		ops->update_sample_playback_pitch_scale(userdata, p_playback, p_pitch_scale);
	}
}

void AudioDriver::set_sample_playback_bus_volumes_linear(const Ref<AudioSamplePlayback>& p_playback,
	const HashMap<String, Vector<AudioFrame>>& p_bus_volumes)
{
	if (ops && ops->set_sample_playback_bus_volumes_linear) {
		ops->set_sample_playback_bus_volumes_linear(userdata, p_playback, p_bus_volumes);
	}
}

AudioDriver AudioDriverManager::dummy_driver;
AudioDriver* AudioDriverManager::drivers[AudioDriverManager::MAX_DRIVERS] = {
	&AudioDriverManager::dummy_driver,
};
int AudioDriverManager::driver_count = 1;
AudioDriver* AudioDriverManager::active_driver = &AudioDriverManager::dummy_driver;

void AudioDriverManager::add_driver(AudioDriver* p_driver)
{
	ERR_FAIL_COND(driver_count >= MAX_DRIVERS);
	drivers[driver_count - 1] = p_driver;

	// Last driver is always our dummy driver
	drivers[driver_count++] = &AudioDriverManager::dummy_driver;
}

int AudioDriverManager::get_driver_count() { return driver_count; }

AudioDriver* AudioDriverManager::get_driver(int p_driver)
{
	ERR_FAIL_INDEX_V(p_driver, driver_count, nullptr);
	return drivers[p_driver];
}

void AudioDriverManager::set_active_driver(AudioDriver* p_driver)
{
	active_driver = p_driver ? p_driver : &dummy_driver;
}

void AudioDriverManager::initialize(int) {}

// ---------------------------------------------------------------------------
// AudioServer
// ---------------------------------------------------------------------------

#ifdef TOOLS_ENABLED
#define MARK_EDITED this->obj->set_edited(true);
#else
#define MARK_EDITED
#endif

void AudioServer::_driver_process(int p_frames, int32_t* p_buffer)
{
	data->mix_count++;
	int todo = p_frames;

#ifdef DEBUG_ENABLED
	uint64_t prof_ticks = OS::get_ticks_usec();
#endif

	if (data->channel_count != get_channel_count()) {
		// Amount of channels changed due to a output_device change
		// reinitialize the buses channels and buffers
		init_channels_and_buffers();
	}

	ERR_FAIL_COND_MSG(data->buses.is_empty() && todo, "AudioServer bus count is less than 1.");
	while (todo) {
		if (data->to_mix == 0) {
			_mix_step();
		}

		int to_copy = MIN(data->to_mix, todo);

		Bus* master = data->buses[0];

		int from = data->buffer_size - data->to_mix;
		int from_buf = p_frames - todo;

		// master master, send to output
		int cs = master->channels.size();

		// Take away 1 from the stride, as we are manually incrementing by 1 for stereo.
		uintptr_t stride_minus_one = (cs * 2) - 1;

		for (int k = 0; k < cs; k++) {
			// The destination start for data will be the same in all cases.
			int32_t* dest = &p_buffer[from_buf * (cs * 2) + (k * 2)];

#ifdef DEBUG_ENABLED
			if (!data->debug_mute && master->channels[k].active) {
#else
			if (master->channels[k].active) {
#endif // DEBUG_ENABLED
				const AudioFrame* buf = master->channels[k].buffer.ptr();

				for (int j = 0; j < to_copy; j++) {
					float l = CLAMP(buf[from + j].left, -1.0, 1.0);
					int32_t vl = l * ((1 << 20) - 1);
					int32_t vl2 = (vl < 0 ? -1 : 1) * (Math::abs(vl) << 11);
					*dest = vl2;
					dest++;

					float r = CLAMP(buf[from + j].right, -1.0, 1.0);
					int32_t vr = r * ((1 << 20) - 1);
					int32_t vr2 = (vr < 0 ? -1 : 1) * (Math::abs(vr) << 11);
					*dest = vr2;
					dest += stride_minus_one;
				}

			}
			else {
				// Bizarrely, profiling indicates that detecting the common case of cs == 1,
				// k == 0, and using memset is SLOWER than setting them individually.
				// Perhaps it gets optimized to a faster instruction than memset.
				for (int j = 0; j < to_copy; j++) {
					*dest = 0;
					dest++;
					*dest = 0;
					dest += stride_minus_one;
				}
			}
		}

		todo -= to_copy;
		data->to_mix -= to_copy;
	}

#ifdef DEBUG_ENABLED
	data->prof_time.add(OS::get_ticks_usec() - prof_ticks);
#endif
}

void AudioServer::_mix_step()
{
	bool solo_mode = false;

	for (int i = 0; i < data->buses.size(); i++) {
		Bus* bus = data->buses[i];
		bus->index_cache = i; // might be moved around by editor, so..
		for (int k = 0; k < bus->channels.size(); k++) {
			bus->channels.write[k].used = false;
		}

		if (bus->solo) {
			// solo chain
			solo_mode = true;
			bus->soloed = true;
			do {
				if (bus != data->buses[0]) {
					// everything has a send save for master bus
					if (!data->bus_map.has(bus->send)) {
						bus = data->buses[0]; // send to master
					}
					else {
						int prev_index_cache = bus->index_cache;
						bus = data->bus_map[bus->send];
						if (prev_index_cache >= bus->index_cache) { // invalid, send to master
							bus = data->buses[0];
						}
					}

					bus->soloed = true;
				}
				else {
					bus = nullptr;
				}

			} while (bus);
		}
		else {
			bus->soloed = false;
		}
	}
	// This is legacy code from 3.x that allows video players and other audio sources that do not
	// implement AudioStreamPlayback to output audio.
	for (CallbackItem* ci : data->mix_callback_list) {
		ci->first(ci->second);
	}

	// Main mixing loop for audio streams.
	// The basic idea here is to copy the samples returned by the AudioStreamPlayback's mix function
	// into the audio buffers,
	//  while always maintaining a lookahead buffer of size LOOKAHEAD_BUFFER_SIZE to allow fade-outs
	//  for sudden stoppages.
	for (AudioStreamPlaybackListNode* playback : data->playback_list) {
		// Paused streams are no-ops. Don't even mix audio from the stream playback.
		if (playback->state.load() == AudioStreamPlaybackListNode::PAUSED) {
			continue;
		}

		if (playback->stream_playback->get_is_sample()) {
			continue;
		}

		// If `fading_out` is true, we're in the process of fading out the stream playback.
		// TODO: Currently this sets the volume of the stream to 0 which creates a linear
		// interpolation between its previous volume and silence.
		//  A more punchy option for fading out could be to just use the lookahead buffer.
		bool fading_out =
			playback->state.load() == AudioStreamPlaybackListNode::FADE_OUT_TO_DELETION ||
			playback->state.load() == AudioStreamPlaybackListNode::FADE_OUT_TO_PAUSE;

		AudioFrame* buf = data->mix_buffer.ptrw();

		// Copy the old contents of the lookahead buffer into the beginning of the mix buffer.
		for (int i = 0; i < LOOKAHEAD_BUFFER_SIZE; i++) {
			buf[i] = playback->lookahead[i];
		}

		// Mix the audio stream.
		unsigned int mixed_frames = playback->stream_playback->mix(
			&buf[LOOKAHEAD_BUFFER_SIZE], playback->pitch_scale.get(), data->buffer_size);

		if (data->tag_used_audio_streams && playback->stream_playback->is_playing()) {
			playback->stream_playback->tag_used_streams();
		}

		// Check to see if the stream has run out of samples.
		if (mixed_frames != data->buffer_size) {
			// We know we have at least the size of our lookahead buffer for fade-out purposes.

			float fadeout_base = 0.94;
			float fadeout_coefficient = 1;
			static_assert(LOOKAHEAD_BUFFER_SIZE == 64,
				"Update fadeout_base and comment here if you change LOOKAHEAD_BUFFER_SIZE.");
			// 0.94 ^ 64 = 0.01906. There might still be a pop but it'll be way better than if we
			// didn't do this.
			for (unsigned int idx = mixed_frames; idx < data->buffer_size; idx++) {
				fadeout_coefficient *= fadeout_base;
				buf[idx] *= fadeout_coefficient;
			}
			AudioStreamPlaybackListNode::PlaybackState new_state;
			new_state = AudioStreamPlaybackListNode::AWAITING_DELETION;
			playback->state.store(new_state);
		}
		else {
			// Move the last little bit of what we just mixed into our lookahead buffer for the next
			// call to _mix_step.
			for (int i = 0; i < LOOKAHEAD_BUFFER_SIZE; i++) {
				playback->lookahead[i] = buf[data->buffer_size + i];
			}
		}

		// Get the bus details for this playback. This contains information about which buses the
		// playback is assigned to and the volume of the playback on each bus.
		AudioStreamPlaybackBusDetails* bus_details_ptr = playback->bus_details.load();
		ERR_FAIL_NULL(bus_details_ptr);
		// Make a copy of the bus details so we can modify it without worrying about other threads.
		AudioStreamPlaybackBusDetails bus_details = *bus_details_ptr;

		// Mix to any active buses.
		for (int idx = 0; idx < MAX_BUSES_PER_PLAYBACK; idx++) {
			if (!bus_details.first[idx]) {
				continue;
			}
			// This is the AudioServer-internal index of the bus we're mixing to in this step of the
			// loop. Not to be confused with `idx` which is an index into
			// `AudioStreamPlaybackBusDetails` member var arrays.
			int bus_idx = thread_find_bus_index(bus_details.second.first[idx]);

			// It's important to know whether or not this bus was active in the previous mix step of
			// this stream. If it was, we need to perform volume interpolation to avoid pops.
			int prev_bus_idx = -1;
			for (int search_idx = 0; search_idx < MAX_BUSES_PER_PLAYBACK; search_idx++) {
				if (!playback->prev_bus_details->first[search_idx]) {
					continue;
				}
				// If the Strings of the buses match, we've found the previous bus index. This
				// indicates that this playback mixed to `prev_bus_details->second.first[prev_bus_index]` in
				// the previous mix step, which gives us a way to look up the playback's previous
				// volume.
				if (playback->prev_bus_details->second.first[search_idx].hash() ==
					bus_details.second.first[idx].hash()) {
					prev_bus_idx = search_idx;
					break;
				}
			}

			// It's now time to mix to the bus. We do this by going through each channel of the bus
			// and mixing to it.
			//  The channels correspond to output channels of the audio device, e.g. stereo or 5.1.
			//  To reduce needless nesting, this is done with a helper method named
			//  `_mix_step_for_channel`.
			for (int channel_idx = 0; channel_idx < data->channel_count; channel_idx++) {
				AudioFrame* channel_buf = thread_get_channel_mix_buffer(bus_idx, channel_idx);
				// TODO: This `fading_out` check could be replaced with with an exponential fadeout
				// of the samples from the lookahead buffer for more punchy results.
				if (fading_out) {
					bus_details.second.second[idx][channel_idx] = AudioFrame(0, 0);
				}
				AudioFrame channel_vol = bus_details.second.second[idx][channel_idx];

				// If this bus was not active in the previous mix step, we want to start playback at
				// the full volume to avoid crushing transients.
				AudioFrame prev_channel_vol = channel_vol;
				// If this bus was active in the previous mix step, we need to interpolate between
				// the previous volume and the current volume to avoid pops. Set
				// `prev_channel_volume` accordingly.
				if (prev_bus_idx != -1) {
					prev_channel_vol =
						playback->prev_bus_details->second.second[prev_bus_idx][channel_idx];
				}
				_mix_step_for_channel(channel_buf, buf, prev_channel_vol, channel_vol,
					playback->attenuation_filter_cutoff_hz.get(), playback->highshelf_gain.get(),
					&playback->filter_process[channel_idx * 2],
					&playback->filter_process[channel_idx * 2 + 1]);
			}
		}

		// Now go through and fade-out any buses that were being played to previously that we missed
		// by going through current data.
		for (int idx = 0; idx < MAX_BUSES_PER_PLAYBACK; idx++) {
			if (!playback->prev_bus_details->first[idx]) {
				continue;
			}
			int bus_idx = thread_find_bus_index(playback->prev_bus_details->second.first[idx]);

			int current_bus_idx = -1;
			for (int search_idx = 0; search_idx < MAX_BUSES_PER_PLAYBACK; search_idx++) {
				if (bus_details.second.first[search_idx] == playback->prev_bus_details->second.first[idx]) {
					current_bus_idx = search_idx;
				}
			}
			if (current_bus_idx != -1) {
				// If we found a corresponding bus in the current bus assignments, we've already
				// mixed to this bus.
				continue;
			}

			for (int channel_idx = 0; channel_idx < data->channel_count; channel_idx++) {
				AudioFrame* channel_buf = thread_get_channel_mix_buffer(bus_idx, channel_idx);
				AudioFrame prev_channel_vol = playback->prev_bus_details->second.second[idx][channel_idx];
				// Fade out to silence. This could be replaced with an exponential fadeout of the
				// samples from the lookahead buffer for more punchy results.
				_mix_step_for_channel(channel_buf, buf, prev_channel_vol, AudioFrame(0, 0),
					playback->attenuation_filter_cutoff_hz.get(), playback->highshelf_gain.get(),
					&playback->filter_process[channel_idx * 2],
					&playback->filter_process[channel_idx * 2 + 1]);
			}
		}

		// Copy the bus details we mixed with to the previous bus details to maintain volume ramps.
		for (int i = 0; i < MAX_BUSES_PER_PLAYBACK; i++) {
			playback->prev_bus_details->first[i] = bus_details.first[i];
		}
		for (int i = 0; i < MAX_BUSES_PER_PLAYBACK; i++) {
			playback->prev_bus_details->second.first[i] = bus_details.second.first[i];
		}
		for (int i = 0; i < MAX_BUSES_PER_PLAYBACK; i++) {
			for (int j = 0; j < MAX_CHANNELS_PER_BUS; j++) {
				playback->prev_bus_details->second.second[i][j] = bus_details.second.second[i][j];
			}
		}

		switch (playback->state.load()) {
		case AudioStreamPlaybackListNode::AWAITING_DELETION:
		case AudioStreamPlaybackListNode::FADE_OUT_TO_DELETION:
			// Remove the playback from the list.
			_delete_stream_playback_list_node(playback);
			break;
		case AudioStreamPlaybackListNode::FADE_OUT_TO_PAUSE: {
			// Pause the stream.
			playback->state.store(AudioStreamPlaybackListNode::PAUSED);
		} break;
		case AudioStreamPlaybackListNode::PLAYING:
		case AudioStreamPlaybackListNode::PAUSED:
			// No-op!
			break;
		}
	}

	// Now that all of the buses have their audio sources mixed into them, we can process the
	// effects and bus sends.
	for (int i = data->buses.size() - 1; i >= 0; i--) {
		Bus* bus = data->buses[i];

		for (int k = 0; k < bus->channels.size(); k++) {
			if (bus->channels[k].active && !bus->channels[k].used) {
				// Buffer was not used, but it's still active, so it must be cleaned.
				AudioFrame* buf = bus->channels.write[k].buffer.ptrw();

				for (uint32_t j = 0; j < data->buffer_size; j++) {
					buf[j] = AudioFrame(0, 0);
				}
			}
		}

		// Process effects.
		if (!bus->bypass) {
			for (int j = 0; j < bus->effects.size(); j++) {
				if (!bus->effects[j].enabled) {
					continue;
				}

#ifdef DEBUG_ENABLED
				uint64_t ticks = OS::get_ticks_usec();
#endif

				for (int k = 0; k < bus->channels.size(); k++) {
					if (!(bus->channels[k].active ||
							bus->channels[k].effect_instances[j]->process_silence())) {
						continue;
					}
					bus->channels.write[k].effect_instances.write[j]->process(
						bus->channels[k].buffer.ptr(), data->temp_buffer.write[k].ptrw(), data->buffer_size);
				}

				// Swap buffers, so internal buffer always has the right data.
				for (int k = 0; k < bus->channels.size(); k++) {
					if (!(data->buses[i]->channels[k].active ||
							bus->channels[k].effect_instances[j]->process_silence())) {
						continue;
					}
					SWAP(bus->channels.write[k].buffer, data->temp_buffer.write[k]);
				}

#ifdef DEBUG_ENABLED
				bus->effects.write[j].prof_time += OS::get_ticks_usec() - ticks;
#endif
			}
		}

		// Process send.

		Bus* send = nullptr;

		if (i > 0) {
			// Everything has a send except for the master bus.
			if (!data->bus_map.has(bus->send)) {
				send = data->buses[0];
			}
			else {
				send = data->bus_map[bus->send];
				if (send->index_cache >= bus->index_cache) { // Invalid, send to master.
					send = data->buses[0];
				}
			}
		}

		for (int k = 0; k < bus->channels.size(); k++) {
			if (!bus->channels[k].active) {
				bus->channels.write[k].peak_volume =
					AudioFrame(AUDIO_MIN_PEAK_DB, AUDIO_MIN_PEAK_DB);
				continue;
			}

			AudioFrame* buf = bus->channels.write[k].buffer.ptrw();

			AudioFrame peak = AudioFrame(0, 0);

			float volume = Math::db_to_linear(bus->volume_db);

			if (solo_mode) {
				if (!bus->soloed) {
					volume = 0.0;
				}
			}
			else {
				if (bus->mute) {
					volume = 0.0;
				}
			}

			// Apply volume and compute peak.
			for (uint32_t j = 0; j < data->buffer_size; j++) {
				buf[j] *= volume;

				float l = Math::abs(buf[j].left);
				if (l > peak.left) {
					peak.left = l;
				}
				float r = Math::abs(buf[j].right);
				if (r > peak.right) {
					peak.right = r;
				}
			}

			bus->channels.write[k].peak_volume =
				AudioFrame(Math::linear_to_db(peak.left + AUDIO_PEAK_OFFSET),
					Math::linear_to_db(peak.right + AUDIO_PEAK_OFFSET));

			if (!bus->channels[k].used) {
				// See if any audio is contained, because channel was not used.

				if (MAX(peak.right, peak.left) > Math::db_to_linear(data->channel_disable_threshold_db)) {
					bus->channels.write[k].last_mix_with_audio = data->mix_frames;
				}
				else if (data->mix_frames - bus->channels[k].last_mix_with_audio >
						   data->channel_disable_frames) {
					bus->channels.write[k].active = false;
					continue; // went inactive, don't mix.
				}
			}

			if (send) {
				// If not master bus, send.
				AudioFrame* target_buf = thread_get_channel_mix_buffer(send->index_cache, k);

				for (uint32_t j = 0; j < data->buffer_size; j++) {
					target_buf[j] += buf[j];
				}
			}
		}
	}

	data->mix_frames += data->buffer_size;
	data->to_mix = data->buffer_size;
}

void AudioServer::_mix_step_for_channel(AudioFrame* p_out_buf, AudioFrame* p_source_buf,
	AudioFrame p_vol_start, AudioFrame p_vol_final, float p_attenuation_filter_cutoff_hz,
	float p_highshelf_gain, AudioFilterSW::Processor* p_processor_l,
	AudioFilterSW::Processor* p_processor_r)
{
	// TODO: In the future it could be nice to replace all of these hardcoded effects with something
	// a bit cleaner and more flexible, but for now this is what we do to support 3D audio players.
	if (p_highshelf_gain != 0) {
		AudioFilterSW filter;
		filter.set_mode(AudioFilterSW::HIGHSHELF);
		filter.set_sampling_rate(AudioServer::get_mix_rate());
		filter.set_cutoff(p_attenuation_filter_cutoff_hz);
		filter.set_resonance(1);
		filter.set_stages(1);
		filter.set_gain(p_highshelf_gain);

		ERR_FAIL_NULL(p_processor_l);
		ERR_FAIL_NULL(p_processor_r);

		bool is_just_started = p_vol_start.left == 0 && p_vol_start.right == 0;
		p_processor_l->set_filter(&filter, /* clear_history= */ is_just_started);
		p_processor_l->update_coeffs(data->buffer_size);
		p_processor_r->set_filter(&filter, /* clear_history= */ is_just_started);
		p_processor_r->update_coeffs(data->buffer_size);

		for (unsigned int frame_idx = 0; frame_idx < data->buffer_size; frame_idx++) {
			// TODO: Make lerp speed buffer-size-invariant if buffer_size ever becomes a project
			// setting to avoid very small buffer sizes causing pops due to too-fast lerps.
			float lerp_param = (float)frame_idx / data->buffer_size;
			AudioFrame vol = p_vol_final * lerp_param + (1 - lerp_param) * p_vol_start;
			AudioFrame mixed = vol * p_source_buf[frame_idx];
			p_processor_l->process_one_interp(mixed.left);
			p_processor_r->process_one_interp(mixed.right);
			p_out_buf[frame_idx] += mixed;
		}

	}
	else {
		for (unsigned int frame_idx = 0; frame_idx < data->buffer_size; frame_idx++) {
			// TODO: Make lerp speed buffer-size-invariant if buffer_size ever becomes a project
			// setting to avoid very small buffer sizes causing pops due to too-fast lerps.
			float lerp_param = (float)frame_idx / data->buffer_size;
			p_out_buf[frame_idx] += (p_vol_final * lerp_param + (1 - lerp_param) * p_vol_start) *
									p_source_buf[frame_idx];
		}
	}
}

AudioServer::AudioStreamPlaybackListNode* AudioServer::_find_playback_list_node(
	Ref<AudioStreamPlayback> p_playback)
{
	for (AudioStreamPlaybackListNode* playback_list_node : data->playback_list) {
		if (playback_list_node->stream_playback == p_playback) {
			return playback_list_node;
		}
	}
	return nullptr;
}

void AudioServer::_delete_stream_playback(Ref<AudioStreamPlayback> p_playback)
{
	ERR_FAIL_COND(p_playback.is_null());
	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (playback_node) {
		_delete_stream_playback_list_node(playback_node);
	}
}

void AudioServer::_delete_stream_playback_list_node(AudioStreamPlaybackListNode* p_playback_node)
{
	// Remove the playback from the list, registering a destructor to be run on the main thread.
	data->playback_list.erase(p_playback_node, [](AudioStreamPlaybackListNode* p) {
		delete p->prev_bus_details;
		delete p->bus_details.load();
		p->stream_playback.unref();
		delete p;
	});
}

bool AudioServer::thread_has_channel_mix_buffer(int p_bus, int p_buffer)
{
	if (p_bus < 0 || p_bus >= data->buses.size()) {
		return false;
	}
	if (p_buffer < 0 || p_buffer >= data->buses[p_bus]->channels.size()) {
		return false;
	}
	return true;
}

AudioFrame* AudioServer::thread_get_channel_mix_buffer(int p_bus, int p_buffer)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), nullptr);
	ERR_FAIL_INDEX_V(p_buffer, data->buses[p_bus]->channels.size(), nullptr);

	AudioFrame* buf_data = data->buses.write[p_bus]->channels.write[p_buffer].buffer.ptrw();

	if (!data->buses[p_bus]->channels[p_buffer].used) {
		data->buses.write[p_bus]->channels.write[p_buffer].used = true;
		data->buses.write[p_bus]->channels.write[p_buffer].active = true;
		data->buses.write[p_bus]->channels.write[p_buffer].last_mix_with_audio = data->mix_frames;
		for (uint32_t i = 0; i < data->buffer_size; i++) {
			buf_data[i] = AudioFrame(0, 0);
		}
	}

	return buf_data;
}

int AudioServer::thread_get_mix_buffer_size() { return data->buffer_size; }

int AudioServer::thread_find_bus_index(const String& p_name)
{
	if (data->bus_map.has(p_name)) {
		return data->bus_map[p_name]->index_cache;
	}
	else {
		return 0;
	}
}

#ifdef DEBUG_ENABLED
void AudioServer::set_debug_mute(bool p_mute) { data->debug_mute = p_mute; }

bool AudioServer::get_debug_mute() { return data->debug_mute; }
#endif // DEBUG_ENABLED

int AudioServer::get_bus_count() { return data->buses.size(); }

String AudioServer::get_bus_name(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), String());
	return data->buses[p_bus]->name;
}

int AudioServer::get_bus_index(const String& p_bus_name)
{
	for (int i = 0; i < data->buses.size(); ++i) {
		if (data->buses[i]->name == p_bus_name) {
			return i;
		}
	}
	return -1;
}

float AudioServer::get_bus_volume_db(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);
	return data->buses[p_bus]->volume_db;
}

void AudioServer::set_bus_volume_linear(int p_bus, float p_volume_linear)
{
	set_bus_volume_db(p_bus, Math::linear_to_db(p_volume_linear));
}

float AudioServer::get_bus_volume_linear(int p_bus)
{
	return Math::db_to_linear(get_bus_volume_db(p_bus));
}

int AudioServer::get_bus_channels(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);
	return data->buses[p_bus]->channels.size();
}

String AudioServer::get_bus_send(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), String());
	return data->buses[p_bus]->send;
}

bool AudioServer::is_bus_solo(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);

	return data->buses[p_bus]->solo;
}

bool AudioServer::is_bus_mute(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);

	return data->buses[p_bus]->mute;
}

void AudioServer::set_bus_mute(int p_bus, bool p_enable)
{
	ERR_FAIL_COND(!data);
	ERR_FAIL_INDEX(p_bus, data->buses.size());
	data->buses[p_bus]->mute = p_enable;
}

bool AudioServer::is_bus_bypassing_effects(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);

	return data->buses[p_bus]->bypass;
}

int AudioServer::get_bus_effect_count(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);

	return data->buses[p_bus]->effects.size();
}

Ref<AudioEffectInstance> AudioServer::get_bus_effect_instance(
	int p_bus, int p_effect, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), Ref<AudioEffectInstance>());
	ERR_FAIL_INDEX_V(p_effect, data->buses[p_bus]->effects.size(), Ref<AudioEffectInstance>());
	ERR_FAIL_INDEX_V(p_channel, data->buses[p_bus]->channels.size(), Ref<AudioEffectInstance>());

	return data->buses[p_bus]->channels[p_channel].effect_instances[p_effect];
}

Ref<AudioEffect> AudioServer::get_bus_effect(int p_bus, int p_effect)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), Ref<AudioEffect>());
	ERR_FAIL_INDEX_V(p_effect, data->buses[p_bus]->effects.size(), Ref<AudioEffect>());

	return data->buses[p_bus]->effects[p_effect].effect;
}

bool AudioServer::is_bus_effect_enabled(int p_bus, int p_effect)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);
	ERR_FAIL_INDEX_V(p_effect, data->buses[p_bus]->effects.size(), false);
	return data->buses[p_bus]->effects[p_effect].enabled;
}

float AudioServer::get_bus_peak_volume_left_db(int p_bus, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);
	ERR_FAIL_INDEX_V(p_channel, data->buses[p_bus]->channels.size(), 0);

	return data->buses[p_bus]->channels[p_channel].peak_volume.left;
}

float AudioServer::get_bus_peak_volume_right_db(int p_bus, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);
	ERR_FAIL_INDEX_V(p_channel, data->buses[p_bus]->channels.size(), 0);

	return data->buses[p_bus]->channels[p_channel].peak_volume.right;
}

bool AudioServer::is_bus_channel_active(int p_bus, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);
	ERR_FAIL_INDEX_V(p_channel, data->buses[p_bus]->channels.size(), false);

	return data->buses[p_bus]->channels[p_channel].active;
}

void AudioServer::set_playback_speed_scale(float p_scale)
{
	ERR_FAIL_COND(p_scale <= 0);

	data->playback_speed_scale = p_scale;
}

float AudioServer::get_playback_speed_scale() { return data->playback_speed_scale; }

void AudioServer::start_playback_stream(Ref<AudioStreamPlayback> p_playback,
	const String& p_bus, Vector<AudioFrame> p_volume_db_vector, float p_start_time,
	float p_pitch_scale)
{
	ERR_FAIL_COND(p_playback.is_null());

	HashMap<String, Vector<AudioFrame>> map;
	map[p_bus] = p_volume_db_vector;

	start_playback_stream(p_playback, map, p_start_time, p_pitch_scale);
}

void AudioServer::start_playback_stream(Ref<AudioStreamPlayback> p_playback,
	const HashMap<String, Vector<AudioFrame>>& p_bus_volumes, float p_start_time,
	float p_pitch_scale, float p_highshelf_gain, float p_attenuation_cutoff_hz)
{
	ERR_FAIL_COND(p_playback.is_null());

	AudioStreamPlaybackListNode* playback_node = new AudioStreamPlaybackListNode();
	playback_node->stream_playback = p_playback;
	playback_node->stream_playback->start(p_start_time);

	AudioStreamPlaybackBusDetails* new_bus_details = new AudioStreamPlaybackBusDetails();
	int idx = 0;
	for (KeyValue<String, Vector<AudioFrame>> pair : p_bus_volumes) {
		if (pair.value.size() < data->channel_count || pair.value.size() != MAX_CHANNELS_PER_BUS) {
			delete playback_node;
			delete new_bus_details;
			ERR_FAIL();
		}

		new_bus_details->first[idx] = true;
		new_bus_details->second.first[idx] = pair.key;
		for (int channel_idx = 0; channel_idx < MAX_CHANNELS_PER_BUS; channel_idx++) {
			new_bus_details->second.second[idx][channel_idx] = pair.value[channel_idx];
		}
		idx++;
	}
	playback_node->bus_details.store(new_bus_details);
	playback_node->prev_bus_details = new AudioStreamPlaybackBusDetails();

	playback_node->pitch_scale.set(p_pitch_scale);
	playback_node->highshelf_gain.set(p_highshelf_gain);
	playback_node->attenuation_filter_cutoff_hz.set(p_attenuation_cutoff_hz);

	memset(playback_node->prev_bus_details->second.second.data(), 0,
		sizeof(playback_node->prev_bus_details->second.second));

	for (AudioFrame& frame : playback_node->lookahead) {
		frame = AudioFrame(0, 0);
	}

	playback_node->state.store(AudioStreamPlaybackListNode::PLAYING);

	data->playback_list.insert(playback_node);
}

void AudioServer::stop_playback_stream(Ref<AudioStreamPlayback> p_playback)
{
	ERR_FAIL_COND(p_playback.is_null());

	// Handle sample playback.
	if (p_playback->get_is_sample()) {
		if (p_playback->get_sample_playback().is_valid()) {
			AudioServer::stop_sample_playback(p_playback->get_sample_playback());
		}
		else {
			_delete_stream_playback(p_playback);
		}
		return;
	}

	if (!p_playback->is_playing()) {
		p_playback->stop();
	}

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}

	AudioStreamPlaybackListNode::PlaybackState new_state, old_state;
	do {
		old_state = playback_node->state.load();
		if (old_state == AudioStreamPlaybackListNode::AWAITING_DELETION) {
			break; // Don't fade out again.
		}
		new_state = AudioStreamPlaybackListNode::FADE_OUT_TO_DELETION;

	} while (!playback_node->state.compare_exchange_strong(old_state, new_state));
}

void AudioServer::set_playback_bus_exclusive(
	Ref<AudioStreamPlayback> p_playback, const String& p_bus, Vector<AudioFrame> p_volumes)
{
	ERR_FAIL_COND(p_volumes.size() != MAX_CHANNELS_PER_BUS);

	HashMap<String, Vector<AudioFrame>> map;
	map[p_bus] = p_volumes;

	set_playback_bus_volumes_linear(p_playback, map);
}

void AudioServer::set_playback_bus_volumes_linear(Ref<AudioStreamPlayback> p_playback,
	const HashMap<String, Vector<AudioFrame>>& p_bus_volumes)
{
	ERR_FAIL_COND(p_bus_volumes.size() > MAX_BUSES_PER_PLAYBACK);

	// Samples.
	if (p_playback->get_is_sample() && p_playback->get_sample_playback().is_valid()) {
		Ref<AudioSamplePlayback> sample_playback = p_playback->get_sample_playback();
		AudioDriverManager::get_active_driver()->set_sample_playback_bus_volumes_linear(
			sample_playback, p_bus_volumes);
		return;
	}

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}
	AudioStreamPlaybackBusDetails *old_bus_details,
		*new_bus_details = new AudioStreamPlaybackBusDetails();

	int idx = 0;
	for (KeyValue<String, Vector<AudioFrame>> pair : p_bus_volumes) {
		if (idx >= MAX_BUSES_PER_PLAYBACK) {
			break;
		}
		if (pair.value.size() < data->channel_count || pair.value.size() != MAX_CHANNELS_PER_BUS) {
			delete new_bus_details;
			ERR_FAIL();
		}

		new_bus_details->first[idx] = true;
		new_bus_details->second.first[idx] = pair.key;
		for (int channel_idx = 0; channel_idx < MAX_CHANNELS_PER_BUS; channel_idx++) {
			new_bus_details->second.second[idx][channel_idx] = pair.value[channel_idx];
		}
		idx++;
	}

	do {
		old_bus_details = playback_node->bus_details.load();
	} while (!playback_node->bus_details.compare_exchange_strong(old_bus_details, new_bus_details));

	data->bus_details_graveyard.insert(old_bus_details);
}

void AudioServer::set_playback_all_bus_volumes_linear(
	Ref<AudioStreamPlayback> p_playback, Vector<AudioFrame> p_volumes)
{
	ERR_FAIL_COND(p_playback.is_null());
	ERR_FAIL_COND(p_volumes.size() != MAX_CHANNELS_PER_BUS);

	HashMap<String, Vector<AudioFrame>> map;

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}
	for (int bus_idx = 0; bus_idx < MAX_BUSES_PER_PLAYBACK; bus_idx++) {
		if (playback_node->bus_details.load()->first[bus_idx]) {
			map[playback_node->bus_details.load()->second.first[bus_idx]] = p_volumes;
		}
	}

	set_playback_bus_volumes_linear(p_playback, map);
}

void AudioServer::set_playback_pitch_scale(Ref<AudioStreamPlayback> p_playback, float p_pitch_scale)
{
	ERR_FAIL_COND(p_playback.is_null());

	// Samples.
	if (p_playback->get_is_sample() && p_playback->get_sample_playback().is_valid()) {
		Ref<AudioSamplePlayback> sample_playback = p_playback->get_sample_playback();
		AudioServer::update_sample_playback_pitch_scale(
			sample_playback, p_pitch_scale);
		return;
	}

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}

	playback_node->pitch_scale.set(p_pitch_scale);
}

void AudioServer::set_playback_paused(Ref<AudioStreamPlayback> p_playback, bool p_paused)
{
	ERR_FAIL_COND(p_playback.is_null());

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}

	AudioStreamPlaybackListNode::PlaybackState new_state, old_state;
	do {
		old_state = playback_node->state.load();
		new_state = p_paused ? AudioStreamPlaybackListNode::FADE_OUT_TO_PAUSE
							 : AudioStreamPlaybackListNode::PLAYING;
		if (!p_paused && old_state == AudioStreamPlaybackListNode::PLAYING) {
			return; // No-op.
		}
		if (p_paused && (old_state == AudioStreamPlaybackListNode::PAUSED ||
							old_state == AudioStreamPlaybackListNode::FADE_OUT_TO_PAUSE)) {
			return; // No-op.
		}

	} while (!playback_node->state.compare_exchange_strong(old_state, new_state));
}

void AudioServer::set_playback_highshelf_params(
	Ref<AudioStreamPlayback> p_playback, float p_gain, float p_attenuation_cutoff_hz)
{
	ERR_FAIL_COND(p_playback.is_null());

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}

	playback_node->attenuation_filter_cutoff_hz.set(p_attenuation_cutoff_hz);
	playback_node->highshelf_gain.set(p_gain);
}

bool AudioServer::is_playback_active(Ref<AudioStreamPlayback> p_playback)
{
	ERR_FAIL_COND_V(p_playback.is_null(), false);

	if (p_playback->get_is_sample()) {
		if (p_playback->get_sample_playback().is_valid()) {
			return data->sample_playback_list.has(p_playback->get_sample_playback());
		}
		else {
			return false;
		}
	}

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return false;
	}

	return playback_node->state.load() == AudioStreamPlaybackListNode::PLAYING;
}

float AudioServer::get_playback_position(Ref<AudioStreamPlayback> p_playback)
{
	ERR_FAIL_COND_V(p_playback.is_null(), 0);

	// Samples.
	if (p_playback->get_is_sample() && p_playback->get_sample_playback().is_valid()) {
		Ref<AudioSamplePlayback> sample_playback = p_playback->get_sample_playback();
		return AudioServer::get_sample_playback_position(sample_playback);
	}

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return 0;
	}

	return playback_node->stream_playback->get_playback_position();
}

bool AudioServer::is_playback_paused(Ref<AudioStreamPlayback> p_playback)
{
	ERR_FAIL_COND_V(p_playback.is_null(), false);

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return false;
	}

	return playback_node->state.load() == AudioStreamPlaybackListNode::PAUSED ||
		   playback_node->state.load() == AudioStreamPlaybackListNode::FADE_OUT_TO_PAUSE;
}

uint64_t AudioServer::get_mix_count() { return data->mix_count; }

uint64_t AudioServer::get_mixed_frames() { return data->mix_frames; }

String AudioServer::get_driver_name() { return AudioDriverManager::get_active_driver()->get_name(); }

void AudioServer::notify_listener_changed()
{
	for (CallbackItem* ci : data->listener_changed_callback_list) {
		ci->first(ci->second);
	}
}

void AudioServer::init_channels_and_buffers()
{
	data->channel_count = get_channel_count();
	data->temp_buffer.resize(data->channel_count);
	data->mix_buffer.resize(data->buffer_size + LOOKAHEAD_BUFFER_SIZE);

	for (int i = 0; i < data->temp_buffer.size(); i++) {
		data->temp_buffer.write[i].resize(data->buffer_size);
	}

	for (int i = 0; i < data->buses.size(); i++) {
		int prev_ch = data->buses[i]->channels.size();
		data->buses[i]->channels.resize(data->channel_count);
		for (int j = prev_ch; j < data->channel_count; j++) {
			data->buses.write[i]->channels.write[j].peak_volume = AudioFrame(AUDIO_MIN_PEAK_DB, AUDIO_MIN_PEAK_DB);
		}
		for (int j = 0; j < data->channel_count; j++) {
			data->buses.write[i]->channels.write[j].buffer.resize(data->buffer_size);
		}
		_update_bus_effects(i);
	}
}

void AudioServer::_cleanup_lists()
{
	data->mix_callback_list.maybe_cleanup();
	data->update_callback_list.maybe_cleanup();
	data->listener_changed_callback_list.maybe_cleanup();
	data->playback_list.maybe_cleanup();
	for (AudioStreamPlaybackBusDetails* bus_details : data->bus_details_graveyard_frame_old) {
		data->bus_details_graveyard_frame_old.erase(
			bus_details, [](AudioStreamPlaybackBusDetails* d) { delete d; });
	}
	for (AudioStreamPlaybackBusDetails* bus_details : data->bus_details_graveyard) {
		data->bus_details_graveyard_frame_old.insert(bus_details);
		data->bus_details_graveyard.erase(bus_details);
	}
	data->bus_details_graveyard.maybe_cleanup();
	data->bus_details_graveyard_frame_old.maybe_cleanup();
}

void AudioServer::finish()
{
	for (int i = 0; i < AudioDriverManager::get_driver_count(); i++) {
		AudioDriverManager::get_driver(i)->finish();
	}

	for (int i = 0; i < data->buses.size(); i++) {
		memdelete(data->buses[i]);
	}

	data->buses.clear();
}

/* MISC config */

void AudioServer::lock() { AudioDriverManager::get_active_driver()->lock(); }

void AudioServer::unlock() { AudioDriverManager::get_active_driver()->unlock(); }

AudioServer::SpeakerMode AudioServer::get_speaker_mode()
{
	return (AudioServer::SpeakerMode)AudioDriverManager::get_active_driver()->get_speaker_mode();
}

float AudioServer::get_mix_rate() { return AudioDriverManager::get_active_driver()->get_mix_rate(); }

float AudioServer::get_input_mix_rate()
{
	return AudioDriverManager::get_active_driver()->get_input_mix_rate();
}

float AudioServer::read_output_peak_db() { return 0; }

double AudioServer::get_output_latency()
{
	return AudioDriverManager::get_active_driver()->get_latency();
}

double AudioServer::get_time_to_next_mix()
{
	return AudioDriverManager::get_active_driver()->get_time_to_next_mix();
}

double AudioServer::get_time_since_last_mix()
{
	return AudioDriverManager::get_active_driver()->get_time_since_last_mix();
}

void AudioServer::add_update_callback(AudioCallback p_callback, void* p_userdata)
{
	CallbackItem* ci = new CallbackItem(p_callback, p_userdata);
	data->update_callback_list.insert(ci);
}

void AudioServer::remove_update_callback(AudioCallback p_callback, void* p_userdata)
{
	for (CallbackItem* ci : data->update_callback_list) {
		if (ci->first == p_callback && ci->second == p_userdata) {
			data->update_callback_list.erase(ci, [](CallbackItem* c) { delete c; });
		}
	}
}

void AudioServer::add_mix_callback(AudioCallback p_callback, void* p_userdata)
{
	CallbackItem* ci = new CallbackItem(p_callback, p_userdata);
	data->mix_callback_list.insert(ci);
}

void AudioServer::remove_mix_callback(AudioCallback p_callback, void* p_userdata)
{
	for (CallbackItem* ci : data->mix_callback_list) {
		if (ci->first == p_callback && ci->second == p_userdata) {
			data->mix_callback_list.erase(ci, [](CallbackItem* c) { delete c; });
		}
	}
}

void AudioServer::add_listener_changed_callback(AudioCallback p_callback, void* p_userdata)
{
	CallbackItem* ci = new CallbackItem(p_callback, p_userdata);
	data->listener_changed_callback_list.insert(ci);
}

void AudioServer::remove_listener_changed_callback(AudioCallback p_callback, void* p_userdata)
{
	for (CallbackItem* ci : data->listener_changed_callback_list) {
		if (ci->first == p_callback && ci->second == p_userdata) {
			data->listener_changed_callback_list.erase(ci, [](CallbackItem* c) { delete c; });
		}
	}
}

PackedStringArray AudioServer::get_output_device_list()
{
	return AudioDriverManager::get_active_driver()->get_output_device_list();
}

String AudioServer::get_output_device()
{
	return AudioDriverManager::get_active_driver()->get_output_device();
}

void AudioServer::set_output_device(const String& p_name)
{
	AudioDriverManager::get_active_driver()->set_output_device(p_name);
}

PackedStringArray AudioServer::get_input_device_list()
{
	return AudioDriverManager::get_active_driver()->get_input_device_list();
}

String AudioServer::get_input_device() { return AudioDriverManager::get_active_driver()->get_input_device(); }

void AudioServer::set_input_device(const String& p_name)
{
	AudioDriverManager::get_active_driver()->set_input_device(p_name);
}

int AudioServer::get_input_frames_available()
{
	AudioDriver* ad = AudioDriverManager::get_active_driver();
	ad->lock();
	int64_t input_position = ad->get_input_position();
	if (input_position < data->input_buffer_ofs) {
		input_position += ad->get_input_buffer().size();
	}
	ad->unlock();
	return (int)((input_position - data->input_buffer_ofs) / 2); // Buffer is stereo.
}

int AudioServer::get_input_buffer_length_frames()
{
	AudioDriver* ad = AudioDriverManager::get_active_driver();
	ad->lock();
	int buffsize = ad->get_input_buffer().size();
	ad->unlock();
	return buffsize / 2;
}

PackedVector2Array AudioServer::get_input_frames(int p_frames)
{
	PackedVector2Array ret;
	AudioDriver* ad = AudioDriverManager::get_active_driver();
	ad->lock();
	int input_position = ad->get_input_position();
	Vector<int32_t> buf = ad->get_input_buffer();
	if (input_position < data->input_buffer_ofs) {
		input_position += buf.size();
	}
	if ((data->input_buffer_ofs + p_frames * 2 <= input_position) && (p_frames >= 0)) {
		ret.resize(p_frames);
		for (int i = 0; i < p_frames; i++) {
			float l = (buf[data->input_buffer_ofs++] >> 16) / 32768.f;
			if (data->input_buffer_ofs >= buf.size()) {
				data->input_buffer_ofs = 0;
			}
			float r = (buf[data->input_buffer_ofs++] >> 16) / 32768.f;
			if (data->input_buffer_ofs >= buf.size()) {
				data->input_buffer_ofs = 0;
			}
			ret.write[i] = Vector2(l, r);
		}
	}
	ad->unlock();
	return ret;
}

void AudioServer::set_enable_tagging_used_audio_streams(bool p_enable)
{
	data->tag_used_audio_streams = p_enable;
}

AudioServer::PlaybackType AudioServer::get_default_playback_type()
{
	int playback_type = GLOBAL_GET_CACHED(int, "audio/general/default_playback_type");
	ERR_FAIL_COND_V_MSG(playback_type < 0 || playback_type >= PlaybackType::PLAYBACK_TYPE_MAX,
		PlaybackType::PLAYBACK_TYPE_STREAM,
		vformat(
			R"(Project settings value (%s) for "audio/general/default_playback_type" is not supported)",
			playback_type));

	switch (playback_type) {
	case 1: {
		return PlaybackType::PLAYBACK_TYPE_SAMPLE;
	} break;

	case 0:
	default: {
		return PlaybackType::PLAYBACK_TYPE_STREAM;
	} break;
	}
}

bool AudioServer::is_stream_registered_as_sample(const Ref<AudioStream>& p_stream)
{
	ERR_FAIL_COND_V_MSG(p_stream.is_null(), false, "Parameter p_stream is null.");
	return AudioDriverManager::get_active_driver()->is_stream_registered_as_sample(p_stream);
}

void AudioServer::register_stream_as_sample(const Ref<AudioStream>& p_stream)
{
	ERR_FAIL_COND_MSG(p_stream.is_null(), "Parameter p_stream is null.");
	ERR_FAIL_COND_MSG(!(p_stream->can_be_sampled()), "Parameter p_stream cannot be sampled.");
	Ref<AudioSample> sample = p_stream->generate_sample();
	register_sample(sample);
}

void AudioServer::unregister_stream_as_sample(const Ref<AudioStream>& p_stream)
{
	ERR_FAIL_COND_MSG(p_stream.is_null(), "Parameter p_stream is null.");
	ERR_FAIL_COND_MSG(!(p_stream->can_be_sampled()), "Parameter p_stream cannot be sampled.");
	Ref<AudioSample> sample = p_stream->generate_sample();
	unregister_sample(sample);
}

void AudioServer::register_sample(const Ref<AudioSample>& p_sample)
{
	ERR_FAIL_COND_MSG(p_sample.is_null(), "Parameter p_sample is null.");
	ERR_FAIL_COND_MSG(p_sample->stream.is_null(), "Parameter p_sample->stream is null.");
	ERR_FAIL_COND_MSG(
		!(p_sample->stream->can_be_sampled()), "Parameter p_stream cannot be sampled.");
	AudioDriverManager::get_active_driver()->register_sample(p_sample);
}

void AudioServer::unregister_sample(const Ref<AudioSample>& p_sample)
{
	ERR_FAIL_COND_MSG(p_sample.is_null(), "Parameter p_sample is null.");
	ERR_FAIL_COND_MSG(p_sample->stream.is_null(), "Parameter p_sample->stream is null.");
	AudioDriverManager::get_active_driver()->unregister_sample(p_sample);
}

void AudioServer::start_sample_playback(const Ref<AudioSamplePlayback>& p_playback)
{
	ERR_FAIL_COND_MSG(p_playback.is_null(), "Parameter p_playback is null.");
	AudioDriverManager::get_active_driver()->start_sample_playback(p_playback);
	data->sample_playback_list.ordered_insert(p_playback);
}

void AudioServer::stop_sample_playback(const Ref<AudioSamplePlayback>& p_playback)
{
	ERR_FAIL_COND_MSG(p_playback.is_null(), "Parameter p_playback is null.");
	if (!data->sample_playback_list.has(p_playback)) {
		return;
	}
	data->sample_playback_list.erase(p_playback);
	AudioDriverManager::get_active_driver()->stop_sample_playback(p_playback);
	p_playback->stream_playback->set_sample_playback(nullptr);
	stop_playback_stream(p_playback->stream_playback);
}

void AudioServer::set_sample_playback_pause(
	const Ref<AudioSamplePlayback>& p_playback, bool p_paused)
{
	ERR_FAIL_COND_MSG(p_playback.is_null(), "Parameter p_playback is null.");
	AudioDriverManager::get_active_driver()->set_sample_playback_pause(p_playback, p_paused);
}

bool AudioServer::is_sample_playback_active(const Ref<AudioSamplePlayback>& p_playback)
{
	ERR_FAIL_COND_V_MSG(p_playback.is_null(), false, "Parameter p_playback is null.");
	return data->sample_playback_list.has(p_playback);
}

double AudioServer::get_sample_playback_position(const Ref<AudioSamplePlayback>& p_playback)
{
	ERR_FAIL_COND_V_MSG(p_playback.is_null(), false, "Parameter p_playback is null.");
	return AudioDriverManager::get_active_driver()->get_sample_playback_position(p_playback);
}

void AudioServer::update_sample_playback_pitch_scale(
	const Ref<AudioSamplePlayback>& p_playback, float p_pitch_scale)
{
	ERR_FAIL_COND_MSG(p_playback.is_null(), "Parameter p_playback is null.");
	return AudioDriverManager::get_active_driver()->update_sample_playback_pitch_scale(
		p_playback, p_pitch_scale);
}

void AudioServer::initialize()
{
	ERR_FAIL_COND(data != nullptr);
	data = memnew(Data);
}

void AudioServer::finalize()
{
	if (!data) {
		return;
	}
	// Cleanup resources while we still have an active AudioServer state,
	// for resources that depend on AudioServer still existing.
	_cleanup_lists();

	memdelete(data);
	data = nullptr;
}

void AudioServer::_update_bus_effects(int) {}

void AudioServer::set_bus_volume_db(int p_bus, float p_volume_db)
{
	ERR_FAIL_COND(!data);
	ERR_FAIL_INDEX(p_bus, data->buses.size());
	data->buses[p_bus]->volume_db = p_volume_db;
}

void AudioServer::init()
{
	if (!data) {
		return;
	}
	data->buffer_size = 512;
	data->channel_disable_threshold_db = -60.0f;
	data->channel_disable_frames = (uint32_t)(get_mix_rate() * 5.0f);
	if (data->buses.is_empty()) {
		Bus* master = memnew(Bus);
		master->name = "Master";
		master->index_cache = 0;
		data->buses.push_back(master);
		data->bus_map["Master"] = master;
	}
	init_channels_and_buffers();
	data->to_mix = 0;
	if (AudioDriverManager::get_active_driver()) {
		AudioDriverManager::get_active_driver()->start();
	}
}

void AudioServer::update()
{
	if (!data) {
		return;
	}
	_cleanup_lists();
	for (CallbackItem* ci : data->update_callback_list) {
		ci->first(ci->second);
	}
}

void AudioServer::load_default_bus_layout()
{
	if (data && data->buses.is_empty()) {
		Bus* master = memnew(Bus);
		master->name = "Master";
		master->index_cache = 0;
		data->buses.push_back(master);
		data->bus_map["Master"] = master;
		init_channels_and_buffers();
	}
}

void AudioServer::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options)
{
}

#ifdef MARK_EDITED
#undef MARK_EDITED
#endif

// ---------------------------------------------------------------------------
// AudioFilterSW & AudioRBResampler
// ---------------------------------------------------------------------------

void AudioFilterSW::set_mode(Mode p_mode) {
	mode = p_mode;
}

void AudioFilterSW::set_cutoff(float p_cutoff) {
	cutoff = p_cutoff;
}

void AudioFilterSW::set_resonance(float p_resonance) {
	resonance = p_resonance;
}

void AudioFilterSW::set_gain(float p_gain) {
	gain = p_gain;
}

void AudioFilterSW::set_sampling_rate(float p_srate) {
	sampling_rate = p_srate;
}

void AudioFilterSW::prepare_coefficients(Coeffs *p_coeffs) {
	int sr_limit = (sampling_rate / 2) + 512;

	double final_cutoff = (cutoff > sr_limit) ? sr_limit : cutoff;
	if (final_cutoff < 1) {
		final_cutoff = 1; //don't allow less than this
	}

	double omega = Math::TAU * final_cutoff / sampling_rate;

	double sin_v = Math::sin(omega);
	double cos_v = Math::cos(omega);

	double Q = resonance;
	if (Q <= 0.0) {
		Q = 0.0001;
	}

	if (mode == BANDPASS) {
		Q *= 2.0;
	} else if (mode == PEAK) {
		Q *= 3.0;
	}

	double tmpgain = gain;

	if (tmpgain < 0.001) {
		tmpgain = 0.001;
	}

	if (stages > 1) {
		Q = (Q > 1.0 ? Math::pow(Q, 1.0 / stages) : Q);
		tmpgain = Math::pow(tmpgain, 1.0 / (stages + 1));
	}
	double alpha = sin_v / (2 * Q);

	double a0 = 1.0 + alpha;

	switch (mode) {
		case LOWPASS: {
			(*p_coeffs)[2] = (1.0 - cos_v) / 2.0;
			(*p_coeffs)[3] = 1.0 - cos_v;
			(*p_coeffs)[4] = (1.0 - cos_v) / 2.0;
			(*p_coeffs)[0] = -2.0 * cos_v;
			(*p_coeffs)[1] = 1.0 - alpha;
		} break;

		case HIGHPASS: {
			(*p_coeffs)[2] = (1.0 + cos_v) / 2.0;
			(*p_coeffs)[3] = -(1.0 + cos_v);
			(*p_coeffs)[4] = (1.0 + cos_v) / 2.0;
			(*p_coeffs)[0] = -2.0 * cos_v;
			(*p_coeffs)[1] = 1.0 - alpha;
		} break;

		case BANDPASS: {
			(*p_coeffs)[2] = alpha * std::sqrt(Q + 1);
			(*p_coeffs)[3] = 0.0;
			(*p_coeffs)[4] = -alpha * std::sqrt(Q + 1);
			(*p_coeffs)[0] = -2.0 * cos_v;
			(*p_coeffs)[1] = 1.0 - alpha;
		} break;

		case NOTCH: {
			(*p_coeffs)[2] = 1.0;
			(*p_coeffs)[3] = -2.0 * cos_v;
			(*p_coeffs)[4] = 1.0;
			(*p_coeffs)[0] = -2.0 * cos_v;
			(*p_coeffs)[1] = 1.0 - alpha;
		} break;
		case PEAK: {
			(*p_coeffs)[2] = (1.0 + alpha * tmpgain);
			(*p_coeffs)[3] = (-2.0 * cos_v);
			(*p_coeffs)[4] = (1.0 - alpha * tmpgain);
			(*p_coeffs)[0] = -2 * cos_v;
			(*p_coeffs)[1] = (1 - alpha / tmpgain);
		} break;
		case BANDLIMIT: {
			//this one is extra tricky
			double hicutoff = resonance;
			double centercutoff = (cutoff + resonance) / 2.0;
			double bandwidth = (Math::log(centercutoff) - Math::log(hicutoff)) / Math::log((double)2);
			omega = Math::TAU * centercutoff / sampling_rate;
			alpha = Math::sin(omega) * Math::sinh(Math::log((double)2) / 2 * bandwidth * omega / Math::sin(omega));
			a0 = 1 + alpha;

			(*p_coeffs)[2] = alpha;
			(*p_coeffs)[3] = 0;
			(*p_coeffs)[4] = -alpha;
			(*p_coeffs)[0] = -2 * Math::cos(omega);
			(*p_coeffs)[1] = 1 - alpha;

		} break;
		case LOWSHELF: {
			double tmpq = Math::sqrt(Q);
			if (tmpq <= 0) {
				tmpq = 0.001;
			}
			double beta = Math::sqrt(tmpgain) / tmpq;

			a0 = (tmpgain + 1.0) + (tmpgain - 1.0) * cos_v + beta * sin_v;
			(*p_coeffs)[2] = tmpgain * ((tmpgain + 1.0) - (tmpgain - 1.0) * cos_v + beta * sin_v);
			(*p_coeffs)[3] = 2.0 * tmpgain * ((tmpgain - 1.0) - (tmpgain + 1.0) * cos_v);
			(*p_coeffs)[4] = tmpgain * ((tmpgain + 1.0) - (tmpgain - 1.0) * cos_v - beta * sin_v);
			(*p_coeffs)[0] = -2.0 * ((tmpgain - 1.0) + (tmpgain + 1.0) * cos_v);
			(*p_coeffs)[1] = ((tmpgain + 1.0) + (tmpgain - 1.0) * cos_v - beta * sin_v);

		} break;
		case HIGHSHELF: {
			double tmpq = Math::sqrt(Q);
			if (tmpq <= 0) {
				tmpq = 0.001;
			}
			double beta = Math::sqrt(tmpgain) / tmpq;

			a0 = (tmpgain + 1.0) - (tmpgain - 1.0) * cos_v + beta * sin_v;
			(*p_coeffs)[2] = tmpgain * ((tmpgain + 1.0) + (tmpgain - 1.0) * cos_v + beta * sin_v);
			(*p_coeffs)[3] = -2.0 * tmpgain * ((tmpgain - 1.0) + (tmpgain + 1.0) * cos_v);
			(*p_coeffs)[4] = tmpgain * ((tmpgain + 1.0) + (tmpgain - 1.0) * cos_v - beta * sin_v);
			(*p_coeffs)[0] = 2.0 * ((tmpgain - 1.0) - (tmpgain + 1.0) * cos_v);
			(*p_coeffs)[1] = ((tmpgain + 1.0) - (tmpgain - 1.0) * cos_v - beta * sin_v);

		} break;
	}

	(*p_coeffs)[2] /= a0;
	(*p_coeffs)[3] /= a0;
	(*p_coeffs)[4] /= a0;
	(*p_coeffs)[0] /= 0.0 - a0;
	(*p_coeffs)[1] /= 0.0 - a0;
}

void AudioFilterSW::set_stages(int p_stages) {
	stages = p_stages;
}

/* Fourier transform kernel to obtain response */

float AudioFilterSW::get_response(float p_freq, Coeffs *p_coeffs) {
	float freq = p_freq / sampling_rate * Math::TAU;

	float cx = (*p_coeffs)[2], cy = 0.0;

	cx += std::cos(freq) * (*p_coeffs)[3];
	cy -= std::sin(freq) * (*p_coeffs)[3];
	cx += std::cos(2 * freq) * (*p_coeffs)[4];
	cy -= std::sin(2 * freq) * (*p_coeffs)[4];

	float H = cx * cx + cy * cy;
	cx = 1.0;
	cy = 0.0;

	cx -= std::cos(freq) * (*p_coeffs)[0];
	cy += std::sin(freq) * (*p_coeffs)[0];
	cx -= std::cos(2 * freq) * (*p_coeffs)[1];
	cy += std::sin(2 * freq) * (*p_coeffs)[1];

	H = H / (cx * cx + cy * cy);
	return H;
}

AudioFilterSW::Processor::Processor() {
	set_filter(nullptr);
}

void AudioFilterSW::Processor::set_filter(AudioFilterSW *p_filter, bool p_clear_history) {
	if (p_clear_history) {
		ha1 = ha2 = hb1 = hb2 = 0;
	}
	filter = p_filter;
}

void AudioFilterSW::Processor::update_coeffs(int p_interp_buffer_len) {
	if (!filter) {
		return;
	}

	if (p_interp_buffer_len) { //interpolate
		Coeffs old_coeffs = coeffs;
		filter->prepare_coefficients(&coeffs);
		incr_coeffs[0] = (coeffs[0] - old_coeffs[0]) / p_interp_buffer_len;
		incr_coeffs[1] = (coeffs[1] - old_coeffs[1]) / p_interp_buffer_len;
		incr_coeffs[2] = (coeffs[2] - old_coeffs[2]) / p_interp_buffer_len;
		incr_coeffs[3] = (coeffs[3] - old_coeffs[3]) / p_interp_buffer_len;
		incr_coeffs[4] = (coeffs[4] - old_coeffs[4]) / p_interp_buffer_len;
		coeffs = old_coeffs;
	} else {
		filter->prepare_coefficients(&coeffs);
	}
}

void AudioFilterSW::Processor::process(float *p_samples, int p_amount, int p_stride, bool p_interpolate) {
	if (!filter) {
		return;
	}

	if (p_interpolate) {
		for (int i = 0; i < p_amount; i++) {
			process_one_interp(*p_samples);
			p_samples += p_stride;
		}
	} else {
		for (int i = 0; i < p_amount; i++) {
			process_one(*p_samples);
			p_samples += p_stride;
		}
	}
}

int AudioRBResampler::get_channel_count() const {
	if (!rb) {
		return 0;
	}

	return channels;
}

// Linear interpolation based sample rate conversion (low quality)
// Note that AudioStreamPlaybackResampled::mix has better algorithm,
// but it wasn't obvious to integrate that with VideoStreamPlayer
template <int C>
uint32_t AudioRBResampler::_resample(AudioFrame *p_dest, int p_todo, int32_t p_increment) {
	uint32_t read = offset & MIX_FRAC_MASK;

	for (int i = 0; i < p_todo; i++) {
		offset = (offset + p_increment) & (((1 << (rb_bits + MIX_FRAC_BITS)) - 1));
		read += p_increment;
		uint32_t pos = offset >> MIX_FRAC_BITS;
		float frac = float(offset & MIX_FRAC_MASK) / float(MIX_FRAC_LEN);
		ERR_FAIL_COND_V(pos >= rb_len, 0);
		uint32_t pos_next = (pos + 1) & rb_mask;

		// since this is a template with a known compile time value (C), conditionals go away when compiling.
		if constexpr (C == 1) {
			float v0 = rb[pos];
			float v0n = rb[pos_next];
			v0 += (v0n - v0) * frac;
			p_dest[i] = AudioFrame(v0, v0);
		}

		if constexpr (C == 2) {
			float v0 = rb[(pos << 1) + 0];
			float v1 = rb[(pos << 1) + 1];
			float v0n = rb[(pos_next << 1) + 0];
			float v1n = rb[(pos_next << 1) + 1];

			v0 += (v0n - v0) * frac;
			v1 += (v1n - v1) * frac;
			p_dest[i] = AudioFrame(v0, v1);
		}

		// Downmix to stereo. Apply -3dB to center, and sides, -6dB to rear.

		// four channels - channel order: front left, front right, rear left, rear right
		if constexpr (C == 4) {
			float v0 = rb[(pos << 2) + 0] + rb[(pos << 2) + 2] / 2;
			float v1 = rb[(pos << 2) + 1] + rb[(pos << 2) + 3] / 2;
			float v0n = rb[(pos_next << 2) + 0] + rb[(pos_next << 2) + 2] / 2;
			float v1n = rb[(pos_next << 2) + 1] + rb[(pos_next << 2) + 3] / 2;
			v0 += (v0n - v0) * frac;
			v1 += (v1n - v1) * frac;
			p_dest[i] = AudioFrame(v0, v1);
		}

		// six channels - channel order: front left, center, front right, rear left, rear right, LFE
		if constexpr (C == 6) {
			float v0 = rb[(pos * 6) + 0] + rb[(pos * 6) + 1] / Math::SQRT2 + rb[(pos * 6) + 3] / 2;
			float v1 = rb[(pos * 6) + 2] + rb[(pos * 6) + 1] / Math::SQRT2 + rb[(pos * 6) + 4] / 2;
			float v0n = rb[(pos_next * 6) + 0] + rb[(pos_next * 6) + 1] / Math::SQRT2 + rb[(pos_next * 6) + 3] / 2;
			float v1n = rb[(pos_next * 6) + 2] + rb[(pos_next * 6) + 1] / Math::SQRT2 + rb[(pos_next * 6) + 4] / 2;
			v0 += (v0n - v0) * frac;
			v1 += (v1n - v1) * frac;
			p_dest[i] = AudioFrame(v0, v1);
		}

		// eight channels - channel order: front left, center, front right, side left, side right, rear left, rear
		// right, LFE
		if constexpr (C == 8) {
			float v0 = rb[(pos << 3) + 0] + rb[(pos << 3) + 1] / Math::SQRT2 + rb[(pos << 3) + 3] / Math::SQRT2 + rb[(pos << 3) + 5] / 2;
			float v1 = rb[(pos << 3) + 2] + rb[(pos << 3) + 1] / Math::SQRT2 + rb[(pos << 3) + 4] / Math::SQRT2 + rb[(pos << 3) + 6] / 2;
			float v0n = rb[(pos_next << 3) + 0] + rb[(pos_next << 3) + 1] / Math::SQRT2 + rb[(pos_next << 3) + 3] / Math::SQRT2 + rb[(pos_next << 3) + 5] / 2;
			float v1n = rb[(pos_next << 3) + 2] + rb[(pos_next << 3) + 1] / Math::SQRT2 + rb[(pos_next << 3) + 4] / Math::SQRT2 + rb[(pos_next << 3) + 6] / 2;
			v0 += (v0n - v0) * frac;
			v1 += (v1n - v1) * frac;
			p_dest[i] = AudioFrame(v0, v1);
		}
	}

	return read >> MIX_FRAC_BITS; //rb_read_pos = offset >> MIX_FRAC_BITS;
}

bool AudioRBResampler::mix(AudioFrame *p_dest, int p_frames) {
	if (!rb) {
		return false;
	}

	int32_t increment = (src_mix_rate * MIX_FRAC_LEN * playback_speed) / target_mix_rate;
	int read_space = get_reader_space();
	int target_todo = MIN(get_num_of_ready_frames(), p_frames);

	{
		int src_read = 0;
		switch (channels) {
			case 1:
				src_read = _resample<1>(p_dest, target_todo, increment);
				break;
			case 2:
				src_read = _resample<2>(p_dest, target_todo, increment);
				break;
			case 4:
				src_read = _resample<4>(p_dest, target_todo, increment);
				break;
			case 6:
				src_read = _resample<6>(p_dest, target_todo, increment);
				break;
			case 8:
				src_read = _resample<8>(p_dest, target_todo, increment);
				break;
		}

		if (src_read > read_space) {
			src_read = read_space;
		}

		rb_read_pos.set((rb_read_pos.get() + src_read) & rb_mask);

		// Create fadeout effect for the end of stream (note that it can be because of slow writer)
		if (p_frames - target_todo > 0) {
			for (int i = 0; i < target_todo; i++) {
				p_dest[i] = p_dest[i] * float(target_todo - i) / float(target_todo);
			}
		}

		// Fill zeros (silence) for the rest of frames
		for (int i = target_todo; i < p_frames; i++) {
			p_dest[i] = AudioFrame(0, 0);
		}
	}

	return true;
}

int AudioRBResampler::get_num_of_ready_frames() {
	if (!is_ready()) {
		return 0;
	}
	int32_t increment = (src_mix_rate * MIX_FRAC_LEN) / target_mix_rate;
	int read_space = get_reader_space();
	return (int64_t(read_space) << MIX_FRAC_BITS) / increment;
}

Error AudioRBResampler::setup(int p_channels, int p_src_mix_rate, int p_target_mix_rate, int p_buffer_msec, int p_minbuff_needed) {
	ERR_FAIL_COND_V(p_channels != 1 && p_channels != 2 && p_channels != 4 && p_channels != 6 && p_channels != 8, ERR_INVALID_PARAMETER);

	int desired_rb_bits = Math::nearest_shift((uint32_t)MAX((p_buffer_msec / 1000.0) * p_src_mix_rate, p_minbuff_needed));

	bool recreate = !rb;

	if (rb && (uint32_t(desired_rb_bits) != rb_bits || channels != uint32_t(p_channels))) {
		memdelete_arr(rb);
		memdelete_arr(read_buf);
		recreate = true;
	}

	if (recreate) {
		channels = p_channels;
		rb_bits = desired_rb_bits;
		rb_len = (1 << rb_bits);
		rb_mask = rb_len - 1;
		const size_t array_size = rb_len * (size_t)p_channels;
		rb = memnew_arr(float, array_size);
		read_buf = memnew_arr(float, array_size);
	}

	src_mix_rate = p_src_mix_rate;
	target_mix_rate = p_target_mix_rate;
	offset = 0;
	rb_read_pos.set(0);
	rb_write_pos.set(0);

	//avoid maybe strange noises upon load
	for (unsigned int i = 0; i < (rb_len * channels); i++) {
		rb[i] = 0;
		read_buf[i] = 0;
	}

	return OK;
}

void AudioRBResampler::clear() {
	if (!rb) {
		return;
	}

	//should be stopped at this point but just in case
	memdelete_arr(rb);
	memdelete_arr(read_buf);
	rb = nullptr;
	offset = 0;
	rb_read_pos.set(0);
	rb_write_pos.set(0);
	read_buf = nullptr;
}

void AudioRBResampler::set_playback_speed(double p_playback_speed) {
	playback_speed = p_playback_speed;
}

double AudioRBResampler::get_playback_speed() const {
	return playback_speed;
}

AudioRBResampler::AudioRBResampler() {
	rb = nullptr;
	offset = 0;
	read_buf = nullptr;
	rb_read_pos.set(0);
	rb_write_pos.set(0);

	rb_bits = 0;
	rb_len = 0;
	rb_mask = 0;
	read_buff_len = 0;
	channels = 0;
	src_mix_rate = 0;
	target_mix_rate = 0;
}

AudioRBResampler::~AudioRBResampler() {
	if (rb) {
		memdelete_arr(rb);
		memdelete_arr(read_buf);
	}
}

// ---------------------------------------------------------------------------
// Audio Effects, EQ & Reverb
// ---------------------------------------------------------------------------

class EQ {
public:
	enum Preset {
		PRESET_6_BANDS,
		PRESET_8_BANDS,
		PRESET_10_BANDS,
		PRESET_21_BANDS,
		PRESET_31_BANDS
	};

	using BandProcess = FixedArray<float, 9>;
	static inline void process_band_one(BandProcess &r_proc, float &p_data) {
		r_proc[3] = p_data;
		r_proc[6] = r_proc[0] * (r_proc[3] - r_proc[5]) + r_proc[2] * r_proc[7] - r_proc[1] * r_proc[8];
		p_data = r_proc[6];
		r_proc[5] = r_proc[4];
		r_proc[4] = r_proc[3];
		r_proc[8] = r_proc[7];
		r_proc[7] = r_proc[6];
	}

private:
	using Band = FixedArray<float, 4>;

	Vector<Band> band;

	float mix_rate;

	void recalculate_band_coefficients();

public:
	void set_mix_rate(float p_mix_rate);

	int get_band_count() const;
	void set_preset_band_mode(Preset p_preset);
	void set_bands(const Vector<float> &p_bands);
	BandProcess get_band_processor(int p_band) const;
	float get_band_frequency(int p_band);

	EQ();
	~EQ();
};


class Reverb {
public:
	enum {
		INPUT_BUFFER_MAX_SIZE = 1024,

	};

private:
	enum {
		MAX_COMBS = 8,
		MAX_ALLPASS = 4,
		MAX_ECHO_MS = 500

	};

	static const float comb_tunings[MAX_COMBS];
	static const float allpass_tunings[MAX_ALLPASS];

	// Freeverb comb filter delay-line and lowpass damping state.
	struct Comb
	{
		int size = 0;
		float *buffer = nullptr;
		float feedback = 0.0f;
		float damp = 0.0f;
		float damp_h = 0.0f;
		int pos = 0;
		int extra_spread_frames = 0;
	};

	using AllPass = Pair<Pair<int, float *>, Pair<int, int>>;

	Comb comb[MAX_COMBS];
	AllPass allpass[MAX_ALLPASS];
	float *input_buffer = nullptr;
	float *echo_buffer = nullptr;
	int echo_buffer_size = 0;
	int echo_buffer_pos = 0;

	float hpf_h1 = 0.0f;
	float hpf_h2 = 0.0f;

	float param_room_size = 0.8f;
	float param_damp = 0.5f;
	float param_wet = 0.0f;
	float param_dry = 1.0f;
	float param_mix_rate = 44100.0f;
	float param_extra_spread_base = 0.0f;
	float param_extra_spread = 1.0f;
	float param_predelay = 150.0f;
	float param_predelay_fb = 0.4f;
	float param_hpf = 0.0f;

	void configure_buffers();
	void update_parameters();
	void clear_buffers();

public:
	void set_room_size(float p_size);
	void set_damp(float p_damp);
	void set_wet(float p_wet);
	void set_dry(float p_dry);
	void set_predelay(float p_predelay); // in ms
	void set_predelay_feedback(float p_predelay_fb); // in ms
	void set_highpass(float p_frq);
	void set_mix_rate(float p_mix_rate);
	void set_extra_spread(float p_spread);
	void set_extra_spread_base(float p_sec);

	void process(float *p_src, float *p_dst, int p_frames);

	Reverb();

	~Reverb();
};

struct AudioEffectConfig
{
	static constexpr int32_t CHORUS_MAX_DELAY_MS = 50;
	static constexpr int32_t CHORUS_MAX_DEPTH_MS = 20;
	static constexpr int32_t CHORUS_MAX_WIDTH_MS = 50;
	static constexpr int32_t CHORUS_MAX_VOICES = 4;
	static constexpr int32_t CYCLES_FRAC = 16;
	static constexpr int32_t CYCLES_MASK = (1 << CYCLES_FRAC) - 1;
	static constexpr int32_t MAX_CHANNELS = 4;
	static constexpr int32_t MS_CUTOFF_MAX = 16000;
	static constexpr int32_t DELAY_MAX_DELAY_MS = 3000;
	static constexpr int32_t DELAY_MAX_TAPS = 2;
	static constexpr int32_t RECORD_IO_BUFFER_SIZE_MS = 1500;

	enum DistortionMode
	{
		DISTORTION_MODE_CLIP,
		DISTORTION_MODE_ATAN,
		DISTORTION_MODE_LOFI,
		DISTORTION_MODE_OVERDRIVE,
		DISTORTION_MODE_WAVESHAPE,
	};

	enum FilterDB
	{
		FILTER_6DB,
		FILTER_12DB,
		FILTER_18DB,
		FILTER_24DB,
	};

	enum FFTSize : unsigned int
	{
		FFT_SIZE_256,
		FFT_SIZE_512,
		FFT_SIZE_1024,
		FFT_SIZE_2048,
		FFT_SIZE_4096,
		FFT_SIZE_MAX
	};

	// LFO-modulated delay voice parameters for the Chorus audio effect.
	struct ChorusVoice
	{
		float delay = 12.0f;
		float rate = 1.0f;
		float depth = 0.0f;
		float level = 0.0f;
		float cutoff = MS_CUTOFF_MAX;
		float pan = 0.0f;
	};
	static ChorusVoice make_chorus_voice()
	{
		return ChorusVoice();
	}

	// Amplify / StereoEnhance
	float volume_db = 0.0f;

	// Capture
	RingBuffer<AudioFrame> buffer;
	SafeNumeric<uint64_t> discarded_frames;
	SafeNumeric<uint64_t> pushed_frames;
	float buffer_length_seconds = 0.1f;
	bool buffer_initialized = false;

	// Chorus
	ChorusVoice voice[CHORUS_MAX_VOICES] = { make_chorus_voice(), make_chorus_voice(), make_chorus_voice(), make_chorus_voice() };
	int voice_count = 2;
	float chorus_wet = 0.5f;
	float chorus_dry = 1.0f;

	// Compressor
	float comp_threshold = 0.0f;
	float ratio = 4.0f;
	float comp_gain = 0.0f;
	float attack_us = 20.0f;
	float release_ms = 250.0f;
	float mix = 1.0f;
	String sidechain;

	// Delay
	float delay_dry = 1.0f;
	bool tap_1_active = true;
	float tap_1_delay_ms = 250.0f;
	float tap_1_level = -6.0f;
	float tap_1_pan = 0.2f;
	bool tap_2_active = true;
	float tap_2_delay_ms = 500.0f;
	float tap_2_level = -12.0f;
	float tap_2_pan = -0.4f;
	bool feedback_active = false;
	float feedback_delay_ms = 340.0f;
	float feedback_level = -6.0f;
	float feedback_lowpass = 16000.0f;

	// Distortion
	DistortionMode distortion_mode = DISTORTION_MODE_CLIP;
	float distortion_pre_gain = 0.0f;
	float post_gain = 0.0f;
	float keep_hf_hz = 16000.0f;
	float drive = 0.0f;

	// EQ
	EQ eq;
	Vector<float> eq_gain;
	HashMap<String, int> prop_band_map;
	Vector<String> band_names;

	// Filter
	AudioFilterSW::Mode filter_mode = AudioFilterSW::LOWPASS;
	float cutoff = 2000.0f;
	float resonance = 0.5f;
	float filter_gain = 1.0f;
	FilterDB db = FILTER_6DB;

	// HardLimiter
	float hard_limiter_pre_gain = 0.0f;
	float hard_limiter_ceiling = -0.3f;
	float sustain = 0.02f;
	float release = 0.1f;
	float attack = 0.002f;

	// Limiter
	float limiter_threshold = 0.0f;
	float limiter_ceiling = -0.1f;
	float soft_clip = 2.0f;
	float soft_clip_ratio = 10.0f;

	// Panner
	float pan = 0.0f;

	// Phaser
	float range_min = 440.0f;
	float range_max = 1600.0f;
	float rate = 0.5f;
	float feedback = 0.7f;
	float depth = 1.0f;

	// PitchShift
	float pitch_scale = 1.0f;
	int oversampling = 4;
	FFTSize pitch_fft_size = FFT_SIZE_2048;
	float pitch_wet = 0.0f;
	float pitch_dry = 0.0f;
	bool filter = false;

	// Record
	Ref<AudioEffectInstance> current_instance;
	AudioStream::WAVFormat format = AudioStream::FORMAT_16_BITS;

	// Reverb
	float predelay = 150.0f;
	float predelay_fb = 0.4f;
	float hpf = 0.0f;
	float room_size = 0.8f;
	float damping = 0.5f;
	float spread = 1.0f;
	float reverb_dry = 1.0f;
	float reverb_wet = 0.5f;

	// SpectrumAnalyzer
	float spectrum_buffer_length = 2.0f;
	FFTSize spectrum_fft_size = FFT_SIZE_1024;

	// StereoEnhance
	float pan_pullout = 1.0f;
	float time_pullout = 0.0f;
	float surround = 0.0f;

	void clear_buffer();
	void ensure_thread_stopped();
	void set_eq_preset(EQ::Preset p_preset);

	explicit AudioEffectConfig(AudioEffect::Type p_type);
	~AudioEffectConfig() { ensure_thread_stopped(); }
};

static constexpr long SMB_MAX_FRAME_LENGTH = 8192;
// Working buffers and rover index for the phase-vocoder pitch shifter.
struct SMBPitchShift
{
	float in_fifo[SMB_MAX_FRAME_LENGTH] = {};
	float out_fifo[SMB_MAX_FRAME_LENGTH] = {};
	float fft_worksp[2 * SMB_MAX_FRAME_LENGTH] = {};
	float last_phase[SMB_MAX_FRAME_LENGTH / 2 + 1] = {};
	float sum_phase[SMB_MAX_FRAME_LENGTH / 2 + 1] = {};
	float output_accum[2 * SMB_MAX_FRAME_LENGTH] = {};
	float ana_freq[SMB_MAX_FRAME_LENGTH] = {};
	float ana_magn[SMB_MAX_FRAME_LENGTH] = {};
	float syn_freq[SMB_MAX_FRAME_LENGTH] = {};
	float syn_magn[SMB_MAX_FRAME_LENGTH] = {};
	long rover = 0;
};
static void smb_fft(float* fftBuffer, long fftFrameSize, long sign);
static void smb_pitch_shift(SMBPitchShift& s, float pitchShift, long numSampsToProcess,
	long fftFrameSize, long osamp, float sampleRate, float* indata, float* outdata, int stride);

struct AudioEffectState
{
	enum { MAX_DELAY_MS = 50 };

	AudioEffect::Type effect_type = AudioEffect::EFFECT_AMPLIFY;
	Ref<AudioEffect> base;

	float mix_volume_db = 0.0f;

	// Chorus
	Vector<AudioFrame> audio_buffer;
	unsigned int buffer_pos = 0;
	unsigned int buffer_mask = 0;
	AudioFrame filter_h[4];
	uint64_t cycles[4] = {};

	// Compressor
	float rundb = 0.0f;
	float averatio = 0.0f;
	float runratio = 0.0f;
	float runmax = 0.0f;
	float maxover = 0.0f;
	float gr_meter = 1.0f;
	int current_channel = -1;

	// Delay & Record shared ring buffer
	Vector<AudioFrame> ring_buffer;
	unsigned int ring_buffer_pos = 0;
	unsigned int ring_buffer_mask = 0;
	Vector<AudioFrame> feedback_buffer;
	unsigned int feedback_buffer_pos = 0;
	AudioFrame h;

	// Distortion
	float distortion_h[2] = {};

	// EQ
	Vector<EQ::BandProcess> bands[2];
	Vector<float> gains;

	// Filter
	AudioFilterSW filter;
	AudioFilterSW::Processor filter_process[2][4];

	// HardLimiter
	int sample_cursor = 0;
	float release_factor = 0.0f;
	float attack_factor = 0.0f;
	float gain = 1.0f;
	float gain_target = 1.0f;
	LocalVector<float> sample_buffer_left;
	LocalVector<float> sample_buffer_right;
	int gain_samples_to_store = 0;
	int gain_bucket_cursor = 0;
	int gain_bucket_size = 0;
	LocalVector<float> gain_buckets;

	// Phaser
	float phase = 0.0f;
	float allpass_a[2][6] = {};
	float allpass_h[2][6] = {};

	_ALWAYS_INLINE_ void _allpass_delay(int p_ch, int p_idx, float p_d)
	{
		allpass_a[p_ch][p_idx] = (1.f - p_d) / (1.f + p_d);
	}
	_ALWAYS_INLINE_ float _allpass_update(int p_ch, int p_idx, float p_s)
	{
		float a = allpass_a[p_ch][p_idx];
		float y = p_s * -a + allpass_h[p_ch][p_idx];
		allpass_h[p_ch][p_idx] = y * a + p_s;
		return y;
	}

	// PitchShift (lazily allocated) & SpectrumAnalyzer shared fft_size
	int fft_size = 0;
	SMBPitchShift* shift_l = nullptr;
	SMBPitchShift* shift_r = nullptr;

	// Record
	bool is_recording = false;
	Thread io_thread;
	Vector<float> recording_data;
	unsigned int ring_buffer_read_pos = 0;

	// Reverb (lazily allocated)
	LocalVector<float> tmp_src;
	LocalVector<float> tmp_dst;
	Reverb* reverb = nullptr;

	// SpectrumAnalyzer
	Vector<Vector<AudioFrame>> fft_history;
	Vector<float> temporal_fft;
	int temporal_fft_pos = 0;
	int fft_count = 0;
	int fft_pos = 0;
	float mix_rate = 0.0f;

	// StereoEnhance
	float* delay_ringbuff = nullptr;
	unsigned int ringbuff_pos = 0;
	unsigned int ringbuff_mask = 0;

	void _process_amplify(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_capture(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_chorus_chunk(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_chorus(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_compressor(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_delay_chunk(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_delay(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_distortion(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_eq(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	template <int S>
	void _process_filter(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_filter_main(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_hard_limiter(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_limiter(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_panner(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_phaser(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_pitch_shift(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_record(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_reverb(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_spectrum_analyzer(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_stereo_enhance(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);

	void _io_thread_process();
	void _io_store_buffer();
	static void _thread_callback(void* _instance);
	void _update_buffer();
	static void _update(void* userdata);
	void init();
	void finish();

	void process(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	bool process_silence() const
	{
		return effect_type == AudioEffect::EFFECT_CAPTURE || effect_type == AudioEffect::EFFECT_RECORD;
	}

	explicit AudioEffectState(AudioEffect::Type p_type);
	~AudioEffectState();
};

void AudioEffectConfig::clear_buffer()
{
	const int32_t to_read = buffer.data_left();
	buffer.advance_read(to_read);
	pushed_frames.set(0);
	discarded_frames.set(0);
}

void AudioEffectConfig::ensure_thread_stopped()
{
	if (current_instance.is_valid()) {
		if (AudioEffectState* state = current_instance->state; state && state->effect_type == AudioEffect::EFFECT_RECORD) {
			state->finish();
		}
	}
}

void AudioEffectConfig::set_eq_preset(EQ::Preset p_preset)
{
	eq.set_preset_band_mode(p_preset);
	eq_gain.clear();
	eq_gain.resize(eq.get_band_count());
	for (int i = 0; i < eq_gain.size(); i++) {
		eq_gain.write[i] = 0.0f;
	}
	prop_band_map.clear();
	band_names.clear();
	for (int i = 0; i < eq.get_band_count(); i++) {
		String band_name = "band_db/" +itos(eq.get_band_frequency(i)) + "_hz";
		prop_band_map[band_name] = i;
		band_names.push_back(band_name);
	}
}

AudioEffectConfig::AudioEffectConfig(AudioEffect::Type p_type)
{
	if (p_type == AudioEffect::EFFECT_CHORUS) {
		voice[0].delay = 15.0f;
		voice[1].delay = 20.0f;
		voice[0].rate = 0.8f;
		voice[1].rate = 1.2f;
		voice[0].depth = 2.0f;
		voice[1].depth = 3.0f;
		voice[0].cutoff = 8000.0f;
		voice[1].cutoff = 8000.0f;
		voice[0].pan = -0.5f;
		voice[1].pan = 0.5f;
	}
	else if (p_type == AudioEffect::EFFECT_EQ) {
		eq.set_mix_rate(AudioServer::get_mix_rate());
		set_eq_preset(EQ::PRESET_6_BANDS);
	}
}

void AudioEffect::_init_config(Type p_type)
{
	config = memnew(AudioEffectConfig(p_type));
}

void AudioEffect::_free_config()
{
	if (config) {
		memdelete(config);
		config = nullptr;
	}
}

AudioEffect::AudioEffect(Type p_type) : effect_type(p_type)
{
	_init_config(p_type);
}

AudioEffect::~AudioEffect()
{
	_free_config();
}

void AudioEffect::set_effect_type(Type p_type)
{
	if (effect_type == p_type && config != nullptr) {
		return;
	}
	AudioServer::lock();
	_free_config();
	effect_type = p_type;
	_init_config(p_type);
	AudioServer::unlock();
}

Ref<AudioEffectInstance> AudioEffect::instantiate()
{
	ERR_FAIL_NULL_V(config, Ref<AudioEffectInstance>());
	static const int fft_sizes[AudioEffectConfig::FFT_SIZE_MAX] = { 256, 512, 1024, 2048, 4096 };
	if (effect_type == EFFECT_CAPTURE) {
		if (!config->buffer_initialized) {
			float target_buffer_size = AudioServer::get_mix_rate() * config->buffer_length_seconds;
			ERR_FAIL_COND_V(
				target_buffer_size <= 0 || target_buffer_size >= (1 << 27), Ref<AudioEffectInstance>());
			config->buffer.resize(Math::nearest_shift((uint32_t)target_buffer_size));
			config->buffer_initialized = true;
		}
		config->clear_buffer();
	}
	AudioEffectState* state = memnew(AudioEffectState(effect_type));
	state->base = Ref<AudioEffect>(this);
	switch (effect_type) {
	case EFFECT_AMPLIFY: {
		state->mix_volume_db = config->volume_db;
		break;
	}
	case EFFECT_CAPTURE:
	case EFFECT_COMPRESSOR:
	case EFFECT_DISTORTION:
	case EFFECT_FILTER:
	case EFFECT_LIMITER:
	case EFFECT_PANNER:
	case EFFECT_REVERB:
		break;
	case EFFECT_CHORUS: {
		for (int i = 0; i < 4; i++) {
			state->filter_h[i] = AudioFrame(0, 0);
			state->cycles[i] = 0;
		}
		float ring_buffer_max_size = AudioEffectConfig::CHORUS_MAX_DELAY_MS +
									 AudioEffectConfig::CHORUS_MAX_DEPTH_MS +
									 AudioEffectConfig::CHORUS_MAX_WIDTH_MS;
		ring_buffer_max_size *= 2;
		ring_buffer_max_size /= 1000.0f;
		ring_buffer_max_size *= AudioServer::get_mix_rate();
		int ringbuff_size = ring_buffer_max_size;
		int bits = 0;
		while (ringbuff_size > 0) {
			bits++;
			ringbuff_size /= 2;
		}
		ringbuff_size = 1 << bits;
		state->buffer_mask = ringbuff_size - 1;
		state->buffer_pos = 0;
		state->audio_buffer.resize(ringbuff_size);
		for (int i = 0; i < ringbuff_size; i++) {
			state->audio_buffer.write[i] = AudioFrame(0, 0);
		}
		break;
	}
	case EFFECT_DELAY: {
		float ring_buffer_max_size = AudioEffectConfig::DELAY_MAX_DELAY_MS + 100;
		ring_buffer_max_size /= 1000.0f;
		ring_buffer_max_size *= AudioServer::get_mix_rate();
		int ringbuff_size = ring_buffer_max_size;
		int bits = 0;
		while (ringbuff_size > 0) {
			bits++;
			ringbuff_size /= 2;
		}
		ringbuff_size = 1 << bits;
		state->ring_buffer_mask = ringbuff_size - 1;
		state->ring_buffer_pos = 0;
		state->ring_buffer.resize(ringbuff_size);
		state->feedback_buffer.resize(ringbuff_size);
		state->feedback_buffer_pos = 0;
		state->h = AudioFrame(0, 0);
		break;
	}
	case EFFECT_EQ: {
		state->gains.resize(config->eq.get_band_count());
		for (int i = 0; i < 2; i++) {
			state->bands[i].resize(config->eq.get_band_count());
			for (int j = 0; j < state->bands[i].size(); j++) {
				state->bands[i].write[j] = config->eq.get_band_processor(j);
			}
		}
		break;
	}
	case EFFECT_HARD_LIMITER: {
		float mix_rate = AudioServer::get_mix_rate();
		for (int i = 0; i < (int)Math::ceil(mix_rate * config->attack) + 1; i++) {
			state->sample_buffer_left.push_back(0.0f);
			state->sample_buffer_right.push_back(0.0f);
		}
		state->gain_samples_to_store = (int)Math::ceil(mix_rate * (config->attack + config->sustain) + 1);
		state->gain_bucket_size = (int)(mix_rate * config->attack);
		for (int i = 0; i < state->gain_samples_to_store; i += state->gain_bucket_size) {
			state->gain_buckets.push_back(1.0f);
		}
		break;
	}
	case EFFECT_PHASER: {
		state->phase = 0;
		state->h = AudioFrame(0, 0);
		break;
	}
	case EFFECT_PITCH_SHIFT: {
		state->fft_size = fft_sizes[config->pitch_fft_size];
		break;
	}
	case EFFECT_RECORD: {
		state->base.unref();
		state->is_recording = false;
		float ring_buffer_max_size = AudioEffectConfig::RECORD_IO_BUFFER_SIZE_MS;
		ring_buffer_max_size /= 1000.0f;
		ring_buffer_max_size *= AudioServer::get_mix_rate();
		int ringbuff_size = ring_buffer_max_size;
		int bits = 0;
		while (ringbuff_size > 0) {
			bits++;
			ringbuff_size /= 2;
		}
		ringbuff_size = 1 << bits;
		state->ring_buffer_mask = ringbuff_size - 1;
		state->ring_buffer_pos = 0;
		state->ring_buffer.resize(ringbuff_size);
		state->ring_buffer_read_pos = 0;

		config->ensure_thread_stopped();
		bool is_currently_recording = false;
		if (config->current_instance.is_valid()) {
			if (const AudioEffectState* prev = config->current_instance->state; prev && prev->effect_type == EFFECT_RECORD) {
				is_currently_recording = prev->is_recording;
			}
		}
		if (is_currently_recording) {
			state->init();
		}
		Ref<AudioEffectInstance> ins = AudioEffectInstance::create(state);
		config->current_instance = ins;
		return ins;
	}
	case EFFECT_SPECTRUM_ANALYZER: {
		state->fft_size = fft_sizes[config->spectrum_fft_size];
		state->mix_rate = AudioServer::get_mix_rate();
		state->fft_count = (config->spectrum_buffer_length / (float(state->fft_size) / state->mix_rate)) + 1;
		state->fft_pos = 0;
		state->fft_history.resize(state->fft_count);
		state->temporal_fft.resize(state->fft_size * 8);
		state->temporal_fft_pos = 0;
		for (int i = 0; i < state->fft_count; i++) {
			state->fft_history.write[i].resize(state->fft_size);
			for (int j = 0; j < state->fft_size; j++) {
				state->fft_history.write[i].write[j] = AudioFrame(0, 0);
			}
		}
		break;
	}
	case EFFECT_STEREO_ENHANCE: {
		float ring_buffer_max_size = AudioEffectState::MAX_DELAY_MS + 2;
		ring_buffer_max_size /= 1000.0f;
		ring_buffer_max_size *= AudioServer::get_mix_rate();
		int ringbuff_size = (int)ring_buffer_max_size;
		int bits = 0;
		while (ringbuff_size > 0) {
			bits++;
			ringbuff_size /= 2;
		}
		ringbuff_size = 1 << bits;
		state->ringbuff_mask = ringbuff_size - 1;
		state->ringbuff_pos = 0;
		state->delay_ringbuff = memnew_arr(float, ringbuff_size);
		break;
	}
	}
	return AudioEffectInstance::create(state);
}

void AudioEffectInstance::process(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	if (state) {
		state->process(p_src_frames, p_dst_frames, p_frame_count);
	}
}

bool AudioEffectInstance::process_silence() const
{
	return state ? state->process_silence() : false;
}

Ref<AudioEffectInstance> AudioEffectInstance::create(AudioEffectState* p_state)
{
	Ref<AudioEffectInstance> ins;
	ins.instantiate();
	ins->state = p_state;
	return ins;
}

AudioEffectInstance::~AudioEffectInstance()
{
	if (state) {
		memdelete(state);
		state = nullptr;
	}
}

AudioEffectState::AudioEffectState(AudioEffect::Type p_type) : effect_type(p_type)
{
	if (p_type == AudioEffect::EFFECT_FILTER) {
		for (int i = 0; i < 2; i++) {
			for (int j = 0; j < 4; j++) {
				filter_process[i][j].set_filter(&filter);
			}
		}
	} else if (p_type == AudioEffect::EFFECT_PITCH_SHIFT) {
		shift_l = memnew(SMBPitchShift);
		shift_r = memnew(SMBPitchShift);
	} else if (p_type == AudioEffect::EFFECT_REVERB) {
		reverb = memnew_arr(Reverb, 2);
		tmp_src.resize(Reverb::INPUT_BUFFER_MAX_SIZE);
		tmp_dst.resize(Reverb::INPUT_BUFFER_MAX_SIZE);
		reverb[0].set_mix_rate(AudioServer::get_mix_rate());
		reverb[0].set_extra_spread_base(0);
		reverb[1].set_mix_rate(AudioServer::get_mix_rate());
		reverb[1].set_extra_spread_base(0.000521f);
	}
}

AudioEffectState::~AudioEffectState()
{
	if (effect_type == AudioEffect::EFFECT_RECORD) {
		finish();
	}
	if (shift_l) {
		memdelete(shift_l);
	}
	if (shift_r) {
		memdelete(shift_r);
	}
	if (reverb) {
		memdelete_arr(reverb);
	}
	if (delay_ringbuff) {
		memdelete_arr(delay_ringbuff);
	}
}

void AudioEffectState::process(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	switch (effect_type) {
	case AudioEffect::EFFECT_AMPLIFY: _process_amplify(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_CAPTURE: _process_capture(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_CHORUS: _process_chorus(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_COMPRESSOR: _process_compressor(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_DELAY: _process_delay(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_DISTORTION: _process_distortion(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_EQ: _process_eq(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_FILTER: _process_filter_main(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_HARD_LIMITER: _process_hard_limiter(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_LIMITER: _process_limiter(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_PANNER: _process_panner(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_PHASER: _process_phaser(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_PITCH_SHIFT: _process_pitch_shift(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_RECORD: _process_record(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_REVERB: _process_reverb(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_SPECTRUM_ANALYZER: _process_spectrum_analyzer(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_STEREO_ENHANCE: _process_stereo_enhance(p_src_frames, p_dst_frames, p_frame_count); break;
	}
}

// 1. Amplify

void AudioEffectState::_process_amplify(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float volume_db = cfg->volume_db;
	float vol = Math::db_to_linear(mix_volume_db);
	float vol_inc = (Math::db_to_linear(volume_db) - vol) / float(p_frame_count);

	for (int i = 0; i < p_frame_count; i++) {
		p_dst_frames[i] = p_src_frames[i] * vol;
		vol += vol_inc;
	}
	mix_volume_db = volume_db;
}

// 2. Capture

void AudioEffectState::_process_capture(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	RingBuffer<AudioFrame>& buffer = cfg->buffer;

	for (int i = 0; i < p_frame_count; i++) {
		p_dst_frames[i] = p_src_frames[i];
	}

	if (buffer.space_left() >= p_frame_count) {
		int32_t ret = buffer.write(p_src_frames, p_frame_count);
		ERR_FAIL_COND_MSG(ret != p_frame_count,
			"Failed to add data to effect capture ring buffer despite sufficient space.");
		cfg->pushed_frames.add(p_frame_count);
	}
	else {
		cfg->discarded_frames.add(p_frame_count);
	}
}


// 3. Chorus

void AudioEffectState::_process_chorus(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	int todo = p_frame_count;

	while (todo) {
		int to_mix = MIN(todo, 256);

		_process_chorus_chunk(p_src_frames, p_dst_frames, to_mix);

		p_src_frames += to_mix;
		p_dst_frames += to_mix;

		todo -= to_mix;
	}
}

void AudioEffectState::_process_chorus_chunk(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	for (int i = 0; i < p_frame_count; i++) {
		audio_buffer.write[(buffer_pos + i) & buffer_mask] = p_src_frames[i];
		p_dst_frames[i] = p_src_frames[i] * cfg->chorus_dry;
	}

	float mix_rate = AudioServer::get_mix_rate();

	for (int vc = 0; vc < cfg->voice_count; vc++) {
		const AudioEffectConfig::ChorusVoice& v = cfg->voice[vc];

		double time_to_mix = (float)p_frame_count / mix_rate;
		double cycles_to_mix = time_to_mix * v.rate;

		unsigned int local_rb_pos = buffer_pos;
		AudioFrame* dst_buff = p_dst_frames;
		AudioFrame* rb_buff = audio_buffer.ptrw();

		double delay_msec = v.delay;
		unsigned int delay_frames = Math::fast_ftoi((delay_msec / 1000.0) * mix_rate);
		float max_depth_frames = (v.depth / 1000.0) * mix_rate;

		uint64_t local_cycles = cycles[vc];
		uint64_t increment = std::rint(
			cycles_to_mix / (double)p_frame_count * (double)(1 << AudioEffectConfig::CYCLES_FRAC));

		if ((((unsigned int)max_depth_frames) + 10) > delay_frames) {
			delay_frames += (int)max_depth_frames - delay_frames;
			delay_frames += 10;
		}

		if (v.cutoff == 0) {
			continue;
		}
		float auxlp = std::exp(-Math::TAU * v.cutoff / mix_rate);
		float c1 = 1.0 - auxlp;
		float c2 = auxlp;
		AudioFrame h = filter_h[vc];
		if (v.cutoff >= AudioEffectConfig::MS_CUTOFF_MAX) {
			c1 = 1.0;
			c2 = 0.0;
		}

		AudioFrame vol_modifier = AudioFrame(cfg->chorus_wet, cfg->chorus_wet) * Math::db_to_linear(v.level);
		vol_modifier.left *= CLAMP(1.0 - v.pan, 0, 1);
		vol_modifier.right *= CLAMP(1.0 + v.pan, 0, 1);

		for (int i = 0; i < p_frame_count; i++) {
			float phase = (float)(local_cycles & AudioEffectConfig::CYCLES_MASK) /
						  (float)(1 << AudioEffectConfig::CYCLES_FRAC);

			float wave_delay = std::sin(phase * Math::TAU) * max_depth_frames;

			int wave_delay_frames = std::rint(std::floor(wave_delay));
			float wave_delay_frac = wave_delay - (float)wave_delay_frames;

			unsigned int rb_source = local_rb_pos;
			rb_source -= delay_frames;
			rb_source -= wave_delay_frames;

			AudioFrame val = rb_buff[rb_source & buffer_mask];
			AudioFrame val_next = rb_buff[(rb_source - 1) & buffer_mask];

			val += (val_next - val) * wave_delay_frac;

			val = val * c1 + h * c2;
			h = val;

			dst_buff[i] += val * vol_modifier;

			local_cycles += increment;
			local_rb_pos++;
		}

		filter_h[vc] = h;
		cycles[vc] +=
			Math::fast_ftoi(cycles_to_mix * (double)(1 << AudioEffectConfig::CYCLES_FRAC));
	}

	buffer_pos += p_frame_count;
}

// 4. Compressor

void AudioEffectState::_process_compressor(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float threshold = Math::db_to_linear(cfg->comp_threshold);
	float sample_rate = AudioServer::get_mix_rate();

	float ratatcoef = std::exp(-1 / (0.00001f * sample_rate));
	float ratrelcoef = std::exp(-1 / (0.5f * sample_rate));
	float attime = cfg->attack_us / 1000000.0f;
	float reltime = cfg->release_ms / 1000.0f;
	float atcoef = std::exp(-1 / (attime * sample_rate));
	float relcoef = std::exp(-1 / (reltime * sample_rate));

	float makeup = Math::db_to_linear(cfg->comp_gain);

	float mix = cfg->mix;
	float gr_meter_decay = std::exp(1 / (1 * sample_rate));

	const AudioFrame* src = p_src_frames;

	if (cfg->sidechain != String() && current_channel != -1) {
		int bus = AudioServer::thread_find_bus_index(cfg->sidechain);
		if (bus >= 0) {
			src = AudioServer::thread_get_channel_mix_buffer(bus, current_channel);
		}
	}

	for (int i = 0; i < p_frame_count; i++) {
		AudioFrame s = src[i];
		s.left = Math::abs(s.left);
		s.right = Math::abs(s.right);

		float peak = MAX(s.left, s.right);
		float overdb = 2.08136898f * Math::linear_to_db(peak / threshold);

		if (overdb < 0.0f) {
			overdb = 0.0f;
		}

		if (overdb - rundb > 5) {
			averatio = 4;
		}

		if (overdb > rundb) {
			rundb = overdb + atcoef * (rundb - overdb);
			runratio = averatio + ratatcoef * (runratio - averatio);
		}
		else {
			rundb = overdb + relcoef * (rundb - overdb);
			runratio = averatio + ratrelcoef * (runratio - averatio);
		}

		overdb = rundb;
		averatio = runratio;

		float cratio = cfg->ratio;
		float gr = -overdb * (cratio - 1) / cratio;
		float grv = Math::db_to_linear(gr);

		runmax = maxover + relcoef * (runmax - maxover);
		maxover = runmax;

		if (grv < gr_meter) {
			gr_meter = grv;
		}
		else {
			gr_meter *= gr_meter_decay;
			if (gr_meter > 1) {
				gr_meter = 1;
			}
		}

		p_dst_frames[i] = p_src_frames[i] * grv * makeup * mix + p_src_frames[i] * (1.0f - mix);
	}
}

// 5. Delay

void AudioEffectState::_process_delay(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	int todo = p_frame_count;

	while (todo) {
		int to_mix = MIN(todo, 256);

		_process_delay_chunk(p_src_frames, p_dst_frames, to_mix);

		p_src_frames += to_mix;
		p_dst_frames += to_mix;

		todo -= to_mix;
	}
}

void AudioEffectState::_process_delay_chunk(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float main_level_f = cfg->delay_dry;
	float mix_rate = AudioServer::get_mix_rate();

	float tap_1_level_f = cfg->tap_1_active ? Math::db_to_linear(cfg->tap_1_level) : 0.0f;
	int tap_1_delay_frames = int((cfg->tap_1_delay_ms / 1000.0f) * mix_rate);

	float tap_2_level_f = cfg->tap_2_active ? Math::db_to_linear(cfg->tap_2_level) : 0.0f;
	int tap_2_delay_frames = int((cfg->tap_2_delay_ms / 1000.0f) * mix_rate);

	float feedback_level_f = cfg->feedback_active ? Math::db_to_linear(cfg->feedback_level) : 0.0f;
	unsigned int feedback_delay_frames = int((cfg->feedback_delay_ms / 1000.0f) * mix_rate);

	AudioFrame tap1_vol = AudioFrame(tap_1_level_f, tap_1_level_f);
	tap1_vol.left *= CLAMP(1.0f - cfg->tap_1_pan, 0.0f, 1.0f);
	tap1_vol.right *= CLAMP(1.0f + cfg->tap_1_pan, 0.0f, 1.0f);

	AudioFrame tap2_vol = AudioFrame(tap_2_level_f, tap_2_level_f);
	tap2_vol.left *= CLAMP(1.0f - cfg->tap_2_pan, 0.0f, 1.0f);
	tap2_vol.right *= CLAMP(1.0f + cfg->tap_2_pan, 0.0f, 1.0f);

	float lpf_c = std::exp(-Math::TAU * cfg->feedback_lowpass / mix_rate);
	float lpf_ic = 1.0f - lpf_c;

	const AudioFrame* src = p_src_frames;
	AudioFrame* dst = p_dst_frames;
	AudioFrame* rb_buf = ring_buffer.ptrw();
	AudioFrame* fb_buf = feedback_buffer.ptrw();

	for (int i = 0; i < p_frame_count; i++) {
		rb_buf[ring_buffer_pos & ring_buffer_mask] = src[i];

		AudioFrame main_val = src[i] * main_level_f;
		AudioFrame tap_1_val =
			rb_buf[(ring_buffer_pos - tap_1_delay_frames) & ring_buffer_mask] * tap1_vol;
		AudioFrame tap_2_val =
			rb_buf[(ring_buffer_pos - tap_2_delay_frames) & ring_buffer_mask] * tap2_vol;

		AudioFrame out = main_val + tap_1_val + tap_2_val;
		out += fb_buf[feedback_buffer_pos];

		AudioFrame fb_in = out * feedback_level_f * lpf_ic + h * lpf_c;
		fb_in.undenormalize();

		h = fb_in;
		fb_buf[feedback_buffer_pos] = fb_in;

		dst[i] = out;

		ring_buffer_pos++;

		if ((++feedback_buffer_pos) >= feedback_delay_frames) {
			feedback_buffer_pos = 0;
		}
	}
}

// 6. Distortion

void AudioEffectState::_process_distortion(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	const float* src = (const float*)p_src_frames;
	float* dst = (float*)p_dst_frames;

	float lpf_c = std::exp(-Math::TAU * cfg->keep_hf_hz / AudioServer::get_mix_rate());
	float lpf_ic = 1.0f - lpf_c;

	float drive_f = cfg->drive;
	float pregain_f = Math::db_to_linear(cfg->distortion_pre_gain);
	float postgain_f = Math::db_to_linear(cfg->post_gain);

	float atan_mult = std::pow(10.0f, drive_f * drive_f * 3.0f) - 1.0f + 0.001f;
	float atan_div = 1.0f / (std::atan(atan_mult) * (1.0f + drive_f * 8.0f));

	float lofi_mult = std::pow(2.0f, 2.0f + (1.0f - drive_f) * 14.0f);

	for (int i = 0; i < p_frame_count * 2; i++) {
		float out = undenormalize(src[i] * lpf_ic + lpf_c * distortion_h[i & 1]);
		distortion_h[i & 1] = out;
		float a = out;
		float ha = src[i] - out;
		a *= pregain_f;

		switch (cfg->distortion_mode) {
		case AudioEffectConfig::DISTORTION_MODE_CLIP: {
			float a_sign = a < 0 ? -1.0f : 1.0f;
			a = std::pow(std::abs(a), 1.0001f - drive_f) * a_sign;
			if (a > 1.0f) {
				a = 1.0f;
			}
			else if (a < -1.0f) {
				a = -1.0f;
			}
		} break;
		case AudioEffectConfig::DISTORTION_MODE_ATAN: {
			a = std::atan(a * atan_mult) * atan_div;
		} break;
		case AudioEffectConfig::DISTORTION_MODE_LOFI: {
			a = std::floor(a * lofi_mult + 0.5f) / lofi_mult;
		} break;
		case AudioEffectConfig::DISTORTION_MODE_OVERDRIVE: {
			const double x = a * 0.686306;
			const double z = 1 + std::exp(std::sqrt(std::abs(x)) * -0.75);
			a = (std::exp(x) - std::exp(-x * z)) / (std::exp(x) + std::exp(-x));
		} break;
		case AudioEffectConfig::DISTORTION_MODE_WAVESHAPE: {
			float x = a;
			float k = 2 * drive_f / (1.00001f - drive_f);
			a = (1.0f + k) * x / (1.0f + k * std::abs(x));
		} break;
		}

		dst[i] = a * postgain_f + ha;
	}
}

// 7. EQ

void AudioEffectState::_process_eq(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	int band_count = bands[0].size();
	EQ::BandProcess* proc_l = bands[0].ptrw();
	EQ::BandProcess* proc_r = bands[1].ptrw();
	float* bgain = gains.ptrw();
	for (int i = 0; i < band_count; i++) {
		bgain[i] = Math::db_to_linear(cfg->eq_gain[i]);
	}

	for (int i = 0; i < p_frame_count; i++) {
		AudioFrame src = p_src_frames[i];
		AudioFrame dst = AudioFrame(0, 0);

		for (int j = 0; j < band_count; j++) {
			float l = src.left;
			float r = src.right;

			EQ::process_band_one(proc_l[j], l);
			EQ::process_band_one(proc_r[j], r);

			dst.left += l * bgain[j];
			dst.right += r * bgain[j];
		}

		p_dst_frames[i] = dst;
	}
}

// 8. Filter

template <int S>
void AudioEffectState::_process_filter(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	for (int i = 0; i < p_frame_count; i++) {
		float f = p_src_frames[i].left;
		filter_process[0][0].process_one(f);
		if constexpr (S > 1) {
			filter_process[0][1].process_one(f);
		}
		if constexpr (S > 2) {
			filter_process[0][2].process_one(f);
		}
		if constexpr (S > 3) {
			filter_process[0][3].process_one(f);
		}
		p_dst_frames[i].left = f;
	}

	for (int i = 0; i < p_frame_count; i++) {
		float f = p_src_frames[i].right;
		filter_process[1][0].process_one(f);
		if constexpr (S > 1) {
			filter_process[1][1].process_one(f);
		}
		if constexpr (S > 2) {
			filter_process[1][2].process_one(f);
		}
		if constexpr (S > 3) {
			filter_process[1][3].process_one(f);
		}
		p_dst_frames[i].right = f;
	}
}

void AudioEffectState::_process_filter_main(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	filter.set_cutoff(cfg->cutoff);
	filter.set_gain(cfg->filter_gain);
	filter.set_resonance(cfg->resonance);
	filter.set_mode(cfg->filter_mode);
	int stages = int(cfg->db) + 1;
	filter.set_stages(stages);
	filter.set_sampling_rate(AudioServer::get_mix_rate());

	for (int i = 0; i < 2; i++) {
		for (int j = 0; j < 4; j++) {
			filter_process[i][j].update_coeffs();
		}
	}

	if (stages == 1) {
		_process_filter<1>(p_src_frames, p_dst_frames, p_frame_count);
	}
	else if (stages == 2) {
		_process_filter<2>(p_src_frames, p_dst_frames, p_frame_count);
	}
	else if (stages == 3) {
		_process_filter<3>(p_src_frames, p_dst_frames, p_frame_count);
	}
	else if (stages == 4) {
		_process_filter<4>(p_src_frames, p_dst_frames, p_frame_count);
	}
}


// 9. HardLimiter

void AudioEffectState::_process_hard_limiter(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float sample_rate = AudioServer::get_mix_rate();

	float ceiling = Math::db_to_linear(cfg->hard_limiter_ceiling);
	float release = cfg->release;
	float attack = cfg->attack;
	float pre_gain = Math::db_to_linear(cfg->hard_limiter_pre_gain);

	for (int i = 0; i < p_frame_count; i++) {
		float sample_left = p_src_frames[i].left * pre_gain;
		float sample_right = p_src_frames[i].right * pre_gain;

		float largest_sample = MAX(Math::abs(sample_left), Math::abs(sample_right));

		release_factor = MAX(0.0f, release_factor - 1.0f / sample_rate);
		release_factor = MIN(release_factor, release);

		if (release_factor > 0.0f) {
			gain = Math::lerp(gain_target, 1.0f, 1.0f - release_factor / release);
		}

		if (largest_sample * gain > ceiling) {
			gain_target = ceiling / largest_sample;
			release_factor = release;
			attack_factor = attack;
		}

		attack_factor = MAX(0.0f, attack_factor - 1.0f / sample_rate);
		if (attack_factor > 0.0f) {
			gain = Math::lerp(gain_target, gain, 1.0f - attack_factor / attack);
		}

		int bucket_id = gain_bucket_cursor / gain_bucket_size;

		if (gain_bucket_cursor % gain_bucket_size == 0) {
			gain_buckets[bucket_id] = 1.0f;
		}

		gain_buckets[bucket_id] = MIN(gain_buckets[bucket_id], gain);
		gain_bucket_cursor = (gain_bucket_cursor + 1) % gain_samples_to_store;

		for (int j = 0; j < (int)gain_buckets.size(); j++) {
			gain = MIN(gain, gain_buckets[j]);
		}

		float dst_buffer_left = sample_buffer_left[sample_cursor];
		float dst_buffer_right = sample_buffer_right[sample_cursor];

		sample_buffer_left[sample_cursor] = sample_left;
		sample_buffer_right[sample_cursor] = sample_right;

		sample_cursor = (sample_cursor + 1) % sample_buffer_left.size();

		p_dst_frames[i].left = dst_buffer_left * gain;
		p_dst_frames[i].right = dst_buffer_right * gain;
	}
}

// 10. Limiter

void AudioEffectState::_process_limiter(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float threshdb = cfg->limiter_threshold;
	float ceiling = Math::db_to_linear(cfg->limiter_ceiling);
	float ceildb = cfg->limiter_ceiling;
	float makeup = Math::db_to_linear(ceildb - threshdb);
	float sc = -cfg->soft_clip;
	float scv = Math::db_to_linear(sc);
	float peakdb = ceildb + 25;
	float scmult = Math::abs((ceildb - sc) / (peakdb - sc));

	for (int i = 0; i < p_frame_count; i++) {
		float spl0 = p_src_frames[i].left * makeup;
		float spl1 = p_src_frames[i].right * makeup;
		float sign0 = (spl0 < 0.0f ? -1.0f : 1.0f);
		float sign1 = (spl1 < 0.0f ? -1.0f : 1.0f);
		float abs0 = Math::abs(spl0);
		float abs1 = Math::abs(spl1);
		float overdb0 = Math::linear_to_db(abs0) - ceildb;
		float overdb1 = Math::linear_to_db(abs1) - ceildb;

		if (abs0 > scv) {
			spl0 = sign0 * (scv + Math::db_to_linear(overdb0 * scmult));
		}
		if (abs1 > scv) {
			spl1 = sign1 * (scv + Math::db_to_linear(overdb1 * scmult));
		}

		spl0 = MIN(ceiling, Math::abs(spl0)) * (spl0 < 0.0f ? -1.0f : 1.0f);
		spl1 = MIN(ceiling, Math::abs(spl1)) * (spl1 < 0.0f ? -1.0f : 1.0f);

		p_dst_frames[i].left = spl0;
		p_dst_frames[i].right = spl1;
	}
}

// 11. Panner

void AudioEffectState::_process_panner(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float lvol = CLAMP(1.0f - cfg->pan, 0.0f, 1.0f);
	float rvol = CLAMP(1.0f + cfg->pan, 0.0f, 1.0f);

	for (int i = 0; i < p_frame_count; i++) {
		p_dst_frames[i].left = p_src_frames[i].left * lvol + p_src_frames[i].right * (1.0f - rvol);
		p_dst_frames[i].right = p_src_frames[i].right * rvol + p_src_frames[i].left * (1.0f - lvol);
	}
}

// 12. Phaser

void AudioEffectState::_process_phaser(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float sampling_rate = AudioServer::get_mix_rate();

	float dmin = cfg->range_min / (sampling_rate / 2.0f);
	float dmax = cfg->range_max / (sampling_rate / 2.0f);
	float increment = Math::TAU * (cfg->rate / sampling_rate);

	for (int i = 0; i < p_frame_count; i++) {
		phase += increment;

		while (phase >= Math::TAU) {
			phase -= Math::TAU;
		}

		float d = dmin + (dmax - dmin) * ((std::sin(phase) + 1.f) / 2.f);

		for (int j = 0; j < 6; j++) {
			_allpass_delay(0, j, d);
			_allpass_delay(1, j, d);
		}

		float y = p_src_frames[i].left + h.left * cfg->feedback;
		for (int j = 5; j >= 0; j--) {
			y = _allpass_update(0, j, y);
		}
		h.left = y;
		p_dst_frames[i].left = p_src_frames[i].left + y * cfg->depth;

		y = p_src_frames[i].right + h.right * cfg->feedback;
		for (int j = 5; j >= 0; j--) {
			y = _allpass_update(1, j, y);
		}
		h.right = y;
		p_dst_frames[i].right = p_src_frames[i].right + y * cfg->depth;
	}
}

// 13. PitchShift

/* clang-format off */
static void smb_pitch_shift(SMBPitchShift &s, float pitchShift, long numSampsToProcess, long fftFrameSize, long osamp, float sampleRate, float *indata, float *outdata, int stride)
{
	float *gInFIFO = s.in_fifo;
	float *gOutFIFO = s.out_fifo;
	float *gFFTworksp = s.fft_worksp;
	float *gLastPhase = s.last_phase;
	float *gSumPhase = s.sum_phase;
	float *gOutputAccum = s.output_accum;
	float *gAnaFreq = s.ana_freq;
	float *gAnaMagn = s.ana_magn;
	float *gSynFreq = s.syn_freq;
	float *gSynMagn = s.syn_magn;
	long &gRover = s.rover;
	double magn, phase, tmp, window, real, imag;
	double freqPerBin, expct;
	long i, k, qpd, index, inFifoLatency, stepSize, fftFrameSize2;

	fftFrameSize2 = fftFrameSize / 2;
	stepSize = fftFrameSize / osamp;
	freqPerBin = sampleRate / (double)fftFrameSize;
	expct = 2. * Math::PI * (double)stepSize / (double)fftFrameSize;
	inFifoLatency = fftFrameSize - stepSize;
	if (gRover == 0) {
		gRover = inFifoLatency;
	}

	for (i = 0; i < numSampsToProcess; i++) {
		gInFIFO[gRover] = indata[i * stride];
		outdata[i * stride] = gOutFIFO[gRover - inFifoLatency];
		gRover++;

		if (gRover >= fftFrameSize) {
			gRover = inFifoLatency;

			for (k = 0; k < fftFrameSize; k++) {
				window = -.5 * std::cos(2. * Math::PI * (double)k / (double)fftFrameSize) + .5;
				gFFTworksp[2 * k] = gInFIFO[k] * window;
				gFFTworksp[2 * k + 1] = 0.;
			}

			smb_fft(gFFTworksp, fftFrameSize, -1);

			for (k = 0; k <= fftFrameSize2; k++) {
				real = gFFTworksp[2 * k];
				imag = gFFTworksp[2 * k + 1];

				magn = 2. * std::sqrt(real * real + imag * imag);
				phase = std::atan2(imag, real);

				tmp = phase - gLastPhase[k];
				gLastPhase[k] = phase;

				tmp -= (double)k * expct;

				qpd = tmp / Math::PI;
				if (qpd >= 0) {
					qpd += qpd & 1;
				}
				else {
					qpd -= qpd & 1;
				}
				tmp -= Math::PI * (double)qpd;

				tmp = osamp * tmp / (2. * Math::PI);
				tmp = (double)k * freqPerBin + tmp * freqPerBin;

				gAnaMagn[k] = magn;
				gAnaFreq[k] = tmp;
			}

			size_t fftBufferSize = static_cast<size_t>(fftFrameSize) * sizeof(float);
			if (unlikely(fftBufferSize > SMB_MAX_FRAME_LENGTH)) {
				ERR_PRINT_ONCE("Invalid FFT frame size for PitchShift. This is a bug, please report.");
				return;
			}
			memset(gSynMagn, 0, fftBufferSize);
			memset(gSynFreq, 0, fftBufferSize);
			for (k = 0; k <= fftFrameSize2; k++) {
				index = k * pitchShift;
				if (index <= fftFrameSize2) {
					gSynMagn[index] += gAnaMagn[k];
					gSynFreq[index] = gAnaFreq[k] * pitchShift;
				}
			}

			for (k = 0; k <= fftFrameSize2; k++) {
				magn = gSynMagn[k];
				tmp = gSynFreq[k];

				tmp -= (double)k * freqPerBin;
				tmp /= freqPerBin;
				tmp = 2. * Math::PI * tmp / osamp;
				tmp += (double)k * expct;

				gSumPhase[k] += tmp;
				phase = gSumPhase[k];

				gFFTworksp[2 * k] = magn * std::cos(phase);
				gFFTworksp[2 * k + 1] = magn * std::sin(phase);
			}

			for (k = fftFrameSize + 2; k < 2 * fftFrameSize; k++) {
				gFFTworksp[k] = 0.;
			}

			smb_fft(gFFTworksp, fftFrameSize, 1);

			for (k = 0; k < fftFrameSize; k++) {
				window = -.5 * std::cos(2. * Math::PI * (double)k / (double)fftFrameSize) + .5;
				gOutputAccum[k] += 2. * window * gFFTworksp[2 * k] / (fftFrameSize2 * osamp);
			}
			for (k = 0; k < stepSize; k++) {
				gOutFIFO[k] = gOutputAccum[k];
			}

			memmove(gOutputAccum, gOutputAccum + stepSize, fftBufferSize);

			for (k = 0; k < inFifoLatency; k++) {
				gInFIFO[k] = gInFIFO[k + stepSize];
			}
		}
	}
}

static void smb_fft(float *fftBuffer, long fftFrameSize, long sign)
{
	float wr, wi, arg, *p1, *p2, temp;
	float tr, ti, ur, ui, *p1r, *p1i, *p2r, *p2i;
	long i, bitm, j, le, le2, k;

	for (i = 2; i < 2 * fftFrameSize - 2; i += 2) {
		for (bitm = 2, j = 0; bitm < 2 * fftFrameSize; bitm <<= 1) {
			if (i & bitm) {
				j++;
			}
			j <<= 1;
		}
		if (i < j) {
			p1 = fftBuffer + i;
			p2 = fftBuffer + j;
			temp = *p1;
			*(p1++) = *p2;
			*(p2++) = temp;
			temp = *p1;
			*p1 = *p2;
			*p2 = temp;
		}
	}
	for (k = 0, le = 2; k < (long)(std::log((double)fftFrameSize) / std::log(2.) + .5); k++) {
		le <<= 1;
		le2 = le >> 1;
		ur = 1.0;
		ui = 0.0;
		arg = Math::PI / (le2 >> 1);
		wr = std::cos(arg);
		wi = sign * std::sin(arg);
		for (j = 0; j < le2; j += 2) {
			p1r = fftBuffer + j;
			p1i = p1r + 1;
			p2r = p1r + le2;
			p2i = p2r + 1;
			for (i = j; i < 2 * fftFrameSize; i += le) {
				tr = *p2r * ur - *p2i * ui;
				ti = *p2r * ui + *p2i * ur;
				*p2r = *p1r - tr;
				*p2i = *p1i - ti;
				*p1r += tr;
				*p1i += ti;
				p1r += le;
				p1i += le;
				p2r += le;
				p2i += le;
			}
			tr = ur * wr - ui * wi;
			ui = ur * wi + ui * wr;
			ur = tr;
		}
	}
}
/* clang-format on */

void AudioEffectState::_process_pitch_shift(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	if (Math::is_equal_approx(cfg->pitch_scale, 1.0f)) {
		for (int i = 0; i < p_frame_count; i++) {
			p_dst_frames[i] = p_src_frames[i];
		}
		return;
	}

	float sample_rate = AudioServer::get_mix_rate();

	float* in_l = (float*)p_src_frames;
	float* in_r = in_l + 1;

	float* out_l = (float*)p_dst_frames;
	float* out_r = out_l + 1;

	smb_pitch_shift(*shift_l, cfg->pitch_scale, p_frame_count, fft_size, cfg->oversampling, sample_rate,
		in_l, out_l, 2);
	smb_pitch_shift(*shift_r, cfg->pitch_scale, p_frame_count, fft_size, cfg->oversampling, sample_rate,
		in_r, out_r, 2);
}

// 14. Record

void AudioEffectState::_process_record(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	if (!is_recording) {
		for (int i = 0; i < p_frame_count; i++) {
			p_dst_frames[i] = p_src_frames[i];
		}
		return;
	}

	const AudioFrame* src = p_src_frames;
	AudioFrame* rb_buf = ring_buffer.ptrw();
	for (int i = 0; i < p_frame_count; i++) {
		p_dst_frames[i] = p_src_frames[i];
		rb_buf[ring_buffer_pos & ring_buffer_mask] = src[i];
		ring_buffer_pos++;
	}
}

void AudioEffectState::_update_buffer()
{
	while (ring_buffer_read_pos < ring_buffer_pos) {
		_io_store_buffer();
	}
}

void AudioEffectState::_update(void* userdata)
{
	AudioEffectState* ins = static_cast<AudioEffectState*>(userdata);
	ins->_update_buffer();
}


void AudioEffectState::_io_thread_process()
{
	while (is_recording) {
		_update_buffer();
		if (is_recording) {
			OS::delay_usec(500);
		}
	}
}

void AudioEffectState::_io_store_buffer()
{
	int to_read = ring_buffer_pos - ring_buffer_read_pos;
	AudioFrame* rb_buf = ring_buffer.ptrw();

	while (to_read) {
		AudioFrame buffered_frame = rb_buf[ring_buffer_read_pos & ring_buffer_mask];
		recording_data.push_back(buffered_frame.left);
		recording_data.push_back(buffered_frame.right);

		ring_buffer_read_pos++;
		to_read--;
	}
}

void AudioEffectState::_thread_callback(void* _instance)
{
	AudioEffectState* aeri = reinterpret_cast<AudioEffectState*>(_instance);
	aeri->_io_thread_process();
}

void AudioEffectState::init()
{
	ring_buffer_pos = 0;
	ring_buffer_read_pos = 0;
	recording_data.clear();
	is_recording = true;
	io_thread.start(_thread_callback, this);
}

void AudioEffectState::finish()
{
	is_recording = false;
	if (io_thread.is_started()) {
		io_thread.wait_to_finish();
	}
}

// 15. Reverb

void AudioEffectState::_process_reverb(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);
	ERR_FAIL_NULL(reverb);

	for (int i = 0; i < 2; i++) {
		Reverb& r = reverb[i];

		r.set_predelay(cfg->predelay);
		r.set_predelay_feedback(cfg->predelay_fb);
		r.set_highpass(cfg->hpf);
		r.set_room_size(cfg->room_size);
		r.set_damp(cfg->damping);
		r.set_extra_spread(cfg->spread);
		r.set_wet(cfg->reverb_wet);
		r.set_dry(cfg->reverb_dry);
	}

	float* src_buf = tmp_src.ptr();
	float* dst_buf = tmp_dst.ptr();
	int todo = p_frame_count;
	int offset = 0;

	while (todo) {
		int to_mix = MIN(todo, Reverb::INPUT_BUFFER_MAX_SIZE);

		for (int j = 0; j < to_mix; j++) {
			src_buf[j] = p_src_frames[offset + j].left;
		}

		reverb[0].process(src_buf, dst_buf, to_mix);

		for (int j = 0; j < to_mix; j++) {
			p_dst_frames[offset + j].left = dst_buf[j];
			src_buf[j] = p_src_frames[offset + j].right;
		}

		reverb[1].process(src_buf, dst_buf, to_mix);

		for (int j = 0; j < to_mix; j++) {
			p_dst_frames[offset + j].right = dst_buf[j];
		}

		offset += to_mix;
		todo -= to_mix;
	}
}

// 16. SpectrumAnalyzer

static void _spectrum_smb_fft(float* fftBuffer, long fftFrameSize, long sign)
{
	float wr, wi, arg, *p1, *p2, temp;
	float tr, ti, ur, ui, *p1r, *p1i, *p2r, *p2i;
	long i, bitm, j, le, le2, k, logN;
	logN = (long)(Math::log((double)fftFrameSize) / Math::log(2.) + .5);

	for (i = 2; i < 2 * fftFrameSize - 2; i += 2) {
		for (bitm = 2, j = 0; bitm < 2 * fftFrameSize; bitm <<= 1) {
			if (i & bitm) {
				j++;
			}
			j <<= 1;
		}
		if (i < j) {
			p1 = fftBuffer + i;
			p2 = fftBuffer + j;
			temp = *p1;
			*(p1++) = *p2;
			*(p2++) = temp;
			temp = *p1;
			*p1 = *p2;
			*p2 = temp;
		}
	}
	for (k = 0, le = 2; k < logN; k++) {
		le <<= 1;
		le2 = le >> 1;
		ur = 1.0;
		ui = 0.0;
		arg = Math::PI / (le2 >> 1);
		wr = std::cos(arg);
		wi = sign * std::sin(arg);
		for (j = 0; j < le2; j += 2) {
			p1r = fftBuffer + j;
			p1i = p1r + 1;
			p2r = p1r + le2;
			p2i = p2r + 1;
			for (i = j; i < 2 * fftFrameSize; i += le) {
				tr = *p2r * ur - *p2i * ui;
				ti = *p2r * ui + *p2i * ur;
				*p2r = *p1r - tr;
				*p2i = *p1i - ti;
				*p1r += tr;
				*p1i += ti;
				p1r += le;
				p1i += le;
				p2r += le;
				p2i += le;
			}
			tr = ur * wr - ui * wi;
			ui = ur * wi + ui * wr;
			ur = tr;
		}
	}
}

void AudioEffectState::_process_spectrum_analyzer(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	for (int i = 0; i < p_frame_count; i++) {
		p_dst_frames[i] = p_src_frames[i];
	}

	while (p_frame_count) {
		int to_fill = fft_size * 2 - temporal_fft_pos;
		to_fill = MIN(to_fill, p_frame_count);
		const double to_fill_step = Math::TAU / (double)(fft_size * 2);

		float* fftw = temporal_fft.ptrw();
		for (int i = 0; i < to_fill; i++) {
			float window = -0.5 * Math::cos(to_fill_step * (double)temporal_fft_pos) + 0.5;
			fftw[temporal_fft_pos * 2] = window * p_src_frames->left;
			fftw[temporal_fft_pos * 2 + 1] = 0;
			fftw[(temporal_fft_pos + fft_size * 2) * 2] = window * p_src_frames->right;
			fftw[(temporal_fft_pos + fft_size * 2) * 2 + 1] = 0;
			++p_src_frames;
			++temporal_fft_pos;
		}

		p_frame_count -= to_fill;

		if (temporal_fft_pos == fft_size * 2) {
			_spectrum_smb_fft(fftw, fft_size * 2, -1);
			_spectrum_smb_fft(fftw + fft_size * 4, fft_size * 2, -1);
			int next = (fft_pos + 1) % fft_count;

			AudioFrame* hw = (AudioFrame*)fft_history[next].ptr();

			for (int i = 0; i < fft_size; i++) {
				hw[i].left = Vector2(fftw[i * 2], fftw[i * 2 + 1]).length() / float(fft_size);
				hw[i].right =
					Vector2(fftw[fft_size * 4 + i * 2], fftw[fft_size * 4 + i * 2 + 1]).length() /
					float(fft_size);
			}

			fft_pos = next;
			temporal_fft_pos = 0;
		}
	}
}

// 17. StereoEnhance

void AudioEffectState::_process_stereo_enhance(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float intensity = cfg->pan_pullout;
	bool surround_mode = cfg->surround > 0;
	float surround_amount = cfg->surround;
	unsigned int delay_frames = (cfg->time_pullout / 1000.0f) * AudioServer::get_mix_rate();

	for (int i = 0; i < p_frame_count; i++) {
		float left = p_src_frames[i].left;
		float right = p_src_frames[i].right;

		float center = (left + right) / 2.0f;

		left = center + (left - center) * intensity;
		right = center + (right - center) * intensity;

		if (surround_mode) {
			float val = (left + right) / 2.0f;
			delay_ringbuff[ringbuff_pos & ringbuff_mask] = val;

			float out = delay_ringbuff[(ringbuff_pos - delay_frames) & ringbuff_mask] * surround_amount;
			left += out;
			right += -out;
		}
		else {
			float val = right;
			delay_ringbuff[ringbuff_pos & ringbuff_mask] = val;
			right = delay_ringbuff[(ringbuff_pos - delay_frames) & ringbuff_mask];
		}

		p_dst_frames[i].left = left;
		p_dst_frames[i].right = right;
		ringbuff_pos++;
	}
}

#define POW2(v) ((v) * (v))

/* Helper */
static int solve_quadratic(double a, double b, double c, double *r1, double *r2) {
	//solves quadractic and returns number of roots

	double base = 2 * a;
	if (base == 0.0f) {
		return 0;
	}

	double squared = b * b - 4 * a * c;
	if (squared < 0.0) {
		return 0;
	}

	squared = Math::sqrt(squared);

	*r1 = (-b + squared) / base;
	*r2 = (-b - squared) / base;

	if (*r1 == *r2) {
		return 1;
	} else {
		return 2;
	}
}

void EQ::recalculate_band_coefficients() {
#define BAND_LOG(m_f) (Math::log((m_f)) / Math::log(2.))

	for (int i = 0; i < band.size(); i++) {
		double octave_size;

		double frq = band[i][0];

		if (i == 0) {
			octave_size = BAND_LOG(band[1][0]) - BAND_LOG(frq);
		} else if (i == (band.size() - 1)) {
			octave_size = BAND_LOG(frq) - BAND_LOG(band[i - 1][0]);
		} else {
			double next = BAND_LOG(band[i + 1][0]) - BAND_LOG(frq);
			double prev = BAND_LOG(frq) - BAND_LOG(band[i - 1][0]);
			octave_size = (next + prev) / 2.0;
		}

		double frq_l = Math::round(frq / Math::pow(2.0, octave_size / 2.0));

		double side_gain2 = POW2(Math::SQRT12);
		double th = Math::TAU * frq / mix_rate;
		double th_l = Math::TAU * frq_l / mix_rate;

		double c2a = side_gain2 * POW2(Math::cos(th)) - 2.0 * side_gain2 * Math::cos(th_l) * Math::cos(th) + side_gain2 - POW2(Math::sin(th_l));

		double c2b = 2.0 * side_gain2 * POW2(Math::cos(th_l)) + side_gain2 * POW2(Math::cos(th)) - 2.0 * side_gain2 * Math::cos(th_l) * Math::cos(th) - side_gain2 + POW2(Math::sin(th_l));

		double c2c = 0.25 * side_gain2 * POW2(Math::cos(th)) - 0.5 * side_gain2 * Math::cos(th_l) * Math::cos(th) + 0.25 * side_gain2 - 0.25 * POW2(Math::sin(th_l));

		// Default initializing to silence compiler warning about potential uninitialized use.
		// Both variables are properly set in _solve_quadratic before use, or we continue if roots == 0.
		double r1 = 0, r2 = 0; //roots
		int roots = solve_quadratic(c2a, c2b, c2c, &r1, &r2);

		ERR_CONTINUE(roots == 0);

		band.write[i][1] = 2.0 * ((0.5 - r1) / 2.0);
		band.write[i][2] = 2.0 * r1;
		band.write[i][3] = 2.0 * (0.5 + r1) * Math::cos(th);
	}
}

void EQ::set_preset_band_mode(Preset p_preset) {
	band.clear();

#define PUSH_BANDS(m_bands) \
	for (int i = 0; i < m_bands; i++) { \
		Band b; \
		b[0] = bands[i]; \
		b[1] = b[2] = b[3] = 0; \
		band.push_back(b); \
	}

	switch (p_preset) {
		case PRESET_6_BANDS: {
			static const double bands[] = { 32, 100, 320, 1e3, 3200, 10e3 };
			PUSH_BANDS(6);

		} break;

		case PRESET_8_BANDS: {
			static const double bands[] = { 32, 72, 192, 512, 1200, 3000, 7500, 16e3 };

			PUSH_BANDS(8);
		} break;

		case PRESET_10_BANDS: {
			static const double bands[] = { 31.25, 62.5, 125, 250, 500, 1e3, 2e3, 4e3, 8e3, 16e3 };

			PUSH_BANDS(10);

		} break;

		case PRESET_21_BANDS: {
			static const double bands[] = { 22, 32, 44, 63, 90, 125, 175, 250, 350, 500, 700, 1e3, 1400, 2e3, 2800, 4e3, 5600, 8e3, 11e3, 16e3, 22e3 };
			PUSH_BANDS(21);

		} break;

		case PRESET_31_BANDS: {
			static const double bands[] = { 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1e3, 1250, 1600, 2e3, 2500, 3150, 4e3, 5e3, 6300, 8e3, 10e3, 12500, 16e3, 20e3 };
			PUSH_BANDS(31);
		} break;
	};

	recalculate_band_coefficients();
}

int EQ::get_band_count() const {
	return band.size();
}

float EQ::get_band_frequency(int p_band) {
	ERR_FAIL_INDEX_V(p_band, band.size(), 0);
	return band[p_band][0];
}

void EQ::set_bands(const Vector<float> &p_bands) {
	band.resize(p_bands.size());
	for (int i = 0; i < p_bands.size(); i++) {
		band.write[i][0] = p_bands[i];
	}

	recalculate_band_coefficients();
}

void EQ::set_mix_rate(float p_mix_rate) {
	mix_rate = p_mix_rate;
	recalculate_band_coefficients();
}

EQ::BandProcess EQ::get_band_processor(int p_band) const {
	EQ::BandProcess band_proc = {};

	ERR_FAIL_INDEX_V(p_band, band.size(), band_proc);

	band_proc[0] = band[p_band][1];
	band_proc[1] = band[p_band][2];
	band_proc[2] = band[p_band][3];

	return band_proc;
}

EQ::EQ() {
	mix_rate = 44100;
}

EQ::~EQ() {
}

#ifdef POW2
#undef POW2
#endif
#ifdef BAND_LOG
#undef BAND_LOG
#endif
#ifdef PUSH_BANDS
#undef PUSH_BANDS
#endif


const float Reverb::comb_tunings[MAX_COMBS] = {
	//freeverb comb tunings
	0.025306122448979593f,
	0.026938775510204082f,
	0.028956916099773241f,
	0.03074829931972789f,
	0.032244897959183672f,
	0.03380952380952381f,
	0.035306122448979592f,
	0.036666666666666667f
};

const float Reverb::allpass_tunings[MAX_ALLPASS] = {
	//freeverb allpass tunings
	0.0051020408163265302f,
	0.007732426303854875f,
	0.01f,
	0.012607709750566893f
};

void Reverb::process(float *p_src, float *p_dst, int p_frames) {
	if (p_frames > INPUT_BUFFER_MAX_SIZE) {
		p_frames = INPUT_BUFFER_MAX_SIZE;
	}

	int predelay_frames = std::rint((param_predelay / 1000.0) * param_mix_rate);
	if (predelay_frames < 10) {
		predelay_frames = 10;
	}
	if (predelay_frames >= echo_buffer_size) {
		predelay_frames = echo_buffer_size - 1;
	}

	for (int i = 0; i < p_frames; i++) {
		if (echo_buffer_pos >= echo_buffer_size) {
			echo_buffer_pos = 0;
		}

		int read_pos = echo_buffer_pos - predelay_frames;
		while (read_pos < 0) {
			read_pos += echo_buffer_size;
		}

		float in = undenormalize(echo_buffer[read_pos] * param_predelay_fb + p_src[i]);

		echo_buffer[echo_buffer_pos] = in;

		input_buffer[i] = in;

		p_dst[i] = 0; //take the chance and clear this

		echo_buffer_pos++;
	}

	if (param_hpf > 0) {
		float hpaux = std::exp(-Math::TAU * param_hpf * 6000 / param_mix_rate);
		float hp_a1 = (1.0 + hpaux) / 2.0;
		float hp_a2 = -(1.0 + hpaux) / 2.0;
		float hp_b1 = hpaux;

		for (int i = 0; i < p_frames; i++) {
			float in = input_buffer[i];
			input_buffer[i] = in * hp_a1 + hpf_h1 * hp_a2 + hpf_h2 * hp_b1;
			hpf_h2 = input_buffer[i];
			hpf_h1 = in;
		}
	}

	for (int i = 0; i < MAX_COMBS; i++) {
		Comb &c = comb[i];

		int size_limit = c.size - std::rint((float)c.extra_spread_frames * (1.0 - param_extra_spread));
		for (int j = 0; j < p_frames; j++) {
			if (c.pos >= size_limit) { //reset this now just in case
				c.pos = 0;
			}

			float out = undenormalize(c.buffer[c.pos] * c.feedback);
			out = out * (1.0 - c.damp) + c.damp_h * c.damp; //lowpass
			c.damp_h = out;
			c.buffer[c.pos] = input_buffer[j] + out;
			p_dst[j] += out;
			c.pos++;
		}
	}

	static const float allpass_feedback = 0.7;
	/* this one works, but the other version is just nicer....
	int ap_size_limit[MAX_ALLPASS];

	for (int i=0;i<MAX_ALLPASS;i++) {
		AllPass &a=allpass[i];
		ap_size_limit[i]=a.size-std::rint((float)a.extra_spread_frames*(1.0-param_extra_spread));
	}

	for (int i=0;i<p_frames;i++) {
		float sample=p_dst[i];
		float aux,in;
		float AllPass*ap;

#define PROCESS_ALLPASS(m_ap) 	\
	ap=&allpass[m_ap];	\
	if (ap->pos>=ap_size_limit[m_ap])	\
		ap->pos=0;	\
	aux=undenormalize(ap->buffer[ap->pos]);	\
	in=sample;	\
	sample=-in+aux;	\
	ap->pos++;

		PROCESS_ALLPASS(0);
		PROCESS_ALLPASS(1);
		PROCESS_ALLPASS(2);
		PROCESS_ALLPASS(3);

		p_dst[i]=sample;
	}
	*/

	for (int i = 0; i < MAX_ALLPASS; i++) {
		AllPass &a = allpass[i];
		int size_limit = a.first.first - std::rint((float)a.second.second * (1.0 - param_extra_spread));

		for (int j = 0; j < p_frames; j++) {
			if (a.second.first >= size_limit) {
				a.second.first = 0;
			}

			float aux = a.first.second[a.second.first];
			a.first.second[a.second.first] = undenormalize(allpass_feedback * aux + p_dst[j]);
			p_dst[j] = aux - allpass_feedback * a.first.second[a.second.first];
			a.second.first++;
		}
	}

	static const float wet_scale = 0.6;

	for (int i = 0; i < p_frames; i++) {
		p_dst[i] = p_dst[i] * param_wet * wet_scale + p_src[i] * param_dry;
	}
}

void Reverb::set_room_size(float p_size) {
	param_room_size = p_size;
	update_parameters();
}

void Reverb::set_damp(float p_damp) {
	param_damp = p_damp;
	update_parameters();
}

void Reverb::set_wet(float p_wet) {
	param_wet = p_wet;
}

void Reverb::set_dry(float p_dry) {
	param_dry = p_dry;
}

void Reverb::set_predelay(float p_predelay) {
	param_predelay = p_predelay;
}

void Reverb::set_predelay_feedback(float p_predelay_fb) {
	param_predelay_fb = p_predelay_fb;
}

void Reverb::set_highpass(float p_frq) {
	if (p_frq > 1) {
		p_frq = 1;
	}
	if (p_frq < 0) {
		p_frq = 0;
	}
	param_hpf = p_frq;
}

void Reverb::set_extra_spread(float p_spread) {
	param_extra_spread = p_spread;
}

void Reverb::set_mix_rate(float p_mix_rate) {
	param_mix_rate = p_mix_rate;
	configure_buffers();
}

void Reverb::set_extra_spread_base(float p_sec) {
	param_extra_spread_base = p_sec;
	configure_buffers();
}

void Reverb::configure_buffers() {
	clear_buffers(); //clear if necessary

	for (int i = 0; i < MAX_COMBS; i++) {
		Comb &c = comb[i];

		c.extra_spread_frames = std::rint(param_extra_spread_base * param_mix_rate);

		int len = std::rint(comb_tunings[i] * param_mix_rate) + c.extra_spread_frames;
		if (len < 5) {
			len = 5; //may this happen?
		}

		c.buffer = memnew_arr(float, len);
		c.pos = 0;
		for (int j = 0; j < len; j++) {
			c.buffer[j] = 0;
		}
		c.size = len;
	}

	for (int i = 0; i < MAX_ALLPASS; i++) {
		AllPass &a = allpass[i];

		a.second.second = std::rint(param_extra_spread_base * param_mix_rate);

		int len = std::rint(allpass_tunings[i] * param_mix_rate) + a.second.second;
		if (len < 5) {
			len = 5; //may this happen?
		}

		a.first.second = memnew_arr(float, len);
		a.second.first = 0;
		for (int j = 0; j < len; j++) {
			a.first.second[j] = 0;
		}
		a.first.first = len;
	}

	echo_buffer_size = (int)(((float)MAX_ECHO_MS / 1000.0) * param_mix_rate + 1.0);
	echo_buffer = memnew_arr(float, echo_buffer_size);
	for (int i = 0; i < echo_buffer_size; i++) {
		echo_buffer[i] = 0;
	}

	echo_buffer_pos = 0;
}

void Reverb::update_parameters() {
	//more freeverb derived constants
	static const float room_scale = 0.28f;
	static const float room_offset = 0.7f;

	for (int i = 0; i < MAX_COMBS; i++) {
		Comb &c = comb[i];
		c.feedback = room_offset + param_room_size * room_scale;
		if (c.feedback < room_offset) {
			c.feedback = room_offset;
		} else if (c.feedback > (room_offset + room_scale)) {
			c.feedback = (room_offset + room_scale);
		}

		float auxdmp = param_damp / 2.0 + 0.5; //only half the range (0.5 .. 1.0 is enough)
		auxdmp *= auxdmp;

		c.damp = std::exp(-Math::TAU * auxdmp * 10000 / param_mix_rate); // 0 .. 10khz
	}
}

void Reverb::clear_buffers() {
	if (echo_buffer) {
		memdelete_arr(echo_buffer);
	}

	for (int i = 0; i < MAX_COMBS; i++) {
		if (comb[i].buffer) {
			memdelete_arr(comb[i].buffer);
		}

		comb[i].buffer = nullptr;
	}

	for (int i = 0; i < MAX_ALLPASS; i++) {
		if (allpass[i].first.second) {
			memdelete_arr(allpass[i].first.second);
		}

		allpass[i].first.second = nullptr;
	}
}

Reverb::Reverb() {
	param_room_size = 0.8;
	param_damp = 0.5;
	param_dry = 1.0;
	param_wet = 0.0;
	param_mix_rate = 44100;
	param_extra_spread_base = 0;
	param_extra_spread = 1.0;
	param_predelay = 150;
	param_predelay_fb = 0.4;
	param_hpf = 0;

	input_buffer = memnew_arr(float, INPUT_BUFFER_MAX_SIZE);

	configure_buffers();
	update_parameters();
}

Reverb::~Reverb() {
	memdelete_arr(input_buffer);
	clear_buffers();
}

#ifdef PROCESS_ALLPASS
#undef PROCESS_ALLPASS
#endif

// ---------------------------------------------------------------------------
// AudioStream
// ---------------------------------------------------------------------------

constexpr uint64_t POLYPHONIC_ID_MASK = 0xFFFFFFFF;
constexpr uint64_t POLYPHONIC_INDEX_SHIFT = 32;

AudioStream::AudioStream(Kind p_kind) : kind(p_kind)
{
	switch (kind) {
	case KIND_GENERATOR:
		gen_data = memnew(GeneratorData);
		break;
	case KIND_POLYPHONIC:
		poly_data = memnew(PolyphonicData);
		break;
	case KIND_WAV:
		wav_data = memnew(WAVData);
		break;
	case KIND_MP3:
	case KIND_OGG_VORBIS:
		_init_compressed_data();
		break;
	case KIND_INTERACTIVE:
		_init_interactive_data();
		break;
	case KIND_EMPTY:
	default:
		break;
	}
}

AudioStream::~AudioStream()
{
	if (gen_data) {
		memdelete(gen_data);
		gen_data = nullptr;
	}
	if (poly_data) {
		memdelete(poly_data);
		poly_data = nullptr;
	}
	if (wav_data) {
		memdelete(wav_data);
		wav_data = nullptr;
	}
	if (comp_data) {
		_free_compressed_data();
	}
	if (inter_data) {
		_free_interactive_data();
	}
}

void AudioStream::tag_used(float p_offset)
{
	if (tagged_frame != AudioServer::get_mixed_frames()) {
		offset_count = 0;
		tagged_frame = AudioServer::get_mixed_frames();
	}
	if (offset_count < MAX_TAGGED_OFFSETS) {
		tagged_offsets[offset_count++] = p_offset;
	}
}

uint64_t AudioStream::get_tagged_frame() const { return tagged_frame; }

uint32_t AudioStream::get_tagged_frame_count() const { return offset_count; }

float AudioStream::get_tagged_frame_offset(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, MAX_TAGGED_OFFSETS, 0);
	return tagged_offsets[p_index];
}

String AudioStream::get_stream_name() const { return ""; }

bool AudioStream::can_be_sampled() const
{
	return kind == KIND_WAV || kind == KIND_MP3 || kind == KIND_OGG_VORBIS;
}

bool AudioStream::is_meta_stream() const
{
	return kind == KIND_POLYPHONIC || kind == KIND_INTERACTIVE;
}

Ref<AudioSample> AudioStream::generate_sample() const
{
	if (kind == KIND_OGG_VORBIS) {
		return Ref<AudioSample>();
	}
	Ref<AudioSample> sample = memnew(AudioSample);
	if (kind == KIND_MP3) {
		sample->loop_mode = has_loop()
			? AudioSample::LoopMode::LOOP_FORWARD
			: AudioSample::LoopMode::LOOP_DISABLED;
		sample->loop_begin = (int)get_loop_offset();
		sample->loop_end = 0;
	}
	return sample;
}

double AudioStream::get_bpm() const
{
	if (kind == KIND_MP3 || kind == KIND_OGG_VORBIS) {
		return _get_compressed_bpm();
	}
	if (kind == KIND_INTERACTIVE) {
		return _get_interactive_bpm();
	}
	return 0.0;
}

bool AudioStream::has_loop() const
{
	if (kind == KIND_MP3 || kind == KIND_OGG_VORBIS) {
		return _has_compressed_loop();
	}
	if (kind == KIND_INTERACTIVE) {
		return _has_interactive_loop();
	}
	return false;
}

int AudioStream::get_bar_beats() const
{
	if (kind == KIND_MP3 || kind == KIND_OGG_VORBIS) {
		return _get_compressed_bar_beats();
	}
	if (kind == KIND_INTERACTIVE) {
		return _get_interactive_bar_beats();
	}
	return 4;
}

int AudioStream::get_beat_count() const
{
	if (kind == KIND_MP3 || kind == KIND_OGG_VORBIS) {
		return _get_compressed_beat_count();
	}
	if (kind == KIND_INTERACTIVE) {
		return _get_interactive_beat_count();
	}
	return 0;
}

double AudioStream::get_length() const
{
	switch (kind) {
	case KIND_POLYPHONIC:
		if (poly_data && poly_data->mode == MODE_RANDOMIZER && poly_data->last_playback.is_valid()) {
			return poly_data->last_playback->get_length();
		}
		return 0.0;
	case KIND_WAV: {
		if (!wav_data || wav_data->mix_rate == 0) {
			return 0.0;
		}
		uint64_t len = wav_data->data.size();
		switch (wav_data->format) {
		case FORMAT_8_BITS:
			len /= 1;
			break;
		case FORMAT_16_BITS:
			len /= 2;
			break;
		case FORMAT_IMA_ADPCM:
			len *= 2;
			break;
		case FORMAT_QOA: {
			qoa_desc desc = {};
			qoa_decode_header(wav_data->data.ptr(), len, &desc);
			len = desc.samples * desc.channels;
		} break;
		}
		if (wav_data->stereo) {
			len /= 2;
		}
		return double(len) / wav_data->mix_rate;
	}
	case KIND_MP3:
	case KIND_OGG_VORBIS:
		return _get_compressed_length();
	case KIND_INTERACTIVE:
		return _get_interactive_length();
	case KIND_GENERATOR:
	case KIND_EMPTY:
	default:
		return 0.0;
	}
}

bool AudioStream::is_monophonic() const
{
	switch (kind) {
	case KIND_GENERATOR:
		return true;
	case KIND_POLYPHONIC:
		if (poly_data && poly_data->mode == MODE_RANDOMIZER) {
			for (const PolyphonicData::PoolEntry& entry : poly_data->audio_stream_pool) {
				if (entry.first.is_valid() && entry.first->is_monophonic()) {
					return true;
				}
			}
			return false;
		}
		return true;
	default:
		return false;
	}
}

Ref<AudioStreamPlayback> AudioStream::instantiate_playback()
{
	switch (kind) {
	case KIND_GENERATOR: {
		ERR_FAIL_COND_V(!gen_data, Ref<AudioStreamPlayback>());
		Ref<AudioStreamPlayback> playback;
		playback.instantiate(AudioStreamPlayback::KIND_GENERATOR);
		playback->gen_state->generator = Ref<AudioStream>(this);
		gen_data->playbacks.insert(playback.ptr());
		if (gen_data->source_mode == SOURCE_BUFFER) {
			uint32_t target_buffer_size = _get_target_rate() * gen_data->buffer_len;
			playback->gen_state->buffer.resize(Math::nearest_shift(target_buffer_size));
			playback->gen_state->buffer.clear();
		}
		return playback;
	}
	case KIND_POLYPHONIC: {
		ERR_FAIL_COND_V(!poly_data, Ref<AudioStreamPlayback>());
		if (poly_data->mode == MODE_RANDOMIZER) {
			switch (poly_data->playback_mode) {
			case PLAYBACK_RANDOM:
				return _instance_playback_random();
			case PLAYBACK_RANDOM_NO_REPEATS:
				return _instance_playback_no_repeats();
			case PLAYBACK_SEQUENTIAL:
				return _instance_playback_sequential();
			default:
				ERR_FAIL_V_MSG(nullptr, "Unhandled playback mode.");
			}
		}
		Ref<AudioStreamPlayback> playback;
		playback.instantiate(AudioStreamPlayback::KIND_POLYPHONIC);
		playback->poly_state->mode = MODE_POLYPHONIC;
		playback->poly_state->parent_stream = Ref<AudioStream>(this);
		playback->poly_state->streams.resize(poly_data->polyphony);
		return playback;
	}
	case KIND_WAV: {
		ERR_FAIL_COND_V(!wav_data, Ref<AudioStreamPlayback>());
		Ref<AudioStreamPlayback> sample;
		sample.instantiate(AudioStreamPlayback::KIND_WAV);
		sample->wav_state->base = Ref<AudioStream>(this);
		if (wav_data->format == FORMAT_QOA) {
			uint32_t ffp = qoa_decode_header(
				wav_data->data.ptr(), wav_data->data.size(), &sample->wav_state->qoa_desc_val);
			ERR_FAIL_COND_V(ffp != 8, Ref<AudioStreamPlayback>());
			sample->wav_state->qoa_frame_len = qoa_max_frame_size(&sample->wav_state->qoa_desc_val);
			uint32_t samples_len =
				MIN(sample->wav_state->qoa_desc_val.samples + 1, (uint32_t)QOA_FRAME_LEN);
			uint32_t dec_len = sample->wav_state->qoa_desc_val.channels * samples_len;
			sample->wav_state->qoa_dec.resize(dec_len);
		}
		return sample;
	}
	case KIND_MP3:
	case KIND_OGG_VORBIS:
		return _instantiate_compressed_playback();
	case KIND_INTERACTIVE:
		return _instantiate_interactive_playback();
	case KIND_EMPTY:
	default:
		return Ref<AudioStreamPlayback>();
	}
}

void AudioStream::set_mix_rate(float p_mix_rate)
{
	if (kind == KIND_GENERATOR && gen_data) {
		gen_data->mix_rate = p_mix_rate;
	} else if (kind == KIND_WAV && wav_data) {
		ERR_FAIL_COND(p_mix_rate <= 0.0f);
		wav_data->mix_rate = (uint32_t)p_mix_rate;
	}
}

float AudioStream::get_mix_rate() const
{
	if (kind == KIND_GENERATOR && gen_data) {
		return gen_data->mix_rate;
	}
	if (kind == KIND_WAV && wav_data) {
		return (float)wav_data->mix_rate;
	}
	return 44100.0f;
}

void AudioStream::set_data(const Vector<uint8_t>& p_data)
{
	if (kind == KIND_WAV && wav_data) {
		AudioServer::lock();
		wav_data->data = p_data;
		AudioServer::unlock();
	} else if (kind == KIND_MP3) {
		_set_mp3_data(p_data);
	}
}

Vector<uint8_t> AudioStream::get_data() const
{
	if (kind == KIND_WAV && wav_data) {
		return Vector<uint8_t>(wav_data->data);
	}
	if (kind == KIND_MP3) {
		return _get_mp3_data();
	}
	return Vector<uint8_t>();
}

void AudioStream::set_loop(bool p_enable)
{
	if (kind == KIND_MP3 || kind == KIND_OGG_VORBIS) {
		_set_compressed_loop(p_enable);
	} else if (kind == KIND_INTERACTIVE) {
		_set_interactive_loop(p_enable);
	}
}

///////////////////////////////////////
// KIND_GENERATOR

void AudioStream::set_source_mode(SourceMode p_mode)
{
	ERR_FAIL_COND(!gen_data);
	ERR_FAIL_UNSIGNED_INDEX(p_mode, 2);
	if (gen_data->source_mode == p_mode) {
		return;
	}
	AudioServer::lock();
	gen_data->source_mode = p_mode;
	for (AudioStreamPlayback* pb : gen_data->playbacks) {
		pb->stop();
		if (gen_data->source_mode == SOURCE_BUFFER && pb->gen_state &&
			pb->gen_state->buffer.size() == 0) {
			uint32_t target_buffer_size = _get_target_rate() * gen_data->buffer_len;
			pb->gen_state->buffer.resize(Math::nearest_shift(target_buffer_size));
			pb->gen_state->buffer.clear();
		}
	}
	AudioServer::unlock();
}

AudioStream::SourceMode AudioStream::get_source_mode() const
{
	return gen_data ? gen_data->source_mode : SOURCE_BUFFER;
}

void AudioStream::set_mix_rate_mode(GeneratorMixRate p_mix_rate_mode)
{
	ERR_FAIL_COND(!gen_data);
	ERR_FAIL_INDEX(p_mix_rate_mode, MIX_RATE_MAX);
	gen_data->mix_rate_mode = p_mix_rate_mode;
}

AudioStream::GeneratorMixRate AudioStream::get_mix_rate_mode() const
{
	return gen_data ? gen_data->mix_rate_mode : MIX_RATE_CUSTOM;
}

void AudioStream::set_buffer_length(float p_seconds)
{
	if (gen_data) {
		gen_data->buffer_len = p_seconds;
	}
}

float AudioStream::get_buffer_length() const
{
	return gen_data ? gen_data->buffer_len : 0.5f;
}

float AudioStream::_get_target_rate() const
{
	if (!gen_data) {
		return 44100.0f;
	}
	switch (gen_data->mix_rate_mode) {
	case MIX_RATE_OUTPUT:
		return AudioServer::get_mix_rate();
	case MIX_RATE_INPUT:
		return AudioServer::get_input_mix_rate();
	default:
		return gen_data->mix_rate;
	}
}

void AudioStream::set_polyphonic_mode(PolyphonicMode p_mode)
{
	ERR_FAIL_COND(!poly_data);
	ERR_FAIL_UNSIGNED_INDEX(p_mode, 2);
	poly_data->mode = p_mode;
}

AudioStream::PolyphonicMode AudioStream::get_polyphonic_mode() const
{
	return poly_data ? poly_data->mode : MODE_POLYPHONIC;
}

void AudioStream::set_polyphony(int p_voices)
{
	ERR_FAIL_COND(!poly_data);
	ERR_FAIL_COND(p_voices < 0 || p_voices > 128);
	poly_data->polyphony = p_voices;
}

int AudioStream::get_polyphony() const
{
	return poly_data ? poly_data->polyphony : 32;
}

void AudioStream::add_stream(int p_index, Ref<AudioStream> p_stream, float p_weight)
{
	ERR_FAIL_COND(!poly_data);
	if (p_index < 0) {
		p_index = poly_data->audio_stream_pool.size();
	}
	ERR_FAIL_COND(p_index > poly_data->audio_stream_pool.size());
	poly_data->audio_stream_pool.insert(p_index, PolyphonicData::PoolEntry(p_stream, p_weight));
}

void AudioStream::move_stream(int p_index_from, int p_index_to)
{
	ERR_FAIL_COND(!poly_data);
	ERR_FAIL_INDEX(p_index_from, poly_data->audio_stream_pool.size());
	if (p_index_to < 0) {
		p_index_to = poly_data->audio_stream_pool.size() - 1;
	}
	ERR_FAIL_INDEX(p_index_to, poly_data->audio_stream_pool.size());
	PolyphonicData::PoolEntry entry = poly_data->audio_stream_pool[p_index_from];
	poly_data->audio_stream_pool.remove_at(p_index_from);
	poly_data->audio_stream_pool.insert(p_index_to, entry);
}

void AudioStream::remove_stream(int p_index)
{
	ERR_FAIL_COND(!poly_data);
	ERR_FAIL_INDEX(p_index, poly_data->audio_stream_pool.size());
	poly_data->audio_stream_pool.remove_at(p_index);
}

void AudioStream::set_stream(int p_index, Ref<AudioStream> p_stream)
{
	ERR_FAIL_COND(!poly_data);
	ERR_FAIL_INDEX(p_index, poly_data->audio_stream_pool.size());
	poly_data->audio_stream_pool.write[p_index].first = p_stream;
}

Ref<AudioStream> AudioStream::get_stream(int p_index) const
{
	ERR_FAIL_COND_V(!poly_data, nullptr);
	ERR_FAIL_INDEX_V(p_index, poly_data->audio_stream_pool.size(), nullptr);
	return poly_data->audio_stream_pool[p_index].first;
}

void AudioStream::set_stream_probability_weight(int p_index, float p_weight)
{
	ERR_FAIL_COND(!poly_data);
	ERR_FAIL_INDEX(p_index, poly_data->audio_stream_pool.size());
	poly_data->audio_stream_pool.write[p_index].second = p_weight;
}

float AudioStream::get_stream_probability_weight(int p_index) const
{
	ERR_FAIL_COND_V(!poly_data, 0.0f);
	ERR_FAIL_INDEX_V(p_index, poly_data->audio_stream_pool.size(), 0.0f);
	return poly_data->audio_stream_pool[p_index].second;
}

void AudioStream::set_streams_count(int p_count)
{
	ERR_FAIL_COND(!poly_data);
	int prev = poly_data->audio_stream_pool.size();
	poly_data->audio_stream_pool.resize(p_count);
	for (int i = prev; i < p_count; i++) {
		poly_data->audio_stream_pool.write[i].second = 1.0f;
	}
}

int AudioStream::get_streams_count() const
{
	return poly_data ? poly_data->audio_stream_pool.size() : 0;
}

void AudioStream::set_random_pitch(float p_pitch)
{
	if (poly_data) {
		poly_data->random_pitch_scale = MAX(1.0f, p_pitch);
	}
}

float AudioStream::get_random_pitch() const
{
	return poly_data ? poly_data->random_pitch_scale : 1.0f;
}

void AudioStream::set_random_pitch_semitones(float p_semitones)
{
	if (poly_data) {
		poly_data->random_pitch_scale = powf(2.0f, p_semitones * 0.08333333f);
	}
}

float AudioStream::get_random_pitch_semitones() const
{
	return poly_data ? (12.0f * log2f(MAX(1.0f, poly_data->random_pitch_scale))) : 0.0f;
}

void AudioStream::set_random_volume_offset_db(float p_volume_offset_db)
{
	if (poly_data) {
		poly_data->random_volume_offset_db = MAX(0.0f, p_volume_offset_db);
	}
}

float AudioStream::get_random_volume_offset_db() const
{
	return poly_data ? poly_data->random_volume_offset_db : 0.0f;
}

void AudioStream::set_playback_mode(RandomizerPlaybackMode p_playback_mode)
{
	if (poly_data) {
		poly_data->playback_mode = p_playback_mode;
	}
}

AudioStream::RandomizerPlaybackMode AudioStream::get_playback_mode() const
{
	return poly_data ? poly_data->playback_mode : PLAYBACK_RANDOM_NO_REPEATS;
}

Ref<AudioStreamPlayback> AudioStream::_instance_playback_random()
{
	Ref<AudioStreamPlayback> playback;
	playback.instantiate(AudioStreamPlayback::KIND_POLYPHONIC);
	playback->poly_state->mode = MODE_RANDOMIZER;
	playback->poly_state->parent_stream = Ref<AudioStream>(this);
	poly_data->playbacks.insert(playback.ptr());

	double total_weight = 0.0;
	Vector<PolyphonicData::PoolEntry> local_pool;
	for (const PolyphonicData::PoolEntry& entry : poly_data->audio_stream_pool) {
		if (entry.first.is_valid() && entry.second > 0) {
			local_pool.push_back(entry);
			total_weight += entry.second;
		}
	}
	if (local_pool.is_empty()) {
		return playback;
	}
	double chosen_cumulative_weight = Math::random(0.0, total_weight);
	double cumulative_weight = 0.0;
	for (PolyphonicData::PoolEntry& entry : local_pool) {
		cumulative_weight += entry.second;
		if (cumulative_weight > chosen_cumulative_weight) {
			playback->poly_state->randomizer_playback = entry.first->instantiate_playback();
			poly_data->last_playback = entry.first;
			break;
		}
	}
	if (playback->poly_state->randomizer_playback.is_null()) {
		poly_data->last_playback = local_pool[local_pool.size() - 1].first;
		playback->poly_state->randomizer_playback =
			local_pool.write[local_pool.size() - 1].first->instantiate_playback();
	}
	return playback;
}

Ref<AudioStreamPlayback> AudioStream::_instance_playback_no_repeats()
{
	double total_weight = 0.0;
	Vector<PolyphonicData::PoolEntry> local_pool;
	for (const PolyphonicData::PoolEntry& entry : poly_data->audio_stream_pool) {
		if (entry.first == poly_data->last_playback) {
			continue;
		}
		if (entry.first.is_valid() && entry.second > 0) {
			local_pool.push_back(entry);
			total_weight += entry.second;
		}
	}
	if (local_pool.is_empty()) {
		return _instance_playback_random();
	}

	Ref<AudioStreamPlayback> playback;
	playback.instantiate(AudioStreamPlayback::KIND_POLYPHONIC);
	playback->poly_state->mode = MODE_RANDOMIZER;
	playback->poly_state->parent_stream = Ref<AudioStream>(this);
	poly_data->playbacks.insert(playback.ptr());

	double chosen_cumulative_weight = Math::random(0.0, total_weight);
	double cumulative_weight = 0.0;
	for (PolyphonicData::PoolEntry& entry : local_pool) {
		cumulative_weight += entry.second;
		if (cumulative_weight > chosen_cumulative_weight) {
			poly_data->last_playback = entry.first;
			playback->poly_state->randomizer_playback = entry.first->instantiate_playback();
			break;
		}
	}
	if (playback->poly_state->randomizer_playback.is_null()) {
		poly_data->last_playback = local_pool[local_pool.size() - 1].first;
		playback->poly_state->randomizer_playback =
			local_pool.write[local_pool.size() - 1].first->instantiate_playback();
	}
	return playback;
}

Ref<AudioStreamPlayback> AudioStream::_instance_playback_sequential()
{
	Ref<AudioStreamPlayback> playback;
	playback.instantiate(AudioStreamPlayback::KIND_POLYPHONIC);
	playback->poly_state->mode = MODE_RANDOMIZER;
	playback->poly_state->parent_stream = Ref<AudioStream>(this);
	poly_data->playbacks.insert(playback.ptr());

	Vector<Ref<AudioStream>> local_pool;
	for (const PolyphonicData::PoolEntry& entry : poly_data->audio_stream_pool) {
		if (entry.first.is_null()) {
			continue;
		}
		if (local_pool.has(entry.first)) {
			WARN_PRINT("Duplicate stream in sequential playback pool");
			continue;
		}
		local_pool.push_back(entry.first);
	}
	if (local_pool.is_empty()) {
		return playback;
	}
	bool found_last_stream = false;
	for (Ref<AudioStream>& entry : local_pool) {
		if (found_last_stream) {
			poly_data->last_playback = entry;
			playback->poly_state->randomizer_playback = entry->instantiate_playback();
			break;
		}
		if (entry == poly_data->last_playback) {
			found_last_stream = true;
		}
	}
	if (playback->poly_state->randomizer_playback.is_null()) {
		poly_data->last_playback = local_pool[0];
		playback->poly_state->randomizer_playback = local_pool.write[0]->instantiate_playback();
	}
	return playback;
}

// ---------------------------------------------------------------------------
// AudioStreamPlayback
// ---------------------------------------------------------------------------

PackedVector2Array AudioStreamPlayback::_mix_audio_bind(float p_rate_scale, int p_frames)
{
	Vector<AudioFrame> frames = mix_audio(p_rate_scale, p_frames);

	PackedVector2Array res;
	res.resize(frames.size());

	Vector2* res_ptrw = res.ptrw();
	for (int i = 0; i < frames.size(); i++) {
		res_ptrw[i] = Vector2(frames[i].left, frames[i].right);
	}

	return res;
}

Vector<AudioFrame> AudioStreamPlayback::mix_audio(float p_rate_scale, int p_frames)
{
	Vector<AudioFrame> res;
	res.resize(p_frames);

	int frames = mix(res.ptrw(), p_rate_scale, p_frames);
	res.resize(frames);

	return res;
}

void AudioStreamPlayback::start_playback(double p_from_pos) { start(p_from_pos); }

void AudioStreamPlayback::stop_playback() { stop(); }

void AudioStreamPlayback::seek_playback(double p_time) { seek(p_time); }

void AudioStreamPlayback::set_sample_playback(const Ref<AudioSamplePlayback>& p_playback)
{
	sample_playback = p_playback;
	if (sample_playback.is_valid()) {
		sample_playback->stream_playback = Ref<AudioStreamPlayback>(this);
	}
}

AudioStreamPlayback::AudioStreamPlayback(Kind p_kind) : kind(p_kind)
{
	switch (kind) {
	case KIND_GENERATOR:
		gen_state = memnew(GeneratorState);
		break;
	case KIND_POLYPHONIC:
		poly_state = memnew(PolyphonicState);
		break;
	case KIND_WAV:
		wav_state = memnew(WAVState);
		break;
	case KIND_COMPRESSED:
		_init_compressed_state();
		break;
	case KIND_INTERACTIVE:
		_init_interactive_state();
		break;
	case KIND_EMPTY:
	default:
		break;
	}
}

AudioStreamPlayback::~AudioStreamPlayback()
{
	if (sample_playback.is_valid() && likely(AudioServer::is_initialized())) {
		AudioServer::stop_sample_playback(sample_playback);
	}
	if (gen_state) {
		if (gen_state->generator.is_valid() && gen_state->generator->gen_data) {
			gen_state->generator->gen_data->playbacks.erase(this);
		}
		stop();
		memdelete(gen_state);
		gen_state = nullptr;
	}
	if (poly_state) {
		if (poly_state->mode == AudioStream::MODE_RANDOMIZER &&
			poly_state->parent_stream.is_valid() && poly_state->parent_stream->poly_data) {
			poly_state->parent_stream->poly_data->playbacks.erase(this);
		}
		memdelete(poly_state);
		poly_state = nullptr;
	}
	if (wav_state) {
		memdelete(wav_state);
		wav_state = nullptr;
	}
	if (comp_state) {
		_free_compressed_state();
	}
	if (inter_state) {
		_free_interactive_state();
	}
}

void AudioStreamPlayback::begin_resample()
{
	internal_buffer[0] = AudioFrame(0.0, 0.0);
	internal_buffer[1] = AudioFrame(0.0, 0.0);
	internal_buffer[2] = AudioFrame(0.0, 0.0);
	internal_buffer[3] = AudioFrame(0.0, 0.0);
	_mix_internal(internal_buffer + 4, INTERNAL_BUFFER_LEN);
	mix_offset = 0;
}

int AudioStreamPlayback::_mix_resampled(AudioFrame* p_buffer, float p_rate_scale, int p_frames)
{
	float srate = get_stream_sampling_rate();
	if (srate <= 0.0f) {
		return 0;
	}
	float target_rate = AudioServer::get_mix_rate();
	float playback_speed_scale = AudioServer::get_playback_speed_scale();

	uint64_t mix_increment = uint64_t(
		((srate * p_rate_scale * playback_speed_scale) / double(target_rate)) *
		double(FP_LEN));

	int mixed_frames_total = -1;

	int i;
	for (i = 0; i < p_frames; i++) {
		uint32_t idx = CUBIC_INTERP_HISTORY + uint32_t(mix_offset >> FP_BITS);
		float mu = (mix_offset & FP_MASK) / float(FP_LEN);
		AudioFrame y0 = internal_buffer[idx - 3];
		AudioFrame y1 = internal_buffer[idx - 2];
		AudioFrame y2 = internal_buffer[idx - 1];
		AudioFrame y3 = internal_buffer[idx - 0];

		if (idx >= internal_buffer_end && mixed_frames_total == -1) {
			mixed_frames_total = i;
		}

		float mu2 = mu * mu;
		float h11 = mu2 * (mu - 1);
		float z = mu2 - h11;
		float h01 = z - h11;
		float h10 = mu - z;

		p_buffer[i] = y1 + (y2 - y1) * h01 + ((y2 - y0) * h10 + (y3 - y1) * h11) * 0.5;

		mix_offset += mix_increment;

		while ((mix_offset >> FP_BITS) >= INTERNAL_BUFFER_LEN) {
			internal_buffer[0] = internal_buffer[INTERNAL_BUFFER_LEN + 0];
			internal_buffer[1] = internal_buffer[INTERNAL_BUFFER_LEN + 1];
			internal_buffer[2] = internal_buffer[INTERNAL_BUFFER_LEN + 2];
			internal_buffer[3] = internal_buffer[INTERNAL_BUFFER_LEN + 3];
			int mixed_frames = _mix_internal(internal_buffer + 4, INTERNAL_BUFFER_LEN);
			if (mixed_frames != INTERNAL_BUFFER_LEN) {
				internal_buffer_end = mixed_frames;
			} else {
				internal_buffer_end = (unsigned int)-1;
			}
			mix_offset -= (INTERNAL_BUFFER_LEN << FP_BITS);
		}
	}
	if (mixed_frames_total == -1 && i == p_frames) {
		mixed_frames_total = p_frames;
	}
	return mixed_frames_total;
}

int AudioStreamPlayback::_mix_internal(AudioFrame* p_buffer, int p_frames)
{
	switch (kind) {
	case KIND_GENERATOR: {
		if (!gen_state || !gen_state->active || gen_state->generator.is_null() ||
			!gen_state->generator->gen_data) {
			return 0;
		}
		if (gen_state->generator->gen_data->source_mode == AudioStream::SOURCE_MICROPHONE) {
			return 0;
		}
		int read_amount = MIN(p_frames, gen_state->buffer.data_left());
		gen_state->buffer.read(p_buffer, read_amount);
		if (read_amount < p_frames) {
			for (int i = read_amount; i < p_frames; i++) {
				p_buffer[i] = AudioFrame(0, 0);
			}
			gen_state->skips++;
		}
		gen_state->mixed += p_frames / gen_state->generator->_get_target_rate();
		return p_frames;
	}
	case KIND_WAV:
		return _mix_wav_internal(p_buffer, p_frames);
	case KIND_COMPRESSED:
		return _mix_compressed_internal(p_buffer, p_frames);
	default:
		return 0;
	}
}

float AudioStreamPlayback::get_stream_sampling_rate() const
{
	switch (kind) {
	case KIND_GENERATOR: {
		if (!gen_state || gen_state->generator.is_null() || !gen_state->generator->gen_data) {
			return 44100.0f;
		}
		if (gen_state->generator->gen_data->source_mode == AudioStream::SOURCE_MICROPHONE) {
			return AudioDriverManager::get_active_driver()->get_input_mix_rate();
		}
		return gen_state->generator->_get_target_rate();
	}
	case KIND_WAV:
		return (wav_state && wav_state->base.is_valid() && wav_state->base->wav_data)
			? (float)wav_state->base->wav_data->mix_rate
			: 0.0f;
	case KIND_COMPRESSED:
		return _get_compressed_sampling_rate();
	default:
		return 0.0f;
	}
}

int AudioStreamPlayback::mix(AudioFrame* p_buffer, float p_rate_scale, int p_frames)
{
	switch (kind) {
	case KIND_GENERATOR:
	case KIND_WAV:
	case KIND_COMPRESSED:
		return _mix_resampled(p_buffer, p_rate_scale, p_frames);
	case KIND_INTERACTIVE:
		return _mix_interactive(p_buffer, p_rate_scale, p_frames);
	case KIND_POLYPHONIC: {
		if (!poly_state) {
			return 0;
		}
		if (poly_state->mode == AudioStream::MODE_RANDOMIZER) {
			if (poly_state->randomizer_playing.is_valid()) {
				int mixed_samples = poly_state->randomizer_playing->mix(
					p_buffer, p_rate_scale * poly_state->pitch_scale, p_frames);
				for (int samp = 0; samp < mixed_samples; samp++) {
					p_buffer[samp] *= poly_state->volume_scale;
				}
				return mixed_samples;
			}
			for (int i = 0; i < p_frames; i++) {
				p_buffer[i] = AudioFrame(0, 0);
			}
			return p_frames;
		}

		if (!poly_state->active) {
			return 0;
		}

		for (int i = 0; i < p_frames; i++) {
			p_buffer[i] = AudioFrame(0, 0);
		}

		for (PolyphonicVoice& s : poly_state->streams) {
			if (!s.active.is_set()) {
				continue;
			}

			if (s.stream_playback->get_is_sample()) {
				if (s.finish_request.is_set()) {
					s.active.clear();
					AudioServer::stop_sample_playback(s.stream_playback->get_sample_playback());
				}
				continue;
			}

			float volume_db = s.volume_db;
			float next_volume = Math::db_to_linear(volume_db);
			s.prev_volume_db = volume_db;

			if (s.finish_request.is_set()) {
				if (s.pending_play.is_set()) {
					s.active.clear();
					continue;
				}
				next_volume = 0;
			}

			if (s.pending_play.is_set()) {
				s.stream_playback->start(s.play_offset);
				s.pending_play.clear();
			}
			float prev_volume = Math::db_to_linear(s.prev_volume_db);
			float volume_inc = (next_volume - prev_volume) / float(p_frames);

			int todo = p_frames;
			int offset = 0;
			float volume = prev_volume;
			bool stream_done = false;

			while (todo) {
				int to_mix = MIN(todo, int(INTERNAL_BUFFER_LEN));
				int mixed = s.stream_playback->mix(
					poly_state->mix_buffer, p_rate_scale * s.pitch_scale, to_mix);

				for (int i = 0; i < to_mix; i++) {
					p_buffer[offset + i] += poly_state->mix_buffer[i] * volume;
					volume += volume_inc;
				}

				if (mixed < to_mix) {
					s.active.clear();
					stream_done = true;
					break;
				}

				todo -= to_mix;
				offset += to_mix;
			}

			if (!stream_done && s.finish_request.is_set()) {
				s.active.clear();
			}
		}

		return p_frames;
	}
	case KIND_EMPTY:
	default:
		return _mix_resampled(p_buffer, p_rate_scale, p_frames);
	}
}

void AudioStreamPlayback::start(double p_from_pos)
{
	switch (kind) {
	case KIND_GENERATOR: {
		if (!gen_state) {
			return;
		}
		if (gen_state->generator.is_valid() && gen_state->generator->gen_data &&
			gen_state->generator->gen_data->source_mode == AudioStream::SOURCE_MICROPHONE) {
			if (gen_state->active) {
				return;
			}
			gen_state->input_ofs = 0;
			if (AudioServer::set_input_device_active(true) == OK) {
				gen_state->active = true;
				gen_state->using_microphone = true;
				begin_resample();
			}
			return;
		}
		if (gen_state->mixed == 0.0f) {
			begin_resample();
		}
		gen_state->skips = 0;
		gen_state->active = true;
		gen_state->mixed = 0.0f;
	} break;
	case KIND_POLYPHONIC: {
		if (!poly_state) {
			return;
		}
		if (poly_state->mode == AudioStream::MODE_RANDOMIZER) {
			poly_state->randomizer_playing = poly_state->randomizer_playback;
			if (poly_state->parent_stream.is_valid() && poly_state->parent_stream->poly_data) {
				const AudioStream::PolyphonicData& pd = *poly_state->parent_stream->poly_data;
				float range_from = Math::log(1.0f / pd.random_pitch_scale);
				float range_to = Math::log(pd.random_pitch_scale);
				poly_state->pitch_scale = Math::exp(range_from + Math::randf() * (range_to - range_from));

				float vol_from = -pd.random_volume_offset_db;
				float vol_to = pd.random_volume_offset_db;
				float volume_offset_db = vol_from + Math::randf() * (vol_to - vol_from);
				poly_state->volume_scale = Math::db_to_linear(volume_offset_db);
			} else {
				poly_state->pitch_scale = 1.0f;
				poly_state->volume_scale = 1.0f;
			}
			if (poly_state->randomizer_playing.is_valid()) {
				poly_state->randomizer_playing->start(p_from_pos);
			}
			return;
		}
		if (poly_state->active) {
			stop();
		}
		poly_state->active = true;
	} break;
	case KIND_WAV:
		_start_wav(p_from_pos);
		break;
	case KIND_COMPRESSED:
		_start_compressed(p_from_pos);
		break;
	case KIND_INTERACTIVE:
		_start_interactive(p_from_pos);
		break;
	case KIND_EMPTY:
	default:
		break;
	}
}

void AudioStreamPlayback::stop()
{
	switch (kind) {
	case KIND_GENERATOR:
		if (gen_state && gen_state->active) {
			if (gen_state->using_microphone) {
				AudioServer::set_input_device_active(false);
				gen_state->using_microphone = false;
			}
			gen_state->active = false;
		}
		break;
	case KIND_POLYPHONIC: {
		if (!poly_state) {
			return;
		}
		if (poly_state->mode == AudioStream::MODE_RANDOMIZER) {
			if (poly_state->randomizer_playing.is_valid()) {
				poly_state->randomizer_playing->stop();
			}
			return;
		}
		if (!poly_state->active) {
			return;
		}
		bool locked = false;
		for (PolyphonicVoice& s : poly_state->streams) {
			if (s.active.is_set() && !locked) {
				locked = true;
				AudioServer::lock();
			}
			s.active.clear();
			s.finish_request.clear();
			s.stream_playback.unref();
			s.stream.unref();
		}
		if (locked) {
			AudioServer::unlock();
		}
		poly_state->active = false;
	} break;
	case KIND_WAV:
		if (wav_state) {
			wav_state->active = false;
		}
		break;
	case KIND_COMPRESSED:
		_stop_compressed();
		break;
	case KIND_INTERACTIVE:
		_stop_interactive();
		break;
	case KIND_EMPTY:
	default:
		break;
	}
}

bool AudioStreamPlayback::is_playing() const
{
	switch (kind) {
	case KIND_GENERATOR:
		return gen_state && gen_state->active;
	case KIND_POLYPHONIC:
		if (!poly_state) {
			return false;
		}
		if (poly_state->mode == AudioStream::MODE_RANDOMIZER) {
			return poly_state->randomizer_playing.is_valid() &&
				   poly_state->randomizer_playing->is_playing();
		}
		return poly_state->active;
	case KIND_WAV:
		return wav_state && wav_state->active;
	case KIND_COMPRESSED:
		return _is_compressed_playing();
	case KIND_INTERACTIVE:
		return _is_interactive_playing();
	case KIND_EMPTY:
	default:
		return false;
	}
}

int AudioStreamPlayback::get_loop_count() const
{
	switch (kind) {
	case KIND_POLYPHONIC:
		if (poly_state && poly_state->mode == AudioStream::MODE_RANDOMIZER &&
			poly_state->randomizer_playing.is_valid()) {
			return poly_state->randomizer_playing->get_loop_count();
		}
		return 0;
	case KIND_COMPRESSED:
		return _get_compressed_loop_count();
	case KIND_INTERACTIVE:
		return _get_interactive_loop_count();
	default:
		return 0;
	}
}

double AudioStreamPlayback::get_playback_position() const
{
	switch (kind) {
	case KIND_GENERATOR:
		if (!gen_state) {
			return 0.0;
		}
		if (gen_state->generator.is_valid() && gen_state->generator->gen_data &&
			gen_state->generator->gen_data->source_mode == AudioStream::SOURCE_MICROPHONE) {
			return 0.0;
		}
		return gen_state->mixed;
	case KIND_POLYPHONIC:
		if (poly_state && poly_state->mode == AudioStream::MODE_RANDOMIZER &&
			poly_state->randomizer_playing.is_valid()) {
			return poly_state->randomizer_playing->get_playback_position();
		}
		return 0.0;
	case KIND_WAV:
		return (wav_state && wav_state->base.is_valid() && wav_state->base->wav_data &&
				wav_state->base->wav_data->mix_rate > 0)
			? double(wav_state->offset) / wav_state->base->wav_data->mix_rate
			: 0.0;
	case KIND_COMPRESSED:
		return _get_compressed_playback_position();
	case KIND_INTERACTIVE:
		return _get_interactive_playback_position();
	default:
		return 0.0;
	}
}

void AudioStreamPlayback::seek(double p_time)
{
	switch (kind) {
	case KIND_POLYPHONIC:
		if (poly_state && poly_state->mode == AudioStream::MODE_RANDOMIZER &&
			poly_state->randomizer_playing.is_valid()) {
			poly_state->randomizer_playing->seek(p_time);
		}
		break;
	case KIND_WAV:
		_seek_wav(p_time);
		break;
	case KIND_COMPRESSED:
		_seek_compressed(p_time);
		break;
	case KIND_INTERACTIVE:
		_seek_interactive(p_time);
		break;
	default:
		break;
	}
}

void AudioStreamPlayback::tag_used_streams()
{
	switch (kind) {
	case KIND_GENERATOR:
		if (gen_state && gen_state->generator.is_valid()) {
			gen_state->generator->tag_used(0);
		}
		break;
	case KIND_POLYPHONIC:
		if (!poly_state) {
			return;
		}
		if (poly_state->mode == AudioStream::MODE_RANDOMIZER) {
			Ref<AudioStreamPlayback> p = poly_state->randomizer_playing;
			if (p.is_valid()) {
				p->tag_used_streams();
			}
			if (poly_state->parent_stream.is_valid()) {
				poly_state->parent_stream->tag_used(0);
			}
			return;
		}
		for (PolyphonicVoice& s : poly_state->streams) {
			if (s.active.is_set()) {
				s.stream_playback->tag_used_streams();
			}
		}
		break;
	case KIND_WAV:
		if (wav_state && wav_state->base.is_valid()) {
			wav_state->base->tag_used(get_playback_position());
		}
		break;
	case KIND_COMPRESSED:
		_tag_compressed_streams();
		break;
	case KIND_INTERACTIVE:
		_tag_interactive_streams();
		break;
	default:
		break;
	}
}

bool AudioStreamPlayback::push_frame(const Vector2& p_frame)
{
	if (!gen_state || gen_state->buffer.space_left() < 1) {
		return false;
	}
	AudioFrame f(p_frame);
	gen_state->buffer.write(&f, 1);
	return true;
}

bool AudioStreamPlayback::can_push_buffer(int p_frames) const
{
	return gen_state && gen_state->buffer.space_left() >= p_frames;
}

bool AudioStreamPlayback::push_buffer(const PackedVector2Array& p_frames)
{
	if (!gen_state) {
		return false;
	}
	int to_write = p_frames.size();
	if (gen_state->buffer.space_left() < to_write) {
		return false;
	}

	const Vector2* r = p_frames.ptr();
	if constexpr (sizeof(real_t) == 4) {
		gen_state->buffer.write((const AudioFrame*)r, to_write);
	} else {
		AudioFrame buf[2048];
		int ofs = 0;
		while (to_write) {
			int w = MIN(to_write, 2048);
			for (int i = 0; i < w; i++) {
				buf[i] = AudioFrame(r[i + ofs]);
			}
			gen_state->buffer.write(buf, w);
			ofs += w;
			to_write -= w;
		}
	}
	return true;
}

int AudioStreamPlayback::get_frames_available() const
{
	return gen_state ? gen_state->buffer.space_left() : 0;
}

int AudioStreamPlayback::get_skips() const
{
	return gen_state ? gen_state->skips : 0;
}

void AudioStreamPlayback::clear_buffer()
{
	ERR_FAIL_COND(!gen_state || gen_state->active);
	gen_state->buffer.clear();
	gen_state->mixed = 0.0f;
}

AudioStreamPlayback::PolyphonicID AudioStreamPlayback::play_stream(
	const Ref<AudioStream>& p_stream, float p_from_offset, float p_volume_db, float p_pitch_scale,
	AudioServer::PlaybackType p_playback_type, const String& p_bus)
{
	ERR_FAIL_COND_V(!poly_state || p_stream.is_null(), INVALID_ID);

	AudioServer::PlaybackType pb_type =
		p_playback_type == AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT
			? AudioServer::get_default_playback_type()
			: p_playback_type;

	for (uint32_t i = 0; i < poly_state->streams.size(); i++) {
		PolyphonicVoice& slot = poly_state->streams[i];
		if (slot.active.is_set() && slot.stream_playback->get_is_sample()) {
			Ref<AudioSamplePlayback> active_sample_playback =
				slot.stream_playback->get_sample_playback();
			if (active_sample_playback.is_null() ||
				!AudioServer::is_sample_playback_active(active_sample_playback)) {
				slot.active.clear();
			}
		}

		if (!slot.active.is_set()) {
			slot.stream = p_stream;
			slot.stream_playback = slot.stream->instantiate_playback();
			slot.play_offset = p_from_offset;
			slot.volume_db = p_volume_db;
			slot.prev_volume_db = p_volume_db;
			slot.pitch_scale = p_pitch_scale;
			slot.id = poly_state->id_counter++;
			slot.finish_request.clear();
			slot.pending_play.set();
			slot.active.set();

			if (pb_type == AudioServer::PlaybackType::PLAYBACK_TYPE_SAMPLE &&
				p_stream->can_be_sampled()) {
				slot.stream_playback->set_is_sample(true);
				if (!AudioServer::is_stream_registered_as_sample(p_stream)) {
					AudioServer::register_stream_as_sample(p_stream);
				}
				float linear_volume = Math::db_to_linear(p_volume_db);
				Ref<AudioSamplePlayback> sp;
				sp.instantiate();
				sp->stream = slot.stream;
				sp->offset = p_from_offset;
				sp->volume_vector.resize(4);
				sp->volume_vector.write[0] = AudioFrame(linear_volume, linear_volume);
				sp->volume_vector.write[1] = AudioFrame(linear_volume, 1.0f);
				sp->volume_vector.write[2] = AudioFrame(linear_volume, linear_volume);
				sp->volume_vector.write[3] = AudioFrame(linear_volume, linear_volume);
				sp->bus = p_bus;

				if (slot.stream_playback->get_sample_playback().is_valid()) {
					AudioServer::stop_playback_stream(slot.stream_playback);
				}

				slot.stream_playback->set_sample_playback(sp);
				AudioServer::start_sample_playback(sp);
			}

			return (PolyphonicID(i) << POLYPHONIC_INDEX_SHIFT) | PolyphonicID(slot.id);
		}
	}

	return INVALID_ID;
}

AudioStreamPlayback::PolyphonicVoice* AudioStreamPlayback::_find_polyphonic_stream(int64_t p_id)
{
	if (!poly_state) {
		return nullptr;
	}
	uint32_t index = static_cast<uint64_t>(p_id) >> POLYPHONIC_INDEX_SHIFT;
	if (index >= poly_state->streams.size() || !poly_state->streams[index].active.is_set()) {
		return nullptr;
	}
	int64_t id = static_cast<uint64_t>(p_id) & POLYPHONIC_ID_MASK;
	return (poly_state->streams[index].id == id) ? &poly_state->streams[index] : nullptr;
}

const AudioStreamPlayback::PolyphonicVoice* AudioStreamPlayback::_find_polyphonic_stream(
	int64_t p_id) const
{
	if (!poly_state) {
		return nullptr;
	}
	uint32_t index = static_cast<uint64_t>(p_id) >> POLYPHONIC_INDEX_SHIFT;
	if (index >= poly_state->streams.size() || !poly_state->streams[index].active.is_set()) {
		return nullptr;
	}
	int64_t id = static_cast<uint64_t>(p_id) & POLYPHONIC_ID_MASK;
	return (poly_state->streams[index].id == id) ? &poly_state->streams[index] : nullptr;
}

void AudioStreamPlayback::set_stream_volume(PolyphonicID p_stream_id, float p_volume_db)
{
	if (PolyphonicVoice* s = _find_polyphonic_stream(p_stream_id)) {
		s->volume_db = p_volume_db;
	}
}

void AudioStreamPlayback::set_stream_pitch_scale(PolyphonicID p_stream_id, float p_pitch_scale)
{
	if (PolyphonicVoice* s = _find_polyphonic_stream(p_stream_id)) {
		s->pitch_scale = p_pitch_scale;
	}
}

bool AudioStreamPlayback::is_stream_playing(PolyphonicID p_stream_id) const
{
	return _find_polyphonic_stream(p_stream_id) != nullptr;
}

void AudioStreamPlayback::stop_stream(PolyphonicID p_stream_id)
{
	if (PolyphonicVoice* s = _find_polyphonic_stream(p_stream_id)) {
		s->finish_request.set();
	}
}

// ---------------------------------------------------------------------------
// Compressed Audio Modules (MP3, Ogg, Vorbis)
// ---------------------------------------------------------------------------

#if defined(MODULE_MP3_ENABLED)
#define DR_MP3_FLOAT_OUTPUT
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO

#include <thirdparty/dr_libs/dr_bridge.h>
#include <thirdparty/dr_libs/dr_mp3.h>

void initialize_mp3_module(ModuleInitializationLevel p_level)
{
#ifdef TOOLS_ENABLED
	if (p_level == MODULE_INITIALIZATION_LEVEL_EDITOR) {
		ResourceFormatImporter::add_importer(
			Ref<ResourceImporter>(memnew(ResourceImporter(ResourceImporter::FORMAT_MP3))));
	}
#endif
}

void uninitialize_mp3_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_MP3_ENABLED)

#if defined(MODULE_OGG_ENABLED)
#include <ogg/ogg.h>

class OggPacketSequencePlayback;

class OggPacketSequence : public Resource
{
	friend class OggPacketSequencePlayback;

	// List of pages, each of which is a list of packets on that page. The innermost
	// PackedByteArrays contain complete ogg packets.
	Vector<Vector<PackedByteArray>> page_data;

	// List of the granule position for each page.
	Vector<uint64_t> page_granule_positions;

	// The page after the current last page. Similar semantics to an end() iterator.
	int64_t end_page = 0;

	uint64_t data_version = 0;

	float sampling_rate = 0;
	float length = 0;

protected:

public:
	// Pushes information about all the pages that ended on this page.
	// This should be called for each page, even for pages that no packets ended on.
	void push_page(int64_t p_granule_pos, const Vector<PackedByteArray>& p_data);

	void set_packet_granule_positions(const PackedInt64Array& p_granule_positions);
	PackedInt64Array get_packet_granule_positions() const;

	// Sets a sampling rate associated with this object. OggPacketSequence doesn't understand
	// codecs, so this value is naively stored as a convenience.
	void set_sampling_rate(float p_sampling_rate);

	// Returns a sampling rate previously set by set_sampling_rate().
	float get_sampling_rate() const;

	// Returns a length previously set by set_length().
	float get_length() const;

	// Returns the granule position of the last page in this sequence.
	int64_t get_final_granule_pos() const;

	Ref<OggPacketSequencePlayback> instantiate_playback();

	OggPacketSequence() {}

	virtual ~OggPacketSequence() {}
};

class OggPacketSequencePlayback final
{
	VOLTAIRE_REFCOUNT_BODY(OggPacketSequencePlayback)

private:
	friend class OggPacketSequence;

	Ref<OggPacketSequence> ogg_packet_sequence;

	mutable int64_t page_cursor = 0;
	mutable int32_t packet_cursor = 0;

	mutable ogg_packet* packet;

	uint64_t data_version = 0;

	mutable int64_t packetno = 0;

	// Recursive bisection search for the correct page.
	uint32_t seek_page_internal(
		int64_t granule, uint32_t after_page_inclusive, uint32_t before_page_inclusive);

public:
	// Calling functions must not modify this packet.
	// Returns true on success, false on error or if there is no next packet.
	bool next_ogg_packet(ogg_packet** p_packet) const;

	// Seeks to the page such that the previous page has a granule position less than or equal to
	// this value, and the current page has a granule position greater than this value. Returns true
	// on success, false on failure.
	bool seek_page(int64_t p_granule_pos);

	// Gets the current page number.
	int64_t get_page_number() const;

	// Moves to a specific page in the stream.
	// Returns true on success, false if the page number is out of bounds.
	bool set_page_number(int64_t p_page_number);

	OggPacketSequencePlayback();
	~OggPacketSequencePlayback();
};

void OggPacketSequence::push_page(int64_t p_granule_pos, const Vector<PackedByteArray>& p_data)
{
	Vector<PackedByteArray> data_stored;
	for (int i = 0; i < p_data.size(); i++) {
		data_stored.push_back(p_data[i]);
	}
	page_granule_positions.push_back(p_granule_pos);
	page_data.push_back(data_stored);
	data_version++;
}

void OggPacketSequence::set_packet_granule_positions(const PackedInt64Array& p_granule_positions)
{
	data_version++; // Update the data version so old playbacks know that they can't rely on us
					// anymore.
	page_granule_positions.clear();
	for (int page_idx = 0; page_idx < p_granule_positions.size(); page_idx++) {
		int64_t granule_pos = p_granule_positions[page_idx];
		page_granule_positions.push_back(granule_pos);
	}
}

PackedInt64Array OggPacketSequence::get_packet_granule_positions() const
{
	PackedInt64Array ret;
	for (int64_t granule_pos : page_granule_positions) {
		ret.push_back(granule_pos);
	}
	return ret;
}

void OggPacketSequence::set_sampling_rate(float p_sampling_rate)
{
	sampling_rate = p_sampling_rate;
}

float OggPacketSequence::get_sampling_rate() const { return sampling_rate; }

int64_t OggPacketSequence::get_final_granule_pos() const
{
	if (!page_granule_positions.is_empty()) {
		return page_granule_positions[page_granule_positions.size() - 1];
	}
	return -1;
}

float OggPacketSequence::get_length() const
{
	int64_t granule_pos = get_final_granule_pos();
	if (granule_pos < 0) {
		return 0;
	}
	return granule_pos / sampling_rate;
}

Ref<OggPacketSequencePlayback> OggPacketSequence::instantiate_playback()
{
	Ref<OggPacketSequencePlayback> playback;
	playback.instantiate();
	playback->ogg_packet_sequence = Ref<OggPacketSequence>(this);
	playback->data_version = data_version;

	return playback;
}

bool OggPacketSequencePlayback::next_ogg_packet(ogg_packet** p_packet) const
{
	ERR_FAIL_COND_V(data_version != ogg_packet_sequence->data_version, false);
	ERR_FAIL_COND_V(ogg_packet_sequence->page_data.is_empty(), false);
	ERR_FAIL_COND_V(ogg_packet_sequence->page_granule_positions.is_empty(), false);
	ERR_FAIL_COND_V(page_cursor >= ogg_packet_sequence->page_data.size(), false);

	// Move on to the next page if need be. This happens first to help simplify seek logic.
	while (packet_cursor >= ogg_packet_sequence->page_data[page_cursor].size()) {
		packet_cursor = 0;
		page_cursor++;
		if (page_cursor >= ogg_packet_sequence->page_data.size()) {
			return false;
		}
	}

	ERR_FAIL_COND_V(page_cursor >= ogg_packet_sequence->page_data.size(), false);

	packet->b_o_s = page_cursor == 0 && packet_cursor == 0;
	packet->e_o_s = page_cursor == ogg_packet_sequence->page_data.size() - 1 &&
					packet_cursor == ogg_packet_sequence->page_data[page_cursor].size() - 1;
	packet->granulepos = packet_cursor == ogg_packet_sequence->page_data[page_cursor].size() - 1
							 ? ogg_packet_sequence->page_granule_positions[page_cursor]
							 : -1;
	packet->packetno = packetno++;
	packet->bytes = ogg_packet_sequence->page_data[page_cursor][packet_cursor].size();
	packet->packet =
		(unsigned char*)(ogg_packet_sequence->page_data[page_cursor][packet_cursor].ptr());

	*p_packet = packet;

	packet_cursor++;

	return true;
}

uint32_t OggPacketSequencePlayback::seek_page_internal(
	int64_t granule, uint32_t after_page_inclusive, uint32_t before_page_inclusive)
{
	// FIXME: This function needs better corner case handling.
	if (before_page_inclusive == after_page_inclusive) {
		return before_page_inclusive;
	}
	uint32_t actual_middle_page =
		after_page_inclusive + (before_page_inclusive - after_page_inclusive) / 2;
	// Complicating the bisection search algorithm, the middle page might not have a packet that
	// ends on it, which means it might not have a correct granule position. Find a nearby page that
	// does have a packet ending on it.
	uint32_t bisection_page = -1;
	// Don't include before_page_inclusive because that always succeeds and will cause infinite
	// recursion later.
	for (uint32_t test_page = actual_middle_page; test_page < before_page_inclusive; test_page++) {
		if (ogg_packet_sequence->page_data[test_page].size() > 0) {
			bisection_page = test_page;
			break;
		}
	}
	// Check if we have to go backwards.
	if (bisection_page == (unsigned int)-1) {
		for (uint32_t test_page = actual_middle_page; test_page >= after_page_inclusive;
			 test_page--) {
			if (ogg_packet_sequence->page_data[test_page].size() > 0) {
				bisection_page = test_page;
				break;
			}
		}
	}
	if (bisection_page == (unsigned int)-1) {
		return -1;
	}

	int64_t bisection_granule_pos = ogg_packet_sequence->page_granule_positions[bisection_page];
	if (granule > bisection_granule_pos) {
		return seek_page_internal(granule, bisection_page + 1, before_page_inclusive);
	}
	else {
		return seek_page_internal(granule, after_page_inclusive, bisection_page);
	}
}

bool OggPacketSequencePlayback::seek_page(int64_t p_granule_pos)
{
	int correct_page =
		seek_page_internal(p_granule_pos, 0, ogg_packet_sequence->page_data.size() - 1);
	if (correct_page == -1) {
		return false;
	}

	packet_cursor = 0;
	page_cursor = correct_page;

	// Don't pretend subsequent packets are contiguous with previous ones.
	packetno = 0;

	return true;
}

int64_t OggPacketSequencePlayback::get_page_number() const { return page_cursor; }

bool OggPacketSequencePlayback::set_page_number(int64_t p_page_number)
{
	if (p_page_number >= 0 && p_page_number < ogg_packet_sequence->page_data.size()) {
		page_cursor = p_page_number;
		packet_cursor = 0;
		packetno = 0;
		return true;
	}
	return false;
}

OggPacketSequencePlayback::OggPacketSequencePlayback() { packet = new ogg_packet(); }

OggPacketSequencePlayback::~OggPacketSequencePlayback() { delete packet; }

void initialize_ogg_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

void uninitialize_ogg_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_OGG_ENABLED)

#if defined(MODULE_VORBIS_ENABLED)
#include <ogg/ogg.h>
#include <vorbis/codec.h>

/**
 * Compressed MP3 and Ogg Vorbis stream and playback state.
 */
struct AudioStream::CompressedData
{
	TightLocalVector<uint8_t> mp3_bytes;
	Ref<OggPacketSequence> packet_sequence;
	float sample_rate = 1.0f;
	int channels = 1;
	double length = 0.0;
	bool loop = false;
	double loop_offset = 0.0;
	double bpm = 0.0;
	int beat_count = 0;
	int bar_beats = 4;
};

struct AudioStreamPlayback::CompressedState
{
	enum { FADE_SIZE = 256 };

	bool is_ogg = false;
	uint32_t frames_mixed = 0;
	bool active = false;
	bool looping_override = false;
	bool looping = false;
	int loops = 0;

	AudioFrame loop_fade[FADE_SIZE];
	int loop_fade_remaining = FADE_SIZE;

	Ref<AudioStream> stream;
#if defined(MODULE_MP3_ENABLED)
	drmp3 mp3d = {};
	bool mp3_initialized = false;
#endif
	vorbis_info info = {};
	vorbis_comment comment = {};
	vorbis_dsp_state dsp_state = {};
	vorbis_block block = {};
	bool info_is_allocated = false;
	bool comment_is_allocated = false;
	bool dsp_state_is_allocated = false;
	bool block_is_allocated = false;
	bool ready = false;
	bool have_samples_left = false;
	bool have_packets_left = false;
	Ref<OggPacketSequence> vorbis_data;
	Ref<OggPacketSequencePlayback> vorbis_data_playback;

	bool alloc_vorbis();
	int mix_frames_vorbis(AudioFrame* p_buffer, int p_frames);
};

void AudioStream::_init_compressed_data()
{
	if (!comp_data) {
		comp_data = memnew(CompressedData);
	}
}

void AudioStream::_free_compressed_data()
{
	if (comp_data) {
		memdelete(comp_data);
		comp_data = nullptr;
	}
}

void AudioStream::_set_mp3_data(const Vector<uint8_t>& p_data)
{
	ERR_FAIL_COND(!comp_data);
#if defined(MODULE_MP3_ENABLED)
	drmp3* mp3d = memnew(drmp3);
	int success = drmp3_init_memory(
		mp3d, p_data.ptr(), p_data.size(), (drmp3_allocation_callbacks*)&dr_alloc_calls);
	if (!success || mp3d->sampleRate == 0) {
		memdelete(mp3d);
		ERR_FAIL_MSG("Failed to decode mp3 file. Make sure it is a valid mp3 audio file.");
	}

	comp_data->channels = mp3d->channels;
	comp_data->sample_rate = mp3d->sampleRate;
	comp_data->length = double(drmp3_get_pcm_frame_count(mp3d)) / mp3d->sampleRate;

	drmp3_uninit(mp3d);
	memdelete(mp3d);

	comp_data->mp3_bytes = p_data;
#endif
}

Vector<uint8_t> AudioStream::_get_mp3_data() const
{
	return comp_data ? Vector<uint8_t>(comp_data->mp3_bytes) : Vector<uint8_t>();
}

void AudioStream::_set_compressed_loop(bool p_enable)
{
	if (comp_data) {
		comp_data->loop = p_enable;
	}
}

bool AudioStream::_has_compressed_loop() const
{
	return comp_data && comp_data->loop;
}

void AudioStream::set_loop_offset(double p_seconds)
{
	if (comp_data) {
		comp_data->loop_offset = p_seconds;
	}
}

double AudioStream::get_loop_offset() const
{
	return comp_data ? comp_data->loop_offset : 0.0;
}

void AudioStream::set_bpm(double p_bpm)
{
	ERR_FAIL_COND(!comp_data || p_bpm < 0);
	comp_data->bpm = p_bpm;
	emit_changed();
}

double AudioStream::_get_compressed_bpm() const
{
	return comp_data ? comp_data->bpm : 0.0;
}

void AudioStream::set_beat_count(int p_beat_count)
{
	ERR_FAIL_COND(!comp_data || p_beat_count < 0);
	comp_data->beat_count = p_beat_count;
	emit_changed();
}

int AudioStream::_get_compressed_beat_count() const
{
	return comp_data ? comp_data->beat_count : 0;
}

void AudioStream::set_bar_beats(int p_bar_beats)
{
	ERR_FAIL_COND(!comp_data);
	ERR_FAIL_COND(kind == KIND_OGG_VORBIS ? (p_bar_beats < 2) : (p_bar_beats < 0));
	comp_data->bar_beats = p_bar_beats;
	emit_changed();
}

int AudioStream::_get_compressed_bar_beats() const
{
	return comp_data ? comp_data->bar_beats : 4;
}

double AudioStream::_get_compressed_length() const
{
	if (!comp_data) {
		return 0.0;
	}
	if (kind == KIND_OGG_VORBIS) {
		ERR_FAIL_COND_V(comp_data->packet_sequence.is_null(), 0.0);
		return comp_data->packet_sequence->get_length();
	}
	return comp_data->length;
}

void AudioStream::set_packet_sequence(Ref<OggPacketSequence> p_packet_sequence)
{
	if (comp_data) {
		comp_data->packet_sequence = p_packet_sequence;
	}
}

Ref<OggPacketSequence> AudioStream::get_packet_sequence() const
{
	return comp_data ? comp_data->packet_sequence : Ref<OggPacketSequence>();
}

Ref<AudioStream> AudioStream::load_mp3_from_buffer(const Vector<uint8_t>& p_stream_data)
{
	Ref<AudioStream> mp3_stream;
	mp3_stream.instantiate(KIND_MP3);
	mp3_stream->set_data(p_stream_data);
	ERR_FAIL_COND_V_MSG(mp3_stream->get_data().is_empty(), Ref<AudioStream>(),
		"MP3 decoding failed. Check that your data is a valid MP3 audio stream.");
	return mp3_stream;
}

Ref<AudioStream> AudioStream::load_mp3_from_file(const String& p_path)
{
	const Vector<uint8_t> stream_data = FileAccess::get_file_as_bytes(p_path);
	ERR_FAIL_COND_V_MSG(
		stream_data.is_empty(), Ref<AudioStream>(), vformat("Cannot open file '%s'.", p_path));
	return load_mp3_from_buffer(stream_data);
}

Ref<AudioStream> AudioStream::load_ogg_vorbis_from_buffer(const Vector<uint8_t>& p_stream_data)
{
	Ref<AudioStream> ogg_vorbis_stream;
	ogg_vorbis_stream.instantiate(KIND_OGG_VORBIS);

	Ref<OggPacketSequence> ogg_packet_sequence;
	ogg_packet_sequence.instantiate();

	ogg_stream_state stream_state;
	ogg_sync_state sync_state;
	ogg_page page;
	ogg_packet packet;
	bool initialized_stream = false;

	ogg_sync_init(&sync_state);
	const long OGG_SYNC_BUFFER_SIZE = 8192;
	int err;
	size_t cursor = 0;
	size_t packet_count = 0;
	bool done = false;
	while (!done) {
		err = ogg_sync_check(&sync_state);
		ERR_FAIL_COND_V_MSG(err != 0, Ref<AudioStream>(), "Ogg sync error " + itos(err));
		while (ogg_sync_pageout(&sync_state, &page) != 1) {
			if (cursor >= size_t(p_stream_data.size())) {
				done = true;
				break;
			}
			err = ogg_sync_check(&sync_state);
			ERR_FAIL_COND_V_MSG(err != 0, Ref<AudioStream>(), "Ogg sync error " + itos(err));
			char* sync_buf = ogg_sync_buffer(&sync_state, OGG_SYNC_BUFFER_SIZE);
			err = ogg_sync_check(&sync_state);
			ERR_FAIL_COND_V_MSG(err != 0, Ref<AudioStream>(), "Ogg sync error " + itos(err));
			size_t copy_size = p_stream_data.size() - cursor;
			if (copy_size > OGG_SYNC_BUFFER_SIZE) {
				copy_size = OGG_SYNC_BUFFER_SIZE;
			}
			memcpy(sync_buf, &p_stream_data[cursor], copy_size);
			ogg_sync_wrote(&sync_state, copy_size);
			cursor += copy_size;
			err = ogg_sync_check(&sync_state);
			ERR_FAIL_COND_V_MSG(err != 0, Ref<AudioStream>(), "Ogg sync error " + itos(err));
		}
		if (done) {
			break;
		}
		err = ogg_sync_check(&sync_state);
		ERR_FAIL_COND_V_MSG(err != 0, Ref<AudioStream>(), "Ogg sync error " + itos(err));

		if (!initialized_stream) {
			if (ogg_stream_init(&stream_state, ogg_page_serialno(&page))) {
				ERR_FAIL_V_MSG(
					Ref<AudioStream>(), "Failed allocating memory for Ogg Vorbis stream.");
			}
			initialized_stream = true;
		}
		ogg_stream_pagein(&stream_state, &page);
		err = ogg_stream_check(&stream_state);
		ERR_FAIL_COND_V_MSG(err != 0, Ref<AudioStream>(), "Ogg stream error " + itos(err));
		int desync_iters = 0;

		RBMap<uint64_t, Vector<Vector<uint8_t>>> sorted_packets;
		int64_t granule_pos = 0;

		while (true) {
			err = ogg_stream_packetout(&stream_state, &packet);
			if (err == -1) {
				desync_iters++;
				WARN_PRINT_ONCE("Desync during ogg import.");
				ERR_FAIL_COND_V_MSG(desync_iters > 100, Ref<AudioStream>(),
					"Packet sync issue during Ogg import");
				continue;
			} else if (err == 0) {
				break;
			}
			if (packet_count == 0 && vorbis_synthesis_idheader(&packet) == 0) {
				print_verbose("Found a non-vorbis-header packet in a header position");
				if (initialized_stream) {
					ogg_stream_clear(&stream_state);
					initialized_stream = false;
				}
				break;
			}
			if (packet.granulepos > granule_pos) {
				granule_pos = packet.granulepos;
			}

			if (packet.bytes > 0) {
				PackedByteArray data;
				data.resize(packet.bytes);
				memcpy(data.ptrw(), packet.packet, packet.bytes);
				sorted_packets[granule_pos].push_back(data);
				packet_count++;
			}
		}
		Vector<Vector<uint8_t>> packet_data;
		for (const KeyValue<uint64_t, Vector<Vector<uint8_t>>>& pair : sorted_packets) {
			for (const Vector<uint8_t>& packets : pair.value) {
				packet_data.push_back(packets);
			}
		}
		if (initialized_stream && packet_data.size() > 0) {
			ogg_packet_sequence->push_page(ogg_page_granulepos(&page), packet_data);
		}
	}
	if (initialized_stream) {
		ogg_stream_clear(&stream_state);
	}
	ogg_sync_clear(&sync_state);

	if (ogg_packet_sequence->get_packet_granule_positions().is_empty()) {
		ERR_FAIL_V_MSG(Ref<AudioStream>(),
			"Ogg Vorbis decoding failed. Check that your data is a valid Ogg Vorbis audio stream.");
	}

	ogg_vorbis_stream->set_packet_sequence(ogg_packet_sequence);
	return ogg_vorbis_stream;
}

Ref<AudioStream> AudioStream::load_ogg_vorbis_from_file(const String& p_path)
{
	const Vector<uint8_t> stream_data = FileAccess::get_file_as_bytes(p_path);
	ERR_FAIL_COND_V_MSG(stream_data.is_empty(), Ref<AudioStream>(),
		vformat("Cannot open file '%s'.", p_path));
	return load_ogg_vorbis_from_buffer(stream_data);
}

Ref<AudioStreamPlayback> AudioStream::_instantiate_compressed_playback()
{
	ERR_FAIL_COND_V(!comp_data, nullptr);
	if (kind == KIND_MP3) {
#if defined(MODULE_MP3_ENABLED)
		ERR_FAIL_COND_V_MSG(comp_data->mp3_bytes.is_empty(), Ref<AudioStreamPlayback>(),
			"This MP3 AudioStream does not have an audio file assigned to it.");
		Ref<AudioStreamPlayback> mp3s;
		mp3s.instantiate(AudioStreamPlayback::KIND_COMPRESSED);
		mp3s->comp_state->is_ogg = false;
		mp3s->comp_state->stream = Ref<AudioStream>(this);
		int success = drmp3_init_memory(&mp3s->comp_state->mp3d, comp_data->mp3_bytes.ptr(),
			comp_data->mp3_bytes.size(), (drmp3_allocation_callbacks*)&dr_alloc_calls);
		mp3s->comp_state->mp3_initialized = (success != 0);
		mp3s->comp_state->frames_mixed = 0;
		mp3s->comp_state->active = false;
		mp3s->comp_state->loops = 0;
		ERR_FAIL_COND_V(!success, Ref<AudioStreamPlayback>());
		return mp3s;
#else
		return nullptr;
#endif
	}

	ERR_FAIL_COND_V(comp_data->packet_sequence.is_null(), nullptr);
	Ref<AudioStreamPlayback> ovs;
	ovs.instantiate(AudioStreamPlayback::KIND_COMPRESSED);
	ovs->comp_state->is_ogg = true;
	ovs->comp_state->stream = Ref<AudioStream>(this);
	ovs->comp_state->vorbis_data = comp_data->packet_sequence;
	ovs->comp_state->frames_mixed = 0;
	ovs->comp_state->active = false;
	ovs->comp_state->loops = 0;
	if (ovs->comp_state->alloc_vorbis()) {
		return ovs;
	}
	return nullptr;
}

int AudioStreamPlayback::CompressedState::mix_frames_vorbis(AudioFrame* p_buffer, int p_frames)
{
	ERR_FAIL_COND_V(!ready, p_frames);
	if (!have_samples_left) {
		ogg_packet* packet = nullptr;
		int err;

		if (!vorbis_data_playback->next_ogg_packet(&packet)) {
			have_packets_left = false;
			WARN_PRINT("ran out of packets in stream");
			return -1;
		}

		err = vorbis_synthesis(&block, packet);
		ERR_FAIL_COND_V_MSG(err != 0, p_frames, "Error during vorbis synthesis " + itos(err));

		err = vorbis_synthesis_blockin(&dsp_state, &block);
		ERR_FAIL_COND_V_MSG(
			err != 0, p_frames, "Error during vorbis block processing " + itos(err));

		have_packets_left = !packet->e_o_s;
	}

	float** pcm;
	int frames = vorbis_synthesis_pcmout(&dsp_state, &pcm);
	if (frames > p_frames) {
		frames = p_frames;
		have_samples_left = true;
	} else {
		have_samples_left = false;
	}

	if (info.channels > 1) {
		for (int frame = 0; frame < frames; frame++) {
			p_buffer[frame].left = pcm[0][frame];
			p_buffer[frame].right = pcm[1][frame];
		}
	} else {
		for (int frame = 0; frame < frames; frame++) {
			p_buffer[frame].left = pcm[0][frame];
			p_buffer[frame].right = pcm[0][frame];
		}
	}
	vorbis_synthesis_read(&dsp_state, frames);
	return frames;
}

bool AudioStreamPlayback::CompressedState::alloc_vorbis()
{
	vorbis_info_init(&info);
	info_is_allocated = true;
	vorbis_comment_init(&comment);
	comment_is_allocated = true;

	ERR_FAIL_COND_V(vorbis_data.is_null(), false);
	vorbis_data_playback = vorbis_data->instantiate_playback();

	ogg_packet* packet;
	int err;

	for (int i = 0; i < 3; i++) {
		if (!vorbis_data_playback->next_ogg_packet(&packet)) {
			WARN_PRINT("Not enough packets to parse header");
			return false;
		}
		err = vorbis_synthesis_headerin(&info, &comment, packet);
		ERR_FAIL_COND_V_MSG(err != 0, false, "Error parsing header");
	}

	err = vorbis_synthesis_init(&dsp_state, &info);
	ERR_FAIL_COND_V_MSG(err != 0, false, "Error initializing dsp state");
	dsp_state_is_allocated = true;

	err = vorbis_block_init(&dsp_state, &block);
	ERR_FAIL_COND_V_MSG(err != 0, false, "Error initializing block");
	block_is_allocated = true;

	ready = true;
	return true;
}

void AudioStreamPlayback::_init_compressed_state()
{
	if (!comp_state) {
		comp_state = memnew(CompressedState);
	}
}

void AudioStreamPlayback::_free_compressed_state()
{
	if (!comp_state) {
		return;
	}
#if defined(MODULE_MP3_ENABLED)
	if (!comp_state->is_ogg && comp_state->mp3_initialized) {
		drmp3_uninit(&comp_state->mp3d);
		comp_state->mp3_initialized = false;
	}
#endif
	if (comp_state->is_ogg) {
		if (comp_state->block_is_allocated) vorbis_block_clear(&comp_state->block);
		if (comp_state->dsp_state_is_allocated) vorbis_dsp_clear(&comp_state->dsp_state);
		if (comp_state->comment_is_allocated) vorbis_comment_clear(&comp_state->comment);
		if (comp_state->info_is_allocated) vorbis_info_clear(&comp_state->info);
	}
	memdelete(comp_state);
	comp_state = nullptr;
}

float AudioStreamPlayback::_get_compressed_sampling_rate() const
{
	if (!comp_state) {
		return 0.0f;
	}
#if defined(MODULE_MP3_ENABLED)
	if (!comp_state->is_ogg) {
		return (comp_state->stream.is_valid() && comp_state->stream->comp_data)
			? comp_state->stream->comp_data->sample_rate
			: 0.0f;
	}
#endif
	return comp_state->vorbis_data.is_valid() ? comp_state->vorbis_data->get_sampling_rate() : 0.0f;
}

void AudioStreamPlayback::_start_compressed(double p_from_pos)
{
	if (!comp_state) {
		return;
	}
	if (comp_state->is_ogg) {
		ERR_FAIL_COND(!comp_state->ready);
		comp_state->loop_fade_remaining = CompressedState::FADE_SIZE;
	}
	comp_state->active = true;
	_seek_compressed(p_from_pos);
	comp_state->loops = 0;
	begin_resample();
}

void AudioStreamPlayback::_stop_compressed()
{
	if (comp_state) {
		comp_state->active = false;
	}
}

bool AudioStreamPlayback::_is_compressed_playing() const
{
	return comp_state && comp_state->active;
}

int AudioStreamPlayback::_get_compressed_loop_count() const
{
	return comp_state ? comp_state->loops : 0;
}

double AudioStreamPlayback::_get_compressed_playback_position() const
{
	if (!comp_state) {
		return 0.0;
	}
	float srate = _get_compressed_sampling_rate();
	return srate > 0.0f ? double(comp_state->frames_mixed) / double(srate) : 0.0;
}

void AudioStreamPlayback::_tag_compressed_streams()
{
	if (comp_state && comp_state->stream.is_valid()) {
		comp_state->stream->tag_used(get_playback_position());
	}
}

int AudioStreamPlayback::_mix_compressed_internal(AudioFrame* p_buffer, int p_frames)
{
	if (!comp_state || !comp_state->active || comp_state->stream.is_null() ||
		!comp_state->stream->comp_data) {
		return 0;
	}
	const AudioStream::CompressedData& cd = *comp_state->stream->comp_data;

#if defined(MODULE_MP3_ENABLED)
	if (!comp_state->is_ogg) {
		int todo = p_frames;
		int frames_mixed_this_step = p_frames;
		bool beat_loop = cd.loop && cd.bpm > 0 && cd.beat_count > 0;
		bool use_loop = comp_state->looping_override ? comp_state->looping : cd.loop;
		int beat_length_frames = beat_loop ? int(cd.beat_count * cd.sample_rate * 60 / cd.bpm) : -1;

		while (todo && comp_state->active) {
			float buf_frame[2];
			int samples_mixed = drmp3_read_pcm_frames_f32(&comp_state->mp3d, 1, buf_frame);

			if (samples_mixed) {
				p_buffer[p_frames - todo] =
					AudioFrame(buf_frame[0], buf_frame[comp_state->mp3d.channels - 1]);
				if (comp_state->loop_fade_remaining < CompressedState::FADE_SIZE) {
					p_buffer[p_frames - todo] +=
						comp_state->loop_fade[comp_state->loop_fade_remaining] *
						(float(CompressedState::FADE_SIZE - comp_state->loop_fade_remaining) /
							float(CompressedState::FADE_SIZE));
					comp_state->loop_fade_remaining++;
				}
				--todo;
				++comp_state->frames_mixed;

				if (beat_loop && (int)comp_state->frames_mixed >= beat_length_frames) {
					for (int i = 0; i < CompressedState::FADE_SIZE; i++) {
						samples_mixed = drmp3_read_pcm_frames_f32(&comp_state->mp3d, 1, buf_frame);
						comp_state->loop_fade[i] =
							AudioFrame(buf_frame[0], buf_frame[comp_state->mp3d.channels - 1]);
						if (!samples_mixed) {
							break;
						}
					}
					comp_state->loop_fade_remaining = 0;
					_seek_compressed(cd.loop_offset);
					comp_state->loops++;
				}
			} else {
				if (use_loop) {
					_seek_compressed(cd.loop_offset);
					comp_state->loops++;
				} else {
					frames_mixed_this_step = p_frames - todo;
					for (int i = p_frames - todo; i < p_frames; i++) {
						p_buffer[i] = AudioFrame(0, 0);
					}
					comp_state->active = false;
					todo = 0;
				}
			}
		}
		return frames_mixed_this_step;
	}
#endif

	ERR_FAIL_COND_V(!comp_state->ready, 0);

	int todo = p_frames;
	int beat_length_frames = -1;
	bool use_loop = comp_state->looping_override ? comp_state->looping : cd.loop;

	if (use_loop && cd.bpm > 0 && cd.beat_count > 0) {
		beat_length_frames =
			int(cd.beat_count * comp_state->vorbis_data->get_sampling_rate() * 60 / cd.bpm);
	}

	while (todo > 0 && comp_state->active) {
		AudioFrame* buffer = p_buffer + (p_frames - todo);
		int to_mix = todo;
		if (beat_length_frames >= 0 && (beat_length_frames - (int)comp_state->frames_mixed) < to_mix) {
			to_mix = MAX(0, beat_length_frames - (int)comp_state->frames_mixed);
		}

		int mixed = comp_state->mix_frames_vorbis(buffer, to_mix);
		ERR_FAIL_COND_V(mixed < 0, 0);
		todo -= mixed;
		comp_state->frames_mixed += mixed;

		if (comp_state->loop_fade_remaining < CompressedState::FADE_SIZE) {
			int to_fade = comp_state->loop_fade_remaining +
						  MIN(CompressedState::FADE_SIZE - comp_state->loop_fade_remaining, mixed);
			for (int i = comp_state->loop_fade_remaining; i < to_fade; i++) {
				buffer[i - comp_state->loop_fade_remaining] +=
					comp_state->loop_fade[i] *
					(float(CompressedState::FADE_SIZE - i) / float(CompressedState::FADE_SIZE));
			}
			comp_state->loop_fade_remaining = to_fade;
		}

		if (beat_length_frames >= 0 && use_loop &&
			beat_length_frames <= (int)comp_state->frames_mixed) {
			if (!comp_state->have_packets_left && !comp_state->have_samples_left) {
				comp_state->loop_fade_remaining = CompressedState::FADE_SIZE;
			} else {
				int faded_mix =
					comp_state->mix_frames_vorbis(comp_state->loop_fade, CompressedState::FADE_SIZE);
				for (int i = faded_mix; i < CompressedState::FADE_SIZE; i++) {
					comp_state->loop_fade[i] = AudioFrame(0, 0);
				}
				comp_state->loop_fade_remaining = 0;
			}
			_seek_compressed(cd.loop_offset);
			comp_state->loops++;
			continue;
		}

		if (!comp_state->have_packets_left && !comp_state->have_samples_left) {
			bool is_not_empty = mixed > 0 || comp_state->stream->get_length() > 0;
			if (use_loop && is_not_empty) {
				_seek_compressed(cd.loop_offset);
				comp_state->loops++;
			} else {
				for (int i = p_frames - todo; i < p_frames; i++) {
					p_buffer[i] = AudioFrame(0, 0);
				}
				comp_state->active = false;
			}
		}
	}
	return p_frames - todo;
}

void AudioStreamPlayback::_seek_compressed(double p_time)
{
	if (!comp_state || !comp_state->active || comp_state->stream.is_null() ||
		!comp_state->stream->comp_data) {
		return;
	}
	const AudioStream::CompressedData& cd = *comp_state->stream->comp_data;

#if defined(MODULE_MP3_ENABLED)
	if (!comp_state->is_ogg) {
		if (p_time >= comp_state->stream->get_length()) {
			p_time = 0;
		}
		comp_state->frames_mixed = uint32_t(cd.sample_rate * p_time);
		drmp3_seek_to_pcm_frame(&comp_state->mp3d, (uint64_t)comp_state->frames_mixed);
		return;
	}
#endif

	ERR_FAIL_COND(!comp_state->ready);
	if (p_time >= comp_state->stream->get_length()) {
		p_time = 0;
	}

	comp_state->frames_mixed = uint32_t(comp_state->vorbis_data->get_sampling_rate() * p_time);
	const int64_t desired_sample = p_time * _get_compressed_sampling_rate();

	if (!comp_state->vorbis_data_playback->seek_page(desired_sample)) {
		WARN_PRINT("seek failed");
		return;
	}

	int64_t start_page_number = MAX((int64_t)0, comp_state->vorbis_data_playback->get_page_number() - 1);

	while (true) {
		ogg_packet* packet;
		int err;
		int64_t granule_pos = -1;

		comp_state->vorbis_data_playback->set_page_number(start_page_number);
		vorbis_synthesis_restart(&comp_state->dsp_state);

		while (true) {
			if (!comp_state->vorbis_data_playback->next_ogg_packet(&packet)) {
				WARN_PRINT_ONCE("Seeking beyond limits");
				return;
			}

			err = vorbis_synthesis(&comp_state->block, packet);
			if (err != OV_ENOTAUDIO) {
				ERR_FAIL_COND_MSG(err != 0, "Error during vorbis synthesis " + itos(err) + ".");

				err = vorbis_synthesis_blockin(&comp_state->dsp_state, &comp_state->block);
				ERR_FAIL_COND_MSG(
					err != 0, "Error during vorbis block processing " + itos(err) + ".");

				int samples_out = vorbis_synthesis_pcmout(&comp_state->dsp_state, nullptr);

				if (granule_pos < 0) {
					err = vorbis_synthesis_read(&comp_state->dsp_state, samples_out);
					ERR_FAIL_COND_MSG(
						err != 0, "Error during vorbis read updating " + itos(err) + ".");
				} else if (granule_pos + samples_out >= desired_sample) {
					int skip_samples = (int)(desired_sample - granule_pos);
					err = vorbis_synthesis_read(&comp_state->dsp_state, skip_samples);
					ERR_FAIL_COND_MSG(
						err != 0, "Error during vorbis read updating " + itos(err) + ".");
					comp_state->have_samples_left = skip_samples < samples_out;
					comp_state->have_packets_left = !packet->e_o_s;
					return;
				} else {
					err = vorbis_synthesis_read(&comp_state->dsp_state, samples_out);
					ERR_FAIL_COND_MSG(
						err != 0, "Error during vorbis read updating " + itos(err) + ".");
					granule_pos += samples_out;
				}
			}
			if (packet->granulepos != -1) {
				granule_pos = packet->granulepos;
				if (granule_pos > desired_sample) {
					if (start_page_number == 0) {
						comp_state->have_samples_left = false;
						comp_state->have_packets_left = !packet->e_o_s;
						return;
					}
					start_page_number--;
					break;
				}
			}
			if (packet->e_o_s) {
				comp_state->have_samples_left = false;
				comp_state->have_packets_left = false;
				return;
			}
		}
	}
}

void initialize_vorbis_module(ModuleInitializationLevel p_level)
{
#ifdef TOOLS_ENABLED
	if (p_level == MODULE_INITIALIZATION_LEVEL_EDITOR) {
		ResourceFormatImporter::add_importer(
			Ref<ResourceImporter>(memnew(ResourceImporter(ResourceImporter::FORMAT_OGG_VORBIS))));
	}
#endif
}

void uninitialize_vorbis_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_VORBIS_ENABLED)

// ---------------------------------------------------------------------------
// Theora Video & OGV MovieWriter
// ---------------------------------------------------------------------------

#if defined(MODULE_THEORA_ENABLED)

#ifdef TOOLS_ENABLED
#include <theora/theoraenc.h>
#include <vorbis/codec.h>
#include <vorbis/vorbisenc.h>

struct MovieWriter::OGVState
{
	uint32_t audio_ch = 0;
	uint32_t audio_frames = 0;
	float audio_quality = 0.5f;
	int video_bitrate = 0;
	float video_quality = 0.75f;
	ogg_uint32_t keyframe_frequency = 64;
	int speed = 4;

	ogg_stream_state to;
	ogg_stream_state vo;
	th_enc_ctx* td = nullptr;
	th_info ti;
	th_comment tc;
	vorbis_info vi;
	vorbis_comment vc;
	vorbis_dsp_state vd;
	vorbis_block vb;
	uint8_t* y = nullptr;
	uint8_t* u = nullptr;
	uint8_t* v = nullptr;
	th_ycbcr_buffer ycbcr;
	bool audio_flag = false;
	bool video_flag = false;
	ogg_page audio_page;
	ogg_page video_page;
	ogg_page backup_page;
	unsigned int backup_page_size = 0;
	unsigned char* backup_page_data = nullptr;

	void write_to_file(Ref<FileAccess>& f, bool p_finish = false);
	void push_audio(const int32_t* p_audio_data);
	void push_video(const Ref<Image>& p_image);
	void pull_audio(bool p_last = false);
	void pull_video(bool p_last = false);
	void save_page(ogg_page page);
	void restore_page(ogg_page* page);
};
#endif // TOOLS_ENABLED



#include <theora/theoradec.h>
#include <thirdparty/misc/yuv2rgb.h>
#include <vorbis/codec.h>

struct VideoStreamPlayback::TheoraData
{
	Image::Format format = Image::Format::FORMAT_L8;
	Vector<uint8_t> frame_data;
	int frames_pending = 0;
	Ref<FileAccess> file;
	String file_name;
	Point2i size;
	Rect2i region;

	float* audio_buffer = nullptr;
	int audio_buffer_size = 0;
	int audio_ptr_start = 0;
	int audio_ptr_end = 0;

	bool theora_eos = false;
	bool vorbis_eos = false;

	ogg_sync_state oy = {};
	ogg_stream_state vo = {};
	ogg_stream_state to = {};
	th_info ti = {};
	th_comment tc = {};
	th_dec_ctx* td = nullptr;
	vorbis_info vi = {};
	vorbis_dsp_state vd = {};
	vorbis_block vb = {};
	vorbis_comment vc = {};
	th_pixel_fmt px_fmt = TH_PF_420;
	double frame_duration = 0;
	double stream_length = 0;
	int64_t stream_data_offset = 0;
	int64_t stream_data_size = 0;

	int pp_level_max = 0;
	int pp_level = 0;
	int pp_inc = 0;

	bool playing = false;
	bool paused = false;

	bool dup_frame = false;
	bool has_video = false;
	bool has_audio = false;
	bool video_ready = false;
	bool video_done = false;
	bool audio_done = false;

	double time = 0;
	double next_frame_time = 0;
	double current_frame_time = 0;
	double delay_compensation = 0;

	Ref<ImageTexture> texture;
	int audio_track = 0;

	int buffer_data()
	{
		char* buffer = ogg_sync_buffer(&oy, 4096);
		uint64_t bytes = file->get_buffer((uint8_t*)buffer, 4096);
		ogg_sync_wrote(&oy, bytes);
		return bytes;
	}

	int queue_page(ogg_page* page)
	{
		ogg_stream_pagein(&to, page);
		if (to.e_o_s) {
			theora_eos = true;
		}
		if (has_audio) {
			ogg_stream_pagein(&vo, page);
			if (vo.e_o_s) {
				vorbis_eos = true;
			}
		}
		return 0;
	}

	int read_page(ogg_page* page)
	{
		int ret = 0;
		while (ret <= 0) {
			ret = ogg_sync_pageout(&oy, page);
			if (ret <= 0) {
				int bytes = buffer_data();
				if (bytes == 0) {
					return 0;
				}
			}
		}
		return ret;
	}

	double get_page_time(ogg_page* page)
	{
		uint64_t granulepos = ogg_page_granulepos(page);
		int page_serialno = ogg_page_serialno(page);
		double page_time = -1;

		if (page_serialno == to.serialno) {
			page_time = th_granule_time(td, granulepos);
		}
		if (has_audio && page_serialno == vo.serialno) {
			page_time = vorbis_granule_time(&vd, granulepos);
		}

		return page_time;
	}

	int feed_pages()
	{
		int pages = 0;
		ogg_page og;

		while (pages == 0) {
			while (ogg_sync_pageout(&oy, &og) > 0) {
				queue_page(&og);
				pages++;
			}
			if (pages == 0) {
				int bytes = buffer_data();
				if (bytes == 0) {
					break;
				}
			}
		}

		return pages;
	}

	int64_t seek_streams(
		double p_time, int64_t& cur_video_granulepos, int64_t& cur_audio_granulepos)
	{
		const int64_t min_seek = 512 * 1024;
		int64_t target_video_granulepos;
		int64_t target_audio_granulepos;
		double target_time = 0;
		int64_t seek_pos;

		if (p_time == -1) {
			seek_pos = MAX(stream_data_size - min_seek, stream_data_offset);
			target_video_granulepos = INT64_MAX;
			target_audio_granulepos = INT64_MAX;
		}
		else {
			int64_t video_frame = (int64_t)(p_time / frame_duration);
			target_video_granulepos = MAX(1LL, video_frame - (1LL << ti.keyframe_granule_shift))
									  << ti.keyframe_granule_shift;
			target_audio_granulepos = 0;
			seek_pos = MAX(((target_video_granulepos >> ti.keyframe_granule_shift) - 1) *
							   frame_duration * stream_data_size / stream_length,
				stream_data_offset);
			target_time = th_granule_time(td, target_video_granulepos);
			if (has_audio) {
				target_audio_granulepos = video_frame * frame_duration * vi.rate;
				target_time = MIN(target_time, vorbis_granule_time(&vd, target_audio_granulepos));
			}
		}

		int64_t video_seek_pos = seek_pos;
		int64_t audio_seek_pos = seek_pos;
		double backtrack_time = 0;
		bool video_catch = false;
		bool audio_catch = false;
		int64_t last_video_granule_seek_pos = seek_pos;
		int64_t last_audio_granule_seek_pos = seek_pos;

		cur_video_granulepos = -1;
		cur_audio_granulepos = -1;

		while (!video_catch || (has_audio && !audio_catch)) {
			if (seek_pos < stream_data_offset) {
				seek_pos = stream_data_offset;
			}
			file->seek(seek_pos);
			ogg_sync_reset(&oy);

			backtrack_time = 0;
			last_video_granule_seek_pos = seek_pos;
			last_audio_granule_seek_pos = seek_pos;
			while (!video_catch || (has_audio && !audio_catch)) {
				ogg_page page;
				uint64_t last_seek_pos = file->get_position() - oy.fill + oy.returned;
				int ret = read_page(&page);
				if (ret <= 0) {
					if (seek_pos < stream_data_offset) {
						return -1;
					}
					seek_pos -= min_seek;
					break;
				}
				int64_t cur_granulepos = ogg_page_granulepos(&page);
				if (cur_granulepos >= 0) {
					int page_serialno = ogg_page_serialno(&page);
					if (!video_catch && page_serialno == to.serialno) {
						if (cur_granulepos >= target_video_granulepos) {
							video_catch = true;
							if (cur_video_granulepos < 0) {
								backtrack_time = MAX(backtrack_time,
									1 + th_granule_time(td, cur_granulepos) - target_time);
							}
						}
						else {
							video_seek_pos = last_video_granule_seek_pos;
							cur_video_granulepos = cur_granulepos;
						}
						last_video_granule_seek_pos = last_seek_pos;
					}
					if ((has_audio && !audio_catch) && page_serialno == vo.serialno) {
						if (cur_granulepos >= target_audio_granulepos) {
							audio_catch = true;
							if (cur_audio_granulepos < 0) {
								backtrack_time = MAX(backtrack_time,
									1 + vorbis_granule_time(&vd, cur_granulepos) - target_time);
							}
						}
						else {
							audio_seek_pos = last_audio_granule_seek_pos;
							cur_audio_granulepos = cur_granulepos;
						}
						last_audio_granule_seek_pos = last_seek_pos;
					}
				}
			}
			if (backtrack_time > 0) {
				if (seek_pos <= stream_data_offset) {
					break;
				}
				int64_t delta_seek = MAX(backtrack_time * stream_data_size / stream_length, min_seek);
				seek_pos -= delta_seek;
			}
			video_catch = cur_video_granulepos != -1;
			audio_catch = cur_audio_granulepos != -1;
		}

		if (cur_video_granulepos < (1LL << ti.keyframe_granule_shift)) {
			video_seek_pos = stream_data_offset;
			cur_video_granulepos = 1LL << ti.keyframe_granule_shift;
		}
		if (has_audio) {
			if (cur_audio_granulepos == -1) {
				audio_seek_pos = stream_data_offset;
				cur_audio_granulepos = 0;
			}
			seek_pos = MIN(video_seek_pos, audio_seek_pos);
		}
		else {
			seek_pos = video_seek_pos;
		}

		return seek_pos;
	}

	void video_write(th_ycbcr_buffer yuv)
	{
		uint8_t* w = frame_data.ptrw();
		char* dst = (char*)w;
		uint32_t y_offset = region.position.y * yuv[0].stride + region.position.x;
		uint32_t uv_offset = 0;

		if (px_fmt == TH_PF_444) {
			uv_offset += region.position.y * yuv[1].stride + region.position.x;
			yuv444_2_rgb8888((uint8_t*)dst, (uint8_t*)yuv[0].data + y_offset,
				(uint8_t*)yuv[1].data + uv_offset, (uint8_t*)yuv[2].data + uv_offset, region.size.x,
				region.size.y, yuv[0].stride, yuv[1].stride, region.size.x << 2);
		}
		else if (px_fmt == TH_PF_422) {
			uv_offset += region.position.y * yuv[1].stride + region.position.x / 2;
			yuv422_2_rgb8888((uint8_t*)dst, (uint8_t*)yuv[0].data + y_offset,
				(uint8_t*)yuv[1].data + uv_offset, (uint8_t*)yuv[2].data + uv_offset, region.size.x,
				region.size.y, yuv[0].stride, yuv[1].stride, region.size.x << 2);
		}
		else if (px_fmt == TH_PF_420) {
			uv_offset += region.position.y * yuv[1].stride / 2 + region.position.x / 2;
			yuv420_2_rgb8888((uint8_t*)dst, (uint8_t*)yuv[0].data + y_offset,
				(uint8_t*)yuv[1].data + uv_offset, (uint8_t*)yuv[2].data + uv_offset, region.size.x,
				region.size.y, yuv[0].stride, yuv[1].stride, region.size.x << 2);
		}

		Ref<Image> img;
		img.instantiate(region.size.x, region.size.y, false, Image::FORMAT_RGBA8, frame_data);
		texture->update(img);
	}

	void clear()
	{
		if (!file.is_null()) {
			file.unref();
		}
		if (has_audio) {
			vorbis_block_clear(&vb);
			vorbis_dsp_clear(&vd);
			vorbis_comment_clear(&vc);
			vorbis_info_clear(&vi);
			ogg_stream_clear(&vo);
			if (audio_buffer_size) {
				memdelete_arr(audio_buffer);
			}
		}
		if (has_video) {
			th_decode_free(td);
			th_comment_clear(&tc);
			th_info_clear(&ti);
			ogg_stream_clear(&to);
			ogg_sync_clear(&oy);
		}

		audio_buffer = nullptr;
		playing = false;
		has_video = false;
		has_audio = false;
		theora_eos = false;
		vorbis_eos = false;
	}

	void find_streams(th_setup_info*& ts)
	{
		ogg_stream_state test;
		ogg_packet op;
		ogg_page og;
		int stateflag = 0;
		int audio_track_skip = audio_track;

		while (!stateflag) {
			int ret = buffer_data();
			if (!ret) {
				break;
			}
			while (ogg_sync_pageout(&oy, &og) > 0) {
				if (!ogg_page_bos(&og)) {
					queue_page(&og);
					stateflag = 1;
					break;
				}

				ogg_stream_init(&test, ogg_page_serialno(&og));
				ogg_stream_pagein(&test, &og);
				ogg_stream_packetout(&test, &op);

				if (!has_video && th_decode_headerin(&ti, &tc, &ts, &op) >= 0) {
					memcpy(&to, &test, sizeof(test));
					has_video = true;
				}
				else if (!has_audio && vorbis_synthesis_headerin(&vi, &vc, &op) >= 0) {
					if (audio_track_skip) {
						vorbis_info_clear(&vi);
						vorbis_comment_clear(&vc);
						ogg_stream_clear(&test);
						vorbis_info_init(&vi);
						vorbis_comment_init(&vc);
						audio_track_skip--;
					}
					else {
						memcpy(&vo, &test, sizeof(test));
						has_audio = true;
					}
				}
				else {
					ogg_stream_clear(&test);
				}
			}
		}
	}

	void read_headers(th_setup_info*& ts)
	{
		ogg_packet op;
		int theora_header_packets = 1;
		int vorbis_header_packets = 1;

		while (theora_header_packets < 3 || (has_audio && vorbis_header_packets < 3)) {
			while (theora_header_packets < 3 && ogg_stream_packetout(&to, &op) > 0) {
				if (th_decode_headerin(&ti, &tc, &ts, &op) > 0) {
					theora_header_packets++;
				}
			}

			while (has_audio && vorbis_header_packets < 3 && ogg_stream_packetout(&vo, &op) > 0) {
				if (!vorbis_synthesis_headerin(&vi, &vc, &op)) {
					vorbis_header_packets++;
				}
			}

			if (theora_header_packets < 3 || (has_audio && vorbis_header_packets < 3)) {
				ogg_page page;
				if (read_page(&page)) {
					queue_page(&page);
				}
				else {
					fprintf(stderr, "End of file while searching for codec headers.\n");
					break;
				}
			}
		}

		has_video = theora_header_packets == 3;
		has_audio = vorbis_header_packets == 3;
	}

	double get_time() const
	{
		return time - delay_compensation;
	}

	_FORCE_INLINE_ bool send_audio(AudioMixCallback p_callback, void* p_udata)
	{
		if (audio_ptr_end > 0) {
			int mixed = p_callback
				? p_callback(
					  p_udata, &audio_buffer[audio_ptr_start * vi.channels], audio_ptr_end - audio_ptr_start)
				: (audio_ptr_end - audio_ptr_start);
			audio_ptr_start += mixed;
			if (audio_ptr_start == audio_ptr_end) {
				audio_ptr_start = 0;
				audio_ptr_end = 0;
			}
			else {
				return false;
			}
		}
		return true;
	}
};

void VideoStreamPlayback::set_file(const String& p_file)
{
	ERR_FAIL_COND(data->playing);
	th_setup_info* ts = nullptr;

	data->clear();

	data->file = FileAccess::open(p_file, FileAccess::READ);
	ERR_FAIL_COND_MSG(data->file.is_null(), "Cannot open file '" + p_file + "'.");

	data->file_name = p_file;

	ogg_sync_init(&data->oy);

	vorbis_info_init(&data->vi);
	vorbis_comment_init(&data->vc);

	th_comment_init(&data->tc);
	th_info_init(&data->ti);

	memset(&data->to, 0, sizeof(data->to));
	memset(&data->vo, 0, sizeof(data->vo));

	data->find_streams(ts);
	data->read_headers(ts);

	if (!data->has_audio) {
		vorbis_comment_clear(&data->vc);
		vorbis_info_clear(&data->vi);
		if (!ogg_stream_check(&data->vo)) {
			ogg_stream_clear(&data->vo);
		}
	}

	if (!data->has_video) {
		th_setup_free(ts);
		th_comment_clear(&data->tc);
		th_info_clear(&data->ti);
		if (!ogg_stream_check(&data->to)) {
			ogg_stream_clear(&data->to);
		}
		data->file.unref();

		vorbis_comment_clear(&data->vc);
		vorbis_info_clear(&data->vi);
		if (!ogg_stream_check(&data->vo)) {
			ogg_stream_clear(&data->vo);
		}

		data->has_video = false;
		data->has_audio = false;
		ERR_FAIL_MSG("File '" + p_file + "' has no video stream.");
	}

	data->td = th_decode_alloc(&data->ti, ts);
	th_setup_free(ts);
	data->px_fmt = data->ti.pixel_fmt;
	switch (data->ti.pixel_fmt) {
	case TH_PF_420:
	case TH_PF_422:
	case TH_PF_444:
		break;
	default:
		WARN_PRINT(" video\n  (UNKNOWN Chroma sampling!)\n");
		break;
	}
	th_decode_ctl(
		data->td, TH_DECCTL_GET_PPLEVEL_MAX, &data->pp_level_max, sizeof(data->pp_level_max));
	data->pp_level = 0;
	th_decode_ctl(data->td, TH_DECCTL_SET_PPLEVEL, &data->pp_level, sizeof(data->pp_level));
	data->pp_inc = 0;

	data->size.x = data->ti.frame_width;
	data->size.y = data->ti.frame_height;
	data->region.position.x = data->ti.pic_x;
	data->region.position.y = data->ti.pic_y;
	data->region.size.x = data->ti.pic_width;
	data->region.size.y = data->ti.pic_height;

	Ref<Image> img = Image::create_empty(
		data->region.size.x, data->region.size.y, false, Image::FORMAT_RGBA8);
	data->texture->set_image(img);
	data->frame_data.resize(data->region.size.x * data->region.size.y * 4);

	data->frame_duration = (double)data->ti.fps_denominator / data->ti.fps_numerator;

	if (data->has_audio) {
		vorbis_synthesis_init(&data->vd, &data->vi);
		vorbis_block_init(&data->vd, &data->vb);
		data->audio_buffer_size = MIN(data->vi.channels, 8) * 1024;
		data->audio_buffer = memnew_arr(float, data->audio_buffer_size);
	}

	data->stream_data_offset = data->file->get_position() - data->oy.fill + data->oy.returned;
	data->stream_data_size = data->file->get_length() - data->stream_data_offset;

	int64_t seek_pos = MAX(data->stream_data_offset, (int64_t)data->file->get_length() - 64 * 1024);
	int64_t video_granulepos = INT64_MAX;
	int64_t audio_granulepos = INT64_MAX;
	data->file->seek(seek_pos);
	seek_pos = data->seek_streams(-1, video_granulepos, audio_granulepos);
	data->file->seek(seek_pos);
	ogg_sync_reset(&data->oy);

	data->stream_length = 0;
	ogg_page page;
	while (data->read_page(&page) > 0) {
		data->stream_length = MAX(data->stream_length, data->get_page_time(&page));
	}

	seek(0);
}

Ref<Texture2D> VideoStreamPlayback::get_texture() const { return data->texture; }

void VideoStreamPlayback::update(double p_delta)
{
	if (data->file.is_null()) {
		return;
	}

	if (!data->playing || data->paused) {
		return;
	}

	data->time += p_delta;

	double comp_time = data->get_time();
	bool audio_ready = false;

	while ((!audio_ready && !data->audio_done) || (!data->video_ready && !data->video_done)) {
		ogg_packet op;

		while (!audio_ready && !data->audio_done) {
			if (!data->send_audio(mix_callback, mix_udata)) {
				audio_ready = true;
				break;
			}

			float** pcm;
			int ret = vorbis_synthesis_pcmout(&data->vd, &pcm);
			if (ret > 0) {
				int frames_read = 0;
				while (frames_read < ret) {
					int m = MIN(data->audio_buffer_size / data->vi.channels, ret - frames_read);
					int count = 0;
					for (int j = 0; j < m; j++) {
						for (int i = 0; i < data->vi.channels; i++) {
							data->audio_buffer[count++] = pcm[i][frames_read + j];
						}
					}
					frames_read += m;
					data->audio_ptr_end = m;
					if (!data->send_audio(mix_callback, mix_udata)) {
						audio_ready = true;
						break;
					}
				}
				vorbis_synthesis_read(&data->vd, frames_read);
			}
			else {
				if (ogg_stream_packetout(&data->vo, &op) > 0) {
					if (vorbis_synthesis(&data->vb, &op) == 0) {
						vorbis_synthesis_blockin(&data->vd, &data->vb);
					}
				}
				else {
					data->audio_done = data->vorbis_eos;
					break;
				}
			}
		}

		while (!data->video_ready && !data->video_done) {
			if (ogg_stream_packetout(&data->to, &op) > 0) {
				if (op.granulepos >= 0) {
					th_decode_ctl(
						data->td, TH_DECCTL_SET_GRANPOS, &op.granulepos, sizeof(op.granulepos));
				}
				int64_t videobuf_granulepos;
				int ret = th_decode_packetin(data->td, &op, &videobuf_granulepos);
				if (ret == 0 || ret == TH_DUPFRAME) {
					data->next_frame_time = th_granule_time(data->td, videobuf_granulepos);
					if (data->next_frame_time > comp_time) {
						data->dup_frame = (ret == TH_DUPFRAME);
						data->video_ready = true;
					}
					else {
						data->pp_inc = data->pp_level > 0 ? -1 : 0;
					}
				}
			}
			else {
				data->video_done = data->theora_eos;
				break;
			}
		}

		if (!data->video_ready || !audio_ready) {
			int ret = data->feed_pages();
			if (ret == 0) {
				data->vorbis_eos = true;
				data->theora_eos = true;
				break;
			}
		}

		double tdiff = data->next_frame_time - comp_time;
		if (tdiff > data->ti.fps_denominator * 0.25 / data->ti.fps_numerator) {
			data->pp_inc = data->pp_level < data->pp_level_max ? 1 : 0;
		}
		else if (tdiff < data->ti.fps_denominator * 0.05 / data->ti.fps_numerator) {
			data->pp_inc = data->pp_level > 0 ? -1 : 0;
		}
	}

	if (!data->video_ready && data->video_done && data->audio_done) {
		stop();
		return;
	}

	if (data->video_ready && comp_time >= data->current_frame_time) {
		if (!data->dup_frame) {
			th_ycbcr_buffer yuv;
			th_decode_ycbcr_out(data->td, yuv);
			data->video_write(yuv);
		}
		data->dup_frame = false;
		data->video_ready = false;
		data->current_frame_time = data->next_frame_time;
	}
}

void VideoStreamPlayback::stop()
{
	data->playing = false;
	seek(0);
}

void VideoStreamPlayback::play()
{
	if (!data->has_video) {
		return;
	}
	if (!data->playing) {
		data->time = 0;
	}
	data->playing = true;
}

bool VideoStreamPlayback::is_playing() const { return data->playing; }

void VideoStreamPlayback::set_paused(bool p_paused) { data->paused = p_paused; }

bool VideoStreamPlayback::is_paused() const { return data->paused; }

double VideoStreamPlayback::get_length() const { return data->stream_length; }

double VideoStreamPlayback::get_playback_position() const { return data->get_time(); }

void VideoStreamPlayback::seek(double p_time)
{
	if (data->file.is_null()) {
		return;
	}
	if (p_time >= data->stream_length) {
		return;
	}

	data->video_ready = false;
	data->next_frame_time = 0;
	data->current_frame_time = -1;
	data->dup_frame = false;
	data->video_done = false;
	data->audio_done = !data->has_audio;
	data->theora_eos = false;
	data->vorbis_eos = false;
	data->audio_ptr_start = 0;
	data->audio_ptr_end = 0;

	ogg_stream_reset(&data->to);
	if (data->has_audio) {
		ogg_stream_reset(&data->vo);
		vorbis_synthesis_restart(&data->vd);
	}

	int64_t seek_pos;
	int64_t video_granulepos;
	int64_t audio_granulepos;
	seek_pos = data->seek_streams(p_time, video_granulepos, audio_granulepos);
	if (seek_pos < 0) {
		return;
	}
	data->file->seek(seek_pos);
	ogg_sync_reset(&data->oy);

	data->time = p_time;

	double last_audio_time = 0;
	double last_video_time = 0;
	bool first_frame_decoded = false;
	bool start_audio = (audio_granulepos == 0);
	bool start_video = (video_granulepos == (1LL << data->ti.keyframe_granule_shift));
	bool keyframe_found = false;
	uint64_t current_frame = 0;

	while ((data->has_audio && last_audio_time < p_time) || (last_video_time <= p_time)) {
		ogg_packet op;
		if (data->feed_pages() == 0) {
			break;
		}
		while (data->has_audio && last_audio_time < p_time && ogg_stream_packetout(&data->vo, &op) > 0) {
			if (start_audio) {
				if (vorbis_synthesis(&data->vb, &op) == 0) {
					vorbis_synthesis_blockin(&data->vd, &data->vb);
					float** pcm;
					int samples_left = ceil((p_time - last_audio_time) * data->vi.rate);
					int samples_read = vorbis_synthesis_pcmout(&data->vd, &pcm);
					int samples_consumed = MIN(samples_left, samples_read);
					vorbis_synthesis_read(&data->vd, samples_consumed);
					last_audio_time += (double)samples_consumed / data->vi.rate;
				}
			}
			else if (op.granulepos >= audio_granulepos) {
				last_audio_time = vorbis_granule_time(&data->vd, op.granulepos);
				if (vorbis_synthesis_trackonly(&data->vb, &op) == 0) {
					vorbis_synthesis_blockin(&data->vd, &data->vb);
				}
				start_audio = true;
			}
		}
		while (last_video_time <= p_time && ogg_stream_packetout(&data->to, &op) > 0) {
			if (!start_video &&
				(op.granulepos >= video_granulepos ||
					video_granulepos == (1LL << data->ti.keyframe_granule_shift))) {
				if (op.granulepos > 0) {
					current_frame = th_granule_frame(data->td, op.granulepos);
				}
				start_video = true;
			}
			if (start_video) {
				if (!keyframe_found && th_packet_iskeyframe(&op)) {
					keyframe_found = true;
					int64_t cur_granulepos = (current_frame + 1) << data->ti.keyframe_granule_shift;
					th_decode_ctl(
						data->td, TH_DECCTL_SET_GRANPOS, &cur_granulepos, sizeof(cur_granulepos));
				}
				if (keyframe_found) {
					int64_t videobuf_granulepos;
					if (op.granulepos >= 0) {
						th_decode_ctl(
							data->td, TH_DECCTL_SET_GRANPOS, &op.granulepos, sizeof(op.granulepos));
					}
					int ret = th_decode_packetin(data->td, &op, &videobuf_granulepos);
					if (ret == 0 || ret == TH_DUPFRAME) {
						last_video_time = th_granule_time(data->td, videobuf_granulepos);
						first_frame_decoded = true;
					}
				}
				else {
					current_frame++;
				}
			}
		}
	}

	if (first_frame_decoded) {
		if (is_playing()) {
			th_ycbcr_buffer yuv;
			th_decode_ycbcr_out(data->td, yuv);
			data->video_write(yuv);
			data->current_frame_time = last_video_time;
		}
		else {
			data->next_frame_time = data->current_frame_time;
			data->video_ready = true;
		}
	}
}

int VideoStreamPlayback::get_channels() const
{
	_channel_count = data->vi.channels;
	return data->vi.channels;
}

void VideoStreamPlayback::set_audio_track(int p_idx) { data->audio_track = p_idx; }

int VideoStreamPlayback::get_mix_rate() const { return data->vi.rate; }

VideoStreamPlayback::VideoStreamPlayback()
{
	data = memnew(TheoraData);
	data->texture.instantiate();
}

VideoStreamPlayback::~VideoStreamPlayback()
{
	data->clear();
	memdelete(data);
	data = nullptr;
}

Ref<VideoStreamPlayback> VideoStream::instantiate_playback()
{
	Ref<VideoStreamPlayback> pb = memnew(VideoStreamPlayback);
	pb->set_audio_track(audio_track);
	pb->set_file(file);
	return pb;
}

static Ref<Resource> _theora_res_load(const String& p_path, const String& p_original_path,
	Error* r_error, bool p_use_sub_threads, float* r_progress, ResourceFormatLoader::CacheMode p_cache_mode)
{
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	if (f.is_null()) {
		if (r_error) {
			*r_error = ERR_CANT_OPEN;
		}
		return Ref<Resource>();
	}
	Ref<VideoStream> stream;
	stream.instantiate();
	stream->set_file(p_path);
	if (r_error) {
		*r_error = OK;
	}
	return stream;
}
static bool _theora_res_handles_type(const String& p_type) { return p_type == "VideoStream"; }
static String _theora_res_get_type(const String& p_path) { return p_path.has_extension("ogv") ? "VideoStream" : ""; }
static const char* const _theora_res_exts[] = { "ogv", nullptr };

#ifdef TOOLS_ENABLED
#include <cstdlib>

// For reference, see:
// - https://stackoverflow.com/a/9467305
// - https://en.wikipedia.org/wiki/YCbCr#Approximate_8-bit_matrices_for_BT.601

static void _rgb2yuv420(uint8_t *y, uint8_t *u, uint8_t *v, uint8_t *rgb, size_t width, size_t height, size_t pixel_size) {
	size_t uvpos = 0;
	size_t i = 0;
	for (size_t line = 0; line < height; line += 2) {
		for (size_t x = 0; x < width; x += 2) {
			uint8_t r = rgb[pixel_size * i];
			uint8_t g = rgb[pixel_size * i + 1];
			uint8_t b = rgb[pixel_size * i + 2];

			y[i++] = ((66 * r + 129 * g + 25 * b) >> 8) + 16;

			u[uvpos] = ((-38 * r + -74 * g + 112 * b) >> 8) + 128;
			v[uvpos] = ((112 * r + -94 * g + -18 * b) >> 8) + 128;
			uvpos++;

			r = rgb[pixel_size * i];
			g = rgb[pixel_size * i + 1];
			b = rgb[pixel_size * i + 2];

			y[i++] = ((66 * r + 129 * g + 25 * b) >> 8) + 16;
		}
		for (size_t x = 0; x < width; x += 1) {
			uint8_t r = rgb[pixel_size * i];
			uint8_t g = rgb[pixel_size * i + 1];
			uint8_t b = rgb[pixel_size * i + 2];

			y[i++] = ((66 * r + 129 * g + 25 * b) >> 8) + 16;
		}
	}
}

static void rgb2yuv420(uint8_t *y, uint8_t *u, uint8_t *v, uint8_t *rgb, size_t width, size_t height) {
	_rgb2yuv420(y, u, v, rgb, width, height, 3);
}

static void rgba2yuv420(uint8_t *y, uint8_t *u, uint8_t *v, uint8_t *rgba, size_t width, size_t height) {
	_rgb2yuv420(y, u, v, rgba, width, height, 4);
}

#include <cstdlib>

void MovieWriter::OGVState::push_audio(const int32_t* p_audio_data)
{
	// Read and process more audio.
	float** vorbis_buffer = vorbis_analysis_buffer(&vd, audio_frames);

	// Deinterleave samples.
	uint32_t count = 0;
	for (uint32_t i = 0; i < audio_frames; i++) {
		for (uint32_t j = 0; j < audio_ch; j++) {
			vorbis_buffer[j][i] = p_audio_data[count] / 2147483647.f;
			count++;
		}
	}

	vorbis_analysis_wrote(&vd, audio_frames);
}

void MovieWriter::OGVState::pull_audio(bool p_last)
{
	ogg_packet op;

	while (vorbis_analysis_blockout(&vd, &vb) > 0) {
		// Analysis, assume we want to use bitrate management.
		vorbis_analysis(&vb, nullptr);
		vorbis_bitrate_addblock(&vb);

		// Weld packets into the bitstream.
		while (vorbis_bitrate_flushpacket(&vd, &op) > 0) {
			ogg_stream_packetin(&vo, &op);
		}
	}

	if (p_last) {
		vorbis_analysis_wrote(&vd, 0);
		pull_audio();
	}
}

void MovieWriter::OGVState::push_video(const Ref<Image>& p_image)
{
	PackedByteArray data = p_image->get_data();
	if (p_image->get_format() == Image::FORMAT_RGBA8) {
		rgba2yuv420(y, u, v, data.ptrw(), p_image->get_width(), p_image->get_height());
	}
	else {
		rgb2yuv420(y, u, v, data.ptrw(), p_image->get_width(), p_image->get_height());
	}
	th_encode_ycbcr_in(td, ycbcr);
}

void MovieWriter::OGVState::pull_video(bool p_last)
{
	ogg_packet op;

	int ret = 0;
	do {
		ret = th_encode_packetout(td, p_last, &op);
		if (ret > 0) {
			ogg_stream_packetin(&to, &op);
		}
	} while (ret > 0);
}

void MovieWriter::OGVState::save_page(ogg_page page)
{
	unsigned int page_size = page.header_len + page.body_len;
	if (page_size > backup_page_size) {
		backup_page_data = (unsigned char*)memrealloc(backup_page_data, page_size);
		backup_page_size = page_size;
	}
	backup_page.header = backup_page_data;
	backup_page.header_len = page.header_len;
	backup_page.body = backup_page_data + page.header_len;
	backup_page.body_len = page.body_len;
	memcpy(backup_page.header, page.header, page.header_len);
	memcpy(backup_page.body, page.body, page.body_len);
}

void MovieWriter::OGVState::restore_page(ogg_page* page)
{
	page->header = backup_page.header;
	page->header_len = backup_page.header_len;
	page->body = backup_page.body;
	page->body_len = backup_page.body_len;
}

// The added complexity here is because we have to ensure pages are written in ascending timestamp
// order. libOgg doesn't allow checking the next page granulepos without requesting the page, and
// once requested it can't be returned, thus, we need to save it so that it doesn't get erased by
// the next `ogg_stream_packetin` call.
void MovieWriter::OGVState::write_to_file(Ref<FileAccess>& f, bool p_finish)
{
	if (audio_flag) {
		restore_page(&audio_page);
	}
	else {
		audio_flag = ogg_stream_flush(&vo, &audio_page);
	}
	if (video_flag) {
		restore_page(&video_page);
	}
	else {
		video_flag = ogg_stream_flush(&to, &video_page);
	}

	bool finishing = p_finish && (audio_flag || video_flag);
	while (finishing || (audio_flag && video_flag)) {
		double audiotime = vorbis_granule_time(&vd, ogg_page_granulepos(&audio_page));
		double videotime = th_granule_time(td, ogg_page_granulepos(&video_page));
		bool video_first = audiotime >= videotime;

		if (video_flag && video_first) {
			// Flush a video page.
			f->store_buffer(video_page.header, video_page.header_len);
			f->store_buffer(video_page.body, video_page.body_len);
			video_flag = ogg_stream_flush(&to, &video_page) > 0;
		}
		else {
			// Flush an audio page.
			f->store_buffer(audio_page.header, audio_page.header_len);
			f->store_buffer(audio_page.body, audio_page.body_len);
			audio_flag = ogg_stream_flush(&vo, &audio_page) > 0;
		}
		finishing = p_finish && (audio_flag || video_flag);
	}

	if (video_flag) {
		save_page(video_page);
	}
	else if (audio_flag) {
		save_page(audio_page);
	}
}

Error MovieWriter::_write_begin_ogv(
	const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path)
{
	ERR_FAIL_COND_V_MSG((p_movie_size.width & 1) || (p_movie_size.height & 1), ERR_UNAVAILABLE,
		"Both video dimensions must be even.");
	if (!ogv) {
		ogv = memnew(OGVState);
	}
	base_path = p_base_path.get_basename();
	if (base_path.is_relative_path()) {
		base_path = "res://" + base_path;
	}
	base_path += ".ogv";

	f = FileAccess::open(base_path, FileAccess::WRITE_READ);
	ERR_FAIL_COND_V(f.is_null(), ERR_CANT_OPEN);

	fps = p_fps;
	ogv->audio_ch = 2;
	switch (speaker_mode) {
	case AudioServer::SPEAKER_MODE_STEREO: ogv->audio_ch = 2; break;
	case AudioServer::SPEAKER_SURROUND_31: ogv->audio_ch = 4; break;
	case AudioServer::SPEAKER_SURROUND_51: ogv->audio_ch = 6; break;
	case AudioServer::SPEAKER_SURROUND_71: ogv->audio_ch = 8; break;
	}
	ogv->audio_frames = mix_rate / fps;

	srand(time(nullptr));
	ogg_stream_init(&ogv->to, rand());
	ogg_stream_init(&ogv->vo, rand());

	vorbis_info_init(&ogv->vi);
	int ret = vorbis_encode_init_vbr(&ogv->vi, ogv->audio_ch, mix_rate, ogv->audio_quality);
	ERR_FAIL_COND_V_MSG(ret, ERR_UNAVAILABLE,
		"The Ogg Vorbis encoder couldn't set up a mode according to the requested quality or bitrate.");

	vorbis_comment_init(&ogv->vc);
	vorbis_analysis_init(&ogv->vd, &ogv->vi);
	vorbis_block_init(&ogv->vd, &ogv->vb);

	int pic_w = p_movie_size.width;
	int pic_h = p_movie_size.height;
	int frame_w = (pic_w + 15) & ~0xF;
	int frame_h = (pic_h + 15) & ~0xF;
	int pic_x = (frame_w - pic_w) / 2 & ~1;
	int pic_y = (frame_h - pic_h) / 2 & ~1;

	ogv->y = (uint8_t*)memalloc(pic_w * pic_h);
	ogv->u = (uint8_t*)memalloc(pic_w * pic_h / 4);
	ogv->v = (uint8_t*)memalloc(pic_w * pic_h / 4);

	ogv->ycbcr[0].width = pic_w; ogv->ycbcr[0].height = pic_h; ogv->ycbcr[0].stride = pic_w; ogv->ycbcr[0].data = ogv->y;
	ogv->ycbcr[1].width = pic_w / 2; ogv->ycbcr[1].height = pic_h / 2; ogv->ycbcr[1].stride = pic_w / 2; ogv->ycbcr[1].data = ogv->u;
	ogv->ycbcr[2].width = pic_w / 2; ogv->ycbcr[2].height = pic_h / 2; ogv->ycbcr[2].stride = pic_w / 2; ogv->ycbcr[2].data = ogv->v;

	th_info_init(&ogv->ti);
	ogv->ti.frame_width = frame_w;
	ogv->ti.frame_height = frame_h;
	ogv->ti.pic_width = pic_w;
	ogv->ti.pic_height = pic_h;
	ogv->ti.pic_x = pic_x;
	ogv->ti.pic_y = pic_y;
	ogv->ti.fps_numerator = fps;
	ogv->ti.fps_denominator = 1;
	ogv->ti.aspect_numerator = 1;
	ogv->ti.aspect_denominator = 1;
	ogv->ti.colorspace = TH_CS_UNSPECIFIED;
	ogv->ti.target_bitrate = (int)(64870 * (ogg_int64_t)ogv->video_bitrate >> 16);
	ogv->ti.quality = ogv->video_quality * 63;
	ogv->ti.pixel_fmt = TH_PF_420;
	ogv->td = th_encode_alloc(&ogv->ti);
	th_info_clear(&ogv->ti);
	ERR_FAIL_NULL_V_MSG(ogv->td, ERR_UNCONFIGURED, "Couldn't create a Theora encoder instance.");

	ret = th_encode_ctl(ogv->td, TH_ENCCTL_SET_KEYFRAME_FREQUENCY_FORCE, &ogv->keyframe_frequency, sizeof(ogv->keyframe_frequency));
	if (ret < 0) {
		ERR_PRINT("Couldn't set keyframe interval.");
	}
	if (ogv->speed >= 0) {
		int speed_max = 0;
		if (th_encode_ctl(ogv->td, TH_ENCCTL_GET_SPLEVEL_MAX, &speed_max, sizeof(speed_max)) < 0) {
			speed_max = 0;
		}
		if (th_encode_ctl(ogv->td, TH_ENCCTL_SET_SPLEVEL, &ogv->speed, sizeof(ogv->speed)) < 0) {
			th_encode_ctl(ogv->td, TH_ENCCTL_SET_SPLEVEL, &speed_max, sizeof(speed_max));
		}
	}

	th_comment_init(&ogv->tc);
	ogg_packet op;
	if (th_encode_flushheader(ogv->td, &ogv->tc, &op) <= 0) {
		ERR_FAIL_V_MSG(ERR_UNCONFIGURED, "Internal Theora library error.");
	}
	ogg_stream_packetin(&ogv->to, &op);
	if (ogg_stream_pageout(&ogv->to, &ogv->video_page) != 1) {
		ERR_FAIL_V_MSG(ERR_UNCONFIGURED, "Internal Ogg library error.");
	}
	f->store_buffer(ogv->video_page.header, ogv->video_page.header_len);
	f->store_buffer(ogv->video_page.body, ogv->video_page.body_len);

	while (true) {
		ret = th_encode_flushheader(ogv->td, &ogv->tc, &op);
		if (ret < 0) {
			ERR_FAIL_V_MSG(ERR_UNCONFIGURED, "Internal Theora library error.");
		}
		if (ret == 0) {
			break;
		}
		ogg_stream_packetin(&ogv->to, &op);
	}

	ogg_packet id, comment, code;
	if (vorbis_analysis_headerout(&ogv->vd, &ogv->vc, &id, &comment, &code) < 0) {
		ERR_FAIL_V_MSG(ERR_UNCONFIGURED, "Internal Vorbis library error.");
	}
	ogg_stream_packetin(&ogv->vo, &id);
	if (ogg_stream_pageout(&ogv->vo, &ogv->audio_page) != 1) {
		ERR_FAIL_V_MSG(ERR_UNCONFIGURED, "Internal Ogg library error.");
	}
	f->store_buffer(ogv->audio_page.header, ogv->audio_page.header_len);
	f->store_buffer(ogv->audio_page.body, ogv->audio_page.body_len);
	ogg_stream_packetin(&ogv->vo, &comment);
	ogg_stream_packetin(&ogv->vo, &code);

	while ((ret = ogg_stream_flush(&ogv->to, &ogv->video_page)) != 0) {
		if (ret < 0) {
			ERR_FAIL_V_MSG(ERR_UNCONFIGURED, "Internal Ogg library error.");
		}
		f->store_buffer(ogv->video_page.header, ogv->video_page.header_len);
		f->store_buffer(ogv->video_page.body, ogv->video_page.body_len);
	}
	while ((ret = ogg_stream_flush(&ogv->vo, &ogv->audio_page)) != 0) {
		if (ret < 0) {
			ERR_FAIL_V_MSG(ERR_UNCONFIGURED, "Internal Ogg library error.");
		}
		f->store_buffer(ogv->audio_page.header, ogv->audio_page.header_len);
		f->store_buffer(ogv->audio_page.body, ogv->audio_page.body_len);
	}
	return OK;
}

Error MovieWriter::_write_frame_ogv(const Ref<Image>& p_image, const int32_t* p_audio_data)
{
	ERR_FAIL_COND_V(f.is_null() || ogv == nullptr || ogv->td == nullptr, ERR_UNCONFIGURED);
	frame_count++;
	ogv->pull_audio();
	ogv->pull_video();
	if ((frame_count % 8) == 0) {
		ogv->write_to_file(f, false);
	}
	ogv->push_audio(p_audio_data);
	ogv->push_video(p_image);
	return OK;
}

void MovieWriter::_write_end_ogv()
{
	if (!ogv) {
		return;
	}
	if (ogv->td) {
		ogv->pull_audio(true);
		ogv->pull_video(true);
		ogv->write_to_file(f, true);
		th_encode_free(ogv->td);
		ogv->td = nullptr;
		ogg_stream_clear(&ogv->vo);
		vorbis_block_clear(&ogv->vb);
		vorbis_dsp_clear(&ogv->vd);
		vorbis_comment_clear(&ogv->vc);
		vorbis_info_clear(&ogv->vi);
		ogg_stream_clear(&ogv->to);
		th_comment_clear(&ogv->tc);
	}
	if (ogv->y) { memfree(ogv->y); ogv->y = nullptr; }
	if (ogv->u) { memfree(ogv->u); ogv->u = nullptr; }
	if (ogv->v) { memfree(ogv->v); ogv->v = nullptr; }
	if (ogv->backup_page_data) { memfree(ogv->backup_page_data); ogv->backup_page_data = nullptr; }
	if (f.is_valid()) {
		f.unref();
	}
}
#endif // TOOLS_ENABLED

#ifdef TOOLS_ENABLED
#endif

static Ref<ResourceFormatLoader> resource_loader_theora;
#ifdef TOOLS_ENABLED
static MovieWriter* writer_ogv = nullptr;
#endif

void initialize_theora_module(ModuleInitializationLevel p_level)
{
	switch (p_level) {
	case MODULE_INITIALIZATION_LEVEL_SERVERS: {
#ifdef TOOLS_ENABLED
		writer_ogv = memnew(MovieWriter(MovieWriter::FORMAT_OGV));
		MovieWriter::add_writer(writer_ogv);
#endif
	} break;

	case MODULE_INITIALIZATION_LEVEL_SCENE: {
		resource_loader_theora = Ref<ResourceFormatLoader>(memnew(ResourceFormatLoader(_theora_res_load, _theora_res_exts, _theora_res_handles_type, _theora_res_get_type)));
		ResourceLoader::add_resource_format_loader(resource_loader_theora, true);
	} break;
	default:
		break;
	}
}

void uninitialize_theora_module(ModuleInitializationLevel p_level)
{
	switch (p_level) {
	case MODULE_INITIALIZATION_LEVEL_SCENE: {
		ResourceLoader::remove_resource_format_loader(resource_loader_theora);
		resource_loader_theora.unref();
	} break;

	case MODULE_INITIALIZATION_LEVEL_SERVERS: {
#ifdef TOOLS_ENABLED
		memdelete(writer_ogv);
#endif
	} break;
	default:
		break;
	}
}
#endif // defined(MODULE_THEORA_ENABLED)

MovieWriter::~MovieWriter()
{
#if defined(MODULE_THEORA_ENABLED) && defined(TOOLS_ENABLED)
	if (ogv) {
		memdelete(ogv);
		ogv = nullptr;
	}
#endif
}


Error AudioServer::set_input_device_active(bool) { return OK; }
int AudioDriver::_get_configured_mix_rate() { return 0; }

// ---------------------------------------------------------------------------
// AudioStreamPlayback (WAV)
// ---------------------------------------------------------------------------

const float TRIM_DB_LIMIT = -50;
const int TRIM_FADE_OUT_FRAMES = 500;

void AudioStreamPlayback::_start_wav(double p_from_pos)
{
	if (!wav_state || wav_state->base.is_null() || !wav_state->base->wav_data) {
		return;
	}
	if (wav_state->base->wav_data->format == AudioStream::FORMAT_IMA_ADPCM) {
		// no seeking in IMA_ADPCM
		for (int i = 0; i < 2; i++) {
			wav_state->ima_step_index[i] = 0;
			wav_state->ima_predictor[i] = 0;
			wav_state->ima_loop_step_index[i] = 0;
			wav_state->ima_loop_predictor[i] = 0;
			wav_state->ima_last_nibble[i] = -1;
			wav_state->ima_loop_pos[i] = 0x7FFFFFFF;
			wav_state->ima_window_ofs[i] = 0;
		}
		wav_state->offset = 0;
	} else {
		_seek_wav(p_from_pos);
	}

	wav_state->sign = 1;
	wav_state->active = true;
	begin_resample();
}

void AudioStreamPlayback::_seek_wav(double p_time)
{
	if (!wav_state || wav_state->base.is_null() || !wav_state->base->wav_data) {
		return;
	}
	if (wav_state->base->wav_data->format == AudioStream::FORMAT_IMA_ADPCM) {
		return; // no seeking in ima-adpcm
	}

	double max = wav_state->base->get_length();
	if (p_time < 0) {
		p_time = 0;
	} else if (p_time >= max) {
		p_time = max - 0.001;
	}

	wav_state->offset = int64_t(p_time * wav_state->base->wav_data->mix_rate);
}

template <typename Depth, bool is_stereo, bool is_ima_adpcm, bool is_qoa>
void AudioStreamPlayback::_decode_wav_samples(const Depth* p_src, AudioFrame* p_dst,
	int64_t& p_offset, int8_t& p_increment, uint32_t p_amount)
{
	int32_t final = 0, final_r = 0;
	while (p_amount) {
		p_amount--;
		int64_t pos = p_offset << (is_stereo && !is_ima_adpcm && !is_qoa ? 1 : 0);

		if (is_ima_adpcm) {
			int64_t sample_pos = pos + wav_state->ima_window_ofs[0];

			while (sample_pos > wav_state->ima_last_nibble[0]) {
				static const int16_t _ima_adpcm_step_table[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16,
					17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
					118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494,
					544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878,
					2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484,
					7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
					22385, 24623, 27086, 29794, 32767};

				static const int8_t _ima_adpcm_index_table[16] = {
					-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

				for (int i = 0; i < (is_stereo ? 2 : 1); i++) {
					int16_t nibble, diff, step;

					wav_state->ima_last_nibble[i]++;

					uint8_t nbb =
						p_src[(wav_state->ima_last_nibble[i] >> 1) * (is_stereo ? 2 : 1) + i];
					nibble = (wav_state->ima_last_nibble[i] & 1) ? (nbb >> 4) : (nbb & 0xF);
					step = _ima_adpcm_step_table[wav_state->ima_step_index[i]];

					wav_state->ima_step_index[i] += _ima_adpcm_index_table[nibble];
					if (wav_state->ima_step_index[i] < 0) {
						wav_state->ima_step_index[i] = 0;
					}
					if (wav_state->ima_step_index[i] > 88) {
						wav_state->ima_step_index[i] = 88;
					}

					diff = step >> 3;
					if (nibble & 1) {
						diff += step >> 2;
					}
					if (nibble & 2) {
						diff += step >> 1;
					}
					if (nibble & 4) {
						diff += step;
					}
					if (nibble & 8) {
						diff = -diff;
					}

					wav_state->ima_predictor[i] += diff;
					if (wav_state->ima_predictor[i] < -0x8000) {
						wav_state->ima_predictor[i] = -0x8000;
					} else if (wav_state->ima_predictor[i] > 0x7FFF) {
						wav_state->ima_predictor[i] = 0x7FFF;
					}

					if (wav_state->ima_last_nibble[i] == wav_state->ima_loop_pos[i]) {
						wav_state->ima_loop_step_index[i] = wav_state->ima_step_index[i];
						wav_state->ima_loop_predictor[i] = wav_state->ima_predictor[i];
					}
				}
			}

			final = wav_state->ima_predictor[0];
			if (is_stereo) {
				final_r = wav_state->ima_predictor[1];
			}
		} else if (is_qoa) {
			uint64_t new_data_ofs = 8 + pos / QOA_FRAME_LEN * wav_state->qoa_frame_len;

			if (wav_state->qoa_data_ofs != new_data_ofs) {
				wav_state->qoa_data_ofs = new_data_ofs;
				const uint8_t* ofs_src = (uint8_t*)p_src + wav_state->qoa_data_ofs;
				qoa_decode_frame(ofs_src, wav_state->qoa_frame_len, &wav_state->qoa_desc_val,
					wav_state->qoa_dec.ptr(), nullptr);
			}

			uint32_t dec_idx = pos % QOA_FRAME_LEN << (is_stereo ? 1 : 0);

			final = wav_state->qoa_dec[dec_idx];
			if (is_stereo) {
				final_r = wav_state->qoa_dec[dec_idx + 1];
			}
		} else {
			final = p_src[pos];
			if (is_stereo) {
				final_r = p_src[pos + 1];
			}
			if constexpr (sizeof(Depth) == 1) {
				final <<= 8;
				if (is_stereo) {
					final_r <<= 8;
				}
			}
		}

		if (!is_stereo) {
			final_r = final;
		}

		p_dst->left = final / 32767.0;
		p_dst->right = final_r / 32767.0;
		p_dst++;

		p_offset += p_increment;
	}
}

int AudioStreamPlayback::_mix_wav_internal(AudioFrame* p_buffer, int p_frames)
{
	if (!wav_state || wav_state->base.is_null() || !wav_state->base->wav_data ||
		wav_state->base->wav_data->data.is_empty() || !wav_state->active) {
		for (int i = 0; i < p_frames; i++) {
			p_buffer[i] = AudioFrame(0, 0);
		}
		return 0;
	}

	const AudioStream::WAVData& wd = *wav_state->base->wav_data;
	uint64_t len = wd.data.size();
	switch (wd.format) {
	case AudioStream::FORMAT_8_BITS:
		len /= 1;
		break;
	case AudioStream::FORMAT_16_BITS:
		len /= 2;
		break;
	case AudioStream::FORMAT_IMA_ADPCM:
		len *= 2;
		break;
	case AudioStream::FORMAT_QOA:
		len = wav_state->qoa_desc_val.samples * wav_state->qoa_desc_val.channels;
		break;
	}

	if (wd.stereo) {
		len /= 2;
	}

	int64_t loop_begin = wd.loop_begin;
	int64_t loop_end = wd.loop_end;
	int64_t begin_limit = (wd.loop_mode != AudioStream::LOOP_DISABLED) ? loop_begin : 0;
	int64_t end_limit = (wd.loop_mode != AudioStream::LOOP_DISABLED) ? loop_end : len - 1;
	bool is_stereo = wd.stereo;

	int32_t todo = p_frames;

	if (wd.loop_mode == AudioStream::LOOP_BACKWARD) {
		wav_state->sign = -1;
	}

	int8_t increment = wav_state->sign;

	AudioStream::WAVLoopMode loop_format = wd.loop_mode;
	AudioStream::WAVFormat format = wd.format;

	const uint8_t* data = wd.data.ptr();
	AudioFrame* dst_buff = p_buffer;

	if (format == AudioStream::FORMAT_IMA_ADPCM) {
		if (loop_format != AudioStream::LOOP_DISABLED) {
			wav_state->ima_loop_pos[0] = loop_begin;
			wav_state->ima_loop_pos[1] = loop_begin;
			loop_format = AudioStream::LOOP_FORWARD;
		}
	}

	while (todo > 0) {
		int64_t limit = 0;
		int32_t target = 0, aux = 0;

		if (increment < 0) {
			if (loop_format != AudioStream::LOOP_DISABLED && wav_state->offset < loop_begin) {
				if (loop_format == AudioStream::LOOP_PINGPONG) {
					wav_state->offset = loop_begin + (loop_begin - wav_state->offset);
					increment = -increment;
					wav_state->sign *= -1;
				} else {
					wav_state->offset = loop_end - (loop_begin - wav_state->offset);
				}
			} else {
				if (wav_state->offset < 0) {
					wav_state->active = false;
					break;
				}
			}
		} else {
			if (loop_format != AudioStream::LOOP_DISABLED && wav_state->offset >= loop_end) {
				if (loop_format == AudioStream::LOOP_PINGPONG) {
					wav_state->offset = loop_end - (wav_state->offset - loop_end);
					increment = -increment;
					wav_state->sign *= -1;
				} else {
					if (format == AudioStream::FORMAT_IMA_ADPCM) {
						for (int i = 0; i < 2; i++) {
							wav_state->ima_step_index[i] = wav_state->ima_loop_step_index[i];
							wav_state->ima_predictor[i] = wav_state->ima_loop_predictor[i];
							wav_state->ima_last_nibble[i] = loop_begin;
						}
						wav_state->offset = loop_begin;
					} else {
						wav_state->offset = loop_begin + (wav_state->offset - loop_end);
					}
				}
			} else {
				if ((uint64_t)wav_state->offset >= len) {
					wav_state->active = false;
					break;
				}
			}
		}

		limit = (increment < 0) ? begin_limit : end_limit;
		aux = (limit - wav_state->offset) / increment + 1;
		target = (aux < todo) ? aux : todo;

		if (target <= 0) {
			wav_state->active = false;
			break;
		}

		todo -= target;

		switch (wd.format) {
		case AudioStream::FORMAT_8_BITS: {
			if (is_stereo) {
				_decode_wav_samples<int8_t, true, false, false>(
					(int8_t*)data, dst_buff, wav_state->offset, increment, target);
			} else {
				_decode_wav_samples<int8_t, false, false, false>(
					(int8_t*)data, dst_buff, wav_state->offset, increment, target);
			}
		} break;
		case AudioStream::FORMAT_16_BITS: {
			if (is_stereo) {
				_decode_wav_samples<int16_t, true, false, false>(
					(int16_t*)data, dst_buff, wav_state->offset, increment, target);
			} else {
				_decode_wav_samples<int16_t, false, false, false>(
					(int16_t*)data, dst_buff, wav_state->offset, increment, target);
			}
		} break;
		case AudioStream::FORMAT_IMA_ADPCM: {
			if (is_stereo) {
				_decode_wav_samples<int8_t, true, true, false>(
					(int8_t*)data, dst_buff, wav_state->offset, increment, target);
			} else {
				_decode_wav_samples<int8_t, false, true, false>(
					(int8_t*)data, dst_buff, wav_state->offset, increment, target);
			}
		} break;
		case AudioStream::FORMAT_QOA: {
			if (is_stereo) {
				_decode_wav_samples<uint8_t, true, false, true>(
					(uint8_t*)data, dst_buff, wav_state->offset, increment, target);
			} else {
				_decode_wav_samples<uint8_t, false, false, true>(
					(uint8_t*)data, dst_buff, wav_state->offset, increment, target);
			}
		} break;
		}

		dst_buff += target;
	}

	if (todo) {
		int mixed_frames = p_frames - todo;
		for (int i = mixed_frames; i < p_frames; i++) {
			p_buffer[i] = AudioFrame(0, 0);
		}
		return mixed_frames;
	}
	return p_frames;
}

// ---------------------------------------------------------------------------
// AudioStream (WAV)
// ---------------------------------------------------------------------------

void AudioStream::set_format(WAVFormat p_format)
{
	if (wav_data) {
		wav_data->format = p_format;
	}
}

AudioStream::WAVFormat AudioStream::get_format() const
{
	return wav_data ? wav_data->format : FORMAT_8_BITS;
}

void AudioStream::set_loop_mode(WAVLoopMode p_loop_mode)
{
	if (wav_data) {
		wav_data->loop_mode = p_loop_mode;
	}
}

AudioStream::WAVLoopMode AudioStream::get_loop_mode() const
{
	return wav_data ? wav_data->loop_mode : LOOP_DISABLED;
}

void AudioStream::set_loop_begin(int p_frame)
{
	if (wav_data) {
		wav_data->loop_begin = p_frame;
	}
}

int AudioStream::get_loop_begin() const
{
	return wav_data ? (int)wav_data->loop_begin : 0;
}

void AudioStream::set_loop_end(int p_frame)
{
	if (wav_data) {
		wav_data->loop_end = p_frame;
	}
}

int AudioStream::get_loop_end() const
{
	return wav_data ? (int)wav_data->loop_end : 0;
}

void AudioStream::set_stereo(bool p_enable)
{
	if (wav_data) {
		wav_data->stereo = p_enable;
	}
}

bool AudioStream::is_stereo() const
{
	return wav_data ? wav_data->stereo : false;
}

Error AudioStream::save_to_wav(const String& p_path)
{
	ERR_FAIL_COND_V(kind != KIND_WAV || !wav_data, ERR_UNAVAILABLE);
	if (wav_data->format == FORMAT_IMA_ADPCM || wav_data->format == FORMAT_QOA) {
		WARN_PRINT("Saving IMA_ADPCM and QOA samples is not supported yet");
		return ERR_UNAVAILABLE;
	}

	uint64_t sub_chunk_2_size = wav_data->data.size();
	ERR_FAIL_COND_V_MSG(sub_chunk_2_size > UINT32_MAX - 36, ERR_FILE_CANT_WRITE,
		"Data size exceeds maximum WAV file size of 4 GiB.");

	int format_code = (wav_data->format == FORMAT_IMA_ADPCM) ? 3 : 1;
	int n_channels = wav_data->stereo ? 2 : 1;
	long sample_rate = wav_data->mix_rate;

	int byte_pr_sample = 0;
	switch (wav_data->format) {
	case FORMAT_8_BITS:
		byte_pr_sample = 1;
		break;
	case FORMAT_16_BITS:
	case FORMAT_QOA:
		byte_pr_sample = 2;
		break;
	case FORMAT_IMA_ADPCM:
		byte_pr_sample = 4;
		break;
	}

	String file_path = p_path;
	if (file_path.substr(file_path.length() - 4, 4).to_lower() != ".wav") {
		file_path += ".wav";
	}

	Ref<FileAccess> file = FileAccess::open(file_path, FileAccess::WRITE);
	ERR_FAIL_COND_V(file.is_null(), ERR_FILE_CANT_WRITE);

	file->store_string("RIFF");
	file->store_32(sub_chunk_2_size + 36);
	file->store_string("WAVE");
	file->store_string("fmt ");
	file->store_32(16);
	file->store_16(format_code);
	file->store_16(n_channels);
	file->store_32(sample_rate);
	file->store_32(sample_rate * n_channels * byte_pr_sample);
	file->store_16(n_channels * byte_pr_sample);
	file->store_16(byte_pr_sample * 8);
	file->store_string("data");
	file->store_32(sub_chunk_2_size);

	const uint8_t* read_data = wav_data->data.ptr();
	switch (wav_data->format) {
	case FORMAT_8_BITS:
		for (uint64_t i = 0; i < sub_chunk_2_size; i++) {
			uint8_t data_point = (read_data[i] + 128);
			file->store_8(data_point);
		}
		break;
	case FORMAT_16_BITS:
	case FORMAT_QOA:
		for (uint64_t i = 0; i < sub_chunk_2_size / 2; i++) {
			uint16_t data_point = decode_uint16(&read_data[i * 2]);
			file->store_16(data_point);
		}
		break;
	case FORMAT_IMA_ADPCM:
		break;
	}

	return OK;
}

// ---------------------------------------------------------------------------
// VideoStream
// ---------------------------------------------------------------------------

void VideoStream::set_file(const String& p_file)
{
	file = p_file;
	emit_changed();
}

String VideoStream::get_file() { return file; }

VideoStream::VideoStream() {}

VideoStream::~VideoStream() {}

void VideoStream::set_audio_track(int p_track) { audio_track = p_track; }

#ifndef MODULE_THEORA_ENABLED
Ref<VideoStreamPlayback> VideoStream::instantiate_playback()
{
	ERR_FAIL_V_MSG(Ref<VideoStreamPlayback>(), "Theora module is disabled.");
}
#endif // MODULE_THEORA_ENABLED

// ---------------------------------------------------------------------------
// VideoStreamPlayback
// ---------------------------------------------------------------------------

void VideoStreamPlayback::set_mix_callback(AudioMixCallback p_callback, void* p_userdata)
{
	mix_callback = p_callback;
	mix_udata = p_userdata;
}

int VideoStreamPlayback::mix_audio(int num_frames, PackedFloat32Array buffer, int offset)
{
	if (num_frames <= 0) {
		return 0;
	}
	if (!mix_callback) {
		return -1;
	}
	ERR_FAIL_INDEX_V(offset, buffer.size(), -1);
	ERR_FAIL_INDEX_V(
		(_channel_count < 1 ? 1 : _channel_count) * num_frames - 1, buffer.size() - offset, -1);
	return mix_callback(mix_udata, buffer.ptr() + offset, num_frames);
}

#ifndef MODULE_THEORA_ENABLED

VideoStreamPlayback::VideoStreamPlayback() {}

VideoStreamPlayback::~VideoStreamPlayback() {}

void VideoStreamPlayback::stop() {}

void VideoStreamPlayback::play() {}

bool VideoStreamPlayback::is_playing() const { return false; }

void VideoStreamPlayback::set_paused(bool p_paused) {}

bool VideoStreamPlayback::is_paused() const { return false; }

double VideoStreamPlayback::get_length() const { return 0.0; }

double VideoStreamPlayback::get_playback_position() const { return 0.0; }

void VideoStreamPlayback::seek(double p_time) {}

void VideoStreamPlayback::set_file(const String& p_file) {}

void VideoStreamPlayback::set_audio_track(int p_idx) {}

Ref<Texture2D> VideoStreamPlayback::get_texture() const { return Ref<Texture2D>(); }

void VideoStreamPlayback::update(double p_delta) {}

int VideoStreamPlayback::get_channels() const { return 0; }

int VideoStreamPlayback::get_mix_rate() const { return 0; }

#endif // MODULE_THEORA_ENABLED


/**************************************************************************/
/*  audio_media_servers.cpp                                               */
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

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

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

	Window* main_window = Window::get_from_id(DisplayServerEnums::MAIN_WINDOW_ID);
	if (main_window) {
		main_window->set_title(vformat("MovieWriter: Frame %d (time: %s) - %s",
			Engine::get_frames_drawn(), movie_time, project_name));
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

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifdef TOOLS_ENABLED
#define MARK_EDITED this->obj->set_edited(true);
#else
#define MARK_EDITED
#endif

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

PackedStringArray AudioDriver::get_output_device_list()
{
	PackedStringArray list;

	list.push_back("Default");

	return list;
}

String AudioDriver::get_output_device() { return "Default"; }

PackedStringArray AudioDriver::get_input_device_list()
{
	PackedStringArray list;

	list.push_back("Default");

	return list;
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
		int cs = std::get<5>(*master).size();

		// Take away 1 from the stride, as we are manually incrementing by 1 for stereo.
		uintptr_t stride_minus_one = (cs * 2) - 1;

		for (int k = 0; k < cs; k++) {
			// The destination start for data will be the same in all cases.
			int32_t* dest = &p_buffer[from_buf * (cs * 2) + (k * 2)];

#ifdef DEBUG_ENABLED
			if (!data->debug_mute && std::get<1>(std::get<5>(*master)[k])) {
#else
			if (std::get<1>(std::get<5>(*master)[k])) {
#endif // DEBUG_ENABLED
				const AudioFrame* buf = std::get<3>(std::get<5>(*master)[k]).ptr();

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
		std::get<9>(*bus) = i; // might be moved around by editor, so..
		for (int k = 0; k < std::get<5>(*bus).size(); k++) {
			std::get<0>(std::get<5>(*bus).write[k]) = false;
		}

		if (std::get<1>(*bus)) {
			// solo chain
			solo_mode = true;
			std::get<4>(*bus) = true;
			do {
				if (bus != data->buses[0]) {
					// everything has a send save for master bus
					if (!data->bus_map.has(std::get<8>(*bus))) {
						bus = data->buses[0]; // send to master
					}
					else {
						int prev_index_cache = std::get<9>(*bus);
						bus = data->bus_map[std::get<8>(*bus)];
						if (prev_index_cache >= std::get<9>(*bus)) { // invalid, send to master
							bus = data->buses[0];
						}
					}

					std::get<4>(*bus) = true;
				}
				else {
					bus = nullptr;
				}

			} while (bus);
		}
		else {
			std::get<4>(*bus) = false;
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

		for (int k = 0; k < std::get<5>(*bus).size(); k++) {
			if (std::get<1>(std::get<5>(*bus)[k]) && !std::get<0>(std::get<5>(*bus)[k])) {
				// Buffer was not used, but it's still active, so it must be cleaned.
				AudioFrame* buf = std::get<3>(std::get<5>(*bus).write[k]).ptrw();

				for (uint32_t j = 0; j < data->buffer_size; j++) {
					buf[j] = AudioFrame(0, 0);
				}
			}
		}

		// Process effects.
		if (!std::get<3>(*bus)) {
			for (int j = 0; j < std::get<6>(*bus).size(); j++) {
				if (!std::get<1>(std::get<6>(*bus)[j])) {
					continue;
				}

#ifdef DEBUG_ENABLED
				uint64_t ticks = OS::get_ticks_usec();
#endif

				for (int k = 0; k < std::get<5>(*bus).size(); k++) {
					if (!(std::get<1>(std::get<5>(*bus)[k]) ||
							std::get<4>(std::get<5>(*bus)[k])[j]->process_silence())) {
						continue;
					}
					std::get<4>(std::get<5>(*bus).write[k]).write[j]->process(
						std::get<3>(std::get<5>(*bus)[k]).ptr(), data->temp_buffer.write[k].ptrw(), data->buffer_size);
				}

				// Swap buffers, so internal buffer always has the right data.
				for (int k = 0; k < std::get<5>(*bus).size(); k++) {
					if (!(std::get<1>(std::get<5>(*data->buses[i])[k]) ||
							std::get<4>(std::get<5>(*bus)[k])[j]->process_silence())) {
						continue;
					}
					SWAP(std::get<3>(std::get<5>(*bus).write[k]), data->temp_buffer.write[k]);
				}

#ifdef DEBUG_ENABLED
				std::get<2>(std::get<6>(*bus).write[j]) += OS::get_ticks_usec() - ticks;
#endif
			}
		}

		// Process send.

		Bus* send = nullptr;

		if (i > 0) {
			// Everything has a send except for the master bus.
			if (!data->bus_map.has(std::get<8>(*bus))) {
				send = data->buses[0];
			}
			else {
				send = data->bus_map[std::get<8>(*bus)];
				if (std::get<9>(*send) >= std::get<9>(*bus)) { // Invalid, send to master.
					send = data->buses[0];
				}
			}
		}

		for (int k = 0; k < std::get<5>(*bus).size(); k++) {
			if (!std::get<1>(std::get<5>(*bus)[k])) {
				std::get<2>(std::get<5>(*bus).write[k]) =
					AudioFrame(AUDIO_MIN_PEAK_DB, AUDIO_MIN_PEAK_DB);
				continue;
			}

			AudioFrame* buf = std::get<3>(std::get<5>(*bus).write[k]).ptrw();

			AudioFrame peak = AudioFrame(0, 0);

			float volume = Math::db_to_linear(std::get<7>(*bus));

			if (solo_mode) {
				if (!std::get<4>(*bus)) {
					volume = 0.0;
				}
			}
			else {
				if (std::get<2>(*bus)) {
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

			std::get<2>(std::get<5>(*bus).write[k]) =
				AudioFrame(Math::linear_to_db(peak.left + AUDIO_PEAK_OFFSET),
					Math::linear_to_db(peak.right + AUDIO_PEAK_OFFSET));

			if (!std::get<0>(std::get<5>(*bus)[k])) {
				// See if any audio is contained, because channel was not used.

				if (MAX(peak.right, peak.left) > Math::db_to_linear(data->channel_disable_threshold_db)) {
					std::get<5>(std::get<5>(*bus).write[k]) = data->mix_frames;
				}
				else if (data->mix_frames - std::get<5>(std::get<5>(*bus)[k]) >
						   data->channel_disable_frames) {
					std::get<1>(std::get<5>(*bus).write[k]) = false;
					continue; // went inactive, don't mix.
				}
			}

			if (send) {
				// If not master bus, send.
				AudioFrame* target_buf = thread_get_channel_mix_buffer(std::get<9>(*send), k);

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
	if (p_buffer < 0 || p_buffer >= std::get<5>(*data->buses[p_bus]).size()) {
		return false;
	}
	return true;
}

AudioFrame* AudioServer::thread_get_channel_mix_buffer(int p_bus, int p_buffer)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), nullptr);
	ERR_FAIL_INDEX_V(p_buffer, std::get<5>(*data->buses[p_bus]).size(), nullptr);

	AudioFrame* buf_data = std::get<3>(std::get<5>(*data->buses.write[p_bus]).write[p_buffer]).ptrw();

	if (!std::get<0>(std::get<5>(*data->buses[p_bus])[p_buffer])) {
		std::get<0>(std::get<5>(*data->buses.write[p_bus]).write[p_buffer]) = true;
		std::get<1>(std::get<5>(*data->buses.write[p_bus]).write[p_buffer]) = true;
		std::get<5>(std::get<5>(*data->buses.write[p_bus]).write[p_buffer]) = data->mix_frames;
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
		return std::get<9>(*data->bus_map[p_name]);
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
	return std::get<0>(*data->buses[p_bus]);
}

int AudioServer::get_bus_index(const String& p_bus_name)
{
	for (int i = 0; i < data->buses.size(); ++i) {
		if (std::get<0>(*data->buses[i]) == p_bus_name) {
			return i;
		}
	}
	return -1;
}

float AudioServer::get_bus_volume_db(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);
	return std::get<7>(*data->buses[p_bus]);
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
	return std::get<5>(*data->buses[p_bus]).size();
}

String AudioServer::get_bus_send(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), String());
	return std::get<8>(*data->buses[p_bus]);
}

bool AudioServer::is_bus_solo(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);

	return std::get<1>(*data->buses[p_bus]);
}

bool AudioServer::is_bus_mute(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);

	return std::get<2>(*data->buses[p_bus]);
}

bool AudioServer::is_bus_bypassing_effects(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);

	return std::get<3>(*data->buses[p_bus]);
}

int AudioServer::get_bus_effect_count(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);

	return std::get<6>(*data->buses[p_bus]).size();
}

Ref<AudioEffectInstance> AudioServer::get_bus_effect_instance(
	int p_bus, int p_effect, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), Ref<AudioEffectInstance>());
	ERR_FAIL_INDEX_V(p_effect, std::get<6>(*data->buses[p_bus]).size(), Ref<AudioEffectInstance>());
	ERR_FAIL_INDEX_V(p_channel, std::get<5>(*data->buses[p_bus]).size(), Ref<AudioEffectInstance>());

	return std::get<4>(std::get<5>(*data->buses[p_bus])[p_channel])[p_effect];
}

Ref<AudioEffect> AudioServer::get_bus_effect(int p_bus, int p_effect)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), Ref<AudioEffect>());
	ERR_FAIL_INDEX_V(p_effect, std::get<6>(*data->buses[p_bus]).size(), Ref<AudioEffect>());

	return std::get<0>(std::get<6>(*data->buses[p_bus])[p_effect]);
}

bool AudioServer::is_bus_effect_enabled(int p_bus, int p_effect)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);
	ERR_FAIL_INDEX_V(p_effect, std::get<6>(*data->buses[p_bus]).size(), false);
	return std::get<1>(std::get<6>(*data->buses[p_bus])[p_effect]);
}

float AudioServer::get_bus_peak_volume_left_db(int p_bus, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);
	ERR_FAIL_INDEX_V(p_channel, std::get<5>(*data->buses[p_bus]).size(), 0);

	return std::get<2>(std::get<5>(*data->buses[p_bus])[p_channel]).left;
}

float AudioServer::get_bus_peak_volume_right_db(int p_bus, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);
	ERR_FAIL_INDEX_V(p_channel, std::get<5>(*data->buses[p_bus]).size(), 0);

	return std::get<2>(std::get<5>(*data->buses[p_bus])[p_channel]).right;
}

bool AudioServer::is_bus_channel_active(int p_bus, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);
	ERR_FAIL_INDEX_V(p_channel, std::get<5>(*data->buses[p_bus]).size(), false);

	return std::get<1>(std::get<5>(*data->buses[p_bus])[p_channel]);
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
		int prev_ch = std::get<5>(*data->buses[i]).size();
		std::get<5>(*data->buses[i]).resize(data->channel_count);
		for (int j = prev_ch; j < data->channel_count; j++) {
			std::get<2>(std::get<5>(*data->buses.write[i]).write[j]) = AudioFrame(AUDIO_MIN_PEAK_DB, AUDIO_MIN_PEAK_DB);
		}
		for (int j = 0; j < data->channel_count; j++) {
			std::get<3>(std::get<5>(*data->buses.write[i]).write[j]).resize(data->buffer_size);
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

void AudioServer::set_bus_volume_db(int, float) {}

void AudioServer::init() {}

void AudioDriverManager::initialize(int) {}

void AudioServer::update() {}

void AudioServer::load_default_bus_layout() {}

void AudioServer::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options)
{
}

#ifdef MARK_EDITED
#undef MARK_EDITED
#endif

#include "servers/display/display_server.h"

Error AudioDriver::init() {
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
	_dummy_active.set();
}

int AudioDriver::get_mix_rate() const {
	return _dummy_mix_rate;
}

AudioDriver::SpeakerMode AudioDriver::get_speaker_mode() const {
	return SpeakerMode(_dummy_speaker_mode);
}

void AudioDriver::lock() {
	_dummy_mutex.lock();
}

void AudioDriver::unlock() {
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
	if (_dummy_use_threads) {
		_dummy_exit_thread.set();
		if (_dummy_thread.is_started()) {
			_dummy_thread.wait_to_finish();
		}
	}

	if (_dummy_samples_in) {
		memdelete_arr(_dummy_samples_in);
	}
}

#include "servers/display/display_server.h"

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

#include "servers/display/display_server.h"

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

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

class EQ {
public:
	enum Preset {
		PRESET_6_BANDS,
		PRESET_8_BANDS,
		PRESET_10_BANDS,
		PRESET_21_BANDS,
		PRESET_31_BANDS
	};

	using BandProcess = std::array<float, 9>;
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
	using Band = std::array<float, 4>;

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

	using Comb = std::tuple<int, float *, float, float, float, int, int>;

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

	using ChorusVoice = std::tuple<float, float, float, float, float, float>;
	static ChorusVoice make_chorus_voice()
	{
		return ChorusVoice(12.0f, 1.0f, 0.0f, 0.0f, MS_CUTOFF_MAX, 0.0f);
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
	AudioStreamWAV::Format format = AudioStreamWAV::FORMAT_16_BITS;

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
using SMBPitchShift = std::tuple<
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	std::array<float, 2 * SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH / 2 + 1>,
	std::array<float, SMB_MAX_FRAME_LENGTH / 2 + 1>,
	std::array<float, 2 * SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	long>;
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

#include "servers/display/display_server.h"

constexpr uint64_t POLYPHONIC_ID_MASK = 0xFFFFFFFF;
constexpr uint64_t POLYPHONIC_INDEX_SHIFT = 32;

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

Ref<AudioSamplePlayback> AudioStreamPlayback::get_sample_playback() const { return nullptr; }

AudioStreamPlayback::AudioStreamPlayback() {}

AudioStreamPlayback::~AudioStreamPlayback()
{
	if (get_sample_playback().is_valid() && likely(AudioServer::is_initialized())) {
		AudioServer::stop_sample_playback(get_sample_playback());
	}
}

void AudioStreamPlayback::begin_resample()
{
	// clear cubic interpolation history
	internal_buffer[0] = AudioFrame(0.0, 0.0);
	internal_buffer[1] = AudioFrame(0.0, 0.0);
	internal_buffer[2] = AudioFrame(0.0, 0.0);
	internal_buffer[3] = AudioFrame(0.0, 0.0);
	// mix buffer
	_mix_internal(internal_buffer + 4, INTERNAL_BUFFER_LEN);
	mix_offset = 0;
}

int AudioStreamPlayback::mix(AudioFrame* p_buffer, float p_rate_scale, int p_frames)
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
		// standard cubic interpolation (great quality/performance ratio)
		// this used to be moved to a LUT for greater performance, but nowadays CPU speed is
		// generally faster than memory.
		float mu = (mix_offset & FP_MASK) / float(FP_LEN);
		AudioFrame y0 = internal_buffer[idx - 3];
		AudioFrame y1 = internal_buffer[idx - 2];
		AudioFrame y2 = internal_buffer[idx - 1];
		AudioFrame y3 = internal_buffer[idx - 0];

		if (idx >= internal_buffer_end && mixed_frames_total == -1) {
			// The internal buffer ends somewhere in this range, and we haven't yet recorded the
			// number of good frames we have.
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
				// internal_buffer[mixed_frames] is the first frame of silence.
				internal_buffer_end = mixed_frames;
			}
			else {
				// The internal buffer does not contain the first frame of silence.
				internal_buffer_end = -1;
			}
			mix_offset -= (INTERNAL_BUFFER_LEN << FP_BITS);
		}
	}
	if (mixed_frames_total == -1 && i == p_frames) {
		mixed_frames_total = p_frames;
	}
	return mixed_frames_total;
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

Ref<AudioSample> AudioStream::generate_sample() const
{
	Ref<AudioSample> as = memnew(AudioSample);
	return as;
}

float AudioStream::get_tagged_frame_offset(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, MAX_TAGGED_OFFSETS, 0);
	return tagged_offsets[p_index];
}

double AudioStream::get_bpm() const { return 0.0; }

bool AudioStream::has_loop() const { return false; }

int AudioStream::get_bar_beats() const { return 4; }

int AudioStream::get_beat_count() const { return 0; }

double AudioStream::get_length() const { return 0.0; }

Ref<AudioStreamPlayback> AudioStream::instantiate_playback() { return Ref<AudioStreamPlayback>(); }

String AudioStream::get_stream_name() const { return ""; }

bool AudioStream::is_monophonic() const { return false; }

double AudioStreamPlayback::get_playback_position() const { return 0.0; }

bool AudioStreamPlayback::is_playing() const { return false; }

void AudioStreamPlayback::start(double p_from_pos) {}

void AudioStreamPlayback::stop() {}

int AudioStreamPlayback::_mix_internal(AudioFrame* p_buffer, int p_frames) { return 0; }

float AudioStreamPlayback::get_stream_sampling_rate() { return 0.0f; }

float AudioStreamPlayback::get_stream_sampling_rate() const { return 0.0f; }

int AudioStreamPlayback::get_loop_count() const { return 0; }

void AudioStreamPlayback::seek(double p_time) {}

void AudioStreamPlayback::tag_used_streams() {}

///////////////////////////////////////
// AudioStreamGenerator / AudioStreamGeneratorPlayback

void AudioStreamGenerator::set_source_mode(SourceMode p_mode)
{
	ERR_FAIL_UNSIGNED_INDEX(p_mode, 2);
	if (source_mode == p_mode) {
		return;
	}
	AudioServer::lock();
	source_mode = p_mode;
	for (AudioStreamGeneratorPlayback* pb : playbacks) {
		pb->stop();
		if (source_mode == SOURCE_BUFFER && pb->buffer.size() == 0) {
			uint32_t target_buffer_size = _get_target_rate() * buffer_len;
			pb->buffer.resize(Math::nearest_shift(target_buffer_size));
			pb->buffer.clear();
		}
	}
	AudioServer::unlock();
}

AudioStreamGenerator::SourceMode AudioStreamGenerator::get_source_mode() const
{
	return source_mode;
}

void AudioStreamGenerator::set_mix_rate(float p_mix_rate) { mix_rate = p_mix_rate; }

float AudioStreamGenerator::get_mix_rate() const { return mix_rate; }

void AudioStreamGenerator::set_mix_rate_mode(
	AudioStreamGenerator::AudioStreamGeneratorMixRate p_mix_rate_mode)
{
	ERR_FAIL_INDEX(p_mix_rate_mode, AudioStreamGeneratorMixRate::MIX_RATE_MAX);
	mix_rate_mode = p_mix_rate_mode;
}

AudioStreamGenerator::AudioStreamGeneratorMixRate AudioStreamGenerator::get_mix_rate_mode() const
{
	return mix_rate_mode;
}

void AudioStreamGenerator::set_buffer_length(float p_seconds) { buffer_len = p_seconds; }

float AudioStreamGenerator::get_buffer_length() const { return buffer_len; }

float AudioStreamGenerator::_get_target_rate() const
{
	switch (mix_rate_mode) {
	case AudioStreamGeneratorMixRate::MIX_RATE_OUTPUT:
		return AudioServer::get_mix_rate();
	case AudioStreamGeneratorMixRate::MIX_RATE_INPUT:
		return AudioServer::get_input_mix_rate();
	default:
		return mix_rate;
	}
}

Ref<AudioStreamPlayback> AudioStreamGenerator::instantiate_playback()
{
	Ref<AudioStreamGeneratorPlayback> playback;
	playback.instantiate();
	playback->generator = Ref<AudioStreamGenerator>(this);
	playbacks.insert(playback.ptr());
	if (source_mode == SOURCE_BUFFER) {
		uint32_t target_buffer_size = _get_target_rate() * buffer_len;
		playback->buffer.resize(Math::nearest_shift(target_buffer_size));
		playback->buffer.clear();
	}
	return playback;
}

double AudioStreamGenerator::get_length() const { return 0; }

bool AudioStreamGenerator::is_monophonic() const { return true; }

bool AudioStreamGeneratorPlayback::push_frame(const Vector2& p_frame)
{
	if (buffer.space_left() < 1) {
		return false;
	}

	AudioFrame f(p_frame);

	buffer.write(&f, 1);
	return true;
}

bool AudioStreamGeneratorPlayback::can_push_buffer(int p_frames) const
{
	return buffer.space_left() >= p_frames;
}

bool AudioStreamGeneratorPlayback::push_buffer(const PackedVector2Array& p_frames)
{
	int to_write = p_frames.size();
	if (buffer.space_left() < to_write) {
		return false;
	}

	const Vector2* r = p_frames.ptr();
	if constexpr (sizeof(real_t) == 4) {
		// write directly
		buffer.write((const AudioFrame*)r, to_write);
	}
	else {
		// convert from double
		AudioFrame buf[2048];
		int ofs = 0;
		while (to_write) {
			int w = MIN(to_write, 2048);
			for (int i = 0; i < w; i++) {
				buf[i] = AudioFrame(r[i + ofs]);
			}
			buffer.write(buf, w);
			ofs += w;
			to_write -= w;
		}
	}
	return true;
}

int AudioStreamGeneratorPlayback::get_frames_available() const { return buffer.space_left(); }

int AudioStreamGeneratorPlayback::get_skips() const { return skips; }

void AudioStreamGeneratorPlayback::clear_buffer()
{
	ERR_FAIL_COND(active);
	buffer.clear();
	mixed = 0;
}

int AudioStreamGeneratorPlayback::mix(AudioFrame* p_buffer, float p_rate_scale, int p_frames)
{
	return AudioStreamPlaybackResampled::mix(p_buffer, p_rate_scale, p_frames);
}

int AudioStreamGeneratorPlayback::_mix_internal(AudioFrame* p_buffer, int p_frames)
{
	if (!active || generator.is_null()) {
		return 0;
	}

	if (generator->source_mode == AudioStreamGenerator::SOURCE_MICROPHONE) {
		return 0;
	}

	int read_amount = buffer.data_left();
	if (p_frames < read_amount) {
		read_amount = p_frames;
	}

	buffer.read(p_buffer, read_amount);

	if (read_amount < p_frames) {
		// Fill with zeros as fallback in case of buffer underrun.
		for (int i = read_amount; i < p_frames; i++) {
			p_buffer[i] = AudioFrame(0, 0);
		}
		skips++;
	}

	mixed += p_frames / generator->_get_target_rate();
	return p_frames;
}

float AudioStreamGeneratorPlayback::get_stream_sampling_rate()
{
	if (generator.is_null()) {
		return 44100.0f;
	}
	if (generator->source_mode == AudioStreamGenerator::SOURCE_MICROPHONE) {
		return AudioDriverManager::get_active_driver()->get_input_mix_rate();
	}
	return generator->_get_target_rate();
}

void AudioStreamGeneratorPlayback::start(double p_from_pos)
{
	if (generator.is_valid() &&
		generator->source_mode == AudioStreamGenerator::SOURCE_MICROPHONE) {
		if (active) {
			return;
		}
		input_ofs = 0;
		if (AudioServer::set_input_device_active(true) == OK) {
			active = true;
			using_microphone = true;
			begin_resample();
		}
		return;
	}

	if (mixed == 0.0f) {
		begin_resample();
	}
	skips = 0;
	active = true;
	mixed = 0.0f;
}

void AudioStreamGeneratorPlayback::stop()
{
	if (active) {
		if (using_microphone) {
			AudioServer::set_input_device_active(false);
			using_microphone = false;
		}
		active = false;
	}
}

bool AudioStreamGeneratorPlayback::is_playing() const { return active; }

int AudioStreamGeneratorPlayback::get_loop_count() const { return 0; }

double AudioStreamGeneratorPlayback::get_playback_position() const
{
	if (generator.is_valid() &&
		generator->source_mode == AudioStreamGenerator::SOURCE_MICROPHONE) {
		return 0;
	}
	return mixed;
}

void AudioStreamGeneratorPlayback::seek(double p_time)
{
	// No seek possible for generator or microphone input.
}

void AudioStreamGeneratorPlayback::tag_used_streams()
{
	if (generator.is_valid()) {
		generator->tag_used(0);
	}
}

AudioStreamGeneratorPlayback::AudioStreamGeneratorPlayback() {}

AudioStreamGeneratorPlayback::~AudioStreamGeneratorPlayback()
{
	if (generator.is_valid()) {
		generator->playbacks.erase(this);
	}
	stop();
}

///////////////////////////////////////
// AudioStreamPolyphonic / AudioStreamPlaybackPolyphonic

AudioStreamPolyphonic::AudioStreamPolyphonic() {}

void AudioStreamPolyphonic::set_mode(Mode p_mode)
{
	ERR_FAIL_UNSIGNED_INDEX(p_mode, 2);
	mode = p_mode;
}

AudioStreamPolyphonic::Mode AudioStreamPolyphonic::get_mode() const { return mode; }

void AudioStreamPolyphonic::set_polyphony(int p_voices)
{
	ERR_FAIL_COND(p_voices < 0 || p_voices > 128);
	polyphony = p_voices;
}

int AudioStreamPolyphonic::get_polyphony() const { return polyphony; }

void AudioStreamPolyphonic::add_stream(int p_index, Ref<AudioStream> p_stream, float p_weight)
{
	if (p_index < 0) {
		p_index = audio_stream_pool.size();
	}
	ERR_FAIL_COND(p_index > audio_stream_pool.size());
	PoolEntry entry(p_stream, p_weight);
	audio_stream_pool.insert(p_index, entry);
}

void AudioStreamPolyphonic::move_stream(int p_index_from, int p_index_to)
{
	ERR_FAIL_INDEX(p_index_from, audio_stream_pool.size());
	if (p_index_to < 0) {
		p_index_to = audio_stream_pool.size() - 1;
	}
	ERR_FAIL_INDEX(p_index_to, audio_stream_pool.size());
	PoolEntry entry = audio_stream_pool[p_index_from];
	audio_stream_pool.remove_at(p_index_from);
	audio_stream_pool.insert(p_index_to, entry);
}

void AudioStreamPolyphonic::remove_stream(int p_index)
{
	ERR_FAIL_INDEX(p_index, audio_stream_pool.size());
	audio_stream_pool.remove_at(p_index);
}

void AudioStreamPolyphonic::set_stream(int p_index, Ref<AudioStream> p_stream)
{
	ERR_FAIL_INDEX(p_index, audio_stream_pool.size());
	audio_stream_pool.write[p_index].first = p_stream;
}

Ref<AudioStream> AudioStreamPolyphonic::get_stream(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, audio_stream_pool.size(), nullptr);
	return audio_stream_pool[p_index].first;
}

void AudioStreamPolyphonic::set_stream_probability_weight(int p_index, float p_weight)
{
	ERR_FAIL_INDEX(p_index, audio_stream_pool.size());
	audio_stream_pool.write[p_index].second = p_weight;
}

float AudioStreamPolyphonic::get_stream_probability_weight(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, audio_stream_pool.size(), 0);
	return audio_stream_pool[p_index].second;
}

void AudioStreamPolyphonic::set_streams_count(int p_count)
{
	int prev = audio_stream_pool.size();
	audio_stream_pool.resize(p_count);
	for (int i = prev; i < p_count; i++) {
		audio_stream_pool.write[i].second = 1.0f;
	}
}

int AudioStreamPolyphonic::get_streams_count() const { return audio_stream_pool.size(); }

void AudioStreamPolyphonic::set_random_pitch(float p_pitch)
{
	if (p_pitch < 1) {
		p_pitch = 1;
	}
	random_pitch_scale = p_pitch;
}

float AudioStreamPolyphonic::get_random_pitch() const { return random_pitch_scale; }

void AudioStreamPolyphonic::set_random_pitch_semitones(float p_semitones)
{
	random_pitch_scale = powf(2, p_semitones * 0.08333333f);
}

float AudioStreamPolyphonic::get_random_pitch_semitones() const
{
	return 12.0f * log2f(MAX(1.0f, random_pitch_scale));
}

void AudioStreamPolyphonic::set_random_volume_offset_db(float p_volume_offset_db)
{
	if (p_volume_offset_db < 0) {
		p_volume_offset_db = 0;
	}
	random_volume_offset_db = p_volume_offset_db;
}

float AudioStreamPolyphonic::get_random_volume_offset_db() const
{
	return random_volume_offset_db;
}

void AudioStreamPolyphonic::set_playback_mode(PlaybackMode p_playback_mode)
{
	playback_mode = p_playback_mode;
}

AudioStreamPolyphonic::PlaybackMode AudioStreamPolyphonic::get_playback_mode() const
{
	return playback_mode;
}

Ref<AudioStreamPlayback> AudioStreamPolyphonic::instance_playback_random()
{
	Ref<AudioStreamPlaybackPolyphonic> playback;
	playback.instantiate();
	playback->mode = MODE_RANDOMIZER;
	playback->parent_stream = Ref<AudioStreamPolyphonic>(this);
	playbacks.insert(playback.ptr());

	double total_weight = 0;
	Vector<PoolEntry> local_pool;
	for (const PoolEntry& entry : audio_stream_pool) {
		if (entry.first.is_valid() && entry.second > 0) {
			local_pool.push_back(entry);
			total_weight += entry.second;
		}
	}
	if (local_pool.is_empty()) {
		return playback;
	}
	double chosen_cumulative_weight = Math::random(0.0, total_weight);
	double cumulative_weight = 0;
	for (PoolEntry& entry : local_pool) {
		cumulative_weight += entry.second;
		if (cumulative_weight > chosen_cumulative_weight) {
			playback->randomizer_playback = entry.first->instantiate_playback();
			last_playback = entry.first;
			break;
		}
	}
	if (playback->randomizer_playback.is_null()) {
		// This indicates a floating point error. Take the last element.
		last_playback = local_pool[local_pool.size() - 1].first;
		playback->randomizer_playback =
			local_pool.write[local_pool.size() - 1].first->instantiate_playback();
	}
	return playback;
}

Ref<AudioStreamPlayback> AudioStreamPolyphonic::instance_playback_no_repeats()
{
	Ref<AudioStreamPlaybackPolyphonic> playback;

	double total_weight = 0;
	Vector<PoolEntry> local_pool;
	for (const PoolEntry& entry : audio_stream_pool) {
		if (entry.first == last_playback) {
			continue;
		}
		if (entry.first.is_valid() && entry.second > 0) {
			local_pool.push_back(entry);
			total_weight += entry.second;
		}
	}
	if (local_pool.is_empty()) {
		// There is only one sound to choose from.
		// Always play a random sound while allowing repeats (which always plays the same sound).
		return instance_playback_random();
	}

	playback.instantiate();
	playback->mode = MODE_RANDOMIZER;
	playback->parent_stream = Ref<AudioStreamPolyphonic>(this);
	playbacks.insert(playback.ptr());

	double chosen_cumulative_weight = Math::random(0.0, total_weight);
	double cumulative_weight = 0;
	for (PoolEntry& entry : local_pool) {
		cumulative_weight += entry.second;
		if (cumulative_weight > chosen_cumulative_weight) {
			last_playback = entry.first;
			playback->randomizer_playback = entry.first->instantiate_playback();
			break;
		}
	}
	if (playback->randomizer_playback.is_null()) {
		// This indicates a floating point error. Take the last element.
		last_playback = local_pool[local_pool.size() - 1].first;
		playback->randomizer_playback =
			local_pool.write[local_pool.size() - 1].first->instantiate_playback();
	}
	return playback;
}

Ref<AudioStreamPlayback> AudioStreamPolyphonic::instance_playback_sequential()
{
	Ref<AudioStreamPlaybackPolyphonic> playback;
	playback.instantiate();
	playback->mode = MODE_RANDOMIZER;
	playback->parent_stream = Ref<AudioStreamPolyphonic>(this);
	playbacks.insert(playback.ptr());

	Vector<Ref<AudioStream>> local_pool;
	for (const PoolEntry& entry : audio_stream_pool) {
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
			last_playback = entry;
			playback->randomizer_playback = entry->instantiate_playback();
			break;
		}
		if (entry == last_playback) {
			found_last_stream = true;
		}
	}
	if (playback->randomizer_playback.is_null()) {
		// Wrap around
		last_playback = local_pool[0];
		playback->randomizer_playback = local_pool.write[0]->instantiate_playback();
	}
	return playback;
}

Ref<AudioStreamPlayback> AudioStreamPolyphonic::instantiate_playback()
{
	if (mode == MODE_RANDOMIZER) {
		switch (playback_mode) {
		case PLAYBACK_RANDOM:
			return instance_playback_random();
		case PLAYBACK_RANDOM_NO_REPEATS:
			return instance_playback_no_repeats();
		case PLAYBACK_SEQUENTIAL:
			return instance_playback_sequential();
		default:
			ERR_FAIL_V_MSG(nullptr, "Unhandled playback mode.");
		}
	}

	Ref<AudioStreamPlaybackPolyphonic> playback;
	playback.instantiate();
	playback->mode = MODE_POLYPHONIC;
	playback->parent_stream = Ref<AudioStreamPolyphonic>(this);
	playback->streams.resize(polyphony);
	return playback;
}

double AudioStreamPolyphonic::get_length() const
{
	if (mode == MODE_RANDOMIZER) {
		if (!last_playback.is_valid()) {
			return 0;
		}
		return last_playback->get_length();
	}
	return 0.0;
}

bool AudioStreamPolyphonic::is_monophonic() const
{
	if (mode == MODE_RANDOMIZER) {
		for (const PoolEntry& entry : audio_stream_pool) {
			if (entry.first.is_valid() && entry.first->is_monophonic()) {
				return true;
			}
		}
		return false;
	}
	return true; // Avoids stream players instantiating more than one polyphonic playback.
}

void AudioStreamPlaybackPolyphonic::start(double p_from_pos)
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		randomizer_playing = randomizer_playback;
		if (parent_stream.is_valid()) {
			// GH-10238 : Pitch_scale is multiplicative, so picking a random number for it without
			// log conversion will bias it towards higher pitches (0.5 is down one octave, 2.0 is up
			// one octave).
			float range_from = Math::log(1.0f / parent_stream->random_pitch_scale);
			float range_to = Math::log(parent_stream->random_pitch_scale);

			pitch_scale = Math::exp(range_from + Math::randf() * (range_to - range_from));

			float vol_from = -parent_stream->random_volume_offset_db;
			float vol_to = parent_stream->random_volume_offset_db;

			float volume_offset_db = vol_from + Math::randf() * (vol_to - vol_from);
			volume_scale = Math::db_to_linear(volume_offset_db);
		}
		else {
			pitch_scale = 1.0f;
			volume_scale = 1.0f;
		}

		if (randomizer_playing.is_valid()) {
			randomizer_playing->start(p_from_pos);
		}
		return;
	}

	if (active) {
		stop();
	}

	active = true;
}

void AudioStreamPlaybackPolyphonic::stop()
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			randomizer_playing->stop();
		}
		return;
	}

	if (!active) {
		return;
	}

	bool locked = false;
	for (Stream& s : streams) {
		if (s.active.is_set()) {
			// Need locking because something may still be mixing.
			if (!locked) {
				locked = true;
				AudioServer::lock();
			}
		}
		s.active.clear();
		s.finish_request.clear();
		s.stream_playback.unref();
		s.stream.unref();
	}
	if (locked) {
		AudioServer::unlock();
	}

	active = false;
}

bool AudioStreamPlaybackPolyphonic::is_playing() const
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			return randomizer_playing->is_playing();
		}
		return false;
	}
	return active;
}

int AudioStreamPlaybackPolyphonic::get_loop_count() const
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			return randomizer_playing->get_loop_count();
		}
		return 0;
	}
	return 0;
}

double AudioStreamPlaybackPolyphonic::get_playback_position() const
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			return randomizer_playing->get_playback_position();
		}
		return 0;
	}
	return 0;
}

void AudioStreamPlaybackPolyphonic::seek(double p_time)
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			randomizer_playing->seek(p_time);
		}
		return;
	}
	// Ignored in polyphonic mode.
}

void AudioStreamPlaybackPolyphonic::tag_used_streams()
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		Ref<AudioStreamPlayback> p = randomizer_playing; // Thread safety
		if (p.is_valid()) {
			p->tag_used_streams();
		}
		if (parent_stream.is_valid()) {
			parent_stream->tag_used(0);
		}
		return;
	}

	for (Stream& s : streams) {
		if (s.active.is_set()) {
			s.stream_playback->tag_used_streams();
		}
	}
}

int AudioStreamPlaybackPolyphonic::mix(AudioFrame* p_buffer, float p_rate_scale, int p_frames)
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			int mixed_samples =
				randomizer_playing->mix(p_buffer, p_rate_scale * pitch_scale, p_frames);
			for (int samp = 0; samp < mixed_samples; samp++) {
				p_buffer[samp] *= volume_scale;
			}
			return mixed_samples;
		}
		else {
			for (int i = 0; i < p_frames; i++) {
				p_buffer[i] = AudioFrame(0, 0);
			}
			return p_frames;
		}
	}

	if (!active) {
		return 0;
	}

	// Pre-clear buffer.
	for (int i = 0; i < p_frames; i++) {
		p_buffer[i] = AudioFrame(0, 0);
	}

	for (Stream& s : streams) {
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

		float volume_db = s.volume_db; // Copy because it can be overridden at any time.
		float next_volume = Math::db_to_linear(volume_db);
		s.prev_volume_db = volume_db;

		if (s.finish_request.is_set()) {
			if (s.pending_play.is_set()) {
				// Did not get the chance to play, was finalized too soon.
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
			int mixed =
				s.stream_playback->mix(internal_buffer, p_rate_scale * s.pitch_scale, to_mix);

			for (int i = 0; i < to_mix; i++) {
				p_buffer[offset + i] += internal_buffer[i] * volume;
				volume += volume_inc;
			}

			if (mixed < to_mix) {
				// Stream is done.
				s.active.clear();
				stream_done = true;
				break;
			}

			todo -= to_mix;
			offset += to_mix;
		}

		if (stream_done) {
			continue;
		}

		if (s.finish_request.is_set()) {
			s.active.clear();
		}
	}

	return p_frames;
}

AudioStreamPlaybackPolyphonic::ID AudioStreamPlaybackPolyphonic::play_stream(
	const Ref<AudioStream>& p_stream, float p_from_offset, float p_volume_db, float p_pitch_scale,
	AudioServer::PlaybackType p_playback_type, const String& p_bus)
{
	ERR_FAIL_COND_V(p_stream.is_null(), INVALID_ID);

	AudioServer::PlaybackType pb_type =
		p_playback_type == AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT
			? AudioServer::get_default_playback_type()
			: p_playback_type;

	for (uint32_t i = 0; i < streams.size(); i++) {
		if (streams[i].active.is_set() && streams[i].stream_playback->get_is_sample()) {
			Ref<AudioSamplePlayback> active_sample_playback =
				streams[i].stream_playback->get_sample_playback();
			if (active_sample_playback.is_null() ||
				!AudioServer::is_sample_playback_active(active_sample_playback)) {
				streams[i].active.clear();
			}
		}

		if (!streams[i].active.is_set()) {
			// Can use this stream, as it's not active.
			streams[i].stream = p_stream;
			streams[i].stream_playback = streams[i].stream->instantiate_playback();
			streams[i].play_offset = p_from_offset;
			streams[i].volume_db = p_volume_db;
			streams[i].prev_volume_db = p_volume_db;
			streams[i].pitch_scale = p_pitch_scale;
			streams[i].id = id_counter++;
			streams[i].finish_request.clear();
			streams[i].pending_play.set();
			streams[i].active.set();

			// Sample playback.
			if (pb_type == AudioServer::PlaybackType::PLAYBACK_TYPE_SAMPLE &&
				p_stream->can_be_sampled()) {
				streams[i].stream_playback->set_is_sample(true);
				if (!AudioServer::is_stream_registered_as_sample(p_stream)) {
					AudioServer::register_stream_as_sample(p_stream);
				}
				float linear_volume = Math::db_to_linear(p_volume_db);
				Ref<AudioSamplePlayback> sp;
				sp.instantiate();
				sp->stream = streams[i].stream;
				sp->offset = p_from_offset;
				sp->volume_vector.resize(4);
				sp->volume_vector.write[0] = AudioFrame(linear_volume, linear_volume);
				sp->volume_vector.write[1] = AudioFrame(linear_volume, /* LFE= */ 1.0f);
				sp->volume_vector.write[2] = AudioFrame(linear_volume, linear_volume);
				sp->volume_vector.write[3] = AudioFrame(linear_volume, linear_volume);
				sp->bus = p_bus;

				if (streams[i].stream_playback->get_sample_playback().is_valid()) {
					AudioServer::stop_playback_stream(streams[i].stream_playback);
				}

				streams[i].stream_playback->set_sample_playback(sp);
				AudioServer::start_sample_playback(sp);
			}

			return (ID(i) << POLYPHONIC_INDEX_SHIFT) | ID(streams[i].id);
		}
	}

	return INVALID_ID;
}

AudioStreamPlaybackPolyphonic::Stream* AudioStreamPlaybackPolyphonic::_find_stream(int64_t p_id)
{
	uint32_t index = static_cast<uint64_t>(p_id) >> POLYPHONIC_INDEX_SHIFT;
	if (index >= streams.size()) {
		return nullptr;
	}
	if (!streams[index].active.is_set()) {
		return nullptr; // Not active, no longer exists.
	}
	int64_t id = static_cast<uint64_t>(p_id) & POLYPHONIC_ID_MASK;
	if (streams[index].id != id) {
		return nullptr;
	}
	return &streams[index];
}

const AudioStreamPlaybackPolyphonic::Stream* AudioStreamPlaybackPolyphonic::_find_stream(
	int64_t p_id) const
{
	uint32_t index = static_cast<uint64_t>(p_id) >> POLYPHONIC_INDEX_SHIFT;
	if (index >= streams.size()) {
		return nullptr;
	}
	if (!streams[index].active.is_set()) {
		return nullptr; // Not active, no longer exists.
	}
	int64_t id = static_cast<uint64_t>(p_id) & POLYPHONIC_ID_MASK;
	if (streams[index].id != id) {
		return nullptr;
	}
	return &streams[index];
}

void AudioStreamPlaybackPolyphonic::set_stream_volume(ID p_stream_id, float p_volume_db)
{
	Stream* s = _find_stream(p_stream_id);
	if (!s) {
		return;
	}
	s->volume_db = p_volume_db;
}

void AudioStreamPlaybackPolyphonic::set_stream_pitch_scale(ID p_stream_id, float p_pitch_scale)
{
	Stream* s = _find_stream(p_stream_id);
	if (!s) {
		return;
	}
	s->pitch_scale = p_pitch_scale;
}

bool AudioStreamPlaybackPolyphonic::is_stream_playing(ID p_stream_id) const
{
	return _find_stream(p_stream_id) != nullptr;
}

void AudioStreamPlaybackPolyphonic::stop_stream(ID p_stream_id)
{
	Stream* s = _find_stream(p_stream_id);
	if (!s) {
		return;
	}
	s->finish_request.set();
}

void AudioStreamPlaybackPolyphonic::set_is_sample(bool p_is_sample) { _is_sample = p_is_sample; }

bool AudioStreamPlaybackPolyphonic::get_is_sample() const { return _is_sample; }

Ref<AudioSamplePlayback> AudioStreamPlaybackPolyphonic::get_sample_playback() const
{
	return sample_playback;
}

void AudioStreamPlaybackPolyphonic::set_sample_playback(const Ref<AudioSamplePlayback>& p_playback)
{
	sample_playback = p_playback;
	if (sample_playback.is_valid()) {
		sample_playback->stream_playback = Ref<AudioStreamPlayback>(this);
	}
}

AudioStreamPlaybackPolyphonic::AudioStreamPlaybackPolyphonic() {}

AudioStreamPlaybackPolyphonic::~AudioStreamPlaybackPolyphonic()
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER && parent_stream.is_valid()) {
		parent_stream->playbacks.erase(this);
	}
}

#include "servers/display/display_server.h"

#include <cmath>
#include <cstring>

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
		double cycles_to_mix = time_to_mix * std::get<1>(v);

		unsigned int local_rb_pos = buffer_pos;
		AudioFrame* dst_buff = p_dst_frames;
		AudioFrame* rb_buff = audio_buffer.ptrw();

		double delay_msec = std::get<0>(v);
		unsigned int delay_frames = Math::fast_ftoi((delay_msec / 1000.0) * mix_rate);
		float max_depth_frames = (std::get<2>(v) / 1000.0) * mix_rate;

		uint64_t local_cycles = cycles[vc];
		uint64_t increment = std::rint(
			cycles_to_mix / (double)p_frame_count * (double)(1 << AudioEffectConfig::CYCLES_FRAC));

		if ((((unsigned int)max_depth_frames) + 10) > delay_frames) {
			delay_frames += (int)max_depth_frames - delay_frames;
			delay_frames += 10;
		}

		if (std::get<4>(v) == 0) {
			continue;
		}
		float auxlp = std::exp(-Math::TAU * std::get<4>(v) / mix_rate);
		float c1 = 1.0 - auxlp;
		float c2 = auxlp;
		AudioFrame h = filter_h[vc];
		if (std::get<4>(v) >= AudioEffectConfig::MS_CUTOFF_MAX) {
			c1 = 1.0;
			c2 = 0.0;
		}

		AudioFrame vol_modifier = AudioFrame(cfg->chorus_wet, cfg->chorus_wet) * Math::db_to_linear(std::get<3>(v));
		vol_modifier.left *= CLAMP(1.0 - std::get<5>(v), 0, 1);
		vol_modifier.right *= CLAMP(1.0 + std::get<5>(v), 0, 1);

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
	float *gInFIFO = std::get<0>(s).data();
	float *gOutFIFO = std::get<1>(s).data();
	float *gFFTworksp = std::get<2>(s).data();
	float *gLastPhase = std::get<3>(s).data();
	float *gSumPhase = std::get<4>(s).data();
	float *gOutputAccum = std::get<5>(s).data();
	float *gAnaFreq = std::get<6>(s).data();
	float *gAnaMagn = std::get<7>(s).data();
	float *gSynFreq = std::get<8>(s).data();
	float *gSynMagn = std::get<9>(s).data();
	long &gRover = std::get<10>(s);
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
		std::get<0>(voice[0]) = 15.0f;
		std::get<0>(voice[1]) = 20.0f;
		std::get<1>(voice[0]) = 0.8f;
		std::get<1>(voice[1]) = 1.2f;
		std::get<2>(voice[0]) = 2.0f;
		std::get<2>(voice[1]) = 3.0f;
		std::get<4>(voice[0]) = 8000.0f;
		std::get<4>(voice[1]) = 8000.0f;
		std::get<5>(voice[0]) = -0.5f;
		std::get<5>(voice[1]) = 0.5f;
	}
	else if (p_type == AudioEffect::EFFECT_EQ) {
		eq.set_mix_rate(AudioServer::get_mix_rate());
		set_eq_preset(EQ::PRESET_6_BANDS);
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

		//printf("band %i, precoefs = %f,%f,%f\n",i,c2a,c2b,c2c);

		// Default initializing to silence compiler warning about potential uninitialized use.
		// Both variables are properly set in _solve_quadratic before use, or we continue if roots == 0.
		double r1 = 0, r2 = 0; //roots
		int roots = solve_quadratic(c2a, c2b, c2c, &r1, &r2);

		ERR_CONTINUE(roots == 0);

		band.write[i][1] = 2.0 * ((0.5 - r1) / 2.0);
		band.write[i][2] = 2.0 * r1;
		band.write[i][3] = 2.0 * (0.5 + r1) * Math::cos(th);
		//printf("band %i, coefs = %f,%f,%f\n",i,(float)bands[i].c1,(float)bands[i].c2,(float)bands[i].c3);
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

#include "servers/display/display_server.h"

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

		int size_limit = std::get<0>(c) - std::rint((float)std::get<6>(c) * (1.0 - param_extra_spread));
		for (int j = 0; j < p_frames; j++) {
			if (std::get<5>(c) >= size_limit) { //reset this now just in case
				std::get<5>(c) = 0;
			}

			float out = undenormalize(std::get<1>(c)[std::get<5>(c)] * std::get<2>(c));
			out = out * (1.0 - std::get<3>(c)) + std::get<4>(c) * std::get<3>(c); //lowpass
			std::get<4>(c) = out;
			std::get<1>(c)[std::get<5>(c)] = input_buffer[j] + out;
			p_dst[j] += out;
			std::get<5>(c)++;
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

		std::get<6>(c) = std::rint(param_extra_spread_base * param_mix_rate);

		int len = std::rint(comb_tunings[i] * param_mix_rate) + std::get<6>(c);
		if (len < 5) {
			len = 5; //may this happen?
		}

		std::get<1>(c) = memnew_arr(float, len);
		std::get<5>(c) = 0;
		for (int j = 0; j < len; j++) {
			std::get<1>(c)[j] = 0;
		}
		std::get<0>(c) = len;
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
		std::get<2>(c) = room_offset + param_room_size * room_scale;
		if (std::get<2>(c) < room_offset) {
			std::get<2>(c) = room_offset;
		} else if (std::get<2>(c) > (room_offset + room_scale)) {
			std::get<2>(c) = (room_offset + room_scale);
		}

		float auxdmp = param_damp / 2.0 + 0.5; //only half the range (0.5 .. 1.0 is enough)
		auxdmp *= auxdmp;

		std::get<3>(c) = std::exp(-Math::TAU * auxdmp * 10000 / param_mix_rate); // 0 .. 10khz
	}
}

void Reverb::clear_buffers() {
	if (echo_buffer) {
		memdelete_arr(echo_buffer);
	}

	for (int i = 0; i < MAX_COMBS; i++) {
		if (std::get<1>(comb[i])) {
			memdelete_arr(std::get<1>(comb[i]));
		}

		std::get<1>(comb[i]) = nullptr;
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

#include "core/version_generated.gen.h"

#if defined(MODULE_INTERACTIVE_MUSIC_ENABLED)
#include "servers/display/display_server.h"

class AudioStreamPlaybackInteractive;

class AudioStreamInteractive final : public AudioStream
{
public:
	enum Mode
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
		TRANSITION_FROM_TIME_MAX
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
		FADE_MAX
	};

	enum AutoAdvanceMode
	{
		AUTO_ADVANCE_DISABLED,
		AUTO_ADVANCE_ENABLED,
		AUTO_ADVANCE_RETURN_TO_HOLD,
	};

	enum
	{
		CLIP_ANY = -1
	};

private:
	friend class AudioStreamPlaybackInteractive;

	enum
	{
		MAX_CLIPS = 63, // Because we use bitmasks for transition matching.
		MAX_TRANSITIONS = 63,
		MAX_STREAMS = 64,
		MAX_SYNC_STREAMS = 32,
	};

	using Clip = std::tuple<String, Ref<AudioStream>, AutoAdvanceMode, int>;

	using Transition = std::tuple<TransitionFromTime, TransitionToTime, FadeMode, float, bool, int, bool>;
	static Transition make_transition()
	{
		return Transition(TRANSITION_FROM_TIME_NEXT_BEAT, TRANSITION_TO_TIME_START, FADE_AUTOMATIC, 1.0f, false, 0, false);
	}

	using TransitionKey = Pair<uint32_t, uint32_t>;

	Mode mode = MODE_CLIPS;

	// Clips / transitions state (MODE_CLIPS)
	int sample_rate = 44100;
	bool stereo = true;
	int initial_clip = 0;
	int clip_count = 0;
	double time = 0;
	uint64_t version = 1; // Used to stop playback instances for incompatibility.
	LocalVector<Clip> clips;
	HashMap<TransitionKey, Transition> transition_map;

	// Playlist & Synchronized state (MODE_PLAYLIST / MODE_SYNCHRONIZED)
	bool shuffle = false;
	bool loop = true;
	double fade_time = 0.3;
	int stream_count = 0;
	LocalVector<Ref<AudioStream>> audio_streams;
	LocalVector<float> audio_stream_volume_db;

	HashSet<AudioStreamPlaybackInteractive*> playbacks;

#ifdef TOOLS_ENABLED
	mutable String stream_name_cache;
	String _get_streams_hint() const;
#endif

public:
	void set_mode(Mode p_mode);
	Mode get_mode() const;

	// CLIPS (MODE_CLIPS)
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

	// TRANSITIONS (MODE_CLIPS)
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

	// PLAYLIST & SYNCHRONIZED STREAMS
	void set_stream_count(int p_count);
	int get_stream_count() const;

	// PLAYLIST (MODE_PLAYLIST)
	void set_fade_time(float p_time);
	float get_fade_time() const;
	void set_shuffle(bool p_shuffle);
	bool get_shuffle() const;
	void set_loop(bool p_loop);
	void set_list_stream(int p_stream_index, Ref<AudioStream> p_stream);
	Ref<AudioStream> get_list_stream(int p_stream_index) const;

	// SYNCHRONIZED (MODE_SYNCHRONIZED)
	void set_sync_stream(int p_stream_index, Ref<AudioStream> p_stream);
	Ref<AudioStream> get_sync_stream(int p_stream_index) const;
	void set_sync_stream_volume(int p_stream_index, float p_db);
	float get_sync_stream_volume(int p_stream_index) const;

	// AudioStream overrides
	virtual double get_bpm() const override;
	virtual int get_beat_count() const override;
	virtual int get_bar_beats() const override;
	virtual bool has_loop() const override;
	virtual Ref<AudioStreamPlayback> instantiate_playback() override;
	virtual double get_length() const override;
	virtual bool is_meta_stream() const override { return true; }

	AudioStreamInteractive();
};

class AudioStreamPlaybackInteractive final : public AudioStreamPlayback
{
	friend class AudioStreamInteractive;

private:
	enum
	{
		BUFFER_SIZE = 1024,
		MIX_BUFFER_SIZE = 128,
	};

	using ClipState = std::tuple<Ref<AudioStream>, Ref<AudioStreamPlayback>, bool, double, double, double, int, bool, double>;
	static inline ClipState make_clip_state()
	{
		return ClipState(Ref<AudioStream>(), Ref<AudioStreamPlayback>(), false, 0.0, 1.0, 0.0, -1, true, 0.0);
	}
	static inline void clip_reset_fade(ClipState& r_state)
	{
		std::get<3>(r_state) = 0.0;
		std::get<4>(r_state) = 1.0;
		std::get<5>(r_state) = 0.0;
	}

	Ref<AudioStreamInteractive> stream;
	bool active = false;

	AudioFrame mix_buffer[BUFFER_SIZE];
	AudioFrame temp_buffer[BUFFER_SIZE];

	uint64_t clips_version = 0;
	LocalVector<ClipState> clips_states;
	int clips_playback_current = -1;
	int clips_return_memory = -1;
	int clips_switch_request = -1;

	LocalVector<Ref<AudioStreamPlayback>> playlist_playback;
	LocalVector<int> playlist_play_order;
	double playlist_stream_todo = 0.0;
	int playlist_fade_index = -1;
	double playlist_fade_volume = 1.0;
	int playlist_play_index = 0;
	double playlist_offset = 0.0;
	int playlist_loop_count = 0;

	LocalVector<Ref<AudioStreamPlayback>> sync_playback;

	// Clips helpers
	void _mix_internal(int p_frames);
	void _mix_internal_state(int p_state_idx, int p_frames);
	void _queue(int p_to_clip_index, bool p_is_auto_advance);

	// Playlist / Synchronized helpers
	void _update_order();
	void _update_playback_instances();

	int _mix_clips(AudioFrame* p_buffer, float p_rate_scale, int p_frames);
	int _mix_playlist(AudioFrame* p_buffer, float p_rate_scale, int p_frames);
	int _mix_sync(AudioFrame* p_buffer, float p_rate_scale, int p_frames);

public:
	virtual void start(double p_from_pos = 0.0) override;
	virtual void stop() override;
	virtual bool is_playing() const override;
	virtual int get_loop_count() const override;
	virtual double get_playback_position() const override;
	virtual void seek(double p_time) override;
	virtual int mix(AudioFrame* p_buffer, float p_rate_scale, int p_frames) override;

	virtual void tag_used_streams() override;

	void switch_to_clip_by_name(const String& p_name);
	void switch_to_clip(int p_index);
	int get_current_clip_index() const;

	AudioStreamPlaybackInteractive() = default;
	~AudioStreamPlaybackInteractive();
};

#include "servers/display/display_server.h"

AudioStreamInteractive::AudioStreamInteractive() {}

void AudioStreamInteractive::set_mode(Mode p_mode)
{
	ERR_FAIL_UNSIGNED_INDEX(p_mode, 3);
	if (mode == p_mode) {
		return;
	}

	AudioServer::lock();
	mode = p_mode;
	if (mode == MODE_SYNCHRONIZED && stream_count > MAX_SYNC_STREAMS) {
		stream_count = MAX_SYNC_STREAMS;
	}
	if (mode == MODE_PLAYLIST || mode == MODE_SYNCHRONIZED) {
		if ((uint32_t)stream_count > audio_streams.size()) {
			audio_streams.resize(stream_count);
		}
		if (mode == MODE_SYNCHRONIZED && (uint32_t)stream_count > audio_stream_volume_db.size()) {
			uint32_t old_size = audio_stream_volume_db.size();
			audio_stream_volume_db.resize(stream_count);
			for (uint32_t i = old_size; i < (uint32_t)stream_count; i++) {
				audio_stream_volume_db[i] = 0.0f;
			}
		}
	}
	version++;
	for (AudioStreamPlaybackInteractive* E : playbacks) {
		E->stop();
		if (mode == MODE_PLAYLIST || mode == MODE_SYNCHRONIZED) {
			E->_update_playback_instances();
		}
	}
	AudioServer::unlock();
}

AudioStreamInteractive::Mode AudioStreamInteractive::get_mode() const { return mode; }

Ref<AudioStreamPlayback> AudioStreamInteractive::instantiate_playback()
{
	Ref<AudioStreamPlaybackInteractive> pb;
	pb.instantiate();
	pb->stream = Ref<AudioStreamInteractive>(this);
	if (mode == MODE_PLAYLIST || mode == MODE_SYNCHRONIZED) {
		pb->_update_playback_instances();
	}
	playbacks.insert(pb.ptr());
	return pb;
}

// CLIPS (MODE_CLIPS)

void AudioStreamInteractive::set_clip_count(int p_count)
{
	ERR_FAIL_COND(p_count < 0 || p_count > MAX_CLIPS);
	AudioDriverManager::get_active_driver()->lock();
	if ((uint32_t)p_count > clips.size()) {
		clips.resize(p_count);
	}
	clip_count = p_count;
	version++;
#ifdef TOOLS_ENABLED
	stream_name_cache = String();
#endif
	AudioDriverManager::get_active_driver()->unlock();
}

int AudioStreamInteractive::get_clip_count() const { return clip_count; }

void AudioStreamInteractive::set_initial_clip(int p_clip)
{
	ERR_FAIL_INDEX(p_clip, clip_count);
	initial_clip = p_clip;
}

int AudioStreamInteractive::get_initial_clip() const { return initial_clip; }

void AudioStreamInteractive::set_clip_name(int p_clip, const String& p_name)
{
	ERR_FAIL_INDEX(p_clip, MAX_CLIPS);
	if ((uint32_t)p_clip >= clips.size()) {
		clips.resize(p_clip + 1);
	}
	std::get<0>(clips[p_clip]) = p_name;
#ifdef TOOLS_ENABLED
	stream_name_cache = String();
#endif
}

String AudioStreamInteractive::get_clip_name(int p_clip) const
{
	ERR_FAIL_COND_V(p_clip < -1 || p_clip >= MAX_CLIPS, String());
	if (p_clip == CLIP_ANY) {
		return RTR("All Clips");
	}
	return (uint32_t)p_clip < clips.size() ? std::get<0>(clips[p_clip]) : String();
}

void AudioStreamInteractive::set_clip_stream(int p_clip, const Ref<AudioStream>& p_stream)
{
	ERR_FAIL_COND(p_stream == this);
	ERR_FAIL_INDEX(p_clip, MAX_CLIPS);
	AudioDriverManager::get_active_driver()->lock();
	if ((uint32_t)p_clip >= clips.size()) {
		clips.resize(p_clip + 1);
	}
	std::get<1>(clips[p_clip]) = p_stream;
	version++;
#ifdef TOOLS_ENABLED
	stream_name_cache = String();
#endif
	AudioDriverManager::get_active_driver()->unlock();
}

Ref<AudioStream> AudioStreamInteractive::get_clip_stream(int p_clip) const
{
	ERR_FAIL_INDEX_V(p_clip, MAX_CLIPS, Ref<AudioStream>());
	return (uint32_t)p_clip < clips.size() ? std::get<1>(clips[p_clip]) : Ref<AudioStream>();
}

void AudioStreamInteractive::set_clip_auto_advance(int p_clip, AutoAdvanceMode p_mode)
{
	ERR_FAIL_INDEX(p_clip, MAX_CLIPS);
	ERR_FAIL_UNSIGNED_INDEX(p_mode, 3);
	if ((uint32_t)p_clip >= clips.size()) {
		clips.resize(p_clip + 1);
	}
	std::get<2>(clips[p_clip]) = p_mode;
}

AudioStreamInteractive::AutoAdvanceMode AudioStreamInteractive::get_clip_auto_advance(
	int p_clip) const
{
	ERR_FAIL_INDEX_V(p_clip, MAX_CLIPS, AUTO_ADVANCE_DISABLED);
	return (uint32_t)p_clip < clips.size() ? std::get<2>(clips[p_clip]) : AUTO_ADVANCE_DISABLED;
}

void AudioStreamInteractive::set_clip_auto_advance_next_clip(int p_clip, int p_index)
{
	ERR_FAIL_INDEX(p_clip, MAX_CLIPS);
	if ((uint32_t)p_clip >= clips.size()) {
		clips.resize(p_clip + 1);
	}
	std::get<3>(clips[p_clip]) = p_index;
}

int AudioStreamInteractive::get_clip_auto_advance_next_clip(int p_clip) const
{
	ERR_FAIL_INDEX_V(p_clip, MAX_CLIPS, -1);
	return (uint32_t)p_clip < clips.size() ? std::get<3>(clips[p_clip]) : 0;
}

// TRANSITIONS (MODE_CLIPS)

bool AudioStreamInteractive::has_transition(int p_from_clip, int p_to_clip) const
{
	TransitionKey tk(p_from_clip, p_to_clip);
	return transition_map.has(tk);
}

void AudioStreamInteractive::erase_transition(int p_from_clip, int p_to_clip)
{
	TransitionKey tk(p_from_clip, p_to_clip);
	ERR_FAIL_COND(!transition_map.has(tk));
	AudioDriverManager::get_active_driver()->lock();
	transition_map.erase(tk);
	AudioDriverManager::get_active_driver()->unlock();
}

PackedInt32Array AudioStreamInteractive::get_transition_list() const
{
	PackedInt32Array ret;

	for (const KeyValue<TransitionKey, Transition>& K : transition_map) {
		ret.push_back(K.key.first);
		ret.push_back(K.key.second);
	}
	return ret;
}

void AudioStreamInteractive::add_transition(int p_from_clip, int p_to_clip,
	TransitionFromTime p_from_time, TransitionToTime p_to_time, FadeMode p_fade_mode,
	float p_fade_beats, bool p_use_filler_flip, int p_filler_clip, bool p_hold_previous)
{
	ERR_FAIL_COND(p_from_clip < CLIP_ANY || p_from_clip >= clip_count);
	ERR_FAIL_COND(p_to_clip < CLIP_ANY || p_to_clip >= clip_count);
	ERR_FAIL_UNSIGNED_INDEX(p_from_time, TRANSITION_FROM_TIME_MAX);
	ERR_FAIL_UNSIGNED_INDEX(p_to_time, TRANSITION_TO_TIME_MAX);
	ERR_FAIL_UNSIGNED_INDEX(p_fade_mode, FADE_MAX);

	Transition tr = make_transition();
	std::get<0>(tr) = p_from_time;
	std::get<1>(tr) = p_to_time;
	std::get<2>(tr) = p_fade_mode;
	std::get<3>(tr) = p_fade_beats;
	std::get<4>(tr) = p_use_filler_flip;
	std::get<5>(tr) = p_filler_clip;
	std::get<6>(tr) = p_hold_previous;

	TransitionKey tk(p_from_clip, p_to_clip);

	AudioDriverManager::get_active_driver()->lock();
	transition_map[tk] = tr;
	AudioDriverManager::get_active_driver()->unlock();
}

AudioStreamInteractive::TransitionFromTime AudioStreamInteractive::get_transition_from_time(
	int p_from_clip, int p_to_clip) const
{
	TransitionKey tk(p_from_clip, p_to_clip);
	ERR_FAIL_COND_V(!transition_map.has(tk), TRANSITION_FROM_TIME_END);
	return std::get<0>(transition_map[tk]);
}

AudioStreamInteractive::TransitionToTime AudioStreamInteractive::get_transition_to_time(
	int p_from_clip, int p_to_clip) const
{
	TransitionKey tk(p_from_clip, p_to_clip);
	ERR_FAIL_COND_V(!transition_map.has(tk), TRANSITION_TO_TIME_START);
	return std::get<1>(transition_map[tk]);
}

AudioStreamInteractive::FadeMode AudioStreamInteractive::get_transition_fade_mode(
	int p_from_clip, int p_to_clip) const
{
	TransitionKey tk(p_from_clip, p_to_clip);
	ERR_FAIL_COND_V(!transition_map.has(tk), FADE_DISABLED);
	return std::get<2>(transition_map[tk]);
}

float AudioStreamInteractive::get_transition_fade_beats(int p_from_clip, int p_to_clip) const
{
	TransitionKey tk(p_from_clip, p_to_clip);
	ERR_FAIL_COND_V(!transition_map.has(tk), -1);
	return std::get<3>(transition_map[tk]);
}

bool AudioStreamInteractive::is_transition_using_filler_clip(int p_from_clip, int p_to_clip) const
{
	TransitionKey tk(p_from_clip, p_to_clip);
	ERR_FAIL_COND_V(!transition_map.has(tk), false);
	return std::get<4>(transition_map[tk]);
}

int AudioStreamInteractive::get_transition_filler_clip(int p_from_clip, int p_to_clip) const
{
	TransitionKey tk(p_from_clip, p_to_clip);
	ERR_FAIL_COND_V(!transition_map.has(tk), -1);
	return std::get<5>(transition_map[tk]);
}

bool AudioStreamInteractive::is_transition_holding_previous(int p_from_clip, int p_to_clip) const
{
	TransitionKey tk(p_from_clip, p_to_clip);
	ERR_FAIL_COND_V(!transition_map.has(tk), false);
	return std::get<6>(transition_map[tk]);
}

// PLAYLIST & SYNCHRONIZED STREAMS

void AudioStreamInteractive::set_stream_count(int p_count)
{
	int max_streams = (mode == MODE_SYNCHRONIZED) ? MAX_SYNC_STREAMS : MAX_STREAMS;
	ERR_FAIL_COND(p_count < 0 || p_count > max_streams);
	AudioServer::lock();
	if ((uint32_t)p_count > audio_streams.size()) {
		audio_streams.resize(p_count);
	}
	if ((uint32_t)p_count > audio_stream_volume_db.size()) {
		uint32_t old_size = audio_stream_volume_db.size();
		audio_stream_volume_db.resize(p_count);
		for (uint32_t i = old_size; i < (uint32_t)p_count; i++) {
			audio_stream_volume_db[i] = 0.0f;
		}
	}
	stream_count = p_count;
	if (mode == MODE_PLAYLIST || mode == MODE_SYNCHRONIZED) {
		for (AudioStreamPlaybackInteractive* E : playbacks) {
			E->_update_playback_instances();
		}
	}
	AudioServer::unlock();
}

int AudioStreamInteractive::get_stream_count() const { return stream_count; }

void AudioStreamInteractive::set_fade_time(float p_time) { fade_time = p_time; }

float AudioStreamInteractive::get_fade_time() const { return fade_time; }

void AudioStreamInteractive::set_shuffle(bool p_shuffle) { shuffle = p_shuffle; }

bool AudioStreamInteractive::get_shuffle() const { return shuffle; }

void AudioStreamInteractive::set_loop(bool p_loop) { loop = p_loop; }

void AudioStreamInteractive::set_list_stream(int p_stream_index, Ref<AudioStream> p_stream)
{
	ERR_FAIL_COND(p_stream == this);
	ERR_FAIL_INDEX(p_stream_index, MAX_STREAMS);

	AudioServer::lock();
	if ((uint32_t)p_stream_index >= audio_streams.size()) {
		audio_streams.resize(p_stream_index + 1);
	}
	audio_streams[p_stream_index] = p_stream;
	if (mode == MODE_PLAYLIST || mode == MODE_SYNCHRONIZED) {
		for (AudioStreamPlaybackInteractive* E : playbacks) {
			E->_update_playback_instances();
		}
	}
	AudioServer::unlock();
}

Ref<AudioStream> AudioStreamInteractive::get_list_stream(int p_stream_index) const
{
	ERR_FAIL_INDEX_V(p_stream_index, MAX_STREAMS, Ref<AudioStream>());
	return (uint32_t)p_stream_index < audio_streams.size() ? audio_streams[p_stream_index]
														   : Ref<AudioStream>();
}

void AudioStreamInteractive::set_sync_stream(int p_stream_index, Ref<AudioStream> p_stream)
{
	ERR_FAIL_COND(p_stream == this);
	ERR_FAIL_INDEX(p_stream_index, MAX_SYNC_STREAMS);

	AudioServer::lock();
	if ((uint32_t)p_stream_index >= audio_streams.size()) {
		audio_streams.resize(p_stream_index + 1);
	}
	audio_streams[p_stream_index] = p_stream;
	if (mode == MODE_PLAYLIST || mode == MODE_SYNCHRONIZED) {
		for (AudioStreamPlaybackInteractive* E : playbacks) {
			E->_update_playback_instances();
		}
	}
	AudioServer::unlock();
}

Ref<AudioStream> AudioStreamInteractive::get_sync_stream(int p_stream_index) const
{
	ERR_FAIL_INDEX_V(p_stream_index, MAX_SYNC_STREAMS, Ref<AudioStream>());
	return (uint32_t)p_stream_index < audio_streams.size() ? audio_streams[p_stream_index]
														   : Ref<AudioStream>();
}

void AudioStreamInteractive::set_sync_stream_volume(int p_stream_index, float p_db)
{
	ERR_FAIL_INDEX(p_stream_index, MAX_SYNC_STREAMS);
	if ((uint32_t)p_stream_index >= audio_stream_volume_db.size()) {
		uint32_t old_size = audio_stream_volume_db.size();
		audio_stream_volume_db.resize(p_stream_index + 1);
		for (uint32_t i = old_size; i <= (uint32_t)p_stream_index; i++) {
			audio_stream_volume_db[i] = 0.0f;
		}
	}
	audio_stream_volume_db[p_stream_index] = p_db;
}

float AudioStreamInteractive::get_sync_stream_volume(int p_stream_index) const
{
	ERR_FAIL_INDEX_V(p_stream_index, MAX_SYNC_STREAMS, 0);
	return (uint32_t)p_stream_index < audio_stream_volume_db.size()
			   ? audio_stream_volume_db[p_stream_index]
			   : 0.0f;
}

// AudioStream virtual overrides

double AudioStreamInteractive::get_bpm() const
{
	if (mode == MODE_PLAYLIST || mode == MODE_SYNCHRONIZED) {
		int count = MIN(stream_count, (int)audio_streams.size());
		for (int i = 0; i < count; i++) {
			if (audio_streams[i].is_valid()) {
				double bpm = audio_streams[i]->get_bpm();
				if (bpm != 0.0) {
					return bpm;
				}
			}
		}
	}
	return 0.0;
}

int AudioStreamInteractive::get_beat_count() const
{
	if (mode == MODE_SYNCHRONIZED) {
		int max_beats = 0;
		int count = MIN(stream_count, (int)audio_streams.size());
		for (int i = 0; i < count; i++) {
			if (audio_streams[i].is_valid()) {
				max_beats = MAX(max_beats, audio_streams[i]->get_beat_count());
			}
		}
		return max_beats;
	}
	return 0;
}

int AudioStreamInteractive::get_bar_beats() const
{
	if (mode == MODE_SYNCHRONIZED) {
		int count = MIN(stream_count, (int)audio_streams.size());
		for (int i = 0; i < count; i++) {
			if (audio_streams[i].is_valid()) {
				int bar_beats = audio_streams[i]->get_bar_beats();
				if (bar_beats != 0) {
					return bar_beats;
				}
			}
		}
		return 0;
	}
	return AudioStream::get_bar_beats();
}

bool AudioStreamInteractive::has_loop() const
{
	switch (mode) {
	case MODE_PLAYLIST:
		return loop;
	case MODE_SYNCHRONIZED: {
		int count = MIN(stream_count, (int)audio_streams.size());
		for (int i = 0; i < count; i++) {
			if (audio_streams[i].is_valid() && audio_streams[i]->has_loop()) {
				return true;
			}
		}
		return false;
	}
	case MODE_CLIPS:
	default:
		return false;
	}
}

double AudioStreamInteractive::get_length() const
{
	switch (mode) {
	case MODE_PLAYLIST: {
		double total_length = 0.0;
		int count = MIN(stream_count, (int)audio_streams.size());
		for (int i = 0; i < count; i++) {
			if (audio_streams[i].is_valid()) {
				double bpm = audio_streams[i]->get_bpm();
				int beat_count = audio_streams[i]->get_beat_count();
				if (bpm > 0.0 && beat_count > 0) {
					total_length += beat_count * 60.0 / bpm;
				}
				else {
					total_length += audio_streams[i]->get_length();
				}
			}
		}
		return total_length;
	}
	case MODE_SYNCHRONIZED: {
		double max_length = 0.0;
		int count = MIN(stream_count, (int)audio_streams.size());
		for (int i = 0; i < count; i++) {
			if (audio_streams[i].is_valid()) {
				max_length = MAX(max_length, audio_streams[i]->get_length());
			}
		}
		return max_length;
	}
	case MODE_CLIPS:
	default:
		return 0.0;
	}
}

#ifdef TOOLS_ENABLED

String AudioStreamInteractive::_get_streams_hint() const
{
	if (!stream_name_cache.is_empty()) {
		return stream_name_cache;
	}

	int count = MIN(clip_count, (int)clips.size());
	for (int i = 0; i < count; i++) {
		if (i > 0) {
			stream_name_cache += ",";
		}
		String n = String(std::get<0>(clips[i])).replace_char(',', ' ');

		if (n == "" && std::get<1>(clips[i]).is_valid()) {
			if (!std::get<1>(clips[i])->get_name().is_empty()) {
				n = std::get<1>(clips[i])->get_name().replace_char(',', ' ');
			}
			else if (std::get<1>(clips[i])->get_path().is_resource_file()) {
				n = std::get<1>(clips[i])->get_path().get_file().replace_char(',', ' ');
			}
		}

		if (n == "") {
			n = "Clip " + itos(i);
		}

		stream_name_cache += n;
	}

	return stream_name_cache;
}

#endif

///////////////////////////////////////
// AudioStreamPlaybackInteractive

AudioStreamPlaybackInteractive::~AudioStreamPlaybackInteractive()
{
	if (stream.is_valid()) {
		stream->playbacks.erase(this);
	}
}

void AudioStreamPlaybackInteractive::stop()
{
	active = false;

	for (uint32_t i = 0; i < clips_states.size(); i++) {
		if (std::get<1>(clips_states[i]).is_valid()) {
			std::get<1>(clips_states[i])->stop();
		}
		std::get<5>(clips_states[i]) = 0.0;
		std::get<4>(clips_states[i]) = 0.0;
		std::get<3>(clips_states[i]) = 0.0;
		clip_reset_fade(clips_states[i]);
		std::get<2>(clips_states[i]) = false;
		std::get<6>(clips_states[i]) = -1;
		std::get<7>(clips_states[i]) = true;
	}
	clips_playback_current = -1;

	for (uint32_t i = 0; i < playlist_playback.size(); i++) {
		if (playlist_playback[i].is_valid()) {
			playlist_playback[i]->stop();
		}
	}

	for (uint32_t i = 0; i < sync_playback.size(); i++) {
		if (sync_playback[i].is_valid()) {
			sync_playback[i]->stop();
		}
	}
}

void AudioStreamPlaybackInteractive::_update_order()
{
	int count = stream->stream_count;
	playlist_play_order.resize(count);
	for (int i = 0; i < count; i++) {
		playlist_play_order[i] = i;
	}

	if (stream->shuffle) {
		for (int i = 0; i < count; i++) {
			int swap_with = Math::rand() % uint32_t(count);
			SWAP(playlist_play_order[i], playlist_play_order[swap_with]);
		}
	}
}

void AudioStreamPlaybackInteractive::_update_playback_instances()
{
	stop();

	if (stream.is_null()) {
		return;
	}

	int count = stream->stream_count;
	if (stream->mode == AudioStreamInteractive::MODE_PLAYLIST) {
		playlist_playback.resize(count);
		for (int i = 0; i < count; i++) {
			if ((uint32_t)i < stream->audio_streams.size() && stream->audio_streams[i].is_valid()) {
				playlist_playback[i] = stream->audio_streams[i]->instantiate_playback();
			}
			else {
				playlist_playback[i].unref();
			}
		}
	}
	else if (stream->mode == AudioStreamInteractive::MODE_SYNCHRONIZED) {
		sync_playback.resize(count);
		for (int i = 0; i < count; i++) {
			if ((uint32_t)i < stream->audio_streams.size() && stream->audio_streams[i].is_valid()) {
				sync_playback[i] = stream->audio_streams[i]->instantiate_playback();
			}
			else {
				sync_playback[i].unref();
			}
		}
	}
}

void AudioStreamPlaybackInteractive::start(double p_from_pos)
{
	if (stream.is_null()) {
		return;
	}

	if (active) {
		stop();
	}

	switch (stream->mode) {
	case AudioStreamInteractive::MODE_CLIPS: {
		while (clips_states.size() < AudioStreamInteractive::MAX_CLIPS) {
			clips_states.push_back(make_clip_state());
		}
		if (clips_version != stream->version) {
			for (int i = 0; i < AudioStreamInteractive::MAX_CLIPS; i++) {
				Ref<AudioStream> src_stream;
				if (i < stream->clip_count && (uint32_t)i < stream->clips.size()) {
					src_stream = std::get<1>(stream->clips[i]);
				}
				if (std::get<0>(clips_states[i]) != src_stream) {
					std::get<0>(clips_states[i]).unref();
					std::get<1>(clips_states[i]).unref();

					std::get<0>(clips_states[i]) = src_stream;
					if (src_stream.is_valid()) {
						std::get<1>(clips_states[i]) = src_stream->instantiate_playback();
					}
				}
			}

			clips_version = stream->version;
		}

		int current = stream->initial_clip;
		if (current < 0 || current >= stream->clip_count) {
			return; // No playback possible.
		}
		if (std::get<1>(clips_states[current]).is_null()) {
			return; // No playback possible.
		}
		active = true;

		_queue(current, false);
	} break;

	case AudioStreamInteractive::MODE_PLAYLIST: {
		if ((int)playlist_playback.size() != stream->stream_count) {
			_update_playback_instances();
		}

		p_from_pos = MAX(0.0, p_from_pos);

		float pl_length = stream->get_length();
		if (p_from_pos >= pl_length) {
			if (!stream->loop || pl_length <= 0.0f) {
				return; // No loop, end.
			}
			p_from_pos = Math::fmod((float)p_from_pos, pl_length);
		}

		_update_order();

		playlist_play_index = -1;

		double play_ofs = p_from_pos;
		for (int i = 0; i < stream->stream_count; i++) {
			int idx = playlist_play_order[i];
			if ((uint32_t)idx < stream->audio_streams.size() &&
				stream->audio_streams[idx].is_valid()) {
				double bpm = stream->audio_streams[idx]->get_bpm();
				int beat_count = stream->audio_streams[idx]->get_beat_count();
				double length;
				if (bpm > 0.0 && beat_count > 0) {
					length = beat_count * 60.0 / bpm;
				}
				else {
					length = stream->audio_streams[idx]->get_length();
				}
				if (play_ofs < length) {
					playlist_play_index = i;
					playlist_stream_todo = length - play_ofs;
					break;
				}
				else {
					play_ofs -= length;
				}
			}
		}

		if (playlist_play_index == -1) {
			return;
		}

		int first_idx = playlist_play_order[playlist_play_index];
		if ((uint32_t)first_idx >= playlist_playback.size() ||
			playlist_playback[first_idx].is_null()) {
			return;
		}

		playlist_playback[first_idx]->start(play_ofs);
		playlist_fade_index = -1;
		playlist_loop_count = 0;
		playlist_offset = p_from_pos;

		active = true;
	} break;

	case AudioStreamInteractive::MODE_SYNCHRONIZED: {
		if ((int)sync_playback.size() != stream->stream_count) {
			_update_playback_instances();
		}

		for (int i = 0; i < stream->stream_count; i++) {
			if ((uint32_t)i < sync_playback.size() && sync_playback[i].is_valid()) {
				sync_playback[i]->start(p_from_pos);
				active = true;
			}
		}
	} break;
	}
}

void AudioStreamPlaybackInteractive::_queue(int p_to_clip_index, bool p_is_auto_advance)
{
	ERR_FAIL_INDEX(p_to_clip_index, stream->clip_count);
	ERR_FAIL_COND(std::get<1>(clips_states[p_to_clip_index]).is_null());

	if (clips_playback_current == -1) {
		// Nothing to do, start.
		int current = p_to_clip_index;
		ClipState& state = clips_states[current];
		std::get<2>(state) = true;
		std::get<3>(state) = 0;
		std::get<4>(state) = 1.0;
		std::get<5>(state) = 0;
		std::get<7>(state) = true;

		std::get<1>(state)->start(0);

		clips_playback_current = current;

		if (std::get<2>(stream->clips[current]) == AudioStreamInteractive::AUTO_ADVANCE_ENABLED &&
			std::get<3>(stream->clips[current]) >= 0 &&
			std::get<3>(stream->clips[current]) < stream->clip_count &&
			std::get<3>(stream->clips[current]) != current) {
			// prepare auto advance
			std::get<6>(state) = std::get<3>(stream->clips[current]);
		}
		return;
	}

	for (int i = 0; i < stream->clip_count; i++) {
		if (i == clips_playback_current || i == p_to_clip_index) {
			continue;
		}
		if (std::get<2>(clips_states[i]) &&
			std::get<3>(clips_states[i]) > 0) { // Waiting to kick in, terminate because change of plans.
			std::get<1>(clips_states[i])->stop();
			clip_reset_fade(clips_states[i]);
			std::get<2>(clips_states[i]) = false;
		}
	}

	ClipState& from_state = clips_states[clips_playback_current];
	ClipState& to_state = clips_states[p_to_clip_index];

	AudioStreamInteractive::Transition transition = AudioStreamInteractive::make_transition(); // Use an empty transition by default

	AudioStreamInteractive::TransitionKey tkeys[4] = {
		AudioStreamInteractive::TransitionKey(clips_playback_current, p_to_clip_index),
		AudioStreamInteractive::TransitionKey(
			clips_playback_current, AudioStreamInteractive::CLIP_ANY),
		AudioStreamInteractive::TransitionKey(AudioStreamInteractive::CLIP_ANY, p_to_clip_index),
		AudioStreamInteractive::TransitionKey(
			AudioStreamInteractive::CLIP_ANY, AudioStreamInteractive::CLIP_ANY)};

	for (int i = 0; i < 4; i++) {
		if (stream->transition_map.has(tkeys[i])) {
			transition = stream->transition_map[tkeys[i]];
			break;
		}
	}

	if (std::get<2>(transition) == AudioStreamInteractive::FADE_AUTOMATIC) {
		// Adjust automatic mode based on context.
		if (std::get<1>(transition) == AudioStreamInteractive::TRANSITION_TO_TIME_START) {
			std::get<2>(transition) = AudioStreamInteractive::FADE_OUT;
		}
		else {
			std::get<2>(transition) = AudioStreamInteractive::FADE_CROSS;
		}
	}

	if (p_is_auto_advance) {
		std::get<0>(transition) = AudioStreamInteractive::TRANSITION_FROM_TIME_END;
		if (std::get<1>(transition) == AudioStreamInteractive::TRANSITION_TO_TIME_SAME_POSITION) {
			std::get<1>(transition) = AudioStreamInteractive::TRANSITION_TO_TIME_START;
		}
	}

	// Prepare the fadeout
	float current_pos = std::get<1>(from_state)->get_playback_position();

	float src_fade_wait = 0;
	float dst_seek_to = 0;
	float fade_speed = 0;
	bool src_no_loop = false;

	if (std::get<0>(from_state)->get_bpm()) {
		// Check if source speed has BPM, if so, transition syncs to BPM
		float beat_sec = 60 / float(std::get<0>(from_state)->get_bpm());
		switch (std::get<0>(transition)) {
		case AudioStreamInteractive::TRANSITION_FROM_TIME_IMMEDIATE: {
			src_fade_wait = 0;
		} break;
		case AudioStreamInteractive::TRANSITION_FROM_TIME_NEXT_BEAT: {
			float remainder = Math::fmod(current_pos, beat_sec);
			src_fade_wait = beat_sec - remainder;
		} break;
		case AudioStreamInteractive::TRANSITION_FROM_TIME_NEXT_BAR: {
			if (std::get<0>(from_state)->get_bar_beats() > 0) {
				float bar_sec = beat_sec * std::get<0>(from_state)->get_bar_beats();
				float remainder = Math::fmod(current_pos, bar_sec);
				src_fade_wait = bar_sec - remainder;
			}
			else {
				// Stream does not have a number of beats per bar - avoid NaN, and play immediately.
				src_fade_wait = 0;
			}
		} break;
		case AudioStreamInteractive::TRANSITION_FROM_TIME_END: {
			float end = std::get<0>(from_state)->get_beat_count() > 0
							? float(std::get<0>(from_state)->get_beat_count() * beat_sec)
							: std::get<0>(from_state)->get_length();
			if (end == 0) {
				// Stream does not have a length.
				src_fade_wait = 0;
			}
			else {
				src_fade_wait = end - current_pos;
			}

			if (!std::get<0>(from_state)->has_loop()) {
				src_no_loop = true;
			}

		} break;
		default: {
		}
		}
		// Fade speed also aligned to BPM
		fade_speed = 1.0 / (std::get<3>(transition) * beat_sec);
	}
	else {
		// Source has no BPM, so just simple transition.
		if (std::get<0>(transition) == AudioStreamInteractive::TRANSITION_FROM_TIME_END &&
			std::get<0>(from_state)->get_length() > 0) {
			float end = std::get<0>(from_state)->get_length();
			src_fade_wait = end - current_pos;
			if (!std::get<0>(from_state)->has_loop()) {
				src_no_loop = true;
			}
		}
		else {
			src_fade_wait = 0;
		}
		fade_speed = 1.0 / std::get<3>(transition);
	}

	if (std::get<1>(transition) == AudioStreamInteractive::TRANSITION_TO_TIME_PREVIOUS_POSITION &&
		std::get<0>(to_state)->get_length() > 0.0) {
		dst_seek_to = std::get<8>(to_state);
	}
	else if (std::get<1>(transition) == AudioStreamInteractive::TRANSITION_TO_TIME_SAME_POSITION &&
			 std::get<0>(transition) != AudioStreamInteractive::TRANSITION_FROM_TIME_END &&
			 std::get<0>(to_state)->get_length() > 0.0) {
		// Seeking to basically same position as when we start fading.
		dst_seek_to = current_pos + src_fade_wait;
		float end;
		if (std::get<0>(to_state)->get_bpm() > 0 && std::get<0>(to_state)->get_beat_count()) {
			float beat_sec = 60 / float(std::get<0>(to_state)->get_bpm());
			end = std::get<0>(to_state)->get_beat_count() * beat_sec;
		}
		else {
			end = std::get<0>(to_state)->get_length();
		}

		if (dst_seek_to > end) {
			// Seeking too far away.
			dst_seek_to = 0; // past end, loop to beginning.
		}

	}
	else {
		// Seek to Start
		dst_seek_to = 0.0;
	}

	if (std::get<2>(transition) == AudioStreamInteractive::FADE_DISABLED ||
		std::get<2>(transition) == AudioStreamInteractive::FADE_IN) {
		if (src_no_loop) {
			// If there is no fade in the source stream, then let it continue until it ends.
			std::get<3>(from_state) = 0;
			std::get<5>(from_state) = 0;
		}
		else {
			// Otherwise force a very quick fade to avoid clicks
			std::get<3>(from_state) = src_fade_wait;
			std::get<5>(from_state) = 1.0 / -0.001;
		}
	}
	else {
		// Regular fade.
		std::get<3>(from_state) = src_fade_wait;
		std::get<5>(from_state) = -fade_speed;
	}
	// keep volume, since it may have been fading in from something else.

	std::get<1>(to_state)->start(dst_seek_to);
	std::get<2>(to_state) = true;
	std::get<4>(to_state) = 0.0;
	std::get<7>(to_state) = true;

	int auto_advance_to = -1;

	if (std::get<2>(stream->clips[p_to_clip_index]) ==
		AudioStreamInteractive::AUTO_ADVANCE_ENABLED) {
		int next_clip = std::get<3>(stream->clips[p_to_clip_index]);
		if (next_clip >= 0 && next_clip < (int)stream->clip_count &&
			std::get<1>(clips_states[next_clip]).is_valid() && next_clip != p_to_clip_index &&
			(!std::get<4>(transition) || next_clip != std::get<5>(transition))) {
			auto_advance_to = next_clip;
		}
	}

	if (clips_return_memory != -1 && std::get<2>(stream->clips[p_to_clip_index]) ==
										 AudioStreamInteractive::AUTO_ADVANCE_RETURN_TO_HOLD) {
		auto_advance_to = clips_return_memory;
		clips_return_memory = -1;
	}

	if (std::get<6>(transition)) {
		clips_return_memory = clips_playback_current;
	}

	if (std::get<4>(transition) && std::get<5>(transition) >= 0 &&
		std::get<5>(transition) < (int)stream->clip_count &&
		std::get<1>(clips_states[std::get<5>(transition)]).is_valid() &&
		clips_playback_current != std::get<5>(transition) &&
		p_to_clip_index != std::get<5>(transition)) {
		ClipState& filler_state = clips_states[std::get<5>(transition)];

		std::get<1>(filler_state)->start(0);
		std::get<2>(filler_state) = true;

		// Filler state does not fade (bake fade in the audio clip if you want fading).
		std::get<4>(filler_state) = 1.0;
		std::get<5>(filler_state) = 0.0;

		std::get<3>(filler_state) = src_fade_wait;
		std::get<7>(filler_state) = true;

		float filler_end;
		if (std::get<0>(filler_state)->get_bpm() > 0 && std::get<0>(filler_state)->get_beat_count() > 0) {
			float filler_beat_sec = 60 / float(std::get<0>(filler_state)->get_bpm());
			filler_end = filler_beat_sec * std::get<0>(filler_state)->get_beat_count();
		}
		else {
			filler_end = std::get<0>(filler_state)->get_length();
		}

		if (!std::get<0>(filler_state)->has_loop()) {
			src_no_loop = true;
		}

		if (std::get<2>(transition) == AudioStreamInteractive::FADE_DISABLED ||
			std::get<2>(transition) == AudioStreamInteractive::FADE_OUT) {
			// No fading, immediately start at full volume.
			std::get<4>(to_state) = 0.0;
			std::get<5>(to_state) = 1.0; // start at full volume, as filler is meant as a transition.
		}
		else {
			// Fade enable, prepare fade.
			std::get<4>(to_state) = 0.0;
			std::get<5>(to_state) = fade_speed;
		}

		std::get<3>(to_state) = src_fade_wait + filler_end;

	}
	else {
		std::get<3>(to_state) = src_fade_wait;

		if (std::get<2>(transition) == AudioStreamInteractive::FADE_DISABLED ||
			std::get<2>(transition) == AudioStreamInteractive::FADE_OUT) {
			std::get<4>(to_state) = 1.0;
			std::get<5>(to_state) = 0.0;
		}
		else {
			std::get<4>(to_state) = 0.0;
			std::get<5>(to_state) = fade_speed;
		}

		std::get<6>(to_state) = auto_advance_to;
	}
}

void AudioStreamPlaybackInteractive::seek(double p_time)
{
	if (stream.is_null()) {
		return;
	}

	switch (stream->mode) {
	case AudioStreamInteractive::MODE_PLAYLIST:
		stop();
		start(p_time);
		break;
	case AudioStreamInteractive::MODE_SYNCHRONIZED: {
		int count = MIN(stream->stream_count, (int)sync_playback.size());
		for (int i = 0; i < count; i++) {
			if (sync_playback[i].is_valid()) {
				sync_playback[i]->seek(p_time);
			}
		}
	} break;
	case AudioStreamInteractive::MODE_CLIPS:
	default:
		// Seek not supported in clips mode.
		break;
	}
}

int AudioStreamPlaybackInteractive::mix(AudioFrame* p_buffer, float p_rate_scale, int p_frames)
{
	if (stream.is_null()) {
		return 0;
	}

	switch (stream->mode) {
	case AudioStreamInteractive::MODE_PLAYLIST:
		return _mix_playlist(p_buffer, p_rate_scale, p_frames);
	case AudioStreamInteractive::MODE_SYNCHRONIZED:
		return _mix_sync(p_buffer, p_rate_scale, p_frames);
	case AudioStreamInteractive::MODE_CLIPS:
	default:
		return _mix_clips(p_buffer, p_rate_scale, p_frames);
	}
}

int AudioStreamPlaybackInteractive::_mix_clips(
	AudioFrame* p_buffer, float p_rate_scale, int p_frames)
{
	if (active && clips_version != stream->version) {
		stop();
	}

	if (clips_switch_request != -1) {
		if (active) {
			_queue(clips_switch_request, false);
		}
		clips_switch_request = -1;
	}

	if (!active) {
		return 0;
	}

	int todo = p_frames;

	while (todo) {
		int to_mix = MIN(todo, BUFFER_SIZE);
		_mix_internal(to_mix);
		for (int i = 0; i < to_mix; i++) {
			p_buffer[i] = mix_buffer[i];
		}
		p_buffer += to_mix;
		todo -= to_mix;
	}

	return p_frames;
}

void AudioStreamPlaybackInteractive::_mix_internal(int p_frames)
{
	for (int i = 0; i < p_frames; i++) {
		mix_buffer[i] = AudioFrame(0, 0);
	}

	bool any_active = false;
	int count = MIN(stream->clip_count, (int)clips_states.size());
	for (int i = 0; i < count; i++) {
		if (!std::get<2>(clips_states[i])) {
			continue;
		}

		_mix_internal_state(i, p_frames);

		any_active = std::get<2>(clips_states[i]) || any_active;
	}
	if (!any_active) {
		active = false;
		clips_playback_current = -1;
	}
}

void AudioStreamPlaybackInteractive::_mix_internal_state(int p_state_idx, int p_frames)
{
	ClipState& state = clips_states[p_state_idx];
	double mix_rate = double(AudioServer::get_mix_rate());
	double frame_inc = 1.0 / mix_rate;

	int from_frame = 0;
	int queue_next = -1;

	if (std::get<7>(state)) {
		// Did not start mixing yet, wait.
		double mix_time = p_frames * frame_inc;
		if (std::get<3>(state) < mix_time) {
			// time to start!
			from_frame = std::get<3>(state) * mix_rate;
			std::get<3>(state) = 0;
			if (std::get<5>(state) == 0.0) {
				queue_next = std::get<6>(state);
			}
			clips_playback_current = p_state_idx;
			std::get<7>(state) = false;
		}
		else {
			// This is for fade in of new stream.
			std::get<3>(state) -= mix_time;
			return; // Nothing to do
		}
	}

	std::get<8>(state) = std::get<1>(state)->get_playback_position();
	std::get<1>(state)->mix(temp_buffer + from_frame, 1.0, p_frames - from_frame);

	double frame_fade_inc = std::get<5>(state) * frame_inc;
	for (int i = from_frame; i < p_frames; i++) {
		if (std::get<3>(state)) {
			// This is for fade out of existing stream;
			std::get<3>(state) -= frame_inc;
			if (std::get<3>(state) < 0.0) {
				std::get<3>(state) = 0.0;
			}
		}
		else if (frame_fade_inc > 0) {
			std::get<4>(state) += frame_fade_inc;
			if (std::get<4>(state) >= 1.0) {
				std::get<5>(state) = 0.0;
				frame_fade_inc = 0.0;
				std::get<4>(state) = 1.0;
				queue_next = std::get<6>(state);
			}
		}
		else if (frame_fade_inc < 0.0) {
			std::get<4>(state) += frame_fade_inc;
			if (std::get<4>(state) <= 0.0) {
				std::get<5>(state) = 0.0;
				frame_fade_inc = 0.0;
				std::get<4>(state) = 0.0;
				std::get<1>(state)->stop(); // Stop playback and break, no point to continue mixing
				break;
			}
		}

		mix_buffer[i] += temp_buffer[i] * std::get<4>(state);
		std::get<8>(state) += frame_inc;
	}

	if (!std::get<1>(state)->is_playing()) {
		// It finished because it either reached end or faded out, so deactivate and continue.
		std::get<2>(state) = false;
	}
	if (queue_next != -1) {
		_queue(queue_next, true);
	}
}

int AudioStreamPlaybackInteractive::_mix_playlist(
	AudioFrame* p_buffer, float p_rate_scale, int p_frames)
{
	if (!active) {
		return 0;
	}

	double time_dec = (1.0 / AudioServer::get_mix_rate());
	double fade_dec = (1.0 / stream->fade_time) / AudioServer::get_mix_rate();

	int todo = p_frames;

	while (todo) {
		int to_mix = MIN(todo, MIX_BUFFER_SIZE);

		playlist_playback[playlist_play_order[playlist_play_index]]->mix(mix_buffer, 1.0, to_mix);
		if (playlist_fade_index != -1) {
			playlist_playback[playlist_fade_index]->mix(temp_buffer, 1.0, to_mix);
		}

		playlist_offset += time_dec * to_mix;

		for (int i = 0; i < to_mix; i++) {
			*p_buffer = mix_buffer[i];
			playlist_stream_todo -= time_dec;
			if (playlist_stream_todo < 0) {
				// find next stream.
				int prev = playlist_play_order[playlist_play_index];

				for (int j = 0; j < stream->stream_count; j++) {
					playlist_play_index++;
					if (playlist_play_index >= stream->stream_count) {
						// No loop, exit.
						if (!stream->loop) {
							for (int k = i; k < todo - i; k++) {
								p_buffer[k] = AudioFrame(0, 0);
							}
							todo = to_mix;
							active = false;
							break;
						}

						_update_order();
						playlist_play_index = 0;
						playlist_loop_count++;
						playlist_offset = time_dec * (to_mix - i);
					}

					if (playlist_playback[playlist_play_order[playlist_play_index]].is_valid()) {
						break;
					}
				}

				if (!active) {
					break;
				}

				if (playlist_playback[playlist_play_order[playlist_play_index]].is_null()) {
					todo = to_mix; // Weird error.
					active = false;
					break;
				}

				bool restart = true;
				if (prev == playlist_play_order[playlist_play_index]) {
					// Went back to the same one, continue loop (if it loops) or restart if it does
					// not.
					if (stream->audio_streams[prev]->has_loop()) {
						restart = false;
					}
					playlist_fade_index = -1;
				}
				else {
					// Move current mixed data to fade buffer (temp_buffer).
					for (int j = i; j < to_mix; j++) {
						temp_buffer[j] = mix_buffer[j];
					}

					playlist_fade_index = prev;
					playlist_fade_volume = 1.0;
				}

				int idx = playlist_play_order[playlist_play_index];

				if (restart) {
					playlist_playback[idx]->start(0); // No loop, just cold-restart.
					playlist_playback[idx]->mix(
						mix_buffer + i, 1.0, to_mix - i); // Fill rest of mix buffer
				}

				// Update fade todo.
				double bpm = stream->audio_streams[idx]->get_bpm();
				int beat_count = stream->audio_streams[idx]->get_beat_count();

				if (bpm > 0.0 && beat_count > 0) {
					playlist_stream_todo = beat_count * 60.0 / bpm;
				}
				else {
					playlist_stream_todo = stream->audio_streams[idx]->get_length();
				}
			}

			if (playlist_fade_index != -1) {
				*p_buffer += temp_buffer[i] * playlist_fade_volume;
				playlist_fade_volume -= fade_dec;
				if (playlist_fade_volume <= 0.0) {
					playlist_playback[playlist_fade_index]->stop();
					playlist_fade_index = -1;
				}
			}

			p_buffer++;
		}

		todo -= to_mix;
	}

	return p_frames;
}

int AudioStreamPlaybackInteractive::_mix_sync(
	AudioFrame* p_buffer, float p_rate_scale, int p_frames)
{
	if (!active) {
		return 0;
	}

	int todo = p_frames;
	int count = MIN(stream->stream_count, (int)sync_playback.size());

	bool any_active = false;
	while (todo) {
		int to_mix = MIN(todo, MIX_BUFFER_SIZE);

		bool first = true;
		for (int i = 0; i < count; i++) {
			if (sync_playback[i].is_valid() && sync_playback[i]->is_playing()) {
				float db = (uint32_t)i < stream->audio_stream_volume_db.size()
							   ? stream->audio_stream_volume_db[i]
							   : 0.0f;
				float volume = Math::db_to_linear(db);
				if (first) {
					sync_playback[i]->mix(p_buffer, p_rate_scale, to_mix);
					for (int j = 0; j < to_mix; j++) {
						p_buffer[j] *= volume;
					}
					first = false;
					any_active = true;
				}
				else {
					sync_playback[i]->mix(mix_buffer, p_rate_scale, to_mix);
					for (int j = 0; j < to_mix; j++) {
						p_buffer[j] += mix_buffer[j] * volume;
					}
				}
			}
		}

		if (first) {
			// Nothing mixed, put zeroes.
			for (int j = 0; j < to_mix; j++) {
				p_buffer[j] = AudioFrame(0, 0);
			}
		}

		p_buffer += to_mix;
		todo -= to_mix;
	}

	if (!any_active) {
		active = false;
	}
	return p_frames;
}

void AudioStreamPlaybackInteractive::tag_used_streams()
{
	if (stream.is_null()) {
		return;
	}

	switch (stream->mode) {
	case AudioStreamInteractive::MODE_PLAYLIST:
		if (active && (uint32_t)playlist_play_index < playlist_play_order.size()) {
			int idx = playlist_play_order[playlist_play_index];
			if ((uint32_t)idx < stream->audio_streams.size() &&
				stream->audio_streams[idx].is_valid() && (uint32_t)idx < playlist_playback.size() &&
				playlist_playback[idx].is_valid()) {
				stream->audio_streams[idx]->tag_used(
					playlist_playback[idx]->get_playback_position());
			}
		}
		stream->tag_used(0);
		break;

	case AudioStreamInteractive::MODE_SYNCHRONIZED:
		if (active) {
			int count = MIN(stream->stream_count, (int)sync_playback.size());
			for (int i = 0; i < count; i++) {
				if (sync_playback[i].is_valid() && sync_playback[i]->is_playing() &&
					(uint32_t)i < stream->audio_streams.size() &&
					stream->audio_streams[i].is_valid()) {
					stream->audio_streams[i]->tag_used(sync_playback[i]->get_playback_position());
				}
			}
			stream->tag_used(0);
		}
		break;

	case AudioStreamInteractive::MODE_CLIPS:
	default: {
		int count = MIN(stream->clip_count, (int)clips_states.size());
		for (int i = 0; i < count; i++) {
			if (std::get<2>(clips_states[i]) && !std::get<7>(clips_states[i]) &&
				std::get<1>(clips_states[i])->is_playing()) {
				std::get<0>(clips_states[i])->tag_used(
					std::get<1>(clips_states[i])->get_playback_position());
			}
		}
		stream->tag_used(0);
	} break;
	}
}

void AudioStreamPlaybackInteractive::switch_to_clip_by_name(const String& p_name)
{
	if (p_name == String()) {
		clips_switch_request = -1;
		return;
	}

	ERR_FAIL_COND_MSG(stream.is_null(), "Attempted to switch while not playing back any stream.");

	for (int i = 0; i < stream->get_clip_count(); i++) {
		if (stream->get_clip_name(i) == p_name) {
			clips_switch_request = i;
			return;
		}
	}
	ERR_FAIL_MSG("Clip not found: " + String(p_name));
}

void AudioStreamPlaybackInteractive::switch_to_clip(int p_index)
{
	clips_switch_request = p_index;
}

int AudioStreamPlaybackInteractive::get_current_clip_index() const
{
	return clips_playback_current;
}

int AudioStreamPlaybackInteractive::get_loop_count() const
{
	if (stream.is_null()) {
		return 0;
	}

	switch (stream->mode) {
	case AudioStreamInteractive::MODE_PLAYLIST:
		return playlist_loop_count;
	case AudioStreamInteractive::MODE_SYNCHRONIZED: {
		int min_loops = 0;
		bool min_loops_found = false;
		int count = MIN(stream->stream_count, (int)sync_playback.size());
		for (int i = 0; i < count; i++) {
			if (sync_playback[i].is_valid() && sync_playback[i]->is_playing()) {
				int loops = sync_playback[i]->get_loop_count();
				if (!min_loops_found || loops < min_loops) {
					min_loops = loops;
					min_loops_found = true;
				}
			}
		}
		return min_loops;
	}
	case AudioStreamInteractive::MODE_CLIPS:
	default:
		return 0;
	}
}

double AudioStreamPlaybackInteractive::get_playback_position() const
{
	if (stream.is_null()) {
		return 0.0;
	}

	switch (stream->mode) {
	case AudioStreamInteractive::MODE_PLAYLIST:
		return playlist_offset;
	case AudioStreamInteractive::MODE_SYNCHRONIZED: {
		float max_pos = 0;
		bool pos_found = false;
		int count = MIN(stream->stream_count, (int)sync_playback.size());
		for (int i = 0; i < count; i++) {
			if (sync_playback[i].is_valid() && sync_playback[i]->is_playing()) {
				float pos = sync_playback[i]->get_playback_position();
				if (!pos_found || pos > max_pos) {
					max_pos = pos;
					pos_found = true;
				}
			}
		}
		return max_pos;
	}
	case AudioStreamInteractive::MODE_CLIPS:
	default:
		return 0.0;
	}
}

bool AudioStreamPlaybackInteractive::is_playing() const { return active; }

void initialize_interactive_music_module(ModuleInitializationLevel p_level) {}

void uninitialize_interactive_music_module(ModuleInitializationLevel p_level)
{
	// Nothing to do here.
}
#endif // defined(MODULE_INTERACTIVE_MUSIC_ENABLED)

#if defined(MODULE_MP3_ENABLED)
#define DR_MP3_FLOAT_OUTPUT
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO

#include <thirdparty/dr_libs/dr_bridge.h>
#include "servers/display/display_server.h"
#include <thirdparty/dr_libs/dr_mp3.h>
#include "servers/display/display_server.h"

class AudioStreamPlaybackCompressed;

class AudioStreamMP3 final : public AudioStream
{
	friend class AudioStreamPlaybackCompressed;

	TightLocalVector<uint8_t> data;

	float sample_rate = 1.0;
	int channels = 1;
	float length = 0.0;
	bool loop = false;
	float loop_offset = 0.0;

	double bpm = 0;
	int beat_count = 0;
	int bar_beats = 4;

protected:

public:
	static Ref<AudioStreamMP3> load_from_buffer(const Vector<uint8_t>& p_stream_data);
	static Ref<AudioStreamMP3> load_from_file(const String& p_path);

	void set_loop(bool p_enable);
	virtual bool has_loop() const override;

	void set_loop_offset(double p_seconds);
	double get_loop_offset() const;

	void set_bpm(double p_bpm);
	virtual double get_bpm() const override;

	void set_beat_count(int p_beat_count);
	virtual int get_beat_count() const override;

	void set_bar_beats(int p_bar_beats);
	virtual int get_bar_beats() const override;

	virtual Ref<AudioStreamPlayback> instantiate_playback() override;

	void set_data(const Vector<uint8_t>& p_data);
	Vector<uint8_t> get_data() const;

	virtual double get_length() const override;

	virtual bool is_monophonic() const override;

	virtual bool can_be_sampled() const override { return true; }

	virtual Ref<AudioSample> generate_sample() const override;
};



void AudioStreamMP3::set_data(const Vector<uint8_t>& p_data)
{
	drmp3* mp3d = memnew(drmp3);
	int success = drmp3_init_memory(
		mp3d, p_data.ptr(), p_data.size(), (drmp3_allocation_callbacks*)&dr_alloc_calls);
	if (!success || mp3d->sampleRate == 0) {
		memdelete(mp3d);
		ERR_FAIL_MSG("Failed to decode mp3 file. Make sure it is a valid mp3 audio file.");
	}

	channels = mp3d->channels;
	sample_rate = mp3d->sampleRate;
	length = float(drmp3_get_pcm_frame_count(mp3d)) / (mp3d->sampleRate);

	drmp3_uninit(mp3d);
	memdelete(mp3d);

	data = p_data;
}

Vector<uint8_t> AudioStreamMP3::get_data() const { return Vector<uint8_t>(data); }

void AudioStreamMP3::set_loop(bool p_enable) { loop = p_enable; }

bool AudioStreamMP3::has_loop() const { return loop; }

void AudioStreamMP3::set_loop_offset(double p_seconds) { loop_offset = p_seconds; }

double AudioStreamMP3::get_loop_offset() const { return loop_offset; }

double AudioStreamMP3::get_length() const { return length; }

bool AudioStreamMP3::is_monophonic() const { return false; }

void AudioStreamMP3::set_bpm(double p_bpm)
{
	ERR_FAIL_COND(p_bpm < 0);
	bpm = p_bpm;
	emit_changed();
}

double AudioStreamMP3::get_bpm() const { return bpm; }

void AudioStreamMP3::set_beat_count(int p_beat_count)
{
	ERR_FAIL_COND(p_beat_count < 0);
	beat_count = p_beat_count;
	emit_changed();
}

int AudioStreamMP3::get_beat_count() const { return beat_count; }

void AudioStreamMP3::set_bar_beats(int p_bar_beats)
{
	ERR_FAIL_COND(p_bar_beats < 0);
	bar_beats = p_bar_beats;
	emit_changed();
}

int AudioStreamMP3::get_bar_beats() const { return bar_beats; }

Ref<AudioSample> AudioStreamMP3::generate_sample() const
{
	Ref<AudioSample> sample;
	sample.instantiate();
	sample->loop_mode =
		loop ? AudioSample::LoopMode::LOOP_FORWARD : AudioSample::LoopMode::LOOP_DISABLED;
	sample->loop_begin = loop_offset;
	sample->loop_end = 0;
	return sample
;
}

Ref<AudioStreamMP3> AudioStreamMP3::load_from_buffer(const Vector<uint8_t>& p_stream_data)
{
	Ref<AudioStreamMP3> mp3_stream;
	mp3_stream.instantiate();
	mp3_stream->set_data(p_stream_data);
	ERR_FAIL_COND_V_MSG(mp3_stream->get_data().is_empty(), Ref<AudioStreamMP3>(),
		"MP3 decoding failed. Check that your data is a valid MP3 audio stream.");
	return mp3_stream;
}

Ref<AudioStreamMP3> AudioStreamMP3::load_from_file(const String& p_path)
{
	const Vector<uint8_t> stream_data = FileAccess::get_file_as_bytes(p_path);
	ERR_FAIL_COND_V_MSG(
		stream_data.is_empty(), Ref<AudioStreamMP3>(), vformat("Cannot open file '%s'.", p_path));
	return load_from_buffer(stream_data);
}

void initialize_mp3_module(ModuleInitializationLevel p_level)
{
#ifdef TOOLS_ENABLED
	if (p_level == MODULE_INITIALIZATION_LEVEL_EDITOR) {
		ResourceFormatImporter::add_importer(Ref<ResourceImporter>(memnew(ResourceImporter(ResourceImporter::FORMAT_MP3))));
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

class OggPacketSequencePlayback : public RefCounted
{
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
	virtual ~OggPacketSequencePlayback();
};
#include "servers/display/display_server.h"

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
#include "servers/display/display_server.h"
#include <vorbis/codec.h>

#include "servers/display/display_server.h"

class AudioStreamPlaybackCompressed;

class AudioStreamOggVorbis final : public AudioStream
{
	friend class AudioStreamPlaybackCompressed;

	int channels = 1;
	double length = 0.0;
	bool loop = false;
	double loop_offset = 0.0;

	// Performs a seek to the beginning of the stream, should not be called during playback!
	// Also causes allocation and deallocation.
	void maybe_update_info();

	Ref<OggPacketSequence> packet_sequence;

	double bpm = 0;
	int beat_count = 0;
	int bar_beats = 4;

public:
	static Ref<AudioStreamOggVorbis> load_from_file(const String& p_path);
	static Ref<AudioStreamOggVorbis> load_from_buffer(const Vector<uint8_t>& p_stream_data);

	void set_loop(bool p_enable);
	virtual bool has_loop() const override;

	void set_loop_offset(double p_seconds);
	double get_loop_offset() const;

	void set_bpm(double p_bpm);
	virtual double get_bpm() const override;

	void set_beat_count(int p_beat_count);
	virtual int get_beat_count() const override;

	void set_bar_beats(int p_bar_beats);
	virtual int get_bar_beats() const override;

	virtual Ref<AudioStreamPlayback> instantiate_playback() override;

	void set_packet_sequence(Ref<OggPacketSequence> p_packet_sequence);
	Ref<OggPacketSequence> get_packet_sequence() const;

	virtual double get_length() const override; // if supported, otherwise return 0

	virtual bool is_monophonic() const override;

	virtual bool can_be_sampled() const override { return true; }

	virtual Ref<AudioSample> generate_sample() const override;
};

class AudioStreamPlaybackCompressed final : public AudioStreamPlaybackResampled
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

	bool _is_sample = false;
	Ref<AudioSamplePlayback> sample_playback;

#if defined(MODULE_MP3_ENABLED)
	drmp3 mp3d = {};
	Ref<AudioStreamMP3> mp3_stream;
#endif

	vorbis_info info;
	vorbis_comment comment;
	vorbis_dsp_state dsp_state;
	vorbis_block block;
	bool info_is_allocated = false;
	bool comment_is_allocated = false;
	bool dsp_state_is_allocated = false;
	bool block_is_allocated = false;
	bool ready = false;
	bool have_samples_left = false;
	bool have_packets_left = false;
	Ref<OggPacketSequence> vorbis_data;
	Ref<OggPacketSequencePlayback> vorbis_data_playback;
	Ref<AudioStreamOggVorbis> vorbis_stream;

	friend class AudioStreamMP3;
	friend class AudioStreamOggVorbis;

	int _mix_mp3(AudioFrame* p_buffer, int p_frames);
	int _mix_ogg(AudioFrame* p_buffer, int p_frames);
	int _mix_frames_vorbis(AudioFrame* p_buffer, int p_frames);
	bool _alloc_vorbis();
	void _seek_ogg(double p_time);

protected:
	virtual int _mix_internal(AudioFrame* p_buffer, int p_frames) override
	{
#if defined(MODULE_MP3_ENABLED)
		if (!is_ogg) return _mix_mp3(p_buffer, p_frames);
#endif
		return _mix_ogg(p_buffer, p_frames);
	}
	virtual float get_stream_sampling_rate() override
	{
#if defined(MODULE_MP3_ENABLED)
		if (!is_ogg) return mp3_stream->sample_rate;
#endif
		return vorbis_data->get_sampling_rate();
	}

public:
	virtual void start(double p_from_pos = 0.0) override
	{
		if (is_ogg) {
			ERR_FAIL_COND(!ready);
			loop_fade_remaining = FADE_SIZE;
		}
		active = true;
		seek(p_from_pos);
		loops = 0;
		begin_resample();
	}
	virtual void stop() override { active = false; }
	virtual bool is_playing() const override { return active; }
	virtual int get_loop_count() const override { return loops; }
	virtual double get_playback_position() const override
	{
#if defined(MODULE_MP3_ENABLED)
		if (!is_ogg) return double(frames_mixed) / mp3_stream->sample_rate;
#endif
		return double(frames_mixed) / (double)vorbis_data->get_sampling_rate();
	}
	virtual void seek(double p_time) override
	{
#if defined(MODULE_MP3_ENABLED)
		if (!is_ogg) {
			if (!active) return;
			if (p_time >= mp3_stream->get_length()) p_time = 0;
			frames_mixed = uint32_t(mp3_stream->sample_rate * p_time);
			drmp3_seek_to_pcm_frame(&mp3d, (uint64_t)frames_mixed);
			return;
		}
#endif
		_seek_ogg(p_time);
	}
	virtual void tag_used_streams() override
	{
#if defined(MODULE_MP3_ENABLED)
		if (!is_ogg) { mp3_stream->tag_used(get_playback_position()); return; }
#endif
		vorbis_stream->tag_used(get_playback_position());
	}
	virtual void set_is_sample(bool p_is_sample) override { _is_sample = p_is_sample; }
	virtual bool get_is_sample() const override { return _is_sample; }
	virtual Ref<AudioSamplePlayback> get_sample_playback() const override { return sample_playback; }
	virtual void set_sample_playback(const Ref<AudioSamplePlayback>& p_playback) override
	{
		sample_playback = p_playback;
		if (sample_playback.is_valid()) {
			sample_playback->stream_playback = Ref<AudioStreamPlayback>(this);
		}
	}

	AudioStreamPlaybackCompressed() {}
	~AudioStreamPlaybackCompressed()
	{
#if defined(MODULE_MP3_ENABLED)
		if (!is_ogg) {
			drmp3_uninit(&mp3d);
			return;
		}
#endif
		if (block_is_allocated) vorbis_block_clear(&block);
		if (dsp_state_is_allocated) vorbis_dsp_clear(&dsp_state);
		if (comment_is_allocated) vorbis_comment_clear(&comment);
		if (info_is_allocated) vorbis_info_clear(&info);
	}
};

#if defined(MODULE_MP3_ENABLED)
int AudioStreamPlaybackCompressed::_mix_mp3(AudioFrame* p_buffer, int p_frames)
{
	if (!active) {
		return 0;
	}

	int todo = p_frames;
	int frames_mixed_this_step = p_frames;

	bool beat_loop = mp3_stream->has_loop() && mp3_stream->get_bpm() > 0 && mp3_stream->get_beat_count() > 0;
	bool use_loop = looping_override ? looping : mp3_stream->loop;
	int beat_length_frames = -1;
	if (beat_loop) {
		beat_length_frames = mp3_stream->get_beat_count() * mp3_stream->sample_rate * 60 / mp3_stream->get_bpm();
	}

	while (todo && active) {
		float buf_frame[2];
		int samples_mixed = drmp3_read_pcm_frames_f32(&mp3d, 1, buf_frame);

		if (samples_mixed) {
			p_buffer[p_frames - todo] = AudioFrame(buf_frame[0], buf_frame[mp3d.channels - 1]);
			if (loop_fade_remaining < FADE_SIZE) {
				p_buffer[p_frames - todo] +=
					loop_fade[loop_fade_remaining] *
					(float(FADE_SIZE - loop_fade_remaining) / float(FADE_SIZE));
				loop_fade_remaining++;
			}
			--todo;
			++frames_mixed;

			if (beat_loop && (int)frames_mixed >= beat_length_frames) {
				for (int i = 0; i < FADE_SIZE; i++) {
					samples_mixed = drmp3_read_pcm_frames_f32(&mp3d, 1, buf_frame);
					loop_fade[i] = AudioFrame(buf_frame[0], buf_frame[mp3d.channels - 1]);
					if (!samples_mixed) {
						break;
					}
				}
				loop_fade_remaining = 0;
				seek(mp3_stream->loop_offset);
				loops++;
			}
		}
		else {
			if (use_loop) {
				seek(mp3_stream->loop_offset);
				loops++;
			}
			else {
				frames_mixed_this_step = p_frames - todo;
				for (int i = p_frames - todo; i < p_frames; i++) {
					p_buffer[i] = AudioFrame(0, 0);
				}
				active = false;
				todo = 0;
			}
		}
	}
	return frames_mixed_this_step;
}

Ref<AudioStreamPlayback> AudioStreamMP3::instantiate_playback()
{
	Ref<AudioStreamPlaybackCompressed> mp3s;

	ERR_FAIL_COND_V_MSG(data.is_empty(), mp3s,
		"This AudioStreamMP3 does not have an audio file assigned "
		"to it. AudioStreamMP3 should not be created from the "
		"inspector or with `.new()`. Instead, load an audio file.");

	mp3s.instantiate();
	mp3s->is_ogg = false;
	mp3s->mp3_stream = Ref<AudioStreamMP3>(this);

	int success = drmp3_init_memory(
		&mp3s->mp3d, data.ptr(), data.size(), (drmp3_allocation_callbacks*)&dr_alloc_calls);

	mp3s->frames_mixed = 0;
	mp3s->active = false;
	mp3s->loops = 0;

	ERR_FAIL_COND_V(!success, Ref<AudioStreamPlaybackCompressed>());

	return mp3s;
}
#endif

int AudioStreamPlaybackCompressed::_mix_ogg(AudioFrame* p_buffer, int p_frames)
{
	ERR_FAIL_COND_V(!ready, 0);

	if (!active) {
		return 0;
	}

	int todo = p_frames;

	int beat_length_frames = -1;
	bool use_loop = looping_override ? looping : vorbis_stream->loop;

	if (use_loop && vorbis_stream->get_bpm() > 0 && vorbis_stream->get_beat_count() > 0) {
		beat_length_frames = vorbis_stream->get_beat_count() * vorbis_data->get_sampling_rate() *
							 60 / vorbis_stream->get_bpm();
	}

	while (todo > 0 && active) {
		AudioFrame* buffer = p_buffer;
		buffer += p_frames - todo;

		int to_mix = todo;
		if (beat_length_frames >= 0 && (beat_length_frames - (int)frames_mixed) < to_mix) {
			to_mix = MAX(0, beat_length_frames - (int)frames_mixed);
		}

		int mixed = _mix_frames_vorbis(buffer, to_mix);
		ERR_FAIL_COND_V(mixed < 0, 0);
		todo -= mixed;
		frames_mixed += mixed;

		if (loop_fade_remaining < FADE_SIZE) {
			int to_fade = loop_fade_remaining + MIN(FADE_SIZE - loop_fade_remaining, mixed);
			for (int i = loop_fade_remaining; i < to_fade; i++) {
				buffer[i - loop_fade_remaining] +=
					loop_fade[i] * (float(FADE_SIZE - i) / float(FADE_SIZE));
			}
			loop_fade_remaining = to_fade;
		}

		if (beat_length_frames >= 0) {
			/**
			 * Length determined by beat length
			 * This code is commented out because, in practice, it is preferred that the fade
			 * is done by the transitioner and this stream just goes on until it ends while fading
			out.
			 *
			 * End fade implementation is left here for reference in case at some point this feature
			 * is desired.

			if (!beat_loop && (int)frames_mixed > beat_length_frames - FADE_SIZE) {
				print_line("beat length fade/after mix?");
				//No loop, just fade and finish
				for (int i = 0; i < mixed; i++) {
					int idx = frames_mixed + i - mixed;
					buffer[i] *= 1.0 - float(MAX(0, (idx - (beat_length_frames - FADE_SIZE)))) /
			float(FADE_SIZE);
				}
				if ((int)frames_mixed == beat_length_frames) {
					for (int i = p_frames - todo; i < p_frames; i++) {
						p_buffer[i] = AudioFrame(0, 0);
					}
					active = false;
					break;
				}
			}
			else
			**/

			if (use_loop && beat_length_frames <= (int)frames_mixed) {
				// End of file when doing beat-based looping. <= used instead of == because importer
				// editing
				if (!have_packets_left && !have_samples_left) {
					// Nothing remaining, so do nothing.
					loop_fade_remaining = FADE_SIZE;
				}
				else {
					// Add some loop fade;
					int faded_mix = _mix_frames_vorbis(loop_fade, FADE_SIZE);

					for (int i = faded_mix; i < FADE_SIZE; i++) {
						// In case lesss was mixed, pad with zeros
						loop_fade[i] = AudioFrame(0, 0);
					}
					loop_fade_remaining = 0;
				}

				seek(vorbis_stream->loop_offset);
				loops++;
				// We still have buffer to fill, start from this element in the next iteration.
				continue;
			}
		}

		if (!have_packets_left && !have_samples_left) {
			// Actual end of file!
			bool is_not_empty = mixed > 0 || vorbis_stream->get_length() > 0;
			if (use_loop && is_not_empty) {
				// loop

				seek(vorbis_stream->loop_offset);
				loops++;
				// We still have buffer to fill, start from this element in the next iteration.

			}
			else {
				for (int i = p_frames - todo; i < p_frames; i++) {
					p_buffer[i] = AudioFrame(0, 0);
				}
				active = false;
			}
		}
	}
	return p_frames - todo;
}

int AudioStreamPlaybackCompressed::_mix_frames_vorbis(AudioFrame* p_buffer, int p_frames)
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

	float** pcm; // Accessed with pcm[channel_idx][sample_idx].

	int frames = vorbis_synthesis_pcmout(&dsp_state, &pcm);
	if (frames > p_frames) {
		frames = p_frames;
		have_samples_left = true;
	}
	else {
		have_samples_left = false;
	}

	if (info.channels > 1) {
		for (int frame = 0; frame < frames; frame++) {
			p_buffer[frame].left = pcm[0][frame];
			p_buffer[frame].right = pcm[1][frame];
		}
	}
	else {
		for (int frame = 0; frame < frames; frame++) {
			p_buffer[frame].left = pcm[0][frame];
			p_buffer[frame].right = pcm[0][frame];
		}
	}
	vorbis_synthesis_read(&dsp_state, frames);
	return frames;
}

bool AudioStreamPlaybackCompressed::_alloc_vorbis()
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

void AudioStreamPlaybackCompressed::_seek_ogg(double p_time)
{
	ERR_FAIL_COND(!ready);
	ERR_FAIL_COND(vorbis_stream.is_null());
	if (!active) {
		return;
	}

	if (p_time >= vorbis_stream->get_length()) {
		p_time = 0;
	}

	frames_mixed = uint32_t(vorbis_data->get_sampling_rate() * p_time);

	const int64_t desired_sample = p_time * get_stream_sampling_rate();

	if (!vorbis_data_playback->seek_page(desired_sample)) {
		WARN_PRINT("seek failed");
		return;
	}

	// We want to start decoding before the page that we expect the sample to be in (the sample may
	// be part of a partial packet across page boundaries). Otherwise, the decoder may not have
	// synchronized before reaching the sample.
	int64_t start_page_number = vorbis_data_playback->get_page_number() - 1;
	if (start_page_number < 0) {
		start_page_number = 0;
	}

	while (true) {
		ogg_packet* packet;
		int err;

		// We start at an unknown granule position.
		int64_t granule_pos = -1;

		// Decode data until we get to the desired sample or notice that we have read past it.
		vorbis_data_playback->set_page_number(start_page_number);
		vorbis_synthesis_restart(&dsp_state);

		while (true) {
			if (!vorbis_data_playback->next_ogg_packet(&packet)) {
				WARN_PRINT_ONCE("Seeking beyond limits");
				return;
			}

			err = vorbis_synthesis(&block, packet);
			if (err != OV_ENOTAUDIO) {
				ERR_FAIL_COND_MSG(err != 0, "Error during vorbis synthesis " + itos(err) + ".");

				err = vorbis_synthesis_blockin(&dsp_state, &block);
				ERR_FAIL_COND_MSG(
					err != 0, "Error during vorbis block processing " + itos(err) + ".");

				int samples_out = vorbis_synthesis_pcmout(&dsp_state, nullptr);

				if (granule_pos < 0) {
					// We don't know where we are yet, so just keep on decoding.
					err = vorbis_synthesis_read(&dsp_state, samples_out);
					ERR_FAIL_COND_MSG(
						err != 0, "Error during vorbis read updating " + itos(err) + ".");
				}
				else if (granule_pos + samples_out >= desired_sample) {
					// Our sample is in this block. Skip the beginning of the block up to the
					// sample, then return.
					int skip_samples = (int)(desired_sample - granule_pos);
					err = vorbis_synthesis_read(&dsp_state, skip_samples);
					ERR_FAIL_COND_MSG(
						err != 0, "Error during vorbis read updating " + itos(err) + ".");
					have_samples_left = skip_samples < samples_out;
					have_packets_left = !packet->e_o_s;
					return;
				}
				else {
					// Our sample is not in this block. Skip it.
					err = vorbis_synthesis_read(&dsp_state, samples_out);
					ERR_FAIL_COND_MSG(
						err != 0, "Error during vorbis read updating " + itos(err) + ".");
					granule_pos += samples_out;
				}
			}
			if (packet->granulepos != -1) {
				// We found an update to our granule position.
				granule_pos = packet->granulepos;
				if (granule_pos > desired_sample) {
					// We've read past our sample. We need to start on an earlier page.
					if (start_page_number == 0) {
						// We didn't find the sample even reading from the beginning.
						have_samples_left = false;
						have_packets_left = !packet->e_o_s;
						return;
					}
					start_page_number--;
					break;
				}
			}
			if (packet->e_o_s) {
				// We've reached the end of the stream and didn't find our sample.
				have_samples_left = false;
				have_packets_left = false;
				return;
			}
		}
	}
}

Ref<AudioStreamPlayback> AudioStreamOggVorbis::instantiate_playback()
{
	Ref<AudioStreamPlaybackCompressed> ovs;

	ERR_FAIL_COND_V(packet_sequence.is_null(), nullptr);

	ovs.instantiate();
	ovs->is_ogg = true;
	ovs->vorbis_stream = Ref<AudioStreamOggVorbis>(this);
	ovs->vorbis_data = packet_sequence;
	ovs->frames_mixed = 0;
	ovs->active = false;
	ovs->loops = 0;
	if (ovs->_alloc_vorbis()) {
		return ovs;
	}
	// Failed to allocate data structures.
	return nullptr;
}

void AudioStreamOggVorbis::set_packet_sequence(Ref<OggPacketSequence> p_packet_sequence)
{
	packet_sequence = p_packet_sequence;
	if (packet_sequence.is_valid()) {
		maybe_update_info();
	}
}

Ref<OggPacketSequence> AudioStreamOggVorbis::get_packet_sequence() const { return packet_sequence; }

void AudioStreamOggVorbis::set_loop(bool p_enable) { loop = p_enable; }

bool AudioStreamOggVorbis::has_loop() const { return loop; }

void AudioStreamOggVorbis::set_loop_offset(double p_seconds) { loop_offset = p_seconds; }

double AudioStreamOggVorbis::get_loop_offset() const { return loop_offset; }

double AudioStreamOggVorbis::get_length() const
{
	ERR_FAIL_COND_V(packet_sequence.is_null(), 0);
	return packet_sequence->get_length();
}

void AudioStreamOggVorbis::set_bpm(double p_bpm)
{
	ERR_FAIL_COND(p_bpm < 0);
	bpm = p_bpm;
	emit_changed();
}

double AudioStreamOggVorbis::get_bpm() const { return bpm; }

void AudioStreamOggVorbis::set_beat_count(int p_beat_count)
{
	ERR_FAIL_COND(p_beat_count < 0);
	beat_count = p_beat_count;
	emit_changed();
}

int AudioStreamOggVorbis::get_beat_count() const { return beat_count; }

void AudioStreamOggVorbis::set_bar_beats(int p_bar_beats)
{
	ERR_FAIL_COND(p_bar_beats < 2);
	bar_beats = p_bar_beats;
	emit_changed();
}

int AudioStreamOggVorbis::get_bar_beats() const { return bar_beats; }

bool AudioStreamOggVorbis::is_monophonic() const { return false; }

Ref<AudioStreamOggVorbis> AudioStreamOggVorbis::load_from_buffer(
	const Vector<uint8_t>& p_stream_data)
{
	Ref<AudioStreamOggVorbis> ogg_vorbis_stream;
	ogg_vorbis_stream.instantiate();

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
		ERR_FAIL_COND_V_MSG(err != 0, Ref<AudioStreamOggVorbis>(), "Ogg sync error " + itos(err));
		while (ogg_sync_pageout(&sync_state, &page) != 1) {
			if (cursor >= size_t(p_stream_data.size())) {
				done = true;
				break;
			}
			err = ogg_sync_check(&sync_state);
			ERR_FAIL_COND_V_MSG(
				err != 0, Ref<AudioStreamOggVorbis>(), "Ogg sync error " + itos(err));
			char* sync_buf = ogg_sync_buffer(&sync_state, OGG_SYNC_BUFFER_SIZE);
			err = ogg_sync_check(&sync_state);
			ERR_FAIL_COND_V_MSG(
				err != 0, Ref<AudioStreamOggVorbis>(), "Ogg sync error " + itos(err));
			size_t copy_size = p_stream_data.size() - cursor;
			if (copy_size > OGG_SYNC_BUFFER_SIZE) {
				copy_size = OGG_SYNC_BUFFER_SIZE;
			}
			memcpy(sync_buf, &p_stream_data[cursor], copy_size);
			ogg_sync_wrote(&sync_state, copy_size);
			cursor += copy_size;
			err = ogg_sync_check(&sync_state);
			ERR_FAIL_COND_V_MSG(
				err != 0, Ref<AudioStreamOggVorbis>(), "Ogg sync error " + itos(err));
		}
		if (done) {
			break;
		}
		err = ogg_sync_check(&sync_state);
		ERR_FAIL_COND_V_MSG(err != 0, Ref<AudioStreamOggVorbis>(), "Ogg sync error " + itos(err));

		// Have a page now.
		if (!initialized_stream) {
			if (ogg_stream_init(&stream_state, ogg_page_serialno(&page))) {
				ERR_FAIL_V_MSG(
					Ref<AudioStreamOggVorbis>(), "Failed allocating memory for Ogg Vorbis stream.");
			}
			initialized_stream = true;
		}
		ogg_stream_pagein(&stream_state, &page);
		err = ogg_stream_check(&stream_state);
		ERR_FAIL_COND_V_MSG(err != 0, Ref<AudioStreamOggVorbis>(), "Ogg stream error " + itos(err));
		int desync_iters = 0;

		RBMap<uint64_t, Vector<Vector<uint8_t>>> sorted_packets;
		int64_t granule_pos = 0;

		while (true) {
			err = ogg_stream_packetout(&stream_state, &packet);
			if (err == -1) {
				// According to the docs this is usually recoverable, but don't sit here spinning
				// forever.
				desync_iters++;
				WARN_PRINT_ONCE("Desync during ogg import.");
				ERR_FAIL_COND_V_MSG(desync_iters > 100, Ref<AudioStreamOggVorbis>(),
					"Packet sync issue during Ogg import");
				continue;
			}
			else if (err == 0) {
				// Not enough data to fully reconstruct a packet. Go on to the next page.
				break;
			}
			if (packet_count == 0 && vorbis_synthesis_idheader(&packet) == 0) {
				print_verbose("Found a non-vorbis-header packet in a header position");
				// Clearly this logical stream is not a vorbis stream, so destroy it and try again
				// with the next page.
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
		ERR_FAIL_V_MSG(Ref<AudioStreamOggVorbis>(),
			"Ogg Vorbis decoding failed. Check that your data is a valid Ogg Vorbis audio stream.");
	}

	ogg_vorbis_stream->set_packet_sequence(ogg_packet_sequence);

	return ogg_vorbis_stream;
}

Ref<AudioStreamOggVorbis> AudioStreamOggVorbis::load_from_file(const String& p_path)
{
	const Vector<uint8_t> stream_data = FileAccess::get_file_as_bytes(p_path);
	ERR_FAIL_COND_V_MSG(stream_data.is_empty(), Ref<AudioStreamOggVorbis>(),
		vformat("Cannot open file '%s'.", p_path));
	return load_from_buffer(stream_data);
}

void AudioStreamOggVorbis::maybe_update_info() {}

Ref<AudioSample> AudioStreamOggVorbis::generate_sample() const { return Ref<AudioSample>(); }

void initialize_vorbis_module(ModuleInitializationLevel p_level)
{
#ifdef TOOLS_ENABLED
	if (p_level == MODULE_INITIALIZATION_LEVEL_EDITOR) {
		ResourceFormatImporter::add_importer(Ref<ResourceImporter>(memnew(ResourceImporter(ResourceImporter::FORMAT_OGG_VORBIS))));
	}
#endif
}

void uninitialize_vorbis_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_VORBIS_ENABLED)

#if defined(MODULE_THEORA_ENABLED)

#ifdef TOOLS_ENABLED
#include <theora/theoraenc.h>
#include <vorbis/codec.h>
#include <vorbis/vorbisenc.h>
#include "servers/display/display_server.h"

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

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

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

#if defined(MODULE_BMP_ENABLED)

	static const unsigned BITMAP_SIGNATURE = 0x4d42;

	static const unsigned BITMAP_FILE_HEADER_SIZE = 14; // bmp_file_header_s
	static const unsigned BITMAP_INFO_HEADER_MIN_SIZE = 40; // bmp_info_header_s

	enum bmp_compression_s {
		BI_RGB = 0x00,
		BI_RLE8 = 0x01, // compressed
		BI_RLE4 = 0x02, // compressed
		BI_BITFIELDS = 0x03,
		BI_JPEG = 0x04,
		BI_PNG = 0x05,
		BI_ALPHABITFIELDS = 0x06,
		BI_CMYK = 0x0b,
		BI_CMYKRLE8 = 0x0c, // compressed
		BI_CMYKRLE4 = 0x0d // compressed
	};

	struct bmp_header_s {
		uint16_t bmp_signature = 0;
		uint32_t bmp_file_size = 0;
		uint32_t bmp_file_padding = 0;
		uint32_t bmp_file_offset = 0;

		uint32_t bmp_header_size = 0;
		uint32_t bmp_width = 0;
		uint32_t bmp_height = 0;
		uint16_t bmp_planes = 0;
		uint16_t bmp_bit_count = 0;
		uint32_t bmp_compression = 0;
		uint32_t bmp_size_image = 0;
		uint32_t bmp_pixels_per_meter_x = 0;
		uint32_t bmp_pixels_per_meter_y = 0;
		uint32_t bmp_colors_used = 0;
		uint32_t bmp_important_colors = 0;

		uint16_t alpha_mask = 0x8000;
		uint16_t red_mask = 0x7C00;
		uint16_t green_mask = 0x03E0;
		uint16_t blue_mask = 0x001F;
		uint16_t alpha_mask_width = 1u;
		uint16_t red_mask_width = 5u;
		uint16_t green_mask_width = 5u;
		uint16_t blue_mask_width = 5u;
		uint8_t alpha_offset = 15u;
		uint8_t red_offset = 10u;
		uint8_t green_offset = 5u;
		uint8_t red_max = 32u;
		uint8_t green_max = 32u;
		uint8_t blue_max = 32u;
	};

	static Error _bmp_convert_to_image(Ref<Image> p_image,
			const uint8_t *p_buffer,
			const uint8_t *p_color_buffer,
			const uint32_t color_table_size,
			const bmp_header_s &p_header);

#include "servers/display/display_server.h"

static uint8_t get_mask_width(uint16_t mask) {
	// Returns number of ones in the binary value of the parameter: mask.
	// Uses a Simple pop_count.
	uint8_t c = 0u;
	for (; mask != 0u; mask &= mask - 1u) {
		c++;
	}
	return c;
}

static Error _bmp_convert_to_image(Ref<Image> p_image,
		const uint8_t *p_buffer,
		const uint8_t *p_color_buffer,
		const uint32_t color_table_size,
		const bmp_header_s &p_header) {
	Error err = OK;

	if (p_buffer == nullptr) {
		err = FAILED;
	}

	if (err == OK) {
		size_t index = 0;
		size_t width = (size_t)p_header.bmp_width;
		size_t height = (size_t)p_header.bmp_height;
		size_t bits_per_pixel = (size_t)p_header.bmp_bit_count;

		// Image data (might be indexed)
		Vector<uint8_t> data;
		int data_len = 0;

		if (bits_per_pixel <= 8) { // indexed
			data_len = width * height;
		} else { // color
			data_len = width * height * 4;
		}
		ERR_FAIL_COND_V_MSG(data_len == 0, ERR_BUG, "Couldn't parse the BMP image data.");
		err = data.resize(data_len);

		uint8_t *data_w = data.ptrw();
		uint8_t *write_buffer = data_w;

		const uint32_t width_bytes = (width * bits_per_pixel + 7) / 8;
		const uint32_t line_width = (width_bytes + 3) & ~3; // Padded to 4 bytes.

		const uint8_t *line = p_buffer + (line_width * (height - 1));
		const uint8_t *end_buffer = p_buffer + p_header.bmp_file_size - p_header.bmp_file_offset;
		ERR_FAIL_COND_V(line + line_width > end_buffer, ERR_FILE_CORRUPT);

		for (uint64_t i = 0; i < height; i++) {
			const uint8_t *line_ptr = line;

			for (unsigned int j = 0; j < width; j++) {
				switch (bits_per_pixel) {
					case 1: {
						write_buffer[index] = (line[(j * bits_per_pixel) / 8] >> (8 - bits_per_pixel * (1 + j % 8))) & 0x01;

						index++;
					} break;
					case 2: {
						write_buffer[index] = (line[(j * bits_per_pixel) / 8] >> (8 - bits_per_pixel * (1 + j % 4))) & 0x03;

						index++;
					} break;
					case 4: {
						write_buffer[index] = (line[(j * bits_per_pixel) / 8] >> (8 - bits_per_pixel * (1 + j % 2))) & 0x0f;

						index++;
					} break;
					case 8: {
						uint8_t color_index = *line_ptr;

						write_buffer[index] = color_index;

						index += 1;
						line_ptr += 1;
					} break;
					case 16: {
						uint16_t rgb = (static_cast<uint16_t>(line_ptr[1]) << 8) | line_ptr[0];
						// A1R5G5B5/X1R5G5B5 => uint16_t
						// [A/X]1R5G2 | G3B5 => uint8_t | uint8_t
						uint8_t ba = (rgb & p_header.alpha_mask) >> p_header.alpha_offset; // Alpha 0b 1000 ...
						uint8_t b0 = (rgb & p_header.red_mask) >> p_header.red_offset; // Red   0b 0111 1100 ...
						uint8_t b1 = (rgb & p_header.green_mask) >> p_header.green_offset; // Green 0b 0000 0011 1110 ...
						uint8_t b2 = (rgb & p_header.blue_mask); // >> p_header.blue_offset; // Blue  0b  ... 0001 1111

						// Next we apply some color scaling going from a variable value space to a 256 value space.
						// This may be simplified some but left as is for legibility.
						// float scaled_value = unscaled_value * byte_max_value / color_channel_maximum_value + rounding_offset;
						float f0 = b0 * 255.0f / static_cast<float>(p_header.red_max) + 0.5f;
						float f1 = b1 * 255.0f / static_cast<float>(p_header.green_max) + 0.5f;
						float f2 = b2 * 255.0f / static_cast<float>(p_header.blue_max) + 0.5f;
						write_buffer[index + 0] = static_cast<uint8_t>(f0); // R
						write_buffer[index + 1] = static_cast<uint8_t>(f1); // G
						write_buffer[index + 2] = static_cast<uint8_t>(f2); // B

						if (p_header.alpha_mask_width > 0) {
							write_buffer[index + 3] = ba * 0xFF; // Alpha value(Always true or false so no scaling)
						} else {
							write_buffer[index + 3] = 0xFF; // No Alpha channel, Show everything.
						}

						index += 4;
						line_ptr += 2;
					} break;
					case 24: {
						write_buffer[index + 2] = line_ptr[0];
						write_buffer[index + 1] = line_ptr[1];
						write_buffer[index + 0] = line_ptr[2];
						write_buffer[index + 3] = 0xff;

						index += 4;
						line_ptr += 3;
					} break;
					case 32: {
						write_buffer[index + 2] = line_ptr[0];
						write_buffer[index + 1] = line_ptr[1];
						write_buffer[index + 0] = line_ptr[2];
						write_buffer[index + 3] = line_ptr[3];

						index += 4;
						line_ptr += 4;
					} break;
				}
			}
			line -= line_width;
		}

		if (p_color_buffer == nullptr || color_table_size == 0) { // regular pixels

			p_image->set_data(width, height, false, Image::FORMAT_RGBA8, data);

		} else { // data is in indexed format, extend it

			// Palette data
			Vector<uint8_t> palette_data;
			palette_data.resize(color_table_size * 4);

			uint8_t *palette_data_w = palette_data.ptrw();
			uint8_t *pal = palette_data_w;

			const uint8_t *cb = p_color_buffer;

			for (unsigned int i = 0; i < color_table_size; ++i) {
				pal[i * 4 + 0] = cb[2];
				pal[i * 4 + 1] = cb[1];
				pal[i * 4 + 2] = cb[0];
				pal[i * 4 + 3] = 0xff;

				cb += 4;
			}
			// Extend palette to image
			Vector<uint8_t> extended_data;
			extended_data.resize(data.size() * 4);

			uint8_t *ex_w = extended_data.ptrw();
			uint8_t *dest = ex_w;

			const int num_pixels = width * height;

			for (int i = 0; i < num_pixels; i++) {
				dest[0] = pal[write_buffer[i] * 4 + 0];
				dest[1] = pal[write_buffer[i] * 4 + 1];
				dest[2] = pal[write_buffer[i] * 4 + 2];
				dest[3] = pal[write_buffer[i] * 4 + 3];

				dest += 4;
			}
			p_image->set_data(width, height, false, Image::FORMAT_RGBA8, extended_data);
		}
	}
	return err;
}

static Error _bmp_load_image(Ref<Image> p_image, Ref<FileAccess> f, uint32_t p_flags, float p_scale) {
	bmp_header_s bmp_header;
	Error err = ERR_INVALID_DATA;

	// A valid bmp file should always at least have a
	// file header and a minimal info header
	if (f->get_length() > BITMAP_FILE_HEADER_SIZE + BITMAP_INFO_HEADER_MIN_SIZE) {
		// File Header
		bmp_header.bmp_signature = f->get_16();
		if (bmp_header.bmp_signature == BITMAP_SIGNATURE) {
			bmp_header.bmp_file_size = f->get_32();
			bmp_header.bmp_file_padding = f->get_32();
			bmp_header.bmp_file_offset = f->get_32();

			// Info Header
			bmp_header.bmp_header_size = f->get_32();
			ERR_FAIL_COND_V_MSG(bmp_header.bmp_header_size < BITMAP_INFO_HEADER_MIN_SIZE, ERR_FILE_CORRUPT,
					vformat("Couldn't parse the BMP info header. The file is likely corrupt: %s", f->get_path()));

			bmp_header.bmp_width = f->get_32();
			bmp_header.bmp_height = f->get_32();

			bmp_header.bmp_planes = f->get_16();
			ERR_FAIL_COND_V_MSG(bmp_header.bmp_planes != 1, ERR_FILE_CORRUPT,
					vformat("Couldn't parse the BMP planes. The file is likely corrupt: %s", f->get_path()));

			bmp_header.bmp_bit_count = f->get_16();
			bmp_header.bmp_compression = f->get_32();
			bmp_header.bmp_size_image = f->get_32();
			bmp_header.bmp_pixels_per_meter_x = f->get_32();
			bmp_header.bmp_pixels_per_meter_y = f->get_32();
			bmp_header.bmp_colors_used = f->get_32();
			bmp_header.bmp_important_colors = f->get_32();

			switch (bmp_header.bmp_compression) {
				case BI_BITFIELDS: {
					bmp_header.red_mask = f->get_32();
					bmp_header.green_mask = f->get_32();
					bmp_header.blue_mask = f->get_32();
					bmp_header.alpha_mask = f->get_32();

					bmp_header.red_mask_width = get_mask_width(bmp_header.red_mask);
					bmp_header.green_mask_width = get_mask_width(bmp_header.green_mask);
					bmp_header.blue_mask_width = get_mask_width(bmp_header.blue_mask);
					bmp_header.alpha_mask_width = get_mask_width(bmp_header.alpha_mask);

					bmp_header.alpha_offset = bmp_header.red_mask_width + bmp_header.green_mask_width + bmp_header.blue_mask_width;
					bmp_header.red_offset = bmp_header.green_mask_width + bmp_header.blue_mask_width;
					bmp_header.green_offset = bmp_header.blue_mask_width;

					bmp_header.red_max = (1 << bmp_header.red_mask_width) - 1;
					bmp_header.green_max = (1 << bmp_header.green_mask_width) - 1;
					bmp_header.blue_max = (1 << bmp_header.blue_mask_width) - 1;
				} break;
				case BI_RLE8:
				case BI_RLE4:
				case BI_CMYKRLE8:
				case BI_CMYKRLE4: {
					// Stop parsing.
					ERR_FAIL_V_MSG(ERR_UNAVAILABLE,
							vformat("RLE compressed BMP files are not yet supported: %s", f->get_path()));
				} break;
			}
			// Don't rely on sizeof(bmp_file_header) as structure padding
			// adds 2 bytes offset leading to misaligned color table reading
			uint32_t ct_offset = BITMAP_FILE_HEADER_SIZE + bmp_header.bmp_header_size;
			f->seek(ct_offset);

			uint32_t color_table_size = 0;

			// bmp_colors_used may report 0 despite having a color table
			// for 4 and 1 bit images, so don't rely on this information
			if (bmp_header.bmp_bit_count <= 8) {
				// Support 256 colors max
				color_table_size = 1 << bmp_header.bmp_bit_count;
				ERR_FAIL_COND_V_MSG(color_table_size == 0, ERR_BUG,
						vformat("Couldn't parse the BMP color table: %s", f->get_path()));
			}

			Vector<uint8_t> bmp_color_table;
			// Color table is usually 4 bytes per color -> [B][G][R][0]
			bmp_color_table.resize(color_table_size * 4);
			uint8_t *bmp_color_table_w = bmp_color_table.ptrw();
			f->get_buffer(bmp_color_table_w, color_table_size * 4);

			f->seek(bmp_header.bmp_file_offset);

			uint32_t bmp_buffer_size = (bmp_header.bmp_file_size - bmp_header.bmp_file_offset);

			Vector<uint8_t> bmp_buffer;
			err = bmp_buffer.resize(bmp_buffer_size);
			if (err == OK) {
				uint8_t *bmp_buffer_w = bmp_buffer.ptrw();
				f->get_buffer(bmp_buffer_w, bmp_buffer_size);

				const uint8_t *bmp_buffer_r = bmp_buffer.ptr();
				const uint8_t *bmp_color_table_r = bmp_color_table.ptr();
				err = _bmp_convert_to_image(p_image, bmp_buffer_r,
						bmp_color_table_r, color_table_size, bmp_header);
			}
		}
	}
	return err;
}

static Ref<Image> _bmp_mem_loader_func(const uint8_t *p_bmp, int p_size) {
	Ref<FileAccessMemory> memfile;
	memfile.instantiate();
	Error open_memfile_error = memfile->open_custom(p_bmp, p_size);
	ERR_FAIL_COND_V_MSG(open_memfile_error, Ref<Image>(), "Could not create memfile for BMP image buffer.");

	Ref<Image> img;
	img.instantiate();
	Error load_error = _bmp_load_image(img, memfile, false, 1.0f);
	ERR_FAIL_COND_V_MSG(load_error, Ref<Image>(), "Failed to load BMP image.");
	return img;
}

static const char *const _bmp_exts[] = { "bmp", nullptr };
static Ref<ImageFormatLoader> image_loader_bmp;

void initialize_bmp_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::_bmp_mem_loader_func = _bmp_mem_loader_func;
	image_loader_bmp = Ref<ImageFormatLoader>(memnew(ImageFormatLoader(_bmp_load_image, _bmp_exts)));
	ImageLoader::add_image_format_loader(image_loader_bmp);
}

void uninitialize_bmp_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	ImageLoader::remove_image_format_loader(image_loader_bmp);
	image_loader_bmp.unref();
}
#endif // defined(MODULE_BMP_ENABLED)

#if defined(MODULE_DDS_ENABLED)
#include "servers/display/display_server.h"

#define PF_FOURCC(m_s) ((uint32_t)(((m_s)[3] << 24U) | ((m_s)[2] << 16U) | ((m_s)[1] << 8U) | ((m_s)[0])))

// Reference: https://docs.microsoft.com/en-us/windows/win32/direct3ddds/dds-header

enum {
	DDS_MAGIC = 0x20534444,
	DDS_HEADER_SIZE = 124,
	DDS_PIXELFORMAT_SIZE = 32,

	DDSD_PITCH = 0x00000008,
	DDSD_LINEARSIZE = 0x00080000,
	DDSD_MIPMAPCOUNT = 0x00020000,
	DDSD_CAPS = 0x1,
	DDSD_HEIGHT = 0x2,
	DDSD_WIDTH = 0x4,
	DDSD_PIXELFORMAT = 0x1000,
	DDPF_ALPHAPIXELS = 0x00000001,
	DDPF_ALPHAONLY = 0x00000002,
	DDPF_FOURCC = 0x00000004,
	DDPF_RGB = 0x00000040,
	DDPF_RG_SNORM = 0x00080000,

	DDSC2_CUBEMAP = 0x200,
	DDSC2_VOLUME = 0x200000,

	DX10D_1D = 2,
	DX10D_2D = 3,
	DX10D_3D = 4,
};

enum DDSFourCC {
	DDFCC_DXT1 = PF_FOURCC("DXT1"),
	DDFCC_DXT2 = PF_FOURCC("DXT2"),
	DDFCC_DXT3 = PF_FOURCC("DXT3"),
	DDFCC_DXT4 = PF_FOURCC("DXT4"),
	DDFCC_DXT5 = PF_FOURCC("DXT5"),
	DDFCC_ATI1 = PF_FOURCC("ATI1"),
	DDFCC_BC4U = PF_FOURCC("BC4U"),
	DDFCC_ATI2 = PF_FOURCC("ATI2"),
	DDFCC_BC5U = PF_FOURCC("BC5U"),
	DDFCC_A2XY = PF_FOURCC("A2XY"),
	DDFCC_DX10 = PF_FOURCC("DX10"),
	DDFCC_RGBA16 = 36,
	DDFCC_R16F = 111,
	DDFCC_RG16F = 112,
	DDFCC_RGBA16F = 113,
	DDFCC_R32F = 114,
	DDFCC_RG32F = 115,
	DDFCC_RGBA32F = 116,
};

// Reference: https://learn.microsoft.com/en-us/windows/win32/api/dxgiformat/ne-dxgiformat-dxgi_format
enum DXGIFormat {
	DXGI_R32G32B32A32_FLOAT = 2,
	DXGI_R32G32B32_FLOAT = 6,
	DXGI_R16G16B16A16_FLOAT = 10,
	DXGI_R16G16B16A16_UNORM = 11,
	DXGI_R16G16B16A16_UINT = 12,
	DXGI_R32G32_FLOAT = 16,
	DXGI_R10G10B10A2_UNORM = 24,
	DXGI_R8G8B8A8_UNORM = 28,
	DXGI_R8G8B8A8_UNORM_SRGB = 29,
	DXGI_R16G16_FLOAT = 34,
	DXGI_R16G16_UNORM = 35,
	DXGI_R16G16_UINT = 36,
	DXGI_R32_FLOAT = 41,
	DXGI_R8G8_UNORM = 49,
	DXGI_R16_FLOAT = 54,
	DXGI_R16_UNORM = 56,
	DXGI_R16_UINT = 57,
	DXGI_R8_UNORM = 61,
	DXGI_A8_UNORM = 65,
	DXGI_R9G9B9E5 = 67,
	DXGI_BC1_UNORM = 71,
	DXGI_BC1_UNORM_SRGB = 72,
	DXGI_BC2_UNORM = 74,
	DXGI_BC2_UNORM_SRGB = 75,
	DXGI_BC3_UNORM = 77,
	DXGI_BC3_UNORM_SRGB = 78,
	DXGI_BC4_UNORM = 80,
	DXGI_BC5_UNORM = 83,
	DXGI_B5G6R5_UNORM = 85,
	DXGI_B5G5R5A1_UNORM = 86,
	DXGI_B8G8R8A8_UNORM = 87,
	DXGI_BC6H_UF16 = 95,
	DXGI_BC6H_SF16 = 96,
	DXGI_BC7_UNORM = 98,
	DXGI_BC7_UNORM_SRGB = 99,
	DXGI_B4G4R4A4_UNORM = 115,
};

// The legacy bitmasked format names here represent the actual data layout in the files,
// while their official names are flipped (e.g. RGBA8 layout is officially called ABGR8).
enum DDSFormat {
	DDS_DXT1,
	DDS_DXT3,
	DDS_DXT5,
	DDS_ATI1,
	DDS_ATI2,
	DDS_BC6U,
	DDS_BC6S,
	DDS_BC7,
	DDS_R16,
	DDS_RG16,
	DDS_RGBA16,
	DDS_R16I,
	DDS_RG16I,
	DDS_RGBA16I,
	DDS_R16F,
	DDS_RG16F,
	DDS_RGBA16F,
	DDS_R32F,
	DDS_RG32F,
	DDS_RGB32F,
	DDS_RGBA32F,
	DDS_RGB9E5,
	DDS_RGB8,
	DDS_RGBA8,
	DDS_RGBX8,
	DDS_BGR8,
	DDS_BGRA8,
	DDS_BGRX8,
	DDS_BGR5A1,
	DDS_BGR565,
	DDS_B2GR3,
	DDS_B2GR3A8,
	DDS_BGR10A2,
	DDS_RGB10A2,
	DDS_BGRA4,
	DDS_LUMINANCE,
	DDS_LUMINANCE_ALPHA,
	DDS_LUMINANCE_ALPHA_4,
	DDS_RG8,
	DDS_R8,
	DDS_MAX
};

enum DDSType {
	DDST_2D = 1,
	DDST_CUBEMAP,
	DDST_3D,

	DDST_TYPE_MASK = 0x7F,
	DDST_ARRAY = 0x80,
};

using DDSFormatInfo = std::tuple<const char *, bool, uint32_t, uint32_t, Image::Format>;

static const DDSFormatInfo dds_format_info[DDS_MAX] = {
	{ "DXT1/BC1", true, 4, 8, Image::FORMAT_DXT1 },
	{ "DXT2/DXT3/BC2", true, 4, 16, Image::FORMAT_DXT3 },
	{ "DXT4/DXT5/BC3", true, 4, 16, Image::FORMAT_DXT5 },
	{ "ATI1/BC4", true, 4, 8, Image::FORMAT_RGTC_R },
	{ "ATI2/A2XY/BC5", true, 4, 16, Image::FORMAT_RGTC_RG },
	{ "BC6UF", true, 4, 16, Image::FORMAT_BPTC_RGBFU },
	{ "BC6SF", true, 4, 16, Image::FORMAT_BPTC_RGBF },
	{ "BC7", true, 4, 16, Image::FORMAT_BPTC_RGBA },
	{ "R16", false, 1, 2, Image::FORMAT_R16 },
	{ "RG16", false, 1, 4, Image::FORMAT_RG16 },
	{ "RGBA16", false, 1, 8, Image::FORMAT_RGBA16 },
	{ "R16I", false, 1, 2, Image::FORMAT_R16I },
	{ "RG16I", false, 1, 4, Image::FORMAT_RG16I },
	{ "RGBA16I", false, 1, 8, Image::FORMAT_RGBA16I },
	{ "R16F", false, 1, 2, Image::FORMAT_RH },
	{ "RG16F", false, 1, 4, Image::FORMAT_RGH },
	{ "RGBA16F", false, 1, 8, Image::FORMAT_RGBAH },
	{ "R32F", false, 1, 4, Image::FORMAT_RF },
	{ "RG32F", false, 1, 8, Image::FORMAT_RGF },
	{ "RGB32F", false, 1, 12, Image::FORMAT_RGBF },
	{ "RGBA32F", false, 1, 16, Image::FORMAT_RGBAF },
	{ "RGB9E5", false, 1, 4, Image::FORMAT_RGBE9995 },
	{ "RGB8", false, 1, 3, Image::FORMAT_RGB8 },
	{ "RGBA8", false, 1, 4, Image::FORMAT_RGBA8 },
	{ "RGBX8", false, 1, 4, Image::FORMAT_RGB8 },
	{ "BGR8", false, 1, 3, Image::FORMAT_RGB8 },
	{ "BGRA8", false, 1, 4, Image::FORMAT_RGBA8 },
	{ "BGRX8", false, 1, 4, Image::FORMAT_RGB8 },
	{ "BGR5A1", false, 1, 2, Image::FORMAT_RGBA8 },
	{ "BGR565", false, 1, 2, Image::FORMAT_RGB565 },
	{ "B2GR3", false, 1, 1, Image::FORMAT_RGB8 },
	{ "B2GR3A8", false, 1, 2, Image::FORMAT_RGBA8 },
	{ "BGR10A2", false, 1, 4, Image::FORMAT_RGBA8 },
	{ "RGB10A2", false, 1, 4, Image::FORMAT_RGBA8 },
	{ "BGRA4", false, 1, 2, Image::FORMAT_RGBA4444 },
	{ "GRAYSCALE", false, 1, 1, Image::FORMAT_L8 },
	{ "GRAYSCALE_ALPHA", false, 1, 2, Image::FORMAT_LA8 },
	{ "GRAYSCALE_ALPHA_4", false, 1, 1, Image::FORMAT_LA8 },
	{ "RG8", false, 1, 2, Image::FORMAT_RG8 },
	{ "R8", false, 1, 1, Image::FORMAT_R8 },
};

DDSFormat _dxgi_to_dds_format(uint32_t p_dxgi_format)
{
	switch (p_dxgi_format) {
	case DXGI_R32G32B32A32_FLOAT: {
		return DDS_RGBA32F;
	}
	case DXGI_R32G32B32_FLOAT: {
		return DDS_RGB32F;
	}
	case DXGI_R16G16B16A16_FLOAT: {
		return DDS_RGBA16F;
	}
	case DXGI_R16G16B16A16_UNORM: {
		return DDS_RGBA16;
	}
	case DXGI_R16G16B16A16_UINT: {
		return DDS_RGBA16I;
	}
	case DXGI_R32G32_FLOAT: {
		return DDS_RG32F;
	}
	case DXGI_R10G10B10A2_UNORM: {
		return DDS_RGB10A2;
	}
	case DXGI_R8G8B8A8_UNORM:
	case DXGI_R8G8B8A8_UNORM_SRGB: {
		return DDS_RGBA8;
	}
	case DXGI_R16G16_FLOAT: {
		return DDS_RG16F;
	}
	case DXGI_R16G16_UNORM: {
		return DDS_RG16;
	}
	case DXGI_R16G16_UINT: {
		return DDS_RG16I;
	}
	case DXGI_R32_FLOAT: {
		return DDS_R32F;
	}
	case DXGI_R8_UNORM: {
		return DDS_R8;
	}
	case DXGI_A8_UNORM: {
		return DDS_LUMINANCE;
	}
	case DXGI_R16_FLOAT: {
		return DDS_R16F;
	}
	case DXGI_R16_UNORM: {
		return DDS_R16;
	}
	case DXGI_R16_UINT: {
		return DDS_R16I;
	}
	case DXGI_R8G8_UNORM: {
		return DDS_RG8;
	}
	case DXGI_R9G9B9E5: {
		return DDS_RGB9E5;
	}
	case DXGI_BC1_UNORM:
	case DXGI_BC1_UNORM_SRGB: {
		return DDS_DXT1;
	}
	case DXGI_BC2_UNORM:
	case DXGI_BC2_UNORM_SRGB: {
		return DDS_DXT3;
	}
	case DXGI_BC3_UNORM:
	case DXGI_BC3_UNORM_SRGB: {
		return DDS_DXT5;
	}
	case DXGI_BC4_UNORM: {
		return DDS_ATI1;
	}
	case DXGI_BC5_UNORM: {
		return DDS_ATI2;
	}
	case DXGI_B5G6R5_UNORM: {
		return DDS_BGR565;
	}
	case DXGI_B5G5R5A1_UNORM: {
		return DDS_BGR5A1;
	}
	case DXGI_B8G8R8A8_UNORM: {
		return DDS_BGRA8;
	}
	case DXGI_BC6H_UF16: {
		return DDS_BC6U;
	}
	case DXGI_BC6H_SF16: {
		return DDS_BC6S;
	}
	case DXGI_BC7_UNORM:
	case DXGI_BC7_UNORM_SRGB: {
		return DDS_BC7;
	}
	case DXGI_B4G4R4A4_UNORM: {
		return DDS_BGRA4;
	}

	default: {
		return DDS_MAX;
	}
	}
}

static Ref<Image> _dds_load_layer(Ref<FileAccess> p_file, DDSFormat p_dds_format, uint32_t p_width,
	uint32_t p_height, uint32_t p_mipmaps, uint32_t p_pitch, uint32_t p_flags,
	Vector<uint8_t>& r_src_data)
{
	const DDSFormatInfo& info = dds_format_info[p_dds_format];

	uint32_t w = p_width;
	uint32_t h = p_height;

	if (std::get<1>(info)) {
		// BC compressed.
		w += w % std::get<2>(info);
		h += h % std::get<2>(info);
		if (w != p_width) {
			WARN_PRINT(vformat("%s: DDS width '%d' is not divisible by %d. This is not allowed as "
							   "per the DDS specification, attempting to load anyway.",
				p_file->get_path(), p_width, std::get<2>(info)));
		}
		if (h != p_height) {
			WARN_PRINT(vformat("%s: DDS height '%d' is not divisible by %d. This is not allowed as "
							   "per the DDS specification, attempting to load anyway.",
				p_file->get_path(), p_height, std::get<2>(info)));
		}

		uint32_t size = MAX(1u, (w + 3) / 4) * MAX(1u, (h + 3) / 4) * std::get<3>(info);

		if (p_flags & DDSD_LINEARSIZE) {
			ERR_FAIL_COND_V_MSG(size != p_pitch, Ref<Resource>(),
				"DDS header flags specify that a linear size of the top-level image is present, "
				"but the specified size does not match the expected value.");
		}
		else {
			ERR_FAIL_COND_V_MSG(p_pitch != 0, Ref<Resource>(),
				"DDS header flags specify that no linear size will given for the top-level image, "
				"but a non-zero linear size value is present in the header.");
		}

		for (uint32_t i = 1; i < p_mipmaps; i++) {
			w = MAX(1u, w >> 1);
			h = MAX(1u, h >> 1);

			uint32_t bsize = MAX(1u, (w + 3) / 4) * MAX(1u, (h + 3) / 4) * std::get<3>(info);
			size += bsize;
		}

		r_src_data.resize(size);
		uint8_t* wb = r_src_data.ptrw();
		p_file->get_buffer(wb, size);

	}
	else {
		// Generic uncompressed.
		uint32_t size = p_width * p_height * std::get<3>(info);

		for (uint32_t i = 1; i < p_mipmaps; i++) {
			w = MAX(1u, w >> 1);
			h = MAX(1u, h >> 1);
			size += w * h * std::get<3>(info);
		}

		// Calculate the space these formats will take up after decoding.
		switch (p_dds_format) {
		case DDS_BGR5A1:
		case DDS_B2GR3A8:
		case DDS_LUMINANCE_ALPHA_4:
			size = size * 2;
			break;

		case DDS_B2GR3:
			size = size * 3;
			break;

		default:
			break;
		}

		r_src_data.resize(size);
		uint8_t* wb = r_src_data.ptrw();
		p_file->get_buffer(wb, size);

		switch (p_dds_format) {
		case DDS_BGR5A1: {
			// To RGBA8.
			int colcount = size / 4;

			for (int i = colcount - 1; i >= 0; i--) {
				int src_ofs = i * 2;
				int dst_ofs = i * 4;

				uint8_t a = wb[src_ofs + 1] & 0x80;
				uint8_t b = wb[src_ofs] & 0x1F;
				uint8_t g = (wb[src_ofs] >> 5) | ((wb[src_ofs + 1] & 0x3) << 3);
				uint8_t r = (wb[src_ofs + 1] >> 2) & 0x1F;

				wb[dst_ofs + 0] = r << 3;
				wb[dst_ofs + 1] = g << 3;
				wb[dst_ofs + 2] = b << 3;
				wb[dst_ofs + 3] = a ? 255 : 0;
			}

		} break;
		case DDS_BGRA4: {
			// To RGBA4.
			for (uint32_t i = 0; i < size; i += 2) {
				uint8_t ar = wb[i + 0];
				uint8_t gb = wb[i + 1];

				wb[i + 0] = ((ar & 0x0F) << 4) | ((gb & 0xF0) >> 4);
				wb[i + 1] = ((ar & 0xF0) >> 4) | ((gb & 0x0F) << 4);
			}

		} break;
		case DDS_B2GR3: {
			// To RGB8.
			int colcount = size / 3;

			for (int i = colcount - 1; i >= 0; i--) {
				int src_ofs = i;
				int dst_ofs = i * 3;

				uint8_t b = (wb[src_ofs] & 0x3) << 6;
				uint8_t g = (wb[src_ofs] & 0x1C) << 3;
				uint8_t r = (wb[src_ofs] & 0xE0);

				wb[dst_ofs] = r;
				wb[dst_ofs + 1] = g;
				wb[dst_ofs + 2] = b;
			}

		} break;
		case DDS_B2GR3A8: {
			// To RGBA8.
			int colcount = size / 4;

			for (int i = colcount - 1; i >= 0; i--) {
				int src_ofs = i * 2;
				int dst_ofs = i * 4;

				uint8_t b = (wb[src_ofs] & 0x3) << 6;
				uint8_t g = (wb[src_ofs] & 0x1C) << 3;
				uint8_t r = (wb[src_ofs] & 0xE0);
				uint8_t a = wb[src_ofs + 1];

				wb[dst_ofs] = r;
				wb[dst_ofs + 1] = g;
				wb[dst_ofs + 2] = b;
				wb[dst_ofs + 3] = a;
			}

		} break;
		case DDS_RGB10A2: {
			// To RGBA8.
			int colcount = size / 4;

			for (int i = 0; i < colcount; i++) {
				int ofs = i * 4;

				uint32_t w32 = uint32_t(wb[ofs + 0]) | (uint32_t(wb[ofs + 1]) << 8) |
							   (uint32_t(wb[ofs + 2]) << 16) | (uint32_t(wb[ofs + 3]) << 24);

				// This method follows the 'standard' way of decoding 10-bit dds files,
				// which means the ones created with DirectXTex will be loaded incorrectly.
				uint8_t a = (w32 & 0xc0000000) >> 24;
				uint8_t r = (w32 & 0x3ff) >> 2;
				uint8_t g = (w32 & 0xffc00) >> 12;
				uint8_t b = (w32 & 0x3ff00000) >> 22;

				wb[ofs + 0] = r;
				wb[ofs + 1] = g;
				wb[ofs + 2] = b;
				wb[ofs + 3] = a == 0xc0 ? 255 : a; // 0xc0 should be opaque.
			}

		} break;
		case DDS_BGR10A2: {
			// To RGBA8.
			int colcount = size / 4;

			for (int i = 0; i < colcount; i++) {
				int ofs = i * 4;

				uint32_t w32 = uint32_t(wb[ofs + 0]) | (uint32_t(wb[ofs + 1]) << 8) |
							   (uint32_t(wb[ofs + 2]) << 16) | (uint32_t(wb[ofs + 3]) << 24);

				// This method follows the 'standard' way of decoding 10-bit dds files,
				// which means the ones created with DirectXTex will be loaded incorrectly.
				uint8_t a = (w32 & 0xc0000000) >> 24;
				uint8_t r = (w32 & 0x3ff00000) >> 22;
				uint8_t g = (w32 & 0xffc00) >> 12;
				uint8_t b = (w32 & 0x3ff) >> 2;

				wb[ofs + 0] = r;
				wb[ofs + 1] = g;
				wb[ofs + 2] = b;
				wb[ofs + 3] = a == 0xc0 ? 255 : a; // 0xc0 should be opaque.
			}

		} break;

		// Channel-swapped.
		case DDS_BGRA8: {
			// To RGBA8.
			int colcount = size / 4;

			for (int i = 0; i < colcount; i++) {
				SWAP(wb[i * 4 + 0], wb[i * 4 + 2]);
			}

		} break;
		case DDS_BGR8: {
			// To RGB8.
			int colcount = size / 3;

			for (int i = 0; i < colcount; i++) {
				SWAP(wb[i * 3 + 0], wb[i * 3 + 2]);
			}

		} break;

		case DDS_RGBX8: {
			// To RGB8.
			int colcount = size / 4;

			for (int i = 0; i < colcount; i++) {
				int src_ofs = i * 4;
				int dst_ofs = i * 3;

				wb[dst_ofs + 0] = wb[src_ofs + 0];
				wb[dst_ofs + 1] = wb[src_ofs + 1];
				wb[dst_ofs + 2] = wb[src_ofs + 2];
			}

			r_src_data.resize(size * 3 / 4);

		} break;
		case DDS_BGRX8: {
			// To RGB8.
			int colcount = size / 4;

			for (int i = 0; i < colcount; i++) {
				int src_ofs = i * 4;
				int dst_ofs = i * 3;

				wb[dst_ofs + 0] = wb[src_ofs + 2];
				wb[dst_ofs + 1] = wb[src_ofs + 1];
				wb[dst_ofs + 2] = wb[src_ofs + 0];
			}

			r_src_data.resize(size * 3 / 4);

		} break;

		// Grayscale.
		case DDS_LUMINANCE_ALPHA_4: {
			// To LA8.
			int colcount = size / 2;

			for (int i = colcount - 1; i >= 0; i--) {
				int src_ofs = i;
				int dst_ofs = i * 2;

				uint8_t l = wb[src_ofs] & 0x0F;
				uint8_t a = wb[src_ofs] & 0xF0;

				wb[dst_ofs] = (l << 4) | l;
				wb[dst_ofs + 1] = a | (a >> 4);
			}

		} break;

		default: {
		}
		}
	}

	return memnew(Image(p_width, p_height, p_mipmaps > 1, std::get<4>(info), r_src_data));
}

static Vector<Ref<Image>> _dds_load_images(Ref<FileAccess> p_f, DDSFormat p_dds_format,
	uint32_t p_width, uint32_t p_height, uint32_t p_mipmaps, uint32_t p_pitch, uint32_t p_flags,
	uint32_t p_layer_count)
{
	Vector<uint8_t> src_data;
	Vector<Ref<Image>> images;
	images.resize(p_layer_count);

	for (uint32_t i = 0; i < p_layer_count; i++) {
		images.write[i] = _dds_load_layer(
			p_f, p_dds_format, p_width, p_height, p_mipmaps, p_pitch, p_flags, src_data);
		ERR_FAIL_COND_V(images.write[i].is_null(), Vector<Ref<Image>>());
	}

	return images;
}

static Ref<Resource> _dds_create_texture(const Vector<Ref<Image>>& p_images, uint32_t p_dds_type,
	uint32_t p_width, uint32_t p_height, uint32_t p_layer_count, uint32_t p_mipmaps, Error* r_error)
{
	ERR_FAIL_COND_V(p_images.is_empty(), Ref<Resource>());

	if ((p_dds_type & DDST_TYPE_MASK) == DDST_2D) {
		if (p_dds_type & DDST_ARRAY) {
			Ref<ImageTextureLayered> texture =
				memnew(ImageTextureLayered(TextureLayered::LAYERED_TYPE_2D_ARRAY));
			texture->create_from_images(p_images);

			if (r_error) {
				*r_error = OK;
			}

			return texture;

		}
		else {
			if (r_error) {
				*r_error = OK;
			}

			return ImageTexture::create_from_image(p_images[0]);
		}

	}
	else if ((p_dds_type & DDST_TYPE_MASK) == DDST_CUBEMAP) {
		ERR_FAIL_COND_V(p_layer_count % 6 != 0, Ref<Resource>());

		if (p_dds_type & DDST_ARRAY) {
			Ref<ImageTextureLayered> texture =
				memnew(ImageTextureLayered(TextureLayered::LAYERED_TYPE_CUBEMAP_ARRAY));
			texture->create_from_images(p_images);

			if (r_error) {
				*r_error = OK;
			}

			return texture;

		}
		else {
			Ref<ImageTextureLayered> texture =
				memnew(ImageTextureLayered(TextureLayered::LAYERED_TYPE_CUBEMAP));
			texture->create_from_images(p_images);

			if (r_error) {
				*r_error = OK;
			}

			return texture;
		}

	}
	else if ((p_dds_type & DDST_TYPE_MASK) == DDST_3D) {
		Ref<ImageTexture3D> texture;
		texture.instantiate();
		texture->create(
			p_images[0]->get_format(), p_width, p_height, p_layer_count, p_mipmaps > 1, p_images);

		if (r_error) {
			*r_error = OK;
		}

		return texture;
	}

	return Ref<Resource>();
}

static Ref<Resource> _dds_create_texture_from_images(const Vector<Ref<Image>>& p_images,
	DDSFormat p_dds_format, uint32_t p_width, uint32_t p_height, uint32_t p_mipmaps,
	uint32_t p_pitch, uint32_t p_flags, uint32_t p_layer_count, uint32_t p_dds_type, Error* r_error)
{
	return _dds_create_texture(
		p_images, p_dds_type, p_width, p_height, p_layer_count, p_mipmaps, r_error);
}

static Vector<Ref<Image>> _dds_load_images_from_buffer(Ref<FileAccess> p_f, DDSFormat& r_dds_format,
	uint32_t& r_width, uint32_t& r_height, uint32_t& r_mipmaps, uint32_t& r_pitch,
	uint32_t& r_flags, uint32_t& r_layer_count, uint32_t& r_dds_type, const String& p_path = "")
{
	ERR_FAIL_COND_V_MSG(p_f.is_null(), Vector<Ref<Image>>(), vformat("Empty DDS texture file."));
	ERR_FAIL_COND_V_MSG(
		!p_f->get_length(), Vector<Ref<Image>>(), vformat("Empty DDS texture file."));

	uint32_t magic = p_f->get_32();
	uint32_t hsize = p_f->get_32();
	r_flags = p_f->get_32();
	r_height = p_f->get_32();
	r_width = p_f->get_32();
	r_pitch = p_f->get_32();
	uint32_t depth = p_f->get_32();
	r_mipmaps = p_f->get_32();

	// Skip reserved.
	for (int i = 0; i < 11; i++) {
		p_f->get_32();
	}

	// Validate.
	// We don't check DDSD_CAPS or DDSD_PIXELFORMAT, as they're mandatory when writing,
	// but non-mandatory when reading (as some writers don't set them).
	if (magic != DDS_MAGIC || hsize != 124) {
		ERR_FAIL_V_MSG(
			Vector<Ref<Image>>(), vformat("Invalid or unsupported DDS texture file '%s'.", p_path));
	}

	/* uint32_t format_size = */ p_f->get_32();
	uint32_t format_flags = p_f->get_32();
	uint32_t format_fourcc = p_f->get_32();
	uint32_t format_rgb_bits = p_f->get_32();
	uint32_t format_red_mask = p_f->get_32();
	uint32_t format_green_mask = p_f->get_32();
	uint32_t format_blue_mask = p_f->get_32();
	uint32_t format_alpha_mask = p_f->get_32();

	/* uint32_t caps_1 = */ p_f->get_32();
	uint32_t caps_2 = p_f->get_32();
	/* uint32_t caps_3 = */ p_f->get_32();
	/* uint32_t caps_4 = */ p_f->get_32();

	// Skip reserved.
	p_f->get_32();

	if (p_f->get_position() < 128) {
		p_f->seek(128);
	}

	r_layer_count = 1;
	r_dds_type = DDST_2D;

	if (caps_2 & DDSC2_CUBEMAP) {
		r_dds_type = DDST_CUBEMAP;
		r_layer_count *= 6;

	}
	else if (caps_2 & DDSC2_VOLUME) {
		r_dds_type = DDST_3D;
		r_layer_count = depth;
	}

	r_dds_format = DDS_MAX;

	if (format_flags & DDPF_FOURCC) {
		// FourCC formats.
		switch (format_fourcc) {
		case DDFCC_DXT1: {
			r_dds_format = DDS_DXT1;
		} break;
		case DDFCC_DXT2:
		case DDFCC_DXT3: {
			r_dds_format = DDS_DXT3;
		} break;
		case DDFCC_DXT4:
		case DDFCC_DXT5: {
			r_dds_format = DDS_DXT5;
		} break;
		case DDFCC_ATI1:
		case DDFCC_BC4U: {
			r_dds_format = DDS_ATI1;
		} break;
		case DDFCC_ATI2:
		case DDFCC_BC5U:
		case DDFCC_A2XY: {
			r_dds_format = DDS_ATI2;
		} break;
		case DDFCC_RGBA16: {
			r_dds_format = DDS_RGBA16;
		} break;
		case DDFCC_R16F: {
			r_dds_format = DDS_R16F;
		} break;
		case DDFCC_RG16F: {
			r_dds_format = DDS_RG16F;
		} break;
		case DDFCC_RGBA16F: {
			r_dds_format = DDS_RGBA16F;
		} break;
		case DDFCC_R32F: {
			r_dds_format = DDS_R32F;
		} break;
		case DDFCC_RG32F: {
			r_dds_format = DDS_RG32F;
		} break;
		case DDFCC_RGBA32F: {
			r_dds_format = DDS_RGBA32F;
		} break;
		case DDFCC_DX10: {
			uint32_t dxgi_format = p_f->get_32();
			uint32_t dimension = p_f->get_32();
			/* uint32_t misc_flags_1 = */ p_f->get_32();
			uint32_t array_size = p_f->get_32();
			/* uint32_t misc_flags_2 = */ p_f->get_32();

			if (dimension == DX10D_3D) {
				r_dds_type = DDST_3D;
				r_layer_count = depth;
			}

			if (array_size > 1) {
				r_layer_count *= array_size;
				r_dds_type |= DDST_ARRAY;
			}

			r_dds_format = _dxgi_to_dds_format(dxgi_format);
		} break;

		default: {
			ERR_FAIL_V_MSG(Vector<Ref<Image>>(),
				vformat("Unrecognized or unsupported FourCC in DDS '%s'.", p_path));
		}
		}

	}
	else if (format_flags & DDPF_RGB) {
		// Channel-bitmasked formats.
		if (format_flags & DDPF_ALPHAPIXELS) {
			// With alpha.
			if (format_rgb_bits == 32 && format_red_mask == 0xff0000 &&
				format_green_mask == 0xff00 && format_blue_mask == 0xff &&
				format_alpha_mask == 0xff000000) {
				r_dds_format = DDS_BGRA8;
			}
			else if (format_rgb_bits == 32 && format_red_mask == 0xff &&
					   format_green_mask == 0xff00 && format_blue_mask == 0xff0000 &&
					   format_alpha_mask == 0xff000000) {
				r_dds_format = DDS_RGBA8;
			}
			else if (format_rgb_bits == 16 && format_red_mask == 0x00007c00 &&
					   format_green_mask == 0x000003e0 && format_blue_mask == 0x0000001f &&
					   format_alpha_mask == 0x00008000) {
				r_dds_format = DDS_BGR5A1;
			}
			else if (format_rgb_bits == 32 && format_red_mask == 0x3ff00000 &&
					   format_green_mask == 0xffc00 && format_blue_mask == 0x3ff &&
					   format_alpha_mask == 0xc0000000) {
				r_dds_format = DDS_BGR10A2;
			}
			else if (format_rgb_bits == 32 && format_red_mask == 0x3ff &&
					   format_green_mask == 0xffc00 && format_blue_mask == 0x3ff00000 &&
					   format_alpha_mask == 0xc0000000) {
				r_dds_format = DDS_RGB10A2;
			}
			else if (format_rgb_bits == 16 && format_red_mask == 0xf00 &&
					   format_green_mask == 0xf0 && format_blue_mask == 0xf &&
					   format_alpha_mask == 0xf000) {
				r_dds_format = DDS_BGRA4;
			}
			else if (format_rgb_bits == 16 && format_red_mask == 0xe0 &&
					   format_green_mask == 0x1c && format_blue_mask == 0x3 &&
					   format_alpha_mask == 0xff00) {
				r_dds_format = DDS_B2GR3A8;
			}

		}
		else {
			// Without alpha.
			if (format_rgb_bits == 24 && format_red_mask == 0xff0000 &&
				format_green_mask == 0xff00 && format_blue_mask == 0xff) {
				r_dds_format = DDS_BGR8;
			}
			else if (format_rgb_bits == 24 && format_red_mask == 0xff &&
					   format_green_mask == 0xff00 && format_blue_mask == 0xff0000) {
				r_dds_format = DDS_RGB8;
			}
			else if (format_rgb_bits == 16 && format_red_mask == 0x0000f800 &&
					   format_green_mask == 0x000007e0 && format_blue_mask == 0x0000001f) {
				r_dds_format = DDS_BGR565;
			}
			else if (format_rgb_bits == 8 && format_red_mask == 0xe0 &&
					   format_green_mask == 0x1c && format_blue_mask == 0x3) {
				r_dds_format = DDS_B2GR3;
			}
			else if (format_rgb_bits == 32 && format_red_mask == 0xff0000 &&
					   format_green_mask == 0xff00 && format_blue_mask == 0xff) {
				r_dds_format = DDS_BGRX8;
			}
			else if (format_rgb_bits == 32 && format_red_mask == 0xff &&
					   format_green_mask == 0xff00 && format_blue_mask == 0xff0000) {
				r_dds_format = DDS_RGBX8;
			}
			else if (format_rgb_bits == 8 && format_red_mask == 0xff && format_green_mask == 0 &&
					   format_blue_mask == 0) {
				r_dds_format = DDS_R8;
			}
			else if (format_rgb_bits == 16 && format_red_mask == 0xff &&
					   format_green_mask == 0xff00 && format_blue_mask == 0) {
				r_dds_format = DDS_RG8;
			}
		}

		if (format_rgb_bits == 32 && format_red_mask == 0xffff && format_green_mask == 0xffff0000) {
			r_dds_format = DDS_RG16;
		}

	}
	else {
		// Other formats.
		if (format_flags & DDPF_ALPHAONLY && format_rgb_bits == 8 && format_alpha_mask == 0xff) {
			// Alpha only.
			r_dds_format = DDS_LUMINANCE;
		}
	}

	// Depending on the writer, luminance formats may or may not have the DDPF_RGB or DDPF_LUMINANCE
	// flags defined, so we check for these formats after everything else failed.
	if (r_dds_format == DDS_MAX) {
		if (format_flags & DDPF_ALPHAPIXELS) {
			// With alpha.
			if (format_rgb_bits == 16 && format_red_mask == 0xff && format_alpha_mask == 0xff00) {
				r_dds_format = DDS_LUMINANCE_ALPHA;
			}
			else if (format_rgb_bits == 8 && format_red_mask == 0xf &&
					   format_alpha_mask == 0xf0) {
				r_dds_format = DDS_LUMINANCE_ALPHA_4;
			}

		}
		else {
			// Without alpha.
			if (format_rgb_bits == 8 && format_red_mask == 0xff) {
				r_dds_format = DDS_LUMINANCE;
			}
			else if (format_rgb_bits == 16 && format_red_mask == 0xffff) {
				r_dds_format = DDS_R16;
			}
		}
	}

	// No format detected, error.
	if (r_dds_format == DDS_MAX) {
		ERR_FAIL_V_MSG(Vector<Ref<Image>>(),
			vformat("Unrecognized or unsupported color layout in DDS '%s'.", p_path));
	}

	if (!(r_flags & DDSD_MIPMAPCOUNT)) {
		r_mipmaps = 1;
	}

	return _dds_load_images(
		p_f, r_dds_format, r_width, r_height, r_mipmaps, r_pitch, r_flags, r_layer_count);
}

static Ref<Resource> _dds_load_from_buffer(
	Ref<FileAccess> p_f, Error* r_error, const String& p_path = "")
{
	if (r_error) {
		*r_error = ERR_FILE_CORRUPT;
	}

	DDSFormat dds_format;
	uint32_t width = 0, height = 0, mipmaps = 0, pitch = 0, flags = 0, layer_count = 0,
			 dds_type = 0;

	Vector<Ref<Image>> images = _dds_load_images_from_buffer(
		p_f, dds_format, width, height, mipmaps, pitch, flags, layer_count, dds_type, p_path);
	return _dds_create_texture_from_images(
		images, dds_format, width, height, mipmaps, pitch, flags, layer_count, dds_type, r_error);
}

static Ref<Resource> _dds_load_from_file(const String& p_path, Error* r_error)
{
	if (r_error) {
		*r_error = ERR_CANT_OPEN;
	}

	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ, &err);
	if (f.is_null()) {
		return Ref<Resource>();
	}

	return _dds_load_from_buffer(f, r_error, p_path);
}

static Ref<Resource> _dds_res_load(const String& p_path, const String& p_original_path,
	Error* r_error, bool p_use_sub_threads, float* r_progress, ResourceFormatLoader::CacheMode p_cache_mode)
{
	return _dds_load_from_file(p_path, r_error);
}
static bool _dds_res_handles_type(const String& p_type) { return true; }
static String _dds_res_get_type(const String& p_path) { return p_path.has_extension("dds") ? "Texture" : ""; }
static const char* const _dds_res_exts[] = { "dds", nullptr };

Ref<Image> load_mem_dds(const uint8_t* p_dds, int p_size)
{
	ERR_FAIL_NULL_V(p_dds, Ref<Image>());
	ERR_FAIL_COND_V(!p_size, Ref<Image>());
	Ref<FileAccessMemory> memfile;
	memfile.instantiate();
	Error open_memfile_error = memfile->open_custom(p_dds, p_size);
	ERR_FAIL_COND_V_MSG(
		open_memfile_error, Ref<Image>(), "Could not create memfile for DDS image buffer.");

	DDSFormat dds_format;
	uint32_t width, height, mipmaps, pitch, flags, layer_count, dds_type;

	Vector<Ref<Image>> images = _dds_load_images_from_buffer(
		memfile, dds_format, width, height, mipmaps, pitch, flags, layer_count, dds_type);
	ERR_FAIL_COND_V_MSG(images.is_empty(), Ref<Image>(), "Failed to load DDS image.");

	return images[0];
}

Error save_dds(const String &p_path, const Ref<Image> &p_img) {
	Vector<uint8_t> buffer = save_dds_buffer(p_img);

	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE);
	if (file.is_null()) {
		return ERR_CANT_CREATE;
	}

	file->store_buffer(buffer.ptr(), buffer.size());

	return OK;
}

enum DDSFormatType {
	DDFT_BITMASK,
	DDFT_FOURCC,
	DDFT_DXGI,
};

DDSFormatType _dds_format_get_type(DDSFormat p_format) {
	switch (p_format) {
		case DDS_DXT1:
		case DDS_DXT3:
		case DDS_DXT5:
		case DDS_ATI1:
		case DDS_ATI2:
		case DDS_R16F:
		case DDS_RG16F:
		case DDS_RGBA16F:
		case DDS_R32F:
		case DDS_RG32F:
		case DDS_RGBA32F:
		case DDS_RGBA16:
			return DDFT_FOURCC;

		case DDS_BC6S:
		case DDS_BC6U:
		case DDS_BC7:
		case DDS_RGB9E5:
		case DDS_RGB32F:
		case DDS_R16I:
		case DDS_RG16I:
		case DDS_RGBA16I:
			return DDFT_DXGI;

		default:
			return DDFT_BITMASK;
	}
}

DDSFormat _image_format_to_dds_format(Image::Format p_image_format) {
	switch (p_image_format) {
		case Image::FORMAT_RGBAF: {
			return DDS_RGBA32F;
		}
		case Image::FORMAT_RGBF: {
			return DDS_RGB32F;
		}
		case Image::FORMAT_RGBAH: {
			return DDS_RGBA16F;
		}
		case Image::FORMAT_RGF: {
			return DDS_RG32F;
		}
		case Image::FORMAT_RGBA8: {
			return DDS_RGBA8;
		}
		case Image::FORMAT_RGH: {
			return DDS_RG16F;
		}
		case Image::FORMAT_RF: {
			return DDS_R32F;
		}
		case Image::FORMAT_L8:
		case Image::FORMAT_R8: {
			return DDS_LUMINANCE;
		}
		case Image::FORMAT_RH: {
			return DDS_R16F;
		}
		case Image::FORMAT_LA8:
		case Image::FORMAT_RG8: {
			return DDS_LUMINANCE_ALPHA;
		}
		case Image::FORMAT_RGBA4444: {
			return DDS_BGRA4;
		}
		case Image::FORMAT_RGB565: {
			return DDS_BGR565;
		}
		case Image::FORMAT_RGBE9995: {
			return DDS_RGB9E5;
		}
		case Image::FORMAT_DXT1: {
			return DDS_DXT1;
		}
		case Image::FORMAT_DXT3: {
			return DDS_DXT3;
		}
		case Image::FORMAT_DXT5: {
			return DDS_DXT5;
		}
		case Image::FORMAT_RGTC_R: {
			return DDS_ATI1;
		}
		case Image::FORMAT_RGTC_RG: {
			return DDS_ATI2;
		}
		case Image::FORMAT_RGB8: {
			return DDS_RGB8;
		}
		case Image::FORMAT_BPTC_RGBFU: {
			return DDS_BC6U;
		}
		case Image::FORMAT_BPTC_RGBF: {
			return DDS_BC6S;
		}
		case Image::FORMAT_BPTC_RGBA: {
			return DDS_BC7;
		}
		case Image::FORMAT_R16: {
			return DDS_R16;
		}
		case Image::FORMAT_RG16: {
			return DDS_RG16;
		}
		case Image::FORMAT_RGBA16: {
			return DDS_RGBA16;
		}
		case Image::FORMAT_R16I: {
			return DDS_R16I;
		}
		case Image::FORMAT_RG16I: {
			return DDS_RG16I;
		}
		case Image::FORMAT_RGBA16I: {
			return DDS_RGBA16I;
		}
		default: {
			return DDS_MAX;
		}
	}
}

uint32_t _image_format_to_fourcc_format(Image::Format p_format) {
	switch (p_format) {
		case Image::FORMAT_DXT1:
			return DDFCC_DXT1;
		case Image::FORMAT_DXT3:
			return DDFCC_DXT3;
		case Image::FORMAT_DXT5:
			return DDFCC_DXT5;
		case Image::FORMAT_RGTC_R:
			return DDFCC_ATI1;
		case Image::FORMAT_RGTC_RG:
			return DDFCC_ATI2;
		case Image::FORMAT_RF:
			return DDFCC_R32F;
		case Image::FORMAT_RGF:
			return DDFCC_RG32F;
		case Image::FORMAT_RGBAF:
			return DDFCC_RGBA32F;
		case Image::FORMAT_RH:
			return DDFCC_R16F;
		case Image::FORMAT_RGH:
			return DDFCC_RG16F;
		case Image::FORMAT_RGBAH:
			return DDFCC_RGBA16F;
		case Image::FORMAT_RGBA16:
			return DDFCC_RGBA16;

		default:
			return 0;
	}
}

uint32_t _image_format_to_dxgi_format(Image::Format p_format) {
	switch (p_format) {
		case Image::FORMAT_DXT1:
			return DXGI_BC1_UNORM;
		case Image::FORMAT_DXT3:
			return DXGI_BC2_UNORM;
		case Image::FORMAT_DXT5:
			return DXGI_BC3_UNORM;
		case Image::FORMAT_RGTC_R:
			return DXGI_BC4_UNORM;
		case Image::FORMAT_RGTC_RG:
			return DXGI_BC5_UNORM;
		case Image::FORMAT_BPTC_RGBFU:
			return DXGI_BC6H_UF16;
		case Image::FORMAT_BPTC_RGBF:
			return DXGI_BC6H_SF16;
		case Image::FORMAT_BPTC_RGBA:
			return DXGI_BC7_UNORM;
		case Image::FORMAT_RF:
			return DXGI_R32_FLOAT;
		case Image::FORMAT_RGF:
			return DXGI_R32G32_FLOAT;
		case Image::FORMAT_RGBF:
			return DXGI_R32G32B32_FLOAT;
		case Image::FORMAT_RGBAF:
			return DXGI_R32G32B32A32_FLOAT;
		case Image::FORMAT_RH:
			return DXGI_R16_FLOAT;
		case Image::FORMAT_RGH:
			return DXGI_R16G16_FLOAT;
		case Image::FORMAT_RGBAH:
			return DXGI_R16G16B16A16_FLOAT;
		case Image::FORMAT_RGBE9995:
			return DXGI_R9G9B9E5;
		case Image::FORMAT_R16:
			return DXGI_R16_UNORM;
		case Image::FORMAT_RG16:
			return DXGI_R16G16_UNORM;
		case Image::FORMAT_RGBA16:
			return DXGI_R16G16B16A16_UNORM;
		case Image::FORMAT_R16I:
			return DXGI_R16_UINT;
		case Image::FORMAT_RG16I:
			return DXGI_R16G16_UINT;
		case Image::FORMAT_RGBA16I:
			return DXGI_R16G16B16A16_UINT;

		default:
			return 0;
	}
}

void _get_dds_pixel_bitmask(Image::Format p_format, uint32_t &r_bit_count, uint32_t &r_red_mask, uint32_t &r_green_mask, uint32_t &r_blue_mask, uint32_t &r_alpha_mask) {
	switch (p_format) {
		case Image::FORMAT_R8:
		case Image::FORMAT_L8: {
			r_bit_count = 8;
			r_red_mask = 0xff;
			r_green_mask = 0;
			r_blue_mask = 0;
			r_alpha_mask = 0;
		} break;
		case Image::FORMAT_RG8:
		case Image::FORMAT_LA8: {
			r_bit_count = 16;
			r_red_mask = 0xff;
			r_green_mask = 0;
			r_blue_mask = 0;
			r_alpha_mask = 0xff00;
		} break;
		case Image::FORMAT_RGB8: {
			// BGR8
			r_bit_count = 24;
			r_red_mask = 0xff0000;
			r_green_mask = 0xff00;
			r_blue_mask = 0xff;
			r_alpha_mask = 0;
		} break;
		case Image::FORMAT_RGBA8: {
			r_bit_count = 32;
			r_red_mask = 0xff;
			r_green_mask = 0xff00;
			r_blue_mask = 0xff0000;
			r_alpha_mask = 0xff000000;
		} break;
		case Image::FORMAT_RGBA4444: {
			// BGRA4444
			r_bit_count = 16;
			r_red_mask = 0xf00;
			r_green_mask = 0xf0;
			r_blue_mask = 0xf;
			r_alpha_mask = 0xf000;
		} break;
		case Image::FORMAT_RGB565: {
			// BGR565
			r_bit_count = 16;
			r_red_mask = 0xf800;
			r_green_mask = 0x7e0;
			r_blue_mask = 0x1f;
			r_alpha_mask = 0;
		} break;
		case Image::FORMAT_R16: {
			r_bit_count = 16;
			r_red_mask = 0xffff;
			r_green_mask = 0;
			r_blue_mask = 0;
			r_alpha_mask = 0;
		} break;
		case Image::FORMAT_RG16: {
			r_bit_count = 32;
			r_red_mask = 0xffff;
			r_green_mask = 0xffff0000;
			r_blue_mask = 0;
			r_alpha_mask = 0;
		} break;

		default: {
			r_bit_count = 0;
			r_red_mask = 0;
			r_green_mask = 0;
			r_blue_mask = 0;
			r_alpha_mask = 0;
		} break;
	}
}

Vector<uint8_t> save_dds_buffer(const Ref<Image> &p_img) {
	Ref<StreamPeerBuffer> stream_buffer;
	stream_buffer.instantiate();

	Ref<Image> image = p_img;

	stream_buffer->put_u32(DDS_MAGIC);
	stream_buffer->put_u32(DDS_HEADER_SIZE);

	uint32_t flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT | DDSD_PITCH | DDSD_LINEARSIZE;

	if (image->has_mipmaps()) {
		flags |= DDSD_MIPMAPCOUNT;
	}

	stream_buffer->put_u32(flags);

	uint32_t height = image->get_height();
	stream_buffer->put_u32(height);

	uint32_t width = image->get_width();
	stream_buffer->put_u32(width);

	DDSFormat dds_format = _image_format_to_dds_format(image->get_format());
	ERR_FAIL_COND_V_MSG(dds_format == DDS_MAX, Vector<uint8_t>(), vformat("DDS: Cannot save image with format %s.", Image::get_format_name(image->get_format())));

	const DDSFormatInfo &info = dds_format_info[dds_format];

	uint32_t depth = 1; // Default depth for 2D textures

	uint32_t pitch;
	if (std::get<1>(info)) {
		pitch = ((MAX(std::get<2>(info), width) + std::get<2>(info) - 1) / std::get<2>(info)) * ((MAX(std::get<2>(info), height) + std::get<2>(info) - 1) / std::get<2>(info)) * std::get<3>(info);
	} else {
		pitch = width * std::get<3>(info);
	}

	stream_buffer->put_u32(pitch);
	stream_buffer->put_u32(depth);

	uint32_t mipmaps = image->get_mipmap_count() + 1;
	stream_buffer->put_u32(mipmaps);

	uint32_t reserved = 0;
	for (int i = 0; i < 11; i++) {
		stream_buffer->put_u32(reserved);
	}

	stream_buffer->put_u32(DDS_PIXELFORMAT_SIZE);

	uint32_t pf_flags = 0;

	DDSFormatType format_type = _dds_format_get_type(dds_format);

	if (format_type == DDFT_BITMASK) {
		pf_flags = DDPF_RGB;

		if (image->get_format() == Image::FORMAT_LA8 || image->get_format() == Image::FORMAT_RG8 || image->get_format() == Image::FORMAT_RGBA8 || image->get_format() == Image::FORMAT_RGBA4444) {
			pf_flags |= DDPF_ALPHAPIXELS;
		}
	} else {
		pf_flags = DDPF_FOURCC;
	}

	stream_buffer->put_u32(pf_flags);

	bool needs_pixeldata_swap = false;

	if (format_type == DDFT_BITMASK) {
		// Uncompressed bitmasked.
		stream_buffer->put_u32(0); // FourCC

		uint32_t bit_count, r_mask, g_mask, b_mask, a_mask;
		_get_dds_pixel_bitmask(image->get_format(), bit_count, r_mask, g_mask, b_mask, a_mask);

		stream_buffer->put_u32(bit_count);
		stream_buffer->put_u32(r_mask);
		stream_buffer->put_u32(g_mask);
		stream_buffer->put_u32(b_mask);
		stream_buffer->put_u32(a_mask);

		if (image->get_format() == Image::FORMAT_RGBA4444 || image->get_format() == Image::FORMAT_RGB8) {
			needs_pixeldata_swap = true;
		}
	} else if (format_type == DDFT_FOURCC) {
		// FourCC.
		uint32_t fourcc = _image_format_to_fourcc_format(image->get_format());
		stream_buffer->put_u32(fourcc);

		stream_buffer->put_u32(0); // Bit count
		stream_buffer->put_u32(0); // R Bitmask
		stream_buffer->put_u32(0); // G Bitmask
		stream_buffer->put_u32(0); // B Bitmask
		stream_buffer->put_u32(0); // A Bitmask
	} else {
		// DXGI format and DX10 header.
		stream_buffer->put_u32(DDFCC_DX10);

		stream_buffer->put_u32(0); // Bit count
		stream_buffer->put_u32(0); // R Bitmask
		stream_buffer->put_u32(0); // G Bitmask
		stream_buffer->put_u32(0); // B Bitmask
		stream_buffer->put_u32(0); // A Bitmask
	}

	uint32_t caps1 = std::get<1>(info) ? DDSD_LINEARSIZE : DDSD_PITCH;
	stream_buffer->put_u32(caps1);

	stream_buffer->put_u32(0); // Caps2
	stream_buffer->put_u32(0); // Caps3
	stream_buffer->put_u32(0); // Caps4
	stream_buffer->put_u32(0); // Reserved 2

	if (format_type == DDFT_DXGI) {
		// DX10 header.
		uint32_t dxgi_format = _image_format_to_dxgi_format(image->get_format());
		stream_buffer->put_u32(dxgi_format);
		stream_buffer->put_u32(DX10D_2D);
		stream_buffer->put_u32(0); // Misc flags 1
		stream_buffer->put_u32(1); // Array size
		stream_buffer->put_u32(0); // Misc flags 2
	}

	for (uint32_t mip_i = 0; mip_i < mipmaps; mip_i++) {
		uint32_t mip_width = MAX(1u, width >> mip_i);
		uint32_t mip_height = MAX(1u, height >> mip_i);

		uint32_t expected_size = 0;
		if (std::get<1>(info)) {
			uint32_t blocks_x = (mip_width + std::get<2>(info) - 1) / std::get<2>(info);
			uint32_t blocks_y = (mip_height + std::get<2>(info) - 1) / std::get<2>(info);
			expected_size = blocks_x * blocks_y * std::get<3>(info);
		} else {
			expected_size = mip_width * mip_height * std::get<3>(info);
		}

		if (needs_pixeldata_swap) {
			// The image's channels need to be swapped.
			Ref<Image> mip_image = image->get_image_from_mipmap(mip_i);
			Vector<uint8_t> data = mip_image->get_data();

			ERR_FAIL_COND_V_MSG(data.size() != expected_size, Vector<uint8_t>(),
					"Image data size mismatch for mipmap level " + itos(mip_i) +
							". Expected size: " + itos(expected_size) + ", actual size: " + itos(data.size()) + ".");

			if (mip_image->get_format() == Image::FORMAT_RGBA4444) {
				// RGBA4 to BGRA4
				const int64_t data_size = data.size();
				uint8_t *wb = data.ptrw();

				for (int64_t data_i = 0; data_i < data_size; data_i += 2) {
					uint8_t ar = wb[data_i + 0];
					uint8_t gb = wb[data_i + 1];

					wb[data_i + 1] = ((ar & 0x0F) << 4) | ((gb & 0xF0) >> 4);
					wb[data_i + 0] = ((ar & 0xF0) >> 4) | ((gb & 0x0F) << 4);
				}
			} else if (mip_image->get_format() == Image::FORMAT_RGB8) {
				// RGB8 to BGR8
				const int64_t data_size = data.size();
				uint8_t *wb = data.ptrw();

				for (int64_t data_i = 0; data_i < data_size; data_i += 3) {
					SWAP(wb[data_i], wb[data_i + 2]);
				}
			}

			stream_buffer->put_data(data.ptr(), data.size());
		} else {
			int64_t ofs, size;

			image->get_mipmap_offset_and_size(mip_i, ofs, size);

			ERR_FAIL_COND_V_MSG(size != expected_size, Vector<uint8_t>(),
					"Image data size mismatch for mipmap level " + itos(mip_i) +
							". Expected size: " + itos(expected_size) + ", actual size: " + itos(size) + ".");

			stream_buffer->put_data(image->ptr() + ofs, size);
		}
	}

	return stream_buffer->get_data_array();
}

static Ref<ResourceFormatLoader> resource_loader_dds;

void initialize_dds_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::save_dds_func = save_dds;
	Image::save_dds_buffer_func = save_dds_buffer;

	Image::_dds_mem_loader_func = load_mem_dds;
	resource_loader_dds = Ref<ResourceFormatLoader>(memnew(ResourceFormatLoader(_dds_res_load, _dds_res_exts, _dds_res_handles_type, _dds_res_get_type)));
	ResourceLoader::add_resource_format_loader(resource_loader_dds);
}

void uninitialize_dds_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	ResourceLoader::remove_resource_format_loader(resource_loader_dds);
	resource_loader_dds.unref();

	Image::save_dds_func = nullptr;
	Image::save_dds_buffer_func = nullptr;
}
#endif // defined(MODULE_DDS_ENABLED)

#if defined(MODULE_HDR_ENABLED)

#include "servers/display/display_server.h"

static Error _hdr_load_image(Ref<Image> p_image, Ref<FileAccess> f, uint32_t p_flags, float p_scale) {
	String header = f->get_token();

	ERR_FAIL_COND_V_MSG(header != "#?RADIANCE" && header != "#?RGBE", ERR_FILE_UNRECOGNIZED, "Unsupported header information in HDR: " + header + ".");

	while (true) {
		String line = f->get_line();
		ERR_FAIL_COND_V(f->eof_reached(), ERR_FILE_UNRECOGNIZED);
		if (line.is_empty()) { // empty line indicates end of header
			break;
		}
		if (line.begins_with("FORMAT=")) { // leave option to implement other commands
			ERR_FAIL_COND_V_MSG(line != "FORMAT=32-bit_rle_rgbe", ERR_FILE_UNRECOGNIZED, "Only 32-bit_rle_rgbe is supported for HDR files.");
		} else if (!line.begins_with("#")) { // not comment
			WARN_PRINT("Ignoring unsupported header information in HDR: " + line + ".");
		}
	}

	String token = f->get_token();

	ERR_FAIL_COND_V(token != "-Y", ERR_FILE_CORRUPT);

	int height = f->get_token().to_int();

	token = f->get_token();

	ERR_FAIL_COND_V(token != "+X", ERR_FILE_CORRUPT);

	int width = f->get_line().to_int();

	Vector<uint8_t> imgdata;

	imgdata.resize(height * width * (int)sizeof(uint32_t));

	{
		uint8_t *ptr = imgdata.ptrw();

		Vector<uint8_t> temp_read_data;
		temp_read_data.resize(128);
		uint8_t *temp_read_ptr = temp_read_data.ptrw();

		if (width < 8 || width >= 32768) {
			// Read flat data

			f->get_buffer(ptr, (uint64_t)width * height * 4);
		} else {
			// Read RLE-encoded data

			for (int j = 0; j < height; ++j) {
				int c1 = f->get_8();
				int c2 = f->get_8();
				int len = f->get_8();
				if (c1 != 2 || c2 != 2 || (len & 0x80)) {
					// not run-length encoded, so we have to actually use THIS data as a decoded
					// pixel (note this can't be a valid pixel--one of RGB must be >= 128)

					ptr[(j * width) * 4 + 0] = uint8_t(c1);
					ptr[(j * width) * 4 + 1] = uint8_t(c2);
					ptr[(j * width) * 4 + 2] = uint8_t(len);
					ptr[(j * width) * 4 + 3] = f->get_8();

					f->get_buffer(&ptr[(j * width + 1) * 4], (width - 1) * 4);
					continue;
				}
				len <<= 8;
				len |= f->get_8();

				ERR_FAIL_COND_V_MSG(len != width, ERR_FILE_CORRUPT, "Invalid decoded scanline length, corrupt HDR.");

				for (int k = 0; k < 4; ++k) {
					int i = 0;
					while (i < width) {
						int count = f->get_8();
						if (count > 128) {
							// Run
							int value = f->get_8();
							count -= 128;
							for (int z = 0; z < count; ++z) {
								ptr[(j * width + i++) * 4 + k] = uint8_t(value);
							}
						} else {
							// Dump
							f->get_buffer(temp_read_ptr, count);
							for (int z = 0; z < count; ++z) {
								ptr[(j * width + i++) * 4 + k] = temp_read_ptr[z];
							}
						}
					}
				}
			}
		}

		const bool force_linear = p_flags & ImageFormatLoader::FLAG_FORCE_LINEAR;

		//convert
		for (int i = 0; i < width * height; i++) {
			int e = ptr[3] - 128;

			if (force_linear || (e < -15 || e > 15)) {
				float exp = std::pow(2.0f, e);
				Color c(ptr[0] * exp / 255.0, ptr[1] * exp / 255.0, ptr[2] * exp / 255.0);

				if (force_linear) {
					c = c.srgb_to_linear();
				}

				*(uint32_t *)ptr = c.to_rgbe9995();
			} else {
				// https://github.com/george-steel/rgbe-rs/blob/e7cc33b7f42b4eb3272c166dac75385e48687c92/src/types.rs#L123-L129
				uint32_t e5 = (uint32_t)(e + 15);
				*(uint32_t *)ptr = ((e5 << 27) | ((uint32_t)ptr[2] << 19) | ((uint32_t)ptr[1] << 10) | ((uint32_t)ptr[0] << 1));
			}

			ptr += 4;
		}
	}

	p_image->set_data(width, height, false, Image::FORMAT_RGBE9995, imgdata);

	return OK;
}

static const char *const _hdr_exts[] = { "hdr", nullptr };
static Ref<ImageFormatLoader> image_loader_hdr;

void initialize_hdr_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	image_loader_hdr = Ref<ImageFormatLoader>(memnew(ImageFormatLoader(_hdr_load_image, _hdr_exts)));
	ImageLoader::add_image_format_loader(image_loader_hdr);
}

void uninitialize_hdr_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	ImageLoader::remove_image_format_loader(image_loader_hdr);
	image_loader_hdr.unref();
}
#endif // defined(MODULE_HDR_ENABLED)

#if defined(MODULE_JPG_ENABLED)
#include <turbojpeg.h>
#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

Error jpeg_turbo_load_image_from_buffer(Image* p_image, const uint8_t* p_buffer, int p_buffer_len)
{
	tjhandle tj_instance = tj3Init(TJINIT_DECOMPRESS);
	if (tj_instance == nullptr) {
		return FAILED;
	}

	if (tj3DecompressHeader(tj_instance, p_buffer, p_buffer_len) < 0) {
		tj3Destroy(tj_instance);
		return ERR_FILE_CORRUPT;
	}

	const unsigned int width = tj3Get(tj_instance, TJPARAM_JPEGWIDTH);
	const unsigned int height = tj3Get(tj_instance, TJPARAM_JPEGHEIGHT);
	const TJCS colorspace = (TJCS)tj3Get(tj_instance, TJPARAM_COLORSPACE);

	if (tj3Get(tj_instance, TJPARAM_PRECISION) > 8) {
		// TODO: Proceed anyway and convert to rgb8?
		ERR_PRINT("JPEGTurbo: JPEG files with precision > 8 are not currently supported.");
		tj3Destroy(tj_instance);
		return ERR_UNAVAILABLE;
	}

	TJPF tj_pixel_format;
	Image::Format gd_pixel_format;
	if (colorspace == TJCS_GRAY) {
		tj_pixel_format = TJPF_GRAY;
		gd_pixel_format = Image::FORMAT_L8;
	}
	else if (colorspace == TJCS_CMYK || colorspace == TJCS_YCCK) {
		ERR_PRINT(
			"JPEGTurbo: JPEG files with CMYK or YCCK colorspaces are not currently supported.");
		tj3Destroy(tj_instance);
		return ERR_UNAVAILABLE;
	}
	else {
		// Other color spaces should be RGB.
		tj_pixel_format = TJPF_RGB;
		gd_pixel_format = Image::FORMAT_RGB8;
	}

	Vector<uint8_t> data;
	data.resize(width * height * tjPixelSize[tj_pixel_format]);

	if (tj3Decompress8(tj_instance, p_buffer, p_buffer_len, data.ptrw(), 0, tj_pixel_format) < 0) {
		if (tj3GetErrorCode(tj_instance) == TJERR_FATAL) {
			tj3Destroy(tj_instance);
			return ERR_FILE_CORRUPT;
		}
		else {
			WARN_PRINT(String::utf8(tj3GetErrorStr(tj_instance)));
		}
	}

	tj3Destroy(tj_instance);
	p_image->set_data(width, height, false, gd_pixel_format, data);
	return OK;
}

static Error _jpg_load_image(Ref<Image> p_image, Ref<FileAccess> f, uint32_t p_flags, float p_scale)
{
	Vector<uint8_t> src_image;
	uint64_t src_image_len = f->get_length();
	ERR_FAIL_COND_V(src_image_len == 0, ERR_FILE_CORRUPT);
	src_image.resize(src_image_len);
	uint8_t* w = src_image.ptrw();
	f->get_buffer(&w[0], src_image_len);
	return jpeg_turbo_load_image_from_buffer(p_image.ptr(), w, src_image_len);
}
static const char *const _jpg_exts[] = { "jpg", "jpeg", nullptr };

static Ref<Image> _jpeg_turbo_mem_loader_func(const uint8_t* p_data, int p_size)
{
	Ref<Image> img;
	img.instantiate();
	Error err = jpeg_turbo_load_image_from_buffer(img.ptr(), p_data, p_size);
	ERR_FAIL_COND_V(err, Ref<Image>());
	return img;
}

Error MovieWriter::_write_begin_mjpeg(
	const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path)
{
	// Quick & Dirty MJPEG Code based on -
	// https://docs.microsoft.com/en-us/windows/win32/directshow/avi-riff-file-reference

	base_path = p_base_path.get_basename();
	if (base_path.is_relative_path()) {
		base_path = "res://" + base_path;
	}

	base_path += ".avi";

	f = FileAccess::open(base_path, FileAccess::WRITE_READ);

	fps = p_fps;

	ERR_FAIL_COND_V(f.is_null(), ERR_CANT_OPEN);

	f->store_buffer((const uint8_t*)"RIFF", 4);
	f->store_32(0); // Total length (update later)
	f->store_buffer((const uint8_t*)"AVI ", 4);
	f->store_buffer((const uint8_t*)"LIST", 4);
	f->store_32(300); // 4 + 4 + 4 + 56 + 4 + 4 + 132 + 4 + 4 + 84
	f->store_buffer((const uint8_t*)"hdrl", 4);
	f->store_buffer((const uint8_t*)"avih", 4);
	f->store_32(56);

	f->store_32(1000000 / p_fps); // Microsecs per frame.
	f->store_32(7000);			  // Max bytes per second
	f->store_32(0);				  // Padding Granularity
	f->store_32(16);
	total_frames_ofs = f->get_position();
	f->store_32(0);					  // Total frames (update later)
	f->store_32(0);					  // Initial frames
	f->store_32(1);					  // Streams
	f->store_32(0);					  // Suggested buffer size
	f->store_32(p_movie_size.width);  // Movie Width
	f->store_32(p_movie_size.height); // Movie Height
	for (uint32_t i = 0; i < 4; i++) {
		f->store_32(0); // Reserved.
	}
	f->store_buffer((const uint8_t*)"LIST", 4);
	f->store_32(132); // 4 + 4 + 4 + 48 + 4 + 4 + 40 + 4 + 4 + 16
	f->store_buffer((const uint8_t*)"strl", 4);
	f->store_buffer((const uint8_t*)"strh", 4);
	f->store_32(48);
	f->store_buffer((const uint8_t*)"vids", 4);
	f->store_buffer((const uint8_t*)"MJPG", 4);
	f->store_32(0);		// Flags
	f->store_16(0);		// Priority
	f->store_16(0);		// Language
	f->store_32(0);		// Initial Frames
	f->store_32(1);		// Scale
	f->store_32(p_fps); // FPS
	f->store_32(0);		// Start
	total_frames_ofs2 = f->get_position();
	f->store_32(0); // Number of frames (to be updated later)
	f->store_32(0); // Suggested Buffer Size
	f->store_32(0); // Quality
	f->store_32(0); // Sample Size

	f->store_buffer((const uint8_t*)"strf", 4);
	f->store_32(40); // Size.
	f->store_32(40); // Size.

	f->store_32(p_movie_size.width);			// Width
	f->store_32(p_movie_size.height);			// Width
	f->store_16(1);								// Planes
	f->store_16(24);							// Bitcount
	f->store_buffer((const uint8_t*)"MJPG", 4); // Compression

	f->store_32(
		((p_movie_size.width * 24 / 8 + 3) & 0xFFFFFFFC) * p_movie_size.height); // SizeImage
	f->store_32(0);																 // XPelsXMeter
	f->store_32(0);																 // YPelsXMeter
	f->store_32(0);																 // ClrUsed
	f->store_32(0);																 // ClrImportant

	f->store_buffer((const uint8_t*)"LIST", 4);
	f->store_32(16);

	f->store_buffer((const uint8_t*)"odml", 4);
	f->store_buffer((const uint8_t*)"dmlh", 4);
	f->store_32(4); // sizes

	total_frames_ofs3 = f->get_position();
	f->store_32(0); // Number of frames (to be updated later)

	// Audio //

	const uint32_t bit_depth = audio_bit_depth;
	uint32_t channels = 2;
	switch (speaker_mode) {
	case AudioServer::SPEAKER_MODE_STEREO:
		channels = 2;
		break;
	case AudioServer::SPEAKER_SURROUND_31:
		channels = 4;
		break;
	case AudioServer::SPEAKER_SURROUND_51:
		channels = 6;
		break;
	case AudioServer::SPEAKER_SURROUND_71:
		channels = 8;
		break;
	}
	uint32_t blockalign = bit_depth / 8 * channels;

	f->store_buffer((const uint8_t*)"LIST", 4);
	f->store_32(84); // 4 + 4 + 4 + 48 + 4 + 4 + 16
	f->store_buffer((const uint8_t*)"strl", 4);
	f->store_buffer((const uint8_t*)"strh", 4);
	f->store_32(48);
	f->store_buffer((const uint8_t*)"auds", 4);
	f->store_32(0);						// Handler
	f->store_32(0);						// Flags
	f->store_16(0);						// Priority
	f->store_16(0);						// Language
	f->store_32(0);						// Initial Frames
	f->store_32(blockalign);			// Scale
	f->store_32(mix_rate * blockalign); // mix rate
	f->store_32(0);						// Start
	total_audio_frames_ofs4 = f->get_position();
	f->store_32(0);			 // Number of frames (to be updated later)
	f->store_32(12288);		 // Suggested Buffer Size
	f->store_32(0xFFFFFFFF); // Quality
	f->store_32(blockalign); // Block Align to 32 bits

	audio_block_size = (mix_rate / fps) * blockalign;

	f->store_buffer((const uint8_t*)"strf", 4);
	f->store_32(16); // Standard format, no extra fields
	f->store_16(1);	 // Compression code, standard PCM
	f->store_16(channels);
	f->store_32(mix_rate);				// Samples (frames) / Sec
	f->store_32(mix_rate * blockalign); // Bytes / sec
	f->store_16(blockalign);			// Bytes / sec
	f->store_16(bit_depth);				// Bytes / sec

	f->store_buffer((const uint8_t*)"LIST", 4);
	movi_data_ofs = f->get_position();
	f->store_32(0); // Number of frames (to be updated later)
	f->store_buffer((const uint8_t*)"movi", 4);

	return OK;
}

Error MovieWriter::_write_frame_mjpeg(const Ref<Image>& p_image, const int32_t* p_audio_data)
{
	ERR_FAIL_COND_V(f.is_null(), ERR_UNCONFIGURED);

	Vector<uint8_t> jpg_buffer = p_image->save_jpg_to_buffer(quality);
	uint32_t s = jpg_buffer.size();

	f->store_buffer((const uint8_t*)"00db", 4); // Stream 0, Video
	f->store_32(jpg_buffer.size());				// sizes
	f->store_buffer(jpg_buffer.ptr(), jpg_buffer.size());
	if (jpg_buffer.size() & 1) {
		f->store_8(0);
		s++;
	}
	jpg_frame_sizes.push_back(s);

	f->store_buffer((const uint8_t*)"01wb", 4); // Stream 1, Audio.
	f->store_32(audio_block_size);
	if (audio_bit_depth == 16) {
		// Convert from 32bit to 16bit.
		Vector<int16_t> audio_buffer_16;
		int num_samples = audio_block_size / 2;
		audio_buffer_16.resize(num_samples);
		for (int i = 0; i < num_samples; ++i) {
			audio_buffer_16.write[i] = (int16_t)(p_audio_data[i] >> 16);
		}
		f->store_buffer((const uint8_t*)audio_buffer_16.ptr(), audio_block_size);
	}
	else {
		f->store_buffer((const uint8_t*)p_audio_data, audio_block_size);
	}

	frame_count++;

	return OK;
}

void MovieWriter::_write_end_mjpeg()
{
	if (f.is_valid()) {
		// Finalize the file (frame indices)
		f->store_buffer((const uint8_t*)"idx1", 4);
		f->store_32(8 * 4 * frame_count);
		uint32_t ofs = 4;
		uint32_t all_data_size = 0;
		for (uint32_t i = 0; i < frame_count; i++) {
			f->store_buffer((const uint8_t*)"00db", 4);
			f->store_32(16); // AVI_KEYFRAME
			f->store_32(ofs);
			f->store_32(jpg_frame_sizes[i]);

			ofs += jpg_frame_sizes[i] + 8;

			f->store_buffer((const uint8_t*)"01wb", 4);
			f->store_32(16); // AVI_KEYFRAME
			f->store_32(ofs);
			f->store_32(audio_block_size);

			ofs += audio_block_size + 8;
			all_data_size += jpg_frame_sizes[i] + audio_block_size;
		}

		uint32_t file_size = f->get_position();
		f->seek(4);
		f->store_32(file_size - 78);
		f->seek(total_frames_ofs);
		f->store_32(frame_count);
		f->seek(total_frames_ofs2);
		f->store_32(frame_count);
		f->seek(total_frames_ofs3);
		f->store_32(frame_count);
		f->seek(total_audio_frames_ofs4);
		f->store_32(frame_count * mix_rate / fps);
		f->seek(movi_data_ofs);
		f->store_32(all_data_size + 4 + 16 * frame_count);

		f.unref();
	}
}

static Ref<ImageFormatLoader> image_loader_libjpeg_turbo;
static MovieWriter *writer_mjpeg = nullptr;

void initialize_jpg_module(ModuleInitializationLevel p_level) {
	switch (p_level) {
		case MODULE_INITIALIZATION_LEVEL_SERVERS: {
			writer_mjpeg = memnew(MovieWriter(MovieWriter::FORMAT_MJPEG));
			MovieWriter::add_writer(writer_mjpeg);
		} break;

		case MODULE_INITIALIZATION_LEVEL_SCENE: {
			image_loader_libjpeg_turbo = Ref<ImageFormatLoader>(memnew(ImageFormatLoader(_jpg_load_image, _jpg_exts)));
			ImageLoader::add_image_format_loader(image_loader_libjpeg_turbo);
		} break;

		default:
			break;
	}
}

void uninitialize_jpg_module(ModuleInitializationLevel p_level) {
	switch (p_level) {
		case MODULE_INITIALIZATION_LEVEL_SCENE: {
			ImageLoader::remove_image_format_loader(image_loader_libjpeg_turbo);
			image_loader_libjpeg_turbo.unref();
		} break;

		case MODULE_INITIALIZATION_LEVEL_SERVERS: {
			memdelete(writer_mjpeg);
		} break;

		default:
			break;
	}
}
#endif // defined(MODULE_JPG_ENABLED)

#if defined(MODULE_KTX_ENABLED)
#ifdef VULKAN_ENABLED
#ifdef X11_ENABLED
#define Window KtxVkX11Window
#define Font KtxVkX11Font
#define Time KtxVkX11Time
#endif
#include "drivers/vulkan/godot_vulkan.h"
#ifdef X11_ENABLED
#undef Time
#undef Font
#undef Window
#ifdef CursorShape
#undef CursorShape
#endif
#endif
#endif
#include <ktx.h>
#include "servers/display/display_server.h"
#include <vk_format.h>
#include "servers/display/display_server.h"

KTX_error_code ktx_read(ktxStream* stream, void* dst, const ktx_size_t count)
{
	Ref<FileAccess>* f = reinterpret_cast<Ref<FileAccess>*>(stream->data.custom_ptr.address);
	(*f)->get_buffer(reinterpret_cast<uint8_t*>(dst), count);
	return KTX_SUCCESS;
}

KTX_error_code ktx_skip(ktxStream* stream, const ktx_size_t count)
{
	Ref<FileAccess>* f = reinterpret_cast<Ref<FileAccess>*>(stream->data.custom_ptr.address);
	for (ktx_size_t i = 0; i < count; ++i) {
		(*f)->get_8();
	}
	return KTX_SUCCESS;
}

KTX_error_code ktx_write(
	ktxStream* stream, const void* src, const ktx_size_t size, const ktx_size_t count)
{
	Ref<FileAccess>* f = reinterpret_cast<Ref<FileAccess>*>(stream->data.custom_ptr.address);
	(*f)->store_buffer(reinterpret_cast<const uint8_t*>(src), size * count);
	return KTX_SUCCESS;
}

KTX_error_code ktx_getpos(ktxStream* stream, ktx_off_t* const offset)
{
	Ref<FileAccess>* f = reinterpret_cast<Ref<FileAccess>*>(stream->data.custom_ptr.address);
	*offset = (*f)->get_position();
	return KTX_SUCCESS;
}

KTX_error_code ktx_setpos(ktxStream* stream, const ktx_off_t offset)
{
	Ref<FileAccess>* f = reinterpret_cast<Ref<FileAccess>*>(stream->data.custom_ptr.address);
	(*f)->seek(offset);
	return KTX_SUCCESS;
}

KTX_error_code ktx_getsize(ktxStream* stream, ktx_size_t* const size)
{
	Ref<FileAccess>* f = reinterpret_cast<Ref<FileAccess>*>(stream->data.custom_ptr.address);
	*size = (*f)->get_length();
	return KTX_SUCCESS;
}

void ktx_destruct(ktxStream* stream) { (void)stream; }

static Ref<Image> load_from_file_access(Ref<FileAccess> f, Error* r_error)
{
	ktxStream ktx_stream;
	ktx_stream.read = ktx_read;
	ktx_stream.skip = ktx_skip;
	ktx_stream.write = ktx_write;
	ktx_stream.getpos = ktx_getpos;
	ktx_stream.setpos = ktx_setpos;
	ktx_stream.getsize = ktx_getsize;
	ktx_stream.destruct = ktx_destruct;
	ktx_stream.type = eStreamTypeCustom;
	ktx_stream.data.custom_ptr.address = &f;
	ktx_stream.data.custom_ptr.allocatorAddress = nullptr;
	ktx_stream.data.custom_ptr.size = 0;
	ktx_stream.readpos = 0;
	ktx_stream.closeOnDestruct = false;
	ktxTexture* ktx_texture;
	KTX_error_code result = ktxTexture_CreateFromStream(
		&ktx_stream, KTX_TEXTURE_CREATE_LOAD_IMAGE_DATA_BIT, &ktx_texture);
	if (result != KTX_SUCCESS) {
		ERR_FAIL_V_MSG(Ref<Resource>(), "Invalid or unsupported KTX texture file.");
	}

	if (ktx_texture->numDimensions != 2) {
		ktxTexture_Destroy(ktx_texture);
		ERR_FAIL_V_MSG(Ref<Resource>(), "Unsupported non-2D KTX texture file.");
	}

	if (ktx_texture->isCubemap || ktx_texture->numFaces != 1) {
		ktxTexture_Destroy(ktx_texture);
		ERR_FAIL_V_MSG(Ref<Resource>(), "Unsupported cube map KTX texture file.");
	}

	if (ktx_texture->isArray) {
		ktxTexture_Destroy(ktx_texture);
		ERR_FAIL_V_MSG(Ref<Resource>(), "Unsupported array KTX texture file.");
	}

	uint32_t width = ktx_texture->baseWidth;
	uint32_t height = ktx_texture->baseHeight;
	uint32_t mipmaps = ktx_texture->numLevels;
	Image::Format format;
	bool srgb = false;

	switch (ktx_texture->classId) {
	case ktxTexture1_c:
		switch (((ktxTexture1*)ktx_texture)->glInternalformat) {
		case GL_LUMINANCE:
			format = Image::FORMAT_L8;
			break;
		case GL_LUMINANCE_ALPHA:
			format = Image::FORMAT_LA8;
			break;
		case GL_SRGB8:
			format = Image::FORMAT_RGB8;
			srgb = true;
			break;
		case GL_SRGB8_ALPHA8:
			format = Image::FORMAT_RGBA8;
			srgb = true;
			break;
		case GL_R8:
		case GL_R8UI:
			format = Image::FORMAT_R8;
			break;
		case GL_RG8:
			format = Image::FORMAT_RG8;
			break;
		case GL_RGB8:
			format = Image::FORMAT_RGB8;
			break;
		case GL_RGBA8:
			format = Image::FORMAT_RGBA8;
			break;
		case GL_RGBA4:
			format = Image::FORMAT_RGBA4444;
			break;
		case GL_RGB565:
			format = Image::FORMAT_RGB565;
			break;
		case GL_R32F:
			format = Image::FORMAT_RF;
			break;
		case GL_RG32F:
			format = Image::FORMAT_RGF;
			break;
		case GL_RGB32F:
			format = Image::FORMAT_RGBF;
			break;
		case GL_RGBA32F:
			format = Image::FORMAT_RGBAF;
			break;
		case GL_R16F:
			format = Image::FORMAT_RH;
			break;
		case GL_RG16F:
			format = Image::FORMAT_RGH;
			break;
		case GL_RGB16F:
			format = Image::FORMAT_RGBH;
			break;
		case GL_RGBA16F:
			format = Image::FORMAT_RGBAH;
			break;
		case GL_RGB9_E5:
			format = Image::FORMAT_RGBE9995;
			break;
		case GL_R16:
			format = Image::FORMAT_R16;
			break;
		case GL_RG16:
			format = Image::FORMAT_RG16;
			break;
		case GL_RGB16:
			format = Image::FORMAT_RGB16;
			break;
		case GL_RGBA16:
			format = Image::FORMAT_RGBA16;
			break;
		case GL_R16UI:
			format = Image::FORMAT_R16I;
			break;
		case GL_RG16UI:
			format = Image::FORMAT_RG16I;
			break;
		case GL_RGB16UI:
			format = Image::FORMAT_RGB16I;
			break;
		case GL_RGBA16UI:
			format = Image::FORMAT_RGBA16I;
			break;
		case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
		case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
			format = Image::FORMAT_DXT1;
			break;
		case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
			format = Image::FORMAT_DXT3;
			break;
		case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
			format = Image::FORMAT_DXT5;
			break;
		case GL_COMPRESSED_RED_RGTC1:
			format = Image::FORMAT_RGTC_R;
			break;
		case GL_COMPRESSED_RG_RGTC2:
			format = Image::FORMAT_RGTC_RG;
			break;
		case GL_COMPRESSED_RGB_BPTC_UNSIGNED_FLOAT:
			format = Image::FORMAT_BPTC_RGBFU;
			break;
		case GL_COMPRESSED_RGBA_BPTC_UNORM:
			format = Image::FORMAT_BPTC_RGBA;
			break;
		case GL_ETC1_RGB8_OES:
			format = Image::FORMAT_ETC;
			break;
		case GL_COMPRESSED_R11_EAC:
			format = Image::FORMAT_ETC2_R11;
			break;
		// Decompression is not supported for this format.
		/*case GL_COMPRESSED_SIGNED_R11_EAC:
			format = Image::FORMAT_ETC2_R11S;
			break;*/
		case GL_COMPRESSED_RG11_EAC:
			format = Image::FORMAT_ETC2_RG11;
			break;
		// Decompression is not supported for this format.
		/*case GL_COMPRESSED_SIGNED_RG11_EAC:
			format = Image::FORMAT_ETC2_RG11S;
			break;*/
		case GL_COMPRESSED_RGB8_ETC2:
			format = Image::FORMAT_ETC2_RGB8;
			break;
		case GL_COMPRESSED_RGBA8_ETC2_EAC:
			format = Image::FORMAT_ETC2_RGBA8;
			break;
		// Decompression is not supported for this format.
		/*case GL_COMPRESSED_RGB8_PUNCHTHROUGH_ALPHA1_ETC2:
			format = Image::FORMAT_ETC2_RGB8A1;
			break;*/
		case GL_COMPRESSED_SRGB8_ALPHA8_ASTC_4x4_KHR:
			format = Image::FORMAT_ASTC_4x4;
			break;
		case GL_COMPRESSED_RGBA_ASTC_4x4_KHR:
			format = Image::FORMAT_ASTC_4x4_HDR;
			break;
		case GL_COMPRESSED_SRGB8_ALPHA8_ASTC_6x6_KHR:
			format = Image::FORMAT_ASTC_6x6;
			break;
		case GL_COMPRESSED_RGBA_ASTC_6x6_KHR:
			format = Image::FORMAT_ASTC_6x6_HDR;
			break;
		case GL_COMPRESSED_SRGB8_ALPHA8_ASTC_8x8_KHR:
			format = Image::FORMAT_ASTC_8x8;
			break;
		case GL_COMPRESSED_RGBA_ASTC_8x8_KHR:
			format = Image::FORMAT_ASTC_8x8_HDR;
			break;
		default:
			ktxTexture_Destroy(ktx_texture);
			ERR_FAIL_V_MSG(Ref<Resource>(),
				"Unsupported format " + itos(((ktxTexture1*)ktx_texture)->glInternalformat) +
					" of KTX1 texture file.");
		}
		break;
	case ktxTexture2_c: {
		ktxTexture2* ktx_texture2 = reinterpret_cast<ktxTexture2*>(ktx_texture);
		if (ktx_texture2->vkFormat == VK_FORMAT_UNDEFINED) {
			if (!ktxTexture2_NeedsTranscoding(ktx_texture2)) {
				ktxTexture_Destroy(ktx_texture);
				ERR_FAIL_V_MSG(
					Ref<Resource>(), "Invalid VK_FORMAT_UNDEFINED of KTX2 texture file.");
			}
			ktx_transcode_fmt_e ktxfmt;
			switch (ktxTexture2_GetNumComponents(ktx_texture2)) {
			case 1: {
				if (ktxTexture2_GetOETF_e(ktx_texture2) ==
					KHR_DF_TRANSFER_SRGB) { // TODO srgb native support
					ktxfmt = KTX_TTF_RGBA32;
				}
				else if (Renderer::has_os_feature("rgtc")) {
					ktxfmt = KTX_TTF_BC4_R;
				}
				else {
					ktxfmt = KTX_TTF_RGBA32;
				}
				break;
			}
			case 2: {
				if (ktxTexture2_GetOETF_e(ktx_texture2) ==
					KHR_DF_TRANSFER_SRGB) { // TODO srgb native support
					ktxfmt = KTX_TTF_RGBA32;
				}
				else if (Renderer::has_os_feature("rgtc")) {
					ktxfmt = KTX_TTF_BC5_RG;
				}
				else {
					ktxfmt = KTX_TTF_RGBA32;
				}
				break;
			}
			case 3: {
				if (ktxTexture2_GetOETF_e(ktx_texture2) ==
					KHR_DF_TRANSFER_SRGB) { // TODO: srgb native support
					ktxfmt = KTX_TTF_RGBA32;
				}
				else if (Renderer::has_os_feature("bptc")) {
					ktxfmt = KTX_TTF_BC7_RGBA;
				}
				else if (Renderer::has_os_feature("s3tc")) {
					ktxfmt = KTX_TTF_BC1_RGB;
				}
				else if (Renderer::has_os_feature("etc2")) {
					ktxfmt = KTX_TTF_ETC1_RGB;
				}
				else {
					ktxfmt = KTX_TTF_RGBA32;
				}
				break;
			}
			case 4: {
				if (ktxTexture2_GetOETF_e(ktx_texture2) ==
					KHR_DF_TRANSFER_SRGB) { // TODO srgb native support
					ktxfmt = KTX_TTF_RGBA32;
				}
				else if (Renderer::has_os_feature("astc")) {
					ktxfmt = KTX_TTF_ASTC_4x4_RGBA;
				}
				else if (Renderer::has_os_feature("bptc")) {
					ktxfmt = KTX_TTF_BC7_RGBA;
				}
				else if (Renderer::has_os_feature("s3tc")) {
					ktxfmt = KTX_TTF_BC3_RGBA;
				}
				else if (Renderer::has_os_feature("etc2")) {
					ktxfmt = KTX_TTF_ETC2_RGBA;
				}
				else {
					ktxfmt = KTX_TTF_RGBA32;
				}
				break;
			}
			default: {
				ktxTexture_Destroy(ktx_texture);
				ERR_FAIL_V_MSG(Ref<Resource>(), "Invalid components of KTX2 texture file.");
			}
			}
			result = ktxTexture2_TranscodeBasis(ktx_texture2, ktxfmt, 0);
			if (result != KTX_SUCCESS) {
				ktxTexture_Destroy(ktx_texture);
				ERR_FAIL_V_MSG(Ref<Resource>(), "Failed to transcode KTX2 texture file.");
			}
		}
		switch (ktx_texture2->vkFormat) {
		case VK_FORMAT_R8_UNORM:
			format = Image::FORMAT_L8;
			break;
		case VK_FORMAT_R8G8_UNORM:
			format = Image::FORMAT_LA8;
			break;
		case VK_FORMAT_R8G8B8_SRGB:
			format = Image::FORMAT_RGB8;
			srgb = true;
			break;
		case VK_FORMAT_R8G8B8A8_SRGB:
			format = Image::FORMAT_RGBA8;
			srgb = true;
			break;
		case VK_FORMAT_R8_UINT:
			format = Image::FORMAT_R8;
			break;
		case VK_FORMAT_R8G8_UINT:
			format = Image::FORMAT_RG8;
			break;
		case VK_FORMAT_R8G8B8_UINT:
			format = Image::FORMAT_RGB8;
			break;
		case VK_FORMAT_R8G8B8A8_UINT:
			format = Image::FORMAT_RGBA8;
			break;
		case VK_FORMAT_R4G4B4A4_UNORM_PACK16:
			format = Image::FORMAT_RGBA4444;
			break;
		case VK_FORMAT_R5G6B5_UNORM_PACK16:
			format = Image::FORMAT_RGB565;
			break;
		case VK_FORMAT_R32_SFLOAT:
			format = Image::FORMAT_RF;
			break;
		case VK_FORMAT_R32G32_SFLOAT:
			format = Image::FORMAT_RGF;
			break;
		case VK_FORMAT_R32G32B32_SFLOAT:
			format = Image::FORMAT_RGBF;
			break;
		case VK_FORMAT_R32G32B32A32_SFLOAT:
			format = Image::FORMAT_RGBAF;
			break;
		case VK_FORMAT_R16_SFLOAT:
			format = Image::FORMAT_RH;
			break;
		case VK_FORMAT_R16G16_SFLOAT:
			format = Image::FORMAT_RGH;
			break;
		case VK_FORMAT_R16G16B16_SFLOAT:
			format = Image::FORMAT_RGBH;
			break;
		case VK_FORMAT_R16G16B16A16_SFLOAT:
			format = Image::FORMAT_RGBAH;
			break;
		case VK_FORMAT_E5B9G9R9_UFLOAT_PACK32:
			format = Image::FORMAT_RGBE9995;
			break;
		case VK_FORMAT_R16_UNORM:
			format = Image::FORMAT_R16;
			break;
		case VK_FORMAT_R16G16_UNORM:
			format = Image::FORMAT_RG16;
			break;
		case VK_FORMAT_R16G16B16_UNORM:
			format = Image::FORMAT_RGB16;
			break;
		case VK_FORMAT_R16G16B16A16_UNORM:
			format = Image::FORMAT_RGBA16;
			break;
		case VK_FORMAT_R16_UINT:
			format = Image::FORMAT_R16I;
			break;
		case VK_FORMAT_R16G16_UINT:
			format = Image::FORMAT_RG16I;
			break;
		case VK_FORMAT_R16G16B16_UINT:
			format = Image::FORMAT_RGB16I;
			break;
		case VK_FORMAT_R16G16B16A16_UINT:
			format = Image::FORMAT_RGBA16I;
			break;
		case VK_FORMAT_BC1_RGB_UNORM_BLOCK:
		case VK_FORMAT_BC1_RGBA_UNORM_BLOCK:
			format = Image::FORMAT_DXT1;
			break;
		case VK_FORMAT_BC2_UNORM_BLOCK:
			format = Image::FORMAT_DXT3;
			break;
		case VK_FORMAT_BC3_UNORM_BLOCK:
			format = Image::FORMAT_DXT5;
			break;
		case VK_FORMAT_BC4_UNORM_BLOCK:
			format = Image::FORMAT_RGTC_R;
			break;
		case VK_FORMAT_BC5_UNORM_BLOCK:
			format = Image::FORMAT_RGTC_RG;
			break;
		case VK_FORMAT_BC6H_UFLOAT_BLOCK:
			format = Image::FORMAT_BPTC_RGBFU;
			break;
		case VK_FORMAT_BC6H_SFLOAT_BLOCK:
			format = Image::FORMAT_BPTC_RGBF;
			break;
		case VK_FORMAT_BC7_UNORM_BLOCK:
			format = Image::FORMAT_BPTC_RGBA;
			break;
		case VK_FORMAT_EAC_R11_UNORM_BLOCK:
			format = Image::FORMAT_ETC2_R11;
			break;
		// Decompression is not supported for this format.
		/*case VK_FORMAT_EAC_R11_SNORM_BLOCK:
			format = Image::FORMAT_ETC2_R11S;
			break;*/
		case VK_FORMAT_EAC_R11G11_UNORM_BLOCK:
			format = Image::FORMAT_ETC2_RG11;
			break;
		// Decompression is not supported for this format.
		/*case VK_FORMAT_EAC_R11G11_SNORM_BLOCK:
			format = Image::FORMAT_ETC2_RG11S;
			break;*/
		case VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
			format = Image::FORMAT_ETC2_RGB8;
			break;
		case VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
			format = Image::FORMAT_ETC2_RGBA8;
			break;
		// Decompression is not supported for this format.
		/*case VK_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
			format = Image::FORMAT_ETC2_RGB8A1;
			break;*/
		case VK_FORMAT_ASTC_4x4_SRGB_BLOCK:
			format = Image::FORMAT_ASTC_4x4;
			break;
		case VK_FORMAT_ASTC_4x4_UNORM_BLOCK:
			format = Image::FORMAT_ASTC_4x4_HDR;
			break;
		case VK_FORMAT_ASTC_6x6_SRGB_BLOCK:
			format = Image::FORMAT_ASTC_6x6;
			break;
		case VK_FORMAT_ASTC_6x6_UNORM_BLOCK:
			format = Image::FORMAT_ASTC_6x6_HDR;
			break;
		case VK_FORMAT_ASTC_8x8_SRGB_BLOCK:
			format = Image::FORMAT_ASTC_8x8;
			break;
		case VK_FORMAT_ASTC_8x8_UNORM_BLOCK:
			format = Image::FORMAT_ASTC_8x8_HDR;
			break;
		default:
			ktxTexture_Destroy(ktx_texture);
			ERR_FAIL_V_MSG(Ref<Resource>(), "Unsupported format " +
												itos(((ktxTexture2*)ktx_texture)->vkFormat) +
												" of KTX2 texture file.");
			break;
		}
		break;
	}
	default:
		ktxTexture_Destroy(ktx_texture);
		ERR_FAIL_V_MSG(Ref<Resource>(), "Unsupported version KTX texture file.");
		break;
	}

	Vector<uint8_t> src_data;

	// KTX use 4-bytes padding, don't use mipmaps if padding is effective
	// TODO: unpad dynamically
	int pixel_size = Image::get_format_pixel_size(format);
	int block = Image::get_format_block_size(format);
	int minw, minh;
	Image::get_format_min_pixel_size(format, minw, minh);
	int w = width;
	int h = height;
	for (uint32_t i = 0; i < mipmaps; ++i) {
		ktx_size_t mip_size = ktxTexture_GetImageSize(ktx_texture, i);
		size_t bw = w % block != 0 ? w + (block - w % block) : w;
		size_t bh = h % block != 0 ? h + (block - h % block) : h;
		size_t s = bw * bh;
		s *= pixel_size;
		s = Image::get_format_pixels_shifted(format, s);
		if (mip_size != static_cast<ktx_size_t>(s)) {
			if (!i) {
				ktxTexture_Destroy(ktx_texture);
				ERR_FAIL_V_MSG(Ref<Resource>(), "Unsupported padded KTX texture file.");
			}
			mipmaps = 1;
			break;
		}
		w = MAX(minw, w >> 1);
		h = MAX(minh, h >> 1);
	}

	for (uint32_t i = 0; i < mipmaps; ++i) {
		ktx_size_t mip_size = ktxTexture_GetImageSize(ktx_texture, i);
		ktx_size_t offset;
		if (ktxTexture_GetImageOffset(ktx_texture, i, 0, 0, &offset) != KTX_SUCCESS) {
			ktxTexture_Destroy(ktx_texture);
			ERR_FAIL_V_MSG(Ref<Resource>(), "Invalid KTX texture file.");
		}
		int prev_size = src_data.size();
		src_data.resize(prev_size + mip_size);
		memcpy(src_data.ptrw() + prev_size, ktxTexture_GetData(ktx_texture) + offset, mip_size);
	}

	Ref<Image> img = memnew(Image(width, height, mipmaps - 1, format, src_data));
	if (srgb) {
		img->srgb_to_linear();
	}

	if (r_error) {
		*r_error = OK;
	}

	ktxTexture_Destroy(ktx_texture);
	return img;
}

static Ref<Resource> _ktx_res_load(const String& p_path, const String& p_original_path,
	Error* r_error, bool p_use_sub_threads, float* r_progress, ResourceFormatLoader::CacheMode p_cache_mode)
{
	if (r_error) {
		*r_error = ERR_CANT_OPEN;
	}

	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ, &err);
	if (f.is_null()) {
		return Ref<Resource>();
	}

	Ref<FileAccess> fref(f);
	if (r_error) {
		*r_error = ERR_FILE_CORRUPT;
	}

	ERR_FAIL_COND_V_MSG(
		err != OK, Ref<Resource>(), "Unable to open KTX texture file '" + p_path + "'.");
	Ref<Image> img = load_from_file_access(f, r_error);
	Ref<ImageTexture> texture = ImageTexture::create_from_image(img);
	return texture;
}

static Ref<Image> _ktx_mem_loader_func(const uint8_t* p_ktx, int p_size)
{
	Ref<FileAccessMemory> f;
	f.instantiate();
	f->open_custom(p_ktx, p_size);
	Error err;
	Ref<Image> img = load_from_file_access(f, &err);
	ERR_FAIL_COND_V(err, Ref<Image>());
	return img;
}

static bool _ktx_res_handles_type(const String& p_type) { return true; }
static String _ktx_res_get_type(const String& p_path)
{
	if (p_path.has_extension("ktx") || p_path.has_extension("ktx2")) {
		return "ImageTexture";
	}
	return "";
}
static const char* const _ktx_res_exts[] = { "ktx", "ktx2", nullptr };
static Ref<ResourceFormatLoader> resource_loader_ktx;

void initialize_ktx_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::_ktx_mem_loader_func = _ktx_mem_loader_func;
	resource_loader_ktx = Ref<ResourceFormatLoader>(memnew(ResourceFormatLoader(_ktx_res_load, _ktx_res_exts, _ktx_res_handles_type, _ktx_res_get_type)));
	ResourceLoader::add_resource_format_loader(resource_loader_ktx);
}

void uninitialize_ktx_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	ResourceLoader::remove_resource_format_loader(resource_loader_ktx);
	resource_loader_ktx.unref();
}
#endif // defined(MODULE_KTX_ENABLED)

#if defined(MODULE_TGA_ENABLED)

#define TGA_IMAGE_DESCRIPTOR_ALPHA_MASK 0xf

	enum tga_type_e {
		TGA_TYPE_NO_DATA = 0,
		TGA_TYPE_INDEXED = 1,
		TGA_TYPE_RGB = 2,
		TGA_TYPE_MONOCHROME = 3,
		TGA_TYPE_RLE_INDEXED = 9,
		TGA_TYPE_RLE_RGB = 10,
		TGA_TYPE_RLE_MONOCHROME = 11
	};

	enum tga_origin_e {
		TGA_ORIGIN_BOTTOM_LEFT = 0x00,
		TGA_ORIGIN_BOTTOM_RIGHT = 0x01,
		TGA_ORIGIN_TOP_LEFT = 0x02,
		TGA_ORIGIN_TOP_RIGHT = 0x03,
		TGA_ORIGIN_SHIFT = 0x04,
		TGA_ORIGIN_MASK = 0x30
	};

	struct tga_header_s {
		uint8_t id_length = 0;
		uint8_t color_map_type = 0;
		tga_type_e image_type;

		uint16_t first_color_entry = 0;
		uint16_t color_map_length = 0;
		uint8_t color_map_depth = 0;

		uint16_t x_origin = 0;
		uint16_t y_origin = 0;
		uint16_t image_width = 0;
		uint16_t image_height = 0;
		uint8_t pixel_depth = 0;
		uint8_t image_descriptor = 0;
	};
	static Error _tga_decode_rle(const uint8_t *p_compressed_buffer, size_t p_pixel_size, uint8_t *p_uncompressed_buffer, size_t p_output_size, size_t p_input_size);
	static Error _tga_convert_to_image(Ref<Image> p_image, const uint8_t *p_buffer, const tga_header_s &p_header, const uint8_t *p_palette, const bool p_is_monochrome, size_t p_input_size);

#include "servers/display/display_server.h"

static Error _tga_decode_rle(const uint8_t *p_compressed_buffer, size_t p_pixel_size, uint8_t *p_uncompressed_buffer, size_t p_output_size, size_t p_input_size) {
	Error error;

	Vector<uint8_t> pixels;
	error = pixels.resize(p_pixel_size);
	if (error != OK) {
		return error;
	}

	uint8_t *pixels_w = pixels.ptrw();

	size_t compressed_pos = 0;
	size_t output_pos = 0;
	size_t c = 0;
	size_t count = 0;

	while (output_pos < p_output_size) {
		c = p_compressed_buffer[compressed_pos];
		compressed_pos += 1;
		count = (c & 0x7f) + 1;

		if (output_pos + count * p_pixel_size > p_output_size) {
			return ERR_PARSE_ERROR;
		}

		if (c & 0x80) {
			if (compressed_pos + p_pixel_size > p_input_size) {
				return ERR_PARSE_ERROR;
			}
			for (size_t i = 0; i < p_pixel_size; i++) {
				pixels_w[i] = p_compressed_buffer[compressed_pos];
				compressed_pos += 1;
			}
			for (size_t i = 0; i < count; i++) {
				for (size_t j = 0; j < p_pixel_size; j++) {
					p_uncompressed_buffer[output_pos + j] = pixels_w[j];
				}
				output_pos += p_pixel_size;
			}
		} else {
			if (compressed_pos + count * p_pixel_size > p_input_size) {
				return ERR_PARSE_ERROR;
			}
			count *= p_pixel_size;
			for (size_t i = 0; i < count; i++) {
				p_uncompressed_buffer[output_pos] = p_compressed_buffer[compressed_pos];
				compressed_pos += 1;
				output_pos += 1;
			}
		}
	}
	return OK;
}

static Error _tga_convert_to_image(Ref<Image> p_image, const uint8_t *p_buffer, const tga_header_s &p_header, const uint8_t *p_palette, const bool p_is_monochrome, size_t p_input_size) {
#define TGA_PUT_PIXEL(r, g, b, a) \
	int image_data_ofs = ((y * width) + x); \
	image_data_w[image_data_ofs * 4 + 0] = r; \
	image_data_w[image_data_ofs * 4 + 1] = g; \
	image_data_w[image_data_ofs * 4 + 2] = b; \
	image_data_w[image_data_ofs * 4 + 3] = a;

	uint32_t width = p_header.image_width;
	uint32_t height = p_header.image_height;
	tga_origin_e origin = static_cast<tga_origin_e>((p_header.image_descriptor & TGA_ORIGIN_MASK) >> TGA_ORIGIN_SHIFT);
	uint8_t alpha_bits = p_header.image_descriptor & TGA_IMAGE_DESCRIPTOR_ALPHA_MASK;
	uint32_t x_start;
	int32_t x_step;
	uint32_t x_end;
	uint32_t y_start;
	int32_t y_step;
	uint32_t y_end;

	if (origin == TGA_ORIGIN_TOP_LEFT || origin == TGA_ORIGIN_TOP_RIGHT) {
		y_start = 0;
		y_step = 1;
		y_end = height;
	} else {
		y_start = height - 1;
		y_step = -1;
		y_end = -1;
	}

	if (origin == TGA_ORIGIN_TOP_LEFT || origin == TGA_ORIGIN_BOTTOM_LEFT) {
		x_start = 0;
		x_step = 1;
		x_end = width;
	} else {
		x_start = width - 1;
		x_step = -1;
		x_end = -1;
	}

	Vector<uint8_t> image_data;
	image_data.resize(width * height * sizeof(uint32_t));
	uint8_t *image_data_w = image_data.ptrw();

	size_t i = 0;
	uint32_t x = x_start;
	uint32_t y = y_start;

	if (p_header.pixel_depth == 8) {
		if (p_is_monochrome) {
			while (y != y_end) {
				while (x != x_end) {
					if (i >= p_input_size) {
						return ERR_PARSE_ERROR;
					}
					uint8_t shade = p_buffer[i];

					TGA_PUT_PIXEL(shade, shade, shade, 0xff)

					x += x_step;
					i += 1;
				}
				x = x_start;
				y += y_step;
			}
		} else {
			while (y != y_end) {
				while (x != x_end) {
					if (i >= p_input_size) {
						return ERR_PARSE_ERROR;
					}
					uint8_t index = p_buffer[i];
					uint8_t r = 0x00;
					uint8_t g = 0x00;
					uint8_t b = 0x00;
					uint8_t a = 0xff;

					if (p_header.color_map_depth == 24) {
						// Due to low-high byte order, the color table must be
						// read in the same order as image data (little endian)
						r = (p_palette[(index * 3) + 2]);
						g = (p_palette[(index * 3) + 1]);
						b = (p_palette[(index * 3) + 0]);
					} else {
						return ERR_INVALID_DATA;
					}

					TGA_PUT_PIXEL(r, g, b, a)

					x += x_step;
					i += 1;
				}
				x = x_start;
				y += y_step;
			}
		}
	} else if (p_header.pixel_depth == 16) {
		while (y != y_end) {
			while (x != x_end) {
				if (i + 1 >= p_input_size) {
					return ERR_PARSE_ERROR;
				}

				// Always stored as RGBA5551
				uint8_t r = (p_buffer[i + 1] & 0x7c) << 1;
				uint8_t g = ((p_buffer[i + 1] & 0x03) << 6) | ((p_buffer[i + 0] & 0xe0) >> 2);
				uint8_t b = (p_buffer[i + 0] & 0x1f) << 3;
				uint8_t a = (p_buffer[i + 1] & 0x80) ? 0xff : 0;

				TGA_PUT_PIXEL(r, g, b, alpha_bits ? a : 0xff);

				x += x_step;
				i += 2;
			}
			x = x_start;
			y += y_step;
		}
	} else if (p_header.pixel_depth == 24) {
		while (y != y_end) {
			while (x != x_end) {
				if (i + 2 >= p_input_size) {
					return ERR_PARSE_ERROR;
				}

				uint8_t r = p_buffer[i + 2];
				uint8_t g = p_buffer[i + 1];
				uint8_t b = p_buffer[i + 0];

				TGA_PUT_PIXEL(r, g, b, 0xff)

				x += x_step;
				i += 3;
			}
			x = x_start;
			y += y_step;
		}
	} else if (p_header.pixel_depth == 32) {
		while (y != y_end) {
			while (x != x_end) {
				if (i + 3 >= p_input_size) {
					return ERR_PARSE_ERROR;
				}

				uint8_t a = p_buffer[i + 3];
				uint8_t r = p_buffer[i + 2];
				uint8_t g = p_buffer[i + 1];
				uint8_t b = p_buffer[i + 0];

				TGA_PUT_PIXEL(r, g, b, a)

				x += x_step;
				i += 4;
			}
			x = x_start;
			y += y_step;
		}
	}

	p_image->initialize_data(width, height, false, Image::FORMAT_RGBA8, image_data);

	return OK;
}

static Error _tga_load_image(Ref<Image> p_image, Ref<FileAccess> f, uint32_t p_flags, float p_scale) {
	Vector<uint8_t> src_image;
	uint64_t src_image_len = f->get_length();
	ERR_FAIL_COND_V(src_image_len == 0, ERR_FILE_CORRUPT);
	ERR_FAIL_COND_V(src_image_len < (int64_t)sizeof(tga_header_s), ERR_FILE_CORRUPT);
	src_image.resize(src_image_len);

	Error err = OK;

	tga_header_s tga_header;
	tga_header.id_length = f->get_8();
	tga_header.color_map_type = f->get_8();
	tga_header.image_type = static_cast<tga_type_e>(f->get_8());

	tga_header.first_color_entry = f->get_16();
	tga_header.color_map_length = f->get_16();
	tga_header.color_map_depth = f->get_8();

	tga_header.x_origin = f->get_16();
	tga_header.y_origin = f->get_16();
	tga_header.image_width = f->get_16();
	tga_header.image_height = f->get_16();
	tga_header.pixel_depth = f->get_8();
	tga_header.image_descriptor = f->get_8();

	bool is_encoded = (tga_header.image_type == TGA_TYPE_RLE_INDEXED || tga_header.image_type == TGA_TYPE_RLE_RGB || tga_header.image_type == TGA_TYPE_RLE_MONOCHROME);
	bool has_color_map = (tga_header.image_type == TGA_TYPE_RLE_INDEXED || tga_header.image_type == TGA_TYPE_INDEXED);
	bool is_monochrome = (tga_header.image_type == TGA_TYPE_RLE_MONOCHROME || tga_header.image_type == TGA_TYPE_MONOCHROME);

	if (tga_header.image_type == TGA_TYPE_NO_DATA) {
		err = FAILED;
	}

	uint64_t color_map_size;
	if (has_color_map) {
		if (tga_header.color_map_length > 256 || (tga_header.color_map_depth != 24) || tga_header.color_map_type != 1) {
			err = FAILED;
		}
		color_map_size = tga_header.color_map_length * (tga_header.color_map_depth >> 3);
	} else {
		if (tga_header.color_map_type) {
			err = FAILED;
		}
		color_map_size = 0;
	}

	if ((src_image_len - f->get_position()) < (tga_header.id_length + color_map_size)) {
		err = FAILED; // TGA data appears to be truncated (fewer bytes than expected).
	}

	if (tga_header.image_width <= 0 || tga_header.image_height <= 0) {
		err = FAILED;
	}

	if (!(tga_header.pixel_depth == 8 || tga_header.pixel_depth == 16 || tga_header.pixel_depth == 24 || tga_header.pixel_depth == 32)) {
		err = FAILED;
	}

	if (err == OK) {
		f->seek(f->get_position() + tga_header.id_length);

		Vector<uint8_t> palette;

		if (has_color_map) {
			err = palette.resize(color_map_size);
			if (err == OK) {
				uint8_t *palette_w = palette.ptrw();
				f->get_buffer(&palette_w[0], color_map_size);
			} else {
				return OK;
			}
		}

		uint8_t *src_image_w = src_image.ptrw();
		f->get_buffer(&src_image_w[0], src_image_len - f->get_position());

		const uint8_t *src_image_r = src_image.ptr();

		const size_t pixel_size = tga_header.pixel_depth >> 3;
		size_t buffer_size = (tga_header.image_width * tga_header.image_height) * pixel_size;

		Vector<uint8_t> uncompressed_buffer;
		uncompressed_buffer.resize(buffer_size);
		uint8_t *uncompressed_buffer_w = uncompressed_buffer.ptrw();
		const uint8_t *uncompressed_buffer_r;

		const uint8_t *buffer = nullptr;

		if (is_encoded) {
			err = _tga_decode_rle(src_image_r, pixel_size, uncompressed_buffer_w, buffer_size, src_image_len);

			if (err == OK) {
				uncompressed_buffer_r = uncompressed_buffer.ptr();
				buffer = uncompressed_buffer_r;
			}
		} else {
			buffer = src_image_r;
			buffer_size = src_image_len;
		};

		if (err == OK) {
			const uint8_t *palette_r = palette.ptr();
			err = _tga_convert_to_image(p_image, buffer, tga_header, palette_r, is_monochrome, buffer_size);
		}
	}

	return err;
}

static Ref<Image> _tga_mem_loader_func(const uint8_t *p_tga, int p_size) {
	Ref<FileAccessMemory> memfile;
	memfile.instantiate();
	Error open_memfile_error = memfile->open_custom(p_tga, p_size);
	ERR_FAIL_COND_V_MSG(open_memfile_error, Ref<Image>(), "Could not create memfile for TGA image buffer.");

	Ref<Image> img;
	img.instantiate();
	Error load_error = _tga_load_image(img, memfile, false, 1.0f);
	ERR_FAIL_COND_V_MSG(load_error, Ref<Image>(), "Failed to load TGA image.");
	return img;
}

static const char *const _tga_exts[] = { "tga", nullptr };
static Ref<ImageFormatLoader> image_loader_tga;

void initialize_tga_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::_tga_mem_loader_func = _tga_mem_loader_func;
	image_loader_tga = Ref<ImageFormatLoader>(memnew(ImageFormatLoader(_tga_load_image, _tga_exts)));
	ImageLoader::add_image_format_loader(image_loader_tga);
}

void uninitialize_tga_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	ImageLoader::remove_image_format_loader(image_loader_tga);
	image_loader_tga.unref();
}
#endif // defined(MODULE_TGA_ENABLED)

#if defined(MODULE_TINYEXR_ENABLED)

Error save_exr(const String &p_path, const Ref<Image> &p_img, bool p_grayscale, bool p_color_image, float p_max_value);
Vector<uint8_t> save_exr_buffer(const Ref<Image> &p_img, bool p_grayscale, bool p_color_image, float p_max_value);

#include "servers/display/display_server.h"
#include <cstdlib>

#include <zlib.h>
// zlib should come before including tinyexr.
#include <thirdparty/tinyexr/tinyexr.h>

static Error _tinyexr_load_image(Ref<Image> p_image, Ref<FileAccess> f, uint32_t p_flags, float p_scale) {
	Vector<uint8_t> src_image;
	uint64_t src_image_len = f->get_length();
	ERR_FAIL_COND_V(src_image_len == 0, ERR_FILE_CORRUPT);
	src_image.resize(src_image_len);

	uint8_t *w = src_image.ptrw();

	f->get_buffer(&w[0], src_image_len);

	// Re-implementation of tinyexr's LoadEXRFromMemory using Godot types to store the Image data
	// and Godot's error codes.
	// When debugging after updating the thirdparty library, check that we're still in sync with
	// their API usage in LoadEXRFromMemory.

	EXRVersion exr_version;
	EXRImage exr_image;
	EXRHeader exr_header;
	const char *err = nullptr;

	InitEXRHeader(&exr_header);

	int ret = ParseEXRVersionFromMemory(&exr_version, w, src_image_len);
	if (ret != TINYEXR_SUCCESS) {
		return ERR_FILE_CORRUPT;
	}

	ret = ParseEXRHeaderFromMemory(&exr_header, &exr_version, w, src_image_len, &err);
	if (ret != TINYEXR_SUCCESS) {
		if (err) {
			ERR_PRINT(String(err));
			FreeEXRErrorMessage(err);
		}
		return ERR_FILE_CORRUPT;
	}

	// Read HALF channel as FLOAT. (GH-13490)
	bool use_float16 = false;
	for (int i = 0; i < exr_header.num_channels; i++) {
		if (exr_header.pixel_types[i] == TINYEXR_PIXELTYPE_HALF) {
			use_float16 = true;
			exr_header.requested_pixel_types[i] = TINYEXR_PIXELTYPE_FLOAT;
		}
	}

	InitEXRImage(&exr_image);
	ret = LoadEXRImageFromMemory(&exr_image, &exr_header, w, src_image_len, &err);
	if (ret != TINYEXR_SUCCESS) {
		if (err) {
			ERR_PRINT(String(err));
			FreeEXRErrorMessage(err);
		}
		return ERR_FILE_CORRUPT;
	}

	// RGBA
	int idxR = -1;
	int idxG = -1;
	int idxB = -1;
	int idxA = -1;
	for (int c = 0; c < exr_header.num_channels; c++) {
		if (strcmp(exr_header.channels[c].name, "R") == 0) {
			idxR = c;
		} else if (strcmp(exr_header.channels[c].name, "G") == 0) {
			idxG = c;
		} else if (strcmp(exr_header.channels[c].name, "B") == 0) {
			idxB = c;
		} else if (strcmp(exr_header.channels[c].name, "A") == 0) {
			idxA = c;
		} else if (strcmp(exr_header.channels[c].name, "Y") == 0) {
			idxR = c;
			idxG = c;
			idxB = c;
		}
	}

	// EXR image data loaded, now parse it into Godot-friendly image data

	Vector<uint8_t> imgdata;
	Image::Format format;
	int output_channels = 0;

	int channel_size = use_float16 ? 2 : 4;
	if (idxA != -1) {
		imgdata.resize(exr_image.width * exr_image.height * 4 * channel_size); //RGBA
		format = use_float16 ? Image::FORMAT_RGBAH : Image::FORMAT_RGBAF;
		output_channels = 4;
	} else if (idxB != -1) {
		ERR_FAIL_COND_V(idxG == -1, ERR_FILE_CORRUPT);
		ERR_FAIL_COND_V(idxR == -1, ERR_FILE_CORRUPT);
		imgdata.resize(exr_image.width * exr_image.height * 3 * channel_size); //RGB
		format = use_float16 ? Image::FORMAT_RGBH : Image::FORMAT_RGBF;
		output_channels = 3;
	} else if (idxG != -1) {
		ERR_FAIL_COND_V(idxR == -1, ERR_FILE_CORRUPT);
		imgdata.resize(exr_image.width * exr_image.height * 2 * channel_size); //RG
		format = use_float16 ? Image::FORMAT_RGH : Image::FORMAT_RGF;
		output_channels = 2;
	} else {
		ERR_FAIL_COND_V(idxR == -1, ERR_FILE_CORRUPT);
		imgdata.resize(exr_image.width * exr_image.height * 1 * channel_size); //R
		format = use_float16 ? Image::FORMAT_RH : Image::FORMAT_RF;
		output_channels = 1;
	}

	EXRTile single_image_tile;
	int num_tiles;
	int tile_width = 0;
	int tile_height = 0;

	const EXRTile *exr_tiles;

	if (!exr_header.tiled) {
		single_image_tile.images = exr_image.images;
		single_image_tile.width = exr_image.width;
		single_image_tile.height = exr_image.height;
		single_image_tile.level_x = exr_image.width;
		single_image_tile.level_y = exr_image.height;
		single_image_tile.offset_x = 0;
		single_image_tile.offset_y = 0;

		exr_tiles = &single_image_tile;
		num_tiles = 1;
		tile_width = exr_image.width;
		tile_height = exr_image.height;
	} else {
		tile_width = exr_header.tile_size_x;
		tile_height = exr_header.tile_size_y;
		num_tiles = exr_image.num_tiles;
		exr_tiles = exr_image.tiles;
	}

	//print_line("reading format: " + Image::get_format_name(format));
	{
		uint8_t *wd = imgdata.ptrw();
		uint16_t *iw16 = (uint16_t *)wd;
		float *iw32 = (float *)wd;

		// Assume `out_rgba` have enough memory allocated.
		for (int tile_index = 0; tile_index < num_tiles; tile_index++) {
			const EXRTile &tile = exr_tiles[tile_index];

			int tw = tile.width;
			int th = tile.height;

			const float *r_channel_start = reinterpret_cast<const float *>(tile.images[idxR]);
			const float *g_channel_start = nullptr;
			const float *b_channel_start = nullptr;
			const float *a_channel_start = nullptr;

			if (idxG != -1) {
				g_channel_start = reinterpret_cast<const float *>(tile.images[idxG]);
			}
			if (idxB != -1) {
				b_channel_start = reinterpret_cast<const float *>(tile.images[idxB]);
			}
			if (idxA != -1) {
				a_channel_start = reinterpret_cast<const float *>(tile.images[idxA]);
			}

			uint16_t *first_row_w16 = iw16 + (tile.offset_y * tile_height * exr_image.width + tile.offset_x * tile_width) * output_channels;
			float *first_row_w32 = iw32 + (tile.offset_y * tile_height * exr_image.width + tile.offset_x * tile_width) * output_channels;

			for (int y = 0; y < th; y++) {
				const float *r_channel = r_channel_start + y * tile_width;
				const float *g_channel = nullptr;
				const float *b_channel = nullptr;
				const float *a_channel = nullptr;
				if (g_channel_start) {
					g_channel = g_channel_start + y * tile_width;
				}
				if (b_channel_start) {
					b_channel = b_channel_start + y * tile_width;
				}
				if (a_channel_start) {
					a_channel = a_channel_start + y * tile_width;
				}

				if (use_float16) {
					uint16_t *row_w = first_row_w16 + (y * exr_image.width * output_channels);

					for (int x = 0; x < tw; x++) {
						Color color;
						color.r = *r_channel++;
						if (g_channel) {
							color.g = *g_channel++;
						}
						if (b_channel) {
							color.b = *b_channel++;
						}
						if (a_channel) {
							color.a = *a_channel++;
						}

						if (p_flags & ImageFormatLoader::FLAG_FORCE_LINEAR) {
							color = color.srgb_to_linear();
						}

						*row_w++ = Math::make_half_float(color.r);
						if (g_channel) {
							*row_w++ = Math::make_half_float(color.g);
						}
						if (b_channel) {
							*row_w++ = Math::make_half_float(color.b);
						}
						if (a_channel) {
							*row_w++ = Math::make_half_float(color.a);
						}
					}
				} else {
					float *row_w = first_row_w32 + (y * exr_image.width * output_channels);

					for (int x = 0; x < tw; x++) {
						Color color;
						color.r = *r_channel++;
						if (g_channel) {
							color.g = *g_channel++;
						}
						if (b_channel) {
							color.b = *b_channel++;
						}
						if (a_channel) {
							color.a = *a_channel++;
						}

						if (p_flags & ImageFormatLoader::FLAG_FORCE_LINEAR) {
							color = color.srgb_to_linear();
						}

						*row_w++ = color.r;
						if (g_channel) {
							*row_w++ = color.g;
						}
						if (b_channel) {
							*row_w++ = color.b;
						}
						if (a_channel) {
							*row_w++ = color.a;
						}
					}
				}
			}
		}
	}

	p_image->set_data(exr_image.width, exr_image.height, false, format, imgdata);

	FreeEXRHeader(&exr_header);
	FreeEXRImage(&exr_image);

	return OK;
}

static Ref<Image> _tinyexr_mem_loader_func(const uint8_t *p_exr, int p_size) {
	Ref<FileAccessMemory> memfile;
	memfile.instantiate();
	Error open_memfile_error = memfile->open_custom(p_exr, p_size);
	ERR_FAIL_COND_V_MSG(open_memfile_error, Ref<Image>(), "Could not create memfile for EXR image buffer.");

	Ref<Image> img;
	img.instantiate();
	Error load_error = _tinyexr_load_image(img, memfile, false, 1.0f);
	ERR_FAIL_COND_V_MSG(load_error, Ref<Image>(), "Failed to load EXR image.");
	return img;
}

// zlib should come before including tinyexr.

static bool is_supported_format(Image::Format p_format) {
	// This is checked before anything else.
	// Mostly uncompressed formats are considered.
	switch (p_format) {
		case Image::FORMAT_RF:
		case Image::FORMAT_RGF:
		case Image::FORMAT_RGBF:
		case Image::FORMAT_RGBAF:
		case Image::FORMAT_RH:
		case Image::FORMAT_RGH:
		case Image::FORMAT_RGBH:
		case Image::FORMAT_RGBAH:
		case Image::FORMAT_R8:
		case Image::FORMAT_RG8:
		case Image::FORMAT_RGB8:
		case Image::FORMAT_RGBA8:
			return true;
		default:
			return false;
	}
}

enum SrcPixelType {
	SRC_FLOAT,
	SRC_HALF,
	SRC_BYTE,
	SRC_UNSUPPORTED
};

static SrcPixelType get_source_pixel_type(Image::Format p_format) {
	switch (p_format) {
		case Image::FORMAT_RF:
		case Image::FORMAT_RGF:
		case Image::FORMAT_RGBF:
		case Image::FORMAT_RGBAF:
			return SRC_FLOAT;
		case Image::FORMAT_RH:
		case Image::FORMAT_RGH:
		case Image::FORMAT_RGBH:
		case Image::FORMAT_RGBAH:
			return SRC_HALF;
		case Image::FORMAT_R8:
		case Image::FORMAT_RG8:
		case Image::FORMAT_RGB8:
		case Image::FORMAT_RGBA8:
			return SRC_BYTE;
		default:
			return SRC_UNSUPPORTED;
	}
}

static int get_target_pixel_type(Image::Format p_format) {
	switch (p_format) {
		case Image::FORMAT_RF:
		case Image::FORMAT_RGF:
		case Image::FORMAT_RGBF:
		case Image::FORMAT_RGBAF:
			return TINYEXR_PIXELTYPE_FLOAT;
		case Image::FORMAT_RH:
		case Image::FORMAT_RGH:
		case Image::FORMAT_RGBH:
		case Image::FORMAT_RGBAH:
		// EXR doesn't support 8-bit channels so in that case we'll convert
		case Image::FORMAT_R8:
		case Image::FORMAT_RG8:
		case Image::FORMAT_RGB8:
		case Image::FORMAT_RGBA8:
			return TINYEXR_PIXELTYPE_HALF;
		default:
			return -1;
	}
}

static int get_pixel_type_size(int p_pixel_type) {
	switch (p_pixel_type) {
		case TINYEXR_PIXELTYPE_HALF:
			return 2;
		case TINYEXR_PIXELTYPE_FLOAT:
			return 4;
	}
	return -1;
}

static int get_channel_count(Image::Format p_format) {
	switch (p_format) {
		case Image::FORMAT_RF:
		case Image::FORMAT_RH:
		case Image::FORMAT_R8:
			return 1;
		case Image::FORMAT_RGF:
		case Image::FORMAT_RGH:
		case Image::FORMAT_RG8:
			return 2;
		case Image::FORMAT_RGBF:
		case Image::FORMAT_RGBH:
		case Image::FORMAT_RGB8:
			return 3;
		case Image::FORMAT_RGBAF:
		case Image::FORMAT_RGBAH:
		case Image::FORMAT_RGBA8:
			return 4;
		default:
			return -1;
	}
}

Vector<uint8_t> save_exr_buffer(const Ref<Image> &p_img, bool p_grayscale, bool p_color_image, float p_max_value) {
	Image::Format format = p_img->get_format();

	if (!is_supported_format(format)) {
		// Format not supported
		print_error("Image format not supported for saving as EXR. Consider saving as PNG.");

		return Vector<uint8_t>();
	}

	EXRHeader header;
	InitEXRHeader(&header);

	EXRImage image;
	InitEXRImage(&image);

	const int max_channels = 4;

	// Godot does not support more than 4 channels,
	// so we can preallocate header infos on the stack and use only the subset we need
	PackedByteArray channels[max_channels];
	unsigned char *channels_ptrs[max_channels];
	EXRChannelInfo channel_infos[max_channels];
	int pixel_types[max_channels];
	int requested_pixel_types[max_channels] = { -1 };

	// Gimp and Blender are a bit annoying so order of channels isn't straightforward.
	const int channel_mappings[4][4] = {
		{ 0 }, // R
		{ 1, 0 }, // GR
		{ 2, 1, 0 }, // BGR
		{ 3, 2, 1, 0 } // ABGR
	};

	int channel_count = get_channel_count(format);
	ERR_FAIL_COND_V(channel_count < 0, Vector<uint8_t>());
	ERR_FAIL_COND_V(p_grayscale && channel_count != 1, Vector<uint8_t>());

	int target_pixel_type = get_target_pixel_type(format);
	ERR_FAIL_COND_V(target_pixel_type < 0, Vector<uint8_t>());
	int target_pixel_type_size = get_pixel_type_size(target_pixel_type);
	ERR_FAIL_COND_V(target_pixel_type_size < 0, Vector<uint8_t>());
	SrcPixelType src_pixel_type = get_source_pixel_type(format);
	ERR_FAIL_COND_V(src_pixel_type == SRC_UNSUPPORTED, Vector<uint8_t>());
	const int pixel_count = p_img->get_width() * p_img->get_height();

	const int *channel_mapping = channel_mappings[channel_count - 1];

	{
		PackedByteArray src_data = p_img->get_data();
		const uint8_t *src_r = src_data.ptr();

		for (int channel_index = 0; channel_index < channel_count; ++channel_index) {
			// De-interleave channels

			PackedByteArray &dst = channels[channel_index];
			dst.resize(pixel_count * target_pixel_type_size);

			uint8_t *dst_w = dst.ptrw();

			if (src_pixel_type == SRC_FLOAT && target_pixel_type == TINYEXR_PIXELTYPE_FLOAT) {
				// Note: we don't save mipmaps
				CRASH_COND(src_data.size() < pixel_count * channel_count * target_pixel_type_size);

				const float *src_rp = (float *)src_r;
				float *dst_wp = (float *)dst_w;

				for (int i = 0; i < pixel_count; ++i) {
					float src_float = src_rp[channel_index + i * channel_count];
					if (p_max_value >= 0.f) {
						src_float = fmin(p_max_value, src_float);
					}
					if (p_color_image) {
						src_float = fmax(0.f, src_float);
					}
					dst_wp[i] = src_float;
				}

			} else if (src_pixel_type == SRC_HALF && target_pixel_type == TINYEXR_PIXELTYPE_HALF) {
				CRASH_COND(src_data.size() < pixel_count * channel_count * target_pixel_type_size);

				const uint16_t *src_rp = (uint16_t *)src_r;
				uint16_t *dst_wp = (uint16_t *)dst_w;

				for (int i = 0; i < pixel_count; ++i) {
					int src_rp_index = channel_index + i * channel_count;
					if (p_max_value >= 0.f || p_color_image) {
						float src_float = Math::halfptr_to_float(src_rp + src_rp_index);
						if (p_max_value >= 0.f) {
							src_float = fmin(p_max_value, src_float);
						}
						if (p_color_image) {
							src_float = fmax(0.f, src_float);
						}
						dst_wp[i] = Math::make_half_float(src_float);
					} else {
						dst_wp[i] = src_rp[src_rp_index];
					}
				}

			} else if (src_pixel_type == SRC_BYTE && target_pixel_type == TINYEXR_PIXELTYPE_HALF) {
				CRASH_COND(src_data.size() < pixel_count * channel_count);

				const uint8_t *src_rp = (uint8_t *)src_r;
				uint16_t *dst_wp = (uint16_t *)dst_w;

				for (int i = 0; i < pixel_count; ++i) {
					float src_float = src_rp[channel_index + i * channel_count] / 255.f;
					if (p_max_value >= 0.f) {
						src_float = fmin(p_max_value, src_float);
					}
					dst_wp[i] = Math::make_half_float(src_float);
				}

			} else {
				CRASH_NOW();
			}

			int remapped_index = channel_mapping[channel_index];

			channels_ptrs[remapped_index] = dst_w;

			// No conversion
			pixel_types[remapped_index] = target_pixel_type;
			requested_pixel_types[remapped_index] = target_pixel_type;

			// Write channel name
			if (p_grayscale) {
				channel_infos[remapped_index].name[0] = 'Y';
				channel_infos[remapped_index].name[1] = '\0';
			} else {
				const char *rgba = "RGBA";
				channel_infos[remapped_index].name[0] = rgba[channel_index];
				channel_infos[remapped_index].name[1] = '\0';
			}
		}
	}

	image.images = channels_ptrs;
	image.num_channels = channel_count;
	image.width = p_img->get_width();
	image.height = p_img->get_height();

	header.num_channels = image.num_channels;
	header.channels = channel_infos;
	header.pixel_types = pixel_types;
	header.requested_pixel_types = requested_pixel_types;
	header.compression_type = TINYEXR_COMPRESSIONTYPE_PIZ;

	unsigned char *mem = nullptr;
	const char *err = nullptr;

	size_t bytes = SaveEXRImageToMemory(&image, &header, &mem, &err);
	if (err && *err != OK) {
		return Vector<uint8_t>();
	}
	Vector<uint8_t> buffer;
	buffer.resize(bytes);
	memcpy(buffer.ptrw(), mem, bytes);
	free(mem);
	return buffer;
}

Error save_exr(const String &p_path, const Ref<Image> &p_img, bool p_grayscale, bool p_color_image, float p_max_value) {
	const Vector<uint8_t> buffer = save_exr_buffer(p_img, p_grayscale, p_color_image, p_max_value);
	if (buffer.is_empty()) {
		print_error(String("Saving EXR failed."));
		return ERR_FILE_CANT_WRITE;
	} else {
		Ref<FileAccess> ref = FileAccess::open(p_path, FileAccess::WRITE);
		ERR_FAIL_COND_V(ref.is_null(), ERR_FILE_CANT_WRITE);
		ref->store_buffer(buffer.ptr(), buffer.size());
	}

	return OK;
}

static const char *const _exr_exts[] = { "exr", nullptr };
static Ref<ImageFormatLoader> image_loader_tinyexr;

void initialize_tinyexr_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::_exr_mem_loader_func = _tinyexr_mem_loader_func;
	image_loader_tinyexr = Ref<ImageFormatLoader>(memnew(ImageFormatLoader(_tinyexr_load_image, _exr_exts)));
	ImageLoader::add_image_format_loader(image_loader_tinyexr);

	Image::save_exr_func = save_exr;
	Image::save_exr_buffer_func = save_exr_buffer;
}

void uninitialize_tinyexr_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	ImageLoader::remove_image_format_loader(image_loader_tinyexr);
	image_loader_tinyexr.unref();

	Image::save_exr_func = nullptr;
}
#endif // defined(MODULE_TINYEXR_ENABLED)

#if defined(MODULE_WEBP_ENABLED)
#include <webp/decode.h>
#include "servers/display/display_server.h"
#include <webp/encode.h>

namespace WebPCommon {
// Given an image, pack this data into a WebP file.
Vector<uint8_t> _webp_lossy_pack(const Ref<Image> &p_image, float p_quality);
Vector<uint8_t> _webp_lossless_pack(const Ref<Image> &p_image);
// Helper function for those above.
Vector<uint8_t> _webp_packer(const Ref<Image> &p_image, float p_quality, bool p_lossless);
// Given a WebP file, unpack it into an image.
Ref<Image> _webp_unpack(const Vector<uint8_t> &p_buffer);
Error webp_load_image_from_buffer(Image *p_image, const uint8_t *p_buffer, int p_buffer_len);
} //namespace WebPCommon

static Ref<Image> _webp_mem_loader_func(const uint8_t* p_webp_data, int p_size)
{
	Ref<Image> img;
	img.instantiate();
	Error err = WebPCommon::webp_load_image_from_buffer(img.ptr(), p_webp_data, p_size);
	ERR_FAIL_COND_V(err, Ref<Image>());
	return img;
}

static Error _webp_load_image(Ref<Image> p_image, Ref<FileAccess> f, uint32_t p_flags, float p_scale)
{
	Vector<uint8_t> src_image;
	uint64_t src_image_len = f->get_length();
	ERR_FAIL_COND_V(src_image_len == 0, ERR_FILE_CORRUPT);
	src_image.resize(src_image_len);
	uint8_t* w = src_image.ptrw();
	f->get_buffer(&w[0], src_image_len);
	return WebPCommon::webp_load_image_from_buffer(p_image.ptr(), w, src_image_len);
}
static const char *const _webp_exts[] = { "webp", nullptr };

Vector<uint8_t> WebPCommon::_webp_lossless_pack(const Ref<Image>& p_image)
{
	return Vector<uint8_t>();
}

Vector<uint8_t> WebPCommon::_webp_packer(
	const Ref<Image>& p_image, float p_quality, bool p_lossless)
{
	return Vector<uint8_t>();
}

namespace WebPCommon
{
Vector<uint8_t> _webp_lossy_pack(const Ref<Image>& p_image, float p_quality)
{
	ERR_FAIL_COND_V(p_image.is_null() || p_image->is_empty(), Vector<uint8_t>());

	return _webp_packer(p_image, CLAMP(p_quality * 100.0f, 0.0f, 100.0f), false);
}

Ref<Image> _webp_unpack(const Vector<uint8_t>& p_buffer)
{
	int size = p_buffer.size();
	ERR_FAIL_COND_V(size <= 0, Ref<Image>());
	const uint8_t* r = p_buffer.ptr();

	// A WebP file uses a RIFF header, which starts with "RIFF____WEBP".
	ERR_FAIL_COND_V(r[0] != 'R' || r[1] != 'I' || r[2] != 'F' || r[3] != 'F' || r[8] != 'W' ||
						r[9] != 'E' || r[10] != 'B' || r[11] != 'P',
		Ref<Image>());
	WebPBitstreamFeatures features;
	if (WebPGetFeatures(r, size, &features) != VP8_STATUS_OK) {
		ERR_FAIL_V_MSG(Ref<Image>(), "Error unpacking WebP image.");
	}

	Vector<uint8_t> dst_image;
	int datasize = features.width * features.height * (features.has_alpha ? 4 : 3);
	dst_image.resize(datasize);

	uint8_t* dst_w = dst_image.ptrw();

	bool errdec = false;
	if (features.has_alpha) {
		errdec = WebPDecodeRGBAInto(r, size, dst_w, datasize, 4 * features.width) == nullptr;
	}
	else {
		errdec = WebPDecodeRGBInto(r, size, dst_w, datasize, 3 * features.width) == nullptr;
	}

	ERR_FAIL_COND_V_MSG(errdec, Ref<Image>(), "Failed decoding WebP image.");

	Ref<Image> img = memnew(Image(features.width, features.height, false,
		features.has_alpha ? Image::FORMAT_RGBA8 : Image::FORMAT_RGB8, dst_image));
	return img;
}

Error webp_load_image_from_buffer(Image* p_image, const uint8_t* p_buffer, int p_buffer_len)
{
	ERR_FAIL_NULL_V(p_image, ERR_INVALID_PARAMETER);

	WebPBitstreamFeatures features;
	if (WebPGetFeatures(p_buffer, p_buffer_len, &features) != VP8_STATUS_OK) {
		ERR_FAIL_V(ERR_FILE_CORRUPT);
	}

	Vector<uint8_t> dst_image;
	int datasize = features.width * features.height * (features.has_alpha ? 4 : 3);
	dst_image.resize(datasize);
	uint8_t* dst_w = dst_image.ptrw();

	bool errdec = false;
	if (features.has_alpha) {
		errdec = WebPDecodeRGBAInto(p_buffer, p_buffer_len, dst_w, datasize, 4 * features.width) ==
				 nullptr;
	}
	else {
		errdec = WebPDecodeRGBInto(p_buffer, p_buffer_len, dst_w, datasize, 3 * features.width) ==
				 nullptr;
	}

	ERR_FAIL_COND_V_MSG(errdec, ERR_FILE_CORRUPT, "Failed decoding WebP image.");

	p_image->set_data(features.width, features.height, false,
		features.has_alpha ? Image::FORMAT_RGBA8 : Image::FORMAT_RGB8, dst_image);

	return OK;
}
} // namespace WebPCommon

static Vector<uint8_t> _webp_save_image_to_buffer(
	const Ref<Image>& p_img, const bool p_lossy, const float p_quality)
{
	if (p_lossy) {
		return WebPCommon::_webp_lossy_pack(p_img, p_quality);
	}
	return WebPCommon::_webp_lossless_pack(p_img);
}

static Error _webp_save_image(
	const String& p_path, const Ref<Image>& p_img, const bool p_lossy, const float p_quality)
{
	Vector<uint8_t> buffer = _webp_save_image_to_buffer(p_img, p_lossy, p_quality);
	Error err;
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE, &err);
	ERR_FAIL_COND_V_MSG(err, err, vformat("Can't save WebP at path: '%s'.", p_path));
	file->store_buffer(buffer.ptr(), buffer.size());
	if (file->get_error() != OK && file->get_error() != ERR_FILE_EOF) {
		return ERR_CANT_CREATE;
	}
	return OK;
}

static Error _webp_save_resource(
	const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags)
{
	Ref<ImageTexture> texture = p_resource;
	ERR_FAIL_COND_V_MSG(texture.is_null(), ERR_INVALID_PARAMETER, "Can't save invalid texture as WebP.");
	ERR_FAIL_COND_V_MSG(!texture->get_width(), ERR_INVALID_PARAMETER, "Can't save empty texture as WebP.");
	return _webp_save_image(p_path, texture->get_image(), false, 0.75f);
}

static Ref<ImageFormatLoader> image_loader_webp;
static Ref<ResourceFormatSaver> resource_saver_webp;

void initialize_webp_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::_webp_mem_loader_func = _webp_mem_loader_func;
	Image::webp_lossy_packer = WebPCommon::_webp_lossy_pack;
	Image::webp_lossless_packer = WebPCommon::_webp_lossless_pack;
	Image::webp_unpacker = WebPCommon::_webp_unpack;
	image_loader_webp = Ref<ImageFormatLoader>(memnew(ImageFormatLoader(_webp_load_image, _webp_exts)));
	ImageLoader::add_image_format_loader(image_loader_webp);

	Image::save_webp_func = &_webp_save_image;
	Image::save_webp_buffer_func = &_webp_save_image_to_buffer;
	resource_saver_webp = Ref<ResourceFormatSaver>(memnew(ResourceFormatSaver(_webp_save_resource)));
	ResourceSaver::add_resource_format_saver(resource_saver_webp);
}

void uninitialize_webp_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	ImageLoader::remove_image_format_loader(image_loader_webp);
	image_loader_webp.unref();

	ResourceSaver::remove_resource_format_saver(resource_saver_webp);
	resource_saver_webp.unref();
}
#endif // defined(MODULE_WEBP_ENABLED)


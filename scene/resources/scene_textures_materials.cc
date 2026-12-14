/**************************************************************************/
/*  scene_textures_materials.cc                                           */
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
// AtlasTexture
// ---------------------------------------------------------------------------

AtlasTexture::AnimData* AtlasTexture::_ensure_anim()
{
	if (!anim) {
		anim = memnew(AnimData);
		tuple_get<4>(*anim) = 1;
		tuple_get<8>(*anim) = 1.0f;
		tuple_get<3>(*anim).resize(MAX_FRAMES);
		for (uint32_t i = 0; i < MAX_FRAMES; i++) {
			tuple_get<3>(*anim)[i].second = 1.0f;
		}
		if (Renderer::is_initialized()) {
			tuple_get<1>(*anim) = Renderer::texture_2d_placeholder_create();
			tuple_get<2>(*anim) = Renderer::texture_proxy_create(tuple_get<1>(*anim));
		}
	}
	return anim;
}

void AtlasTexture::_update_proxy() const
{
	if (!anim) {
		return;
	}

	RWLockWrite w(tuple_get<0>(*anim));

	if (tuple_get<2>(*anim).is_null() && Renderer::is_initialized()) {
		tuple_get<1>(*anim) = Renderer::texture_2d_placeholder_create();
		tuple_get<2>(*anim) = Renderer::texture_proxy_create(tuple_get<1>(*anim));
	}

	float delta;
	if (tuple_get<10>(*anim) == 0) {
		delta = 0;
		tuple_get<10>(*anim) = OS::get_ticks_usec();
	}
	else {
		uint64_t ticks = OS::get_ticks_usec();
		delta = float(double(ticks - tuple_get<10>(*anim)) / 1000000.0);
		tuple_get<10>(*anim) = ticks;
	}

	tuple_get<9>(*anim) += delta;

	float speed = tuple_get<8>(*anim) == 0 ? 0 : std::abs(1.0f / tuple_get<8>(*anim));

	int iter_max = tuple_get<4>(*anim);
	while (iter_max && !tuple_get<6>(*anim)) {
		float frame_limit = tuple_get<3>(*anim)[tuple_get<5>(*anim)].second * speed;

		if (tuple_get<9>(*anim) > frame_limit) {
			if (tuple_get<8>(*anim) > 0.0f) {
				tuple_get<5>(*anim)++;
			}
			else {
				tuple_get<5>(*anim)--;
			}
			if (tuple_get<5>(*anim) >= tuple_get<4>(*anim)) {
				if (tuple_get<7>(*anim)) {
					tuple_get<5>(*anim) = tuple_get<4>(*anim) - 1;
				}
				else {
					tuple_get<5>(*anim) = 0;
				}
			}
			else if (tuple_get<5>(*anim) < 0) {
				if (tuple_get<7>(*anim)) {
					tuple_get<5>(*anim) = 0;
				}
				else {
					tuple_get<5>(*anim) = tuple_get<4>(*anim) - 1;
				}
			}
			tuple_get<9>(*anim) -= frame_limit;
		}
		else {
			break;
		}
		iter_max--;
	}

	if (tuple_get<2>(*anim).is_valid() && tuple_get<3>(*anim)[tuple_get<5>(*anim)].first.is_valid()) {
		Renderer::texture_proxy_update(
			tuple_get<2>(*anim), tuple_get<3>(*anim)[tuple_get<5>(*anim)].first->get_rid());
	}
}

void AtlasTexture::set_frames(int p_frames)
{
	ERR_FAIL_COND(p_frames < 1 || p_frames > MAX_FRAMES);
	AnimData* ad = _ensure_anim();
	RWLockWrite w(tuple_get<0>(*ad));
	tuple_get<4>(*ad) = p_frames;
	if (tuple_get<5>(*ad) >= tuple_get<4>(*ad)) {
		tuple_get<5>(*ad) = tuple_get<4>(*ad) - 1;
	}
}

int AtlasTexture::get_frames() const { return anim ? tuple_get<4>(*anim) : 0; }

void AtlasTexture::set_current_frame(int p_frame)
{
	AnimData* ad = _ensure_anim();
	ERR_FAIL_COND(p_frame < 0 || p_frame >= tuple_get<4>(*ad));
	RWLockWrite w(tuple_get<0>(*ad));
	tuple_get<5>(*ad) = p_frame;
	tuple_get<9>(*ad) = 0;
}

int AtlasTexture::get_current_frame() const { return anim ? tuple_get<5>(*anim) : 0; }

void AtlasTexture::set_pause(bool p_pause)
{
	AnimData* ad = _ensure_anim();
	RWLockWrite w(tuple_get<0>(*ad));
	tuple_get<6>(*ad) = p_pause;
}

bool AtlasTexture::get_pause() const { return anim ? tuple_get<6>(*anim) : false; }

void AtlasTexture::set_one_shot(bool p_one_shot)
{
	AnimData* ad = _ensure_anim();
	RWLockWrite w(tuple_get<0>(*ad));
	tuple_get<7>(*ad) = p_one_shot;
}

bool AtlasTexture::get_one_shot() const { return anim ? tuple_get<7>(*anim) : false; }

void AtlasTexture::set_frame_texture(int p_frame, const Ref<Texture2D>& p_texture)
{
	ERR_FAIL_COND(p_texture == this);
	ERR_FAIL_INDEX(p_frame, MAX_FRAMES);
	AnimData* ad = _ensure_anim();
	RWLockWrite w(tuple_get<0>(*ad));
	tuple_get<3>(*ad)[p_frame].first = p_texture;
}

Ref<Texture2D> AtlasTexture::get_frame_texture(int p_frame) const
{
	ERR_FAIL_INDEX_V(p_frame, MAX_FRAMES, Ref<Texture2D>());
	if (!anim) {
		return Ref<Texture2D>();
	}
	RWLockRead r(tuple_get<0>(*anim));
	return tuple_get<3>(*anim)[p_frame].first;
}

void AtlasTexture::set_frame_duration(int p_frame, float p_duration)
{
	ERR_FAIL_INDEX(p_frame, MAX_FRAMES);
	AnimData* ad = _ensure_anim();
	RWLockWrite w(tuple_get<0>(*ad));
	tuple_get<3>(*ad)[p_frame].second = p_duration;
}

float AtlasTexture::get_frame_duration(int p_frame) const
{
	ERR_FAIL_INDEX_V(p_frame, MAX_FRAMES, 0);
	if (!anim) {
		return 0;
	}
	RWLockRead r(tuple_get<0>(*anim));
	return tuple_get<3>(*anim)[p_frame].second;
}

void AtlasTexture::set_speed_scale(float p_scale)
{
	ERR_FAIL_COND(p_scale < -1000 || p_scale >= 1000);
	AnimData* ad = _ensure_anim();
	RWLockWrite w(tuple_get<0>(*ad));
	tuple_get<8>(*ad) = p_scale;
}

float AtlasTexture::get_speed_scale() const { return anim ? tuple_get<8>(*anim) : 1.0f; }

int AtlasTexture::get_width() const
{
	if (anim) {
		RWLockRead r(tuple_get<0>(*anim));
		if (tuple_get<3>(*anim)[tuple_get<5>(*anim)].first.is_null()) {
			return 1;
		}
		return tuple_get<3>(*anim)[tuple_get<5>(*anim)].first->get_width();
	}

	if (rounded_region.size.width == 0) {
		if (atlas.is_valid()) {
			return atlas->get_width();
		}
		return 1;
	}
	else {
		return rounded_region.size.width + margin.size.width;
	}
}

int AtlasTexture::get_height() const
{
	if (anim) {
		RWLockRead r(tuple_get<0>(*anim));
		if (tuple_get<3>(*anim)[tuple_get<5>(*anim)].first.is_null()) {
			return 1;
		}
		return tuple_get<3>(*anim)[tuple_get<5>(*anim)].first->get_height();
	}

	if (rounded_region.size.height == 0) {
		if (atlas.is_valid()) {
			return atlas->get_height();
		}
		return 1;
	}
	else {
		return rounded_region.size.height + margin.size.height;
	}
}

RID AtlasTexture::get_rid() const
{
	if (anim) {
		_update_proxy();
		return tuple_get<2>(*anim);
	}

	if (atlas.is_valid()) {
		return atlas->get_rid();
	}

	return RID();
}

bool AtlasTexture::has_alpha() const
{
	if (anim) {
		RWLockRead r(tuple_get<0>(*anim));
		if (tuple_get<3>(*anim)[tuple_get<5>(*anim)].first.is_null()) {
			return false;
		}
		return tuple_get<3>(*anim)[tuple_get<5>(*anim)].first->has_alpha();
	}

	if (atlas.is_valid()) {
		return atlas->has_alpha();
	}

	return false;
}

void AtlasTexture::set_atlas(const Ref<Texture2D>& p_atlas)
{
	ERR_FAIL_COND(p_atlas == this);
	if (atlas == p_atlas) {
		return;
	}
	atlas = p_atlas;
	emit_changed();
}

Ref<Texture2D> AtlasTexture::get_atlas() const { return atlas; }

void AtlasTexture::set_region(const Rect2& p_region)
{
	if (region == p_region) {
		return;
	}
	region = p_region;
	rounded_region = Rect2(p_region.position, p_region.size.floor());
	emit_changed();
}

Rect2 AtlasTexture::get_region() const { return region; }

void AtlasTexture::set_margin(const Rect2& p_margin)
{
	if (margin == p_margin) {
		return;
	}
	margin = p_margin;
	emit_changed();
}

Rect2 AtlasTexture::get_margin() const { return margin; }

void AtlasTexture::set_filter_clip(const bool p_enable)
{
	filter_clip = p_enable;
	emit_changed();
}

bool AtlasTexture::has_filter_clip() const { return filter_clip; }

Rect2 AtlasTexture::_get_region_rect() const
{
	Rect2 rc = rounded_region;
	if (atlas.is_valid()) {
		if (rc.size.width == 0) {
			rc.size.width = atlas->get_width();
		}
		if (rc.size.height == 0) {
			rc.size.height = atlas->get_height();
		}
	}
	return rc;
}

void AtlasTexture::draw(
	RID p_canvas_item, const Point2& p_pos, const Color& p_modulate, bool p_transpose) const
{
	if (anim) {
		Texture2D::draw(p_canvas_item, p_pos, p_modulate, p_transpose);
		return;
	}

	if (atlas.is_null()) {
		return;
	}
	const Rect2 rc = _get_region_rect();
	atlas->draw_rect_region(p_canvas_item, Rect2(p_pos + margin.position, rc.size), rc, p_modulate,
		p_transpose, filter_clip);
}

void AtlasTexture::draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile,
	const Color& p_modulate, bool p_transpose) const
{
	if (anim) {
		Texture2D::draw_rect(p_canvas_item, p_rect, p_tile, p_modulate, p_transpose);
		return;
	}

	if (atlas.is_null()) {
		return;
	}

	Rect2 src_rect = Rect2(0, 0, get_width(), get_height());

	Rect2 dr;
	Rect2 src_c;
	if (get_rect_region(p_rect, src_rect, dr, src_c)) {
		atlas->draw_rect_region(p_canvas_item, dr, src_c, p_modulate, p_transpose, filter_clip);
	}
}

void AtlasTexture::draw_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
	const Color& p_modulate, bool p_transpose, bool p_clip_uv) const
{
	if (anim) {
		Texture2D::draw_rect_region(
			p_canvas_item, p_rect, p_src_rect, p_modulate, p_transpose, p_clip_uv);
		return;
	}

	if (atlas.is_null()) {
		return;
	}

	Rect2 dr;
	Rect2 src_c;
	if (get_rect_region(p_rect, p_src_rect, dr, src_c)) {
		atlas->draw_rect_region(p_canvas_item, dr, src_c, p_modulate, p_transpose, filter_clip);
	}
}

bool AtlasTexture::get_rect_region(
	const Rect2& p_rect, const Rect2& p_src_rect, Rect2& r_rect, Rect2& r_src_rect) const
{
	if (anim) {
		return Texture2D::get_rect_region(p_rect, p_src_rect, r_rect, r_src_rect);
	}

	if (atlas.is_null()) {
		return false;
	}

	Rect2 src = p_src_rect;
	if (src.size == Size2()) {
		src.size = rounded_region.size;
	}
	if (src.size == Size2() && atlas.is_valid()) {
		src.size = atlas->get_size();
	}
	Vector2 scale = p_rect.size / src.size;

	src.position += (rounded_region.position - margin.position);
	Rect2 src_clipped = _get_region_rect().intersection(src);
	if (src_clipped.size == Size2()) {
		return false;
	}

	Vector2 ofs = (src_clipped.position - src.position);
	if (scale.x < 0) {
		ofs.x += (src_clipped.size.x - src.size.x);
	}
	if (scale.y < 0) {
		ofs.y += (src_clipped.size.y - src.size.y);
	}

	r_rect = Rect2(p_rect.position + ofs * scale, src_clipped.size * scale);
	r_src_rect = src_clipped;
	return true;
}

bool AtlasTexture::is_pixel_opaque(int p_x, int p_y) const
{
	if (anim) {
		RWLockRead r(tuple_get<0>(*anim));
		if (tuple_get<3>(*anim)[tuple_get<5>(*anim)].first.is_valid()) {
			return tuple_get<3>(*anim)[tuple_get<5>(*anim)].first->is_pixel_opaque(p_x, p_y);
		}
		return true;
	}

	if (atlas.is_null()) {
		return true;
	}

	int x = p_x + rounded_region.position.x - margin.position.x;
	int y = p_y + rounded_region.position.y - margin.position.y;

	// Margin edge may outside of atlas.
	if (x < 0 || x >= atlas->get_width()) {
		return false;
	}
	if (y < 0 || y >= atlas->get_height()) {
		return false;
	}

	return atlas->is_pixel_opaque(x, y);
}

Ref<Image> AtlasTexture::get_image() const
{
	if (anim) {
		RWLockRead r(tuple_get<0>(*anim));
		if (tuple_get<3>(*anim)[tuple_get<5>(*anim)].first.is_null()) {
			return Ref<Image>();
		}
		return tuple_get<3>(*anim)[tuple_get<5>(*anim)].first->get_image();
	}

	if (atlas.is_null()) {
		return Ref<Image>();
	}

	const Ref<Image>& atlas_image = atlas->get_image();
	if (atlas_image.is_null()) {
		return Ref<Image>();
	}

	return atlas_image->get_region(_get_region_rect());
}

AtlasTexture::~AtlasTexture()
{
	if (anim) {
		if (Renderer::data) {
			if (tuple_get<2>(*anim).is_valid()) {
				Renderer::free_rid(tuple_get<2>(*anim));
			}
			if (tuple_get<1>(*anim).is_valid()) {
				Renderer::free_rid(tuple_get<1>(*anim));
			}
		}
		memdelete(anim);
	}
}

// ---------------------------------------------------------------------------
// ImageTexture
// ---------------------------------------------------------------------------

#ifdef MODULE_SVG_ENABLED
#endif

Mutex ImageTexture::svg_mutex;
HashMap<double, ImageTexture::ScalingLevel> ImageTexture::scaling_levels;

void ImageTexture::reference_scaling_level(double p_scale)
{
	uint32_t oversampling = CLAMP(p_scale, 0.1, 100.0) * 64;
	if (oversampling == 64) {
		return;
	}
	double scale = double(oversampling) / 64.0;

	MutexLock lock(svg_mutex);
	ScalingLevel* sl = scaling_levels.getptr(scale);
	if (sl) {
		sl->second++;
	}
	else {
		scaling_levels.insert(scale, ScalingLevel({}, 1));
	}
}

void ImageTexture::unreference_scaling_level(double p_scale)
{
	uint32_t oversampling = CLAMP(p_scale, 0.1, 100.0) * 64;
	if (oversampling == 64) {
		return;
	}
	double scale = double(oversampling) / 64.0;

	MutexLock lock(svg_mutex);
	ScalingLevel* sl = scaling_levels.getptr(scale);
	if (sl) {
		sl->second--;
		if (sl->second == 0) {
			for (ImageTexture* tx : sl->first) {
				tx->_svg_remove_scale(scale);
			}
			sl->first.clear();
			scaling_levels.erase(scale);
		}
	}
}

ImageTexture::SVGData* ImageTexture::_ensure_svg_data()
{
	if (!svg_data) {
		svg_data = memnew(SVGData);
		tuple_get<1>(*svg_data) = 1.0f;
		tuple_get<2>(*svg_data) = 1.0f;
	}
	return svg_data;
}

void ImageTexture::_svg_remove_scale(double p_scale)
{
	if (!svg_data || Math::is_equal_approx(p_scale, 1.0)) {
		return;
	}

	RID* rid = tuple_get<6>(*svg_data).getptr(p_scale);
	if (rid) {
		if (rid->is_valid()) {
			Renderer::free_rid(*rid);
		}
		tuple_get<6>(*svg_data).erase(p_scale);
	}
}

RID ImageTexture::_svg_ensure_scale(double p_scale) const
{
	if (!svg_data) {
		return RID();
	}

	uint32_t oversampling = CLAMP(p_scale, 0.1, 100.0) * 64;
	if (oversampling == 64) {
		if (tuple_get<5>(*svg_data).is_null()) {
			tuple_get<5>(*svg_data) = _svg_load_at_scale(p_scale, true);
		}
		return tuple_get<5>(*svg_data);
	}
	double scale = double(oversampling) / 64.0;

	RID* rid = tuple_get<6>(*svg_data).getptr(scale);
	if (rid) {
		return *rid;
	}

	MutexLock lock(svg_mutex);
	ScalingLevel* sl = scaling_levels.getptr(scale);
	ERR_FAIL_NULL_V_MSG(sl, RID(), "Invalid scaling level");
	sl->first.insert(const_cast<ImageTexture*>(this));

	RID new_rid = _svg_load_at_scale(scale, false);
	tuple_get<6>(*svg_data)[scale] = new_rid;
	return new_rid;
}

RID ImageTexture::_svg_load_at_scale(double p_scale, bool p_set_size) const
{
	if (!svg_data) {
		return RID();
	}

	Ref<Image> img;
	img.instantiate();
#ifdef MODULE_SVG_ENABLED
	const bool upsample = !Math::is_equal_approx(
		Math::round(p_scale * tuple_get<1>(*svg_data)), p_scale * tuple_get<1>(*svg_data));

	Error err = ImageLoader::create_image_from_string(
		img, tuple_get<0>(*svg_data), p_scale * tuple_get<1>(*svg_data), upsample, tuple_get<7>(*svg_data));
	if (err != OK) {
		return RID();
	}
#else
	img = Image::create_empty(Math::round(16 * p_scale * tuple_get<1>(*svg_data)),
		Math::round(16 * p_scale * tuple_get<1>(*svg_data)), false, Image::FORMAT_RGBA8);
#endif
	if (tuple_get<2>(*svg_data) != 1.0f) {
		img->adjust_bcs(1.0, 1.0, tuple_get<2>(*svg_data));
	}

	if (tuple_get<3>(*svg_data)) {
		img->fix_alpha_edges();
	}

	if (tuple_get<4>(*svg_data)) {
		img->premultiply_alpha();
	}

	Size2 current_size = tuple_get<9>(*svg_data);
	if (p_set_size || tuple_get<9>(*svg_data).is_zero_approx()) {
		tuple_get<9>(*svg_data).x = img->get_width() / p_scale;
		tuple_get<8>(*svg_data).x = tuple_get<9>(*svg_data).x;
		if (size_override.x != 0) {
			tuple_get<9>(*svg_data).x = size_override.x;
		}
		tuple_get<9>(*svg_data).y = img->get_height() / p_scale;
		tuple_get<8>(*svg_data).y = tuple_get<9>(*svg_data).y;
		if (size_override.y != 0) {
			tuple_get<9>(*svg_data).y = size_override.y;
		}
		current_size = tuple_get<9>(*svg_data);
	}
	if (current_size.is_zero_approx()) {
		current_size.x = img->get_width();
		current_size.y = img->get_height();
	}

	RID rid = Renderer::texture_2d_create(img);
	Renderer::texture_set_size_override(rid, current_size.x, current_size.y);
	return rid;
}

void ImageTexture::_svg_clear()
{
	if (!svg_data) {
		return;
	}
	for (KeyValue<double, RID>& tx : tuple_get<6>(*svg_data)) {
		if (tx.value.is_valid()) {
			Renderer::free_rid(tx.value);
		}
	}
	tuple_get<6>(*svg_data).clear();
	if (tuple_get<5>(*svg_data).is_valid()) {
		Renderer::free_rid(tuple_get<5>(*svg_data));
	}
	tuple_get<5>(*svg_data) = RID();
	alpha_cache.unref();
}

void ImageTexture::_svg_destroy()
{
	if (!svg_data) {
		return;
	}
	_svg_clear();
	{
		MutexLock lock(svg_mutex);
		for (KeyValue<double, ScalingLevel>& sl : scaling_levels) {
			sl.value.first.erase(this);
		}
	}
	memdelete(svg_data);
	svg_data = nullptr;
}

void ImageTexture::_svg_update_texture()
{
	_svg_clear();
	emit_changed();
}

void ImageTexture::set_source(const String& p_source)
{
	SVGData* sd = _ensure_svg_data();
	if (tuple_get<0>(*sd) == p_source) {
		return;
	}
	tuple_get<0>(*sd) = p_source;
	_svg_update_texture();
}

String ImageTexture::get_source() const { return svg_data ? tuple_get<0>(*svg_data) : String(); }

void ImageTexture::set_fix_alpha_border(bool p_enabled)
{
	SVGData* sd = _ensure_svg_data();
	if (tuple_get<3>(*sd) == p_enabled) {
		return;
	}
	tuple_get<3>(*sd) = p_enabled;
	_svg_update_texture();
}

bool ImageTexture::get_fix_alpha_border() const
{
	return svg_data ? tuple_get<3>(*svg_data) : false;
}

void ImageTexture::set_premult_alpha(bool p_enabled)
{
	SVGData* sd = _ensure_svg_data();
	if (tuple_get<4>(*sd) == p_enabled) {
		return;
	}
	tuple_get<4>(*sd) = p_enabled;
	_svg_update_texture();
}

bool ImageTexture::get_premult_alpha() const { return svg_data ? tuple_get<4>(*svg_data) : false; }

void ImageTexture::set_base_scale(float p_scale)
{
	ERR_FAIL_COND(p_scale <= 0.0f);
	SVGData* sd = _ensure_svg_data();
	if (tuple_get<1>(*sd) == p_scale) {
		return;
	}
	tuple_get<1>(*sd) = p_scale;
	_svg_update_texture();
}

float ImageTexture::get_base_scale() const { return svg_data ? tuple_get<1>(*svg_data) : 1.0f; }

void ImageTexture::set_saturation(float p_saturation)
{
	SVGData* sd = _ensure_svg_data();
	if (tuple_get<2>(*sd) == p_saturation) {
		return;
	}
	tuple_get<2>(*sd) = p_saturation;
	_svg_update_texture();
}

float ImageTexture::get_saturation() const { return svg_data ? tuple_get<2>(*svg_data) : 1.0f; }

void ImageTexture::set_color_map(const HashMap<Color, Color>& p_color_map)
{
	SVGData* sd = _ensure_svg_data();
	tuple_get<7>(*sd) = p_color_map;
	_svg_update_texture();
}

HashMap<Color, Color> ImageTexture::get_color_map() const
{
	if (svg_data) {
		return HashMap<Color, Color>(tuple_get<7>(*svg_data));
	}
	return HashMap<Color, Color>();
}

void ImageTexture::reload_from_file() {}

Ref<ImageTexture> ImageTexture::create_from_image(const Ref<Image>& p_image)
{
	ERR_FAIL_COND_V_MSG(p_image.is_null(), Ref<ImageTexture>(), "Invalid image: null");
	ERR_FAIL_COND_V_MSG(p_image->is_empty(), Ref<ImageTexture>(), "Invalid image: image is empty");

	Ref<ImageTexture> image_texture;
	image_texture.instantiate();
	image_texture->set_image(p_image);
	return image_texture;
}

Ref<ImageTexture> ImageTexture::create_from_string(const String& p_source, float p_scale,
	float p_saturation, const HashMap<Color, Color>& p_color_map)
{
	ERR_FAIL_COND_V_MSG(p_source.is_empty(), Ref<ImageTexture>(), "SVG source is empty.");
	ERR_FAIL_COND_V_MSG(p_scale <= 0.0f, Ref<ImageTexture>(), "Scale must be positive.");

	Ref<ImageTexture> image_texture;
	image_texture.instantiate();
	SVGData* sd = image_texture->_ensure_svg_data();
	tuple_get<0>(*sd) = p_source;
	tuple_get<1>(*sd) = p_scale;
	tuple_get<2>(*sd) = p_saturation;
	tuple_get<7>(*sd) = p_color_map;
	image_texture->_svg_update_texture();
	return image_texture;
}

Image::Format ImageTexture::get_format() const
{
	if (svg_data) {
		return Image::FORMAT_RGBA8;
	}
	return format;
}

void ImageTexture::update(const Ref<Image>& p_image)
{
	ERR_FAIL_COND_MSG(p_image.is_null(), "Invalid image");
	ERR_FAIL_COND_MSG(texture.is_null(), "Texture is not initialized.");
	ERR_FAIL_COND_MSG(p_image->get_width() != w || p_image->get_height() != h,
		"The new image dimensions must match the texture size.");
	ERR_FAIL_COND_MSG(p_image->get_format() != format,
		"The new image format must match the texture's image format.");
	ERR_FAIL_COND_MSG(mipmaps != p_image->has_mipmaps(),
		"The new image mipmaps configuration must match the texture's image mipmaps configuration");

	Renderer::texture_2d_update(texture, p_image);

	emit_changed();

	alpha_cache.unref();
	image_stored = true;
}

Ref<Image> ImageTexture::get_image() const
{
	if (svg_data) {
		RID rid = _svg_ensure_scale(1.0);
		if (rid.is_valid()) {
			return Renderer::texture_2d_get(rid);
		}
		return Ref<Image>();
	}

	if (image_stored) {
		return Renderer::texture_2d_get(texture);
	}
	else {
		return Ref<Image>();
	}
}

int ImageTexture::get_width() const
{
	if (svg_data) {
		_svg_ensure_scale(1.0);
		return tuple_get<9>(*svg_data).x;
	}
	return w;
}

int ImageTexture::get_height() const
{
	if (svg_data) {
		_svg_ensure_scale(1.0);
		return tuple_get<9>(*svg_data).y;
	}
	return h;
}

RID ImageTexture::get_rid() const
{
	if (svg_data) {
		return _svg_ensure_scale(1.0);
	}

	if (texture.is_null()) {
		// We are in trouble, create something temporary.
		texture = Renderer::texture_2d_placeholder_create();
	}
	return texture;
}

RID ImageTexture::get_scaled_rid() const
{
	if (svg_data) {
		double scale = TextServer::get_current_drawn_item_oversampling();
		if (scale == 0.0) {
			scale = 1.0;
		}
		return _svg_ensure_scale(scale);
	}
	return get_rid();
}

bool ImageTexture::has_alpha() const
{
	if (svg_data) {
		return true;
	}
	return (format == Image::FORMAT_LA8 || format == Image::FORMAT_RGBA8);
}

void ImageTexture::draw(
	RID p_canvas_item, const Point2& p_pos, const Color& p_modulate, bool p_transpose) const
{
	if (svg_data) {
		RID rid = get_scaled_rid();
		Renderer::canvas_item_add_texture_rect(
			p_canvas_item, Rect2(p_pos, tuple_get<9>(*svg_data)), rid, false, p_modulate, p_transpose);
		return;
	}

	if ((w | h) == 0) {
		return;
	}
	Renderer::canvas_item_add_texture_rect(
		p_canvas_item, Rect2(p_pos, Size2(w, h)), texture, false, p_modulate, p_transpose);
}

void ImageTexture::draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile,
	const Color& p_modulate, bool p_transpose) const
{
	if (svg_data) {
		Renderer::canvas_item_add_texture_rect(
			p_canvas_item, p_rect, get_scaled_rid(), p_tile, p_modulate, p_transpose);
		return;
	}

	if ((w | h) == 0) {
		return;
	}
	Renderer::canvas_item_add_texture_rect(
		p_canvas_item, p_rect, texture, p_tile, p_modulate, p_transpose);
}

void ImageTexture::draw_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
	const Color& p_modulate, bool p_transpose, bool p_clip_uv) const
{
	if (svg_data) {
		Renderer::canvas_item_add_texture_rect_region(
			p_canvas_item, p_rect, get_scaled_rid(), p_src_rect, p_modulate, p_transpose, p_clip_uv);
		return;
	}

	if ((w | h) == 0) {
		return;
	}
	Renderer::canvas_item_add_texture_rect_region(
		p_canvas_item, p_rect, texture, p_src_rect, p_modulate, p_transpose, p_clip_uv);
}

void ImageTexture::draw_msdf_rect_region(RID p_canvas_item, const Rect2& p_rect,
	const Rect2& p_src_rect, const Color& p_modulate, int p_outline_size, float p_px_range,
	float p_scale) const
{
	if (svg_data) {
		RID rid = get_scaled_rid();
		Renderer::canvas_item_add_msdf_texture_rect_region(
			p_canvas_item, p_rect, rid, p_src_rect, p_modulate, p_outline_size, p_px_range, p_scale);
		return;
	}

	if ((w | h) == 0) {
		return;
	}
	Renderer::canvas_item_add_msdf_texture_rect_region(p_canvas_item,
		p_rect, texture, p_src_rect, p_modulate, p_outline_size, p_px_range, p_scale);
}

void ImageTexture::draw_lcd_rect_region(
	RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect, const Color& p_modulate) const
{
	if (svg_data) {
		RID rid = get_scaled_rid();
		Renderer::canvas_item_add_lcd_texture_rect_region(
			p_canvas_item, p_rect, rid, p_src_rect, p_modulate);
		return;
	}

	if ((w | h) == 0) {
		return;
	}
	Renderer::canvas_item_add_lcd_texture_rect_region(
		p_canvas_item, p_rect, texture, p_src_rect, p_modulate);
}

bool ImageTexture::is_pixel_opaque(int p_x, int p_y) const
{
	if (alpha_cache.is_valid()) {
		int aw = int(alpha_cache->get_size().width);
		int ah = int(alpha_cache->get_size().height);
		if (aw == 0 || ah == 0) {
			return true;
		}

		int tw = svg_data ? int(tuple_get<9>(*svg_data).x) : w;
		int th = svg_data ? int(tuple_get<9>(*svg_data).y) : h;
		if (tw == 0 || th == 0) {
			return true;
		}

		int x = p_x * aw / tw;
		int y = p_y * ah / th;

		x = CLAMP(x, 0, aw - 1);
		y = CLAMP(y, 0, ah - 1);

		return alpha_cache->get_bit(x, y);
	}

	return true;
}

void ImageTexture::set_size_override(const Size2i& p_size)
{
	if (svg_data) {
		if (size_override == p_size) {
			return;
		}
		size_override = p_size;
		if (size_override.x == 0 || size_override.y == 0) {
			_svg_ensure_scale(1.0);
			tuple_get<9>(*svg_data) = tuple_get<8>(*svg_data);
		}
		if (size_override.x != 0) {
			tuple_get<9>(*svg_data).x = size_override.x;
		}
		if (size_override.y != 0) {
			tuple_get<9>(*svg_data).y = size_override.y;
		}
		for (KeyValue<double, RID>& tx : tuple_get<6>(*svg_data)) {
			if (tx.value.is_valid()) {
				Renderer::texture_set_size_override(tx.value, tuple_get<9>(*svg_data).x, tuple_get<9>(*svg_data).y);
			}
		}
		if (tuple_get<5>(*svg_data).is_valid()) {
			Renderer::texture_set_size_override(
				tuple_get<5>(*svg_data), tuple_get<9>(*svg_data).x, tuple_get<9>(*svg_data).y);
		}
		emit_changed();
		return;
	}

	Size2i s = p_size;
	if (s.x != 0) {
		w = s.x;
	}
	if (s.y != 0) {
		h = s.y;
	}
	Renderer::texture_set_size_override(texture, w, h);
}

void ImageTexture::set_path(const String& p_path, bool p_take_over)
{
	if (texture.is_valid()) {
		Renderer::texture_set_path(texture, p_path);
	}

	Resource::set_path(p_path, p_take_over);
}

ImageTexture::~ImageTexture()
{
	if (svg_data) {
		_svg_destroy();
	}
	if (texture.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(texture);
	}
}

void ImageTexture::set_image(const Ref<Image>& p_image)
{
	if (p_image.is_null() || p_image->is_empty()) {
		if (image_stored) {
			ERR_PRINT("Invalid image");
		}
		return;
	}

	if (svg_data) {
		_svg_destroy();
	}

	w = p_image->get_width();
	h = p_image->get_height();
	format = p_image->get_format();
	mipmaps = p_image->has_mipmaps();

	if (texture.is_null()) {
		texture = Renderer::texture_2d_create(p_image);
	}
	else {
		RID new_texture = Renderer::texture_2d_create(p_image);
		Renderer::texture_replace(texture, new_texture);
	}
	emit_changed();

	alpha_cache.unref();
	image_stored = true;
}

// ---------------------------------------------------------------------------
// TextureLayered
// ---------------------------------------------------------------------------

void TextureLayered::set_layered_type(LayeredType p_type)
{
	layered_type = p_type;
}

TextureLayered::LayeredType TextureLayered::get_layered_type() const
{
	if (kind == KIND_PLACEHOLDER) {
		return placeholder_data.is_placeholder ? layered_type : LAYERED_TYPE_2D_ARRAY;
	}
	return layered_type;
}

Image::Format TextureLayered::get_format() const
{
	switch (kind) {
	case KIND_PLACEHOLDER:
		return placeholder_data.is_placeholder ? Image::FORMAT_RGB8 : Image::FORMAT_MAX;
	case KIND_IMAGE:
		return image_data.format;
	case KIND_COMPRESSED:
		return compressed_data.format;
	}
	return Image::FORMAT_MAX;
}

int TextureLayered::get_width() const
{
	switch (kind) {
	case KIND_PLACEHOLDER:
		return placeholder_data.is_placeholder ? placeholder_data.size.x : 0;
	case KIND_IMAGE:
		return image_data.width;
	case KIND_COMPRESSED:
		return compressed_data.width;
	}
	return 0;
}

int TextureLayered::get_height() const
{
	switch (kind) {
	case KIND_PLACEHOLDER:
		return placeholder_data.is_placeholder ? placeholder_data.size.y : 0;
	case KIND_IMAGE:
		return image_data.height;
	case KIND_COMPRESSED:
		return compressed_data.height;
	}
	return 0;
}

int TextureLayered::get_layers() const
{
	switch (kind) {
	case KIND_PLACEHOLDER:
		return placeholder_data.is_placeholder ? placeholder_data.layers : 0;
	case KIND_IMAGE:
		return image_data.layers;
	case KIND_COMPRESSED:
		return compressed_data.layers;
	}
	return 0;
}

bool TextureLayered::has_mipmaps() const
{
	switch (kind) {
	case KIND_PLACEHOLDER:
		return false;
	case KIND_IMAGE:
		return image_data.mipmaps;
	case KIND_COMPRESSED:
		return compressed_data.mipmaps;
	}
	return false;
}

Error TextureLayered::create_from_images(Vector<Ref<Image>> p_images)
{
	if (kind == KIND_PLACEHOLDER) {
		kind = KIND_IMAGE;
	}

	int new_layers = p_images.size();
	ERR_FAIL_COND_V(new_layers == 0, ERR_INVALID_PARAMETER);
	if (layered_type == LAYERED_TYPE_CUBEMAP) {
		ERR_FAIL_COND_V_MSG(
			new_layers != 6, ERR_INVALID_PARAMETER, "Cubemaps require exactly 6 layers");
	}
	else if (layered_type == LAYERED_TYPE_CUBEMAP_ARRAY) {
		ERR_FAIL_COND_V_MSG((new_layers % 6) != 0, ERR_INVALID_PARAMETER,
			"Cubemap array layers must be a multiple of 6");
	}

	ERR_FAIL_COND_V(p_images[0].is_null() || p_images[0]->is_empty(), ERR_INVALID_PARAMETER);

	Image::Format new_format = p_images[0]->get_format();
	int new_width = p_images[0]->get_width();
	int new_height = p_images[0]->get_height();
	bool new_mipmaps = p_images[0]->has_mipmaps();

	for (int i = 1; i < p_images.size(); i++) {
		ERR_FAIL_COND_V_MSG(p_images[i]->get_format() != new_format, ERR_INVALID_PARAMETER,
			"All images must share the same format");
		ERR_FAIL_COND_V_MSG(
			p_images[i]->get_width() != new_width || p_images[i]->get_height() != new_height,
			ERR_INVALID_PARAMETER, "All images must share the same dimensions");
		ERR_FAIL_COND_V_MSG(p_images[i]->has_mipmaps() != new_mipmaps, ERR_INVALID_PARAMETER,
			"All images must share the usage of mipmaps");
	}

	if (texture_rid.is_valid()) {
		RID new_texture = Renderer::texture_2d_layered_create(
			p_images, RSE::TextureLayeredType(layered_type));
		ERR_FAIL_COND_V(!new_texture.is_valid(), ERR_CANT_CREATE);
		Renderer::texture_replace(texture_rid, new_texture);
	}
	else {
		texture_rid = Renderer::texture_2d_layered_create(
			p_images, RSE::TextureLayeredType(layered_type));
		ERR_FAIL_COND_V(!texture_rid.is_valid(), ERR_CANT_CREATE);
	}

	image_data.format = new_format;
	image_data.width = new_width;
	image_data.height = new_height;
	image_data.layers = new_layers;
	image_data.mipmaps = new_mipmaps;
	return OK;
}

void TextureLayered::update_layer(const Ref<Image>& p_image, int p_layer)
{
	ERR_FAIL_COND_MSG(kind != KIND_IMAGE || texture_rid.is_null(), "Texture is not initialized.");
	ERR_FAIL_COND_MSG(p_image.is_null(), "Invalid image.");
	ERR_FAIL_COND_MSG(p_image->get_format() != image_data.format,
		"Image format must match texture's image format.");
	ERR_FAIL_COND_MSG(
		p_image->get_width() != image_data.width || p_image->get_height() != image_data.height,
		"Image size must match texture's image size.");
	ERR_FAIL_COND_MSG(p_image->has_mipmaps() != image_data.mipmaps,
		"Image mipmap configuration must match texture's image mipmap configuration.");
	ERR_FAIL_INDEX_MSG(p_layer, image_data.layers, "Layer index is out of bounds.");
	Renderer::texture_2d_update(texture_rid, p_image, p_layer);
}

Ref<Image> TextureLayered::get_layer_data(int p_layer) const
{
	switch (kind) {
	case KIND_PLACEHOLDER:
		return Ref<Image>();
	case KIND_IMAGE:
		ERR_FAIL_INDEX_V(p_layer, image_data.layers, Ref<Image>());
		return Renderer::texture_2d_layer_get(texture_rid, p_layer);
	case KIND_COMPRESSED:
		if (texture_rid.is_valid()) {
			ERR_FAIL_INDEX_V(p_layer, compressed_data.layers, Ref<Image>());
			return Renderer::texture_2d_layer_get(texture_rid, p_layer);
		}
		return Ref<Image>();
	}
	return Ref<Image>();
}

RID TextureLayered::get_rid() const
{
	if (kind == KIND_PLACEHOLDER) {
		if (placeholder_data.is_placeholder) {
			if (texture_rid.is_null() && Renderer::is_initialized()) {
				texture_rid = Renderer::texture_2d_layered_placeholder_create(
					static_cast<RSE::TextureLayeredType>(layered_type));
			}
			return texture_rid;
		}
		return RID();
	}

	if (texture_rid.is_null()) {
		texture_rid = Renderer::texture_2d_layered_placeholder_create(
			RSE::TextureLayeredType(layered_type));
	}
	return texture_rid;
}

void TextureLayered::set_path(const String& p_path, bool p_take_over)
{
	if ((kind == KIND_IMAGE || kind == KIND_COMPRESSED) && texture_rid.is_valid()) {
		Renderer::texture_set_path(texture_rid, p_path);
	}

	Resource::set_path(p_path, p_take_over);
}

Ref<TextureLayered> TextureLayered::create_placeholder_layered(
	LayeredType p_type, const Size2i& p_size, int p_layers)
{
	Ref<TextureLayered> placeholder = memnew(TextureLayered(KIND_PLACEHOLDER, p_type));
	placeholder->placeholder_data.is_placeholder = true;
	placeholder->placeholder_data.size = p_size;
	placeholder->placeholder_data.layers = p_layers;
	return placeholder;
}

Ref<Resource> TextureLayered::create_placeholder() const
{
	return create_placeholder_layered(
		get_layered_type(), Size2i(get_width(), get_height()), get_layers());
}

TextureLayered::TextureLayered(Kind p_kind, LayeredType p_layered_type) :
	kind(p_kind), layered_type(p_layered_type)
{
}

TextureLayered::~TextureLayered()
{
	if (texture_rid.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(texture_rid);
	}
}

Error TextureLayered::_load_compressed_data(
	const String& p_path, Vector<Ref<Image>>& images, int& mipmap_limit, int p_size_limit)
{
	ERR_FAIL_COND_V(images.size() != 0, ERR_INVALID_PARAMETER);

	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	ERR_FAIL_COND_V_MSG(f.is_null(), ERR_CANT_OPEN, vformat("Unable to open file: %s.", p_path));

	uint8_t header[4];
	f->get_buffer(header, 4);
	if (header[0] != 'G' || header[1] != 'S' || header[2] != 'T' || header[3] != 'L') {
		ERR_FAIL_V_MSG(
			ERR_FILE_CORRUPT, "Compressed texture layered file is corrupt (Bad header).");
	}

	uint32_t version = f->get_32();

	if (version > FORMAT_VERSION) {
		ERR_FAIL_V_MSG(ERR_FILE_CORRUPT, "Compressed texture file is too new.");
	}

	uint32_t layer_count = f->get_32(); // layer count
	uint32_t type = f->get_32();		// layer type
	ERR_FAIL_COND_V((int)type != layered_type, ERR_INVALID_DATA);

	uint32_t df = f->get_32(); // data format
	mipmap_limit = int(f->get_32());
	// reserved
	f->get_32();
	f->get_32();
	f->get_32();

	if (!(df & FORMAT_BIT_STREAM)) {
		p_size_limit = 0;
	}

	images.resize(layer_count);

	for (uint32_t i = 0; i < layer_count; i++) {
		Ref<Image> image = CompressedTexture2D::load_image_from_file(f, p_size_limit);
		ERR_FAIL_COND_V(image.is_null() || image->is_empty(), ERR_CANT_OPEN);
		images.write[i] = image;
	}

	return OK;
}

Error TextureLayered::load(const String& p_path)
{
	if (kind == KIND_PLACEHOLDER) {
		kind = KIND_COMPRESSED;
	}

	Vector<Ref<Image>> images;
	int mipmap_limit = 0;

	Error err = _load_compressed_data(p_path, images, mipmap_limit);
	if (err != OK) {
		return err;
	}

	compressed_data.path_to_file = p_path;

	RID new_tex =
		Renderer::texture_2d_layered_create(images, RSE::TextureLayeredType(layered_type));
	ERR_FAIL_COND_V(new_tex.is_null(), ERR_CANT_CREATE);

	if (texture_rid.is_valid()) {
		Renderer::texture_replace(texture_rid, new_tex);
	}
	else {
		texture_rid = new_tex;
	}

	compressed_data.width = images[0]->get_width();
	compressed_data.height = images[0]->get_height();
	compressed_data.mipmaps = images[0]->has_mipmaps();
	compressed_data.format = images[0]->get_format();
	compressed_data.layers = images.size();

	if (get_path().is_empty()) {
		Renderer::texture_set_path(texture_rid, p_path);
	}
	else {
		Renderer::texture_set_path(texture_rid, get_path());
	}

	emit_changed();
	return OK;
}

String TextureLayered::get_load_path() const { return compressed_data.path_to_file; }

void TextureLayered::reload_from_file()
{
	if (kind != KIND_COMPRESSED) {
		Resource::reload_from_file();
		return;
	}

	String path = get_path();
	if (!path.is_resource_file()) {
		return;
	}
	path = ResourceLoader::path_remap(path);   // remap for translation
	path = ResourceLoader::import_remap(path); // remap for import
	if (!path.is_resource_file()) {
		return;
	}
	load(path);
}

// ---------------------------------------------------------------------------
// Texture3D
// ---------------------------------------------------------------------------

Image::Format Texture3D::get_format() const
{
	switch (kind) {
	case KIND_PLACEHOLDER:
		return placeholder_data.is_placeholder ? Image::FORMAT_RGB8 : Image::FORMAT_MAX;
	case KIND_IMAGE:
		return image_data.format;
	case KIND_COMPRESSED:
		return compressed_data.format;
	case KIND_NOISE:
		return _get_noise_format();
	}
	return Image::FORMAT_MAX;
}

int Texture3D::get_width() const
{
	switch (kind) {
	case KIND_PLACEHOLDER:
		return placeholder_data.is_placeholder ? placeholder_data.size.x : 0;
	case KIND_IMAGE:
		return image_data.width;
	case KIND_COMPRESSED:
		return compressed_data.width;
	case KIND_NOISE:
		return _get_noise_width();
	}
	return 0;
}

int Texture3D::get_height() const
{
	switch (kind) {
	case KIND_PLACEHOLDER:
		return placeholder_data.is_placeholder ? placeholder_data.size.y : 0;
	case KIND_IMAGE:
		return image_data.height;
	case KIND_COMPRESSED:
		return compressed_data.height;
	case KIND_NOISE:
		return _get_noise_height();
	}
	return 0;
}

int Texture3D::get_depth() const
{
	switch (kind) {
	case KIND_PLACEHOLDER:
		return placeholder_data.is_placeholder ? placeholder_data.size.z : 0;
	case KIND_IMAGE:
		return image_data.depth;
	case KIND_COMPRESSED:
		return compressed_data.depth;
	case KIND_NOISE:
		return _get_noise_depth();
	}
	return 0;
}

bool Texture3D::has_mipmaps() const
{
	switch (kind) {
	case KIND_IMAGE:
		return image_data.mipmaps;
	case KIND_COMPRESSED:
		return compressed_data.mipmaps;
	case KIND_PLACEHOLDER:
	case KIND_NOISE:
		return false;
	}
	return false;
}

Error Texture3D::create(Image::Format p_format, int p_width, int p_height, int p_depth,
	bool p_mipmaps, const Vector<Ref<Image>>& p_data)
{
	if (kind == KIND_PLACEHOLDER) {
		kind = KIND_IMAGE;
	}

	RID tex = Renderer::texture_3d_create(
		p_format, p_width, p_height, p_depth, p_mipmaps, p_data);
	ERR_FAIL_COND_V(tex.is_null(), ERR_CANT_CREATE);

	if (texture_rid.is_valid()) {
		Renderer::texture_replace(texture_rid, tex);
	}
	else {
		texture_rid = tex;
	}

	image_data.format = p_format;
	image_data.width = p_width;
	image_data.height = p_height;
	image_data.depth = p_depth;
	image_data.mipmaps = p_mipmaps;

	return OK;
}

void Texture3D::update(const Vector<Ref<Image>>& p_data)
{
	ERR_FAIL_COND(!texture_rid.is_valid());
	Renderer::texture_3d_update(texture_rid, p_data);
}

Vector<Ref<Image>> Texture3D::get_data() const
{
	switch (kind) {
	case KIND_PLACEHOLDER:
		return Vector<Ref<Image>>();
	case KIND_IMAGE:
	case KIND_NOISE:
		ERR_FAIL_COND_V(!texture_rid.is_valid(), Vector<Ref<Image>>());
		return Renderer::texture_3d_get(texture_rid);
	case KIND_COMPRESSED:
		if (texture_rid.is_valid()) {
			return Renderer::texture_3d_get(texture_rid);
		}
		return Vector<Ref<Image>>();
	}
	return Vector<Ref<Image>>();
}

RID Texture3D::get_rid() const
{
	if (kind == KIND_PLACEHOLDER) {
		if (placeholder_data.is_placeholder) {
			if (texture_rid.is_null() && Renderer::is_initialized()) {
				texture_rid = Renderer::texture_3d_placeholder_create();
			}
			return texture_rid;
		}
		return RID();
	}

	if (!texture_rid.is_valid()) {
		texture_rid = Renderer::texture_3d_placeholder_create();
	}
	return texture_rid;
}

void Texture3D::set_path(const String& p_path, bool p_take_over)
{
	if (kind != KIND_PLACEHOLDER && texture_rid.is_valid()) {
		Renderer::texture_set_path(texture_rid, p_path);
	}

	Resource::set_path(p_path, p_take_over);
}

Ref<Texture3D> Texture3D::create_placeholder_3d(const Vector3i& p_size)
{
	Ref<Texture3D> placeholder = memnew(Texture3D(KIND_PLACEHOLDER));
	placeholder->placeholder_data.is_placeholder = true;
	placeholder->placeholder_data.size = p_size;
	return placeholder;
}

Ref<Resource> Texture3D::create_placeholder() const
{
	return create_placeholder_3d(Vector3i(get_width(), get_height(), get_depth()));
}

Texture3D::Texture3D(Kind p_kind) : kind(p_kind)
{
	if (kind == KIND_NOISE) {
		_init_noise_data();
	}
}

Texture3D::~Texture3D()
{
	if (noise_data) {
		_free_noise_data();
	}
	if (texture_rid.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(texture_rid);
	}
}

Error Texture3D::_load_compressed_data(const String& p_path, Vector<Ref<Image>>& r_data,
	Image::Format& r_format, int& r_width, int& r_height, int& r_depth, bool& r_mipmaps)
{
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	ERR_FAIL_COND_V_MSG(f.is_null(), ERR_CANT_OPEN, vformat("Unable to open file: %s.", p_path));

	uint8_t header[4];
	f->get_buffer(header, 4);
	ERR_FAIL_COND_V(header[0] != 'G' || header[1] != 'S' || header[2] != 'T' || header[3] != 'L',
		ERR_FILE_UNRECOGNIZED);

	// stored as compressed textures (used for lossless and lossy compression)
	uint32_t version = f->get_32();

	if (version > FORMAT_VERSION) {
		ERR_FAIL_V_MSG(ERR_FILE_CORRUPT, "Compressed texture file is too new.");
	}

	r_depth = f->get_32(); // depth
	f->get_32();		   // ignored (mode)
	f->get_32();		   // ignored (data format)

	f->get_32(); // ignored
	int mipmap_count = f->get_32();
	f->get_32(); // ignored
	f->get_32(); // ignored

	r_mipmaps = mipmap_count != 0;

	r_data.clear();

	for (int i = 0; i < (r_depth + mipmap_count); i++) {
		Ref<Image> image = CompressedTexture2D::load_image_from_file(f, 0);
		ERR_FAIL_COND_V(image.is_null() || image->is_empty(), ERR_CANT_OPEN);
		if (i == 0) {
			r_format = image->get_format();
			r_width = image->get_width();
			r_height = image->get_height();
		}
		r_data.push_back(image);
	}

	return OK;
}

Error Texture3D::load(const String& p_path)
{
	if (kind == KIND_PLACEHOLDER) {
		kind = KIND_COMPRESSED;
	}

	Vector<Ref<Image>> data;
	Image::Format r_format;
	int r_width, r_height, r_depth;
	bool r_mipmaps;

	Error err = _load_compressed_data(p_path, data, r_format, r_width, r_height, r_depth, r_mipmaps);
	if (err != OK) {
		return err;
	}

	compressed_data.path_to_file = p_path;

	RID new_tex = Renderer::texture_3d_create(r_format, r_width, r_height, r_depth, r_mipmaps, data);
	ERR_FAIL_COND_V(new_tex.is_null(), ERR_CANT_CREATE);

	if (texture_rid.is_valid()) {
		Renderer::texture_replace(texture_rid, new_tex);
	}
	else {
		texture_rid = new_tex;
	}

	compressed_data.format = r_format;
	compressed_data.width = r_width;
	compressed_data.height = r_height;
	compressed_data.depth = r_depth;
	compressed_data.mipmaps = r_mipmaps;

	if (get_path().is_empty()) {
		Renderer::texture_set_path(texture_rid, p_path);
	}
	else {
		Renderer::texture_set_path(texture_rid, get_path());
	}

	emit_changed();
	return OK;
}

String Texture3D::get_load_path() const { return compressed_data.path_to_file; }

void Texture3D::reload_from_file()
{
	if (kind != KIND_COMPRESSED) {
		Resource::reload_from_file();
		return;
	}

	String path = get_path();
	if (!path.is_resource_file()) {
		return;
	}

	path = ResourceLoader::path_remap(path);   // remap for translation
	path = ResourceLoader::import_remap(path); // remap for import
	if (!path.is_resource_file()) {
		return;
	}

	load(path);
}

// ---------------------------------------------------------------------------
// ExternalTexture
// ---------------------------------------------------------------------------

// External textures as defined by OES_EGL_image_external (GLES),
// VK_ANDROID_external_memory_android_hardware_buffer (Vulkan), or live CameraServer feeds.
class ExternalTexture final : public Texture2D
{
public:
	enum SourceMode
	{
		SOURCE_EXTERNAL_BUFFER,
		SOURCE_CAMERA_FEED,
	};

private:
	SourceMode source_mode = SOURCE_EXTERNAL_BUFFER;
	mutable RID texture;
	mutable bool using_placeholder = false;
	Size2 size = Size2(256, 256);
	uint64_t external_buffer = 0;

	int camera_feed_id = 0;
	CameraServer::FeedImage which_feed = CameraServer::FEED_RGBA_IMAGE;

	void _ensure_created() const;

public:
	void set_source_mode(SourceMode p_mode);
	SourceMode get_source_mode() const { return source_mode; }

	uint64_t get_external_texture_id() const;

	virtual Size2 get_size() const override;
	void set_size(const Size2& p_size);

	void set_external_buffer_id(uint64_t p_external_buffer);

	void set_camera_feed_id(int p_new_id);
	int get_camera_feed_id() const;

	void set_which_feed(CameraServer::FeedImage p_which);
	CameraServer::FeedImage get_which_feed() const;

	void set_camera_active(bool p_active);
	bool get_camera_active() const;

	virtual int get_width() const override;
	virtual int get_height() const override;

	virtual RID get_rid() const override;
	virtual bool has_alpha() const override;

	virtual Ref<Image> get_image() const override;

	explicit ExternalTexture(SourceMode p_mode = SOURCE_EXTERNAL_BUFFER);
	~ExternalTexture();
};

void ExternalTexture::set_source_mode(SourceMode p_mode)
{
	if (source_mode == p_mode) {
		return;
	}
	source_mode = p_mode;
	if (source_mode == SOURCE_CAMERA_FEED) {
		CameraServer::set_monitoring_feeds(true);
	}
	emit_changed();
}

uint64_t ExternalTexture::get_external_texture_id() const
{
	if (source_mode == SOURCE_CAMERA_FEED) {
		return Renderer::texture_get_native_handle(get_rid());
	}
	_ensure_created();
	return Renderer::texture_get_native_handle(texture);
}

void ExternalTexture::set_size(const Size2& p_size)
{
	if (p_size.width > 0 && p_size.height > 0 && p_size != size) {
		size = p_size;
		if (source_mode == SOURCE_EXTERNAL_BUFFER) {
			_ensure_created();
			Renderer::texture_external_update(texture, size.width, size.height, external_buffer);
		}
		emit_changed();
	}
}

Size2 ExternalTexture::get_size() const
{
	if (source_mode == SOURCE_CAMERA_FEED) {
		return Size2(get_width(), get_height());
	}
	return size;
}

void ExternalTexture::set_external_buffer_id(uint64_t p_external_buffer)
{
	source_mode = SOURCE_EXTERNAL_BUFFER;
	if (p_external_buffer != external_buffer) {
		external_buffer = p_external_buffer;
		_ensure_created();
		Renderer::texture_external_update(texture, size.width, size.height, external_buffer);
	}
}

void ExternalTexture::set_camera_feed_id(int p_new_id)
{
	if (source_mode != SOURCE_CAMERA_FEED) {
		source_mode = SOURCE_CAMERA_FEED;
		CameraServer::set_monitoring_feeds(true);
	}
	if (camera_feed_id != p_new_id) {
		camera_feed_id = p_new_id;
		emit_changed();
	}
}

int ExternalTexture::get_camera_feed_id() const { return camera_feed_id; }

void ExternalTexture::set_which_feed(CameraServer::FeedImage p_which)
{
	if (source_mode != SOURCE_CAMERA_FEED) {
		source_mode = SOURCE_CAMERA_FEED;
		CameraServer::set_monitoring_feeds(true);
	}
	if (which_feed != p_which) {
		which_feed = p_which;
		emit_changed();
	}
}

CameraServer::FeedImage ExternalTexture::get_which_feed() const { return which_feed; }

void ExternalTexture::set_camera_active(bool p_active)
{
	if (source_mode != SOURCE_CAMERA_FEED) {
		source_mode = SOURCE_CAMERA_FEED;
		CameraServer::set_monitoring_feeds(true);
	}
	Ref<CameraFeed> feed = CameraServer::get_feed_by_id(camera_feed_id);
	if (feed.is_valid()) {
		feed->set_active(p_active);
		emit_changed();
	}
}

bool ExternalTexture::get_camera_active() const
{
	Ref<CameraFeed> feed = CameraServer::get_feed_by_id(camera_feed_id);
	if (feed.is_valid()) {
		return feed->is_active();
	}
	return false;
}

int ExternalTexture::get_width() const
{
	if (source_mode == SOURCE_CAMERA_FEED) {
		Ref<CameraFeed> feed = CameraServer::get_feed_by_id(camera_feed_id);
		if (feed.is_valid()) {
			return feed->get_base_width();
		}
		return 0;
	}
	return size.width;
}

int ExternalTexture::get_height() const
{
	if (source_mode == SOURCE_CAMERA_FEED) {
		Ref<CameraFeed> feed = CameraServer::get_feed_by_id(camera_feed_id);
		if (feed.is_valid()) {
			return feed->get_base_height();
		}
		return 0;
	}
	return size.height;
}

bool ExternalTexture::has_alpha() const { return false; }

RID ExternalTexture::get_rid() const
{
	if (source_mode == SOURCE_CAMERA_FEED) {
		Ref<CameraFeed> feed = CameraServer::get_feed_by_id(camera_feed_id);
		if (feed.is_valid()) {
			return feed->get_texture(which_feed);
		}
		if (!texture.is_valid()) {
			texture = Renderer::texture_2d_placeholder_create();
			using_placeholder = true;
		}
		return texture;
	}

	if (!texture.is_valid()) {
		texture = Renderer::texture_2d_placeholder_create();
		using_placeholder = true;
	}
	return texture;
}

Ref<Image> ExternalTexture::get_image() const
{
	if (source_mode == SOURCE_CAMERA_FEED) {
		return Renderer::texture_2d_get(get_rid());
	}
	return Texture2D::get_image();
}

void ExternalTexture::_ensure_created() const
{
	if (texture.is_valid() && !using_placeholder) {
		return;
	}

	RID new_texture = Renderer::texture_external_create(size.width, size.height);
	if (using_placeholder) {
		DEV_ASSERT(texture.is_valid());
		Renderer::texture_replace(texture, new_texture);
		using_placeholder = false;
	}
	else {
		texture = new_texture;
	}
}

ExternalTexture::ExternalTexture(SourceMode p_mode) : source_mode(p_mode)
{
	if (source_mode == SOURCE_CAMERA_FEED) {
		CameraServer::set_monitoring_feeds(true);
	}
}

ExternalTexture::~ExternalTexture()
{
	if (texture.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(texture);
	}
}

// ---------------------------------------------------------------------------
// DrawableTexture2D
// ---------------------------------------------------------------------------

class Material;

class DrawableTexture2D final : public Texture2D
{
public:
	enum DrawableFormat
	{
		DRAWABLE_FORMAT_RGBA8,
		DRAWABLE_FORMAT_RGBA8_SRGB,
		DRAWABLE_FORMAT_RGBAH,
		DRAWABLE_FORMAT_RGBAF,
	};

private:
	mutable RID texture;
	int width = 64;
	int height = 64;
	bool mipmaps = false;
	DrawableFormat format = DRAWABLE_FORMAT_RGBA8;

	Color base_color = Color(1, 1, 1, 1);

	RID default_material;

	void _initialize();

protected:

public:
	int get_width() const override;
	int get_height() const override;

	void set_drawable_format(DrawableFormat p_format);
	DrawableFormat get_drawable_format() const;
	void set_use_mipmaps(bool p_mipmaps);
	bool get_use_mipmaps() const;

	virtual Image::Format get_format() const override;
	virtual RID get_rid() const override;

	virtual void draw(RID p_canvas_item, const Point2& p_pos,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile = false,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = true) const override;

	void setup(int p_width, int p_height, DrawableFormat p_format,
		const Color& p_modulate = Color(1, 1, 1, 1), bool p_use_mipmaps = false);

	void blit_rect(const Rect2i p_rect, const Ref<Texture2D>& p_source,
		const Color& p_modulate = Color(1, 1, 1, 1), int p_mipmap = 0,
		const Ref<Material>& p_material = Ref<Material>());

	virtual Ref<Image> get_image() const override;

	void generate_mipmaps();

	DrawableTexture2D();
	~DrawableTexture2D();
};

DrawableTexture2D::DrawableTexture2D()
{
	default_material = Renderer::texture_drawable_get_default_material();
}

DrawableTexture2D::~DrawableTexture2D()
{
	if (texture.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(texture);
	}
}

// Initialize Texture Resource with a call to rendering server. Overwrite existing.
void DrawableTexture2D::_initialize()
{
	if (texture.is_valid()) {
		RID new_texture = Renderer::texture_drawable_create(
			width, height, (RSE::TextureDrawableFormat)format, base_color, mipmaps);
		Renderer::texture_replace(texture, new_texture);
	}
	else {
		texture = Renderer::texture_drawable_create(
			width, height, (RSE::TextureDrawableFormat)format, base_color, mipmaps);
	}
}

int DrawableTexture2D::get_width() const { return width; }

int DrawableTexture2D::get_height() const { return height; }

DrawableTexture2D::DrawableFormat DrawableTexture2D::get_drawable_format() const { return format; }

Image::Format DrawableTexture2D::get_format() const
{
	switch (format) {
	case DRAWABLE_FORMAT_RGBA8:
		return Image::FORMAT_RGBA8;
	case DRAWABLE_FORMAT_RGBA8_SRGB:
		return Image::FORMAT_RGBA8;
	case DRAWABLE_FORMAT_RGBAH:
		return Image::FORMAT_RGBAH;
	case DRAWABLE_FORMAT_RGBAF:
		return Image::FORMAT_RGBAF;
	default:
		return Image::FORMAT_RGBA8;
	}
}

bool DrawableTexture2D::get_use_mipmaps() const { return mipmaps; }

RID DrawableTexture2D::get_rid() const
{
	if (texture.is_null()) {
		// We are in trouble, create something temporary.
		// 4, 4, false, Image::FORMAT_RGBA8
		texture = Renderer::texture_2d_placeholder_create();
	}
	return texture;
}

void DrawableTexture2D::draw(
	RID p_canvas_item, const Point2& p_pos, const Color& p_modulate, bool p_transpose) const
{
	if ((width | height) == 0) {
		return;
	}
	Renderer::canvas_item_add_texture_rect(
		p_canvas_item, Rect2(p_pos, Size2(width, height)), texture, false, p_modulate, p_transpose);
}

void DrawableTexture2D::draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile,
	const Color& p_modulate, bool p_transpose) const
{
	if ((width | height) == 0) {
		return;
	}
	Renderer::canvas_item_add_texture_rect(
		p_canvas_item, p_rect, texture, p_tile, p_modulate, p_transpose);
}

void DrawableTexture2D::draw_rect_region(RID p_canvas_item, const Rect2& p_rect,
	const Rect2& p_src_rect, const Color& p_modulate, bool p_transpose, bool p_clip_uv) const
{
	if ((width | height) == 0) {
		return;
	}
	Renderer::canvas_item_add_texture_rect_region(
		p_canvas_item, p_rect, texture, p_src_rect, p_modulate, p_transpose, p_clip_uv);
}

Ref<Image> DrawableTexture2D::get_image() const
{
	if (texture.is_valid()) {
		return Renderer::texture_2d_get(texture);
	}
	else {
		return Ref<Image>();
	}
}

void DrawableTexture2D::generate_mipmaps()
{
	if (texture.is_valid()) {
		Renderer::texture_drawable_generate_mipmaps(texture);
	}
}

// ---------------------------------------------------------------------------
// CurveTexture
// ---------------------------------------------------------------------------

CurveTexture::CurveTexture(TextureMode p_mode) :
	texture_mode(p_mode), _current_texture_mode(p_mode)
{
}

void CurveTexture::set_width(int p_width)
{
	ERR_FAIL_COND(p_width < 32 || p_width > 4096);

	if (_width == p_width) {
		return;
	}

	_width = p_width;
	_update();
}

int CurveTexture::get_width() const { return _width; }

void CurveTexture::ensure_default_setup(float p_min, float p_max)
{
	if (texture_mode == TEXTURE_MODE_XYZ) {
		if (_curve_x.is_null()) {
			Ref<Curve> curve = Ref<Curve>(memnew(Curve));
			curve->add_point(Vector2(0, 1));
			curve->add_point(Vector2(1, 1));
			curve->set_min_value(p_min);
			curve->set_max_value(p_max);
			set_curve_x(curve);
		}
		if (_curve_y.is_null()) {
			Ref<Curve> curve = Ref<Curve>(memnew(Curve));
			curve->add_point(Vector2(0, 1));
			curve->add_point(Vector2(1, 1));
			curve->set_min_value(p_min);
			curve->set_max_value(p_max);
			set_curve_y(curve);
		}
		if (_curve_z.is_null()) {
			Ref<Curve> curve = Ref<Curve>(memnew(Curve));
			curve->add_point(Vector2(0, 1));
			curve->add_point(Vector2(1, 1));
			curve->set_min_value(p_min);
			curve->set_max_value(p_max);
			set_curve_z(curve);
		}
	}
	else if (_curve.is_null()) {
		Ref<Curve> curve = Ref<Curve>(memnew(Curve));
		curve->add_point(Vector2(0, 1));
		curve->add_point(Vector2(1, 1));
		curve->set_min_value(p_min);
		curve->set_max_value(p_max);
		set_curve(curve);
	}
}

void CurveTexture::set_curve(Ref<Curve> p_curve)
{
	if (_curve != p_curve) {
		_curve = p_curve;
		_update();
	}
}

Ref<Curve> CurveTexture::get_curve() const { return _curve; }

void CurveTexture::set_curve_x(Ref<Curve> p_curve)
{
	if (_curve_x == p_curve && texture_mode == TEXTURE_MODE_XYZ) {
		return;
	}
	_curve_x = p_curve;
	texture_mode = TEXTURE_MODE_XYZ;
	_update();
}

Ref<Curve> CurveTexture::get_curve_x() const { return _curve_x; }

void CurveTexture::set_curve_y(Ref<Curve> p_curve)
{
	if (_curve_y == p_curve && texture_mode == TEXTURE_MODE_XYZ) {
		return;
	}
	_curve_y = p_curve;
	texture_mode = TEXTURE_MODE_XYZ;
	_update();
}

Ref<Curve> CurveTexture::get_curve_y() const { return _curve_y; }

void CurveTexture::set_curve_z(Ref<Curve> p_curve)
{
	if (_curve_z == p_curve && texture_mode == TEXTURE_MODE_XYZ) {
		return;
	}
	_curve_z = p_curve;
	texture_mode = TEXTURE_MODE_XYZ;
	_update();
}

Ref<Curve> CurveTexture::get_curve_z() const { return _curve_z; }

void CurveTexture::set_texture_mode(TextureMode p_mode)
{
	ERR_FAIL_COND(p_mode < TEXTURE_MODE_RGB || p_mode > TEXTURE_MODE_XYZ);
	if (texture_mode == p_mode) {
		return;
	}
	texture_mode = p_mode;
	_update();
}

CurveTexture::TextureMode CurveTexture::get_texture_mode() const { return texture_mode; }

void CurveTexture::_update()
{
	if (!Renderer::is_initialized()) {
		emit_changed();
		return;
	}

	const int channels = (texture_mode == TEXTURE_MODE_RED) ? 1 : 3;
	Vector<uint8_t> data;
	data.resize(_width * sizeof(float) * channels);

	{
		uint8_t* wd8 = data.ptrw();
		float* wd = reinterpret_cast<float*>(wd8);

		if (texture_mode == TEXTURE_MODE_XYZ) {
			if (_curve_x.is_valid()) {
				Curve& curve_x = *_curve_x;
				for (int i = 0; i < _width; ++i) {
					float t = i / static_cast<float>(_width);
					wd[i * 3 + 0] = curve_x.sample_baked(t);
				}
			}
			else {
				for (int i = 0; i < _width; ++i) {
					wd[i * 3 + 0] = 0.0f;
				}
			}

			if (_curve_y.is_valid()) {
				Curve& curve_y = *_curve_y;
				for (int i = 0; i < _width; ++i) {
					float t = i / static_cast<float>(_width);
					wd[i * 3 + 1] = curve_y.sample_baked(t);
				}
			}
			else {
				for (int i = 0; i < _width; ++i) {
					wd[i * 3 + 1] = 0.0f;
				}
			}

			if (_curve_z.is_valid()) {
				Curve& curve_z = *_curve_z;
				for (int i = 0; i < _width; ++i) {
					float t = i / static_cast<float>(_width);
					wd[i * 3 + 2] = curve_z.sample_baked(t);
				}
			}
			else {
				for (int i = 0; i < _width; ++i) {
					wd[i * 3 + 2] = 0.0f;
				}
			}
		}
		else if (_curve.is_valid()) {
			Curve& curve = *_curve;
			for (int i = 0; i < _width; ++i) {
				float t = i / static_cast<float>(_width);
				float v = curve.sample_baked(t);
				if (texture_mode == TEXTURE_MODE_RGB) {
					wd[i * 3 + 0] = v;
					wd[i * 3 + 1] = v;
					wd[i * 3 + 2] = v;
				}
				else {
					wd[i] = v;
				}
			}
		}
		else {
			for (int i = 0; i < _width * channels; ++i) {
				wd[i] = 0.0f;
			}
		}
	}

	const Image::Format new_format =
		(texture_mode == TEXTURE_MODE_RED) ? Image::FORMAT_RF : Image::FORMAT_RGBF;
	const Image::Format old_format =
		(_current_texture_mode == TEXTURE_MODE_RED) ? Image::FORMAT_RF : Image::FORMAT_RGBF;

	Ref<Image> image = memnew(Image(_width, 1, false, new_format, data));

	if (_texture.is_valid()) {
		if (old_format != new_format || _current_width != _width) {
			RID new_texture = Renderer::texture_2d_create(image);
			Renderer::texture_replace(_texture, new_texture);
		}
		else {
			Renderer::texture_2d_update(_texture, image);
		}
	}
	else {
		_texture = Renderer::texture_2d_create(image);
	}
	_current_texture_mode = texture_mode;
	_current_width = _width;

	emit_changed();
}

RID CurveTexture::get_rid() const
{
	if (!_texture.is_valid() && Renderer::is_initialized()) {
		if (_curve.is_valid() || _curve_x.is_valid() || _curve_y.is_valid() || _curve_z.is_valid()) {
			const_cast<CurveTexture*>(this)->_update();
		}
		if (!_texture.is_valid()) {
			_texture = Renderer::texture_2d_placeholder_create();
		}
	}
	return _texture;
}

CurveTexture::~CurveTexture()
{
	if (_texture.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(_texture);
	}
}

// ---------------------------------------------------------------------------
// GradientTexture2D
// ---------------------------------------------------------------------------

GradientTexture2D::GradientTexture2D(bool p_1d) : is_1d(p_1d)
{
	if (is_1d) {
		width = 256;
		height = 1;
	}
	_queue_update();
}

GradientTexture2D::~GradientTexture2D()
{
	if (texture.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(texture);
	}
}

void GradientTexture2D::set_gradient(Ref<Gradient> p_gradient)
{
	if (gradient == p_gradient) {
		return;
	}
	gradient = p_gradient;
	_queue_update();
	emit_changed();
}

Ref<Gradient> GradientTexture2D::get_gradient() const { return gradient; }

void GradientTexture2D::_queue_update() { update_pending = true; }

void GradientTexture2D::_update() const
{
	update_pending = false;

	if (gradient.is_null() || !Renderer::is_initialized()) {
		return;
	}

	Ref<Image> image;
	if (is_1d) {
		if (use_hdr) {
			image.instantiate(width, 1, false, Image::FORMAT_RGBAF);
			Gradient& g = *gradient;
			for (int i = 0; i < width; i++) {
				float ofs = (width > 1) ? float(i) / (width - 1) : 0.0f;
				image->set_pixel(i, 0, g.get_color_at_offset(ofs));
			}
		}
		else {
			Vector<uint8_t> data;
			data.resize(width * 4);
			{
				uint8_t* wd8 = data.ptrw();
				Gradient& g = *gradient;
				for (int i = 0; i < width; i++) {
					float ofs = (width > 1) ? float(i) / (width - 1) : 0.0f;
					Color c = g.get_color_at_offset(ofs);
					wd8[i * 4 + 0] = uint8_t(c.get_r8());
					wd8[i * 4 + 1] = uint8_t(c.get_g8());
					wd8[i * 4 + 2] = uint8_t(c.get_b8());
					wd8[i * 4 + 3] = uint8_t(c.get_a8());
				}
			}
			image.instantiate(width, 1, false, Image::FORMAT_RGBA8, data);
		}
	}
	else {
		image.instantiate();
		if (gradient->get_point_count() <= 1) {
			image->initialize_data(
				width, height, false, use_hdr ? Image::FORMAT_RGBAF : Image::FORMAT_RGBA8);
			image->fill(
				(gradient->get_point_count() == 1) ? gradient->get_color(0) : Color(0, 0, 0, 1));
		}
		else if (use_hdr) {
			image->initialize_data(width, height, false, Image::FORMAT_RGBAF);
			Gradient& g = *gradient;
			for (int y = 0; y < height; y++) {
				for (int x = 0; x < width; x++) {
					float ofs = _get_gradient_offset_at(x, y);
					image->set_pixel(x, y, g.get_color_at_offset(ofs));
				}
			}
		}
		else {
			Vector<uint8_t> data;
			data.resize(width * height * 4);
			{
				uint8_t* wd8 = data.ptrw();
				Gradient& g = *gradient;
				for (int y = 0; y < height; y++) {
					for (int x = 0; x < width; x++) {
						float ofs = _get_gradient_offset_at(x, y);
						const Color& c = g.get_color_at_offset(ofs);

						wd8[(x + (y * width)) * 4 + 0] = uint8_t(c.get_r8());
						wd8[(x + (y * width)) * 4 + 1] = uint8_t(c.get_g8());
						wd8[(x + (y * width)) * 4 + 2] = uint8_t(c.get_b8());
						wd8[(x + (y * width)) * 4 + 3] = uint8_t(c.get_a8());
					}
				}
			}
			image->set_data(width, height, false, Image::FORMAT_RGBA8, data);
		}
	}

	if (texture.is_valid()) {
		RID new_texture = Renderer::texture_2d_create(image);
		Renderer::texture_replace(texture, new_texture);
	}
	else {
		texture = Renderer::texture_2d_create(image);
	}
	Renderer::texture_set_path(texture, get_path());
}

float GradientTexture2D::_get_gradient_offset_at(int x, int y) const
{
	if (fill_to == fill_from) {
		return 0;
	}
	float ofs = 0;
	Vector2 pos;
	if (width > 1) {
		pos.x = static_cast<float>(x) / (width - 1);
	}
	if (height > 1) {
		pos.y = static_cast<float>(y) / (height - 1);
	}
	if (fill == Fill::FILL_LINEAR) {
		const Vector2 closest =
			Geometry2D::get_closest_point_to_segment_uncapped(pos, fill_from, fill_to);
		ofs = (closest - fill_from).length() / (fill_to - fill_from).length();
		if ((closest - fill_from).dot(fill_to - fill_from) < 0) {
			ofs *= -1;
		}
	}
	else if (fill == Fill::FILL_RADIAL) {
		ofs = (pos - fill_from).length() / (fill_to - fill_from).length();
	}
	else if (fill == Fill::FILL_SQUARE) {
		ofs = MAX(Math::abs(pos.x - fill_from.x), Math::abs(pos.y - fill_from.y)) /
			  MAX(Math::abs(fill_to.x - fill_from.x), Math::abs(fill_to.y - fill_from.y));
	}
	else if (fill == Fill::FILL_CONIC) {
		float rel_angle = (fill_to - fill_from).angle_to(pos - fill_from);
		ofs = Math::fposmod((double)rel_angle, Math::TAU) / Math::TAU;
	}
	if (repeat == Repeat::REPEAT_NONE) {
		ofs = CLAMP(ofs, 0.0, 1.0);
	}
	else if (repeat == Repeat::REPEAT) {
		ofs = Math::fmod(ofs, 1.0f);
		if (ofs < 0) {
			ofs = 1 + ofs;
		}
	}
	else if (repeat == Repeat::REPEAT_MIRROR) {
		ofs = Math::abs(ofs);
		ofs = Math::fmod(ofs, 2.0f);
		if (ofs > 1.0) {
			ofs = 2.0 - ofs;
		}
	}
	return ofs;
}

void GradientTexture2D::set_width(int p_width)
{
	ERR_FAIL_COND_MSG(
		p_width <= 0 || p_width > 16384, "Texture dimensions have to be within 1 to 16384 range.");
	width = p_width;
	_queue_update();
	emit_changed();
}

int GradientTexture2D::get_width() const { return width; }

void GradientTexture2D::set_height(int p_height)
{
	ERR_FAIL_COND_MSG(p_height <= 0 || p_height > 16384,
		"Texture dimensions have to be within 1 to 16384 range.");
	if (is_1d) {
		height = 1;
		return;
	}
	height = p_height;
	_queue_update();
	emit_changed();
}

int GradientTexture2D::get_height() const { return is_1d ? 1 : height; }

void GradientTexture2D::set_use_hdr(bool p_enabled)
{
	if (p_enabled == use_hdr) {
		return;
	}

	use_hdr = p_enabled;
	_queue_update();
	emit_changed();
}

bool GradientTexture2D::is_using_hdr() const { return use_hdr; }

void GradientTexture2D::set_fill_from(Vector2 p_fill_from)
{
	fill_from = p_fill_from;
	_queue_update();
	emit_changed();
}

Vector2 GradientTexture2D::get_fill_from() const { return fill_from; }

void GradientTexture2D::set_fill_to(Vector2 p_fill_to)
{
	fill_to = p_fill_to;
	_queue_update();
	emit_changed();
}

Vector2 GradientTexture2D::get_fill_to() const { return fill_to; }

void GradientTexture2D::set_fill(Fill p_fill)
{
	fill = p_fill;
	_queue_update();
	emit_changed();
}

GradientTexture2D::Fill GradientTexture2D::get_fill() const { return fill; }

void GradientTexture2D::set_repeat(Repeat p_repeat)
{
	repeat = p_repeat;
	_queue_update();
	emit_changed();
}

GradientTexture2D::Repeat GradientTexture2D::get_repeat() const { return repeat; }

RID GradientTexture2D::get_rid() const
{
	if (update_pending) {
		_update();
	}
	if (!texture.is_valid() && Renderer::is_initialized()) {
		texture = Renderer::texture_2d_placeholder_create();
	}
	return texture;
}

Ref<Image> GradientTexture2D::get_image() const
{
	update_now();
	if (!texture.is_valid()) {
		return Ref<Image>();
	}
	return Renderer::texture_2d_get(texture);
}

void GradientTexture2D::update_now() const
{
	if (update_pending) {
		_update();
	}
}

// ---------------------------------------------------------------------------
// BitMap
// ---------------------------------------------------------------------------

void BitMap::create(const Size2i& p_size)
{
	ERR_FAIL_COND(p_size.width < 1);
	ERR_FAIL_COND(p_size.height < 1);

	ERR_FAIL_COND(
		static_cast<int64_t>(p_size.width) * static_cast<int64_t>(p_size.height) > INT32_MAX);

	Error err = bitmask.resize(Math::division_round_up(p_size.width * p_size.height, 8));
	ERR_FAIL_COND(err != OK);

	width = p_size.width;
	height = p_size.height;

	memset(bitmask.ptrw(), 0, bitmask.size());
}

void BitMap::set_bit_rect(const Rect2i& p_rect, bool p_value)
{
	Rect2i current = Rect2i(0, 0, width, height).intersection(p_rect);
	uint8_t* data = bitmask.ptrw();

	for (int i = current.position.x; i < current.position.x + current.size.x; i++) {
		for (int j = current.position.y; j < current.position.y + current.size.y; j++) {
			int ofs = width * j + i;
			int bbyte = ofs / 8;
			int bbit = ofs % 8;

			uint8_t b = data[bbyte];

			if (p_value) {
				b |= (1 << bbit);
			}
			else {
				b &= ~(1 << bbit);
			}

			data[bbyte] = b;
		}
	}
}

int BitMap::get_true_bit_count() const
{
	int ds = bitmask.size();
	const uint8_t* d = bitmask.ptr();
	int c = 0;

	// Fast, almost branchless version.

	for (int i = 0; i < ds; i++) {
		c += (d[i] & (1 << 7)) >> 7;
		c += (d[i] & (1 << 6)) >> 6;
		c += (d[i] & (1 << 5)) >> 5;
		c += (d[i] & (1 << 4)) >> 4;
		c += (d[i] & (1 << 3)) >> 3;
		c += (d[i] & (1 << 2)) >> 2;
		c += (d[i] & (1 << 1)) >> 1;
		c += d[i] & 1;
	}

	return c;
}

void BitMap::set_bitv(const Point2i& p_pos, bool p_value) { set_bit(p_pos.x, p_pos.y, p_value); }

void BitMap::set_bit(int p_x, int p_y, bool p_value)
{
	ERR_FAIL_INDEX(p_x, width);
	ERR_FAIL_INDEX(p_y, height);

	int ofs = width * p_y + p_x;
	int bbyte = ofs / 8;
	int bbit = ofs % 8;

	uint8_t b = bitmask[bbyte];

	if (p_value) {
		b |= (1 << bbit);
	}
	else {
		b &= ~(1 << bbit);
	}

	bitmask.write[bbyte] = b;
}

bool BitMap::get_bitv(const Point2i& p_pos) const { return get_bit(p_pos.x, p_pos.y); }

bool BitMap::get_bit(int p_x, int p_y) const
{
	ERR_FAIL_INDEX_V(p_x, width, false);
	ERR_FAIL_INDEX_V(p_y, height, false);

	int ofs = width * p_y + p_x;
	int bbyte = ofs / 8;
	int bbit = ofs % 8;

	return (bitmask[bbyte] & (1 << bbit)) != 0;
}

Size2i BitMap::get_size() const { return Size2i(width, height); }

Vector<Vector<Vector2>> BitMap::_march_square(const Rect2i& p_rect, const Point2i& p_start) const
{
	int stepx = 0;
	int stepy = 0;
	int prevx = 0;
	int prevy = 0;
	int startx = p_start.x;
	int starty = p_start.y;
	int curx = startx;
	int cury = starty;
	unsigned int count = 0;

	HashMap<Point2i, int> cross_map;

	Vector<Vector2> _points;
	int points_size = 0;

	Vector<Vector<Vector2>> ret;

	// Add starting entry at start of return.
	ret.resize(1);

	do {
		int sv = 0;
		{ // Square value

			/*
			checking the 2x2 pixel grid, assigning these values to each pixel, if not transparent
			+---+---+
			| 1 | 2 |
			+---+---+
			| 4 | 8 | <- current pixel (curx,cury)
			+---+---+
			*/
			Point2i tl = Point2i(curx - 1, cury - 1);
			sv += (p_rect.has_point(tl) && get_bitv(tl)) ? 1 : 0;
			Point2i tr = Point2i(curx, cury - 1);
			sv += (p_rect.has_point(tr) && get_bitv(tr)) ? 2 : 0;
			Point2i bl = Point2i(curx - 1, cury);
			sv += (p_rect.has_point(bl) && get_bitv(bl)) ? 4 : 0;
			Point2i br = Point2i(curx, cury);
			sv += (p_rect.has_point(br) && get_bitv(br)) ? 8 : 0;
			ERR_FAIL_COND_V(sv == 0 || sv == 15, Vector<Vector<Vector2>>());
		}

		switch (sv) {
		case 1:
		case 5:
		case 13:
			/* going UP with these cases:
			1          5           13
			+---+---+  +---+---+  +---+---+
			| 1 |   |  | 1 |   |  | 1 |   |
			+---+---+  +---+---+  +---+---+
			|   |   |  | 4 |   |  | 4 | 8 |
			+---+---+  +---+---+  +---+---+
			*/
			stepx = 0;
			stepy = -1;
			break;

		case 8:
		case 10:
		case 11:
			/* going DOWN with these cases:
			8          10         11
			+---+---+  +---+---+  +---+---+
			|   |   |  |   | 2 |  | 1 | 2 |
			+---+---+  +---+---+  +---+---+
			|   | 8 |  |   | 8 |  |   | 8 |
			+---+---+  +---+---+  +---+---+
			*/
			stepx = 0;
			stepy = 1;
			break;

		case 4:
		case 12:
		case 14:
			/* going LEFT with these cases:
			4          12         14
			+---+---+  +---+---+  +---+---+
			|   |   |  |   |   |  |   | 2 |
			+---+---+  +---+---+  +---+---+
			| 4 |   |  | 4 | 8 |  | 4 | 8 |
			+---+---+  +---+---+  +---+---+
			*/
			stepx = -1;
			stepy = 0;
			break;

		case 2:
		case 3:
		case 7:
			/* going RIGHT with these cases:
			2          3          7
			+---+---+  +---+---+  +---+---+
			|   | 2 |  | 1 | 2 |  | 1 | 2 |
			+---+---+  +---+---+  +---+---+
			|   |   |  |   |   |  | 4 |   |
			+---+---+  +---+---+  +---+---+
			*/
			stepx = 1;
			stepy = 0;
			break;
		case 9:
			/* Going DOWN if coming from the LEFT, otherwise go UP.
			9
			+---+---+
			| 1 |   |
			+---+---+
			|   | 8 |
			+---+---+
			*/

			if (prevx == 1) {
				stepx = 0;
				stepy = 1;
			}
			else {
				stepx = 0;
				stepy = -1;
			}
			break;
		case 6:
			/* Going RIGHT if coming from BELOW, otherwise go LEFT.
			6
			+---+---+
			|   | 2 |
			+---+---+
			| 4 |   |
			+---+---+
			*/

			if (prevy == -1) {
				stepx = 1;
				stepy = 0;
			}
			else {
				stepx = -1;
				stepy = 0;
			}
			break;
		default:
			ERR_PRINT("this shouldn't happen.");
		}

		// Handle crossing points.
		if (sv == 6 || sv == 9) {
			const Point2i cur_pos(curx, cury);

			// Find if this point has occurred before.
			if (HashMap<Point2i, int>::Iterator found = cross_map.find(cur_pos)) {
				// Add points after the previous crossing to the result.
				ret.push_back(_points.slice(found->value + 1, points_size));

				// Remove points after crossing point.
				points_size = found->value + 1;

				// Erase trailing map elements.
				while (cross_map.last() != found) {
					cross_map.remove(cross_map.last());
				}

				cross_map.erase(cur_pos);
			}
			else {
				// Add crossing point to map.
				cross_map.insert(cur_pos, points_size - 1);
			}
		}

		// Small optimization:
		// If the previous direction is same as the current direction,
		// then we should modify the last vector to current.
		curx += stepx;
		cury += stepy;
		if (stepx == prevx && stepy == prevy) {
			_points.set(points_size - 1, Vector2(curx, cury) - p_rect.position);
		}
		else {
			_points.resize(MAX(points_size + 1, _points.size()));
			_points.set(points_size, Vector2(curx, cury) - p_rect.position);
			points_size++;
		}

		count++;
		prevx = stepx;
		prevy = stepy;

		ERR_FAIL_COND_V((int)count > 2 * (width * height + 1), Vector<Vector<Vector2>>());
	} while (curx != startx || cury != starty);

	// Add remaining points to result.
	_points.resize(points_size);

	ret.set(0, _points);

	return ret;
}

static float perpendicular_distance(const Vector2& i, const Vector2& start, const Vector2& end)
{
	float res;
	float slope;
	float intercept;

	if (start.x == end.x) {
		res = Math::abs(i.x - end.x);
	}
	else if (start.y == end.y) {
		res = Math::abs(i.y - end.y);
	}
	else {
		slope = (end.y - start.y) / (end.x - start.x);
		intercept = start.y - (slope * start.x);
		res = Math::abs(slope * i.x - i.y + intercept) / Math::sqrt(Math::pow(slope, 2.0f) + 1.0);
	}
	return res;
}

static Vector<Vector2> rdp(const Vector<Vector2>& v, float optimization)
{
	if (v.size() < 3) {
		return v;
	}

	int index = -1;
	float dist = 0.0;
	// Not looping first and last point.
	for (size_t i = 1, size = v.size(); i < size - 1; ++i) {
		float cdist = perpendicular_distance(v[i], v[0], v[v.size() - 1]);
		if (cdist > dist) {
			dist = cdist;
			index = static_cast<int>(i);
		}
	}
	if (dist > optimization) {
		Vector<Vector2> left, right;
		left.resize(index);
		for (int i = 0; i < index; i++) {
			left.write[i] = v[i];
		}
		right.resize(v.size() - index);
		for (int i = 0; i < right.size(); i++) {
			right.write[i] = v[index + i];
		}
		Vector<Vector2> r1 = rdp(left, optimization);
		Vector<Vector2> r2 = rdp(right, optimization);

		int middle = r1.size();
		r1.resize(r1.size() + r2.size());
		for (int i = 0; i < r2.size(); i++) {
			r1.write[middle + i] = r2[i];
		}
		return r1;
	}
	else {
		Vector<Vector2> ret;
		ret.push_back(v[0]);
		ret.push_back(v[v.size() - 1]);
		return ret;
	}
}

static Vector<Vector2> reduce(const Vector<Vector2>& points, const Rect2i& rect, float epsilon)
{
	int size = points.size();
	// If there are less than 3 points, then we have nothing.
	ERR_FAIL_COND_V(size < 3, Vector<Vector2>());
	// If there are less than 9 points (but more than 3), then we don't need to reduce it.
	if (size < 9) {
		return points;
	}

	float maxEp = MIN(rect.size.width, rect.size.height);
	float ep = CLAMP(epsilon, 0.0, maxEp / 2);
	Vector<Vector2> result = rdp(points, ep);

	Vector2 last = result[result.size() - 1];

	if (last.y > result[0].y && last.distance_to(result[0]) < ep * 0.5f) {
		result.write[0].y = last.y;
		result.resize(result.size() - 1);
	}
	return result;
}

using FillBitsStackEntry = Pair<Point2i, Vector2i>;

static void fill_bits(
	const BitMap* p_src, Ref<BitMap>& p_map, const Point2i& p_pos, const Rect2i& rect)
{
	// Using a custom stack to work iteratively to avoid stack overflow on big bitmaps.
	Vector<FillBitsStackEntry> stack;
	// Tracking size since we won't be shrinking the stack vector.
	int stack_size = 0;

	Point2i pos = p_pos;
	int next_i = 0;
	int next_j = 0;

	bool reenter = true;
	bool popped = false;
	do {
		if (reenter) {
			next_i = pos.x - 1;
			next_j = pos.y - 1;
			reenter = false;
		}

		for (int i = next_i; i <= pos.x + 1; i++) {
			for (int j = next_j; j <= pos.y + 1; j++) {
				if (popped) {
					// The next loop over j must start normally.
					next_j = pos.y - 1;
					popped = false;
					// Skip because an iteration was already executed with current counter values.
					continue;
				}

				if (i < rect.position.x || i >= rect.position.x + rect.size.x) {
					continue;
				}
				if (j < rect.position.y || j >= rect.position.y + rect.size.y) {
					continue;
				}

				if (p_map->get_bit(i, j)) {
					continue;

				}
				else if (p_src->get_bit(i, j)) {
					p_map->set_bit(i, j, true);

					FillBitsStackEntry se(pos, Vector2i(i, j));
					stack.resize(MAX(stack_size + 1, stack.size()));
					stack.set(stack_size, se);
					stack_size++;

					pos = Point2i(i, j);
					reenter = true;
					break;
				}
			}
			if (reenter) {
				break;
			}
		}
		if (!reenter) {
			if (stack_size) {
				FillBitsStackEntry se = stack.get(stack_size - 1);
				stack_size--;
				pos = se.first;
				next_i = se.second.x;
				next_j = se.second.y;
				popped = true;
			}
		}
	} while (reenter || popped);
}

Vector<Vector<Vector2>> BitMap::clip_opaque_to_polygons(const Rect2i& p_rect, float p_epsilon) const
{
	Rect2i r = Rect2i(0, 0, width, height).intersection(p_rect);

	Ref<BitMap> fill;
	fill.instantiate();
	fill->create(get_size());

	Vector<Vector<Vector2>> polygons;
	for (int i = r.position.y; i < r.position.y + r.size.height; i++) {
		for (int j = r.position.x; j < r.position.x + r.size.width; j++) {
			if (!fill->get_bit(j, i) && get_bit(j, i)) {
				fill_bits(this, fill, Point2i(j, i), r);

				for (Vector<Vector2> polygon : _march_square(r, Point2i(j, i))) {
					polygon = reduce(polygon, r, p_epsilon);

					if (polygon.size() < 3) {
						print_verbose("Invalid polygon, skipped");
						continue;
					}

					polygons.push_back(polygon);
				}
			}
		}
	}

	return polygons;
}

void BitMap::grow_mask(int p_pixels, const Rect2i& p_rect)
{
	if (p_pixels == 0) {
		return;
	}

	bool bit_value = p_pixels > 0;
	p_pixels = Math::abs(p_pixels);
	const int pixels2 = p_pixels * p_pixels;

	Rect2i r = Rect2i(0, 0, width, height).intersection(p_rect);

	Ref<BitMap> copy;
	copy.instantiate();
	copy->create(get_size());
	copy->bitmask = bitmask;

	for (int i = r.position.y; i < r.position.y + r.size.height; i++) {
		for (int j = r.position.x; j < r.position.x + r.size.width; j++) {
			if (bit_value == get_bit(j, i)) {
				continue;
			}

			bool found = false;

			for (int y = i - p_pixels; y <= i + p_pixels; y++) {
				for (int x = j - p_pixels; x <= j + p_pixels; x++) {
					bool outside = false;

					if ((x < p_rect.position.x) || (x >= p_rect.position.x + p_rect.size.x) ||
						(y < p_rect.position.y) || (y >= p_rect.position.y + p_rect.size.y)) {
						// Outside of rectangle counts as bit not set.
						if (!bit_value) {
							outside = true;
						}
						else {
							continue;
						}
					}

					float d = Point2(j, i).distance_squared_to(Point2(x, y)) - CMP_EPSILON2;
					if (d > pixels2) {
						continue;
					}

					if (outside || (bit_value == copy->get_bit(x, y))) {
						found = true;
						break;
					}
				}
				if (found) {
					break;
				}
			}

			if (found) {
				set_bit(j, i, bit_value);
			}
		}
	}
}

void BitMap::shrink_mask(int p_pixels, const Rect2i& p_rect) { grow_mask(-p_pixels, p_rect); }

void BitMap::resize(const Size2i& p_new_size)
{
	ERR_FAIL_COND(p_new_size.width < 0 || p_new_size.height < 0);
	if (p_new_size == get_size()) {
		return;
	}

	Ref<BitMap> new_bitmap;
	new_bitmap.instantiate();
	new_bitmap->create(p_new_size);
	// also allow for upscaling
	int lw = (width == 0) ? 0 : p_new_size.width;
	int lh = (height == 0) ? 0 : p_new_size.height;

	float scale_x = ((float)width / p_new_size.width);
	float scale_y = ((float)height / p_new_size.height);
	for (int x = 0; x < lw; x++) {
		for (int y = 0; y < lh; y++) {
			bool new_bit = get_bit(x * scale_x, y * scale_y);
			new_bitmap->set_bit(x, y, new_bit);
		}
	}

	width = new_bitmap->width;
	height = new_bitmap->height;
	bitmask = new_bitmap->bitmask;
}

Ref<Image> BitMap::convert_to_image() const
{
	Ref<Image> image = Image::create_empty(width, height, false, Image::FORMAT_L8);

	for (int i = 0; i < width; i++) {
		for (int j = 0; j < height; j++) {
			image->set_pixel(i, j, get_bit(i, j) ? Color(1, 1, 1) : Color(0, 0, 0));
		}
	}

	return image;
}

void BitMap::blit(const Vector2i& p_pos, const Ref<BitMap>& p_bitmap)
{
	ERR_FAIL_COND_MSG(p_bitmap.is_null(), "It's not a reference to a valid BitMap object.");

	int x = p_pos.x;
	int y = p_pos.y;
	int w = p_bitmap->get_size().width;
	int h = p_bitmap->get_size().height;

	for (int i = 0; i < w; i++) {
		for (int j = 0; j < h; j++) {
			int px = x + i;
			int py = y + j;
			if (px < 0 || px >= width) {
				continue;
			}
			if (py < 0 || py >= height) {
				continue;
			}
			if (p_bitmap->get_bit(i, j)) {
				set_bit(px, py, true);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// SpriteFrames
// ---------------------------------------------------------------------------

void SpriteFrames::add_frame(
	const String& p_anim, const Ref<Texture2D>& p_texture, float p_duration, int p_at_pos)
{
	HashMap<String, Anim>::Iterator E = animations.find(p_anim);
	ERR_FAIL_COND_MSG(!E, "Animation '" + String(p_anim) + "' doesn't exist.");

	p_duration = MAX(SPRITE_FRAME_MINIMUM_DURATION, p_duration);

	Frame frame = {p_texture, p_duration};

	if (p_at_pos >= 0 && p_at_pos < E->value.second.size()) {
		E->value.second.insert(p_at_pos, frame);
	}
	else {
		E->value.second.push_back(frame);
	}

	emit_changed();
}

void SpriteFrames::set_frame(
	const String& p_anim, int p_idx, const Ref<Texture2D>& p_texture, float p_duration)
{
	HashMap<String, Anim>::Iterator E = animations.find(p_anim);
	ERR_FAIL_COND_MSG(!E, "Animation '" + String(p_anim) + "' doesn't exist.");
	ERR_FAIL_COND(p_idx < 0);
	if (p_idx >= E->value.second.size()) {
		return;
	}

	p_duration = MAX(SPRITE_FRAME_MINIMUM_DURATION, p_duration);

	Frame frame = {p_texture, p_duration};

	E->value.second.write[p_idx] = frame;

	emit_changed();
}

int SpriteFrames::get_frame_count(const String& p_anim) const
{
	HashMap<String, Anim>::ConstIterator E = animations.find(p_anim);
	ERR_FAIL_COND_V_MSG(!E, 0, "Animation '" + String(p_anim) + "' doesn't exist.");

	return E->value.second.size();
}

void SpriteFrames::remove_frame(const String& p_anim, int p_idx)
{
	HashMap<String, Anim>::Iterator E = animations.find(p_anim);
	ERR_FAIL_COND_MSG(!E, "Animation '" + String(p_anim) + "' doesn't exist.");

	E->value.second.remove_at(p_idx);

	emit_changed();
}

void SpriteFrames::clear(const String& p_anim)
{
	HashMap<String, Anim>::Iterator E = animations.find(p_anim);
	ERR_FAIL_COND_MSG(!E, "Animation '" + String(p_anim) + "' doesn't exist.");

	E->value.second.clear();

	emit_changed();
}

void SpriteFrames::clear_all()
{
	animations.clear();
	add_animation(SceneString(default_));
}

void SpriteFrames::add_animation(const String& p_anim)
{
	ERR_FAIL_COND_MSG(
		animations.has(p_anim), "SpriteFrames already has animation '" + p_anim + "'.");

	animations[p_anim] = {{5.0, LOOP_LINEAR}, Vector<Frame>()};
}

bool SpriteFrames::has_animation(const String& p_anim) const { return animations.has(p_anim); }

void SpriteFrames::duplicate_animation(const String& p_from, const String& p_to)
{
	ERR_FAIL_COND_MSG(
		!animations.has(p_from), vformat("SpriteFrames doesn't have animation '%s'.", p_from));
	ERR_FAIL_COND_MSG(animations.has(p_to), vformat("Animation '%s' already exists.", p_to));
	animations[p_to] = animations[p_from];
}

void SpriteFrames::remove_animation(const String& p_anim) { animations.erase(p_anim); }

void SpriteFrames::rename_animation(const String& p_prev, const String& p_next)
{
	ERR_FAIL_COND_MSG(
		!animations.has(p_prev), "SpriteFrames doesn't have animation '" + String(p_prev) + "'.");
	ERR_FAIL_COND_MSG(animations.has(p_next), "Animation '" + String(p_next) + "' already exists.");

	Anim anim = animations[p_prev];
	animations.erase(p_prev);
	animations[p_next] = anim;
}

void SpriteFrames::get_animation_list(List<String>* r_animations) const
{
	for (const KeyValue<String, Anim>& E : animations) {
		r_animations->push_back(E.key);
	}
}

Vector<String> SpriteFrames::get_animation_names() const
{
	Vector<String> names;
	for (const KeyValue<String, Anim>& E : animations) {
		names.push_back(E.key);
	}
	names.sort();
	return names;
}

void SpriteFrames::set_animation_speed(const String& p_anim, double p_fps)
{
	ERR_FAIL_COND_MSG(p_fps < 0, "Animation speed cannot be negative (" + itos(p_fps) + ").");
	HashMap<String, Anim>::Iterator E = animations.find(p_anim);
	ERR_FAIL_COND_MSG(!E, "Animation '" + String(p_anim) + "' doesn't exist.");
	E->value.first.first = p_fps;
}

double SpriteFrames::get_animation_speed(const String& p_anim) const
{
	HashMap<String, Anim>::ConstIterator E = animations.find(p_anim);
	ERR_FAIL_COND_V_MSG(!E, 0, "Animation '" + String(p_anim) + "' doesn't exist.");
	return E->value.first.first;
}

#ifndef DISABLE_DEPRECATED
void SpriteFrames::set_animation_loop(const String& p_anim, bool p_loop)
{
	set_animation_loop_mode(p_anim, p_loop ? LOOP_LINEAR : LOOP_NONE);
}

bool SpriteFrames::get_animation_loop(const String& p_anim) const
{
	return get_animation_loop_mode(p_anim) == LOOP_LINEAR;
}
#endif

void SpriteFrames::set_animation_loop_mode(const String& p_anim, LoopMode p_loop_mode)
{
	HashMap<String, Anim>::Iterator E = animations.find(p_anim);
	ERR_FAIL_COND_MSG(!E, "Animation '" + String(p_anim) + "' doesn't exist.");
	E->value.first.second = p_loop_mode;
}

SpriteFrames::LoopMode SpriteFrames::get_animation_loop_mode(const String& p_anim) const
{
	HashMap<String, Anim>::ConstIterator E = animations.find(p_anim);
	ERR_FAIL_COND_V_MSG(
		!E, LoopMode::LOOP_NONE, "Animation '" + String(p_anim) + "' doesn't exist.");
	return E->value.first.second;
}

SpriteFrames::SpriteFrames() { add_animation(SceneString(default_)); }

void SpriteFrames::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) const {}

// ---------------------------------------------------------------------------
// CompressedTexture2D
// ---------------------------------------------------------------------------

static const char* compression_mode_names[7] = {
	"Lossless", "Lossy", "Basis Universal", "S3TC", "ETC2", "BPTC", "ASTC"};

static CompressedTexture2D::CompressionMode get_expected_compression_mode(Image::Format format)
{
	if ((format >= Image::FORMAT_DXT1 && format <= Image::FORMAT_RGTC_RG) ||
		format == Image::FORMAT_DXT5_RA_AS_RG) {
		return CompressedTexture2D::COMPRESSION_MODE_S3TC;
	}
	else if (format >= Image::FORMAT_ETC && format <= Image::FORMAT_ETC2_RA_AS_RG) {
		return CompressedTexture2D::COMPRESSION_MODE_ETC2;
	}
	else if (format >= Image::FORMAT_BPTC_RGBA && format <= Image::FORMAT_BPTC_RGBFU) {
		return CompressedTexture2D::COMPRESSION_MODE_BPTC;
	}
	else if ((format >= Image::FORMAT_ASTC_4x4 && format <= Image::FORMAT_ASTC_8x8_HDR) ||
			 (format >= Image::FORMAT_ASTC_6x6 && format <= Image::FORMAT_ASTC_6x6_HDR)) {
		return CompressedTexture2D::COMPRESSION_MODE_ASTC;
	}
	ERR_FAIL_V(CompressedTexture2D::COMPRESSION_MODE_LOSSLESS);
}

Error CompressedTexture2D::_load_data(const String& p_path, int& r_width, int& r_height,
	Ref<Image>& image, bool& r_request_3d, bool& r_request_normal, bool& r_request_roughness,
	int& mipmap_limit, int p_size_limit)
{
	alpha_cache.unref();

	ERR_FAIL_COND_V(image.is_null(), ERR_INVALID_PARAMETER);

	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	ERR_FAIL_COND_V_MSG(f.is_null(), ERR_CANT_OPEN, vformat("Unable to open file: %s.", p_path));

	uint8_t header[4];
	f->get_buffer(header, 4);
	if (header[0] != 'G' || header[1] != 'S' || header[2] != 'T' || header[3] != '2') {
		ERR_FAIL_V_MSG(ERR_FILE_CORRUPT, "Compressed texture file is corrupt (Bad header).");
	}

	uint32_t version = f->get_32();

	if (version > FORMAT_VERSION) {
		ERR_FAIL_V_MSG(ERR_FILE_CORRUPT, "Compressed texture file is too new.");
	}
	r_width = f->get_32();
	r_height = f->get_32();
	uint32_t df = f->get_32(); // data format

	// skip reserved
	mipmap_limit = int(f->get_32());
	// reserved
	f->get_32();
	f->get_32();
	f->get_32();

#ifdef TOOLS_ENABLED
	r_request_3d = request_3d_callback && df & FORMAT_BIT_DETECT_3D;
	r_request_roughness = request_roughness_callback && df & FORMAT_BIT_DETECT_ROUGNESS;
	r_request_normal = request_normal_callback && df & FORMAT_BIT_DETECT_NORMAL;
#else
	r_request_3d = false;
	r_request_roughness = false;
	r_request_normal = false;
#endif
	if (!(df & FORMAT_BIT_STREAM)) {
		p_size_limit = 0;
	}

	image = load_image_from_file(f, p_size_limit);

	if (image.is_null() || image->is_empty()) {
		return ERR_CANT_OPEN;
	}

	return OK;
}

void CompressedTexture2D::set_path(const String& p_path, bool p_take_over)
{
	if (texture.is_valid()) {
		Renderer::texture_set_path(texture, p_path);
	}

	Resource::set_path(p_path, p_take_over);
}

void CompressedTexture2D::_requested_3d(void* p_ud)
{
	CompressedTexture2D* ct = (CompressedTexture2D*)p_ud;
	Ref<CompressedTexture2D> ctex(ct);
	ERR_FAIL_NULL(request_3d_callback);
	request_3d_callback(ctex);
}

void CompressedTexture2D::_requested_roughness(
	void* p_ud, const String& p_normal_path, RSE::TextureDetectRoughnessChannel p_roughness_channel)
{
	CompressedTexture2D* ct = (CompressedTexture2D*)p_ud;
	Ref<CompressedTexture2D> ctex(ct);
	ERR_FAIL_NULL(request_roughness_callback);
	request_roughness_callback(ctex, p_normal_path, p_roughness_channel);
}

void CompressedTexture2D::_requested_normal(void* p_ud)
{
	CompressedTexture2D* ct = (CompressedTexture2D*)p_ud;
	Ref<CompressedTexture2D> ctex(ct);
	ERR_FAIL_NULL(request_normal_callback);
	request_normal_callback(ctex);
}

CompressedTexture2D::TextureFormatRequestCallback CompressedTexture2D::request_3d_callback =
	nullptr;
CompressedTexture2D::TextureFormatRoughnessRequestCallback
	CompressedTexture2D::request_roughness_callback = nullptr;
CompressedTexture2D::TextureFormatRequestCallback CompressedTexture2D::request_normal_callback =
	nullptr;

bool CompressedTexture2D::keep_all_compressed_buffers = false;

void CompressedTexture2D::_set_data(const Vector<uint8_t>& p_data)
{
	if (p_data.is_empty()) {
		return; // nothing to do
	}

	const uint8_t* data = p_data.ptr();
	uint32_t data_size = p_data.size();
	ERR_FAIL_COND(data_size < 20);
	is_portable = true;
	compression_mode = CompressionMode(decode_uint16(data));
	PortableDataFormat data_format = PortableDataFormat(decode_uint16(data + 2));
	format = Image::Format(decode_uint32(data + 4));
	uint32_t mipmap_count = decode_uint32(data + 8);
	w = int(decode_uint32(data + 12));
	h = int(decode_uint32(data + 16));
	mipmaps = mipmap_count > 1;

	data += 20;
	data_size -= 20;

	Ref<Image> image;

	switch (compression_mode) {
	case COMPRESSION_MODE_LOSSLESS:
	case COMPRESSION_MODE_LOSSY: {
		ImageMemLoadFunc loader_func;
		if (data_format == PORTABLE_DATA_FORMAT_UNDEFINED) {
			loader_func = nullptr;
		}
		else if (data_format == PORTABLE_DATA_FORMAT_PNG) {
			loader_func = Image::_png_mem_unpacker_func;
		}
		else if (data_format == PORTABLE_DATA_FORMAT_WEBP) {
			loader_func = Image::_webp_mem_loader_func;
		}
		else {
			ERR_FAIL();
		}
		Vector<uint8_t> image_data;

		ERR_FAIL_COND(data_size < 4);
		for (uint32_t i = 0; i < mipmap_count; i++) {
			uint32_t mipsize = decode_uint32(data);
			data += 4;
			data_size -= 4;
			ERR_FAIL_COND(mipsize > data_size);
			Ref<Image> img = loader_func == nullptr ? memnew(Image(data, data_size))
													: Ref<Image>(loader_func(data, data_size));
			ERR_FAIL_COND(img->is_empty());
			if (img->get_format() != format) { // May happen due to webp/png in the tiny mipmaps.
				img->convert(format);
			}
			image_data.append_array(img->get_data());

			data += mipsize;
			data_size -= mipsize;
		}

		image.instantiate(w, h, mipmaps, format, image_data);
	} break;
	case COMPRESSION_MODE_BASIS_UNIVERSAL: {
		ERR_FAIL_NULL(Image::basis_universal_unpacker_ptr);
		image = Image::basis_universal_unpacker_ptr(data, data_size);
		format = image->get_format();
	} break;
	case COMPRESSION_MODE_S3TC:
	case COMPRESSION_MODE_ETC2:
	case COMPRESSION_MODE_BPTC:
	case COMPRESSION_MODE_ASTC: {
		image.instantiate(w, h, mipmaps, format, p_data.slice(20));
	} break;
	}
	ERR_FAIL_COND(image.is_null());

	if (texture.is_null()) {
		texture = Renderer::texture_2d_create(image);
	}
	else {
		RID new_texture = Renderer::texture_2d_create(image);
		Renderer::texture_replace(texture, new_texture);
	}

	image_stored = true;
	size_override = Size2(w, h);
	Renderer::texture_set_size_override(texture, size_override.width, size_override.height);
	alpha_cache.unref();

	if (keep_all_compressed_buffers || keep_compressed_buffer) {
		compressed_buffer = p_data;
	}
	else {
		compressed_buffer.clear();
	}
}

Vector<uint8_t> CompressedTexture2D::_get_data() const { return compressed_buffer; }

CompressedTexture2D::CompressionMode CompressedTexture2D::get_compression_mode() const
{
	return compression_mode;
}

void CompressedTexture2D::create_from_image(const Ref<Image>& p_image,
	CompressionMode p_compression_mode, bool p_normal_map, float p_lossy_quality)
{
	ERR_FAIL_COND(p_image.is_null() || p_image->is_empty());

	Vector<uint8_t> buffer;

	buffer.resize(20);
	encode_uint16(p_compression_mode, buffer.ptrw());
	encode_uint16(PORTABLE_DATA_FORMAT_UNDEFINED, buffer.ptrw() + 2);
	encode_uint32(p_image->get_format(), buffer.ptrw() + 4);
	encode_uint32(p_image->get_mipmap_count() + 1, buffer.ptrw() + 8);
	encode_uint32(p_image->get_width(), buffer.ptrw() + 12);
	encode_uint32(p_image->get_height(), buffer.ptrw() + 16);

	switch (p_compression_mode) {
	case COMPRESSION_MODE_LOSSLESS:
	case COMPRESSION_MODE_LOSSY: {
		bool lossless_force_png =
			GLOBAL_GET_CACHED(bool, "rendering/textures/lossless_compression/force_png") ||
			!Image::_webp_mem_loader_func; // WebP module disabled.
		bool use_webp = !lossless_force_png && p_image->get_width() <= 16383 &&
						p_image->get_height() <= 16383; // WebP has a size limit.
		for (int i = 0; i < p_image->get_mipmap_count() + 1; i++) {
			Vector<uint8_t> data;
			if (p_compression_mode == COMPRESSION_MODE_LOSSY) {
				data = Image::webp_lossy_packer(
					i ? p_image->get_image_from_mipmap(i) : p_image, p_lossy_quality);
				encode_uint16(PORTABLE_DATA_FORMAT_WEBP, buffer.ptrw() + 2);
			}
			else {
				if (use_webp) {
					data = Image::webp_lossless_packer(
						i ? p_image->get_image_from_mipmap(i) : p_image);
					encode_uint16(PORTABLE_DATA_FORMAT_WEBP, buffer.ptrw() + 2);
				}
				else {
					data = Image::png_packer(i ? p_image->get_image_from_mipmap(i) : p_image);
					encode_uint16(PORTABLE_DATA_FORMAT_PNG, buffer.ptrw() + 2);
				}
			}
			int data_len = data.size();
			buffer.resize(buffer.size() + 4);
			encode_uint32(data_len, buffer.ptrw() + buffer.size() - 4);
			buffer.append_array(data);
		}
	} break;
	case COMPRESSION_MODE_BASIS_UNIVERSAL: {
#ifdef TOOLS_ENABLED
		ERR_FAIL_COND(p_image->is_compressed());
		encode_uint16(PORTABLE_DATA_FORMAT_BASIS_UNIVERSAL, buffer.ptrw() + 2);
		Image::UsedChannels uc = p_image->detect_used_channels(
			p_normal_map ? Image::COMPRESS_SOURCE_NORMAL : Image::COMPRESS_SOURCE_GENERIC);
		Vector<uint8_t> budata = Image::basis_universal_packer(p_image, uc, basisu_params);
		buffer.append_array(budata);
#else
		ERR_FAIL_MSG("Basis Universal compression can only run in editor build.");
#endif
	} break;
	case COMPRESSION_MODE_S3TC:
	case COMPRESSION_MODE_ETC2:
	case COMPRESSION_MODE_BPTC:
	case COMPRESSION_MODE_ASTC: {
		encode_uint16(PORTABLE_DATA_FORMAT_IMAGE, buffer.ptrw() + 2);
		Ref<Image> copy = p_image;
		if (p_image->is_compressed()) {
			CompressionMode expected_compression_mode =
				get_expected_compression_mode(p_image->get_format());
			ERR_FAIL_COND_MSG(expected_compression_mode != p_compression_mode,
				vformat("Mismatched compression mode for image format %s, expected %s, got %s.",
					Image::get_format_name(p_image->get_format()),
					compression_mode_names[expected_compression_mode],
					compression_mode_names[p_compression_mode]));
		}
		encode_uint32(copy->get_format(), buffer.ptrw() + 4);
		buffer.append_array(copy->get_data());
	} break;
	}

	_set_data(buffer);
}

void CompressedTexture2D::update(const Ref<Image>& p_image)
{
	ERR_FAIL_COND_MSG(p_image.is_null(), "Invalid image");
	ERR_FAIL_COND_MSG(texture.is_null(), "Texture is not initialized.");
	ERR_FAIL_COND_MSG(p_image->get_width() != w || p_image->get_height() != h,
		"The new image dimensions must match the texture size.");
	ERR_FAIL_COND_MSG(p_image->get_format() != format,
		"The new image format must match the texture's image format.");
	ERR_FAIL_COND_MSG(mipmaps != p_image->has_mipmaps(),
		"The new image mipmaps configuration must match the texture's image mipmaps configuration");

	Renderer::texture_2d_update(texture, p_image);
	alpha_cache.unref();
	image_stored = true;
	emit_changed();
}

void CompressedTexture2D::set_size_override(const Size2& p_size)
{
	size_override = p_size;
	if (p_size.width > 0) {
		w = int(p_size.width);
	}
	if (p_size.height > 0) {
		h = int(p_size.height);
	}
	Renderer::texture_set_size_override(texture, size_override.width, size_override.height);
}

Size2 CompressedTexture2D::get_size_override() const { return size_override; }

void CompressedTexture2D::set_keep_all_compressed_buffers(bool p_keep)
{
	keep_all_compressed_buffers = p_keep;
}

bool CompressedTexture2D::is_keeping_all_compressed_buffers()
{
	return keep_all_compressed_buffers;
}

void CompressedTexture2D::set_keep_compressed_buffer(bool p_keep)
{
	keep_compressed_buffer = p_keep;
	if (!p_keep) {
		compressed_buffer.clear();
	}
}

bool CompressedTexture2D::is_keeping_compressed_buffer() const
{
	return keep_compressed_buffer;
}

void CompressedTexture2D::set_basisu_compressor_params(
	int p_uastc_level, float p_rdo_quality_loss)
{
	basisu_params.first = p_uastc_level;
	basisu_params.second = p_rdo_quality_loss;
}

Image::Format CompressedTexture2D::get_format() const { return format; }

String CompressedTexture2D::get_load_path() const { return path_to_file; }

int CompressedTexture2D::get_width() const { return w; }

int CompressedTexture2D::get_height() const { return h; }

RID CompressedTexture2D::get_rid() const
{
	if (!texture.is_valid()) {
		texture = Renderer::texture_2d_placeholder_create();
	}
	return texture;
}

void CompressedTexture2D::draw(
	RID p_canvas_item, const Point2& p_pos, const Color& p_modulate, bool p_transpose) const
{
	if ((w | h) == 0) {
		return;
	}
	Renderer::canvas_item_add_texture_rect(
		p_canvas_item, Rect2(p_pos, Size2(w, h)), texture, false, p_modulate, p_transpose);
}

void CompressedTexture2D::draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile,
	const Color& p_modulate, bool p_transpose) const
{
	if ((w | h) == 0) {
		return;
	}
	Renderer::canvas_item_add_texture_rect(
		p_canvas_item, p_rect, texture, p_tile, p_modulate, p_transpose);
}

void CompressedTexture2D::draw_rect_region(RID p_canvas_item, const Rect2& p_rect,
	const Rect2& p_src_rect, const Color& p_modulate, bool p_transpose, bool p_clip_uv) const
{
	if ((w | h) == 0) {
		return;
	}
	Renderer::canvas_item_add_texture_rect_region(
		p_canvas_item, p_rect, texture, p_src_rect, p_modulate, p_transpose, p_clip_uv);
}

bool CompressedTexture2D::is_pixel_opaque(int p_x, int p_y) const
{
	if (alpha_cache.is_valid()) {
		int aw = int(alpha_cache->get_size().width);
		int ah = int(alpha_cache->get_size().height);
		if (aw == 0 || ah == 0 || w == 0 || h == 0) {
			return true;
		}

		int x = p_x * aw / w;
		int y = p_y * ah / h;

		x = CLAMP(x, 0, aw - 1);
		y = CLAMP(y, 0, ah - 1);

		return alpha_cache->get_bit(x, y);
	}

	return true;
}

bool CompressedTexture2D::has_alpha() const
{
	if (is_portable) {
		return (format == Image::FORMAT_LA8 || format == Image::FORMAT_RGBA8);
	}
	return false;
}

Ref<Image> CompressedTexture2D::get_image() const
{
	if (is_portable && !image_stored) {
		return Ref<Image>();
	}
	if (texture.is_valid()) {
		return Renderer::texture_2d_get(texture);
	}
	else {
		return Ref<Image>();
	}
}

void CompressedTexture2D::reload_from_file()
{
	String path = get_path();
	if (!path.is_resource_file()) {
		return;
	}

	path = ResourceLoader::path_remap(path);   // remap for translation
	path = ResourceLoader::import_remap(path); // remap for import
	if (!path.is_resource_file()) {
		return;
	}

	load(path);
}

Error CompressedTexture2D::load(const String& p_path)
{
	int lw, lh;
	Ref<Image> image;
	image.instantiate();

	bool request_3d = false;
	bool request_normal = false;
	bool request_roughness = false;
	int mipmap_limit = 0;

	Error err = _load_data(p_path, lw, lh, image, request_3d, request_normal, request_roughness,
		mipmap_limit);
	if (err != OK) {
		return err;
	}

	path_to_file = p_path;

	if (texture.is_valid()) {
		RID new_texture = Renderer::texture_2d_create(image);
		Renderer::texture_replace(texture, new_texture);
	}
	else {
		texture = Renderer::texture_2d_create(image);
	}
	if (lw || lh) {
		Renderer::texture_set_size_override(texture, lw, lh);
	}

	w = lw;
	h = lh;
	format = image->get_format();
	mipmaps = image->has_mipmaps();
	is_portable = false;
	image_stored = true;
	alpha_cache.unref();

	if (get_path().is_empty()) {
		Renderer::texture_set_path(texture, p_path);
	}
	else {
		Renderer::texture_set_path(texture, get_path());
	}

	emit_changed();
	return OK;
}

Ref<Image> CompressedTexture2D::load_image_from_file(Ref<FileAccess> f, int p_size_limit)
{
	uint32_t data_format = f->get_32();
	uint32_t w = f->get_16();
	uint32_t h = f->get_16();
	uint32_t mipmaps = f->get_32();
	Image::Format format = Image::Format(f->get_32());

	if (data_format == DATA_FORMAT_PNG || data_format == DATA_FORMAT_WEBP) {
		// look for a PNG or WebP file inside

		int sw = w;
		int sh = h;

		// mipmaps need to be read independently, they will be later combined
		Vector<Ref<Image>> mipmap_images;
		uint64_t total_size = 0;

		for (uint32_t i = 0; i < mipmaps + 1; i++) {
			uint32_t size = f->get_32();

			if (p_size_limit > 0 && i < (mipmaps - 1) && (sw > p_size_limit || sh > p_size_limit)) {
				// can't load this due to size limit
				sw = MAX(sw >> 1, 1);
				sh = MAX(sh >> 1, 1);
				f->seek(f->get_position() + size);
				continue;
			}

			Vector<uint8_t> pv;
			pv.resize(size);
			{
				uint8_t* wr = pv.ptrw();
				f->get_buffer(wr, size);
			}

			Ref<Image> img;
			if (data_format == DATA_FORMAT_PNG && Image::png_unpacker) {
				img = Image::png_unpacker(pv);
			}
			else if (data_format == DATA_FORMAT_WEBP && Image::webp_unpacker) {
				img = Image::webp_unpacker(pv);
			}

			if (img.is_null() || img->is_empty()) {
				ERR_FAIL_COND_V(img.is_null() || img->is_empty(), Ref<Image>());
			}
			// If the image is compressed and its format doesn't match the desired format, return an
			// empty reference. This is done to avoid recompressing the image on load.
			ERR_FAIL_COND_V(img->is_compressed() && format != img->get_format(), Ref<Image>());

			// The format will actually be the format of the header,
			// as it may have changed on compression.
			if (format != img->get_format()) {
				// Convert the image to the desired format.
				// Note: We are not decompressing the image here, just changing its format.
				// It's important that all images in the texture array share the same format for
				// correct rendering.
				img->convert(format);
			}

			total_size += img->get_data().size();

			mipmap_images.push_back(img);

			sw = MAX(sw >> 1, 1);
			sh = MAX(sh >> 1, 1);
		}

		Ref<Image> image;
		image.instantiate();

		if (mipmap_images.size() == 1) {
			// only one image (which will most likely be the case anyway for this format)
			image = mipmap_images[0];
			return image;
		}
		else {
			// rarer use case, but needs to be supported
			Vector<uint8_t> img_data;
			img_data.resize(total_size);

			{
				uint8_t* wr = img_data.ptrw();

				int ofs = 0;
				for (int i = 0; i < mipmap_images.size(); i++) {
					Vector<uint8_t> id = mipmap_images[i]->get_data();
					int len = id.size();
					const uint8_t* r = id.ptr();
					memcpy(&wr[ofs], r, len);
					ofs += len;
				}
			}

			image->set_data(w, h, true, mipmap_images[0]->get_format(), img_data);
			return image;
		}
	}
	else if (data_format == DATA_FORMAT_BASIS_UNIVERSAL) {
		int sw = w;
		int sh = h;
		uint32_t size = f->get_32();
		if (p_size_limit > 0 && (sw > p_size_limit || sh > p_size_limit)) {
			// can't load this due to size limit
			sw = MAX(sw >> 1, 1);
			sh = MAX(sh >> 1, 1);
			f->seek(f->get_position() + size);
			return Ref<Image>();
		}
		Vector<uint8_t> pv;
		pv.resize(size);
		{
			uint8_t* wr = pv.ptrw();
			f->get_buffer(wr, size);
		}
		Ref<Image> img;
		img = Image::basis_universal_unpacker(pv);
		if (img.is_null() || img->is_empty()) {
			ERR_FAIL_COND_V(img.is_null() || img->is_empty(), Ref<Image>());
		}
		format = img->get_format();
		sw = MAX(sw >> 1, 1);
		sh = MAX(sh >> 1, 1);
		return img;
	}
	else if (data_format == DATA_FORMAT_IMAGE) {
		int size = Image::get_image_data_size(w, h, format, mipmaps ? true : false);

		for (uint32_t i = 0; i < mipmaps + 1; i++) {
			int tw, th;
			int ofs = Image::get_image_mipmap_offset_and_dimensions(w, h, format, i, tw, th);

			if (p_size_limit > 0 && i < mipmaps && (p_size_limit > tw || p_size_limit > th)) {
				if (ofs) {
					f->seek(f->get_position() + ofs);
				}
				continue; // oops, size limit enforced, go to next
			}

			Vector<uint8_t> data;
			data.resize(size - ofs);

			{
				uint8_t* wr = data.ptrw();
				f->get_buffer(wr, data.size());
			}

			Ref<Image> image =
				Image::create_from_data(tw, th, mipmaps - i ? true : false, format, data);

			return image;
		}
	}

	return Ref<Image>();
}

CompressedTexture2D::~CompressedTexture2D()
{
	if (texture.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(texture);
	}
}

// ---------------------------------------------------------------------------
// Compressed Texture ResourceFormatLoader
// ---------------------------------------------------------------------------

static Ref<Resource> _ctex_res_load(const String& p_path,
	const String& p_original_path, Error* r_error, bool p_use_sub_threads, float* r_progress,
	ResourceFormatLoader::CacheMode p_cache_mode)
{
	if (p_path.has_extension("ctex")) {
		Ref<CompressedTexture2D> st;
		st.instantiate();
		Error err = st->load(p_path);
		if (r_error) {
			*r_error = err;
		}
		if (err != OK) {
			return Ref<Resource>();
		}
		return st;
	}

	if (p_path.has_extension("ctexarray") || p_path.has_extension("ccube") ||
		p_path.has_extension("ccubearray")) {
		Ref<TextureLayered> ct;
		if (p_path.has_extension("ctexarray")) {
			ct = memnew(
				TextureLayered(TextureLayered::KIND_COMPRESSED, TextureLayered::LAYERED_TYPE_2D_ARRAY));
		}
		else if (p_path.has_extension("ccube")) {
			ct = memnew(
				TextureLayered(TextureLayered::KIND_COMPRESSED, TextureLayered::LAYERED_TYPE_CUBEMAP));
		}
		else {
			ct = memnew(TextureLayered(
				TextureLayered::KIND_COMPRESSED, TextureLayered::LAYERED_TYPE_CUBEMAP_ARRAY));
		}
		Error err = ct->load(p_path);
		if (r_error) {
			*r_error = err;
		}
		if (err != OK) {
			return Ref<Resource>();
		}
		return ct;
	}

	if (p_path.has_extension("ctex3d")) {
		Ref<Texture3D> st = memnew(Texture3D(Texture3D::KIND_COMPRESSED));
		Error err = st->load(p_path);
		if (r_error) {
			*r_error = err;
		}
		if (err != OK) {
			return Ref<Resource>();
		}
		return st;
	}

	if (r_error) {
		*r_error = ERR_FILE_UNRECOGNIZED;
	}
	return Ref<Resource>();
}

static bool _ctex_res_handles_type(const String& p_type)
{
	return p_type == "CompressedTexture2D" || p_type == "Texture2D" ||
		   p_type == "TextureLayered" || p_type == "Texture3D" || p_type == "Resource";
}

static String _ctex_res_get_type(const String& p_path)
{
	if (p_path.has_extension("ctex")) {
		return "CompressedTexture2D";
	}
	if (p_path.has_extension("ctexarray") || p_path.has_extension("ccube") ||
		p_path.has_extension("ccubearray")) {
		return "TextureLayered";
	}
	if (p_path.has_extension("ctex3d")) {
		return "Texture3D";
	}
	return "";
}

static const char* const _ctex_res_exts[] = { "ctex", "ctexarray", "ccube", "ccubearray", "ctex3d", nullptr };

Ref<ResourceFormatLoader> ResourceFormatLoader::create_compressed_texture_loader()
{
	return Ref<ResourceFormatLoader>(memnew(ResourceFormatLoader(
		_ctex_res_load, _ctex_res_exts, _ctex_res_handles_type, _ctex_res_get_type)));
}

// ---------------------------------------------------------------------------
// Material
// ---------------------------------------------------------------------------

HashMap<Material::Standard3DMaterialKey, Material::CachedShaderEntry, Material::Standard3DMaterialKey>
	Material::std3d_shader_map;
Mutex Material::std3d_shader_map_mutex;
Mutex Material::std3d_material_mutex;
SelfList<Material>::List Material::std3d_dirty_materials;
HashMap<uint64_t, Ref<Material>> Material::materials_for_2d;

Mutex Material::canvas_material_mutex;
SelfList<Material>::List Material::canvas_dirty_materials;
HashMap<Material::CanvasItemMaterialKey, Material::CachedShaderEntry> Material::canvas_shader_map;
Mutex Material::blit_shader_mutex;
RID Material::blit_shader_cache[6];

Mutex Material::particle_dirty_materials_mutex;
SelfList<Material>::List Material::particle_dirty_materials;
Mutex Material::particle_shader_map_mutex;
HashMap<Material::ParticleProcessMaterialKey, Material::CachedShaderEntry,
	Material::ParticleProcessMaterialKey>
	Material::particle_shader_map;
RBSet<String> Material::min_max_properties;

Mutex Material::sky_shader_mutex;
RID Material::procedural_shader_cache[4];
RID Material::panorama_shader_cache[2];
RID Material::physical_shader_cache[4];
RID Material::fog_shader;

static HashMap<uint32_t, RID> untextured_std_mat_shaders;
static HashSet<RID> untextured_std_mat_shader_set;

void Material::set_next_pass(const Ref<Material>& p_pass)
{
	for (Ref<Material> pass_child = p_pass; pass_child.is_valid();
		 pass_child = pass_child->get_next_pass()) {
		ERR_FAIL_COND_MSG(pass_child == this,
			"Can't set as next_pass one of its parents to prevent crashes due to recursive loop.");
	}

	if (next_pass == p_pass) {
		return;
	}

	next_pass = p_pass;

	if (material.is_valid() && Renderer::data) {
		RID next_pass_rid;
		if (next_pass.is_valid()) {
			next_pass_rid = next_pass->get_rid();
		}

		Renderer::material_set_next_pass(material, next_pass_rid);
	}
}

Ref<Material> Material::get_next_pass() const { return next_pass; }

void Material::set_render_priority(int p_priority)
{
	ERR_FAIL_COND(p_priority < RENDER_PRIORITY_MIN);
	ERR_FAIL_COND(p_priority > RENDER_PRIORITY_MAX);

	render_priority = p_priority;

	if (material.is_valid() && Renderer::data) {
		Renderer::material_set_render_priority(material, p_priority);
	}
}

int Material::get_render_priority() const { return render_priority; }

void Material::_mark_ready() { init_state = INIT_STATE_READY; }

bool Material::_can_do_next_pass() const
{
	if (kind == KIND_STANDARD_3D) {
		return true;
	}
	if (kind == KIND_SHADER) {
		return shader_state && shader_state->shader.is_valid() &&
			   shader_state->shader->get_mode() == Shader::MODE_SPATIAL;
	}
	return false;
}

bool Material::_can_use_render_priority() const
{
	if (kind == KIND_STANDARD_3D) {
		return true;
	}
	if (kind == KIND_SHADER) {
		return shader_state && shader_state->shader.is_valid() &&
			   shader_state->shader->get_mode() == Shader::MODE_SPATIAL;
	}
	return false;
}

bool Material::_property_can_revert(const String& p_name) const
{
	if (kind == KIND_SHADER && shader_state && shader_state->shader.is_valid()) {
		if (shader_state->remap_cache.has(p_name)) {
			return true;
		}
		const String sname = p_name;
		return sname == "render_priority" || sname == "next_pass";
	}
	return false;
}

RID Material::get_rid() const
{
	if (is_placeholder) {
		return material;
	}
	switch (kind) {
	case KIND_STANDARD_3D:
		if (std3d_state) {
			const_cast<Material*>(this)->_update_standard_3d_shader();
			const_cast<Material*>(this)->_check_standard_3d_material_rid();
		}
		return material;
	case KIND_SHADER:
		_check_shader_material_rid();
		return material;
	case KIND_CANVAS_ITEM:
		if (canvas_state) {
			if (material.is_null() && Renderer::data) {
				_set_material(Renderer::material_create());
			}
			if (canvas_state->texture_blit && Renderer::data) {
				_update_blit_shader(canvas_state->blend_mode);
				if (!canvas_state->blit_shader_set && material.is_valid()) {
					Renderer::material_set_shader(
						material, blit_shader_cache[int(canvas_state->blend_mode)]);
					canvas_state->blit_shader_set = true;
				}
			}
		}
		return material;
	case KIND_PARTICLE_PROCESS:
		if (particle_state) {
			if (material.is_null() && Renderer::data) {
				_set_material(Renderer::material_create());
			}
			const_cast<Material*>(this)->_update_particle_process_shader();
		}
		return material;
	case KIND_SKY:
		if (sky_state && Renderer::data) {
			if (material.is_null()) {
				_set_material(Renderer::material_create());
			}
			RID s_rid = get_shader_rid();
			if (!sky_state->shader_set && material.is_valid()) {
				Renderer::material_set_shader(material, s_rid);
				sky_state->shader_set = true;
			}
		}
		return material;
	}
	return material;
}

RID Material::get_shader_rid() const
{
	if (is_placeholder) {
		return RID();
	}
	switch (kind) {
	case KIND_STANDARD_3D:
		if (!std3d_state) {
			return RID();
		}
		const_cast<Material*>(this)->_update_standard_3d_shader();
		return std3d_state->shader_rid;
	case KIND_SHADER:
		if (shader_state && shader_state->shader.is_valid()) {
			return shader_state->shader->get_rid();
		}
		return RID();
	case KIND_CANVAS_ITEM:
		if (!canvas_state) {
			return RID();
		}
		if (canvas_state->texture_blit) {
			_update_blit_shader(canvas_state->blend_mode);
			return blit_shader_cache[int(canvas_state->blend_mode)];
		}
		ERR_FAIL_COND_V(!canvas_shader_map.has(canvas_state->current_key), RID());
		return canvas_shader_map[canvas_state->current_key].shader;
	case KIND_PARTICLE_PROCESS:
		if (!particle_state) {
			return RID();
		}
		const_cast<Material*>(this)->_update_particle_process_shader();
		return particle_state->shader_rid;
	case KIND_SKY:
		if (!sky_state) {
			return RID();
		}
		switch (sky_state->mode) {
		case MODE_PROCEDURAL:
			_update_procedural_shader(sky_state->use_debanding, sky_state->sky_cover.is_valid());
			return _get_procedural_shader_cache();
		case MODE_PANORAMA:
			_update_panorama_shader(sky_state->filter);
			return panorama_shader_cache[int(sky_state->filter)];
		case MODE_PHYSICAL:
			_update_physical_shader(sky_state->use_debanding, sky_state->night_sky.is_valid());
			return _get_physical_shader_cache();
		case MODE_FOG:
			_update_fog_shader();
			return fog_shader;
		}
		return RID();
	}
	return RID();
}

Shader::Mode Material::get_shader_mode() const
{
	if (is_placeholder) {
		return Shader::MODE_CANVAS_ITEM;
	}
	switch (kind) {
	case KIND_STANDARD_3D:
		return Shader::MODE_SPATIAL;
	case KIND_SHADER:
		if (shader_state && shader_state->shader.is_valid()) {
			return shader_state->shader->get_mode();
		}
		return Shader::MODE_SPATIAL;
	case KIND_CANVAS_ITEM:
		return (canvas_state && canvas_state->texture_blit)
			? Shader::MODE_TEXTURE_BLIT
			: Shader::MODE_CANVAS_ITEM;
	case KIND_PARTICLE_PROCESS:
		return Shader::MODE_PARTICLES;
	case KIND_SKY:
		return (sky_state && sky_state->mode == MODE_FOG)
			? Shader::MODE_FOG
			: Shader::MODE_SKY;
	}
	return Shader::MODE_MAX;
}

Ref<Resource> Material::create_placeholder() const
{
	Ref<Material> placeholder;
	placeholder.instantiate(kind);
	placeholder->is_placeholder = true;
	return placeholder;
}

Material::Material(Kind p_kind) : kind(p_kind), render_priority(0)
{
	switch (kind) {
	case KIND_STANDARD_3D:
		_init_standard_3d_state(false);
		break;
	case KIND_SHADER:
		shader_state = memnew(ShaderMaterialState);
		break;
	case KIND_CANVAS_ITEM:
		_init_canvas_item_state(false);
		break;
	case KIND_PARTICLE_PROCESS:
		_init_particle_process_state();
		break;
	case KIND_SKY:
		_init_sky_state(MODE_PROCEDURAL);
		break;
	}
}

Material::Material(Kind p_kind, Mode p_sky_mode) : kind(p_kind), render_priority(0)
{
	switch (kind) {
	case KIND_STANDARD_3D:
		_init_standard_3d_state(false);
		break;
	case KIND_SHADER:
		shader_state = memnew(ShaderMaterialState);
		break;
	case KIND_CANVAS_ITEM:
		_init_canvas_item_state(false);
		break;
	case KIND_PARTICLE_PROCESS:
		_init_particle_process_state();
		break;
	case KIND_SKY:
		_init_sky_state(p_sky_mode);
		break;
	}
}

Material::~Material()
{
	switch (kind) {
	case KIND_STANDARD_3D:
		_free_standard_3d_state();
		break;
	case KIND_SHADER:
		if (shader_state) {
			memdelete(shader_state);
			shader_state = nullptr;
		}
		break;
	case KIND_CANVAS_ITEM:
		_free_canvas_item_state();
		break;
	case KIND_PARTICLE_PROCESS:
		_free_particle_process_state();
		break;
	case KIND_SKY:
		_free_sky_state();
		break;
	}

	if (material.is_valid() && Renderer::data) {
		Renderer::free_rid(material);
	}
}

Ref<Shader> Material::get_shader() const
{
	return shader_state ? shader_state->shader : Ref<Shader>();
}

void Material::set_shader(const Ref<Shader>& p_shader)
{
	if (!shader_state || shader_state->shader == p_shader) {
		return;
	}
	shader_state->shader = p_shader;
	_check_shader_material_rid();
	if (_get_material().is_valid() && Renderer::data) {
		Renderer::material_set_shader(
			_get_material(), shader_state->shader.is_valid() ? shader_state->shader->get_rid() : RID());
	}
}

void Material::_check_shader_material_rid() const
{
	if (!shader_state) {
		return;
	}
	MutexLock lock(shader_state->material_rid_mutex);
	if (_get_material().is_null() && Renderer::data) {
		_set_material(Renderer::material_create());
		if (shader_state->shader.is_valid()) {
			Renderer::material_set_shader(_get_material(), shader_state->shader->get_rid());
		}
		if (next_pass.is_valid()) {
			Renderer::material_set_next_pass(_get_material(), next_pass->get_rid());
		}
		if (render_priority != 0) {
			Renderer::material_set_render_priority(_get_material(), render_priority);
		}
	}
}

void Material::init_shaders()
{
}

void Material::finish_shaders()
{
	materials_for_2d.clear();

	{
		MutexLock lock(std3d_shader_map_mutex);
		if (Renderer::data) {
			for (const KeyValue<uint32_t, RID>& E : untextured_std_mat_shaders) {
				if (E.value.is_valid()) {
					Renderer::free_rid(E.value);
				}
			}
		}
		untextured_std_mat_shaders.clear();
		untextured_std_mat_shader_set.clear();
	}

	std3d_dirty_materials.clear();

	cleanup_blit_shaders();
	canvas_dirty_materials.clear();

	particle_dirty_materials.clear();

	cleanup_shader();
}

void Material::flush_changes()
{
	SelfList<Material>::List copy;
	{
		MutexLock lock(std3d_material_mutex);
		while (SelfList<Material>* E = std3d_dirty_materials.first()) {
			std3d_dirty_materials.remove(E);
			copy.add(E);
		}
	}

	while (SelfList<Material>* E = copy.first()) {
		E->self()->_update_standard_3d_shader();
		copy.remove(E);
	}

	{
		MutexLock lock(canvas_material_mutex);
		while (canvas_dirty_materials.first()) {
			canvas_dirty_materials.first()->self()->_update_canvas_item_shader();
			canvas_dirty_materials.first()->remove_from_list();
		}
	}

	{
		MutexLock lock(particle_dirty_materials_mutex);
		while (particle_dirty_materials.first()) {
			particle_dirty_materials.first()->self()->_update_particle_process_shader();
			particle_dirty_materials.first()->remove_from_list();
		}
	}
}

// ---------------------------------------------------------------------------
// Material (KIND_STANDARD_3D)
// ---------------------------------------------------------------------------

void Material::_update_standard_3d_shader()
{
	if (!std3d_state) {
		return;
	}
	Standard3DState& s = *std3d_state;

	if (!_is_initialized()) {
		_mark_ready();
	}

	bool has_any_texture = false;
	for (int i = 0; i < TEXTURE_MAX; i++) {
		if (s.textures[i].is_valid()) {
			has_any_texture = true;
			break;
		}
	}

	// Shared UBO-parameterized procedural 3D material shader path (1 compiled shader per render mode)
	if (!has_any_texture && Renderer::data) {
		const bool use_alpha = (s.transparency != TRANSPARENCY_DISABLED);
		const uint32_t mode_key =
			(uint32_t(s.blend_mode) & 0x7u) |
			((uint32_t(s.depth_draw_mode) & 0x3u) << 3) |
			((uint32_t(s.cull_mode) & 0x3u) << 5) |
			((uint32_t(s.shading_mode) & 0x3u) << 7) |
			((use_alpha ? 1u : 0u) << 9) |
			((s.flags[FLAG_ALBEDO_FROM_VERTEX_COLOR] ? 1u : 0u) << 10) |
			((s.flags[FLAG_DONT_RECEIVE_SHADOWS] ? 1u : 0u) << 11) |
			((s.flags[FLAG_DISABLE_AMBIENT_LIGHT] ? 1u : 0u) << 12) |
			((s.flags[FLAG_DISABLE_FOG] ? 1u : 0u) << 13) |
			((uint32_t(s.diffuse_mode) & 0x7u) << 14) |
			((uint32_t(s.specular_mode) & 0x7u) << 17) |
			((s.flags[FLAG_SRGB_VERTEX_COLOR] ? 1u : 0u) << 20);

		RID target_shader_rid;
		{
			MutexLock lock(std3d_shader_map_mutex);
			CachedShaderEntry* v = std3d_shader_map.getptr(s.current_key);
			if (v) {
				v->users--;
				if (v->users == 0) {
					Renderer::free_rid(v->shader);
					std3d_shader_map.erase(s.current_key);
				}
				s.shader_rid = RID();
			}
			s.current_key = Standard3DMaterialKey();
			s.current_key.invalid_key = 1;

			if (const RID* cached = untextured_std_mat_shaders.getptr(mode_key)) {
				target_shader_rid = *cached;
			}
		}

		if (target_shader_rid.is_null()) {
			String code = "shader_type spatial;\nrender_mode ";
			switch (s.blend_mode) {
			case BLEND_MODE_MIX:
				code += "blend_mix";
				break;
			case BLEND_MODE_ADD:
				code += "blend_add";
				break;
			case BLEND_MODE_SUB:
				code += "blend_sub";
				break;
			case BLEND_MODE_MUL:
				code += "blend_mul";
				break;
			case BLEND_MODE_PREMULT_ALPHA:
				code += "blend_premul_alpha";
				break;
			default:
				code += "blend_mix";
				break;
			}
			switch (s.depth_draw_mode) {
			case DEPTH_DRAW_OPAQUE_ONLY:
				code += ", depth_draw_opaque";
				break;
			case DEPTH_DRAW_ALWAYS:
				code += ", depth_draw_always";
				break;
			case DEPTH_DRAW_DISABLED:
				code += ", depth_draw_never";
				break;
			default:
				break;
			}
			switch (s.cull_mode) {
			case CULL_BACK:
				code += ", cull_back";
				break;
			case CULL_FRONT:
				code += ", cull_front";
				break;
			case CULL_DISABLED:
				code += ", cull_disabled";
				break;
			default:
				break;
			}
			switch (s.diffuse_mode) {
			case DIFFUSE_BURLEY:
				code += ", diffuse_burley";
				break;
			case DIFFUSE_LAMBERT:
				code += ", diffuse_lambert";
				break;
			case DIFFUSE_LAMBERT_WRAP:
				code += ", diffuse_lambert_wrap";
				break;
			case DIFFUSE_TOON:
				code += ", diffuse_toon";
				break;
			default:
				break;
			}
			switch (s.specular_mode) {
			case SPECULAR_SCHLICK_GGX:
				code += ", specular_schlick_ggx";
				break;
			case SPECULAR_TOON:
				code += ", specular_toon";
				break;
			case SPECULAR_DISABLED:
				code += ", specular_disabled";
				break;
			default:
				break;
			}
			if (s.shading_mode == SHADING_MODE_UNSHADED) {
				code += ", unshaded";
			} else if (s.shading_mode == SHADING_MODE_PER_VERTEX) {
				code += ", vertex_lighting";
			}
			if (s.flags[FLAG_DONT_RECEIVE_SHADOWS]) {
				code += ", shadows_disabled";
			}
			if (s.flags[FLAG_DISABLE_AMBIENT_LIGHT]) {
				code += ", ambient_light_disabled";
			}
			if (s.flags[FLAG_DISABLE_FOG]) {
				code += ", fog_disabled";
			}
			code += ";\n\n"
					"uniform vec4 u_0_albedo;\n"
					"uniform vec4 u_1_emission;\n"
					"uniform vec4 u_2_params;\n\n";
			if (s.flags[FLAG_ALBEDO_FROM_VERTEX_COLOR] && s.flags[FLAG_SRGB_VERTEX_COLOR]) {
				code += "void vertex() {\n"
						"\tif (!OUTPUT_IS_SRGB) {\n"
						"\t\tCOLOR.rgb = mix(pow((COLOR.rgb + vec3(0.055)) * (1.0 / 1.055), vec3(2.4)), COLOR.rgb * (1.0 / 12.92), lessThan(COLOR.rgb, vec3(0.04045)));\n"
						"\t}\n"
						"}\n\n";
			}
			code += "void fragment() {\n"
					"\tvec3 base_col = u_0_albedo.rgb;\n"
					"\tif (!OUTPUT_IS_SRGB) {\n"
					"\t\tbase_col = mix(pow((base_col + vec3(0.055)) * (1.0 / 1.055), vec3(2.4)), base_col * (1.0 / 12.92), lessThan(base_col, vec3(0.04045)));\n"
					"\t}\n";
			if (s.flags[FLAG_ALBEDO_FROM_VERTEX_COLOR]) {
				code += "\tbase_col *= COLOR.rgb;\n";
			}
			code += "\tALBEDO = base_col;\n";
			if (use_alpha) {
				if (s.flags[FLAG_ALBEDO_FROM_VERTEX_COLOR]) {
					code += "\tALPHA = u_0_albedo.a * COLOR.a;\n";
				} else {
					code += "\tALPHA = u_0_albedo.a;\n";
				}
			}
			if (s.shading_mode != SHADING_MODE_UNSHADED) {
				code += "\tROUGHNESS = u_2_params.x;\n"
						"\tMETALLIC = u_2_params.y;\n"
						"\tSPECULAR = u_2_params.z;\n"
						"\tEMISSION = OUTPUT_IS_SRGB ? pow(max(u_1_emission.rgb, vec3(0.0)), vec3(1.0 / 2.2)) : u_1_emission.rgb;\n";
			}
			code += "}\n";

			RID created_rid = Renderer::shader_create_from_code(code);
			bool discard_created = false;
			{
				MutexLock lock(std3d_shader_map_mutex);
				if (const RID* cached = untextured_std_mat_shaders.getptr(mode_key)) {
					target_shader_rid = *cached;
					discard_created = true;
				} else {
					untextured_std_mat_shaders[mode_key] = created_rid;
					untextured_std_mat_shader_set.insert(created_rid);
					target_shader_rid = created_rid;
				}
			}
			if (discard_created && created_rid.is_valid()) {
				Renderer::free_rid(created_rid);
			}
		}

		_check_standard_3d_material_rid();
		if (s.shader_rid != target_shader_rid) {
			bool prev_shared = false;
			if (s.shader_rid.is_valid()) {
				MutexLock lock(std3d_shader_map_mutex);
				prev_shared = untextured_std_mat_shader_set.has(s.shader_rid);
			}
			if (s.shader_rid.is_valid() && !prev_shared) {
				Renderer::free_rid(s.shader_rid);
			}
			s.shader_rid = target_shader_rid;
			if (_get_material().is_valid()) {
				Renderer::material_set_shader(_get_material(), s.shader_rid);
			}
		}

		if (_get_material().is_valid()) {
			const bool has_em = (s.shading_mode != SHADING_MODE_UNSHADED) &&
				(s.features[FEATURE_EMISSION] || s.emission.r > 0.0f || s.emission.g > 0.0f ||
					s.emission.b > 0.0f);
			Color lin_em = has_em ? s.emission.srgb_to_linear() : Color(0.0f, 0.0f, 0.0f, 0.0f);
			const float em_mul = has_em ? MAX(0.0f, s.emission_energy_multiplier) : 0.0f;
			const float ubo_floats[12] = {
				CLAMP(s.albedo.r, 0.0f, 1.0f),
				CLAMP(s.albedo.g, 0.0f, 1.0f),
				CLAMP(s.albedo.b, 0.0f, 1.0f),
				CLAMP(s.albedo.a, 0.0f, 1.0f),
				lin_em.r * em_mul,
				lin_em.g * em_mul,
				lin_em.b * em_mul,
				0.0f,
				CLAMP(s.roughness, 0.0f, 1.0f),
				CLAMP(s.metallic, 0.0f, 1.0f),
				CLAMP(s.specular, 0.0f, 1.0f),
				0.0f,
			};
			Renderer::material_set_param_ubo(
				_get_material(), reinterpret_cast<const uint8_t*>(ubo_floats), sizeof(ubo_floats));
		}
		return;
	}

	Standard3DMaterialKey mk = s.compute_key();
	if (mk == s.current_key) {
		return;
	}

	{
		MutexLock lock(std3d_shader_map_mutex);
		CachedShaderEntry* v = std3d_shader_map.getptr(s.current_key);
		if (v) {
			v->users--;
			if (v->users == 0) {
				s.shader_rid = RID();
				Renderer::free_rid(v->shader);
				std3d_shader_map.erase(s.current_key);
			}
		}

		s.current_key = mk;

		v = std3d_shader_map.getptr(mk);
		if (v) {
			s.shader_rid = v->shader;
			v->users++;

			if (_get_material().is_valid()) {
				Renderer::material_set_shader(_get_material(), s.shader_rid);
			}

			return;
		}
	}

	String texfilter_str;
	String texfilter_height_str;
	switch (s.texture_filter) {
	case TEXTURE_FILTER_NEAREST:
		texfilter_str = "filter_nearest";
		texfilter_height_str = "filter_linear";
		break;
	case TEXTURE_FILTER_LINEAR:
		texfilter_str = "filter_linear";
		texfilter_height_str = "filter_linear";
		break;
	case TEXTURE_FILTER_NEAREST_WITH_MIPMAPS:
		texfilter_str = "filter_nearest_mipmap";
		texfilter_height_str = "filter_linear_mipmap";
		break;
	case TEXTURE_FILTER_LINEAR_WITH_MIPMAPS:
		texfilter_str = "filter_linear_mipmap";
		texfilter_height_str = "filter_linear_mipmap";
		break;
	case TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC:
		texfilter_str = "filter_nearest_mipmap_anisotropic";
		texfilter_height_str = "filter_linear_mipmap_anisotropic";
		break;
	case TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC:
		texfilter_str = "filter_linear_mipmap_anisotropic";
		texfilter_height_str = "filter_linear_mipmap_anisotropic";
		break;
	case TEXTURE_FILTER_MAX:
		break;
	}

	if (s.flags[FLAG_USE_TEXTURE_REPEAT]) {
		texfilter_str += ", repeat_enable";
		texfilter_height_str += ", repeat_enable";
	}
	else {
		texfilter_str += ", repeat_disable";
		texfilter_height_str += ", repeat_disable";
	}

	String code = vformat("// NOTE: Shader automatically converted from " VLTR_VERSION_NAME
						  " " VLTR_VERSION_FULL_CONFIG "'s %s.\n\n",
		s.orm ? "StandardMaterial3D (ORM)" : "StandardMaterial3D");

	code += "shader_type spatial;\nrender_mode ";
	switch (s.blend_mode) {
	case BLEND_MODE_MIX:
		code += "blend_mix";
		break;
	case BLEND_MODE_ADD:
		code += "blend_add";
		break;
	case BLEND_MODE_SUB:
		code += "blend_sub";
		break;
	case BLEND_MODE_MUL:
		code += "blend_mul";
		break;
	case BLEND_MODE_PREMULT_ALPHA:
		code += "blend_premul_alpha";
		break;
	case BLEND_MODE_MAX:
		break;
	}

	DepthDrawMode ddm = s.depth_draw_mode;
	if (s.features[FEATURE_REFRACTION]) {
		ddm = DEPTH_DRAW_ALWAYS;
	}

	switch (ddm) {
	case DEPTH_DRAW_OPAQUE_ONLY:
		code += ", depth_draw_opaque";
		break;
	case DEPTH_DRAW_ALWAYS:
		code += ", depth_draw_always";
		break;
	case DEPTH_DRAW_DISABLED:
		code += ", depth_draw_never";
		break;
	case DEPTH_DRAW_MAX:
		break;
	}

	switch (s.cull_mode) {
	case CULL_BACK:
		code += ", cull_back";
		break;
	case CULL_FRONT:
		code += ", cull_front";
		break;
	case CULL_DISABLED:
		code += ", cull_disabled";
		break;
	case CULL_MAX:
		break;
	}
	switch (s.diffuse_mode) {
	case DIFFUSE_BURLEY:
		code += ", diffuse_burley";
		break;
	case DIFFUSE_LAMBERT:
		code += ", diffuse_lambert";
		break;
	case DIFFUSE_LAMBERT_WRAP:
		code += ", diffuse_lambert_wrap";
		break;
	case DIFFUSE_TOON:
		code += ", diffuse_toon";
		break;
	case DIFFUSE_MAX:
		break;
	}
	switch (s.specular_mode) {
	case SPECULAR_SCHLICK_GGX:
		code += ", specular_schlick_ggx";
		break;
	case SPECULAR_TOON:
		code += ", specular_toon";
		break;
	case SPECULAR_DISABLED:
		code += ", specular_disabled";
		break;
	case SPECULAR_MAX:
		break;
	}
	if (s.features[FEATURE_SUBSURFACE_SCATTERING] && s.flags[FLAG_SUBSURFACE_MODE_SKIN]) {
		code += ", sss_mode_skin";
	}

	if (s.shading_mode == SHADING_MODE_UNSHADED) {
		code += ", unshaded";
	}
	if (s.flags[FLAG_DISABLE_DEPTH_TEST]) {
		code += ", depth_test_disabled";
	}
	else {
		switch (s.depth_test) {
		case DEPTH_TEST_DEFAULT:
			break;
		case DEPTH_TEST_INVERTED:
			code += ", depth_test_inverted";
			break;
		case DEPTH_TEST_MAX:
			break;
		}
	}
	if (s.flags[FLAG_PARTICLE_TRAILS_MODE]) {
		code += ", particle_trails";
	}
	if (s.shading_mode == SHADING_MODE_PER_VERTEX) {
		code += ", vertex_lighting";
	}
	if (s.flags[FLAG_DONT_RECEIVE_SHADOWS]) {
		code += ", shadows_disabled";
	}
	if (s.flags[FLAG_DISABLE_AMBIENT_LIGHT]) {
		code += ", ambient_light_disabled";
	}
	if (s.flags[FLAG_USE_SHADOW_TO_OPACITY]) {
		code += ", shadow_to_opacity";
	}
	if (s.flags[FLAG_DISABLE_FOG]) {
		code += ", fog_disabled";
	}
	if (s.flags[FLAG_DISABLE_SPECULAR_OCCLUSION]) {
		code += ", specular_occlusion_disabled";
	}
	if (s.transparency == TRANSPARENCY_ALPHA_DEPTH_PRE_PASS) {
		code += ", depth_prepass_alpha";
	}

	if (s.transparency == TRANSPARENCY_ALPHA_HASH || s.transparency == TRANSPARENCY_ALPHA_SCISSOR) {
		if (s.alpha_antialiasing_mode == ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE) {
			code += ", alpha_to_coverage";
		}
		else if (s.alpha_antialiasing_mode == ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE) {
			code += ", alpha_to_coverage_and_one";
		}
	}

	code += ";\n";

	if (s.stencil_mode != STENCIL_MODE_DISABLED && s.stencil_flags != 0) {
		code += "stencil_mode ";

		if (s.stencil_flags & STENCIL_FLAG_READ) {
			code += "read";
		}

		if (s.stencil_flags & STENCIL_FLAG_WRITE) {
			if (s.stencil_flags & STENCIL_FLAG_READ) {
				code += ", ";
			}
			code += "write";
		}

		if (s.stencil_flags & STENCIL_FLAG_WRITE_DEPTH_FAIL) {
			if (s.stencil_flags & (STENCIL_FLAG_READ | STENCIL_FLAG_WRITE)) {
				code += ", ";
			}
			code += "write_depth_fail";
		}

		switch (s.stencil_compare) {
		case STENCIL_COMPARE_ALWAYS:
			code += ", compare_always";
			break;
		case STENCIL_COMPARE_LESS:
			code += ", compare_less";
			break;
		case STENCIL_COMPARE_EQUAL:
			code += ", compare_equal";
			break;
		case STENCIL_COMPARE_LESS_OR_EQUAL:
			code += ", compare_less_or_equal";
			break;
		case STENCIL_COMPARE_GREATER:
			code += ", compare_greater";
			break;
		case STENCIL_COMPARE_NOT_EQUAL:
			code += ", compare_not_equal";
			break;
		case STENCIL_COMPARE_GREATER_OR_EQUAL:
			code += ", compare_greater_or_equal";
			break;
		case STENCIL_COMPARE_MAX:
			break;
		}

		code += vformat(", %s;\n", s.stencil_reference);
	}

	code += vformat(R"(
uniform vec4 albedo : source_color;
uniform sampler2D texture_albedo : source_color, %s;
)",
		texfilter_str);

	if (s.grow_enabled) {
		code += "uniform float grow : hint_range(-16.0, 16.0, 0.001);\n";
	}

	if (s.proximity_fade_enabled) {
		code += "uniform float proximity_fade_distance : hint_range(0.0, 4096.0, 0.01);\n";
	}
	if (s.distance_fade != DISTANCE_FADE_DISABLED) {
		code += R"(
uniform float distance_fade_min : hint_range(0.0, 4096.0, 0.01);
uniform float distance_fade_max : hint_range(0.0, 4096.0, 0.01);
)";
	}

	if (s.flags[FLAG_ALBEDO_TEXTURE_MSDF] && s.flags[FLAG_UV1_USE_TRIPLANAR]) {
		String msg = "MSDF is not supported on triplanar materials. Ignoring MSDF in favor of "
					 "triplanar mapping.";
		if (s.textures[TEXTURE_ALBEDO].is_valid()) {
			WARN_PRINT(vformat(
				"%s (albedo %s): " + msg, get_path(), s.textures[TEXTURE_ALBEDO]->get_path()));
		}
		else if (!get_path().is_empty()) {
			WARN_PRINT(vformat("%s: " + msg, get_path()));
		}
		else {
			WARN_PRINT(msg);
		}
	}

	if (s.flags[FLAG_ALBEDO_TEXTURE_MSDF] && !s.flags[FLAG_UV1_USE_TRIPLANAR]) {
		code += R"(
uniform float msdf_pixel_range : hint_range(1.0, 100.0, 1.0);
uniform float msdf_outline_size : hint_range(0.0, 250.0, 1.0);
)";
	}

	if (s.transparency == TRANSPARENCY_ALPHA_SCISSOR) {
		code += "uniform float alpha_scissor_threshold : hint_range(0.0, 1.0, 0.001);\n";
	}
	else if (s.transparency == TRANSPARENCY_ALPHA_HASH) {
		code += "uniform float alpha_hash_scale : hint_range(0.0, 2.0, 0.01);\n";
	}
	if (s.alpha_antialiasing_mode != ALPHA_ANTIALIASING_OFF &&
		(s.transparency == TRANSPARENCY_ALPHA_SCISSOR || s.transparency == TRANSPARENCY_ALPHA_HASH)) {
		code += "uniform float alpha_antialiasing_edge : hint_range(0.0, 1.0, 0.01);\n";
	}

	code += "uniform ivec2 albedo_texture_size;\n";
	code += "uniform float point_size : hint_range(0.1, 128.0, 0.1);\n";

	if (!s.orm) {
		code += vformat(R"(
uniform float roughness : hint_range(0.0, 1.0);
uniform sampler2D texture_metallic : hint_default_white, %s;
uniform vec4 metallic_texture_channel;
)",
			texfilter_str);
		switch (s.roughness_texture_channel) {
		case TEXTURE_CHANNEL_RED: {
			code += vformat(
				"uniform sampler2D texture_roughness : hint_roughness_r, %s;\n", texfilter_str);
		} break;
		case TEXTURE_CHANNEL_GREEN: {
			code += vformat(
				"uniform sampler2D texture_roughness : hint_roughness_g, %s;\n", texfilter_str);
		} break;
		case TEXTURE_CHANNEL_BLUE: {
			code += vformat(
				"uniform sampler2D texture_roughness : hint_roughness_b, %s;\n", texfilter_str);
		} break;
		case TEXTURE_CHANNEL_ALPHA: {
			code += vformat(
				"uniform sampler2D texture_roughness : hint_roughness_a, %s;\n", texfilter_str);
		} break;
		case TEXTURE_CHANNEL_GRAYSCALE: {
			code += vformat(
				"uniform sampler2D texture_roughness : hint_roughness_gray, %s;\n", texfilter_str);
		} break;
		case TEXTURE_CHANNEL_MAX:
			break;
		}

		code += R"(
uniform float specular : hint_range(0.0, 1.0, 0.01);
uniform float metallic : hint_range(0.0, 1.0, 0.01);
)";
	}
	else {
		code += "uniform sampler2D texture_orm : hint_roughness_g, " + texfilter_str + ";\n";
	}

	if (s.billboard_mode == BILLBOARD_PARTICLES) {
		code += R"(
uniform int particles_anim_h_frames : hint_range(1, 128);
uniform int particles_anim_v_frames : hint_range(1, 128);
uniform bool particles_anim_loop;
)";
	}

	if (s.features[FEATURE_EMISSION]) {
		code += vformat(R"(
uniform sampler2D texture_emission : source_color, hint_default_black, %s;
uniform vec4 emission : source_color;
uniform float emission_energy : hint_range(0.0, 100.0, 0.01);
)",
			texfilter_str);
	}

	if (s.features[FEATURE_REFRACTION]) {
		code += vformat(R"(
uniform sampler2D texture_refraction : %s;
uniform float refraction : hint_range(-1.0, 1.0, 0.001);
uniform vec4 refraction_texture_channel;
)",
			texfilter_str);
	}

	if (s.features[FEATURE_REFRACTION]) {
		code += "uniform sampler2D screen_texture : hint_screen_texture, repeat_disable, "
				"filter_linear_mipmap;\n";
	}

	if (s.features[FEATURE_REFRACTION] || s.proximity_fade_enabled) {
		code += "uniform sampler2D depth_texture : hint_depth_texture, repeat_disable, "
				"filter_nearest;\n";
	}

	if (s.features[FEATURE_NORMAL_MAPPING]) {
		code += vformat(R"(
uniform sampler2D texture_normal : hint_roughness_normal, %s;
uniform float normal_scale : hint_range(-16.0, 16.0);
)",
			texfilter_str);
	}
	if (s.features[FEATURE_BENT_NORMAL_MAPPING]) {
		code += vformat(R"(
uniform sampler2D texture_bent_normal : hint_roughness_normal, %s;
)",
			texfilter_str);
	}
	if (s.features[FEATURE_RIM]) {
		code += vformat(R"(
uniform float rim : hint_range(0.0, 1.0, 0.01);
uniform float rim_tint : hint_range(0.0, 1.0, 0.01);
uniform sampler2D texture_rim : hint_default_white, %s;
)",
			texfilter_str);
	}
	if (s.features[FEATURE_CLEARCOAT]) {
		code += vformat(R"(
uniform float clearcoat : hint_range(0.0, 1.0, 0.01);
uniform float clearcoat_roughness : hint_range(0.0, 1.0, 0.01);
uniform sampler2D texture_clearcoat : hint_default_white, %s;
)",
			texfilter_str);
	}
	if (s.features[FEATURE_ANISOTROPY]) {
		code += vformat(R"(
uniform float anisotropy_ratio : hint_range(0.0, 1.0, 0.01);
uniform sampler2D texture_flowmap : hint_anisotropy, %s;
)",
			texfilter_str);
	}
	if (s.features[FEATURE_AMBIENT_OCCLUSION]) {
		code += vformat(R"(
uniform sampler2D texture_ambient_occlusion : hint_default_white, %s;
uniform vec4 ao_texture_channel;
uniform float ao_light_affect : hint_range(0.0, 1.0, 0.01);
)",
			texfilter_str);
	}

	if (s.features[FEATURE_DETAIL]) {
		code += vformat(R"(
uniform sampler2D texture_detail_albedo : source_color, %s;
uniform sampler2D texture_detail_normal : hint_normal, %s;
uniform sampler2D texture_detail_mask : hint_default_white, %s;
)",
			texfilter_str, texfilter_str, texfilter_str);
	}

	if (s.features[FEATURE_SUBSURFACE_SCATTERING]) {
		code += vformat(R"(
uniform float subsurface_scattering_strength : hint_range(0.0, 1.0, 0.01);
uniform sampler2D texture_subsurface_scattering : hint_default_white, %s;
)",
			texfilter_str);
	}

	if (s.features[FEATURE_SUBSURFACE_TRANSMITTANCE]) {
		code += vformat(R"(
uniform vec4 transmittance_color : source_color;
uniform float transmittance_depth : hint_range(0.001, 8.0, 0.001);
uniform sampler2D texture_subsurface_transmittance : hint_default_white, %s;
uniform float transmittance_boost : hint_range(0.0, 1.0, 0.01);
)",
			texfilter_str);
	}

	if (s.features[FEATURE_BACKLIGHT]) {
		code += vformat(R"(
uniform vec4 backlight : source_color;
uniform sampler2D texture_backlight : hint_default_black, %s;
)",
			texfilter_str);
	}

	if (s.features[FEATURE_HEIGHT_MAPPING]) {
		code += vformat(R"(
uniform sampler2D texture_heightmap : hint_default_black, %s;
uniform float heightmap_scale : hint_range(-16.0, 16.0, 0.001);
uniform int heightmap_min_layers : hint_range(1, 64);
uniform int heightmap_max_layers : hint_range(1, 64);
uniform vec2 heightmap_flip;
)",
			texfilter_height_str);
	}
	if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
		code += "varying vec3 uv1_triplanar_pos;\n";
	}
	if (s.flags[FLAG_UV2_USE_TRIPLANAR]) {
		code += "varying vec3 uv2_triplanar_pos;\n";
	}
	if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
		code += R"(
uniform float uv1_blend_sharpness : hint_range(0.0, 150.0, 0.001);
varying vec3 uv1_power_normal;
)";
	}

	if (s.flags[FLAG_UV2_USE_TRIPLANAR]) {
		code += R"(uniform float uv2_blend_sharpness : hint_range(0.0, 150.0, 0.001);
varying vec3 uv2_power_normal;
)";
	}

	code += R"(
uniform vec3 uv1_scale;
uniform vec3 uv1_offset;
uniform vec3 uv2_scale;
uniform vec3 uv2_offset;
)";

	if (s.flags[FLAG_USE_Z_CLIP_SCALE]) {
		code += "uniform float z_clip_scale : hint_range(0.01, 1.0, 0.01);\n";
	}

	if (s.flags[FLAG_USE_FOV_OVERRIDE]) {
		code += "uniform float fov_override : hint_range(1.0, 179.0, 0.1);\n";
	}

	code += R"(
void vertex() {)";

	if (s.flags[FLAG_SRGB_VERTEX_COLOR]) {
		code += R"(
	// Vertex Color is sRGB: Enabled
	if (!OUTPUT_IS_SRGB) {
		COLOR.rgb = mix(
				pow((COLOR.rgb + vec3(0.055)) * (1.0 / (1.0 + 0.055)), vec3(2.4)),
				COLOR.rgb * (1.0 / 12.92),
				lessThan(COLOR.rgb, vec3(0.04045)));
	}
)";
	}
	if (s.flags[FLAG_USE_POINT_SIZE]) {
		code += R"(
	// Use Point Size: Enabled
	POINT_SIZE = point_size;
)";
	}

	if (s.shading_mode == SHADING_MODE_PER_VERTEX) {
		code += R"(
	// Shading Mode: Per Vertex
	ROUGHNESS = roughness;
)";
	}

	if (!s.flags[FLAG_UV1_USE_TRIPLANAR]) {
		code += R"(
	UV = UV * uv1_scale.xy + uv1_offset.xy;
)";
	}

	if (s.detail_uv == DETAIL_UV_2 && !s.flags[FLAG_UV2_USE_TRIPLANAR]) {
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "\n";
		}
		code += R"(	// Detail UV Layer: UV2
	UV2 = UV2 * uv2_scale.xy + uv2_offset.xy;
)";
	}

	switch (s.billboard_mode) {
	case BILLBOARD_DISABLED: {
	} break;
	case BILLBOARD_ENABLED: {
		code += R"(
	// Billboard Mode: Enabled
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(
			MAIN_CAM_INV_VIEW_MATRIX[0],
			MAIN_CAM_INV_VIEW_MATRIX[1],
			MAIN_CAM_INV_VIEW_MATRIX[2],
			MODEL_MATRIX[3]);
)";
		if (s.flags[FLAG_BILLBOARD_KEEP_SCALE]) {
			code += R"(
	// Billboard Keep Scale: Enabled
	MODELVIEW_MATRIX = MODELVIEW_MATRIX * mat4(
			vec4(length(MODEL_MATRIX[0].xyz), 0.0, 0.0, 0.0),
			vec4(0.0, length(MODEL_MATRIX[1].xyz), 0.0, 0.0),
			vec4(0.0, 0.0, length(MODEL_MATRIX[2].xyz), 0.0),
			vec4(0.0, 0.0, 0.0, 1.0));
)";
		}
		code += "	MODELVIEW_NORMAL_MATRIX = mat3(MODELVIEW_MATRIX);\n";
	} break;
	case BILLBOARD_FIXED_Y: {
		code += R"(
	// Billboard Mode: Y-Billboard
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(
			vec4(normalize(cross(vec3(0.0, 1.0, 0.0), MAIN_CAM_INV_VIEW_MATRIX[2].xyz)), 0.0),
			vec4(0.0, 1.0, 0.0, 0.0),
			vec4(normalize(cross(MAIN_CAM_INV_VIEW_MATRIX[0].xyz, vec3(0.0, 1.0, 0.0))), 0.0),
			MODEL_MATRIX[3]);
)";
		if (s.flags[FLAG_BILLBOARD_KEEP_SCALE]) {
			code += R"(
	// Billboard Keep Scale: Enabled
	MODELVIEW_MATRIX = MODELVIEW_MATRIX * mat4(
			vec4(length(MODEL_MATRIX[0].xyz), 0.0, 0.0, 0.0),
			vec4(0.0, length(MODEL_MATRIX[1].xyz), 0.0, 0.0),
			vec4(0.0, 0.0, length(MODEL_MATRIX[2].xyz), 0.0),
			vec4(0.0, 0.0, 0.0, 1.0));
)";
		}
		code += "	MODELVIEW_NORMAL_MATRIX = mat3(MODELVIEW_MATRIX);\n";
	} break;
	case BILLBOARD_PARTICLES: {
		code += R"(
	// Billboard Mode: Particles
	mat4 mat_world = mat4(
			normalize(INV_VIEW_MATRIX[0]),
			normalize(INV_VIEW_MATRIX[1]),
			normalize(INV_VIEW_MATRIX[2]),
			MODEL_MATRIX[3]);
	mat_world = mat_world * mat4(
			vec4(cos(INSTANCE_CUSTOM.x), -sin(INSTANCE_CUSTOM.x), 0.0, 0.0),
			vec4(sin(INSTANCE_CUSTOM.x), cos(INSTANCE_CUSTOM.x), 0.0, 0.0),
			vec4(0.0, 0.0, 1.0, 0.0),
			vec4(0.0, 0.0, 0.0, 1.0));
)";
		code += "	MODELVIEW_MATRIX = VIEW_MATRIX * mat_world;\n";
		if (s.flags[FLAG_BILLBOARD_KEEP_SCALE]) {
			code += R"(
	// Billboard Keep Scale: Enabled
	MODELVIEW_MATRIX = MODELVIEW_MATRIX * mat4(
			vec4(length(MODEL_MATRIX[0].xyz), 0.0, 0.0, 0.0),
			vec4(0.0, length(MODEL_MATRIX[1].xyz), 0.0, 0.0),
			vec4(0.0, 0.0, length(MODEL_MATRIX[2].xyz), 0.0),
			vec4(0.0, 0.0, 0.0, 1.0));
)";
		}
		code += R"(
	MODELVIEW_NORMAL_MATRIX = mat3(MODELVIEW_MATRIX);

	float h_frames = float(particles_anim_h_frames);
	float v_frames = float(particles_anim_v_frames);
	float particle_total_frames = float(particles_anim_h_frames * particles_anim_v_frames);
	float particle_frame = floor(INSTANCE_CUSTOM.z * float(particle_total_frames));
	if (!particles_anim_loop) {
		particle_frame = clamp(particle_frame, 0.0, particle_total_frames - 1.0);
	}
	else {
		particle_frame = mod(particle_frame, particle_total_frames);
	}
	UV /= vec2(h_frames, v_frames);
	UV += vec2(mod(particle_frame, h_frames) / h_frames, floor((particle_frame + 0.5) / h_frames) / v_frames);
)";
	} break;
	case BILLBOARD_MAX:
		break;
	}

	if (s.flags[FLAG_FIXED_SIZE]) {
		code += R"(
	// Fixed Size: Enabled
	if (PROJECTION_MATRIX[3][3] != 0.0) {
		float h = abs(1.0 / (2.0 * PROJECTION_MATRIX[1][1]));
		float sc = (h * 2.0);
		MODELVIEW_MATRIX[0] *= sc;
		MODELVIEW_MATRIX[1] *= sc;
		MODELVIEW_MATRIX[2] *= sc;
	}
	else {
		float sc;
		if (IS_MULTIVIEW) {
			sc = length((MODELVIEW_MATRIX)[3].xyz);
		}
		else {
			sc = -(MODELVIEW_MATRIX)[3].z;
		}
		MODELVIEW_MATRIX[0] *= sc;
		MODELVIEW_MATRIX[1] *= sc;
		MODELVIEW_MATRIX[2] *= sc;
	}
)";
	}

	if (s.flags[FLAG_UV1_USE_TRIPLANAR] || s.flags[FLAG_UV2_USE_TRIPLANAR]) {
		if (s.flags[FLAG_UV1_USE_WORLD_TRIPLANAR]) {
			code += R"(
	vec3 normal = MODEL_NORMAL_MATRIX * NORMAL;
)";
		}
		else {
			code += R"(
	vec3 normal = NORMAL;
)";
		}
		code += R"(
	TANGENT = vec3(0.0, 0.0, -1.0) * abs(normal.x);
	TANGENT += vec3(1.0, 0.0, 0.0) * abs(normal.y);
	TANGENT += vec3(1.0, 0.0, 0.0) * abs(normal.z);
)";
		if (s.flags[FLAG_UV1_USE_WORLD_TRIPLANAR]) {
			code += "	TANGENT = inverse(MODEL_NORMAL_MATRIX) * normalize(TANGENT);\n";
		}
		else {
			code += "	TANGENT = normalize(TANGENT);\n";
		}

		code += R"(
	BINORMAL = vec3(0.0, 1.0, 0.0) * abs(normal.x);
	BINORMAL += vec3(0.0, 0.0, -1.0) * abs(normal.y);
	BINORMAL += vec3(0.0, 1.0, 0.0) * abs(normal.z);
)";
		if (s.flags[FLAG_UV1_USE_WORLD_TRIPLANAR]) {
			code += "	BINORMAL = inverse(MODEL_NORMAL_MATRIX) * normalize(BINORMAL);\n";
		}
		else {
			code += "	BINORMAL = normalize(BINORMAL);\n";
		}
	}

	if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
		if (s.flags[FLAG_UV1_USE_WORLD_TRIPLANAR]) {
			code += R"(
	// UV1 Triplanar: Enabled (with World Triplanar)
	uv1_power_normal = pow(abs(normal), vec3(uv1_blend_sharpness));
	uv1_triplanar_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz * uv1_scale + uv1_offset;
)";
		}
		else {
			code += R"(
	// UV1 Triplanar: Enabled
	uv1_power_normal = pow(abs(NORMAL), vec3(uv1_blend_sharpness));
	uv1_triplanar_pos = VERTEX * uv1_scale + uv1_offset;
)";
		}
		code += R"(	uv1_power_normal /= dot(uv1_power_normal, vec3(1.0));
	uv1_triplanar_pos *= vec3(1.0, -1.0, 1.0);
)";
	}

	if (s.flags[FLAG_UV2_USE_TRIPLANAR]) {
		if (s.flags[FLAG_UV2_USE_WORLD_TRIPLANAR]) {
			code += R"(
	// UV2 Triplanar: Enabled (with World Triplanar)
	uv2_power_normal = pow(abs(mat3(MODEL_MATRIX) * NORMAL), vec3(uv2_blend_sharpness));
	uv2_triplanar_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz * uv2_scale + uv2_offset;
)";
		}
		else {
			code += R"(
	// UV2 Triplanar: Enabled
	uv2_power_normal = pow(abs(NORMAL), vec3(uv2_blend_sharpness));
	uv2_triplanar_pos = VERTEX * uv2_scale + uv2_offset;
)";
		}
		code += R"(	uv2_power_normal /= dot(uv2_power_normal, vec3(1.0));
	uv2_triplanar_pos *= vec3(1.0, -1.0, 1.0);
)";
	}

	if (s.grow_enabled) {
		code += R"(
	// Grow: Enabled
	VERTEX += NORMAL * grow;
)";
	}

	if (s.flags[FLAG_USE_Z_CLIP_SCALE]) {
		code += R"(
	Z_CLIP_SCALE = z_clip_scale;
)";
	}

	if (s.flags[FLAG_USE_FOV_OVERRIDE]) {
		code += R"(
	if (!IN_SHADOW_PASS) {
		float flip_y = sign(PROJECTION_MATRIX[1][1]);
		float aspect = PROJECTION_MATRIX[1][1] / PROJECTION_MATRIX[0][0];
		float f = flip_y / tan(fov_override * PI / 360.0);
		PROJECTION_MATRIX[0][0] = f / aspect;
		PROJECTION_MATRIX[1][1] = f;
	}
)";
	}

	code += "}\n";

	if (s.flags[FLAG_ALBEDO_TEXTURE_MSDF] && !s.flags[FLAG_UV1_USE_TRIPLANAR]) {
		code += R"(
float msdf_median(float r, float g, float b) {
	return max(min(r, g), min(max(r, g), b));
}
)";
	}

	if (s.flags[FLAG_UV1_USE_TRIPLANAR] || s.flags[FLAG_UV2_USE_TRIPLANAR]) {
		code += R"(
vec4 triplanar_texture(sampler2D p_sampler, vec3 p_weights, vec3 p_triplanar_pos) {
	vec4 samp = vec4(0.0);
	samp += texture(p_sampler, p_triplanar_pos.xy) * p_weights.z;
	samp += texture(p_sampler, p_triplanar_pos.xz) * p_weights.y;
	samp += texture(p_sampler, p_triplanar_pos.zy * vec2(-1.0, 1.0)) * p_weights.x;
	return samp;
}
)";
	}

	code += R"(
void fragment() {)";

	if (!s.flags[FLAG_UV1_USE_TRIPLANAR]) {
		code += R"(
	vec2 base_uv = UV;
)";
	}

	if ((s.features[FEATURE_DETAIL] && s.detail_uv == DETAIL_UV_2) ||
		(s.features[FEATURE_AMBIENT_OCCLUSION] && s.flags[FLAG_AO_ON_UV2]) ||
		(s.features[FEATURE_EMISSION] && s.flags[FLAG_EMISSION_ON_UV2])) {
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "\n";
		}
		code += R"(	vec2 base_uv2 = UV2;
)";
	}

	if (s.features[FEATURE_HEIGHT_MAPPING] && s.flags[FLAG_UV1_USE_TRIPLANAR]) {
		if (s.textures[TEXTURE_ALBEDO].is_valid()) {
			WARN_PRINT(vformat("%s (albedo %s): Height mapping is not supported on triplanar "
							   "materials. Ignoring height mapping in favor of triplanar mapping.",
				get_path(), s.textures[TEXTURE_ALBEDO]->get_path()));
		}
		else if (!get_path().is_empty()) {
			WARN_PRINT(vformat("%s: Height mapping is not supported on triplanar materials. "
							   "Ignoring height mapping in favor of triplanar mapping.",
				get_path()));
		}
		else {
			WARN_PRINT("Height mapping is not supported on triplanar materials. Ignoring height "
					   "mapping in favor of triplanar mapping.");
		}
	}

	if (s.features[FEATURE_HEIGHT_MAPPING] && !s.flags[FLAG_UV1_USE_TRIPLANAR]) {
		code += R"(
	{
		// Height: Enabled
		vec3 view_dir = normalize(normalize(-VERTEX + EYE_OFFSET) * mat3(TANGENT * heightmap_flip.x, -BINORMAL * heightmap_flip.y, NORMAL));
)";

		if (s.deep_parallax) {
			code += R"(
		// Height Deep Parallax: Enabled
		float num_layers = mix(float(heightmap_max_layers), float(heightmap_min_layers), abs(dot(vec3(0.0, 0.0, 1.0), view_dir)));
		float layer_depth = 1.0 / num_layers;
		float current_layer_depth = 0.0;
		vec2 p = view_dir.xy * heightmap_scale * 0.01;
		vec2 delta = p / num_layers;
		vec2 ofs = base_uv;
)";
			if (s.flags[FLAG_INVERT_HEIGHTMAP]) {
				code += "		float depth = texture(texture_heightmap, ofs).r;\n";
			}
			else {
				code += "		float depth = 1.0 - texture(texture_heightmap, ofs).r;\n";
			}
			code += R"(
		float current_depth = 0.0;
		while (current_depth < depth) {
			ofs -= delta;
)";
			if (s.flags[FLAG_INVERT_HEIGHTMAP]) {
				code += "			depth = texture(texture_heightmap, ofs).r;\n";
			}
			else {
				code += "			depth = 1.0 - texture(texture_heightmap, ofs).r;\n";
			}
			code += R"(
			current_depth += layer_depth;
		}

		vec2 prev_ofs = ofs + delta;
		float after_depth = depth - current_depth;
)";
			if (s.flags[FLAG_INVERT_HEIGHTMAP]) {
				code += "		float before_depth = texture(texture_heightmap, prev_ofs).r - "
						"current_depth + layer_depth;\n";
			}
			else {
				code += "		float before_depth = (1.0 - texture(texture_heightmap, "
						"prev_ofs).r) - current_depth + layer_depth;\n";
			}
			code += R"(
		float weight = after_depth / (after_depth - before_depth);
		ofs = mix(ofs, prev_ofs, weight);
)";

		}
		else {
			if (s.flags[FLAG_INVERT_HEIGHTMAP]) {
				code += "		float depth = texture(texture_heightmap, base_uv).r;\n";
			}
			else {
				code += "		float depth = 1.0 - texture(texture_heightmap, base_uv).r;\n";
			}
			code += "		vec2 ofs = base_uv - view_dir.xy * depth * heightmap_scale * 0.01;\n";
		}

		code += "		base_uv = ofs;\n";
		if (s.features[FEATURE_DETAIL] && s.detail_uv == DETAIL_UV_2) {
			code += "		base_uv2 -= ofs;\n";
		}

		code += "	}\n";
	}

	if (s.flags[FLAG_USE_POINT_SIZE]) {
		code += R"(
	// Use Point Size: Enabled
	vec4 albedo_tex = texture(texture_albedo, POINT_COORD);
)";
	}
	else {
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += R"(
	vec4 albedo_tex = triplanar_texture(texture_albedo, uv1_power_normal, uv1_triplanar_pos);
)";
		}
		else {
			code += R"(
	vec4 albedo_tex = texture(texture_albedo, base_uv);
)";
		}
	}

	if (s.flags[FLAG_ALBEDO_TEXTURE_MSDF] && !s.flags[FLAG_UV1_USE_TRIPLANAR]) {
		code += R"(
	{
		// Albedo Texture MSDF: Enabled
		if (!OUTPUT_IS_SRGB) {
			albedo_tex.rgb = mix(
					vec3(1.0 + 0.055) * pow(albedo_tex.rgb, vec3(1.0 / 2.4)) - vec3(0.055),
					vec3(12.92) * albedo_tex.rgb,
					lessThan(albedo_tex.rgb, vec3(0.0031308)));
		}
		vec2 msdf_size = vec2(msdf_pixel_range) / vec2(albedo_texture_size);
)";
		if (s.flags[FLAG_USE_POINT_SIZE]) {
			code += "		vec2 dest_size = vec2(1.0) / fwidth(POINT_COORD);\n";
		}
		else {
			code += "		vec2 dest_size = vec2(1.0) / fwidth(base_uv);\n";
		}
		code += R"(
		float px_size = max(0.5 * dot(msdf_size, dest_size), 1.0);
		float d = msdf_median(albedo_tex.r, albedo_tex.g, albedo_tex.b);
		if (msdf_outline_size > 0.0) {
			float cr = clamp(msdf_outline_size, 0.0, (msdf_pixel_range / 2.0) - 1.0) / msdf_pixel_range;
			d = min(d, albedo_tex.a);
			albedo_tex.a = clamp((d - 0.5 + cr) * px_size, 0.0, 1.0);
		}
		else {
			albedo_tex.a = clamp((d - 0.5) * px_size + 0.5, 0.0, 1.0);
		}
		albedo_tex.rgb = vec3(1.0);
	}
)";
	}
	else if (s.flags[FLAG_ALBEDO_TEXTURE_FORCE_SRGB]) {
		code += R"(
	// Albedo Texture Force sRGB: Enabled
	albedo_tex.rgb = mix(
			pow((albedo_tex.rgb + vec3(0.055)) * (1.0 / (1.0 + 0.055)), vec3(2.4)),
			albedo_tex.rgb.rgb * (1.0 / 12.92),
			lessThan(albedo_tex.rgb, vec3(0.04045)));
)";
	}

	if (s.flags[FLAG_ALBEDO_FROM_VERTEX_COLOR]) {
		code += R"(
	// Vertex Color Use as Albedo: Enabled
	albedo_tex *= COLOR;

)";
	}
	code += "	ALBEDO = albedo.rgb * albedo_tex.rgb;\n";

	if (!s.orm) {
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += R"(
	float metallic_tex = dot(triplanar_texture(texture_metallic, uv1_power_normal, uv1_triplanar_pos), metallic_texture_channel);
)";
		}
		else {
			code += R"(
	float metallic_tex = dot(texture(texture_metallic, base_uv), metallic_texture_channel);
)";
		}

		code += R"(	METALLIC = metallic_tex * metallic;
	SPECULAR = specular;
)";
		switch (s.roughness_texture_channel) {
		case TEXTURE_CHANNEL_RED: {
			code += R"(
	vec4 roughness_texture_channel = vec4(1.0, 0.0, 0.0, 0.0);
)";
		} break;
		case TEXTURE_CHANNEL_GREEN: {
			code += R"(
	vec4 roughness_texture_channel = vec4(0.0, 1.0, 0.0, 0.0);
)";
		} break;
		case TEXTURE_CHANNEL_BLUE: {
			code += R"(
	vec4 roughness_texture_channel = vec4(0.0, 0.0, 1.0, 0.0);
)";
		} break;
		case TEXTURE_CHANNEL_ALPHA: {
			code += R"(
	vec4 roughness_texture_channel = vec4(0.0, 0.0, 0.0, 1.0);
)";
		} break;
		case TEXTURE_CHANNEL_GRAYSCALE: {
			code += R"(
	vec4 roughness_texture_channel = vec4(0.333333, 0.333333, 0.333333, 0.0);
)";
		} break;
		case TEXTURE_CHANNEL_MAX:
			break;
		}

		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "	float roughness_tex = dot(triplanar_texture(texture_roughness, "
					"uv1_power_normal, uv1_triplanar_pos), roughness_texture_channel);\n";
		}
		else {
			code += "	float roughness_tex = dot(texture(texture_roughness, base_uv), "
					"roughness_texture_channel);\n";
		}
		code += R"(	ROUGHNESS = roughness_tex * roughness;
)";
	}
	else {
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += R"(
	vec4 orm_tex = triplanar_texture(texture_orm, uv1_power_normal, uv1_triplanar_pos);
)";
		}
		else {
			code += R"(
	vec4 orm_tex = texture(texture_orm, base_uv);
)";
		}

		code += R"(	ROUGHNESS = orm_tex.g;
 	METALLIC = orm_tex.b;
)";
	}

	if (s.features[FEATURE_NORMAL_MAPPING]) {
		code += R"(
	// Normal Map: Enabled
)";
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "	NORMAL_MAP = triplanar_texture(texture_normal, uv1_power_normal, "
					"uv1_triplanar_pos).rgb;\n";
		}
		else {
			code += "	NORMAL_MAP = texture(texture_normal, base_uv).rgb;\n";
		}
		code += "	NORMAL_MAP_DEPTH = normal_scale;\n";
	}

	if (s.features[FEATURE_BENT_NORMAL_MAPPING]) {
		code += R"(
	// Bent Normal Map: Enabled
)";
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "	BENT_NORMAL_MAP = triplanar_texture(texture_bent_normal, uv1_power_normal, "
					"uv1_triplanar_pos).rgb;\n";
		}
		else {
			code += "	BENT_NORMAL_MAP = texture(texture_bent_normal, base_uv).rgb;\n";
		}
	}

	if (s.features[FEATURE_EMISSION]) {
		code += R"(
	// Emission: Enabled
)";
		if (s.flags[FLAG_EMISSION_ON_UV2]) {
			if (s.flags[FLAG_UV2_USE_TRIPLANAR]) {
				code += "	vec3 emission_tex = triplanar_texture(texture_emission, "
						"uv2_power_normal, uv2_triplanar_pos).rgb;\n";
			}
			else {
				code += "	vec3 emission_tex = texture(texture_emission, base_uv2).rgb;\n";
			}
		}
		else {
			if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
				code += "	vec3 emission_tex = triplanar_texture(texture_emission, "
						"uv1_power_normal, uv1_triplanar_pos).rgb;\n";
			}
			else {
				code += "	vec3 emission_tex = texture(texture_emission, base_uv).rgb;\n";
			}
		}

		if (s.emission_op == EMISSION_OP_ADD) {
			code += R"(	// Emission Operator: Add
	EMISSION = (emission.rgb + emission_tex) * emission_energy;
)";
		}
		else {
			code += R"(	// Emission Operator: Multiply
	EMISSION = (emission.rgb * emission_tex) * emission_energy;
)";
		}
	}

	if (s.features[FEATURE_REFRACTION]) {
		if (s.features[FEATURE_NORMAL_MAPPING]) {
			code += R"(
	// Refraction: Enabled (with normal map texture)
	vec3 unpacked_normal = NORMAL_MAP;
	unpacked_normal.xy = unpacked_normal.xy * 2.0 - 1.0;
	unpacked_normal.z = sqrt(max(0.0, 1.0 - dot(unpacked_normal.xy, unpacked_normal.xy)));
	vec3 ref_normal = normalize(mix(
			NORMAL,
			TANGENT * unpacked_normal.x + BINORMAL * unpacked_normal.y + NORMAL * unpacked_normal.z,
			NORMAL_MAP_DEPTH));
)";
		}
		else {
			code += R"(
	// Refraction: Enabled
	vec3 ref_normal = NORMAL;
)";
		}
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "	vec2 ref_ofs = SCREEN_UV - ref_normal.xy * "
					"dot(triplanar_texture(texture_refraction, uv1_power_normal, "
					"uv1_triplanar_pos), refraction_texture_channel) * refraction;\n";
		}
		else {
			code += "	vec2 ref_ofs = SCREEN_UV - ref_normal.xy * dot(texture(texture_refraction, "
					"base_uv), refraction_texture_channel) * refraction;\n";
		}
		code += R"(
	float ref_amount = 1.0 - albedo.a * albedo_tex.a;

	float refraction_depth_tex = textureLod(depth_texture, ref_ofs, 0.0).r;
	vec4 ndc = OUTPUT_IS_SRGB ? vec4(vec3(SCREEN_UV, refraction_depth_tex) * 2.0 - 1.0, 1.0) : vec4(SCREEN_UV * 2.0 - 1.0, refraction_depth_tex, 1.0);
	vec4 refraction_view_pos = INV_PROJECTION_MATRIX * ndc;
	refraction_view_pos.xyz /= refraction_view_pos.w;

	EMISSION += textureLod(screen_texture, mix(SCREEN_UV, ref_ofs, smoothstep(0.0, 1.0, VERTEX.z - refraction_view_pos.z)), ROUGHNESS * 8.0).rgb * ref_amount * EXPOSURE;
	ALBEDO *= 1.0 - ref_amount;
	ALPHA = 1.0;
)";

	}
	else if (s.transparency != TRANSPARENCY_DISABLED || s.flags[FLAG_USE_SHADOW_TO_OPACITY] ||
			   (s.distance_fade == DISTANCE_FADE_PIXEL_ALPHA) || s.proximity_fade_enabled) {
		code += "	ALPHA *= albedo.a * albedo_tex.a;\n";
	}
	if (s.transparency == TRANSPARENCY_ALPHA_HASH) {
		code += "	ALPHA_HASH_SCALE = alpha_hash_scale;\n";
	}
	else if (s.transparency == TRANSPARENCY_ALPHA_SCISSOR) {
		code += "	ALPHA_SCISSOR_THRESHOLD = alpha_scissor_threshold;\n";
	}
	if (s.alpha_antialiasing_mode != ALPHA_ANTIALIASING_OFF &&
		(s.transparency == TRANSPARENCY_ALPHA_HASH || s.transparency == TRANSPARENCY_ALPHA_SCISSOR)) {
		code += "	ALPHA_ANTIALIASING_EDGE = alpha_antialiasing_edge;\n";
		code += "	ALPHA_TEXTURE_COORDINATE = UV * vec2(albedo_texture_size);\n";
	}

	if (s.proximity_fade_enabled) {
		code += R"(
	// Proximity Fade: Enabled
	float proximity_depth_tex = textureLod(depth_texture, SCREEN_UV, 0.0).r;
	vec4 ndc = OUTPUT_IS_SRGB ? vec4(vec3(SCREEN_UV, proximity_depth_tex) * 2.0 - 1.0, 1.0) : vec4(SCREEN_UV * 2.0 - 1.0, proximity_depth_tex, 1.0);
	vec4 proximity_view_pos = INV_PROJECTION_MATRIX * ndc;
	proximity_view_pos.xyz /= proximity_view_pos.w;
	ALPHA *= clamp(1.0 - smoothstep(proximity_view_pos.z + proximity_fade_distance, proximity_view_pos.z, VERTEX.z), 0.0, 1.0);
)";
	}

	if (s.distance_fade != DISTANCE_FADE_DISABLED) {
		if ((s.distance_fade == DISTANCE_FADE_OBJECT_DITHER ||
				s.distance_fade == DISTANCE_FADE_PIXEL_DITHER)) {
			code += "\n	{";

			if (s.distance_fade == DISTANCE_FADE_OBJECT_DITHER) {
				code += R"(
		// Distance Fade: Object Dither
		float fade_distance = length((VIEW_MATRIX * MODEL_MATRIX[3]));
)";
			}
			else {
				code += R"(
		// Distance Fade: Pixel Dither
		float fade_distance = length(VERTEX);
)";
			}
			code += R"(
		const vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);
		float fade = clamp(smoothstep(distance_fade_min, distance_fade_max, fade_distance), 0.0, 1.0);
		if (fade < 0.001 || fade < fract(magic.z * fract(dot(FRAGCOORD.xy, magic.xy)))) {
			discard;
		}
	}
)";
		}
		else {
			code += R"(
	// Distance Fade: Pixel Alpha
	ALPHA *= clamp(smoothstep(distance_fade_min, distance_fade_max, length(VERTEX)), 0.0, 1.0);
)";
		}
	}

	if (s.features[FEATURE_RIM]) {
		code += R"(
	// Rim: Enabled
)";
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "	vec2 rim_tex = triplanar_texture(texture_rim, uv1_power_normal, "
					"uv1_triplanar_pos).xy;\n";
		}
		else {
			code += "	vec2 rim_tex = texture(texture_rim, base_uv).xy;\n";
		}
		code += R"(	RIM = rim * rim_tex.x;
	RIM_TINT = rim_tint * rim_tex.y;
)";
	}

	if (s.features[FEATURE_CLEARCOAT]) {
		code += R"(
	// Clearcoat: Enabled
)";
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "	vec2 clearcoat_tex = triplanar_texture(texture_clearcoat, "
					"uv1_power_normal, uv1_triplanar_pos).xy;\n";
		}
		else {
			code += "	vec2 clearcoat_tex = texture(texture_clearcoat, base_uv).xy;\n";
		}
		code += R"(	CLEARCOAT = clearcoat * clearcoat_tex.x;
	CLEARCOAT_ROUGHNESS = clearcoat_roughness * clearcoat_tex.y;
)";
	}

	if (s.features[FEATURE_ANISOTROPY]) {
		code += R"(
	// Anisotropy: Enabled
)";
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "	vec3 anisotropy_tex = triplanar_texture(texture_flowmap, uv1_power_normal, "
					"uv1_triplanar_pos).rga;\n";
		}
		else {
			code += "	vec3 anisotropy_tex = texture(texture_flowmap, base_uv).rga;\n";
		}
		code += R"(	ANISOTROPY = anisotropy_ratio * anisotropy_tex.b;
	ANISOTROPY_FLOW = anisotropy_tex.rg * 2.0 - 1.0;
)";
	}

	if (s.features[FEATURE_AMBIENT_OCCLUSION]) {
		code += R"(
	// Ambient Occlusion: Enabled
)";
		if (!s.orm) {
			if (s.flags[FLAG_AO_ON_UV2]) {
				if (s.flags[FLAG_UV2_USE_TRIPLANAR]) {
					code += "	AO = dot(triplanar_texture(texture_ambient_occlusion, "
							"uv2_power_normal, uv2_triplanar_pos), ao_texture_channel);\n";
				}
				else {
					code += "	AO = dot(texture(texture_ambient_occlusion, base_uv2), "
							"ao_texture_channel);\n";
				}
			}
			else {
				if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
					code += "	AO = dot(triplanar_texture(texture_ambient_occlusion, "
							"uv1_power_normal, uv1_triplanar_pos), ao_texture_channel);\n";
				}
				else {
					code += "	AO = dot(texture(texture_ambient_occlusion, base_uv), "
							"ao_texture_channel);\n";
				}
			}
		}
		else {
			code += "	AO = orm_tex.r;\n";
		}

		code += "	AO_LIGHT_AFFECT = ao_light_affect;\n";
	}

	if (s.features[FEATURE_SUBSURFACE_SCATTERING]) {
		code += R"(
	// Subsurface Scattering: Enabled
)";
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "	float sss_tex = triplanar_texture(texture_subsurface_scattering, "
					"uv1_power_normal, uv1_triplanar_pos).r;\n";
		}
		else {
			code += "	float sss_tex = texture(texture_subsurface_scattering, base_uv).r;\n";
		}
		code += "	SSS_STRENGTH = subsurface_scattering_strength * sss_tex;\n";
	}

	if (s.features[FEATURE_SUBSURFACE_TRANSMITTANCE]) {
		code += R"(
	// Subsurface Scattering Transmittance: Enabled
)";
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "	vec4 trans_color_tex = triplanar_texture(texture_subsurface_transmittance, "
					"uv1_power_normal, uv1_triplanar_pos);\n";
		}
		else {
			code +=
				"	vec4 trans_color_tex = texture(texture_subsurface_transmittance, base_uv);\n";
		}
		code += "	SSS_TRANSMITTANCE_COLOR = transmittance_color * trans_color_tex;\n";

		code += R"(	SSS_TRANSMITTANCE_DEPTH = transmittance_depth;
	SSS_TRANSMITTANCE_BOOST = transmittance_boost;
)";
	}

	if (s.features[FEATURE_BACKLIGHT]) {
		code += R"(
	// Backlight: Enabled
)";
		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "	vec3 backlight_tex = triplanar_texture(texture_backlight, "
					"uv1_power_normal, uv1_triplanar_pos).rgb;\n";
		}
		else {
			code += "	vec3 backlight_tex = texture(texture_backlight, base_uv).rgb;\n";
		}
		code += "	BACKLIGHT = (backlight.rgb + backlight_tex);\n";
	}

	if (s.features[FEATURE_DETAIL]) {
		code += R"(
	// Detail: Enabled
)";
		const bool triplanar = (s.flags[FLAG_UV1_USE_TRIPLANAR] && s.detail_uv == DETAIL_UV_1) ||
							   (s.flags[FLAG_UV2_USE_TRIPLANAR] && s.detail_uv == DETAIL_UV_2);
		if (triplanar) {
			const String tp_uv = s.detail_uv == DETAIL_UV_1 ? "uv1" : "uv2";
			code += vformat(
				R"(	vec4 detail_tex = triplanar_texture(texture_detail_albedo, %s_power_normal, %s_triplanar_pos);
	vec4 detail_norm_tex = triplanar_texture(texture_detail_normal, %s_power_normal, %s_triplanar_pos);
)",
				tp_uv, tp_uv, tp_uv, tp_uv);
		}
		else {
			const String det_uv = s.detail_uv == DETAIL_UV_1 ? "base_uv" : "base_uv2";
			code += vformat(R"(	vec4 detail_tex = texture(texture_detail_albedo, %s);
	vec4 detail_norm_tex = texture(texture_detail_normal, %s);
)",
				det_uv, det_uv);
		}

		if (s.flags[FLAG_UV1_USE_TRIPLANAR]) {
			code += "	vec4 detail_mask_tex = triplanar_texture(texture_detail_mask, "
					"uv1_power_normal, uv1_triplanar_pos);\n";
		}
		else {
			code += "	vec4 detail_mask_tex = texture(texture_detail_mask, base_uv);\n";
		}

		switch (s.detail_blend_mode) {
		case BLEND_MODE_MIX: {
			code += R"(
	// Detail Blend Mode: Mix
	vec3 detail = mix(ALBEDO.rgb, detail_tex.rgb, detail_tex.a);
)";
		} break;
		case BLEND_MODE_ADD: {
			code += R"(
	// Detail Blend Mode: Add
	vec3 detail = mix(ALBEDO.rgb, ALBEDO.rgb + detail_tex.rgb, detail_tex.a);
)";
		} break;
		case BLEND_MODE_SUB: {
			code += R"(
	// Detail Blend Mode: Subtract
	vec3 detail = mix(ALBEDO.rgb, ALBEDO.rgb - detail_tex.rgb, detail_tex.a);
)";
		} break;
		case BLEND_MODE_MUL: {
			code += R"(
	// Detail Blend Mode: Multiply
	vec3 detail = mix(ALBEDO.rgb, ALBEDO.rgb * detail_tex.rgb, detail_tex.a);
)";
		} break;
		case BLEND_MODE_PREMULT_ALPHA: {
		} break;
		case BLEND_MODE_MAX:
			break;
		}

		code += R"(	vec3 detail_norm = mix(NORMAL_MAP, detail_norm_tex.rgb, detail_tex.a);
	NORMAL_MAP = mix(NORMAL_MAP, detail_norm, detail_mask_tex.r);
	ALBEDO.rgb = mix(ALBEDO.rgb, detail, detail_mask_tex.r);)";
	}

	code += "}\n";

	RID new_shader = Renderer::shader_create_from_code(code);
	MutexLock lock(std3d_shader_map_mutex);
	CachedShaderEntry* v = std3d_shader_map.getptr(mk);
	if (unlikely(v)) {
		Renderer::free_rid(new_shader);
	}
	else {
		CachedShaderEntry shader_data;
		shader_data.shader = new_shader;
		v = &std3d_shader_map.insert(mk, shader_data)->value;
	}

	s.shader_rid = v->shader;
	v->users++;

	if (_get_material().is_valid()) {
		Renderer::material_set_shader(_get_material(), s.shader_rid);
	}
}

void Material::_queue_standard_3d_shader_change()
{
	if (!std3d_state || !_is_initialized()) {
		return;
	}

	MutexLock lock(std3d_material_mutex);

	if (!std3d_state->element.in_list()) {
		std3d_dirty_materials.add(&std3d_state->element);
	}
}

void Material::_check_standard_3d_material_rid()
{
	if (!std3d_state) {
		return;
	}
	MutexLock lock(std3d_state->material_rid_mutex);
	if (_get_material().is_null() && Renderer::data) {
		_set_material(Renderer::material_create());
		if (next_pass.is_valid()) {
			Renderer::material_set_next_pass(_get_material(), next_pass->get_rid());
		}
		if (render_priority != 0) {
			Renderer::material_set_render_priority(_get_material(), render_priority);
		}
	}
}

void Material::_init_standard_3d_state(bool p_orm)
{
	std3d_state = memnew(Standard3DState(this));
	std3d_state->orm = p_orm;
	std3d_state->albedo = Color(1.0f, 1.0f, 1.0f, 1.0f);
	set_specular(0.5f);
	set_roughness(1.0f);
	set_metallic(0.0f);
	set_emission(Color(0, 0, 0));
	set_emission_energy_multiplier(1.0f);
	set_normal_scale(1.0f);
	set_rim(1.0f);
	set_rim_tint(0.5f);
	set_clearcoat(1.0f);
	set_clearcoat_roughness(0.5f);
	set_anisotropy(0.0f);
	set_heightmap_scale(5.0f);
	set_subsurface_scattering_strength(0.0f);
	set_backlight(Color(0, 0, 0));
	set_transmittance_color(Color(1, 1, 1, 1));
	set_transmittance_depth(0.1f);
	set_transmittance_boost(0.0f);
	set_refraction(0.05f);
	set_point_size(1.0f);
	set_uv1_offset(Vector3(0, 0, 0));
	set_uv1_scale(Vector3(1, 1, 1));
	set_uv1_triplanar_blend_sharpness(1.0f);
	set_uv2_offset(Vector3(0, 0, 0));
	set_uv2_scale(Vector3(1, 1, 1));
	set_uv2_triplanar_blend_sharpness(1.0f);
	set_billboard_mode(BILLBOARD_DISABLED);
	set_particles_anim_h_frames(1);
	set_particles_anim_v_frames(1);
	set_particles_anim_loop(false);

	set_transparency(TRANSPARENCY_DISABLED);
	set_alpha_antialiasing(ALPHA_ANTIALIASING_OFF);
	set_alpha_scissor_threshold(0.5f);
	set_alpha_hash_scale(1.0f);
	set_alpha_antialiasing_edge(0.3f);

	set_proximity_fade_distance(1.0f);
	set_distance_fade_min_distance(0.0f);
	set_distance_fade_max_distance(10.0f);

	set_ao_light_affect(0.0f);

	set_metallic_texture_channel(TEXTURE_CHANNEL_RED);
	set_roughness_texture_channel(TEXTURE_CHANNEL_RED);
	set_ao_texture_channel(TEXTURE_CHANNEL_RED);
	set_refraction_texture_channel(TEXTURE_CHANNEL_RED);

	set_grow(0.0f);

	set_msdf_pixel_range(4.0f);
	set_msdf_outline_size(0.0f);

	set_heightmap_deep_parallax_min_layers(8);
	set_heightmap_deep_parallax_max_layers(32);
	set_heightmap_deep_parallax_flip_tangent(false);

	set_z_clip_scale(1.0f);
	set_fov_override(75.0f);

	set_stencil_mode(STENCIL_MODE_DISABLED);

	std3d_state->flags[FLAG_ALBEDO_TEXTURE_MSDF] = false;
	std3d_state->flags[FLAG_USE_TEXTURE_REPEAT] = true;

	std3d_state->current_key.invalid_key = 1;
}

void Material::_free_standard_3d_state()
{
	if (!std3d_state) {
		return;
	}
	{
		MutexLock lock(std3d_material_mutex);
		if (std3d_state->element.in_list()) {
			std3d_state->element.remove_from_list();
		}
	}
	if (Renderer::data) {
		if (_get_material().is_valid()) {
			Renderer::material_set_shader(_get_material(), RID());
		}

		bool shared_in_map = false;
		{
			MutexLock lock(std3d_shader_map_mutex);
			if (std3d_state->shader_rid.is_valid() &&
				untextured_std_mat_shader_set.has(std3d_state->shader_rid)) {
				shared_in_map = true;
			} else if (std3d_shader_map.has(std3d_state->current_key)) {
				shared_in_map = true;
				std3d_shader_map[std3d_state->current_key].users--;
				if (std3d_shader_map[std3d_state->current_key].users == 0) {
					Renderer::free_rid(std3d_shader_map[std3d_state->current_key].shader);
					std3d_shader_map.erase(std3d_state->current_key);
				}
			}
		}

		if (!shared_in_map && std3d_state->shader_rid.is_valid()) {
			Renderer::free_rid(std3d_state->shader_rid);
			std3d_state->shader_rid = RID();
		}
	}
	memdelete(std3d_state);
	std3d_state = nullptr;
}

void Material::set_albedo(const Color& p_albedo)
{
	if (kind == KIND_SKY && sky_state) {
		sky_state->albedo = p_albedo;
		return;
	}
	if (!std3d_state || std3d_state->albedo == p_albedo) {
		return;
	}
	std3d_state->albedo = p_albedo;
	if (_is_initialized()) {
		_update_standard_3d_shader();
	}
}

Color Material::get_albedo() const
{
	if (kind == KIND_SKY && sky_state) {
		return sky_state->albedo;
	}
	return std3d_state ? std3d_state->albedo : Color(1.0f, 1.0f, 1.0f, 1.0f);
}

float Material::get_specular() const { return std3d_state ? std3d_state->specular : 0.0f; }

float Material::get_roughness() const { return std3d_state ? std3d_state->roughness : 0.0f; }

float Material::get_metallic() const { return std3d_state ? std3d_state->metallic : 0.0f; }

void Material::set_emission(const Color& p_emission)
{
	if (kind == KIND_SKY && sky_state) {
		sky_state->emission = p_emission;
		return;
	}
	if (!std3d_state || std3d_state->emission == p_emission) {
		return;
	}
	std3d_state->emission = p_emission;
	if (_is_initialized()) {
		_update_standard_3d_shader();
	}
}

Color Material::get_emission() const
{
	if (kind == KIND_SKY && sky_state) {
		return sky_state->emission;
	}
	return std3d_state ? std3d_state->emission : Color();
}

float Material::get_emission_energy_multiplier() const
{
	return std3d_state ? std3d_state->emission_energy_multiplier : 1.0f;
}

float Material::get_emission_intensity() const
{
	return std3d_state ? std3d_state->emission_intensity : 1000.0f;
}

float Material::get_normal_scale() const { return std3d_state ? std3d_state->normal_scale : 0.0f; }

float Material::get_rim() const { return std3d_state ? std3d_state->rim : 0.0f; }

float Material::get_rim_tint() const { return std3d_state ? std3d_state->rim_tint : 0.0f; }

float Material::get_ao_light_affect() const
{
	return std3d_state ? std3d_state->ao_light_affect : 0.0f;
}

float Material::get_clearcoat() const { return std3d_state ? std3d_state->clearcoat : 0.0f; }

float Material::get_clearcoat_roughness() const
{
	return std3d_state ? std3d_state->clearcoat_roughness : 0.0f;
}

float Material::get_anisotropy() const { return std3d_state ? std3d_state->anisotropy : 0.0f; }

float Material::get_heightmap_scale() const
{
	return std3d_state ? std3d_state->heightmap_scale : 0.0f;
}

float Material::get_subsurface_scattering_strength() const
{
	return std3d_state ? std3d_state->subsurface_scattering_strength : 0.0f;
}

Color Material::get_transmittance_color() const
{
	return std3d_state ? std3d_state->transmittance_color : Color();
}

float Material::get_transmittance_depth() const
{
	return std3d_state ? std3d_state->transmittance_depth : 0.0f;
}

float Material::get_transmittance_boost() const
{
	return std3d_state ? std3d_state->transmittance_boost : 0.0f;
}

Color Material::get_backlight() const { return std3d_state ? std3d_state->backlight : Color(); }

float Material::get_refraction() const { return std3d_state ? std3d_state->refraction : 0.0f; }

void Material::set_detail_uv(DetailUV p_detail_uv)
{
	if (!std3d_state || std3d_state->detail_uv == p_detail_uv) {
		return;
	}

	std3d_state->detail_uv = p_detail_uv;
	_queue_standard_3d_shader_change();
}

Material::DetailUV Material::get_detail_uv() const
{
	return std3d_state ? std3d_state->detail_uv : DETAIL_UV_1;
}

void Material::set_blend_mode(BlendMode p_mode)
{
	if (kind == KIND_CANVAS_ITEM && canvas_state) {
		ERR_FAIL_INDEX(int(p_mode), 6);
		canvas_state->blend_mode = p_mode;
		if (canvas_state->texture_blit) {
			_update_blit_shader(canvas_state->blend_mode);
			if (canvas_state->blit_shader_set && _get_material().is_valid() && Renderer::data) {
				Renderer::material_set_shader(
					_get_material(), blit_shader_cache[int(canvas_state->blend_mode)]);
			}
		} else {
			_queue_canvas_item_shader_change();
		}
		return;
	}
	if (!std3d_state || std3d_state->blend_mode == p_mode) {
		return;
	}

	std3d_state->blend_mode = p_mode;
	_queue_standard_3d_shader_change();
}

Material::BlendMode Material::get_blend_mode() const
{
	if (kind == KIND_CANVAS_ITEM && canvas_state) {
		return canvas_state->blend_mode;
	}
	return std3d_state ? std3d_state->blend_mode : BLEND_MODE_MIX;
}

void Material::set_detail_blend_mode(BlendMode p_mode)
{
	if (!std3d_state) {
		return;
	}
	std3d_state->detail_blend_mode = p_mode;
	_queue_standard_3d_shader_change();
}

Material::BlendMode Material::get_detail_blend_mode() const
{
	return std3d_state ? std3d_state->detail_blend_mode : BLEND_MODE_MIX;
}

void Material::set_transparency(Transparency p_transparency)
{
	if (!std3d_state || std3d_state->transparency == p_transparency) {
		return;
	}
	std3d_state->transparency = p_transparency;
	_queue_standard_3d_shader_change();
	if (_is_initialized()) {
		_update_standard_3d_shader();
	}
}

Material::Transparency Material::get_transparency() const
{
	return std3d_state ? std3d_state->transparency : TRANSPARENCY_DISABLED;
}

Material::AlphaAntiAliasing Material::get_alpha_antialiasing() const
{
	return std3d_state ? std3d_state->alpha_antialiasing_mode : ALPHA_ANTIALIASING_OFF;
}

void Material::set_shading_mode(ShadingMode p_shading_mode)
{
	if (!std3d_state || std3d_state->shading_mode == p_shading_mode) {
		return;
	}
	std3d_state->shading_mode = p_shading_mode;
	_queue_standard_3d_shader_change();
	if (_is_initialized()) {
		_update_standard_3d_shader();
	}
}

Material::ShadingMode Material::get_shading_mode() const
{
	return std3d_state ? std3d_state->shading_mode : SHADING_MODE_PER_PIXEL;
}

void Material::set_depth_draw_mode(DepthDrawMode p_mode)
{
	if (!std3d_state || std3d_state->depth_draw_mode == p_mode) {
		return;
	}

	std3d_state->depth_draw_mode = p_mode;
	_queue_standard_3d_shader_change();
}

Material::DepthDrawMode Material::get_depth_draw_mode() const
{
	return std3d_state ? std3d_state->depth_draw_mode : DEPTH_DRAW_OPAQUE_ONLY;
}

void Material::set_depth_test(DepthTest p_func)
{
	if (!std3d_state || std3d_state->depth_test == p_func) {
		return;
	}

	std3d_state->depth_test = p_func;
	_queue_standard_3d_shader_change();
}

Material::DepthTest Material::get_depth_test() const
{
	return std3d_state ? std3d_state->depth_test : DEPTH_TEST_DEFAULT;
}

void Material::set_cull_mode(CullMode p_mode)
{
	if (!std3d_state || std3d_state->cull_mode == p_mode) {
		return;
	}

	std3d_state->cull_mode = p_mode;
	_queue_standard_3d_shader_change();
}

Material::CullMode Material::get_cull_mode() const
{
	return std3d_state ? std3d_state->cull_mode : CULL_BACK;
}

void Material::set_diffuse_mode(DiffuseMode p_mode)
{
	if (!std3d_state || std3d_state->diffuse_mode == p_mode) {
		return;
	}

	std3d_state->diffuse_mode = p_mode;
	_queue_standard_3d_shader_change();
}

Material::DiffuseMode Material::get_diffuse_mode() const
{
	return std3d_state ? std3d_state->diffuse_mode : DIFFUSE_BURLEY;
}

void Material::set_specular_mode(SpecularMode p_mode)
{
	if (!std3d_state || std3d_state->specular_mode == p_mode) {
		return;
	}

	std3d_state->specular_mode = p_mode;
	_queue_standard_3d_shader_change();
}

Material::SpecularMode Material::get_specular_mode() const
{
	return std3d_state ? std3d_state->specular_mode : SPECULAR_SCHLICK_GGX;
}

void Material::set_flag(Flags p_flag, bool p_enabled)
{
	ERR_FAIL_INDEX(p_flag, FLAG_MAX);
	if (!std3d_state || std3d_state->flags[p_flag] == p_enabled) {
		return;
	}
	std3d_state->flags[p_flag] = p_enabled;
	_queue_standard_3d_shader_change();
	if (_is_initialized()) {
		_update_standard_3d_shader();
	}
}

bool Material::get_flag(Flags p_flag) const
{
	ERR_FAIL_INDEX_V(p_flag, FLAG_MAX, false);
	return std3d_state ? std3d_state->flags[p_flag] : false;
}

void Material::set_feature(Feature p_feature, bool p_enabled)
{
	ERR_FAIL_INDEX(p_feature, FEATURE_MAX);
	if (!std3d_state || std3d_state->features[p_feature] == p_enabled) {
		return;
	}

	std3d_state->features[p_feature] = p_enabled;
	_queue_standard_3d_shader_change();
	if (_is_initialized()) {
		_update_standard_3d_shader();
	}
}

bool Material::get_feature(Feature p_feature) const
{
	ERR_FAIL_INDEX_V(p_feature, FEATURE_MAX, false);
	return std3d_state ? std3d_state->features[p_feature] : false;
}

Ref<Texture2D> Material::get_texture(TextureParam p_param) const
{
	ERR_FAIL_INDEX_V(p_param, TEXTURE_MAX, Ref<Texture2D>());
	return std3d_state ? std3d_state->textures[p_param] : Ref<Texture2D>();
}

Ref<Texture2D> Material::get_texture_by_name(const String& p_name) const
{
	if (!std3d_state) {
		return Ref<Texture2D>();
	}
	static constexpr const char* texture_names[TEXTURE_MAX] = {
		"texture_albedo",
		"texture_metallic",
		"texture_roughness",
		"texture_emission",
		"texture_normal",
		"texture_bent_normal",
		"texture_rim",
		"texture_clearcoat",
		"texture_flowmap",
		"texture_ambient_occlusion",
		"texture_heightmap",
		"texture_subsurface_scattering",
		"texture_subsurface_transmittance",
		"texture_backlight",
		"texture_refraction",
		"texture_detail_mask",
		"texture_detail_albedo",
		"texture_detail_normal",
		"texture_orm",
	};
	for (int i = 0; i < (int)TEXTURE_MAX; i++) {
		if (p_name == texture_names[i]) {
			return std3d_state->textures[i];
		}
	}
	return Ref<Texture2D>();
}

void Material::set_texture_filter(TextureFilter p_filter)
{
	if (!std3d_state) {
		return;
	}
	std3d_state->texture_filter = p_filter;
	_queue_standard_3d_shader_change();
}

Material::TextureFilter Material::get_texture_filter() const
{
	return std3d_state ? std3d_state->texture_filter : TEXTURE_FILTER_LINEAR_WITH_MIPMAPS;
}

void Material::set_point_size(float p_point_size)
{
	if (std3d_state) {
		std3d_state->point_size = p_point_size;
	}
}

float Material::get_point_size() const { return std3d_state ? std3d_state->point_size : 0.0f; }

Vector3 Material::get_uv1_scale() const { return std3d_state ? std3d_state->uv1_scale : Vector3(); }

Vector3 Material::get_uv1_offset() const
{
	return std3d_state ? std3d_state->uv1_offset : Vector3();
}

float Material::get_uv1_triplanar_blend_sharpness() const
{
	return std3d_state ? std3d_state->uv1_triplanar_sharpness : 0.0f;
}

Vector3 Material::get_uv2_scale() const { return std3d_state ? std3d_state->uv2_scale : Vector3(); }

Vector3 Material::get_uv2_offset() const
{
	return std3d_state ? std3d_state->uv2_offset : Vector3();
}

float Material::get_uv2_triplanar_blend_sharpness() const
{
	return std3d_state ? std3d_state->uv2_triplanar_sharpness : 0.0f;
}

Material::BillboardMode Material::get_billboard_mode() const
{
	return std3d_state ? std3d_state->billboard_mode : BILLBOARD_DISABLED;
}

void Material::set_particles_anim_h_frames(int p_frames)
{
	if (kind == KIND_CANVAS_ITEM && canvas_state) {
		canvas_state->particles_anim_h_frames = p_frames;
	}
}

int Material::get_particles_anim_h_frames() const
{
	if (kind == KIND_CANVAS_ITEM && canvas_state) {
		return canvas_state->particles_anim_h_frames;
	}
	return std3d_state ? std3d_state->particles_anim_h_frames : 0;
}

void Material::set_particles_anim_v_frames(int p_frames)
{
	if (kind == KIND_CANVAS_ITEM && canvas_state) {
		canvas_state->particles_anim_v_frames = p_frames;
	}
}

int Material::get_particles_anim_v_frames() const
{
	if (kind == KIND_CANVAS_ITEM && canvas_state) {
		return canvas_state->particles_anim_v_frames;
	}
	return std3d_state ? std3d_state->particles_anim_v_frames : 0;
}

void Material::set_particles_anim_loop(bool p_loop)
{
	if (kind == KIND_CANVAS_ITEM && canvas_state) {
		canvas_state->particles_anim_loop = p_loop;
	}
}

bool Material::get_particles_anim_loop() const
{
	if (kind == KIND_CANVAS_ITEM && canvas_state) {
		return canvas_state->particles_anim_loop;
	}
	return std3d_state ? std3d_state->particles_anim_loop : false;
}

bool Material::is_heightmap_deep_parallax_enabled() const
{
	return std3d_state ? std3d_state->deep_parallax : false;
}

int Material::get_heightmap_deep_parallax_min_layers() const
{
	return std3d_state ? std3d_state->deep_parallax_min_layers : 0;
}

int Material::get_heightmap_deep_parallax_max_layers() const
{
	return std3d_state ? std3d_state->deep_parallax_max_layers : 0;
}

bool Material::get_heightmap_deep_parallax_flip_tangent() const
{
	return std3d_state ? std3d_state->heightmap_parallax_flip_tangent : false;
}

bool Material::get_heightmap_deep_parallax_flip_binormal() const
{
	return std3d_state ? std3d_state->heightmap_parallax_flip_binormal : false;
}

bool Material::is_grow_enabled() const { return std3d_state ? std3d_state->grow_enabled : false; }

float Material::get_alpha_scissor_threshold() const
{
	return std3d_state ? std3d_state->alpha_scissor_threshold : 0.0f;
}

float Material::get_alpha_hash_scale() const
{
	return std3d_state ? std3d_state->alpha_hash_scale : 0.0f;
}

float Material::get_alpha_antialiasing_edge() const
{
	return std3d_state ? std3d_state->alpha_antialiasing_edge : 0.0f;
}

float Material::get_grow() const { return std3d_state ? std3d_state->grow : 0.0f; }

Material::TextureChannel Material::get_metallic_texture_channel() const
{
	return std3d_state ? std3d_state->metallic_texture_channel : TEXTURE_CHANNEL_RED;
}

void Material::set_roughness_texture_channel(TextureChannel p_channel)
{
	ERR_FAIL_INDEX(p_channel, 5);
	if (!std3d_state) {
		return;
	}
	std3d_state->roughness_texture_channel = p_channel;
	_queue_standard_3d_shader_change();
}

Material::TextureChannel Material::get_roughness_texture_channel() const
{
	return std3d_state ? std3d_state->roughness_texture_channel : TEXTURE_CHANNEL_RED;
}

Material::TextureChannel Material::get_ao_texture_channel() const
{
	return std3d_state ? std3d_state->ao_texture_channel : TEXTURE_CHANNEL_RED;
}

Material::TextureChannel Material::get_refraction_texture_channel() const
{
	return std3d_state ? std3d_state->refraction_texture_channel : TEXTURE_CHANNEL_RED;
}

float Material::get_z_clip_scale() const
{
	return std3d_state ? std3d_state->z_clip_scale : 1.0f;
}

float Material::get_fov_override() const
{
	return std3d_state ? std3d_state->fov_override : 75.0f;
}

Ref<Material> Material::get_material_for_2d(bool p_shaded, Transparency p_transparency,
	bool p_double_sided, bool p_billboard, bool p_billboard_y, bool p_msdf, bool p_no_depth,
	bool p_fixed_size, TextureFilter p_filter, AlphaAntiAliasing p_alpha_antialiasing_mode,
	bool p_texture_repeat, RID* r_shader_rid)
{
	uint64_t key = 0;
	key |= ((int8_t)p_shaded & 0x01) << 0;
	key |= ((int8_t)p_transparency & 0x07) << 1;
	key |= ((int8_t)p_double_sided & 0x01) << 4;
	key |= ((int8_t)p_billboard & 0x01) << 5;
	key |= ((int8_t)p_billboard_y & 0x01) << 6;
	key |= ((int8_t)p_msdf & 0x01) << 7;
	key |= ((int8_t)p_no_depth & 0x01) << 8;
	key |= ((int8_t)p_fixed_size & 0x01) << 9;
	key |= ((int8_t)p_filter & 0x07) << 10;
	key |= ((int8_t)p_alpha_antialiasing_mode & 0x07) << 13;
	key |= ((int8_t)p_texture_repeat & 0x01) << 16;

	if (materials_for_2d.has(key)) {
		if (r_shader_rid) {
			*r_shader_rid = materials_for_2d[key]->get_shader_rid();
		}
		return materials_for_2d[key];
	}

	Ref<Material> material;
	material.instantiate(KIND_STANDARD_3D);

	material->set_shading_mode(p_shaded ? SHADING_MODE_PER_PIXEL : SHADING_MODE_UNSHADED);
	material->set_transparency(p_transparency);
	material->set_cull_mode(p_double_sided ? CULL_DISABLED : CULL_BACK);
	material->set_alpha_antialiasing(p_alpha_antialiasing_mode);
	material->set_texture_filter(p_filter);
	if (p_billboard || p_billboard_y) {
		material->set_billboard_mode(p_billboard_y ? BILLBOARD_FIXED_Y : BILLBOARD_ENABLED);
	}

	materials_for_2d[key] = material;

	if (r_shader_rid) {
		*r_shader_rid = materials_for_2d[key]->get_shader_rid();
	}

	return materials_for_2d[key];
}

void Material::set_on_top_of_alpha()
{
	set_transparency(TRANSPARENCY_DISABLED);
	set_render_priority(RENDER_PRIORITY_MAX);
}

bool Material::is_proximity_fade_enabled() const
{
	return std3d_state ? std3d_state->proximity_fade_enabled : false;
}

float Material::get_proximity_fade_distance() const
{
	return std3d_state ? std3d_state->proximity_fade_distance : 0.0f;
}

float Material::get_msdf_pixel_range() const
{
	return std3d_state ? std3d_state->msdf_pixel_range : 4.0f;
}

float Material::get_msdf_outline_size() const
{
	return std3d_state ? std3d_state->msdf_outline_size : 0.0f;
}

Material::DistanceFadeMode Material::get_distance_fade() const
{
	return std3d_state ? std3d_state->distance_fade : DISTANCE_FADE_DISABLED;
}

float Material::get_distance_fade_max_distance() const
{
	return std3d_state ? std3d_state->distance_fade_max_distance : 0.0f;
}

float Material::get_distance_fade_min_distance() const
{
	return std3d_state ? std3d_state->distance_fade_min_distance : 0.0f;
}

void Material::set_emission_operator(EmissionOperator p_op)
{
	if (!std3d_state || std3d_state->emission_op == p_op) {
		return;
	}
	std3d_state->emission_op = p_op;
	_queue_standard_3d_shader_change();
}

Material::EmissionOperator Material::get_emission_operator() const
{
	return std3d_state ? std3d_state->emission_op : EMISSION_OP_ADD;
}

Material::StencilMode Material::get_stencil_mode() const
{
	return std3d_state ? std3d_state->stencil_mode : STENCIL_MODE_DISABLED;
}

void Material::set_stencil_flags(int p_stencil_flags)
{
	if (!std3d_state || std3d_state->stencil_flags == p_stencil_flags) {
		return;
	}

	if ((p_stencil_flags & STENCIL_FLAG_READ) &&
		(std3d_state->stencil_flags & (STENCIL_FLAG_WRITE | STENCIL_FLAG_WRITE_DEPTH_FAIL))) {
		p_stencil_flags = p_stencil_flags & STENCIL_FLAG_READ;
	}

	if ((p_stencil_flags & (STENCIL_FLAG_WRITE | STENCIL_FLAG_WRITE_DEPTH_FAIL)) &&
		(std3d_state->stencil_flags & STENCIL_FLAG_READ)) {
		p_stencil_flags = p_stencil_flags & (STENCIL_FLAG_WRITE | STENCIL_FLAG_WRITE_DEPTH_FAIL);
	}

	if ((p_stencil_flags & STENCIL_FLAG_READ) &&
		(p_stencil_flags & (STENCIL_FLAG_WRITE | STENCIL_FLAG_WRITE_DEPTH_FAIL))) {
		p_stencil_flags = p_stencil_flags & STENCIL_FLAG_READ;
	}

	std3d_state->stencil_flags = p_stencil_flags;
	_queue_standard_3d_shader_change();
}

int Material::get_stencil_flags() const { return std3d_state ? std3d_state->stencil_flags : 0; }

void Material::set_stencil_compare(StencilCompare p_op)
{
	if (!std3d_state || std3d_state->stencil_compare == p_op) {
		return;
	}

	std3d_state->stencil_compare = p_op;
	_queue_standard_3d_shader_change();
}

Material::StencilCompare Material::get_stencil_compare() const
{
	return std3d_state ? std3d_state->stencil_compare : STENCIL_COMPARE_ALWAYS;
}

void Material::set_stencil_reference(int p_reference)
{
	if (!std3d_state || std3d_state->stencil_reference == p_reference) {
		return;
	}

	std3d_state->stencil_reference = p_reference;
	_queue_standard_3d_shader_change();

	Ref<Material> stencil_next_pass = _get_stencil_next_pass();
	if (stencil_next_pass.is_valid()) {
		stencil_next_pass->set_stencil_reference(p_reference);
	}
}

int Material::get_stencil_reference() const
{
	return std3d_state ? std3d_state->stencil_reference : 1;
}

void Material::set_stencil_effect_color(const Color& p_color)
{
	if (!std3d_state || std3d_state->stencil_effect_color == p_color) {
		return;
	}

	std3d_state->stencil_effect_color = p_color;
	Ref<Material> stencil_next_pass = _get_stencil_next_pass();
	(void)stencil_next_pass;
}

Color Material::get_stencil_effect_color() const
{
	return std3d_state ? std3d_state->stencil_effect_color : Color();
}

void Material::set_stencil_effect_outline_thickness(float p_outline_thickness)
{
	if (!std3d_state || std3d_state->stencil_effect_outline_thickness == p_outline_thickness) {
		return;
	}

	std3d_state->stencil_effect_outline_thickness = p_outline_thickness;

	Ref<Material> stencil_next_pass = _get_stencil_next_pass();
	if (stencil_next_pass.is_valid()) {
		stencil_next_pass->set_grow(p_outline_thickness);
	}
}

float Material::get_stencil_effect_outline_thickness() const
{
	return std3d_state ? std3d_state->stencil_effect_outline_thickness : 0.01f;
}

void Material::set_orm_mode(bool p_orm)
{
	if (!std3d_state || std3d_state->orm == p_orm) {
		return;
	}
	std3d_state->orm = p_orm;
	_queue_standard_3d_shader_change();
}

void Material::set_texture(TextureParam p_param, const Ref<Texture2D>& p_texture)
{
	ERR_FAIL_INDEX(p_param, TEXTURE_MAX);
	if (!std3d_state) {
		return;
	}
	std3d_state->textures[p_param] = p_texture;
	_queue_standard_3d_shader_change();
}

void Material::set_roughness(float p_roughness)
{
	if (!std3d_state || std3d_state->roughness == p_roughness) {
		return;
	}
	std3d_state->roughness = p_roughness;
	if (_is_initialized()) {
		_update_standard_3d_shader();
	}
}

void Material::set_metallic(float p_metallic)
{
	if (!std3d_state || std3d_state->metallic == p_metallic) {
		return;
	}
	std3d_state->metallic = p_metallic;
	if (_is_initialized()) {
		_update_standard_3d_shader();
	}
}

void Material::set_billboard_mode(BillboardMode p_mode)
{
	if (!std3d_state) {
		return;
	}
	std3d_state->billboard_mode = p_mode;
	_queue_standard_3d_shader_change();
}

Ref<Material> Material::_get_stencil_next_pass() const
{
	Ref<Material> bm = memnew(Material(KIND_STANDARD_3D));
	return bm;
}

void Material::set_specular(float p_specular)
{
	if (!std3d_state || std3d_state->specular == p_specular) {
		return;
	}
	std3d_state->specular = p_specular;
	if (_is_initialized()) {
		_update_standard_3d_shader();
	}
}

void Material::set_metallic_texture_channel(TextureChannel p_ch)
{
	if (std3d_state) {
		std3d_state->metallic_texture_channel = p_ch;
	}
}

void Material::set_grow(float p_grow)
{
	if (std3d_state) {
		std3d_state->grow = p_grow;
	}
}

void Material::set_alpha_antialiasing(AlphaAntiAliasing p_aa)
{
	if (std3d_state) {
		std3d_state->alpha_antialiasing_mode = p_aa;
	}
}

void Material::set_z_clip_scale(float) {}

void Material::set_uv2_triplanar_blend_sharpness(float) {}

void Material::set_uv2_scale(Vector3 const&) {}

void Material::set_uv2_offset(Vector3 const&) {}

void Material::set_uv1_triplanar_blend_sharpness(float) {}

void Material::set_uv1_scale(Vector3 const&) {}

void Material::set_uv1_offset(Vector3 const&) {}

void Material::set_transmittance_depth(float) {}

void Material::set_transmittance_color(Color const&) {}

void Material::set_transmittance_boost(float) {}

void Material::set_subsurface_scattering_strength(float) {}

void Material::set_stencil_mode(StencilMode) {}

void Material::set_rim_tint(float) {}

void Material::set_rim(float) {}

void Material::set_refraction_texture_channel(TextureChannel) {}

void Material::set_refraction(float) {}

void Material::set_proximity_fade_distance(float) {}

void Material::set_normal_scale(float) {}

void Material::set_msdf_pixel_range(float) {}

void Material::set_msdf_outline_size(float) {}

void Material::set_heightmap_scale(float) {}

void Material::set_heightmap_deep_parallax_min_layers(int) {}

void Material::set_heightmap_deep_parallax_max_layers(int) {}

void Material::set_heightmap_deep_parallax_flip_tangent(bool) {}

void Material::set_fov_override(float) {}

void Material::set_emission_energy_multiplier(float p_val)
{
	if (!std3d_state || std3d_state->emission_energy_multiplier == p_val) {
		return;
	}
	std3d_state->emission_energy_multiplier = p_val;
	if (_is_initialized()) {
		_update_standard_3d_shader();
	}
}

void Material::set_distance_fade_min_distance(float) {}

void Material::set_distance_fade_max_distance(float) {}

void Material::set_clearcoat_roughness(float) {}

void Material::set_clearcoat(float) {}

void Material::set_backlight(Color const&) {}

void Material::set_ao_texture_channel(TextureChannel) {}

void Material::set_ao_light_affect(float) {}

void Material::set_anisotropy(float) {}

void Material::set_alpha_scissor_threshold(float) {}

void Material::set_alpha_hash_scale(float) {}

void Material::set_alpha_antialiasing_edge(float) {}

// ---------------------------------------------------------------------------
// Material (KIND_CANVAS_ITEM)
// ---------------------------------------------------------------------------

void Material::cleanup_blit_shaders()
{
	for (int i = 0; i < 6; i++) {
		if (blit_shader_cache[i].is_valid()) {
			if (Renderer::data) {
				Renderer::free_rid(blit_shader_cache[i]);
			}
			blit_shader_cache[i] = RID();
		}
	}
}

void Material::_update_blit_shader(BlendMode p_blend)
{
	ERR_FAIL_INDEX(int(p_blend), 6);
	if (!Renderer::data) {
		return;
	}
	MutexLock shader_lock(blit_shader_mutex);
	int index = int(p_blend);
	if (blit_shader_cache[index].is_null()) {
		blit_shader_cache[index] = Renderer::shader_create();
		String code = "// NOTE: Shader automatically converted from " VLTR_VERSION_NAME
					  " " VLTR_VERSION_FULL_CONFIG "'s CanvasItemMaterial (TextureBlit).\n\n";

		code += "shader_type texture_blit;\nrender_mode ";
		switch (p_blend) {
		case BLEND_MODE_MIX:
			code += "blend_mix";
			break;
		case BLEND_MODE_ADD:
			code += "blend_add";
			break;
		case BLEND_MODE_SUB:
			code += "blend_sub";
			break;
		case BLEND_MODE_MUL:
			code += "blend_mul";
			break;
		case BLEND_MODE_PREMULT_ALPHA:
			code += "blend_mix";
			break;
		case BLEND_MODE_DISABLED:
			code += "blend_disabled";
			break;
		default:
			code += "blend_mix";
			break;
		}
		code += ";\n\n";

		code += "uniform sampler2D source_texture0 : hint_blit_source0;\n";
		code += "uniform sampler2D source_texture1 : hint_blit_source1;\n";
		code += "uniform sampler2D source_texture2 : hint_blit_source2;\n";
		code += "uniform sampler2D source_texture3 : hint_blit_source3;\n\n";

		code += "void blit() {\n";
		code += "	// Copies from each whole source texture to a rect on each output texture.\n";
		code += "	COLOR0 = texture(source_texture0, UV) * MODULATE;\n";
		code += "	COLOR1 = texture(source_texture1, UV) * MODULATE;\n";
		code += "	COLOR2 = texture(source_texture2, UV) * MODULATE;\n";
		code += "	COLOR3 = texture(source_texture3, UV) * MODULATE;\n}";
		Renderer::shader_set_code(blit_shader_cache[index], code);
	}
}

void Material::_update_canvas_item_shader()
{
	if (!canvas_state || canvas_state->texture_blit || !Renderer::data) {
		return;
	}

	CanvasItemMaterialKey mk = canvas_state->compute_key();
	if (mk == canvas_state->current_key) {
		return;
	}

	if (canvas_shader_map.has(canvas_state->current_key)) {
		canvas_shader_map[canvas_state->current_key].users--;
		if (canvas_shader_map[canvas_state->current_key].users == 0) {
			Renderer::free_rid(canvas_shader_map[canvas_state->current_key].shader);
			canvas_shader_map.erase(canvas_state->current_key);
		}
	}

	canvas_state->current_key = mk;

	if (_get_material().is_null()) {
		_set_material(Renderer::material_create());
	}

	if (canvas_shader_map.has(mk)) {
		Renderer::material_set_shader(_get_material(), canvas_shader_map[mk].shader);
		canvas_shader_map[mk].users++;
		return;
	}

	String code = "// NOTE: Shader automatically converted from " VLTR_VERSION_NAME
				  " " VLTR_VERSION_FULL_CONFIG "'s CanvasItemMaterial.\n\n";

	code += "shader_type canvas_item;\nrender_mode ";
	switch (canvas_state->blend_mode) {
	case BLEND_MODE_MIX:
		code += "blend_mix";
		break;
	case BLEND_MODE_ADD:
		code += "blend_add";
		break;
	case BLEND_MODE_SUB:
		code += "blend_sub";
		break;
	case BLEND_MODE_MUL:
		code += "blend_mul";
		break;
	case BLEND_MODE_PREMULT_ALPHA:
		code += "blend_premul_alpha";
		break;
	case BLEND_MODE_DISABLED:
		code += "blend_disabled";
		break;
	}

	switch (canvas_state->light_mode) {
	case LIGHT_MODE_NORMAL:
		break;
	case LIGHT_MODE_UNSHADED:
		code += ",unshaded";
		break;
	case LIGHT_MODE_LIGHT_ONLY:
		code += ",light_only";
		break;
	}

	code += ";\n";

	if (canvas_state->particles_animation) {
		code += "uniform int particles_anim_h_frames;\n";
		code += "uniform int particles_anim_v_frames;\n";
		code += "uniform bool particles_anim_loop;\n\n";

		code += "void vertex() {\n";
		code += "	float h_frames = float(particles_anim_h_frames);\n";
		code += "	float v_frames = float(particles_anim_v_frames);\n";
		code += "	VERTEX.xy /= vec2(h_frames, v_frames);\n";
		code += "	float particle_total_frames = float(particles_anim_h_frames * "
				"particles_anim_v_frames);\n";
		code +=
			"	float particle_frame = floor(INSTANCE_CUSTOM.z * float(particle_total_frames));\n";
		code += "	if (!particles_anim_loop) {\n";
		code +=
			"		particle_frame = clamp(particle_frame, 0.0, particle_total_frames - 1.0);\n";
		code += "	} else {\n";
		code += "		particle_frame = mod(particle_frame, particle_total_frames);\n";
		code += "	}";
		code += "	UV /= vec2(h_frames, v_frames);\n";
		code += "	UV += vec2(mod(particle_frame, h_frames) / h_frames, floor((particle_frame + "
				"0.5) / h_frames) / v_frames);\n";
		code += "}\n";
	}

	CachedShaderEntry shader_data;
	shader_data.shader = Renderer::shader_create();
	shader_data.users = 1;

	Renderer::shader_set_code(shader_data.shader, code);

	canvas_shader_map[mk] = shader_data;

	Renderer::material_set_shader(_get_material(), shader_data.shader);
}

void Material::_queue_canvas_item_shader_change()
{
	if (!canvas_state || canvas_state->texture_blit || !_is_initialized()) {
		return;
	}

	MutexLock lock(canvas_material_mutex);

	if (!canvas_state->element.in_list()) {
		canvas_dirty_materials.add(&canvas_state->element);
	}
}

void Material::set_texture_blit(bool p_enable)
{
	if (!canvas_state || canvas_state->texture_blit == p_enable) {
		return;
	}

	if (!canvas_state->texture_blit) {
		MutexLock lock(canvas_material_mutex);
		if (canvas_state->element.in_list()) {
			canvas_state->element.remove_from_list();
		}
		if (canvas_shader_map.has(canvas_state->current_key)) {
			canvas_shader_map[canvas_state->current_key].users--;
			if (canvas_shader_map[canvas_state->current_key].users == 0) {
				if (Renderer::data) {
					Renderer::free_rid(canvas_shader_map[canvas_state->current_key].shader);
				}
				canvas_shader_map.erase(canvas_state->current_key);
			}
		}
		canvas_state->current_key = INVALID_CANVAS_MATERIAL_KEY;
	}

	canvas_state->texture_blit = p_enable;
	canvas_state->blit_shader_set = false;

	if (Renderer::data) {
		if (_get_material().is_null()) {
			_set_material(Renderer::material_create());
		}
		if (canvas_state->texture_blit) {
			_update_blit_shader(canvas_state->blend_mode);
			Renderer::material_set_shader(
				_get_material(), blit_shader_cache[int(canvas_state->blend_mode)]);
			canvas_state->blit_shader_set = true;
		} else {
			Renderer::material_set_shader(_get_material(), RID());
			_queue_canvas_item_shader_change();
		}
	}
}

void Material::set_light_mode(LightMode p_light_mode)
{
	if (!canvas_state) {
		return;
	}
	canvas_state->light_mode = p_light_mode;
	_queue_canvas_item_shader_change();
}

Material::LightMode Material::get_light_mode() const
{
	return canvas_state ? canvas_state->light_mode : LIGHT_MODE_NORMAL;
}

void Material::set_particles_animation(bool p_particles_anim)
{
	if (!canvas_state) {
		return;
	}
	canvas_state->particles_animation = p_particles_anim;
	_queue_canvas_item_shader_change();
}

bool Material::get_particles_animation() const
{
	return canvas_state ? canvas_state->particles_animation : false;
}

void Material::_init_canvas_item_state(bool p_texture_blit)
{
	canvas_state = memnew(CanvasItemState(this));
	canvas_state->texture_blit = p_texture_blit;
	canvas_state->current_key = INVALID_CANVAS_MATERIAL_KEY;
	if (Renderer::data) {
		_set_material(Renderer::material_create());
	}
	set_particles_anim_h_frames(1);
	set_particles_anim_v_frames(1);
	set_particles_anim_loop(false);
	_mark_ready();
	if (canvas_state->texture_blit) {
		_update_blit_shader(canvas_state->blend_mode);
	} else {
		_queue_canvas_item_shader_change();
	}
}

void Material::_free_canvas_item_state()
{
	if (!canvas_state) {
		return;
	}
	{
		MutexLock lock(canvas_material_mutex);
		if (canvas_state->element.in_list()) {
			canvas_state->element.remove_from_list();
		}
		if (Renderer::data && !canvas_state->texture_blit &&
			canvas_shader_map.has(canvas_state->current_key)) {
			canvas_shader_map[canvas_state->current_key].users--;
			if (canvas_shader_map[canvas_state->current_key].users == 0) {
				Renderer::free_rid(canvas_shader_map[canvas_state->current_key].shader);
				canvas_shader_map.erase(canvas_state->current_key);
			}
			if (_get_material().is_valid()) {
				Renderer::material_set_shader(_get_material(), RID());
			}
		}
	}
	memdelete(canvas_state);
	canvas_state = nullptr;
}

// ---------------------------------------------------------------------------
// Material (KIND_PARTICLE_PROCESS)
// ---------------------------------------------------------------------------

void Material::_queue_particle_process_shader_change()
{
	if (!particle_state || !_is_initialized()) {
		return;
	}

	MutexLock lock(particle_dirty_materials_mutex);

	if (!particle_state->element.in_list()) {
		particle_dirty_materials.add(&particle_state->element);
	}
}

bool Material::has_min_max_property(const String& p_name)
{
	return min_max_properties.has(p_name);
}

Vector3 Material::get_direction() const
{
	return particle_state ? particle_state->direction : Vector3();
}

float Material::get_spread() const { return particle_state ? particle_state->spread : 0.0f; }

float Material::get_flatness() const { return particle_state ? particle_state->flatness : 0.0f; }

Vector3 Material::get_velocity_pivot()
{
	return particle_state ? particle_state->velocity_pivot : Vector3();
}

void Material::set_param(Parameter p_param, const Vector2& p_value)
{
	set_param_min(p_param, p_value.x);
	set_param_max(p_param, p_value.y);
}

Vector2 Material::get_param(Parameter p_param) const
{
	return Vector2(get_param_min(p_param), get_param_max(p_param));
}

float Material::get_param_min(Parameter p_param) const
{
	ERR_FAIL_INDEX_V(p_param, PARAM_MAX, 0);
	return particle_state ? particle_state->params_min[p_param] : 0.0f;
}

float Material::get_param_max(Parameter p_param) const
{
	ERR_FAIL_INDEX_V(p_param, PARAM_MAX, 0);
	return particle_state ? particle_state->params_max[p_param] : 0.0f;
}

Ref<Texture2D> Material::get_param_texture(Parameter p_param) const
{
	ERR_FAIL_INDEX_V(p_param, PARAM_MAX, Ref<Texture2D>());
	return particle_state ? particle_state->tex_parameters[p_param] : Ref<Texture2D>();
}

Color Material::get_color() const { return particle_state ? particle_state->color : Color(); }

Ref<Texture2D> Material::get_color_ramp() const
{
	return particle_state ? particle_state->color_ramp : Ref<Texture2D>();
}

Ref<Texture2D> Material::get_color_initial_ramp() const
{
	return particle_state ? particle_state->color_initial_ramp : Ref<Texture2D>();
}

Ref<Texture2D> Material::get_alpha_curve() const
{
	return particle_state ? particle_state->alpha_curve : Ref<Texture2D>();
}

Ref<Texture2D> Material::get_emission_curve() const
{
	return particle_state ? particle_state->emission_curve : Ref<Texture2D>();
}

Ref<Texture2D> Material::get_velocity_limit_curve() const
{
	return particle_state ? particle_state->velocity_limit_curve : Ref<Texture2D>();
}

bool Material::get_particle_flag(ParticleFlags p_particle_flag) const
{
	ERR_FAIL_INDEX_V(p_particle_flag, PARTICLE_FLAG_MAX, false);
	return particle_state ? particle_state->particle_flags[p_particle_flag] : false;
}

Material::EmissionShape Material::get_emission_shape() const
{
	return particle_state ? particle_state->emission_shape : EMISSION_SHAPE_POINT;
}

real_t Material::get_emission_sphere_radius() const
{
	return particle_state ? particle_state->emission_sphere_radius : 0.0f;
}

Vector3 Material::get_emission_box_extents() const
{
	return particle_state ? particle_state->emission_box_extents : Vector3();
}

Ref<Texture2D> Material::get_emission_point_texture() const
{
	return particle_state ? particle_state->emission_point_texture : Ref<Texture2D>();
}

Ref<Texture2D> Material::get_emission_normal_texture() const
{
	return particle_state ? particle_state->emission_normal_texture : Ref<Texture2D>();
}

Ref<Texture2D> Material::get_emission_color_texture() const
{
	return particle_state ? particle_state->emission_color_texture : Ref<Texture2D>();
}

int Material::get_emission_point_count() const
{
	return particle_state ? particle_state->emission_point_count : 1;
}

Vector3 Material::get_emission_ring_axis() const
{
	return particle_state ? particle_state->emission_ring_axis : Vector3();
}

real_t Material::get_emission_ring_height() const
{
	return particle_state ? particle_state->emission_ring_height : 0.0f;
}

real_t Material::get_emission_ring_radius() const
{
	return particle_state ? particle_state->emission_ring_radius : 0.0f;
}

real_t Material::get_emission_ring_inner_radius() const
{
	return particle_state ? particle_state->emission_ring_inner_radius : 0.0f;
}

real_t Material::get_emission_ring_cone_angle() const
{
	return particle_state ? particle_state->emission_ring_cone_angle : 0.0f;
}

Vector3 Material::get_emission_shape_offset() const
{
	return particle_state ? particle_state->emission_shape_offset : Vector3();
}

Vector3 Material::get_emission_shape_scale() const
{
	return particle_state ? particle_state->emission_shape_scale : Vector3(1.0f, 1.0f, 1.0f);
}

double Material::get_inherit_velocity_ratio()
{
	return particle_state ? particle_state->inherit_emitter_velocity_ratio : 0.0;
}

bool Material::is_using_scale_3d() const
{
	return particle_state ? particle_state->use_scale_3d : false;
}

Vector3 Material::get_scale_3d_min() const
{
	return particle_state ? particle_state->scale_3d_min : Vector3();
}

Vector3 Material::get_scale_3d_max() const
{
	return particle_state ? particle_state->scale_3d_max : Vector3();
}

bool Material::is_using_rotation_3d() const
{
	return particle_state ? particle_state->use_rotation_3d : false;
}

Vector3 Material::get_rotation_3d_min() const
{
	return particle_state ? particle_state->rotation_3d_min : Vector3();
}

Vector3 Material::get_rotation_3d_max() const
{
	return particle_state ? particle_state->rotation_3d_max : Vector3();
}

bool Material::is_using_rotation_velocity_3d() const
{
	return particle_state ? particle_state->using_rotation_velocity_3d : false;
}

Vector3 Material::get_rotation_velocity_3d_min() const
{
	return particle_state ? particle_state->rotation_velocity_3d_min : Vector3();
}

Vector3 Material::get_rotation_velocity_3d_max() const
{
	return particle_state ? particle_state->rotation_velocity_3d_max : Vector3();
}

Ref<Texture2D> Material::get_rotation_velocity_3d_curve() const
{
	return particle_state ? particle_state->rotation_velocity_3d_curve : Ref<Texture2D>();
}

bool Material::get_turbulence_enabled() const
{
	return particle_state ? particle_state->turbulence_enabled : false;
}

float Material::get_turbulence_noise_strength() const
{
	return particle_state ? particle_state->turbulence_noise_strength : 0.0f;
}

float Material::get_turbulence_noise_scale() const
{
	return particle_state ? particle_state->turbulence_noise_scale : 0.0f;
}

float Material::get_turbulence_noise_speed_random() const
{
	return particle_state ? particle_state->turbulence_noise_speed_random : 0.0f;
}

Vector3 Material::get_turbulence_noise_speed() const
{
	return particle_state ? particle_state->turbulence_noise_speed : Vector3();
}

Vector3 Material::get_gravity() const
{
	return particle_state ? particle_state->gravity : Vector3();
}

double Material::get_lifetime_randomness() const
{
	return particle_state ? particle_state->lifetime_randomness : 0.0;
}

Material::SubEmitterMode Material::get_sub_emitter_mode() const
{
	return particle_state ? particle_state->sub_emitter_mode : SUB_EMITTER_DISABLED;
}

double Material::get_sub_emitter_frequency() const
{
	return particle_state ? particle_state->sub_emitter_frequency : 0.0;
}

int Material::get_sub_emitter_amount_at_end() const
{
	return particle_state ? particle_state->sub_emitter_amount_at_end : 0;
}

int Material::get_sub_emitter_amount_at_collision() const
{
	return particle_state ? particle_state->sub_emitter_amount_at_collision : 0;
}

int Material::get_sub_emitter_amount_at_start() const
{
	return particle_state ? particle_state->sub_emitter_amount_at_start : 0;
}

bool Material::get_sub_emitter_keep_velocity() const
{
	return particle_state ? particle_state->sub_emitter_keep_velocity : false;
}

void Material::set_attractor_interaction_enabled(bool p_enable)
{
	if (!particle_state) {
		return;
	}
	particle_state->attractor_interaction_enabled = p_enable;
	_queue_particle_process_shader_change();
}

bool Material::is_attractor_interaction_enabled() const
{
	return particle_state ? particle_state->attractor_interaction_enabled : false;
}

Material::CollisionMode Material::get_collision_mode() const
{
	return particle_state ? particle_state->collision_mode : COLLISION_DISABLED;
}

void Material::set_collision_use_scale(bool p_scale)
{
	if (!particle_state) {
		return;
	}
	particle_state->collision_scale = p_scale;
	_queue_particle_process_shader_change();
}

bool Material::is_collision_using_scale() const
{
	return particle_state ? particle_state->collision_scale : false;
}

float Material::get_collision_friction() const
{
	return particle_state ? particle_state->collision_friction : 0.0f;
}

float Material::get_collision_bounce() const
{
	return particle_state ? particle_state->collision_bounce : 0.0f;
}

void Material::_init_particle_process_state()
{
	particle_state = memnew(ParticleProcessState(this));
	if (Renderer::data) {
		_set_material(Renderer::material_create());
	}

	set_direction(Vector3(1, 0, 0));
	set_spread(45);
	set_flatness(0);
	set_param_min(PARAM_INITIAL_LINEAR_VELOCITY, 0);
	set_param_min(PARAM_ANGULAR_VELOCITY, 0);
	set_param_min(PARAM_ORBIT_VELOCITY, 0);
	set_param_min(PARAM_LINEAR_ACCEL, 0);
	set_param_min(PARAM_RADIAL_ACCEL, 0);
	set_param_min(PARAM_TANGENTIAL_ACCEL, 0);
	set_param_min(PARAM_DAMPING, 0);
	set_param_min(PARAM_ANGLE, 0);
	set_param_min(PARAM_SCALE, 1);
	set_param_min(PARAM_HUE_VARIATION, 0);
	set_param_min(PARAM_ANIM_SPEED, 0);
	set_param_min(PARAM_ANIM_OFFSET, 0);
	set_param_max(PARAM_INITIAL_LINEAR_VELOCITY, 0);
	set_param_max(PARAM_ANGULAR_VELOCITY, 0);
	set_param_max(PARAM_ORBIT_VELOCITY, 0);
	set_param_max(PARAM_LINEAR_ACCEL, 0);
	set_param_max(PARAM_RADIAL_ACCEL, 0);
	set_param_max(PARAM_TANGENTIAL_ACCEL, 0);
	set_param_max(PARAM_DAMPING, 0);
	set_param_max(PARAM_ANGLE, 0);
	set_param_max(PARAM_SCALE, 1);
	set_param_max(PARAM_HUE_VARIATION, 0);
	set_param_max(PARAM_ANIM_SPEED, 0);
	set_param_max(PARAM_ANIM_OFFSET, 0);
	set_param_min(PARAM_DIRECTIONAL_VELOCITY, 1.0);
	set_param_max(PARAM_DIRECTIONAL_VELOCITY, 1.0);
	set_use_scale_3d(false);
	set_scale_3d_min(Vector3(1.0, 1.0, 1.0));
	set_scale_3d_max(Vector3(1.0, 1.0, 1.0));
	set_use_rotation_3d(false);
	set_rotation_3d_min(Vector3(0.0, 0.0, 0.0));
	set_rotation_3d_max(Vector3(0.0, 0.0, 0.0));
	set_emission_shape(EMISSION_SHAPE_POINT);
	set_emission_sphere_radius(1);
	set_emission_box_extents(Vector3(1, 1, 1));
	set_emission_ring_axis(Vector3(0, 0, 1.0));
	set_emission_ring_height(1);
	set_emission_ring_radius(1);
	set_emission_ring_inner_radius(0);
	set_emission_ring_cone_angle(90);
	set_emission_shape_offset(Vector3(0.0, 0.0, 0.0));
	set_emission_shape_scale(Vector3(1.0, 1.0, 1.0));

	set_turbulence_enabled(false);
	set_turbulence_noise_speed(Vector3(0.0, 0.0, 0.0));
	set_turbulence_noise_strength(1);
	set_turbulence_noise_scale(9);
	set_turbulence_noise_speed_random(0.2);
	set_param_min(PARAM_TURB_VEL_INFLUENCE, 0.1);
	set_param_max(PARAM_TURB_VEL_INFLUENCE, 0.1);
	set_param_min(PARAM_TURB_INIT_DISPLACEMENT, 0.0);
	set_param_max(PARAM_TURB_INIT_DISPLACEMENT, 0.0);

	set_gravity(Vector3(0, -9.8, 0));
	set_lifetime_randomness(0);

	set_sub_emitter_mode(SUB_EMITTER_DISABLED);
	set_sub_emitter_frequency(4);
	set_sub_emitter_amount_at_end(1);
	set_sub_emitter_amount_at_collision(1);
	set_sub_emitter_amount_at_start(1);
	set_sub_emitter_keep_velocity(false);

	set_attractor_interaction_enabled(true);
	set_collision_mode(COLLISION_DISABLED);
	set_collision_bounce(0.0);
	set_collision_friction(0.0);
	set_collision_use_scale(false);

	for (int i = 0; i < PARTICLE_FLAG_MAX; i++) {
		particle_state->particle_flags[i] = false;
	}

	set_color(Color(1, 1, 1, 1));

	particle_state->current_key.invalid_key = 1;
}

void Material::_free_particle_process_state()
{
	if (!particle_state) {
		return;
	}
	{
		MutexLock dirty_lock(particle_dirty_materials_mutex);
		if (particle_state->element.in_list()) {
			particle_state->element.remove_from_list();
		}
	}
	if (Renderer::data) {
		MutexLock lock(particle_shader_map_mutex);
		if (particle_shader_map.has(particle_state->current_key)) {
			particle_shader_map[particle_state->current_key].users--;
			if (particle_shader_map[particle_state->current_key].users == 0) {
				Renderer::free_rid(particle_shader_map[particle_state->current_key].shader);
				particle_shader_map.erase(particle_state->current_key);
			}
			if (_get_material().is_valid()) {
				Renderer::material_set_shader(_get_material(), RID());
			}
		}
	}
	memdelete(particle_state);
	particle_state = nullptr;
}

void Material::set_param_min(Parameter, float) {}

void Material::set_param_max(Parameter, float) {}

void Material::_update_particle_process_shader() {}

void Material::set_use_scale_3d(bool) {}

void Material::set_use_rotation_3d(bool) {}

void Material::set_turbulence_noise_strength(float) {}

void Material::set_turbulence_noise_speed(Vector3 const&) {}

void Material::set_turbulence_noise_speed_random(float) {}

void Material::set_turbulence_noise_scale(float) {}

void Material::set_turbulence_enabled(bool) {}

void Material::set_sub_emitter_mode(SubEmitterMode) {}

void Material::set_sub_emitter_keep_velocity(bool) {}

void Material::set_sub_emitter_frequency(double) {}

void Material::set_sub_emitter_amount_at_start(int) {}

void Material::set_sub_emitter_amount_at_end(int) {}

void Material::set_sub_emitter_amount_at_collision(int) {}

void Material::set_spread(float) {}

void Material::set_scale_3d_min(Vector3 const&) {}

void Material::set_scale_3d_max(Vector3 const&) {}

void Material::set_rotation_3d_min(Vector3 const&) {}

void Material::set_rotation_3d_max(Vector3 const&) {}

void Material::set_lifetime_randomness(double) {}

void Material::set_gravity(Vector3 const&) {}

void Material::set_flatness(float) {}

void Material::set_emission_sphere_radius(real_t) {}

void Material::set_emission_shape_scale(Vector3 const&) {}

void Material::set_emission_shape(EmissionShape) {}

void Material::set_emission_shape_offset(Vector3 const&) {}

void Material::set_emission_ring_radius(real_t) {}

void Material::set_emission_ring_inner_radius(real_t) {}

void Material::set_emission_ring_height(real_t) {}

void Material::set_emission_ring_cone_angle(real_t) {}

void Material::set_emission_ring_axis(Vector3) {}

void Material::set_emission_box_extents(Vector3) {}

void Material::set_direction(Vector3) {}

void Material::set_color(Color const&) {}

void Material::set_collision_mode(CollisionMode) {}

void Material::set_collision_friction(float) {}

void Material::set_collision_bounce(float) {}

// ---------------------------------------------------------------------------
// Material (KIND_SKY)
// ---------------------------------------------------------------------------

void Material::set_mode(Mode p_mode)
{
	if (!sky_state || sky_state->mode == p_mode) {
		return;
	}
	sky_state->mode = p_mode;
	if (sky_state->shader_set && _get_material().is_valid() && Renderer::data) {
		sky_state->shader_set = false;
		Renderer::material_set_shader(_get_material(), get_shader_rid());
		sky_state->shader_set = true;
	}
}

// Procedural sky

void Material::set_sky_top_color(const Color& p_sky_top)
{
	if (sky_state) {
		sky_state->sky_top_color = p_sky_top;
	}
}

Color Material::get_sky_top_color() const
{
	return sky_state ? sky_state->sky_top_color : Color(0.385, 0.454, 0.55);
}

void Material::set_sky_horizon_color(const Color& p_sky_horizon)
{
	if (sky_state) {
		sky_state->sky_horizon_color = p_sky_horizon;
	}
}

Color Material::get_sky_horizon_color() const
{
	return sky_state ? sky_state->sky_horizon_color : Color(0.6463, 0.6558, 0.6708);
}

void Material::set_sky_curve(float p_curve)
{
	if (sky_state) {
		sky_state->sky_curve = p_curve;
	}
}

float Material::get_sky_curve() const { return sky_state ? sky_state->sky_curve : 0.15f; }

void Material::set_sky_energy_multiplier(float p_multiplier)
{
	if (sky_state) {
		sky_state->sky_energy_multiplier = p_multiplier;
	}
}

float Material::get_sky_energy_multiplier() const
{
	return sky_state ? sky_state->sky_energy_multiplier : 1.0f;
}

void Material::set_sky_cover(const Ref<Texture2D>& p_sky_cover)
{
	if (!sky_state) {
		return;
	}
	sky_state->sky_cover = p_sky_cover;
	if (sky_state->mode == MODE_PROCEDURAL && Renderer::data) {
		_update_procedural_shader(sky_state->use_debanding, sky_state->sky_cover.is_valid());
		if (sky_state->shader_set && _get_material().is_valid()) {
			Renderer::material_set_shader(_get_material(), _get_procedural_shader_cache());
		}
	}
}

Ref<Texture2D> Material::get_sky_cover() const
{
	return sky_state ? sky_state->sky_cover : Ref<Texture2D>();
}

void Material::set_sky_cover_modulate(const Color& p_sky_cover_modulate)
{
	if (sky_state) {
		sky_state->sky_cover_modulate = p_sky_cover_modulate;
	}
}

Color Material::get_sky_cover_modulate() const
{
	return sky_state ? sky_state->sky_cover_modulate : Color(1, 1, 1);
}

void Material::set_ground_bottom_color(const Color& p_ground_bottom)
{
	if (sky_state) {
		sky_state->ground_bottom_color = p_ground_bottom;
	}
}

Color Material::get_ground_bottom_color() const
{
	return sky_state ? sky_state->ground_bottom_color : Color(0.2, 0.169, 0.133);
}

void Material::set_ground_horizon_color(const Color& p_ground_horizon)
{
	if (sky_state) {
		sky_state->ground_horizon_color = p_ground_horizon;
	}
}

Color Material::get_ground_horizon_color() const
{
	return sky_state ? sky_state->ground_horizon_color : Color(0.6463, 0.6558, 0.6708);
}

void Material::set_ground_curve(float p_curve)
{
	if (sky_state) {
		sky_state->ground_curve = p_curve;
	}
}

float Material::get_ground_curve() const { return sky_state ? sky_state->ground_curve : 0.02f; }

void Material::set_ground_energy_multiplier(float p_energy)
{
	if (sky_state) {
		sky_state->ground_energy_multiplier = p_energy;
	}
}

float Material::get_ground_energy_multiplier() const
{
	return sky_state ? sky_state->ground_energy_multiplier : 1.0f;
}

void Material::set_sun_angle_max(float p_angle)
{
	if (sky_state) {
		sky_state->sun_angle_max = p_angle;
	}
}

float Material::get_sun_angle_max() const { return sky_state ? sky_state->sun_angle_max : 30.0f; }

void Material::set_sun_curve(float p_curve)
{
	if (sky_state) {
		sky_state->sun_curve = p_curve;
	}
}

float Material::get_sun_curve() const { return sky_state ? sky_state->sun_curve : 0.15f; }

// Shared sky

void Material::set_use_debanding(bool p_use_debanding)
{
	if (!sky_state) {
		return;
	}
	sky_state->use_debanding = p_use_debanding;
	if (!Renderer::data) {
		return;
	}
	if (sky_state->mode == MODE_PROCEDURAL) {
		_update_procedural_shader(sky_state->use_debanding, sky_state->sky_cover.is_valid());
		if (sky_state->shader_set && _get_material().is_valid()) {
			Renderer::material_set_shader(_get_material(), _get_procedural_shader_cache());
		}
	}
	else if (sky_state->mode == MODE_PHYSICAL) {
		_update_physical_shader(sky_state->use_debanding, sky_state->night_sky.is_valid());
		if (sky_state->shader_set && _get_material().is_valid()) {
			Renderer::material_set_shader(_get_material(), _get_physical_shader_cache());
		}
	}
}

bool Material::get_use_debanding() const { return sky_state ? sky_state->use_debanding : true; }

void Material::set_energy_multiplier(float p_multiplier)
{
	if (sky_state) {
		sky_state->energy_multiplier = p_multiplier;
	}
}

float Material::get_energy_multiplier() const
{
	return sky_state ? sky_state->energy_multiplier : 1.0f;
}

void Material::set_exposure_value(float p_exposure)
{
	set_energy_multiplier(Math::pow(2.0f, p_exposure));
}

float Material::get_exposure_value() const
{
	return Math::log(get_energy_multiplier()) / Math::log(2.0f);
}

// Panorama sky

void Material::set_panorama(const Ref<Texture2D>& p_panorama)
{
	if (sky_state) {
		sky_state->panorama = p_panorama;
	}
}

Ref<Texture2D> Material::get_panorama() const
{
	return sky_state ? sky_state->panorama : Ref<Texture2D>();
}

void Material::set_filtering_enabled(bool p_enabled)
{
	if (!sky_state) {
		return;
	}
	sky_state->filter = p_enabled;
	if (sky_state->mode == MODE_PANORAMA && Renderer::data) {
		_update_panorama_shader(sky_state->filter);
		if (sky_state->shader_set && _get_material().is_valid()) {
			Renderer::material_set_shader(
				_get_material(), panorama_shader_cache[int(sky_state->filter)]);
		}
	}
}

bool Material::is_filtering_enabled() const { return sky_state ? sky_state->filter : true; }

// Physical sky

void Material::set_rayleigh_coefficient(float p_rayleigh)
{
	if (sky_state) {
		sky_state->rayleigh = p_rayleigh;
	}
}

float Material::get_rayleigh_coefficient() const { return sky_state ? sky_state->rayleigh : 2.0f; }

void Material::set_rayleigh_color(Color p_rayleigh_color)
{
	if (sky_state) {
		sky_state->rayleigh_color = p_rayleigh_color;
	}
}

Color Material::get_rayleigh_color() const
{
	return sky_state ? sky_state->rayleigh_color : Color(0.3, 0.405, 0.6);
}

void Material::set_turbidity(float p_turbidity)
{
	if (sky_state) {
		sky_state->turbidity = p_turbidity;
	}
}

float Material::get_turbidity() const { return sky_state ? sky_state->turbidity : 10.0f; }

void Material::set_mie_coefficient(float p_mie)
{
	if (sky_state) {
		sky_state->mie = p_mie;
	}
}

float Material::get_mie_coefficient() const { return sky_state ? sky_state->mie : 0.005f; }

void Material::set_mie_eccentricity(float p_eccentricity)
{
	if (sky_state) {
		sky_state->mie_eccentricity = p_eccentricity;
	}
}

float Material::get_mie_eccentricity() const
{
	return sky_state ? sky_state->mie_eccentricity : 0.8f;
}

void Material::set_mie_color(Color p_mie_color)
{
	if (sky_state) {
		sky_state->mie_color = p_mie_color;
	}
}

Color Material::get_mie_color() const
{
	return sky_state ? sky_state->mie_color : Color(0.69, 0.729, 0.812);
}

void Material::set_sun_disk_scale(float p_sun_disk_scale)
{
	if (sky_state) {
		sky_state->sun_disk_scale = p_sun_disk_scale;
	}
}

float Material::get_sun_disk_scale() const { return sky_state ? sky_state->sun_disk_scale : 1.0f; }

void Material::set_ground_color(Color p_ground_color)
{
	if (sky_state) {
		sky_state->ground_color = p_ground_color;
	}
}

Color Material::get_ground_color() const
{
	return sky_state ? sky_state->ground_color : Color(0.1, 0.07, 0.034);
}

void Material::set_night_sky(const Ref<Texture2D>& p_night_sky)
{
	if (!sky_state) {
		return;
	}
	sky_state->night_sky = p_night_sky;
	if (sky_state->mode == MODE_PHYSICAL && Renderer::data) {
		_update_physical_shader(sky_state->use_debanding, sky_state->night_sky.is_valid());
		if (sky_state->shader_set && _get_material().is_valid()) {
			Renderer::material_set_shader(_get_material(), _get_physical_shader_cache());
		}
	}
}

Ref<Texture2D> Material::get_night_sky() const
{
	return sky_state ? sky_state->night_sky : Ref<Texture2D>();
}

// Fog

void Material::set_density(float p_density)
{
	if (sky_state) {
		sky_state->density = p_density;
	}
}

float Material::get_density() const { return sky_state ? sky_state->density : 1.0f; }

void Material::set_height_falloff(float p_falloff)
{
	if (sky_state) {
		sky_state->height_falloff = p_falloff;
	}
}

float Material::get_height_falloff() const { return sky_state ? sky_state->height_falloff : 0.0f; }

void Material::set_edge_fade(float p_edge_fade)
{
	if (sky_state) {
		sky_state->edge_fade = p_edge_fade;
	}
}

float Material::get_edge_fade() const { return sky_state ? sky_state->edge_fade : 0.1f; }

void Material::set_density_texture(const Ref<Texture3D>& p_texture)
{
	if (sky_state) {
		sky_state->density_texture = p_texture;
	}
}

Ref<Texture3D> Material::get_density_texture() const
{
	return sky_state ? sky_state->density_texture : Ref<Texture3D>();
}

// Shader management

RID Material::_get_procedural_shader_cache() const
{
	if (!sky_state) {
		return RID();
	}
	return procedural_shader_cache[int(sky_state->use_debanding) +
								   (sky_state->sky_cover.is_valid() ? 2 : 0)];
}

RID Material::_get_physical_shader_cache() const
{
	if (!sky_state) {
		return RID();
	}
	return physical_shader_cache[int(sky_state->use_debanding) +
								 (sky_state->night_sky.is_valid() ? 2 : 0)];
}

void Material::cleanup_shader()
{
	for (int i = 0; i < 4; i++) {
		if (procedural_shader_cache[i].is_valid()) {
			if (Renderer::data) {
				Renderer::free_rid(procedural_shader_cache[i]);
			}
			procedural_shader_cache[i] = RID();
		}
	}
	for (int i = 0; i < 2; i++) {
		if (panorama_shader_cache[i].is_valid()) {
			if (Renderer::data) {
				Renderer::free_rid(panorama_shader_cache[i]);
			}
			panorama_shader_cache[i] = RID();
		}
	}
	for (int i = 0; i < 4; i++) {
		if (physical_shader_cache[i].is_valid()) {
			if (Renderer::data) {
				Renderer::free_rid(physical_shader_cache[i]);
			}
			physical_shader_cache[i] = RID();
		}
	}
	if (fog_shader.is_valid()) {
		if (Renderer::data) {
			Renderer::free_rid(fog_shader);
		}
		fog_shader = RID();
	}
}

void Material::_update_procedural_shader(bool p_use_debanding, bool p_use_sky_cover)
{
	if (!Renderer::data) {
		return;
	}
	MutexLock shader_lock(sky_shader_mutex);
	int index = int(p_use_debanding) + int(p_use_sky_cover) * 2;
	if (procedural_shader_cache[index].is_null()) {
		procedural_shader_cache[index] = Renderer::shader_create();

		Renderer::shader_set_code(procedural_shader_cache[index],
			vformat(R"(
// NOTE: Shader automatically converted from )" VLTR_VERSION_NAME " " VLTR_VERSION_FULL_CONFIG
					R"('s SkyMaterial (Procedural).

shader_type sky;
%s

uniform vec4 sky_top_color : source_color = vec4(0.385, 0.454, 0.55, 1.0);
uniform vec4 sky_horizon_color : source_color = vec4(0.646, 0.656, 0.67, 1.0);
uniform float inv_sky_curve : hint_range(1, 100) = 4.0;
uniform vec4 ground_bottom_color : source_color = vec4(0.2, 0.169, 0.133, 1.0);
uniform vec4 ground_horizon_color : source_color = vec4(0.646, 0.656, 0.67, 1.0);
uniform float inv_ground_curve : hint_range(1, 100) = 30.0;
uniform float sun_angle_max = 0.877;
uniform float inv_sun_curve : hint_range(1, 100) = 22.78;
uniform float exposure : hint_range(0, 128) = 1.0;

uniform sampler2D sky_cover : filter_linear, source_color, hint_default_black;
uniform vec4 sky_cover_modulate : source_color = vec4(1.0, 1.0, 1.0, 1.0);

void sky() {
	float v_angle = clamp(EYEDIR.y, -1.0, 1.0);
	vec3 sky = mix(sky_top_color.rgb, sky_horizon_color.rgb, clamp(pow(1.0 - v_angle, inv_sky_curve), 0.0, 1.0));

	if (LIGHT0_ENABLED) {
		float sun_angle = dot(LIGHT0_DIRECTION, EYEDIR);
		float sun_size = cos(LIGHT0_SIZE);
		if (sun_angle > sun_size) {
			sky = LIGHT0_COLOR * LIGHT0_ENERGY;
		}
		else if (sun_angle > sun_angle_max) {
			float c2 = (sun_size - sun_angle) / (sun_size - sun_angle_max);
			sky = mix(sky, LIGHT0_COLOR * LIGHT0_ENERGY, clamp(pow(1.0 - c2, inv_sun_curve), 0.0, 1.0));
		}
	}

	if (LIGHT1_ENABLED) {
		float sun_angle = dot(LIGHT1_DIRECTION, EYEDIR);
		float sun_size = cos(LIGHT1_SIZE);
		if (sun_angle > sun_size) {
			sky = LIGHT1_COLOR * LIGHT1_ENERGY;
		}
		else if (sun_angle > sun_angle_max) {
			float c2 = (sun_size - sun_angle) / (sun_size - sun_angle_max);
			sky = mix(sky, LIGHT1_COLOR * LIGHT1_ENERGY, clamp(pow(1.0 - c2, inv_sun_curve), 0.0, 1.0));
		}
	}

	if (LIGHT2_ENABLED) {
		float sun_angle = dot(LIGHT2_DIRECTION, EYEDIR);
		float sun_size = cos(LIGHT2_SIZE);
		if (sun_angle > sun_size) {
			sky = LIGHT2_COLOR * LIGHT2_ENERGY;
		}
		else if (sun_angle > sun_angle_max) {
			float c2 = (sun_size - sun_angle) / (sun_size - sun_angle_max);
			sky = mix(sky, LIGHT2_COLOR * LIGHT2_ENERGY, clamp(pow(1.0 - c2, inv_sun_curve), 0.0, 1.0));
		}
	}

	if (LIGHT3_ENABLED) {
		float sun_angle = dot(LIGHT3_DIRECTION, EYEDIR);
		float sun_size = cos(LIGHT3_SIZE);
		if (sun_angle > sun_size) {
			sky = LIGHT3_COLOR * LIGHT3_ENERGY;
		}
		else if (sun_angle > sun_angle_max) {
			float c2 = (sun_size - sun_angle) / (sun_size - sun_angle_max);
			sky = mix(sky, LIGHT3_COLOR * LIGHT3_ENERGY, clamp(pow(1.0 - c2, inv_sun_curve), 0.0, 1.0));
		}
	}

	%s
	%s
	vec3 ground = mix(ground_bottom_color.rgb, ground_horizon_color.rgb, clamp(pow(1.0 + v_angle, inv_ground_curve), 0.0, 1.0));

	COLOR = mix(ground, sky, step(0.0, EYEDIR.y)) * exposure;
}
)",
				p_use_debanding ? "render_mode use_debanding;" : "",
				p_use_sky_cover ? "vec4 sky_cover_texture = texture(sky_cover, SKY_COORDS);" : "",
				p_use_sky_cover ? "sky += (sky_cover_texture.rgb * sky_cover_modulate.rgb) * "
								  "sky_cover_texture.a * sky_cover_modulate.a;"
								: ""));
	}
}

void Material::_update_panorama_shader(bool p_filter)
{
	if (!Renderer::data) {
		return;
	}
	MutexLock shader_lock(sky_shader_mutex);
	int index = int(p_filter);
	if (panorama_shader_cache[index].is_null()) {
		panorama_shader_cache[index] = Renderer::shader_create();

		Renderer::shader_set_code(
			panorama_shader_cache[index], vformat(R"(
// NOTE: Shader automatically converted from )" VLTR_VERSION_NAME " " VLTR_VERSION_FULL_CONFIG
												  R"('s SkyMaterial (Panorama).

shader_type sky;

uniform sampler2D source_panorama : %s, source_color, hint_default_black;
uniform float exposure : hint_range(0, 128) = 1.0;

void sky() {
	COLOR = texture(source_panorama, SKY_COORDS).rgb * exposure;
}
)",
											  p_filter ? "filter_linear" : "filter_nearest"));
	}
}

void Material::_update_physical_shader(bool p_use_debanding, bool p_use_night_sky)
{
	if (!Renderer::data) {
		return;
	}
	MutexLock shader_lock(sky_shader_mutex);
	int index = int(p_use_debanding) + int(p_use_night_sky) * 2;
	if (physical_shader_cache[index].is_null()) {
		physical_shader_cache[index] = Renderer::shader_create();

		Renderer::shader_set_code(physical_shader_cache[index],
			vformat(R"(
// NOTE: Shader automatically converted from )" VLTR_VERSION_NAME " " VLTR_VERSION_FULL_CONFIG
					R"('s SkyMaterial (Physical).

shader_type sky;
%s

uniform float rayleigh : hint_range(0, 64) = 2.0;
uniform vec4 rayleigh_color : source_color = vec4(0.3, 0.405, 0.6, 1.0);
uniform float mie : hint_range(0, 1) = 0.005;
uniform float mie_eccentricity : hint_range(-1, 1) = 0.8;
uniform vec4 mie_color : source_color = vec4(0.69, 0.729, 0.812, 1.0);

uniform float turbidity : hint_range(0, 1000) = 10.0;
uniform float sun_disk_scale : hint_range(0, 360) = 1.0;
uniform vec4 ground_color : source_color = vec4(0.1, 0.07, 0.034, 1.0);
uniform float exposure : hint_range(0, 128) = 1.0;

uniform sampler2D night_sky : filter_linear, source_color, hint_default_black;

const vec3 UP = vec3( 0.0, 1.0, 0.0 );

// Optical length at zenith for molecules.
const float rayleigh_zenith_size = 8.4e3;
const float mie_zenith_size = 1.25e3;

float henyey_greenstein(float cos_theta, float g) {
	const float k = 0.0795774715459;
	return k * (1.0 - g * g) / (pow(1.0 + g * g - 2.0 * g * cos_theta, 1.5));
}

void sky() {
	if (LIGHT0_ENABLED) {
		float zenith_angle = clamp( dot(UP, normalize(LIGHT0_DIRECTION)), -1.0, 1.0 );
		float sun_energy = max(0.0, 0.757 * zenith_angle) * LIGHT0_ENERGY;
		float sun_fade = 1.0 - clamp(1.0 - exp(LIGHT0_DIRECTION.y), 0.0, 1.0);

		// Rayleigh coefficients.
		float rayleigh_coefficient = rayleigh - ( 1.0 * ( 1.0 - sun_fade ) );
		vec3 rayleigh_beta = rayleigh_coefficient * rayleigh_color.rgb * 0.0001;
		// mie coefficients from Preetham
		vec3 mie_beta = turbidity * mie * mie_color.rgb * 0.000434;

		// Optical length.
		float zenith = max(0.0, dot(UP, EYEDIR));
		float optical_mass = 1.0 / (zenith + 0.15 * pow(3.885 + 54.5 * zenith, -1.253));
		float rayleigh_scatter = rayleigh_zenith_size * optical_mass;
		float mie_scatter = mie_zenith_size * optical_mass;

		// Light extinction based on thickness of atmosphere.
		vec3 extinction = exp(-(rayleigh_beta * rayleigh_scatter + mie_beta * mie_scatter));

		// In scattering.
		float cos_theta = dot(EYEDIR, normalize(LIGHT0_DIRECTION));

		float rayleigh_phase = (3.0 / (16.0 * PI)) * (1.0 + pow(cos_theta * 0.5 + 0.5, 2.0));
		vec3 betaRTheta = rayleigh_beta * rayleigh_phase;

		float mie_phase = henyey_greenstein(cos_theta, mie_eccentricity);
		vec3 betaMTheta = mie_beta * mie_phase;

		vec3 Lin = pow(sun_energy * ((betaRTheta + betaMTheta) / (rayleigh_beta + mie_beta)) * (1.0 - extinction), vec3(1.5));
		// Hack from https://github.com/mrdoob/three.js/blob/master/examples/jsm/objects/Sky.js
		Lin *= mix(vec3(1.0), pow(sun_energy * ((betaRTheta + betaMTheta) / (rayleigh_beta + mie_beta)) * extinction, vec3(0.5)), clamp(pow(1.0 - zenith_angle, 5.0), 0.0, 1.0));

		// Hack in the ground color.
		Lin  *= mix(ground_color.rgb, vec3(1.0), smoothstep(-0.1, 0.1, dot(UP, EYEDIR)));

		// Solar disk and out-scattering.
		float sunAngularDiameterCos = cos(LIGHT0_SIZE * sun_disk_scale);
		float sunAngularDiameterCos2 = cos(LIGHT0_SIZE * sun_disk_scale * 0.5);
		float sundisk = smoothstep(sunAngularDiameterCos, sunAngularDiameterCos2, cos_theta);
		vec3 L0 = (sun_energy * extinction) * sundisk * LIGHT0_COLOR;
		%s

		vec3 color = Lin + L0;
		COLOR = pow(color, vec3(1.0 / (1.2 + (1.2 * sun_fade))));
		COLOR *= exposure;
	}
	else {
		// There is no sun, so display night_sky and nothing else.
		%s
		COLOR *= exposure;
	}
}
)",
				p_use_debanding ? "render_mode use_debanding;" : "",
				p_use_night_sky ? "L0 += texture(night_sky, SKY_COORDS).xyz * extinction;" : "",
				p_use_night_sky ? "COLOR = texture(night_sky, SKY_COORDS).xyz;" : ""));
	}
}

void Material::_update_fog_shader()
{
	if (!Renderer::data) {
		return;
	}
	MutexLock shader_lock(sky_shader_mutex);
	if (fog_shader.is_null()) {
		fog_shader = Renderer::shader_create();

		Renderer::shader_set_code(fog_shader, R"(
// NOTE: Shader automatically converted from )" VLTR_VERSION_NAME " " VLTR_VERSION_FULL_CONFIG
											  R"('s SkyMaterial (Fog).

shader_type fog;

uniform float density : hint_range(0, 1, 0.0001) = 1.0;
uniform vec4 albedo : source_color = vec4(1.0);
uniform vec4 emission : source_color = vec4(0, 0, 0, 1);
uniform float height_falloff = 0.0;
uniform float edge_fade = 0.1;
uniform sampler3D density_texture: hint_default_white;

void fog() {
    DENSITY = density * clamp(exp2(-height_falloff * (WORLD_POSITION.y - OBJECT_POSITION.y)), 0.0, 1.0);
    DENSITY *= texture(density_texture, UVW).r;
    DENSITY *= pow(clamp(-2.0 * SDF / min(min(SIZE.x, SIZE.y), SIZE.z), 0.0, 1.0), edge_fade);
    ALBEDO = albedo.rgb;
    EMISSION = emission.rgb;
}
)");
	}
}

void Material::_init_sky_state(Mode p_mode)
{
	sky_state = memnew(SkyState);
	sky_state->mode = p_mode;
	if (Renderer::data) {
		_set_material(Renderer::material_create());
	}

	set_sky_top_color(Color(0.385, 0.454, 0.55));
	set_sky_horizon_color(Color(0.6463, 0.6558, 0.6708));
	set_sky_curve(0.15f);
	set_sky_energy_multiplier(1.0f);
	set_sky_cover_modulate(Color(1, 1, 1));

	set_ground_bottom_color(Color(0.2, 0.169, 0.133));
	set_ground_horizon_color(Color(0.6463, 0.6558, 0.6708));
	set_ground_curve(0.02f);
	set_ground_energy_multiplier(1.0f);

	set_sun_angle_max(30.0f);
	set_sun_curve(0.15f);

	set_rayleigh_coefficient(2.0f);
	set_rayleigh_color(Color(0.3, 0.405, 0.6));
	set_mie_coefficient(0.005f);
	set_mie_eccentricity(0.8f);
	set_mie_color(Color(0.69, 0.729, 0.812));
	set_turbidity(10.0f);
	set_sun_disk_scale(1.0f);
	set_ground_color(Color(0.1, 0.07, 0.034));

	set_density(1.0f);
	set_albedo(Color(1, 1, 1, 1));
	set_emission(Color(0, 0, 0, 1));
	set_height_falloff(0.0f);
	set_edge_fade(0.1f);

	set_energy_multiplier(1.0f);
	if (sky_state->mode == MODE_PROCEDURAL || sky_state->mode == MODE_PHYSICAL) {
		set_use_debanding(true);
	}
}

void Material::_free_sky_state()
{
	if (!sky_state) {
		return;
	}
	if (Renderer::data && sky_state->mode == MODE_FOG && _get_material().is_valid()) {
		Renderer::material_set_shader(_get_material(), RID());
	}
	memdelete(sky_state);
	sky_state = nullptr;
}

// ---------------------------------------------------------------------------
// PhysicsMaterial
// ---------------------------------------------------------------------------

#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)

void PhysicsMaterial::set_friction(real_t p_val)
{
	friction = p_val;
	emit_changed();
}

void PhysicsMaterial::set_rough(bool p_val)
{
	rough = p_val;
	emit_changed();
}

void PhysicsMaterial::set_bounce(real_t p_val)
{
	bounce = p_val;
	emit_changed();
}

void PhysicsMaterial::set_absorbent(bool p_val)
{
	absorbent = p_val;
	emit_changed();
}
#endif // !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)

// ---------------------------------------------------------------------------
// Shader
// ---------------------------------------------------------------------------

#ifdef TOOLS_ENABLED
#ifdef MODULE_REGEX_ENABLED
#endif
#endif

Shader::Mode Shader::get_mode() const { return mode; }

void Shader::_check_shader_rid() const
{
	MutexLock lock(shader_rid_mutex);
	if (shader_rid.is_null() && !preprocessed_code.is_empty()) {
		shader_rid = Renderer::shader_create_from_code(
			preprocessed_code, get_path());
		preprocessed_code = String();
	}
}

void Shader::_dependency_changed()
{
	// Preprocess and compile the code again because a dependency has changed. It also calls
	// emit_changed() for us.
	_recompile();
}

void Shader::_recompile() { set_code(get_code()); }

void Shader::set_path(const String& p_path, bool p_take_over)
{
	Resource::set_path(p_path, p_take_over);

	if (shader_rid.is_valid()) {
		Renderer::shader_set_path_hint(shader_rid, p_path);
	}
}

void Shader::set_include_path(const String& p_path)
{
	// Used only if the shader does not have a resource path set,
	// for example during loading stage or when created by code.
	include_path = p_path;
}

void Shader::set_code(const String& p_code)
{
	code = p_code;
	preprocessed_code = p_code;
	if (shader_rid.is_valid() && Renderer::data) {
		Renderer::shader_set_code(shader_rid, p_code);
		preprocessed_code = String();
	}
	emit_changed();
}

String Shader::get_code() const
{
	_update_shader();
	return code;
}

RID Shader::get_rid() const
{
	_update_shader();
	_check_shader_rid();

	return shader_rid;
}

void Shader::set_default_texture_parameter(
	const String& p_name, const Ref<Texture>& p_texture, int p_index)
{
	_check_shader_rid();

	if (p_texture.is_valid()) {
		if (!default_textures.has(p_name)) {
			default_textures[p_name] = HashMap<int, Ref<Texture>>();
		}
		default_textures[p_name][p_index] = p_texture;
		Renderer::shader_set_default_texture_parameter(
			shader_rid, p_name, p_texture->get_rid(), p_index);
	}
	else {
		if (default_textures.has(p_name) && default_textures[p_name].has(p_index)) {
			default_textures[p_name].erase(p_index);

			if (default_textures[p_name].is_empty()) {
				default_textures.erase(p_name);
			}
		}
		Renderer::shader_set_default_texture_parameter(
			shader_rid, p_name, RID(), p_index);
	}

	emit_changed();
}

Ref<Texture> Shader::get_default_texture_parameter(const String& p_name, int p_index) const
{
	if (default_textures.has(p_name) && default_textures[p_name].has(p_index)) {
		return default_textures[p_name][p_index];
	}
	return Ref<Texture>();
}

void Shader::get_default_texture_parameter_list(List<String>* r_textures) const
{
	for (const KeyValue<String, HashMap<int, Ref<Texture>>>& E : default_textures) {
		r_textures->push_back(E.key);
	}
}

bool Shader::is_text_shader() const { return true; }

void Shader::_update_shader() const
{
	// Base implementation does nothing.
}

Shader::Shader()
{
	// Shader RID will be empty until it is required.
}

Shader::~Shader()
{
	if (shader_rid.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(shader_rid);
	}
}

#ifndef DISABLE_DEPRECATED
void Shader::_set_default_texture_parameter_bind_compat_95126(
	const String& p_name, const Ref<Texture2D>& p_texture, int p_index)
{
	set_default_texture_parameter(p_name, p_texture, p_index);
}

Ref<Texture2D> Shader::_get_default_texture_parameter_bind_compat_95126(
	const String& p_name, int p_index) const
{
	return get_default_texture_parameter(p_name, p_index);
}

void Shader::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

// ---------------------------------------------------------------------------
// ShaderInclude
// ---------------------------------------------------------------------------

void ShaderInclude::_dependency_changed() { emit_changed(); }

String ShaderInclude::get_code() const { return code; }

void ShaderInclude::set_include_path(const String& p_path) { include_path = p_path; }

void set_code(const String& p_text) {}

void ShaderInclude::set_code(const String& p_code) {}

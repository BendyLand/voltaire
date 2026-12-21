/**************************************************************************/
/*  xr_camera_servers.hh                                                  */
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

#include "servers/resources_visual.hh"
#include "servers/rendering/rendering_server_types.hh"

#ifndef VOLTAIRE_GAME_MODULE
#ifdef VULKAN_ENABLED
#ifdef USE_VOLK
#pragma push_macro("Window")
#define Window VkX11Window
#include <volk.h>
#pragma pop_macro("Window")
#else
#include <vulkan/vulkan.h>
#ifdef VK_USE_PLATFORM_XLIB_KHR
#undef CursorShape
#endif
#endif

namespace VulkanHooks
{
inline bool _is_bound = false;

inline bool _default_create_vulkan_instance(
	const VkInstanceCreateInfo* p_vulkan_create_info, VkInstance* r_instance)
{
	(void)p_vulkan_create_info;
	(void)r_instance;
	return false;
}
inline bool _default_get_physical_device(VkPhysicalDevice* r_device)
{
	(void)r_device;
	return false;
}
inline bool _default_create_vulkan_device(
	const VkDeviceCreateInfo* p_device_create_info, VkDevice* r_device)
{
	(void)p_device_create_info;
	(void)r_device;
	return false;
}
inline void _default_set_direct_queue_family_and_index(
	uint32_t p_queue_family_index, uint32_t p_queue_index)
{
	(void)p_queue_family_index;
	(void)p_queue_index;
}
inline bool _default_use_fragment_density_offsets() { return false; }
inline void _default_get_fragment_density_offsets(
	LocalVector<VkOffset2D>& r_offsets, const Vector2i& p_granularity)
{
	(void)r_offsets;
	(void)p_granularity;
}
inline bool _default_use_subsampled_images() { return false; }

inline bool is_bound() { return _is_bound; }

inline bool (*create_vulkan_instance)(
	const VkInstanceCreateInfo* p_vulkan_create_info, VkInstance* r_instance) = &_default_create_vulkan_instance;
inline bool (*get_physical_device)(VkPhysicalDevice* r_device) = &_default_get_physical_device;
inline bool (*create_vulkan_device)(
	const VkDeviceCreateInfo* p_device_create_info, VkDevice* r_device) = &_default_create_vulkan_device;
inline void (*set_direct_queue_family_and_index)(
	uint32_t p_queue_family_index, uint32_t p_queue_index) = &_default_set_direct_queue_family_and_index;
inline bool (*use_fragment_density_offsets)() = &_default_use_fragment_density_offsets;
inline void (*get_fragment_density_offsets)(
	LocalVector<VkOffset2D>& r_offsets, const Vector2i& p_granularity) = &_default_get_fragment_density_offsets;
inline bool (*use_subsampled_images)() = &_default_use_subsampled_images;

inline void bind(
	bool (*p_create_inst)(const VkInstanceCreateInfo*, VkInstance*),
	bool (*p_get_phys)(VkPhysicalDevice*),
	bool (*p_create_dev)(const VkDeviceCreateInfo*, VkDevice*),
	void (*p_set_queue)(uint32_t, uint32_t),
	bool (*p_use_fdm)(),
	void (*p_get_fdm)(LocalVector<VkOffset2D>&, const Vector2i&),
	bool (*p_use_subsampled)())
{
	create_vulkan_instance = p_create_inst;
	get_physical_device = p_get_phys;
	create_vulkan_device = p_create_dev;
	set_direct_queue_family_and_index = p_set_queue;
	use_fragment_density_offsets = p_use_fdm;
	get_fragment_density_offsets = p_get_fdm;
	use_subsampled_images = p_use_subsampled;
	_is_bound = true;
}

inline void reset()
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
} // namespace VulkanHooks
#endif // VULKAN_ENABLED

#include "thirdparty/openxr/include/openxr/openxr.h"
#endif

using StandardMaterial3D = Material;
using ArrayMesh = Mesh;



class XRInterface;
class XRTracker;

namespace XRServer
{
	inline Mutex _thread_safe_;
	enum XRMode
	{
		XRMODE_DEFAULT, /* Default behavior, means we check project settings */
		XRMODE_OFF,		/* Ignore project settings, disable OpenXR, disable shaders */
		XRMODE_ON, /* Ignore project settings, enable OpenXR, enable shaders, run editor in VR (if
					  applicable) */
	};

	enum TrackerType
	{
		TRACKER_HEAD = 0x01, /* tracks the position of the players head (or in case of handheld AR,
								location of the phone) */
		TRACKER_CONTROLLER = 0x02,	/* tracks a controller */
		TRACKER_BASESTATION = 0x04, /* tracks location of a base station */
		TRACKER_ANCHOR =
			0x08,			 /* tracks an anchor point, used in AR to track a real live location */
		TRACKER_HAND = 0x10, /* tracks a hand */
		TRACKER_BODY = 0x20, /* tracks a body */
		TRACKER_FACE = 0x40, /* tracks a face */
		TRACKER_UNKNOWN = 0x80, /* unknown tracker */

		TRACKER_ANY_KNOWN = 0x7f, /* all except unknown */
		TRACKER_ANY = 0xff		  /* used by get_connected_trackers to return all types */
	};

	enum RotationMode
	{
		RESET_FULL_ROTATION = 0, /* we reset the full rotation, regardless of how the HMD is
									oriented, we're looking dead ahead */
		RESET_BUT_KEEP_TILT = 1, /* reset rotation but keep tilt. */
		DONT_RESET_ROTATION = 2, /* don't reset the rotation, we will only center on position */
	};
	inline XRMode xr_mode = XRMODE_DEFAULT;

	// As we may be updating our main state for our next frame while we're still rendering our
	// previous frame, we need to keep copies around.
	using Data = FlatTuple<double, bool, double, Transform3D, Transform3D>;
	inline Data make_data() { return Data(1.0, false, 1.0, Transform3D(), Transform3D()); }

	inline Data* data = nullptr;

	void _set_render_world_scale(double p_world_scale);
	void _set_render_world_origin(const Transform3D& p_world_origin);
	void _set_render_reference_frame(const Transform3D& p_reference_frame);

	void set_render_world_scale(double p_world_scale);
	void set_render_world_origin(const Transform3D& p_world_origin);
	void set_render_reference_frame(const Transform3D& p_reference_frame);


	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	XRMode get_xr_mode();
	void set_xr_mode(XRMode p_mode);

	double get_world_scale();
	void set_world_scale(double p_world_scale);

	Transform3D get_world_origin();
	void set_world_origin(const Transform3D& p_world_origin);

	Transform3D get_reference_frame();
	void clear_reference_frame();
	void center_on_hmd(RotationMode p_rotation_mode, bool p_keep_height);

	Transform3D get_hmd_transform();

	void set_camera_locked_to_origin(bool p_enable);

	inline bool is_camera_locked_to_origin()
	{
		return data ? tuple_get<1>(*data) : false;
	}

	void add_interface(const Ref<XRInterface>& p_interface);
	void remove_interface(const Ref<XRInterface>& p_interface);
	int get_interface_count();
	Ref<XRInterface> get_interface(int p_index);
	Ref<XRInterface> find_interface(const String& p_name);

	Ref<XRInterface> get_primary_interface();
	void set_primary_interface(const Ref<XRInterface>& p_primary_interface);

	void add_tracker(const Ref<XRTracker>& p_tracker);
	void remove_tracker(const Ref<XRTracker>& p_tracker);
	Ref<XRTracker> get_tracker(const String& p_name);

	PackedStringArray get_suggested_tracker_names();
	PackedStringArray get_suggested_pose_names(const String& p_tracker_name);

	void _process();
	void pre_render();
	void end_frame();
} // namespace XRServer

#define XR XRServer


class XRPose final
{
	VOLTAIRE_REFCOUNT_BODY(XRPose)

public:
	// TrackingConfidence gives an indication of how reliable our transform data is.
	enum TrackingConfidence
	{
		XR_TRACKING_CONFIDENCE_NONE, // No tracking information is available for this pose.
		XR_TRACKING_CONFIDENCE_LOW,	 // Tracking information may be inaccurate or estimated.
		XR_TRACKING_CONFIDENCE_HIGH	 // Tracking information is deemed accurate and up to date.
	};

private:
	bool has_tracking_data = false;
	String name;
	Transform3D transform;
	Vector3 linear_velocity;
	Vector3 angular_velocity;
	TrackingConfidence tracking_confidence = XR_TRACKING_CONFIDENCE_NONE;

public:
	void set_has_tracking_data(const bool p_has_tracking_data);
	bool get_has_tracking_data() const;

	void set_name(const String& p_name);
	String get_name() const;

	void set_transform(const Transform3D p_transform);
	Transform3D get_transform() const;
	Transform3D get_adjusted_transform() const;

	void set_linear_velocity(const Vector3 p_velocity);
	Vector3 get_linear_velocity() const;

	void set_angular_velocity(const Vector3 p_velocity);
	Vector3 get_angular_velocity() const;

	void set_tracking_confidence(const TrackingConfidence p_tracking_confidence);
	TrackingConfidence get_tracking_confidence() const;
};

/**
	Unified XR tracker representing positional, controller, body, hand, and face trackers,
	discriminated by XRServer::TrackerType.
*/

class XRTracker final
{
	VOLTAIRE_REFCOUNT_BODY(XRTracker)

private:
	_THREAD_SAFE_CLASS_

public:
	enum TrackerHand
	{
		TRACKER_HAND_UNKNOWN, /* unknown or not applicable */
		TRACKER_HAND_LEFT,	  /* controller/hand is the left hand */
		TRACKER_HAND_RIGHT,	  /* controller/hand is the right hand */
		TRACKER_HAND_MAX
	};

	enum BodyFlags
	{
		BODY_FLAG_UPPER_BODY_SUPPORTED = 1,
		BODY_FLAG_LOWER_BODY_SUPPORTED = 2,
		BODY_FLAG_HANDS_SUPPORTED = 4,
	};

	enum Joint
	{
		JOINT_ROOT,

		// Upper Body Joints
		JOINT_HIPS,
		JOINT_SPINE,
		JOINT_CHEST,
		JOINT_UPPER_CHEST,
		JOINT_NECK,
		JOINT_HEAD,
		JOINT_HEAD_TIP,
		JOINT_LEFT_SHOULDER,
		JOINT_LEFT_UPPER_ARM,
		JOINT_LEFT_LOWER_ARM,
		JOINT_RIGHT_SHOULDER,
		JOINT_RIGHT_UPPER_ARM,
		JOINT_RIGHT_LOWER_ARM,

		// Lower Body Joints
		JOINT_LEFT_UPPER_LEG,
		JOINT_LEFT_LOWER_LEG,
		JOINT_LEFT_FOOT,
		JOINT_LEFT_TOES,
		JOINT_RIGHT_UPPER_LEG,
		JOINT_RIGHT_LOWER_LEG,
		JOINT_RIGHT_FOOT,
		JOINT_RIGHT_TOES,

		// Left Hand Joints
		JOINT_LEFT_HAND,
		JOINT_LEFT_PALM,
		JOINT_LEFT_WRIST,
		JOINT_LEFT_THUMB_METACARPAL,
		JOINT_LEFT_THUMB_PHALANX_PROXIMAL,
		JOINT_LEFT_THUMB_PHALANX_DISTAL,
		JOINT_LEFT_THUMB_TIP,
		JOINT_LEFT_INDEX_FINGER_METACARPAL,
		JOINT_LEFT_INDEX_FINGER_PHALANX_PROXIMAL,
		JOINT_LEFT_INDEX_FINGER_PHALANX_INTERMEDIATE,
		JOINT_LEFT_INDEX_FINGER_PHALANX_DISTAL,
		JOINT_LEFT_INDEX_FINGER_TIP,
		JOINT_LEFT_MIDDLE_FINGER_METACARPAL,
		JOINT_LEFT_MIDDLE_FINGER_PHALANX_PROXIMAL,
		JOINT_LEFT_MIDDLE_FINGER_PHALANX_INTERMEDIATE,
		JOINT_LEFT_MIDDLE_FINGER_PHALANX_DISTAL,
		JOINT_LEFT_MIDDLE_FINGER_TIP,
		JOINT_LEFT_RING_FINGER_METACARPAL,
		JOINT_LEFT_RING_FINGER_PHALANX_PROXIMAL,
		JOINT_LEFT_RING_FINGER_PHALANX_INTERMEDIATE,
		JOINT_LEFT_RING_FINGER_PHALANX_DISTAL,
		JOINT_LEFT_RING_FINGER_TIP,
		JOINT_LEFT_PINKY_FINGER_METACARPAL,
		JOINT_LEFT_PINKY_FINGER_PHALANX_PROXIMAL,
		JOINT_LEFT_PINKY_FINGER_PHALANX_INTERMEDIATE,
		JOINT_LEFT_PINKY_FINGER_PHALANX_DISTAL,
		JOINT_LEFT_PINKY_FINGER_TIP,

		// Right Hand Joints
		JOINT_RIGHT_HAND,
		JOINT_RIGHT_PALM,
		JOINT_RIGHT_WRIST,
		JOINT_RIGHT_THUMB_METACARPAL,
		JOINT_RIGHT_THUMB_PHALANX_PROXIMAL,
		JOINT_RIGHT_THUMB_PHALANX_DISTAL,
		JOINT_RIGHT_THUMB_TIP,
		JOINT_RIGHT_INDEX_FINGER_METACARPAL,
		JOINT_RIGHT_INDEX_FINGER_PHALANX_PROXIMAL,
		JOINT_RIGHT_INDEX_FINGER_PHALANX_INTERMEDIATE,
		JOINT_RIGHT_INDEX_FINGER_PHALANX_DISTAL,
		JOINT_RIGHT_INDEX_FINGER_TIP,
		JOINT_RIGHT_MIDDLE_FINGER_METACARPAL,
		JOINT_RIGHT_MIDDLE_FINGER_PHALANX_PROXIMAL,
		JOINT_RIGHT_MIDDLE_FINGER_PHALANX_INTERMEDIATE,
		JOINT_RIGHT_MIDDLE_FINGER_PHALANX_DISTAL,
		JOINT_RIGHT_MIDDLE_FINGER_TIP,
		JOINT_RIGHT_RING_FINGER_METACARPAL,
		JOINT_RIGHT_RING_FINGER_PHALANX_PROXIMAL,
		JOINT_RIGHT_RING_FINGER_PHALANX_INTERMEDIATE,
		JOINT_RIGHT_RING_FINGER_PHALANX_DISTAL,
		JOINT_RIGHT_RING_FINGER_TIP,
		JOINT_RIGHT_PINKY_FINGER_METACARPAL,
		JOINT_RIGHT_PINKY_FINGER_PHALANX_PROXIMAL,
		JOINT_RIGHT_PINKY_FINGER_PHALANX_INTERMEDIATE,
		JOINT_RIGHT_PINKY_FINGER_PHALANX_DISTAL,
		JOINT_RIGHT_PINKY_FINGER_TIP,

		// Extra joints that aren't part of the Godot humanoid skeleton, but are commonly used in
		// some VR avatars.
		JOINT_LOWER_CHEST,
		JOINT_LEFT_SCAPULA,
		JOINT_LEFT_WRIST_TWIST,
		JOINT_RIGHT_SCAPULA,
		JOINT_RIGHT_WRIST_TWIST,
		JOINT_LEFT_FOOT_TWIST,
		JOINT_LEFT_HEEL,
		JOINT_LEFT_MIDDLE_FOOT,
		JOINT_RIGHT_FOOT_TWIST,
		JOINT_RIGHT_HEEL,
		JOINT_RIGHT_MIDDLE_FOOT,

		JOINT_MAX,
	};

	enum JointFlags
	{
		JOINT_FLAG_ORIENTATION_VALID = 1,
		JOINT_FLAG_ORIENTATION_TRACKED = 2,
		JOINT_FLAG_POSITION_VALID = 4,
		JOINT_FLAG_POSITION_TRACKED = 8,
	};

	enum HandTrackingSource
	{
		HAND_TRACKING_SOURCE_UNKNOWN,
		HAND_TRACKING_SOURCE_UNOBSTRUCTED,
		HAND_TRACKING_SOURCE_CONTROLLER,
		HAND_TRACKING_SOURCE_NOT_TRACKED,
		HAND_TRACKING_SOURCE_MAX
	};

	enum HandJoint
	{
		HAND_JOINT_PALM,
		HAND_JOINT_WRIST,
		HAND_JOINT_THUMB_METACARPAL,
		HAND_JOINT_THUMB_PHALANX_PROXIMAL,
		HAND_JOINT_THUMB_PHALANX_DISTAL,
		HAND_JOINT_THUMB_TIP,
		HAND_JOINT_INDEX_FINGER_METACARPAL,
		HAND_JOINT_INDEX_FINGER_PHALANX_PROXIMAL,
		HAND_JOINT_INDEX_FINGER_PHALANX_INTERMEDIATE,
		HAND_JOINT_INDEX_FINGER_PHALANX_DISTAL,
		HAND_JOINT_INDEX_FINGER_TIP,
		HAND_JOINT_MIDDLE_FINGER_METACARPAL,
		HAND_JOINT_MIDDLE_FINGER_PHALANX_PROXIMAL,
		HAND_JOINT_MIDDLE_FINGER_PHALANX_INTERMEDIATE,
		HAND_JOINT_MIDDLE_FINGER_PHALANX_DISTAL,
		HAND_JOINT_MIDDLE_FINGER_TIP,
		HAND_JOINT_RING_FINGER_METACARPAL,
		HAND_JOINT_RING_FINGER_PHALANX_PROXIMAL,
		HAND_JOINT_RING_FINGER_PHALANX_INTERMEDIATE,
		HAND_JOINT_RING_FINGER_PHALANX_DISTAL,
		HAND_JOINT_RING_FINGER_TIP,
		HAND_JOINT_PINKY_FINGER_METACARPAL,
		HAND_JOINT_PINKY_FINGER_PHALANX_PROXIMAL,
		HAND_JOINT_PINKY_FINGER_PHALANX_INTERMEDIATE,
		HAND_JOINT_PINKY_FINGER_PHALANX_DISTAL,
		HAND_JOINT_PINKY_FINGER_TIP,
		HAND_JOINT_MAX,
	};

	enum HandJointFlags
	{
		HAND_JOINT_FLAG_ORIENTATION_VALID = 1,
		HAND_JOINT_FLAG_ORIENTATION_TRACKED = 2,
		HAND_JOINT_FLAG_POSITION_VALID = 4,
		HAND_JOINT_FLAG_POSITION_TRACKED = 8,
		HAND_JOINT_FLAG_LINEAR_VELOCITY_VALID = 16,
		HAND_JOINT_FLAG_ANGULAR_VELOCITY_VALID = 32,
	};

	enum BlendShapeEntry
	{
		// Base Shapes
		FT_EYE_LOOK_OUT_RIGHT,		 // Right eye looks outwards.
		FT_EYE_LOOK_IN_RIGHT,		 // Right eye looks inwards.
		FT_EYE_LOOK_UP_RIGHT,		 // Right eye looks upwards.
		FT_EYE_LOOK_DOWN_RIGHT,		 // Right eye looks downwards.
		FT_EYE_LOOK_OUT_LEFT,		 // Left eye looks outwards.
		FT_EYE_LOOK_IN_LEFT,		 // Left eye looks inwards.
		FT_EYE_LOOK_UP_LEFT,		 // Left eye looks upwards.
		FT_EYE_LOOK_DOWN_LEFT,		 // Left eye looks downwards.
		FT_EYE_CLOSED_RIGHT,		 // Closes the right eyelid.
		FT_EYE_CLOSED_LEFT,			 // Closes the left eyelid.
		FT_EYE_SQUINT_RIGHT,		 // Squeezes the right eye socket muscles.
		FT_EYE_SQUINT_LEFT,			 // Squeezes the left eye socket muscles.
		FT_EYE_WIDE_RIGHT,			 // Right eyelid widens beyond relaxed.
		FT_EYE_WIDE_LEFT,			 // Left eyelid widens beyond relaxed.
		FT_EYE_DILATION_RIGHT,		 // Dilates the right eye pupil.
		FT_EYE_DILATION_LEFT,		 // Dilates the left eye pupil.
		FT_EYE_CONSTRICT_RIGHT,		 // Constricts the right eye pupil.
		FT_EYE_CONSTRICT_LEFT,		 // Constricts the left eye pupil.
		FT_BROW_PINCH_RIGHT,		 // Right eyebrow pinches in.
		FT_BROW_PINCH_LEFT,			 // Left eyebrow pinches in.
		FT_BROW_LOWERER_RIGHT,		 // Outer right eyebrow pulls down.
		FT_BROW_LOWERER_LEFT,		 // Outer left eyebrow pulls down.
		FT_BROW_INNER_UP_RIGHT,		 // Inner right eyebrow pulls up.
		FT_BROW_INNER_UP_LEFT,		 // Inner left eyebrow pulls up.
		FT_BROW_OUTER_UP_RIGHT,		 // Outer right eyebrow pulls up.
		FT_BROW_OUTER_UP_LEFT,		 // Outer left eyebrow pulls up.
		FT_NOSE_SNEER_RIGHT,		 // Right side face sneers.
		FT_NOSE_SNEER_LEFT,			 // Left side face sneers.
		FT_NASAL_DILATION_RIGHT,	 // Right side nose canal dilates.
		FT_NASAL_DILATION_LEFT,		 // Left side nose canal dilates.
		FT_NASAL_CONSTRICT_RIGHT,	 // Right side nose canal constricts.
		FT_NASAL_CONSTRICT_LEFT,	 // Left side nose canal constricts.
		FT_CHEEK_SQUINT_RIGHT,		 // Raises the right side cheek.
		FT_CHEEK_SQUINT_LEFT,		 // Raises the left side cheek.
		FT_CHEEK_PUFF_RIGHT,		 // Puffs the right side cheek.
		FT_CHEEK_PUFF_LEFT,			 // Puffs the left side cheek.
		FT_CHEEK_SUCK_RIGHT,		 // Sucks in the right side cheek.
		FT_CHEEK_SUCK_LEFT,			 // Sucks in the left side cheek.
		FT_JAW_OPEN,				 // Opens jawbone.
		FT_MOUTH_CLOSED,			 // Closes the mouth.
		FT_JAW_RIGHT,				 // Pushes jawbone right.
		FT_JAW_LEFT,				 // Pushes jawbone left.
		FT_JAW_FORWARD,				 // Pushes jawbone forward.
		FT_JAW_BACKWARD,			 // Pushes jawbone backward.
		FT_JAW_CLENCH,				 // Flexes jaw muscles.
		FT_JAW_MANDIBLE_RAISE,		 // Raises the jawbone.
		FT_LIP_SUCK_UPPER_RIGHT,	 // Upper right lip part tucks in the mouth.
		FT_LIP_SUCK_UPPER_LEFT,		 // Upper left lip part tucks in the mouth.
		FT_LIP_SUCK_LOWER_RIGHT,	 // Lower right lip part tucks in the mouth.
		FT_LIP_SUCK_LOWER_LEFT,		 // Lower left lip part tucks in the mouth.
		FT_LIP_SUCK_CORNER_RIGHT,	 // Right lip corner folds into the mouth.
		FT_LIP_SUCK_CORNER_LEFT,	 // Left lip corner folds into the mouth.
		FT_LIP_FUNNEL_UPPER_RIGHT,	 // Upper right lip part pushes into a funnel.
		FT_LIP_FUNNEL_UPPER_LEFT,	 // Upper left lip part pushes into a funnel.
		FT_LIP_FUNNEL_LOWER_RIGHT,	 // Lower right lip part pushes into a funnel.
		FT_LIP_FUNNEL_LOWER_LEFT,	 // Lower left lip part pushes into a funnel.
		FT_LIP_PUCKER_UPPER_RIGHT,	 // Upper right lip part pushes outwards.
		FT_LIP_PUCKER_UPPER_LEFT,	 // Upper left lip part pushes outwards.
		FT_LIP_PUCKER_LOWER_RIGHT,	 // Lower right lip part pushes outwards.
		FT_LIP_PUCKER_LOWER_LEFT,	 // Lower left lip part pushes outwards.
		FT_MOUTH_UPPER_UP_RIGHT,	 // Upper right part of the lip pulls up.
		FT_MOUTH_UPPER_UP_LEFT,		 // Upper left part of the lip pulls up.
		FT_MOUTH_LOWER_DOWN_RIGHT,	 // Lower right part of the lip pulls up.
		FT_MOUTH_LOWER_DOWN_LEFT,	 // Lower left part of the lip pulls up.
		FT_MOUTH_UPPER_DEEPEN_RIGHT, // Upper right lip part pushes in the cheek.
		FT_MOUTH_UPPER_DEEPEN_LEFT,	 // Upper left lip part pushes in the cheek.
		FT_MOUTH_UPPER_RIGHT,		 // Moves upper lip right.
		FT_MOUTH_UPPER_LEFT,		 // Moves upper lip left.
		FT_MOUTH_LOWER_RIGHT,		 // Moves lower lip right.
		FT_MOUTH_LOWER_LEFT,		 // Moves lower lip left.
		FT_MOUTH_CORNER_PULL_RIGHT,	 // Right lip corner pulls diagonally up and out.
		FT_MOUTH_CORNER_PULL_LEFT,	 // Left lip corner pulls diagonally up and out.
		FT_MOUTH_CORNER_SLANT_RIGHT, // Right corner lip slants up.
		FT_MOUTH_CORNER_SLANT_LEFT,	 // Left corner lip slants up.
		FT_MOUTH_FROWN_RIGHT,		 // Right corner lip pulls down.
		FT_MOUTH_FROWN_LEFT,		 // Left corner lip pulls down.
		FT_MOUTH_STRETCH_RIGHT,		 // Mouth corner lip pulls out and down.
		FT_MOUTH_STRETCH_LEFT,		 // Mouth corner lip pulls out and down.
		FT_MOUTH_DIMPLE_RIGHT,		 // Right lip corner is pushed backwards.
		FT_MOUTH_DIMPLE_LEFT,		 // Left lip corner is pushed backwards.
		FT_MOUTH_RAISER_UPPER,		 // Raises and slightly pushes out the upper mouth.
		FT_MOUTH_RAISER_LOWER,		 // Raises and slightly pushes out the lower mouth.
		FT_MOUTH_PRESS_RIGHT,		 // Right side lips press and flatten together vertically.
		FT_MOUTH_PRESS_LEFT,		 // Left side lips press and flatten together vertically.
		FT_MOUTH_TIGHTENER_RIGHT,	 // Right side lips squeeze together horizontally.
		FT_MOUTH_TIGHTENER_LEFT,	 // Left side lips squeeze together horizontally.
		FT_TONGUE_OUT,				 // Tongue visibly sticks out of the mouth.
		FT_TONGUE_UP,				 // Tongue points upwards.
		FT_TONGUE_DOWN,				 // Tongue points downwards.
		FT_TONGUE_RIGHT,			 // Tongue points right.
		FT_TONGUE_LEFT,				 // Tongue points left.
		FT_TONGUE_ROLL,				 // Sides of the tongue funnel, creating a roll.
		FT_TONGUE_BLEND_DOWN,		 // Tongue arches up then down inside the mouth.
		FT_TONGUE_CURL_UP,			 // Tongue arches down then up inside the mouth.
		FT_TONGUE_SQUISH,			 // Tongue squishes together and thickens.
		FT_TONGUE_FLAT,				 // Tongue flattens and thins out.
		FT_TONGUE_TWIST_RIGHT, // Tongue tip rotates clockwise, with the rest following gradually.
		FT_TONGUE_TWIST_LEFT,  // Tongue tip rotates counter-clockwise, with the rest following
							   // gradually.
		FT_SOFT_PALATE_CLOSE,  // Inner mouth throat closes.
		FT_THROAT_SWALLOW,	   // The Adam's apple visibly swallows.
		FT_NECK_FLEX_RIGHT,	   // Right side neck visibly flexes.
		FT_NECK_FLEX_LEFT,	   // Left side neck visibly flexes.
		// Blended Shapes
		FT_EYE_CLOSED,		  // Closes both eye lids.
		FT_EYE_WIDE,		  // Widens both eye lids.
		FT_EYE_SQUINT,		  // Squints both eye lids.
		FT_EYE_DILATION,	  // Dilates both pupils.
		FT_EYE_CONSTRICT,	  // Constricts both pupils.
		FT_BROW_DOWN_RIGHT,	  // Pulls the right eyebrow down and in.
		FT_BROW_DOWN_LEFT,	  // Pulls the left eyebrow down and in.
		FT_BROW_DOWN,		  // Pulls both eyebrows down and in.
		FT_BROW_UP_RIGHT,	  // Right brow appears worried.
		FT_BROW_UP_LEFT,	  // Left brow appears worried.
		FT_BROW_UP,			  // Both brows appear worried.
		FT_NOSE_SNEER,		  // Entire face sneers.
		FT_NASAL_DILATION,	  // Both nose canals dilate.
		FT_NASAL_CONSTRICT,	  // Both nose canals constrict.
		FT_CHEEK_PUFF,		  // Puffs both cheeks.
		FT_CHEEK_SUCK,		  // Sucks in both cheeks.
		FT_CHEEK_SQUINT,	  // Raises both cheeks.
		FT_LIP_SUCK_UPPER,	  // Tucks in the upper lips.
		FT_LIP_SUCK_LOWER,	  // Tucks in the lower lips.
		FT_LIP_SUCK,		  // Tucks in both lips.
		FT_LIP_FUNNEL_UPPER,  // Funnels in the upper lips.
		FT_LIP_FUNNEL_LOWER,  // Funnels in the lower lips.
		FT_LIP_FUNNEL,		  // Funnels in both lips.
		FT_LIP_PUCKER_UPPER,  // Upper lip part pushes outwards.
		FT_LIP_PUCKER_LOWER,  // Lower lip part pushes outwards.
		FT_LIP_PUCKER,		  // Lips push outwards.
		FT_MOUTH_UPPER_UP,	  // Raises the upper lips.
		FT_MOUTH_LOWER_DOWN,  // Lowers the lower lips.
		FT_MOUTH_OPEN,		  // Mouth opens, revealing teeth.
		FT_MOUTH_RIGHT,		  // Moves mouth right.
		FT_MOUTH_LEFT,		  // Moves mouth left.
		FT_MOUTH_SMILE_RIGHT, // Right side of the mouth smiles.
		FT_MOUTH_SMILE_LEFT,  // Left side of the mouth smiles.
		FT_MOUTH_SMILE,		  // Mouth expresses a smile.
		FT_MOUTH_SAD_RIGHT,	  // Right side of the mouth expresses sadness.
		FT_MOUTH_SAD_LEFT,	  // Left side of the mouth expresses sadness.
		FT_MOUTH_SAD,		  // Mouth expresses sadness.
		FT_MOUTH_STRETCH,	  // Mouth stretches.
		FT_MOUTH_DIMPLE,	  // Lip corners dimple.
		FT_MOUTH_TIGHTENER,	  // Mouth tightens.
		FT_MOUTH_PRESS,		  // Mouth presses together.
		FT_MAX				  // Maximum blend shape.
	};

	struct InputValue
	{
		enum Type
		{
			INPUT_NONE,
			INPUT_BOOL,
			INPUT_FLOAT,
			INPUT_VECTOR2,
		};
		Type type = INPUT_NONE;
		union
		{
			bool bool_val;
			float float_val;
			real_t vec2_val[2];
		};

		InputValue() : type(INPUT_NONE), vec2_val{0, 0} {}
	};

protected:
	XRServer::TrackerType type = XRServer::TRACKER_UNKNOWN;
	String name = "Unknown";
	String description;
	String profile;
	TrackerHand tracker_hand = TRACKER_HAND_UNKNOWN;
	bool has_tracking_data = false;

	HashMap<String, Ref<XRPose>> poses;
	HashMap<String, InputValue> inputs;

private:
	using BodyData = Pair<uint32_t, Pair<FixedArray<uint32_t, JOINT_MAX>, FixedArray<Transform3D, JOINT_MAX>>>;

	using HandData = FlatTuple<HandTrackingSource, FixedArray<uint32_t, HAND_JOINT_MAX>, FixedArray<Transform3D, HAND_JOINT_MAX>, FixedArray<float, HAND_JOINT_MAX>, FixedArray<Vector3, HAND_JOINT_MAX>, FixedArray<Vector3, HAND_JOINT_MAX>>;

	BodyData* body_data = nullptr;
	HandData* hand_data = nullptr;
	PackedFloat32Array blend_shapes;
	Ref<RefCounted> custom_data;

	BodyData* _ensure_body_data();
	HandData* _ensure_hand_data();

public:
	void set_custom_data(const Ref<RefCounted>& p_custom_data) { custom_data = p_custom_data; }
	Ref<RefCounted> get_custom_data() const { return custom_data; }
	void set_tracker_type(XRServer::TrackerType p_type);
	XRServer::TrackerType get_tracker_type() const;
	void set_tracker_name(const String& p_name);
	String get_tracker_name() const;
	void set_tracker_desc(const String& p_desc);
	String get_tracker_desc() const;

	void set_tracker_profile(const String& p_profile);
	String get_tracker_profile() const;

	TrackerHand get_tracker_hand() const;
	void set_tracker_hand(const TrackerHand p_hand);

	void set_has_tracking_data(bool p_has_tracking_data);
	bool get_has_tracking_data() const;

	// Positional poses
	bool has_pose(const String& p_action_name) const;
	Ref<XRPose> get_pose(const String& p_action_name) const;
	void invalidate_pose(const String& p_action_name);
	void set_pose(const String& p_action_name, const Transform3D& p_transform,
		const Vector3& p_linear_velocity, const Vector3& p_angular_velocity,
		const XRPose::TrackingConfidence p_tracking_confidence =
			XRPose::XR_TRACKING_CONFIDENCE_HIGH);

	// Controller inputs
	void set_input(const String& p_action_name, bool p_value);
	void set_input(const String& p_action_name, float p_value);
	void set_input(const String& p_action_name, const Vector2& p_value);
	InputValue get_input(const String& p_action_name) const;
	bool is_button_pressed(const String& p_action_name) const;
	float get_input_float(const String& p_action_name) const;
	Vector2 get_input_vector2(const String& p_action_name) const;

	// Body tracking
	void set_body_flags(uint32_t p_body_flags);
	uint32_t get_body_flags() const;

	void set_joint_flags(Joint p_joint, uint32_t p_flags);
	uint32_t get_joint_flags(Joint p_joint) const;

	void set_joint_transform(Joint p_joint, const Transform3D& p_transform);
	Transform3D get_joint_transform(Joint p_joint) const;

	// Hand tracking
	void set_hand_tracking_source(HandTrackingSource p_source);
	HandTrackingSource get_hand_tracking_source() const;

	void set_hand_joint_flags(HandJoint p_joint, uint32_t p_flags);
	uint32_t get_hand_joint_flags(HandJoint p_joint) const;

	void set_hand_joint_transform(HandJoint p_joint, const Transform3D& p_transform);
	Transform3D get_hand_joint_transform(HandJoint p_joint) const;

	void set_hand_joint_radius(HandJoint p_joint, float p_radius);
	float get_hand_joint_radius(HandJoint p_joint) const;

	void set_hand_joint_linear_velocity(HandJoint p_joint, const Vector3& p_velocity);
	Vector3 get_hand_joint_linear_velocity(HandJoint p_joint) const;

	void set_hand_joint_angular_velocity(HandJoint p_joint, const Vector3& p_velocity);
	Vector3 get_hand_joint_angular_velocity(HandJoint p_joint) const;

	// Face tracking
	float get_blend_shape(BlendShapeEntry p_blend_shape) const;
	void set_blend_shape(BlendShapeEntry p_blend_shape, float p_value);

	PackedFloat32Array get_blend_shapes() const;
	void set_blend_shapes(const PackedFloat32Array& p_blend_shapes);

	XRTracker(XRServer::TrackerType p_type = XRServer::TRACKER_UNKNOWN);
	~XRTracker();
};


/**
 * Tagged XR interface supporting MobileVR, WebXR, and OpenXR backends.
 */


class XRInterface final
{
	VOLTAIRE_REFCOUNT_BODY(XRInterface)

public:
	enum Kind
	{
		KIND_NONE = 0,
		KIND_MOBILE_VR = 1,
		KIND_WEBXR = 2,
		KIND_OPENXR = 3,
	};

	// Sensor-fused mobile stereo VR state (KIND_MOBILE_VR).
	struct MobileVRData;
	// Browser WebXR session and view state (KIND_WEBXR).
	struct WebXRData;
	// OpenXR session, action sets, swapchains, and extensions state (KIND_OPENXR).
	struct OpenXRData;

	enum Capabilities
	{				   /* purely metadata, provides some info about what this interface supports */
		XR_NONE = 0,   /* no capabilities */
		XR_MONO = 1,   /* can be used with mono output */
		XR_STEREO = 2, /* can be used with stereo output */
		XR_QUAD = 4,   /* can be used with quad output (not currently supported) */
		XR_VR = 8,	   /* offers VR support */
		XR_AR = 16,	   /* offers AR support */
		XR_EXTERNAL = 32 /* renders to external device */
	};

	enum TrackingStatus
	{ /* tracking status currently based on AR but we can start doing more with this for VR as well
	   */
		XR_NORMAL_TRACKING,
		XR_EXCESSIVE_MOTION,
		XR_INSUFFICIENT_FEATURES,
		XR_UNKNOWN_TRACKING,
		XR_NOT_TRACKING
	};

	enum PlayAreaMode
	{						  /* defines the mode used by the XR interface for tracking */
		XR_PLAY_AREA_UNKNOWN, /* Area mode not set or not available */
		XR_PLAY_AREA_3DOF, /* Only support orientation tracking, no positional tracking, area will
							  center around player */
		XR_PLAY_AREA_SITTING,	/* Player is in seated position, limited positional tracking, fixed
								   guardian around player */
		XR_PLAY_AREA_ROOMSCALE, /* Player is free to move around, full positional tracking */
		XR_PLAY_AREA_STAGE,		/* Same as roomscale but origin point is fixed to the center of the
								   physical space */
		XR_PLAY_AREA_CUSTOM = 0x7FFFFFFF, /* Used to denote that a custom, possibly non-standard,
											 play area is being used */
	};

	enum EnvironmentBlendMode
	{
		XR_ENV_BLEND_MODE_OPAQUE,	   /* You cannot see the real world, VR like */
		XR_ENV_BLEND_MODE_ADDITIVE,	   /* You can see the real world, AR like */
		XR_ENV_BLEND_MODE_ALPHA_BLEND, /* Real world is passed through where alpha channel is 0.0
										  and gradually blends to opaque for value 1.0. */
	};

	enum VRSTextureFormat
	{
		XR_VRS_TEXTURE_FORMAT_UNIFIED,
		XR_VRS_TEXTURE_FORMAT_FRAGMENT_SHADING_RATE,
		XR_VRS_TEXTURE_FORMAT_FRAGMENT_DENSITY_MAP,
	};

	// WebXR input source ray mode (KIND_WEBXR).
	enum TargetRayMode
	{
		TARGET_RAY_MODE_UNKNOWN,
		TARGET_RAY_MODE_GAZE,
		TARGET_RAY_MODE_TRACKED_POINTER,
		TARGET_RAY_MODE_SCREEN,
	};

	// OpenXR session lifecycle state mirroring XrSessionState (KIND_OPENXR).
	enum SessionState
	{
		SESSION_STATE_UNKNOWN = 0,
		SESSION_STATE_IDLE = 1,
		SESSION_STATE_READY = 2,
		SESSION_STATE_SYNCHRONIZED = 3,
		SESSION_STATE_VISIBLE = 4,
		SESSION_STATE_FOCUSED = 5,
		SESSION_STATE_STOPPING = 6,
		SESSION_STATE_LOSS_PENDING = 7,
		SESSION_STATE_EXITING = 8,
	};

	// OpenXR performance settings enums (KIND_OPENXR).
	enum PerfSettingsLevel
	{
		PERF_SETTINGS_LEVEL_POWER_SAVINGS,
		PERF_SETTINGS_LEVEL_SUSTAINED_LOW,
		PERF_SETTINGS_LEVEL_SUSTAINED_HIGH,
		PERF_SETTINGS_LEVEL_BOOST,
	};

	enum PerfSettingsSubDomain
	{
		PERF_SETTINGS_SUB_DOMAIN_COMPOSITING,
		PERF_SETTINGS_SUB_DOMAIN_RENDERING,
		PERF_SETTINGS_SUB_DOMAIN_THERMAL,
	};

	enum PerfSettingsNotificationLevel
	{
		PERF_SETTINGS_NOTIF_LEVEL_NORMAL,
		PERF_SETTINGS_NOTIF_LEVEL_WARNING,
		PERF_SETTINGS_NOTIF_LEVEL_IMPAIRED,
	};

private:
	_THREAD_SAFE_CLASS_

	Kind kind = KIND_NONE;
	MobileVRData* mobile_data = nullptr;
	WebXRData* web_data = nullptr;
	OpenXRData* openxr_data = nullptr;

public:
	Kind get_kind() const { return kind; }

	PackedStringArray get_suggested_tracker_names() const;
	PackedStringArray get_suggested_pose_names(const String& p_tracker_name) const;
	TrackingStatus get_tracking_status() const;
	void trigger_haptic_pulse(const String& p_action_name, const String& p_tracker_name,
		double p_frequency, double p_amplitude, double p_duration_sec, double p_delay_sec = 0);

	/** general interface information **/
	String get_name() const;
	uint32_t get_capabilities() const;

	bool is_primary();
	void set_primary(bool p_is_primary);

	bool is_initialized() const;
	bool initialize();
	void uninitialize();

	/** specific to VR **/
	bool supports_play_area_mode(XRInterface::PlayAreaMode p_mode);
	XRInterface::PlayAreaMode get_play_area_mode() const;
	bool set_play_area_mode(XRInterface::PlayAreaMode p_mode);
	PackedVector3Array get_play_area() const;

	/** specific to AR **/
	bool get_anchor_detection_is_enabled() const;
	void set_anchor_detection_is_enabled(bool p_enable);
	int get_camera_feed_id();

	/** rendering and internal **/
	Transform3D get_camera_transform();
	void process();

	Size2 get_render_target_size();
	uint32_t get_view_count();

	Transform3D get_transform_for_view(uint32_t p_view, const Transform3D& p_cam_transform);
	Projection get_projection_for_view(
		uint32_t p_view, double p_aspect, double p_z_near, double p_z_far);
	RID get_color_texture();
	RID get_depth_texture();
	RID get_velocity_texture();
	RID get_velocity_depth_texture();
	Size2i get_velocity_target_size();
	Rect2i get_render_region();

	void pre_render();
	bool pre_draw_viewport(RID p_render_target);
	Vector<RenderingServerTypes::BlitToScreen> post_draw_viewport(
		RID p_render_target, const Rect2& p_screen_rect);
	void end_frame();

	/** passthrough **/
	bool is_passthrough_supported();
	bool is_passthrough_enabled();
	bool start_passthrough();
	void stop_passthrough();

	XRInterface::EnvironmentBlendMode get_environment_blend_mode() const;
	bool set_environment_blend_mode(EnvironmentBlendMode p_mode);

	/** VRS **/
	RID get_vrs_texture();
	VRSTextureFormat get_vrs_texture_format();
	float get_vrs_min_radius() const;
	void set_vrs_min_radius(float p_vrs_min_radius);
	float get_vrs_strength() const;
	void set_vrs_strength(float p_vrs_strength);

	/** Display refresh rate (KIND_WEBXR, KIND_OPENXR) **/
	float get_display_refresh_rate() const;
	void set_display_refresh_rate(float p_refresh_rate);

	/** Mobile VR getters/setters (KIND_MOBILE_VR) **/
	void set_eye_height(double p_eye_height);
	double get_eye_height() const;
	void set_iod(double p_iod);
	double get_iod() const;
	void set_display_width(double p_display_width);
	double get_display_width() const;
	void set_offset_rect(const Rect2& p_offset_rect);
	Rect2 get_offset_rect() const;
	void set_display_to_lens(double p_display_to_lens);
	double get_display_to_lens() const;
	void set_oversample(double p_oversample);
	double get_oversample() const;
	void set_k1(double p_k1);
	double get_k1() const;
	void set_k2(double p_k2);
	double get_k2() const;

	/** WebXR getters/setters (KIND_WEBXR) **/
	void is_session_supported(const String& p_session_mode);
	void set_session_mode(const String& p_session_mode);
	String get_session_mode() const;
	void set_required_features(const String& p_required_features);
	String get_required_features() const;
	void set_optional_features(const String& p_optional_features);
	String get_optional_features() const;
	void set_requested_reference_space_types(const String& p_requested_reference_space_types);
	String get_requested_reference_space_types() const;
	String get_reference_space_type() const;
	String get_enabled_features() const;
	bool is_input_source_active(int p_input_source_id) const;
	Ref<XRTracker> get_input_source_tracker(int p_input_source_id) const;
	TargetRayMode get_input_source_target_ray_mode(int p_input_source_id) const;
	String get_visibility_state() const;
	Vector<float> get_available_display_refresh_rates() const;
	Vector<EnvironmentBlendMode> get_supported_environment_blend_modes();
	HashMap<String, String> get_system_info();
	void _webxr_on_input_event(int p_event_type, int p_input_source_id);
	void _webxr_set_reference_space_type(const String& p_reference_space_type);
	void _webxr_set_enabled_features(const String& p_enabled_features);
	void _webxr_set_environment_blend_mode(const String& p_blend_mode_string);

	/** OpenXR getters/setters & runtime notifications (KIND_OPENXR) **/
	bool initialize_on_startup() const;
	bool is_hand_tracking_supported();
	bool is_hand_interaction_supported() const;
	bool is_eye_gaze_interaction_supported();
	bool is_action_set_active(const String& p_action_set) const;
	void set_action_set_active(const String& p_action_set, bool p_active);
	double get_render_target_size_multiplier() const;
	void set_render_target_size_multiplier(double p_multiplier);
	bool is_foveation_supported() const;
	int get_foveation_level() const;
	void set_foveation_level(int p_foveation_level);
	bool get_foveation_dynamic() const;
	void set_foveation_dynamic(bool p_foveation_dynamic);
	bool get_foveation_with_subsampled_images() const;
	void set_foveation_with_subsampled_images(bool p_enabled);
	SessionState get_session_state();
	bool is_user_presence_supported() const;
	bool is_user_present() const;
	void set_cpu_level(PerfSettingsLevel p_level);
	void set_gpu_level(PerfSettingsLevel p_level);
	void on_reference_space_change_pending(int32_t p_type);
	void on_refresh_rate_changes(float p_new_rate);
	void on_cpu_level_changed(PerfSettingsSubDomain p_sub_domain,
		PerfSettingsNotificationLevel p_from_level, PerfSettingsNotificationLevel p_to_level);
	void on_gpu_level_changed(PerfSettingsSubDomain p_sub_domain,
		PerfSettingsNotificationLevel p_from_level, PerfSettingsNotificationLevel p_to_level);
	void tracker_profile_changed(RID p_tracker, RID p_interaction_profile);

	explicit XRInterface(Kind p_kind = KIND_NONE);
	~XRInterface();
};

/* Helper class for generating stereoscopic VRS images */

class XRVRS final
{
private:
	float vrs_min_radius = 20.0f;
	float vrs_strength = 1.0f;
	Rect2i vrs_render_region;
	bool vrs_dirty = true;

	RID vrs_texture;
	Size2i target_size;
	Vector<Vector2> eye_foci;

public:
	~XRVRS();

	float get_vrs_min_radius() const;
	void set_vrs_min_radius(float p_vrs_min_radius);
	float get_vrs_strength() const;
	void set_vrs_strength(float p_vrs_strength);
	Rect2i get_vrs_render_region() const;
	void set_vrs_render_region(const Rect2i& p_vrs_render_region);

	RID make_vrs_texture(const Size2& p_target_size, const Vector<Vector2>& p_eye_foci);
};


/**
	The camera server is a singleton object that gives access to the various
	camera feeds that can be used as the background for our environment.
**/

class CameraFeed;

namespace CameraServer
{
	inline Mutex _thread_safe_;
	enum FeedImage
	{
		FEED_RGBA_IMAGE = 0,
		FEED_YCBCR_IMAGE = 0,
		FEED_Y_IMAGE = 0,
		FEED_CBCR_IMAGE = 1,
		FEED_IMAGES = 2
	};

	inline constexpr const char feeds_updated_signal_name[] = "camera_feeds_updated";

	struct Data
	{
		bool monitoring_feeds = false;
		Vector<Ref<CameraFeed>> feeds;
		SafeFlag exit_flag;
		Thread camera_thread;
		Mutex camera_mutex;
		void* camera_manager = nullptr;
	};

	inline Data* data = nullptr;
	inline void _default_initialize_backend() {}
	inline void _default_finalize_backend() {}
	void _default_set_monitoring_feeds(bool p_monitoring_feeds);
	inline void _default_handle_application_pause() {}
	inline void _default_handle_application_resume() {}
	inline void _default_handle_display_rotation_change(int p_orientation) { (void)p_orientation; }

	inline void (*_initialize_backend)() = &_default_initialize_backend;
	inline void (*_finalize_backend)() = &_default_finalize_backend;
	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	void set_monitoring_feeds_state(bool p_monitoring_feeds);
	_FORCE_INLINE_ bool is_monitoring_feeds()
	{
		return data ? data->monitoring_feeds : false;
	}

	inline void (*set_monitoring_feeds)(
		bool p_monitoring_feeds) = &_default_set_monitoring_feeds;
	inline void (*handle_application_pause)() = &_default_handle_application_pause;
	inline void (*handle_application_resume)() = &_default_handle_application_resume;
	inline void (*handle_display_rotation_change)(
		int p_orientation) = &_default_handle_display_rotation_change;

	inline void bind(
		void (*p_init)(),
		void (*p_fin)(),
		void (*p_set_mon)(bool),
		void (*p_pause)() = nullptr,
		void (*p_resume)() = nullptr,
		void (*p_rot)(int) = nullptr)
	{
		_initialize_backend = p_init ? p_init : &_default_initialize_backend;
		_finalize_backend = p_fin ? p_fin : &_default_finalize_backend;
		set_monitoring_feeds = p_set_mon ? p_set_mon : &_default_set_monitoring_feeds;
		handle_application_pause = p_pause ? p_pause : &_default_handle_application_pause;
		handle_application_resume = p_resume ? p_resume : &_default_handle_application_resume;
		handle_display_rotation_change = p_rot ? p_rot : &_default_handle_display_rotation_change;
	}

	inline void reset_backend()
	{
		_initialize_backend = &_default_initialize_backend;
		_finalize_backend = &_default_finalize_backend;
		set_monitoring_feeds = &_default_set_monitoring_feeds;
		handle_application_pause = &_default_handle_application_pause;
		handle_application_resume = &_default_handle_application_resume;
		handle_display_rotation_change = &_default_handle_display_rotation_change;
	}

	// Right now we identify our feed by it's ID when it's used in the background.
	// May see if we can change this to purely relying on CameraFeed objects or by name.
	int get_free_id();
	int get_feed_index(int p_id);
	Ref<CameraFeed> get_feed_by_id(int p_id);

	// Add and remove feeds.
	void add_feed(const Ref<CameraFeed>& p_feed);
	void remove_feed(const Ref<CameraFeed>& p_feed);

	// Get our feeds.
	Ref<CameraFeed> get_feed(int p_index);
	int get_feed_count();

	// Intended for use with custom CameraServer implementation.
	RID feed_texture(int p_id, FeedImage p_texture);
} // namespace CameraServer


/**
	The camera server is a singleton object that gives access to the various
	camera feeds that can be used as the background for our environment.
**/

class CameraFeed final
{
	VOLTAIRE_REFCOUNT_BODY(CameraFeed)

public:
	enum FeedDataType
	{
		FEED_NOIMAGE, // we don't have an image yet
		FEED_RGB,	  // our texture will contain a normal RGB texture that can be used directly
		FEED_YCBCR,	  // our texture will contain a YCbCr texture that needs to be converted to RGB
					  // before output
		FEED_YCBCR_SEP, // our camera is split into two textures, first plane contains Y data,
						// second plane contains CbCr data
		FEED_EXTERNAL,	// specific for android atm, camera feed is managed externally, assumed RGB
						// for now
	};

	enum FeedPosition
	{
		FEED_UNSPECIFIED, // we have no idea
		FEED_FRONT,		  // this is a camera on the front of the device
		FEED_BACK		  // this is a camera on the back of the device
	};

private:
	int id; // unique id for this, for internal use in case feeds are removed
	const String format_changed_signal_name = "format_changed";
	const String frame_changed_signal_name = "frame_changed";

protected:
	using FeedFormat = FlatTuple<int, int, String, int, int, uint32_t>;

	String name;		   // name of our camera feed
	FeedDataType datatype; // type of texture data stored
	FeedPosition position; // position of camera on the device
	Transform2D transform; // display transform
	int base_width = 0;
	int base_height = 0;
	Vector<FeedFormat> formats;
	int selected_format = -1;

	bool active; // only when active do we actually update the camera texture each frame
	RID texture[CameraServer::FEED_IMAGES]; // texture images needed for this

public:
	struct PlatformData;
	PlatformData* impl = nullptr;

	struct BackendHooks
	{
		void* userdata = nullptr;
		bool (*activate)(CameraFeed*) = nullptr;
		void (*deactivate)(CameraFeed*) = nullptr;
		void (*destroy)(CameraFeed*) = nullptr;
	};
	BackendHooks backend_hooks;

	int get_id() const;
	bool is_active() const;
	void set_active(bool p_is_active);

	String get_name() const;
	void set_name(String p_name);

	int get_base_width() const;
	int get_base_height() const;

	FeedPosition get_position() const;
	void set_position(FeedPosition p_position);

	Transform2D get_transform() const;
	void set_transform(const Transform2D& p_transform);

	RID get_texture(CameraServer::FeedImage p_which);
	uint64_t get_texture_tex_id(CameraServer::FeedImage p_which);

	CameraFeed();
	CameraFeed(String p_name, FeedPosition p_position = CameraFeed::FEED_UNSPECIFIED);
	~CameraFeed();

	FeedDataType get_datatype() const;
	void set_rgb_image(const Ref<Image>& p_rgb_img);
	void set_ycbcr_image(const Ref<Image>& p_ycbcr_img);
	void set_ycbcr_images(const Ref<Image>& p_y_img, const Ref<Image>& p_cbcr_img);
	void set_external(int p_width, int p_height);

	FeedFormat get_format() const;
	String get_device_name() const;

#if defined(LINUXBSD_ENABLED)
	void init_linux(const String& p_device_name);
#endif
#if defined(ANDROID_ENABLED)
	void init_android(void* p_manager, void* p_metadata, const char* p_id, FeedPosition p_position, int32_t p_orientation);
	void handle_pause();
	void handle_resume();
	void handle_rotation_change();
#endif

	bool activate_feed();
	void deactivate_feed();
};

#if defined(MACOS_ENABLED) || defined(APPLE_EMBEDDED_ENABLED)
///@TODO this is a near duplicate of CameraIOS, we should find a way to combine those to minimize code duplication!!!!
// If you fix something here, make sure you fix it there as well!

namespace CameraApple
{
inline void initialize() {}
void finalize();
void update_feeds();
void set_monitoring_feeds(bool p_monitoring_feeds);
void handle_display_rotation_change(int p_orientation);
void handle_application_pause();
void handle_application_resume();
} // namespace CameraApple
#endif // defined(MACOS_ENABLED) || defined(APPLE_EMBEDDED_ENABLED)


#ifndef VOLTAIRE_GAME_MODULE
#if defined(MODULE_OPENXR_ENABLED)
#include <openxr/openxr.h>
#include <openxr/openxr_reflection.h>
#include <openxr/openxr.h>

class OpenXRActionSet;
class OpenXRActionMap;
class OpenXRInteractionProfile;
class OpenXRIPBinding;

///////////////////////////////////////////////////////////////////////////
// OpenXRAction

class OpenXRAction final : public Resource
{
public:
	enum ActionType
	{
		OPENXR_ACTION_BOOL,
		OPENXR_ACTION_FLOAT,
		OPENXR_ACTION_VECTOR2,
		OPENXR_ACTION_POSE,
		OPENXR_ACTION_HAPTIC,
		OPENXR_ACTION_MAX
	};

private:
	String localized_name;
	ActionType action_type = OPENXR_ACTION_FLOAT;

	PackedStringArray toplevel_paths;

	friend class OpenXRActionSet;
	OpenXRActionSet* action_set = nullptr;

public:
	static Ref<OpenXRAction> new_action(const char* p_name, const char* p_localized_name,
		const ActionType p_action_type, const char* p_toplevel_paths);

	OpenXRActionSet* get_action_set() const { return action_set; }

	String get_name_with_set() const;

	void set_localized_name(const String& p_localized_name);
	String get_localized_name() const;

	void set_action_type(const ActionType p_action_type);
	ActionType get_action_type() const;

	void set_toplevel_paths(const PackedStringArray p_toplevel_paths);
	PackedStringArray get_toplevel_paths() const;

	void add_toplevel_path(const String& p_toplevel_path);
	void rem_toplevel_path(const String& p_toplevel_path);

	void parse_toplevel_paths(const String& p_toplevel_paths);
};

///////////////////////////////////////////////////////////////////////////
// OpenXRActionSet

class OpenXRActionSet final : public Resource
{
private:
	String localized_name;
	int priority = 0;

	void clear_actions();

public:
	static Ref<OpenXRActionSet> new_action_set(
		const char* p_name, const char* p_localized_name, const int p_priority = 0);

	void set_localized_name(const String& p_localized_name);
	String get_localized_name() const;

	void set_priority(const int p_priority);
	int get_priority() const;

	int get_action_count() const;

	Ref<OpenXRAction> get_action(const String& p_name) const;
	void add_action(const Ref<OpenXRAction>& p_action);
	void remove_action(const Ref<OpenXRAction>& p_action);

	Ref<OpenXRAction> add_new_action(const char* p_name, const char* p_localized_name,
		const OpenXRAction::ActionType p_action_type, const char* p_toplevel_paths);

	~OpenXRActionSet();
};

///////////////////////////////////////////////////////////////////////////
// OpenXRHapticBase

class OpenXRHapticBase final : public Resource
{
private:
	XrHapticVibration haptic_vibration;

public:
	void set_duration(int64_t p_duration);
	int64_t get_duration() const;

	void set_frequency(float p_frequency);
	float get_frequency() const;

	void set_amplitude(float p_amplitude);
	float get_amplitude() const;

	const XrHapticBaseHeader* get_xr_structure();

	OpenXRHapticBase();
};

using OpenXRHapticVibration = OpenXRHapticBase;

///////////////////////////////////////////////////////////////////////////
// OpenXRBindingModifier

class OpenXRBindingModifier final : public Resource
{
public:
	enum ModifierType
	{
		MODIFIER_NONE,
		MODIFIER_DPAD,
		MODIFIER_ANALOG_THRESHOLD,
	};

private:
	friend class OpenXRInteractionProfile;
	friend class OpenXRIPBinding;

	ModifierType modifier_type = MODIFIER_NONE;
	OpenXRInteractionProfile* interaction_profile = nullptr;
	OpenXRIPBinding* ip_binding = nullptr;

	PackedByteArray dpad_bindings_data;
	XrInteractionProfileDpadBindingEXT* dpad_bindings = nullptr;
	String input_path;
	Ref<OpenXRActionSet> action_set;
	XrInteractionProfileAnalogThresholdVALVE analog_threshold = {
		XR_TYPE_INTERACTION_PROFILE_ANALOG_THRESHOLD_VALVE, nullptr, XR_NULL_HANDLE, XR_NULL_PATH, 0.6f, 0.4f, nullptr, nullptr
	};
	Ref<OpenXRHapticBase> on_haptic;
	Ref<OpenXRHapticBase> off_haptic;

public:
	explicit OpenXRBindingModifier(ModifierType p_type = MODIFIER_NONE);
	~OpenXRBindingModifier();

	ModifierType get_modifier_type() const { return modifier_type; }
	OpenXRInteractionProfile* get_interaction_profile() const { return interaction_profile; }
	OpenXRIPBinding* get_ip_binding() const { return ip_binding; }

	void set_action_set(const Ref<OpenXRActionSet>& p_action_set);
	Ref<OpenXRActionSet> get_action_set() const { return action_set; }
	void set_input_path(const String& p_input_path);
	String get_input_path() const { return input_path; }
	void set_threshold(float p_threshold);
	float get_threshold() const;
	void set_threshold_released(float p_threshold);
	float get_threshold_released() const;
	void set_center_region(float p_center_region);
	float get_center_region() const;
	void set_wedge_angle(float p_wedge_angle);
	float get_wedge_angle() const;
	void set_wedge_angle_deg(float p_wedge_angle);
	float get_wedge_angle_deg() const;
	void set_is_sticky(bool p_sticky);
	bool get_is_sticky() const;
	void set_on_threshold(float p_threshold);
	float get_on_threshold() const { return analog_threshold.onThreshold; }
	void set_off_threshold(float p_threshold);
	float get_off_threshold() const { return analog_threshold.offThreshold; }
	void set_on_haptic(const Ref<OpenXRHapticBase>& p_haptic);
	Ref<OpenXRHapticBase> get_on_haptic() const { return on_haptic; }
	void set_off_haptic(const Ref<OpenXRHapticBase>& p_haptic);
	Ref<OpenXRHapticBase> get_off_haptic() const { return off_haptic; }

	String get_description() const;
	PackedByteArray get_ip_modification();
};

using OpenXRIPBindingModifier = OpenXRBindingModifier;
using OpenXRActionBindingModifier = OpenXRBindingModifier;

///////////////////////////////////////////////////////////////////////////
// OpenXRIPBinding & OpenXRInteractionProfile

class OpenXRIPBinding final : public Resource
{
private:
	Ref<OpenXRAction> action;
	String binding_path;
	Vector<Ref<OpenXRBindingModifier>> binding_modifiers;

	friend class OpenXRActionMap;
	OpenXRActionMap* action_map = nullptr;

public:
	static Ref<OpenXRIPBinding> new_binding(
		const Ref<OpenXRAction>& p_action, const String& p_binding_path);

	OpenXRActionMap* get_action_map() { return action_map; }

	void set_action(const Ref<OpenXRAction>& p_action);
	Ref<OpenXRAction> get_action() const;

	void set_binding_path(const String& p_path);
	String get_binding_path() const;

	int get_binding_modifier_count() const;
	Ref<OpenXRBindingModifier> get_binding_modifier(int p_index) const;
	void clear_binding_modifiers();

	void add_binding_modifier(const Ref<OpenXRBindingModifier>& p_binding_modifier);
	void remove_binding_modifier(const Ref<OpenXRBindingModifier>& p_binding_modifier);

#ifndef DISABLE_DEPRECATED
	void set_paths(const PackedStringArray& p_paths);
	PackedStringArray get_paths() const;
	int get_path_count() const;
	bool has_path(const String& p_path) const;
	void add_path(const String& p_path);
	void remove_path(const String& p_path);
#endif // DISABLE_DEPRECATED

	~OpenXRIPBinding();
};

class OpenXRInteractionProfile final : public Resource
{
private:
	String interaction_profile_path;
	Vector<Ref<OpenXRBindingModifier>> binding_modifiers;

	friend class OpenXRActionMap;
	OpenXRActionMap* action_map = nullptr;

public:
	static Ref<OpenXRInteractionProfile> new_profile(const char* p_input_profile_path);

	OpenXRActionMap* get_action_map() { return action_map; }

	void set_interaction_profile_path(const String& p_input_profile_path);
	String get_interaction_profile_path() const;

	int get_binding_count() const;
	Ref<OpenXRIPBinding> get_binding(int p_index) const;

	Ref<OpenXRIPBinding> find_binding(
		const Ref<OpenXRAction>& p_action, const String& p_binding_path) const;
	Vector<Ref<OpenXRIPBinding>> get_bindings_for_action(const Ref<OpenXRAction>& p_action) const;
	void add_binding(const Ref<OpenXRIPBinding>& p_binding);
	void remove_binding(const Ref<OpenXRIPBinding>& p_binding);

	void add_new_binding(const Ref<OpenXRAction>& p_action, const String& p_paths);
	void remove_binding_for_action(const Ref<OpenXRAction>& p_action);
	bool has_binding_for_action(const Ref<OpenXRAction>& p_action);

	int get_binding_modifier_count() const;
	Ref<OpenXRBindingModifier> get_binding_modifier(int p_index) const;
	void clear_binding_modifiers();

	void add_binding_modifier(const Ref<OpenXRBindingModifier>& p_binding_modifier);
	void remove_binding_modifier(const Ref<OpenXRBindingModifier>& p_binding_modifier);

	~OpenXRInteractionProfile() = default;
};

///////////////////////////////////////////////////////////////////////////
// OpenXRInteractionProfileMetadata

#define XR_PATH_UNSUPPORTED_NAME "unsupported"

namespace OpenXRInteractionProfileMetadata
{

	using TopLevelPath = FixedArray<String, 3>;

	using IOPath = Pair<FixedArray<String, 4>, OpenXRAction::ActionType>;

	struct InteractionProfile
	{
		String display_name;
		String openxr_path;
		String openxr_extension_names;
		Vector<IOPath> io_paths;

		bool has_io_path(const String& p_io_path) const;
		const IOPath* get_io_path(const String& p_io_path) const;
	};

	void _register_core_metadata();

	void register_profile_rename(const String& p_old_name, const String& p_new_name);
	String check_profile_name(const String& p_name);

	void register_path_rename(const String& p_old_name, const String& p_new_name);
	String check_path_name(const String& p_name);

	void register_top_level_path(const String& p_display_name, const String& p_openxr_path,
		const String& p_openxr_extension_names);
	bool has_top_level_path(const String& p_openxr_path);
	String get_top_level_name(const String& p_openxr_path);
	String get_top_level_extensions(const String& p_openxr_path);

	void register_interaction_profile(const String& p_display_name,
		const String& p_openxr_path, const String& p_openxr_extension_names);
	bool has_interaction_profile(const String& p_openxr_path);
	String get_interaction_profile_extensions(const String& p_openxr_path);
	const InteractionProfile* get_profile(const String& p_openxr_path);
	PackedStringArray get_interaction_profile_paths();

	void register_io_path(const String& p_interaction_profile, const String& p_display_name,
		const String& p_toplevel_path, const String& p_openxr_path,
		const String& p_openxr_extension_names, OpenXRAction::ActionType p_action_type);
	const IOPath* get_io_path(const String& p_interaction_profile, const String& p_io_path);

	using Data = FlatTuple<HashMap<String, String>, HashMap<String, String>, Vector<TopLevelPath>, Vector<InteractionProfile>>;

	inline Data* data = nullptr;

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

} // namespace OpenXRInteractionProfileMetadata

///////////////////////////////////////////////////////////////////////////
// OpenXRActionMap

class OpenXRActionMap final : public Resource
{
public:
	int get_action_set_count() const;
	Ref<OpenXRActionSet> find_action_set(const String& p_name) const;
	Ref<OpenXRActionSet> get_action_set(int p_idx) const;
	void add_action_set(const Ref<OpenXRActionSet>& p_action_set);
	void remove_action_set(const Ref<OpenXRActionSet>& p_action_set);

	void clear_interaction_profiles();

	int get_interaction_profile_count() const;
	Ref<OpenXRInteractionProfile> find_interaction_profile(const String& p_path) const;
	Ref<OpenXRInteractionProfile> get_interaction_profile(int p_idx) const;
	void add_interaction_profile(const Ref<OpenXRInteractionProfile>& p_interaction_profile);
	void remove_interaction_profile(const Ref<OpenXRInteractionProfile>& p_interaction_profile);

	void create_default_action_sets();
	void create_editor_action_sets();

	Ref<OpenXRAction> get_action(const String& p_path) const;
	void remove_action(const String& p_path, bool p_remove_interaction_profiles = false);
	PackedStringArray get_top_level_paths(const Ref<OpenXRAction>& p_action);

	~OpenXRActionMap() = default;
};


///////////////////////////////////////////////////////////////////////////
// OpenXR Function Pointer & Enum Macros

#define UNPACK(...) __VA_ARGS__

#define INIT_XR_FUNC_V(openxr_api, name) \
	if constexpr (true) { \
		XrResult get_instance_proc_addr_result; \
		get_instance_proc_addr_result = OpenXRAPI::get_instance_proc_addr(#name, (PFN_xrVoidFunction *)&name##_ptr); \
		ERR_FAIL_COND_V(XR_FAILED(get_instance_proc_addr_result), false); \
	} else \
		((void)0)

#define EXT_INIT_XR_FUNC_V(name) INIT_XR_FUNC_V(nullptr, name)
#define OPENXR_API_INIT_XR_FUNC_V(name) INIT_XR_FUNC_V(nullptr, name)

#define INIT_XR_FUNC(openxr_api, name) \
	if constexpr (true) { \
		XrResult get_instance_proc_addr_result; \
		get_instance_proc_addr_result = OpenXRAPI::get_instance_proc_addr(#name, (PFN_xrVoidFunction *)&name##_ptr); \
		ERR_FAIL_COND(XR_FAILED(get_instance_proc_addr_result)); \
	} else \
		((void)0)

#define EXT_INIT_XR_FUNC(name) INIT_XR_FUNC(nullptr, name)
#define OPENXR_API_INIT_XR_FUNC(name) INIT_XR_FUNC(nullptr, name)

#define TRY_INIT_XR_FUNC(openxr_api, name) \
	OpenXRAPI::try_get_instance_proc_addr(#name, (PFN_xrVoidFunction *)&name##_ptr)

#define EXT_TRY_INIT_XR_FUNC(name) TRY_INIT_XR_FUNC(nullptr, name)
#define OPENXR_TRY_API_INIT_XR_FUNC(name) TRY_INIT_XR_FUNC(nullptr, name)
#define GDEXTENSION_INIT_XR_FUNC(name) \
	if constexpr (true) { \
		name##_ptr = reinterpret_cast<PFN_##name>(get_openxr_api()->get_instance_proc_addr(#name)); \
		ERR_FAIL_NULL(name##_ptr); \
	} else \
		((void)0)

#define GDEXTENSION_INIT_XR_FUNC_V(name) \
	if constexpr (true) { \
		name##_ptr = reinterpret_cast<PFN_##name>(get_openxr_api()->get_instance_proc_addr(#name)); \
		ERR_FAIL_NULL_V(name##_ptr, false); \
	} else \
		((void)0)

#define EXT_PROTO_XRRESULT_FUNC1(func_name, arg1_type, arg1) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1); \
	}

#define EXT_PROTO_XRRESULT_FUNC2(func_name, arg1_type, arg1, arg2_type, arg2) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1, UNPACK arg2_type p_##arg2) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1, p_##arg2); \
	}

#define EXT_PROTO_XRRESULT_FUNC3(func_name, arg1_type, arg1, arg2_type, arg2, arg3_type, arg3) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1, UNPACK arg2_type p_##arg2, UNPACK arg3_type p_##arg3) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1, p_##arg2, p_##arg3); \
	}

#define EXT_PROTO_XRRESULT_FUNC4(func_name, arg1_type, arg1, arg2_type, arg2, arg3_type, arg3, arg4_type, arg4) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1, UNPACK arg2_type p_##arg2, UNPACK arg3_type p_##arg3, UNPACK arg4_type p_##arg4) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1, p_##arg2, p_##arg3, p_##arg4); \
	}

#define EXT_PROTO_XRRESULT_FUNC5(func_name, arg1_type, arg1, arg2_type, arg2, arg3_type, arg3, arg4_type, arg4, arg5_type, arg5) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1, UNPACK arg2_type p_##arg2, UNPACK arg3_type p_##arg3, UNPACK arg4_type p_##arg4, UNPACK arg5_type p_##arg5) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1, p_##arg2, p_##arg3, p_##arg4, p_##arg5); \
	}

#define EXT_PROTO_XRRESULT_FUNC6(func_name, arg1_type, arg1, arg2_type, arg2, arg3_type, arg3, arg4_type, arg4, arg5_type, arg5, arg6_type, arg6) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1, UNPACK arg2_type p_##arg2, UNPACK arg3_type p_##arg3, UNPACK arg4_type p_##arg4, UNPACK arg5_type p_##arg5, UNPACK arg6_type p_##arg6) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1, p_##arg2, p_##arg3, p_##arg4, p_##arg5, p_##arg6); \
	}

#define XR_ENUM_CASE_STR(name, val) \
	case name: \
		return #name;
#define XR_ENUM_SWITCH(enumType, var) \
	switch (var) { \
		XR_LIST_ENUM_##enumType(XR_ENUM_CASE_STR) default : return "Unknown " #enumType ": " + String::num_int64(int64_t(var)); \
	}

///////////////////////////////////////////////////////////////////////////
// XrUuidEXT HashMap Helpers



///////////////////////////////////////////////////////////////////////////
// OpenXRUtil

namespace OpenXRUtil
{
String get_result_string(XrResult p_result);
String get_view_configuration_name(XrViewConfigurationType p_view_configuration);
String get_reference_space_name(XrReferenceSpaceType p_reference_space);
String get_structure_type_name(XrStructureType p_structure_type);
String get_session_state_name(XrSessionState p_session_state);
String get_action_type_name(XrActionType p_action_type);
String get_environment_blend_mode_name(XrEnvironmentBlendMode p_blend_mode);
String make_xr_version_string(XrVersion p_version);
String get_handle_as_hex_string(void* p_handle);
String string_from_xruuid(const XrUuid& xr_uuid);
XrUuid xruuid_from_string(const String& p_uuid);

void XrMatrix4x4f_CreateProjection(float* result, const float tanAngleLeft,
	const float tanAngleRight, const float tanAngleUp, const float tanAngleDown,
	const float nearZ, const float farZ);
void XrMatrix4x4f_CreateProjectionFov(
	float* result, const XrFovf fov, const float nearZ, const float farZ);
} // namespace OpenXRUtil

///////////////////////////////////////////////////////////////////////////
// OpenXRAPI

#define XR_OPENXR_1_1_NAME "OPENXR_1_1"
#define XR_API_VERSION_1_1_0 XR_MAKE_VERSION(1, 1, 0)

class XRInterface;

using OpenXRSwapchainGraphicsData = Pair<bool, Pair<Vector<RID>, Vector<RID>>>;

class OpenXRAPI final
{
public:
	class OpenXRSwapChainInfo final
	{
	private:
		XrSwapchain swapchain = XR_NULL_HANDLE;
		void* swapchain_graphics_data = nullptr;
		uint32_t image_index = 0;
		bool image_acquired = false;
		bool skip_acquire_swapchain = false;

		static Vector<OpenXRSwapChainInfo> free_queue;

	public:
		_FORCE_INLINE_ XrSwapchain get_swapchain() const { return swapchain; }

		_FORCE_INLINE_ bool is_image_acquired() const { return image_acquired; }

		bool create(XrSwapchainCreateFlags p_create_flags, XrSwapchainUsageFlags p_usage_flags,
			int64_t p_swapchain_format, uint32_t p_width, uint32_t p_height,
			uint32_t p_sample_count, uint32_t p_array_size, bool p_next_extensions = false);
		void queue_free();
		static void free_queued();
		void free();

		bool acquire(bool& p_should_render);
		bool release();
		RID get_image();
		RID get_density_map();
	};

private:
	enum OpenXRSwapChainTypes
	{
		OPENXR_SWAPCHAIN_COLOR,
		OPENXR_SWAPCHAIN_DEPTH,
		OPENXR_SWAPCHAIN_MAX
	};

	// When LOCAL_FLOOR isn't supported, we use an approach based on the example code in the
	// OpenXR spec in order to emulate it.
	// See: https://registry.khronos.org/OpenXR/specs/1.0/html/xrspec.html#XR_EXT_local_floor


	static bool load_layer_properties();
	static bool load_supported_extensions();
	static bool is_extension_supported(const String& p_extension);
	static bool is_any_extension_enabled(const String& p_extensions);


	static XrResult attempt_create_instance(XrVersion p_version);

	static bool openxr_loader_init();
	static bool resolve_instance_openxr_symbols();

	// function pointers
	EXT_PROTO_XRRESULT_FUNC3(xrAcquireSwapchainImage, (XrSwapchain), swapchain,
		(const XrSwapchainImageAcquireInfo*), acquireInfo, (uint32_t*), index)
	EXT_PROTO_XRRESULT_FUNC3(xrApplyHapticFeedback, (XrSession), session,
		(const XrHapticActionInfo*), hapticActionInfo, (const XrHapticBaseHeader*), hapticFeedback)
	EXT_PROTO_XRRESULT_FUNC2(xrAttachSessionActionSets, (XrSession), session,
		(const XrSessionActionSetsAttachInfo*), attachInfo)
	EXT_PROTO_XRRESULT_FUNC2(
		xrBeginFrame, (XrSession), session, (const XrFrameBeginInfo*), frameBeginInfo)
	EXT_PROTO_XRRESULT_FUNC2(
		xrBeginSession, (XrSession), session, (const XrSessionBeginInfo*), beginInfo)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateAction, (XrActionSet), actionSet, (const XrActionCreateInfo*),
		createInfo, (XrAction*), action)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateActionSet, (XrInstance), instance,
		(const XrActionSetCreateInfo*), createInfo, (XrActionSet*), actionSet)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateActionSpace, (XrSession), session,
		(const XrActionSpaceCreateInfo*), createInfo, (XrSpace*), space)
	EXT_PROTO_XRRESULT_FUNC2(
		xrCreateInstance, (const XrInstanceCreateInfo*), createInfo, (XrInstance*), instance)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateReferenceSpace, (XrSession), session,
		(const XrReferenceSpaceCreateInfo*), createInfo, (XrSpace*), space)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateSession, (XrInstance), instance, (const XrSessionCreateInfo*),
		createInfo, (XrSession*), session)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateSwapchain, (XrSession), session,
		(const XrSwapchainCreateInfo*), createInfo, (XrSwapchain*), swapchain)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroyAction, (XrAction), action)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroyActionSet, (XrActionSet), actionSet)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroyInstance, (XrInstance), instance)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroySession, (XrSession), session)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroySpace, (XrSpace), space)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroySwapchain, (XrSwapchain), swapchain)
	EXT_PROTO_XRRESULT_FUNC2(
		xrEndFrame, (XrSession), session, (const XrFrameEndInfo*), frameEndInfo)
	EXT_PROTO_XRRESULT_FUNC1(xrEndSession, (XrSession), session)
	EXT_PROTO_XRRESULT_FUNC3(xrEnumerateApiLayerProperties, (uint32_t), propertyCapacityInput,
		(uint32_t*), propertyCountOutput, (XrApiLayerProperties*), properties)
	EXT_PROTO_XRRESULT_FUNC6(xrEnumerateEnvironmentBlendModes, (XrInstance), instance, (XrSystemId),
		systemId, (XrViewConfigurationType), viewConfigurationType, (uint32_t),
		environmentBlendModeCapacityInput, (uint32_t*), environmentBlendModeCountOutput,
		(XrEnvironmentBlendMode*), environmentBlendModes)
	EXT_PROTO_XRRESULT_FUNC4(xrEnumerateInstanceExtensionProperties, (const char*), layerName,
		(uint32_t), propertyCapacityInput, (uint32_t*), propertyCountOutput,
		(XrExtensionProperties*), properties)
	EXT_PROTO_XRRESULT_FUNC4(xrEnumerateReferenceSpaces, (XrSession), session, (uint32_t),
		spaceCapacityInput, (uint32_t*), spaceCountOutput, (XrReferenceSpaceType*), spaces)
	EXT_PROTO_XRRESULT_FUNC4(xrEnumerateSwapchainFormats, (XrSession), session, (uint32_t),
		formatCapacityInput, (uint32_t*), formatCountOutput, (int64_t*), formats)
	EXT_PROTO_XRRESULT_FUNC5(xrEnumerateViewConfigurations, (XrInstance), instance, (XrSystemId),
		systemId, (uint32_t), viewConfigurationTypeCapacityInput, (uint32_t*),
		viewConfigurationTypeCountOutput, (XrViewConfigurationType*), viewConfigurationTypes)
	EXT_PROTO_XRRESULT_FUNC6(xrEnumerateViewConfigurationViews, (XrInstance), instance,
		(XrSystemId), systemId, (XrViewConfigurationType), viewConfigurationType, (uint32_t),
		viewCapacityInput, (uint32_t*), viewCountOutput, (XrViewConfigurationView*), views)
	EXT_PROTO_XRRESULT_FUNC3(xrGetActionStateBoolean, (XrSession), session,
		(const XrActionStateGetInfo*), getInfo, (XrActionStateBoolean*), state)
	EXT_PROTO_XRRESULT_FUNC3(xrGetActionStateFloat, (XrSession), session,
		(const XrActionStateGetInfo*), getInfo, (XrActionStateFloat*), state)
	EXT_PROTO_XRRESULT_FUNC3(xrGetActionStateVector2f, (XrSession), session,
		(const XrActionStateGetInfo*), getInfo, (XrActionStateVector2f*), state)
	EXT_PROTO_XRRESULT_FUNC3(xrGetCurrentInteractionProfile, (XrSession), session, (XrPath),
		topLevelUserPath, (XrInteractionProfileState*), interactionProfile)
	EXT_PROTO_XRRESULT_FUNC2(xrGetInstanceProperties, (XrInstance), instance,
		(XrInstanceProperties*), instanceProperties)
	EXT_PROTO_XRRESULT_FUNC3(xrGetReferenceSpaceBoundsRect, (XrSession), session,
		(XrReferenceSpaceType), referenceSpaceType, (XrExtent2Df*), bounds)
	EXT_PROTO_XRRESULT_FUNC3(xrGetSystem, (XrInstance), instance, (const XrSystemGetInfo*), getInfo,
		(XrSystemId*), systemId)
	EXT_PROTO_XRRESULT_FUNC3(xrGetSystemProperties, (XrInstance), instance, (XrSystemId), systemId,
		(XrSystemProperties*), properties)
	EXT_PROTO_XRRESULT_FUNC4(xrLocateSpace, (XrSpace), space, (XrSpace), baseSpace, (XrTime), time,
		(XrSpaceLocation*), location)
	EXT_PROTO_XRRESULT_FUNC6(xrLocateViews, (XrSession), session, (const XrViewLocateInfo*),
		viewLocateInfo, (XrViewState*), viewState, (uint32_t), viewCapacityInput, (uint32_t*),
		viewCountOutput, (XrView*), views)
	EXT_PROTO_XRRESULT_FUNC5(xrPathToString, (XrInstance), instance, (XrPath), path, (uint32_t),
		bufferCapacityInput, (uint32_t*), bufferCountOutput, (char*), buffer)
	EXT_PROTO_XRRESULT_FUNC2(xrPollEvent, (XrInstance), instance, (XrEventDataBuffer*), eventData)
	EXT_PROTO_XRRESULT_FUNC2(xrReleaseSwapchainImage, (XrSwapchain), swapchain,
		(const XrSwapchainImageReleaseInfo*), releaseInfo)
	EXT_PROTO_XRRESULT_FUNC3(
		xrResultToString, (XrInstance), instance, (XrResult), value, (char*), buffer)
	EXT_PROTO_XRRESULT_FUNC3(
		xrStringToPath, (XrInstance), instance, (const char*), pathString, (XrPath*), path)
	EXT_PROTO_XRRESULT_FUNC2(xrSuggestInteractionProfileBindings, (XrInstance), instance,
		(const XrInteractionProfileSuggestedBinding*), suggestedBindings)
	EXT_PROTO_XRRESULT_FUNC2(
		xrSyncActions, (XrSession), session, (const XrActionsSyncInfo*), syncInfo)
	EXT_PROTO_XRRESULT_FUNC3(xrWaitFrame, (XrSession), session, (const XrFrameWaitInfo*),
		frameWaitInfo, (XrFrameState*), frameState)
	EXT_PROTO_XRRESULT_FUNC2(
		xrWaitSwapchainImage, (XrSwapchain), swapchain, (const XrSwapchainImageWaitInfo*), waitInfo)

	// instance
	static bool create_instance();
	static bool get_system_info();
	static bool load_supported_view_configuration_types();
	static bool load_supported_environmental_blend_modes();
	static bool is_view_configuration_supported(XrViewConfigurationType p_configuration_type);
	static bool load_supported_view_configuration_views(XrViewConfigurationType p_configuration_type);
	static void destroy_instance();

	// session
	static bool create_session();
	static bool load_supported_reference_spaces();
	static bool is_reference_space_supported(XrReferenceSpaceType p_reference_space);
	static bool setup_play_space();
	static bool setup_view_space();
	static bool load_supported_swapchain_formats();
	static bool is_swapchain_format_supported(int64_t p_swapchain_format);
	static bool obtain_swapchain_formats();
	static bool create_main_swapchains(const Size2i& p_size);
	static void free_main_swapchains();
	static void destroy_session();

	// action map
	using Tracker = Pair<String, Pair<XrPath, RID>>;
	static RID get_tracker_rid(XrPath p_path);

	using ActionSet = Pair<String, Pair<bool, XrActionSet>>;
	using ActionTracker = Pair<RID, Pair<XrSpace, bool>>;
	using Action = Pair<Pair<RID, String>, Pair<XrActionType, Pair<Vector<ActionTracker>, XrAction>>>;
	static RID get_action_rid(XrAction p_action);

	using InteractionProfile = Pair<Pair<String, CharString>, Pair<XrPath, Pair<Vector<XrActionSuggestedBinding>, Vector<PackedByteArray>>>>;
	static RID get_interaction_profile_rid(XrPath p_path);
	static XrPath get_interaction_profile_path(RID p_interaction_profile);

	static CharString get_interaction_profile_internal_name(
		const String& p_interaction_profile_name);
	static const char* check_profile_path(
		const CharString& p_interaction_profile_name, const char* p_path);


	// state changes
	static bool poll_events();
	static bool on_state_idle();
	static bool on_state_ready();
	static bool on_state_synchronized();
	static bool on_state_visible();
	static bool on_state_focused();
	static bool on_state_stopping();
	static bool on_state_loss_pending();
	static bool on_state_exiting();

	// convenience
	static void copy_string_to_char_buffer(const String& p_string, char* p_buffer, int p_buffer_len);


	static void _allocate_view_buffers_rt(uint32_t p_view_count, bool p_submit_depth_buffer);
	static void _set_render_session_running_rt(bool p_is_running);
	static void _set_render_display_info_rt(XrTime p_predicted_display_time, bool p_should_render);
	static void _set_render_play_space_rt(uint64_t p_play_space);
	static void _set_render_environment_blend_mode_rt(int32_t p_environment_blend_mode);
	static void _set_render_state_multiplier_rt(double p_render_target_size_multiplier);
	static void _set_render_state_render_region_rt(const Rect2i& p_render_region);
	static void _update_main_swapchain_size_rt();

	static void allocate_view_buffers(uint32_t p_view_count, bool p_submit_depth_buffer);
	static void set_render_session_running(bool p_is_running);
	static void set_render_display_info(XrTime p_predicted_display_time, bool p_should_render);
	static void set_render_play_space(XrSpace p_play_space);
	static void set_render_environment_blend_mode(XrEnvironmentBlendMode p_mode);
	static void set_render_state_multiplier(double p_render_target_size_multiplier);
	static void set_render_state_render_region(const Rect2i& p_render_region);

public:
	static void update_main_swapchain_size();

	static XrVersion get_openxr_version() { return data->openxr_version; }

	static XrInstance get_instance() { return data->instance; }

	static XrSystemId get_system_id() { return data->system_id; }

	static XrSession get_session() { return data->session; }

	static XrSessionState get_session_state() { return data->session_state; }

	static String get_runtime_name() { return data->runtime_name; }

	static String get_runtime_version() { return data->runtime_version; }

	static String get_system_name() { return data->system_name; }

	static uint32_t get_vendor_id() { return data->vendor_id; }

	// helper method to convert an XrPosef to a Transform3D
	static Transform3D transform_from_pose(const XrPosef& p_pose);
	static XrPosef pose_from_transform(const Transform3D& p_transform);

	// helper method to get a valid Transform3D from an openxr space location
	static XRPose::TrackingConfidence transform_from_location(
		const XrSpaceLocation& p_location, Transform3D& r_transform);
	static XRPose::TrackingConfidence transform_from_location(
		const XrHandJointLocationEXT& p_location, Transform3D& r_transform);
	static void parse_velocities(
		const XrSpaceVelocity& p_velocity, Vector3& r_linear_velocity, Vector3& r_angular_velocity);
	static XrPath get_xr_path(const String& p_path);
	static String get_xr_path_name(const XrPath& p_path);
	static bool is_top_level_path_supported(const String& p_toplevel_path);
	static bool is_interaction_profile_supported(const String& p_ip_path);
	static bool interaction_profile_supports_io_path(const String& p_ip_path, const String& p_io_path);

	static bool openxr_is_enabled(bool p_check_run_in_editor = true);

	static XrResult try_get_instance_proc_addr(const char* p_name, PFN_xrVoidFunction* p_addr);
	static XrResult get_instance_proc_addr(const char* p_name, PFN_xrVoidFunction* p_addr);
	static String get_error_string(XrResult result);
	static String get_swapchain_format_name(int64_t p_swapchain_format);
	static void set_object_name(
		XrObjectType p_object_type, uint64_t p_object_handle, const String& p_object_name);
	static void begin_debug_label_region(const String& p_label_name);
	static void end_debug_label_region();
	static void insert_debug_label(const String& p_label_name);

	static XRInterface* get_xr_interface() { return data->xr_interface; }

	static void set_xr_interface(XRInterface* p_xr_interface);
	static void cleanup_extension_wrappers();
	static PackedStringArray get_all_requested_extensions(XrVersion p_xr_version);

	static void set_form_factor(XrFormFactor p_form_factor);

	static XrFormFactor get_form_factor() { return data->form_factor; }

	static uint32_t get_view_count();
	static void set_view_configuration(XrViewConfigurationType p_view_configuration);

	static XrViewConfigurationType get_view_configuration() { return data->view_configuration; }

	static bool set_requested_reference_space(XrReferenceSpaceType p_requested_reference_space);

	static XrReferenceSpaceType get_requested_reference_space() { return data->requested_reference_space; }

	static XrReferenceSpaceType get_reference_space() { return data->reference_space; }

	static void set_custom_play_space(XrSpace p_custom_space);

	static void set_submit_depth_buffer(bool p_submit_depth_buffer);

	static bool get_submit_depth_buffer() { return data->submit_depth_buffer; }

	static bool is_initialized();
	static bool is_running();
	static bool initialize(const String& p_rendering_driver);
	static bool initialize_session();
	static void finish();

	static _FORCE_INLINE_ XrSpace get_play_space() { return data->play_space; }

	static _FORCE_INLINE_ XrSpace get_view_space() { return data->view_space; }

	static _FORCE_INLINE_ XrTime get_predicted_display_time() { return data->frame_state.predictedDisplayTime; }

	static _FORCE_INLINE_ XrTime get_next_frame_time()
	{
		return data->frame_state.predictedDisplayTime + data->frame_state.predictedDisplayPeriod;
	}

	static _FORCE_INLINE_ bool can_render()
	{
		return data->instance != XR_NULL_HANDLE && data->session != XR_NULL_HANDLE && data->running &&
			   data->frame_state.shouldRender;
	}

	static XrHandTrackerEXT get_hand_tracker(int p_hand_index);

	static Size2 get_recommended_target_size();
	static XRPose::TrackingConfidence get_head_center(
		Transform3D& r_transform, Vector3& r_linear_velocity, Vector3& r_angular_velocity);
	static bool get_view_transform(uint32_t p_view, Transform3D& r_transform);
	static bool get_view_projection(
		uint32_t p_view, double p_z_near, double p_z_far, Projection& p_camera_matrix);
	static Vector2 get_eye_focus(uint32_t p_view, float p_aspect);
	static bool process();

	static void pre_render();
	static bool pre_draw_viewport(RID p_render_target);
	static XrSwapchain get_color_swapchain();
	static RID get_color_texture();
	static RID get_depth_texture();
	static RID get_density_map_texture();
	static void set_velocity_texture(RID p_render_target);
	static RID get_velocity_texture();
	static void set_velocity_depth_texture(RID p_render_target);
	static RID get_velocity_depth_texture();
	static void set_velocity_target_size(const Size2i& p_target_size);
	static Size2i get_velocity_target_size();
	static const XrCompositionLayerProjection* get_projection_layer();
	static void post_draw_viewport(RID p_render_target);
	static void end_frame();

	// Display refresh rate
	static float get_display_refresh_rate();
	static void set_display_refresh_rate(float p_refresh_rate);

	// Render Target size multiplier
	static double get_render_target_size_multiplier();
	static void set_render_target_size_multiplier(double multiplier);

	static Rect2i get_render_region();
	static void set_render_region(const Rect2i& p_render_region);

	// Foveation settings
	static bool is_foveation_supported();

	static int get_foveation_level();
	static void set_foveation_level(int p_foveation_level);

	static bool get_foveation_dynamic();
	static void set_foveation_dynamic(bool p_foveation_dynamic);

	static bool get_foveation_with_subsampled_images();
	static void set_foveation_with_subsampled_images(bool p_enabled);

	// Play space.
	static Size2 get_play_space_bounds();

	// swapchains
	static PackedInt64Array get_supported_swapchain_formats();

	static int64_t get_color_swapchain_format() { return data->color_swapchain_format; }

	static int64_t get_depth_swapchain_format() { return data->depth_swapchain_format; }

	static double get_render_state_z_near() { return data->rs_z_near; }

	static double get_render_state_z_far() { return data->rs_z_far; }

	// action map
	static String get_default_action_map_resource_name();

	static RID tracker_create(const String& p_name);
	static String tracker_get_name(RID p_tracker);
	static void tracker_check_profile(RID p_tracker, XrSession p_session = XR_NULL_HANDLE);
	static void tracker_free(RID p_tracker);

	static RID action_set_create(
		const String& p_name, const String& p_localized_name, const int p_priority);
	static String action_set_get_name(RID p_action_set);
	static XrActionSet action_set_get_handle(RID p_action_set);
	static bool attach_action_sets(const Vector<RID>& p_action_sets);
	static void action_set_free(RID p_action_set);

	static RID action_create(RID p_action_set, const String& p_name, const String& p_localized_name,
		OpenXRAction::ActionType p_action_type, const Vector<RID>& p_trackers);
	static String action_get_name(RID p_action);
	static XrAction action_get_handle(RID p_action);
	static void action_free(RID p_action);

	static RID interaction_profile_create(const String& p_name);
	static String interaction_profile_get_name(RID p_interaction_profile);
	static void interaction_profile_clear_bindings(RID p_interaction_profile);
	static int interaction_profile_add_binding(
		RID p_interaction_profile, RID p_action, const String& p_path);
	static bool interaction_profile_add_modifier(
		RID p_interaction_profile, const PackedByteArray& p_modifier);
	static bool interaction_profile_suggest_bindings(RID p_interaction_profile);
	static void interaction_profile_free(RID p_interaction_profile);

	static RID find_tracker(const String& p_name);
	static RID find_action_set(const String& p_name);
	static RID find_action(const String& p_name, const RID& p_action_set = RID());

	static bool sync_action_sets(const Vector<RID>& p_active_sets);
	static bool get_action_bool(RID p_action, RID p_tracker);
	static float get_action_float(RID p_action, RID p_tracker);
	static Vector2 get_action_vector2(RID p_action, RID p_tracker);
	static XRPose::TrackingConfidence get_action_pose(RID p_action, RID p_tracker,
		Transform3D& r_transform, Vector3& r_linear_velocity, Vector3& r_angular_velocity);
	static bool trigger_haptic_pulse(RID p_action, RID p_tracker, float p_frequency, float p_amplitude,
		XrDuration p_duration_ns);

	static const Vector<XrEnvironmentBlendMode> get_supported_environment_blend_modes();

	static bool is_environment_blend_mode_supported(XrEnvironmentBlendMode p_blend_mode);
	static bool set_environment_blend_mode(XrEnvironmentBlendMode p_blend_mode);

	static XrEnvironmentBlendMode get_environment_blend_mode()
	{
		return data->requested_environment_blend_mode;
	}

	enum OpenXRAlphaBlendModeSupport
	{
		OPENXR_ALPHA_BLEND_MODE_SUPPORT_NONE = 0,
		OPENXR_ALPHA_BLEND_MODE_SUPPORT_REAL = 1,
		OPENXR_ALPHA_BLEND_MODE_SUPPORT_EMULATING = 2,
	};

	static void set_emulate_environment_blend_mode_alpha_blend(bool p_enabled);
	static OpenXRAlphaBlendModeSupport is_environment_blend_mode_alpha_blend_supported();

public:
	struct Data
	{
#ifdef ANDROID_ENABLED
		void* openxr_loader_library_handle = nullptr;
		PFN_xrGetInstanceProcAddr xrGetInstanceProcAddr = nullptr;
#endif
		XRInterface* xr_interface = nullptr;
		LocalVector<XrApiLayerProperties> layer_properties;
		LocalVector<XrExtensionProperties> supported_extensions;
		LocalVector<CharString> enabled_extensions;
		LocalVector<XrViewConfigurationType> supported_view_configuration_types;
		LocalVector<XrReferenceSpaceType> supported_reference_spaces;
		PackedInt64Array supported_swapchain_formats;
		XrVersion openxr_version;
		String runtime_name;
		String runtime_version;
		XrFormFactor form_factor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
		XrViewConfigurationType view_configuration = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
		XrReferenceSpaceType requested_reference_space = XR_REFERENCE_SPACE_TYPE_STAGE;
		XrReferenceSpaceType reference_space = XR_REFERENCE_SPACE_TYPE_LOCAL;
		bool submit_depth_buffer = false;
		XrEnvironmentBlendMode environment_blend_mode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
		XrEnvironmentBlendMode requested_environment_blend_mode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
		Vector<XrEnvironmentBlendMode> supported_environment_blend_modes;
		bool emulate_environment_blend_mode_alpha_blend = false;
		XrInstance instance = XR_NULL_HANDLE;
		XrSystemId system_id = 0;
		String system_name;
		uint32_t vendor_id = 0;
		XrSystemTrackingProperties tracking_properties;
		XrSession session = XR_NULL_HANDLE;
		XrSessionState session_state = XR_SESSION_STATE_UNKNOWN;
		bool running = false;
		XrFrameState frame_state = {XR_TYPE_FRAME_STATE, nullptr, 0, 0, false};
		double render_target_size_multiplier = 1.0;
		Rect2i render_region;
		XrSystemGraphicsProperties graphics_properties;
		LocalVector<XrViewConfigurationView> view_configuration_views;
		int64_t color_swapchain_format = 0;
		int64_t depth_swapchain_format = 0;
		bool play_space_is_dirty = true;
		XrSpace play_space = XR_NULL_HANDLE;
		XrSpace custom_play_space = XR_NULL_HANDLE;
		XrSpace view_space = XR_NULL_HANDLE;
		XRPose::TrackingConfidence head_pose_confidence = XRPose::XR_TRACKING_CONFIDENCE_NONE;
		RID velocity_texture;
		RID velocity_depth_texture;
		Size2i velocity_target_size;
		RID_Owner<Tracker, true> tracker_owner;
		bool interaction_profile_changed = true;
		RID_Owner<ActionSet, true> action_set_owner;
		RID_Owner<Action, true> action_owner;
		RID_Owner<InteractionProfile, true> interaction_profile_owner;
		bool rs_running = false;
		bool rs_should_render = false;
		bool rs_has_xr_viewport = false;
		XrTime rs_predicted_display_time = 0;
		XrSpace rs_play_space = XR_NULL_HANDLE;
		XrEnvironmentBlendMode rs_environment_blend_mode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
		double rs_render_target_size_multiplier = 1.0;
		uint64_t rs_frame = 0;
		Rect2i rs_render_region;
		LocalVector<XrView> rs_views;
		LocalVector<XrCompositionLayerProjectionView> rs_projection_views;
		LocalVector<XrCompositionLayerDepthInfoKHR> rs_depth_views;
		bool rs_submit_depth_buffer = false;
		bool rs_use_subsampled_images = true;
		bool rs_view_pose_valid = false;
		double rs_z_near = 0.0;
		double rs_z_far = 0.0;
		XrCompositionLayerProjection rs_projection_layer = {
			XR_TYPE_COMPOSITION_LAYER_PROJECTION,
			nullptr,
			0,
			XR_NULL_HANDLE,
			0,
			nullptr
		};
		Size2i rs_main_swapchain_size;
		OpenXRSwapChainInfo rs_main_swapchains[OPENXR_SWAPCHAIN_MAX];
	};

	static inline Data* data = nullptr;

	static void setup();
	static void finalize();
	_FORCE_INLINE_ static bool is_allocated() { return data != nullptr; }

	OpenXRAPI() = delete;
	OpenXRAPI(const OpenXRAPI&) = delete;
	OpenXRAPI& operator=(const OpenXRAPI&) = delete;
	~OpenXRAPI() = delete;
};

#endif // defined(MODULE_OPENXR_ENABLED)

#endif // !VOLTAIRE_GAME_MODULE



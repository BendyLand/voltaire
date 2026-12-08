/**************************************************************************/
/*  rendering_materials_rd.h                                              */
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
#include "servers/display/display_server.h"
#endif

#ifndef SERVERS_RENDERING_MATERIALS_RD_H
#define SERVERS_RENDERING_MATERIALS_RD_H

#include <algorithm>
#include "core/os/os.h"
#include "core/io/ip.h"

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
	using Data = std::tuple<double, bool, double, Transform3D, Transform3D>;
	inline Data make_data() { return Data(1.0, false, 1.0, Transform3D(), Transform3D()); }

	inline Data* data = nullptr;

	void _set_render_world_scale(double p_world_scale);
	void _set_render_world_origin(const Transform3D& p_world_origin);
	void _set_render_reference_frame(const Transform3D& p_reference_frame);

	void set_render_world_scale(double p_world_scale);
	void set_render_world_origin(const Transform3D& p_world_origin);
	void set_render_reference_frame(const Transform3D& p_reference_frame);

#ifndef DISABLE_DEPRECATED
	void _bind_compatibility_methods();
	void _add_tracker_bind_compat_90645(const Ref<XRTracker>& p_tracker);
	void _remove_tracker_bind_compat_90645(const Ref<XRTracker>& p_tracker);
	Ref<XRTracker> _get_tracker_bind_compat_90645(const String& p_name);
#endif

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
		return data ? std::get<1>(*data) : false;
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

#include "core/os/os.h"
#include "core/io/ip.h"

class XRPose final : public RefCounted
{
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

class XRTracker final : public RefCounted
{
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
	using BodyData = Pair<uint32_t, Pair<std::array<uint32_t, JOINT_MAX>, std::array<Transform3D, JOINT_MAX>>>;

	using HandData = std::tuple<HandTrackingSource, std::array<uint32_t, HAND_JOINT_MAX>, std::array<Transform3D, HAND_JOINT_MAX>, std::array<float, HAND_JOINT_MAX>, std::array<Vector3, HAND_JOINT_MAX>, std::array<Vector3, HAND_JOINT_MAX>>;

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
	~XRTracker() override;
};

#include "core/os/os.h"
#include "core/io/ip.h"

/**
	The XR interface is a template class on top of which we build interface to different AR, VR and
   tracking SDKs. The idea is that we subclass this class, implement the logic, and then instantiate
   a singleton of each interface when Godot starts. These instances do not initialize themselves but
   register themselves with the AR/VR server.

	If the user wants to enable AR/VR, they can choose the interface they want to use and initialize
   it.

	Note that we may make this into a fully instantiable class for GDExtension support.
*/

struct Projection;


class XRInterface : public RefCounted
{
public:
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

protected:
	_THREAD_SAFE_CLASS_

public:
	virtual PackedStringArray get_suggested_tracker_names() const; /* return a list of likely/suggested tracker names */
	virtual PackedStringArray get_suggested_pose_names(const String& p_tracker_name)
		const; /* return a list of likely/suggested action names for this tracker */
	virtual TrackingStatus get_tracking_status() const; /* get the status of our current tracking */
	virtual void trigger_haptic_pulse(const String& p_action_name, const String& p_tracker_name,
		double p_frequency, double p_amplitude, double p_duration_sec,
		double p_delay_sec = 0); /* trigger a haptic pulse */

	/** general interface information **/
	virtual String get_name() const;
	virtual uint32_t get_capabilities() const;

	bool is_primary();
	void set_primary(bool p_is_primary);

	virtual bool is_initialized() const; /* returns true if we've initialized this interface */
	virtual bool initialize();	 /* initialize this interface, if this has an HMD it becomes the
										primary interface */
	virtual void uninitialize(); /* deinitialize this interface */

	/** specific to VR **/
	virtual bool supports_play_area_mode(XRInterface::PlayAreaMode
			p_mode); /* query if this interface supports this play area mode */
	virtual XRInterface::PlayAreaMode get_play_area_mode() const; /* get the current play area mode */
	virtual bool set_play_area_mode(
		XRInterface::PlayAreaMode p_mode); /* change the play area mode, note that this should
											  return false if the mode is not available */
	virtual PackedVector3Array get_play_area() const; /* if available, returns an array of vectors denoting the play area the
							  player can move around in */

	/** specific to AR **/
	virtual bool get_anchor_detection_is_enabled() const;
	virtual void set_anchor_detection_is_enabled(bool p_enable);
	virtual int get_camera_feed_id();

	/** rendering and internal **/

	// These methods are called from the main thread.
	virtual Transform3D get_camera_transform(); /* returns the position of our camera, only used for updating
								   reference frame. For monoscopic this is equal to the views
								   transform, for stereoscopic this should be an average */
	virtual void process();

	// These methods can be called from both main and render thread.
	virtual Size2 get_render_target_size(); /* returns the recommended render target size per
												   eye for this device */
	virtual uint32_t get_view_count();		/* returns the view count we need (1 is monoscopic, 2 is
												   stereoscopic but can be more) */

	// These methods are called from the rendering thread.
	virtual Transform3D get_transform_for_view(
		uint32_t p_view, const Transform3D& p_cam_transform); /* get each views transform */
	virtual Projection get_projection_for_view(uint32_t p_view, double p_aspect, double p_z_near,
		double p_z_far);			 /* get each view projection matrix */
	virtual RID get_color_texture(); /* obtain color output texture (if applicable) */
	virtual RID get_depth_texture(); /* obtain depth output texture (if applicable, used for reprojection) */
	virtual RID get_velocity_texture(); /* obtain velocity output texture (if applicable, used for spacewarp) */
	virtual RID get_velocity_depth_texture();
	virtual Size2i get_velocity_target_size();
	virtual Rect2i get_render_region();

	virtual void pre_render() {}

	virtual bool pre_draw_viewport(RID p_render_target)
	{
		return true;
	} /* inform XR interface we are about to start our viewport draw process */

	virtual Vector<RenderingServerTypes::BlitToScreen> post_draw_viewport(RID p_render_target,
		const Rect2& p_screen_rect); /* inform XR interface we finished our viewport draw process */

	virtual void end_frame() {}

	/** passthrough **/

	virtual bool is_passthrough_supported() { return false; }

	virtual bool is_passthrough_enabled() { return false; }

	virtual bool start_passthrough() { return false; }

	virtual void stop_passthrough() {}

	virtual XRInterface::EnvironmentBlendMode get_environment_blend_mode() const
	{
		return XR_ENV_BLEND_MODE_OPAQUE;
	}

	virtual bool set_environment_blend_mode(EnvironmentBlendMode mode) { return false; }

	/** VRS **/
	virtual RID get_vrs_texture(); /* obtain VRS texture */

	virtual VRSTextureFormat get_vrs_texture_format() { return XR_VRS_TEXTURE_FORMAT_UNIFIED; }

	XRInterface() = default;
	~XRInterface() = default;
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

#include "core/os/os.h"
#include "core/math/vector2.h"
#include "core/io/ip.h"

/**
	The camera server is a singleton object that gives access to the various
	camera feeds that can be used as the background for our environment.
**/

class CameraFeed;
template <typename T> class TypedArray;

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

#include "core/io/net_socket.h"
#include "core/io/ip.h"

/**
	The camera server is a singleton object that gives access to the various
	camera feeds that can be used as the background for our environment.
**/

class CameraFeed : public RefCounted
{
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
	using FeedFormat = std::tuple<int, int, String, int, int, uint32_t>;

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
	virtual ~CameraFeed();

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

	virtual bool activate_feed();
	virtual void deactivate_feed();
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
class InstanceUniforms final
{
public:
	void free(RID p_self);

	void materials_start();

	inline int32_t location() const { return _location; }

	inline bool is_allocated() const { return _location != -1; }

private:
	using Item = Pair<int32_t, int32_t>;

	int32_t _location = -1;
	HashMap<String, Item> _parameters;


	void _invalidate_items();
};

class RenderingLightCuller;

namespace RendererSceneCull
{
	enum
	{
		SDFGI_MAX_CASCADES = 8,
		SDFGI_MAX_REGIONS_PER_CASCADE = 3,
		MAX_INSTANCE_PAIRS = 32,
		MAX_UPDATE_SHADOWS = 512
	};

	/* EVENT QUEUING */

	void tick();
	void pre_draw(bool p_will_draw);

	/* CAMERA API */

	enum CameraType
	{
		CAMERA_PERSPECTIVE,
		CAMERA_ORTHOGONAL,
		CAMERA_FRUSTUM
	};

	using Camera = std::tuple<CameraType, float, float, float, float, Vector2, uint32_t, bool, RID, RID, RID, Transform3D>;
	static inline Camera make_camera()
	{
		return Camera(CAMERA_PERSPECTIVE, 75.0f, 0.05f, 4000.0f, 1.0f, Vector2(), 0xFFFFFFFF, false, RID(), RID(), RID(), Transform3D());
	}

	RID camera_allocate();
	void camera_initialize(RID p_rid);

	void camera_set_perspective(RID p_camera, float p_fovy_degrees, float p_z_near, float p_z_far);
	void camera_set_orthogonal(RID p_camera, float p_size, float p_z_near, float p_z_far);
	void camera_set_frustum(
		RID p_camera, float p_size, Vector2 p_offset, float p_z_near, float p_z_far);
	void camera_set_transform(RID p_camera, const Transform3D& p_transform);
	void camera_set_cull_mask(RID p_camera, uint32_t p_layers);
	void camera_set_environment(RID p_camera, RID p_env);
	void camera_set_camera_attributes(RID p_camera, RID p_attributes);
	void camera_set_compositor(RID p_camera, RID p_compositor);
	void camera_set_use_vertical_aspect(RID p_camera, bool p_enable);
	bool is_camera(RID p_camera);

	/* OCCLUDER API */

	RID occluder_allocate();
	void occluder_initialize(RID p_occluder);
	void occluder_set_mesh(
		RID p_occluder, const PackedVector3Array& p_vertices, const PackedInt32Array& p_indices);

	/* SCENARIO API */

	struct Instance;

	using PlaneSign = Vector3i;

	_ALWAYS_INLINE_ static PlaneSign make_plane_sign(const Plane& p_plane)
	{
		return PlaneSign(
			p_plane.normal.x > 0 ? 0 : 3,
			p_plane.normal.y > 0 ? 1 : 4,
			p_plane.normal.z > 0 ? 2 : 5);
	}

	struct Frustum
	{
		Vector<Plane> planes;
		Vector<PlaneSign> plane_signs;
		const Plane* planes_ptr;
		const PlaneSign* plane_signs_ptr;
		uint32_t plane_count;

		_ALWAYS_INLINE_ Frustum() {}

		_ALWAYS_INLINE_ Frustum(const Frustum& p_frustum)
		{
			planes = p_frustum.planes;
			plane_signs = p_frustum.plane_signs;

			planes_ptr = planes.ptr();
			plane_signs_ptr = plane_signs.ptr();
			plane_count = p_frustum.plane_count;
		}

		_ALWAYS_INLINE_ void operator=(const Frustum& p_frustum)
		{
			planes = p_frustum.planes;
			plane_signs = p_frustum.plane_signs;

			planes_ptr = planes.ptr();
			plane_signs_ptr = plane_signs.ptr();
			plane_count = p_frustum.plane_count;
		}

		_ALWAYS_INLINE_ Frustum(const Vector<Plane>& p_planes)
		{
			planes = p_planes;
			planes_ptr = planes.ptrw();
			plane_count = planes.size();
			for (int i = 0; i < planes.size(); i++) {
				plane_signs.push_back(make_plane_sign(p_planes[i]));
			}

			plane_signs_ptr = plane_signs.ptr();
		}
	};

	struct InstanceBounds
	{
		// Efficiently store instance bounds.
		// Because bounds checking is performed first,
		// keep it separated from data.

		real_t bounds[6];

		_ALWAYS_INLINE_ InstanceBounds() {}

		_ALWAYS_INLINE_ InstanceBounds(const AABB& p_aabb)
		{
			bounds[0] = p_aabb.position.x;
			bounds[1] = p_aabb.position.y;
			bounds[2] = p_aabb.position.z;
			bounds[3] = p_aabb.position.x + p_aabb.size.x;
			bounds[4] = p_aabb.position.y + p_aabb.size.y;
			bounds[5] = p_aabb.position.z + p_aabb.size.z;
		}

		_ALWAYS_INLINE_ bool in_frustum(const Frustum& p_frustum) const
		{
			// This is not a full SAT check and the possibility of false positives exist,
			// but the tradeoff vs performance is still very good.

			for (uint32_t i = 0; i < p_frustum.plane_count; i++) {
				Vector3 min(bounds[p_frustum.plane_signs_ptr[i].x],
					bounds[p_frustum.plane_signs_ptr[i].y],
					bounds[p_frustum.plane_signs_ptr[i].z]);

				if (p_frustum.planes_ptr[i].distance_to(min) >= 0.0) {
					return false;
				}
			}

			return true;
		}

		_ALWAYS_INLINE_ bool in_aabb(const AABB& p_aabb) const
		{
			Vector3 end = p_aabb.position + p_aabb.size;

			if (bounds[0] >= end.x) {
				return false;
			}
			if (bounds[3] <= p_aabb.position.x) {
				return false;
			}
			if (bounds[1] >= end.y) {
				return false;
			}
			if (bounds[4] <= p_aabb.position.y) {
				return false;
			}
			if (bounds[2] >= end.z) {
				return false;
			}
			if (bounds[5] <= p_aabb.position.z) {
				return false;
			}

			return true;
		}
	};

	struct InstanceBaseData;

	struct InstanceData
	{
		// Store instance pointer as well as common instance processing information,
		// to make processing more cache friendly.
		enum Flags : uint32_t
		{
			FLAG_BASE_TYPE_MASK = 0xFF,
			FLAG_CAST_SHADOWS = (1 << 8),
			FLAG_CAST_SHADOWS_ONLY = (1 << 9),
			FLAG_REDRAW_IF_VISIBLE = (1 << 10),
			FLAG_GEOM_LIGHTING_DIRTY = (1 << 11),
			FLAG_GEOM_REFLECTION_DIRTY = (1 << 12),
			FLAG_GEOM_DECAL_DIRTY = (1 << 13),
			FLAG_GEOM_VOXEL_GI_DIRTY = (1 << 14),
			FLAG_LIGHTMAP_CAPTURE = (1 << 15),
			FLAG_USES_BAKED_LIGHT = (1 << 16),
			FLAG_USES_MESH_INSTANCE = (1 << 17),
			FLAG_REFLECTION_PROBE_DIRTY = (1 << 18),
			FLAG_IGNORE_OCCLUSION_CULLING = (1 << 19),
			FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK =
				(3 << 20), // 2 bits, overlaps with the other vis. dependency flags
			FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE = (1 << 20),
			FLAG_VISIBILITY_DEPENDENCY_HIDDEN = (1 << 21),
			FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN = (1 << 22),
			FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY = (1 << 23),
			FLAG_IGNORE_ALL_CULLING = (1 << 24),
		};

		uint32_t flags = 0;
		uint32_t layer_mask = 0; // for fast layer-mask discard
		RID base_rid;

		union
		{
			uint64_t instance_data_rid;
			RenderGeometryInstance* instance_geometry;
			InstanceBaseData* visibility_notifier = nullptr;
		};

		Instance* instance = nullptr;
		int32_t parent_array_index = -1;
		int32_t visibility_index = -1;

		// Each time occlusion culling determines an instance is visible,
		// set this to occlusion_frame plus some delay.
		// Once the timeout is reached, allow the instance to be occlusion culled.
		// This creates a delay for occlusion culling, which prevents flickering
		// when jittering the raster occlusion projection.
		uint64_t occlusion_timeout = 0;
	};

	using InstanceVisibilityData = std::tuple<uint64_t, int32_t, RSE::VisibilityRangeFadeMode, Vector3, Instance*, float, float, float, float, float>;
	inline InstanceVisibilityData make_instance_visibility_data()
	{
		return InstanceVisibilityData(0, -1, RSE::VISIBILITY_RANGE_FADE_DISABLED, Vector3(), nullptr, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
	}

	void _instance_queue_update(
		Instance* p_instance, bool p_update_aabb, bool p_update_dependencies = false);
	void _unpair_instance(Instance* p_instance);
	void instance_set_base(RID p_instance, RID p_base);
	void instance_set_surface_override_material(RID p_instance, int p_surface, RID p_material);
	void instance_attach_skeleton(RID p_instance, RID p_skeleton);
	void instance_geometry_set_material_override(RID p_instance, RID p_material);
	void instance_geometry_set_material_overlay(RID p_instance, RID p_material);

class _WARN_UNUSED_ VisibilityArray {
	PagedArray<InstanceVisibilityData> array;
	LocalVector<uint64_t> bin_limits;

	// Implement if elements need to keep track of their own index in the array.
	_FORCE_INLINE_ void _update_idx(InstanceVisibilityData &r_element, uint64_t p_idx);

	_FORCE_INLINE_ void _swap(uint64_t p_a, uint64_t p_b) {
		SWAP(array[p_a], array[p_b]);
		_update_idx(array[p_a], p_a);
		_update_idx(array[p_b], p_b);
	}

public:
	uint64_t insert(InstanceVisibilityData &p_element, uint64_t p_bin) {
		array.push_back(p_element);
		uint64_t new_idx = array.size() - 1;
		_update_idx(p_element, new_idx);
		bin_limits[0] = new_idx;
		if (p_bin != 0) {
			new_idx = move(new_idx, p_bin);
		}
		return new_idx;
	}

	uint64_t move(uint64_t p_idx, uint64_t p_bin) {
		ERR_FAIL_UNSIGNED_INDEX_V(p_idx, array.size(), -1);

		uint64_t current_bin = bin_limits.size() - 1;
		while (p_idx > bin_limits[current_bin]) {
			current_bin--;
		}

		if (p_bin == current_bin) {
			return p_idx;
		}

		uint64_t current_idx = p_idx;
		if (p_bin > current_bin) {
			while (p_bin > current_bin) {
				uint64_t swap_idx = 0;

				if (current_bin == bin_limits.size() - 1) {
					bin_limits.push_back(0);
				} else {
					bin_limits[current_bin + 1]++;
					swap_idx = bin_limits[current_bin + 1];
				}

				if (current_idx != swap_idx) {
					_swap(current_idx, swap_idx);
					current_idx = swap_idx;
				}

				current_bin++;
			}
		} else {
			while (p_bin < current_bin) {
				uint64_t swap_idx = bin_limits[current_bin];

				if (current_idx != swap_idx) {
					_swap(current_idx, swap_idx);
				}

				if (current_bin == bin_limits.size() - 1 && bin_limits[current_bin] == 0) {
					bin_limits.resize(bin_limits.size() - 1);
				} else {
					bin_limits[current_bin]--;
				}
				current_idx = swap_idx;
				current_bin--;
			}
		}

		return current_idx;
	}

	void remove_at(uint64_t p_idx) {
		ERR_FAIL_UNSIGNED_INDEX(p_idx, array.size());
		uint64_t new_idx = move(p_idx, 0);
		uint64_t swap_idx = array.size() - 1;

		if (new_idx != swap_idx) {
			_swap(new_idx, swap_idx);
		}

		if (bin_limits[0] > 0) {
			bin_limits[0]--;
		}

		array.pop_back();
	}

	void set_page_pool(PagedArrayPool<InstanceVisibilityData> *p_page_pool) {
		array.set_page_pool(p_page_pool);
	}

	_FORCE_INLINE_ const InstanceVisibilityData &operator[](uint64_t p_index) const {
		return array[p_index];
	}

	_FORCE_INLINE_ InstanceVisibilityData &operator[](uint64_t p_index) {
		return array[p_index];
	}

	int get_bin_count() {
		if (array.size() == 0) {
			return 0;
		}
		return bin_limits.size();
	}

	int get_bin_start(int p_bin) {
		ERR_FAIL_COND_V(p_bin >= get_bin_count(), ~0U);
		if ((unsigned int)p_bin == bin_limits.size() - 1) {
			return 0;
		}
		return bin_limits[p_bin + 1] + 1;
	}

	int get_bin_size(int p_bin) {
		ERR_FAIL_COND_V(p_bin >= get_bin_count(), 0);
		if ((unsigned int)p_bin == bin_limits.size() - 1) {
			return bin_limits[p_bin] + 1;
		}
		return bin_limits[p_bin] - bin_limits[p_bin + 1];
	}

	void reset() {
		array.reset();
		bin_limits.clear();
		bin_limits.push_back(0);
	}

	VisibilityArray() {
		bin_limits.push_back(0);
	}

	virtual ~VisibilityArray() {
		reset();
	}
};

	struct Scenario
	{
		enum IndexerType
		{
			INDEXER_GEOMETRY, // for geometry
			INDEXER_VOLUMES,  // for everything else
			INDEXER_MAX
		};

		DynamicBVH indexers[INDEXER_MAX];

		RID self;

		List<Instance*> directional_lights;
		RID environment;
		RID fallback_environment;
		RID camera_attributes;
		RID compositor;
		RID reflection_probe_shadow_atlas;
		RID reflection_atlas;
		uint64_t used_viewport_visibility_bits;
		HashMap<RID, uint64_t> viewport_visibility_masks;

		SelfList<Instance>::List instances;

		LocalVector<RID> dynamic_lights;

		PagedArray<InstanceBounds> instance_aabbs;
		PagedArray<InstanceData> instance_data;
		VisibilityArray instance_visibility;

		Scenario()
		{
			indexers[INDEXER_GEOMETRY].set_index(INDEXER_GEOMETRY);
			indexers[INDEXER_VOLUMES].set_index(INDEXER_VOLUMES);
			used_viewport_visibility_bits = 0;
		}
	};

	void _instance_pair(Instance* p_A, Instance* p_B);
	void _instance_unpair(Instance* p_A, Instance* p_B);

	void _instance_update_mesh_instance(Instance* p_instance);

	RID scenario_allocate();
	void scenario_initialize(RID p_rid);

	void scenario_set_environment(RID p_scenario, RID p_environment);
	void scenario_set_camera_attributes(RID p_scenario, RID p_attributes);
	void scenario_set_fallback_environment(RID p_scenario, RID p_environment);
	void scenario_set_compositor(RID p_scenario, RID p_compositor);
	void scenario_set_reflection_atlas_size(
		RID p_scenario, int p_reflection_size, int p_reflection_count);
	bool is_scenario(RID p_scenario);
	RID scenario_get_environment(RID p_scenario);
	void scenario_add_viewport_visibility_mask(RID p_scenario, RID p_viewport);
	void scenario_remove_viewport_visibility_mask(RID p_scenario, RID p_viewport);

	/* INSTANCING API */

	struct InstancePair
	{
		Instance* a = nullptr;
		Instance* b = nullptr;
		SelfList<InstancePair> list_a;
		SelfList<InstancePair> list_b;

		InstancePair() : list_a(this), list_b(this) {}
	};

	struct InstanceBaseData
	{
		using LightCache = std::tuple<RSE::LightType, Transform3D, Color, float, float, float, float, float, float, float, bool, RSE::LightDirectionalSkyMode, Vector2, bool, RID>;

		// Shared fields across instance base types
		Instance* owner = nullptr;
		RID instance;
		uint32_t cull_mask = 0xFFFFFFFF;
		HashSet<Instance*> geometries;
		HashSet<Instance*> lights;

		// Geometry data
		RenderGeometryInstance* geometry_instance = nullptr;
		bool can_cast_shadows = true;
		bool material_is_animated = true;
		uint32_t projector_count = 0;
		uint32_t softshadow_count = 0;
		HashSet<Instance*> decals;
		HashSet<Instance*> reflection_probes;
		HashSet<Instance*> voxel_gi_instances;
		HashSet<Instance*> lightmap_captures;

		// Reflection probe data
		SelfList<InstanceBaseData> update_list;
		int render_step = -1;

		// Fog volume data
		bool is_global = false;

		// Visibility notifier data
		bool just_visible = false;
		uint64_t visible_in_frame = 0;
		RID base;
		SelfList<InstanceBaseData> list_element;

		// Light data
		uint64_t last_version = 0;
		List<Instance*>::Element* D = nullptr; // directional light in scenario
		bool uses_projector = false;
		bool uses_softshadow = false;
		Instance* baked_light = nullptr;
		RSE::LightBakeMode bake_mode = RSE::LIGHT_BAKE_DISABLED;
		uint32_t max_sdfgi_cascade = 2;

		// VoxelGI data
		HashSet<Instance*> dynamic_geometries;
		Vector<LightCache> light_cache;
		Vector<RID> light_instances;
		RID probe_instance;
		bool invalid = true;
		uint32_t base_version = 0;
		SelfList<InstanceBaseData> update_element;

		// Lightmap data
		HashSet<Instance*> users;

	private:
		// Instead of a single dirty flag, we maintain a count
		// so that we can detect lights that are being made dirty
		// each frame, and switch on tighter caster culling.
		int32_t shadow_dirty_count = 1;

		uint32_t light_update_frame_id = UINT32_MAX;
		bool light_intersects_multiple_cameras = false;
		uint32_t light_intersects_multiple_cameras_timeout_frame_id = UINT32_MAX;

	public:
		bool is_shadow_dirty() const { return shadow_dirty_count != 0; }

		void make_shadow_dirty() { shadow_dirty_count = light_intersects_multiple_cameras ? 1 : 2; }

		void detect_light_intersects_multiple_cameras(uint32_t p_frame_id)
		{
			if (p_frame_id == light_update_frame_id) {
				light_intersects_multiple_cameras = true;
				light_intersects_multiple_cameras_timeout_frame_id = p_frame_id + 60;
			}
			else {
				if (light_intersects_multiple_cameras &&
					(p_frame_id >= light_intersects_multiple_cameras_timeout_frame_id)) {
					light_intersects_multiple_cameras = false;
					light_intersects_multiple_cameras_timeout_frame_id = UINT32_MAX;
				}
			}
			light_update_frame_id = p_frame_id;
		}

		void decrement_shadow_dirty()
		{
			shadow_dirty_count--;
			DEV_ASSERT(shadow_dirty_count >= 0);
		}

		// Shadow updates can either full (everything in the shadow volume)
		// or closely culled to the camera frustum.
		bool is_shadow_update_full() const { return shadow_dirty_count == 0; }

		InstanceBaseData() : update_list(this), list_element(this), update_element(this) {}
		~InstanceBaseData() = default;
	};

	struct Instance
	{
		RSE::InstanceType base_type;
		RID base;

		RID skeleton;
		RID material_override;
		RID material_overlay;

		RID mesh_instance; // only used for meshes and when skeleton/blendshapes exist

		Transform3D transform;
		bool teleported = false;

		float lod_bias;

		bool ignore_occlusion_culling;
		bool ignore_all_culling;

		Vector<RID> materials;

		RSE::ShadowCastingSetting cast_shadows;

		uint32_t layer_mask;
		// Fit in 32 bits.
		bool mirror : 1;
		bool receive_shadows : 1;
		bool visible : 1;
		bool baked_light : 1; // This flag is only to know if it actually did use baked light.
		bool dynamic_gi : 1;  // Same as above for dynamic objects.
		bool redraw_if_visible : 1;

		Instance* lightmap = nullptr;
		Rect2 lightmap_uv_scale;
		int lightmap_slice_index;
		uint32_t lightmap_cull_index;
		Vector<Color> lightmap_sh; // spherical harmonic

		AABB aabb;
		AABB transformed_aabb;
		AABB prev_transformed_aabb;

		InstanceUniforms instance_uniforms;

		//

		RID self;
		// scenario stuff
		DynamicBVH::ID indexer_id = nullptr;
		int32_t array_index = -1;
		int32_t visibility_index = -1;
		float visibility_range_begin = 0.0f;
		float visibility_range_end = 0.0f;
		float visibility_range_begin_margin = 0.0f;
		float visibility_range_end_margin = 0.0f;
		RSE::VisibilityRangeFadeMode visibility_range_fade_mode =
			RSE::VISIBILITY_RANGE_FADE_DISABLED;
		Instance* visibility_parent = nullptr;
		HashSet<Instance*> visibility_dependencies;
		uint32_t visibility_dependencies_depth = 0;
		float transparency = 0.0f;
		Scenario* scenario = nullptr;
		SelfList<Instance> scenario_item;

		// aabb stuff
		bool update_aabb;
		bool update_dependencies;

		SelfList<Instance> update_item;

		AABB* custom_aabb = nullptr; // <Zylann> would using aabb directly with a bool be better?
		float extra_margin;

		// sorting
		float sorting_offset = 0.0;
		bool use_aabb_center = true;

		Vector<Color> lightmap_target_sh; // target is used for incrementally changing the SH over
										  // time, this avoids pops in some corner cases and when
										  // going interior <-> exterior

		uint64_t last_frame_pass;

		uint64_t version; // changes to this, and changes to base increase version

		InstanceBaseData* base_data = nullptr;

		SelfList<InstancePair>::List pairs;
		uint64_t pair_check;

		DependencyTracker dependency_tracker;

		static void dependency_changed(
			Dependency::DependencyChangedNotification p_notification, DependencyTracker* tracker)
		{
			Instance* instance = (Instance*)tracker->userdata;
			switch (p_notification) {
			case Dependency::DEPENDENCY_CHANGED_SKELETON_DATA:
			case Dependency::DEPENDENCY_CHANGED_SKELETON_BONES:
			case Dependency::DEPENDENCY_CHANGED_AABB: {
				RendererSceneCull::_instance_queue_update(instance, true, false);

			} break;
			case Dependency::DEPENDENCY_CHANGED_MULTIMESH_VISIBLE_INSTANCES:
			case Dependency::DEPENDENCY_CHANGED_MATERIAL: {
				RendererSceneCull::_instance_queue_update(instance, false, true);
			} break;
			case Dependency::DEPENDENCY_CHANGED_MESH:
			case Dependency::DEPENDENCY_CHANGED_PARTICLES:
			case Dependency::DEPENDENCY_CHANGED_MULTIMESH:
			case Dependency::DEPENDENCY_CHANGED_DECAL:
			case Dependency::DEPENDENCY_CHANGED_LIGHT: {
				RendererSceneCull::_instance_queue_update(instance, true, true);
			} break;
			case Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE:
			case Dependency::DEPENDENCY_CHANGED_LIGHT_SOFT_SHADOW_AND_PROJECTOR:
			case Dependency::DEPENDENCY_CHANGED_CULL_MASK: {
				// requires repairing
				if (instance->indexer_id != nullptr) {
					RendererSceneCull::_unpair_instance(instance);
					RendererSceneCull::_instance_queue_update(instance, true, true);
				}

			} break;
			default: {
				// Ignored notifications.
			} break;
			}
		}

		static void dependency_deleted(const RID& p_dependency, DependencyTracker* tracker)
		{
			Instance* instance = (Instance*)tracker->userdata;

			if (p_dependency == instance->base) {
				RendererSceneCull::instance_set_base(instance->self, RID());
			}
			else if (p_dependency == instance->skeleton) {
				RendererSceneCull::instance_attach_skeleton(instance->self, RID());
			}
			else {
				// It's possible the same material is used in multiple slots,
				// so we check whether we need to clear them all.
				if (p_dependency == instance->material_override) {
					RendererSceneCull::instance_geometry_set_material_override(instance->self, RID());
				}
				if (p_dependency == instance->material_overlay) {
					RendererSceneCull::instance_geometry_set_material_overlay(instance->self, RID());
				}
				for (int i = 0; i < instance->materials.size(); i++) {
					if (p_dependency == instance->materials[i]) {
						RendererSceneCull::instance_set_surface_override_material(instance->self, i, RID());
					}
				}
				if (instance->base_type == RSE::INSTANCE_PARTICLES) {
					RID particle_material =
						RendererParticlesStorage::particles_get_process_material(instance->base);
					if (p_dependency == particle_material) {
						RendererParticlesStorage::particles_set_process_material(
							instance->base, RID());
					}
				}

				// Even if no change is made we still need to call `_instance_queue_update`.
				// This dependency could also be a result of the freed material being used
				// by the mesh this mesh instance uses.
				RendererSceneCull::_instance_queue_update(instance, false, true);
			}
		}

		Instance() : scenario_item(this), update_item(this)
		{
			base_type = RSE::INSTANCE_NONE;
			cast_shadows = RSE::SHADOW_CASTING_SETTING_ON;
			receive_shadows = true;
			visible = true;
			layer_mask = 1;
			baked_light = true;
			dynamic_gi = false;
			redraw_if_visible = false;

			lightmap_slice_index = 0;
			lightmap = nullptr;
			lightmap_cull_index = 0;
			lod_bias = 1.0;
			ignore_occlusion_culling = false;
			ignore_all_culling = false;

			scenario = nullptr;

			update_aabb = false;
			update_dependencies = false;

			extra_margin = 0;

			visible = true;

			visibility_range_begin = 0;
			visibility_range_end = 0;
			visibility_range_begin_margin = 0;
			visibility_range_end_margin = 0;

			last_frame_pass = 0;
			version = 1;
			base_data = nullptr;

			custom_aabb = nullptr;

			pair_check = 0;
			array_index = -1;

			dependency_tracker.userdata = this;
			dependency_tracker.changed_callback = dependency_changed;
			dependency_tracker.deleted_callback = dependency_deleted;
		}

		~Instance()
		{
			if (base_data) {
				memdelete(base_data);
			}
			if (custom_aabb) {
				memdelete(custom_aabb);
			}
		}
	};

	_FORCE_INLINE_ void VisibilityArray::_update_idx(InstanceVisibilityData &r_element, uint64_t p_idx) {
		std::get<4>(r_element)->visibility_index = p_idx;
		if (std::get<4>(r_element)->scenario && std::get<4>(r_element)->array_index != -1) {
			std::get<4>(r_element)->scenario->instance_data[std::get<4>(r_element)->array_index].visibility_index = p_idx;
		}
	}

	struct InstanceCullResult
	{
		PagedArray<RenderGeometryInstance*> geometry_instances;
		PagedArray<Instance*> lights;
		PagedArray<RID> light_instances;
		PagedArray<RID> lightmaps;
		PagedArray<RID> reflections;
		PagedArray<RID> decals;
		PagedArray<RID> voxel_gi_instances;
		PagedArray<RID> mesh_instances;
		PagedArray<RID> fog_volumes;


		PagedArray<RenderGeometryInstance*>
			sdfgi_region_geometry_instances[SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE];
		PagedArray<RID> sdfgi_cascade_lights[SDFGI_MAX_CASCADES];

		void clear()
		{
			geometry_instances.clear();
			lights.clear();
			light_instances.clear();
			lightmaps.clear();
			reflections.clear();
			decals.clear();
			voxel_gi_instances.clear();
			mesh_instances.clear();
			fog_volumes.clear();

			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].clear();
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].clear();
			}
		}

		void reset()
		{
			geometry_instances.reset();
			lights.reset();
			light_instances.reset();
			lightmaps.reset();
			reflections.reset();
			decals.reset();
			voxel_gi_instances.reset();
			mesh_instances.reset();
			fog_volumes.reset();

			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].reset();
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].reset();
			}
		}

		void append_from(InstanceCullResult& p_cull_result)
		{
			geometry_instances.merge_unordered(p_cull_result.geometry_instances);
			lights.merge_unordered(p_cull_result.lights);
			light_instances.merge_unordered(p_cull_result.light_instances);
			lightmaps.merge_unordered(p_cull_result.lightmaps);
			reflections.merge_unordered(p_cull_result.reflections);
			decals.merge_unordered(p_cull_result.decals);
			voxel_gi_instances.merge_unordered(p_cull_result.voxel_gi_instances);
			mesh_instances.merge_unordered(p_cull_result.mesh_instances);
			fog_volumes.merge_unordered(p_cull_result.fog_volumes);


			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].merge_unordered(
					p_cull_result.sdfgi_region_geometry_instances[i]);
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].merge_unordered(p_cull_result.sdfgi_cascade_lights[i]);
			}
		}

		void init(PagedArrayPool<RID>* p_rid_pool,
			PagedArrayPool<RenderGeometryInstance*>* p_geometry_instance_pool,
			PagedArrayPool<Instance*>* p_instance_pool)
		{
			geometry_instances.set_page_pool(p_geometry_instance_pool);
			light_instances.set_page_pool(p_rid_pool);
			lights.set_page_pool(p_instance_pool);
			lightmaps.set_page_pool(p_rid_pool);
			reflections.set_page_pool(p_rid_pool);
			decals.set_page_pool(p_rid_pool);
			voxel_gi_instances.set_page_pool(p_rid_pool);
			mesh_instances.set_page_pool(p_rid_pool);
			fog_volumes.set_page_pool(p_rid_pool);

			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].set_page_pool(p_geometry_instance_pool);
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].set_page_pool(p_rid_pool);
			}
		}
	};

	RID instance_allocate();
	void instance_initialize(RID p_rid);

	void instance_set_base(RID p_instance, RID p_base);
	void instance_set_scenario(RID p_instance, RID p_scenario);
	void instance_set_layer_mask(RID p_instance, uint32_t p_mask);
	void instance_set_pivot_data(RID p_instance, float p_sorting_offset, bool p_use_aabb_center);
	void instance_set_transform(RID p_instance, const Transform3D& p_transform);
	void instance_set_blend_shape_weight(RID p_instance, int p_shape, float p_weight);
	void instance_set_surface_override_material(RID p_instance, int p_surface, RID p_material);
	void instance_set_visible(RID p_instance, bool p_visible);
	void instance_geometry_set_transparency(RID p_instance, float p_transparency);

	void instance_teleport(RID p_instance);

	void instance_set_custom_aabb(RID p_instance, AABB p_aabb);

	void instance_attach_skeleton(RID p_instance, RID p_skeleton);

	void instance_set_extra_visibility_margin(RID p_instance, real_t p_margin);

	void instance_set_visibility_parent(RID p_instance, RID p_parent_instance);

	void instance_set_ignore_culling(RID p_instance, bool p_enabled);

	bool _update_instance_visibility_depth(Instance* p_instance);
	void _update_instance_visibility_dependencies(Instance* p_instance);

	void instance_geometry_set_flag(RID p_instance, RSE::InstanceFlags p_flags, bool p_enabled);
	void instance_geometry_set_cast_shadows_setting(
		RID p_instance, RSE::ShadowCastingSetting p_shadow_casting_setting);
	void instance_geometry_set_material_override(RID p_instance, RID p_material);
	void instance_geometry_set_material_overlay(RID p_instance, RID p_material);

	void instance_geometry_set_visibility_range(RID p_instance, float p_min, float p_max,
		float p_min_margin, float p_max_margin, RSE::VisibilityRangeFadeMode p_fade_mode);

	void instance_geometry_set_lightmap(
		RID p_instance, RID p_lightmap, const Rect2& p_lightmap_uv_scale, int p_slice_index);
	void instance_geometry_set_lod_bias(RID p_instance, float p_lod_bias);

	void mesh_generate_pipelines(RID p_mesh, bool p_background_compilation);
	uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);

	_FORCE_INLINE_ void _update_instance(Instance* p_instance);
	_FORCE_INLINE_ void _update_instance_aabb(Instance* p_instance);
	_FORCE_INLINE_ void _update_instance_lightmap_captures(Instance* p_instance);
	void _unpair_instance(Instance* p_instance);

	void _light_instance_setup_directional_shadow(int p_shadow_index, Instance* p_instance,
		const Transform3D p_cam_transform, const Projection& p_cam_projection,
		bool p_cam_orthogonal, bool p_cam_vaspect);

	_FORCE_INLINE_ bool _light_instance_update_shadow(Instance* p_instance,
		const Transform3D p_cam_transform, const Projection& p_cam_projection,
		bool p_cam_orthogonal, bool p_cam_vaspect, RID p_shadow_atlas, Scenario* p_scenario,
		float p_screen_mesh_lod_threshold, uint32_t p_visible_layers = 0xFFFFFF);

	RID _render_get_environment(RID p_camera, RID p_scenario);
	RID _render_get_compositor(RID p_camera, RID p_scenario);

	using ShadowCascade = std::tuple<Frustum, Projection, Transform3D, real_t, real_t, real_t, real_t, real_t, Vector2>;
	using DirectionalShadow = std::tuple<RID, uint32_t, std::array<ShadowCascade, RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES>, uint32_t>;

	template <bool p_fade_check>
	_FORCE_INLINE_ int _visibility_range_check(
		InstanceVisibilityData& r_vis_data, const Vector3& p_camera_pos, uint64_t p_viewport_mask);

	void _scene_particles_set_view_axis(
		RID p_particles, const Vector3& p_axis, const Vector3& p_up_axis);

	bool _render_reflection_probe_step(Instance* p_instance, int p_step);

	void render_empty_scene(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_scenario,
		RID p_shadow_atlas, float p_window_output_max_value);

	void render_camera(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_camera,
		RID p_scenario, RID p_viewport, Size2 p_viewport_size, uint32_t p_jitter_phase_count,
		float p_screen_mesh_lod_threshold, RID p_shadow_atlas, Ref<XRInterface>& p_xr_interface,
		float p_window_output_max_value, RenderingServerTypes::RenderInfo* r_render_info = nullptr);

	void render_particle_colliders();
	void render_probes();

	struct Data
	{
		RendererSceneRender* scene_render = nullptr;
		uint64_t render_pass = 0;

		RID_Owner<Camera, true> camera_owner;

		PagedArrayPool<InstanceBounds> instance_aabb_page_pool;
		PagedArrayPool<InstanceData> instance_data_page_pool;
		PagedArrayPool<InstanceVisibilityData> instance_visibility_data_page_pool;

		int indexer_update_iterations = 0;
		RID_Owner<Scenario, true> scenario_owner;

		PagedAllocator<InstancePair> pair_allocator;
		SelfList<Instance>::List _instance_update_list;
		SelfList<InstanceBaseData>::List reflection_probe_render_list;

		SpinLock visible_notifier_list_lock;
		SelfList<InstanceBaseData>::List visible_notifier_list;
		SelfList<InstanceBaseData>::List voxel_gi_update_list;

		uint64_t pair_pass = 1;
		HashSet<Instance*> heightfield_particle_colliders_update_list;

		PagedArrayPool<Instance*> instance_cull_page_pool;
		PagedArrayPool<RenderGeometryInstance*> geometry_instance_cull_page_pool;
		PagedArrayPool<RID> rid_cull_page_pool;

		PagedArray<Instance*> instance_cull_result;
		PagedArray<Instance*> instance_shadow_cull_result;

		InstanceCullResult scene_cull_result;
		LocalVector<InstanceCullResult> scene_cull_result_threads;

		RendererSceneRender::RenderShadowData render_shadow_data[MAX_UPDATE_SHADOWS];
		uint32_t max_shadows_used = 0;

		RendererSceneRender::RenderSDFGIData
			render_sdfgi_data[SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE];
		RendererSceneRender::RenderSDFGIUpdateData sdfgi_update_data;

		uint32_t thread_cull_threshold = 200;

		RID_Owner<Instance, true> instance_owner{65536, 4194304};

		uint32_t geometry_instance_pair_mask = 0;

		LocalVector<Vector2> camera_jitter_array;
		RenderingLightCuller* light_culler = nullptr;

		DirectionalShadow cull_shadows[RendererSceneRender::MAX_DIRECTIONAL_LIGHTS];
		uint32_t cull_shadow_count = 0;
		SpinLock cull_lock;
		Frustum cull_frustum;
		bool interpolation_enabled = false;
	};

	inline Data* data = nullptr;

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }
	_FORCE_INLINE_ RendererSceneRender* get_scene_render()
	{
		return data ? data->scene_render : nullptr;
	}

	inline void voxel_gi_set_quality(RSE::VoxelGIQuality p_arg1) { if (data && data->scene_render) { data->scene_render->voxel_gi_set_quality(p_arg1); } }

	/* SKY API */

	inline RID sky_allocate() { ERR_FAIL_COND_V(!data || !data->scene_render, RID()); return data->scene_render->sky_allocate(); }
	inline void sky_initialize(RID p_arg1) { if (data && data->scene_render) { data->scene_render->sky_initialize(p_arg1); } }

	inline void sky_set_radiance_size(RID p_arg1, int p_arg2) { if (data && data->scene_render) { data->scene_render->sky_set_radiance_size(p_arg1, p_arg2); } }
	inline void sky_set_mode(RID p_arg1, RSE::SkyMode p_arg2) { if (data && data->scene_render) { data->scene_render->sky_set_mode(p_arg1, p_arg2); } }
	inline void sky_set_material(RID p_arg1, RID p_arg2) { if (data && data->scene_render) { data->scene_render->sky_set_material(p_arg1, p_arg2); } }
	inline Ref<Image> sky_bake_panorama(RID p_arg1, float p_arg2, bool p_arg3, const Size2i& p_arg4) { ERR_FAIL_COND_V(!data || !data->scene_render, Ref<Image>()); return data->scene_render->sky_bake_panorama(p_arg1, p_arg2, p_arg3, p_arg4); }

	// Compositor effect

	inline RID compositor_effect_allocate() { return RendererSceneRender::compositor_effect_allocate(); }
	inline void compositor_effect_initialize(RID p_arg1) { RendererSceneRender::compositor_effect_initialize(p_arg1); }

	inline bool is_compositor_effect(RID p_arg1) { return RendererSceneRender::is_compositor_effect(p_arg1); }

	inline void compositor_effect_set_enabled(RID p_arg1, bool p_arg2) { RendererSceneRender::compositor_effect_set_enabled(p_arg1, p_arg2); }
	inline void compositor_effect_set_flag(RID p_arg1, RSE::CompositorEffectFlags p_arg2, bool p_arg3) { RendererSceneRender::compositor_effect_set_flag(p_arg1, p_arg2, p_arg3); }

	// Compositor

	inline RID compositor_allocate() { return RendererSceneRender::compositor_allocate(); }
	inline void compositor_initialize(RID p_arg1) { RendererSceneRender::compositor_initialize(p_arg1); }

	inline bool is_compositor(RID p_arg1) { return RendererSceneRender::is_compositor(p_arg1); }

	// Environment

	inline RID environment_allocate() { return RendererSceneRender::environment_allocate(); }
	inline void environment_initialize(RID p_arg1) { RendererSceneRender::environment_initialize(p_arg1); }

	inline bool is_environment(RID p_arg1) { return RendererSceneRender::is_environment(p_arg1); }

	// Background
	inline void environment_set_background(RID p_arg1, RSE::EnvironmentBG p_arg2) { RendererSceneRender::environment_set_background(p_arg1, p_arg2); }
	inline void environment_set_sky(RID p_arg1, RID p_arg2) { RendererSceneRender::environment_set_sky(p_arg1, p_arg2); }
	inline void environment_set_sky_custom_fov(RID p_arg1, float p_arg2) { RendererSceneRender::environment_set_sky_custom_fov(p_arg1, p_arg2); }
	inline void environment_set_sky_orientation(RID p_arg1, const Basis& p_arg2) { RendererSceneRender::environment_set_sky_orientation(p_arg1, p_arg2); }
	inline void environment_set_bg_color(RID p_arg1, const Color& p_arg2) { RendererSceneRender::environment_set_bg_color(p_arg1, p_arg2); }
	inline void environment_set_bg_energy(RID p_arg1, float p_arg2, float p_arg3) { RendererSceneRender::environment_set_bg_energy(p_arg1, p_arg2, p_arg3); }
	inline void environment_set_canvas_max_layer(RID p_arg1, int p_arg2) { RendererSceneRender::environment_set_canvas_max_layer(p_arg1, p_arg2); }
	inline void environment_set_ambient_light(RID p_arg1, const Color& p_arg2, RSE::EnvironmentAmbientSource p_arg3, float p_arg4, float p_arg5, RSE::EnvironmentReflectionSource p_arg6) { RendererSceneRender::environment_set_ambient_light(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6); }
	inline void environment_set_camera_feed_id(RID p_arg1, int p_arg2) { RendererSceneRender::environment_set_camera_feed_id(p_arg1, p_arg2); }

	inline RSE::EnvironmentBG environment_get_background(RID p_arg1) { return RendererSceneRender::environment_get_background(p_arg1); }
	inline RID environment_get_sky(RID p_arg1) { return RendererSceneRender::environment_get_sky(p_arg1); }
	inline float environment_get_sky_custom_fov(RID p_arg1) { return RendererSceneRender::environment_get_sky_custom_fov(p_arg1); }
	inline Basis environment_get_sky_orientation(RID p_arg1) { return RendererSceneRender::environment_get_sky_orientation(p_arg1); }
	inline Color environment_get_bg_color(RID p_arg1) { return RendererSceneRender::environment_get_bg_color(p_arg1); }
	inline float environment_get_bg_energy_multiplier(RID p_arg1) { return RendererSceneRender::environment_get_bg_energy_multiplier(p_arg1); }
	inline float environment_get_bg_intensity(RID p_arg1) { return RendererSceneRender::environment_get_bg_intensity(p_arg1); }
	inline int environment_get_canvas_max_layer(RID p_arg1) { return RendererSceneRender::environment_get_canvas_max_layer(p_arg1); }
	inline RSE::EnvironmentAmbientSource environment_get_ambient_source(RID p_arg1) { return RendererSceneRender::environment_get_ambient_source(p_arg1); }
	inline Color environment_get_ambient_light(RID p_arg1) { return RendererSceneRender::environment_get_ambient_light(p_arg1); }
	inline float environment_get_ambient_light_energy(RID p_arg1) { return RendererSceneRender::environment_get_ambient_light_energy(p_arg1); }
	inline float environment_get_ambient_sky_contribution(RID p_arg1) { return RendererSceneRender::environment_get_ambient_sky_contribution(p_arg1); }
	inline RSE::EnvironmentReflectionSource environment_get_reflection_source(RID p_arg1) { return RendererSceneRender::environment_get_reflection_source(p_arg1); }

	// Tonemap
	inline void environment_set_tonemap(RID p_arg1, RSE::EnvironmentToneMapper p_arg2, float p_arg3, float p_arg4) { RendererSceneRender::environment_set_tonemap(p_arg1, p_arg2, p_arg3, p_arg4); }
	inline void environment_set_tonemap_agx_contrast(RID p_arg1, float p_arg2) { RendererSceneRender::environment_set_tonemap_agx_contrast(p_arg1, p_arg2); }
	inline RSE::EnvironmentToneMapper environment_get_tone_mapper(RID p_arg1) { return RendererSceneRender::environment_get_tone_mapper(p_arg1); }
	inline float environment_get_exposure(RID p_arg1) { return RendererSceneRender::environment_get_exposure(p_arg1); }
	inline float environment_get_white(RID p_arg1, bool p_arg2, float p_arg3) { return RendererSceneRender::environment_get_white(p_arg1, p_arg2, p_arg3); }

	// Fog
	inline void environment_set_fog(RID p_arg1, bool p_arg2, const Color& p_arg3, float p_arg4, float p_arg5, float p_arg6, float p_arg7, float p_arg8, float p_arg9, float p_arg10, RSE::EnvironmentFogMode p_arg11) { RendererSceneRender::environment_set_fog(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7, p_arg8, p_arg9, p_arg10, p_arg11); }

	inline bool environment_get_fog_enabled(RID p_arg1) { return RendererSceneRender::environment_get_fog_enabled(p_arg1); }
	inline Color environment_get_fog_light_color(RID p_arg1) { return RendererSceneRender::environment_get_fog_light_color(p_arg1); }
	inline float environment_get_fog_light_energy(RID p_arg1) { return RendererSceneRender::environment_get_fog_light_energy(p_arg1); }
	inline float environment_get_fog_sun_scatter(RID p_arg1) { return RendererSceneRender::environment_get_fog_sun_scatter(p_arg1); }
	inline float environment_get_fog_density(RID p_arg1) { return RendererSceneRender::environment_get_fog_density(p_arg1); }
	inline float environment_get_fog_sky_affect(RID p_arg1) { return RendererSceneRender::environment_get_fog_sky_affect(p_arg1); }
	inline float environment_get_fog_height(RID p_arg1) { return RendererSceneRender::environment_get_fog_height(p_arg1); }
	inline float environment_get_fog_height_density(RID p_arg1) { return RendererSceneRender::environment_get_fog_height_density(p_arg1); }
	inline float environment_get_fog_aerial_perspective(RID p_arg1) { return RendererSceneRender::environment_get_fog_aerial_perspective(p_arg1); }
	inline RSE::EnvironmentFogMode environment_get_fog_mode(RID p_arg1) { return RendererSceneRender::environment_get_fog_mode(p_arg1); }

	inline void environment_set_volumetric_fog_volume_size(int p_arg1, int p_arg2) { if (data && data->scene_render) { data->scene_render->environment_set_volumetric_fog_volume_size(p_arg1, p_arg2); } }
	inline void environment_set_volumetric_fog_filter_active(bool p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_volumetric_fog_filter_active(p_arg1); } }

	// Depth Fog
	inline void environment_set_fog_depth(RID p_arg1, float p_arg2, float p_arg3, float p_arg4) { RendererSceneRender::environment_set_fog_depth(p_arg1, p_arg2, p_arg3, p_arg4); }
	inline float environment_get_fog_depth_curve(RID p_arg1) { return RendererSceneRender::environment_get_fog_depth_curve(p_arg1); }
	inline float environment_get_fog_depth_begin(RID p_arg1) { return RendererSceneRender::environment_get_fog_depth_begin(p_arg1); }
	inline float environment_get_fog_depth_end(RID p_arg1) { return RendererSceneRender::environment_get_fog_depth_end(p_arg1); }

	// Volumentric Fog
	inline void environment_set_volumetric_fog(RID p_arg1, bool p_arg2, float p_arg3, const Color& p_arg4, const Color& p_arg5, float p_arg6, float p_arg7, float p_arg8, float p_arg9, float p_arg10, bool p_arg11, float p_arg12, float p_arg13, float p_arg14) { RendererSceneRender::environment_set_volumetric_fog(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7, p_arg8, p_arg9, p_arg10, p_arg11, p_arg12, p_arg13, p_arg14); }

	inline bool environment_get_volumetric_fog_enabled(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_enabled(p_arg1); }
	inline float environment_get_volumetric_fog_density(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_density(p_arg1); }
	inline Color environment_get_volumetric_fog_scattering(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_scattering(p_arg1); }
	inline Color environment_get_volumetric_fog_emission(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_emission(p_arg1); }
	inline float environment_get_volumetric_fog_emission_energy(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_emission_energy(p_arg1); }
	inline float environment_get_volumetric_fog_anisotropy(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_anisotropy(p_arg1); }
	inline float environment_get_volumetric_fog_length(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_length(p_arg1); }
	inline float environment_get_volumetric_fog_detail_spread(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_detail_spread(p_arg1); }
	inline float environment_get_volumetric_fog_gi_inject(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_gi_inject(p_arg1); }
	inline float environment_get_volumetric_fog_sky_affect(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_sky_affect(p_arg1); }
	inline bool environment_get_volumetric_fog_temporal_reprojection(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_temporal_reprojection(p_arg1); }
	inline float environment_get_volumetric_fog_temporal_reprojection_amount(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_temporal_reprojection_amount(p_arg1); }
	inline float environment_get_volumetric_fog_ambient_inject(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_ambient_inject(p_arg1); }

	// Glow
	inline void environment_set_glow(RID p_arg1, bool p_arg2, Vector<float> p_arg3, float p_arg4, float p_arg5, float p_arg6, float p_arg7, RSE::EnvironmentGlowBlendMode p_arg8, float p_arg9, float p_arg10, float p_arg11, float p_arg12, RID p_arg13) { RendererSceneRender::environment_set_glow(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7, p_arg8, p_arg9, p_arg10, p_arg11, p_arg12, p_arg13); }

	inline bool environment_get_glow_enabled(RID p_arg1) { return RendererSceneRender::environment_get_glow_enabled(p_arg1); }
	inline Vector<float> environment_get_glow_levels(RID p_arg1) { return RendererSceneRender::environment_get_glow_levels(p_arg1); }
	inline float environment_get_glow_intensity(RID p_arg1) { return RendererSceneRender::environment_get_glow_intensity(p_arg1); }
	inline float environment_get_glow_strength(RID p_arg1) { return RendererSceneRender::environment_get_glow_strength(p_arg1); }
	inline float environment_get_glow_bloom(RID p_arg1) { return RendererSceneRender::environment_get_glow_bloom(p_arg1); }
	inline float environment_get_glow_mix(RID p_arg1) { return RendererSceneRender::environment_get_glow_mix(p_arg1); }
	inline RSE::EnvironmentGlowBlendMode environment_get_glow_blend_mode(RID p_arg1) { return RendererSceneRender::environment_get_glow_blend_mode(p_arg1); }
	inline float environment_get_glow_hdr_bleed_threshold(RID p_arg1) { return RendererSceneRender::environment_get_glow_hdr_bleed_threshold(p_arg1); }
	inline float environment_get_glow_hdr_luminance_cap(RID p_arg1) { return RendererSceneRender::environment_get_glow_hdr_luminance_cap(p_arg1); }
	inline float environment_get_glow_hdr_bleed_scale(RID p_arg1) { return RendererSceneRender::environment_get_glow_hdr_bleed_scale(p_arg1); }
	inline float environment_get_glow_map_strength(RID p_arg1) { return RendererSceneRender::environment_get_glow_map_strength(p_arg1); }
	inline RID environment_get_glow_map(RID p_arg1) { return RendererSceneRender::environment_get_glow_map(p_arg1); }

	inline void environment_glow_set_use_bicubic_upscale(bool p_arg1) { if (data && data->scene_render) { data->scene_render->environment_glow_set_use_bicubic_upscale(p_arg1); } }

	// SSR
	inline void environment_set_ssr(RID p_arg1, bool p_arg2, int p_arg3, float p_arg4, float p_arg5, float p_arg6) { RendererSceneRender::environment_set_ssr(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6); }

	inline bool environment_get_ssr_enabled(RID p_arg1) { return RendererSceneRender::environment_get_ssr_enabled(p_arg1); }
	inline int environment_get_ssr_max_steps(RID p_arg1) { return RendererSceneRender::environment_get_ssr_max_steps(p_arg1); }
	inline float environment_get_ssr_fade_in(RID p_arg1) { return RendererSceneRender::environment_get_ssr_fade_in(p_arg1); }
	inline float environment_get_ssr_fade_out(RID p_arg1) { return RendererSceneRender::environment_get_ssr_fade_out(p_arg1); }
	inline float environment_get_ssr_depth_tolerance(RID p_arg1) { return RendererSceneRender::environment_get_ssr_depth_tolerance(p_arg1); }

	inline void environment_set_ssr_half_size(bool p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_ssr_half_size(p_arg1); } }
	inline void environment_set_ssr_roughness_quality(RSE::EnvironmentSSRRoughnessQuality p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_ssr_roughness_quality(p_arg1); } }

	// SSAO
	inline void environment_set_ssao(RID p_arg1, bool p_arg2, float p_arg3, float p_arg4, float p_arg5, float p_arg6, float p_arg7, float p_arg8, float p_arg9, float p_arg10) { RendererSceneRender::environment_set_ssao(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7, p_arg8, p_arg9, p_arg10); }

	inline bool environment_get_ssao_enabled(RID p_arg1) { return RendererSceneRender::environment_get_ssao_enabled(p_arg1); }
	inline float environment_get_ssao_radius(RID p_arg1) { return RendererSceneRender::environment_get_ssao_radius(p_arg1); }
	inline float environment_get_ssao_intensity(RID p_arg1) { return RendererSceneRender::environment_get_ssao_intensity(p_arg1); }
	inline float environment_get_ssao_power(RID p_arg1) { return RendererSceneRender::environment_get_ssao_power(p_arg1); }
	inline float environment_get_ssao_detail(RID p_arg1) { return RendererSceneRender::environment_get_ssao_detail(p_arg1); }
	inline float environment_get_ssao_horizon(RID p_arg1) { return RendererSceneRender::environment_get_ssao_horizon(p_arg1); }
	inline float environment_get_ssao_sharpness(RID p_arg1) { return RendererSceneRender::environment_get_ssao_sharpness(p_arg1); }
	inline float environment_get_ssao_direct_light_affect(RID p_arg1) { return RendererSceneRender::environment_get_ssao_direct_light_affect(p_arg1); }
	inline float environment_get_ssao_ao_channel_affect(RID p_arg1) { return RendererSceneRender::environment_get_ssao_ao_channel_affect(p_arg1); }

	inline void environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_arg1, bool p_arg2, float p_arg3, int p_arg4, float p_arg5, float p_arg6) { if (data && data->scene_render) { data->scene_render->environment_set_ssao_quality(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6); } }

	// SSIL
	inline void environment_set_ssil(RID p_arg1, bool p_arg2, float p_arg3, float p_arg4, float p_arg5, float p_arg6) { RendererSceneRender::environment_set_ssil(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6); }

	inline bool environment_get_ssil_enabled(RID p_arg1) { return RendererSceneRender::environment_get_ssil_enabled(p_arg1); }
	inline float environment_get_ssil_radius(RID p_arg1) { return RendererSceneRender::environment_get_ssil_radius(p_arg1); }
	inline float environment_get_ssil_intensity(RID p_arg1) { return RendererSceneRender::environment_get_ssil_intensity(p_arg1); }
	inline float environment_get_ssil_sharpness(RID p_arg1) { return RendererSceneRender::environment_get_ssil_sharpness(p_arg1); }
	inline float environment_get_ssil_normal_rejection(RID p_arg1) { return RendererSceneRender::environment_get_ssil_normal_rejection(p_arg1); }

	inline void environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_arg1, bool p_arg2, float p_arg3, int p_arg4, float p_arg5, float p_arg6) { if (data && data->scene_render) { data->scene_render->environment_set_ssil_quality(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6); } }

	// SDFGI

	inline void environment_set_sdfgi(RID p_arg1, bool p_arg2, int p_arg3, float p_arg4, RSE::EnvironmentSDFGIYScale p_arg5, bool p_arg6, float p_arg7, bool p_arg8, float p_arg9, float p_arg10, float p_arg11) { RendererSceneRender::environment_set_sdfgi(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7, p_arg8, p_arg9, p_arg10, p_arg11); }

	inline bool environment_get_sdfgi_enabled(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_enabled(p_arg1); }
	inline int environment_get_sdfgi_cascades(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_cascades(p_arg1); }
	inline float environment_get_sdfgi_min_cell_size(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_min_cell_size(p_arg1); }
	inline bool environment_get_sdfgi_use_occlusion(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_use_occlusion(p_arg1); }
	inline float environment_get_sdfgi_bounce_feedback(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_bounce_feedback(p_arg1); }
	inline bool environment_get_sdfgi_read_sky_light(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_read_sky_light(p_arg1); }
	inline float environment_get_sdfgi_energy(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_energy(p_arg1); }
	inline float environment_get_sdfgi_normal_bias(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_normal_bias(p_arg1); }
	inline float environment_get_sdfgi_probe_bias(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_probe_bias(p_arg1); }
	inline RSE::EnvironmentSDFGIYScale environment_get_sdfgi_y_scale(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_y_scale(p_arg1); }

	inline void environment_set_sdfgi_ray_count(RSE::EnvironmentSDFGIRayCount p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_sdfgi_ray_count(p_arg1); } }
	inline void environment_set_sdfgi_frames_to_converge(RSE::EnvironmentSDFGIFramesToConverge p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_sdfgi_frames_to_converge(p_arg1); } }
	inline void environment_set_sdfgi_frames_to_update_light(RSE::EnvironmentSDFGIFramesToUpdateLight p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_sdfgi_frames_to_update_light(p_arg1); } }

	// Adjustment
	inline void environment_set_adjustment(RID p_arg1, bool p_arg2, float p_arg3, float p_arg4, float p_arg5, bool p_arg6, RID p_arg7) { RendererSceneRender::environment_set_adjustment(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7); }

	inline bool environment_get_adjustments_enabled(RID p_arg1) { return RendererSceneRender::environment_get_adjustments_enabled(p_arg1); }
	inline float environment_get_adjustments_brightness(RID p_arg1) { return RendererSceneRender::environment_get_adjustments_brightness(p_arg1); }

	inline float environment_get_adjustments_contrast(RID p_arg1) { return RendererSceneRender::environment_get_adjustments_contrast(p_arg1); }
	inline float environment_get_adjustments_saturation(RID p_arg1) { return RendererSceneRender::environment_get_adjustments_saturation(p_arg1); }
	inline bool environment_get_use_1d_color_correction(RID p_arg1) { return RendererSceneRender::environment_get_use_1d_color_correction(p_arg1); }
	inline RID environment_get_color_correction(RID p_arg1) { return RendererSceneRender::environment_get_color_correction(p_arg1); }

	inline Ref<Image> environment_bake_panorama(RID p_arg1, bool p_arg2, const Size2i& p_arg3) { ERR_FAIL_COND_V(!data || !data->scene_render, Ref<Image>()); return data->scene_render->environment_bake_panorama(p_arg1, p_arg2, p_arg3); }

	inline void screen_space_roughness_limiter_set_active(bool p_arg1, float p_arg2, float p_arg3) { if (data && data->scene_render) { data->scene_render->screen_space_roughness_limiter_set_active(p_arg1, p_arg2, p_arg3); } }
	inline void sub_surface_scattering_set_quality(RSE::SubSurfaceScatteringQuality p_arg1) { if (data && data->scene_render) { data->scene_render->sub_surface_scattering_set_quality(p_arg1); } }
	inline void sub_surface_scattering_set_scale(float p_arg1, float p_arg2) { if (data && data->scene_render) { data->scene_render->sub_surface_scattering_set_scale(p_arg1, p_arg2); } }

	inline void positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_arg1) { if (data && data->scene_render) { data->scene_render->positional_soft_shadow_filter_set_quality(p_arg1); } }
	inline void directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_arg1) { if (data && data->scene_render) { data->scene_render->directional_soft_shadow_filter_set_quality(p_arg1); } }

	inline void sdfgi_set_debug_probe_select(const Vector3& p_arg1, const Vector3& p_arg2) { if (data && data->scene_render) { data->scene_render->sdfgi_set_debug_probe_select(p_arg1, p_arg2); } }

	/* Render Buffers */

	inline Ref<RenderSceneBuffers> render_buffers_create() { ERR_FAIL_COND_V(!data || !data->scene_render, Ref<RenderSceneBuffers>()); return data->scene_render->render_buffers_create(); }
	inline void gi_set_use_half_resolution(bool p_arg1) { if (data && data->scene_render) { data->scene_render->gi_set_use_half_resolution(p_arg1); } }

	/* Misc */
	inline void set_debug_draw_mode(RSE::ViewportDebugDraw p_arg1) { if (data && data->scene_render) { data->scene_render->set_debug_draw_mode(p_arg1); } }

	inline void decals_set_filter(RSE::DecalFilter p_arg1) { if (data && data->scene_render) { data->scene_render->decals_set_filter(p_arg1); } }
	inline void light_projectors_set_filter(RSE::LightProjectorFilter p_arg1) { if (data && data->scene_render) { data->scene_render->light_projectors_set_filter(p_arg1); } }
	inline void lightmaps_set_bicubic_filter(bool p_arg1) { if (data && data->scene_render) { data->scene_render->lightmaps_set_bicubic_filter(p_arg1); } }
	inline void material_set_use_debanding(bool p_arg1) { if (data && data->scene_render) { data->scene_render->material_set_use_debanding(p_arg1); } }

	void update();

	bool free(RID p_rid);

	void set_scene_render(RendererSceneRender* p_scene_render);

	void update_visibility_notifiers();

	/* INTERPOLATION */

	void update_interpolation_tick(bool p_process = true);
	void update_interpolation_frame(bool p_process = true);
	void set_physics_interpolation_enabled(bool p_enabled);
} // namespace RendererSceneCull

struct Projection;
struct Transform3D;

// For testing performance improvements from the LightCuller:
// Uncomment LIGHT_CULLER_DEBUG_FLASH and it will turn the culler
// on and off every LIGHT_CULLER_DEBUG_FLASH_FREQUENCY camera prepares.
// Uncomment LIGHT_CULLER_DEBUG_LOGGING to get periodic print of the number of casters culled before / after.
// Uncomment LIGHT_CULLER_DEBUG_DIRECTIONAL_LIGHT to get periodic print of the number of casters culled for the directional light..

// #define LIGHT_CULLER_DEBUG_LOGGING
// #define LIGHT_CULLER_DEBUG_DIRECTIONAL_LIGHT
// #define LIGHT_CULLER_DEBUG_REGULAR_LIGHT
// #define LIGHT_CULLER_DEBUG_FLASH
#define LIGHT_CULLER_DEBUG_FLASH_FREQUENCY 1024
////////////////////////////////////////////////////////////////////////////////////////////////

// The code to generate the lookup table is included but commented out.
// This may be useful for debugging / regenerating the LUT in the future,
// especially if the order of planes changes.
// When this define is set, the generated lookup table will be printed to debug output.
// The generated lookup table can be copy pasted
// straight to LUT_entry_sizes and LUT_entries.
// See the referenced article for explanation.
// #define RENDERING_LIGHT_CULLER_CALCULATE_LUT

////////////////////////////////////////////////////////////////////////////////////////////////
// This define will be set automatically depending on earlier defines, you can leave this as is.
#if defined(LIGHT_CULLER_DEBUG_LOGGING) || defined(RENDERING_LIGHT_CULLER_CALCULATE_LUT)
#define RENDERING_LIGHT_CULLER_DEBUG_STRINGS
#endif

// Culls shadow casters that can't cast shadows into the camera frustum.
class RenderingLightCuller final {
public:
	RenderingLightCuller();

private:
	class LightSource {
	public:
		enum SourceType {
			ST_UNKNOWN,
			ST_DIRECTIONAL,
			ST_SPOTLIGHT,
			ST_OMNI,
			ST_AREA,
		};

		LightSource() {
			type = ST_UNKNOWN;
			angle = 0.0f;
			range = FLT_MAX;
			cascade_count = 0;
			cascade_splits[0] = cascade_splits[1] = cascade_splits[2] = 0;
			blend_splits = false;
		}

		// All in world space, culling done in world space.
		Vector3 pos;
		Vector3 dir;
		SourceType type;

		float angle; // For spotlight.
		float range;
		float width; // For area light.
		float height;
		Vector2 area_size; // For area light.

		int cascade_count;
		float cascade_splits[3]; // Max 4 cascades, which only has 3 splits.
		bool blend_splits;
	};

	// Directional lights have separate cull frustums for each cascade, so this struct is needed to specify which one to use for each cull step.
	using CullFrustumData = Pair<const Plane *, const Vector3 *>;

	// Same order as godot.
	enum PlaneOrder {
		PLANE_NEAR,
		PLANE_FAR,
		PLANE_LEFT,
		PLANE_TOP,
		PLANE_RIGHT,
		PLANE_BOTTOM,
		PLANE_TOTAL,
	};

	// Same order as godot.
	enum PointOrder {
		PT_FAR_LEFT_TOP,
		PT_FAR_LEFT_BOTTOM,
		PT_FAR_RIGHT_TOP,
		PT_FAR_RIGHT_BOTTOM,
		PT_NEAR_LEFT_TOP,
		PT_NEAR_LEFT_BOTTOM,
		PT_NEAR_RIGHT_TOP,
		PT_NEAR_RIGHT_BOTTOM,
	};

	// 6 bits, 6 planes.
	enum {
		NUM_CAM_PLANES = 6,
		NUM_CAM_POINTS = 8,
		MAX_CULL_PLANES = 17,
		LUT_SIZE = 64,
	};

public:
	// Before each pass with a different camera, you must call this so the culler can pre-create
	// the camera frustum planes and corner points in world space which are used for the culling.
	bool prepare_camera(const Transform3D &p_cam_transform, const Projection &p_cam_matrix);

	// REGULAR LIGHTS (SPOT, OMNI).
	// These are prepared then used for culling one by one, single threaded.
	// prepare_regular_light() returns false if the entire light is culled (i.e. there is no intersection between the light and the view frustum).
	bool prepare_regular_light(const RendererSceneCull::Instance &p_instance) { return _prepare_light(p_instance, -1); }

	// Cull according to the regular light planes that were setup in the previous call to prepare_regular_light.
	void cull_regular_light(PagedArray<RendererSceneCull::Instance *> &r_instance_shadow_cull_result);

	// Directional lights are prepared in advance, and can be culled multithreaded chopping and changing between
	// different directional_light_id.
	void prepare_directional_light(const RendererSceneCull::Instance *p_instance, int32_t p_directional_light_id);

	// Return false if the instance is to be culled.
	bool cull_directional_light(const RendererSceneCull::InstanceBounds &p_bound, int32_t p_directional_light_id, int32_t p_cascade);

	// Can turn on and off from the engine if desired.
	void set_caster_culling_active(bool p_active) { caster_culling_active = p_active; }
	void set_light_culling_active(bool p_active) { light_culling_active = p_active; }

private:
	struct LightCullPlanes {
		void add_cull_plane(const Plane &p);
		Plane cull_planes[MAX_CULL_PLANES];
		int num_cull_planes = 0;
#ifdef LIGHT_CULLER_DEBUG_DIRECTIONAL_LIGHT
		uint32_t rejected_count = 0;
#endif
	};

	using DirectionalCullPlanes = std::array<LightCullPlanes, 4>;

	bool _prepare_light(const RendererSceneCull::Instance &p_instance, int32_t p_directional_light_id = -1);

	// Avoid adding extra culling planes derived from near colinear triangles.
	// The normals derived from these will be inaccurate, and can lead to false
	// culling of objects that should be within the light volume.
	// See:
	// - issue GH-89702 "Tighter Shadow Caster Culling causes some object shadows to not render for a Frame"
	// - issue GH-89560 "Directional Shadows disappear with large Camera Z Far values at some angles"
	// - issue GH-91976 "SpotLight3D shadows exhibit flickering when moved around."
	// - PR GH-92078 which gave it the current value.
	bool _is_colinear_tri(const Vector3 &p_a, const Vector3 &p_b, const Vector3 &p_c) const {
		// Lengths of sides a, b and c.
		float la = (p_b - p_a).length();
		float lb = (p_c - p_b).length();
		float lc = (p_c - p_a).length();

		// Get longest side into lc.
		if (lb < la) {
			SWAP(la, lb);
		}
		if (lc < lb) {
			SWAP(lb, lc);
		}

		// Prevent divide by zero.
		if (lc > 0.001f) {
			// If the summed length of the smaller two
			// sides is close to the length of the longest side,
			// the points are colinear, and the triangle is near degenerate.
			float ld = ((la + lb) - lc) / lc;

			// ld will be close to zero for colinear tris.

			// Long frustums are made out of significantly stretched-out triangles,
			// so large threshold will produce large amounts of cullable but unculled meshes.
			// For example: 0.001 fails to cull cullable meshes with camera FOV of 70 and ortho shadows at ~50m at certain view angles.
			// 0.0001 fails to cull cullable meshes with camera FOV of 70 and ortho shadows at ~500m at certain view angles.
			// ...These apply less to cascades since they have large near planes in comparison to far planes, unlike ortho lights.
			// If you're reading this and the value for directional lights is still 0.001f,
			// that is fine as is and it only means GH-115176 didn't make it.
			return ld < 0.001f;
		}

		// Don't create planes from tiny triangles,
		// they won't be accurate.
		return true;
	}

	// Internal version uses LightSource.
	bool _add_light_camera_planes(LightCullPlanes &r_cull_planes, const LightSource &p_light_source, const CullFrustumData &p_cull_frustum);

	// Directional light gives parallel culling planes (as opposed to point lights).
	bool add_light_camera_planes_directional(LightCullPlanes &r_cull_planes, const LightSource &p_light_source, const CullFrustumData &p_cull_frustum);

	bool is_caster_culling_active() const { return caster_culling_active; }
	bool is_light_culling_active() const { return light_culling_active; }
	bool create_frustum_points(const Plane *p_frustum_planes, Vector3 *r_result) const;
	bool is_logging() const { return debug_count == 0; }

	Vector<Plane> frustum_planes;
	Vector3 frustum_points[NUM_CAM_POINTS];
	LocalVector<DirectionalCullPlanes> directional_cull_planes;
	Transform3D camera_transform;
	Projection camera_projection;
	LightCullPlanes regular_cull_planes;
#ifdef LIGHT_CULLER_DEBUG_REGULAR_LIGHT
	uint32_t regular_rejected_count = 0;
#endif
	bool out_of_range = false;
#ifdef RENDERING_LIGHT_CULLER_DEBUG_STRINGS
	static String plane_bitfield_to_string(unsigned int BF);
	static const char *string_planes[];
	static const char *string_points[];
#endif
	static uint8_t LUT_entry_sizes[LUT_SIZE];
	static uint8_t LUT_entries[LUT_SIZE][8];
	bool caster_culling_active = true;
	bool light_culling_active = true;
	bool is_active() const { return light_culling_active; }
	int debug_count = -1;

	// This functionality is not required in general use (and is compiled out),
	// as the lookup table can normally be hard coded
	// (provided order of planes etc does not change).
	// It is provided for debugging / future maintenance.
#ifdef RENDERING_LIGHT_CULLER_CALCULATE_LUT
	void get_neighbouring_planes(PlaneOrder p_plane, PlaneOrder r_neigh_planes[4]) const;
	void get_corners_of_planes(PlaneOrder p_plane_a, PlaneOrder p_plane_b, PointOrder r_points[2]) const;
	void create_LUT();
	void compact_LUT_entry(uint32_t p_entry_id);
	void debug_print_LUT();
	void debug_print_LUT_as_table();
	void add_LUT(int p_plane_0, int p_plane_1, PointOrder p_pts[2]);
	void add_LUT_entry(uint32_t p_entry_id, PointOrder p_pts[2]);
	String debug_string_LUT_entry(const LocalVector<uint8_t> &p_entry, bool p_pair = false);
	String string_LUT_entry(const LocalVector<uint8_t> &p_entry);

	// Contains a list of points for each combination of plane facing directions.
	LocalVector<uint8_t> _calculated_LUT[LUT_SIZE];
#endif
};

class Renderer;

typedef uint64_t PolygonID;

namespace RCR // RendererCanvasRender
{

struct Item
{
	static constexpr size_t COMMAND_BLOCK_MAX_SIZE = 4096;
	using CommandBlock = Pair<uint32_t, uint8_t*>;

	struct Command
	{
		enum Type
		{
			TYPE_RECT,
			TYPE_NINEPATCH,
			TYPE_POLYGON,
			TYPE_PRIMITIVE,
			TYPE_MESH,
			TYPE_MULTIMESH,
			TYPE_PARTICLES,
			TYPE_TRANSFORM,
			TYPE_CLIP_IGNORE,
			TYPE_ANIMATION_SLICE,
		};

		Command* next = nullptr;
		Type type = TYPE_RECT;

		Rect2 rect;
		Rect2 source;
		Color modulate;
		Color color;
		RID texture;
		RID mesh;
		RID mesh_instance;
		RID multimesh;
		RID particles;
		Transform2D transform;
		Transform2D xform;
		PolygonID polygon_id = 0;
		Vector2 points[4];
		Vector2 uvs[4];
		Color colors[4];
		double animation_length = 0;
		double slice_begin = 0;
		double slice_end = 0;
		double offset = 0;
		float margin[4] = {};
		float outline = 0;
		float px_range = 1;
		uint32_t point_count = 0;
		RSE::PrimitiveType primitive = RSE::PRIMITIVE_MAX;
		RSE::NinePatchAxisMode axis_x = RSE::NINE_PATCH_STRETCH;
		RSE::NinePatchAxisMode axis_y = RSE::NINE_PATCH_STRETCH;
		uint16_t flags = 0;
		bool draw_center = true;
		bool ignore = false;

		explicit Command(Type p_type = TYPE_RECT) : type(p_type) {}

		void create_polygon(const Vector<int>& p_indices, const Vector<Point2>& p_points,
			const Vector<Color>& p_colors, const Vector<Point2>& p_uvs = Vector<Point2>(),
			const Vector<int>& p_bones = Vector<int>(),
			const Vector<float>& p_weights = Vector<float>(), int p_count = -1);
	};

	using CommandRect = Command;
	using CommandNinePatch = Command;
	using CommandPolygon = Command;
	using CommandPrimitive = Command;
	using CommandMesh = Command;
	using CommandMultiMesh = Command;
	using CommandParticles = Command;
	using CommandTransform = Command;
	using CommandClipIgnore = Command;
	using CommandAnimationSlice = Command;


	Transform2D xform_curr;
	Transform2D xform_prev;

	bool clip : 1;
	bool visible : 1;
	bool behind : 1;
	bool update_when_visible : 1;
	bool on_interpolate_transform_list : 1;
	bool interpolated : 1;
	bool use_identity_transform : 1;

	using CanvasGroup = Pair<Pair<RSE::CanvasGroupMode, bool>, Pair<float, Pair<bool, float>>>;

	CanvasGroup* canvas_group = nullptr;
	bool use_canvas_group = false;
	int light_mask;
	int z_final;

	mutable bool custom_rect;
	mutable bool rect_dirty;
	mutable Rect2 rect;
	RID material;
	RID skeleton;

	int32_t instance_allocated_shader_uniforms_offset = -1;

	Item* next = nullptr;

	Rect2 copy_back_buffer_rect;
	bool has_copy_back_buffer = false;
	bool copy_back_buffer_full = false;

	Color final_modulate;
	Transform2D final_transform;
	Rect2 final_clip_rect;
	Item* final_clip_owner = nullptr;
	Item* material_owner = nullptr;
	Item* canvas_group_owner = nullptr;
	bool distance_field;
	bool light_masked;
	bool repeat_source;
	Point2 repeat_size;
	int repeat_times = 1;
	Item* repeat_source_item = nullptr;

	Rect2 global_rect_cache;

	const Rect2& get_rect() const;

	Command* commands = nullptr;
	Command* last_command = nullptr;
	Vector<CommandBlock> blocks;
	uint32_t current_block;
#ifdef DEBUG_ENABLED
	mutable double debug_redraw_time = 0;
#endif

	Command* alloc_command(Command::Type p_type)
	{
		Command* command = nullptr;
		if (commands == nullptr) {
			command = memnew_placement(memalloc(sizeof(Command)), Command(p_type));
			command->next = nullptr;
			commands = command;
			last_command = command;
		}
		else {
			while (true) {
				if (unlikely(current_block == (uint32_t)blocks.size())) {
					CommandBlock cb(0, (uint8_t*)memalloc(COMMAND_BLOCK_MAX_SIZE));
					blocks.push_back(cb);
				}

				CommandBlock* c = &blocks.write[current_block];
				size_t space_left = COMMAND_BLOCK_MAX_SIZE - c->first;
				if (space_left < sizeof(Command)) {
					current_block++;
					continue;
				}

				void* memory = c->second + c->first;
				command = memnew_placement(memory, Command(p_type));
				command->next = nullptr;
				last_command->next = command;
				last_command = command;
				c->first += sizeof(Command);
				break;
			}
		}

		rect_dirty = true;
		return command;
	}

	void clear();

	RSE::CanvasItemTextureFilter texture_filter;
	RSE::CanvasItemTextureRepeat texture_repeat;

	Item()
	{
		commands = nullptr;
		last_command = nullptr;
		current_block = 0;
		light_mask = 1;
		next = nullptr;
		final_clip_owner = nullptr;
		canvas_group_owner = nullptr;
		clip = false;
		final_modulate = Color(1, 1, 1, 1);
		visible = true;
		rect_dirty = true;
		custom_rect = false;
		behind = false;
		material_owner = nullptr;
		has_copy_back_buffer = false;
		distance_field = false;
		light_masked = false;
		update_when_visible = false;
		z_final = 0;
		texture_filter = RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT;
		texture_repeat = RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT;
		repeat_source = false;
		on_interpolate_transform_list = false;
		interpolated = true;
		use_identity_transform = false;
	}

	~Item()
	{
		clear();
		for (int i = 0; i < blocks.size(); i++) {
			memfree(blocks[i].second);
		}
	}
};

}; // namespace RCR

class RendererCanvasRender
{
public:
	RendererCanvasRender() = delete;
	RendererCanvasRender(const RendererCanvasRender&) = delete;
	~RendererCanvasRender() = delete;

	enum CanvasRectFlags
	{
		CANVAS_RECT_REGION = 1,
		CANVAS_RECT_TILE = 2,
		CANVAS_RECT_FLIP_H = 4,
		CANVAS_RECT_FLIP_V = 8,
		CANVAS_RECT_TRANSPOSE = 16,
		CANVAS_RECT_CLIP_UV = 32,
		CANVAS_RECT_IS_GROUP = 64,
		CANVAS_RECT_MSDF = 128,
		CANVAS_RECT_LCD = 256,
	};

	struct Light
	{
		bool enabled : 1;
		bool on_interpolate_transform_list : 1;
		bool interpolated : 1;
		Color color;
		Transform2D xform_curr;
		Transform2D xform_prev;
		float height;
		float energy;
		float scale;
		int z_min;
		int z_max;
		int layer_min;
		int layer_max;
		int item_mask;
		int item_shadow_mask;
		float directional_distance;
		RSE::CanvasLightMode mode;
		RSE::CanvasLightBlendMode blend_mode;
		RID texture;
		Vector2 texture_offset;
		RID canvas;
		bool use_shadow;
		int shadow_buffer_size;
		RSE::CanvasLightShadowFilter shadow_filter;
		Color shadow_color;
		float shadow_smooth;

		Rect2 rect_cache;
		Transform2D xform_cache;
		float radius_cache;

		Transform2D light_shader_xform;

		Light* shadows_next_ptr = nullptr;
		Light* filter_next_ptr = nullptr;
		Light* next_ptr = nullptr;
		Light* directional_next_ptr = nullptr;

		RID light_internal;
		uint64_t version;

		int32_t render_index_cache;

		Light()
		{
			version = 0;
			enabled = true;
			on_interpolate_transform_list = false;
			interpolated = true;
			color = Color(1, 1, 1);
			shadow_color = Color(0, 0, 0, 0);
			height = 0;
			z_min = -1024;
			z_max = 1024;
			layer_min = 0;
			layer_max = 0;
			item_mask = 1;
			scale = 1.0;
			energy = 1.0;
			item_shadow_mask = 1;
			mode = RSE::CANVAS_LIGHT_MODE_POINT;
			blend_mode = RSE::CANVAS_LIGHT_BLEND_MODE_ADD;
			next_ptr = nullptr;
			directional_next_ptr = nullptr;
			filter_next_ptr = nullptr;
			use_shadow = false;
			shadow_buffer_size = 2048;
			shadow_filter = RSE::CANVAS_LIGHT_FILTER_NONE;
			shadow_smooth = 0.0;
			render_index_cache = -1;
			directional_distance = 10000.0;
		}
	};

	static inline PolygonID (*request_polygon)(const Vector<int>& p_indices,
		const Vector<Point2>& p_points, const Vector<Color>& p_colors, const Vector<Point2>& p_uvs,
		const Vector<int>& p_bones, const Vector<float>& p_weights, int p_count) = nullptr;
	static inline void (*free_polygon)(PolygonID p_polygon) = nullptr;

	struct LightOccluderInstance
	{
		bool enabled : 1;
		bool on_interpolate_transform_list : 1;
		bool sdf_collision = false;
		bool interpolated : 1;
		RID canvas;
		RID polygon;
		RID occluder;
		Rect2 aabb_cache;
		Transform2D xform_curr;
		Transform2D xform_prev;
		Transform2D xform_cache;
		int light_mask;
		RSE::CanvasOccluderPolygonCullMode cull_cache;

		LightOccluderInstance* next = nullptr;

		LightOccluderInstance()
		{
			enabled = true;
			on_interpolate_transform_list = false;
			interpolated = false;
			sdf_collision = false;
			next = nullptr;
			light_mask = 1;
			cull_cache = RSE::CANVAS_OCCLUDER_POLYGON_CULL_DISABLED;
		}
	};

	// Lifecycle dispatch
	static inline void (*initialize)() = nullptr;
	static inline void (*finalize)() = nullptr;

	// Draw and update dispatch
	static inline void (*canvas_render_items)(RID p_to_render_target, RCR::Item* p_item_list,
		const Color& p_modulate, Light* p_light_list, Light* p_directional_list,
		const Transform2D& p_canvas_transform, RSE::CanvasItemTextureFilter p_default_filter,
		RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_vertices_to_pixel,
		bool& r_sdf_used, RenderingServerTypes::RenderInfo* r_render_info) = nullptr;

	static inline void (*set_time)(double p_time) = nullptr;
	static inline void (*update)() = nullptr;

	// Lighting and occluder dispatch
	static inline RID (*light_create)() = nullptr;
	static inline void (*light_set_texture)(RID p_rid, RID p_texture) = nullptr;
	static inline void (*light_set_use_shadow)(RID p_rid, bool p_enable) = nullptr;
	static inline void (*light_update_shadow)(RID p_rid, int p_shadow_index,
		const Transform2D& p_light_xform, int p_light_mask, float p_near, float p_far,
		LightOccluderInstance* p_occluders, const Rect2& p_light_rect) = nullptr;
	static inline void (*light_update_directional_shadow)(RID p_rid, int p_shadow_index,
		const Transform2D& p_light_xform, int p_light_mask, float p_cull_distance,
		const Rect2& p_clip_rect, LightOccluderInstance* p_occluders) = nullptr;

	static inline void (*render_sdf)(
		RID p_render_target, LightOccluderInstance* p_occluders) = nullptr;

	static inline RID (*occluder_polygon_create)() = nullptr;
	static inline void (*occluder_polygon_set_shape)(
		RID p_occluder, const Vector<Vector2>& p_points, bool p_closed) = nullptr;
	static inline void (*occluder_polygon_set_cull_mode)(
		RID p_occluder, RSE::CanvasOccluderPolygonCullMode p_mode) = nullptr;
	static inline void (*set_shadow_texture_size)(int p_size) = nullptr;

	// Resource cleanup and diagnostics
	static inline bool (*free)(RID p_rid) = nullptr;
	static inline void (*set_debug_redraw)(
		bool p_enabled, double p_time, const Color& p_color) = nullptr;
	static inline uint32_t (*get_pipeline_compilations)(RSE::PipelineSource p_source) = nullptr;

    template <typename T>
    static void bind()
    {
        initialize = &T::initialize;
        finalize = &T::finalize;

        request_polygon = &T::request_polygon;
        free_polygon = &T::free_polygon;

        canvas_render_items = &T::canvas_render_items;
        set_time = &T::set_time;
        update = &T::update;
        free = &T::free;
        set_debug_redraw = &T::set_debug_redraw;
        get_pipeline_compilations = &T::get_pipeline_compilations;

        light_create = &T::light_create;
        light_set_texture = &T::light_set_texture;
        light_set_use_shadow = &T::light_set_use_shadow;
        light_update_shadow = &T::light_update_shadow;
        light_update_directional_shadow = &T::light_update_directional_shadow;

        render_sdf = &T::render_sdf;

        occluder_polygon_create = &T::occluder_polygon_create;
        occluder_polygon_set_shape = &T::occluder_polygon_set_shape;
        occluder_polygon_set_cull_mode = &T::occluder_polygon_set_cull_mode;
        set_shadow_texture_size = &T::set_shadow_texture_size;
    }
};

class RendererCanvasCull
{
	static void _dependency_changed(
		Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker);
	static void _dependency_deleted(const RID& p_dependency, DependencyTracker* p_tracker);

public:
	struct Item : public RCR::Item
	{
		RID parent; // canvas it belongs to
		RID self;
		List<Item*>::Element* E;
		int z_index;
		bool z_relative;
		bool sort_y;
		Color modulate;
		Color self_modulate;
		bool use_parent_material;
		int index;
		bool children_order_dirty;
		int ysort_children_count;
		Color ysort_modulate;
		Transform2D ysort_xform; // Relative to y-sorted subtree's root item (identity for such
								 // root). Its `origin.y` is used for sorting.
		int ysort_index;
		int ysort_parent_abs_z_index; // Absolute Z index of parent. Only populated and used when
									  // y-sorting.
		uint32_t visibility_layer = 0xffffffff;

		Vector<Item*> child_items;

		struct VisibilityNotifierData
		{
			Rect2 area;
			bool just_visible = false;
			uint64_t visible_in_frame = 0;
			SelfList<VisibilityNotifierData> visible_element;

			VisibilityNotifierData() : visible_element(this) {}
		};

		VisibilityNotifierData* visibility_notifier = nullptr;

		DependencyTracker dependency_tracker;
		InstanceUniforms instance_uniforms;
		SelfList<Item> update_item;

		bool update_dependencies = false;

		Item() : update_item(this)
		{
			children_order_dirty = true;
			E = nullptr;
			z_index = 0;
			modulate = Color(1, 1, 1, 1);
			self_modulate = Color(1, 1, 1, 1);
			sort_y = false;
			use_parent_material = false;
			z_relative = true;
			index = 0;
			ysort_children_count = -1;
			ysort_xform = Transform2D();
			ysort_index = 0;
			ysort_parent_abs_z_index = 0;

			dependency_tracker.userdata = this;
			dependency_tracker.changed_callback = &RendererCanvasCull::_dependency_changed;
			dependency_tracker.deleted_callback = &RendererCanvasCull::_dependency_deleted;
		}
	};

	void _item_queue_update(Item* p_item, bool p_update_dependencies);
	SelfList<Item>::List _item_update_list;


	using LightOccluderPolygon = std::tuple<bool, Rect2, RSE::CanvasOccluderPolygonCullMode, RID, HashSet<RendererCanvasRender::LightOccluderInstance*>>;

	RID_Owner<LightOccluderPolygon, true> canvas_light_occluder_polygon_owner;

	RID_Owner<RendererCanvasRender::LightOccluderInstance, true> canvas_light_occluder_owner;

	struct Canvas
	{
		HashSet<RID> viewports;

		HashSet<RendererCanvasRender::Light*> lights;
		HashSet<RendererCanvasRender::Light*> directional_lights;

		HashSet<RendererCanvasRender::LightOccluderInstance*> occluders;

		bool children_order_dirty;
		Vector<Item*> child_items;
		Color modulate;
		RID parent;
		float parent_scale;

		int find_item(Item* p_item)
		{
			for (int i = 0; i < child_items.size(); i++) {
				if (child_items[i] == p_item) {
					return i;
				}
			}
			return -1;
		}

		void erase_item(Item* p_item)
		{
			int idx = find_item(p_item);
			if (idx >= 0) {
				child_items.remove_at(idx);
			}
		}

		Canvas()
		{
			modulate = Color(1, 1, 1, 1);
			children_order_dirty = true;
			parent_scale = 1.0;
		}
	};

	mutable RID_Owner<Canvas, true> canvas_owner;
	RID_Owner<Item, true> canvas_item_owner{65536, 4194304};
	RID_Owner<RendererCanvasRender::Light, true> canvas_light_owner;

	bool disable_scale;
	bool sdf_used = false;
	bool snapping_2d_transforms_to_pixel = false;

	bool debug_redraw = false;
	double debug_redraw_time = 0;
	Color debug_redraw_color;

	PagedAllocator<Item::VisibilityNotifierData> visibility_notifier_allocator;
	SelfList<Item::VisibilityNotifierData>::List visibility_notifier_list;

	_FORCE_INLINE_ void _attach_canvas_item_for_draw(Item* ci, Item* p_canvas_clip,
		RCR::Item** r_z_list, RCR::Item** r_z_last_list,
		const Transform2D& p_transform, const Rect2& p_clip_rect, Rect2 p_global_rect,
		const Color& modulate, int p_z, RendererCanvasCull::Item* p_material_owner,
		bool p_use_canvas_group, RCR::Item* r_canvas_group_from);

private:
	void _render_canvas_item_tree(RID p_to_render_target, Item** p_child_items,
		int p_child_item_count, const Transform2D& p_transform, const Rect2& p_clip_rect,
		const Color& p_modulate, RendererCanvasRender::Light* p_lights,
		RendererCanvasRender::Light* p_directional_lights,
		RSE::CanvasItemTextureFilter p_default_filter,
		RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_vertices_to_pixel,
		uint32_t p_canvas_cull_mask, RenderingServerTypes::RenderInfo* r_render_info = nullptr);
	void _cull_canvas_item(Item* p_canvas_item, const Transform2D& p_parent_xform,
		const Rect2& p_clip_rect, const Color& p_modulate, int p_z,
		RCR::Item** r_z_list, RCR::Item** r_z_last_list,
		Item* p_canvas_clip, Item* p_material_owner, bool p_is_already_y_sorted,
		uint32_t p_canvas_cull_mask, const Point2& p_repeat_size, int p_repeat_times,
		RCR::Item* p_repeat_source_item);

	void _collect_ysort_children(RendererCanvasCull::Item* p_canvas_item,
		RendererCanvasCull::Item* p_material_owner, const Color& p_modulate,
		RendererCanvasCull::Item** r_items, int& r_index, int& r_ysort_children_count, int p_z,
		uint32_t p_canvas_cull_mask);
	int _count_ysort_children(RendererCanvasCull::Item* p_canvas_item);
	void _mark_ysort_dirty(RendererCanvasCull::Item* ysort_owner);

	static constexpr int z_range = RSE::CANVAS_ITEM_Z_MAX - RSE::CANVAS_ITEM_Z_MIN + 1;

	RCR::Item** z_list = nullptr;
	RCR::Item** z_last_list = nullptr;

	Transform2D _current_camera_transform;

public:
	void render_canvas(RID p_render_target, Canvas* p_canvas, const Transform2D& p_transform,
		RendererCanvasRender::Light* p_lights, RendererCanvasRender::Light* p_directional_lights,
		const Rect2& p_clip_rect, RSE::CanvasItemTextureFilter p_default_filter,
		RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_transforms_to_pixel,
		bool p_snap_2d_vertices_to_pixel, uint32_t p_canvas_cull_mask,
		RenderingServerTypes::RenderInfo* r_render_info = nullptr);

	bool was_sdf_used();

	RID canvas_allocate();
	void canvas_initialize(RID p_rid);

	void canvas_set_item_mirroring(RID p_canvas, RID p_item, const Point2& p_mirroring);
	void canvas_set_item_repeat(RID p_item, const Point2& p_repeat_size, int p_repeat_times);
	void canvas_set_modulate(RID p_canvas, const Color& p_color);
	void canvas_set_parent(RID p_canvas, RID p_parent, float p_scale);
	void canvas_set_disable_scale(bool p_disable);

	RID canvas_item_allocate();
	void canvas_item_initialize(RID p_rid);

	void canvas_item_set_parent(RID p_item, RID p_parent);

	void canvas_item_set_visible(RID p_item, bool p_visible);
	void canvas_item_set_light_mask(RID p_item, int p_mask);

	void canvas_item_set_visibility_layer(RID p_item, uint32_t p_layer);
	uint32_t canvas_item_get_visibility_layer(RID p_item);

	void canvas_item_set_transform(RID p_item, const Transform2D& p_transform);
	void canvas_item_set_clip(RID p_item, bool p_clip);
	void canvas_item_set_distance_field_mode(RID p_item, bool p_enable);
	void canvas_item_set_custom_rect(RID p_item, bool p_custom_rect, const Rect2& p_rect = Rect2());
	void canvas_item_set_modulate(RID p_item, const Color& p_color);
	void canvas_item_set_self_modulate(RID p_item, const Color& p_color);

	void canvas_item_set_draw_behind_parent(RID p_item, bool p_enable);
	void canvas_item_set_use_identity_transform(RID p_item, bool p_enable);

	void canvas_item_set_update_when_visible(RID p_item, bool p_update);

	float canvas_item_get_compensated_antialiasing_width(float p_width) const;

	void canvas_item_add_line(RID p_item, const Point2& p_from, const Point2& p_to,
		const Color& p_color, float p_width = -1.0, bool p_antialiased = false);
	void canvas_item_add_polyline(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, float p_width = -1.0, bool p_antialiased = false);
	void canvas_item_add_multiline(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, float p_width = -1.0, bool p_antialiased = false);
	void canvas_item_add_rect(
		RID p_item, const Rect2& p_rect, const Color& p_color, bool p_antialiased);
	void canvas_item_add_ellipse(RID p_item, const Point2& p_pos, float p_major, float p_minor,
		const Color& p_color, bool p_antialiased = false);
	void canvas_item_add_circle(
		RID p_item, const Point2& p_pos, float p_radius, const Color& p_color, bool p_antialiased);
	void canvas_item_add_texture_rect(RID p_item, const Rect2& p_rect, RID p_texture,
		bool p_tile = false, const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false);
	void canvas_item_add_texture_rect_region(RID p_item, const Rect2& p_rect, RID p_texture,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = false);
	void canvas_item_add_msdf_texture_rect_region(RID p_item, const Rect2& p_rect, RID p_texture,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1), int p_outline_size = 0,
		float p_px_range = 1.0, float p_scale = 1.0);
	void canvas_item_add_lcd_texture_rect_region(RID p_item, const Rect2& p_rect, RID p_texture,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1));
	void canvas_item_add_nine_patch(RID p_item, const Rect2& p_rect, const Rect2& p_source,
		RID p_texture, const Vector2& p_topleft, const Vector2& p_bottomright,
		RSE::NinePatchAxisMode p_x_axis_mode = RSE::NINE_PATCH_STRETCH,
		RSE::NinePatchAxisMode p_y_axis_mode = RSE::NINE_PATCH_STRETCH, bool p_draw_center = true,
		const Color& p_modulate = Color(1, 1, 1));
	void canvas_item_add_primitive(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, const Vector<Point2>& p_uvs, RID p_texture);
	void canvas_item_add_polygon(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, const Vector<Point2>& p_uvs = Vector<Point2>(),
		RID p_texture = RID());
	void canvas_item_add_triangle_array(RID p_item, const Vector<int>& p_indices,
		const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		const Vector<Point2>& p_uvs = Vector<Point2>(), const Vector<int>& p_bones = Vector<int>(),
		const Vector<float>& p_weights = Vector<float>(), RID p_texture = RID(), int p_count = -1);
	void canvas_item_add_mesh(RID p_item, const RID& p_mesh,
		const Transform2D& p_transform = Transform2D(), const Color& p_modulate = Color(1, 1, 1),
		RID p_texture = RID());
	void canvas_item_add_multimesh(RID p_item, RID p_mesh, RID p_texture = RID());
	void canvas_item_add_particles(RID p_item, RID p_particles, RID p_texture);
	void canvas_item_add_set_transform(RID p_item, const Transform2D& p_transform);
	void canvas_item_add_clip_ignore(RID p_item, bool p_ignore);
	void canvas_item_add_animation_slice(RID p_item, double p_animation_length,
		double p_slice_begin, double p_slice_end, double p_offset);

	void canvas_item_set_sort_children_by_y(RID p_item, bool p_enable);
	void canvas_item_set_z_index(RID p_item, int p_z);
	void canvas_item_set_z_as_relative_to_parent(RID p_item, bool p_enable);
	void canvas_item_set_copy_to_backbuffer(RID p_item, bool p_enable, const Rect2& p_rect);
	void canvas_item_attach_skeleton(RID p_item, RID p_skeleton);

	void canvas_item_clear(RID p_item);
	void canvas_item_set_draw_index(RID p_item, int p_index);

	void canvas_item_set_material(RID p_item, RID p_material);

	void canvas_item_set_use_parent_material(RID p_item, bool p_enable);

	void canvas_item_set_canvas_group_mode(RID p_item, RSE::CanvasGroupMode p_mode,
		float p_clear_margin = 5.0, bool p_fit_empty = false, float p_fit_margin = 0.0,
		bool p_blur_mipmaps = false);

	void canvas_item_set_debug_redraw(bool p_enabled);
	bool canvas_item_get_debug_redraw() const;

	void canvas_item_set_interpolated(RID p_item, bool p_interpolated);
	void canvas_item_reset_physics_interpolation(RID p_item);
	void canvas_item_transform_physics_interpolation(RID p_item, const Transform2D& p_transform);

	RID canvas_light_allocate();
	void canvas_light_initialize(RID p_rid);

	void update();

	void canvas_light_set_mode(RID p_light, RSE::CanvasLightMode p_mode);
	void canvas_light_attach_to_canvas(RID p_light, RID p_canvas);
	void canvas_light_set_enabled(RID p_light, bool p_enabled);
	void canvas_light_set_texture_scale(RID p_light, float p_scale);
	void canvas_light_set_transform(RID p_light, const Transform2D& p_transform);
	void canvas_light_set_texture(RID p_light, RID p_texture);
	void canvas_light_set_texture_offset(RID p_light, const Vector2& p_offset);
	void canvas_light_set_color(RID p_light, const Color& p_color);
	void canvas_light_set_height(RID p_light, float p_height);
	void canvas_light_set_energy(RID p_light, float p_energy);
	void canvas_light_set_z_range(RID p_light, int p_min_z, int p_max_z);
	void canvas_light_set_layer_range(RID p_light, int p_min_layer, int p_max_layer);
	void canvas_light_set_item_cull_mask(RID p_light, int p_mask);
	void canvas_light_set_item_shadow_cull_mask(RID p_light, int p_mask);
	void canvas_light_set_directional_distance(RID p_light, float p_distance);

	void canvas_light_set_blend_mode(RID p_light, RSE::CanvasLightBlendMode p_mode);

	void canvas_light_set_shadow_enabled(RID p_light, bool p_enabled);
	void canvas_light_set_shadow_filter(RID p_light, RSE::CanvasLightShadowFilter p_filter);
	void canvas_light_set_shadow_color(RID p_light, const Color& p_color);
	void canvas_light_set_shadow_smooth(RID p_light, float p_smooth);

	void canvas_light_set_interpolated(RID p_light, bool p_interpolated);
	void canvas_light_reset_physics_interpolation(RID p_light);
	void canvas_light_transform_physics_interpolation(RID p_light, const Transform2D& p_transform);

	RID canvas_light_occluder_allocate();
	void canvas_light_occluder_initialize(RID p_rid);

	void canvas_light_occluder_attach_to_canvas(RID p_occluder, RID p_canvas);
	void canvas_light_occluder_set_enabled(RID p_occluder, bool p_enabled);
	void canvas_light_occluder_set_polygon(RID p_occluder, RID p_polygon);
	void canvas_light_occluder_set_as_sdf_collision(RID p_occluder, bool p_enable);
	void canvas_light_occluder_set_transform(RID p_occluder, const Transform2D& p_xform);
	void canvas_light_occluder_set_light_mask(RID p_occluder, int p_mask);

	void canvas_light_occluder_set_interpolated(RID p_occluder, bool p_interpolated);
	void canvas_light_occluder_reset_physics_interpolation(RID p_occluder);
	void canvas_light_occluder_transform_physics_interpolation(
		RID p_occluder, const Transform2D& p_transform);

	RID canvas_occluder_polygon_allocate();
	void canvas_occluder_polygon_initialize(RID p_rid);

	void canvas_occluder_polygon_set_shape(
		RID p_occluder_polygon, const Vector<Vector2>& p_shape, bool p_closed);

	void canvas_occluder_polygon_set_cull_mode(
		RID p_occluder_polygon, RSE::CanvasOccluderPolygonCullMode p_mode);

	void canvas_set_shadow_texture_size(int p_size);

	RID canvas_texture_allocate();
	void canvas_texture_initialize(RID p_rid);

	void canvas_texture_set_channel(
		RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture);
	void canvas_texture_set_shading_parameters(
		RID p_canvas_texture, const Color& p_base_color, float p_shininess);

	void canvas_texture_set_texture_filter(RID p_item, RSE::CanvasItemTextureFilter p_filter);
	void canvas_texture_set_texture_repeat(RID p_item, RSE::CanvasItemTextureRepeat p_repeat);

	void canvas_item_set_default_texture_filter(RID p_item, RSE::CanvasItemTextureFilter p_filter);
	void canvas_item_set_default_texture_repeat(RID p_item, RSE::CanvasItemTextureRepeat p_repeat);

	void update_visibility_notifiers();

	void _update_dirty_item(Item* p_item);

	Rect2 _debug_canvas_item_get_rect(RID p_item);

	void finalize();

	/* INTERPOLATION */

	void tick();
	void update_interpolation_tick(bool p_process = true);

	void set_physics_interpolation_enabled(bool p_enabled)
	{
		interpolation_enabled = p_enabled;
	}

	void notify_free_canvas_item(RID p_rid, RendererCanvasCull::Item& r_canvas_item);
	void notify_free_canvas_light(RID p_rid, RendererCanvasRender::Light& r_canvas_light);
	void notify_free_canvas_light_occluder(
		RID p_rid, RendererCanvasRender::LightOccluderInstance& r_canvas_light_occluder);

	LocalVector<RID> canvas_item_transform_update_lists[2];
	LocalVector<RID>* canvas_item_transform_update_list_curr =
		&canvas_item_transform_update_lists[0];
	LocalVector<RID>* canvas_item_transform_update_list_prev =
		&canvas_item_transform_update_lists[1];

	LocalVector<RID> canvas_light_transform_update_lists[2];
	LocalVector<RID>* canvas_light_transform_update_list_curr =
		&canvas_light_transform_update_lists[0];
	LocalVector<RID>* canvas_light_transform_update_list_prev =
		&canvas_light_transform_update_lists[1];

	LocalVector<RID> canvas_light_occluder_transform_update_lists[2];
	LocalVector<RID>* canvas_light_occluder_transform_update_list_curr =
		&canvas_light_occluder_transform_update_lists[0];
	LocalVector<RID>* canvas_light_occluder_transform_update_list_prev =
		&canvas_light_occluder_transform_update_lists[1];

	bool interpolation_enabled = false;

	RendererCanvasCull();
	~RendererCanvasCull();
};
#endif // !VOLTAIRE_GAME_MODULE

#include "core/string/ustring.h"
#include "core/io/ip.h"
#include "core/templates/list.h"
#include "core/io/ip.h"
#include "core/os/memory.h"
#include "core/typedefs.h"
#include "core/io/ip.h"

#ifdef DEBUG_ENABLED

#include "core/string/ustring.h"
#include "core/io/ip.h"

class ShaderWarning final
{
public:
	enum Code
	{
		FLOAT_COMPARISON,
		UNUSED_CONSTANT,
		UNUSED_FUNCTION,
		UNUSED_STRUCT,
		UNUSED_UNIFORM,
		UNUSED_VARYING,
		UNUSED_LOCAL_VARIABLE,
		FORMATTING_ERROR,
		DEVICE_LIMIT_EXCEEDED,
		MAGIC_POSITION_WRITE,
		WARNING_MAX,
	};

	enum CodeFlags : uint32_t
	{
		NONE_FLAG = 0U,
		FLOAT_COMPARISON_FLAG = 1U,
		UNUSED_CONSTANT_FLAG = 2U,
		UNUSED_FUNCTION_FLAG = 4U,
		UNUSED_STRUCT_FLAG = 8U,
		UNUSED_UNIFORM_FLAG = 16U,
		UNUSED_VARYING_FLAG = 32U,
		UNUSED_LOCAL_VARIABLE_FLAG = 64U,
		FORMATTING_ERROR_FLAG = 128U,
		DEVICE_LIMIT_EXCEEDED_FLAG = 256U,
		MAGIC_POSITION_WRITE_FLAG = 512U,
	};

private:
	Code code;
	int line;
	String subject;

public:
	Code get_code() const;
	int get_line() const;
	const String& get_subject() const;
	String get_message() const;
	String get_name() const;

	static String get_name_from_code(Code p_code);
	static Code get_code_from_name(const String& p_name);
	static CodeFlags get_flags_from_codemap(const HashMap<Code, bool>& p_map);
};

#endif // DEBUG_ENABLED

class ShaderLanguage
{
public:
	using TkPos = Pair<int, int>;

	enum TokenType
	{
		TK_EMPTY,
		TK_IDENTIFIER,
		TK_TRUE,
		TK_FALSE,
		TK_FLOAT_CONSTANT,
		TK_INT_CONSTANT,
		TK_UINT_CONSTANT,
		TK_STRING_CONSTANT,
		TK_TYPE_VOID,
		TK_TYPE_BOOL,
		TK_TYPE_BVEC2,
		TK_TYPE_BVEC3,
		TK_TYPE_BVEC4,
		TK_TYPE_INT,
		TK_TYPE_IVEC2,
		TK_TYPE_IVEC3,
		TK_TYPE_IVEC4,
		TK_TYPE_UINT,
		TK_TYPE_UVEC2,
		TK_TYPE_UVEC3,
		TK_TYPE_UVEC4,
		TK_TYPE_FLOAT,
		TK_TYPE_VEC2,
		TK_TYPE_VEC3,
		TK_TYPE_VEC4,
		TK_TYPE_MAT2,
		TK_TYPE_MAT3,
		TK_TYPE_MAT4,
		TK_TYPE_SAMPLER2D,
		TK_TYPE_ISAMPLER2D,
		TK_TYPE_USAMPLER2D,
		TK_TYPE_SAMPLER2DARRAY,
		TK_TYPE_ISAMPLER2DARRAY,
		TK_TYPE_USAMPLER2DARRAY,
		TK_TYPE_SAMPLER3D,
		TK_TYPE_ISAMPLER3D,
		TK_TYPE_USAMPLER3D,
		TK_TYPE_SAMPLERCUBE,
		TK_TYPE_SAMPLERCUBEARRAY,
		TK_TYPE_SAMPLEREXT,
		TK_INTERPOLATION_FLAT,
		TK_INTERPOLATION_SMOOTH,
		TK_CONST,
		TK_STRUCT,
		TK_PRECISION_LOW,
		TK_PRECISION_MID,
		TK_PRECISION_HIGH,
		TK_OP_EQUAL,
		TK_OP_NOT_EQUAL,
		TK_OP_LESS,
		TK_OP_LESS_EQUAL,
		TK_OP_GREATER,
		TK_OP_GREATER_EQUAL,
		TK_OP_AND,
		TK_OP_OR,
		TK_OP_NOT,
		TK_OP_ADD,
		TK_OP_SUB,
		TK_OP_MUL,
		TK_OP_DIV,
		TK_OP_MOD,
		TK_OP_SHIFT_LEFT,
		TK_OP_SHIFT_RIGHT,
		TK_OP_ASSIGN,
		TK_OP_ASSIGN_ADD,
		TK_OP_ASSIGN_SUB,
		TK_OP_ASSIGN_MUL,
		TK_OP_ASSIGN_DIV,
		TK_OP_ASSIGN_MOD,
		TK_OP_ASSIGN_SHIFT_LEFT,
		TK_OP_ASSIGN_SHIFT_RIGHT,
		TK_OP_ASSIGN_BIT_AND,
		TK_OP_ASSIGN_BIT_OR,
		TK_OP_ASSIGN_BIT_XOR,
		TK_OP_BIT_AND,
		TK_OP_BIT_OR,
		TK_OP_BIT_XOR,
		TK_OP_BIT_INVERT,
		TK_OP_INCREMENT,
		TK_OP_DECREMENT,
		TK_CF_IF,
		TK_CF_ELSE,
		TK_CF_FOR,
		TK_CF_WHILE,
		TK_CF_DO,
		TK_CF_SWITCH,
		TK_CF_CASE,
		TK_CF_DEFAULT,
		TK_CF_BREAK,
		TK_CF_CONTINUE,
		TK_CF_RETURN,
		TK_CF_DISCARD,
		TK_BRACKET_OPEN,
		TK_BRACKET_CLOSE,
		TK_CURLY_BRACKET_OPEN,
		TK_CURLY_BRACKET_CLOSE,
		TK_PARENTHESIS_OPEN,
		TK_PARENTHESIS_CLOSE,
		TK_QUESTION,
		TK_COMMA,
		TK_COLON,
		TK_SEMICOLON,
		TK_PERIOD,
		TK_UNIFORM,
		TK_UNIFORM_GROUP,
		TK_INSTANCE,
		TK_GLOBAL,
		TK_VARYING,
		TK_ARG_IN,
		TK_ARG_OUT,
		TK_ARG_INOUT,
		TK_RENDER_MODE,
		TK_STENCIL_MODE,
		TK_HINT_DEFAULT_WHITE_TEXTURE,
		TK_HINT_DEFAULT_BLACK_TEXTURE,
		TK_HINT_DEFAULT_TRANSPARENT_TEXTURE,
		TK_HINT_NORMAL_TEXTURE,
		TK_HINT_ROUGHNESS_NORMAL_TEXTURE,
		TK_HINT_ROUGHNESS_R,
		TK_HINT_ROUGHNESS_G,
		TK_HINT_ROUGHNESS_B,
		TK_HINT_ROUGHNESS_A,
		TK_HINT_ROUGHNESS_GRAY,
		TK_HINT_ANISOTROPY_TEXTURE,
		TK_HINT_SOURCE_COLOR,
		TK_HINT_COLOR_CONVERSION_DISABLED,
		TK_HINT_RANGE,
		TK_HINT_ENUM,
		TK_HINT_INSTANCE_INDEX,
		TK_HINT_SCREEN_TEXTURE,
		TK_HINT_NORMAL_ROUGHNESS_TEXTURE,
		TK_HINT_DEPTH_TEXTURE,
		TK_HINT_BLIT_SOURCE0,
		TK_HINT_BLIT_SOURCE1,
		TK_HINT_BLIT_SOURCE2,
		TK_HINT_BLIT_SOURCE3,
		TK_FILTER_NEAREST,
		TK_FILTER_LINEAR,
		TK_FILTER_NEAREST_MIPMAP,
		TK_FILTER_LINEAR_MIPMAP,
		TK_FILTER_NEAREST_MIPMAP_ANISOTROPIC,
		TK_FILTER_LINEAR_MIPMAP_ANISOTROPIC,
		TK_REPEAT_ENABLE,
		TK_REPEAT_DISABLE,
		TK_SHADER_TYPE,
		TK_CURSOR,
		TK_ERROR,
		TK_EOF,
		TK_MAX
	};

/* COMPILER */

// lame work around to Apple defining this as a macro in 10.12 SDK
#ifdef TYPE_BOOL
#undef TYPE_BOOL
#endif

	enum DataType
	{
		TYPE_VOID,
		TYPE_BOOL,
		TYPE_BVEC2,
		TYPE_BVEC3,
		TYPE_BVEC4,
		TYPE_INT,
		TYPE_IVEC2,
		TYPE_IVEC3,
		TYPE_IVEC4,
		TYPE_UINT,
		TYPE_UVEC2,
		TYPE_UVEC3,
		TYPE_UVEC4,
		TYPE_FLOAT,
		TYPE_VEC2,
		TYPE_VEC3,
		TYPE_VEC4,
		TYPE_MAT2,
		TYPE_MAT3,
		TYPE_MAT4,
		TYPE_SAMPLER2D,
		TYPE_ISAMPLER2D,
		TYPE_USAMPLER2D,
		TYPE_SAMPLER2DARRAY,
		TYPE_ISAMPLER2DARRAY,
		TYPE_USAMPLER2DARRAY,
		TYPE_SAMPLER3D,
		TYPE_ISAMPLER3D,
		TYPE_USAMPLER3D,
		TYPE_SAMPLERCUBE,
		TYPE_SAMPLERCUBEARRAY,
		TYPE_SAMPLEREXT,
		TYPE_STRUCT,
		TYPE_MAX
	};

	enum DataPrecision
	{
		PRECISION_LOWP,
		PRECISION_MEDIUMP,
		PRECISION_HIGHP,
		PRECISION_DEFAULT,
	};

	enum DataInterpolation
	{
		INTERPOLATION_FLAT,
		INTERPOLATION_SMOOTH,
		INTERPOLATION_DEFAULT,
	};

	enum Operator
	{
		OP_EQUAL,
		OP_NOT_EQUAL,
		OP_LESS,
		OP_LESS_EQUAL,
		OP_GREATER,
		OP_GREATER_EQUAL,
		OP_AND,
		OP_OR,
		OP_NOT,
		OP_NEGATE,
		OP_ADD,
		OP_SUB,
		OP_MUL,
		OP_DIV,
		OP_MOD,
		OP_SHIFT_LEFT,
		OP_SHIFT_RIGHT,
		OP_ASSIGN,
		OP_ASSIGN_ADD,
		OP_ASSIGN_SUB,
		OP_ASSIGN_MUL,
		OP_ASSIGN_DIV,
		OP_ASSIGN_MOD,
		OP_ASSIGN_SHIFT_LEFT,
		OP_ASSIGN_SHIFT_RIGHT,
		OP_ASSIGN_BIT_AND,
		OP_ASSIGN_BIT_OR,
		OP_ASSIGN_BIT_XOR,
		OP_BIT_AND,
		OP_BIT_OR,
		OP_BIT_XOR,
		OP_BIT_INVERT,
		OP_INCREMENT,
		OP_DECREMENT,
		OP_SELECT_IF,
		OP_SELECT_ELSE, // used only internally, then only IF appears with 3 arguments
		OP_POST_INCREMENT,
		OP_POST_DECREMENT,
		OP_CALL,
		OP_CONSTRUCT,
		OP_STRUCT,
		OP_INDEX,
		OP_EMPTY,
		OP_MAX
	};

	enum FlowOperation
	{
		FLOW_OP_IF,
		FLOW_OP_RETURN,
		FLOW_OP_FOR,
		FLOW_OP_WHILE,
		FLOW_OP_DO,
		FLOW_OP_BREAK,
		FLOW_OP_SWITCH,
		FLOW_OP_CASE,
		FLOW_OP_DEFAULT,
		FLOW_OP_CONTINUE,
		FLOW_OP_DISCARD
	};

	enum ArgumentQualifier
	{
		ARGUMENT_QUALIFIER_IN,
		ARGUMENT_QUALIFIER_OUT,
		ARGUMENT_QUALIFIER_INOUT,
	};

	enum SubClassTag
	{
		TAG_GLOBAL,
		TAG_ARRAY,
	};

	enum TextureFilter
	{
		FILTER_NEAREST,
		FILTER_LINEAR,
		FILTER_NEAREST_MIPMAP,
		FILTER_LINEAR_MIPMAP,
		FILTER_NEAREST_MIPMAP_ANISOTROPIC,
		FILTER_LINEAR_MIPMAP_ANISOTROPIC,
		FILTER_DEFAULT,
	};

	enum TextureRepeat
	{
		REPEAT_DISABLE,
		REPEAT_ENABLE,
		REPEAT_DEFAULT,
	};

	enum
	{
		MAX_INSTANCE_UNIFORM_INDICES = 16
	};

	using VaryingFunctionNames = std::array<String, 3>;

	union Scalar
	{
		bool boolean = false;
		float real;
		int32_t sint;
		uint32_t uint;
	};

	struct Node
	{
		Node* next = nullptr;

		enum Type
		{
			NODE_TYPE_SHADER,
			NODE_TYPE_FUNCTION,
			NODE_TYPE_BLOCK,
			NODE_TYPE_VARIABLE,
			NODE_TYPE_VARIABLE_DECLARATION,
			NODE_TYPE_CONSTANT,
			NODE_TYPE_OPERATOR,
			NODE_TYPE_CONTROL_FLOW,
			NODE_TYPE_MEMBER,
			NODE_TYPE_ARRAY,
			NODE_TYPE_ARRAY_CONSTRUCT,
			NODE_TYPE_STRUCT,
		};

		enum BlockType
		{
			BLOCK_TYPE_STANDARD,
			BLOCK_TYPE_FOR_INIT,
			BLOCK_TYPE_FOR_CONDITION,
			BLOCK_TYPE_FOR_EXPRESSION,
			BLOCK_TYPE_SWITCH,
			BLOCK_TYPE_CASE,
			BLOCK_TYPE_DEFAULT,
		};

		using Declaration = Pair<Pair<String, uint32_t>, Pair<Node*, Pair<Vector<Node*>, bool>>>;

		struct Variable
		{
			DataType type;
			String struct_name;
			DataPrecision precision;
			int line;
			int array_size;
			bool is_const;
			Vector<Scalar> values;
		};

		struct Argument
		{
			ArgumentQualifier qualifier;
			String name;
			DataType type;
			String struct_name;
			DataPrecision precision;
			bool tex_argument_check;
			TextureFilter tex_argument_filter;
			TextureRepeat tex_argument_repeat;
			bool tex_builtin_check;
			String tex_builtin;
			int tex_hint = 0;
			bool is_const;
			int array_size;

			HashMap<String, HashSet<int>> tex_argument_connect;
		};

		Type type;

		// Expression / statement AST fields:
		DataType return_cache = TYPE_VOID;
		DataPrecision return_precision_cache = PRECISION_DEFAULT;
		int return_array_size = 0;
		Operator op = OP_EQUAL;
		DataType datatype_cache = TYPE_VOID;
		DataType datatype = TYPE_VOID;
		DataType basetype = TYPE_VOID;
		DataPrecision precision = PRECISION_DEFAULT;
		FlowOperation flow_op = FLOW_OP_IF;
		int array_size = 0;
		bool is_const = false;
		bool is_local = false;
		bool basetype_const = false;
		bool has_swizzling_duplicates = false;
		String name;
		String rname;
		String struct_name;
		String base_struct_name;
		Node* owner = nullptr;
		Node* index_expression = nullptr;
		Node* call_expression = nullptr;
		Node* assign_expression = nullptr;
		Vector<Node*> arguments;
		Vector<Scalar> values;
		Vector<Declaration> declarations;
		Vector<Declaration> array_declarations;
		Vector<Node*> initializer;
		Vector<Node*> expressions;
		Vector<Node*> blocks;
		List<Node*> members;

		// Block AST fields:
		Node* parent_function = nullptr;
		Node* parent_block = nullptr;
		int block_type = BLOCK_TYPE_STANDARD;
		SubClassTag block_tag = SubClassTag::TAG_GLOBAL;
		HashMap<String, Variable> variables;
		List<Node*> statements;
		bool single_statement = false;
		bool use_comma_between_statements = false;
		bool use_op_eval = true;
		DataType expected_type = TYPE_VOID;
		HashSet<int> constants;

		// Function AST fields:
		DataType return_type = TYPE_VOID;
		String return_struct_name;
		DataPrecision return_precision = PRECISION_DEFAULT;
		Vector<Argument> func_arguments;
		Node* body = nullptr;
		bool can_discard = false;

		DataType get_datatype() const
		{
			switch (type) {
			case NODE_TYPE_FUNCTION:
				return return_type;
			case NODE_TYPE_OPERATOR:
				return return_cache;
			case NODE_TYPE_VARIABLE:
				return datatype_cache;
			case NODE_TYPE_VARIABLE_DECLARATION:
			case NODE_TYPE_ARRAY_CONSTRUCT:
			case NODE_TYPE_CONSTANT:
				return datatype;
			case NODE_TYPE_ARRAY:
				return call_expression ? call_expression->get_datatype() : datatype_cache;
			case NODE_TYPE_MEMBER:
				return call_expression ? call_expression->get_datatype() : datatype;
			default:
				return TYPE_VOID;
			}
		}

		String get_datatype_name() const
		{
			switch (type) {
			case NODE_TYPE_FUNCTION:
				return return_struct_name;
			case NODE_TYPE_OPERATOR:
			case NODE_TYPE_VARIABLE:
			case NODE_TYPE_ARRAY_CONSTRUCT:
			case NODE_TYPE_CONSTANT:
				return struct_name;
			case NODE_TYPE_ARRAY:
			case NODE_TYPE_MEMBER:
				return call_expression ? call_expression->get_datatype_name() : struct_name;
			default:
				return "";
			}
		}

		int get_array_size() const
		{
			switch (type) {
			case NODE_TYPE_FUNCTION:
			case NODE_TYPE_OPERATOR:
				return return_array_size;
			case NODE_TYPE_ARRAY:
			case NODE_TYPE_MEMBER:
				return (index_expression || call_expression) ? 0 : array_size;
			case NODE_TYPE_ARRAY_CONSTRUCT:
				return initializer.size();
			case NODE_TYPE_CONSTANT:
				return array_size;
			default:
				return 0;
			}
		}

		bool is_indexed() const
		{
			switch (type) {
			case NODE_TYPE_OPERATOR:
				return op == OP_INDEX;
			case NODE_TYPE_ARRAY:
				return index_expression != nullptr;
			case NODE_TYPE_MEMBER:
				return index_expression != nullptr || call_expression != nullptr;
			default:
				return false;
			}
		}

		Vector<Scalar> get_values() const
		{
			if (type == NODE_TYPE_OPERATOR || type == NODE_TYPE_CONSTANT) {
				return values;
			}
			return Vector<Scalar>();
		}

		Node(Type t) : type(t) {}
		~Node() {}
	};

	using OperatorNode = Node;
	using VariableNode = Node;
	using VariableDeclarationNode = Node;
	using ArrayNode = Node;
	using ArrayConstructNode = Node;
	using ConstantNode = Node;
	using ControlFlowNode = Node;
	using MemberNode = Node;
	using StructNode = Node;
	using BlockNode = Node;
	using FunctionNode = Node;

	template <typename T> T* alloc_node()
	{
		T* node = memnew(T);
		node->next = nodes;
		nodes = node;
		return node;
	}

	Node* alloc_node(Node::Type p_type)
	{
		Node* node = memnew(Node(p_type));
		node->next = nodes;
		nodes = node;
		return node;
	}

	Node* nodes = nullptr;

	struct ShaderNode : public Node
	{
		struct Constant
		{
			String name;
			DataType type;
			String struct_name;
			DataPrecision precision;
			Node* initializer = nullptr;
			int array_size;
		};

		using Function = std::tuple<String, String, FunctionNode*, HashSet<String>, bool>;

		using Struct = Pair<String, StructNode*>;

		struct Varying
		{
			enum Stage
			{
				STAGE_UNKNOWN,
				STAGE_VERTEX,
				STAGE_FRAGMENT,
			};

			Stage stage = STAGE_UNKNOWN;
			DataType type = TYPE_VOID;
			DataInterpolation interpolation = INTERPOLATION_FLAT;
			DataPrecision precision = PRECISION_DEFAULT;
			int array_size = 0;
			TkPos tkpos;

			uint32_t get_size() const
			{
				uint32_t size = 1;
				if (array_size > 0) {
					size = (uint32_t)array_size;
				}

				switch (type) {
				case TYPE_MAT2:
					size *= 2;
					break;
				case TYPE_MAT3:
					size *= 3;
					break;
				case TYPE_MAT4:
					size *= 4;
					break;
				default:
					break;
				}
				return size;
			}

			Varying() {}
		};

		struct Uniform
		{
			enum Hint
			{
				HINT_NONE,
				HINT_RANGE,
				HINT_ENUM,
				HINT_SOURCE_COLOR,
				HINT_COLOR_CONVERSION_DISABLED,
				HINT_NORMAL,
				HINT_ROUGHNESS_NORMAL,
				HINT_ROUGHNESS_R,
				HINT_ROUGHNESS_G,
				HINT_ROUGHNESS_B,
				HINT_ROUGHNESS_A,
				HINT_ROUGHNESS_GRAY,
				HINT_DEFAULT_BLACK,
				HINT_DEFAULT_WHITE,
				HINT_DEFAULT_TRANSPARENT,
				HINT_ANISOTROPY,
				HINT_SCREEN_TEXTURE,
				HINT_BLIT_SOURCE0,
				HINT_BLIT_SOURCE1,
				HINT_BLIT_SOURCE2,
				HINT_BLIT_SOURCE3,
				HINT_NORMAL_ROUGHNESS_TEXTURE,
				HINT_DEPTH_TEXTURE,
				HINT_MAX
			};

			enum Scope
			{
				SCOPE_LOCAL,
				SCOPE_INSTANCE,
				SCOPE_GLOBAL,
			};

			int order = 0;
			int prop_order = 0;
			int texture_order = 0;
			int texture_binding = 0;
			DataType type = TYPE_VOID;
			DataPrecision precision = PRECISION_DEFAULT;
			int array_size = 0;
			Vector<Scalar> default_value;
			Scope scope = SCOPE_LOCAL;
			Hint hint = HINT_NONE;
			bool use_color = false;
			TextureFilter filter = FILTER_DEFAULT;
			TextureRepeat repeat = REPEAT_DEFAULT;
			float hint_range[3];
			PackedStringArray hint_enum_names;
			int instance_index = 0;
			String group;

			_FORCE_INLINE_ bool is_texture() const
			{
				// Order is assigned to -1 for texture uniforms.
				return order < 0;
			}

			Uniform()
			{
				hint_range[0] = 0.0f;
				hint_range[1] = 1.0f;
				hint_range[2] = 0.001f;
			}
		};

		HashMap<String, Constant> constants;
		HashMap<String, Varying> varyings;
		HashMap<String, Uniform> uniforms;
		HashMap<String, Struct> structs;
		HashMap<String, Function> functions;
		Vector<String> render_modes;
		Vector<String> stencil_modes;
		int stencil_reference = -1;

		Vector<Function> vfunctions;
		Vector<Constant> vconstants;
		Vector<Struct> vstructs;

		ShaderNode() : Node(NODE_TYPE_SHADER) {}
	};


	struct Expression
	{
		bool is_op;

		union
		{
			Operator op;
			Node* node = nullptr;
		};
	};

	using ExpressionInfo = Pair<Vector<Expression>*, Pair<TokenType, bool>>;


	enum CompletionType
	{
		COMPLETION_NONE,
		COMPLETION_SHADER_TYPE,
		COMPLETION_RENDER_MODE,
		COMPLETION_STENCIL_MODE,
		COMPLETION_MAIN_FUNCTION,
		COMPLETION_IDENTIFIER,
		COMPLETION_FUNCTION_CALL,
		COMPLETION_CALL_ARGUMENTS,
		COMPLETION_INDEX,
		COMPLETION_STRUCT,
		COMPLETION_HINT,
	};

	struct Token
	{
		TokenType type;
		String text;
		double constant;
		uint16_t line;

		bool is_integer_constant() const
		{
			return type == TK_INT_CONSTANT || type == TK_UINT_CONSTANT;
		}
	};

	static String get_operator_text(Operator p_op);
	static String get_token_text(Token p_token);

	static bool is_token_datatype(TokenType p_type);
	static bool is_token_variable_datatype(TokenType p_type);
	static DataType get_token_datatype(TokenType p_type);
	static bool is_token_interpolation(TokenType p_type);
	static DataInterpolation get_token_interpolation(TokenType p_type);
	static bool is_token_precision(TokenType p_type);
	static bool is_token_arg_qual(TokenType p_type);
	static DataPrecision get_token_precision(TokenType p_type);
	static String get_precision_name(DataPrecision p_type);
	static String get_interpolation_name(DataInterpolation p_interpolation);
	static String get_datatype_name(DataType p_type);
	static String get_uniform_hint_name(ShaderNode::Uniform::Hint p_hint);
	static String get_texture_filter_name(TextureFilter p_filter);
	static String get_texture_repeat_name(TextureRepeat p_repeat);
	static bool is_token_nonvoid_datatype(TokenType p_type);
	static bool is_token_operator(TokenType p_type);
	static bool is_token_operator_assign(TokenType p_type);
	static bool is_token_hint(TokenType p_type);

	static bool convert_constant(
		ConstantNode* p_constant, DataType p_to_type, Scalar* p_value = nullptr);
	static DataType get_scalar_type(DataType p_type);
	static int get_cardinality(DataType p_type);
	static bool is_scalar_type(DataType p_type);
	static bool is_float_type(DataType p_type);
	static bool is_sampler_type(DataType p_type);
	static bool is_hint_color(ShaderNode::Uniform::Hint p_hint);
	static uint32_t get_datatype_size(DataType p_type);
	static uint32_t get_datatype_component_count(DataType p_type);

	static void get_keyword_list(List<String>* r_keywords);
	static bool is_control_flow_keyword(String p_keyword);
	static void get_builtin_funcs(List<String>* r_keywords);

	static SafeNumeric<int> instance_counter;

	using BuiltInInfo = Pair<Pair<DataType, bool>, Vector<Scalar>>;

	using StageFunctionInfo = Pair<Vector<Pair<String, DataType>>, Pair<DataType, String>>;

	using ModeInfo = Pair<String, Vector<String>>;

	using FunctionInfo = Pair<Pair<HashMap<String, BuiltInInfo>, HashMap<String, StageFunctionInfo>>, Pair<bool, bool>>;

	static bool has_builtin(const HashMap<String, ShaderLanguage::FunctionInfo>& p_functions,
		const String& p_name, bool p_check_global_funcs = false);

	typedef DataType (*GlobalShaderUniformGetTypeFunc)(const String& p_name);

	using FilePosition = Pair<String, int>;

private:
	using KeyWord = Pair<TokenType, const char*>;

	static const KeyWord keyword_list[];

	GlobalShaderUniformGetTypeFunc global_shader_uniform_get_type_func = nullptr;

	bool error_set = false;
	String error_str;
	int error_line = 0;

	Vector<FilePosition> include_positions;
	HashSet<String> include_markers_handled;
	HashMap<String, int> function_overload_count;

	// Additional function information (eg. call hierarchy). No need to expose it to compiler.
	struct CallInfo
	{
		enum ItemType
		{
			ITEM_TYPE_BUILTIN,
			ITEM_TYPE_VARYING,
		};
		using Item = Pair<ItemType, TkPos>;

		String name;
		List<Pair<String, Item>> uses_restricted_items;
		List<CallInfo*> calls;
	};

	RBMap<String, CallInfo> calls_info;

#ifdef DEBUG_ENABLED
	using Usage = Pair<int, bool>;

	HashMap<String, Usage> used_constants;
	HashMap<String, Usage> used_varyings;
	HashMap<String, Usage> used_uniforms;
	HashMap<String, Usage> used_functions;
	HashMap<String, Usage> used_structs;
	HashMap<ShaderWarning::Code, HashMap<String, Usage>*> warnings_check_map;

	HashMap<String, HashMap<String, Usage>> used_local_vars;
	HashMap<ShaderWarning::Code, HashMap<String, HashMap<String, Usage>>*>
		warnings_check_map2;

	List<ShaderWarning> warnings;

	bool check_warnings = false;
	uint32_t warning_flags = 0;
	void _check_warning_accums();
#endif // DEBUG_ENABLED

	String code;
	int char_idx = 0;
	int tk_line = 0;

	String shader_type_identifier;
	String current_function;
	bool is_const_decl = false;
	String last_name;
	bool is_shader_inc = false;

	String current_uniform_group_name;

	VaryingFunctionNames varying_function_names = {"fragment", "vertex", "light"};
	uint32_t base_varying_index = 0;

	TkPos _get_tkpos() { return TkPos(char_idx, tk_line); }

	void _set_tkpos(TkPos p_pos)
	{
		char_idx = p_pos.first;
		tk_line = p_pos.second;
	}

	void _set_error(const String& p_str)
	{
		if (error_set) {
			return;
		}

		error_line = tk_line;
		error_set = true;
		error_str = p_str;
		include_positions.write[include_positions.size() - 1].second = tk_line;
	}

	void _set_expected_error(const String& p_what)
	{
		_set_error(vformat(RTR("Expected a '%s'."), p_what));
	}

	void _set_expected_error(const String& p_first, const String p_second)
	{
		_set_error(vformat(RTR("Expected a '%s' or '%s'."), p_first, p_second));
	}

	void _set_expected_after_error(const String& p_what, const String& p_after)
	{
		_set_error(vformat(RTR("Expected a '%s' after '%s'."), p_what, p_after));
	}

	void _set_redefinition_error(const String& p_what)
	{
		_set_error(vformat(RTR("Redefinition of '%s'."), p_what));
	}

	void _set_parsing_error() { _set_error("Parser bug."); }

	static const char* token_names[TK_MAX];

	Token _make_token(TokenType p_type, const String& p_text = String());
	Token _get_token();
	bool _lookup_next(Token& r_tk);
	Token _peek();

	ShaderNode* shader = nullptr;

	enum IdentifierType
	{
		IDENTIFIER_FUNCTION,
		IDENTIFIER_UNIFORM,
		IDENTIFIER_VARYING,
		IDENTIFIER_FUNCTION_ARGUMENT,
		IDENTIFIER_LOCAL_VAR,
		IDENTIFIER_BUILTIN_VAR,
		IDENTIFIER_CONSTANT,
		IDENTIFIER_MAX,
	};

	IdentifierType last_type = IDENTIFIER_MAX;

	bool _find_identifier(const BlockNode* p_block, bool p_allow_reassign,
		const FunctionInfo& p_function_info, const String& p_identifier,
		DataType* r_data_type = nullptr, IdentifierType* r_type = nullptr,
		bool* r_is_const = nullptr, int* r_array_size = nullptr,
		String* r_struct_name = nullptr, Vector<Scalar>* r_constant_values = nullptr);
#ifdef DEBUG_ENABLED
	void _parse_used_identifier(
		const String& p_identifier, IdentifierType p_type, const String& p_function);
#endif // DEBUG_ENABLED
	bool _is_operator_assign(Operator p_op) const;
	bool _validate_assign(
		Node* p_node, const FunctionInfo& p_function_info, String* r_message = nullptr);
	bool _validate_operator(const BlockNode* p_block, const FunctionInfo& p_function_info,
		OperatorNode* p_op, DataType* r_ret_type = nullptr, int* r_ret_size = nullptr,
		String* r_ret_struct_name = nullptr);

	Vector<Scalar> _get_node_values(
		const BlockNode* p_block, const FunctionInfo& p_function_info, Node* p_node);
	bool _eval_operator(
		const BlockNode* p_block, const FunctionInfo& p_function_info, OperatorNode* p_op);
	Scalar _eval_unary_scalar(const Scalar& p_a, Operator p_op, DataType p_ret_type);
	Scalar _eval_scalar(
		const Scalar& p_a, const Scalar& p_b, Operator p_op, DataType p_ret_type, bool& r_is_valid);
	Vector<Scalar> _eval_unary_vector(
		const Vector<Scalar>& p_va, DataType p_ret_type, Operator p_op);
	Vector<Scalar> _eval_vector(const Vector<Scalar>& p_va, const Vector<Scalar>& p_vb,
		DataType p_left_type, DataType p_right_type, DataType p_ret_type, Operator p_op,
		bool& r_is_valid);
	Vector<Scalar> _eval_vector_transform(const Vector<Scalar>& p_va, const Vector<Scalar>& p_vb,
		DataType p_left_type, DataType p_right_type, DataType p_ret_type);


	struct BuiltinFuncDef
	{
		enum
		{
			MAX_ARGS = 5
		};

		const char* name;
		DataType rettype;
		const DataType args[MAX_ARGS];
		const char* args_names[MAX_ARGS];
		SubClassTag tag;
		bool high_end;
	};

	static constexpr int BUILTIN_FUNC_OUT_MAX_ARGS = 2;
	using BuiltinFuncOutArgs = Pair<const char*, std::array<int, BUILTIN_FUNC_OUT_MAX_ARGS>>;
	using BuiltinFuncConstArgs = Pair<const char*, std::array<int, 3>>;

	CompletionType completion_type;
	ShaderNode::Uniform::Hint current_uniform_hint = ShaderNode::Uniform::HINT_NONE;
	TextureFilter current_uniform_filter = FILTER_DEFAULT;
	TextureRepeat current_uniform_repeat = REPEAT_DEFAULT;
	bool current_uniform_instance_index_defined = false;
	int completion_line = 0;
	BlockNode* completion_block = nullptr;
	DataType completion_base;
	bool completion_base_array = false;
	SubClassTag completion_class;
	String completion_function;
	String completion_struct;
	int completion_argument = 0;

#ifdef DEBUG_ENABLED
	uint32_t keyword_completion_context;
#endif // DEBUG_ENABLED

	const HashMap<String, FunctionInfo>* stages = nullptr;
	bool is_supported_frag_only_funcs = false;
	bool is_discard_supported = false;

	bool _get_completable_identifier(
		BlockNode* p_block, CompletionType p_type, String& identifier);
	static const BuiltinFuncDef builtin_func_defs[];
	static const BuiltinFuncOutArgs builtin_func_out_args[];
	static const BuiltinFuncConstArgs builtin_func_const_args[];
	static const char* const frag_only_func_defs[];

	static bool is_const_suffix_lut_initialized;

	Error _validate_precision(DataType p_type, DataPrecision p_precision);
	bool _compare_datatypes(DataType p_datatype_a, String p_datatype_name_a, int p_array_size_a,
		DataType p_datatype_b, String p_datatype_name_b, int p_array_size_b);
	bool _compare_datatypes_in_nodes(Node* a, Node* b);

	bool _validate_function_call(BlockNode* p_block, const FunctionInfo& p_function_info,
		OperatorNode* p_func, DataType* r_ret_type, String* r_ret_type_str,
		bool* r_is_custom_function = nullptr);
	bool _parse_function_arguments(BlockNode* p_block, const FunctionInfo& p_function_info,
		OperatorNode* p_func, int* r_complete_arg = nullptr);
	ShaderNode::Uniform::Hint _sanitize_hint(ShaderNode::Uniform::Hint p_hint);
	bool _propagate_function_call_sampler_uniform_settings(const String& p_name, int p_argument,
		TextureFilter p_filter, TextureRepeat p_repeat, ShaderNode::Uniform::Hint p_hint);
	bool _propagate_function_call_sampler_builtin_reference(
		const String& p_name, int p_argument, const String& p_builtin);
	bool _validate_varying_assign(ShaderNode::Varying& p_varying, String* r_message);
	bool _check_node_constness(const Node* p_node) const;

	bool _check_restricted_func(
		const String& p_name, const String& p_current_function) const;
	bool _validate_restricted_func(
		const String& p_call_name, const CallInfo* p_func_info, bool p_is_builtin_hint = false);

	Node* _parse_expression(BlockNode* p_block, const FunctionInfo& p_function_info,
		const ExpressionInfo* p_previous_expression_info = nullptr);
	Error _parse_array_size(BlockNode* p_block, const FunctionInfo& p_function_info,
		bool p_forbid_unknown_size, Node** r_size_expression, int* r_array_size,
		bool* r_unknown_size);
	Node* _parse_array_constructor(BlockNode* p_block, const FunctionInfo& p_function_info);
	Node* _parse_array_constructor(BlockNode* p_block, const FunctionInfo& p_function_info,
		DataType p_type, const String& p_struct_name, int p_array_size);
	ShaderLanguage::Node* _reduce_expression(BlockNode* p_block, ShaderLanguage::Node* p_node);

	Node* _parse_and_reduce_expression(BlockNode* p_block, const FunctionInfo& p_function_info,
		const ExpressionInfo* p_previous_expression_info = nullptr);
	Error _parse_block(BlockNode* p_block, const FunctionInfo& p_function_info,
		bool p_just_one = false, bool p_can_break = false, bool p_can_continue = false);
	String _get_shader_type_list(const HashSet<String>& p_shader_types) const;
	String _get_qualifier_str(ArgumentQualifier p_qualifier) const;

	bool _parse_numeric_constant_expression(const FunctionInfo& p_function_info, float& r_constant);
	Error _parse_shader(const HashMap<String, FunctionInfo>& p_functions,
		const Vector<ModeInfo>& p_render_modes, const Vector<ModeInfo>& p_stencil_modes,
		const HashSet<String>& p_shader_types);

	Error _find_last_flow_op_in_block(BlockNode* p_block, FlowOperation p_op);
	Error _find_last_flow_op_in_op(ControlFlowNode* p_flow, FlowOperation p_op);

	Error _parse_shader_mode(bool p_is_stencil, const Vector<ModeInfo>& p_modes,
		HashMap<String, String>& r_defined_modes);

public:
#ifdef DEBUG_ENABLED
	List<ShaderWarning>::Element* get_warnings_ptr();

	void enable_warning_checking(bool p_enabled);
	bool is_warning_checking_enabled() const;

	void set_warning_flags(uint32_t p_flags);
	uint32_t get_warning_flags() const;
#endif // DEBUG_ENABLED

	// static void get_keyword_list(ShaderType p_type,List<String> *p_keywords);

	static void finish();
	void clear();

	static String get_shader_type(const String& p_code);
	static bool is_builtin_func_out_parameter(const String& p_name, int p_param);

	using ShaderCompileInfo = std::tuple<HashMap<String, FunctionInfo>, Vector<ModeInfo>, Vector<ModeInfo>, VaryingFunctionNames, HashSet<String>, GlobalShaderUniformGetTypeFunc, bool, uint32_t>;
	static ShaderCompileInfo make_shader_compile_info()
	{
		return ShaderCompileInfo(HashMap<String, FunctionInfo>(), Vector<ModeInfo>(), Vector<ModeInfo>(), VaryingFunctionNames{"fragment", "vertex", "light"}, HashSet<String>(), nullptr, false, 0);
	}

	Error compile(const String& p_code, const ShaderCompileInfo& p_info);

	String get_error_text();
	Vector<FilePosition> get_include_positions();

	CompletionType get_completion_type() const { return completion_type; }

	int get_error_line();

	ShaderNode* get_shader();

	String token_debug(const String& p_code);

	ShaderLanguage();
	~ShaderLanguage();
};

#include "core/math/vector2.h"

class ShaderCompiler final
{
public:
	enum Stage
	{
		STAGE_VERTEX,
		STAGE_FRAGMENT,
		STAGE_COMPUTE,
		STAGE_RAYGEN,
		STAGE_ANY_HIT,
		STAGE_CLOSEST_HIT,
		STAGE_MISS,
		STAGE_INTERSECTION,
		STAGE_MAX
	};

	using IdentifierActions = std::tuple<HashMap<String, Stage>, HashMap<String, Pair<int*, int>>, HashMap<String, bool*>, HashMap<String, bool*>, HashMap<String, bool*>, HashMap<String, Pair<int*, int>>, int*, HashMap<String, ShaderLanguage::ShaderNode::Uniform>*>;

	using GeneratedCodeTexture = std::tuple<String, ShaderLanguage::DataType, ShaderLanguage::ShaderNode::Uniform::Hint, bool, ShaderLanguage::TextureFilter, ShaderLanguage::TextureRepeat, bool, int>;
	using GeneratedCode = std::tuple<Vector<String>, Vector<GeneratedCodeTexture>, Vector<uint32_t>, uint32_t, String, std::array<String, STAGE_MAX>, HashMap<String, String>, bool, bool, bool, bool, bool, bool, bool>;
	using DefaultIdentifierActions = std::tuple<HashMap<String, String>, HashMap<String, String>, HashMap<String, String>, HashMap<String, String>, ShaderLanguage::TextureFilter, ShaderLanguage::TextureRepeat, int, int, String, String, String, uint32_t, bool, bool>;
	static inline DefaultIdentifierActions make_default_identifier_actions()
	{
		return DefaultIdentifierActions({}, {}, {}, {}, ShaderLanguage::TextureFilter::FILTER_NEAREST, ShaderLanguage::TextureRepeat::REPEAT_DISABLE, 0, 0, String(), String(), String(), 0, false, false);
	}

private:
	ShaderLanguage parser;

	String _get_sampler_name(
		ShaderLanguage::TextureFilter p_filter, ShaderLanguage::TextureRepeat p_repeat);

	void _dump_function_deps(const ShaderLanguage::ShaderNode* p_node, const String& p_for_func,
		const HashMap<String, String>& p_func_code, String& r_to_add,
		HashSet<String>& added);
	String _dump_node_code(const ShaderLanguage::Node* p_node, int p_level,
		GeneratedCode& r_gen_code, IdentifierActions& p_actions,
		const DefaultIdentifierActions& p_default_actions, bool p_assigning, bool p_scope = true);

	const ShaderLanguage::ShaderNode* shader = nullptr;
	const ShaderLanguage::FunctionNode* function = nullptr;
	String current_func_name;
	String time_name;
	HashSet<String> texture_functions;

	HashSet<String> used_name_defines;
	HashSet<String> used_flag_pointers;
	HashSet<String> used_rmode_defines;
	HashSet<String> internal_functions;
	HashSet<String> fragment_varyings;

	DefaultIdentifierActions actions = make_default_identifier_actions();

	static ShaderLanguage::DataType _get_global_shader_uniform_type(const String& p_name);

public:
	Error compile(RSE::ShaderMode p_mode, const String& p_code, IdentifierActions* p_actions,
		const String& p_path, GeneratedCode& r_gen_code);

	void initialize(DefaultIdentifierActions p_actions);
	ShaderCompiler();
};

#include "core/string/ustring.h"
#include "core/templates/list.h"
#include "core/string/ustring.h"
#include "core/io/ip.h"
#include "core/templates/rb_set.h"
#include "core/io/ip.h"
#include "core/io/ip.h"
#include "core/io/ip.h"

class ShaderInclude : public Resource
{
private:
	String code;
	String include_path;
	HashSet<Ref<ShaderInclude>> dependencies;
	void _dependency_changed();

protected:

public:
	void set_code(const String& p_text);
	String get_code() const;

	void set_include_path(const String& p_path);
};

using Texture = Resource;
class Texture2D;

class Shader : public Resource
{
public:
	// Must be kept in sync with the List<String> of shader types in
	// `servers/rendering/shader_types.cpp`.
	enum Mode
	{
		MODE_SPATIAL,
		MODE_CANVAS_ITEM,
		MODE_PARTICLES,
		MODE_SKY,
		MODE_FOG,
		MODE_TEXTURE_BLIT,
		MODE_MAX
	};

private:
	mutable RID shader_rid;
	mutable String preprocessed_code;
	mutable Mutex shader_rid_mutex;

	Mode mode = MODE_SPATIAL;
	HashSet<Ref<ShaderInclude>> include_dependencies;
	String code;
	String include_path;

	HashMap<String, HashMap<int, Ref<Texture>>> default_textures;

	void _check_shader_rid() const;
	void _dependency_changed();
	void _recompile();
	virtual void _update_shader() const; // used for visual shader

protected:
#ifndef DISABLE_DEPRECATED
	void _set_default_texture_parameter_bind_compat_95126(
		const String& p_name, const Ref<Texture2D>& p_texture, int p_index = 0);
	Ref<Texture2D> _get_default_texture_parameter_bind_compat_95126(
		const String& p_name, int p_index = 0) const;
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	// void set_mode(Mode p_mode);
	virtual Mode get_mode() const;

	virtual void set_path(const String& p_path, bool p_take_over = false) override;
	void set_include_path(const String& p_path);

	void set_code(const String& p_code);
	String get_code() const;

	void inspect_native_shader_code();

	void set_default_texture_parameter(
		const String& p_name, const Ref<Texture>& p_texture, int p_index = 0);
	Ref<Texture> get_default_texture_parameter(const String& p_name, int p_index = 0) const;
	void get_default_texture_parameter_list(List<String>* r_textures) const;

	virtual bool is_text_shader() const;

	virtual RID get_rid() const override;

	Shader();
	~Shader();
};

#include "core/io/net_socket.h"

class Material : public Resource
{
	mutable RID material;
	Ref<Material> next_pass;
	int render_priority;
	bool is_placeholder = false;

	enum
	{
		INIT_STATE_UNINITIALIZED,
		INIT_STATE_INITIALIZING,
		INIT_STATE_READY,
	} init_state = INIT_STATE_UNINITIALIZED;

	void inspect_native_shader_code();

protected:
	_FORCE_INLINE_ void _set_material(RID p_material) const { material = p_material; }

	_FORCE_INLINE_ RID _get_material() const { return material; }

	static void _bind_methods();
	virtual bool _can_do_next_pass() const;
	virtual bool _can_use_render_priority() const;

	void _mark_ready();

public:
	enum
	{
		RENDER_PRIORITY_MAX = RSE::MATERIAL_RENDER_PRIORITY_MAX,
		RENDER_PRIORITY_MIN = RSE::MATERIAL_RENDER_PRIORITY_MIN,
	};

	bool _is_initialized() { return init_state == INIT_STATE_READY; }

	void set_next_pass(const Ref<Material>& p_pass);
	Ref<Material> get_next_pass() const;

	void set_render_priority(int p_priority);
	int get_render_priority() const;

	virtual RID get_rid() const override;
	virtual RID get_shader_rid() const;
	virtual Shader::Mode get_shader_mode() const;

	virtual Ref<Resource> create_placeholder() const;
	bool is_placeholder_material() const { return is_placeholder; }

	Material();
	virtual ~Material();
};

class ShaderMaterial final : public Material
{
	Ref<Shader> shader;

	mutable HashMap<String, String> remap_cache;
	mutable Mutex material_rid_mutex;

protected:
	bool _property_can_revert(const String& p_name) const;

	static void _bind_methods();

#ifdef TOOLS_ENABLED
	void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif

	virtual bool _can_do_next_pass() const override;
	virtual bool _can_use_render_priority() const override;

	void _shader_changed();
	void _check_material_rid() const;

public:
	void set_shader(const Ref<Shader>& p_shader);
	Ref<Shader> get_shader() const;

	virtual Shader::Mode get_shader_mode() const override;

	virtual RID get_rid() const override;
	virtual RID get_shader_rid() const override;

	ShaderMaterial();
	~ShaderMaterial();
};

class StandardMaterial3D final : public Material
{
private:
	mutable Mutex material_rid_mutex;

public:
	enum TextureParam
	{
		TEXTURE_ALBEDO,
		TEXTURE_METALLIC,
		TEXTURE_ROUGHNESS,
		TEXTURE_EMISSION,
		TEXTURE_NORMAL,
		TEXTURE_RIM,
		TEXTURE_CLEARCOAT,
		TEXTURE_FLOWMAP,
		TEXTURE_AMBIENT_OCCLUSION,
		TEXTURE_HEIGHTMAP,
		TEXTURE_SUBSURFACE_SCATTERING,
		TEXTURE_SUBSURFACE_TRANSMITTANCE,
		TEXTURE_BACKLIGHT,
		TEXTURE_REFRACTION,
		TEXTURE_DETAIL_MASK,
		TEXTURE_DETAIL_ALBEDO,
		TEXTURE_DETAIL_NORMAL,
		TEXTURE_ORM,
		TEXTURE_BENT_NORMAL,
		TEXTURE_MAX
	};

	enum TextureFilter
	{
		TEXTURE_FILTER_NEAREST,
		TEXTURE_FILTER_LINEAR,
		TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
		TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
		TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
		TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
		TEXTURE_FILTER_MAX
	};

	enum DetailUV
	{
		DETAIL_UV_1,
		DETAIL_UV_2,
		DETAIL_UV_MAX
	};

	enum Transparency
	{
		TRANSPARENCY_DISABLED,
		TRANSPARENCY_ALPHA,
		TRANSPARENCY_ALPHA_SCISSOR,
		TRANSPARENCY_ALPHA_HASH,
		TRANSPARENCY_ALPHA_DEPTH_PRE_PASS,
		TRANSPARENCY_MAX,
	};

	enum AlphaAntiAliasing
	{
		ALPHA_ANTIALIASING_OFF,
		ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE,
		ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE,
		ALPHA_ANTIALIASING_MAX
	};

	enum ShadingMode
	{
		SHADING_MODE_UNSHADED,
		SHADING_MODE_PER_PIXEL,
		SHADING_MODE_PER_VERTEX,
		SHADING_MODE_MAX
	};

	enum Feature
	{
		FEATURE_EMISSION,
		FEATURE_NORMAL_MAPPING,
		FEATURE_RIM,
		FEATURE_CLEARCOAT,
		FEATURE_ANISOTROPY,
		FEATURE_AMBIENT_OCCLUSION,
		FEATURE_HEIGHT_MAPPING,
		FEATURE_SUBSURFACE_SCATTERING,
		FEATURE_SUBSURFACE_TRANSMITTANCE,
		FEATURE_BACKLIGHT,
		FEATURE_REFRACTION,
		FEATURE_DETAIL,
		FEATURE_BENT_NORMAL_MAPPING,
		FEATURE_MAX
	};

	enum BlendMode
	{
		BLEND_MODE_MIX,
		BLEND_MODE_ADD,
		BLEND_MODE_SUB,
		BLEND_MODE_MUL,
		BLEND_MODE_PREMULT_ALPHA,
		BLEND_MODE_MAX
	};

	enum DepthDrawMode
	{
		DEPTH_DRAW_OPAQUE_ONLY,
		DEPTH_DRAW_ALWAYS,
		DEPTH_DRAW_DISABLED,
		DEPTH_DRAW_MAX
	};

	enum DepthTest
	{
		DEPTH_TEST_DEFAULT,
		DEPTH_TEST_INVERTED,
		DEPTH_TEST_MAX
	};

	enum CullMode
	{
		CULL_BACK,
		CULL_FRONT,
		CULL_DISABLED,
		CULL_MAX
	};

	enum Flags
	{
		FLAG_DISABLE_DEPTH_TEST,
		FLAG_ALBEDO_FROM_VERTEX_COLOR,
		FLAG_SRGB_VERTEX_COLOR,
		FLAG_USE_POINT_SIZE,
		FLAG_FIXED_SIZE,
		FLAG_BILLBOARD_KEEP_SCALE,
		FLAG_UV1_USE_TRIPLANAR,
		FLAG_UV2_USE_TRIPLANAR,
		FLAG_UV1_USE_WORLD_TRIPLANAR,
		FLAG_UV2_USE_WORLD_TRIPLANAR,
		FLAG_AO_ON_UV2,
		FLAG_EMISSION_ON_UV2,
		FLAG_ALBEDO_TEXTURE_FORCE_SRGB,
		FLAG_DONT_RECEIVE_SHADOWS,
		FLAG_DISABLE_AMBIENT_LIGHT,
		FLAG_USE_SHADOW_TO_OPACITY,
		FLAG_USE_TEXTURE_REPEAT,
		FLAG_INVERT_HEIGHTMAP,
		FLAG_SUBSURFACE_MODE_SKIN,
		FLAG_PARTICLE_TRAILS_MODE,
		FLAG_ALBEDO_TEXTURE_MSDF,
		FLAG_DISABLE_FOG,
		FLAG_DISABLE_SPECULAR_OCCLUSION,
		FLAG_USE_Z_CLIP_SCALE,
		FLAG_USE_FOV_OVERRIDE,
		FLAG_MAX
	};

	enum DiffuseMode
	{
		DIFFUSE_BURLEY,
		DIFFUSE_LAMBERT,
		DIFFUSE_LAMBERT_WRAP,
		DIFFUSE_TOON,
		DIFFUSE_MAX
	};

	enum SpecularMode
	{
		SPECULAR_SCHLICK_GGX,
		SPECULAR_TOON,
		SPECULAR_DISABLED,
		SPECULAR_MAX
	};

	enum BillboardMode
	{
		BILLBOARD_DISABLED,
		BILLBOARD_ENABLED,
		BILLBOARD_FIXED_Y,
		BILLBOARD_PARTICLES,
		BILLBOARD_MAX
	};

	enum TextureChannel
	{
		TEXTURE_CHANNEL_RED,
		TEXTURE_CHANNEL_GREEN,
		TEXTURE_CHANNEL_BLUE,
		TEXTURE_CHANNEL_ALPHA,
		TEXTURE_CHANNEL_GRAYSCALE,
		TEXTURE_CHANNEL_MAX
	};

	enum EmissionOperator
	{
		EMISSION_OP_ADD,
		EMISSION_OP_MULTIPLY,
		EMISSION_OP_MAX
	};

	enum DistanceFadeMode
	{
		DISTANCE_FADE_DISABLED,
		DISTANCE_FADE_PIXEL_ALPHA,
		DISTANCE_FADE_PIXEL_DITHER,
		DISTANCE_FADE_OBJECT_DITHER,
		DISTANCE_FADE_MAX
	};

	enum StencilMode
	{
		STENCIL_MODE_DISABLED,
		STENCIL_MODE_OUTLINE,
		STENCIL_MODE_XRAY,
		STENCIL_MODE_CUSTOM,
		STENCIL_MODE_MAX // Not an actual mode, just the amount of modes.
	};

	enum StencilFlags
	{
		STENCIL_FLAG_READ = 1,
		STENCIL_FLAG_WRITE = 2,
		STENCIL_FLAG_WRITE_DEPTH_FAIL = 4,

		STENCIL_FLAG_NUM_BITS = 3 // Not an actual mode, just the amount of bits.
	};

	enum StencilCompare
	{
		STENCIL_COMPARE_ALWAYS,
		STENCIL_COMPARE_LESS,
		STENCIL_COMPARE_EQUAL,
		STENCIL_COMPARE_LESS_OR_EQUAL,
		STENCIL_COMPARE_GREATER,
		STENCIL_COMPARE_NOT_EQUAL,
		STENCIL_COMPARE_GREATER_OR_EQUAL,
		STENCIL_COMPARE_MAX // Not an actual operator, just the amount of operators.
	};

private:
	struct MaterialKey
	{
		// enum values
		uint64_t texture_filter : Math::get_num_bits(TEXTURE_FILTER_MAX - 1);
		uint64_t detail_uv : Math::get_num_bits(DETAIL_UV_MAX - 1);
		uint64_t transparency : Math::get_num_bits(TRANSPARENCY_MAX - 1);
		uint64_t alpha_antialiasing_mode : Math::get_num_bits(ALPHA_ANTIALIASING_MAX - 1);
		uint64_t shading_mode : Math::get_num_bits(SHADING_MODE_MAX - 1);
		uint64_t blend_mode : Math::get_num_bits(BLEND_MODE_MAX - 1);
		uint64_t depth_draw_mode : Math::get_num_bits(DEPTH_DRAW_MAX - 1);
		uint64_t depth_test : Math::get_num_bits(DEPTH_TEST_MAX - 1);
		uint64_t cull_mode : Math::get_num_bits(CULL_MAX - 1);
		uint64_t diffuse_mode : Math::get_num_bits(DIFFUSE_MAX - 1);
		uint64_t specular_mode : Math::get_num_bits(SPECULAR_MAX - 1);
		uint64_t billboard_mode : Math::get_num_bits(BILLBOARD_MAX - 1);
		uint64_t detail_blend_mode : Math::get_num_bits(BLEND_MODE_MAX - 1);
		uint64_t roughness_channel : Math::get_num_bits(TEXTURE_CHANNEL_MAX - 1);
		uint64_t emission_op : Math::get_num_bits(EMISSION_OP_MAX - 1);
		uint64_t distance_fade : Math::get_num_bits(DISTANCE_FADE_MAX - 1);

		// stencil
		uint64_t stencil_mode : Math::get_num_bits(STENCIL_MODE_MAX - 1);
		uint64_t stencil_flags : STENCIL_FLAG_NUM_BITS;
		uint64_t stencil_compare : Math::get_num_bits(STENCIL_COMPARE_MAX - 1);
		uint64_t stencil_reference : 8;

		// booleans
		uint64_t invalid_key : 1;
		uint64_t deep_parallax : 1;
		uint64_t grow : 1;
		uint64_t proximity_fade : 1;
		uint64_t orm : 1;

		// flag bitfield
		uint32_t feature_mask;
		uint32_t flags;

		MaterialKey() { memset(this, 0, sizeof(MaterialKey)); }

		static uint32_t hash(const MaterialKey& p_key)
		{
			return hash_djb2_buffer((const uint8_t*)&p_key, sizeof(MaterialKey));
		}

		bool operator==(const MaterialKey& p_key) const
		{
			return memcmp(this, &p_key, sizeof(MaterialKey)) == 0;
		}

		bool operator<(const MaterialKey& p_key) const
		{
			return memcmp(this, &p_key, sizeof(MaterialKey)) < 0;
		}
	};

public:
	using ShaderData = Pair<RID, int>;

private:
	static HashMap<MaterialKey, ShaderData, MaterialKey> shader_map;
	static Mutex shader_map_mutex;

	MaterialKey current_key;

	_FORCE_INLINE_ MaterialKey _compute_key() const
	{
		MaterialKey mk;

		mk.detail_uv = detail_uv;
		mk.blend_mode = blend_mode;
		mk.depth_draw_mode = depth_draw_mode;
		mk.depth_test = depth_test;
		mk.cull_mode = cull_mode;
		mk.texture_filter = texture_filter;
		mk.transparency = transparency;
		mk.shading_mode = shading_mode;
		mk.roughness_channel = roughness_texture_channel;
		mk.detail_blend_mode = detail_blend_mode;
		mk.diffuse_mode = diffuse_mode;
		mk.specular_mode = specular_mode;
		mk.billboard_mode = billboard_mode;
		mk.deep_parallax = deep_parallax;
		mk.grow = grow_enabled;
		mk.proximity_fade = proximity_fade_enabled;
		mk.distance_fade = distance_fade;
		mk.emission_op = emission_op;
		mk.alpha_antialiasing_mode = alpha_antialiasing_mode;
		mk.orm = orm;

		mk.stencil_mode = stencil_mode;
		mk.stencil_flags = stencil_flags;
		mk.stencil_compare = stencil_compare;
		mk.stencil_reference = stencil_reference;

		for (int i = 0; i < FEATURE_MAX; i++) {
			if (features[i]) {
				mk.feature_mask |= ((uint64_t)1 << i);
			}
		}

		for (int i = 0; i < FLAG_MAX; i++) {
			if (flags[i]) {
				mk.flags |= ((uint64_t)1 << i);
			}
		}

		return mk;
	}

	static Mutex material_mutex;
	static SelfList<StandardMaterial3D>::List dirty_materials;

	SelfList<StandardMaterial3D> element;

	void _update_shader();
	_FORCE_INLINE_ void _queue_shader_change();
	void _check_material_rid();

	bool orm = false;
	RID shader_rid;

	Color albedo;
	float specular = 0.0f;
	float metallic = 0.0f;
	float roughness = 0.0f;
	Color emission;
	float emission_energy_multiplier = 1.0f;
	float emission_intensity = 1000.0f; // In nits, equivalent to indoor lighting.
	float normal_scale = 0.0f;
	float rim = 0.0f;
	float rim_tint = 0.0f;
	float clearcoat = 0.0f;
	float clearcoat_roughness = 0.0f;
	float anisotropy = 0.0f;
	float heightmap_scale = 0.0f;
	float subsurface_scattering_strength = 0.0f;
	Color transmittance_color;
	float transmittance_depth = 0.0f;
	float transmittance_boost = 0.0f;

	Color backlight;
	float refraction = 0.0f;
	float point_size = 0.0f;
	float alpha_scissor_threshold = 0.0f;
	float alpha_hash_scale = 0.0f;
	float alpha_antialiasing_edge = 0.0f;
	bool grow_enabled = false;
	float ao_light_affect = 0.0f;
	float grow = 0.0f;
	int particles_anim_h_frames = 0;
	int particles_anim_v_frames = 0;
	bool particles_anim_loop = false;
	Transparency transparency = TRANSPARENCY_DISABLED;
	ShadingMode shading_mode = SHADING_MODE_PER_PIXEL;

	TextureFilter texture_filter = TEXTURE_FILTER_LINEAR_WITH_MIPMAPS;

	Vector3 uv1_scale;
	Vector3 uv1_offset;
	float uv1_triplanar_sharpness = 0.0f;

	Vector3 uv2_scale;
	Vector3 uv2_offset;
	float uv2_triplanar_sharpness = 0.0f;

	DetailUV detail_uv = DETAIL_UV_1;

	bool deep_parallax = false;
	int deep_parallax_min_layers = 0;
	int deep_parallax_max_layers = 0;
	bool heightmap_parallax_flip_tangent = false;
	bool heightmap_parallax_flip_binormal = false;

	bool proximity_fade_enabled = false;
	float proximity_fade_distance = 0.0f;

	float msdf_pixel_range = 4.f;
	float msdf_outline_size = 0.f;

	DistanceFadeMode distance_fade = DISTANCE_FADE_DISABLED;
	float distance_fade_max_distance = 0.0f;
	float distance_fade_min_distance = 0.0f;

	BlendMode blend_mode = BLEND_MODE_MIX;
	BlendMode detail_blend_mode = BLEND_MODE_MIX;
	DepthDrawMode depth_draw_mode = DEPTH_DRAW_OPAQUE_ONLY;
	DepthTest depth_test = DEPTH_TEST_DEFAULT;
	CullMode cull_mode = CULL_BACK;
	bool flags[FLAG_MAX] = {};
	SpecularMode specular_mode = SPECULAR_SCHLICK_GGX;
	DiffuseMode diffuse_mode = DIFFUSE_BURLEY;
	BillboardMode billboard_mode;
	EmissionOperator emission_op = EMISSION_OP_ADD;

	TextureChannel metallic_texture_channel;
	TextureChannel roughness_texture_channel;
	TextureChannel ao_texture_channel;
	TextureChannel refraction_texture_channel;

	AlphaAntiAliasing alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF;

	float z_clip_scale = 1.0;
	float fov_override = 75.0;

	StencilMode stencil_mode = STENCIL_MODE_DISABLED;
	int stencil_flags = 0;
	StencilCompare stencil_compare = STENCIL_COMPARE_ALWAYS;
	int stencil_reference = 1;

	Color stencil_effect_color;
	float stencil_effect_outline_thickness = 0.01f;

	bool features[FEATURE_MAX] = {};

	Ref<Texture2D> textures[TEXTURE_MAX];

	void _prepare_stencil_effect();
	Ref<StandardMaterial3D> _get_stencil_next_pass() const;

	static HashMap<uint64_t, Ref<StandardMaterial3D>>
		materials_for_2d; // used by Sprite3D, Label3D and other stuff

protected:
	static void _bind_methods();

	virtual bool _can_do_next_pass() const override { return true; }

	virtual bool _can_use_render_priority() const override { return true; }

public:
	void set_albedo(const Color& p_albedo);
	Color get_albedo() const;

	void set_specular(float p_specular);
	float get_specular() const;

	void set_metallic(float p_metallic);
	float get_metallic() const;

	void set_roughness(float p_roughness);
	float get_roughness() const;

	void set_emission(const Color& p_emission);
	Color get_emission() const;

	void set_emission_energy_multiplier(float p_emission_energy_multiplier);
	float get_emission_energy_multiplier() const;

	void set_emission_intensity(float p_emission_intensity);
	float get_emission_intensity() const;

	void set_normal_scale(float p_normal_scale);
	float get_normal_scale() const;

	void set_rim(float p_rim);
	float get_rim() const;

	void set_rim_tint(float p_rim_tint);
	float get_rim_tint() const;

	void set_ao_light_affect(float p_ao_light_affect);
	float get_ao_light_affect() const;

	void set_clearcoat(float p_clearcoat);
	float get_clearcoat() const;

	void set_clearcoat_roughness(float p_clearcoat_roughness);
	float get_clearcoat_roughness() const;

	void set_anisotropy(float p_anisotropy);
	float get_anisotropy() const;

	void set_heightmap_scale(float p_heightmap_scale);
	float get_heightmap_scale() const;

	void set_heightmap_deep_parallax(bool p_enable);
	bool is_heightmap_deep_parallax_enabled() const;

	void set_heightmap_deep_parallax_min_layers(int p_layer);
	int get_heightmap_deep_parallax_min_layers() const;

	void set_heightmap_deep_parallax_max_layers(int p_layer);
	int get_heightmap_deep_parallax_max_layers() const;

	void set_heightmap_deep_parallax_flip_tangent(bool p_flip);
	bool get_heightmap_deep_parallax_flip_tangent() const;

	void set_heightmap_deep_parallax_flip_binormal(bool p_flip);
	bool get_heightmap_deep_parallax_flip_binormal() const;

	void set_subsurface_scattering_strength(float p_subsurface_scattering_strength);
	float get_subsurface_scattering_strength() const;

	void set_transmittance_color(const Color& p_color);
	Color get_transmittance_color() const;

	void set_transmittance_depth(float p_depth);
	float get_transmittance_depth() const;

	void set_transmittance_boost(float p_boost);
	float get_transmittance_boost() const;

	void set_backlight(const Color& p_backlight);
	Color get_backlight() const;

	void set_refraction(float p_refraction);
	float get_refraction() const;

	void set_point_size(float p_point_size);
	float get_point_size() const;

	void set_transparency(Transparency p_transparency);
	Transparency get_transparency() const;

	void set_alpha_antialiasing(AlphaAntiAliasing p_alpha_aa);
	AlphaAntiAliasing get_alpha_antialiasing() const;

	void set_alpha_antialiasing_edge(float p_edge);
	float get_alpha_antialiasing_edge() const;

	void set_shading_mode(ShadingMode p_shading_mode);
	ShadingMode get_shading_mode() const;

	void set_detail_uv(DetailUV p_detail_uv);
	DetailUV get_detail_uv() const;

	void set_blend_mode(BlendMode p_mode);
	BlendMode get_blend_mode() const;

	void set_detail_blend_mode(BlendMode p_mode);
	BlendMode get_detail_blend_mode() const;

	void set_depth_draw_mode(DepthDrawMode p_mode);
	DepthDrawMode get_depth_draw_mode() const;

	void set_depth_test(DepthTest p_func);
	DepthTest get_depth_test() const;

	void set_cull_mode(CullMode p_mode);
	CullMode get_cull_mode() const;

	void set_diffuse_mode(DiffuseMode p_mode);
	DiffuseMode get_diffuse_mode() const;

	void set_specular_mode(SpecularMode p_mode);
	SpecularMode get_specular_mode() const;

	void set_flag(Flags p_flag, bool p_enabled);
	bool get_flag(Flags p_flag) const;

	void set_texture(TextureParam p_param, const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture(TextureParam p_param) const;
	// Used only for shader material conversion
	Ref<Texture2D> get_texture_by_name(const String& p_name) const;

	void set_texture_filter(TextureFilter p_filter);
	TextureFilter get_texture_filter() const;

	void set_feature(Feature p_feature, bool p_enabled);
	bool get_feature(Feature p_feature) const;

	void set_uv1_scale(const Vector3& p_scale);
	Vector3 get_uv1_scale() const;

	void set_uv1_offset(const Vector3& p_offset);
	Vector3 get_uv1_offset() const;

	void set_uv1_triplanar_blend_sharpness(float p_sharpness);
	float get_uv1_triplanar_blend_sharpness() const;

	void set_uv2_scale(const Vector3& p_scale);
	Vector3 get_uv2_scale() const;

	void set_uv2_offset(const Vector3& p_offset);
	Vector3 get_uv2_offset() const;

	void set_uv2_triplanar_blend_sharpness(float p_sharpness);
	float get_uv2_triplanar_blend_sharpness() const;

	void set_billboard_mode(BillboardMode p_mode);
	BillboardMode get_billboard_mode() const;

	void set_particles_anim_h_frames(int p_frames);
	int get_particles_anim_h_frames() const;
	void set_particles_anim_v_frames(int p_frames);
	int get_particles_anim_v_frames() const;

	void set_particles_anim_loop(bool p_loop);
	bool get_particles_anim_loop() const;

	void set_grow_enabled(bool p_enable);
	bool is_grow_enabled() const;

	void set_grow(float p_grow);
	float get_grow() const;

	void set_alpha_scissor_threshold(float p_threshold);
	float get_alpha_scissor_threshold() const;

	void set_alpha_hash_scale(float p_scale);
	float get_alpha_hash_scale() const;

	void set_on_top_of_alpha();

	void set_proximity_fade_enabled(bool p_enable);
	bool is_proximity_fade_enabled() const;

	void set_proximity_fade_distance(float p_distance);
	float get_proximity_fade_distance() const;

	void set_msdf_pixel_range(float p_range);
	float get_msdf_pixel_range() const;

	void set_msdf_outline_size(float p_size);
	float get_msdf_outline_size() const;

	void set_distance_fade(DistanceFadeMode p_mode);
	DistanceFadeMode get_distance_fade() const;

	void set_distance_fade_max_distance(float p_distance);
	float get_distance_fade_max_distance() const;

	void set_distance_fade_min_distance(float p_distance);
	float get_distance_fade_min_distance() const;

	void set_emission_operator(EmissionOperator p_op);
	EmissionOperator get_emission_operator() const;

	void set_stencil_mode(StencilMode p_stencil_mode);
	StencilMode get_stencil_mode() const;

	void set_stencil_flags(int p_stencil_flags);
	int get_stencil_flags() const;

	void set_stencil_compare(StencilCompare p_op);
	StencilCompare get_stencil_compare() const;

	void set_stencil_reference(int p_reference);
	int get_stencil_reference() const;

	void set_stencil_effect_color(const Color& p_color);
	Color get_stencil_effect_color() const;

	void set_stencil_effect_outline_thickness(float p_outline_thickness);
	float get_stencil_effect_outline_thickness() const;

	void set_metallic_texture_channel(TextureChannel p_channel);
	TextureChannel get_metallic_texture_channel() const;
	void set_roughness_texture_channel(TextureChannel p_channel);
	TextureChannel get_roughness_texture_channel() const;
	void set_ao_texture_channel(TextureChannel p_channel);
	TextureChannel get_ao_texture_channel() const;
	void set_refraction_texture_channel(TextureChannel p_channel);
	TextureChannel get_refraction_texture_channel() const;

	void set_z_clip_scale(float p_z_clip_scale);
	float get_z_clip_scale() const;
	void set_fov_override(float p_fov_override);
	float get_fov_override() const;

	static void init_shaders();
	static void finish_shaders();
	static void flush_changes();

	static Ref<Material> get_material_for_2d(bool p_shaded, Transparency p_transparency,
		bool p_double_sided, bool p_billboard = false, bool p_billboard_y = false,
		bool p_msdf = false, bool p_no_depth = false, bool p_fixed_size = false,
		TextureFilter p_filter = TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
		AlphaAntiAliasing p_alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF,
		bool p_texture_repeat = false, RID* r_shader_rid = nullptr);

	void set_orm_mode(bool p_orm);
	bool is_orm_mode() const { return orm; }

	virtual RID get_rid() const override;
	virtual RID get_shader_rid() const override;

	virtual Shader::Mode get_shader_mode() const override;

	StandardMaterial3D(bool p_orm = false);
	virtual ~StandardMaterial3D();
};

//////////////////////

class CanvasItemMaterial final : public Material
{
public:
	enum BlendMode
	{
		BLEND_MODE_MIX,
		BLEND_MODE_ADD,
		BLEND_MODE_SUB,
		BLEND_MODE_MUL,
		BLEND_MODE_PREMULT_ALPHA,
		BLEND_MODE_DISABLED
	};

	enum LightMode
	{
		LIGHT_MODE_NORMAL,
		LIGHT_MODE_UNSHADED,
		LIGHT_MODE_LIGHT_ONLY
	};

private:
	using MaterialKey = uint32_t;
	static constexpr MaterialKey INVALID_MATERIAL_KEY = 1u << 9;

	using ShaderData = StandardMaterial3D::ShaderData;

	static HashMap<MaterialKey, ShaderData> shader_map;

	MaterialKey current_key = INVALID_MATERIAL_KEY;

	_FORCE_INLINE_ MaterialKey _compute_key() const
	{
		return uint32_t(blend_mode) | (uint32_t(light_mode) << 4) | (uint32_t(particles_animation ? 1 : 0) << 8);
	}

	static Mutex material_mutex;
	static SelfList<CanvasItemMaterial>::List dirty_materials;
	SelfList<CanvasItemMaterial> element;

	void _update_shader();
	_FORCE_INLINE_ void _queue_shader_change();

	static Mutex blit_shader_mutex;
	static RID blit_shader_cache[6];
	static void _update_blit_shader(BlendMode p_blend);
	mutable bool blit_shader_set = false;
	bool texture_blit = false;

	BlendMode blend_mode = BLEND_MODE_MIX;
	LightMode light_mode = LIGHT_MODE_NORMAL;
	bool particles_animation = false;

	// Proper values set in constructor.
	int particles_anim_h_frames = 0;
	int particles_anim_v_frames = 0;
	bool particles_anim_loop = false;

public:
	void set_texture_blit(bool p_enable);
	bool is_texture_blit() const { return texture_blit; }

	void set_blend_mode(BlendMode p_blend_mode);
	BlendMode get_blend_mode() const;

	void set_light_mode(LightMode p_light_mode);
	LightMode get_light_mode() const;

	void set_particles_animation(bool p_particles_anim);
	bool get_particles_animation() const;

	void set_particles_anim_h_frames(int p_frames);
	int get_particles_anim_h_frames() const;
	void set_particles_anim_v_frames(int p_frames);
	int get_particles_anim_v_frames() const;

	void set_particles_anim_loop(bool p_loop);
	bool get_particles_anim_loop() const;

	static void init_shaders();
	static void finish_shaders();
	static void cleanup_blit_shaders();
	static void flush_changes();

	virtual RID get_rid() const override;
	virtual RID get_shader_rid() const override;

	virtual Shader::Mode get_shader_mode() const override;

	CanvasItemMaterial(bool p_texture_blit = false);
	virtual ~CanvasItemMaterial();
};

#include "core/templates/rb_set.h"
#include "core/math/vector2.h"
#include "core/io/ip.h"
#include "core/io/ip.h"

// y(x) curve
class Curve : public Resource
{
public:
	static const char* SIGNAL_RANGE_CHANGED;
	static const char* SIGNAL_DOMAIN_CHANGED;

	enum TangentMode
	{
		TANGENT_FREE = 0,
		TANGENT_LINEAR,
		TANGENT_MODE_COUNT
	};

	struct Point
	{
		Vector2 position;
		real_t left_tangent = 0.0;
		real_t right_tangent = 0.0;
		TangentMode left_mode = TANGENT_FREE;
		TangentMode right_mode = TANGENT_FREE;

		Point() {}

		Point(const Vector2& p_position, real_t p_left = 0.0, real_t p_right = 0.0,
			TangentMode p_left_mode = TANGENT_FREE, TangentMode p_right_mode = TANGENT_FREE)
		{
			position = p_position;
			left_tangent = p_left;
			right_tangent = p_right;
			left_mode = p_left_mode;
			right_mode = p_right_mode;
		}
	};

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	Curve() = default;

	int get_point_count() const { return _points.size(); }

	void set_point_count(int p_count);

	int add_point(Vector2 p_position, real_t p_left_tangent = 0, real_t p_right_tangent = 0,
		TangentMode p_left_mode = TANGENT_FREE, TangentMode p_right_mode = TANGENT_FREE);
	int add_point_no_update(Vector2 p_position, real_t p_left_tangent = 0,
		real_t p_right_tangent = 0, TangentMode p_left_mode = TANGENT_FREE,
		TangentMode p_right_mode = TANGENT_FREE);
	void remove_point(int p_index);
	void clear_points();

	int get_index(real_t p_offset) const;

	void set_point_value(int p_index, real_t p_position);
	int set_point_offset(int p_index, real_t p_offset);
	Vector2 get_point_position(int p_index) const;

	Point get_point(int p_index) const;

	real_t get_min_value() const { return _min_value; }

	void set_min_value(real_t p_min) {}

	real_t get_max_value() const { return _max_value; }

	void set_max_value(real_t p_max) {}

	real_t get_value_range() const { return _max_value - _min_value; }

	real_t get_min_domain() const { return _min_domain; }

	void set_min_domain(real_t p_min);

	real_t get_max_domain() const { return _max_domain; }

	void set_max_domain(real_t p_max);

	real_t get_domain_range() const { return _max_domain - _min_domain; }

	real_t sample(real_t p_offset) const;
	real_t sample_local_nocheck(int p_index, real_t p_local_offset) const;

	void clean_dupes();

	void set_point_left_tangent(int p_index, real_t p_tangent);
	void set_point_right_tangent(int p_index, real_t p_tangent);
	void set_point_left_mode(int p_index, TangentMode p_mode);
	void set_point_right_mode(int p_index, TangentMode p_mode);

	real_t get_point_left_tangent(int p_index) const;
	real_t get_point_right_tangent(int p_index) const;
	TangentMode get_point_left_mode(int p_index) const;
	TangentMode get_point_right_mode(int p_index) const;

	void update_auto_tangents(int p_index);

	void bake();
	void _bake() const;

	int get_bake_resolution() const { return _bake_resolution; }

	void set_bake_resolution(int p_resolution);
	real_t sample_baked(real_t p_offset) const;

	void ensure_default_setup(real_t p_min, real_t p_max);

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

private:
	bool _filter_property(const String& p_name, int p_index) const;

	void mark_dirty();
	int _add_point(Vector2 p_position, real_t p_left_tangent = 0, real_t p_right_tangent = 0,
		TangentMode p_left_mode = TANGENT_FREE, TangentMode p_right_mode = TANGENT_FREE,
		bool p_mark_dirty = true);
	void _remove_point(int p_index, bool p_mark_dirty = true);
	void _set_point_position(int p_index, const Vector2& p_position);

	LocalVector<Point> _points;
	mutable bool _baked_cache_dirty = false;
	mutable Vector<real_t> _baked_cache;
	int _bake_resolution = 100;
	real_t _min_value = 0.0;
	real_t _max_value = 1.0;
	real_t _min_domain = 0.0;
	real_t _max_domain = 1.0;
};

class Curve2D : public Resource
{
	using Point = Pair<Pair<Vector2, Vector2>, Vector2>;

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	LocalVector<Point> points;


	mutable bool baked_cache_dirty = false;
	mutable PackedVector2Array baked_point_cache;
	mutable PackedVector2Array baked_forward_vector_cache;
	mutable Vector<real_t> baked_dist_cache;
	mutable real_t baked_max_ofs = 0.0;

	void mark_dirty();

	static Vector2 _calculate_tangent(const Vector2& p_begin, const Vector2& p_control_1,
		const Vector2& p_control_2, const Vector2& p_end, const real_t p_t);
	void _bake() const;

	real_t bake_interval = 5.0;

	using Interval = Pair<int, real_t>;

	Interval _find_interval(real_t p_offset) const;
	Vector2 _sample_baked(Interval p_interval, bool p_cubic) const;
	Transform2D _sample_posture(Interval p_interval) const;

	void _bake_segment2d(RBMap<real_t, Vector2>& r_bake, real_t p_begin, real_t p_end,
		const Vector2& p_a, const Vector2& p_out, const Vector2& p_b, const Vector2& p_in,
		int p_depth, int p_max_depth, real_t p_tol) const;
	void _bake_segment2d_even_length(RBMap<real_t, Vector2>& r_bake, real_t p_begin, real_t p_end,
		const Vector2& p_a, const Vector2& p_out, const Vector2& p_b, const Vector2& p_in,
		int p_depth, int p_max_depth, real_t p_length) const;

	void _add_point(const Vector2& p_position, const Vector2& p_in = Vector2(),
		const Vector2& p_out = Vector2(), int p_atpos = -1);
	void _remove_point(int p_index);

	Vector<RBMap<real_t, Vector2>> _tessellate_even_length(
		int p_max_stages = 5, real_t p_length = 0.2) const;
	bool _filter_property(const String& p_name, int p_index) const;

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

public:
	int get_point_count() const;
	void set_point_count(int p_count);
	void add_point(const Vector2& p_position, const Vector2& p_in = Vector2(),
		const Vector2& p_out = Vector2(), int p_atpos = -1);
	void set_point_position(int p_index, const Vector2& p_position);
	Vector2 get_point_position(int p_index) const;
	void set_point_in(int p_index, const Vector2& p_in);
	Vector2 get_point_in(int p_index) const;
	void set_point_out(int p_index, const Vector2& p_out);
	Vector2 get_point_out(int p_index) const;
	void remove_point(int p_index);
	void clear_points();

	Vector2 sample(int p_index, real_t p_offset) const;
	Vector2 samplef(real_t p_findex) const;

	void set_bake_interval(real_t p_tolerance);
	real_t get_bake_interval() const;

	real_t get_baked_length() const;
	Vector2 sample_baked(real_t p_offset, bool p_cubic = false) const;
	Transform2D sample_baked_with_rotation(real_t p_offset, bool p_cubic = false) const;
	PackedVector2Array get_points() const;
	PackedVector2Array get_baked_points() const; // useful for going through
	Vector2 get_closest_point(const Vector2& p_to_point) const;
	real_t get_closest_offset(const Vector2& p_to_point) const;

	PackedVector2Array tessellate(
		int p_max_stages = 5, real_t p_tolerance = 4) const; // useful for display
	PackedVector2Array tessellate_even_length(
		int p_max_stages = 5, real_t p_length = 20.0) const; // Useful for baking.

	Curve2D();
};

class Curve3D : public Resource
{
	using Point = std::tuple<Vector3, Vector3, Vector3, real_t>;

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	LocalVector<Point> points;
#ifdef TOOLS_ENABLED
	// For Path3DGizmo.
	mutable Vector<size_t> points_in_cache;
#endif

	bool closed = false;

	mutable bool baked_cache_dirty = false;
	mutable PackedVector3Array baked_point_cache;
	mutable Vector<real_t> baked_tilt_cache;
	mutable PackedVector3Array baked_up_vector_cache;
	mutable PackedVector3Array baked_forward_vector_cache;
	mutable Vector<real_t> baked_dist_cache;
	mutable real_t baked_max_ofs = 0.0;

	void mark_dirty();

	static Vector3 _calculate_tangent(const Vector3& p_begin, const Vector3& p_control_1,
		const Vector3& p_control_2, const Vector3& p_end, const real_t p_t);
	void _bake() const;

	using Interval = Pair<int, real_t>;

	Interval _find_interval(real_t p_offset) const;
	Vector3 _sample_baked(Interval p_interval, bool p_cubic) const;
	real_t _sample_baked_tilt(Interval p_interval) const;
	Basis _sample_posture(Interval p_interval, bool p_apply_tilt = false) const;
	Basis _compose_posture(int p_index) const;

	real_t bake_interval = 0.2;
	bool up_vector_enabled = true;

	void _bake_segment3d(RBMap<real_t, Vector3>& r_bake, real_t p_begin, real_t p_end,
		const Vector3& p_a, const Vector3& p_out, const Vector3& p_b, const Vector3& p_in,
		int p_depth, int p_max_depth, real_t p_tol) const;
	void _bake_segment3d_even_length(RBMap<real_t, Vector3>& r_bake, real_t p_begin, real_t p_end,
		const Vector3& p_a, const Vector3& p_out, const Vector3& p_b, const Vector3& p_in,
		int p_depth, int p_max_depth, real_t p_length) const;

	void _add_point(const Vector3& p_position, const Vector3& p_in = Vector3(),
		const Vector3& p_out = Vector3(), int p_atpos = -1);
	void _remove_point(int p_index);

	Vector<RBMap<real_t, Vector3>> _tessellate_even_length(
		int p_max_stages = 5, real_t p_length = 0.2) const;
	bool _filter_property(const String& p_name, int p_index) const;

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

public:
#ifdef TOOLS_ENABLED
	// For Path3DGizmo.
	Basis get_point_baked_posture(int p_index, bool p_apply_tilt = false) const;
#endif

	int get_point_count() const;
	void set_point_count(int p_count);
	void add_point(const Vector3& p_position, const Vector3& p_in = Vector3(),
		const Vector3& p_out = Vector3(), int p_atpos = -1);
	void set_point_position(int p_index, const Vector3& p_position);
	Vector3 get_point_position(int p_index) const;
	void set_point_tilt(int p_index, real_t p_tilt);
	real_t get_point_tilt(int p_index) const;
	void set_point_in(int p_index, const Vector3& p_in);
	Vector3 get_point_in(int p_index) const;
	void set_point_out(int p_index, const Vector3& p_out);
	Vector3 get_point_out(int p_index) const;
	void remove_point(int p_index);
	void clear_points();

	Vector3 sample(int p_index, real_t p_offset) const;
	Vector3 samplef(real_t p_findex) const;

	void set_closed(bool p_closed);
	bool is_closed() const;
	void set_bake_interval(real_t p_tolerance);
	real_t get_bake_interval() const;
	void set_up_vector_enabled(bool p_enable);
	bool is_up_vector_enabled() const;

	real_t get_baked_length() const;
	Vector3 sample_baked(real_t p_offset, bool p_cubic = false) const;
	Transform3D sample_baked_with_rotation(
		real_t p_offset, bool p_cubic = false, bool p_apply_tilt = false) const;
	real_t sample_baked_tilt(real_t p_offset) const;
	Vector3 sample_baked_up_vector(real_t p_offset, bool p_apply_tilt = false) const;
	PackedVector3Array get_baked_points() const; // Useful for going through.
	Vector<real_t> get_baked_tilts() const;		 // useful for going through
	PackedVector3Array get_baked_up_vectors() const;
	Vector<real_t> get_baked_dist_cache() const;
	Vector3 get_closest_point(const Vector3& p_to_point) const;
	real_t get_closest_offset(const Vector3& p_to_point) const;
	PackedVector3Array get_points() const;

	PackedVector3Array tessellate(
		int p_max_stages = 5, real_t p_tolerance = 4) const; // Useful for display.
	PackedVector3Array tessellate_even_length(
		int p_max_stages = 5, real_t p_length = 0.2) const; // Useful for baking.

	Curve3D();
};

class CurveTexture final : public Texture2D
{
public:
	enum TextureMode
	{
		TEXTURE_MODE_RGB,
		TEXTURE_MODE_RED,
		TEXTURE_MODE_XYZ,
	};

private:
	mutable RID _texture;
	Ref<Curve> _curve;
	Ref<Curve> _curve_x;
	Ref<Curve> _curve_y;
	Ref<Curve> _curve_z;
	int _width = 256;
	int _current_width = 0;
	TextureMode texture_mode = TEXTURE_MODE_RGB;
	TextureMode _current_texture_mode = TEXTURE_MODE_RGB;

	void _update();

public:
	void set_width(int p_width);
	int get_width() const override;

	void set_texture_mode(TextureMode p_mode);
	TextureMode get_texture_mode() const;

	void ensure_default_setup(float p_min = 0, float p_max = 1);

	void set_curve(Ref<Curve> p_curve);
	Ref<Curve> get_curve() const;

	void set_curve_x(Ref<Curve> p_curve);
	Ref<Curve> get_curve_x() const;

	void set_curve_y(Ref<Curve> p_curve);
	Ref<Curve> get_curve_y() const;

	void set_curve_z(Ref<Curve> p_curve);
	Ref<Curve> get_curve_z() const;

	virtual RID get_rid() const override;

	virtual int get_height() const override { return 1; }

	virtual bool has_alpha() const override { return false; }

	explicit CurveTexture(TextureMode p_mode = TEXTURE_MODE_RGB);
	~CurveTexture();
};

/*
 TODO:
-Path following
-Emitter positions deformable by bones
-Proper trails
*/

class ParticleProcessMaterial final : public Material
{
public:
	enum Parameter
	{
		PARAM_INITIAL_LINEAR_VELOCITY,
		PARAM_ANGULAR_VELOCITY,
		PARAM_ORBIT_VELOCITY,
		PARAM_LINEAR_ACCEL,
		PARAM_RADIAL_ACCEL,
		PARAM_TANGENTIAL_ACCEL,
		PARAM_DAMPING,
		PARAM_ANGLE,
		PARAM_SCALE,
		PARAM_HUE_VARIATION,
		PARAM_ANIM_SPEED,
		PARAM_ANIM_OFFSET,
		PARAM_TURB_INFLUENCE_OVER_LIFE,
		PARAM_TURB_VEL_INFLUENCE,
		PARAM_TURB_INIT_DISPLACEMENT,
		PARAM_RADIAL_VELOCITY,
		PARAM_DIRECTIONAL_VELOCITY,
		PARAM_SCALE_OVER_VELOCITY,
		PARAM_MAX
	};

	// When extending, make sure not to overflow the size of the MaterialKey below.
	enum ParticleFlags
	{
		PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY,
		PARTICLE_FLAG_ROTATE_Y,
		PARTICLE_FLAG_DISABLE_Z,
		PARTICLE_FLAG_DAMPING_AS_FRICTION,
		PARTICLE_FLAG_INHERIT_EMITTER_SCALE,
		PARTICLE_FLAG_MAX
	};

	// When extending, make sure not to overflow the size of the MaterialKey below.
	enum EmissionShape
	{
		EMISSION_SHAPE_POINT,
		EMISSION_SHAPE_SPHERE,
		EMISSION_SHAPE_SPHERE_SURFACE,
		EMISSION_SHAPE_BOX,
		EMISSION_SHAPE_POINTS,
		EMISSION_SHAPE_DIRECTED_POINTS,
		EMISSION_SHAPE_RING,
		EMISSION_SHAPE_MAX
	};

	// When extending, make sure not to overflow the size of the MaterialKey below.
	enum SubEmitterMode
	{
		SUB_EMITTER_DISABLED,
		SUB_EMITTER_CONSTANT,
		SUB_EMITTER_AT_END,
		SUB_EMITTER_AT_COLLISION,
		SUB_EMITTER_AT_START,
		SUB_EMITTER_MAX
	};

	// When extending, make sure not to overflow the size of the MaterialKey below.
	enum CollisionMode
	{
		COLLISION_DISABLED,
		COLLISION_RIGID,
		COLLISION_HIDE_ON_CONTACT,
		COLLISION_MAX
	};

private:
	struct MaterialKey
	{
		// The bit size of the struct must be kept below or equal to 64 bits.
		// Consider this when extending ParticleFlags, EmissionShape, or SubEmitterMode.
		uint64_t texture_mask : PARAM_MAX;
		uint64_t texture_color : 1;
		uint64_t particle_flags : PARTICLE_FLAG_MAX;
		uint64_t emission_shape : 3;
		uint64_t invalid_key : 1;
		uint64_t has_emission_color : 1;
		uint64_t sub_emitter : 3;
		uint64_t attractor_enabled : 1;
		uint64_t collision_mode : 2;
		uint64_t collision_scale : 1;
		uint64_t turbulence_enabled : 1;
		uint64_t limiter_curve : 1;
		uint64_t alpha_curve : 1;
		uint64_t emission_curve : 1;
		uint64_t has_initial_ramp : 1;
		uint64_t orbit_uses_curve_xyz : 1;
		uint64_t use_scale_3d : 1;
		uint64_t use_rotation_3d : 1;
		uint64_t use_rotation_velocity_3d : 1;
		uint64_t use_rotation_velocity_3d_curve : 1;

		MaterialKey() { memset(this, 0, sizeof(MaterialKey)); }

		static uint32_t hash(const MaterialKey& p_key)
		{
			return hash_djb2_buffer((const uint8_t*)&p_key, sizeof(MaterialKey));
		}

		bool operator==(const MaterialKey& p_key) const
		{
			return memcmp(this, &p_key, sizeof(MaterialKey)) == 0;
		}

		bool operator<(const MaterialKey& p_key) const
		{
			return memcmp(this, &p_key, sizeof(MaterialKey)) < 0;
		}
	};

	using ShaderData = StandardMaterial3D::ShaderData;

	static Mutex shader_map_mutex;
	static HashMap<MaterialKey, ShaderData, MaterialKey> shader_map;
	static RBSet<String> min_max_properties;

	MaterialKey current_key;
	RID shader_rid;

	static Mutex dirty_materials_mutex;
	static SelfList<ParticleProcessMaterial>::List dirty_materials;


	SelfList<ParticleProcessMaterial> element;

	void _update_shader();
	_FORCE_INLINE_ void _queue_shader_change();

	Vector3 direction;
	float spread = 0.0f;
	float flatness = 0.0f;

	float params_min[PARAM_MAX] = {};
	float params_max[PARAM_MAX] = {};
	float params[PARAM_MAX] = {};

	Ref<Texture2D> tex_parameters[PARAM_MAX];
	Color color;
	Ref<Texture2D> color_ramp;
	Ref<Texture2D> alpha_curve;
	Ref<Texture2D> emission_curve;
	Ref<Texture2D> color_initial_ramp;
	Ref<Texture2D> velocity_limit_curve;

	bool directional_velocity_global = false;
	Vector3 velocity_pivot;

	bool particle_flags[PARTICLE_FLAG_MAX];

	EmissionShape emission_shape;
	float emission_sphere_radius = 0.0f;
	Vector3 emission_box_extents;
	Ref<Texture2D> emission_point_texture;
	Ref<Texture2D> emission_normal_texture;
	Ref<Texture2D> emission_color_texture;
	Vector3 emission_ring_axis;
	real_t emission_ring_height = 0.0f;
	real_t emission_ring_radius = 0.0f;
	real_t emission_ring_inner_radius = 0.0f;
	real_t emission_ring_cone_angle = 0.0f;
	int emission_point_count = 1;
	Vector3 emission_shape_offset;
	Vector3 emission_shape_scale;

	bool turbulence_enabled;
	Vector3 turbulence_noise_speed;
	Ref<Texture2D> turbulence_color_ramp;
	float turbulence_noise_strength = 0.0f;
	float turbulence_noise_scale = 0.0f;
	float turbulence_noise_speed_random = 0.0f;

	Vector3 gravity;

	double lifetime_randomness = 0.0;
	double inherit_emitter_velocity_ratio = 0.0;

	bool use_rotation_3d = false;
	bool use_scale_3d = false;
	Vector3 scale_3d_min;
	Vector3 scale_3d_max;
	Vector3 rotation_3d_min;
	Vector3 rotation_3d_max;
	bool using_rotation_velocity_3d = false;
	Vector3 rotation_velocity_3d_min;
	Vector3 rotation_velocity_3d_max;
	Ref<Texture2D> rotation_velocity_3d_curve;

	SubEmitterMode sub_emitter_mode;
	double sub_emitter_frequency = 0.0;
	int sub_emitter_amount_at_end = 0;
	int sub_emitter_amount_at_collision = 0;
	int sub_emitter_amount_at_start = 0;
	bool sub_emitter_keep_velocity = false;
	// do not save emission points here

	bool attractor_interaction_enabled = false;
	CollisionMode collision_mode;
	bool collision_scale = false;
	float collision_friction = 0.0f;
	float collision_bounce = 0.0f;

public:
	static bool has_min_max_property(const String& p_name);

	void set_direction(Vector3 p_direction);
	Vector3 get_direction() const;

	void set_spread(float p_spread);
	float get_spread() const;

	void set_flatness(float p_flatness);
	float get_flatness() const;

	void set_velocity_pivot(const Vector3& p_pivot);
	Vector3 get_velocity_pivot();

	void set_param(Parameter p_param, const Vector2& p_value);
	Vector2 get_param(Parameter p_param) const;

	void set_param_min(Parameter p_param, float p_value);
	float get_param_min(Parameter p_param) const;

	void set_param_max(Parameter p_param, float p_value);
	float get_param_max(Parameter p_param) const;

	void set_param_texture(Parameter p_param, const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_param_texture(Parameter p_param) const;

	void set_velocity_limit_curve(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_velocity_limit_curve() const;

	void set_alpha_curve(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_alpha_curve() const;
	void set_color(const Color& p_color);
	Color get_color() const;

	void set_color_ramp(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_color_ramp() const;

	void set_color_initial_ramp(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_color_initial_ramp() const;

	void set_emission_curve(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_emission_curve() const;

	void set_use_scale_3d(const bool p_use_scale_3d);
	bool is_using_scale_3d() const;

	void set_scale_3d_min(const Vector3& p_scale_3d_min);
	Vector3 get_scale_3d_min() const;

	void set_scale_3d_max(const Vector3& p_scale_3d_max);
	Vector3 get_scale_3d_max() const;

	void set_use_rotation_3d(const bool p_use_scale_3d);
	bool is_using_rotation_3d() const;

	void set_rotation_3d_min(const Vector3& p_rotation_3d_min);
	Vector3 get_rotation_3d_min() const;

	void set_rotation_3d_max(const Vector3& p_rotation_3d_max);
	Vector3 get_rotation_3d_max() const;

	void set_particle_flag(ParticleFlags p_particle_flag, bool p_enable);
	bool get_particle_flag(ParticleFlags p_particle_flag) const;

	void set_emission_shape(EmissionShape p_shape);
	void set_emission_sphere_radius(real_t p_radius);
	void set_emission_box_extents(Vector3 p_extents);
	void set_emission_point_texture(const Ref<Texture2D>& p_points);
	void set_emission_normal_texture(const Ref<Texture2D>& p_normals);
	void set_emission_color_texture(const Ref<Texture2D>& p_colors);
	void set_emission_ring_axis(Vector3 p_axis);
	void set_emission_ring_height(real_t p_height);
	void set_emission_ring_radius(real_t p_radius);
	void set_emission_ring_inner_radius(real_t p_radius);
	void set_emission_ring_cone_angle(real_t p_angle);
	void set_emission_point_count(int p_count);

	EmissionShape get_emission_shape() const;
	real_t get_emission_sphere_radius() const;
	Vector3 get_emission_box_extents() const;
	Ref<Texture2D> get_emission_point_texture() const;
	Ref<Texture2D> get_emission_normal_texture() const;
	Ref<Texture2D> get_emission_color_texture() const;
	Vector3 get_emission_ring_axis() const;
	real_t get_emission_ring_height() const;
	real_t get_emission_ring_radius() const;
	real_t get_emission_ring_inner_radius() const;
	real_t get_emission_ring_cone_angle() const;
	int get_emission_point_count() const;

	void set_turbulence_enabled(bool p_turbulence_enabled);
	void set_turbulence_noise_strength(float p_turbulence_noise_strength);
	void set_turbulence_noise_scale(float p_turbulence_noise_scale);
	void set_turbulence_noise_speed_random(float p_turbulence_noise_speed_random);
	void set_turbulence_noise_speed(const Vector3& p_turbulence_noise_speed);

	bool get_turbulence_enabled() const;
	float get_turbulence_noise_strength() const;
	float get_turbulence_noise_scale() const;
	float get_turbulence_noise_speed_random() const;
	Vector3 get_turbulence_noise_speed() const;

	void set_gravity(const Vector3& p_gravity);
	Vector3 get_gravity() const;

	void set_lifetime_randomness(double p_lifetime);
	double get_lifetime_randomness() const;

	void set_inherit_velocity_ratio(double p_ratio);
	double get_inherit_velocity_ratio();

	void set_use_rotation_velocity_3d(bool p_use_rotation_velocity_3d);
	bool is_using_rotation_velocity_3d() const;
	void set_rotation_velocity_3d_min(const Vector3& p_rotation_velocity_3d_min);
	Vector3 get_rotation_velocity_3d_min() const;
	void set_rotation_velocity_3d_max(const Vector3& p_rotation_velocity_3d_max);
	Vector3 get_rotation_velocity_3d_max() const;
	void set_rotation_velocity_3d_curve(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_rotation_velocity_3d_curve() const;

	void set_attractor_interaction_enabled(bool p_enable);
	bool is_attractor_interaction_enabled() const;

	void set_collision_mode(CollisionMode p_collision_mode);
	CollisionMode get_collision_mode() const;

	void set_collision_use_scale(bool p_scale);
	bool is_collision_using_scale() const;

	void set_collision_friction(float p_friction);
	float get_collision_friction() const;

	void set_collision_bounce(float p_bounce);
	float get_collision_bounce() const;

	static void init_shaders();
	static void finish_shaders();
	static void flush_changes();

	void set_sub_emitter_mode(SubEmitterMode p_sub_emitter_mode);
	SubEmitterMode get_sub_emitter_mode() const;

	void set_sub_emitter_frequency(double p_frequency);
	double get_sub_emitter_frequency() const;

	void set_sub_emitter_amount_at_end(int p_amount);
	int get_sub_emitter_amount_at_end() const;

	void set_sub_emitter_amount_at_collision(int p_amount);
	int get_sub_emitter_amount_at_collision() const;

	void set_sub_emitter_amount_at_start(int p_amount);
	int get_sub_emitter_amount_at_start() const;

	void set_sub_emitter_keep_velocity(bool p_enable);
	bool get_sub_emitter_keep_velocity() const;

	void set_emission_shape_offset(const Vector3& p_emission_shape_offset);
	Vector3 get_emission_shape_offset() const;

	void set_emission_shape_scale(const Vector3& p_emission_shape_scale);
	Vector3 get_emission_shape_scale() const;

	virtual RID get_rid() const override;
	virtual RID get_shader_rid() const override;

	virtual Shader::Mode get_shader_mode() const override;

	ParticleProcessMaterial();
	~ParticleProcessMaterial();
};

#include "core/io/ip.h"
#include "core/math/vector2.h"

class CameraAttributes : public Resource
{
public:
	enum Mode
	{
		MODE_BASE,
		MODE_PRACTICAL,
		MODE_PHYSICAL,
	};

private:
	RID camera_attributes;
	Mode mode = MODE_BASE;

	bool dof_blur_far_enabled = false;
	float dof_blur_far_distance = 10.0;
	float dof_blur_far_transition = 5.0;

	bool dof_blur_near_enabled = false;
	float dof_blur_near_distance = 2.0;
	float dof_blur_near_transition = 1.0;

	float dof_blur_amount = 0.1;
	void _update_dof_blur();

	float exposure_aperture = 16.0;
	float exposure_shutter_speed = 100.0;

	float frustum_focal_length = 35.0;
	float frustum_focus_distance = 10.0;
	real_t frustum_near = 0.05;
	real_t frustum_far = 4000.0;
	real_t frustum_fov = 75.0;
	void _update_frustum();

protected:
	float exposure_multiplier = 1.0;
	float exposure_sensitivity = 100.0;
	void _update_exposure();

	bool auto_exposure_enabled = false;
	float auto_exposure_min = 0.01;
	float auto_exposure_max = 64.0;
	float auto_exposure_speed = 0.5;
	float auto_exposure_scale = 0.4;

	virtual void _update_auto_exposure();

public:
	virtual RID get_rid() const override;

	virtual float calculate_exposure_normalization() const;

	void set_exposure_multiplier(float p_multiplier);
	float get_exposure_multiplier() const;
	void set_exposure_sensitivity(float p_sensitivity);
	float get_exposure_sensitivity() const;

	void set_auto_exposure_enabled(bool p_enabled);
	bool is_auto_exposure_enabled() const;
	void set_auto_exposure_speed(float p_auto_exposure_speed);
	float get_auto_exposure_speed() const;
	void set_auto_exposure_scale(float p_auto_exposure_scale);
	float get_auto_exposure_scale() const;

	// Practical
	void set_dof_blur_far_enabled(bool p_enabled);
	bool is_dof_blur_far_enabled() const;
	void set_dof_blur_far_distance(float p_distance);
	float get_dof_blur_far_distance() const;
	void set_dof_blur_far_transition(float p_distance);
	float get_dof_blur_far_transition() const;

	void set_dof_blur_near_enabled(bool p_enabled);
	bool is_dof_blur_near_enabled() const;
	void set_dof_blur_near_distance(float p_distance);
	float get_dof_blur_near_distance() const;
	void set_dof_blur_near_transition(float p_distance);
	float get_dof_blur_near_transition() const;
	void set_dof_blur_amount(float p_amount);
	float get_dof_blur_amount() const;

	void set_auto_exposure_min_sensitivity(float p_min);
	float get_auto_exposure_min_sensitivity() const;
	void set_auto_exposure_max_sensitivity(float p_max);
	float get_auto_exposure_max_sensitivity() const;

	// Physical
	void set_aperture(float p_aperture);
	float get_aperture() const;
	void set_shutter_speed(float p_shutter_speed);
	float get_shutter_speed() const;
	void set_focal_length(float p_focal_length);
	float get_focal_length() const;
	void set_focus_distance(float p_focus_distance);
	float get_focus_distance() const;
	void set_near(real_t p_near);
	real_t get_near() const;
	void set_far(real_t p_far);
	real_t get_far() const;
	real_t get_fov() const;

	void set_auto_exposure_min_exposure_value(float p_min);
	float get_auto_exposure_min_exposure_value() const;
	void set_auto_exposure_max_exposure_value(float p_max);
	float get_auto_exposure_max_exposure_value() const;

	CameraAttributes();
	~CameraAttributes();
};

using CameraAttributesPractical = CameraAttributes;
using CameraAttributesPhysical = CameraAttributes;

#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)
#include "core/io/ip.h"

class PhysicsMaterial : public Resource
{
	real_t friction = 1.0;
	bool rough = false;
	real_t bounce = 0.0;
	bool absorbent = false;

protected:

public:
	void set_friction(real_t p_val);

	_FORCE_INLINE_ real_t get_friction() const { return friction; }

	void set_rough(bool p_val);

	_FORCE_INLINE_ bool is_rough() const { return rough; }

	_FORCE_INLINE_ real_t computed_friction() const { return rough ? -friction : friction; }

	void set_bounce(real_t p_val);

	_FORCE_INLINE_ real_t get_bounce() const { return bounce; }

	void set_absorbent(bool p_val);

	_FORCE_INLINE_ bool is_absorbent() const { return absorbent; }

	_FORCE_INLINE_ real_t computed_bounce() const { return absorbent ? -bounce : bounce; }
};
#endif // !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)

#include <thirdparty/misc/ok_color.h>
#include "core/io/ip.h"

class Gradient : public Resource
{
public:
	enum InterpolationMode
	{
		GRADIENT_INTERPOLATE_LINEAR,
		GRADIENT_INTERPOLATE_CONSTANT,
		GRADIENT_INTERPOLATE_CUBIC,
	};

	enum ColorSpace
	{
		GRADIENT_COLOR_SPACE_SRGB,
		GRADIENT_COLOR_SPACE_LINEAR_SRGB,
		GRADIENT_COLOR_SPACE_OKLAB,
	};

	using Point = Pair<float, Color>;

private:
	LocalVector<Point> points;
	bool is_sorted = true;
	InterpolationMode interpolation_mode = GRADIENT_INTERPOLATE_LINEAR;
	ColorSpace interpolation_color_space = GRADIENT_COLOR_SPACE_SRGB;

	_FORCE_INLINE_ void _update_sorting()
	{
		if (!is_sorted) {
			std::sort(points.ptr(), points.ptr() + points.size(),
				[](const Point& a, const Point& b) { return a.first < b.first; });
			is_sorted = true;
		}
	}

	_FORCE_INLINE_ Color transform_color_space(const Color p_color) const
	{
		switch (interpolation_color_space) {
		case GRADIENT_COLOR_SPACE_SRGB:
		default:
			return p_color;

		case GRADIENT_COLOR_SPACE_LINEAR_SRGB:
			return p_color.srgb_to_linear();

		case GRADIENT_COLOR_SPACE_OKLAB:
			Color linear_color = p_color.srgb_to_linear();
			ok_color::RGB rgb{};
			rgb.r = linear_color.r;
			rgb.g = linear_color.g;
			rgb.b = linear_color.b;

			ok_color ok_color;
			ok_color::Lab lab_color = ok_color.linear_srgb_to_oklab(rgb);

			// Constructs an RGB color using the Lab values directly. This allows reusing the
			// interpolation code.
			return {lab_color.L, lab_color.a, lab_color.b, linear_color.a};
		}
	}

	_FORCE_INLINE_ Color inv_transform_color_space(const Color p_color) const
	{
		switch (interpolation_color_space) {
		case GRADIENT_COLOR_SPACE_SRGB:
		default:
			return p_color;

		case GRADIENT_COLOR_SPACE_LINEAR_SRGB:
			return p_color.linear_to_srgb();

		case GRADIENT_COLOR_SPACE_OKLAB:
			ok_color::Lab lab{};
			lab.L = p_color.r;
			lab.a = p_color.g;
			lab.b = p_color.b;

			ok_color new_ok_color;
			ok_color::RGB ok_rgb = new_ok_color.oklab_to_linear_srgb(lab);
			Color linear{ok_rgb.r, ok_rgb.g, ok_rgb.b, p_color.a};
			return linear.linear_to_srgb();
		}
	}

protected:

public:
	Gradient();
	virtual ~Gradient();

	void add_point(float p_offset, const Color& p_color);
	void remove_point(int p_index);
	void reverse();

	void set_offset(int pos, const float offset);
	float get_offset(int pos);

	void set_color(int pos, const Color& color);
	Color get_color(int pos);

	void set_offsets(const Vector<float>& p_offsets);
	Vector<float> get_offsets() const;

	void set_colors(const Vector<Color>& p_colors);
	Vector<Color> get_colors() const;

	void set_interpolation_mode(InterpolationMode p_interp_mode);
	InterpolationMode get_interpolation_mode();

	void set_interpolation_color_space(Gradient::ColorSpace p_color_space);
	ColorSpace get_interpolation_color_space();

	_FORCE_INLINE_ Color get_color_at_offset(float p_offset)
	{
		if (points.is_empty()) {
			return Color(0, 0, 0, 1);
		}

		_update_sorting();

		// Binary search.
		int low = 0;
		int high = points.size() - 1;
		int middle = 0;

#ifdef DEBUG_ENABLED
		if (low > high) {
			ERR_PRINT("low > high, this may be a bug");
		}
#endif

		while (low <= high) {
			middle = (low + high) / 2;
			const Point& point = points[middle];
			if (point.first > p_offset) {
				high = middle - 1; // search low end of array
			}
			else if (point.first < p_offset) {
				low = middle + 1; // search high end of array
			}
			else {
				return point.second;
			}
		}

		// Return sampled value.
		if (points[middle].first > p_offset) {
			middle--;
		}
		int first = middle;
		int second = middle + 1;
		if (second >= (int)points.size()) {
			return points[points.size() - 1].second;
		}
		if (first < 0) {
			return points[0].second;
		}
		const Point& point1 = points[first];
		const Point& point2 = points[second];
		float weight = (p_offset - point1.first) / (point2.first - point1.first);

		switch (interpolation_mode) {
		case GRADIENT_INTERPOLATE_CONSTANT: {
			return point1.second;
		}
		case GRADIENT_INTERPOLATE_LINEAR:
		default: { // Fallback to linear interpolation.
			Color color1 = transform_color_space(point1.second);
			Color color2 = transform_color_space(point2.second);

			Color interpolated = color1.lerp(color2, weight);
			return inv_transform_color_space(interpolated);
		}
		case GRADIENT_INTERPOLATE_CUBIC: {
			int p0 = first - 1;
			int p3 = second + 1;
			if (p3 >= (int)points.size()) {
				p3 = second;
			}
			if (p0 < 0) {
				p0 = first;
			}
			const Point& point0 = points[p0];
			const Point& point3 = points[p3];

			Color color0 = transform_color_space(point0.second);
			Color color1 = transform_color_space(point1.second);
			Color color2 = transform_color_space(point2.second);
			Color color3 = transform_color_space(point3.second);

			Color interpolated;
			interpolated[0] =
				Math::cubic_interpolate(color1[0], color2[0], color0[0], color3[0], weight);
			interpolated[1] =
				Math::cubic_interpolate(color1[1], color2[1], color0[1], color3[1], weight);
			interpolated[2] =
				Math::cubic_interpolate(color1[2], color2[2], color0[2], color3[2], weight);
			interpolated[3] =
				Math::cubic_interpolate(color1[3], color2[3], color0[3], color3[3], weight);

			return inv_transform_color_space(interpolated);
		}
		}
	}

	int get_point_count() const;
};

class GradientTexture2D final : public Texture2D
{
public:
	enum Fill
	{
		FILL_LINEAR,
		FILL_RADIAL,
		FILL_SQUARE,
		FILL_CONIC,
	};

	enum Repeat
	{
		REPEAT_NONE,
		REPEAT,
		REPEAT_MIRROR,
	};

private:
	Ref<Gradient> gradient;
	mutable RID texture;

	int width = 64;
	int height = 64;

	bool is_1d = false;
	bool use_hdr = false;

	Vector2 fill_from;
	Vector2 fill_to = Vector2(1, 0);

	Fill fill = FILL_LINEAR;
	Repeat repeat = REPEAT_NONE;

	float _get_gradient_offset_at(int x, int y) const;

	mutable bool update_pending = false;
	void _queue_update();
	void _update() const;

public:
	void set_gradient(Ref<Gradient> p_gradient);
	Ref<Gradient> get_gradient() const;

	void set_width(int p_width);
	virtual int get_width() const override;
	void set_height(int p_height);
	virtual int get_height() const override;

	bool is_1d_texture() const { return is_1d; }

	void set_use_hdr(bool p_enabled);
	bool is_using_hdr() const;

	void set_fill(Fill p_fill);
	Fill get_fill() const;
	void set_fill_from(Vector2 p_fill_from);
	Vector2 get_fill_from() const;
	void set_fill_to(Vector2 p_fill_to);
	Vector2 get_fill_to() const;

	void set_repeat(Repeat p_repeat);
	Repeat get_repeat() const;

	virtual RID get_rid() const override;

	virtual bool has_alpha() const override { return true; }

	virtual Ref<Image> get_image() const override;
	void update_now() const;

	explicit GradientTexture2D(bool p_1d = false);
	virtual ~GradientTexture2D();
};

#include "core/io/ip.h"

class Sky;

class Environment : public Resource
{
public:
	enum BGMode
	{
		BG_CLEAR_COLOR,
		BG_COLOR,
		BG_SKY,
		BG_CANVAS,
		BG_KEEP,
		BG_CAMERA_FEED,
		BG_MAX
	};

	enum AmbientSource
	{
		AMBIENT_SOURCE_BG,
		AMBIENT_SOURCE_DISABLED,
		AMBIENT_SOURCE_COLOR,
		AMBIENT_SOURCE_SKY,
	};

	enum ReflectionSource
	{
		REFLECTION_SOURCE_BG,
		REFLECTION_SOURCE_DISABLED,
		REFLECTION_SOURCE_SKY,
	};

	enum ToneMapper
	{
		TONE_MAPPER_LINEAR,
		TONE_MAPPER_REINHARDT,
		TONE_MAPPER_FILMIC,
		TONE_MAPPER_ACES,
		TONE_MAPPER_AGX,
	};

	enum SDFGIYScale
	{
		SDFGI_Y_SCALE_50_PERCENT,
		SDFGI_Y_SCALE_75_PERCENT,
		SDFGI_Y_SCALE_100_PERCENT,
	};

	enum FogMode
	{
		FOG_MODE_EXPONENTIAL,
		FOG_MODE_DEPTH,
	};

	enum GlowBlendMode
	{
		GLOW_BLEND_MODE_ADDITIVE,
		GLOW_BLEND_MODE_SCREEN,
		GLOW_BLEND_MODE_SOFTLIGHT,
		GLOW_BLEND_MODE_REPLACE,
		GLOW_BLEND_MODE_MIX,
	};

private:
	RID environment;

	// Background
	BGMode bg_mode = BG_CLEAR_COLOR;
	Ref<Sky> bg_sky;
	float bg_sky_custom_fov = 0.0;
	Vector3 bg_sky_rotation;
	Color bg_color;
	int bg_canvas_max_layer = 0;
	int bg_camera_feed_id = 1;
	float bg_energy_multiplier = 1.0;
	float bg_intensity = 30000.0; // Measured in nits or candela/m^2
	void _update_bg_energy();

	// Ambient light
	Color ambient_color;
	AmbientSource ambient_source = AMBIENT_SOURCE_BG;
	float ambient_energy = 1.0;
	float ambient_sky_contribution = 1.0;
	ReflectionSource reflection_source = REFLECTION_SOURCE_BG;
	void _update_ambient_light();

	// Tonemap
	ToneMapper tone_mapper = TONE_MAPPER_LINEAR;
	float tonemap_exposure = 1.0;
	float tonemap_white = 1.0;
	float tonemap_agx_white = 16.29;   // Default to Blender's AgX white.
	float tonemap_agx_contrast = 1.25; // Default to approximately Blender's AgX contrast.
	void _update_tonemap();

	// SSR
	bool ssr_enabled = false;
	int ssr_max_steps = 64;
	float ssr_fade_in = 0.15;
	float ssr_fade_out = 2.0;
	float ssr_depth_tolerance = 0.5;
	void _update_ssr();

	// SSAO
	bool ssao_enabled = false;
	float ssao_radius = 1.0;
	float ssao_intensity = 2.0;
	float ssao_power = 1.5;
	float ssao_detail = 0.5;
	float ssao_horizon = 0.06;
	float ssao_sharpness = 0.98;
	float ssao_direct_light_affect = 0.0;
	float ssao_ao_channel_affect = 0.0;
	void _update_ssao();

	// SSIL
	bool ssil_enabled = false;
	float ssil_radius = 5.0;
	float ssil_intensity = 1.0;
	float ssil_sharpness = 0.98;
	float ssil_normal_rejection = 1.0;

	void _update_ssil();

	// SDFGI
	bool sdfgi_enabled = false;
	int sdfgi_cascades = 4;
	float sdfgi_min_cell_size = 0.2;
	SDFGIYScale sdfgi_y_scale = SDFGI_Y_SCALE_75_PERCENT;
	bool sdfgi_use_occlusion = false;
	float sdfgi_bounce_feedback = 0.5;
	bool sdfgi_read_sky_light = true;
	float sdfgi_energy = 1.0;
	float sdfgi_normal_bias = 1.1;
	float sdfgi_probe_bias = 1.1;
	void _update_sdfgi();

	// Glow
	bool glow_enabled = false;
	Vector<float> glow_levels;
	bool glow_normalize_levels = false;
	float glow_intensity = 0.3;
	float glow_strength = 1.0;
	float glow_mix = 0.05;
	float glow_bloom = 0.0;
	GlowBlendMode glow_blend_mode = GLOW_BLEND_MODE_SCREEN;
	float glow_hdr_bleed_threshold = 1.0;
	float glow_hdr_bleed_scale = 2.0;
	float glow_hdr_luminance_cap = 12.0;
	float glow_map_strength = 0.8f;
	Ref<Texture> glow_map;
	void _update_glow();

	// Fog
	bool fog_enabled = false;
	FogMode fog_mode = FOG_MODE_EXPONENTIAL;
	Color fog_light_color = Color(0.518, 0.553, 0.608);
	float fog_light_energy = 1.0;
	float fog_sun_scatter = 0.0;
	float fog_density = 0.01;
	float fog_height = 0.0;
	float fog_height_density = 0.0; // can be negative to invert effect
	float fog_aerial_perspective = 0.0;
	float fog_sky_affect = 1.0;

	void _update_fog();

	// Depth Fog
	float fog_depth_curve = 1.0;
	float fog_depth_begin = 10.0;
	float fog_depth_end = 100.0;

	void _update_fog_depth();

	// Volumetric Fog
	bool volumetric_fog_enabled = false;
	float volumetric_fog_density = 0.05;
	Color volumetric_fog_albedo = Color(1.0, 1.0, 1.0);
	Color volumetric_fog_emission = Color(0.0, 0.0, 0.0);
	float volumetric_fog_emission_energy = 1.0;
	float volumetric_fog_anisotropy = 0.2;
	float volumetric_fog_length = 64.0;
	float volumetric_fog_detail_spread = 2.0;
	float volumetric_fog_gi_inject = 1.0;
	float volumetric_fog_ambient_inject = 0.0;
	float volumetric_fog_sky_affect = 1.0;
	bool volumetric_fog_temporal_reproject = true;
	float volumetric_fog_temporal_reproject_amount = 0.9;
	void _update_volumetric_fog();

	// Adjustment
	bool adjustment_enabled = false;
	float adjustment_brightness = 1.0;
	float adjustment_contrast = 1.0;
	float adjustment_saturation = 1.0;
	bool use_1d_color_correction = true;
	Ref<Texture> adjustment_color_correction;
	void _update_adjustment();

protected:

public:
	virtual RID get_rid() const override;

	// Background
	void set_background(BGMode p_bg);
	BGMode get_background() const;
	void set_sky(const Ref<Sky>& p_sky);
	Ref<Sky> get_sky() const;
	void set_sky_custom_fov(float p_scale);
	float get_sky_custom_fov() const;
	void set_sky_rotation(const Vector3& p_rotation);
	Vector3 get_sky_rotation() const;
	void set_bg_color(const Color& p_color);
	Color get_bg_color() const;
	void set_bg_energy_multiplier(float p_energy);
	float get_bg_energy_multiplier() const;
	void set_bg_intensity(float p_energy);
	float get_bg_intensity() const;
	void set_canvas_max_layer(int p_max_layer);
	int get_canvas_max_layer() const;
	void set_camera_feed_id(int p_id);
	int get_camera_feed_id() const;

	// Ambient light
	void set_ambient_light_color(const Color& p_color);
	Color get_ambient_light_color() const;
	void set_ambient_source(AmbientSource p_source);
	AmbientSource get_ambient_source() const;
	void set_ambient_light_energy(float p_energy);
	float get_ambient_light_energy() const;
	void set_ambient_light_sky_contribution(float p_ratio);
	float get_ambient_light_sky_contribution() const;
	void set_reflection_source(ReflectionSource p_source);
	ReflectionSource get_reflection_source() const;

	// Tonemap
	void set_tonemapper(ToneMapper p_tone_mapper);
	ToneMapper get_tonemapper() const;
	void set_tonemap_exposure(float p_exposure);
	float get_tonemap_exposure() const;
	void set_tonemap_white(float p_white);
	float get_tonemap_white() const;
	void set_tonemap_agx_white(float p_white);
	float get_tonemap_agx_white() const;
	void set_tonemap_agx_contrast(float p_agx_contrast);
	float get_tonemap_agx_contrast() const;

	// SSR
	void set_ssr_enabled(bool p_enabled);
	bool is_ssr_enabled() const;
	void set_ssr_max_steps(int p_steps);
	int get_ssr_max_steps() const;
	void set_ssr_fade_in(float p_fade_in);
	float get_ssr_fade_in() const;
	void set_ssr_fade_out(float p_fade_out);
	float get_ssr_fade_out() const;
	void set_ssr_depth_tolerance(float p_depth_tolerance);
	float get_ssr_depth_tolerance() const;

	// SSAO
	void set_ssao_enabled(bool p_enabled);
	bool is_ssao_enabled() const;
	void set_ssao_radius(float p_radius);
	float get_ssao_radius() const;
	void set_ssao_intensity(float p_intensity);
	float get_ssao_intensity() const;
	void set_ssao_power(float p_power);
	float get_ssao_power() const;
	void set_ssao_detail(float p_detail);
	float get_ssao_detail() const;
	void set_ssao_horizon(float p_horizon);
	float get_ssao_horizon() const;
	void set_ssao_sharpness(float p_sharpness);
	float get_ssao_sharpness() const;
	void set_ssao_direct_light_affect(float p_direct_light_affect);
	float get_ssao_direct_light_affect() const;
	void set_ssao_ao_channel_affect(float p_ao_channel_affect);
	float get_ssao_ao_channel_affect() const;

	// SSIL
	void set_ssil_enabled(bool p_enabled);
	bool is_ssil_enabled() const;
	void set_ssil_radius(float p_radius);
	float get_ssil_radius() const;
	void set_ssil_intensity(float p_intensity);
	float get_ssil_intensity() const;
	void set_ssil_sharpness(float p_sharpness);
	float get_ssil_sharpness() const;
	void set_ssil_normal_rejection(float p_normal_rejection);
	float get_ssil_normal_rejection() const;

	// SDFGI
	void set_sdfgi_enabled(bool p_enabled);
	bool is_sdfgi_enabled() const;
	void set_sdfgi_cascades(int p_cascades);
	int get_sdfgi_cascades() const;
	void set_sdfgi_min_cell_size(float p_size);
	float get_sdfgi_min_cell_size() const;
	void set_sdfgi_max_distance(float p_distance);
	float get_sdfgi_max_distance() const;
	void set_sdfgi_cascade0_distance(float p_distance);
	float get_sdfgi_cascade0_distance() const;
	void set_sdfgi_y_scale(SDFGIYScale p_y_scale);
	SDFGIYScale get_sdfgi_y_scale() const;
	void set_sdfgi_use_occlusion(bool p_enabled);
	bool is_sdfgi_using_occlusion() const;
	void set_sdfgi_bounce_feedback(float p_amount);
	float get_sdfgi_bounce_feedback() const;
	void set_sdfgi_read_sky_light(bool p_enabled);
	bool is_sdfgi_reading_sky_light() const;
	void set_sdfgi_energy(float p_energy);
	float get_sdfgi_energy() const;
	void set_sdfgi_normal_bias(float p_bias);
	float get_sdfgi_normal_bias() const;
	void set_sdfgi_probe_bias(float p_bias);
	float get_sdfgi_probe_bias() const;

	// Glow
	void set_glow_enabled(bool p_enabled);
	bool is_glow_enabled() const;
	void set_glow_level(int p_level, float p_intensity);
	float get_glow_level(int p_level) const;
	void set_glow_normalized(bool p_normalized);
	bool is_glow_normalized() const;
	void set_glow_intensity(float p_intensity);
	float get_glow_intensity() const;
	void set_glow_strength(float p_strength);
	float get_glow_strength() const;
	void set_glow_mix(float p_mix);
	float get_glow_mix() const;
	void set_glow_bloom(float p_threshold);
	float get_glow_bloom() const;
	void set_glow_blend_mode(GlowBlendMode p_mode);
	GlowBlendMode get_glow_blend_mode() const;
	void set_glow_hdr_bleed_threshold(float p_threshold);
	float get_glow_hdr_bleed_threshold() const;
	void set_glow_hdr_bleed_scale(float p_scale);
	float get_glow_hdr_bleed_scale() const;
	void set_glow_hdr_luminance_cap(float p_amount);
	float get_glow_hdr_luminance_cap() const;
	void set_glow_map_strength(float p_strength);
	float get_glow_map_strength() const;
	void set_glow_map(Ref<Texture> p_glow_map);
	Ref<Texture> get_glow_map() const;

	// Fog

	void set_fog_enabled(bool p_enabled);
	bool is_fog_enabled() const;
	void set_fog_mode(FogMode p_mode);
	FogMode get_fog_mode() const;
	void set_fog_light_color(const Color& p_light_color);
	Color get_fog_light_color() const;
	void set_fog_light_energy(float p_amount);
	float get_fog_light_energy() const;
	void set_fog_sun_scatter(float p_amount);
	float get_fog_sun_scatter() const;

	void set_fog_density(float p_amount);
	float get_fog_density() const;
	void set_fog_height(float p_amount);
	float get_fog_height() const;
	void set_fog_height_density(float p_amount);
	float get_fog_height_density() const;
	void set_fog_aerial_perspective(float p_aerial_perspective);
	float get_fog_aerial_perspective() const;
	void set_fog_sky_affect(float p_sky_affect);
	float get_fog_sky_affect() const;

	// Depth Fog
	void set_fog_depth_curve(float p_curve);
	float get_fog_depth_curve() const;
	void set_fog_depth_begin(float p_begin);
	float get_fog_depth_begin() const;
	void set_fog_depth_end(float p_end);
	float get_fog_depth_end() const;

	// Volumetric Fog
	void set_volumetric_fog_enabled(bool p_enable);
	bool is_volumetric_fog_enabled() const;
	void set_volumetric_fog_density(float p_density);
	float get_volumetric_fog_density() const;
	void set_volumetric_fog_albedo(Color p_color);
	Color get_volumetric_fog_albedo() const;
	void set_volumetric_fog_emission(Color p_color);
	Color get_volumetric_fog_emission() const;
	void set_volumetric_fog_emission_energy(float p_begin);
	float get_volumetric_fog_emission_energy() const;
	void set_volumetric_fog_anisotropy(float p_anisotropy);
	float get_volumetric_fog_anisotropy() const;
	void set_volumetric_fog_length(float p_length);
	float get_volumetric_fog_length() const;
	void set_volumetric_fog_detail_spread(float p_detail_spread);
	float get_volumetric_fog_detail_spread() const;
	void set_volumetric_fog_gi_inject(float p_gi_inject);
	float get_volumetric_fog_gi_inject() const;
	void set_volumetric_fog_ambient_inject(float p_ambient_inject);
	float get_volumetric_fog_ambient_inject() const;
	void set_volumetric_fog_sky_affect(float p_sky_affect);
	float get_volumetric_fog_sky_affect() const;
	void set_volumetric_fog_temporal_reprojection_enabled(bool p_enable);
	bool is_volumetric_fog_temporal_reprojection_enabled() const;
	void set_volumetric_fog_temporal_reprojection_amount(float p_amount);
	float get_volumetric_fog_temporal_reprojection_amount() const;

	// Adjustment
	void set_adjustment_enabled(bool p_enabled);
	bool is_adjustment_enabled() const;
	void set_adjustment_brightness(float p_brightness);
	float get_adjustment_brightness() const;
	void set_adjustment_contrast(float p_contrast);
	float get_adjustment_contrast() const;
	void set_adjustment_saturation(float p_saturation);
	float get_adjustment_saturation() const;
	void set_adjustment_color_correction(Ref<Texture> p_color_correction);
	Ref<Texture> get_adjustment_color_correction() const;

	Environment();
	~Environment();
};

#include "core/io/ip.h"

class RenderDataRD;

/* Compositor Effect */

class CompositorEffect : public Resource
{
public:
	enum EffectCallbackType
	{
		EFFECT_CALLBACK_TYPE_PRE_OPAQUE,
		EFFECT_CALLBACK_TYPE_POST_OPAQUE,
		EFFECT_CALLBACK_TYPE_POST_SKY,
		EFFECT_CALLBACK_TYPE_PRE_TRANSPARENT,
		EFFECT_CALLBACK_TYPE_POST_TRANSPARENT,
		EFFECT_CALLBACK_TYPE_MAX
	};

private:
	RID rid;
	bool enabled = true;
	EffectCallbackType effect_callback_type = EFFECT_CALLBACK_TYPE_POST_TRANSPARENT;

	bool access_resolved_color = false;
	bool access_resolved_depth = false;
	bool needs_motion_vectors = false;
	bool needs_normal_roughness = false;
	bool needs_separate_specular = false;

protected:

	void _call_render_callback(int p_effect_callback_type, const RenderDataRD* p_render_data);

public:
	virtual RID get_rid() const override { return rid; }

	void set_enabled(bool p_enabled);
	bool get_enabled() const;

	void set_effect_callback_type(EffectCallbackType p_callback_type);
	EffectCallbackType get_effect_callback_type() const;

	void set_access_resolved_color(bool p_enabled);
	bool get_access_resolved_color() const;

	void set_access_resolved_depth(bool p_enabled);
	bool get_access_resolved_depth() const;

	void set_needs_motion_vectors(bool p_enabled);
	bool get_needs_motion_vectors() const;

	void set_needs_normal_roughness(bool p_enabled);
	bool get_needs_normal_roughness() const;

	void set_needs_separate_specular(bool p_enabled);
	bool get_needs_separate_specular() const;

	CompositorEffect();
	~CompositorEffect();
};

/* Compositor */

class Compositor : public Resource
{
private:
	RID compositor;

	// Compositor effects
	LocalVector<Ref<CompositorEffect>> effects;

protected:

public:
	virtual RID get_rid() const override { return compositor; }

	Compositor();
	~Compositor();
};

#include "core/io/ip.h"

class Sky : public Resource
{
public:
	enum RadianceSize
	{
		RADIANCE_SIZE_32,
		RADIANCE_SIZE_64,
		RADIANCE_SIZE_128,
		RADIANCE_SIZE_256,
		RADIANCE_SIZE_512,
		RADIANCE_SIZE_1024,
		RADIANCE_SIZE_2048,
		RADIANCE_SIZE_MAX
	};

	enum ProcessMode
	{
		PROCESS_MODE_AUTOMATIC,
		PROCESS_MODE_QUALITY,
		PROCESS_MODE_INCREMENTAL,
		PROCESS_MODE_REALTIME
	};

private:
	RID sky;
	ProcessMode mode = PROCESS_MODE_AUTOMATIC;
	RadianceSize radiance_size = RADIANCE_SIZE_256;
	Ref<Material> sky_material;

protected:

public:
	void set_radiance_size(RadianceSize p_size);
	RadianceSize get_radiance_size() const;

	void set_process_mode(ProcessMode p_mode);
	ProcessMode get_process_mode() const;

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	virtual RID get_rid() const override;

	Sky();
	~Sky();
};

#include "core/os/mutex.h"
#include "core/io/ip.h"
#include "core/io/net_socket.h"
#include "core/io/ip.h"

template <typename T> class TypedArray;

class BitMap : public Resource
{
	Vector<uint8_t> bitmask;
	int width = 0;
	int height = 0;

	Vector<Vector<Vector2>> _march_square(const Rect2i& p_rect, const Point2i& p_start) const;

	TypedArray<PackedVector2Array> _opaque_to_polygons_bind(
		const Rect2i& p_rect, float p_epsilon) const;

public:
	void create(const Size2i& p_size);

	void set_bitv(const Point2i& p_pos, bool p_value);
	void set_bit(int p_x, int p_y, bool p_value);
	void set_bit_rect(const Rect2i& p_rect, bool p_value);
	bool get_bitv(const Point2i& p_pos) const;
	bool get_bit(int p_x, int p_y) const;

	int get_true_bit_count() const;

	Size2i get_size() const;
	void resize(const Size2i& p_new_size);

	void grow_mask(int p_pixels, const Rect2i& p_rect);
	void shrink_mask(int p_pixels, const Rect2i& p_rect);

	void blit(const Vector2i& p_pos, const Ref<BitMap>& p_bitmap);
	Ref<Image> convert_to_image() const;

	Vector<Vector<Vector2>> clip_opaque_to_polygons(
		const Rect2i& p_rect, float p_epsilon = 2.0) const;
};

class BitMap;

class ImageTexture final : public Texture2D
{
	using SVGData = std::tuple<String, float, float, bool, bool, RID, HashMap<double, RID>, HashMap<Color, Color>, Size2, Size2>;

	using ScalingLevel = Pair<HashSet<ImageTexture*>, int32_t>;

	static Mutex svg_mutex;
	static HashMap<double, ScalingLevel> scaling_levels;

	mutable RID texture;
	Image::Format format = Image::FORMAT_L8;
	bool mipmaps = false;
	int w = 0;
	int h = 0;
	Size2 size_override;
	mutable Ref<BitMap> alpha_cache;
	bool image_stored = false;
	SVGData* svg_data = nullptr;

	SVGData* _ensure_svg_data();
	void _svg_remove_scale(double p_scale);
	RID _svg_ensure_scale(double p_scale) const;
	RID _svg_load_at_scale(double p_scale, bool p_set_size) const;
	void _svg_update_texture();
	void _svg_clear();
	void _svg_destroy();

protected:
	virtual void reload_from_file() override;

public:
	void set_image(const Ref<Image>& p_image);
	static Ref<ImageTexture> create_from_image(const Ref<Image>& p_image);
	static Ref<ImageTexture> create_from_string(const String& p_source, float p_scale = 1.0f,
		float p_saturation = 1.0f, const HashMap<Color, Color>& p_color_map = HashMap<Color, Color>());

	// SVG / DPI-aware scalable source mode (folded from DPITexture).
	bool is_svg() const { return svg_data != nullptr; }

	void set_source(const String& p_source);
	String get_source() const;

	void set_fix_alpha_border(bool p_enabled);
	bool get_fix_alpha_border() const;

	void set_premult_alpha(bool p_enabled);
	bool get_premult_alpha() const;

	void set_base_scale(float p_scale);
	float get_base_scale() const;

	void set_saturation(float p_saturation);
	float get_saturation() const;

	void set_color_map(const HashMap<Color, Color>& p_color_map);
	HashMap<Color, Color> get_color_map() const;

	static void reference_scaling_level(double p_scale);
	static void unreference_scaling_level(double p_scale);

	virtual Image::Format get_format() const override;

	void update(const Ref<Image>& p_image);
	Ref<Image> get_image() const override;

	int get_width() const override;
	int get_height() const override;

	virtual RID get_rid() const override;
	virtual RID get_scaled_rid() const override;

	bool has_alpha() const override;
	virtual void draw(RID p_canvas_item, const Point2& p_pos,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile = false,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = true) const override;

	void draw_msdf_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1), int p_outline_size = 0, float p_px_range = 1.0,
		float p_scale = 1.0) const;
	void draw_lcd_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1)) const;

	bool is_pixel_opaque(int p_x, int p_y) const override;

	void set_size_override(const Size2i& p_size);

	virtual void set_path(const String& p_path, bool p_take_over = false) override;

	ImageTexture() = default;
	~ImageTexture();
};

class ImageTextureLayered final : public TextureLayered
{
	LayeredType layered_type = LAYERED_TYPE_2D_ARRAY;

	mutable RID texture;
	Image::Format format = Image::FORMAT_L8;

	int width = 0;
	int height = 0;
	int layers = 0;
	bool mipmaps = false;

public:
	void set_layered_type(LayeredType p_type);

	virtual Image::Format get_format() const override;
	virtual int get_width() const override;
	virtual int get_height() const override;
	virtual int get_layers() const override;
	virtual bool has_mipmaps() const override;
	virtual LayeredType get_layered_type() const override;

	Error create_from_images(Vector<Ref<Image>> p_images);
	void update_layer(const Ref<Image>& p_image, int p_layer);
	virtual Ref<Image> get_layer_data(int p_layer) const override;

	virtual RID get_rid() const override;
	virtual void set_path(const String& p_path, bool p_take_over = false) override;

	ImageTextureLayered(LayeredType p_layered_type = LAYERED_TYPE_2D_ARRAY);
	~ImageTextureLayered();
};

class ImageTexture3D final : public Texture3D
{
	mutable RID texture;

	Image::Format format = Image::FORMAT_L8;
	int width = 1;
	int height = 1;
	int depth = 1;
	bool mipmaps = false;
	bool images_stored = false;

public:
	virtual Image::Format get_format() const override;
	virtual int get_width() const override;
	virtual int get_height() const override;
	virtual int get_depth() const override;
	virtual bool has_mipmaps() const override;

	Error create(Image::Format p_format, int p_width, int p_height, int p_depth, bool p_mipmaps,
		const Vector<Ref<Image>>& p_data);
	void update(const Vector<Ref<Image>>& p_data);
	virtual Vector<Ref<Image>> get_data() const override;

	virtual RID get_rid() const override;
	virtual void set_path(const String& p_path, bool p_take_over = false) override;

	ImageTexture3D();
	~ImageTexture3D();
};

#include "core/os/mutex.h"
#include "core/string/ustring.h"

class AtlasTexture final : public Texture2D
{
public:
	enum
	{
		MAX_FRAMES = 256
	};

	using Frame = Pair<Ref<Texture2D>, float>;

private:

	using AnimData = std::tuple<RWLock, RID, RID, LocalVector<Frame>, int, int, bool, bool, float, float, uint64_t>;

	Ref<Texture2D> atlas;
	Rect2 region;		  // Only for property value.
	Rect2 rounded_region; // Region with rounded size (image size is always integer).
	Rect2 margin;
	bool filter_clip = false;

	mutable AnimData* anim = nullptr;

	Rect2 _get_region_rect() const;
	AnimData* _ensure_anim();
	void _update_proxy() const;

public:
	virtual int get_width() const override;
	virtual int get_height() const override;
	virtual RID get_rid() const override;

	virtual bool has_alpha() const override;

	void set_atlas(const Ref<Texture2D>& p_atlas);
	Ref<Texture2D> get_atlas() const;

	void set_region(const Rect2& p_region);
	Rect2 get_region() const;

	void set_margin(const Rect2& p_margin);
	Rect2 get_margin() const;

	void set_filter_clip(const bool p_enable);
	bool has_filter_clip() const;

	// Animated frame sequence mode (folded from AnimatedTexture).
	bool is_animated() const { return anim != nullptr; }

	void set_frames(int p_frames);
	int get_frames() const;

	void set_current_frame(int p_frame);
	int get_current_frame() const;

	void set_pause(bool p_pause);
	bool get_pause() const;

	void set_one_shot(bool p_one_shot);
	bool get_one_shot() const;

	void set_frame_texture(int p_frame, const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_frame_texture(int p_frame) const;

	void set_frame_duration(int p_frame, float p_duration);
	float get_frame_duration(int p_frame) const;

	void set_speed_scale(float p_scale);
	float get_speed_scale() const;

	virtual void draw(RID p_canvas_item, const Point2& p_pos,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile = false,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = true) const override;
	virtual bool get_rect_region(const Rect2& p_rect, const Rect2& p_src_rect, Rect2& r_rect,
		Rect2& r_src_rect) const override;

	bool is_pixel_opaque(int p_x, int p_y) const override;

	virtual Ref<Image> get_image() const override;

	AtlasTexture() = default;
	~AtlasTexture();
};

class BitMap;

class CompressedTexture2D final : public Texture2D
{
public:
	enum DataFormat
	{
		DATA_FORMAT_IMAGE,
		DATA_FORMAT_PNG,
		DATA_FORMAT_WEBP,
		DATA_FORMAT_BASIS_UNIVERSAL,
	};

	enum PortableDataFormat
	{
		PORTABLE_DATA_FORMAT_UNDEFINED,
		PORTABLE_DATA_FORMAT_IMAGE,
		PORTABLE_DATA_FORMAT_PNG,
		PORTABLE_DATA_FORMAT_WEBP,
		PORTABLE_DATA_FORMAT_BASIS_UNIVERSAL,
	};

	enum CompressionMode
	{
		COMPRESSION_MODE_LOSSLESS,
		COMPRESSION_MODE_LOSSY,
		COMPRESSION_MODE_BASIS_UNIVERSAL,
		COMPRESSION_MODE_S3TC,
		COMPRESSION_MODE_ETC2,
		COMPRESSION_MODE_BPTC,
		COMPRESSION_MODE_ASTC,
	};

	enum
	{
		FORMAT_VERSION = 1
	};

	enum FormatBits
	{
		FORMAT_BIT_STREAM = 1 << 22,
		FORMAT_BIT_HAS_MIPMAPS = 1 << 23,
		FORMAT_BIT_DETECT_3D = 1 << 24,
		// FORMAT_BIT_DETECT_SRGB = 1 << 25,
		FORMAT_BIT_DETECT_NORMAL = 1 << 26,
		FORMAT_BIT_DETECT_ROUGNESS = 1 << 27,
	};

private:
	String path_to_file;
	mutable RID texture;
	Image::Format format = Image::FORMAT_L8;
	int w = 0;
	int h = 0;
	mutable Ref<BitMap> alpha_cache;

	// Portable inline compressed buffer fields (folded from PortableCompressedTexture2D).
	bool is_portable = false;
	CompressionMode compression_mode = COMPRESSION_MODE_LOSSLESS;
	static bool keep_all_compressed_buffers;
	bool keep_compressed_buffer = false;
	Vector<uint8_t> compressed_buffer;
	Size2 size_override;
	bool mipmaps = false;
	bool image_stored = false;
	Image::BasisUniversalPackerParams basisu_params;

	Error _load_data(const String& p_path, int& r_width, int& r_height, Ref<Image>& image,
		bool& r_request_3d, bool& r_request_normal, bool& r_request_roughness, int& mipmap_limit,
		int p_size_limit = 0);
	virtual void reload_from_file() override;

	static void _requested_3d(void* p_ud);
	static void _requested_roughness(void* p_ud, const String& p_normal_path,
		RSE::TextureDetectRoughnessChannel p_roughness_channel);
	static void _requested_normal(void* p_ud);

	Vector<uint8_t> _get_data() const;
	void _set_data(const Vector<uint8_t>& p_data);

public:
	static Ref<Image> load_image_from_file(Ref<FileAccess> p_file, int p_size_limit);

	typedef void (*TextureFormatRequestCallback)(const Ref<CompressedTexture2D>&);
	typedef void (*TextureFormatRoughnessRequestCallback)(const Ref<CompressedTexture2D>&,
		const String& p_normal_path, RSE::TextureDetectRoughnessChannel p_roughness_channel);

	static TextureFormatRequestCallback request_3d_callback;
	static TextureFormatRoughnessRequestCallback request_roughness_callback;
	static TextureFormatRequestCallback request_normal_callback;

	virtual Image::Format get_format() const override;
	Error load(const String& p_path);
	String get_load_path() const;

	// Portable compressed mode API (folded from PortableCompressedTexture2D).
	bool is_portable_texture() const { return is_portable; }
	CompressionMode get_compression_mode() const;
	void create_from_image(const Ref<Image>& p_image, CompressionMode p_compression_mode,
		bool p_normal_map = false, float p_lossy_quality = 0.8f);
	void update(const Ref<Image>& p_image);

	void set_size_override(const Size2& p_size);
	Size2 get_size_override() const;

	void set_keep_compressed_buffer(bool p_keep);
	bool is_keeping_compressed_buffer() const;

	void set_basisu_compressor_params(int p_uastc_level, float p_rdo_quality_loss);

	static void set_keep_all_compressed_buffers(bool p_keep);
	static bool is_keeping_all_compressed_buffers();

	int get_width() const override;
	int get_height() const override;
	virtual RID get_rid() const override;

	virtual void set_path(const String& p_path, bool p_take_over = false) override;

	virtual void draw(RID p_canvas_item, const Point2& p_pos,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile = false,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false) const override;
	virtual void draw_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = true) const override;

	virtual bool is_pixel_opaque(int p_x, int p_y) const override;
	virtual bool has_alpha() const override;

	virtual Ref<Image> get_image() const override;

	CompressedTexture2D() = default;
	~CompressedTexture2D();
};

class CompressedTextureLayered final : public TextureLayered
{
public:
	enum DataFormat
	{
		DATA_FORMAT_IMAGE,
		DATA_FORMAT_PNG,
		DATA_FORMAT_WEBP,
		DATA_FORMAT_BASIS_UNIVERSAL,
	};

	enum
	{
		FORMAT_VERSION = 1
	};

	enum FormatBits
	{
		FORMAT_BIT_STREAM = 1 << 22,
		FORMAT_BIT_HAS_MIPMAPS = 1 << 23,
	};

private:
	Error _load_data(
		const String& p_path, Vector<Ref<Image>>& images, int& mipmap_limit, int p_size_limit = 0);
	String path_to_file;
	mutable RID texture;
	Image::Format format = Image::FORMAT_L8;
	int w = 0;
	int h = 0;
	int layers = 0;
	bool mipmaps = false;
	LayeredType layered_type = LayeredType::LAYERED_TYPE_2D_ARRAY;

	virtual void reload_from_file() override;

public:
	Image::Format get_format() const override;
	Error load(const String& p_path);
	String get_load_path() const;
	virtual LayeredType get_layered_type() const override;

	int get_width() const override;
	int get_height() const override;
	int get_layers() const override;
	virtual bool has_mipmaps() const override;
	virtual RID get_rid() const override;

	virtual void set_path(const String& p_path, bool p_take_over = false) override;

	virtual Ref<Image> get_layer_data(int p_layer) const override;

	CompressedTextureLayered(LayeredType p_layered_type = LAYERED_TYPE_2D_ARRAY);
	~CompressedTextureLayered();
};

class CompressedTexture3D final : public Texture3D
{
public:
	enum DataFormat
	{
		DATA_FORMAT_IMAGE,
		DATA_FORMAT_PNG,
		DATA_FORMAT_WEBP,
		DATA_FORMAT_BASIS_UNIVERSAL,
	};

	enum
	{
		FORMAT_VERSION = 1
	};

	enum FormatBits
	{
		FORMAT_BIT_STREAM = 1 << 22,
		FORMAT_BIT_HAS_MIPMAPS = 1 << 23,
	};

private:
	Error _load_data(const String& p_path, Vector<Ref<Image>>& r_data, Image::Format& r_format,
		int& r_width, int& r_height, int& r_depth, bool& r_mipmaps);
	String path_to_file;
	mutable RID texture;
	Image::Format format = Image::FORMAT_L8;
	int w = 0;
	int h = 0;
	int d = 0;
	bool mipmaps = false;

	virtual void reload_from_file() override;

public:
	Image::Format get_format() const override;
	Error load(const String& p_path);
	String get_load_path() const;

	int get_width() const override;
	int get_height() const override;
	int get_depth() const override;
	virtual bool has_mipmaps() const override;
	virtual RID get_rid() const override;

	virtual void set_path(const String& p_path, bool p_take_over = false) override;

	virtual Vector<Ref<Image>> get_data() const override;

	~CompressedTexture3D();
};

#include "core/io/net_socket.h"

#include "core/io/net_socket.h"

Error save_dds(const String &p_path, const Ref<Image> &p_img);
Vector<uint8_t> save_dds_buffer(const Ref<Image> &p_img);

#include <thirdparty/misc/FastNoiseLite.h>
#include "core/io/net_socket.h"

typedef fastnoiselite::FastNoiseLite _FastNoiseLite;

class FastNoiseLite final : public Resource
{
public:
	enum NoiseType
	{
		TYPE_SIMPLEX = _FastNoiseLite::NoiseType_OpenSimplex2,
		TYPE_SIMPLEX_SMOOTH = _FastNoiseLite::NoiseType_OpenSimplex2S,
		TYPE_CELLULAR = _FastNoiseLite::NoiseType_Cellular,
		TYPE_PERLIN = _FastNoiseLite::NoiseType_Perlin,
		TYPE_VALUE_CUBIC = _FastNoiseLite::NoiseType_ValueCubic,
		TYPE_VALUE = _FastNoiseLite::NoiseType_Value,
	};

	enum FractalType
	{
		FRACTAL_NONE = _FastNoiseLite::FractalType_None,
		FRACTAL_FBM = _FastNoiseLite::FractalType_FBm,
		FRACTAL_RIDGED = _FastNoiseLite::FractalType_Ridged,
		FRACTAL_PING_PONG = _FastNoiseLite::FractalType_PingPong,
	};

	enum CellularDistanceFunction
	{
		DISTANCE_EUCLIDEAN = _FastNoiseLite::CellularDistanceFunction_Euclidean,
		DISTANCE_EUCLIDEAN_SQUARED = _FastNoiseLite::CellularDistanceFunction_EuclideanSq,
		DISTANCE_MANHATTAN = _FastNoiseLite::CellularDistanceFunction_Manhattan,
		DISTANCE_HYBRID = _FastNoiseLite::CellularDistanceFunction_Hybrid
	};

	enum CellularReturnType
	{
		RETURN_CELL_VALUE = _FastNoiseLite::CellularReturnType_CellValue,
		RETURN_DISTANCE = _FastNoiseLite::CellularReturnType_Distance,
		RETURN_DISTANCE2 = _FastNoiseLite::CellularReturnType_Distance2,
		RETURN_DISTANCE2_ADD = _FastNoiseLite::CellularReturnType_Distance2Add,
		RETURN_DISTANCE2_SUB = _FastNoiseLite::CellularReturnType_Distance2Sub,
		RETURN_DISTANCE2_MUL = _FastNoiseLite::CellularReturnType_Distance2Mul,
		RETURN_DISTANCE2_DIV = _FastNoiseLite::CellularReturnType_Distance2Div
	};

	enum DomainWarpType
	{
		DOMAIN_WARP_SIMPLEX = _FastNoiseLite::DomainWarpType_OpenSimplex2,
		DOMAIN_WARP_SIMPLEX_REDUCED = _FastNoiseLite::DomainWarpType_OpenSimplex2Reduced,
		DOMAIN_WARP_BASIC_GRID = _FastNoiseLite::DomainWarpType_BasicGrid
	};

	enum DomainWarpFractalType
	{
		DOMAIN_WARP_FRACTAL_NONE,
		DOMAIN_WARP_FRACTAL_PROGRESSIVE,
		DOMAIN_WARP_FRACTAL_INDEPENDENT
	};

private:
	// Helper struct for get_seamless_image().
	template <typename T> struct img_buff
	{
		T* img = nullptr;
		int width; // Array dimensions & default modulo for image.
		int height;
		int offset_x; // Offset index location on image (wrapped by specified modulo).
		int offset_y;
		int alt_width; // Alternate module for image.
		int alt_height;

		enum ALT_MODULO
		{
			DEFAULT = 0,
			ALT_X,
			ALT_Y,
			ALT_XY
		};

		// Multi-dimensional array indexer (e.g. img[x][y]) that supports multiple modulos.
		T& operator()(int x, int y, ALT_MODULO mode = DEFAULT)
		{
			switch (mode) {
			case ALT_XY:
				return img[(x + offset_x) % alt_width + ((y + offset_y) % alt_height) * width];
			case ALT_X:
				return img[(x + offset_x) % alt_width + ((y + offset_y) % height) * width];
			case ALT_Y:
				return img[(x + offset_x) % width + ((y + offset_y) % alt_height) * width];
			default:
				return img[(x + offset_x) % width + ((y + offset_y) % height) * width];
			}
		}
	};

	union l2c
	{
		uint32_t l;
		uint8_t c[4];
	};

	template <typename T> T _alpha_blend(T p_bg, T p_fg, int p_alpha) const
	{
		l2c fg, bg, out;

		fg.l = p_fg;
		bg.l = p_bg;

		uint16_t alpha;
		uint16_t inv_alpha;

		// If no alpha argument specified, use the alpha channel in the color
		if (p_alpha == -1) {
			alpha = fg.c[3] + 1;
			inv_alpha = 256 - fg.c[3];
		}
		else {
			alpha = p_alpha + 1;
			inv_alpha = 256 - p_alpha;
		}

		out.c[0] = (uint8_t)((alpha * fg.c[0] + inv_alpha * bg.c[0]) >> 8);
		out.c[1] = (uint8_t)((alpha * fg.c[1] + inv_alpha * bg.c[1]) >> 8);
		out.c[2] = (uint8_t)((alpha * fg.c[2] + inv_alpha * bg.c[2]) >> 8);
		out.c[3] = 0xFF;

		return out.l;
	}

	template <typename T>
	Vector<Ref<Image>> _generate_seamless_image(Vector<Ref<Image>> p_src, int p_width, int p_height,
		int p_depth, bool p_invert, real_t p_blend_skirt) const
	{
		ERR_FAIL_COND_V(p_blend_skirt < 0, Vector<Ref<Image>>());

		int skirt_width = MAX(1, p_width * p_blend_skirt);
		int skirt_height = MAX(1, p_height * p_blend_skirt);
		int src_width = p_width + skirt_width;
		int src_height = p_height + skirt_height;
		int half_width = p_width * 0.5;
		int half_height = p_height * 0.5;
		int skirt_edge_x = half_width + skirt_width;
		int skirt_edge_y = half_height + skirt_height;

		Image::Format format = p_src[0]->get_format();
		int pixel_size = Image::get_format_pixel_size(format);

		Vector<Ref<Image>> images;
		images.resize(p_src.size());

		// First blend across x and y for all slices.
		for (int d = 0; d < images.size(); d++) {
			Vector<uint8_t> dest;
			dest.resize(p_width * p_height * pixel_size);

			img_buff<T> rd_src = {(T*)p_src[d]->get_data().ptr(), src_width, src_height, half_width,
				half_height, p_width, p_height};

			// `wr` is setup for straight x/y coordinate array access.
			img_buff<T> wr = {(T*)dest.ptrw(), p_width, p_height, 0, 0, 0, 0};
			// `rd_dest` is a readable pointer to `wr`, i.e. what has already been written to the
			// output buffer.
			img_buff<T> rd_dest = {(T*)dest.ptr(), p_width, p_height, 0, 0, 0, 0};

			// Swap the quadrants to make edges seamless.
			for (int y = 0; y < p_height; y++) {
				for (int x = 0; x < p_width; x++) {
					wr(x, y) = rd_src(x, y, img_buff<T>::ALT_XY);
				}
			}

			// Blend the vertical skirt over the middle seam.
			for (int x = half_width; x < skirt_edge_x; x++) {
				int alpha = 255 * (1 - Math::smoothstep(
										   0.1f, 0.9f, float(x - half_width) / float(skirt_width)));
				for (int y = 0; y < p_height; y++) {
					// Skip the center square
					if (y == half_height) {
						y = skirt_edge_y - 1;
					}
					else {
						wr(x, y) =
							_alpha_blend<T>(rd_dest(x, y), rd_src(x, y, img_buff<T>::ALT_Y), alpha);
					}
				}
			}

			// Blend the horizontal skirt over the middle seam.
			for (int y = half_height; y < skirt_edge_y; y++) {
				int alpha = 255 * (1 - Math::smoothstep(0.1f, 0.9f,
										   float(y - half_height) / float(skirt_height)));
				for (int x = 0; x < p_width; x++) {
					// Skip the center square
					if (x == half_width) {
						x = skirt_edge_x - 1;
					}
					else {
						wr(x, y) =
							_alpha_blend<T>(rd_dest(x, y), rd_src(x, y, img_buff<T>::ALT_X), alpha);
					}
				}
			}

			// Fill in the center square.
			for (int y = half_height; y < skirt_edge_y; y++) {
				for (int x = half_width; x < skirt_edge_x; x++) {
					int xpos = 255 * (1 - Math::smoothstep(0.1f, 0.9f,
											  float(x - half_width) / float(skirt_width)));
					int ypos = 255 * (1 - Math::smoothstep(0.1f, 0.9f,
											  float(y - half_height) / float(skirt_height)));

					T top_blend = _alpha_blend<T>(
						rd_src(x, y, img_buff<T>::ALT_X), rd_src(x, y, img_buff<T>::DEFAULT), xpos);
					T bottom_blend = _alpha_blend<T>(
						rd_src(x, y, img_buff<T>::ALT_XY), rd_src(x, y, img_buff<T>::ALT_Y), xpos);
					wr(x, y) = _alpha_blend<T>(bottom_blend, top_blend, ypos);
				}
			}
			Ref<Image> image = memnew(Image(p_width, p_height, false, format, dest));
			p_src.write[d].unref();
			images.write[d] = image;
		}

		// Now blend across z.
		if (p_depth > 1) {
			int skirt_depth = MAX(1, p_depth * p_blend_skirt);
			int half_depth = p_depth * 0.5;
			int skirt_edge_z = half_depth + skirt_depth;

			// Swap halves on depth.
			for (int i = 0; i < half_depth; i++) {
				Ref<Image> img = images[i];
				images.write[i] = images[i + half_depth];
				images.write[i + half_depth] = img;
			}

			Vector<Ref<Image>> new_images = images;
			new_images.resize(p_depth);

			// Scale seamless generation to third dimension.
			for (int z = half_depth; z < skirt_edge_z; z++) {
				int alpha = 255 * (1 - Math::smoothstep(
										   0.1f, 0.9f, float(z - half_depth) / float(skirt_depth)));

				Vector<uint8_t> img = images[z % p_depth]->get_data();
				Vector<uint8_t> skirt = images[(z - half_depth) + p_depth]->get_data();

				Vector<uint8_t> dest;
				dest.resize(images[0]->get_width() * images[0]->get_height() *
							Image::get_format_pixel_size(images[0]->get_format()));

				for (int i = 0; i < img.size(); i++) {
					uint8_t fg = skirt[i];
					uint8_t bg = img[i];

					uint16_t a = alpha + 1;
					uint16_t inv_a = 256 - alpha;

					dest.write[i] = (uint8_t)((a * fg + inv_a * bg) >> 8);
				}

				Ref<Image> new_image = memnew(Image(images[0]->get_width(), images[0]->get_height(),
					false, images[0]->get_format(), dest));
				new_images.write[z % p_depth] = new_image;
			}
			return new_images;
		}
		return images;
	}

	_FastNoiseLite _noise;
	_FastNoiseLite _domain_warp_noise;

	Vector3 offset;
	NoiseType noise_type = TYPE_SIMPLEX_SMOOTH;

	int seed = 0;
	real_t frequency = 0.01;

	// Fractal specific.
	FractalType fractal_type = FRACTAL_FBM;
	int fractal_octaves = 5;
	real_t fractal_lacunarity = 2;
	real_t fractal_gain = 0.5;
	real_t fractal_weighted_strength = 0;
	real_t fractal_ping_pong_strength = 2;

	// Cellular specific.
	CellularDistanceFunction cellular_distance_function = DISTANCE_EUCLIDEAN;
	CellularReturnType cellular_return_type = RETURN_DISTANCE;
	real_t cellular_jitter = 1.0;

	// Domain warp specific.
	bool domain_warp_enabled = false;
	DomainWarpType domain_warp_type = DOMAIN_WARP_SIMPLEX;
	real_t domain_warp_amplitude = 30.0;
	real_t domain_warp_frequency = 0.05;
	DomainWarpFractalType domain_warp_fractal_type = DOMAIN_WARP_FRACTAL_PROGRESSIVE;
	int domain_warp_fractal_octaves = 5;
	real_t domain_warp_fractal_lacunarity = 6;
	real_t domain_warp_fractal_gain = 0.5;

	_FastNoiseLite::FractalType _convert_domain_warp_fractal_type_enum(
		DomainWarpFractalType p_domain_warp_fractal_type);

public:
	FastNoiseLite();
	~FastNoiseLite();

	// General noise settings.

	void set_noise_type(NoiseType p_noise_type);
	NoiseType get_noise_type() const;

	void set_seed(int p_seed);
	int get_seed() const;

	void set_frequency(real_t p_freq);
	real_t get_frequency() const;

	void set_offset(Vector3 p_offset);
	Vector3 get_offset() const;

	// Fractal specific.

	void set_fractal_type(FractalType p_type);
	FractalType get_fractal_type() const;

	void set_fractal_octaves(int p_octaves);
	int get_fractal_octaves() const;

	void set_fractal_lacunarity(real_t p_lacunarity);
	real_t get_fractal_lacunarity() const;

	void set_fractal_gain(real_t p_gain);
	real_t get_fractal_gain() const;

	void set_fractal_weighted_strength(real_t p_weighted_strength);
	real_t get_fractal_weighted_strength() const;

	void set_fractal_ping_pong_strength(real_t p_ping_pong_strength);
	real_t get_fractal_ping_pong_strength() const;

	// Cellular specific.

	void set_cellular_distance_function(CellularDistanceFunction p_func);
	CellularDistanceFunction get_cellular_distance_function() const;

	void set_cellular_return_type(CellularReturnType p_ret);
	CellularReturnType get_cellular_return_type() const;

	void set_cellular_jitter(real_t p_jitter);
	real_t get_cellular_jitter() const;

	// Domain warp specific.

	void set_domain_warp_enabled(bool p_enabled);
	bool is_domain_warp_enabled() const;

	void set_domain_warp_type(DomainWarpType p_domain_warp_type);
	DomainWarpType get_domain_warp_type() const;

	void set_domain_warp_amplitude(real_t p_amplitude);
	real_t get_domain_warp_amplitude() const;

	void set_domain_warp_frequency(real_t p_frequency);
	real_t get_domain_warp_frequency() const;

	void set_domain_warp_fractal_type(DomainWarpFractalType p_domain_warp_fractal_type);
	DomainWarpFractalType get_domain_warp_fractal_type() const;

	void set_domain_warp_fractal_octaves(int p_octaves);
	int get_domain_warp_fractal_octaves() const;

	void set_domain_warp_fractal_lacunarity(real_t p_lacunarity);
	real_t get_domain_warp_fractal_lacunarity() const;

	void set_domain_warp_fractal_gain(real_t p_gain);
	real_t get_domain_warp_fractal_gain() const;

	// Noise evaluation & image generation methods.
	real_t get_noise_1d(real_t p_x) const;

	real_t get_noise_2dv(Vector2 p_v) const;
	real_t get_noise_2d(real_t p_x, real_t p_y) const;

	real_t get_noise_3dv(Vector3 p_v) const;
	real_t get_noise_3d(real_t p_x, real_t p_y, real_t p_z) const;

	Vector<Ref<Image>> _get_image(int p_width, int p_height, int p_depth, bool p_invert = false,
		bool p_in_3d_space = false, bool p_normalize = true) const;
	Ref<Image> get_image(int p_width, int p_height, bool p_invert = false,
		bool p_in_3d_space = false, bool p_normalize = true) const;

	Vector<Ref<Image>> _get_seamless_image(int p_width, int p_height, int p_depth,
		bool p_invert = false, bool p_in_3d_space = false, real_t p_blend_skirt = 0.1,
		bool p_normalize = true) const;
	Ref<Image> get_seamless_image(int p_width, int p_height, bool p_invert = false,
		bool p_in_3d_space = false, real_t p_blend_skirt = 0.1, bool p_normalize = true) const;

	void _changed();
};

template <> uint8_t FastNoiseLite::_alpha_blend<uint8_t>(uint8_t p_bg, uint8_t p_fg, int p_alpha) const;

class NoiseTexture2D final : public Texture2D
{
private:
	Ref<Image> image;

	bool first_time = true;
	bool update_queued = false;
	bool regen_queued = false;

	mutable RID texture;
	uint32_t flags = 0;

	Size2i size = Size2i(512, 512);
	bool invert = false;
	bool in_3d_space = false;
	bool generate_mipmaps = true;
	bool seamless = false;
	real_t seamless_blend_skirt = 0.1;
	bool as_normal_map = false;
	float bump_strength = 8.0;
	bool normalize = true;

	Ref<Gradient> color_ramp;
	Ref<FastNoiseLite> noise;

	void _thread_done(const Ref<Image>& p_image);
	void _thread_function();

	void _queue_update();
	Ref<Image> _generate_texture();
	void _update_texture();
	void _set_texture_image(const Ref<Image>& p_image);

	Ref<Image> _modulate_with_gradient(Ref<Image> p_image, Ref<Gradient> p_gradient);

public:
	void set_noise(Ref<FastNoiseLite> p_noise);
	Ref<FastNoiseLite> get_noise();

	void set_width(int p_width);
	void set_height(int p_height);

	void set_invert(bool p_invert);
	bool get_invert() const;

	void set_in_3d_space(bool p_enable);
	bool is_in_3d_space() const;

	void set_generate_mipmaps(bool p_enable);
	bool is_generating_mipmaps() const;

	void set_seamless(bool p_seamless);
	bool get_seamless();

	void set_seamless_blend_skirt(real_t p_blend_skirt);
	real_t get_seamless_blend_skirt();

	void set_as_normal_map(bool p_as_normal_map);
	bool is_normal_map();

	void set_bump_strength(float p_bump_strength);
	float get_bump_strength();

	void set_normalize(bool p_normalize);
	bool is_normalized() const;

	void set_color_ramp(const Ref<Gradient>& p_gradient);
	Ref<Gradient> get_color_ramp() const;

	int get_width() const override;
	int get_height() const override;

	virtual RID get_rid() const override;

	virtual bool has_alpha() const override { return false; }

	virtual Ref<Image> get_image() const override;

	NoiseTexture2D();
	virtual ~NoiseTexture2D() = default;
};

class NoiseTexture3D final : public Texture3D
{
private:
	bool first_time = true;
	bool update_queued = false;
	bool regen_queued = false;

	mutable RID texture;
	uint32_t flags = 0;

	int width = 64;
	int height = 64;
	int depth = 64;
	bool invert = false;
	bool seamless = false;
	real_t seamless_blend_skirt = 0.1;
	bool normalize = true;

	Ref<Gradient> color_ramp;
	Ref<FastNoiseLite> noise;

	Image::Format format = Image::FORMAT_L8;

	void _thread_function();

	void _queue_update();
	void _update_texture();

	Ref<Image> _modulate_with_gradient(Ref<Image> p_image, Ref<Gradient> p_gradient);

public:
	void set_noise(Ref<FastNoiseLite> p_noise);
	Ref<FastNoiseLite> get_noise();

	void set_width(int p_width);
	void set_height(int p_height);
	void set_depth(int p_depth);

	void set_invert(bool p_invert);
	bool get_invert() const;

	void set_seamless(bool p_seamless);
	bool get_seamless();

	void set_seamless_blend_skirt(real_t p_blend_skirt);
	real_t get_seamless_blend_skirt();

	void set_normalize(bool p_normalize);
	bool is_normalized() const;

	void set_color_ramp(const Ref<Gradient>& p_gradient);
	Ref<Gradient> get_color_ramp() const;

	virtual int get_width() const override;
	virtual int get_height() const override;
	virtual int get_depth() const override;

	virtual bool has_mipmaps() const override;

	virtual RID get_rid() const override;

	virtual Vector<Ref<Image>> get_data() const override;
	virtual Image::Format get_format() const override;

	NoiseTexture3D();
	virtual ~NoiseTexture3D() = default;
};

class ShaderPreprocessor
{
public:
	enum CompletionType
	{
		COMPLETION_TYPE_NONE,
		COMPLETION_TYPE_DIRECTIVE,
		COMPLETION_TYPE_PRAGMA_DIRECTIVE,
		COMPLETION_TYPE_PRAGMA,
		COMPLETION_TYPE_CONDITION,
		COMPLETION_TYPE_INCLUDE_PATH,
	};

	using FilePosition = ShaderLanguage::FilePosition;

	struct Region
	{
		String file;
		int from_line = -1;
		int to_line = -1;
		bool enabled = false;
		Region* parent = nullptr;
	};

private:
	using Token = Pair<char32_t, int>;

	// The real preprocessor that understands basic shader and preprocessor language syntax.
	class Tokenizer
	{
	public:
		String code;
		int line;
		int index;
		int size;
		LocalVector<Token> generated;

	private:
		void add_generated(const Token& p_t);
		char32_t next();

	public:
		int get_line() const;
		int get_index() const;
		char32_t peek();
		int consume_line_continuations(int p_offset);

		void get_and_clear_generated(LocalVector<char32_t>* r_out);
		void backtrack(char32_t p_what);
		LocalVector<Token> advance(char32_t p_what);
		void skip_whitespace();
		bool consume_empty_line();
		String get_identifier(bool* r_is_cursor = nullptr, bool p_started = false);
		String peek_identifier();
		Token get_token();

		Tokenizer(const String& p_code);
	};



	using Define = Pair<Pair<Vector<String>, String>, bool>;

	struct Branch
	{
		Vector<bool> conditions;
		Branch* parent = nullptr;
		bool else_defined = false;

		Branch() {}

		Branch(bool p_condition, Branch* p_parent) : parent(p_parent)
		{
			conditions.push_back(p_condition);
		}
	};

	struct State
	{
		RBMap<String, Define*> defines;
		List<Branch> branches;
		Branch* current_branch = nullptr;
		int condition_depth = 0;
		RBSet<String> includes;
		List<uint64_t> cyclic_include_hashes; // Holds code hash of includes.
		int include_depth = 0;
		String current_filename;
		String current_shader_type;
		String error;
		List<FilePosition> include_positions;
		bool save_regions = false;
		RBMap<String, List<Region>> regions;
		Region* previous_region = nullptr;
		bool disabled = false;
		CompletionType completion_type = COMPLETION_TYPE_NONE;
		HashSet<Ref<ShaderInclude>> shader_includes;
		bool completion_show_defines = false;
	};

private:
	LocalVector<char32_t> output;
	State* state = nullptr;

private:
	static bool is_char_word(char32_t p_char);
	static bool is_char_space(char32_t p_char);
	static bool is_char_end(char32_t p_char);
	static String vector_to_string(
		const LocalVector<char32_t>& p_v, int p_start = 0, int p_end = -1);
	static String tokens_to_string(const LocalVector<Token>& p_tokens);

	void _set_expected_error(const String& p_what, int p_line)
	{
		set_error(vformat(RTR("Expected a '%s'."), p_what), p_line);
	}

	void _set_unexpected_token_error(const String& p_what, int p_line)
	{
		set_error(vformat(RTR("Unexpected token: '%s'."), p_what), p_line);
	}

	void process_directive(Tokenizer* p_tokenizer);
	void process_define(Tokenizer* p_tokenizer);
	void process_elif(Tokenizer* p_tokenizer);
	void process_else(Tokenizer* p_tokenizer);
	void process_endif(Tokenizer* p_tokenizer);
	void process_error(Tokenizer* p_tokenizer);
	void process_if(Tokenizer* p_tokenizer);
	void process_ifdef(Tokenizer* p_tokenizer);
	void process_ifndef(Tokenizer* p_tokenizer);
	void process_include(Tokenizer* p_tokenizer);
	void process_pragma(Tokenizer* p_tokenizer);
	void process_undef(Tokenizer* p_tokenizer);

	void add_region(int p_line, bool p_enabled, Region* p_parent_region);
	void start_branch_condition(Tokenizer* p_tokenizer, bool p_success, bool p_continue = false);

	Error expand_condition(const String& p_string, int p_line, String& r_result);
	void expand_output_macros(int p_start, int p_line);
	Error expand_macros(const String& p_string, int p_line, String& r_result);
	bool expand_macros_once(const String& p_line, int p_line_number,
		const RBMap<String, Define*>::Element* p_define_pair, String& r_expanded);
	bool find_match(
		const String& p_string, const String& p_value, int& r_index, int& r_index_start);
	void concatenate_macro_body(String& r_body);

	String next_directive(Tokenizer* p_tokenizer, const Vector<String>& p_directives);
	void add_to_output(const String& p_str);
	void set_error(const String& p_error, int p_line);

	static Define* create_define(const String& p_body);
	void insert_builtin_define(String p_name, String p_value, State& p_state);

	void clear_state();

	Error preprocess(State* p_state, const String& p_code, String& r_result);

public:
	static void get_keyword_list(List<String>* r_keywords, bool p_include_shader_keywords,
		bool p_ignore_context_keywords = false);
	static void get_pragma_list(List<String>* r_pragmas);

	ShaderPreprocessor() = default;
	~ShaderPreprocessor() = default;
};

namespace ShaderTypes
{


    struct Type
    {
        HashMap<String, ShaderLanguage::FunctionInfo> functions;
        Vector<ShaderLanguage::ModeInfo> modes;
        Vector<ShaderLanguage::ModeInfo> stencil_modes;
    };

    inline HashMap<RSE::ShaderMode, Type> shader_modes;
    inline HashSet<String> shader_types;
    inline List<String> shader_types_list;

    const HashMap<String, ShaderLanguage::FunctionInfo>& get_functions(
        RSE::ShaderMode p_mode);
    const Vector<ShaderLanguage::ModeInfo>& get_modes(RSE::ShaderMode p_mode);
    const Vector<ShaderLanguage::ModeInfo>& get_stencil_modes(RSE::ShaderMode p_mode);
    const HashSet<String>& get_types();
    const List<String>& get_types_list();

    void initialize();
    void finalize();
} // namespace ShaderTypes

#include "core/io/ip.h"

namespace ShaderIncludeDB
{

	extern HashMap<String, String> built_in_includes;


	void register_built_in_include_file(
		const String& p_filename, const String& p_shader_code);
	PackedStringArray list_built_in_include_files();
	bool has_built_in_include_file(const String& p_filename);
	String get_built_in_include_file(const String& p_filename);
	String parse_include_files(const String& p_code);
} // namespace ShaderIncludeDB

#ifndef VOLTAIRE_GAME_MODULE
#include "core/io/ip.h"
#include "core/math/vector2.h"
#include "core/io/ip.h"

class DependencyTracker;
class Image;

class RasterizerSceneDummy;

class RasterizerDummy final
{
public:
	using DummyShaderUniforms = HashMap<String, ShaderLanguage::ShaderNode::Uniform>;
	using DummyMesh = Pair<Pair<Vector<RenderingServerTypes::SurfaceData>, Pair<int, RSE::BlendShapeMode>>, Pair<PackedFloat32Array, Dependency>>;
	using DummyTexture = std::tuple<String, int, int, int, int, Image::Format, Ref<Image>>;
	static DummyTexture make_dummy_texture()
	{
		return DummyTexture(String(), 0, 0, 0, 0, Image::FORMAT_L8, Ref<Image>());
	}
	using DummyRenderTarget = std::tuple<Point2i, Size2i, RID, bool, bool, bool, bool, Color, RSE::ViewportMSAA, bool>;
	static DummyRenderTarget make_dummy_render_target()
	{
		return DummyRenderTarget(Point2i(), Size2i(), RID(), false, false, false, false, Color(), RSE::VIEWPORT_MSAA_DISABLED, false);
	}
	using DummyCanvasTexture = std::tuple<RID, RID, RID, Color, real_t, RSE::CanvasItemTextureFilter, RSE::CanvasItemTextureRepeat>;
	static DummyCanvasTexture make_dummy_canvas_texture()
	{
		return DummyCanvasTexture(RID(), RID(), RID(), Color(1, 1, 1, 1), 1.0, RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT);
	}

private:
	struct Data
	{
		RID_Owner<bool, true> lightmap_owner;
		RID_Owner<RID> lightmap_instance_owner;
		HashMap<String, RSE::GlobalShaderParameterType> global_shader_variables;
		RID_Owner<DummyShaderUniforms> shader_owner;
		ShaderCompiler* dummy_compiler = nullptr;
		HashSet<RID> dummy_embedded_set;
		RID_Owner<Pair<RID, RID>> material_owner;
		RID_Owner<DummyMesh> mesh_owner;
		RID_Owner<PackedFloat32Array> multimesh_owner;
		RID_Owner<DummyTexture> texture_owner;
		RID_Owner<DummyRenderTarget> render_target_owner;
		RID_Owner<DummyCanvasTexture> canvas_texture_owner;
		Color default_clear_color = Color(0, 0, 0, 1);
	};

	static inline Data* data = nullptr;
	static inline uint64_t frame = 1;
	static inline double delta = 0.0;
	static inline double time = 0.0;
	static inline RasterizerSceneDummy* scene = nullptr;

	static void _ensure_data();
	_FORCE_INLINE_ static Data* _get_data()
	{
		if (unlikely(!data)) {
			_ensure_data();
		}
		return data;
	}

public:
	static void _noop() {}
	static bool _noop_free(RID) { return false; }

	static RendererSceneRender* get_scene();
	static void set_boot_image_with_stretch(const Ref<Image>& p_image, const Color& p_color,
		RSE::SplashStretchMode p_stretch_mode, bool p_use_filter = true) {}
	static void initialize();
	static void begin_frame(double frame_step);
	static void blit_render_targets_to_screen(DisplayServerEnums::WindowID p_screen,
		const RenderingServerTypes::BlitToScreen* p_render_targets, int p_amount) {}
	_ALWAYS_INLINE_ static bool is_opengl() { return false; }
	_ALWAYS_INLINE_ static void gl_end_frame(bool p_swap_buffers) {}
	static void end_frame(bool p_present);
	static void finalize();
	static bool is_initialized() { return data != nullptr; }
	static bool free(RID p_rid);
	static Error _create_current() { initialize(); return OK; }
	static void make_current();
	_ALWAYS_INLINE_ static uint64_t get_frame_number() { return frame; }
	_ALWAYS_INLINE_ static double get_frame_delta_time() { return delta; }
	_ALWAYS_INLINE_ static double get_total_time() { return time; }
	_ALWAYS_INLINE_ static bool can_create_resources_async() { return false; }

	/* FOG VOLUMES */

	static bool owns_fog_volume(RID p_rid) { return false; }

	static RID fog_volume_allocate() { return RID(); }

	static void fog_volume_initialize(RID p_rid) {}

	static void fog_volume_free(RID p_rid) {}

	static void fog_volume_set_shape(RID p_fog_volume, RSE::FogVolumeShape p_shape) {}

	static void fog_volume_set_size(RID p_fog_volume, const Vector3& p_size) {}

	static void fog_volume_set_material(RID p_fog_volume, RID p_material) {}

	static AABB fog_volume_get_aabb(RID p_fog_volume) { return AABB(); }

	static RSE::FogVolumeShape fog_volume_get_shape(RID p_fog_volume)
	{
		return RSE::FOG_VOLUME_SHAPE_ELLIPSOID;
	}

	/* VOXEL GI API */

	static bool owns_voxel_gi(RID p_rid) { return false; }

	static RID voxel_gi_allocate() { return RID(); }

	static void voxel_gi_free(RID p_rid) {}

	static void voxel_gi_initialize(RID p_rid) {}

	static void voxel_gi_allocate_data(RID p_voxel_gi, const Transform3D& p_to_cell_xform,
		const AABB& p_aabb, const Vector3i& p_octree_size, const Vector<uint8_t>& p_octree_cells,
		const Vector<uint8_t>& p_data_cells, const Vector<uint8_t>& p_distance_field,
		const Vector<int>& p_level_counts)
	{
	}

	static AABB voxel_gi_get_bounds(RID p_voxel_gi) { return AABB(); }

	static Vector3i voxel_gi_get_octree_size(RID p_voxel_gi) { return Vector3i(); }

	static Vector<uint8_t> voxel_gi_get_octree_cells(RID p_voxel_gi) { return Vector<uint8_t>(); }

	static Vector<uint8_t> voxel_gi_get_data_cells(RID p_voxel_gi) { return Vector<uint8_t>(); }

	static Vector<uint8_t> voxel_gi_get_distance_field(RID p_voxel_gi) { return Vector<uint8_t>(); }

	static Vector<int> voxel_gi_get_level_counts(RID p_voxel_gi) { return Vector<int>(); }

	static Transform3D voxel_gi_get_to_cell_xform(RID p_voxel_gi) { return Transform3D(); }

	static void voxel_gi_set_dynamic_range(RID p_voxel_gi, float p_range) {}

	static float voxel_gi_get_dynamic_range(RID p_voxel_gi) { return 0.0f; }

	static void voxel_gi_set_propagation(RID p_voxel_gi, float p_range) {}

	static float voxel_gi_get_propagation(RID p_voxel_gi) { return 0.0f; }

	static void voxel_gi_set_energy(RID p_voxel_gi, float p_range) {}

	static float voxel_gi_get_energy(RID p_voxel_gi) { return 0.0f; }

	static void voxel_gi_set_baked_exposure_normalization(RID p_voxel_gi, float p_baked_exposure) {}

	static float voxel_gi_get_baked_exposure_normalization(RID p_voxel_gi) { return 1.0f; }

	static void voxel_gi_set_bias(RID p_voxel_gi, float p_range) {}

	static float voxel_gi_get_bias(RID p_voxel_gi) { return 0.0f; }

	static void voxel_gi_set_normal_bias(RID p_voxel_gi, float p_range) {}

	static float voxel_gi_get_normal_bias(RID p_voxel_gi) { return 0.0f; }

	static void voxel_gi_set_interior(RID p_voxel_gi, bool p_enable) {}

	static bool voxel_gi_is_interior(RID p_voxel_gi) { return false; }

	static void voxel_gi_set_use_two_bounces(RID p_voxel_gi, bool p_enable) {}

	static bool voxel_gi_is_using_two_bounces(RID p_voxel_gi) { return false; }

	static uint32_t voxel_gi_get_version(RID p_voxel_gi) { return 0; }

	static void sdfgi_reset() {}

	/* Light API */
	static RID directional_light_allocate() { return RID(); }

	static void directional_light_initialize(RID p_rid) {}

	static RID omni_light_allocate() { return RID(); }

	static void omni_light_initialize(RID p_rid) {}

	static RID spot_light_allocate() { return RID(); }

	static void spot_light_initialize(RID p_rid) {}

	static RID area_light_allocate() { return RID(); }

	static void area_light_initialize(RID p_rid) {}

	static void light_free(RID p_rid) {}

	static void light_set_color(RID p_light, const Color& p_color) {}

	static void light_set_param(RID p_light, RSE::LightParam p_param, float p_value) {}

	static void light_set_shadow(RID p_light, bool p_enabled) {}

	static void light_set_projector(RID p_light, RID p_texture) {}

	static void light_set_negative(RID p_light, bool p_enable) {}

	static void light_set_cull_mask(RID p_light, uint32_t p_mask) {}

	static void light_set_distance_fade(
		RID p_light, bool p_enabled, float p_begin, float p_shadow, float p_length)
	{
	}

	static void light_set_reverse_cull_face_mode(RID p_light, bool p_enabled) {}

	static void light_set_shadow_caster_mask(RID p_light, uint32_t p_caster_mask) {}

	static uint32_t light_get_shadow_caster_mask(RID p_light) { return 0xFFFFFFFF; }

	static void light_set_bake_mode(RID p_light, RSE::LightBakeMode p_bake_mode) {}

	static void light_set_max_sdfgi_cascade(RID p_light, uint32_t p_cascade) {}

	static void light_omni_set_shadow_mode(RID p_light, RSE::LightOmniShadowMode p_mode) {}

	static void light_directional_set_shadow_mode(
		RID p_light, RSE::LightDirectionalShadowMode p_mode)
	{
	}

	static void light_directional_set_blend_splits(RID p_light, bool p_enable) {}

	static bool light_directional_get_blend_splits(RID p_light) { return false; }

	static void light_directional_set_sky_mode(RID p_light, RSE::LightDirectionalSkyMode p_mode) {}

	static RSE::LightDirectionalSkyMode light_directional_get_sky_mode(RID p_light)
	{
		return RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_AND_SKY;
	}

	static RSE::LightDirectionalShadowMode light_directional_get_shadow_mode(RID p_light)
	{
		return RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL;
	}

	static RSE::LightOmniShadowMode light_omni_get_shadow_mode(RID p_light)
	{
		return RSE::LIGHT_OMNI_SHADOW_DUAL_PARABOLOID;
	}

	static void light_area_set_size(RID p_light, const Vector2& p_size) {}

	static Vector2 light_area_get_size(RID p_light) { return Vector2(); }

	static void light_area_set_normalize_energy(RID p_light, bool p_enabled) {}

	static bool light_area_get_normalize_energy(RID p_light) { return true; }

	static void light_area_set_texture(RID p_light, RID p_texture) {}

	static RID light_area_get_texture(RID p_light) { return RID(); }

	static bool light_has_shadow(RID p_light) { return false; }

	static bool light_has_projector(RID p_light) { return false; }

	static RSE::LightType light_get_type(RID p_light) { return RSE::LIGHT_OMNI; }

	static AABB light_get_aabb(RID p_light) { return AABB(); }

	static float light_get_param(RID p_light, RSE::LightParam p_param) { return 0.0f; }

	static Color light_get_color(RID p_light) { return Color(); }

	static bool light_get_reverse_cull_face_mode(RID p_light) { return false; }

	static RSE::LightBakeMode light_get_bake_mode(RID p_light) { return RSE::LIGHT_BAKE_DISABLED; }

	static uint32_t light_get_max_sdfgi_cascade(RID p_light) { return 0; }

	static uint64_t light_get_version(RID p_light) { return 0; }

	static uint32_t light_get_cull_mask(RID p_light) { return 0; }

	/* LIGHT INSTANCE API */
	static RID light_instance_create(RID p_light) { return RID(); }

	static void light_instance_free(RID p_light) {}

	static void light_instance_set_transform(RID p_light_instance, const Transform3D& p_transform)
	{
	}

	static void light_instance_set_aabb(RID p_light_instance, const AABB& p_aabb) {}

	static void light_instance_set_shadow_transform(RID p_light_instance,
		const Projection& p_projection, const Transform3D& p_transform, float p_far, float p_split,
		int p_pass, float p_shadow_texel_size, float p_bias_scale = 1.0, float p_range_begin = 0,
		const Vector2& p_uv_scale = Vector2())
	{
	}

	static void light_instance_mark_visible(RID p_light_instance) {}

	static bool light_instance_is_shadow_visible_at_position(
		RID p_light_instance, const Vector3& p_position)
	{
		return false;
	}

	/* PROBE API */
	static RID reflection_probe_allocate() { return RID(); }

	static void reflection_probe_initialize(RID p_rid) {}

	static void reflection_probe_free(RID p_rid) {}

	static void reflection_probe_set_update_mode(RID p_probe, RSE::ReflectionProbeUpdateMode p_mode)
	{
	}

	static void reflection_probe_set_intensity(RID p_probe, float p_intensity) {}

	static void reflection_probe_set_blend_distance(RID p_probe, float p_blend_distance) {}

	static void reflection_probe_set_ambient_mode(
		RID p_probe, RSE::ReflectionProbeAmbientMode p_mode)
	{
	}

	static void reflection_probe_set_ambient_color(RID p_probe, const Color& p_color) {}

	static void reflection_probe_set_ambient_energy(RID p_probe, float p_energy) {}

	static void reflection_probe_set_max_distance(RID p_probe, float p_distance) {}

	static void reflection_probe_set_size(RID p_probe, const Vector3& p_size) {}

	static void reflection_probe_set_origin_offset(RID p_probe, const Vector3& p_offset) {}

	static void reflection_probe_set_as_interior(RID p_probe, bool p_enable) {}

	static void reflection_probe_set_enable_box_projection(RID p_probe, bool p_enable) {}

	static void reflection_probe_set_enable_shadows(RID p_probe, bool p_enable) {}

	static void reflection_probe_set_cull_mask(RID p_probe, uint32_t p_layers) {}

	static void reflection_probe_set_reflection_mask(RID p_probe, uint32_t p_layers) {}

	static void reflection_probe_set_resolution(RID p_probe, int p_resolution) {}

	static void reflection_probe_set_mesh_lod_threshold(RID p_probe, float p_ratio) {}

	static float reflection_probe_get_mesh_lod_threshold(RID p_probe) { return 0.0f; }

	static AABB reflection_probe_get_aabb(RID p_probe) { return AABB(); }

	static RSE::ReflectionProbeUpdateMode reflection_probe_get_update_mode(RID p_probe)
	{
		return RSE::REFLECTION_PROBE_UPDATE_ONCE;
	}

	static uint32_t reflection_probe_get_cull_mask(RID p_probe) { return 0; }

	static uint32_t reflection_probe_get_reflection_mask(RID p_probe) { return 0; }

	static Vector3 reflection_probe_get_size(RID p_probe) { return Vector3(); }

	static Vector3 reflection_probe_get_origin_offset(RID p_probe) { return Vector3(); }

	static float reflection_probe_get_origin_max_distance(RID p_probe) { return 0.0f; }

	static bool reflection_probe_renders_shadows(RID p_probe) { return false; }

	/* REFLECTION ATLAS */
	static RID reflection_atlas_create() { return RID(); }

	static void reflection_atlas_free(RID p_ref_atlas) {}

	static int reflection_atlas_get_size(RID p_ref_atlas) { return 0; }

	static void reflection_atlas_set_size(
		RID p_ref_atlas, int p_reflection_size, int p_reflection_count)
	{
	}

	/* REFLECTION PROBE INSTANCE */
	static RID reflection_probe_instance_create(RID p_probe) { return RID(); }

	static void reflection_probe_instance_free(RID p_instance) {}

	static void reflection_probe_instance_set_transform(
		RID p_instance, const Transform3D& p_transform)
	{
	}

	static bool reflection_probe_has_atlas_index(RID p_instance) { return false; }

	static void reflection_probe_release_atlas_index(RID p_instance) {}

	static bool reflection_probe_instance_needs_redraw(RID p_instance) { return false; }

	static bool reflection_probe_instance_has_reflection(RID p_instance) { return false; }

	static bool reflection_probe_instance_begin_render(RID p_instance, RID p_reflection_atlas)
	{
		return false;
	}

	static bool reflection_probe_instance_end_render(RID p_instance, RID p_reflection_atlas)
	{
		return false;
	}

	static Ref<RenderSceneBuffers> reflection_probe_atlas_get_render_buffers(RID p_reflection_atlas)
	{
		return Ref<RenderSceneBuffers>();
	}

	static bool reflection_probe_instance_postprocess_step(RID p_instance) { return true; }

	/* LIGHTMAP CAPTURE */
	static bool owns_lightmap(RID p_rid) { return data && data->lightmap_owner.owns(p_rid); }

	static RID lightmap_allocate();
	static void lightmap_initialize(RID p_rid);
	static void lightmap_free(RID p_rid);

	static void lightmap_set_textures(RID p_lightmap, RID p_light, bool p_uses_spherical_harmonics)
	{
	}

	static void lightmap_set_probe_bounds(RID p_lightmap, const AABB& p_bounds) {}

	static void lightmap_set_probe_interior(RID p_lightmap, bool p_interior) {}

	static void lightmap_set_probe_capture_data(RID p_lightmap, const PackedVector3Array& p_points,
		const PackedColorArray& p_point_sh, const PackedInt32Array& p_tetrahedra,
		const PackedInt32Array& p_bsp_tree)
	{
	}

	static void lightmap_set_baked_exposure_normalization(RID p_lightmap, float p_exposure) {}

	static PackedVector3Array lightmap_get_probe_capture_points(RID p_lightmap)
	{
		return PackedVector3Array();
	}

	static PackedColorArray lightmap_get_probe_capture_sh(RID p_lightmap)
	{
		return PackedColorArray();
	}

	static PackedInt32Array lightmap_get_probe_capture_tetrahedra(RID p_lightmap)
	{
		return PackedInt32Array();
	}

	static PackedInt32Array lightmap_get_probe_capture_bsp_tree(RID p_lightmap)
	{
		return PackedInt32Array();
	}

	static AABB lightmap_get_aabb(RID p_lightmap) { return AABB(); }

	static void lightmap_tap_sh_light(RID p_lightmap, const Vector3& p_point, Color* r_sh) {}

	static bool lightmap_is_interior(RID p_lightmap) { return false; }

	static void lightmap_set_probe_capture_update_speed(float p_speed) {}

	static float lightmap_get_probe_capture_update_speed() { return 0.0f; }

	static void lightmap_set_shadowmask_textures(RID p_lightmap, RID p_shadow) {}

	static RSE::ShadowmaskMode lightmap_get_shadowmask_mode(RID p_lightmap)
	{
		return RSE::SHADOWMASK_MODE_NONE;
	}

	static void lightmap_set_shadowmask_mode(RID p_lightmap, RSE::ShadowmaskMode p_mode) {}

	/* LIGHTMAP INSTANCE */
	static bool owns_lightmap_instance(RID p_rid)
	{
		return data && data->lightmap_instance_owner.owns(p_rid);
	}

	static RID lightmap_instance_create(RID p_lightmap);
	static void lightmap_instance_free(RID p_lightmap);

	static void lightmap_instance_set_transform(RID p_lightmap, const Transform3D& p_transform) {}

	/* SHADOW ATLAS API */
	static RID shadow_atlas_create() { return RID(); }

	static void shadow_atlas_free(RID p_atlas) {}

	static void shadow_atlas_set_size(RID p_atlas, int p_size, bool p_16_bits = true) {}

	static void shadow_atlas_set_quadrant_subdivision(
		RID p_atlas, int p_quadrant, int p_subdivision)
	{
	}

	static bool shadow_atlas_update_light(
		RID p_atlas, RID p_light_instance, float p_coverage, uint64_t p_light_version)
	{
		return false;
	}

	static void shadow_atlas_update(RID p_atlas) {}

	static void directional_shadow_atlas_set_size(int p_size, bool p_16_bits = true) {}

	static int get_directional_light_shadow_size(RID p_light_instance) { return 0; }

	static void set_directional_shadow_count(int p_count) {}

	/* GLOBAL SHADER UNIFORM API */
	static void global_shader_parameter_remove(const String& p_name);
	static Vector<String> global_shader_parameter_get_list();

	static RSE::GlobalShaderParameterType global_shader_parameter_get_type(const String& p_name);

	static void global_shader_parameters_load_settings(bool p_load_textures = true);

	static void global_shader_parameters_clear() {}

	static int32_t global_shader_parameters_instance_allocate(RID p_instance) { return 0; }

	static void global_shader_parameters_instance_free(RID p_instance) {}

	/* SHADER API */
	static bool owns_shader(RID p_rid) { return data && data->shader_owner.owns(p_rid); }

	static RID shader_allocate();
	static void shader_initialize(RID p_rid, bool p_embedded = true);
	static void shader_free(RID p_rid);

	static void shader_set_code(RID p_shader, const String& p_code);

	static void shader_set_path_hint(RID p_shader, const String& p_code) {}

	static String shader_get_code(RID p_shader) { return ""; }

	static void shader_set_default_texture_parameter(
		RID p_shader, const String& p_name, RID p_texture, int p_index)
	{
	}

	static RID shader_get_default_texture_parameter(
		RID p_shader, const String& p_name, int p_index)
	{
		return RID();
	}

	static RenderingServerTypes::ShaderNativeSourceCode shader_get_native_source_code(RID p_shader)
	{
		return RenderingServerTypes::ShaderNativeSourceCode();
	}

	static void shader_embedded_set_lock() {}

	static const HashSet<RID>& shader_embedded_set_get()
	{
		return _get_data()->dummy_embedded_set;
	}

	static void shader_embedded_set_unlock() {}

	/* MATERIAL API */
	static bool owns_material(RID p_rid) { return data && data->material_owner.owns(p_rid); }

	static RID material_allocate();
	static void material_initialize(RID p_rid);
	static void material_free(RID p_rid);

	static void material_set_render_priority(RID p_material, int priority) {}

	static void material_set_shader(RID p_shader_material, RID p_shader);

	static void material_set_next_pass(RID p_material, RID p_next_material);

	static bool material_is_animated(RID p_material) { return false; }

	static bool material_casts_shadows(RID p_material) { return false; }

	static RSE::CullMode material_get_cull_mode(RID p_material) { return RSE::CULL_MODE_DISABLED; }

	static void material_set_param_ubo(RID p_material, const uint8_t* p_data, uint32_t p_size) {}

	static void material_update_dependency(RID p_material, DependencyTracker* p_instance) {}

	/* MESH API */
	static _FORCE_INLINE_ DummyMesh* get_mesh(RID p_rid)
	{
		return data ? data->mesh_owner.get_or_null(p_rid) : nullptr;
	}
	static bool owns_mesh(RID p_rid) { return data && data->mesh_owner.owns(p_rid); }

	static RID mesh_allocate() { return _get_data()->mesh_owner.allocate_rid(); }
	static void mesh_initialize(RID p_rid)
	{
		DummyMesh dm;
		dm.first.second.second = RSE::BLEND_SHAPE_MODE_NORMALIZED;
		_get_data()->mesh_owner.initialize_rid(p_rid, dm);
	}
	static void mesh_free(RID p_rid)
	{
		if (!data) {
			return;
		}
		DummyMesh* m = data->mesh_owner.get_or_null(p_rid);
		ERR_FAIL_NULL(m);
		m->second.second.deleted_notify(p_rid);
		data->mesh_owner.free(p_rid);
	}

	static void mesh_set_blend_shape_count(RID p_mesh, int p_blend_shape_count)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		m->first.second.first = p_blend_shape_count;
	}

	static bool mesh_needs_instance(RID p_mesh, bool p_has_skeleton) { return false; }

	static void mesh_add_surface(RID p_mesh, const RenderingServerTypes::SurfaceData& p_surface)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		m->first.first.push_back(p_surface);
	}

	static int mesh_get_blend_shape_count(RID p_mesh)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(m, 0);
		return m->first.second.first;
	}

	static void mesh_set_blend_shape_mode(RID p_mesh, RSE::BlendShapeMode p_mode)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		m->first.second.second = p_mode;
	}

	static RSE::BlendShapeMode mesh_get_blend_shape_mode(RID p_mesh)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(m, RSE::BLEND_SHAPE_MODE_NORMALIZED);
		return m->first.second.second;
	}

	static void mesh_surface_update_vertex_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
	{
	}
	static void mesh_surface_update_attribute_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
	{
	}
	static void mesh_surface_update_skin_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
	{
	}
	static void mesh_surface_update_index_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
	{
	}

	static void mesh_surface_set_material(RID p_mesh, int p_surface, RID p_material)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		ERR_FAIL_INDEX(p_surface, m->first.first.size());
		m->first.first.write[p_surface].material = p_material;
	}

	static RID mesh_surface_get_material(RID p_mesh, int p_surface)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(m, RID());
		ERR_FAIL_INDEX_V(p_surface, m->first.first.size(), RID());
		return m->first.first[p_surface].material;
	}

	static RenderingServerTypes::SurfaceData mesh_get_surface(RID p_mesh, int p_surface)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(m, RenderingServerTypes::SurfaceData());
		ERR_FAIL_INDEX_V(p_surface, m->first.first.size(), RenderingServerTypes::SurfaceData());
		return m->first.first[p_surface];
	}

	static RID mesh_surface_get_vertex_buffer_rd_rid(RID p_mesh, int p_surface) { return RID(); }
	static RID mesh_surface_get_attribute_buffer_rd_rid(RID p_mesh, int p_surface) { return RID(); }
	static RID mesh_surface_get_skin_buffer_rd_rid(RID p_mesh, int p_surface) { return RID(); }
	static RID mesh_surface_get_index_buffer_rd_rid(RID p_mesh, int p_surface) { return RID(); }

	static int mesh_get_surface_count(RID p_mesh)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(m, 0);
		return m->first.first.size();
	}

	static void mesh_set_custom_aabb(RID p_mesh, const AABB& p_aabb) {}
	static AABB mesh_get_custom_aabb(RID p_mesh) { return AABB(); }
	static AABB mesh_get_aabb(RID p_mesh, RID p_skeleton) { return AABB(); }

	static void mesh_set_path(RID p_mesh, const String& p_path) {}
	static String mesh_get_path(RID p_mesh) { return String(); }
	static void mesh_set_shadow_mesh(RID p_mesh, RID p_shadow_mesh) {}

	static void mesh_clear(RID p_mesh)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		m->first.first.clear();
	}

	static void mesh_surface_remove(RID p_mesh, int p_surface)
	{
		DummyMesh* m = _get_data()->mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL(m);
		ERR_FAIL_INDEX(p_surface, m->first.first.size());
		m->first.first.remove_at(p_surface);
	}

	static void mesh_debug_usage(List<RenderingServerTypes::MeshInfo>* r_info) {}

	/* MESH INSTANCE API */

	static RID mesh_instance_create(RID p_base) { return RID(); }
	static void mesh_instance_free(RID p_rid) {}
	static void mesh_instance_set_skeleton(RID p_mesh_instance, RID p_skeleton) {}
	static void mesh_instance_set_blend_shape_weight(
		RID p_mesh_instance, int p_shape, float p_weight)
	{
	}
	static void mesh_instance_check_for_update(RID p_mesh_instance) {}
	static void mesh_instance_set_canvas_item_transform(
		RID p_mesh_instance, const Transform2D& p_transform)
	{
	}
	static void update_mesh_instances() {}

	/* MULTIMESH API */
	static _FORCE_INLINE_ void multimesh_free(RID p_rid) { _multimesh_free(p_rid); }
	static bool owns_multimesh(RID p_rid) { return data && data->multimesh_owner.owns(p_rid); }

	static RID _multimesh_allocate() { return _get_data()->multimesh_owner.allocate_rid(); }
	static void _multimesh_initialize(RID p_rid)
	{
		_get_data()->multimesh_owner.initialize_rid(p_rid, PackedFloat32Array());
	}
	static void _multimesh_free(RID p_rid)
	{
		if (!data) {
			return;
		}
		data->multimesh_owner.free(p_rid);
	}

	static void _multimesh_allocate_data(RID p_multimesh, int p_instances,
		RSE::MultimeshTransformFormat p_transform_format, bool p_use_colors = false,
		bool p_use_custom_data = false, bool p_use_indirect = false)
	{
	}
	static int _multimesh_get_instance_count(RID p_multimesh) { return 0; }

	static void _multimesh_set_mesh(RID p_multimesh, RID p_mesh) {}
	static void _multimesh_instance_set_transform(
		RID p_multimesh, int p_index, const Transform3D& p_transform)
	{
	}
	static void _multimesh_instance_set_transform_2d(
		RID p_multimesh, int p_index, const Transform2D& p_transform)
	{
	}
	static void _multimesh_instance_set_color(RID p_multimesh, int p_index, const Color& p_color) {}
	static void _multimesh_instance_set_custom_data(
		RID p_multimesh, int p_index, const Color& p_color)
	{
	}

	static void _multimesh_set_custom_aabb(RID p_multimesh, const AABB& p_aabb) {}
	static AABB _multimesh_get_custom_aabb(RID p_multimesh) { return AABB(); }
	static RID _multimesh_get_mesh(RID p_multimesh) { return RID(); }

	static Transform3D _multimesh_instance_get_transform(RID p_multimesh, int p_index)
	{
		return Transform3D();
	}
	static Transform2D _multimesh_instance_get_transform_2d(RID p_multimesh, int p_index)
	{
		return Transform2D();
	}
	static Color _multimesh_instance_get_color(RID p_multimesh, int p_index) { return Color(); }
	static Color _multimesh_instance_get_custom_data(RID p_multimesh, int p_index)
	{
		return Color();
	}

	static void _multimesh_set_buffer(RID p_multimesh, const Vector<float>& p_buffer) {}
	static RID _multimesh_get_command_buffer_rd_rid(RID p_multimesh) { return RID(); }
	static RID _multimesh_get_buffer_rd_rid(RID p_multimesh) { return RID(); }
	static Vector<float> _multimesh_get_buffer(RID p_multimesh) { return Vector<float>(); }

	static void _multimesh_set_visible_instances(RID p_multimesh, int p_visible) {}
	static int _multimesh_get_visible_instances(RID p_multimesh) { return 0; }

	static AABB _multimesh_get_aabb(RID p_multimesh) { return AABB(); }

	static RendererMeshStorage::MultiMeshInterpolator* _multimesh_get_interpolator(RID p_multimesh)
	{
		return nullptr;
	}

	/* SKELETON API */

	static RID skeleton_allocate() { return RID(); }
	static void skeleton_initialize(RID p_rid) {}
	static void skeleton_free(RID p_rid) {}

	static void skeleton_allocate_data(RID p_skeleton, int p_bones, bool p_2d_skeleton = false) {}
	static void skeleton_set_base_transform_2d(
		RID p_skeleton, const Transform2D& p_base_transform)
	{
	}
	static int skeleton_get_bone_count(RID p_skeleton) { return 0; }
	static void skeleton_bone_set_transform(
		RID p_skeleton, int p_bone, const Transform3D& p_transform)
	{
	}
	static Transform3D skeleton_bone_get_transform(RID p_skeleton, int p_bone)
	{
		return Transform3D();
	}
	static void skeleton_bone_set_transform_2d(
		RID p_skeleton, int p_bone, const Transform2D& p_transform)
	{
	}
	static Transform2D skeleton_bone_get_transform_2d(RID p_skeleton, int p_bone)
	{
		return Transform2D();
	}

	static void skeleton_update_dependency(RID p_base, DependencyTracker* p_instance) {}

	/* PARTICLES */

	static bool owns_particles(RID p_rid) { return false; }

	static RID particles_allocate() { return RID(); }

	static void particles_initialize(RID p_rid) {}

	static void particles_free(RID p_rid) {}

	static void particles_set_mode(RID p_particles, RSE::ParticlesMode p_mode) {}

	static void particles_emit(RID p_particles, const Transform3D& p_transform,
		const Vector3& p_velocity, const Color& p_color, const Color& p_custom,
		uint32_t p_emit_flags)
	{
	}

	static void particles_set_emitting(RID p_particles, bool p_emitting) {}

	static void particles_set_amount(RID p_particles, int p_amount) {}

	static void particles_set_amount_ratio(RID p_particles, float p_amount_ratio) {}

	static void particles_set_lifetime(RID p_particles, double p_lifetime) {}

	static void particles_set_one_shot(RID p_particles, bool p_one_shot) {}

	static void particles_set_pre_process_time(RID p_particles, double p_time) {}

	static void particles_request_process_time(
		RID p_particles, real_t p_request_process_time, real_t p_particles_request_process_time)
	{
	}

	static void particles_set_explosiveness_ratio(RID p_particles, real_t p_ratio) {}

	static void particles_set_randomness_ratio(RID p_particles, real_t p_ratio) {}

	static void particles_set_seed(RID p_particles, uint32_t p_seed) {}

	static void particles_set_custom_aabb(RID p_particles, const AABB& p_aabb) {}

	static void particles_set_speed_scale(RID p_particles, double p_scale) {}

	static void particles_set_use_local_coordinates(RID p_particles, bool p_enable) {}

	static void particles_set_process_material(RID p_particles, RID p_material) {}

	static RID particles_get_process_material(RID p_particles) { return RID(); }

	static void particles_set_fixed_fps(RID p_particles, int p_fps) {}

	static void particles_set_interpolate(RID p_particles, bool p_enable) {}

	static void particles_set_fractional_delta(RID p_particles, bool p_enable) {}

	static void particles_set_subemitter(RID p_particles, RID p_subemitter_particles) {}

	static void particles_set_view_axis(
		RID p_particles, const Vector3& p_axis, const Vector3& p_up_axis)
	{
	}

	static void particles_set_collision_base_size(RID p_particles, real_t p_size) {}

	static void particles_set_transform_align(
		RID p_particles, RSE::ParticlesTransformAlign p_transform_align)
	{
	}

	static void particles_set_transform_align_channel_filter(
		RID p_particles, RSE::ParticlesTransformAlignCustomSrc p_transform_align_channel_filter)
	{
	}

	static void particles_set_transform_align_axis(
		RID p_particles, RSE::ParticlesTransformAlignAxis p_rotation_axis)
	{
	}

	static void particles_set_trails(RID p_particles, bool p_enable, double p_length) {}

	static void particles_set_trail_bind_poses(
		RID p_particles, const Vector<Transform3D>& p_bind_poses)
	{
	}

	static void particles_restart(RID p_particles) {}

	static void particles_set_draw_order(RID p_particles, RSE::ParticlesDrawOrder p_order) {}

	static void particles_set_draw_passes(RID p_particles, int p_count) {}

	static void particles_set_draw_pass_mesh(RID p_particles, int p_pass, RID p_mesh) {}

	static void particles_request_process(RID p_particles) {}

	static AABB particles_get_current_aabb(RID p_particles) { return AABB(); }

	static AABB particles_get_aabb(RID p_particles) { return AABB(); }

	static void particles_set_emission_transform(RID p_particles, const Transform3D& p_transform) {}

	static void particles_set_emitter_velocity(RID p_particles, const Vector3& p_velocity) {}

	static void particles_set_interp_to_end(RID p_particles, float p_interp) {}

	static bool particles_get_emitting(RID p_particles) { return false; }

	static int particles_get_draw_passes(RID p_particles) { return 0; }

	static RID particles_get_draw_pass_mesh(RID p_particles, int p_pass) { return RID(); }

	static void particles_add_collision(RID p_particles, RID p_instance) {}

	static void particles_remove_collision(RID p_particles, RID p_instance) {}

	static void update_particles() {}

	/* PARTICLES COLLISION */

	static bool owns_particles_collision(RID p_rid) { return false; }

	static RID particles_collision_allocate() { return RID(); }

	static void particles_collision_initialize(RID p_rid) {}

	static void particles_collision_free(RID p_rid) {}

	static void particles_collision_set_collision_type(
		RID p_particles_collision, RSE::ParticlesCollisionType p_type)
	{
	}

	static void particles_collision_set_cull_mask(RID p_particles_collision, uint32_t p_cull_mask)
	{
	}

	static void particles_collision_set_sphere_radius(RID p_particles_collision, real_t p_radius) {}

	static void particles_collision_set_box_extents(
		RID p_particles_collision, const Vector3& p_extents)
	{
	}

	static void particles_collision_set_attractor_strength(
		RID p_particles_collision, real_t p_strength)
	{
	}

	static void particles_collision_set_attractor_directionality(
		RID p_particles_collision, real_t p_directionality)
	{
	}

	static void particles_collision_set_attractor_attenuation(
		RID p_particles_collision, real_t p_curve)
	{
	}

	static void particles_collision_set_field_texture(RID p_particles_collision, RID p_texture) {}

	static void particles_collision_height_field_update(RID p_particles_collision) {}

	static void particles_collision_set_height_field_resolution(
		RID p_particles_collision, RSE::ParticlesCollisionHeightfieldResolution p_resolution)
	{
	}

	static AABB particles_collision_get_aabb(RID p_particles_collision) { return AABB(); }

	static bool particles_collision_is_heightfield(RID p_particles_collision) { return false; }

	static uint32_t particles_collision_get_height_field_mask(RID p_particles_collision)
	{
		return 0;
	}

	static void particles_collision_set_height_field_mask(
		RID p_particles_collision, uint32_t p_heightfield_mask)
	{
	}

	static uint32_t particles_collision_get_cull_mask(RID p_particles_collision) { return 0; }

	static bool owns_particles_collision_instance(RID p_rid) { return false; }

	static RID particles_collision_instance_create(RID p_collision) { return RID(); }

	static void particles_collision_instance_free(RID p_rid) {}

	static void particles_collision_instance_set_transform(
		RID p_collision_instance, const Transform3D& p_transform)
	{
	}

	static void particles_collision_instance_set_active(RID p_collision_instance, bool p_active) {}

	static bool particles_is_inactive(RID p_particles) { return false; }

	static bool owns_texture(RID p_rid) { return data && data->texture_owner.owns(p_rid); }
	static bool owns_render_target(RID p_rid)
	{
		return data && data->render_target_owner.owns(p_rid);
	}
	static bool owns_canvas_texture(RID p_rid)
	{
		return data && data->canvas_texture_owner.owns(p_rid);
	}

	/* CANVAS TEXTURE API */

	static RID canvas_texture_allocate() { return _get_data()->canvas_texture_owner.allocate_rid(); }

	static void canvas_texture_initialize(RID p_rid)
	{
		_get_data()->canvas_texture_owner.initialize_rid(p_rid, make_dummy_canvas_texture());
	}

	static void canvas_texture_free(RID p_rid)
	{
		if (!data) {
			return;
		}
		data->canvas_texture_owner.free(p_rid);
	}

	static void canvas_texture_set_channel(
		RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture)
	{
		DummyCanvasTexture* ct = _get_data()->canvas_texture_owner.get_or_null(p_canvas_texture);
		ERR_FAIL_NULL(ct);
		switch (p_channel) {
		case RSE::CANVAS_TEXTURE_CHANNEL_DIFFUSE:
			std::get<0>(*ct) = p_texture;
			break;
		case RSE::CANVAS_TEXTURE_CHANNEL_NORMAL:
			std::get<1>(*ct) = p_texture;
			break;
		case RSE::CANVAS_TEXTURE_CHANNEL_SPECULAR:
			std::get<2>(*ct) = p_texture;
			break;
		}
	}

	static void canvas_texture_set_shading_filter(
		RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter)
	{
		DummyCanvasTexture* ct = _get_data()->canvas_texture_owner.get_or_null(p_canvas_texture);
		ERR_FAIL_NULL(ct);
		std::get<5>(*ct) = p_filter;
	}

	static void canvas_texture_set_shading_parameters(
		RID p_canvas_texture, const Color& p_base_color, float p_shininess)
	{
		DummyCanvasTexture* ct = _get_data()->canvas_texture_owner.get_or_null(p_canvas_texture);
		ERR_FAIL_NULL(ct);
		std::get<3>(*ct) = p_base_color;
		std::get<4>(*ct) = p_shininess;
	}

	static void canvas_texture_set_texture_filter(
		RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter)
	{
		DummyCanvasTexture* ct = _get_data()->canvas_texture_owner.get_or_null(p_canvas_texture);
		ERR_FAIL_NULL(ct);
		std::get<5>(*ct) = p_filter;
	}

	static void canvas_texture_set_texture_repeat(
		RID p_canvas_texture, RSE::CanvasItemTextureRepeat p_repeat)
	{
		DummyCanvasTexture* ct = _get_data()->canvas_texture_owner.get_or_null(p_canvas_texture);
		ERR_FAIL_NULL(ct);
		std::get<6>(*ct) = p_repeat;
	}

	/* TEXTURE 2D / GENERAL API */

	static RID texture_allocate() { return _get_data()->texture_owner.allocate_rid(); }

	static void texture_initialize(RID p_rid)
	{
		_get_data()->texture_owner.initialize_rid(p_rid, make_dummy_texture());
	}

	static void texture_free(RID p_rid)
	{
		if (!data) {
			return;
		}
		data->texture_owner.free(p_rid);
	}

	static RID texture_2d_create(const Ref<Image>& p_image)
	{
		RID rid = _get_data()->texture_owner.allocate_rid();
		texture_2d_initialize(rid, p_image);
		return rid;
	}

	static void texture_2d_initialize(RID p_texture, const Ref<Image>& p_image)
	{
		DummyTexture t = make_dummy_texture();
		if (p_image.is_valid()) {
			std::get<6>(t) = p_image;
			std::get<1>(t) = p_image->get_width();
			std::get<2>(t) = p_image->get_height();
			std::get<5>(t) = p_image->get_format();
		}
		_get_data()->texture_owner.initialize_rid(p_texture, t);
	}

	static void texture_2d_update(RID p_texture, const Ref<Image>& p_image, int p_layer)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		std::get<6>(*t) = p_image;
	}

	static Ref<Image> texture_2d_get(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, Ref<Image>());
		return std::get<6>(*t);
	}

	static Ref<Image> texture_2d_layer_get(RID p_texture, int p_layer)
	{
		return texture_2d_get(p_texture);
	}

	static void texture_2d_placeholder_initialize(RID p_texture) { texture_initialize(p_texture); }

	static void texture_2d_layered_initialize(
		RID p_texture, const Vector<Ref<Image>>& p_layers, RSE::TextureLayeredType p_layered_type)
	{
		DummyTexture t = make_dummy_texture();
		std::get<4>(t) = p_layers.size();
		if (!p_layers.is_empty() && p_layers[0].is_valid()) {
			std::get<6>(t) = p_layers[0];
			std::get<1>(t) = p_layers[0]->get_width();
			std::get<2>(t) = p_layers[0]->get_height();
			std::get<5>(t) = p_layers[0]->get_format();
		}
		_get_data()->texture_owner.initialize_rid(p_texture, t);
	}

	static void texture_2d_layered_placeholder_initialize(
		RID p_texture, RSE::TextureLayeredType p_layered_type)
	{
		texture_initialize(p_texture);
	}

	static void texture_3d_initialize(RID p_texture, Image::Format p_format, int p_width,
		int p_height, int p_depth, bool p_mipmaps, const Vector<Ref<Image>>& p_data)
	{
		DummyTexture t = make_dummy_texture();
		std::get<1>(t) = p_width;
		std::get<2>(t) = p_height;
		std::get<3>(t) = p_depth;
		std::get<5>(t) = p_format;
		_get_data()->texture_owner.initialize_rid(p_texture, t);
	}

	static void texture_3d_update(RID p_texture, const Vector<Ref<Image>>& p_data) {}

	static Vector<Ref<Image>> texture_3d_get(RID p_texture) { return Vector<Ref<Image>>(); }

	static void texture_3d_placeholder_initialize(RID p_texture) { texture_initialize(p_texture); }

	static void texture_proxy_initialize(RID p_texture, RID p_base)
	{
		texture_initialize(p_texture);
	}

	static void texture_proxy_update(RID p_proxy, RID p_base) {}

	static void texture_drawable_initialize(RID p_texture, int p_width, int p_height,
		RSE::TextureDrawableFormat p_format, const Color& p_color, bool p_has_mipmaps)
	{
		DummyTexture t = make_dummy_texture();
		std::get<1>(t) = p_width;
		std::get<2>(t) = p_height;
		_get_data()->texture_owner.initialize_rid(p_texture, t);
	}

	static void texture_drawable_generate_mipmaps(RID p_texture) {}

	static RID texture_drawable_get_default_material() { return RID(); }

	static void texture_external_initialize(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer)
	{
		DummyTexture t = make_dummy_texture();
		std::get<1>(t) = p_width;
		std::get<2>(t) = p_height;
		_get_data()->texture_owner.initialize_rid(p_texture, t);
	}

	static void texture_external_update(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer)
	{
	}

	static uint64_t texture_get_native_handle(RID p_texture, bool p_srgb) { return 0; }

	static void texture_set_format(RID p_texture, Image::Format p_format)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		std::get<5>(*t) = p_format;
	}

	static Image::Format texture_get_format(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, Image::FORMAT_L8);
		return std::get<5>(*t);
	}

	static void texture_set_width(RID p_texture, int p_width)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		std::get<1>(*t) = p_width;
	}

	static int texture_get_width(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, 0);
		return std::get<1>(*t);
	}

	static void texture_set_height(RID p_texture, int p_height)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		std::get<2>(*t) = p_height;
	}

	static int texture_get_height(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, 0);
		return std::get<2>(*t);
	}

	static void texture_set_depth(RID p_texture, int p_depth)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		std::get<3>(*t) = p_depth;
	}

	static int texture_get_depth(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, 0);
		return std::get<3>(*t);
	}

	static void texture_set_layers(RID p_texture, int p_layers)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		std::get<4>(*t) = p_layers;
	}

	static int texture_get_layers(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, 0);
		return std::get<4>(*t);
	}

	static void texture_set_path(RID p_texture, const String& p_path)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL(t);
		std::get<0>(*t) = p_path;
	}

	static String texture_get_path(RID p_texture)
	{
		DummyTexture* t = _get_data()->texture_owner.get_or_null(p_texture);
		ERR_FAIL_NULL_V(t, String());
		return std::get<0>(*t);
	}

	static void texture_set_size_override(RID p_texture, int p_width, int p_height) {}

	static void texture_replace(RID p_texture, RID p_by_texture) {}

	static void texture_set_force_redraw_if_visible(RID p_texture, bool p_enable) {}

	static Size2 texture_size_with_proxy(RID p_proxy)
	{
		return Size2(texture_get_width(p_proxy), texture_get_height(p_proxy));
	}

	/* DECAL API */

	static RID decal_allocate() { return RID(); }
	static void decal_initialize(RID p_rid) {}
	static void decal_free(RID p_rid) {}
	static void decal_set_size(RID p_decal, const Vector3& p_size) {}
	static void decal_set_texture(RID p_decal, RSE::DecalTexture p_type, RID p_texture) {}
	static void decal_set_emission_energy(RID p_decal, float p_energy) {}
	static void decal_set_albedo_mix(RID p_decal, float p_mix) {}
	static void decal_set_modulate(RID p_decal, const Color& p_modulate) {}
	static void decal_set_cull_mask(RID p_decal, uint32_t p_layers) {}
	static void decal_set_distance_fade(RID p_decal, bool p_enabled, float p_begin, float p_length)
	{
	}
	static void decal_set_fade(RID p_decal, float p_above, float p_below) {}
	static void decal_set_normal_fade(RID p_decal, float p_fade) {}
	static AABB decal_get_aabb(RID p_decal) { return AABB(); }
	static uint32_t decal_get_cull_mask(RID p_decal) { return 0; }

	static RID decal_instance_create(RID p_decal) { return RID(); }
	static void decal_instance_free(RID p_decal_instance) {}
	static void decal_instance_set_transform(RID p_decal_instance, const Transform3D& p_transform)
	{
	}
	static void decal_instance_set_sorting_offset(RID p_decal_instance, float p_sorting_offset) {}

	/* RENDER TARGET API */

	static RID render_target_create()
	{
		Data* d = _get_data();
		RID rid = d->render_target_owner.allocate_rid();
		DummyRenderTarget rt = make_dummy_render_target();
		std::get<2>(rt) = texture_allocate();
		texture_initialize(std::get<2>(rt));
		d->render_target_owner.initialize_rid(rid, rt);
		return rid;
	}

	static void render_target_free(RID p_render_target)
	{
		if (!data) {
			return;
		}
		DummyRenderTarget* rt = data->render_target_owner.get_or_null(p_render_target);
		if (rt) {
			if (std::get<2>(*rt).is_valid()) {
				texture_free(std::get<2>(*rt));
			}
			data->render_target_owner.free(p_render_target);
		}
	}

	static void render_target_set_position(RID p_render_target, int p_x, int p_y)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		std::get<0>(*rt) = Point2i(p_x, p_y);
	}

	static Point2i render_target_get_position(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, Point2i());
		return std::get<0>(*rt);
	}

	static void render_target_set_size(
		RID p_render_target, int p_width, int p_height, uint32_t p_view_count)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		std::get<1>(*rt) = Size2i(p_width, p_height);
	}

	static Size2i render_target_get_size(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, Size2i());
		return std::get<1>(*rt);
	}

	static void render_target_set_transparent(RID p_render_target, bool p_is_transparent)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		std::get<4>(*rt) = p_is_transparent;
	}

	static bool render_target_is_transparent(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, false);
		return std::get<4>(*rt);
	}

	static void render_target_set_direct_to_screen(RID p_render_target, bool p_direct_to_screen)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		std::get<3>(*rt) = p_direct_to_screen;
	}

	static bool render_target_is_direct_to_screen(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, false);
		return std::get<3>(*rt);
	}

	static RID render_target_get_texture(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, RID());
		return std::get<2>(*rt);
	}

	static void render_target_set_msaa(RID p_render_target, RSE::ViewportMSAA p_msaa)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		std::get<8>(*rt) = p_msaa;
	}

	static RSE::ViewportMSAA render_target_get_msaa(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, RSE::VIEWPORT_MSAA_DISABLED);
		return std::get<8>(*rt);
	}

	static bool render_target_get_msaa_needs_resolve(RID p_render_target) { return false; }

	static void render_target_do_msaa_resolve(RID p_render_target) {}

	static void render_target_set_use_hdr(RID p_render_target, bool p_use_hdr)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		std::get<9>(*rt) = p_use_hdr;
	}

	static bool render_target_is_using_hdr(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, false);
		return std::get<9>(*rt);
	}

	static void render_target_set_use_debanding(RID p_render_target, bool p_use_debanding) {}

	static void render_target_set_vrs_mode(RID p_render_target, RSE::ViewportVRSMode p_mode) {}

	static void render_target_set_vrs_update_mode(
		RID p_render_target, RSE::ViewportVRSUpdateMode p_mode)
	{
	}

	static void render_target_set_vrs_texture(RID p_render_target, RID p_texture) {}

	static void render_target_request_clear(RID p_render_target, const Color& p_clear_color)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		std::get<6>(*rt) = true;
		std::get<7>(*rt) = p_clear_color;
	}

	static bool render_target_is_clear_requested(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, false);
		return std::get<6>(*rt);
	}

	static Color render_target_get_clear_request_color(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, Color());
		return std::get<7>(*rt);
	}

	static void render_target_do_clear_request(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		std::get<6>(*rt) = false;
	}

	static void render_target_set_sdf_size_and_scale(
		RID p_render_target, RSE::ViewportSDFOversize p_size, RSE::ViewportSDFScale p_scale)
	{
	}

	static Rect2i render_target_get_sdf_rect(RID p_render_target) { return Rect2i(); }

	static void render_target_mark_sdf_enabled(RID p_render_target, bool p_enabled) {}

	static void render_target_set_override(RID p_render_target, RID p_color_texture,
		RID p_depth_texture, RID p_velocity, RID p_velocity_depth)
	{
	}

	static RID render_target_get_override_color(RID p_render_target) { return RID(); }
	static RID render_target_get_override_depth(RID p_render_target) { return RID(); }
	static RID render_target_get_override_velocity(RID p_render_target) { return RID(); }
	static RID render_target_get_override_velocity_depth(RID p_render_target) { return RID(); }

	static void render_target_set_render_region(RID p_render_target, const Rect2i& p_render_region)
	{
	}

	static Rect2i render_target_get_render_region(RID p_render_target) { return Rect2i(); }

	static void render_target_set_velocity_target_size(
		RID p_render_target, const Size2i& p_target_size)
	{
	}

	static Size2i render_target_get_velocity_target_size(RID p_render_target) { return Size2i(); }

	static bool render_target_was_used(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL_V(rt, false);
		return std::get<5>(*rt);
	}

	static void render_target_set_as_unused(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		std::get<5>(*rt) = false;
	}

	static void render_target_set_as_current(RID p_render_target)
	{
		DummyRenderTarget* rt = _get_data()->render_target_owner.get_or_null(p_render_target);
		ERR_FAIL_NULL(rt);
		std::get<5>(*rt) = true;
	}

	static void set_default_clear_color(const Color& p_color)
	{
		_get_data()->default_clear_color = p_color;
	}

	static Color get_default_clear_color() { return _get_data()->default_clear_color; }

	static RSE::InstanceType get_base_type(RID p_rid);

	static void base_update_dependency(RID p_base, DependencyTracker* p_instance);

	static RID visibility_notifier_allocate() { return RID(); }
	static void visibility_notifier_initialize(RID p_notifier) {}
	static void visibility_notifier_free(RID p_notifier) {}
	static void visibility_notifier_set_aabb(RID p_notifier, const AABB& p_aabb) {}
	static AABB visibility_notifier_get_aabb(RID p_notifier) { return AABB(); }
	static void visibility_notifier_call(RID p_notifier, bool p_enter, bool p_deferred) {}

	static void capture_timestamps_begin() {}
	static void capture_timestamp(const String& p_name) {}
	static uint32_t get_captured_timestamps_count() { return 0; }
	static uint64_t get_captured_timestamps_frame() { return 0; }
	static uint64_t get_captured_timestamp_gpu_time(uint32_t p_index) { return 0; }
	static uint64_t get_captured_timestamp_cpu_time(uint32_t p_index) { return 0; }
	static String get_captured_timestamp_name(uint32_t p_index) { return String(); }

	static void update_dirty_resources() {}
	static void set_debug_generate_wireframes(bool p_generate) {}

	static bool has_os_feature(const String& p_feature)
	{
		return p_feature == "rgtc" || p_feature == "bptc" || p_feature == "s3tc" ||
			   p_feature == "etc2";
	}

	static void update_memory_info() {}

	static uint64_t get_rendering_info(RSE::RenderingInfo p_info) { return 0; }

	static String get_video_adapter_name() { return String(); }
	static String get_video_adapter_vendor() { return String(); }
	static RenderingDeviceEnums::DeviceType get_video_adapter_type()
	{
		return RenderingDeviceEnums::DeviceType::DEVICE_TYPE_OTHER;
	}
	static String get_video_adapter_api_version() { return String(); }

	static Size2i get_maximum_viewport_size() { return Size2i(); }

	static uint32_t get_maximum_shader_varyings() { return 31; }

	static uint64_t get_maximum_uniform_buffer_size() { return 65536; }

	static void set_time(double p_time) {}

	static void update() {}

	static PolygonID request_polygon(const Vector<int>& p_indices, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, const Vector<Point2>& p_uvs = Vector<Point2>(),
		const Vector<int>& p_bones = Vector<int>(),
		const Vector<float>& p_weights = Vector<float>(), int p_count = -1)
	{
		return 0;
	}

	static void free_polygon(PolygonID p_polygon) {}

	static void canvas_render_items(RID p_to_render_target, RCR::Item* p_item_list,
		const Color& p_modulate, RendererCanvasRender::Light* p_light_list,
		RendererCanvasRender::Light* p_directional_list, const Transform2D& p_canvas_transform,
		RSE::CanvasItemTextureFilter p_default_filter,
		RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_vertices_to_pixel,
		bool& r_sdf_used, RenderingServerTypes::RenderInfo* r_render_info = nullptr)
	{
	}

	static void set_debug_redraw(bool p_enabled, double p_time, const Color& p_color) {}

	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source) { return 0; }

	static RID light_create() { return RID(); }

	static void light_set_texture(RID p_rid, RID p_texture) {}

	static void light_set_use_shadow(RID p_rid, bool p_enable) {}

	static void light_update_shadow(RID p_rid, int p_shadow_index, const Transform2D& p_light_xform,
		int p_light_mask, float p_near, float p_far,
		RendererCanvasRender::LightOccluderInstance* p_occluders, const Rect2& p_light_rect)
	{
	}

	static void light_update_directional_shadow(RID p_rid, int p_shadow_index,
		const Transform2D& p_light_xform, int p_light_mask, float p_cull_distance,
		const Rect2& p_clip_rect, RendererCanvasRender::LightOccluderInstance* p_occluders)
	{
	}

	static void render_sdf(
		RID p_render_target, RendererCanvasRender::LightOccluderInstance* p_occluders)
	{
	}

	static RID occluder_polygon_create() { return RID(); }

	static void occluder_polygon_set_shape(
		RID p_occluder, const Vector<Vector2>& p_points, bool p_closed)
	{
	}

	static void occluder_polygon_set_cull_mode(
		RID p_occluder, RSE::CanvasOccluderPolygonCullMode p_mode)
	{
	}

	static void set_shadow_texture_size(int p_size) {}

	static void bind_mesh_storage()
	{
		RendererMeshStorage::mesh_allocate = &RasterizerDummy::mesh_allocate;
		RendererMeshStorage::mesh_initialize = &RasterizerDummy::mesh_initialize;
		RendererMeshStorage::mesh_free = &RasterizerDummy::mesh_free;
		RendererMeshStorage::mesh_set_blend_shape_count =
			&RasterizerDummy::mesh_set_blend_shape_count;
		RendererMeshStorage::mesh_needs_instance = &RasterizerDummy::mesh_needs_instance;
		RendererMeshStorage::mesh_add_surface = &RasterizerDummy::mesh_add_surface;
		RendererMeshStorage::mesh_get_blend_shape_count =
			&RasterizerDummy::mesh_get_blend_shape_count;
		RendererMeshStorage::mesh_set_blend_shape_mode =
			&RasterizerDummy::mesh_set_blend_shape_mode;
		RendererMeshStorage::mesh_get_blend_shape_mode =
			&RasterizerDummy::mesh_get_blend_shape_mode;
		RendererMeshStorage::mesh_surface_update_vertex_region =
			&RasterizerDummy::mesh_surface_update_vertex_region;
		RendererMeshStorage::mesh_surface_update_attribute_region =
			&RasterizerDummy::mesh_surface_update_attribute_region;
		RendererMeshStorage::mesh_surface_update_skin_region =
			&RasterizerDummy::mesh_surface_update_skin_region;
		RendererMeshStorage::mesh_surface_update_index_region =
			&RasterizerDummy::mesh_surface_update_index_region;
		RendererMeshStorage::mesh_surface_set_material =
			&RasterizerDummy::mesh_surface_set_material;
		RendererMeshStorage::mesh_surface_get_material =
			&RasterizerDummy::mesh_surface_get_material;
		RendererMeshStorage::mesh_get_surface = &RasterizerDummy::mesh_get_surface;
		RendererMeshStorage::mesh_surface_get_vertex_buffer_rd_rid =
			&RasterizerDummy::mesh_surface_get_vertex_buffer_rd_rid;
		RendererMeshStorage::mesh_surface_get_attribute_buffer_rd_rid =
			&RasterizerDummy::mesh_surface_get_attribute_buffer_rd_rid;
		RendererMeshStorage::mesh_surface_get_skin_buffer_rd_rid =
			&RasterizerDummy::mesh_surface_get_skin_buffer_rd_rid;
		RendererMeshStorage::mesh_surface_get_index_buffer_rd_rid =
			&RasterizerDummy::mesh_surface_get_index_buffer_rd_rid;
		RendererMeshStorage::mesh_get_surface_count =
			&RasterizerDummy::mesh_get_surface_count;
		RendererMeshStorage::mesh_set_custom_aabb =
			&RasterizerDummy::mesh_set_custom_aabb;
		RendererMeshStorage::mesh_get_custom_aabb =
			&RasterizerDummy::mesh_get_custom_aabb;
		RendererMeshStorage::mesh_get_aabb = &RasterizerDummy::mesh_get_aabb;
		RendererMeshStorage::mesh_set_path = &RasterizerDummy::mesh_set_path;
		RendererMeshStorage::mesh_get_path = &RasterizerDummy::mesh_get_path;
		RendererMeshStorage::mesh_set_shadow_mesh =
			&RasterizerDummy::mesh_set_shadow_mesh;
		RendererMeshStorage::mesh_clear = &RasterizerDummy::mesh_clear;
		RendererMeshStorage::mesh_surface_remove = &RasterizerDummy::mesh_surface_remove;
		RendererMeshStorage::mesh_debug_usage = &RasterizerDummy::mesh_debug_usage;

		RendererMeshStorage::mesh_instance_create =
			&RasterizerDummy::mesh_instance_create;
		RendererMeshStorage::mesh_instance_free = &RasterizerDummy::mesh_instance_free;
		RendererMeshStorage::mesh_instance_set_skeleton =
			&RasterizerDummy::mesh_instance_set_skeleton;
		RendererMeshStorage::mesh_instance_set_blend_shape_weight =
			&RasterizerDummy::mesh_instance_set_blend_shape_weight;
		RendererMeshStorage::mesh_instance_check_for_update =
			&RasterizerDummy::mesh_instance_check_for_update;
		RendererMeshStorage::mesh_instance_set_canvas_item_transform =
			&RasterizerDummy::mesh_instance_set_canvas_item_transform;
		RendererMeshStorage::update_mesh_instances =
			&RasterizerDummy::update_mesh_instances;

		RendererMeshStorage::_multimesh_allocate = &RasterizerDummy::_multimesh_allocate;
		RendererMeshStorage::_multimesh_initialize =
			&RasterizerDummy::_multimesh_initialize;
		RendererMeshStorage::_multimesh_free = &RasterizerDummy::_multimesh_free;
		RendererMeshStorage::_multimesh_allocate_data =
			&RasterizerDummy::_multimesh_allocate_data;
		RendererMeshStorage::_multimesh_get_instance_count =
			&RasterizerDummy::_multimesh_get_instance_count;
		RendererMeshStorage::_multimesh_set_mesh = &RasterizerDummy::_multimesh_set_mesh;
		RendererMeshStorage::_multimesh_instance_set_transform =
			&RasterizerDummy::_multimesh_instance_set_transform;
		RendererMeshStorage::_multimesh_instance_set_transform_2d =
			&RasterizerDummy::_multimesh_instance_set_transform_2d;
		RendererMeshStorage::_multimesh_instance_set_color =
			&RasterizerDummy::_multimesh_instance_set_color;
		RendererMeshStorage::_multimesh_instance_set_custom_data =
			&RasterizerDummy::_multimesh_instance_set_custom_data;
		RendererMeshStorage::_multimesh_set_custom_aabb =
			&RasterizerDummy::_multimesh_set_custom_aabb;
		RendererMeshStorage::_multimesh_get_custom_aabb =
			&RasterizerDummy::_multimesh_get_custom_aabb;
		RendererMeshStorage::_multimesh_get_mesh = &RasterizerDummy::_multimesh_get_mesh;
		RendererMeshStorage::_multimesh_instance_get_transform =
			&RasterizerDummy::_multimesh_instance_get_transform;
		RendererMeshStorage::_multimesh_instance_get_transform_2d =
			&RasterizerDummy::_multimesh_instance_get_transform_2d;
		RendererMeshStorage::_multimesh_instance_get_color =
			&RasterizerDummy::_multimesh_instance_get_color;
		RendererMeshStorage::_multimesh_instance_get_custom_data =
			&RasterizerDummy::_multimesh_instance_get_custom_data;
		RendererMeshStorage::_multimesh_set_buffer =
			&RasterizerDummy::_multimesh_set_buffer;
		RendererMeshStorage::_multimesh_get_command_buffer_rd_rid =
			&RasterizerDummy::_multimesh_get_command_buffer_rd_rid;
		RendererMeshStorage::_multimesh_get_buffer_rd_rid =
			&RasterizerDummy::_multimesh_get_buffer_rd_rid;
		RendererMeshStorage::_multimesh_get_buffer =
			&RasterizerDummy::_multimesh_get_buffer;
		RendererMeshStorage::_multimesh_set_visible_instances =
			&RasterizerDummy::_multimesh_set_visible_instances;
		RendererMeshStorage::_multimesh_get_visible_instances =
			&RasterizerDummy::_multimesh_get_visible_instances;
		RendererMeshStorage::_multimesh_get_aabb = &RasterizerDummy::_multimesh_get_aabb;
		RendererMeshStorage::_multimesh_get_interpolator =
			&RasterizerDummy::_multimesh_get_interpolator;

		RendererMeshStorage::skeleton_allocate = &RasterizerDummy::skeleton_allocate;
		RendererMeshStorage::skeleton_initialize = &RasterizerDummy::skeleton_initialize;
		RendererMeshStorage::skeleton_free = &RasterizerDummy::skeleton_free;
		RendererMeshStorage::skeleton_allocate_data =
			&RasterizerDummy::skeleton_allocate_data;
		RendererMeshStorage::skeleton_set_base_transform_2d =
			&RasterizerDummy::skeleton_set_base_transform_2d;
		RendererMeshStorage::skeleton_get_bone_count =
			&RasterizerDummy::skeleton_get_bone_count;
		RendererMeshStorage::skeleton_bone_set_transform =
			&RasterizerDummy::skeleton_bone_set_transform;
		RendererMeshStorage::skeleton_bone_get_transform =
			&RasterizerDummy::skeleton_bone_get_transform;
		RendererMeshStorage::skeleton_bone_set_transform_2d =
			&RasterizerDummy::skeleton_bone_set_transform_2d;
		RendererMeshStorage::skeleton_bone_get_transform_2d =
			&RasterizerDummy::skeleton_bone_get_transform_2d;
		RendererMeshStorage::skeleton_update_dependency =
			&RasterizerDummy::skeleton_update_dependency;
	}
	static void bind_texture_storage() { RendererTextureStorage::bind<RasterizerDummy>(); }
	static void bind_material_storage();
	static void bind_canvas();
	static void bind_light_storage() { RendererLightStorage::bind<RasterizerDummy>(); }
	static void bind_particles_storage() { RendererParticlesStorage::bind<RasterizerDummy>(); }
	static void bind_utilities();
	static void bind_gi() { RendererGI::bind<RasterizerDummy>(); }
	static void bind_fog() { RendererFog::bind<RasterizerDummy>(); }

	RasterizerDummy() = delete;
	RasterizerDummy(const RasterizerDummy&) = delete;
	~RasterizerDummy() = delete;
};

class RasterizerSceneDummy final : public RendererSceneRender
{
public:
	PagedAllocator<RenderGeometryInstance> geometry_instance_alloc;

public:
	RenderGeometryInstance* geometry_instance_create(RID p_base) override
	{
		RSE::InstanceType type = RasterizerDummy::get_base_type(p_base);
		ERR_FAIL_COND_V(!((1 << type) & RSE::INSTANCE_GEOMETRY_MASK), nullptr);

		return geometry_instance_alloc.alloc();
	}

	void geometry_instance_free(RenderGeometryInstance* p_geometry_instance) override
	{
		ERR_FAIL_NULL(p_geometry_instance);
		geometry_instance_alloc.free(p_geometry_instance);
	}

	uint32_t geometry_instance_get_pair_mask() override { return 0; }

	virtual uint32_t get_max_lights_total() override { return 0; }

	virtual uint32_t get_max_lights_per_mesh() override { return 0; }

	/* PIPELINES */

	virtual void mesh_generate_pipelines(RID p_mesh, bool p_background_compilation) override {}

	virtual uint32_t get_pipeline_compilations(RSE::PipelineSource p_source) override { return 0; }

	/* SDFGI UPDATE */

	void sdfgi_update(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_environment,
		const Vector3& p_world_position) override
	{
	}

	int sdfgi_get_pending_region_count(
		const Ref<RenderSceneBuffers>& p_render_buffers) const override
	{
		return 0;
	}

	AABB sdfgi_get_pending_region_bounds(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region) const override
	{
		return AABB();
	}

	uint32_t sdfgi_get_pending_region_cascade(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region) const override
	{
		return 0;
	}

	/* SKY API */

	RID sky_allocate() override { return RID(); }

	void sky_initialize(RID p_rid) override {}

	void sky_set_radiance_size(RID p_sky, int p_radiance_size) override {}

	void sky_set_mode(RID p_sky, RSE::SkyMode p_samples) override {}

	void sky_set_material(RID p_sky, RID p_material) override {}

	Ref<Image> sky_bake_panorama(
		RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size) override
	{
		return Ref<Image>();
	}

	/* ENVIRONMENT API */

	void environment_glow_set_use_bicubic_upscale(bool p_enable) override {}

	void environment_set_ssr_half_size(bool p_half_size) override {}

	void environment_set_ssr_roughness_quality(
		RSE::EnvironmentSSRRoughnessQuality p_quality) override
	{
	}

	void environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality, bool p_half_size,
		float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to) override
	{
	}

	void environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality, bool p_half_size,
		float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to) override
	{
	}

	void environment_set_sdfgi_ray_count(RSE::EnvironmentSDFGIRayCount p_ray_count) override {}

	void environment_set_sdfgi_frames_to_converge(
		RSE::EnvironmentSDFGIFramesToConverge p_frames) override
	{
	}

	void environment_set_sdfgi_frames_to_update_light(
		RSE::EnvironmentSDFGIFramesToUpdateLight p_update) override
	{
	}

	void environment_set_volumetric_fog_volume_size(int p_size, int p_depth) override {}

	void environment_set_volumetric_fog_filter_active(bool p_enable) override {}

	Ref<Image> environment_bake_panorama(
		RID p_env, bool p_bake_irradiance, const Size2i& p_size) override
	{
		return Ref<Image>();
	}

	void positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality) override {}

	void directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality) override {}

	RID fog_volume_instance_create(RID p_fog_volume) override { return RID(); }

	void fog_volume_instance_set_transform(
		RID p_fog_volume_instance, const Transform3D& p_transform) override
	{
	}

	void fog_volume_instance_set_active(RID p_fog_volume_instance, bool p_active) override {}

	RID fog_volume_instance_get_volume(RID p_fog_volume_instance) const override { return RID(); }

	Vector3 fog_volume_instance_get_position(RID p_fog_volume_instance) const override
	{
		return Vector3();
	}

	RID voxel_gi_instance_create(RID p_voxel_gi) override { return RID(); }

	void voxel_gi_instance_set_transform_to_data(RID p_probe, const Transform3D& p_xform) override
	{
	}

	bool voxel_gi_needs_update(RID p_probe) const override { return false; }

	void voxel_gi_update(RID p_probe, bool p_update_light_instances,
		const Vector<RID>& p_light_instances,
		const PagedArray<RenderGeometryInstance*>& p_dynamic_objects) override
	{
	}

	void voxel_gi_set_quality(RSE::VoxelGIQuality) override {}

	void render_scene(const Ref<RenderSceneBuffers>& p_render_buffers,
		const CameraData* p_camera_data, const CameraData* p_prev_camera_data,
		const PagedArray<RenderGeometryInstance*>& p_instances, const PagedArray<RID>& p_lights,
		const PagedArray<RID>& p_reflection_probes, const PagedArray<RID>& p_voxel_gi_instances,
		const PagedArray<RID>& p_decals, const PagedArray<RID>& p_lightmaps,
		const PagedArray<RID>& p_fog_volumes, RID p_environment, RID p_camera_attributes,
		RID p_compositor, RID p_shadow_atlas, RID p_occluder_debug_tex, RID p_reflection_atlas,
		RID p_reflection_probe, int p_reflection_probe_pass, float p_screen_mesh_lod_threshold,
		const RenderShadowData* p_render_shadows, int p_render_shadow_count,
		const RenderSDFGIData* p_render_sdfgi_regions, int p_render_sdfgi_region_count,
		float p_window_output_max_value, const RenderSDFGIUpdateData* p_sdfgi_update_data = nullptr,
		RenderingServerTypes::RenderInfo* r_info = nullptr) override
	{
	}

	void render_material(const Transform3D& p_cam_transform, const Projection& p_cam_projection,
		bool p_cam_orthogonal, const PagedArray<RenderGeometryInstance*>& p_instances,
		RID p_framebuffer, const Rect2i& p_region) override
	{
	}

	void render_particle_collider_heightfield(RID p_collider, const Transform3D& p_transform,
		const PagedArray<RenderGeometryInstance*>& p_instances) override
	{
	}

	void set_scene_pass(uint64_t p_pass) override {}

	void set_time(double p_time, double p_step) override {}

	void set_debug_draw_mode(RSE::ViewportDebugDraw p_debug_draw) override {}

	Ref<RenderSceneBuffers> render_buffers_create() override { return Ref<RenderSceneBuffers>(); }

	void gi_set_use_half_resolution(bool p_enable) override {}

	void screen_space_roughness_limiter_set_active(
		bool p_enable, float p_amount, float p_curve) override
	{
	}

	bool screen_space_roughness_limiter_is_active() const { return false; }

	void sub_surface_scattering_set_quality(RSE::SubSurfaceScatteringQuality p_quality) override {}

	void sub_surface_scattering_set_scale(float p_scale, float p_depth_scale) override {}

	bool free(RID p_rid) override;

	void update() override {}

	void sdfgi_set_debug_probe_select(const Vector3& p_position, const Vector3& p_dir) override {}

	virtual void decals_set_filter(RSE::DecalFilter p_filter) override {}

	virtual void light_projectors_set_filter(RSE::LightProjectorFilter p_filter) override {}

	virtual void lightmaps_set_bicubic_filter(bool p_enable) override {}

	virtual void material_set_use_debanding(bool p_enable) override {}

	RasterizerSceneDummy() {}

	~RasterizerSceneDummy() {}
};

using RDummy = RasterizerDummy;

#include "core/io/net_socket.h"

#include "core/io/ip.h"
#define DEFINE_RD_SHADERS_GEN
#include "main/splash.gen.h"
#include "core/io/ip.h"
#include "core/string/ustring.h"
#include "core/io/ip.h"
#include "core/string/ustring.h"
#include "main/splash.gen.h"

template <bool SortByWidth>
struct RendererAtlasSortItemT
{
	RID texture;
	Point2i pos;
	Size2i size;
	Size2i pixel_size;

	bool operator<(const RendererAtlasSortItemT& p_item) const
	{
		if constexpr (SortByWidth) {
			return size.width > p_item.size.width;
		} else {
			return size.height > p_item.size.height;
		}
	}
};

namespace RendererRD
{

using TextureAtlasSortItem = RendererAtlasSortItemT<true>;
using TextureAtlasMipMap = Pair<Pair<RID, RID>, Size2i>;
using TextureAtlasTexture = Pair<Pair<uint32_t, uint32_t>, Rect2>;
using TextureAtlasRD = std::tuple<HashMap<RID, TextureAtlasTexture>, RID, RID, Vector<TextureAtlasMipMap>, int, Size2i, bool>;
inline TextureAtlasRD make_texture_atlas_rd()
{
	return TextureAtlasRD({}, RID(), RID(), {}, 1, Size2i(), false);
}



class TextureStorage final
{
public:
	typedef void (*InvalidationCallback)(bool, void*);
	typedef InvalidationCallback CanvasTextureInvalidationCallback;

	static inline ShaderRD tex_blit_shader{BlitShaderRD()};
	static inline ShaderCompiler tex_blit_shader_compiler;
	static inline RID tex_blit_shader_default_shader;
	static inline RID tex_blit_shader_default_material;
	static inline bool tex_blit_shader_initialized = false;

	enum
	{
		SAMPLERS_BINDING_FIRST_INDEX = 1,
	};

	struct RenderTargetSDFPushConstant
	{
		int32_t size[2];
		int32_t stride = 0;
		int32_t shift = 0;
		int32_t base_size[2];
		float pad[2];
	};

	static inline ShaderRD rt_sdf_shader{CanvasSdfShaderRD()};
	static inline ShaderCompiler rt_sdf_compiler;
	static inline RID rt_sdf_shader_version;
	static inline RID rt_sdf_pipeline;

	enum TextureType
	{
		TYPE_2D,
		TYPE_LAYERED,
		TYPE_3D,
	};

	using CanvasTextureInfo = std::tuple<RID, RID, RID, RID, Size2i, Color, float, bool, bool>;

	enum DefaultRDTexture
	{
		DEFAULT_RD_TEXTURE_WHITE,
		DEFAULT_RD_TEXTURE_BLACK,
		DEFAULT_RD_TEXTURE_TRANSPARENT,
		DEFAULT_RD_TEXTURE_NORMAL,
		DEFAULT_RD_TEXTURE_ANISO,
		DEFAULT_RD_TEXTURE_DEPTH,
		DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE,
		DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK,
		DEFAULT_RD_TEXTURE_2D_ARRAY_TRANSPARENT,
		DEFAULT_RD_TEXTURE_2D_ARRAY_NORMAL,
		DEFAULT_RD_TEXTURE_2D_ARRAY_DEPTH,
		DEFAULT_RD_TEXTURE_3D_WHITE,
		DEFAULT_RD_TEXTURE_3D_BLACK,
		DEFAULT_RD_TEXTURE_3D_TRANSPARENT,
		DEFAULT_RD_TEXTURE_CUBEMAP_WHITE,
		DEFAULT_RD_TEXTURE_CUBEMAP_BLACK,
		DEFAULT_RD_TEXTURE_CUBEMAP_TRANSPARENT,
		DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_WHITE,
		DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_BLACK,
		DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_TRANSPARENT,
		DEFAULT_RD_TEXTURE_MAX,
		DEFAULT_RD_TEXTURE_ROUGHNESS,
		DEFAULT_RD_TEXTURE_METALLIC,
		DEFAULT_RD_TEXTURE_FLOWMAP,
	};

	using CanvasTextureCache = std::array<RID, 3>;

	struct CanvasTexture
	{
		RID self;
		RID diffuse;
		RID normal_map;
		RID specular;
		Color specular_color = Color(1, 1, 1, 1);
		real_t shininess = 1.0;
		RSE::CanvasItemTextureFilter texture_filter = RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT;
		RSE::CanvasItemTextureRepeat texture_repeat = RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT;

		CanvasTextureCache info_cache[2];
		Size2i size_cache = Size2i(1, 1);
		bool use_normal_cache = false;
		bool use_specular_cache = false;

		InvalidationCallback invalidated_callback = nullptr;
		void* invalidated_callback_userdata = nullptr;

		void clear_cache();
		~CanvasTexture();
	};

	struct RenderTarget
	{
		RID self;
		Size2i size;
		Point2i position;
		RID color;
		RID depth;
		RID rd_framebuffer;
		Vector<RID> color_slices;
		RID color_multisample;

		RenderingDeviceCommons::DataFormat color_format =
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_UNORM;
		RenderingDeviceCommons::DataFormat color_format_srgb =
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_SRGB;
		Image::Format image_format = Image::FORMAT_RGBA8;

		RID backbuffer;
		RID backbuffer_mipmap0;
		RID backbuffer_fb;
		Vector<RID> backbuffer_mipmaps;

		RID framebuffer_uniform_set;
		RID backbuffer_uniform_set;

		bool direct_to_screen = false;
		bool is_transparent = false;
		bool was_used = false;
		bool clear_requested = false;
		Color clear_color;
		RSE::ViewportMSAA msaa = RSE::VIEWPORT_MSAA_DISABLED;
		bool msaa_needs_resolve = false;
		bool use_hdr = false;
		bool use_debanding = false;

		Rect2i render_region;

		RID texture;

		RSE::ViewportSDFOversize sdf_oversize = RSE::VIEWPORT_SDF_OVERSIZE_100_PERCENT;
		RSE::ViewportSDFScale sdf_scale = RSE::VIEWPORT_SDF_SCALE_100_PERCENT;
		bool sdf_enabled = false;
		RID sdf_buffer_read;
		RID sdf_buffer_write;
		RID sdf_buffer_write_fb;
		RID sdf_buffer_process[2];
		RID sdf_buffer_process_uniform_sets[2];

		using SliceKey = Pair<RID, uint32_t>;
		RID overridden_color;
		RID overridden_depth;
		RID overridden_velocity;
		RID overridden_velocity_depth;
		HashMap<SliceKey, RID> overridden_cached_slices;

		uint32_t view_count = 1;
		static inline Size2i velocity_target_size;

		RSE::ViewportVRSMode vrs_mode = RSE::VIEWPORT_VRS_DISABLED;
		RSE::ViewportVRSUpdateMode vrs_update_mode = RSE::VIEWPORT_VRS_UPDATE_ONCE;
		RID vrs_texture;
		bool subsampled_enabled = false;
		bool subsampled_allowed = false;

		RID get_framebuffer();
	};

	struct Texture
	{
		HashSet<RID> lightmap_users;
		TextureType type = TYPE_2D;

		RID self;
		Image::Format format = Image::FORMAT_L8;
		Image::Format real_format = Image::FORMAT_L8;
		Image::Format validated_format = Image::FORMAT_L8;
		int width = 0;
		int height = 0;
		int depth = 0;
		int layers = 0;
		int mipmaps = 1;
		int width_2d = 0;
		int height_2d = 0;

		Ref<Image> image;
		Ref<Image> image_cache_2d;
		String path;
		bool is_render_target = false;
		bool is_proxy = false;
		RID proxy_to;
		Vector<RID> proxies;

		CanvasTexture* canvas_texture = nullptr;
		RenderTarget* render_target = nullptr;

		RenderingDeviceCommons::TextureType rd_type = RenderingDeviceCommons::TEXTURE_TYPE_2D;
		RenderingDeviceCommons::DataFormat rd_format =
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_UNORM;
		RenderingDeviceCommons::DataFormat rd_format_srgb =
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_SRGB;
		RD::TextureView rd_view;
		RID rd_texture;
		RID rd_texture_srgb;

		using BufferSlice3D = Pair<Pair<uint32_t, uint32_t>, Size2i>;

		uint32_t buffer_size_3d = 0;
		Vector<BufferSlice3D> buffer_slices_3d;

		RSE::TextureLayeredType layered_type = RSE::TEXTURE_LAYERED_2D_ARRAY;
		RSE::TextureDrawableFormat drawable_type = RSE::TEXTURE_DRAWABLE_FORMAT_RGBA8;

		RenderingServerTypes::TextureDetectCallback detect_3d_callback = nullptr;
		void* detect_3d_callback_ud = nullptr;
		RenderingServerTypes::TextureDetectCallback detect_normal_callback = nullptr;
		void* detect_normal_callback_ud = nullptr;
		RenderingServerTypes::TextureDetectRoughnessCallback detect_roughness_callback = nullptr;
		void* detect_roughness_callback_ud = nullptr;
		bool redraw_if_visible = false;

		void cleanup();
	};

	using Decal = std::tuple<Dependency, Vector3, std::array<RID, RSE::DECAL_TEXTURE_MAX>, float, float, Color, uint32_t, bool, float, float, float, float, float>;
	static inline Decal make_decal()
	{
		return Decal(Dependency(), Vector3(2, 2, 2), {}, 1.0f, 1.0f, Color(1, 1, 1, 1), 0xFFFFFFFF, false, 40.0f, 10.0f, 0.3f, 0.3f, 0.0f);
	}

	using DecalInstance = Pair<Pair<RID, Transform3D>, Pair<float, Pair<uint32_t, uint32_t>>>;


	struct DecalData
	{
		float xform[16];
		float inv_xform[16];
		float normal_xform[12];
		float modulate[4];
		float emission[4];
		float emission_energy;
		float albedo_mix;
		float normal_factor;
		float specular;
		float metallic;
		float roughness;
		float normal_scale;
		uint32_t cull_mask;
		float normal[3];
		float normal_fade;
		float albedo_rect[4];
		float normal_rect[4];
		float orm_rect[4];
		float emission_rect[4];
		uint32_t mask;
		float upper_fade;
		float lower_fade;
	};

	using TextureFromRDFormat = std::tuple<RenderingDeviceCommons::DataFormat, RenderingDeviceCommons::DataFormat, Image::Format, RenderingDeviceCommons::TextureSwizzle, RenderingDeviceCommons::TextureSwizzle, RenderingDeviceCommons::TextureSwizzle, RenderingDeviceCommons::TextureSwizzle>;
	static TextureFromRDFormat make_texture_from_rd_format()
	{
		return TextureFromRDFormat(
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_UNORM,
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_SRGB,
			Image::FORMAT_RGBA8,
			RenderingDeviceCommons::TEXTURE_SWIZZLE_IDENTITY,
			RenderingDeviceCommons::TEXTURE_SWIZZLE_IDENTITY,
			RenderingDeviceCommons::TEXTURE_SWIZZLE_IDENTITY,
			RenderingDeviceCommons::TEXTURE_SWIZZLE_IDENTITY);
	}

	static inline TextureAtlasRD area_light_atlas = make_texture_atlas_rd();
	static inline TextureAtlasRD decal_atlas = make_texture_atlas_rd();
	static inline uint32_t decal_count = 0;
	static inline uint32_t max_decals = 0;
	static inline InstanceSort<DecalInstance, Decal>* decal_sort = nullptr;
	static inline DecalData* decals = nullptr;
	static inline RID decal_buffer;

	static inline Ref<Image> texture_2d_placeholder;
	static inline Vector<Ref<Image>> texture_2d_array_placeholder;
	static inline Vector<Ref<Image>> cubemap_placeholder;
	static inline Vector<Ref<Image>> texture_3d_placeholder;

	static inline RID_Owner<RenderTarget, true> render_target_owner;
	static inline RID_Owner<Texture, true> texture_owner;
	static inline RID_Owner<CanvasTexture, true> canvas_texture_owner;
	static inline RID_Owner<Decal, true> decal_owner;
	static inline RID_Owner<DecalInstance> decal_instance_owner;

	static inline RID default_rd_textures[DEFAULT_RD_TEXTURE_MAX];
	static inline Color default_clear_color = Color(0, 0, 0, 1);
	static inline void set_default_clear_color(const Color &p_color) { default_clear_color = p_color; }
	static inline Color get_default_clear_color() { return default_clear_color; }

	TextureStorage() = delete;
	TextureStorage(const TextureStorage&) = delete;
	TextureStorage& operator=(const TextureStorage&) = delete;
	~TextureStorage() = delete;

	static bool free(RID p_rid);

	static void _tex_blit_shader_initialize();
	static void _tex_blit_shader_free();

	static void _texture_format_from_rd(
		RenderingDeviceCommons::DataFormat p_rd_format, TextureFromRDFormat& r_format);
	static Size2i texture_2d_get_size(RID p_texture);

	// Decal atlas & buffers
	static RID decal_atlas_get_texture();
	static RID decal_atlas_get_texture_srgb();

	static Rect2 decal_atlas_get_texture_rect(RID p_texture)
	{
		if (std::get<0>(decal_atlas).has(p_texture)) {
			return std::get<0>(decal_atlas)[p_texture].second;
		}
		return Rect2();
	}

	static void update_decal_atlas();
	static void decal_atlas_mark_dirty_on_texture(RID p_texture);
	static void decal_atlas_remove_texture(RID p_texture);
	static Dependency* decal_get_dependency(RID p_decal);

	static RID get_decal_buffer() { return decal_buffer; }

	static uint32_t decal_instance_get_forward_id(RID p_decal_instance);
	static void update_decal_buffer(
		const PagedArray<RID>& p_decals, const Transform3D& p_cam_transform);
	static void free_decal_data();
	static void set_max_decals(const uint32_t p_max_decals);

	// Area light atlas queries
	static RID area_light_atlas_get_texture();

	static Rect2 area_light_atlas_get_texture_rect(RID p_texture)
	{
		if (std::get<0>(area_light_atlas).has(p_texture)) {
			return std::get<0>(area_light_atlas)[p_texture].second;
		}
		return Rect2();
	}

	static Size2i area_light_atlas_get_size() { return std::get<5>(area_light_atlas); }

	static int area_light_atlas_get_mipmaps() { return std::get<4>(area_light_atlas); }

	static void update_area_light_atlas();
	static void area_light_atlas_mark_dirty_on_texture(RID p_texture);
	static void area_light_atlas_remove_texture(RID p_texture);

	// Render target format & slice overrides
	static RenderingDeviceCommons::DataFormat render_target_get_color_format(
		bool p_hdr, bool p_is_multiview = false);
	static uint32_t render_target_get_color_usage_bits(bool p_vrs);
	static RID render_target_get_override_depth_slice(RID p_render_target, uint32_t p_layer);
	static RID render_target_get_override_velocity_slice(RID p_render_target, uint32_t p_layer);

	// Default RD Texture fallback
	static RID texture_rd_get_default(DefaultRDTexture p_texture)
	{
		ERR_FAIL_INDEX_V(p_texture, DEFAULT_RD_TEXTURE_MAX, RID());
		return default_rd_textures[p_texture];
	}

	static CanvasTextureInfo canvas_texture_get_info(RID p_texture,
		RenderingServerEnums::CanvasItemTextureFilter p_filter,
		RenderingServerEnums::CanvasItemTextureRepeat p_repeat, bool p_use_linear_colors,
		bool p_is_data);
	static TextureType texture_get_type(RID p_texture);

	// Canvas texture helpers
	static void canvas_texture_set_invalidation_callback(
		RID p_texture, CanvasTextureInvalidationCallback p_callback, void* p_userdata);

	// Render Target RD textures, backbuffers, and framebuffers
	static RID render_target_get_rd_texture(RID p_render_target);
	static RID render_target_get_rd_texture_msaa(RID p_render_target);
	static RID render_target_get_rd_texture_slice(RID p_render_target, uint32_t p_layer);
	static RID render_target_get_rd_backbuffer(RID p_render_target);
	static RID render_target_get_rd_framebuffer(RID p_render_target);
	static RID render_target_get_sdf_texture(RID p_render_target);
	static bool render_target_is_sdf_enabled(RID p_render_target);

	// Render Target uniform sets and backbuffer operations
	static void render_target_set_backbuffer_uniform_set(RID p_render_target, RID p_uniform_set);
	static void render_target_set_framebuffer_uniform_set(RID p_render_target, RID p_uniform_set);
	static void render_target_copy_to_back_buffer(
		RID p_render_target, const Rect2i& p_region, bool p_gen_mipmaps);
	static void render_target_clear_back_buffer(
		RID p_render_target, const Rect2i& p_region, const Color& p_color);
	static void render_target_gen_back_buffer_mipmaps(RID p_render_target, const Rect2i& p_region);

	// Render Target internal helpers implemented in texture_storage.cpp
	static void _clear_render_target(RenderTarget* rt);
	static void _update_render_target(RenderTarget* rt);
	static void _create_render_target_backbuffer(RenderTarget* rt);
	static Rect2i _render_target_get_sdf_rect(const RenderTarget* rt);
	static void _render_target_clear_sdf(RenderTarget* rt);
	static void _render_target_allocate_sdf(RenderTarget* rt);
	static RID render_target_get_sdf_framebuffer(RID p_render_target);
	static void render_target_sdf_process(RID p_render_target);
	static RID render_target_get_framebuffer_uniform_set(RID p_render_target);
	static RID render_target_get_backbuffer_uniform_set(RID p_render_target);
	static RID render_target_get_rd_backbuffer_framebuffer(RID p_render_target);

	// Texture queries
	static int texture_get_layers(RID p_texture);

	static void initialize();
	static void finalize();

	/* CANVAS TEXTURE API */

	static RID canvas_texture_allocate();
	static void canvas_texture_initialize(RID p_rid);
	static void canvas_texture_free(RID p_rid);

	static void canvas_texture_set_channel(
		RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture);
	static void canvas_texture_set_shading_parameters(
		RID p_canvas_texture, const Color& p_base_color, float p_shininess);
	static void canvas_texture_set_texture_filter(
		RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter);
	static void canvas_texture_set_texture_repeat(
		RID p_canvas_texture, RSE::CanvasItemTextureRepeat p_repeat);

	/* TEXTURE API */

	static RID texture_allocate();
	static void texture_free(RID p_rid);

	static void texture_external_initialize(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer);
	static void texture_proxy_initialize(RID p_texture, RID p_base);
	static RID texture_create_from_native_handle(RSE::TextureType p_type, Image::Format p_format,
		uint64_t p_native_handle, int p_width, int p_height, int p_depth, int p_layers = 1,
		RSE::TextureLayeredType p_layered_type = RSE::TEXTURE_LAYERED_2D_ARRAY);

	static void texture_external_update(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer);
	static void texture_proxy_update(RID p_proxy, RID p_base);

	static void texture_2d_initialize(RID p_texture, const Ref<Image>& p_image);
	static void texture_2d_update(RID p_texture, const Ref<Image>& p_image, int p_layer = 0);
	static void texture_2d_placeholder_initialize(RID p_texture);
	static void texture_2d_layered_initialize(
		RID p_texture, const Vector<Ref<Image>>& p_layers, RSE::TextureLayeredType p_layered_type);
	static void texture_2d_layered_placeholder_initialize(
		RID p_texture, RSE::TextureLayeredType p_layered_type);

	static void texture_3d_initialize(RID p_texture, Image::Format p_format, int p_width,
		int p_height, int p_depth, bool p_mipmaps, const Vector<Ref<Image>>& p_data);
	static void texture_3d_update(RID p_texture, const Vector<Ref<Image>>& p_data);
	static void texture_3d_placeholder_initialize(RID p_texture);

	static Ref<Image> texture_2d_get(RID p_texture);
	static Ref<Image> texture_2d_layer_get(RID p_texture, int p_layer);
	static Vector<Ref<Image>> texture_3d_get(RID p_texture);

	static void texture_drawable_initialize(RID p_texture, int p_width, int p_height,
		RSE::TextureDrawableFormat p_format, const Color& p_color = Color(),
		bool p_has_mipmaps = false);
	static void texture_drawable_generate_mipmaps(RID p_texture);
	static RID texture_drawable_get_default_material();

	static void texture_replace(RID p_texture, RID p_by_texture);
	static void texture_set_size_override(RID p_texture, int p_width, int p_height);

	static void texture_set_path(RID p_texture, const String& p_path);
	static String texture_get_path(RID p_texture);

	static void texture_set_format(RID p_texture, Image::Format p_format);
	static Image::Format texture_get_format(RID p_texture);

	static void texture_set_detect_3d_callback(
		RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata);
	static void texture_set_detect_normal_callback(
		RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata);
	static void texture_set_detect_roughness_callback(RID p_texture,
		RenderingServerTypes::TextureDetectRoughnessCallback p_callback, void* p_userdata);

	static void texture_debug_usage(List<RenderingServerTypes::TextureInfo>* r_info);
	static void texture_set_force_redraw_if_visible(RID p_texture, bool p_enable);

	static Size2 texture_size_with_proxy(RID p_proxy);

	static void texture_rd_initialize(
		RID p_texture, const RID& p_rd_texture, RSE::TextureLayeredType p_layered_type);
	static RID texture_get_rd_texture(RID p_texture, bool p_srgb = false);
	static uint64_t texture_get_native_handle(RID p_texture, bool p_srgb = false);

	static void texture_add_to_area_light_atlas(RID p_texture);
	static void texture_remove_from_area_light_atlas(RID p_texture);

	static void texture_add_to_decal_atlas(RID p_texture, bool p_panorama_to_dp = false);
	static void texture_remove_from_decal_atlas(RID p_texture, bool p_panorama_to_dp = false);

	/* DECAL API */

	static RID decal_allocate();
	static void decal_initialize(RID p_decal);
	static void decal_free(RID p_rid);

	static void decal_set_size(RID p_decal, const Vector3& p_size);
	static void decal_set_texture(RID p_decal, RSE::DecalTexture p_type, RID p_texture);
	static void decal_set_emission_energy(RID p_decal, float p_energy);
	static void decal_set_albedo_mix(RID p_decal, float p_mix);
	static void decal_set_modulate(RID p_decal, const Color& p_modulate);
	static void decal_set_cull_mask(RID p_decal, uint32_t p_layers);
	static void decal_set_distance_fade(RID p_decal, bool p_enabled, float p_begin, float p_length);
	static void decal_set_fade(RID p_decal, float p_above, float p_below);
	static void decal_set_normal_fade(RID p_decal, float p_fade);

	static AABB decal_get_aabb(RID p_decal);
	static uint32_t decal_get_cull_mask(RID p_decal);

	static RID decal_instance_create(RID p_decal);
	static void decal_instance_free(RID p_decal_instance);
	static void decal_instance_set_transform(RID p_decal_instance, const Transform3D& p_transform);
	static void decal_instance_set_sorting_offset(RID p_decal_instance, float p_sorting_offset);

	/* RENDER TARGET API */

	static RID render_target_create();
	static void render_target_free(RID p_rid);

	static void render_target_set_position(RID p_render_target, int p_x, int p_y);
	static Point2i render_target_get_position(RID p_render_target);

	static void render_target_set_size(
		RID p_render_target, int p_width, int p_height, uint32_t p_view_count);
	static Size2i render_target_get_size(RID p_render_target);

	static void render_target_set_transparent(RID p_render_target, bool p_is_transparent);
	static bool render_target_get_transparent(RID p_render_target);

	static void render_target_set_direct_to_screen(RID p_render_target, bool p_direct_to_screen);
	static bool render_target_get_direct_to_screen(RID p_render_target);

	static bool render_target_was_used(RID p_render_target);
	static void render_target_set_as_unused(RID p_render_target);

	static void render_target_set_msaa(RID p_render_target, RSE::ViewportMSAA p_msaa);
	static RSE::ViewportMSAA render_target_get_msaa(RID p_render_target);

	static void render_target_set_msaa_needs_resolve(RID p_render_target, bool p_needs_resolve);
	static bool render_target_get_msaa_needs_resolve(RID p_render_target);
	static void render_target_do_msaa_resolve(RID p_render_target);

	static void render_target_set_use_hdr(RID p_render_target, bool p_use_hdr);
	static bool render_target_is_using_hdr(RID p_render_target);

	static void render_target_set_use_debanding(RID p_render_target, bool p_use_debanding);
	static bool render_target_is_using_debanding(RID p_render_target);

	static void render_target_request_clear(RID p_render_target, const Color& p_clear_color);
	static bool render_target_is_clear_requested(RID p_render_target);
	static Color render_target_get_clear_request_color(RID p_render_target);
	static void render_target_disable_clear_request(RID p_render_target);
	static void render_target_do_clear_request(RID p_render_target);

	static void render_target_set_sdf_size_and_scale(
		RID p_render_target, RSE::ViewportSDFOversize p_size, RSE::ViewportSDFScale p_scale);
	static Rect2i render_target_get_sdf_rect(RID p_render_target);
	static void render_target_mark_sdf_enabled(RID p_render_target, bool p_enabled);

	static void render_target_set_vrs_mode(RID p_render_target, RSE::ViewportVRSMode p_mode);
	static RSE::ViewportVRSMode render_target_get_vrs_mode(RID p_render_target);
	static void render_target_set_vrs_update_mode(
		RID p_render_target, RSE::ViewportVRSUpdateMode p_mode);
	static RSE::ViewportVRSUpdateMode render_target_get_vrs_update_mode(RID p_render_target);
	static void render_target_set_vrs_texture(RID p_render_target, RID p_texture);
	static RID render_target_get_vrs_texture(RID p_render_target);

	static void render_target_set_override(RID p_render_target, RID p_color_texture,
		RID p_depth_texture, RID p_velocity = RID(), RID p_velocity_depth = RID());
	static RID render_target_get_override_color(RID p_render_target);
	static RID render_target_get_override_depth(RID p_render_target);
	static RID render_target_get_override_velocity(RID p_render_target);
	static RID render_target_get_override_velocity_depth(RID p_render_target);

	static void render_target_set_render_region(RID p_render_target, const Rect2i& p_render_region);
	static Rect2i render_target_get_render_region(RID p_render_target);

	static void render_target_set_subsampled_enabled(RID p_render_target, bool p_enabled);
	static bool render_target_is_subsampled_enabled(RID p_render_target);
	static void render_target_set_subsampled_allowed(RID p_render_target, bool p_allowed);
	static bool render_target_is_subsampled_allowed(RID p_render_target);

	static RID render_target_get_texture(RID p_render_target);

	static void render_target_set_velocity_target_size(
		RID p_render_target, const Size2i& p_target_size)
	{}

	static Size2i render_target_get_velocity_target_size(RID p_render_target)
	{
		return RenderTarget::velocity_target_size;
	}

	static RenderTarget* get_render_target(RID p_rid)
	{
		return render_target_owner.get_or_null(p_rid);
	}

	static bool owns_render_target(RID p_rid) { return render_target_owner.owns(p_rid); }

	static Texture* get_texture(RID p_rid) { return texture_owner.get_or_null(p_rid); }

	static bool owns_texture(RID p_rid) { return texture_owner.owns(p_rid); }

	static CanvasTexture* get_canvas_texture(RID p_rid)
	{
		return canvas_texture_owner.get_or_null(p_rid);
	}

	static bool owns_canvas_texture(RID p_rid) { return canvas_texture_owner.owns(p_rid); }

	static Decal* get_decal(RID p_rid) { return decal_owner.get_or_null(p_rid); }

	static bool owns_decal(RID p_rid) { return decal_owner.owns(p_rid); }

	static DecalInstance* get_decal_instance(RID p_rid)
	{
		return decal_instance_owner.get_or_null(p_rid);
	}

	static bool owns_decal_instance(RID p_rid) { return decal_instance_owner.owns(p_rid); }
};

} // namespace RendererRD

#include "core/io/ip.h"

struct Projection;

namespace RendererRD
{

template <typename BufferT>
struct RendererGlobalShaderUniformsT
{
	enum
	{
		BUFFER_DIRTY_REGION_SIZE = 1024
	};

	using Variable = std::tuple<HashSet<RID>, RSE::GlobalShaderParameterType, int32_t, int32_t>;

	HashMap<String, Variable> variables;

	struct Value
	{
		float x;
		float y;
		float z;
		float w;
	};

	List<RID> materials_using_buffer;
	List<RID> materials_using_texture;

	BufferT buffer = BufferT();
	Value* buffer_values = nullptr;
	uint32_t* buffer_usage = nullptr;
	bool* buffer_dirty_regions = nullptr;
	uint32_t buffer_dirty_region_count = 0;

	uint32_t buffer_size = 0;

	bool must_update_texture_materials = false;
	bool must_update_buffer_materials = false;

	HashMap<RID, int32_t> instance_buffer_pos;
};

using GlobalShaderUniforms = RendererGlobalShaderUniformsT<RID>;

struct Samplers
{
	RID rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_MAX][RSE::CANVAS_ITEM_TEXTURE_REPEAT_MAX];
	float mipmap_bias = 0.0f;
	bool use_nearest_mipmap_filter = false;
	int anisotropic_filtering_level = 2;

	_FORCE_INLINE_ RID get_sampler(
		RSE::CanvasItemTextureFilter p_filter, RSE::CanvasItemTextureRepeat p_repeat) const
	{
		return rids[p_filter][p_repeat];
	}

	template <typename Collection>
	void append_uniforms(Collection& p_uniforms, int p_first_index) const;
	bool is_valid() const;
	bool is_null() const;
};

} // namespace RendererRD

class PipelineCacheRD final
{
	SpinLock spin_lock;

	RID shader;

	RDC::RenderPrimitive render_primitive;
	RDC::PipelineRasterizationState rasterization_state;
	RDC::PipelineMultisampleState multisample_state;
	RDC::PipelineDepthStencilState depth_stencil_state;
	RDC::PipelineColorBlendState blend_state;
	int dynamic_state_flags = 0;
	Vector<RDC::PipelineSpecializationConstant> base_specialization_constants;

	using Version = std::tuple<RD::VertexFormatID, RD::FramebufferFormatID, uint32_t, bool, uint32_t, RID>;
	TightLocalVector<Version> versions;

	RID _generate_version(RD::VertexFormatID p_vertex_format_id,
		RD::FramebufferFormatID p_framebuffer_format_id, bool p_wireframe, uint32_t p_render_pass,
		uint32_t p_bool_specializations = 0);

	void _clear();

public:
	void setup(RID p_shader, RDC::RenderPrimitive p_primitive,
		const RDC::PipelineRasterizationState& p_rasterization_state,
		RDC::PipelineMultisampleState p_multisample,
		const RDC::PipelineDepthStencilState& p_depth_stencil_state,
		const RDC::PipelineColorBlendState& p_blend_state, int p_dynamic_state_flags = 0,
		const Vector<RDC::PipelineSpecializationConstant>& p_base_specialization_constants =
			Vector<RDC::PipelineSpecializationConstant>());
	void update_specialization_constants(
		const Vector<RDC::PipelineSpecializationConstant>& p_base_specialization_constants);
	void update_shader(RID p_shader);

	_FORCE_INLINE_ RID get_render_pipeline(RD::VertexFormatID p_vertex_format_id,
		RD::FramebufferFormatID p_framebuffer_format_id, bool p_wireframe = false,
		uint32_t p_render_pass = 0, uint32_t p_bool_specializations = 0)
	{
#ifdef DEBUG_ENABLED
		ERR_FAIL_COND_V_MSG(
			shader.is_null(), RID(), "Attempted to use an unused shader variant (shader is null),");
#endif

		spin_lock.lock();
		p_wireframe |= rasterization_state.wireframe;

		RID result;
		for (uint32_t i = 0; i < versions.size(); i++) {
			if (std::get<0>(versions[i]) == p_vertex_format_id &&
				std::get<1>(versions[i]) == p_framebuffer_format_id &&
				std::get<3>(versions[i]) == p_wireframe && std::get<2>(versions[i]) == p_render_pass &&
				std::get<4>(versions[i]) == p_bool_specializations) {
				result = std::get<5>(versions[i]);
				spin_lock.unlock();
				return result;
			}
		}
		result = _generate_version(p_vertex_format_id, p_framebuffer_format_id, p_wireframe,
			p_render_pass, p_bool_specializations);
		spin_lock.unlock();
		return result;
	}

	_FORCE_INLINE_ uint64_t get_vertex_input_mask()
	{
		ERR_FAIL_COND_V(shader.is_null(), 0);
		return RD::shader_get_vertex_input_attribute_mask(shader);
	}

	void clear();
	PipelineCacheRD();
	~PipelineCacheRD();
};

class PipelineDeferredRD final
{
protected:
	RID pipeline;

public:
	PipelineDeferredRD() = default;

	~PipelineDeferredRD()
	{
#ifdef DEV_ENABLED
		ERR_FAIL_COND_MSG(
			pipeline.is_valid(), "'free()' must be called manually before deconstruction and "
								 "before the corresponding shader is freed.");
#endif
	}

	void create_render_pipeline(RID p_shader, RD::FramebufferFormatID p_framebuffer_format,
		RD::VertexFormatID p_vertex_format, RDC::RenderPrimitive p_render_primitive,
		const RDC::PipelineRasterizationState& p_rasterization_state,
		const RDC::PipelineMultisampleState& p_multisample_state,
		const RDC::PipelineDepthStencilState& p_depth_stencil_state,
		const RDC::PipelineColorBlendState& p_blend_state, uint32_t())
	{
		free();
	}

	void create_compute_pipeline(
		RID p_shader, const Vector<RDC::PipelineSpecializationConstant>& p_specialization_constants =
						  Vector<RDC::PipelineSpecializationConstant>())
	{
		free();
	}

	RID get_rid() { return pipeline; }

	void free()
	{
		if (pipeline.is_valid()) {
#ifdef DEV_ENABLED
			ERR_FAIL_COND_MSG(!(RD::render_pipeline_is_valid(pipeline) ||
								  RD::compute_pipeline_is_valid(pipeline)),
				"`free()` must be called  manually before the dependent shader is freed.");
#endif
			RD::free_rid(pipeline);
			pipeline = RID();
		}
	}
};

namespace RendererRD
{

class MaterialStorage final
{
public:
	enum ShaderType
	{
		SHADER_TYPE_2D,
		SHADER_TYPE_3D,
		SHADER_TYPE_PARTICLES,
		SHADER_TYPE_SKY,
		SHADER_TYPE_FOG,
		SHADER_TYPE_TEXTURE_BLIT,
		SHADER_TYPE_MAX
	};

	struct ShaderData
	{
		enum BlendMode
		{
			BLEND_MODE_MIX,
			BLEND_MODE_ADD,
			BLEND_MODE_SUB,
			BLEND_MODE_MUL,
			BLEND_MODE_ALPHA_TO_COVERAGE,
			BLEND_MODE_PREMULTIPLIED_ALPHA,
			BLEND_MODE_DISABLED
		};

		String path;
		HashMap<String, ShaderLanguage::ShaderNode::Uniform> uniforms;
		HashMap<String, HashMap<int, RID>> default_texture_params;

		ShaderType shader_type = SHADER_TYPE_MAX;
		bool valid = false;
		RID version;
		PipelineDeferredRD pipeline;
		PipelineCacheRD pipelines[9];
		Vector<ShaderCompiler::GeneratedCodeTexture> texture_uniforms;
		Vector<uint32_t> ubo_offsets;
		uint32_t ubo_size = 0;
		String code;
		bool uses_time = false;
		bool uses_position = false;
		bool uses_half_res = false;
		bool uses_quarter_res = false;
		bool uses_light = false;
		bool uses_collision = false;
		bool userdatas_used[6] = {};
		uint32_t userdata_count = 0;

		explicit ShaderData(ShaderType p_type = SHADER_TYPE_MAX) : shader_type(p_type) {}

		virtual void set_path_hint(const String& p_hint);
		virtual void set_default_texture_parameter(
			const String& p_name, RID p_texture, int p_index);

		virtual bool is_parameter_texture(const String& p_param) const;

		virtual void set_code(const String& p_Code);
		virtual bool is_animated() const;
		virtual bool casts_shadows() const;
		virtual RenderingServerTypes::ShaderNativeSourceCode get_native_source_code() const;
		virtual Pair<ShaderRD*, RID> get_native_shader_and_version() const;

		virtual ~ShaderData();

		static RDC::PipelineColorBlendState::Attachment blend_mode_to_blend_attachment(
			BlendMode p_mode);
		static bool blend_mode_uses_blend_alpha(BlendMode p_mode);
	};

	struct MaterialData
	{
		Vector<RendererRD::TextureStorage::RenderTarget*> render_target_cache;
		bool is_tex_blit = false;
		ShaderData* tex_blit_shader_data = nullptr;
		RID tex_blit_uniform_set;
		bool tex_blit_uniform_set_updated = false;

		void set_as_used();
		RID get_default_texture_id(
			ShaderLanguage::DataType p_type, ShaderLanguage::ShaderNode::Uniform::Hint p_hint);

		virtual void set_render_priority(int p_priority) {}
		virtual void set_next_pass(RID p_pass) {}
		virtual ~MaterialData();

		void free_parameters_uniform_set(RID p_uniform_set);

	private:
		friend class MaterialStorage;

		RID self;
		List<RID>::Element* global_buffer_E = nullptr;
		List<RID>::Element* global_texture_E = nullptr;
		uint64_t global_textures_pass = 0;
		HashMap<String, uint64_t> used_global_textures;

		Vector<uint8_t> ubo_data[2];
		RID uniform_buffer[2];
		Vector<RID> texture_cache;
	};

	template <typename ShaderDataT, bool HasPriorityPass = false>
	struct TypedMaterialData : public MaterialData
	{
		ShaderDataT* shader_data = nullptr;
		RID uniform_set;
		RID uniform_set_srgb;
		RID next_pass;
		uint64_t last_pass = 0;
		uint32_t index = 0;
		uint8_t priority = 0;
		bool uniform_set_updated = false;

		virtual void set_render_priority(int p_priority) override
		{
			if constexpr (HasPriorityPass) {
				priority = p_priority - RSE::MATERIAL_RENDER_PRIORITY_MIN;
			}
		}

		virtual void set_next_pass(RID p_pass) override
		{
			if constexpr (HasPriorityPass) {
				next_pass = p_pass;
			}
		}

		virtual ~TypedMaterialData() override
		{
			free_parameters_uniform_set(uniform_set);
			free_parameters_uniform_set(uniform_set_srgb);
		}
	};

	/* Texture Blit Shader */

	static ShaderData* _create_tex_blit_shader_func();

	static MaterialStorage::ShaderData* _create_tex_blit_shader_funcs()
	{
		return _create_tex_blit_shader_func();
	}

	static MaterialData* _create_tex_blit_material_func(ShaderData* p_shader);

	static MaterialStorage::MaterialData* _create_tex_blit_material_funcs(
		MaterialStorage::ShaderData* p_shader)
	{
		return _create_tex_blit_material_func(p_shader);
	}

private:
	/* Samplers */

	static inline Samplers default_samplers;

	/* Buffers */

	static inline RID quad_index_buffer;
	static inline RID quad_index_array;

	/* GLOBAL SHADER UNIFORM API */

	static inline GlobalShaderUniforms global_shader_uniforms;

	static int32_t _global_shader_uniform_allocate(uint32_t p_elements);
	static void _global_shader_uniform_mark_buffer_dirty(int32_t p_index, int32_t p_elements);

	/* SHADER API */

	struct Material;

	using Shader = std::tuple<Mutex*, ShaderData*, String, String, ShaderType, HashMap<String, HashMap<int, RID>>, HashSet<Material*>, bool>;

	typedef ShaderData* (*ShaderDataRequestFunction)();
	static inline ShaderDataRequestFunction shader_data_request_func[SHADER_TYPE_MAX] = {};

	static inline RID_Owner<Shader, true> shader_owner;
	static inline HashSet<RID> embedded_set;
	static inline Mutex embedded_set_mutex;

	static Shader* get_shader(RID p_rid) { return shader_owner.get_or_null(p_rid); }

	/* MATERIAL API */

	typedef MaterialData* (*MaterialDataRequestFunction)(ShaderData*);

	struct Material
	{
		RID self;
		MaterialData* data = nullptr;
		Shader* shader = nullptr;
		ShaderType shader_type = SHADER_TYPE_MAX;
		uint32_t shader_id = 0;
		bool uniform_dirty = false;
		bool texture_dirty = false;
		int32_t priority = 0;
		RID next_pass;
		SelfList<Material> update_element;

		Dependency dependency;

		Material() : update_element(this) {}
	};

	static inline MaterialDataRequestFunction material_data_request_func[SHADER_TYPE_MAX] = {};
	static inline RID_Owner<Material, true> material_owner;

	static Material* get_material(RID p_rid) { return material_owner.get_or_null(p_rid); }

	static inline SelfList<Material>::List material_update_list;
	static inline Mutex material_update_list_mutex;

	static void _material_uniform_set_erased(void* p_material);

public:
	// Lifecycle
	static void initialize();
	static void finalize();

	MaterialStorage() = delete;
	MaterialStorage(const MaterialStorage&) = delete;
	MaterialStorage& operator=(const MaterialStorage&) = delete;
	~MaterialStorage() = delete;

	static bool free(RID p_rid);

	/* Helpers */

	static _FORCE_INLINE_ void store_transform(const Transform3D& p_mtx, float* p_array)
	{
		p_array[0] = p_mtx.basis.rows[0][0];
		p_array[1] = p_mtx.basis.rows[1][0];
		p_array[2] = p_mtx.basis.rows[2][0];
		p_array[3] = 0;
		p_array[4] = p_mtx.basis.rows[0][1];
		p_array[5] = p_mtx.basis.rows[1][1];
		p_array[6] = p_mtx.basis.rows[2][1];
		p_array[7] = 0;
		p_array[8] = p_mtx.basis.rows[0][2];
		p_array[9] = p_mtx.basis.rows[1][2];
		p_array[10] = p_mtx.basis.rows[2][2];
		p_array[11] = 0;
		p_array[12] = p_mtx.origin.x;
		p_array[13] = p_mtx.origin.y;
		p_array[14] = p_mtx.origin.z;
		p_array[15] = 1;
	}

	static _FORCE_INLINE_ void store_basis_3x4(const Basis& p_mtx, float* p_array)
	{
		p_array[0] = p_mtx.rows[0][0];
		p_array[1] = p_mtx.rows[1][0];
		p_array[2] = p_mtx.rows[2][0];
		p_array[3] = 0;
		p_array[4] = p_mtx.rows[0][1];
		p_array[5] = p_mtx.rows[1][1];
		p_array[6] = p_mtx.rows[2][1];
		p_array[7] = 0;
		p_array[8] = p_mtx.rows[0][2];
		p_array[9] = p_mtx.rows[1][2];
		p_array[10] = p_mtx.rows[2][2];
		p_array[11] = 0;
	}

	static _FORCE_INLINE_ void store_transform_3x3(const Basis& p_mtx, float* p_array)
	{
		p_array[0] = p_mtx.rows[0][0];
		p_array[1] = p_mtx.rows[1][0];
		p_array[2] = p_mtx.rows[2][0];
		p_array[3] = 0;
		p_array[4] = p_mtx.rows[0][1];
		p_array[5] = p_mtx.rows[1][1];
		p_array[6] = p_mtx.rows[2][1];
		p_array[7] = 0;
		p_array[8] = p_mtx.rows[0][2];
		p_array[9] = p_mtx.rows[1][2];
		p_array[10] = p_mtx.rows[2][2];
		p_array[11] = 0;
	}

	static _FORCE_INLINE_ void store_transform_transposed_3x4(
		const Transform3D& p_mtx, float* p_array)
	{
		p_array[0] = p_mtx.basis.rows[0][0];
		p_array[1] = p_mtx.basis.rows[0][1];
		p_array[2] = p_mtx.basis.rows[0][2];
		p_array[3] = p_mtx.origin.x;
		p_array[4] = p_mtx.basis.rows[1][0];
		p_array[5] = p_mtx.basis.rows[1][1];
		p_array[6] = p_mtx.basis.rows[1][2];
		p_array[7] = p_mtx.origin.y;
		p_array[8] = p_mtx.basis.rows[2][0];
		p_array[9] = p_mtx.basis.rows[2][1];
		p_array[10] = p_mtx.basis.rows[2][2];
		p_array[11] = p_mtx.origin.z;
	}

	static _FORCE_INLINE_ void store_camera(const Projection& p_mtx, float* p_array)
	{
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) {
				p_array[i * 4 + j] = p_mtx.columns[i][j];
			}
		}
	}

	static _FORCE_INLINE_ void store_soft_shadow_kernel(const float* p_kernel, float* p_array)
	{
		for (int i = 0; i < 128; i++) {
			p_array[i] = p_kernel[i];
		}
	}

#ifdef REAL_T_IS_DOUBLE
	static _FORCE_INLINE_ void split_double(double a, float* a_hi, float* a_lo)
	{
		const double SPLITTER = (1 << 29) + 1;
		double t = a * SPLITTER;
		double t_hi = t - (t - a);
		double t_lo = a - t_hi;
		*a_hi = (float)t_hi;
		*a_lo = (float)t_lo;
	}
#endif

	/* Samplers */

	static Samplers samplers_rd_allocate(
		float p_mipmap_bias = 0.0f, RSE::ViewportAnisotropicFiltering anisotropic_filtering_level =
										RSE::ViewportAnisotropicFiltering::VIEWPORT_ANISOTROPY_4X);
	static void samplers_rd_free(Samplers& p_samplers);

	static _FORCE_INLINE_ RID sampler_rd_get_default(
		RSE::CanvasItemTextureFilter p_filter, RSE::CanvasItemTextureRepeat p_repeat)
	{
		return default_samplers.get_sampler(p_filter, p_repeat);
	}

	static _FORCE_INLINE_ const Samplers& samplers_rd_get_default() { return default_samplers; }

	/* Buffers */

	static RID get_quad_index_array() { return quad_index_array; }

	/* GLOBAL SHADER UNIFORM API */

	static void _update_global_shader_uniforms();

	static void global_shader_parameter_remove(const String& p_name);
	static Vector<String> global_shader_parameter_get_list();

	static RSE::GlobalShaderParameterType global_shader_parameter_get_type(
		const String& p_name);
	static RSE::GlobalShaderParameterType global_shader_parameter_get_type_internal(
		const String& p_name);

	static void global_shader_parameters_load_settings(bool p_load_textures = true);
	static void global_shader_parameters_clear();

	static int32_t global_shader_parameters_instance_allocate(RID p_instance);
	static void global_shader_parameters_instance_free(RID p_instance);

	static RID global_shader_uniforms_get_storage_buffer();

	/* SHADER API */

	static bool owns_shader(RID p_rid) { return shader_owner.owns(p_rid); }

	static RID shader_allocate();
	static void shader_initialize(RID p_shader, bool p_embedded = true);
	static void shader_free(RID p_rid);

	static void shader_set_code(RID p_shader, const String& p_code);
	static void shader_set_path_hint(RID p_shader, const String& p_path);
	static String shader_get_code(RID p_shader);

	static void shader_set_default_texture_parameter(
		RID p_shader, const String& p_name, RID p_texture, int p_index);
	static RID shader_get_default_texture_parameter(
		RID p_shader, const String& p_name, int p_index);
	static void shader_set_data_request_function(
		ShaderType p_shader_type, ShaderDataRequestFunction p_function);
	static ShaderData* shader_get_data(RID p_shader);

	static RenderingServerTypes::ShaderNativeSourceCode shader_get_native_source_code(RID p_shader);
	static void shader_embedded_set_lock();
	static const HashSet<RID>& shader_embedded_set_get();
	static void shader_embedded_set_unlock();

	/* MATERIAL API */

	static bool owns_material(RID p_rid) { return material_owner.owns(p_rid); }

	static void _material_queue_update(Material* material, bool p_uniform, bool p_texture);
	static void _update_queued_materials();

	static RID material_allocate();
	static void material_initialize(RID p_material);
	static void material_free(RID p_rid);

	static void material_set_shader(RID p_material, RID p_shader);
	static ShaderData* material_get_shader_data(RID p_material);

	static void material_set_next_pass(RID p_material, RID p_next_material);
	static void material_set_render_priority(RID p_material, int priority);

	static bool material_is_animated(RID p_material);
	static bool material_casts_shadows(RID p_material);
	static RSE::CullMode material_get_cull_mode(RID p_material);

	static void material_set_param_ubo(RID p_material, const uint8_t* p_data, uint32_t p_size);

	static void material_update_dependency(RID p_material, DependencyTracker* p_instance);

	static void material_set_data_request_function(
		ShaderType p_shader_type, MaterialDataRequestFunction p_function);
	static MaterialDataRequestFunction material_get_data_request_function(ShaderType p_shader_type);

	static _FORCE_INLINE_ uint32_t material_get_shader_id(RID p_material)
	{
		Material* material = material_owner.get_or_null(p_material);
		return material->shader_id;
	}

	static _FORCE_INLINE_ MaterialData* material_get_data(RID p_material, ShaderType p_shader_type)
	{
		Material* material = material_owner.get_or_null(p_material);
		if (!material || material->shader_type != p_shader_type) {
			return nullptr;
		}
		else {
			return material->data;
		}
	}
};

} // namespace RendererRD

#include "core/string/ustring.h"

#include "main/splash.gen.h"

#include "core/string/ustring.h"
#include "core/io/ip.h"

#include "core/os/mutex.h"
#include "core/io/ip.h"
#include "core/templates/rb_set.h"
#include "core/math/vector2.h"
#include "core/string/ustring.h"

namespace FramebufferCacheRD
{

    struct Cache
    {
        Cache* prev = nullptr;
        Cache* next = nullptr;
        uint32_t hash = 0;
        RID cache;
        LocalVector<RID> textures;
        LocalVector<RD::FramebufferPass> passes;
        uint32_t views = 0;
    };

    enum
    {
        HASH_TABLE_SIZE = 16381 // Prime
    };

    using Data = Pair<PagedAllocator<Cache>, Pair<std::array<Cache*, HASH_TABLE_SIZE>, uint32_t>>;

    inline Data* data = nullptr;

    void initialize();
    void finalize();
    inline bool is_initialized() { return data != nullptr; }

    _FORCE_INLINE_ uint32_t _hash_pass(const RD::FramebufferPass& p, uint32_t h)
    {
        h = hash_murmur3_one_32(p.depth_attachment, h);
        h = hash_murmur3_one_32(p.depth_resolve_attachment, h);

        h = hash_murmur3_one_32(p.color_attachments.size(), h);
        for (int i = 0; i < p.color_attachments.size(); i++) {
            h = hash_murmur3_one_32(p.color_attachments[i], h);
        }

        h = hash_murmur3_one_32(p.resolve_attachments.size(), h);
        for (int i = 0; i < p.resolve_attachments.size(); i++) {
            h = hash_murmur3_one_32(p.resolve_attachments[i], h);
        }

        h = hash_murmur3_one_32(p.preserve_attachments.size(), h);
        for (int i = 0; i < p.preserve_attachments.size(); i++) {
            h = hash_murmur3_one_32(p.preserve_attachments[i], h);
        }

        return h;
    }

    _FORCE_INLINE_ bool _compare_pass(
        const RD::FramebufferPass& a, const RD::FramebufferPass& b)
    {
        if (a.depth_attachment != b.depth_attachment) {
            return false;
        }

        if (a.depth_resolve_attachment != b.depth_resolve_attachment) {
            return false;
        }

        if (a.color_attachments.size() != b.color_attachments.size()) {
            return false;
        }

        for (int i = 0; i < a.color_attachments.size(); i++) {
            if (a.color_attachments[i] != b.color_attachments[i]) {
                return false;
            }
        }

        if (a.resolve_attachments.size() != b.resolve_attachments.size()) {
            return false;
        }

        for (int i = 0; i < a.resolve_attachments.size(); i++) {
            if (a.resolve_attachments[i] != b.resolve_attachments[i]) {
                return false;
            }
        }

        if (a.preserve_attachments.size() != b.preserve_attachments.size()) {
            return false;
        }

        for (int i = 0; i < a.preserve_attachments.size(); i++) {
            if (a.preserve_attachments[i] != b.preserve_attachments[i]) {
                return false;
            }
        }

        return true;
    }

    _FORCE_INLINE_ uint32_t _hash_rids(uint32_t h, const RID& arg)
    {
        return hash_murmur3_one_64(arg.get_id(), h);
    }

    template <typename... Args> static uint32_t _hash_rids(uint32_t h, const RID& arg, Args... args)
    {
        h = hash_murmur3_one_64(arg.get_id(), h);
        return _hash_rids(h, args...);
    }

    _FORCE_INLINE_ bool _compare_args(
        uint32_t idx, const LocalVector<RID>& textures, const RID& arg)
    {
        return textures[idx] == arg;
    }

    template <typename... Args>
    _FORCE_INLINE_ bool _compare_args(
        uint32_t idx, const LocalVector<RID>& textures, const RID& arg, Args... args)
    {
        if (textures[idx] != arg) {
            return false;
        }
        return _compare_args(idx + 1, textures, args...);
    }

    void _invalidate(Cache* p_cache);
    void _framebuffer_invalidation_callback(void* p_userdata);

    inline RID _allocate_from_data(uint32_t p_views, uint32_t p_hash, uint32_t p_table_idx,
        const Vector<RID>& p_textures, const Vector<RD::FramebufferPass>& p_passes)
    {
        ERR_FAIL_COND_V(data == nullptr, RID());

        RID rid;
        if (p_passes.size()) {
            rid = RD::framebuffer_create_multipass(
                p_textures, p_passes, RDC::INVALID_ID, p_views);
        }
        else {
            rid = RD::framebuffer_create(p_textures, RDC::INVALID_ID, p_views);
        }

        ERR_FAIL_COND_V(rid.is_null(), rid);

        Cache* c = data->first.alloc();
        c->views = p_views;
        c->cache = rid;
        c->hash = p_hash;
        c->textures.resize(p_textures.size());
        for (uint32_t i = 0; i < c->textures.size(); i++) {
            c->textures[i] = p_textures[i];
        }
        c->passes.resize(p_passes.size());
        for (uint32_t i = 0; i < c->passes.size(); i++) {
            c->passes[i] = p_passes[i];
        }
        c->prev = nullptr;
        c->next = data->second.first[p_table_idx];
        if (data->second.first[p_table_idx]) {
            data->second.first[p_table_idx]->prev = c;
        }
        data->second.first[p_table_idx] = c;

        RD::framebuffer_set_invalidation_callback(
            rid, _framebuffer_invalidation_callback, c);

        data->second.second++;

        return rid;
    }

    template <typename... Args> static RID get_cache(Args... args)
    {
        ERR_FAIL_COND_V(data == nullptr, RID());

        uint32_t h = hash_murmur3_one_32(1); // 1 view
        h = hash_murmur3_one_32(sizeof...(Args), h);
        h = _hash_rids(h, args...);
        h = hash_murmur3_one_32(0, h); // 0 passes
        h = hash_fmix32(h);

        uint32_t table_idx = h % HASH_TABLE_SIZE;
        {
            const Cache* c = data->second.first[table_idx];

            while (c) {
                if (c->hash == h && c->passes.is_empty() && c->textures.size() == sizeof...(Args) &&
                    c->views == 1 && _compare_args(0, c->textures, args...)) {
                    return c->cache;
                }
                c = c->next;
            }
        }

        // Not in cache, create:
        return _allocate_from_data(
            1, h, table_idx, Vector<RID>{args...}, Vector<RD::FramebufferPass>());
    }

    template <typename... Args> static RID get_cache_multiview(uint32_t p_views, Args... args)
    {
        ERR_FAIL_COND_V(data == nullptr, RID());

        uint32_t h = hash_murmur3_one_32(p_views);
        h = hash_murmur3_one_32(sizeof...(Args), h);
        h = _hash_rids(h, args...);
        h = hash_murmur3_one_32(0, h); // 0 passes
        h = hash_fmix32(h);

        uint32_t table_idx = h % HASH_TABLE_SIZE;
        {
            const Cache* c = data->second.first[table_idx];

            while (c) {
                if (c->hash == h && c->passes.is_empty() && c->textures.size() == sizeof...(Args) &&
                    c->views == p_views && _compare_args(0, c->textures, args...)) {
                    return c->cache;
                }
                c = c->next;
            }
        }

        // Not in cache, create:
        return _allocate_from_data(
            p_views, h, table_idx, Vector<RID>{args...}, Vector<RD::FramebufferPass>());
    }

    inline RID get_cache_multipass(const Vector<RID>& p_textures,
        const Vector<RD::FramebufferPass>& p_passes, uint32_t p_views = 1)
    {
        ERR_FAIL_COND_V(data == nullptr, RID());

        uint32_t h = hash_murmur3_one_32(p_views);
        h = hash_murmur3_one_32(p_textures.size(), h);
        for (int i = 0; i < p_textures.size(); i++) {
            h = hash_murmur3_one_64(p_textures[i].get_id(), h);
        }
        h = hash_murmur3_one_32(p_passes.size(), h);
        for (int i = 0; i < p_passes.size(); i++) {
            h = _hash_pass(p_passes[i], h);
        }

        h = hash_fmix32(h);

        uint32_t table_idx = h % HASH_TABLE_SIZE;
        {
            const Cache* c = data->second.first[table_idx];

            while (c) {
                if (c->hash == h && c->views == p_views &&
                    c->textures.size() == (uint32_t)p_textures.size() &&
                    c->passes.size() == (uint32_t)p_passes.size()) {
                    bool all_ok = true;

                    for (int i = 0; i < p_textures.size(); i++) {
                        if (p_textures[i] != c->textures[i]) {
                            all_ok = false;
                            break;
                        }
                    }

                    if (all_ok) {
                        for (int i = 0; i < p_passes.size(); i++) {
                            if (!_compare_pass(p_passes[i], c->passes[i])) {
                                all_ok = false;
                                break;
                            }
                        }
                    }

                    if (all_ok) {
                        return c->cache;
                    }
                }
                c = c->next;
            }
        }

        // Not in cache, create:
        return _allocate_from_data(p_views, h, table_idx, p_textures, p_passes);
    }

} // namespace FramebufferCacheRD


namespace UniformSetCacheRD
{

	struct Cache
	{
		Cache* prev = nullptr;
		Cache* next = nullptr;
		uint32_t hash = 0;
		RID shader;
		uint32_t set = 0;
		RID cache;
		LocalVector<RD::Uniform> uniforms;
	};

	enum
	{
		HASH_TABLE_SIZE = 16381 // Prime
	};

	using Data = Pair<PagedAllocator<Cache>, Pair<std::array<Cache*, HASH_TABLE_SIZE>, uint32_t>>;

	inline Data* data = nullptr;

	void initialize();
	void finalize();
	inline bool is_initialized() { return data != nullptr; }

	_FORCE_INLINE_ uint32_t _hash_uniform(const RD::Uniform& u, uint32_t h)
	{
		h = hash_murmur3_one_32(u.uniform_type, h);
		h = hash_murmur3_one_32(u.binding, h);
		uint32_t rsize = u.get_id_count();
		for (uint32_t j = 0; j < rsize; j++) {
			h = hash_murmur3_one_64(u.get_id(j).get_id(), h);
		}
		return hash_fmix32(h);
	}

	_FORCE_INLINE_ bool _compare_uniform(const RD::Uniform& a, const RD::Uniform& b)
	{
		if (a.binding != b.binding) {
			return false;
		}
		if (a.uniform_type != b.uniform_type) {
			return false;
		}
		uint32_t rsize = a.get_id_count();
		if (rsize != b.get_id_count()) {
			return false;
		}
		for (uint32_t j = 0; j < rsize; j++) {
			if (a.get_id(j) != b.get_id(j)) {
				return false;
			}
		}
		return true;
	}

	_FORCE_INLINE_ uint32_t _hash_args(uint32_t h, const RD::Uniform& arg)
	{
		return _hash_uniform(arg, h);
	}

	template <typename... Args>
	inline uint32_t _hash_args(uint32_t h, const RD::Uniform& arg, Args... args)
	{
		h = _hash_uniform(arg, h);
		return _hash_args(h, args...);
	}

	_FORCE_INLINE_ bool _compare_args(
		uint32_t idx, const LocalVector<RD::Uniform>& uniforms, const RD::Uniform& arg)
	{
		return _compare_uniform(uniforms[idx], arg);
	}

	template <typename... Args>
	_FORCE_INLINE_ bool _compare_args(uint32_t idx, const LocalVector<RD::Uniform>& uniforms,
		const RD::Uniform& arg, Args... args)
	{
		if (!_compare_uniform(uniforms[idx], arg)) {
			return false;
		}
		return _compare_args(idx + 1, uniforms, args...);
	}

	void _invalidate(Cache* p_cache);
	void _uniform_set_invalidation_callback(void* p_userdata);

	template <typename Collection>
	inline RID _allocate_from_uniforms(RID p_shader, uint32_t p_set, uint32_t p_hash,
		uint32_t p_table_idx, const Collection& p_uniforms)
	{
		ERR_FAIL_COND_V(data == nullptr, RID());

		RID rid = RD::uniform_set_create(p_uniforms, p_shader, p_set);
		ERR_FAIL_COND_V(rid.is_null(), rid);

		Cache* c = data->first.alloc();
		c->hash = p_hash;
		c->set = p_set;
		c->shader = p_shader;
		c->cache = rid;
		c->uniforms.resize(p_uniforms.size());
		for (uint32_t i = 0; i < c->uniforms.size(); i++) {
			c->uniforms[i] = p_uniforms[i];
		}
		c->prev = nullptr;
		c->next = data->second.first[p_table_idx];
		if (data->second.first[p_table_idx]) {
			data->second.first[p_table_idx]->prev = c;
		}
		data->second.first[p_table_idx] = c;

		RD::uniform_set_set_invalidation_callback(rid, _uniform_set_invalidation_callback, c);

		data->second.second++;

		return rid;
	}

	template <typename... Args> static RID get_cache(RID p_shader, uint32_t p_set, Args... args)
	{
		ERR_FAIL_COND_V(data == nullptr, RID());

		uint32_t h = hash_murmur3_one_64(p_shader.get_id());
		h = hash_murmur3_one_32(p_set, h);
		h = _hash_args(h, args...);

		uint32_t table_idx = h % HASH_TABLE_SIZE;
		{
			const Cache* c = data->second.first[table_idx];

			while (c) {
				if (c->hash == h && c->set == p_set && c->shader == p_shader &&
					sizeof...(Args) == c->uniforms.size() &&
					_compare_args(0, c->uniforms, args...)) {
					return c->cache;
				}
				c = c->next;
			}
		}

		// Not in cache, create:
		return _allocate_from_uniforms(p_shader, p_set, h, table_idx, Vector<RD::Uniform>{args...});
	}

	inline RID get_cache_vec(
		RID p_shader, uint32_t p_set, const LocalVector<RD::Uniform>& p_uniforms)
	{
		ERR_FAIL_COND_V(data == nullptr, RID());

		uint32_t h = hash_murmur3_one_64(p_shader.get_id());
		h = hash_murmur3_one_32(p_set, h);
		for (uint32_t i = 0; i < p_uniforms.size(); i++) {
			h = _hash_uniform(p_uniforms[i], h);
		}

		h = hash_fmix32(h);

		uint32_t table_idx = h % HASH_TABLE_SIZE;
		{
			const Cache* c = data->second.first[table_idx];

			while (c) {
				if (c->hash == h && c->set == p_set && c->shader == p_shader &&
					(uint32_t)p_uniforms.size() == c->uniforms.size()) {
					bool all_ok = true;
					for (uint32_t i = 0; i < p_uniforms.size(); i++) {
						if (!_compare_uniform(p_uniforms[i], c->uniforms[i])) {
							all_ok = false;
							break;
						}
					}

					if (all_ok) {
						return c->cache;
					}
				}
				c = c->next;
			}
		}

		// Not in cache, create:
		return _allocate_from_uniforms(p_shader, p_set, h, table_idx, p_uniforms);
	}

} // namespace UniformSetCacheRD

// Helper class for automatically deferring compilation of a pipeline to a background task.
// When attempting to retrieve the pipeline with the getter, the caller will automatically
// wait for it to be ready.


#define PRINT_PIPELINE_COMPILATION_KEYS 0

template <typename Key, typename CreationClass, typename CreationFunction> class PipelineHashMapRD final
{
private:
	CreationClass* creation_object = nullptr;
	CreationFunction creation_function = nullptr;
	Mutex* compilations_mutex = nullptr;
	uint32_t* compilations = nullptr;
	RBMap<uint32_t, RID> hash_map;
	LocalVector<Pair<uint32_t, RID>> compiled_queue;
	Mutex compiled_queue_mutex;
	RBSet<uint32_t> compilation_set;
	Mutex local_mutex;

	bool _add_new_pipelines_to_map()
	{
		bool added = false;
		MutexLock lock(compiled_queue_mutex);
		for (const Pair<uint32_t, RID>& pair : compiled_queue) {
			hash_map[pair.first] = pair.second;
			added = true;
		}
		compiled_queue.clear();
		return added;
	}

public:
	void add_compiled_pipeline(uint32_t p_hash, RID p_pipeline)
	{
		compiled_queue_mutex.lock();
		compiled_queue.push_back({p_hash, p_pipeline});
		compiled_queue_mutex.unlock();
	}

	// Start compilation of a pipeline ahead of time in the background. Returns true if the
	// compilation was started, false if it wasn't required. Source is only used for collecting
	// statistics.
	void compile_pipeline(
		const Key& p_key, uint32_t p_key_hash, RSE::PipelineSource p_source, bool p_high_priority)
	{
		DEV_ASSERT(
			(creation_object != nullptr) && (creation_function != nullptr) &&
			"Creation object and function was not set before attempting to compile a pipeline.");

		{
			MutexLock local_lock(local_mutex);
			if (compilation_set.has(p_key_hash)) {
				// Check if the pipeline was already submitted.
				return;
			}

			// Record the pipeline as submitted, a task can't be started for it again.
			compilation_set.insert(p_key_hash);

			if (compilations_mutex != nullptr) {
				MutexLock compilations_lock(*compilations_mutex);
				compilations[p_source]++;
			}
		}

#if PRINT_PIPELINE_COMPILATION_KEYS
		String source_name = "UNKNOWN";
		switch (p_source) {
		case RSE::PIPELINE_SOURCE_CANVAS:
			source_name = "CANVAS";
			break;
		case RSE::PIPELINE_SOURCE_MESH:
			source_name = "MESH";
			break;
		case RSE::PIPELINE_SOURCE_SURFACE:
			source_name = "SURFACE";
			break;
		case RSE::PIPELINE_SOURCE_DRAW:
			source_name = "DRAW";
			break;
		case RSE::PIPELINE_SOURCE_SPECIALIZATION:
			source_name = "SPECIALIZATION";
			break;
		}

		print_line("HASH:", p_key_hash, "SOURCE:", source_name);
#endif

		(creation_object->*creation_function)(p_key);
	}

	RID get_pipeline(const Key& p_key, uint32_t p_key_hash, bool p_wait_for_compilation,
		RSE::PipelineSource p_source)
	{
		RBMap<uint32_t, RID>::Element* e = hash_map.find(p_key_hash);

		if (e == nullptr) {
			if (_add_new_pipelines_to_map()) {
				e = hash_map.find(p_key_hash);
			}
		}

		if (e == nullptr) {
			compile_pipeline(p_key, p_key_hash, p_source, p_wait_for_compilation);
			_add_new_pipelines_to_map();

			e = hash_map.find(p_key_hash);
			if (e != nullptr) {
				return e->value();
			}
			else if (p_wait_for_compilation) {
				hash_map[p_key_hash] = RID();
				return RID();
			}
			else {
				return RID();
			}
		}
		else {
			return e->value();
		}
	}

	void clear_pipelines()
	{
		_add_new_pipelines_to_map();

		if (RD::is_initialized()) {
			for (KeyValue<uint32_t, RID> entry : hash_map) {
				if (entry.value.is_valid()) {
					RD::free_rid(entry.value);
				}
			}
		}

		hash_map.clear();
		compilation_set.clear();
	}

	// Set the external pipeline compilations array to increase the counters on every time a
	// pipeline is compiled.
	void set_compilations(uint32_t* p_compilations, Mutex* p_compilations_mutex)
	{
		compilations = p_compilations;
		compilations_mutex = p_compilations_mutex;
	}

	void set_creation_object_and_function(
		CreationClass* p_creation_object, CreationFunction p_creation_function)
	{
		creation_object = p_creation_object;
		creation_function = p_creation_function;
	}

	PipelineHashMapRD() {}

	~PipelineHashMapRD() { clear_pipelines(); }
};

// Forward declare RendererSceneRenderRD so we can pass it into some of our methods, these classes
// are pretty tightly bound
class RendererSceneRenderRD;
class RenderDataRD;
class RenderSceneBuffersRD;

namespace RendererRD
{

class SkyRD final
{
public:
	enum SkySet
	{
		SKY_SET_UNIFORMS,
		SKY_SET_MATERIAL,
		SKY_SET_TEXTURES,
		SKY_SET_FOG,
	};

	const int SAMPLERS_BINDING_FIRST_INDEX = 4;

	// Skys need less info from Directional Lights than the normal shaders
	struct SkyDirectionalLightData
	{
		float direction[3];
		float energy;
		float color[3];
		float size;
		uint32_t enabled;
		uint32_t pad[3];
	};

private:
	RDC::DataFormat texture_format = RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;

	enum SkyTextureSetVersion
	{
		SKY_TEXTURE_SET_BACKGROUND,
		SKY_TEXTURE_SET_HALF_RES,
		SKY_TEXTURE_SET_QUARTER_RES,
		SKY_TEXTURE_SET_OCTMAP,
		SKY_TEXTURE_SET_OCTMAP_HALF_RES,
		SKY_TEXTURE_SET_OCTMAP_QUARTER_RES,
		SKY_TEXTURE_SET_MAX
	};

	enum SkyVersion
	{
		SKY_VERSION_BACKGROUND,
		SKY_VERSION_HALF_RES,
		SKY_VERSION_QUARTER_RES,
		SKY_VERSION_OCTMAP,
		SKY_VERSION_OCTMAP_HALF_RES,
		SKY_VERSION_OCTMAP_QUARTER_RES,

		SKY_VERSION_BACKGROUND_MULTIVIEW,
		SKY_VERSION_HALF_RES_MULTIVIEW,
		SKY_VERSION_QUARTER_RES_MULTIVIEW,

		SKY_VERSION_MAX
	};

	struct SkyPushConstant
	{
		float orientation[12];		 // 48 - 48
		float projection[4];		 // 16 - 64
		float position[3];			 // 12 - 76
		float time;					 // 4 - 80
		float border_size[2];		 // 8 - 88
		float luminance_multiplier;	 // 4 - 92
		float brightness_multiplier; // 4 - 96
		// 128 is the max size of a push constant. We can replace "pad" but we can't add any more.
	};

	using SkyShaderData = RendererRD::MaterialStorage::ShaderData;

	void _render_sky(RD::DrawListID p_list, float p_time, RID p_fb, PipelineCacheRD* p_pipeline,
		RID p_uniform_set, RID p_texture_set, const Projection& p_projection,
		const Basis& p_orientation, const Vector3& p_position, float p_luminance_multiplier,
		float p_brightness_modifier, float p_border_size = 0.0);

public:
	struct SkySceneUBO
	{
		float combined_reprojection[RendererSceneRender::MAX_RENDER_VIEWS][16];
		float view_inv_projections[RendererSceneRender::MAX_RENDER_VIEWS][16];
		float view_eye_offsets[RendererSceneRender::MAX_RENDER_VIEWS][4];
		uint32_t volumetric_fog_enabled;
		float volumetric_fog_inv_length;
		float volumetric_fog_detail_spread;
		float volumetric_fog_sky_affect;
		uint32_t fog_enabled;
		float fog_sky_affect;
		float fog_density;
		float fog_sun_scatter;
		float fog_light_color[3];
		float fog_aerial_perspective;
		float z_far;
		uint32_t directional_light_count;
		uint32_t fog_use_legacy_blending;
		uint32_t pad1;
	};

	SkySceneUBO sky_scene_state_ubo;
	uint32_t sky_scene_state_view_count = 1;
	Transform3D sky_scene_state_cam_transform;
	Projection sky_scene_state_cam_projection;
	SkyDirectionalLightData* sky_scene_state_directional_lights = nullptr;
	SkyDirectionalLightData* sky_scene_state_last_frame_directional_lights = nullptr;
	uint32_t sky_scene_state_max_directional_lights;
	uint32_t sky_scene_state_last_frame_directional_light_count;
	RID sky_scene_state_directional_light_buffer;
	RID sky_scene_state_uniform_set;
	RID sky_scene_state_uniform_buffer;
	RID sky_scene_state_fog_uniform_set;
	RID sky_scene_state_default_fog_uniform_set;
	RID sky_scene_state_fog_shader;
	RID sky_scene_state_fog_material;
	RID sky_scene_state_fog_only_texture_uniform_set;
	RID sky_scene_state_fog_only_texture_multiview_uniform_set;
	RID sky_scene_state_get_fog_only_texture_uniform_set(RID p_default_shader_rd, bool p_is_multiview);

	struct ReflectionData
	{
		using Mipmap = Pair<RID, RID>;
		using Layer = LocalVector<Mipmap>;

		RID radiance_base_octmap;
		RID downsampled_radiance_octmap;
		RID coefficient_buffer;

		bool dirty = true;
		float uv_border_size = 0.0; // Border size in UV space.

		LocalVector<Layer> layers;

		void clear_reflection_data();
		void update_reflection_data(int p_size, int p_mipmaps, bool p_use_array, RID p_base_oct,
			int p_base_layer, bool p_low_quality, int p_roughness_layers,
			RDC::DataFormat p_texture_format, float p_border_size);
		void create_reflection_fast_filter(bool p_use_arrays);
		void create_reflection_importance_sample(
			bool p_use_arrays, int p_base_layer, uint32_t p_sky_ggx_samples_quality);
		void update_reflection_mipmaps(int p_start, int p_end);
	};

	/* Sky shader */

	ShaderRD sky_shader{SkyShaderRD()};
	ShaderCompiler sky_shader_compiler;
	RID sky_shader_default_shader;
	RID sky_shader_default_material;
	RID sky_shader_default_shader_rd;
	RID sky_shader_default_multiview_shader_rd;
	RID sky_shader_get_default_shader_rd(bool p_is_multiview = false);

	using SkyMaterialData = RendererRD::MaterialStorage::TypedMaterialData<SkyShaderData>;

private:
	SkyMaterialData* _get_sky_material_data(RID p_env);

public:
	struct Sky
	{
		static inline const int REAL_TIME_SIZE = 256;
		static inline const int REAL_TIME_ROUGHNESS_LAYERS = 7;

		RID radiance;
		RID radiance_first_layer_slice;
		RID quarter_res_pass;
		RID quarter_res_framebuffer;
		Size2i screen_size;

		RID uniform_set;

		RID material;
		RID uniform_buffer;

		int radiance_size = REAL_TIME_SIZE;
		float uv_border_size = 0.0; // Border size in UV space.

		RSE::SkyMode mode = RSE::SKY_MODE_AUTOMATIC;
		RSE::SkyMode internal_mode = RSE::SKY_MODE_INCREMENTAL; // When using SKY_MODE_AUTOMATIC,
																// this is the mode used internally.

		ReflectionData reflection;
		bool dirty = false;
		int processing_layer = 0;
		Sky* dirty_list = nullptr;
		float baked_exposure = 1.0;

		// State to track when radiance octmap needs updating.
		SkyMaterialData* prev_material_data = nullptr;
		Vector3 prev_position;
		float prev_time;
		float prev_fog_aerial_perspective = 0.0;
		Color prev_fog_light_color;
		float prev_fog_sun_scatter = 0.0;
		bool prev_fog_enabled = false;
		float prev_fog_density = 0.0;
		float prev_fog_sky_affect = 0.0;
		float prev_fog_light_energy = 0.0;

		void free_radiance();

		void free();

		RID get_textures(SkyTextureSetVersion p_version, RID p_default_shader_rd,
			bool p_is_multiview, Ref<RenderSceneBuffersRD> p_render_buffers);
		bool set_radiance_size(int p_radiance_size);
		int get_radiance_size() const;
		bool set_mode(RSE::SkyMode p_mode);
		bool set_material(RID p_material);
		Ref<Image> bake_panorama(float p_energy, int p_roughness_layers, const Size2i& p_size);
	};

	uint32_t sky_ggx_samples_quality;
	bool sky_use_octmap_array;

	Sky* dirty_sky_list = nullptr;
	mutable RID_Owner<Sky, true> sky_owner;
	int roughness_layers;

	RendererRD::MaterialStorage::ShaderData* _create_sky_shader_func();
	static RendererRD::MaterialStorage::ShaderData* _create_sky_shader_funcs();

	RendererRD::MaterialStorage::MaterialData* _create_sky_material_func(SkyShaderData* p_shader);
	static RendererRD::MaterialStorage::MaterialData* _create_sky_material_funcs(
		RendererRD::MaterialStorage::ShaderData* p_shader);

	SkyRD();
	void init();
	void set_texture_format(RDC::DataFormat p_texture_format);
	~SkyRD();

	void setup_sky(const RenderDataRD* p_render_data, const Size2i p_screen_size);
	void update_radiance_buffers(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_env,
		const Vector3& p_global_pos, double p_time, float p_luminance_multiplier = 1.0,
		float p_brightness_multiplier = 1.0);
	void update_res_buffers(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_env, double p_time,
		float p_luminance_multiplier = 1.0, float p_brightness_multiplier = 1.0);
	void draw_sky(RD::DrawListID p_draw_list, Ref<RenderSceneBuffersRD> p_render_buffers, RID p_env,
		RID p_fb, double p_time, float p_luminance_multiplier = 1.0,
		float p_brightness_multiplier = 1.0);

	void invalidate_sky(Sky* p_sky);
	void update_dirty_skys();

	RID sky_get_material(RID p_sky) const;
	RID sky_get_radiance_texture_rd(RID p_sky) const;
	float sky_get_baked_exposure(RID p_sky) const;

	RID allocate_sky_rid();
	void initialize_sky_rid(RID p_rid);
	Sky* get_sky(RID p_sky) const;
	void free_sky(RID p_sky);
	void sky_set_radiance_size(RID p_sky, int p_radiance_size);
	int sky_get_radiance_size(RID p_sky) const;
	void sky_set_mode(RID p_sky, RSE::SkyMode p_mode);
	void sky_set_material(RID p_sky, RID p_material);
	Ref<Image> sky_bake_panorama(
		RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size);
	float sky_get_uv_border_size(RID p_sky);
};

} // namespace RendererRD

#define RB_SCOPE_GI SNAME("rbgi")
#define RB_SCOPE_SDFGI SNAME("sdfgi")

#define RB_TEX_AMBIENT SNAME("ambient")
#define RB_TEX_REFLECTION SNAME("reflection")

class RenderDataRD;
class RenderSceneBuffersRD;
class RendererSceneRenderRD;

namespace RendererRD
{

class GI final
{
public:
	GI() = delete;
	~GI() = delete;
	GI(const GI&) = delete;
	GI& operator=(const GI&) = delete;

	/* VOXEL GI STORAGE */

	struct VoxelGI
	{
		RID octree_buffer;
		RID data_buffer;
		RID sdf_texture;

		uint32_t octree_buffer_size = 0;
		uint32_t data_buffer_size = 0;

		Vector<int> level_counts;

		int cell_count = 0;

		Transform3D to_cell_xform;
		AABB bounds;
		Vector3i octree_size;

		float dynamic_range = 2.0;
		float energy = 1.0;
		float baked_exposure = 1.0;
		float bias = 1.4;
		float normal_bias = 0.0;
		float propagation = 0.5;
		bool interior = false;
		bool use_two_bounces = true;

		uint32_t version = 1;
		uint32_t data_version = 1;

		Dependency dependency;
	};

	/* VOXEL_GI INSTANCE */

	struct VoxelGIInstance
	{
		RID probe;
		RID texture;
		RID write_buffer;

		using Mipmap = Pair<uint32_t, uint32_t>;

		Vector<Mipmap> mipmaps;


		int slot = -1;
		uint32_t last_probe_version = 0;
		uint32_t last_probe_data_version = 0;

		uint32_t render_index = 0;

		bool has_dynamic_object_data = false;

		Transform3D transform;

		void update(bool p_update_light_instances, const Vector<RID>& p_light_instances,
			const PagedArray<RenderGeometryInstance*>& p_dynamic_objects);
		void debug(RD::DrawListID p_draw_list, RID p_framebuffer,
			const Projection& p_camera_with_transform, bool p_lighting, bool p_emission,
			float p_alpha);
		void free_resources();
	};

private:
	static inline bool _initialized = false;

	/* VOXEL GI STORAGE */

	static inline RID_Owner<VoxelGI, true> voxel_gi_owner;

	/* VOXEL_GI INSTANCE */

	static inline RID_Owner<VoxelGIInstance> voxel_gi_instance_owner;


	static inline uint32_t voxel_gi_max_lights = 32;
	static inline RID voxel_gi_lights_uniform;

	enum
	{
		VOXEL_GI_SHADER_VERSION_COMPUTE_LIGHT,
		VOXEL_GI_SHADER_VERSION_COMPUTE_SECOND_BOUNCE,
		VOXEL_GI_SHADER_VERSION_COMPUTE_MIPMAP,
		VOXEL_GI_SHADER_VERSION_WRITE_TEXTURE,
		VOXEL_GI_SHADER_VERSION_DYNAMIC_OBJECT_LIGHTING,
		VOXEL_GI_SHADER_VERSION_DYNAMIC_SHRINK_WRITE,
		VOXEL_GI_SHADER_VERSION_DYNAMIC_SHRINK_PLOT,
		VOXEL_GI_SHADER_VERSION_DYNAMIC_SHRINK_WRITE_PLOT,
		VOXEL_GI_SHADER_VERSION_MAX
	};

	static inline ShaderRD voxel_gi_shader{VoxelGiShaderRD()};
	static inline RID voxel_gi_lighting_shader_version;
	static inline RID voxel_gi_lighting_shader_version_shaders[VOXEL_GI_SHADER_VERSION_MAX];
	static inline PipelineDeferredRD
		voxel_gi_lighting_shader_version_pipelines[VOXEL_GI_SHADER_VERSION_MAX];

	enum
	{
		VOXEL_GI_DEBUG_COLOR,
		VOXEL_GI_DEBUG_LIGHT,
		VOXEL_GI_DEBUG_EMISSION,
		VOXEL_GI_DEBUG_LIGHT_FULL,
		VOXEL_GI_DEBUG_MAX
	};

	struct VoxelGIDebugPushConstant
	{
		float projection[16];
		uint32_t cell_offset;
		float dynamic_range;
		float alpha;
		uint32_t level;
		int32_t bounds[3];
		uint32_t pad;
	};

	static inline ShaderRD voxel_gi_debug_shader{VoxelGiDebugShaderRD()};
	static inline RID voxel_gi_debug_shader_version;
	static inline RID voxel_gi_debug_shader_version_shaders[VOXEL_GI_DEBUG_MAX];
	static inline PipelineCacheRD voxel_gi_debug_shader_version_pipelines[VOXEL_GI_DEBUG_MAX];
	static inline RID voxel_gi_debug_uniform_set;

	/* SDFGI */

	enum SDFGIPreprocessShaderVersion
	{
		PRE_PROCESS_SCROLL,
		PRE_PROCESS_SCROLL_OCCLUSION,
		PRE_PROCESS_JUMP_FLOOD_INITIALIZE,
		PRE_PROCESS_JUMP_FLOOD_INITIALIZE_HALF,
		PRE_PROCESS_JUMP_FLOOD,
		PRE_PROCESS_JUMP_FLOOD_OPTIMIZED,
		PRE_PROCESS_JUMP_FLOOD_UPSCALE,
		PRE_PROCESS_OCCLUSION,
		PRE_PROCESS_STORE,
		PRE_PROCESS_MAX
	};

	enum ProbeDebugMode
	{
		PROBE_DEBUG_PROBES,
		PROBE_DEBUG_PROBES_MULTIVIEW,
		PROBE_DEBUG_VISIBILITY,
		PROBE_DEBUG_VISIBILITY_MULTIVIEW,
		PROBE_DEBUG_MAX
	};


	enum
	{
		DIRECT_LIGHT_MODE_STATIC,
		DIRECT_LIGHT_MODE_DYNAMIC,
		DIRECT_LIGHT_MODE_MAX,
		INTEGRATE_MODE_PROCESS = 0,
		INTEGRATE_MODE_STORE,
		INTEGRATE_MODE_SCROLL,
		INTEGRATE_MODE_SCROLL_STORE,
		INTEGRATE_MODE_MAX
	};

	static inline ShaderRD sdfgi_shader_preprocess{SdfgiPreprocessShaderRD()};
	static inline RID sdfgi_shader_preprocess_shader;
	static inline PipelineDeferredRD sdfgi_shader_preprocess_pipeline[PRE_PROCESS_MAX];
	static inline ShaderRD sdfgi_shader_debug{SdfgiDebugShaderRD()};
	static inline RID sdfgi_shader_debug_shader;
	static inline RID sdfgi_shader_debug_shader_version;
	static inline PipelineDeferredRD sdfgi_shader_debug_pipeline;
	static inline ShaderRD sdfgi_shader_debug_probes{SdfgiDebugProbesShaderRD()};
	static inline RID sdfgi_shader_debug_probes_shader;
	static inline RID sdfgi_shader_debug_probes_shader_version;
	static inline PipelineCacheRD sdfgi_shader_debug_probes_pipeline[PROBE_DEBUG_MAX];
	static inline ShaderRD sdfgi_shader_direct_light{SdfgiDirectLightShaderRD()};
	static inline RID sdfgi_shader_direct_light_shader;
	static inline PipelineDeferredRD sdfgi_shader_direct_light_pipeline[DIRECT_LIGHT_MODE_MAX];
	static inline ShaderRD sdfgi_shader_integrate{SdfgiIntegrateShaderRD()};
	static inline RID sdfgi_shader_integrate_shader;
	static inline PipelineDeferredRD sdfgi_shader_integrate_pipeline[INTEGRATE_MODE_MAX];
	static inline RID sdfgi_shader_integrate_default_sky_uniform_set;

public:
	static bool is_initialized() { return _initialized; }

	static bool free(RID p_rid);

	/* GI */

	enum
	{
		MAX_VOXEL_GI_INSTANCES = 8
	};

	class RenderBuffersGI final : public RefCounted
	{
	private:
		RID voxel_gi_buffer;

	public:
		RID voxel_gi_textures[MAX_VOXEL_GI_INSTANCES];

		RID full_buffer;
		RID full_dispatch;
		RID full_mask;

		bool using_half_size_gi = false;

		RID uniform_set[RendererSceneRender::MAX_RENDER_VIEWS];
		RID scene_data_ubo;

		RID get_voxel_gi_buffer();

		void configure(RenderSceneBuffersRD* p_render_buffers) {}

		void free_data();
	};

	/* VOXEL GI API */

	static bool owns_voxel_gi(RID p_rid) { return voxel_gi_owner.owns(p_rid); }

	static RID voxel_gi_allocate();
	static void voxel_gi_free(RID p_voxel_gi);
	static void voxel_gi_initialize(RID p_voxel_gi);

	static void voxel_gi_allocate_data(RID p_voxel_gi, const Transform3D& p_to_cell_xform,
		const AABB& p_aabb, const Vector3i& p_octree_size, const Vector<uint8_t>& p_octree_cells,
		const Vector<uint8_t>& p_data_cells, const Vector<uint8_t>& p_distance_field,
		const Vector<int>& p_level_counts);

	static AABB voxel_gi_get_bounds(RID p_voxel_gi);
	static Vector3i voxel_gi_get_octree_size(RID p_voxel_gi);
	static Vector<uint8_t> voxel_gi_get_octree_cells(RID p_voxel_gi);
	static Vector<uint8_t> voxel_gi_get_data_cells(RID p_voxel_gi);
	static Vector<uint8_t> voxel_gi_get_distance_field(RID p_voxel_gi);

	static Vector<int> voxel_gi_get_level_counts(RID p_voxel_gi);
	static Transform3D voxel_gi_get_to_cell_xform(RID p_voxel_gi);

	static void voxel_gi_set_dynamic_range(RID p_voxel_gi, float p_range);
	static float voxel_gi_get_dynamic_range(RID p_voxel_gi);

	static void voxel_gi_set_propagation(RID p_voxel_gi, float p_range);
	static float voxel_gi_get_propagation(RID p_voxel_gi);

	static void voxel_gi_set_energy(RID p_voxel_gi, float p_energy);
	static float voxel_gi_get_energy(RID p_voxel_gi);

	static void voxel_gi_set_baked_exposure_normalization(RID p_voxel_gi, float p_baked_exposure);
	static float voxel_gi_get_baked_exposure_normalization(RID p_voxel_gi);

	static void voxel_gi_set_bias(RID p_voxel_gi, float p_bias);
	static float voxel_gi_get_bias(RID p_voxel_gi);

	static void voxel_gi_set_normal_bias(RID p_voxel_gi, float p_range);
	static float voxel_gi_get_normal_bias(RID p_voxel_gi);

	static void voxel_gi_set_interior(RID p_voxel_gi, bool p_enable);
	static bool voxel_gi_is_interior(RID p_voxel_gi);

	static void voxel_gi_set_use_two_bounces(RID p_voxel_gi, bool p_enable);
	static bool voxel_gi_is_using_two_bounces(RID p_voxel_gi);

	static uint32_t voxel_gi_get_version(RID p_probe);
	static uint32_t voxel_gi_get_data_version(RID p_probe);

	static RID voxel_gi_get_octree_buffer(RID p_voxel_gi);
	static RID voxel_gi_get_data_buffer(RID p_voxel_gi);

	static RID voxel_gi_get_sdf_texture(RID p_voxel_gi);

	static Dependency* voxel_gi_get_dependency(RID p_voxel_gi);

	/* VOXEL_GI INSTANCE */

	static _FORCE_INLINE_ RID voxel_gi_instance_get_texture(RID p_probe)
	{
		VoxelGIInstance* voxel_gi = voxel_gi_instance_owner.get_or_null(p_probe);
		ERR_FAIL_NULL_V(voxel_gi, RID());
		return voxel_gi->texture;
	}

	static _FORCE_INLINE_ void voxel_gi_instance_set_render_index(RID p_probe, uint32_t p_index)
	{
		VoxelGIInstance* voxel_gi = voxel_gi_instance_owner.get_or_null(p_probe);
		ERR_FAIL_NULL(voxel_gi);

		voxel_gi->render_index = p_index;
	}

	static bool voxel_gi_instance_owns(RID p_rid) { return voxel_gi_instance_owner.owns(p_rid); }

	static void voxel_gi_instance_free(RID p_rid);

	static inline RSE::VoxelGIQuality voxel_gi_quality = RSE::VOXEL_GI_QUALITY_LOW;

	/* SDFGI */

	class SDFGI final : public RefCounted
	{
	public:
		enum
		{
			MAX_CASCADES = 8,
			CASCADE_SIZE = 128,
			PROBE_DIVISOR = 16,
			ANISOTROPY_SIZE = 6,
			MAX_DYNAMIC_LIGHTS = 128,
			MAX_STATIC_LIGHTS = 1024,
			LIGHTPROBE_OCT_SIZE = 6,
			SH_SIZE = 16
		};

		struct Cascade
		{
			struct UBO
			{
				float offset[3];
				float to_cell;
				int32_t probe_offset[3];
				uint32_t pad;
				float pad2[4];
			};

			RID sdf_tex;
			RID light_tex;
			RID light_aniso_0_tex;
			RID light_aniso_1_tex;

			RID light_data;
			RID light_aniso_0_data;
			RID light_aniso_1_data;


			RID solid_cell_dispatch_buffer_storage;
			RID solid_cell_dispatch_buffer_call;
			RID solid_cell_buffer;

			RID lightprobe_history_tex;
			RID lightprobe_average_tex;

			float cell_size;
			Vector3i position;

			static const Vector3i DIRTY_ALL;
			Vector3i dirty_regions;

			RID sdf_store_uniform_set;
			RID sdf_direct_light_static_uniform_set;
			RID sdf_direct_light_dynamic_uniform_set;
			RID scroll_uniform_set;
			RID scroll_occlusion_uniform_set;
			RID integrate_uniform_set;
			RID lights_buffer;

			float baked_exposure_normalization = 1.0;

			bool all_dynamic_lights_dirty = true;
		};

		RID render_albedo;
		RID render_emission;
		RID render_emission_aniso;
		RID render_occlusion[8];
		RID render_geom_facing;

		RID render_sdf[2];
		RID render_sdf_half[2];

		RID sdf_initialize_uniform_set;
		RID sdf_initialize_half_uniform_set;
		RID jump_flood_uniform_set[2];
		RID jump_flood_half_uniform_set[2];
		RID sdf_upscale_uniform_set;
		int upscale_jfa_uniform_set_index;
		RID occlusion_uniform_set;

		uint32_t cascade_size = 128;

		LocalVector<Cascade> cascades;

		RID lightprobe_texture;
		RID lightprobe_data;
		RID occlusion_texture;
		RID occlusion_data;
		RID ambient_texture;

		RID lightprobe_history_scroll;
		RID lightprobe_average_scroll;

		uint32_t history_size = 0;
		float solid_cell_ratio = 0;
		uint32_t solid_cell_count = 0;

		int num_cascades = 6;
		float min_cell_size = 0;
		uint32_t probe_axis_count = 0;

		RID debug_uniform_set[RendererSceneRender::MAX_RENDER_VIEWS];
		RID debug_probes_scene_data_ubo;
		RID debug_probes_uniform_set;
		RID cascades_ubo;

		bool uses_occlusion = false;
		float bounce_feedback = 0.5;
		bool reads_sky = true;
		float energy = 1.0;
		float normal_bias = 1.1;
		float probe_bias = 1.1;
		RSE::EnvironmentSDFGIYScale y_scale_mode = RSE::ENV_SDFGI_Y_SCALE_75_PERCENT;

		float y_mult = 1.0;

		uint32_t version = 0;
		uint32_t render_pass = 0;

		int32_t cascade_dynamic_light_count[SDFGI::MAX_CASCADES];
		RID integrate_sky_uniform_set;

		void configure(RenderSceneBuffersRD* p_render_buffers) {}

		void free_data();
		~SDFGI();

		void create(RID p_env, const Vector3& p_world_position, uint32_t p_requested_history_size);
		void update(RID p_env, const Vector3& p_world_position);
		void update_light();
		void update_probes(RID p_env, RendererRD::SkyRD::Sky* p_sky);
		void store_probes();
		int get_pending_region_data(
			int p_region, Vector3i& r_local_offset, Vector3i& r_local_size, AABB& r_bounds) const;
		void update_cascades();

		void debug_draw(uint32_t p_view_count, const Projection* p_projections,
			const Transform3D& p_transform, int p_width, int p_height, RID p_render_target,
			RID p_texture, const Vector<RID>& p_texture_views);
		void debug_probes(RID p_framebuffer, const uint32_t p_view_count,
			const Projection* p_camera_with_transforms);

		void pre_process_gi(const Transform3D& p_transform, RenderDataRD* p_render_data);
		void render_region(Ref<RenderSceneBuffersRD> p_render_buffers, int p_region,
			const PagedArray<RenderGeometryInstance*>& p_instances, float p_exposure_normalization);
		void render_static_lights(RenderDataRD* p_render_data,
			Ref<RenderSceneBuffersRD> p_render_buffers, uint32_t p_cascade_count,
			const uint32_t* p_cascade_indices,
			const PagedArray<RID>* p_positional_light_cull_result);
	};

	static inline RSE::EnvironmentSDFGIRayCount sdfgi_ray_count = RSE::ENV_SDFGI_RAY_COUNT_16;
	static inline RSE::EnvironmentSDFGIFramesToConverge sdfgi_frames_to_converge =
		RSE::ENV_SDFGI_CONVERGE_IN_30_FRAMES;
	static inline RSE::EnvironmentSDFGIFramesToUpdateLight sdfgi_frames_to_update_light =
		RSE::ENV_SDFGI_UPDATE_LIGHT_IN_4_FRAMES;

	static inline float sdfgi_solid_cell_ratio = 0.25;
	static inline Vector3 sdfgi_debug_probe_pos;
	static inline Vector3 sdfgi_debug_probe_dir;
	static inline bool sdfgi_debug_probe_enabled = false;
	static inline Vector3i sdfgi_debug_probe_index;
	static inline uint32_t sdfgi_current_version = 0;

	/* SDFGI UPDATE */

	static int sdfgi_get_lightprobe_octahedron_size() { return SDFGI::LIGHTPROBE_OCT_SIZE; }

static void sdfgi_reset();

	struct SDFGIData
	{
		float grid_size[3];
		uint32_t max_cascades;

		uint32_t use_occlusion;
		int32_t probe_axis_size;
		float probe_to_uvw;
		float normal_bias;

		float lightprobe_tex_pixel_size[3];
		float energy;

		float lightprobe_uv_offset[3];
		float y_mult;

		float occlusion_clamp[3];
		uint32_t pad3;

		float occlusion_renormalize[3];
		uint32_t pad4;

		float cascade_probe_size[3];
		uint32_t pad5;

		struct ProbeCascadeData
		{
			float position[3];
			float to_probe;
			int32_t probe_world_offset[3];
			float to_cell;
			float pad[3];
			float exposure_normalization;
		};

		ProbeCascadeData cascades[SDFGI::MAX_CASCADES];
	};

	struct VoxelGIData
	{
		float xform[16];
		float bounds[3];
		float dynamic_range;

		float bias;
		float normal_bias;
		uint32_t blend_ambient;
		uint32_t mipmaps;

		float pad[3];
		float exposure_normalization;
	};



	static inline RID sdfgi_ubo;

	enum Group
	{
		GROUP_NORMAL,
		GROUP_VRS,
	};

	enum Mode
	{
		MODE_VOXEL_GI,
		MODE_VOXEL_GI_WITHOUT_SAMPLER,
		MODE_SDFGI,
		MODE_COMBINED,
		MODE_COMBINED_WITHOUT_SAMPLER,
		MODE_MAX
	};

	enum ShaderSpecializations
	{
		SHADER_SPECIALIZATION_HALF_RES = 1 << 0,
		SHADER_SPECIALIZATION_USE_FULL_PROJECTION_MATRIX = 1 << 1,
		SHADER_SPECIALIZATION_USE_VRS = 1 << 2,
		SHADER_SPECIALIZATION_VARIATIONS = 8,
	};

	static inline RID default_voxel_gi_buffer;

	static inline bool half_resolution = false;
	static inline ShaderRD shader{GiShaderRD()};
	static inline RID shader_version;
	static inline PipelineDeferredRD pipelines[SHADER_SPECIALIZATION_VARIATIONS][MODE_MAX];

	static void initialize(RendererRD::SkyRD* p_sky = nullptr);
	// static void initialize();
	static void finalize();

	static void init(RendererRD::SkyRD* p_sky);
	static void free();

	static Ref<SDFGI> create_sdfgi(
		RID p_env, const Vector3& p_world_position, uint32_t p_requested_history_size);

	static void setup_voxel_gi_instances(RenderDataRD* p_render_data,
		Ref<RenderSceneBuffersRD> p_render_buffers, const Transform3D& p_transform,
		const PagedArray<RID>& p_voxel_gi_instances, uint32_t& r_voxel_gi_instances_used);
	static void process_gi(Ref<RenderSceneBuffersRD> p_render_buffers,
		const RID* p_normal_roughness_slices, RID p_voxel_gi_buffer, RID p_environment,
		uint32_t p_view_count, const Projection* p_projections, const Vector3* p_eye_offsets,
		const Transform3D& p_cam_transform, const PagedArray<RID>& p_voxel_gi_instances);

	static RID voxel_gi_instance_create(RID p_base);
	static void voxel_gi_instance_set_transform_to_data(RID p_probe, const Transform3D& p_xform);
	static bool voxel_gi_needs_update(RID p_probe);
	static void voxel_gi_update(RID p_probe, bool p_update_light_instances,
		const Vector<RID>& p_light_instances,
		const PagedArray<RenderGeometryInstance*>& p_dynamic_objects);
	static void debug_voxel_gi(RID p_voxel_gi, RD::DrawListID p_draw_list, RID p_framebuffer,
		const Projection& p_camera_with_transform, bool p_lighting, bool p_emission, float p_alpha);

	static void enable_vrs_shader_group();
};

} // namespace RendererRD

#define RB_SCOPE_FOG SNAME("Fog")

class ClusterBuilderRD;

namespace RendererRD
{

class Fog final
{
public:
	Fog() = delete;
	~Fog() = delete;
	Fog(const Fog&) = delete;
	Fog& operator=(const Fog&) = delete;

	/* FOG VOLUMES */

	using FogVolume = Pair<Pair<RID, Vector3>, Pair<RSE::FogVolumeShape, Dependency>>;

	using FogVolumeInstance = Pair<Pair<RID, Transform3D>, bool>;

	/* Volumetric Fog */
	enum ShaderGroup
	{
		SHADER_GROUP_BASE,
		SHADER_GROUP_NO_ATOMICS,
		SHADER_GROUP_VULKAN_MEMORY_MODEL,
		SHADER_GROUP_VULKAN_MEMORY_MODEL_NO_ATOMICS,
	};

	enum FogSet
	{
		FOG_SET_BASE,
		FOG_SET_UNIFORMS,
		FOG_SET_MATERIAL,
		FOG_SET_MAX,
	};

	enum
	{
		VOLUMETRIC_FOG_PROCESS_SHADER_DENSITY,
		VOLUMETRIC_FOG_PROCESS_SHADER_DENSITY_WITH_SDFGI,
		VOLUMETRIC_FOG_PROCESS_SHADER_FILTER,
		VOLUMETRIC_FOG_PROCESS_SHADER_FOG,
		VOLUMETRIC_FOG_PROCESS_SHADER_COPY,
		VOLUMETRIC_FOG_PROCESS_SHADER_MAX,
	};

	static inline ShaderCompiler volumetric_fog_compiler;
	static inline ShaderRD volumetric_fog_shader{VolumetricFogShaderRD()};
	static inline RID volumetric_fog_volume_ubo;
	static inline RID volumetric_fog_default_shader;
	static inline RID volumetric_fog_default_material;
	static inline RID volumetric_fog_default_shader_rd;
	static inline RID volumetric_fog_base_uniform_set;
	static inline RID volumetric_fog_params_ubo;
	static inline ShaderRD volumetric_fog_process_shader{VolumetricFogProcessShaderRD()};
	static inline RID volumetric_fog_process_shader_version;
	static inline PipelineDeferredRD volumetric_fog_process_pipelines[VOLUMETRIC_FOG_PROCESS_SHADER_MAX];

	using FogShaderData = RendererRD::MaterialStorage::ShaderData;

	using FogMaterialData = RendererRD::MaterialStorage::TypedMaterialData<FogShaderData>;

	/* Volumetric FOG Render Buffer Data */
	class VolumetricFog final : public RefCounted
	{
	public:
		enum
		{
			MAX_TEMPORAL_FRAMES = 16
		};

		uint32_t width = 0;
		uint32_t height = 0;
		uint32_t depth = 0;

		float length;
		float spread;

		RID light_density_map;
		RID prev_light_density_map;
		RID fog_map;
		RID density_map;
		RID light_map;
		RID emissive_map;

		RID fog_uniform_set;
		RID copy_uniform_set;

		RID gi_dependent_sets_process_uniform_set_density;
		RID gi_dependent_sets_process_uniform_set;
		RID gi_dependent_sets_process_uniform_set2;

		RID sdfgi_uniform_set;
		RID sky_uniform_set;

		int last_shadow_filter = -1;

		RDC::UniformType atomic_type = RDC::UNIFORM_TYPE_IMAGE;

		void configure(RenderSceneBuffersRD* p_render_buffers) {}

		void free_data() {}

		bool sync_gi_dependent_sets_validity(bool p_ensure_freed = false);

		void init(const Vector3i& fog_size, RID p_sky_shader);
		~VolumetricFog();
	};

	using VolumetricFogSettings = std::tuple<Vector2i, double, bool, uint32_t, bool, RID, RID, RID, RID, RID, RID, RID, RID, RID, Ref<VolumetricFog>, ClusterBuilderRD*, Ref<GI::SDFGI>, Ref<GI::RenderBuffersGI>, RID, SkyRD*>;

private:
	static inline bool _initialized = false;

	static int _get_fog_shader_group();
	static int _get_fog_variant();
	static int _get_fog_process_variant(int p_idx);

	/* FOG VOLUMES */

	static inline RID_Owner<FogVolume, true> fog_volume_owner;
	static inline RID_Owner<FogVolumeInstance> fog_volume_instance_owner;

	static constexpr int SAMPLERS_BINDING_FIRST_INDEX = 3;


	static Vector3i _point_get_position_in_froxel_volume(const Vector3& p_point, float fog_end,
		const Vector2& fog_near_size, const Vector2& fog_far_size,
		float volumetric_fog_detail_spread, const Vector3& fog_size,
		const Transform3D& p_cam_transform);

	static RendererRD::MaterialStorage::ShaderData* _create_fog_shader_func();
	static RendererRD::MaterialStorage::ShaderData* _create_fog_shader_funcs();

	static RendererRD::MaterialStorage::MaterialData* _create_fog_material_func(
		FogShaderData* p_shader);
	static RendererRD::MaterialStorage::MaterialData* _create_fog_material_funcs(
		RendererRD::MaterialStorage::ShaderData* p_shader);

public:
	static void initialize();
	static void finalize();

	static bool is_initialized() { return _initialized; }

	static bool free(RID p_rid);

	/* FOG VOLUMES */

	static bool owns_fog_volume(RID p_rid)
	{
		if (!_initialized) {
			return false;
		}
		return fog_volume_owner.owns(p_rid);
	}

	static RID fog_volume_allocate();
	static void fog_volume_initialize(RID p_rid);
	static void fog_volume_free(RID p_rid);
	static Dependency* fog_volume_get_dependency(RID p_fog_volume);

	static void fog_volume_set_shape(RID p_fog_volume, RSE::FogVolumeShape p_shape);
	static void fog_volume_set_size(RID p_fog_volume, const Vector3& p_size);
	static void fog_volume_set_material(RID p_fog_volume, RID p_material);
	static RSE::FogVolumeShape fog_volume_get_shape(RID p_fog_volume);
	static RID fog_volume_get_material(RID p_fog_volume);
	static AABB fog_volume_get_aabb(RID p_fog_volume);
	static Vector3 fog_volume_get_size(RID p_fog_volume);

	/* FOG VOLUMES INSTANCE */

	static bool owns_fog_volume_instance(RID p_rid)
	{
		if (!_initialized) {
			return false;
		}
		return fog_volume_instance_owner.owns(p_rid);
	}

	static RID fog_volume_instance_create(RID p_fog_volume);
	static void fog_instance_free(RID p_rid);

	static void fog_volume_instance_set_transform(
		RID p_fog_volume_instance, const Transform3D& p_transform)
	{
		Fog::FogVolumeInstance* fvi = fog_volume_instance_owner.get_or_null(p_fog_volume_instance);
		ERR_FAIL_NULL(fvi);
		fvi->first.second = p_transform;
	}

	static void fog_volume_instance_set_active(RID p_fog_volume_instance, bool p_active)
	{
		Fog::FogVolumeInstance* fvi = fog_volume_instance_owner.get_or_null(p_fog_volume_instance);
		ERR_FAIL_NULL(fvi);
		fvi->second = p_active;
	}

	static RID fog_volume_instance_get_volume(RID p_fog_volume_instance)
	{
		Fog::FogVolumeInstance* fvi = fog_volume_instance_owner.get_or_null(p_fog_volume_instance);
		ERR_FAIL_NULL_V(fvi, RID());
		return fvi->first.first;
	}

	static Vector3 fog_volume_instance_get_position(RID p_fog_volume_instance)
	{
		Fog::FogVolumeInstance* fvi = fog_volume_instance_owner.get_or_null(p_fog_volume_instance);
		ERR_FAIL_NULL_V(fvi, Vector3());
		return fvi->first.second.get_origin();
	}

	/* Volumetric FOG API */

	static void init_fog_shader(uint32_t p_max_directional_lights, int p_roughness_layers,
		bool p_is_using_radiance_octmap_array);
	static void free_fog_shader();

	static void volumetric_fog_update(const VolumetricFogSettings& p_settings,
		const Projection& p_cam_projection, const Transform3D& p_cam_transform,
		const Transform3D& p_prev_cam_inv_transform, RID p_shadow_atlas,
		int p_directional_light_count, bool p_use_directional_shadows, int p_positional_light_count,
		int p_voxel_gi_count, const PagedArray<RID>& p_fog_volumes);
};

} // namespace RendererRD

#include "core/io/ip.h"

#include "core/io/ip.h"

#include "main/splash.gen.h"

class RenderSceneBuffersRD;

namespace RendererRD
{

namespace CopyEffects
{
	enum RasterEffects
	{
		RASTER_EFFECT_COPY = 1 << 0,
		RASTER_EFFECT_GAUSSIAN_BLUR = 1 << 1,
		RASTER_EFFECT_OCTMAP = 1 << 2,
	};
	enum BlurRasterMode
	{
		BLUR_MIPMAP,
		BLUR_MODE_GAUSSIAN_BLUR,
		BLUR_MODE_GAUSSIAN_GLOW_GATHER,
		BLUR_MODE_GAUSSIAN_GLOW_DOWNSAMPLE,
		BLUR_MODE_GAUSSIAN_GLOW_UPSAMPLE,
		BLUR_MODE_COPY,
		BLUR_MODE_SET_COLOR,
		BLUR_MODE_MAX
	};

	enum
	{
		BLUR_FLAG_USE_ORTHOGONAL_PROJECTION = (1 << 1),
	};

	enum CopyMode
	{
		COPY_MODE_GAUSSIAN_COPY,
		COPY_MODE_GAUSSIAN_COPY_8BIT,
		COPY_MODE_GAUSSIAN_GLOW,
		COPY_MODE_GAUSSIAN_GLOW_AUTO_EXPOSURE,
		COPY_MODE_SIMPLY_COPY,
		COPY_MODE_SIMPLY_COPY_8BIT,
		COPY_MODE_SIMPLY_COPY_DEPTH,
		COPY_MODE_SET_COLOR,
		COPY_MODE_SET_COLOR_8BIT,
		COPY_MODE_MIPMAP,
		COPY_MODE_LINEARIZE_DEPTH,
		COPY_MODE_OCTMAP_TO_PANORAMA,
		COPY_MODE_OCTMAP_ARRAY_TO_PANORAMA,
		COPY_MODE_MAX,
	};

	enum
	{
		COPY_FLAG_HORIZONTAL = (1 << 0),
		COPY_FLAG_USE_COPY_SECTION = (1 << 1),
		COPY_FLAG_USE_ORTHOGONAL_PROJECTION = (1 << 2),
		COPY_FLAG_DOF_NEAR_FIRST_TAP = (1 << 3),
		COPY_FLAG_GLOW_FIRST_PASS = (1 << 4),
		COPY_FLAG_FLIP_Y = (1 << 5),
		COPY_FLAG_FORCE_LUMINANCE = (1 << 6),
		COPY_FLAG_ALL_SOURCE = (1 << 7),
		COPY_FLAG_ALPHA_TO_ONE = (1 << 8),
		COPY_FLAG_SANITIZE_INF_NAN = (1 << 9),
	};

	enum CopyToFBMode
	{
		COPY_TO_FB_COPY,
		COPY_TO_FB_COPY_PANORAMA_TO_DP,
		COPY_TO_FB_COPY2,
		COPY_TO_FB_SET_COLOR,
		COPY_TO_FB_MULTIVIEW,
		COPY_TO_FB_MULTIVIEW_WITH_DEPTH,
		COPY_TO_FB_MAX,
	};

	enum CopyToFBFlags
	{
		COPY_TO_FB_FLAG_FLIP_Y = (1 << 0),
		COPY_TO_FB_FLAG_USE_SECTION = (1 << 1),
		COPY_TO_FB_FLAG_FORCE_LUMINANCE = (1 << 2),
		COPY_TO_FB_FLAG_ALPHA_TO_ZERO = (1 << 3),
		COPY_TO_FB_FLAG_SRGB = (1 << 4),
		COPY_TO_FB_FLAG_ALPHA_TO_ONE = (1 << 5),
		COPY_TO_FB_FLAG_LINEAR = (1 << 6),
		COPY_TO_FB_FLAG_NORMAL = (1 << 7),
		COPY_TO_FB_FLAG_USE_SRC_SECTION = (1 << 8),
	};

	enum OctmapDownsamplerMode
	{
		DOWNSAMPLER_MODE_FLAG_RGB10_A2 = (1 << 0),
		DOWNSAMPLER_MODE_COMPUTE_MAX = (DOWNSAMPLER_MODE_FLAG_RGB10_A2 + 1),
		DOWNSAMPLER_MODE_RASTER_MAX = 1,
	};

	enum OctmapFilterMode
	{
		FILTER_MODE_FLAG_HIGH_QUALITY = (1 << 0),
		FILTER_MODE_FLAG_ARRAY = (1 << 1),
		FILTER_MODE_FLAG_RGB10_A2 = (1 << 2),
		FILTER_MODE_COMPUTE_MAX = ((FILTER_MODE_FLAG_HIGH_QUALITY | FILTER_MODE_FLAG_ARRAY | FILTER_MODE_FLAG_RGB10_A2) + 1),
		FILTER_MODE_RASTER_MAX = (FILTER_MODE_FLAG_HIGH_QUALITY + 1),
	};



	enum OctmapRoughnessMode
	{
		ROUGHNESS_MODE_RGBA16F,
		ROUGHNESS_MODE_RGB10_A2,
		ROUGHNESS_MODE_MAX,
	};

	enum SpecularMergeMode
	{
		SPECULAR_MERGE_ADD,
		SPECULAR_MERGE_SSR,
		SPECULAR_MERGE_ADDITIVE_ADD,
		SPECULAR_MERGE_ADDITIVE_SSR,
		SPECULAR_MERGE_ADD_MULTIVIEW,
		SPECULAR_MERGE_SSR_MULTIVIEW,
		SPECULAR_MERGE_ADDITIVE_ADD_MULTIVIEW,
		SPECULAR_MERGE_ADDITIVE_SSR_MULTIVIEW,
		SPECULAR_MERGE_MAX
	};

	struct Data
	{
		uint32_t raster_effects = 0;

		ShaderRD blur_raster_shader{BlurRasterShaderRD()};
		RID blur_raster_shader_version;
		PipelineCacheRD blur_raster_pipelines[BLUR_MODE_MAX];
		RID blur_raster_glow_sampler;

		ShaderRD copy_shader{CopyShaderRD()};
		RID copy_shader_version;
		PipelineDeferredRD copy_pipelines[COPY_MODE_MAX];

		ShaderRD copy_to_fb_shader{CopyToFbShaderRD()};
		RID copy_to_fb_shader_version;
		PipelineCacheRD copy_to_fb_pipelines[COPY_TO_FB_MAX];

		ShaderRD cube_to_dp_shader{CubeToDpShaderRD()};
		RID cube_to_dp_shader_version;
		PipelineCacheRD cube_to_dp_pipeline;

		ShaderRD cube_to_octmap_shader{CubeToOctmapShaderRD()};
		RID cube_to_octmap_shader_version;
		PipelineCacheRD cube_to_octmap_pipeline;

		ShaderRD octmap_downsampler_compute_shader{OctmapDownsamplerShaderRD()};
		ShaderRD octmap_downsampler_raster_shader{OctmapDownsamplerRasterShaderRD()};
		RID octmap_downsampler_shader_version;
		PipelineDeferredRD octmap_downsampler_compute_pipelines[DOWNSAMPLER_MODE_COMPUTE_MAX];
		PipelineCacheRD octmap_downsampler_raster_pipeline;

		ShaderRD filter_compute_shader{OctmapFilterShaderRD()};
		ShaderRD filter_raster_shader{OctmapFilterRasterShaderRD()};
		RID filter_shader_version;
		PipelineDeferredRD filter_compute_pipelines[FILTER_MODE_COMPUTE_MAX];
		PipelineCacheRD filter_raster_pipelines[FILTER_MODE_RASTER_MAX];
		RID filter_uniform_set;
		RID filter_coefficient_buffer;
		bool filter_use_high_quality = false;

		ShaderRD roughness_compute_shader{OctmapRoughnessShaderRD()};
		ShaderRD roughness_raster_shader{OctmapRoughnessRasterShaderRD()};
		RID roughness_shader_version;
		PipelineDeferredRD roughness_compute_pipelines[ROUGHNESS_MODE_MAX];
		PipelineCacheRD roughness_raster_pipeline;

		ShaderRD specular_merge_shader{SpecularMergeShaderRD()};
		RID specular_merge_shader_version;
		PipelineCacheRD specular_merge_pipelines[SPECULAR_MERGE_MAX];
	};

	inline Data* data = nullptr;
	void initialize(uint32_t p_raster_effects = 0);
	void finalize();
	inline bool is_initialized() { return data != nullptr; }

	inline uint32_t get_raster_effects() { return data ? data->raster_effects : 0; }

	void copy_to_rect(RID p_source_rd_texture, RID p_dest_texture, const Rect2i& p_rect,
		bool p_flip_y = false, bool p_force_luminance = false, bool p_all_source = false,
		bool p_8_bit_dst = false, bool p_alpha_to_one = false, bool p_sanitize_inf_nan = false);
	void copy_octmap_to_panorama(RID p_source_octmap, RID p_dest_panorama,
		const Size2i& p_panorama_size, float p_lod, bool p_is_array,
		const Size2& p_source_octmap_border_size);
	void copy_depth_to_rect(RID p_source_rd_texture, RID p_dest_framebuffer,
		const Rect2i& p_rect, bool p_flip_y = false);
	void copy_depth_to_rect_and_linearize(RID p_source_rd_texture, RID p_dest_texture,
		const Rect2i& p_rect, bool p_flip_y, float p_z_near, float p_z_far);
	void copy_to_fb_rect(RID p_source_rd_texture, RID p_dest_framebuffer,
		const Rect2i& p_rect, bool p_flip_y = false, bool p_force_luminance = false,
		bool p_alpha_to_zero = false, bool p_srgb = false, RID p_secondary = RID(),
		bool p_multiview = false, bool alpha_to_one = false, bool p_linear = false,
		bool p_normal = false, const Rect2& p_src_rect = Rect2(),
		float p_linear_luminance_multiplier = 1.0, bool p_bilinear_filtering = true);
	void copy_to_atlas_fb(RID p_source_rd_texture, RID p_dest_framebuffer,
		const Rect2& p_uv_rect, RD::DrawListID p_draw_list, bool p_flip_y = false,
		bool p_panorama = false);
	void copy_to_drawlist(RD::DrawListID p_draw_list, RD::FramebufferFormatID p_fb_format,
		RID p_source_rd_texture, bool p_linear = false, float p_linear_luminance_multiplier = 1.0);
	void copy_raster(RID p_source_texture, RID p_dest_framebuffer);

	void gaussian_blur(RID p_source_rd_texture, RID p_texture, const Rect2i& p_region,
		const Size2i& p_size, bool p_8bit_dst = false);
	void gaussian_blur_raster(
		RID p_source_rd_texture, RID p_dest_texture, const Rect2i& p_region, const Size2i& p_size);
	void gaussian_glow(RID p_source_rd_texture, RID p_back_texture, const Size2i& p_size,
		float p_strength = 1.0, bool p_first_pass = false, float p_luminance_cap = 16.0,
		float p_exposure = 1.0, float p_bloom = 0.0, float p_hdr_bleed_threshold = 1.0,
		float p_hdr_bleed_scale = 1.0, RID p_auto_exposure = RID(),
		float p_auto_exposure_scale = 1.0);
	void gaussian_glow_downsample_raster(RID p_source_rd_texture, RID p_dest_texture,
		float p_luminance_multiplier, const Size2i& p_size, float p_strength = 1.0,
		bool p_first_pass = false, float p_luminance_cap = 16.0, float p_exposure = 1.0,
		float p_bloom = 0.0, float p_hdr_bleed_threshold = 1.0, float p_hdr_bleed_scale = 1.0);
	void gaussian_glow_upsample_raster(RID p_source_rd_texture, RID p_dest_texture,
		RID p_blend_texture, float p_luminance_multiplier, const Size2i& p_source_size,
		const Size2i& p_dest_size, float p_level, float p_base_strength, bool p_use_debanding);

	void make_mipmap(RID p_source_rd_texture, RID p_dest_texture, const Size2i& p_size);
	void make_mipmap_raster(
		RID p_source_rd_texture, RID p_dest_texture, const Size2i& p_size);

	void set_color(
		RID p_dest_texture, const Color& p_color, const Rect2i& p_region, bool p_8bit_dst = false);
	void set_color_raster(RID p_dest_texture, const Color& p_color, const Rect2i& p_region);

	void copy_cubemap_to_dp(RID p_source_rd_texture, RID p_dst_framebuffer,
		const Rect2& p_rect, const Vector2& p_dst_size, float p_z_near, float p_z_far,
		bool p_dp_flip);
	void copy_cubemap_to_octmap(
		RID p_source_rd_texture, RID p_dst_framebuffer, float p_border_size);
	void octmap_downsample(
		RID p_source_octmap, RID p_dest_octmap, const Size2i& p_size, float p_border_size);
	void octmap_downsample_raster(
		RID p_source_octmap, RID p_dest_framebuffer, const Size2i& p_size, float p_border_size);
	void octmap_filter(RID p_source_octmap, const Vector<RID>& p_dest_octmap,
		bool p_use_array, float p_border_size);
	void octmap_filter_raster(
		RID p_source_octmap, RID p_dest_framebuffer, uint32_t p_mip_level, float p_border_size);
	void octmap_roughness(RID p_source_rd_texture, RID p_dest_texture,
		uint32_t p_sample_count, float p_roughness, uint32_t p_source_size, uint32_t p_dest_size,
		float p_border_size);
	void octmap_roughness_raster(RID p_source_rd_texture, RID p_dest_framebuffer,
		uint32_t p_sample_count, float p_roughness, uint32_t p_source_size, uint32_t p_dest_size,
		float p_border_size);

	void merge_specular(RID p_dest_framebuffer, RID p_specular, RID p_base,
		RID p_reflection, uint32_t p_view_count);
} // namespace CopyEffects

class Resolve final
{
private:
	bool prefer_raster_effects;

	enum ResolveMode
	{
		RESOLVE_MODE_GI,
		RESOLVE_MODE_GI_VOXEL_GI,
		RESOLVE_MODE_DEPTH,
		RESOLVE_MODE_MAX
	};

	ShaderRD resolve_shader{ResolveShaderRD()};
	RID resolve_shader_version;
	RID resolve_pipelines[RESOLVE_MODE_MAX];

	ShaderRD resolve_raster_shader{ResolveRasterShaderRD()};
	RID resolve_raster_shader_version;
	PipelineCacheRD resolve_raster_pipeline;

public:
	Resolve(bool p_prefer_raster_effects);
	~Resolve();

	void resolve_gi(RID p_source_depth, RID p_source_normal_roughness, RID p_source_voxel_gi,
		RID p_dest_depth, RID p_dest_normal_roughness, RID p_dest_voxel_gi, Vector2i p_screen_size,
		int p_samples);
	void resolve_depth(RID p_source_depth, RID p_dest_depth, Vector2i p_screen_size, int p_samples);
	void resolve_depth_raster(RID p_source_rd_texture, RID p_dest_framebuffer, int p_samples);
};

class MotionVectorsStore final
{
	ShaderRD motion_shader{MotionVectorsStoreShaderRD()};
	RID shader_version;
	RID pipeline;

public:
	MotionVectorsStore();
	~MotionVectorsStore();

	void process(Ref<RenderSceneBuffersRD> p_render_buffers, const Projection& p_current_projection,
		const Transform3D& p_current_transform, const Projection& p_previous_projection,
		const Transform3D& p_previous_transform);
};

} // namespace RendererRD

#include "core/io/ip.h"

#include "main/splash.gen.h"

#define RB_LUMINANCE_BUFFERS SNAME("luminance_buffers")

#define RB_SCOPE_SMAA SNAME("rb_smaa")

#ifndef RB_EDGES
#define RB_EDGES SNAME("edges")
#endif
#define RB_BLEND SNAME("blend")
#define RB_STENCIL SNAME("stencil")

class RenderSceneBuffersRD;

namespace RendererRD
{

class BokehDOF final
{
private:
	bool prefer_raster_effects;

	enum BokehMode
	{
		BOKEH_GEN_BLUR_SIZE,
		BOKEH_GEN_BOKEH_BOX,
		BOKEH_GEN_BOKEH_BOX_NOWEIGHT,
		BOKEH_GEN_BOKEH_HEXAGONAL,
		BOKEH_GEN_BOKEH_HEXAGONAL_NOWEIGHT,
		BOKEH_GEN_BOKEH_CIRCULAR,
		BOKEH_COMPOSITE,
		BOKEH_MAX
	};

	ShaderRD compute_shader{BokehDofShaderRD()};
	ShaderRD raster_shader{BokehDofRasterShaderRD()};
	RID shader_version;
	PipelineDeferredRD compute_pipelines[BOKEH_MAX];
	PipelineCacheRD raster_pipelines[BOKEH_MAX];

public:
	using BokehBuffers = std::tuple<Size2i, RID, RID, RID, std::array<RID, 2>, RID, RID, std::array<RID, 2>, RID, std::array<RID, 4>>;

	BokehDOF(bool p_prefer_raster_effects);
	~BokehDOF();

	void bokeh_dof_compute(const BokehBuffers& p_buffers, RID p_camera_attributes,
		float p_cam_znear, float p_cam_zfar, bool p_cam_orthogonal);
	void bokeh_dof_raster(const BokehBuffers& p_buffers, RID p_camera_attributes, float p_cam_znear,
		float p_cam_zfar, bool p_cam_orthogonal);
};

class ToneMapper final
{
private:
	bool using_mobile_version = false;

	enum TonemapMode
	{
		TONEMAP_MODE_NORMAL,
		TONEMAP_MODE_BICUBIC_GLOW_FILTER,
		TONEMAP_MODE_1D_LUT,
		TONEMAP_MODE_BICUBIC_GLOW_FILTER_1D_LUT,

		TONEMAP_MODE_NORMAL_MULTIVIEW,
		TONEMAP_MODE_BICUBIC_GLOW_FILTER_MULTIVIEW,
		TONEMAP_MODE_1D_LUT_MULTIVIEW,
		TONEMAP_MODE_BICUBIC_GLOW_FILTER_1D_LUT_MULTIVIEW,

		TONEMAP_MODE_MAX
	};

	enum TonemapModeMobile
	{
		TONEMAP_MOBILE_MODE_NORMAL,
		TONEMAP_MOBILE_MODE_1D_LUT,
		TONEMAP_MOBILE_MODE_SUBPASS,
		TONEMAP_MOBILE_MODE_SUBPASS_1D_LUT,

		TONEMAP_MOBILE_MODE_NORMAL_MULTIVIEW,
		TONEMAP_MOBILE_MODE_1D_LUT_MULTIVIEW,
		TONEMAP_MOBILE_MODE_SUBPASS_MULTIVIEW,
		TONEMAP_MOBILE_MODE_SUBPASS_1D_LUT_MULTIVIEW,

		TONEMAP_MOBILE_MODE_MAX
	};

	enum Flags
	{
		TONEMAP_FLAG_USE_BCS = (1 << 0),
		TONEMAP_FLAG_USE_GLOW = (1 << 1),
		TONEMAP_FLAG_USE_AUTO_EXPOSURE = (1 << 2),
		TONEMAP_FLAG_USE_COLOR_CORRECTION = (1 << 3),
		TONEMAP_FLAG_USE_FXAA = (1 << 4),
		TONEMAP_FLAG_USE_8_BIT_DEBANDING = (1 << 5),
		TONEMAP_FLAG_CONVERT_TO_SRGB = (1 << 6),
	};

	enum FlagsMobile
	{
		TONEMAP_MOBILE_FLAG_USE_BCS = (1 << 0),
		TONEMAP_MOBILE_FLAG_USE_GLOW = (1 << 1),
		TONEMAP_MOBILE_FLAG_USE_GLOW_MAP = (1 << 2),
		TONEMAP_MOBILE_FLAG_USE_COLOR_CORRECTION = (1 << 3),
		TONEMAP_MOBILE_FLAG_USE_FXAA = (1 << 4),
		TONEMAP_MOBILE_FLAG_USE_8_BIT_DEBANDING = (1 << 5),
		TONEMAP_MOBILE_FLAG_USE_10_BIT_DEBANDING = (1 << 6),
		TONEMAP_MOBILE_FLAG_CONVERT_TO_SRGB = (1 << 7),

		TONEMAP_MOBILE_FLAG_TONEMAPPER_LINEAR = (1 << 8),
		TONEMAP_MOBILE_FLAG_TONEMAPPER_REINHARD = (1 << 9),
		TONEMAP_MOBILE_FLAG_TONEMAPPER_FILMIC = (1 << 10),
		TONEMAP_MOBILE_FLAG_TONEMAPPER_ACES = (1 << 11),
		TONEMAP_MOBILE_FLAG_TONEMAPPER_AGX = (1 << 12),

		TONEMAP_MOBILE_FLAG_GLOW_MODE_ADD = (1 << 13),
		TONEMAP_MOBILE_FLAG_GLOW_MODE_SCREEN = (1 << 14),
		TONEMAP_MOBILE_FLAG_GLOW_MODE_SOFTLIGHT = (1 << 15),
		TONEMAP_MOBILE_FLAG_GLOW_MODE_REPLACE = (1 << 16),
		TONEMAP_MOBILE_FLAG_GLOW_MODE_MIX = (1 << 17),
		TONEMAP_MOBILE_ADRENO_BUG = (1 << 18), // Needs to be last so we force the pipeline cache to
											   // specify specializations for all variants.
	};

	/* tonemap actually writes to a framebuffer, which is
	 * better to do using the raster pipeline rather than
	 * compute, as that framebuffer might be in different formats
	 */
	ShaderRD tonemap_shader{TonemapShaderRD()};
	RID tonemap_shader_version;
	PipelineCacheRD tonemap_pipelines[TONEMAP_MODE_MAX];

	ShaderRD tonemap_mobile_shader{TonemapMobileShaderRD()};
	RID tonemap_mobile_shader_version;
	PipelineCacheRD tonemap_mobile_pipelines[TONEMAP_MOBILE_MODE_MAX];

public:
	ToneMapper(bool p_use_mobile_version);
	~ToneMapper();

	enum DebandingMode
	{
		DEBANDING_MODE_DISABLED,
		DEBANDING_MODE_8_BIT,
		DEBANDING_MODE_10_BIT,
	};

	using TonemapSettings = std::tuple<bool, RSE::EnvironmentGlowBlendMode, float, float, std::array<float, 7>, Vector2i, bool, RID, RID, RSE::EnvironmentToneMapper, std::array<float, 4>, float, float, float, bool, float, RID, float, bool, float, float, float, bool, bool, RID, bool, DebandingMode, Vector2i, Vector2i, uint32_t, bool, bool>;
	static inline TonemapSettings make_tonemap_settings()
	{
		return TonemapSettings(false, RSE::ENV_GLOW_BLEND_MODE_SCREEN, 0.3f, 0.0f, {1.0f, 0.8f, 0.4f, 0.1f, 0.0f, 0.0f, 0.0f}, Vector2i(), false, RID(), RID(), RSE::ENV_TONE_MAPPER_LINEAR, {0.0f, 0.0f, 0.0f, 0.0f}, 1.0f, 1.0f, 1.0f, false, 0.5f, RID(), 1.0f, false, 1.0f, 1.0f, 1.0f, false, false, RID(), false, DEBANDING_MODE_DISABLED, Vector2i(), Vector2i(), 1, true, false);
	}

	void tonemapper(RID p_source_color, RID p_dst_framebuffer, const TonemapSettings& p_settings);
	void tonemapper_mobile(
		RID p_source_color, RID p_dst_framebuffer, const TonemapSettings& p_settings);
	void tonemapper_subpass(RD::DrawListID p_subpass_draw_list, RID p_source_color,
		RD::FramebufferFormatID p_dst_format_id, const TonemapSettings& p_settings);
};

class Luminance final
{
private:
	bool prefer_raster_effects;

	enum LuminanceReduceMode
	{
		LUMINANCE_REDUCE_READ,
		LUMINANCE_REDUCE,
		LUMINANCE_REDUCE_WRITE,
		LUMINANCE_REDUCE_MAX
	};


	ShaderRD luminance_reduce_shader{LuminanceReduceShaderRD()};
	RID luminance_reduce_shader_version;
	RID luminance_reduce_pipelines[LUMINANCE_REDUCE_MAX];

	enum LuminanceReduceRasterMode
	{
		LUMINANCE_REDUCE_FRAGMENT_FIRST,
		LUMINANCE_REDUCE_FRAGMENT,
		LUMINANCE_REDUCE_FRAGMENT_FINAL,
		LUMINANCE_REDUCE_FRAGMENT_MAX
	};


	ShaderRD luminance_reduce_raster_shader{LuminanceReduceRasterShaderRD()};
	RID luminance_reduce_raster_shader_version;
	PipelineCacheRD luminance_reduce_raster_pipelines[LUMINANCE_REDUCE_FRAGMENT_MAX];

public:
	class LuminanceBuffers final : public RefCounted
	{
	private:
		bool prefer_raster_effects;

	public:
		Vector<RID> reduce;
		RID current;

		void configure(RenderSceneBuffersRD* p_render_buffers);
		void free_data();

		void set_prefer_raster_effects(bool p_prefer_raster_effects);
	};

	Ref<LuminanceBuffers> get_luminance_buffers(Ref<RenderSceneBuffersRD> p_render_buffers);
	RID get_current_luminance_buffer(Ref<RenderSceneBuffersRD> p_render_buffers);
	void luminance_reduction(RID p_source_texture, const Size2i p_source_size,
		Ref<LuminanceBuffers> p_luminance_buffers, float p_min_luminance, float p_max_luminance,
		float p_adjust, bool p_set = false);

	Luminance(bool p_prefer_raster_effects);
	~Luminance();
};

class SMAA final
{
private:
	enum SMAAMode
	{
		SMAA_EDGE_DETECTION_COLOR,
		SMAA_WEIGHT_FULL,
		SMAA_BLENDING,
		SMAA_MAX,
	};

	enum SMAABlendFlags
	{
		SMAA_BLEND_FLAG_USE_8_BIT_DEBANDING = (1 << 0),
		SMAA_BLEND_FLAG_USE_10_BIT_DEBANDING = (1 << 1),
	};

	ShaderRD edge_shader{SmaaEdgeDetectionShaderRD()};
	RID edge_shader_version;
	ShaderRD weight_shader{SmaaWeightCalculationShaderRD()};
	RID weight_shader_version;
	ShaderRD blend_shader{SmaaBlendingShaderRD()};
	RID blend_shader_version;
	RID search_tex;
	RID area_tex;
	RDC::DataFormat stencil_format;
	PipelineCacheRD pipelines[SMAA_MAX];

	float edge_detection_threshold;

public:
	SMAA();
	~SMAA();

	void allocate_render_targets(Ref<RenderSceneBuffersRD> p_render_buffers);
	void process(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_source_color,
		RID p_dst_framebuffer, bool p_use_debanding);
};

class DebugEffects final
{
private:
	RD::VertexFormatID frustum_vertex_format;
	RID frustum_vertex_buffer;
	RID frustum_vertex_array;
	RID frustum_index_buffer;
	RID frustum_index_array;
	RID frustum_lines_buffer;
	RID frustum_lines_array;


	enum ShadowFrustumPipelines
	{
		SFP_TRANSPARENT,
		SFP_WIREFRAME,
		SFP_MAX
	};

	ShaderRD shadow_frustum_shader{ShadowFrustumShaderRD()};
	RID shadow_frustum_shader_version;
	PipelineCacheRD shadow_frustum_pipelines[SFP_MAX];

	ShaderRD motion_vectors_shader{MotionVectorsShaderRD()};
	RID motion_vectors_shader_version;
	PipelineCacheRD motion_vectors_pipeline;

	void _create_frustum_arrays();

public:
	DebugEffects();
	~DebugEffects();

	void draw_shadow_frustum(RID p_light, const Projection& p_cam_projection,
		const Transform3D& p_cam_transform, RID p_dest_fb, const Rect2 p_rect);
	void draw_motion_vectors(RID p_velocity, RID p_depth, RID p_dest_fb,
		const Projection& p_current_projection, const Transform3D& p_current_transform,
		const Projection& p_previous_projection, const Transform3D& p_previous_transform,
		Size2i p_resolution);
};

class VRS final
{
private:
	enum VRSMode
	{
		VRS_DEFAULT,
		VRS_MULTIVIEW,
		VRS_RG,
		VRS_RG_MULTIVIEW,
		VRS_MAX,
	};

	ShaderRD shader{VrsShaderRD()};
	RID shader_version;
	PipelineCacheRD pipelines[VRS_MAX];

public:
	VRS();
	~VRS();

	void copy_vrs(RID p_source_rd_texture, RID p_dest_framebuffer, bool p_multiview = false);

	Size2i get_vrs_texture_size(const Size2i p_base_size) const;
	void update_vrs_texture(RID p_vrs_fb, RID p_render_target);
};

} // namespace RendererRD

#include "main/splash.gen.h"

#define RB_SCOPE_SSLF SNAME("rb_sslf")
#define RB_SCOPE_SSDS SNAME("rb_ssds")
#define RB_SCOPE_SSIL SNAME("rb_ssil")
#define RB_SCOPE_SSAO SNAME("rb_ssao")
#define RB_SCOPE_SSR SNAME("rb_ssr")

#define RB_LINEAR_DEPTH SNAME("linear_depth")
#define RB_FINAL SNAME("final")
#define RB_LAST_FRAME SNAME("last_frame")
#define RB_DEINTERLEAVED SNAME("deinterleaved")
#define RB_DEINTERLEAVED_PONG SNAME("deinterleaved_pong")
#ifndef RB_EDGES
#define RB_EDGES SNAME("edges")
#endif
#define RB_IMPORTANCE_MAP SNAME("importance_map")
#define RB_IMPORTANCE_PONG SNAME("importance_pong")

#define RB_NORMAL_ROUGHNESS SNAME("normal_roughness")
#define RB_HIZ SNAME("hiz")
#define RB_SSR SNAME("ssr")
#define RB_MIP_LEVEL SNAME("mip_level")

class RenderSceneBuffersRD;

namespace RendererRD
{

namespace SSEffects
{

	void initialize();
	void finalize();

	/* Last Frame */

	void allocate_last_frame_buffer(
		Ref<RenderSceneBuffersRD> p_render_buffers, bool p_use_ssil, bool p_use_ssr);
	void copy_internal_texture_to_last_frame(Ref<RenderSceneBuffersRD> p_render_buffers);

	/* SS Downsampler */

	void downsample_depth(
		Ref<RenderSceneBuffersRD> p_render_buffers, uint32_t p_view, const Projection& p_projection);

	/* SSIL */
	void ssil_set_quality(RSE::EnvironmentSSILQuality p_quality, bool p_half_size,
		float p_adaptive_target, int p_blur_passes, float p_fadeout_from, float p_fadeout_to);

	using SSRenderBuffers = Pair<bool, Pair<Size2i, Size2i>>;

	void ssil_allocate_buffers(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRenderBuffers& p_ssil_buffers, const Size2i& p_full_screen_size);
	void screen_space_indirect_lighting(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRenderBuffers& p_ssil_buffers, uint32_t p_view, RID p_normal_buffer,
		const Projection& p_projection, const Projection& p_last_projection);

	/* SSAO */
	void ssao_set_quality(RSE::EnvironmentSSAOQuality p_quality, bool p_half_size,
		float p_adaptive_target, int p_blur_passes, float p_fadeout_from, float p_fadeout_to);

	void ssao_allocate_buffers(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRenderBuffers& p_ssao_buffers, const Size2i& p_full_screen_size);
	void generate_ssao(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRenderBuffers& p_ssao_buffers, uint32_t p_view, RID p_normal_buffer,
		const Projection& p_projection);

	/* Screen Space Reflection */
	void ssr_set_half_size(bool p_half_size);

	using SSRRenderBuffers = Pair<Size2i, Pair<uint32_t, bool>>;

	void ssr_allocate_buffers(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRRenderBuffers& p_ssr_buffers, const RDC::DataFormat p_color_format);
	void screen_space_reflection(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRRenderBuffers& p_ssr_buffers, const RID* p_normal_roughness_slices, int p_max_steps,
		float p_fade_in, float p_fade_out, float p_tolerance, const Projection* p_projections,
		const Projection* p_reprojections, const Vector3* p_eye_offsets);

	/* subsurface scattering */
	void sss_set_quality(RSE::SubSurfaceScatteringQuality p_quality);
	RSE::SubSurfaceScatteringQuality sss_get_quality();
	void sss_set_scale(float p_scale, float p_depth_scale);

	void sub_surface_scattering(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_diffuse,
		RID p_depth, const Projection& p_camera, const Size2i& p_screen_size);
	/* SS Downsampler */

	enum SSEffectsMode
	{
		SS_EFFECTS_DOWNSAMPLE,
		SS_EFFECTS_DOWNSAMPLE_HALF_RES,
		SS_EFFECTS_DOWNSAMPLE_MIPMAP,
		SS_EFFECTS_DOWNSAMPLE_MIPMAP_HALF_RES,
		SS_EFFECTS_DOWNSAMPLE_HALF,
		SS_EFFECTS_DOWNSAMPLE_HALF_RES_HALF,
		SS_EFFECTS_DOWNSAMPLE_FULL_MIPS,
		SS_EFFECTS_MAX
	};


	/* SSIL */

	enum SSILMode
	{
		SSIL_GATHER,
		SSIL_GATHER_BASE,
		SSIL_GATHER_ADAPTIVE,
		SSIL_GENERATE_IMPORTANCE_MAP,
		SSIL_PROCESS_IMPORTANCE_MAPA,
		SSIL_PROCESS_IMPORTANCE_MAPB,
		SSIL_BLUR_PASS,
		SSIL_BLUR_PASS_SMART,
		SSIL_BLUR_PASS_WIDE,
		SSIL_INTERLEAVE,
		SSIL_INTERLEAVE_SMART,
		SSIL_INTERLEAVE_HALF,
		SSIL_MAX
	};


	/* SSAO */

	enum SSAOMode
	{
		SSAO_GATHER,
		SSAO_GATHER_BASE,
		SSAO_GATHER_ADAPTIVE,
		SSAO_GENERATE_IMPORTANCE_MAP,
		SSAO_PROCESS_IMPORTANCE_MAPA,
		SSAO_PROCESS_IMPORTANCE_MAPB,
		SSAO_BLUR_PASS,
		SSAO_BLUR_PASS_SMART,
		SSAO_BLUR_PASS_WIDE,
		SSAO_INTERLEAVE,
		SSAO_INTERLEAVE_SMART,
		SSAO_INTERLEAVE_HALF,
		SSAO_MAX
	};


	/* Screen Space Reflection */

	enum ScreenSpaceReflectionDownsampleMode
	{
		SCREEN_SPACE_REFLECTION_DOWNSAMPLE_DEFAULT,
		SCREEN_SPACE_REFLECTION_DOWNSAMPLE_ODD_WIDTH,
		SCREEN_SPACE_REFLECTION_DOWNSAMPLE_ODD_HEIGHT,
		SCREEN_SPACE_REFLECTION_DOWNSAMPLE_ODD_WIDTH_AND_HEIGHT,
		SCREEN_SPACE_REFLECTION_DOWNSAMPLE_MAX
	};


	enum ScreenSpaceReflectionHizMode
	{
		SCREEN_SPACE_REFLECTION_HIZ_DEFAULT,
		SCREEN_SPACE_REFLECTION_HIZ_ODD_WIDTH,
		SCREEN_SPACE_REFLECTION_HIZ_ODD_HEIGHT,
		SCREEN_SPACE_REFLECTION_HIZ_ODD_WIDTH_AND_HEIGHT,
		SCREEN_SPACE_REFLECTION_HIZ_MAX
	};






	/* Subsurface scattering */

	enum SSSMode
	{
		SUBSURFACE_SCATTERING_MODE_LOW_QUALITY,
		SUBSURFACE_SCATTERING_MODE_MEDIUM_QUALITY,
		SUBSURFACE_SCATTERING_MODE_HIGH_QUALITY,
		SUBSURFACE_SCATTERING_MODE_MAX
	};

	struct Data
	{
		RSE::EnvironmentSSAOQuality ssao_quality = RSE::ENV_SSAO_QUALITY_MEDIUM;
		bool ssao_half_size = false;
		float ssao_adaptive_target = 0.5f;
		int ssao_blur_passes = 2;
		float ssao_fadeout_from = 50.0f;
		float ssao_fadeout_to = 300.0f;

		RSE::EnvironmentSSILQuality ssil_quality = RSE::ENV_SSIL_QUALITY_MEDIUM;
		bool ssil_half_size = false;
		float ssil_adaptive_target = 0.5f;
		int ssil_blur_passes = 4;
		float ssil_fadeout_from = 50.0f;
		float ssil_fadeout_to = 300.0f;

		bool ssr_half_size = false;

		RSE::SubSurfaceScatteringQuality sss_quality = RSE::SUB_SURFACE_SCATTERING_QUALITY_MEDIUM;
		float sss_scale = 0.05f;
		float sss_depth_scale = 0.01f;

		ShaderRD ss_effects_downsample_shader{SsEffectsDownsampleShaderRD()};
		RID ss_effects_downsample_shader_version;
		bool ss_effects_used_half_size_last_frame = false;
		bool ss_effects_used_mips_last_frame = false;
		bool ss_effects_used_full_mips_last_frame = false;
		RID ss_effects_gather_constants_buffer;
		RID ss_effects_mirror_sampler;
		PipelineDeferredRD ss_effects_pipelines[SS_EFFECTS_MAX];

		ShaderRD ssil_gather_shader{SsilShaderRD()};
		RID ssil_gather_shader_version;
		RID ssil_projection_uniform_buffer;
		ShaderRD ssil_importance_map_shader{SsilImportanceMapShaderRD()};
		RID ssil_importance_map_shader_version;
		RID ssil_importance_map_load_counter;
		RID ssil_counter_uniform_set;
		ShaderRD ssil_blur_shader{SsilBlurShaderRD()};
		RID ssil_blur_shader_version;
		ShaderRD ssil_interleave_shader{SsilInterleaveShaderRD()};
		RID ssil_interleave_shader_version;
		PipelineDeferredRD ssil_pipelines[SSIL_MAX];

		ShaderRD ssao_gather_shader{SsaoShaderRD()};
		RID ssao_gather_shader_version;
		ShaderRD ssao_importance_map_shader{SsaoImportanceMapShaderRD()};
		RID ssao_importance_map_shader_version;
		RID ssao_importance_map_load_counter;
		RID ssao_counter_uniform_set;
		ShaderRD ssao_blur_shader{SsaoBlurShaderRD()};
		RID ssao_blur_shader_version;
		ShaderRD ssao_interleave_shader{SsaoInterleaveShaderRD()};
		RID ssao_interleave_shader_version;
		PipelineDeferredRD ssao_pipelines[SSAO_MAX];

		ShaderRD ssr_downsample_shader{ScreenSpaceReflectionDownsampleShaderRD()};
		RID ssr_downsample_shader_version;
		PipelineDeferredRD ssr_downsample_pipelines[SCREEN_SPACE_REFLECTION_DOWNSAMPLE_MAX];
		ShaderRD ssr_hiz_shader{ScreenSpaceReflectionHizShaderRD()};
		RID ssr_hiz_shader_version;
		PipelineDeferredRD ssr_hiz_pipelines[SCREEN_SPACE_REFLECTION_HIZ_MAX];
		ShaderRD ssr_ssr_shader{ScreenSpaceReflectionShaderRD()};
		RID ssr_ssr_shader_version;
		PipelineDeferredRD ssr_ssr_pipeline;
		RID ssr_ubo;
		ShaderRD ssr_filter_shader{ScreenSpaceReflectionFilterShaderRD()};
		RID ssr_filter_shader_version;
		PipelineDeferredRD ssr_filter_pipeline;
		ShaderRD ssr_resolve_shader{ScreenSpaceReflectionResolveShaderRD()};
		RID ssr_resolve_shader_version;
		PipelineDeferredRD ssr_resolve_pipeline;

		ShaderRD sss_shader{SubsurfaceScatteringShaderRD()};
		RID sss_shader_version;
		PipelineDeferredRD sss_pipelines[SUBSURFACE_SCATTERING_MODE_MAX];
	};

	inline Data* data = nullptr;
	inline bool is_initialized() { return data != nullptr; }
} // namespace SSEffects

} // namespace RendererRD

#include "core/io/ip.h"

#include "main/splash.gen.h"

#if defined(METAL_ENABLED) && !defined(VISIONOS_ENABLED)
#define METAL_MFXTEMPORAL_ENABLED
#endif

#ifdef METAL_ENABLED
#include "core/io/ip.h"

namespace MTLFX
{
class SpatialScalerBase;
class TemporalScalerBase;
} // namespace MTLFX
#endif

// This flag doesn't actually control anything GCC specific in FSR2. It determines
// if symbols should be exported, which is not required for Godot.
#ifndef FFX_GCC
#define FFX_GCC
#endif

#include <thirdparty/amd-fsr2/ffx_fsr2.h>

#define FSR2_MAX_QUEUED_FRAMES (4)
#define FSR2_MAX_UNIFORM_BUFFERS (4)
#define FSR2_MAX_BUFFERED_DESCRIPTORS (FFX_FSR2_PASS_COUNT * FSR2_MAX_QUEUED_FRAMES)
#define FSR2_UBO_RING_BUFFER_SIZE (FSR2_MAX_BUFFERED_DESCRIPTORS * FSR2_MAX_UNIFORM_BUFFERS)

class RenderSceneBuffersRD;

class SpatialUpscaler
{
public:
	virtual const Span<char> get_label() const = 0;
	virtual void ensure_context(Ref<RenderSceneBuffersRD> p_render_buffers) = 0;
	virtual void process(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_source_rd_texture,
		RID p_destination_texture) = 0;

	SpatialUpscaler() = default;
	virtual ~SpatialUpscaler() = default;
};

namespace RendererRD
{

class FSR final : public SpatialUpscaler
{
public:
	FSR();
	~FSR();

	virtual const Span<char> get_label() const override { return "FSR 1.0 Upscale"; }

	virtual void ensure_context(Ref<RenderSceneBuffersRD> p_render_buffers) override;

	virtual void process(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_source_rd_texture,
		RID p_destination_texture) override;

private:
	enum FSRShaderVariant
	{
		FSR_SHADER_VARIANT_NORMAL,
		FSR_SHADER_VARIANT_FALLBACK,
	};

	enum FSRUpscalePass
	{
		FSR_UPSCALE_PASS_EASU = 0,
		FSR_UPSCALE_PASS_RCAS = 1
	};


	ShaderRD fsr_shader{FsrUpscaleShaderRD()};
	RID shader_version;
	PipelineDeferredRD pipeline;
};

class FSR2Context final
{
public:
	enum ResourceID : uint32_t
	{
		RESOURCE_ID_DYNAMIC = 0xFFFFFFFF
	};

	struct Scratch
	{
		LocalVector<RID> rids;
		LocalVector<LocalVector<RID>> mip_slice_rids;
		LocalVector<uint32_t> ids;
		LocalVector<FfxResourceDescription> descriptions;
		LocalVector<uint32_t> dynamic_list;
		LocalVector<uint32_t> free_list;
		LocalVector<FfxGpuJobDescription> gpu_jobs;
		RID ubo_ring_buffer[FSR2_UBO_RING_BUFFER_SIZE];
		uint32_t ubo_ring_buffer_index = 0;
		FfxDevice device = nullptr;

		uint32_t add_resource(
			RID p_rid, bool p_dynamic, uint32_t p_id, FfxResourceDescription p_description)
		{
			uint32_t ret_index;
			if (free_list.is_empty()) {
				ret_index = rids.size();
				uint32_t new_size = ret_index + 1;
				rids.resize(new_size);
				mip_slice_rids.resize(new_size);
				ids.resize(new_size);
				descriptions.resize(new_size);
			}
			else {
				uint32_t end_index = free_list.size() - 1;
				ret_index = free_list[end_index];
				free_list.resize(end_index);
			}

			rids[ret_index] = p_rid;
			mip_slice_rids[ret_index].clear();
			ids[ret_index] = p_id;
			descriptions[ret_index] = p_description;

			if (p_dynamic) {
				dynamic_list.push_back(ret_index);
			}

			return ret_index;
		}

		void remove_resource(uint32_t p_index)
		{
			DEV_ASSERT(p_index < rids.size());
			free_list.push_back(p_index);
			rids[p_index] = RID();
			mip_slice_rids[p_index].clear();
			ids[p_index] = 0;
			descriptions[p_index] = {};
			dynamic_list.erase(p_index);
		}
	};

	Scratch scratch;
	FfxFsr2Context fsr_context;
	FfxFsr2ContextDescription fsr_desc;

	~FSR2Context();
};

class FSR2Effect final
{
public:
	using Pass = std::tuple<ShaderRD*, RID, uint32_t, Vector<FfxResourceBinding>, Vector<FfxResourceBinding>, Vector<FfxResourceBinding>>;

	Pass passes[FFX_FSR2_PASS_COUNT];
	FfxDeviceCapabilities capabilities = {};
	RID point_clamp_sampler;
	RID linear_clamp_sampler;

	using Parameters = std::tuple<FSR2Context*, Size2i, RID, RID, RID, RID, RID, RID, float, float, float, Vector2, float, float, bool, Projection>;

	FSR2Effect();
	~FSR2Effect();
	FSR2Context* create_context(Size2i p_internal_size, Size2i p_target_size);
	void upscale(const Parameters& p_params);

private:
	ShaderRD shader_depth_clip{Fsr2DepthClipPassShaderRD()};
	ShaderRD shader_reconstruct_previous_depth{Fsr2ReconstructPreviousDepthPassShaderRD()};
	ShaderRD shader_lock{Fsr2LockPassShaderRD()};
	ShaderRD shader_accumulate{Fsr2AccumulatePassShaderRD()};
	ShaderRD shader_accumulate_sharpen{Fsr2AccumulatePassShaderRD()};
	ShaderRD shader_rcas{Fsr2RcasPassShaderRD()};
	ShaderRD shader_compute_luminance_pyramid{Fsr2ComputeLuminancePyramidPassShaderRD()};
	ShaderRD shader_autogen_reactive{Fsr2AutogenReactivePassShaderRD()};
	ShaderRD shader_tcr_autogen{Fsr2TcrAutogenPassShaderRD()};

};

class TAA final
{
public:
	TAA();
	~TAA();

	void process(Ref<RenderSceneBuffersRD> p_render_buffers, RDC::DataFormat p_format,
		float p_z_near, float p_z_far);

private:

	ShaderRD taa_shader{TaaResolveShaderRD()};
	RID shader_version;
	RID pipeline;

	void resolve(RID p_frame, RID p_temp, RID p_depth, RID p_velocity, RID p_prev_velocity,
		RID p_history, Size2 p_resolution, float p_z_near, float p_z_far);
};

#ifdef METAL_ENABLED

using MFXSpatialContext = MTLFX::SpatialScalerBase;

class MFXSpatialEffect final : public SpatialUpscaler
{
	using CallbackArgs = std::tuple<MFXSpatialEffect*, MTLFX::SpatialScalerBase*, RDD::TextureID, RDD::TextureID>;
	static void free_callback_args(CallbackArgs** p_args)
	{
		std::get<0>(**p_args)->args_allocator.free(*p_args);
		*p_args = nullptr;
	}

	PagedAllocator<CallbackArgs, true, 16> args_allocator;
	static void callback(
		RDD* p_driver, RDD::CommandBufferID p_command_buffer, CallbackArgs* p_userdata);

public:
	virtual const Span<char> get_label() const override { return "MetalFX Spatial Upscale"; }
	virtual void ensure_context(Ref<RenderSceneBuffersRD> p_render_buffers) override;
	virtual void process(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_src, RID p_dst) override;

	using CreateParams = Pair<Pair<Vector2i, Vector2i>, Pair<RDD::DataFormat, RDD::DataFormat>>;

	MFXSpatialContext* create_context(CreateParams p_params) const;

	MFXSpatialEffect();
	~MFXSpatialEffect();
};

#ifdef METAL_MFXTEMPORAL_ENABLED

using MFXTemporalContext = MTLFX::TemporalScalerBase;

class MFXTemporalEffect final
{
	using CallbackArgs = std::tuple<MFXTemporalEffect*, MTLFX::TemporalScalerBase*, RDD::TextureID, RDD::TextureID, RDD::TextureID, RDD::TextureID, Vector2, RDD::TextureID, bool>;
	static void free_callback_args(CallbackArgs** p_args)
	{
		std::get<0>(**p_args)->args_allocator.free(*p_args);
		*p_args = nullptr;
	}

	PagedAllocator<CallbackArgs, true, 16> args_allocator;

	static void callback(
		RDD* p_driver, RDD::CommandBufferID p_command_buffer, CallbackArgs* p_userdata);

public:
	MFXTemporalEffect();
	~MFXTemporalEffect();

	using CreateParams = Pair<Pair<Pair<Vector2i, Vector2i>, Vector2>, std::array<RDD::DataFormat, 5>>;

	MFXTemporalContext* create_context(CreateParams p_params) const;

	using Params = std::tuple<RID, RID, RID, RID, RID, Vector2, bool>;

	void process(MFXTemporalContext* p_ctx, Params p_params);
};

#endif // METAL_MFXTEMPORAL_ENABLED

#endif // METAL_ENABLED

} // namespace RendererRD

#define RB_SCOPE_BUFFERS SNAME("render_buffers")
#define RB_SCOPE_VRS SNAME("VRS")

#define RB_TEXTURE SNAME("texture")
#define RB_TEX_COLOR SNAME("color")
#define RB_TEX_COLOR_MSAA SNAME("color_msaa")
#define RB_TEX_COLOR_UPSCALED SNAME("color_upscaled")
#define RB_TEX_COLOR_SUBSAMPLED SNAME("color_subsampled")
#define RB_TEX_COLOR_MSAA_SUBSAMPLED SNAME("color_msaa_subsampled")
#define RB_TEX_DEPTH SNAME("depth")
#define RB_TEX_DEPTH_MSAA SNAME("depth_msaa")
#define RB_TEX_DEPTH_SUBSAMPLED SNAME("depth_subsampled")
#define RB_TEX_DEPTH_MSAA_SUBSAMPLED SNAME("depth_msaa_subsampled")
#define RB_TEX_VELOCITY SNAME("velocity")
#define RB_TEX_VELOCITY_MSAA SNAME("velocity_msaa")

#define RB_TEX_BLUR_0 SNAME("blur_0")
#define RB_TEX_BLUR_1 SNAME("blur_1")

#define RB_TEX_BACK_COLOR SNAME("back_color")
#define RB_TEX_BACK_DEPTH SNAME("back_depth")

class RenderSceneBuffersRD : public RenderSceneBuffers
{
private:
	bool can_be_storage = true;
	bool force_hdr = false;
	uint32_t max_cluster_elements = 512;
	RDC::DataFormat preferred_data_format = RDC::DATA_FORMAT_MAX;
	RendererRD::VRS* vrs = nullptr;
	uint64_t auto_exposure_version = 1;
	RSE::ViewportVRSMode vrs_mode = RSE::VIEWPORT_VRS_DISABLED;

	// Our render target represents our final destination that we display on screen.
	RID render_target;
	Size2i target_size = Size2i(0, 0);
	uint32_t view_count = 1;

	// The internal size of the textures we render 3D to in case we render at a lower resolution and
	// upscale
	Size2i internal_size = Size2i(0, 0);
	RSE::ViewportScaling3DMode scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_OFF;
	float fsr_sharpness = 0.2f;
	float texture_mipmap_bias = 0.0f;
	RSE::ViewportAnisotropicFiltering anisotropic_filtering_level = RSE::VIEWPORT_ANISOTROPY_4X;

#ifdef METAL_ENABLED
	RendererRD::MFXSpatialContext* mfx_spatial_context = nullptr;
#endif

	// Aliasing settings
	RSE::ViewportMSAA msaa_3d = RSE::VIEWPORT_MSAA_DISABLED;
	RSE::ViewportScreenSpaceAA screen_space_aa = RSE::VIEWPORT_SCREEN_SPACE_AA_DISABLED;
	bool use_taa = false;
	bool use_debanding = false;
	RDC::TextureSamples texture_samples = RDC::TEXTURE_SAMPLES_1;

	// Named Textures

	using NTKey = Pair<String, String>;

	struct NTSliceKey
	{
		uint32_t layer;
		uint32_t layers;
		uint32_t mipmap;
		uint32_t mipmaps;
		RD::TextureView texture_view;

		bool operator==(const NTSliceKey& p_val) const
		{
			return (layer == p_val.layer) && (layers == p_val.layers) && (mipmap == p_val.mipmap) &&
				   (mipmaps == p_val.mipmaps) && (texture_view == p_val.texture_view);
		}

		static uint32_t hash(const NTSliceKey& p_val)
		{
			uint32_t h = hash_murmur3_one_32(p_val.layer);
			h = hash_murmur3_one_32(p_val.layers, h);
			h = hash_murmur3_one_32(p_val.mipmap, h);
			h = hash_murmur3_one_32(p_val.mipmaps, h);
			h = hash_murmur3_one_32(p_val.texture_view.format_override, h);
			h = hash_murmur3_one_32(p_val.texture_view.swizzle_r, h);
			h = hash_murmur3_one_32(p_val.texture_view.swizzle_g, h);
			h = hash_murmur3_one_32(p_val.texture_view.swizzle_b, h);
			h = hash_murmur3_one_32(p_val.texture_view.swizzle_a, h);
			return hash_fmix32(h);
		}

		NTSliceKey() {}

		NTSliceKey(uint32_t p_layer, uint32_t p_layers, uint32_t p_mipmap, uint32_t p_mipmaps,
			RD::TextureView p_texture_view)
		{
			layer = p_layer;
			layers = p_layers;
			mipmap = p_mipmap;
			mipmaps = p_mipmaps;
			texture_view = p_texture_view;
		}
	};

	using NamedTexture = Pair<Pair<RDC::TextureFormat, bool>, Pair<RID, Pair<HashMap<NTSliceKey, RID, NTSliceKey>, Vector<Size2i>>>>;

	mutable HashMap<NTKey, NamedTexture> named_textures;
	void update_sizes(NamedTexture& p_named_texture);
	void free_named_texture(NamedTexture& p_named_texture);

	using CustomDataEntry = Pair<Ref<RefCounted>, Pair<void (*)(RefCounted*, RenderSceneBuffersRD*), void (*)(RefCounted*)>>;

	// Data buffers
	mutable HashMap<String, CustomDataEntry> data_buffers;

	// Samplers.
	RendererRD::Samplers samplers;

	void update_samplers();

protected:

public:
	RenderSceneBuffersRD();
	virtual ~RenderSceneBuffersRD();

	// info from our renderer
	void set_can_be_storage(const bool p_can_be_storage) { can_be_storage = p_can_be_storage; }

	bool get_can_be_storage() const { return can_be_storage; }

	void set_max_cluster_elements(const uint32_t p_max_elements)
	{
		max_cluster_elements = p_max_elements;
	}

	uint32_t get_max_cluster_elements() { return max_cluster_elements; }

	void set_preferred_data_format(const RDC::DataFormat p_preferred_data_format)
	{
		preferred_data_format = p_preferred_data_format;
	}

	RDC::DataFormat get_preferred_data_format() const { return preferred_data_format; }

	RDC::DataFormat get_base_data_format() const
	{
		return force_hdr ? RDC::DATA_FORMAT_R16G16B16A16_SFLOAT : preferred_data_format;
	}

	float get_luminance_multiplier() const;

	void set_vrs(RendererRD::VRS* p_vrs) { vrs = p_vrs; }

	RSE::ViewportVRSMode get_vrs_mode() { return vrs_mode; }

	void cleanup();
	virtual void configure(const RenderSceneBuffersConfiguration* p_config) override;
	void configure_for_reflections(const Size2i p_reflection_size);
	virtual void set_fsr_sharpness(float p_fsr_sharpness) override;
	virtual void set_texture_mipmap_bias(float p_texture_mipmap_bias) override;
	virtual void set_anisotropic_filtering_level(
		RSE::ViewportAnisotropicFiltering p_anisotropic_filtering_level) override;
	virtual void set_use_debanding(bool p_use_debanding) override;

#ifdef METAL_ENABLED
	void ensure_mfx(RendererRD::MFXSpatialEffect* p_effect);

	_FORCE_INLINE_ RendererRD::MFXSpatialContext* get_mfx_spatial_context() const
	{
		return mfx_spatial_context;
	}
#endif

	// Named Textures

	bool has_texture(const String& p_context, const String& p_texture_name) const;
	RID create_texture(const String& p_context, const String& p_texture_name,
		const RDC::DataFormat p_data_format, const uint32_t p_usage_bits,
		const RDC::TextureSamples p_texture_samples = RDC::TEXTURE_SAMPLES_1,
		const Size2i p_size = Size2i(0, 0), const uint32_t p_layers = 0,
		const uint32_t p_mipmaps = 1, bool p_unique = true, bool p_discardable = false);
	RID create_texture_from_format(const String& p_context, const String& p_texture_name,
		const RDC::TextureFormat& p_texture_format, RD::TextureView p_view = RD::TextureView(),
		bool p_unique = true);
	RID create_texture_view(const String& p_context, const String& p_texture_name,
		const String& p_view_name, RD::TextureView p_view = RD::TextureView());
	RID get_texture(const String& p_context, const String& p_texture_name) const;
	const RDC::TextureFormat get_texture_format(
		const String& p_context, const String& p_texture_name) const;
	RID get_texture_slice(const String& p_context, const String& p_texture_name,
		const uint32_t p_layer, const uint32_t p_mipmap, const uint32_t p_layers = 1,
		const uint32_t p_mipmaps = 1);
	RID get_texture_slice_view(const String& p_context, const String& p_texture_name,
		const uint32_t p_layer, const uint32_t p_mipmap, const uint32_t p_layers = 1,
		const uint32_t p_mipmaps = 1, RD::TextureView p_view = RD::TextureView());
	Size2i get_texture_slice_size(
		const String& p_context, const String& p_texture_name, const uint32_t p_mipmap);

	void clear_context(const String& p_context);

	// Allocate shared buffers
	void allocate_blur_textures();

	// Custom data
	bool has_custom_data(const String& p_name) const;

	template <typename T>
	void set_custom_data(const String& p_name, const Ref<T>& p_data)
	{
		static_assert(std::is_base_of_v<RefCounted, T>, "Custom data must inherit RefCounted.");
		if (p_data.is_valid()) {
			data_buffers[p_name] = {
				p_data,
				{+[](RefCounted* p_obj, RenderSceneBuffersRD* p_rb) {
					static_cast<T*>(p_obj)->configure(p_rb);
				},
				+[](RefCounted* p_obj) { static_cast<T*>(p_obj)->free_data(); }}};
		}
		else if (data_buffers.has(p_name)) {
			data_buffers.erase(p_name);
		}
	}

	Ref<RefCounted> get_custom_data(const String& p_name) const;

	// Getters

	_FORCE_INLINE_ RID get_render_target() const { return render_target; }

	_FORCE_INLINE_ uint32_t get_view_count() const { return view_count; }

	_FORCE_INLINE_ Size2i get_internal_size() const { return internal_size; }

	_FORCE_INLINE_ Size2i get_target_size() const { return target_size; }

	_FORCE_INLINE_ RSE::ViewportScaling3DMode get_scaling_3d_mode() const
	{
		return scaling_3d_mode;
	}

	_FORCE_INLINE_ float get_fsr_sharpness() const { return fsr_sharpness; }

	_FORCE_INLINE_ RSE::ViewportMSAA get_msaa_3d() const { return msaa_3d; }

	_FORCE_INLINE_ RDC::TextureSamples get_texture_samples() const { return texture_samples; }

	_FORCE_INLINE_ RSE::ViewportScreenSpaceAA get_screen_space_aa() const
	{
		return screen_space_aa;
	}

	_FORCE_INLINE_ bool get_use_taa() const { return use_taa; }

	_FORCE_INLINE_ bool get_use_debanding() const { return use_debanding; }

	uint64_t get_auto_exposure_version() const { return auto_exposure_version; }

	void set_auto_exposure_version(const uint64_t p_auto_exposure_version)
	{
		auto_exposure_version = p_auto_exposure_version;
	}

	// For our internal textures we provide some easy access methods.

	_FORCE_INLINE_ bool has_internal_texture() const
	{
		return has_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR);
	}

	_FORCE_INLINE_ RID get_internal_texture() const
	{
		return get_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR);
	}

	_FORCE_INLINE_ RID get_internal_texture(const uint32_t p_layer)
	{
		return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_COLOR, p_layer, 0);
	}

	_FORCE_INLINE_ RID get_internal_texture_reactive(const uint32_t p_layer)
	{
		RD::TextureView alpha_only_view;
		alpha_only_view.swizzle_r = RDC::TEXTURE_SWIZZLE_A;
		alpha_only_view.swizzle_g = RDC::TEXTURE_SWIZZLE_A;
		alpha_only_view.swizzle_b = RDC::TEXTURE_SWIZZLE_A;
		alpha_only_view.swizzle_a = RDC::TEXTURE_SWIZZLE_A;
		return get_texture_slice_view(
			RB_SCOPE_BUFFERS, RB_TEX_COLOR, p_layer, 0, 1, 1, alpha_only_view);
	}

	_FORCE_INLINE_ RID get_color_msaa() const
	{
		return get_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA);
	}

	_FORCE_INLINE_ RID get_color_msaa(uint32_t p_layer)
	{
		return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA, p_layer, 0);
	}

	bool has_depth_texture();
	RID get_depth_texture();
	RID get_depth_texture(const uint32_t p_layer);

	RID get_depth_msaa() const { return get_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA); }

	RID get_depth_msaa(uint32_t p_layer)
	{
		return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA, p_layer, 0);
	}

	RID get_color_subsampled();
	RID get_color_msaa_subsampled();
	RID get_depth_subsampled();
	RID get_depth_msaa_subsampled();

	// back buffer (color)
	RID get_back_buffer_texture() const
	{
		// Prefer returning the dedicated backbuffer color texture if it was created. Return the
		// reused blur texture otherwise.
		if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_COLOR)) {
			return get_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_COLOR);
		}
		else if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0)) {
			return get_texture(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0);
		}
		else {
			return RID();
		}
	}

	// Upscaled.
	void ensure_upscaled();

	_FORCE_INLINE_ bool has_upscaled_texture() const
	{
		return has_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_UPSCALED);
	}

	_FORCE_INLINE_ RID get_upscaled_texture() const
	{
		return get_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_UPSCALED);
	}

	_FORCE_INLINE_ RID get_upscaled_texture(const uint32_t p_layer)
	{
		return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_COLOR_UPSCALED, p_layer, 0);
	}

	// Velocity, currently only used by TAA (Clustered) but we'll be using this in other places soon
	// too.

	void ensure_velocity();
	bool has_velocity_buffer(bool p_has_msaa);
	RID get_velocity_buffer(bool p_get_msaa);
	RID get_velocity_buffer(bool p_get_msaa, uint32_t p_layer);

	RID get_velocity_depth_buffer();

	// Samplers adjusted with the mipmap bias that is best fit for the configuration of these render
	// buffers.

	_FORCE_INLINE_ RendererRD::Samplers get_samplers() const { return samplers; }

	_FORCE_INLINE_ static RDC::TextureSamples msaa_to_samples(RSE::ViewportMSAA p_msaa)
	{
		switch (p_msaa) {
		case RSE::VIEWPORT_MSAA_DISABLED:
			return RDC::TEXTURE_SAMPLES_1;
		case RSE::VIEWPORT_MSAA_2X:
			return RDC::TEXTURE_SAMPLES_2;
		case RSE::VIEWPORT_MSAA_4X:
			return RDC::TEXTURE_SAMPLES_4;
		case RSE::VIEWPORT_MSAA_8X:
			return RDC::TEXTURE_SAMPLES_8;
		default:
			DEV_ASSERT(false && "Unknown MSAA option.");
			return RDC::TEXTURE_SAMPLES_1;
		}
	}

	static uint32_t get_color_usage_bits(bool p_resolve, bool p_msaa, bool p_storage);
	static RDC::DataFormat get_depth_format(bool p_resolve, bool p_msaa, bool p_storage);
	static uint32_t get_depth_usage_bits(bool p_resolve, bool p_msaa, bool p_storage);
	static RDC::DataFormat get_velocity_format();
	static uint32_t get_velocity_usage_bits(bool p_resolve, bool p_msaa, bool p_storage);
	static RDC::DataFormat get_vrs_format();
	static uint32_t get_vrs_usage_bits();

private:

	// For color and depth as exposed to extensions:
	// - we need separately named functions to access the layer,
	// - we don't output an error for missing buffers but just return an empty RID.
	RID _get_color_texture(bool p_msaa = false)
	{
		if (p_msaa) {
			if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA)) {
				return get_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA);
			}
			else {
				return RID();
			}
		}
		else if (has_internal_texture()) {
			return get_internal_texture();
		}
		else {
			return RID();
		}
	}

	RID _get_color_layer(const uint32_t p_layer, bool p_msaa = false)
	{
		if (p_msaa) {
			if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA)) {
				return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA, p_layer, 0);
			}
			else {
				return RID();
			}
		}
		else if (has_internal_texture()) {
			return get_internal_texture(p_layer);
		}
		else {
			return RID();
		}
	}

	RID _get_depth_texture(bool p_msaa = false)
	{
		if (p_msaa) {
			if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA)) {
				return get_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA);
			}
			else {
				return RID();
			}
		}
		else if (has_depth_texture()) {
			return get_depth_texture();
		}
		else {
			return RID();
		}
	}

	RID _get_depth_layer(const uint32_t p_layer, bool p_msaa = false)
	{
		if (p_msaa) {
			if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA)) {
				return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA, p_layer, 0);
			}
			else {
				return RID();
			}
		}
		else if (has_depth_texture()) {
			return get_depth_texture(p_layer);
		}
		else {
			return RID();
		}
	}

	RID _get_velocity_texture(bool p_msaa = false)
	{
		if (has_velocity_buffer(p_msaa)) {
			return get_velocity_buffer(p_msaa);
		}
		else {
			return RID();
		}
	}

	RID _get_velocity_layer(const uint32_t p_layer, bool p_msaa = false)
	{
		if (has_velocity_buffer(p_msaa)) {
			return get_velocity_buffer(p_msaa, p_layer);
		}
		else {
			return RID();
		}
	}

public:
	using WeightBuffers = Pair<RID, RID>;

	// 2 full size, 2 half size
	WeightBuffers weight_buffers[4]; // Only used in raster
};

#include "core/io/ip.h"

#include <cstdint>

class RendererSceneRenderRD;

namespace RendererRD
{

typedef int32_t ForwardID;

enum ForwardIDType
{
	FORWARD_ID_TYPE_OMNI_LIGHT,
	FORWARD_ID_TYPE_SPOT_LIGHT,
	FORWARD_ID_TYPE_REFLECTION_PROBE,
	FORWARD_ID_TYPE_DECAL,
	FORWARD_ID_TYPE_AREA_LIGHT,
	FORWARD_ID_MAX,
};

namespace ForwardIDStorage
{
using ForwardIDAllocator = Pair<LocalVector<bool>, Pair<LocalVector<uint8_t>, LocalVector<uint64_t>>>;

inline ForwardIDAllocator* allocators = nullptr;

void initialize();
void reset();
_FORCE_INLINE_ bool uses_forward_ids() { return allocators != nullptr; }
ForwardID allocate_forward_id(ForwardIDType p_type);
void free_forward_id(ForwardIDType p_type, ForwardID p_id);
void map_forward_id(ForwardIDType p_type, ForwardID p_id, uint32_t p_index, uint64_t p_last_pass);
} // namespace ForwardIDStorage

} // namespace RendererRD

class ClusterBuilderRD;
class ClusterBuilderSharedDataRD;
class RenderDataRD;

namespace RendererRD
{


class LightStorage
{
public:
	enum ShadowAtlastQuadrant : uint32_t
	{
		QUADRANT_SHIFT = 27,
		OMNI_LIGHT_FLAG = 1 << 26,
		SHADOW_INDEX_MASK = OMNI_LIGHT_FLAG - 1,
		SHADOW_INVALID = 0xFFFFFFFF
	};

	using Light = RendererLight;

	using RendererShadowTransform = std::tuple<Projection, Transform3D, float, float, float, float, float, Rect2, Vector2>;

	struct LightInstance
	{
		using ShadowTransform = RendererShadowTransform;

		RSE::LightType light_type = RSE::LIGHT_DIRECTIONAL;
		ShadowTransform shadow_transform[6];

		AABB aabb;
		RID self;
		RID light;
		Transform3D transform;

		Vector3 light_vector;
		Vector3 spot_vector;
		float linear_att = 0.0;

		uint64_t shadow_pass = 0;
		uint64_t last_scene_pass = 0;
		uint64_t last_scene_shadow_pass = 0;
		uint64_t last_pass = 0;
		uint32_t cull_mask = 0;
		uint32_t light_directional_index = 0;

		Rect2 directional_rect;
		HashSet<RID> shadow_atlases;
		ForwardID forward_id = -1;

		LightInstance() {}
	};

	struct LightData
	{
		float position[3];
		float inv_radius;
		float direction[3];
		float size;
		float color[3];
		float attenuation;
		float area_width[3];
		float inv_spot_attenuation;
		float area_height[3];
		float cos_spot_angle;
		float specular_amount;
		float shadow_opacity;
		float pad[2];
		float atlas_rect[4];
		float shadow_matrix[16];
		float shadow_bias;
		float shadow_normal_bias;
		float transmittance_bias;
		float soft_shadow_size;
		float soft_shadow_scale;
		uint32_t mask;
		float volumetric_fog_energy;
		uint32_t bake_mode;
		float projector_rect[4];
	};


	struct DirectionalLightData
	{
		float direction[3];
		float energy;
		float color[3];
		float size;
		float specular;
		uint32_t mask;
		float softshadow_angle;
		float soft_shadow_scale;
		uint32_t blend_splits;
		float shadow_opacity;
		float fade_from;
		float fade_to;
		uint32_t pad[2];
		uint32_t bake_mode;
		float volumetric_fog_energy;
		float shadow_bias[4];
		float shadow_normal_bias[4];
		float shadow_transmittance_bias[4];
		float shadow_z_range[4];
		float shadow_range_begin[4];
		float shadow_split_offsets[4];
		float shadow_matrices[4][16];
		float uv_scale1[2];
		float uv_scale2[2];
		float uv_scale3[2];
		float uv_scale4[2];
	};

	struct ReflectionProbe
	{
		RSE::ReflectionProbeUpdateMode update_mode = RSE::REFLECTION_PROBE_UPDATE_ONCE;
		float intensity = 1.0;
		float blend_distance = 1.0;
		RSE::ReflectionProbeAmbientMode ambient_mode = RSE::REFLECTION_PROBE_AMBIENT_ENVIRONMENT;
		Color ambient_color;
		float ambient_color_energy = 1.0;
		float max_distance = 0;
		Vector3 size = Vector3(20, 20, 20);
		Vector3 origin_offset;
		bool interior = false;
		bool box_projection = false;
		bool enable_shadows = false;
		uint32_t cull_mask = (1 << 20) - 1;
		uint32_t reflection_mask = (1 << 20) - 1;
		float mesh_lod_threshold = 0.01;
		float baked_exposure = 1.0;

		Dependency dependency;
	};

	using ReflectionAtlasReflection = Pair<RID, RendererRD::SkyRD::ReflectionData>;
	using ReflectionAtlas = std::tuple<int, int, int, float, bool, RID, RID, std::array<RID, 6>, std::array<RID, 6>, RID, RID, Vector<ReflectionAtlasReflection>, Ref<RenderSceneBuffersRD>, ClusterBuilderRD*>;

	using ReflectionProbeInstance = RendererReflectionProbeInstance;

	enum
	{
		REFLECTION_AMBIENT_DISABLED = 0,
		REFLECTION_AMBIENT_ENVIRONMENT = 1,
		REFLECTION_AMBIENT_COLOR = 2,
	};

	struct ReflectionData
	{
		float box_extents[3];
		float index;
		float box_offset[3];
		uint32_t mask;
		float ambient[3];
		float intensity;
		float blend_distance;
		uint32_t exterior;
		uint32_t box_project;
		uint32_t ambient_mode;
		float exposure_normalization;
		uint32_t pad0;
		uint32_t pad1;
		uint32_t pad2;
		float local_matrix[16];
	};


	using Lightmap = RendererLightmap;
	using LightmapInstance = RendererLightmapInstance;


	using ShadowAtlas = RendererShadowAtlasT<uint32_t>;

	using ShadowCubemap = Pair<RID, std::array<RID, 6>>;

	/* Static Storage State */
	static inline uint32_t max_cluster_elements = 512;
	static inline RID_Owner<Light, true> light_owner;
	static inline RID_Owner<LightInstance> light_instance_owner;

	static inline uint32_t max_lights = 0;
	static inline uint32_t omni_light_count = 0;
	static inline uint32_t spot_light_count = 0;
	static inline uint32_t area_light_count = 0;
	static inline LightData* omni_lights = nullptr;
	static inline LightData* spot_lights = nullptr;
	static inline LightData* area_lights = nullptr;
	static inline InstanceSort<LightInstance, Light>* omni_light_sort = nullptr;
	static inline InstanceSort<LightInstance, Light>* spot_light_sort = nullptr;
	static inline InstanceSort<LightInstance, Light>* area_light_sort = nullptr;
	static inline RID omni_light_buffer;
	static inline RID spot_light_buffer;
	static inline RID area_light_buffer;

	static inline uint32_t max_directional_lights = 0;
	static inline DirectionalLightData* directional_lights = nullptr;
	static inline RID directional_light_buffer;

	static inline RID_Owner<ReflectionProbe, true> reflection_probe_owner;
	static inline RID_Owner<ReflectionAtlas> reflection_atlas_owner;
	static inline RID_Owner<ReflectionProbeInstance> reflection_probe_instance_owner;

	static inline uint32_t max_reflections = 0;
	static inline uint32_t reflection_count = 0;
	static inline ReflectionData* reflections = nullptr;
	static inline InstanceSort<ReflectionProbeInstance>* reflection_sort = nullptr;
	static inline RID reflection_buffer;

	static inline bool using_lightmap_array = false;
	static inline Vector<RID> lightmap_textures;
	static inline uint64_t lightmap_array_version = 0;
	static inline float lightmap_probe_capture_update_speed = 4;
	static inline RID_Owner<Lightmap, true> lightmap_owner;
	static inline Vector<RID> shadowmask_textures;
	static inline RID_Owner<LightmapInstance> lightmap_instance_owner;

	static inline uint64_t shadow_atlas_realloc_tolerance_msec = 500;
	static inline RID_Owner<ShadowAtlas> shadow_atlas_owner;
	static inline RID directional_shadow_depth;
	static inline RID directional_shadow_fb;
	static inline int directional_shadow_light_count = 0;
	static inline int directional_shadow_size = 0;
	static inline bool directional_shadow_use_16_bits = true;
	static inline int directional_shadow_current_light = 0;
	static inline HashMap<int, ShadowCubemap> shadow_cubemaps;

	static inline bool shadow_cubemaps_used = false;
	static inline bool shadow_dual_paraboloid_used = false;

	/* Internal static helper functions */
	static ForwardIDType _light_type_to_forward_id_type(RSE::LightType p_type);
	static void _reflection_atlas_clear(ReflectionAtlas* p_reflection_atlas);
	static void _update_shadow_atlas(ShadowAtlas* shadow_atlas);
	static void _shadow_atlas_invalidate_shadow(RendererShadowAtlasShadow* p_shadow,
		RID p_atlas, ShadowAtlas* p_shadow_atlas, uint32_t p_quadrant, uint32_t p_shadow_idx);
	static bool _shadow_atlas_find_shadow(ShadowAtlas* shadow_atlas, int* p_in_quadrants,
		int p_quadrant_count, int p_current_subdiv, uint64_t p_tick, int& r_quadrant,
		int& r_shadow);
	static bool _shadow_atlas_find_omni_shadows(ShadowAtlas* shadow_atlas, int* p_in_quadrants,
		int p_quadrant_count, int p_current_subdiv, uint64_t p_tick, int& r_quadrant,
		int& r_shadow);
	static ShadowCubemap* _get_shadow_cubemap(int p_size);

public:
	LightStorage() = delete;
	LightStorage(const LightStorage&) = delete;
	LightStorage& operator=(const LightStorage&) = delete;
	~LightStorage() = delete;

	static void initialize();
    static void finalize();
	static bool free(RID p_rid);

	static void set_max_cluster_elements(const uint32_t p_max_cluster_elements)
	{
		max_cluster_elements = p_max_cluster_elements;
		set_max_reflection_probes(p_max_cluster_elements);
		set_max_lights(p_max_cluster_elements);
	}

	static uint32_t get_max_cluster_elements() { return max_cluster_elements; }

	/* Light API */
	static Light* get_light(RID p_rid) { return light_owner.get_or_null(p_rid); }

	static bool owns_light(RID p_rid) { return light_owner.owns(p_rid); }

	static void _light_initialize(RID p_rid, RSE::LightType p_type);

	static RID directional_light_allocate();
	static void directional_light_initialize(RID p_light);
	static RID omni_light_allocate();
	static void omni_light_initialize(RID p_light);
	static RID spot_light_allocate();
	static void spot_light_initialize(RID p_light);
	static RID area_light_allocate();
	static void area_light_initialize(RID p_light);

	static void light_free(RID p_rid);
	static void light_set_color(RID p_light, const Color& p_color);
	static void light_set_param(RID p_light, RSE::LightParam p_param, float p_value);
	static void light_set_shadow(RID p_light, bool p_enabled);
	static void light_set_projector(RID p_light, RID p_texture);
	static void light_set_negative(RID p_light, bool p_enable);
	static void light_set_cull_mask(RID p_light, uint32_t p_mask);
	static void light_set_distance_fade(
		RID p_light, bool p_enabled, float p_begin, float p_shadow, float p_length);
	static void light_set_reverse_cull_face_mode(RID p_light, bool p_enabled);
	static void light_set_shadow_caster_mask(RID p_light, uint32_t p_caster_mask);
	static uint32_t light_get_shadow_caster_mask(RID p_light);
	static void light_set_bake_mode(RID p_light, RSE::LightBakeMode p_bake_mode);
	static void light_set_max_sdfgi_cascade(RID p_light, uint32_t p_cascade);

	static void light_omni_set_shadow_mode(RID p_light, RSE::LightOmniShadowMode p_mode);
	static void light_directional_set_shadow_mode(
		RID p_light, RSE::LightDirectionalShadowMode p_mode);
	static void light_directional_set_blend_splits(RID p_light, bool p_enable);
	static bool light_directional_get_blend_splits(RID p_light);
	static void light_directional_set_sky_mode(RID p_light, RSE::LightDirectionalSkyMode p_mode);
	static RSE::LightDirectionalSkyMode light_directional_get_sky_mode(RID p_light);

	static RSE::LightDirectionalShadowMode light_directional_get_shadow_mode(RID p_light);
	static RSE::LightOmniShadowMode light_omni_get_shadow_mode(RID p_light);
	static void light_area_set_size(RID p_light, const Vector2& p_size);
	static Vector2 light_area_get_size(RID p_light);
	static void light_area_set_normalize_energy(RID p_light, bool p_enabled);
	static bool light_area_get_normalize_energy(RID p_light);
	static void light_area_set_texture(RID p_light, RID p_texture);
	static RID light_area_get_texture(RID p_light);

	static RSE::LightType light_get_type(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, RSE::LIGHT_DIRECTIONAL);
		return light->type;
	}

	static AABB light_get_aabb(RID p_light);

	static float light_get_param(RID p_light, RSE::LightParam p_param)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, 0);
		return light->param[p_param];
	}

	_FORCE_INLINE_ static RID light_get_projector(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, RID());
		return light->projector;
	}

	static Color light_get_color(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, Color());
		return light->color;
	}

	_FORCE_INLINE_ static bool light_is_distance_fade_enabled(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		return light ? light->distance_fade : false;
	}

	_FORCE_INLINE_ static float light_get_distance_fade_begin(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		return light ? light->distance_fade_begin : 0.0f;
	}

	_FORCE_INLINE_ static float light_get_distance_fade_shadow(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		return light ? light->distance_fade_shadow : 0.0f;
	}

	_FORCE_INLINE_ static float light_get_distance_fade_length(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		return light ? light->distance_fade_length : 0.0f;
	}

	static bool light_has_shadow(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, false);
		return light->shadow;
	}

	static bool light_has_projector(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, false);
		return TextureStorage::owns_texture(light->projector);
	}

	_FORCE_INLINE_ static bool light_is_negative(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, false);
		return light->negative;
	}

	_FORCE_INLINE_ static float light_get_transmittance_bias(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, 0.0);
		return light->param[RSE::LIGHT_PARAM_TRANSMITTANCE_BIAS];
	}

	static bool light_get_reverse_cull_face_mode(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, false);
		return light->reverse_cull;
	}

	static RSE::LightBakeMode light_get_bake_mode(RID p_light);
	static uint32_t light_get_max_sdfgi_cascade(RID p_light);
	static uint64_t light_get_version(RID p_light);
	static uint32_t light_get_cull_mask(RID p_light);
	static Dependency* light_get_dependency(RID p_light);

	/* Light Instance API */
	static LightInstance* get_light_instance(RID p_rid)
	{
		return light_instance_owner.get_or_null(p_rid);
	}

	static bool owns_light_instance(RID p_rid) { return light_instance_owner.owns(p_rid); }

	static RID light_instance_create(RID p_light);
	static void light_instance_free(RID p_light);
	static void light_instance_set_transform(RID p_light_instance, const Transform3D& p_transform);
	static void light_instance_set_aabb(RID p_light_instance, const AABB& p_aabb);
	static void light_instance_set_shadow_transform(RID p_light_instance,
		const Projection& p_projection, const Transform3D& p_transform, float p_far, float p_split,
		int p_pass, float p_shadow_texel_size, float p_bias_scale = 1.0, float p_range_begin = 0,
		const Vector2& p_uv_scale = Vector2());
	static void light_instance_mark_visible(RID p_light_instance);

	static bool light_instance_is_shadow_visible_at_position(
		RID p_light_instance, const Vector3& p_position)
	{
		const LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
		ERR_FAIL_NULL_V(light_instance, false);
		const Light* light = light_owner.get_or_null(light_instance->light);
		ERR_FAIL_NULL_V(light, false);
		if (!light->shadow) {
			return false;
		}
		if (!light->distance_fade) {
			return true;
		}
		real_t distance = p_position.distance_to(light_instance->transform.origin);
		if (distance > light->distance_fade_shadow + light->distance_fade_length) {
			return false;
		}
		return true;
	}

	_FORCE_INLINE_ static RID light_instance_get_base_light(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->light : RID();
	}

	_FORCE_INLINE_ static Transform3D light_instance_get_base_transform(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->transform : Transform3D();
	}

	_FORCE_INLINE_ static AABB light_instance_get_base_aabb(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->aabb : AABB();
	}

	_FORCE_INLINE_ static void light_instance_set_cull_mask(
		RID p_light_instance, uint32_t p_cull_mask)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		if (li) {
			li->cull_mask = p_cull_mask;
		}
	}

	_FORCE_INLINE_ static uint32_t light_instance_get_cull_mask(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->cull_mask : 0;
	}

	_FORCE_INLINE_ static Rect2 light_instance_get_shadow_atlas_rect(
		RID p_light_instance, RID p_shadow_atlas, Vector2i& r_omni_offset)
	{
		ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_shadow_atlas);
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		ERR_FAIL_NULL_V(shadow_atlas, Rect2());
		ERR_FAIL_NULL_V(li, Rect2());
		uint32_t key = std::get<9>(*shadow_atlas)[li->self];

		uint32_t quadrant = (key >> QUADRANT_SHIFT) & 0x3;
		uint32_t shadow = key & SHADOW_INDEX_MASK;
		ERR_FAIL_COND_V(
			shadow >= (uint32_t)std::get<1>(std::get<0>(*shadow_atlas)[quadrant]).size(), Rect2());

		uint32_t atlas_size = std::get<3>(*shadow_atlas);
		uint32_t quadrant_size = atlas_size >> 1;
		uint32_t x = (quadrant & 1) * quadrant_size;
		uint32_t y = (quadrant >> 1) * quadrant_size;

		uint32_t shadow_size = (quadrant_size / std::get<0>(std::get<0>(*shadow_atlas)[quadrant]));
		x += (shadow % std::get<0>(std::get<0>(*shadow_atlas)[quadrant])) * shadow_size;
		y += (shadow / std::get<0>(std::get<0>(*shadow_atlas)[quadrant])) * shadow_size;

		if (key & OMNI_LIGHT_FLAG) {
			if (((shadow + 1) % std::get<0>(std::get<0>(*shadow_atlas)[quadrant])) == 0) {
				r_omni_offset.x = 1 - int(std::get<0>(std::get<0>(*shadow_atlas)[quadrant]));
				r_omni_offset.y = 1;
			}
			else {
				r_omni_offset.x = 1;
				r_omni_offset.y = 0;
			}
		}
		uint32_t width = shadow_size;
		uint32_t height = shadow_size;
		return Rect2(x / float(std::get<3>(*shadow_atlas)), y / float(std::get<3>(*shadow_atlas)),
			width / float(std::get<3>(*shadow_atlas)), height / float(std::get<3>(*shadow_atlas)));
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_texel_size(
		RID p_light_instance, RID p_shadow_atlas)
	{
		ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_shadow_atlas);
		ERR_FAIL_NULL_V(shadow_atlas, 0);
		uint32_t key = std::get<9>(*shadow_atlas)[p_light_instance];
		uint32_t quadrant = (key >> QUADRANT_SHIFT) & 0x3;
		uint32_t quadrant_size = std::get<3>(*shadow_atlas) >> 1;
		uint32_t shadow_size = (quadrant_size / std::get<0>(std::get<0>(*shadow_atlas)[quadrant]));
		return float(1.0) / shadow_size;
	}

	_FORCE_INLINE_ static Projection light_instance_get_shadow_camera(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<0>(li->shadow_transform[p_index]) : Projection();
	}

	_FORCE_INLINE_ static Transform3D light_instance_get_shadow_transform(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<1>(li->shadow_transform[p_index]) : Transform3D();
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_bias_scale(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<4>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_range(RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<2>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_range_begin(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<6>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static Vector2 light_instance_get_shadow_uv_scale(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<8>(li->shadow_transform[p_index]) : Vector2();
	}

	_FORCE_INLINE_ static void light_instance_set_directional_shadow_atlas_rect(
		RID p_light_instance, int p_index, const Rect2 p_atlas_rect)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		if (li) {
			std::get<7>(li->shadow_transform[p_index]) = p_atlas_rect;
		}
	}

	_FORCE_INLINE_ static Rect2 light_instance_get_directional_shadow_atlas_rect(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<7>(li->shadow_transform[p_index]) : Rect2();
	}

	_FORCE_INLINE_ static float light_instance_get_directional_shadow_split(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<3>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static float light_instance_get_directional_shadow_texel_size(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<5>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static void light_instance_set_render_pass(RID p_light_instance, uint64_t p_pass)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		if (li) {
			li->last_pass = p_pass;
		}
	}

	_FORCE_INLINE_ static uint64_t light_instance_get_render_pass(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->last_pass : 0;
	}

	_FORCE_INLINE_ static void light_instance_set_shadow_pass(RID p_light_instance, uint64_t p_pass)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		if (li) {
			li->last_scene_shadow_pass = p_pass;
		}
	}

	_FORCE_INLINE_ static uint64_t light_instance_get_shadow_pass(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->last_scene_shadow_pass : 0;
	}

	_FORCE_INLINE_ static ForwardID light_instance_get_forward_id(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->forward_id : -1;
	}

	_FORCE_INLINE_ static RSE::LightType light_instance_get_type(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->light_type : RSE::LIGHT_DIRECTIONAL;
	}

	_FORCE_INLINE_ static void light_instance_set_directional_rect(
		RID p_light_instance, const Rect2& p_directional_rect)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		if (li) {
			li->directional_rect = p_directional_rect;
		}
	}

	_FORCE_INLINE_ static Rect2 light_instance_get_directional_rect(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->directional_rect : Rect2();
	}

	/* Light Data */
	static void free_light_data();
	static void set_max_lights(const uint32_t p_max_lights);

	static RID get_omni_light_buffer() { return omni_light_buffer; }

	static RID get_spot_light_buffer() { return spot_light_buffer; }

	static RID get_area_light_buffer() { return area_light_buffer; }

	static RID get_directional_light_buffer() { return directional_light_buffer; }

	static uint32_t get_max_directional_lights() { return max_directional_lights; }

	static uint32_t get_directional_light_blend_splits(uint32_t p_directional_light_count);
	static bool has_directional_shadows(const uint32_t p_directional_light_count);
	static void update_light_buffers(RenderDataRD* p_render_data, const PagedArray<RID>& p_lights,
		const Transform3D& p_camera_transform, RID p_shadow_atlas, bool p_using_shadows,
		uint32_t& r_directional_light_count, uint32_t& r_positional_light_count,
		bool& r_directional_light_soft_shadows);

	/* Reflection Probe API */
	static ReflectionProbe* get_reflection_probe(RID p_rid)
	{
		return reflection_probe_owner.get_or_null(p_rid);
	}

	static bool owns_reflection_probe(RID p_rid) { return reflection_probe_owner.owns(p_rid); }

	static RID reflection_probe_allocate();
	static void reflection_probe_initialize(RID p_reflection_probe);
	static void reflection_probe_free(RID p_rid);

	static void reflection_probe_set_update_mode(
		RID p_probe, RSE::ReflectionProbeUpdateMode p_mode);
	static void reflection_probe_set_intensity(RID p_probe, float p_intensity);
	static void reflection_probe_set_blend_distance(RID p_probe, float p_blend_distance);
	static void reflection_probe_set_ambient_mode(
		RID p_probe, RSE::ReflectionProbeAmbientMode p_mode);
	static void reflection_probe_set_ambient_color(RID p_probe, const Color& p_color);
	static void reflection_probe_set_ambient_energy(RID p_probe, float p_energy);
	static void reflection_probe_set_max_distance(RID p_probe, float p_distance);
	static void reflection_probe_set_size(RID p_probe, const Vector3& p_size);
	static void reflection_probe_set_origin_offset(RID p_probe, const Vector3& p_offset);
	static void reflection_probe_set_as_interior(RID p_probe, bool p_enable);
	static void reflection_probe_set_enable_box_projection(RID p_probe, bool p_enable);
	static void reflection_probe_set_enable_shadows(RID p_probe, bool p_enable);
	static void reflection_probe_set_cull_mask(RID p_probe, uint32_t p_layers);
	static void reflection_probe_set_reflection_mask(RID p_probe, uint32_t p_layers);
	static void reflection_probe_set_resolution(RID p_probe, int p_resolution);
	static void reflection_probe_set_mesh_lod_threshold(RID p_probe, float p_ratio);
	static void reflection_probe_set_baked_exposure(RID p_probe, float p_exposure);

	static AABB reflection_probe_get_aabb(RID p_probe);
	static RSE::ReflectionProbeUpdateMode reflection_probe_get_update_mode(RID p_probe);
	static uint32_t reflection_probe_get_cull_mask(RID p_probe);
	static uint32_t reflection_probe_get_reflection_mask(RID p_probe);
	static Vector3 reflection_probe_get_size(RID p_probe);
	static Vector3 reflection_probe_get_origin_offset(RID p_probe);
	static float reflection_probe_get_origin_max_distance(RID p_probe);
	static float reflection_probe_get_mesh_lod_threshold(RID p_probe);
	static float reflection_probe_get_baked_exposure(RID p_probe);
	static bool reflection_probe_renders_shadows(RID p_probe);

	static float reflection_probe_get_intensity(RID p_probe);
	static float reflection_probe_get_blend_distance(RID p_probe);
	static bool reflection_probe_is_interior(RID p_probe);
	static bool reflection_probe_is_box_projection(RID p_probe);
	static RSE::ReflectionProbeAmbientMode reflection_probe_get_ambient_mode(RID p_probe);
	static Color reflection_probe_get_ambient_color(RID p_probe);
	static float reflection_probe_get_ambient_color_energy(RID p_probe);
	static Dependency* reflection_probe_get_dependency(RID p_probe);

	/* Reflection Atlas API */
	static bool owns_reflection_atlas(RID p_rid) { return reflection_atlas_owner.owns(p_rid); }

	static RID reflection_atlas_create();
	static void reflection_atlas_free(RID p_ref_atlas);
	static void reflection_atlas_set_size(
		RID p_ref_atlas, int p_reflection_size, int p_reflection_count);
	static int reflection_atlas_get_size(RID p_ref_atlas);

	_FORCE_INLINE_ static RID reflection_atlas_get_texture(RID p_ref_atlas)
	{
		ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_ref_atlas);
		return atlas ? std::get<5>(*atlas) : RID();
	}

	_FORCE_INLINE_ static int reflection_atlas_get_texture_size(RID p_ref_atlas)
	{
		ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_ref_atlas);
		return atlas ? std::get<2>(*atlas) : 0;
	}

	_FORCE_INLINE_ static float reflection_atlas_get_border_size(RID p_ref_atlas)
	{
		ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_ref_atlas);
		return atlas ? std::get<3>(*atlas) : 0.0f;
	}

	/* Reflection Probe Instance API */
	static ReflectionProbeInstance* get_reflection_probe_instance(RID p_rid)
	{
		return reflection_probe_instance_owner.get_or_null(p_rid);
	}

	static bool owns_reflection_probe_instance(RID p_rid)
	{
		return reflection_probe_instance_owner.owns(p_rid);
	}

	static RID reflection_probe_instance_create(RID p_probe);
	static void reflection_probe_instance_free(RID p_instance);
	static void reflection_probe_instance_set_transform(
		RID p_instance, const Transform3D& p_transform);
	static bool reflection_probe_has_atlas_index(RID p_instance);
	static void reflection_probe_release_atlas_index(RID p_instance);
	static bool reflection_probe_instance_needs_redraw(RID p_instance);
	static bool reflection_probe_instance_has_reflection(RID p_instance);
	static bool reflection_probe_instance_begin_render(RID p_instance, RID p_reflection_atlas);
	static bool reflection_probe_instance_end_render(RID p_instance, RID p_reflection_atlas);
	static Ref<RenderSceneBuffers> reflection_probe_atlas_get_render_buffers(
		RID p_reflection_atlas);
	static bool reflection_probe_instance_postprocess_step(RID p_instance);

	static uint32_t reflection_probe_instance_get_resolution(RID p_instance);
	static RID reflection_probe_instance_get_framebuffer(RID p_instance, int p_index);
	static RID reflection_probe_instance_get_depth_framebuffer(RID p_instance, int p_index);

	_FORCE_INLINE_ static RID reflection_probe_instance_get_probe(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? std::get<0>(*rpi) : RID();
	}

	_FORCE_INLINE_ static ForwardID reflection_probe_instance_get_forward_id(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? std::get<8>(*rpi) : 0;
	}

	_FORCE_INLINE_ static void reflection_probe_instance_set_cull_mask(
		RID p_instance, uint32_t p_render_pass)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		if (rpi) {
			std::get<7>(*rpi) = p_render_pass;
		}
	}

	_FORCE_INLINE_ static void reflection_probe_instance_set_render_pass(
		RID p_instance, uint32_t p_render_pass)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		if (rpi) {
			std::get<6>(*rpi) = p_render_pass;
		}
	}

	_FORCE_INLINE_ static uint32_t reflection_probe_instance_get_render_pass(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? std::get<6>(*rpi) : 0;
	}

	_FORCE_INLINE_ static Transform3D reflection_probe_instance_get_transform(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? std::get<9>(*rpi) : Transform3D();
	}

	_FORCE_INLINE_ static int reflection_probe_instance_get_atlas_index(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? std::get<1>(*rpi) : -1;
	}

	static ClusterBuilderRD* reflection_probe_instance_get_cluster_builder(
		RID p_instance, ClusterBuilderSharedDataRD* p_cluster_builder_shared);

	/* Reflection Data Helpers */
	static void free_reflection_data();
	static void set_max_reflection_probes(const uint32_t p_max_reflection_probes);

	static RID get_reflection_probe_buffer() { return reflection_buffer; }

	static void update_reflection_probe_buffer(RenderDataRD* p_render_data,
		const PagedArray<RID>& p_reflections, const Transform3D& p_camera_inverse_transform,
		RID p_environment);
	static RDC::DataFormat get_reflection_probe_color_format();
	static uint32_t get_reflection_probe_color_usage_bits(bool p_storage);
	static RDC::DataFormat get_reflection_probe_depth_format();
	static uint32_t get_reflection_probe_depth_usage_bits();

	/* Lightmap API */
	static Lightmap* get_lightmap(RID p_rid) { return lightmap_owner.get_or_null(p_rid); }

	static bool owns_lightmap(RID p_rid) { return lightmap_owner.owns(p_rid); }

	static RID lightmap_allocate();
	static void lightmap_initialize(RID p_lightmap);
	static void lightmap_free(RID p_rid);

	static void lightmap_set_textures(RID p_lightmap, RID p_light, bool p_uses_spherical_harmonics);
	static void lightmap_set_probe_bounds(RID p_lightmap, const AABB& p_bounds);
	static void lightmap_set_probe_interior(RID p_lightmap, bool p_interior);
	static void lightmap_set_probe_capture_data(RID p_lightmap, const PackedVector3Array& p_points,
		const PackedColorArray& p_point_sh, const PackedInt32Array& p_tetrahedra,
		const PackedInt32Array& p_bsp_tree);
	static void lightmap_set_baked_exposure_normalization(RID p_lightmap, float p_exposure);
	static PackedVector3Array lightmap_get_probe_capture_points(RID p_lightmap);
	static PackedColorArray lightmap_get_probe_capture_sh(RID p_lightmap);
	static PackedInt32Array lightmap_get_probe_capture_tetrahedra(RID p_lightmap);
	static PackedInt32Array lightmap_get_probe_capture_bsp_tree(RID p_lightmap);
	static AABB lightmap_get_aabb(RID p_lightmap);
	static bool lightmap_is_interior(RID p_lightmap);
	static void lightmap_tap_sh_light(RID p_lightmap, const Vector3& p_point, Color* r_sh);
	static void lightmap_set_probe_capture_update_speed(float p_speed);
	static Dependency* lightmap_get_dependency(RID p_lightmap);

	static void lightmap_set_shadowmask_textures(RID p_lightmap, RID p_shadow);
	static RSE::ShadowmaskMode lightmap_get_shadowmask_mode(RID p_lightmap);
	static void lightmap_set_shadowmask_mode(RID p_lightmap, RSE::ShadowmaskMode p_mode);

	static float lightmap_get_probe_capture_update_speed()
	{
		return lightmap_probe_capture_update_speed;
	}

	_FORCE_INLINE_ static RID lightmap_get_texture(RID p_lightmap)
	{
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->light_texture : RID();
	}

	_FORCE_INLINE_ static float lightmap_get_baked_exposure_normalization(RID p_lightmap)
	{
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->baked_exposure : 1.0f;
	}

	_FORCE_INLINE_ static int32_t lightmap_get_array_index(RID p_lightmap)
	{
		ERR_FAIL_COND_V(!using_lightmap_array, -1);
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->array_index : -1;
	}

	_FORCE_INLINE_ static bool lightmap_uses_spherical_harmonics(RID p_lightmap)
	{
		ERR_FAIL_COND_V(!using_lightmap_array, false);
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->uses_spherical_harmonics : false;
	}

	_FORCE_INLINE_ static Vector2i lightmap_get_light_texture_size(RID p_lightmap)
	{
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->light_texture_size : Vector2i();
	}

	_FORCE_INLINE_ static uint64_t lightmap_array_get_version()
	{
		ERR_FAIL_COND_V(!using_lightmap_array, 0);
		return lightmap_array_version;
	}

	_FORCE_INLINE_ static int lightmap_array_get_size()
	{
		ERR_FAIL_COND_V(!using_lightmap_array, 0);
		return lightmap_textures.size();
	}

	_FORCE_INLINE_ static const Vector<RID>& lightmap_array_get_textures()
	{
		ERR_FAIL_COND_V(!using_lightmap_array, lightmap_textures);
		return lightmap_textures;
	}

	_FORCE_INLINE_ static RID shadowmask_get_texture(RID p_lightmap)
	{
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->shadow_texture : RID();
	}

	/* Lightmap Instance API */
	static LightmapInstance* get_lightmap_instance(RID p_rid)
	{
		return lightmap_instance_owner.get_or_null(p_rid);
	}

	static bool owns_lightmap_instance(RID p_rid) { return lightmap_instance_owner.owns(p_rid); }

	static RID lightmap_instance_create(RID p_lightmap);
	static void lightmap_instance_free(RID p_lightmap);
	static void lightmap_instance_set_transform(RID p_lightmap, const Transform3D& p_transform);

	_FORCE_INLINE_ static bool lightmap_instance_is_valid(RID p_lightmap_instance)
	{
		return lightmap_instance_owner.get_or_null(p_lightmap_instance) != nullptr;
	}

	_FORCE_INLINE_ static RID lightmap_instance_get_lightmap(RID p_lightmap_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_lightmap_instance);
		return li ? li->light : RID();
	}

	_FORCE_INLINE_ static Transform3D lightmap_instance_get_transform(RID p_lightmap_instance)
	{
		LightmapInstance* li = lightmap_instance_owner.get_or_null(p_lightmap_instance);
		return li ? li->second : Transform3D();
	}

	/* Shadow Atlas API */
	static bool owns_shadow_atlas(RID p_rid) { return shadow_atlas_owner.owns(p_rid); }

	static RID shadow_atlas_create();
	static void shadow_atlas_free(RID p_atlas);
	static void shadow_atlas_set_size(RID p_atlas, int p_size, bool p_16_bits = true);
	static void shadow_atlas_set_quadrant_subdivision(
		RID p_atlas, int p_quadrant, int p_subdivision);
	static bool shadow_atlas_update_light(
		RID p_atlas, RID p_light_instance, float p_coverage, uint64_t p_light_version);

	_FORCE_INLINE_ static bool shadow_atlas_owns_light_instance(RID p_atlas, RID p_light_instance)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, false);
		return std::get<9>(*atlas).has(p_light_instance);
	}

	_FORCE_INLINE_ static uint32_t shadow_atlas_get_light_instance_key(
		RID p_atlas, RID p_light_instance)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, -1);
		return std::get<9>(*atlas)[p_light_instance];
	}

	_FORCE_INLINE_ static RID shadow_atlas_get_texture(RID p_atlas)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		return atlas ? std::get<5>(*atlas) : RID();
	}

	_FORCE_INLINE_ static int shadow_atlas_get_size(RID p_atlas)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		return atlas ? std::get<3>(*atlas) : 0;
	}

	_FORCE_INLINE_ static int shadow_atlas_get_quadrant_shadow_size(
		RID p_atlas, uint32_t p_quadrant)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_quadrant, 4, 0);
		return std::get<1>(std::get<0>(*atlas)[p_quadrant]).size();
	}

	_FORCE_INLINE_ static uint32_t shadow_atlas_get_quadrant_subdivision(
		RID p_atlas, uint32_t p_quadrant)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_quadrant, 4, 0);
		return std::get<0>(std::get<0>(*atlas)[p_quadrant]);
	}

	_FORCE_INLINE_ static RID shadow_atlas_get_fb(RID p_atlas)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		return atlas ? std::get<6>(*atlas) : RID();
	}

	static void shadow_atlas_update(RID p_atlas);
	static RDC::DataFormat get_shadow_atlas_depth_format(bool p_16_bits);
	static uint32_t get_shadow_atlas_depth_usage_bits();

	/* Directional Shadow */
	static void directional_shadow_atlas_set_size(int p_size, bool p_16_bits = true);
	static int get_directional_light_shadow_size(RID p_light_instance);
	static void set_directional_shadow_count(int p_count);
	static Rect2i get_directional_shadow_rect();
	static void update_directional_shadow_atlas();

	_FORCE_INLINE_ static RID directional_shadow_get_texture() { return directional_shadow_depth; }

	_FORCE_INLINE_ static int directional_shadow_get_size() { return directional_shadow_size; }

	_FORCE_INLINE_ static RID direction_shadow_get_fb() { return directional_shadow_fb; }

	_FORCE_INLINE_ static void directional_shadow_increase_current_light()
	{
		directional_shadow_current_light++;
	}

	/* Shadow Cubemaps */
	static RID get_cubemap(int p_size);
	static RID get_cubemap_fb(int p_size, int p_pass);
	static RDC::DataFormat get_cubemap_depth_format();
	static uint32_t get_cubemap_depth_usage_bits();

	static bool get_shadow_cubemaps_used();
	static bool get_shadow_dual_paraboloid_used();
};

} // namespace RendererRD

// This is a container for data related to rendering a single frame of a viewport where we load this
// data into a UBO that can be used by the main scene shader but also by various effects.

class RenderSceneDataRD
{
public:
	bool calculate_motion_vectors = false;

	Transform3D cam_transform;
	Projection cam_projection;
	Vector2 taa_jitter;
	float taa_frame_count = 0.0f;
	uint32_t camera_visible_layers;
	bool cam_orthogonal = false;
	bool flip_y = false;

	// For billboards to cast correct shadows.
	Transform3D main_cam_transform;

	// For stereo rendering
	uint32_t view_count = 1;
	Vector3 view_eye_offset[RendererSceneRender::MAX_RENDER_VIEWS];
	Projection view_projection[RendererSceneRender::MAX_RENDER_VIEWS];

	Transform3D prev_cam_transform;
	Projection prev_cam_projection;
	Vector2 prev_taa_jitter;
	Projection prev_view_projection[RendererSceneRender::MAX_RENDER_VIEWS];

	float z_near = 0.0;
	float z_far = 0.0;

	float lod_distance_multiplier = 0.0;
	float screen_mesh_lod_threshold = 0.0;

	uint32_t directional_light_count = 0;
	float dual_paraboloid_side = 0.0;
	float opaque_prepass_threshold = 0.0;
	bool material_uv2_mode = false;
	float emissive_exposure_normalization = 0.0;
	bool shadow_pass = false;

	Size2 shadow_atlas_pixel_size;
	Size2 directional_shadow_pixel_size;

	float radiance_pixel_size;
	float radiance_border_size;
	Size2 reflection_atlas_border_size;

	float time;
	float time_step;

	Transform3D get_cam_transform() const;
	Projection get_cam_projection() const;

	uint32_t get_view_count() const;
	Vector3 get_view_eye_offset(uint32_t p_view) const;
	Projection get_view_projection(uint32_t p_view) const;

	RID create_uniform_buffer();
	void update_ubo(RID p_uniform_buffer, RSE::ViewportDebugDraw p_debug_mode, RID p_env,
		RID p_reflection_probe_instance, RID p_camera_attributes, bool p_pancake_shadows,
		const Size2i& p_screen_size, const Size2& p_viewport_size, const Color& p_default_bg_color,
		float p_luminance_multiplier, bool p_opaque_render_buffers, bool p_apply_alpha_multiplier);
	RID get_uniform_buffer() const;

	static uint32_t get_uniform_buffer_size_bytes() { return sizeof(UBODATA); }

private:
	RID uniform_buffer; // loaded into this uniform buffer (supplied externally)

	enum SceneDataFlags
	{
		SCENE_DATA_FLAGS_USE_AMBIENT_LIGHT = 1 << 0,
		SCENE_DATA_FLAGS_USE_AMBIENT_CUBEMAP = 1 << 1,
		SCENE_DATA_FLAGS_USE_REFLECTION_CUBEMAP = 1 << 2,
		SCENE_DATA_FLAGS_USE_ROUGHNESS_LIMITER = 1 << 3,
		SCENE_DATA_FLAGS_USE_FOG = 1 << 4,
		SCENE_DATA_FLAGS_USE_UV2_MATERIAL = 1 << 5,
		SCENE_DATA_FLAGS_USE_PANCAKE_SHADOWS = 1 << 6,
		SCENE_DATA_FLAGS_IN_SHADOW_PASS = 1 << 7, // Only used by Forward+ renderer.
		SCENE_DATA_FLAGS_MAX
	};

	// This struct is loaded into Set 1 - Binding 0, populated at start of rendering a frame, must
	// match with shader code
	struct UBO
	{
		float projection_matrix[16];
		float inv_projection_matrix[16];
		float inv_view_matrix[12];
		float view_matrix[12];

#ifdef REAL_T_IS_DOUBLE
		float inv_view_precision[4];
#endif

		float projection_matrix_view[RendererSceneRender::MAX_RENDER_VIEWS][16];
		float inv_projection_matrix_view[RendererSceneRender::MAX_RENDER_VIEWS][16];
		float eye_offset[RendererSceneRender::MAX_RENDER_VIEWS][4];

		float main_cam_inv_view_matrix[16];

		float viewport_size[2];
		float screen_pixel_size[2];

		float directional_penumbra_shadow_kernel[128]; // 32 vec4s
		float directional_soft_shadow_kernel[128];
		float penumbra_shadow_kernel[128];
		float soft_shadow_kernel[128];

		float shadow_atlas_pixel_size[2];
		float directional_shadow_pixel_size[2];

		float radiance_pixel_size;
		float radiance_border_size;
		float reflection_atlas_border_size[2];

		uint32_t directional_light_count;
		float dual_paraboloid_side;
		float z_far;
		float z_near;

		float roughness_limiter_amount;
		float roughness_limiter_limit;
		float opaque_prepass_threshold;
		uint32_t flags;

		float radiance_inverse_xform[12];

		float ambient_light_color_energy[4];

		float ambient_color_sky_mix;
		float fog_density;
		float fog_height;
		float fog_height_density;

		float fog_depth_curve;
		float fog_depth_begin;
		float fog_depth_end;
		float fog_sun_scatter;

		float fog_light_color[3];
		float fog_aerial_perspective;

		float time;
		float taa_frame_count; // Used to add break up samples over multiple frames. Value is an
							   // integer from 0 to taa_phase_count -1.
		float taa_jitter[2];

		float emissive_exposure_normalization; // Needed to normalize emissive when using physical
											   // units.
		float IBL_exposure_normalization;	   // Adjusts for baked exposure.
		uint32_t camera_visible_layers;
		float pass_alpha_multiplier;
	};

	using UBODATA = Pair<UBO, UBO>;
};

class RenderDataRD
{
public:
	// Access methods to expose data externally
	Ref<RenderSceneBuffers> get_render_scene_buffers() const
	{
		return render_buffers;
	}

	RenderSceneDataRD* get_render_scene_data() const { return scene_data; }

	RID get_environment() const { return environment; }

	RID get_camera_attributes() const { return camera_attributes; }

	// Members are publicly accessible within the render engine.
	Ref<RenderSceneBuffersRD> render_buffers;
	RenderSceneDataRD* scene_data = nullptr;

	const PagedArray<RenderGeometryInstance*>* instances = nullptr;
	const PagedArray<RID>* lights = nullptr;
	const PagedArray<RID>* reflection_probes = nullptr;
	const PagedArray<RID>* voxel_gi_instances = nullptr;
	const PagedArray<RID>* decals = nullptr;
	const PagedArray<RID>* lightmaps = nullptr;
	const PagedArray<RID>* fog_volumes = nullptr;
	RID environment;
	RID camera_attributes;
	RID compositor;
	RID shadow_atlas;
	RID occluder_debug_tex;
	RID reflection_atlas;
	RID reflection_probe;
	int reflection_probe_pass = 0;

	RID cluster_buffer;
	uint32_t cluster_size = 0;
	uint32_t cluster_max_elements = 0;

	uint32_t directional_light_count = 0;
	bool directional_light_soft_shadows = false;

	bool lightmap_bicubic_filter = false;

	float window_output_max_value = 1.0;

	RenderingServerTypes::RenderInfo* render_info = nullptr;

	/* Viewport data */
	bool transparent_bg = false;
	Rect2i render_region;

	/* Shadow data */
	const RendererSceneRender::RenderShadowData* render_shadows = nullptr;
	int render_shadow_count = 0;

	LocalVector<int> cube_shadows;
	LocalVector<int> shadows;
	LocalVector<int> directional_shadows;

	/* GI info */
	const RendererSceneRender::RenderSDFGIData* render_sdfgi_regions = nullptr;
	int render_sdfgi_region_count = 0;
	const RendererSceneRender::RenderSDFGIUpdateData* sdfgi_update_data = nullptr;

	uint32_t voxel_gi_count = 0;
};

#include "main/splash.gen.h"

class ClusterBuilderSharedDataRD final {
	friend class ClusterBuilderRD;

	RID sphere_vertex_buffer;
	RID sphere_vertex_array;
	RID sphere_index_buffer;
	RID sphere_index_array;
	float sphere_overfit = 0.0; // Because an icosphere is not a perfect sphere, we need to enlarge it to cover the sphere area.

	RID cone_vertex_buffer;
	RID cone_vertex_array;
	RID cone_index_buffer;
	RID cone_index_array;
	float cone_overfit = 0.0; // Because an cone mesh is not a perfect cone, we need to enlarge it to cover the actual cone area.

	RID box_vertex_buffer;
	RID box_vertex_array;
	RID box_index_buffer;
	RID box_index_array;

	enum Divisor {
		DIVISOR_1,
		DIVISOR_2,
		DIVISOR_4,
	};

	enum ClusterPipelineVersion {
		CLUSTER_PIPELINE_NORMAL,
		CLUSTER_PIPELINE_MSAA,
		CLUSTER_PIPELINE_MAX
	};

	ShaderRD cluster_render_shader{ClusterRenderShaderRD()};
	RID cluster_render_shader_version;
	RID cluster_render_shader_rid;
	RID cluster_render_shader_pipelines[CLUSTER_PIPELINE_MAX];

	ShaderRD cluster_store_shader{ClusterStoreShaderRD()};
	RID cluster_store_shader_version;
	RID cluster_store_shader_rid;
	RID cluster_store_shader_pipeline;

	ShaderRD cluster_debug_shader{ClusterDebugShaderRD()};
	RID cluster_debug_shader_version;
	RID cluster_debug_shader_rid;
	RID cluster_debug_shader_pipeline;

public:
	ClusterBuilderSharedDataRD();
	~ClusterBuilderSharedDataRD();
};

class ClusterBuilderRD final {
public:
	static constexpr float WIDE_SPOT_ANGLE_THRESHOLD_DEG = 60.0f;

	enum LightType {
		LIGHT_TYPE_OMNI,
		LIGHT_TYPE_SPOT,
		LIGHT_TYPE_AREA,
	};

	enum BoxType {
		BOX_TYPE_REFLECTION_PROBE,
		BOX_TYPE_DECAL,
	};

	enum ElementType {
		ELEMENT_TYPE_OMNI_LIGHT,
		ELEMENT_TYPE_SPOT_LIGHT,
		ELEMENT_TYPE_AREA_LIGHT,
		ELEMENT_TYPE_DECAL,
		ELEMENT_TYPE_REFLECTION_PROBE,
		ELEMENT_TYPE_MAX,
	};

private:
	ClusterBuilderSharedDataRD *shared = nullptr;

	struct RenderElementData {
		uint32_t type; // 0-4
		uint32_t touches_near;
		uint32_t touches_far;
		uint32_t original_index;
		float transform_inv[12]; // Transposed transform for less space.
		float scale[3];
		uint32_t has_wide_spot_angle;
	}; // Keep aligned to 32 bytes.

	uint32_t cluster_count_by_type[ELEMENT_TYPE_MAX] = {};
	uint32_t max_elements_by_type = 0;

	RenderElementData *render_elements = nullptr;
	uint32_t render_element_count = 0;
	uint32_t render_element_max = 0;

	Transform3D view_xform;
	Projection adjusted_projection;
	Projection projection;
	float z_far = 0;
	float z_near = 0;
	bool camera_orthogonal = false;

	enum Divisor {
		DIVISOR_1,
		DIVISOR_2,
		DIVISOR_4,
	};

	uint32_t cluster_size = 32;
	bool use_msaa = true;
	Divisor divisor = DIVISOR_4;

	Size2i screen_size;
	Size2i cluster_screen_size;

	RID framebuffer;
	RID cluster_render_buffer; // Used for creating.
	RID cluster_buffer; // Used for rendering.
	RID element_buffer; // Used for storing, to hint element touches far plane or near plane.
	uint32_t cluster_render_buffer_size = 0;
	uint32_t cluster_buffer_size = 0;

	RID cluster_render_uniform_set;
	RID cluster_store_uniform_set;

	// Persistent data.

	void _clear();


	RID state_uniform;

	RID debug_uniform_set;

public:
	void setup(Size2i p_screen_size, uint32_t p_max_elements, RID p_depth_buffer, RID p_depth_buffer_sampler, RID p_color_buffer);

	void begin(const Transform3D &p_view_transform, const Projection &p_cam_projection, bool p_flip_y);

	_FORCE_INLINE_ void add_light(LightType p_type, const Transform3D &p_transform, float p_radius, float p_spot_aperture, const Vector2 &p_area_size) {
		if (p_type == LIGHT_TYPE_OMNI && cluster_count_by_type[ELEMENT_TYPE_OMNI_LIGHT] == max_elements_by_type) {
			return; // Max number elements reached.
		}
		if (p_type == LIGHT_TYPE_SPOT && cluster_count_by_type[ELEMENT_TYPE_SPOT_LIGHT] == max_elements_by_type) {
			return; // Max number elements reached.
		}
		if (p_type == LIGHT_TYPE_AREA && cluster_count_by_type[ELEMENT_TYPE_AREA_LIGHT] == max_elements_by_type) {
			return; // Max number elements reached.
		}

		RenderElementData &e = render_elements[render_element_count];

		Transform3D xform = view_xform * p_transform;

		float radius = xform.basis.get_uniform_scale();
		if (radius < 0.98 || radius > 1.02) {
			xform.basis.orthonormalize();
		}

		radius *= p_radius;

		// Spotlights with wide angle are trated as Omni lights.
		// If the spot angle is above the threshold, we need a sphere instead of a cone for building the clusters
		// since the cone gets too flat/large (spot angle close to 90 degrees) or
		// can't even cover the affected area of the light (spot angle above 90 degrees).
		if (p_type == LIGHT_TYPE_OMNI || (p_type == LIGHT_TYPE_SPOT && p_spot_aperture > WIDE_SPOT_ANGLE_THRESHOLD_DEG)) {
			radius *= shared->sphere_overfit; // Overfit icosphere.

			float depth = -xform.origin.z;
			if (camera_orthogonal) {
				e.touches_near = (depth - radius) < z_near;
			} else {
				// Contains camera inside light.
				float radius2 = radius * shared->sphere_overfit; // Overfit again for outer size (camera may be outside actual sphere but behind an icosphere vertex)
				e.touches_near = xform.origin.length_squared() < radius2 * radius2;
			}

			e.touches_far = (depth + radius) > z_far;
			e.scale[0] = radius;
			e.scale[1] = radius;
			e.scale[2] = radius;
			if (p_type == LIGHT_TYPE_OMNI) {
				e.type = ELEMENT_TYPE_OMNI_LIGHT;
				e.original_index = cluster_count_by_type[ELEMENT_TYPE_OMNI_LIGHT];
				cluster_count_by_type[ELEMENT_TYPE_OMNI_LIGHT]++;
			} else { // LIGHT_TYPE_SPOT with wide angle.
				e.type = ELEMENT_TYPE_SPOT_LIGHT;
				e.has_wide_spot_angle = true;
				e.original_index = cluster_count_by_type[ELEMENT_TYPE_SPOT_LIGHT];
				cluster_count_by_type[ELEMENT_TYPE_SPOT_LIGHT]++;
			}

			RendererRD::MaterialStorage::store_transform_transposed_3x4(xform, e.transform_inv);

		} else if (p_type == LIGHT_TYPE_SPOT) { /*LIGHT_TYPE_SPOT with no wide angle*/
			radius *= shared->cone_overfit; // Overfit cone.

			real_t len = Math::tan(Math::deg_to_rad(p_spot_aperture)) * radius;
			// Approximate, probably better to use a cone support function.
			float max_d = -1e20;
			float min_d = 1e20;
#define CONE_MINMAX(m_x, m_y) \
	{ \
		float d = -xform.xform(Vector3(len * m_x, len * m_y, -radius)).z; \
		min_d = MIN(d, min_d); \
		max_d = MAX(d, max_d); \
	}

			CONE_MINMAX(1, 1);
			CONE_MINMAX(-1, 1);
			CONE_MINMAX(-1, -1);
			CONE_MINMAX(1, -1);
#undef CONE_MINMAX

			if (camera_orthogonal) {
				e.touches_near = min_d < z_near;
			} else {
				Plane base_plane(-xform.basis.get_column(Vector3::AXIS_Z), xform.origin);
				float dist = base_plane.distance_to(Vector3());
				if (dist >= 0 && dist < radius) {
					// Contains camera inside light, check angle.
					float angle = Math::rad_to_deg(Math::acos((-xform.origin.normalized()).dot(-xform.basis.get_column(Vector3::AXIS_Z))));
					e.touches_near = angle < p_spot_aperture * 1.05; //overfit aperture a little due to cone overfit
				} else {
					e.touches_near = false;
				}
			}

			e.touches_far = max_d > z_far;
			e.scale[0] = len * shared->cone_overfit;
			e.scale[1] = len * shared->cone_overfit;
			e.scale[2] = radius;
			e.has_wide_spot_angle = false;
			e.type = ELEMENT_TYPE_SPOT_LIGHT;
			e.original_index = cluster_count_by_type[ELEMENT_TYPE_SPOT_LIGHT];

			RendererRD::MaterialStorage::store_transform_transposed_3x4(xform, e.transform_inv);

			cluster_count_by_type[ELEMENT_TYPE_SPOT_LIGHT]++;
		} else { /* LIGHT_TYPE_AREA */
			Vector3 scale = Vector3(p_area_size.x / 2.0 + radius, p_area_size.y / 2.0 + radius, radius / 2.0);

			for (uint32_t i = 0; i < 3; i++) {
				float s = xform.basis.rows[i].length();
				//scale[i] *= s; // lights ignore scale
				xform.basis.rows[i] /= s;
			}
			xform.origin -= xform.basis.get_column(Vector3::AXIS_Z) * scale.z; // translate center to center of box

			float depth = -xform.origin.z;
			float box_depth = Math::abs(xform.basis.xform_inv(Vector3(0, 0, -1)).dot(scale));

			if (camera_orthogonal) {
				e.touches_near = (depth - box_depth) < z_near;
			} else {
				// Contains camera inside box.
				Vector3 inside = xform.xform_inv(Vector3(0, 0, 0)).abs();
				e.touches_near = inside.x < scale.x && inside.y < scale.y && inside.z < scale.z;
			}

			e.touches_far = depth + box_depth > z_far;

			e.scale[0] = scale.x;
			e.scale[1] = scale.y;
			e.scale[2] = scale.z;

			e.type = ELEMENT_TYPE_AREA_LIGHT;
			e.original_index = cluster_count_by_type[ELEMENT_TYPE_AREA_LIGHT];

			RendererRD::MaterialStorage::store_transform_transposed_3x4(xform, e.transform_inv);

			cluster_count_by_type[ELEMENT_TYPE_AREA_LIGHT]++;
		}

		render_element_count++;
	}

	_FORCE_INLINE_ void add_box(BoxType p_box_type, const Transform3D &p_transform, const Vector3 &p_half_size) {
		if (p_box_type == BOX_TYPE_DECAL && cluster_count_by_type[ELEMENT_TYPE_DECAL] == max_elements_by_type) {
			return; // Max number elements reached.
		}
		if (p_box_type == BOX_TYPE_REFLECTION_PROBE && cluster_count_by_type[ELEMENT_TYPE_REFLECTION_PROBE] == max_elements_by_type) {
			return; // Max number elements reached.
		}

		RenderElementData &e = render_elements[render_element_count];
		Transform3D xform = view_xform * p_transform;

		// Extract scale and scale the matrix by it, makes things simpler.
		Vector3 scale = p_half_size;
		for (uint32_t i = 0; i < 3; i++) {
			float s = xform.basis.rows[i].length();
			scale[i] *= s;
			xform.basis.rows[i] /= s;
		};

		float box_depth = Math::abs(xform.basis.xform_inv(Vector3(0, 0, -1)).dot(scale));
		float depth = -xform.origin.z;

		if (camera_orthogonal) {
			e.touches_near = depth - box_depth < z_near;
		} else {
			// Contains camera inside box.
			Vector3 inside = xform.xform_inv(Vector3(0, 0, 0)).abs();
			e.touches_near = inside.x < scale.x && inside.y < scale.y && inside.z < scale.z;
		}

		e.touches_far = depth + box_depth > z_far;

		e.scale[0] = scale.x;
		e.scale[1] = scale.y;
		e.scale[2] = scale.z;

		e.type = (p_box_type == BOX_TYPE_DECAL) ? ELEMENT_TYPE_DECAL : ELEMENT_TYPE_REFLECTION_PROBE;
		e.original_index = cluster_count_by_type[e.type];

		RendererRD::MaterialStorage::store_transform_transposed_3x4(xform, e.transform_inv);

		cluster_count_by_type[e.type]++;
		render_element_count++;
	}

	_FORCE_INLINE_ uint32_t get_cluster_count_by_type(ElementType p_element_type) const {
		DEV_ASSERT(p_element_type < ELEMENT_TYPE_MAX);
		return cluster_count_by_type[p_element_type];
	}

	void bake_cluster();
	void debug(ElementType p_element);

	RID get_cluster_buffer() const;
	uint32_t get_cluster_size() const;
	uint32_t get_max_cluster_elements() const;

	void set_shared(ClusterBuilderSharedDataRD *p_shared);

	ClusterBuilderRD();
	~ClusterBuilderRD();
};

class RendererSceneRenderRD final
{
	static inline BinaryMutex _thread_safe_mutex;

	friend class RendererRD::SkyRD;
	friend class RendererRD::GI;

public:
	enum FeatureBits
	{
		FEATURE_ADVANCED_BIT = 1U << 0U,
		FEATURE_MULTIVIEW_BIT = 1U << 1U,
		FEATURE_VRS_BIT = 1U << 2U,
		FEATURE_FP16_BIT = 1U << 3U,
		FEATURE_FP32_BIT = 1U << 4U,
	};
	using CameraData = RendererSceneRender::CameraData;
	using RenderShadowData = RendererSceneRender::RenderShadowData;
	using RenderSDFGIData = RendererSceneRender::RenderSDFGIData;
	using RenderSDFGIUpdateData = RendererSceneRender::RenderSDFGIUpdateData;

	struct Data
	{
		RendererRD::BokehDOF* bokeh_dof = nullptr;
		RendererRD::DebugEffects* debug_effects = nullptr;
		RendererRD::Luminance* luminance = nullptr;
		RendererRD::SMAA* smaa = nullptr;
		RendererRD::ToneMapper* tone_mapper = nullptr;
		RendererRD::FSR* fsr = nullptr;
		RendererRD::VRS* vrs = nullptr;
		RendererRD::Resolve* resolve_effects = nullptr;
#ifdef METAL_ENABLED
		RendererRD::MFXSpatialEffect* mfx_spatial = nullptr;
#endif
		double time = 0.0;
		double time_step = 0.0;

		/* ENVIRONMENT */
		bool glow_bicubic_upscale = false;
		bool use_physical_light_units = false;

		// Needed for single argument calls (material and uv2)
		PagedArrayPool<RenderGeometryInstance*> cull_argument_pool;
		PagedArray<RenderGeometryInstance*> cull_argument;

		RendererRD::SkyRD sky;

		RSE::ViewportDebugDraw debug_draw = RSE::VIEWPORT_DEBUG_DRAW_DISABLED;

		/* Shadow atlas */
		RSE::ShadowQuality shadows_quality = RSE::SHADOW_QUALITY_MAX;
		RSE::ShadowQuality directional_shadow_quality = RSE::SHADOW_QUALITY_MAX;
		float shadows_quality_radius = 1.0f;
		float directional_shadow_quality_radius = 1.0f;

		float* directional_penumbra_shadow_kernel = nullptr;
		float* directional_soft_shadow_kernel = nullptr;
		float* penumbra_shadow_kernel = nullptr;
		float* soft_shadow_kernel = nullptr;
		bool lightmap_filter_bicubic = false;
		int directional_penumbra_shadow_samples = 0;
		int directional_soft_shadow_samples = 0;
		int penumbra_shadow_samples = 0;
		int soft_shadow_samples = 0;
		RSE::DecalFilter decals_filter = RSE::DECAL_FILTER_LINEAR_MIPMAPS;
		RSE::LightProjectorFilter light_projectors_filter =
			RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS;
		bool material_use_debanding = false;

		/* GI */
		bool screen_space_roughness_limiter = false;
		float screen_space_roughness_limiter_amount = 0.25f;
		float screen_space_roughness_limiter_limit = 0.18f;

		/* Light data */
		uint64_t scene_pass = 0;
		uint32_t max_cluster_elements = 512;

		/* Fog */
		bool fog_use_legacy_blending = false;

		/* Volumetric Fog */
		uint32_t volumetric_fog_size = 128;
		uint32_t volumetric_fog_depth = 128;
		bool volumetric_fog_filter_active = true;
	};

	static inline Data* data = nullptr;

	static void initialize();
	static void finalize();

	static bool is_initialized() { return data != nullptr; }

public:
	/* CANVAS TEXTURE CALLBACK & INFO */
	typedef void (*CanvasTextureInvalidationCallback)(void* p_userdata);
	static void canvas_texture_set_invalidation_callback(RID p_texture,
		CanvasTextureInvalidationCallback p_callback = nullptr, void* p_userdata = nullptr);

	using CanvasTextureInfo = RendererRD::TextureStorage::CanvasTextureInfo;

	static CanvasTextureInfo canvas_texture_get_info(RID p_texture,
		RSE::CanvasItemTextureFilter p_base_filter, RSE::CanvasItemTextureRepeat p_base_repeat);

	/* DEFAULT TEXTURES */
	static RID texture_rd_get_default(RendererRD::TextureStorage::DefaultRDTexture p_texture);

	/* ATLAS HELPERS */
	static RID decal_atlas_get_texture();
	static Rect2 decal_atlas_get_texture_rect(RID p_texture);
	static RID area_light_atlas_get_texture();

	/* RENDER TARGET HELPERS */
	static RID render_target_get_rd_texture(RID p_render_target);
	static RID render_target_get_rd_texture_msaa(RID p_render_target);
	static RID render_target_get_rd_texture_slice(RID p_render_target, uint32_t p_layer);
	static RID render_target_get_rd_backbuffer(RID p_render_target);
	static RID render_target_get_rd_framebuffer(RID p_render_target);
	static RID render_target_get_sdf_texture(RID p_render_target);
	static bool render_target_is_sdf_enabled(RID p_render_target);

	static void render_target_set_backbuffer_uniform_set(RID p_render_target, RID p_uniform_set);
	static void render_target_set_framebuffer_uniform_set(RID p_render_target, RID p_uniform_set);

	static void render_target_copy_to_back_buffer(
		RID p_render_target, const Rect2i& p_region, bool p_gen_mipmaps = false);
	static void render_target_clear_back_buffer(
		RID p_render_target, const Rect2i& p_region, const Color& p_color);
	static void render_target_gen_back_buffer_mipmaps(RID p_render_target, const Rect2i& p_region);

	static void _tex_blit_shader_free();
	static void setup_render_buffer_data(Ref<RenderSceneBuffersRD> p_render_buffers);

	static void _render_scene(RenderDataRD* p_render_data, const Color& p_default_color);
	static void _render_buffers_debug_draw(const RenderDataRD* p_render_data);

	static void _render_material(const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, bool p_cam_orthogonal,
		const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
		const Rect2i& p_region, float p_exposure_normalization);
	static void _render_uv2(const PagedArray<RenderGeometryInstance*>& p_instances,
		RID p_framebuffer, const Rect2i& p_region);
	static void _render_sdfgi(Ref<RenderSceneBuffersRD> p_render_buffers, const Vector3i& p_from,
		const Vector3i& p_size, const AABB& p_bounds,
		const PagedArray<RenderGeometryInstance*>& p_instances, const RID& p_albedo_texture,
		const RID& p_emission_texture, const RID& p_emission_aniso_texture,
		const RID& p_geom_facing_texture, float p_exposure_normalization);
	static void _render_particle_collider_heightfield(RID p_fb, const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, const PagedArray<RenderGeometryInstance*>& p_instances);

	static RID _render_buffers_get_normal_texture(Ref<RenderSceneBuffersRD> p_render_buffers);
	static RID _render_buffers_get_velocity_texture(Ref<RenderSceneBuffersRD> p_render_buffers);

	static void _post_prepass_render(RenderDataRD* p_render_data, bool p_use_gi);

	static bool _has_compositor_effect(
		RSE::CompositorEffectCallbackType p_callback_type, const RenderDataRD* p_render_data);
	static void _render_buffers_ensure_screen_texture(const RenderDataRD* p_render_data);
	static void _render_buffers_copy_screen_texture(const RenderDataRD* p_render_data);
	static void _render_buffers_ensure_depth_texture(const RenderDataRD* p_render_data);
	static void _render_buffers_copy_depth_texture(
		const RenderDataRD* p_render_data, bool p_use_msaa = false);
	static void _render_buffers_post_process_and_tonemap(
		const RenderDataRD* p_render_data, bool p_use_msaa = false);
	static void _post_process_subpass(
		RID p_source_texture, RID p_framebuffer, const RenderDataRD* p_render_data);
	static void _disable_clear_request(const RenderDataRD* p_render_data);

	static void _update_shader_quality_settings() {}

	static bool _debug_draw_can_use_effects(RSE::ViewportDebugDraw p_debug_draw);

	static void _debug_sdfgi_probes(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_framebuffer,
		uint32_t p_view_count, const Projection* p_camera_with_transforms);
	static void _process_compositor_effects(
		RSE::CompositorEffectCallbackType p_callback_type, const RenderDataRD* p_render_data);
	static bool _needs_post_prepass_render(RenderDataRD* p_render_data, bool p_use_gi);
	static void _update_vrs(Ref<RenderSceneBuffersRD> p_render_buffers);
	static bool _compositor_effects_has_flag(const RenderDataRD* p_render_data,
		RSE::CompositorEffectFlags p_flag,
		RSE::CompositorEffectCallbackType p_callback_type =
			RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_ANY);

	/* LIGHTING */

	static void setup_added_reflection_probe(
		const Transform3D& p_transform, const Vector3& p_half_size)
	{
	}

	static void setup_added_light(const RSE::LightType p_type, const Transform3D& p_transform,
		float p_radius, float p_spot_aperture, const Vector2& p_area_size)
	{
	}

	static void setup_added_decal(const Transform3D& p_transform, const Vector3& p_half_size) {}

	/* SKY */

	static RendererRD::SkyRD* get_sky() { return &data->sky; }

	/* SKY API */

	static RID sky_allocate();
	static void sky_initialize(RID p_rid);

	static void sky_set_radiance_size(RID p_sky, int p_radiance_size);
	static void sky_set_mode(RID p_sky, RSE::SkyMode p_mode);
	static void sky_set_material(RID p_sky, RID p_material);
	static Ref<Image> sky_bake_panorama(
		RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size);

	/* ENVIRONMENT API */

	static void environment_glow_set_use_bicubic_upscale(bool p_enable);

	static void environment_set_volumetric_fog_volume_size(int p_size, int p_depth);
	static void environment_set_volumetric_fog_filter_active(bool p_enable);

	static void environment_set_sdfgi_ray_count(RSE::EnvironmentSDFGIRayCount p_ray_count);
	static void environment_set_sdfgi_frames_to_converge(
		RSE::EnvironmentSDFGIFramesToConverge p_frames);
	static void environment_set_sdfgi_frames_to_update_light(
		RSE::EnvironmentSDFGIFramesToUpdateLight p_update);

	static Ref<Image> environment_bake_panorama(
		RID p_env, bool p_bake_irradiance, const Size2i& p_size);

	static _FORCE_INLINE_ bool is_using_physical_light_units()
	{
		return data->use_physical_light_units;
	}

	/* REFLECTION PROBE */

	static RID reflection_probe_create_framebuffer(RID p_color, RID p_depth);

	/* FOG VOLUMES */

	static uint32_t get_volumetric_fog_size() { return data->volumetric_fog_size; }

	static uint32_t get_volumetric_fog_depth() { return data->volumetric_fog_depth; }

	static bool get_volumetric_fog_filter_active() { return data->volumetric_fog_filter_active; }

	static RID fog_volume_instance_create(RID p_fog_volume);
	static void fog_volume_instance_set_transform(
		RID p_fog_volume_instance, const Transform3D& p_transform);
	static void fog_volume_instance_set_active(RID p_fog_volume_instance, bool p_active);
	static RID fog_volume_instance_get_volume(RID p_fog_volume_instance);
	static Vector3 fog_volume_instance_get_position(RID p_fog_volume_instance);

	/* GI LIGHT PROBES */

	static RID voxel_gi_instance_create(RID p_base);
	static void voxel_gi_instance_set_transform_to_data(RID p_probe, const Transform3D& p_xform);
	static bool voxel_gi_needs_update(RID p_probe);
	static void voxel_gi_update(RID p_probe, bool p_update_light_instances,
		const Vector<RID>& p_light_instances,
		const PagedArray<RenderGeometryInstance*>& p_dynamic_objects);

	static void voxel_gi_set_quality(RSE::VoxelGIQuality p_quality)
	{
		RendererRD::GI::voxel_gi_quality = p_quality;
	}

	/* RENDER BUFFERS */
	static RDC::DataFormat _render_buffers_get_preferred_color_format();
	static bool _render_buffers_can_be_storage();
	static Ref<RenderSceneBuffers> render_buffers_create();
	static void gi_set_use_half_resolution(bool p_enable);

	static RID render_buffers_get_default_voxel_gi_buffer();

	static void base_uniforms_changed();

	static void render_scene(const Ref<RenderSceneBuffers>& p_render_buffers,
		const CameraData* p_camera_data, const CameraData* p_prev_camera_data,
		const PagedArray<RenderGeometryInstance*>& p_instances, const PagedArray<RID>& p_lights,
		const PagedArray<RID>& p_reflection_probes, const PagedArray<RID>& p_voxel_gi_instances,
		const PagedArray<RID>& p_decals, const PagedArray<RID>& p_lightmaps,
		const PagedArray<RID>& p_fog_volumes, RID p_environment, RID p_camera_attributes,
		RID p_compositor, RID p_shadow_atlas, RID p_occluder_debug_tex, RID p_reflection_atlas,
		RID p_reflection_probe, int p_reflection_probe_pass, float p_screen_mesh_lod_threshold,
		const RenderShadowData* p_render_shadows, int p_render_shadow_count,
		const RenderSDFGIData* p_render_sdfgi_regions, int p_render_sdfgi_region_count,
		float p_window_output_max_value, const RenderSDFGIUpdateData* p_sdfgi_update_data = nullptr,
		RenderingServerTypes::RenderInfo* r_render_info = nullptr);

	static void render_material(const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, bool p_cam_orthogonal,
		const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
		const Rect2i& p_region);

	static void render_particle_collider_heightfield(RID p_collider, const Transform3D& p_transform,
		const PagedArray<RenderGeometryInstance*>& p_instances);

	static void set_scene_pass(uint64_t p_pass) { data->scene_pass = p_pass; }

	static _FORCE_INLINE_ uint64_t get_scene_pass() { return data->scene_pass; }

	static void screen_space_roughness_limiter_set_active(
		bool p_enable, float p_amount, float p_limit);
	static bool screen_space_roughness_limiter_is_active();
	static float screen_space_roughness_limiter_get_amount();
	static float screen_space_roughness_limiter_get_limit();

	static void positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality);
	static void directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality);

	static void decals_set_filter(RSE::DecalFilter p_filter);
	static void light_projectors_set_filter(RSE::LightProjectorFilter p_filter);
	static void lightmaps_set_bicubic_filter(bool p_enable);
	static void material_set_use_debanding(bool p_enable);

	_FORCE_INLINE_ static RSE::ShadowQuality shadows_quality_get() { return data->shadows_quality; }

	_FORCE_INLINE_ static RSE::ShadowQuality directional_shadow_quality_get()
	{
		return data->directional_shadow_quality;
	}

	static _FORCE_INLINE_ float shadows_quality_radius_get()
	{
		if (!data->shadows_quality_radius) {
			data->shadows_quality_radius = 1.0f;
		}
		return data->shadows_quality_radius;
	}

	static _FORCE_INLINE_ float directional_shadow_quality_radius_get()
	{
		if (!data->directional_shadow_quality_radius) {
			data->directional_shadow_quality_radius = 1.0f;
		}
		return data->directional_shadow_quality_radius;
	}

	_FORCE_INLINE_ static float* directional_penumbra_shadow_kernel_get()
	{
		return data->directional_penumbra_shadow_kernel;
	}

	_FORCE_INLINE_ static float* directional_soft_shadow_kernel_get()
	{
		return data->directional_soft_shadow_kernel;
	}

	_FORCE_INLINE_ static float* penumbra_shadow_kernel_get()
	{
		return data->penumbra_shadow_kernel;
	}

	_FORCE_INLINE_ static float* soft_shadow_kernel_get() { return data->soft_shadow_kernel; }

	_FORCE_INLINE_ static int directional_penumbra_shadow_samples_get()
	{
		return data->directional_penumbra_shadow_samples;
	}

	_FORCE_INLINE_ static bool lightmap_filter_bicubic_get()
	{
		return data->lightmap_filter_bicubic;
	}

	_FORCE_INLINE_ static int directional_soft_shadow_samples_get()
	{
		return data->directional_soft_shadow_samples;
	}

	_FORCE_INLINE_ static int penumbra_shadow_samples_get()
	{
		return data->penumbra_shadow_samples;
	}

	_FORCE_INLINE_ static int soft_shadow_samples_get() { return data->soft_shadow_samples; }

	_FORCE_INLINE_ static RSE::LightProjectorFilter light_projectors_get_filter()
	{
		return data->light_projectors_filter;
	}

	_FORCE_INLINE_ static RSE::DecalFilter decals_get_filter() { return data->decals_filter; }

	_FORCE_INLINE_ static bool material_use_debanding_get() { return data->material_use_debanding; }

	static _FORCE_INLINE_ bool fog_use_legacy_blending_get()
	{
		return data->fog_use_legacy_blending;
	}

	static int get_roughness_layers();
	static bool is_using_radiance_octmap_array();

	static bool free(RID p_rid);

	static void update();

	static void set_debug_draw_mode(RSE::ViewportDebugDraw p_debug_draw);

	_FORCE_INLINE_ static RSE::ViewportDebugDraw get_debug_draw_mode() { return data->debug_draw; }

	static void set_time(double p_time, double p_step);

	static void sdfgi_set_debug_probe_select(const Vector3& p_position, const Vector3& p_dir);

	static bool is_vrs_supported();
	static bool is_dynamic_gi_supported();
	static bool is_volumetric_supported();
	static uint32_t get_max_elements();

	RendererSceneRenderRD() = delete;
	RendererSceneRenderRD(const RendererSceneRenderRD&) = delete;
	RendererSceneRenderRD& operator=(const RendererSceneRenderRD&) = delete;
	~RendererSceneRenderRD() = delete;
};

enum class MultiUmaBufferType : uint8_t
{
	UNIFORM,
	STORAGE,
	VERTEX,
};

/// Interface for making it easier to work with UMA.
///
/// # What is UMA?
///
/// It stands for Unified Memory Architecture. There are two kinds of UMA:
///	 1. HW UMA. This is the case of iGPUs (specially Android, iOS, Apple ARM-based macOS, PS4 & PS5)
///		The CPU and GPU share the same die and same memory. So regular RAM and VRAM are internally
/// the 		same thing. There may be some differences between them in practice due to cache
/// synchronization 		behaviors or the regular BW RAM may be purposely throttled (as is the
/// case of PS4 & PS5).
///  2. "Pretended UMA". On PC Desktop GPUs with ReBAR enabled can pretend VRAM behaves like normal
///		RAM, while internally the data is moved across the PCIe Bus. This can cause differences
///		in execution time of the routines that write to GPU buffers as the region is often uncached
///		(i.e. write-combined) and PCIe latency and BW is vastly different from regular RAM.
///		Without ReBAR, the amount of UMA memory is limited to 256MB (shared by the entire system).
///
/// Since often this type of memory is uncached, it is not well-suited for downloading GPU -> CPU,
/// but rather for uploading CPU -> GPU.
///
/// # When to use UMA buffers?
///
/// UMA buffers have various caveats and improper usage might lead to visual glitches. Therefore
/// they should be used sparingly, where it makes a difference. Does all of the following check?:
///	  1. Data is uploaded from CPU to GPU every (or almost every) frame.
///   2. Data is always uploaded from scratch. Partial uploads are unsupported.
///	  3. If uploading multiple times per frame (e.g. for multiple passes). The amount of times
///      per frame is relatively stable (occasional spikes are fine if using MAX_EXTRA_BUFFERS).
///
/// # Why the caveats?
///
///	This is due to our inability to detect race conditions. If you write to an UMA buffer, submit
///	GPU commands and then write more data to it, we can't guarantee that you won't be writing to a
/// region the GPU is currently reading from. Tools like the validation layers cannot detect this
/// race condition at all, making it very hard to troubleshoot.
///
/// Therefore the safest approach is to use an interface that forces users to upload everything at
/// once. There is one exception for performance: map_raw_for_upload() will return a pointer, and it
/// is your responsibility to make sure you don't use that pointer again after submitting. USE THIS
/// API CALL SPARINGLY AND WITH CARE.
///
/// Since we forbid uploading more data after we've uploaded to it, this Interface will create
/// more buffers. This means users will need more UniformSets (i.e. uniform_set_create).
///
/// # How to use
///
/// Example code 01:
///		MultiUmaBuffer<1> uma_buffer = MultiUmaBuffer<1>("Debug name displayed if run with
///--verbose"); 		uma_buffer.set_uniform_size(0, max_size_bytes);
///
///		for(uint32_t i = 0u; i < num_passes; ++i) {
///			uma_buffer.prepare_for_upload(); // Creates a new buffer (if none exists already)
///											 // of max_size_bytes. Must be called.
///			uma_buffer.upload(0, src_data, size_bytes);
///
///			if(!uniform_set[i]) {
///				RD::Uniform u;
///				u.binding = 1;
///				u.uniform_type = RD::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC;
///				u.append_id(uma_buffer._get(0u));
///				uniform_set[i] = rd->uniform_set_create( ... );
///			}
///		}
///
///	  // On shutdown (or if you need to call set_size again).
///	  uma_buffer.uninit();
///
/// Example code 02:
///
///		uma_buffer.prepare_for_upload();
///		RID rid = uma_buffer.get_for_upload(0u);
///		rd->buffer_update(rid, 0, sizeof(BakeParameters), &bake_parameters);
///		RD::Uniform u; // Skipping full initialization of u. See Example 01.
///		u.append_id(rid);
///
/// Example code 03:
///
///		void *dst_data = uma_buffer.map_raw_for_upload(0u);
///		memcpy(dst_data, src_data, size_bytes);
///		rd->buffer_flush(uma_buffer._get(0u));
///		RD::Uniform u; // Skipping full initialization of u. See Example 01.
///		u.append_id(rid);
///
/// # Tricks
///
///	Godot's shadow mapping code calls uma_buffer.uniform_buffers._get(-p_pass_offset) (i.e. a
/// negative value)
/// because for various reasons its shadow mapping code was written like this:
///
///		for( uint32_t i = 0u; i < num_passes; ++i ) {
///			uma_buffer.prepare_for_upload();
///			uma_buffer.upload(0, src_data, size_bytes);
///		}
///		for( uint32_t i = 0u; i < num_passes; ++i ) {
///			RD::Uniform u;
///			u.binding = 1;
///			u.uniform_type = RD::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC;
///			u.append_id(uma_buffer._get(-(num_passes - 1u - i)));
///			uniform_set[i] = rd->uniform_set_create( ... );
///		}
///
/// Every time prepare_for_upload() is called, uma_buffer._get(-idx) will return a different RID(*).
/// Thus with a negative value we can address previous ones. This is fine as long as the value idx
/// doesn't exceed the number of times the user called prepare_for_upload() for this frame.
///
/// (*)This RID will be returned again on the next frame after the same amount of
/// prepare_for_upload() calls; unless the number of times it was called exceeded MAX_EXTRA_BUFFERS.
///
/// # Template parameters
///
///	## NUM_BUFFERS
///
/// How many buffers we should track. e.g. instead of doing this:
///		MultiUmaBuffer<1> omni_lights = /*...*/;
///		MultiUmaBuffer<1> spot_lights = /*...*/;
///		MultiUmaBuffer<1> directional_lights = /*...*/;
///
///		omni_lights.set_uniform_size(0u, omni_size);
///		spot_lights.set_uniform_size(0u, spot_size);
///		directional_lights.set_uniform_size(0u, dir_size);
///
///		omni_lights.prepare_for_upload();
///		spot_lights.prepare_for_upload();
///		directional_lights.prepare_for_upload();
///
/// You can do this:
///
///		MultiUmaBuffer<3> lights = /*...*/;
///
///		lights.set_uniform_size(0u, omni_size);
///		lights.set_uniform_size(1u, spot_size);
///		lights.set_uniform_size(2u, dir_size);
///
///		lights.prepare_for_upload();
///
/// This approach works as long as all buffers would call prepare_for_upload() at the same time.
/// It saves some overhead.
///
/// ## MAX_EXTRA_BUFFERS
///
/// Upper limit on the number of buffers per frame.
///
/// There are times where rendering might spike for exceptional reasons, calling
/// prepare_for_upload() too many times, never to do that again. This will cause an increase in
/// memory usage that will never be reclaimed until shutdown.
///
/// MAX_EXTRA_BUFFERS can be used to handle such spikes, by deallocating the extra buffers.
/// Example:
///		MultiUmaBuffer<1, 6> buffer;
///
///		// Normal frame (assuming up to 6 passes is considered normal):
///		for(uint32_t i = 0u; i < 6u; ++i) {
///			buffer.prepare_for_upload();
///			...
///			buffer.upload(...);
///		}
///
///		// Exceptional frame:
///		for(uint32_t i = 0u; i < 24u; ++i) {
///			buffer.prepare_for_upload();
///			...
///			buffer.upload(...);
///		}
///
///	After the frame is done, those extra 18 buffers will be deleted.
/// Launching godot with --verbose will print diagnostic information.
template <uint32_t NUM_BUFFERS, uint32_t MAX_EXTRA_BUFFERS = UINT32_MAX>
class MultiUmaBuffer
{
	using BufferInfo = Pair<uint32_t, MultiUmaBufferType>;

	LocalVector<RID> buffers;
	uint32_t curr_idx = UINT32_MAX;
	uint64_t last_frame_mapped = UINT64_MAX;
	const uint32_t max_extra_buffers = MAX_EXTRA_BUFFERS;
#ifdef DEBUG_ENABLED
	const char* debug_name;
#endif

	BufferInfo buffer_info[NUM_BUFFERS];
#ifdef DEV_ENABLED
	bool can_upload[NUM_BUFFERS] = {};
#endif

	void push()
	{
		for (uint32_t i = 0u; i < NUM_BUFFERS; ++i) {
			const BufferInfo& info = buffer_info[i];
			RID buffer;
			switch (info.second) {
			case MultiUmaBufferType::STORAGE:
				buffer = RD::storage_buffer_create(
					info.first, Vector<uint8_t>(), RD::BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT);
				break;
			case MultiUmaBufferType::VERTEX:
				buffer = RD::vertex_buffer_create(
					info.first, Vector<uint8_t>(), RD::BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT);
				break;
			case MultiUmaBufferType::UNIFORM:
			default:
				buffer = RD::uniform_buffer_create(
					info.first, Vector<uint8_t>(), RD::BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT);
				break;
			}
			buffers.push_back(buffer);
		}
	}

public:
	MultiUmaBuffer(const char* p_debug_name)
		: max_extra_buffers(MAX_EXTRA_BUFFERS)
#ifdef DEBUG_ENABLED
		  ,
		  debug_name(p_debug_name)
#endif
	{
		for (uint32_t i = 0u; i < NUM_BUFFERS; ++i) {
			buffer_info[i] = BufferInfo(0u, MultiUmaBufferType::UNIFORM);
		}
	}

#ifdef DEV_ENABLED
	~MultiUmaBuffer() { DEV_ASSERT(buffers.is_empty() && "Forgot to call uninit()!"); }
#endif

	void uninit()
	{
		if (is_print_verbose_enabled()) {
			// 			print_line("MultiUmaBuffer '"
			// #ifdef DEBUG_ENABLED
			// 					+ String(debug_name) +
			// #else
			// 					   "{DEBUG_ENABLED unavailable}"
			// #endif
			// 					"' used a total of " + itos(buffers.size()) +
			// 					" buffers. A large number may indicate a waste of VRAM and can be brought
			// down by tweaking MAX_EXTRA_BUFFERS for this buffer.");
		}

		for (RID buffer : buffers) {
			if (buffer.is_valid()) {
				RD::free_rid(buffer);
			}
		}

		buffers.clear();
	}

	void shrink_to_max_extra_buffers()
	{
		DEV_ASSERT(curr_idx == 0u && "This function can only be called after reset and before "
									 "being upload_and_advance again!");

		uint32_t elem_count = buffers.size();

		if (elem_count > max_extra_buffers) {
			if (is_print_verbose_enabled()) {
				// 				print_line("MultiUmaBuffer '"
				// #ifdef DEBUG_ENABLED
				// 						+ String(debug_name) +
				// #else
				// 						   "{DEBUG_ENABLED unavailable}"
				// #endif
				// 						"' peaked to " + itos(elem_count) + " elements and shrinking it to "
				// + itos(max_extra_buffers) +
				// 						". If you see this message often, then something is wrong with rendering
				// or MAX_EXTRA_BUFFERS needs to be increased.");
			}
		}

		while (elem_count > max_extra_buffers) {
			--elem_count;
			if (buffers[elem_count].is_valid()) {
				RD::free_rid(buffers[elem_count]);
			}
			buffers.remove_at(elem_count);
		}
	}

	uint32_t get_curr_idx() const { return curr_idx; }

	void set_size(uint32_t p_idx, uint32_t p_size_bytes, MultiUmaBufferType p_type)
	{
		DEV_ASSERT(buffers.is_empty());
		buffer_info[p_idx].first = p_size_bytes;
		buffer_info[p_idx].second = p_type;
		curr_idx = UINT32_MAX;
		last_frame_mapped = UINT64_MAX;
	}

	void set_size(uint32_t p_idx, uint32_t p_size_bytes, bool p_is_storage)
	{
		set_size(p_idx, p_size_bytes,
			p_is_storage ? MultiUmaBufferType::STORAGE : MultiUmaBufferType::UNIFORM);
	}

	void set_uniform_size(uint32_t p_idx, uint32_t p_size_bytes)
	{
		set_size(p_idx, p_size_bytes, MultiUmaBufferType::UNIFORM);
	}

	void set_storage_size(uint32_t p_idx, uint32_t p_size_bytes)
	{
		set_size(p_idx, p_size_bytes, MultiUmaBufferType::STORAGE);
	}

	void set_vertex_size(uint32_t p_idx, uint32_t p_size_bytes)
	{
		set_size(p_idx, p_size_bytes, MultiUmaBufferType::VERTEX);
	}

	uint32_t get_size(uint32_t p_idx) const { return buffer_info[p_idx].first; }

	// Gets the raw buffer. Use with care.
	// If you call this function, make sure to have called prepare_for_upload() first.
	// Do not call _get() then prepare_for_upload().
	RID _get(uint32_t p_idx) { return buffers[curr_idx * NUM_BUFFERS + p_idx]; }

	/**
	 * @param p_append	True if you wish to append more data to existing buffer.
	 * @return			False if it's possible to append. True if the internal buffer changed.
	 */
	bool prepare_for_map(bool p_append)
	{
		const uint64_t frames_drawn = RD::get_frames_drawn();

		if (last_frame_mapped == frames_drawn) {
			if (!p_append) {
				++curr_idx;
			}
		}
		else {
			p_append = false;
			curr_idx = 0u;
			if (max_extra_buffers != UINT32_MAX) {
				shrink_to_max_extra_buffers();
			}
		}
		last_frame_mapped = frames_drawn;
		if (curr_idx * NUM_BUFFERS >= buffers.size()) {
			push();
		}

#ifdef DEV_ENABLED
		if (!p_append) {
			for (size_t i = 0u; i < NUM_BUFFERS; ++i) {
				can_upload[i] = true;
			}
		}
#endif
		return !p_append;
	}

	void prepare_for_upload() { prepare_for_map(false); }

	void* map_raw_for_upload(uint32_t p_idx)
	{
#ifdef DEV_ENABLED
		DEV_ASSERT(can_upload[p_idx] &&
				   "Forgot to prepare_for_upload first! Or called get_for_upload/upload() twice.");
		can_upload[p_idx] = false;
#endif
		return RD::buffer_persistent_map_advance(buffers[curr_idx * NUM_BUFFERS + p_idx]);
	}

	RID get_for_upload(uint32_t p_idx)
	{
#ifdef DEV_ENABLED
		DEV_ASSERT(can_upload[p_idx] &&
				   "Forgot to prepare_for_upload first! Or called get_for_upload/upload() twice.");
		can_upload[p_idx] = false;
#endif
		return buffers[curr_idx * NUM_BUFFERS + p_idx];
	}
};

#include "main/splash.gen.h"

#include "core/io/ip.h"

#include "main/splash.gen.h"

namespace RendererSceneRenderImplementation
{

using ForwardUbershaderConstants = uint32_t;

using RendererGeometryInstanceLightmapSH = std::array<Color, 9>;

using ForwardLTC = Pair<RID, RID>;

struct ForwardLightmapData
{
	float normal_xform[12];
	float texture_size[2];
	float exposure_normalization;
	uint32_t flags;
};

using ForwardLightmapCaptureData = std::array<float, 9 * 4>;

class SceneShaderForwardClustered final
{
private:
	static inline Mutex shader_mutex;

public:
	enum ShaderGroup
	{
		SHADER_GROUP_BASE, // Always compiled at the beginning.
		SHADER_GROUP_ADVANCED,
		SHADER_GROUP_MULTIVIEW,
		SHADER_GROUP_ADVANCED_MULTIVIEW,
	};

	// Not an enum because these values are constants that are processed as numbers
	// to arrive at a unique version for a particular shader.
	enum ShaderVersion : uint16_t
	{
		SHADER_VERSION_DEPTH_PASS = 0,
		SHADER_VERSION_DEPTH_PASS_DP = 1,
		SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS = 2,
		SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI = 3,
		SHADER_VERSION_DEPTH_PASS_MULTIVIEW = 4,
		SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW = 5,
		SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW = 6,
		SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL = 7,
		SHADER_VERSION_DEPTH_PASS_WITH_SDF = 8,
		SHADER_VERSION_COLOR_PASS = 9,
	};

	enum ShaderColorPassFlags
	{
		SHADER_COLOR_PASS_FLAG_UBERSHADER = 1 << 0,
		SHADER_COLOR_PASS_FLAG_SEPARATE_SPECULAR = 1 << 1,
		SHADER_COLOR_PASS_FLAG_LIGHTMAP = 1 << 2,
		SHADER_COLOR_PASS_FLAG_MULTIVIEW = 1 << 3,
		SHADER_COLOR_PASS_FLAG_MOTION_VECTORS = 1 << 4,
		SHADER_COLOR_PASS_FLAG_COUNT = 1 << 5
	};

	enum PipelineVersion
	{
		PIPELINE_VERSION_DEPTH_PASS,
		PIPELINE_VERSION_DEPTH_PASS_DP,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI,
		PIPELINE_VERSION_DEPTH_PASS_WITH_MATERIAL,
		PIPELINE_VERSION_DEPTH_PASS_WITH_SDF,
		PIPELINE_VERSION_DEPTH_PASS_MULTIVIEW,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW,
		PIPELINE_VERSION_COLOR_PASS,
		PIPELINE_VERSION_MAX
	};

	enum PipelineColorPassFlags
	{
		PIPELINE_COLOR_PASS_FLAG_TRANSPARENT = 1 << 0, // Can't combine with SEPARATE_SPECULAR.
		PIPELINE_COLOR_PASS_FLAG_SEPARATE_SPECULAR = 1 << 1, // Can't combine with TRANSPARENT.
		PIPELINE_COLOR_PASS_FLAG_LIGHTMAP = 1 << 2,
		PIPELINE_COLOR_PASS_FLAG_MULTIVIEW = 1 << 3,
		PIPELINE_COLOR_PASS_FLAG_MOTION_VECTORS = 1 << 4,
		PIPELINE_COLOR_PASS_FLAG_OPTIONS = 5,
		PIPELINE_COLOR_PASS_FLAG_COMBINATIONS = 1 << PIPELINE_COLOR_PASS_FLAG_OPTIONS,
	};

	struct ShaderSpecialization
	{
		uint32_t packed_0;
		uint32_t packed_1;
		uint32_t packed_2;

		static _FORCE_INLINE_ void _set_bits(uint32_t& r_w, uint32_t p_shift, uint32_t p_mask, uint32_t p_v)
		{
			r_w = (r_w & ~(p_mask << p_shift)) | ((p_v & p_mask) << p_shift);
		}
		_FORCE_INLINE_ void set_use_forward_gi(uint32_t v) { _set_bits(packed_0, 0, 1u, v); }
		_FORCE_INLINE_ void set_use_light_projector(uint32_t v) { _set_bits(packed_0, 1, 1u, v); }
		_FORCE_INLINE_ void set_use_light_soft_shadows(uint32_t v) { _set_bits(packed_0, 2, 1u, v); }
		_FORCE_INLINE_ void set_use_directional_soft_shadows(uint32_t v) { _set_bits(packed_0, 3, 1u, v); }
		_FORCE_INLINE_ void set_decal_use_mipmaps(uint32_t v) { _set_bits(packed_0, 4, 1u, v); }
		_FORCE_INLINE_ void set_projector_use_mipmaps(uint32_t v) { _set_bits(packed_0, 5, 1u, v); }
		_FORCE_INLINE_ void set_use_depth_fog(uint32_t v) { _set_bits(packed_0, 6, 1u, v); }
		_FORCE_INLINE_ void set_use_lightmap_bicubic_filter(uint32_t v) { _set_bits(packed_0, 7, 1u, v); }
		_FORCE_INLINE_ void set_soft_shadow_samples(uint32_t v) { _set_bits(packed_0, 8, 0x3Fu, v); }
		_FORCE_INLINE_ void set_penumbra_shadow_samples(uint32_t v) { _set_bits(packed_0, 14, 0x3Fu, v); }
		_FORCE_INLINE_ void set_directional_soft_shadow_samples(uint32_t v) { _set_bits(packed_0, 20, 0x3Fu, v); }
		_FORCE_INLINE_ void set_directional_penumbra_shadow_samples(uint32_t v) { _set_bits(packed_0, 26, 0x3Fu, v); }
		_FORCE_INLINE_ void set_multimesh(uint32_t v) { _set_bits(packed_1, 0, 1u, v); }
		_FORCE_INLINE_ void set_multimesh_format_2d(uint32_t v) { _set_bits(packed_1, 1, 1u, v); }
		_FORCE_INLINE_ void set_multimesh_has_color(uint32_t v) { _set_bits(packed_1, 2, 1u, v); }
		_FORCE_INLINE_ void set_multimesh_has_custom_data(uint32_t v) { _set_bits(packed_1, 3, 1u, v); }
		_FORCE_INLINE_ void set_fog_use_legacy_blending(uint32_t v) { _set_bits(packed_1, 4, 1u, v); }
		_FORCE_INLINE_ void set_cluster_has_area_light(uint32_t v) { _set_bits(packed_1, 5, 1u, v); }
	};

	using UbershaderConstants = ForwardUbershaderConstants;

	struct ShaderData : public RendererRD::MaterialStorage::ShaderData
	{
		enum DepthDraw
		{
			DEPTH_DRAW_DISABLED,
			DEPTH_DRAW_OPAQUE,
			DEPTH_DRAW_ALWAYS
		};

		enum DepthTest
		{
			DEPTH_TEST_DISABLED,
			DEPTH_TEST_ENABLED,
			DEPTH_TEST_ENABLED_INVERTED,
		};

		enum CullVariant
		{
			CULL_VARIANT_NORMAL,
			CULL_VARIANT_REVERSED,
			CULL_VARIANT_DOUBLE_SIDED,
			CULL_VARIANT_MAX

		};

		enum AlphaAntiAliasing
		{
			ALPHA_ANTIALIASING_OFF,
			ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE,
			ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE
		};

		enum StencilFlags
		{
			STENCIL_FLAG_READ = 1,
			STENCIL_FLAG_WRITE = 2,
			STENCIL_FLAG_WRITE_DEPTH_FAIL = 4,
		};

		enum StencilCompare
		{
			STENCIL_COMPARE_LESS,
			STENCIL_COMPARE_EQUAL,
			STENCIL_COMPARE_LESS_OR_EQUAL,
			STENCIL_COMPARE_GREATER,
			STENCIL_COMPARE_NOT_EQUAL,
			STENCIL_COMPARE_GREATER_OR_EQUAL,
			STENCIL_COMPARE_ALWAYS,
			STENCIL_COMPARE_MAX // Not an actual operator, just the amount of operators.
		};

		struct PipelineKey
		{
			RD::VertexFormatID vertex_format_id;
			RD::FramebufferFormatID framebuffer_format_id;
			RDC::PolygonCullMode cull_mode = RDC::POLYGON_CULL_MAX;
			RSE::PrimitiveType primitive_type = RSE::PRIMITIVE_MAX;
			PipelineVersion version = PipelineVersion::PIPELINE_VERSION_MAX;
			uint32_t color_pass_flags = 0;
			ShaderSpecialization shader_specialization = {};
			uint32_t wireframe = false;
			uint32_t ubershader = false;

			uint32_t hash() const
			{
				uint32_t h = hash_murmur3_one_64(vertex_format_id);
				h = hash_murmur3_one_32(framebuffer_format_id, h);
				h = hash_murmur3_one_32(cull_mode, h);
				h = hash_murmur3_one_32(primitive_type, h);
				h = hash_murmur3_one_32(version, h);
				h = hash_murmur3_one_32(color_pass_flags, h);
				h = hash_murmur3_one_32(shader_specialization.packed_0, h);
				h = hash_murmur3_one_32(shader_specialization.packed_1, h);
				h = hash_murmur3_one_32(shader_specialization.packed_2, h);
				h = hash_murmur3_one_32(wireframe, h);
				h = hash_murmur3_one_32(ubershader, h);
				return hash_fmix32(h);
			}
		};

		void _create_pipeline(PipelineKey p_pipeline_key);
		PipelineHashMapRD<PipelineKey, ShaderData, void (ShaderData::*)(PipelineKey)>
			pipeline_hash_map;

		RID version;

		static const uint32_t VERTEX_INPUT_MASKS_SIZE =
			ShaderVersion::SHADER_VERSION_COLOR_PASS * 2 + SHADER_COLOR_PASS_FLAG_COUNT;
		std::atomic<uint64_t> vertex_input_masks[VERTEX_INPUT_MASKS_SIZE] = {};

		Vector<ShaderCompiler::GeneratedCodeTexture> texture_uniforms;

		Vector<uint32_t> ubo_offsets;
		uint32_t ubo_size = 0;

		String code;

		DepthDraw depth_draw = DEPTH_DRAW_OPAQUE;
		DepthTest depth_test = DEPTH_TEST_ENABLED;

		int blend_mode = BLEND_MODE_MIX;
		int depth_test_disabledi = 0;
		int depth_test_invertedi = 0;
		int alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF;

		bool uses_point_size = false;
		bool uses_alpha = false;
		bool uses_blend_alpha = false;
		bool uses_alpha_clip = false;
		bool uses_alpha_antialiasing = false;
		bool uses_depth_prepass_alpha = false;
		bool uses_discard = false;
		bool uses_roughness = false;
		bool uses_normal = false;
		bool uses_tangent = false;
		bool writes_tangent = false;
		bool uses_particle_trails = false;
		bool uses_normal_map = false;
		bool uses_bent_normal_map = false;
		bool wireframe = false;

		bool unshaded = false;
		bool uses_vertex = false;
		bool uses_position = false;
		bool uses_sss = false;
		bool uses_transmittance = false;
		bool uses_screen_texture = false;
		bool uses_depth_texture = false;
		bool uses_normal_texture = false;
		bool uses_time = false;
		bool uses_vertex_time = false;
		bool uses_fragment_time = false;
		bool writes_modelview_or_projection = false;
		bool uses_world_coordinates = false;
		bool uses_screen_texture_mipmaps = false;
		bool uses_z_clip_scale = false;
		RSE::CullMode cull_mode = RSE::CULL_MODE_DISABLED;

		bool stencil_enabled = false;
		uint32_t stencil_flags = 0;
		StencilCompare stencil_compare = STENCIL_COMPARE_LESS;
		uint32_t stencil_reference = 0;

		uint64_t last_pass = 0;
		uint32_t index = 0;

		_FORCE_INLINE_ bool uses_alpha_pass() const
		{
			bool has_read_screen_alpha =
				uses_screen_texture || uses_depth_texture || uses_normal_texture;
			bool has_base_alpha = (uses_alpha && (!uses_alpha_clip || uses_alpha_antialiasing)) ||
								  has_read_screen_alpha;
			bool has_blend_alpha = uses_blend_alpha;
			bool has_alpha = has_base_alpha || has_blend_alpha;
			bool no_depth_draw = depth_draw == DEPTH_DRAW_DISABLED;
			bool no_depth_test = depth_test != DEPTH_TEST_ENABLED;
			return has_alpha || has_read_screen_alpha || no_depth_draw || no_depth_test;
		}

		_FORCE_INLINE_ bool uses_depth_in_alpha_pass() const
		{
			bool no_depth_draw = depth_draw == DEPTH_DRAW_DISABLED;
			bool no_depth_test = depth_test != DEPTH_TEST_ENABLED;
			return (uses_depth_prepass_alpha || uses_alpha_antialiasing) &&
				   !(no_depth_draw || no_depth_test);
		}

		_FORCE_INLINE_ bool uses_shared_shadow_material() const
		{
			bool backface_culling = cull_mode == RSE::CULL_MODE_BACK;
			return !uses_particle_trails && !writes_modelview_or_projection && !uses_vertex &&
				   !uses_position && !uses_discard && !uses_depth_prepass_alpha &&
				   !uses_alpha_clip && !uses_alpha_antialiasing && backface_culling &&
				   !uses_point_size && !uses_world_coordinates && !wireframe &&
				   !uses_z_clip_scale && !stencil_enabled;
		}

		virtual bool is_animated() const;
		virtual void set_code(const String& p_Code);
		virtual bool casts_shadows() const;
		virtual RenderingServerTypes::ShaderNativeSourceCode get_native_source_code() const;
		virtual Pair<ShaderRD*, RID> get_native_shader_and_version() const;
		uint16_t _get_shader_version(PipelineVersion p_pipeline_version,
			uint32_t p_color_pass_flags, bool p_ubershader) const;
		RID _get_shader_variant(uint16_t p_shader_version) const;
		void _clear_vertex_input_mask_cache();
		RID get_shader_variant(PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags,
			bool p_ubershader) const;
		uint64_t get_vertex_input_mask(
			PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags, bool p_ubershader);
		RDC::PolygonCullMode get_cull_mode_from_cull_variant(CullVariant p_cull_variant);
		bool is_valid() const;

		SelfList<ShaderData> shader_list_element;
		ShaderData();
		virtual ~ShaderData() = default;
	};

	static RendererRD::MaterialStorage::ShaderData* _create_shader_func();

	static RendererRD::MaterialStorage::ShaderData* _create_shader_funcs()
	{
		return _create_shader_func();
	}

	using MaterialData = RendererRD::MaterialStorage::TypedMaterialData<ShaderData, true>;

	static RendererRD::MaterialStorage::MaterialData* _create_material_func(ShaderData* p_shader);

	static RendererRD::MaterialStorage::MaterialData* _create_material_funcs(
		RendererRD::MaterialStorage::ShaderData* p_shader)
	{
		return _create_material_func(static_cast<ShaderData*>(p_shader));
	}

	struct Data
	{
		SelfList<ShaderData>::List shader_list;
		ShaderRD shader{SceneForwardClusteredShaderRD()};
		ShaderCompiler compiler;
		bool emulate_point_size = false;

		RID default_shader;
		RID default_material;
		RID overdraw_material_shader;
		RID overdraw_material;
		RID debug_shadow_splits_material_shader;
		RID debug_shadow_splits_material;
		RID default_shader_rd;
		RID default_multiview_shader_rd; // This is lazily initialized, use "get_default_shader_rd"
										 // instead.
		RID default_shader_sdfgi_rd;

		RID default_vec4_xform_buffer;
		RID default_vec4_xform_uniform_set;

		RID shadow_sampler;

		RID default_material_uniform_set;
		ShaderData* default_material_shader_ptr = nullptr;

		RID overdraw_material_uniform_set;
		ShaderData* overdraw_material_shader_ptr = nullptr;

		RID debug_shadow_splits_material_uniform_set;
		ShaderData* debug_shadow_splits_material_shader_ptr = nullptr;

		ShaderSpecialization default_specialization = {};

		uint32_t pipeline_compilations[RSE::PIPELINE_SOURCE_MAX] = {};
	};

	static inline Data* data = nullptr;

	static void initialize(const String& p_defines = String());
	static void finalize();
	static _FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	static void init(const String p_defines);
	static void set_default_specialization(const ShaderSpecialization& p_specialization);
	static void enable_multiview_shader_group();
	static void enable_advanced_shader_group(bool p_needs_multiview = false);
	static bool is_multiview_shader_group_enabled();
	static bool is_advanced_shader_group_enabled(bool p_multiview);
	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);
	static RID get_default_shader_rd(bool p_is_multiview = false);

	SceneShaderForwardClustered() = delete;
	SceneShaderForwardClustered(const SceneShaderForwardClustered&) = delete;
	SceneShaderForwardClustered& operator=(const SceneShaderForwardClustered&) = delete;
	~SceneShaderForwardClustered() = delete;
};

} // namespace RendererSceneRenderImplementation

#define RB_SCOPE_FORWARD_CLUSTERED SNAME("forward_clustered")

#define RB_TEX_SPECULAR SNAME("specular")
#define RB_TEX_SPECULAR_MSAA SNAME("specular_msaa")
#define RB_TEX_NORMAL_ROUGHNESS SNAME("normal_roughness")
#define RB_TEX_NORMAL_ROUGHNESS_MSAA SNAME("normal_roughness_msaa")
#define RB_TEX_VOXEL_GI SNAME("voxel_gi")
#define RB_TEX_VOXEL_GI_MSAA SNAME("voxel_gi_msaa")

namespace RendererSceneRenderImplementation
{

class RenderForwardClustered final
{
	friend SceneShaderForwardClustered;

	enum
	{
		SCENE_UNIFORM_SET = 0,
		RENDER_PASS_UNIFORM_SET = 1,
		TRANSFORMS_UNIFORM_SET = 2,
		MATERIAL_UNIFORM_SET = 3,
	};

	enum
	{
		SDFGI_MAX_CASCADES = 8,
		MAX_VOXEL_GI_INSTANCESS = 8,
		MAX_LIGHTMAPS = 8,
		MAX_VOXEL_GI_INSTANCESS_PER_INSTANCE = 2,
		INSTANCE_DATA_BUFFER_MIN_SIZE = 4096
	};

	enum RenderListType
	{
		RENDER_LIST_OPAQUE,	   // used for opaque objects
		RENDER_LIST_MOTION,	   // used for opaque objects with motion
		RENDER_LIST_ALPHA,	   // used for transparent objects
		RENDER_LIST_SECONDARY, // used for shadows and other objects
		RENDER_LIST_MAX
	};

public:
	/* Framebuffer */

	class RenderBufferDataForwardClustered final : public RefCounted
	{

	private:
		RenderSceneBuffersRD* render_buffers = nullptr;
		RendererRD::FSR2Context* fsr2_context = nullptr;
#ifdef METAL_MFXTEMPORAL_ENABLED
		RendererRD::MFXTemporalContext* mfx_temporal_context = nullptr;
#endif

	public:
		ClusterBuilderRD* cluster_builder = nullptr;

		Projection ss_effects_data_ssil_last_frame_projections[RendererSceneRender::MAX_RENDER_VIEWS];
		Transform3D ss_effects_data_ssil_last_frame_transform;
		Projection ss_effects_data_ssr_last_frame_projections[RendererSceneRender::MAX_RENDER_VIEWS];
		Transform3D ss_effects_data_ssr_last_frame_transform;
		RendererRD::SSEffects::SSRenderBuffers ss_effects_data_ssil;
		RendererRD::SSEffects::SSRenderBuffers ss_effects_data_ssao;
		RendererRD::SSEffects::SSRRenderBuffers ss_effects_data_ssr = {Size2i(), {1, false}};

		enum DepthFrameBufferType
		{
			DEPTH_FB,
			DEPTH_FB_ROUGHNESS,
			DEPTH_FB_ROUGHNESS_VOXELGI
		};

		RID render_sdfgi_uniform_set;

		void ensure_specular();

		bool has_specular() const
		{
			return render_buffers->has_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_SPECULAR);
		}

		RID get_specular() const
		{
			return render_buffers->get_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_SPECULAR);
		}

		RID get_specular(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_SPECULAR, p_layer, 0);
		}

		RID get_specular_msaa(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_SPECULAR_MSAA, p_layer, 0);
		}

		void ensure_normal_roughness_texture();

		bool has_normal_roughness() const
		{
			return render_buffers->has_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS);
		}

		RID get_normal_roughness() const
		{
			return render_buffers->get_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS);
		}

		RID get_normal_roughness(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS, p_layer, 0);
		}

		RID get_normal_roughness_msaa() const
		{
			return render_buffers->get_texture(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS_MSAA);
		}

		RID get_normal_roughness_msaa(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS_MSAA, p_layer, 0);
		}

		void ensure_voxelgi();

		bool has_voxelgi() const
		{
			return render_buffers->has_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_VOXEL_GI);
		}

		RID get_voxelgi() const
		{
			return render_buffers->get_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_VOXEL_GI);
		}

		RID get_voxelgi(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_VOXEL_GI, p_layer, 0);
		}

		RID get_voxelgi_msaa(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_VOXEL_GI_MSAA, p_layer, 0);
		}

		void ensure_fsr2(RendererRD::FSR2Effect* p_effect);

		RendererRD::FSR2Context* get_fsr2_context() const { return fsr2_context; }

#ifdef METAL_MFXTEMPORAL_ENABLED
		bool ensure_mfx_temporal(RendererRD::MFXTemporalEffect* p_effect);

		RendererRD::MFXTemporalContext* get_mfx_temporal_context() const
		{
			return mfx_temporal_context;
		}
#endif

		RID get_color_only_fb();
		RID get_color_pass_fb(uint32_t p_color_pass_flags);
		RID get_depth_fb(DepthFrameBufferType p_type = DEPTH_FB);
		RID get_specular_only_fb();
		RID get_velocity_only_fb();

		void configure(RenderSceneBuffersRD* p_render_buffers);
		void free_data();

		static RDC::DataFormat get_specular_format();
		static uint32_t get_specular_usage_bits(bool p_resolve, bool p_msaa, bool p_storage);
		static RDC::DataFormat get_normal_roughness_format();
		static uint32_t get_normal_roughness_usage_bits(
			bool p_resolve, bool p_msaa, bool p_storage);
		static RDC::DataFormat get_voxelgi_format();
		static uint32_t get_voxelgi_usage_bits(bool p_resolve, bool p_msaa, bool p_storage);
	};

public:
	static void setup_render_buffer_data(Ref<RenderSceneBuffersRD> p_render_buffers);
private:

	static void _update_render_base_uniform_set();
	static RID _setup_sdfgi_render_pass_uniform_set(RID p_albedo_texture, RID p_emission_texture,
		RID p_emission_aniso_texture, RID p_geom_facing_texture,
		const RendererRD::Samplers& p_samplers, uint32_t p_uniform_buffer_index);
	static RID _setup_render_pass_uniform_set(RenderListType p_render_list,
		const RenderDataRD* p_render_data, bool p_is_multiview, RID p_radiance_texture,
		const RendererRD::Samplers& p_samplers, uint32_t p_uniform_buffer_index,
		bool p_use_directional_shadow_atlas = false);



	using LTC = ForwardLTC;

	enum PassMode
	{
		PASS_MODE_COLOR,
		PASS_MODE_SHADOW,
		PASS_MODE_SHADOW_DP,
		PASS_MODE_DEPTH,
		PASS_MODE_DEPTH_NORMAL_ROUGHNESS,
		PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI,
		PASS_MODE_DEPTH_MATERIAL,
		PASS_MODE_SDF,
		PASS_MODE_MAX
	};

	enum ColorPassFlags
	{
		COLOR_PASS_FLAG_TRANSPARENT = 1 << 0,
		COLOR_PASS_FLAG_SEPARATE_SPECULAR = 1 << 1,
		COLOR_PASS_FLAG_MULTIVIEW = 1 << 2,
		COLOR_PASS_FLAG_MOTION_VECTORS = 1 << 3,
	};

	struct GeometryInstanceSurfaceDataCache;
	using RenderElementInfo = uint64_t;
	static constexpr uint32_t MAX_ELEMENT_REPEATS = (1u << 20) - 1u;

	using RenderListParameters = std::tuple<GeometryInstanceSurfaceDataCache**, RenderElementInfo*, int, bool, PassMode, uint32_t, bool, uint32_t, RID, bool, Vector2, float, float, RD::FramebufferFormatID, uint32_t, bool, SceneShaderForwardClustered::ShaderSpecialization>;
	static inline RenderListParameters make_render_list_params(GeometryInstanceSurfaceDataCache** p_elements,
		RenderElementInfo* p_element_info, int p_element_count, bool p_reverse_cull,
		PassMode p_pass_mode, uint32_t p_color_pass_flags, bool p_no_gi,
		bool p_use_directional_soft_shadows, RID p_render_pass_uniform_set,
		bool p_force_wireframe = false, const Vector2& p_uv_offset = Vector2(),
		float p_lod_distance_multiplier = 0.0f, float p_screen_mesh_lod_threshold = 0.0f,
		uint32_t p_view_count = 1, uint32_t p_element_offset = 0,
		SceneShaderForwardClustered::ShaderSpecialization p_base_specialization = {})
	{
		return RenderListParameters(p_elements, p_element_info, p_element_count, p_reverse_cull, p_pass_mode, p_color_pass_flags, p_no_gi, p_view_count, p_render_pass_uniform_set, p_force_wireframe, p_uv_offset, p_lod_distance_multiplier, p_screen_mesh_lod_threshold, 0, p_element_offset, p_use_directional_soft_shadows, p_base_specialization);
	}

	using LightmapData = ForwardLightmapData;
	using LightmapCaptureData = ForwardLightmapCaptureData;

	// When changing any of these enums, remember to change the corresponding enums in the shader
	// files as well.
	enum
	{
		INSTANCE_DATA_FLAG_MULTIMESH_INDIRECT = 1 << 2,
		INSTANCE_DATA_FLAGS_DYNAMIC = 1 << 3,
		INSTANCE_DATA_FLAGS_NON_UNIFORM_SCALE = 1 << 4,
		INSTANCE_DATA_FLAG_USE_GI_BUFFERS = 1 << 5,
		INSTANCE_DATA_FLAG_USE_SDFGI = 1 << 6,
		INSTANCE_DATA_FLAG_USE_LIGHTMAP_CAPTURE = 1 << 7,
		INSTANCE_DATA_FLAG_USE_LIGHTMAP = 1 << 8,
		INSTANCE_DATA_FLAG_USE_SH_LIGHTMAP = 1 << 9,
		INSTANCE_DATA_FLAG_USE_VOXEL_GI = 1 << 10,
		INSTANCE_DATA_FLAG_PARTICLES = 1 << 11,
		INSTANCE_DATA_FLAG_MULTIMESH = 1 << 12,
		INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D = 1 << 13,
		INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR = 1 << 14,
		INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA = 1 << 15,
		INSTANCE_DATA_FLAGS_PARTICLE_TRAIL_SHIFT = 16,
		INSTANCE_DATA_FLAGS_PARTICLE_TRAIL_MASK = 0xFF,
		INSTANCE_DATA_FLAGS_FADE_SHIFT = 24,
		INSTANCE_DATA_FLAGS_FADE_MASK = 0xFFUL << INSTANCE_DATA_FLAGS_FADE_SHIFT
	};

	struct SceneState
	{
		// This struct is loaded into Set 1 - Binding 1, populated at start of rendering a frame,
		// must match with shader code
		struct UBO
		{
			uint32_t cluster_shift;
			uint32_t cluster_width;
			uint32_t cluster_type_size;
			uint32_t max_cluster_element_count_div_32;

			uint32_t ss_effects_flags;
			float ssao_light_affect;
			float ssao_ao_affect;
			uint32_t pad1;

			float sdf_to_bounds[16];

			int32_t sdf_offset[3];
			uint32_t pad2;

			int32_t sdf_size[3];
			uint32_t gi_upscale_for_msaa;

			uint32_t volumetric_fog_enabled;
			float volumetric_fog_inv_length;
			float volumetric_fog_detail_spread;
			uint32_t volumetric_fog_pad;
		};

		using PushConstantUbershader = PushConstantUbershaderT<SceneShaderForwardClustered>;

		struct PushConstant
		{
			uint32_t base_index; //
			uint32_t uv_offset;	 // packed
			uint32_t multimesh_motion_vectors_current_offset;
			uint32_t multimesh_motion_vectors_previous_offset;
			PushConstantUbershader ubershader;
		};

		struct InstanceData
		{
			float transform[12];
			float compressed_aabb_position[4];
			float compressed_aabb_size[4];
			float uv_scale[4];
			uint32_t flags;
			uint32_t instance_uniforms_ofs; // base offset in global buffer for instance variables
			uint32_t gi_offset; // GI information when using lightmapping (VCT or lightmap index)
			uint32_t layer_mask;
			float prev_transform[12];
			float lightmap_uv_scale[4];
#ifdef REAL_T_IS_DOUBLE
			float model_precision[4];
			float prev_model_precision[4];
#endif

			// These setters allow us to copy the data over with operation when using floats.
			inline void set_lightmap_uv_scale(const Rect2& p_rect)
			{
#ifdef REAL_T_IS_DOUBLE
				lightmap_uv_scale[0] = p_rect.position.x;
				lightmap_uv_scale[1] = p_rect.position.y;
				lightmap_uv_scale[2] = p_rect.size.x;
				lightmap_uv_scale[3] = p_rect.size.y;
#else
				Rect2* rect = reinterpret_cast<Rect2*>(lightmap_uv_scale);
				*rect = p_rect;
#endif
			}

			inline void set_compressed_aabb(const AABB& p_aabb)
			{
#ifdef REAL_T_IS_DOUBLE
				compressed_aabb_position[0] = p_aabb.position.x;
				compressed_aabb_position[1] = p_aabb.position.y;
				compressed_aabb_position[2] = p_aabb.position.z;

				compressed_aabb_size[0] = p_aabb.size.x;
				compressed_aabb_size[1] = p_aabb.size.y;
				compressed_aabb_size[2] = p_aabb.size.z;
#else
				Vector3* compressed_aabb_position_vec3 =
					reinterpret_cast<Vector3*>(compressed_aabb_position);
				Vector3* compressed_aabb_size_vec3 =
					reinterpret_cast<Vector3*>(compressed_aabb_size);
				*compressed_aabb_position_vec3 = p_aabb.position;
				*compressed_aabb_size_vec3 = p_aabb.size;
#endif
			}

			inline void set_uv_scale(const Vector4& p_uv_scale)
			{
#ifdef REAL_T_IS_DOUBLE
				uv_scale[0] = p_uv_scale.x;
				uv_scale[1] = p_uv_scale.y;
				uv_scale[2] = p_uv_scale.z;
				uv_scale[3] = p_uv_scale.w;
#else
				Vector4* uv_scale_vec4 = reinterpret_cast<Vector4*>(uv_scale);
				*uv_scale_vec4 = p_uv_scale;
#endif
			}
		};

		static_assert(std::is_trivially_destructible_v<InstanceData>);
		static_assert(std::is_trivially_constructible_v<InstanceData>);

		UBO ubo;

		LocalVector<RID> uniform_buffers;
		LocalVector<RID> implementation_uniform_buffers;
		uint32_t used_uniform_buffer_count = 0;

		LightmapData lightmaps[MAX_LIGHTMAPS];
		RID lightmap_ids[MAX_LIGHTMAPS];
		bool lightmap_has_sh[MAX_LIGHTMAPS];
		uint32_t lightmaps_used = 0;
		uint32_t max_lightmaps;
		RID lightmap_buffer;

		MultiUmaBuffer<1u> instance_buffer[RENDER_LIST_MAX] = {
			MultiUmaBuffer<1u>("RENDER_LIST_OPAQUE"), MultiUmaBuffer<1u>("RENDER_LIST_MOTION"),
			MultiUmaBuffer<1u>("RENDER_LIST_ALPHA"), MultiUmaBuffer<1u>("RENDER_LIST_SECONDARY")};
		InstanceData* curr_gpu_ptr[RENDER_LIST_MAX] = {};

		LightmapCaptureData* lightmap_captures = nullptr;
		uint32_t max_lightmap_captures;
		RID lightmap_capture_buffer;

		RID voxelgi_ids[MAX_VOXEL_GI_INSTANCESS];
		uint32_t voxelgis_used = 0;

		bool used_screen_texture = false;
		bool used_normal_texture = false;
		bool used_depth_texture = false;
		bool used_sss = false;
		bool used_lightmap = false;
		bool used_opaque_stencil = false;

		using ShadowPass = SceneShadowPassT<PassMode>;

		LocalVector<ShadowPass> shadow_passes;

		void grow_instance_buffer(
			RenderListType p_render_list, uint32_t p_req_element_count, bool p_append);
	};

	static uint32_t _setup_environment(const RenderDataRD* p_render_data, bool p_no_fog,
		const Size2i& p_screen_size, const Size2& p_viewport_size, const Color& p_default_bg_color,
		bool p_opaque_render_buffers = false, bool p_apply_alpha_multiplier = false,
		bool p_pancake_shadows = false);
	static void _setup_voxelgis(const PagedArray<RID>& p_voxelgis);
	static void _setup_lightmaps(const RenderDataRD* p_render_data, const PagedArray<RID>& p_lightmaps,
		const Transform3D& p_cam_transform);



	static_assert(std::is_trivially_destructible_v<RenderElementInfo>);
	static_assert(std::is_trivially_constructible_v<RenderElementInfo>);

	template <PassMode p_pass_mode, uint32_t p_color_pass_flags = 0>
	static _FORCE_INLINE_ void _render_list_template(RenderingDevice::DrawListID p_draw_list,
		RenderingDevice::FramebufferFormatID p_framebuffer_Format, RenderListParameters* p_params,
		uint32_t p_from_element, uint32_t p_to_element);
	static void _render_list(RenderingDevice::DrawListID p_draw_list,
		RenderingDevice::FramebufferFormatID p_framebuffer_Format, RenderListParameters* p_params,
		uint32_t p_from_element, uint32_t p_to_element);
	static void _render_list_with_draw_list(RenderListParameters* p_params, RID p_framebuffer,
		uint32_t p_draw_flags = RD::DRAW_DEFAULT_ALL,
		const Vector<Color>& p_clear_color_values = Vector<Color>(),
		float p_clear_depth_value = 0.0, uint32_t p_clear_stencil_value = 0,
		const Rect2& p_region = Rect2());

	static void _fill_instance_data(RenderListType p_render_list, int* p_render_info = nullptr,
		uint32_t p_offset = 0, int32_t p_max_elements = -1, bool p_update_buffer = true);
	static void _fill_render_list(RenderListType p_render_list, const RenderDataRD* p_render_data,
		PassMode p_pass_mode, bool p_using_sdfgi = false, bool p_using_opaque_gi = false,
		bool p_using_motion_pass = false, bool p_append = false);

	struct GeometryInstanceData;
	class GeometryInstanceForwardClustered;

	using GeometryInstanceLightmapSH = RendererSceneRenderImplementation::RendererGeometryInstanceLightmapSH;

	// Cached data for drawing surfaces
	struct GeometryInstanceSurfaceDataCache
	{
		enum
		{
			FLAG_PASS_DEPTH = 1,
			FLAG_PASS_OPAQUE = 2,
			FLAG_PASS_ALPHA = 4,
			FLAG_PASS_SHADOW = 8,
			FLAG_USES_SHARED_SHADOW_MATERIAL = 128,
			FLAG_USES_SUBSURFACE_SCATTERING = 2048,
			FLAG_USES_SCREEN_TEXTURE = 4096,
			FLAG_USES_DEPTH_TEXTURE = 8192,
			FLAG_USES_NORMAL_TEXTURE = 16384,
			FLAG_USES_DOUBLE_SIDED_SHADOWS = 32768,
			FLAG_USES_PARTICLE_TRAILS = 65536,
			FLAG_USES_MOTION_VECTOR = 131072,
			FLAG_USES_STENCIL = 262144,
		};

		uint64_t sort_keys[2];
		static _FORCE_INLINE_ void _sk_set(uint64_t& r_k, uint32_t p_shift, uint64_t p_mask, uint64_t p_v)
		{
			r_k = (r_k & ~(p_mask << p_shift)) | ((p_v & p_mask) << p_shift);
		}
		_FORCE_INLINE_ uint32_t sort_priority() const { return uint32_t(sort_keys[1] >> 56); }
		_FORCE_INLINE_ void set_sort_lod_index(uint64_t v) { _sk_set(sort_keys[0], 0, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_uses_softshadow(uint64_t v) { _sk_set(sort_keys[0], 8, 1ULL, v); }
		_FORCE_INLINE_ void set_sort_uses_projector(uint64_t v) { _sk_set(sort_keys[0], 9, 1ULL, v); }
		_FORCE_INLINE_ void set_sort_uses_forward_gi(uint64_t v) { _sk_set(sort_keys[0], 10, 1ULL, v); }
		_FORCE_INLINE_ void set_sort_uses_lightmap(uint64_t v) { _sk_set(sort_keys[0], 11, 1ULL, v); }
		_FORCE_INLINE_ void set_sort_depth_layer(uint64_t v) { _sk_set(sort_keys[0], 12, 0xFULL, v); }
		_FORCE_INLINE_ void set_sort_surface_index(uint64_t v) { _sk_set(sort_keys[0], 16, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_geometry_id(uint64_t v) { _sk_set(sort_keys[0], 24, 0xFFFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_material_id_hi(uint64_t v) { _sk_set(sort_keys[0], 56, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_material_id_lo(uint64_t v) { _sk_set(sort_keys[1], 0, 0xFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_shader_id(uint64_t v) { _sk_set(sort_keys[1], 24, 0xFFFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_priority(uint64_t v) { _sk_set(sort_keys[1], 56, 0xFFULL, v); }

		RSE::PrimitiveType primitive = RSE::PRIMITIVE_MAX;
		uint32_t flags = 0;
		uint32_t surface_index = 0;
		uint32_t color_pass_inclusion_mask = 0;

		void* surface = nullptr;
		RID material_uniform_set;
		SceneShaderForwardClustered::ShaderData* shader = nullptr;
		SceneShaderForwardClustered::MaterialData* material = nullptr;

		void* surface_shadow = nullptr;
		RID material_uniform_set_shadow;
		SceneShaderForwardClustered::ShaderData* shader_shadow = nullptr;

		GeometryInstanceSurfaceDataCache* next = nullptr;
		GeometryInstanceForwardClustered* owner = nullptr;
		SelfList<GeometryInstanceSurfaceDataCache> compilation_dirty_element;
		SelfList<GeometryInstanceSurfaceDataCache> compilation_all_element;

		GeometryInstanceSurfaceDataCache()
			: compilation_dirty_element(this), compilation_all_element(this)
		{
		}
	};

	class GeometryInstanceForwardClustered : public RenderGeometryInstance
	{
	public:
		// lightmap
		RID lightmap_instance;
		Rect2 lightmap_uv_scale;
		uint32_t lightmap_slice_index;
		GeometryInstanceLightmapSH* lightmap_sh = nullptr;

		// used during rendering

		uint32_t gi_offset_cache = 0;
		bool store_transform_cache = true;
		RID transforms_uniform_set;
		uint32_t instance_count = 0;
		uint32_t trail_steps = 1;
		bool can_sdfgi = false;
		bool using_projectors = false;
		bool using_softshadows = false;

		// used during setup
		uint64_t prev_transform_change_frame = 0xFFFFFFFF;

		enum TransformStatus
		{
			NONE,
			MOVED,
			TELEPORTED,
		} transform_status = TransformStatus::MOVED;

		Transform3D prev_transform;
		RID voxel_gi_instances[MAX_VOXEL_GI_INSTANCESS_PER_INSTANCE];
		GeometryInstanceSurfaceDataCache* surface_caches = nullptr;
		SelfList<GeometryInstanceForwardClustered> dirty_list_element;

		GeometryInstanceForwardClustered() : dirty_list_element(this) {}

		virtual void _mark_dirty() override;

		virtual void set_transform(const Transform3D& p_transform, const AABB& p_aabb,
			const AABB& p_transformed_aabb) override;
		virtual void reset_motion_vectors() override;
		virtual void set_use_lightmap(RID p_lightmap_instance, const Rect2& p_lightmap_uv_scale,
			int p_lightmap_slice_index) override;
		virtual void set_lightmap_capture(const Color* p_sh9) override;

		virtual void pair_voxel_gi_instances(
			const RID* p_voxel_gi_instances, uint32_t p_voxel_gi_instance_count) override;

		virtual void set_softshadow_projector_pairing(bool p_softshadow, bool p_projector) override;
	};

	// These are not used in the Forward+ path, it has different light clustering tech.
	static uint32_t get_max_lights_total() { return 0; }

	static uint32_t get_max_lights_per_mesh() { return 0; }

	static void _geometry_instance_dependency_changed(
		Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker);
	static void _geometry_instance_dependency_deleted(
		const RID& p_dependency, DependencyTracker* p_tracker);

	using SurfacePipelineData = SurfacePipelineDataT<SceneShaderForwardClustered::ShaderData>;

	using GlobalPipelineData = uint32_t;
	enum GlobalPipelineBits : uint32_t
	{
		GPD_TEXTURE_SAMPLES_MASK = 0x7u,
		GPD_USE_REFLECTION_PROBES = 1u << 3,
		GPD_USE_SEPARATE_SPECULAR = 1u << 4,
		GPD_USE_MOTION_VECTORS = 1u << 5,
		GPD_USE_NORMAL_AND_ROUGHNESS = 1u << 6,
		GPD_USE_LIGHTMAPS = 1u << 7,
		GPD_USE_VOXELGI = 1u << 8,
		GPD_USE_SDFGI = 1u << 9,
		GPD_USE_MULTIVIEW = 1u << 10,
		GPD_USE_16_BIT_SHADOWS = 1u << 11,
		GPD_USE_32_BIT_SHADOWS = 1u << 12,
		GPD_USE_SHADOW_CUBEMAPS = 1u << 13,
		GPD_USE_SHADOW_DUAL_PARABOLOID = 1u << 14,
	};
	static inline void _gpd_set(GlobalPipelineData& r_gpd, uint32_t p_bit, bool p_val)
	{
		r_gpd = p_val ? (r_gpd | p_bit) : (r_gpd & ~p_bit);
	}

	typedef Pair<SceneShaderForwardClustered::ShaderData*,
		SceneShaderForwardClustered::ShaderData::PipelineKey>
		ShaderPipelinePair;

	static void _update_global_pipeline_data_requirements_from_project();
	static void _update_global_pipeline_data_requirements_from_light_storage();
	static void _geometry_instance_add_surface_with_material(GeometryInstanceForwardClustered* ginstance,
		uint32_t p_surface, SceneShaderForwardClustered::MaterialData* p_material,
		uint32_t p_material_id, uint32_t p_shader_id, RID p_mesh);
	static void _geometry_instance_add_surface_with_material_chain(
		GeometryInstanceForwardClustered* ginstance, uint32_t p_surface,
		SceneShaderForwardClustered::MaterialData* p_material, RID p_mat_src, RID p_mesh);
	static void _geometry_instance_add_surface(GeometryInstanceForwardClustered* ginstance,
		uint32_t p_surface, RID p_material, RID p_mesh);
	static void _geometry_instance_update(RenderGeometryInstance* p_geometry_instance);
	static void _mesh_compile_pipeline_for_surface(SceneShaderForwardClustered::ShaderData* p_shader,
		void* p_mesh_surface, bool p_ubershader, bool p_instanced_surface,
		RSE::PipelineSource p_source,
		SceneShaderForwardClustered::ShaderData::PipelineKey& r_pipeline_key,
		Vector<ShaderPipelinePair>* r_pipeline_pairs = nullptr);
	static void _mesh_compile_pipelines_for_surface(const SurfacePipelineData& p_surface,
		const GlobalPipelineData& p_global, RSE::PipelineSource p_source,
		Vector<ShaderPipelinePair>* r_pipeline_pairs = nullptr);
	static void _mesh_generate_all_pipelines_for_surface_cache(
		GeometryInstanceSurfaceDataCache* p_surface_cache, const GlobalPipelineData& p_global);
	static void _update_dirty_geometry_instances();
	static void _update_dirty_geometry_pipelines();

	// Global data about the scene that can be used to pre-allocate resources without relying on
	// culling.

	using RenderList = SceneRenderList<GeometryInstanceSurfaceDataCache, RenderElementInfo>;

	static void _update_shader_quality_settings();

	/* SDFGI */
	static void _update_sdfgi(RenderDataRD* p_render_data);

	/* Volumetric fog */

	static void _update_volumetric_fog(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_environment,
		const Projection& p_cam_projection, const Transform3D& p_cam_transform,
		const Transform3D& p_prev_cam_inv_transform, RID p_shadow_atlas,
		int p_directional_light_count, bool p_use_directional_shadows, int p_positional_light_count,
		int p_voxel_gi_count, const PagedArray<RID>& p_fog_volumes);

	/* Render shadows */

	static void _render_shadow_pass(RID p_light, RID p_shadow_atlas, int p_pass,
		const PagedArray<RenderGeometryInstance*>& p_instances, float p_lod_distance_multiplier = 0,
		float p_screen_mesh_lod_threshold = 0.0, bool p_open_pass = true, bool p_close_pass = true,
		bool p_clear_region = true, RenderingServerTypes::RenderInfo* p_render_info = nullptr,
		const Size2i& p_viewport_size = Size2i(1, 1),
		const Transform3D& p_main_cam_transform = Transform3D());
	static void _render_shadow_begin();
	static void _render_shadow_append(RID p_framebuffer,
		const PagedArray<RenderGeometryInstance*>& p_instances, const Projection& p_projection,
		const Transform3D& p_transform, float p_zfar, float p_bias, float p_normal_bias,
		bool p_reverse_cull_face, bool p_use_dp, bool p_use_dp_flip, bool p_use_pancake,
		float p_lod_distance_multiplier = 0.0, float p_screen_mesh_lod_threshold = 0.0,
		const Rect2i& p_rect = Rect2i(), bool p_flip_y = false, bool p_clear_region = true,
		bool p_begin = true, bool p_end = true,
		RenderingServerTypes::RenderInfo* p_render_info = nullptr,
		const Size2i& p_viewport_size = Size2i(1, 1),
		const Transform3D& p_main_cam_transform = Transform3D());
	static void _render_shadow_process();
	static void _render_shadow_end();

	/* Render Scene */
	static void _process_ssao(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_environment,
		const RID* p_normal_buffers, const Projection* p_projections);
	static void _process_ssil(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_environment,
		const RID* p_normal_buffers, const Projection* p_projections,
		const Transform3D& p_transform);
	static void _process_ssr(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_environment,
		const RID* p_normal_slices, const Projection* p_projections, const Vector3* p_eye_offsets,
		const Transform3D& p_transform);
	static void _copy_framebuffer_to_ss_effects(
		Ref<RenderSceneBuffersRD> p_render_buffers, bool p_use_ssil, bool p_use_ssr);
	static void _pre_opaque_render(RenderDataRD* p_render_data, bool p_use_ssao, bool p_use_ssil,
		bool p_use_ssr, bool p_use_gi, const RID* p_normal_roughness_slices, RID p_voxel_gi_buffer);
	static void _process_sss(Ref<RenderSceneBuffersRD> p_render_buffers, const Projection& p_camera);

	/* Debug */
	static void _debug_draw_cluster(Ref<RenderSceneBuffersRD> p_render_buffers);

public:
	/* setup */

	static RID _render_buffers_get_normal_texture(Ref<RenderSceneBuffersRD> p_render_buffers);
	static RID _render_buffers_get_velocity_texture(Ref<RenderSceneBuffersRD> p_render_buffers);

	static void environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to);
	static void environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to);
	static void environment_set_ssr_half_size(bool p_half_size);
	static void environment_set_ssr_roughness_quality(
		RSE::EnvironmentSSRRoughnessQuality p_quality);

	static void sub_surface_scattering_set_quality(
		RSE::SubSurfaceScatteringQuality p_quality);
	static void sub_surface_scattering_set_scale(float p_scale, float p_depth_scale);

	/* Rendering */

	static void _render_scene(RenderDataRD* p_render_data, const Color& p_default_bg_color);
	static void _render_buffers_debug_draw(const RenderDataRD* p_render_data);

	static void _render_material(const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, bool p_cam_orthogonal,
		const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
		const Rect2i& p_region, float p_exposure_normalization);
	static void _render_uv2(const PagedArray<RenderGeometryInstance*>& p_instances,
		RID p_framebuffer, const Rect2i& p_region);
	static void _render_sdfgi(Ref<RenderSceneBuffersRD> p_render_buffers, const Vector3i& p_from,
		const Vector3i& p_size, const AABB& p_bounds,
		const PagedArray<RenderGeometryInstance*>& p_instances, const RID& p_albedo_texture,
		const RID& p_emission_texture, const RID& p_emission_aniso_texture,
		const RID& p_geom_facing_texture, float p_exposure_normalization);
	static void _render_particle_collider_heightfield(RID p_fb, const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, const PagedArray<RenderGeometryInstance*>& p_instances);

public:
	struct Data
	{
		RID render_base_uniform_set;
		uint64_t lightmap_texture_array_version = 0xFFFFFFFF;
		ShaderRD best_fit_normal_shader{BestFitNormalShaderRD()};
		RID best_fit_normal_shader_version;
		RID best_fit_normal_pipeline;
		RID best_fit_normal_texture;
		ShaderRD dfg_lut_shader{IntegrateDfgShaderRD()};
		RID dfg_lut_shader_version;
		RID dfg_lut_pipeline;
		RID dfg_lut_texture;
		LTC ltc;
		SceneState scene_state;
		HashMap<Size2i, RID> sdfgi_framebuffer_size_cache;

		SelfList<GeometryInstanceForwardClustered>::List geometry_instance_dirty_list;
		SelfList<GeometryInstanceSurfaceDataCache>::List geometry_surface_compilation_dirty_list;
		SelfList<GeometryInstanceSurfaceDataCache>::List geometry_surface_compilation_all_list;

		PagedAllocator<GeometryInstanceForwardClustered> geometry_instance_alloc;
		PagedAllocator<GeometryInstanceSurfaceDataCache> geometry_instance_surface_alloc;
		PagedAllocator<GeometryInstanceLightmapSH> geometry_instance_lightmap_sh;

		GlobalPipelineData global_pipeline_data_compiled = {};
		GlobalPipelineData global_pipeline_data_required = {};
		bool global_surface_screen_texture_used = false;
		bool global_surface_normal_texture_used = false;
		bool global_surface_depth_texture_used = false;
		bool global_surface_sss_used = false;

		RenderList render_list[RENDER_LIST_MAX];

		RendererRD::TAA* taa = nullptr;
		RendererRD::FSR2Effect* fsr2_effect = nullptr;
#ifdef METAL_MFXTEMPORAL_ENABLED
		RendererRD::MFXTemporalEffect* mfx_temporal_effect = nullptr;
#endif
		RendererRD::MotionVectorsStore* motion_vectors_store = nullptr;

		ClusterBuilderSharedDataRD cluster_builder_shared;
		ClusterBuilderRD* current_cluster_builder = nullptr;

		RID shadow_sampler;
	};

	static inline Data* data = nullptr;

	static void initialize();
	static void finalize();
	static _FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	static ClusterBuilderSharedDataRD* get_cluster_builder_shared()
	{
		return &data->cluster_builder_shared;
	}

	/* callback from updating our lighting UBOs, used to populate cluster builder */
	static void setup_added_reflection_probe(
		const Transform3D& p_transform, const Vector3& p_half_size);
	static void setup_added_light(const RSE::LightType p_type, const Transform3D& p_transform,
		float p_radius, float p_spot_aperture, const Vector2& p_area_size);
	static void setup_added_decal(const Transform3D& p_transform, const Vector3& p_half_size);

	static void base_uniforms_changed();

	/* SDFGI UPDATE */

	static void sdfgi_update(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_environment,
		const Vector3& p_world_position);
	static int sdfgi_get_pending_region_count(
		const Ref<RenderSceneBuffers>& p_render_buffers);
	static AABB sdfgi_get_pending_region_bounds(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region);
	static uint32_t sdfgi_get_pending_region_cascade(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region);

	static RID sdfgi_get_ubo() { return RendererRD::GI::sdfgi_ubo; }

	/* GEOMETRY INSTANCE */

	static RenderGeometryInstance* geometry_instance_create(RID p_base);
	static void geometry_instance_free(RenderGeometryInstance* p_geometry_instance);

	static uint32_t geometry_instance_get_pair_mask();

	/* PIPELINES */

	static void mesh_generate_pipelines(RID p_mesh, bool p_background_compilation);
	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);

	/* SHADER LIBRARY */

	static void enable_features(uint32_t p_feature_bits);
	static String get_name();

	static bool free(RID p_rid);

	static void update();

	RenderForwardClustered() = delete;
	RenderForwardClustered(const RenderForwardClustered&) = delete;
	RenderForwardClustered& operator=(const RenderForwardClustered&) = delete;
	~RenderForwardClustered() = delete;
};
} // namespace RendererSceneRenderImplementation

#include "main/splash.gen.h"

#include "core/io/ip.h"

namespace RendererSceneRenderImplementation
{

class SceneShaderForwardMobile final
{
private:
	static inline Mutex shader_mutex;

public:
	enum ShaderVersion
	{
		SHADER_VERSION_COLOR_PASS,
		SHADER_VERSION_LIGHTMAP_COLOR_PASS,
		SHADER_VERSION_SHADOW_PASS,
		SHADER_VERSION_SHADOW_PASS_DP,
		SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL,

		SHADER_VERSION_COLOR_PASS_MULTIVIEW,
		SHADER_VERSION_LIGHTMAP_COLOR_PASS_MULTIVIEW,
		SHADER_VERSION_SHADOW_PASS_MULTIVIEW,
		SHADER_VERSION_MOTION_VECTORS_MULTIVIEW,

		SHADER_VERSION_MAX
	};

	enum ShaderCount
	{
		SHADER_COUNT_NONE,
		SHADER_COUNT_SINGLE,
		SHADER_COUNT_MULTIPLE
	};

	_FORCE_INLINE_ static ShaderCount shader_count_for(uint32_t p_count)
	{
		if (p_count == 0) {
			return SHADER_COUNT_NONE;
		}
		else if (p_count == 1) {
			return SHADER_COUNT_SINGLE;
		}
		else {
			return SHADER_COUNT_MULTIPLE;
		}
	}

	enum ShaderGroup
	{
		SHADER_GROUP_FP32,
		SHADER_GROUP_FP32_MULTIVIEW,
		SHADER_GROUP_FP16,
		SHADER_GROUP_FP16_MULTIVIEW,
	};

	struct ShaderSpecialization
	{
		uint32_t packed_0;
		uint32_t packed_1;
		union
		{
			float packed_2;
			float luminance_multiplier;
		};

		static _FORCE_INLINE_ void _set_bits(uint32_t& r_w, uint32_t p_shift, uint32_t p_mask, uint32_t p_v)
		{
			r_w = (r_w & ~(p_mask << p_shift)) | ((p_v & p_mask) << p_shift);
		}
		_FORCE_INLINE_ void set_decal_use_mipmaps(uint32_t v) { _set_bits(packed_0, 3, 1u, v); }
		_FORCE_INLINE_ void set_projector_use_mipmaps(uint32_t v) { _set_bits(packed_0, 4, 1u, v); }
		_FORCE_INLINE_ void set_use_lightmap_bicubic_filter(uint32_t v) { _set_bits(packed_0, 10, 1u, v); }
		_FORCE_INLINE_ void set_use_material_debanding(uint32_t v) { _set_bits(packed_0, 11, 1u, v); }
		_FORCE_INLINE_ void set_soft_shadow_samples(uint32_t v) { _set_bits(packed_0, 20, 0x3Fu, v); }
		_FORCE_INLINE_ void set_penumbra_shadow_samples(uint32_t v) { _set_bits(packed_0, 26, 0x3Fu, v); }
		_FORCE_INLINE_ void set_directional_soft_shadow_samples(uint32_t v) { _set_bits(packed_1, 0, 0x3Fu, v); }
		_FORCE_INLINE_ void set_directional_penumbra_shadow_samples(uint32_t v) { _set_bits(packed_1, 6, 0x3Fu, v); }
	};

	using UbershaderConstants = ForwardUbershaderConstants;

	struct ShaderData : public RendererRD::MaterialStorage::ShaderData
	{
		enum DepthDraw
		{
			DEPTH_DRAW_DISABLED,
			DEPTH_DRAW_OPAQUE,
			DEPTH_DRAW_ALWAYS
		};

		enum DepthTest
		{
			DEPTH_TEST_DISABLED,
			DEPTH_TEST_ENABLED,
			DEPTH_TEST_ENABLED_INVERTED,
		};

		enum CullVariant
		{
			CULL_VARIANT_NORMAL,
			CULL_VARIANT_REVERSED,
			CULL_VARIANT_DOUBLE_SIDED,
			CULL_VARIANT_MAX

		};

		enum AlphaAntiAliasing
		{
			ALPHA_ANTIALIASING_OFF,
			ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE,
			ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE
		};

		enum StencilFlags
		{
			STENCIL_FLAG_READ = 1,
			STENCIL_FLAG_WRITE = 2,
			STENCIL_FLAG_WRITE_DEPTH_FAIL = 4,
		};

		enum StencilCompare
		{
			STENCIL_COMPARE_LESS,
			STENCIL_COMPARE_EQUAL,
			STENCIL_COMPARE_LESS_OR_EQUAL,
			STENCIL_COMPARE_GREATER,
			STENCIL_COMPARE_NOT_EQUAL,
			STENCIL_COMPARE_GREATER_OR_EQUAL,
			STENCIL_COMPARE_ALWAYS,
			STENCIL_COMPARE_MAX // Not an actual operator, just the amount of operators.
		};

		struct PipelineKey
		{
			RD::VertexFormatID vertex_format_id;
			RD::FramebufferFormatID framebuffer_format_id;
			RDC::PolygonCullMode cull_mode = RDC::POLYGON_CULL_MAX;
			RSE::PrimitiveType primitive_type = RSE::PRIMITIVE_MAX;
			ShaderSpecialization shader_specialization = {};
			ShaderVersion version = SHADER_VERSION_MAX;
			uint32_t render_pass = 0;
			uint32_t wireframe = false;
			uint32_t ubershader = false;

			uint32_t hash() const
			{
				uint32_t h = hash_murmur3_one_32(vertex_format_id);
				h = hash_murmur3_one_32(framebuffer_format_id, h);
				h = hash_murmur3_one_32(cull_mode, h);
				h = hash_murmur3_one_32(primitive_type, h);
				h = hash_murmur3_one_32(shader_specialization.packed_0, h);
				h = hash_murmur3_one_32(shader_specialization.packed_1, h);
				h = hash_murmur3_one_float(shader_specialization.packed_2, h);
				h = hash_murmur3_one_32(version, h);
				h = hash_murmur3_one_32(render_pass, h);
				h = hash_murmur3_one_32(wireframe, h);
				h = hash_murmur3_one_32(ubershader, h);
				return hash_fmix32(h);
			}
		};

		void _create_pipeline(PipelineKey p_pipeline_key);
		PipelineHashMapRD<PipelineKey, ShaderData, void (ShaderData::*)(PipelineKey)>
			pipeline_hash_map;

		RID version;

		static const uint32_t VERTEX_INPUT_MASKS_SIZE = SHADER_VERSION_MAX * 2;
		std::atomic<uint64_t> vertex_input_masks[VERTEX_INPUT_MASKS_SIZE] = {};

		Vector<ShaderCompiler::GeneratedCodeTexture> texture_uniforms;

		Vector<uint32_t> ubo_offsets;
		uint32_t ubo_size = 0;

		String code;

		DepthDraw depth_draw;
		DepthTest depth_test;

		int blend_mode = BLEND_MODE_MIX;
		int depth_test_disabledi = 0;
		int depth_test_invertedi = 0;
		int alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF;
		int cull_mode = RSE::CULL_MODE_BACK;

		bool uses_point_size = false;
		bool uses_alpha = false;
		bool uses_blend_alpha = false;
		bool uses_alpha_clip = false;
		bool uses_alpha_antialiasing = false;
		bool uses_depth_prepass_alpha = false;
		bool uses_discard = false;
		bool uses_roughness = false;
		bool uses_normal = false;
		bool uses_tangent = false;
		bool writes_tangent = false;
		bool uses_particle_trails = false;
		bool uses_normal_map = false;
		bool uses_bent_normal_map = false;
		bool wireframe = false;

		bool unshaded = false;
		bool uses_vertex = false;
		bool uses_sss = false;
		bool uses_transmittance = false;
		bool uses_screen_texture = false;
		bool uses_depth_texture = false;
		bool uses_normal_texture = false;
		bool uses_screen_texture_mipmaps = false;
		bool uses_time = false;
		bool uses_vertex_time = false;
		bool uses_fragment_time = false;
		bool writes_modelview_or_projection = false;
		bool uses_world_coordinates = false;

		bool stencil_enabled = false;
		uint32_t stencil_flags = 0;
		StencilCompare stencil_compare = STENCIL_COMPARE_LESS;
		uint32_t stencil_reference = 0;

		uint64_t last_pass = 0;
		uint32_t index = 0;

		_FORCE_INLINE_ bool uses_alpha_pass() const
		{
			bool has_read_screen_alpha =
				uses_screen_texture || uses_depth_texture || uses_normal_texture;
			bool has_base_alpha = (uses_alpha && (!uses_alpha_clip || uses_alpha_antialiasing));
			bool has_blend_alpha = uses_blend_alpha;
			bool has_alpha = has_base_alpha || has_blend_alpha;
			bool no_depth_draw = depth_draw == DEPTH_DRAW_DISABLED;
			bool no_depth_test = depth_test != DEPTH_TEST_ENABLED;
			return has_alpha || has_read_screen_alpha || no_depth_draw || no_depth_test;
		}

		_FORCE_INLINE_ bool uses_depth_in_alpha_pass() const
		{
			bool no_depth_draw = depth_draw == DEPTH_DRAW_DISABLED;
			bool no_depth_test = depth_test != DEPTH_TEST_ENABLED;
			return (uses_depth_prepass_alpha || uses_alpha_antialiasing) &&
				   !(no_depth_draw || no_depth_test);
		}

		_FORCE_INLINE_ bool uses_shared_shadow_material() const
		{
			bool backface_culling = cull_mode == RSE::CULL_MODE_BACK;
			return !uses_particle_trails && !writes_modelview_or_projection && !uses_vertex &&
				   !uses_discard && !uses_depth_prepass_alpha && !uses_alpha_clip &&
				   !uses_alpha_antialiasing && !uses_point_size && !uses_world_coordinates &&
				   !wireframe && !stencil_enabled && backface_culling;
		}

		virtual bool is_animated() const;
		virtual void set_code(const String& p_Code);
		virtual bool casts_shadows() const;
		virtual RenderingServerTypes::ShaderNativeSourceCode get_native_source_code() const;
		virtual Pair<ShaderRD*, RID> get_native_shader_and_version() const;
		RDC::PolygonCullMode get_cull_mode_from_cull_variant(CullVariant p_cull_variant);
		void _clear_vertex_input_mask_cache();
		RID get_shader_variant(ShaderVersion p_shader_version, bool p_ubershader) const;
		uint64_t get_vertex_input_mask(ShaderVersion p_shader_version, bool p_ubershader);
		bool is_valid() const;

		SelfList<ShaderData> shader_list_element;

		ShaderData();
		virtual ~ShaderData() = default;
	};

	static RendererRD::MaterialStorage::ShaderData* _create_shader_func();

	static RendererRD::MaterialStorage::ShaderData* _create_shader_funcs()
	{
		return _create_shader_func();
	}

	using MaterialData = RendererRD::MaterialStorage::TypedMaterialData<ShaderData, true>;

	static RendererRD::MaterialStorage::MaterialData* _create_material_func(ShaderData* p_shader);

	static RendererRD::MaterialStorage::MaterialData* _create_material_funcs(
		RendererRD::MaterialStorage::ShaderData* p_shader)
	{
		return _create_material_func(static_cast<ShaderData*>(p_shader));
	}

	struct Data
	{
		SelfList<ShaderData>::List shader_list;
		ShaderRD shader{SceneForwardMobileShaderRD()};
		ShaderCompiler compiler;
		bool use_fp16 = false;
		bool emulate_point_size = false;

		RID default_shader;
		RID default_material;
		RID overdraw_material_shader;
		RID overdraw_material;
		RID debug_shadow_splits_material_shader;
		RID debug_shadow_splits_material;
		RID default_shader_rd;
		RID default_multiview_shader_rd; // This is lazily initialized, use "get_default_shader_rd"
										 // instead.

		RID default_vec4_xform_buffer;
		RID default_vec4_xform_uniform_set;

		RID shadow_sampler;

		RID default_material_uniform_set;
		ShaderData* default_material_shader_ptr = nullptr;

		RID overdraw_material_uniform_set;
		ShaderData* overdraw_material_shader_ptr = nullptr;

		RID debug_shadow_splits_material_uniform_set;
		ShaderData* debug_shadow_splits_material_shader_ptr = nullptr;

		ShaderSpecialization default_specialization = {};

		uint32_t pipeline_compilations[RSE::PIPELINE_SOURCE_MAX] = {};
	};

	static inline Data* data = nullptr;

	static void initialize(const String& p_defines = String());
	static void finalize();
	static _FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	static void init(const String p_defines);
	static void set_default_specialization(const ShaderSpecialization& p_specialization);
	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);
	static void enable_fp32_shader_group();
	static void enable_fp16_shader_group();
	static void enable_multiview_shader_group();
	static bool is_multiview_shader_group_enabled();
	static RID get_default_shader_rd(bool p_is_multiview = false);

	SceneShaderForwardMobile() = delete;
	SceneShaderForwardMobile(const SceneShaderForwardMobile&) = delete;
	SceneShaderForwardMobile& operator=(const SceneShaderForwardMobile&) = delete;
	~SceneShaderForwardMobile() = delete;
};

} // namespace RendererSceneRenderImplementation

#define RB_SCOPE_MOBILE SNAME("mobile")

namespace RendererSceneRenderImplementation
{

class RenderForwardMobile final
{
	friend SceneShaderForwardMobile;

protected:
	struct GeometryInstanceSurfaceDataCache;

private:

	/* Scene Shader */

	enum
	{
		SCENE_UNIFORM_SET = 0,
		RENDER_PASS_UNIFORM_SET = 1,
		TRANSFORMS_UNIFORM_SET = 2,
		MATERIAL_UNIFORM_SET = 3,
	};

	enum
	{
		MAX_LIGHTMAPS = 8,
		MAX_RDL_CULL = 8, // maximum number of reflection probes, decals or lights we can cull per
						  // geometry instance
		INSTANCE_DATA_BUFFER_MIN_SIZE = 4096
	};

	enum RenderListType
	{
		RENDER_LIST_OPAQUE,	   // used for opaque objects
		RENDER_LIST_ALPHA,	   // used for transparent objects
		RENDER_LIST_SECONDARY, // used for shadows and other objects
		RENDER_LIST_MAX
	};

	/* Render Buffer */

	class RenderBufferDataForwardMobile final : public RefCounted
	{

	public:
		enum FramebufferConfigType
		{
			FB_CONFIG_RENDER_PASS,			// Single pass framebuffer for normal rendering.
			FB_CONFIG_RENDER_AND_POST_PASS, // Two subpasses, one for normal rendering, one for post
											// processing.
			FB_CONFIG_MAX
		};

		RID get_color_fbs(FramebufferConfigType p_config_type, bool p_resolve_depth = false);
		void free_data();
		void configure(RenderSceneBuffersRD* p_render_buffers);

		RID get_motion_vectors_fb();

	private:
		RenderSceneBuffersRD* render_buffers = nullptr;
	};

	static void setup_render_buffer_data(Ref<RenderSceneBuffersRD> p_render_buffers);

	using LTC = ForwardLTC;

	/* Rendering */

	enum PassMode
	{
		PASS_MODE_COLOR,
		// PASS_MODE_COLOR_SPECULAR,
		PASS_MODE_COLOR_TRANSPARENT,
		PASS_MODE_SHADOW,
		PASS_MODE_SHADOW_DP,
		// PASS_MODE_DEPTH,
		// PASS_MODE_DEPTH_NORMAL_ROUGHNESS,
		// PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI,
		PASS_MODE_DEPTH_MATERIAL,
		// PASS_MODE_SDF,
		PASS_MODE_MOTION_VECTORS,
	};

	using RenderElementInfo = uint32_t;

	using RenderListParameters = std::tuple<GeometryInstanceSurfaceDataCache**, RenderElementInfo*, int, bool, PassMode, uint32_t, RID, bool, Vector2, SceneShaderForwardMobile::ShaderSpecialization, float, float, RD::FramebufferFormatID, uint32_t, uint32_t>;
	static inline RenderListParameters make_render_list_params(GeometryInstanceSurfaceDataCache** p_elements,
		RenderElementInfo* p_element_info, int p_element_count, bool p_reverse_cull,
		PassMode p_pass_mode, RID p_render_pass_uniform_set,
		SceneShaderForwardMobile::ShaderSpecialization p_base_specialization,
		bool p_force_wireframe = false, const Vector2& p_uv_offset = Vector2(),
		float p_lod_distance_multiplier = 0.0f, float p_screen_mesh_lod_threshold = 0.0f,
		uint32_t p_view_count = 1, uint32_t p_element_offset = 0)
	{
		return RenderListParameters(p_elements, p_element_info, p_element_count, p_reverse_cull, p_pass_mode, p_view_count, p_render_pass_uniform_set, p_force_wireframe, p_uv_offset, p_base_specialization, p_lod_distance_multiplier, p_screen_mesh_lod_threshold, 0, p_element_offset, 0);
	}

	/* Render shadows */

	static void _render_shadow_pass(RID p_light, RID p_shadow_atlas, int p_pass,
		const PagedArray<RenderGeometryInstance*>& p_instances, float p_lod_distance_multiplier = 0,
		float p_screen_mesh_lod_threshold = 0.0, bool p_open_pass = true, bool p_close_pass = true,
		bool p_clear_region = true, RenderingServerTypes::RenderInfo* p_render_info = nullptr,
		const Transform3D& p_main_cam_transform = Transform3D());
	static void _render_shadow_begin();
	static void _render_shadow_append(RID p_framebuffer,
		const PagedArray<RenderGeometryInstance*>& p_instances, const Projection& p_projection,
		const Transform3D& p_transform, float p_zfar, float p_bias, float p_normal_bias,
		bool p_use_dp, bool p_use_dp_flip, bool p_use_pancake,
		float p_lod_distance_multiplier = 0.0, float p_screen_mesh_lod_threshold = 0.0,
		const Rect2i& p_rect = Rect2i(), bool p_flip_y = false, bool p_clear_region = true,
		bool p_begin = true, bool p_end = true,
		RenderingServerTypes::RenderInfo* p_render_info = nullptr,
		const Transform3D& p_main_cam_transform = Transform3D());
	static void _render_shadow_process();
	static void _render_shadow_end();

	/* Render Scene */

	static RID _setup_render_pass_uniform_set(RenderListType p_render_list,
		const RenderDataRD* p_render_data, bool p_is_multiview, RID p_radiance_texture,
		const RendererRD::Samplers& p_samplers,
		bool p_use_directional_shadow_atlas = false, uint32_t p_pass_offset = 0u);
	static void _pre_opaque_render(RenderDataRD* p_render_data);

	static void _update_render_base_uniform_set();

	static void _fill_instance_data(RenderListType p_render_list, uint32_t p_offset = 0,
		int32_t p_max_elements = -1, bool p_update_buffer = true);
	static void _fill_render_list(RenderListType p_render_list, const RenderDataRD* p_render_data,
		PassMode p_pass_mode, bool p_append = false);

	static void _setup_environment(const RenderDataRD* p_render_data, bool p_no_fog,
		const Size2i& p_screen_size, const Size2& p_viewport_size, const Color& p_default_bg_color,
		bool p_opaque_render_buffers = false, bool p_pancake_shadows = false);
	static void _setup_lightmaps(const RenderDataRD* p_render_data, const PagedArray<RID>& p_lightmaps,
		const Transform3D& p_cam_transform);

	/* Light map */

	using LightmapData = ForwardLightmapData;
	using LightmapCaptureData = ForwardLightmapCaptureData;

	/* Scene state */

	struct SceneState
	{
		MultiUmaBuffer<1u> uniform_buffers = MultiUmaBuffer<1u>("SceneState::uniform_buffers");

		using PushConstantUbershader = PushConstantUbershaderT<SceneShaderForwardMobile>;

		struct PushConstant
		{
			uint32_t uv_offset;
			uint32_t base_index;
			uint32_t multimesh_motion_vectors_current_offset;
			uint32_t multimesh_motion_vectors_previous_offset;
			PushConstantUbershader ubershader;
		};

		struct InstanceData
		{
			float transform[12];
			float compressed_aabb_position[4];
			float compressed_aabb_size[4];
			float uv_scale[4];
			uint32_t flags;
			uint32_t instance_uniforms_ofs; // Base offset in global buffer for instance variables.
			uint32_t gi_offset; // GI information when using lightmapping (VCT or lightmap index).
			uint32_t layer_mask;
			float prev_transform[12];
			float lightmap_uv_scale[4];	   // Doubles as uv_offset when needed.
			uint32_t reflection_probes[2]; // Packed reflection probes.
			uint32_t omni_lights[2];	   // Packed omni lights.
			uint32_t spot_lights[2];	   // Packed spot lights.
			uint32_t area_lights[2];	   // Packed area lights.
			uint32_t decals[2];			   // Packed spot lights.
			uint32_t padding[2];
#ifdef REAL_T_IS_DOUBLE
			float model_precision[4];
			float prev_model_precision[4];
#endif

			// These setters allow us to copy the data over with operation when using floats.
			inline void set_lightmap_uv_scale(const Rect2& p_rect)
			{
#ifdef REAL_T_IS_DOUBLE
				lightmap_uv_scale[0] = p_rect.position.x;
				lightmap_uv_scale[1] = p_rect.position.y;
				lightmap_uv_scale[2] = p_rect.size.x;
				lightmap_uv_scale[3] = p_rect.size.y;
#else
				Rect2* rect = reinterpret_cast<Rect2*>(lightmap_uv_scale);
				*rect = p_rect;
#endif
			}

			inline void set_compressed_aabb(const AABB& p_aabb)
			{
#ifdef REAL_T_IS_DOUBLE
				compressed_aabb_position[0] = p_aabb.position.x;
				compressed_aabb_position[1] = p_aabb.position.y;
				compressed_aabb_position[2] = p_aabb.position.z;

				compressed_aabb_size[0] = p_aabb.size.x;
				compressed_aabb_size[1] = p_aabb.size.y;
				compressed_aabb_size[2] = p_aabb.size.z;
#else
				Vector3* compressed_aabb_position_vec3 =
					reinterpret_cast<Vector3*>(compressed_aabb_position);
				Vector3* compressed_aabb_size_vec3 =
					reinterpret_cast<Vector3*>(compressed_aabb_size);
				*compressed_aabb_position_vec3 = p_aabb.position;
				*compressed_aabb_size_vec3 = p_aabb.size;
#endif
			}

			inline void set_uv_scale(const Vector4& p_uv_scale)
			{
#ifdef REAL_T_IS_DOUBLE
				uv_scale[0] = p_uv_scale.x;
				uv_scale[1] = p_uv_scale.y;
				uv_scale[2] = p_uv_scale.z;
				uv_scale[3] = p_uv_scale.w;
#else
				Vector4* uv_scale_vec4 = reinterpret_cast<Vector4*>(uv_scale);
				*uv_scale_vec4 = p_uv_scale;
#endif
			}
		};

		static_assert(std::is_trivially_destructible_v<InstanceData>);
		static_assert(std::is_trivially_constructible_v<InstanceData>);

		MultiUmaBuffer<1u> instance_buffer[RENDER_LIST_MAX] = {
			MultiUmaBuffer<1u>("RENDER_LIST_OPAQUE"), MultiUmaBuffer<1u>("RENDER_LIST_ALPHA"),
			MultiUmaBuffer<1u>("RENDER_LIST_SECONDARY")};
		InstanceData* curr_gpu_ptr[RENDER_LIST_MAX] = {};

		// !BAS! We need to change lightmaps, we're not going to do this with a buffer but pushing
		// the used lightmap in
		LightmapData lightmaps[MAX_LIGHTMAPS];
		RID lightmap_ids[MAX_LIGHTMAPS];
		bool lightmap_has_sh[MAX_LIGHTMAPS];
		uint32_t lightmaps_used = 0;
		uint32_t max_lightmaps;
		RID lightmap_buffer;

		LightmapCaptureData* lightmap_captures = nullptr;
		uint32_t max_lightmap_captures;
		RID lightmap_capture_buffer;

		bool used_screen_texture = false;
		bool used_depth_texture = false;
		bool used_lightmap = false;
		bool used_opaque_stencil = false;

		using ShadowPass = SceneShadowPassT<PassMode>;

		LocalVector<ShadowPass> shadow_passes;

		void grow_instance_buffer(
			RenderListType p_render_list, uint32_t p_req_element_count, bool p_append);
	};

	/* Render List */



	static_assert(std::is_trivially_destructible_v<RenderElementInfo>);
	using RenderList = SceneRenderList<GeometryInstanceSurfaceDataCache, RenderElementInfo>;
	static_assert(std::is_trivially_constructible_v<RenderElementInfo>);

	static void _render_list(RenderingDevice::DrawListID p_draw_list,
		RenderingDevice::FramebufferFormatID p_framebuffer_Format, RenderListParameters* p_params,
		uint32_t p_from_element, uint32_t p_to_element);
	static void _render_list_with_draw_list(RenderListParameters* p_params, RID p_framebuffer,
		uint32_t p_clear_colors = RD::DRAW_DEFAULT_ALL,
		const Vector<Color>& p_clear_color_values = Vector<Color>(),
		float p_clear_depth_value = 0.0, uint32_t p_clear_stencil_value = 0,
		const Rect2& p_region = Rect2());

protected:
	/* setup */
	static void _update_shader_quality_settings();

	static RDC::DataFormat _render_buffers_get_preferred_color_format();
	static bool _render_buffers_can_be_storage();

	static RID _render_buffers_get_normal_texture(Ref<RenderSceneBuffersRD> p_render_buffers);
	static RID _render_buffers_get_velocity_texture(Ref<RenderSceneBuffersRD> p_render_buffers);

	static void environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to)
	{
	}

	static void environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to)
	{
	}

	static void environment_set_ssr_half_size(bool p_half_size) {}

	static void environment_set_ssr_roughness_quality(
		RSE::EnvironmentSSRRoughnessQuality p_quality)
	{
	}

	static void sub_surface_scattering_set_quality(
		RSE::SubSurfaceScatteringQuality p_quality)
	{
	}

	static void sub_surface_scattering_set_scale(float p_scale, float p_depth_scale) {}

	/* Geometry instance */

	class GeometryInstanceForwardMobile;

	// When changing any of these enums, remember to change the corresponding enums in the shader
	// files as well.
	enum
	{
		INSTANCE_DATA_FLAG_MULTIMESH_INDIRECT = 1 << 2,
		INSTANCE_DATA_FLAGS_DYNAMIC = 1 << 3,
		INSTANCE_DATA_FLAGS_NON_UNIFORM_SCALE = 1 << 4,
		INSTANCE_DATA_FLAG_USE_GI_BUFFERS = 1 << 5,
		INSTANCE_DATA_FLAG_USE_SDFGI = 1 << 6,
		INSTANCE_DATA_FLAG_USE_LIGHTMAP_CAPTURE = 1 << 7,
		INSTANCE_DATA_FLAG_USE_LIGHTMAP = 1 << 8,
		INSTANCE_DATA_FLAG_USE_SH_LIGHTMAP = 1 << 9,
		INSTANCE_DATA_FLAG_USE_VOXEL_GI = 1 << 10,
		INSTANCE_DATA_FLAG_PARTICLES = 1 << 11,
		INSTANCE_DATA_FLAG_MULTIMESH = 1 << 12,
		INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D = 1 << 13,
		INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR = 1 << 14,
		INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA = 1 << 15,
		INSTANCE_DATA_FLAGS_PARTICLE_TRAIL_SHIFT = 16,
		INSTANCE_DATA_FLAGS_PARTICLE_TRAIL_MASK = 0xFF,
	};

	using GeometryInstanceLightmapSH = RendererSceneRenderImplementation::RendererGeometryInstanceLightmapSH;

	// Cached data for drawing surfaces
	struct GeometryInstanceSurfaceDataCache
	{
		enum
		{
			FLAG_PASS_DEPTH = 1,
			FLAG_PASS_OPAQUE = 2,
			FLAG_PASS_ALPHA = 4,
			FLAG_PASS_SHADOW = 8,
			FLAG_USES_SHARED_SHADOW_MATERIAL = 128,
			FLAG_USES_SUBSURFACE_SCATTERING = 2048,
			FLAG_USES_SCREEN_TEXTURE = 4096,
			FLAG_USES_DEPTH_TEXTURE = 8192,
			FLAG_USES_NORMAL_TEXTURE = 16384,
			FLAG_USES_DOUBLE_SIDED_SHADOWS = 32768,
			FLAG_USES_PARTICLE_TRAILS = 65536,
			FLAG_USES_STENCIL = 131072,
		};

		uint64_t sort_keys[2];
		static _FORCE_INLINE_ void _sk_set(uint64_t& r_k, uint32_t p_shift, uint64_t p_mask, uint64_t p_v)
		{
			r_k = (r_k & ~(p_mask << p_shift)) | ((p_v & p_mask) << p_shift);
		}
		_FORCE_INLINE_ uint32_t sort_priority() const { return uint32_t(sort_keys[1] >> 56); }
		_FORCE_INLINE_ void set_sort_lod_index(uint64_t v) { _sk_set(sort_keys[0], 0, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_uses_lightmap(uint64_t v) { _sk_set(sort_keys[0], 8, 1ULL, v); }
		_FORCE_INLINE_ void set_sort_depth_layer(uint64_t v) { _sk_set(sort_keys[0], 12, 0xFULL, v); }
		_FORCE_INLINE_ void set_sort_surface_index(uint64_t v) { _sk_set(sort_keys[0], 16, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_geometry_id(uint64_t v) { _sk_set(sort_keys[0], 24, 0xFFFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_material_id_hi(uint64_t v) { _sk_set(sort_keys[0], 56, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_material_id_lo(uint64_t v) { _sk_set(sort_keys[1], 0, 0xFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_shader_id(uint64_t v) { _sk_set(sort_keys[1], 24, 0xFFFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_priority(uint64_t v) { _sk_set(sort_keys[1], 56, 0xFFULL, v); }

		RSE::PrimitiveType primitive = RSE::PRIMITIVE_MAX;
		uint32_t flags = 0;
		uint32_t surface_index = 0;

		void* surface = nullptr;
		RID material_uniform_set;
		SceneShaderForwardMobile::ShaderData* shader = nullptr;
		SceneShaderForwardMobile::MaterialData* material = nullptr;

		void* surface_shadow = nullptr;
		RID material_uniform_set_shadow;
		SceneShaderForwardMobile::ShaderData* shader_shadow = nullptr;

		GeometryInstanceSurfaceDataCache* next = nullptr;
		GeometryInstanceForwardMobile* owner = nullptr;

		SelfList<GeometryInstanceSurfaceDataCache> compilation_dirty_element;
		SelfList<GeometryInstanceSurfaceDataCache> compilation_all_element;

		GeometryInstanceSurfaceDataCache()
			: compilation_dirty_element(this), compilation_all_element(this)
		{
		}
	};

	class GeometryInstanceForwardMobile : public RenderGeometryInstance
	{
	public:
		// used during rendering
		RID transforms_uniform_set;
		bool use_projector = false;
		bool use_soft_shadow = false;
		bool store_transform_cache =
			true; // If true we copy our transform into our per-draw buffer, if false we use our
				  // transforms UBO and clear our per-draw transform.
		uint32_t instance_count = 0;
		uint32_t trail_steps = 1;

		uint64_t prev_transform_change_frame = UINT_MAX;
		bool prev_transform_dirty = true;
		Transform3D prev_transform;

		// lightmap
		uint32_t gi_offset_cache = 0; // !BAS! Should rename this to lightmap_offset_cache, in
									  // forward clustered this was shared between gi and lightmap
		RID lightmap_instance;
		Rect2 lightmap_uv_scale;
		uint32_t lightmap_slice_index;
		GeometryInstanceLightmapSH* lightmap_sh = nullptr;

		// culled light info
		uint32_t reflection_probe_count = 0;
		RendererRD::ForwardID reflection_probes[MAX_RDL_CULL];
		uint32_t omni_light_count = 0;
		RendererRD::ForwardID omni_lights[MAX_RDL_CULL];
		uint32_t spot_light_count = 0;
		RendererRD::ForwardID spot_lights[MAX_RDL_CULL];
		uint32_t area_light_count = 0;
		RendererRD::ForwardID area_lights[MAX_RDL_CULL];
		uint32_t decals_count = 0;
		RendererRD::ForwardID decals[MAX_RDL_CULL];

		GeometryInstanceSurfaceDataCache* surface_caches = nullptr;

		// do we use this?
		SelfList<GeometryInstanceForwardMobile> dirty_list_element;

		GeometryInstanceForwardMobile() : dirty_list_element(this) {}

		virtual void _mark_dirty() override;

		virtual void set_transform(const Transform3D& p_transform, const AABB& p_aabb,
			const AABB& p_transformed_aabb) override;
		virtual void set_use_lightmap(RID p_lightmap_instance, const Rect2& p_lightmap_uv_scale,
			int p_lightmap_slice_index) override;
		virtual void set_lightmap_capture(const Color* p_sh9) override;

		virtual void clear_light_instances() override;
		virtual void pair_light_instance(
			const RID p_light_instance, RSE::LightType light_type, uint32_t placement_idx) override;
		virtual void pair_reflection_probe_instances(const RID* p_reflection_probe_instances,
			uint32_t p_reflection_probe_instance_count) override;
		virtual void pair_decal_instances(
			const RID* p_decal_instances, uint32_t p_decal_instance_count) override;

		virtual void set_softshadow_projector_pairing(bool p_softshadow, bool p_projector) override;
	};

	static uint32_t get_max_lights_total();
	static uint32_t get_max_lights_per_mesh();

	/* Rendering */

	static void _render_scene(RenderDataRD* p_render_data, const Color& p_default_bg_color);

	static void _render_material(const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, bool p_cam_orthogonal,
		const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
		const Rect2i& p_region, float p_exposure_normalization);
	static void _render_uv2(const PagedArray<RenderGeometryInstance*>& p_instances,
		RID p_framebuffer, const Rect2i& p_region);
	static void _render_sdfgi(Ref<RenderSceneBuffersRD> p_render_buffers, const Vector3i& p_from,
		const Vector3i& p_size, const AABB& p_bounds,
		const PagedArray<RenderGeometryInstance*>& p_instances, const RID& p_albedo_texture,
		const RID& p_emission_texture, const RID& p_emission_aniso_texture,
		const RID& p_geom_facing_texture, float p_exposure_normalization);
	static void _render_particle_collider_heightfield(RID p_fb, const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, const PagedArray<RenderGeometryInstance*>& p_instances);

	/* Forward ID */



	static void fill_push_constant_instance_indices(
		SceneState::InstanceData* p_instance_data, const GeometryInstanceForwardMobile* p_instance);

public:

	static RID reflection_probe_create_framebuffer(RID p_color, RID p_depth);

	/* SDFGI UPDATE */

	static void sdfgi_update(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_environment,
		const Vector3& p_world_position)
	{
	}

	static int sdfgi_get_pending_region_count(
		const Ref<RenderSceneBuffers>& p_render_buffers)
	{
		return 0;
	}

	static AABB sdfgi_get_pending_region_bounds(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region)
	{
		return AABB();
	}

	static uint32_t sdfgi_get_pending_region_cascade(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region)
	{
		return 0;
	}

	/* GEOMETRY INSTANCE */

	static void _geometry_instance_dependency_changed(
		Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker);
	static void _geometry_instance_dependency_deleted(
		const RID& p_dependency, DependencyTracker* p_tracker);

	using SurfacePipelineData = SurfacePipelineDataT<SceneShaderForwardMobile::ShaderData>;

	using GlobalPipelineData = uint32_t;
	enum GlobalPipelineBits : uint32_t
	{
		GPD_TEXTURE_SAMPLES_MASK = 0x7u,
		GPD_TARGET_SAMPLES_SHIFT = 3u,
		GPD_TARGET_SAMPLES_MASK = 0x7u << 3u,
		GPD_USE_REFLECTION_PROBES = 1u << 6,
		GPD_USE_LIGHTMAPS = 1u << 7,
		GPD_USE_MULTIVIEW = 1u << 8,
		GPD_USE_16_BIT_SHADOWS = 1u << 9,
		GPD_USE_32_BIT_SHADOWS = 1u << 10,
		GPD_USE_SHADOW_CUBEMAPS = 1u << 11,
		GPD_USE_SHADOW_DUAL_PARABOLOID = 1u << 12,
		GPD_USE_VRS = 1u << 13,
		GPD_USE_SUBPASS_POST_PASS = 1u << 14,
		GPD_USE_SEPARATE_POST_PASS = 1u << 15,
		GPD_USE_HDR_RENDER_TARGET = 1u << 16,
		GPD_USE_LDR_RENDER_TARGET = 1u << 17,
	};
	static inline void _gpd_set(GlobalPipelineData& r_gpd, uint32_t p_bit, bool p_val)
	{
		r_gpd = p_val ? (r_gpd | p_bit) : (r_gpd & ~p_bit);
	}

	typedef Pair<SceneShaderForwardMobile::ShaderData*,
		SceneShaderForwardMobile::ShaderData::PipelineKey>
		ShaderPipelinePair;

	static void _update_global_pipeline_data_requirements_from_project();
	static void _update_global_pipeline_data_requirements_from_light_storage();
	static void _geometry_instance_add_surface_with_material(GeometryInstanceForwardMobile* ginstance,
		uint32_t p_surface, SceneShaderForwardMobile::MaterialData* p_material,
		uint32_t p_material_id, uint32_t p_shader_id, RID p_mesh);
	static void _geometry_instance_add_surface_with_material_chain(
		GeometryInstanceForwardMobile* ginstance, uint32_t p_surface,
		SceneShaderForwardMobile::MaterialData* p_material, RID p_mat_src, RID p_mesh);
	static void _geometry_instance_add_surface(
		GeometryInstanceForwardMobile* ginstance, uint32_t p_surface, RID p_material, RID p_mesh);
	static void _geometry_instance_update(RenderGeometryInstance* p_geometry_instance);
	static void _mesh_compile_pipeline_for_surface(SceneShaderForwardMobile::ShaderData* p_shader,
		void* p_mesh_surface, bool p_instanced_surface, RSE::PipelineSource p_source,
		SceneShaderForwardMobile::ShaderData::PipelineKey& r_pipeline_key,
		Vector<ShaderPipelinePair>* r_pipeline_pairs = nullptr);
	static void _mesh_compile_pipelines_for_surface(const SurfacePipelineData& p_surface,
		const GlobalPipelineData& p_global, RSE::PipelineSource p_source,
		Vector<ShaderPipelinePair>* r_pipeline_pairs = nullptr);
	static void _mesh_generate_all_pipelines_for_surface_cache(
		GeometryInstanceSurfaceDataCache* p_surface_cache, const GlobalPipelineData& p_global);
	static void _update_dirty_geometry_instances();
	static void _update_dirty_geometry_pipelines();

	// Global data about the scene that can be used to pre-allocate resources without relying on
	// culling.

	struct Data
	{
		bool disable_ubershaders = false;
		LTC ltc;
		uint64_t lightmap_texture_array_version = 0xFFFFFFFF;
		RID render_base_uniform_set;
		SceneState scene_state;
		RenderList render_list[RENDER_LIST_MAX];

		SelfList<GeometryInstanceForwardMobile>::List geometry_instance_dirty_list;
		SelfList<GeometryInstanceSurfaceDataCache>::List geometry_surface_compilation_dirty_list;
		SelfList<GeometryInstanceSurfaceDataCache>::List geometry_surface_compilation_all_list;

		PagedAllocator<GeometryInstanceForwardMobile> geometry_instance_alloc;
		PagedAllocator<GeometryInstanceSurfaceDataCache> geometry_instance_surface_alloc;
		PagedAllocator<GeometryInstanceLightmapSH> geometry_instance_lightmap_sh;

		GlobalPipelineData global_pipeline_data_compiled = {};
		GlobalPipelineData global_pipeline_data_required = {};
		bool global_surface_screen_texture_used = false;
		bool global_surface_normal_texture_used = false;
		bool global_surface_depth_texture_used = false;
		bool global_surface_sss_used = false;
	};

	static inline Data* data = nullptr;

	static void initialize();
	static void finalize();
	static _FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	static RenderGeometryInstance* geometry_instance_create(RID p_base);
	static void geometry_instance_free(RenderGeometryInstance* p_geometry_instance);

	static uint32_t geometry_instance_get_pair_mask();

	/* PIPELINES */

	static void mesh_generate_pipelines(RID p_mesh, bool p_background_compilation);
	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);

	/* SHADER LIBRARY */

	static void enable_features(uint32_t p_feature_bits);
	static String get_name();

	static bool free(RID p_rid);

	static void update();

	static void base_uniforms_changed();

	static bool is_dynamic_gi_supported();
	static bool is_volumetric_supported();
	static uint32_t get_max_elements();

	RenderForwardMobile() = delete;
	RenderForwardMobile(const RenderForwardMobile&) = delete;
	RenderForwardMobile& operator=(const RenderForwardMobile&) = delete;
	~RenderForwardMobile() = delete;
};
} // namespace RendererSceneRenderImplementation

#include "main/splash.gen.h"

typedef uint64_t PolygonID;

namespace RendererRD
{

using LightUniform = RendererCanvasLightUniform;

using ShaderSpecialization = uint32_t;

enum ShaderVariant
{
	SHADER_VARIANT_QUAD,
	SHADER_VARIANT_NINEPATCH,
	SHADER_VARIANT_PRIMITIVE,
	SHADER_VARIANT_PRIMITIVE_POINTS,
	SHADER_VARIANT_ATTRIBUTES,
	SHADER_VARIANT_ATTRIBUTES_POINTS,
	SHADER_VARIANT_MAX
};

struct PipelineKey
{
	ShaderVariant variant = SHADER_VARIANT_MAX;
	RD::FramebufferFormatID framebuffer_format_id = RD::INVALID_FORMAT_ID;
	RD::VertexFormatID vertex_format_id = RDC::INVALID_ID;
	RDC::RenderPrimitive render_primitive = RDC::RENDER_PRIMITIVE_MAX;
	ShaderSpecialization shader_specialization = {};
	uint32_t lcd_blend = 0;
	uint32_t ubershader = 0;

	uint32_t hash() const
	{
		uint32_t h = hash_murmur3_one_32(variant);
		h = hash_murmur3_one_32(framebuffer_format_id, h);
		h = hash_murmur3_one_64((uint64_t)vertex_format_id, h);
		h = hash_murmur3_one_32(render_primitive, h);
		h = hash_murmur3_one_32(shader_specialization, h);
		h = hash_murmur3_one_32(lcd_blend, h);
		h = hash_murmur3_one_32(ubershader, h);
		return hash_fmix32(h);
	}
};

struct CanvasShaderData : public RendererRD::MaterialStorage::ShaderData
{
	Vector<ShaderCompiler::GeneratedCodeTexture> texture_uniforms;
	int blend_mode = 0;

	Vector<uint32_t> ubo_offsets;
	uint32_t ubo_size = 0;

	String code;
	RID version;
	PipelineHashMapRD<PipelineKey, CanvasShaderData, void (CanvasShaderData::*)(PipelineKey)>
		pipeline_hash_map;

	static inline const uint32_t VERTEX_INPUT_MASKS_SIZE = SHADER_VARIANT_MAX * 2;
	std::atomic<uint64_t> vertex_input_masks[VERTEX_INPUT_MASKS_SIZE] = {};

	bool uses_screen_texture = false;
	bool uses_screen_texture_mipmaps = false;
	bool uses_sdf = false;
	bool uses_time = false;

	void _clear_vertex_input_mask_cache();
	void _create_pipeline(PipelineKey p_pipeline_key);
	virtual bool is_animated() const;
	virtual void set_code(const String& p_Code);
	virtual bool casts_shadows() const;
	virtual RenderingServerTypes::ShaderNativeSourceCode get_native_source_code() const;
	virtual Pair<ShaderRD*, RID> get_native_shader_and_version() const;
	RID get_shader(ShaderVariant p_shader_variant, bool p_ubershader) const;
	uint64_t get_vertex_input_mask(ShaderVariant p_shader_variant, bool p_ubershader);
	bool is_valid() const;

	CanvasShaderData();
	virtual ~CanvasShaderData();
};

using CanvasMaterialData = RendererRD::MaterialStorage::TypedMaterialData<CanvasShaderData>;

struct TextureState
{
	static inline const uint32_t FILTER_SHIFT = 0;
	static inline const uint32_t FILTER_BITS = 3;
	static inline const uint32_t FILTER_MASK = (1 << FILTER_BITS) - 1;
	static inline const uint32_t REPEAT_SHIFT = FILTER_BITS;
	static inline const uint32_t REPEAT_BITS = 2;
	static inline const uint32_t REPEAT_MASK = (1 << REPEAT_BITS) - 1;
	static inline const uint32_t TEXTURE_IS_DATA_SHIFT = REPEAT_SHIFT + REPEAT_BITS;
	static inline const uint32_t TEXTURE_IS_DATA_BITS = 1;
	static inline const uint32_t TEXTURE_IS_DATA_MASK = (1 << TEXTURE_IS_DATA_BITS) - 1;
	static inline const uint32_t LINEAR_COLORS_SHIFT = TEXTURE_IS_DATA_SHIFT + TEXTURE_IS_DATA_BITS;
	static inline const uint32_t LINEAR_COLORS_BITS = 1;
	static inline const uint32_t LINEAR_COLORS_MASK = (1 << LINEAR_COLORS_BITS) - 1;

	RID texture;
	uint32_t other = 0;

	TextureState() {}

	TextureState(RID p_texture, RSE::CanvasItemTextureFilter p_base_filter,
		RSE::CanvasItemTextureRepeat p_base_repeat, bool p_texture_is_data,
		bool p_use_linear_colors)
	{
		texture = p_texture;
		other = (((uint32_t)p_base_filter & FILTER_MASK) << FILTER_SHIFT) |
				(((uint32_t)p_base_repeat & REPEAT_MASK) << REPEAT_SHIFT) |
				(((uint32_t)p_texture_is_data & TEXTURE_IS_DATA_MASK) << TEXTURE_IS_DATA_SHIFT) |
				(((uint32_t)p_use_linear_colors & LINEAR_COLORS_MASK) << LINEAR_COLORS_SHIFT);
	}

	_ALWAYS_INLINE_ RSE::CanvasItemTextureFilter texture_filter() const
	{
		return (RSE::CanvasItemTextureFilter)((other >> FILTER_SHIFT) & FILTER_MASK);
	}

	_ALWAYS_INLINE_ RSE::CanvasItemTextureRepeat texture_repeat() const
	{
		return (RSE::CanvasItemTextureRepeat)((other >> REPEAT_SHIFT) & REPEAT_MASK);
	}

	_ALWAYS_INLINE_ bool linear_colors() const
	{
		return (other >> LINEAR_COLORS_SHIFT) & LINEAR_COLORS_MASK;
	}

	_ALWAYS_INLINE_ bool texture_is_data() const
	{
		return (other >> TEXTURE_IS_DATA_SHIFT) & TEXTURE_IS_DATA_MASK;
	}

	_ALWAYS_INLINE_ bool operator==(const TextureState& p_val) const
	{
		return (texture == p_val.texture) && (other == p_val.other);
	}

	_ALWAYS_INLINE_ bool operator!=(const TextureState& p_val) const
	{
		return (texture != p_val.texture) || (other != p_val.other);
	}

	_ALWAYS_INLINE_ bool is_valid() const { return texture.is_valid(); }

	_ALWAYS_INLINE_ bool is_null() const { return texture.is_null(); }

	uint32_t hash() const
	{
		uint32_t hash = hash_murmur3_one_64(texture.get_id());
		return hash_murmur3_one_32(other, hash);
	}
};

using TextureInfo = std::tuple<TextureState, RID, RID, RID, RID, Vector2, uint32_t, uint32_t>;

struct InstanceData
{
	float world[6];
	float ninepatch_pixel_size[2];

	union
	{
		// rect
		struct
		{
			float modulation[4];
			float ninepatch_margins[4];
			float dst_rect[4];
			float src_rect[4];
			float pad[2];
		};

		// primitive
		struct
		{
			float points[6];	// vec2 points[3]
			float uvs[6];		// vec2 points[3]
			uint32_t colors[6]; // colors encoded as half
		};
	};

	uint32_t flags;
	uint32_t instance_uniforms_ofs;
	uint32_t lights[4];
};

using PolygonBuffers = std::tuple<RD::VertexFormatID, RID, RID, RID, RID, uint32_t>;

struct PushConstant
{
	ShaderSpecialization shader_specialization;
	uint32_t specular_shininess;
	uint32_t batch_flags;
	uint32_t pad0;

	float msdf[2];
	float color_texture_pixel_size[2];
};

struct PushConstantAttributes
{
	PushConstant base;

	float world[6];
	uint32_t flags;
	uint32_t instance_uniforms_ofs;
	float modulation[4];
	uint32_t lights[4];

	operator PushConstant&() { return base; }
};

struct Batch
{
	/// First instance index into the instance buffer for this batch.
	uint32_t start = 0;
	/// Number of instances in this batch.
	uint32_t instance_count = 0;
	/// Resource ID of the instance buffer for this batch.
	RID instance_buffer; // UMA
	/// Push-constant payload for non-VAO draws.
	InstanceData push_data = {};

	TextureInfo* tex_info;

	Color modulate = Color(1.0, 1.0, 1.0, 1.0);
	float msdf_pix_range = 0.0;
	float msdf_outline = 0.0;

	RCR::Item* clip = nullptr;

	RID material;
	CanvasMaterialData* material_data = nullptr;

	const RCR::Item::Command* command = nullptr;
	RCR::Item::Command::Type command_type =
		RCR::Item::Command::TYPE_ANIMATION_SLICE; // Can default to any type that doesn't form a
												  // batch.
	ShaderVariant shader_variant = SHADER_VARIANT_QUAD;
	RDC::RenderPrimitive render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
	bool use_lighting = false;
	bool use_msdf = false;
	bool use_lcd = false;
	bool has_blend = false;

	// batch-specific data
	union
	{
		// TYPE_PRIMITIVE
		uint32_t primitive_points = 0;
		// TYPE_PARTICLES
		uint32_t mesh_instance_count;
	};

	uint32_t flags = 0;

	_FORCE_INLINE_ PushConstant push_constant() const
	{
		PushConstant pc;
		pc.specular_shininess = std::get<6>(*tex_info);
		pc.batch_flags = std::get<7>(*tex_info) | flags;
		pc.pad0 = 0;

		pc.msdf[0] = msdf_pix_range;
		pc.msdf[1] = msdf_outline;
		pc.color_texture_pixel_size[0] = std::get<5>(*tex_info).x;
		pc.color_texture_pixel_size[1] = std::get<5>(*tex_info).y;
		return pc;
	}

	_FORCE_INLINE_ PushConstantAttributes push_constant_attributes() const
	{
		PushConstantAttributes pc;
		pc.base = push_constant();
		memcpy(pc.world, push_data.world, sizeof(pc.world));
		memcpy(pc.modulation, push_data.modulation, sizeof(pc.modulation));
		memcpy(pc.lights, push_data.lights, sizeof(pc.lights));
		pc.flags = push_data.flags;
		pc.instance_uniforms_ofs = push_data.instance_uniforms_ofs;
		return pc;
	}
};

static inline struct State
{
	// state buffer
	struct Buffer
	{
		float canvas_transform[16];
		float screen_transform[16];
		float canvas_normal_transform[16];
		float canvas_modulate[4];

		float screen_pixel_size[2];
		float time;
		uint32_t use_pixel_snap;

		float sdf_to_tex[4];
		float sdf_to_screen[2];
		float screen_to_sdf[2];

		uint32_t directional_light_count;
		float tex_to_sdf;
		float shadow_pixel_size;
		uint32_t flags;
	};

	LocalVector<Batch> canvas_instance_batches;
	uint32_t current_batch_index = 0;

	static_assert(std::is_trivially_destructible_v<InstanceData>);
	static_assert(std::is_trivially_constructible_v<InstanceData>);

	MultiUmaBuffer<1u> instance_buffers = MultiUmaBuffer<1u>("CANVAS_INSTANCE_DATA");
	/// A pointer to the current instance buffer retrieved from <c>instance_buffers</c>.
	InstanceData* instance_data = nullptr;
	/// The index of the next instance to be added to <c>instance_data</c>.
	uint32_t instance_data_index = 0;
	/// Save the previous instance data to allow us to append .
	InstanceData* prev_instance_data = nullptr;
	uint32_t prev_instance_data_index = 0;

	InstanceData intermediary_instance_data;

	uint32_t max_instances_per_buffer = 16384;
	uint32_t max_instance_buffer_size = 16384 * sizeof(InstanceData);

	Vector<RD::Uniform> batch_texture_uniforms;
	RID current_batch_uniform_set;

	LightUniform* light_uniforms = nullptr;

	RID lights_storage_buffer;
	RID canvas_state_buffer;
	RID shadow_sampler;
	RID shadow_texture;
	RID shadow_depth_texture;
	RID shadow_fb;
	int shadow_texture_size = 2048;

	RID shadow_occluder_buffer;
	uint32_t shadow_occluder_buffer_size;
	RID shadow_ocluder_uniform_set;

	RID default_transforms_uniform_set;

	double time;

} state;

static inline Pair<HashMap<PolygonID, RendererRD::PolygonBuffers>, PolygonID> polygon_buffers;

static inline CanvasShaderData* shader_default_version_data = nullptr;
static inline ShaderRD shader_canvas_shader{CanvasShaderRD()};
static inline RID shader_default_version_rd_shader;
static inline RID shader_quad_index_buffer;
static inline RID shader_quad_index_array;
static inline RD::VertexFormatID shader_quad_vertex_format_id;
static inline RD::VertexFormatID shader_primitive_vertex_format_id;
static inline ShaderCompiler shader_compiler;
static inline uint32_t shader_pipeline_compilations[RSE::PIPELINE_SOURCE_MAX] = {};
static inline Mutex shader_mutex;

};

using RendererCanvasLight = std::tuple<RID, bool, float, float, Transform2D>;

class RendererCanvasRenderRD : public RendererCanvasRender
{
	enum
	{
		BASE_UNIFORM_SET = 0,
		MATERIAL_UNIFORM_SET = 1,
		TRANSFORMS_UNIFORM_SET = 2,
		BATCH_UNIFORM_SET = 3,
	};

	static inline const int SAMPLERS_BINDING_FIRST_INDEX = 10;
	// The size of the ring buffer to store GPU buffers. Triple-buffering the max expected frames in
	// flight.
	static inline const uint32_t BATCH_DATA_BUFFER_COUNT = 3;

	enum
	{
		INSTANCE_FLAGS_LIGHT_COUNT_SHIFT = 0, // 4 bits for light count.

		INSTANCE_FLAGS_CLIP_RECT_UV = (1 << 4),
		INSTANCE_FLAGS_TRANSPOSE_RECT = (1 << 5),

		INSTANCE_FLAGS_NINEPACH_DRAW_CENTER = (1 << 8),
		INSTANCE_FLAGS_NINEPATCH_H_MODE_SHIFT = 9,
		INSTANCE_FLAGS_NINEPATCH_V_MODE_SHIFT = 11,

		INSTANCE_FLAGS_SHADOW_MASKED_SHIFT = 13, // 16 bits.
	};

	enum
	{
		BATCH_FLAGS_INSTANCING_MASK = 0x7F,
		BATCH_FLAGS_INSTANCING_HAS_COLORS = (1 << 7),
		BATCH_FLAGS_INSTANCING_HAS_CUSTOM_DATA = (1 << 8),

		BATCH_FLAGS_DEFAULT_NORMAL_MAP_USED = (1 << 9),
		BATCH_FLAGS_DEFAULT_SPECULAR_MAP_USED = (1 << 10),
	};

	enum
	{
		CANVAS_FLAGS_CONVERT_ATTRIBUTES_TO_LINEAR = (1 << 0),
	};

	enum
	{
		LIGHT_FLAGS_TEXTURE_MASK = 0xFFFF,
		LIGHT_FLAGS_BLEND_SHIFT = 16,
		LIGHT_FLAGS_BLEND_MASK = (3 << 16),
		LIGHT_FLAGS_BLEND_MODE_ADD = (0 << 16),
		LIGHT_FLAGS_BLEND_MODE_SUB = (1 << 16),
		LIGHT_FLAGS_BLEND_MODE_MIX = (2 << 16),
		LIGHT_FLAGS_BLEND_MODE_MASK = (3 << 16),
		LIGHT_FLAGS_HAS_SHADOW = (1 << 20),
		LIGHT_FLAGS_FILTER_SHIFT = 22

	};

	enum
	{
		MAX_RENDER_ITEMS = 256 * 1024,
		MAX_LIGHT_TEXTURES = 1024,
		MAX_LIGHTS_PER_ITEM = 16,
		MAX_LIGHTS_PER_RENDER = 256,
	};

	/****************/
	/**** SHADER ****/
	/****************/

	static RendererRD::MaterialStorage::ShaderData* _create_shader_func();

	static RendererRD::MaterialStorage::ShaderData* _create_shader_funcs()
	{
		return _create_shader_func();
	}

	static RendererRD::MaterialStorage::MaterialData* _create_material_func(
		RendererRD::CanvasShaderData* p_shader);

	static RendererRD::MaterialStorage::MaterialData* _create_material_funcs(
		RendererRD::MaterialStorage::ShaderData* p_shader)
	{
		return _create_material_func(static_cast<RendererRD::CanvasShaderData*>(p_shader));
	}

	/**************************/
	/**** CANVAS TEXTURES *****/
	/**************************/

	/******************/
	/**** POLYGONS ****/
	/******************/

	static inline RID primitive_arrays_index_array[4];

	using CanvasLight = RendererCanvasLight;

	static inline RID_Owner<CanvasLight> canvas_light_owner;



	using OccluderPolygon = RendererCanvasOccluderPolygonT<RID>;

	static inline RID_Owner<OccluderPolygon> occluder_polygon_owner;

	enum ShadowRenderMode
	{
		SHADOW_RENDER_MODE_DIRECTIONAL_SHADOW,
		SHADOW_RENDER_MODE_POSITIONAL_SHADOW,
		SHADOW_RENDER_MODE_SDF,
	};

	enum
	{
		SHADOW_RENDER_SDF_TRIANGLES,
		SHADOW_RENDER_SDF_LINES,
	};

	static inline ShaderRD shadow_render_shader{CanvasOcclusionShaderRD()};
	static inline RID shadow_render_shader_version;
	static inline RID shadow_render_pipelines[2];
	static inline RID shadow_render_sdf_pipelines[2];
	static inline RD::VertexFormatID shadow_render_vertex_format;
	static inline RD::VertexFormatID shadow_render_sdf_vertex_format;
	static inline RD::FramebufferFormatID shadow_render_framebuffer_format;
	static inline RD::FramebufferFormatID shadow_render_sdf_framebuffer_format;

	// state that does not vary across rendering all items

	static_assert(sizeof(RendererRD::InstanceData) == 128, "2D instance data struct size must be 128 bytes");

	// TextureState is used to determine when a new batch is required due to a change of texture
	// state.

	/// A key used to uniquely identify a distinct BATCH_UNIFORM_SET
	using RIDSetKey = RendererRD::TextureState;

	static void _before_evict(RendererCanvasRenderRD::RIDSetKey& p_key, RID& p_rid);
	static void _uniform_set_invalidation_callback(void* p_userdata);
	static void _canvas_texture_invalidation_callback(bool p_deleted, void* p_userdata);

	typedef LRUCache<RIDSetKey, RID, HashMapHasherDefault, HashMapComparatorDefault<RIDSetKey>,
		_before_evict>
		RIDCache;
	static inline RIDCache rid_set_to_uniform_set;
	/// Maps a CanvasTexture to its associated uniform sets, which must
	/// be invalidated when the CanvasTexture is updated, such as changing the
	/// diffuse texture.
	static inline HashMap<RID, TightLocalVector<RID>> canvas_texture_to_uniform_set;

	static inline constexpr uint32_t PUSH_DATA_INSTANCE_COUNT =
		0x8000'0000; // Use high bit to indicate instance data comes from push_data.
	static inline constexpr uint32_t INSTANCE_COUNT_MASK = 0x7fff'ffff;

	static inline HashMap<RendererRD::TextureState, RendererRD::TextureInfo, HashMapHasherDefault,
		HashMapComparatorDefault<RendererRD::TextureState>,
		PagedAllocator<HashMapElement<RendererRD::TextureState, RendererRD::TextureInfo>>>
		texture_info_map;

	static inline RCR::Item* items[MAX_RENDER_ITEMS];

	static inline RendererRD::TextureInfo default_texture_info;

	static inline bool using_directional_lights = false;
	static inline RID default_canvas_texture;

	static inline RID default_canvas_group_shader;
	static inline RID default_canvas_group_material;
	static inline RID default_clip_children_material;
	static inline RID default_clip_children_shader;

	static inline RSE::CanvasItemTextureFilter default_filter =
		RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	static inline RSE::CanvasItemTextureRepeat default_repeat =
		RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;

	static RID _create_base_uniform_set(RID p_to_render_target, bool p_backbuffer);

	static inline bool debug_redraw = false;
	static inline Color debug_redraw_color;
	static inline double debug_redraw_time = 1.0;

	// A structure to store cached render target information
	using RenderTarget = Pair<RID, bool>;

	static inline RID _get_pipeline_specialization_or_ubershader(RendererRD::CanvasShaderData* p_shader_data,
		RendererRD::PipelineKey& r_pipeline_key, RendererRD::PushConstant& r_push_constant, RID p_mesh_instance = RID(),
		void* p_surface = nullptr, uint32_t p_surface_index = 0, RID* r_vertex_array = nullptr);
	static void _render_batch_items(RenderTarget p_to_render_target, int p_item_count,
		const Transform2D& p_canvas_transform_inverse, Light* p_lights, bool& r_sdf_used,
		bool p_to_backbuffer = false, RenderingServerTypes::RenderInfo* r_render_info = nullptr);
	static void _record_item_commands(const RCR::Item* p_item, RenderTarget p_render_target,
		const Transform2D& p_base_transform, RCR::Item*& r_current_clip, Light* p_lights,
		bool& r_batch_broken, bool& r_sdf_used, RendererRD::Batch*& r_current_batch);
	static void _render_batch(RD::DrawListID p_draw_list, RendererRD::CanvasShaderData* p_shader_data,
		RenderingDevice::FramebufferFormatID p_framebuffer_format, Light* p_lights,
		const RendererRD::Batch* p_batch, RenderingServerTypes::RenderInfo* r_render_info = nullptr);
	static void _prepare_batch_texture_info(
		RID p_texture, RendererRD::TextureState& p_state, RendererRD::TextureInfo* p_info);

	// non-UMA
	static RendererRD::InstanceData* new_instance_data(RendererRD::Batch& p_current_batch,
		const RendererRD::InstanceData& template_instance, bool p_use_push_data = false);
	[[nodiscard]] static RendererRD::Batch* _new_batch(bool& r_batch_broken);
	static void _add_to_batch(bool& r_batch_broken, RendererRD::Batch*& r_current_batch);
	static void _allocate_instance_buffer();

	static _FORCE_INLINE_ void _update_transform_2d_to_mat2x4(
		const Transform2D& p_transform, float* p_mat2x4);
	static _FORCE_INLINE_ void _update_transform_2d_to_mat2x3(
		const Transform2D& p_transform, float* p_mat2x3);

	static _FORCE_INLINE_ void _update_transform_2d_to_mat4(
		const Transform2D& p_transform, float* p_mat4);
	static _FORCE_INLINE_ void _update_transform_to_mat4(
		const Transform3D& p_transform, float* p_mat4);

	static void _update_shadow_atlas();
	static void _update_occluder_buffer(uint32_t p_size);

public:
	static void initialize();
	static void finalize();

	static PolygonID request_polygon(const Vector<int>& p_indices, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, const Vector<Point2>& p_uvs = Vector<Point2>(),
		const Vector<int>& p_bones = Vector<int>(),
		const Vector<float>& p_weights = Vector<float>(), int p_count = -1);
	static void free_polygon(PolygonID p_polygon);

	static RID light_create();
	static void light_set_texture(RID p_rid, RID p_texture);
	static void light_set_use_shadow(RID p_rid, bool p_enable);
	static void light_update_shadow(RID p_rid, int p_shadow_index, const Transform2D& p_light_xform,
		int p_light_mask, float p_near, float p_far, LightOccluderInstance* p_occluders,
		const Rect2& p_light_rect);
	static void light_update_directional_shadow(RID p_rid, int p_shadow_index,
		const Transform2D& p_light_xform, int p_light_mask, float p_cull_distance,
		const Rect2& p_clip_rect, LightOccluderInstance* p_occluders);

	static void render_sdf(RID p_render_target, LightOccluderInstance* p_occluders);

	static RID occluder_polygon_create();
	static void occluder_polygon_set_shape(
		RID p_occluder, const Vector<Vector2>& p_points, bool p_closed);
	static void occluder_polygon_set_cull_mode(
		RID p_occluder, RSE::CanvasOccluderPolygonCullMode p_mode);

	static void canvas_render_items(RID p_to_render_target, RCR::Item* p_item_list,
		const Color& p_modulate, Light* p_light_list, Light* p_directional_light_list,
		const Transform2D& p_canvas_transform, RSE::CanvasItemTextureFilter p_default_filter,
		RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_vertices_to_pixel,
		bool& r_sdf_used, RenderingServerTypes::RenderInfo* r_render_info = nullptr);

	static void set_shadow_texture_size(int p_size);

	static void set_debug_redraw(bool p_enabled, double p_time, const Color& p_color);

	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);

	static void set_time(double p_time);
	static void update();
	static bool free(RID p_rid);
	RendererCanvasRenderRD();
	~RendererCanvasRenderRD();
};

#include "main/splash.gen.h"

#include "core/string/ustring.h"
#include "core/io/ip.h"

#include "main/splash.gen.h"

namespace RendererRD
{

class MeshStorage final
{
public:
	enum DefaultRDBuffer
	{
		DEFAULT_RD_BUFFER_VERTEX,
		DEFAULT_RD_BUFFER_NORMAL,
		DEFAULT_RD_BUFFER_TANGENT,
		DEFAULT_RD_BUFFER_COLOR,
		DEFAULT_RD_BUFFER_TEX_UV,
		DEFAULT_RD_BUFFER_TEX_UV2,
		DEFAULT_RD_BUFFER_CUSTOM0,
		DEFAULT_RD_BUFFER_CUSTOM1,
		DEFAULT_RD_BUFFER_CUSTOM2,
		DEFAULT_RD_BUFFER_CUSTOM3,
		DEFAULT_RD_BUFFER_BONES,
		DEFAULT_RD_BUFFER_WEIGHTS,
		DEFAULT_RD_BUFFER_MAX,
	};

	enum IndirectMultiMesh : uint32_t
	{
		INDIRECT_MULTIMESH_COMMAND_STRIDE = 5
	};

private:
	static inline RID default_rd_storage_buffer;

	/* Mesh */

	static inline RID mesh_default_rd_buffers[DEFAULT_RD_BUFFER_MAX];

	struct MeshInstance;

	struct Mesh
	{
		struct Surface
		{
			RSE::PrimitiveType primitive = RSE::PRIMITIVE_POINTS;
			uint64_t format = 0;

			uint32_t vertex_count = 0;
			RID vertex_buffer;
			uint32_t vertex_buffer_size = 0;

			RID attribute_buffer;
			uint32_t attribute_buffer_size = 0;

			RID skin_buffer;
			uint32_t skin_buffer_size = 0;

			struct Version
			{
				uint64_t input_mask = 0;
				uint32_t current_buffer = 0;
				uint32_t previous_buffer = 0;
				bool input_motion_vectors = false;
				bool point_size_emulated = false;
				RD::VertexFormatID vertex_format = 0;
				RID vertex_array;
			};

			SpinLock version_lock;
			Version* versions = nullptr;
			uint32_t version_count = 0;

			RID index_buffer;
			uint32_t index_buffer_size = 0;
			RID index_array;
			uint32_t index_count = 0;

			using LOD = std::tuple<float, uint32_t, RID, uint32_t, RID>;

			LOD* lods = nullptr;
			uint32_t lod_count = 0;

			AABB aabb;

			Vector<AABB> bone_aabbs;

			Transform3D mesh_to_skeleton_xform;

			Vector4 uv_scale;

			RID blend_shape_buffer;
			uint32_t blend_shape_buffer_size = 0;

			RID material;

			uint32_t render_index = 0;
			uint64_t render_pass = 0;

			uint32_t multimesh_render_index = 0;
			uint64_t multimesh_render_pass = 0;

			uint32_t particles_render_index = 0;
			uint64_t particles_render_pass = 0;

			RID uniform_set;
		};

		uint32_t blend_shape_count = 0;
		RSE::BlendShapeMode blend_shape_mode = RSE::BLEND_SHAPE_MODE_NORMALIZED;

		Surface** surfaces = nullptr;
		uint32_t surface_count = 0;

		bool has_bone_weights = false;

		AABB aabb;
		AABB custom_aabb;
		uint64_t skeleton_aabb_version = 0;
		RID skeleton_aabb_rid;

		Vector<RID> material_cache;

		List<MeshInstance*> instances;

		RID shadow_mesh;
		HashSet<Mesh*> shadow_owners;

		String path;

		Dependency dependency;
	};

	static inline RID_Owner<Mesh, true> mesh_owner;

	/* Mesh Instance API */

	struct MeshInstance
	{
		Mesh* mesh = nullptr;
		RID skeleton;

		struct Surface
		{
			RID vertex_buffer[2];
			RID uniform_set[2];
			uint32_t current_buffer = 0;
			uint32_t previous_buffer = 0;
			uint64_t last_change = 0;

			Mesh::Surface::Version* versions = nullptr;
			uint32_t version_count = 0;
		};

		LocalVector<Surface> surfaces;
		LocalVector<float> blend_weights;

		RID blend_weights_buffer;
		List<MeshInstance*>::Element* I = nullptr;
		uint64_t skeleton_version = 0;
		bool dirty = false;
		bool weights_dirty = false;
		SelfList<MeshInstance> weight_update_list;
		SelfList<MeshInstance> array_update_list;
		Transform2D canvas_item_transform_2d;

		MeshInstance() : weight_update_list(this), array_update_list(this) {}
	};

	static RD::VertexFormatID _mesh_surface_generate_vertex_format(uint64_t p_surface_format,
		uint64_t p_input_mask, bool p_instanced_surface, bool p_input_motion_vectors,
		bool p_point_size_emulated, uint32_t& r_position_stride);
	static void _mesh_surface_generate_version_for_input_mask(Mesh::Surface::Version& v, Mesh::Surface* s,
		uint64_t p_input_mask, bool p_input_motion_vectors, bool p_point_size_emulated,
		MeshInstance::Surface* mis = nullptr, uint32_t p_current_buffer = 0,
		uint32_t p_previous_buffer = 0);
	static void _mesh_surface_clear(Mesh* p_mesh, int p_surface);

	static void _mesh_instance_clear(MeshInstance* mi);
	static void _mesh_instance_add_surface(MeshInstance* mi, Mesh* mesh, uint32_t p_surface);
	static void _mesh_instance_add_surface_buffer(MeshInstance* mi, Mesh* mesh, MeshInstance::Surface* s,
		uint32_t p_surface, uint32_t p_buffer_index);
	static void _mesh_instance_remove_surface(MeshInstance* mi, int p_surface);

	static inline RID_Owner<MeshInstance> mesh_instance_owner;

	static inline SelfList<MeshInstance>::List dirty_mesh_instance_weights;
	static inline SelfList<MeshInstance>::List dirty_mesh_instance_arrays;

	/* MultiMesh */

	struct MultiMesh
	{
		RID mesh;
		int instances = 0;
		RSE::MultimeshTransformFormat xform_format = RSE::MULTIMESH_TRANSFORM_3D;
		bool uses_colors = false;
		bool uses_custom_data = false;
		int visible_instances = -1;
		AABB aabb;
		AABB custom_aabb;
		bool aabb_dirty = false;
		bool buffer_set = false;
		bool indirect = false;
		bool motion_vectors_enabled = false;
		uint32_t motion_vectors_current_offset = 0;
		uint32_t motion_vectors_previous_offset = 0;
		uint64_t motion_vectors_last_change = -1;
		uint32_t stride_cache = 0;
		uint32_t color_offset_cache = 0;
		uint32_t custom_data_offset_cache = 0;

		Vector<float> data_cache;
		bool* data_cache_dirty_regions = nullptr;
		uint32_t data_cache_dirty_region_count = 0;
		bool* previous_data_cache_dirty_regions = nullptr;
		uint32_t previous_data_cache_dirty_region_count = 0;

		RID buffer;
		RID uniform_set_3d;
		RID uniform_set_2d;
		RID command_buffer;

		bool dirty = false;
		MultiMesh* dirty_list = nullptr;

		RendererMeshStorage::MultiMeshInterpolator interpolator = RendererMeshStorage::make_multimesh_interpolator();

		Dependency dependency;
	};

	static inline RID_Owner<MultiMesh, true> multimesh_owner;

	static inline MultiMesh* multimesh_dirty_list = nullptr;

	static _FORCE_INLINE_ void _multimesh_make_local(MultiMesh* multimesh);
	static _FORCE_INLINE_ void _multimesh_update_motion_vectors_data_cache(MultiMesh* multimesh);
	static _FORCE_INLINE_ bool _multimesh_uses_motion_vectors(MultiMesh* multimesh);
	static _FORCE_INLINE_ void _multimesh_mark_dirty(MultiMesh* multimesh, int p_index, bool p_aabb);
	static _FORCE_INLINE_ void _multimesh_mark_all_dirty(MultiMesh* multimesh, bool p_data, bool p_aabb);
	static _FORCE_INLINE_ void _multimesh_re_create_aabb(
		MultiMesh* multimesh, const float* p_data, int p_instances);

	/* Skeleton */

	enum
	{
		SKELETON_UNIFORM_SET_INSTANCE = 0,
		SKELETON_UNIFORM_SET_SURFACE = 1,
		SKELETON_UNIFORM_SET_SKELETON = 2,
		SKELETON_SHADER_MODE_2D = 0,
		SKELETON_SHADER_MODE_3D,
		SKELETON_SHADER_MODE_MAX
	};

	static inline ShaderRD skeleton_shader{SkeletonShaderRD()};
	static inline RID skeleton_shader_version;
	static inline RID skeleton_shader_version_shader[SKELETON_SHADER_MODE_MAX];
	static inline RID skeleton_shader_pipeline[SKELETON_SHADER_MODE_MAX];
	static inline RID skeleton_shader_default_uniform_set;

	using Skeleton = RendererSkeletonT<uint32_t>;

	static inline RID_Owner<Skeleton, true> skeleton_owner;

	static _FORCE_INLINE_ void _skeleton_make_dirty(Skeleton* skeleton);

	static inline Skeleton* skeleton_dirty_list = nullptr;

	enum AttributeLocation
	{
		ATTRIBUTE_LOCATION_PREV_VERTEX = 12,
		ATTRIBUTE_LOCATION_PREV_NORMAL = 13,
		ATTRIBUTE_LOCATION_PREV_TANGENT = 14
	};

public:
	MeshStorage() = delete;
	~MeshStorage() = delete;
	MeshStorage(const MeshStorage&) = delete;
	MeshStorage& operator=(const MeshStorage&) = delete;

	static void initialize();
	static void finalize();
	static bool free(RID p_rid);

	static RID get_default_rd_storage_buffer() { return default_rd_storage_buffer; }

	/* MESH API */

	static bool owns_mesh(RID p_rid) { return mesh_owner.owns(p_rid); }

	static RID mesh_allocate();
	static void mesh_initialize(RID p_mesh);
	static void mesh_free(RID p_rid);

	static void mesh_set_blend_shape_count(RID p_mesh, int p_blend_shape_count);

	static void mesh_add_surface(RID p_mesh, const RenderingServerTypes::SurfaceData& p_surface);

	static int mesh_get_blend_shape_count(RID p_mesh);

	static void mesh_set_blend_shape_mode(RID p_mesh, RSE::BlendShapeMode p_mode);
	static RSE::BlendShapeMode mesh_get_blend_shape_mode(RID p_mesh);

	static void mesh_surface_update_vertex_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_attribute_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_skin_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_index_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);

	static void mesh_surface_set_material(RID p_mesh, int p_surface, RID p_material);
	static RID mesh_surface_get_material(RID p_mesh, int p_surface);

	static RenderingServerTypes::SurfaceData mesh_get_surface(RID p_mesh, int p_surface);

	static RID mesh_surface_get_vertex_buffer_rd_rid(RID p_mesh, int p_surface);
	static RID mesh_surface_get_attribute_buffer_rd_rid(RID p_mesh, int p_surface);
	static RID mesh_surface_get_skin_buffer_rd_rid(RID p_mesh, int p_surface);
	static RID mesh_surface_get_index_buffer_rd_rid(RID p_mesh, int p_surface);

	static int mesh_get_surface_count(RID p_mesh);

	static void mesh_set_custom_aabb(RID p_mesh, const AABB& p_aabb);
	static AABB mesh_get_custom_aabb(RID p_mesh);

	static AABB mesh_get_aabb(RID p_mesh, RID p_skeleton = RID());
	static void mesh_set_shadow_mesh(RID p_mesh, RID p_shadow_mesh);

	static void mesh_set_path(RID p_mesh, const String& p_path);
	static String mesh_get_path(RID p_mesh);

	static void mesh_clear(RID p_mesh);
	static void mesh_surface_remove(RID p_mesh, int p_surface);

	static void mesh_debug_usage(List<RenderingServerTypes::MeshInfo>* r_info);

	static bool mesh_needs_instance(RID p_mesh, bool p_has_skeleton);

	static _FORCE_INLINE_ const RID* mesh_get_surface_count_and_materials(
		RID p_mesh, uint32_t& r_surface_count)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(mesh, nullptr);
		r_surface_count = mesh->surface_count;
		if (r_surface_count == 0) {
			return nullptr;
		}
		if (mesh->material_cache.is_empty()) {
			mesh->material_cache.resize(mesh->surface_count);
			for (uint32_t i = 0; i < r_surface_count; i++) {
				mesh->material_cache.write[i] = mesh->surfaces[i]->material;
			}
		}

		return mesh->material_cache.ptr();
	}

	static _FORCE_INLINE_ void* mesh_get_surface(RID p_mesh, uint32_t p_surface_index)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(mesh, nullptr);
		ERR_FAIL_UNSIGNED_INDEX_V(p_surface_index, mesh->surface_count, nullptr);

		return mesh->surfaces[p_surface_index];
	}

	static _FORCE_INLINE_ RID mesh_get_shadow_mesh(RID p_mesh)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(mesh, RID());

		return mesh->shadow_mesh;
	}

	static _FORCE_INLINE_ RSE::PrimitiveType mesh_surface_get_primitive(void* p_surface)
	{
		Mesh::Surface* surface = reinterpret_cast<Mesh::Surface*>(p_surface);
		return surface->primitive;
	}

	static _FORCE_INLINE_ uint32_t mesh_surface_get_vertex_count(void* p_surface)
	{
		Mesh::Surface* surface = reinterpret_cast<Mesh::Surface*>(p_surface);
		return surface->vertex_count;
	}

	static _FORCE_INLINE_ bool mesh_surface_has_lod(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->lod_count > 0;
	}

	static _FORCE_INLINE_ uint32_t mesh_surface_get_vertices_drawn_count(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->index_count ? s->index_count : s->vertex_count;
	}

	static _FORCE_INLINE_ AABB mesh_surface_get_aabb(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->aabb;
	}

	static _FORCE_INLINE_ uint64_t mesh_surface_get_format(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->format;
	}

	static _FORCE_INLINE_ Vector4 mesh_surface_get_uv_scale(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->uv_scale;
	}

	static _FORCE_INLINE_ uint32_t mesh_surface_get_lod(void* p_surface, float p_model_scale,
		float p_distance_threshold, float p_mesh_lod_threshold, uint32_t& r_index_count)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);

		int32_t current_lod = -1;
		r_index_count = s->index_count;
		for (uint32_t i = 0; i < s->lod_count; i++) {
			float screen_size = std::get<0>(s->lods[i]) * p_model_scale / p_distance_threshold;
			if (screen_size > p_mesh_lod_threshold) {
				break;
			}
			current_lod = i;
		}
		if (current_lod == -1) {
			return 0;
		}
		else {
			r_index_count = std::get<1>(s->lods[current_lod]);
			return current_lod + 1;
		}
	}

	static _FORCE_INLINE_ RID mesh_surface_get_index_array(void* p_surface, uint32_t p_lod)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);

		if (p_lod == 0) {
			return s->index_array;
		}
		else {
			return std::get<4>(s->lods[p_lod - 1]);
		}
	}

	static _FORCE_INLINE_ void mesh_surface_get_vertex_arrays_and_format(void* p_surface,
		uint64_t p_input_mask, bool p_input_motion_vectors, bool p_point_size_emulated,
		RID& r_vertex_array_rd, RD::VertexFormatID& r_vertex_format)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);

		s->version_lock.lock();

		for (uint32_t i = 0; i < s->version_count; i++) {
			if (s->versions[i].input_mask != p_input_mask ||
				s->versions[i].input_motion_vectors != p_input_motion_vectors ||
				s->versions[i].point_size_emulated != p_point_size_emulated) {
				continue;
			}

			r_vertex_format = s->versions[i].vertex_format;
			r_vertex_array_rd = s->versions[i].vertex_array;
			s->version_lock.unlock();
			return;
		}

		uint32_t version = s->version_count;
		s->version_count++;
		s->versions = (Mesh::Surface::Version*)memrealloc(
			s->versions, sizeof(Mesh::Surface::Version) * s->version_count);

		_mesh_surface_generate_version_for_input_mask(
			s->versions[version], s, p_input_mask, p_input_motion_vectors, p_point_size_emulated);

		r_vertex_format = s->versions[version].vertex_format;
		r_vertex_array_rd = s->versions[version].vertex_array;

		s->version_lock.unlock();
	}

	static _FORCE_INLINE_ void mesh_instance_surface_get_vertex_arrays_and_format(RID p_mesh_instance,
		uint64_t p_surface_index, uint64_t p_input_mask, bool p_input_motion_vectors,
		bool p_point_size_emulated, RID& r_vertex_array_rd, RD::VertexFormatID& r_vertex_format)
	{
		MeshInstance* mi = mesh_instance_owner.get_or_null(p_mesh_instance);
		ERR_FAIL_NULL(mi);
		Mesh* mesh = mi->mesh;
		ERR_FAIL_UNSIGNED_INDEX(p_surface_index, mesh->surface_count);

		MeshInstance::Surface* mis = &mi->surfaces[p_surface_index];
		Mesh::Surface* s = mesh->surfaces[p_surface_index];
		uint32_t current_buffer = mis->current_buffer;

		uint32_t previous_buffer =
			p_input_motion_vectors && (RendererCompositor::get_frame_number() == mis->last_change)
				? mis->previous_buffer
				: current_buffer;

		s->version_lock.lock();

		for (uint32_t i = 0; i < mis->version_count; i++) {
			if (mis->versions[i].input_mask != p_input_mask ||
				mis->versions[i].input_motion_vectors != p_input_motion_vectors) {
				continue;
			}

			if (mis->versions[i].current_buffer != current_buffer ||
				mis->versions[i].previous_buffer != previous_buffer) {
				continue;
			}

			r_vertex_format = mis->versions[i].vertex_format;
			r_vertex_array_rd = mis->versions[i].vertex_array;
			s->version_lock.unlock();
			return;
		}

		uint32_t version = mis->version_count;
		mis->version_count++;
		mis->versions = (Mesh::Surface::Version*)memrealloc(
			mis->versions, sizeof(Mesh::Surface::Version) * mis->version_count);

		_mesh_surface_generate_version_for_input_mask(mis->versions[version], s, p_input_mask,
			p_input_motion_vectors, p_point_size_emulated, mis, current_buffer, previous_buffer);

		r_vertex_format = mis->versions[version].vertex_format;
		r_vertex_array_rd = mis->versions[version].vertex_array;

		s->version_lock.unlock();
	}

	static _FORCE_INLINE_ RID mesh_get_default_rd_buffer(DefaultRDBuffer p_buffer)
	{
		ERR_FAIL_INDEX_V(p_buffer, DEFAULT_RD_BUFFER_MAX, RID());
		return mesh_default_rd_buffers[p_buffer];
	}

	_FORCE_INLINE_ uint32_t mesh_surface_get_render_pass_index(
		RID p_mesh, uint32_t p_surface_index, uint64_t p_render_pass, uint32_t* r_index)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		Mesh::Surface* s = mesh->surfaces[p_surface_index];

		if (s->render_pass != p_render_pass) {
			(*r_index)++;
			s->render_pass = p_render_pass;
			s->render_index = *r_index;
		}

		return s->render_index;
	}

	_FORCE_INLINE_ uint32_t mesh_surface_get_multimesh_render_pass_index(
		RID p_mesh, uint32_t p_surface_index, uint64_t p_render_pass, uint32_t* r_index)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		Mesh::Surface* s = mesh->surfaces[p_surface_index];

		if (s->multimesh_render_pass != p_render_pass) {
			(*r_index)++;
			s->multimesh_render_pass = p_render_pass;
			s->multimesh_render_index = *r_index;
		}

		return s->multimesh_render_index;
	}

	_FORCE_INLINE_ uint32_t mesh_surface_get_particles_render_pass_index(
		RID p_mesh, uint32_t p_surface_index, uint64_t p_render_pass, uint32_t* r_index)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		Mesh::Surface* s = mesh->surfaces[p_surface_index];

		if (s->particles_render_pass != p_render_pass) {
			(*r_index)++;
			s->particles_render_pass = p_render_pass;
			s->particles_render_index = *r_index;
		}

		return s->particles_render_index;
	}

	static _FORCE_INLINE_ RD::VertexFormatID mesh_surface_get_vertex_format(void* p_surface,
		uint64_t p_input_mask, bool p_instanced_surface, bool p_input_motion_vectors,
		bool p_point_size_emulated)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		uint32_t position_stride = 0;
		return _mesh_surface_generate_vertex_format(s->format, p_input_mask, p_instanced_surface,
			p_input_motion_vectors, p_point_size_emulated, position_stride);
	}

	static Dependency* mesh_get_dependency(RID p_mesh);

	/* MESH INSTANCE API */

	static bool owns_mesh_instance(RID p_rid) { return mesh_instance_owner.owns(p_rid); }

	static RID mesh_instance_create(RID p_base);
	static void mesh_instance_free(RID p_rid);
	static void mesh_instance_set_skeleton(RID p_mesh_instance, RID p_skeleton);
	static void mesh_instance_set_blend_shape_weight(RID p_mesh_instance, int p_shape, float p_weight);
	static void mesh_instance_check_for_update(RID p_mesh_instance);
	static void mesh_instance_set_canvas_item_transform(
		RID p_mesh_instance, const Transform2D& p_transform);
	static void update_mesh_instances();

	/* MULTIMESH API */

	static bool owns_multimesh(RID p_rid) { return multimesh_owner.owns(p_rid); }

	static RID _multimesh_allocate();
	static void _multimesh_initialize(RID p_multimesh);
	static void _multimesh_free(RID p_rid);

	static void _multimesh_allocate_data(RID p_multimesh, int p_instances,
		RSE::MultimeshTransformFormat p_transform_format, bool p_use_colors = false,
		bool p_use_custom_data = false, bool p_use_indirect = false);
	static int _multimesh_get_instance_count(RID p_multimesh);

	static void _multimesh_set_mesh(RID p_multimesh, RID p_mesh);
	static void _multimesh_instance_set_transform(
		RID p_multimesh, int p_index, const Transform3D& p_transform);
	static void _multimesh_instance_set_transform_2d(
		RID p_multimesh, int p_index, const Transform2D& p_transform);
	static void _multimesh_instance_set_color(RID p_multimesh, int p_index, const Color& p_color);
	static void _multimesh_instance_set_custom_data(RID p_multimesh, int p_index, const Color& p_color);

	static RID _multimesh_get_mesh(RID p_multimesh);

	static Transform3D _multimesh_instance_get_transform(RID p_multimesh, int p_index);
	static Transform2D _multimesh_instance_get_transform_2d(RID p_multimesh, int p_index);
	static Color _multimesh_instance_get_color(RID p_multimesh, int p_index);
	static Color _multimesh_instance_get_custom_data(RID p_multimesh, int p_index);

	static void _multimesh_set_buffer(RID p_multimesh, const Vector<float>& p_buffer);
	static RID _multimesh_get_command_buffer_rd_rid(RID p_multimesh);
	static RID _multimesh_get_buffer_rd_rid(RID p_multimesh);
	static Vector<float> _multimesh_get_buffer(RID p_multimesh);

	static void _multimesh_set_visible_instances(RID p_multimesh, int p_visible);
	static int _multimesh_get_visible_instances(RID p_multimesh);

	static void _multimesh_set_custom_aabb(RID p_multimesh, const AABB& p_aabb);
	static AABB _multimesh_get_custom_aabb(RID p_multimesh);

	static AABB _multimesh_get_aabb(RID p_multimesh);

	static RendererMeshStorage::MultiMeshInterpolator* _multimesh_get_interpolator(RID p_multimesh);

	static void _update_dirty_multimeshes();
	static void _multimesh_get_motion_vectors_offsets(
		RID p_multimesh, uint32_t& r_current_offset, uint32_t& r_prev_offset);
	static bool _multimesh_uses_motion_vectors_offsets(RID p_multimesh);
	static bool _multimesh_uses_motion_vectors(RID p_multimesh);

	static _FORCE_INLINE_ bool multimesh_uses_indirect(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, false);
		return multimesh->indirect;
	}

	static _FORCE_INLINE_ RSE::MultimeshTransformFormat multimesh_get_transform_format(
		RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, RSE::MULTIMESH_TRANSFORM_3D);
		return multimesh->xform_format;
	}

	static _FORCE_INLINE_ bool multimesh_uses_colors(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, false);
		return multimesh->uses_colors;
	}

	static _FORCE_INLINE_ bool multimesh_uses_custom_data(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, false);
		return multimesh->uses_custom_data;
	}

	static _FORCE_INLINE_ uint32_t multimesh_get_instances_to_draw(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, 0);
		if (multimesh->visible_instances >= 0) {
			return multimesh->visible_instances;
		}
		return multimesh->instances;
	}

	static _FORCE_INLINE_ RID multimesh_get_3d_uniform_set(
		RID p_multimesh, RID p_shader, uint32_t p_set)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		if (multimesh == nullptr) {
			return RID();
		}
		if (!multimesh->uniform_set_3d.is_valid()) {
			if (!multimesh->buffer.is_valid()) {
				return RID();
			}
			Vector<RD::Uniform> uniforms;
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 0;
			u.append_id(multimesh->buffer);
			uniforms.push_back(u);
			multimesh->uniform_set_3d = RD::uniform_set_create(uniforms, p_shader, p_set);
		}

		return multimesh->uniform_set_3d;
	}

	static _FORCE_INLINE_ RID multimesh_get_2d_uniform_set(
		RID p_multimesh, RID p_shader, uint32_t p_set)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		if (multimesh == nullptr) {
			return RID();
		}
		if (!multimesh->uniform_set_2d.is_valid()) {
			if (!multimesh->buffer.is_valid()) {
				return RID();
			}
			Vector<RD::Uniform> uniforms;
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 0;
			u.append_id(multimesh->buffer);
			uniforms.push_back(u);
			multimesh->uniform_set_2d = RD::uniform_set_create(uniforms, p_shader, p_set);
		}

		return multimesh->uniform_set_2d;
	}

	static Dependency* multimesh_get_dependency(RID p_multimesh);

	/* SKELETON API */

	static bool owns_skeleton(RID p_rid) { return skeleton_owner.owns(p_rid); }

	static RID skeleton_allocate();
	static void skeleton_initialize(RID p_skeleton);
	static void skeleton_free(RID p_rid);

	static void skeleton_allocate_data(RID p_skeleton, int p_bones, bool p_2d_skeleton = false);
	static void skeleton_set_base_transform_2d(RID p_skeleton, const Transform2D& p_base_transform);
	static int skeleton_get_bone_count(RID p_skeleton);
	static void skeleton_bone_set_transform(RID p_skeleton, int p_bone, const Transform3D& p_transform);
	static Transform3D skeleton_bone_get_transform(RID p_skeleton, int p_bone);
	static void skeleton_bone_set_transform_2d(RID p_skeleton, int p_bone, const Transform2D& p_transform);
	static Transform2D skeleton_bone_get_transform_2d(RID p_skeleton, int p_bone);

	static void skeleton_update_dependency(RID p_skeleton, DependencyTracker* p_instance);

	static void _update_dirty_skeletons();

	static _FORCE_INLINE_ bool skeleton_is_valid(RID p_skeleton)
	{
		return skeleton_owner.get_or_null(p_skeleton) != nullptr;
	}

	static _FORCE_INLINE_ RID skeleton_get_3d_uniform_set(
		RID p_skeleton, RID p_shader, uint32_t p_set)
	{
		Skeleton* skeleton = skeleton_owner.get_or_null(p_skeleton);
		ERR_FAIL_NULL_V(skeleton, RID());
		if (skeleton->size == 0) {
			return RID();
		}
		if (skeleton->use_2d) {
			return RID();
		}
		if (!skeleton->uniform_set_3d.is_valid()) {
			Vector<RD::Uniform> uniforms;
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 0;
			u.append_id(skeleton->buffer);
			uniforms.push_back(u);
			skeleton->uniform_set_3d = RD::uniform_set_create(uniforms, p_shader, p_set);
		}

		return skeleton->uniform_set_3d;
	}
};

} // namespace RendererRD

#endif // !VOLTAIRE_GAME_MODULE
#endif // SERVERS_RENDERING_MATERIALS_RD_H

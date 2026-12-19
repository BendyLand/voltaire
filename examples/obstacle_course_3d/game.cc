// Skyline Sprint 3D - Voltaire Engine 3D Obstacle Course Example
// Demonstrates:
//   1. Real 3D Forward+ / GLES3 rendering (Camera3D, WorldEnvironment, Directional + Omni Light3D)
//   2. Procedural 3D meshes & live PBR materials (MeshInstance3D, PrimitiveMesh, StandardMaterial3D)
//   3. Jolt 3D character physics (PhysicsBody3D::MODE_CHARACTER + move_and_slide() + coyote jump)
//   4. Kinematic 3D moving ferry platform, sweeping beams & rotating turnstile hazard
//   5. Dynamic Jolt 3D rigid-body physics crates (PhysicsBody3D::MODE_RIGID)
//   6. Checkpoints with live runtime material color/emission transitions + floating 3D collectibles
//   7. Simultaneous 2D CanvasItem HUD overlay on top of the 3D viewport

#include "core/voltaire_game.hh"

namespace {

constexpr float GRAVITY_3D = 26.0f;
constexpr float JUMP_SPEED = 9.8f;
constexpr float MOVE_SPEED = 8.2f;
constexpr float GROUND_ACCEL = 42.0f;
constexpr float AIR_ACCEL = 18.0f;
constexpr float FALL_LIMIT_Y = -5.5f;
constexpr float START_Z = 0.0f;
constexpr float GOAL_Z = -84.0f;

struct SweeperHazard {
	PhysicsBody3D* body = nullptr;
	Vector3 base_pos;
	Vector3 half_extents;
	int axis = 0; // 0 = X slide, 2 = Z slide
	float amplitude = 2.0f;
	float speed = 2.0f;
	float phase = 0.0f;
};

struct MovingPlatform {
	PhysicsBody3D* body = nullptr;
	Vector3 base_pos;
	Vector3 half_extents;
	Vector3 amplitude;
	float speed = 1.2f;
	float phase = 0.0f;
	Vector3 prev_pos;
	Vector3 frame_delta;
};

struct CheckpointPad {
	Vector3 pos;
	Vector3 respawn_pos;
	Ref<StandardMaterial3D> pad_mat;
	Light3D* beacon_light = nullptr;
	bool activated = false;
};

struct CollectibleOrb {
	Node3D* visual = nullptr;
	Vector3 base_pos;
	float phase = 0.0f;
	bool collected = false;
};

struct RigidCrateEntry {
	PhysicsBody3D* body = nullptr;
	Vector3 spawn_pos;
	bool disturbed = false;
};

struct CourseState {
	Window* root = nullptr;
	Node3D* world_root = nullptr;
	WorldEnvironment* world_env = nullptr;
	Camera3D* camera = nullptr;
	Light3D* sun = nullptr;
	Node2D* hud = nullptr;

	PhysicsBody3D* player = nullptr;
	VltrNode player_h = VLTR_NULL_NODE;
	Node3D* player_visual = nullptr;
	MeshInstance3D* drop_shadow = nullptr;
	Ref<StandardMaterial3D> player_body_mat;
	PhysicsBody3D* step_b = nullptr;

	PhysicsBody3D* spinner_body = nullptr;
	Vector3 spinner_pos = Vector3(0.0f, 2.22f, -73.0f);
	float spinner_half_len = 2.42f;
	float spinner_angle = 0.0f;

	Node3D* goal_ring = nullptr;
	Vector3 goal_pos = Vector3(0.0f, 3.80f, GOAL_Z);

	Vector<SweeperHazard> sweepers;
	Vector<MovingPlatform> platforms;
	Vector<CheckpointPad> checkpoints;
	Vector<CollectibleOrb> orbs;
	Vector<RigidCrateEntry> crates;

	Vector3 spawn_point = Vector3(0.0f, 1.35f, START_Z);
	Vector3 cam_pos = Vector3(0.0f, 5.0f, 7.2f);
	Vector3 cam_look = Vector3(0.0f, 1.1f, -3.5f);
	float cam_yaw_offset = 0.0f;
	float cam_pitch_angle = 0.51f;
	float cam_distance = 8.95f;
	bool cam_dragging = false;
	Point2 cam_last_mouse;
	float player_facing_yaw = 0.0f;
	float coyote_timer = 0.0f;
	float jump_buffer_timer = 0.0f;
	float hurt_flash = 0.0f;
	float checkpoint_banner_timer = 0.0f;

	double elapsed_time = 0.0;
	double phys_elapsed = 0.0;
	double run_time = 0.0;
	double finish_time = 0.0;
	bool autoplay = false;
	bool course_completed = false;

	int orbs_collected = 0;
	int checkpoints_reached = 0;
	int respawns = 0;
	int jumps = 0;
	int frames = 0;
	int physics_frames = 0;
	float furthest_neg_z = 0.0f;
};

static CourseState g_course;

static Ref<ImageTexture> create_course_deck_texture() {
	constexpr int SZ = 64;
	Vector<uint8_t> bytes;
	bytes.resize(SZ * SZ * 4);
	uint8_t* px = bytes.ptrw();
	for (int y = 0; y < SZ; y++) {
		for (int x = 0; x < SZ; x++) {
			bool border = (x == 0 || y == 0 || x == SZ - 1 || y == SZ - 1);
			bool sub = ((x % 16) == 0 || (y % 16) == 0);
			uint8_t v = border ? 236 : (sub ? 202 : 176);
			int idx = (y * SZ + x) * 4;
			px[idx + 0] = static_cast<uint8_t>(v * 0.88f);
			px[idx + 1] = static_cast<uint8_t>(v * 0.94f);
			px[idx + 2] = v;
			px[idx + 3] = 255;
		}
	}
	Ref<Image> img = Image::create_from_data(SZ, SZ, false, Image::FORMAT_RGBA8, bytes);
	return ImageTexture::create_from_image(img);
}

static PhysicsBody3D* build_static_platform(Node* p_parent, const char* p_name,
	const Vector3& p_center, const Vector3& p_size, const Ref<StandardMaterial3D>& p_mat,
	PhysicsBody3D::BodyMode p_mode = PhysicsBody3D::MODE_STATIC) {
	PhysicsBody3D* body = memnew(PhysicsBody3D(p_mode));
	body->set_name(p_name);
	body->set_position(p_center);

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> box_shape = memnew(Shape3D(Shape3D::SHAPE_BOX));
	box_shape->set_size(p_size);
	cs->set_shape(box_shape);
	body->add_child(cs);

	vltr::spawn_box_3d(body, "PlatformMesh", p_size, p_mat);
	p_parent->add_child(body);
	return body;
}

static void add_checkpoint(Node* p_parent, int p_index, const Vector3& p_deck_surface_pos, const Vector3& p_respawn) {
	CheckpointPad cp;
	cp.pos = p_deck_surface_pos;
	cp.respawn_pos = p_respawn;
	cp.pad_mat = vltr::make_material_3d(
		Color(0.16f, 0.78f, 0.98f, 1.0f), 0.30f, 0.18f, Color(0.06f, 0.38f, 0.62f, 1.0f), 1.2f);

	Node3D* holder = memnew(Node3D);
	holder->set_name(vformat("Checkpoint_%d", p_index));
	holder->set_position(p_deck_surface_pos);
	p_parent->add_child(holder);

	// Recessed/proud plinth & cylindrical beacon posts + cone emitters (zero coplanar z-fighting)
	vltr::spawn_box_3d(holder, "PadVisual", Vector3(3.0f, 0.24f, 1.5f), cp.pad_mat, Vector3(0.0f, 0.04f, 0.0f));
	vltr::spawn_cylinder_3d(holder, "LeftBeacon", 0.11f, 0.14f, 1.65f, cp.pad_mat, Vector3(-1.85f, 0.75f, 0.0f), 20);
	vltr::spawn_cone_3d(holder, "LeftBeaconCap", 0.22f, 0.36f, cp.pad_mat, Vector3(-1.85f, 1.74f, 0.0f), 20);
	vltr::spawn_cylinder_3d(holder, "RightBeacon", 0.11f, 0.14f, 1.65f, cp.pad_mat, Vector3(1.85f, 0.75f, 0.0f), 20);
	vltr::spawn_cone_3d(holder, "RightBeaconCap", 0.22f, 0.36f, cp.pad_mat, Vector3(1.85f, 1.74f, 0.0f), 20);

	Light3D* omni = memnew(Light3D(RSE::LIGHT_OMNI));
	omni->set_position(Vector3(0.0f, 1.65f, 0.0f));
	omni->set_color(Color(0.22f, 0.85f, 1.0f, 1.0f));
	omni->set_param(Light3D::PARAM_RANGE, 7.0f);
	omni->set_param(Light3D::PARAM_ENERGY, 1.15f);
	holder->add_child(omni);
	cp.beacon_light = omni;

	g_course.checkpoints.push_back(cp);
}

static void add_collectible_orb(Node* p_parent, const Vector3& p_pos, const Ref<StandardMaterial3D>& p_mat) {
	Node3D* holder = memnew(Node3D);
	holder->set_name("EnergyOrb");
	holder->set_position(p_pos);
	vltr::spawn_sphere_3d(holder, "OrbCore", 0.28f, p_mat);
	p_parent->add_child(holder);

	CollectibleOrb orb;
	orb.visual = holder;
	orb.base_pos = p_pos;
	orb.phase = static_cast<float>(g_course.orbs.size()) * 0.95f;
	g_course.orbs.push_back(orb);
}

static void add_sweeper_hazard(Node* p_parent, const char* p_name, const Vector3& p_base_pos,
	const Vector3& p_size, int p_axis, float p_amp, float p_speed, float p_phase,
	const Ref<StandardMaterial3D>& p_mat) {
	PhysicsBody3D* body = memnew(PhysicsBody3D(PhysicsBody3D::MODE_ANIMATABLE));
	body->set_name(p_name);
	body->set_position(p_base_pos);

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_BOX));
	sh->set_size(p_size);
	cs->set_shape(sh);
	body->add_child(cs);

	vltr::spawn_box_3d(body, "HazardMesh", p_size, p_mat);
	p_parent->add_child(body);

	SweeperHazard hz;
	hz.body = body;
	hz.base_pos = p_base_pos;
	hz.half_extents = p_size * 0.5f;
	hz.axis = p_axis;
	hz.amplitude = p_amp;
	hz.speed = p_speed;
	hz.phase = p_phase;
	g_course.sweepers.push_back(hz);
}

static void add_moving_ferry(Node* p_parent, const char* p_name, const Vector3& p_base_pos,
	const Vector3& p_size, const Vector3& p_amp, float p_speed, float p_phase,
	const Ref<StandardMaterial3D>& p_mat) {
	PhysicsBody3D* body = memnew(PhysicsBody3D(PhysicsBody3D::MODE_ANIMATABLE));
	body->set_name(p_name);
	body->set_position(p_base_pos);

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_BOX));
	sh->set_size(p_size);
	cs->set_shape(sh);
	body->add_child(cs);

	vltr::spawn_box_3d(body, "FerryMesh", p_size, p_mat);
	p_parent->add_child(body);

	MovingPlatform mp;
	mp.body = body;
	mp.base_pos = p_base_pos;
	mp.half_extents = p_size * 0.5f;
	mp.amplitude = p_amp;
	mp.speed = p_speed;
	mp.phase = p_phase;
	mp.prev_pos = p_base_pos;
	g_course.platforms.push_back(mp);
}

static void add_rigid_crate(Node* p_parent, const Vector3& p_pos, const Ref<StandardMaterial3D>& p_mat) {
	PhysicsBody3D* crate = memnew(PhysicsBody3D(PhysicsBody3D::MODE_RIGID));
	crate->set_name("PhysicsCrate3D");
	crate->set_position(p_pos);
	crate->set_mass(0.65f);

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> box = memnew(Shape3D(Shape3D::SHAPE_BOX));
	box->set_size(Vector3(0.95f, 0.95f, 0.95f));
	cs->set_shape(box);
	crate->add_child(cs);

	vltr::spawn_box_3d(crate, "CrateMesh", Vector3(0.95f, 0.95f, 0.95f), p_mat);
	p_parent->add_child(crate);

	RigidCrateEntry entry;
	entry.body = crate;
	entry.spawn_pos = p_pos;
	g_course.crates.push_back(entry);
}

static void respawn_at_checkpoint(bool p_is_hazard_hit) {
	if (!g_course.player) {
		return;
	}
	g_course.player->set_global_position(g_course.spawn_point);
	g_course.player->set_velocity(Vector3());
	g_course.coyote_timer = 0.0f;
	g_course.jump_buffer_timer = 0.0f;
	g_course.respawns++;
	if (p_is_hazard_hit) {
		g_course.hurt_flash = 0.45f;
	}
	if (!g_course.autoplay && !vltr_is_editor_preview()) {
		vltr_audio_play_tone(VLTR_WAVE_SAWTOOTH, 280.0f, 110.0f, 0.18f, 0.24f);
	}
}

static void reset_entire_course() {
	g_course.spawn_point = Vector3(0.0f, 1.35f, START_Z);
	g_course.run_time = 0.0;
	g_course.finish_time = 0.0;
	g_course.course_completed = false;
	g_course.orbs_collected = 0;
	g_course.checkpoints_reached = 0;
	g_course.respawns = 0;
	g_course.hurt_flash = 0.0f;
	g_course.checkpoint_banner_timer = 0.0f;
	g_course.cam_yaw_offset = 0.0f;
	g_course.cam_pitch_angle = 0.51f;
	g_course.cam_distance = 8.95f;
	g_course.cam_dragging = false;

	for (int i = 0; i < g_course.checkpoints.size(); i++) {
		CheckpointPad& cp = g_course.checkpoints.write[i];
		cp.activated = false;
		if (cp.pad_mat.is_valid()) {
			cp.pad_mat->set_albedo(Color(0.16f, 0.78f, 0.98f, 1.0f));
			cp.pad_mat->set_emission(Color(0.06f, 0.38f, 0.62f, 1.0f));
		}
		if (cp.beacon_light) {
			cp.beacon_light->set_color(Color(0.22f, 0.85f, 1.0f, 1.0f));
		}
	}

	for (int i = 0; i < g_course.orbs.size(); i++) {
		g_course.orbs.write[i].collected = false;
		if (g_course.orbs[i].visual) {
			g_course.orbs[i].visual->set_visible(true);
		}
	}

	for (int i = 0; i < g_course.crates.size(); i++) {
		PhysicsBody3D* c = g_course.crates[i].body;
		if (c && c->is_inside_tree()) {
			PhysicsDirectBodyState3D* st = PhysicsServer3D::body_get_direct_state(c->get_rid());
			Transform3D xf(Basis(), g_course.crates[i].spawn_pos);
			if (st) {
				st->set_transform(xf);
				st->set_linear_velocity(Vector3());
				st->set_angular_velocity(Vector3());
			}
			c->set_global_transform(xf);
		}
		g_course.crates.write[i].disturbed = false;
	}

	if (g_course.player) {
		g_course.player->set_global_position(g_course.spawn_point);
		g_course.player->set_velocity(Vector3());
	}
}

static void on_hud_input(Node* p_node, const InputEvent& p_ev, void* p_ud) {
	(void)p_node;
	(void)p_ud;
	if (p_ev.type == InputEventType::MOUSE_BUTTON) {
		const MouseButton btn = p_ev.mouse_button.button_index;
		if (btn == MouseButton::LEFT || btn == MouseButton::RIGHT || btn == MouseButton::MIDDLE) {
			g_course.cam_dragging = p_ev.pressed;
			g_course.cam_last_mouse = p_ev.mouse_button.position;
		} else if (p_ev.pressed && (btn == MouseButton::WHEEL_UP || btn == MouseButton::WHEEL_DOWN)) {
			g_course.cam_distance = CLAMP(
				g_course.cam_distance * (btn == MouseButton::WHEEL_UP ? 0.90f : 1.11f), 4.2f, 18.0f);
		}
		return;
	}
	if (p_ev.type == InputEventType::MOUSE_MOTION) {
		if (g_course.cam_dragging) {
			Vector2 delta = (p_ev.mouse_motion.relative.length_squared() > 0.0f)
				? p_ev.mouse_motion.relative
				: (p_ev.mouse_motion.position - g_course.cam_last_mouse);
			g_course.cam_yaw_offset -= delta.x * 0.0065f;
			g_course.cam_pitch_angle = CLAMP(g_course.cam_pitch_angle + delta.y * 0.0065f, 0.14f, 1.25f);
		}
		g_course.cam_last_mouse = p_ev.mouse_motion.position;
		return;
	}
	if (p_ev.type != InputEventType::KEY || !p_ev.pressed || p_ev.key.echo) {
		return;
	}
	if (p_ev.key.keycode == Key::ESCAPE) {
		SceneTree::quit();
	} else if (p_ev.key.keycode == Key::TAB) {
		g_course.autoplay = !g_course.autoplay;
	} else if (p_ev.key.keycode == Key::R) {
		if (g_course.course_completed) {
			reset_entire_course();
		} else {
			respawn_at_checkpoint(false);
		}
	} else if (p_ev.key.keycode == Key::SPACE) {
		g_course.jump_buffer_timer = 0.16f;
	}
}

static void draw_hud_overlay(CanvasItem* p_item) {
	float W = 1152.0f;
	float H = 648.0f;
	if (g_course.root) {
		Size2 sz = g_course.root->get_visible_rect().size;
		if (sz.x > 64.0f && sz.y > 64.0f) {
			W = sz.x;
			H = sz.y;
		}
	}

	// Hurt flash vignette when clipped by a hazard
	if (g_course.hurt_flash > 0.0f) {
		p_item->draw_rect(Rect2(Point2(0, 0), Size2(W, H)),
			Color(0.95f, 0.18f, 0.22f, CLAMP(g_course.hurt_flash * 0.55f, 0.0f, 0.35f)));
	}

	// Top translucent HUD bar
	p_item->draw_rect(Rect2(Point2(18.0f, 12.0f), Size2(W - 36.0f, 48.0f)),
		Color(0.04f, 0.07f, 0.13f, 0.82f));

	// Course progress bar (0% at Z=0 -> 100% at Z=GOAL_Z)
	float cur_z = g_course.player ? g_course.player->get_global_position().z : 0.0f;
	float pct = CLAMP((START_Z - cur_z) / (START_Z - GOAL_Z), 0.0f, 1.0f);
	if (g_course.course_completed) {
		pct = 1.0f;
	}
	float bar_x = 340.0f;
	float bar_w = MIN(250.0f, MAX(120.0f, W * 0.22f));
	p_item->draw_rect(Rect2(Point2(bar_x, 27.0f), Size2(bar_w, 16.0f)), Color(0.13f, 0.17f, 0.24f, 1.0f));
	p_item->draw_rect(Rect2(Point2(bar_x + 2.0f, 29.0f), Size2((bar_w - 4.0f) * pct, 12.0f)),
		g_course.course_completed ? Color(0.25f, 0.96f, 0.58f, 1.0f) : Color(0.18f, 0.84f, 0.98f, 1.0f));

	Ref<Font> font = ThemeDB::is_initialized() ? ThemeDB::get_fallback_font() : Ref<Font>();
	if (!font.is_valid()) {
		return;
	}

	double shown_t = g_course.course_completed ? g_course.finish_time : g_course.run_time;
	char left_buf[128];
	snprintf(left_buf, sizeof(left_buf), "SKYLINE SPRINT 3D    TIME: %05.2fs", shown_t);
	p_item->draw_string(font.ptr(), Point2(32.0f, 42.0f), String::utf8(left_buf),
		HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 16, Color(0.93f, 0.97f, 1.0f, 1.0f));

	char stats_buf[180];
	snprintf(stats_buf, sizeof(stats_buf),
		"PROGRESS: %3d%%    ORBS: %d/%d    CHECKPOINT: %d/%d    FALLS: %d    [%s]",
		static_cast<int>(std::round(pct * 100.0f)),
		g_course.orbs_collected, static_cast<int>(g_course.orbs.size()),
		g_course.checkpoints_reached, static_cast<int>(g_course.checkpoints.size()),
		g_course.respawns, g_course.autoplay ? "AUTO-AI" : "MANUAL");
	p_item->draw_string(font.ptr(), Point2(bar_x + bar_w + 18.0f, 42.0f), String::utf8(stats_buf),
		HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 14, Color(0.80f, 0.92f, 1.0f, 0.96f));

	// Bottom controls legend strip
	p_item->draw_rect(Rect2(Point2(18.0f, H - 38.0f), Size2(W - 36.0f, 26.0f)),
		Color(0.04f, 0.07f, 0.13f, 0.72f));
	p_item->draw_string(font.ptr(), Point2(32.0f, H - 20.0f),
		String::utf8("WASD / Arrows: Move    SPACE: Jump    Mouse Drag / Q / E: Orbit Camera    R: Respawn    TAB: Toggle AI    ESC: Quit"),
		HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 13, Color(0.72f, 0.84f, 0.96f, 0.92f));

	if (g_course.checkpoint_banner_timer > 0.0f && !g_course.course_completed) {
		p_item->draw_rect(Rect2(Point2(W * 0.5f - 145.0f, 74.0f), Size2(290.0f, 36.0f)),
			Color(0.06f, 0.24f, 0.18f, 0.90f));
		p_item->draw_string(font.ptr(), Point2(W * 0.5f - 110.0f, 98.0f),
			String::utf8("CHECKPOINT ACTIVATED!"),
			HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 16, Color(0.32f, 1.0f, 0.68f, 1.0f));
	}

	if (g_course.course_completed) {
		Rect2 box(Point2(W * 0.5f - 260.0f, H * 0.5f - 70.0f), Size2(520.0f, 136.0f));
		p_item->draw_rect(box, Color(0.05f, 0.09f, 0.16f, 0.94f));
		p_item->draw_string(font.ptr(), Point2(box.position.x + 112.0f, box.position.y + 46.0f),
			String::utf8("COURSE COMPLETE!"),
			HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 24, Color(0.32f, 1.0f, 0.66f, 1.0f));

		char summary[160];
		snprintf(summary, sizeof(summary), "Clear Time: %.2fs   |   Orbs: %d/%d   |   Falls: %d",
			g_course.finish_time, g_course.orbs_collected, static_cast<int>(g_course.orbs.size()),
			g_course.respawns);
		p_item->draw_string(font.ptr(), Point2(box.position.x + 68.0f, box.position.y + 82.0f),
			String::utf8(summary), HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 16, Color(0.92f, 0.97f, 1.0f, 1.0f));
		p_item->draw_string(font.ptr(), Point2(box.position.x + 116.0f, box.position.y + 114.0f),
			String::utf8("Press R to Run Again or ESC to Quit"),
			HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 15, Color(0.75f, 0.88f, 1.0f, 0.95f));
	}
}

// Compute autonomous AI desired movement & jump for testing and demo mode
static void compute_autoplay_controls(const Vector3& p_pos, bool p_on_floor, Vector2& r_wish, bool& r_want_jump) {
	r_wish = Vector2(0.0f, -1.0f);
	r_want_jump = false;

	float target_x = 0.0f;
	const float z = p_pos.z;
	const float step_b_x = (g_course.step_b && g_course.step_b->is_inside_tree())
		? g_course.step_b->get_global_position().x
		: 0.0f;

	// Stage 1: StartDeck (Z=+2..-8) -> StepPlatformA (-10.8..-15.6) -> StepPlatformB (-18.6..-23.4) -> StepPlatformC (-26.4..-31.2)
	if (z > -8.6f) {
		target_x = 0.0f;
		if (p_on_floor && z < -6.6f) {
			r_want_jump = true;
		}
	} else if (z > -16.4f) {
		target_x = CLAMP(step_b_x, -1.4f, 1.4f);
		if (z < -13.8f && std::abs(step_b_x - p_pos.x) > 1.35f) {
			r_wish.y = 0.25f;
		} else if (p_on_floor && z < -14.2f && std::abs(step_b_x - p_pos.x) <= 1.35f) {
			r_want_jump = true;
		}
	} else if (z > -24.2f) {
		target_x = 0.0f;
		if (z < -21.6f && std::abs(p_pos.x) > 1.55f) {
			r_wish.y = 0.25f;
		} else if (p_on_floor && z < -22.0f && std::abs(p_pos.x) <= 1.55f) {
			r_want_jump = true;
		}
	} else if (z > -32.0f) {
		target_x = 0.0f;
		if (p_on_floor && z < -29.8f) {
			r_want_jump = true;
		}
	}
	// Stage 2: MidDeck sweeper section (Z = -34.2 .. -52.2)
	else if (z > -50.2f) {
		target_x = 0.0f;
		for (int i = 0; i < g_course.sweepers.size(); i++) {
			const SweeperHazard& hz = g_course.sweepers[i];
			if (!hz.body) {
				continue;
			}
			Vector3 hp = hz.body->get_global_position();
			float dz = p_pos.z - hp.z;
			if (dz > -1.0f && dz < 5.6f) {
				if (hz.axis == 0) {
					float t_arr = static_cast<float>(g_course.phys_elapsed) + MAX(0.0f, dz / MOVE_SPEED);
					float pred_hx = hz.base_pos.x + std::sin(t_arr * hz.speed + hz.phase) * hz.amplitude;
					target_x = (pred_hx >= 0.0f) ? -2.65f : 2.65f;
					if (dz > 0.75f && dz < 2.4f && (std::abs(p_pos.x - pred_hx) < 1.85f || std::abs(p_pos.x - hp.x) < 1.85f)) {
						r_wish.y = 0.10f;
					}
				} else if (hz.axis == 2 && p_on_floor && dz > 0.4f && dz < 2.8f) {
					r_want_jump = true;
				}
			}
		}
	}
	// Stage 3: MovingFerry1 (Z ~ -58.2) -> FinalDeck (Z = -64.2 .. -87.0)
	else if (z > -53.2f) {
		Vector3 f0 = g_course.platforms[0].body->get_global_position();
		target_x = CLAMP(f0.x, -1.8f, 1.8f);
		if (z < -50.5f && (std::abs(f0.x - p_pos.x) > 1.25f || f0.z < -58.3f)) {
			r_wish.y = 0.25f;
		} else if (p_on_floor && z < -50.8f && std::abs(f0.x - p_pos.x) <= 1.25f) {
			r_want_jump = true;
		}
	} else if (z > -62.5f) {
		Vector3 f0 = g_course.platforms[0].body->get_global_position();
		float rel_z = p_pos.z - f0.z;
		target_x = 0.0f;
		if (rel_z < -1.1f && f0.z > -58.1f && p_on_floor) {
			r_wish.y = 0.25f;
		} else if (p_on_floor && f0.z <= -58.0f && rel_z < -1.2f) {
			r_want_jump = true;
		}
	}
	// Stage 4: FinalDeck — jump turnstile at Z=-73.0, smash 3-crate pyramid at Z=-79.6, cross Finish at Z=-84.0
	else {
		target_x = 0.0f;
		if (z < -70.2f && z > -73.4f && p_on_floor) {
			r_want_jump = true;
		}
	}

	float dx = target_x - p_pos.x;
	r_wish.x = CLAMP(dx * 1.15f, -1.0f, 1.0f);
	if (r_wish.length() > 1.0f) {
		r_wish = r_wish.normalized();
	}
}

} // namespace

// ===========================================================================
// Voltaire Dynamic Game Module Entrypoints
// ===========================================================================

extern "C" void voltaire_game_init(Window* p_root) {
	g_course = CourseState{};
	g_course.root = p_root;
	const char* auto_env = getenv("OBSTACLE3D_AUTOPLAY");
	g_course.autoplay = (auto_env && auto_env[0] != '\0' && auto_env[0] != '0');

	p_root->set_title("Skyline Sprint 3D - Voltaire Engine 3D Obstacle Course");

	// 1. 3D World Root + Clean Sky/Ambient Environment
	g_course.world_root = memnew(Node3D);
	g_course.world_root->set_name("ObstacleCourse3D");
	p_root->add_child(g_course.world_root);

	Ref<Environment> env;
	env.instantiate();
	env->set_background(Environment::BG_COLOR);
	env->set_bg_color(Color(0.08f, 0.12f, 0.20f, 1.0f));
	env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
	env->set_ambient_light_color(Color(0.60f, 0.70f, 0.86f, 1.0f));
	env->set_ambient_light_energy(0.78f);
	env->set_tonemapper(Environment::TONE_MAPPER_FILMIC);

	g_course.world_env = memnew(WorldEnvironment);
	g_course.world_env->set_name("WorldEnvironment");
	g_course.world_env->set_environment(env);
	g_course.world_root->add_child(g_course.world_env);

	// 2. Angled Directional Sun Light with smooth 4-cascade PCF shadows
	g_course.sun = memnew(Light3D(RSE::LIGHT_DIRECTIONAL));
	g_course.sun->set_name("SunDirectionalLight");
	g_course.sun->set_color(Color(1.0f, 0.97f, 0.90f, 1.0f));
	g_course.sun->set_param(Light3D::PARAM_ENERGY, 1.30f);
	g_course.sun->set_shadow(true);
	g_course.sun->set_directional_shadow_mode(Light3D::DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS);
	g_course.sun->set_blend_splits(true);
	g_course.sun->set_param(Light3D::PARAM_SHADOW_MAX_DISTANCE, 95.0f);
	g_course.sun->set_param(Light3D::PARAM_SHADOW_SPLIT_1_OFFSET, 0.12f);
	g_course.sun->set_param(Light3D::PARAM_SHADOW_SPLIT_2_OFFSET, 0.30f);
	g_course.sun->set_param(Light3D::PARAM_SHADOW_SPLIT_3_OFFSET, 0.60f);
	g_course.sun->set_param(Light3D::PARAM_SHADOW_BLUR, 1.15f);
	g_course.sun->look_at_from_position(Vector3(16.0f, 26.0f, 14.0f), Vector3(0.0f, 0.0f, -36.0f));
	g_course.world_root->add_child(g_course.sun);

	// Shared PBR Materials via `vltr::make_material_3d` + procedural deck grid texture
	Ref<StandardMaterial3D> mat_deck = vltr::make_material_3d(Color(0.24f, 0.30f, 0.40f, 1.0f), 0.60f, 0.14f);
	mat_deck->set_texture(StandardMaterial3D::TEXTURE_ALBEDO, create_course_deck_texture());
	mat_deck->set_uv1_scale(Vector3(5.0f, 5.0f, 1.0f));
	Ref<StandardMaterial3D> mat_step = vltr::make_material_3d(Color(0.28f, 0.39f, 0.54f, 1.0f), 0.50f, 0.14f);
	Ref<StandardMaterial3D> mat_ferry = vltr::make_material_3d(Color(0.35f, 0.30f, 0.58f, 1.0f), 0.45f, 0.20f);
	Ref<StandardMaterial3D> mat_hazard = vltr::make_material_3d(
		Color(0.95f, 0.26f, 0.30f, 1.0f), 0.32f, 0.18f, Color(0.62f, 0.08f, 0.12f, 1.0f), 1.25f);
	Ref<StandardMaterial3D> mat_bar = vltr::make_material_3d(
		Color(0.98f, 0.50f, 0.16f, 1.0f), 0.28f, 0.15f, Color(0.72f, 0.24f, 0.05f, 1.0f), 1.35f);
	Ref<StandardMaterial3D> mat_orb = vltr::make_material_3d(
		Color(1.0f, 0.84f, 0.24f, 1.0f), 0.20f, 0.55f, Color(0.70f, 0.48f, 0.06f, 1.0f), 1.45f);
	Ref<StandardMaterial3D> mat_crate = vltr::make_material_3d(Color(0.88f, 0.58f, 0.24f, 1.0f), 0.55f, 0.08f);
	Ref<StandardMaterial3D> mat_goal = vltr::make_material_3d(
		Color(0.26f, 0.96f, 0.62f, 1.0f), 0.24f, 0.30f, Color(0.12f, 0.62f, 0.36f, 1.0f), 1.75f);

	// 3. Stage 1 — Start Deck & 3 Well-Spaced Stepping Platforms (>= 2.8m clear air gaps)
	//    Note: StepPlatformB is MODE_ANIMATABLE so game.lua can smoothly glide it left & right!
	build_static_platform(g_course.world_root, "StartDeck",
		Vector3(0.0f, -0.50f, -3.0f), Vector3(7.6f, 1.0f, 10.0f), mat_deck);
	build_static_platform(g_course.world_root, "StepPlatformA",
		Vector3(0.0f, -0.05f, -13.2f), Vector3(4.8f, 0.8f, 4.8f), mat_step);
	g_course.step_b = build_static_platform(g_course.world_root, "StepPlatformB",
		Vector3(0.0f, 0.35f, -21.0f), Vector3(4.8f, 0.8f, 4.8f), mat_step,
		PhysicsBody3D::MODE_ANIMATABLE);
	build_static_platform(g_course.world_root, "StepPlatformC",
		Vector3(0.0f, 0.75f, -28.8f), Vector3(4.8f, 0.8f, 4.8f), mat_step);

	add_collectible_orb(g_course.world_root, Vector3(0.0f, 1.75f, -21.0f), mat_orb);

	// 4. Stage 2 — Mid Deck: Two Well-Spaced Sweeper Hazards & Checkpoint 1 (Z = -34.2 .. -52.2, top Y = 1.50)
	build_static_platform(g_course.world_root, "MidDeck",
		Vector3(0.0f, 1.00f, -43.2f), Vector3(7.4f, 1.0f, 18.0f), mat_deck);

	add_sweeper_hazard(g_course.world_root, "SweeperBeam1",
		Vector3(0.0f, 2.10f, -39.0f), Vector3(2.6f, 0.90f, 0.65f), 0, 2.10f, 1.95f, 0.0f, mat_hazard);
	add_sweeper_hazard(g_course.world_root, "LowJumpBar",
		Vector3(0.0f, 1.82f, -45.5f), Vector3(6.4f, 0.34f, 0.38f), 2, 1.10f, 1.65f, 0.6f, mat_bar);

	add_collectible_orb(g_course.world_root, Vector3(0.0f, 2.55f, -42.5f), mat_orb);
	add_checkpoint(g_course.world_root, 1, Vector3(0.0f, 1.50f, -50.0f), Vector3(0.0f, 2.85f, -50.0f));

	// 5. Stage 3 — Moving 3D Ferry Crossing (Z ~ -58.2, >= 2.85m clear air gap on both ends)
	add_moving_ferry(g_course.world_root, "MovingFerry1",
		Vector3(0.0f, 1.25f, -58.2f), Vector3(5.0f, 0.75f, 5.2f),
		Vector3(1.65f, 0.0f, 0.55f), 1.15f, 0.0f, mat_ferry);

	add_collectible_orb(g_course.world_root, Vector3(0.0f, 2.65f, -58.2f), mat_orb);

	// 6. Stage 4 — Continuous Unified Final Deck (Z = -64.2 .. -87.0, top Y = 1.75)
	build_static_platform(g_course.world_root, "FinalDeck",
		Vector3(0.0f, 1.25f, -75.6f), Vector3(7.6f, 1.0f, 22.8f), mat_deck);

	add_checkpoint(g_course.world_root, 2, Vector3(0.0f, 1.75f, -66.8f), Vector3(0.0f, 3.10f, -66.8f));

	// Central hub + two non-overlapping rotating turnstile arms (zero internal intersection flicker)
	g_course.spinner_pos = Vector3(0.0f, 2.22f, -73.0f);
	g_course.spinner_body = memnew(PhysicsBody3D(PhysicsBody3D::MODE_ANIMATABLE));
	g_course.spinner_body->set_name("TurnstileSpinner");
	g_course.spinner_body->set_position(g_course.spinner_pos);
	{
		CollisionShape3D* scs = memnew(CollisionShape3D);
		Ref<Shape3D> sbox = memnew(Shape3D(Shape3D::SHAPE_BOX));
		sbox->set_size(Vector3(g_course.spinner_half_len * 2.0f, 0.38f, 0.40f));
		scs->set_shape(sbox);
		g_course.spinner_body->add_child(scs);

		vltr::spawn_cylinder_3d(g_course.spinner_body, "SpinnerHub",
			0.34f, 0.38f, 0.92f, mat_step, Vector3(0.0f, -0.08f, 0.0f), 24);
		vltr::spawn_box_3d(g_course.spinner_body, "SpinnerArmLeft",
			Vector3(2.08f, 0.38f, 0.40f), mat_bar, Vector3(-1.38f, 0.0f, 0.0f));
		vltr::spawn_box_3d(g_course.spinner_body, "SpinnerArmRight",
			Vector3(2.08f, 0.38f, 0.40f), mat_bar, Vector3(1.38f, 0.0f, 0.0f));
	}
	g_course.world_root->add_child(g_course.spinner_body);

	add_collectible_orb(g_course.world_root, Vector3(0.0f, 2.85f, -76.5f), mat_orb);

	// Clean 3-Crate Pyramid to smash through before the Finish Arch
	add_rigid_crate(g_course.world_root, Vector3(-0.56f, 2.25f, -79.6f), mat_crate);
	add_rigid_crate(g_course.world_root, Vector3(0.56f, 2.25f, -79.6f), mat_crate);
	add_rigid_crate(g_course.world_root, Vector3(0.0f, 3.22f, -79.6f), mat_crate);

	// Finish Arch & Goal Ring at Z = GOAL_Z (-84.0) using cylinder, cone, torus, 3D text & spotlight primitives
	{
		Node3D* arch = memnew(Node3D);
		arch->set_name("FinishArch");
		arch->set_position(Vector3(0.0f, 1.75f, GOAL_Z));
		g_course.world_root->add_child(arch);

		Ref<StandardMaterial3D> pillar_mat = vltr::make_material_3d(Color(0.86f, 0.91f, 0.97f, 1.0f), 0.35f, 0.35f);
		vltr::spawn_cylinder_3d(arch, "LeftGoalPillar", 0.24f, 0.28f, 3.90f, pillar_mat, Vector3(-2.35f, 1.85f, 0.0f), 24);
		vltr::spawn_cone_3d(arch, "LeftGoalCone", 0.38f, 0.65f, mat_goal, Vector3(-2.35f, 4.12f, 0.0f), 24);
		vltr::spawn_cylinder_3d(arch, "RightGoalPillar", 0.24f, 0.28f, 3.90f, pillar_mat, Vector3(2.35f, 1.85f, 0.0f), 24);
		vltr::spawn_cone_3d(arch, "RightGoalCone", 0.38f, 0.65f, mat_goal, Vector3(2.35f, 4.12f, 0.0f), 24);
		vltr::spawn_box_3d(arch, "TopGoalBeam", Vector3(5.30f, 0.48f, 0.58f), mat_goal, Vector3(0.0f, 3.99f, 0.0f));
		vltr::spawn_box_3d(arch, "FinishPad", Vector3(4.10f, 0.26f, 1.90f), mat_goal, Vector3(0.0f, 0.03f, 0.0f));

		MeshInstance3D* portal_ring = vltr::spawn_torus_3d(
			arch, "GoalPortalTorus", 1.00f, 1.34f, mat_goal, Vector3(0.0f, 2.05f, 0.0f), 32, 16);
		portal_ring->set_rotation(Vector3(Math::PI * 0.5f, 0.0f, 0.0f));
		g_course.goal_ring = portal_ring;

		Ref<PrimitiveMesh> finish_txt = memnew(PrimitiveMesh(PrimitiveMesh::MESH_TEXT));
		finish_txt->set_text("FINISH");
		finish_txt->set_pixel_size(0.020f);
		finish_txt->set_depth(0.14f);
		vltr::attach_mesh_3d(arch, "FinishTitle3D", finish_txt, mat_goal, Vector3(0.0f, 4.62f, 0.0f));

		vltr::spawn_spot_light_3d(arch, "FinishSpotLight",
			Vector3(0.0f, 5.8f, 3.8f), Vector3(0.0f, 1.6f, 0.0f),
			Color(0.28f, 1.0f, 0.66f, 1.0f), 2.8f, 18.0f, 42.0f, true);
	}

	// 7. Player Character (PhysicsBody3D::MODE_CHARACTER + Capsule Collider + 3D Runner Rig + Raycast Shadow)
	g_course.player = memnew(PhysicsBody3D(PhysicsBody3D::MODE_CHARACTER));
	g_course.player->set_name("RunnerCharacter3D");
	g_course.player->set_position(g_course.spawn_point);
	g_course.player->set_floor_snap_length(0.32f);

	{
		CollisionShape3D* pcs = memnew(CollisionShape3D);
		Ref<Shape3D> cap_shape = memnew(Shape3D(Shape3D::SHAPE_CAPSULE));
		cap_shape->set_radius(0.42f);
		cap_shape->set_height(1.70f);
		pcs->set_shape(cap_shape);
		g_course.player->add_child(pcs);

		g_course.player_visual = memnew(Node3D);
		g_course.player_visual->set_name("RunnerVisualRig");
		g_course.player->add_child(g_course.player_visual);

		g_course.player_body_mat = vltr::make_material_3d(
			Color(0.16f, 0.84f, 0.98f, 1.0f), 0.28f, 0.22f, Color(0.04f, 0.28f, 0.42f, 1.0f), 1.0f);
		Ref<StandardMaterial3D> visor_mat = vltr::make_material_3d(
			Color(1.0f, 0.92f, 0.35f, 1.0f), 0.18f, 0.55f, Color(0.70f, 0.54f, 0.10f, 1.0f), 1.35f);
		Ref<StandardMaterial3D> pack_mat = vltr::make_material_3d(Color(0.92f, 0.95f, 1.0f, 1.0f), 0.35f, 0.28f);

		vltr::spawn_capsule_3d(g_course.player_visual, "Torso", 0.38f, 1.35f, g_course.player_body_mat, Vector3(0.0f, -0.10f, 0.0f));
		vltr::spawn_sphere_3d(g_course.player_visual, "Head", 0.30f, pack_mat, Vector3(0.0f, 0.62f, 0.0f));
		vltr::spawn_box_3d(g_course.player_visual, "Visor",
			Vector3(0.40f, 0.16f, 0.18f), visor_mat, Vector3(0.0f, 0.64f, -0.22f));
		vltr::spawn_box_3d(g_course.player_visual, "Jetpack",
			Vector3(0.42f, 0.52f, 0.24f), pack_mat, Vector3(0.0f, 0.02f, 0.30f));
	}
	g_course.world_root->add_child(g_course.player);
	g_course.player_h = vltr_node_find(VLTR_NULL_NODE, "ObstacleCourse3D/RunnerCharacter3D");

	Ref<StandardMaterial3D> reticle_mat = vltr::make_material_3d(
		Color(0.22f, 0.90f, 1.0f, 0.62f), 0.25f, 0.2f, Color(0.12f, 0.72f, 0.92f, 1.0f), 1.35f);
	reticle_mat->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	g_course.drop_shadow = vltr::spawn_torus_3d(
		g_course.world_root, "RunnerLandingRing", 0.34f, 0.44f, reticle_mat,
		Vector3(g_course.spawn_point.x, 0.04f, g_course.spawn_point.z), 24, 10);
	g_course.drop_shadow->set_cast_shadows_setting(RenderInstance3D::SHADOW_CASTING_SETTING_OFF);
	g_course.drop_shadow->set_visible(false);

	// 8. Smooth Follow 3D Perspective Camera (near=0.35, far=180 for high depth-buffer precision at range)
	g_course.camera = memnew(Camera3D);
	g_course.camera->set_name("FollowCamera3D");
	g_course.camera->set_perspective(60.0f, 0.35f, 180.0f);
	g_course.camera->look_at_from_position(g_course.cam_pos, g_course.cam_look);
	g_course.camera->make_current();
	g_course.world_root->add_child(g_course.camera);

	// 9. 2D CanvasItem HUD Overlay
	g_course.hud = memnew(Node2D);
	g_course.hud->set_name("CourseHud2D");
	g_course.hud->set_z_index(20);
	g_course.hud->draw_callback = &draw_hud_overlay;
	g_course.hud->set_input_callback(&on_hud_input, &g_course);
	p_root->add_child(g_course.hud);
	g_course.hud->queue_redraw();
}

extern "C" void voltaire_game_process(double p_delta) {
	g_course.frames++;
	float dt = static_cast<float>(CLAMP(p_delta, 0.0, 0.05));
	g_course.elapsed_time += dt;
	if (!g_course.course_completed) {
		g_course.run_time += dt;
	}
	if (g_course.hurt_flash > 0.0f) {
		g_course.hurt_flash = MAX(0.0f, g_course.hurt_flash - dt);
	}
	if (g_course.checkpoint_banner_timer > 0.0f) {
		g_course.checkpoint_banner_timer = MAX(0.0f, g_course.checkpoint_banner_timer - dt);
	}

	// Bob floating collectible energy orbs + spin goal portal ring
	for (int i = 0; i < g_course.orbs.size(); i++) {
		CollectibleOrb& orb = g_course.orbs.write[i];
		if (!orb.collected && orb.visual && orb.visual->is_inside_tree()) {
			float bob = 0.14f * std::sin(static_cast<float>(g_course.elapsed_time * 2.8) + orb.phase);
			orb.visual->set_position(orb.base_pos + Vector3(0.0f, bob, 0.0f));
		}
	}
	if (g_course.goal_ring && g_course.goal_ring->is_inside_tree()) {
		g_course.goal_ring->set_rotation(Vector3(
			Math::PI * 0.5f, 0.0f, static_cast<float>(g_course.elapsed_time * 1.2)));
	}

	// Camera orbit keys (Q / E) and smooth damped 3rd-person follow
	if (Input::is_initialized()) {
		if (Input::is_key_pressed(Key::Q)) {
			g_course.cam_yaw_offset += 1.6f * dt;
		}
		if (Input::is_key_pressed(Key::E)) {
			g_course.cam_yaw_offset -= 1.6f * dt;
		}
	}
	if (g_course.player && g_course.camera && g_course.camera->is_inside_tree()) {
		Vector3 ppos = g_course.player->get_global_position();
		float yaw = g_course.cam_yaw_offset;
		float cp = std::cos(g_course.cam_pitch_angle);
		float sp = std::sin(g_course.cam_pitch_angle);
		Vector3 offset(
			std::sin(yaw) * cp * g_course.cam_distance,
			sp * g_course.cam_distance,
			std::cos(yaw) * cp * g_course.cam_distance);
		Vector3 desired_cam = ppos + offset;
		Vector3 desired_look = ppos + Vector3(-std::sin(yaw) * 2.4f, 0.85f, -std::cos(yaw) * 2.4f);

		float follow_lerp = 1.0f - std::exp(-9.5f * dt);
		g_course.cam_pos = g_course.cam_pos.lerp(desired_cam, follow_lerp);
		g_course.cam_look = g_course.cam_look.lerp(desired_look, follow_lerp);
		g_course.camera->look_at_from_position(g_course.cam_pos, g_course.cam_look);
	}

	if (g_course.hud && g_course.hud->is_inside_tree()) {
		g_course.hud->queue_redraw();
	}
}

extern "C" void voltaire_game_physics_process(double p_delta) {
	g_course.physics_frames++;
	float dt = static_cast<float>(CLAMP(p_delta, 0.001, 0.05));
	g_course.phys_elapsed += dt;
	float t = static_cast<float>(g_course.phys_elapsed);

	// 1. Step kinematic sweeping hazard beams
	for (int i = 0; i < g_course.sweepers.size(); i++) {
		SweeperHazard& hz = g_course.sweepers.write[i];
		if (!hz.body || !hz.body->is_inside_tree()) {
			continue;
		}
		Vector3 p = hz.base_pos;
		float wave = std::sin(t * hz.speed + hz.phase) * hz.amplitude;
		if (hz.axis == 0) {
			p.x += wave;
		} else {
			p.z += wave;
		}
		hz.body->set_global_position(p);
	}

	// 2. Step kinematic moving 3D ferry platform & record delta for passenger carry
	for (int i = 0; i < g_course.platforms.size(); i++) {
		MovingPlatform& mp = g_course.platforms.write[i];
		if (!mp.body || !mp.body->is_inside_tree()) {
			continue;
		}
		float s = std::sin(t * mp.speed + mp.phase);
		float c = std::cos(t * mp.speed + mp.phase);
		Vector3 next_pos = mp.base_pos + Vector3(mp.amplitude.x * s, mp.amplitude.y * s, mp.amplitude.z * c);
		mp.frame_delta = next_pos - mp.prev_pos;
		mp.prev_pos = next_pos;
		mp.body->set_global_position(next_pos);
	}

	// 3. Step rotating turnstile spinner
	if (g_course.spinner_body && g_course.spinner_body->is_inside_tree()) {
		g_course.spinner_angle = t * 1.45f;
		g_course.spinner_body->set_rotation(Vector3(0.0f, g_course.spinner_angle, 0.0f));
	}

	if (!g_course.player || !g_course.player->is_inside_tree()) {
		return;
	}

	// Flush pending Node3D transform changes to Jolt before character collision queries
	SceneTree::flush_transform_notifications();

	// 4. Carry player along moving ferry platform when standing on top of it
	Vector3 ppos = g_course.player->get_global_position();
	bool on_floor = g_course.player->is_on_floor();
	if (on_floor) {
		for (int i = 0; i < g_course.platforms.size(); i++) {
			const MovingPlatform& mp = g_course.platforms[i];
			Vector3 rel = ppos - mp.prev_pos;
			if (std::abs(rel.x) <= mp.half_extents.x + 0.45f &&
				std::abs(rel.z) <= mp.half_extents.z + 0.45f &&
				rel.y >= mp.half_extents.y + 0.40f && rel.y <= mp.half_extents.y + 1.35f) {
				ppos += mp.frame_delta;
				g_course.player->set_global_position(ppos);
				break;
			}
		}
	}

	// 5. Gather 3D character movement & jump input
	if (on_floor) {
		g_course.coyote_timer = 0.13f;
	} else {
		g_course.coyote_timer = MAX(0.0f, g_course.coyote_timer - dt);
	}
	if (g_course.jump_buffer_timer > 0.0f) {
		g_course.jump_buffer_timer = MAX(0.0f, g_course.jump_buffer_timer - dt);
	}

	Vector2 wish_input;
	bool manual_jump = false;
	if (!g_course.course_completed && Input::is_initialized()) {
		if (Input::is_key_pressed(Key::LEFT) || Input::is_key_pressed(Key::A)) {
			wish_input.x -= 1.0f;
		}
		if (Input::is_key_pressed(Key::RIGHT) || Input::is_key_pressed(Key::D)) {
			wish_input.x += 1.0f;
		}
		if (Input::is_key_pressed(Key::UP) || Input::is_key_pressed(Key::W)) {
			wish_input.y -= 1.0f;
		}
		if (Input::is_key_pressed(Key::DOWN) || Input::is_key_pressed(Key::S)) {
			wish_input.y += 1.0f;
		}
		if (Input::is_key_pressed(Key::SPACE)) {
			manual_jump = true;
		}
	}

	bool ai_jump = false;
	if (!g_course.course_completed && g_course.autoplay && wish_input.length_squared() == 0.0f && !manual_jump) {
		compute_autoplay_controls(ppos, on_floor, wish_input, ai_jump);
	}
	if (wish_input.length_squared() > 1.0f) {
		wish_input = wish_input.normalized();
	}

	// Rotate input relative to camera yaw offset
	float cy = std::cos(g_course.cam_yaw_offset);
	float sy = std::sin(g_course.cam_yaw_offset);
	Vector3 wish_dir(
		wish_input.x * cy + wish_input.y * sy,
		0.0f,
		-wish_input.x * sy + wish_input.y * cy);

	Vector3 vel = g_course.player->get_velocity();
	Vector3 horiz_vel(vel.x, 0.0f, vel.z);
	Vector3 target_horiz = wish_dir * MOVE_SPEED;
	float accel = on_floor ? GROUND_ACCEL : AIR_ACCEL;
	horiz_vel = horiz_vel.move_toward(target_horiz, accel * dt);
	vel.x = horiz_vel.x;
	vel.z = horiz_vel.z;

	if (!on_floor) {
		vel.y -= GRAVITY_3D * dt;
	} else if (vel.y < 0.0f) {
		vel.y = -0.5f;
	}

	bool want_jump = (g_course.jump_buffer_timer > 0.0f) || (manual_jump && on_floor) || ai_jump;
	if (want_jump && g_course.coyote_timer > 0.0f && !g_course.course_completed) {
		vel.y = JUMP_SPEED;
		g_course.coyote_timer = 0.0f;
		g_course.jump_buffer_timer = 0.0f;
		g_course.jumps++;
		if (!g_course.autoplay && !vltr_is_editor_preview()) {
			vltr_audio_play_tone(VLTR_WAVE_SQUARE, 250.0f, 560.0f, 0.11f, 0.20f);
		}
	}

	g_course.player->set_velocity(vel);
	g_course.player->move_and_slide();

	// Orient visual character rig toward horizontal travel direction with slight bank tilt
	if (g_course.player_visual && horiz_vel.length_squared() > 0.25f) {
		float desired_yaw = std::atan2(-horiz_vel.x, -horiz_vel.z);
		float diff = std::remainder(desired_yaw - g_course.player_facing_yaw, Math::TAU);
		g_course.player_facing_yaw += diff * CLAMP(14.0f * dt, 0.0f, 1.0f);
		float pitch_lean = CLAMP(-horiz_vel.length() / MOVE_SPEED * 0.12f, -0.14f, 0.14f);
		g_course.player_visual->set_rotation(Vector3(pitch_lean, g_course.player_facing_yaw, 0.0f));
	}

	ppos = g_course.player->get_global_position();
	if (ppos.z < g_course.furthest_neg_z) {
		g_course.furthest_neg_z = ppos.z;
	}

	// Project airborne jump-landing ring onto decks & moving ferries below via Jolt 3D raycast
	if (g_course.drop_shadow && g_course.drop_shadow->is_inside_tree()) {
		VltrRaycastHit3D hit;
		bool grounded_now = g_course.player->is_on_floor();
		if (!grounded_now &&
			vltr_physics3d_raycast(ppos.x, ppos.y, ppos.z, ppos.x, ppos.y - 12.0f, ppos.z,
				0xFFFFFFFFu, g_course.player_h, &hit) &&
			hit.distance >= 1.12f) {
			float s = CLAMP(1.0f - (hit.distance - 0.85f) * 0.08f, 0.40f, 1.0f);
			g_course.drop_shadow->set_visible(true);
			g_course.drop_shadow->set_global_position(
				Vector3(hit.position[0], hit.position[1] + 0.04f, hit.position[2]));
			g_course.drop_shadow->set_scale(Vector3(s, 0.35f, s));
		} else {
			g_course.drop_shadow->set_visible(false);
		}
	}

	// 6. Push dynamic Jolt 3D rigid crates on contact & track crate motion
	for (int i = 0; i < g_course.crates.size(); i++) {
		PhysicsBody3D* c = g_course.crates[i].body;
		if (!c || !c->is_inside_tree()) {
			continue;
		}
		Vector3 cpos = c->get_global_position();
		if (cpos.distance_to(g_course.crates[i].spawn_pos) > 0.25f) {
			g_course.crates.write[i].disturbed = true;
		}
		Vector3 delta_c = cpos - ppos;
		if (delta_c.length() < 1.35f) {
			float side_kick = (std::abs(delta_c.x) < 0.25f) ? ((i % 2 == 0) ? -0.55f : 0.55f) : delta_c.x * 1.4f;
			Vector3 push_dir = Vector3(side_kick, 0.42f, MIN(delta_c.z, -0.35f)).normalized();
			c->apply_central_impulse(push_dir * (52.0f * dt));
		}
	}

	// 7. Check sweeper beam & turnstile blade hazard hits
	if (!g_course.course_completed) {
		for (int i = 0; i < g_course.sweepers.size(); i++) {
			const SweeperHazard& hz = g_course.sweepers[i];
			if (!hz.body) {
				continue;
			}
			Vector3 d = (ppos - hz.body->get_global_position()).abs();
			if (d.x < hz.half_extents.x + 0.36f &&
				d.y < hz.half_extents.y + 0.72f &&
				d.z < hz.half_extents.z + 0.36f) {
				respawn_at_checkpoint(true);
				return;
			}
		}

		// Turnstile blade oriented box distance check
		if (g_course.spinner_body) {
			Vector3 rel = ppos - g_course.spinner_pos;
			if (std::abs(rel.y) < 0.92f) {
				float ca = std::cos(-g_course.spinner_angle);
				float sa = std::sin(-g_course.spinner_angle);
				float lx = std::abs(rel.x * ca + rel.z * sa);
				float lz = std::abs(-rel.x * sa + rel.z * ca);
				if (lx < g_course.spinner_half_len + 0.34f && lz < 0.20f + 0.34f && lx > 0.50f) {
					respawn_at_checkpoint(true);
					return;
				}
			}
		}

		// Fall into abyss check
		if (ppos.y < FALL_LIMIT_Y) {
			respawn_at_checkpoint(false);
			return;
		}
	}

	// 8. Check collectible 3D energy orbs
	for (int i = 0; i < g_course.orbs.size(); i++) {
		CollectibleOrb& orb = g_course.orbs.write[i];
		if (!orb.collected && orb.visual && ppos.distance_to(orb.base_pos) < 1.35f) {
			orb.collected = true;
			orb.visual->set_visible(false);
			g_course.orbs_collected++;
			if (!g_course.autoplay && !vltr_is_editor_preview()) {
				vltr_audio_play_tone(VLTR_WAVE_SINE, 620.0f + g_course.orbs_collected * 80.0f,
					960.0f + g_course.orbs_collected * 100.0f, 0.14f, 0.25f);
			}
		}
	}

	// 9. Check checkpoints (live StandardMaterial3D cyan -> emerald green transition!)
	for (int i = 0; i < g_course.checkpoints.size(); i++) {
		CheckpointPad& cp = g_course.checkpoints.write[i];
		if (!cp.activated && ppos.z <= cp.pos.z + 0.9f && std::abs(ppos.x - cp.pos.x) < 2.6f &&
			std::abs(ppos.y - cp.pos.y) < 2.4f) {
			cp.activated = true;
			g_course.spawn_point = cp.respawn_pos;
			g_course.checkpoints_reached++;
			g_course.checkpoint_banner_timer = 1.8f;
			if (cp.pad_mat.is_valid()) {
				cp.pad_mat->set_albedo(Color(0.22f, 0.96f, 0.54f, 1.0f));
				cp.pad_mat->set_emission(Color(0.10f, 0.62f, 0.32f, 1.0f));
			}
			if (cp.beacon_light) {
				cp.beacon_light->set_color(Color(0.25f, 1.0f, 0.58f, 1.0f));
			}
			if (!g_course.autoplay && !vltr_is_editor_preview()) {
				vltr_audio_play_tone(VLTR_WAVE_TRIANGLE, 440.0f, 880.0f, 0.20f, 0.26f);
			}
		}
	}

	// 10. Check Finish Portal!
	if (!g_course.course_completed && ppos.z <= GOAL_Z + 1.15f &&
		std::abs(ppos.x) < 2.4f && ppos.y > 1.5f) {
		g_course.course_completed = true;
		g_course.finish_time = g_course.run_time;
		if (!g_course.autoplay && !vltr_is_editor_preview()) {
			vltr_audio_play_tone(VLTR_WAVE_SINE, 523.25f, 1046.5f, 0.32f, 0.30f);
		}
	}
}

extern "C" void voltaire_game_shutdown() {
	const char* report_path = getenv("OBSTACLE3D_REPORT_FILE");
	if (!report_path || report_path[0] == '\0') {
		return;
	}
	FILE* f = fopen(report_path, "w");
	if (!f) {
		return;
	}
	int disturbed_crates = 0;
	for (int i = 0; i < g_course.crates.size(); i++) {
		if (g_course.crates[i].disturbed) {
			disturbed_crates++;
		}
	}
	fprintf(f, "frames=%d\n", g_course.frames);
	fprintf(f, "physics_frames=%d\n", g_course.physics_frames);
	fprintf(f, "camera_current=%d\n", (g_course.camera && g_course.camera->is_current()) ? 1 : 0);
	fprintf(f, "jumps=%d\n", g_course.jumps);
	fprintf(f, "orbs_collected=%d\n", g_course.orbs_collected);
	fprintf(f, "orbs_total=%d\n", static_cast<int>(g_course.orbs.size()));
	fprintf(f, "checkpoints_reached=%d\n", g_course.checkpoints_reached);
	fprintf(f, "crates_disturbed=%d\n", disturbed_crates);
	fprintf(f, "respawns=%d\n", g_course.respawns);
	fprintf(f, "furthest_neg_z=%.2f\n", g_course.furthest_neg_z);
	fprintf(f, "course_completed=%d\n", g_course.course_completed ? 1 : 0);
	fprintf(f, "finish_time=%.2f\n", g_course.finish_time);
	fclose(f);
}

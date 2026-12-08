// Skyline Sprint 3D - Voltaire Engine 3D Obstacle Course Example
// Demonstrates:
//   1. Real 3D Forward+ rendering (Camera3D, WorldEnvironment, Directional + Omni Light3D)
//   2. Procedural 3D meshes & live PBR materials (MeshInstance3D, PrimitiveMesh, StandardMaterial3D)
//   3. Jolt 3D character physics (PhysicsBody3D::MODE_CHARACTER + move_and_slide() + coyote jump)
//   4. Kinematic 3D moving ferry platforms, sweeping beams & rotating turnstile hazards
//   5. Dynamic Jolt 3D rigid-body physics crates (PhysicsBody3D::MODE_RIGID)
//   6. Checkpoints with live runtime material color/emission transitions + floating 3D collectibles
//   7. Simultaneous 2D CanvasItem HUD overlay on top of the 3D viewport

#include "core/typedefs.h"
#include "core/os/memory.h"
#include "core/os/os.h"
#include "core/io/file_access.h"
#include "core/math/vector2.h"
#include "core/string/ustring.h"
#include "servers/display/display_server.h"
#include "scene/main/scene_tree.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

constexpr float GRAVITY_3D = 26.0f;
constexpr float JUMP_SPEED = 9.8f;
constexpr float MOVE_SPEED = 8.2f;
constexpr float GROUND_ACCEL = 42.0f;
constexpr float AIR_ACCEL = 18.0f;
constexpr float FALL_LIMIT_Y = -5.5f;
constexpr float START_Z = 0.0f;
constexpr float GOAL_Z = -106.0f;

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
	float speed = 1.3f;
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
	Node3D* player_visual = nullptr;
	Ref<StandardMaterial3D> player_body_mat;

	PhysicsBody3D* spinner_body = nullptr;
	Vector3 spinner_pos = Vector3(0.0f, 3.05f, -89.5f);
	float spinner_half_len = 2.65f;
	float spinner_angle = 0.0f;

	Node3D* goal_ring = nullptr;
	Vector3 goal_pos = Vector3(0.0f, 3.9f, GOAL_Z);

	Vector<SweeperHazard> sweepers;
	Vector<MovingPlatform> platforms;
	Vector<CheckpointPad> checkpoints;
	Vector<CollectibleOrb> orbs;
	Vector<RigidCrateEntry> crates;

	Vector3 spawn_point = Vector3(0.0f, 1.35f, START_Z);
	Vector3 cam_pos = Vector3(0.0f, 5.2f, 6.8f);
	Vector3 cam_look = Vector3(0.0f, 1.2f, -4.0f);
	float cam_yaw_offset = 0.0f;
	float player_facing_yaw = 0.0f;
	float coyote_timer = 0.0f;
	float jump_buffer_timer = 0.0f;
	float hurt_flash = 0.0f;
	float checkpoint_banner_timer = 0.0f;

	double elapsed_time = 0.0;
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

static Ref<StandardMaterial3D> make_pbr_material(const Color& p_albedo, float p_roughness = 0.45f,
	float p_metallic = 0.10f, const Color& p_emission = Color(0, 0, 0, 1), float p_emission_energy = 1.0f) {
	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	mat->set_albedo(p_albedo);
	mat->set_roughness(p_roughness);
	mat->set_metallic(p_metallic);
	if (p_emission.r > 0.0f || p_emission.g > 0.0f || p_emission.b > 0.0f) {
		mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
		mat->set_emission(p_emission);
		mat->set_emission_energy_multiplier(p_emission_energy);
	}
	return mat;
}

static MeshInstance3D* add_box_mesh(Node* p_parent, const char* p_name, const Vector3& p_size,
	const Ref<StandardMaterial3D>& p_mat, const Vector3& p_local_pos = Vector3()) {
	MeshInstance3D* mi = memnew(MeshInstance3D);
	mi->set_name(p_name);
	mi->set_position(p_local_pos);
	Ref<PrimitiveMesh> box = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
	box->set_size(p_size);
	mi->set_mesh(box);
	if (p_mat.is_valid()) {
		mi->set_material_override(p_mat);
	}
	p_parent->add_child(mi);
	return mi;
}

static PhysicsBody3D* build_static_platform(Node* p_parent, const char* p_name,
	const Vector3& p_center, const Vector3& p_size, const Ref<StandardMaterial3D>& p_mat,
	const Ref<StandardMaterial3D>& p_trim_mat = Ref<StandardMaterial3D>()) {
	PhysicsBody3D* body = memnew(PhysicsBody3D(PhysicsBody3D::MODE_STATIC));
	body->set_name(p_name);
	body->set_position(p_center);

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> box_shape = memnew(Shape3D(Shape3D::SHAPE_BOX));
	box_shape->set_size(p_size);
	cs->set_shape(box_shape);
	body->add_child(cs);

	add_box_mesh(body, "PlatformMesh", p_size, p_mat);
	if (p_trim_mat.is_valid()) {
		// Subtle glowing edge guide strips along left & right sides of the platform
		float edge_w = 0.14f;
		float edge_h = 0.08f;
		add_box_mesh(body, "LeftTrim", Vector3(edge_w, edge_h, p_size.z), p_trim_mat,
			Vector3(-p_size.x * 0.5f + edge_w * 0.5f, p_size.y * 0.5f + edge_h * 0.5f, 0.0f));
		add_box_mesh(body, "RightTrim", Vector3(edge_w, edge_h, p_size.z), p_trim_mat,
			Vector3(p_size.x * 0.5f - edge_w * 0.5f, p_size.y * 0.5f + edge_h * 0.5f, 0.0f));
	}

	p_parent->add_child(body);
	return body;
}

static void add_checkpoint(Node* p_parent, int p_index, const Vector3& p_pad_pos, const Vector3& p_respawn) {
	CheckpointPad cp;
	cp.pos = p_pad_pos;
	cp.respawn_pos = p_respawn;
	cp.pad_mat = make_pbr_material(
		Color(0.14f, 0.76f, 0.98f, 1.0f), 0.25f, 0.2f, Color(0.08f, 0.45f, 0.72f, 1.0f), 1.4f);

	Node3D* holder = memnew(Node3D);
	holder->set_name(vformat("Checkpoint_%d", p_index));
	holder->set_position(p_pad_pos);
	p_parent->add_child(holder);

	add_box_mesh(holder, "PadVisual", Vector3(3.4f, 0.12f, 1.8f), cp.pad_mat);
	Ref<StandardMaterial3D> post_mat = make_pbr_material(Color(0.22f, 0.26f, 0.34f, 1.0f), 0.4f, 0.5f);
	add_box_mesh(holder, "LeftPillar", Vector3(0.22f, 2.2f, 0.22f), post_mat, Vector3(-1.85f, 1.1f, 0.0f));
	add_box_mesh(holder, "RightPillar", Vector3(0.22f, 2.2f, 0.22f), post_mat, Vector3(1.85f, 1.1f, 0.0f));
	add_box_mesh(holder, "LeftLamp", Vector3(0.36f, 0.36f, 0.36f), cp.pad_mat, Vector3(-1.85f, 2.3f, 0.0f));
	add_box_mesh(holder, "RightLamp", Vector3(0.36f, 0.36f, 0.36f), cp.pad_mat, Vector3(1.85f, 2.3f, 0.0f));

	Light3D* omni = memnew(Light3D(RSE::LIGHT_OMNI));
	omni->set_position(Vector3(0.0f, 1.8f, 0.0f));
	omni->set_color(Color(0.22f, 0.85f, 1.0f, 1.0f));
	omni->set_param(Light3D::PARAM_RANGE, 9.0f);
	omni->set_param(Light3D::PARAM_ENERGY, 1.8f);
	holder->add_child(omni);
	cp.beacon_light = omni;

	g_course.checkpoints.push_back(cp);
}

static void add_collectible_orb(Node* p_parent, const Vector3& p_pos, const Ref<StandardMaterial3D>& p_mat) {
	Node3D* holder = memnew(Node3D);
	holder->set_name("EnergyOrb");
	holder->set_position(p_pos);

	MeshInstance3D* ring = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> torus = memnew(PrimitiveMesh(PrimitiveMesh::MESH_TORUS));
	torus->set_inner_radius(0.22f);
	torus->set_outer_radius(0.42f);
	torus->set_rings(20);
	torus->set_ring_segments(12);
	ring->set_mesh(torus);
	ring->set_rotation(Vector3(Math::PI * 0.5f, 0.0f, 0.0f));
	ring->set_material_override(p_mat);
	holder->add_child(ring);

	MeshInstance3D* core = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> sphere = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
	sphere->set_radius(0.16f);
	sphere->set_height(0.32f);
	core->set_mesh(sphere);
	core->set_material_override(p_mat);
	holder->add_child(core);

	p_parent->add_child(holder);

	CollectibleOrb orb;
	orb.visual = holder;
	orb.base_pos = p_pos;
	orb.phase = static_cast<float>(g_course.orbs.size()) * 0.85f;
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

	add_box_mesh(body, "HazardMesh", p_size, p_mat);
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
	const Ref<StandardMaterial3D>& p_mat, const Ref<StandardMaterial3D>& p_trim) {
	PhysicsBody3D* body = memnew(PhysicsBody3D(PhysicsBody3D::MODE_ANIMATABLE));
	body->set_name(p_name);
	body->set_position(p_base_pos);

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_BOX));
	sh->set_size(p_size);
	cs->set_shape(sh);
	body->add_child(cs);

	add_box_mesh(body, "FerryMesh", p_size, p_mat);
	const float rim_w = 0.14f;
	const float rim_h = 0.08f;
	const float rim_y = p_size.y * 0.5f + rim_h * 0.5f;
	add_box_mesh(body, "FerryTrimLeft", Vector3(rim_w, rim_h, p_size.z), p_trim,
		Vector3(-p_size.x * 0.5f + rim_w * 0.5f, rim_y, 0.0f));
	add_box_mesh(body, "FerryTrimRight", Vector3(rim_w, rim_h, p_size.z), p_trim,
		Vector3(p_size.x * 0.5f - rim_w * 0.5f, rim_y, 0.0f));
	if (p_size.x > rim_w * 2.0f) {
		const float inner_x = p_size.x - rim_w * 2.0f;
		add_box_mesh(body, "FerryTrimFront", Vector3(inner_x, rim_h, rim_w), p_trim,
			Vector3(0.0f, rim_y, -p_size.z * 0.5f + rim_w * 0.5f));
		add_box_mesh(body, "FerryTrimBack", Vector3(inner_x, rim_h, rim_w), p_trim,
			Vector3(0.0f, rim_y, p_size.z * 0.5f - rim_w * 0.5f));
	}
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

	add_box_mesh(crate, "CrateMesh", Vector3(0.95f, 0.95f, 0.95f), p_mat);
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

	for (int i = 0; i < g_course.checkpoints.size(); i++) {
		CheckpointPad& cp = g_course.checkpoints.write[i];
		cp.activated = false;
		if (cp.pad_mat.is_valid()) {
			cp.pad_mat->set_albedo(Color(0.14f, 0.76f, 0.98f, 1.0f));
			cp.pad_mat->set_emission(Color(0.08f, 0.45f, 0.72f, 1.0f));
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
		Size2i sz = g_course.root->get_size();
		if (sz.x > 64 && sz.y > 64) {
			W = static_cast<float>(sz.x);
			H = static_cast<float>(sz.y);
		}
	}

	// Hurt flash vignette when clipped by a hazard
	if (g_course.hurt_flash > 0.0f) {
		p_item->draw_rect(Rect2(Point2(0, 0), Size2(W, H)),
			Color(0.95f, 0.18f, 0.22f, CLAMP(g_course.hurt_flash * 0.55f, 0.0f, 0.35f)));
	}

	// Top translucent HUD bar
	p_item->draw_rect(Rect2(Point2(18.0f, 12.0f), Size2(W - 36.0f, 50.0f)),
		Color(0.04f, 0.07f, 0.13f, 0.84f));

	// Course progress bar (0% at Z=0 -> 100% at Z=GOAL_Z)
	float cur_z = g_course.player ? g_course.player->get_global_position().z : 0.0f;
	float pct = CLAMP((START_Z - cur_z) / (START_Z - GOAL_Z), 0.0f, 1.0f);
	if (g_course.course_completed) {
		pct = 1.0f;
	}
	float bar_x = 340.0f;
	float bar_w = MIN(260.0f, MAX(120.0f, W * 0.23f));
	p_item->draw_rect(Rect2(Point2(bar_x, 28.0f), Size2(bar_w, 16.0f)), Color(0.13f, 0.17f, 0.24f, 1.0f));
	p_item->draw_rect(Rect2(Point2(bar_x + 2.0f, 30.0f), Size2((bar_w - 4.0f) * pct, 12.0f)),
		g_course.course_completed ? Color(0.25f, 0.96f, 0.58f, 1.0f) : Color(0.18f, 0.84f, 0.98f, 1.0f));

	Ref<Font> font = ThemeDB::is_initialized() ? ThemeDB::get_fallback_font() : Ref<Font>();
	if (!font.is_valid()) {
		return;
	}

	double shown_t = g_course.course_completed ? g_course.finish_time : g_course.run_time;
	char left_buf[128];
	snprintf(left_buf, sizeof(left_buf), "SKYLINE SPRINT 3D    TIME: %05.2fs", shown_t);
	p_item->draw_string(font.ptr(), Point2(32.0f, 43.0f), String::utf8(left_buf),
		HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 16, Color(0.93f, 0.97f, 1.0f, 1.0f));

	char stats_buf[180];
	snprintf(stats_buf, sizeof(stats_buf),
		"PROGRESS: %3d%%    ORBS: %d/%d    CHECKPOINT: %d/%d    FALLS: %d    [%s]",
		static_cast<int>(std::round(pct * 100.0f)),
		g_course.orbs_collected, static_cast<int>(g_course.orbs.size()),
		g_course.checkpoints_reached, static_cast<int>(g_course.checkpoints.size()),
		g_course.respawns, g_course.autoplay ? "AUTO-AI" : "MANUAL");
	p_item->draw_string(font.ptr(), Point2(bar_x + bar_w + 18.0f, 43.0f), String::utf8(stats_buf),
		HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 14, Color(0.80f, 0.92f, 1.0f, 0.96f));

	// Bottom controls legend strip
	p_item->draw_rect(Rect2(Point2(18.0f, H - 38.0f), Size2(W - 36.0f, 26.0f)),
		Color(0.04f, 0.07f, 0.13f, 0.72f));
	p_item->draw_string(font.ptr(), Point2(32.0f, H - 20.0f),
		String::utf8("WASD / Arrows: Move    SPACE: Jump    Q / E: Orbit Camera    R: Respawn    TAB: Toggle AI    ESC: Quit"),
		HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 13, Color(0.72f, 0.84f, 0.96f, 0.92f));

	if (g_course.checkpoint_banner_timer > 0.0f && !g_course.course_completed) {
		p_item->draw_rect(Rect2(Point2(W * 0.5f - 145.0f, 76.0f), Size2(290.0f, 36.0f)),
			Color(0.06f, 0.24f, 0.18f, 0.90f));
		p_item->draw_string(font.ptr(), Point2(W * 0.5f - 110.0f, 100.0f),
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
	r_wish = Vector2(0.0f, -1.0f); // Default: sprint down -Z
	r_want_jump = false;

	float target_x = 0.0f;
	const float z = p_pos.z;

	// Stage 1: Stepping stones at Z=-14.8 (X=0), Z=-21.9 (X=-1.4), Z=-29.0 (X=1.4), then Gauntlet (Z=-33.5..-55.5)
	if (z > -11.0f) {
		target_x = 0.0f;
		if (p_on_floor && z < -9.5f) {
			r_want_jump = true;
		}
	} else if (z > -18.2f) {
		target_x = (z < -15.4f) ? -1.4f : 0.0f;
		if (p_on_floor && z < -16.6f) {
			r_want_jump = true;
		}
	} else if (z > -25.3f) {
		target_x = (z < -22.5f) ? 1.4f : -1.4f;
		if (p_on_floor && z < -23.7f) {
			r_want_jump = true;
		}
	} else if (z > -32.4f) {
		target_x = (z < -29.6f) ? 0.0f : 1.4f;
		if (p_on_floor && z < -30.8f) {
			r_want_jump = true;
		}
	}
	// Stage 2: Sweeper gauntlet (Z = -33.5 .. -55.5)
	else if (z > -54.2f) {
		target_x = 0.0f;
		for (int i = 0; i < g_course.sweepers.size(); i++) {
			const SweeperHazard& hz = g_course.sweepers[i];
			if (!hz.body) {
				continue;
			}
			Vector3 hp = hz.body->get_global_position();
			float dz = p_pos.z - hp.z;
			if (dz > -1.0f && dz < 5.2f) {
				if (hz.axis == 0) {
					target_x = (hp.x >= 0.0f) ? -2.45f : 2.45f;
				} else if (hz.axis == 2 && p_on_floor && dz > 0.4f && dz < 2.8f) {
					r_want_jump = true;
				}
			}
		}
	}
	// Stage 3: Moving 3D ferry platforms (Ferry 0 at Z~-59.8, Ferry 1 at Z~-66.6, Deck at Z=-72.2)
	else if (z > -56.6f) {
		Vector3 f0 = g_course.platforms[0].body->get_global_position();
		target_x = CLAMP(f0.x, -1.9f, 1.9f);
		if (z < -53.8f && std::abs(f0.x - p_pos.x) > 1.20f) {
			r_wish.y = 0.25f;
		} else if (p_on_floor && z < -54.2f && std::abs(f0.x - p_pos.x) <= 1.20f) {
			r_want_jump = true;
		}
	} else if (z > -63.2f) {
		Vector3 f0 = g_course.platforms[0].body->get_global_position();
		Vector3 f1 = g_course.platforms[1].body->get_global_position();
		target_x = (std::abs(f0.x) < 1.5f) ? 0.0f : f0.x * 0.5f;
		if (z < -60.4f && (std::abs(p_pos.x - f1.x) > 1.45f || (p_pos.z - f1.z) > 5.7f)) {
			r_wish.y = 0.2f;
		} else if (p_on_floor && z < -60.8f) {
			target_x = f1.x;
			r_want_jump = true;
		}
	} else if (z > -71.8f) {
		Vector3 f1 = g_course.platforms[1].body->get_global_position();
		float rel_z = p_pos.z - f1.z;
		target_x = 0.0f;
		if (rel_z < -1.0f && f1.z > -66.9f && p_on_floor) {
			r_wish.y = 0.25f;
		} else if (p_on_floor && f1.z <= -66.9f && rel_z < -1.1f) {
			r_want_jump = true;
		}
	}
	// Stage 4: Final sprint — jump over turnstile spinner at Z=-89.5, grab side orb, smash crates, hit Finish!
	else {
		if (z < -90.6f && z > -93.6f) {
			target_x = -1.8f;
		} else {
			target_x = 0.0f;
		}
		if (z < -86.6f && z > -89.8f && p_on_floor) {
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

	// 1. 3D World Root + Atmospheric Sky/Ambient Environment
	g_course.world_root = memnew(Node3D);
	g_course.world_root->set_name("ObstacleCourse3D");
	p_root->add_child(g_course.world_root);

	Ref<Environment> env;
	env.instantiate();
	env->set_background(Environment::BG_COLOR);
	env->set_bg_color(Color(0.07f, 0.11f, 0.19f, 1.0f));
	env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
	env->set_ambient_light_color(Color(0.58f, 0.68f, 0.86f, 1.0f));
	env->set_ambient_light_energy(0.75f);
	env->set_tonemapper(Environment::TONE_MAPPER_FILMIC);

	g_course.world_env = memnew(WorldEnvironment);
	g_course.world_env->set_name("WorldEnvironment");
	g_course.world_env->set_environment(env);
	g_course.world_root->add_child(g_course.world_env);

	// 2. Angled Directional Sun Light
	g_course.sun = memnew(Light3D(RSE::LIGHT_DIRECTIONAL));
	g_course.sun->set_name("SunDirectionalLight");
	g_course.sun->set_color(Color(1.0f, 0.96f, 0.88f, 1.0f));
	g_course.sun->set_param(Light3D::PARAM_ENERGY, 1.35f);
	g_course.sun->look_at_from_position(Vector3(14.0f, 24.0f, 12.0f), Vector3(0.0f, 0.0f, -35.0f));
	g_course.world_root->add_child(g_course.sun);

	// Shared PBR Materials
	Ref<StandardMaterial3D> mat_deck = make_pbr_material(Color(0.18f, 0.23f, 0.31f, 1.0f), 0.55f, 0.15f);
	Ref<StandardMaterial3D> mat_stone = make_pbr_material(Color(0.24f, 0.34f, 0.48f, 1.0f), 0.45f, 0.15f);
	Ref<StandardMaterial3D> mat_trim_cyan = make_pbr_material(
		Color(0.16f, 0.82f, 0.98f, 1.0f), 0.25f, 0.2f, Color(0.06f, 0.42f, 0.62f, 1.0f), 1.1f);
	Ref<StandardMaterial3D> mat_ferry = make_pbr_material(Color(0.32f, 0.26f, 0.58f, 1.0f), 0.38f, 0.25f);
	Ref<StandardMaterial3D> mat_trim_violet = make_pbr_material(
		Color(0.72f, 0.46f, 1.0f, 1.0f), 0.25f, 0.2f, Color(0.38f, 0.18f, 0.68f, 1.0f), 1.2f);
	Ref<StandardMaterial3D> mat_hazard = make_pbr_material(
		Color(0.98f, 0.22f, 0.28f, 1.0f), 0.28f, 0.2f, Color(0.75f, 0.08f, 0.12f, 1.0f), 1.5f);
	Ref<StandardMaterial3D> mat_laser_bar = make_pbr_material(
		Color(1.0f, 0.48f, 0.14f, 1.0f), 0.22f, 0.15f, Color(0.85f, 0.28f, 0.05f, 1.0f), 1.8f);
	Ref<StandardMaterial3D> mat_orb = make_pbr_material(
		Color(1.0f, 0.84f, 0.20f, 1.0f), 0.18f, 0.65f, Color(0.75f, 0.52f, 0.06f, 1.0f), 1.6f);
	Ref<StandardMaterial3D> mat_crate_a = make_pbr_material(Color(0.94f, 0.58f, 0.18f, 1.0f), 0.50f, 0.10f);
	Ref<StandardMaterial3D> mat_crate_b = make_pbr_material(Color(0.28f, 0.74f, 0.95f, 1.0f), 0.42f, 0.15f);
	Ref<StandardMaterial3D> mat_gold_goal = make_pbr_material(
		Color(0.26f, 0.98f, 0.62f, 1.0f), 0.20f, 0.35f, Color(0.14f, 0.72f, 0.42f, 1.0f), 2.0f);

	// 3. Stage 1 — Start Deck & Ascending Stepping Platforms (matched to ~5.2m jump arc)
	build_static_platform(g_course.world_root, "StartDeck",
		Vector3(0.0f, -0.5f, -4.0f), Vector3(8.0f, 1.0f, 12.0f), mat_deck, mat_trim_cyan);
	build_static_platform(g_course.world_root, "StepPlatformA",
		Vector3(0.0f, 0.0f, -14.8f), Vector3(5.2f, 0.8f, 5.0f), mat_stone, mat_trim_cyan);
	build_static_platform(g_course.world_root, "StepPlatformB",
		Vector3(-1.4f, 0.50f, -21.9f), Vector3(5.2f, 0.8f, 5.0f), mat_stone, mat_trim_cyan);
	build_static_platform(g_course.world_root, "StepPlatformC",
		Vector3(1.4f, 1.00f, -29.0f), Vector3(5.2f, 0.8f, 5.0f), mat_stone, mat_trim_cyan);

	add_collectible_orb(g_course.world_root, Vector3(-1.4f, 1.95f, -21.9f), mat_orb);
	add_collectible_orb(g_course.world_root, Vector3(1.4f, 2.45f, -29.0f), mat_orb);

	// 4. Stage 2 — Sweeper Gauntlet & Checkpoint 1 (Z = -33.5 .. -55.5)
	build_static_platform(g_course.world_root, "GauntletDeck",
		Vector3(0.0f, 1.3f, -44.5f), Vector3(7.6f, 1.0f, 22.0f), mat_deck, mat_trim_cyan);

	add_sweeper_hazard(g_course.world_root, "SweeperBeam1",
		Vector3(0.0f, 2.45f, -38.0f), Vector3(2.8f, 0.95f, 0.70f), 0, 2.15f, 2.05f, 0.0f, mat_hazard);
	add_sweeper_hazard(g_course.world_root, "LowJumpLaser",
		Vector3(0.0f, 2.04f, -44.2f), Vector3(6.8f, 0.36f, 0.40f), 2, 1.35f, 1.75f, 0.6f, mat_laser_bar);
	add_sweeper_hazard(g_course.world_root, "SweeperBeam2",
		Vector3(0.0f, 2.45f, -49.8f), Vector3(2.8f, 0.95f, 0.70f), 0, 2.15f, 2.30f, 2.4f, mat_hazard);

	add_collectible_orb(g_course.world_root, Vector3(0.0f, 2.85f, -41.0f), mat_orb);
	add_collectible_orb(g_course.world_root, Vector3(0.0f, 2.85f, -47.0f), mat_orb);

	add_checkpoint(g_course.world_root, 1, Vector3(0.0f, 1.84f, -53.6f), Vector3(0.0f, 3.1f, -53.6f));

	// 5. Stage 3 — Moving 3D Ferry Platforms & Checkpoint 2
	add_moving_ferry(g_course.world_root, "MovingFerry1",
		Vector3(0.0f, 1.55f, -59.8f), Vector3(5.2f, 0.7f, 5.2f),
		Vector3(1.9f, 0.0f, 0.0f), 1.20f, 0.0f, mat_ferry, mat_trim_violet);
	add_moving_ferry(g_course.world_root, "MovingFerry2",
		Vector3(0.0f, 1.95f, -66.6f), Vector3(5.2f, 0.7f, 5.2f),
		Vector3(0.0f, 0.32f, 1.25f), 1.25f, 1.1f, mat_ferry, mat_trim_violet);

	add_collectible_orb(g_course.world_root, Vector3(0.0f, 3.30f, -66.6f), mat_orb);

	build_static_platform(g_course.world_root, "Checkpoint2Deck",
		Vector3(0.0f, 2.0f, -77.6f), Vector3(7.4f, 1.0f, 10.8f), mat_deck, mat_trim_cyan);
	add_checkpoint(g_course.world_root, 2, Vector3(0.0f, 2.54f, -80.4f), Vector3(0.0f, 3.8f, -80.4f));

	// 6. Stage 4 — Rotating Turnstile, Dynamic Jolt 3D Crates & Finish Portal
	build_static_platform(g_course.world_root, "FinalSprintDeck",
		Vector3(0.0f, 2.0f, -96.5f), Vector3(7.8f, 1.0f, 27.0f), mat_deck, mat_trim_cyan);

	// Central hub + rotating turnstile spinner bar
	g_course.spinner_pos = Vector3(0.0f, 2.95f, -89.5f);
	g_course.spinner_body = memnew(PhysicsBody3D(PhysicsBody3D::MODE_ANIMATABLE));
	g_course.spinner_body->set_name("TurnstileSpinner");
	g_course.spinner_body->set_position(g_course.spinner_pos);
	{
		CollisionShape3D* scs = memnew(CollisionShape3D);
		Ref<Shape3D> sbox = memnew(Shape3D(Shape3D::SHAPE_BOX));
		sbox->set_size(Vector3(g_course.spinner_half_len * 2.0f, 0.42f, 0.44f));
		scs->set_shape(sbox);
		g_course.spinner_body->add_child(scs);
		add_box_mesh(g_course.spinner_body, "SpinnerBlade",
			Vector3(g_course.spinner_half_len * 2.0f, 0.42f, 0.44f), mat_laser_bar);
		add_box_mesh(g_course.spinner_body, "SpinnerHub",
			Vector3(0.65f, 0.8f, 0.65f), mat_stone);
	}
	g_course.world_root->add_child(g_course.spinner_body);

	// Dynamic Jolt 3D Rigid Physics Crates to smash through!
	add_rigid_crate(g_course.world_root, Vector3(-1.1f, 3.1f, -96.5f), mat_crate_a);
	add_rigid_crate(g_course.world_root, Vector3(0.0f, 3.1f, -96.5f), mat_crate_b);
	add_rigid_crate(g_course.world_root, Vector3(1.1f, 3.1f, -96.5f), mat_crate_a);
	add_rigid_crate(g_course.world_root, Vector3(0.0f, 4.15f, -96.5f), mat_crate_b);

	add_collectible_orb(g_course.world_root, Vector3(0.0f, 3.65f, -85.5f), mat_orb);
	add_collectible_orb(g_course.world_root, Vector3(-1.8f, 3.65f, -93.0f), mat_orb);
	add_collectible_orb(g_course.world_root, Vector3(0.0f, 3.65f, -101.5f), mat_orb);

	// Finish Arch & Pulsing Goal Portal at Z = GOAL_Z
	{
		Node3D* arch = memnew(Node3D);
		arch->set_name("FinishArch");
		arch->set_position(Vector3(0.0f, 2.5f, GOAL_Z));
		g_course.world_root->add_child(arch);

		Ref<StandardMaterial3D> pillar_mat = make_pbr_material(Color(0.88f, 0.92f, 0.98f, 1.0f), 0.3f, 0.4f);
		add_box_mesh(arch, "LeftGoalPillar", Vector3(0.55f, 4.2f, 0.55f), pillar_mat, Vector3(-2.5f, 2.1f, 0.0f));
		add_box_mesh(arch, "RightGoalPillar", Vector3(0.55f, 4.2f, 0.55f), pillar_mat, Vector3(2.5f, 2.1f, 0.0f));
		add_box_mesh(arch, "TopGoalBeam", Vector3(5.8f, 0.55f, 0.65f), mat_gold_goal, Vector3(0.0f, 4.35f, 0.0f));
		add_box_mesh(arch, "FinishPad", Vector3(4.6f, 0.10f, 2.4f), mat_gold_goal, Vector3(0.0f, 0.05f, 0.0f));

		MeshInstance3D* portal_ring = memnew(MeshInstance3D);
		Ref<PrimitiveMesh> ptorus = memnew(PrimitiveMesh(PrimitiveMesh::MESH_TORUS));
		ptorus->set_inner_radius(1.05f);
		ptorus->set_outer_radius(1.42f);
		ptorus->set_rings(32);
		ptorus->set_ring_segments(16);
		portal_ring->set_mesh(ptorus);
		portal_ring->set_position(Vector3(0.0f, 2.1f, 0.0f));
		portal_ring->set_rotation(Vector3(Math::PI * 0.5f, 0.0f, 0.0f));
		portal_ring->set_material_override(mat_gold_goal);
		arch->add_child(portal_ring);
		g_course.goal_ring = portal_ring;

		Light3D* goal_light = memnew(Light3D(RSE::LIGHT_OMNI));
		goal_light->set_position(Vector3(0.0f, 2.4f, 0.5f));
		goal_light->set_color(Color(0.28f, 1.0f, 0.66f, 1.0f));
		goal_light->set_param(Light3D::PARAM_RANGE, 14.0f);
		goal_light->set_param(Light3D::PARAM_ENERGY, 2.6f);
		arch->add_child(goal_light);
	}

	// 7. Player Character (PhysicsBody3D::MODE_CHARACTER + Capsule Collider + 3D Runner Rig)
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

		g_course.player_body_mat = make_pbr_material(
			Color(0.16f, 0.84f, 0.98f, 1.0f), 0.25f, 0.25f, Color(0.04f, 0.30f, 0.45f, 1.0f), 1.0f);
		Ref<StandardMaterial3D> visor_mat = make_pbr_material(
			Color(1.0f, 0.92f, 0.35f, 1.0f), 0.15f, 0.6f, Color(0.75f, 0.58f, 0.10f, 1.0f), 1.5f);
		Ref<StandardMaterial3D> pack_mat = make_pbr_material(Color(0.92f, 0.95f, 1.0f, 1.0f), 0.35f, 0.3f);

		MeshInstance3D* torso = memnew(MeshInstance3D);
		Ref<PrimitiveMesh> cap_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_CAPSULE));
		cap_mesh->set_radius(0.38f);
		cap_mesh->set_height(1.35f);
		torso->set_mesh(cap_mesh);
		torso->set_position(Vector3(0.0f, -0.10f, 0.0f));
		torso->set_material_override(g_course.player_body_mat);
		g_course.player_visual->add_child(torso);

		MeshInstance3D* head = memnew(MeshInstance3D);
		Ref<PrimitiveMesh> head_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
		head_mesh->set_radius(0.30f);
		head_mesh->set_height(0.60f);
		head->set_mesh(head_mesh);
		head->set_position(Vector3(0.0f, 0.62f, 0.0f));
		head->set_material_override(pack_mat);
		g_course.player_visual->add_child(head);

		// Visor on the -Z front face so facing direction is unmistakable!
		add_box_mesh(g_course.player_visual, "Visor",
			Vector3(0.40f, 0.16f, 0.18f), visor_mat, Vector3(0.0f, 0.64f, -0.22f));
		add_box_mesh(g_course.player_visual, "Jetpack",
			Vector3(0.42f, 0.52f, 0.24f), pack_mat, Vector3(0.0f, 0.02f, 0.30f));
	}
	g_course.world_root->add_child(g_course.player);

	// 8. Smooth Follow 3D Perspective Camera
	g_course.camera = memnew(Camera3D);
	g_course.camera->set_name("FollowCamera3D");
	g_course.camera->set_perspective(66.0f, 0.1f, 300.0f);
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

	// Spin & bob floating collectible energy orbs + goal portal ring
	for (int i = 0; i < g_course.orbs.size(); i++) {
		CollectibleOrb& orb = g_course.orbs.write[i];
		if (!orb.collected && orb.visual && orb.visual->is_inside_tree()) {
			float bob = 0.16f * std::sin(static_cast<float>(g_course.elapsed_time * 3.2) + orb.phase);
			orb.visual->set_position(orb.base_pos + Vector3(0.0f, bob, 0.0f));
			orb.visual->set_rotation(Vector3(0.0f, static_cast<float>(g_course.elapsed_time * 2.4) + orb.phase, 0.0f));
		}
	}
	if (g_course.goal_ring && g_course.goal_ring->is_inside_tree()) {
		g_course.goal_ring->set_rotation(Vector3(
			Math::PI * 0.5f, 0.0f, static_cast<float>(g_course.elapsed_time * 1.4)));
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
		Vector3 offset(std::sin(yaw) * 7.6f, 4.3f, std::cos(yaw) * 7.6f);
		Vector3 desired_cam = ppos + offset;
		Vector3 desired_look = ppos + Vector3(-std::sin(yaw) * 2.8f, 0.85f, -std::cos(yaw) * 2.8f);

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
	float t = static_cast<float>(g_course.elapsed_time);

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

	// 2. Step kinematic moving 3D ferry platforms & record delta for passenger carry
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
		g_course.spinner_angle = t * 1.55f;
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
			if (std::abs(rel.y) < 0.95f) {
				float ca = std::cos(-g_course.spinner_angle);
				float sa = std::sin(-g_course.spinner_angle);
				float lx = std::abs(rel.x * ca + rel.z * sa);
				float lz = std::abs(-rel.x * sa + rel.z * ca);
				if (lx < g_course.spinner_half_len + 0.34f && lz < 0.24f + 0.34f && lx > 0.55f) {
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
				cp.pad_mat->set_emission(Color(0.12f, 0.72f, 0.36f, 1.0f));
			}
			if (cp.beacon_light) {
				cp.beacon_light->set_color(Color(0.25f, 1.0f, 0.58f, 1.0f));
			}
		}
	}

	// 10. Check Finish Portal!
	if (!g_course.course_completed && ppos.z <= GOAL_Z + 1.15f &&
		std::abs(ppos.x) < 2.4f && ppos.y > 1.8f) {
		g_course.course_completed = true;
		g_course.finish_time = g_course.run_time;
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

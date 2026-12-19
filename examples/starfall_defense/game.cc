// Starfall Defense - Example Voltaire C++ + .vscript Game Module
// Demonstrates:
//   1. GameModule dynamic plugin entrypoints (voltaire_game_init / process / physics_process / shutdown)
//   2. Custom C++ Node2D subclass (DefenderShip: _enter_tree, _ready, _process, _physics_process, input, _exit_tree)
//   3. Procedural pixel-art ImageTexture + Sprite2D rendering
//   4. Zero-subclass Node callbacks (set_ready_callback, set_process_callback, set_input_callback, draw_callback)
//   5. Declarative .vscript behaviors (res://laser.vscript, res://drone.vscript, and inline spark scripts)
//   6. Real 2D GodotPhysicsServer2D rigid-body meteors, static walls, and intersect_point hit queries
//   7. Concurrent 3D Jolt PhysicsBody3D orbital beacon simulation
//   8. SceneTree Timer wave spawner & queue_free() lifecycle cleanup

#include "core/voltaire_game.hh"

namespace
{
constexpr float ARENA_W = 1152.0f;
constexpr float ARENA_H = 648.0f;
constexpr float WALL_THICKNESS = 24.0f;
constexpr float SHIELD_Y = 596.0f;
constexpr float SHIP_Y = 566.0f;
constexpr int NUM_STARS = 72;

struct Star
{
	Point2 pos;
	float speed = 30.0f;
	float size = 2.0f;
	float phase = 0.0f;
};

struct MeteorEntry
{
	PhysicsBody2D* body = nullptr;
	VltrNode handle = VLTR_NULL_NODE;
	RID rid;
	float radius = 20.0f;
	int hp = 1;
	Color tint = Color(1.0f, 0.55f, 0.25f, 1.0f);
	bool velocity_seeded = false;
	Vector2 initial_vel;
	float initial_spin = 0.0f;
};

class DefenderShip;

struct GameState
{
	Window* root = nullptr;
	Node2D* world_layer = nullptr;
	VltrNode world_layer_h = VLTR_NULL_NODE;
	Node2D* hud_layer = nullptr;
	VltrNode hud_layer_h = VLTR_NULL_NODE;
	Node2D* drone = nullptr;
	DefenderShip* ship = nullptr;
	Timer* spawn_timer = nullptr;
	VltrNode floor_3d_h = VLTR_NULL_NODE;
	VltrNode beacon_3d_h = VLTR_NULL_NODE;
	Vector<MeteorEntry> meteors;
	Star stars[NUM_STARS];
	uint32_t rng_state = 0xC0FFEE11u;
	double elapsed_time = 0.0;
	float screen_shake = 0.0f;
	float muzzle_flash = 0.0f;
	float drone_prev_vx_sign = 1.0f;
	float drone_last_x = 576.0f;
	int score = 0;
	int best_score = 0;
	int wave = 1;
	int combo = 0;
	int shields = 100;
	bool game_over = false;
	bool autoplay = false;
	// Verification / telemetry counters
	int frames = 0;
	int physics_frames = 0;
	int meteors_spawned = 0;
	int meteors_destroyed = 0;
	int meteors_spawned_at_game_over = -1;
	int score_at_game_over = -1;
	int game_over_count = 0;
	int auto_restart_frame = 0;
	int lasers_fired = 0;
	int sparks_spawned = 0;
	int drone_bounces = 0;
	int beacon3d_boosts = 0;
	float beacon3d_min_y = 999.0f;
	float beacon3d_max_y = -999.0f;
	float beacon3d_current_y = 8.0f;
	int ship_enter_tree = 0;
	int ship_ready = 0;
	int ship_exit_tree = 0;
	int hud_cb_ready = 0;
};

static GameState g_game;

static float randf_unit()
{
	g_game.rng_state = g_game.rng_state * 1664525u + 1013904223u;
	return static_cast<float>((g_game.rng_state >> 8) & 0xFFFFFFu) / static_cast<float>(0x1000000u);
}

static float randf_range(float p_min, float p_max)
{
	return p_min + (p_max - p_min) * randf_unit();
}

// Load a project texture asset from res:// (with procedural fallback if missing)
static Ref<ImageTexture> load_project_texture_or_null(const char* p_res_path)
{
	String resolved = ProjectSettings::globalize_path(String::utf8(p_res_path));
	if (!FileAccess::exists(resolved)) {
		return Ref<ImageTexture>();
	}
	Ref<Image> img;
	img.instantiate();
	if (ImageLoader::load_image(resolved, img) != OK || img.is_null() || img->is_empty()) {
		return Ref<ImageTexture>();
	}
	return ImageTexture::create_from_image(img);
}

// Build a crisp procedural 40x40 pixel-art starfighter texture for Sprite2D
static Ref<ImageTexture> create_starfighter_texture()
{
	Ref<ImageTexture> disk_tex = load_project_texture_or_null("res://ship.png");
	if (disk_tex.is_valid()) {
		return disk_tex;
	}
	constexpr int W = 40;
	constexpr int H = 40;
	Ref<Image> img = Image::create_empty(W, H, false, Image::FORMAT_RGBA8);
	img->fill(Color(0, 0, 0, 0));
	const Color hull_main(0.20f, 0.82f, 0.98f, 1.0f);
	const Color hull_dark(0.08f, 0.42f, 0.68f, 1.0f);
	const Color cockpit(0.95f, 0.98f, 1.00f, 1.0f);
	const Color accent(1.00f, 0.62f, 0.18f, 1.0f);
	for (int y = 4; y < 34; y++) {
		int half_w = (y - 4) * 18 / 30 + 1;
		for (int dx = -half_w; dx <= half_w; dx++) {
			int x = W / 2 + dx;
			if (x < 1 || x >= W - 1) {
				continue;
			}
			float edge = static_cast<float>(std::abs(dx)) / static_cast<float>(MAX(1, half_w));
			Color c = (edge > 0.72f) ? hull_dark : hull_main;
			if (y >= 12 && y <= 21 && std::abs(dx) <= 3) {
				c = cockpit;
			}
			else if (y >= 26 && (std::abs(dx) >= half_w - 3)) {
				c = accent;
			}
			img->set_pixel(x, y, c);
		}
	}
	// Twin wingtip laser barrels
	for (int y = 16; y < 32; y++) {
		for (int b = 0; b < 3; b++) {
			img->set_pixel(4 + b, y, accent);
			img->set_pixel(W - 5 - b, y, accent);
		}
	}
	return ImageTexture::create_from_image(img);
}

static void draw_spark_item(CanvasItem* p_item)
{
	p_item->draw_rect(
		Rect2(Point2(-3.0f, -3.0f), Size2(6.0f, 6.0f)),
		Color(1.0f, 0.85f, 0.32f, 0.95f)
	);
}

static void draw_laser_item(CanvasItem* p_item)
{
	p_item->draw_rect(
		Rect2(Point2(-3.0f, -12.0f), Size2(6.0f, 24.0f)),
		Color(0.25f, 0.95f, 1.0f, 0.45f)
	);
	p_item->draw_rect(
		Rect2(Point2(-1.5f, -10.0f), Size2(3.0f, 20.0f)),
		Color(0.88f, 1.0f, 1.0f, 1.0f)
	);
}

static void draw_drone_item(CanvasItem* p_item)
{
	float spin = static_cast<float>(g_game.elapsed_time * 3.4);
	p_item->draw_circle(Point2(), 14.0f, Color(0.25f, 1.0f, 0.68f, 0.20f));
	p_item->draw_arc(Point2(), 15.5f, spin, spin + Math::PI * 1.25f, 20, Color(0.32f, 1.0f, 0.78f, 0.92f), 2.2f);
	p_item->draw_arc(Point2(), 15.5f, spin + Math::PI, spin + Math::PI * 1.65f, 12, Color(0.65f, 1.0f, 0.92f, 0.75f), 2.2f);
	p_item->draw_rect(
		Rect2(Point2(-10.0f, -4.0f), Size2(20.0f, 8.0f)),
		Color(0.30f, 0.95f, 0.72f, 1.0f)
	);
	p_item->draw_rect(
		Rect2(Point2(-4.0f, -10.0f), Size2(8.0f, 20.0f)),
		Color(0.75f, 1.0f, 0.88f, 1.0f)
	);
}

static void save_best_score_if_needed()
{
	if (g_game.score > g_game.best_score) {
		g_game.best_score = g_game.score;
		char buf[32];
		snprintf(buf, sizeof(buf), "%d", g_game.best_score);
		vltr_storage_write_text("user://starfall_highscore.txt", buf);
	}
}

static void spawn_explosion_sparks(const Point2& p_origin, int p_count)
{
	if (!g_game.world_layer) {
		return;
	}
	for (int i = 0; i < p_count; i++) {
		Node2D* spark = memnew(Node2D);
		spark->set_position(p_origin);
		spark->draw_callback = &draw_spark_item;
		float angle = (Math::TAU * static_cast<float>(i)) / static_cast<float>(MAX(1, p_count)) + randf_range(
			-0.25f,
			0.25f
		);
		float speed = randf_range(90.0f, 260.0f);
		float vx = std::cos(angle) * speed;
		float vy = std::sin(angle) * speed - 60.0f;
		char script_buf[160];
		snprintf(
			script_buf,
			sizeof(script_buf),
			"velocity %.1f %.1f\ngravity 380\nrotate 420\nlifetime 0.34\n",
			vx,
			vy
		);
		spark->set_script_source(String::utf8(script_buf));
		spark->add_to_group("starfall_sparks");
		g_game.world_layer->add_child(spark);
		g_game.sparks_spawned++;
	}
}

static void spawn_laser_bolt(const Point2& p_origin)
{
	if (!g_game.world_layer || g_game.game_over) {
		return;
	}
	Node2D* bolt = memnew(Node2D);
	bolt->set_name("LaserBolt");
	bolt->set_position(p_origin);
	bolt->draw_callback = &draw_laser_item;
	bolt->set_script_path("res://laser.vscript");
	bolt->add_to_group("starfall_lasers");
	g_game.world_layer->add_child(bolt);
	g_game.lasers_fired++;
	g_game.muzzle_flash = 0.08f;
	if (!g_game.autoplay && !vltr_is_editor_preview()) {
		vltr_audio_play_tone(VLTR_WAVE_SAWTOOTH, 820.0f, 240.0f, 0.08f, 0.16f);
	}
}

static void spawn_meteor()
{
	if (!g_game.world_layer || g_game.game_over) {
		return;
	}
	float radius = randf_range(16.0f, 28.0f);
	float spawn_x = randf_range(
		WALL_THICKNESS + radius + 24.0f,
		ARENA_W - WALL_THICKNESS - radius - 24.0f
	);
	char mname[32];
	snprintf(mname, sizeof(mname), "Meteor_%d", g_game.meteors_spawned + 1);
	VltrNode m_handle = vltr_body2d_create_circle(
		mname, VLTR_BODY_RIGID, spawn_x, -radius - 10.0f, radius, g_game.world_layer_h);
	vltr_body2d_set_gravity_scale(m_handle, 0.16f + 0.03f * static_cast<float>(MIN(g_game.wave, 8)));

	PhysicsBody2D* body = node_as_physics_body_2d(
		g_game.world_layer->get_child(g_game.world_layer->get_child_count(false) - 1, false));
	if (!body) {
		return;
	}
	MeteorEntry entry;
	entry.body = body;
	entry.handle = m_handle;
	entry.rid = body->get_rid();
	entry.radius = radius;
	entry.hp = (radius > 25.0f && g_game.wave >= 3) ? 2 : 1;
	entry.tint = (entry.hp > 1) ? Color(1.0f, 0.36f, 0.42f, 1.0f) : Color(1.0f, 0.64f, 0.24f, 1.0f);
	entry.initial_vel = Vector2(
		randf_range(-65.0f, 65.0f),
		randf_range(70.0f, 115.0f + 15.0f * g_game.wave)
	);
	entry.initial_spin = randf_range(-3.2f, 3.2f);
	g_game.meteors.push_back(entry);
	g_game.meteors_spawned++;
}

static void on_meteor_wave_timer(Timer* p_timer, void* p_ud)
{
	GameState* st = static_cast<GameState*>(p_ud);
	if (!st || st->game_over) {
		return;
	}
	spawn_meteor();
	if (st->wave >= 3 && (st->meteors_spawned % 3 == 0)) {
		spawn_meteor();
	}
	double next_wait = MAX(0.26, 0.62 - 0.04 * static_cast<double>(st->wave - 1));
	p_timer->set_wait_time(next_wait);
}

static void boost_3d_orbital_beacon()
{
	if (!g_game.beacon_3d_h) {
		return;
	}
	float vx = 0.0f, vy = 0.0f, vz = 0.0f;
	vltr_body3d_get_velocity(g_game.beacon_3d_h, &vx, &vy, &vz);
	if (vy < 3.5f) {
		vltr_body3d_set_velocity(g_game.beacon_3d_h, vx, 5.5f, vz);
		g_game.beacon3d_boosts++;
	}
}

static void reset_match();

// ---------------------------------------------------------------------------
// Custom C++ Node2D Subclass: DefenderShip
// ---------------------------------------------------------------------------
class DefenderShip : public Node2D
{
	Sprite2D* sprite = nullptr;
	float fire_cooldown = 0.0f;
	float vx = 0.0f;

public:
	DefenderShip()
	{
		set_name("DefenderShip");
		set_process(true);
		set_physics_process(true);
		set_process_input(true);
	}

	void _enter_tree() override
	{
		g_game.ship_enter_tree++;
	}

	void _ready() override
	{
		g_game.ship_ready++;
		set_position(Point2(ARENA_W * 0.5f, SHIP_Y));
		sprite = memnew(Sprite2D);
		sprite->set_name("HeroShipSprite");
		sprite->set_texture(create_starfighter_texture());
		add_child(sprite);
	}

	void _process(double p_delta) override
	{
		float dt = static_cast<float>(p_delta);
		if (fire_cooldown > 0.0f) {
			fire_cooldown = MAX(0.0f, fire_cooldown - dt);
		}
		queue_redraw();
	}

	void _physics_process(double p_delta) override
	{
		if (g_game.game_over) {
			vx = 0.0f;
			set_rotation(0.0f);
			return;
		}
		float dt = static_cast<float>(p_delta);
		float move_dir = 0.0f;
		bool want_fire = false;
		if (Input::is_initialized()) {
			if (Input::is_key_pressed(Key::LEFT) || Input::is_key_pressed(Key::A)) {
				move_dir -= 1.0f;
			}
			if (Input::is_key_pressed(Key::RIGHT) || Input::is_key_pressed(Key::D)) {
				move_dir += 1.0f;
			}
			if (Input::is_key_pressed(Key::SPACE) || Input::is_key_pressed(Key::UP) ||
				Input::is_key_pressed(Key::W)) {
				want_fire = true;
			}
		}
		// Autonomous AI pilot when STARFALL_AUTOPLAY=1 and no manual override
		if (g_game.autoplay && move_dir == 0.0f && !want_fire) {
			float target_x = ARENA_W * 0.5f;
			float best_threat_y = -1e9f;
			for (int i = 0; i < g_game.meteors.size(); i++) {
				PhysicsBody2D* m = g_game.meteors[i].body;
				if (!m || !m->is_inside_tree()) {
					continue;
				}
				Point2 mp = m->get_global_position();
				if (mp.y > best_threat_y && mp.y < SHIP_Y - 12.0f) {
					best_threat_y = mp.y;
					Vector2 mv = m->get_linear_velocity();
					float t_intercept = CLAMP(
						(SHIP_Y - 22.0f - mp.y) / (720.0f + MAX(0.0f, mv.y)),
						0.0f,
						1.0f
					);
					target_x = CLAMP(
						mp.x + mv.x * t_intercept,
						WALL_THICKNESS + 32.0f,
						ARENA_W - WALL_THICKNESS - 32.0f
					);
				}
			}
			float dx = target_x - get_position().x;
			if (std::abs(dx) > 6.0f) {
				move_dir = (dx > 0.0f) ? 1.0f : -1.0f;
			}
			if (std::abs(dx) < 36.0f && best_threat_y > -1e8f) {
				want_fire = true;
			}
		}
		const float max_speed = 680.0f;
		vx = move_dir * max_speed;
		Point2 pos = get_position();
		pos.x = CLAMP(pos.x + vx * dt, WALL_THICKNESS + 28.0f, ARENA_W - WALL_THICKNESS - 28.0f);
		pos.y = SHIP_Y;
		set_position(pos);
		set_rotation(vx / max_speed * 0.16f);
		if (want_fire && fire_cooldown <= 0.0f) {
			if (g_game.wave >= 2) {
				spawn_laser_bolt(pos + Point2(-14.0f, -18.0f));
				spawn_laser_bolt(pos + Point2(14.0f, -18.0f));
			}
			else {
				spawn_laser_bolt(pos + Point2(0.0f, -22.0f));
			}
			fire_cooldown = 0.14f;
		}
	}

	void input(const InputEvent& p_event) override
	{
		if (p_event.type != InputEventType::KEY || !p_event.pressed || p_event.key.echo) {
			return;
		}
		if (p_event.key.keycode == Key::ESCAPE) {
			SceneTree::quit();
		}
		else if (p_event.key.keycode == Key::SPACE && !g_game.game_over && fire_cooldown <= 0.0f) {
			spawn_laser_bolt(get_position() + Point2(0.0f, -22.0f));
			fire_cooldown = 0.14f;
		}
		else if (p_event.key.keycode == Key::R && g_game.game_over) {
			reset_match();
		}
	}

	void reset_state()
	{
		fire_cooldown = 0.0f;
		vx = 0.0f;
		set_position(Point2(ARENA_W * 0.5f, SHIP_Y));
		set_rotation(0.0f);
		queue_redraw();
	}

	void _exit_tree() override
	{
		g_game.ship_exit_tree++;
	}
};

static void draw_ship_thruster(CanvasItem* p_item)
{
	if (g_game.game_over) {
		return;
	}
	float flicker = 11.0f + 6.5f * std::sin(static_cast<float>(g_game.elapsed_time * 38.0));
	Vector<Point2> outer_flame;
	outer_flame.resize(3);
	outer_flame.write[0] = Point2(-6.5f, 16.0f);
	outer_flame.write[1] = Point2(6.5f, 16.0f);
	outer_flame.write[2] = Point2(0.0f, 16.0f + flicker + 5.0f);
	p_item->draw_colored_polygon(outer_flame, Color(1.0f, 0.48f, 0.10f, 0.72f));

	Vector<Point2> core_flame;
	core_flame.resize(3);
	core_flame.write[0] = Point2(-3.2f, 16.0f);
	core_flame.write[1] = Point2(3.2f, 16.0f);
	core_flame.write[2] = Point2(0.0f, 16.0f + flicker);
	p_item->draw_colored_polygon(core_flame, Color(1.0f, 0.94f, 0.52f, 0.96f));

	if (g_game.muzzle_flash > 0.0f) {
		p_item->draw_circle(Point2(0.0f, -20.0f), 9.0f, Color(0.55f, 1.0f, 1.0f, 0.75f));
	}
}

// ---------------------------------------------------------------------------
// Zero-Subclass Callback HUD & Backdrop Renderer
// ---------------------------------------------------------------------------
static void on_hud_ready(Node* p_node, void* p_ud)
{
	(void)p_node;
	static_cast<GameState*>(p_ud)->hud_cb_ready++;
}

static void on_hud_process(Node* p_node, double p_dt, void* p_ud)
{
	(void)p_ud;
	float dt = static_cast<float>(p_dt);
	for (int i = 0; i < NUM_STARS; i++) {
		g_game.stars[i].pos.y += g_game.stars[i].speed * dt;
		if (g_game.stars[i].pos.y > ARENA_H) {
			g_game.stars[i].pos.y -= ARENA_H;
			g_game.stars[i].pos.x = randf_range(WALL_THICKNESS, ARENA_W - WALL_THICKNESS);
		}
	}
	if (g_game.drone && g_game.drone->is_inside_tree()) {
		g_game.drone->queue_redraw();
		float dx = g_game.drone->get_position().x - g_game.drone_last_x;
		if (std::abs(dx) > 0.01f) {
			float sgn = (dx > 0.0f) ? 1.0f : -1.0f;
			if (sgn != g_game.drone_prev_vx_sign) {
				g_game.drone_prev_vx_sign = sgn;
				g_game.drone_bounces++;
			}
		}
		g_game.drone_last_x = g_game.drone->get_position().x;
	}
	static_cast<CanvasItem*>(p_node)->queue_redraw();
}

static void on_hud_input(Node* p_node, const InputEvent& p_ev, void* p_ud)
{
	(void)p_node;
	GameState* st = static_cast<GameState*>(p_ud);
	if (p_ev.type == InputEventType::KEY && p_ev.pressed && !p_ev.key.echo &&
		p_ev.key.keycode == Key::TAB) {
		st->autoplay = !st->autoplay;
	}
}

static void draw_backdrop_item(CanvasItem* p_item)
{
	// Space backdrop
	p_item->draw_rect(
		Rect2(Point2(0, 0), Size2(ARENA_W, ARENA_H)),
		Color(0.03f, 0.05f, 0.11f, 1.0f)
	);
	// Twinkling parallax stars
	for (int i = 0; i < NUM_STARS; i++) {
		const Star& s = g_game.stars[i];
		float alpha = 0.45f + 0.45f * std::sin(
			static_cast<float>(g_game.elapsed_time * 3.0) + s.phase
		);
		p_item->draw_rect(Rect2(s.pos, Size2(s.size, s.size)), Color(0.78f, 0.88f, 1.0f, alpha));
	}
	// Containment walls
	p_item->draw_rect(
		Rect2(Point2(0, 0), Size2(WALL_THICKNESS, ARENA_H)),
		Color(0.12f, 0.22f, 0.36f, 1.0f)
	);
	p_item->draw_rect(
		Rect2(Point2(ARENA_W - WALL_THICKNESS, 0), Size2(WALL_THICKNESS, ARENA_H)),
		Color(0.12f, 0.22f, 0.36f, 1.0f)
	);
	// Energy shield line
	Color shield_col = g_game.game_over ? Color(0.55f, 0.18f, 0.22f,
		0.25f) : ((g_game.shields > 35) ? Color(0.18f, 0.88f, 0.96f, 0.70f) : Color(1.0f, 0.28f,
		0.30f, 0.85f));
	p_item->draw_line(
		Point2(WALL_THICKNESS, SHIELD_Y),
		Point2(ARENA_W - WALL_THICKNESS, SHIELD_Y),
		shield_col,
		3.0f
	);
	p_item->draw_rect(
		Rect2(
			Point2(WALL_THICKNESS, SHIELD_Y),
			Size2(ARENA_W - 2.0f * WALL_THICKNESS, ARENA_H - SHIELD_Y)
		),
		Color(shield_col.r, shield_col.g, shield_col.b, g_game.game_over ? 0.04f : 0.12f)
	);
}

static void draw_hud_and_meteors(CanvasItem* p_item)
{
	// Render active physics meteors as faceted rotating asteroid polygons with glowing aura
	for (int i = 0; i < g_game.meteors.size(); i++) {
		const MeteorEntry& m = g_game.meteors[i];
		if (!m.body || !m.body->is_inside_tree()) {
			continue;
		}
		Point2 pos = m.body->get_global_position();
		float rot = m.body->get_global_rotation();
		p_item->draw_circle(pos, m.radius + 4.5f, Color(m.tint.r, m.tint.g, m.tint.b, 0.20f));
		Vector<Point2> rock;
		rock.resize(8);
		static const float k_lobe[8] = { 1.02f, 0.88f, 1.04f, 0.90f, 1.00f, 0.86f, 1.03f, 0.92f };
		for (int v = 0; v < 8; v++) {
			float a = rot + (Math::TAU * static_cast<float>(v)) / 8.0f;
			float rr = m.radius * k_lobe[v];
			rock.write[v] = pos + Point2(std::cos(a) * rr, std::sin(a) * rr);
		}
		p_item->draw_colored_polygon(rock, m.tint);
		p_item->draw_circle(
			pos + Point2(std::cos(rot), std::sin(rot)) * (m.radius * 0.42f),
			m.radius * 0.26f,
			Color(0.28f, 0.12f, 0.08f, 0.65f)
		);
	}
	// Top translucent HUD bar
	p_item->draw_rect(
		Rect2(Point2(WALL_THICKNESS, 8.0f), Size2(ARENA_W - 2.0f * WALL_THICKNESS, 42.0f)),
		Color(0.04f, 0.08f, 0.16f, 0.86f)
	);
	// Shield integrity bar
	float bar_x = 492.0f;
	float bar_w = 196.0f;
	float pct = CLAMP(static_cast<float>(g_game.shields) / 100.0f, 0.0f, 1.0f);
	p_item->draw_rect(
		Rect2(Point2(bar_x, 20.0f), Size2(bar_w, 16.0f)),
		Color(0.15f, 0.18f, 0.24f, 1.0f)
	);
	p_item->draw_rect(
		Rect2(Point2(bar_x + 2.0f, 22.0f), Size2((bar_w - 4.0f) * pct, 12.0f)),
		pct > 0.35f ? Color(0.22f, 0.92f, 0.62f, 1.0f) : Color(1.0f, 0.28f, 0.32f, 1.0f)
	);
	if (g_game.hud_layer_h) {
		char left_txt[180];
		snprintf(
			left_txt,
			sizeof(left_txt),
			"STARFALL DEFENSE   SCORE: %05d   BEST: %05d   WAVE: %d   x%d",
			g_game.score,
			MAX(g_game.score, g_game.best_score),
			g_game.wave,
			MAX(1, g_game.combo)
		);
		vltr_draw_text_outlined(g_game.hud_layer_h, 38.0f, 34.0f, left_txt, 15, 2,
			0.93f, 0.98f, 1.0f, 1.0f, 0.02f, 0.04f, 0.08f, 0.90f);

		char right_txt[160];
		snprintf(
			right_txt,
			sizeof(right_txt),
			"3D BEACON: %.1fm   [%s]  (TAB: AI, A/D: Move, SPACE: Fire)",
			g_game.beacon3d_current_y,
			g_game.autoplay ? "AUTO-AI" : "MANUAL"
		);
		vltr_draw_text(g_game.hud_layer_h, 702.0f, 34.0f, right_txt, 14,
			0.72f, 0.89f, 1.0f, 0.95f);

		if (g_game.game_over) {
			p_item->draw_rect(
				Rect2(Point2(336.0f, 260.0f), Size2(480.0f, 110.0f)),
				Color(0.05f, 0.06f, 0.12f, 0.94f)
			);
			vltr_draw_text_outlined(g_game.hud_layer_h, 390.0f, 308.0f,
				"SHIELD BREACHED - GAME OVER", 22, 3,
				1.0f, 0.38f, 0.38f, 1.0f, 0.04f, 0.02f, 0.04f, 0.95f);
			vltr_draw_text(g_game.hud_layer_h, 415.0f, 344.0f,
				"Press R to Restart or ESC to Quit", 16,
				0.88f, 0.94f, 1.0f, 1.0f);
		}
	}
}

static void trigger_game_over()
{
	if (g_game.game_over) {
		return;
	}
	g_game.game_over = true;
	g_game.combo = 0;
	g_game.muzzle_flash = 0.0f;
	g_game.game_over_count++;
	g_game.meteors_spawned_at_game_over = g_game.meteors_spawned;
	g_game.score_at_game_over = g_game.score;
	save_best_score_if_needed();
	if (!g_game.autoplay && !vltr_is_editor_preview()) {
		vltr_audio_play_tone(VLTR_WAVE_NOISE, 220.0f, 55.0f, 0.35f, 0.32f);
	}
	if (g_game.spawn_timer) {
		g_game.spawn_timer->stop();
	}
	// Vaporize all remaining mid-air meteors so enemies stop coming immediately
	for (int i = 0; i < g_game.meteors.size(); i++) {
		PhysicsBody2D* body = g_game.meteors[i].body;
		if (body && body->is_inside_tree() && !body->is_queued_for_deletion()) {
			Point2 mpos = body->get_global_position();
			if (mpos.y > 0.0f) {
				spawn_explosion_sparks(mpos, 4);
			}
			body->queue_free();
		}
	}
	g_game.meteors.clear();
	// Clear any in-flight player plasma bolts
	Vector<Node*> active_lasers = SceneTree::get_nodes_in_group("starfall_lasers");
	for (int i = 0; i < active_lasers.size(); i++) {
		if (active_lasers[i] && active_lasers[i]->is_inside_tree() &&
			!active_lasers[i]->is_queued_for_deletion()) {
			active_lasers[i]->queue_free();
		}
	}
	// Halt the autonomous patrolling shield drone while the match is over
	if (g_game.drone) {
		g_game.drone->set_process(false);
		g_game.drone->set_physics_process(false);
	}
}

static void reset_match()
{
	for (int i = 0; i < g_game.meteors.size(); i++) {
		if (g_game.meteors[i].body && g_game.meteors[i].body->is_inside_tree() &&
			!g_game.meteors[i].body->is_queued_for_deletion()) {
			g_game.meteors[i].body->queue_free();
		}
	}
	g_game.meteors.clear();
	Vector<Node*> active_lasers = SceneTree::get_nodes_in_group("starfall_lasers");
	for (int i = 0; i < active_lasers.size(); i++) {
		if (active_lasers[i] && active_lasers[i]->is_inside_tree() &&
			!active_lasers[i]->is_queued_for_deletion()) {
			active_lasers[i]->queue_free();
		}
	}
	Vector<Node*> active_sparks = SceneTree::get_nodes_in_group("starfall_sparks");
	for (int i = 0; i < active_sparks.size(); i++) {
		if (active_sparks[i] && active_sparks[i]->is_inside_tree() &&
			!active_sparks[i]->is_queued_for_deletion()) {
			active_sparks[i]->queue_free();
		}
	}
	g_game.score = 0;
	g_game.wave = 1;
	g_game.combo = 0;
	g_game.shields = 100;
	g_game.game_over = false;
	g_game.screen_shake = 0.0f;
	g_game.muzzle_flash = 0.0f;
	if (g_game.world_layer) {
		g_game.world_layer->set_position(Point2());
	}
	if (g_game.ship) {
		g_game.ship->reset_state();
	}
	if (g_game.drone) {
		g_game.drone->set_position(Point2(ARENA_W * 0.5f, 536.0f));
		g_game.drone->set_rotation(0.0f);
		g_game.drone->set_process(true);
		g_game.drone->set_physics_process(true);
		g_game.drone_last_x = ARENA_W * 0.5f;
	}
	if (g_game.spawn_timer) {
		g_game.spawn_timer->set_wait_time(0.55);
		g_game.spawn_timer->start(0.55);
	}
	spawn_meteor();
}

} // namespace

// ===========================================================================
// Voltaire Dynamic Game Module Entrypoints
// ===========================================================================
extern "C" void voltaire_game_init(Window* p_root)
{
g_game = GameState{};
g_game.root = p_root;
const char* auto_env = getenv("STARFALL_AUTOPLAY");
g_game.autoplay = (auto_env && auto_env[0] != '\0' && auto_env[0] != '0');
const char* restart_env = getenv("STARFALL_TEST_RESTART_FRAME");
if (restart_env && restart_env[0] != '\0') {
	g_game.auto_restart_frame = atoi(restart_env);
}
p_root->set_title("Starfall Defense - Voltaire Engine Demo");
p_root->set_content_scale_size(Size2i(static_cast<int>(ARENA_W), static_cast<int>(ARENA_H)));
p_root->set_content_scale_mode(Window::CONTENT_SCALE_MODE_CANVAS_ITEMS);
p_root->set_content_scale_aspect(Window::CONTENT_SCALE_ASPECT_KEEP);
for (int i = 0; i < NUM_STARS; i++) {
	g_game.stars[i].pos = Point2(
		randf_range(WALL_THICKNESS, ARENA_W - WALL_THICKNESS),
		randf_range(0.0f, ARENA_H)
	);
	g_game.stars[i].speed = randf_range(24.0f, 110.0f);
	g_game.stars[i].size = (g_game.stars[i].speed > 75.0f) ? 3.0f : 2.0f;
	g_game.stars[i].phase = randf_range(0.0f, Math::TAU);
}
// 1. Backdrop layer + load persisted high score
{
	char hs_buf[32] = {0};
	if (vltr_storage_read_text("user://starfall_highscore.txt", hs_buf, sizeof(hs_buf)) > 0) {
		g_game.best_score = MAX(0, atoi(hs_buf));
	}
}
Node2D* backdrop = memnew(Node2D);
backdrop->set_name("Backdrop");
backdrop->set_z_index(-10);
backdrop->draw_callback = &draw_backdrop_item;
p_root->add_child(backdrop);
// 2. Gameplay world layer + static 2D physics containment walls via single-header primitives
g_game.world_layer_h = vltr_node2d_create("WorldLayer", VLTR_NULL_NODE);
g_game.world_layer = node_as_node_2d(p_root->get_node_or_null(NodePath("WorldLayer")));
vltr_body2d_create_box("LeftWall", VLTR_BODY_STATIC,
	WALL_THICKNESS * 0.5f, ARENA_H * 0.5f, WALL_THICKNESS, ARENA_H * 2.0f, g_game.world_layer_h);
vltr_body2d_create_box("RightWall", VLTR_BODY_STATIC,
	ARENA_W - WALL_THICKNESS * 0.5f, ARENA_H * 0.5f, WALL_THICKNESS, ARENA_H * 2.0f, g_game.world_layer_h);
// 3. Autonomous patrolling shield drone driven by res://drone.vscript
g_game.drone = memnew(Node2D);
g_game.drone->set_name("ShieldDrone");
g_game.drone->set_position(Point2(ARENA_W * 0.5f, 536.0f));
g_game.drone->draw_callback = &draw_drone_item;
g_game.drone->set_script_path("res://drone.vscript");
g_game.world_layer->add_child(g_game.drone);
// 4. Player starfighter (custom C++ Node2D subclass + procedural Sprite2D child)
g_game.ship = memnew(DefenderShip);
g_game.ship->draw_callback = &draw_ship_thruster;
g_game.world_layer->add_child(g_game.ship);
// 5. Wave spawner Timer node
g_game.spawn_timer = memnew(Timer);
g_game.spawn_timer->set_name("MeteorWaveTimer");
g_game.spawn_timer->set_wait_time(0.45);
g_game.spawn_timer->set_one_shot(false);
g_game.spawn_timer->set_autostart(true);
g_game.spawn_timer->set_timeout_callback(&on_meteor_wave_timer, &g_game);
p_root->add_child(g_game.spawn_timer);
// 6. Zero-subclass callback HUD & meteor overlay
g_game.hud_layer_h = vltr_node2d_create("HudLayer", VLTR_NULL_NODE);
g_game.hud_layer = node_as_node_2d(p_root->get_node_or_null(NodePath("HudLayer")));
g_game.hud_layer->set_z_index(20);
g_game.hud_layer->draw_callback = &draw_hud_and_meteors;
g_game.hud_layer->set_ready_callback(&on_hud_ready, &g_game);
g_game.hud_layer->set_process_callback(&on_hud_process, &g_game);
g_game.hud_layer->set_input_callback(&on_hud_input, &g_game);
// 7. Concurrent 3D Jolt Physics orbital gravity beacon + platform via single-header primitives
VltrResource beacon_mat = vltr_material3d_create(0.24f, 0.88f, 0.98f, 0.25f, 0.30f, 0.10f, 0.55f, 0.75f, 1.4f);
g_game.floor_3d_h = vltr_body3d_create_box(
	"OrbitalFloor3D", VLTR_BODY_STATIC, 0.0f, 0.0f, 0.0f, 20.0f, 1.0f, 20.0f, VLTR_NULL_RES, VLTR_NULL_NODE);
g_game.beacon_3d_h = vltr_body3d_create_sphere(
	"OrbitalBeacon3D", VLTR_BODY_RIGID, 0.0f, 8.0f, 0.0f, 0.5f, beacon_mat, VLTR_NULL_NODE);
// Spawn first meteor immediately so action starts on frame 1!
spawn_meteor();
backdrop->queue_redraw();
}

extern "C" void voltaire_game_process(double p_delta)
{
g_game.frames++;
g_game.elapsed_time += p_delta;
if (g_game.auto_restart_frame > 0 && g_game.frames == g_game.auto_restart_frame &&
	Input::is_initialized()) {
	InputEvent ev;
	ev.type = InputEventType::KEY;
	ev.pressed = true;
	ev.key.echo = false;
	ev.key.keycode = Key::R;
	Input::parse_input_event(ev);
}
if (g_game.muzzle_flash > 0.0f) {
	g_game.muzzle_flash = MAX(0.0f, g_game.muzzle_flash - static_cast<float>(p_delta));
}
if (g_game.screen_shake > 0.0f) {
	g_game.screen_shake = MAX(0.0f, g_game.screen_shake - static_cast<float>(p_delta) * 28.0f);
	if (g_game.world_layer) {
		g_game.world_layer->set_position(
			Point2(
				randf_range(-g_game.screen_shake, g_game.screen_shake),
				randf_range(-g_game.screen_shake, g_game.screen_shake)
			)
		);
	}
}
else if (g_game.world_layer && g_game.world_layer->get_position() != Point2()) {
	g_game.world_layer->set_position(Point2());
}
if (g_game.root) {
	Node* bg = g_game.root->get_node_or_null(NodePath("Backdrop"));
	if (CanvasItem* ci = node_as_canvas_item(bg)) {
		ci->queue_redraw();
	}
}
}

extern "C" void voltaire_game_physics_process(double p_delta)
{
(void)p_delta;
g_game.physics_frames++;
// Track 3D Jolt orbital beacon altitude via single-header `vltr_node3d_get_global_position`
if (g_game.beacon_3d_h && vltr_node_is_valid(g_game.beacon_3d_h)) {
	float x3 = 0.0f, y3 = 0.0f, z3 = 0.0f;
	vltr_node3d_get_global_position(g_game.beacon_3d_h, &x3, &y3, &z3);
	g_game.beacon3d_current_y = y3;
	if (y3 < g_game.beacon3d_min_y) {
		g_game.beacon3d_min_y = y3;
	}
	if (y3 > g_game.beacon3d_max_y) {
		g_game.beacon3d_max_y = y3;
	}
}
if (g_game.game_over) {
	return;
}
// Cull laser bolts that flew off the top of the arena
{
	Vector<Node*> active_lasers = SceneTree::get_nodes_in_group("starfall_lasers");
	for (int i = 0; i < active_lasers.size(); i++) {
		Node2D* bolt = node_as_node_2d(active_lasers[i]);
		if (bolt && bolt->is_inside_tree() && !bolt->is_queued_for_deletion() &&
			bolt->get_position().y < -30.0f) {
			bolt->queue_free();
		}
	}
}
// Seed initial velocity and apply arcade atmospheric drag/buoyancy on meteors
for (int i = 0; i < g_game.meteors.size(); i++) {
	MeteorEntry& m = g_game.meteors.write[i];
	if (m.body && m.body->is_inside_tree() && !m.body->is_queued_for_deletion()) {
		PhysicsDirectBodyState2D* st = PhysicsServer2D::body_get_direct_state(m.rid);
		if (st) {
			if (!m.velocity_seeded) {
				st->set_linear_velocity(m.initial_vel);
				st->set_angular_velocity(m.initial_spin);
				m.velocity_seeded = true;
			}
			// Counteract 78% of raw 980 px/s^2 gravity so meteors fall at arcade pace (~215 px/s^2)
			real_t inv_m = st->get_inverse_mass();
			if (inv_m > 0.0f) {
				float counter_accel = -765.0f + 22.0f * static_cast<float>(MIN(g_game.wave - 1, 6));
				st->apply_central_force(Vector2(0.0f, counter_accel / inv_m));
			}
		}
	}
}
// Single-header 2D raycast (`vltr_physics2d_raycast`) & circle-overlap (`vltr_physics2d_overlap_circle`) queries!
auto damage_meteor_by_handle = [&](VltrNode p_hit_handle, const Point2& p_hit_pos, int p_dmg) -> bool {
	if (!p_hit_handle) {
		return false;
	}
	for (int m_idx = 0; m_idx < g_game.meteors.size(); m_idx++) {
		if (g_game.meteors[m_idx].handle == p_hit_handle) {
			g_game.meteors.write[m_idx].hp -= p_dmg;
			if (g_game.meteors[m_idx].hp <= 0) {
				Point2 mpos = g_game.meteors[m_idx].body->get_global_position();
				spawn_explosion_sparks(mpos, 8);
				g_game.meteors[m_idx].body->queue_free();
				g_game.meteors.remove_at(m_idx);
				g_game.meteors_destroyed++;
				g_game.combo++;
				g_game.score += 100 * MAX(1, g_game.combo);
				save_best_score_if_needed();
				g_game.wave = 1 + (g_game.meteors_destroyed / 6);
				boost_3d_orbital_beacon();
				if (!g_game.autoplay && !vltr_is_editor_preview()) {
					vltr_audio_play_tone(VLTR_WAVE_NOISE, 340.0f, 95.0f, 0.13f, 0.22f);
				}
			}
			else {
				g_game.meteors.write[m_idx].tint = Color(1.0f, 0.82f, 0.28f, 1.0f);
				spawn_explosion_sparks(p_hit_pos, 4);
				if (!g_game.autoplay && !vltr_is_editor_preview()) {
					vltr_audio_play_tone(VLTR_WAVE_SQUARE, 480.0f, 320.0f, 0.07f, 0.18f);
				}
			}
			return true;
		}
	}
	return false;
};
{
	VltrNode overlap_hits[8];
	Vector<Node*> active_lasers = SceneTree::get_nodes_in_group("starfall_lasers");
	for (int i = active_lasers.size() - 1; i >= 0; i--) {
		Node2D* bolt = node_as_node_2d(active_lasers[i]);
		if (!bolt || !bolt->is_inside_tree() || bolt->is_queued_for_deletion()) {
			continue;
		}
		Point2 bpos = bolt->get_global_position();
		bool consumed = false;
		// Sweep 2D ray along the full 32px length of the plasma bolt to prevent high-speed tunneling
		VltrRaycastHit2D rhit;
		if (vltr_physics2d_raycast(bpos.x, bpos.y + 16.0f, bpos.x, bpos.y - 16.0f,
				0xFFFFFFFFu, VLTR_NULL_NODE, &rhit)) {
			consumed = damage_meteor_by_handle(
				rhit.collider, Point2(rhit.position[0], rhit.position[1]), 1);
		}
		if (!consumed) {
			int32_t count = vltr_physics2d_overlap_circle(
				bpos.x, bpos.y, 6.0f, 0xFFFFFFFFu, VLTR_NULL_NODE, overlap_hits, 8);
			for (int32_t h = 0; h < count; h++) {
				if (damage_meteor_by_handle(overlap_hits[h], bpos, 1)) {
					consumed = true;
					break;
				}
			}
		}
		if (consumed) {
			bolt->queue_free();
		}
	}
	// Check autonomous shield drone interception via 2D circle overlap
	if (g_game.drone && g_game.drone->is_inside_tree()) {
		Point2 dpos = g_game.drone->get_global_position();
		int32_t count = vltr_physics2d_overlap_circle(
			dpos.x, dpos.y, 16.0f, 0xFFFFFFFFu, VLTR_NULL_NODE, overlap_hits, 8);
		for (int32_t h = 0; h < count; h++) {
			damage_meteor_by_handle(overlap_hits[h], dpos, 2);
		}
	}
}
// Check meteors reaching the energy shield line
for (int i = g_game.meteors.size() - 1; i >= 0; i--) {
	PhysicsBody2D* body = g_game.meteors[i].body;
	if (!body || !body->is_inside_tree()) {
		g_game.meteors.remove_at(i);
		continue;
	}
	Point2 pos = body->get_global_position();
	if (pos.y + g_game.meteors[i].radius >= SHIELD_Y) {
		spawn_explosion_sparks(pos, 10);
		body->queue_free();
		g_game.meteors.remove_at(i);
		g_game.combo = 0;
		g_game.screen_shake = 6.5f;
		if (!g_game.game_over) {
			g_game.shields = MAX(0, g_game.shields - 20);
			if (g_game.shields == 0) {
				trigger_game_over();
				break;
			}
		}
	}
}
}

extern "C" void voltaire_game_shutdown()
{
	const char* report_path = getenv("STARFALL_REPORT_FILE");
	if (!report_path || report_path[0] == '\0') {
		return;
	}
	FILE* f = fopen(report_path, "w");
	if (!f) {
		return;
	}
	fprintf(f, "frames=%d\n", g_game.frames);
	fprintf(f, "physics_frames=%d\n", g_game.physics_frames);
	fprintf(f, "ship_enter_tree=%d\n", g_game.ship_enter_tree);
	fprintf(f, "ship_ready=%d\n", g_game.ship_ready);
	fprintf(f, "ship_exit_tree=%d\n", g_game.ship_exit_tree);
	fprintf(f, "hud_cb_ready=%d\n", g_game.hud_cb_ready);
	fprintf(f, "meteors_spawned=%d\n", g_game.meteors_spawned);
	fprintf(f, "meteors_destroyed=%d\n", g_game.meteors_destroyed);
	fprintf(f, "lasers_fired=%d\n", g_game.lasers_fired);
	fprintf(f, "sparks_spawned=%d\n", g_game.sparks_spawned);
	fprintf(f, "drone_bounces=%d\n", g_game.drone_bounces);
	fprintf(f, "score=%d\n", g_game.score);
	fprintf(f, "wave=%d\n", g_game.wave);
	fprintf(f, "shields=%d\n", g_game.shields);
	fprintf(f, "game_over=%d\n", g_game.game_over ? 1 : 0);
	fprintf(f, "game_over_count=%d\n", g_game.game_over_count);
	fprintf(f, "active_meteors=%d\n", static_cast<int>(g_game.meteors.size()));
	fprintf(f, "meteors_spawned_at_game_over=%d\n", g_game.meteors_spawned_at_game_over);
	fprintf(f, "score_at_game_over=%d\n", g_game.score_at_game_over);
	fprintf(f, "beacon3d_min_y=%.4f\n", g_game.beacon3d_min_y);
	fprintf(f, "beacon3d_max_y=%.4f\n", g_game.beacon3d_max_y);
	fprintf(f, "beacon3d_boosts=%d\n", g_game.beacon3d_boosts);
	fclose(f);
}


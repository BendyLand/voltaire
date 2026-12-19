//! Aether Reactor 3D — Pure Rust 3D Gameplay Module for Voltaire Engine
//!
//! Demonstrates writing a complete 3D game in 100% pure Rust (zero C/C++, zero Lua,
//! zero external crates) compiled to a C-ABI `cdylib` (`bin/libgame.so`,
//! `bin/libgame.dylib`, or `bin/game.dll`) against Voltaire's `voltaire_c.h` ABI.
//!
//! Features demonstrated:
//!   - Zero-link runtime `VltrGetProcAddress` function-pointer loader (portable across
//!     Linux, macOS, and Windows without needing an engine import library)
//!   - 3D Forward+ / GLES3 PBR world (`WorldEnvironment` with ACES tonemapping & depth fog,
//!     procedural RGBA8 panel textures, directional sun, spot light & dynamic omni lights)
//!   - Rich 3D primitive geometry (torus gyro rings, cylinder/cone pylons & thrusters,
//!     extruded 3D title text, sphere cores, capsule character & raycast ground shadow)
//!   - Jolt 3D `VLTR_BODY_CHARACTER` controller with coyote jump, jump buffering & magnetic dash
//!   - Kinematic `VLTR_BODY_ANIMATABLE` moving bridges (with passenger carry) & laser sweepers
//!   - Dynamic Jolt `VLTR_BODY_RIGID` physics supply crates reactive to collisions & dash bursts
//!   - Procedural C-ABI waveform sound effects (`vltr_audio_play_tone`)
//!   - Immediate-mode 2D HUD overlay with `vltr_draw_arc` / `vltr_draw_triangle` tactical radar

#![allow(clippy::too_many_arguments)]

use std::cell::UnsafeCell;
use std::ffi::{c_char, c_void};
use std::f32::consts::{PI, TAU};

// ---------------------------------------------------------------------------
// 1. Voltaire C ABI Types, Constants & Zero-Link Runtime Function Table
// ---------------------------------------------------------------------------

pub type VltrNode = u64;
pub type VltrResource = u64;
pub type VltrProc = Option<unsafe extern "C" fn()>;
pub type VltrGetProcAddress = Option<unsafe extern "C" fn(*const c_char) -> VltrProc>;

pub type VltrDraw2DFn = unsafe extern "C" fn(VltrNode, *mut c_void);
pub type VltrKeyEventFn = unsafe extern "C" fn(i32, bool, bool, *mut c_void);
pub type VltrMouseButtonEventFn = unsafe extern "C" fn(i32, bool, f32, f32, *mut c_void);
pub type VltrMouseMotionEventFn = unsafe extern "C" fn(f32, f32, f32, f32, *mut c_void);

const VLTR_NULL_NODE: VltrNode = 0;
const VLTR_NULL_RES: VltrResource = 0;
const VLTR_ABI_VERSION: u32 = 1;

const VLTR_BODY_STATIC: i32 = 0;
const VLTR_BODY_ANIMATABLE: i32 = 1;
const VLTR_BODY_CHARACTER: i32 = 2;
const VLTR_BODY_RIGID: i32 = 3;

const VLTR_TRANSPARENCY_ALPHA: i32 = 1;
const VLTR_TONEMAP_ACES: i32 = 3;

const VLTR_WAVE_SINE: i32 = 0;
const VLTR_WAVE_SQUARE: i32 = 1;
const VLTR_WAVE_TRIANGLE: i32 = 2;
const VLTR_WAVE_SAWTOOTH: i32 = 3;

#[repr(C)]
#[derive(Clone, Copy, Default)]
struct VltrRaycastHit3D {
    collider: VltrNode,
    position: [f32; 3],
    normal: [f32; 3],
    distance: f32,
    shape_index: i32,
}

const VLTR_MOUSE_LEFT: i32 = 1;
const VLTR_MOUSE_RIGHT: i32 = 2;
const VLTR_MOUSE_MIDDLE: i32 = 3;
const VLTR_MOUSE_WHEEL_UP: i32 = 4;
const VLTR_MOUSE_WHEEL_DOWN: i32 = 5;

const VLTR_KEY_SPACE: i32 = 0x0020;
const VLTR_KEY_A: i32 = 0x0041;
const VLTR_KEY_D: i32 = 0x0044;
const VLTR_KEY_E: i32 = 0x0045;
const VLTR_KEY_F: i32 = 0x0046;
const VLTR_KEY_Q: i32 = 0x0051;
const VLTR_KEY_R: i32 = 0x0052;
const VLTR_KEY_S: i32 = 0x0053;
const VLTR_KEY_W: i32 = 0x0057;

const VLTR_KEY_SPECIAL: i32 = 1 << 22;
const VLTR_KEY_ESCAPE: i32 = VLTR_KEY_SPECIAL | 0x01;
const VLTR_KEY_TAB: i32 = VLTR_KEY_SPECIAL | 0x02;
const VLTR_KEY_LEFT: i32 = VLTR_KEY_SPECIAL | 0x0F;
const VLTR_KEY_UP: i32 = VLTR_KEY_SPECIAL | 0x10;
const VLTR_KEY_RIGHT: i32 = VLTR_KEY_SPECIAL | 0x11;
const VLTR_KEY_DOWN: i32 = VLTR_KEY_SPECIAL | 0x12;
const VLTR_KEY_SHIFT: i32 = VLTR_KEY_SPECIAL | 0x15;

macro_rules! define_vltr_api {
    ($( $field:ident : unsafe extern "C" fn( $( $arg:ty ),* ) $( -> $ret:ty )? ; )*) => {
        struct VltrApi {
            $( $field: unsafe extern "C" fn( $( $arg ),* ) $( -> $ret )?, )*
        }

        impl VltrApi {
            unsafe fn load(get_proc: unsafe extern "C" fn(*const c_char) -> VltrProc) -> Option<Self> {
                $(
                    let cname = concat!(stringify!($field), "\0");
                    let raw = get_proc(cname.as_ptr() as *const c_char)?;
                    let $field: unsafe extern "C" fn( $( $arg ),* ) $( -> $ret )? =
                        std::mem::transmute(raw);
                )*
                Some(Self { $( $field, )* })
            }
        }
    };
}

define_vltr_api! {
    vltr_abi_version: unsafe extern "C" fn() -> u32;
    vltr_log: unsafe extern "C" fn(*const c_char);
    vltr_log_error: unsafe extern "C" fn(*const c_char);
    vltr_is_editor_preview: unsafe extern "C" fn() -> bool;
    vltr_quit: unsafe extern "C" fn();
    vltr_window_set_title: unsafe extern "C" fn(*const c_char);
    vltr_window_get_size: unsafe extern "C" fn(*mut f32, *mut f32);
    vltr_key_down: unsafe extern "C" fn(i32) -> bool;
    vltr_node_set_key_callback: unsafe extern "C" fn(VltrNode, VltrKeyEventFn, *mut c_void);
    vltr_node_set_mouse_callbacks: unsafe extern "C" fn(VltrNode, VltrMouseButtonEventFn, VltrMouseMotionEventFn, *mut c_void);
    vltr_node_set_visible: unsafe extern "C" fn(VltrNode, bool);
    vltr_node2d_create: unsafe extern "C" fn(*const c_char, VltrNode) -> VltrNode;
    vltr_node2d_set_z_index: unsafe extern "C" fn(VltrNode, i32);
    vltr_node2d_set_draw_callback: unsafe extern "C" fn(VltrNode, VltrDraw2DFn, *mut c_void);
    vltr_node2d_queue_redraw: unsafe extern "C" fn(VltrNode);
    vltr_draw_rect: unsafe extern "C" fn(VltrNode, f32, f32, f32, f32, f32, f32, f32, f32, bool, f32);
    vltr_draw_circle: unsafe extern "C" fn(VltrNode, f32, f32, f32, f32, f32, f32, f32);
    vltr_draw_circle_ex: unsafe extern "C" fn(VltrNode, f32, f32, f32, f32, f32, f32, f32, bool, f32);
    vltr_draw_arc: unsafe extern "C" fn(VltrNode, f32, f32, f32, f32, f32, i32, f32, f32, f32, f32, f32);
    vltr_draw_line: unsafe extern "C" fn(VltrNode, f32, f32, f32, f32, f32, f32, f32, f32, f32);
    vltr_draw_triangle: unsafe extern "C" fn(VltrNode, f32, f32, f32, f32, f32, f32, f32, f32, f32, f32, bool, f32);
    vltr_draw_text: unsafe extern "C" fn(VltrNode, f32, f32, *const c_char, i32, f32, f32, f32, f32);
    vltr_draw_text_outlined: unsafe extern "C" fn(VltrNode, f32, f32, *const c_char, i32, i32, f32, f32, f32, f32, f32, f32, f32, f32);
    vltr_texture2d_create_rgba: unsafe extern "C" fn(i32, i32, *const u8) -> VltrResource;
    vltr_node3d_create: unsafe extern "C" fn(*const c_char, VltrNode) -> VltrNode;
    vltr_node3d_set_position: unsafe extern "C" fn(VltrNode, f32, f32, f32);
    vltr_node3d_set_global_position: unsafe extern "C" fn(VltrNode, f32, f32, f32);
    vltr_node3d_get_global_position: unsafe extern "C" fn(VltrNode, *mut f32, *mut f32, *mut f32);
    vltr_node3d_set_rotation: unsafe extern "C" fn(VltrNode, f32, f32, f32);
    vltr_node3d_set_scale: unsafe extern "C" fn(VltrNode, f32, f32, f32);
    vltr_node3d_look_at_from: unsafe extern "C" fn(VltrNode, f32, f32, f32, f32, f32, f32);
    vltr_node3d_set_cast_shadows: unsafe extern "C" fn(VltrNode, bool);
    vltr_environment_create: unsafe extern "C" fn(*const c_char, f32, f32, f32, f32, f32, f32, f32, VltrNode) -> VltrNode;
    vltr_environment_set_fog: unsafe extern "C" fn(VltrNode, bool, f32, f32, f32, f32);
    vltr_environment_set_tonemap: unsafe extern "C" fn(VltrNode, i32, f32);
    vltr_camera3d_create: unsafe extern "C" fn(*const c_char, f32, f32, f32, bool, VltrNode) -> VltrNode;
    vltr_light3d_create_directional: unsafe extern "C" fn(*const c_char, f32, f32, f32, f32, bool, VltrNode) -> VltrNode;
    vltr_light3d_create_omni: unsafe extern "C" fn(*const c_char, f32, f32, f32, f32, f32, f32, f32, f32, VltrNode) -> VltrNode;
    vltr_light3d_create_spot: unsafe extern "C" fn(*const c_char, f32, f32, f32, f32, f32, f32, f32, f32, f32, bool, VltrNode) -> VltrNode;
    vltr_light3d_set_color_energy: unsafe extern "C" fn(VltrNode, f32, f32, f32, f32);
    vltr_material3d_create: unsafe extern "C" fn(f32, f32, f32, f32, f32, f32, f32, f32, f32) -> VltrResource;
    vltr_material3d_set_albedo: unsafe extern "C" fn(VltrResource, f32, f32, f32, f32);
    vltr_material3d_set_emission: unsafe extern "C" fn(VltrResource, f32, f32, f32, f32);
    vltr_material3d_set_texture: unsafe extern "C" fn(VltrResource, VltrResource, bool);
    vltr_material3d_set_uv_scale: unsafe extern "C" fn(VltrResource, f32, f32, f32, f32);
    vltr_material3d_set_transparency: unsafe extern "C" fn(VltrResource, i32, f32);
    vltr_material3d_set_unshaded: unsafe extern "C" fn(VltrResource, bool);
    vltr_mesh3d_create_box: unsafe extern "C" fn(*const c_char, f32, f32, f32, VltrResource, VltrNode) -> VltrNode;
    vltr_mesh3d_create_sphere: unsafe extern "C" fn(*const c_char, f32, VltrResource, VltrNode) -> VltrNode;
    vltr_mesh3d_create_capsule: unsafe extern "C" fn(*const c_char, f32, f32, VltrResource, VltrNode) -> VltrNode;
    vltr_mesh3d_create_cylinder: unsafe extern "C" fn(*const c_char, f32, f32, f32, i32, VltrResource, VltrNode) -> VltrNode;
    vltr_mesh3d_create_torus: unsafe extern "C" fn(*const c_char, f32, f32, i32, i32, VltrResource, VltrNode) -> VltrNode;
    vltr_mesh3d_create_text: unsafe extern "C" fn(*const c_char, *const c_char, i32, f32, f32, VltrResource, VltrNode) -> VltrNode;
    vltr_body3d_create_box: unsafe extern "C" fn(*const c_char, i32, f32, f32, f32, f32, f32, f32, VltrResource, VltrNode) -> VltrNode;
    vltr_body3d_create_capsule: unsafe extern "C" fn(*const c_char, i32, f32, f32, f32, f32, f32, VltrResource, VltrNode) -> VltrNode;
    vltr_body3d_set_velocity: unsafe extern "C" fn(VltrNode, f32, f32, f32);
    vltr_body3d_get_velocity: unsafe extern "C" fn(VltrNode, *mut f32, *mut f32, *mut f32);
    vltr_body3d_move_and_slide: unsafe extern "C" fn(VltrNode) -> bool;
    vltr_body3d_is_on_floor: unsafe extern "C" fn(VltrNode) -> bool;
    vltr_body3d_set_mass: unsafe extern "C" fn(VltrNode, f32);
    vltr_body3d_set_damping: unsafe extern "C" fn(VltrNode, f32, f32);
    vltr_body3d_set_physics_material: unsafe extern "C" fn(VltrNode, f32, f32);
    vltr_body3d_apply_impulse: unsafe extern "C" fn(VltrNode, f32, f32, f32);
    vltr_physics_flush_transforms: unsafe extern "C" fn();
    vltr_physics3d_raycast: unsafe extern "C" fn(f32, f32, f32, f32, f32, f32, u32, VltrNode, *mut VltrRaycastHit3D) -> bool;
    vltr_audio_play_tone: unsafe extern "C" fn(i32, f32, f32, f32, f32);
}

// ---------------------------------------------------------------------------
// 2. Minimal 3D Vector Math Helpers
// ---------------------------------------------------------------------------

#[derive(Clone, Copy, Default)]
struct Vec3 {
    x: f32,
    y: f32,
    z: f32,
}

impl Vec3 {
    const fn new(x: f32, y: f32, z: f32) -> Self {
        Self { x, y, z }
    }

    fn add(self, o: Self) -> Self {
        Self::new(self.x + o.x, self.y + o.y, self.z + o.z)
    }

    fn sub(self, o: Self) -> Self {
        Self::new(self.x - o.x, self.y - o.y, self.z - o.z)
    }

    fn scale(self, s: f32) -> Self {
        Self::new(self.x * s, self.y * s, self.z * s)
    }

    fn len_sq(self) -> f32 {
        self.x * self.x + self.y * self.y + self.z * self.z
    }

    fn len(self) -> f32 {
        self.len_sq().sqrt()
    }

    fn horiz_dist(self, o: Self) -> f32 {
        let dx = self.x - o.x;
        let dz = self.z - o.z;
        (dx * dx + dz * dz).sqrt()
    }

    fn lerp(self, target: Self, t: f32) -> Self {
        Self::new(
            self.x + (target.x - self.x) * t,
            self.y + (target.y - self.y) * t,
            self.z + (target.z - self.z) * t,
        )
    }

    fn move_toward_xz(self, target: Self, max_delta: f32) -> Self {
        let dx = target.x - self.x;
        let dz = target.z - self.z;
        let d = (dx * dx + dz * dz).sqrt();
        if d <= max_delta || d < 1e-5 {
            Self::new(target.x, self.y, target.z)
        } else {
            Self::new(self.x + dx / d * max_delta, self.y, self.z + dz / d * max_delta)
        }
    }
}

/// Stack NUL-terminated UTF-8 buffer helper (zero heap allocations in draw loops).
struct CStrBuf<const N: usize> {
    buf: [u8; N],
}

impl<const N: usize> CStrBuf<N> {
    fn from_str(s: &str) -> Self {
        let mut buf = [0u8; N];
        let bytes = s.as_bytes();
        let copy_len = bytes.len().min(N.saturating_sub(1));
        buf[..copy_len].copy_from_slice(&bytes[..copy_len]);
        Self { buf }
    }

    fn as_ptr(&self) -> *const c_char {
        self.buf.as_ptr() as *const c_char
    }
}

macro_rules! cstr {
    ($lit:expr) => {
        concat!($lit, "\0").as_ptr() as *const c_char
    };
}

// ---------------------------------------------------------------------------
// 3. Aether Reactor 3D Arena Constants & Game State
// ---------------------------------------------------------------------------

const NUM_QUADRANTS: usize = 4;
const NUM_CRATES: usize = 8;

const GRAVITY_3D: f32 = 25.5;
const MOVE_SPEED: f32 = 8.4;
const CARRY_SPEED: f32 = 7.6;
const JUMP_SPEED: f32 = 9.8;
const DASH_SPEED: f32 = 18.5;
const DASH_DURATION: f32 = 0.18;
const DASH_COOLDOWN: f32 = 1.25;
const GROUND_ACCEL: f32 = 44.0;
const AIR_ACCEL: f32 = 18.0;
const FALL_LIMIT_Y: f32 = -6.0;

// Quadrant cardinal unit directions: North (-Z), East (+X), South (+Z), West (-X)
const QUAD_DIRS: [(f32, f32); NUM_QUADRANTS] = [
    (0.0, -1.0),
    (1.0, 0.0),
    (0.0, 1.0),
    (-1.0, 0.0),
];

const BRIDGE_RADIUS: f32 = 12.2;
const SANCTUM_RADIUS: f32 = 22.0;
const CORE_SPAWN_RADIUS: f32 = 24.8;
const SWEEPER_RADIUS: f32 = 21.6;
const RECEPTOR_RADIUS: f32 = 3.15;

#[derive(Clone, Copy, PartialEq, Eq)]
enum CoreStatus {
    AtSanctum,
    Carried,
    Delivered,
}

#[derive(Clone, Copy)]
struct KineticBridge {
    body: VltrNode,
    base_pos: Vec3,
    perp_axis: Vec3,
    half_extents: Vec3,
    amplitude: f32,
    lift_amp: f32,
    speed: f32,
    phase: f32,
    prev_pos: Vec3,
    frame_delta: Vec3,
}

#[derive(Clone, Copy)]
struct SweeperBeam {
    body: VltrNode,
    center: Vec3,
    half_len: f32,
    angle: f32,
    angular_speed: f32,
}

#[derive(Clone, Copy)]
struct EnergyCore {
    visual: VltrNode,
    sanctum_light: VltrNode,
    receptor_mat: VltrResource,
    home_pos: Vec3,
    receptor_pos: Vec3,
    status: CoreStatus,
}

#[derive(Clone, Copy)]
struct SupplyCrate {
    body: VltrNode,
    spawn_pos: Vec3,
    disturbed: bool,
}

struct ReactorGame {
    api: Option<VltrApi>,
    world: VltrNode,
    camera: VltrNode,
    reactor_crystal: VltrNode,
    reactor_ring_outer: VltrNode,
    reactor_ring_inner: VltrNode,
    reactor_light: VltrNode,
    reactor_crystal_mat: VltrResource,
    hud: VltrNode,

    player: VltrNode,
    player_visual: VltrNode,
    drop_shadow: VltrNode,
    player_mat: VltrResource,
    thruster_mat: VltrResource,

    bridges: [KineticBridge; NUM_QUADRANTS],
    sweepers: [SweeperBeam; NUM_QUADRANTS],
    cores: [EnergyCore; NUM_QUADRANTS],
    crates: [SupplyCrate; NUM_CRATES],

    carried_core: Option<usize>,
    cores_delivered: usize,
    reactor_stabilized: bool,
    autoplay: bool,

    cam_pos: Vec3,
    cam_look: Vec3,
    cam_yaw: f32,
    cam_pitch: f32,
    cam_dist: f32,
    mouse_orbiting: bool,

    player_yaw: f32,
    coyote_timer: f32,
    jump_buffer_timer: f32,
    dash_timer: f32,
    dash_cooldown_timer: f32,
    dash_dir: Vec3,
    want_dash: bool,
    hurt_flash: f32,
    delivery_flash: f32,

    elapsed: f64,
    phys_elapsed: f64,
    run_time: f64,
    finish_time: f64,
    dashes_used: u32,
    falls: u32,
    frames: u32,
    physics_frames: u32,
}

impl ReactorGame {
    const fn new() -> Self {
        let zero_vec = Vec3::new(0.0, 0.0, 0.0);
        let empty_bridge = KineticBridge {
            body: VLTR_NULL_NODE,
            base_pos: zero_vec,
            perp_axis: zero_vec,
            half_extents: zero_vec,
            amplitude: 0.0,
            lift_amp: 0.0,
            speed: 1.0,
            phase: 0.0,
            prev_pos: zero_vec,
            frame_delta: zero_vec,
        };
        let empty_sweeper = SweeperBeam {
            body: VLTR_NULL_NODE,
            center: zero_vec,
            half_len: 2.3,
            angle: 0.0,
            angular_speed: 1.4,
        };
        let empty_core = EnergyCore {
            visual: VLTR_NULL_NODE,
            sanctum_light: VLTR_NULL_NODE,
            receptor_mat: VLTR_NULL_RES,
            home_pos: zero_vec,
            receptor_pos: zero_vec,
            status: CoreStatus::AtSanctum,
        };
        let empty_crate = SupplyCrate {
            body: VLTR_NULL_NODE,
            spawn_pos: zero_vec,
            disturbed: false,
        };

        Self {
            api: None,
            world: VLTR_NULL_NODE,
            camera: VLTR_NULL_NODE,
            reactor_crystal: VLTR_NULL_NODE,
            reactor_ring_outer: VLTR_NULL_NODE,
            reactor_ring_inner: VLTR_NULL_NODE,
            reactor_light: VLTR_NULL_NODE,
            reactor_crystal_mat: VLTR_NULL_RES,
            hud: VLTR_NULL_NODE,
            player: VLTR_NULL_NODE,
            player_visual: VLTR_NULL_NODE,
            drop_shadow: VLTR_NULL_NODE,
            player_mat: VLTR_NULL_RES,
            thruster_mat: VLTR_NULL_RES,
            bridges: [empty_bridge; NUM_QUADRANTS],
            sweepers: [empty_sweeper; NUM_QUADRANTS],
            cores: [empty_core; NUM_QUADRANTS],
            crates: [empty_crate; NUM_CRATES],
            carried_core: None,
            cores_delivered: 0,
            reactor_stabilized: false,
            autoplay: false,
            cam_pos: Vec3::new(0.0, 6.694187, 12.948629),
            cam_look: Vec3::new(0.0, 2.30, 2.00),
            cam_yaw: 0.0,
            cam_pitch: 0.54,
            cam_dist: 10.2,
            mouse_orbiting: false,
            player_yaw: 0.0,
            coyote_timer: 0.0,
            jump_buffer_timer: 0.0,
            dash_timer: 0.0,
            dash_cooldown_timer: 0.0,
            dash_dir: Vec3::new(0.0, 0.0, -1.0),
            want_dash: false,
            hurt_flash: 0.0,
            delivery_flash: 0.0,
            elapsed: 0.0,
            phys_elapsed: 0.0,
            run_time: 0.0,
            finish_time: 0.0,
            dashes_used: 0,
            falls: 0,
            frames: 0,
            physics_frames: 0,
        }
    }
}

struct GlobalCell(UnsafeCell<ReactorGame>);
unsafe impl Sync for GlobalCell {}

static GAME: GlobalCell = GlobalCell(UnsafeCell::new(ReactorGame::new()));

#[inline]
unsafe fn game_mut() -> &'static mut ReactorGame {
    &mut *GAME.0.get()
}

// ---------------------------------------------------------------------------
// 4. Gameplay Helpers (Reactor Lighting, Respawn, Reset & Autonomous AI)
// ---------------------------------------------------------------------------

unsafe fn node3d_get_pos(api: &VltrApi, node: VltrNode) -> Vec3 {
    let (mut x, mut y, mut z) = (0.0f32, 0.0f32, 0.0f32);
    (api.vltr_node3d_get_global_position)(node, &mut x, &mut y, &mut z);
    Vec3::new(x, y, z)
}

unsafe fn play_sfx(g: &ReactorGame, wave: i32, start_hz: f32, end_hz: f32, dur_sec: f32, vol: f32) {
    if g.autoplay {
        return;
    }
    let Some(ref api) = g.api else { return };
    if (api.vltr_is_editor_preview)() {
        return;
    }
    (api.vltr_audio_play_tone)(wave, start_hz, end_hz, dur_sec, vol);
}

unsafe fn build_reactor_deck_texture(api: &VltrApi) -> VltrResource {
    const W: usize = 64;
    const H: usize = 64;
    let mut px = [0u8; W * H * 4];
    for y in 0..H {
        for x in 0..W {
            let border = x < 2 || y < 2 || x >= W - 2 || y >= H - 2;
            let sub_seam = x == 32 || y == 32;
            let diag_rivet = (x == 6 || x == W - 7) && (y == 6 || y == H - 7);
            let checker = ((x / 16) + (y / 16)) & 1;
            let (r, g, b) = if border {
                (108u8, 138u8, 178u8)
            } else if diag_rivet {
                (140u8, 210u8, 250u8)
            } else if sub_seam {
                (148u8, 168u8, 198u8)
            } else if checker != 0 {
                (224u8, 232u8, 245u8)
            } else {
                (198u8, 208u8, 224u8)
            };
            let idx = (y * W + x) * 4;
            px[idx] = r;
            px[idx + 1] = g;
            px[idx + 2] = b;
            px[idx + 3] = 255;
        }
    }
    (api.vltr_texture2d_create_rgba)(W as i32, H as i32, px.as_ptr())
}

unsafe fn update_drone_hover_shadow(g: &ReactorGame, ppos: Vec3) {
    let Some(ref api) = g.api else { return };
    if g.drop_shadow == VLTR_NULL_NODE {
        return;
    }
    if (api.vltr_body3d_is_on_floor)(g.player) {
        (api.vltr_node_set_visible)(g.drop_shadow, false);
        return;
    }
    let mut hit = VltrRaycastHit3D::default();
    if (api.vltr_physics3d_raycast)(
        ppos.x,
        ppos.y,
        ppos.z,
        ppos.x,
        ppos.y - 12.0,
        ppos.z,
        0xFFFF_FFFF,
        g.player,
        &mut hit,
    ) && hit.distance >= 1.12
    {
        (api.vltr_node_set_visible)(g.drop_shadow, true);
        (api.vltr_node3d_set_global_position)(
            g.drop_shadow,
            hit.position[0],
            hit.position[1] + 0.04,
            hit.position[2],
        );
        let scale = (1.0 - (hit.distance - 0.85).max(0.0) * 0.09).clamp(0.40, 1.0);
        (api.vltr_node3d_set_scale)(g.drop_shadow, scale, 0.35, scale);
    } else {
        (api.vltr_node_set_visible)(g.drop_shadow, false);
    }
}

unsafe fn sync_reactor_visual_state(g: &mut ReactorGame) {
    let Some(ref api) = g.api else { return };
    let ratio = (g.cores_delivered as f32) / (NUM_QUADRANTS as f32);
    // Interpolate reactor palette: unstable amber -> stabilized cyan -> emerald green
    let (cr, cg, cb, energy) = if g.reactor_stabilized {
        (0.24, 0.98, 0.62, 3.2)
    } else if g.cores_delivered == 0 {
        (1.00, 0.52, 0.16, 1.6)
    } else {
        let r = 0.90 * (1.0 - ratio) + 0.18 * ratio;
        let gr = 0.58 * (1.0 - ratio) + 0.92 * ratio;
        let b = 0.25 * (1.0 - ratio) + 0.98 * ratio;
        (r, gr, b, 1.8 + ratio * 1.1)
    };
    (api.vltr_material3d_set_albedo)(g.reactor_crystal_mat, cr, cg, cb, 1.0);
    (api.vltr_material3d_set_emission)(g.reactor_crystal_mat, cr * 0.72, cg * 0.72, cb * 0.72, energy);
    (api.vltr_light3d_set_color_energy)(g.reactor_light, cr, cg, cb, energy * 1.15);
}

unsafe fn drop_carried_core_to_sanctum(g: &mut ReactorGame) {
    let Some(idx) = g.carried_core.take() else { return };
    let Some(ref api) = g.api else { return };
    g.cores[idx].status = CoreStatus::AtSanctum;
    let hp = g.cores[idx].home_pos;
    (api.vltr_node3d_set_global_position)(g.cores[idx].visual, hp.x, hp.y, hp.z);
    (api.vltr_light3d_set_color_energy)(g.cores[idx].sanctum_light, 1.0, 0.80, 0.22, 1.65);
}

unsafe fn respawn_player_at_hub(g: &mut ReactorGame, hazard_hit: bool) {
    drop_carried_core_to_sanctum(g);
    let Some(ref api) = g.api else { return };
    (api.vltr_node3d_set_global_position)(g.player, 0.0, 1.45, 4.2);
    (api.vltr_body3d_set_velocity)(g.player, 0.0, 0.0, 0.0);
    update_drone_hover_shadow(g, Vec3::new(0.0, 1.45, 4.2));
    g.coyote_timer = 0.0;
    g.jump_buffer_timer = 0.0;
    g.dash_timer = 0.0;
    g.falls += 1;
    if hazard_hit {
        g.hurt_flash = 0.48;
        play_sfx(g, VLTR_WAVE_SAWTOOTH, 240.0, 82.0, 0.22, 0.22);
    } else {
        play_sfx(g, VLTR_WAVE_TRIANGLE, 210.0, 110.0, 0.16, 0.18);
    }
}

unsafe fn reset_full_arena(g: &mut ReactorGame) {
    g.carried_core = None;
    g.cores_delivered = 0;
    g.reactor_stabilized = false;
    g.run_time = 0.0;
    g.finish_time = 0.0;
    g.dashes_used = 0;
    g.falls = 0;
    g.hurt_flash = 0.0;
    g.delivery_flash = 0.0;
    g.dash_timer = 0.0;
    g.dash_cooldown_timer = 0.0;
    g.cam_yaw = 0.0;
    g.cam_pitch = 0.54;
    g.cam_dist = 10.2;
    let cp = g.cam_pitch.cos();
    let sp = g.cam_pitch.sin();
    g.cam_pos = Vec3::new(
        g.cam_yaw.sin() * cp * g.cam_dist,
        1.45 + sp * g.cam_dist,
        4.2 + g.cam_yaw.cos() * cp * g.cam_dist,
    );
    g.cam_look = Vec3::new(-g.cam_yaw.sin() * 2.2, 1.45 + 0.85, 4.2 - g.cam_yaw.cos() * 2.2);

    if let Some(ref api) = g.api {
        for i in 0..NUM_QUADRANTS {
            g.cores[i].status = CoreStatus::AtSanctum;
            let hp = g.cores[i].home_pos;
            (api.vltr_node_set_visible)(g.cores[i].visual, true);
            (api.vltr_node3d_set_global_position)(g.cores[i].visual, hp.x, hp.y, hp.z);
            (api.vltr_light3d_set_color_energy)(g.cores[i].sanctum_light, 1.0, 0.80, 0.22, 1.65);
            (api.vltr_material3d_set_albedo)(g.cores[i].receptor_mat, 0.24, 0.30, 0.40, 1.0);
            (api.vltr_material3d_set_emission)(g.cores[i].receptor_mat, 0.04, 0.07, 0.12, 0.6);
        }
        for i in 0..NUM_CRATES {
            let sp = g.crates[i].spawn_pos;
            (api.vltr_node3d_set_global_position)(g.crates[i].body, sp.x, sp.y, sp.z);
            (api.vltr_body3d_set_velocity)(g.crates[i].body, 0.0, 0.0, 0.0);
            g.crates[i].disturbed = false;
        }
        (api.vltr_node3d_set_global_position)(g.player, 0.0, 1.45, 4.2);
        (api.vltr_body3d_set_velocity)(g.player, 0.0, 0.0, 0.0);
        update_drone_hover_shadow(g, Vec3::new(0.0, 1.45, 4.2));
        (api.vltr_node3d_look_at_from)(
            g.camera,
            g.cam_pos.x,
            g.cam_pos.y,
            g.cam_pos.z,
            g.cam_look.x,
            g.cam_look.y,
            g.cam_look.z,
        );
        (api.vltr_physics_flush_transforms)();
    }
    sync_reactor_visual_state(g);
}

/// Autonomous Rust AI navigator: fetches each outer core across its moving kinetic bridge,
/// jumps rotating laser sweepers, and returns the core to the central reactor hub.
unsafe fn compute_rust_ai_controls(
    g: &ReactorGame,
    ppos: Vec3,
    on_floor: bool,
) -> (Vec3, bool, bool) {
    let Some(ref api) = g.api else {
        return (Vec3::default(), false, false);
    };

    let target_quad = if let Some(c) = g.carried_core {
        c
    } else {
        let mut pick = 0;
        for i in 0..NUM_QUADRANTS {
            if g.cores[i].status == CoreStatus::AtSanctum {
                pick = i;
                break;
            }
        }
        pick
    };

    let t = g.phys_elapsed as f32;
    let (dx_u, dz_u) = QUAD_DIRS[target_quad];
    let radial_dist = ppos.x * dx_u + ppos.z * dz_u;
    let br = &g.bridges[target_quad];
    let bridge_pos = node3d_get_pos(api, br.body);
    let bridge_lat = bridge_pos.x * (-dz_u) + bridge_pos.z * dx_u;
    // Exact analytic bridge lateral offset ~0.52s ahead (landing time after run-up + jump)
    let pred_bridge_lat = (((t + 0.52) * br.speed + br.phase).sin() * br.amplitude).clamp(-2.05, 2.05);
    let player_lat = ppos.x * (-dz_u) + ppos.z * dx_u;

    let mut want_jump = false;
    let mut want_dash = false;
    let goal: Vec3;

    if g.carried_core.is_none() {
        // Outbound: Central Hub (edge r = 7.3) -> KineticBridge (r = 9.4..15.0) -> Sanctum (edge r = 16.8, core r = 23.2)
        if radial_dist < 4.6 {
            let stage_lat = pred_bridge_lat.clamp(-1.8, 1.8);
            goal = Vec3::new(
                dx_u * 5.4 - dz_u * stage_lat,
                ppos.y,
                dz_u * 5.4 + dx_u * stage_lat,
            );
        } else if radial_dist < 8.6 {
            // Stage at r = 5.4 for a full 1.6m sprint before jumping right at the r = 7.3 ledge
            let aligned = (pred_bridge_lat - player_lat).abs() < 0.95;
            let lat_x = -dz_u * pred_bridge_lat;
            let lat_z = dx_u * pred_bridge_lat;
            if !aligned && radial_dist < 6.4 {
                goal = Vec3::new(dx_u * 5.4 + lat_x, ppos.y, dz_u * 5.4 + lat_z);
            } else {
                goal = Vec3::new(dx_u * 11.2 + lat_x, ppos.y, dz_u * 11.2 + lat_z);
                if on_floor && radial_dist > 6.85 {
                    want_jump = true;
                }
            }
        } else if radial_dist < 15.9 {
            // Sprint across the moving bridge and leap near its outer edge (r = 14.5..15.0) onto the Sanctum deck
            let keep_lat = bridge_lat.clamp(-1.5, 1.5);
            goal = Vec3::new(
                dx_u * 18.4 - dz_u * (keep_lat * 0.6),
                ppos.y,
                dz_u * 18.4 + dx_u * (keep_lat * 0.6),
            );
            if on_floor && radial_dist > 14.45 {
                want_jump = true;
            }
        } else if radial_dist < 22.8 {
            // Bypass the central sweeper pylon laterally at lat = +/-1.55 while vaulting over its spinning laser blade
            let bypass_lat = if player_lat < -0.2 { -1.55 } else { 1.55 };
            goal = Vec3::new(
                dx_u * 23.6 - dz_u * bypass_lat,
                ppos.y,
                dz_u * 23.6 + dx_u * bypass_lat,
            );
        } else {
            goal = g.cores[target_quad].home_pos;
        }
    } else {
        // Inbound: Sanctum (inner edge r = 16.8) -> KineticBridge (r = 15.0..9.4) -> Central Hub Receptor (r < 3.45)
        if radial_dist > 20.2 {
            // Clear the sweeper zone via lateral lane toward the 4.8m Sanctum staging apron (r = 18.4)
            let bypass_lat = if player_lat < -0.2 { -1.55 } else { 1.55 };
            goal = Vec3::new(
                dx_u * 18.6 - dz_u * bypass_lat,
                ppos.y,
                dz_u * 18.6 + dx_u * bypass_lat,
            );
        } else if radial_dist > 15.9 {
            // Must align on the floor at r = 18.4 before committing to the r = 16.8 Sanctum ledge jump
            let aligned = (pred_bridge_lat - player_lat).abs() < 0.85;
            let lat_x = -dz_u * pred_bridge_lat;
            let lat_z = dx_u * pred_bridge_lat;
            if (!aligned || !on_floor) && radial_dist > 16.95 {
                goal = Vec3::new(dx_u * 18.4 + lat_x, ppos.y, dz_u * 18.4 + lat_z);
            } else {
                goal = Vec3::new(dx_u * 13.0 + lat_x, ppos.y, dz_u * 13.0 + lat_z);
                if on_floor && radial_dist < 17.30 {
                    want_jump = true;
                }
            }
        } else if radial_dist > 8.5 {
            // Ride bridge inward and leap near its inner edge (r = 9.95..9.4) onto the Central Hub deck
            let keep_lat = bridge_lat.clamp(-1.5, 1.5);
            goal = Vec3::new(
                dx_u * 5.0 - dz_u * (keep_lat * 0.4),
                ppos.y,
                dz_u * 5.0 + dx_u * (keep_lat * 0.4),
            );
            if on_floor && radial_dist < 9.95 {
                want_jump = true;
            }
        } else {
            goal = Vec3::new(dx_u * 2.2, ppos.y, dz_u * 2.2);
            if on_floor && g.dash_cooldown_timer <= 0.0 && radial_dist > 3.55 && radial_dist < 7.1 {
                want_dash = true;
            }
        }
    }

    // Vault cleanly over the rotating laser sweeper if approaching its spinning blade
    let sw = &g.sweepers[target_quad];
    let rel = ppos.sub(sw.center);
    if rel.horiz_dist(Vec3::default()) < sw.half_len + 1.25 && on_floor {
        let lead_angle = sw.angle + sw.angular_speed * 0.24;
        for ang in [sw.angle, lead_angle] {
            let ca = (-ang).cos();
            let sa = (-ang).sin();
            let lx = (rel.x * ca + rel.z * sa).abs();
            let lz = (-rel.x * sa + rel.z * ca).abs();
            if lx < sw.half_len + 0.55 && lz < 1.50 {
                want_jump = true;
            }
        }
    }

    let to_goal = Vec3::new(goal.x - ppos.x, 0.0, goal.z - ppos.z);
    let d = to_goal.len();
    let wish = if d > 0.08 {
        to_goal.scale(1.0 / d)
    } else {
        Vec3::default()
    };
    (wish, want_jump, want_dash)
}

// ---------------------------------------------------------------------------
// 5. C-ABI Input & Immediate-Mode 2D HUD + Tactical Mini-Radar Callbacks
// ---------------------------------------------------------------------------

unsafe extern "C" fn on_key_event(keycode: i32, pressed: bool, echo: bool, _ud: *mut c_void) {
    if !pressed || echo {
        return;
    }
    let g = game_mut();
    if keycode == VLTR_KEY_ESCAPE {
        if let Some(ref api) = g.api {
            (api.vltr_quit)();
        }
    } else if keycode == VLTR_KEY_TAB {
        g.autoplay = !g.autoplay;
    } else if keycode == VLTR_KEY_R {
        if g.reactor_stabilized {
            reset_full_arena(g);
        } else {
            respawn_player_at_hub(g, false);
        }
    } else if keycode == VLTR_KEY_SPACE {
        g.jump_buffer_timer = 0.16;
    } else if keycode == VLTR_KEY_SHIFT || keycode == VLTR_KEY_F {
        g.want_dash = true;
    }
}

unsafe extern "C" fn on_mouse_button(
    button: i32,
    pressed: bool,
    _x: f32,
    _y: f32,
    _ud: *mut c_void,
) {
    let g = game_mut();
    if button == VLTR_MOUSE_LEFT || button == VLTR_MOUSE_RIGHT || button == VLTR_MOUSE_MIDDLE {
        g.mouse_orbiting = pressed;
    } else if pressed && button == VLTR_MOUSE_WHEEL_UP {
        g.cam_dist = (g.cam_dist * 0.90).clamp(5.0, 22.0);
    } else if pressed && button == VLTR_MOUSE_WHEEL_DOWN {
        g.cam_dist = (g.cam_dist * 1.11).clamp(5.0, 22.0);
    }
}

unsafe extern "C" fn on_mouse_motion(
    _x: f32,
    _y: f32,
    rel_x: f32,
    rel_y: f32,
    _ud: *mut c_void,
) {
    let g = game_mut();
    if g.mouse_orbiting {
        g.cam_yaw -= rel_x * 0.0065;
        g.cam_pitch = (g.cam_pitch + rel_y * 0.0065).clamp(0.16, 1.28);
    }
}

unsafe extern "C" fn on_draw_hud(canvas: VltrNode, _ud: *mut c_void) {
    let g = game_mut();
    let Some(ref api) = g.api else { return };

    let (mut w, mut h) = (1152.0f32, 648.0f32);
    (api.vltr_window_get_size)(&mut w, &mut h);
    if w < 128.0 || h < 128.0 {
        w = 1152.0;
        h = 648.0;
    }

    // Hurt / delivery screen tint flashes
    if g.hurt_flash > 0.0 {
        let a = (g.hurt_flash * 0.50).clamp(0.0, 0.30);
        (api.vltr_draw_rect)(canvas, 0.0, 0.0, w, h, 0.96, 0.20, 0.24, a, true, 1.0);
    } else if g.delivery_flash > 0.0 {
        let a = (g.delivery_flash * 0.40).clamp(0.0, 0.22);
        (api.vltr_draw_rect)(canvas, 0.0, 0.0, w, h, 0.22, 0.98, 0.64, a, true, 1.0);
    }

    // Top HUD status bar
    (api.vltr_draw_rect)(canvas, 16.0, 12.0, w - 32.0, 50.0, 0.04, 0.07, 0.13, 0.84, true, 1.0);

    let shown_time = if g.reactor_stabilized { g.finish_time } else { g.run_time };
    let title_str = format!("AETHER REACTOR 3D [RUST]   TIME: {:05.2}s", shown_time);
    let title_c = CStrBuf::<96>::from_str(&title_str);
    (api.vltr_draw_text_outlined)(
        canvas,
        28.0,
        43.0,
        title_c.as_ptr(),
        16,
        3,
        0.94,
        0.98,
        1.0,
        1.0,
        0.02,
        0.04,
        0.09,
        0.95,
    );

    // Reactor core delivery progress bar
    let bar_x = 392.0;
    let bar_w = (w * 0.17).clamp(110.0, 210.0);
    let pct = (g.cores_delivered as f32) / (NUM_QUADRANTS as f32);
    (api.vltr_draw_rect)(canvas, bar_x, 29.0, bar_w, 16.0, 0.13, 0.17, 0.24, 1.0, true, 1.0);
    let (br, bg, bb) = if g.reactor_stabilized {
        (0.24, 0.96, 0.58)
    } else {
        (0.22, 0.84, 0.98)
    };
    (api.vltr_draw_rect)(
        canvas,
        bar_x + 2.0,
        31.0,
        (bar_w - 4.0) * pct,
        12.0,
        br,
        bg,
        bb,
        1.0,
        true,
        1.0,
    );

    // Dash readiness mini-gauge + telemetry readout
    let dash_ready = (1.0 - (g.dash_cooldown_timer / DASH_COOLDOWN).clamp(0.0, 1.0)).clamp(0.0, 1.0);
    let carry_label = match g.carried_core {
        Some(idx) => format!("CARRYING CORE #{} -> HUB!", idx + 1),
        None if g.reactor_stabilized => String::from("ALL CORES LOCKED"),
        None => String::from("SEEK OUTER CORE"),
    };
    let stats_str = format!(
        "CORES: {}/{}   DASH: {:3.0}%   FALLS: {}   {}   [{}]",
        g.cores_delivered,
        NUM_QUADRANTS,
        dash_ready * 100.0,
        g.falls,
        carry_label,
        if g.autoplay { "AUTO-AI" } else { "MANUAL" }
    );
    let stats_c = CStrBuf::<160>::from_str(&stats_str);
    (api.vltr_draw_text)(
        canvas,
        bar_x + bar_w + 16.0,
        43.0,
        stats_c.as_ptr(),
        14,
        0.80,
        0.93,
        1.0,
        0.96,
    );

    // Top-right 2D Tactical Mini-Radar
    let radar_r = 56.0;
    let radar_cx = w - radar_r - 26.0;
    let radar_cy = 74.0 + radar_r;
    let map_scale = radar_r / 27.0;

    (api.vltr_draw_circle)(canvas, radar_cx, radar_cy, radar_r + 4.0, 0.04, 0.08, 0.14, 0.84);
    (api.vltr_draw_circle_ex)(
        canvas,
        radar_cx,
        radar_cy,
        radar_r + 4.0,
        0.24,
        0.66,
        0.96,
        0.72,
        false,
        1.8,
    );
    // Dash charge arc around outer radar bezel
    if dash_ready > 0.02 {
        (api.vltr_draw_arc)(
            canvas,
            radar_cx,
            radar_cy,
            radar_r + 7.0,
            -PI * 0.5,
            -PI * 0.5 + TAU * dash_ready,
            28,
            0.26,
            0.94,
            0.88,
            0.86,
            2.4,
        );
    }
    (api.vltr_draw_circle)(canvas, radar_cx, radar_cy, 7.2 * map_scale, 0.14, 0.22, 0.34, 0.95);
    (api.vltr_draw_circle_ex)(
        canvas,
        radar_cx,
        radar_cy,
        SANCTUM_RADIUS * map_scale,
        0.18,
        0.30,
        0.46,
        0.55,
        false,
        1.0,
    );
    (api.vltr_draw_line)(
        canvas,
        radar_cx - radar_r,
        radar_cy,
        radar_cx + radar_r,
        radar_cy,
        0.16,
        0.25,
        0.38,
        0.7,
        1.0,
    );
    (api.vltr_draw_line)(
        canvas,
        radar_cx,
        radar_cy - radar_r,
        radar_cx,
        radar_cy + radar_r,
        0.16,
        0.25,
        0.38,
        0.7,
        1.0,
    );

    // Draw moving bridges & outer energy cores on radar
    for i in 0..NUM_QUADRANTS {
        let bp = node3d_get_pos(api, g.bridges[i].body);
        let bx = radar_cx + bp.x * map_scale;
        let by = radar_cy + bp.z * map_scale;
        (api.vltr_draw_rect)(canvas, bx - 4.0, by - 4.0, 8.0, 8.0, 0.48, 0.42, 0.86, 0.95, true, 1.0);

        let cp = g.cores[i].home_pos;
        let cx = radar_cx + cp.x * map_scale;
        let cy = radar_cy + cp.z * map_scale;
        let (cr, cg, cb) = match g.cores[i].status {
            CoreStatus::AtSanctum => (1.0, 0.84, 0.22),
            CoreStatus::Carried => (0.22, 0.88, 1.0),
            CoreStatus::Delivered => (0.24, 0.96, 0.58),
        };
        (api.vltr_draw_circle)(canvas, cx, cy, 4.5, cr, cg, cb, 1.0);
    }

    // Player directional triangle chevron + camera FOV sector arc on radar
    let ppos = node3d_get_pos(api, g.player);
    let px = (radar_cx + ppos.x * map_scale).clamp(radar_cx - radar_r, radar_cx + radar_r);
    let py = (radar_cy + ppos.z * map_scale).clamp(radar_cy - radar_r, radar_cy + radar_r);
    let cam_ang = (-g.cam_yaw.cos()).atan2(-g.cam_yaw.sin());
    (api.vltr_draw_arc)(
        canvas,
        px,
        py,
        13.5,
        cam_ang - 0.48,
        cam_ang + 0.48,
        12,
        0.30,
        0.94,
        1.0,
        0.75,
        1.8,
    );
    let fx = -g.player_yaw.sin();
    let fy = -g.player_yaw.cos();
    let rx = -fy;
    let ry = fx;
    (api.vltr_draw_triangle)(
        canvas,
        px + fx * 6.2,
        py + fy * 6.2,
        px - fx * 4.2 + rx * 3.6,
        py - fy * 4.2 + ry * 3.6,
        px - fx * 4.2 - rx * 3.6,
        py - fy * 4.2 - ry * 3.6,
        0.96,
        0.99,
        1.0,
        1.0,
        true,
        1.0,
    );

    // Bottom controls legend bar
    (api.vltr_draw_rect)(
        canvas,
        16.0,
        h - 38.0,
        w - 32.0,
        26.0,
        0.04,
        0.07,
        0.13,
        0.74,
        true,
        1.0,
    );
    (api.vltr_draw_text)(
        canvas,
        28.0,
        h - 20.0,
        cstr!("WASD / Arrows: Move   SPACE: Jump   SHIFT / F: Magnetic Dash   Mouse Drag / Q / E: Orbit   TAB: Toggle Rust AI   R: Reset   ESC: Quit"),
        13,
        0.74,
        0.86,
        0.98,
        0.94,
    );

    // Completion banner when all 4 Aether Cores are locked into the Reactor
    if g.reactor_stabilized {
        let bw = 540.0;
        let bh = 140.0;
        let bx = w * 0.5 - bw * 0.5;
        let by = h * 0.5 - bh * 0.5;
        (api.vltr_draw_rect)(canvas, bx, by, bw, bh, 0.05, 0.09, 0.16, 0.94, true, 1.0);
        (api.vltr_draw_rect)(canvas, bx, by, bw, bh, 0.26, 0.96, 0.62, 0.85, false, 2.0);
        (api.vltr_draw_text)(
            canvas,
            bx + 116.0,
            by + 46.0,
            cstr!("REACTOR STABILIZED!"),
            24,
            0.30,
            1.0,
            0.66,
            1.0,
        );

        let disturbed = g.crates.iter().filter(|c| c.disturbed).count();
        let sum = format!(
            "Clear Time: {:.2}s   |   Dashes: {}   |   Crates Knocked: {}/{}",
            g.finish_time, g.dashes_used, disturbed, NUM_CRATES
        );
        let sum_c = CStrBuf::<160>::from_str(&sum);
        (api.vltr_draw_text)(
            canvas,
            bx + 54.0,
            by + 84.0,
            sum_c.as_ptr(),
            16,
            0.92,
            0.97,
            1.0,
            1.0,
        );
        (api.vltr_draw_text)(
            canvas,
            bx + 122.0,
            by + 116.0,
            cstr!("Press R to Play Again or ESC to Quit"),
            15,
            0.75,
            0.88,
            1.0,
            0.95,
        );
    }
}

// ---------------------------------------------------------------------------
// 6. Exported Voltaire C-ABI Entrypoints
// ---------------------------------------------------------------------------

#[no_mangle]
pub unsafe extern "C" fn vltr_game_init(root: VltrNode, get_proc: VltrGetProcAddress) {
    let g = game_mut();
    *g = ReactorGame::new();

    let Some(loader) = get_proc else { return };
    let Some(api) = VltrApi::load(loader) else { return };

    let abi_ver = (api.vltr_abi_version)();
    if abi_ver != VLTR_ABI_VERSION {
        (api.vltr_log_error)(cstr!("rust_reactor_3d: Voltaire C ABI version mismatch!"));
    }

    if let Ok(val) = std::env::var("RUST_REACTOR_AUTOPLAY") {
        g.autoplay = !val.is_empty() && val != "0";
    }

    (api.vltr_window_set_title)(cstr!("Aether Reactor 3D — Pure Rust Gameplay Module (Voltaire C ABI)"));

    // 1. 3D World Root, Deep-Space Environment & Directional Sun
    let world = (api.vltr_node3d_create)(cstr!("AetherReactor3D"), root);
    g.world = world;

    let env = (api.vltr_environment_create)(
        cstr!("ReactorEnvironment"),
        0.05,
        0.08,
        0.15,
        0.50,
        0.62,
        0.80,
        0.64,
        world,
    );
    (api.vltr_environment_set_tonemap)(env, VLTR_TONEMAP_ACES, 1.0);
    (api.vltr_environment_set_fog)(env, true, 0.05, 0.09, 0.17, 0.0045);

    let sun = (api.vltr_light3d_create_directional)(
        cstr!("SunLight3D"),
        1.0,
        0.96,
        0.90,
        1.38,
        true,
        world,
    );
    (api.vltr_node3d_look_at_from)(sun, 18.0, 28.0, 16.0, 0.0, 0.0, 0.0);

    let core_spot = (api.vltr_light3d_create_spot)(
        cstr!("ReactorOverheadSpot3D"),
        0.0,
        12.5,
        0.0,
        0.58,
        0.86,
        1.0,
        2.4,
        20.0,
        36.0,
        false,
        world,
    );
    (api.vltr_node3d_look_at_from)(core_spot, 0.0, 12.5, 0.0, 0.0, 0.0, 0.01);

    // 2. Shared PBR Materials + Procedural RGBA8 Deck Panel Texture
    let deck_tex = build_reactor_deck_texture(&api);
    let mat_hub = (api.vltr_material3d_create)(0.26, 0.33, 0.44, 0.56, 0.18, 0.0, 0.0, 0.0, 1.0);
    let mat_trim = (api.vltr_material3d_create)(0.26, 0.36, 0.50, 0.44, 0.24, 0.0, 0.0, 0.0, 1.0);
    let mat_sanctum = (api.vltr_material3d_create)(0.30, 0.38, 0.50, 0.50, 0.20, 0.0, 0.0, 0.0, 1.0);
    if deck_tex != VLTR_NULL_RES {
        (api.vltr_material3d_set_texture)(mat_hub, deck_tex, false);
        (api.vltr_material3d_set_uv_scale)(mat_hub, 6.0, 6.0, 0.0, 0.0);
        (api.vltr_material3d_set_texture)(mat_sanctum, deck_tex, false);
        (api.vltr_material3d_set_uv_scale)(mat_sanctum, 4.0, 4.0, 0.0, 0.0);
    }
    let mat_bridge = (api.vltr_material3d_create)(0.34, 0.30, 0.60, 0.42, 0.22, 0.05, 0.04, 0.14, 1.0);
    let mat_ring = (api.vltr_material3d_create)(0.78, 0.86, 0.96, 0.28, 0.55, 0.08, 0.16, 0.28, 1.0);
    let mat_laser = (api.vltr_material3d_create)(0.98, 0.26, 0.30, 0.25, 0.20, 0.72, 0.08, 0.12, 1.45);
    let mat_core = (api.vltr_material3d_create)(1.00, 0.84, 0.22, 0.18, 0.55, 0.76, 0.50, 0.06, 1.60);
    let mat_crate = (api.vltr_material3d_create)(0.90, 0.58, 0.22, 0.50, 0.10, 0.0, 0.0, 0.0, 1.0);

    g.reactor_crystal_mat =
        (api.vltr_material3d_create)(1.00, 0.52, 0.16, 0.18, 0.40, 0.72, 0.34, 0.08, 1.60);
    g.player_mat =
        (api.vltr_material3d_create)(0.18, 0.86, 0.98, 0.26, 0.25, 0.05, 0.30, 0.44, 1.10);
    g.thruster_mat =
        (api.vltr_material3d_create)(0.32, 0.94, 1.00, 0.20, 0.40, 0.18, 0.66, 0.84, 1.45);

    // 3. Central Reactor Hub & Pedestal Ring
    (api.vltr_body3d_create_box)(
        cstr!("CentralReactorDeck"),
        VLTR_BODY_STATIC,
        0.0,
        -0.5,
        0.0,
        14.6,
        1.0,
        14.6,
        mat_hub,
        world,
    );
    (api.vltr_body3d_create_box)(
        cstr!("ReactorCorePlinth"),
        VLTR_BODY_STATIC,
        0.0,
        0.12,
        0.0,
        4.2,
        0.28,
        4.2,
        mat_trim,
        world,
    );

    g.reactor_crystal = (api.vltr_mesh3d_create_sphere)(
        cstr!("ReactorCrystal"),
        0.92,
        g.reactor_crystal_mat,
        world,
    );
    (api.vltr_node3d_set_cast_shadows)(g.reactor_crystal, false);
    (api.vltr_node3d_set_position)(g.reactor_crystal, 0.0, 2.35, 0.0);

    // Two smooth 3D torus gyroscopic containment hoops + extruded 3D reactor header
    g.reactor_ring_outer = (api.vltr_node3d_create)(cstr!("ContainmentGyroOuter"), world);
    (api.vltr_node3d_set_position)(g.reactor_ring_outer, 0.0, 2.35, 0.0);
    let outer_torus = (api.vltr_mesh3d_create_torus)(
        cstr!("GyroOuterTorus"),
        1.48,
        1.68,
        32,
        14,
        mat_ring,
        g.reactor_ring_outer,
    );
    (api.vltr_node3d_set_rotation)(outer_torus, PI * 0.5, 0.0, 0.0);

    g.reactor_ring_inner = (api.vltr_node3d_create)(cstr!("ContainmentGyroInner"), world);
    (api.vltr_node3d_set_position)(g.reactor_ring_inner, 0.0, 2.35, 0.0);
    let inner_torus = (api.vltr_mesh3d_create_torus)(
        cstr!("GyroInnerTorus"),
        1.12,
        1.28,
        28,
        12,
        mat_ring,
        g.reactor_ring_inner,
    );
    (api.vltr_node3d_set_rotation)(inner_torus, 0.0, 0.0, PI * 0.5);

    let title_3d = (api.vltr_mesh3d_create_text)(
        cstr!("ReactorTitle3D"),
        cstr!("AETHER CORE"),
        26,
        0.014,
        0.10,
        mat_ring,
        world,
    );
    (api.vltr_node3d_set_cast_shadows)(title_3d, false);
    (api.vltr_node3d_set_position)(title_3d, 0.0, 4.75, 0.0);

    g.reactor_light = (api.vltr_light3d_create_omni)(
        cstr!("ReactorOmniLight"),
        0.0,
        3.2,
        0.0,
        1.0,
        0.52,
        0.16,
        1.8,
        15.0,
        world,
    );

    // 4. Four Radial Quadrant Bridges, Sanctums, Sweepers, Receptors & Supply Crates
    let quad_names = ["North", "East", "South", "West"];
    for i in 0..NUM_QUADRANTS {
        let (dx, dz) = QUAD_DIRS[i];
        let perp = Vec3::new(-dz, 0.0, dx);

        // Cylindrical receptor column + torus socket ring on Central Hub perimeter
        let rec_mat =
            (api.vltr_material3d_create)(0.24, 0.30, 0.40, 0.36, 0.25, 0.04, 0.07, 0.12, 0.6);
        let rec_pos = Vec3::new(dx * RECEPTOR_RADIUS, 0.85, dz * RECEPTOR_RADIUS);
        let rec_name = CStrBuf::<40>::from_str(&format!("ReceptorPillar_{}", quad_names[i]));
        let pillar = (api.vltr_mesh3d_create_cylinder)(
            rec_name.as_ptr(),
            0.29,
            0.35,
            1.70,
            20,
            rec_mat,
            world,
        );
        (api.vltr_node3d_set_position)(pillar, rec_pos.x, rec_pos.y, rec_pos.z);

        let socket_name = CStrBuf::<40>::from_str(&format!("ReceptorSocket_{}", quad_names[i]));
        let socket = (api.vltr_mesh3d_create_torus)(
            socket_name.as_ptr(),
            0.26,
            0.38,
            16,
            8,
            rec_mat,
            world,
        );
        (api.vltr_node3d_set_cast_shadows)(socket, false);
        (api.vltr_node3d_set_position)(socket, rec_pos.x, 1.72, rec_pos.z);

        // Moving Kinetic Bridge spanning Central Hub <-> Outer Sanctum
        let bridge_base = Vec3::new(dx * BRIDGE_RADIUS, 0.05, dz * BRIDGE_RADIUS);
        let b_amp = 2.05f32;
        let b_lift_amp = 0.22f32;
        let b_phase = (i as f32) * 1.35;
        let bridge_init_pos = Vec3::new(
            bridge_base.x + perp.x * (b_phase.sin() * b_amp),
            bridge_base.y + b_phase.cos() * b_lift_amp,
            bridge_base.z + perp.z * (b_phase.sin() * b_amp),
        );
        let b_sx = if dx.abs() > 0.5 { 5.6 } else { 4.8 };
        let b_sz = if dz.abs() > 0.5 { 5.6 } else { 4.8 };
        let b_name = CStrBuf::<40>::from_str(&format!("KineticBridge_{}", quad_names[i]));
        let bridge_body = (api.vltr_body3d_create_box)(
            b_name.as_ptr(),
            VLTR_BODY_ANIMATABLE,
            bridge_init_pos.x,
            bridge_init_pos.y,
            bridge_init_pos.z,
            b_sx,
            0.76,
            b_sz,
            mat_bridge,
            world,
        );
        g.bridges[i] = KineticBridge {
            body: bridge_body,
            base_pos: bridge_base,
            perp_axis: perp,
            half_extents: Vec3::new(b_sx * 0.5, 0.38, b_sz * 0.5),
            amplitude: b_amp,
            lift_amp: b_lift_amp,
            speed: 1.15 + (i as f32) * 0.08,
            phase: b_phase,
            prev_pos: bridge_init_pos,
            frame_delta: Vec3::default(),
        };

        // Elevated Outer Quadrant Sanctum Deck (top surface Y = 1.05, inner edge r = 16.8, outer edge r = 27.2)
        let sanc_pos = Vec3::new(dx * SANCTUM_RADIUS, 0.55, dz * SANCTUM_RADIUS);
        let s_name = CStrBuf::<40>::from_str(&format!("SanctumDeck_{}", quad_names[i]));
        (api.vltr_body3d_create_box)(
            s_name.as_ptr(),
            VLTR_BODY_STATIC,
            sanc_pos.x,
            sanc_pos.y,
            sanc_pos.z,
            10.4,
            1.0,
            10.4,
            mat_sanctum,
            world,
        );

        // Twin cylindrical + cone-tipped beacon pylons flanking the Core Pedestal
        for side in [-1.0f32, 1.0f32] {
            let py_pos = Vec3::new(
                dx * (CORE_SPAWN_RADIUS + 0.8) + perp.x * (side * 2.1),
                2.25,
                dz * (CORE_SPAWN_RADIUS + 0.8) + perp.z * (side * 2.1),
            );
            let py_name = CStrBuf::<48>::from_str(&format!(
                "SanctumPylon_{}_{}",
                quad_names[i],
                if side < 0.0 { "L" } else { "R" }
            ));
            let pylon = (api.vltr_mesh3d_create_cylinder)(
                py_name.as_ptr(),
                0.17,
                0.23,
                2.40,
                16,
                mat_trim,
                world,
            );
            (api.vltr_node3d_set_position)(pylon, py_pos.x, py_pos.y, py_pos.z);

            let tip_name = CStrBuf::<48>::from_str(&format!(
                "SanctumPylonTip_{}_{}",
                quad_names[i],
                if side < 0.0 { "L" } else { "R" }
            ));
            let tip = (api.vltr_mesh3d_create_cylinder)(
                tip_name.as_ptr(),
                0.0,
                0.24,
                0.55,
                16,
                mat_ring,
                world,
            );
            (api.vltr_node3d_set_position)(tip, py_pos.x, py_pos.y + 1.48, py_pos.z);
        }

        // Rotating Laser Sweeper Hazard guarding the Sanctum (hub pylon collider + spinning laser emitter bar)
        let sw_center = Vec3::new(dx * SWEEPER_RADIUS, 1.44, dz * SWEEPER_RADIUS);
        let sw_name = CStrBuf::<40>::from_str(&format!("LaserSweeper_{}", quad_names[i]));
        let sw_body = (api.vltr_body3d_create_box)(
            sw_name.as_ptr(),
            VLTR_BODY_ANIMATABLE,
            sw_center.x,
            sw_center.y,
            sw_center.z,
            0.62,
            0.78,
            0.62,
            mat_trim,
            world,
        );
        let beam_name = CStrBuf::<40>::from_str(&format!("SweeperBeam_{}", quad_names[i]));
        let beam_mesh = (api.vltr_mesh3d_create_box)(
            beam_name.as_ptr(),
            4.3,
            0.26,
            0.28,
            mat_laser,
            sw_body,
        );
        (api.vltr_node3d_set_cast_shadows)(beam_mesh, false);
        (api.vltr_node3d_set_position)(beam_mesh, 0.0, 0.0, 0.0);

        let sw_angle = (i as f32) * 0.8;
        (api.vltr_node3d_set_rotation)(sw_body, 0.0, sw_angle, 0.0);

        g.sweepers[i] = SweeperBeam {
            body: sw_body,
            center: sw_center,
            half_len: 2.15,
            angle: sw_angle,
            angular_speed: if i % 2 == 0 { 1.38 } else { -1.46 },
        };

        // Collectible Aether Energy Core + Sanctum Omni Beacon Light
        let core_pos = Vec3::new(dx * CORE_SPAWN_RADIUS, 2.05, dz * CORE_SPAWN_RADIUS);
        let core_init_bob = ((i as f32) * 1.2).sin() * 0.16;
        let core_name = CStrBuf::<40>::from_str(&format!("EnergyCore_{}", i + 1));
        let core_vis = (api.vltr_mesh3d_create_sphere)(
            core_name.as_ptr(),
            0.40,
            mat_core,
            world,
        );
        (api.vltr_node3d_set_cast_shadows)(core_vis, false);
        (api.vltr_node3d_set_position)(core_vis, core_pos.x, core_pos.y + core_init_bob, core_pos.z);

        let light_name = CStrBuf::<40>::from_str(&format!("SanctumLight_{}", i + 1));
        let s_light = (api.vltr_light3d_create_omni)(
            light_name.as_ptr(),
            core_pos.x,
            core_pos.y + 1.1,
            core_pos.z,
            1.0,
            0.80,
            0.22,
            1.65,
            9.5,
            world,
        );

        g.cores[i] = EnergyCore {
            visual: core_vis,
            sanctum_light: s_light,
            receptor_mat: rec_mat,
            home_pos: core_pos,
            receptor_pos: Vec3::new(rec_pos.x, 2.05, rec_pos.z),
            status: CoreStatus::AtSanctum,
        };

        // Pair of Dynamic Jolt 3D Rigid Physics Crates per Quadrant (1 on Hub edge, 1 on Sanctum)
        let crate_a_pos = Vec3::new(
            dx * 5.2 + perp.x * 1.55,
            0.55,
            dz * 5.2 + perp.z * 1.55,
        );
        let crate_b_pos = Vec3::new(
            dx * (SANCTUM_RADIUS - 2.6) - perp.x * 2.1,
            1.60,
            dz * (SANCTUM_RADIUS - 2.6) - perp.z * 2.1,
        );
        for (sub_idx, cpos) in [(0usize, crate_a_pos), (1usize, crate_b_pos)] {
            let ci = i * 2 + sub_idx;
            let cname = CStrBuf::<40>::from_str(&format!("SupplyCrate_{}", ci + 1));
            let cbody = (api.vltr_body3d_create_box)(
                cname.as_ptr(),
                VLTR_BODY_RIGID,
                cpos.x,
                cpos.y,
                cpos.z,
                0.92,
                0.92,
                0.92,
                mat_crate,
                world,
            );
            (api.vltr_body3d_set_mass)(cbody, 0.65);
            (api.vltr_body3d_set_physics_material)(cbody, 0.72, 0.18);
            (api.vltr_body3d_set_damping)(cbody, 0.22, 0.32);
            g.crates[ci] = SupplyCrate {
                body: cbody,
                spawn_pos: cpos,
                disturbed: false,
            };
        }
    }

    // 5. Player Character Controller (`VLTR_BODY_CHARACTER`) + Multi-Part 3D Hover-Drone Rig
    g.player = (api.vltr_body3d_create_capsule)(
        cstr!("RustDronePlayer3D"),
        VLTR_BODY_CHARACTER,
        0.0,
        1.45,
        4.2,
        0.42,
        1.70,
        VLTR_NULL_RES,
        world,
    );

    g.player_visual = (api.vltr_node3d_create)(cstr!("DroneVisualRig"), g.player);
    let torso = (api.vltr_mesh3d_create_capsule)(
        cstr!("DroneChassis"),
        0.38,
        1.36,
        g.player_mat,
        g.player_visual,
    );
    (api.vltr_node3d_set_position)(torso, 0.0, -0.12, 0.0);

    let mat_visor =
        (api.vltr_material3d_create)(1.00, 0.92, 0.34, 0.16, 0.55, 0.72, 0.56, 0.10, 1.40);
    let mat_shell = (api.vltr_material3d_create)(0.92, 0.96, 1.00, 0.32, 0.30, 0.0, 0.0, 0.0, 1.0);

    let head = (api.vltr_mesh3d_create_sphere)(cstr!("DroneDome"), 0.31, mat_shell, g.player_visual);
    (api.vltr_node3d_set_position)(head, 0.0, 0.60, 0.0);

    let visor = (api.vltr_mesh3d_create_box)(
        cstr!("DroneVisor"),
        0.42,
        0.16,
        0.20,
        mat_visor,
        g.player_visual,
    );
    (api.vltr_node3d_set_position)(visor, 0.0, 0.62, -0.22);

    for (tname, tx) in [("LeftThruster", -0.44f32), ("RightThruster", 0.44f32)] {
        let tn_c = CStrBuf::<24>::from_str(tname);
        let pod = (api.vltr_mesh3d_create_cylinder)(
            tn_c.as_ptr(),
            0.10,
            0.13,
            0.50,
            14,
            g.thruster_mat,
            g.player_visual,
        );
        (api.vltr_node3d_set_position)(pod, tx, 0.02, 0.22);
    }

    // Raycast-projected airborne jump-landing ring (hidden when grounded so real sun shadows stay crisp)
    let reticle_mat = (api.vltr_material3d_create)(0.22, 0.90, 1.0, 0.25, 0.2, 0.14, 0.74, 0.95, 1.45);
    (api.vltr_material3d_set_albedo)(reticle_mat, 0.22, 0.90, 1.0, 0.62);
    (api.vltr_material3d_set_transparency)(reticle_mat, VLTR_TRANSPARENCY_ALPHA, 0.5);
    (api.vltr_material3d_set_unshaded)(reticle_mat, true);
    g.drop_shadow = (api.vltr_mesh3d_create_torus)(
        cstr!("DroneLandingRing"),
        0.38,
        0.48,
        24,
        10,
        reticle_mat,
        world,
    );
    (api.vltr_node3d_set_cast_shadows)(g.drop_shadow, false);
    (api.vltr_node_set_visible)(g.drop_shadow, false);

    // 6. 3rd-Person Orbit Camera3D (exact initial follow pose behind player spawn)
    let init_cp = g.cam_pitch.cos();
    let init_sp = g.cam_pitch.sin();
    g.cam_pos = Vec3::new(
        g.cam_yaw.sin() * init_cp * g.cam_dist,
        1.45 + init_sp * g.cam_dist,
        4.2 + g.cam_yaw.cos() * init_cp * g.cam_dist,
    );
    g.cam_look = Vec3::new(-g.cam_yaw.sin() * 2.2, 1.45 + 0.85, 4.2 - g.cam_yaw.cos() * 2.2);
    g.camera = (api.vltr_camera3d_create)(cstr!("ReactorOrbitCamera3D"), 60.0, 0.35, 220.0, true, world);
    (api.vltr_node3d_look_at_from)(
        g.camera,
        g.cam_pos.x,
        g.cam_pos.y,
        g.cam_pos.z,
        g.cam_look.x,
        g.cam_look.y,
        g.cam_look.z,
    );

    // 7. 2D HUD Canvas Overlay + Input Callbacks
    g.hud = (api.vltr_node2d_create)(cstr!("ReactorHud2D"), root);
    (api.vltr_node2d_set_z_index)(g.hud, 20);
    (api.vltr_node2d_set_draw_callback)(g.hud, on_draw_hud, std::ptr::null_mut());
    (api.vltr_node_set_key_callback)(g.hud, on_key_event, std::ptr::null_mut());
    (api.vltr_node_set_mouse_callbacks)(
        g.hud,
        on_mouse_button,
        on_mouse_motion,
        std::ptr::null_mut(),
    );
    (api.vltr_node2d_queue_redraw)(g.hud);
    (api.vltr_physics_flush_transforms)();

    (api.vltr_log)(cstr!("Aether Reactor 3D (Rust C-ABI module) initialized."));
    g.api = Some(api);
    sync_reactor_visual_state(g);
}

#[no_mangle]
pub unsafe extern "C" fn vltr_game_process(delta: f64) {
    let g = game_mut();
    let Some(ref api) = g.api else { return };

    g.frames += 1;
    let dt = (delta as f32).clamp(0.0, 0.05);
    g.elapsed += dt as f64;
    if !g.reactor_stabilized {
        g.run_time += dt as f64;
    }
    if g.hurt_flash > 0.0 {
        g.hurt_flash = (g.hurt_flash - dt).max(0.0);
    }
    if g.delivery_flash > 0.0 {
        g.delivery_flash = (g.delivery_flash - dt).max(0.0);
    }

    let t = g.elapsed as f32;
    let spin_mul = 1.0 + (g.cores_delivered as f32) * 0.45;

    // Animate central reactor crystal + dual gyroscopic containment frames
    let crystal_bob = 2.35 + (t * 2.2).sin() * 0.16;
    (api.vltr_node3d_set_position)(g.reactor_crystal, 0.0, crystal_bob, 0.0);
    (api.vltr_node3d_set_rotation)(g.reactor_ring_outer, t * 0.55 * spin_mul, t * 0.90 * spin_mul, 0.0);
    (api.vltr_node3d_set_rotation)(
        g.reactor_ring_inner,
        -t * 0.85 * spin_mul,
        0.0,
        t * 1.15 * spin_mul,
    );

    // Animate sanctum / carried / delivered Energy Cores
    let ppos = node3d_get_pos(api, g.player);
    for i in 0..NUM_QUADRANTS {
        match g.cores[i].status {
            CoreStatus::AtSanctum => {
                let hp = g.cores[i].home_pos;
                let bob = (t * 2.8 + (i as f32) * 1.2).sin() * 0.16;
                (api.vltr_node3d_set_global_position)(g.cores[i].visual, hp.x, hp.y + bob, hp.z);
            }
            CoreStatus::Carried => {
                // Orbit smoothly overhead while tethered to the player's drone
                let orbit_a = t * 3.6;
                let ox = ppos.x + orbit_a.cos() * 0.55;
                let oy = ppos.y + 1.35 + (t * 4.5).sin() * 0.08;
                let oz = ppos.z + orbit_a.sin() * 0.55;
                (api.vltr_node3d_set_global_position)(g.cores[i].visual, ox, oy, oz);
            }
            CoreStatus::Delivered => {
                let rp = g.cores[i].receptor_pos;
                let bob = (t * 3.2 + (i as f32)).sin() * 0.07;
                (api.vltr_node3d_set_global_position)(g.cores[i].visual, rp.x, rp.y + bob, rp.z);
            }
        }
    }

    // Q / E keyboard camera orbit + damped 3rd-person follow
    if (api.vltr_key_down)(VLTR_KEY_Q) {
        g.cam_yaw += 1.65 * dt;
    }
    if (api.vltr_key_down)(VLTR_KEY_E) {
        g.cam_yaw -= 1.65 * dt;
    }

    let cp = g.cam_pitch.cos();
    let sp = g.cam_pitch.sin();
    let offset = Vec3::new(
        g.cam_yaw.sin() * cp * g.cam_dist,
        sp * g.cam_dist,
        g.cam_yaw.cos() * cp * g.cam_dist,
    );
    let desired_cam = ppos.add(offset);
    let desired_look = Vec3::new(
        ppos.x - g.cam_yaw.sin() * 2.2,
        ppos.y + 0.85,
        ppos.z - g.cam_yaw.cos() * 2.2,
    );
    let follow_t = 1.0 - (-9.5 * dt).exp();
    g.cam_pos = g.cam_pos.lerp(desired_cam, follow_t);
    g.cam_look = g.cam_look.lerp(desired_look, follow_t);
    (api.vltr_node3d_look_at_from)(
        g.camera,
        g.cam_pos.x,
        g.cam_pos.y,
        g.cam_pos.z,
        g.cam_look.x,
        g.cam_look.y,
        g.cam_look.z,
    );

    (api.vltr_node2d_queue_redraw)(g.hud);
}

#[no_mangle]
pub unsafe extern "C" fn vltr_game_physics_process(delta: f64) {
    let g = game_mut();
    let Some(ref api) = g.api else { return };
    if (api.vltr_is_editor_preview)() {
        return;
    }

    g.physics_frames += 1;
    let dt = (delta as f32).clamp(0.001, 0.05);
    g.phys_elapsed += dt as f64;
    let t = g.phys_elapsed as f32;

    // 1. Step oscillating 3D Kinetic Bridges & record frame delta for passenger carry
    for i in 0..NUM_QUADRANTS {
        let br = &mut g.bridges[i];
        let s = (t * br.speed + br.phase).sin();
        let lift = (t * br.speed * 0.75 + br.phase).cos() * br.lift_amp;
        let next_pos = Vec3::new(
            br.base_pos.x + br.perp_axis.x * (s * br.amplitude),
            br.base_pos.y + lift,
            br.base_pos.z + br.perp_axis.z * (s * br.amplitude),
        );
        br.frame_delta = next_pos.sub(br.prev_pos);
        br.prev_pos = next_pos;
        (api.vltr_node3d_set_global_position)(br.body, next_pos.x, next_pos.y, next_pos.z);
    }

    // 2. Step rotating Laser Sweeper Hazards (speed ramps slightly as reactor charges)
    let hazard_scale = 1.0 + (g.cores_delivered as f32) * 0.09;
    for i in 0..NUM_QUADRANTS {
        let sw = &mut g.sweepers[i];
        sw.angle += sw.angular_speed * hazard_scale * dt;
        (api.vltr_node3d_set_rotation)(sw.body, 0.0, sw.angle, 0.0);
    }

    (api.vltr_physics_flush_transforms)();

    // 3. Carry player smoothly when standing on any moving Kinetic Bridge
    let mut ppos = node3d_get_pos(api, g.player);
    let on_floor = (api.vltr_body3d_is_on_floor)(g.player);
    if on_floor {
        for i in 0..NUM_QUADRANTS {
            let br = &g.bridges[i];
            let rel = ppos.sub(br.prev_pos);
            if rel.x.abs() <= br.half_extents.x + 0.45
                && rel.z.abs() <= br.half_extents.z + 0.45
                && rel.y >= br.half_extents.y + 0.35
                && rel.y <= br.half_extents.y + 1.45
            {
                ppos = ppos.add(br.frame_delta);
                (api.vltr_node3d_set_global_position)(g.player, ppos.x, ppos.y, ppos.z);
                break;
            }
        }
        g.coyote_timer = 0.13;
    } else {
        g.coyote_timer = (g.coyote_timer - dt).max(0.0);
    }

    if g.jump_buffer_timer > 0.0 {
        g.jump_buffer_timer = (g.jump_buffer_timer - dt).max(0.0);
    }
    if g.dash_cooldown_timer > 0.0 {
        g.dash_cooldown_timer = (g.dash_cooldown_timer - dt).max(0.0);
    }
    if g.dash_timer > 0.0 {
        g.dash_timer = (g.dash_timer - dt).max(0.0);
    }

    // 4. Gather manual keyboard input (or autonomous Rust AI controls)
    let mut in_x = 0.0f32;
    let mut in_z = 0.0f32;
    let mut manual_jump = false;
    if !g.reactor_stabilized {
        if (api.vltr_key_down)(VLTR_KEY_A) || (api.vltr_key_down)(VLTR_KEY_LEFT) {
            in_x -= 1.0;
        }
        if (api.vltr_key_down)(VLTR_KEY_D) || (api.vltr_key_down)(VLTR_KEY_RIGHT) {
            in_x += 1.0;
        }
        if (api.vltr_key_down)(VLTR_KEY_W) || (api.vltr_key_down)(VLTR_KEY_UP) {
            in_z -= 1.0;
        }
        if (api.vltr_key_down)(VLTR_KEY_S) || (api.vltr_key_down)(VLTR_KEY_DOWN) {
            in_z += 1.0;
        }
        if (api.vltr_key_down)(VLTR_KEY_SPACE) {
            manual_jump = true;
        }
    }

    let manual_active = in_x * in_x + in_z * in_z > 0.001 || manual_jump;
    let mut wish_dir: Vec3;
    let mut ai_jump = false;

    if !g.reactor_stabilized && g.autoplay && !manual_active {
        let (ai_wish, aj, ad) = compute_rust_ai_controls(g, ppos, on_floor);
        wish_dir = ai_wish;
        ai_jump = aj;
        if ad {
            g.want_dash = true;
        }
    } else {
        let ilen = (in_x * in_x + in_z * in_z).sqrt();
        if ilen > 1.0 {
            in_x /= ilen;
            in_z /= ilen;
        }
        let cy = g.cam_yaw.cos();
        let sy = g.cam_yaw.sin();
        wish_dir = Vec3::new(in_x * cy + in_z * sy, 0.0, -in_x * sy + in_z * cy);
        if wish_dir.len_sq() > 1.0 {
            wish_dir = wish_dir.scale(1.0 / wish_dir.len());
        }
    }

    // Trigger Magnetic Dash Burst
    if g.want_dash {
        g.want_dash = false;
        if !g.reactor_stabilized && g.dash_cooldown_timer <= 0.0 {
            let ddir = if wish_dir.len_sq() > 0.04 {
                wish_dir
            } else {
                Vec3::new(-g.player_yaw.sin(), 0.0, -g.player_yaw.cos())
            };
            let dlen = ddir.len().max(1e-4);
            g.dash_dir = ddir.scale(1.0 / dlen);
            g.dash_timer = DASH_DURATION;
            g.dash_cooldown_timer = DASH_COOLDOWN;
            g.dashes_used += 1;
            play_sfx(g, VLTR_WAVE_SAWTOOTH, 520.0, 960.0, 0.14, 0.18);

            // Shockwave impulse on nearby Jolt rigid crates when dashing!
            let ppos_now = ppos;
            for i in 0..NUM_CRATES {
                let cbody = g.crates[i].body;
                let cpos = node3d_get_pos(api, cbody);
                let delta_c = cpos.sub(ppos_now);
                let dist = delta_c.len();
                if dist > 0.05 && dist < 3.4 {
                    let push = delta_c.scale(1.0 / dist);
                    (api.vltr_body3d_apply_impulse)(cbody, push.x * 5.5, 2.6, push.z * 5.5);
                }
            }
        }
    }

    // 5. Integrate 3D Character Velocity & Jolt `move_and_slide`
    let (mut vx, mut vy, mut vz) = (0.0f32, 0.0f32, 0.0f32);
    (api.vltr_body3d_get_velocity)(g.player, &mut vx, &mut vy, &mut vz);

    let top_speed = if g.carried_core.is_some() { CARRY_SPEED } else { MOVE_SPEED };
    if g.dash_timer > 0.0 {
        vx = g.dash_dir.x * DASH_SPEED;
        vz = g.dash_dir.z * DASH_SPEED;
        if vy < 0.0 {
            vy = 0.0;
        }
    } else {
        let cur_h = Vec3::new(vx, 0.0, vz);
        let tgt_h = wish_dir.scale(top_speed);
        let accel = if on_floor { GROUND_ACCEL } else { AIR_ACCEL };
        let next_h = cur_h.move_toward_xz(tgt_h, accel * dt);
        vx = next_h.x;
        vz = next_h.z;

        if !on_floor {
            vy -= GRAVITY_3D * dt;
        } else if vy < 0.0 {
            vy = -0.5;
        }
    }

    let want_jump = g.jump_buffer_timer > 0.0 || (manual_jump && on_floor) || ai_jump;
    if want_jump && g.coyote_timer > 0.0 && !g.reactor_stabilized {
        vy = JUMP_SPEED;
        g.coyote_timer = 0.0;
        g.jump_buffer_timer = 0.0;
        play_sfx(g, VLTR_WAVE_TRIANGLE, 300.0, 560.0, 0.11, 0.16);
    }

    (api.vltr_body3d_set_velocity)(g.player, vx, vy, vz);
    (api.vltr_body3d_move_and_slide)(g.player);

    // Bank & yaw visual drone rig smoothly into velocity + highlight thruster emission on dash
    let hspeed_sq = vx * vx + vz * vz;
    if hspeed_sq > 0.25 {
        let desired_yaw = (-vx).atan2(-vz);
        let mut diff = (desired_yaw - g.player_yaw) % TAU;
        if diff > PI {
            diff -= TAU;
        } else if diff < -PI {
            diff += TAU;
        }
        g.player_yaw += diff * (14.0 * dt).clamp(0.0, 1.0);
        let pitch_lean = (-(hspeed_sq.sqrt() / DASH_SPEED) * 0.22).clamp(-0.22, 0.22);
        (api.vltr_node3d_set_rotation)(g.player_visual, pitch_lean, g.player_yaw, 0.0);
    }
    if g.dash_timer > 0.0 {
        (api.vltr_material3d_set_emission)(g.thruster_mat, 0.35, 0.96, 1.0, 2.8);
    } else {
        (api.vltr_material3d_set_emission)(g.thruster_mat, 0.18, 0.66, 0.84, 1.35);
    }

    ppos = node3d_get_pos(api, g.player);
    update_drone_hover_shadow(g, ppos);

    // 6. Push Dynamic Jolt 3D Supply Crates on Contact
    for i in 0..NUM_CRATES {
        let cbody = g.crates[i].body;
        let cpos = node3d_get_pos(api, cbody);
        if cpos.sub(g.crates[i].spawn_pos).len() > 0.28 {
            g.crates[i].disturbed = true;
        }
        let delta_c = cpos.sub(ppos);
        let dist = delta_c.len();
        if dist > 0.01 && dist < 1.38 {
            let push = delta_c.scale(1.0 / dist);
            (api.vltr_body3d_apply_impulse)(
                cbody,
                push.x * 46.0 * dt,
                14.0 * dt,
                push.z * 46.0 * dt,
            );
        }
    }

    // 7. Check Laser Sweeper Hazard Collisions & Abyss Fall
    if !g.reactor_stabilized {
        if ppos.y < FALL_LIMIT_Y {
            respawn_player_at_hub(g, false);
            return;
        }
        for i in 0..NUM_QUADRANTS {
            let sw = &g.sweepers[i];
            let feet_y = ppos.y - 0.85;
            let head_y = ppos.y + 0.85;
            // Laser beam spans [sw.center.y - 0.14, sw.center.y + 0.14]; jumping raises feet_y above beam!
            if feet_y < sw.center.y + 0.14 && head_y > sw.center.y - 0.14 {
                let rel = ppos.sub(sw.center);
                let ca = (-sw.angle).cos();
                let sa = (-sw.angle).sin();
                let lx = (rel.x * ca + rel.z * sa).abs();
                let lz = (-rel.x * sa + rel.z * ca).abs();
                if lx > 0.42 && lx < sw.half_len + 0.28 && lz < 0.14 + 0.30 {
                    respawn_player_at_hub(g, true);
                    return;
                }
            }
        }
    }

    // 8. Check Outer Energy Core Pickup & Central Reactor Core Delivery!
    if !g.reactor_stabilized {
        if g.carried_core.is_none() {
            for i in 0..NUM_QUADRANTS {
                if g.cores[i].status == CoreStatus::AtSanctum
                    && ppos.sub(g.cores[i].home_pos).len() < 1.75
                {
                    g.cores[i].status = CoreStatus::Carried;
                    g.carried_core = Some(i);
                    (api.vltr_light3d_set_color_energy)(
                        g.cores[i].sanctum_light,
                        0.20,
                        0.78,
                        1.0,
                        0.95,
                    );
                    play_sfx(g, VLTR_WAVE_SINE, 480.0, 820.0, 0.18, 0.20);
                    break;
                }
            }
        } else if ppos.horiz_dist(Vec3::default()) < 3.45 && ppos.y > 0.2 {
            if let Some(idx) = g.carried_core.take() {
                g.cores[idx].status = CoreStatus::Delivered;
                let rp = g.cores[idx].receptor_pos;
                (api.vltr_node3d_set_global_position)(g.cores[idx].visual, rp.x, rp.y, rp.z);
                (api.vltr_material3d_set_albedo)(g.cores[idx].receptor_mat, 0.22, 0.96, 0.56, 1.0);
                (api.vltr_material3d_set_emission)(
                    g.cores[idx].receptor_mat,
                    0.10,
                    0.64,
                    0.34,
                    1.55,
                );
                (api.vltr_light3d_set_color_energy)(
                    g.cores[idx].sanctum_light,
                    0.22,
                    0.96,
                    0.56,
                    1.35,
                );

                g.cores_delivered += 1;
                g.delivery_flash = 0.42;
                if g.cores_delivered >= NUM_QUADRANTS {
                    g.reactor_stabilized = true;
                    g.finish_time = g.run_time;
                    play_sfx(g, VLTR_WAVE_SQUARE, 440.0, 880.0, 0.36, 0.22);
                } else {
                    play_sfx(g, VLTR_WAVE_SINE, 540.0, 960.0, 0.22, 0.20);
                }
                sync_reactor_visual_state(g);
            }
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn vltr_game_shutdown() {
    let g = game_mut();
    if let Ok(report_path) = std::env::var("RUST_REACTOR_REPORT") {
        if !report_path.is_empty() {
            let disturbed = g.crates.iter().filter(|c| c.disturbed).count();
            let content = format!(
                "frames={}\nphysics_frames={}\ncores_delivered={}\nreactor_stabilized={}\ndashes_used={}\ncrates_disturbed={}\nfalls={}\n",
                g.frames,
                g.physics_frames,
                g.cores_delivered,
                if g.reactor_stabilized { 1 } else { 0 },
                g.dashes_used,
                disturbed,
                g.falls
            );
            let _ = std::fs::write(report_path, content);
        }
    }
    g.api = None;
}

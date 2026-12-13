# Voltaire Pure C ABI Demo (`examples/c_abi_demo`)

Demonstrates Voltaire's language-agnostic **C99 Gameplay ABI** (`core/voltaire_c.h`).

Any language capable of producing a C-compatible shared library (`bin/libgame.so`, `bin/libgame.dylib`, `bin/game.dll`) can drive a Voltaire 2D or 3D project by exporting:

```c
void vltr_game_init(VltrNode root, VltrGetProcAddress get_proc);
void vltr_game_process(double delta);         // optional
void vltr_game_physics_process(double delta); // optional
void vltr_game_shutdown(void);                // optional
```

## Building & Running

`voltaire --build-game <project_dir>` (and the Editor **Build (`F7`)** button) auto-detects:
- **C** (`game.c`, `src/*.c`) -> compiled directly with `gcc` / `clang` / `cl /TC` (`-std=gnu11`)
- **C++** (`game.cc`, `src/*.cc`, `game.cpp`, `src/*.cpp`) -> compiled with `g++` / `clang++` / `cl`
- **Odin** (`*.odin`) -> `odin build . -build-mode:dll`
- **Zig** (`game.zig` / `src/root.zig`) -> `zig build-lib -dynamic`
- **Rust** (`Cargo.toml` with `crate-type = ["cdylib"]`) -> `cargo build --release`
- **Nim** (`game.nim`) -> `nim c --app:lib`
- **C3** (`game.c3`) -> `c3c dynamic-lib`

## Minimal Multi-Language Templates

### Odin (`game.odin`)
```odin
package game
import "core:c"

VltrNode :: u64
VltrProc :: proc "c" ()
VltrGetProc :: proc "c" (name: cstring) -> VltrProc

foreign import voltaire "system:c" // resolved from host binary (-rdynamic / dynamic_lookup)
@(default_calling_convention="c")
foreign voltaire {
    vltr_window_set_title :: proc(title: cstring) ---
    vltr_body3d_create_box :: proc(name: cstring, mode: i32, x, y, z, sx, sy, sz: f32, mat: u64, parent: VltrNode) -> VltrNode ---
}

@(export)
vltr_game_init :: proc "c" (root: VltrNode, get_proc: VltrGetProc) {
    vltr_window_set_title("Hello from Odin!")
    vltr_body3d_create_box("Floor", 0, 0, -0.5, 0, 10, 1, 10, 0, root)
}
```

### Zig (`game.zig`)
```zig
const c = @cImport({ @cInclude("core/voltaire_c.h"); });

export fn vltr_game_init(root: c.VltrNode, get_proc: c.VltrGetProcAddress) void {
    _ = get_proc;
    c.vltr_window_set_title("Hello from Zig!");
    _ = c.vltr_body3d_create_box("Floor", c.VLTR_BODY_STATIC, 0, -0.5, 0, 10, 1, 10, 0, root);
}
```

### Rust (`src/lib.rs`, `crate-type = ["cdylib"]`)
```rust
use std::ffi::c_char;
type VltrNode = u64;
type VltrGetProc = Option<unsafe extern "C" fn(*const c_char) -> Option<unsafe extern "C" fn()>>;

unsafe extern "C" {
    fn vltr_window_set_title(title: *const c_char);
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn vltr_game_init(_root: VltrNode, _get_proc: VltrGetProc) {
    unsafe { vltr_window_set_title(c"Hello from Rust!".as_ptr()); }
}
```

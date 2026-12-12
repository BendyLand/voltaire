# Aether Reactor 3D (`examples/rust_reactor_3d`)

A complete **3D gameplay example written 100% in pure Rust** (zero C/C++, zero Lua, zero external crates), compiled to a native C-ABI shared library (`cdylib`) targeting Voltaire's [`core/voltaire_c.h`](../../core/voltaire_c.h) interface.

## Gameplay & Features
- **Objective**: Traverse the 4 oscillating radial **Kinetic Bridges** to the North, East, South, and West outer sanctums, leap over the rotating **Laser Sweepers**, tether each **Aether Energy Core**, and carry all **4/4 cores** back to the central **Reactor Receptacle** to stabilize the reactor.
- **Pure Rust + Zero-Link C ABI**: Resolves all `vltr_*` functions at runtime via the `VltrGetProcAddress` loader passed to `vltr_game_init`, producing a self-contained `cdylib` (`bin/libgame.so`, `bin/libgame.dylib`, or `bin/game.dll`) without platform-specific linker flags.
- **3D Rendering & Jolt Physics**: Forward+ / GLES3 PBR materials, dynamic central reactor omni lighting, articulated 3D hover-drone player character (`VLTR_BODY_CHARACTER`), passenger-carrying `VLTR_BODY_ANIMATABLE` bridges, and dynamic `VLTR_BODY_RIGID` supply crates reactive to collisions and magnetic dash shockwaves.
- **2D HUD & Tactical Mini-Radar**: Live immediate-mode 2D status bar, dash cooldown readout, and top-right circular radar tracking moving bridges, outer cores, and camera heading.

## Controls
- **WASD / Arrow Keys**: Move (relative to camera orbit)
- **Space**: Jump (with coyote time & jump buffering)
- **Shift / F**: Magnetic Dash Burst (pushes nearby physics crates)
- **Mouse Drag / Q / E / Scroll Wheel**: Orbit & zoom 3rd-person 3D camera
- **Tab**: Toggle autonomous Rust AI navigator
- **R**: Respawn at hub (or restart after stabilizing the reactor)
- **Esc**: Quit / return to editor

## Build & Run

```sh
# Build the Rust cdylib via Voltaire's built-in builder:
./bin/x86_64/editor/voltaire --build-game examples/rust_reactor_3d

# Launch directly:
./bin/x86_64/editor/voltaire --path examples/rust_reactor_3d
```

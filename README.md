# Voltaire Engine

<p align="center">
  <img src="misc/logo/logo_dark_bg.svg" alt="Voltaire Engine Logo" width="450">
</p>

**Voltaire** is a consolidated, native-first 2D and 3D cross-platform game engine developed and maintained by **Bland Logic LLC** ([blandlogic.com](https://blandlogic.com)). It pairs modern Forward+ Vulkan and OpenGL 3.3/GLES3 rendering, Jolt 3D physics, and an immediate-mode Canvas editor with a language-agnostic **C99 Gameplay ABI**, a single-header **C++17 Game SDK**, and an embedded **Lua** prototyping layer.

Games can target desktop platforms (**Linux / \*BSD**, **Windows**, **macOS**), mobile and spatial platforms (**Android**, **iOS**, **visionOS**), and the **Web** (**WebAssembly**).

---

## Key Features

### Polyglot Native Gameplay Architecture
- **Pure C99 Gameplay ABI (`core/voltaire_c.h`)**: Write native gameplay modules (`bin/libgame.so`, `bin/libgame.dylib`, `bin/game.dll`, `bin/game.wasm`) in **C, Rust, Odin, Zig, C3, Nim, C++**, or any language that compiles to a C-compatible shared library. Dynamic runtime symbol resolution via `VltrGetProcAddress` eliminates link-time engine dependencies across platforms.
- **Single-Header C++17 Game SDK (`core/voltaire_game.hh`)**: Direct access to Voltaire's scene tree, rendering, input, and physics internals, accelerated by cached precompiled SDK headers (`.gch` / `.pch`).
- **Embedded Lua Prototyping (`game.lua` / `*.lua`)**: Built-in Lua scripting layer for rapid iteration, procedural motion, and live runtime tuning alongside native modules.
- **One-Command Game Builder (`--build-game` / `F7`)**: Automatically detects and compiles Rust (`Cargo.toml` / `.rs`), Odin (`.odin`), Zig (`build.zig` / `.zig`), C3 (`.c3`), Nim (`.nim`), C (`.c`), and C++ (`.cc` / `.cpp`) projects with hot-reload copy isolation.

### 2D & 3D Rendering, Physics & Audio
- **Dual Rendering Backends**: Clustered Forward+ **Vulkan** (`RenderingDevice`, plus **Direct3D 12** on Windows and **Metal** on Apple platforms) and **OpenGL 3.3 / GLES3** with unified PBR material UBOs, sRGB-linear parity, directional/positional shadows, and dynamic lighting.
- **Jolt 3D & 2D Physics**: High-performance 3D character controllers (`move_and_slide`), rigid bodies, static colliders, and animatable moving platforms via Jolt Physics, alongside built-in 2D physics, navigation, spatial audio, and OpenXR support.

### Immediate-Mode Editor & Project Manager
- **Live Native Scene Preview**: Renders compiled 2D and 3D native game modules directly inside the editor's viewports with mouse-drag orbit and right-click + `WASD` fly navigation.
- **Automatic Source Writeback**: Adjusting transforms or properties in the viewport or Inspector automatically updates the corresponding C++ initializer arguments on disk while preserving Script Editor undo history.
- **Built-in Script Editor & Searchable FileSystem Dock**: Embedded syntax highlighting for C/C++, Rust, Odin, Zig, Lua, and shaders with 2D text selection, system clipboard integration, block indent/unindent, 128-step Undo/Redo, and instant recursive file search.
- **Per-Device Display & Layer Scaling**: Independently adjustable scale controls for global UI, toolbars, docks, script text, and 2D/3D game viewports (`Ctrl +/-`, `Ctrl+0`, or the toolbar **Scale** modal), persisted per device.

### Consolidated Codebase Layout & Execution Trace
- **Strict Upward 48-Level Dependency Graph (`scripts/verify_tiers.py`)**: Every header and translation unit sits at an explicit integer Level (`1..48`), where Level 1 (`core/primitives.hh`) defines only language primitives and every Level `L > 1` includes strictly from levels `< L` (zero same-level includes, zero downward includes, and zero cross-file same/higher-level forward declarations) across 8 logically separated subsystems:
  1. `core/` (Levels `1..12`) — Pure language primitives (`core/primitives.hh`), pure C99 ABI (`core/voltaire_c.h`), memory, containers, strings, 2D/3D math, filesystem/network/crypto I/O, and OS abstractions.
  2. `servers/` (Levels `13..25`) — Audio, Text, Display, Rendering (`Renderer` & `RenderingDevice` Forward+/Mobile/Canvas), 2D & Jolt 3D Physics, XR/Camera, Navigation, and server-level visual/data resources.
  3. `drivers/` (Levels `26..29`) — Hardware and OS backends (Vulkan, D3D12, Metal, OpenGL 3.3/GLES3, Unix/Win32 filesystem & process drivers, SDL joypads, ALSA/PulseAudio/CoreAudio/WASAPI/XAudio2).
  4. `platform/` (Levels `30..33`) — Per-platform windowing, input, and host integration (`platform/linuxbsd`, `platform/windows`, `platform/macos`, `platform/android`, `platform/apple_embedded`, `platform/ios`, `platform/visionos`, `platform/web`).
  5. `scene/` (Levels `34..39`) — Scene resources and flat `Node` tree (`Control`, `Viewport`, `Node2D`, `Node3D`, GUI widgets & editors, `SceneTree`) using explicit `node_type_flags` bitmasks.
  6. `gameplay/` (Levels `40..42`) — Single-header C++17 Game SDK (`core/voltaire_game.hh`), `--build-game` polyglot project builder (`gameplay/project_build_utils.cc`), and the C ABI + Lua runtime host (`gameplay/voltaire_scripting_c_api.cc`).
  7. `editor/` (Levels `43..46`) — Immediate-mode `EditorUI`, `ProjectManager`, source writeback, and asset importers (`TOOLS_ENABLED`).
  8. `main/` (Levels `47..48`) — Canonical `main()` entrypoint (`main/main.cc`), startup/frame orchestration (`main/main_loop.cc`), and frame timing/metrics (`main/runtime_services.cc`).
- **Linear Runtime Lifecycle (`main/main.cc` -> `Main::execute`)**:
  1. `OS::initialize_core()` — Bootstraps clocks, allocators, threads, and filesystem access.
  2. `Main::setup()` & `Main::setup2()` — Registers platform drivers, parses CLI flags, loads `project.vltr`, opens the display window & GPU backend, and initializes servers and scene types.
  3. `Main::start()` — Boots either the standalone game (`GameModule` shared library and/or `.vscn` + `LuaScripting`), `EditorUI`, or `ProjectManager` on `SceneTree::get_root()`.
  4. `Main::run()` & `Main::iteration()` — Pumps `DisplayServer::process_events()`, steps fixed-dt physics (`step_physics_phase`), steps variable-dt frame logic (`step_process_phase`), renders (`step_editor_and_render_phase`), and updates audio & metrics.
  5. `Main::cleanup()` — Tears down `SceneTree`, gameplay modules, servers, GPU/display drivers, and `OS` in reverse initialization order.

---

## Included Example Projects

| Example | Language(s) | Description |
| :--- | :--- | :--- |
| [`examples/swarm_benchmark_3d`](examples/swarm_benchmark_3d) | **C11** (`voltaire_c.h`) | *Hyperion Swarm 3D* — High-throughput SoA benchmark simulating up to **32,768** 3D drones via a 55k-cell counting-sort spatial grid, a 16k-voxel 3D flow-field PDE solver, SPH/Boids dogfight combat, and single-call `MultiMesh3D` streaming. |
| [`examples/rust_reactor_3d`](examples/rust_reactor_3d) | **Rust** (`cdylib`, C ABI) | *Aether Reactor 3D* — Zero-dependency pure Rust 3D platformer & Jolt physics arena with moving kinetic bridges, laser sweepers, magnetic dash shockwaves, autonomous AI, and a 2D tactical mini-radar. |
| [`examples/obstacle_course_3d`](examples/obstacle_course_3d) | **C++17 + Lua** | *Skyline Sprint 3D* — 3D obstacle course showcasing Forward+/GLES3 lighting, Jolt character & rigid-body crates, checkpoints, and live `game.lua` platform motion scripting. |
| [`examples/c_abi_demo`](examples/c_abi_demo) | **C99** (`voltaire_c.h`) | *Aether Foundry* — Pure C gameplay module (`-std=gnu11`) demonstrating `core/voltaire_c.h`, plus starter templates for Odin, Zig, and Rust. |
| [`examples/starfall_defense`](examples/starfall_defense) | **C++17** (`voltaire_game.hh`) | *Starfall Defense* — 2D arcade defense showcase with procedural sprites, 2D/3D physics queries, `.vscript` behaviors, and an autonomous AI pilot. |

Build and run any example directly from the engine binary:

```bash
# Compile a project's native module (auto-detects C, C++, Rust, Odin, Zig, C3, Nim)
./bin/x86_64/editor/voltaire --build-game examples/rust_reactor_3d

# Run the project (defaults to OpenGL3 or configured driver; pass --rendering-driver vulkan for Vulkan)
./bin/x86_64/editor/voltaire --path examples/rust_reactor_3d
./bin/x86_64/editor/voltaire --rendering-driver vulkan --path examples/obstacle_course_3d

# Open a project directly in the Voltaire Editor
./bin/x86_64/editor/voltaire --editor --path examples/obstacle_course_3d
```

---

## Building the Engine from Source

Voltaire uses **Premake5** (`premake5.lua`) to generate native **Ninja**, **GNU Make**, or **Visual Studio 2022** build files.

### Prerequisites
- **Premake5** (`5.0+`) and **Ninja** (or `make` / Visual Studio 2022 on Windows)
- A **C++17** compiler (`GCC 11+`, `Clang 14+`, or `MSVC 2022`)
- Platform SDK headers on Linux/BSD (X11 and/or Wayland, OpenGL/EGL, Vulkan headers, ALSA/PulseAudio)
- *Optional*: `cargo`/`rustc`, `odin`, or `zig` when building non-C/C++ game modules via `--build-game`

### Generating & Compiling

```bash
# Generate Ninja build files in build/ for the host platform
premake5 ninja

# Build the editor & runtime binary (bin/<arch>/editor/voltaire)
ninja -C build
```

> **Memory Note:** Several consolidated translation units embed precompiled shader data (`main/splash.gen.h`) and can use 1–2+ GiB of RAM per compiler job when full DWARF debug info is enabled. On memory-constrained machines, run sequential builds (`ninja -C build -j 1`).

Cross-platform target generation examples:

```bash
premake5 --p=linuxbsd --arch=x86_64 ninja
premake5 --p=windows  --arch=x86_64 ninja
premake5 --p=macos    --arch=arm64  ninja
premake5 --p=android  --arch=arm64  ninja
premake5 --p=ios      --arch=arm64  ninja
premake5 --p=visionos --arch=arm64  ninja
premake5 --p=web      --arch=wasm32 ninja
premake5 --help   # List all build flags and module toggles
```

### Useful Runtime Flags

| Flag | Purpose |
| :--- | :--- |
| *(no arguments)* | Launch the Voltaire **Project Manager** |
| `--path <dir>` | Run the game project at `<dir>` |
| `--editor --path <dir>` | Open `<dir>` directly in **EditorUI** |
| `--build-game <dir>` | Headlessly compile the project's native C / C++ / Rust / Odin / Zig game module |
| `--game-lib <path>` | Explicitly load a compiled shared gameplay library |
| `--rendering-driver <name>` | Select `vulkan`, `opengl3`, `opengl3_es`, `d3d12`, `metal`, or `dummy` |
| `--display-driver <name>` | Select `wayland`, `x11`, `windows`, `macos`, or `headless` |
| `--ui-scale <factor>` | Override global editor/UI display scale for the session (e.g. `1.25`, `1.5`) |

---

## Contributing

Bug reports, architecture discussions, and pull requests are welcome at [github.com/BendyLand/Voltaire](https://github.com/BendyLand/Voltaire). Please read [CONTRIBUTING.md](CONTRIBUTING.md) before submitting issues or pull requests.

---

## License & Attribution

Voltaire Engine is free and open-source software distributed under the permissive [MIT License](LICENSE.txt):
- **Copyright (c) 2026-present Bland Logic LLC.**
- **Upstream Attribution**: Voltaire builds upon foundational open-source technology originally developed by the Godot Engine contributors (`2014–2026`) and Juan Linietsky & Ariel Manzur (`2007–2014`). See [AUTHORS.md](AUTHORS.md) for contributor attribution and [COPYRIGHT.txt](COPYRIGHT.txt) for third-party library licenses.

# Contributing to Voltaire Engine

Thank you for your interest in contributing to **Voltaire Engine**! This guide covers how to report bugs, propose improvements, and submit pull requests to [github.com/BendyLand/Voltaire](https://github.com/BendyLand/Voltaire).

## Table of Contents

- [Reporting Bugs](#reporting-bugs)
- [Proposing Features or Architecture Changes](#proposing-features-or-architecture-changes)
- [Codebase Architecture & Guardrails](#codebase-architecture--guardrails)
- [Building & Testing Locally](#building--testing-locally)
- [Pull Request & Commit Guidelines](#pull-request--commit-guidelines)

---

## Reporting Bugs

Open an issue on the [Voltaire GitHub Issue Tracker](https://github.com/BendyLand/Voltaire/issues) and include:

1. **Commit Hash & Build Target**: The exact Git commit (`git rev-parse --short HEAD`) and target configuration (`editor`, `template_debug`, or `template_release`).
2. **System & Backend Details**: Operating system, windowing backend (`Wayland`, `X11`, `Win32`, `macOS`), GPU/driver version, and rendering driver (`vulkan`, `opengl3`, `d3d12`, or `metal`).
3. **Minimal Reproduction Project (MRP)**: Whenever applicable, attach or link a minimal Voltaire project (`project.vltr` plus your `.c`, `.cpp`, `.rs`, `.odin`, `.zig`, or `.lua` source). Exclude compiled build directories (`bin/`, `.cargo_target/`, `shader_cache/`) from archives.

---

## Proposing Features or Architecture Changes

Voltaire intentionally favors a **lean, consolidated, native-first** design over sprawling plugin hierarchies. Before opening a large feature pull request:

- Open an issue on [github.com/BendyLand/Voltaire/issues](https://github.com/BendyLand/Voltaire/issues) describing the concrete gameplay or workflow problem being solved.
- Consider whether the feature belongs in core engine C++, the language-agnostic C99 ABI (`core/voltaire_c.h`), the single-header C++17 SDK (`core/voltaire_game.h`), or user-space game/Lua modules.

---

## Codebase Architecture & Guardrails

Contributions to Voltaire's engine directories (`core/`, `servers/`, `drivers/`, `platform/`, `scene/`, `gameplay/`, `editor/`, `main/`) should respect the project's structural rules:

1. **Consolidated Translation Units (`<= 15,000` Lines Per File)**
   - Engine headers and sources are consolidated into ~40 balanced translation units rather than thousands of tiny files.
   - Every non-generated, non-thirdparty engine source and header file must remain **strictly `<= 15,000` lines**. When adding substantial logic near the cap, place helpers in a sibling translation unit with headroom or split into balanced, logically grouped files (~10k–14.8k lines) and update `premake5.lua`.
2. **Strict Upward Dependency Graph (`python3 scripts/verify_tiers.py`)**
   - Every engine file sits at an explicit integer Level (`1..48`), where Level 1 (`core/primitives.hh`) defines only language primitives and every Level `L > 1` includes strictly from levels `< L` (never from level `L` or `> L`), with zero `.inc` fragments and zero cross-file forward declarations to same-level or higher-level types. Run `python3 scripts/verify_tiers.py` to validate.
3. **Rendering Backend Parity**
   - Renderer, material, lighting, and display-server changes should preserve visual and input parity between **Vulkan (`RenderingDevice` / Forward+)** and **OpenGL 3.3 (`GLES3`)**.
4. **Polyglot Gameplay Compatibility**
   - Public C gameplay entrypoints in `core/voltaire_c.h` must remain strict **C99-compatible** (`extern "C"`, fixed-width integer/handle types, and runtime resolution via `vltr_get_proc_address`) so non-C++ languages (C, Rust, Odin, Zig, C3, Nim) work without C++ ABI coupling.

---

## Building & Testing Locally

Generate and build the engine using **Premake5** and **Ninja**:

```bash
premake5 ninja
ninja -C build
```

> **Tip for Low-Memory Machines:** Several translation units include embedded shader headers (`main/splash.gen.h`). If parallel compilation exhausts system RAM, compile sequentially with `ninja -C build -j 1` or compile individual `.o` files with `-g0` during iteration.

Before submitting a pull request, verify both rendering backends and sample game module builds:

```bash
./bin/x86_64/editor/voltaire --build-game examples/obstacle_course_3d
./bin/x86_64/editor/voltaire --build-game examples/c_abi_demo
./bin/x86_64/editor/voltaire --build-game examples/rust_reactor_3d

./bin/x86_64/editor/voltaire --rendering-driver opengl3 --path examples/obstacle_course_3d
./bin/x86_64/editor/voltaire --rendering-driver vulkan  --path examples/rust_reactor_3d
```

---

## Pull Request & Commit Guidelines

- **Focused PRs**: Keep each pull request scoped to one coherent fix or feature, and rebase (`git pull --rebase`) rather than introducing unnecessary merge commits.
- **Imperative Commit Titles**: Write concise, imperative first-line summaries (ideally `<= 72` characters), e.g.:
  - `Add pure Rust 3D game example via C ABI and fix Vulkan directional shadows`
  - `Fix GLES3 material UBO sRGB conversion and X11 swap_buffers key handling`
  - `Add recursive search bar and subfolder navigation to FileSystem picker`
- **Licensing**: All contributions to Voltaire Engine are licensed under the [MIT License](LICENSE.txt).

Thanks for helping build Voltaire Engine!

— **Bland Logic LLC**

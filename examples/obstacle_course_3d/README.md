# Skyline Sprint 3D (`examples/obstacle_course_3d`)

A 3D platformer obstacle course showcasing Voltaire Engine's **C++17 Game SDK** (`core/voltaire_game.h`) paired with live **Lua** prototyping (`game.lua`).

## Features Demonstrated

- **Forward+ Vulkan & GLES3 3D Parity**: `Camera3D` third-person orbit camera, `WorldEnvironment`, angled `DirectionalLight3D` sun + checkpoint `OmniLight3D` beacons, and runtime PBR `StandardMaterial3D` albedo/emission transitions.
- **Jolt 3D Character & Rigid-Body Physics**:
  - `PhysicsBody3D::MODE_CHARACTER` player controller with `move_and_slide()`, floor-snap carry on moving platforms, and coyote-time jumping.
  - `PhysicsBody3D::MODE_ANIMATABLE` moving ferry platform, sweeping hazard beams, and rotating turnstile bar.
  - `PhysicsBody3D::MODE_RIGID` dynamic supply crate pyramid reactive to player impacts.
- **Embedded Lua Motion Scripting (`game.lua`)**: Drives sinusoidal lateral glide and subtle PBR color pulsing on `StepPlatformB` alongside the compiled C++ module, with live hot-reload support in the editor.
- **2D Canvas HUD Overlay**: Live timer, checkpoint & collectible counters, controls legend, and course-completion summary banner.

## Building & Running

```bash
# Compile bin/libgame.so (or run ./examples/obstacle_course_3d/build_game.sh)
./bin/x86_64/editor/voltaire --build-game examples/obstacle_course_3d

# Run the game (OpenGL3 or Vulkan)
./bin/x86_64/editor/voltaire --path examples/obstacle_course_3d
./bin/x86_64/editor/voltaire --rendering-driver vulkan --path examples/obstacle_course_3d

# Open in the Voltaire Editor (live 3D viewport preview + game.cpp / game.lua editing)
./bin/x86_64/editor/voltaire --editor --path examples/obstacle_course_3d
```

## Controls

- **W / A / S / D** or **Arrow Keys**: Move relative to camera yaw
- **Space**: Jump
- **Mouse Drag** or **Q / E**: Orbit 3rd-person camera (**Mouse Wheel** to zoom)
- **Tab**: Toggle autonomous AI runner (`OBSTACLE3D_AUTOPLAY=1`)
- **R**: Respawn at active checkpoint (or restart course after finishing)
- **Escape**: Quit

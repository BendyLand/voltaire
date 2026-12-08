# Starfall Defense (Voltaire Engine Example Game)

A playable arcade defense game showcasing Voltaire's native C++ gameplay hooks, dynamic `libgame.so` module loader, declarative `.vscript` behaviors, 2D physics & ray/point queries, concurrent 3D Jolt physics, `Sprite2D` procedural textures, `CanvasItem` HUD drawing, and `Timer` wave scheduling.

## Features Demonstrated

- **Dynamic Game Plugin (`GameModule`)**: Auto-loaded from `examples/starfall_defense/bin/libgame.so` when running `--path examples/starfall_defense` (or explicitly via `--game-lib`).
- **Custom C++ `Node2D` Subclass (`DefenderShip`)**: Uses `_enter_tree()`, `_ready()`, `_process(double)`, `_physics_process(double)`, `input(const InputEvent&)`, and `_exit_tree()`, plus a child `Sprite2D` with a procedurally generated pixel-art starfighter `ImageTexture`.
- **Zero-Subclass Node Callbacks**: `HudLayer` and `MeteorWaveTimer` use C function pointers (`set_ready_callback`, `set_process_callback`, `set_input_callback`, `set_timeout_callback`, `draw_callback`) without defining additional subclasses.
- **`.vscript` Declarative Behaviors**:
  - `laser.vscript`: Drives upward plasma bolts (`velocity 0 -720`, `lifetime 1.1` -> automatic `queue_free()`).
  - `drone.vscript`: Drives an autonomous shield-patrol drone (`velocity 240 0`, `bounce_bounds`, `rotate 180`).
  - Inline spark scripts (`set_script_source`): Drives explosion debris with gravity, spin, and short lifetimes.
- **2D & 3D Physics**:
  - 2D `PhysicsBody2D` static arena walls + gravity-driven rigid-body meteors + `PhysicsDirectSpaceState2D::intersect_point` laser/drone hit detection.
  - Concurrent 3D Jolt `PhysicsBody3D` orbital beacon sphere boosted upward each time a meteor is destroyed.

## Building & Running

1. Build the game plugin (`bin/libgame.so`):
   ```bash
   ./examples/starfall_defense/build_game.sh
   ```

2. Open in the Project Manager / Editor (`lash test` or `./bin/x86_64/editor/voltaire`) and click **Edit** or **Run**, or run directly:
   ```bash
   ./bin/x86_64/editor/voltaire --path examples/starfall_defense
   ```
   *(Or watch the built-in AI pilot play automatically with `STARFALL_AUTOPLAY=1 ./bin/x86_64/editor/voltaire --path examples/starfall_defense`!)*

## Controls

- **A / D** or **Left / Right**: Steer starfighter
- **Space / W / Up**: Fire plasma cannons
- **Tab**: Toggle autonomous AI pilot
- **R**: Restart match (after Game Over)
- **Escape**: Quit

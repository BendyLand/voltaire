# Hyperion Swarm 3D — High-Throughput C-ABI Simulation & MultiMesh Benchmark

**Hyperion Swarm 3D** (`examples/swarm_benchmark_3d/game.c`) is a zero-allocation, data-oriented **pure C11** gameplay stress test targeting Voltaire's **C99 Gameplay ABI** (`core/voltaire_c.h`).

It is designed specifically to demonstrate high-throughput CPU gameplay scenarios—millions of pairwise 3D spatial-grid evaluations, real-time 3D PDE solver sweeps, and tens of thousands of dynamic 3D transforms per frame—that would bottleneck a dynamically typed scripting VM (such as GDScript) to `< 1 FPS`, while running in a few milliseconds in native C/Rust/Odin/Zig code.

---

## What Runs Every Frame (Zero Heap Allocations)

1. **O(N) 2-Pass Counting-Sort 3D Spatial Hash Grid (`36 x 18 x 36 = 23,328` cells)**:
   Hashes up to **32,768** active drones (`12,288` default) and permutes **64-byte-aligned Structure-of-Arrays (SoA)** position, velocity, and faction read buffers directly into cell-contiguous L1/L2 cache order while preserving permanent GPU `MultiMesh` instance slot IDs.
2. **16,384-Voxel (`32 x 16 x 32`) 3D Potential Flow-Field PDE Solver**:
   Runs **2 full 3D Successive Over-Relaxation (SOR) 6-neighbor stencil sweeps** and computes trilinearly sampled 3D potential gradients around 8 monolith pillars, a central reactor spire, and 3 moving singularity attractors—giving all 32k drones smooth 3D obstacle avoidance without per-agent raycasts.
3. **8-Cell Octant SPH Pressure + Reynolds Boids + Two-Faction Dogfight & Ballistic Combat**:
   Evaluates exact **`2 x 2 x 2` half-cell octant 3D neighbor interactions** combining Smoothed-Particle Hydrodynamics (SPH) pressure repulsion, fused PBD hull/obstacle clearance, squadron cohesion/alignment, two-faction dogfight strafing (**Aegis Cyan** vs. **Solaris Amber**), and up to **2,048** live plasma bolts queried against the 3D spatial grid in O(1).
4. **Orthonormal 3x4 Banking Basis Pack & Single-Call `MultiMeshInstance3D` Upload**:
   Builds full banking 3D flight-attitude matrices + dynamic thermal/velocity RGBA colors (`32,768 x 16 = 524,288` floats) and streams the entire fleet to the GPU in **one** `vltr_multimesh3d_set_buffer` FFI call.

---

## Building & Running

```bash
# Compile game.c into examples/swarm_benchmark_3d/bin/libgame.so
./bin/x86_64/editor/voltaire --build-game examples/swarm_benchmark_3d

# Run with OpenGL 3.3 / GLES3 or Clustered Forward+ Vulkan
./bin/x86_64/editor/voltaire --path examples/swarm_benchmark_3d
./bin/x86_64/editor/voltaire --rendering-driver vulkan --path examples/swarm_benchmark_3d
```

---

## Interactive Controls

| Input | Action |
| :--- | :--- |
| **`1` / `2` / `3` / `4`** | Scale active fleet live: **`4,096`**, **`12,288`**, **`20,480`**, or **`32,768`** drones |
| **`+` / `-`** *(or `Up` / `Down`)* | Increment / decrement active fleet by **`2,048`** drones |
| **`Space`** *(or Middle-Click)* | Detonate a radial **Singularity Shockwave** impulse |
| **`G`** | Cycle 3D attractor topology (*Twin Helical Gyres*, *Central Maelstrom Torus*, *Tri-Star Wells*) |
| **`F`** | Toggle the 16,384-voxel 3D Flow-Field PDE solver |
| **`C`** | Toggle autonomous two-faction plasma bolt combat |
| **`P` / `R`** | Pause simulation / Reset fleet formations |
| **Mouse Drag + Wheel** | Orbit & zoom 3D arena camera |
| **`WASD` + `Q` / `E`** | Pan camera target & yaw orbit |
| **`Esc`** | Quit |

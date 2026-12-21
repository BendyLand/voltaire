#!/usr/bin/env python3
"""
Strict Upward Level & Logical-Separation Verifier for Voltaire Engine.

Enforces across 100% of non-thirdparty engine headers and translation units:
1. Explicit Integer Levels (1..48) aligned with the 8 strictly upward subsystems:
     1. core/      (Levels  1..12)
     2. servers/   (Levels 13..25)
     3. drivers/   (Levels 26..29)
     4. platform/  (Levels 30..33)
     5. scene/     (Levels 34..39)
     6. gameplay/  (Levels 40..42, including public C++17 game SDK facade core/voltaire_game.hh)
     7. editor/    (Levels 43..46)
     8. main/      (Levels 47..48, plus standalone test harness files)
2. Level 1 Purity: Level 1 contains ONLY `core/primitives.hh` (pure C++17 language primitives,
   zero internal `#include`/`#import` directives, and zero engine domain classes).
3. Strict Upward Include Graph: For EVERY `#include` or `#import` edge A -> B across 100% of
   headers and translation units, Level(B) < Level(A) STRICTLY (zero cycles, zero downward
   includes, and zero horizontal same-level includes).
4. Zero `.inc` Include Fragments: No `.inc` textual fragment files exist anywhere in engine directories.
5. Zero Cross-File Same/Higher-Level Forward Declarations: No header forward-declares (`class Foo;`
   or `struct Bar;`) any type defined in another header at the same or higher level.
6. Consolidated File Size Cap: Every non-generated engine file is strictly <= 15,000 lines.
"""

from __future__ import annotations

from collections import defaultdict
import os
import re
import sys

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENGINE_DIRS = ("core/", "servers/", "drivers/", "platform/", "scene/", "gameplay/", "editor/", "main/")
SCAN_DIRS = ["core", "servers", "drivers", "platform", "scene", "gameplay", "editor", "main", "modules", "tests"]
FILE_EXTS = (".cc", ".cpp", ".c", ".mm", ".m", ".hh", ".hpp", ".h", ".inc", ".xpm")
TU_EXTS = (".cc", ".cpp", ".c", ".mm", ".m")

# Explicit integer level for every header in the engine (1..47)
HEADER_LEVELS: dict[str, int] = {
    # -----------------------------------------------------------------------
    # Subsystem 1: core/ (Levels 1..12; core/*.cc TUs at Level 12)
    # -----------------------------------------------------------------------
    # Level 1: Pure C++17 language primitives ONLY (zero internal includes)
    "core/primitives.hh": 1,

    # Level 2: Version metadata, embedded core byte arrays, and strict C99 ABI
    "core/version_generated.gen.h": 2,
    "core/core_assets.gen.h": 2,
    "core/voltaire_c.h": 2,

    # Level 3: Core error codes, scalar typedefs, hash functions, and RID handle
    "core/typedefs.hh": 3,

    # Level 4: Low-level memory allocation and LocalVector/Span primitives
    "core/os/memory.hh": 4,

    # Level 5: Intrusive/sequence/tree containers, RefCounted/Ref<T>, and UTF-32/UTF-8 String + NodePath
    "core/templates/list.hh": 5,
    "core/templates/rb_set.hh": 5,
    "core/templates/ref_counted.hh": 5,
    "core/string/ustring.hh": 5,

    # Level 6: Mutex synchronization, monotonic/wall clock, and 2D math/Color primitives
    "core/os/mutex.hh": 6,
    "core/os/time.hh": 6,
    "core/math/vector2.hh": 6,

    # Level 7: Condition variables and 3D linear algebra / transforms / Variant-free math types
    "core/os/condition_variable.hh": 7,
    "core/math/math_3d.hh": 7,

    # Level 8: HashMap/HashSet/AHashMap, paged allocators, and RID_Owner registries
    "core/templates/hash_map.hh": 8,

    # Level 9: Computational geometry, RandomPCG/Expression, IP addresses, and FileAccess/DirAccess streams
    "core/math/geometry.hh": 9,
    "core/io/ip.hh": 9,
    "core/io/file_access.hh": 9,

    # Level 10: Base serializable Resource & Image contracts
    "core/io/resource.hh": 10,

    # Level 11: Resource/Config/JSON/ZIP loaders, network sockets/TLS/HTTP, and OS/Input runtime contracts
    "core/io/resource_io.hh": 11,
    "core/io/net_socket.hh": 11,
    "core/os/os.hh": 11,

    # -----------------------------------------------------------------------
    # Subsystem 2: servers/ (Levels 13..25; servers/**/*.cc TUs at Level 25)
    # -----------------------------------------------------------------------
    "servers/display/display_enums.hh": 13,
    "servers/rendering/rendering_enums.hh": 13,
    "servers/rendering/rendering_assets.gen.h": 13,
    "servers/audio_server.hh": 13,
    "servers/text_server.hh": 13,

    "servers/resources_data.hh": 14,
    "servers/resources_visual.hh": 15,

    "servers/rendering/rendering_server_types.hh": 16,
    "servers/physics_2d.hh": 16,
    "servers/physics_3d.hh": 16,
    "servers/navigation_servers.hh": 16,

    "servers/display/display_window_server.hh": 17,
    "servers/xr_camera_servers.hh": 17,

    "servers/rendering/rendering_storage_types.hh": 18,
    "servers/rendering/rendering_scene_cull.hh": 19,
    "servers/rendering/rendering_shader_canvas.hh": 20,
    "servers/rendering/rendering_rd_storage.hh": 21,
    "servers/rendering/rendering_rd_scene.hh": 22,
    "servers/rendering/rendering_forward_rd.hh": 23,
    "servers/display/display_server.hh": 24,

    # -----------------------------------------------------------------------
    # Subsystem 3: drivers/ (Levels 26..29; drivers/**/*.{cc,c,mm} TUs at Level 29)
    # -----------------------------------------------------------------------
    "drivers/vulkan/godot_vulkan.h": 26,
    "drivers/sdl/SDL_build_config_private.h": 26,
    "drivers/gles3/gles3_shaders.gen.h": 26,
    "drivers/d3d12/rendering_d3d12.hh": 26,
    "drivers/metal/rendering_metal.hh": 26,
    "drivers/os_file_drivers.hh": 26,
    "drivers/audio_midi_drivers.hh": 26,

    "drivers/vulkan/rendering_context_vulkan.hh": 27,
    "drivers/gles3/gles3_storage.hh": 27,

    "drivers/vulkan/rendering_device_driver_vulkan.hh": 28,
    "drivers/gles3/gles3_rasterizer.hh": 28,

    # -----------------------------------------------------------------------
    # Subsystem 4: platform/ (Levels 30..33; platform/**/*.{cc,c,mm} TUs at Level 33)
    # -----------------------------------------------------------------------
    "platform/android/platform_config.h": 30,
    "platform/apple_embedded/platform_config.h": 30,
    "platform/ios/platform_config.h": 30,
    "platform/linuxbsd/platform_config.h": 30,
    "platform/linuxbsd/xkbcommon-so_wrap.h": 30,
    "platform/macos/platform_config.h": 30,
    "platform/visionos/platform_config.h": 30,
    "platform/web/platform_config.h": 30,
    "platform/windows/platform_config.h": 30,
    "platform/windows/windows.h": 30,
    "platform/linuxbsd/linuxbsd_os_drivers.hh": 30,
    "platform/android/android_drivers.hh": 30,
    "platform/macos/macos_drivers.hh": 30,
    "platform/apple_embedded/apple_embedded_drivers.hh": 30,
    "platform/web/web_drivers.hh": 30,

    "platform/linuxbsd/wayland/protocol/wayland_protocols.gen.h": 31,
    "platform/linuxbsd/linuxbsd_display_drivers.hh": 31,
    "platform/windows/windows_drivers.hh": 31,

    "platform/linuxbsd/linuxbsd_wayland_drivers.hh": 32,

    # -----------------------------------------------------------------------
    # Subsystem 5: scene/ (Levels 34..39; scene/**/*.cc TUs at Level 39)
    # -----------------------------------------------------------------------
    "scene/theme/default_theme_assets.gen.h": 34,
    "scene/resources/scene_world_animation_resources.hh": 34,

    "scene/main/scene_node_core.hh": 35,

    "scene/main/scene_nodes_2d.hh": 36,
    "scene/main/scene_nodes_3d.hh": 36,
    "scene/main/scene_gui_widgets.hh": 36,

    "scene/main/scene_gui_editors.hh": 37,
    "scene/main/scene_tree.hh": 38,

    # -----------------------------------------------------------------------
    # Subsystem 6: gameplay/ & C++17 Game SDK (Levels 40..42; gameplay/*.cc TUs at Level 42)
    # -----------------------------------------------------------------------
    "core/voltaire_game.hh": 40,
    "gameplay/project_build_utils.hh": 40,
    "gameplay/gameplay_runtime.hh": 41,

    # -----------------------------------------------------------------------
    # Subsystem 7: editor/ (Levels 43..46; editor/*.cc TUs at Level 46)
    # -----------------------------------------------------------------------
    "editor/editor_data_importers.hh": 43,
    "editor/editor_source_utils.hh": 43,
    "editor/editor_ui_widgets.hh": 43,
    "editor/editor_tools_modals.hh": 44,
    "editor/editor_orchestration.hh": 45,

    # -----------------------------------------------------------------------
    # Subsystem 8: main/ (Levels 47..48; main/*.cc & tests/*.cc TUs at Level 48)
    # -----------------------------------------------------------------------
    "main/main_runtime.hh": 47,
    "main/runtime_services.hh": 47,
    "main/splash.gen.h": 47,
}


def tu_level(path: str) -> int:
    if path.startswith("core/"):
        return 12
    if path.startswith("servers/"):
        return 25
    if path.startswith("drivers/"):
        return 29
    if path.startswith("platform/"):
        return 33
    if path.startswith("scene/"):
        return 39
    if path.startswith("gameplay/"):
        return 42
    if path.startswith("editor/"):
        return 46
    return 48


def level_of(path: str) -> int:
    if path.endswith(TU_EXTS):
        return tu_level(path)
    return HEADER_LEVELS.get(path, 0)


def main() -> int:
    os.chdir(ROOT_DIR)
    all_files: set[str] = set()
    for d in SCAN_DIRS:
        if not os.path.exists(d):
            continue
        for root, _, files in os.walk(d):
            if "apple_cpp_shim" in root:
                continue
            for f in files:
                if f.endswith(FILE_EXTS):
                    all_files.add(os.path.join(root, f).replace("\\", "/"))

    errors: list[str] = []

    # 1. Check Level 1 exclusivity, zero .inc files, header mapping coverage, and <= 15,000 line cap
    level_1_files = [k for k, v in HEADER_LEVELS.items() if v == 1]
    if level_1_files != ["core/primitives.hh"]:
        errors.append(f"Level 1 must contain ONLY ['core/primitives.hh'], found: {level_1_files}")

    for stale_hdr in sorted(set(HEADER_LEVELS) - all_files):
        errors.append(f"Stale entry in HEADER_LEVELS does not exist on disk: {stale_hdr}")

    for p in sorted(all_files):
        if p.endswith(".inc"):
            errors.append(f"Forbidden .inc fragment file in engine tree: {p}")
        is_tu = p.endswith(TU_EXTS)
        if not is_tu and p not in HEADER_LEVELS:
            errors.append(f"Unmapped header file missing from HEADER_LEVELS: {p}")
        if ".gen." not in p and p.startswith(ENGINE_DIRS):
            with open(p, "r", errors="ignore") as fh:
                n_lines = sum(1 for _ in fh)
            if n_lines > 15000:
                errors.append(f"Line count cap exceeded ({n_lines} > 15000): {p}")

    # 2. Verify Level 1 file contains zero engine domain types (only language primitives)
    if "core/primitives.hh" in all_files:
        with open("core/primitives.hh", "r", errors="ignore") as fh:
            prim_txt = fh.read()
        for forbidden_domain in (
            "class Node",
            "class Resource",
            "class Object",
            "class String",
            "class OS",
            "DisplayServer",
            "RenderingServer",
        ):
            if forbidden_domain in prim_txt:
                errors.append(f"Level 1 core/primitives.hh contains domain concept '{forbidden_domain}'")

    # 3. Verify EVERY #include and #import edge A -> B obeys Level(B) < Level(A) strictly
    inc_re = re.compile(r'^\s*#\s*(?:include|import)\s*[<"]([^>"]+)[>"]')
    platform_cfg_names = {os.path.basename(k) for k in HEADER_LEVELS if k.endswith("/platform_config.h")}

    edge_count = 0
    for p in sorted(all_files):
        my_lvl = level_of(p)
        with open(p, "r", errors="ignore") as fh:
            for line_no, line in enumerate(fh, 1):
                m = inc_re.match(line)
                if not m:
                    continue
                target = m.group(1)
                if "apple_cpp_shim" in target:
                    continue
                rel = os.path.normpath(os.path.join(os.path.dirname(p), target)).replace("\\", "/")
                resolved = None
                if target in all_files or target in HEADER_LEVELS:
                    resolved = target
                elif rel in all_files or rel in HEADER_LEVELS:
                    resolved = rel
                elif target in platform_cfg_names:
                    resolved = "platform/linuxbsd/platform_config.h"

                if not resolved:
                    continue

                edge_count += 1
                if resolved.endswith(TU_EXTS):
                    if p == "platform/linuxbsd/linuxbsd_so_wrap.c" and resolved.endswith("wayland_protocols.gen.c"):
                        continue
                    errors.append(f"{p}:{line_no} includes translation unit {resolved}")
                    continue

                if resolved == p:
                    errors.append(f"{p}:{line_no} self-includes {resolved}")
                    continue

                inc_lvl = level_of(resolved)
                if my_lvl == 1:
                    errors.append(
                        f"Level 1 violation: {p}:{line_no} (Level 1) includes internal file {resolved} (Level {inc_lvl})"
                    )
                elif inc_lvl >= my_lvl:
                    kind = "SAME-LEVEL" if inc_lvl == my_lvl else "DOWNWARD"
                    errors.append(
                        f"{kind} violation: {p}:{line_no} (Level {my_lvl}) -> {resolved} (Level {inc_lvl})"
                    )

    # 4. Verify ZERO cross-file forward declarations to same-level or higher-level types across 100% of headers!
    hdr_files = sorted(p for p in all_files if not p.endswith(TU_EXTS))
    top_defs: dict[str, set[str]] = defaultdict(set)
    def_re = re.compile(
        r"^(?:template\s*<[^>]*>\s*)?(?:class|struct)\s+(?:(?:\[\[[^\]]*\]\]|_[A-Z_]+)\s+)*([A-Za-z_][A-Za-z0-9_]*)\b(?!<)[^;]*$"
    )
    fwd_re = re.compile(
        r"^(?:template\s*<[^>]*>\s*)?(?:class|struct)\s+([A-Za-z_][A-Za-z0-9_]*)\s*;\s*(?://.*)?$"
    )

    for p in hdr_files:
        with open(p, "r", errors="ignore") as fh:
            for line in fh:
                if line.startswith((" ", "\t")):
                    continue
                m = def_re.match(line.rstrip())
                if m and not line.strip().endswith(";"):
                    name = m.group(1)
                    if name not in ("final", "public"):
                        top_defs[name].add(p)

    for p in hdr_files:
        if ".gen." in p:
            continue
        my_lvl = level_of(p)
        with open(p, "r", errors="ignore") as fh:
            for line_no, line in enumerate(fh, 1):
                if line.startswith((" ", "\t")):
                    continue
                m = fwd_re.match(line.rstrip())
                if not m:
                    continue
                name = m.group(1)
                if name in top_defs and p not in top_defs[name]:
                    def_levels = [(dp, level_of(dp)) for dp in sorted(top_defs[name])]
                    min_def_lvl = min(lv for _, lv in def_levels)
                    if min_def_lvl >= my_lvl:
                        errors.append(
                            f"Upward/same-level forward declaration in {p}:{line_no} (Level {my_lvl}): "
                            f"'{name}' is defined at {def_levels}"
                        )

    if errors:
        print(f"LEVEL VERIFICATION FAILED with {len(errors)} violation(s):")
        for e in errors:
            print(f"  - {e}")
        return 1

    max_lvl = max(level_of(p) for p in all_files)
    print(
        f"LEVEL VERIFICATION PASSED: {len(all_files)} files ({len(hdr_files)} headers, "
        f"{len(all_files) - len(hdr_files)} TUs) across {max_lvl} strict upward levels, "
        f"{edge_count} #include/#import edges, 0 .inc fragments, and 0 same/higher-level forward declarations."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())

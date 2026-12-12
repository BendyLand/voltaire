/**************************************************************************/
/*  voltaire_game.h                                                       */
/**************************************************************************/
/*                         This file is part of:                          */
/*                            VOLTAIRE ENGINE                             */
/*                https://github.com/BendyLand/Voltaire                   */
/**************************************************************************/

#ifndef VOLTAIRE_GAME_H
#define VOLTAIRE_GAME_H

// Enables slim game-module compilation: excludes internal rendering/physics/OS
// backend drivers that are already compiled into the Voltaire host executable.
#ifndef VOLTAIRE_GAME_MODULE
#define VOLTAIRE_GAME_MODULE 1
#endif

// Always expose the pure C99 Gameplay ABI (usable from C, C++, Odin, Zig, Rust, Nim, C3).
#include "core/voltaire_c.h"

#ifdef __cplusplus

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "core/typedefs.h"
#include "core/os/memory.h"
#include "core/os/os.h"
#include "core/io/file_access.h"
#include "core/math/vector2.h"
#include "core/string/ustring.h"
#include "servers/display/display_server.h"
#include "scene/main/scene_tree.h"

#define VOLTAIRE_GAME_EXPORT VLTR_GAME_EXPORT

extern "C" {
VOLTAIRE_GAME_EXPORT void voltaire_game_init(Window* p_root);
VOLTAIRE_GAME_EXPORT void voltaire_game_process(double p_delta);
VOLTAIRE_GAME_EXPORT void voltaire_game_physics_process(double p_delta);
VOLTAIRE_GAME_EXPORT void voltaire_game_shutdown();
}

#endif // __cplusplus

#endif // VOLTAIRE_GAME_H

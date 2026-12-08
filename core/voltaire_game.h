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

extern "C" {
void voltaire_game_init(Window* p_root);
void voltaire_game_process(double p_delta);
void voltaire_game_physics_process(double p_delta);
void voltaire_game_shutdown();
}

#endif // VOLTAIRE_GAME_H

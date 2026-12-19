-- Skyline Sprint 3D — Stage 1 Moving Platform Script (game.lua)
--
-- Clean example of layering Lua gameplay scripting onto a C++ GameModule (game.cc):
--   - Attaches smooth lateral motion and passenger carry to the middle Stage 1
--     stepping platform ("StepPlatformB") without recompiling C++.
--   - Supports live F6 hot-reloading (`on_reload`) so designers can tweak
--     AMPLITUDE_X or SPEED while playing and immediately feel the change.

local PLATFORM_NAME = "StepPlatformB"
local AMPLITUDE_X   = 1.60   -- meters left/right from center (stays well clear of neighbors)
local SPEED         = 1.25   -- radians per second
local HALF_EXTENTS  = { x = 2.40, y = 0.40, z = 2.40 }

-- Preserved across F6 hot-reloads so the platform never drifts from its original C++ anchor
PlatformMotion = PlatformMotion or {
    platform = nil,
    player = nil,
    base_x = nil,
    base_y = nil,
    base_z = nil,
    prev_x = 0.0,
    prev_y = 0.0,
    prev_z = 0.0,
    player_riding = false,
}

local function bind_scene_nodes()
    PlatformMotion.platform = voltaire.get_node("ObstacleCourse3D/" .. PLATFORM_NAME)
        or voltaire.get_node(PLATFORM_NAME)
    PlatformMotion.player = voltaire.get_node("ObstacleCourse3D/RunnerCharacter3D")
        or voltaire.get_node("RunnerCharacter3D")

    if PlatformMotion.platform and PlatformMotion.platform:is_valid() then
        local px, py, pz = PlatformMotion.platform:get_global_position()
        if PlatformMotion.base_x == nil then
            PlatformMotion.base_x, PlatformMotion.base_y, PlatformMotion.base_z = px, py, pz
        end
        PlatformMotion.prev_x, PlatformMotion.prev_y, PlatformMotion.prev_z = px, py, pz
    end
end

local function is_standing_on_platform(px, py, pz, bx, by, bz)
    return math.abs(px - bx) <= (HALF_EXTENTS.x + 0.45)
       and math.abs(pz - bz) <= (HALF_EXTENTS.z + 0.45)
       and (py - by) >= (HALF_EXTENTS.y + 0.38)
       and (py - by) <= (HALF_EXTENTS.y + 1.35)
end

function init(root)
    bind_scene_nodes()
end

function on_reload(root)
    bind_scene_nodes()
    print(string.format(
        "Reloaded %s motion (amplitude_x = %.2fm, speed = %.2f)",
        PLATFORM_NAME, AMPLITUDE_X, SPEED
    ))
end

function physics_process(dt)
    local plat = PlatformMotion.platform
    if not plat or not plat:is_valid() then
        return
    end

    local t = voltaire.time()
    local next_x = PlatformMotion.base_x + math.sin(t * SPEED) * AMPLITUDE_X
    local next_y = PlatformMotion.base_y
    local next_z = PlatformMotion.base_z

    local dx = next_x - PlatformMotion.prev_x
    local dy = next_y - PlatformMotion.prev_y
    local dz = next_z - PlatformMotion.prev_z

    -- Carry the C++ character controller smoothly when standing on the platform
    local player = PlatformMotion.player
    if player and player:is_valid() and player:is_on_floor() then
        local px, py, pz = player:get_global_position()
        if is_standing_on_platform(
            px, py, pz,
            PlatformMotion.prev_x, PlatformMotion.prev_y, PlatformMotion.prev_z
        ) then
            player:set_global_position(px + dx, py + dy, pz + dz)
            if not PlatformMotion.player_riding then
                PlatformMotion.player_riding = true
                plat:set_material(0.24, 0.56, 0.72, 0.42, 0.16, 0.04, 0.16, 0.24, 1.0)
                if not vltr.is_editor_preview() then
                    vltr.play_tone("sine", 420, 620, 0.08, 0.16)
                end
            end
        elseif PlatformMotion.player_riding then
            PlatformMotion.player_riding = false
            plat:set_material(0.28, 0.39, 0.54, 0.50, 0.14, 0.0, 0.0, 0.0, 1.0)
        end
    elseif PlatformMotion.player_riding then
        PlatformMotion.player_riding = false
        plat:set_material(0.28, 0.39, 0.54, 0.50, 0.14, 0.0, 0.0, 0.0, 1.0)
    end

    plat:set_global_position(next_x, next_y, next_z)
    PlatformMotion.prev_x, PlatformMotion.prev_y, PlatformMotion.prev_z = next_x, next_y, next_z
end

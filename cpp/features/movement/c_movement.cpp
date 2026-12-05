#include "c_movement.hpp"

#include <cstdint>

#include "../../sdk/players/c_player.hpp"

movement_settings movement_cfg;

static bool valid_ptr(const void* ptr)
{
    return ptr && (reinterpret_cast<uintptr_t>(ptr) % 8) == 0;
}

static void* last_controller = nullptr;
static float original_crouch_speed = 1.0f;

void c_movement::update()
{
    c_player* local = c_player::get_local();

    void* controller = nullptr;
    if (local && local->valid())
        controller = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(local->instance) + 0x60);

    if (!movement_cfg.crouch_speed_enabled) {
        if (valid_ptr(last_controller) && local && local->valid())
            *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(last_controller) + 0xB0) = original_crouch_speed;
        last_controller = nullptr;
        return;
    }

    if (!valid_ptr(controller))
        return;

    if (controller != last_controller) {
        last_controller = controller;
        original_crouch_speed = *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(controller) + 0xB0);
    }

    *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(controller) + 0xB0) = movement_cfg.crouch_speed;
}

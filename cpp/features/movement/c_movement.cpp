#include "c_movement.hpp"

#include "../../sdk/game/c_game.hpp"
#include "../../sdk/memory/c_mem.hpp"
#include "../../sdk/offsets.hpp"

movement_settings movement_cfg;

movement_settings::movement_settings()
    : crouch_speed_enabled(false)
    , crouch_speed(2.0f)
{
}

namespace {

void* g_last_controller = nullptr;
float g_original_crouch_speed = 1.0f;

void* ptr_field(const void* object, uintptr_t offset)
{
    void* value = nullptr;
    c_mem::read((uintptr_t)object + offset, value);
    return value;
}

void apply_crouch_speed(void* local)
{
    void* controller = local ? ptr_field(local, off::PM_CHARACTER_CONTROLLER) : nullptr;

    if (!movement_cfg.crouch_speed_enabled) {
        if (c_mem::is_object(g_last_controller))
            c_mem::write_value((uintptr_t)g_last_controller + off::CC_CROUCH_SPEED, g_original_crouch_speed);
        g_last_controller = nullptr;
        return;
    }

    if (!c_mem::is_object(controller))
        return;

    if (controller != g_last_controller) {
        g_last_controller = controller;
        c_mem::read_value((uintptr_t)controller + off::CC_CROUCH_SPEED, g_original_crouch_speed);
    }

    c_mem::write_value((uintptr_t)controller + off::CC_CROUCH_SPEED, movement_cfg.crouch_speed);
}

}

void c_movement::on_frame(void* local)
{
    if (!c_game::ready())
        return;

    apply_crouch_speed(local);
}

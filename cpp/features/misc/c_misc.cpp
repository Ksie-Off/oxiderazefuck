#include "c_misc.hpp"

#include <chrono>
#include <cstdint>

#include "../../sdk/game/c_game.hpp"

misc_settings misc_cfg;

misc_settings::misc_settings()
    : unlock_fps(false)
{
}

namespace {

uint64_t now_ms()
{
    return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

uint64_t g_last_apply = 0;
int g_applied_fps = 0;

}

void c_misc::on_tick()
{
    if (!c_game::ready())
        return;

    if (misc_cfg.unlock_fps) {
        uint64_t time = now_ms();
        if (g_applied_fps == 120 && time - g_last_apply < 2000)
            return;

        g_last_apply = time;
        g_applied_fps = 120;
        c_game::set_target_frame_rate(120);
        return;
    }

    if (g_applied_fps != 0) {
        g_applied_fps = 0;
        c_game::set_target_frame_rate(60);
    }
}

#include "c_world.hpp"

#include <cstdint>

#include "../../hooks/dobby.h"
#include "../../sdk/game/c_game.hpp"
#include "../../sdk/offsets.hpp"

world_settings world_cfg;

world_settings::world_settings()
    : unlock_items(false)
    , unbreaking_tools(false)
{
}

namespace {

bool (*g_orig_is_unlocked)(void*, void*) = nullptr;
void (*g_orig_set_durability)(void*, float) = nullptr;

bool hook_is_unlocked(void* instance, void* item)
{
    if (world_cfg.unlock_items)
        return true;

    if (g_orig_is_unlocked)
        return g_orig_is_unlocked(instance, item);

    return false;
}

void hook_set_durability(void* item, float value)
{
    if (world_cfg.unbreaking_tools)
        return;

    if (g_orig_set_durability)
        g_orig_set_durability(item, value);
}

}

void c_world::install_hooks()
{
    uintptr_t image = c_game::image_base();
    if (!image)
        return;

    DobbyHook((void*)(image + off::PB_IS_UNLOCKED), (void*)hook_is_unlocked, (void**)&g_orig_is_unlocked);
    DobbyHook((void*)(image + off::ITEMEX_SET_DURABILITY), (void*)hook_set_durability, (void**)&g_orig_set_durability);
}

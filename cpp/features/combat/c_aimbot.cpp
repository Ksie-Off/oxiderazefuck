#include "c_aimbot.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>

#include "../../hooks/dobby.h"
#include "../../interface/rendering/imgui/imgui.h"
#include "../../sdk/base/c_base.hpp"
#include "../../sdk/camera/c_camera.hpp"
#include "../../sdk/players/c_player.hpp"

aimbot_settings aimbot_cfg;

static bool hook_installed = false;
static void (*original_mouse_look_update)(void*) = nullptr;

static bool find_target(Vector3& target)
{
    c_camera* camera = c_camera::get_main();
    if (!camera->valid())
        return false;

    Vector2 size = c_camera::screen_size();
    Vector2 center(size.x * 0.5f, size.y * 0.5f);
    float best_distance = aimbot_cfg.fov * aimbot_cfg.fov;
    bool found = false;

    for (auto& player : c_player::get_all()) {
        if (!player.valid() || player.is_local() || !player.is_alive())
            continue;

        Vector3 head = player.get_head_position();
        Vector2 screen;
        if (!camera->world_to_screen(head, screen))
            continue;

        float dx = screen.x - center.x;
        float dy = screen.y - center.y;
        float distance = dx * dx + dy * dy;

        if (distance <= best_distance) {
            best_distance = distance;
            target = head;
            found = true;
        }
    }

    return found;
}

static void apply_aim(void* mouse_look)
{
    if (!mouse_look || !base || !base->unity_base)
        return;

    Vector3 target;
    if (!find_target(target))
        return;

    void* look_root = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(mouse_look) + 0x20);
    if (!look_root)
        return;

    c_camera* camera = c_camera::get_main();
    if (!camera->valid())
        return;

    Vector3 desired = (target - camera->get_position()).normalized();
    if (desired.empty())
        return;

    auto get_forward = reinterpret_cast<Vector3(*)(void*)>(base->unity_base + 0x3539B44);
    auto set_rotation = reinterpret_cast<void(*)(void*, Quaternion)>(base->unity_base + 0x35398CC);
    auto look_rotation = reinterpret_cast<Quaternion(*)(Vector3, Vector3)>(base->unity_base + 0x35280E8);

    Vector3 current = get_forward(look_root);
    float alpha = aimbot_cfg.smooth > 1.0f ? 1.0f / aimbot_cfg.smooth : 1.0f;
    Vector3 blended = (current * (1.0f - alpha) + desired * alpha).normalized();
    if (blended.empty())
        return;

    set_rotation(look_root, look_rotation(blended, Vector3(0.0f, 1.0f, 0.0f)));

    float yaw = atan2f(blended.x, blended.z) * 57.29578f;
    float pitch = -asinf(blended.y) * 57.29578f;
    *reinterpret_cast<Vector2*>(reinterpret_cast<uintptr_t>(mouse_look) + 0x48) = Vector2(yaw, pitch);
}

static void apply_no_recoil()
{
    c_player* local = c_player::get_local();
    if (!local->valid())
        return;

    void* weapons = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(local->instance) + 0x148);
    if (!weapons)
        return;

    int count = *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(weapons) + 0x18);
    if (count <= 0 || count > 64)
        return;

    void** data = reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(weapons) + 0x20);
    for (int i = 0; i < count; ++i) {
        void* weapon = data[i];
        if (!weapon)
            continue;

        void* klass = *reinterpret_cast<void**>(weapon);
        const char* class_name = klass ? *reinterpret_cast<const char**>(reinterpret_cast<uintptr_t>(klass) + 0x10) : nullptr;
        if (class_name && strcmp(class_name, "FPHitscan") == 0) {
            *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(weapon) + 0xBC) = 0.0f;
            *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(weapon) + 0xC0) = 0.0f;
        }
    }
}

static void hook_mouse_look_update(void* self)
{
    if (original_mouse_look_update)
        original_mouse_look_update(self);

    if (!aimbot_cfg.enabled)
        return;

    c_player* local = c_player::get_local();
    if (!local->valid())
        return;

    void* local_mouse_look = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(local->instance) + 0x70);
    if (self != local_mouse_look)
        return;

    apply_aim(self);
}

void c_aimbot::initialize()
{
    if (!base || !base->unity_base)
        return;

    void* target = reinterpret_cast<void*>(base->unity_base + 0x1E20810);
    hook_installed = DobbyHook(target, reinterpret_cast<void*>(hook_mouse_look_update), reinterpret_cast<void**>(&original_mouse_look_update)) == 0;
}

void c_aimbot::update()
{
    if (!base || !base->unity_base)
        return;

    if (aimbot_cfg.no_recoil)
        apply_no_recoil();

    if (aimbot_cfg.enabled && !hook_installed) {
        c_player* local = c_player::get_local();
        if (local->valid()) {
            void* mouse_look = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(local->instance) + 0x70);
            if (mouse_look)
                apply_aim(mouse_look);
        }
    }
}

void c_aimbot::draw_fov()
{
    if (!aimbot_cfg.enabled || !aimbot_cfg.show_fov)
        return;

    ImGuiIO& io = ImGui::GetIO();
    ImVec2 center(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    ImGui::GetBackgroundDrawList()->AddCircle(center, aimbot_cfg.fov, IM_COL32(255, 255, 255, 120), 64, 1.5f);
}

void c_aimbot::on_mouse_look_update(void* mouse_look)
{
    hook_mouse_look_update(mouse_look);
}

#include "c_aimbot.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>

#include "../../interface/rendering/imgui/imgui.h"
#include "../../sdk/base/c_base.hpp"
#include "../../sdk/camera/c_camera.hpp"
#include "../../sdk/players/c_player.hpp"

aimbot_settings aimbot_cfg;

static bool valid_ptr(const void* ptr)
{
    return ptr && (reinterpret_cast<uintptr_t>(ptr) % 8) == 0;
}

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
    if (!valid_ptr(mouse_look))
        return;

    Vector3 target;
    if (!find_target(target))
        return;

    c_camera* camera = c_camera::get_main();
    if (!camera->valid())
        return;

    Vector3 desired = (target - camera->get_position()).normalized();
    if (desired.empty())
        return;

    float desired_pitch = -asinf(desired.y) * 57.29578f;
    float desired_yaw = atan2f(desired.x, desired.z) * 57.29578f;

    float* look_angles = reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(mouse_look) + 0x48);

    float current_pitch = look_angles[0];
    float current_yaw = look_angles[1];

    float delta_yaw = desired_yaw - current_yaw;
    if (delta_yaw > 180.0f)
        delta_yaw -= 360.0f;
    else if (delta_yaw < -180.0f)
        delta_yaw += 360.0f;

    float delta_pitch = desired_pitch - current_pitch;

    float alpha = aimbot_cfg.smooth > 1.0f ? 1.0f / aimbot_cfg.smooth : 1.0f;

    look_angles[0] = current_pitch + delta_pitch * alpha;
    look_angles[1] = current_yaw + delta_yaw * alpha;
}

static void apply_no_recoil(c_player* local)
{
    if (!local || !local->valid())
        return;

    void* weapons = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(local->instance) + 0x148);
    if (!valid_ptr(weapons))
        return;

    int count = *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(weapons) + 0x18);
    if (count <= 0 || count > 64)
        return;

    void** data = reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(weapons) + 0x20);
    if (!valid_ptr(data))
        return;

    for (int i = 0; i < count; ++i) {
        void* weapon = data[i];
        if (!valid_ptr(weapon))
            continue;

        void* klass = *reinterpret_cast<void**>(weapon);
        if (!valid_ptr(klass))
            continue;

        const char* class_name = *reinterpret_cast<const char**>(reinterpret_cast<uintptr_t>(klass) + 0x10);
        if (class_name && strcmp(class_name, "FPHitscan") == 0) {
            *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(weapon) + 0xBC) = 0.0f;
            *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(weapon) + 0xC0) = 0.0f;
        }
    }
}

void c_aimbot::update()
{
    if (!base || !base->unity_base)
        return;

    if (!aimbot_cfg.enabled && !aimbot_cfg.no_recoil)
        return;

    c_player* local = c_player::get_local();
    if (!local || !local->valid())
        return;

    if (aimbot_cfg.no_recoil)
        apply_no_recoil(local);

    if (!aimbot_cfg.enabled)
        return;

    void* mouse_look = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(local->instance) + 0x70);
    if (valid_ptr(mouse_look))
        apply_aim(mouse_look);
}

void c_aimbot::draw_fov()
{
    if (!aimbot_cfg.enabled || !aimbot_cfg.show_fov)
        return;

    ImGuiIO& io = ImGui::GetIO();
    ImVec2 center(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    ImGui::GetBackgroundDrawList()->AddCircle(center, aimbot_cfg.fov, IM_COL32(255, 255, 255, 120), 64, 1.5f);
}

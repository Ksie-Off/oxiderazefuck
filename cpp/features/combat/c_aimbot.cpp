#include "c_aimbot.hpp"

#include <atomic>
#include <cmath>

#include "../../interface/rendering/imgui/imgui.h"
#include "../../sdk/game/c_game.hpp"
#include "../../sdk/math/c_vector.hpp"
#include "../../sdk/memory/c_mem.hpp"
#include "../../sdk/offsets.hpp"

aimbot_settings aimbot_cfg;

aimbot_settings::aimbot_settings()
    : enabled(false)
    , fov(60.0f)
{
}

namespace {

constexpr float BIND_RADIUS = 36.0f;

std::atomic<bool> g_bind_active{ false };

void* ptr_field(const void* object, uintptr_t offset)
{
    void* value = nullptr;
    c_mem::read((uintptr_t)object + offset, value);
    return value;
}

void bind_center(float width, float height, float& x, float& y)
{
    x = width - 70.0f;
    y = height - 170.0f;
}

bool find_aim_target(void* local, void* camera, Vector3& out_eyes)
{
    if (!camera)
        return false;

    float width = 0.0f;
    float height = 0.0f;
    c_game::get_screen_size(width, height);

    if (width <= 1.0f || height <= 1.0f)
        return false;

    float fov = aimbot_cfg.fov;
    if (fov <= 0.0f)
        return false;

    float center_x = width * 0.5f;
    float center_y = height * 0.5f;
    float fov_squared = fov * fov;

    Vector3 my_eyes = c_game::player_eyes(local);
    bool found = false;
    float best_distance = 1000000.0f;

    for (void* player : c_game::players()) {
        if (!c_game::player_alive(player))
            continue;

        Vector3 body = c_game::player_body(player);
        if (body.empty())
            continue;

        float distance = Vector3::distance(my_eyes, body);
        if (distance > 400.0f || distance >= best_distance)
            continue;

        Vector3 eyes = c_game::player_eyes(player);
        Vector3 screen;
        if (!c_game::world_to_screen(camera, eyes, screen))
            continue;

        float dx = screen.x - center_x;
        float dy = screen.y - center_y;
        if (dx * dx + dy * dy > fov_squared)
            continue;

        best_distance = distance;
        out_eyes = eyes;
        found = true;
    }

    return found;
}

bool apply_mouse_aim(void* mouse_look, const Vector3& target)
{
    void* local = c_game::cached_local();
    if (!local)
        return false;

    Vector3 eyes = c_game::player_eyes(local);
    Vector3 direction = target - eyes;
    float length = direction.length();
    if (length < 0.01f)
        return false;

    float desired_yaw = atan2f(direction.x, direction.z) * 57.29578f;
    float desired_pitch = -asinf(direction.y / length) * 57.29578f;

    Vector2 current;
    if (!c_mem::read((uintptr_t)mouse_look + off::ML_LOOK_ANGLES, current))
        return false;

    float delta_yaw = desired_yaw - current.y;
    if (delta_yaw > 180.0f)
        delta_yaw -= 360.0f;
    else if (delta_yaw < -180.0f)
        delta_yaw += 360.0f;

    float pitch = desired_pitch;
    if (pitch > 89.0f)
        pitch = 89.0f;
    else if (pitch < -89.0f)
        pitch = -89.0f;

    Vector2 updated(pitch, current.y + delta_yaw);
    return c_mem::write((uintptr_t)mouse_look + off::ML_LOOK_ANGLES, &updated, sizeof(updated));
}

}

void c_aimbot::on_frame(void* local)
{
    if (!c_game::ready())
        return;

    if (!aimbot_cfg.enabled || !g_bind_active.load(std::memory_order_relaxed))
        return;

    if (!local || !c_game::player_alive(local))
        return;

    void* mouse_look = ptr_field(local, off::PM_MOUSELOOK);
    if (!c_mem::is_object(mouse_look))
        return;

    void* camera = c_game::camera();
    Vector3 target;
    if (camera && find_aim_target(local, camera, target))
        apply_mouse_aim(mouse_look, target);
}

void c_aimbot::reset()
{
    g_bind_active.store(false, std::memory_order_relaxed);
}

bool c_aimbot::aim_at(void* mouse_look, const Vector3& target)
{
    if (!c_game::ready() || !mouse_look)
        return false;

    return apply_mouse_aim(mouse_look, target);
}

void c_aimbot::draw_bind(float width, float height)
{
    if (!aimbot_cfg.enabled || width <= 1.0f || height <= 1.0f)
        return;

    ImDrawList* list = ImGui::GetForegroundDrawList();
    if (!list)
        return;

    float x = 0.0f;
    float y = 0.0f;
    bind_center(width, height, x, y);

    list->AddCircleFilled(ImVec2(x, y), BIND_RADIUS, IM_COL32(255, 255, 255, 245), 48);

    if (g_bind_active.load(std::memory_order_relaxed))
        list->AddCircle(ImVec2(x, y), BIND_RADIUS - 3.0f, IM_COL32(40, 40, 40, 220), 48, 3.0f);

    ImFont* font = ImGui::GetFont();
    float size = 15.0f;
    const char* label = "Aim";
    ImVec2 text_size = font->CalcTextSizeA(size, 999999.0f, 0.0f, label);
    list->AddText(font, size, ImVec2(x - text_size.x * 0.5f, y - text_size.y * 0.5f), IM_COL32(0, 0, 0, 255), label);
}

bool c_aimbot::bind_hit(float x, float y, float width, float height)
{
    if (!aimbot_cfg.enabled || width <= 1.0f || height <= 1.0f)
        return false;

    float cx = 0.0f;
    float cy = 0.0f;
    bind_center(width, height, cx, cy);

    float dx = x - cx;
    float dy = y - cy;
    float radius = BIND_RADIUS + 10.0f;
    return dx * dx + dy * dy <= radius * radius;
}

bool c_aimbot::bind_active()
{
    return g_bind_active.load(std::memory_order_relaxed);
}

void c_aimbot::set_bind_active(bool active)
{
    g_bind_active.store(active, std::memory_order_relaxed);
}

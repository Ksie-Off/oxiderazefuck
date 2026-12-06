#include "c_aimbot.hpp"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>

#include "../../hooks/dobby.h"
#include "../../interface/rendering/imgui/imgui.h"
#include "../../sdk/game/c_game.hpp"
#include "../../sdk/math/c_vector.hpp"
#include "../../sdk/memory/c_mem.hpp"
#include "../../sdk/offsets.hpp"

aimbot_settings aimbot_cfg;

aimbot_settings::aimbot_settings()
    : enabled(false)
    , show_fov(false)
    , bind(false)
    , bind_mode(1)
    , fov(60.0f)
    , smooth(5.0f)
    , magic_bullet(false)
    , magic_distance(100.0f)
    , bind_offset_x(70.0f)
    , bind_offset_y(170.0f)
{
}

namespace {

constexpr float BIND_RADIUS = 36.0f;

std::atomic<bool> g_bind_active{ false };
std::atomic<bool> g_bind_down{ false };

void* ptr_field(const void* object, uintptr_t offset)
{
    void* value = nullptr;
    c_mem::read((uintptr_t)object + offset, value);
    return value;
}

void bind_center(float width, float height, float& x, float& y)
{
    x = width - aimbot_cfg.bind_offset_x;
    y = height - aimbot_cfg.bind_offset_y;
}

using cmd_verify_shot_t = void (*)(void*, int, bool, uint32_t, int, Vector3, Vector3, int);

cmd_verify_shot_t g_orig_verify_shot = nullptr;
bool g_magic_installed = false;

void* nearest_enemy_body(void* local, float max_distance, Vector3& out_position, Vector3& out_my_position)
{
    out_my_position = c_game::player_body(local);
    if (out_my_position.empty())
        return nullptr;

    void* best = nullptr;
    float best_distance = max_distance > 0.0f ? max_distance : 1000000.0f;

    for (void* player : c_game::players()) {
        if (!player || player == local || !c_game::player_alive(player))
            continue;

        Vector3 position = c_game::player_body(player);
        if (position.empty())
            continue;

        float distance = Vector3::distance(out_my_position, position);
        if (distance < best_distance) {
            best_distance = distance;
            best = player;
            out_position = position;
        }
    }

    return best;
}

void hook_cmd_verify_shot(void* weapon, int weapon_id, bool hit, uint32_t target_id, int hitbox_id,
                          Vector3 hit_point, Vector3 direction, int frame_count)
{
    if (!g_orig_verify_shot)
        return;

    if (!aimbot_cfg.magic_bullet || !weapon) {
        g_orig_verify_shot(weapon, weapon_id, hit, target_id, hitbox_id, hit_point, direction, frame_count);
        return;
    }

    void* local = c_game::cached_local();
    if (!local)
        local = c_game::local_player();

    int weapon_index = -1;
    c_mem::read((uintptr_t)weapon + off::PLAYER_WEAPON_ID, weapon_index);

    if (!local || weapon_index < 0) {
        g_orig_verify_shot(weapon, weapon_id, hit, target_id, hitbox_id, hit_point, direction, frame_count);
        return;
    }

    Vector3 my_position;
    Vector3 target_position;
    void* best = nearest_enemy_body(local, aimbot_cfg.magic_distance, target_position, my_position);
    uint32_t target = best ? c_game::player_net_id(best) : 0;

    if (!best || !target) {
        g_orig_verify_shot(weapon, weapon_id, hit, target_id, hitbox_id, hit_point, direction, frame_count);
        return;
    }

    int frame = c_game::simulation_frame();
    if (frame <= 0)
        frame = frame_count;

    Vector3 new_direction = target_position - my_position;
    int roll = 1 + (rand() % 100);

    if (roll <= 70) {
        Vector3 point(target_position.x, target_position.y + 1.25f, target_position.z);
        g_orig_verify_shot(weapon, weapon_id, true, target, 2, point, new_direction, frame);
    } else if (roll <= 95) {
        Vector3 point(target_position.x, target_position.y + 0.5f, target_position.z);
        g_orig_verify_shot(weapon, weapon_id, true, target, 1, point, new_direction, frame);
    } else {
        Vector3 point(229229.0f, 99999.0f, 0.0f);
        Vector3 zero;
        g_orig_verify_shot(weapon, weapon_id, false, (uint32_t)-999, 0, point, zero, frame);
    }
}

void ensure_magic_hook()
{
    if (g_magic_installed)
        return;

    uintptr_t image = c_game::image_base();
    if (!image)
        return;

    g_magic_installed = true;
    void* target = (void*)(image + off::PW_CMD_VERIFY_SHOT);
    DobbyHook(target, (void*)hook_cmd_verify_shot, (void**)&g_orig_verify_shot);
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

    float* look_angles = reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(mouse_look) + off::ML_LOOK_ANGLES);
    float current_pitch = look_angles[0];
    float current_yaw = look_angles[1];

    if (!std::isfinite(current_pitch) || !std::isfinite(current_yaw))
        return false;

    float delta_yaw = desired_yaw - current_yaw;
    if (delta_yaw > 180.0f)
        delta_yaw -= 360.0f;
    else if (delta_yaw < -180.0f)
        delta_yaw += 360.0f;

    float smooth = aimbot_cfg.smooth;
    if (smooth < 1.0f)
        smooth = 1.0f;
    else if (smooth > 20.0f)
        smooth = 20.0f;

    float alpha = 1.0f / smooth;
    float pitch = current_pitch + (desired_pitch - current_pitch) * alpha;
    float yaw = current_yaw + delta_yaw * alpha;

    if (pitch > 89.0f)
        pitch = 89.0f;
    else if (pitch < -89.0f)
        pitch = -89.0f;

    look_angles[0] = pitch;
    look_angles[1] = yaw;
    return true;
}

}

void c_aimbot::on_frame(void* local)
{
    if (!c_game::ready())
        return;

    if (aimbot_cfg.magic_bullet)
        ensure_magic_hook();

    if (!aimbot_cfg.enabled) {
        g_bind_active.store(false, std::memory_order_relaxed);
        g_bind_down.store(false, std::memory_order_relaxed);
        return;
    }

    if (!aimbot_cfg.bind) {
        g_bind_active.store(false, std::memory_order_relaxed);
    } else if (!g_bind_active.load(std::memory_order_relaxed)) {
        return;
    }

    if (!local || !c_game::player_alive(local))
        return;

    void* mouse_look = ptr_field(local, off::PM_MOUSELOOK);
    if (!c_mem::is_object(mouse_look) || c_mem::klass_name(mouse_look) != "MouseLook")
        return;

    void* camera = c_game::camera();
    Vector3 target;
    if (camera && find_aim_target(local, camera, target))
        apply_mouse_aim(mouse_look, target);
}

void c_aimbot::reset()
{
    g_bind_active.store(false, std::memory_order_relaxed);
    g_bind_down.store(false, std::memory_order_relaxed);
}

bool c_aimbot::aim_at(void* mouse_look, const Vector3& target)
{
    if (!c_game::ready() || !mouse_look)
        return false;

    return apply_mouse_aim(mouse_look, target);
}

void c_aimbot::draw_bind(float width, float height)
{
    if (!aimbot_cfg.enabled || !aimbot_cfg.bind || width <= 1.0f || height <= 1.0f)
        return;

    ImDrawList* list = ImGui::GetForegroundDrawList();
    if (!list)
        return;

    float x = 0.0f;
    float y = 0.0f;
    bind_center(width, height, x, y);

    bool active = g_bind_active.load(std::memory_order_relaxed);
    list->AddCircleFilled(ImVec2(x, y), BIND_RADIUS, IM_COL32(255, 255, 255, active ? 255 : 230), 48);
    list->AddCircle(ImVec2(x, y), BIND_RADIUS, IM_COL32(0, 0, 0, active ? 220 : 90), 48, active ? 3.0f : 1.5f);

    ImFont* font = ImGui::GetFont();
    float size = 15.0f;
    const char* label = "Aim";
    ImVec2 text_size = font->CalcTextSizeA(size, 999999.0f, 0.0f, label);
    list->AddText(font, size, ImVec2(x - text_size.x * 0.5f, y - text_size.y * 0.5f), IM_COL32(0, 0, 0, 255), label);
}

void c_aimbot::draw_fov(float width, float height)
{
    if (!aimbot_cfg.enabled || !aimbot_cfg.show_fov || aimbot_cfg.fov <= 0.0f)
        return;

    ImGuiIO& io = ImGui::GetIO();
    if (width <= 1.0f || height <= 1.0f) {
        width = io.DisplaySize.x;
        height = io.DisplaySize.y;
    }

    if (width <= 1.0f || height <= 1.0f)
        return;

    ImGui::GetBackgroundDrawList()->AddCircle(ImVec2(width * 0.5f, height * 0.5f),
                                              aimbot_cfg.fov, IM_COL32(255, 255, 255, 140), 64, 1.5f);
}

bool c_aimbot::bind_hit(float x, float y, float width, float height)
{
    if (!aimbot_cfg.enabled || !aimbot_cfg.bind || width <= 1.0f || height <= 1.0f)
        return false;

    float cx = 0.0f;
    float cy = 0.0f;
    bind_center(width, height, cx, cy);

    float dx = x - cx;
    float dy = y - cy;
    float radius = BIND_RADIUS + 10.0f;
    return dx * dx + dy * dy <= radius * radius;
}

void c_aimbot::bind_position(float width, float height, float& x, float& y)
{
    bind_center(width, height, x, y);
}

void c_aimbot::set_bind_position(float x, float y, float width, float height)
{
    if (width <= 1.0f || height <= 1.0f)
        return;

    float margin = BIND_RADIUS + 8.0f;
    if (x < margin)
        x = margin;
    else if (x > width - margin)
        x = width - margin;

    if (y < margin)
        y = margin;
    else if (y > height - margin)
        y = height - margin;

    aimbot_cfg.bind_offset_x = width - x;
    aimbot_cfg.bind_offset_y = height - y;
}

bool c_aimbot::bind_active()
{
    return g_bind_active.load(std::memory_order_relaxed);
}

void c_aimbot::set_bind_active(bool active)
{
    g_bind_active.store(active, std::memory_order_relaxed);
}

void c_aimbot::set_bind_down(bool down)
{
    if (!aimbot_cfg.enabled || !aimbot_cfg.bind) {
        g_bind_down.store(false, std::memory_order_relaxed);
        g_bind_active.store(false, std::memory_order_relaxed);
        return;
    }

    bool was_down = g_bind_down.exchange(down, std::memory_order_relaxed);

    if (aimbot_cfg.bind_mode == 0) {
        g_bind_active.store(down, std::memory_order_relaxed);
    } else if (down && !was_down) {
        g_bind_active.store(!g_bind_active.load(std::memory_order_relaxed), std::memory_order_relaxed);
    }
}

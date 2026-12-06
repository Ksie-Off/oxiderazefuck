#include "c_aimbot.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>

#include "../../interface/rendering/imgui/imgui.h"
#include "../../sdk/game/c_game.hpp"
#include "../../sdk/math/c_vector.hpp"
#include "../../sdk/memory/c_mem.hpp"
#include "../../sdk/offsets.hpp"

aimbot_settings aimbot_cfg;

aimbot_settings::aimbot_settings()
    : enabled(false)
    , show_fov(false)
    , no_recoil(false)
    , aim_kill(false)
    , aim_tools(false)
    , ignore_friends(false)
    , fov(600.0f)
    , smooth(1.0f)
    , aim_distance(210.0f)
    , predict_ms(130.0f)
{
}

namespace {

using cmd_verify_shot_t = void (*)(void*, int, bool, uint32_t, int, Vector3, Vector3, int);
using cmd_verify_hit_t = void (*)(void*, int, bool, uint32_t, int, int);

float g_next_fire = 0.0f;

struct target_history {
    Vector3 position;
    Vector3 velocity;
    float time = 0.0f;
    bool valid = false;
};

std::map<void*, target_history> g_history;

void* ptr_field(const void* object, uintptr_t offset)
{
    void* value = nullptr;
    c_mem::read((uintptr_t)object + offset, value);
    return value;
}

void call_verify_shot(void* weapon, int weapon_id, bool hit, uint32_t target_id, int hitbox_id,
                      const Vector3& hit_point, const Vector3& direction, int frame)
{
    uintptr_t image = c_game::image_base();
    if (!image)
        return;

    reinterpret_cast<cmd_verify_shot_t>(image + off::PW_CMD_VERIFY_SHOT)(weapon, weapon_id, hit, target_id,
                                                                         hitbox_id, hit_point, direction, frame);
}

void call_verify_hit(void* weapon, int weapon_id, bool hit, uint32_t target_id, int hitbox_id, int frame)
{
    uintptr_t image = c_game::image_base();
    if (!image)
        return;

    reinterpret_cast<cmd_verify_hit_t>(image + off::PW_CMD_VERIFY_HIT)(weapon, weapon_id, hit, target_id, hitbox_id, frame);
}

void* find_nearest_body(void* local, float max_distance, Vector3& out_position)
{
    Vector3 mine = c_game::player_body(local);
    void* best = nullptr;
    float best_distance = max_distance > 0.0f ? max_distance : 1000000.0f;

    for (void* player : c_game::players()) {
        if (!c_game::player_alive(player))
            continue;

        if (!c_mem::is_object(ptr_field(player, off::PM_CHARACTER_MODEL)))
            continue;

        if (aimbot_cfg.ignore_friends && c_game::player_is_friend(player))
            continue;

        Vector3 position = c_game::player_body(player);
        if (position.empty())
            continue;

        float distance = Vector3::distance(mine, position);
        if (distance < best_distance) {
            best_distance = distance;
            best = player;
            out_position = position;
        }
    }

    return best;
}

bool find_aim_target(void* local, void* camera, Vector3& out_eyes)
{
    if (!camera)
        return false;

    Vector3 my_eyes = c_game::player_eyes(local);
    float width = 0.0f;
    float height = 0.0f;
    c_game::get_screen_size(width, height);

    float center_x = width * 0.5f;
    float center_y = height * 0.5f;
    float fov = aimbot_cfg.fov > 0.0f ? aimbot_cfg.fov : 100000.0f;
    float fov_squared = fov * fov;
    float max_distance = aimbot_cfg.aim_distance > 0.0f ? aimbot_cfg.aim_distance : 100000.0f;

    bool found = false;
    float best_distance = 1000000.0f;

    for (void* player : c_game::players()) {
        if (!c_game::player_alive(player))
            continue;

        if (!c_mem::is_object(ptr_field(player, off::PM_CHARACTER_MODEL)))
            continue;

        if (aimbot_cfg.ignore_friends && c_game::player_is_friend(player))
            continue;

        Vector3 body = c_game::player_body(player);
        if (body.empty())
            continue;

        float distance = Vector3::distance(my_eyes, body);
        if (distance > max_distance)
            continue;

        Vector3 eyes = c_game::player_eyes(player);
        Vector3 screen;
        if (!c_game::world_to_screen(camera, eyes, screen))
            continue;

        float dx = screen.x - center_x;
        float dy = screen.y - center_y;
        if (dx * dx + dy * dy > fov_squared)
            continue;

        if (distance < best_distance) {
            best_distance = distance;
            out_eyes = eyes;
            found = true;
        }
    }

    return found;
}

Vector3 predict_position(void* target, const Vector3& current, float now, float lead_ms)
{
    target_history& history = g_history[target];
    Vector3 velocity;

    if (history.valid) {
        float delta = now - history.time;
        if (delta > 0.001f && delta < 0.5f) {
            Vector3 raw = (current - history.position) / delta;
            velocity = history.velocity * 0.6f + raw * 0.4f;

            float speed = velocity.length();
            if (speed > 12.0f)
                velocity = velocity * (12.0f / speed);
        }
    }

    history.position = current;
    history.time = now;
    history.velocity = velocity;
    history.valid = true;

    float lead = lead_ms / 1000.0f;
    return current + velocity * lead;
}

void prune_history(float now)
{
    for (auto it = g_history.begin(); it != g_history.end();) {
        if (now - it->second.time > 5.0f)
            it = g_history.erase(it);
        else
            ++it;
    }
}

void apply_no_recoil(void* local)
{
    void* weapons = ptr_field(local, off::PM_WEAPONS);
    if (!c_mem::is_object(weapons))
        return;

    int32_t count = 0;
    if (!c_mem::read((uintptr_t)weapons + off::ARRAY_LENGTH, count) || count <= 0 || count > 64)
        return;

    for (int32_t i = 0; i < count; ++i) {
        void* weapon = nullptr;
        if (!c_mem::read((uintptr_t)weapons + off::ARRAY_DATA + (uintptr_t)i * 8, weapon))
            continue;
        if (!c_mem::is_object(weapon))
            continue;
        if (c_mem::klass_name(weapon) != "FPHitscan")
            continue;

        float zero = 0.0f;
        c_mem::write((uintptr_t)weapon + off::FPHITSCAN_NORMAL_SPREAD, &zero, sizeof(zero));
        c_mem::write((uintptr_t)weapon + off::FPHITSCAN_AIM_SPREAD, &zero, sizeof(zero));
    }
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

    float current_pitch = current.x;
    float current_yaw = current.y;

    float delta_yaw = desired_yaw - current_yaw;
    if (delta_yaw > 180.0f)
        delta_yaw -= 360.0f;
    else if (delta_yaw < -180.0f)
        delta_yaw += 360.0f;

    float smooth = aimbot_cfg.smooth < 1.0f ? 1.0f : aimbot_cfg.smooth;
    float alpha = 1.0f / smooth;

    float pitch = current_pitch + (desired_pitch - current_pitch) * alpha;
    float yaw = current_yaw + delta_yaw * alpha;

    if (pitch > 89.0f)
        pitch = 89.0f;
    else if (pitch < -89.0f)
        pitch = -89.0f;

    Vector2 updated(pitch, yaw);
    return c_mem::write((uintptr_t)mouse_look + off::ML_LOOK_ANGLES, &updated, sizeof(updated));
}

}

void c_aimbot::reset()
{
    g_history.clear();
    g_next_fire = 0.0f;
}

void c_aimbot::on_frame(void* local)
{
    if (!c_game::ready())
        return;

    if (!local || !c_game::player_alive(local))
        return;

    if (aimbot_cfg.enabled) {
        void* mouse_look = ptr_field(local, off::PM_MOUSELOOK);
        if (c_mem::is_object(mouse_look)) {
            void* camera = c_game::camera();
            Vector3 target;
            if (camera && find_aim_target(local, camera, target))
                apply_mouse_aim(mouse_look, target);
        }
    }

    if (aimbot_cfg.no_recoil)
        apply_no_recoil(local);

    if (!aimbot_cfg.aim_kill && !aimbot_cfg.aim_tools)
        return;

    float now = c_game::time_now();
    if (now + 5.0f < g_next_fire)
        g_next_fire = 0.0f;
    if (now < g_next_fire)
        return;

    Vector3 enemy_position;
    void* best = find_nearest_body(local, aimbot_cfg.aim_distance, enemy_position);
    if (!best)
        return;

    void* weapon = c_game::player_weapon_component(local);
    if (!weapon)
        return;

    int weapon_id = -1;
    if (!c_mem::read((uintptr_t)weapon + off::PLAYER_WEAPON_ID, weapon_id) || weapon_id < 0)
        return;

    uint32_t target_id = c_game::player_net_id(best);
    if (!target_id)
        return;

    Vector3 my_position = c_game::player_body(local);
    Vector3 aim_position = predict_position(best, enemy_position, now, aimbot_cfg.predict_ms);
    Vector3 direction = aim_position - my_position;
    int frame = c_game::simulation_frame();

    g_next_fire = now + 0.1f;
    prune_history(now);

    if (aimbot_cfg.aim_kill) {
        int roll = 1 + (rand() % 100);

        if (roll <= 70) {
            Vector3 point(aim_position.x, aim_position.y + 1.25f, aim_position.z);
            call_verify_shot(weapon, weapon_id, true, target_id, 2, point, direction, frame);
        } else if (roll <= 95) {
            Vector3 point(aim_position.x, aim_position.y + 0.5f, aim_position.z);
            call_verify_shot(weapon, weapon_id, true, target_id, 1, point, direction, frame);
        } else {
            Vector3 point(229229.0f, 99999.0f, 0.0f);
            Vector3 zero;
            call_verify_shot(weapon, weapon_id, false, (uint32_t)-999, 0, point, zero, frame);
        }
    }

    if (aimbot_cfg.aim_tools)
        call_verify_hit(weapon, weapon_id, true, target_id, 2, frame);
}

bool c_aimbot::aim_at(void* mouse_look, const Vector3& target)
{
    if (!c_game::ready() || !mouse_look)
        return false;

    return apply_mouse_aim(mouse_look, target);
}

void c_aimbot::draw_fov(float width, float height)
{
    if (!aimbot_cfg.enabled || !aimbot_cfg.show_fov)
        return;

    if (width <= 1.0f || height <= 1.0f) {
        ImGuiIO& io = ImGui::GetIO();
        width = io.DisplaySize.x;
        height = io.DisplaySize.y;
    }

    ImGui::GetBackgroundDrawList()->AddCircle(ImVec2(width * 0.5f, height * 0.5f),
                                              aimbot_cfg.fov, IM_COL32(255, 255, 255, 120), 64, 1.5f);
}

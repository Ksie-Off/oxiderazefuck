#include "c_aimbot.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>

#include "../../hooks/dobby.h"
#include "../../interface/rendering/imgui/imgui.h"
#include "../../sdk/game/c_game.hpp"
#include "../../sdk/math/c_vector.hpp"
#include "../../sdk/memory/c_mem.hpp"
#include "../../sdk/offsets.hpp"
#include "../farm/c_farm.hpp"

aimbot_settings aimbot_cfg;

aimbot_settings::aimbot_settings()
    : enabled(false)
    , show_fov(false)
    , no_recoil(false)
    , aim_kill(false)
    , aim_tools(false)
    , magic_bullet(false)
    , ignore_friends(false)
    , fov(600.0f)
    , smooth(1.0f)
    , aim_distance(210.0f)
    , magic_distance(100.0f)
    , predict_ms(130.0f)
{
}

namespace {

using cmd_verify_shot_t = void (*)(void*, int, bool, uint32_t, int, Vector3, Vector3, int);
using cmd_verify_hit_t = void (*)(void*, int, bool, uint32_t, int, int);
using mouselook_update_t = void (*)(void*);

cmd_verify_shot_t g_orig_verify_shot = nullptr;
cmd_verify_hit_t g_orig_verify_hit = nullptr;
mouselook_update_t g_orig_mouselook_update = nullptr;
bool g_shot_hooked = false;
bool g_magic_installed = false;
bool g_mouselook_installed = false;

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
    if (g_orig_verify_shot) {
        g_orig_verify_shot(weapon, weapon_id, hit, target_id, hitbox_id, hit_point, direction, frame);
        return;
    }

    if (g_shot_hooked)
        return;

    uintptr_t image = c_game::image_base();
    if (!image)
        return;

    reinterpret_cast<cmd_verify_shot_t>(image + off::PW_CMD_VERIFY_SHOT)(weapon, weapon_id, hit, target_id,
                                                                         hitbox_id, hit_point, direction, frame);
}

void call_verify_hit(void* weapon, int weapon_id, bool hit, uint32_t target_id, int hitbox_id, int frame)
{
    if (g_orig_verify_hit) {
        g_orig_verify_hit(weapon, weapon_id, hit, target_id, hitbox_id, frame);
        return;
    }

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

    float yaw = atan2f(direction.x, direction.z) * 57.29578f;
    float pitch = -asinf(direction.y / length) * 57.29578f;

    Vector2 current;
    if (!c_mem::read((uintptr_t)mouse_look + off::ML_CURRENT_LOOK, current))
        return false;

    float delta_yaw = yaw - current.x;
    if (delta_yaw > 180.0f)
        delta_yaw -= 360.0f;
    else if (delta_yaw < -180.0f)
        delta_yaw += 360.0f;

    float smooth = aimbot_cfg.smooth < 1.0f ? 1.0f : aimbot_cfg.smooth;
    float alpha = 1.0f / smooth;

    yaw = current.x + delta_yaw * alpha;
    pitch = current.y + (pitch - current.y) * alpha;

    if (pitch > 89.0f)
        pitch = 89.0f;
    else if (pitch < -89.0f)
        pitch = -89.0f;

    Vector2 updated(yaw, pitch);
    if (!c_mem::write((uintptr_t)mouse_look + off::ML_CURRENT_LOOK, &updated, sizeof(updated)))
        return false;

    float half_yaw = yaw * 0.00872665f;
    float half_pitch = pitch * 0.00872665f;
    float sy = sinf(half_yaw);
    float cy = cosf(half_yaw);
    float sx = sinf(half_pitch);
    float cx = cosf(half_pitch);

    void* player_root = ptr_field(mouse_look, off::ML_PLAYER_ROOT);
    void* look_root = ptr_field(mouse_look, off::ML_LOOK_ROOT);

    if (c_mem::is_object(player_root))
        c_game::transform_set_rotation(player_root, Quaternion(0.0f, sy, 0.0f, cy));

    if (c_mem::is_object(look_root))
        c_game::transform_set_rotation(look_root, Quaternion(cy * sx, sy * cx, -sy * sx, cy * cx));

    return true;
}

void hook_cmd_verify_shot(void* weapon, int weapon_id, bool hit, uint32_t target_id, int hitbox_id,
                          Vector3 hit_point, Vector3 direction, int frame_count)
{
    if (!aimbot_cfg.magic_bullet || !weapon) {
        call_verify_shot(weapon, weapon_id, hit, target_id, hitbox_id, hit_point, direction, frame_count);
        return;
    }

    void* local = c_game::cached_local();
    int weapon_index = -1;
    c_mem::read((uintptr_t)weapon + off::PLAYER_WEAPON_ID, weapon_index);

    if (!local || weapon_index < 0) {
        call_verify_shot(weapon, weapon_id, hit, target_id, hitbox_id, hit_point, direction, frame_count);
        return;
    }

    Vector3 my_position = c_game::player_body(local);
    Vector3 best_position;
    void* best = find_nearest_body(local, aimbot_cfg.magic_distance, best_position);

    uint32_t target = best ? c_game::player_net_id(best) : 0;
    if (!best || !target) {
        call_verify_shot(weapon, weapon_id, hit, target_id, hitbox_id, hit_point, direction, frame_count);
        return;
    }

    int frame = c_game::simulation_frame();
    Vector3 new_direction = best_position - my_position;

    int roll = 1 + (rand() % 100);
    if (roll <= 70) {
        Vector3 point(best_position.x, best_position.y + 1.25f, best_position.z);
        call_verify_shot(weapon, weapon_id, true, target, 2, point, new_direction, frame);
    } else if (roll <= 95) {
        Vector3 point(best_position.x, best_position.y + 0.5f, best_position.z);
        call_verify_shot(weapon, weapon_id, true, target, 1, point, new_direction, frame);
    } else {
        Vector3 point(229229.0f, 99999.0f, 0.0f);
        Vector3 zero;
        call_verify_shot(weapon, weapon_id, false, (uint32_t)-999, 0, point, zero, frame);
    }
}

void hook_mouselook_update(void* self)
{
    if (g_orig_mouselook_update)
        g_orig_mouselook_update(self);

    if (!self || !c_game::ready())
        return;

    void* local = c_game::cached_local();
    if (!local || !c_game::player_alive(local))
        return;

    if (ptr_field(local, off::PM_MOUSELOOK) != self)
        return;

    if (aimbot_cfg.enabled) {
        void* camera = c_game::camera();
        Vector3 target;
        if (camera && find_aim_target(local, camera, target) && apply_mouse_aim(self, target))
            return;
    }

    c_farm::on_mouse_update(self);
}

void ensure_magic_hook()
{
    if (g_magic_installed)
        return;

    uintptr_t image = c_game::image_base();
    if (!image)
        return;

    g_magic_installed = true;

    void* shot = (void*)(image + off::PW_CMD_VERIFY_SHOT);
    if (DobbyHook(shot, (void*)hook_cmd_verify_shot, (void**)&g_orig_verify_shot) == 0 && g_orig_verify_shot)
        g_shot_hooked = true;
}

void ensure_mouselook_hook()
{
    if (g_mouselook_installed)
        return;

    uintptr_t image = c_game::image_base();
    if (!image)
        return;

    g_mouselook_installed = true;

    DobbyHook((void*)(image + off::MOUSELOOK_UPDATE), (void*)hook_mouselook_update,
              (void**)&g_orig_mouselook_update);
}

}

void c_aimbot::install_mouse_hook()
{
    ensure_mouselook_hook();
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

    if (aimbot_cfg.magic_bullet)
        ensure_magic_hook();

    if (!local || !c_game::player_alive(local))
        return;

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

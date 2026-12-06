#include "c_movement.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>

#include "../../hooks/dobby.h"
#include "../../interface/rendering/imgui/imgui.h"
#include "../../sdk/game/c_game.hpp"
#include "../../sdk/math/c_vector.hpp"
#include "../../sdk/memory/c_mem.hpp"
#include "../../sdk/offsets.hpp"

movement_settings movement_cfg;

movement_settings::movement_settings()
    : crouch_speed_enabled(false)
    , crouch_speed(2.0f)
    , noclip(false)
    , freeze(false)
    , telekill(false)
    , telekill_distance(20.0f)
{
}

namespace {

using rpc_force_position_t = void (*)(void*, Vector3);
using was_valid_speed_t = bool (*)(void*, Vector3, int32_t, int32_t, bool);

rpc_force_position_t g_orig_rpc_force_position = nullptr;
was_valid_speed_t g_orig_was_valid_speed = nullptr;
bool g_hooks_installed = false;

std::atomic<int> g_pad_x{ 0 };
std::atomic<int> g_pad_y{ 0 };
std::atomic<int> g_pad_z{ 0 };

void* g_last_controller = nullptr;
float g_original_crouch_speed = 1.0f;

Vector3 g_freeze_position;
std::atomic<bool> g_frozen{ false };
uint64_t g_last_freeze_teleport = 0;
void* g_freeze_local = nullptr;

uint64_t now_ms()
{
    return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

void* ptr_field(const void* object, uintptr_t offset)
{
    void* value = nullptr;
    c_mem::read((uintptr_t)object + offset, value);
    return value;
}

bool bypass_active()
{
    return movement_cfg.noclip || movement_cfg.freeze || movement_cfg.telekill;
}

void hook_rpc_force_position(void* instance, Vector3 position)
{
    if (bypass_active())
        return;

    if (g_orig_rpc_force_position)
        g_orig_rpc_force_position(instance, position);
}

bool hook_was_valid_speed(void* instance, Vector3 velocity, int32_t previous_state, int32_t next_state, bool combining)
{
    if (bypass_active())
        return true;

    if (g_orig_was_valid_speed)
        return g_orig_was_valid_speed(instance, velocity, previous_state, next_state, combining);

    return true;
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

void apply_freeze(void* local)
{
    if (!local)
        return;

    if (local != g_freeze_local) {
        g_freeze_local = local;
        g_frozen.store(false);
    }

    if (movement_cfg.freeze && !g_frozen.load()) {
        g_freeze_position = c_game::player_body(local);
        g_frozen.store(true);
        g_last_freeze_teleport = now_ms();
    } else if (!movement_cfg.freeze && g_frozen.load()) {
        g_frozen.store(false);
    }

    if (!g_frozen.load())
        return;

    uint64_t time = now_ms();
    if (time - g_last_freeze_teleport < 100)
        return;

    Vector3 current = c_game::player_body(local);
    if (Vector3::distance(current, g_freeze_position) > 0.3f) {
        c_game::teleport_local(g_freeze_position);
        g_last_freeze_teleport = time;
    }
}

void apply_telekill(void* local)
{
    if (!movement_cfg.telekill || !local)
        return;

    Vector3 my_position = c_game::player_body(local);
    if (my_position.empty())
        return;

    void* best = nullptr;
    Vector3 best_position;
    float best_distance = movement_cfg.telekill_distance > 0.0f ? movement_cfg.telekill_distance : 20.0f;

    for (void* player : c_game::players()) {
        if (!c_game::player_alive(player))
            continue;

        Vector3 position = c_game::player_body(player);
        if (position.empty())
            continue;

        float distance = Vector3::distance(my_position, position);
        if (distance < best_distance) {
            best_distance = distance;
            best = player;
            best_position = position;
        }
    }

    if (!best)
        return;

    Vector3 target = best_position;
    target.z -= 0.7f;

    Vector3 delta = target - my_position;
    float distance = delta.length();
    if (distance < 0.5f)
        return;

    const float max_step = 3.5f;
    Vector3 next;
    if (distance <= max_step)
        next = target;
    else
        next = my_position + delta * (max_step / distance);

    c_game::teleport_local(next);
}

void apply_noclip(void* local, void* camera)
{
    if (!movement_cfg.noclip || !local || g_frozen.load())
        return;

    int x = g_pad_x.load(std::memory_order_relaxed);
    int y = g_pad_y.load(std::memory_order_relaxed);
    int z = g_pad_z.load(std::memory_order_relaxed);

    if (x == 0 && y == 0 && z == 0)
        return;

    if (!camera)
        return;

    void* camera_transform = c_game::component_transform(camera);
    if (!camera_transform)
        return;

    Vector3 forward = c_game::transform_forward(camera_transform);
    float horizontal = sqrtf(forward.x * forward.x + forward.z * forward.z);

    Vector3 flat(0.0f, 0.0f, 1.0f);
    if (horizontal > 0.001f) {
        flat.x = forward.x / horizontal;
        flat.z = forward.z / horizontal;
    }

    Vector3 right(flat.z, 0.0f, -flat.x);

    Vector3 move;
    move.x = forward.x * (float)y + right.x * (float)x;
    move.y = forward.y * (float)y + (float)z;
    move.z = forward.z * (float)y + right.z * (float)x;

    Vector3 position = c_game::player_body(local);
    Vector3 next = position + move * 0.05f;
    c_game::teleport_local(next);
}

}

void c_movement::install_hooks()
{
    if (g_hooks_installed)
        return;

    uintptr_t image = c_game::image_base();
    if (!image)
        return;

    g_hooks_installed = true;

    DobbyHook((void*)(image + off::PM_RPC_FORCE_POSITION), (void*)hook_rpc_force_position,
              (void**)&g_orig_rpc_force_position);

    DobbyHook((void*)(image + off::CC_WAS_VALID_SPEED), (void*)hook_was_valid_speed,
              (void**)&g_orig_was_valid_speed);
}

void c_movement::on_frame(void* local)
{
    if (!c_game::ready())
        return;

    if (bypass_active())
        install_hooks();

    if (!local) {
        g_freeze_local = nullptr;
        g_frozen.store(false);
        return;
    }

    apply_crouch_speed(local);
    apply_freeze(local);
    apply_telekill(local);

    if (movement_cfg.noclip)
        apply_noclip(local, c_game::camera());
    else
        g_pad_x.store(0, std::memory_order_relaxed);
}

void c_movement::draw_pad(float width, float height)
{
    if (!movement_cfg.noclip) {
        g_pad_x.store(0, std::memory_order_relaxed);
        g_pad_y.store(0, std::memory_order_relaxed);
        g_pad_z.store(0, std::memory_order_relaxed);
        return;
    }

    g_pad_x.store(0, std::memory_order_relaxed);
    g_pad_y.store(0, std::memory_order_relaxed);
    g_pad_z.store(0, std::memory_order_relaxed);

    ImGui::SetNextWindowPos(ImVec2(30.0f, height * 0.42f), ImGuiCond_Once);
    ImGui::SetNextWindowBgAlpha(0.35f);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_NoMove;

    if (ImGui::Begin("NoclipPad", nullptr, flags)) {
        ImGui::InvisibleButton("##noclip_space", ImVec2(70.0f, 60.0f));
        ImGui::SameLine();

        if (ImGui::Button("W", ImVec2(70.0f, 60.0f)) || ImGui::IsItemActive())
            g_pad_y.store(1, std::memory_order_relaxed);

        if (ImGui::Button("A", ImVec2(70.0f, 60.0f)) || ImGui::IsItemActive())
            g_pad_x.store(-1, std::memory_order_relaxed);

        ImGui::SameLine();
        if (ImGui::Button("S", ImVec2(70.0f, 60.0f)) || ImGui::IsItemActive())
            g_pad_y.store(-1, std::memory_order_relaxed);

        ImGui::SameLine();
        if (ImGui::Button("D", ImVec2(70.0f, 60.0f)) || ImGui::IsItemActive())
            g_pad_x.store(1, std::memory_order_relaxed);

        if (ImGui::Button("UP", ImVec2(70.0f, 60.0f)) || ImGui::IsItemActive())
            g_pad_z.store(1, std::memory_order_relaxed);

        ImGui::SameLine();
        if (ImGui::Button("DOWN", ImVec2(70.0f, 60.0f)) || ImGui::IsItemActive())
            g_pad_z.store(-1, std::memory_order_relaxed);

        ImGui::SameLine();

        bool frozen = g_frozen.load();
        ImVec4 color = frozen ? ImVec4(1.0f, 0.2f, 0.2f, 1.0f) : ImVec4(0.3f, 0.7f, 0.3f, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, color);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color);

        if (ImGui::Button(frozen ? "UNFREEZE" : "FREEZE", ImVec2(80.0f, 60.0f)))
            movement_cfg.freeze = !movement_cfg.freeze;

        ImGui::PopStyleColor(2);
    }

    ImGui::End();

    (void)width;
}

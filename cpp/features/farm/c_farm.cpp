#include "c_farm.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "../../interface/rendering/imgui/imgui.h"
#include "../../sdk/game/c_game.hpp"
#include "../../sdk/math/c_vector.hpp"
#include "../../sdk/memory/c_mem.hpp"
#include "../../sdk/offsets.hpp"
#include "../combat/c_aimbot.hpp"
#include "../visuals/c_esp.hpp"

farm_settings farm_cfg;

farm_settings::farm_settings()
    : enabled(false)
    , stone(false)
    , sulfur(false)
    , iron(false)
    , tree(false)
    , barrel(false)
    , autofarm(false)
    , ore_distance(300.0f)
{
}

namespace {

enum farm_type {
    FARM_NONE = 0,
    FARM_STONE,
    FARM_SULFUR,
    FARM_IRON,
    FARM_TREE,
    FARM_BARREL
};

struct farm_node {
    void* object;
    Vector3 position;
    int type;
};

struct farm_render_node {
    float x;
    float y;
    float distance;
    int type;
};

struct farm_render_snapshot {
    std::vector<farm_render_node> nodes;
};

std::vector<farm_node> g_nodes;
std::map<void*, int> g_hitboxes;

std::mutex g_snapshot_mutex;
std::shared_ptr<const farm_render_snapshot> g_snapshot;

Vector3 g_target_position;
bool g_has_target = false;

float g_last_scan = -100.0f;
float g_next_hit = 0.0f;

using cmd_try_launch_t = void (*)(void*, int, Vector3, Vector3, int);
using cmd_verify_hit_t = void (*)(void*, int, bool, uint32_t, int, int);

void* ptr_field(const void* object, uintptr_t offset)
{
    void* value = nullptr;
    c_mem::read((uintptr_t)object + offset, value);
    return value;
}

int classify(const std::string& name)
{
    if (name.find("sulfur") != std::string::npos)
        return FARM_SULFUR;
    if (name.find("metal") != std::string::npos || name.find("iron") != std::string::npos)
        return FARM_IRON;
    if (name.find("stone") != std::string::npos || name.find("rock") != std::string::npos)
        return FARM_STONE;
    if (name.find("tree") != std::string::npos || name.find("trunk") != std::string::npos ||
        name.find("stump") != std::string::npos)
        return FARM_TREE;
    if (name.find("barrel") != std::string::npos || name.find("loot") != std::string::npos ||
        name.find("scrap") != std::string::npos)
        return FARM_BARREL;
    return FARM_NONE;
}

bool type_enabled(int type)
{
    switch (type) {
    case FARM_STONE:
        return farm_cfg.stone;
    case FARM_SULFUR:
        return farm_cfg.sulfur;
    case FARM_IRON:
        return farm_cfg.iron;
    case FARM_TREE:
        return farm_cfg.tree;
    case FARM_BARREL:
        return farm_cfg.barrel;
    default:
        return false;
    }
}

void scan_type(const char* type_name, std::vector<farm_node>& out)
{
    std::vector<void*> objects;
    if (!c_game::find_objects(type_name, objects, false))
        return;

    for (void* object : objects) {
        if (out.size() >= 4096)
            break;

        std::string name = c_game::object_name(object);
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::tolower(c); });

        int type = classify(name);
        if (type == FARM_NONE)
            continue;

        void* transform = c_game::component_transform(object);
        if (!transform)
            continue;

        Vector3 position = c_game::transform_position(transform);
        if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
            continue;

        out.push_back({ object, position, type });
    }
}

void scan_hitboxes()
{
    std::vector<void*> objects;
    if (!c_game::find_objects("HitBox", objects, false)) {
        g_hitboxes.clear();
        return;
    }

    std::map<void*, int> fresh;
    for (void* hitbox : objects) {
        void* mineable = ptr_field(hitbox, off::HITBOX_MINEABLE);
        if (!c_mem::is_object(mineable))
            continue;

        int id = 0;
        if (!c_mem::read((uintptr_t)hitbox + off::HITBOX_ID, id))
            continue;

        fresh[mineable] = id;
    }

    g_hitboxes.swap(fresh);
}

void call_try_launch(void* weapon, int weapon_id, const Vector3& position, const Vector3& rotation, int frame)
{
    uintptr_t image = c_game::image_base();
    if (!image || !c_mem::is_object(weapon))
        return;

    reinterpret_cast<cmd_try_launch_t>(image + off::PW_CMD_TRY_LAUNCH)(weapon, weapon_id, position, rotation, frame);
}

void call_verify_hit(void* weapon, int weapon_id, bool hit, uint32_t target_id, int hitbox_id, int frame)
{
    uintptr_t image = c_game::image_base();
    if (!image || !c_mem::is_object(weapon))
        return;

    reinterpret_cast<cmd_verify_hit_t>(image + off::PW_CMD_VERIFY_HIT)(weapon, weapon_id, hit, target_id, hitbox_id, frame);
}

void scan_world(void* local)
{
    Vector3 local_position = c_game::player_body(local);
    if (local_position.empty())
        return;

    void* camera = c_game::camera();

    std::vector<farm_node> fresh;
    fresh.reserve(256);
    scan_type("MineableObject", fresh);
    scan_type("LootDestroyable", fresh);
    scan_hitboxes();

    g_nodes.swap(fresh);

    auto render = std::make_shared<farm_render_snapshot>();

    if (farm_cfg.enabled && camera) {
        render->nodes.reserve(g_nodes.size());

        for (const farm_node& node : g_nodes) {
            if (render->nodes.size() >= 2048)
                break;

            float distance = Vector3::distance(local_position, node.position);
            if (distance > 500.0f)
                continue;

            Vector3 screen;
            if (!c_game::world_to_screen(camera, node.position, screen))
                continue;

            render->nodes.push_back({ screen.x, screen.y, distance, node.type });
        }
    }

    std::lock_guard<std::mutex> lock(g_snapshot_mutex);
    g_snapshot = std::move(render);
}

void run_autofarm(void* local, float now)
{
    Vector3 my_position = c_game::player_body(local);
    if (my_position.empty()) {
        g_has_target = false;
        return;
    }

    farm_node* best = nullptr;
    float best_distance = 1000000.0f;

    for (farm_node& node : g_nodes) {
        if (!type_enabled(node.type))
            continue;

        float distance = Vector3::distance(my_position, node.position);
        if (distance < best_distance) {
            best_distance = distance;
            best = &node;
        }
    }

    if (!best) {
        g_has_target = false;
        return;
    }

    g_target_position = best->position;
    g_has_target = true;

    void* handler = ptr_field(local, off::PM_PLAYER_EVENT_HANDLER);
    if (c_mem::is_object(handler)) {
        void* movement_input = ptr_field(handler, off::PEH_MOVEMENT_INPUT);
        if (c_mem::is_object(movement_input)) {
            float forward = best_distance > 1.2f ? 1.0f : 0.0f;
            float values[4] = { 0.0f, forward, 0.0f, forward };
            c_mem::write((uintptr_t)movement_input + off::VALUE_CURRENT, values, sizeof(values));
        }

        void* run = ptr_field(handler, off::PEH_RUN);
        if (c_mem::is_object(run)) {
            bool active = best_distance > 1.2f;
            c_mem::write_value((uintptr_t)run + off::ACTIVITY_ACTIVE, active);
        }
    }

    if (best_distance > 3.0f || now < g_next_hit)
        return;

    uint32_t net_id = c_game::net_id(best->object);
    void* weapon = c_game::player_weapon_component(local);
    if (!weapon || !net_id)
        return;

    int weapon_id = -1;
    if (!c_mem::read((uintptr_t)weapon + off::PLAYER_WEAPON_ID, weapon_id) || weapon_id < 0)
        return;

    int hitbox_id = 0;
    auto hitbox = g_hitboxes.find(best->object);
    if (hitbox != g_hitboxes.end())
        hitbox_id = hitbox->second;

    g_next_hit = now + 0.6f;

    int frame = c_game::simulation_frame();
    Vector3 direction = best->position - my_position;
    float length = direction.length();
    if (length > 0.001f)
        direction = direction / length;

    call_try_launch(weapon, weapon_id, my_position, direction, frame);
    call_verify_hit(weapon, weapon_id, true, net_id, hitbox_id, frame);
}

}

void c_farm::reset()
{
    g_nodes.clear();
    g_hitboxes.clear();
    g_target_position = Vector3();
    g_has_target = false;
    g_last_scan = -100.0f;
    g_next_hit = 0.0f;

    auto snapshot = std::make_shared<farm_render_snapshot>();
    std::lock_guard<std::mutex> lock(g_snapshot_mutex);
    g_snapshot = std::move(snapshot);
}

void c_farm::on_frame(void* local)
{
    if (!c_game::ready() || !local)
        return;

    if (!farm_cfg.enabled && !farm_cfg.autofarm)
        return;

    float now = c_game::time_now();

    if (now - g_last_scan > 1.0f) {
        g_last_scan = now;
        scan_world(local);
    }

    if (!farm_cfg.autofarm) {
        g_has_target = false;
        return;
    }

    run_autofarm(local, now);
}

void c_farm::on_mouse_update(void* mouse_look)
{
    if (!farm_cfg.autofarm || aimbot_cfg.enabled || !g_has_target || !c_mem::is_object(mouse_look))
        return;

    c_aimbot::aim_at(mouse_look, g_target_position);
}

void c_farm::draw(float width, float height)
{
    (void)width;
    (void)height;

    if (!farm_cfg.enabled)
        return;

    std::shared_ptr<const farm_render_snapshot> snapshot;
    {
        std::lock_guard<std::mutex> lock(g_snapshot_mutex);
        snapshot = g_snapshot;
    }

    if (!snapshot || snapshot->nodes.empty())
        return;

    ImDrawList* list = ImGui::GetBackgroundDrawList();
    ImFont* font = c_esp::esp_font ? c_esp::esp_font : ImGui::GetFont();
    if (!list || !font)
        return;

    float max_distance = farm_cfg.ore_distance > 0.0f ? farm_cfg.ore_distance : 300.0f;

    for (const farm_render_node& node : snapshot->nodes) {
        if (!type_enabled(node.type))
            continue;
        if (node.distance > max_distance)
            continue;

        const char* label;
        ImU32 color;

        switch (node.type) {
        case FARM_STONE:
            label = "Stone";
            color = IM_COL32(160, 160, 160, 255);
            break;
        case FARM_SULFUR:
            label = "Sulfur";
            color = IM_COL32(255, 220, 60, 255);
            break;
        case FARM_IRON:
            label = "Iron";
            color = IM_COL32(170, 95, 45, 255);
            break;
        case FARM_TREE:
            label = "Tree";
            color = IM_COL32(70, 205, 90, 255);
            break;
        default:
            label = "Barrel";
            color = IM_COL32(255, 140, 40, 255);
            break;
        }

        char text[64];
        snprintf(text, sizeof(text), "%s (%.0fm)", label, node.distance);

        float text_width = font->CalcTextSizeA(12.0f, 999999.0f, 0.0f, text).x;
        float x = node.x - text_width * 0.5f;
        float y = node.y;

        list->AddText(font, 12.0f, ImVec2(x + 1.0f, y + 1.0f), IM_COL32(0, 0, 0, 200), text);
        list->AddText(font, 12.0f, ImVec2(x, y), color, text);
    }
}

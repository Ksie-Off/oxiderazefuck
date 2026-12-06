#include "c_esp.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "../../interface/rendering/imgui/imgui.h"
#include "../../sdk/game/c_game.hpp"
#include "../../sdk/math/c_vector.hpp"
#include "../../sdk/memory/c_mem.hpp"
#include "../../sdk/offsets.hpp"

esp_settings esp_cfg;
ImFont* c_esp::esp_font = nullptr;

esp_settings::esp_settings()
    : enabled(true)
    , box(true)
    , line(false)
    , name(true)
    , weapon(false)
    , distance(true)
    , health(false)
    , skeleton(false)
    , player_id(false)
    , china_hat(false)
    , count(true)
    , font_shadow(false)
    , box_type(ESP_BOX_CORNER)
    , line_from(ESP_LINE_BOTTOM)
    , hp_style(ESP_HP_BAR)
    , count_style(ESP_COUNT_TEXT)
    , box_thickness(1.5f)
    , line_thickness(1.2f)
    , max_distance(300.0f)
    , font_scale(1.0f)
{
    const float default_box[4] = { 1.0f, 0.22f, 0.22f, 1.0f };
    const float default_line[4] = { 1.0f, 1.0f, 1.0f, 0.55f };
    const float default_name[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    const float default_weapon[4] = { 0.85f, 0.85f, 0.85f, 1.0f };
    const float default_distance[4] = { 0.65f, 0.9f, 1.0f, 1.0f };
    const float default_health[4] = { 0.3f, 1.0f, 0.35f, 1.0f };
    const float default_skeleton[4] = { 1.0f, 1.0f, 1.0f, 0.9f };
    const float default_id[4] = { 0.7f, 0.7f, 1.0f, 1.0f };
    const float default_hat[4] = { 1.0f, 0.4f, 0.4f, 1.0f };
    const float default_count[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

    for (int i = 0; i < 4; ++i) {
        color_box[i] = default_box[i];
        color_line[i] = default_line[i];
        color_name[i] = default_name[i];
        color_weapon[i] = default_weapon[i];
        color_distance[i] = default_distance[i];
        color_health[i] = default_health[i];
        color_skeleton[i] = default_skeleton[i];
        color_id[i] = default_id[i];
        color_hat[i] = default_hat[i];
        color_count[i] = default_count[i];
    }
}

namespace {

struct esp_screen_point {
    float x;
    float y;
    bool valid;

    esp_screen_point() : x(0.0f), y(0.0f), valid(false) {}
};

enum {
    B_HEAD,
    B_NECK,
    B_CHEST,
    B_PELVIS,
    B_LSHOULDER,
    B_LELBOW,
    B_LHAND,
    B_RSHOULDER,
    B_RELBOW,
    B_RHAND,
    B_LHIP,
    B_LKNEE,
    B_LFOOT,
    B_RHIP,
    B_RKNEE,
    B_RFOOT,
    B_COUNT
};

struct esp_skeleton_frame {
    esp_screen_point points[B_COUNT];
};

struct esp_player_snapshot {
    float distance;
    float health;
    float max_health;
    std::string name;
    std::string weapon;
    std::string id;
    esp_screen_point head;
    esp_screen_point body;
    esp_screen_point box_min;
    esp_screen_point box_max;
    bool box_valid;
    esp_skeleton_frame skeleton;
    esp_screen_point hat_rim[12];
    esp_screen_point hat_apex;
    bool hat_valid;

    esp_player_snapshot()
        : distance(0.0f)
        , health(0.0f)
        , max_health(100.0f)
        , box_valid(false)
        , hat_valid(false)
    {
    }
};

struct esp_snapshot {
    std::vector<esp_player_snapshot> players;
    int alive = 0;
    float screen_width = 0.0f;
    float screen_height = 0.0f;
};

struct player_string_cache {
    std::string name;
    std::string weapon;
    std::string id;
    uint64_t name_time = 0;
    uint64_t weapon_time = 0;
    uint64_t last_seen = 0;
};

struct skeleton_cache_entry {
    esp_skeleton_frame frame;
    uint64_t time = 0;
};

std::mutex g_snapshot_mutex;
std::shared_ptr<const esp_snapshot> g_snapshot;
std::atomic<int> g_snapshot_count{ 0 };
std::atomic<int> g_alive_count{ 0 };

std::unordered_map<void*, player_string_cache> g_string_cache;
uint64_t g_last_prune = 0;

std::unordered_map<void*, skeleton_cache_entry> g_skeleton_cache;
int g_scan_cursor = 0;
uint64_t g_last_scan = 0;
uint64_t g_last_build = 0;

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

void publish(std::shared_ptr<const esp_snapshot> snapshot)
{
    std::lock_guard<std::mutex> lock(g_snapshot_mutex);
    g_snapshot = std::move(snapshot);
    g_snapshot_count.store((int)g_snapshot->players.size(), std::memory_order_relaxed);
    g_alive_count.store(g_snapshot->alive, std::memory_order_relaxed);
}

bool project(void* camera, const Vector3& world, esp_screen_point& out)
{
    Vector3 screen;
    bool valid = c_game::world_to_screen(camera, world, screen) && std::isfinite(screen.x) && std::isfinite(screen.y);
    out.x = screen.x;
    out.y = screen.y;
    out.valid = valid;
    return valid;
}

int side_of(const std::string& name)
{
    if (name.find("left") != std::string::npos || name.find("_l") != std::string::npos ||
        name.find(".l") != std::string::npos || name.find(" l") != std::string::npos)
        return 0;

    if (name.find("right") != std::string::npos || name.find("_r") != std::string::npos ||
        name.find(".r") != std::string::npos || name.find(" r") != std::string::npos)
        return 1;

    return -1;
}

int bone_slot(const std::string& name, const bool found[B_COUNT])
{
    static const char* bad_parts[] = {
        "hitbox", "hit box", "collider", "socket", "holder", "attach", "armor", "armour",
        "cloth", "particle", "effect", "camera", "light", "ui", "icon", "text", "label",
        "weapon", "item", "prop", "mesh", "renderer", "shadow", "lod", "corpse", "ragdoll",
        "armature"
    };

    auto has = [&name](const char* text) { return name.find(text) != std::string::npos; };

    for (const char* part : bad_parts) {
        if (has(part))
            return -1;
    }

    int side = side_of(name);

    auto sided = [&found, side](int left, int right) -> int {
        if (side == 0)
            return !found[left] ? left : (!found[right] ? right : -1);
        if (side == 1)
            return !found[right] ? right : (!found[left] ? left : -1);
        return !found[left] ? left : (!found[right] ? right : -1);
    };

    if (has("head") && !has("headtop"))
        return B_HEAD;
    if (has("neck"))
        return B_NECK;
    if (has("chest") || has("upperchest") || has("spine_03") || has("spine3") || has("spine_02") || has("spine2"))
        return B_CHEST;
    if (has("pelvis") || has("hips") || has("spine_01") || has("spine1") || has("spine"))
        return B_PELVIS;

    if (has("shoulder") || has("clavicle"))
        return sided(B_LSHOULDER, B_RSHOULDER);
    if (has("forearm") || has("lowerarm") || has("elbow"))
        return sided(B_LELBOW, B_RELBOW);
    if (has("hand")) {
        if (has("finger") || has("thumb") || has("index"))
            return -1;
        return sided(B_LHAND, B_RHAND);
    }
    if (has("arm") || has("humerus"))
        return sided(B_LSHOULDER, B_RSHOULDER);

    if (has("thigh") || has("upleg") || has("upperleg"))
        return sided(B_LHIP, B_RHIP);
    if (has("calf") || has("lowerleg") || has("shin") || has("knee"))
        return sided(B_LKNEE, B_RKNEE);
    if (has("foot") || has("ankle") || has("toe"))
        return sided(B_LFOOT, B_RFOOT);
    if (has("leg"))
        return sided(B_LKNEE, B_RKNEE);

    return -1;
}

esp_skeleton_frame build_skeleton(void* player, void* camera)
{
    esp_skeleton_frame frame;
    bool found[B_COUNT] = { false };

    void* character_model = ptr_field(player, off::PM_CHARACTER_MODEL);
    if (!c_mem::is_object(character_model))
        return frame;

    void* model = ptr_field(character_model, off::CM_MODEL);
    if (!c_mem::is_object(model))
        return frame;

    void* root = c_game::component_transform(model);
    if (!root)
        return frame;

    struct node {
        void* transform;
        int depth;
    };

    std::vector<node> pending;
    pending.push_back({ root, 0 });

    int budget = 600;

    while (!pending.empty() && budget > 0) {
        node current = pending.back();
        pending.pop_back();

        int children = c_game::transform_child_count(current.transform);
        if (children <= 0 || children > 64)
            continue;

        for (int i = 0; i < children && budget > 0; ++i) {
            --budget;

            void* child = c_game::transform_child(current.transform, i);
            if (!child)
                continue;

            std::string name = c_game::object_name(child);
            std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::tolower(c); });

            int slot = bone_slot(name, found);
            if (slot >= 0 && slot < B_COUNT && !found[slot]) {
                Vector3 world = c_game::transform_position(child);
                esp_screen_point point;
                if (project(camera, world, point)) {
                    frame.points[slot] = point;
                    found[slot] = true;
                }
            }

            if (current.depth < 12)
                pending.push_back({ child, current.depth + 1 });
        }
    }

    return frame;
}

ImU32 color_from(const float rgba[4])
{
    auto channel = [](float value) {
        value = std::max(0.0f, std::min(1.0f, value));
        return (int)(value * 255.0f);
    };
    return IM_COL32(channel(rgba[0]), channel(rgba[1]), channel(rgba[2]), channel(rgba[3]));
}

void add_text(ImDrawList* list, ImFont* font, float size, float x, float y, ImU32 color, const char* text, bool shadow)
{
    if (!text || !text[0])
        return;

    if (shadow)
        list->AddText(font, size, ImVec2(x + 1.0f, y + 1.0f), IM_COL32(0, 0, 0, 190), text);

    list->AddText(font, size, ImVec2(x, y), color, text);
}

float text_width(ImFont* font, float size, const char* text)
{
    if (!text || !text[0])
        return 0.0f;
    return font->CalcTextSizeA(size, 999999.0f, 0.0f, text).x;
}

}

void c_esp::game_tick()
{
    if (!c_game::ready())
        return;

    uint64_t time = now_ms();
    if (time - g_last_build < 25)
        return;
    g_last_build = time;

    float screen_width = 0.0f;
    float screen_height = 0.0f;
    c_game::get_screen_size(screen_width, screen_height);

    auto snapshot = std::make_shared<esp_snapshot>();
    snapshot->screen_width = screen_width;
    snapshot->screen_height = screen_height;

    void* local = c_game::local_player();
    if (!local || !c_game::player_alive(local)) {
        publish(snapshot);
        return;
    }

    if (esp_cfg.enabled && screen_width > 1.0f && screen_height > 1.0f) {
        void* camera = c_game::camera();
        Vector3 local_position = c_game::player_body(local);

        if (camera) {
            std::vector<void*> players = c_game::players();
            std::vector<void*> scan_list;
            snapshot->players.reserve(players.size());
            scan_list.reserve(players.size());

            float max_distance = esp_cfg.max_distance > 0.0f ? esp_cfg.max_distance : 300.0f;

            for (void* player : players) {
                if (!c_game::player_alive(player))
                    continue;

                if (!c_mem::is_object(ptr_field(player, off::PM_CHARACTER_MODEL)))
                    continue;

                Vector3 body_world = c_game::player_body(player);
                if (body_world.empty())
                    continue;

                float distance = local ? Vector3::distance(body_world, local_position) : 0.0f;
                if (distance > max_distance)
                    continue;

                esp_player_snapshot entry;
                entry.distance = distance;
                entry.health = c_game::player_health(player);
                entry.max_health = c_game::player_max_health(player);

                player_string_cache& cache = g_string_cache[player];
                if (cache.name_time == 0 || time - cache.name_time >= 1500) {
                    cache.name = c_game::player_name(player);
                    cache.id = c_game::player_id(player);
                    cache.name_time = time;
                }
                if (cache.weapon_time == 0 || time - cache.weapon_time >= 300) {
                    cache.weapon = c_game::player_weapon(player);
                    cache.weapon_time = time;
                }
                cache.last_seen = time;

                entry.name = cache.name;
                entry.weapon = cache.weapon;
                entry.id = cache.id;

                Vector3 eyes_world = c_game::player_eyes(player);

                project(camera, eyes_world, entry.head);
                project(camera, body_world, entry.body);

                if (!entry.head.valid && entry.body.valid)
                    project(camera, body_world + Vector3(0.0f, 1.7f, 0.0f), entry.head);

                if (!entry.body.valid && entry.head.valid)
                    project(camera, eyes_world - Vector3(0.0f, 1.7f, 0.0f), entry.body);

                if (entry.head.valid || entry.body.valid) {
                    float radius = 0.34f;
                    float bottom = body_world.y - 0.03f;
                    float top = std::max(eyes_world.y + 0.15f, body_world.y + 1.2f);
                    top = std::min(top, body_world.y + 2.6f);

                    esp_screen_point corners[8];
                    int index = 0;
                    float min_x = 999999.0f;
                    float min_y = 999999.0f;
                    float max_x = -999999.0f;
                    float max_y = -999999.0f;
                    bool corners_valid = true;

                    for (int xi = 0; xi < 2; ++xi) {
                        float x = body_world.x + (xi == 0 ? -radius : radius);
                        for (int yi = 0; yi < 2; ++yi) {
                            float y = yi == 0 ? bottom : top;
                            for (int zi = 0; zi < 2; ++zi) {
                                float z = body_world.z + (zi == 0 ? -radius : radius);
                                if (!project(camera, Vector3(x, y, z), corners[index])) {
                                    corners_valid = false;
                                } else {
                                    min_x = std::min(min_x, corners[index].x);
                                    min_y = std::min(min_y, corners[index].y);
                                    max_x = std::max(max_x, corners[index].x);
                                    max_y = std::max(max_y, corners[index].y);
                                }
                                ++index;
                            }
                        }
                    }

                    if (corners_valid && max_x > min_x && max_y > min_y) {
                        entry.box_min.x = min_x;
                        entry.box_min.y = min_y;
                        entry.box_valid = true;
                        entry.box_max.x = max_x;
                        entry.box_max.y = max_y;
                    }
                }

                if (esp_cfg.skeleton) {
                    auto cached = g_skeleton_cache.find(player);
                    if (cached != g_skeleton_cache.end() && time - cached->second.time <= 5000)
                        entry.skeleton = cached->second.frame;
                }

                if (esp_cfg.china_hat) {
                    void* inventory = ptr_field(player, off::PM_INVENTORY);
                    if (c_mem::is_object(inventory)) {
                        void* head = ptr_field(inventory, off::INVENTORY_PLAYER_HEAD);
                        if (c_mem::is_object(head)) {
                            void* head_transform = c_game::component_transform(head);
                            if (head_transform) {
                                Vector3 base = c_game::transform_position(head_transform);
                                base.y += 0.1f;

                                bool valid = project(camera, Vector3(base.x, base.y + 0.45f, base.z), entry.hat_apex);

                                for (int i = 0; i < 12; ++i) {
                                    float angle = (float)i / 12.0f * 6.2831853f;
                                    Vector3 rim(base.x + cosf(angle) * 0.325f, base.y, base.z + sinf(angle) * 0.325f);
                                    if (!project(camera, rim, entry.hat_rim[i]))
                                        valid = false;
                                }

                                entry.hat_valid = valid;
                            }
                        }
                    }
                }

                snapshot->players.push_back(std::move(entry));
                scan_list.push_back(player);
            }

            snapshot->alive = (int)snapshot->players.size();

            if (esp_cfg.skeleton && !scan_list.empty() && time - g_last_scan >= 40) {
                g_last_scan = time;
                if (g_scan_cursor >= (int)scan_list.size())
                    g_scan_cursor = 0;

                void* target = scan_list[(size_t)g_scan_cursor++];
                esp_skeleton_frame frame = build_skeleton(target, camera);
                skeleton_cache_entry& cached = g_skeleton_cache[target];
                cached.frame = frame;
                cached.time = time;
            }
        }
    }

    if (time - g_last_prune > 5000) {
        g_last_prune = time;

        for (auto it = g_string_cache.begin(); it != g_string_cache.end();) {
            if (time - it->second.last_seen > 10000)
                it = g_string_cache.erase(it);
            else
                ++it;
        }

        for (auto it = g_skeleton_cache.begin(); it != g_skeleton_cache.end();) {
            if (time - it->second.time > 10000)
                it = g_skeleton_cache.erase(it);
            else
                ++it;
        }
    }

    publish(std::move(snapshot));
}

void c_esp::draw(float width, float height)
{
    if (!esp_cfg.enabled)
        return;

    std::shared_ptr<const esp_snapshot> snapshot;
    {
        std::lock_guard<std::mutex> lock(g_snapshot_mutex);
        snapshot = g_snapshot;
    }

    if (!snapshot || snapshot->players.empty())
        return;

    if (width <= 1.0f || height <= 1.0f) {
        width = snapshot->screen_width;
        height = snapshot->screen_height;
    }

    if (width <= 1.0f || height <= 1.0f)
        return;

    ImDrawList* list = ImGui::GetBackgroundDrawList();
    ImFont* font = esp_font ? esp_font : ImGui::GetFont();
    if (!list || !font)
        return;

    const esp_settings cfg = esp_cfg;

    float scale = std::max(0.5f, std::min(2.0f, cfg.font_scale));
    float name_size = 14.0f * scale;
    float info_size = 12.0f * scale;

    static const int chains[][2] = {
        { B_HEAD, B_NECK },
        { B_NECK, B_CHEST },
        { B_CHEST, B_PELVIS },
        { B_CHEST, B_LSHOULDER },
        { B_LSHOULDER, B_LELBOW },
        { B_LELBOW, B_LHAND },
        { B_CHEST, B_RSHOULDER },
        { B_RSHOULDER, B_RELBOW },
        { B_RELBOW, B_RHAND },
        { B_PELVIS, B_LHIP },
        { B_LHIP, B_LKNEE },
        { B_LKNEE, B_LFOOT },
        { B_PELVIS, B_RHIP },
        { B_RHIP, B_RKNEE },
        { B_RKNEE, B_RFOOT },
    };

    for (const esp_player_snapshot& player : snapshot->players) {
        ImU32 box_color = color_from(cfg.color_box);

        if (cfg.box && player.box_valid) {
            ImVec2 top_left(player.box_min.x, player.box_min.y);
            ImVec2 bottom_right(player.box_max.x, player.box_max.y);

            if (cfg.box_type == ESP_BOX_ROUNDED) {
                list->AddRect(top_left, bottom_right, box_color, 3.0f, 0, cfg.box_thickness);
            } else {
                float box_width = bottom_right.x - top_left.x;
                float box_height = bottom_right.y - top_left.y;
                float length = std::min(std::max(std::min(box_width, box_height) * 0.25f, 4.0f), 16.0f);
                float thickness = cfg.box_thickness;

                list->AddLine(ImVec2(top_left.x, top_left.y), ImVec2(top_left.x + length, top_left.y), box_color, thickness);
                list->AddLine(ImVec2(top_left.x, top_left.y), ImVec2(top_left.x, top_left.y + length), box_color, thickness);
                list->AddLine(ImVec2(bottom_right.x - length, top_left.y), ImVec2(bottom_right.x, top_left.y), box_color, thickness);
                list->AddLine(ImVec2(bottom_right.x, top_left.y), ImVec2(bottom_right.x, top_left.y + length), box_color, thickness);
                list->AddLine(ImVec2(top_left.x, bottom_right.y - length), ImVec2(top_left.x, bottom_right.y), box_color, thickness);
                list->AddLine(ImVec2(top_left.x, bottom_right.y), ImVec2(top_left.x + length, bottom_right.y), box_color, thickness);
                list->AddLine(ImVec2(bottom_right.x - length, bottom_right.y), ImVec2(bottom_right.x, bottom_right.y), box_color, thickness);
                list->AddLine(ImVec2(bottom_right.x, bottom_right.y - length), ImVec2(bottom_right.x, bottom_right.y), box_color, thickness);
            }
        }

        if (cfg.line && player.box_valid) {
            ImVec2 from(width * 0.5f, height);
            ImVec2 to(width * 0.5f, player.box_max.y);

            if (cfg.line_from == ESP_LINE_TOP)
                to = ImVec2((player.box_min.x + player.box_max.x) * 0.5f, player.box_min.y);
            else if (cfg.line_from == ESP_LINE_CENTER)
                to = ImVec2((player.box_min.x + player.box_max.x) * 0.5f, (player.box_min.y + player.box_max.y) * 0.5f);
            else
                to = ImVec2((player.box_min.x + player.box_max.x) * 0.5f, player.box_max.y);

            list->AddLine(from, to, color_from(cfg.color_line), cfg.line_thickness);
        }

        float center_x = player.box_valid ? (player.box_min.x + player.box_max.x) * 0.5f : player.head.x;
        float top_y = player.box_valid ? player.box_min.y : player.head.y;
        float bottom_y = player.box_valid ? player.box_max.y : player.body.y;

        if (cfg.name && !player.name.empty()) {
            float text_size = name_size;
            float x = center_x - text_width(font, text_size, player.name.c_str()) * 0.5f;
            float y = top_y - text_size - 2.0f;
            add_text(list, font, text_size, x, y, color_from(cfg.color_name), player.name.c_str(), cfg.font_shadow);
        }

        float info_y = bottom_y + 2.0f;

        if (cfg.distance) {
            char text[32];
            if (player.distance < 10.0f)
                snprintf(text, sizeof(text), "%.1fm", player.distance);
            else
                snprintf(text, sizeof(text), "%.0fm", player.distance);

            float x = center_x - text_width(font, info_size, text) * 0.5f;
            add_text(list, font, info_size, x, info_y, color_from(cfg.color_distance), text, cfg.font_shadow);
            info_y += info_size + 1.0f;
        }

        if (cfg.weapon && !player.weapon.empty()) {
            float x = center_x - text_width(font, info_size, player.weapon.c_str()) * 0.5f;
            add_text(list, font, info_size, x, info_y, color_from(cfg.color_weapon), player.weapon.c_str(), cfg.font_shadow);
            info_y += info_size + 1.0f;
        }

        if (cfg.player_id && !player.id.empty()) {
            char text[96];
            snprintf(text, sizeof(text), "ID: %s", player.id.c_str());
            float x = center_x - text_width(font, info_size, text) * 0.5f;
            add_text(list, font, info_size, x, info_y, color_from(cfg.color_id), text, cfg.font_shadow);
            info_y += info_size + 1.0f;
        }

        if (cfg.health) {
            float fraction = player.max_health > 0.0f ? player.health / player.max_health : 0.0f;
            fraction = std::max(0.0f, std::min(1.0f, fraction));

            if (player.box_valid && (cfg.hp_style == ESP_HP_BAR || cfg.hp_style == ESP_HP_BOTH)) {
                float bar_width = 3.0f;
                float bar_x = player.box_min.x - bar_width - 3.0f;
                float box_height = player.box_max.y - player.box_min.y;

                list->AddRectFilled(ImVec2(bar_x - 1.0f, player.box_min.y - 1.0f),
                                    ImVec2(bar_x + bar_width + 1.0f, player.box_max.y + 1.0f),
                                    IM_COL32(0, 0, 0, 170));

                float fill_top = player.box_min.y + box_height * (1.0f - fraction);
                list->AddRectFilled(ImVec2(bar_x, fill_top), ImVec2(bar_x + bar_width, player.box_max.y),
                                    color_from(cfg.color_health));
            }

            if (cfg.hp_style == ESP_HP_TEXT || cfg.hp_style == ESP_HP_BOTH) {
                char text[32];
                snprintf(text, sizeof(text), "%.0f", player.health);
                float x = center_x - text_width(font, info_size, text) * 0.5f;
                add_text(list, font, info_size, x, info_y, color_from(cfg.color_health), text, cfg.font_shadow);
            }
        }

        if (cfg.skeleton) {
            for (const auto& chain : chains) {
                const esp_screen_point& a = player.skeleton.points[chain[0]];
                const esp_screen_point& b = player.skeleton.points[chain[1]];
                if (!a.valid || !b.valid)
                    continue;
                list->AddLine(ImVec2(a.x, a.y), ImVec2(b.x, b.y), color_from(cfg.color_skeleton), 1.3f);
            }
        }

        if (cfg.china_hat && player.hat_valid) {
            ImU32 hat_color = color_from(cfg.color_hat);
            ImVec2 apex(player.hat_apex.x, player.hat_apex.y);

            for (int i = 0; i < 12; ++i) {
                int next = (i + 1) % 12;
                ImVec2 from(player.hat_rim[i].x, player.hat_rim[i].y);
                ImVec2 to(player.hat_rim[next].x, player.hat_rim[next].y);

                list->AddLine(from, to, hat_color, 1.2f);
                if ((i % 3) == 0)
                    list->AddLine(from, apex, hat_color, 1.2f);
            }
        }
    }

    if (cfg.count) {
        char text[64];
        if (cfg.count_style == ESP_COUNT_NUMBER)
            snprintf(text, sizeof(text), "%d", snapshot->alive);
        else
            snprintf(text, sizeof(text), "PLAYERS: %d", snapshot->alive);

        add_text(list, font, 16.0f * scale, 12.0f, 12.0f, color_from(cfg.color_count), text, true);
    }
}

void c_esp::draw_debug(float width, float height)
{
    (void)width;
    (void)height;

    game_debug_info info = c_game::debug_info();

    ImGui::Text("hooks: %s  base: %p", info.hooks_ready ? "ready" : "waiting", (void*)info.image_base);
    ImGui::Text("local: %p  camera: %p", info.local_player, info.camera);
    ImGui::Text("players: %d  alive: %d  snapshot: %d", info.players, info.alive_players, info.snapshot_players);
    ImGui::Text("sim frame: %d", info.simulation_frame);

    if (!info.note.empty())
        ImGui::TextWrapped("note: %s", info.note.c_str());
}

void c_esp::reset()
{
    g_string_cache.clear();
    g_skeleton_cache.clear();
    g_scan_cursor = 0;
    g_last_scan = 0;
    g_last_build = 0;
    g_last_prune = 0;

    auto snapshot = std::make_shared<esp_snapshot>();
    c_game::get_screen_size(snapshot->screen_width, snapshot->screen_height);
    publish(snapshot);
}

int c_esp::snapshot_count()
{
    return g_snapshot_count.load(std::memory_order_relaxed);
}

int c_esp::alive_count()
{
    return g_alive_count.load(std::memory_order_relaxed);
}

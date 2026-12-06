#include "c_esp.hpp"

#include <algorithm>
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

esp_settings esp_cfg;
ImFont* c_esp::esp_font = nullptr;

esp_settings::esp_settings()
    : enabled(true)
    , box(true)
    , name(true)
    , distance(true)
{
}

namespace {

struct esp_player_snapshot {
    std::string name;
    float distance = 0.0f;
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
    bool box = false;
};

struct esp_snapshot {
    std::vector<esp_player_snapshot> players;
    float screen_width = 0.0f;
    float screen_height = 0.0f;
};

struct name_cache_entry {
    std::string name;
    uint64_t updated = 0;
    uint64_t seen = 0;
};

std::mutex g_snapshot_mutex;
std::shared_ptr<const esp_snapshot> g_snapshot;

std::unordered_map<void*, name_cache_entry> g_name_cache;
std::vector<void*> g_tag_players;

uint64_t g_last_build = 0;
uint64_t g_last_tag_scan = 0;
uint64_t g_last_prune = 0;

uint64_t now_ms()
{
    return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

void publish(std::shared_ptr<const esp_snapshot> snapshot)
{
    std::lock_guard<std::mutex> lock(g_snapshot_mutex);
    g_snapshot = std::move(snapshot);
}

void add_text(ImDrawList* list, ImFont* font, float size, float x, float y, const char* text)
{
    if (!text || !text[0])
        return;

    list->AddText(font, size, ImVec2(x + 1.0f, y + 1.0f), IM_COL32(0, 0, 0, 180), text);
    list->AddText(font, size, ImVec2(x, y), IM_COL32(255, 255, 255, 255), text);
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
    if (time - g_last_build < 8)
        return;
    g_last_build = time;

    if (time - g_last_tag_scan >= 250 || g_tag_players.empty()) {
        g_tag_players = c_game::players_by_tag("Player");
        g_last_tag_scan = time;
    }

    auto snapshot = std::make_shared<esp_snapshot>();
    c_game::get_screen_size(snapshot->screen_width, snapshot->screen_height);

    void* local = c_game::cached_local();
    if (!local)
        local = c_game::local_player();
    void* camera = c_game::camera();

    if (esp_cfg.enabled && local && camera && snapshot->screen_width > 1.0f && snapshot->screen_height > 1.0f) {
        Vector3 local_position = c_game::player_body(local);

        if (!local_position.empty()) {
            snapshot->players.reserve(g_tag_players.size());

            for (void* player : g_tag_players) {
                if (player == local || !c_game::player_alive(player))
                    continue;

                Vector3 body = c_game::player_body(player);
                if (body.empty())
                    continue;

                float distance = Vector3::distance(body, local_position);
                if (distance > 300.0f)
                    continue;

                Vector3 head = body + Vector3(0.0f, 1.7f, 0.0f);
                Vector3 head_screen;
                Vector3 body_screen;

                if (!c_game::world_to_screen(camera, head, head_screen))
                    continue;
                if (!c_game::world_to_screen(camera, body, body_screen))
                    continue;

                float top = std::min(head_screen.y, body_screen.y);
                float bottom = std::max(head_screen.y, body_screen.y);
                float box_height = bottom - top;
                if (box_height < 4.0f)
                    continue;

                esp_player_snapshot entry;
                entry.distance = distance;
                entry.top = top;
                entry.bottom = bottom;

                float center_x = (head_screen.x + body_screen.x) * 0.5f;
                entry.left = center_x - box_height * 0.25f;
                entry.right = center_x + box_height * 0.25f;
                entry.box = true;

                name_cache_entry& cache = g_name_cache[player];
                if (cache.updated == 0 || time - cache.updated >= 2000) {
                    cache.name = c_game::player_name(player);
                    cache.updated = time;
                }
                cache.seen = time;
                entry.name = cache.name;

                snapshot->players.push_back(std::move(entry));
            }
        }
    }

    if (time - g_last_prune > 5000) {
        g_last_prune = time;

        for (auto it = g_name_cache.begin(); it != g_name_cache.end();) {
            if (time - it->second.seen > 10000)
                it = g_name_cache.erase(it);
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
    float name_size = 14.0f;
    float info_size = 12.0f;

    for (const esp_player_snapshot& player : snapshot->players) {
        float center_x = (player.left + player.right) * 0.5f;

        if (cfg.box && player.box) {
            list->AddRect(ImVec2(player.left, player.top), ImVec2(player.right, player.bottom),
                          IM_COL32(255, 255, 255, 255), 0.0f, 0, 1.5f);
        }

        if (cfg.name && !player.name.empty()) {
            float x = center_x - text_width(font, name_size, player.name.c_str()) * 0.5f;
            add_text(list, font, name_size, x, player.top - name_size - 2.0f, player.name.c_str());
        }

        if (cfg.distance) {
            char text[32];
            if (player.distance < 10.0f)
                snprintf(text, sizeof(text), "%.1fm", player.distance);
            else
                snprintf(text, sizeof(text), "%.0fm", player.distance);

            float x = center_x - text_width(font, info_size, text) * 0.5f;
            add_text(list, font, info_size, x, player.bottom + 2.0f, text);
        }
    }
}

void c_esp::reset()
{
    g_name_cache.clear();
    g_tag_players.clear();
    g_last_build = 0;
    g_last_tag_scan = 0;
    g_last_prune = 0;

    auto snapshot = std::make_shared<esp_snapshot>();
    c_game::get_screen_size(snapshot->screen_width, snapshot->screen_height);
    publish(std::move(snapshot));
}

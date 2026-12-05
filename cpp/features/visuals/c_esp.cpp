#include "c_esp.hpp"

#include <cstdio>
#include <string>

#include "../../interface/rendering/imgui/imgui.h"
#include "../../sdk/camera/c_camera.hpp"
#include "../../sdk/players/c_player.hpp"

esp_settings esp_cfg;

void c_esp::draw()
{
    if (!esp_cfg.enabled)
        return;

    c_player* local = c_player::get_local();
    if (!local || !local->valid() || !local->is_alive())
        return;

    c_camera* camera = c_camera::get_main();
    if (!camera->valid())
        return;

    ImDrawList* draw_list = ImGui::GetBackgroundDrawList();

    for (auto& player : c_player::get_all()) {
        if (!player.valid() || player.is_local() || !player.is_alive())
            continue;

        Vector2 head_screen;
        if (!camera->world_to_screen(player.get_head_position(), head_screen))
            continue;

        float center_x = head_screen.x;
        float top_y = head_screen.y - 46.0f;

        if (esp_cfg.name) {
            std::string name = player.get_name();
            if (!name.empty()) {
                ImVec2 size = ImGui::CalcTextSize(name.c_str());
                draw_list->AddText(ImVec2(center_x - size.x * 0.5f, top_y), IM_COL32(255, 255, 255, 255), name.c_str());
            }
        }

        if (esp_cfg.health) {
            char health[32];
            snprintf(health, sizeof(health), "%.0f", player.get_health());
            ImVec2 size = ImGui::CalcTextSize(health);
            draw_list->AddText(ImVec2(center_x - size.x * 0.5f, top_y + 16.0f), IM_COL32(80, 255, 80, 255), health);
        }

        if (esp_cfg.distance) {
            char distance[32];
            snprintf(distance, sizeof(distance), "%.0fm", player.get_distance());
            ImVec2 size = ImGui::CalcTextSize(distance);
            draw_list->AddText(ImVec2(center_x - size.x * 0.5f, top_y + 32.0f), IM_COL32(200, 200, 200, 255), distance);
        }

        if (esp_cfg.skeleton) {
            for (auto& segment : player.get_skeleton()) {
                Vector2 from, to;
                if (!camera->world_to_screen(segment.first, from) || !camera->world_to_screen(segment.second, to))
                    continue;
                draw_list->AddLine(ImVec2(from.x, from.y), ImVec2(to.x, to.y), IM_COL32(255, 255, 255, 200), 1.5f);
            }
        }
    }
}

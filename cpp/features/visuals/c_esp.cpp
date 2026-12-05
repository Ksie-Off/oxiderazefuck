#include "c_esp.hpp"

#include <cstdint>
#include <cstdio>
#include <string>

#include "../../interface/rendering/imgui/imgui.h"
#include "../../sdk/base/c_base.hpp"
#include "../../sdk/camera/c_camera.hpp"
#include "../../sdk/players/c_player.hpp"

esp_settings esp_cfg;
ImFont* c_esp::esp_font = nullptr;

static bool debug_ptr_ok(const void* ptr)
{
    return ptr && (reinterpret_cast<uintptr_t>(ptr) % 8) == 0;
}

static ImVec2 calc_text(const char* text, float size)
{
    if (c_esp::esp_font)
        return c_esp::esp_font->CalcTextSizeA(size, 3.402823466e+38F, 0.0f, text);
    return ImGui::CalcTextSize(text);
}

static void add_text(ImDrawList* draw_list, ImVec2 pos, ImU32 color, const char* text, float size)
{
    if (c_esp::esp_font)
        draw_list->AddText(c_esp::esp_font, size, pos, color, text);
    else
        draw_list->AddText(pos, color, text);
}

void c_esp::draw()
{
    if (!esp_cfg.enabled)
        return;

    c_player* local = c_player::get_local();
    if (!local || !local->valid())
        return;

    c_camera* camera = c_camera::get_main();
    if (!camera->valid())
        return;

    Vector3 local_position = local->get_position();
    ImDrawList* draw_list = ImGui::GetBackgroundDrawList();

    const float name_size = 14.0f;
    const float info_size = 12.0f;

    for (auto& player : c_player::get_all()) {
        if (!player.valid() || player.is_local() || !player.is_alive())
            continue;

        Vector3 head = player.get_head_position();
        Vector3 feet = player.get_position();

        float distance = Vector3::distance(feet, local_position);
        if (distance > esp_cfg.max_distance)
            continue;

        Vector2 head_screen, feet_screen;
        if (!camera->world_to_screen(head, head_screen) || !camera->world_to_screen(feet, feet_screen))
            continue;

        float top_y = head_screen.y < feet_screen.y ? head_screen.y : feet_screen.y;
        float bottom_y = head_screen.y < feet_screen.y ? feet_screen.y : head_screen.y;
        float height = bottom_y - top_y;
        if (height < 4.0f)
            continue;

        float width = height * 0.5f;
        ImVec2 top_left(head_screen.x - width * 0.5f, top_y);
        ImVec2 bottom_right(head_screen.x + width * 0.5f, bottom_y);

        draw_list->AddRect(top_left, bottom_right, IM_COL32(255, 255, 255, 220), 0.0f, 0, 1.0f);

        float text_y = top_y - 2.0f;

        if (esp_cfg.name) {
            std::string name = player.get_name();
            if (!name.empty()) {
                ImVec2 size = calc_text(name.c_str(), name_size);
                text_y -= size.y;
                add_text(draw_list, ImVec2(head_screen.x - size.x * 0.5f, text_y), IM_COL32(255, 255, 255, 255), name.c_str(), name_size);
                text_y -= 1.0f;
            }
        }

        if (esp_cfg.weapon) {
            std::string weapon = player.get_weapon_name();
            if (!weapon.empty()) {
                ImVec2 size = calc_text(weapon.c_str(), info_size);
                text_y -= size.y;
                add_text(draw_list, ImVec2(head_screen.x - size.x * 0.5f, text_y), IM_COL32(200, 200, 200, 255), weapon.c_str(), info_size);
                text_y -= 1.0f;
            }
        }

        if (esp_cfg.health) {
            float health = player.get_health();
            float max_health = player.get_max_health();
            if (max_health <= 0.0f)
                max_health = 100.0f;

            float fraction = health / max_health;
            if (fraction < 0.0f)
                fraction = 0.0f;
            else if (fraction > 1.0f)
                fraction = 1.0f;

            const float bar_width = 3.0f;
            float bar_x = top_left.x - bar_width - 2.0f;
            draw_list->AddRectFilled(ImVec2(bar_x, top_y), ImVec2(bar_x + bar_width, bottom_y), IM_COL32(0, 0, 0, 160));

            float fill_height = height * fraction;
            ImU32 bar_color = fraction > 0.6f ? IM_COL32(80, 220, 80, 255) : (fraction > 0.3f ? IM_COL32(230, 210, 60, 255) : IM_COL32(230, 70, 70, 255));
            draw_list->AddRectFilled(ImVec2(bar_x, bottom_y - fill_height), ImVec2(bar_x + bar_width, bottom_y), bar_color);

            char health_text[32];
            snprintf(health_text, sizeof(health_text), "%.0f", health);
            ImVec2 size = calc_text(health_text, info_size);
            add_text(draw_list, ImVec2(bar_x - size.x - 2.0f, top_y), IM_COL32(80, 255, 80, 255), health_text, info_size);
        }

        if (esp_cfg.distance) {
            char distance_text[32];
            snprintf(distance_text, sizeof(distance_text), "%.0fm", distance);
            ImVec2 size = calc_text(distance_text, info_size);
            add_text(draw_list, ImVec2(head_screen.x - size.x * 0.5f, bottom_y + 2.0f), IM_COL32(200, 200, 200, 255), distance_text, info_size);
        }

        if (esp_cfg.skeleton) {
            for (auto& segment : player.get_skeleton()) {
                Vector2 from, to;
                if (!camera->world_to_screen(segment.first, from) || !camera->world_to_screen(segment.second, to))
                    continue;
                draw_list->AddLine(ImVec2(from.x, from.y), ImVec2(to.x, to.y), IM_COL32(0, 255, 0, 200), 1.5f);
            }
        }
    }
}

void c_esp::draw_debug()
{
    if (!base || !base->unity_base) {
        ImGui::Text("base: null");
        return;
    }

    ImGui::Text("base: %p", (void*)base->unity_base);

    c_player* local = c_player::get_local();
    void* local_instance = local ? local->instance : nullptr;

    ImGui::Text("local: %p alive=%d hp=%.0f", local_instance,
                local_instance ? (int)local->is_alive() : 0,
                local_instance ? local->get_health() : 0.0f);

    if (local_instance) {
        void* handler = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(local_instance) + 0x78);
        void* health_value = debug_ptr_ok(handler) ? *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(handler) + 0x88) : nullptr;
        void* camera_manager = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(local_instance) + 0x118);
        void* camera_instance = debug_ptr_ok(camera_manager) ? *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(camera_manager) + 0x18) : nullptr;

        Vector3 position = local->get_position();
        Vector3 head = local->get_head_position();

        ImGui::Text("  handler: %p healthValue: %p", handler, health_value);
        ImGui::Text("  pos: %.1f %.1f %.1f", position.x, position.y, position.z);
        ImGui::Text("  head: %.1f %.1f %.1f", head.x, head.y, head.z);
        ImGui::Text("  camMgr: %p cam: %p", camera_manager, camera_instance);
    }

    auto get_world_camera = reinterpret_cast<void*(*)()>(base->unity_base + 0x1E4F818);
    auto get_main_camera = reinterpret_cast<void*(*)()>(base->unity_base + 0x350AADC);

    void* world_camera_manager = get_world_camera();
    void* world_camera_instance = debug_ptr_ok(world_camera_manager) ? *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(world_camera_manager) + 0x18) : nullptr;
    void* main_camera_instance = get_main_camera();

    ImGui::Text("WorldCamera: %p cam: %p", world_camera_manager, world_camera_instance);
    ImGui::Text("Camera.main: %p", main_camera_instance);

    c_camera* camera = c_camera::get_main();
    ImGui::Text("active camera: %p", camera->instance);

    if (camera->valid()) {
        auto get_pixel_width = reinterpret_cast<int(*)(void*)>(base->unity_base + 0x3509C94);
        auto get_pixel_height = reinterpret_cast<int(*)(void*)>(base->unity_base + 0x3509CD4);

        Vector3 camera_position = camera->get_position();
        ImGui::Text("  camPos: %.1f %.1f %.1f pixel: %dx%d", camera_position.x, camera_position.y, camera_position.z,
                    get_pixel_width(camera->instance), get_pixel_height(camera->instance));

        auto get_transform = reinterpret_cast<void*(*)(void*)>(base->unity_base + 0x352F234);
        auto get_forward = reinterpret_cast<Vector3(*)(void*)>(base->unity_base + 0x3539B44);

        void* camera_transform = get_transform(camera->instance);
        if (debug_ptr_ok(camera_transform)) {
            Vector3 test_point = camera_position + get_forward(camera_transform) * 10.0f;
            Vector2 screen;
            bool projected = camera->world_to_screen(test_point, screen);
            ImGui::Text("  w2s(cam+10fwd): %s %.1f %.1f", projected ? "ok" : "FAIL", screen.x, screen.y);
        }
    }

    std::vector<c_player> players = c_player::get_all();
    ImGui::Text("players: %d", (int)players.size());

    int index = 0;
    for (auto& player : players) {
        if (index >= 6)
            break;

        std::string name = player.get_name();
        Vector2 screen;
        bool projected = camera->valid() && camera->world_to_screen(player.get_head_position(), screen);

        ImGui::Text("[%d] %p alive=%d hp=%.0f w2s=%s %.0f,%.0f %s",
                    index, player.instance, (int)player.is_alive(), player.get_health(),
                    projected ? "ok" : "FAIL", screen.x, screen.y, name.c_str());
        ++index;
    }
}

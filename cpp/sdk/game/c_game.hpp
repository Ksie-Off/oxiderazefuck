#ifndef C_GAME_HPP
#define C_GAME_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "../math/c_vector.hpp"

struct game_debug_info {
    bool hooks_ready = false;
    uintptr_t image_base = 0;
    void* local_player = nullptr;
    void* camera = nullptr;
    int players = 0;
    int alive_players = 0;
    int snapshot_players = 0;
    int simulation_frame = 0;
    std::string note;
};

class c_game {
public:
    static bool ready();
    static uintptr_t image_base();
    static void start();

    static void set_screen_size(float width, float height);
    static void get_screen_size(float& width, float& height);

    static void* local_player();
    static void* cached_local();
    static bool is_player(void* player);
    static std::vector<void*> players();
    static void* camera();

    static bool world_to_screen(void* camera, const Vector3& world, Vector3& screen);
    static Vector3 player_body(void* player);
    static Vector3 player_eyes(void* player);
    static std::string player_name(void* player);
    static std::string player_weapon(void* player);
    static std::string player_id(void* player);
    static bool player_alive(void* player);
    static bool player_dead(void* player);
    static bool player_is_friend(void* player);
    static float player_health(void* player);
    static float player_max_health(void* player);
    static uint32_t player_net_id(void* player);
    static uint32_t net_id(void* network_behaviour);
    static void* player_weapon_component(void* player);
    static int player_weapon_id(void* player);
    static bool teleport_local(const Vector3& position);

    static int simulation_frame();
    static float time_now();

    static void* component_transform(void* component);
    static Vector3 transform_position(void* transform);
    static void transform_set_rotation(void* transform, const Quaternion& rotation);
    static Vector3 transform_forward(void* transform);
    static int transform_child_count(void* transform);
    static void* transform_child(void* transform, int index);
    static std::string object_name(void* object);

    static void* find_type(const char* name);
    static bool find_objects(const char* name, std::vector<void*>& out, bool include_inactive = true);
    static std::vector<void*> players_by_tag(const char* tag);

    static void update_debug_note(const char* note);
    static game_debug_info debug_info();
};

#endif

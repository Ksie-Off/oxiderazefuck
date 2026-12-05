#ifndef C_PLAYER_HPP
#define C_PLAYER_HPP

#include <string>
#include <utility>
#include <vector>

#include "../math/c_vector.hpp"

class c_player {
public:
    void* instance;

    c_player();
    explicit c_player(void* instance);

    bool valid() const;
    bool is_local() const;
    bool is_alive() const;

    std::string get_name() const;
    std::string get_weapon_name() const;
    float get_health() const;
    float get_max_health() const;

    Vector3 get_position() const;
    Vector3 get_head_position() const;
    float get_distance() const;

    std::vector<std::pair<Vector3, Vector3>> get_skeleton() const;

    static c_player* get_local();
    static std::vector<c_player> get_all();
};

#endif // C_PLAYER_HPP

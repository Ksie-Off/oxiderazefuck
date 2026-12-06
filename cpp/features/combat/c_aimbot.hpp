#ifndef C_AIMBOT_HPP
#define C_AIMBOT_HPP

struct Vector3;

struct aimbot_settings {
    bool enabled;
    bool show_fov;
    bool no_recoil;
    bool aim_kill;
    bool aim_tools;
    bool magic_bullet;
    bool ignore_friends;
    float fov;
    float smooth;
    float aim_distance;
    float magic_distance;
    float predict_ms;

    aimbot_settings();
};

extern aimbot_settings aimbot_cfg;

class c_aimbot {
public:
    static void install_hooks();
    static void on_frame(void* local);
    static bool on_mouse_update(void* mouse_look);
    static bool aim_at(void* mouse_look, const Vector3& target);
    static void draw_fov(float width, float height);
};

#endif // C_AIMBOT_HPP

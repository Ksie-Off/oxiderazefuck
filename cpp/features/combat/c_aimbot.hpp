#ifndef C_AIMBOT_HPP
#define C_AIMBOT_HPP

struct aimbot_settings {
    bool enabled;
    bool show_fov;
    bool no_recoil;
    float fov;
    float smooth;

    aimbot_settings() : enabled(false), show_fov(false), no_recoil(false), fov(150.0f), smooth(5.0f) {}
};

extern aimbot_settings aimbot_cfg;

class c_aimbot {
public:
    static void initialize();
    static void update();
    static void draw_fov();
    static void on_mouse_look_update(void* mouse_look);
};

#endif // C_AIMBOT_HPP

#ifndef C_AIMBOT_HPP
#define C_AIMBOT_HPP

struct Vector3;

struct aimbot_settings {
    bool enabled;
    float fov;

    aimbot_settings();
};

extern aimbot_settings aimbot_cfg;

class c_aimbot {
public:
    static void on_frame(void* local);
    static void reset();
    static bool aim_at(void* mouse_look, const Vector3& target);
    static void draw_bind(float width, float height);
    static bool bind_hit(float x, float y, float width, float height);
    static bool bind_active();
    static void set_bind_active(bool active);
};

#endif // C_AIMBOT_HPP

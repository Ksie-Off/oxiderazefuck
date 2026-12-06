#ifndef C_AIMBOT_HPP
#define C_AIMBOT_HPP

struct Vector3;

struct aimbot_settings {
    bool enabled;
    bool show_fov;
    bool bind;
    int bind_mode;
    float fov;
    float smooth;
    bool magic_bullet;
    float magic_distance;
    float bind_offset_x;
    float bind_offset_y;

    aimbot_settings();
};

extern aimbot_settings aimbot_cfg;

class c_aimbot {
public:
    static void on_frame(void* local);
    static void reset();
    static bool aim_at(void* mouse_look, const Vector3& target);
    static void draw_bind(float width, float height);
    static void draw_fov(float width, float height);
    static bool bind_hit(float x, float y, float width, float height);
    static void bind_position(float width, float height, float& x, float& y);
    static void set_bind_position(float x, float y, float width, float height);
    static bool bind_active();
    static void set_bind_active(bool active);
    static void set_bind_down(bool down);
};

#endif // C_AIMBOT_HPP

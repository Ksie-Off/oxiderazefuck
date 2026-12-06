#ifndef C_MOVEMENT_HPP
#define C_MOVEMENT_HPP

struct movement_settings {
    bool crouch_speed_enabled;
    float crouch_speed;
    bool noclip;
    bool freeze;
    bool telekill;
    float telekill_distance;

    movement_settings();
};

extern movement_settings movement_cfg;

class c_movement {
public:
    static void install_hooks();
    static void on_frame(void* local);
    static void draw_pad(float width, float height);
};

#endif // C_MOVEMENT_HPP

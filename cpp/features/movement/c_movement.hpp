#ifndef C_MOVEMENT_HPP
#define C_MOVEMENT_HPP

struct movement_settings {
    bool crouch_speed_enabled;
    float crouch_speed;

    movement_settings();
};

extern movement_settings movement_cfg;

class c_movement {
public:
    static void on_frame(void* local);
};

#endif // C_MOVEMENT_HPP

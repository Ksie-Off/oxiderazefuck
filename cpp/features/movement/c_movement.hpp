#ifndef C_MOVEMENT_HPP
#define C_MOVEMENT_HPP

struct movement_settings {
    bool crouch_speed_enabled;
    float crouch_speed;

    movement_settings() : crouch_speed_enabled(false), crouch_speed(1.0f) {}
};

extern movement_settings movement_cfg;

class c_movement {
public:
    static void update();
};

#endif // C_MOVEMENT_HPP

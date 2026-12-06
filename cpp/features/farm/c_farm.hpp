#ifndef C_FARM_HPP
#define C_FARM_HPP

struct farm_settings {
    bool enabled;
    bool stone;
    bool sulfur;
    bool iron;
    bool tree;
    bool barrel;
    bool autofarm;
    float ore_distance;

    farm_settings();
};

extern farm_settings farm_cfg;

class c_farm {
public:
    static void on_frame(void* local);
    static void on_mouse_update(void* mouse_look);
    static void reset();
    static void draw(float width, float height);
};

#endif // C_FARM_HPP

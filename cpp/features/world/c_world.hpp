#ifndef C_WORLD_HPP
#define C_WORLD_HPP

struct world_settings {
    bool unlock_items;
    bool unbreaking_tools;

    world_settings();
};

extern world_settings world_cfg;

class c_world {
public:
    static void install_hooks();
    static void on_frame();
};

#endif // C_WORLD_HPP

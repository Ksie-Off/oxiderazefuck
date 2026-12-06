#ifndef C_MISC_HPP
#define C_MISC_HPP

struct misc_settings {
    bool unlock_fps;

    misc_settings();
};

extern misc_settings misc_cfg;

class c_misc {
public:
    static void on_tick();
};

#endif // C_MISC_HPP

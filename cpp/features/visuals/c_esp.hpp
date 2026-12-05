#ifndef C_ESP_HPP
#define C_ESP_HPP

struct esp_settings {
    bool enabled;
    bool name;
    bool health;
    bool distance;
    bool skeleton;

    esp_settings() : enabled(false), name(true), health(true), distance(true), skeleton(false) {}
};

extern esp_settings esp_cfg;

class c_esp {
public:
    static void draw();
    static void draw_debug();
};

#endif // C_ESP_HPP

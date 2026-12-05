#ifndef C_ESP_HPP
#define C_ESP_HPP

struct ImFont;

struct esp_settings {
    bool enabled;
    bool name;
    bool weapon;
    bool health;
    bool distance;
    bool skeleton;
    float max_distance;

    esp_settings() : enabled(false), name(true), weapon(true), health(true), distance(true), skeleton(false), max_distance(500.0f) {}
};

extern esp_settings esp_cfg;

class c_esp {
public:
    static ImFont* esp_font;

    static void draw();
    static void draw_debug();
};

#endif // C_ESP_HPP

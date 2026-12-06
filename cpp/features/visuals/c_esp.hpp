#ifndef C_ESP_HPP
#define C_ESP_HPP

struct ImFont;

struct esp_settings {
    bool enabled;
    bool box;
    bool name;
    bool distance;

    esp_settings();
};

extern esp_settings esp_cfg;

class c_esp {
public:
    static ImFont* esp_font;

    static void game_tick();
    static void reset();
    static void draw(float width, float height);
};

#endif // C_ESP_HPP

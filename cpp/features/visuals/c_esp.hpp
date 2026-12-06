#ifndef C_ESP_HPP
#define C_ESP_HPP

struct ImFont;

enum esp_box_type {
    ESP_BOX_CORNER = 0,
    ESP_BOX_ROUNDED = 1
};

enum esp_line_from {
    ESP_LINE_BOTTOM = 0,
    ESP_LINE_TOP = 1,
    ESP_LINE_CENTER = 2
};

enum esp_hp_style {
    ESP_HP_BAR = 0,
    ESP_HP_TEXT = 1,
    ESP_HP_BOTH = 2
};

enum esp_count_style {
    ESP_COUNT_TEXT = 0,
    ESP_COUNT_NUMBER = 1
};

struct esp_settings {
    bool enabled;
    bool box;
    bool line;
    bool name;
    bool weapon;
    bool distance;
    bool health;
    bool skeleton;
    bool player_id;
    bool china_hat;
    bool count;
    bool font_shadow;

    float color_box[4];
    float color_line[4];
    float color_name[4];
    float color_weapon[4];
    float color_distance[4];
    float color_health[4];
    float color_skeleton[4];
    float color_id[4];
    float color_hat[4];
    float color_count[4];

    int box_type;
    int line_from;
    int hp_style;
    int count_style;

    float box_thickness;
    float line_thickness;
    float max_distance;
    float font_scale;

    esp_settings();
};

extern esp_settings esp_cfg;

class c_esp {
public:
    static ImFont* esp_font;

    static void game_tick();
    static void reset();
    static void draw(float width, float height);
    static void draw_debug(float width, float height);

    static int snapshot_count();
    static int alive_count();
};

#endif // C_ESP_HPP

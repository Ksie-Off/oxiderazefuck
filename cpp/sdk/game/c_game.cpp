#include "c_game.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <map>
#include <mutex>
#include <unistd.h>

#include "../base/c_base.hpp"
#include "../memory/c_mem.hpp"
#include "../offsets.hpp"
#include "../../features/combat/c_aimbot.hpp"
#include "../../features/visuals/c_esp.hpp"

namespace {

using il2cpp_domain_get_t = void* (*)();
using il2cpp_domain_get_assemblies_t = void** (*)(void*, size_t*);
using il2cpp_assembly_get_image_t = void* (*)(void*);
using il2cpp_class_from_name_t = void* (*)(void*, const char*, const char*);
using il2cpp_class_get_field_from_name_t = void* (*)(void*, const char*);
using il2cpp_field_static_get_value_t = void (*)(void*, void*);
using il2cpp_string_new_t = void* (*)(const char*);
using il2cpp_gchandle_new_t = void* (*)(void*, bool);
using il2cpp_gchandle_free_t = void (*)(void*);

struct il2cpp_api_t {
    il2cpp_domain_get_t domain_get = nullptr;
    il2cpp_domain_get_assemblies_t domain_get_assemblies = nullptr;
    il2cpp_assembly_get_image_t assembly_get_image = nullptr;
    il2cpp_class_from_name_t class_from_name = nullptr;
    il2cpp_class_get_field_from_name_t class_get_field_from_name = nullptr;
    il2cpp_field_static_get_value_t field_static_get_value = nullptr;
    il2cpp_string_new_t string_new = nullptr;
    il2cpp_gchandle_new_t gchandle_new = nullptr;
    il2cpp_gchandle_free_t gchandle_free = nullptr;
    bool resolved = false;
};

il2cpp_api_t g_api;

void resolve_symbol(void* handle, const char* name, void** out)
{
    if (*out)
        return;

    void* symbol = dlsym(handle, name);
    if (!symbol && handle != RTLD_DEFAULT)
        symbol = dlsym(RTLD_DEFAULT, name);
    if (!symbol)
        return;

    *out = symbol;
}

void resolve_il2cpp()
{
    if (g_api.resolved)
        return;

    g_api.resolved = true;

    void* handle = RTLD_DEFAULT;
    c_framework* framework = c_framework::find("UnityFramework");
    if (framework && framework->name) {
        void* loaded = dlopen(framework->name, RTLD_NOW | RTLD_NOLOAD);
        if (loaded)
            handle = loaded;
    }

    resolve_symbol(handle, "il2cpp_domain_get", (void**)&g_api.domain_get);
    resolve_symbol(handle, "il2cpp_domain_get_assemblies", (void**)&g_api.domain_get_assemblies);
    resolve_symbol(handle, "il2cpp_assembly_get_image", (void**)&g_api.assembly_get_image);
    resolve_symbol(handle, "il2cpp_class_from_name", (void**)&g_api.class_from_name);
    resolve_symbol(handle, "il2cpp_class_get_field_from_name", (void**)&g_api.class_get_field_from_name);
    resolve_symbol(handle, "il2cpp_field_static_get_value", (void**)&g_api.field_static_get_value);
    resolve_symbol(handle, "il2cpp_string_new", (void**)&g_api.string_new);
    resolve_symbol(handle, "il2cpp_gchandle_new", (void**)&g_api.gchandle_new);
    resolve_symbol(handle, "il2cpp_gchandle_free", (void**)&g_api.gchandle_free);
}

std::atomic<uintptr_t> g_image_base{ 0 };
std::atomic<bool> g_ready{ false };
std::atomic<float> g_screen_width{ 1080.0f };
std::atomic<float> g_screen_height{ 2400.0f };

uintptr_t image()
{
    uintptr_t value = g_image_base.load(std::memory_order_acquire);
    if (value)
        return value;
    if (base)
        return base->unity_base;
    return 0;
}

template <typename T>
T fn(uintptr_t rva)
{
    return reinterpret_cast<T>(image() + rva);
}

uint64_t now_ms()
{
    return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

bool finite_vector(const Vector3& value)
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

template <typename T>
bool field(const void* object, uintptr_t offset, T& out)
{
    return object && c_mem::read((uintptr_t)object + offset, out);
}

void* ptr_field(const void* object, uintptr_t offset)
{
    void* value = nullptr;
    field(object, offset, value);
    return value;
}

std::string cleaned(std::string value)
{
    std::string stripped;
    stripped.reserve(value.size());

    for (size_t i = 0; i < value.size();) {
        if (value[i] == '<') {
            size_t end = value.find('>', i + 1);
            if (end != std::string::npos) {
                i = end + 1;
                continue;
            }
        }
        stripped.push_back(value[i]);
        ++i;
    }

    value.swap(stripped);

    size_t start = 0;
    while (start < value.size() && (value[start] == ' ' || value[start] == '\t' || value[start] == '\r' || value[start] == '\n'))
        ++start;
    size_t end = value.size();
    while (end > start && (value[end - 1] == ' ' || value[end - 1] == '\t' || value[end - 1] == '\r' || value[end - 1] == '\n'))
        --end;
    return value.substr(start, end - start);
}

std::mutex g_players_mutex;
std::vector<void*> g_players;
void* g_local_player = nullptr;
void* g_pm_klass = nullptr;

uint64_t g_last_local_sync = 0;
uint64_t g_last_player_refresh = 0;
uint64_t g_last_frame = 0;

std::mutex g_debug_mutex;
game_debug_info g_debug;
std::mutex g_note_mutex;
std::string g_note;

std::map<std::string, void*> g_type_cache;
std::map<std::string, void*> g_type_handles;
std::map<std::string, void*> g_tag_strings;
std::map<std::string, void*> g_tag_handles;
std::map<std::string, void*> g_class_cache;

void* il2cpp_class(const char* name, const char* namespaze)
{
    if (!g_api.domain_get || !g_api.domain_get_assemblies || !g_api.assembly_get_image || !g_api.class_from_name)
        return nullptr;

    std::string key = std::string(namespaze ? namespaze : "") + "::" + name;
    auto cached = g_class_cache.find(key);
    if (cached != g_class_cache.end())
        return cached->second;

    void* klass = nullptr;
    void* domain = g_api.domain_get();
    size_t count = 0;
    void** assemblies = g_api.domain_get_assemblies(domain, &count);

    for (size_t i = 0; i < count && assemblies; ++i) {
        void* assembly = assemblies[i];
        if (!assembly)
            continue;

        void* image_ptr = g_api.assembly_get_image(assembly);
        if (!image_ptr)
            continue;

        klass = g_api.class_from_name(image_ptr, namespaze, name);
        if (klass)
            break;
    }

    if (klass)
        g_class_cache[key] = klass;

    return klass;
}

void registry_clear()
{
    std::lock_guard<std::mutex> lock(g_players_mutex);
    g_players.clear();
}

void sync_local()
{
    void* current = c_game::local_player();
    if (current == g_local_player)
        return;

    g_local_player = current;
    registry_clear();
    g_last_player_refresh = 0;

    c_esp::reset();
    c_aimbot::reset();
}

void refresh_players()
{
    if (!g_local_player || !image())
        return;

    void* type = fn<void* (*)(void*)>(off::OBJECT_GET_TYPE)(g_local_player);
    if (!c_mem::is_object(type))
        return;

    void* array = fn<void* (*)(void*, bool)>(off::OBJECT_FIND_OBJECTS_INACTIVE)(type, true);
    if (!c_mem::is_object(array))
        return;

    int32_t count = 0;
    if (!field(array, off::ARRAY_LENGTH, count) || count <= 0 || count > 512)
        return;

    std::vector<void*> fresh;
    fresh.reserve((size_t)count);

    for (int32_t i = 0; i < count; ++i) {
        void* player = nullptr;
        if (!c_mem::read((uintptr_t)array + off::ARRAY_DATA + (uintptr_t)i * 8, player))
            continue;
        if (!c_game::is_player(player) || player == g_local_player)
            continue;

        bool exists = false;
        for (void* existing : fresh) {
            if (existing == player) {
                exists = true;
                break;
            }
        }
        if (!exists)
            fresh.push_back(player);
    }

    std::lock_guard<std::mutex> lock(g_players_mutex);
    g_players.swap(fresh);
}

void update_debug()
{
    static uint64_t simulation_time = 0;
    static int simulation_value = 0;

    uint64_t time = now_ms();
    if (g_local_player && time - simulation_time >= 1000) {
        simulation_time = time;
        simulation_value = c_game::simulation_frame();
    }

    game_debug_info info;
    info.hooks_ready = g_ready.load();
    info.image_base = image();
    info.local_player = g_local_player;
    info.camera = nullptr;
    info.alive_players = 0;
    info.snapshot_players = 0;
    info.simulation_frame = simulation_value;

    if (g_local_player) {
        void* manager = ptr_field(g_local_player, off::PM_CAMERA_MANAGER);
        if (c_mem::is_object(manager)) {
            void* camera_ptr = ptr_field(manager, off::CAMERA_MANAGER_CAMERA);
            if (c_mem::is_object(camera_ptr))
                info.camera = camera_ptr;
        }
    }

    {
        std::lock_guard<std::mutex> lock(g_players_mutex);
        info.players = (int)g_players.size();
    }

    {
        std::lock_guard<std::mutex> lock(g_note_mutex);
        info.note = g_note;
    }

    std::lock_guard<std::mutex> lock(g_debug_mutex);
    game_debug_info old = g_debug;
    if (info.note.empty())
        info.note = old.note;
    g_debug = info;
}

void frame_tick()
{
    uint64_t time = now_ms();

    if (!g_local_player || time - g_last_local_sync >= 500) {
        sync_local();
        g_last_local_sync = time;
    }

    if (time - g_last_player_refresh >= 1000) {
        refresh_players();
        g_last_player_refresh = time;
    }

    if (time - g_last_frame < 8)
        return;
    g_last_frame = time;

    void* local = g_local_player;

    c_aimbot::on_frame(local);
    c_esp::game_tick();
    update_debug();
}

void timer_tick(void*)
{
    if (g_ready.load(std::memory_order_acquire))
        frame_tick();
}

}

bool c_game::ready()
{
    return g_ready.load(std::memory_order_acquire);
}

uintptr_t c_game::image_base()
{
    return image();
}

void c_game::start()
{
    if (!base)
        return;

    while (!base->unity_base)
        usleep(100000);

    g_image_base.store(base->unity_base, std::memory_order_release);
    resolve_il2cpp();

    g_ready.store(true, std::memory_order_release);

    dispatch_source_t timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
    if (timer) {
        dispatch_source_set_timer(timer, dispatch_time(DISPATCH_TIME_NOW, 0), 8ull * NSEC_PER_MSEC, 1ull * NSEC_PER_MSEC);
        dispatch_source_set_event_handler_f(timer, timer_tick);
        dispatch_resume(timer);
    }

    update_debug_note("ready");
}

void c_game::set_screen_size(float width, float height)
{
    if (width > 1.0f && height > 1.0f) {
        g_screen_width.store(width, std::memory_order_relaxed);
        g_screen_height.store(height, std::memory_order_relaxed);
    }
}

void c_game::get_screen_size(float& width, float& height)
{
    width = g_screen_width.load(std::memory_order_relaxed);
    height = g_screen_height.load(std::memory_order_relaxed);
}

void* c_game::local_player()
{
    if (!image())
        return nullptr;

    void* player = fn<void* (*)()>(off::PM_GET_LOCAL)();
    if (!is_player(player))
        return nullptr;

    return player;
}

void* c_game::cached_local()
{
    return g_local_player;
}

bool c_game::is_player(void* player)
{
    if (!c_mem::is_object(player))
        return false;

    void* klass_ptr = c_mem::klass(player);
    if (!klass_ptr)
        return false;

    if (g_pm_klass)
        return klass_ptr == g_pm_klass;

    if (c_mem::klass_name_from_klass(klass_ptr) != "PlayerManager")
        return false;

    g_pm_klass = klass_ptr;
    return true;
}

std::vector<void*> c_game::players()
{
    std::lock_guard<std::mutex> lock(g_players_mutex);
    return g_players;
}

namespace {

bool is_camera(void* camera_ptr)
{
    if (!c_mem::is_object(camera_ptr))
        return false;

    return c_mem::klass_name(camera_ptr) == "Camera";
}

}

void* c_game::camera()
{
    if (!image())
        return nullptr;

    void* camera_ptr = fn<void* (*)()>(off::CAMERA_GET_MAIN)();
    if (is_camera(camera_ptr))
        return camera_ptr;

    void* local = g_local_player ? g_local_player : local_player();
    if (local) {
        void* manager = ptr_field(local, off::PM_CAMERA_MANAGER);
        if (c_mem::is_object(manager)) {
            camera_ptr = ptr_field(manager, off::CAMERA_MANAGER_CAMERA);
            if (is_camera(camera_ptr))
                return camera_ptr;
        }
    }

    void* manager = fn<void* (*)()>(off::GAME_GET_WORLD_CAMERA)();
    if (c_mem::is_object(manager)) {
        camera_ptr = ptr_field(manager, off::CAMERA_MANAGER_CAMERA);
        if (is_camera(camera_ptr))
            return camera_ptr;
    }

    return nullptr;
}

bool c_game::world_to_screen(void* camera_ptr, const Vector3& world, Vector3& screen)
{
    if (!image() || !c_mem::is_object(camera_ptr))
        return false;

    Vector3 projected = fn<Vector3 (*)(void*, Vector3)>(off::CAMERA_W2S)(camera_ptr, world);
    if (!finite_vector(projected) || projected.z <= 0.05f)
        return false;

    int pixel_width = fn<int (*)(void*)>(off::CAMERA_PIXEL_WIDTH)(camera_ptr);
    int pixel_height = fn<int (*)(void*)>(off::CAMERA_PIXEL_HEIGHT)(camera_ptr);
    if (pixel_width <= 0 || pixel_height <= 0)
        return false;

    float width = 0.0f;
    float height = 0.0f;
    get_screen_size(width, height);

    screen.x = projected.x / (float)pixel_width * width;
    screen.y = height - projected.y / (float)pixel_height * height;
    screen.z = projected.z;

    return std::isfinite(screen.x) && std::isfinite(screen.y);
}

Vector3 c_game::player_body(void* player)
{
    if (!image() || !is_player(player))
        return Vector3();

    void* transform = component_transform(player);
    if (!c_mem::is_object(transform))
        return Vector3();

    Vector3 position = transform_position(transform);
    if (!finite_vector(position))
        return Vector3();

    return position;
}

Vector3 c_game::player_eyes(void* player)
{
    Vector3 body = player_body(player);
    body.y += 1.7f;
    return body;
}

std::string c_game::player_name(void* player)
{
    if (!is_player(player))
        return "?";

    std::string name;

    void* handler = ptr_field(player, off::PM_PLAYER_EVENT_HANDLER);
    if (c_mem::is_object(handler))
        name = cleaned(c_mem::read_string(ptr_field(handler, off::PEH_DISPLAY_NAME)));

    if (name.empty())
        name = cleaned(c_mem::read_string(ptr_field(player, off::PM_DISPLAY_NAME)));

    if (name.empty()) {
        void* label = ptr_field(player, off::PM_NICKLABEL);
        if (c_mem::is_object(label)) {
            void* text = ptr_field(label, off::NICKLABEL_NICKNAME);
            if (c_mem::is_object(text))
                name = cleaned(c_mem::read_string(ptr_field(text, off::UI_TEXT_TEXT)));

            if (name.empty())
                name = cleaned(c_mem::read_string(ptr_field(label, off::NICKLABEL_LOCAL_NICK)));
        }
    }

    return name.empty() ? "?" : name;
}

std::string c_game::player_weapon(void* player)
{
    if (!is_player(player))
        return std::string();

    std::string name;

    void* handler = ptr_field(player, off::PM_PLAYER_EVENT_HANDLER);
    if (c_mem::is_object(handler)) {
        void* equipped = ptr_field(handler, off::PEH_EQUIPPED_ITEM);
        if (c_mem::is_object(equipped)) {
            void* item = ptr_field(equipped, off::VALUE_CURRENT);
            if (c_mem::is_object(item)) {
                void* data = ptr_field(item, off::ITEM_ITEM_DATA);
                if (c_mem::is_object(data)) {
                    void* phrase = ptr_field(data, off::ITEMDATA_DISPLAY_PHRASE);
                    if (c_mem::is_object(phrase))
                        name = cleaned(c_mem::read_string(ptr_field(phrase, off::PHRASE_ENGLISH)));

                    if (name.empty())
                        name = cleaned(c_mem::read_string(ptr_field(phrase, 0x10)));

                    if (name.empty())
                        name = cleaned(c_mem::read_string(ptr_field(data, off::ITEMDATA_NAME)));
                }
            }
        }
    }

    if (name.empty()) {
        int weapon_id = player_weapon_id(player);
        if (weapon_id >= 0)
            name = "Weapon " + std::to_string(weapon_id);
    }

    return name;
}

std::string c_game::player_id(void* player)
{
    if (!is_player(player))
        return std::string();

    std::string id;

    void* label = ptr_field(player, off::PM_NICKLABEL);
    if (c_mem::is_object(label)) {
        void* text = ptr_field(label, off::NICKLABEL_PLAYER_ID);
        if (c_mem::is_object(text)) {
            void* value = ptr_field(text, off::UI_TEXT_TEXT);
            if (c_mem::is_object(value))
                id = cleaned(c_mem::read_string(value, 64));
        }
    }

    if (id.empty())
        id = cleaned(c_mem::read_string(ptr_field(player, off::PM_USER_ID), 64));

    return id;
}

bool c_game::player_dead(void* player)
{
    if (!is_player(player))
        return true;

    void* death_handler = ptr_field(player, off::PM_PLAYER_DEATH_HANDLER);
    if (c_mem::is_object(death_handler)) {
        bool death = false;
        if (field(death_handler, off::PDH_DEATH, death) && death)
            return true;
    }

    return false;
}

bool c_game::player_alive(void* player)
{
    if (!is_player(player) || player_dead(player))
        return false;

    return player_health(player) > 0.0f;
}

bool c_game::player_is_friend(void* player)
{
    if (!is_player(player))
        return false;

    void* label = ptr_field(player, off::PM_NICKLABEL);
    if (!c_mem::is_object(label))
        return false;

    bool is_friend = false;
    field(label, off::NICKLABEL_IS_FRIEND, is_friend);
    return is_friend;
}

float c_game::player_health(void* player)
{
    if (!is_player(player))
        return 0.0f;

    void* handler = ptr_field(player, off::PM_PLAYER_EVENT_HANDLER);
    if (!c_mem::is_object(handler))
        return 0.0f;

    void* value = ptr_field(handler, off::PEH_HEALTH);
    if (!c_mem::is_object(value))
        return 0.0f;

    float health = 0.0f;
    if (!field(value, off::VALUE_CURRENT, health))
        return 0.0f;

    if (!std::isfinite(health) || health < 0.0f || health > 1000000.0f)
        return 0.0f;

    return health;
}

float c_game::player_max_health(void* player)
{
    if (!is_player(player))
        return 100.0f;

    void* vitals = ptr_field(player, off::PM_VITALS);
    if (c_mem::is_object(vitals)) {
        float max_health = 0.0f;
        if (field(vitals, off::VITALS_MAX_HEALTH, max_health) &&
            std::isfinite(max_health) && max_health > 1.0f && max_health <= 10000.0f)
            return max_health;
    }

    return 100.0f;
}

uint32_t c_game::player_net_id(void* player)
{
    if (!is_player(player))
        return 0;

    return net_id(player);
}

uint32_t c_game::net_id(void* network_behaviour)
{
    if (!c_mem::is_object(network_behaviour))
        return 0;

    void* identity = ptr_field(network_behaviour, off::NB_NET_IDENTITY);
    if (!c_mem::is_object(identity))
        return 0;

    uint32_t value = 0;
    field(identity, off::NI_NET_ID, value);
    return value;
}

void* c_game::player_weapon_component(void* player)
{
    if (!is_player(player))
        return nullptr;

    void* weapon = ptr_field(player, off::PM_WEAPON);
    if (!c_mem::is_object(weapon))
        return nullptr;

    return weapon;
}

int c_game::player_weapon_id(void* player)
{
    void* weapon = player_weapon_component(player);
    if (!weapon)
        return -1;

    int weapon_id = -1;
    field(weapon, off::PLAYER_WEAPON_ID, weapon_id);
    return weapon_id;
}

bool c_game::teleport_local(const Vector3& position)
{
    if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
        return false;

    if (!image())
        return false;

    void* local = g_local_player ? g_local_player : local_player();
    if (!is_player(local))
        return false;

    void* controller = ptr_field(local, off::PM_CHARACTER_CONTROLLER);
    if (!c_mem::is_object(controller))
        return false;

    fn<void (*)(void*, Vector3)>(off::CC_TELEPORT_TO)(controller, position);
    return true;
}

int c_game::simulation_frame()
{
    if (!image())
        return 0;

    void* klass = il2cpp_class("SimulationHelper", "");
    if (!klass)
        klass = il2cpp_class("SimulationHelper", nullptr);

    if (klass && g_api.class_get_field_from_name && g_api.field_static_get_value) {
        void* field_ptr = g_api.class_get_field_from_name(klass, "FrameCount");
        if (field_ptr) {
            int frame = 0;
            g_api.field_static_get_value(field_ptr, &frame);
            if (frame > 0)
                return frame;
        }
    }

    static void* simulation_instance = nullptr;
    static uint64_t simulation_time = 0;
    uint64_t time = now_ms();

    if (!c_mem::is_object(simulation_instance) || time - simulation_time > 1000) {
        simulation_time = time;
        simulation_instance = nullptr;

        std::vector<void*> objects;
        if (find_objects("SimulationHelper", objects, false)) {
            for (void* object : objects) {
                if (c_mem::is_object(object)) {
                    simulation_instance = object;
                    break;
                }
            }
        }
    }

    if (simulation_instance) {
        int frame = 0;
        if (field(simulation_instance, off::SIMULATION_FRAME_COUNT, frame) && frame > 0)
            return frame;
    }

    return fn<int (*)()>(off::TIME_GET_FRAME_COUNT)();
}

float c_game::time_now()
{
    if (!image())
        return 0.0f;

    return fn<float (*)()>(off::TIME_GET_TIME)();
}

void* c_game::component_transform(void* component)
{
    if (!image() || !c_mem::is_object(component))
        return nullptr;

    void* transform = fn<void* (*)(void*)>(off::COMPONENT_GET_TRANSFORM)(component);
    return c_mem::is_object(transform) ? transform : nullptr;
}

Vector3 c_game::transform_position(void* transform)
{
    if (!image() || !c_mem::is_object(transform))
        return Vector3();

    return fn<Vector3 (*)(void*)>(off::TRANSFORM_GET_POSITION)(transform);
}

void c_game::transform_set_rotation(void* transform, const Quaternion& rotation)
{
    if (!image() || !c_mem::is_object(transform))
        return;

    fn<void (*)(void*, Quaternion)>(off::TRANSFORM_SET_ROTATION)(transform, rotation);
}

Vector3 c_game::transform_forward(void* transform)
{
    if (!image() || !c_mem::is_object(transform))
        return Vector3(0.0f, 0.0f, 1.0f);

    return fn<Vector3 (*)(void*)>(off::TRANSFORM_GET_FORWARD)(transform);
}

int c_game::transform_child_count(void* transform)
{
    if (!image() || !c_mem::is_object(transform))
        return 0;

    return fn<int (*)(void*)>(off::TRANSFORM_GET_CHILD_COUNT)(transform);
}

void* c_game::transform_child(void* transform, int index)
{
    if (!image() || !c_mem::is_object(transform) || index < 0)
        return nullptr;

    void* child = fn<void* (*)(void*, int)>(off::TRANSFORM_GET_CHILD)(transform, index);
    return c_mem::is_object(child) ? child : nullptr;
}

std::string c_game::object_name(void* object)
{
    if (!image() || !c_mem::is_object(object))
        return std::string();

    void* name = fn<void* (*)(void*)>(off::OBJECT_GET_NAME)(object);
    return c_mem::read_string(name, 256);
}

void* c_game::find_type(const char* name)
{
    if (!name || !image())
        return nullptr;

    auto cached = g_type_cache.find(name);
    if (cached != g_type_cache.end())
        return cached->second;

    if (!g_api.string_new)
        return nullptr;

    char buffer[256];
    snprintf(buffer, sizeof(buffer), "%s, Assembly-CSharp", name);

    void* type = nullptr;
    void* string = g_api.string_new(buffer);
    if (string)
        type = fn<void* (*)(void*)>(off::TYPE_GET_TYPE)(string);

    if (!type && strncmp(name, "Oxide.", 6) != 0) {
        snprintf(buffer, sizeof(buffer), "Oxide.%s, Assembly-CSharp", name);
        string = g_api.string_new(buffer);
        if (string)
            type = fn<void* (*)(void*)>(off::TYPE_GET_TYPE)(string);
    }

    if (type)
        g_type_cache[name] = type;

    if (type && g_api.gchandle_new && g_type_handles.find(name) == g_type_handles.end()) {
        void* handle = g_api.gchandle_new(type, false);
        if (handle)
            g_type_handles[name] = handle;
    }

    return type;
}

std::vector<void*> c_game::players_by_tag(const char* tag)
{
    std::vector<void*> out;
    if (!image() || !tag || !g_api.string_new)
        return out;

    void* type = find_type("PlayerManager");
    void* local = local_player();
    void* tag_string = nullptr;
    std::string tag_key = tag ? tag : "";

    if (g_api.gchandle_new) {
        auto cached = g_tag_strings.find(tag_key);
        if (cached != g_tag_strings.end()) {
            tag_string = cached->second;
        } else {
            tag_string = g_api.string_new(tag);
            if (tag_string) {
                void* handle = g_api.gchandle_new(tag_string, false);
                if (handle) {
                    g_tag_strings[tag_key] = tag_string;
                    g_tag_handles[tag_key] = handle;
                }
            }
        }
    } else {
        tag_string = g_api.string_new(tag);
    }

    void* array = nullptr;
    if (tag_string)
        array = fn<void* (*)(void*)>(off::GAMEOBJECT_FIND_BY_TAG)(tag_string);

    void* array_handle = nullptr;
    if (c_mem::is_object(array) && g_api.gchandle_new)
        array_handle = g_api.gchandle_new(array, false);

    if (c_mem::is_object(array) && c_mem::is_object(type)) {
        int32_t count = 0;
        if (field(array, off::ARRAY_LENGTH, count) && count > 0) {
            if (count > 1024)
                count = 1024;

            for (int32_t i = 0; i < count; ++i) {
                void* game_object = nullptr;
                if (!c_mem::read((uintptr_t)array + off::ARRAY_DATA + (uintptr_t)i * 8, game_object))
                    continue;
                if (!c_mem::is_object(game_object))
                    continue;

                void* player = fn<void* (*)(void*, void*)>(off::GAMEOBJECT_GET_COMPONENT)(game_object, type);
                if (!is_player(player))
                    player = fn<void* (*)(void*, void*, bool)>(off::GAMEOBJECT_GET_COMPONENT_IN_CHILDREN)(game_object, type, true);
                if (!is_player(player))
                    player = fn<void* (*)(void*, void*, bool)>(off::GAMEOBJECT_GET_COMPONENT_IN_PARENT)(game_object, type, true);
                if (!is_player(player) || player == local)
                    continue;

                bool exists = false;
                for (void* existing : out) {
                    if (existing == player) {
                        exists = true;
                        break;
                    }
                }
                if (!exists)
                    out.push_back(player);
            }
        }
    }

    if (array_handle && g_api.gchandle_free)
        g_api.gchandle_free(array_handle);

    if (out.empty()) {
        std::vector<void*> all;
        if (find_objects("PlayerManager", all, true)) {
            for (void* player : all) {
                if (!is_player(player) || player == local)
                    continue;
                out.push_back(player);
            }
        }
    }

    return out;
}

bool c_game::find_objects(const char* name, std::vector<void*>& out, bool include_inactive)
{
    out.clear();
    if (!image())
        return false;

    void* type = find_type(name);
    if (!c_mem::is_object(type))
        return false;

    void* array = nullptr;
    if (include_inactive)
        array = fn<void* (*)(void*, bool)>(off::OBJECT_FIND_OBJECTS_INACTIVE)(type, true);
    else
        array = fn<void* (*)(void*)>(off::OBJECT_FIND_OBJECTS)(type);

    if (!c_mem::is_object(array))
        return false;

    int32_t count = 0;
    if (!field(array, off::ARRAY_LENGTH, count) || count <= 0)
        return false;

    if (count > 16384)
        count = 16384;

    out.reserve((size_t)count);
    for (int32_t i = 0; i < count; ++i) {
        void* item = nullptr;
        if (!c_mem::read((uintptr_t)array + off::ARRAY_DATA + (uintptr_t)i * 8, item))
            continue;
        if (c_mem::is_object(item))
            out.push_back(item);
    }

    return !out.empty();
}

void c_game::update_debug_note(const char* note)
{
    std::lock_guard<std::mutex> lock(g_note_mutex);
    g_note = note ? note : "";
}

game_debug_info c_game::debug_info()
{
    std::lock_guard<std::mutex> lock(g_debug_mutex);
    return g_debug;
}

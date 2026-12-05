#include "c_player.hpp"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <unordered_map>

#include "../base/c_base.hpp"

template <typename T>
static T game_fn(uintptr_t rva)
{
    return reinterpret_cast<T>(base->unity_base + rva);
}

static bool valid_ptr(const void* ptr)
{
    return ptr && (reinterpret_cast<uintptr_t>(ptr) % 8) == 0;
}

static std::string il2cpp_string_to_utf8(void* str)
{
    std::string result;
    if (!valid_ptr(str))
        return result;

    int32_t length = *reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(str) + 0x10);
    if (length <= 0 || length > 4096)
        return result;

    const uint16_t* chars = reinterpret_cast<const uint16_t*>(reinterpret_cast<uintptr_t>(str) + 0x14);
    result.reserve(length);

    for (int32_t i = 0; i < length; ++i) {
        uint32_t c = chars[i];

        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < length) {
            uint32_t low = chars[i + 1];
            if (low >= 0xDC00 && low <= 0xDFFF) {
                c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                ++i;
            }
        }

        if (c < 0x80) {
            result.push_back((char)c);
        } else if (c < 0x800) {
            result.push_back((char)(0xC0 | (c >> 6)));
            result.push_back((char)(0x80 | (c & 0x3F)));
        } else if (c < 0x10000) {
            result.push_back((char)(0xE0 | (c >> 12)));
            result.push_back((char)(0x80 | ((c >> 6) & 0x3F)));
            result.push_back((char)(0x80 | (c & 0x3F)));
        } else {
            result.push_back((char)(0xF0 | (c >> 18)));
            result.push_back((char)(0x80 | ((c >> 12) & 0x3F)));
            result.push_back((char)(0x80 | ((c >> 6) & 0x3F)));
            result.push_back((char)(0x80 | (c & 0x3F)));
        }
    }

    return result;
}

static Vector3 transform_get_position(void* transform)
{
    if (!valid_ptr(transform))
        return Vector3();
    return game_fn<Vector3(*)(void*)>(0x3539614)(transform);
}

static void* component_get_transform(void* component)
{
    if (!valid_ptr(component))
        return nullptr;
    return game_fn<void*(*)(void*)>(0x352F234)(component);
}

static std::string object_get_name(void* object)
{
    if (!valid_ptr(object))
        return std::string();
    return il2cpp_string_to_utf8(game_fn<void*(*)(void*)>(0x35338C0)(object));
}

static bool is_bone_name(const std::string& name)
{
    static const char* keywords[] = {
        "head", "neck", "spine", "chest", "pelvis", "hip", "shoulder",
        "upperarm", "lowerarm", "forearm", "hand", "thigh", "calf",
        "knee", "foot", "toe", "leg"
    };

    std::string lower = name;
    for (char& c : lower) {
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
    }

    for (const char* keyword : keywords) {
        if (lower.find(keyword) != std::string::npos)
            return true;
    }

    return false;
}

static void collect_bones(void* transform, void* matched_parent, std::vector<std::pair<void*, void*>>& segments, int depth)
{
    if (!valid_ptr(transform) || depth > 16)
        return;

    int child_count = game_fn<int(*)(void*)>(0x353B120)(transform);
    if (child_count <= 0 || child_count > 256)
        return;

    for (int i = 0; i < child_count; ++i) {
        void* child = game_fn<void*(*)(void*, int)>(0x353B5A8)(transform, i);
        if (!valid_ptr(child))
            continue;

        void* next_parent = matched_parent;
        if (is_bone_name(object_get_name(child))) {
            if (matched_parent)
                segments.push_back({ matched_parent, child });
            next_parent = child;
        }

        collect_bones(child, next_parent, segments, depth + 1);
    }
}

static std::vector<std::pair<void*, void*>>& get_cached_bones(void* model)
{
    static std::vector<std::pair<void*, void*>> empty;
    static std::unordered_map<void*, std::vector<std::pair<void*, void*>>> cache;

    auto it = cache.find(model);
    if (it != cache.end())
        return it->second;

    int model_children = game_fn<int(*)(void*)>(0x353B120)(model);
    if (model_children <= 0)
        return empty;

    std::vector<std::pair<void*, void*>> segments;
    collect_bones(model, nullptr, segments, 0);

    return cache.emplace(model, std::move(segments)).first->second;
}

c_player::c_player() : instance(nullptr) {}

c_player::c_player(void* instance) : instance(instance) {}

bool c_player::valid() const
{
    return instance != nullptr;
}

bool c_player::is_local() const
{
    c_player* local = get_local();
    return local && local->instance == instance;
}

bool c_player::is_alive() const
{
    if (!valid_ptr(instance))
        return false;

    void* handler = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(instance) + 0x78);
    if (!valid_ptr(handler))
        return false;

    void* health_value = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(handler) + 0x88);
    if (!valid_ptr(health_value))
        return false;

    return *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(health_value) + 0x20) > 0.0f;
}

std::string c_player::get_name() const
{
    if (!valid_ptr(instance) || !base || !base->unity_base)
        return std::string();

    std::string name = il2cpp_string_to_utf8(game_fn<void*(*)(void*)>(0x1E62790)(instance));
    if (name.empty())
        name = il2cpp_string_to_utf8(game_fn<void*(*)(void*)>(0x1E628A0)(instance));

    return name;
}

float c_player::get_health() const
{
    if (!valid_ptr(instance))
        return 0.0f;

    void* handler = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(instance) + 0x78);
    if (!valid_ptr(handler))
        return 0.0f;

    void* health_value = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(handler) + 0x88);
    if (!valid_ptr(health_value))
        return 0.0f;

    return *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(health_value) + 0x20);
}

float c_player::get_max_health() const
{
    if (!valid_ptr(instance))
        return 0.0f;

    void* vitals = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(instance) + 0xB0);
    if (!valid_ptr(vitals))
        return 0.0f;

    return *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(vitals) + 0x80);
}

Vector3 c_player::get_position() const
{
    if (!valid_ptr(instance) || !base || !base->unity_base)
        return Vector3();

    return transform_get_position(component_get_transform(instance));
}

Vector3 c_player::get_head_position() const
{
    if (!valid_ptr(instance) || !base || !base->unity_base)
        return Vector3();

    void* controller = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(instance) + 0x60);
    if (valid_ptr(controller)) {
        void* head = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(controller) + 0x68);
        Vector3 position = transform_get_position(head);
        if (!position.empty())
            return position;
    }

    void* inventory = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(instance) + 0x98);
    if (valid_ptr(inventory)) {
        void* head = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(inventory) + 0x98);
        Vector3 position = transform_get_position(head);
        if (!position.empty())
            return position;
    }

    Vector3 position = get_position();
    position.y += 1.7f;
    return position;
}

float c_player::get_distance() const
{
    c_player* local = get_local();
    if (!local || !local->valid() || local->instance == instance)
        return 0.0f;

    return Vector3::distance(get_position(), local->get_position());
}

std::vector<std::pair<Vector3, Vector3>> c_player::get_skeleton() const
{
    std::vector<std::pair<Vector3, Vector3>> result;

    if (!valid_ptr(instance) || !base || !base->unity_base)
        return result;

    void* character_model = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(instance) + 0x110);
    void* model = valid_ptr(character_model) ? *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(character_model) + 0x18) : nullptr;

    if (valid_ptr(model)) {
        for (auto& segment : get_cached_bones(model)) {
            Vector3 from = transform_get_position(segment.first);
            Vector3 to = transform_get_position(segment.second);
            if (!from.empty() && !to.empty())
                result.push_back({ from, to });
        }
    }

    if (!result.empty())
        return result;

    void* vitals = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(instance) + 0xB0);
    void* hitboxes = valid_ptr(vitals) ? *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(vitals) + 0x90) : nullptr;
    if (!valid_ptr(hitboxes))
        return result;

    int count = *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(hitboxes) + 0x18);
    if (count <= 0 || count > 64)
        return result;

    void** data = reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(hitboxes) + 0x20);
    if (!valid_ptr(data))
        return result;
    Vector3 head, chest, leg, foot;
    bool has_head = false, has_chest = false, has_leg = false, has_foot = false;

    for (int i = 0; i < count; ++i) {
        void* hitbox = data[i];
        if (!valid_ptr(hitbox))
            continue;

        int area = *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(hitbox) + 0x40);
        Vector3 position = transform_get_position(component_get_transform(hitbox));
        if (position.empty())
            continue;

        switch (area) {
            case 0: head = position; has_head = true; break;
            case 1: chest = position; has_chest = true; break;
            case 2: leg = position; has_leg = true; break;
            case 3: foot = position; has_foot = true; break;
            default: break;
        }
    }

    if (!has_head)
        head = get_head_position();

    if (has_chest && has_head)
        result.push_back({ chest, head });
    if (has_chest && has_leg)
        result.push_back({ chest, leg });
    if (has_leg && has_foot)
        result.push_back({ leg, foot });

    return result;
}

c_player* c_player::get_local()
{
    static c_player local;

    if (!base || !base->unity_base) {
        local.instance = nullptr;
        return &local;
    }

    local.instance = game_fn<void*(*)()>(0x1E4F508)();
    if (!valid_ptr(local.instance))
        local.instance = nullptr;
    return &local;
}

std::vector<c_player> c_player::get_all()
{
    static std::vector<c_player> cached_players;
    static std::chrono::steady_clock::time_point cached_at;
    static void* cached_klass = nullptr;

    std::vector<c_player> players;

    if (!base || !base->unity_base)
        return players;

    c_player* local = get_local();
    if (!local || !local->valid())
        return players;

    void* local_klass = *reinterpret_cast<void**>(local->instance);
    if (!valid_ptr(local_klass))
        return players;

    auto now = std::chrono::steady_clock::now();
    if (cached_klass == local_klass && !cached_players.empty() &&
        now - cached_at < std::chrono::milliseconds(50))
        return cached_players;

    void* type = game_fn<void*(*)(void*)>(0x2D93AF8)(local->instance);
    if (valid_ptr(type)) {
        void* array = game_fn<void*(*)(void*)>(0x353440C)(type);
        if (valid_ptr(array)) {
            uintptr_t count = *reinterpret_cast<uintptr_t*>(reinterpret_cast<uintptr_t>(array) + 0x18);
            if (count > 0 && count <= 512) {
                void** items = reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(array) + 0x20);
                for (uintptr_t i = 0; i < count; ++i) {
                    void* player = items[i];
                    if (!valid_ptr(player))
                        continue;
                    if (*reinterpret_cast<void**>(player) == local_klass)
                        players.emplace_back(player);
                }
            }
        }
    }

    if (players.empty()) {
        void* enumerable = game_fn<void*(*)()>(0x1E6503C)();
        if (valid_ptr(enumerable)) {
            void* enumerator = game_fn<void*(*)(void*)>(0x1E6BBD0)(enumerable);
            if (!valid_ptr(enumerator))
                enumerator = enumerable;

            int guard = 0;
            while (game_fn<bool(*)(void*)>(0x1E6B860)(enumerator) && guard++ < 512) {
                void* player = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(enumerator) + 0x18);
                if (valid_ptr(player))
                    players.emplace_back(player);
            }
        }
    }

    cached_klass = local_klass;
    cached_players = players;
    cached_at = now;

    return players;
}

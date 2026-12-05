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

struct player_bones {
    void* model = nullptr;
    void* hips = nullptr;
    void* spine = nullptr;
    void* spine1 = nullptr;
    void* spine2 = nullptr;
    void* neck = nullptr;
    void* head = nullptr;
    void* shoulder_l = nullptr;
    void* arm_l = nullptr;
    void* forearm_l = nullptr;
    void* hand_l = nullptr;
    void* shoulder_r = nullptr;
    void* arm_r = nullptr;
    void* forearm_r = nullptr;
    void* hand_r = nullptr;
    void* upleg_l = nullptr;
    void* leg_l = nullptr;
    void* foot_l = nullptr;
    void* toe_l = nullptr;
    void* upleg_r = nullptr;
    void* leg_r = nullptr;
    void* foot_r = nullptr;
    void* toe_r = nullptr;
};

static void scan_bones(void* transform, player_bones& bones, int depth, int& budget)
{
    if (!valid_ptr(transform) || depth > 40 || budget <= 0)
        return;

    --budget;

    std::string name = object_get_name(transform);

    if (name == "Hips")
        bones.hips = transform;
    else if (name == "Spine")
        bones.spine = transform;
    else if (name == "Spine1")
        bones.spine1 = transform;
    else if (name == "Spine2")
        bones.spine2 = transform;
    else if (name == "Neck")
        bones.neck = transform;
    else if (name == "Head")
        bones.head = transform;
    else if (name == "Shoulder.L")
        bones.shoulder_l = transform;
    else if (name == "Arm.L")
        bones.arm_l = transform;
    else if (name == "ForeArm.L")
        bones.forearm_l = transform;
    else if (name == "Hand.L")
        bones.hand_l = transform;
    else if (name == "Shoulder.R")
        bones.shoulder_r = transform;
    else if (name == "Arm.R")
        bones.arm_r = transform;
    else if (name == "ForeArm.R")
        bones.forearm_r = transform;
    else if (name == "Hand.R")
        bones.hand_r = transform;
    else if (name == "UpLeg.L")
        bones.upleg_l = transform;
    else if (name == "Leg.L")
        bones.leg_l = transform;
    else if (name == "Foot.L")
        bones.foot_l = transform;
    else if (name == "ToeBase.L")
        bones.toe_l = transform;
    else if (name == "UpLeg.R")
        bones.upleg_r = transform;
    else if (name == "Leg.R")
        bones.leg_r = transform;
    else if (name == "Foot.R")
        bones.foot_r = transform;
    else if (name == "ToeBase.R")
        bones.toe_r = transform;

    int child_count = game_fn<int(*)(void*)>(0x353B120)(transform);
    if (child_count <= 0 || child_count > 200)
        return;

    for (int i = 0; i < child_count; ++i) {
        void* child = game_fn<void*(*)(void*, int)>(0x353B5A8)(transform, i);
        if (valid_ptr(child))
            scan_bones(child, bones, depth + 1, budget);
    }
}

static const player_bones* get_bones(void* player_instance)
{
    static std::unordered_map<void*, player_bones> cache;

    void* character_model = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(player_instance) + 0x110);
    void* model = valid_ptr(character_model) ? *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(character_model) + 0x18) : nullptr;

    auto it = cache.find(player_instance);
    if (it != cache.end() && it->second.model == model)
        return &it->second;

    player_bones bones;
    bones.model = model;

    if (valid_ptr(model)) {
        int budget = 800;
        scan_bones(model, bones, 0, budget);
    }

    return &(cache[player_instance] = bones);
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
    if (!valid_ptr(instance))
        return std::string();

    void* handler = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(instance) + 0x78);
    if (valid_ptr(handler)) {
        std::string name = il2cpp_string_to_utf8(*reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(handler) + 0x80));
        if (!name.empty())
            return name;
    }

    std::string name = il2cpp_string_to_utf8(*reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(instance) + 0x170));
    if (!name.empty())
        return name;

    void* nicklabel = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(instance) + 0x120);
    if (valid_ptr(nicklabel)) {
        name = il2cpp_string_to_utf8(*reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(nicklabel) + 0xA0));
        if (!name.empty())
            return name;

        void* text = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(nicklabel) + 0x30);
        if (valid_ptr(text))
            name = il2cpp_string_to_utf8(*reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(text) + 0xD8));
    }

    return name;
}

std::string c_player::get_weapon_name() const
{
    if (!valid_ptr(instance))
        return std::string();

    void* handler = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(instance) + 0x78);
    if (!valid_ptr(handler))
        return std::string();

    void* equipped = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(handler) + 0x158);
    if (!valid_ptr(equipped))
        return std::string();

    void* item = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(equipped) + 0x20);
    if (!valid_ptr(item))
        return std::string();

    void* data = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(item) + 0x28);
    if (!valid_ptr(data))
        return std::string();

    void* phrase = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(data) + 0x20);
    if (valid_ptr(phrase)) {
        std::string name = il2cpp_string_to_utf8(*reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(phrase) + 0x18));
        if (!name.empty())
            return name;

        name = il2cpp_string_to_utf8(*reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(phrase) + 0x10));
        if (!name.empty())
            return name;
    }

    return il2cpp_string_to_utf8(*reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(data) + 0x10));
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

    const player_bones* bones = get_bones(instance);
    if (bones && valid_ptr(bones->head)) {
        Vector3 position = transform_get_position(bones->head);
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

    const player_bones* bones = get_bones(instance);
    if (!bones)
        return result;

    auto add_segment = [&result](void* from_transform, void* to_transform) {
        if (!valid_ptr(from_transform) || !valid_ptr(to_transform))
            return;

        Vector3 from = transform_get_position(from_transform);
        Vector3 to = transform_get_position(to_transform);
        if (!from.empty() && !to.empty())
            result.push_back({ from, to });
    };

    add_segment(bones->hips, bones->spine);
    add_segment(bones->spine, bones->spine1);
    add_segment(bones->spine1, bones->spine2);
    add_segment(bones->spine2, bones->neck);
    add_segment(bones->neck, bones->head);

    add_segment(bones->spine2, bones->shoulder_l);
    add_segment(bones->shoulder_l, bones->arm_l);
    add_segment(bones->arm_l, bones->forearm_l);
    add_segment(bones->forearm_l, bones->hand_l);

    add_segment(bones->spine2, bones->shoulder_r);
    add_segment(bones->shoulder_r, bones->arm_r);
    add_segment(bones->arm_r, bones->forearm_r);
    add_segment(bones->forearm_r, bones->hand_r);

    add_segment(bones->hips, bones->upleg_l);
    add_segment(bones->upleg_l, bones->leg_l);
    add_segment(bones->leg_l, bones->foot_l);
    add_segment(bones->foot_l, bones->toe_l);

    add_segment(bones->hips, bones->upleg_r);
    add_segment(bones->upleg_r, bones->leg_r);
    add_segment(bones->leg_r, bones->foot_r);
    add_segment(bones->foot_r, bones->toe_r);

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
        now - cached_at < std::chrono::milliseconds(20)) {
        bool still_valid = true;
        for (auto& cached_player : cached_players) {
            if (!valid_ptr(cached_player.instance) ||
                *reinterpret_cast<void**>(cached_player.instance) != local_klass) {
                still_valid = false;
                break;
            }
        }
        if (still_valid)
            return cached_players;
    }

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

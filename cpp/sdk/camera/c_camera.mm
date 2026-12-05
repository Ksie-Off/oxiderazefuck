#include "c_camera.hpp"

#include "../base/c_base.hpp"
#include "../players/c_player.hpp"

#import <UIKit/UIKit.h>

static bool valid_ptr(const void* ptr)
{
    return ptr && (reinterpret_cast<uintptr_t>(ptr) % 8) == 0;
}

c_camera::c_camera() : instance(nullptr) {}

c_camera::c_camera(void* instance) : instance(instance) {}

bool c_camera::valid() const
{
    return instance != nullptr;
}

Vector2 c_camera::screen_size()
{
    CGRect bounds = [UIScreen mainScreen].bounds;
    return Vector2((float)bounds.size.width, (float)bounds.size.height);
}

c_camera* c_camera::get_main()
{
    static c_camera camera;
    camera.instance = nullptr;

    if (!base || !base->unity_base)
        return &camera;

    c_player* local = c_player::get_local();
    if (local && local->valid()) {
        void* local_camera_manager = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(local->instance) + 0x118);
        if (valid_ptr(local_camera_manager))
            camera.instance = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(local_camera_manager) + 0x18);
    }

    if (!valid_ptr(camera.instance)) {
        auto get_world_camera = reinterpret_cast<void*(*)()>(base->unity_base + 0x1E4F818);
        void* camera_manager = get_world_camera();
        if (valid_ptr(camera_manager))
            camera.instance = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(camera_manager) + 0x18);
    }

    if (!valid_ptr(camera.instance)) {
        auto get_main_camera = reinterpret_cast<void*(*)()>(base->unity_base + 0x350AADC);
        camera.instance = get_main_camera();
    }

    if (!valid_ptr(camera.instance))
        camera.instance = nullptr;

    return &camera;
}

Vector3 c_camera::get_position() const
{
    if (!valid_ptr(instance) || !base || !base->unity_base)
        return Vector3();

    auto get_transform = reinterpret_cast<void*(*)(void*)>(base->unity_base + 0x352F234);
    auto get_position = reinterpret_cast<Vector3(*)(void*)>(base->unity_base + 0x3539614);

    void* transform = get_transform(instance);
    if (!valid_ptr(transform))
        return Vector3();

    return get_position(transform);
}

bool c_camera::world_to_screen(const Vector3& world, Vector2& screen) const
{
    if (!valid_ptr(instance) || !base || !base->unity_base)
        return false;

    auto world_to_screen_point = reinterpret_cast<Vector3(*)(void*, Vector3)>(base->unity_base + 0x350A570);
    auto get_pixel_width = reinterpret_cast<int(*)(void*)>(base->unity_base + 0x3509C94);
    auto get_pixel_height = reinterpret_cast<int(*)(void*)>(base->unity_base + 0x3509CD4);

    Vector3 projected = world_to_screen_point(instance, world);
    if (projected.z <= 0.0f)
        return false;

    Vector2 display = screen_size();
    float width = (float)get_pixel_width(instance);
    float height = (float)get_pixel_height(instance);

    if (width <= 0.0f || height <= 0.0f) {
        float scale = (float)[UIScreen mainScreen].scale;
        width = display.x * scale;
        height = display.y * scale;
    }

    screen.x = projected.x / width * display.x;
    screen.y = display.y - projected.y / height * display.y;

    return true;
}

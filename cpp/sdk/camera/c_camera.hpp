#ifndef C_CAMERA_HPP
#define C_CAMERA_HPP

#include "../math/c_vector.hpp"

class c_camera {
public:
    void* instance;

    c_camera();
    explicit c_camera(void* instance);

    bool valid() const;

    static c_camera* get_main();
    static Vector2 screen_size();

    Vector3 get_position() const;
    bool world_to_screen(const Vector3& world, Vector2& screen) const;
};

#endif // C_CAMERA_HPP

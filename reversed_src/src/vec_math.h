#pragma once
#include <cstdint>
#include <cmath>

struct vec3_t {
    float x, y, z;

    vec3_t operator-(const vec3_t& o) const {
        return { x - o.x, y - o.y, z - o.z };
    }

    float length() const {
        return sqrtf(x * x + y * y + z * z);
    }

    float dot(const vec3_t& o) const {
        return x * o.x + y * o.y + z * o.z;
    }
};

//
// Project world position to screen coordinates.
// Returns false if behind camera.
//
bool world_to_screen(const vec3_t& world_pos, float& screen_x, float& screen_y);

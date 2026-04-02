#pragma once
#include "vec_math.h"
#include <cstdint>

//
// Bone indices
//
constexpr int BONE_FEET = 0;
constexpr int BONE_HEAD = 11;

//
// Read a bone's world-space position from the skeleton hierarchy.
// Traverses the bone component structure with quaternion transforms.
//
vec3_t get_bone_position(uint64_t bone_component, int bone_index);

//
// Entity scanner thread entry point (runs at ~4Hz)
//
void entity_scanner_thread();

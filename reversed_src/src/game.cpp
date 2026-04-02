#include "game.h"
#include "settings.h"
#include "driver.h"
#include "encrypt.h"
#include "offsets.h"
#include "utils.h"

/*++

Entity manager layout (at g_entity_manager):
  +376 (0x178): entity_list_base (encrypted)
  +384 (0x180): entity_count (encrypted)

Each entity in the list is a pointer at base + 8*index.
Entity layout:
  +72 (0x48): bone_component_ptr (encrypted)

--*/

//
// Reads a bone's world position by traversing the skeleton.
// The bone component stores a hierarchy of transforms (position + quaternion).
// We walk the chain and accumulate rotations to get the final world position.
//
vec3_t get_bone_position(uint64_t bone_component, int bone_index) {
    vec3_t result = { 0.0f, 0.0f, 0.0f };
    if (!bone_component) return result;

    //
    // bone_component + skeleton_state -> skeleton state ptr
    // skeleton_state + transform_base -> bone_transform_array_base
    //
    uint64_t skeleton_state = read_game<uint64_t>(bone_component + offsets::bone::skeleton_state);
    if (!skeleton_state) return result;

    uint64_t transform_base = read_game<uint64_t>(skeleton_state + offsets::skeleton::transform_base);
    if (!transform_base) return result;

    //
    // Each bone transform is 0x20 bytes:
    //   +0x00: position (vec3 + padding = 16 bytes)
    //   +0x10: quaternion rotation (4 floats = 16 bytes)
    //
    struct bone_transform_t {
        float pos_x, pos_y, pos_z, pos_w;
        float rot_x, rot_y, rot_z, rot_w;
    };

    bone_transform_t bone = read_game<bone_transform_t>(transform_base + bone_index * offsets::bone::transform_stride);

    //
    // bone_component + 0x150 -> component to world matrix
    // This is a 4x4 transform at the component level
    //
    struct matrix_3x4_t {
        float m[3][4];
    };

    matrix_3x4_t component_matrix = read_game<matrix_3x4_t>(bone_component + offsets::bone::component_matrix);

    //
    // Transform bone local position by component world matrix
    //
    result.x = component_matrix.m[0][0] * bone.pos_x
             + component_matrix.m[0][1] * bone.pos_y
             + component_matrix.m[0][2] * bone.pos_z
             + component_matrix.m[0][3];

    result.y = component_matrix.m[1][0] * bone.pos_x
             + component_matrix.m[1][1] * bone.pos_y
             + component_matrix.m[1][2] * bone.pos_z
             + component_matrix.m[1][3];

    result.z = component_matrix.m[2][0] * bone.pos_x
             + component_matrix.m[2][1] * bone.pos_y
             + component_matrix.m[2][2] * bone.pos_z
             + component_matrix.m[2][3];

    return result;
}

void entity_scanner_thread() {
    while (true) {
        std::vector<entity_entry_t> entities;

        if (!g_entity_manager) {
            sleep_for_ns(250'000'000);
            continue;
        }

        //
        // Read entity count and list base from manager
        //
        uint64_t encrypted_count = read_game<uint64_t>(g_entity_manager + offsets::entity_mgr::count);
        uint32_t count = static_cast<uint32_t>(decrypt_entity_count(encrypted_count));

        //
        // Sanity cap to avoid insane read loops on bad data
        //
        if (count > 256) count = 256;

        //
        // Read entity list base
        //
        uint64_t encrypted_base = read_game<uint64_t>(g_entity_manager + offsets::entity_mgr::list_base);
        uint64_t list_base = decrypt_entity_count(encrypted_base);

        if (!list_base) {
            sleep_for_ns(250'000'000);
            continue;
        }

        for (uint32_t i = 0; i < count; i++) {
            uint64_t entity_ptr = read_game<uint64_t>(list_base + 8 * i);
            if (!entity_ptr) continue;

            //
            // Read and decrypt bone component
            //
            uint64_t encrypted_bone = read_game<uint64_t>(entity_ptr + offsets::entity::bone_component);
            uint64_t bone_ptr = decrypt_bone_component(encrypted_bone);
            if (!bone_ptr) continue;

            entities.push_back({ entity_ptr, bone_ptr });
        }

        {
            std::lock_guard lock(g_entity_mutex);
            g_entity_list = std::move(entities);
        }
        sleep_for_ns(250'000'000);
    }
}

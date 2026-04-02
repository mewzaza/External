#pragma once
#include <cstdint>

//
// Game offsets - version-specific, will need updating after patches.
// These were reversed from the build this source was created against,
// and are definitely outdated.
//

namespace offsets {

    //
    // Encrypted base pointers (relative to game module base)
    //
    constexpr uint64_t entity_manager   = 0x7290DE8;
    constexpr uint64_t camera_manager   = 0x613E9E8;
    constexpr uint64_t game_state       = 0x74022D0;
    constexpr uint64_t view_matrix_base = 0x5EBCE60;

    //
    // View matrix pointer chain:
    //   [game_base + view_matrix_base] -> [+chain_deref] -> [+0x00] = camera base
    //
    namespace view_matrix {
        constexpr uint64_t chain_deref  = 0x40;
    }

    //
    // Entity manager (relative to decrypted entity manager address)
    //
    namespace entity_mgr {
        constexpr uint64_t list_base    = 0x178;
        constexpr uint64_t count        = 0x180;
    }

    //
    // Entity
    //
    namespace entity {
        constexpr uint64_t bone_component = 0x48;
    }

    //
    // Bone component
    //
    namespace bone {
        constexpr uint64_t skeleton_state   = 0x20;
        constexpr uint64_t component_matrix = 0x150;
        constexpr uint64_t transform_stride = 0x20;
    }

    //
    // Skeleton state
    //
    namespace skeleton {
        constexpr uint64_t transform_base = 0x10;
    }

    //
    // Camera (relative to camera base pointer)
    //
    namespace camera {
        constexpr uint64_t right_vec   = 0x1B0;
        constexpr uint64_t up_vec      = 0x1C0;
        constexpr uint64_t forward_vec = 0x1D0;
        constexpr uint64_t position    = 0x1E0;
        constexpr uint64_t fov_x       = 0x370;
        constexpr uint64_t fov_y       = 0x374;
    }
}

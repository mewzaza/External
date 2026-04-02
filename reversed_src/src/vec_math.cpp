#include "vec_math.h"
#include "settings.h"
#include "driver.h"
#include "offsets.h"

/*++

Camera layout at g_view_matrix_ptr:
  +432 (0x1B0): right vector (vec3)
  +448 (0x1C0): up vector (vec3)
  +464 (0x1D0): forward vector (vec3)
  +480 (0x1E0): camera position (vec3)
  +880 (0x370): FOV horizontal (float)
  +884 (0x374): FOV vertical (float)

--*/

bool world_to_screen(const vec3_t& world_pos, float& screen_x, float& screen_y) {
    if (!g_view_matrix_ptr) return false;

    uint64_t cam_base = g_view_matrix_ptr;
    if (!cam_base) return false;

    vec3_t cam_pos   = read_game<vec3_t>(cam_base + offsets::camera::position);
    vec3_t cam_right = read_game<vec3_t>(cam_base + offsets::camera::right_vec);
    vec3_t cam_up    = read_game<vec3_t>(cam_base + offsets::camera::up_vec);
    vec3_t cam_fwd   = read_game<vec3_t>(cam_base + offsets::camera::forward_vec);
    float  fov_x     = read_game<float>(cam_base + offsets::camera::fov_x);
    float  fov_y     = read_game<float>(cam_base + offsets::camera::fov_y);

    vec3_t delta = world_pos - cam_pos;

    float dot_fwd   = delta.dot(cam_fwd);
    float dot_right = delta.dot(cam_right);
    float dot_up    = delta.dot(cam_up);

    //
    // Behind camera
    //
    if (dot_fwd < 0.1f)
        return false;

    screen_x = (g_screen_width  * 0.5f) + (dot_right / dot_fwd) * (g_screen_width  / (2.0f * tanf(fov_x * 0.5f)));
    screen_y = (g_screen_height * 0.5f) - (dot_up    / dot_fwd) * (g_screen_height / (2.0f * tanf(fov_y * 0.5f)));

    return true;
}

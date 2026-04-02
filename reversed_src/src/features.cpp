#include "features.h"
#include "settings.h"
#include "driver.h"
#include "game.h"
#include "vec_math.h"
#include "offsets.h"
#include "utils.h"
#include "../imgui/imgui.h"
#include <cmath>
#include <cfloat>
#include <algorithm>

void draw_esp() {
    auto* draw_list = ImGui::GetBackgroundDrawList();

    std::vector<entity_entry_t> entities;
    {
        std::lock_guard lock(g_entity_mutex);
        entities = g_entity_list;
    }

    for (const auto& ent : entities) {
        if (!ent.entity || !ent.bone_component)
            continue;

        vec3_t head_pos = get_bone_position(ent.bone_component, BONE_HEAD);
        vec3_t feet_pos = get_bone_position(ent.bone_component, BONE_FEET);

        float head_x, head_y, feet_x, feet_y;
        if (!world_to_screen(head_pos, head_x, head_y))
            continue;
        if (!world_to_screen(feet_pos, feet_x, feet_y))
            continue;

        //
        // Distance filter - skip entities beyond 150 units in 3D space
        //
        if (g_view_matrix_ptr) {
            vec3_t cam_pos = read_game<vec3_t>(g_view_matrix_ptr + offsets::camera::position);
            float dist = (head_pos - cam_pos).length();
            if (dist > 150.0f)
                continue;
        }

        //
        // Calculate box dimensions from head/feet screen positions
        //
        float box_height = feet_y - head_y;
        float box_width  = box_height * 0.5f;

        float left   = head_x - box_width * 0.5f;
        float top    = head_y;
        float right  = head_x + box_width * 0.5f;
        float bottom = feet_y;

        draw_list->AddRect(
            ImVec2(left, top),
            ImVec2(right, bottom),
            IM_COL32(255, 255, 255, 255)
        );
    }
}

void draw_aimbot_crosshair() {
    auto* draw_list = ImGui::GetBackgroundDrawList();
    float cx = g_screen_width  * 0.5f;
    float cy = g_screen_height * 0.5f;

    draw_list->AddCircle(
        ImVec2(cx, cy),
        5.25f,
        IM_COL32(255, 255, 255, 255),
        12
    );
}

void aimbot_tick() {
    if (!g_aimbot_enabled)
        return;
    if (!GetAsyncKeyState(VK_RBUTTON))
        return;

    //
    // Only aim when game is focused
    //
    if (GetForegroundWindow() != g_game_hwnd)
        return;

    float center_x = g_screen_width  * 0.5f;
    float center_y = g_screen_height * 0.5f;
    float best_dist = FLT_MAX;
    entity_entry_t best_target{};

    std::vector<entity_entry_t> entities;
    {
        std::lock_guard lock(g_entity_mutex);
        entities = g_entity_list;
    }

    for (const auto& ent : entities) {
        if (!ent.entity || !ent.bone_component)
            continue;

        vec3_t head = get_bone_position(ent.bone_component, BONE_HEAD);
        float sx, sy;
        if (!world_to_screen(head, sx, sy))
            continue;

        float dx = sx - center_x;
        float dy = sy - center_y;
        float dist = sqrtf(dx * dx + dy * dy);

        //
        // FOV check: 150px screen-space radius
        //
        if (dist < best_dist && dist <= 150.0f) {
            best_dist = dist;
            best_target = ent;
        }
    }

    if (!best_target.entity || !best_target.bone_component)
        return;

    vec3_t head = get_bone_position(best_target.bone_component, BONE_HEAD);
    float sx, sy;
    if (!world_to_screen(head, sx, sy))
        return;

    //
    // Smooth aim: delta * 0.5, clamped to screen bounds
    //
    float move_x = std::clamp((sx - center_x) * 0.5f, -center_x, g_screen_width  - center_x);
    float move_y = std::clamp((sy - center_y) * 0.5f, -center_y, g_screen_height - center_y);

    INPUT input{};
    input.type       = INPUT_MOUSE;
    input.mi.dx      = static_cast<LONG>(move_x);
    input.mi.dy      = static_cast<LONG>(move_y);
    input.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &input, sizeof(INPUT));
}

void aimbot_thread() {
    while (true) {
        aimbot_tick();
        sleep_for_ns(10'000'000); // 10ms = 100Hz
    }
}

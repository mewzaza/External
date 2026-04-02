#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <cstdint>
#include <vector>
#include <mutex>
#include <Windows.h>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct IDXGISwapChain;
struct ID3D11RenderTargetView;
struct driver_context_t;

//
// Screen dimensions
//
inline float g_screen_height = 1080.0f;
inline float g_screen_width  = 1920.0f;

//
// Feature toggles
//
inline bool g_aimbot_enabled = false;
inline bool g_esp_enabled    = false;

//
// Driver communication
//
inline driver_context_t* g_driver_context = nullptr;
inline uint64_t g_game_base      = 0;

//
// Decrypted game pointers (populated after driver init)
//
inline uint64_t g_entity_manager  = 0;
inline uint64_t g_camera_manager  = 0;
inline uint64_t g_game_state      = 0;
inline uint64_t g_view_matrix_ptr = 0;

//
// DX11 rendering
//
inline ID3D11Device*           g_device         = nullptr;
inline ID3D11DeviceContext*    g_device_context  = nullptr;
inline IDXGISwapChain*         g_swap_chain     = nullptr;
inline ID3D11RenderTargetView* g_render_target   = nullptr;

//
// Overlay
//
inline HWND g_overlay_hwnd = nullptr;
inline HWND g_game_hwnd    = nullptr;

//
// Entity list (shared between scanner thread and render/aimbot)
//
struct entity_entry_t {
    uint64_t entity;
    uint64_t bone_component;
};
inline std::mutex              g_entity_mutex;
inline std::vector<entity_entry_t> g_entity_list;

#include "overlay.h"
#include "settings.h"
#include "features.h"
#include "../imgui/imgui.h"
#include "../imgui/imgui_impl_win32.h"
#include "../imgui/imgui_impl_dx11.h"
#include <d3d11.h>
#include <dxgi.h>
#include <dwmapi.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static void create_render_target() {
    ID3D11Texture2D* back_buffer = nullptr;
    g_swap_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back_buffer));
    if (back_buffer) {
        g_device->CreateRenderTargetView(back_buffer, nullptr, &g_render_target);
        back_buffer->Release();
    }
}

static void cleanup_render_target() {
    if (g_render_target) {
        g_render_target->Release();
        g_render_target = nullptr;
    }
}

static LRESULT CALLBACK overlay_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam))
        return true;

    switch (msg) {
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;

    case WM_SIZE:
        if (g_device && wParam != SIZE_MINIMIZED) {
            cleanup_render_target();
            g_swap_chain->ResizeBuffers(0,
                static_cast<UINT>(LOWORD(lParam)),
                static_cast<UINT>(HIWORD(lParam)),
                DXGI_FORMAT_UNKNOWN, 0);
            create_render_target();
        }
        return 0;
    }

    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

HWND create_overlay_window() {
    g_game_hwnd = FindWindowA("R6Game", nullptr);

    WNDCLASSEXA wc{};
    wc.cbSize        = sizeof(WNDCLASSEXA);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = overlay_wndproc;
    wc.hInstance      = GetModuleHandleW(nullptr);
    wc.hIcon         = LoadIconA(nullptr, IDI_APPLICATION);
    wc.hCursor       = LoadCursorA(nullptr, IDC_ARROW);
    wc.lpszClassName = "FirezRVG";
    RegisterClassExA(&wc);

    RECT game_rect;
    GetClientRect(g_game_hwnd, &game_rect);
    POINT pt = { game_rect.left, game_rect.top };
    ClientToScreen(g_game_hwnd, &pt);

    int width  = game_rect.right - game_rect.left;
    int height = game_rect.bottom - game_rect.top;

    g_overlay_hwnd = CreateWindowExA(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
        "FirezRVG",
        nullptr,
        WS_POPUP,
        pt.x, pt.y,
        width, height,
        nullptr, nullptr,
        wc.hInstance,
        nullptr
    );

    //
    // DWM extend frame for full transparency
    //
    MARGINS margins = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(g_overlay_hwnd, &margins);

    SetWindowLongA(g_overlay_hwnd, GWL_EXSTYLE,
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW);

    ShowWindow(g_overlay_hwnd, SW_SHOW);
    UpdateWindow(g_overlay_hwnd);

    SetWindowPos(g_overlay_hwnd, HWND_TOPMOST,
        pt.x, pt.y, width, height,
        SWP_SHOWWINDOW);

    //
    // Store screen dimensions
    //
    g_screen_width  = static_cast<float>(width);
    g_screen_height = static_cast<float>(height);

    return g_overlay_hwnd;
}

void init_dx11_and_imgui(HWND overlay_hwnd) {
    RECT rect;
    GetClientRect(overlay_hwnd, &rect);

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount                        = 2;
    sd.BufferDesc.Width                   = rect.right - rect.left;
    sd.BufferDesc.Height                  = rect.bottom - rect.top;
    sd.BufferDesc.Format                  = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator   = 80;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags                              = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage                        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow                       = overlay_hwnd;
    sd.SampleDesc.Count                   = 1;
    sd.SampleDesc.Quality                 = 0;
    sd.Windowed                           = TRUE;
    sd.SwapEffect                         = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL feature_level;
    const D3D_FEATURE_LEVEL feature_levels[] = {
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_0
    };

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        0,
        feature_levels,
        2,
        D3D11_SDK_VERSION,
        &sd,
        &g_swap_chain,
        &g_device,
        &feature_level,
        &g_device_context
    );

    if (FAILED(hr)) {
        //
        // fallback to warp driver if hardware fails
        //
        D3D11CreateDeviceAndSwapChain(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            0,
            feature_levels,
            2,
            D3D11_SDK_VERSION,
            &sd,
            &g_swap_chain,
            &g_device,
            &feature_level,
            &g_device_context
        );
    }

    create_render_target();

    //
    // Init ImGui
    //
    ImGui::CreateContext();
    ImGui_ImplWin32_Init(overlay_hwnd);
    ImGui_ImplDX11_Init(g_device, g_device_context);
}

void overlay_render_loop() {
    MSG msg{};
    bool running = true;

    while (running) {
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
        }

        if (!running)
            break;

        //
        // Hotkeys
        //
        if (GetAsyncKeyState(VK_END) & 1)
            break;
        if (GetAsyncKeyState(VK_F1) & 1)
            g_aimbot_enabled = !g_aimbot_enabled;
        if (GetAsyncKeyState(VK_F2) & 1)
            g_esp_enabled = !g_esp_enabled;

        //
        // Begin frame
        //
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        if (g_esp_enabled)
            draw_esp();

        if (g_aimbot_enabled)
            draw_aimbot_crosshair();

        ImGui::EndFrame();
        ImGui::Render();

        //
        // Clear render target to fully transparent
        //
        const float clear_color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        g_device_context->OMSetRenderTargets(1, &g_render_target, nullptr);
        g_device_context->ClearRenderTargetView(g_render_target, clear_color);

        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        //
        // Present with vsync
        //
        g_swap_chain->Present(1, 0);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    cleanup_render_target();
    if (g_swap_chain)     { g_swap_chain->Release();     g_swap_chain = nullptr; }
    if (g_device_context) { g_device_context->Release();  g_device_context = nullptr; }
    if (g_device)         { g_device->Release();          g_device = nullptr; }

    DestroyWindow(g_overlay_hwnd);
    UnregisterClassA("FirezRVG", GetModuleHandleW(nullptr));
}

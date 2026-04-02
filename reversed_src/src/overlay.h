#pragma once
#include <Windows.h>

HWND create_overlay_window();
void init_dx11_and_imgui(HWND overlay_hwnd);
void overlay_render_loop();

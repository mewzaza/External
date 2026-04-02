#include "settings.h"
#include "driver.h"
#include "overlay.h"
#include "features.h"
#include "game.h"
#include "encrypt.h"
#include "offsets.h"
#include "utils.h"
#include <cstdio>
#include <thread>

int main() {
    clear_console();

    //
    // Encrypted: "[i] waiting for r6..."
    //
    char msg[] = {
        0x5B ^ 0x35, 0x69 ^ 0x36, 0x5D ^ 0x37, 0x20 ^ 0x38,
        0x77 ^ 0x39, 0x61 ^ 0x3A, 0x69 ^ 0x3B, 0x74 ^ 0x3C,
        0x69 ^ 0x3D, 0x6E ^ 0x3E, 0x67 ^ 0x3F, 0x20 ^ 0x40,
        0x66 ^ 0x41, 0x6F ^ 0x42, 0x72 ^ 0x43, 0x20 ^ 0x44,
        0x72 ^ 0x45, 0x36 ^ 0x46, 0x2E ^ 0x35, 0x2E ^ 0x36,
        0x2E ^ 0x37, 0x00
    };
    decrypt_string(msg, 21);
    printf("%s\n", msg);

    //
    // Wait for game window
    //
    while (!FindWindowA("R6Game", nullptr)) {
        clear_console();
        printf("%s\n", msg);
        sleep_for_ns(1'000'000'000);
    }

    clear_console();

    //
    // Encrypted: "RainbowSix.exe"
    //
    char process_name[] = {
        0x52 ^ 0x35, 0x61 ^ 0x36, 0x69 ^ 0x37, 0x6E ^ 0x38,
        0x62 ^ 0x39, 0x6F ^ 0x3A, 0x77 ^ 0x3B, 0x53 ^ 0x3C,
        0x69 ^ 0x3D, 0x78 ^ 0x3E, 0x2E ^ 0x3F, 0x65 ^ 0x40,
        0x78 ^ 0x41, 0x65 ^ 0x42, 0x00
    };
    decrypt_string(process_name, 14);

    //
    // Encrypted: "thiscanliterallyberandom"
    //
    char reg_path[] = {
        0x74 ^ 0x35, 0x68 ^ 0x36, 0x69 ^ 0x37, 0x73 ^ 0x38,
        0x63 ^ 0x39, 0x61 ^ 0x3A, 0x6E ^ 0x3B, 0x6C ^ 0x3C,
        0x69 ^ 0x3D, 0x74 ^ 0x3E, 0x65 ^ 0x3F, 0x72 ^ 0x40,
        0x61 ^ 0x41, 0x6C ^ 0x42, 0x6C ^ 0x43, 0x79 ^ 0x44,
        0x62 ^ 0x45, 0x65 ^ 0x46, 0x72 ^ 0x35, 0x61 ^ 0x36,
        0x6E ^ 0x37, 0x64 ^ 0x38, 0x6F ^ 0x39, 0x6D ^ 0x3A,
        0x00
    };
    decrypt_string(reg_path, 24);

    //
    // Init driver
    //
    g_driver_context = driver_init(reg_path, process_name);
    if (!g_driver_context) {
        printf("[!] driver init failed\n");
        return 1;
    }

    printf("[+] driver ok (pid: %llu)\n", g_driver_context->target_pid);

    //
    // Get game module base address through the driver.
    // Falls back to toolhelp snapshot if driver path returns 0.
    //
    g_game_base = driver_get_module_base(g_driver_context, process_name);
    if (!g_game_base)
        g_game_base = get_module_base(g_driver_context->target_pid, process_name);
    if (!g_game_base) {
        printf("[!] failed to find game module base\n");
        return 1;
    }
    printf("[+] game base: 0x%llX\n", g_game_base);

    //
    // Read and decrypt key game pointers
    //
    uint64_t enc1 = read_game<uint64_t>(g_game_base + offsets::entity_manager);
    g_entity_manager = decrypt_entity_manager(enc1);

    uint64_t enc2 = read_game<uint64_t>(g_game_base + offsets::camera_manager);
    g_camera_manager = decrypt_camera_manager(enc2);

    uint64_t enc3 = read_game<uint64_t>(g_game_base + offsets::game_state);
    g_game_state = decrypt_game_state(enc3);

    //
    // View matrix double-indirection chain
    //
    uint64_t ptr1 = read_game<uint64_t>(g_game_base + offsets::view_matrix_base);
    uint64_t ptr2 = read_game<uint64_t>(ptr1 + offsets::view_matrix::chain_deref);
    uint64_t ptr3 = read_game<uint64_t>(ptr2);
    g_view_matrix_ptr = ptr3;

    printf("[+] entity_manager: 0x%llX\n", g_entity_manager);
    printf("[+] camera_manager: 0x%llX\n", g_camera_manager);
    printf("[+] view_matrix:    0x%llX\n", g_view_matrix_ptr);

    //
    // Spawn worker threads
    //
    std::thread t1(entity_scanner_thread);
    t1.detach();

    std::thread t2(aimbot_thread);
    t2.detach();

    printf("[+] threads started\n");
    printf("[+] F1 = aimbot | F2 = ESP | END = exit\n");

    //
    // Create overlay and enter render loop
    //
    create_overlay_window();
    init_dx11_and_imgui(g_overlay_hwnd);
    overlay_render_loop();

    //
    // Cleanup
    //
    driver_cleanup(g_driver_context);

    return 0;
}

#include "driver.h"
#include <random>
#include <TlHelp32.h>

//
// Find PID by process name using toolhelp snapshot
//
static uint64_t find_process_id(const std::string& name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32 pe{};
    pe.dwSize = sizeof(pe);

    if (Process32First(snap, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, name.c_str()) == 0) {
                CloseHandle(snap);
                return pe.th32ProcessID;
            }
        } while (Process32Next(snap, &pe));
    }

    CloseHandle(snap);
    return 0;
}

//
// Generate a random identifier string for registry value name.
// Uses MT19937-64 seeded from rd().
//
static std::string generate_identifier(size_t length = 16) {
    static const char charset[] =
        "abcdefghijklmnopqrstuvwxyz"
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "0123456789";

    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<size_t> dist(0, sizeof(charset) - 2);

    std::string result;
    result.reserve(length);
    for (size_t i = 0; i < length; i++) {
        result += charset[dist(gen)];
    }
    return result;
}

driver_context_t* driver_init(const std::string& reg_path, const std::string& process_name, const std::string& driver_path) {
    auto* ctx = new driver_context_t{};

    //
    // Open or create volatile registry key under HKCU
    //
    DWORD disposition;
    LSTATUS status = RegCreateKeyExA(
        HKEY_CURRENT_USER,
        reg_path.c_str(),
        0,
        nullptr,
        REG_OPTION_VOLATILE,
        KEY_ALL_ACCESS,
        nullptr,
        &ctx->registry_handle,
        &disposition
    );

    if (status != ERROR_SUCCESS) {
        delete ctx;
        return nullptr;
    }

    //
    // Generate random value name for communication
    //
    ctx->identifier = generate_identifier(16);

    //
    // Resolve target PID
    //
    ctx->target_pid = find_process_id(process_name);
    ctx->own_pid    = static_cast<uint64_t>(GetCurrentProcessId());
    ctx->driver_path = driver_path;

    return ctx;
}

uint64_t get_module_base(uint64_t pid, const std::string& module_name) {
    HANDLE snap = CreateToolhelp32Snapshot(
        TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32,
        static_cast<DWORD>(pid));
    if (snap == INVALID_HANDLE_VALUE) return 0;

    MODULEENTRY32 me{};
    me.dwSize = sizeof(me);

    if (Module32First(snap, &me)) {
        do {
            if (_stricmp(me.szModule, module_name.c_str()) == 0) {
                CloseHandle(snap);
                return reinterpret_cast<uint64_t>(me.modBaseAddr);
            }
        } while (Module32Next(snap, &me));
    }

    CloseHandle(snap);
    return 0;
}


void driver_send(driver_context_t* ctx, driver_request_t* request) {
    if (!ctx || !request) return;

    //
    // Write the request struct as REG_BINARY to the volatile key.
    // The kernel driver intercepts this via CmRegisterCallback
    // and performs the requested operation (read/write/module base),
    // writing results back into the caller's buffers.
    //
    RegSetValueExA(
        ctx->registry_handle,
        ctx->identifier.c_str(),
        0,
        REG_BINARY,
        reinterpret_cast<const BYTE*>(request),
        sizeof(driver_request_t)
    );
}

void driver_cleanup(driver_context_t* ctx) {
    if (!ctx) return;

    if (ctx->registry_handle) {
        RegCloseKey(ctx->registry_handle);
    }

    delete ctx;
}


uint64_t driver_get_module_base(driver_context_t* ctx, const std::string& module_name) {
    if (!ctx) return 0;

    module_base_response_t response{};

    //
    // Build a get_module_base request. The driver will either use
    // PsGetProcessSectionBaseAddress (simple) or walk the target's
    // PEB module list if BattlEye is loaded.
    //
    // module_name is only needed for the PEB walk path;
    // the simple path ignores it.
    //
    driver_request_t req{};
    req.caller_pid    = ctx->own_pid;
    req.target_pid    = ctx->target_pid;
    req.magic         = DRIVER_MAGIC;
    req.driver_path   = nullptr;
    req.module_name   = module_name.empty() ? nullptr : const_cast<char*>(module_name.c_str());
    req.operation     = op_get_module_base;
    req.output_buffer = &response;

    driver_send(ctx, &req);
    return response.base_addr;
}
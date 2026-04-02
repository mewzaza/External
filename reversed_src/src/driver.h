#pragma once
#include <cstdint>
#include <string>
#include <Windows.h>
#include "settings.h"

#define DRIVER_MAGIC 0x2F93416ULL

enum driver_operation : uint32_t {
    op_read            = 0,
    op_write           = 1,
    op_get_module_base = 2,
};

struct driver_context_t {
    HKEY        registry_handle;
    std::string identifier;       // 16-char random value name (MT19937-64)
    uint64_t    target_pid;
    uint64_t    own_pid;
    std::string driver_path;      // NT path for self-delete (e.g. "\\??\\C:\\path\\r6-driver.sys")
};

//
// Request structure matching the kernel driver's expected layout.
// Written as REG_BINARY via RegSetValueExA; the driver's registry
// callback intercepts the write and processes it.
//
// Total size: 0x58 bytes (88 bytes)
//
#pragma pack(push, 1)
struct driver_request_t {
    uint64_t caller_pid;       // +0x00
    uint64_t target_pid;       // +0x08
    uint64_t magic;            // +0x10
    char*    driver_path;      // +0x18: NT path to .sys file (for self-delete)
    uint64_t address;          // +0x20: target address for read/write
    uint64_t size;             // +0x28: byte count for read/write
    uint64_t buffer;           // +0x30: local buffer address for read/write
    uint64_t reserved;         // +0x38
    char*    module_name;      // +0x40: ANSI module name (for op_get_module_base)
    uint32_t operation;        // +0x48
    uint32_t padding;          // +0x4C
    void*    output_buffer;    // +0x50: output for op_get_module_base
};
#pragma pack(pop)

static_assert(sizeof(driver_request_t) == 0x58, "driver_request_t must be 0x58 bytes");

//
// Response from op_get_module_base. The driver writes 48 bytes
// to output_buffer; base address sits at offset +0x10.
//
struct module_base_response_t {
    uint64_t field_00;
    uint64_t field_08;
    uint64_t base_addr;
    uint64_t field_18;
    uint64_t field_20;
    uint64_t field_28;
};

driver_context_t* driver_init(
    const std::string& reg_path,
    const std::string& process_name,
    const std::string& driver_path = "");

void driver_send(driver_context_t* ctx, driver_request_t* request);
void driver_cleanup(driver_context_t* ctx);

//
// Get base address of a module in the target process via toolhelp snapshot.
// Usermode-only, doesn't go through the driver.
//
uint64_t get_module_base(uint64_t pid, const std::string& module_name);

//
// Get module base through the driver (op_get_module_base).
// Uses PsGetProcessSectionBaseAddress or PEB walk depending
// on whether BattlEye is loaded in the kernel.
//
uint64_t driver_get_module_base(driver_context_t* ctx, const std::string& module_name = "");

//
// Convenience wrapper for typed reads from game memory
//
template<typename T>
T read_game(uint64_t address) {
    T result{};
    if (!address) return result;

    if (!g_driver_context) return result;

    driver_request_t req{};
    req.caller_pid  = g_driver_context->own_pid;
    req.target_pid  = g_driver_context->target_pid;
    req.magic       = DRIVER_MAGIC;
    req.driver_path = nullptr;
    req.address     = address;
    req.size        = sizeof(T);
    req.buffer      = reinterpret_cast<uint64_t>(&result);
    req.operation   = op_read;

    driver_send(g_driver_context, &req);
    return result;
}

//
// Convenience wrapper for typed writes to game memory
//
template<typename T>
void write_game(uint64_t address, const T& value) {
    if (!address) return;

    if (!g_driver_context) return;

    driver_request_t req{};
    req.caller_pid  = g_driver_context->own_pid;
    req.target_pid  = g_driver_context->target_pid;
    req.magic       = DRIVER_MAGIC;
    req.driver_path = nullptr;
    req.address     = address;
    req.size        = sizeof(T);
    req.buffer      = reinterpret_cast<uint64_t>(const_cast<T*>(&value));
    req.operation   = op_write;

    driver_send(g_driver_context, &req);
}

#pragma once
#include <ntdef.h>

#define DRIVER_MAGIC 0x2F93416ULL

//
// Operations the driver supports.
// Sent as the "operation" field in the request.
//
#define OP_READ              0
#define OP_WRITE             1
#define OP_GET_MODULE_BASE   2

//
// Request structure written as REG_BINARY via RegSetValueExA.
// The driver's registry callback intercepts this write,
// parses the struct, and performs the requested operation.
//
// Total size: 0x58 bytes (88 bytes)
//
#pragma pack(push, 1)
struct driver_request_t {
    HANDLE   caller_pid;       // +0x00
    HANDLE   target_pid;       // +0x08
    UINT64   magic;            // +0x10
    char*    driver_path;      // +0x18: NT path to driver file (for self-delete)
    UINT64   address;          // +0x20: target address for read/write
    UINT64   size;             // +0x28: byte count for read/write
    UINT64   buffer;           // +0x30: local buffer address for read/write
    UINT64   reserved;         // +0x38
    char*    module_name;      // +0x40: ANSI module name (for op_get_module_base w/ BattlEye)
    ULONG    operation;        // +0x48
    ULONG    padding;          // +0x4C
    void*    output_buffer;    // +0x50
};
#pragma pack(pop)

//
// Response layout for op_get_module_base.
// The driver writes 48 bytes (0x30) to output_buffer.
// The base address is at offset +0x10.
//
typedef struct _module_base_response {
    UINT64 field_00;
    UINT64 field_08;
    UINT64 base_addr;
    UINT64 field_18;
    UINT64 field_20;
    UINT64 field_28;
} module_base_response;

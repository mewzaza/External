#include <ntifs.h>
#include <ntimage.h>
#include <ntstrsafe.h>
#include "../inc/shared.h"

// 
// Undocumented imports
// 

NTKERNELAPI PVOID NTAPI PsGetProcessSectionBaseAddress(PEPROCESS process);
NTKERNELAPI PPEB  NTAPI PsGetProcessPeb(PEPROCESS process);

NTKERNELAPI NTSTATUS NTAPI MmCopyVirtualMemory(
    PEPROCESS source_process,
    PVOID     source_address,
    PEPROCESS target_process,
    PVOID     target_address,
    SIZE_T    buffer_size,
    KPROCESSOR_MODE previous_mode,
    PSIZE_T   return_size
);

extern POBJECT_TYPE* IoFileObjectType;
extern LIST_ENTRY*   PsLoadedModuleList;

NTKERNELAPI PIMAGE_NT_HEADERS NTAPI RtlImageNtHeader(PVOID base);

// 
// PEB / LDR structures - opaque in kernel headers, manual definitions
// 

typedef struct _PEB_LDR_DATA_FULL {
    ULONG       Length;                     // +0x00
    BOOLEAN     Initialized;                // +0x04
    PVOID       SsHandle;                   // +0x08
    LIST_ENTRY  InLoadOrderModuleList;      // +0x10
    LIST_ENTRY  InMemoryOrderModuleList;    // +0x20
    LIST_ENTRY  InInitializationOrderModuleList; // +0x30
} PEB_LDR_DATA_FULL, *PPEB_LDR_DATA_FULL;

typedef struct _PEB_FULL {
    UCHAR       InheritedAddressSpace;      // +0x00
    UCHAR       ReadImageFileExecOptions;   // +0x01
    UCHAR       BeingDebugged;              // +0x02
    UCHAR       BitField;                   // +0x03
    ULONG       Padding0;                   // +0x04
    PVOID       Mutant;                     // +0x08
    PVOID       ImageBaseAddress;           // +0x10
    PPEB_LDR_DATA_FULL Ldr;                 // +0x18
} PEB_FULL, *PPEB_FULL;

typedef struct _LDR_DATA_TABLE_ENTRY_FULL {
    LIST_ENTRY      InLoadOrderLinks;       // +0x00
    LIST_ENTRY      InMemoryOrderLinks;     // +0x10
    LIST_ENTRY      InInitializationOrderLinks; // +0x20
    PVOID           DllBase;                // +0x30
    PVOID           EntryPoint;             // +0x38
    ULONG           SizeOfImage;            // +0x40
    ULONG           Padding0;               // +0x44
    UNICODE_STRING  FullDllName;            // +0x48
    UNICODE_STRING  BaseDllName;            // +0x58
} LDR_DATA_TABLE_ENTRY_FULL, *PLDR_DATA_TABLE_ENTRY_FULL;

// 
// KLDR_DATA_TABLE_ENTRY - kernel module list entry
// 

typedef struct _KLDR_DATA_TABLE_ENTRY {
    LIST_ENTRY      in_load_order_links;    // +0x00
    PVOID           exception_table;        // +0x10
    ULONG           exception_table_size;   // +0x18
    PVOID           gp_value;               // +0x20
    PVOID           non_paged_debug_info;   // +0x28
    PVOID           dll_base;               // +0x30
    PVOID           entry_point;            // +0x38
    ULONG           size_of_image;          // +0x40
    UNICODE_STRING  full_dll_name;          // +0x48
    UNICODE_STRING  base_dll_name;          // +0x58
} KLDR_DATA_TABLE_ENTRY, *PKLDR_DATA_TABLE_ENTRY;

// 
// find_module_by_name - walk PsLoadedModuleList
// 

static PKLDR_DATA_TABLE_ENTRY find_module_by_name(PCWSTR module_name)
{
    UNICODE_STRING target_name;
    RtlInitUnicodeString(&target_name, module_name);

    PLIST_ENTRY head = (PLIST_ENTRY)PsLoadedModuleList;
    PLIST_ENTRY current = head->Flink;

    //
    // Walk the circular list comparing BaseDllName at +0x58.
    // Fixed termination: original had a bug skipping the last entry,
    // we compare against head instead of head->Blink.
    //
    while (current != head)
    {
        PKLDR_DATA_TABLE_ENTRY entry = (PKLDR_DATA_TABLE_ENTRY)current;

        if (RtlEqualUnicodeString(&entry->base_dll_name, &target_name, TRUE))
            return entry;

        current = current->Flink;
    }

    return NULL;
}

// 
// self_delete_file - remove the driver binary from disk
// 

static void self_delete_file(const char* ansi_path)
{
    if (!ansi_path)
        return;

    ANSI_STRING ansi;
    UNICODE_STRING unicode_path;
    RtlInitAnsiString(&ansi, ansi_path);

    if (!NT_SUCCESS(RtlAnsiStringToUnicodeString(&unicode_path, &ansi, TRUE)))
        return;

    OBJECT_ATTRIBUTES obj_attr;
    IO_STATUS_BLOCK io_status;
    HANDLE file_handle = NULL;

    //
    // Step 1: verify file exists
    //
    InitializeObjectAttributes(&obj_attr, &unicode_path,
        OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE,
        NULL, NULL);

    NTSTATUS status = ZwOpenFile(
        &file_handle,
        GENERIC_READ,
        &obj_attr,
        &io_status,
        0,
        0
    );

    if (!NT_SUCCESS(status) || !file_handle) {
        RtlFreeUnicodeString(&unicode_path);
        return;
    }

    ZwClose(file_handle);

    //
    // Step 2: re-open with DELETE access for removal
    //
    InitializeObjectAttributes(&obj_attr, &unicode_path,
        OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE,
        NULL, NULL);

    status = IoCreateFileEx(
        &file_handle,
        DELETE | SYNCHRONIZE,
        &obj_attr,
        &io_status,
        NULL,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_DELETE,
        FILE_SUPERSEDE,
        FILE_NON_DIRECTORY_FILE | FILE_DELETE_ON_CLOSE,
        NULL,
        0,
        CreateFileTypeNone,
        NULL,
        IO_IGNORE_SHARE_ACCESS_CHECK,
        NULL
    );

    if (!NT_SUCCESS(status)) {
        RtlFreeUnicodeString(&unicode_path);
        return;
    }

    //
    // Step 3: get file object, clear image section, flush, delete
    //
    PFILE_OBJECT file_object = NULL;
    status = ObReferenceObjectByHandleWithTag(
        file_handle,
        DELETE | SYNCHRONIZE,
        *IoFileObjectType,
        KernelMode,
        'ptIx',
        (PVOID*)&file_object,
        NULL
    );

    if (!NT_SUCCESS(status)) {
        ObCloseHandle(file_handle, KernelMode);
        RtlFreeUnicodeString(&unicode_path);
        return;
    }

    //
    // Null out ImageSectionObject so the system thinks
    // no image mapping exists for this file.
    //
    PSECTION_OBJECT_POINTERS section = file_object->SectionObjectPointer;
    section->ImageSectionObject = NULL;

    BOOLEAN flushed = MmFlushImageSection(section, MmFlushForDelete);

    ObfDereferenceObject(file_object);
    ObCloseHandle(file_handle, KernelMode);

    if (flushed) {
        ZwDeleteFile(&obj_attr);
    }

    RtlFreeUnicodeString(&unicode_path);
}

// 
// handle_read - MmCopyVirtualMemory from target into caller's buffer
// 

static void handle_read(
    PEPROCESS caller_process,
    PEPROCESS target_process,
    struct driver_request_t* req)
{
    if (!req->address || !req->buffer)
        return;

    SIZE_T bytes_copied = 0;

    MmCopyVirtualMemory(
        target_process,
        (PVOID)req->address,
        caller_process,
        (PVOID)req->buffer,
        (SIZE_T)req->size,
        KernelMode,
        &bytes_copied
    );
}

// 
// handle_write - MmCopyVirtualMemory from caller's buffer into target
// 

static void handle_write(
    PEPROCESS caller_process,
    PEPROCESS target_process,
    struct driver_request_t* req)
{
    if (!req->address || !req->buffer)
        return;

    SIZE_T bytes_copied = 0;

    MmCopyVirtualMemory(
        caller_process,
        (PVOID)req->buffer,
        target_process,
        (PVOID)req->address,
        (SIZE_T)req->size,
        KernelMode,
        &bytes_copied
    );
}

// 
// handle_get_module_base_simple - PsGetProcessSectionBaseAddress path
// 

static void handle_get_module_base_simple(
    PEPROCESS caller_process,
    PEPROCESS target_process,
    struct driver_request_t* req)
{
    PVOID section_base = PsGetProcessSectionBaseAddress(target_process);

    module_base_response response = { 0 };
    response.base_addr = (UINT64)section_base;

    PVOID output = req->output_buffer;
    KAPC_STATE apc_state;
    BOOLEAN need_detach = FALSE;

    if (caller_process != IoGetCurrentProcess()) {
        KeStackAttachProcess(caller_process, &apc_state);
        need_detach = TRUE;
    }

    RtlCopyMemory(output, &response, sizeof(response));

    if (need_detach)
        KeUnstackDetachProcess(&apc_state);
}

// 
// handle_get_module_base_peb_walk - walk target PEB's LDR list
// 

static void handle_get_module_base_peb_walk(
    PEPROCESS caller_process,
    PEPROCESS target_process,
    struct driver_request_t* req)
{
    //
    // Convert the module name BEFORE attaching to the target process.
    // req->module_name is a usermode pointer in the caller's address space;
    // after KeStackAttachProcess(target) it would no longer be accessible.
    //
    ANSI_STRING ansi_name;
    UNICODE_STRING unicode_name;
    RtlInitAnsiString(&ansi_name, req->module_name);

    if (!NT_SUCCESS(RtlAnsiStringToUnicodeString(&unicode_name, &ansi_name, TRUE)))
        return;

    KAPC_STATE apc_state;

    KeStackAttachProcess(target_process, &apc_state);

    PPEB_FULL peb = (PPEB_FULL)PsGetProcessPeb(target_process);
    if (!peb || !peb->Ldr) {
        KeUnstackDetachProcess(&apc_state);
        RtlFreeUnicodeString(&unicode_name);
        return;
    }

    //
    // Walk InLoadOrderModuleList
    //
    PLIST_ENTRY head = &peb->Ldr->InLoadOrderModuleList;
    PLIST_ENTRY current = head->Flink;
    PVOID found_base = NULL;

    while (current != head)
    {
        PLDR_DATA_TABLE_ENTRY_FULL entry = CONTAINING_RECORD(
            current, LDR_DATA_TABLE_ENTRY_FULL, InLoadOrderLinks);

        if (RtlCompareUnicodeString(&entry->BaseDllName, &unicode_name, TRUE) == 0)
        {
            found_base = entry->DllBase;
            break;
        }

        current = current->Flink;
    }

    KeUnstackDetachProcess(&apc_state);
    RtlFreeUnicodeString(&unicode_name);

    if (!found_base)
        return;

    module_base_response response = { 0 };
    response.base_addr = (UINT64)found_base;

    PVOID output = req->output_buffer;
    KAPC_STATE apc_state2;
    BOOLEAN need_detach = FALSE;

    if (caller_process != IoGetCurrentProcess()) {
        KeStackAttachProcess(caller_process, &apc_state2);
        need_detach = TRUE;
    }

    RtlCopyMemory(output, &response, sizeof(response));

    if (need_detach)
        KeUnstackDetachProcess(&apc_state2);
}

// 
// handle_get_module_base - dispatch simple vs PEB walk
// 

static void handle_get_module_base(
    PEPROCESS caller_process,
    PEPROCESS target_process,
    struct driver_request_t* req)
{
    PKLDR_DATA_TABLE_ENTRY be_entry = find_module_by_name(L"battleye.sys");

    if (!be_entry)
        handle_get_module_base_simple(caller_process, target_process, req);
    else
        handle_get_module_base_peb_walk(caller_process, target_process, req);
}

// 
// registry_callback - core dispatch, registered via CmRegisterCallback
// 

static NTSTATUS registry_callback(
    PVOID callback_context,
    PVOID argument1,
    PVOID argument2)
{
    UNREFERENCED_PARAMETER(callback_context);

    REG_NOTIFY_CLASS notify_class = (REG_NOTIFY_CLASS)(ULONG_PTR)argument1;
    PREG_SET_VALUE_KEY_INFORMATION info = (PREG_SET_VALUE_KEY_INFORMATION)argument2;

    //
    // Only handle pre-set-value notifications with sufficient data.
    //
    if (notify_class != RegNtPreSetValueKey)
        return STATUS_SUCCESS;

    if (info->DataSize < sizeof(struct driver_request_t))
        return STATUS_SUCCESS;

    struct driver_request_t* req = (struct driver_request_t*)info->Data;

    if (req->magic != DRIVER_MAGIC)
        return STATUS_SUCCESS;

    // 
    // Self-delete the driver file from disk
    // 
    self_delete_file(req->driver_path);

    // 
    // Look up source and target processes
    // 
    PEPROCESS caller_process = NULL;
    PEPROCESS target_process = NULL;
    BOOLEAN caller_valid = FALSE;
    BOOLEAN target_valid = FALSE;

    if (NT_SUCCESS(PsLookupProcessByProcessId(req->caller_pid, &caller_process)))
        caller_valid = TRUE;

    if (NT_SUCCESS(PsLookupProcessByProcessId(req->target_pid, &target_process)))
        target_valid = TRUE;

    // 
    // Dispatch based on operation code
    // 
    if (caller_valid && target_valid)
    {
        switch (req->operation)
        {
        case OP_READ:
            handle_read(caller_process, target_process, req);
            break;

        case OP_WRITE:
            handle_write(caller_process, target_process, req);
            break;

        case OP_GET_MODULE_BASE:
            handle_get_module_base(caller_process, target_process, req);
            break;
        }
    }

    // 
    // Cleanup
    // 
    if (target_process)
        ObfDereferenceObject(target_process);
    if (caller_process)
        ObfDereferenceObject(caller_process);

    //
    // Return STATUS_ALERTED (0x101) for valid requests.
    //
    return 0x101;
}

// 
// DriverEntry - INIT section, discarded after boot
// 

NTSTATUS DriverEntry(
    PDRIVER_OBJECT  driver_object,
    PUNICODE_STRING registry_path)
{
    UNREFERENCED_PARAMETER(driver_object);
    UNREFERENCED_PARAMETER(registry_path);

    //
    // Sanity: verify loaded module list is populated
    //
    PLIST_ENTRY first_entry = ((PLIST_ENTRY)PsLoadedModuleList)->Flink;
    PKLDR_DATA_TABLE_ENTRY first_module = (PKLDR_DATA_TABLE_ENTRY)first_entry;
    if (!first_module->dll_base)
        return STATUS_UNSUCCESSFUL;

    //
    // Anti-cheat presence check
    //

    if (find_module_by_name(L"easyanticheat.sys"))
        return STATUS_UNSUCCESSFUL;

    if (find_module_by_name(L"battleye.sys"))
        return STATUS_UNSUCCESSFUL;

    //
    // Find a "jmp rcx" gadget in a system driver
    //

    //
    // Their strategy: scan well-known system drivers' PAGE sections
    // for FF E1 (jmp rcx). Register this as the callback address
    // so enumeration tools see a legitimate system driver address.
    //
    // CmRegisterCallback(gadget_addr, our_real_callback, &cookie)
    //   -> kernel calls gadget(our_real_callback, notify_class, info)
    //   -> jmp rcx transfers to our_real_callback
    //

    PCWSTR target_drivers[] = {
        L"ndis.sys",
        L"ntfs.sys",
        L"tcpip.sys",
        L"fltmgr.sys",
        L"dxgkrnl.sys",
    };

    for (int i = 0; i < 5; i++)
    {
        PKLDR_DATA_TABLE_ENTRY module = find_module_by_name(target_drivers[i]);
        if (!module)
            continue;

        PVOID base = module->dll_base;

        PIMAGE_NT_HEADERS nt_headers = RtlImageNtHeader(base);
        if (!nt_headers)
            continue;

        PIMAGE_SECTION_HEADER section = IMAGE_FIRST_SECTION(nt_headers);
        USHORT num_sections = nt_headers->FileHeader.NumberOfSections;

        for (USHORT s = 0; s < num_sections; s++, section++)
        {
            if (!section->VirtualAddress || !section->SizeOfRawData)
                continue;

            if (_stricmp((const char*)section->Name, "PAGE") != 0)
                continue;

            //
            // Scan for FF E1 (jmp rcx)
            //
            PUCHAR scan_start = (PUCHAR)base + section->VirtualAddress;
            PUCHAR scan_end   = scan_start + section->SizeOfRawData - 1;

            if (scan_start >= scan_end)
                continue;

            for (PUCHAR ptr = scan_start; ptr < scan_end; ptr++)
            {
                if (*(USHORT*)ptr == 0xE1FF)
                {
                    LARGE_INTEGER cookie = { 0 };

                    NTSTATUS status = CmRegisterCallback(
                        (PEX_CALLBACK_FUNCTION)ptr,
                        (PVOID)registry_callback,
                        &cookie
                    );

                    //
                    // Original checks != STATUS_UNSUCCESSFUL rather
                    // than NT_SUCCESS(). Preserving that quirk.
                    //
                    if (status != STATUS_UNSUCCESSFUL)
                        return STATUS_SUCCESS;
                }
            }
        }
    }

    return STATUS_UNSUCCESSFUL;
}

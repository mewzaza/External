#
# FindWDK.cmake - Locate the Windows Driver Kit and provide wdk_add_driver()
#
# Sets:
#   WDK_FOUND       - TRUE if WDK was found
#   WDK_ROOT        - Root directory of the WDK
#   WDK_VERSION     - WDK version string
#   WDK_LIB_DIR     - Path to kernel-mode libraries
#   WDK_INC_DIRS    - Include directories for kernel-mode builds
#

if(WDK_FOUND)
    return()
endif()

#
# Search the standard WDK install locations
#
set(_wdk_search_paths
    "C:/Program Files (x86)/Windows Kits/10"
    "C:/Program Files/Windows Kits/10"
    "$ENV{WDKContentRoot}"
)

foreach(_path ${_wdk_search_paths})
    if(EXISTS "${_path}/Include")
        set(WDK_ROOT "${_path}")
        break()
    endif()
endforeach()

if(NOT WDK_ROOT)
    message(WARNING "FindWDK: Windows Driver Kit not found. Set WDK_ROOT manually.")
    set(WDK_FOUND FALSE)
    return()
endif()

#
# Pick the newest installed version
#
file(GLOB _wdk_versions RELATIVE "${WDK_ROOT}/Include" "${WDK_ROOT}/Include/*")
list(SORT _wdk_versions)
list(REVERSE _wdk_versions)

foreach(_ver ${_wdk_versions})
    if(EXISTS "${WDK_ROOT}/Include/${_ver}/km")
        set(WDK_VERSION "${_ver}")
        break()
    endif()
endforeach()

if(NOT WDK_VERSION)
    message(WARNING "FindWDK: No valid WDK version found under ${WDK_ROOT}/Include")
    set(WDK_FOUND FALSE)
    return()
endif()

set(WDK_INC_DIRS
    "${WDK_ROOT}/Include/${WDK_VERSION}/km"
    "${WDK_ROOT}/Include/${WDK_VERSION}/km/crt"
    "${WDK_ROOT}/Include/${WDK_VERSION}/shared"
    "${WDK_ROOT}/Include/${WDK_VERSION}/ucrt"
)

set(WDK_LIB_DIR "${WDK_ROOT}/Lib/${WDK_VERSION}/km/x64")

set(WDK_FOUND TRUE)
message(STATUS "FindWDK: Found WDK ${WDK_VERSION} at ${WDK_ROOT}")

#
# wdk_add_driver(<name> <sources...>)
#
# Creates a kernel-mode driver target with WDK include paths,
# link libraries, and proper compiler/linker flags.
#
function(wdk_add_driver _target)
    add_library(${_target} SHARED ${ARGN})

    set_target_properties(${_target} PROPERTIES
        SUFFIX ".sys"
        OUTPUT_NAME "${_target}"
    )

    target_include_directories(${_target} SYSTEM PRIVATE ${WDK_INC_DIRS})

    target_compile_definitions(${_target} PRIVATE
        _AMD64_
        _WIN64
        DEPRECATE_DDK_FUNCTIONS=1
    )

    #
    # Kernel mode compile flags:
    #   /kernel  - enable kernel-mode semantics
    #   /GS-     - disable buffer security checks (common for tiny drivers)
    #   /W4      - warning level 4
    #   /Zp8     - 8-byte struct packing default
    #   /Gz      - __stdcall default (x64 ignores this but keeps consistency)
    #   /GR-     - no RTTI
    #   /Gy      - function-level linking
    #   /Oi      - intrinsics
    #
    target_compile_options(${_target} PRIVATE
        /kernel
        /GS-
        /W4
        /Zp8
        /GR-
        /Gy
        /Oi
        /O2
        /TC
    )

    #
    # Kernel mode linker flags:
    #   /DRIVER           - mark as driver image
    #   /SUBSYSTEM:NATIVE - native subsystem
    #   /ENTRY:DriverEntry - entry point
    #   /NODEFAULTLIB     - no CRT libs
    #   /MANIFEST:NO      - no manifest
    #
    target_link_options(${_target} PRIVATE
        /DRIVER
        /SUBSYSTEM:NATIVE
        /ENTRY:DriverEntry
        /NODEFAULTLIB
        /MANIFEST:NO
        /MERGE:.rdata=.text
        /INTEGRITYCHECK
        /SECTION:.text,EWRP
    )

    #
    # Link against ntoskrnl and HAL
    #
    target_link_libraries(${_target} PRIVATE
        "${WDK_LIB_DIR}/ntoskrnl.lib"
        "${WDK_LIB_DIR}/hal.lib"
        "${WDK_LIB_DIR}/wmilib.lib"
        "${WDK_LIB_DIR}/BufferOverflowK.lib"
    )
endfunction()

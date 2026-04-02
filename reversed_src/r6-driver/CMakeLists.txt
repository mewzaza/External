cmake_minimum_required(VERSION 3.20)
project(r6-driver LANGUAGES C)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../cmake")
find_package(WDK REQUIRED)

if(NOT WDK_FOUND)
    message(FATAL_ERROR "WDK not found -- cannot build kernel driver")
endif()

wdk_add_driver(${PROJECT_NAME}
    src/driver.c
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/inc
)

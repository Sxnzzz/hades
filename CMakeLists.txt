cmake_minimum_required(VERSION 3.16)

project(hades LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)

pkg_check_modules(
    WLROOTS
    REQUIRED
    IMPORTED_TARGET
    wlroots-0.20
)

pkg_check_modules(
    WAYLAND_SERVER
    REQUIRED
    IMPORTED_TARGET
    wayland-server
)

add_executable(
    hades
    src/main.cpp
    src/wlroots_backend.c
)

target_link_libraries(
    hades
    PRIVATE
    PkgConfig::WLROOTS
    PkgConfig::WAYLAND_SERVER
)

#
# wlroots headers refuse to compile without this.
#
# Only the C translation unit includes them: the headers use
# C99 static array parameters and cannot be parsed as C++.
#
set_source_files_properties(
    src/wlroots_backend.c
    PROPERTIES
    COMPILE_DEFINITIONS
    WLR_USE_UNSTABLE
)

target_compile_options(
    hades
    PRIVATE
    -Wall
    -Wextra
)

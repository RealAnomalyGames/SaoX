cmake_minimum_required(VERSION 3.20)

project(Sao1X
    VERSION 0.4.0
    DESCRIPTION "Sao-1X Game Development Framework"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)

pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
pkg_check_modules(SDL3_IMAGE REQUIRED IMPORTED_TARGET sdl3-image)
pkg_check_modules(SDL3_MIXER REQUIRED IMPORTED_TARGET sdl3-mixer)
pkg_check_modules(LUA54 REQUIRED IMPORTED_TARGET lua5.4)

add_executable(sao1x
    src/main.cpp
    src/engine.cpp
    src/lua_runtime.cpp
)

if(MINGW)
    target_link_options(sao1x PRIVATE
        -mconsole
    )
endif()

if(WIN32)
    set_target_properties(sao1x PROPERTIES
        WIN32_EXECUTABLE FALSE
    )
endif()

target_include_directories(sao1x PRIVATE
    src
)

target_link_libraries(sao1x PRIVATE
    PkgConfig::SDL3
    PkgConfig::SDL3_IMAGE
    PkgConfig::SDL3_MIXER
    PkgConfig::LUA54
)

target_compile_definitions(sao1x PRIVATE
    SAO1X_VERSION="${PROJECT_VERSION}"
)

if(MINGW)
    target_compile_options(sao1x PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

set_target_properties(sao1x PROPERTIES
    OUTPUT_NAME "sao1x"
)

message(STATUS "Configuring Sao-1X")
message(STATUS "Version: ${PROJECT_VERSION}")
message(STATUS "C++ Standard: C++17")
message(STATUS "SDL: 3")
message(STATUS "SDL3_image: enabled")
message(STATUS "SDL3_mixer: enabled")
message(STATUS "Lua: 5.4")
message(STATUS "Export target: Windows 64-bit Modern")

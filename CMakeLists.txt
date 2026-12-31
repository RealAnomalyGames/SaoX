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

set(SAO1X_ENGINE_SOURCES
    src/engine.cpp
    src/lua_runtime.cpp
)

# Development framework: console application.
add_executable(sao1x
    src/main.cpp
    ${SAO1X_ENGINE_SOURCES}
)

# Standalone game player: Windows GUI application.
add_executable(sao1x-player WIN32
    src/game_main.cpp
    ${SAO1X_ENGINE_SOURCES}
)

foreach(target sao1x sao1x-player)
    target_include_directories(${target} PRIVATE
        src
    )

    target_link_libraries(${target} PRIVATE
        PkgConfig::SDL3
        PkgConfig::SDL3_IMAGE
        PkgConfig::SDL3_MIXER
        PkgConfig::LUA54
    )

    target_compile_definitions(${target} PRIVATE
        SAO1X_VERSION="${PROJECT_VERSION}"
    )

    if(MINGW)
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()
endforeach()

if(MINGW)
    target_link_options(sao1x PRIVATE -mconsole)
    target_link_options(sao1x-player PRIVATE -mwindows)
endif()

set_target_properties(sao1x PROPERTIES
    OUTPUT_NAME "sao1x"
    WIN32_EXECUTABLE FALSE
)

set_target_properties(sao1x-player PROPERTIES
    OUTPUT_NAME "sao1x-player"
    WIN32_EXECUTABLE TRUE
)

message(STATUS "Configuring Sao-1X")
message(STATUS "Version: ${PROJECT_VERSION}")
message(STATUS "C++ Standard: C++17")
message(STATUS "SDL: 3")
message(STATUS "SDL3_image: enabled")
message(STATUS "SDL3_mixer: enabled")
message(STATUS "Lua: 5.4")
message(STATUS "Development executable: Console")
message(STATUS "Game player executable: Windows GUI")

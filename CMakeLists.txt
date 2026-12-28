cmake_minimum_required(VERSION 3.20)

project(SaoX VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "Sao-1X M1 currently supports Windows only.")
endif()

add_library(sao_runtime
    src/sao.cpp
)

target_link_libraries(sao_runtime
    PUBLIC
        user32
)

target_include_directories(sao_runtime
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(sao_runtime
    PRIVATE
        UNICODE
        _UNICODE
)

add_executable(saox_compiler
    compiler/main.cpp
    compiler/lexer.cpp
    compiler/parser.cpp
)

target_include_directories(saox_compiler
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/compiler
)

add_executable(first_game
    examples/FirstGame/main.cpp
)

target_link_libraries(first_game
    PRIVATE sao_runtime
)

target_compile_definitions(first_game
    PRIVATE
        UNICODE
        _UNICODE
)

if(MSVC)
    target_compile_options(sao_runtime PRIVATE /W4 /permissive-)
    target_compile_options(saox_compiler PRIVATE /W4 /permissive-)
    target_compile_options(first_game PRIVATE /W4 /permissive-)
else()
    target_compile_options(sao_runtime PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(saox_compiler PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(first_game PRIVATE -Wall -Wextra -Wpedantic)
endif()

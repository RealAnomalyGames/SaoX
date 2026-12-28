cmake_minimum_required(VERSION 3.20)

project(SaoX VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "Sao-1X currently supports Windows only.")
endif()

# Framework
add_library(sao STATIC
    src/sao.cpp
)

target_include_directories(sao PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(sao PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

target_link_libraries(sao PUBLIC
    user32
    gdi32
)

# SaoX compiler
add_executable(saox_compiler
    compiler/main.cpp
    compiler/lexer.cpp
    compiler/parser.cpp
)

target_include_directories(saox_compiler PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/compiler
)

# Example game
add_executable(FirstGame
    examples/FirstGame/main.cpp
)

target_link_libraries(FirstGame PRIVATE sao)

# Output executables to the standard configuration directory.
set_target_properties(saox_compiler FirstGame PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

foreach(CONFIG Debug Release RelWithDebInfo MinSizeRel)
    set_target_properties(saox_compiler FirstGame PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${CONFIG} "${CMAKE_BINARY_DIR}/bin/${CONFIG}"
    )
endforeach()

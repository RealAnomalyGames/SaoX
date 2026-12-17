cmake_minimum_required(VERSION 3.20)

project(Sao1X
    VERSION 1.0.0
    DESCRIPTION "Sao-1X Game Framework"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "Sao-1X currently supports Windows only.")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Sao-1X requires a 64-bit build.")
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY
    "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)

add_executable(sao1x
    src/main.cpp
    src/core/core.cpp
)

target_include_directories(sao1x PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(sao1x PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0602
    WINVER=0x0602
)

if(MSVC)
    target_compile_options(sao1x PRIVATE
        /W4
        /permissive-
        /EHsc
    )
endif()

set_target_properties(sao1x PROPERTIES
    OUTPUT_NAME "sao1x"
)

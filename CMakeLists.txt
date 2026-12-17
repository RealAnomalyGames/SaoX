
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

add_executable(sao1x
    src/main.cpp
    src/application.cpp
    src/core.cpp
)

target_include_directories(sao1x PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_definitions(sao1x PRIVATE
    WINVER=0x0602
    _WIN32_WINNT=0x0602
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

if(MSVC)
    target_compile_options(sao1x PRIVATE
        /W4
        /permissive-
    )
else()
    target_compile_options(sao1x PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

install(TARGETS sao1x
    RUNTIME DESTINATION .
)

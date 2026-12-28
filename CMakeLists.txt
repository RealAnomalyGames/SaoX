cmake_minimum_required(VERSION 3.20)

project(SaoX
    VERSION 1.0.0
    DESCRIPTION "Sao-1X Game Development Framework"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "SaoX currently supports Windows only.")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "SaoX requires a 64-bit compiler.")
endif()

add_library(SaoXEngine STATIC
    engine/src/Engine.cpp
    engine/src/Project.cpp
    engine/src/Window.cpp
    engine/src/SXLanguage.cpp
)

target_include_directories(SaoXEngine PUBLIC
    engine/include
)

target_compile_definitions(SaoXEngine PUBLIC
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

target_link_libraries(SaoXEngine PUBLIC
    user32
    gdi32
)

add_executable(SaoX
    app/main.cpp
)

target_link_libraries(SaoX PRIVATE SaoXEngine)

include(CTest)

if(BUILD_TESTING)
    add_executable(SaoXTests
        tests/main.cpp
    )

    target_link_libraries(SaoXTests PRIVATE SaoXEngine)

    add_test(NAME SaoXTests COMMAND SaoXTests)
endif()

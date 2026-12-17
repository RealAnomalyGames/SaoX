
cmake_minimum_required(VERSION 3.20)

project(Sao1X
    VERSION 1.0.0
    DESCRIPTION "Sao-1X Game Framework"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "Sao-1X currently supports Windows only.")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Sao-1X requires Windows x64.")
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY
    "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)

include(FetchContent)

FetchContent_Declare(
    miniz
    GIT_REPOSITORY https://github.com/richgel999/miniz.git
    GIT_TAG 3.1.0
    GIT_SHALLOW TRUE
)

FetchContent_GetProperties(miniz)

if(NOT miniz_POPULATED)
    FetchContent_Populate(miniz)
endif()

add_library(sao_miniz STATIC
    ${miniz_SOURCE_DIR}/miniz.c
    ${miniz_SOURCE_DIR}/miniz_tdef.c
    ${miniz_SOURCE_DIR}/miniz_tinfl.c
    ${miniz_SOURCE_DIR}/miniz_zip.c
)

target_include_directories(sao_miniz PUBLIC
    ${miniz_SOURCE_DIR}
)

add_executable(sao1x
    src/main.cpp
    src/core/core.cpp
    src/project/project_config.cpp
    src/project/project_loader.cpp
    src/project/project_validator.cpp
)

target_include_directories(sao1x PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(sao1x PRIVATE sao_miniz)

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

add_custom_command(TARGET sao1x POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${miniz_SOURCE_DIR}/LICENSE"
        "$<TARGET_FILE_DIR:sao1x>/THIRD_PARTY_LICENSES-miniz.txt"
)

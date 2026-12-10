cmake_minimum_required(VERSION 3.25)

project(DynamicCubesRenderer
    VERSION 1.0.0
    DESCRIPTION "CPU software renderer for rotating 3D cubes in a terminal"
    LANGUAGES CXX)

include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(DCR_BUILD_BENCHMARKS "Build the reproducible benchmark suite" OFF)
option(DCR_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer where supported" OFF)
option(DCR_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

find_package(Threads REQUIRED)

set(DCR_RENDERER_SOURCES
    src/math/mat.cpp
    src/geometry/primitives.cpp
    src/scene/camera.cpp
    src/scene/scene.cpp
    src/scene/scenes.cpp
    src/rendering/render_mode.cpp
    src/rendering/lighting.cpp
    src/rendering/framebuffer.cpp
    src/rendering/clipping.cpp
    src/rendering/rasterizer.cpp
    src/rendering/renderer.cpp
    src/terminal/keys.cpp
    src/terminal/frame_clock.cpp
    src/terminal/frame_composer.cpp
    src/app/cli.cpp
    src/app/benchmark.cpp
    src/app/application.cpp)

if(WIN32)
    list(APPEND DCR_RENDERER_SOURCES src/terminal/windows/terminal_windows.cpp)
else()
    list(APPEND DCR_RENDERER_SOURCES src/terminal/posix/terminal_posix.cpp)
endif()

function(dcr_apply_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
        if(DCR_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
            -Wconversion
            -Wsign-conversion
            -Wdouble-promotion)
        if(DCR_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

function(dcr_apply_sanitizers target)
    if(NOT DCR_ENABLE_SANITIZERS)
        return()
    endif()
    if(MSVC)
        target_compile_options(${target} PRIVATE /fsanitize=address)
        target_link_options(${target} PRIVATE /INCREMENTAL:NO)
    else()
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endfunction()

add_library(dcr_core STATIC ${DCR_RENDERER_SOURCES})
target_include_directories(dcr_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(dcr_core PUBLIC Threads::Threads)
if(WIN32)
    target_compile_definitions(dcr_core PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
endif()
dcr_apply_warnings(dcr_core)
dcr_apply_sanitizers(dcr_core)

add_executable(dynamic-cubes-renderer src/main.cpp)
target_link_libraries(dynamic-cubes-renderer PRIVATE dcr_core)
dcr_apply_warnings(dynamic-cubes-renderer)
dcr_apply_sanitizers(dynamic-cubes-renderer)

if(BUILD_TESTING)
    add_executable(dcr_tests_math tests/test_math.cpp)
    add_executable(dcr_tests_rendering tests/test_rendering.cpp)
    add_executable(dcr_tests_app tests/test_app.cpp)
    foreach(test_target IN ITEMS dcr_tests_math dcr_tests_rendering dcr_tests_app)
        target_sources(${test_target} PRIVATE tests/test_harness.hpp)
        target_link_libraries(${test_target} PRIVATE dcr_core)
        dcr_apply_warnings(${test_target})
        dcr_apply_sanitizers(${test_target})
    endforeach()

    add_test(NAME math COMMAND dcr_tests_math)
    add_test(NAME rendering COMMAND dcr_tests_rendering)
    add_test(NAME application COMMAND dcr_tests_app)
    add_test(NAME headless_plain
        COMMAND ${CMAKE_COMMAND}
            "-DPROGRAM=$<TARGET_FILE:dynamic-cubes-renderer>"
            "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/headless-plain.txt"
            "-DMODE=ascii"
            "-DEXPECT_ANSI=OFF"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/headless_smoke.cmake")
    add_test(NAME headless_ansi
        COMMAND ${CMAKE_COMMAND}
            "-DPROGRAM=$<TARGET_FILE:dynamic-cubes-renderer>"
            "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/headless-color.ansi"
            "-DMODE=ansi"
            "-DEXPECT_ANSI=ON"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/headless_smoke.cmake")
    set_tests_properties(math rendering application headless_plain headless_ansi PROPERTIES TIMEOUT 30)
endif()

if(DCR_BUILD_BENCHMARKS)
    add_executable(dcr_benchmarks benchmarks/benchmark.cpp)
    target_link_libraries(dcr_benchmarks PRIVATE dcr_core)
    dcr_apply_warnings(dcr_benchmarks)
    dcr_apply_sanitizers(dcr_benchmarks)
endif()

install(TARGETS dynamic-cubes-renderer RUNTIME DESTINATION bin)
install(FILES README.md README.ru.md DESTINATION share/doc/dynamic-cubes-renderer)

cmake_minimum_required(VERSION 3.20)

# Совместимость подпроектов raylib 5.5 с CMake 4.x и статический CRT для MSVC
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "" FORCE)

project(DataflowFactory VERSION 1.2.0 LANGUAGES C CXX)

set(DATAFLOW_BUILD_VERSION "" CACHE STRING "Override embedded app version")
if (DATAFLOW_BUILD_VERSION STREQUAL "")
    set(DATAFLOW_APP_VERSION "${PROJECT_VERSION}")
else()
    set(DATAFLOW_APP_VERSION "${DATAFLOW_BUILD_VERSION}")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(CUSTOMIZE_BUILD OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    raylib
    URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(raylib)

add_executable(DataflowFactory
    src/main.cpp
    src/font_ui.cpp
    src/sprites.cpp
    src/world.cpp
    src/levels.cpp
    src/freeplay.cpp
    src/progress.cpp
    src/settings.cpp
    src/chat.cpp
    src/game.cpp
    src/hud.cpp
    src/screens.cpp
    src/win_console.cpp
    src/updater.cpp
)

set_target_properties(DataflowFactory PROPERTIES WIN32_EXECUTABLE ON)

target_include_directories(DataflowFactory PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(DataflowFactory PRIVATE DATAFLOW_VERSION="${DATAFLOW_APP_VERSION}")
target_link_libraries(DataflowFactory PRIVATE raylib)

if (WIN32)
    target_sources(DataflowFactory PRIVATE assets/app.rc)
    target_link_libraries(DataflowFactory PRIVATE winhttp)
endif()

if (MINGW)
    target_compile_options(DataflowFactory PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
    target_link_options(DataflowFactory PRIVATE -static -static-libgcc -static-libstdc++)
elseif (MSVC)
    target_compile_options(DataflowFactory PRIVATE /W3 /utf-8)
    target_link_options(DataflowFactory PRIVATE /ENTRY:mainCRTStartup)
endif()

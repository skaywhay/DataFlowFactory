cmake_minimum_required(VERSION 3.20)

# Совместимость подпроектов raylib 5.5 с CMake 4.x
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)

project(DataflowFactory VERSION 1.0.0 LANGUAGES C CXX)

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
    src/progress.cpp
    src/settings.cpp
    src/chat.cpp
    src/game.cpp
    src/hud.cpp
    src/screens.cpp
    src/win_console.cpp
)

set_target_properties(DataflowFactory PROPERTIES WIN32_EXECUTABLE ON)

target_include_directories(DataflowFactory PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(DataflowFactory PRIVATE raylib)

if (MINGW)
    target_compile_options(DataflowFactory PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
    target_link_options(DataflowFactory PRIVATE -static -static-libgcc -static-libstdc++)
elseif (MSVC)
    target_compile_options(DataflowFactory PRIVATE /W3 /utf-8)
endif()

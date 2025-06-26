cmake_minimum_required(VERSION 3.10)
project(MolVisualizer)

set(CMAKE_CXX_STANDARD 17)

# Optional: Enable warnings
add_compile_options(-Wall -Wextra -Wno-missing-field-initializers)

# Add raylib (assume it's installed via system package or submodule)
find_package(raylib REQUIRED)

# Source files
set(SOURCES
    main.cpp
    thirdparty/rlImGui.cpp
    thirdparty/imgui.cpp
    thirdparty/imgui_draw.cpp
    thirdparty/imgui_tables.cpp
    thirdparty/imgui_widgets.cpp
    thirdparty/imgui_demo.cpp

    loader.cpp
    main_menu.cpp
)

# Include dirs
include_directories(
    # TODO: include raylib src file
    thirdparty        # For rlImGui + imgui headers
)

add_executable(MolVisualizer ${SOURCES})
target_link_libraries(MolVisualizer raylib)

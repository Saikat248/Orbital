cmake_minimum_required(VERSION 3.10)
project(Orbital)

set(CMAKE_CXX_STANDARD 11)

# Optional: Enable warnings
add_compile_options(-Wall -Wextra -Wno-missing-field-initializers)
# Set release flags
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3 -DNDEBUG")

# Add raylib (assume it's installed via system package or submodule)
#find_package(raylib REQUIRED)
# Dependencies
include(FetchContent)
set(RAYLIB_VERSION 5.5)
FetchContent_Declare(
        raylib
        URL https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        FIND_PACKAGE_ARGS ${RAYLIB_VERSION}
)
set(RAYLIB_BUILD_EXAMPLES OFF CACHE INTERNAL "")
FetchContent_MakeAvailable(raylib)


# Source files
set(SOURCES
    main.cpp
#    gui/ui.cpp
    windows/DefaultViewWindow.h
    rendering/BallAndStickRender.cpp
    rendering/ShaderAssets.h
    MouseControl.cpp
    Measurement.cpp
    thirdparty/rlImGui.cpp
    thirdparty/imgui.cpp
    thirdparty/imgui_draw.cpp
    thirdparty/imgui_tables.cpp
    thirdparty/imgui_widgets.cpp
    thirdparty/imgui_demo.cpp
    thirdparty/implot.cpp
    thirdparty/implot_items.cpp

    loader.cpp
    main_menu.cpp
#        atomic_data.h
)

# Include dirs
include_directories(
    # TODO: include raylib src file
    thirdparty        # For rlImGui + imgui headers
)

add_executable(Orbital ${SOURCES})
target_link_libraries(Orbital raylib)

# For macOS
if(APPLE)
    target_link_libraries(${PROJECT_NAME} "-framework IOKit")
    target_link_libraries(${PROJECT_NAME} "-framework Cocoa")
    target_link_libraries(${PROJECT_NAME} "-framework OpenGL")
endif()


cmake_minimum_required(VERSION 3.20)
project(visualizer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(EXECUTABLE_NAME visualizer)

# Try to find raylib automatically
find_package(raylib QUIET)
if (NOT raylib_FOUND)
    message(WARNING "raylib not found via find_package. Falling back to manual configuration.")
    # Manually specify Raylib include and library paths (Homebrew default)
    set(RAYLIB_INCLUDE_DIR /opt/homebrew/Cellar/raylib/5.5/include)
    set(RAYLIB_LIBRARY_DIR /opt/homebrew/Cellar/raylib/5.5/lib)
    include_directories(${RAYLIB_INCLUDE_DIR})
    link_directories(${RAYLIB_LIBRARY_DIR})

    set(RAYLIB_LIBS raylib)
else()
    message(STATUS "Found raylib via find_package")
    include_directories(${raylib_INCLUDE_DIRS})
    set(RAYLIB_LIBS ${raylib_LIBRARIES})
endif()

add_executable(${EXECUTABLE_NAME} main.cpp)

target_link_libraries(${EXECUTABLE_NAME} ${RAYLIB_LIBS}
        "-framework OpenGL"
        "-framework Cocoa"
        "-framework IOKit"
        "-framework CoreVideo"
)


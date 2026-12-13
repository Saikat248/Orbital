cmake_minimum_required(VERSION 3.25)
project(Orbital LANGUAGES C CXX)

add_subdirectory(thirdparty/rayliv_v6.0)

add_library(orbital_core STATIC loader.cpp MoleculeSelection.cpp)
target_include_directories(orbital_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(orbital_core PUBLIC cxx_std_20)

add_library(orbital_render STATIC
    rendering/BallAndStickRender.cpp
    rendering/Geometry.cpp
)
target_link_libraries(orbital_render PUBLIC orbital_core raylib)

add_library(orbital_imgui STATIC
    thirdparty/rlImGui.cpp
    thirdparty/imgui.cpp
    thirdparty/imgui_draw.cpp
    thirdparty/imgui_tables.cpp
    thirdparty/imgui_widgets.cpp
    thirdparty/imgui_demo.cpp
    thirdparty/implot.cpp
    thirdparty/implot_items.cpp
)
target_include_directories(orbital_imgui PUBLIC thirdparty)
target_link_libraries(orbital_imgui PUBLIC raylib)
target_compile_features(orbital_imgui PRIVATE cxx_std_11)

add_executable(Orbital
    main.cpp
    gui/ui.cpp
    windows/OrbViewWindow.cpp
    MouseControl.cpp
    Measurement.cpp
    main_menu.cpp
)
target_link_libraries(Orbital PRIVATE orbital_render orbital_imgui)
file(GENERATE OUTPUT "$<TARGET_FILE_DIR:Orbital>/trj.xyz" INPUT "${CMAKE_CURRENT_SOURCE_DIR}/trj.xyz")
add_custom_command(TARGET Orbital POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/font/Inter-Regular.ttf"
        "$<TARGET_FILE_DIR:Orbital>/Inter-Regular.ttf"
    VERBATIM
)

add_executable(editing_mode EXCLUDE_FROM_ALL testing/editing_mode.cpp)
target_link_libraries(editing_mode PRIVATE raylib)
target_compile_features(editing_mode PRIVATE cxx_std_20)

foreach(target IN ITEMS orbital_core orbital_render Orbital editing_mode)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    target_compile_options(${target} PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wno-missing-field-initializers>
    )
endforeach()

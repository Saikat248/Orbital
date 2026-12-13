cmake_minimum_required(VERSION 3.25)
project(Orbital LANGUAGES C CXX)

add_subdirectory(thirdparty/rayliv_v6.0)

add_library(orbital_core STATIC loader.cpp MoleculeSelection.cpp Measurement.cpp)
target_include_directories(orbital_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(orbital_core PUBLIC cxx_std_20)

add_library(orbital_render STATIC
    rendering/BallAndStickRender.cpp
    rendering/ExportDepthBlur.cpp
    rendering/Geometry.cpp
    rendering/SceneExport.cpp
    rendering/WireframeRenderer.cpp
)
target_link_libraries(orbital_render PUBLIC orbital_core raylib)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS shiny.vs shiny.fs rendering/DepthBlur.fs)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/shiny.vs" orbital_vertex_shader)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/shiny.fs" orbital_fragment_shader)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/rendering/DepthBlur.fs" orbital_depth_blur_shader)
configure_file(rendering/ShinyShaderSource.h.in generated/ShinyShaderSource.h @ONLY)
target_include_directories(orbital_render PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/generated")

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

add_library(orbital_file_dialog STATIC thirdparty/ImGuiFileDialog/ImGuiFileDialog.cpp)
target_link_libraries(orbital_file_dialog PUBLIC orbital_imgui)
target_include_directories(orbital_file_dialog PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(orbital_file_dialog PUBLIC CUSTOM_IMGUIFILEDIALOG_CONFIG="gui/OrbitalFileDialogConfig.h")
target_compile_features(orbital_file_dialog PRIVATE cxx_std_17)
set_target_properties(orbital_file_dialog PROPERTIES CXX_EXTENSIONS OFF)

add_executable(Orbital
    main.cpp
    gui/ui.cpp
    windows/OrbViewWindow.cpp
    MouseControl.cpp
    main_menu.cpp
)
target_link_libraries(Orbital PRIVATE orbital_render orbital_file_dialog)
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

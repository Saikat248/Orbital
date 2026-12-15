cmake_minimum_required(VERSION 3.25)
project(Orbital LANGUAGES C CXX)

option(ORBITAL_BUILD_TESTS "Build native tests" ON)
if(EMSCRIPTEN)
    set(PLATFORM Web CACHE STRING "raylib platform" FORCE)
    set(GRAPHICS GRAPHICS_API_OPENGL_ES3)
    set(BUILD_EXAMPLES OFF CACHE BOOL "Disable raylib examples" FORCE)
    set(BUILD_TESTING OFF CACHE BOOL "Disable native tests" FORCE)
    set(CMAKE_EXECUTABLE_SUFFIX ".html")
endif()

add_subdirectory(thirdparty/rayliv_v6.0)

add_library(orbital_core STATIC
    src/core/MoleculeGeometry.cpp
    src/core/MoleculeSelection.cpp
    src/core/Measurement.cpp
    src/core/OrbitalGrid.cpp
    src/core/VibrationPlayback.cpp
    src/parser/MoleculeParser.cpp
    src/parser/CubeParser.cpp
    src/parser/OrcaOutputParser.cpp
    src/parser/XyzParser.cpp
)
target_include_directories(orbital_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(orbital_core PUBLIC cxx_std_20)

add_library(orbital_render STATIC
    src/rendering/BallAndStickRender.cpp
    src/rendering/CubeOrbitalSurface.cpp
    src/rendering/Geometry.cpp
    src/rendering/SceneExport.cpp
    src/rendering/WireframeRenderer.cpp
)
target_link_libraries(orbital_render PUBLIC orbital_core raylib)
set(orbital_shader_dir "${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${orbital_shader_dir}/shiny.vs" "${orbital_shader_dir}/shiny.fs")
file(READ "${orbital_shader_dir}/shiny.vs" orbital_vertex_shader)
file(READ "${orbital_shader_dir}/shiny.fs" orbital_fragment_shader)
if(EMSCRIPTEN)
    foreach(shader IN ITEMS orbital_vertex_shader orbital_fragment_shader)
        string(REGEX REPLACE "^#version 330" "#version 300 es\nprecision highp float;\nprecision highp int;"
            ${shader} "${${shader}}")
    endforeach()
endif()
configure_file("${orbital_shader_dir}/ShinyShaderSource.h.in" generated/ShinyShaderSource.h @ONLY)
target_include_directories(orbital_render PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/generated")

add_library(orbital_imgui STATIC
    thirdparty/rlImGui.cpp
    thirdparty/imgui.cpp
    thirdparty/imgui_draw.cpp
    thirdparty/imgui_tables.cpp
    thirdparty/imgui_widgets.cpp
    thirdparty/implot.cpp
    thirdparty/implot_items.cpp
)
target_include_directories(orbital_imgui PUBLIC thirdparty)
target_link_libraries(orbital_imgui PUBLIC raylib)
target_compile_features(orbital_imgui PRIVATE cxx_std_11)

add_library(orbital_file_dialog STATIC thirdparty/ImGuiFileDialog/ImGuiFileDialog.cpp)
target_link_libraries(orbital_file_dialog PUBLIC orbital_imgui)
target_include_directories(orbital_file_dialog PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(orbital_file_dialog PUBLIC CUSTOM_IMGUIFILEDIALOG_CONFIG="gui/OrbitalFileDialogConfig.h")
target_compile_features(orbital_file_dialog PRIVATE cxx_std_17)
set_target_properties(orbital_file_dialog PROPERTIES CXX_EXTENSIONS OFF)

add_executable(Orbital
    main.cpp
    src/gui/MoleculeTabs.cpp
    src/gui/ui.cpp
    src/gui/main_menu.cpp
    src/gui/analysis/EnergyConvergencePanel.cpp
    src/gui/analysis/FrequencyPanel.cpp
    src/gui/analysis/IrSpectrumPanel.cpp
    src/gui/analysis/MolecularOrbitalsPanel.cpp
    src/gui/analysis/OccupationPanel.cpp
    src/gui/analysis/VibrationControls.cpp
    src/viewport/OrbViewWindow.cpp
    src/viewport/MouseControl.cpp
)
target_link_libraries(Orbital PRIVATE orbital_render orbital_file_dialog)
set(orbital_font_dir "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/font")
if(EMSCRIPTEN)
    set(orbital_web_shell "${CMAKE_CURRENT_SOURCE_DIR}/assets/web/shell.html")
    set_property(TARGET Orbital APPEND PROPERTY LINK_DEPENDS
        "${orbital_web_shell}" "${orbital_font_dir}/Inter-Regular.ttf" "${orbital_font_dir}/Inter-Bold.ttf")
    target_link_options(Orbital PRIVATE
        "--shell-file=${orbital_web_shell}"
        "--preload-file=${CMAKE_CURRENT_SOURCE_DIR}/trj.xyz@/trj.xyz"
        "--preload-file=${orbital_font_dir}/Inter-Regular.ttf@/Inter-Regular.ttf"
        "--preload-file=${orbital_font_dir}/Inter-Bold.ttf@/Inter-Bold.ttf"
        "-sALLOW_MEMORY_GROWTH=1" "-sMIN_WEBGL_VERSION=2" "-sMAX_WEBGL_VERSION=2" "-sMINIFY_HTML=0"
    )
else()
    file(GENERATE OUTPUT "$<TARGET_FILE_DIR:Orbital>/trj.xyz" INPUT "${CMAKE_CURRENT_SOURCE_DIR}/trj.xyz")
    add_custom_command(TARGET Orbital POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${orbital_font_dir}/Inter-Regular.ttf"
            "${orbital_font_dir}/Inter-Bold.ttf"
            "$<TARGET_FILE_DIR:Orbital>"
        VERBATIM
    )
endif()

add_executable(editing_mode EXCLUDE_FROM_ALL examples/editing_mode.cpp)
target_link_libraries(editing_mode PRIVATE raylib)
target_compile_features(editing_mode PRIVATE cxx_std_20)

foreach(target IN ITEMS orbital_core orbital_render Orbital editing_mode)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    target_compile_options(${target} PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wno-missing-field-initializers>
    )
endforeach()

include(CTest)
if(BUILD_TESTING)
    add_executable(molecule_parser_test tests/molecule_parser.cpp)
    target_link_libraries(molecule_parser_test PRIVATE orbital_core)
    set_target_properties(molecule_parser_test PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME molecule_parser COMMAND molecule_parser_test
        "${CMAKE_CURRENT_SOURCE_DIR}/trj.xyz"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/trajectory.xyz")
    add_executable(vibration_playback_test tests/vibration_playback.cpp)
    target_link_libraries(vibration_playback_test PRIVATE orbital_core)
    set_target_properties(vibration_playback_test PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME vibration_playback COMMAND vibration_playback_test)
endif()

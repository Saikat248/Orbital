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

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(raylib PRIVATE RAYLIB_DESKTOP_APP_ID="org.bitbucket.saikat248.Orbital")
endif()

add_library(orbital_core STATIC
    src/core/AbsorptionSpectrum.cpp
    src/core/AnalysisState.cpp
    src/core/CriticalPoints.cpp
    src/core/DensityField.cpp
    src/core/MoleculeGeometry.cpp
    src/core/MoleculeSelection.cpp
    src/core/NciAnalysis.cpp
    src/core/Measurement.cpp
    src/core/OptimizationInput.cpp
    src/core/OrbitalGrid.cpp
    src/core/VibrationPlayback.cpp
    src/parser/MoleculeParser.cpp
    src/parser/CubeParser.cpp
    src/parser/OrcaOutputParser.cpp
    src/parser/QchemOutputParser.cpp
    src/parser/WfnParser.cpp
    src/parser/XyzParser.cpp
)
target_include_directories(orbital_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(orbital_core PUBLIC cxx_std_20)

add_library(orbital_render STATIC
    src/rendering/BallAndStickRender.cpp
    src/rendering/BatchedMoleculeRenderer.cpp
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
    src/gui/analysis/AnalysisSidebar.cpp
    src/gui/analysis/CriticalPointsPanel.cpp
    src/gui/analysis/NciPanel.cpp
    src/gui/analysis/TrajectoryPanel.cpp
    src/gui/analysis/FrequencyPanel.cpp
    src/gui/analysis/IrSpectrumPanel.cpp
    src/gui/analysis/MolecularOrbitalsPanel.cpp
    src/gui/analysis/OccupationPanel.cpp
    src/gui/analysis/UvVisSpectrumPanel.cpp
    src/gui/analysis/VibrationControls.cpp
    src/viewport/OrbViewWindow.cpp
    src/viewport/MouseControl.cpp
)
target_link_libraries(Orbital PRIVATE orbital_render orbital_file_dialog)
if(NOT EMSCRIPTEN)
    find_package(libssh 0.9 CONFIG QUIET)
    if(TARGET ssh)
        find_package(Threads REQUIRED)
        target_sources(Orbital PRIVATE src/gui/RemoteMoleculePanel.cpp src/platform/SftpSession.cpp)
        target_link_libraries(Orbital PRIVATE ssh Threads::Threads)
        target_compile_definitions(Orbital PRIVATE ORBITAL_HAS_SFTP)
    else()
        message(STATUS "Desktop SFTP is unavailable. Install the libssh development package to enable it.")
    endif()
endif()
set(orbital_font_dir "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/font")
set(orbital_toolbar_source_dir "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon")
find_program(orbital_magick NAMES magick NO_CMAKE_FIND_ROOT_PATH)
if(orbital_magick)
    set(orbital_toolbar_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/toolbar")
else()
    set(orbital_toolbar_dir "${orbital_toolbar_source_dir}")
endif()
set(orbital_toolbar_icons)
foreach(icon IN ITEMS selection rotation label measurement trajectory analysis)
    set(icon_output "${orbital_toolbar_dir}/${icon}.png")
    if(orbital_magick)
        set(icon_source "${orbital_toolbar_source_dir}/${icon}.png")
        # Trim transparent margins before sizing the artwork for the toolbar.
        add_custom_command(OUTPUT "${icon_output}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${orbital_toolbar_dir}"
            COMMAND "${orbital_magick}" "${icon_source}" -bordercolor none -border 1
                "(" +clone -alpha extract -threshold 6% -set option:icon-bounds "%@" +delete ")"
                -crop "%[option:icon-bounds]" +repage -colorspace RGB -filter Lanczos -resize 112x112
                -colorspace sRGB -background none -gravity center -extent 128x128
                -strip "PNG32:${icon_output}"
            DEPENDS "${icon_source}"
            VERBATIM
        )
    endif()
    list(APPEND orbital_toolbar_icons "${icon_output}")
endforeach()
if(EMSCRIPTEN)
    add_custom_target(orbital_toolbar_assets DEPENDS ${orbital_toolbar_icons})
    set(orbital_web_shell "${CMAKE_CURRENT_SOURCE_DIR}/assets/web/shell.html")
    set(orbital_web_favicon "${CMAKE_CURRENT_SOURCE_DIR}/assets/desktop/orbital.png")
    set_property(TARGET Orbital APPEND PROPERTY LINK_DEPENDS
        "${orbital_web_shell}" "${orbital_font_dir}/Inter-Regular.ttf" "${orbital_font_dir}/Inter-Bold.ttf"
        "${orbital_web_favicon}" ${orbital_toolbar_icons})
    # Raylib exports only ccall via PUBLIC link options; strip it so FS,ccall is not overwritten.
    get_target_property(orbital_raylib_link_options raylib INTERFACE_LINK_OPTIONS)
    if(orbital_raylib_link_options)
        list(FILTER orbital_raylib_link_options EXCLUDE REGEX "^-sEXPORTED_RUNTIME_METHODS=")
        set_target_properties(raylib PROPERTIES INTERFACE_LINK_OPTIONS "${orbital_raylib_link_options}")
    endif()
    target_link_options(Orbital PRIVATE
        "--shell-file=${orbital_web_shell}"
        "-sEXPORTED_RUNTIME_METHODS=FS,ccall"
        "--preload-file=${orbital_font_dir}/Inter-Regular.ttf@/Inter-Regular.ttf"
        "--preload-file=${orbital_font_dir}/Inter-Bold.ttf@/Inter-Bold.ttf"
        "-sALLOW_MEMORY_GROWTH=1" "-sMIN_WEBGL_VERSION=2" "-sMAX_WEBGL_VERSION=2" "-sMINIFY_HTML=0"
    )
    foreach(icon IN LISTS orbital_toolbar_icons)
        get_filename_component(icon_name "${icon}" NAME)
        target_link_options(Orbital PRIVATE "--preload-file=${icon}@/toolbar/${icon_name}")
    endforeach()
    add_custom_command(TARGET Orbital POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${orbital_web_favicon}" "$<TARGET_FILE_DIR:Orbital>/orbital.png"
        VERBATIM
    )
else()
    add_custom_target(orbital_toolbar_assets
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Orbital>/toolbar"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${orbital_toolbar_icons} "$<TARGET_FILE_DIR:Orbital>/toolbar"
        DEPENDS ${orbital_toolbar_icons}
        VERBATIM
    )
    add_custom_command(TARGET Orbital POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${orbital_font_dir}/Inter-Regular.ttf"
            "${orbital_font_dir}/Inter-Bold.ttf"
            "$<TARGET_FILE_DIR:Orbital>"
        VERBATIM
    )
endif()
add_dependencies(Orbital orbital_toolbar_assets)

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
        "${CMAKE_CURRENT_SOURCE_DIR}/data/trj.xyz"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/trajectory.xyz")
    add_executable(molecule_geometry_test tests/molecule_geometry.cpp)
    target_link_libraries(molecule_geometry_test PRIVATE orbital_core)
    set_target_properties(molecule_geometry_test PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME molecule_geometry COMMAND molecule_geometry_test)
    add_executable(molecule_selection_test tests/molecule_selection.cpp)
    target_link_libraries(molecule_selection_test PRIVATE orbital_core)
    set_target_properties(molecule_selection_test PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME molecule_selection COMMAND molecule_selection_test)
    add_executable(optimization_input_test tests/optimization_input.cpp)
    target_link_libraries(optimization_input_test PRIVATE orbital_core)
    set_target_properties(optimization_input_test PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME optimization_input COMMAND optimization_input_test)
    add_executable(vibration_playback_test tests/vibration_playback.cpp)
    target_link_libraries(vibration_playback_test PRIVATE orbital_core)
    set_target_properties(vibration_playback_test PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME vibration_playback COMMAND vibration_playback_test)
    add_executable(analysis_state_test tests/analysis_state.cpp)
    target_link_libraries(analysis_state_test PRIVATE orbital_core)
    set_target_properties(analysis_state_test PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME analysis_state COMMAND analysis_state_test)
    add_executable(critical_points_test tests/critical_points.cpp)
    target_link_libraries(critical_points_test PRIVATE orbital_core)
    set_target_properties(critical_points_test PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME critical_points COMMAND critical_points_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/two-center.wfn")
    add_executable(nci_analysis_test tests/nci_analysis.cpp)
    target_link_libraries(nci_analysis_test PRIVATE orbital_core)
    set_target_properties(nci_analysis_test PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME nci_analysis COMMAND nci_analysis_test)
endif()

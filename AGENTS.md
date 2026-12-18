# AGENTS.md — orbital

## Purpose

Build **orbital**, a lightweight, fast, cross-platform molecular visualization application in **C++20**, using **raylib** for the window and rendering foundation, **Dear ImGui** for the interface, and **rlImGui** to connect them.

The first release must interactively display **10,000 atoms**, including a representative bonded structure. Keep scientific data independent of graphics and UI libraries so new readers, representations, and analysis tools can be added without rewriting the application.

This file guides coding agents working in the repository. Explicit user instructions take precedence over this file.

## Priorities

1. Correct geometry, coordinates, units, and selection.
2. Responsive interaction with 10,000 atoms.
3. Reliable builds on Windows, macOS, Linux, and WebAssembly.
4. Small dependencies and clear module boundaries.
5. Visual polish and additional scientific features.

Prefer a small, working implementation over a generic framework. Measure performance before introducing more complex algorithms.

## Technology and dependencies

- Use C++20 and standard C++ libraries where practical. Disable compiler-specific language extensions for project code.
- Use CMake 3.25 or newer with target-based configuration. Declare both C and C++ languages because raylib includes C sources. Support Ninja and native CMake generators.
- Use raylib, Dear ImGui, and rlImGui as the initial application dependencies. Reuse raylib's platform and graphics integration instead of initializing a second window system or OpenGL context.

## File formats and analysis

- Keep format-specific reading in `src/parser/`. `ParseMoleculeFile` routes cube files by extension, tries XYZ, and then scans for the first recognized chemistry program banner. Add a banner check and a parser entry point for a new program. The dispatcher hands the stream to that parser immediately after the banner. Reuse `OutputParserText.h` for text helpers such as whitespace trimming and divider checks.
- Populate `ParsedMolecule`, `MoleculeTrajectory`, and `MoleculeAnalysis` from `src/core/MoleculeData.h`. Attach energy and RMS gradient to the trajectory frame they describe. Keep normal-mode displacements and orbital data aligned with the atom order and geometry for that analysis. Use the units and orbital component order expected by the shared model and sampler. Leave fields absent when the output does not provide usable data.
- Keep program-specific conventions in the reader. ORCA and Q-Chem use the same trajectory, frequency, IR, occupation, UV/Vis, and MO panels. A new reader can supply whichever of those data sets its output contains.
- Each `OrbViewWindow` owns one `AnalysisState` for its molecule tab. Keep panel selection, vibration playback, orbital selection, and spectrum settings in that graphics-independent state. Put analysis menu and sidebar drawing in `src/gui/analysis/AnalysisSidebar.cpp` and individual panel files. Keep scene geometry, render invalidation, and GPU surfaces and caches in the viewport and rendering layer.
- Keep sample outputs in `data/orca/` and `data/qchem/` and the sample trajectory in `data/trj.xyz`. Orbital starts with an empty workspace. Use `tests/fixtures/` for small automated regression inputs.

## Build and verification

- See `README.md` for native dependencies and platform setup. In a configured native build, run `cmake --build build --parallel` and `ctest --test-dir build --output-on-failure`. CTest covers parser behavior, vibration playback, and per-tab analysis state.
- Build the browser client with `./scripts/build-wasm.sh`. Serve `build/wasm/` over local HTTP and open `Orbital.html` to check file uploads and WebGL rendering.
- For shared parser or analysis changes, exercise both ORCA and Q-Chem samples for the affected features. For panel, viewport, or rendering changes, check panel transitions, tab selection, and frame navigation as applicable. Switching panels stops vibration playback. Selecting a trajectory frame hides an active MO surface and preserves its cache for reopening the MO panel.

## Rendering pipeline

- Keep `BallAndStickRender` as the canonical detailed ball-and-stick renderer and preserve it as a fallback. Performance work for large molecules should be isolated in `BatchedMoleculeRenderer` rather than replacing or changing the established path.
- `OrbViewWindow::RenderScene` uses the batched renderer during camera motion for opaque ball-and-stick scenes with at least 5,000 atoms, outside vibration playback and export. Other ball-and-stick scenes use the detailed path. Wireframe scenes use `WireframeRenderer`.
- The batched renderer caches packed GPU meshes for spheres and bond cylinders. Invalidate that cache whenever molecule geometry, display style, radii, selection highlighting, or measured atoms change. Release its meshes and shaders while the graphics context is still active during viewport shutdown.
- If the batched path cannot build its meshes or shaders, return to the existing renderer for that frame. Keep native and WebGL/WASM shader variants working when changing this code.
- The batched view is a motion rendering path; do not silently make it the settled, export, translucent, vibration, or small-molecule path. Any change to those conditions should preserve the current rendering behavior and be reviewed for visual differences as well as performance.


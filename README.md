# About

This is a hobby project to create a molecular editor and lightweight visualizer to analyze common properties of the
outputs of quantum chemistry softwares. I started this project during the postdoctoral time at the CeNT University of
Warsaw, Poland. I work on this project on my free time and on stated 07-09-2024.


# Dependency 

For GUI: https://github.com/raylib-extras/rlImGui
For OpenGL: 

# Build

Run from the repository root. CMake 3.25 or newer is required.

```bash
./scripts/build.sh
./build/Orbital trj.xyz
```

- **Ubuntu:** Use `./scripts/build.sh --install-deps` for the first build. Use `--wayland` or `--x11` to select a backend explicitly. The build script registers Orbital and its icon in the desktop app menu.
- **macOS:** Install the Xcode Command Line Tools before building.
- **Editing demo:** Run `./scripts/build.sh --demo`.

Use **+** to create a blank tab. Drop an XYZ, ORCA output, or Gaussian cube file
onto Orbital or select **File → Open** to load it into the active blank tab.
When a molecule is already open in the active tab, the next file opens in a new tab.
Click a tab's close button to remove it. Orbital asks before discarding edits.

In desktop builds with libssh, use **File → Open Remote by SFTP…** to connect to an
SSH host and browse its output files in the left sidebar. Expand folders in the file
tree and click an output to open it in a molecule tab from a temporary local copy.
The Ubuntu dependency installer includes `libssh-dev`. On macOS, install `libssh`
with Homebrew before configuring the build.

## Project layout

The app uses C++20. Its molecular data and geometry library has no graphics
dependencies. The renderer and ImGui integration build as separate targets.

Application code lives under `src/`. The core, parsers, renderer, viewport, and
GUI have separate directories. Shaders live in `assets/shaders/`, and `examples/`
contains the standalone demos.

After building, run `ctest --test-dir build --output-on-failure` for the parser
and playback tests.

## Tested OS: 
    MacOS:
        Sequoia 15.4.1 (gcc/g++ 12, clang/clang++ -20.1)
    Windows:
        Run through wsl2.


# Updates:

- 08-06-2025
    - Created New git repo.
    - Load xyz file and smooth rotation along the center of mass of the molecule.


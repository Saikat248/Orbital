# About

This is a hobby project to create a molecular editor and lightweight visualizer to analyze common properties of the
outputs of quantum chemistry softwares. I started this project during the postdoctoral time at the CeNT University of
Warsaw, Poland. I work on this project on my free time and on stated 07-09-2024.


# Dependency 

For GUI: https://github.com/raylib-extras/rlImGui
For OpenGL: 

# Build on Ubuntu

From the repository root, install the Ubuntu build dependencies and compile Orbital.

```bash
./build.sh --install-deps
./build/Orbital trj.xyz
```

The build uses the bundled raylib 6.0 sources in `thirdparty/rayliv_v6.0`. Once
the system build dependencies are installed, clean builds work offline. Raylib
6.0 requires CMake 3.25 or newer, which is available through APT on Ubuntu 24.04
and later.

The script installs the font and shaders in `~/.orbital`. For subsequent builds,
run `./build.sh`.

The script detects a Wayland session and otherwise uses X11. Pass `--wayland`
or `--x11` to choose explicitly. Add `--install-deps` the first time you build
for a backend to install its development packages.

If OpenGL startup fails on Linux, Orbital retries once with Mesa software
rendering. Launch with `LIBGL_ALWAYS_SOFTWARE=1 ./build/Orbital` to use software
rendering immediately. The startup log's `Renderer` line identifies the OpenGL
driver in use. Mesa's `llvmpipe` renderer runs on the CPU.

To build the standalone atom editing demo, run `./testing/build.sh`. It accepts
the same dependency and backend options and writes `build/editing_mode`.

## Build on macOS

Use the Xcode Command Line Tools and CMake 3.25 or newer. With the compiler and
CMake on your path, build with `./build.sh` and run `./build/Orbital`. The bundled
raylib and GLFW targets provide the macOS frameworks.

The app uses C++20. Its molecular data and geometry library has no graphics
dependencies. The renderer and ImGui integration build as separate targets.

## Tested OS: 
    MacOS:
        Sequoia 15.4.1 (gcc/g++ 12, clang/clang++ -20.1)
    Windows:
        Run through wsl2.


# Updates:

- 08-06-2025
    - Created New git repo.
    - Load xyz file and smooth rotation along the center of mass of the molecule.


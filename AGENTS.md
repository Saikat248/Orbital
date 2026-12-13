# AGENTS.md — orbital

## Purpose

Build **orbital**, a lightweight, fast, cross-platform molecular visualization application in **C++20**, using **raylib** for the window and rendering foundation, **Dear ImGui** for the interface, and **rlImGui** to connect them.

The first release must interactively display **10,000 atoms**, including a representative bonded structure. Keep scientific data independent of graphics and UI libraries so new readers, representations, and analysis tools can be added without rewriting the application.

This file guides coding agents working in the repository. It describes the intended application; it does not imply that the application, build commands, or benchmarks already exist. Explicit user instructions take precedence over this file.

## Priorities

1. Correct geometry, coordinates, units, and selection.
2. Responsive interaction with 10,000 atoms.
3. Reliable builds on Windows, macOS, and Linux.
4. Small dependencies and clear module boundaries.
5. Visual polish and additional scientific features.

Prefer a small, working implementation over a generic framework. Measure performance before introducing more complex algorithms.


## Technology and dependencies

- Use C++20 and standard C++ libraries where practical. Disable compiler-specific language extensions for project code.
- Use CMake 3.25 or newer with target-based configuration. Declare both C and C++ languages because raylib includes C sources. Support Ninja and native CMake generators.
- Use raylib, Dear ImGui, and rlImGui as the initial application dependencies. Reuse raylib's platform and graphics integration instead of initializing a second window system or OpenGL context.


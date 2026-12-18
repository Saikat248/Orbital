# About

This is a computational chemistry tool for quick visualization of molecular geometry and analysis of some common results from computational chemistry software. Currently it has basic support for Q-Chem and ORCA output files. Check [features.md](features.md) for more details.


# Motivation

Visualizing output files from different computational chemistry software packages is basic and necessary for computational chemistry research. I really like [Molden](https://www.theochem.ru.nl/molden/), not because of shiny visualization or specific features, but because of its speed, light weight, ease of use from the terminal, and remote visualization through `ssh -X`. However, Molden uses the X Window System for its GUI, which is a pain to compile on modern M-series Macs, and the binary packages are buggy. Also, X11 is deprecated in most modern Linux desktop environments.

Back in September 2024, I started experimenting wih this idea and made a tiny visualizer to open XYZ coordinates and measure bond distances, dihedral angles, etc. I did this without using any AI tool (AI tools were not good that time). However, due to my limited experience with graphics programming, adding more features needed a lot of work. So I decided to try agentic programming to add features and make it more polished. It's an ongoing experiment to check how far I can go without looking at the codebase!


# Dependency

The core dependency of this project is raylib. rlImGui and Dear ImGui are included in the `thirdparty/` directory.

# Build

Run from the repository root. CMake 3.25 or newer is required.

```bash
./scripts/build.sh
./build/Orbital
```

- **Ubuntu:** Use `./scripts/build.sh --install-deps` for the first build. Use `--wayland` or `--x11` to select a backend explicitly. The build script registers Orbital and its icon in the desktop app menu.
- **macOS:** Install the Xcode Command Line Tools, and `libssh2` for remote SFTP, before building.

Once compiled, you can alias it

```bash
alias orbital=/path/to/orbital/root/build/Orbital
```
to lauch from terminal `orbital <input file>`

The Orbital visualizer has a standalone app and a WebAssembly (wasm) app. To build the wasm web app, you need to have [Emscripten](https://emscripten.org/index.html) installed. On Ubuntu:

```bash
sudo apt install emscripten
```

On macOS:

```bash
brew install emscripten
```

Then:

```bash
./scripts/build-wasm.sh
```

The wasm app is live on GitHub Pages. Check it [here](https://saikat248.github.io/Orbital/). The main difference between the wasm web app and the standalone app is that the standalone app has SFTP support to visualize outputs and geometry from a remote server.
There are some sample output files in `data/` that you can use for testing.

This GitHub repository is a mirror of my personal Bitbucket project. I develop Orbital mainly for my own research and experiment with agentic (vibe) coding, so I will add features depending on my use cases. If you want more features or support for other computational chemistry packages, feel free to fork the project, connect a coding agent, and implement them yourself. `AGENTS.md` describes the project layout for LLMs.


# Mentions

I wanted to make Orbital a lightweight, fast-startup, minimal-dependency software, so I end up using these awesome libraries:
-	[Raylib](https://github.com/raysan5/raylib) 
-	[rlImGui](https://github.com/raylib-extras/rlImGui) 
-	[Dear ImGui](https://github.com/ocornut/imgui) 
-	[ImGuiFileDialog](https://github.com/aiekick/ImGuiFileDialog)

Thanks to all the developers and maintainers for their hard work.

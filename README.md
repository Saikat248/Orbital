# About

This is a hobby project to create a molecular editor and lightweight visualizer to analyze common properties of the
outputs of quantum chemistry softwares. I started this project during the postdoctoral time at the CeNT University of
Warsaw, Poland. I work on this project on my free time and on stated 07-09-2024.


# Dependency 

For GUI: https://github.com/raylib-extras/rlImGui
For OpenGL: 

# Build Instruction 

This is a C++ project build with Cmake. Follow the instruction
`mkdir build` and inside build `cmake ..` and then `make`. You should get the binary `visualizer`.
Run `./visualizer` from the terminal. All the dependencies are inside `thirdparty` directory. They should be 
automatically compiled during the build process.

## Tested OS: 
    MacOS:
        Sequoia 15.4.1 (gcc/g++ 12, clang/clang++ -20.1)
    Linux:
        Ubuntu (Not yet)
    Windows:
        Run through wsl2.


# Updates:

- 08-06-2025
    - Created New git repo.
    - Load xyz file and smooth rotation along the center of mass of the molecule.


#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage: ./scripts/build.sh [--install-deps] [--wayland | --x11] [--demo]

  --install-deps  Install Ubuntu build dependencies with APT before building.
  --wayland       Build for native Wayland on Linux.
  --x11           Build for X11 (including Xwayland) on Linux.
  --demo          Build the atom editing demo.

On Linux the default follows the current session, with X11 as the fallback.
EOF
}

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
install_deps=false
backend=
target=Orbital

while (( $# )); do
    case "$1" in
        --install-deps) install_deps=true ;;
        --wayland) backend=wayland ;;
        --x11) backend=x11 ;;
        --demo) target=editing_mode ;;
        -h|--help) usage; exit 0 ;;
        *) printf 'Unknown option: %s\n' "$1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

cmake_args=(-DCMAKE_BUILD_TYPE=Release)
if [[ "$(uname -s)" == Linux ]]; then
    if [[ -z "$backend" ]]; then
        case "${XDG_SESSION_TYPE:-}" in
            wayland) backend=wayland ;;
            x11) backend=x11 ;;
            *)
                if [[ -n "${WAYLAND_DISPLAY:-}" ]]; then
                    backend=wayland
                else
                    backend=x11
                fi
                ;;
        esac
    fi

    printf 'Linux display backend: %s\n' "$backend"

    packages=(build-essential cmake pkg-config libgl1-mesa-dev libssh-dev)
    cmake_args+=(-DUSE_EXTERNAL_GLFW=OFF)
    if [[ "$backend" == wayland ]]; then
        packages+=(libwayland-dev libxkbcommon-dev)
        cmake_args+=(-DGLFW_BUILD_WAYLAND=ON -DGLFW_BUILD_X11=OFF)
    else
        packages+=(libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev)
        cmake_args+=(-DGLFW_BUILD_WAYLAND=OFF -DGLFW_BUILD_X11=ON)
    fi

    if $install_deps; then
        apt=(apt-get)
        if (( EUID != 0 )); then
            apt=(sudo apt-get)
        fi
        "${apt[@]}" update
        "${apt[@]}" install "${packages[@]}"
    fi
elif $install_deps || [[ -n "$backend" ]]; then
    printf 'Ubuntu dependency installation and display backend flags require Linux.\n' >&2
    exit 2
fi

if ! command -v cmake >/dev/null; then
    printf 'CMake is required. On Ubuntu, rerun with --install-deps.\n' >&2
    exit 1
fi

build_dir="$project_dir/build"
cmake -S "$project_dir" -B "$build_dir" "${cmake_args[@]}"
cmake --build "$build_dir" --config Release --target "$target" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"

if [[ -x "$build_dir/Release/$target" ]]; then
    executable="$build_dir/Release/$target"
else
    executable="$build_dir/$target"
fi
if [[ "$target" == Orbital ]]; then
    "$project_dir/scripts/setup.sh" "$executable"
fi
printf 'Built %s\n' "$executable"

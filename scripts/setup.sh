#!/usr/bin/env bash

set -e

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
asset_dir="${ORBITAL_ASSET_DIR:-$HOME/.orbital}"
mkdir -p "$asset_dir/font"
cp "$project_dir/thirdparty/font/Inter-Bold.ttf" "$asset_dir/font/"

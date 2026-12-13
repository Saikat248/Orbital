#!/bin/bash

set -e

asset_dir="$HOME/.orbital"
mkdir -p "$asset_dir/font" "$asset_dir/shaders"

# Copy the assets to the users home directory 
cp thirdparty/font/Inter-Bold.ttf "$asset_dir/font/"
cp shiny.vs shiny.fs "$asset_dir/shaders/"

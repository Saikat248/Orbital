#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
asset_dir="${ORBITAL_ASSET_DIR:-$HOME/.orbital}"
mkdir -p "$asset_dir/font"
cp "$project_dir/thirdparty/font/Inter-Bold.ttf" "$asset_dir/font/"

executable="${1:-$project_dir/build/Orbital}"
if [[ $# -eq 0 && -x "$project_dir/build/Release/Orbital" ]]; then
    executable="$project_dir/build/Release/Orbital"
fi
if [[ "$(uname -s)" != Linux || ! -x "$executable" ]]; then
    exit 0
fi
executable="$(cd -- "$(dirname -- "$executable")" && pwd)/${executable##*/}"

desktop_template="$project_dir/assets/desktop/org.bitbucket.saikat248.Orbital.desktop.in"
desktop_name="${desktop_template##*/}"
desktop_name="${desktop_name%.in}"
data_dir="${XDG_DATA_HOME:-$HOME/.local/share}"
icons_dir="$data_dir/icons/hicolor/256x256/apps"
mkdir -p "$data_dir/applications" "$icons_dir"
install -m 0644 "$project_dir/assets/desktop/orbital.png" "$icons_dir/${desktop_name%.desktop}.png"

# Exec is first decoded as a desktop-entry string, then as a quoted command argument.
exec_arg="${executable//\\/\\\\}"
exec_arg="${exec_arg//\"/\\\"}"
exec_arg="${exec_arg//\$/\\\$}"
exec_arg="${exec_arg//\`/\\\`}"
exec_arg="${exec_arg//\\/\\\\}"
exec_arg="${exec_arg//%/%%}"
exec_arg="${exec_arg//$'\n'/\\n}"
exec_arg="${exec_arg//$'\r'/\\r}"
exec_arg="${exec_arg//$'\t'/\\t}"
{
    cat "$desktop_template"
    # GLib checks the executable before expanding %% in its path.
    if [[ "$executable" == *%* ]]; then
        printf 'Exec=env -- "%s" %%f\n' "$exec_arg"
    else
        printf 'Exec="%s" %%f\n' "$exec_arg"
    fi
} > "$data_dir/applications/$desktop_name"

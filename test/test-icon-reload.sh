#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Exercise real selection and rename handlers on a private X display and bus.
set -eu

build=$(realpath "${1:-build}")
export GSETTINGS_SCHEMA_DIR="$build/libnemo-private"
test -x "$build/src/nemo"
test -f "$GSETTINGS_SCHEMA_DIR/gschemas.compiled"

profile=$(mktemp -d)
trap 'rm -rf -- "$profile"' EXIT
export HOME="$profile" XDG_DATA_HOME="$profile/data" XDG_CONFIG_HOME="$profile/config"
export XDG_CACHE_HOME="$profile/cache" XDG_RUNTIME_DIR="$profile/runtime"
export GSETTINGS_BACKEND=keyfile LC_ALL=C.UTF-8 GDK_BACKEND=x11 GDK_SCALE=1 NO_AT_BRIDGE=1
mkdir -m 700 "$XDG_RUNTIME_DIR" "$HOME/Regression"

xvfb-run -a dbus-run-session -- bash -eu -s "$build/src/nemo" <<'TEST'
cd "$HOME/Regression"
touch Alpha Beta Gamma
gsettings set org.nemo.preferences default-folder-viewer icon-view
gsettings set org.nemo.icon-view default-zoom-level standard
"$1" --geometry=810x450 "$PWD" &
pid=$!
window=$(timeout 10 xdotool search --sync --onlyvisible --name '^Regression$')
xdotool windowfocus "$window"
sleep 1

# End the rename by selecting the next icon after exceeding MAX_QUEUED_UPDATES.
xdotool mousemove 240 115 click 1 key F2
sleep 0.3
xdotool type Renamed
touch File{001..350}
sleep 2
xdotool mousemove 362 115 mousedown 1 sleep 0.4 mouseup 1
sleep 1
kill -0 "$pid"
test -f Renamed
test ! -e Alpha

# Insert icons beneath an active rubber band, then clear the canvas.
xdotool mousemove 188 85 mousedown 1 mousemove 530 245
sleep 0.4
touch More{001..020}
sleep 1
xdotool mouseup 1
sleep 0.4
xdotool key F5
sleep 1
kill -0 "$pid"
"$1" -q
wait "$pid"
TEST

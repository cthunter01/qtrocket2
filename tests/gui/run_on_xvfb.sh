#!/bin/sh
# Runs a command on an X server of its own, an Xvfb without a window manager, and exits with the command's exit code (the
# ctests gui.start-splash..., tests/gui/CMakeLists.txt):
#
#   run_on_xvfb.sh <Xvfb> <command> [<argument>...]
#
# Not by xvfb-run, whose option -a looks for a free display and starts the server on it afterwards: of two that start at
# the same time, as ctest starts them, one gets no server and its command runs on the other's. Xvfb's -displayfd takes a
# free display and tells it once it is ready.

xvfb=$1
shift
directory=$(mktemp -d) || exit 1
server=
trap '[ -z "$server" ] || kill "$server"; rm -rf "$directory"' EXIT
trap 'exit 1' HUP INT TERM
mkfifo "$directory/display" || exit 1
"$xvfb" -displayfd 3 -screen 0 1280x1024x24 -nolisten tcp 3>"$directory/display" >"$directory/log" 2>&1 &
server=$!
if ! read -r display <"$directory/display"; then
    cat "$directory/log" >&2
    exit 1
fi
DISPLAY=:$display "$@"

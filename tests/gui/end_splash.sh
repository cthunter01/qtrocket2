#!/bin/sh
# Starts QtRocket and ends its splash as a user does (the ctests gui.start-splash-click and gui.start-splash-key,
# tests/gui/CMakeLists.txt), on the X server of DISPLAY, an Xvfb without a window manager:
#
#   end_splash.sh <program> <xdotool> click|key
#
# The splash is the only window with the program's name alone as its title. The keys go to the window under the mouse.

program=$1
xdotool=$2
case $3 in
    click) input="click 1" ;;
    key) input="key space" ;;
    *) echo "end_splash.sh: neither click nor key: $3" >&2; exit 2 ;;
esac

(
    window=$("$xdotool" search --sync --onlyvisible --name '^QtRocket$' | head -n 1)
    # shellcheck disable=SC2086
    "$xdotool" mousemove --window "$window" 240 120 $input
) &
exec "$program"

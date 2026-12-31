#!/bin/bash
# In a clean container without Qt, as root: installs what every desktop of the distribution has, starts an X server and a
# Wayland compositor without a screen, and proves the packages there (packaging/ProvePackage.cmake).
#
#   packaging/linux/start-clean.sh <directory of the packages> <work directory> [<QtRocket_glprobe of the same build>]
#
# The libraries below are those of host-libraries.txt by the distributions' package names, and Mesa's software OpenGL.
# Nothing else may go into the lists to make a start succeed: a library that desktops lack belongs into the AppImage.
set -euo pipefail
packages=${1:?usage: start-clean.sh <packages> <work directory> [<glprobe>]}
work=${2:?usage: start-clean.sh <packages> <work directory> [<glprobe>]}
glprobe=${3:-}
here=$(cd "$(dirname "$0")" && pwd)

# shellcheck source=/dev/null
. /etc/os-release
echo "=== $PRETTY_NAME, $(ldd --version | head -n 1)"
case "$ID ${ID_LIKE:-}" in
    *ubuntu* | *debian*)
        export DEBIAN_FRONTEND=noninteractive
        apt-get update -qq
        # libglib2.0-0t64 since Ubuntu 24.04 and Debian 13; the old name leads there. cmake: for the proof itself.
        apt-get install -y -qq --no-install-recommends cmake dbus fonts-dejavu-core libdbus-1-3 libegl1 libfontconfig1 \
            libfreetype6 libgl1 libgl1-mesa-dri libglib2.0-0 libwayland-client0 libx11-xcb1 weston xauth xvfb > /dev/null
        ;;
    *fedora* | *rhel*)
        dnf -y -q install --setopt=install_weak_deps=False cmake dbus-libs dejavu-sans-fonts fontconfig freetype glib2 \
            libX11-xcb libwayland-client mesa-dri-drivers mesa-libEGL mesa-libGL weston xorg-x11-server-Xvfb > /dev/null
        ;;
    *)
        echo "start-clean.sh does not know the packages of $PRETTY_NAME" >&2
        exit 1
        ;;
esac
# Not "| grep -q", here and below: grep ends at the first match, the program that still writes to it then fails, and pipefail
# makes "not found" of that.
libraries=$(ldconfig -p)
for library in libQt6Core.so.6 libxcb-cursor.so.0; do   # not clean: what the AppImage lacks could come from here
    if [[ $libraries == *"$library "* ]]; then echo "This machine has $library already" >&2; fi
done
if [[ $libraries == *"libQt6Core.so.6 "* ]]; then exit 1; fi

export HOME="$work-home" XDG_RUNTIME_DIR="$work-run" LC_ALL=C.UTF-8
mkdir -p "$HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
trap 'kill $(jobs -p) 2> /dev/null || true' EXIT

# Waits until the socket is there: at most 20 seconds.
wait_for_socket() {
    for _ in $(seq 100); do
        if [ -S "$1" ]; then return; fi
        sleep 0.2
    done
    echo "$1 did not appear:" >&2
    cat "$2" >&2
    exit 1
}
Xvfb :9 -screen 0 1600x1000x24 > "$HOME/xvfb.log" 2>&1 &
wait_for_socket /tmp/.X11-unix/X9 "$HOME/xvfb.log"
# Weston 12 and newer must be asked for OpenGL.
renderer=()
weston_options=$(weston --help 2> /dev/null || true)
if [[ $weston_options == *--renderer* ]]; then renderer=(--renderer=gl); fi
weston --backend=headless-backend.so "${renderer[@]}" --socket=wayland-clean --idle-time=0 > "$HOME/weston.log" 2>&1 &
wait_for_socket "$XDG_RUNTIME_DIR/wayland-clean" "$HOME/weston.log"

DISPLAY=:9 WAYLAND_DISPLAY=wayland-clean cmake -DPACKAGE_DIR="$packages" -DWORK_DIR="$work" -DGLPROBE="$glprobe" \
    -P "$here/../ProvePackage.cmake"

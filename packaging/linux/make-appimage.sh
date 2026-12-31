#!/bin/bash
# Makes the AppImage of an installed QtRocket; cpack runs it (PackAppImage.cmake).
#
#   make-appimage.sh <directory with usr/> <the .AppImage to write> <the program's identifier> <setup.sh's tools>
#
# The directory holds the installed components below usr/, Qt among them, with a desktop entry and an icon named after the
# identifier (QTROCKET_APPLICATION_ID of the top-level CMakeLists.txt). The script adds the libraries of
# bundled-libraries.txt from this machine, checks that every library which any file in there needs is in there too or is
# named in host-libraries.txt, and calls appimagetool. The AppImage runs on systems with this machine's glibc or a newer
# one: the packages are built on AlmaLinux 9 (glibc 2.34).
set -euo pipefail
if [ $# -ne 4 ]; then
    sed -n '4p' "$0" >&2
    exit 2
fi
app=$1 output=$2 application_id=$3 tools=$4
here=$(cd "$(dirname "$0")" && pwd)

for tool in "$tools/appimagetool-x86_64.AppImage" "$tools/runtime-x86_64"; do
    if [ ! -f "$tool" ]; then
        echo "make-appimage.sh: $tool is missing: packaging/linux/setup.sh downloads it (QTROCKET_APPIMAGE_TOOLS)" >&2
        exit 1
    fi
done
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

names() { sed '/^#/d; /^$/d' "$1"; }

libraries=$app/usr/lib
[ -e "$libraries/libQt6Core.so.6" ] || { echo "make-appimage.sh: no Qt in $libraries" >&2; exit 1; }
names "$here/bundled-libraries.txt" | while read -r name; do
    # Where this machine's loader finds it: the directory differs between distributions.
    source=$(ldconfig -p | sed -n "s|^[[:space:]]*$name (libc6,x86-64.*) => ||p" | head -n 1)
    [ -n "$source" ] || { echo "make-appimage.sh: this machine has no $name" >&2; exit 1; }
    cp -L "$source" "$libraries/$name"
    chmod 755 "$libraries/$name"
    patchelf --set-rpath "\$ORIGIN" "$libraries/$name"
    strip --strip-unneeded "$libraries/$name"
done

# Every library that a program, a library or a plugin in there names (its own direct needs, not those of its needs).
find "$app" -type f \( -name '*.so*' -o -path '*/bin/*' \) -print0 | sort -z | while IFS= read -r -d '' file; do
    if [ "$(head -c 4 "$file" | tail -c 3)" != ELF ]; then continue; fi   # qt.conf
    readelf -d "$file" | sed -n "s|.*(NEEDED).*\[\(.*\)\]|\1 ${file#"$app"/}|p"
done > "$work/needed.txt"
[ -s "$work/needed.txt" ] || { echo "make-appimage.sh: no program in $app" >&2; exit 1; }
{ find "$libraries" -maxdepth 1 -printf '%f\n'; names "$here/host-libraries.txt"; } | sort -u > "$work/known.txt"
cut -d ' ' -f 1 "$work/needed.txt" | sort -u | comm -23 - "$work/known.txt" > "$work/unknown.txt"
if [ -s "$work/unknown.txt" ]; then
    echo "make-appimage.sh: needed, but neither in the AppImage nor in host-libraries.txt:" >&2
    while read -r name; do
        echo "  $name, by $(sed -n "s|^$name ||p" "$work/needed.txt" | head -n 5 | paste -sd ' ')" >&2
    done < "$work/unknown.txt"
    exit 1
fi

# The desktop's files, by the desktops' own checkers. appimagetool would look for the AppStream file under an older name.
check() { "$@" > "$work/check.log" 2>&1 || { echo "make-appimage.sh: $*" >&2; cat "$work/check.log" >&2; exit 1; }; }
check desktop-file-validate "$app/usr/share/applications/$application_id.desktop"
check appstreamcli validate --no-net "$app/usr/share/metainfo/$application_id.metainfo.xml"
check xmllint --noout "$app/usr/share/mime/packages/$application_id.xml"

# What an AppImage has at its top: the program as AppRun, the desktop entry and the icon it names.
ln -sfn usr/bin/QtRocket "$app/AppRun"
ln -sfn "usr/share/applications/$application_id.desktop" "$app/$application_id.desktop"
cp "$app/usr/share/icons/hicolor/256x256/apps/$application_id.png" "$app/$application_id.png"
ln -sfn "$application_id.png" "$app/.DirIcon"
# All of it belongs to root in the AppImage: everybody reads it, whatever this machine's umask is.
chmod -R u+rwX,go+rX,go-w "$app"

# appimagetool is an AppImage itself, and a container has no FUSE to mount it with. Without --runtime-file it would download
# the newest start program. It compresses with zstd. No address to look for updates at is in the AppImage, as none is given.
cp "$tools/appimagetool-x86_64.AppImage" "$work/appimagetool"
chmod 755 "$work/appimagetool"
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 TMPDIR=$work "$work/appimagetool" --no-appstream \
    --runtime-file "$tools/runtime-x86_64" "$app" "$output" > "$work/appimagetool.log" 2>&1 ||
    { cat "$work/appimagetool.log" >&2; exit 1; }
chmod 755 "$output"
echo "make-appimage.sh: $(basename "$output"), $(stat -c %s "$output") bytes"

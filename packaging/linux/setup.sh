#!/bin/bash
# Prepares a clean AlmaLinux 9 (the container almalinux:9, as root) to build, test and pack QtRocket: the compiler, the
# libraries of the build and of the tests, CMake, Qt and the AppImage's tools. .github/workflows/package.yml runs it.
#
#   packaging/linux/setup.sh <Qt's version>
#
# AlmaLinux 9: its glibc 2.34 is the oldest that Qt itself supports, and the AppImage then runs on every newer one.
# What later steps need in their environment goes into the files GITHUB_ENV and GITHUB_PATH, as on GitHub; by hand, name two
# files of your own and read them afterwards.
set -euo pipefail
qt_version=${1:?usage: setup.sh <version of Qt>}
here=$(cd "$(dirname "$0")" && pwd)
qt_directory=/opt/qt
tools=/opt/appimage-tools

dnf -y -q install epel-release dnf-plugins-core
dnf config-manager --set-enabled crb
packages=(
    # The compiler, and what the build and make-appimage.sh call
    gcc-toolset-16-gcc-c++ git ninja-build python3-pip binutils diffutils file findutils patchelf which
    appstream desktop-file-utils libxml2
    # The headers which Qt's own need
    libX11-devel libxkbcommon-devel mesa-libEGL-devel mesa-libGL-devel vulkan-headers
    # The libraries which Qt's plugins need: the tests load them, and the AppImage takes some along (bundled-libraries.txt)
    dbus-libs fontconfig freetype glib2 libX11-xcb libwayland-cursor libwayland-egl libxkbcommon-x11 xcb-util-cursor
    xcb-util-image xcb-util-keysyms xcb-util-renderutil xcb-util-wm
    # The tests: an X server with Mesa's software OpenGL, fonts, locales
    dejavu-sans-fonts glibc-langpack-en mesa-dri-drivers xauth xorg-x11-server-Xvfb
)
dnf -y -q install "${packages[@]}"
# --only-binary: a package built from its sources could bring tools that nobody has pinned.
pip3 -q install --require-hashes --only-binary :all: -r "$here/python-packages.txt"

# Qt's own binaries with the ICU they were built with.
aqt install-qt -O "$qt_directory" linux desktop "$qt_version" linux_gcc_64 --archives qtbase qtsvg icu

# Both by their SHA-256: neither release can change unnoticed. The runtime is the start program at the head of the AppImage.
mkdir -p "$tools"
download() { curl -sSfL --retry 5 --retry-delay 10 -o "$tools/$1" "$2" && echo "$3  $tools/$1" | sha256sum -c -; }
download appimagetool-x86_64.AppImage \
    https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
    ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
download runtime-x86_64 \
    https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 \
    2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

echo "CMAKE_PREFIX_PATH=$qt_directory/$qt_version/gcc_64" >> "${GITHUB_ENV:-/dev/null}"
echo /opt/rh/gcc-toolset-16/root/usr/bin >> "${GITHUB_PATH:-/dev/null}"
/opt/rh/gcc-toolset-16/root/usr/bin/g++ --version | head -n 1
cmake --version | head -n 1

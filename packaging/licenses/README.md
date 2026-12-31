# Licences and notices of what the packages bring along

QtRocket's own licence (`LICENSE`) and its notices (`NOTICE`), which name everything below, are at the top of the
repository. Here are the texts for what is not in the repository but in the packages, or comes with them. Nobody edits
these texts by hand: each is a copy, byte for byte, but for the ones marked below.

| File | What it is | Where it goes |
| --- | --- | --- |
| `LGPL-3.0.txt` | the GNU Lesser General Public License version 3, under which QtRocket uses Qt | every package with the program; Help > License |
| `QT-THIRD-PARTY-NOTICES.txt` | the parts of other authors inside Qt, with their copyrights and licences; written by [tools/qt-notices](../../tools/qt-notices/README.md) | every package with the program; Help > License |
| `appimage/` | the licences of what only the AppImage holds: ICU, the libraries of `../linux/bundled-libraries.txt` and the AppImage's start program. Its `README.txt`, written for it, names each part, its version, its files in the AppImage and its source, and goes along | the AppImage |
| `release-sources.txt` | the source archives that a release page must carry: name, address, SHA-256 | read by `.github/workflows/release.yml` and `../check-release-files.sh` |

The texts lie beside `NOTICE`: in `share/doc/QtRocket/` of the zip for Windows and of the AppImage (there below `usr/`),
and in `Contents/Resources/licenses/` of the macOS application. The archives of the command-line tool alone hold neither
Qt nor these files.

## release-sources.txt

One line for each file, `<SHA-256>  <file name>  <address>`; a line that begins with `#` is a comment. Why these five:

- Qt's `qtbase` and `qtsvg` of the version in the packages: who passes on Qt's libraries passes on their source, from
  the same place (section 6 d of the GPL 3, whose terms the LGPL 3 takes over).
- `fuse-3.15.0.tar.xz`: libfuse, which is linked into the AppImage's start program. Section 6 of the LGPL 2.1 wants the
  libfuse that is really in it, and that the program can be linked anew with a changed one. So the program's own sources
  are here, too:
- `type2-runtime-20251108.tar.gz`: the start program itself, with its change to libfuse
  (`patches/libfuse/mount.c.diff`) and the scripts that build it.
- `squashfuse-0.5.2.tar.gz`: the library with which it reads the AppImage. The start program's script
  `scripts/common/install-dependencies.sh` fetches the same file and names the same SHA-256.

Not here are musl, Zstandard, zlib and mimalloc, which the scripts take as packages of Alpine Linux 3.21 (without
naming their versions). Their licences do not ask for the source; `appimage/README.txt` says where it is.

GitHub makes the archives of type2-runtime and squashfuse from a commit when it is asked for them. If it ever packs one
differently, the checksum no longer fits and the release stops: compare the files, then write the new checksum down.

## The versions in appimage/README.txt

`check-appimage.sh <directory of Qt>` compares them, and those in `NOTICE`, with what the AppImage is made of: the
packages of the build machine that hold the libraries of `../linux/bundled-libraries.txt`, Qt's ICU, and the start
program that `../linux/setup.sh` downloads. It runs on that machine, which `setup.sh` has prepared. A new version stops
it: then look at the licence texts again.

## Renewing them

- **Another version of Qt**: [tools/qt-notices/README.md](../../tools/qt-notices/README.md), then `release-sources.txt`
  and `NOTICE`. A Qt for Linux with another ICU: `appimage/icu.txt`, its entry in `appimage/README.txt`, and `NOTICE`.
- **Another build machine for Linux, or another library in `../linux/bundled-libraries.txt`**: the version is that of
  the package (`rpm -qf` of the library), the text that of its source package.
- **Another start program (`../linux/setup.sh`)**: its `scripts/common/install-dependencies.sh` names libfuse's and
  squashfuse's version and SHA-256. The others are those of the Alpine Linux it was built in (3.21,
  `scripts/docker/Dockerfile`); `strings` shows zstd's and zlib's in the program. Then `release-sources.txt`, the
  release page and `NOTICE`.

## Where each text is from

| File | SHA-256 | From |
| --- | --- | --- |
| `LGPL-3.0.txt` | `e3a994d82e644b03a792a930f574002658412f62407f5fee083f2555c5f23118` | https://www.gnu.org/licenses/lgpl-3.0.txt |
| `appimage/icu.txt` | `f3005e195ff74d8812cc1f182a1c446fab678d70a10e3dada497585befee5416` | ICU, tag `release-73-2`: `icu4c/LICENSE` |
| `appimage/libfuse.txt` | `dc626520dcd53a22f727af3ee42c770e56c97a64fe3adb063799d8ab032fe551` | `fuse-3.15.0.tar.xz`: `LGPL2.txt` |
| `appimage/libxcb.txt` | `c5ffbfeaa501071ceeb97b7de2c0d703fdaa35de01c0fb6cbac1c28453a3e9fd` | `libxcb-1.13.1-9.el9.src.rpm`: `COPYING` of `libxcb-1.13.1.tar.bz2` |
| `appimage/libxkbcommon.txt` | `086caee279449369d41c1157911ec7696e707b93feba7280de757d3c470b2dfb` | `libxkbcommon-1.0.3-4.el9.src.rpm`: `LICENSE` of `libxkbcommon-1.0.3.tar.xz` |
| `appimage/mimalloc.txt` | `19c99805e7a44a34b297a75d1edea9985e300066dfc024d5c99d4236d4573b5d` | mimalloc, tag `v2.1.7`: `LICENSE` |
| `appimage/musl.txt` | `f9bc4423732350eb0b3f7ed7e91d530298476f8fec0c6c427a1c04ade22655af` | `musl-1.2.5.tar.gz`: `COPYRIGHT` |
| `appimage/squashfuse.txt` | `9e909cc8a8ba27b1a649c964cf9eda37de911f3138c2b64e6d2f01703904ac13` | squashfuse, tag `0.5.2`: `LICENSE` |
| `appimage/type2-runtime.txt` | `aa154fc9070614bbe7921f89db11efd1dba7a1f3a41685958110e2230f9c0ca1` | type2-runtime, tag `20251108`: `LICENSE` |
| `appimage/wayland.txt` | `6eefcb023622a463168a5c20add95fd24a38c7482622a9254a23b99b7c153061` | `wayland-1.21.0-1.el9.src.rpm`: `COPYING` of `wayland-1.21.0.tar.xz` |
| `appimage/xcb-util.txt` | `325b64f0b0284e08bbb7a78ae3e55c1edc2a7cd77f603225ae4b8ffc35423e37` | `xcb-util-0.4.0-19.el9.src.rpm`: `COPYING` of `xcb-util-0.4.0.tar.bz2` |
| `appimage/xcb-util-cursor.txt` | `0dde91ae1d443105dc9e13cbaed6674c36683b7095836ad9ddfce26be270aad5` | `xcb-util-cursor-0.1.4-3.el9.src.rpm`: `COPYING` of `xcb-util-cursor-0.1.4.tar.xz` |
| `appimage/xcb-util-image.txt` | `19672c6153d8c4870abe734fa4dd2197481a311f4788d02ad729be07e116b26b` | `xcb-util-image-0.4.0-19.el9.src.rpm`: `COPYING` of `xcb-util-image-0.4.0.tar.bz2` |
| `appimage/xcb-util-keysyms.txt` | `d499c1bf2c2a5f0a0498e5204d998388e308dcf2273dfbe2250a5b9a73f66537` | `xcb-util-keysyms-0.4.0-17.el9.src.rpm`: no licence file; the comment at the top of `keysyms/keysyms.c` without its comment signs |
| `appimage/xcb-util-renderutil.txt` | `271169dd66674e9c396697af0b4822d1c59ccd2342b7740864d667a02963068b` | `xcb-util-renderutil-0.3.9-20.el9.src.rpm`: `COPYING` of `xcb-util-renderutil-0.3.9.tar.bz2` |
| `appimage/xcb-util-wm.txt` | `12ab3559977a4b22ae3030b90c64a386e6ec51ab0e4eab1ff530f81a2639400a` | `xcb-util-wm-0.4.1-22.el9.src.rpm`: `COPYING` of `xcb-util-wm-0.4.1.tar.bz2` |
| `appimage/zlib.txt` | `845efc77857d485d91fb3e0b884aaa929368c717ae8186b66fe1ed2495753243` | `zlib-1.3.1.tar.gz`: `LICENSE` |
| `appimage/zstd.txt` | `7055266497633c9025b777c78eb7235af13922117480ed5c674677adc381c9d8` | `zstd-1.5.6.tar.gz`: `LICENSE` |

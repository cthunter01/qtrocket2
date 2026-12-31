What QtRocket's AppImage holds of others besides Qt
===================================================

QtRocket's own licence and notices are LICENSE and NOTICE in the directory above this one, Qt's are LGPL-3.0.txt and
QT-THIRD-PARTY-NOTICES.txt there. The packages for Windows and macOS hold none of the parts below.

Each file here is the licence file of the part's own source, byte for byte, at the version that is in the AppImage.


1. ICU, which Qt uses: usr/lib/libicudata.so.73.2, libicui18n.so.73.2 and libicuuc.so.73.2
------------------------------------------------------------------------------------------

icu.txt                  ICU 73.2 (Unicode licence)
                         icu4c/LICENSE of https://github.com/unicode-org/icu, tag release-73-2


2. Libraries for X11 and Wayland, which Qt's plugins need: usr/lib/
-------------------------------------------------------------------

They come from the packages of AlmaLinux 9, whose source packages are at https://repo.almalinux.org/vault/9/AppStream/.
All have the MIT licence or one like it.

wayland.txt              libwayland-cursor.so.0, libwayland-egl.so.1: Wayland 1.21.0
                         COPYING of wayland-1.21.0.tar.xz
                         Of libwayland-cursor, xcursor.c is Copyright (C) 2002 Keith Packard and cursor-data.h
                         Copyright 1999 SuSE, Inc., both under the same terms.
libxcb.txt               libxcb-shape.so.0, libxcb-xkb.so.1: libxcb 1.13.1
                         COPYING of libxcb-1.13.1.tar.bz2
libxkbcommon.txt         libxkbcommon.so.0, libxkbcommon-x11.so.0: libxkbcommon 1.0.3
                         LICENSE of libxkbcommon-1.0.3.tar.xz
xcb-util.txt             libxcb-util.so.1: xcb-util 0.4.0
                         COPYING of xcb-util-0.4.0.tar.bz2
xcb-util-cursor.txt      libxcb-cursor.so.0: xcb-util-cursor 0.1.4
                         COPYING of xcb-util-cursor-0.1.4.tar.xz
                         Parts are also Copyright (C) 2002 Keith Packard, under the same terms.
xcb-util-image.txt       libxcb-image.so.0: xcb-util-image 0.4.0
                         COPYING of xcb-util-image-0.4.0.tar.bz2
xcb-util-keysyms.txt     libxcb-keysyms.so.1: xcb-util-keysyms 0.4.0
                         The comment at the top of keysyms/keysyms.c of xcb-util-keysyms-0.4.0.tar.bz2, which has no
                         licence file (the one text here that is not a file of its own)
xcb-util-renderutil.txt  libxcb-render-util.so.0: xcb-util-renderutil 0.3.9
                         COPYING of xcb-util-renderutil-0.3.9.tar.bz2
xcb-util-wm.txt          libxcb-icccm.so.4: xcb-util-wm 0.4.1
                         COPYING of xcb-util-wm-0.4.1.tar.bz2


3. The AppImage's start program: the first bytes of the .AppImage file itself
-----------------------------------------------------------------------------

It is a program of its own, which mounts or unpacks the AppImage and then starts QtRocket: the release 20251108 of
https://github.com/AppImage/type2-runtime (runtime-x86_64). It has these libraries linked into it:

type2-runtime.txt        the start program itself (MIT licence)
                         LICENSE of the tag 20251108
                         Its runtime.c is Copyright (c) 2004-24 Simon Peter, portions Copyright (c) 2007 Alexander
                         Larsson, under the same terms.
libfuse.txt              libfuse 3.15.0, used under the GNU Lesser General Public License, version 2.1
                         LGPL2.txt of fuse-3.15.0.tar.xz
squashfuse.txt           squashfuse 0.5.2 (BSD 2-clause licence)
                         LICENSE of the tag 0.5.2 of https://github.com/vasi/squashfuse
musl.txt                 musl 1.2.5 (MIT licence)
                         COPYRIGHT of musl-1.2.5.tar.gz, https://musl.libc.org
zstd.txt                 Zstandard 1.5.6 (BSD licence)
                         LICENSE of zstd-1.5.6.tar.gz, https://github.com/facebook/zstd
zlib.txt                 zlib 1.3.1 (zlib licence)
                         LICENSE of zlib-1.3.1.tar.gz, https://zlib.net
mimalloc.txt             mimalloc 2.1.7 (MIT licence)
                         LICENSE of the tag v2.1.7 of https://github.com/microsoft/mimalloc

libfuse, Copyright (C) 2001-2007 Miklos Szeredi and others, and its use in the start program are covered by the GNU
Lesser General Public License, version 2.1 (libfuse.txt), which lets you change libfuse and use the start program with
your own version of it. For that, QtRocket's release page, https://github.com/cthunter01/qtrocket2/releases, carries
beside the AppImage libfuse's source (fuse-3.15.0.tar.xz), squashfuse's (squashfuse-0.5.2.tar.gz) and the start
program's (type2-runtime-20251108.tar.gz), which holds the change it makes to libfuse (patches/libfuse/mount.c.diff) and
the scripts that build it. These build it in Alpine Linux 3.21, which provides musl, Zstandard, zlib and mimalloc; their
sources are at the addresses above. A start program built that way takes the place of the one in the AppImage: unpack
the AppImage with --appimage-extract, and pack the directory squashfs-root again with appimagetool
(https://github.com/AppImage/appimagetool) and its option --runtime-file.

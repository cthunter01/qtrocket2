# Textures

OpenRocket's built-in texture images, which the 3D view (Milestone 6) draws for the default appearances
(`rocket/DefaultAppearance`: a component without an appearance of its own in "3D Finished", every component in "3D
Unfinished", and the motors), compiled into `QtRocket_gui` by `gui/resources/CMakeLists.txt`. They are copied byte for
byte from OpenRocket's `swing/src/main/resources/datafiles/textures/` (commit 5f164fd0e).

The resource path of each is `:/textures` followed by its name as OpenRocket's `ResourceDecalImage` gives it (Java's
class path resource, `DefaultAppearance::Texture::resourceName` in the core): `/datafiles/textures/balsa.jpg` is
`:/textures/datafiles/textures/balsa.jpg`, `/datafiles/textures/motors/estes.jpg` is
`:/textures/datafiles/textures/motors/estes.jpg`. The code that loads them (the 3D view's built-in textures) relies on
this rule: a texture's resource is found from its name alone. A design whose archive holds an image of the same name
(OpenRocket's saver writes a built-in texture's bytes into the `.ork` when a component names it: the example "Parallel
booster staging" holds the first six below, byte-identical) is drawn with the design's image.

Part of OpenRocket, Copyright (C) 2007-2026 Sampo Niskanen and others, GNU General Public License version 3 or later
(`NOTICE`), like QtRocket.

| File (under `datafiles/textures/`) | Bytes | Image | SHA-256 | The default of (DefaultAppearance.java:74-90) |
| --- | --- | --- | --- | --- |
| `balsa.jpg` | 54032 | JPEG, 512 x 512 | `22fcd02a0dd8cf8703f12f520f76ba2c73d615f3ac14a4066fa7a83390e2f90d` | the fin sets (BALSA) |
| `chute.jpg` | 6686 | JPEG, 128 x 128 | `679e09ea0782660692eecad70770feadd00a0db68003c22b63c6caddb1d9db1b` | parachutes (CHUTE) |
| `hardboard.jpg` | 12599 | JPEG, 256 x 256 | `a1222fc268d8b257fb34fa65caee0e7fd734a68e1a808c91a985a525c94cb33f` | engine blocks (HARDBOARD) |
| `spiral-wound-alpha.png` | 2044 | PNG, 200 x 200, RGBA | `47764d585bbb3f04bcf28d372dd9d8a1f8a64641bf206afe7a72b9bb7b5fa0e2` | body tubes (ESTES_BT), inner tubes, couplers and tube fins (ESTES_IT), launch lugs (WHITE_BT) |
| `wadding.png` | 12495 | PNG, 128 x 128, palette | `60ea9baabe53113465c019a90ac98c1dc59942167bf8fb916359c98cf132a7de` | streamers, shock cords and mass components (WADDING) |
| `wood.jpg` | 43305 | JPEG, 512 x 512 | `4c5fe863a4ce7a7d6b93604ac89bbfc6146cc47dc01c805d57d09fa7288f08d4` | centering rings and bulkheads (WOOD) |
| `motors/aerotech.png` | 11850 | PNG, 256 x 256, RGBA | `2206008d849fcd2df02aea927a9e39ab2f76b9aa616695b6051a26950618a871` | AeroTech's motors (AEROTECH_MOTOR) |
| `motors/estes.jpg` | 21945 | JPEG, 256 x 256 | `bcb6214e87f3e5269f0dca14f0590c3cf6cd964f498548b95d9dbfccd50b0f70` | Estes' motors (ESTES_MOTOR) |
| `motors/klima.jpg` | 19834 | JPEG, 256 x 256 | `92658bf0e4ce85cc353a7a3fcc9dfb66ce94999e806f3a2a70d0e8a7ac526bf6` | Klima's motors (KLIMA_MOTOR) |
| `motors/reusable.png` | 10478 | PNG, 256 x 256, RGBA | `299ed8a7ba1c3b4286be9feb00de5295906347f7294de21109c24ffc231b9f99` | every other motor (REUSABLE_MOTOR) |

195,268 bytes in all. Not here: `cardboard.jpg`, which OpenRocket ships but never uses (its constant CARDBOARD is
`@SuppressWarnings("unused")`, DefaultAppearance.java:76-77, and the core does not port it), and the 50 MB of
OpenRocket's `swing/src/main/resources/textures/` (Photo Studio's backgrounds, flames and smoke).

Six of them are JPEG files: the program needs Qt's JPEG image plugin (`qjpeg`), which a Qt installation has and a
release must deploy with it.

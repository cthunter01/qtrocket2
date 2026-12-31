# The notices of the third-party parts of Qt

`qt_notices.py` writes `packaging/licenses/QT-THIRD-PARTY-NOTICES.txt`: every part of other authors in the files of Qt
that QtRocket's packages hold, with its copyright notices, its licence and that licence's text. The same script checks
the text against the Qt a package is made with. The text goes into the packages and into the program (Help > License).

It is written once, for a version of Qt, and committed; it changes only through this script. It needs Python 3.9 or
newer, nothing else, and starts no other program. The same Qt and the same sources give the same bytes.

## Where it comes from

- **Most of the parts**: Qt's own parts lists (its SBOM, SPDX 2.3), `sbom/qtbase-<version>.spdx.json` and
  `sbom/qtsvg-<version>.spdx.json` of an installed Qt. They name every file of Qt and what is linked into it. The script
  starts from the files a package holds (the table `SHIPPED`), follows the lists' relations `DEPENDS_ON` and `CONTAINS`,
  and stops at the other shared libraries. A part's name, version, copyrights and licence are what the list says; Qt has
  them from the `qt_attribution.json` files of its source, which each part's line "Listed in" names.
- **The parts that Qt's lists leave out**: a list names a part only where Qt's `CMakeLists.txt` says that a library
  holds it, and for nine parts of the Linux libraries it does not. They are in the table `UNLISTED`: seven Wayland
  protocols, one of them under the LGPL 2.1 (`appmenu`), and two sets of D-Bus interfaces. The script takes what it says
  of them from Qt's source.
- **The licence texts**: the files that those `qt_attribution.json` name in Qt's source. For a part that names none it
  is the text of the licence in the source's `LICENSES/`, and for a protocol without a `qt_attribution.json` the notice
  in its XML file. Line ends become LF, form feeds and the blank lines around a text go, nothing else changes.
- **One text for all three systems**: each part's line "In" says in which systems' files it is, and in which of them.

## Checking (the release build)

```sh
python3 -I tools/qt-notices/qt_notices.py --check --qt linux=<Qt>              # or macos=, windows=
python3 -I tools/qt-notices/qt_notices.py --check --qt linux=<Qt> --package <directory of the unpacked package>
```

`<Qt>` is the installed Qt, the directory with `sbom/`. The check ends with 1 and says why when

- the Qt has no parts list (then nobody knows what it holds; `packaging/windows/build-qt.ps1` configures Qt with `-sbom
  -sbom-json-required`, and qt.io's ready-made Qt has the lists);
- the Qt is of another version than the text;
- a part is missing in the text, or is in it and not in the Qt, or its version, copyright, licence or place differs;
- the text was changed by hand: its last line is the SHA-256 of all the lines above it;
- with `--package`: the package holds a file of Qt that `SHIPPED` does not name, or lacks one that it names.

The check reads no source. So it cannot see a licence text that Qt changed without changing the part's version, nor a
part that neither Qt's lists nor `UNLISTED` name. With all three Qt's and `--sources` it writes the whole text again,
which looks for such parts (below), and compares it byte for byte.

## Writing it (a new version of Qt)

It needs an installed Qt of each of the three systems, of which only `sbom/` is read, and Qt's source archives, unpacked
side by side as `qtbase-everywhere-src-<version>` and `qtsvg-everywhere-src-<version>`
(`packaging/licenses/release-sources.txt` has their addresses). aqtinstall fetches the Qt of every system on any
machine; QtRocket's `README.md`, "Installing Qt", says which aqtinstall can fetch the one for Windows.

```sh
aqt install-qt linux desktop 6.12.1 linux_gcc_64 --archives qtbase qtsvg --outputdir qt/linux
aqt install-qt mac desktop 6.12.1 clang_64 --archives qtbase qtsvg --outputdir qt/mac
aqt install-qt windows desktop 6.12.1 win64_msvc2022_64 --archives qtbase qtsvg --outputdir qt/windows
python3 -I tools/qt-notices/qt_notices.py --qt linux=qt/linux/6.12.1/gcc_64 --qt macos=qt/mac/6.12.1/macos \
    --qt windows=qt/windows/6.12.1/msvc2022_64 --sources qt/src
```

Before it writes, the script looks in Qt's source for what the text would leave out, and refuses with the list of it:

- an entry of a `qt_attribution.json` that is neither in the text nor in one of the tables below;
- a file of others (by Qt's list of its source, `sbom/<module>-<version>.source.spdx` of the Linux Qt) which no
  `qt_attribution.json` and no table covers;
- a Wayland protocol which Qt compiles into a shipped library and which the text does not name for that library.

Then find out from the `CMakeLists.txt` of Qt's source, or by searching the libraries for a name out of the file,
whether a shipped file holds it: `UNLISTED` takes it then, `ELSEWHERE_IN_QT` or `ELSEWHERE_DIRECTORIES` otherwise.

Read the difference with `git diff`: a new part or another licence is a decision, not a formality. Then raise the
version in `NOTICE` (the sentence on the packages' Qt, the two archives, and FreeType's year, which is that of its
version) and in `packaging/licenses/release-sources.txt`. The tests `LicenseTextsTest` hold `NOTICE` to the version of
this text.

## The tables in the script

- `SHIPPED`: the files of Qt in each package, by name. A change of a `packaging/<system>/Package.cmake` that adds or
  drops one goes here too; `--package` finds a difference.
- `NOT_IN_THE_LIBRARIES`: two parts which the lists reach and which no shipped file holds (`extra-cmake-modules` and
  `kwin`, CMake files of Qt's build).
- `UNLISTED`: the parts of shipped files which Qt's lists do not name, each with its system and its library or plugin.
  The script refuses an entry that Qt's lists name after all.
- `ELSEWHERE_IN_QT` and `ELSEWHERE_DIRECTORIES`: the parts of Qt's source which no shipped file holds, and what does.
- `NOT_IN_OUR_BUILD`: parts of a ready-made Qt that the Qt of a package lacks. There is one, the Vulkan API Registry on
  Windows: `build-qt.ps1` builds Qt on GitHub's machine, which has no Vulkan, and Qt then leaves it out. The text leaves
  Windows out of that part's line. The check takes the ready-made Qt too, with a note, but not with `--package`: the Qt
  given is the package's then, and must not hold a part that the text does not name for it.
- `CHOSEN`: the licence QtRocket takes where a part leaves the choice.

A part without a copyright line in Qt's list has none in the text; its licence text may name the holders.

## How it was proved (Qt 6.12.1)

Against qt.io's ready-made Qt of the three systems, `--check` passes (64 parts on Linux, 41 on macOS, 40 on Windows),
and with `--sources` the text comes out byte for byte, from the two archives that `release-sources.txt` names;
`--package` passes on an AppImage and a disk image of QtRocket 0.2.0. The Qt of the Windows package is built by
`build-qt.ps1` on GitHub; in its place a Qt 6.12.1 was cross-built with the script's options with MinGW, and its parts
lists give the 40 parts that the text names for Windows. The check refused, each with its reason: a Qt without a parts
list, another version of Qt, a part taken out, a changed version, a changed licence text, a missing file, the Qt of
another system, qt.io's Qt for Windows beside the package, and a package with a plugin more or less.

The names of the nine parts of `UNLISTED` were searched in the libraries: each Wayland interface is in the library that
the table names, and so are the D-Bus interfaces. Taking any of the nine out of the table, or a part out of the other
two, stops the writing.

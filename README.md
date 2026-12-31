# QtRocket

QtRocket is a model rocket design and flight simulation program: a C++23 re-implementation of
[OpenRocket](https://openrocket.info) (Java). It follows OpenRocket's design and algorithms: the component model
(nose cones, body tubes, fins, transitions, pods, inner tubes, recovery devices, mass components, ...), the
extended Barrowman aerodynamics, the mass and inertia calculations, the event-driven six-degree-of-freedom flight
simulation (Runge-Kutta steppers, staging, recovery, tumbling, ground hit), the ISA atmosphere, wind and gravity
models, the thrust-curve motor database and motor files (`.eng`, `.rse`), the `.ork` design files (it loads file
format versions 1.0 to 1.11 and writes 1.11, OpenRocket's current format), RockSim's design files (`.rkt`), the
component presets (`.orc` files) and the CSV export of flight data.

Version 0.2.0 is Milestone 1: the headless core, a Qt-free library (`QtRocket_core`), and the command-line tool
`QtRocket_cli`. Its results are checked against OpenRocket's own: golden data that OpenRocket computed for its 16
example designs and 13 test rockets (geometry, masses, aerodynamics, complete flights, re-saved files) and ports of
OpenRocket's unit tests. Milestone 2 adds the graphical program `QtRocket` (Qt 6 Widgets), which designs rockets
as OpenRocket's Design tab does, Milestone 3 its "Motors & Configuration" tab, the motor chooser with its thrust
curve plots, and the component presets with the parts library, and Milestone 4 its "Flight simulations" tab: the
simulations' settings, running them with progress and cancel, the design view's flight estimate, the plots of
their flight data and its CSV export. Milestone 5 completes the Design tab: the components' appearance with
their decal images, the scale of a design's parts, custom materials, the design view's calipers, view settings
and capture, the preview image in saved designs, the choice of theme, About and License; Milestone 6 adds the
design view's 3D views, drawn with OpenGL. Milestone 7 brings the analysis tools: the component analysis, the
rocket optimizer, custom expressions, the simulation extensions' settings and Monte Carlo analysis. Milestone 8 adds
the exchange with other programs and printing: the program imports RockSim designs, exports a design as a RockSim
file, with a warning for what such a file cannot hold, and its parts as an SVG drawing, and prints a design into a PDF
("Print design info": the full-size templates of the parts, the design report, the parts detail and the Monte Carlo
report); the exported files and the printed pages are checked against OpenRocket's own ([The GUI](#the-gui)).

<a id="install"></a>

## Install
The finished programs are on https://github.com/cthunter01/qtrocket2/releases, once a version is released: a zip for
Windows, a disk image for macOS and an AppImage for Linux. None of them needs Qt or anything else
([Packages](#packages)).

QtRocket is not code-signed, so Windows and macOS do not know who made it, stop it at the first start and ask you. That
does not mean something bad was found, and it does not promise that all is well either. Each new version is asked about
again.
- Windows: right-click the zip and choose Extract All, open the folder `bin` and start `QtRocket.exe`. If "Windows
  protected your PC" appears, click More info, then Run anyway.
- macOS: drag QtRocket from the disk image to Applications and open it there. At the first message click Done, not Move
  to Trash. Open System Settings > Privacy & Security, scroll down to Security and click Open Anyway. macOS asks once
  more: this time click Open Anyway (or Open), then confirm with an administrator's password or Touch ID. On macOS 14
  you can instead Control-click QtRocket, choose Open and confirm.
- Linux: make the AppImage executable (`chmod +x`) and double-click it. If nothing happens, install your system's
  package `fuse3`.

**The button or the choice is missing.** On a computer that a school or an employer manages, the administrator may have
closed this way. Please ask them.

**Your virus scanner names a threat, or Windows shows a red "Malicious file" window.** Do not click past it. Delete the
file, download it again from the release page and compare the checksum. If the message comes again, please report it
(https://github.com/cthunter01/qtrocket2/issues) with the scanner's name, the threat's name and the checksum. It can be
a false alarm, but we want to look before you run it.

**macOS says that QtRocket "is damaged".** This is another message than the usual one, and there is no Open Anyway for
it: the app does not match its own seal. Move it to the Trash, download it again and compare the checksum. If the
message comes again, please report it: then the fault is ours.

**Smart App Control.** Windows 11 can be set to run only programs that are signed or that Microsoft knows. Then QtRocket
does not run on that PC for now. The setting protects the whole PC, so we do not suggest turning it off for one program.

**The command-line tool alone, on macOS.** Fetch it in Terminal, with the version you want in place of `<version>`:

```sh
curl -LO https://github.com/cthunter01/qtrocket2/releases/download/v<version>/QtRocket-cli-<version>-macos-universal.tar.gz
tar xzf QtRocket-cli-<version>-macos-universal.tar.gz
```

<a id="requirements"></a>

## Requirements
- CMake 3.28+ and Ninja
- A C++23 compiler with `<print>`:
  - Linux: GCC 14+ or Clang 18+
  - macOS: Xcode 16.3+ or its Command Line Tools (Apple Clang 17+)
  - Windows: Visual Studio 2022 17.7+ (MSVC) with the "Desktop development with C++" workload
- Qt 6.12.1 or newer, for the GUI: the modules Core, Gui, Widgets, Svg, OpenGL and OpenGLWidgets (all of qtbase but
  Svg, which is qtsvg's), and Test for the tests. Many Linux distributions have an older Qt, which
  CMake refuses with a message that names it: [Installing Qt](#installing-qt) has the steps for each system. On a Mac,
  Qt 6.12.1 needs macOS 14.4 or newer. The 3D views need OpenGL 3.2 with the core profile at run time (macOS gives
  4.1); on Windows that takes the graphics card's own driver, as Qt's software OpenGL there (opengl32sw) is OpenGL 3.0.
  Without Qt, configure with `-DQTROCKET_BUILD_GUI=OFF` (for example
  `cmake --preset clang-debug -DQTROCKET_BUILD_GUI=OFF`): that builds the core and the command-line tool alone.
- Optional: clang-tidy, clang-format, llvm-cov/llvm-profdata (coverage), Doxygen (docs), ccache. On Linux, Xvfb's
  `xvfb-run` for the tests that draw with OpenGL (the ctest `gui.opengl`, which is left out without it; Fedora
  `xorg-x11-server-Xvfb`, Arch Linux `xorg-server-xvfb`, Debian and Ubuntu `xvfb`);
  with Xvfb the ctest `gui.start-splash` starts the program with its splash on an X server of its own (offscreen
  without it), and with `xdotool` too `gui.start-splash-click` and `gui.start-splash-key` end the splash. On macOS,
  clang-tidy comes from Homebrew (`brew install llvm`). Coverage uses Xcode's llvm-cov.

The libraries are taken from the system when installed, otherwise downloaded at configure time and built with the
project (`cmake/Dependencies.cmake`): pugixml (XML), minizip-ng with zlib (zip and gzip), SQLite (the motor
database) and fast_float (number parsing); GoogleTest and nlohmann_json for the tests only, rocketplot 0.8.0 (the
plots) for the GUI only. The release archives always build them from source.

<a id="installing-qt"></a>

### Installing Qt
At the end of December 2026 the systems' own packages have:

| System | Qt | |
| --- | --- | --- |
| Arch Linux | 6.12.1 | `sudo pacman -S qt6-base qt6-svg` |
| openSUSE Tumbleweed | 6.12.1 | `sudo zypper install qt6-base-devel qt6-svg-devel` |
| Fedora 44 and 45 | 6.11 | too old (Rawhide has 6.12.1) |
| Debian 13 | 6.8 | too old (Debian testing has 6.11) |
| Ubuntu 26.04 LTS, 26.10 | 6.10, 6.11 | too old |
| macOS, Homebrew | 6.12.1 | `brew install qtbase qtsvg` (ready built for Apple silicon only) |
| Windows | none | |

Where the system's Qt is too old or missing, install Qt 6.12.1 beside it in one of two ways:

- Qt's [online installer](https://www.qt.io/download-qt-installer-oss), which asks for a free Qt account: under
  Qt 6.12.1 choose "Desktop" on Linux, "macOS" on a Mac and "MSVC 2022 64-bit" on Windows.
- [aqtinstall](https://github.com/miurahr/aqtinstall), a Python program that fetches the same files without an account.
  On Debian and Ubuntu it first needs `sudo apt install python3-venv`, and on Fedora 45 `sudo dnf install python3-devel`
  (its Python is so new that pip compiles one of the packages). Then, on Linux (on a Mac the last line is
  `~/aqt/bin/aqt install-qt mac desktop 6.12.1 clang_64 --archives qtbase qtsvg --outputdir ~/Qt`):

  ```sh
  python3 -m venv ~/aqt
  ~/aqt/bin/pip install aqtinstall
  ~/aqt/bin/aqt install-qt linux desktop 6.12.1 linux_gcc_64 --archives qtbase qtsvg icu --outputdir ~/Qt
  ```

  On Windows its newest release, 3.3.0, does not find Qt 6.11 and newer; this commit of its development branch does
  (pip fetches it with Git):

  ```powershell
  py -m venv $HOME\aqt
  & $HOME\aqt\Scripts\pip install "git+https://github.com/miurahr/aqtinstall.git@4c759852b1108cc801d8e24979136b895b5155d4"
  & $HOME\aqt\Scripts\aqt install-qt windows desktop 6.12.1 win64_msvc2022_64 --archives qtbase qtsvg --outputdir C:\Qt
  ```

On Linux, Qt's own build needs OpenGL's headers and some libraries of the system, most of which a desktop has already:

- Fedora: `sudo dnf install mesa-libGL-devel mesa-libEGL fontconfig glib2 dbus-libs libxkbcommon-x11 libwayland-cursor
  libwayland-egl xcb-util-cursor xcb-util-wm xcb-util-keysyms`
- Debian and Ubuntu: `sudo apt install libgl-dev libegl1 libdbus-1-3 libfontconfig1 libglib2.0-0 libxkbcommon-x11-0
  libwayland-cursor0 libwayland-egl1 libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxcb-shape0`

CMake finds the system's Qt by itself. For a Qt elsewhere, name its directory, the one that holds `lib/cmake/Qt6`, in
the environment variable `CMAKE_PREFIX_PATH`; the presets take it over:

```sh
export CMAKE_PREFIX_PATH=~/Qt/6.12.1/gcc_64    # on a Mac: ~/Qt/6.12.1/macos
cmake --workflow --preset dev
```

```powershell
$env:CMAKE_PREFIX_PATH = "C:\Qt\6.12.1\msvc2022_64"
$env:PATH = "C:\Qt\6.12.1\msvc2022_64\bin;$env:PATH"    # the program and the tests load Qt's DLLs from there
cmake --workflow --preset dev-msvc
```

A build directory remembers its Qt, so the variable is needed only when it is configured for the first time;
`cmake --preset clang-debug -DCMAKE_PREFIX_PATH=<directory>` does the same without the variable. After a change of Qt,
configure anew: `cmake --fresh --preset <preset>`.

## Build
Linux and macOS:
```sh
cmake --workflow --preset dev          # configure + build + test, Clang Debug
./build/clang-debug/bin/QtRocket_cli --help
./build/clang-debug/bin/QtRocket       # the GUI; on a Mac: open build/clang-debug/bin/QtRocket.app
```

Windows, from a **Developer PowerShell for VS** (Ninja needs MSVC's environment; VS Code's CMake Tools and
Visual Studio set it up themselves):
```powershell
cmake --workflow --preset dev-msvc     # configure + build + test, MSVC Debug
.\build\msvc-debug\bin\QtRocket_cli.exe --help
.\build\msvc-debug\bin\QtRocket.exe     # the GUI
```

| Preset | Platforms | What it is |
| --- | --- | --- |
| `clang-debug`, `clang-release` | Linux, macOS | Everyday builds (Apple Clang on macOS) |
| `gcc-debug`, `gcc-release` | Linux | Everyday builds |
| `msvc-debug`, `msvc-release` | Windows | Everyday builds |
| `asan` | Linux, macOS | Clang Debug with AddressSanitizer + UndefinedBehaviorSanitizer. Its workflows `asan-core` and `asan-gui` build and test the core's and the GUI's halves, as CI does |
| `tsan` | Linux, macOS | Clang RelWithDebInfo with ThreadSanitizer |
| `tidy` | Linux, macOS | Clang Debug running clang-tidy on every file; findings are errors. Its workflows `tidy-core` and `tidy-gui` build and test the core's and the GUI's halves, as CI does |
| `coverage` | Linux, macOS | `cmake --workflow --preset coverage` writes `build/coverage/coverage/html/index.html` |
| `ci-gcc`, `ci-clang`, `ci-msvc` | as their compiler | Release builds with warnings as errors, as run in CI |
| `dist-linux`, `dist-macos`, `dist-windows` | Linux, macOS, Windows | The packages, with the GUI and its Qt (see [Packages](#packages)). The workflows `package-linux`, `package-macos` and `package-windows` make them without building the tests |

A preset exists only on the platforms it supports; `cmake --list-presets` shows the ones for this machine.
Each workflow preset (`dev`, `dev-msvc`, `ci-gcc`, `ci-clang`, `ci-msvc`, `asan`, `asan-core`, `asan-gui`, `tsan`,
`tidy`, `tidy-core`, `tidy-gui`, `coverage`) configures, builds and tests in one command, and the `dist-*` ones also package.
Separate steps: `cmake --preset <p>`, `cmake --build --preset <p>`, `ctest --preset <p>`.

CI (GitHub Actions) builds and tests on all three in eight jobs: Linux (`ci-gcc`, `ci-clang`, and `asan` and
`tidy` in two jobs each, the workflows `asan-core` and `asan-gui`, `tidy-core` and `tidy-gui`, which build and test
the core's and the GUI's halves), macOS (`ci-clang`) and Windows (`ci-msvc`), with the GUI: against the newest Qt
on Linux (Arch Linux's packages) and Qt 6.12.1, the oldest Qt supported, on macOS and Windows. A ninth job checks
the formatting (clang-format). A push to a branch named `packaging/...` starts none of them. The tests that draw with
OpenGL (`gui.opengl`) run on Linux under Xvfb (Mesa's llvmpipe) and must pass there; macOS runs them too (Apple's
software renderer), and skips them where no OpenGL context can be made, and those that need a window on macOS 26 and
newer, where Qt refuses that renderer in one. Windows CI leaves them out: Qt's software
OpenGL there (opengl32sw) is OpenGL 3.0, without the 3.2 core profile the 3D view needs.
The `tsan` preset runs in no CI job: it is run locally after a change to the simulations or their threads.

API docs: `cmake --build --preset clang-debug --target docs`, then open `build/clang-debug/docs/html/index.html`.

<a id="the-gui"></a>

## The GUI
`QtRocket` is the graphical program. It follows OpenRocket's GUI: its windows, dialogs, texts and rules.
Milestones 2 to 6 give it what OpenRocket's "Rocket design", "Motors & Configuration" and "Flight simulations" tabs
offer but the analysis tools, custom expressions and the configuration of simulation extensions; Milestone 7 adds
them: the component analysis, the rocket optimizer and custom expressions (the Tools menu), Monte Carlo analysis, and
the simulation extensions' "Add extension" menu and configuration dialogs. Milestone 7's code is complete; the checks
of these tools by hand, on Linux, macOS and Windows, are still to come. Milestone 8, whose code is complete too, adds
to the File menu the import of RockSim designs, the export of a design as a RockSim file, the SVG export of its parts
and Print design info. What the GUI has ([docs/gui-differences.md](docs/gui-differences.md) lists what comes later):

- A window per design: the component tree beside the buttons that add components, and below them the design view,
  the rocket from the side, the top or the back, with zoom, rotation, rulers, the CG and CP, the stage and flight
  configuration selectors, and the length, diameter, masses, stability, CG and CP over the figure; the calipers,
  two lines that measure distances along or across the rocket and snap to the components' edges and points; the
  view's background and text colours (View settings), and its image saved as a PNG file or put on the clipboard
  (Capture).
- The design view's 3D views, drawn with OpenGL: "3D Figure" (the components in their 2D colours, the body tubes
  and transitions see-through), "3D Unfinished" (each kind of component's default look, the body tubes
  see-through) and "3D Finished" (the paint and decal images of the Appearance tab). The rocket turns with a
  left drag, pans with the middle button, Ctrl or the pan button, and zooms with the wheel or the zoom box; a
  right drag turns the light, and F fits the rocket in again. A click selects as in 2D, and the selection is
  outlined; the information overlay and the CG and CP carets show over the view. The views have transparency,
  surface roughness, multisample anti-aliasing (MSAA) and FXAA, and on request shadows and ambient occlusion;
  View settings sets each design's 3D colours, level of detail and effects, and its Advanced tab shows the
  origin axes, the light and the rotation pivot. Capture takes the 3D view that shows, with the overlay. A saved
  design's preview image is the view the preference FilePreviewViewType names (the 2D side view unless it is
  set; as in OpenRocket, no page of the preferences sets it), a 3D view only while the window shows it.
- The configuration dialog of every kind of component, also for several components at once: the shape, the
  placement, materials (also custom ones, made in the material box), the motor mount tab, the stage's separation
  and recovery tabs, the Override (mass, CG, CD), Appearance and Comment tabs, and the freeform fin editor (point
  table, dragging points, its own undo, CSV export, import from an image, Scale Fin). The Appearance tab sets the
  colour and line style the design view draws a component in, and the paint, shine, opacity and decal image of
  its 3D appearance, which "3D Finished" shows and the design file keeps: an image chosen from a file, edited
  in the user's graphics editor, which QtRocket starts and watches, or a blank one sized to the surface it
  covers, with a fin set's outline drawn on it if asked ("Create texture").
- Scale: the entire rocket, the selected components, or the selection with all its subcomponents, by a
  percentage or from one length to another, with the explicit masses and the offsets between components if
  asked; from the Edit menu, the components' popup menus, the configuration dialog's menu and the freeform fin
  editor.
- SVG export: the outlines of the parts to cut (fins, centering rings, bulkheads, nose cone and transition
  profiles, ...), at full size on one sheet for a laser cutter or a drawing program, with File > Export as > SVG,
  or "Export as SVG" in the components' popup menu and the configuration dialog's menu for the selected ones; its
  options are the components to draw, the stroke's colour and width, crosshairs, labels and the spacing between
  the parts.
- Print design info (the File menu): a PDF of what is ticked, of the whole rocket or stage by stage: the full-size
  templates (nose cones, transitions, centering rings, fins and the fin marking guide), the design report, the parts
  detail and the Monte Carlo analysis report, on the paper and in the template colours of its settings. "Preview &
  Print" opens it in the system's PDF viewer, from which it is printed, and "Save as PDF" writes a file. Simulations
  that are out of date and Monte Carlo analyses still missing can run first.
- Component presets: the preset box and "Parts Library" of every component that takes one, with OpenRocket's
  5228 bundled parts and the user's own `.orc` files: a table to filter by text and by the neighbours'
  diameters, to sort, and to mark favourites, which the preset box lists.
- The "Motors & Configuration" tab: the flight configurations (new, rename with `{motors}` and the like,
  delete, duplicate) and their tables of motors, recovery and stages, with the ignition, deployment and
  separation dialogs and the motor mounts.
- The motor chooser: OpenRocket's motor database and the user's own thrust curve files, searched by text and
  filtered by manufacturer, impulse class, diameter and length (also the mount's), the thrust curve, delay and
  details of each motor, and the plot of its thrust curves (zoom, pan, export to PNG, JPEG, SVG, PDF or CSV).
- The "Flight simulations" tab: the design's simulations in a table (status, warnings and the key figures of
  each flight, sorted by any column, with a choice of columns kept in the design), New, Edit, Run, Monte Carlo,
  Delete and Plot / Export, cut, copy (also as text on the system clipboard), paste and duplicate, and the
  table's export to a CSV file.
- Monte Carlo analysis of a simulation (the tab's Monte Carlo button): its setup (the number of dispersed runs,
  the master seed, and the distribution and spread of each of the 13 uncertain inputs, from the wind to the
  deployment timing, kept in the design), the nominal and dispersed trajectories flown on every thread with
  progress and Cancel, and the results: the landing points of each landing body on a chart that pans and zooms,
  with the nominal and mean landings, the 1, 2 and 3 sigma ellipses, a summary of the dispersion and the table of
  the runs, sorted by any column; the flight metrics of each flight branch (the apogee, the maximum velocity,
  acceleration and Mach number, the time to apogee, the flight time and the landing velocity) in a table, with a
  histogram or a box plot of each; the chart shown exported as a PNG image and all the runs as a CSV file, and
  the last analysis shown again without a new run ("Plot cached analysis").
- The settings of a simulation, in its settings dialog (also for several simulations at once): the launch
  conditions (the launch site and rod, the atmosphere, the average wind or a wind profile of several altitudes,
  edited in a table beside its plot or imported from a CSV file), the simulation options (time step, geodetic
  calculations, gravity, random seed, aerodynamic lookup tables and the simulation's extensions, added through the
  Add extension menu or copied from another simulation: Air-start, Roll Control and Stop Simulation, which have
  configuration dialogs, CSV Save, Print Simulation and the damping moment coefficient), the thresholds of the
  recovery warnings, and for a simulation with results its Plot data and Export data tabs.
- Runs: the simulations run on as many threads as the processor offers, with the run dialog's progress and
  Cancel (a cancelled simulation keeps its earlier results). The design view of every window shows the flight
  estimate of the selected flight configuration (apogee, maximum velocity and acceleration), run in the
  background whenever the design changes.
- Plots: OpenRocket's nine preset plots of a simulation's flight data, or the quantities chosen, on two y axes,
  with the flight events and the stages (zoom, pan, image export); the export of the flight data to a CSV
  file, the quantities, units, stage and format chosen.
- Edit: undo and redo, cut, copy, paste, duplicate, delete, move up and down, dragging components in the tree
  (also from one window to another), hiding and showing components, disabling and enabling stages, and
  selecting the components of the same colour.
- File: New, Open (the `.ork` and `.rkt` files `QtRocket_cli` reads), Open recent, Open example (OpenRocket's 16
  example designs), Import > RockSim (a `.rkt` design, with the warnings of what could not be read; Save then
  writes it as an `.ork` file), Save, Save as (with the design information; a saved design holds a preview image,
  as OpenRocket's do), Export as > RockSim (the design as a `.rkt` file: before it is written a warning that the
  format does not hold everything, which the preferences can turn off, and then what was left out), Export as > SVG,
  Save decal images, Print design info, Export simulation table as CSV file, Properties, Close design and Quit.
- Preferences: the theme ("Auto (detect)", the platform's look, Light or Dark), the UI scale and font size, the
  units, the design options, the defaults of new simulations (their options, launch conditions and warning
  thresholds), the user's thrust curve and component preset files, "Open last design file on startup", the
  automatic Parts Library, the user's own materials (the Materials page), the graphics editor of decal images
  and the 3D views' defaults (the Graphics page: "Enable 3D Graphics", the level of detail, the effects and the
  drag sensitivity).
- Tools > Component analysis: the design's components at chosen conditions (wind direction, angle of attack, Mach
  number, roll rate, or the worst wind direction), in tables of their stability (masses, CG, CP, CNa), drag and roll
  coefficients, and a sweep of one condition over a range, plotted (OpenRocket's plot of the total drag
  coefficient over the Mach number, or the quantities and components chosen) or written to a CSV file.
- Tools > Rocket optimization: OpenRocket's optimizer, which changes the chosen values of a copy of the design
  (lengths, masses, motor and deployment delays, ...) within their ranges to reach the highest, lowest or a given
  value of a flight quantity (the apogee, a velocity, the flight time, the landing distance, ...) or of the
  stability, within the chosen stability limits, its figure redrawn at every step and the flights of each step
  flown at once on every thread; the path plotted or saved as a CSV file, and the result applied to the window's
  design in one undo step, or the copy reset.
- Tools > Custom expressions: the design's own flight data quantities, formulas of the others built with the
  Expression Builder or imported from another design, computed in every run and offered in the plots and
  exports.
- Help: Bug report (a text with what the developers need to know, to complete and to paste into a new issue at
  https://github.com/cthunter01/qtrocket2/issues; QtRocket sends nothing by itself), License (the licence texts
  QtRocket ships) and About.

`QtRocket [file...]` opens the design files it is given, each in a window of its own; without one it opens the most
recent design when the preference "Open last design file on startup" is set, and a New design otherwise. On macOS, the
files the Finder asks it to open open too. `QtRocket --version` prints its version and `QtRocket --help` its options,
also without a display; on Windows the program has no console of its own, so their text shows only when it goes to a
file or a pipe (`QtRocket.exe --version | more`). The program finds the motor database, the component presets and the
example designs in `<directory of the program>/../share/QtRocket`, as `QtRocket_cli` does (in the macOS application, in
`QtRocket.app/Contents/Resources/QtRocket`); the build tree has them there. It reads the user's own thrust curves
(`.eng`, `.rse`, `.zip`, `.db`) and component presets (`.orc`) from the files and directories listed under Preferences >
General, by default the folders `ThrustCurves` and `Components` of its data directory, which it makes at start while the
lists are unset: `~/.local/share/QtRocket` on Linux (under `$XDG_DATA_HOME` when that is set), `~/Library/Application
Support/QtRocket` on macOS, `%LOCALAPPDATA%\QtRocket` on Windows. A change of the lists takes effect at the next start.
The thrust-curve and preset files whose contents it cannot import are listed in a message after the first window opens;
other problems (a listed file that is missing or cannot be opened) are not shown, as OpenRocket only writes them to its
log, and special files such as named pipes are skipped.

It needs a desktop and, at run time, the Qt it was built with (Qt 6.12.1 or newer, the modules of
[Requirements](#requirements); on Windows, Qt's `bin` on `PATH`). By default it uses the platform's widget style
and follows its light or dark scheme. Its preferences are kept in an INI file: `~/.config/QtRocket/QtRocket.ini`
on Linux (under `$XDG_CONFIG_HOME` when that is set) and macOS, `%APPDATA%\QtRocket\QtRocket.ini` on Windows;
OpenRocket's preferences are not read. The [packages](#packages) bring their Qt with them.

[docs/gui-differences.md](docs/gui-differences.md) lists every difference from OpenRocket's GUI that a user can
notice: the OpenRocket bugs QtRocket fixes, editing several components at once, and the smaller differences of
each window, with what comes in later milestones.

## The command-line tool
`QtRocket_cli` loads `.ork` designs (and RockSim's `.rkt` designs, which come without simulations), prints their
key figures, runs their simulations and lists motors. The designs find the component presets they name among the
bundled ones (`info` and `simulate` read them; the user's own preset and thrust curve files are the GUI's only):

```sh
QtRocket_cli info "data/examples/A simple model rocket.ork"
QtRocket_cli simulate "data/examples/A simple model rocket.ork" --calm --time-step 0.01 --csv flight.csv
QtRocket_cli simulate "data/examples/Two stage high power rocket.ork" --all --seed 42
QtRocket_cli motors --search "estes c6"
```

`QtRocket_cli --help` prints:

```text
Usage: QtRocket_cli <command> [options]

Commands:
  info FILE [--config NAME|NUMBER] [--mach M] [--db FILE]
      Print the length, the masses, the CG, the CP and the stability of every
      flight configuration of the design FILE, or of the one --config names
      (its exact name, else its number as 'info' prints it: 0 is the default
      configuration). The CP is computed at Mach M (default 0.3).

  simulate FILE [--sim NAME|NUMBER | --all] [--calm] [--seed N]
           [--time-step S] [--csv OUT] [--db FILE]
      Run the first simulation of the design FILE, the one --sim names (its
      exact name, else its number from 1), or with --all every simulation, and
      print the summary, the events and the warnings of each flight. The
      design's custom expressions are columns of the flight data.
        --calm         no turbulence: the standard deviation of the wind is 0
                       (the average wind stays)
        --seed N       the random seed (default: a new one, unless the design
                       fixes one; the seed used is printed)
        --time-step S  the time step in seconds, from 0.0001 to 10
        --csv OUT      write the flight data of the first branch to the CSV
                       file OUT; with several simulations, simulation N writes
                       to OUT with -N before its extension

  motors [--search TEXT] [--db FILE]
      List the motors of the motor database: all, or those whose manufacturer,
      designation, common name or case contains every word of TEXT (ignoring
      case).

  motors --load FILE
      List the motors of a motor file (.eng, .rse, .zip or .db).

  --version
      Print the version.

  --help
      Print this help.

--db FILE reads the motors from the motor database FILE instead of
motors/initial_motors.db in the data directory (share/QtRocket beside the
directory of the program; in the macOS application,
Contents/Resources/QtRocket). 'info' and 'simulate' read the component
presets of components/ in the data directory, where a design finds the
presets it names.

Every value is printed in SI units. The warnings of a load go to the standard
error.

Exit codes:
  0  success
  1  usage error: a wrong command, option or value, or a simulation or flight
     configuration the design does not have
  2  a design file or a motor file cannot be loaded
  3  a simulation fails or is aborted
  4  an output file or the standard output cannot be written, or the motor
     database cannot be read
  5  internal error
```

`info` prints, per flight configuration, the length, the masses with and without motors, the CG, the CP and CNα,
the worst CP and the stability in calibers. `simulate` prints the summary (apogee, velocities, acceleration, Mach
number, times, ...), the flight events and the warnings of each simulation, and the random seed it used, so that
`--seed` repeats the flight. Each flight computes the design's custom expressions, as OpenRocket's run dialog does
(an expression that cannot be computed gives NaN where OpenRocket's run ends with an error). A CSV file holds every
column of the flight data of the first branch except the computation time, the custom expressions last, as
OpenRocket's CSV export writes it with the options its export dialog starts with (each column in its default unit,
`#` comments, the flight events between the rows). The tool never changes a design file; lines always end with
`\n`, on Windows too.

## Data files and the installed layout
`data/` holds what QtRocket ships, copied unchanged from OpenRocket but for one font:
- `data/motors/initial_motors.db`: the thrust-curve motor database (SQLite), and `data/motors/metadata.json`,
  whose version the motor chooser shows ("Motor DB version").
- `data/components/`: the component presets (31 `.orc` files, 5231 parts, of which the database keeps 5228):
  `database/`, the 16 files of the [openrocket-database](https://github.com/openrocket/openrocket-database)
  (Apache License 2.0, with its `LICENSE` and `README.md`), and `internal/`, OpenRocket's 15 legacy files.
- `data/examples/*.ork`: OpenRocket's 16 example designs.
- `data/fonts/dejavu/`: the fonts of the printed pages, with their `LICENSE` and `README`: DejaVu Serif, for the
  reports, and DejaVu Sans, for the parts' templates and the charts (OpenRocket ships the Serif alone; the Sans is
  from the fonts' own release). The program `QtRocket` also has both embedded.

An installation, the Windows zip and the archives of the command-line tool have this layout, as far as each holds the
files (the AppImage has it below `usr/`; the macOS application has a bundle's):

```text
bin/QtRocket, QtRocket_cli
share/QtRocket/motors/initial_motors.db, metadata.json
share/QtRocket/components/database/*.orc, LICENSE, README.md
share/QtRocket/components/internal/*.orc
share/QtRocket/examples/*.ork
share/QtRocket/fonts/dejavu/DejaVuSans.ttf, DejaVuSerif.ttf, LICENSE, README
share/doc/QtRocket/LICENSE, NOTICE, README.md
share/doc/QtRocket/LGPL-3.0.txt, QT-THIRD-PARTY-NOTICES.txt      (with the GUI)
```

`QtRocket_cli` finds its data beside itself, in `<directory of the program>/../share/QtRocket` (in the macOS
application, in `Contents/Resources/QtRocket`), so an archive works wherever it is unpacked. The build tree has the same
layout: building the programs copies `data/` to `build/<preset>/share/QtRocket/`. `--db FILE` reads another motor
database instead. A system installation uses the standard directories (`cmake --install build/<preset> --prefix <dir>`).

## Tests
The core's tests are in `QtRocket_core_tests` (GoogleTest, `tests/core/<subsystem>/`), plus the tests that run
`QtRocket_cli` as a program and check its exit codes, output and files (`tests/core/cli/`). The GUI's tests are in
`QtRocket_gui_tests` (GoogleTest with QtTest's helpers, `tests/gui/<area>/`); they run on Qt's offscreen platform,
so no window appears. The exit suites check the GUI as a whole against OpenRocket (`tests/gui/exit/`):
`FromScratchExitGolden` designs a rocket from scratch through the GUI alone (the add buttons, the dialogs' fields,
undo, copy and paste, Save as), then compares every step and the saved file with what OpenRocket's own GUI code did
with the same steps (`tools/openrocket-gui-reference/`); `FlightConfigurationsExitGolden` does the same in the
"Motors & Configuration" tab, with two designs (that reference design and a two-stage example): the tab's
buttons and tables, the ignition, deployment and separation dialogs, the motor chooser, renames, undo and redo,
Save as; `OpenDesignsExitGolden` opens OpenRocket's 16 examples, the 49 re-saves of its golden harness and that
reference design in QtRocket's windows and compares the tree, the dialogs' fields, the figure, the information
overlay, the "Motors & Configuration" tab, the "Flight simulations" tab and the settings dialog of every
simulation with OpenRocket's golden data and OpenRocket's own tabs and dialog; `OpenDesignsExitGoldenPartsLibrary`
opens the parts library of every component of the examples that takes presets and compares it with OpenRocket's;
and `OpenDesignsFlightBlockExitGolden` opens each of those designs with the design view's flight estimate on and
compares its flight block with OpenRocket's, and `OpenDesignsFlightBlockRunExitGolden` what the estimate then runs
for the four designs whose estimate runs. `SimulationsExitGolden` does in the "Flight simulations" tab what
`FlightConfigurationsExitGolden` does in its tab, on the design OpenRocket saved at the end of that tab's first
scenario: the tab's buttons, the Edit menu's cut, copy, paste and duplicate, the table's columns, the settings
dialog of one simulation and of two at once with the wind profile editor, the wind import and the aerodynamic
lookup dialog, the confirmations, undo and redo, Save as; every run the dialogs start is cancelled before it
begins. `FromScratchReferenceGolden`, `FlightConfigurationsReferenceGolden` and `SimulationsReferenceGolden` (in
`QtRocket_core_tests`) check the references these suites compare with: each the record of its scenario, made by
the OpenRocket of the other goldens, and OpenRocket's save loaded by QtRocket into OpenRocket's state.

Milestone 5's exits: `OpenDesignsExitGolden` also compares the Appearance tab of every massive component of its
designs, and what "Components of same color" selects in them, with OpenRocket's; `OpenDesignsExitGoldenDecals`
the decal images of each example, its "Select decals" dialog and the files "Save decal images" writes;
`PreferencesDialogGolden` the preferences dialog's pages, reached through its tabs; and
`DesignTabChecklistGolden` looks for every entry of OpenRocket's Design tab (its menus and popup menus, the
design view, the configuration dialog of every kind of component, the preferences and the dialogs the tab
opens: 2326 entries, from `tools/openrocket-gui-pins`' `design-tab` family) in QtRocket's windows, where one may
be missing only with the milestone that brings it or as not planned (the tables of
`tests/gui/exit/DesignTabChecklistTables.cpp`). The exits that save a design check that the file holds the
preview image second, a PNG 1000 pixels wide and 600 to 800 high. `DesignTabExitGolden` does in the Design tab
what `SimulationsExitGolden` does in its tab, on the design OpenRocket saved at the end of that tab's scenario
(the reference scenario `design-tab-edits`): the Appearance tab of the configuration dialog (the 2D colour and
line style with "Save as default style", the outside's paint, shine and opacity and the inside's paint, two
decal images chosen with "Select file" or in the texture box, a decal's scale, offset, rotation and edges), the
material box's "Add custom material", the freeform fin editor's Scale Fin, Edit > Select > Components of same
color, Edit > Scale (also cancelled), the Materials page of the Preferences (New, Edit, Delete, Revert all), View
settings (Save as Default, Cancel), "Save decal images" of each image alone, under the other's name, and of both with
the question whether to overwrite, undo and redo, Save as. After every step it also compares the questions as their
dialogs showed them, the design's and the user's materials, the saved default styles, the design view's colours of the
design and for new designs, and the exported images with what OpenRocket showed; `DesignTabReferenceGolden` (in
`QtRocket_core_tests`) checks its reference as the other reference suites check theirs.

Milestone 6's exits: `OpenDesigns3DExitGolden` opens the 66 designs of `OpenDesignsExitGolden` and switches each
design view to "3D Figure", "3D Unfinished" and "3D Finished" on the tests' 3D backend, which records what the
view would draw without OpenGL: the frames' objects, materials and draws, the camera, the components a click picks
and selects, and the overlay, compared with what OpenRocket's own 3D classes make of the same designs (the
`figure3d-materials` and `figure3d-scene` tables of `tools/openrocket-gui-pins`); `DesignTabChecklistGolden` also
finds the 3D views' entries of the inventory, and `TheViewCombosItemsAreOpenRockets` the view box's items. The gl
exit draws with OpenGL: in design windows, `OpenDesigns3DExitOpenGlEach` shows three examples in the three 3D
views, captures them and comes back from 2D, and `OpenDesigns3DExitOpenGl` saves a design whose preview is its 3D
view and closes a window with a live 3D view; `RocketPanel3DStressOpenGl` runs the two ports of OpenRocket's
`RocketPanel3DStressTest`, which `RocketPanel3DStressTest` also runs on the tests' backend. The core's
`Figure3DMeshGolden`, `Figure3DMaterialGolden` and `Figure3DSceneGolden` compare the meshes, the materials and
their draws, the camera and the picks of every design with OpenRocket's (the `figure3d-meshes`,
`figure3d-materials` and `figure3d-scene` tables), with QtRocket's fixes of OpenRocket's bugs recorded there.
`DesignView3DExitGolden` does in the design view's 3D views what `DesignTabExitGolden` does in the Design tab, on
the design OpenRocket saved at the end of that tab's scenario (the reference scenario `design-view-3d`, which
OpenRocket ran with its own 3D view, drawn with OpenGL on a virtual display), in a design window on the tests' 3D
backend whose 3D view has the size of OpenRocket's: the view box's three 3D views, clicks on the 3D view that
select a component, add one with Shift or Ctrl or take one out with Ctrl, a click on nothing and a double click
that opens a configuration dialog, the zoom box, "Zoom to fit" and the key F, the pan mode's toggle and Escape,
View settings' 3D colours, "3D Rendering" box and Advanced tab with "Save as Default" and Cancel, the Graphics page
of the Preferences with "Enable 3D Graphics" and the view box of the window File > New then makes, Save as. After
every step it compares the selection, the view box, the ribbon (the pan toggle, the rotation control, the calipers'
toggle, the zoom box), the 3D view's size and, after a view chosen, a zoom, "Zoom to fit" or F, its camera, the
questions of the dialogs, and the design's and the application's 3D settings with what OpenRocket showed, and
then the save; `DesignView3DReferenceGolden` (in `QtRocket_core_tests`) checks its reference as the other
reference suites check theirs.

Milestone 7's exits check the analysis tools, each over designs opened through File > Open and reached through
its Tools item or button, against OpenRocket's own dialogs over the same designs (the `component-analysis`,
`custom-expressions`, `simulation-extensions`, `landing-dispersion` and `optimizer` tables of
`tools/openrocket-gui-pins`): `ComponentAnalysisExitGolden` shows the component analysis of the 16 examples at three
sets of conditions, plots its default plot and exports a sweep; `CustomExpressionsExitGolden` shows the Custom
Expressions dialog and the Expression Builder over three designs OpenRocket saved, makes New, Edit, Up, Down,
Delete and Import, and runs "A simple model rocket" with five expressions, whose columns it finds in the run's plot
and export tabs and in its save; `SimulationExtensionsExitGolden` shows the Simulation options tab of every
simulation of "Simulation extensions" and "Simulation scripting" with the Add extension menu and the configuration
dialogs, configures, copies and deletes extensions, undoes and redoes that, saves and opens the design again, and
flies extensions added through the menu; `MonteCarloExitGolden` shows the Monte Carlo button and setup dialog of
the 16 examples and keeps their settings through a save, shows the results dialog over OpenRocket's own results of
four analyses, runs an analysis of five runs (its structure and CSV file only) and refuses the Roll Control
simulations; `OptimizerExitGolden` offers the parameters to optimize of the 16 examples, runs seven stability
optimizations through the dialog's widgets along the core's optimizer goldens, then saves the path and applies a
result with Undo; `OptimizerFlightGoalGolden` runs an optimization of the apogee through the dialog (its first ten
steps) and `OptimizerSavePathGolden` compares Save path's files with OpenRocket's own. In `QtRocket_core_tests`,
`ComponentAnalysisGolden` compares the component analysis of the examples and the test rockets (its tables, sweeps
and CSV export) with OpenRocket's; `CompiledCustomExpressionGolden`, `CustomExpressionChecksGolden` and
`CustomExpressionSimulationListenerGolden` the custom expressions with OpenRocket's on a table of expressions and
on the stored flights of four examples computed again; `MonteCarloGolden` replays four of OpenRocket's
landing-dispersion analyses run by run from its own samples (QtRocket's random numbers draw other samples from a
seed), as one ctest test in one process; and `OptimizerGolden` compares eight of OpenRocket's optimizations, their
paths and evaluations. Where QtRocket fixes an OpenRocket bug, the comparison expects the fixed answer.
`AnalysisToolsExitGolden` does with the analysis tools what `DesignView3DExitGolden` does in the 3D views, on the design
OpenRocket saved at the end of that suite's scenario (the reference scenario `analysis-tools`), in the application's own
window: Tools > Custom expressions with the Expression Builder and its operator and variable selectors (New, Edit, Up,
Down, Delete, and an Edit and a New cancelled), the simulation settings dialog's "Add extension" menu with the
configuration dialogs of Air-start, Roll Control and Stop Simulation, "Copy extension", Configure and Delete, the Monte
Carlo setup dialog closed without a run, Tools > Component analysis' conditions, Tools > Rocket optimization with a
stability optimization run to its end and Apply optimization, Save as. After every step it compares the custom
expressions, every simulation's extensions and Monte Carlo settings, the design view's conditions, the open dialog and
the questions of the dialogs with what OpenRocket showed, and then the save; `AnalysisToolsReferenceGolden` (in
`QtRocket_core_tests`) checks its reference as the other reference suites check theirs. A Monte Carlo analysis and an
optimization with a flight goal stay out of that scenario, as their flights are not the same in the two programs.

Milestone 8's exits: `RockSimImportExitGolden` imports OpenRocket's ten RockSim test files and an old
RockSim export of its own (`tests/data/rkt/`) through File > Import > RockSim and compares the warnings, the
design and its tree, and the `.ork` file File > Save then writes, with OpenRocket's import of the same file;
`SvgExportExitGolden` opens the 16 examples and two synthetic designs through File > Open and exports the sheets
of their parts through File > Export as > SVG and one part through the configuration dialog's menu,
`SvgExportExitGoldenSingles` each part of the examples alone through the component tree's popup menu, and
`SvgExportExitGoldenDialog` one design through the real options dialog, and compare the files with OpenRocket's (the
examples' byte for byte); `SvgOptionsDialogGolden` compares that dialog with OpenRocket's own.
`RockSimExportExitGolden` opens the 16 examples and four synthetic designs through File > Open, exports each through
File > Export as > RockSim, twice, and compares the file with OpenRocket's (with QtRocket's fixes) and what the export
warns of with what the format cannot hold; `RockSimExportExitGoldenCancelled` cancels the format's warning, which
writes nothing. Printing's exits open designs through File > Open too and print them through File > Print design info:
`PrintExitGoldenDesigns` every design of the print goldens (the 16 examples and the synthetic ones), with "Save as
PDF" and with "Preview & Print", and compares what is printed on the pages with OpenRocket's and the PDF's pages with
the printed ones; `PrintExitGolden` prints one with its figure turned, and on another paper, and leaves the print in
every way there is (a question cancelled, a file that cannot be written, a viewer that does not start, the window
closed); `PrintExitGoldenMonteCarlo` prints the Monte Carlo report of OpenRocket's own results of four analyses, and
`PrintExitGoldenMonteCarloFlow` one whose analysis runs on the way (its structure only), and one that leaves out the
simulations with Roll Control, which an analysis refuses. The parts of the pages are compared with OpenRocket's too:
`PrintItemPaintGolden` and `PrintTemplatesPagesGolden` what is painted of the templates and of their pages,
`PrintReportPagesGolden` and `MonteCarloReportPagesGolden` every painted page of the reports, the figure and the
charts included, and `PrintTreeModelGolden`, `PrintDialogGolden`, `PrintSettingsDialogGolden` and
`MonteCarloReportOptionsGolden` the print dialogs. In `QtRocket_core_tests`, `RockSimImportGolden` compares the
imported designs' warnings, geometry, mass, aerodynamics and re-saves, `SvgExportGolden` the sheets,
`RockSimExportGolden` the RockSim files of the 16 examples and of four synthetic designs, and
`RockSimExportGoldenReimport` what an import makes of them; `PrintTemplatesGolden` compares the print templates, the
page layouts and the rule, `DesignReportGolden` and `PartsDetailGolden` the texts, lines and pictures of every page of
those reports, and `MonteCarloReportGolden` and `MonteCarloReportChartsGolden` the Monte Carlo report's pages and what
its charts show.

The tests that draw with OpenGL, the gl suites (each suite whose name contains `OpenGl`: the shaders, the
framebuffers, the textures, every pass, the renderer, the 3D view's widget and the gl exit), run as one ctest test,
`gui.opengl` (labels `gui` and `gl`), in one process, under `xvfb-run` on Linux. Of a frame they check only that it
is not uniformly the background and that what is drawn lies within 2 pixels of where the CPU projects the meshes;
without an OpenGL context of version 3.2 with the core profile they skip, but on Linux CI, which requires one.

The interop check, run by hand at a milestone's end (`tools/openrocket-goldens/interop.sh`, after the `DISABLED_`
writers `OrkInteropSaves` and the GUI's `*InteropSave*` tests; CI has no Java), has OpenRocket open QtRocket's
saves and checks that it gets from each the design it gets from its own save of the same input, but for a short
list of allowed differences: the examples, the test rockets, 18 older design files and two coverage documents,
saved by the core; the designs the GUI's exit scenarios made (the inputs `gui-from-scratch`,
`gui-flight-configurations`, `gui-multi-stage`, `gui-simulations`, `gui-design-tab-edits`, with its decal images,
its own materials and its View settings colour, `gui-design-view-3d`, with the eleven 3D settings of View settings, and
`gui-analysis-tools`, with its custom expressions, simulation extensions and Monte Carlo settings; and
`gui-3d-docprefs`, an example with those eleven settings, written by `View3DSettingsInteropSave`); and flight data
QtRocket ran (`gui-run-example-a-simple-model-rocket` and `gui-run-example-clustered-motors`: the first simulation of
each example, run with the Run button of the "Flight simulations" tab and saved with its data), which OpenRocket saves
again line for line and reads back from that save bit for bit, the summary values equal to those it computes or within
the precision they are stored with. Milestone 7 adds four examples changed with the analysis tools, each in an
application of its own (the `DISABLED_` writers of `tests/gui/exit/analysis_interop_tests.cpp`), against OpenRocket's
load of the example changed the same way through its own API: `gui-extensions` (extensions configured, copied, deleted
and added), `gui-run-custom-expressions` (custom expressions made in the Expression Builder, and a run's flight data
with their columns), `gui-optimized` (an optimization applied to the design) and `gui-landing-dispersion` (Monte Carlo
settings typed in the setup dialog, without a run). Milestone 8 adds two of the RockSim format
(`tests/gui/exit/rocksim_interop_tests.cpp`): `gui-rocksim-import`, a RockSim design imported and saved, against
OpenRocket's own import of the file, and `gui-rocksim-export`, an example exported as RockSim, the one file that is no
`.ork`, which OpenRocket must import as it imports its own export. The check also compares each design's preferences
(the 3D level of detail only as the line OpenRocket's own save writes, since OpenRocket's loader drops it: OpenRocket
bug 126, which QtRocket fixes) and own materials and its decal images with OpenRocket's, and reads the preview image
each `.ork` save of the GUI holds, a PNG of 1000 by 600 to 800 pixels, an entry OpenRocket's own save of the input
(its core's) does not have (`tools/openrocket-goldens/README.md`, "Interop check").

The simulations are compared with what OpenRocket's own classes make of the examples' stored simulations: the
core's plot model with OpenRocket's plots of each of them in the nine presets (`SimulationPlotGolden`), and in the
GUI the simulations table, its CSV text and Copy (`SimulationTableModelGolden`, `SimulationTableCsvExportGolden`
and the other `SimulationTable*Golden` suites), the tab's actions (`SimulationPanelGolden`), the tab in its window
with the menu items' states (`SimulationsWindowGolden`), the plot tab and the plot itself
(`SimulationPlotPanelGolden`, `SimulationPlotChartGolden`), every stored simulation of the examples in each of the
nine presets through the plot dialog (the exit suite `SimulationPlotPresetsGolden`, `tests/gui/dialogs/plot/`, run
as one ctest test in one process), the files of the Export data tab (`SimulationExportGolden`: OpenRocket's own
exports, byte for byte, and the core's CSV export), the design view's flight block (`RocketInfoFlightGolden`) and
what its flight estimate runs and shows (`BackgroundSimulationGolden`).

Milestone 5's parts are compared with OpenRocket's own panels and dialogs the same way: the scale of a design's
parts with OpenRocket's scale dialog in 98 cases (`ComponentScalerGolden` in `QtRocket_core_tests`, the saves
line by line, and `ScaleDialogGolden`, the dialog itself), the Appearance tab with OpenRocket's
(`AppearancePanelPinsGolden` in the core, `AppearanceEditingGolden` over every massive component of the 66
designs of `OpenDesignsExitGolden`, and `AppearancePanelGolden`), the calipers' snap targets in the side, top and
back views of the examples and two test rockets (`CaliperSnapGolden` in the core, `CaliperManagerGolden` through
the mouse), the custom material dialog, the material boxes' buttons and the Materials page
(`CustomMaterialDialogGolden`, `MaterialBindingScenarioGolden`, `MaterialComboActionsGolden` and
`MaterialEditPanelGolden`, with `MaterialsPinsGolden` in the core), the UI and Graphics pages
(`UIPreferencesPanelGolden`, `GraphicsPreferencesPanelTest`), View settings and the design view's images
(`DisplaySettingsDialogTest`, `DesignViewImageTest`, `DesignViewCaptureTest`, `RocketPanelPreviewTest`), and the
inventory of OpenRocket's Design tab with what QtRocket's core says of its components and designs
(`DesignTabPinsGolden`) and with QtRocket's File and Help menus (`DecalExportGolden`, `DesignWindowMenusGolden`),
the configuration dialog's menu (`ConfigDialogRequestsGolden`), "Select decals"
(`ExportDecalSelectionDialogGolden`) and About and License (`AboutDialogGolden`, `LicenseDialogGolden`). The
themes are applied for real in `ApplicationThemeTest` and `ApplicationThemeSessionTest` alone, which put the
application's look back afterwards.

The suites that run simulations on threads of their own (the core's `SimulationRunner`, `SimulationThreading` and
`RunSampleListener`, the GUI's `BackgroundSimulationThreadsTest`, `PollingSimulationExecutorTest`,
`SimulationRunDialogThreadsTest`, `SimulationWindowIntegrationThreadsTest` and `OpenDesignsFlightBlockThreadsTest`,
and Milestone 7's `CustomExpressionSimulationListenerThreading`, `CSVSaveThreading`,
`MonteCarloVariationListenerThreading`, `MonteCarloAnalysisThreading` and `LandingDispersionCsvExportThreading` in
the core, `OptimizationWorkerThreadsTest`, `LandingDispersionDialogThreadsTest` and `OptimizerFlightGoalThreadsTest`
in the GUI) have a time limit, so that a broken cancel fails a test instead of hanging the run; the `tsan` preset
checks them for data races. The lint tests (`tests/lint/`) check rules of the source tree that the compiler cannot,
such as the include order of the layers. Test data lives in `tests/data/`. ctest labels select parts of the suite:

```sh
ctest --preset clang-debug                 # everything
ctest --preset clang-debug -L golden       # the comparisons with OpenRocket's golden data
ctest --preset clang-debug -L cli          # QtRocket_cli run as a program
ctest --preset clang-debug -L gui          # the GUI's tests
ctest --preset clang-debug -L gl           # the GUI's tests that draw with OpenGL (gui.opengl, under xvfb-run)
ctest --preset clang-debug -L lint         # the checks of the source tree
ctest --preset clang-debug -LE golden      # everything but the golden comparisons
build/clang-debug/bin/QtRocket_core_tests --gtest_filter='BodyTube.*'
```

A GoogleTest suite whose name contains `Golden` gets the label `golden`, whatever its file, in both test
executables (the GUI's keep the label `gui` too); the comparisons are mostly in `*_golden_tests.cpp`, and the CLI's
milestone run (`cli.milestone`) carries the label too. Re-run them after any change to the aerodynamics, mass,
simulation, component analysis, optimizer, component geometry, figure, file or print code.

### Golden data
`tests/data/goldens/` holds what OpenRocket computes for its 16 example designs and the 13 rockets of its
`TestRockets` class: geometry, mass and aerodynamics per flight configuration, the complete simulations at the
designs' own time step, the simulations at a stable 0.01 s step (complete for the test rockets; the summaries and
events for the examples), the shapes of the 2D figure in five views, and OpenRocket's own re-save of each design.
The Java harness in `tools/openrocket-goldens/` writes it from a local OpenRocket checkout; CMake and CI never need
Java. To regenerate (JDK 17 and an OpenRocket checkout at the commit `tests/data/goldens/manifest.json` records):

```sh
tools/openrocket-goldens/generate.sh
ctest --preset clang-debug -L golden
```

`tools/openrocket-goldens/README.md` describes the harness, the file formats, the tolerances of the comparisons
and the other fixtures it can write. OpenRocket's Gradle builds the harness, or, when `OPENROCKET_CLASSPATH` holds the
class path of an OpenRocket built from that commit, `javac` alone.

The preset golden `presets/presets.json` holds every component preset OpenRocket reads from the bundled `.orc`
files, with every property, and the order of its preset database (`generate.sh --presets` writes it alone).

The GUI's references come from OpenRocket's Swing classes the same way. `tools/openrocket-gui-reference/` runs
OpenRocket's GUI code on scenarios of GUI steps, in six versions of their schema (the design, headless; the "Motors &
Configuration" tab; the "Flight simulations" tab and its dialogs; the Design tab's configuration dialog with its
Appearance tab, its menus and its dialogs; the design view's 3D views with OpenRocket's own live 3D view (its OpenGL
from Mesa's llvmpipe), View settings' 3D settings and the Graphics page; the analysis tools (the custom expressions
dialog, the simulation extensions' menu and configuration dialogs, the Monte Carlo setup dialog, the component analysis'
conditions and the Rocket optimization dialog with OpenRocket's own run): the last five with OpenRocket's own panels on
a virtual display), and writes `tests/data/goldens/gui/from-scratch/`, `flight-configurations/`, `multi-stage/`,
`simulations/`, `design-tab-edits/`, `design-view-3d/` and `analysis-tools/` (each a scenario, the steps' states and
OpenRocket's save; the last three also the decal images the save holds). The tables the GUI's tests compare with (the
`*Pins.h` headers, which name their generator, the JSON tables of `tests/data/goldens/gui/simulation-table/`,
`simulation-dialog/`, `rocket-info/`, `scale-dialog/`, `appearance-panel/`, `calipers/`, `design-tab/`, `materials/`,
`figure3d-meshes/`, `figure3d-materials/` and `figure3d-scene/`, Milestone 7's `component-analysis/`,
`custom-expressions/`, `simulation-extensions/`, `landing-dispersion/` and `optimizer/`, Milestone 8's
`svg-options-dialog/`, `print-dialog/` and `monte-carlo-report-options/`, and a few tables in test files)
are written by Java probes in `tools/openrocket-gui-pins/` and `tools/openrocket-panel-pins/`, and
`tools/openrocket-probes/` keeps other probes whose output tests pin by hand (those of the simulation settings' panels,
of the Appearance tab and its decals, of the design view's images and View settings, and of the 3D view's math,
preferences, materials, light and shadow map among them). The core's tables of the motor chooser come from
`tools/openrocket-motor-chooser/`, the core's plot goldens (`tests/data/goldens/plots/`, OpenRocket's plots of the
examples' stored simulations) from `tools/openrocket-plots/`, and the tables of JDK 17's text collation, which
OpenRocket's tables sort with, from `tools/openrocket-collation/`. Milestone 7's analysis goldens
(`tests/data/goldens/analysis/`: OpenRocket's component analyses, optimizations and landing-dispersion analyses) come
from `tools/openrocket-analysis/`, the custom expressions' parity table and replays of stored flights from
`tools/openrocket-expression-parser/`, and the Milestone 7 charts' tables (`m7-chart-pins.json`, JFreeChart's bins,
boxes and ranges, and `ca-plots.json`, OpenRocket's component analysis plots) from `tools/openrocket-plots/`.
Milestone 8's come from `tools/openrocket-goldens/` (`tests/data/goldens/rocksim-<file>/`, OpenRocket's import of
the RockSim files of `tests/data/rkt/`), `tools/openrocket-interchange/` (`tests/data/goldens/interchange/`, its
SVG parts export and its RockSim export) and `tools/openrocket-print/` (`tests/data/goldens/print/`, its print
templates, design report, parts detail and Monte Carlo report, the reports read back from the PDF files it wrote).
Each tool's README says how to run it.

<a id="packages"></a>

## Packages
These are the packages QtRocket is released as ([Install](#install)); each holds the GUI with the Qt it needs, the
motors, component presets and example designs, and the licences:

| Package | Built on | Runs on |
| --- | --- | --- |
| `QtRocket-<version>-linux-x86_64.AppImage` | AlmaLinux 9, GCC 16 | x86-64 Linux with glibc 2.34+ (Ubuntu 22.04+, Debian 12+, Fedora 35+, RHEL 9+) |
| `QtRocket-<version>-macos-universal.dmg` | Apple Clang | macOS 14.4+, Apple silicon and Intel |
| `QtRocket-<version>-windows-x86_64.zip` | MSVC | 64-bit Windows 10 (version 1809 or newer) and 11 |
| `QtRocket-cli-<version>-<system>.tar.gz` | as above | The command-line tool alone, for Linux and macOS; the Windows zip holds it beside the program |

The disk image holds the command-line tool too, inside the application. Start QtRocket once and allow it, then this
makes the tool known to the terminal:

```sh
sudo mkdir -p /usr/local/bin && sudo ln -s /Applications/QtRocket.app/Contents/MacOS/QtRocket_cli /usr/local/bin/
```

The application asks macOS to offer it for `.ork` files under "Open With" and to leave the double click to OpenRocket.

The workflow Package (`.github/workflows/package.yml`) makes them on GitHub and then proves, on machines that never had
Qt, that each one is complete and starts (`packaging/ProvePackage.cmake`). On Linux and macOS it also tries whether the
package's Qt draws with OpenGL in a window, which the 3D view needs. The workflow runs with all tests every Sunday, by
hand and on branches named `packaging/...`, and without them for changes to the packaging. It publishes nothing: the
packages are artifacts of the run, kept for 14 days.

To make them yourself: `cmake --workflow --preset package-linux` (or `package-macos`, `package-windows`), or the
preset `dist-<system>`, which runs all tests first. They land in `build/dist-<system>/package/`. `packaging/<system>/`
holds what is particular to a system:
- Linux: `packaging/linux/setup.sh` prepares an AlmaLinux 9 container. An AppImage made on a newer system runs only on
  systems as new as that one.
- macOS: Qt's own Qt 6.12.1, which holds both processors' halves. Homebrew's holds one.
- Windows: the Qt that `packaging/windows/build-qt.ps1` builds from Qt's sources. Qt's ready-made DLLs need
  Microsoft's C++ runtime, which QtRocket does not ship.

All other dependencies are built from source and linked in, never taken from the build machine. The packages are not
code-signed, so Windows and macOS warn when one is started for the first time. `READ ME FIRST.txt` in the Windows zip
and `Read me first.txt` in the disk image say what to do then.

The Release workflow (`.github/workflows/release.yml`) is started only by hand, from main, in two steps. The first runs
CI and the workflow Package and makes a draft with the packages, the sources that the licences ask for and
`SHA256SUMS`. The second builds nothing: it checks that draft, records where its packages come from, sets the tag and
makes it public. The header of the file says how, and what to do when a run stops half-way.

## QtRocket with a Qt of your own
QtRocket uses [Qt](https://www.qt.io) under the GNU Lesser General Public License, version 3
([packaging/licenses/LGPL-3.0.txt](packaging/licenses/LGPL-3.0.txt)). You may change Qt and run QtRocket with it: Qt's
libraries are files of their own in each package, and a build of a compatible Qt can take their place.
- Windows: replace the `Qt6*.dll` files in `bin` and the plugins in `plugins`.
- macOS: replace the frameworks in `QtRocket.app/Contents/Frameworks` and the plugins in
  `QtRocket.app/Contents/PlugIns`, then sign the application again: `codesign --force --deep --sign - QtRocket.app`.
- Linux: unpack the AppImage with `--appimage-extract`, replace the libraries in `squashfs-root/usr/lib` and the plugins
  in `squashfs-root/usr/plugins`, and start `squashfs-root/AppRun`, or pack the directory again with
  [appimagetool](https://github.com/AppImage/appimagetool).

The source of the Qt in the packages is attached to the release they are from. If you build QtRocket yourself, it uses
the Qt you have.

## Licence
QtRocket is free software under the GNU General Public License, version 3 or (at your option) any later version:
see [LICENSE](LICENSE). It is a re-implementation of OpenRocket, Copyright (C) 2007-2026 Sampo Niskanen and
others, also licensed under the GPL version 3 or later; the motor database, the example designs and the test
designs are OpenRocket's, and so are the GUI's icons (some of them Lucide's). The fonts of the printed pages, DejaVu
Serif and DejaVu Sans, are under the Bitstream Vera and Arev fonts' licences
([data/fonts/dejavu/LICENSE](data/fonts/dejavu/LICENSE)). [NOTICE](NOTICE) gives the details and the notices of
the third-party libraries, icons and fonts that QtRocket contains.

Qt is used under the GNU Lesser General Public License, version 3; the notices of the software inside Qt are in
[packaging/licenses/QT-THIRD-PARTY-NOTICES.txt](packaging/licenses/QT-THIRD-PARTY-NOTICES.txt), and
[packaging/licenses](packaging/licenses/README.md) says what else the packages bring along.

# What OpenRocket's exports write: the interchange goldens

`tools/openrocket-interchange` runs Java programs against OpenRocket's compiled classes and writes the files OpenRocket's
interchange features (Milestone 8: the SVG parts export, and from run 2 the RockSim export) write for the designs of
the goldens, as the files QtRocket's core is compared with. The files are committed; neither CMake nor CI ever needs
Java. They change only through this tool.

The tool is separate from `tools/openrocket-goldens` for the reason `tools/openrocket-analysis` is (decision O-M7-5):
GoldenDumper draws the components' UUIDs from one seeded sequence, and a new dump in it would move that sequence and
with it the last bits of the existing goldens; and so that no two groups of a run edit one `generate.sh` (O-M8-2). It
reads `tests/data/goldens/manifest.json` (the inputs, OpenRocket's commit, the digests of the databases) and never
writes it: each family records OpenRocket's commit in a manifest of its own.

| Family | Files | Read by |
|---|---|---|
| `svg-export` | `tests/data/goldens/interchange/svg-export/`: `manifest.json` and a directory per input (16 examples, 2 synthetic designs) with `export.json` and its sheets `<options>.svg`, a synthetic design's `design.ork` too (59 files, about 1 MB) | `tests/core/goldens/svg_export_golden_tests.cpp` (`SvgExportGoldenTables`, `SvgExportGolden`, `SvgExportGoldenSynthetic`, `SvgExportGoldenMutation`) through `tests/core/goldens/GoldenSvgExport.h` (in `QtRocket_test_support`, so that the GUI's tests of the SVG export compare with the same sheets) |

Each family is a directory beside this README with its program (`svg-export/SvgExportGoldens.java` and its helpers).
The programs also compile `tools/openrocket-analysis/shared/` (`AnalysisEnvironment`: OpenRocket set up as the
goldens' harness sets it up, with its settling of the automatic dimensions and its golden paths; `AnalysisJson`: the
JSON writer) and `tools/openrocket-gui-pins/shared/probe/DeterministicUuids.java` from where they are, not copies: a
change of those sources is followed by `tools/openrocket-interchange/generate.sh --check` as well as their own tools'.
`tests/data/goldens/interchange/.gitattributes` keeps git from converting the files' line ends.

## How OpenRocket is run

As `tools/openrocket-analysis` runs it (its README, "How OpenRocket is run"), so that a design here is the design the
goldens describe: `AnalysisEnvironment.bootstrap()` (Guice with the core's `ServicesForTesting`, the presets of
QtRocket's `data/components` and the motors of `data/motors/initial_motors.db`, OpenRocket's bundled databases byte for
byte, which `generate.sh` checks against the digests of the goldens' manifest). Every design is settled before it is
exported (`AnalysisEnvironment.settle()`, GoldenDumper's `AutomaticDimensions.settle()` line for line): right after a
load OpenRocket's automatic dimensions can be stale, and its first SVG export of "Dual parachute deployment" draws a
radius of 707.070 mm where the settled one is 713.712 mm. The C++ tests load an example with
`loadSettledGoldenExample()` and settle a synthetic design with `settleGoldenExample()`
(`loadSettledGoldenSvgExportDesign()`).

`DeterministicUuids` makes `UUID.randomUUID()` a seeded sequence, reseeded from each input's name. The programs run
headless, with a fixed locale (en_US: the colours' digits), time zone and encoding, and a home directory,
`java.util.prefs` store and temporary directory of their own; Linux's line separator is "\n", which the SVG program
checks (OpenRocket writes the platform's line separator, CRLF on Windows; QtRocket writes LF everywhere, U-M8-4).
Nothing written holds a timestamp or an absolute path. Two runs write the same bytes.

## The family svg-export

`SvgExportGoldens` exports with OpenRocket's SVG parts export: swing `gui/export/SVGRocketPartsExporter` (which QtRocket
keeps in the core as `file/svg/SvgRocketPartsExporter`) over core `file/svg/export` (`SVGBuilder`, the JDK's DOM
serializer, and the five exporters). Its inputs:

- **The 16 examples** (`data/examples`, loaded with `GeneralRocketLoader`, in the order of the goldens' manifest),
  settled. For each: the components the "SVG Export Options" dialog offers
  (`SVGRocketPartsExporter.collectExportableComponents()`: the rocket, the stages, pod sets and booster sets, and the
  components of the kinds it draws, in tree order); the sheet of all of them (the dialog's Select All) with the option
  sets `dialog` and `crosshair`; and each of them exported alone with `dialog`, as its size and SHA-256 (272 exports,
  each of which has a part).
- **Two synthetic designs**, built with OpenRocket's API (`svg-export/SyntheticDesigns.java`), saved by
  `OpenRocketSaver` (GoldenDumper's `saveXml()`, without simulation data) as `<input>/design.ork`, loaded back from that
  file without a warning and settled; their sheets with the three option sets:
  - `synthetic-profiles`: profiles whose radii come from libm (a POWER nose cone, a HAACK transition with fore and
    aft shoulders, a PARABOLIC boat tail with a fore shoulder, an ellipsoid that is not clipped, a HAACK tail cone with
    its shoulder), a transition of constant radius (drawn as a rectangle), and labels with XML's special characters,
    non-ASCII characters, a character outside the BMP and a tab;
  - `synthetic-fins-and-rings`: a trapezoidal fin set whose tab lies behind the fin and a freeform one whose tab lies
    ahead of it (the program checks that the loaded design has both beyond their fins), an elliptical fin set (sin and
    cos) with a tab, tube fins, a launch lug, two rail buttons, a clustered inner tube with an engine block, two
    centering rings, a bulkhead, a coupler, and a mass component and a parachute, which are not drawn.

The option sets (`manifest.json`'s `options`):

| Name | What | Used for |
|---|---|---|
| `dialog` | the SVG Export Options dialog's defaults, which are the preferences' defaults (black 0.1 mm stroke, no crosshair, a grey 2 mm crosshair, black labels, 10 mm part spacing) | every sheet and every single export |
| `crosshair` | a red 0.25 mm stroke, a blue 5 mm crosshair, green labels, no part spacing | every sheet |
| `unlabelled` | a dark grey 0.5 mm stroke, no crosshair, no labels, 25 mm part spacing | the synthetic designs' sheets |

Every export is made three ways (`SvgExportGoldens.export()`): by `SVGRocketPartsExporter.export()` itself, which
writes OpenRocket's own file; by `svg-export/SvgPartsSheet.java`, a line-by-line transcription of
SVGRocketPartsExporter's parts and layout over OpenRocket's own SVGBuilder and exporters, without a fix, which must
write the same bytes (the program stops otherwise: 310 exports); and by SvgPartsSheet with every tool fix, the file
recorded. Each fix is also left out once, and the exports whose bytes it changes are listed in the manifest.

### Tool fixes

QtRocket fixes OpenRocket bugs 187, 188 and 189 (plan section 15.4); the files hold QtRocket's sheets, made with
OpenRocket's own code and `SvgPartsSheet`'s fixes:

- **Bug 187**: FinSvgExporter adds `FinSet.getFinFront()` to a tab that lies entirely ahead of or behind its fin
  (FinSvgExporter.java:17-21 and :31-36), although `getTabPointsWithRoot()` is in the fin's frame, as the fin's outline
  is: the tab is drawn far away and the part's tile grows to reach it. The fix bounds and draws the tab with the fin's
  offset alone. It changes the three sheets of `synthetic-fins-and-rings` (no example has a tab beyond its fin).
- **Bug 188**: `Part.fromProfile()` draws a profile at its tile's corner (SVGRocketPartsExporter.java:246-256), and
  ProfileSvgExporter draws a fore shoulder left of it (ProfileSvgExporter.java:78-91): the shoulder lies in the padding
  or over the part before it, and the label is off the part's middle. The fix draws the profile moved right by its
  bounds' smallest x (`ProfileSvgExporter.Bounds`' private `minX`, read by reflection, 0 without a fore shoulder; QtRocket's
  `ProfileSvgExporter::Bounds::getMinX()`). It changes the sheets and five single exports of "Pods--airframes and
  winglets" (its pods' tail cones) and the sheets of `synthetic-profiles`.
- **Bug 189**: SVGRocketPartsExporter.java:103 adds the part spacing after a part only when it is not the first of its
  row, so the first two tiles of every row touch. The fix adds it after every part (the test for a new row, :86, is
  kept). It changes every sheet with a part spacing (the `dialog` and `unlabelled` sets) and every single export of
  more than one part whose second part shares the first one's row; the `crosshair` set has no part spacing, and
  nothing of it changes.

`manifest.json` lists the three (`toolFixes`). Bug 190 (the stroke width's micrometre, 0.1 mm in UnitGroup.java:340)
changes no file, as the options are in mm; `UnitGroupTests` pins QtRocket's fix.

Two deliberate differences of QtRocket's writer do not reach these files: QtRocket drops the control characters XML
1.0 forbids from a label (OpenRocket writes them as character references, which no XML reader accepts), and no label
of the inputs has one; QtRocket writes LF line ends on every platform, which OpenRocket writes on Linux.

### The tables

Numbers as in `tools/openrocket-analysis` (Java 17's `Double.toString()`); strings with every character outside
printable ASCII as a `\uXXXX` escape. The sheets are the files as SVGBuilder writes them (UTF-8, "\n" line ends).

`manifest.json`: `schema` (`"svg-export-manifest"`), `schemaVersion`, `generator`, `openrocket` (commit, version,
dirty, Java version), `options` (each: `name`, `description`, `strokeColor`, `strokeWidthMm`, `drawCrosshair`,
`crosshairColor`, `crosshairSizeMm`, `showLabels`, `labelColor`, `partSpacingM`; a colour as `[red, green, blue]`),
`toolFixes` (each: `bug`, `description` and `changes`, the exports whose bytes the fix changes, as
`<input>/<sheet file>` or `<input>/alone/<index of the offered component>`) and `inputs` (`name`, `kind`, `example`
or `synthetic`, and `table`, the input's `export.json`).

`<input>/export.json`: `schema` (`"svg-export"`), `schemaVersion`, `input`, `kind`, a synthetic design's
`description`, `source` (an example's file in the repository, a synthetic design's `design.ork`), `sheets` (each:
`options`, `file`, `size` and `sha256` of the file), `singles` (the option set of the single exports, `"dialog"`, or
null for a synthetic design) and `offered` (the components the dialog offers, in its order: `path`, the golden path,
`"/"` for the rocket and `"/0/1"` for the second child of its first child; `class`, the Java class's canonical name;
`name`; and for an example `alone`, the `size` and `sha256` of the component's export alone, or null for a component
without a part).

### What the C++ tests compare

`SvgExportGoldenTables` checks the manifest (OpenRocket's commit of the goldens, not dirty), the inputs (the 16 examples
in the goldens' order, then the two synthetic designs), that every table holds the sheets of its kind with the texts
its digests record, that the `dialog` option set is what QtRocket's preferences answer by default, and the tool fixes
and what they change. `SvgExportGolden` (one test per example) loads the example settled and compares, with
`SvgRocketPartsExporter`: the offered components (paths, classes, names), each sheet byte for byte (on a difference it
says whether only last decimals differ), and each component alone by its size and SHA-256.
`SvgExportGoldenSynthetic` (one test per synthetic design) loads its `design.ork` in the examples' environment
(`loadGoldenExampleFromBytes()`), expects no warning, settles it and compares the offered components and each sheet by
its structure, each number within 0.001 (`svgSheetDifferences()`, O-M8-4: their profiles and elliptical fins come from
libm, whose last bits differ between Java, glibc, Apple's libm and the UCRT; on Linux the sheets are the same bytes).
`SvgExportGoldenMutation` checks that comparison against changed sheets.

The examples' numbers come from + - * / and sqrt (their nose cones and transitions are conical, ogive or ellipsoid,
their fins trapezoidal or freeform), which every platform computes alike, with two exceptions: "Clustered motors"'
elliptical fin set, whose outline comes from cos and sin (EllipticalFinSet), and "Tube fin rocket"'s tube fin set,
whose automatic outer radius with its 6 fins comes from sin (`TubeFinSet.getTouchingRadius()`, TubeFinSet.java:110-115):
its circles, its side rectangle and the x of every later part of its row. Both are written with three decimals, so a
rounding tie there is the only risk; on Linux the nearest of their printed numbers is about 1e-5 mm from a tie (the
elliptical outline's), where libm's last bits move them by about 1e-13 mm. Should macOS or Windows ever write one of
them one unit of the last decimal off, the test says so, and that sheet or single export falls back to the structural
comparison with its reason.

## Running

Requirements: Linux, JDK 17, python3 and an OpenRocket checkout at the commit of `tests/data/goldens/manifest.json`
(5f164fd0e), which the files record and `SvgExportGoldenTables` requires.

```sh
OPENROCKET_DIR=/path/to/openrocket OPENROCKET_CLASSPATH=... tools/openrocket-interchange/generate.sh [--check] [family...]
```

`OPENROCKET_CLASSPATH` is the runtime class path of OpenRocket's swing module (as for `tools/openrocket-analysis`);
without it the script asks Gradle in the checkout (`./gradlew :swing:classes` and a task of a temporary init script
that prints the class path; OpenRocket's build files are not changed). The classes must be built from the checkout's
HEAD (the script reads the commit OpenRocket's build stamps into `build.properties`). The head of `generate.sh` lists
the rest of the environment (`JAVA`, `JAVAC`, `ALLOW_DIRTY`, `ALLOW_OTHER_COMMIT`, `INTERCHANGE_WORK`).

Each file is written into the work directory and compared with the committed one byte for byte: an equal file leaves
the committed one alone, another replaces it, and a committed file the family no longer writes is removed (`--check`
only compares and exits with status 1). The family svg-export takes a few seconds.

A new family is a directory with its program, an entry in `all_families` and in the `case` of `generate.sh`, a row in
the table above, a section here and its files under `tests/data/goldens/interchange/<family>/`.

## Licence

The files are OpenRocket's output (GPLv3), as the other goldens are: the sheets OpenRocket's SVG export writes, with
the tool fixes above, and the designs its saver writes.

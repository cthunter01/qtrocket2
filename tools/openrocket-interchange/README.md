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
| `rocksim-export` | `tests/data/goldens/interchange/rocksim-export/`: `manifest.json` and a directory per input (16 examples, 4 synthetic designs, `text-rules`) with `export.json` and its export `export.rkt` (`text-rules`: `hand-made.rkt` and `texts.rkt`), a synthetic design's `design.ork` too (48 files, about 1.4 MB) | `tests/core/goldens/rocksim_export_golden_tests.cpp` (`RockSimExportGoldenTables`, `RockSimExportGoldenText`, the suite `RockSimExportGolden` of the export itself and `RockSimExportGoldenReimport` of QtRocket's import of the exports) and `tests/core/file/rocksim/export/RockSimXmlWriterTests.cpp` through `tests/core/goldens/GoldenRockSimExport.h` (in `QtRocket_test_support`) |

Each family is a directory beside this README with its program (`svg-export/SvgExportGoldens.java`,
`rocksim-export/RockSimExportGoldens.java`, and their helpers).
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

## The family rocksim-export

`RockSimExportGoldens` exports with OpenRocket's RockSim export: core `file/rocksim/export` (`RockSimSaver` and the 29
classes beside it, its data transfer objects, which JAXB marshals as a formatted fragment), which QtRocket writes by
hand (`file/rocksim/export/`, over `RockSimXmlWriter`). Its 21 inputs, in the manifest's order:

- **The 16 examples** (`data/examples`, loaded with `GeneralRocketLoader`, in the order of the goldens' manifest),
  settled.
- **Four synthetic designs**, built with OpenRocket's API (`rocksim-export/RockSimSyntheticDesigns.java`), saved by
  `OpenRocketSaver` (GoldenDumper's `saveXml()`, without simulation data) as `<input>/design.ork`, loaded back from that
  file without a warning, settled and checked against the built design (the same tree, flight configurations and
  simulations):
  - `synthetic-airframe`: a rocket with a mass override of its own (which has no element in the file) and four stages
    (the export writes three), one with a mass and a CG override and one with a CG override alone, none of which covers
    the subcomponents; nose cones of the six shapes (a shoulder, a filled one, a flipped one), transitions with both
    shoulders, a body tube that is a motor mount with an overhang; a mass override, a CG override and both; line
    colours, a paint with alpha, a material of RockSim's prefix, the nine finishes; names with XML's special characters,
    quotes, non-ASCII characters and one that was set empty (OpenRocket gives it its kind's name: no component of
    OpenRocket has an empty name, and `text-rules` shows the empty element);
  - `synthetic-attachments`: one stage whose nose cone, transition and body tube hold every kind the export attaches:
    a bulkhead, a mass component and a parachute in the nose cone; a freeform fin set, an inner tube and a ring on the
    transition; in the body tube a motor mount with an engine block and a ring, a cluster of three with an engine block
    and a tube coupler that holds a mass component, the tube couplers of
    `RockSimDocumentDTOTest.makeTubeCouplerRocket()` with their children, rings, a bulkhead, an engine block, launch
    lugs of one and of two instances, rail buttons, a parachute whose materials carry RockSim's prefix, a streamer, a
    shock cord, mass components at each axial method (top, middle, bottom, absolute), one that holds a parachute and an
    inner tube with a mass component (the export writes none of the three), and trapezoidal (tab, cant), elliptical,
    freeform and tube fin sets; and a second body tube whose mass override covers its subcomponents;
  - `synthetic-pods-and-boosters`: the three pod sets of `RockSimDocumentDTOTest.makePodsRocket()`, the second with a
    nose cone, a body tube with fins and a nested pod set of two, and a flipped tail; a pod with a mass override; a
    parallel stage of two boosters with a motor mount, a cluster of two and a launch lug at its default angle; a lower
    stage;
  - `synthetic-simulations`: two axial stages and a parallel stage of two boosters, each with a motor mount (the
    sustainer's a cluster of two), a parachute and a streamer; motors of the bundled database alone, found by
    manufacturer and designation; five flight configurations (every ignition event, plugged and delayed motors, every
    separation and deployment event, one without motors) and seven simulations that never ran: the defaults, an average
    wind launched into the wind with every launch value off its default, an average wind with a rod direction, a
    multi-level wind of two levels above sea level, one of 26 levels above the ground of a site at 350 m (RockSim's
    table holds 25), a motor that never ignites, and no motors. A simulation with a multi-level wind does not launch
    into the wind.
- **`text-rules`** (kind `text-rules`): two trees of the data transfer objects made by hand
  (`rocksim-export/RockSimTextRules.java`) and marshalled as `RockSimSaver.marshalToRockSim()` marshals a document's.
  `hand-made.rkt` is the tree of `RockSimDocumentDTOTest.testDTO()` after `BasePartDTO.resetCurrentSerialNumber()`: a
  part's and a design's fields at Java's defaults, the empty stages, the absent simulation list. `texts.rkt` holds a
  nose cone per rule, the rule's text as its name and the rule's double as its base diameter: quotes, a tab, a line
  feed, carriage returns, `&`, `<`, `>`, `]]>`, outer blanks, an empty and a null text, non-ASCII characters and one
  outside the BMP, U+007F, U+0085, the characters XML 1.0 forbids (U+0000, U+0001, U+001F, U+FFFE, U+FFFF), a text that
  looks like an entity; and 0.0, -0.0, both bounds of Double.toString()'s plain notation, the smallest and the largest
  double, NaN and the infinities (`INF`, `-INF`).

A new `Simulation` takes its conditions from the preferences, and the tools' test preferences answer 0, false and null
(a time step of 0, which the `.ork` loader refuses with a warning; no launch into the wind). The synthetic simulations
therefore start from the conditions of an installed OpenRocket (`rocksim-export/InstalledPreferences.java`: every
getter answers the default it is given, as `tools/openrocket-goldens`' ApplicationDefaultsPreferences).

Every export is made the following ways (`RockSimExportGoldens.export()`): by OpenRocket's own classes
(`new RockSimSaver().marshalToRockSim(document)`); by the copies of those classes with every tool fix off, which must
write the same text (the program stops otherwise); by the copies with every fix on, the file recorded (UTF-8, LF, no
XML declaration and no final line end, as JAXB writes a fragment); and by the copies with each fix off alone: the
exports whose bytes a fix changes are listed with it in the manifest. The recorded file is then read back by
OpenRocket's `GeneralRocketLoader`, and its warnings and component tree are recorded. That reimport is OpenRocket's
reading of the fixed text: it is recorded, not judged (the import has defects of its own, and it warns of `INF`).

### Tool fixes

`rocksim-export/fixes.py OPENROCKET_DIR OUT_DIR` copies the 30 sources of
`core/src/main/java/info/openrocket/core/file/rocksim/export/` into the work directory, changes their package line (to
`interchange.rocksimexport`) and applies its edits: each replaces a text that occurs exactly once with one that does
the same unless `RockSimExportFixes.on(id)`. It writes `fixes.txt`, the table the manifest's `toolFixes` come from.
The files hold QtRocket's exports, made with OpenRocket's own code and these nine fixes (the group's other fixes are
save warnings, which change no byte):

- **`stage-cg`**, bug 183: the CG of the whole structure is written as Stage3CG, Stage32CG or Stage321CG
  (RockSimSaver.java:129-140), and the import reads a Stage3CG above zero as a CG override of the stage. The fix writes
  the computed CG nowhere: Stage3CG, Stage2CGAlone and Stage1CGAlone come only from a stage's own CG override
  (StageDTO.java:59-90), else 0.0. It changes the 20 designs' exports.
- **`stage-count`**, RockSimSaver.java:143: StageCount is min(count, 3). It changes `synthetic-airframe`.
  OpenRocket bug 213: A design of more than three stages is exported with its real StageCount but three stages.
- **`mass-object-location-mode`**, MassObjectDTO.java:33-41: LocationMode is `RockSimLocationMode.toCode()` of the
  axial method. It changes three examples and `synthetic-attachments`.
  OpenRocket bug 211: A mass object is exported without its LocationMode.
- **`shock-cord`**, MassObjectDTO.java:18 and :33-41: TypeCode 1, Len the cord length in mm, Material the cord
  material's name without the prefix "RS: ", Density its density times ROCKSIM_TO_OPENROCKET_LINE_DENSITY, DensityType
  2. It changes eleven examples and `synthetic-attachments`.
  OpenRocket bug 212: A shock cord is exported as a plain mass object.
- **`streamer-length`**, StreamerDTO.java:45-52: Len is the strip length in mm. It changes one example,
  `synthetic-attachments` and `synthetic-simulations`.
  OpenRocket bug 217: A streamer's Len is its packed length, not its strip's.
- **`forbidden-characters`**, RockSimSaver.java:48-64: the characters below U+0020 other than tab, line feed and
  carriage return, and U+FFFE and U+FFFF, are removed (here from the marshalled text, where JAXB wrote them raw;
  QtRocket's writer drops them from each text and counts them). It changes `text-rules/texts.rkt` alone.
  OpenRocket bug 214: A character XML 1.0 forbids in a name makes an export no reader opens.
- **`cluster-radial-place`**, InnerBodyTubeDTO.java:123-140 (handleCluster): the tubes of a cluster get RadialLoc and
  RadialAngle from `getInstanceOffsets()`, from the axis of the part that holds the cluster, not from
  `getComponentLocations()`, from the rocket's. It changes `synthetic-pods-and-boosters`.
  OpenRocket bug 258: A cluster in a pod or a booster is exported with the pod's distance from the axis counted twice.
- **`cluster-coupler-place`**, TubeCouplerDTO.java:67-68 with handleCluster: what the tube couplers below a cluster
  hold is placed absolutely before the cluster is split, not in its copies, which are in no tree. It changes
  `synthetic-attachments`.
  OpenRocket bug 259: The parts in a tube coupler of a clustered tube are exported at a wrong place along the rocket.
- **`launch-lug-angle`**, PodSetDTO.java:129-141 (addAngleOffsetToChildren): the sum of a launch lug's angle and its
  pod's is reduced with `MathUtil.reducePi()`, where the lug clamps it, but for a sum that is half a turn within
  rounding. It changes `synthetic-pods-and-boosters`.
  OpenRocket bug 260: A launch lug whose angle and its pod's exceed half a turn is exported at half a turn.

A switch that changes is followed by `generate.sh rocksim-export`: the family is regenerated by its name, never by a
bare `generate.sh`, which would also rewrite svg-export's manifest for a Java version.

### The tables

Numbers and strings as svg-export's. The exports are the files as JAXB writes them, with the fixes.

`manifest.json`: `schema` (`"rocksim-export-manifest"`), `schemaVersion`, `generator`, `openrocket` (commit, version,
dirty; no Java version, so that `--check` stays exact with another patch release of JDK 17: nothing in these files
depends on it), `toolFixes` (each: `id`, the switch; `bug`, the bug's number as a string, "183"; `title`, the bug's;
`source`, OpenRocket's lines; `java`, what OpenRocket writes; `qtrocket`, what the fix writes; and `changes`, the
exports whose bytes the fix changes, as `<input>/<file>`) and `inputs` (`name`, `kind`, `example`, `synthetic` or
`text-rules`, and `table`, the input's `export.json`).

`<input>/export.json`: `schema` (`"rocksim-export"`), `schemaVersion`, `input`, `kind`, `description` (null for an
example), `source` (an example's file in the repository, a synthetic design's `design.ork`, null for `text-rules`),
`exports` (each: `file`; `description`, null for a design's; `size` and `sha256` of the file; `openRocket`, the `size`
and `sha256` of OpenRocket's own text, without the fixes), `reimports` (each: `file`; `loads`; `error`, the exception
of a load that failed, else null; `warnings`, the loader's, in its order) and `reimportComponents` (the reimported
trees in pre-order, each line: `file`, `depth`, 0 for the rocket, `class`, the Java class's canonical name, and
`name`).

### What the C++ tests compare

`RockSimExportGoldenTables` checks the manifest (OpenRocket's commit of the goldens, not dirty), the 21 inputs in
their order, each export's size and SHA-256 and that it has no final line feed, the nine fixes by id, number and title
and what they change, and that each `design.ork` loads without a warning and settles. `RockSimExportGoldenText` checks
the comparison the export's tests use, `rockSimTextDifferences()`: the same lines and the same end; a line that holds
only doubles (one, or several between commas or bars) in an element that is not a text's (Name, Material,
ShroudLineMaterial, Comments, SimulationName, EngineCode, EngineMfg) compared number by number within a relative 1e-9
(the masses, CGs and angles come from libm, whose last bits differ between Java, glibc, Apple's libm and the UCRT),
every other line exactly. `RockSimXmlWriterTests` writes `hand-made.rkt` and `texts.rkt` call by call, byte for byte.
`RockSimExportGolden` compares QtRocket's export of each of the 20 designs with its `export.rkt` (no difference is
pinned), its warnings with a table whose lines are checked against the design, and the file `GeneralRocketSaver` saves
in the RockSim format with that text, byte for byte, and checks that an export leaves the design as it was (its `.ork`
save and its modification ids). `RockSimExportGoldenReimport` reads each `export.rkt` with QtRocket's own RockSim
import and compares the tree (each component's depth, class and name) and the warnings with the recorded reimport of
OpenRocket's (no difference is pinned); and it compares the place of every part, in the rocket's frame, before
QtRocket's export and after its import, where the parts that come back elsewhere are pinned with their causes.

## Running

Requirements: Linux, JDK 17, python3 and an OpenRocket checkout at the commit of `tests/data/goldens/manifest.json`
(5f164fd0e), which the files record and `SvgExportGoldenTables` and `RockSimExportGoldenTables` require.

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
only compares and exits with status 1). A family takes a few seconds. Name the family: a `generate.sh` without one
writes all of them, and svg-export's manifest records the Java version it ran with.

A new family is a directory with its program, an entry in `all_families` and in the `case` of `generate.sh`, a row in
the table above, a section here and its files under `tests/data/goldens/interchange/<family>/`.

## Licence

The files are OpenRocket's output (GPLv3), as the other goldens are: the sheets OpenRocket's SVG export and the
designs its RockSim export write, with the tool fixes above, and the designs its saver writes. The copies of
OpenRocket's export sources that `rocksim-export/fixes.py` makes stay in the work directory and are never committed.

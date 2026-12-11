# What OpenRocket's analyses compute: the analysis goldens

`tools/openrocket-analysis` runs Java programs against OpenRocket's compiled classes and writes what OpenRocket's
analysis features (Milestone 7: the component analysis, and later Monte Carlo and the optimizer) compute for the
designs of the goldens, as the JSON tables QtRocket's core is compared with. The tables are committed; neither CMake
nor CI ever needs Java. They change only through this tool.

The tool is separate from `tools/openrocket-goldens` on purpose (decision O-M7-5): GoldenDumper draws the components'
UUIDs from one seeded sequence, and a new dump in it would move that sequence and with it the last bits of 71 MB of
existing goldens. It reads `tests/data/goldens/manifest.json` (the inputs, OpenRocket's commit, the digests of the
databases) and never writes it: each family records OpenRocket's commit in a manifest of its own.

| Family | Table | Read by |
|---|---|---|
| `component-analysis` | `tests/data/goldens/analysis/component-analysis/`: `manifest.json` and one `<input>.json` per example design and test rocket (29 files, about 4 MB) | `tests/core/goldens/component_analysis_golden_tests.cpp` (`ComponentAnalysisGolden`, `ComponentAnalysisGoldenTables`, `ComponentAnalysisGoldenMutation`) through `tests/core/goldens/GoldenComponentAnalysis.h` and `GoldenComponentAnalysisChecks.h` (in `QtRocket_test_support`, so that the GUI's tests of the component analysis dialog can compare with the same tables) |

Each family is a directory beside this README with its program (`component-analysis/ComponentAnalysisGoldens.java`);
`shared/` holds what every family uses: `AnalysisEnvironment` (OpenRocket set up as the goldens' harness sets it
up) and `AnalysisJson` (the writer).

## How OpenRocket is run

As `tools/openrocket-goldens` runs it (its README, "How OpenRocket is run"), so that a design here is the design the
goldens describe:

- **Bootstrap**: `BaseTestCase.setUp()` (Guice with the core's `ServicesForTesting`, compiled from OpenRocket's test
  sources, overridden by `PluginModule`), then, as `ExampleFilesTest.setUp()` does, a second injector that binds the
  component preset database and the thrust curve database. The presets are every `.orc` file of QtRocket's
  `data/components`, read in the order of their paths as GoldenDumper reads them; the motors are
  `data/motors/initial_motors.db`, read from a copy in the work directory. Those files are OpenRocket's bundled
  databases byte for byte: `generate.sh` refuses to run unless their SHA-256 digests are those the goldens' manifest
  records (`databases.motorDatabaseSha256`, `databases.presetFileSha256`), so no OpenRocket submodule is needed.
  `ServicesForTesting`'s preferences answer 0, `false` or `null` to most queries (the default Mach number too: the
  programs set what the dialog would take from the preferences); its translator is OpenRocket's English
  `messages.properties`.
- **Inputs**: the 16 example designs (`data/examples`, loaded with `GeneralRocketLoader`) and the 13 test rockets
  (`info.openrocket.core.util.TestRockets`' makers, each in a document of its own), in the order of the goldens'
  manifest. Each design's automatic dimensions are settled first (`AnalysisEnvironment.settle()`, GoldenDumper's
  `AutomaticDimensions.settle()` line for line); the C++ tests load an example with `loadSettledGoldenExample()` and
  settle a test rocket with `settleAutomaticDimensions()`.
- **Determinism**: `tools/openrocket-gui-pins/shared/probe/DeterministicUuids` makes `UUID.randomUUID()` a seeded
  sequence, reseeded from each input's name (a test rocket's components get other ids than in the goldens, which
  matters to nothing here: components are named by their tree position). The programs run headless, with a fixed
  locale, time zone and encoding, and a home directory, `java.util.prefs` store and temporary directory of their own;
  nothing written holds a timestamp or an absolute path. Two runs write the same bytes.

## The family component-analysis

`ComponentAnalysisGoldens` sits in OpenRocket's package `info.openrocket.swing.gui.dialogs.componentanalysis` to call
the General tab's package-private static helpers (`getStabilityTableSources()`, `getComponentHierarchyDepth()`, the
`isComponentSupportedIn*Table()` checks). For every input:

- **Per flight configuration** (`rocket.getFlightConfigurations()`, the default first: the order of QtRocket's
  `getFlightConfigurationByIndex(i, true)`), each selected in turn with a new `BarrowmanCalculator` and new
  `FlightConditions` of it (the dialog's fields; a new calculator per configuration because its cache is voided only
  when the rocket changes, as `AeroDumper` notes): the General tab's three tables (Stability, Drag characteristics,
  Roll dynamics), the reference length and area and the warnings,
  - **as the dialog opens**: the figure's rotation 0, the angle of attack 0, Mach 0.3 (`getDefaultMach()` of a real
    installation), the roll rate 0, Worst on. `ComponentAnalysisGeneralPanel.stateChanged()`
    (ComponentAnalysisGeneralPanel.java:635-748) is replayed line for line without Swing: `getWorstCP()` gives the
    worst wind direction; when it is not the parameters' (`MathUtil.equals()`), the theta model (a `DoubleModel` of 0
    to 2 pi) clamps and sets it, and its listener computes again, which gives the same direction. Recorded: that
    direction (`worst.theta`), whether it moved (`recomputed`), and the tables at it;
  - **at fixed conditions** (Worst off): the wind direction 30 degrees, the angle of attack 5 degrees, Mach 0.8, the
    roll rate 60 degrees per second (the body tubes' lift, the fins' roll damping). Each is what a user types into the
    General tab's spinners in their default units (degrees, the Mach number's unit, degrees per second), which give
    these doubles exactly, so that a GUI test can set them as a user does.
- **For the selected configuration**, the tables **at supersonic conditions** (Worst off): 45 degrees, 10 degrees,
  Mach 1.5, 120 degrees per second, as typed in the same units. Above Mach 1.1 the force analysis warns of every
  symmetric body ("Body calculations may not be entirely accurate at supersonic speeds."), where no design warns at
  the other two sets of conditions: these tables are the ones whose warnings are compared.
- **For the selected configuration**, at the fixed conditions, `CAParameterSweep` over five ranges:

  | Sweep | Domain, range | Points | Values written | Columns |
  |---|---|---|---|---|
  | `wind-direction` | 0 to 2 pi in steps of pi/30 (the default) | 61 | the rocket's every one, the others' every 5th (30 degrees) | the rocket and its other assemblies (stages, booster sets, pod sets) |
  | `mach` | 0 to 5 in steps of 0.025 (the default) | 201 | the rocket's every one, the others' every 10th (0.25) | the same |
  | `angle-of-attack` | 0 to pi in steps of pi/30 (the default) | 31 | the rocket's every one, the others' every 3rd (18 degrees) | the same |
  | `roll-rate` | -40 pi to 40 pi in steps of pi (the default) | 81 | the rocket's every one, the others' every 5th (5 pi) | the same |
  | `mach-coarse` | 0 to 2 in steps of 0.25 | 9 | every one | every component that has a column |

  Every sweep runs at full resolution: its domain values are recorded at every point (in the manifest: they depend on
  the range alone, and the program checks that every input gives the same, bit for bit), and every column with its
  running minimum and maximum over every value the sweep wrote. The rocket's columns hold the value of every point
  (what OpenRocket's default plot, the rocket's total CD over the Mach numbers, draws); another assembly's columns
  hold the values at every stride-th point and the last, which keeps the table at its size (all points of the
  other assemblies' columns would be about 2.6 MB more). A component's columns are those `CADataBranch.getClone()`
  gives, of the ten data types in the order of `CADataType.ALL_TYPES`, the components in tree order.
- **The export**: `CSVExport.exportCSV()` of the sweep over the angles of attack, byte for byte: the rocket's ten data
  types in their default units, the export panel's defaults (',', 3 decimals, exponential notation, '#', both kinds
  of comments), and the parameters in the default units the General tab's unit selectors give them. The program
  refuses a value the export would write differently anywhere within the tables' tolerance (a relative 1e-9, an
  absolute 1e-15): a tie at the third decimal, or a value at the threshold `TextUtil.doubleToString()` writes as 0.
  Over the angles of attack there is none; over the Mach numbers of `mach-coarse` the rocket's base CD of three
  designs is one (0.1525 at Mach 0.5), so the export is of the other sweep.

### Tool fixes

QtRocket fixes OpenRocket bugs 128 and 129 (plan section 14.4); the tables hold QtRocket's answers, made with
OpenRocket's own code:

- **Bug 128**: OpenRocket's dialog makes its `CAParameterSweep` when it opens, and the sweep clones the parameters
  then, sharing their listeners; at the end of every sweep it sets the swept parameter of its clone to the General
  tab's value of that moment (CAParameterSweep.java:60-61). So a sweep uses the General tab's conditions of when
  the dialog opened, except that each sweep leaves its swept parameter at the General tab's value of its end, which
  the later sweeps of the other parameters use; and every point of every sweep drives the design view. The program
  makes a new sweep right before each one runs, from the parameters as they are then, with no listener: the sweep
  QtRocket makes. (Over these tables both give the same values: every sweep is made at the fixed conditions.)
- **Bug 129**: `CAParameterSweep` writes the total roll coefficient as the roll forcing coefficient plus the roll
  damping coefficient (CAParameterSweep.java:154 and :192), where the Roll dynamics table and the force analysis
  have the forcing less the damping. The program writes every column of the total roll coefficient as the forcing
  less the damping of the same component and point, and its minimum and maximum as `CADataBranch` would have kept them
  over the values the sweep writes to it: it records every force analysis of a sweep (a delegating
  `AerodynamicCalculator`) and replays the writes, the component's own forces in `addComponentData()` and, for the
  rocket, the sums over the fin sets in `addRollData()`, with the fix. It first checks that the same replay with
  OpenRocket's sum gives OpenRocket's own column, minimum and maximum, bit for bit. The export is written from a
  copy of the sweep with the fixed column.

`manifest.json` lists both (`toolFixes`). Bug 135 (the force analysis of an active stage below two inactive ones)
does not happen in any configuration of the 29 designs.

Kept, not fixed (an inconsistency of OpenRocket's reported to the user, without a bug number yet): the sweep writes
the rocket's roll forcing, damping and total columns twice per point, the rocket's own forces of the analysis first
(`addComponentData()`, which merge the tube fin sets' roll damping) and then the sums over the analysis' `FinSet`s
(`addRollData()`), which leave a tube fin set out. For "Tube fin rocket" the rocket's roll damping is 0 at every
point while its stage's is not, and the column's minimum and maximum keep the first writes: an extreme no value of
the column reaches (Infinity over the Mach sweeps, where the damping at Mach 0 is infinite). The tables hold this as
OpenRocket computes it, and `bug129()`'s replay of the writes reproduces it.

### The tables

Every double is written with Java 17's `Double.toString()`, which reads back as the same double; NaN and the
infinities are the strings `"NaN"`, `"Infinity"` and `"-Infinity"`; non-ASCII characters are `\uXXXX` escapes. The
top-level members of a file are on lines of their own, as are the elements of a top-level list of objects.

`manifest.json`: `schema` (`"component-analysis-manifest"`), `schemaVersion`, `generator`, `openrocket` (commit,
version, dirty, Java version), `conditions` (`worst`, the dialog as it opens, `fixed` and `supersonic`: theta, aoa,
mach, rollRate in rad and rad/s), `sweeps` (name, domain, min, max, delta, `stride` of the columns of a component
other than the rocket, `rocketStride` of the rocket's, `components`: `"assemblies"` or `"all"`, and the domain
`values` of every point), `csv` (the export's sweep, fields and options), `toolFixes` and `inputs` (name, kind,
file).

`<input>.json`: `schema` (`"component-analysis"`), `schemaVersion`, `input`, `selectedIndex` (of the selected
configuration), `configurations` (each: `index`, `id`, `isDefault`, `name`, `worst` {`theta`, `recomputed`,
`tables`} and `fixed` {`tables`}), `supersonic` {`tables`} (of the selected configuration), `sweeps` (each: `name`,
`points`, `columns`) and `csv` (the export's text).
A data type is named by QtRocket's `CADataTypeId` (`"CP_X"`, `"CNA"`, ..., `"TOTAL_ROLL_COEFFICIENT"`), a component
by its golden path (`"/"` for the rocket, `"/0/1"` for the second child of its first child) and its name.

- `tables`: `theta` (the conditions' wind direction), `refLength`, `refArea`, and
  - `stability`: rows `[path, name, depth, motor, each mass, aggregate mass, aggregate CG, CP, CNa]` in the table's
    order. A motor's row has its mount's path, the motor's designation as the name, `motor` true, and a CP and CNa of
    0; the rocket's row is named "Total (Rocket)"; an assembly without lift has a CP of NaN;
  - `drag`: rows `[path, name, pressure CD, base CD, friction CD, per instance CD, total CD]`;
  - `roll`: rows `[path, name, roll forcing, roll damping, total roll coefficient]`;
  - `warnings`: the texts of the force analysis' warnings, in their order (none at the dialog's first or the fixed
    conditions in any design, where the dialog shows "No warnings."; the bodies' warning at the supersonic ones).
- `columns`: `[path, name, data type, minimum, maximum, [values at the written points]]`.

## What the C++ tests compare

`compareComponentAnalysis()` (GoldenComponentAnalysisChecks.h) makes the program's calls on QtRocket's design:
per configuration, the tables at the wind direction OpenRocket's Worst found (with Worst off) and at the fixed
conditions, then on the selected configuration the supersonic tables, the sweeps and the export. Tolerances (O-M7-10): every number within
a relative 1e-9, or an absolute 1e-15 for a value that is zero but for rounding; the domain values exactly; the
structure (rows, paths, names, order, depths, motor rows), the warnings' texts and the export's bytes exactly.
The worst wind direction of a symmetric design is rounding noise (QtRocket finds another one for 56 of the 113
configurations), so QtRocket's own Worst is checked for what any of several equally bad directions gives: one of
`getWorstCP()`'s 360 directions, the rocket's CP that of the golden, and the same direction when computed again.

## Running

Requirements: Linux, JDK 17, python3 and an OpenRocket checkout at the commit of `tests/data/goldens/manifest.json`
(5f164fd0e), which the tables record and `ComponentAnalysisGoldenTables` requires.

```sh
OPENROCKET_DIR=/path/to/openrocket OPENROCKET_CLASSPATH=... tools/openrocket-analysis/generate.sh [--check] [family...]
```

`OPENROCKET_CLASSPATH` is the runtime class path of OpenRocket's swing module (as for `tools/openrocket-plots`);
without it the script asks Gradle in the checkout (`./gradlew :swing:classes` and a task of a temporary init script
that prints the class path; OpenRocket's build files are not changed). The classes must be built from the checkout's
HEAD (the script reads the commit OpenRocket's build stamps into `build.properties`). The head of `generate.sh` lists
the rest of the environment (`JAVA`, `JAVAC`, `ALLOW_DIRTY`, `ALLOW_OTHER_COMMIT`, `ANALYSIS_WORK`).

Each table is written into the work directory and compared with the committed one byte for byte: an equal table
leaves the committed file alone, another replaces it, and a committed file the family no longer writes is removed
(`--check` only compares and exits with status 1). The component analysis takes about ten seconds.

A new family is a directory with its program, an entry in `all_families` and in the `case` of `generate.sh`, a row in
the table above, a section here and its table under `tests/data/goldens/analysis/<family>/`.

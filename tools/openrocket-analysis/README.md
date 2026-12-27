# What OpenRocket's analyses compute: the analysis goldens

`tools/openrocket-analysis` runs Java programs against OpenRocket's compiled classes and writes what OpenRocket's
analysis features (Milestone 7: the component analysis, the optimizer and the Monte Carlo analysis) compute for the
designs of the goldens, as the JSON tables QtRocket's core is compared with. The tables are committed; neither CMake
nor CI ever needs Java. They change only through this tool.

The tool is separate from `tools/openrocket-goldens` on purpose (decision O-M7-5): GoldenDumper draws the components'
UUIDs from one seeded sequence, and a new dump in it would move that sequence and with it the last bits of 71 MB of
existing goldens. It reads `tests/data/goldens/manifest.json` (the inputs, OpenRocket's commit, the digests of the
databases) and never writes it: each family records OpenRocket's commit in a manifest of its own.

| Family | Table | Read by |
|---|---|---|
| `component-analysis` | `tests/data/goldens/analysis/component-analysis/`: `manifest.json` and one `<input>.json` per example design and test rocket (29 files, about 4 MB) | `tests/core/goldens/component_analysis_golden_tests.cpp` (`ComponentAnalysisGolden`, `ComponentAnalysisGoldenTables`, `ComponentAnalysisGoldenMutation`) through `tests/core/goldens/GoldenComponentAnalysis.h` and `GoldenComponentAnalysisChecks.h` (in `QtRocket_test_support`, so that the GUI's tests of the component analysis dialog can compare with the same tables) |
| `optimizer` | `tests/data/goldens/analysis/optimizer/`: `manifest.json` and one `<case>.json` per case (9 files, about 60 KB) | `tests/core/goldens/optimizer_golden_tests.cpp` (`OptimizerGolden`, `OptimizerGoldenTables`, `OptimizerGoldenMutation`) through `tests/core/goldens/GoldenOptimizer.h` (in `QtRocket_test_support`, so that the GUI's tests of the optimization dialog can compare with the same paths) |
| `monte-carlo` | `tests/data/goldens/analysis/monte-carlo/`: `manifest.json` and one `<case>.json` per case (5 files, about 160 KB) | `tests/core/goldens/monte_carlo_golden_tests.cpp` (`MonteCarloGolden`, one ctest test in one process; `MonteCarloGoldenTables`, `MonteCarloGoldenMutation`) through `tests/core/goldens/GoldenMonteCarlo.h` (in `QtRocket_test_support`, so that the GUI's tests of the Monte Carlo dialogs can compare with the same results) |

Each family is a directory beside this README with its program (`component-analysis/ComponentAnalysisGoldens.java`,
`optimizer/OptimizerGoldens.java`, `monte-carlo/MonteCarloGoldens.java`);
`shared/` holds what every family uses: `AnalysisEnvironment` (OpenRocket set up as the goldens' harness sets it
up) and `AnalysisJson` (the writer). Its sources are also compiled by `tools/openrocket-interchange`, and with those of
`monte-carlo/` by `tools/openrocket-print` (its family monte-carlo-report): a change there is followed by
`tools/openrocket-interchange/generate.sh --check` and `tools/openrocket-print/generate.sh --check monte-carlo-report`.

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

## The family optimizer

`OptimizerGoldens` runs OpenRocket's rocket optimizer (Tools > Rocket optimization) as its dialog runs it and records
its path. A case is what a user sets up in the dialog: an example design, settled (`AnalysisEnvironment.settle()`)
and copied as the dialog copies it (`document.copy()`), one of its simulations, the modifiers chosen in the tree
(`OptimizationServiceHelper.getSimulationModifiers()` of the copy, each `initialize()`d on that simulation, as
`GeneralOptimizationDialog.startOptimization()` does), the parameter, the goal and the required stability. The run
is `OptimizationWorker`'s: a `RocketOptimizationFunction` over the simulation, a `ParallelExecutorCache` of one
thread, the `GoldenSectionSearchOptimizer` for one modifier and the `MultidirectionalSearchOptimizer` for more,
started at the modifiers' current scaled values, and a controller that ends the run once the step size is below
`OptimizationWorker.STEP_SIZE_LIMIT` (0.005; a NaN goes on, as the dialog's `stepSize < STEP_SIZE_LIMIT`).

The stability (StabilityParameter and StabilityDomain read `Application.getPreferences().getDefaultMach()`) is at
Mach 0.3, a real installation's default: the program binds test preferences that answer it over
`AnalysisEnvironment`'s injector (whose test preferences answer 0), with the same databases.

### The cases

| Case | Example, simulation | Parameter, goal | Required stability | Modifiers | Optimizer |
|---|---|---|---|---|---|
| `seek-2-cal-fin-height` | A simple model rocket, 1 | Stability (cal), seek 2 | at least 1 cal | the fin set's height | golden section |
| `seek-2-cal-fin-height-nose-length` | A simple model rocket, 1 | Stability (cal), seek 2 | at least 1 cal | the fin set's height, the nose cone's length | multidirectional, 2 |
| `maximize-cal-fins-tube-3d` | A simple model rocket, 1 | Stability (cal), maximize | at most 4 cal | the fin set's root chord and sweep, the body tube's length | multidirectional, 3 |
| `minimize-cm-two-stage` | Two stage high power rocket, 1 | Stability (cm), minimize | 20 to 50 cm | the sustainer's fin height | golden section |
| `maximize-cal-pods` | Pods--airframes and winglets, 1 | Stability (cal), maximize | none (the identity domain) | the vertical stabilizer's height, the airframe's length | multidirectional, 2 |
| `seek-15-cm-boosters` | Parallel booster staging, 1 | Stability (cm), seek 15 cm | at least 2 cal, at most 20 cm | the booster fins' height, the boosters' length, the nose cone's length | multidirectional, 3 |
| `minimize-cal-clustered` | Clustered motors, 1 | Stability (cal), minimize | at least 2 cal | the nose cone's length | golden section |
| `maximize-apogee-nose-tube` | A simple model rocket, 1 | Apogee altitude, maximize | at least 1 cal | the nose cone's length, the body tube's length | multidirectional, 2: the first 10 steps |

Together they cover both optimizers (the multidirectional search in two and three dimensions), the three goals, both
stability parameters, a flight, and every kind of required stability: none, relative, absolute and mixed (a
relative minimum with an absolute maximum, whose reference is relative). The optimum lies inside the range
(`seek-*`), on the domain's edge (`maximize-cal-fins-tube-3d`, `minimize-cm-two-stage`, `minimize-cal-clustered`)
or in a corner of the unit cube, where the multidirectional search reaches points outside it
(`maximize-cal-pods`, `seek-15-cm-boosters`). No case changes a modifier with a singular range (OpenRocket bug 167:
a negative or zero current value): the program refuses one.

The flight goal flies the simulation at the stable step without wind, as tools/openrocket-goldens'
`SimulationDumper` makes a flight reproducible: a time step of 0.01 s, the average wind model with a speed and a
standard deviation of 0, and the fixed random seed 0 (so every evaluation flies with the pitch and yaw jitter of that
seed, which QtRocket's stepper draws from the same `java.util.Random` sequence). At the default step of 0.05 s, or
with turbulence, a flight is not reproducible to the last bit, and neither is a path that compares flights. Its
controller also ends the run after 10 steps (20 evaluations, of which 19 fly; the last is outside the domain): enough
for the search's reflections and halvings, at a few seconds of flights in a debug build.

Without the dialog: the dialog writes each step's point into the simulation the function copies (OpenRocket bug 163,
which QtRocket fixes by giving the function a frozen copy of it); nothing here changes that simulation, which is the
path of the fix (it differs from the dialog's only where a modifier clamps another's value).

### The lazy evaluation list

OpenRocket's own count of evaluations depends on timing: its evaluation thread evaluates the guesses the golden
section search aborts and the points the multidirectional search queues after its last step, or not, as the threads
go. The cache is wrapped to record the LAZY evaluation list, as `tools/openrocket-probes/optimizer-paths` does: every
point the optimizer waits for that is inside the unit cube and was not waited for before (by `Point`'s own
`equals()` and `hashCode()`, as the cache's `HashMap` compares them), in the order of the waits, with the cache's
value of it. QtRocket's optimizers evaluate exactly these points, in this order. Each point is recorded with what the
function's listener heard of its evaluation (the evaluation of the point with the same coordinates, bit for bit; two
evaluations of one point must have heard the same), and the program checks that the listener's goal value is the
cache's.

### Near ties

QtRocket's stability values differ from OpenRocket's in the last bits (a relative 1e-15 measured; a seek goal's
|v - g| keeps that error of v, about 1e-10 of itself near the sought value), and a flight at the stable step within
the stable-step tolerances, so a decision of the optimizer between two values that close could go the other way and
change the path. The program replays every case from its recorded values with the optimizer's own decisions (the
golden section search's guess order `fa < fd` and its minimum of the four values; the multidirectional search's sorts
of the simplex, every pair, and its acceptance of each reflection against the current value), checks that the replay
ends every step at the recorded point, and refuses a case in which two compared values lie within 1e-7 of each other
(100 times the tolerance of the C++ comparison; a case with flights: 1e-4, 100 times the stable-step tolerance of a
summary value), relative to the larger magnitude of the two or, for a seek goal, of the sought value. Two
`Double.MAX_VALUE`s (points outside the unit cube) are the same in both implementations. The smallest margin of each
case is in its file; the smallest of all is 5.3e-5 (`seek-15-cm-boosters`).

The stability domain's decisions are near ties of their own: a last-bit difference of the stability at a limit turns
a value into `(d + 1) * 1e200`, which no replay of the recorded values sees. So the program's domain
(`MarginRecordingDomain`, around OpenRocket's `StabilityDomain`) computes the stability of every evaluation as
`StabilityDomain` does, and the program refuses a case in which an evaluation of the lazy list lies within 1e-7 of a
limit that is set (the absolute or the relative stability, as the limit is; relative to the larger magnitude of the
two; every limit that is set, even one Java does not reach). It prints the smallest of these margins of each case
(not in the tables); the smallest of all is 4.6e-4 (`minimize-cal-clustered`).

### Tool fixes

None (`toolFixes` is empty): the cases avoid OpenRocket bug 167, and the run without the dialog is that of the fix
of bug 163 (above). OpenRocket bugs 161 and 162 change nothing a case records, and the timing-dependent evaluation
count and the leaked evaluation thread (fixed by design in QtRocket) are what the lazy list leaves out.

### The tables

Every double as in the family component-analysis (Java 17's `Double.toString()`, NaN as `"NaN"`).

`manifest.json`: `schema` (`"optimizer-manifest"`), `schemaVersion`, `generator`, `openrocket` (commit, version,
dirty, Java version), `mach` (0.3), `stepSizeLimit` (0.005), `margins` (the smallest decision margins accepted,
`stability` and `flight`), `toolFixes` and `cases` (name, file).

`<case>.json`: `schema` (`"optimizer"`), `schemaVersion`, `case`, `description`, `input` (the goldens' input of the
example), `example` (its file in `data/examples`), `simulation` (`index`, `name`), `flightOptions` (null, or the
stable flight's `timeStep`, `windModel`, `windAverage`, `windStandardDeviation`, `randomSeed`, `randomSeedFixed`),
`parameter` (`id`: `stability-relative`, `stability-absolute` or `apogee-altitude`; `name`, `unitGroup`), `goal`
(`kind`: `maximize`, `minimize` or `seek`, and the sought `value` in SI units), `domain` (`kind`: `identity` or
`stability` with `minimum`, `minAbsolute`, `maximum`, `maxAbsolute`, NaN for a limit not ticked), `optimizer`
(`golden-section` or `multidirectional`), `maxSteps` (null or the flight's 10), `modifiers` (each: the component's
golden `path`, its name `component` and Java class `componentClass`, the modifier's `name`, `unitGroup` (the
UnitGroup field without `UNITS_`, as tools/openrocket-gui-pins' family optimizer), `min`, `max`, the `current` SI
value and its `scaled` value), `initial` (the initial point), `steps` (each `[old point, old value, new point, new
value, step size]` as the controller heard it), `evaluations` (the lazy list, each `[point, value, state, domain
reference, parameter value]`: the state the modifiers' SI values read back from the evaluation's copy, a Value as
`[SI value, unit]` or null; the parameter is null outside the domain, the reference null for the identity domain),
`result` (`optimum`, `value`, `steps`, `evaluations`) and `margin` (`smallest`, at `step`, and its `limit`).

### What the C++ tests compare

`setUpGoldenOptimizerCase()` (GoldenOptimizer.h) sets each case up on QtRocket's classes as the dialog does (the
example loaded with `loadSettledGoldenExample()`, `OpenRocketDocument::copy()`, the case's modifiers of
`DefaultSimulationModifierService` found by component path and name, `initialize()`, the stability at the manifest's
Mach number, and the frozen base: a `duplicateForIndependentSimulation()` of the simulation), and
`runGoldenOptimizerCase()` runs it through `SynchronousOptimizationDriver` (every evaluation and flight on the test
thread). Compared (`goldenOptimizerSetupDifferences()`, `goldenOptimizerDifferences()`; tolerances O-M7-10): the
modifiers' ranges, current and scaled values and the initial point exactly; every step's points and step size, the
lazy list's points, the states and the counts exactly; every value within a relative 1e-9 (the flight goal: 1e-6),
a seek goal's value relative to itself plus the sought value; the units of the references and parameter values
exactly. `OptimizerGoldenMutation` changes the golden one thing at a time and expects the one line that reports it.

## The family monte-carlo

`MonteCarloGoldens` runs OpenRocket's landing-dispersion (Monte Carlo) analysis, `MonteCarloSimulationRunner.run()`,
on example designs and records what QtRocket replays and compares. A case is the simulation of an example, loaded
with `GeneralRocketLoader` and settled (`AnalysisEnvironment.settle()`), with the stable options of
`tools/openrocket-goldens`' `SimulationDumper`: a time step of 0.01 s and the standard deviation of every wind model 0
(no turbulence; the average wind's speed and direction as the example has them); every trajectory's random seed is its
sample's (`applySampledOptions()`: fixed, the master seed for the nominal run). The analysis runs on one thread
(`threadCount(1)`; its results do not depend on it). At the stable step without turbulence a trajectory is
reproducible to about 1e-12 m, so QtRocket, given OpenRocket's samples, flies the same trajectories (QtRocket draws
other samples from a seed: decision U-M7-2; the replay takes OpenRocket's).

### The cases

| Case | Example, simulation | Runs, seed | Uncertainties |
|---|---|---|---|
| `simple-default-spreads` | A simple model rocket, 1 | 20, 13579 (the M7 scouting's seed; its case had the mixed distributions) | the 13 parameters at the dialog's default spreads (`LandingDispersionDialog.createParameterRows()`, in SI units), all normal |
| `simple-mixed-distributions` | A simple model rocket, 1 | 20, 22222 | the same spreads, uniform and log-normal where OpenRocket allows them (log-normal on relative parameters only): wind direction, launch guide direction, normal force and deployment timing uniform, air density, axial drag and recovery drag log-normal (the M7 scouting's distributions; its seed 13579 meets rule E here) |
| `two-stage-high-power` | Two stage high power rocket, 1 | 10, 13579 | the default spreads, all normal: two landing bodies (the sustainer and the separated booster) |
| `dual-parachute-deployment` | Dual parachute deployment, 1 | 10, 24680 | the default spreads, all normal: a drogue at the apogee and the main parachute at 152.4 m |

The seeds avoid what a last-bit difference could decide otherwise. The program flies every trajectory once more as the
runner flies it (a duplicate of the simulation, the runner's `applySampledOptions()` and a variation listener, by
reflection), checks that it gives the runner's result bit for bit, and refuses a case in which a branch deploys a
recovery device or tumbles before its APOGEE event or within 1e-4 s after it: rules E (a branch that passes its apogee
under a parachute takes the landing stepper's Euler step to it, which may leave the 1 ms step after it or not: its
apogee 1 ms later and its descent on another time grid) and T (a stage that tumbles before its apogee) of
`tests/core/goldens/simulation_stable_golden_tests.cpp`. The mixed distributions with the seed 13579 met rule E (run
5 deploys 3.6 ms before its apogee). Rule H (hunting) needs no refusal but chose a seed: with the seed 13579 the
dual parachute deployment's run 1 is calm (its varied wind is 0), hunts the whole way to 591 m and lands where the
hunting leaves it, which a one-ulp perturbation of its flight moved by 17 % of its tolerance (the C++ probe of the M7
run 3 M5, `monte_carlo_golden_tests.cpp`'s comment has its numbers). The program prints the calm runs and the smallest
time by which a deployment or a tumble follows its apogee.

### Tool fixes

None (`toolFixes` is empty). QtRocket fixes OpenRocket bug 158 (the "Ignition timing" variation shifts an ignition
that the launch triggers after a delay, an air start, which OpenRocket shifts only after the lift-off): no case
meets it, and the program refuses one that would (a motor of the simulation's configuration ignited by the launch,
or automatically in the launch stage, after a delay, while the case varies the ignition timing).

### The tables

Every double as in the family component-analysis (Java 17's `Double.toString()`, NaN as `"NaN"`).

`manifest.json`: `schema` (`"monte-carlo-manifest"`), `schemaVersion`, `generator`, `openrocket` (commit, version,
dirty, Java version), `timeStep` (0.01), `parameters` and `metrics` (`MonteCarloParameter.values()` and
`MonteCarloMetric.values()` by name, in their order), `toolFixes` and `cases` (name, file).

`<case>.json`: `schema` (`"monte-carlo"`), `schemaVersion`, `case`, `description`, `input` (the goldens' input of
the example), `example` (its file in `data/examples`), `simulation` (`index`, `name`), `flightOptions` (the
`timeStep`, `windModel`, the average wind's `windAverage`, `windDirection` and `windStandardDeviation`, and the
number of `windLevels` of the multi-level model), `settings` (`runCount`, `seed`, `threadCount` and `uncertainties`:
`[parameter, distribution, spread in SI units]` in the parameters' order), `nominal` and `runs` (one per line, in
run order), each a trajectory: `run`, `simulationSeed`, `variations` (the 13 parameters' sampled variations by
ordinal, 0 for a parameter that does not vary, all 0 for the nominal run), `failure` (the trajectory's failure or
null), `maximumAltitude`, `flightTime`, `landingPoints` (`[body id, branch index, branch name, east, north]`),
`bodyFailures` (`[body id, branch index, branch name, message]`) and `branches` (`[branch id, branch index, branch
name, [the 7 metrics in their order, null for one that is missing], failure or null]`); then the result's
`landingBodies` (`[body id, branch index, branch name, landing points, failure count]`, in
`getLandingBodies()`'s order), `flightBranches` (`[branch id, branch index, branch name]`), `dispersion` (per body
with a landing point, `DispersionStatistics` of its points: `sampleCount`, the means, the covariances,
`meanRangeFromPad`, `meanBearing`, `majorAxisBearing`, `containmentRadii` `[p, radius]` at 0.5, 0.9 and 0.95, and
`ellipses` `[sigma, centre east, centre north, semi-major, semi-minor, angle]` at 1, 2 and 3), `metrics` (per flight
branch and metric `[branch id, metric, values, missing]`, and when there is a value `MetricStatistics` of them:
`minimum, maximum, mean, median, standard deviation, [[0.05, P5], [0.95, P95]]`) and `csv` (the CSV export of the
result, `LandingDispersionCsvExporter.write()` by reflection, with Linux's `\n` line ends).

### What the C++ tests compare

`MonteCarloGolden` replays every case: `setUpGoldenMonteCarloCase()` (GoldenMonteCarlo.h) loads and settles the
example (`loadSettledGoldenExample()`) and gives its simulation the case's stable options, and
`runGoldenMonteCarloCase()` makes a `MonteCarloAnalysis` with the case's settings and OpenRocket's samples and runs
it on a `SimulationRunner` (`runOn()`). Compared (`goldenMonteCarloDifferences()`; tolerances O-M7-10): every
trajectory's sample, failure, landing points' bodies, failed bodies and branches exactly, its numbers within the
stable-step tolerances of `GoldenStableSimulations.h` (a time within 1e-4 s; another number within a relative 1e-6
of its scale: itself, or for a landing coordinate the larger of the trajectory's maximum altitude and the point's
distance from the pad), and the result's landing bodies, flight branches and counts exactly; a changed variation of
a recorded run moves its trajectory beyond the tolerances. `MonteCarloGoldenTables` compares what needs no flight:
the statistics QtRocket computes of OpenRocket's own landing points and metric values
(`goldenMonteCarloStatisticsDifferences()`: exactly what only + - * / and sqrt compute, within a relative 1e-12
what goes through hypot, atan2, cos or sin) and `LandingDispersionCsvExport`'s CSV of OpenRocket's result
(`goldenMonteCarloCsvDifferences()`: the same lines and fields, a number the same double, the range from the pad
within a relative 1e-12). `MonteCarloGoldenMutation` changes a trajectory, the statistics or a CSV one thing at a
time and expects the one line that reports it.

## Running

Requirements: Linux, JDK 17, python3 and an OpenRocket checkout at the commit of `tests/data/goldens/manifest.json`
(5f164fd0e), which the tables record and `ComponentAnalysisGoldenTables`, `OptimizerGoldenTables` and
`MonteCarloGoldenTables` require.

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
(`--check` only compares and exits with status 1). The component analysis takes about ten seconds, the optimizer
about as long, the Monte Carlo analysis about fifteen seconds.

A new family is a directory with its program, an entry in `all_families` and in the `case` of `generate.sh`, a row in
the table above, a section here and its table under `tests/data/goldens/analysis/<family>/`.

# What OpenRocket's simulation plots show: the core's plot goldens

`tools/openrocket-plots` runs Java probes against OpenRocket's compiled classes and turns what they print into
the JSON tables QtRocket's core plot model is compared with: the two of the simulation plots (Milestone 4, run 1,
part P3), the one of Milestone 7's charts (run 1, part K2) and the one of the component analysis plots (Milestone 7,
run 2, part G1). The tables are committed; neither CMake nor CI ever needs Java. They change only through this
tool.

| Table | What it holds | Read by |
|---|---|---|
| `tests/data/goldens/plots/simulation-plots.json` (about 1.2 MB) | every stored simulation of the 16 examples (54) with each of the 9 preset plot configurations: 486 plots, compact | `tests/core/plot/simulation_plot_golden_tests.cpp` (`SimulationPlotGolden`, `SimulationPlotGoldenTables`) through `tests/core/plot/SimulationPlotGoldens.h` |
| `tests/data/goldens/plots/simulation-plot-details.json` (about 0.85 MB) | ten of those simulations, all 9 plots each, in detail | the same |
| `tests/data/goldens/plots/m7-chart-pins.json` (about 0.2 MB) | JFreeChart 1.5.6's histogram bins, box statistics and automatic axis ranges, with OpenRocket's Monte Carlo metric charts over 29 value sets (`M7ChartsProbe`, below) | `tests/core/plot/m7_chart_pins_golden_tests.cpp` (`M7ChartPinsGolden`, `HistogramBinsGolden`, `BoxAndWhiskerStatisticsGolden`, `NumberAxisAutoRangeGolden`) through `tests/core/plot/M7ChartPins.h` |
| `tests/data/goldens/plots/ca-plots.json` (about 0.55 MB) | OpenRocket's component analysis plots of the 16 examples, five each over a parameter sweep (`CAPlotsProbe`, below) | `tests/core/plot/ca_plot_golden_tests.cpp` (`CAPlotGolden`, `CAPlotGoldenTable`, `CAPlotGoldenMutation`) through `tests/core/plot/CAPlotGoldens.h` |

`SimulationPlotGoldens.h` (in `QtRocket_test_support`, so that the GUI's tests of the plot dialog can read the
same tables) reads both into structs; `simulation_plot_golden_tests.cpp` loads each example as the goldens'
harness loads it (`loadGoldenExample()`, a `DesignFileEnvironment`), builds every plot with
`SimulationPlotConfiguration` and `SimulationPlotModel` and compares everything exactly, to the bit.

## The probe

`probe/SimulationPlotsProbe.java` sits in OpenRocket's package `info.openrocket.swing.gui.plot`, so that it
reaches the package-private and protected members of the plot classes (`Plot.filledConfig`, `Plot.data`, the
legend items, `SimulationPlot`'s series names; private fields and methods by reflection). It runs headless on the
core's `ServicesForTesting` with `SwingPreferences`, the bundled motor database (`data/motors/initial_motors.db`)
and no component presets, with the UUIDs of `tools/openrocket-gui-pins`' `DeterministicUuids` (reseeded for each
design). For every simulation of the examples (`data/examples`, in the order of the goldens' manifest) that has
stored data, and for every preset, it

- chooses the preset through OpenRocket's own `SimulationPlotPanel`, as a user does (its preset combo box: a copy in
  the default units), and prints the configuration the panel holds;
- prints the automatic axes `fillAutoAxes()` chooses on the first branch, with the ranges it fitted them to, and
  every candidate it scores (the automatic rows on the left or the right axis, the first automatic row the most
  significant, the left axis first), with its goodness and ranges;
- prints the colour the panel shows for each row as the index of the palette colour (`computeDefaultPlotColors()`'s
  arithmetic replayed, before `Util.getPlotColor()` wraps it to the palette's 10 colours, as
  `SimulationPlotModel::computeDefaultColorIndices()` gives it; each index is checked against the colour the panel
  computed);
- makes the plot as the plot dialog does (`SimulationPlot.create()`, before `setShowEvents()` draws anything) and
  prints the filled configuration's ranges over every branch, the titles, the domain axis (label and range), the
  y axes (labels, ranges and series), the series (name, axis, branch, row, unit, number of points, a digest of the
  points, the extremes and the first, middle and last point), three readout tool tips of each series (its first,
  middle and last point) with the series' name there, and the legend;
- replays the events from `SimulationPlot`'s `eventList`: the list, the groups of every branch and of each branch
  (`fillEventLists()`), the domain widened for the event lines (`plotVerticalLineMarkers()`, the time domain only)
  and the icons of every branch from the last (`plotIconMarkers()`), with their tool tips through
  `Plot.formatTooltip()`.

Every double is printed with `Double.toHexString`; `gen_simulation_plots.py` writes it as the shortest decimal that
reads back as the same double (NaN and the infinities as the strings `"NaN"`, `"Infinity"` and `"-Infinity"`).

### Where QtRocket's answers are not OpenRocket's

QtRocket fixes some of OpenRocket's plot bugs (the plan's section 11.4); the tables hold QtRocket's answers, derived
with OpenRocket's own code:

- Bug 41: `fillEventLists()` keeps a group's events in a `HashSet` of identity hashes, so the time OpenRocket draws a
  group at (the set's first event), its label's order and its icons' tool tips change from run to run. The probe
  replays `fillEventLists()` with each group's events in `eventList` order (stably sorted by time) and draws the
  group at its first event, as `SimulationPlotModel` does; everything else of the replay is OpenRocket's code.
- Bug 45: the common zero of `PlotConfiguration.fitAxes()` divides by zero when the left range starts or ends at
  exactly zero and the right one spans zero, which gives the right axis an infinite bound. The probe's
  configurations are a `CommonZeroFixedConfiguration` (`SimulationPlotConfiguration` with `fitAxes()` line for line
  and the fix: the common zero is left out when it would give an infinite bound), whose clones (`fillAutoAxes()`'s
  candidates, the plot's filled configuration) fit their axes the same way. It changes one plot of the 486,
  "Dual parachute deployment" simulation 0 with the time step preset: there the table also records OpenRocket's own
  choice (`"openRocket": {"bug": 45, ...}`, with its candidates, one of which has an infinite bound), and the
  generator refuses any other difference.
- Bug 42: OpenRocket's renderer draws every row of an axis in its first row's colour with several branches;
  QtRocket's series and legend take the colour the panel shows for their row, which is what the tables hold
  (`panelColors`).
- Bug 43 (the domain axis loses its label when the event lines widen it): the probe reads the domain axis before
  the events are drawn; the widened range is replayed.
- Bug 46 is not replayed: a branch without values of a row's type (no column of it, or only NaN) has NaN extremes,
  which make OpenRocket's `Math.min` and `Math.max` drop the row's range, while QtRocket ignores them. The probe
  prints `NAN-EXTREME` for a row whose extremes are NaN in some of the branches `fitAxes()` combines and not in
  others, and the generator refuses it. No stored simulation of the examples has such a branch.

### Digests

Two kinds of values are stored as digests, the first 16 hexadecimal digits of a SHA-256:

- A series' points (`"digest"` of a series): the x values, then the y values, each as the 8 little-endian bytes
  of `Double.doubleToLongBits()` (every NaN as `0x7ff8000000000000`). The probe computes it.
- A plot's icons (`"icons"` of the compact table): `"digest"` of the lines
  `"<series> <group> <time> <x> <y> <y on the left axis> <look>\n"` of every icon in drawing order (the doubles as
  the 16 hexadecimal digits of `doubleToLongBits()`; the look is the type of the group's event of the highest
  ordinal, for a warning followed by `/` and its priority: `SIM_WARN/NORMAL`), and `"toolTipDigest"` of the icons'
  tool tips, each followed by `"\n"`. The generator computes them from the icons the probe prints.

`SimulationPlotGoldens.h` computes both the same way.

### The tool tips and the libm

`DecimalFormatter.df()` counts the digits of a value below 0.1 with `Math.floor(Math.log10(1 / v))`, which
another `log10` could floor to the integer below when `1 / v` is a power of ten or within a rounding of one. The
probe marks every value of a tool tip for which `1 / v` is within 1e-12 of a power of ten and the two digit counts
format it differently, and the generator refuses a table with such a value: none of the stored values is one (the
exact powers of ten, 0.01 and 0.001, format alike either way), so the tool tips compare exactly on every platform.

## The tables

`simulation-plots.json`: `"presets"` (OpenRocket's 9, with their rows and events) and `"simulations"`, each with
its branches (name, points, separation time and index), its series labels (`Util.generateSeriesLabels()`) and
`"plots"`, one per preset: the panel's configuration (`"rows"`: type, unit, axis), `"auto"`, `"candidates"`,
`"filled"` (axes and the left and right range), the titles, `"domainLabel"`, `"domainRange"`,
`"domainRangeWithEventLines"` (null for a domain other than the time), `"yAxes"`, `"panelColors"`, `"series"`,
`"legend"`, `"groups"` (of every branch: time, look, events `[type, time, branch]`, label) and `"icons"` (count
and digests).

`simulation-plot-details.json`: for the simulations of `DETAILS` in `gen_simulation_plots.py`, each plot's series
(extremes, first, middle and last point, in the order of the compact table's series), readout tool tips, event
list, groups of each branch and icons (series, group, time, x, y, y on the left axis, look and tool tip).
Simulations are numbered from 0, in the order of their document. The ten cover a single stage (A simple model
rocket 0, beside the plot model's hand pins), warnings (3D printable nose cone and fins 2, "Simulation 3 - too
short delay"), payloads with two branches (ARC payload rocket 0; Deployable payload 2, its too short delay), bug
45's plot (Dual parachute deployment 0), a parallel booster's branch (Parallel booster staging 0), powered pods
(Pods--powered with recovery deployment 0), roll control with an air start and a flight data type OpenRocket does
not know (Simulation extensions 2, "Roll control + air-start"), three branches of which two have the same name
(Three stage low power rocket 0) and two stages (Two stage high power rocket 0).

The generator checks what the tests rely on: the panel kept every preset as it is (no row dropped, no
appearance), the filled configuration's axes are the automatic ones, no candidate's range is infinite after
bug 45's fix, OpenRocket's own choice differs only where bug 45 gave a candidate an infinite bound, no row's range
is one bug 46 changes, every panel colour is a palette index, and no tool tip depends on the libm. The probe
escapes a backslash, tab, line feed and carriage return in what it prints, so a name with a line break stays one
record.

## Milestone 7's charts: M7ChartsProbe

The Monte Carlo metric charts (Milestone 7) draw with JFreeChart 1.5.6 (the jar of OpenRocket's Gradle build, whose
Maven artifact carries a pom naming the GNU Lesser General Public Licence and no sources). QtRocket ports what they
compute into the Qt-free core (`plot/HistogramBins`, `plot/BoxAndWhiskerStatistics`, `plot/NumberAxisAutoRange`,
from the jar's bytecode) and compares the ports with JFreeChart itself. `probe/M7ChartsProbe.java` sits in
OpenRocket's package `info.openrocket.swing.gui.simulation`, so that it reaches `MonteCarloMetricsPanel`'s
package-private statics (`binsForSampleCount()`, `createHistogramDataset()`, `createBoxDataset()`,
`configureBoxPlot()`, `configureBoxRenderer()`), and runs headless on the core's `ServicesForTesting` with
`SwingPreferences`. It prints

- `BINS_FOR_SAMPLE_COUNT`: OpenRocket's bin count for 54 sample counts;
- `AUTO_RANGE`: `NumberAxis.autoAdjustRange()` (through `configure()`, on a plot whose `getDataRange()` answers a
  given range, or null) for 28 data ranges (flat, tiny, huge, infinite, at and around zero) under 15 settings of
  the axis (zero included or not, sticky or not, the three range types, a fixed auto range, a minimum size of 2,
  other margins);
- `SERIES`: `HistogramDataset.addSeries()` with a bin count, over the values' range or a given one (values on the
  edges, outside a given range, NaN, a zero spread, no bins, no values);
- `SET`, `SET_HISTOGRAM` and `SET_BOX`: 29 value sets (fixed ones, and some drawn from `java.util.Random` with fixed
  seeds: 100 and 2500 normal values, 500 uniform ones), in the SI unit of distance: OpenRocket's
  `createHistogramDataset()` (its bin count, its zero-spread padding, JFreeChart's bins), the x and y ranges of the
  histogram chart `MonteCarloMetricsPanel` draws (`ChartFactory.createHistogram()`), `createBoxDataset()`
  (JFreeChart's `BoxAndWhiskerCalculator`), and the value axis of its box chart (`createBoxAndWhiskerChart()`,
  `configureBoxPlot()`, `configureBoxRenderer()`). Each chart carries the markers OpenRocket's do (a 5 % to 95 %
  band, a nominal value far beyond the data, the mean), which JFreeChart leaves out of the ranges, and is drawn
  once into an image before its axes are read.

`gen_m7_chart_pins.py` writes the transcript as the table, one record per line, every double as in the simulation
plots' tables. It refuses an error of JFreeChart where none is expected: only a fixed auto range lost in the last
place of the upper bound (`setRange()`: "A positive range length is required"), `addSeries()` without bins or
values, and the charts of the value set with an infinity (JFreeChart refuses to draw it: "Must be finite.") fail.
The tests compare everything exactly: the ports throw `BugError` where JFreeChart throws, and leave the axes of the
undrawable set uncompared. What the table showed that the scouting had not: the box chart's value axis spans the
regular extremes (where the whiskers end), not the outliers (`DatasetUtils.iterateToFindRangeBounds()`' case of a
`BoxAndWhiskerCategoryDataset`).

## Milestone 7's component analysis plots: CAPlotsProbe

The component analysis dialog's Plot / Export tab plots a parameter sweep (`CAParameterSweep`) with OpenRocket's
`CAPlot` over a `CAPlotConfiguration` (Milestone 7, run 2, part G1: QtRocket's `plot/CAPlotModel` and
`plot/CAPlotConfiguration`). `probe/CAPlotsProbe.java` sits in OpenRocket's package `info.openrocket.swing.gui.plot`,
so that it reaches `Plot`'s protected members (`filledConfig`, `data`, the legend items), and runs headless on the
core's `ServicesForTesting` with `SwingPreferences` (which `Plot` needs), the bundled motor database and the bundled
component presets: each example is loaded, its UUIDs reseeded from its golden input's name, and its automatic
dimensions settled (`tools/openrocket-analysis`' `AnalysisEnvironment.settle()`, compiled with the probe), so that the
designs are those of the component analysis goldens. For every example (in the order of the goldens' manifest) it
makes five plots, each over one sweep of the selected flight configuration at the component analysis goldens' fixed
conditions (30 degrees, 5 degrees, Mach 0.8, 60 degrees per second), the sweeps those goldens hold:

| Plot | Sweep | Rows (the first components `CADataType.calculateComponentsForType()` offers, kept by the row selector's `retainValidComponentsOrRocket()`) |
|---|---|---|
| `preset` | `mach` (0 to 5, 201 points) | the plot panel's preset "Total CD vs. Mach number": the total CD of the rocket (the row selector's choice without one) |
| `two-axes` | `angle-of-attack` (31 points, in degrees) | the CP in mm (3 components) on the left axis, CNa (3) on the right one, the pressure CD (1) on an automatic axis |
| `negative` | `angle-of-attack` (in rad) | the total roll coefficient (3): all negative at the roll rate of 60 degrees per second |
| `roll-damping-over-mach` | `mach-coarse` (0 to 2, 9 points) | the roll damping coefficient (3) on an automatic axis: infinite at Mach 0 for "Tube fin rocket" |
| `roll-rate` | `roll-rate` (81 points, in degrees per second) | the roll forcing coefficient (3) on the left axis, the total roll coefficient of the rocket on the right one |

For each it prints what `new CAPlot(...)` makes: the configuration (the components by golden path), the automatic
axes and the filled ranges, the titles, the domain axis, the y axes, the series (their y values in the rows' units,
the x values once, the swept values in SI, the palette index of each colour, checked against the renderer's), the
legend, three readout tool tips of each series (its first, middle and last point) and whether the chart draws into an
image; and, for the generator's checks, each chosen component's running extremes and the finite extremes of its
column.

### Where QtRocket's answers are not OpenRocket's

The table holds QtRocket's answers, derived with OpenRocket's own code (plan section 14.4):

- Bug 129: `CAParameterSweep` writes the total roll coefficient as the forcing plus the damping (CAParameterSweep.java:154
  and :192). The probe makes the sweep a second time with its own copy of `CAParameterSweep.sweep()` (`FixedSweep`,
  line for line), whose total roll coefficient is the forcing less the damping, and checks every other column, every
  minimum and maximum, and OpenRocket's sums, against OpenRocket's own sweep, bit for bit.
- Bug 131: `CAPlotConfiguration.calculateAxisBounds()` starts a row's maximum at `Double.MIN_VALUE`
  (CAPlotConfiguration.java:91-92), so an all-negative row's axis reaches 0; and a chosen component with NaN extremes
  makes its axis NaN (as M4's bug 46). The probe's configurations are a `FixedConfiguration` (`CAPlotConfiguration`
  with QtRocket's `calculateAxisBounds()`: no start value, a NaN extreme ignored), whose clones fit their axes the same
  way.
- Infinite extremes (an OpenRocket crash found while porting, unnumbered): a column's running minimum or maximum can be
  infinite (the roll damping at Mach 0 of a design with tube fins, kept by the rocket's columns even where no value
  shows it: tools/openrocket-analysis' README), which gives OpenRocket's axis an infinite bound; JFreeChart then
  refuses to draw the chart ("Must be finite."). The `FixedConfiguration` replaces such an extreme by the column's
  smallest or largest finite value (none: ignored), as QtRocket does.

Where OpenRocket's own plot (its sweep with its configuration) has other ranges or does not draw, the table also
holds them (`"openRocket"`), and every plot names the fixes that change it (`"fixes"`: `"129"`, `"131"`,
`"131-nan"`, `"infinite-extreme"`); the generator refuses a plot whose OpenRocket answer differs where no fix
applies. Over the 80 plots: bug 129 changes the 32 with a total roll row, bug 131 the all-negative rows of 11
designs, and "Tube fin rocket"'s roll damping over the Mach numbers is the one OpenRocket cannot draw.

`gen_ca_plots.py` writes the table, one plot per line, every double as in the other tables. It checks what the tests
rely on: 16 examples of five plots, every chart drawn, the filled axes the automatic ones, no infinite range, the
series' points, colour indices (their places) and legend keys (`<row>:<component>`), one legend entry per series;
the conditions those of the component analysis goldens' manifest; and every swept value the component analysis goldens
hold for the same design and sweep (the rocket's columns at every point, the other assemblies' at their strides,
every component's over `mach-coarse`), with the column's minimum and maximum, equal to the probe's, bit for bit: the
two tables describe the same analysis. It marks a tool tip "risky" when a value within a relative 1e-11 of one it
shows, or a libm's last bit (`SimulationPlotsProbe`'s rule), could change its text; the C++ test leaves those out,
and the table has none.

`tests/core/plot/ca_plot_golden_tests.cpp` loads each example settled (`loadSettledGoldenExample()`), sweeps with
QtRocket's `CAParameterSweep` at the table's conditions, builds each plot's configuration (the preset from QtRocket's
own with the rocket its row selector chooses; the others from the table, their components checked to be the first
QtRocket offers) and compares `CAPlotModel` with the table (`compareCAPlotModel()`): the automatic axes, the titles,
the labels, the series' names, rows, components, legend keys, units and colour indices, the legend and the tool tips
exactly; the ranges and the data within a relative 1e-9 (an absolute 1e-15 for a value zero but for rounding).

## Running

Requirements: Linux, JDK 17, python3 and an OpenRocket checkout at the commit of
`tests/data/goldens/manifest.json` (5f164fd0e), which the tables record and `SimulationPlotGoldenTables` requires.

```sh
OPENROCKET_DIR=/path/to/openrocket OPENROCKET_CLASSPATH=... tools/openrocket-plots/generate.sh [--check]
```

`OPENROCKET_CLASSPATH` is the runtime class path of OpenRocket's swing module (as for
`tools/openrocket-gui-pins`); without it the script asks Gradle in the checkout (`./gradlew :swing:classes` and a
task of a temporary init script that prints the class path; OpenRocket's build files are not changed). The
classes must be built from the checkout's HEAD (the script reads the commit OpenRocket's build stamps into
`build.properties`). The head of `generate.sh` lists the rest of the environment (`JAVA`, `JAVAC`, `ALLOW_DIRTY`,
`ALLOW_OTHER_COMMIT`, `PLOTS_WORK`). The script runs the three probes; CAPlotsProbe also reads the bundled
component presets (`data/components`) and compiles `tools/openrocket-analysis/shared/AnalysisEnvironment.java`, and
`gen_ca_plots.py` reads the component analysis goldens (`tests/data/goldens/analysis/component-analysis/`).

Each table is written into the work directory and compared with the committed one byte for byte: an equal table
leaves the committed file alone, another replaces it (`--check` only compares and exits with status 1). The probes
print the same on every run: they use no clock and no random number but seeded ones (the UUIDs; M7ChartsProbe's
value sets), and run with a fixed locale, time zone and encoding, a fresh home directory and `java.util.prefs` store
in the work directory (their `SwingPreferences` live there, which only Linux's implementation reads from that place:
elsewhere it would use the user's own OpenRocket preferences). It takes about forty seconds.

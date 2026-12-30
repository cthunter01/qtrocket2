# What OpenRocket prints: the print goldens

`tools/openrocket-print` runs Java programs against OpenRocket's compiled classes and writes what OpenRocket's Print
design info (Milestone 8: the templates, the fin marking guide, the rule and their pages; the design report, the
parts detail and the Monte Carlo report) prints of the designs, as the JSON files QtRocket's core is compared with.
The files are committed; neither CMake nor CI ever needs Java. They change only through this tool.

The tool is separate from `tools/openrocket-goldens` (GoldenDumper draws the components' UUIDs from one seeded
sequence, which a new dump would move) and from the other tools of Milestone 8 (decision O-M8-2: no two parts of a
run edit one `generate.sh`), as `tools/openrocket-analysis` is. It reads `tests/data/goldens/manifest.json` (the
examples, OpenRocket's commit, the digest of the motor database) and never writes it: each family records
OpenRocket's commit in a manifest of its own.

| Family | Files | Read by |
|---|---|---|
| `print-templates` | `tests/data/goldens/print/print-templates/`: `manifest.json`, one `<design>.json` per design (23 files), `rule.json` and `designs/` (the 7 synthetic designs as `.ork` files); about 1.7 MB | `tests/core/print/print_templates_golden_tests.cpp` (`PrintTemplatesGolden`, `PrintTemplatesGoldenLayouts`, `PrintTemplatesGoldenRule`, `PrintTemplatesGoldenTables`) through `tests/core/print/PrintTemplatesGoldens.h` and `PrintItemTranscript.h` (in `QtRocket_test_support`, so that the GUI's tests of the printed pages can compare with the same files) |

| `print-report` | `tests/data/goldens/print/print-report/`: `manifest.json`, one `<kind>-<case>.json` per case (47 design reports, 25 parts details) and `designs/` (the 11 synthetic designs as `.ork` files); about 3.8 MB | `tests/core/print/print_report_golden_tests.cpp` (`PrintReportGolden`, `PrintReportGoldenCase`, `PrintReportGoldenDesignReport`, `PrintReportGoldenPartsDetail`: the family as it is committed) through `tests/core/print/PrintReportGoldens.h` (in `QtRocket_test_support`), whose `printReportPageDifferences()` the reports' models are compared with |

| `monte-carlo-report` | `tests/data/goldens/print/monte-carlo-report/`: `manifest.json` and one `<case>.json` per case (19 files); about 1.4 MB | `tests/core/print/monte_carlo_report_golden_tests.cpp` (`MonteCarloReportGolden`: the family as it is committed; `MonteCarloReportGoldenPages`: `MonteCarloReportModel` against every case) and `monte_carlo_report_charts_golden_tests.cpp` (`MonteCarloReportChartsGolden`, `MonteCarloReportChartsGoldenCase`: `MonteCarloReportCharts` against every chart) through `tests/core/print/MonteCarloReportGoldens.h` (in `QtRocket_test_support`) and `PrintReportGoldens.h`' `printReportPageDifferences()` |

Each family is a directory beside this README with its program; `shared/` holds what every family uses:
`PrintEnvironment` (OpenRocket set up as below), `PrintJson` (the writer), `RecordingGraphics` (the drawing calls'
recorder), `PrintFixes` (the switches of QtRocket's fixes) and `PdfReadBack` (a PDF that iText wrote read back with
iText's own parser: its pages, texts, lines, paths and images as lines of text in the frame of QtRocket's
`PrintItem`s, points with the origin at the top left corner of the page as it is shown, a rotated page turned).
`probes/` holds the probes whose output tests pin by hand (below, "The probes").

## How OpenRocket is run

As the print-templates scout's probes and the parts of Milestone 8 run 1 ran it, so that a design here is the design
QtRocket's tests load:

- **Bootstrap**: Guice with the core's `ServicesForTesting` (compiled from OpenRocket's test sources) overridden by
  `PluginModule`, `SwingPreferences` as the application's preferences, an **empty component preset database** (the
  designs are loaded without presets, as QtRocket's tests load them: `DesignFileEnvironment::Presets::NONE`) and the
  bundled thrust curve database (`data/motors/initial_motors.db`, read from a copy in the work directory; `generate.sh`
  refuses to run unless its SHA-256 digest is the one the goldens' manifest records).
- **Settled**: each design's automatic dimensions are settled before anything is printed
  (`PrintEnvironment.settle()`, tools/openrocket-goldens' `AutomaticDimensions.settle()` line for line; the C++ tests
  load a design with `loadSettledPrintDesign()`).
- **Swing**: headless, with Java2D's default look and feel (Metal), but for the panels' foreground colour, set to
  black as OpenRocket's default Light theme (FlatLightLaf, `@foreground = #000`) gives it: a component's `print()`
  draws in it where the component sets no colour (the rule). The template colours are the print settings' defaults
  (`TemplateProperties.setColors(new PrintSettings())`, as the print dialog sets them).
- **Determinism**: `tools/openrocket-gui-pins/shared/probe/DeterministicUuids` makes `UUID.randomUUID()` a seeded
  sequence, reseeded from each synthetic design's name; a fixed locale, time zone and encoding; a home directory,
  `java.util.prefs` store and temporary directory of the run's own. Nothing written holds a timestamp, an absolute path
  or a font's metrics. Two runs write the same bytes.

## The family print-templates

`print-templates/PrintTemplatesGoldens.java` prints the templates of every design with OpenRocket's own code and
QtRocket's fixes of OpenRocket bugs 192-198 and 209 (below).

### The designs

The 16 examples (`data/examples`, the inputs of kind `example` of the goldens' manifest, in its order) and 7 synthetic
designs, the cases the examples lack, built in OpenRocket's API as the print-templates scout's probe and part P3's
probe built them (`print-templates/SyntheticDesigns.java`), saved with `OpenRocketSaver` (plain XML of file version
1.11, `designs/<name>.ork`) and loaded again from that file, so that QtRocket's tests read the same design:

| Design | What it holds |
|---|---|
| `edge-nosecones` | nose cones: a plain one, one whose shoulder is wider than the cone (bug 195), a tail cone with a fore shoulder (bug 196); no fins (bug 194) |
| `edge-transitions` | transitions: equal radii (size 0 x 35, nothing drawn), steep (theta >= 270), medium, a boattail, a pointed one; no fins |
| `edge-fins` | canted trapezoidal fins with a tab, a launch lug and a rail button on one tube, tube fins on another |
| `edge-rings` | centering rings: a clustered mount, a split cluster, a single mount off the axis (bug 197), a ring longer than the mount it encloses (bug 198); no fins |
| `fmg-three-tubes` | three finned tubes, the first wider than the second (bug 193) |
| `fmg-attachments` | a tube with a lug alone, a pod's finned body inside a finned tube, negatively canted fins, a single fin, fins on a transition (bug 192) |
| `big-parts` | a fin set and a fin marking guide too large for a page (their tiles) |

### The files

`manifest.json`: the family, OpenRocket's commit, build version and whether its checkout was dirty, the constants
(`pointsPerMetre`, `PrintUnit.METERS.toPoints(1)`; the page-fit margin; `printedX` and `printedY`, the offset of the
"printed" drawings), the papers (each `PaperSize`'s portrait size in points), the fixes (`toolFixes`: each bug with
where OpenRocket makes it, what Java does, what QtRocket does and the rule) and the designs (name, kind, source file,
what a synthetic one holds, its file).

`<design>.json`, per design:

- **`parts`**: every template in the strategies' orders, then the fin marking guide: the nose cones
  (`TransitionStrategy` with nose cones), the transitions (`TransitionStrategy`), the centering rings
  (`CenteringRingStrategy`), the fin sets of every stage (`FinSetPrintStrategy`, no stage filter). Each has its
  kind, its component's name and stage number, its size (`getWidth()`, `getHeight()`), its fields (a nose cone's
  `xOffset` and `yOffset`, a transition's `theta` (a float), `circleCenterX`, `circleCenterY`, `tick3X` and `tick4X`, a
  ring's `mounts` (`findMotorMount()`'s tubes, their names) and `holes` ([centre x, centre y, radius], floats), a fin
  set's `minX` and `minY`), its drawing at offset (0, 0) (`items`: `paintComponent()`, what a tile shows) and its
  drawing printed at the manifest's offset (`printed`: `setPrintOffset()` and `JComponent.print()`, what a page-fit
  page shows). The guide has its size, its `paintComponent()` and its `print()` (at (0, 0): it has no offset).
- **`layouts`**: the template items printed on a paper, as `PrintController.print()` lays them out (the examples on
  Letter portrait, A4 portrait and Letter landscape: the 48 layouts; a synthetic design on Letter portrait). The items
  are those of the print dialog's tree with every template ticked and "Show by stage" on: the nose cone, transition
  and centering ring templates, the fin templates of every stage of `getStageList()` and the fin marking guide. A
  layout has the paper and orientation, the page's size, every part made (kind, component name, size, in the order
  the strategies make them; the guide's and the rule's name is empty), the sections in the PDF's order (each chosen
  item's pages, then the page-fit pages: `item` null) with each page's kind (`TILE`, `ONE_PAGE`, `PAGE_FIT`) and
  placements (the part's index, where it is drawn and a tile's crop [x, y, width, height]), and the page count:
  QtRocket's `TemplatePrintPlan` in JSON.
- **`toolFixes`**: per fix, the JSON pointers of the records it changes (`/parts/2`, `/layouts/0`), and every such
  record holds OpenRocket's own beside QtRocket's (`"java"`).

`rule.json`: the rule (`Rule`, orientation `BOTTOM`): its size, `paintComponent()` and `print()` at the printed
offset.

A drawing is a list of drawing calls, one line each, as `shared/RecordingGraphics` records them (a Graphics2D that
draws nothing and writes each call with the transform applied: PDF points, y down), in the print-templates scout's
notation at full precision (`tests/core/print/PrintItemTranscript.h` reads it):

```
draw w=1.0 cap=2 join=0 miter=10.0 color=0,0,0 wind=NON_ZERO : M 0.5669291700347401,283.46428317543337 L ... Z
fill w=1.0 cap=2 join=0 miter=10.0 color=220,220,220 wind=EVEN_ODD : M 18.0,258.5 L 234.0,258.5 ... Z
line w=1.0 cap=2 join=0 miter=10.0 color=0,0,0 wind=NON_ZERO : M 27.0,32.0 L 37.0,32.0
text "Front" at 155.0,932.0 align=RIGHT/HALF_LINE_BELOW rad=0.0 font=sanserif/0/12.0 color=0,0,0
```

Every number is `Double.toString()` of the double (a float's value widened). A text has its rotation in radians
(`StrictMath.atan2()` of the transform) and its alignments; the fin marking guide's "Front", which Java places by its
font's metrics (`drawString(text, x - stringWidth - 3, y + height / 2 - 3)`), is written at the anchor Java measured
from (x - 3, y - 3), `RIGHT/HALF_LINE_BELOW`, so the files hold no metric of the machine's fonts.

A centering ring's holes are written in the order of their centre x, centre y and radius (`Float.compare()`), and
their drawing calls (a fill, an outline and the cross's two lines each, after the disc's two) with them:
`PrintableCenteringRing` keeps its holes in a `HashSet` of identity-hashed `Dimension`s, whose order changes from run
to run. The C++ tests put QtRocket's holes in the same order.

### How the pages are made

`print-templates/TemplateLayoutDriver.java`, in OpenRocket's package `info.openrocket.swing.gui.print.visitor`,
makes each layout as `PrintController.print()` does, as a real PDF: what runs is OpenRocket's code (the iText
document and writer as `PrintController` sets them up, `AbstractPrintStrategy.render()` with its fit test,
`createImage()`, `ITextHelper.renderImageAcrossPages()` and the new page, `PageFitPrintStrategy`'s sort and placement,
the printables); what it writes again, line for line, is the glue whose methods are private (`PrintController`'s
loop, the strategies' `goDeep()` and `render()`, `CenteringRingStrategy.findMotorMount()` and `overlaps()`,
`FinMarkingGuideStrategy.render()`, `fitsOnOnePage()` and `printOnOnePage()`). Each part goes to OpenRocket's code in
a wrapper that notes where the page fit places it, and its image notes every crop `renderImageAcrossPages()` takes.
A page's number is iText's, and every page of the record is checked against the PDF's.

**Self-checks**, made for every design before anything is written: with every switch off, (1) the parts made by the
family's copies (below) equal those of OpenRocket's own classes, to the bit; (2) the driver's PDF of each layout
equals the PDF `PrintController.print()` writes itself, page for page (each page's content stream and its image
streams; the content of a page with a centering ring as a multiset of lines, as its holes may come in another order).

### QtRocket's fixes

QtRocket fixes OpenRocket bugs 192-198 (plan section 15.4, the user's decision U-M8-3) and 209; the files hold
QtRocket's output, made with OpenRocket's own code and the fixes (tool fixes, as the optimizer family applies bug 167).
`print-templates/fixes.py` holds each fix of a printable class as exact edits of a copy of OpenRocket's source
(`PrintableNoseCone`, `PrintableCenteringRing` and `FinMarkingGuide`, copied as `FixedPrintableNoseCone`,
`FixedPrintableCenteringRing` and `FixedFinMarkingGuide` into their own package; the text an edit replaces must occur
exactly once), behind a switch, `printgoldens.PrintFixes.on("<bug>")`; the fixes of bugs 194 and 198 are branches of
the driver behind the same switches. The edit is the rule. The generator prints each design with every switch off
(OpenRocket's output, the self-checks and the `"java"` records), with each switch alone (which fix changes which
record: `toolFixes`; a record that only the switches together would change is refused) and with every switch on (the
files):

- **192** (`FinMarkingGuide.java:116-154`): the guide puts each fin set, tube fin set, launch lug and rail button on
  the last body tube met in pre-order; QtRocket on its nearest ancestor body tube, the guides in the tubes' pre-order
  (none for one with no body tube above it). It changes the guides of 'Parallel booster staging', 'Pods--airframes
  and winglets', 'Pods--powered with recovery deployment' and `fmg-attachments`.
- **193** (`FinMarkingGuide.java:474-479`, `:137-156`): rows advance by the row's second guide and the size
  understates the drawing; QtRocket's rows are as tall as their tallest guide with its 20-point tab, 18 points apart,
  and the size is the drawing's (0 without a drawn guide). It changes every guide's height, and so the guide's
  tiles and the pages after them; a last row of tiles that starts below the last tab gets no pages.
- **194** (`FinMarkingGuideStrategy.java:66-82`, `:107-114`): a guide that draws nothing still gets a blank page;
  QtRocket gives it none (`edge-nosecones`, `edge-transitions`, `edge-rings`).
- **195** (`PrintableNoseCone.java:44-48`, `:74-80`): a nose cone whose shoulder is wider than the cone is drawn at
  the overhang plus 21 points from the page's edge; QtRocket from its own place, moved by the overhang alone.
- **196** (`PrintableNoseCone.java:39-50`): a flipped nose cone's fore shoulder is not counted and drawn above its
  place; QtRocket counts it (radius and length) and moves the drawing down by its length ('Pods--airframes and
  winglets' "Pod tail", `edge-nosecones`).
- **197** (`PrintableCenteringRing.java:50-56`): a single mount off the axis gets its hole at the ring's centre;
  QtRocket where the tube is, with its outer radius.
- **198** (`CenteringRingStrategy.java:89-102`): a ring finds a tube only when one of its ends lies within it;
  QtRocket's ring supports every tube it overlaps.
- **209** (`FinMarkingGuide.java:376-388`): a canted fin's cross is drawn half the root chord from the guide's left
  edge however long the chord, though the fore end's line is left out when it is not on the guide (`:367-371`): beside
  the guide, on the next one or past the page; QtRocket draws it only when its centre is on the guide. It changes the
  guides of 'Simulation extensions' and 'Simulation scripting', which lose the three crosses of their second guide
  (x 951 to 957 of a drawing 486 wide), and no layout.

## The comparison

The C++ suites load each design as the generator did (`loadPrintTemplatesDesign()`: without presets, settled) and
compare QtRocket's printables (`TransitionStrategy`, `CenteringRingStrategy`, `FinSetPrintStrategy`,
`FinMarkingGuide`, `Rule`) and `TemplatePrintPlan` with the files (decision O-M8-4). Exactly: the sizes and the
int fields (a nose cone's `xOffset`, a fin set's `minX` and `minY`), a transition's `theta`, `circleCenterX`,
`circleCenterY`, `tick3X` and `tick4X`, a ring's mounts, the kinds and the order of the drawing calls, their colours,
caps, joins, dashes and winding rules, the texts, the names and the page plans. Within 1e-9
(`kPrintTemplatesTolerance`): the drawing calls' coordinates, a ring's hole centres and radii, the strokes' widths and
miter limits, a nose cone's `yOffset` and a text's rotation. On Linux every number is the same to the bit.

## The family print-report

`print-report/PrintReportGoldens.java` prints the design report and the parts detail of every case with OpenRocket's
own code into a PDF in memory, reads the PDF back (`shared/PdfReadBack`) and writes what it holds: the family pins
what a report **looks like** (every text run, every border line, the figure's and the icons' boxes, page by page),
with QtRocket's fixes of seven OpenRocket bugs (below). The reports' models in QtRocket's core are compared with it.

### The cases

A case is a report of a design on a paper.

**The design report, 47 cases** (`design-report-<case>.json`):

- the 16 examples on Letter with the figure's rotation 0 (the case has the example's name:
  `example-a-simple-model-rocket`);
- 'A simple model rocket', 'Three stage low power rocket' and 'Parallel booster staging' also on A4 (`-a4`), on A3
  landscape (`-a3-landscape`), on Letter with the figure turned by pi/2 (`-letter-rotated`), on A5 (`-a5`) and on
  Letter, A4 and A5 landscape (`-letter-landscape`, `-a4-landscape`, `-a5-landscape`): 21 cases;
- 10 synthetic designs on Letter (`print-report/ReportSyntheticDesigns.java`, saved by `OpenRocketSaver` as plain XML
  with their simulations' data, `designs/<name>.ork`, and loaded again from that file):

| Design | What it holds |
|---|---|
| `report-no-data` | three configurations: one with flight data, one whose first simulation has none and whose second has, one without a simulation |
| `report-inactive-stage` | two stages, the booster inactive in the selected configuration |
| `report-many-configurations` | twelve configurations with flight data: their tables run over several pages, and OpenRocket leaves a heading alone at a page's foot |
| `report-no-motors` | a configuration without motors, selected ('Mass (Empty)'), beside one with a motor and flight data |
| `report-empty` | one empty stage: no figure, 'Stability: 0 cal / NaN %' |
| `report-slim` | 3 m long and 24 mm wide: a figure 6 points high |
| `report-wide` | fins of 1 m span on a rocket 0.3 m long: a figure taller than the page |
| `report-brackets` | configurations named 'Test [calm]', '[A8-3] windy' and '[A8-3] [calm]', and one with its default name |
| `report-parallel` | three parallel boosters around a sustainer, motors in both stages: the Total row |
| `report-many-motors` | a configuration with a motor in each of 60 tubes, whose table is higher than a page of any paper but A3, between two of one motor: the table is split below its heading |

A synthetic design's flight data is made by hand (nine rows of fixed values and the flight's events, saved with the
simulation); nothing is ever flown.

**The parts detail, 25 cases** (`parts-detail-<case>.json`): the 16 examples on Letter with every stage ticked;
`parts-every-kind` (a synthetic design: every kind of component the parts detail has a row for, three levels deep, in
a stage, a pod set and a booster, with names that wrap) on Letter and on A4, A5 and Letter, A4 and A5 landscape (the
design report's name endings); `example-three-stage-low-power-rocket-stage-2` ('Three stage
low power rocket' with only its second stage ticked, stage number 1); `example-parallel-booster-staging-stage-2`
('Parallel booster staging' with only its booster set ticked, stage number 1, and not the sustainer whose body tube
carries it: the booster set's line and its parts at the indents they have in the full report, and nothing of the
sustainer); and `parts-presets` ('Pods--powered with
recovery deployment' loaded **with** the component presets its parts refer to, so that its rows have their
'manufacturer, part number' line: the generator adds the presets of `data/components/database/estes_classic.orc` to
the bootstrap's empty preset database for that load alone, and QtRocket's tests load the case with
`DesignFileEnvironment::Presets::EXAMPLES`, the same six presets; the case has `"presets": "examples"`).

A case's name is unique among the cases of its kind (the examples are cases of both).

### How a case is written

As `PrintController.print()` writes it, line for line: an iText `Document` of the paper's size in the orientation
(`PaperOrientation.orient()`: a landscape page is the portrait one turned, rotation 90),
`setStrictImageSequence(true)`, the two viewer preferences; the design report through its six-argument constructor
(no out-of-date simulation is run, no window) and `writeToDocument()`, followed by `restoreUITheme()`; the parts
detail with its stages,
`writeToDocument(rocket)` and `close()`; then the new page, the page-fit strategy's (empty) `writeToDocument()` and
the closing calls. The design view's background flight is off (`setComputeFlightInBackground(false)`, set right after
the bootstrap: the report's constructor makes a `RocketPanel`, which would fly out-of-date simulations on threads
that never end), and the program ends with `System.exit()`. Every writing takes the design loaded anew and settled:
printing changes it.

`print-report/fixes.py` copies `DesignReport` and `PartsDetailVisitorStrategy` as `FixedDesignReport` and
`FixedPartsDetailVisitorStrategy` (in OpenRocket's packages) and edits the copies: the fixes, each behind its switch
(`printgoldens.PrintFixes.on("<switch>")`), and recording hooks (`print-report/ReportRecorder.java`), which change
nothing of what is written. The generator writes each case

1. with OpenRocket's own classes and with the copies under no switch: the two read-backs must be the same, line for
   line (**the self-check**, made for every case; a difference fails the run);
2. with the copies under no switch, recording: OpenRocket's pages (`javaPages`);
3. with the copies under every switch, recording: QtRocket's pages (`pages`), the figure's numbers and the raw
   values;
4. with the copies under each switch alone and under every switch but one: which fix changes the case (`fixes`). A
   fix is named when its switch alone changes OpenRocket's pages; the run fails when a switch changes a case of the
   other report, when a case is changed only by switches together, or when a switch that changes nothing alone
   changes QtRocket's pages of a synthetic design, which is made to show it. An example is as it is: such a switch is
   named apart (`fixesWithOthers`).

In a recording pass the design report's figure is drawn on `shared/RecordingGraphics` instead of iText's
`PdfGraphics2D` (the one place where the copy asks the recorder for its Graphics2D): the page then holds the tables'
border lines alone, where OpenRocket's own PDF holds the figure's strokes among them, and the figure's drawing calls
are kept. The recording pass is checked against OpenRocket's own PDF: the same pages, the same texts in the same
order, and no line that PDF lacks.

**Near ties are refused**, so that no golden pins what another platform's last bits could decide the other way: the
recorder fails the run when the figure's two scales are within 1e-6 of each other, when a value that an `(int)` cast
cuts is within 1e-6 of a whole number (and not 0), when the figure's bottom is within 1e-6 of the first data line or,
below it, of a whole number, and when a heading with its table fits the rest of a page by less than 0.05 points or
misses it by less.

### The files

`manifest.json`: the family, OpenRocket's commit, build version and whether its checkout was dirty, iText's release
(5.5.13.3), the constants (`pointsPerMetre`, `iconScale`: an icon is drawn at 0.6 of its pixels), the papers (each
`PaperSize`'s portrait size in points), the fixes (`toolFixes`: each switch with its bug's number (`bug`), the kind of
case it changes, where OpenRocket makes the defect, what Java does, what QtRocket does, the rule and the names of the
cases it changes), what is kept as OpenRocket has it (`kept`: the design report's case that shows it and the text),
the synthetic designs (`designs`: name, file, what it holds) and the cases (name, kind, design, paper, orientation,
the figure's `rotation` or the ticked `stages`, `presets` for the one case, file, page count). No Java version and no
date: `--check` is exact.

`<kind>-<case>.json`:

- **`case`**, **`kind`** (`design-report` or `parts-detail`), **`design`** (the file, relative to the repository),
  **`paper`**, **`orientation`**, **`pageSize`** (width, height, and iText's rotation: 90 for a landscape page),
  **`rotation`** (a design report's figure rotation in radians) or **`stages`** (a parts detail's ticked stage
  numbers), **`presets`** (`parts-presets` alone).
- **`fixes`**: the switches that change the case, in the manifest's order.
- **`fixesWithOthers`**: the switches that change the case only where another one does, too; left out when there is
  none. One case has it: on A5 'Parallel booster staging' has a heading left alone only once the figure keeps its band.
- **`pages`**: QtRocket's pages (every switch on), each with
  - `texts`: `text`, `x` and `y` (where the baseline starts), `width`, `size`, `bold`, `color` ([r, g, b]). A text is
    one run per chunk and line, as iText wrote it: a line of several chunks ('Stages: ' and '1') is several runs, a
    wrapped name one run per line, and a run keeps its blanks. iText draws the bold style of the reports' font, which
    has no bold face, by stroking the glyphs with a line of a thirtieth of the size: such a run is `bold`;
  - `lines`: `x1`, `y1`, `x2`, `y2`, `width`: the cells' border lines, all black. Two cells that share a side each
    draw it: a line may be there twice;
  - `boxes`: `kind`, `x`, `y`, `width`, `height`. `figure`: the design report's figure, the rocket's bounds
    (`PrintFigure.getDimensions()`, the subject without the figure's margins) under the transform from metres to the
    page; none for a design without components. `icon`: a component's icon of the parts detail, with its
    `component` (the Java class's simple name: `NoseCone`) and its size in pixels (`pixelWidth`, `pixelHeight`).

  Everything is in the frame of QtRocket's `PrintItem`s: points, the origin at the top left corner of the page as it
  is shown, y down.
- **`javaPages`**: OpenRocket's own pages, only when `fixes` is not empty.
- **`figure`** (a design report): the numbers of the figure with the fixes: `pageImageableWidth` and
  `pageImageableHeight` (PW and PH), `scale` (pixels per metre) and `heightLimited` (whether the figure's height set
  it), `figureWidth` and `figureHeight` in metres, `figHeightPts`, `diagramHeight`, `translation` ([20, 72], before
  the scale of 0.4), `originPixels` (the figure's origin), `subjectBounds` ([x, y, width, height] in metres),
  `graphicsOffsetY` (where the Graphics2D's origin is below the page's top: the page's height minus 2 x PH),
  `transform` (from metres to the page: `AffineTransform`'s m00, m10, m01, m11, m02, m12), `cg` and `cp` (the carets'
  positions in metres; "NaN" for the empty design), `figureBottom` and `firstLine` (the fix's B and L0, below) and,
  for a case on Letter portrait with rotation 0, `drawing`: the figure's drawing calls in the page's frame, in
  `shared/RecordingGraphics`' notation (the family print-templates', above; the strokes' widths are in metres, as the
  figure sets them under its scale). The drawing is for the figure's painter (Milestone 8 run 3); no test of the
  core compares it.
- **`values`** (a design report): the raw doubles behind the printed numbers, in SI units: `stageCount`,
  `configurationStageCount`, `hasMotors`, `mass`, `cg`, `cp`, `stability` and it in the two stability units
  (`stabilityPrimary`, `stabilitySecondary`), and per configuration (`configurations`, in the rocket's order: `id`,
  `heading`) its `flight` (`maxAltitude`, `flightTime`, `timeToApogee`, `optimumDelay`, `launchRodVelocity`,
  `maxVelocity`, `deploymentVelocity`, `groundHitVelocity`; null without flight data), each motor row (`motors`:
  `stage`, `stageMass`, `designation`, `count`, `averageThrust`, `burnTime`, `maxThrust`, `totalImpulse`,
  `thrustToWeight`, `propellantMass`, `diameter`, `length`) and the Total row (`total`: `stage`, `motorCount`,
  `totalImpulse`, `thrustToWeight`, `propellantMass`; null unless the configuration has more than one motor). A value
  JSON has no number for is the string "NaN", "Infinity" or "-Infinity".

A text, a line or a box is one line of the file (`print-report/ReportJson.java`: `shared/PrintJson`'s values, an
object or array of at most 200 characters on one line), so that a change of the goldens is read line by line.

### QtRocket's fixes

Seven OpenRocket bugs of the reports are fixed in QtRocket (the user's decision of Milestone 8 run 2; 230, 232, 233,
234, 237, 238 and 254). The files hold QtRocket's output, made with OpenRocket's own code and the fixes (tool fixes);
a case a fix changes also holds OpenRocket's own pages. `print-report/fixes.py` holds each fix as exact edits of the
copies; the manifest's `rule` states it exactly, and the edit is the rule.

- `design-report-dropped-configuration` (`DesignReport.java:297-316`, `:532-591`):
  OpenRocket bug 230: The design report drops a configuration that has no simulation data.
  (iText drops the parent table's row, which lacks the flight table's cell: neither the heading nor the motors are
  printed. QtRocket prints the heading always and an empty cell in place of the flight table's.) It changes
  `report-no-data` and `report-no-motors`.
- `design-report-first-simulation-with-data` (`DesignReport.java:602-612`):
  OpenRocket bug 237: The first simulation of a configuration is taken even when it has no data.
  (QtRocket takes the configuration's first simulation that has data.) It changes `report-no-data`.
- `design-report-all-stages` (`DesignReport.java:209`, `:231-243`):
  OpenRocket bug 233: The design report's mass, stability, CG and CP are of the stages active in the design view.
  (The figure shows every stage, the numbers and the carets are of the stages that were active. QtRocket computes
  them with every stage of the selected configuration active.) It changes `report-inactive-stage`.
- `design-report-figure-band` (`DesignReport.java:243-251`, `:344-346`):
  OpenRocket bug 234: A slim rocket's data lines are printed over the figure; a wide rocket pushes the text off the
  page.
  (QtRocket's scale is min(PW x 2.2 / figureWidth, PH / (0.4 x figureHeight)), with figHeightPts = PH when the
  second is the smaller; and with B, the figure's bottom below the Graphics2D's origin, and L0 = 70 + figHeightPts +
  16, the first line is at L0 unless L0 < B, and then at ceil(B) + 9.) It changes 16 cases: six examples on Letter,
  three on A4 and two on A5, 'Parallel booster staging' turned, `report-empty`, `report-slim`, `report-wide` and
  `report-many-motors`.
- `design-report-strip-brackets` (`DesignReport.java:765-789`):
  OpenRocket bug 238: stripBrackets removes every bracket of a configuration's name.
  (QtRocket removes the one '[' and the one ']' around the whole name, those that belong together, and nothing else:
  '[A8-3]' is printed as 'A8-3', and '[A8-3] [calm]' as it is.) It changes `report-brackets`.
- `parts-detail-stage-selection` (`PartsDetailVisitorStrategy.java:89`, `:117-122`):
  OpenRocket bug 232: The parts detail ignores the stage selection.
  (QtRocket prints neither the line nor the parts and pod sets of a stage that is not ticked. A stage below it goes by
  its own tick: a ticked booster set on a sustainer that is not is printed, where the tree has it and indented as in
  the full report.) It changes `example-three-stage-low-power-rocket-stage-2` and
  `example-parallel-booster-staging-stage-2`.
- `design-report-heading-with-table` (`DesignReport.java:552`, `:313`):
  OpenRocket bug 254: A configuration's heading is left alone at a page's foot.
  (QtRocket starts a new page before a heading whose table does not fit below it on a page that is not empty, and
  splits a table that does not fit below its heading on an empty page either there, `PdfPTable.setSplitLate(false)`,
  where OpenRocket moves it on whole: `ReportFlow::add(heading, table)`.) It changes 25 cases: eight examples on
  Letter, 15 of the three examples' other papers and rotations, `report-many-configurations` and
  `report-many-motors`.

**Kept as OpenRocket has them**, each with a case that shows it (the manifest's `kept`): the Total row's
thrust-to-weight is the last stage's alone, also for parallel stages that burn together (`report-parallel`);
'Mass (with motors): ' or 'Mass (with motor): ' is chosen by the configuration's stage count, not by its motor count
(`example-clustered-motors`: one stage, four motors, 'Mass (with motor): '); the empty design's stability is printed
as it is computed, '0 cal / NaN %' (`report-empty`).

### The comparison

`tests/core/print/PrintReportGoldens.h` reads the family: `printReportManifest()`, `printReportCases(kind)`,
`loadPrintReportCase()` (each file parsed once per process), `loadPrintReportDesign()` (the design as the generator
loaded it, settled) and `printReportPageDifferences(page, items)`: what a page of the family and the `PrintItem`s of
a page differ in, matched by content and position, never by order. A text is a report's text of the same string,
size, style and colour whose baseline starts within 0.05 points (`kPrintReportPositionTolerance`) and whose width is
within 0.001 points (`kPrintReportWidthTolerance`); a line a black stroke of one segment of the same width, its ends
within 0.05 points in either direction; a box a FIGURE, CHART or ICON of its kind (an icon of its component) within
0.05 points on every side; an item that is none of them, or one too many, is a difference. The raw values compare
within 1e-9, relative (`kPrintReportValueRelative`).

`PrintReportGolden` checks the family as it is committed: its cases and files, the seven fixes with their bugs'
numbers and cases, that a case names a fix exactly when OpenRocket's pages differ from QtRocket's, that every design
loads and settles, that every text is as wide as QtRocket's `ReportTextMeasurer` makes it (so no golden holds a
character DejaVu Serif lacks), a design report's title, six data lines and figure record, a parts detail's title, and
what is kept.

## The family monte-carlo-report

`monte-carlo-report/MonteCarloReportGoldens.java` prints the Monte Carlo report of every case with OpenRocket's own
code (`MonteCarloReport`, its real charts) into a PDF in memory, reads the PDF back (`shared/PdfReadBack`) and writes
what it holds: every text run, every border line and the place of every chart, page by page, with QtRocket's fixes of
six OpenRocket bugs (below). `MonteCarloReportModel` in QtRocket's core is compared with it. Beside the pages it
writes what every chart shows, read off the JFreeChart objects that OpenRocket's `MonteCarloReportCharts` makes
(`MonteCarloReportChartRecords.java`, "The charts' records" below): `MonteCarloReportCharts` in QtRocket's core is
compared with those. No golden holds a drawn chart: its pixels depend on the machine's fonts.

### The cases

A case is a report of some analyses (the report's entries, each a simulation's name, its configuration's name and a
`MonteCarloResult`) and of the simulations left out, on a paper in an orientation. 19 cases:

- **`junit-a4`** (kind `junit`, A4): the scenario of OpenRocket's `MonteCarloReportTest`:
  `TestRockets.makeEstesAlphaIII()`, the simulation 'Report simulation' of `TEST_FCID_0`, 2 runs of the seed 1234
  with the wind direction uniform within 5 degrees. It is flown here at the stable options (0.01 s, no turbulence,
  one thread; the test flies at the default options, whose flights are not reproducible).
- **`junit-a4-landscape`, `junit-a5` and `junit-a6`** (kind `junit`): the same analysis on pages OpenRocket's charts
  run off: a landscape page of A4, a page of A5 and one of A6, both upright. OpenRocket's print settings do not offer
  A6 (`PaperSize` ends at A5); it is here as the smallest page of the family, on which the tables' words are broken
  as well.
- **the four cases of `tools/openrocket-analysis`' family `monte-carlo`** (kind `monte-carlo`, Letter), under their
  names there: `simple-default-spreads`, `simple-mixed-distributions`, `two-stage-high-power` and
  `dual-parachute-deployment`. Each is flown again as `MonteCarloGoldens.run()` flies it (the bridge, below), and the
  run fails unless the result, written in that family's schema, is the committed
  `tests/data/goldens/analysis/monte-carlo/<case>.json` byte for byte: the report is of the very result QtRocket's
  Monte Carlo goldens hold.
- **eleven results made by hand** (kind `hand-made`, A4; `MonteCarloReportHandMade.java`: nothing is flown, the
  numbers are made up, a body 'Sustainer' and a body 'Booster'):

| Case | What it holds |
|---|---|
| `edge-no-results` | no entry and no omitted simulation: the title and the paragraph that says so |
| `edge-omitted` | no entry and two omitted simulations: their heading and paragraph come before the paragraph that says there are no results |
| `edge-two-entries` | two entries and an omitted simulation: the second entry starts a page; a runtime of 1.5 s, a negative seed, a configuration with a name of its own, two landing bodies and two flight branches |
| `edge-all-failed` | every trajectory failed, the nominal one too: no landing body and no flight branch (the outcomes table without a body row), and no landing or metrics section |
| `edge-one-landing` | one landing point of two runs: statistics of one point (the radii and the ellipses are 0), every metric with one value |
| `edge-empty-branch` | a landing body without a landing point (its page says so, without a table or a chart) and a flight branch without a value of any metric (the metrics table without a body row) |
| `edge-no-nominal` | the nominal trajectory failed: the nominal range, the nominal bearing and every metric's nominal value are '-' |
| `edge-every-spread` | the 13 parameters uncertain, in the three distributions: every way a spread is printed |
| `edge-no-uncertainties` | no uncertainty: the uncertainties table's one cell that says so; every run is the nominal trajectory |
| `edge-constant-metric` | the same apogee in every run and in the nominal trajectory: the box plot's value axis is 1e-8 wide (kept); the flight time beside it varies |
| `edge-nominal-outside` | a nominal apogee above every run's and a nominal flight time below, a nominal landing velocity within the runs'; one flight time is an outlier |

A hand-made case's simulation is of `TestRockets.makeEstesAlphaIII()` (the report reads its name and its
configuration's name alone). A flown result is handed on with an elapsed time of 0 (the runner's is the wall
clock's), so the eight flown cases print an analysis runtime of '0 s'; the hand-made ones have runtimes of their own.

### The bridge

OpenRocket's Monte Carlo goldens are made by `tools/openrocket-analysis` (`shared/` and `monte-carlo/`), whose
sources `generate.sh` compiles into this family's program, read only: `MonteCarloReportBridge.java` (in their
package `analysis`) sets OpenRocket up as `AnalysisEnvironment.bootstrap()` does, then binds `SwingPreferences` as the
application's preferences over the same preset and motor databases (the report is Swing's); it flies a case with
`MonteCarloGoldens`' own set-up, refusals (bug 158, the last-bit decisions of rules E and T) and JSON, and checks it
against the committed golden. `junit-a4` is flown **without** the refusal of last-bit decisions: the JUnit scenario's
rocket deploys its parachute 0.46 s before its apogee (rule E), and the scenario is the test's, not ours to change.
Nothing replays its trajectories in QtRocket: the file holds OpenRocket's result, and QtRocket's own flight of the
scenario is `MonteCarloReportModelThreading`'s, structure only. `MonteCarloReportSamples.java` (in OpenRocket's
package `montecarlo`) makes the hand-made cases' samples, whose constructor is package-private.

A change of `tools/openrocket-analysis`' `shared/` or `monte-carlo/` sources is followed by
`tools/openrocket-print/generate.sh --check monte-carlo-report`.

### How a case is written

As `PrintController.print()` writes it, line for line (the family print-report's, above), for the one printable:
`new MonteCarloReport(document, writer, data).writeToDocument()`.

`monte-carlo-report/fixes.py` copies `MonteCarloReport` as `FixedMonteCarloReport` and `MonteCarloReportCharts` as
`FixedMonteCarloReportCharts` (in OpenRocket's package) and edits the copies: the fixes, each behind its switch
(`printgoldens.PrintFixes.on("<switch>")`), and recording hooks (`MonteCarloReportRecorder.java`: which entry is
written, which chart each image is, and every number the report formats), which change nothing of what is written. The
generator writes each case

1. with OpenRocket's own classes and with the copies under no switch, both with the real charts: the two read-backs
   must be the same, line for line, and so must the charts' records (**the self-check**, made for every case; a
   difference fails the run). The copies' recording gives OpenRocket's pages (`javaPages`) and charts (`javaCharts`);
2. with the copies under every switch: QtRocket's pages (`pages`) and charts (`charts`). From here on the copy draws a
   blank image of a chart's size in place of each chart (the charts are slow, and only their boxes are written); the
   report must have the same charts as OpenRocket's;
3. with the copies under each switch alone, and where needed under every switch but one: which fix changes the case
   (`fixes`). A fix is named when its switch alone changes OpenRocket's pages or charts; the run fails when a case is
   changed only by switches together, when `mc-report-locale` changes a case (the generator runs in en_US, whose
   numbers have Locale.ROOT's symbols: no case can show that fix) and when another fix changes none.

An image of the PDF becomes a chart's box, or the two boxes of a metric's pair: OpenRocket draws a histogram and a
box plot of 1400 x 820 pixels into one image of 1400 x 1664 (24 pixels between them), which iText fits into 520 x 680
points. The file holds the two charts' boxes at the fitted scale (520 x 304.571 each, the second 313.486 below the
first; smaller on a small page with the fix `mc-report-chart-size`), each checked against the image's place as it is
read back.

**Near ties are refused**: the recorder fails the run when a number the report formats is within 1e-9 (relative) of
the middle between two neighbours of the pattern `0.###`, so that no golden pins a digit another platform's last bits
could round the other way (QtRocket's `DispersionStatistics` and `MetricStatistics` equal OpenRocket's within 1e-12).

### The charts' records

`MonteCarloReportChartRecords.java` makes each chart of a case with the package-private methods the report makes it
with (`landingChart()`, `histogramChart()` and `boxPlotChart()`, of OpenRocket's class or of the copy) and reads off
the JFreeChart object what it shows, at full precision. It never draws one. What a chart is drawn with (fonts,
colours, strokes, shapes) is the same in every chart of the family and is recorded once, in the manifest's
`chartStyle`; a chart drawn with anything else fails the run. OpenRocket prints under its light theme
(`PrintController`), and the charts' classes read their colours when they are loaded, so the generator applies the
light theme (`UITheme.Themes.LIGHT.applyTheme()`, headless) before it makes the first chart.

An axis' range is the one the chart is painted with. OpenRocket sets none: they are JFreeChart's automatic ranges,
which depend on the data alone, not on a font or the plot's size. QtRocket's are those of the two fixes below; the
landing chart's are its home ranges, before the plot's shape widens one of them (`mc-report-landing-scale`).

### The files

`manifest.json`: the family, OpenRocket's commit, build version and whether its checkout was dirty, iText's release,
the constants (`chartPixelWidth` 1400, `chartPixelHeight` 820, `chartPairGapPixels` 24, `chartMaximumWidth` 520,
`chartMaximumHeight` 430, `pairMaximumHeight` 680, `margin` 36 and `imageDrop` 9, which the fix
`mc-report-chart-size` takes off the page, `nearTie`), how the charts are drawn (`chartStyle`, sizes in the pixels of
the 1400 x 820 raster: the five `fonts`, the 12 `colors` as red, green, blue and alpha, the `frame` (padding, axis
offsets, grid, axis line, tick mark and outline strokes, the legend's place), the `landing` chart's seven series (a
filled shape and its size, or a line and its dashes), the `histogram`'s and the `boxPlot`'s own values and the
`markers`), the papers, the fixes (`toolFixes`: each switch with its bug's number (`bug`), where OpenRocket makes the
defect, what Java does, what QtRocket does, the rule and the names of the cases it changes; none for
`mc-report-locale`), what is kept as OpenRocket has it (`kept`) and the cases (name, kind, what it is there for,
paper, orientation, the counts of its entries and omitted simulations, file, page count, chart count). No Java version
and no date: `--check` is exact.

`<case>.json`:

- **`case`**, **`kind`** (`junit`, `monte-carlo` or `hand-made`), **`about`**, **`paper`**, **`orientation`**,
  **`pageSize`** (width, height, iText's rotation).
- **`fixes`**: the switches that change the case, in the manifest's order.
- **`omitted`**: the names of the simulations left out.
- **`entries`**: per entry `simulation` and `configuration` (the two names the report prints), `elapsedMillis` and
  `result`: the analysis' result in the schema of `tools/openrocket-analysis`' family `monte-carlo` (its README: the
  settings, the nominal trajectory, every run with its sample, landing points, body failures and branch results,
  the statistics and the CSV), from which QtRocket's tests make the `MonteCarloResult` the model is given.
- **`charts`**: the report's charts in the order it adds them, each `kind` (`LANDING`, `HISTOGRAM` or `BOX_PLOT`),
  `entry` (the entry's index) and `body` (a landing chart's body id) or `branch` and `metric` (a metric chart's
  branch id and the metric's name). A metric's histogram comes right before its box plot. Then what the chart shows:
  `title`, `subtitles`, `orientation`, `renderer` (its class), `domainAxis` and `rangeAxis` (`label`, and `lower` and
  `upper` of a value axis; the box plot's domain axis is its category axis, and as the chart is `HORIZONTAL` its
  range axis is the horizontal one), `legend` (the entries in order) and
  - of a landing chart `series`: each `name` and `points` ([east, north] in the display unit, in the order they are
    drawn: JFreeChart sorts the first four series by their east coordinate);
  - of a histogram `series` (the metric's name), `bins` ([start, end, count]) and `markers`;
  - of a box plot `row` (the metric's name), `column` (the branch's), `box` (`mean`, `median`, `q1`, `q3`,
    `minimumRegular` and `maximumRegular`, the whiskers' ends, and the `outliers`) and `markers`.

  A marker is an `INTERVAL` (`start`, `end`: the 5 % and 95 % quantiles) or a `VALUE` (`name`, its entry of the
  legend, and `value`), with its stroke and colour. No marker has a label, and `Nominal` is there only for a finite
  nominal value.
- **`pages`**: QtRocket's pages (every switch on), in the family print-report's form: `texts`, `lines` and `boxes`,
  a box of the `kind` `chart` with `x`, `y`, `width`, `height` and `chart`, its index in `charts`.
- **`javaCharts`**: the charts OpenRocket makes otherwise, only when there are any: each its index (`chart`) and
  OpenRocket's own `domainAxis` and `rangeAxis`. The generator refuses a fix that changes more of a chart than its
  axes.
- **`javaPages`**: OpenRocket's own pages, only when they differ from `pages`.

### QtRocket's fixes

Six OpenRocket bugs of the Monte Carlo report are fixed in QtRocket (the user's decision of Milestone 8 run 2; 240 to
243, and 159 and 208 again). `monte-carlo-report/fixes.py` holds each fix as exact edits of the copies; the manifest's
`rule` states it exactly.

- `mc-report-empty-table` (`MonteCarloReport.java:123-140`, `:203-236`):
  OpenRocket bug 242: A table without a body row is not printed.
  (The outcomes table of a result without a landing body and a flight branch, and the metrics table of a branch
  without a value of any metric, hold their header row alone, and iText prints nothing of such a table: a subheading
  or a heading stands over nothing. QtRocket gives the table one row: a cell over the metrics table's 8 columns with
  'No flight metric available' (`LandingDispersionResultsDlg.metrics.noMetric`), a cell over the outcomes table's 4
  columns with QtRocket's own text 'No landing body or flight branch was observed.'.) It changes `edge-all-failed`
  and `edge-empty-branch`.
- `mc-report-locale` (`MonteCarloReport.java:49`):
  OpenRocket bug 208 again: The report's numbers follow the JVM's locale.
  (`new DecimalFormat("0.###")` takes the decimal separator of the JVM's default locale: '1,5 s' under a German one.
  QtRocket's numbers have a point in every locale.) It changes no case: the generator's locale has a point too, and
  the manifest's entry names none. `MonteCarloReportModelTests` pins QtRocket's rule under a locale with a decimal
  comma.
- `mc-report-degrees` (`MonteCarloReport.java:302-304`):
  OpenRocket bug 243: Degrees are printed two ways in one report.
  (`format()` puts a blank before every unit's name, so an angle's spread is '5', a blank and the degree sign, while
  the bearings of the same report have the sign right after the number. QtRocket puts the blank only where the unit
  has one, `Unit.hasSpace()`.) It changes the twelve cases with an uncertain angle: the four of the JUnit scenario,
  the four Monte Carlo goldens' cases, `edge-two-entries`, `edge-one-landing`, `edge-every-spread` and
  `edge-constant-metric`.
- `mc-report-landing-scale` (`MonteCarloReportCharts.java:118-162`):
  OpenRocket bug 240: The report's landing chart is not drawn to scale.
  (The chart sets no range, so each axis is ranged for itself and fills the plot: a metre east and a metre north have
  different lengths. QtRocket fits the chart as the results dialog fits its own, `fitAxisRanges()`: the records hold
  its home ranges, and the chart is painted with an aspect ratio of 1, which widens one of them for the plot's
  shape.) It changes every case with a landing chart.
- `mc-report-nominal-range` (`MonteCarloReportCharts.java:240-286`):
  OpenRocket bug 159 again: The Nominal line is off the report's histogram and box plot.
  (JFreeChart leaves the markers out of an automatic range: a nominal value outside the runs' values is in the legend
  and not on the chart. QtRocket's value axes hold it.) It changes `edge-nominal-outside`, `edge-one-landing` and
  the four cases of the JUnit scenario.
- `mc-report-chart-size` (`MonteCarloReport.java:238-263`):
  OpenRocket bug 241: The report's charts have a fixed size and run off small or landscape pages.
  (An image is fitted into 520 x 430 or 520 x 680 points whatever the page. QtRocket fits it into the page between
  its margins too.) It changes `junit-a4-landscape`, `junit-a5` and `junit-a6`; on A4 and Letter upright and on every
  larger page nothing changes.

**Kept as OpenRocket has it** (the manifest's `kept`, each with the case that shows it, which the generator checks):

- a metric's label is its name and its unit's name in parentheses, also for a metric without a unit: the Mach
  number's unit has a zero width space as its name, which iText does not print, and the label is 'Maximum Mach number
  ()' (`junit-a4`);
- the box plot of a metric that has one value in every run has a value axis 1e-8 wide, JFreeChart's smallest automatic
  range, where the histogram above it pads the value by 1 % (`edge-constant-metric`).

### The comparison

`tests/core/print/MonteCarloReportGoldens.h` reads the family: `monteCarloReportManifest()`,
`monteCarloReportCases()`, `loadMonteCarloReportCase()` (each file parsed once per process: the pages as the family
print-report's `PrintReportPage`s, the charts, and the `MonteCarloReportData` made from the embedded results) and
`monteCarloReportChartDifferences()` (each chart box's index against the reference of the CHART item at its place).
The pages are compared with `printReportPageDifferences()`, at the family print-report's tolerances. The charts'
records are `MonteCarloReportChartRecord`s; a value of a dataset or an axis is compared within 1e-12, relative
(`kMonteCarloReportChartRelative`), with a floor of 1e-12 times the largest magnitude of its series, a count exactly.

`MonteCarloReportGolden` checks the family as it is committed: its cases and files, the six fixes with their bugs'
numbers and cases, that a case names a fix exactly when it holds something of OpenRocket's own, that every text is as
wide as QtRocket's `ReportTextMeasurer` makes it, the charts' sizes and order, and what is kept.
`MonteCarloReportGoldenPages` lays every case out with `MonteCarloReportModel`: the same page count, no difference on
any page, the same charts. `MonteCarloReportChartsGoldenCase` makes every case's charts with `MonteCarloReportCharts`
and compares each with its record; `MonteCarloReportChartsGolden` compares the drawing constants with `chartStyle` and
checks what the two fixes of the charts' ranges change.

## Running it

```
tools/openrocket-print/generate.sh [--check] [family...]
```

writes the files (or with `--check` only compares them: the exit status is 1 when a file differs, is missing or is
stale). `generate.sh` says which environment variables it reads: `OPENROCKET_DIR`, `JAVA`, `JAVAC` (Java 17: the
files hold Java 17's `Double.toString()`), `OPENROCKET_CLASSPATH` (when it is not set, the script builds the class
path with OpenRocket's Gradle wrapper, as tools/openrocket-analysis does), `ALLOW_DIRTY`, `ALLOW_OTHER_COMMIT` and
`PRINT_WORK`. It needs Linux and python3; the family print-templates takes about fifteen seconds, print-report about
three minutes, monte-carlo-report about two.

The files are OpenRocket's output (GPL), as the other goldens are.

## The probes

`probes/` holds the Java probes whose output the print tests pin by hand (as `tools/openrocket-probes` holds the
other milestones'), each a directory with `probe/*.java` (package `probe`, one main class per `*Probe.java`) and
`expected.txt`, the transcript the tests were pinned from. `probes/run.sh <probe>...` compiles a probe with
`probes/shared/RecordingGraphics.java` (the print-templates scout's recorder, in the 4-decimal notation
`tests/core/print/PrintItemTranscript.h` reads; `-Dprobe.full` prints `Double.toString()` instead) against
OpenRocket's classes, runs it headless with the environment of `generate.sh` (`OPENROCKET_DIR`, `JAVA`, `JAVAC`,
`OPENROCKET_CLASSPATH`, and `PROBES_WORK` for the work files) and compares what it prints with `expected.txt`: "same",
or the difference and exit status 1. A probe that is no longer the same is reviewed with the tests that pin it, and
its new transcript copied over `expected.txt`.

A probe whose directory holds the (empty) file `needs-fixes` is compiled with the family print-templates' copies of
OpenRocket's printables (`print-templates/fixes.py`) and `shared/PrintFixes.java`, one that holds `needs-readback`
with `shared/PdfReadBack.java`.

| Probe | What it prints | Pinned by |
|---|---|---|
| `print-foundation` | `PrintUnit`'s conversions, `PaperSize` (sizes, names, `getSizeFromString()`, `getDefaultForCountry()`, the comment regex and the papersize files through `PAPERCONF`, each read by a JVM of its own), `PaperOrientation`, `Arc2D.setArcByCenter()` with its start and end points, `Rectangle2D.getBounds()` and `Path2D.getBounds()`, `BasicStroke`'s defaults and argument checks | `tests/core/print/PrintUnitTests.cpp`, `PaperSizeTests.cpp`, `PaperOrientationTests.cpp`, `PrintStrokeTests.cpp`; `tests/core/figure/FigureArcTests.cpp`, `IntRectangleTests.cpp` |
| `affine-transform` | `AffineTransform`'s `translate()` and `rotate()` as `Graphics2D` applies them to the templates | `tests/core/figure/AffineTransform2DTests.cpp` |
| `part-templates` | the rule at the top and the bottom, the templates of six examples before and after they are settled, the transitions of `v1.6-boosted-dart.ork`, `v1.8-logo-rocket.ork`, `v1.6-apocd.ork` and the test rockets Falcon 9 Heavy and Beta, and two synthetic nose cones at a print offset (bugs 195 and 196); a ring's holes in the order of their calls' text | `tests/core/print/RuleTests.cpp`, `PrintableNoseConeTests.cpp`, `PrintableTransitionTests.cpp`, `print_templates_examples_tests.cpp` |
| `fin-marking-guide` | OpenRocket's fin marking guide (`JAVA`) and the family's `FixedFinMarkingGuide` with the switches 192, 193 and 209 on (`FIXED`; the file `needs-fixes` makes `run.sh` build the copies with `print-templates/fixes.py`) of the 16 examples and the synthetic designs `edge-fins`, `fmg-three-tubes` and `fmg-attachments` | `tests/core/print/FinMarkingGuidePins.h`, which `fin-marking-guide/gen_pins.py` writes from `expected.txt` (`--check` compares; `run.sh` runs it after the probe) |
| `report-layout` | what iText 5.5.13.3 makes of the reports' font and layout (the file `needs-readback`): DejaVu Serif's glyph widths (every code point of the Basic Multilingual Plane that has a glyph, four beyond it), the widths of some texts, the ascent and the descent, `PrintUtilities`' four fonts and iText's default leadings; then 116 documents, each written to a PDF in memory with OpenRocket's own `ITextHelper`, `PrintUtilities` and the reports' helper methods and read back by `PdfReadBack`: paragraphs with their leadings and spacings at the top, the foot and over the end of a page, cells in text mode and in composite mode, borders, column spans, nested tables, line breaking in a cell and on the page (hyphens, dates, zero width spaces, blanks at a line's end, line feeds, runs of several styles), cells aligned to the middle of their row, tables over pages with their header rows, rows and nested rows higher than the rest of a page or than a page, a row of which exactly one line would fit, a spacing higher than a page, words of many lines, the design report's configurations until a heading is left alone at a page's foot, images, new pages and a new page last in a document, a text the font lacks characters for, a phrase before a table and the parts detail's rows, and the parts detail's document level at its edges (a phrase on a line that stays open, behind a tab, at a page's foot: the line, the leading below it or the grid's first row moved to the next page, a line left open at a new page, a phrase that wraps there, lines of several leadings, a phrase without text, a line feed, a paragraph or a picture that ends the open line, and a grid without rows between a phrase and a grid) | `tests/core/print/ReportLayoutProbeTranscript.h` (the transcript's reader, in `QtRocket_test_support`), `ReportFontMetricsTests.cpp`, `ReportTextMeasurerTests.cpp`, `ReportParagraphTests.cpp`, `ReportTableTests.cpp` and `ReportFlowTests.cpp`, which build every document again (`ReportFlow.EveryCaseOfTheTranscriptIsBuiltByATest` fails for one that no test names); of `phrase-unprinted-grid` and `phrase-then-image` (iText draws a grid over the open line when a grid without rows stands between them, and a picture over the line itself, which no report does) `ReportFlowTests.cpp` pins what QtRocket makes instead |
| `number-axis-ticks` | JFreeChart 1.5.6's automatic ticks (`NumberAxis`, `NumberTickUnitSource`) as the Monte Carlo report's charts have them, measured in the repository's `DejaVuSans.ttf` at 22 pixels: 18 tick units with the next larger one and two numbers written in each; 38 axes (19 ranges at the bottom and at the left of a chart), each with the unit chosen, the ticks' texts and what Java measured for the choice (the probe computes the unit by QtRocket's rule as well and fails when `NumberAxis` chose another); and the item and outline strokes of the report's box plot | `tests/gui/print/NumberAxisTicksTests.cpp`, which reads the units and axes of `expected.txt`; the strokes for the widths of the box plot's whiskers, box and median in the painter of the report's charts |

The pins the tests took from the print-templates scout's transcripts of the Milestone 8 scouting (its
`PrintTemplatesProbe` and `LayoutProbe`: the templates of the 16 examples and of its synthetic designs, and the 48
page layouts) are the family print-templates' records: the family holds every one of them, OpenRocket's own in a
record's `"java"` where QtRocket fixes a bug (the scout's templates and layouts were checked against it, call by call
and page by page, when the probes were committed).

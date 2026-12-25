# What OpenRocket prints: the print goldens

`tools/openrocket-print` runs Java programs against OpenRocket's compiled classes and writes what OpenRocket's Print
design info (Milestone 8: the templates, the fin marking guide, the rule and their pages) prints of the designs, as
the JSON files QtRocket's core is compared with. The files are committed; neither CMake nor CI ever needs Java. They
change only through this tool.

The tool is separate from `tools/openrocket-goldens` (GoldenDumper draws the components' UUIDs from one seeded
sequence, which a new dump would move) and from the other tools of Milestone 8 (decision O-M8-2: no two parts of a
run edit one `generate.sh`), as `tools/openrocket-analysis` is. It reads `tests/data/goldens/manifest.json` (the
examples, OpenRocket's commit, the digest of the motor database) and never writes it: each family records
OpenRocket's commit in a manifest of its own.

| Family | Files | Read by |
|---|---|---|
| `print-templates` | `tests/data/goldens/print/print-templates/`: `manifest.json`, one `<design>.json` per design (23 files), `rule.json` and `designs/` (the 7 synthetic designs as `.ork` files); about 1.7 MB | `tests/core/print/print_templates_golden_tests.cpp` (`PrintTemplatesGolden`, `PrintTemplatesGoldenLayouts`, `PrintTemplatesGoldenRule`, `PrintTemplatesGoldenTables`) through `tests/core/print/PrintTemplatesGoldens.h` and `PrintItemTranscript.h` (in `QtRocket_test_support`, so that the GUI's tests of the printed pages can compare with the same files) |

Run 2 of Milestone 8 adds the families `print-report` and `monte-carlo-report` here.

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
QtRocket's fixes of OpenRocket bugs 192-198 (below).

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

QtRocket fixes OpenRocket bugs 192-198 (plan section 15.4, the user's decision U-M8-3); the files hold QtRocket's
output, made with OpenRocket's own code and the fixes (tool fixes, as the optimizer family applies bug 167).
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
  tiles and the pages after them.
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

## The comparison

The C++ suites load each design as the generator did (`loadPrintTemplatesDesign()`: without presets, settled) and
compare QtRocket's printables (`TransitionStrategy`, `CenteringRingStrategy`, `FinSetPrintStrategy`,
`FinMarkingGuide`, `Rule`) and `TemplatePrintPlan` with the files (decision O-M8-4). Exactly: the sizes and the
int fields (a nose cone's `xOffset`, a fin set's `minX` and `minY`), a transition's `theta`, `circleCenterX`,
`circleCenterY`, `tick3X` and `tick4X`, a ring's mounts, the kinds and the order of the drawing calls, their colours,
caps, joins, dashes and winding rules, the texts, the names and the page plans. Within 1e-9
(`kPrintTemplatesTolerance`): the drawing calls' coordinates, a ring's hole centres and radii, the strokes' widths and
miter limits, a nose cone's `yOffset` and a text's rotation. On Linux every number is the same to the bit.

## Running it

```
tools/openrocket-print/generate.sh [--check] [family...]
```

writes the files (or with `--check` only compares them: the exit status is 1 when a file differs, is missing or is
stale). `generate.sh` says which environment variables it reads: `OPENROCKET_DIR`, `JAVA`, `JAVAC` (Java 17: the
files hold Java 17's `Double.toString()`), `OPENROCKET_CLASSPATH` (when it is not set, the script builds the class
path with OpenRocket's Gradle wrapper, as tools/openrocket-analysis does), `ALLOW_DIRTY`, `ALLOW_OTHER_COMMIT` and
`PRINT_WORK`. It needs Linux and python3; the family print-templates takes about fifteen seconds.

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
| `fin-marking-guide` | OpenRocket's fin marking guide (`JAVA`) and the family's `FixedFinMarkingGuide` with the switches 192 and 193 on (`FIXED`; the file `needs-fixes` makes `run.sh` build the copies with `print-templates/fixes.py`) of the 16 examples and the synthetic designs `edge-fins`, `fmg-three-tubes` and `fmg-attachments` | `tests/core/print/FinMarkingGuidePins.h`, which `fin-marking-guide/gen_pins.py` writes from `expected.txt` (`--check` compares; `run.sh` runs it after the probe) |
| `report-layout` | what iText 5.5.13.3 makes of the reports' font and layout (the file `needs-readback`): DejaVu Serif's glyph widths (every code point of the Basic Multilingual Plane that has a glyph, four beyond it), the widths of some texts, the ascent and the descent, `PrintUtilities`' four fonts and iText's default leadings; then 85 documents, each written to a PDF in memory with OpenRocket's own `ITextHelper`, `PrintUtilities` and the reports' helper methods and read back by `PdfReadBack`: paragraphs with their leadings and spacings at the top, the foot and over the end of a page, cells in text mode and in composite mode, borders, column spans, nested tables, line breaking in a cell and on the page (hyphens, dates, zero width spaces, blanks at a line's end, line feeds, runs of several styles), cells aligned to the middle of their row, tables over pages with their header rows, rows higher than the rest of a page or than a page, the design report's configurations until a heading is left alone at a page's foot, images, new pages and a new page last in a document, a text the font lacks characters for, a phrase before a table and the parts detail's rows | `tests/core/print/ReportLayoutProbeTranscript.h` (the transcript's reader, in `QtRocket_test_support`), `ReportFontMetricsTests.cpp`, `ReportTextMeasurerTests.cpp`, `ReportParagraphTests.cpp`, `ReportTableTests.cpp` and `ReportFlowTests.cpp`, which build every document again but `phrase-then-table` (a phrase on a line that stays open and the tab before it: the parts detail's, built again with that report) |

The pins the tests took from the print-templates scout's transcripts of the Milestone 8 scouting (its
`PrintTemplatesProbe` and `LayoutProbe`: the templates of the 16 examples and of its synthetic designs, and the 48
page layouts) are the family print-templates' records: the family holds every one of them, OpenRocket's own in a
record's `"java"` where QtRocket fixes a bug (the scout's templates and layouts were checked against it, call by call
and page by page, when the probes were committed).

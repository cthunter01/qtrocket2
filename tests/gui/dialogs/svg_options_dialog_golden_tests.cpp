// The SVG Export Options dialog (dialogs/SvgOptionsDialog, with its fields SvgOptionPanel and its
// tree tree/SelectableComponentTreeView) against OpenRocket's own, as the gui-pins family
// svg-options-dialog walked it (SvgOptionsDialogPins.h): over the example "A simple model rocket"
// with the first stage and with nothing selected in the window's tree, with the SVG preferences at
// their defaults and with the goldens' option set "crosshair" stored; and with nothing selected and
// the three numbers stored outside their fields' bounds, above and below. Compared: the title, the
// modality, every row of the options (texts, tool tips, colours, values, units, enabled or not),
// the tab, every row of the tree (its component, its Java class, offered or not, selected or not),
// the buttons in their order, the default button (none), the options and the components OK
// answers, and the selections "Select All" and "Select None" make.
// SvgOptionsDialogTests.cpp and SvgOptionPanelTests.cpp hold what a walk does not show, line by
// line with the Java source: the edits, the answers, the bounds and the layout.
//
// Where QtRocket's dialog differs, on purpose (dialogs/SvgOptionsDialog.h; no line of the walk is
// left out for it):
// - Escape closes it, where OpenRocket binds no key, and its title and its buttons Cancel and OK go
//   through tr(), where OpenRocket writes the three as literals:
//   ClosesOnEscapeWhereOpenRocketBindsNoKeyAndHoldsLiterals, and for the tr() half
//   SvgOptionsDialogTest.TheTitleAndTheButtonsAreTranslatableTexts (SvgOptionsDialogTests.cpp).
// - The stroke width's field shows the value the export takes, also outside the field's bounds,
//   where OpenRocket's shows the value clamped to them (dialogs/SvgOptionPanel.h):
//   kStrokeWidthTexts.
// - A change of the dialog's width is shared by the split's sides in proportion to their widths,
//   where OpenRocket gives the options 40 % of it (the table's resize weight): the test of the
//   split's values compares what the two have in common.
// - The tree's own deviations (SelectableComponentTreeView.h: no drag and drop, Shift and the
//   arrow keys) are none of its rows'.
// The dialog's size is a rule here, not a number: the table's is FlatLaf's on xvfb's fonts.

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QLabel>
#include <QModelIndex>
#include <QPushButton>
#include <QSplitter>
#include <QString>
#include <QStringList>
#include <QTest>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/svg/SvgRocketPartsExporter.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/dialogs/SvgOptionPanel.h"
#include "QtRocket/gui/dialogs/SvgOptionsDialog.h"
#include "QtRocket/gui/tree/SelectableComponentTreeView.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "dialogs/SvgOptionsDialogPins.h"
#include "dialogs/SvgOptionsDialogTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenGeometry.h"
#include "goldens/GoldenSvgExport.h"
#include "goldens/SwingEntryPin.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::SvgOptionsDialogCasePin;
using Gui::Test::SvgOptionsDialogPins;
using Gui::Test::SvgOptionsTreeRowPin;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::SwingEntryPin;
using Lines = std::vector<std::string>;

/// The table's cases, in its order.
constexpr std::array<std::string_view, 6> kCaseNames{
    "defaults-stage-selected",    "defaults-nothing-selected",     "crosshair-stage-selected",
    "crosshair-nothing-selected", "above-bounds-nothing-selected", "below-bounds-nothing-selected"};

/// The stroke width's field of a case whose stored width lies outside its bounds.
struct StrokeWidthText
{
    std::string_view caseName;
    /// OpenRocket's: the stored width clamped to 0.001 and 10 mm (SVGOptionPanel.java:69-70; the
    /// export takes the stored one all the same, SvgOptionsDialog.java:202).
    std::string_view openRocket;
    /// QtRocket's: the stored width, which its export takes too, as the unit writes it (Unit::
    /// toString(): a number under 0.0005 is "0").
    std::string_view qtRocket;
};

/// The one text of the walks in which QtRocket's dialog differs (SvgOptionPanel's deviation).
constexpr std::array<StrokeWidthText, 2> kStrokeWidthTexts{{
    {.caseName = "above-bounds-nothing-selected", .openRocket = "10", .qtRocket = "20"},
    {.caseName = "below-bounds-nothing-selected", .openRocket = "0.001", .qtRocket = "0"},
}};

/// The parameter of a case's tests: its name in the table.
struct DialogCase
{
    std::string_view name;
};

/// What GoogleTest prints for the case of a test that failed: its name.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const DialogCase& dialogCase, std::ostream* out)
{
    *out << dialogCase.name;
}

/// The case named @p name of @p pins, or nullptr.
[[nodiscard]] const SvgOptionsDialogCasePin* findCase(const SvgOptionsDialogPins& pins,
                                                      std::string_view            name)
{
    for (const SvgOptionsDialogCasePin& entry : pins.cases)
    {
        if (entry.name == name)
        {
            return &entry;
        }
    }
    return nullptr;
}

/// The row of @p pin's tree for the component at @p path, by its name; the path itself when there
/// is none.
[[nodiscard]] std::string nameAtPath(const SvgOptionsDialogCasePin& pin, std::string_view path)
{
    for (const SvgOptionsTreeRowPin& row : pin.tree.rows)
    {
        if (row.path == path)
        {
            return row.name;
        }
    }
    return std::string(path);
}

/// Whether @p paths holds @p path.
[[nodiscard]] bool holds(const Lines& paths, std::string_view path)
{
    return std::ranges::find(paths, path) != paths.end();
}

/// The rows of @p pin's tree as svgOptionsTreeLines() writes QtRocket's, with the components at the
/// golden paths @p selected selected.
[[nodiscard]] Lines treeLinesOf(const SvgOptionsDialogCasePin& pin, const Lines& selected)
{
    Lines lines;
    for (const SvgOptionsTreeRowPin& row : pin.tree.rows)
    {
        lines.push_back("TREE " + std::string(2 * row.depth, ' ') + row.name +
                        (row.offered ? "" : " disabled") +
                        (holds(selected, row.path) ? " selected" : ""));
    }
    return lines;
}

/// The components at the golden paths @p selected as svgOptionsSelectionLine() writes QtRocket's.
[[nodiscard]] std::string selectionLineOf(const SvgOptionsDialogCasePin& pin, const Lines& selected)
{
    std::string line = "SELECTED";
    for (std::size_t i = 0; i < selected.size(); ++i)
    {
        line += (i == 0 ? " " : " | ") + nameAtPath(pin, selected[i]);
    }
    return line;
}

/// @p row as one text: "<golden path> depth=<depth> <Java class> <name> offered=<true|false>".
[[nodiscard]] std::string rowLineOf(const SvgOptionsTreeRowPin& row)
{
    return row.path + " depth=" + std::to_string(row.depth) + " " + row.javaClass + " " + row.name +
           " offered=" + (row.offered ? "true" : "false");
}

/// " disabled" and " tip=<tool tip>" of @p entry.
[[nodiscard]] std::string stateOf(const SwingEntryPin& entry)
{
    return std::string(entry.enabled ? "" : " disabled") +
           (entry.tip.has_value() ? " tip=" + *entry.tip : std::string());
}

/// The titles of the tabs of @p walk below its entry @p tabs, and the tab selected.
[[nodiscard]] std::string tabsLineOf(const std::vector<SwingEntryPin>& walk, std::size_t tabs)
{
    std::string line = "TABS";
    for (const std::size_t child : QtRocket::Test::swingEntryChildren(walk, tabs))
    {
        line += " [" + std::string(walk[child].textOrEmpty()) + "]";
    }
    return line + " selected=" + std::to_string(walk[tabs].selectedTab.value_or(-1));
}

/// The text of the spinner @p entry of @p pin's walk as QtRocket's field shows it: the entry's, but
/// for the stroke width of the cases of kStrokeWidthTexts.
[[nodiscard]] std::string spinnerTextOf(const SvgOptionsDialogCasePin& pin,
                                        const SwingEntryPin&           entry)
{
    std::string text(entry.textOrEmpty());
    if (entry.name != "StrokeWidth")
    {
        return text;
    }
    for (const StrokeWidthText& changed : kStrokeWidthTexts)
    {
        if (changed.caseName == pin.name)
        {
            EXPECT_EQ(text, changed.openRocket) << pin.name;
            text = changed.qtRocket;
        }
    }
    return text;
}

/// The lines svgOptionsDialogLines() is to give for the entry @p index of @p pin's walk.
[[nodiscard]] Lines entryLinesOf(const SvgOptionsDialogCasePin& pin, std::size_t index)
{
    const SwingEntryPin& entry = pin.walk[index];
    const std::string    kind(QtRocket::Test::swingEntryKindName(entry.kind));
    const std::string    text(entry.textOrEmpty());
    switch (entry.kind)
    {
        case SwingEntryKind::SPINNER:
            return {kind + " " + spinnerTextOf(pin, entry) + stateOf(entry)};
        case SwingEntryKind::LABEL:
        case SwingEntryKind::UNIT:
        case SwingEntryKind::BUTTON:
            return {kind + " " + text + stateOf(entry)};
        case SwingEntryKind::CHECK:
            return {"CHECK " + text + " selected=" + (entry.selected ? "true" : "false") +
                    stateOf(entry)};
        case SwingEntryKind::COLOR:
        {
            const QtRocket::Test::SwingColorPin color =
                entry.color.value_or(QtRocket::Test::SwingColorPin{});
            return {"COLOR " + std::to_string(color.red) + "," + std::to_string(color.green) + "," +
                    std::to_string(color.blue) + "," + std::to_string(color.alpha) +
                    stateOf(entry)};
        }
        case SwingEntryKind::TABS:
            return {tabsLineOf(pin.walk, index)};
        case SwingEntryKind::TAB:
            return {};  // in the line of its tabs
        case SwingEntryKind::TREE:
            return treeLinesOf(pin, pin.tree.opened);
        default:
            return {"a widget the dialog has no line for: " + kind};
    }
}

/// OpenRocket's dialog @p pin in the lines svgOptionsDialogLines() writes QtRocket's in.
[[nodiscard]] Lines pinLines(const SvgOptionsDialogCasePin& pin)
{
    Lines lines{"TITLE " + pin.dialog.title, pin.dialog.modality == "APPLICATION_MODAL"
                                                 ? "MODAL true"
                                                 : "MODAL " + pin.dialog.modality};
    for (std::size_t i = 0; i < pin.walk.size(); ++i)
    {
        for (std::string& line : entryLinesOf(pin, i))
        {
            lines.push_back(std::move(line));
        }
    }
    lines.push_back("DEFAULT " + pin.dialog.defaultButton.value_or("none"));
    lines.emplace_back(pin.dialog.width >= SvgOptionsDialog::kMinimumWidth ? "WIDTH >=600"
                                                                           : "WIDTH <600");
    lines.push_back(selectionLineOf(pin, pin.tree.opened));
    return lines;
}

/// The model values of @p pin's spinners, each with the property its model binds.
[[nodiscard]] std::vector<std::pair<std::string, double>> spinnerValuesOf(
    const SvgOptionsDialogCasePin& pin)
{
    std::vector<std::pair<std::string, double>> values;
    for (const SwingEntryPin& entry : pin.walk)
    {
        if (entry.kind == SwingEntryKind::SPINNER)
        {
            values.emplace_back(entry.name, entry.value.value_or(-1.0));
        }
    }
    return values;
}

/// The example of the table, settled, and QtRocket's dialog over it as main/SvgExport asks for it.
class PinnedDialog : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        Gui::Test::GuiTest::SetUp();
        m_pins = Gui::Test::svgOptionsDialogPinsOrFail();
        ASSERT_NE(m_pins, nullptr);
        const QtRocket::Test::GoldenExample* const example =
            QtRocket::Test::findGoldenExample(m_pins->designFile);
        ASSERT_NE(example, nullptr) << m_pins->designFile;
        Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(*example);
        ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
        m_document = std::move(loaded->document);
    }

    void TearDown() override
    {
        m_document.reset();
        Gui::Test::GuiTest::TearDown();
    }

    [[nodiscard]] const SvgOptionsDialogPins& pins() const { return *m_pins; }
    [[nodiscard]] Rocket&                     rocket() const { return m_document->getRocket(); }

    /// The dialog OpenRocket's walk @p pin was made of: the options the store holds, and the
    /// components selected in the window's tree.
    [[nodiscard]] std::unique_ptr<SvgOptionsDialog> makeDialog(const SvgOptionsDialogCasePin& pin)
    {
        std::vector<Uuid> selection;
        for (const std::string& path : pin.selection)
        {
            const RocketComponent* const component =
                QtRocket::Test::componentAtGoldenPath(rocket(), path);
            if (component == nullptr)
            {
                ADD_FAILURE() << "no component at " << path;
                continue;
            }
            selection.push_back(component->getId());
        }
        const UserPrompts::SvgExportOptionsRequest request{
            .document         = m_document.get(),
            .preferences      = &m_preferences,
            .offered          = SvgRocketPartsExporter::collectExportableComponents(rocket()),
            .initialSelection = selection,
            .options          = pin.stored};
        return std::make_unique<SvgOptionsDialog>(request, m_prompts);
    }

    /// The golden paths of the components OK would answer for @p dialog, in their order.
    [[nodiscard]] Lines answeredPaths(const SvgOptionsDialog& dialog) const
    {
        Lines paths;
        for (const Uuid& id : dialog.selectedComponentIds())
        {
            const RocketComponent* const component = rocket().findComponent(id);
            paths.push_back(component != nullptr ? QtRocket::Test::goldenPathOf(*component)
                                                 : "<gone>");
        }
        return paths;
    }

    /// The row of the component at the golden path @p path in @p dialog's tree, in rowLineOf()'s
    /// form.
    [[nodiscard]] std::string rowLineAt(const SvgOptionsDialog& dialog,
                                        const std::string&      path) const
    {
        const RocketComponent* const component =
            QtRocket::Test::componentAtGoldenPath(rocket(), path);
        if (component == nullptr)
        {
            return path + " no component";
        }
        const SelectableComponentTreeView& tree  = dialog.componentTree();
        const QModelIndex                  index = tree.rowOf(component->getId());
        std::size_t                        depth = 0;
        for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent())
        {
            ++depth;
        }
        // Selectable exactly where the dialog offers it (Java: ToggleTreeSelectionModel).
        const bool offered = tree.isOffered(component->getId());
        EXPECT_EQ(index.flags().testFlag(Qt::ItemIsSelectable), offered) << path;
        return rowLineOf({.path      = index.isValid() ? path : path + " no row",
                          .depth     = depth,
                          .name      = component->getName(),
                          .javaClass = DocumentConfig::javaClassName(*component),
                          .offered   = offered});
    }

    Gui::Test::ScriptedUserPrompts m_prompts;

private:
    const SvgOptionsDialogPins*         m_pins = nullptr;
    std::unique_ptr<OpenRocketDocument> m_document;
    InMemoryPreferences                 m_preferences;
};

/// The tests of one case.
class SvgOptionsDialogGolden : public PinnedDialog, public ::testing::WithParamInterface<DialogCase>
{
protected:
    void SetUp() override
    {
        PinnedDialog::SetUp();
        ASSERT_FALSE(HasFatalFailure());
        m_case = findCase(pins(), GetParam().name);
        ASSERT_NE(m_case, nullptr) << GetParam().name;
    }

    [[nodiscard]] const SvgOptionsDialogCasePin& pin() const { return *m_case; }

private:
    const SvgOptionsDialogCasePin* m_case = nullptr;
};

TEST_P(SvgOptionsDialogGolden, OpensAsOpenRocketsDialogWidgetByWidget)
{
    const std::unique_ptr<SvgOptionsDialog> dialog = makeDialog(pin());
    Gui::Test::expectSameLines(Gui::Test::svgOptionsDialogLines(*dialog), pinLines(pin()));

    // The spinners' models, which the texts round: the stroke width in mm, the other two in
    // metres.
    const SvgOptionPanel& panel         = dialog->optionsPanel();
    const DoubleBinding&  strokeWidth   = *panel.strokeWidth();
    const DoubleBinding&  crosshairSize = *panel.crosshairSize();
    const DoubleBinding&  partSpacing   = *panel.partSpacing();
    EXPECT_EQ(spinnerValuesOf(pin()),
              (std::vector<std::pair<std::string, double>>{{"StrokeWidth", strokeWidth.value()},
                                                           {"CrosshairSize", crosshairSize.value()},
                                                           {"PartSpacing", partSpacing.value()}}));
}

TEST_P(SvgOptionsDialogGolden, SplitsAndSizesItselfByOpenRocketsRules)
{
    const std::unique_ptr<SvgOptionsDialog> dialog = makeDialog(pin());
    EXPECT_TRUE(pin().dialog.resizable);
    EXPECT_GT(dialog->maximumWidth(), dialog->width());
    EXPECT_GT(dialog->maximumHeight(), dialog->height());
    // The options at the left of the tabs, the divider at 300 pixels (or as far right as
    // QtRocket's fields need: SvgOptionsDialogTests.cpp measures it) and the dialog at least 600
    // wide.
    EXPECT_EQ(pin().dialog.dividerLocation, SvgOptionsDialog::kDividerLocation);
    EXPECT_GE(pin().dialog.width, SvgOptionsDialog::kMinimumWidth);
    // The resize weight 0.4 as the sides' stretch factors, 2 to 3. What a QSplitter makes of them
    // when the width changes is the dialog's deviation (this file's comment).
    EXPECT_EQ(pin().dialog.resizeWeight,
              static_cast<double>(SvgOptionsDialog::kPanelShare) /
                  (SvgOptionsDialog::kPanelShare + SvgOptionsDialog::kTabsShare));
    EXPECT_EQ(dialog->optionsPanel().sizePolicy().horizontalStretch(),
              SvgOptionsDialog::kPanelShare);
    EXPECT_EQ(dialog->tabbedPane().sizePolicy().horizontalStretch(), SvgOptionsDialog::kTabsShare);
}

TEST_P(SvgOptionsDialogGolden, OffersOpenRocketsComponentsInItsTree)
{
    const std::unique_ptr<SvgOptionsDialog> dialog = makeDialog(pin());
    EXPECT_EQ(pin().tree.rows.size(), pins().componentCount);
    Lines expected;
    Lines actual;
    for (const SvgOptionsTreeRowPin& row : pin().tree.rows)
    {
        expected.push_back(rowLineOf(row));
        actual.push_back(rowLineAt(*dialog, row.path));
    }
    Gui::Test::expectSameLines(actual, expected);
}

TEST_P(SvgOptionsDialogGolden, AnswersWhatOpenRocketsDialogWouldAnswer)
{
    const std::unique_ptr<SvgOptionsDialog> dialog = makeDialog(pin());
    EXPECT_TRUE(dialog->exportOptions() == pin().options);
    EXPECT_EQ(answeredPaths(*dialog), pin().tree.opened);

    dialog->selectAllButton().click();
    EXPECT_EQ(answeredPaths(*dialog), pin().tree.selectAll);
    Gui::Test::expectSameLines(Gui::Test::svgOptionsTreeLines(*dialog),
                               treeLinesOf(pin(), pin().tree.selectAll));
    EXPECT_EQ(Gui::Test::svgOptionsSelectionLine(*dialog),
              selectionLineOf(pin(), pin().tree.selectAll));

    dialog->selectNoneButton().click();
    EXPECT_EQ(answeredPaths(*dialog), pin().tree.selectNone);
    Gui::Test::expectSameLines(Gui::Test::svgOptionsTreeLines(*dialog),
                               treeLinesOf(pin(), pin().tree.selectNone));

    // The buttons select; they change no field and ask nothing.
    EXPECT_TRUE(dialog->exportOptions() == pin().options);
    EXPECT_TRUE(m_prompts.prompts().empty());
}

INSTANTIATE_TEST_SUITE_P(Cases, SvgOptionsDialogGolden,
                         ::testing::Values(DialogCase{kCaseNames[0]}, DialogCase{kCaseNames[1]},
                                           DialogCase{kCaseNames[2]}, DialogCase{kCaseNames[3]},
                                           DialogCase{kCaseNames[4]}, DialogCase{kCaseNames[5]}),
                         [](const ::testing::TestParamInfo<DialogCase>& dialogCase) {
                             std::string name(dialogCase.param.name);
                             for (char& c : name)
                             {
                                 if (c == '-')
                                 {
                                     c = '_';
                                 }
                             }
                             return name;
                         });

using SvgOptionsDialogGoldenTable = PinnedDialog;

/// The texts of @p pin's buttons, each with whether it is a text of messages.properties (its entry
/// names the key) rather than a literal of the Java source.
[[nodiscard]] std::vector<std::pair<std::string, bool>> buttonsOf(
    const SvgOptionsDialogCasePin& pin)
{
    std::vector<std::pair<std::string, bool>> buttons;
    for (const SwingEntryPin& entry : pin.walk)
    {
        if (entry.kind == SwingEntryKind::BUTTON)
        {
            buttons.emplace_back(entry.textOrEmpty(), !entry.key().empty());
        }
    }
    return buttons;
}

/// Whether the options @p entry stored are those its preferences name: an option set of @p manifest
/// ("dialog", the dialog's defaults, or "crosshair"), or for the preferences outside the fields'
/// bounds the defaults with the crosshair drawn and three numbers no field takes.
[[nodiscard]] bool storesTheOptionsItNames(const SvgOptionsDialogCasePin&                 entry,
                                           const QtRocket::Test::GoldenSvgExportManifest& manifest)
{
    const QtRocket::Test::GoldenSvgOptionSet* const options =
        manifest.findOptions(entry.preferences == "crosshair" ? "crosshair" : "dialog");
    if (options == nullptr)
    {
        return false;
    }
    const SvgExportOptions crosshairDrawn = options->options.withDrawCrosshair(true);
    if (entry.preferences == "above-bounds")
    {
        return entry.stored ==
               crosshairDrawn.withStrokeWidth(20.0).withCrosshairSize(200.0).withPartSpacing(2.0);
    }
    if (entry.preferences == "below-bounds")
    {
        return entry.stored ==
               crosshairDrawn.withStrokeWidth(0.0001).withCrosshairSize(0.01).withPartSpacing(-1.0);
    }
    return entry.stored == options->options;
}

TEST_F(SvgOptionsDialogGoldenTable, HoldsTheSixCasesOverTheGoldensOptionSetsAndOutsideTheBounds)
{
    // The table is of the OpenRocket the SVG export goldens are of. Four of its cases store their
    // option sets, the dialog's defaults and "crosshair"; the other two store numbers outside the
    // fields' bounds.
    const Result<QtRocket::Test::GoldenSvgExportManifest>& manifest =
        QtRocket::Test::goldenSvgExportManifest();
    ASSERT_TRUE(manifest.has_value()) << manifest.error().toString();
    EXPECT_EQ(pins().openrocketCommit, manifest->openrocketCommit);
    EXPECT_EQ(pins().designFile, "A simple model rocket.ork");
    EXPECT_EQ(pins().rocketName, rocket().getName());
    Lines names;
    for (const SvgOptionsDialogCasePin& entry : pins().cases)
    {
        names.push_back(entry.name);
        EXPECT_TRUE(storesTheOptionsItNames(entry, *manifest)) << entry.name;
    }
    EXPECT_EQ(names, Lines(kCaseNames.begin(), kCaseNames.end()));
}

TEST_F(SvgOptionsDialogGoldenTable, AnswersNumbersOutsideTheBoundsAsOpenRocketsFieldsLeaveThem)
{
    // OpenRocket's own answers, which AnswersWhatOpenRocketsDialogWouldAnswer compares with
    // QtRocket's: the crosshair's size and the part spacing clamped to their fields' bounds
    // (DoubleModel.setValue() in the panel's constructor), the stroke width as it is stored
    // (setFromPreferences() sets it past its model).
    const SvgOptionsDialogCasePin* const above = findCase(pins(), "above-bounds-nothing-selected");
    const SvgOptionsDialogCasePin* const below = findCase(pins(), "below-bounds-nothing-selected");
    ASSERT_NE(above, nullptr);
    ASSERT_NE(below, nullptr);
    EXPECT_TRUE(above->options == above->stored.withCrosshairSize(100.0).withPartSpacing(1.0));
    EXPECT_TRUE(below->options == below->stored.withCrosshairSize(0.1).withPartSpacing(0.0));
    EXPECT_EQ(above->options.getStrokeWidthMm(), 20.0);
    EXPECT_EQ(below->options.getStrokeWidthMm(), 0.0001);
}

TEST_F(SvgOptionsDialogGoldenTable, HoldsTheMessageOfOkWithNothingSelected)
{
    const UserPrompts::Message message = SvgOptionsDialog::noSelectionMessage();
    EXPECT_EQ(QtStrings::toUtf8(message.title), pins().noSelectionTitle);
    EXPECT_EQ(QtStrings::toUtf8(message.lines.join(QStringLiteral("\n"))),
              pins().noSelectionMessage);
}

// OpenRocket bug (to be numbered): SvgOptionsDialog's title and buttons are hard-coded English; no
// Escape.
TEST_F(SvgOptionsDialogGoldenTable, ClosesOnEscapeWhereOpenRocketBindsNoKeyAndHoldsLiterals)
{
    const SvgOptionsDialogCasePin* const pin = findCase(pins(), kCaseNames.front());
    ASSERT_NE(pin, nullptr);
    const std::unique_ptr<SvgOptionsDialog> dialog = makeDialog(*pin);

    // OpenRocket's buttons in the walk: Select All and Select None are texts of
    // messages.properties (one key each), Cancel and OK are not (no key); nor is the title. That
    // the three reach a translator in QtRocket is SvgOptionsDialogTest's.
    EXPECT_EQ(buttonsOf(*pin),
              (std::vector<std::pair<std::string, bool>>{
                  {"Select All", true}, {"Select None", true}, {"Cancel", false}, {"OK", false}}));
    EXPECT_EQ(pin->dialog.title, "SVG Export Options");

    // OpenRocket's root pane binds no Escape; QtRocket's dialog closes without an answer.
    EXPECT_FALSE(pin->dialog.escape);
    ASSERT_TRUE(Gui::Test::showActive(*dialog));
    QTest::keyClick(dialog.get(), Qt::Key_Escape);
    EXPECT_FALSE(dialog->isVisible());
    EXPECT_FALSE(dialog->isConfirmed());
}

}  // namespace

}  // namespace QtRocket::Gui

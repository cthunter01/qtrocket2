// The fields of the SVG export's options (dialogs/SvgOptionPanel) against OpenRocket's
// SVGOptionPanel (swing gui/components/SVGOptionPanel.java, as SVGOptionPanel(true) makes it) and
// its texts (core l10n/messages.properties): every expectation names the Java line it is read
// from. svg_options_dialog_golden_tests.cpp compares the panel, in the same form
// (svgOptionPanelLines(), SvgOptionsDialogTestSupport.h), with a walk of OpenRocket's own, in its
// dialog (SvgOptionsDialogPins.h).

#include "QtRocket/gui/dialogs/SvgOptionPanel.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <QCheckBox>
#include <QColor>
#include <QDialog>
#include <QGridLayout>
#include <QLabel>
#include <QLatin1Char>
#include <QLayout>
#include <QLineEdit>
#include <QObject>
#include <QPushButton>
#include <QSizePolicy>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "ScriptedUserPrompts.h"
#include "dialogs/SvgOptionsDialogTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "goldens/GoldenSvgExport.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using SvgOptionPanelTest   = Gui::Test::GuiTest;
using SvgOptionPanelGolden = Gui::Test::GuiTest;
using Gui::Test::ScriptedUserPrompts;
using Lines = std::vector<std::string>;

/// The options OpenRocket starts with (ApplicationPreferences' defaults of the eight SVG
/// preferences; the goldens' option set "dialog"): black lines of 0.1 mm, no crosshair (grey, 2
/// mm), black labels, 10 mm between the parts.
[[nodiscard]] SvgExportOptions defaultOptions()
{
    return {Color{0, 0, 0}, 0.1, false, Color{128, 128, 128}, 2.0, true, Color{0, 0, 0}, 0.01};
}

/// Types @p text over the text of @p spinBox, as a user does, without pressing Return.
void typeOver(const UnitSpinBox& spinBox, const QString& text)
{
    QLineEdit* const editor = Gui::Test::editorOf(spinBox);
    ASSERT_NE(editor, nullptr);
    editor->selectAll();
    editor->insert(text);
}

/// Types @p text over the text of @p spinBox and presses Return.
void typeAndCommit(UnitSpinBox& spinBox, const QString& text)
{
    typeOver(spinBox, text);
    QTest::keyClick(&spinBox, Qt::Key_Return);
}

/// The widgets "Draw center crosshair" enables, and whether each is enabled, in Java's order
/// (updateCrosshairInputs(), SVGOptionPanel.java:241-258).
[[nodiscard]] std::array<bool, 5> crosshairInputsEnabled(const SvgOptionPanel& panel)
{
    return {panel.crosshairColorLabel().isEnabled(), panel.crosshairColorChooser().isEnabled(),
            panel.crosshairSizeLabel().isEnabled(), panel.crosshairSizeSpinner().isEnabled(),
            panel.crosshairSizeUnitSelector().isEnabled()};
}

/// The widgets "Show component names" enables, and whether each is enabled
/// (SVGOptionPanel.java:126-136).
[[nodiscard]] std::array<bool, 2> labelInputsEnabled(const SvgOptionPanel& panel)
{
    return {panel.labelColorLabel().isEnabled(), panel.labelColorChooser().isEnabled()};
}

constexpr std::array<bool, 5> kAllCrosshairInputs{true, true, true, true, true};
constexpr std::array<bool, 5> kNoCrosshairInput{false, false, false, false, false};
constexpr std::array<bool, 2> kBothLabelInputs{true, true};
constexpr std::array<bool, 2> kNoLabelInput{false, false};

TEST_F(SvgOptionPanelTest, ShowsJavasEightRowsInOrderWithTheirTextsAndToolTips)
{
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel panel(defaultOptions(), prompts, nullptr);
    // The texts and tool tips: messages.properties:1270-1285 (SVGOptionPanel.lbl.*), a tool tip
    // on each label and on its field, none on a unit selector.
    // NOLINTBEGIN(bugprone-suspicious-missing-comma): clang-format splits the long lines
    const Lines expected{
        // SVGOptionPanel.java:58-63: the label, its tool tip, the colour button with the same.
        "LABEL Stroke color: tip=The color of the lines in the SVG image.",
        "COLOR 0,0,0,255 tip=The color of the lines in the SVG image.",
        // :66-75: the label, the spinner with its tool tip, the unit selector without one. 0.1 mm
        // in UNITS_STROKE_WIDTH's default unit, mm.
        "LABEL Stroke width: tip=The width of the lines in the SVG image in millimeters.",
        "SPINNER 0.1 tip=The width of the lines in the SVG image in millimeters.",
        "UNIT mm",
        // :78-82: the check box, as the preference says.
        "CHECK Draw center crosshair selected=false tip=Toggle whether exported SVGs include "
        "crosshair guides for alignment.",
        // :84-89, disabled by updateCrosshairInputs() (:108) while the box is not ticked.
        "LABEL Crosshair color: disabled tip=Color used for the center crosshair guide.",
        "COLOR 128,128,128,255 disabled tip=Color used for the center crosshair guide.",
        // :92-102: 2 mm, 0.002 m in UNITS_LENGTH's default unit, cm.
        "LABEL Crosshair size: disabled tip=The length of one full crosshair line in millimeters.",
        "SPINNER 0.2 disabled tip=The length of one full crosshair line in millimeters.",
        "UNIT cm disabled",
        // :112-116.
        "CHECK Show component names selected=true tip=Toggle whether exported SVGs include text "
        "labels identifying each component.",
        // :119-124, enabled while the box is ticked (:133-136).
        "LABEL Label color: tip=The color of the component name labels.",
        "COLOR 0,0,0,255 tip=The color of the component name labels.",
        // :139-149: 0.01 m as 1 cm.
        "LABEL Part spacing: tip=Spacing between parts in the exported SVG.",
        "SPINNER 1 tip=Spacing between parts in the exported SVG.",
        "UNIT cm",
    };
    // NOLINTEND(bugprone-suspicious-missing-comma)
    Gui::Test::expectSameLines(Gui::Test::svgOptionPanelLines(panel), expected);
}

TEST_F(SvgOptionPanelTest, NamesItsWidgetsAfterJavasFields)
{
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel panel(defaultOptions(), prompts, nullptr);
    // SVGOptionPanel.java:21-43, the fields; the stroke's label, spinner and unit selector are
    // locals without a name of their own in Java.
    EXPECT_EQ(panel.strokeColorLabel().objectName(), QStringLiteral("strokeColorLabel"));
    EXPECT_EQ(panel.colorChooser().objectName(), QStringLiteral("colorChooser"));
    EXPECT_EQ(panel.strokeWidthLabel().objectName(), QStringLiteral("strokeWidthLabel"));
    EXPECT_EQ(panel.strokeWidthSpinner().objectName(), QStringLiteral("strokeWidthSpinner"));
    EXPECT_EQ(panel.strokeWidthUnitSelector().objectName(),
              QStringLiteral("strokeWidthUnitSelector"));
    EXPECT_EQ(panel.crosshairCheckbox().objectName(), QStringLiteral("crosshairCheckbox"));
    EXPECT_EQ(panel.crosshairColorLabel().objectName(), QStringLiteral("crosshairColorLabel"));
    EXPECT_EQ(panel.crosshairColorChooser().objectName(), QStringLiteral("crosshairColorChooser"));
    EXPECT_EQ(panel.crosshairSizeLabel().objectName(), QStringLiteral("crosshairSizeLabel"));
    EXPECT_EQ(panel.crosshairSizeSpinner().objectName(), QStringLiteral("crosshairSizeSpinner"));
    EXPECT_EQ(panel.crosshairSizeUnitSelector().objectName(),
              QStringLiteral("crosshairSizeUnitSelector"));
    EXPECT_EQ(panel.showLabelsCheckbox().objectName(), QStringLiteral("showLabelsCheckbox"));
    EXPECT_EQ(panel.labelColorLabel().objectName(), QStringLiteral("labelColorLabel"));
    EXPECT_EQ(panel.labelColorChooser().objectName(), QStringLiteral("labelColorChooser"));
    EXPECT_EQ(panel.spacingLabel().objectName(), QStringLiteral("spacingLabel"));
    EXPECT_EQ(panel.spacingSpinner().objectName(), QStringLiteral("spacingSpinner"));
    EXPECT_EQ(panel.spacingUnitSelector().objectName(), QStringLiteral("spacingUnitSelector"));
    // The widgets are the fields' own: a label's buddy is its field.
    EXPECT_EQ(panel.strokeColorLabel().buddy(), &panel.colorChooser());
    EXPECT_EQ(panel.strokeWidthLabel().buddy(), &panel.strokeWidthSpinner());
    EXPECT_EQ(panel.crosshairColorLabel().buddy(), &panel.crosshairColorChooser());
    EXPECT_EQ(panel.crosshairSizeLabel().buddy(), &panel.crosshairSizeSpinner());
    EXPECT_EQ(panel.labelColorLabel().buddy(), &panel.labelColorChooser());
    EXPECT_EQ(panel.spacingLabel().buddy(), &panel.spacingSpinner());
    EXPECT_EQ(panel.strokeWidthSpinner().binding(), panel.strokeWidth());
    EXPECT_EQ(panel.crosshairSizeSpinner().binding(), panel.crosshairSize());
    EXPECT_EQ(panel.spacingSpinner().binding(), panel.partSpacing());
}

/// The y of the top of each of @p widgets in @p panel.
[[nodiscard]] std::vector<int> topsIn(const SvgOptionPanel&              panel,
                                      const std::vector<const QWidget*>& widgets)
{
    std::vector<int> tops;
    tops.reserve(widgets.size());
    for (const QWidget* const widget : widgets)
    {
        tops.push_back(widget->mapTo(&panel, widget->rect().topLeft()).y());
    }
    return tops;
}

/// Whether @p values rise from each to the next.
[[nodiscard]] bool rises(const std::vector<int>& values)
{
    for (std::size_t index = 1; index < values.size(); ++index)
    {
        if (values[index] <= values[index - 1])
        {
            return false;
        }
    }
    return true;
}

TEST_F(SvgOptionPanelTest, LaysTheRowsOutInJavasOrderWithAParagraphsGapAfterThree)
{
    ScriptedUserPrompts prompts;
    SvgOptionPanel      panel(defaultOptions(), prompts, nullptr);
    ASSERT_TRUE(Gui::Test::showActive(panel));
    // The rows from the top, in the order of SVGOptionPanel's add() calls.
    EXPECT_TRUE(rises(topsIn(panel, {&panel.colorChooser(), &panel.strokeWidthSpinner(),
                                     &panel.crosshairCheckbox(), &panel.crosshairColorChooser(),
                                     &panel.crosshairSizeSpinner(), &panel.showLabelsCheckbox(),
                                     &panel.labelColorChooser(), &panel.spacingSpinner()})));
    // A label to the left of its field, a spin box to the left of its unit selector ("split 2").
    const auto left = [&panel](const QWidget& widget) {
        return widget.mapTo(&panel, widget.rect().topLeft()).x();
    };
    EXPECT_LT(left(panel.strokeColorLabel()), left(panel.colorChooser()));
    EXPECT_LT(left(panel.strokeWidthLabel()), left(panel.strokeWidthSpinner()));
    EXPECT_LT(left(panel.strokeWidthSpinner()), left(panel.strokeWidthUnitSelector()));
    EXPECT_LT(left(panel.crosshairSizeSpinner()), left(panel.crosshairSizeUnitSelector()));
    EXPECT_LT(left(panel.spacingSpinner()), left(panel.spacingUnitSelector()));
    // The fields of the six rows with a label start at one x (MigLayout's second column).
    EXPECT_EQ(left(panel.colorChooser()), left(panel.strokeWidthSpinner()));
    EXPECT_EQ(left(panel.colorChooser()), left(panel.crosshairColorChooser()));
    EXPECT_EQ(left(panel.colorChooser()), left(panel.crosshairSizeSpinner()));
    EXPECT_EQ(left(panel.colorChooser()), left(panel.labelColorChooser()));
    EXPECT_EQ(left(panel.colorChooser()), left(panel.spacingSpinner()));
    // The two check boxes start where the labels do ("span").
    EXPECT_EQ(left(panel.crosshairCheckbox()), left(panel.strokeColorLabel()));
    EXPECT_EQ(left(panel.showLabelsCheckbox()), left(panel.strokeColorLabel()));

    // The gaps below the rows: "wrap para" after the stroke width (SVGOptionPanel.java:75), the
    // crosshair size (:102) and the label colour (:124), MigLayout's gap of related rows
    // elsewhere. Each row of the panel is followed by a row of the grid that holds its gap.
    const auto* const grid = qobject_cast<const QGridLayout*>(panel.layout());
    ASSERT_NE(grid, nullptr);
    EXPECT_EQ(grid->verticalSpacing(), 0);
    const int        related   = SvgOptionPanel::kRelatedGap;
    const int        paragraph = SvgOptionPanel::kParagraphGap;
    std::vector<int> gaps;
    for (int row = 1; row < 14; row += 2)
    {
        gaps.push_back(grid->rowMinimumHeight(row));
    }
    EXPECT_EQ(gaps, (std::vector<int>{related, paragraph, related, related, paragraph, related,
                                      paragraph}));
    EXPECT_GT(paragraph, related);
}

/// Expects @p spinner to be as wide as @p first, wider than its @p columns alone, and at a fixed
/// width.
void expectFiveColumns(const UnitSpinBox& spinner, const UnitSpinBox& first, int columns)
{
    EXPECT_EQ(spinner.sizeHint().width(), first.sizeHint().width());
    EXPECT_EQ(spinner.minimumSizeHint(), spinner.sizeHint());
    EXPECT_EQ(spinner.sizePolicy().horizontalPolicy(), QSizePolicy::Fixed);
    // The editor's five columns, and the frame and the arrows around them.
    EXPECT_GT(spinner.sizeHint().width(), columns);
}

TEST_F(SvgOptionPanelTest, TheSpinBoxesAreFiveColumnsWide)
{
    // SpinnerEditor(spin, 5) (SVGOptionPanel.java:73, :99 and :145): JTextField.setColumns(5), a
    // column the width of 'm'. The three are as wide as each other, whatever their texts, and do
    // not grow: what the fields' column leaves is at the unit selector's side ("growx").
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel panel(defaultOptions(), prompts, nullptr);
    EXPECT_EQ(SvgOptionPanel::kSpinnerColumns, 5);
    const UnitSpinBox& first   = panel.strokeWidthSpinner();
    const int          columns = 5 * first.fontMetrics().horizontalAdvance(QLatin1Char('m'));
    expectFiveColumns(panel.strokeWidthSpinner(), first, columns);
    expectFiveColumns(panel.crosshairSizeSpinner(), first, columns);
    expectFiveColumns(panel.spacingSpinner(), first, columns);
}

/// The options @p options as a text, for a failure's message.
[[nodiscard]] std::string describe(const SvgExportOptions& options)
{
    return options.getStrokeColor().toString() + " " + std::to_string(options.getStrokeWidthMm()) +
           (options.isDrawCrosshair() ? " crosshair " : " no crosshair ") +
           options.getCrosshairColor().toString() + " " +
           std::to_string(options.getCrosshairSizeMm()) +
           (options.isShowLabels() ? " labels " : " no labels ") +
           options.getLabelColor().toString() + " " + std::to_string(options.getPartSpacingM());
}

TEST_F(SvgOptionPanelGolden, GivesTheGoldensOptionSetsBackBitForBit)
{
    // The three option sets of the SVG export goldens (manifest.json: "dialog", OpenRocket's
    // defaults, "crosshair" and "unlabelled"): what the panel is given comes back from options(),
    // every double bit for bit (SvgOptionsDialog.getExportOptions(), SvgOptionsDialog.java:
    // 169-182), also the crosshair's colour and size while its box is not ticked
    // (getCrosshairColor(), SVGOptionPanel.java:182-185) and after a commit of the fields nobody
    // edited.
    const Result<QtRocket::Test::GoldenSvgExportManifest>& manifest =
        QtRocket::Test::goldenSvgExportManifest();
    ASSERT_TRUE(manifest.has_value()) << manifest.error().message;
    ASSERT_EQ(manifest->options.size(), 3U);
    for (const QtRocket::Test::GoldenSvgOptionSet& set : manifest->options)
    {
        SCOPED_TRACE(set.name);
        ScriptedUserPrompts prompts;
        SvgOptionPanel      panel(set.options, prompts, nullptr);
        EXPECT_TRUE(panel.options() == set.options) << describe(panel.options());
        EXPECT_FALSE(panel.commitEdits());
        EXPECT_TRUE(panel.options() == set.options) << describe(panel.options());
        EXPECT_TRUE(prompts.prompts().empty());
    }
}

TEST_F(SvgOptionPanelTest, ATypedStrokeWidthIsClampedToItsBounds)
{
    // DoubleModel(this, "StrokeWidth", UNITS_STROKE_WIDTH, 0.001, 10) (SVGOptionPanel.java:69):
    // 0.001 to 10 mm.
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel panel(defaultOptions(), prompts, nullptr);
    EXPECT_EQ(panel.strokeWidth()->minimum(), 0.001);
    EXPECT_EQ(panel.strokeWidth()->maximum(), 10.0);
    typeAndCommit(panel.strokeWidthSpinner(), QStringLiteral("0.5"));
    EXPECT_EQ(panel.options().getStrokeWidthMm(), 0.5);
    typeAndCommit(panel.strokeWidthSpinner(), QStringLiteral("50"));
    EXPECT_EQ(panel.options().getStrokeWidthMm(), 10.0);
    EXPECT_EQ(panel.strokeWidthSpinner().text(), QStringLiteral("10"));
    typeAndCommit(panel.strokeWidthSpinner(), QStringLiteral("0.0001"));
    EXPECT_EQ(panel.options().getStrokeWidthMm(), 0.001);
    EXPECT_EQ(panel.strokeWidthSpinner().text(), QStringLiteral("0.001"));
    typeAndCommit(panel.strokeWidthSpinner(), QStringLiteral("-3"));
    EXPECT_EQ(panel.options().getStrokeWidthMm(), 0.001);
}

TEST_F(SvgOptionPanelTest, ATypedCrosshairSizeIsClampedToItsBounds)
{
    // DoubleModel(this, "CrosshairSize", UNITS_LENGTH, 0.0001, 0.1) (SVGOptionPanel.java:95): 0.1
    // mm to 100 mm, in metres. The field's unit is cm.
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel panel(defaultOptions().withDrawCrosshair(true), prompts, nullptr);
    EXPECT_EQ(panel.crosshairSize()->minimum(), 0.0001);
    EXPECT_EQ(panel.crosshairSize()->maximum(), 0.1);
    typeAndCommit(panel.crosshairSizeSpinner(), QStringLiteral("50"));
    EXPECT_EQ(panel.crosshairSize()->value(), 0.1);
    EXPECT_EQ(panel.options().getCrosshairSizeMm(), 100.0);
    EXPECT_EQ(panel.crosshairSizeSpinner().text(), QStringLiteral("10"));
    typeAndCommit(panel.crosshairSizeSpinner(), QStringLiteral("0.001"));
    EXPECT_EQ(panel.crosshairSize()->value(), 0.0001);
    EXPECT_EQ(panel.options().getCrosshairSizeMm(), 0.1);
    EXPECT_EQ(panel.crosshairSizeSpinner().text(), QStringLiteral("0.01"));
    typeAndCommit(panel.crosshairSizeSpinner(), QStringLiteral("-1"));
    EXPECT_EQ(panel.options().getCrosshairSizeMm(), 0.1);
}

TEST_F(SvgOptionPanelTest, ATypedPartSpacingIsClampedToItsBounds)
{
    // DoubleModel(this, "PartSpacing", UNITS_LENGTH, 0.0, 1.0) (SVGOptionPanel.java:141): 0 to 1
    // m. The field's unit is cm.
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel panel(defaultOptions(), prompts, nullptr);
    EXPECT_EQ(panel.partSpacing()->minimum(), 0.0);
    EXPECT_EQ(panel.partSpacing()->maximum(), 1.0);
    typeAndCommit(panel.spacingSpinner(), QStringLiteral("500"));
    EXPECT_EQ(panel.options().getPartSpacingM(), 1.0);
    EXPECT_EQ(panel.spacingSpinner().text(), QStringLiteral("100"));
    typeAndCommit(panel.spacingSpinner(), QStringLiteral("-5"));
    EXPECT_EQ(panel.options().getPartSpacingM(), 0.0);
    EXPECT_EQ(panel.spacingSpinner().text(), QStringLiteral("0"));
    typeAndCommit(panel.spacingSpinner(), QStringLiteral("2.5"));
    EXPECT_EQ(panel.options().getPartSpacingM(), 0.025);
}

TEST_F(SvgOptionPanelTest, TheCrosshairsColourAndSizeFollowItsBox)
{
    // updateCrosshairInputs() (SVGOptionPanel.java:241-258), called by the constructor (:108)
    // and by the box's action listener (:104-107): the colour's label and button, the size's
    // label, spinner and unit selector. Nothing else follows the box.
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel panel(defaultOptions(), prompts, nullptr);
    ASSERT_FALSE(panel.crosshairCheckbox().isChecked());
    EXPECT_EQ(crosshairInputsEnabled(panel), kNoCrosshairInput);
    EXPECT_EQ(labelInputsEnabled(panel), kBothLabelInputs);
    panel.crosshairCheckbox().click();
    EXPECT_TRUE(panel.options().isDrawCrosshair());
    EXPECT_EQ(crosshairInputsEnabled(panel), kAllCrosshairInputs);
    EXPECT_EQ(labelInputsEnabled(panel), kBothLabelInputs);
    panel.crosshairCheckbox().click();
    EXPECT_FALSE(panel.options().isDrawCrosshair());
    EXPECT_EQ(crosshairInputsEnabled(panel), kNoCrosshairInput);
    // The stroke's and the spacing's rows and the two boxes never go.
    for (const QWidget* const widget : std::vector<const QWidget*>{
             &panel.strokeColorLabel(), &panel.colorChooser(), &panel.strokeWidthLabel(),
             &panel.strokeWidthSpinner(), &panel.strokeWidthUnitSelector(),
             &panel.crosshairCheckbox(), &panel.showLabelsCheckbox(), &panel.spacingLabel(),
             &panel.spacingSpinner(), &panel.spacingUnitSelector()})
    {
        EXPECT_TRUE(widget->isEnabled()) << widget->objectName().toStdString();
    }

    // Ticked at first: enabled at first.
    const SvgOptionPanel ticked(defaultOptions().withDrawCrosshair(true), prompts, nullptr);
    EXPECT_EQ(crosshairInputsEnabled(ticked), kAllCrosshairInputs);
    // A change of the size's value or unit leaves a disabled field disabled.
    panel.crosshairSize()->setValue(0.005);
    EXPECT_EQ(crosshairInputsEnabled(panel), kNoCrosshairInput);
}

TEST_F(SvgOptionPanelTest, TheLabelsColourFollowsItsBox)
{
    // The box's action listener (SVGOptionPanel.java:127-131) and "Initial state" (:133-136):
    // the colour's label and button.
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel panel(defaultOptions(), prompts, nullptr);
    ASSERT_TRUE(panel.showLabelsCheckbox().isChecked());
    EXPECT_EQ(labelInputsEnabled(panel), kBothLabelInputs);
    panel.showLabelsCheckbox().click();
    EXPECT_FALSE(panel.options().isShowLabels());
    EXPECT_EQ(labelInputsEnabled(panel), kNoLabelInput);
    EXPECT_EQ(crosshairInputsEnabled(panel), kNoCrosshairInput);
    panel.showLabelsCheckbox().click();
    EXPECT_TRUE(panel.options().isShowLabels());
    EXPECT_EQ(labelInputsEnabled(panel), kBothLabelInputs);

    // Not ticked at first: disabled at first, and the colour is given all the same
    // (getLabelColor(), :231-233).
    const SvgOptionPanel unticked(
        defaultOptions().withShowLabels(false).withLabelColor(Color{1, 2, 3}), prompts, nullptr);
    EXPECT_EQ(labelInputsEnabled(unticked), kNoLabelInput);
    EXPECT_EQ(unticked.options().getLabelColor(), (Color{1, 2, 3}));
}

TEST_F(SvgOptionPanelTest, TheCrosshairSizeIsShownInMetresAndGivenInMillimetres)
{
    // The preference is in mm and the model in m: getCrosshairSize() gives crosshairSize / 1000.0
    // and setCrosshairSize() takes size * 1000.0 (SVGOptionPanel.java:193-203); the constructor's
    // crosshairSizeModel.setValue(crosshairSize / 1000.0) (:96) runs the value through both.
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel panel(defaultOptions().withCrosshairSize(0.3), prompts, nullptr);
    EXPECT_EQ(panel.crosshairSize()->value(), 0.3 / 1000.0);
    EXPECT_EQ(panel.options().getCrosshairSizeMm(), (0.3 / 1000.0) * 1000.0);
    // 0.3 mm comes back as 0.3.
    EXPECT_EQ(panel.options().getCrosshairSizeMm(), 0.3);
    // 0.03 cm.
    EXPECT_EQ(panel.crosshairSizeSpinner().text(), QStringLiteral("0.03"));
    // A typed 0.7 cm is 0.007 m, given as its m * 1000.0.
    panel.crosshairCheckbox().click();
    typeAndCommit(panel.crosshairSizeSpinner(), QStringLiteral("0.7"));
    EXPECT_EQ(panel.options().getCrosshairSizeMm(), panel.crosshairSize()->value() * 1000.0);
    EXPECT_NEAR(panel.options().getCrosshairSizeMm(), 7.0, 1e-12);
}

TEST_F(SvgOptionPanelTest, AStoredCrosshairSizeOutsideItsBoundsIsClamped)
{
    // crosshairSizeModel.setValue(crosshairSize / 1000.0) (SVGOptionPanel.java:96):
    // DoubleModel.setValue() clamps to 0.0001 and 0.1 m before it calls setCrosshairSize(), and
    // SvgOptionsDialog.setFromPreferences() leaves the size alone (SvgOptionsDialog.java:207).
    // The probe of OpenRocket's panel: a stored 200 mm gives 100.0, a stored 0.01 mm gives 0.1.
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel large(defaultOptions().withCrosshairSize(200.0), prompts, nullptr);
    EXPECT_EQ(large.options().getCrosshairSizeMm(), 100.0);
    EXPECT_EQ(large.crosshairSize()->value(), 0.1);
    EXPECT_EQ(large.crosshairSizeSpinner().text(), QStringLiteral("10"));
    const SvgOptionPanel small(defaultOptions().withCrosshairSize(0.01), prompts, nullptr);
    EXPECT_EQ(small.options().getCrosshairSizeMm(), 0.1);
    EXPECT_EQ(small.crosshairSize()->value(), 0.0001);
    EXPECT_EQ(small.crosshairSizeSpinner().text(), QStringLiteral("0.01"));
}

TEST_F(SvgOptionPanelTest, AStoredPartSpacingOutsideItsBoundsIsClamped)
{
    // spacingModel.setValue(partSpacing) (SVGOptionPanel.java:142): clamped to 0 and 1 m. The
    // probe of OpenRocket's panel: a stored 2 m gives 1.0, a stored -1 m gives 0.0.
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel large(defaultOptions().withPartSpacing(2.0), prompts, nullptr);
    EXPECT_EQ(large.options().getPartSpacingM(), 1.0);
    EXPECT_EQ(large.spacingSpinner().text(), QStringLiteral("100"));
    const SvgOptionPanel negative(defaultOptions().withPartSpacing(-1.0), prompts, nullptr);
    EXPECT_EQ(negative.options().getPartSpacingM(), 0.0);
    EXPECT_EQ(negative.spacingSpinner().text(), QStringLiteral("0"));
}

TEST_F(SvgOptionPanelTest, AStoredStrokeWidthOutsideItsBoundsIsShownAndGivenAsItIs)
{
    // The constructor's dm.setValue(prefs.getSVGStrokeWidth()) clamps (SVGOptionPanel.java:70),
    // but SvgOptionsDialog.setFromPreferences() then sets the field past the model
    // (setStrokeWidth(), SvgOptionsDialog.java:202 and SVGOptionPanel.java:164-166): the export
    // takes the stored value. OpenRocket's dialog (SvgOptionsDialogPins.h, the cases outside the
    // bounds): a stored 20 mm gives getStrokeWidth() 20.0 beside the spinner's text "10", a stored
    // 0.0001 mm gives 0.0001 beside "0.001". QtRocket's field shows the value the export takes (a
    // deviation, said at SvgOptionPanel).
    ScriptedUserPrompts prompts;
    SvgOptionPanel      large(defaultOptions().withStrokeWidth(20.0), prompts, nullptr);
    EXPECT_EQ(large.options().getStrokeWidthMm(), 20.0);
    EXPECT_EQ(large.strokeWidthSpinner().text(), QStringLiteral("20"));
    // A commit of the field nobody edited keeps it.
    EXPECT_FALSE(large.commitEdits());
    EXPECT_EQ(large.options().getStrokeWidthMm(), 20.0);
    // The first edit meets the bounds.
    typeAndCommit(large.strokeWidthSpinner(), QStringLiteral("15"));
    EXPECT_EQ(large.options().getStrokeWidthMm(), 10.0);
    EXPECT_EQ(large.strokeWidthSpinner().text(), QStringLiteral("10"));

    const SvgOptionPanel small(defaultOptions().withStrokeWidth(0.0001), prompts, nullptr);
    EXPECT_EQ(small.options().getStrokeWidthMm(), 0.0001);
    EXPECT_EQ(small.strokeWidth()->value(), 0.0001);
    // As the unit writes so small a number (Unit::toString()).
    EXPECT_EQ(small.strokeWidthSpinner().text(), QStringLiteral("0"));
}

TEST_F(SvgOptionPanelTest, AColourIsChosenThroughThePrompts)
{
    // ColorChooserButton (SVGOptionPanel.java:61, :87 and :122): a click asks for a colour, which
    // the getters then give (getStrokeColor(), getCrosshairColor(), getLabelColor()).
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel panel(defaultOptions().withDrawCrosshair(true), prompts, nullptr);
    prompts.answerColor(QColor(10, 20, 30));
    panel.colorChooser().click();
    prompts.answerColor(QColor(40, 50, 60));
    panel.crosshairColorChooser().click();
    prompts.answerColor(QColor(70, 80, 90));
    panel.labelColorChooser().click();
    const SvgExportOptions chosen = panel.options();
    EXPECT_EQ(chosen.getStrokeColor(), (Color{10, 20, 30}));
    EXPECT_EQ(chosen.getCrosshairColor(), (Color{40, 50, 60}));
    EXPECT_EQ(chosen.getLabelColor(), (Color{70, 80, 90}));
    // Each question starts at the colour its button shows.
    ASSERT_EQ(prompts.colorQuestions().size(), 3U);
    EXPECT_EQ(prompts.colorQuestions()[0].initial, QColor(0, 0, 0));
    EXPECT_EQ(prompts.colorQuestions()[1].initial, QColor(128, 128, 128));
    EXPECT_EQ(prompts.colorQuestions()[2].initial, QColor(0, 0, 0));
    EXPECT_EQ(panel.colorChooser().selectedColor(), QColor(10, 20, 30));

    // Cancel keeps the colour.
    prompts.answerColor(std::nullopt);
    panel.colorChooser().click();
    EXPECT_EQ(panel.options().getStrokeColor(), (Color{10, 20, 30}));
    // The other values are as they were.
    EXPECT_TRUE(panel.options() == defaultOptions()
                                       .withDrawCrosshair(true)
                                       .withStrokeColor(Color{10, 20, 30})
                                       .withCrosshairColor(Color{40, 50, 60})
                                       .withLabelColor(Color{70, 80, 90}));
}

TEST_F(SvgOptionPanelTest, NoButtonOfThePanelIsADefaultButton)
{
    // Java's ColorChooserButtons are no default buttons of the dialog (JRootPane has none):
    // Return in a field presses nothing. In a dialog, where a QPushButton is an auto-default
    // button unless it is told otherwise.
    ScriptedUserPrompts prompts;
    QDialog             dialog;
    // After the dialog, so that they go before it does.
    const SvgOptionPanel panel(defaultOptions(), prompts, &dialog);
    const QPushButton    plain(&dialog);
    ASSERT_TRUE(plain.autoDefault());
    EXPECT_FALSE(panel.colorChooser().autoDefault());
    EXPECT_FALSE(panel.colorChooser().isDefault());
    EXPECT_FALSE(panel.crosshairColorChooser().autoDefault());
    EXPECT_FALSE(panel.crosshairColorChooser().isDefault());
    EXPECT_FALSE(panel.labelColorChooser().autoDefault());
    EXPECT_FALSE(panel.labelColorChooser().isDefault());
}

TEST_F(SvgOptionPanelTest, CommitEditsTakesATextStillBeingTyped)
{
    // Java's OK takes the focus, which commits the spinner being edited; a button that takes no
    // focus (macOS) leaves the text pending, so the dialog commits it.
    ScriptedUserPrompts prompts;
    SvgOptionPanel      panel(defaultOptions().withDrawCrosshair(true), prompts, nullptr);
    typeOver(panel.strokeWidthSpinner(), QStringLiteral("0.5"));
    typeOver(panel.crosshairSizeSpinner(), QStringLiteral("0.5"));
    typeOver(panel.spacingSpinner(), QStringLiteral("3"));
    // Typed, not committed.
    EXPECT_TRUE(panel.options() == defaultOptions().withDrawCrosshair(true));
    EXPECT_TRUE(panel.commitEdits());
    const SvgExportOptions committed = panel.options();
    EXPECT_EQ(committed.getStrokeWidthMm(), 0.5);
    EXPECT_EQ(committed.getCrosshairSizeMm(), 0.005 * 1000.0);
    EXPECT_EQ(committed.getPartSpacingM(), 0.03);
    // Nothing more to commit.
    EXPECT_FALSE(panel.commitEdits());
    // A typed value outside the bounds is clamped by the commit as by Return.
    typeOver(panel.strokeWidthSpinner(), QStringLiteral("99"));
    EXPECT_TRUE(panel.commitEdits());
    EXPECT_EQ(panel.options().getStrokeWidthMm(), 10.0);
}

TEST_F(SvgOptionPanelTest, AUnitChosenShowsTheValueInItAndKeepsTheValue)
{
    // UnitSelector(dm) (SVGOptionPanel.java:75, :100 and :146): the stroke width's units are
    // UNITS_STROKE_WIDTH's (mm and others), the two lengths' UNITS_LENGTH's.
    ScriptedUserPrompts  prompts;
    const SvgOptionPanel panel(defaultOptions(), prompts, nullptr);
    EXPECT_EQ(&panel.strokeWidth()->getUnitGroup(), &unitGroup(UnitGroupId::STROKE_WIDTH));
    EXPECT_EQ(&panel.crosshairSize()->getUnitGroup(), &unitGroup(UnitGroupId::LENGTH));
    EXPECT_EQ(&panel.partSpacing()->getUnitGroup(), &unitGroup(UnitGroupId::LENGTH));
    const Unit* const millimetres = unitGroup(UnitGroupId::LENGTH).findApproximate("mm");
    ASSERT_NE(millimetres, nullptr);
    panel.partSpacing()->setCurrentUnit(*millimetres);
    EXPECT_EQ(panel.spacingSpinner().text(), QStringLiteral("10"));
    EXPECT_EQ(panel.options().getPartSpacingM(), 0.01);
}

}  // namespace

}  // namespace QtRocket::Gui

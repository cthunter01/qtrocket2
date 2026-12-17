// The custom expressions dialog's panel (OpenRocket's CustomExpressionPanel, which has no JUnit
// test), in a design window over the test services: its rows and buttons as Java's code makes
// them, each edit through the document's entry points (one change event, the window marked
// modified), Delete, Up and Down on the first equal expression as in Java, the rows following the
// document, and Import (OpenRocket bug 154: the expressions the design holds skipped, and a load
// failure shown as File > Open shows it). The symbols are this file's own (qtrPanel...), so that
// the flight data types the rows register meet no other test's.

#include "QtRocket/gui/dialogs/customexpression/CustomExpressionPanel.h"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
#include <QCoreApplication>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMargins>
#include <QObject>
#include <QPalette>
#include <QPushButton>
#include <QScrollArea>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionBuilderDialog.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/unit/UnitGroup.h"
#include "ScopedApplicationPalette.h"
#include "ScriptedUserPrompts.h"
#include "TestPaths.h"
#include "TestTempDir.h"
#include "dialogs/customexpression/CustomExpressionDialogTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using CustomExpressionPanelTest = Gui::Test::GuiTest;
using Gui::Test::CustomExpressionsWindow;
using PromptKind = Gui::Test::ScriptedUserPrompts::Kind;

/// This file's expressions, each symbol always with the same name and unit.
[[nodiscard]] CustomExpression doubledAltitude()
{
    return {"Panel doubled", "qtrPanelTwiceH", "m", "h*2"};
}

[[nodiscard]] CustomExpression scaledMass()
{
    return {"Panel mass", "qtrPanelMass", "kg", "m*1"};
}

[[nodiscard]] CustomExpression totalSpeed()
{
    return {"Panel speed", "qtrPanelSpeed", "m/s", "Vt"};
}

/// An expression whose name is wider than the 200 pixels of a row's name.
[[nodiscard]] CustomExpression longNamed()
{
    return {"Panel altitude with a name much wider than the room a row gives a name",
            "qtrPanelLongName", "m", "h"};
}

/// A width of the rows' panel wider than any row.
constexpr int kWideRowsPanel = 1600;

/// Lays out @p widget's layout, @p widget unshown (a hidden widget's child layouts lay out only
/// when shown).
void layOutUnshown(const QWidget& widget)
{
    QLayout* const layout = widget.layout();
    ASSERT_NE(layout, nullptr) << widget.objectName().toStdString();
    layout->invalidate();
    layout->activate();
}

/// Lays out the rows of @p panel, unshown, in a rows' panel @p width pixels wide.
void layOutRows(const CustomExpressionPanel& panel, int width)
{
    QWidget& rows = panel.expressionSelectorPanel();
    rows.resize(width, rows.sizeHint().height());
    layOutUnshown(rows);
    for (std::size_t index = 0; index < panel.rowCount(); ++index)
    {
        layOutUnshown(*panel.row(index).panel);
    }
}

/// Whether the row @p index of @p panel, laid out by layOutRows(), stands at its preferred width
/// at the left of the rows' panel, its name, symbol and unit selector at Java's preferred widths,
/// and its buttons right after its units, where the first row's are.
[[nodiscard]] testing::AssertionResult standsAsTheFirstRow(const CustomExpressionPanel& panel,
                                                           std::size_t                  index)
{
    const CustomExpressionPanel::Row& row   = panel.row(index);
    const CustomExpressionPanel::Row& first = panel.row(0);
    const QWidget&                    rows  = panel.expressionSelectorPanel();
    const int                         left  = rows.layout()->contentsMargins().left();
    if (row.panel->x() != left || row.panel->width() != row.panel->sizeHint().width() ||
        row.panel->width() >= rows.width() - left)
    {
        return testing::AssertionFailure()
               << "row " << index << " at x " << row.panel->x() << ", " << row.panel->width()
               << " wide (preferred " << row.panel->sizeHint().width() << ") in " << rows.width();
    }
    if (row.name->width() != CustomExpressionPanel::kNameWidth ||
        row.symbol->width() != CustomExpressionPanel::kSymbolWidth ||
        row.unitSelector->width() != CustomExpressionPanel::kUnitWidth)
    {
        return testing::AssertionFailure()
               << "row " << index << ": name " << row.name->width() << ", symbol "
               << row.symbol->width() << ", units " << row.unitSelector->width();
    }
    if (row.panel->width() != first.panel->width() || row.upButton->x() != first.upButton->x() ||
        row.editButton->x() != first.editButton->x() ||
        row.upButton->x() <= row.unitSelector->geometry().right())
    {
        return testing::AssertionFailure()
               << "row " << index << "'s buttons at " << row.upButton->x() << " and "
               << row.editButton->x() << ", the first row's at " << first.upButton->x() << " and "
               << first.editButton->x();
    }
    return testing::AssertionSuccess();
}

/// A design window with @p expressions (a design file's, the design saved).
[[nodiscard]] std::unique_ptr<CustomExpressionsWindow> windowWith(
    const std::vector<CustomExpression>& expressions)
{
    return std::make_unique<CustomExpressionsWindow>(Gui::Test::designWithExpressions(expressions));
}

/// The names of @p expressions, in order.
[[nodiscard]] std::vector<std::string> namesOf(const std::vector<CustomExpression>& expressions)
{
    std::vector<std::string> names;
    names.reserve(expressions.size());
    for (const CustomExpression& expression : expressions)
    {
        names.push_back(expression.getName());
    }
    return names;
}

/// The names of the design's expressions, in order.
[[nodiscard]] std::vector<std::string> designNames(const CustomExpressionsWindow& design)
{
    return namesOf(design.document().getCustomExpressions());
}

/// The names the rows of @p panel show (their labels' texts, trimmed), in order.
[[nodiscard]] std::vector<std::string> rowNames(const CustomExpressionPanel& panel)
{
    std::vector<std::string> names;
    names.reserve(panel.rowCount());
    for (std::size_t index = 0; index < panel.rowCount(); ++index)
    {
        names.push_back(QtStrings::toUtf8(panel.row(index).name->text().trimmed()));
    }
    return names;
}

/// Whether the design changed once and is marked so in its window (OpenRocket bug 151's fix: an
/// edit of the expressions is a change of the document), and the rows show its expressions.
[[nodiscard]] testing::AssertionResult changedOnce(const CustomExpressionsWindow& design)
{
    if (design.events() != 1)
    {
        return testing::AssertionFailure() << design.events() << " change events, not 1";
    }
    if (design.document().isSaved() || !design.window()->isWindowModified())
    {
        return testing::AssertionFailure() << "the design is not marked modified";
    }
    if (rowNames(design.panel()) != designNames(design))
    {
        return testing::AssertionFailure() << "the rows do not show the design's expressions";
    }
    return testing::AssertionSuccess();
}

/// Whether the design did not change (no event, still saved).
[[nodiscard]] testing::AssertionResult unchanged(const CustomExpressionsWindow& design)
{
    if (design.events() != 0 || !design.document().isSaved() || design.window()->isWindowModified())
    {
        return testing::AssertionFailure()
               << design.events() << " change events, saved " << design.document().isSaved();
    }
    return testing::AssertionSuccess();
}

/// The builder shown, @p shown: a new expression typed in, then OK.
void buildAndAccept(QWidget& shown)
{
    auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
    ASSERT_NE(builder, nullptr) << "not the builder: " << shown.metaObject()->className();
    EXPECT_FALSE(builder->isEditing());
    builder->nameField().setText(QStringLiteral("Panel new"));
    builder->symbolField().setText(QStringLiteral("qtrPanelNew"));
    builder->unitField().setText(QStringLiteral("m"));
    builder->expressionField().setText(QStringLiteral("h+1"));
    ASSERT_TRUE(builder->okButton().isEnabled());
    builder->okButton().click();
}

/// The builder shown, @p shown: a new expression typed in, then Cancel.
void buildAndCancel(QWidget& shown)
{
    auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
    ASSERT_NE(builder, nullptr);
    builder->nameField().setText(QStringLiteral("Panel cancelled"));
    builder->cancelButton().click();
}

/// The builder of an existing expression shown, @p shown: renamed, then OK.
void renameAndAccept(QWidget& shown)
{
    auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
    ASSERT_NE(builder, nullptr);
    EXPECT_TRUE(builder->isEditing());
    EXPECT_EQ(builder->nameField().text(), QStringLiteral("Panel edited"));
    builder->nameField().setText(QStringLiteral("Panel edited renamed"));
    ASSERT_TRUE(builder->okButton().isEnabled());
    builder->okButton().click();
}

/// The builder of an existing expression shown, @p shown: renamed, then Cancel.
void renameAndCancel(QWidget& shown)
{
    auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
    ASSERT_NE(builder, nullptr);
    builder->nameField().setText(QStringLiteral("Panel edited cancelled"));
    builder->cancelButton().click();
}

/// Closes the window of @p design (its dialog with it, and a builder or chooser open over it): a
/// question's action, or a builder's (given the builder).
class CloseTheWindow
{
public:
    explicit CloseTheWindow(CustomExpressionsWindow& design) noexcept : m_design(&design) { }

    void operator()() const { m_design->closeWindow(); }
    void operator()(QWidget& /*shown*/) const { m_design->closeWindow(); }

private:
    CustomExpressionsWindow* m_design;
};

/// The expression the design's window gets through the builder of New expression, as @p action
/// answers it.
void clickNewExpression(const CustomExpressionsWindow&            design,
                        const Gui::Test::NextModalDialog::Action& action)
{
    const Gui::Test::NextModalDialog builder(action);
    design.panel().newExpressionButton().click();
    EXPECT_TRUE(builder.acted());
}

/// The row @p row's Edit, the builder answered as @p action does.
void clickEdit(const CustomExpressionsWindow& design, std::size_t row,
               const Gui::Test::NextModalDialog::Action& action)
{
    const Gui::Test::NextModalDialog builder(action);
    design.panel().row(row).editButton->click();
    EXPECT_TRUE(builder.acted());
}

/// The design file tests/data/cli/custom-expressions.ork, with three expressions.
[[nodiscard]] std::filesystem::path expressionsFile()
{
    return QtRocket::Test::testDataDir() / "cli" / "custom-expressions.ork";
}

/// The chooser's answer of @p file, the chooser ending in its folder.
[[nodiscard]] UserPrompts::OpenFileAnswer chosenFile(const std::filesystem::path& file)
{
    return {.files = {file}, .directory = file.parent_path()};
}

/// Import of @p file, chosen in the file chooser.
void importFile(CustomExpressionsWindow& design, const std::filesystem::path& file)
{
    design.prompts().answerOpenFiles(chosenFile(file));
    design.panel().importButton().click();
}

/// The names of the expressions of custom-expressions.ork, in order.
[[nodiscard]] std::vector<std::string> fileNames()
{
    return {"Altitude doubled", "Highest altitude so far", "Unparsable"};
}

/// Prompts that close the design's window while the file to import is asked for (a window's
/// event in the chooser's event loop), then answer as the test's script says.
class ClosingDuringTheChoice final : public Gui::Test::ForwardingUserPrompts
{
public:
    ClosingDuringTheChoice(UserPrompts& delegate, std::function<void()> close)
      : ForwardingUserPrompts(delegate), m_close(std::move(close))
    {
    }

    [[nodiscard]] std::optional<OpenFileAnswer> askOpenFiles(
        QWidget* parent, const OpenFileRequest& request) override
    {
        if (m_close)
        {
            std::exchange(m_close, {})();
        }
        return delegate().askOpenFiles(parent, request);
    }

private:
    std::function<void()> m_close;
};

// ------------------------------------------------------------------------------- the rows

TEST_F(CustomExpressionPanelTest, TheRowsAreOpenRockets)
{
    const auto                   design = windowWith({doubledAltitude(), scaledMass()});
    const CustomExpressionPanel& panel  = design->panel();
    ASSERT_EQ(panel.rowCount(), 2U);
    const CustomExpressionPanel::Row& first = panel.row(0);
    EXPECT_EQ(first.nameLabel->text(), QStringLiteral("Name :"));
    EXPECT_EQ(first.name->text(), QStringLiteral(" Panel doubled "));
    EXPECT_EQ(first.symbolLabel->text(), QStringLiteral("Symbol :"));
    EXPECT_EQ(first.symbol->text(), QStringLiteral(" qtrPanelTwiceH "));
    EXPECT_EQ(first.unitLabel->text(), QStringLiteral("Units :"));
    EXPECT_EQ(first.name->objectName(), QStringLiteral("name"));
    EXPECT_EQ(first.symbol->objectName(), QStringLiteral("symbol"));
    EXPECT_EQ(first.unitSelector->objectName(), QStringLiteral("unitSelector"));
    EXPECT_EQ(first.upButton->toolTip(), QStringLiteral("Move expression up in calculation order"));
    EXPECT_EQ(first.downButton->toolTip(),
              QStringLiteral("Move expression down in calculation order"));
    EXPECT_EQ(first.editButton->toolTip(), QStringLiteral("Edit this expression"));
    EXPECT_EQ(first.deleteButton->toolTip(), QStringLiteral("Delete this expression"));
    // Up hidden on the first row, Down on the last; both keep their room.
    EXPECT_TRUE(first.upButton->isHidden());
    EXPECT_FALSE(first.downButton->isHidden());
    EXPECT_TRUE(first.upButton->sizePolicy().retainSizeWhenHidden());
    EXPECT_FALSE(panel.row(1).upButton->isHidden());
    EXPECT_TRUE(panel.row(1).downButton->isHidden());
    EXPECT_EQ(panel.row(1).name->text(), QStringLiteral(" Panel mass "));
}

TEST_F(CustomExpressionPanelTest, TheButtonsAndTheScrollAreaAreOpenRockets)
{
    const auto                   design = windowWith({});
    const CustomExpressionPanel& panel  = design->panel();
    EXPECT_EQ(panel.rowCount(), 0U);
    EXPECT_EQ(panel.expressionSelectorPanel().toolTip(),
              QStringLiteral("Expressions will be calculated in the order shown."));
    EXPECT_EQ(panel.scrollArea().minimumWidth(), CustomExpressionPanel::kScrollMinimumWidth);
    EXPECT_EQ(panel.scrollArea().minimumHeight(), CustomExpressionPanel::kScrollMinimumHeight);
    EXPECT_EQ(panel.newExpressionButton().text(), QStringLiteral("New expression"));
    EXPECT_EQ(panel.newExpressionButton().toolTip(), QStringLiteral("Add a new custom expression"));
    EXPECT_EQ(panel.importButton().text(), QStringLiteral("Import"));
    EXPECT_EQ(panel.importButton().toolTip(),
              QStringLiteral("Import custom expressions from another .ork file"));
    EXPECT_EQ(panel.closeButton().text(), QStringLiteral("Close"));
    EXPECT_EQ(panel.closeButton().minimumWidth(), CustomExpressionPanel::kButtonWidth);
    EXPECT_EQ(panel.closeButton().maximumWidth(), CustomExpressionPanel::kButtonMaximumWidth);
    // No default button: Enter clicks none.
    EXPECT_FALSE(panel.newExpressionButton().autoDefault());
    EXPECT_FALSE(panel.importButton().autoDefault());
    EXPECT_FALSE(panel.closeButton().autoDefault());
}

TEST_F(CustomExpressionPanelTest, TheUnitsSelectorIsTheTypesAndChangesNothing)
{
    // Java: new UnitSelector(expression.getType().getUnitGroup()), whose choice nobody hears.
    const auto             design     = windowWith({doubledAltitude()});
    const CustomExpression expression = doubledAltitude();
    const FlightDataType&  type       = expression.getType();
    UnitSelector&          selector   = *design->panel().row(0).unitSelector;
    EXPECT_EQ(&selector.getUnitGroup(), &type.getUnitGroup());
    ASSERT_GT(selector.getUnitGroup().getUnitCount(), 1);
    selector.setSelectedUnit(selector.getUnitGroup().getUnit(1));
    EXPECT_EQ(design->document().getCustomExpressions(), std::vector{doubledAltitude()});
    EXPECT_TRUE(unchanged(*design));
}

TEST_F(CustomExpressionPanelTest, TheRowsStandAtJavasPreferredWidthsWithTheirButtonsInLine)
{
    // Java: each row added with "wrap" alone to a MigLayout without "fill", which neither
    // stretches a row nor grows anything in it: every row at its preferred width at the left,
    // its name 200 pixels wide whatever its text ("width 200:200:400"), its symbol and units 50
    // (":50:200", ":50:100"), so the buttons of every row stand in line after the units.
    const auto design                  = windowWith({doubledAltitude(), longNamed(), scaledMass()});
    const CustomExpressionPanel& panel = design->panel();
    ASSERT_EQ(panel.rowCount(), 3U);
    layOutRows(panel, kWideRowsPanel);
    EXPECT_TRUE(standsAsTheFirstRow(panel, 0));
    EXPECT_TRUE(standsAsTheFirstRow(panel, 1));
    EXPECT_TRUE(standsAsTheFirstRow(panel, 2));
}

TEST_F(CustomExpressionPanelTest, TheNamesAndSymbolsHaveTheThemesBackground)
{
    // Java: UITheme's BACKGROUND, set again at a theme change.
    const auto    design = windowWith({doubledAltitude()});
    const QLabel& name   = *design->panel().row(0).name;
    EXPECT_TRUE(name.autoFillBackground());
    EXPECT_EQ(name.palette().color(QPalette::Window),
              ThemeColors::color(ThemeColors::Key::BACKGROUND, design->panel().palette()));
    const Gui::Test::ScopedApplicationPalette dark(Gui::Test::ScopedApplicationPalette::dark());
    QCoreApplication::sendPostedEvents();
    EXPECT_EQ(design->panel().row(0).symbol->palette().color(QPalette::Window),
              ThemeColors::themeColor(ThemeColors::Key::BACKGROUND, ThemeColors::Theme::DARK));
}

TEST_F(CustomExpressionPanelTest, TheRowsFollowTheDocumentsExpressions)
{
    // Java's rows are made again after the panel's own buttons only; here at every change of the
    // list, whoever makes it, and not at other changes of the design.
    const auto     design = windowWith({doubledAltitude()});
    const QWidget* before = design->panel().row(0).panel;
    design->document().getRocket().setName("Renamed");
    EXPECT_EQ(design->panel().row(0).panel, before);
    design->document().setCustomExpressions({totalSpeed(), doubledAltitude()});
    EXPECT_EQ(rowNames(design->panel()),
              (std::vector<std::string>{"Panel speed", "Panel doubled"}));
    EXPECT_NE(design->panel().row(0).panel, before);
}

// ------------------------------------------------------------------------------ the edits

TEST_F(CustomExpressionPanelTest, NewExpressionAppendsWhatTheBuilderBuilds)
{
    const auto design = windowWith({doubledAltitude()});
    clickNewExpression(*design, &buildAndAccept);
    EXPECT_EQ(designNames(*design), (std::vector<std::string>{"Panel doubled", "Panel new"}));
    EXPECT_EQ(design->document().getCustomExpressions().back(),
              CustomExpression("Panel new", "qtrPanelNew", "m", "h+1"));
    EXPECT_TRUE(changedOnce(*design));
}

TEST_F(CustomExpressionPanelTest, TheBuildersCancelAddsNothing)
{
    const auto design = windowWith({doubledAltitude()});
    clickNewExpression(*design, &buildAndCancel);
    EXPECT_EQ(designNames(*design), std::vector<std::string>{"Panel doubled"});
    EXPECT_TRUE(unchanged(*design));
}

TEST_F(CustomExpressionPanelTest, EditPutsTheEditedCopyInItsPlace)
{
    // Java's builder edits the row's own expression; here its copy takes the expression's place.
    const auto design =
        windowWith({CustomExpression("Panel edited", "qtrPanelEdited", "m", "h*3"), scaledMass()});
    clickEdit(*design, 0, &renameAndCancel);
    EXPECT_TRUE(unchanged(*design));
    clickEdit(*design, 0, &renameAndAccept);
    EXPECT_EQ(designNames(*design),
              (std::vector<std::string>{"Panel edited renamed", "Panel mass"}));
    EXPECT_EQ(design->document().getCustomExpressions().front(),
              CustomExpression("Panel edited renamed", "qtrPanelEdited", "m", "h*3"));
    EXPECT_TRUE(changedOnce(*design));
}

TEST_F(CustomExpressionPanelTest, DeleteRemovesTheRowsExpressionWithoutAQuestion)
{
    const auto design = windowWith({doubledAltitude(), scaledMass(), totalSpeed()});
    design->panel().row(1).deleteButton->click();
    EXPECT_EQ(designNames(*design), (std::vector<std::string>{"Panel doubled", "Panel speed"}));
    EXPECT_TRUE(changedOnce(*design));
    EXPECT_TRUE(design->prompts().prompts().empty());
}

TEST_F(CustomExpressionPanelTest, UpAndDownSwapTheExpressionWithItsNeighbour)
{
    const auto design = windowWith({doubledAltitude(), scaledMass(), totalSpeed()});
    design->panel().row(2).upButton->click();
    EXPECT_EQ(designNames(*design),
              (std::vector<std::string>{"Panel doubled", "Panel speed", "Panel mass"}));
    EXPECT_TRUE(changedOnce(*design));
    design->panel().row(0).downButton->click();
    EXPECT_EQ(designNames(*design),
              (std::vector<std::string>{"Panel speed", "Panel doubled", "Panel mass"}));
    EXPECT_EQ(design->events(), 2);
    // At an end of the list: nothing (the button is hidden there).
    design->panel().row(0).upButton->click();
    design->panel().moveExpression(2, 1);
    EXPECT_EQ(design->events(), 2);
}

TEST_F(CustomExpressionPanelTest, DeleteUpAndDownActOnTheFirstEqualExpressionAsOpenRockets)
{
    // Java's deleteExpression() and moveExpression() find the row's expression by equals() (the
    // four texts): of two equal expressions, which only a design file can hold, the first.
    const auto design =
        windowWith({scaledMass(), doubledAltitude(), totalSpeed(), doubledAltitude()});
    // Up of the last row moves the second (Java's indexOf()).
    design->panel().row(3).upButton->click();
    EXPECT_EQ(designNames(*design), (std::vector<std::string>{"Panel doubled", "Panel mass",
                                                              "Panel speed", "Panel doubled"}));
    // Delete of the last row removes the first (Java's List.remove(Object)).
    design->panel().row(3).deleteButton->click();
    EXPECT_EQ(designNames(*design),
              (std::vector<std::string>{"Panel mass", "Panel speed", "Panel doubled"}));
    EXPECT_EQ(design->events(), 2);
}

TEST_F(CustomExpressionPanelTest, AWindowClosedWhileTheBuilderIsOpenChangesNothing)
{
    // The panel goes with its window during the builder's event loop: nothing more happens.
    const auto design = windowWith({doubledAltitude()});
    clickNewExpression(*design, CloseTheWindow(*design));
    EXPECT_EQ(design->window(), nullptr);
    EXPECT_EQ(design->dialog(), nullptr);
    EXPECT_EQ(design->events(), 0);
    EXPECT_EQ(designNames(*design), std::vector<std::string>{"Panel doubled"});
}

// ------------------------------------------------------------------------------- Import

TEST_F(CustomExpressionPanelTest, ImportAddsCopiesOfTheExpressionsOfAnotherDesign)
{
    const auto design = windowWith({doubledAltitude()});
    importFile(*design, expressionsFile());
    // Java's chooser: one file, "Openrocket file" (*.ork) alone, the platform's title, the
    // chooser's default directory for a design without a file.
    ASSERT_EQ(design->prompts().openFileRequests().size(), 1U);
    const UserPrompts::OpenFileRequest& request = design->prompts().openFileRequests().front();
    EXPECT_EQ(request.nameFilters, QStringList{QStringLiteral("Openrocket file (*.ork)")});
    EXPECT_TRUE(request.title.isEmpty());
    EXPECT_TRUE(request.directory.empty());
    EXPECT_FALSE(request.multipleFiles);
    EXPECT_EQ(request.selection, UserPrompts::OpenFileSelection::FILES);
    EXPECT_EQ(designNames(*design),
              (std::vector<std::string>{"Panel doubled", "Altitude doubled",
                                        "Highest altitude so far", "Unparsable"}));
    EXPECT_TRUE(changedOnce(*design));
    // The chooser's folder becomes the default directory; the load's warnings are not shown.
    EXPECT_EQ(design->services().preferences().getDefaultDirectory(),
              std::optional(expressionsFile().parent_path()));
    EXPECT_EQ(design->prompts().prompts().size(), 1U);
}

TEST_F(CustomExpressionPanelTest, ImportStartsInTheDesignsFolder)
{
    const auto                  design = windowWith({});
    const std::filesystem::path file   = design->directory().resolve("design.ork");
    design->document().setFile(file);
    design->prompts().answerOpenFiles(std::nullopt);
    design->panel().importButton().click();
    ASSERT_EQ(design->prompts().openFileRequests().size(), 1U);
    EXPECT_EQ(design->prompts().openFileRequests().front().directory, file.parent_path());
    // Cancelled: nothing imported, and the default directory stays.
    EXPECT_TRUE(design->document().getCustomExpressions().empty());
    EXPECT_EQ(design->services().preferences().getDefaultDirectory(), std::nullopt);
}

TEST_F(CustomExpressionPanelTest, ImportSkipsTheExpressionsTheDesignHolds)
{
    // OpenRocket bug 154, its core part: Java adds every expression of the other design again.
    const auto design =
        windowWith({CustomExpression("Altitude doubled", "qtrCliTwiceH", "m", "h*2")});
    importFile(*design, expressionsFile());
    EXPECT_EQ(designNames(*design), fileNames());
    EXPECT_TRUE(changedOnce(*design));
    importFile(*design, expressionsFile());
    EXPECT_EQ(designNames(*design), fileNames());
    EXPECT_EQ(design->events(), 1);
}

TEST_F(CustomExpressionPanelTest, ADesignThatCannotBeLoadedIsShownAsFileOpenShowsIt)
{
    // OpenRocket bug 154, its GUI part: Java only logs the load's failure.
    const auto                  design = windowWith({doubledAltitude()});
    const std::filesystem::path broken =
        design->directory().write("broken.ork", "this is not a design file at all");
    importFile(*design, broken);
    importFile(*design, design->directory().resolve("missing.ork"));
    const std::vector<Gui::Test::ScriptedUserPrompts::Prompt>& asked = design->prompts().prompts();
    ASSERT_EQ(asked.size(), 4U);
    EXPECT_EQ(asked.at(1).kind, PromptKind::MESSAGE);
    EXPECT_EQ(asked.at(1).title, QStringLiteral("Error opening file"));
    EXPECT_EQ(asked.at(1).texts,
              (QStringList{QStringLiteral("ERROR"),
                           QStringLiteral(
                               "Unable to open file 'broken.ork': Unsupported or corrupt file.")}));
    EXPECT_EQ(asked.at(3).title, QStringLiteral("Error opening file"));
    EXPECT_EQ(asked.at(3).texts, (QStringList{QStringLiteral("ERROR"),
                                              QStringLiteral("File not found: missing.ork")}));
    EXPECT_EQ(designNames(*design), std::vector<std::string>{"Panel doubled"});
    EXPECT_TRUE(unchanged(*design));
    // The chooser's folder became the default directory all the same, as in Java.
    EXPECT_EQ(design->services().preferences().getDefaultDirectory(),
              std::optional(broken.parent_path()));
}

TEST_F(CustomExpressionPanelTest, AWindowClosedWhileTheFileIsChosenImportsNothing)
{
    const auto             design = windowWith({});
    ClosingDuringTheChoice prompts(design->prompts(), CloseTheWindow(*design));
    static_cast<void>(design->openDialog(design->services().services().withPrompts(prompts)));
    design->prompts().answerOpenFiles(chosenFile(expressionsFile()));
    design->panel().importButton().click();
    EXPECT_EQ(design->window(), nullptr);
    EXPECT_TRUE(design->document().getCustomExpressions().empty());
    EXPECT_EQ(design->services().preferences().getDefaultDirectory(), std::nullopt);
    EXPECT_EQ(design->prompts().prompts().size(), 1U);
}

}  // namespace

}  // namespace QtRocket::Gui

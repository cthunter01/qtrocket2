// The check of DesignTabChecklistGolden (exit/DesignTabChecklist.h) on small surfaces of its own:
// the texts as it compares them, the patterns of the tables' rows, QtRocket's walk of widgets and
// menus, and what checkSurface() and checkSurfaceTitle() report for entries found, changed,
// labelled absent, absent without a label, hidden and listed as gaps, and for stale rows.

#include "exit/DesignTabChecklist.h"

#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QGroupBox>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/Error.h"
#include "goldens/DesignTabPins.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui
{

namespace
{

using DesignTabChecklist = Gui::Test::GuiTest;
using Gui::Test::ChecklistAbsence;
using Gui::Test::ChecklistChange;
using Gui::Test::ChecklistField;
using Gui::Test::ChecklistLocator;
using Gui::Test::ChecklistReport;
using Gui::Test::ChecklistTables;
using QtRocket::Test::DesignTabPins;
using QtRocket::Test::DesignTabSurfacePin;
using QtRocket::Test::SwingEntryKind;
/// ChecklistReport::absent.
using AbsentCounts = std::map<std::string, std::size_t, std::less<>>;

/// An inventory of one dialog: a label found by its text, a spin box by its property, a button by
/// its tooltip, a titled box with a disabled check box, a hidden button and a button "Later".
constexpr std::string_view kInventory = R"({
 "schema": "design-tab", "schemaVersion": 1, "generator": "test", "openrocket": {"commit": "c"},
 "surfaces": [
  {"surface": {"id": "t/dialog/d", "kind": "dialog", "design": "t", "title": "A dialog",
               "modal": true},
   "entries": [
    {"id": "t/dialog/d/label:Name", "kind": "LABEL", "text": "<html>Name:</html>"},
    {"id": "t/dialog/d/spinner:Length", "kind": "SPINNER", "name": "Length", "text": "5"},
    {"id": "t/dialog/d/button:Go", "kind": "BUTTON", "tip": "Go there"},
    {"id": "t/dialog/d/border:Box", "kind": "BORDER", "text": "Box"},
    {"id": "t/dialog/d/border:Box/check:Tick", "parent": 3, "kind": "CHECK", "text": "Tick",
     "enabled": false},
    {"id": "t/dialog/d/button:Hidden", "kind": "BUTTON", "text": "Hidden", "visible": false},
    {"id": "t/dialog/d/button:Later", "kind": "BUTTON", "text": "Later"}
   ]}
 ]
})";

/// The inventory's dialog (a failure and an empty surface when it cannot be read).
[[nodiscard]] DesignTabSurfacePin dialogSurface()
{
    const Result<DesignTabPins> pins = QtRocket::Test::parseDesignTabPinsText(kInventory);
    if (!pins.has_value() || pins->surfaces.size() != 1)
    {
        ADD_FAILURE() << (pins.has_value() ? "not one surface" : pins.error().message);
        return {};
    }
    return pins->surfaces.front();
}

/// QtRocket's side of the dialog: what of it a test leaves out or changes (the dialog as the
/// inventory's but for "Later", unless changed).
struct DialogOptions
{
    bool withLabel    = true;
    bool withBox      = true;
    bool tickEnabled  = false;
    bool tickChecked  = false;
    bool withLater    = false;
    bool withHidden   = false;
    bool spinBoxNamed = true;

    DialogOptions& noLabel()
    {
        withLabel = false;
        return *this;
    }
    DialogOptions& noBox()
    {
        withBox = false;
        return *this;
    }
    DialogOptions& enabledTick()
    {
        tickEnabled = true;
        return *this;
    }
    DialogOptions& checkedTick()
    {
        tickChecked = true;
        return *this;
    }
    DialogOptions& later()
    {
        withLater = true;
        return *this;
    }
    DialogOptions& unnamedSpinBox()
    {
        spinBoxNamed = false;
        return *this;
    }
};

/// A dialog as the inventory's, with @p options.
class Dialog final : public QDialog
{
public:
    explicit Dialog(const DialogOptions& options)
    {
        setWindowTitle(QStringLiteral("A dialog"));
        setWindowModality(Qt::ApplicationModal);
        auto* const layout = makeChild<QVBoxLayout>(this);
        if (options.withLabel)
        {
            layout->addWidget(makeChild<QLabel>(this, QStringLiteral("Name:")));
        }
        auto* const spin = makeChild<QSpinBox>(this);
        spin->setValue(5);
        spin->setObjectName(options.spinBoxNamed ? QStringLiteral("Length") : QStringLiteral("x"));
        layout->addWidget(spin);
        auto* const go = makeChild<QPushButton>(this);
        go->setToolTip(QStringLiteral("Go there"));
        layout->addWidget(go);
        if (options.withBox)
        {
            auto* const box   = makeChild<QGroupBox>(this, QStringLiteral("Box"));
            auto* const inner = makeChild<QVBoxLayout>(box);
            auto* const tick  = makeChild<QCheckBox>(box, QStringLiteral("&Tick"));
            tick->setEnabled(options.tickEnabled);
            tick->setChecked(options.tickChecked);
            inner->addWidget(tick);
            layout->addWidget(box);
        }
        if (options.withHidden)
        {
            auto* const hidden = makeChild<QPushButton>(this, QStringLiteral("Hidden"));
            hidden->hide();
            layout->addWidget(hidden);
        }
        if (options.withLater)
        {
            layout->addWidget(makeChild<QPushButton>(this, QStringLiteral("Later")));
        }
    }
};

/// The check of the inventory's dialog against @p options' dialog with @p tables.
[[nodiscard]] ChecklistReport checkDialog(const DialogOptions&   options,
                                          const ChecklistTables& tables)
{
    const Dialog dialog(options);
    return Gui::Test::checkSurface(dialogSurface(), Gui::Test::checklistWalk(dialog), tables);
}

/// "Later" labelled absent for good.
constexpr std::array kLaterAbsent{
    ChecklistAbsence{.pattern = "*/button:Later", .milestone = "out", .reason = "never"},
};

TEST_F(DesignTabChecklist, ComparesTextsWithoutTagsLineBreaksOrRunsOfSpace)
{
    EXPECT_EQ(Gui::Test::checklistText("<html><center>Centering<br>Ring</center></html>"),
              "Centering Ring");
    EXPECT_EQ(Gui::Test::checklistText("<HTML>A &amp; B &lt;c&gt;&nbsp;d"), "A & B <c> d");
    EXPECT_EQ(Gui::Test::checklistText("  Open...\n\tnow\u00A0 "), "Open\u2026 now");
    // Only an HTML text loses its tags.
    EXPECT_EQ(Gui::Test::checklistText("<none>"), "<none>");
    EXPECT_EQ(Gui::Test::checklistText("<b>Bold</b>", true), "Bold");
    EXPECT_EQ(Gui::Test::checklistText(""), "");
}

TEST_F(DesignTabChecklist, MatchesIdsByPatternsWithStars)
{
    EXPECT_TRUE(Gui::Test::checklistPatternMatches("new/a", "new/a"));
    EXPECT_FALSE(Gui::Test::checklistPatternMatches("new/a", "new/ab"));
    EXPECT_TRUE(Gui::Test::checklistPatternMatches("*/menu:x", "new/stage/menubar/menu:x"));
    EXPECT_FALSE(Gui::Test::checklistPatternMatches("*/menu:x", "new/stage/menu:x/item:y"));
    EXPECT_TRUE(Gui::Test::checklistPatternMatches("a*b*c", "a-b-b-c"));
    EXPECT_TRUE(Gui::Test::checklistPatternMatches("new/*", "new/"));
    EXPECT_TRUE(Gui::Test::checklistPatternMatches("*", ""));
    EXPECT_FALSE(Gui::Test::checklistPatternMatches("", "a"));
}

TEST_F(DesignTabChecklist, WalksWidgetsInTheirLayoutsOrderAsSwingKinds)
{
    QWidget     root;
    auto* const layout = makeChild<QVBoxLayout>(&root);
    // Created first, laid out last.
    auto* const label  = makeChild<QLabel>(&root, QStringLiteral("Last"));
    auto* const tabs   = makeChild<QTabWidget>(&root);
    auto* const page   = makeChild<QWidget>(tabs);
    auto* const inner  = makeChild<QVBoxLayout>(page);
    auto* const button = makeChild<QPushButton>(page, QStringLiteral("&Go"));
    button->setCheckable(true);
    button->setChecked(true);
    button->setToolTip(QStringLiteral("<b>Go</b> there"));
    inner->addWidget(button);
    tabs->addTab(page, QStringLiteral("Page"));
    tabs->setTabToolTip(0, QStringLiteral("The page"));
    layout->addWidget(tabs);
    layout->addWidget(label);

    const Gui::Test::ChecklistWalk walk = Gui::Test::checklistWalk(root);
    ASSERT_EQ(walk.size(), 4U);
    EXPECT_EQ(walk[0].kind, SwingEntryKind::TABS);
    EXPECT_EQ(walk[1].kind, SwingEntryKind::TAB);
    EXPECT_EQ(walk[1].text, "Page");
    EXPECT_EQ(walk[1].tip, "The page");
    EXPECT_EQ(walk[1].parent, 0U);
    EXPECT_EQ(walk[2].kind, SwingEntryKind::TOGGLE);
    EXPECT_EQ(walk[2].text, "Go");
    EXPECT_EQ(walk[2].tip, "Go there");
    EXPECT_TRUE(walk[2].checked);
    EXPECT_EQ(walk[2].parent, 1U);
    EXPECT_EQ(walk[3].kind, SwingEntryKind::LABEL);
    EXPECT_EQ(walk[3].text, "Last");
    EXPECT_FALSE(walk[3].parent.has_value());
}

TEST_F(DesignTabChecklist, WalksAMenuBarsMenusAndTheirItems)
{
    QMenuBar     bar;
    QMenu* const file = bar.addMenu(QStringLiteral("&File"));
    file->setObjectName(QStringLiteral("fileMenu"));
    QAction* const open = file->addAction(QStringLiteral("&Open\u2026"));
    open->setEnabled(false);
    file->addSeparator();
    QAction* const tipped = file->addAction(QStringLiteral("Tipped"));
    tipped->setToolTip(QStringLiteral("Its own tip"));
    QAction* const ticked = file->addAction(QStringLiteral("Ticked"));
    ticked->setCheckable(true);
    ticked->setChecked(true);

    const Gui::Test::ChecklistWalk walk = Gui::Test::checklistMenuBarWalk(bar);
    ASSERT_EQ(walk.size(), 5U);
    EXPECT_EQ(walk[0].kind, SwingEntryKind::MENU);
    EXPECT_EQ(walk[0].name, "fileMenu");
    EXPECT_EQ(walk[0].text, "File");
    EXPECT_EQ(walk[1].kind, SwingEntryKind::ITEM);
    EXPECT_EQ(walk[1].text, "Open\u2026");
    // Qt's tooltip of the text is no tooltip of the item's own.
    EXPECT_EQ(walk[1].tip, "");
    EXPECT_FALSE(walk[1].enabled);
    EXPECT_FALSE(walk[1].checked);
    EXPECT_EQ(walk[1].parent, 0U);
    EXPECT_EQ(walk[2].kind, SwingEntryKind::SEPARATOR);
    EXPECT_EQ(walk[3].tip, "Its own tip");
    EXPECT_EQ(walk[4].kind, SwingEntryKind::CHECKITEM);
    EXPECT_TRUE(walk[4].checked);
}

TEST_F(DesignTabChecklist, FindsEntriesByTheirPropertyTextOrTooltip)
{
    // "Later" absent with its label, "Hidden" hidden in OpenRocket and absent here.
    const ChecklistReport report =
        checkDialog(DialogOptions(), ChecklistTables{.absent          = kLaterAbsent,
                                                     .changed         = {},
                                                     .gaps            = {},
                                                     .locators        = {},
                                                     .textNotCompared = {}});
    EXPECT_EQ(report.failures, std::vector<std::string>{});
    EXPECT_EQ(report.present, 6U);
    EXPECT_EQ(report.changed, 0U);
    EXPECT_EQ(report.absent, (AbsentCounts{{"out", 1U}}));
    EXPECT_TRUE(report.gaps.empty());
}

TEST_F(DesignTabChecklist, FailsAnAbsenceWithoutALabelAndAnUnlistedDifference)
{
    const ChecklistReport report =
        checkDialog(DialogOptions().noLabel().enabledTick(), ChecklistTables{});
    EXPECT_EQ(
        report.failures,
        (std::vector<std::string>{
            "t/dialog/d/label:Name: absent, without a label (LABEL '<html>Name:</html>' tip '')",
            "t/dialog/d/border:Box/check:Tick: enabled 'true', OpenRocket's 'false'",
            "t/dialog/d/button:Later: absent, without a label (BUTTON 'Later' tip '')"}));
}

TEST_F(DesignTabChecklist, FailsABoundWidgetWithoutItsPropertysName)
{
    // Found by its text all the same: the object name is compared.
    const ChecklistReport report =
        checkDialog(DialogOptions().unnamedSpinBox(), ChecklistTables{.absent   = kLaterAbsent,
                                                                      .changed  = {},
                                                                      .gaps     = {},
                                                                      .locators = {},
                                                                      .textNotCompared = {}});
    EXPECT_EQ(report.failures, std::vector<std::string>{
                                   "t/dialog/d/spinner:Length: name 'x', OpenRocket's 'Length'"});
}

TEST_F(DesignTabChecklist, LabelsTheEntriesInsideAnAbsentOneAndFailsALabelQtRocketDoesNotNeed)
{
    constexpr std::array kBoxAbsent{
        ChecklistAbsence{.pattern = "*/border:Box", .milestone = "out", .reason = "never"},
        ChecklistAbsence{.pattern = "*/button:Later", .milestone = "out", .reason = "never"},
    };
    const ChecklistTables tables{
        .absent = kBoxAbsent, .changed = {}, .gaps = {}, .locators = {}, .textNotCompared = {}};
    const ChecklistReport without = checkDialog(DialogOptions().noBox(), tables);
    EXPECT_EQ(without.failures, std::vector<std::string>{});
    // The box, the tick inside it and "Later".
    EXPECT_EQ(without.absent, (AbsentCounts{{"out", 3U}}));

    const ChecklistReport with = checkDialog(DialogOptions().later(), tables);
    EXPECT_EQ(with.failures,
              (std::vector<std::string>{
                  "t/dialog/d/border:Box: labelled absent, but QtRocket has it ()",
                  "t/dialog/d/button:Later: labelled absent, but QtRocket has it ()"}));
}

TEST_F(DesignTabChecklist, FailsAnAbsenceLabelledMilestoneFiveOutsideTheGaps)
{
    constexpr std::array kMilestoneFive{
        ChecklistAbsence{.pattern = "*/button:Later", .milestone = "M5", .reason = "now"}};
    const ChecklistReport report =
        checkDialog(DialogOptions(), ChecklistTables{.absent          = kMilestoneFive,
                                                     .changed         = {},
                                                     .gaps            = {},
                                                     .locators        = {},
                                                     .textNotCompared = {}});
    EXPECT_EQ(
        report.failures,
        std::vector<std::string>{"t/dialog/d/button:Later: absent, labelled M5 outside the gaps"});
}

/// The check of the inventory's dialog (without "Later"), "Later" labelled absent until
/// @p milestone.
[[nodiscard]] ChecklistReport checkLaterLabelled(std::string_view milestone)
{
    const std::array laterAbsent{
        ChecklistAbsence{.pattern = "*/button:Later", .milestone = milestone, .reason = "a label"}};
    return checkDialog(DialogOptions(), ChecklistTables{.absent          = laterAbsent,
                                                        .changed         = {},
                                                        .gaps            = {},
                                                        .locators        = {},
                                                        .textNotCompared = {}});
}

TEST_F(DesignTabChecklist, FailsAnAbsenceLabelledMilestoneSixAsOneLabelledMilestoneFive)
{
    // Milestones 6 to 9 are done, as Milestone 5 is: an entry of their scope that QtRocket lacks
    // fails. An absence is labelled only "out".
    EXPECT_EQ(Gui::Test::kChecklistAbsenceLabels, (std::array<std::string_view, 1>{"out"}));
    const ChecklistReport milestoneSix = checkLaterLabelled("M6");
    EXPECT_EQ(
        milestoneSix.failures,
        std::vector<std::string>{"t/dialog/d/button:Later: absent, labelled M6 outside the gaps"});
    EXPECT_TRUE(milestoneSix.absent.empty());
    EXPECT_EQ(
        checkLaterLabelled("M5").failures,
        std::vector<std::string>{"t/dialog/d/button:Later: absent, labelled M5 outside the gaps"});
    EXPECT_EQ(
        checkLaterLabelled("M10").failures,
        std::vector<std::string>{"t/dialog/d/button:Later: absent, labelled M10 outside the gaps"});
    const ChecklistReport forGood = checkLaterLabelled("out");
    EXPECT_EQ(forGood.failures, std::vector<std::string>{});
    EXPECT_EQ(forGood.absent, (AbsentCounts{{"out", 1U}}));

    // The entries inside one labelled M6 take no label from it, as inside one labelled M5.
    constexpr std::array kBoxMilestoneSix{
        ChecklistAbsence{.pattern = "*/border:Box", .milestone = "M6", .reason = "now"}};
    EXPECT_EQ(
        checkDialog(DialogOptions().noBox().later(), ChecklistTables{.absent   = kBoxMilestoneSix,
                                                                     .changed  = {},
                                                                     .gaps     = {},
                                                                     .locators = {},
                                                                     .textNotCompared = {}})
            .failures,
        (std::vector<std::string>{
            "t/dialog/d/border:Box: absent, labelled M6 outside the gaps",
            "t/dialog/d/border:Box/check:Tick: absent, without a label (CHECK 'Tick' tip "
            "'')"}));
}

TEST_F(DesignTabChecklist, FailsAnAbsenceLabelledMilestoneSevenAsOneLabelledMilestoneSix)
{
    // Milestone 7 is done (QtRocket has its analysis tools): an absence labelled "M7" fails outside
    // the gaps as one labelled "M5" or "M6" does, and counts as no absence. One labelled "out" is
    // expected.
    const ChecklistReport milestoneSeven = checkLaterLabelled("M7");
    EXPECT_EQ(
        milestoneSeven.failures,
        std::vector<std::string>{"t/dialog/d/button:Later: absent, labelled M7 outside the gaps"});
    EXPECT_TRUE(milestoneSeven.absent.empty());
    const ChecklistReport forGood = checkLaterLabelled("out");
    EXPECT_EQ(forGood.failures, std::vector<std::string>{});
    EXPECT_EQ(forGood.absent, (AbsentCounts{{"out", 1U}}));

    // The entries inside one labelled M7 take no label from it, as inside one labelled M6.
    constexpr std::array kBoxMilestoneSeven{
        ChecklistAbsence{.pattern = "*/border:Box", .milestone = "M7", .reason = "now"}};
    EXPECT_EQ(
        checkDialog(DialogOptions().noBox().later(), ChecklistTables{.absent   = kBoxMilestoneSeven,
                                                                     .changed  = {},
                                                                     .gaps     = {},
                                                                     .locators = {},
                                                                     .textNotCompared = {}})
            .failures,
        (std::vector<std::string>{
            "t/dialog/d/border:Box: absent, labelled M7 outside the gaps",
            "t/dialog/d/border:Box/check:Tick: absent, without a label (CHECK 'Tick' tip "
            "'')"}));
}

TEST_F(DesignTabChecklist, FailsAnAbsenceLabelledMilestoneEightAsOneLabelledMilestoneSeven)
{
    // Milestone 8 is done (the File menu imports, exports and prints): an absence labelled "M8"
    // fails outside the gaps as one labelled "M7" does, and counts as no absence.
    const ChecklistReport milestoneEight = checkLaterLabelled("M8");
    EXPECT_EQ(
        milestoneEight.failures,
        std::vector<std::string>{"t/dialog/d/button:Later: absent, labelled M8 outside the gaps"});
    EXPECT_TRUE(milestoneEight.absent.empty());

    // The entries inside one labelled M8 take no label from it, as inside one labelled M7.
    constexpr std::array kBoxMilestoneEight{
        ChecklistAbsence{.pattern = "*/border:Box", .milestone = "M8", .reason = "now"}};
    EXPECT_EQ(
        checkDialog(DialogOptions().noBox().later(), ChecklistTables{.absent   = kBoxMilestoneEight,
                                                                     .changed  = {},
                                                                     .gaps     = {},
                                                                     .locators = {},
                                                                     .textNotCompared = {}})
            .failures,
        (std::vector<std::string>{
            "t/dialog/d/border:Box: absent, labelled M8 outside the gaps",
            "t/dialog/d/border:Box/check:Tick: absent, without a label (CHECK 'Tick' tip "
            "'')"}));
}

TEST_F(DesignTabChecklist, FailsAnAbsenceLabelledMilestoneNineAsOneLabelledMilestoneEight)
{
    // Milestone 9 is done (the Help menu has its Bug report): an absence labelled "M9" fails
    // outside the gaps as one labelled "M8" does, and counts as no absence.
    const ChecklistReport milestoneNine = checkLaterLabelled("M9");
    EXPECT_EQ(
        milestoneNine.failures,
        std::vector<std::string>{"t/dialog/d/button:Later: absent, labelled M9 outside the gaps"});
    EXPECT_TRUE(milestoneNine.absent.empty());

    // The entries inside one labelled M9 take no label from it, as inside one labelled M8.
    constexpr std::array kBoxMilestoneNine{
        ChecklistAbsence{.pattern = "*/border:Box", .milestone = "M9", .reason = "now"}};
    EXPECT_EQ(
        checkDialog(DialogOptions().noBox().later(), ChecklistTables{.absent   = kBoxMilestoneNine,
                                                                     .changed  = {},
                                                                     .gaps     = {},
                                                                     .locators = {},
                                                                     .textNotCompared = {}})
            .failures,
        (std::vector<std::string>{
            "t/dialog/d/border:Box: absent, labelled M9 outside the gaps",
            "t/dialog/d/border:Box/check:Tick: absent, without a label (CHECK 'Tick' tip "
            "'')"}));
}

TEST_F(DesignTabChecklist, ReportsAGapOfMilestoneFiveWithoutFailingAndFailsOneQtRocketHas)
{
    constexpr std::array kGap{
        ChecklistAbsence{.pattern = "*/button:Later", .milestone = "M5", .reason = "to decide"}};
    const ChecklistTables tables{
        .absent = {}, .changed = {}, .gaps = kGap, .locators = {}, .textNotCompared = {}};
    const ChecklistReport report = checkDialog(DialogOptions(), tables);
    EXPECT_EQ(report.failures, std::vector<std::string>{});
    EXPECT_EQ(report.gaps, std::vector<std::string>{"t/dialog/d/button:Later: to decide"});
    EXPECT_EQ(checkDialog(DialogOptions().later(), tables).failures,
              std::vector<std::string>{
                  "t/dialog/d/button:Later: listed as a gap, but QtRocket has it ()"});
}

TEST_F(DesignTabChecklist, AcceptsAListedChangeThatShowsAndFailsOneThatDoesNot)
{
    constexpr std::array  kTickEnabled{ChecklistChange{.pattern = "*/check:Tick",
                                                       .field   = ChecklistField::ENABLED,
                                                       .shown   = "true",
                                                       .reason  = "a decision"}};
    const ChecklistTables tables{.absent          = kLaterAbsent,
                                 .changed         = kTickEnabled,
                                 .gaps            = {},
                                 .locators        = {},
                                 .textNotCompared = {}};
    const ChecklistReport shown = checkDialog(DialogOptions().enabledTick(), tables);
    EXPECT_EQ(shown.failures, std::vector<std::string>{});
    EXPECT_EQ(shown.changed, 1U);
    EXPECT_EQ(checkDialog(DialogOptions(), tables).failures,
              std::vector<std::string>{"t/dialog/d/border:Box/check:Tick: enabled 'false', listed "
                                       "as 'true' (OpenRocket's 'false')"});
}

TEST_F(DesignTabChecklist, ComparesWhetherACheckBoxIsTicked)
{
    // OpenRocket's "Tick" is not selected: a ticked one differs, unless the change is listed.
    const ChecklistTables laterOnly{
        .absent = kLaterAbsent, .changed = {}, .gaps = {}, .locators = {}, .textNotCompared = {}};
    EXPECT_EQ(checkDialog(DialogOptions().checkedTick(), laterOnly).failures,
              std::vector<std::string>{
                  "t/dialog/d/border:Box/check:Tick: selected 'true', OpenRocket's 'false'"});
    constexpr std::array  kTickTicked{ChecklistChange{.pattern = "*/check:Tick",
                                                      .field   = ChecklistField::SELECTED,
                                                      .shown   = "true",
                                                      .reason  = "a decision"}};
    const ChecklistTables listed{.absent          = kLaterAbsent,
                                 .changed         = kTickTicked,
                                 .gaps            = {},
                                 .locators        = {},
                                 .textNotCompared = {}};
    const ChecklistReport report = checkDialog(DialogOptions().checkedTick(), listed);
    EXPECT_EQ(report.failures, std::vector<std::string>{});
    EXPECT_EQ(report.changed, 1U);
}

TEST_F(DesignTabChecklist, FindsAChangedTextByWhatQtRocketShows)
{
    constexpr std::array  kRenamed{ChecklistChange{.pattern = "*/label:Name",
                                                   .field   = ChecklistField::TEXT,
                                                   .shown   = "Title:",
                                                   .reason  = "a decision"}};
    const ChecklistTables tables{.absent          = kLaterAbsent,
                                 .changed         = kRenamed,
                                 .gaps            = {},
                                 .locators        = {},
                                 .textNotCompared = {}};
    // QtRocket's "Name:" is OpenRocket's text: the listed change does not show, and the entry is
    // looked for by "Title:".
    EXPECT_EQ(checkDialog(DialogOptions(), tables).failures,
              std::vector<std::string>{"t/dialog/d/label:Name: absent, without a label (LABEL "
                                       "'<html>Name:</html>' tip '')"});
}

TEST_F(DesignTabChecklist, FindsAnEntryByItsLocatorAndLeavesItsTextWhenAsked)
{
    constexpr std::array kLocated{
        ChecklistLocator{.pattern = "*/spinner:Length", .objectName = "x"}};
    constexpr std::array  kUncompared{std::string_view("*/spinner:Length")};
    const ChecklistReport report = checkDialog(DialogOptions().unnamedSpinBox(),
                                               ChecklistTables{.absent          = kLaterAbsent,
                                                               .changed         = {},
                                                               .gaps            = {},
                                                               .locators        = kLocated,
                                                               .textNotCompared = kUncompared});
    // Found by its locator; its object name is still not the property's.
    EXPECT_EQ(report.failures, std::vector<std::string>{
                                   "t/dialog/d/spinner:Length: name 'x', OpenRocket's 'Length'"});
}

TEST_F(DesignTabChecklist, ComparesADialogsTitleAndModality)
{
    const DesignTabSurfacePin surface = dialogSurface();
    const Dialog              dialog((DialogOptions()));
    EXPECT_EQ(Gui::Test::checkSurfaceTitle(surface, dialog, {}).failures,
              std::vector<std::string>{});
    Dialog other((DialogOptions()));
    other.setWindowTitle(QStringLiteral("Another"));
    other.setWindowModality(Qt::NonModal);
    EXPECT_EQ(Gui::Test::checkSurfaceTitle(surface, other, {}).failures,
              (std::vector<std::string>{"t/dialog/d: text 'Another', OpenRocket's 'A dialog'",
                                        "t/dialog/d: modal 'false', OpenRocket's 'true'"}));
}

TEST_F(DesignTabChecklist, ReportsTheRowsThatNameNoEntry)
{
    const DesignTabSurfacePin surface = dialogSurface();
    constexpr std::array      kRows{
        ChecklistAbsence{.pattern = "*/button:Later", .milestone = "out", .reason = "never"},
        ChecklistAbsence{.pattern = "*/button:Gone", .milestone = "out", .reason = "stale"}};
    constexpr std::array kTitle{ChecklistChange{.pattern = "t/dialog/d",
                                                .field   = ChecklistField::TEXT,
                                                .shown   = "Title",
                                                .reason  = "the surface itself"}};
    const std::array<const DesignTabSurfacePin*, 1> surfaces{&surface};
    EXPECT_EQ(Gui::Test::unmatchedChecklistRows(surfaces, ChecklistTables{.absent          = kRows,
                                                                          .changed         = kTitle,
                                                                          .gaps            = {},
                                                                          .locators        = {},
                                                                          .textNotCompared = {}}),
              std::vector<std::string>{"kAbsent */button:Gone"});
}

}  // namespace

}  // namespace QtRocket::Gui

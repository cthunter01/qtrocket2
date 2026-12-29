// The "Print or export" dialog (dialogs/print/PrintDialog) against OpenRocket's PrintDialog (swing
// gui/dialogs/PrintDialog.java): what it asks its handler for, how the handler's answer closes it,
// Settings, and when its outputs are enabled (OpenRocket bug 251). print_dialog_golden_tests.cpp
// compares its widgets and its states with a walk of OpenRocket's own.

#include "QtRocket/gui/dialogs/print/PrintDialog.h"

#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QDialog>
#include <QEvent>
#include <QKeySequence>
#include <QLabel>
#include <QModelIndex>
#include <QPointer>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/dialogs/print/PrintSettingsDialog.h"
#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/gui/dialogs/print/PrintTreeView.h"
#include "QtRocket/gui/settings/PrintSettingsPreferences.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "RecordingGuardHook.h"
#include "TestGuiServices.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "dialogs/print/PrintDialogPins.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::chooseItem;
using Gui::Test::ForwardingUserPrompts;
using Gui::Test::NextModalDialog;
using Gui::Test::printSelectionLines;
using Gui::Test::printSettingsLine;
using Gui::Test::RecordingGuardHook;
using Gui::Test::TestGuiServices;

using Lines  = std::vector<std::string>;
using Output = PrintDialog::Output;

using PrintDialogTest = Gui::Test::GuiTest;

/// The default print settings with the paper A4, as a line.
constexpr std::string_view kDefaultSettings =
    "fill 192,192,192,255 border 64,64,64,255 A4 PORTRAIT";

/// A rocket "My rocket" of @p stages stages, each named by its number.
[[nodiscard]] std::unique_ptr<Rocket> rocketOf(int stages)
{
    auto rocket = std::make_unique<Rocket>();
    rocket->setName("My rocket");
    for (int number = 0; number < stages; ++number)
    {
        auto stage = std::make_unique<AxialStage>();
        stage->setName("Stage " + std::to_string(number));
        rocket->addChild(std::move(stage));
    }
    return rocket;
}

/// A request as lines of text: its output, what it prints, its settings, and "update" for the wish
/// to run the simulations.
[[nodiscard]] Lines requestLines(const PrintDialog::Request& request)
{
    Lines lines = printSelectionLines(request.selection);
    lines.insert(lines.begin(), request.output == Output::PREVIEW ? "PREVIEW" : "PDF_FILE");
    lines.push_back(printSettingsLine(request.settings));
    lines.emplace_back(request.updateSimulations ? "update" : "no update");
    return lines;
}

/// The lines of the request of a dialog as it opens, its stage specific kinds for @p stages ("0 1
/// 2").
[[nodiscard]] Lines openedRequest(const std::string& output, const std::string& stages,
                                  const std::string& settings = std::string(kDefaultSettings))
{
    return {output,
            "DESIGN_REPORT",
            "PARTS_DETAIL of " + stages,
            "NOSE_CONE_TEMPLATE",
            "TRANSITION_TEMPLATE",
            "CENTERING_RING_TEMPLATE",
            "FIN_TEMPLATE of " + stages,
            "FIN_MARKING_GUIDE",
            settings,
            "update"};
}

/// Settings unlike the defaults: red, blue, Legal, landscape.
[[nodiscard]] PrintSettings otherSettings()
{
    PrintSettings settings(PaperSize::LEGAL);
    settings.setTemplateFillColor(Color(255, 0, 0));
    settings.setTemplateBorderColor(Color(0, 0, 255));
    settings.setPaperOrientation(PaperOrientation::LANDSCAPE);
    return settings;
}

/// Ticks or unticks the rows of @p rows, as clicks on their boxes.
void setTicks(PrintTreeModel& model, const std::vector<QModelIndex>& rows, bool ticked)
{
    for (const QModelIndex& row : rows)
    {
        EXPECT_TRUE(model.setData(row, static_cast<int>(ticked ? Qt::Checked : Qt::Unchecked),
                                  Qt::CheckStateRole));
    }
}

/// Unticks everything: the rocket's row takes all below it along.
void untickAll(PrintTreeModel& model)
{
    setTicks(model, {model.index(0, 0)}, false);
    EXPECT_FALSE(model.anyTicked());
}

/// The output buttons of @p dialog that are enabled.
[[nodiscard]] Lines enabledOutputs(const PrintDialog& dialog)
{
    Lines outputs;
    for (const QPushButton* const button : {&dialog.previewButton(), &dialog.saveAsPdfButton()})
    {
        if (button->isEnabled())
        {
            outputs.push_back(QtStrings::toUtf8(button->objectName()));
        }
    }
    return outputs;
}

/// enabledOutputs() of both.
[[nodiscard]] Lines bothOutputs()
{
    return {"previewButton", "saveAsPDF"};
}

/// The next modal dialog, which must be a @p Dialog, handed to @p action.
template <class Dialog>
[[nodiscard]] NextModalDialog::Action onDialog(std::function<void(Dialog&)> action)
{
    return [action = std::move(action)](QWidget& widget) {
        auto* const dialog = qobject_cast<Dialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        action(*dialog);
    };
}

/// A print dialog over a rocket, not shown until show(), whose handler records the requests and
/// gives the answer set.
class DialogCase final
{
public:
    explicit DialogCase(int stages, PaperSize defaultPaperSize = PaperSize::A4)
      : m_rocket(rocketOf(stages)),
        m_dialog(*m_rocket, m_services.services(), defaultPaperSize,
                 [this](PrintDialog& dialog, const PrintDialog::Request& request) {
                     return handle(dialog, request);
                 })
    {
    }

    [[nodiscard]] PrintDialog&     dialog() noexcept { return m_dialog; }
    [[nodiscard]] TestGuiServices& services() noexcept { return m_services; }
    /// The rocket, which the test may change or destroy.
    [[nodiscard]] std::unique_ptr<Rocket>& rocket() noexcept { return m_rocket; }
    /// The requests so far (requestLines()).
    [[nodiscard]] const std::vector<Lines>& requests() const noexcept { return m_requests; }
    /// What the handler answers from now on.
    void setAnswer(bool answer) noexcept { m_answer = answer; }

    /// The settings stored in the services' preferences, as a line; Letter stands for a paper that
    /// is not stored.
    [[nodiscard]] std::string storedSettings()
    {
        return printSettingsLine(
            PrintSettingsPreferences::load(m_services.preferences(), PaperSize::LETTER));
    }

    /// Shows the dialog.
    [[nodiscard]] bool show()
    {
        m_dialog.show();
        return QTest::qWaitForWindowExposed(&m_dialog) && QTest::qWaitForWindowActive(&m_dialog);
    }

private:
    [[nodiscard]] bool handle(const PrintDialog& dialog, const PrintDialog::Request& request)
    {
        EXPECT_EQ(&dialog, &m_dialog);
        m_requests.push_back(requestLines(request));
        return m_answer;
    }

    TestGuiServices         m_services;
    std::unique_ptr<Rocket> m_rocket;
    std::vector<Lines>      m_requests;
    bool                    m_answer{false};
    PrintDialog             m_dialog;
};

// --------------------------------------------------------------------------------- what it is

TEST_F(PrintDialogTest, IsMadeAsJavasDialog)
{
    DialogCase         three(3);
    const PrintDialog& dialog = three.dialog();
    EXPECT_EQ(dialog.objectName(), QStringLiteral("PrintDialog"));
    EXPECT_NE(dialog.findChild<QLabel*>(QStringLiteral("selectElementsLabel")), nullptr);
    EXPECT_EQ(dialog.stagedTree().objectName(), QStringLiteral("stagedTree"));
    EXPECT_EQ(dialog.unstagedTree().objectName(), QStringLiteral("noStagedTree"));
    EXPECT_EQ(dialog.updateSimulationsCheckBox().objectName(),
              QStringLiteral("updateSimulationsCheckbox"));
    EXPECT_EQ(dialog.showByStageCheckBox().objectName(), QStringLiteral("sortByStage"));
    EXPECT_EQ(dialog.settingsButton().objectName(), QStringLiteral("settingsButton"));
    EXPECT_EQ(dialog.previewButton().objectName(), QStringLiteral("previewButton"));
    EXPECT_EQ(dialog.saveAsPdfButton().objectName(), QStringLiteral("saveAsPDF"));
    EXPECT_EQ(dialog.cancelButton().objectName(), QStringLiteral("cancel"));
    // pack().
    EXPECT_EQ(dialog.size(), dialog.sizeHint());
}

TEST_F(PrintDialogTest, ADesignOfOneStageHasTheUnstagedTreeAlone)
{
    DialogCase         one(1);
    const PrintDialog& dialog = one.dialog();
    // Java's stagedTree is then its noStagedTree.
    EXPECT_EQ(&dialog.stagedTree(), &dialog.unstagedTree());
    EXPECT_EQ(dialog.findChildren<PrintTreeView*>().size(), 1);
    EXPECT_EQ(&dialog.shownModel(), &dialog.unstagedTree().printModel());
    EXPECT_EQ(dialog.shownModel().shape(), PrintTreeModel::Shape::UNSTAGED);
    EXPECT_FALSE(dialog.showByStageCheckBox().isEnabled());
    EXPECT_FALSE(dialog.showByStageCheckBox().isChecked());
}

TEST_F(PrintDialogTest, TheAmpersandIsShownAndNoMnemonic)
{
    DialogCase         one(1);
    const QPushButton& preview = one.dialog().previewButton();
    EXPECT_EQ(preview.text(), QStringLiteral("Preview && Print"));
    EXPECT_TRUE(preview.shortcut().isEmpty());
}

TEST_F(PrintDialogTest, ALargerSizeGoesIntoTheTree)
{
    DialogCase three(3);
    ASSERT_TRUE(three.show());
    PrintDialog&         dialog = three.dialog();
    const PrintTreeView& tree   = dialog.stagedTree();
    const QSize          packed = tree.size();
    EXPECT_GE(packed.width(), PrintTreeView::kPreferredSize.width());
    EXPECT_GE(packed.height(), PrintTreeView::kPreferredSize.height());
    dialog.resize(dialog.size() + QSize(100, 80));
    EXPECT_EQ(tree.size(), packed + QSize(100, 80));
}

TEST_F(PrintDialogTest, NeedsAHandler)
{
    const TestGuiServices         services;
    const std::unique_ptr<Rocket> rocket = rocketOf(1);
    EXPECT_THROW(PrintDialog(*rocket, services.services(), PaperSize::A4, PrintDialog::Handler()),
                 BugError);
}

// -------------------------------------------------------------------------------- the request

TEST_F(PrintDialogTest, AnUntouchedDialogAsksForWhatItOpensWith)
{
    DialogCase one(1);
    one.dialog().previewButton().click();
    EXPECT_EQ(one.requests(), std::vector<Lines>{openedRequest("PREVIEW", "0")});

    DialogCase three(3);
    three.dialog().previewButton().click();
    EXPECT_EQ(three.requests(), std::vector<Lines>{openedRequest("PREVIEW", "0 1 2")});
}

TEST_F(PrintDialogTest, EachOutputButtonAsksForItsOutput)
{
    DialogCase one(1);
    one.dialog().saveAsPdfButton().click();
    one.dialog().previewButton().click();
    EXPECT_EQ(one.requests(),
              (std::vector<Lines>{openedRequest("PDF_FILE", "0"), openedRequest("PREVIEW", "0")}));
}

TEST_F(PrintDialogTest, TheUnstagedTreeAsksForEveryStage)
{
    // OpenRocket bug 248: there for the first stage alone.
    DialogCase three(3);
    three.dialog().showByStageCheckBox().click();
    three.dialog().previewButton().click();
    EXPECT_EQ(three.requests(), std::vector<Lines>{openedRequest("PREVIEW", "0 1 2")});
}

TEST_F(PrintDialogTest, TheRequestIsOfTheShownTreesTicks)
{
    DialogCase         three(3);
    const PrintDialog& dialog = three.dialog();
    PrintTreeModel&    staged = dialog.shownModel();
    ASSERT_EQ(&staged, &dialog.stagedTree().printModel());
    // The second stage's fin templates, and the Monte Carlo report.
    const QModelIndex rocket = staged.index(0, 0);
    setTicks(staged, {staged.index(1, 0, staged.index(1, 0, rocket))}, false);
    setTicks(staged, {staged.index(4, 0, rocket)}, true);
    dialog.previewButton().click();
    Lines expected = openedRequest("PREVIEW", "0 1 2");
    expected.at(6) = "FIN_TEMPLATE of 0 2";
    expected.insert(expected.begin() + 2, "MONTE_CARLO_REPORT");
    ASSERT_EQ(three.requests(), std::vector<Lines>{expected});

    // The other tree has ticks and a current row of its own, and each keeps its own.
    dialog.stagedTree().setCurrentIndex(staged.index(2, 0, rocket));
    dialog.showByStageCheckBox().click();
    PrintTreeModel& unstaged = dialog.shownModel();
    ASSERT_EQ(&unstaged, &dialog.unstagedTree().printModel());
    untickAll(unstaged);
    setTicks(unstaged, {unstaged.index(0, 0, unstaged.index(0, 0))}, true);
    dialog.previewButton().click();
    dialog.showByStageCheckBox().click();
    EXPECT_EQ(dialog.stagedTree().currentIndex(), staged.index(2, 0, rocket));
    EXPECT_EQ(dialog.unstagedTree().currentIndex(), unstaged.index(0, 0));
    dialog.previewButton().click();
    EXPECT_EQ(
        three.requests(),
        (std::vector<Lines>{expected,
                            {"PREVIEW", "DESIGN_REPORT", std::string(kDefaultSettings), "update"},
                            expected}));
}

TEST_F(PrintDialogTest, UpdateSimulationDataIsAWishKeptNowhere)
{
    DialogCase one(1);
    EXPECT_TRUE(one.dialog().updateSimulationsCheckBox().isChecked());
    one.dialog().updateSimulationsCheckBox().click();
    one.dialog().previewButton().click();
    Lines expected  = openedRequest("PREVIEW", "0");
    expected.back() = "no update";
    EXPECT_EQ(one.requests(), std::vector<Lines>{expected});
    // The next dialog over the same preferences starts ticked again.
    const PrintDialog next(
        *one.rocket(), one.services().services(), PaperSize::A4,
        [](PrintDialog& /*dialog*/, const PrintDialog::Request& /*request*/) { return false; });
    EXPECT_TRUE(next.updateSimulationsCheckBox().isChecked());
}

TEST_F(PrintDialogTest, TheRocketMayChangeOrGo)
{
    DialogCase three(3);
    three.rocket()->setName("Another name");
    three.rocket()->addChild(std::make_unique<AxialStage>());
    three.dialog().previewButton().click();
    three.rocket().reset();
    three.dialog().previewButton().click();
    EXPECT_EQ(three.requests(), (std::vector<Lines>{openedRequest("PREVIEW", "0 1 2"),
                                                    openedRequest("PREVIEW", "0 1 2")}));
    EXPECT_EQ(three.dialog().shownModel().index(0, 0).data().toString(),
              QStringLiteral("My rocket"));
}

TEST_F(PrintDialogTest, ARequestMayBeOfNoPage)
{
    // The contract's warning to a handler: the rows are offered whatever the design holds, and a
    // plan of a kind the design has no part of has no page.
    DialogCase      one(1);
    PrintTreeModel& model = one.dialog().shownModel();
    untickAll(model);
    const QModelIndex rocket = model.index(0, 0);
    for (int row = 0; row < model.rowCount(rocket); ++row)
    {
        const QModelIndex kind = model.index(row, 0, rocket);
        if (model.kindOf(kind) == PrintableKind::TRANSITION_TEMPLATE)
        {
            setTicks(model, {kind}, true);
        }
    }
    EXPECT_EQ(enabledOutputs(one.dialog()), bothOutputs());
    const Result<TemplatePrintPlan> plan =
        TemplatePrintPlan::create(*one.rocket(), model.selection(), PrintSettings(PaperSize::A4));
    ASSERT_TRUE(plan.has_value()) << plan.error().message;
    EXPECT_EQ(plan->getPageCount(), 0U);
    one.dialog().previewButton().click();
    EXPECT_EQ(one.requests(), (std::vector<Lines>{{"PREVIEW", "TRANSITION_TEMPLATE",
                                                   std::string(kDefaultSettings), "update"}}));
}

// ------------------------------------------------------------------------------- the settings

TEST_F(PrintDialogTest, TheRequestHoldsTheSettingsStoredAtTheClick)
{
    DialogCase one(1, PaperSize::LETTER);
    one.dialog().previewButton().click();
    PrintSettingsPreferences::store(one.services().preferences(), otherSettings());
    one.dialog().previewButton().click();
    EXPECT_EQ(one.requests(),
              (std::vector<Lines>{
                  openedRequest("PREVIEW", "0",
                                "fill 192,192,192,255 border 64,64,64,255 LETTER PORTRAIT"),
                  openedRequest("PREVIEW", "0", printSettingsLine(otherSettings()))}));
}

TEST_F(PrintDialogTest, SettingsEditsTheStoredSettings)
{
    DialogCase one(1);
    PrintSettingsPreferences::store(one.services().preferences(), otherSettings());
    one.services().prompts().answerColor(QColor(10, 20, 30));
    std::string           opened;
    const NextModalDialog user(onDialog<PrintSettingsDialog>([&](PrintSettingsDialog& settings) {
        EXPECT_EQ(settings.parentWidget(), &one.dialog());
        opened = printSettingsLine(settings.settings());
        settings.fillColorButton().click();
        chooseItem(settings.sizeCombo(), static_cast<int>(PaperSize::A3));
        settings.close();
    }));
    one.dialog().settingsButton().click();
    EXPECT_TRUE(user.acted());
    EXPECT_EQ(opened, printSettingsLine(otherSettings()));
    const std::string edited = "fill 10,20,30,255 border 0,0,255,255 A3 LANDSCAPE";
    EXPECT_EQ(one.storedSettings(), edited);
    one.dialog().previewButton().click();
    EXPECT_EQ(one.requests(), std::vector<Lines>{openedRequest("PREVIEW", "0", edited)});
}

TEST_F(PrintDialogTest, SettingsStoresAllFourHoweverItWasClosed)
{
    // PrintDialog.java:177-188: nothing edited, and the four are stored all the same.
    DialogCase one(1, PaperSize::A5);
    ASSERT_EQ(one.storedSettings(), "fill 192,192,192,255 border 64,64,64,255 LETTER PORTRAIT");
    const NextModalDialog user(onDialog<PrintSettingsDialog>([](PrintSettingsDialog& settings) {
        // Its Reset gives the default paper of this dialog.
        chooseItem(settings.sizeCombo(), static_cast<int>(PaperSize::A3));
        settings.resetButton().click();
        QTest::keyClick(&settings, Qt::Key_Escape);
    }));
    one.dialog().settingsButton().click();
    EXPECT_TRUE(user.acted());
    EXPECT_EQ(one.storedSettings(), "fill 192,192,192,255 border 64,64,64,255 A5 PORTRAIT");
    EXPECT_TRUE(one.requests().empty());
}

TEST_F(PrintDialogTest, SettingsStoresNothingWhenTheWindowGoes)
{
    TestGuiServices               services;
    const std::unique_ptr<Rocket> rocket = rocketOf(1);
    auto                          window = std::make_unique<QWidget>();
    const NextModalDialog         user(onDialog<PrintDialog>([&window](PrintDialog& dialog) {
        const NextModalDialog destroy(
            onDialog<PrintSettingsDialog>([&window](PrintSettingsDialog& settings) {
                chooseItem(settings.sizeCombo(), static_cast<int>(PaperSize::A3));
                window.reset();
            }));
        dialog.settingsButton().click();
        EXPECT_TRUE(destroy.acted());
    }));
    PrintDialog::showDialog(
        *rocket, services.services(), PaperSize::A4,
        [](PrintDialog& /*dialog*/, const PrintDialog::Request& /*request*/) { return true; },
        *window);
    EXPECT_TRUE(user.acted());
    EXPECT_EQ(window, nullptr);
    EXPECT_EQ(PrintSettingsPreferences::load(services.preferences(), PaperSize::LETTER),
              PrintSettings(PaperSize::LETTER));
}

/// Questions of which the one for a colour lets go of the window @p window (as another window's
/// event may, while the colour dialog is open) and then answers a colour.
class WindowDestroyingPrompts final : public ForwardingUserPrompts
{
public:
    WindowDestroyingPrompts(UserPrompts& prompts, std::unique_ptr<QWidget>& window)
      : ForwardingUserPrompts(prompts), m_window(&window)
    {
    }

    [[nodiscard]] std::optional<QColor> askColor(QWidget* /*parent*/, const QColor& /*initial*/,
                                                 const QString& /*title*/) override
    {
        m_window->reset();
        return QColor(10, 20, 30);
    }

private:
    std::unique_ptr<QWidget>* m_window;
};

TEST_F(PrintDialogTest, SettingsStoresNothingWhenTheWindowGoesUnderAColourQuestion)
{
    TestGuiServices               services;
    const std::unique_ptr<Rocket> rocket = rocketOf(1);
    auto                          window = std::make_unique<QWidget>();
    WindowDestroyingPrompts       prompts(services.prompts(), window);
    const NextModalDialog         user(onDialog<PrintDialog>([](PrintDialog& dialog) {
        const NextModalDialog colour(onDialog<PrintSettingsDialog>(
            [](PrintSettingsDialog& settings) { settings.fillColorButton().click(); }));
        dialog.settingsButton().click();
        EXPECT_TRUE(colour.acted());
    }));
    PrintDialog::showDialog(
        *rocket, services.services().withPrompts(prompts), PaperSize::A4,
        [](PrintDialog& /*dialog*/, const PrintDialog::Request& /*request*/) { return true; },
        *window);
    EXPECT_TRUE(user.acted());
    EXPECT_EQ(window, nullptr);
    EXPECT_EQ(PrintSettingsPreferences::load(services.preferences(), PaperSize::LETTER),
              PrintSettings(PaperSize::LETTER));
}

// -------------------------------------------------------------------------------- how it closes

TEST_F(PrintDialogTest, TheHandlersAnswerDecidesWhetherItCloses)
{
    DialogCase three(3);
    ASSERT_TRUE(three.show());
    const PrintDialog& dialog = three.dialog();
    PrintTreeModel&    staged = dialog.shownModel();
    const QModelIndex  stage  = staged.index(1, 0, staged.index(0, 0));
    setTicks(staged, {stage}, false);
    // Cancelled or failed: it stays open, with its ticks.
    for (QPushButton* const button : {&dialog.previewButton(), &dialog.saveAsPdfButton()})
    {
        button->click();
        EXPECT_TRUE(dialog.isVisible());
        EXPECT_FALSE(staged.isTicked(stage));
        EXPECT_EQ(enabledOutputs(dialog), bothOutputs());
    }
    EXPECT_EQ(three.requests().size(), 2U);
    // Made: it closes.
    three.setAnswer(true);
    dialog.saveAsPdfButton().click();
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(dialog.result(), static_cast<int>(QDialog::Accepted));
    EXPECT_EQ(three.requests().size(), 3U);
}

TEST_F(PrintDialogTest, CancelEscapeAndTheCloseButtonAskForNothing)
{
    const std::vector<std::function<void(PrintDialog&)>> closings{
        [](PrintDialog& dialog) { dialog.cancelButton().click(); },
        [](PrintDialog& dialog) { QTest::keyClick(&dialog.stagedTree(), Qt::Key_Escape); },
        [](PrintDialog& dialog) { dialog.close(); },
    };
    for (const std::function<void(PrintDialog&)>& close : closings)
    {
        DialogCase three(3);
        three.setAnswer(true);
        ASSERT_TRUE(three.show());
        close(three.dialog());
        EXPECT_FALSE(three.dialog().isVisible());
        EXPECT_EQ(three.dialog().result(), static_cast<int>(QDialog::Rejected));
        EXPECT_TRUE(three.requests().empty());
    }
}

/// The widgets of @p dialog that can have the focus, but the output buttons.
[[nodiscard]] std::vector<QWidget*> otherWidgetsOf(const PrintDialog& dialog)
{
    return {&dialog.stagedTree(), &dialog.updateSimulationsCheckBox(),
            &dialog.showByStageCheckBox(), &dialog.settingsButton(), &dialog.cancelButton()};
}

TEST_F(PrintDialogTest, ReturnPressesPreviewFromEveryWidget)
{
    DialogCase three(3);
    ASSERT_TRUE(three.show());
    std::vector<QWidget*> widgets = otherWidgetsOf(three.dialog());
    widgets.push_back(&three.dialog().previewButton());
    widgets.push_back(&three.dialog().saveAsPdfButton());
    // Else Return would open the settings, which nobody here closes.
    ASSERT_FALSE(three.dialog().settingsButton().autoDefault());
    std::vector<Lines> expected;
    for (QWidget* const widget : widgets)
    {
        SCOPED_TRACE(QtStrings::toUtf8(widget->objectName()));
        widget->setFocus();
        ASSERT_TRUE(widget->hasFocus());
        QTest::keyClick(widget, Qt::Key_Return);
        expected.push_back(openedRequest("PREVIEW", "0 1 2"));
        EXPECT_EQ(three.requests(), expected);
        EXPECT_TRUE(three.dialog().isVisible());
    }
}

TEST_F(PrintDialogTest, ReturnDoesNothingWhileThereIsNothingToPrint)
{
    DialogCase three(3);
    three.setAnswer(true);
    ASSERT_TRUE(three.show());
    ASSERT_FALSE(three.dialog().settingsButton().autoDefault());
    // Also from Preview itself, which loses the focus as it is disabled.
    three.dialog().previewButton().setFocus();
    untickAll(three.dialog().shownModel());
    QWidget* const next = QApplication::focusWidget();
    ASSERT_NE(next, nullptr);
    ASSERT_NE(next, &three.dialog().previewButton());
    QTest::keyClick(next, Qt::Key_Return);
    EXPECT_TRUE(three.dialog().isVisible());
    for (QWidget* const widget : otherWidgetsOf(three.dialog()))
    {
        SCOPED_TRACE(QtStrings::toUtf8(widget->objectName()));
        widget->setFocus();
        QTest::keyClick(widget, Qt::Key_Return);
        EXPECT_TRUE(three.dialog().isVisible());
    }
    EXPECT_TRUE(three.requests().empty());
}

// --------------------------------------------------------------------------- the output buttons

// OpenRocket bug 251: there the last tick that changed decides, in whichever tree it was.
TEST_F(PrintDialogTest, TheOutputsAreEnabledWhileTheShownTreeHasATick)
{
    DialogCase         three(3);
    const PrintDialog& dialog   = three.dialog();
    PrintTreeModel&    staged   = dialog.stagedTree().printModel();
    PrintTreeModel&    unstaged = dialog.unstagedTree().printModel();
    EXPECT_EQ(enabledOutputs(dialog), bothOutputs());
    untickAll(staged);
    EXPECT_EQ(enabledOutputs(dialog), Lines{});
    // The other tree has ticks.
    dialog.showByStageCheckBox().click();
    EXPECT_EQ(enabledOutputs(dialog), bothOutputs());
    // And back.
    dialog.showByStageCheckBox().click();
    EXPECT_EQ(enabledOutputs(dialog), Lines{});
    // One tick is enough: the Monte Carlo report's.
    const QModelIndex monteCarlo = staged.index(4, 0, staged.index(0, 0));
    setTicks(staged, {monteCarlo}, true);
    EXPECT_EQ(enabledOutputs(dialog), bothOutputs());
    // A change of the hidden tree changes nothing until it shows.
    untickAll(unstaged);
    EXPECT_EQ(enabledOutputs(dialog), bothOutputs());
    dialog.showByStageCheckBox().click();
    EXPECT_EQ(enabledOutputs(dialog), Lines{});
}

// ------------------------------------------------------------------- what a handler may do

TEST_F(PrintDialogTest, ARequestWhileTheHandlerRunsIsIgnored)
{
    const TestGuiServices         services;
    const std::unique_ptr<Rocket> rocket = rocketOf(1);
    std::vector<Lines>            requests;
    const PrintDialog             dialog(
        *rocket, services.services(), PaperSize::A4,
        [&requests](const PrintDialog& asking, const PrintDialog::Request& request) {
            requests.push_back(requestLines(request));
            // As a user does in an event loop of the handler's.
            asking.saveAsPdfButton().click();
            asking.previewButton().click();
            return false;
        });
    dialog.previewButton().click();
    EXPECT_EQ(requests, std::vector<Lines>{openedRequest("PREVIEW", "0")});
    // Once it has returned, the next one is taken.
    dialog.saveAsPdfButton().click();
    EXPECT_EQ(requests,
              (std::vector<Lines>{openedRequest("PREVIEW", "0"), openedRequest("PDF_FILE", "0")}));
}

/// Shows a print dialog over a window, lets @p press press Preview in it, and its handler destroy
/// the window (and the dialog with it) and then do @p after with a text of 200 characters it
/// captured and with its request: whoever reads freed memory there fails under AddressSanitizer.
void destroyTheWindowInTheHandler(
    std::function<void(PrintDialog&)>                                           press,
    const std::function<void(const std::string&, const PrintDialog::Request&)>& after)
{
    const TestGuiServices         services;
    const std::unique_ptr<Rocket> rocket = rocketOf(1);
    auto                          window = std::make_unique<QWidget>();
    const NextModalDialog         user(onDialog<PrintDialog>(std::move(press)));
    PrintDialog::showDialog(
        *rocket, services.services(), PaperSize::A4,
        [&window, &after, captured = std::string(200, 'x')](PrintDialog&                dialog,
                                                            const PrintDialog::Request& request) {
            const QPointer<PrintDialog> alive(&dialog);
            window.reset();
            EXPECT_TRUE(alive.isNull());
            after(captured, request);
            return true;
        },
        *window);
    EXPECT_TRUE(user.acted());
    EXPECT_EQ(window, nullptr);
}

void clickPreview(const PrintDialog& dialog)
{
    dialog.previewButton().click();
}

TEST_F(PrintDialogTest, AHandlerMayDestroyTheWindowAndGoOn)
{
    const std::vector<std::function<void(const PrintDialog&)>> presses{
        clickPreview,
        // Return in the tree: the key's event goes on in widgets that are gone.
        [](const PrintDialog& dialog) {
            dialog.unstagedTree().setFocus();
            QTest::keyClick(&dialog.unstagedTree(), Qt::Key_Return);
        },
    };
    for (const std::function<void(const PrintDialog&)>& press : presses)
    {
        std::string read;
        Lines       request;
        destroyTheWindowInTheHandler(press, [&read, &request](const std::string&          captured,
                                                              const PrintDialog::Request& asked) {
            read    = captured;
            request = requestLines(asked);
        });
        EXPECT_EQ(read, std::string(200, 'x'));
        EXPECT_EQ(request, openedRequest("PREVIEW", "0"));
    }
}

TEST_F(PrintDialogTest, AHandlerMayDestroyTheWindowAndThrow)
{
    const RecordingGuardHook hook;
    destroyTheWindowInTheHandler(
        clickPreview, [](const std::string& captured, const PrintDialog::Request& /*asked*/) {
            throw std::runtime_error(captured);
        });
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().message, QString(200, u'x'));
}

/// A handler that throws at its first call and makes its output at the next.
class ThrowingHandler final
{
public:
    explicit ThrowingHandler(int& calls) : m_calls(&calls) { }

    [[nodiscard]] bool operator()(PrintDialog& /*dialog*/,
                                  const PrintDialog::Request& /*request*/) const
    {
        ++*m_calls;
        if (*m_calls == 1)
        {
            throw std::runtime_error("no printer today");
        }
        return true;
    }

private:
    int* m_calls;
};

TEST_F(PrintDialogTest, WhatAHandlerThrowsIsReportedAndTheDialogStaysUsable)
{
    const TestGuiServices         services;
    const std::unique_ptr<Rocket> rocket = rocketOf(1);
    int                           calls  = 0;
    PrintDialog dialog(*rocket, services.services(), PaperSize::A4, ThrowingHandler(calls));
    dialog.show();
    const RecordingGuardHook hook;
    dialog.previewButton().click();
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::EXCEPTION);
    EXPECT_EQ(hook.failures().front().message, QStringLiteral("no printer today"));
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("Print dialog"));
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_EQ(enabledOutputs(dialog), bothOutputs());
    dialog.previewButton().click();
    EXPECT_EQ(calls, 2);
    EXPECT_EQ(hook.failures().size(), 1U);
    EXPECT_FALSE(dialog.isVisible());
}

/// The dialog showDialog() showed.
struct ShownOnce
{
    /// Null once it is destroyed.
    QPointer<PrintDialog> dialog;
    /// While it was open.
    QPointer<QWidget>  parent;
    Qt::WindowModality modality{Qt::NonModal};
    /// What its handler was asked, with the dialog still open.
    std::vector<Lines> requests;
};

/// showDialog() over @p window, where the user presses Save as PDF, which is made.
[[nodiscard]] ShownOnce saveAsPdfOver(QWidget& window)
{
    const TestGuiServices         services;
    const std::unique_ptr<Rocket> rocket = rocketOf(3);
    ShownOnce                     shown;
    const NextModalDialog         user(onDialog<PrintDialog>([&shown](PrintDialog& dialog) {
        shown.dialog   = &dialog;
        shown.parent   = dialog.parentWidget();
        shown.modality = dialog.windowModality();
        dialog.saveAsPdfButton().click();
    }));
    PrintDialog::showDialog(
        *rocket, services.services(), PaperSize::A4,
        [&shown](const PrintDialog& dialog, const PrintDialog::Request& request) {
            EXPECT_EQ(&dialog, shown.dialog.data());
            EXPECT_TRUE(dialog.isVisible());
            shown.requests.push_back(requestLines(request));
            return true;
        },
        window);
    EXPECT_TRUE(user.acted());
    return shown;
}

TEST_F(PrintDialogTest, ShowDialogIsModalOverItsWindowAndReturnsWhenItIsClosed)
{
    QWidget         window;
    const ShownOnce shown = saveAsPdfOver(window);
    EXPECT_EQ(shown.parent, &window);
    EXPECT_EQ(shown.modality, Qt::ApplicationModal);
    EXPECT_EQ(shown.requests, std::vector<Lines>{openedRequest("PDF_FILE", "0 1 2")});
    // Its window does not keep it.
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(shown.dialog.isNull());
}

TEST_F(PrintDialogTest, ShowDialogOverAWindowThatIsGoingReturnsWithoutARequest)
{
    // A closed window (its deleteLater() pending) goes in the dialog's own event loop.
    const TestGuiServices         services;
    const std::unique_ptr<Rocket> rocket = rocketOf(1);
    const QPointer<QWidget>       window(std::make_unique<QWidget>().release());
    window->deleteLater();
    bool asked = false;
    PrintDialog::showDialog(
        *rocket, services.services(), PaperSize::A4,
        [&asked](PrintDialog& /*dialog*/, const PrintDialog::Request& /*request*/) {
            asked = true;
            return true;
        },
        *window);
    EXPECT_TRUE(window.isNull());
    EXPECT_FALSE(asked);
}

}  // namespace

}  // namespace QtRocket::Gui

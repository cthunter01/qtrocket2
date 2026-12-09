// The design view's display settings in their design window: the footer's "View settings" opens
// DisplaySettingsDialog over the window (WindowManager), and the steps a user takes there against
// the transcript of OpenRocket's own dialog that the probe tools/openrocket-probes/display-settings
// printed (its DESIGN blocks over the example "A simple model rocket" loaded from its file, saved;
// the STEP and STATE lines, pinned by hand), with QtRocket's results where it fixes OpenRocket bugs
// 91, 92 and 93; then its block LIVE3D (Live3DProbe: the dialog over a window whose 3D view is
// live, the STEP and STATE3D lines, pinned by hand), replayed on the window's 3D view over the
// tests' headless backend, with QtRocket's results where it fixes OpenRocket bug 122: "view 3D
// Finished" and "view Side view" are the design view's view combo box's choices (Milestone 6 run
// 4; run 3 made the window's 3D view and started and stopped it by hand).
#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QApplication>
#include <QChar>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QLabel>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "dialogs/DisplaySettingsTestSupport.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "exit/DesignTabChecklist.h"
#include "goldens/DesignTabPins.h"
#include "goldens/GoldenExamples.h"

namespace QtRocket::Gui
{

namespace
{

using Item                = DesignViewColors::Item;
using LastWindowBehaviour = WindowManager::LastWindowBehaviour;
using Kind                = Gui::Test::ScriptedUserPrompts::Kind;

/// The title of the probe's window (BasicFrame.setTitle() without the modified mark).
constexpr std::string_view kExampleTitle = "A simple model rocket (A simple model rocket.ork)";
/// A colour or a default that is not stored.
constexpr std::string_view kNone = "none";
/// The probe's step after each dialog: RocketPanel.showDisplaySettingsDialog()'s updates; in
/// QtRocket also the window's title (WindowManager).
constexpr std::string_view kAfterTheDialog =
    "after the dialog (RocketPanel.updateBackgroundColors(), updateTextColors())";

/// Delivers the posted events until the window, its layouts and its figure are done.
void settleDisplayWindow()
{
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QApplication::processEvents();
    }
}

/// The dialog's 3D rows of a design without 3D colours of its own (the theme's, light).
constexpr std::string_view kTheme3DRows = "ffffffff/- ff000000/-";

/// The window's state after a step, as the probe's STATE line prints it; the setters for an
/// expected state give the parts that are not the window's at its start. The probe's designs
/// leave the 3D colours as they are: none stored, the theme's shown.
struct WindowState
{
    /// The dialog's four rows, "<colour>/<reset or ->" each; empty without a dialog.
    std::string buttons;
    /// The document's two 2D colours, as stored ("none" for none).
    std::string_view documentBackground = kNone;
    std::string_view documentText       = kNone;
    /// The document's two 3D colours, as stored.
    std::string_view documentBackground3D = kNone;
    std::string_view documentText3D       = kNone;
    /// The application's two 2D defaults, as stored.
    std::string_view defaultBackground = kNone;
    std::string_view defaultText       = kNone;
    /// The application's two 3D defaults, as stored.
    std::string_view defaultBackground3D = kNone;
    std::string_view defaultText3D       = kNone;
    /// The figure's background.
    std::string_view figure = "ffffffff";
    bool             saved  = true;
    /// Whether the title has the modified mark.
    bool marked = false;

    /// The dialog's 2D rows @p rows and its 3D rows @p rows3D.
    WindowState& withButtons(std::string_view rows, std::string_view rows3D = kTheme3DRows)
    {
        buttons = std::string(rows) + " " + std::string(rows3D);
        return *this;
    }
    WindowState& withDocument(std::string_view background, std::string_view text = kNone)
    {
        documentBackground = background;
        documentText       = text;
        return *this;
    }
    WindowState& withDefaults(std::string_view background, std::string_view text = kNone)
    {
        defaultBackground = background;
        defaultText       = text;
        return *this;
    }
    WindowState& withFigure(std::string_view background)
    {
        figure = background;
        return *this;
    }
    /// Changed since the save: unsaved, and the title marked.
    WindowState& modified()
    {
        saved  = false;
        marked = true;
        return *this;
    }
    /// The title marked (a saved design before the window renews its title).
    WindowState& markedTitle()
    {
        marked = true;
        return *this;
    }
};

/// The probe's STATE line of @p state.
[[nodiscard]] std::string displayStateLine(const WindowState& state)
{
    std::string line = "STATE ";
    if (!state.buttons.empty())
    {
        line += "buttons " + std::string(state.buttons) + " | ";
    }
    line += "document RocketPanel.2DBackgroundColor=" + std::string(state.documentBackground) +
            " RocketPanel.2DTextColor=" + std::string(state.documentText) +
            " RocketPanel.3DBackgroundColor=" + std::string(state.documentBackground3D) +
            " RocketPanel.3DTextColor=" + std::string(state.documentText3D) +
            " | application DesignView.default2DBackgroundColor=" +
            std::string(state.defaultBackground) +
            " DesignView.default2DTextColor=" + std::string(state.defaultText) +
            " DesignView.default3DBackgroundColor=" + std::string(state.defaultBackground3D) +
            " DesignView.default3DTextColor=" + std::string(state.defaultText3D) +
            " | figure background=" + std::string(state.figure) +
            " saved=" + (state.saved ? "true" : "false") + " title=[" + (state.marked ? "*" : "") +
            std::string(kExampleTitle) + "]";
    return line;
}

/// A transcript as the probe prints it: STEP and STATE lines, MESSAGE lines before the STEP of the
/// click that showed them.
class DisplayTranscript
{
public:
    void dialog(std::string_view name) { m_lines.push_back("DIALOG " + std::string(name)); }
    void step(std::string_view name, const WindowState& state)
    {
        m_lines.push_back("STEP " + std::string(name));
        m_lines.push_back(displayStateLine(state));
    }
    void message(std::string_view title, std::string_view text, std::string_view type)
    {
        m_lines.push_back("MESSAGE title=[" + std::string(title) + "] message=[" +
                          std::string(text) + "] type=" + std::string(type));
    }
    void add(std::string line) { m_lines.push_back(std::move(line)); }

    [[nodiscard]] const std::vector<std::string>& lines() const noexcept { return m_lines; }

private:
    std::vector<std::string> m_lines;
};

/// The dialog shown by a NextModalDialog's action, or none (a test failure, and it is closed).
[[nodiscard]] DisplaySettingsDialog* shownDisplayDialog(QWidget& shown)
{
    auto* const dialog = qobject_cast<DisplaySettingsDialog*>(&shown);
    if (dialog == nullptr)
    {
        ADD_FAILURE() << "not the display settings: " << shown.objectName().toStdString();
        shown.close();
    }
    return dialog;
}

/// A window of a window manager over test services and a clipboard of the test's own, on the
/// example "A simple model rocket" loaded from its file and saved (the probe's BasicFrame), and
/// the transcript of the steps taken in it.
class DisplaySettingsWindowTest : public Gui::Test::GuiTest
{
protected:
    /// What a test does in the open dialog.
    using Steps = std::function<void(DisplaySettingsDialog&)>;

    void SetUp() override
    {
        GuiTest::SetUp();
        // The probe's THEME line: the factory defaults its STATE lines show.
        ASSERT_EQ(ThemeColors::color(ThemeColors::Key::BACKGROUND), QColor(0xff, 0xff, 0xff));
        ASSERT_EQ(ThemeColors::color(ThemeColors::Key::TEXT), QColor(0, 0, 0));
        const QtRocket::Test::GoldenExample* const example =
            QtRocket::Test::findGoldenExample("A simple model rocket.ork");
        ASSERT_NE(example, nullptr);
        Result<LoadedDocument> loaded = QtRocket::Test::loadGoldenExample(*example);
        ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
        loaded->document->setFile(example->path(QtRocket::Test::ExampleSource::ORIGINAL));
        prepareDocument(loaded->document->getDocumentPreferences());
        loaded->document->setSaved(true);
        m_manager = std::make_unique<WindowManager>(m_services.services(), m_clipboard,
                                                    LastWindowBehaviour::EXIT);
        m_window  = &m_manager->addDocument(std::move(loaded->document));
        settleDisplayWindow();
        step(windowMadeStep());
    }

    void TearDown() override
    {
        m_manager = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    [[nodiscard]] MainWindow&    window() const { return *m_window; }
    [[nodiscard]] RocketPanel&   panel() const { return *window().componentRocketPanel(); }
    [[nodiscard]] WindowManager& manager() const { return *m_manager; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept
    {
        return m_services.prompts();
    }
    [[nodiscard]] Gui::Test::TestGuiServices& services() noexcept { return m_services; }
    [[nodiscard]] DisplayTranscript&          transcript() noexcept { return m_transcript; }

    /// Opens the dialog through the footer's "View settings" and does @p steps in it (the probe's
    /// DIALOG @p name: its "opened" step first, the step after the dialog last); @p steps must
    /// close it.
    void inDialog(std::string_view name, const Steps& steps)
    {
        m_transcript.dialog(name);
        const Gui::Test::NextModalDialog act{[this, &steps](QWidget& shown) {
            DisplaySettingsDialog* const dialog = shownDisplayDialog(shown);
            if (dialog == nullptr)
            {
                return;
            }
            step("opened", dialog);
            steps(*dialog);
            if (dialog->isVisible())
            {
                ADD_FAILURE() << "the steps left the dialog open";
                dialog->close();
            }
        }};
        panel().configureDisplayButton().click();
        EXPECT_TRUE(act.acted());
        step(afterTheDialogStep());
    }

    /// The probe's step @p name, done: its messages, then STEP and STATE.
    void step(std::string_view name, const DisplaySettingsDialog* dialog = nullptr)
    {
        const std::vector<Gui::Test::ScriptedUserPrompts::Prompt>& shown = prompts().prompts();
        for (std::size_t index = m_promptsSeen; index < shown.size(); ++index)
        {
            const Gui::Test::ScriptedUserPrompts::Prompt& prompt = shown.at(index);
            if (prompt.kind == Kind::MESSAGE || prompt.kind == Kind::YES_NO)
            {
                m_transcript.message(QtStrings::toUtf8(prompt.title),
                                     QtStrings::toUtf8(prompt.texts.mid(1).join(QChar(u'\n'))),
                                     QtStrings::toUtf8(prompt.texts.value(0)));
            }
        }
        m_promptsSeen = shown.size();
        m_transcript.add("STEP " + std::string(name));
        m_transcript.add(stateLine(dialog));
    }

    /// The probe's "choose <button> r,g,b,a": the colour question answered with @p color.
    void choose(const DisplaySettingsDialog& dialog, Item item, const QColor& color)
    {
        prompts().answerColor(color);
        ColorChooserButton& button = dialog.colorButton(item);
        button.click();
        step("choose " + QtStrings::toUtf8(button.objectName()) + " " +
                 std::to_string(color.red()) + "," + std::to_string(color.green()) + "," +
                 std::to_string(color.blue()) + "," + std::to_string(color.alpha()),
             &dialog);
    }
    /// The probe's "click <button>" of a button of the dialog that leaves it open.
    void click(const DisplaySettingsDialog& dialog, QPushButton& button)
    {
        button.click();
        step("click " + QtStrings::toUtf8(button.objectName()), &dialog);
    }
    /// The probe's "click Save as Default" (its name for the button).
    void clickSaveAsDefault(const DisplaySettingsDialog& dialog)
    {
        dialog.saveAsDefaultButton().click();
        step("click Save as Default", &dialog);
    }
    /// The probe's "click OK", "click Cancel" and "close button (WINDOW_CLOSING)", which close the
    /// dialog.
    void clickOk(const DisplaySettingsDialog& dialog)
    {
        dialog.okButton().click();
        step("click OK");
    }
    void clickCancel(const DisplaySettingsDialog& dialog)
    {
        dialog.cancelButton().click();
        step("click Cancel");
    }
    void closeButton(DisplaySettingsDialog& dialog)
    {
        dialog.close();
        step("close button (WINDOW_CLOSING)");
    }

    /// The preferences the probe's design holds when its window is made (none).
    virtual void prepareDocument(DocumentPreferences& /*preferences*/) { }
    /// The probe's first step's name.
    [[nodiscard]] virtual std::string_view windowMadeStep() const { return "the window made"; }
    /// The probe's step after each dialog.
    [[nodiscard]] virtual std::string_view afterTheDialogStep() const { return kAfterTheDialog; }

    /// The STATE line of now: @p dialog's buttons (none without), the stored colours, the figure,
    /// the saved state and the title.
    [[nodiscard]] virtual std::string stateLine(const DisplaySettingsDialog* dialog)
    {
        std::string buttons;
        if (dialog != nullptr)
        {
            for (const Item item : DisplaySettingsDialog::kColorItems)
            {
                buttons +=
                    (buttons.empty() ? "" : " ") +
                    Gui::Test::displaySettingsColorText(dialog->colorButton(item).selectedColor()) +
                    (dialog->resetButton(item).isEnabled() ? "/reset" : "/-");
            }
        }
        const DocumentPreferences& document = window().document().getDocumentPreferences();
        const std::string          documentBackground =
            document.getString(DesignViewColors::documentKey(Item::BACKGROUND_2D), kNone);
        const std::string documentText =
            document.getString(DesignViewColors::documentKey(Item::TEXT_2D), kNone);
        const std::string defaultBackground = m_services.preferences().getString(
            DesignViewColors::applicationDefaultKey(Item::BACKGROUND_2D), kNone);
        const std::string defaultText = m_services.preferences().getString(
            DesignViewColors::applicationDefaultKey(Item::TEXT_2D), kNone);
        const std::string documentBackground3D =
            document.getString(DesignViewColors::documentKey(Item::BACKGROUND_3D), kNone);
        const std::string documentText3D =
            document.getString(DesignViewColors::documentKey(Item::TEXT_3D), kNone);
        const std::string defaultBackground3D = m_services.preferences().getString(
            DesignViewColors::applicationDefaultKey(Item::BACKGROUND_3D), kNone);
        const std::string defaultText3D = m_services.preferences().getString(
            DesignViewColors::applicationDefaultKey(Item::TEXT_3D), kNone);
        const std::string figure =
            Gui::Test::displaySettingsColorText(panel().figure().backgroundColor());
        WindowState state;
        state.buttons              = buttons;
        state.documentBackground   = documentBackground;
        state.documentText         = documentText;
        state.documentBackground3D = documentBackground3D;
        state.documentText3D       = documentText3D;
        state.defaultBackground    = defaultBackground;
        state.defaultText          = defaultText;
        state.defaultBackground3D  = defaultBackground3D;
        state.defaultText3D        = defaultText3D;
        state.figure               = figure;
        state.saved                = window().document().isSaved();
        state.marked               = isTitleMarked();
        return displayStateLine(state);
    }

    /// Whether the window's title has the modified mark; its text is BasicFrame's, without the mark
    /// ("*" for a modified design, Qt's "[*]" placeholder).
    [[nodiscard]] bool isTitleMarked() const
    {
        QString title = window().windowTitle();
        title.remove(QStringLiteral("[*]"));
        EXPECT_EQ(QtStrings::toUtf8(title), kExampleTitle);
        return window().isWindowModified();
    }

private:
    Gui::Test::TestGuiServices     m_services;
    OpenRocketClipboard            m_clipboard;
    std::unique_ptr<WindowManager> m_manager;
    MainWindow*                    m_window = nullptr;
    DisplayTranscript              m_transcript;
    std::size_t                    m_promptsSeen = 0;
};

/// Expects @p dialog to be the probe's dialog (its DIALOG line: the title, the modality, OK the
/// default button; its whole DESIGN walk: the 2D and 3D rows, the disabled "3D Rendering" box with
/// its hint, the Advanced tab) over @p window.
void expectJavasDialogOver(const DisplaySettingsDialog& dialog, const MainWindow& window)
{
    EXPECT_EQ(dialog.parentWidget(), &window);
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Design View Display Settings"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    EXPECT_TRUE(dialog.okButton().isDefault());
    Gui::Test::expectSameLines(Gui::Test::displaySettingsWalk(dialog),
                               Gui::Test::javaDisplaySettingsWalk());
}

/// The expected transcript's first step: the window made, nothing stored.
[[nodiscard]] DisplayTranscript windowMadeTranscript()
{
    DisplayTranscript expected;
    expected.step("the window made", {});
    return expected;
}

// ============================================================================ the requests

TEST_F(DisplaySettingsWindowTest, ViewSettingsOpensJavasDialogOverTheWindow)
{
    // The probe's DESIGN walk: its DIALOG line (the title, the modality, OK the default button)
    // and its whole walk (the 2D and 3D rows, the disabled "3D Rendering" box with its hint, the
    // Advanced tab); the dialog is the window's.
    inDialog("walk", [this](DisplaySettingsDialog& dialog) {
        expectJavasDialogOver(dialog, window());
        clickCancel(dialog);
    });
    DisplayTranscript expected = windowMadeTranscript();
    expected.dialog("walk");
    expected.step("opened", WindowState().withButtons("ffffffff/- ff000000/-"));
    expected.step("click Cancel", {});
    expected.step(kAfterTheDialog, {});
    Gui::Test::expectSameLines(transcript().lines(), expected.lines());
    // The dialog went with its call.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(window().findChildren<DisplaySettingsDialog*>().isEmpty());
}

TEST_F(DisplaySettingsWindowTest, TheWindowClosedWhileTheDialogIsOpenTakesItAlong)
{
    // The window closed (its design saved: no question) while the dialog is open: the dialog goes
    // with it, and nothing of the window is touched after it.
    RocketPanel&                     shownPanel = panel();
    const QPointer<MainWindow>       alive(&window());
    const QPointer<RocketPanel>      view(&shownPanel);
    const Gui::Test::NextModalDialog close{[this](QWidget& /*shown*/) {
        EXPECT_TRUE(manager().close(window()));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }};
    shownPanel.configureDisplayButton().click();
    EXPECT_TRUE(close.acted());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(alive.isNull());
    EXPECT_TRUE(view.isNull());
    EXPECT_EQ(manager().windowCount(), 0U);
}

// ============================================================================ the probe's designs

TEST_F(DisplaySettingsWindowTest, ChoicesWithoutAnApplicationDefault)
{
    // DESIGN no application default: colours chosen (the theme's own, a translucent one: stored
    // without its alpha), the resets, OK, then Cancel of a design that was not saved at open.
    // QtRocket's results are OpenRocket's.
    inDialog("choices", [this](DisplaySettingsDialog& dialog) {
        choose(dialog, Item::BACKGROUND_2D, QColor(1, 2, 3, 255));
        choose(dialog, Item::BACKGROUND_2D, QColor(255, 255, 255, 255));
        choose(dialog, Item::BACKGROUND_2D, QColor(10, 20, 30, 128));
        click(dialog, dialog.resetButton(Item::BACKGROUND_2D));
        choose(dialog, Item::TEXT_2D, QColor(200, 0, 200, 255));
        click(dialog, dialog.resetButton(Item::TEXT_2D));
        choose(dialog, Item::TEXT_2D, QColor(0, 0, 0, 255));
        choose(dialog, Item::BACKGROUND_2D, QColor(40, 50, 60, 255));
        clickOk(dialog);
    });
    inDialog("reopened", [this](DisplaySettingsDialog& dialog) { clickCancel(dialog); });

    constexpr std::string_view kThemeRows = "ffffffff/- ff000000/-";
    DisplayTranscript          expected   = windowMadeTranscript();
    expected.dialog("choices");
    expected.step("opened", WindowState().withButtons(kThemeRows));
    expected.step("choose color2DButton 1,2,3,255", WindowState()
                                                        .withButtons("ff010203/reset ff000000/-")
                                                        .withDocument("1,2,3")
                                                        .withFigure("ff010203")
                                                        .modified());
    expected.step("choose color2DButton 255,255,255,255",
                  WindowState().withButtons(kThemeRows).modified());
    expected.step("choose color2DButton 10,20,30,128", WindowState()
                                                           .withButtons("800a141e/reset ff000000/-")
                                                           .withDocument("10,20,30")
                                                           .withFigure("ff0a141e")
                                                           .modified());
    expected.step("click reset2DBgButton", WindowState().withButtons(kThemeRows).modified());
    expected.step("choose textColor2DButton 200,0,200,255",
                  WindowState()
                      .withButtons("ffffffff/- ffc800c8/reset")
                      .withDocument(kNone, "200,0,200")
                      .modified());
    expected.step("click reset2DTextButton", WindowState().withButtons(kThemeRows).modified());
    expected.step("choose textColor2DButton 0,0,0,255",
                  WindowState().withButtons(kThemeRows).modified());
    const WindowState chosen =
        WindowState().withDocument("40,50,60").withFigure("ff28323c").modified();
    WindowState withButtons = chosen;
    withButtons.withButtons("ff28323c/reset ff000000/-");
    expected.step("choose color2DButton 40,50,60,255", withButtons);
    expected.step("click OK", chosen);
    expected.step(kAfterTheDialog, chosen);
    expected.dialog("reopened");
    expected.step("opened", withButtons);
    expected.step("click Cancel", chosen);
    expected.step(kAfterTheDialog, chosen);
    Gui::Test::expectSameLines(transcript().lines(), expected.lines());
}

TEST_F(DisplaySettingsWindowTest, CancelOfASavedDesignRenewsTheTitle)
{
    // DESIGN cancel on a saved design: Cancel and the close button put the colours back and mark
    // the design saved. OpenRocket bug 93: OpenRocket's title kept its "*" after the dialog; the
    // design window renews it (in the step after the dialog).
    inDialog("change then Cancel", [this](DisplaySettingsDialog& dialog) {
        choose(dialog, Item::BACKGROUND_2D, QColor(1, 2, 3, 255));
        choose(dialog, Item::TEXT_2D, QColor(4, 5, 6, 255));
        clickCancel(dialog);
    });
    inDialog("change then the close button", [this](DisplaySettingsDialog& dialog) {
        choose(dialog, Item::BACKGROUND_2D, QColor(7, 8, 9, 255));
        closeButton(dialog);
    });

    DisplayTranscript expected = windowMadeTranscript();
    expected.dialog("change then Cancel");
    expected.step("opened", WindowState().withButtons("ffffffff/- ff000000/-"));
    expected.step("choose color2DButton 1,2,3,255", WindowState()
                                                        .withButtons("ff010203/reset ff000000/-")
                                                        .withDocument("1,2,3")
                                                        .withFigure("ff010203")
                                                        .modified());
    expected.step("choose textColor2DButton 4,5,6,255",
                  WindowState()
                      .withButtons("ff010203/reset ff040506/reset")
                      .withDocument("1,2,3", "4,5,6")
                      .withFigure("ff010203")
                      .modified());
    // The dialog has closed; the title is renewed once the window gets the dialog back.
    expected.step("click Cancel", WindowState().markedTitle());
    // OpenRocket bug 93 fixed: OpenRocket's title is "*A simple model rocket ...".
    expected.step(kAfterTheDialog, {});
    expected.dialog("change then the close button");
    // OpenRocket: the title's "*" (bug 93).
    expected.step("opened", WindowState().withButtons("ffffffff/- ff000000/-"));
    expected.step("choose color2DButton 7,8,9,255", WindowState()
                                                        .withButtons("ff070809/reset ff000000/-")
                                                        .withDocument("7,8,9")
                                                        .withFigure("ff070809")
                                                        .modified());
    expected.step("close button (WINDOW_CLOSING)", WindowState().markedTitle());
    expected.step(kAfterTheDialog, {});
    Gui::Test::expectSameLines(transcript().lines(), expected.lines());
}

TEST_F(DisplaySettingsWindowTest, CancelKeepsADecalEditedMeanwhileUnsaved)
{
    // A lost change found while porting (the join review of M5 run 2, integration-0): the decal
    // editor's save of a decal image fires TEXTURE_CHANGE through the decal file watcher while
    // the dialog is open (the application's watcher polls on during the dialog's event loop).
    // OpenRocket's Cancel marked the design saved all the same (DisplaySettingsDialog.java:96,
    // 170-171), so that closing the window asked nothing and the edited decal was lost. QtRocket's
    // Cancel puts the dialog's colours back and leaves the design unsaved, the title's "*" kept.
    const std::vector<std::shared_ptr<DecalImage>> decals = window().document().getDecalList();
    ASSERT_FALSE(decals.empty());
    const std::shared_ptr<DecalImage>& edited = decals.front();
    services().decalFileWatcher().watch(edited, std::filesystem::path("edited.png"));
    inDialog("a decal edited meanwhile", [this, &edited](DisplaySettingsDialog& dialog) {
        choose(dialog, Item::BACKGROUND_2D, QColor(1, 2, 3, 255));
        EXPECT_TRUE(dialog.isOriginallySaved());
        EXPECT_TRUE(services().decalFileWatcher().fire(*edited));
        EXPECT_FALSE(dialog.isOriginallySaved());
        step("the decal's file saved in its editor (the watcher fires)", &dialog);
        clickCancel(dialog);
    });

    const WindowState chosen   = WindowState()
                                     .withButtons("ff010203/reset ff000000/-")
                                     .withDocument("1,2,3")
                                     .withFigure("ff010203")
                                     .modified();
    DisplayTranscript expected = windowMadeTranscript();
    expected.dialog("a decal edited meanwhile");
    expected.step("opened", WindowState().withButtons("ffffffff/- ff000000/-"));
    expected.step("choose color2DButton 1,2,3,255", chosen);
    expected.step("the decal's file saved in its editor (the watcher fires)", chosen);
    // The colours put back, the design left unsaved (OpenRocket: saved again).
    expected.step("click Cancel", WindowState().modified());
    expected.step(kAfterTheDialog, WindowState().modified());
    Gui::Test::expectSameLines(transcript().lines(), expected.lines());
}

TEST_F(DisplaySettingsWindowTest, AnApplicationDefaultIsTheColourWithoutTheDocumentsOwn)
{
    // DESIGN application default: the 2D background's application default red, then the probe's
    // dialogs, with QtRocket's fixes. OpenRocket bug 91: OpenRocket's reset was enabled without a
    // colour of the document's own and showed white (the theme's) until OK, then red; QtRocket's
    // is disabled. OpenRocket bug 92: OpenRocket's choice of white (the theme's) stored nothing
    // and showed red; QtRocket stores it and shows it. Then a dialog of QtRocket's own: a colour of
    // the document's own reset with the application default.
    services().preferences().putString(GuiPreferenceKeys::kDefault2dBackgroundColor, "255,0,0");
    panel().updateBackgroundColors();
    step("application default 255,0,0 set, RocketPanel.updateBackgroundColors()");
    inDialog("reset to factory default, OK", [this](DisplaySettingsDialog& dialog) {
        EXPECT_FALSE(dialog.resetButton(Item::BACKGROUND_2D).isEnabled());
        click(dialog, dialog.resetButton(Item::BACKGROUND_2D));
        clickOk(dialog);
    });
    inDialog("reopened, the theme's colour", [this](DisplaySettingsDialog& dialog) {
        choose(dialog, Item::BACKGROUND_2D, QColor(1, 2, 3, 255));
        choose(dialog, Item::BACKGROUND_2D, QColor(255, 255, 255, 255));
        clickCancel(dialog);
    });
    inDialog("a colour of its own reset", [this](DisplaySettingsDialog& dialog) {
        choose(dialog, Item::BACKGROUND_2D, QColor(1, 2, 3, 255));
        click(dialog, dialog.resetButton(Item::BACKGROUND_2D));
        clickOk(dialog);
    });

    DisplayTranscript expected   = windowMadeTranscript();
    const WindowState redView    = WindowState().withDefaults("255,0,0").withFigure("ffff0000");
    WindowState       redButtons = redView;
    redButtons.withButtons("ffff0000/- ff000000/-");
    expected.step("application default 255,0,0 set, RocketPanel.updateBackgroundColors()", redView);
    expected.dialog("reset to factory default, OK");
    // OpenRocket: "ffff0000/reset", and after the reset "ffffffff/-" with a white figure until
    // the dialog has closed (bug 91).
    expected.step("opened", redButtons);
    expected.step("click reset2DBgButton", redButtons);
    expected.step("click OK", redView);
    expected.step(kAfterTheDialog, redView);
    expected.dialog("reopened, the theme's colour");
    expected.step("opened", redButtons);
    expected.step("choose color2DButton 1,2,3,255", WindowState()
                                                        .withButtons("ff010203/reset ff000000/-")
                                                        .withDocument("1,2,3")
                                                        .withDefaults("255,0,0")
                                                        .withFigure("ff010203")
                                                        .modified());
    // OpenRocket: "ffffffff/-", nothing stored and a red figure (bug 92).
    expected.step("choose color2DButton 255,255,255,255",
                  WindowState()
                      .withButtons("ffffffff/reset ff000000/-")
                      .withDocument("255,255,255")
                      .withDefaults("255,0,0")
                      .modified());
    WindowState cancelled = redView;
    expected.step("click Cancel", cancelled.markedTitle());
    // OpenRocket: the title's "*" (bug 93).
    expected.step(kAfterTheDialog, redView);
    expected.dialog("a colour of its own reset");
    expected.step("opened", redButtons);
    expected.step("choose color2DButton 1,2,3,255", WindowState()
                                                        .withButtons("ff010203/reset ff000000/-")
                                                        .withDocument("1,2,3")
                                                        .withDefaults("255,0,0")
                                                        .withFigure("ff010203")
                                                        .modified());
    // Bug 91 fixed: the reset shows the application's default at once, and is disabled.
    WindowState reset = redButtons;
    expected.step("click reset2DBgButton", reset.modified());
    WindowState kept = redView;
    kept.modified();
    expected.step("click OK", kept);
    expected.step(kAfterTheDialog, kept);
    Gui::Test::expectSameLines(transcript().lines(), expected.lines());
}

TEST_F(DisplaySettingsWindowTest, SaveAsDefault)
{
    // DESIGN save as default: at the defaults the message four times (from the third on the
    // "funny" text); after a change the question (No, then Yes and "Settings Saved"); with the
    // application default the theme's colour chosen (bug 92: QtRocket stores it in the design)
    // and saved as the default, which removes it.
    inDialog("at the defaults", [this](DisplaySettingsDialog& dialog) {
        clickSaveAsDefault(dialog);
        clickSaveAsDefault(dialog);
        clickSaveAsDefault(dialog);
        clickSaveAsDefault(dialog);
        clickCancel(dialog);
    });
    inDialog("after a change", [this](DisplaySettingsDialog& dialog) {
        choose(dialog, Item::BACKGROUND_2D, QColor(1, 2, 3, 255));
        prompts().answerYesNo(false);
        clickSaveAsDefault(dialog);
        prompts().answerYesNo(true);
        clickSaveAsDefault(dialog);
        clickCancel(dialog);
    });
    inDialog("the theme's colours with application defaults",
             [this](DisplaySettingsDialog& dialog) {
                 choose(dialog, Item::BACKGROUND_2D, QColor(255, 255, 255, 255));
                 prompts().answerYesNo(true);
                 clickSaveAsDefault(dialog);
                 clickCancel(dialog);
             });

    constexpr std::string_view kAlreadyTitle = "Already Using Defaults";
    constexpr std::string_view kAlready =
        "Your current settings are already at their default values.";
    constexpr std::string_view kFunny =
        "Your settings are already at default. Are you testing if something will happen if you "
        "keep pressing this button? Well, it worked!";
    constexpr std::string_view kQuestionTitle = "Save as Default";
    constexpr std::string_view kQuestion =
        "Save the current display settings as default for all new designs?";
    constexpr std::string_view kSavedTitle = "Settings Saved";
    constexpr std::string_view kSaved =
        "Display settings have been saved as default for new designs.";
    const WindowState atDefaults = WindowState().withButtons("ffffffff/- ff000000/-");

    DisplayTranscript expected = windowMadeTranscript();
    expected.dialog("at the defaults");
    expected.step("opened", atDefaults);
    expected.message(kAlreadyTitle, kAlready, "INFORMATION");
    expected.step("click Save as Default", atDefaults);
    expected.message(kAlreadyTitle, kAlready, "INFORMATION");
    expected.step("click Save as Default", atDefaults);
    expected.message(kAlreadyTitle, kFunny, "INFORMATION");
    expected.step("click Save as Default", atDefaults);
    expected.message(kAlreadyTitle, kFunny, "INFORMATION");
    expected.step("click Save as Default", atDefaults);
    expected.step("click Cancel", {});
    expected.step(kAfterTheDialog, {});

    expected.dialog("after a change");
    expected.step("opened", atDefaults);
    const WindowState chosen = WindowState()
                                   .withButtons("ff010203/reset ff000000/-")
                                   .withDocument("1,2,3")
                                   .withFigure("ff010203")
                                   .modified();
    expected.step("choose color2DButton 1,2,3,255", chosen);
    expected.message(kQuestionTitle, kQuestion, "QUESTION");
    expected.step("click Save as Default", chosen);
    expected.message(kQuestionTitle, kQuestion, "QUESTION");
    expected.message(kSavedTitle, kSaved, "INFORMATION");
    WindowState saved = chosen;
    expected.step("click Save as Default", saved.withDefaults("1,2,3"));
    expected.step("click Cancel",
                  WindowState().withDefaults("1,2,3").withFigure("ff010203").markedTitle());
    // OpenRocket: the title's "*" (bug 93).
    expected.step(kAfterTheDialog, WindowState().withDefaults("1,2,3").withFigure("ff010203"));

    expected.dialog("the theme's colours with application defaults");
    // OpenRocket: "ff010203/reset" (bug 91) and the title's "*" (bug 93).
    expected.step("opened", WindowState()
                                .withButtons("ff010203/- ff000000/-")
                                .withDefaults("1,2,3")
                                .withFigure("ff010203"));
    // OpenRocket: "ffffffff/-", nothing stored, the figure "ff010203" and the design saved (bug
    // 92).
    expected.step("choose color2DButton 255,255,255,255",
                  WindowState()
                      .withButtons("ffffffff/reset ff000000/-")
                      .withDocument("255,255,255")
                      .withDefaults("1,2,3")
                      .modified());
    expected.message(kQuestionTitle, kQuestion, "QUESTION");
    expected.message(kSavedTitle, kSaved, "INFORMATION");
    // The theme's colour removes the default (as in OpenRocket); the design keeps its own.
    expected.step("click Save as Default", WindowState()
                                               .withButtons("ffffffff/reset ff000000/-")
                                               .withDocument("255,255,255")
                                               .modified());
    expected.step("click Cancel", WindowState().markedTitle());
    expected.step(kAfterTheDialog, {});
    Gui::Test::expectSameLines(transcript().lines(), expected.lines());
}

// ============================================================================ a live 3D view

/// The probe's step after each dialog of its block LIVE3D (Live3DProbe.withDialog()).
constexpr std::string_view kAfterTheLiveDialog =
    "after the dialog (RocketPanel.updateBackgroundColors(), updateTextColors(), updateFigures())";
/// The live hint, which the probe counts.
constexpr std::string_view kLiveHint = "Open a 3D view to adjust live rendering settings.";

/// The application's 3D keys in the order of Figure3DPreferences.Values (Live3DProbe's
/// APP_3D_KEYS).
constexpr std::array<std::string_view, 12> kApplication3DKeys{
    PreferenceKeys::kOpenglRenderQuality,
    PreferenceKeys::kOpenglEnableAa,
    PreferenceKeys::kOpenglEnableMsaa,
    PreferenceKeys::kOpenglEnableShadows,
    PreferenceKeys::kOpenglEnableAmbientOcclusion,
    PreferenceKeys::kOpenglEnableRoughnessBump,
    PreferenceKeys::kOpenglShowOriginAxes,
    PreferenceKeys::kOpenglShowLightVisualizers,
    PreferenceKeys::kOpenglShowCameraPointOfInterest,
    PreferenceKeys::kOpenglRotateRocketOnDrag,
    PreferenceKeys::kOpenglDragRotationSensitivity,
    PreferenceKeys::kOpenglScaleCaretsWithView};

/// The check boxes' names in a STATE3D line: their fields less "CheckBox" (Live3DProbe's
/// CHECK_BOXES), in DisplaySettingsDialog::kChecks' order.
constexpr std::array<std::string_view, 8> kCheckNames{
    "renderShadows",    "ambientOcclusion",      "roughness",          "originAxes",
    "lightVisualizers", "cameraPointOfInterest", "rotateRocketOnDrag", "scaleCarets"};

/// @p count texts @p text.
template <std::size_t Count>
[[nodiscard]] std::array<std::string, Count> textsOf(std::string_view text)
{
    std::array<std::string, Count> texts;
    texts.fill(std::string(text));
    return texts;
}

/// What a STATE3D line says of the open dialog's 3D controls (Live3DProbe.controls()): the level
/// of detail as the combo box shows it, each check box ticked or not, whether all of them are
/// enabled, how many live hints the dialog shows.
struct Controls3D
{
    std::string         quality = "High quality";
    std::array<bool, 8> checks{false, false, true, false, false, false, true, false};
    bool                enabled = true;
    int                 hints   = 0;
};

/// A STATE3D line (Live3DProbe.state()): the dialog's 3D controls while it is open, the
/// document's nine 3D values (DisplaySettingsDialog::kDocument3DKeys: "none" or "<value> (<Java
/// type>)") and four colours, the application's twelve 3D values (Figure3DPreferences.load()) and
/// four colour defaults, whether the window's 3D view is live, the saved state and the title's
/// modified mark. Its defaults are a window over the example, its 3D view not made.
struct State3D
{
    std::optional<Controls3D>   controls;
    std::array<std::string, 9>  document = textsOf<9>(kNone);
    std::array<std::string, 4>  colors   = textsOf<4>(kNone);
    std::array<std::string, 12> application{"HIGH",  "true",  "true",  "false", "false", "true",
                                            "false", "false", "false", "true",  "1.0",   "false"};
    std::array<std::string, 4>  defaults = textsOf<4>(kNone);
    bool                        live     = false;
    bool                        saved    = true;
    bool                        marked   = false;
};

/// The state of the window once its 3D view is live (the rest as at its start).
[[nodiscard]] State3D liveState()
{
    State3D state;
    state.live = true;
    return state;
}

/// The probe's STATE3D line of @p state.
[[nodiscard]] std::string state3DLine(const State3D& state)
{
    std::string line = "STATE3D ";
    if (state.controls.has_value())
    {
        const Controls3D& controls = *state.controls;
        line += "controls quality=[" + controls.quality + "]";
        for (std::size_t index = 0; index < kCheckNames.size(); ++index)
        {
            line += " " + std::string(kCheckNames.at(index)) + "=" +
                    (controls.checks.at(index) ? "true" : "false");
        }
        line += std::string(" enabled=") + (controls.enabled ? "true" : "false") +
                " hints=" + std::to_string(controls.hints) + " | ";
    }
    line += "document";
    for (std::size_t index = 0; index < state.document.size(); ++index)
    {
        line += " " + std::string(DisplaySettingsDialog::kDocument3DKeys.at(index)) + "=" +
                state.document.at(index);
    }
    for (std::size_t index = 0; index < state.colors.size(); ++index)
    {
        line += " " +
                std::string(DesignViewColors::documentKey(DesignViewColors::kAllItems.at(index))) +
                "=" + state.colors.at(index);
    }
    line += " | application";
    for (std::size_t index = 0; index < state.application.size(); ++index)
    {
        line += " " + std::string(kApplication3DKeys.at(index)) + "=" + state.application.at(index);
    }
    for (std::size_t index = 0; index < state.defaults.size(); ++index)
    {
        line += " " +
                std::string(DesignViewColors::applicationDefaultKey(
                    DesignViewColors::kAllItems.at(index))) +
                "=" + state.defaults.at(index);
    }
    line += std::string(" | live=") + (state.live ? "true" : "false") +
            " saved=" + (state.saved ? "true" : "false") + " title=[" + (state.marked ? "*" : "") +
            std::string(kExampleTitle) + "]";
    return line;
}

/// The stored document value @p preference as the probe prints it: "<value> (<Java type>)".
[[nodiscard]] std::string documentValueText(
    const DocumentPreferences::DocumentPreference& preference)
{
    switch (preference.type())
    {
        case DocumentPreferences::Type::BOOLEAN:
            return std::string(std::get<bool>(preference.value()) ? "true" : "false") +
                   " (Boolean)";
        case DocumentPreferences::Type::INTEGER:
            return std::to_string(std::get<int>(preference.value())) + " (Integer)";
        case DocumentPreferences::Type::DOUBLE:
            return Strings::javaDoubleToString(std::get<double>(preference.value())) + " (Double)";
        case DocumentPreferences::Type::STRING:
            return std::get<std::string>(preference.value()) + " (String)";
    }
    return "?";
}

/// The application's twelve 3D values of @p preferences as the probe prints them
/// (Figure3DPreferences.load(prefs): the level of detail's name, the booleans, the drag
/// sensitivity as Java's Float.toString()).
[[nodiscard]] std::array<std::string, 12> application3DTexts(const Preferences& preferences)
{
    constexpr std::array<const char*, 3> kQualities{"LOW", "MEDIUM", "HIGH"};
    const View3DPreferences::Values      values = View3DPreferences::load(preferences);
    const auto text = [](bool value) { return std::string(value ? "true" : "false"); };
    return {kQualities.at(static_cast<std::size_t>(values.renderQuality)),
            text(values.antiAliasingEnabled),
            text(values.msaaEnabled),
            text(values.shadowsEnabled),
            text(values.ambientOcclusionEnabled),
            text(values.roughnessBumpEnabled),
            text(values.originAxesVisible),
            text(values.lightVisualizersVisible),
            text(values.cameraPointOfInterestVisible),
            text(values.rotateRocketOnDrag),
            Strings::javaFloatToString(values.dragRotationSensitivity),
            text(values.caretScaleWithView)};
}

/// The 3D controls of the open @p dialog as Live3DProbe.controls() reads them.
[[nodiscard]] Controls3D controlsOf(const DisplaySettingsDialog& dialog)
{
    Controls3D controls;
    controls.quality = QtStrings::toUtf8(dialog.renderQualityCombo().currentText());
    controls.enabled = dialog.renderQualityCombo().isEnabled();
    for (std::size_t index = 0; index < DisplaySettingsDialog::kChecks.size(); ++index)
    {
        const QCheckBox& box      = dialog.checkBox(DisplaySettingsDialog::kChecks.at(index));
        controls.checks.at(index) = box.isChecked();
        controls.enabled          = controls.enabled && box.isEnabled();
    }
    controls.hints = 0;
    for (const QLabel* const label : dialog.findChildren<QLabel*>())
    {
        controls.hints += QtStrings::toUtf8(label->text()) == kLiveHint ? 1 : 0;
    }
    return controls;
}

/// The values the "each control" dialog leaves in the document (the level of detail Low, every
/// check box clicked once: each now differs from the application's default).
[[nodiscard]] std::array<std::string, 9> eachControlDocument()
{
    return {"0 (Integer)",     "true (Boolean)",  "true (Boolean)",
            "false (Boolean)", "true (Boolean)",  "true (Boolean)",
            "true (Boolean)",  "false (Boolean)", "true (Boolean)"};
}

/// The controls the "each control" dialog leaves.
[[nodiscard]] Controls3D eachControlControls()
{
    return {.quality = "Low quality",
            .checks  = {true, true, false, true, true, true, false, true},
            .enabled = true,
            .hints   = 0};
}

/// The probe's STEP and STATE3D lines of @p state into @p transcript.
void step3D(DisplayTranscript& transcript, std::string_view name, const State3D& state)
{
    transcript.add("STEP " + std::string(name));
    transcript.add(state3DLine(state));
}

/// Expects @p dialog, over a live 3D view, to be the design-tab inventory's View settings with a
/// live 3D view (its surface new/dialog/display-settings-3d: OpenRocket's dialog over a new design
/// whose view is "3D Figure"): every entry found as OpenRocket shows it, none absent or changed.
void expectTheInventorysLiveDialog(const DisplaySettingsDialog& dialog)
{
    const Result<QtRocket::Test::DesignTabPins>& pins = QtRocket::Test::designTabPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const QtRocket::Test::DesignTabSurfacePin* const surface =
        pins->find("new/dialog/display-settings-3d");
    ASSERT_NE(surface, nullptr);
    const Gui::Test::ChecklistTables tables{};
    Gui::Test::ChecklistReport report = Gui::Test::checkSurfaceTitle(*surface, dialog, tables);
    report.add(Gui::Test::checkSurface(*surface, Gui::Test::checklistWalk(dialog), tables));
    EXPECT_EQ(report.failures, std::vector<std::string>{});
    EXPECT_TRUE(report.absent.empty());
    EXPECT_EQ(report.changed, 0U);
    EXPECT_GE(report.present, surface->entries.size());
}

/// The design window of DisplaySettingsWindowTest in the probe's block LIVE3D: its STATE3D lines,
/// the window's 3D view switched to and from, the dialog's 3D controls used.
class DisplaySettingsLiveWindowTest : public DisplaySettingsWindowTest
{
protected:
    /// The probe's "view 3D Finished": "3D Finished" chosen in the view combo box (go3D: the
    /// window's 3D view made at the first switch, set to "3D Finished" and started), then the
    /// step @p name.
    void switchTo3D(std::string_view name)
    {
        chooseView(DesignViewType::FINISHED);
        const View3D* const view = panel().view3D();
        ASSERT_NE(view, nullptr);
        EXPECT_EQ(view->renderMode(), RenderMode::FINISHED);
        EXPECT_TRUE(view->isRendering());
        step(name);
    }
    /// The probe's "view Side view": "Side view" chosen in the view combo box (go2D: the 3D view
    /// stopped), then the step @p name.
    void switchTo2D(std::string_view name)
    {
        chooseView(DesignViewType::SIDE_VIEW);
        const View3D* const view = panel().view3D();
        ASSERT_NE(view, nullptr);
        EXPECT_FALSE(view->isRendering());
        step(name);
    }
    /// @p type chosen in the design view's view combo box as the user does, then the window
    /// settled.
    void chooseView(DesignViewType type)
    {
        const int index = panel().viewSelector().findText(RocketPanel::viewTypeText(type));
        ASSERT_GE(index, 0);
        Gui::Test::chooseItem(panel().viewSelector(), index);
        settleDisplayWindow();
    }
    /// The probe's "choose the level of detail <text>": the item @p index chosen.
    void chooseQuality(const DisplaySettingsDialog& dialog, int index)
    {
        Gui::Test::chooseItem(dialog.renderQualityCombo(), index);
        step("choose the level of detail " +
                 QtStrings::toUtf8(dialog.renderQualityCombo().itemText(index)),
             &dialog);
    }
    /// The probe's "click '<text>'" of the check box @p check.
    void clickCheck(const DisplaySettingsDialog& dialog, DisplaySettingsDialog::Check check)
    {
        QCheckBox& box = dialog.checkBox(check);
        box.click();
        step("click '" + QtStrings::toUtf8(box.text()) + "'", &dialog);
    }
    /// clickCheck() of every check box in the dialog's order.
    void clickEveryCheck(const DisplaySettingsDialog& dialog)
    {
        for (const DisplaySettingsDialog::Check check : DisplaySettingsDialog::kChecks)
        {
            clickCheck(dialog, check);
        }
    }

    [[nodiscard]] std::string_view windowMadeStep() const override
    {
        return "the window made and shown";
    }
    [[nodiscard]] std::string_view afterTheDialogStep() const override
    {
        return kAfterTheLiveDialog;
    }

    /// The STATE3D line of now (Live3DProbe.state()).
    [[nodiscard]] std::string stateLine(const DisplaySettingsDialog* dialog) override
    {
        State3D state;
        if (dialog != nullptr)
        {
            state.controls = controlsOf(*dialog);
        }
        const DocumentPreferences& document = window().document().getDocumentPreferences();
        for (std::size_t index = 0; index < state.document.size(); ++index)
        {
            const DocumentPreferences::DocumentPreference* const stored =
                document.find(DisplaySettingsDialog::kDocument3DKeys.at(index));
            state.document.at(index) =
                stored == nullptr ? std::string(kNone) : documentValueText(*stored);
        }
        const Preferences& preferences = services().preferences();
        for (std::size_t index = 0; index < DesignViewColors::kAllItems.size(); ++index)
        {
            const Item item        = DesignViewColors::kAllItems.at(index);
            state.colors.at(index) = document.getString(DesignViewColors::documentKey(item), kNone);
            state.defaults.at(index) =
                preferences.getString(DesignViewColors::applicationDefaultKey(item), kNone);
        }
        state.application        = application3DTexts(preferences);
        const View3D* const view = panel().view3D();
        state.live               = view != nullptr && view->isLive();
        state.saved              = window().document().isSaved();
        state.marked             = isTitleMarked();
        return state3DLine(state);
    }
};

/// DisplaySettingsLiveWindowTest over the probe's second design: the example holding three 3D
/// values, two of them the application's defaults (the level of detail HIGH, no shadows) and the
/// origin axes shown, saved.
class DisplaySettingsLiveWindowValuesTest : public DisplaySettingsLiveWindowTest
{
protected:
    void prepareDocument(DocumentPreferences& preferences) override
    {
        preferences.putBoolean(DocumentPreferences::kPref3DShadowsEnabled, false);
        preferences.putInt(DocumentPreferences::kPref3DRenderQuality, 2);
        preferences.putBoolean(DocumentPreferences::kPref3DOriginAxesVisible, true);
    }
};

/// The vertices of the first object of @p view's scene (0 without one).
[[nodiscard]] std::size_t firstObjectVertices(const View3D& view)
{
    const Scene3DOrchestrator* const orchestrator = view.orchestrator();
    if (orchestrator == nullptr || orchestrator->getObjects().empty() ||
        orchestrator->getObjects().front().getMesh() == nullptr)
    {
        return 0;
    }
    return orchestrator->getObjects().front().getMesh()->vertices().size();
}

/// The shown dialog over a live 3D view checked against the probe's DIALOG line (the title, the
/// modality, OK the default button, live) and its walk of every page, and against the
/// inventory's surface, then cancelled.
struct CheckTheLiveDialog
{
    void operator()(QWidget& shown) const
    {
        const DisplaySettingsDialog* const dialog = shownDisplayDialog(shown);
        if (dialog == nullptr)
        {
            return;
        }
        EXPECT_EQ(dialog->windowTitle(), QStringLiteral("Design View Display Settings"));
        EXPECT_EQ(dialog->windowModality(), Qt::ApplicationModal);
        EXPECT_TRUE(dialog->okButton().isDefault());
        EXPECT_TRUE(dialog->isLive());
        Gui::Test::expectSameLines(
            Gui::Test::displaySettingsWalk(*dialog, Gui::Test::DisplaySettingsPages::EVERY),
            Gui::Test::javaLiveDisplaySettingsWalk());
        expectTheInventorysLiveDialog(*dialog);
        dialog->cancelButton().click();
    }
};

TEST_F(DisplaySettingsLiveWindowTest, ALiveViewEnablesTheThreeDSettingsAlsoIn2D)
{
    // The probe's DESIGN live 3D up to its DIALOG at the defaults: the window's 3D view made in 3D
    // Finished stays live in the side view, where the dialog shows its 3D settings enabled (its
    // walk, every page: Live3DProbe.walk()); the inventory's surface of View settings with a live
    // 3D view; then in 3D, Save as Default at the defaults weighs the nine 3D values too (G6).
    switchTo3D("view 3D Finished: the 3D view made");
    switchTo2D("view Side view: the 3D view kept");
    const Gui::Test::NextModalDialog walk{CheckTheLiveDialog{}};
    panel().configureDisplayButton().click();
    EXPECT_TRUE(walk.acted());
    switchTo3D("view 3D Finished");
    inDialog("at the defaults", [this](DisplaySettingsDialog& dialog) {
        clickSaveAsDefault(dialog);
        clickCancel(dialog);
    });

    const State3D     live = liveState();
    DisplayTranscript expected;
    step3D(expected, "the window made and shown", {});
    step3D(expected, "view 3D Finished: the 3D view made", live);
    step3D(expected, "view Side view: the 3D view kept", live);
    step3D(expected, "view 3D Finished", live);
    expected.dialog("at the defaults");
    State3D opened  = live;
    opened.controls = Controls3D{};
    step3D(expected, "opened", opened);
    expected.message("Already Using Defaults",
                     "Your current settings are already at their default values.", "INFORMATION");
    step3D(expected, "click Save as Default", opened);
    step3D(expected, "click Cancel", live);
    step3D(expected, kAfterTheLiveDialog, live);
    Gui::Test::expectSameLines(transcript().lines(), expected.lines());
}

/// The probe's expected lines of its DIALOG each control over the live view's state @p live: the
/// level of detail Low, Normal, High and Low again, each check box clicked once, OK. Returns the
/// dialog's state at its end.
[[nodiscard]] State3D appendEachControlDialog(DisplayTranscript& expected, const State3D& live)
{
    expected.dialog("each control");
    Controls3D controls;
    State3D    state = live;
    state.controls   = controls;
    step3D(expected, "opened", state);
    state.saved          = false;
    state.marked         = true;
    controls.quality     = "Low quality";
    state.controls       = controls;
    state.document.at(0) = "0 (Integer)";
    step3D(expected, "choose the level of detail Low quality", state);
    controls.quality     = "Normal quality";
    state.controls       = controls;
    state.document.at(0) = "1 (Integer)";
    step3D(expected, "choose the level of detail Normal quality", state);
    controls.quality     = "High quality";
    state.controls       = controls;
    state.document.at(0) = kNone;
    step3D(expected, "choose the level of detail High quality", state);
    controls.quality     = "Low quality";
    state.controls       = controls;
    state.document.at(0) = "0 (Integer)";
    step3D(expected, "choose the level of detail Low quality", state);
    const std::array<std::string, 9>      chosen  = eachControlDocument();
    const Controls3D                      clicked = eachControlControls();
    const std::array<std::string_view, 8> texts{"Render shadows",
                                                "Ambient occlusion",
                                                "Surface roughness",
                                                "Show origin axes",
                                                "Show light visualizers",
                                                "Show rotation pivot",
                                                "Rotate rocket when dragging",
                                                "Scale carets with view"};
    for (std::size_t index = 0; index < texts.size(); ++index)
    {
        controls.checks.at(index)    = clicked.checks.at(index);
        state.controls               = controls;
        state.document.at(index + 1) = chosen.at(index + 1);
        step3D(expected, "click '" + std::string(texts.at(index)) + "'", state);
    }
    State3D kept  = state;
    kept.controls = std::nullopt;
    step3D(expected, "click OK", kept);
    step3D(expected, kAfterTheLiveDialog, kept);
    return state;
}

/// The probe's expected lines of its DIALOG reopened and DIALOG save as default after a change
/// over the dialog's state @p state at the end of DIALOG each control, with QtRocket's last
/// Cancel (OpenRocket bug 122).
void appendReopenedDialogs(DisplayTranscript& expected, State3D state)
{
    State3D kept  = state;
    kept.controls = std::nullopt;
    expected.dialog("reopened");
    step3D(expected, "opened", state);
    Controls3D shadowsUnticked   = eachControlControls();
    shadowsUnticked.checks.at(0) = false;
    State3D unticked             = state;
    unticked.controls            = shadowsUnticked;
    unticked.document.at(1)      = kNone;
    step3D(expected, "click 'Render shadows'", unticked);
    step3D(expected, "click Cancel", kept);
    step3D(expected, kAfterTheLiveDialog, kept);

    expected.dialog("save as default after a change");
    step3D(expected, "opened", state);
    constexpr std::string_view kQuestion =
        "Save the current display settings as default for all new designs?";
    expected.message("Save as Default", kQuestion, "QUESTION");
    step3D(expected, "click Save as Default", state);
    expected.message("Save as Default", kQuestion, "QUESTION");
    expected.message("Settings Saved",
                     "Display settings have been saved as default for new designs.", "INFORMATION");
    state.application = {"LOW",  "true", "true", "true",  "true", "false",
                         "true", "true", "true", "false", "1.0",  "true"};
    step3D(expected, "click Save as Default", state);
    // OpenRocket bug 122: OpenRocket's Cancel removes the nine values, which now equal the
    // application's defaults ("RocketPanel.3DRenderQuality=none ..."); QtRocket's puts them back
    // as they were stored.
    kept.application = state.application;
    step3D(expected, "click Cancel", kept);
    step3D(expected, kAfterTheLiveDialog, kept);
}

TEST_F(DisplaySettingsLiveWindowTest, EachThreeDControlSetsTheViewAndTheDesign)
{
    // The probe's DIALOG each control, reopened, and save as default after a change: each control
    // sets the live view and writes the nine values relative to the application's defaults; OK
    // keeps them, and the reopened dialog shows them; Cancel puts them back. Save as Default stores
    // the twelve values of the application. QtRocket's results are OpenRocket's but at the last
    // Cancel (OpenRocket bug 122). Choosing Low makes the scene's objects again at that level
    // (DisplaySettingsDialog.java:509-511).
    switchTo3D("view 3D Finished: the 3D view made");
    const View3D* const view = panel().view3D();
    ASSERT_NE(view, nullptr);
    const std::size_t highVertices = firstObjectVertices(*view);
    inDialog("each control", [this, view, highVertices](DisplaySettingsDialog& dialog) {
        chooseQuality(dialog, 0);
        settleDisplayWindow();
        EXPECT_LT(firstObjectVertices(*view), highVertices);
        chooseQuality(dialog, 1);
        chooseQuality(dialog, 2);
        chooseQuality(dialog, 0);
        clickEveryCheck(dialog);
        clickOk(dialog);
    });
    inDialog("reopened", [this](DisplaySettingsDialog& dialog) {
        clickCheck(dialog, DisplaySettingsDialog::Check::RENDER_SHADOWS);
        clickCancel(dialog);
    });
    inDialog("save as default after a change", [this](DisplaySettingsDialog& dialog) {
        prompts().answerYesNo(false);
        clickSaveAsDefault(dialog);
        prompts().answerYesNo(true);
        clickSaveAsDefault(dialog);
        clickCancel(dialog);
    });

    const State3D     live = liveState();
    DisplayTranscript expected;
    step3D(expected, "the window made and shown", {});
    step3D(expected, "view 3D Finished: the 3D view made", live);
    appendReopenedDialogs(expected, appendEachControlDialog(expected, live));
    Gui::Test::expectSameLines(transcript().lines(), expected.lines());
}

TEST_F(DisplaySettingsLiveWindowValuesTest, CancelKeepsTheDesignsValuesThatEqualTheDefaults)
{
    // The probe's DESIGN cancel on a saved design holding values equal to the defaults: the
    // dialog opened over its live view and cancelled. OpenRocket bug 122: OpenRocket's Cancel
    // removes the level of detail and the shadows (they equal this computer's defaults) and marks
    // the design saved, its title marked (OpenRocket bug 93); QtRocket's puts back what was
    // stored, which changes nothing.
    switchTo3D("view 3D Finished: the 3D view made");
    inDialog("opened and cancelled",
             [this](DisplaySettingsDialog& dialog) { clickCancel(dialog); });

    State3D stored;
    stored.document.at(0) = "2 (Integer)";
    stored.document.at(1) = "false (Boolean)";
    stored.document.at(4) = "true (Boolean)";
    State3D live          = stored;
    live.live             = true;
    DisplayTranscript expected;
    step3D(expected, "the window made and shown", stored);
    step3D(expected, "view 3D Finished: the 3D view made", live);
    expected.dialog("opened and cancelled");
    Controls3D axesShown;
    axesShown.checks.at(3) = true;
    State3D opened         = live;
    opened.controls        = axesShown;
    step3D(expected, "opened", opened);
    // OpenRocket: "RocketPanel.3DRenderQuality=none RocketPanel.3DShadowsEnabled=none" and the
    // title "*A simple model rocket ...".
    step3D(expected, "click Cancel", live);
    step3D(expected, kAfterTheLiveDialog, live);
    Gui::Test::expectSameLines(transcript().lines(), expected.lines());
}

}  // namespace

}  // namespace QtRocket::Gui

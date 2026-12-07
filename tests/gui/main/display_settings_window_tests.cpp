// The design view's display settings in their design window: the footer's "View settings" opens
// DisplaySettingsDialog over the window (WindowManager), and the steps a user takes there against
// the transcript of OpenRocket's own dialog that the probe tools/openrocket-probes/display-settings
// printed (its DESIGN blocks over the example "A simple model rocket" loaded from its file, saved;
// the STEP and STATE lines, pinned by hand), less what QtRocket leaves to Milestone 6 (the 3D
// colours), with QtRocket's results where it fixes OpenRocket bugs 91, 92 and 93.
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
#include <QColor>
#include <QCoreApplication>
#include <QEvent>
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
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/util/Error.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "dialogs/DisplaySettingsTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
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

/// The window's state after a step, as the probe's STATE line prints it (its 2D part); the
/// setters for an expected state give the parts that are not the window's at its start.
struct WindowState
{
    /// The dialog's two rows, "<colour>/<reset or ->" each; empty without a dialog.
    std::string_view buttons;
    /// The document's two 2D colours, as stored ("none" for none).
    std::string_view documentBackground = kNone;
    std::string_view documentText       = kNone;
    /// The application's two 2D defaults, as stored.
    std::string_view defaultBackground = kNone;
    std::string_view defaultText       = kNone;
    /// The figure's background.
    std::string_view figure = "ffffffff";
    bool             saved  = true;
    /// Whether the title has the modified mark.
    bool marked = false;

    WindowState& withButtons(std::string_view rows)
    {
        buttons = rows;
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
            " | application DesignView.default2DBackgroundColor=" +
            std::string(state.defaultBackground) +
            " DesignView.default2DTextColor=" + std::string(state.defaultText) +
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
        loaded->document->setSaved(true);
        m_manager = std::make_unique<WindowManager>(m_services.services(), m_clipboard,
                                                    LastWindowBehaviour::EXIT);
        m_window  = &m_manager->addDocument(std::move(loaded->document));
        settleDisplayWindow();
        step("the window made");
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
        step(kAfterTheDialog);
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

private:
    /// The STATE line of now: @p dialog's buttons (none without), the stored colours, the figure,
    /// the saved state and the title.
    [[nodiscard]] std::string stateLine(const DisplaySettingsDialog* dialog)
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
        const std::string figure =
            Gui::Test::displaySettingsColorText(panel().figure().backgroundColor());
        // BasicFrame's title: "*" for a modified design, Qt's "[*]" placeholder.
        QString title = window().windowTitle();
        title.remove(QStringLiteral("[*]"));
        EXPECT_EQ(QtStrings::toUtf8(title), kExampleTitle);
        WindowState state;
        state.buttons            = buttons;
        state.documentBackground = documentBackground;
        state.documentText       = documentText;
        state.defaultBackground  = defaultBackground;
        state.defaultText        = defaultText;
        state.figure             = figure;
        state.saved              = window().document().isSaved();
        state.marked             = window().isWindowModified();
        return displayStateLine(state);
    }

    Gui::Test::TestGuiServices     m_services;
    OpenRocketClipboard            m_clipboard;
    std::unique_ptr<WindowManager> m_manager;
    MainWindow*                    m_window = nullptr;
    DisplayTranscript              m_transcript;
    std::size_t                    m_promptsSeen = 0;
};

/// Expects @p dialog to be the probe's dialog (its DIALOG line: the title, the modality, OK the
/// default button; its walk, the 2D part) over @p window.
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
    // and its walk, the 2D part; the dialog is the window's.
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

}  // namespace

}  // namespace QtRocket::Gui

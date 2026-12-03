#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>

#include <QColor>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QGridLayout>
#include <QLabel>
#include <QObject>
#include <QPushButton>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketInfo.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Signal.h"
#include "RecordingGuardHook.h"
#include "ScopedApplicationPalette.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "dialogs/DisplaySettingsTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "document/TestAttachments.h"

namespace QtRocket::Gui
{

namespace
{

using DisplaySettingsDialogTest = Gui::Test::GuiTest;
using Item                      = DesignViewColors::Item;
using Kind                      = Gui::Test::ScriptedUserPrompts::Kind;

/// The design view of a new design (OpenRocketDocumentFactory::createNewRocket(): saved, without
/// colours of its own), never shown, over the test services.
struct DisplayDesign
{
    Gui::Test::TestGuiServices          services;
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    RocketPanel                         panel{*document, services.preferences(), nullptr};

    [[nodiscard]] DocumentPreferences& documentPreferences() const
    {
        return document->getDocumentPreferences();
    }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() { return services.prompts(); }
    /// The stored text of the document's colour of @p item, "none" without one.
    [[nodiscard]] std::string stored(Item item) const
    {
        return documentPreferences().getString(DesignViewColors::documentKey(item), "none");
    }
    /// The stored text of the application's default colour of @p item, "none" without one.
    [[nodiscard]] std::string storedDefault(Item item)
    {
        return services.preferences().getString(DesignViewColors::applicationDefaultKey(item),
                                                "none");
    }
};

/// Chooses @p color with @p item's colour button of @p dialog (the colour question answered).
void chooseDisplayColor(Gui::Test::ScriptedUserPrompts& prompts,
                        const DisplaySettingsDialog& dialog, Item item, const QColor& color)
{
    prompts.answerColor(color);
    dialog.colorButton(item).click();
}

/// The message lines of the prompt @p index of @p prompts: its title, then its texts.
[[nodiscard]] QStringList displayPromptTexts(const Gui::Test::ScriptedUserPrompts& prompts,
                                             std::size_t                           index)
{
    if (index >= prompts.prompts().size())
    {
        ADD_FAILURE() << "no prompt " << index;
        return {};
    }
    const Gui::Test::ScriptedUserPrompts::Prompt& prompt = prompts.prompts().at(index);
    QStringList                                   texts{prompt.title};
    texts.append(prompt.texts);
    return texts;
}

/// The dialog shown by the action of a NextModalDialog, or none (a test failure, and the shown
/// dialog closed).
[[nodiscard]] DisplaySettingsDialog* shownDisplaySettings(QWidget& shown)
{
    auto* const dialog = qobject_cast<DisplaySettingsDialog*>(&shown);
    if (dialog == nullptr)
    {
        ADD_FAILURE() << "not the display settings: " << shown.objectName().toStdString();
        shown.close();
    }
    return dialog;
}

/// Expects OK to be @p dialog's one default button, and none of its buttons an auto-default one.
void expectOnlyOkIsTheDefaultButton(const DisplaySettingsDialog& dialog)
{
    EXPECT_TRUE(dialog.okButton().isDefault());
    for (const QPushButton* button : dialog.findChildren<QPushButton*>())
    {
        EXPECT_FALSE(button->autoDefault()) << button->objectName().toStdString();
        EXPECT_EQ(button->isDefault(), button == &dialog.okButton())
            << button->objectName().toStdString();
    }
}

/// Expects the tabs of the shown @p dialog where Java's MigLayout puts them ("ins 15").
void expectDisplaySettingsTabs(const DisplaySettingsDialog& dialog)
{
    const QRect tabs = dialog.tabs().geometry();
    EXPECT_EQ(tabs.left(), DisplaySettingsDialog::kInsets);
    EXPECT_EQ(tabs.top(), DisplaySettingsDialog::kInsets);
    EXPECT_EQ(dialog.width() - tabs.right() - 1, DisplaySettingsDialog::kInsets);
}

/// Expects the buttons of the shown @p dialog a paragraph gap apart, the last at the right of
/// their row.
void expectDisplaySettingsButtonGaps(const DisplaySettingsDialog& dialog)
{
    const QWidget& row  = *dialog.okButton().parentWidget();
    const QRect    save = dialog.saveAsDefaultButton().geometry();
    const QRect    ok   = dialog.okButton().geometry();
    const QRect    no   = dialog.cancelButton().geometry();
    EXPECT_EQ(ok.left() - save.right() - 1, DisplaySettingsDialog::kParagraphGap);
    EXPECT_EQ(no.left() - ok.right() - 1, DisplaySettingsDialog::kParagraphGap);
    EXPECT_EQ(row.width() - no.right() - 1, 0);
}

/// Expects the buttons' row of the shown @p dialog below the tabs, at its bottom right corner.
void expectDisplaySettingsButtonRow(const DisplaySettingsDialog& dialog)
{
    const QRect row = dialog.okButton().parentWidget()->geometry();
    EXPECT_EQ(dialog.width() - row.right() - 1, DisplaySettingsDialog::kInsets);
    EXPECT_EQ(dialog.height() - row.bottom() - 1, DisplaySettingsDialog::kInsets);
    EXPECT_GT(row.top(), dialog.tabs().geometry().bottom());
}

/// Expects @p item's row of the shown @p dialog where Java's MigLayout puts it.
void expectDisplaySettingsRow(const DisplaySettingsDialog& dialog, Item item)
{
    const QRect label = dialog.label(item).geometry();
    const QRect color = dialog.colorButton(item).geometry();
    const QRect reset = dialog.resetButton(item).geometry();
    EXPECT_EQ(label.left(), DisplaySettingsDialog::kTabInsets);
    // "gapright unrel" from the label's text.
    EXPECT_EQ(color.left() - dialog.label(item).contentsRect().right() - label.left() - 1,
              DisplaySettingsDialog::kUnrelatedGap);
    EXPECT_EQ(reset.left() - color.right() - 1, DisplaySettingsDialog::kRelatedGap);
    EXPECT_EQ(dialog.generalPanel().width() - reset.right() - 1, DisplaySettingsDialog::kTabInsets);
    EXPECT_GE(color.width(), dialog.colorButton(item).sizeHint().width());
}

/// Expects the rows of the shown @p dialog at the top of its tab, the related gap apart.
void expectDisplaySettingsRowsAtTheTop(const DisplaySettingsDialog& dialog)
{
    const auto* const grid = qobject_cast<const QGridLayout*>(dialog.generalPanel().layout());
    if (grid == nullptr)
    {
        ADD_FAILURE() << "the General tab has no grid";
        return;
    }
    EXPECT_EQ(grid->cellRect(0, 1).top(), DisplaySettingsDialog::kTabInsets);
    EXPECT_EQ(grid->cellRect(1, 1).top() - grid->cellRect(0, 1).bottom() - 1,
              DisplaySettingsDialog::kRelatedGap);
}

/// Measures the shown dialog, then closes it with OK.
struct MeasureDisplaySettings
{
    void operator()(QWidget& shown) const
    {
        const DisplaySettingsDialog* const dialog = shownDisplaySettings(shown);
        if (dialog == nullptr)
        {
            return;
        }
        expectDisplaySettingsTabs(*dialog);
        expectDisplaySettingsButtonGaps(*dialog);
        expectDisplaySettingsButtonRow(*dialog);
        expectDisplaySettingsRow(*dialog, Item::BACKGROUND_2D);
        expectDisplaySettingsRow(*dialog, Item::TEXT_2D);
        expectDisplaySettingsRowsAtTheTop(*dialog);
        dialog->okButton().click();
    }
};

/// Expects @p item's label and colour button to share its tooltip, and its reset button to be an
/// icon with Java's tooltip.
void expectSharedRowTooltip(const DisplaySettingsDialog& dialog, Item item)
{
    EXPECT_FALSE(dialog.label(item).toolTip().isEmpty());
    EXPECT_EQ(dialog.colorButton(item).toolTip(), dialog.label(item).toolTip());
    EXPECT_EQ(dialog.resetButton(item).toolTip(), QStringLiteral("Reset to factory default"));
    EXPECT_TRUE(dialog.resetButton(item).text().isEmpty());
    EXPECT_FALSE(dialog.resetButton(item).icon().isNull());
}

/// Java's test's step: a 2D background (blue) put into the document of the shown dialog, then
/// the window's close button.
struct BlueThenTheCloseButton
{
    DisplayDesign* design;

    void operator()(QWidget& shown) const
    {
        design->documentPreferences().putColor(DocumentPreferences::kPref2DBackgroundColor,
                                               Color(0, 0, 255));
        EXPECT_FALSE(design->document->isSaved());
        shown.close();
    }
};

/// Chooses @p color for @p item in the shown dialog, then presses @p key on the dialog or (with
/// onTheColorButton) on that colour button with the focus; the key must close the dialog.
struct ChooseThenKey
{
    DisplayDesign* design;
    Item           item;
    QColor         color;
    Qt::Key        key;
    bool           onTheColorButton = false;

    void operator()(QWidget& shown) const
    {
        DisplaySettingsDialog* const dialog = shownDisplaySettings(shown);
        if (dialog == nullptr)
        {
            return;
        }
        chooseDisplayColor(design->prompts(), *dialog, item, color);
        QWidget* const target =
            onTheColorButton ? static_cast<QWidget*>(&dialog->colorButton(item)) : dialog;
        target->setFocus();
        QTest::keyClick(target, key);
        if (dialog->isVisible())
        {
            ADD_FAILURE() << "the key did not close the dialog";
            dialog->close();
        }
    }
};

/// Puts application defaults the panel was not told of into the preferences (as Save as Default
/// writes them) while the dialog over @p window is open, then OK.
struct DefaultsBehindThePanel
{
    DisplayDesign* design;
    const QWidget* window;

    void operator()(QWidget& shown) const
    {
        const DisplaySettingsDialog* const dialog = shownDisplaySettings(shown);
        if (dialog == nullptr)
        {
            return;
        }
        EXPECT_EQ(dialog->parentWidget(), window);
        design->services.preferences().putString(GuiPreferenceKeys::kDefault2dBackgroundColor,
                                                 "10,20,30");
        design->services.preferences().putString(GuiPreferenceKeys::kDefault2dTextColor,
                                                 "40,50,60");
        EXPECT_EQ(design->panel.figure().backgroundColor(),
                  ThemeColors::color(ThemeColors::Key::BACKGROUND));
        dialog->okButton().click();
    }
};

/// Chooses a colour in the shown dialog, then destroys its window (which takes the dialog along).
struct ChooseThenDestroyTheWindow
{
    DisplayDesign*            design;
    std::unique_ptr<QWidget>* window;

    void operator()(QWidget& shown) const
    {
        const DisplaySettingsDialog* const dialog = shownDisplaySettings(shown);
        if (dialog == nullptr)
        {
            return;
        }
        chooseDisplayColor(design->prompts(), *dialog, Item::BACKGROUND_2D, QColor(1, 2, 3));
        window->reset();
    }
};

/// Clicks "Save as Default" of @p dialog at the defaults for the @p click-th time in a row and
/// expects the message of that click.
void expectAlreadyAtDefaults(DisplayDesign& design, const DisplaySettingsDialog& dialog, int click)
{
    const QStringList already{QStringLiteral("Already Using Defaults"),
                              QStringLiteral("INFORMATION"),
                              QStringLiteral("Your current settings are already at their default "
                                             "values.")};
    const QStringList funny{QStringLiteral("Already Using Defaults"), QStringLiteral("INFORMATION"),
                            QStringLiteral("Your settings are already at default. Are you testing "
                                           "if something will happen if you keep pressing this "
                                           "button? Well, it worked!")};
    const std::size_t before = design.prompts().prompts().size();
    dialog.saveAsDefaultButton().click();
    EXPECT_EQ(dialog.defaultStateClickCount(), click);
    ASSERT_EQ(design.prompts().prompts().size(), before + 1);
    EXPECT_EQ(design.prompts().prompts().back().kind, Kind::MESSAGE);
    EXPECT_EQ(displayPromptTexts(design.prompts(), before),
              click < DisplaySettingsDialog::kFunnyClickCount ? already : funny);
}

// ============================================================================ the dialog

TEST_F(DisplaySettingsDialogTest, ShowsJavasGeneralTab)
{
    // DisplaySettingsDialog.init() and createGeneralSettingsPanel(), against the probe's walk
    // (tools/openrocket-probes/display-settings: its DIALOG and WALK lines, the 2D part).
    DisplayDesign               design;
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_EQ(dialog.objectName(), QStringLiteral("displaySettingsDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Design View Display Settings"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    Gui::Test::expectSameLines(Gui::Test::displaySettingsWalk(dialog),
                               Gui::Test::javaDisplaySettingsWalk());

    EXPECT_EQ(dialog.tabs().objectName(), QStringLiteral("tabbedPane"));
    EXPECT_EQ(dialog.tabs().count(), 1);
    EXPECT_EQ(dialog.tabs().widget(0), &dialog.generalPanel());
    EXPECT_EQ(dialog.generalPanel().objectName(), QStringLiteral("generalPanel"));
    EXPECT_EQ(dialog.label(Item::BACKGROUND_2D).objectName(), QStringLiteral("label2D"));
    EXPECT_EQ(dialog.colorButton(Item::BACKGROUND_2D).objectName(),
              QStringLiteral("color2DButton"));
    EXPECT_EQ(dialog.resetButton(Item::BACKGROUND_2D).objectName(),
              QStringLiteral("reset2DBgButton"));
    EXPECT_EQ(dialog.label(Item::TEXT_2D).objectName(), QStringLiteral("label2DText"));
    EXPECT_EQ(dialog.colorButton(Item::TEXT_2D).objectName(), QStringLiteral("textColor2DButton"));
    EXPECT_EQ(dialog.resetButton(Item::TEXT_2D).objectName(), QStringLiteral("reset2DTextButton"));
    EXPECT_EQ(dialog.saveAsDefaultButton().objectName(), QStringLiteral("saveAsDefaultButton"));
    EXPECT_EQ(dialog.okButton().objectName(), QStringLiteral("okButton"));
    EXPECT_EQ(dialog.cancelButton().objectName(), QStringLiteral("cancelButton"));

    // GUIUtil.setDisposableDialogOptions(this, okButton): OK is the default button, and Return
    // presses no other (none is an auto-default button).
    expectOnlyOkIsTheDefaultButton(dialog);
    // Nothing is written by opening the dialog.
    EXPECT_TRUE(design.document->isSaved());
    EXPECT_EQ(design.documentPreferences().size(), 0U);
}

TEST_F(DisplaySettingsDialogTest, LaysTheRowsOutAsJavasGrid)
{
    // MigLayout("fill, ins 15", "[grow]", "[grow][]") around the tabs and the buttons ("split 3,
    // right", OK and Cancel "gap para"); the General tab MigLayout("fill, ins 10", "[][grow][]"),
    // the label "gapright unrel", the colour button "growx".
    DisplayDesign                    design;
    DisplaySettingsDialog            dialog(design.panel, design.services.services());
    const Gui::Test::NextModalDialog measure{MeasureDisplaySettings{}};
    dialog.exec();
    EXPECT_TRUE(measure.acted());
}

TEST_F(DisplaySettingsDialogTest, TheLabelAndTheColourButtonShareTheRowsTooltip)
{
    DisplayDesign               design;
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_EQ(dialog.label(Item::BACKGROUND_2D).text(), QStringLiteral("2D View Background:"));
    EXPECT_EQ(dialog.label(Item::TEXT_2D).text(), QStringLiteral("2D View Text Color:"));
    expectSharedRowTooltip(dialog, Item::BACKGROUND_2D);
    expectSharedRowTooltip(dialog, Item::TEXT_2D);
}

// ============================================================================ the port

TEST_F(DisplaySettingsDialogTest, WindowCloseRevertsPreviewWithoutDirtyingSavedDocument)
{
    // Port of DisplaySettingsDialogTest.windowCloseRevertsPreviewWithoutDirtyingSavedDocument
    // (swing/src/test/java/info/openrocket/swing/gui/dialogs/DisplaySettingsDialogTest.java): a
    // 2D background put into the document while the dialog is open (blue), then the window's
    // close button: the colour is gone, the document saved again and the dialog closed. Java
    // dispatches WINDOW_CLOSING to a dialog it never shows; a Qt dialog's close button closes a
    // dialog that is open, so this one is shown (exec()) and closed inside its event loop.
    DisplayDesign                    design;
    DisplaySettingsDialog            dialog(design.panel, design.services.services());
    const DocumentPreferences&       preferences = design.documentPreferences();
    const Gui::Test::NextModalDialog close{BlueThenTheCloseButton{.design = &design}};
    dialog.exec();
    EXPECT_TRUE(close.acted());

    EXPECT_FALSE(preferences.getColor(DocumentPreferences::kPref2DBackgroundColor).has_value());
    EXPECT_TRUE(design.document->isSaved());
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(dialog.result(), QDialog::Rejected);
}

// ============================================================================ the keys

TEST_F(DisplaySettingsDialogTest, EscapeCancels)
{
    // Escape is WINDOW_CLOSING: cancelAndDispose().
    DisplayDesign                    design;
    DisplaySettingsDialog            dialog(design.panel, design.services.services());
    const Gui::Test::NextModalDialog escape{ChooseThenKey{.design = &design,
                                                          .item   = Item::BACKGROUND_2D,
                                                          .color  = QColor(1, 2, 3),
                                                          .key    = Qt::Key_Escape}};
    EXPECT_EQ(dialog.exec(), QDialog::Rejected);
    EXPECT_TRUE(escape.acted());
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "none");
    EXPECT_TRUE(design.document->isSaved());
    EXPECT_EQ(design.prompts().colorQuestions().size(), 1U);
}

TEST_F(DisplaySettingsDialogTest, AFailureOfEscapesCancelIsReported)
{
    // Qt calls reject() (Escape, the close button) from the dialog's key and close events: what
    // the core throws while it cancels is reported through Guard (as the Cancel button's
    // connection reports it), never thrown out of the event handler (macOS terminates there).
    const Gui::Test::RecordingGuardHook hook;
    DisplayDesign                       design;
    DisplaySettingsDialog               dialog(design.panel, design.services.services());
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(1, 2, 3));
    const Signal<>::ScopedConnection failing{design.documentPreferences().changed().connect(
        [] { bug("a listener of the document's preferences fails"); })};
    dialog.reject();
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::BUG);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("cancelButton"));
}

TEST_F(DisplaySettingsDialogTest, ReturnPressesOkAlsoOnAColourButton)
{
    // Return presses the default button, OK, also from a colour button with the focus (which an
    // auto-default button would press: Return asks for no colour).
    DisplayDesign                    design;
    DisplaySettingsDialog            dialog(design.panel, design.services.services());
    const Gui::Test::NextModalDialog enter{ChooseThenKey{.design           = &design,
                                                         .item             = Item::TEXT_2D,
                                                         .color            = QColor(4, 5, 6),
                                                         .key              = Qt::Key_Return,
                                                         .onTheColorButton = true}};
    EXPECT_EQ(dialog.exec(), QDialog::Accepted);
    EXPECT_TRUE(enter.acted());
    EXPECT_EQ(design.stored(Item::TEXT_2D), "4,5,6");
    EXPECT_FALSE(design.document->isSaved());
    EXPECT_EQ(design.prompts().colorQuestions().size(), 1U);
}

// ============================================================================ the colours

TEST_F(DisplaySettingsDialogTest, AColourChosenIsShownAtOnceAndStoredWithoutItsAlpha)
{
    // The probe's "choose color2DButton 10,20,30,128": the button shows the translucent colour,
    // the document stores "R,G,B" and the view shows it opaque; the reset button is enabled.
    DisplayDesign               design;
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(10, 20, 30, 128));
    EXPECT_EQ(Gui::Test::displaySettingsColorText(
                  dialog.colorButton(Item::BACKGROUND_2D).selectedColor()),
              "800a141e");
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "10,20,30");
    EXPECT_EQ(design.panel.figure().backgroundColor(), QColor(10, 20, 30));
    EXPECT_TRUE(dialog.resetButton(Item::BACKGROUND_2D).isEnabled());
    EXPECT_FALSE(design.document->isSaved());
    ASSERT_EQ(design.prompts().colorQuestions().size(), 1U);
    EXPECT_EQ(design.prompts().colorQuestions().front().title, QStringLiteral("Select color"));
    EXPECT_EQ(design.prompts().colorQuestions().front().initial, QColor(255, 255, 255));

    // The text colour goes to the overlay.
    chooseDisplayColor(design.prompts(), dialog, Item::TEXT_2D, QColor(200, 0, 200));
    EXPECT_EQ(design.stored(Item::TEXT_2D), "200,0,200");
    EXPECT_EQ(design.panel.physics().info().customTextColor(), QColor(200, 0, 200));
    EXPECT_TRUE(dialog.resetButton(Item::TEXT_2D).isEnabled());

    // A translucent copy of the theme's colour is the theme's colour: nothing is stored (Java
    // compared with the alpha and stored "255,255,255").
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(255, 255, 255, 100));
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "none");
    EXPECT_FALSE(dialog.resetButton(Item::BACKGROUND_2D).isEnabled());
    EXPECT_EQ(design.panel.figure().backgroundColor(),
              ThemeColors::color(ThemeColors::Key::BACKGROUND));
}

TEST_F(DisplaySettingsDialogTest, TheThemesColourOverAnApplicationDefaultIsStored)
{
    // OpenRocket bug 92: with an application default, the theme's own colour was stored as none,
    // and the view showed the application's default instead. Here the document keeps a colour
    // unless it is the one the view shows without it: the application's default.
    DisplayDesign design;
    design.services.preferences().putString(GuiPreferenceKeys::kDefault2dBackgroundColor,
                                            "255,0,0");
    design.panel.updateBackgroundColors();
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_EQ(dialog.colorButton(Item::BACKGROUND_2D).selectedColor(), QColor(255, 0, 0));
    EXPECT_EQ(dialog.colorWithoutDocumentColor(Item::BACKGROUND_2D), QColor(255, 0, 0));
    EXPECT_EQ(dialog.colorWithoutDocumentColor(Item::TEXT_2D),
              ThemeColors::color(ThemeColors::Key::TEXT));

    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(255, 255, 255));
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "255,255,255");
    EXPECT_EQ(design.panel.figure().backgroundColor(), QColor(255, 255, 255));
    EXPECT_TRUE(dialog.resetButton(Item::BACKGROUND_2D).isEnabled());

    // The application's default itself is no colour of the document's own.
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(255, 0, 0));
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "none");
    EXPECT_EQ(design.panel.figure().backgroundColor(), QColor(255, 0, 0));
    EXPECT_FALSE(dialog.resetButton(Item::BACKGROUND_2D).isEnabled());
}

TEST_F(DisplaySettingsDialogTest, ResetShowsTheColourWithoutTheDocumentsOwn)
{
    // OpenRocket bug 91: with an application default, "Reset to factory default" showed the
    // theme's colour while the dialog was open and the application's default after it, and stayed
    // enabled. Here it removes the document's colour, the button and the view show the
    // application's default at once, and it is enabled while the document has a colour of its
    // own.
    DisplayDesign design;
    design.services.preferences().putString(GuiPreferenceKeys::kDefault2dBackgroundColor,
                                            "255,0,0");
    design.panel.updateBackgroundColors();
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    QPushButton&                reset = dialog.resetButton(Item::BACKGROUND_2D);
    EXPECT_FALSE(reset.isEnabled());

    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(1, 2, 3));
    EXPECT_TRUE(reset.isEnabled());
    reset.click();
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "none");
    EXPECT_EQ(dialog.colorButton(Item::BACKGROUND_2D).selectedColor(), QColor(255, 0, 0));
    EXPECT_EQ(design.panel.figure().backgroundColor(), QColor(255, 0, 0));
    EXPECT_FALSE(reset.isEnabled());

    // Without an application default the theme's colour.
    chooseDisplayColor(design.prompts(), dialog, Item::TEXT_2D, QColor(9, 9, 9));
    dialog.resetButton(Item::TEXT_2D).click();
    EXPECT_EQ(design.stored(Item::TEXT_2D), "none");
    EXPECT_EQ(dialog.colorButton(Item::TEXT_2D).selectedColor(),
              ThemeColors::color(ThemeColors::Key::TEXT));
    EXPECT_FALSE(design.panel.physics().info().customTextColor().isValid());
}

TEST_F(DisplaySettingsDialogTest, ADocumentColourOfItsOwnEnablesReset)
{
    // A design whose colour is its own starts with the reset enabled, also when it is the theme's
    // colour (Java: enabled while the colour differs from the theme's); a stored text that is no
    // colour is none.
    DisplayDesign design;
    design.documentPreferences().putString(DocumentPreferences::kPref2DBackgroundColor,
                                           "255,255,255");
    design.documentPreferences().putString(DocumentPreferences::kPref2DTextColor, "no colour");
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_TRUE(dialog.resetButton(Item::BACKGROUND_2D).isEnabled());
    EXPECT_FALSE(dialog.resetButton(Item::TEXT_2D).isEnabled());
    EXPECT_EQ(dialog.colorButton(Item::TEXT_2D).selectedColor(),
              ThemeColors::color(ThemeColors::Key::TEXT));
}

TEST_F(DisplaySettingsDialogTest, CancelPutsTheStoredValuesBack)
{
    // Cancel puts back what was stored when the dialog was made: a colour, and a text or another
    // type that is no colour (Java writes back the colour it parsed, so those were removed).
    DisplayDesign design;
    design.documentPreferences().putString(DocumentPreferences::kPref2DBackgroundColor, " 1, 2 ,3");
    design.documentPreferences().putInt(DocumentPreferences::kPref2DTextColor, 7);
    design.document->setSaved(true);
    DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_EQ(dialog.colorButton(Item::BACKGROUND_2D).selectedColor(), QColor(1, 2, 3));
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(4, 5, 6));
    chooseDisplayColor(design.prompts(), dialog, Item::TEXT_2D, QColor(7, 8, 9));
    dialog.resetButton(Item::BACKGROUND_2D).click();
    EXPECT_FALSE(design.document->isSaved());

    dialog.cancelButton().click();
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), " 1, 2 ,3");
    EXPECT_EQ(design.documentPreferences().getInt(DocumentPreferences::kPref2DTextColor, 0), 7);
    EXPECT_TRUE(design.document->isSaved());
    EXPECT_EQ(design.panel.figure().backgroundColor(), QColor(1, 2, 3));
    EXPECT_FALSE(design.panel.physics().info().customTextColor().isValid());
    // Once: a second Cancel changes nothing.
    design.documentPreferences().putColor(DocumentPreferences::kPref2DBackgroundColor,
                                          Color(5, 5, 5));
    dialog.cancel();
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "5,5,5");
}

TEST_F(DisplaySettingsDialogTest, CancelLeavesAnUnsavedDesignUnsaved)
{
    // originalDocumentWasSaved false: Cancel puts the colours back and leaves the saved state.
    DisplayDesign design;
    design.documentPreferences().putBoolean(DocumentPreferences::kPrefShowWarnings, false);
    ASSERT_FALSE(design.document->isSaved());
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(4, 5, 6));
    dialog.cancelButton().click();
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "none");
    EXPECT_FALSE(design.document->isSaved());
}

/// What changes a design from outside the open dialog in the tests of the lost change.
enum class OutsideChange
{
    COMPONENT,
    SIMULATION,
};

/// Opens the dialog over a saved design, chooses a colour, makes @p change from outside the
/// dialog and cancels: the colour is put back, and the design is left unsaved.
void expectCancelKeepsTheChangeUnsaved(OutsideChange change)
{
    DisplayDesign design;
    ASSERT_TRUE(design.document->isSaved());
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(4, 5, 6));
    // The preview's write of a colour, which Cancel puts back.
    EXPECT_TRUE(dialog.isOriginallySaved());
    switch (change)
    {
        case OutsideChange::COMPONENT:
            design.document->getRocket().setName("Changed");
            break;
        case OutsideChange::SIMULATION:
            design.document->addSimulation(
                std::make_shared<Simulation>(design.document.get(), design.document->getRocket(),
                                             design.services.preferences()));
            break;
    }
    EXPECT_FALSE(dialog.isOriginallySaved());
    dialog.cancelButton().click();
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "none");
    EXPECT_FALSE(design.document->isSaved());
}

TEST_F(DisplaySettingsDialogTest, CancelLeavesADesignChangedFromOutsideUnsaved)
{
    // A change found while porting that OpenRocket loses (DisplaySettingsDialog.java:96, 170-171:
    // originalDocumentWasSaved, whatever changed meanwhile): a change of a component or of the
    // simulations while the dialog is open stays unsaved after Cancel, which puts the preview's
    // colours back.
    expectCancelKeepsTheChangeUnsaved(OutsideChange::COMPONENT);
    expectCancelKeepsTheChangeUnsaved(OutsideChange::SIMULATION);
}

TEST_F(DisplaySettingsDialogTest, ChangesOfTheColoursOrOfTheDocumentAloneAreThePreviews)
{
    // A colour the dialog sets, written into the document's preferences from outside it, counts as
    // the preview's (Java's own test writes the colour there itself: the port above), which Cancel
    // puts back, and an event of the document itself that changes no component (an unused decal
    // image removed) changes nothing: Cancel marks the design saved.
    DisplayDesign                     design;
    const std::shared_ptr<DecalImage> unused = design.document->getDecalImage(
        std::make_shared<QtRocket::Test::MemoryAttachment>("decals/unused.png", "unused"));
    design.document->setSaved(true);
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    design.documentPreferences().putColor(DocumentPreferences::kPref2DTextColor, Color(1, 2, 3));
    EXPECT_TRUE(design.document->removeDecal(unused.get()));
    EXPECT_TRUE(dialog.isOriginallySaved());
    dialog.cancelButton().click();
    EXPECT_EQ(design.stored(Item::TEXT_2D), "none");
    EXPECT_TRUE(design.document->isSaved());
}

TEST_F(DisplaySettingsDialogTest, CancelLeavesADesignWithAnotherPreferenceChangedUnsaved)
{
    // The lost change (above) of a document preference the dialog does not put back: a change of
    // it while the dialog is open stays after Cancel, and so does the design's unsaved state.
    DisplayDesign design;
    ASSERT_TRUE(design.document->isSaved());
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    design.documentPreferences().putBoolean(DocumentPreferences::kPrefShowWarnings, false);
    EXPECT_FALSE(dialog.isOriginallySaved());
    dialog.cancelButton().click();
    EXPECT_FALSE(
        design.documentPreferences().getBoolean(DocumentPreferences::kPrefShowWarnings, true));
    EXPECT_FALSE(design.document->isSaved());
}

TEST_F(DisplaySettingsDialogTest, AnotherPreferenceChangedBackIsAsSaved)
{
    // What Cancel compares is the preferences' content: a preference changed and changed back
    // while the dialog is open leaves the design as saved, which Cancel marks saved again.
    DisplayDesign design;
    ASSERT_TRUE(design.document->isSaved());
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    DocumentPreferences&        preferences = design.documentPreferences();
    ASSERT_EQ(preferences.find(DocumentPreferences::kPrefShowWarnings), nullptr);
    preferences.putBoolean(DocumentPreferences::kPrefShowWarnings, false);
    preferences.removePreference(DocumentPreferences::kPrefShowWarnings);
    EXPECT_TRUE(dialog.isOriginallySaved());
    dialog.cancelButton().click();
    EXPECT_TRUE(design.document->isSaved());
}

TEST_F(DisplaySettingsDialogTest, TheDialogsOwnWritesKeepTheDesignSavedForCancel)
{
    // Choices, resets and the Cancel's own writes put back are the dialog's: a saved design is
    // marked saved again by Cancel (OpenRocket bug 93 aside, as Java).
    DisplayDesign               design;
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(4, 5, 6));
    chooseDisplayColor(design.prompts(), dialog, Item::TEXT_2D, QColor(7, 8, 9));
    dialog.resetButton(Item::TEXT_2D).click();
    EXPECT_FALSE(design.document->isSaved());
    EXPECT_TRUE(dialog.isOriginallySaved());
    dialog.cancelButton().click();
    EXPECT_TRUE(design.document->isSaved());
    // A change after the dialog has closed is no longer the dialog's business.
    design.document->getRocket().setName("Changed");
    EXPECT_FALSE(design.document->isSaved());
}

TEST_F(DisplaySettingsDialogTest, TheThemesColoursAreTheApplicationPalettes)
{
    // The factory defaults are the theme's (UITheme BACKGROUND and TEXT): in the dark palette its
    // colours, which store nothing.
    const Gui::Test::ScopedApplicationPalette dark(Gui::Test::ScopedApplicationPalette::dark());
    QCoreApplication::sendPostedEvents();
    DisplayDesign               design;
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    const QColor                background =
        ThemeColors::themeColor(ThemeColors::Key::BACKGROUND, ThemeColors::Theme::DARK);
    EXPECT_EQ(dialog.colorButton(Item::BACKGROUND_2D).selectedColor(), background);
    EXPECT_EQ(dialog.colorButton(Item::TEXT_2D).selectedColor(),
              ThemeColors::themeColor(ThemeColors::Key::TEXT, ThemeColors::Theme::DARK));
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(1, 2, 3));
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, background);
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "none");
    EXPECT_TRUE(dialog.areSettingsAtDefault());
}

// ============================================================================ Save as Default

TEST_F(DisplaySettingsDialogTest, SaveAsDefaultAtTheDefaultsSaysSoAndFromTheThirdClickInJest)
{
    // The probe's DIALOG at the defaults: "Already Using Defaults" four times, the third and the
    // fourth with the "funny" text; a change starts the count again.
    DisplayDesign               design;
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_TRUE(dialog.areSettingsAtDefault());
    expectAlreadyAtDefaults(design, dialog, 1);
    expectAlreadyAtDefaults(design, dialog, 2);
    expectAlreadyAtDefaults(design, dialog, 3);
    expectAlreadyAtDefaults(design, dialog, 4);
    // A colour chosen and put back: the count starts again.
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(1, 2, 3));
    EXPECT_EQ(dialog.defaultStateClickCount(), 0);
    dialog.resetButton(Item::BACKGROUND_2D).click();
    expectAlreadyAtDefaults(design, dialog, 1);
    EXPECT_EQ(design.storedDefault(Item::BACKGROUND_2D), "none");
}

TEST_F(DisplaySettingsDialogTest, SaveAsDefaultAsksThenSavesTheColoursButTheThemes)
{
    // The probe's DIALOG after a change: the question (No: nothing saved; Yes: saved, then
    // "Settings Saved"); a colour that is the theme's removes its default.
    DisplayDesign design;
    design.services.preferences().putString(GuiPreferenceKeys::kDefault2dTextColor, "9,9,9");
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_2D, QColor(1, 2, 3));
    chooseDisplayColor(design.prompts(), dialog, Item::TEXT_2D, QColor(0, 0, 0));
    EXPECT_FALSE(dialog.areSettingsAtDefault());

    design.prompts().answerYesNo(false);
    dialog.saveAsDefaultButton().click();
    EXPECT_EQ(design.storedDefault(Item::BACKGROUND_2D), "none");
    EXPECT_EQ(design.storedDefault(Item::TEXT_2D), "9,9,9");
    const QStringList question{
        QStringLiteral("Save as Default"), QStringLiteral("QUESTION"),
        QStringLiteral("Save the current display settings as default for all new designs?")};
    EXPECT_EQ(design.prompts().prompts().back().kind, Kind::YES_NO);
    EXPECT_EQ(displayPromptTexts(design.prompts(), design.prompts().prompts().size() - 1),
              question);

    design.prompts().answerYesNo(true);
    const std::size_t before = design.prompts().prompts().size();
    dialog.saveAsDefaultButton().click();
    EXPECT_EQ(design.storedDefault(Item::BACKGROUND_2D), "1,2,3");
    EXPECT_EQ(design.storedDefault(Item::TEXT_2D), "none");
    ASSERT_EQ(design.prompts().prompts().size(), before + 2);
    EXPECT_EQ(displayPromptTexts(design.prompts(), before), question);
    EXPECT_EQ(displayPromptTexts(design.prompts(), before + 1),
              (QStringList{QStringLiteral("Settings Saved"), QStringLiteral("INFORMATION"),
                           QStringLiteral("Display settings have been saved as default for new "
                                          "designs.")}));
    // Now at the defaults; the document keeps its colours, and the view shows them.
    EXPECT_TRUE(dialog.areSettingsAtDefault());
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "1,2,3");
    EXPECT_EQ(design.panel.figure().backgroundColor(), QColor(1, 2, 3));
}

// ============================================================================ the call

TEST_F(DisplaySettingsDialogTest, ShowDialogShowsANewDefaultOnceItHasClosed)
{
    // RocketPanel.showDisplaySettingsDialog(): after the dialog updateBackgroundColors() and
    // updateTextColors(), which show an application default the dialog saved.
    DisplayDesign                    design;
    QWidget                          window;
    const Gui::Test::NextModalDialog steps{
        DefaultsBehindThePanel{.design = &design, .window = &window}};
    DisplaySettingsDialog::showDialog(&window, design.panel, design.services.services());
    EXPECT_TRUE(steps.acted());
    EXPECT_EQ(design.panel.figure().backgroundColor(), QColor(10, 20, 30));
    EXPECT_EQ(design.panel.physics().info().customTextColor(), QColor(40, 50, 60));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(window.findChildren<DisplaySettingsDialog*>().isEmpty());
}

TEST_F(DisplaySettingsDialogTest, ADialogWhoseWindowGoesChangesNothingAfterwards)
{
    // ModalDialog: the window destroyed while the dialog is open takes it along; the panel (of
    // another window here) is still updated, its document as the dialog left it.
    DisplayDesign                    design;
    auto                             window = std::make_unique<QWidget>();
    const Gui::Test::NextModalDialog steps{
        ChooseThenDestroyTheWindow{.design = &design, .window = &window}};
    DisplaySettingsDialog::showDialog(window.get(), design.panel, design.services.services());
    EXPECT_TRUE(steps.acted());
    EXPECT_EQ(window, nullptr);
    // No Cancel ran: the colour stays.
    EXPECT_EQ(design.stored(Item::BACKGROUND_2D), "1,2,3");
    EXPECT_EQ(design.panel.figure().backgroundColor(), QColor(1, 2, 3));
}

}  // namespace

}  // namespace QtRocket::Gui

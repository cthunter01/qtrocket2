#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"

#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QLabel>
#include <QObject>
#include <QPushButton>
#include <QRect>
#include <QSize>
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
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketInfo.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Signal.h"
#include "RecordingGuardHook.h"
#include "ScopedApplicationPalette.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "dialogs/DisplaySettingsTestSupport.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "document/TestAttachments.h"

namespace QtRocket::Gui
{

namespace
{

using DisplaySettingsDialogTest = Gui::Test::GuiTest;
using Item                      = DesignViewColors::Item;
using Kind                      = Gui::Test::ScriptedUserPrompts::Kind;
using Check                     = DisplaySettingsDialog::Check;

/// The size of a live 3D view in the tests (a few hundred pixels: the recorder's plans are cheap).
constexpr QSize kLiveViewSize{400, 200};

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
    /// The document's stored 3D value under @p key as "<value> (<Java type>)", "none" without one.
    [[nodiscard]] std::string stored3D(std::string_view key) const
    {
        const DocumentPreferences::DocumentPreference* const stored =
            documentPreferences().find(key);
        if (stored == nullptr)
        {
            return "none";
        }
        switch (stored->type())
        {
            case DocumentPreferences::Type::BOOLEAN:
                return std::string(std::get<bool>(stored->value()) ? "true" : "false") +
                       " (Boolean)";
            case DocumentPreferences::Type::INTEGER:
                return std::to_string(std::get<int>(stored->value())) + " (Integer)";
            case DocumentPreferences::Type::DOUBLE:
                return "a double";
            case DocumentPreferences::Type::STRING:
                return std::get<std::string>(stored->value()) + " (String)";
        }
        return "?";
    }
    /// The panel's 3D view, made over the test services' headless backend and switched to 3D
    /// (RocketPanel::makeView3D(), View3D::startRendering()): a live view, its configuration made
    /// from the document's and the application's preferences as they are now.
    View3D& makeLiveView()
    {
        panel.setView3DServices(services.services());
        View3D& view = panel.makeView3D();
        view.resize(kLiveViewSize);
        view.startRendering();
        return view;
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

/// Expects the cells of the General tab's @p grid of the shown @p dialog: the 2D pair, a
/// paragraph, the 3D pair, a paragraph.
void expectDisplaySettingsGridRows(const QGridLayout& grid)
{
    const QRect background2D = grid.cellRect(0, 1);
    const QRect text2D       = grid.cellRect(1, 1);
    const QRect background3D = grid.cellRect(3, 1);
    const QRect text3D       = grid.cellRect(4, 1);
    EXPECT_EQ(background2D.top(), DisplaySettingsDialog::kTabInsets);
    EXPECT_EQ(text2D.top() - background2D.bottom() - 1, DisplaySettingsDialog::kRelatedGap);
    EXPECT_EQ(background3D.top() - text2D.bottom() - 1, DisplaySettingsDialog::kParagraphGap);
    EXPECT_EQ(text3D.top() - background3D.bottom() - 1, DisplaySettingsDialog::kRelatedGap);
}

/// Expects the box "3D Rendering" of the shown @p dialog in the General tab's @p grid: in its
/// row, a paragraph below the 3D pair, across the tab ("span 3, growx").
void expectDisplaySettingsBoxRow(const DisplaySettingsDialog& dialog, const QGridLayout& grid)
{
    const QRect box = dialog.renderingPanel().geometry();
    EXPECT_EQ(box.top(), grid.cellRect(6, 0).top());
    EXPECT_EQ(box.top() - grid.cellRect(4, 1).bottom() - 1, DisplaySettingsDialog::kParagraphGap);
    EXPECT_EQ(box.left(), DisplaySettingsDialog::kTabInsets);
    EXPECT_EQ(dialog.generalPanel().width() - box.right() - 1, DisplaySettingsDialog::kTabInsets);
}

/// Expects the rows of the shown @p dialog at the top of its tab, the related gap apart within
/// the 2D and the 3D pair, a paragraph gap after each pair ("wrap para"), then the box "3D
/// Rendering" across the tab.
void expectDisplaySettingsRowsAtTheTop(const DisplaySettingsDialog& dialog)
{
    const auto* const grid = qobject_cast<const QGridLayout*>(dialog.generalPanel().layout());
    if (grid == nullptr)
    {
        ADD_FAILURE() << "the General tab has no grid";
        return;
    }
    expectDisplaySettingsGridRows(*grid);
    expectDisplaySettingsBoxRow(dialog, *grid);
    // The rows' widgets in their cells.
    EXPECT_EQ(dialog.colorButton(Item::BACKGROUND_3D).geometry().center().y(),
              grid->cellRect(3, 1).center().y());
}

/// Expects the box "3D Rendering" of the shown @p dialog laid out as Java's MigLayout("fillx, ins
/// 10", "[][grow]"): the label, the unrelated gap, the combo box to the right inset; the check
/// boxes below, at the left inset.
void expectDisplaySettingsRenderingBox(const DisplaySettingsDialog& dialog)
{
    const QRect  label  = dialog.renderQualityLabel().geometry();
    const QRect  combo  = dialog.renderQualityCombo().geometry();
    const QRect  inside = dialog.renderingPanel().contentsRect();
    const QRect& first  = dialog.checkBox(Check::RENDER_SHADOWS).geometry();
    EXPECT_EQ(label.left(), inside.left() + DisplaySettingsDialog::kTabInsets);
    EXPECT_EQ(combo.left() - dialog.renderQualityLabel().contentsRect().right() - label.left() - 1,
              DisplaySettingsDialog::kUnrelatedGap);
    EXPECT_EQ(inside.right() - combo.right(), DisplaySettingsDialog::kTabInsets);
    EXPECT_EQ(first.left(), label.left());
    EXPECT_EQ(first.top() - combo.bottom() - 1, DisplaySettingsDialog::kRelatedGap);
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
        for (const Item item : DisplaySettingsDialog::kColorItems)
        {
            expectDisplaySettingsRow(*dialog, item);
        }
        expectDisplaySettingsRowsAtTheTop(*dialog);
        expectDisplaySettingsRenderingBox(*dialog);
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
        design->services.preferences().putString(GuiPreferenceKeys::kDefault3dBackgroundColor,
                                                 "70,80,90");
        design->services.preferences().putString(GuiPreferenceKeys::kDefault3dTextColor,
                                                 "11,12,13");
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
    // (tools/openrocket-probes/display-settings: its DIALOG and WALK lines, the whole DESIGN walk:
    // the 2D and 3D rows, the disabled "3D Rendering" box with its hint, the Advanced tab).
    DisplayDesign               design;
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_EQ(dialog.objectName(), QStringLiteral("displaySettingsDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Design View Display Settings"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    Gui::Test::expectSameLines(Gui::Test::displaySettingsWalk(dialog),
                               Gui::Test::javaDisplaySettingsWalk());

    EXPECT_EQ(dialog.tabs().objectName(), QStringLiteral("tabbedPane"));
    EXPECT_EQ(dialog.tabs().count(), 2);
    EXPECT_EQ(dialog.tabs().widget(0), &dialog.generalPanel());
    EXPECT_EQ(dialog.tabs().widget(1), &dialog.advancedPanel());
    EXPECT_EQ(dialog.generalPanel().objectName(), QStringLiteral("generalPanel"));
    EXPECT_EQ(dialog.advancedPanel().objectName(), QStringLiteral("advancedPanel"));
    EXPECT_EQ(dialog.label(Item::BACKGROUND_2D).objectName(), QStringLiteral("label2D"));
    EXPECT_EQ(dialog.colorButton(Item::BACKGROUND_2D).objectName(),
              QStringLiteral("color2DButton"));
    EXPECT_EQ(dialog.resetButton(Item::BACKGROUND_2D).objectName(),
              QStringLiteral("reset2DBgButton"));
    EXPECT_EQ(dialog.label(Item::TEXT_2D).objectName(), QStringLiteral("label2DText"));
    EXPECT_EQ(dialog.colorButton(Item::TEXT_2D).objectName(), QStringLiteral("textColor2DButton"));
    EXPECT_EQ(dialog.resetButton(Item::TEXT_2D).objectName(), QStringLiteral("reset2DTextButton"));
    EXPECT_EQ(dialog.label(Item::BACKGROUND_3D).objectName(), QStringLiteral("label3D"));
    EXPECT_EQ(dialog.colorButton(Item::BACKGROUND_3D).objectName(),
              QStringLiteral("color3DButton"));
    EXPECT_EQ(dialog.resetButton(Item::BACKGROUND_3D).objectName(),
              QStringLiteral("reset3DBgButton"));
    EXPECT_EQ(dialog.label(Item::TEXT_3D).objectName(), QStringLiteral("label3DText"));
    EXPECT_EQ(dialog.colorButton(Item::TEXT_3D).objectName(), QStringLiteral("textColor3DButton"));
    EXPECT_EQ(dialog.resetButton(Item::TEXT_3D).objectName(), QStringLiteral("reset3DTextButton"));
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
    EXPECT_EQ(dialog.label(Item::BACKGROUND_3D).text(), QStringLiteral("3D View Background:"));
    EXPECT_EQ(dialog.label(Item::TEXT_3D).text(), QStringLiteral("3D View Text Color:"));
    EXPECT_EQ(dialog.label(Item::BACKGROUND_3D).toolTip(),
              QStringLiteral("Set the background color used in the 3D design view."));
    EXPECT_EQ(dialog.label(Item::TEXT_3D).toolTip(),
              QStringLiteral("Set the text and measurement color used in the 3D design view."));
    expectSharedRowTooltip(dialog, Item::BACKGROUND_2D);
    expectSharedRowTooltip(dialog, Item::TEXT_2D);
    expectSharedRowTooltip(dialog, Item::BACKGROUND_3D);
    expectSharedRowTooltip(dialog, Item::TEXT_3D);
    // The level of detail's label and combo box share theirs.
    EXPECT_EQ(dialog.renderQualityLabel().toolTip(),
              QStringLiteral("Choose the 3D rendering quality and detail level."));
    EXPECT_EQ(dialog.renderQualityCombo().toolTip(), dialog.renderQualityLabel().toolTip());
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
    /// An edit of the custom expressions (OpenRocketDocument::setCustomExpressions(): an event of
    /// the document itself).
    CUSTOM_EXPRESSIONS,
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
        case OutsideChange::CUSTOM_EXPRESSIONS:
            design.document->setCustomExpressions(std::vector{
                CustomExpression("Display settings doubled", "qtrDisplayTwiceH", "m", "h*2")});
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

TEST_F(DisplaySettingsDialogTest, CancelLeavesADesignWhoseCustomExpressionsChangedUnsaved)
{
    // Run 1's open point (OpenRocket bug 151: an edit of the custom expressions is a change of the
    // design, an event of the document itself): an edit while the dialog is open stays unsaved
    // after Cancel, as a component's. The custom expressions dialog is modeless, and this one is
    // modal to the application; the edit here comes from outside both.
    expectCancelKeepsTheChangeUnsaved(OutsideChange::CUSTOM_EXPRESSIONS);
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
    // updateTextColors(), which show an application default the dialog saved, in the 3D view too
    // (made, not shown: it keeps the colours for its scene).
    DisplayDesign design;
    design.panel.setView3DServices(design.services.services());
    const View3D&                    view = design.panel.makeView3D();
    QWidget                          window;
    const Gui::Test::NextModalDialog steps{
        DefaultsBehindThePanel{.design = &design, .window = &window}};
    DisplaySettingsDialog::showDialog(&window, design.panel, design.services.services());
    EXPECT_TRUE(steps.acted());
    EXPECT_EQ(design.panel.figure().backgroundColor(), QColor(10, 20, 30));
    EXPECT_EQ(design.panel.physics().info().customTextColor(), QColor(40, 50, 60));
    EXPECT_EQ(view.customBackgroundColor(), QColor(70, 80, 90));
    EXPECT_EQ(view.customTextColor(), QColor(11, 12, 13));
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

// ============================================================================ the 3D settings

/// The nine 3D values @p dialog shows, as "quality=<ordinal> shadows=<b> ..." (the order of
/// DisplaySettingsDialog::kChecks).
[[nodiscard]] std::string dialog3DText(const DisplaySettingsDialog& dialog)
{
    return std::format(
        "quality={} shadows={} ambientOcclusion={} roughness={} originAxes={} "
        "lightVisualizers={} cameraPointOfInterest={} rotateRocketOnDrag={} "
        "scaleCarets={}",
        static_cast<int>(dialog.selectedRenderQuality()), dialog.isChecked(Check::RENDER_SHADOWS),
        dialog.isChecked(Check::AMBIENT_OCCLUSION), dialog.isChecked(Check::ROUGHNESS),
        dialog.isChecked(Check::ORIGIN_AXES), dialog.isChecked(Check::LIGHT_VISUALIZERS),
        dialog.isChecked(Check::CAMERA_POINT_OF_INTEREST),
        dialog.isChecked(Check::ROTATE_ROCKET_ON_DRAG), dialog.isChecked(Check::SCALE_CARETS));
}

/// The nine 3D values of a view's configuration @p config, as dialog3DText() prints a dialog's.
[[nodiscard]] std::string configured3DText(const RenderingConfiguration& config)
{
    const GraphicsQualitySettings& quality = config.getQuality();
    const VisualEffectsSettings&   effects = config.getVisualEffects();
    return std::format(
        "quality={} shadows={} ambientOcclusion={} roughness={} originAxes={} "
        "lightVisualizers={} cameraPointOfInterest={} rotateRocketOnDrag={} "
        "scaleCarets={}",
        static_cast<int>(quality.getQuality()), quality.isShadowsEnabled(),
        quality.isAmbientOcclusionEnabled(), quality.isRoughnessBumpEnabled(),
        effects.isOriginAxesVisible(), effects.areLightVisualizersVisible(),
        effects.isCameraPointOfInterestVisible(), effects.isRotateRocketOnDrag(),
        effects.isCaretScaleWithView());
}

/// Expects the level of detail's combo box and the eight check boxes of @p dialog @p enabled,
/// and the label "Level of detail:" enabled whatever they are (setRenderingControlsEnabled()).
void expectThreeDControlsEnabled(const DisplaySettingsDialog& dialog, bool enabled)
{
    EXPECT_EQ(dialog.renderQualityCombo().isEnabled(), enabled);
    EXPECT_TRUE(dialog.renderQualityLabel().isEnabled());
    for (const Check check : DisplaySettingsDialog::kChecks)
    {
        EXPECT_EQ(dialog.checkBox(check).isEnabled(), enabled)
            << dialog.checkBox(check).objectName().toStdString();
    }
}

/// How many labels of @p dialog show the live hint ("Open a 3D view to adjust live rendering
/// settings.").
[[nodiscard]] int liveHintsOf(const DisplaySettingsDialog& dialog)
{
    const QString hint  = QStringLiteral("Open a 3D view to adjust live rendering settings.");
    int           hints = 0;
    for (const QLabel* const label : dialog.findChildren<QLabel*>())
    {
        hints += label->text() == hint ? 1 : 0;
    }
    return hints;
}

/// Expects @p hint to be the live hint of @p parent named @p name.
void expectLiveHint(const QLabel* hint, const QWidget& parent, const QString& name)
{
    ASSERT_NE(hint, nullptr);
    EXPECT_EQ(hint->parentWidget(), &parent);
    EXPECT_EQ(hint->objectName(), name);
}

/// Expects @p dialog's two live hints (at the end of the box and of the Advanced tab), or none.
void expectLiveHints(const DisplaySettingsDialog& dialog, bool shown)
{
    EXPECT_EQ(liveHintsOf(dialog), shown ? 2 : 0);
    if (!shown)
    {
        EXPECT_EQ(dialog.renderingLiveHint(), nullptr);
        EXPECT_EQ(dialog.advancedLiveHint(), nullptr);
        return;
    }
    expectLiveHint(dialog.renderingLiveHint(), dialog.renderingPanel(),
                   QStringLiteral("renderingLiveHint"));
    expectLiveHint(dialog.advancedLiveHint(), dialog.advancedPanel(),
                   QStringLiteral("advancedLiveHint"));
}

/// The view's configuration (a test failure, and null, without one).
[[nodiscard]] RenderingConfiguration* configurationOf(View3D& view)
{
    RenderingConfiguration* const config = view.renderingConfiguration();
    if (config == nullptr)
    {
        ADD_FAILURE() << "the 3D view has no scene";
    }
    return config;
}

/// Clicks the check box @p index of @p dialog twice: each click sets @p config, the value is
/// stored as a Boolean when it differs from the application's default and removed when it equals
/// it.
void expectCheckBoxSetsTheViewAndTheDesign(const DisplayDesign&          design,
                                           const DisplaySettingsDialog&  dialog,
                                           const RenderingConfiguration& config, std::size_t index)
{
    QCheckBox&             box    = dialog.checkBox(DisplaySettingsDialog::kChecks.at(index));
    const std::string_view key    = DisplaySettingsDialog::kDocument3DKeys.at(index + 1);
    const bool             before = box.isChecked();
    box.click();
    EXPECT_EQ(box.isChecked(), !before) << key;
    EXPECT_EQ(configured3DText(config), dialog3DText(dialog)) << key;
    EXPECT_EQ(design.stored3D(key), std::string(before ? "false" : "true") + " (Boolean)") << key;
    box.click();
    EXPECT_EQ(configured3DText(config), dialog3DText(dialog)) << key;
    EXPECT_EQ(design.stored3D(key), "none") << key;
}

/// expectCheckBoxSetsTheViewAndTheDesign() of every check box.
void expectEachCheckBoxSetsTheViewAndTheDesign(const DisplayDesign&          design,
                                               const DisplaySettingsDialog&  dialog,
                                               const RenderingConfiguration& config)
{
    for (std::size_t index = 0; index < DisplaySettingsDialog::kChecks.size(); ++index)
    {
        expectCheckBoxSetsTheViewAndTheDesign(design, dialog, config, index);
    }
}

/// Expects the check boxes of @p dialog named as Java's fields, the first three in the box "3D
/// Rendering", the others on the Advanced tab.
void expectThreeDCheckBoxesNamed(const DisplaySettingsDialog& dialog)
{
    const std::array<const char*, 8> names{
        "renderShadowsCheckBox",      "ambientOcclusionCheckBox", "roughnessCheckBox",
        "originAxesCheckBox",         "lightVisualizersCheckBox", "cameraPointOfInterestCheckBox",
        "rotateRocketOnDragCheckBox", "scaleCaretsCheckBox"};
    for (std::size_t index = 0; index < names.size(); ++index)
    {
        const QCheckBox& box    = dialog.checkBox(DisplaySettingsDialog::kChecks.at(index));
        const QWidget*   parent = &dialog.advancedPanel();
        if (index < 3)
        {
            parent = &dialog.renderingPanel();
        }
        EXPECT_EQ(box.objectName(), QString::fromLatin1(names.at(index)));
        EXPECT_EQ(box.parentWidget(), parent);
    }
}

/// A listener of a configuration that counts its notifications into @p count.
struct NotificationCounter
{
    int* count;

    void operator()(const RenderingConfiguration& /*config*/) const { ++*count; }
};

/// The application's twelve 3D keys (View3DPreferences::save()'s).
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

/// Expects every one of the application's twelve 3D keys stored in @p preferences.
void expectEveryApplication3DKeyStored(const Preferences& preferences)
{
    for (const std::string_view key : kApplication3DKeys)
    {
        EXPECT_TRUE(preferences.get(key).has_value()) << key;
    }
}

/// The stored 3D values of a design that bug 122's tests put into it: two equal to the
/// application's defaults (the level of detail HIGH, no shadows), one that is not (the origin
/// axes), and one of a type the getter does not read (a text for "Rotate rocket when dragging").
void putStoredThreeDValues(DocumentPreferences& preferences)
{
    preferences.putInt(DocumentPreferences::kPref3DRenderQuality, 2);
    preferences.putBoolean(DocumentPreferences::kPref3DShadowsEnabled, false);
    preferences.putBoolean(DocumentPreferences::kPref3DOriginAxesVisible, true);
    preferences.putString(DocumentPreferences::kPref3DRotateRocketOnDrag, "yes");
}

/// Expects the stored 3D values of putStoredThreeDValues() in @p design as they were put, the
/// other 3D values absent, and @p otherPreferences other preferences of the design.
void expectStoredThreeDValues(const DisplayDesign& design, std::size_t otherPreferences = 0)
{
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DRenderQuality), "2 (Integer)");
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DShadowsEnabled), "false (Boolean)");
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DOriginAxesVisible), "true (Boolean)");
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DRotateRocketOnDrag), "yes (String)");
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DAmbientOcclusionEnabled), "none");
    EXPECT_EQ(design.documentPreferences().size(), 4U + otherPreferences);
}

TEST_F(DisplaySettingsDialogTest, ShowsJavasThreeDSettings)
{
    // createRenderingSettingsPanel() and createAdvancedSettingsPanel(): the box "3D Rendering"
    // below the colours, the Advanced tab; Java's fields as the object names.
    DisplayDesign               design;
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_EQ(dialog.renderingPanel().title(), QStringLiteral("3D Rendering"));
    EXPECT_EQ(dialog.renderingPanel().objectName(), QStringLiteral("renderingPanel"));
    EXPECT_EQ(dialog.renderingPanel().parentWidget(), &dialog.generalPanel());
    EXPECT_EQ(dialog.tabs().tabText(1), QStringLiteral("Advanced"));
    EXPECT_EQ(dialog.renderQualityLabel().text(), QStringLiteral("Level of detail:"));
    EXPECT_EQ(dialog.renderQualityLabel().objectName(), QStringLiteral("renderQualityLabel"));
    EXPECT_EQ(dialog.renderQualityLabel().buddy(), &dialog.renderQualityCombo());
    const QComboBox& combo = dialog.renderQualityCombo();
    EXPECT_EQ(combo.objectName(), QStringLiteral("renderQualityCombo"));
    ASSERT_EQ(combo.count(), 3);
    EXPECT_EQ(combo.itemText(0), QStringLiteral("Low quality"));
    EXPECT_EQ(combo.itemText(1), QStringLiteral("Normal quality"));
    EXPECT_EQ(combo.itemText(2), QStringLiteral("High quality"));
    expectThreeDCheckBoxesNamed(dialog);
}

TEST_F(DisplaySettingsDialogTest, WithoutALiveViewTheThreeDSettingsShowTheDesignsValuesDisabled)
{
    // DisplaySettingsDialog.java:373-378, 474-479, getCurrentRenderQuality() ... without a scene
    // controller: Figure3DPreferences.get*(docPreferences, prefs), the controls disabled, the box
    // and the tab each ending with the hint. A 3D view made but never switched to is not live.
    DisplayDesign design;
    design.documentPreferences().putInt(DocumentPreferences::kPref3DRenderQuality, 0);
    design.documentPreferences().putBoolean(DocumentPreferences::kPref3DOriginAxesVisible, true);
    View3DPreferences::setShadowsEnabled(design.services.preferences(), true);
    design.panel.setView3DServices(design.services.services());
    static_cast<void>(design.panel.makeView3D());
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_FALSE(dialog.isLive());
    EXPECT_EQ(dialog.renderQualityCombo().currentText(), QStringLiteral("Low quality"));
    EXPECT_EQ(dialog3DText(dialog),
              "quality=0 shadows=true ambientOcclusion=false roughness=true originAxes=true "
              "lightVisualizers=false cameraPointOfInterest=false rotateRocketOnDrag=true "
              "scaleCarets=false");
    expectThreeDControlsEnabled(dialog, false);
    expectLiveHints(dialog, true);
    // A disabled check box takes no click: nothing is written.
    dialog.checkBox(Check::RENDER_SHADOWS).click();
    EXPECT_TRUE(dialog.isChecked(Check::RENDER_SHADOWS));
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DShadowsEnabled), "none");
}

TEST_F(DisplaySettingsDialogTest, AThreeDViewThatCannotShowIsNotLive)
{
    // Java: glUnavailable leaves getSceneController() null. QtRocket's failure panel: the view
    // has no surface, the 3D settings are not live.
    DisplayDesign design;
    design.services.view3DBackend().setUnavailable(QStringLiteral("no OpenGL 3.2"));
    const View3D& view = design.makeLiveView();
    EXPECT_FALSE(view.isLive());
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_FALSE(dialog.isLive());
    expectThreeDControlsEnabled(dialog, false);
    expectLiveHints(dialog, true);
}

TEST_F(DisplaySettingsDialogTest, ALiveViewShowsItsConfigurationEnabled)
{
    // With a scene controller the controls show the live configuration (getCurrent*()), not the
    // design's values, enabled, without the hints; the view stays live in 2D.
    DisplayDesign                 design;
    View3D&                       view   = design.makeLiveView();
    RenderingConfiguration* const config = configurationOf(view);
    ASSERT_NE(config, nullptr);
    config->getQuality().setQuality(RenderQuality::MEDIUM);
    config->getVisualEffects().setRotateRocketOnDrag(false);
    view.stopRendering();
    design.documentPreferences().putBoolean(DocumentPreferences::kPref3DShadowsEnabled, true);
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_TRUE(dialog.isLive());
    EXPECT_EQ(dialog.renderQualityCombo().currentText(), QStringLiteral("Normal quality"));
    EXPECT_EQ(dialog3DText(dialog),
              "quality=1 shadows=false ambientOcclusion=false roughness=true originAxes=false "
              "lightVisualizers=false cameraPointOfInterest=false rotateRocketOnDrag=false "
              "scaleCarets=false");
    expectThreeDControlsEnabled(dialog, true);
    expectLiveHints(dialog, false);
}

TEST_F(DisplaySettingsDialogTest, EachThreeDControlSetsTheLiveViewAndTheDesign)
{
    // applyRenderingChange() and applyVisualEffectsChange(): the live configuration changed and
    // notified, then saveCurrent3DSettingsToDocument(): the nine values, each removed when it
    // equals the application's default (putOrRemove).
    DisplayDesign                 design;
    View3D&                       view   = design.makeLiveView();
    RenderingConfiguration* const config = configurationOf(view);
    ASSERT_NE(config, nullptr);
    int                                                           notified = 0;
    const Signal<const RenderingConfiguration&>::ScopedConnection counting{
        config->changed().connect(NotificationCounter{.count = &notified})};
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    ASSERT_TRUE(design.document->isSaved());

    Gui::Test::chooseItem(dialog.renderQualityCombo(), 0);
    EXPECT_EQ(config->getQuality().getQuality(), RenderQuality::LOW);
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DRenderQuality), "0 (Integer)");
    EXPECT_FALSE(design.document->isSaved());
    EXPECT_EQ(notified, 1);
    // The level shown chosen again: Java's combo box fires its action every time.
    Gui::Test::chooseItem(dialog.renderQualityCombo(), 0);
    EXPECT_EQ(notified, 2);
    Gui::Test::chooseItem(dialog.renderQualityCombo(), 2);
    EXPECT_EQ(config->getQuality().getQuality(), RenderQuality::HIGH);
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DRenderQuality), "none");

    expectEachCheckBoxSetsTheViewAndTheDesign(design, dialog, *config);
    EXPECT_EQ(notified, 3 + (2 * static_cast<int>(DisplaySettingsDialog::kChecks.size())));
    // The values relative to the application's default of the moment.
    View3DPreferences::setShadowsEnabled(design.services.preferences(), true);
    dialog.checkBox(Check::AMBIENT_OCCLUSION).click();
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DShadowsEnabled), "false (Boolean)");
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DAmbientOcclusionEnabled),
              "true (Boolean)");
    EXPECT_TRUE(dialog.isOriginallySaved());
}

TEST_F(DisplaySettingsDialogTest, TheThreeDColoursReachTheWindowsThreeDView)
{
    // update3DView() and updateTextColors(): the panel's updateBackgroundColors() and
    // updateTextColors() give the 3D view the design's colour, else the application's default,
    // else none (the theme's); the 2D views keep theirs.
    DisplayDesign               design;
    const View3D&               view = design.makeLiveView();
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_3D, QColor(1, 2, 3));
    EXPECT_EQ(design.stored(Item::BACKGROUND_3D), "1,2,3");
    EXPECT_EQ(view.customBackgroundColor(), QColor(1, 2, 3));
    EXPECT_EQ(view.linearBackground(),
              DesignViewColors::linearBackground3D(design.documentPreferences(),
                                                   design.services.preferences(),
                                                   QGuiApplication::palette()));
    EXPECT_TRUE(dialog.resetButton(Item::BACKGROUND_3D).isEnabled());
    EXPECT_EQ(design.panel.figure().backgroundColor(),
              ThemeColors::color(ThemeColors::Key::BACKGROUND));
    chooseDisplayColor(design.prompts(), dialog, Item::TEXT_3D, QColor(4, 5, 6));
    EXPECT_EQ(design.stored(Item::TEXT_3D), "4,5,6");
    EXPECT_EQ(view.customTextColor(), QColor(4, 5, 6));
    EXPECT_FALSE(design.panel.physics().info().customTextColor().isValid());

    dialog.resetButton(Item::BACKGROUND_3D).click();
    EXPECT_EQ(design.stored(Item::BACKGROUND_3D), "none");
    EXPECT_FALSE(view.customBackgroundColor().isValid());
    EXPECT_EQ(view.backgroundColor(), ThemeColors::color(ThemeColors::Key::BACKGROUND));
    EXPECT_FALSE(dialog.resetButton(Item::BACKGROUND_3D).isEnabled());
    // With an application default the reset shows it (OpenRocket bug 91's fix, as in 2D).
    design.services.preferences().putString(GuiPreferenceKeys::kDefault3dTextColor, "7,8,9");
    dialog.resetButton(Item::TEXT_3D).click();
    EXPECT_EQ(design.stored(Item::TEXT_3D), "none");
    EXPECT_EQ(dialog.colorButton(Item::TEXT_3D).selectedColor(), QColor(7, 8, 9));
    EXPECT_EQ(view.customTextColor(), QColor(7, 8, 9));
}

TEST_F(DisplaySettingsDialogTest, SaveAsDefaultWeighsAndSavesTheThreeDValues)
{
    // areSettingsAtDefault() weighs the four colours and the nine 3D values against
    // Figure3DPreferences.load(prefs) (G6); saveAsDefaults() stores the colours and all twelve 3D
    // keys (Figure3DPreferences.save(): the values shown with the application's FXAA, MSAA and
    // drag sensitivity).
    DisplayDesign design;
    Preferences&  preferences = design.services.preferences();
    View3DPreferences::setDragRotationSensitivity(preferences, 2.5F);
    View3DPreferences::setMsaaEnabled(preferences, false);
    static_cast<void>(design.makeLiveView());
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_TRUE(dialog.areSettingsAtDefault());
    expectAlreadyAtDefaults(design, dialog, 1);
    dialog.checkBox(Check::RENDER_SHADOWS).click();
    EXPECT_EQ(dialog.defaultStateClickCount(), 0);
    EXPECT_FALSE(dialog.areSettingsAtDefault());
    Gui::Test::chooseItem(dialog.renderQualityCombo(), 1);

    design.prompts().answerYesNo(true);
    dialog.saveAsDefaultButton().click();
    expectEveryApplication3DKeyStored(preferences);
    const View3DPreferences::Values saved = View3DPreferences::load(preferences);
    EXPECT_EQ(saved, dialog.selected3DValues());
    EXPECT_EQ(saved.renderQuality, RenderQuality::MEDIUM);
    EXPECT_TRUE(saved.shadowsEnabled);
    EXPECT_FALSE(saved.msaaEnabled);
    EXPECT_EQ(saved.dragRotationSensitivity, 2.5F);
    EXPECT_TRUE(dialog.areSettingsAtDefault());
    // The theme's 3D colours are no default.
    EXPECT_EQ(design.storedDefault(Item::BACKGROUND_3D), "none");
    EXPECT_EQ(design.storedDefault(Item::TEXT_3D), "none");
    // A 3D colour of the design's own is no default either.
    chooseDisplayColor(design.prompts(), dialog, Item::TEXT_3D, QColor(1, 2, 3));
    EXPECT_FALSE(dialog.areSettingsAtDefault());
}

TEST_F(DisplaySettingsDialogTest, ADesignsOwnThreeDValuesAreNoDefaultsAlsoWithoutALiveView)
{
    // Java weighs the values shown, the design's without a live view.
    DisplayDesign design;
    design.documentPreferences().putBoolean(DocumentPreferences::kPref3DCaretScaleWithView, true);
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    EXPECT_FALSE(dialog.isLive());
    EXPECT_FALSE(dialog.areSettingsAtDefault());
    design.prompts().answerYesNo(true);
    dialog.saveAsDefaultButton().click();
    EXPECT_TRUE(View3DPreferences::isCaretScaleWithView(design.services.preferences()));
    EXPECT_TRUE(dialog.areSettingsAtDefault());
}

TEST_F(DisplaySettingsDialogTest, CancelPutsTheDesignsThreeDValuesBackAsStored)
{
    // OpenRocket bug 122: Java's Cancel wrote the 3D values back through
    // Figure3DPreferences.saveToDocument(), which removed the design's own values equal to this
    // computer's defaults (here the level of detail HIGH and no shadows), also after a plain
    // Cancel without a live view, and marked the design saved. QtRocket's Cancel puts back the
    // stored values themselves (a text where a boolean belongs too), and the live view's
    // configuration as the dialog showed it.
    DisplayDesign design;
    putStoredThreeDValues(design.documentPreferences());
    design.document->setSaved(true);
    {
        const DisplaySettingsDialog dialog(design.panel, design.services.services());
        dialog.cancelButton().click();
    }
    expectStoredThreeDValues(design);
    EXPECT_TRUE(design.document->isSaved());

    View3D&                             view   = design.makeLiveView();
    const RenderingConfiguration* const config = configurationOf(view);
    ASSERT_NE(config, nullptr);
    const std::string shown = configured3DText(*config);
    EXPECT_EQ(shown,
              "quality=2 shadows=false ambientOcclusion=false roughness=true "
              "originAxes=true lightVisualizers=false cameraPointOfInterest=false "
              "rotateRocketOnDrag=true scaleCarets=false");
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    Gui::Test::chooseItem(dialog.renderQualityCombo(), 0);
    dialog.checkBox(Check::RENDER_SHADOWS).click();
    dialog.checkBox(Check::ORIGIN_AXES).click();
    dialog.checkBox(Check::ROTATE_ROCKET_ON_DRAG).click();
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DRotateRocketOnDrag), "false (Boolean)");
    EXPECT_FALSE(design.document->isSaved());
    EXPECT_TRUE(dialog.isOriginallySaved());
    dialog.cancelButton().click();
    expectStoredThreeDValues(design);
    EXPECT_TRUE(design.document->isSaved());
    EXPECT_EQ(configured3DText(*config), shown);
    // The controls as they were shown (revert3DRenderingSettings()).
    EXPECT_EQ(dialog3DText(dialog), shown);
}

TEST_F(DisplaySettingsDialogTest, CancelLeavesAnUnsavedDesignUnsavedAfterAThreeDChange)
{
    // originalDocumentWasSaved false: Cancel puts the 3D values back, those equal to this
    // computer's defaults too (OpenRocket bug 122: Java's Cancel strips them, where the change
    // stays unsaved), and leaves the saved state.
    DisplayDesign design;
    design.documentPreferences().putBoolean(DocumentPreferences::kPrefShowWarnings, false);
    putStoredThreeDValues(design.documentPreferences());
    ASSERT_FALSE(design.document->isSaved());
    View3D&                             view   = design.makeLiveView();
    const RenderingConfiguration* const config = configurationOf(view);
    ASSERT_NE(config, nullptr);
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    dialog.checkBox(Check::SCALE_CARETS).click();
    EXPECT_TRUE(config->getVisualEffects().isCaretScaleWithView());
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DCaretScaleWithView), "true (Boolean)");
    dialog.cancelButton().click();
    expectStoredThreeDValues(design, 1);
    EXPECT_EQ(design.stored3D(DocumentPreferences::kPref3DCaretScaleWithView), "none");
    EXPECT_FALSE(config->getVisualEffects().isCaretScaleWithView());
    EXPECT_FALSE(design.document->isSaved());
}

TEST_F(DisplaySettingsDialogTest, CancelPutsTheThreeDColoursBackIntoTheWindowsThreeDView)
{
    // cancelAndDispose(): putColor(original3DBgColor, original3DTextColor), update3DView(),
    // updateTextColors(): the stored colours back, and the 3D view with them (a colour of the
    // design's own, and none for the theme's).
    DisplayDesign design;
    design.documentPreferences().putColor(DocumentPreferences::kPref3DBackgroundColor,
                                          Color(10, 20, 30));
    const View3D&               view = design.makeLiveView();
    const DisplaySettingsDialog dialog(design.panel, design.services.services());
    chooseDisplayColor(design.prompts(), dialog, Item::BACKGROUND_3D, QColor(1, 2, 3));
    chooseDisplayColor(design.prompts(), dialog, Item::TEXT_3D, QColor(4, 5, 6));
    ASSERT_EQ(view.customBackgroundColor(), QColor(1, 2, 3));
    ASSERT_EQ(view.customTextColor(), QColor(4, 5, 6));
    dialog.cancelButton().click();
    EXPECT_EQ(design.stored(Item::BACKGROUND_3D), "10,20,30");
    EXPECT_EQ(design.stored(Item::TEXT_3D), "none");
    EXPECT_EQ(view.customBackgroundColor(), QColor(10, 20, 30));
    EXPECT_FALSE(view.customTextColor().isValid());
    EXPECT_EQ(view.linearBackground(),
              DesignViewColors::linearBackground3D(design.documentPreferences(),
                                                   design.services.preferences(),
                                                   QGuiApplication::palette()));
}

}  // namespace

}  // namespace QtRocket::Gui

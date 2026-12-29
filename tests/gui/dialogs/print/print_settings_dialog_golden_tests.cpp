// The print settings dialog (dialogs/print/PrintSettingsDialog) against OpenRocket's own, as the
// gui-pins family print-dialog walked it (PrintDialogPins.h, its settings): over red, blue, Legal
// and landscape, as it opens and after Reset, with A4 the default paper. Compared: the title, the
// modality, that it can be resized, the default button, every label, both colours, both combo
// boxes with their items and what they show, the buttons in their order, and the settings.
// PrintSettingsDialogTests.cpp holds what a walk does not show: the edits and how it closes.
//
// After Reset the dialog is compared with the table's fixed form: OpenRocket bug 249, "The print
// settings' Reset does not reset the two combo boxes", is fixed here. In the table's OpenRocket
// form the two colours are reset, but the combo boxes go on showing Legal and Landscape while the
// settings have A4 and portrait (ResetDiffersFromOpenRocketInTheTwoComboBoxesAlone).

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QColor>
#include <QComboBox>
#include <QList>
#include <QPushButton>
#include <QString>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/print/PrintSettingsDialog.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "ScriptedUserPrompts.h"
#include "dialogs/print/PrintDialogPins.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::dialogWalk;
using Gui::Test::expectSameLines;
using Gui::Test::PrintDialogPins;
using Gui::Test::printDialogPinsOrFail;
using Gui::Test::PrintSettingsDialogPin;
using Gui::Test::printSettingsLine;
using Gui::Test::ScriptedUserPrompts;
using QtRocket::Test::findSwingEntryByName;
using QtRocket::Test::SwingColorPin;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::swingEntryKindName;
using QtRocket::Test::SwingEntryPin;

using Lines = std::vector<std::string>;
using Walk  = std::vector<SwingEntryPin>;

using PrintSettingsDialogGolden = Gui::Test::GuiTest;

/// The entry @p entry in the form of dialogWalk(): a colour button is there a button without a
/// text and with an icon (its colour: expectShown()).
[[nodiscard]] std::string walkLine(const SwingEntryPin& entry)
{
    std::string line;
    switch (entry.kind)
    {
        case SwingEntryKind::LABEL:
            line = "LABEL ";
            line += entry.textOrEmpty();
            break;
        case SwingEntryKind::BUTTON:
            line = "BUTTON ";
            line += entry.textOrEmpty();
            break;
        case SwingEntryKind::COLOR:
            line = "BUTTON  icon";
            break;
        case SwingEntryKind::COMBO:
            line = "COMBO selected=";
            line += entry.textOrEmpty();
            line += " items=";
            for (const std::string& item : entry.items)
            {
                line += &item == &entry.items.front() ? "" : "|";
                line += item;
            }
            break;
        default:
            line = "a kind the dialog has not: ";
            line += swingEntryKindName(entry.kind);
            break;
    }
    if (!entry.enabled)
    {
        line += " disabled";
    }
    if (entry.tip.has_value())
    {
        line += " tip=" + *entry.tip;
    }
    return line;
}

[[nodiscard]] Lines walkLines(const Walk& walk)
{
    Lines lines;
    lines.reserve(walk.size());
    std::ranges::transform(walk, std::back_inserter(lines), walkLine);
    return lines;
}

/// The colours of @p walk's colour buttons, in order.
[[nodiscard]] std::vector<QColor> coloursOf(const Walk& walk)
{
    std::vector<QColor> colours;
    for (const SwingEntryPin& entry : walk)
    {
        if (entry.color.has_value())
        {
            const SwingColorPin& color = *entry.color;
            colours.emplace_back(color.red, color.green, color.blue, color.alpha);
        }
    }
    return colours;
}

/// The selected index of @p walk's combo box over the property @p name; -2 without one.
[[nodiscard]] int selectedIndexOf(const Walk& walk, std::string_view name)
{
    const std::optional<std::size_t> index =
        findSwingEntryByName(walk, SwingEntryKind::COMBO, name);
    return index.has_value() ? walk.at(*index).selectedIndex.value_or(-2) : -2;
}

/// @p dialog as it is, against @p walk.
void expectShown(const PrintSettingsDialog& dialog, const Walk& walk)
{
    expectSameLines(dialogWalk(dialog), walkLines(walk));
    EXPECT_EQ((std::vector<QColor>{dialog.fillColorButton().selectedColor(),
                                   dialog.borderColorButton().selectedColor()}),
              coloursOf(walk));
    EXPECT_EQ(dialog.sizeCombo().currentIndex(), selectedIndexOf(walk, "PaperSize"));
    EXPECT_EQ(dialog.orientCombo().currentIndex(), selectedIndexOf(walk, "PaperOrientation"));
}

/// The texts of @p dialog's default buttons.
[[nodiscard]] Lines defaultButtonsOf(const PrintSettingsDialog& dialog)
{
    Lines texts;
    for (const QPushButton* const button : dialog.findChildren<QPushButton*>())
    {
        if (button->isDefault() || button->autoDefault())
        {
            texts.push_back(QtStrings::toUtf8(button->text()));
        }
    }
    return texts;
}

/// The table's dialog over the settings it opens with, A4 the default paper.
class PinnedDialog final
{
public:
    explicit PinnedDialog(const PrintSettingsDialogPin& pin)
      : m_dialog(pin.opened, PaperSize::A4, m_prompts)
    {
    }

    [[nodiscard]] const PrintSettingsDialog& dialog() const noexcept { return m_dialog; }

private:
    ScriptedUserPrompts m_prompts;
    PrintSettingsDialog m_dialog;
};

TEST_F(PrintSettingsDialogGolden, OpensAsOpenRockets)
{
    const PrintDialogPins* const pins = printDialogPinsOrFail();
    ASSERT_NE(pins, nullptr);
    const PrintSettingsDialogPin& pin = pins->settings;
    const PinnedDialog            pinned(pin);
    const PrintSettingsDialog&    dialog = pinned.dialog();
    EXPECT_EQ(QtStrings::toUtf8(dialog.windowTitle()), pin.dialog.title);
    EXPECT_EQ(pin.dialog.modality, "APPLICATION_MODAL");
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    EXPECT_TRUE(pin.dialog.resizable);
    EXPECT_NE(dialog.minimumSize(), dialog.maximumSize());
    ASSERT_TRUE(pin.dialog.defaultButton.has_value());
    EXPECT_EQ(defaultButtonsOf(dialog), Lines{pin.dialog.defaultButton.value_or("")});
    // Escape closes both: PrintSettingsDialogTest.EveryWayToCloseItKeepsTheEdits.
    EXPECT_TRUE(pin.dialog.escape);
    expectShown(dialog, pin.openedWalk);
    EXPECT_EQ(printSettingsLine(dialog.settings()), printSettingsLine(pin.opened));
}

TEST_F(PrintSettingsDialogGolden, ResetsAsOpenRocketShould)
{
    const PrintDialogPins* const pins = printDialogPinsOrFail();
    ASSERT_NE(pins, nullptr);
    const PrintSettingsDialogPin& pin = pins->settings;
    const PinnedDialog            pinned(pin);
    const PrintSettingsDialog&    dialog = pinned.dialog();
    dialog.resetButton().click();
    expectShown(dialog, pin.resetWalkFixed);
    EXPECT_EQ(printSettingsLine(dialog.settings()), printSettingsLine(pin.reset));
}

TEST_F(PrintSettingsDialogGolden, ResetDiffersFromOpenRocketInTheTwoComboBoxesAlone)
{
    // Bug 249: what OpenRocket's own dialog shows after Reset.
    const PrintDialogPins* const pins = printDialogPinsOrFail();
    ASSERT_NE(pins, nullptr);
    const PrintSettingsDialogPin& pin        = pins->settings;
    const Lines                   openRocket = walkLines(pin.resetWalkOfOpenRocket);
    const Lines                   opened     = walkLines(pin.openedWalk);
    const Lines                   fixed      = walkLines(pin.resetWalkFixed);
    EXPECT_EQ(openRocket, opened);
    ASSERT_EQ(openRocket.size(), fixed.size());
    std::vector<SwingEntryKind> differing;
    for (std::size_t index = 0; index < fixed.size(); ++index)
    {
        if (openRocket.at(index) != fixed.at(index))
        {
            differing.push_back(pin.resetWalkFixed.at(index).kind);
        }
    }
    EXPECT_EQ(differing, (std::vector{SwingEntryKind::COMBO, SwingEntryKind::COMBO}));
    EXPECT_EQ(coloursOf(pin.resetWalkOfOpenRocket), coloursOf(pin.resetWalkFixed));
}

TEST_F(PrintSettingsDialogGolden, OffersOpenRocketsPapersAndOrientations)
{
    const PrintDialogPins* const pins = printDialogPinsOrFail();
    ASSERT_NE(pins, nullptr);
    const PrintSettingsDialogPin& pin = pins->settings;
    EXPECT_TRUE(std::ranges::equal(pin.paperSizes, kAllPaperSizes));
    EXPECT_TRUE(std::ranges::equal(pin.orientations, kAllPaperOrientations));
    Lines sizeTexts;
    std::ranges::transform(kAllPaperSizes, std::back_inserter(sizeTexts),
                           [](PaperSize size) { return QtStrings::toUtf8(paperSizeText(size)); });
    EXPECT_EQ(sizeTexts, pin.paperSizeTexts);
    Lines orientationTexts;
    std::ranges::transform(kAllPaperOrientations, std::back_inserter(orientationTexts),
                           [](PaperOrientation orientation) {
                               return QtStrings::toUtf8(paperOrientationText(orientation));
                           });
    EXPECT_EQ(orientationTexts, pin.orientationTexts);
}

}  // namespace

}  // namespace QtRocket::Gui

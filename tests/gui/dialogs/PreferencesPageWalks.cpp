#include "dialogs/PreferencesPageWalks.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QLatin1Char>
#include <QPushButton>
#include <QStringList>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "QtRocket/gui/dialogs/MaterialEditPanel.h"
#include "QtRocket/gui/dialogs/MaterialTableModel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "dialogs/PreferencesPagePins.h"
#include "dialogs/PreferencesPageTranscript.h"

namespace QtRocket::Gui::Test
{

namespace
{

namespace Pins = PreferencesPagePins;

/// The font size of kOpenRocketUiFontSizeSpinner, as its text starts.
constexpr std::string_view kOpenRocketFontSizeText = "SPINNER 12";

/// The Graphics page's line after which QtRocket's "Use Default Editor" comes, and that line.
constexpr std::string_view kShowPromptLine       = "  RADIO Show Prompt selected=true";
constexpr std::string_view kUseDefaultEditorLine = "  RADIO Use Default Editor selected=false";

}  // namespace

std::vector<std::string> qtRocketUiPageWalk(int defaultFontSize)
{
    std::vector<std::string> lines;
    for (std::size_t index = 0; index < Pins::kUiPageWalk.size(); ++index)
    {
        if (Pins::kUiPageWalkMarks.at(index) != "out")
        {
            lines.emplace_back(Pins::kUiPageWalk.at(index));
        }
    }
    const std::string spinner =
        "SPINNER " + std::to_string(defaultFontSize) +
        std::string(kOpenRocketUiFontSizeSpinner.substr(kOpenRocketFontSizeText.size()));
    const std::array<TranscriptEdit, 2> edits{{
        {.openRocket = kOpenRocketUiThemeBox, .qtRocket = kQtRocketUiThemeBox},
        {.openRocket = kOpenRocketUiFontSizeSpinner, .qtRocket = spinner},
    }};
    return transcriptEdited(std::move(lines), edits);
}

std::vector<std::string> materialsPageWalk(const MaterialEditPanel& page)
{
    std::vector<std::string>  lines;
    const MaterialTableModel& model = page.model();
    QStringList               columns;
    for (int column = 0; column < model.columnCount(); ++column)
    {
        columns.append(MaterialTableModel::columnName(column));
    }
    lines.push_back("TABLE columns=" + QtStrings::toUtf8(columns.join(QLatin1Char('|'))) +
                    " rows=" + std::to_string(model.rowCount()));
    for (const QPushButton* const button :
         {&page.addButton(), &page.editButton(), &page.deleteButton(), &page.revertButton()})
    {
        lines.push_back("BUTTON " + QtStrings::toUtf8(button->text()) +
                        (button->isEnabled() ? "" : " disabled") +
                        " tip=" + QtStrings::toUtf8(button->toolTip()));
    }
    lines.push_back("LABEL " + QtStrings::toUtf8(page.noteLabel().text()));
    return lines;
}

std::vector<std::string> qtRocketMaterialsPageWalk()
{
    std::vector<std::string> lines;
    for (std::size_t index = 0; index < Pins::kMaterialsPageWalk.size(); ++index)
    {
        if (Pins::kMaterialsPageWalkMarks.at(index).empty())
        {
            lines.emplace_back(Pins::kMaterialsPageWalk.at(index));
        }
        else
        {
            ADD_FAILURE() << "The Materials page's line '" << Pins::kMaterialsPageWalk.at(index)
                          << "' has the mark '" << Pins::kMaterialsPageWalkMarks.at(index)
                          << "', which this walk does not know";
        }
    }
    return lines;
}

std::vector<std::string> qtRocketGraphicsPageWalk()
{
    std::vector<std::string> lines;
    for (std::size_t index = 0; index < Pins::kGraphicsPageWalk.size(); ++index)
    {
        const std::string_view mark = Pins::kGraphicsPageWalkMarks.at(index);
        if (mark.empty() || mark == "items")
        {
            lines.emplace_back(Pins::kGraphicsPageWalk.at(index));
        }
        else
        {
            ADD_FAILURE() << "The Graphics page's line '" << Pins::kGraphicsPageWalk.at(index)
                          << "' has the mark '" << mark << "', which this walk does not know";
        }
        if (Pins::kGraphicsPageWalk.at(index) == kShowPromptLine)
        {
            lines.emplace_back(kUseDefaultEditorLine);
        }
    }
    const std::array<TranscriptEdit, 1> edits{{
        {.openRocket = kOpenRocketLevelOfDetailBox, .qtRocket = kQtRocketLevelOfDetailBox},
    }};
    return transcriptEdited(std::move(lines), edits);
}

}  // namespace QtRocket::Gui::Test

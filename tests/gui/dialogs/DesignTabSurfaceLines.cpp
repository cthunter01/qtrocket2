#include "dialogs/DesignTabSurfaceLines.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QDialog>
#include <Qt>

#include <gtest/gtest.h>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/Error.h"
#include "goldens/DesignTabPins.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui::Test
{

std::string designTabEntryLine(std::string_view indent, std::string_view kind,
                               const std::string& text, const std::vector<std::string>& items,
                               bool icon)
{
    std::string line = std::string(indent) + std::string(kind);
    if (!text.empty())
    {
        line += " " + text;
    }
    for (std::size_t index = 0; index < items.size(); ++index)
    {
        line += (index == 0 ? " " : " | ") + items[index];
    }
    return line + (icon ? " [icon]" : "");
}

std::string designTabTitleLine(const QDialog& dialog)
{
    return "title " + QtStrings::toUtf8(dialog.windowTitle()) +
           (dialog.windowModality() == Qt::ApplicationModal ? " modal" : "");
}

DesignTabSurfaceLines designTabSurfaceLines(std::string_view id)
{
    const Result<QtRocket::Test::DesignTabPins>& pins = QtRocket::Test::designTabPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return {};
    }
    const QtRocket::Test::DesignTabSurfacePin* surface = pins->find(id);
    if (surface == nullptr)
    {
        ADD_FAILURE() << "no surface " << id;
        return {};
    }
    DesignTabSurfaceLines lines{"title " + surface->title +
                                (surface->modal.value_or(false) ? " modal" : "")};
    for (const QtRocket::Test::SwingEntryPin& entry : surface->entries)
    {
        lines.push_back(designTabEntryLine(entry.parent.has_value() ? "  " : "",
                                           QtRocket::Test::swingEntryKindName(entry.kind),
                                           entry.text.value_or(""), entry.items, entry.icon));
    }
    return lines;
}

DesignTabSurfaceLines designTabChangedLines(const DesignTabSurfaceLines&            lines,
                                            const std::vector<DesignTabLineChange>& changes)
{
    DesignTabSurfaceLines changed;
    for (const std::string& line : lines)
    {
        std::optional<std::string> shown = line;
        for (const DesignTabLineChange& change : changes)
        {
            if (change.first == line)
            {
                shown = change.second;
            }
        }
        if (shown.has_value())
        {
            changed.push_back(*shown);
        }
    }
    for (const DesignTabLineChange& change : changes)
    {
        if (std::ranges::find(lines, change.first) == lines.end())
        {
            ADD_FAILURE() << "OpenRocket's walk has no line " << change.first;
        }
    }
    return changed;
}

}  // namespace QtRocket::Gui::Test

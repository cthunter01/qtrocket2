#include "QtRocket/gui/widgets/CADataTypeAdapter.h"

#include <cstddef>
#include <span>
#include <string>
#include <vector>

#include <QString>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADataTypeGroup.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/DataType.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

const CADataTypeAdapter& CADataTypeAdapter::instance() noexcept
{
    static const CADataTypeAdapter kAdapter{};
    return kAdapter;
}

std::vector<QString> CADataTypeAdapter::groupTitles() const
{
    std::vector<QString> titles;
    titles.reserve(kAllCADataTypeGroups.size());
    for (const CADataTypeGroup group : kAllCADataTypeGroups)
    {
        titles.push_back(enumText(group));
    }
    return titles;
}

std::size_t CADataTypeAdapter::groupOf(const DataType& type) const
{
    return groupIndex(typed<CADataType>(type).getGroup());
}

QString CADataTypeAdapter::text(const DataType& type) const
{
    // CAPlotTypeSelector.getDisplayString(): StringUtils.removeHTMLTags(item.getName()).
    return QtStrings::fromUtf8(
        Strings::removeHtmlTags(QtStrings::toUtf8(caDataTypeText(typed<CADataType>(type)))));
}

std::string CADataTypeAdapter::sortKey(const DataType& type) const
{
    // CADataType.toString(): the name, its HTML included.
    return QtStrings::toUtf8(caDataTypeText(typed<CADataType>(type)));
}

bool CADataTypeAdapter::equals(const DataType& left, const DataType& right) const
{
    return typed<CADataType>(left).equals(typed<CADataType>(right));
}

int CADataTypeAdapter::hashCode(const DataType& type) const
{
    return typed<CADataType>(type).hashCode();
}

int CADataTypeAdapter::compare(const DataType& left, const DataType& right) const
{
    return typed<CADataType>(left).compareTo(typed<CADataType>(right));
}

std::size_t CADataTypeAdapter::groupIndex(CADataTypeGroup group)
{
    for (std::size_t index = 0; index < kAllCADataTypeGroups.size(); ++index)
    {
        if (kAllCADataTypeGroups.at(index) == group)
        {
            return index;
        }
    }
    QTROCKET_UNREACHABLE();
}

std::vector<const DataType*> CADataTypeAdapter::dataTypes(std::span<const CADataType* const> types)
{
    return {types.begin(), types.end()};
}

}  // namespace QtRocket::Gui

#include "FakeDataTypeAdapter.h"

#include <cstddef>
#include <string>
#include <vector>

#include <QString>

#include "FakeDataType.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/DataType.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// @p name without its HTML tags (whatever lies between '<' and '>').
[[nodiscard]] std::string withoutTags(const std::string& name)
{
    std::string text;
    bool        inTag = false;
    for (const char letter : name)
    {
        if (letter == '<')
        {
            inTag = true;
        }
        else if (letter == '>')
        {
            inTag = false;
        }
        else if (!inTag)
        {
            text += letter;
        }
    }
    return text;
}

}  // namespace

const FakeDataTypeAdapter& FakeDataTypeAdapter::instance() noexcept
{
    static const FakeDataTypeAdapter kAdapter{};
    return kAdapter;
}

std::vector<QString> FakeDataTypeAdapter::groupTitles() const
{
    return {QStringLiteral("Lengths"), QStringLiteral("Speeds"), QStringLiteral("Unused")};
}

std::size_t FakeDataTypeAdapter::groupOf(const DataType& type) const
{
    return typed<FakeDataType>(type).group();
}

QString FakeDataTypeAdapter::text(const DataType& type) const
{
    return QtStrings::fromUtf8(withoutTags(typed<FakeDataType>(type).getName()));
}

std::string FakeDataTypeAdapter::sortKey(const DataType& type) const
{
    return typed<FakeDataType>(type).getName();
}

bool FakeDataTypeAdapter::equals(const DataType& left, const DataType& right) const
{
    return typed<FakeDataType>(left).equals(typed<FakeDataType>(right));
}

int FakeDataTypeAdapter::hashCode(const DataType& type) const
{
    return typed<FakeDataType>(type).hashCode();
}

int FakeDataTypeAdapter::compare(const DataType& left, const DataType& right) const
{
    return typed<FakeDataType>(left).compareTo(typed<FakeDataType>(right));
}

}  // namespace QtRocket::Gui::Test

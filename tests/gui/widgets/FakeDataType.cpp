#include "FakeDataType.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/simulation/DataType.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// @p text in lower case (ASCII).
[[nodiscard]] std::string lowerCase(std::string text)
{
    std::ranges::transform(text, text.begin(), [](char letter) {
        return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
    });
    return text;
}

/// The fake types, made once (constants of the process).
[[nodiscard]] const std::array<FakeDataType, 4>& allFakeTypes()
{
    static const std::array<FakeDataType, 4> kTypes{
        FakeDataType("Span", unitGroup(UnitGroupId::LENGTH), kFakeLengths, 1, 3),
        FakeDataType("Chord", unitGroup(UnitGroupId::LENGTH), kFakeLengths, 0, 1),
        FakeDataType("<html>Sweep<sup>2</sup></html>", unitGroup(UnitGroupId::VELOCITY),
                     kFakeSpeeds, 1, 2),
        FakeDataType("Speed", unitGroup(UnitGroupId::VELOCITY), kFakeSpeeds, 0, 0),
    };
    return kTypes;
}

}  // namespace

FakeDataType::FakeDataType(std::string name, const UnitGroup& unitGroup, std::size_t group,
                           int priority, int hashCode)
  : m_name(std::move(name)),
    m_unitGroup(&unitGroup),
    m_group(group),
    m_priority(priority),
    m_hashCode(hashCode)
{
}

FakeDataType::~FakeDataType() = default;

bool FakeDataType::equals(const FakeDataType& other) const
{
    return lowerCase(m_name) == lowerCase(other.m_name);
}

int FakeDataType::compareTo(const FakeDataType& other) const noexcept
{
    if (m_group != other.m_group)
    {
        return m_group < other.m_group ? -1 : 1;
    }
    return m_priority - other.m_priority;
}

std::vector<const FakeDataType*> fakeDataTypes()
{
    std::vector<const FakeDataType*> types;
    for (const FakeDataType& type : allFakeTypes())
    {
        types.push_back(&type);
    }
    return types;
}

std::vector<const QtRocket::DataType*> fakeTypes()
{
    const std::vector<const FakeDataType*> types = fakeDataTypes();
    return {types.begin(), types.end()};
}

const FakeDataType& fakeType(const std::string& name)
{
    for (const FakeDataType& type : allFakeTypes())
    {
        if (type.getName() == name)
        {
            return type;
        }
    }
    bug("No fake data type of that name");
}

const FakeDataType& fakeSpanInCapitals()
{
    static const FakeDataType kSpan("SPAN", unitGroup(UnitGroupId::LENGTH), kFakeLengths, 2, 3);
    return kSpan;
}

}  // namespace QtRocket::Gui::Test

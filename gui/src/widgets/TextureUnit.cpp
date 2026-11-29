#include "QtRocket/gui/widgets/TextureUnit.h"

#include <memory>

#include "QtRocket/unit/GeneralUnit.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket::Gui
{

namespace
{

/// The step of the spinners (Java: value + 0.1, value - 0.1).
constexpr double kStep = 0.1;

}  // namespace

TextureUnit::TextureUnit() : GeneralUnit(1, "", 2) { }

double TextureUnit::getNextValue(double value) const
{
    return value + kStep;
}

double TextureUnit::getPreviousValue(double value) const
{
    return value - kStep;
}

const UnitGroup& TextureUnit::group()
{
    static const std::unique_ptr<const UnitGroup> kGroup = [] {
        auto units = std::make_unique<UnitGroup>();
        units->addUnit(std::make_unique<TextureUnit>());
        return units;
    }();
    return *kGroup;
}

}  // namespace QtRocket::Gui

#include "QtRocket/optimization/GenericModifier.h"

#include <expected>
#include <utility>

#include "QtRocket/optimization/AbstractSimulationModifier.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

GenericModifier::GenericModifier(Texts texts, RelatedComponent relatedComponent,
                                 UnitGroupId unitGroup, double multiplier)
  : AbstractSimulationModifier(std::move(texts), relatedComponent, unitGroup),
    m_multiplier(multiplier)
{
    if (MathUtil::equals(multiplier, 0))
    {
        bug("multiplier is zero");
    }
}

Result<double> GenericModifier::getCurrentSIValue(const Simulation& simulation) const
{
    const Result<double> value = readValue(simulation);
    if (!value.has_value())
    {
        return std::unexpected(value.error());
    }
    return *value * m_multiplier;
}

Result<void> GenericModifier::modify(Simulation& simulation, double scaledValue) const
{
    const double siValue = toBaseValue(scaledValue) / m_multiplier;
    return writeValue(simulation, siValue);
}

}  // namespace QtRocket

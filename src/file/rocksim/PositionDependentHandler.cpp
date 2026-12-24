#include "QtRocket/file/rocksim/PositionDependentHandler.h"

#include <expected>
#include <string_view>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimLocationMode.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

PositionDependentHandler::PositionDependentHandler(const DocumentLoadingContext& context, int depth)
  : BaseHandler(context, depth)
{
}

Result<void> PositionDependentHandler::closeElement(std::string_view  element,
                                                    const Attributes& attributes,
                                                    std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed = BaseHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (element == RockSimCommonConstants::kXb)
    {
        // Not caught, as in Java: the load fails.
        const Result<double> position = parseDouble(content);
        if (!position)
        {
            return std::unexpected(position.error());
        }
        m_positionValue =
            *position / static_cast<double>(RockSimCommonConstants::kRockSimToOpenRocketLength);
    }
    if (element == RockSimCommonConstants::kLocationMode)
    {
        const Result<int> code = parseInt(content);
        if (!code)
        {
            return std::unexpected(code.error());
        }
        m_axialMethod = asOpenRocket(rockSimLocationModeFromCode(*code));
    }
    return {};
}

Result<void> PositionDependentHandler::endHandler(std::string_view  element,
                                                  const Attributes& attributes,
                                                  std::string_view content, WarningSet& warnings)
{
    if (Result<void> ended = BaseHandler::endHandler(element, attributes, content, warnings);
        !ended)
    {
        return ended;
    }
    setLocation();
    return {};
}

void PositionDependentHandler::setLocation()
{
    RocketComponent& component = getComponent();
    // A ComponentAssembly, a ParallelStage among them, that is in no tree.
    if (isAssembly(component.kind()) && component.getParent() == nullptr)
    {
        return;
    }
    component.setAxialMethod(m_axialMethod);
    if (m_axialMethod == AxialMethod::BOTTOM)
    {
        component.setAxialOffset(-1.0 * m_positionValue);
    }
    else
    {
        component.setAxialOffset(m_positionValue);
    }
}

}  // namespace QtRocket

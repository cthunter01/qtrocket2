#include "QtRocket/file/rocksim/PodHandler.h"

#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <memory>
#include <numbers>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/AttachedPartsHandler.h"
#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/BodyTubeHandler.h"
#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/RockSimAppearanceBuilder.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/position/AnglePositionable.h"
#include "QtRocket/rocket/position/RadiusMethod.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

using Constants = RockSimCommonConstants;

/// Subtracts @p angleOffset from the angle offset of every component below @p c that has one,
/// not below an assembly (PodHandler.subtractAngleOffset()).
void subtractAngleOffset(RocketComponent& c, double angleOffset)
{
    for (std::size_t i = 0; i < c.getChildCount(); ++i)
    {
        RocketComponent& child = c.getChild(i);
        if (auto* const anglePositionable = dynamic_cast<AnglePositionable*>(&child))
        {
            double angle = anglePositionable->getAngleOffset() - angleOffset;
            if (dynamic_cast<const LaunchLug*>(&child) != nullptr &&
                !MathUtil::equals(std::abs(angle), std::numbers::pi))
            {
                // OpenRocket bug 261 (fixed; see the class comment): the same angle within half a
                // turn, as a fin set reduces the difference itself. One that is half a turn but
                // for rounding is left to the lug's clamp, which keeps its sign.
                angle = MathUtil::reducePi(angle);
            }
            anglePositionable->setAngleOffset(angle);
        }
        if (!isAssembly(child.kind()))
        {
            subtractAngleOffset(child, angleOffset);
        }
    }
}

}  // namespace

PodHandler::PodHandler(const DocumentLoadingContext& context, RocketComponent& c,
                       WarningSet& warnings, int depth)
  : PositionDependentHandler(context, depth), m_parent(&c)
{
    std::unique_ptr<PodSet>        podSet        = newComponent<PodSet>();
    std::unique_ptr<ParallelStage> parallelStage = newComponent<ParallelStage>();
    m_podSet                                     = podSet.get();
    m_parallelStage                              = parallelStage.get();
    // The booster will now follow the same config changes as the podset (Java:
    // podSet.addConfigListener(parallelStage)): each setter below is the stage's too.

    // RockSim only supports one pod instance
    m_parallelStage->setInstanceCount(1);
    m_podSet->setInstanceCount(1);

    // RockSim radial offset is relative to the center of the parent. Java's
    // PodSet.setRadiusMethod() calls the stage's first, then, when its own method changes, its
    // own setRadius() with its radius, which calls the stage's setRadius() first.
    m_parallelStage->setRadiusMethod(RadiusMethod::FREE);
    if (m_podSet->getRadiusMethod() != RadiusMethod::FREE)
    {
        const double radius = getRadius(m_podSet->getRadiusMethod(), m_podSet->getParent(),
                                        m_podSet, m_podSet->getRadiusOffset());
        m_parallelStage->setRadius(RadiusMethod::FREE, radius);
    }
    m_podSet->setRadiusMethod(RadiusMethod::FREE);

    attachOrKeep(c, std::move(podSet), warnings);
    attachOrKeep(c, std::move(parallelStage), warnings);
}

Result<ElementHandler*> PodHandler::openElement(std::string_view element,
                                                const Attributes& /*attributes*/,
                                                WarningSet& warnings)
{
    // RockSim pods allow body tubes, not inner tubes
    if (element == Constants::kBodyTube)
    {
        // Not OpenRocket's: the depth (see AttachedPartsHandler).
        const int depth = getDepth() + 1;
        if (AttachedPartsHandler::isNestedTooDeeply(depth, element, warnings))
        {
            return nullptr;
        }
        return keepChildHandler(
            std::make_unique<BodyTubeHandler>(getContext(), *m_podSet, warnings, depth));
    }
    if (element == Constants::kAttachedParts)
    {
        return attachedPartsHandler(*m_podSet);
    }
    return &PlainTextHandler::instance();
}

Result<void> PodHandler::closeElement(std::string_view element, const Attributes& attributes,
                                      std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed =
            PositionDependentHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    mirrorCommonElement(element, content);
    return closePodElement(element, content);
}

void PodHandler::mirrorCommonElement(std::string_view element, std::string_view content)
{
    ParallelStage& stage = *m_parallelStage;
    if (element == Constants::kName)
    {
        stage.setName(content);
    }
    if (element == Constants::kUseKnownCg)
    {
        setOverride(stage, content == "1", getMass(), getCG());
    }
    if (element == Constants::kColor)
    {
        // BaseHandler gives the pod set the colour when it can be read, and so the stage.
        const std::string_view trimmed = Strings::trim(content);
        if (!trimmed.empty())
        {
            if (const Result<Color> color = RockSimAppearanceBuilder::parseColor(trimmed); color)
            {
                stage.setColor(*color);
            }
        }
    }
}

Result<void> PodHandler::closePodElement(std::string_view element, std::string_view content)
{
    // Java reads these outside a try: a number that cannot be read fails the load.
    if (element == Constants::kRadialAngle)
    {
        const Result<double> angle = parseDouble(content);
        if (!angle)
        {
            return std::unexpected(angle.error());
        }
        m_parallelStage->setAngleOffset(*angle);
        m_podSet->setAngleOffset(*angle);
    }
    if (element == Constants::kRadialLoc)
    {
        const Result<double> radius = parseDouble(content);
        if (!radius)
        {
            return std::unexpected(radius.error());
        }
        const double offset = *radius / static_cast<double>(Constants::kRockSimToOpenRocketLength);
        m_parallelStage->setRadiusOffset(offset);
        m_podSet->setRadiusOffset(offset);
    }
    if (element == Constants::kDetachable)
    {
        const Result<int> value = parseInt(content);
        if (!value)
        {
            return std::unexpected(value.error());
        }
        m_isDetachable = *value == 1;
    }
    if (element == Constants::kRemoved)
    {
        const Result<int> value = parseInt(content);
        if (!value)
        {
            return std::unexpected(value.error());
        }
        m_isEjected = *value == 1;
    }
    return {};
}

Result<void> PodHandler::endHandler(std::string_view element, const Attributes& attributes,
                                    std::string_view content, WarningSet& warnings)
{
    if (Result<void> ended =
            PositionDependentHandler::endHandler(element, attributes, content, warnings);
        !ended)
    {
        return ended;
    }
    // Java's setLocation() set the axial method of the pod set in the tree, and so the stage's.
    // Not OpenRocket's: only a stage in the tree takes one (see the class comment).
    if (m_podSet->getParent() != nullptr && m_parallelStage->getParent() != nullptr)
    {
        m_parallelStage->setAxialMethod(m_podSet->getAxialMethod());
    }

    // Since RockSim stores the angle offset of pod children in absolute coordinates (not relative
    // to the parent pod set), we need to subtract the parent pod set angle offset from this
    // component's offset
    subtractAngleOffset(*m_podSet, m_podSet->getAngleOffset());

    if (m_isDetachable || m_isEjected)
    {
        detachPod(warnings);
        // Not OpenRocket's: only a stage that is in the rocket is made inactive. One its parent
        // did not take has the number 0, the first stage's, which Java makes inactive (OpenRocket
        // bug 206), and a parent in no rocket has no configuration (Java: IllegalStateException,
        // OpenRocket bug 205; see the class comment).
        Rocket* const rocket = m_isEjected ? m_parent->findRocket() : nullptr;
        if (rocket != nullptr && m_parallelStage->getParent() != nullptr)
        {
            rocket->getSelectedConfiguration().setStageActive(m_parallelStage->getStageNumber(),
                                                              false);
        }
    }
    else
    {
        // It's a normal podset, so remove the booster placeholder
        if (std::unique_ptr<RocketComponent> removed = m_parent->removeChild(m_parallelStage))
        {
            keep(std::move(removed));
        }
    }
    return {};
}

void PodHandler::detachPod(WarningSet& warnings)
{
    // The offsets of the parallel stage can change due to the children, so copy them from the
    // podset and then apply it later
    const double axialOffset  = m_podSet->getAxialOffset();
    const double radiusOffset = m_podSet->getRadiusOffset();

    // Copy the children from the pod to the booster
    const std::size_t childCount = m_podSet->getChildCount();
    for (std::size_t i = 0; i < childCount; i++)
    {
        std::unique_ptr<RocketComponent> child = m_podSet->removeChild(0);
        if (m_parallelStage->isCompatible(*child))
        {
            m_parallelStage->addChild(std::move(child));
        }
        else
        {
            warnings.add(
                std::format("The child component {} of the podset {} is not compatible "
                            "with a parallel stage.",
                            child->getName(), m_podSet->getName()));
            keep(std::move(child));
        }
    }

    // Apply the offsets
    m_parallelStage->setAxialOffset(axialOffset);
    m_parallelStage->setRadiusOffset(radiusOffset);

    // Remove the podset from the parent
    if (std::unique_ptr<RocketComponent> removed = m_parent->removeChild(m_podSet))
    {
        keep(std::move(removed));
    }
}

PodSet& PodHandler::getComponent()
{
    return *m_podSet;
}

Material::Type PodHandler::getMaterialType() const
{
    return Material::Type::BULK;
}

}  // namespace QtRocket

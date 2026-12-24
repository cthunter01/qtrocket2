#include "QtRocket/file/rocksim/RocketDesignHandler.h"

#include <memory>
#include <string_view>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

// The elements of the design, which Java names with literals.
constexpr std::string_view kStage3Parts   = "Stage3Parts";
constexpr std::string_view kStage2Parts   = "Stage2Parts";
constexpr std::string_view kStage1Parts   = "Stage1Parts";
constexpr std::string_view kStageCount    = "StageCount";
constexpr std::string_view kStage3Mass    = "Stage3Mass";
constexpr std::string_view kStage2Mass    = "Stage2Mass";
constexpr std::string_view kStage1Mass    = "Stage1Mass";
constexpr std::string_view kStage3CG      = "Stage3CG";
constexpr std::string_view kStage2CGAlone = "Stage2CGAlone";
constexpr std::string_view kStage1CGAlone = "Stage1CGAlone";
constexpr int              kTwoStages     = 2;
constexpr int              kThreeStages   = 3;

/// A mass of RockSim, grams, as QtRocket's, kilograms.
[[nodiscard]] double massOf(double grams) noexcept
{
    return grams / static_cast<double>(RockSimCommonConstants::kRockSimToOpenRocketMass);
}

/// A length of RockSim, millimetres, as QtRocket's, metres.
[[nodiscard]] double lengthOf(double millimetres) noexcept
{
    return millimetres / static_cast<double>(RockSimCommonConstants::kRockSimToOpenRocketLength);
}

}  // namespace

RocketDesignHandler::RocketDesignHandler(const DocumentLoadingContext& context, RocketComponent& c)
  : m_context(&context), m_component(&c)
{
}

Result<ElementHandler*> RocketDesignHandler::openElement(std::string_view element,
                                                         const Attributes& /*attributes*/,
                                                         WarningSet& warnings)
{
    // In Rocksim stages are from the top down, so a single stage rocket is actually stage '3'. A
    // 2-stage rocket defines stage '2' as the initial booster with stage '3' sitting atop it. And
    // so on.
    if (element == kStage3Parts)
    {
        return openStage(m_stage3Mass, m_stage3CG, warnings);
    }
    if (element == kStage2Parts && m_stageCount >= kTwoStages)
    {
        return openStage(m_stage2Mass, m_stage2CG, warnings);
    }
    if (element == kStage1Parts && m_stageCount == kThreeStages)
    {
        return openStage(m_stage1Mass, m_stage1CG, warnings);
    }
    if (element == RockSimCommonConstants::kName || element == kStageCount ||
        element == kStage3Mass || element == kStage2Mass || element == kStage1Mass ||
        element == kStage3CG || element == kStage2CGAlone || element == kStage1CGAlone)
    {
        return &PlainTextHandler::instance();
    }
    return nullptr;
}

ElementHandler* RocketDesignHandler::openStage(double mass, double cg, WarningSet& warnings)
{
    auto stage = std::make_unique<AxialStage>();
    if (mass > 0.0)
    {
        stage->setMassOverridden(true);
        // Rocksim does not support this type of override
        stage->setSubcomponentsOverriddenMass(true);
        stage->setOverrideMass(mass);
    }
    if (cg > 0.0)
    {
        stage->setCGOverridden(true);
        // Rocksim does not support this type of override
        stage->setSubcomponentsOverriddenCG(true);
        stage->setOverrideCGX(cg);
    }
    AxialStage& added = *stage;
    // Java: component.addChild(stage). Not OpenRocket's: the loader's bounds (see the class
    // comment); a rocket takes every stage.
    if (!BaseHandler::attach(*m_component, stage, warnings))
    {
        return nullptr;
    }
    m_stageHandler = std::make_unique<StageHandler>(*m_context, added);
    return m_stageHandler.get();
}

Result<void> RocketDesignHandler::closeElement(std::string_view element,
                                               const Attributes& /*attributes*/,
                                               std::string_view content, WarningSet& warnings)
{
    if (!closeNumber(element, content))
    {
        // Java: the NumberFormatException.
        warnings.add(BaseHandler::couldNotConvert(element, content));
    }
    return {};
}

bool RocketDesignHandler::closeNumber(std::string_view element, std::string_view content)
{
    if (element == RockSimCommonConstants::kName)
    {
        m_component->setName(content);
        return true;
    }
    if (element == kStageCount)
    {
        const Result<int> count = BaseHandler::parseInt(content);
        if (count)
        {
            m_stageCount = *count;
        }
        return count.has_value();
    }
    double* target = nullptr;
    bool    isMass = true;
    if (element == kStage3Mass)
    {
        target = &m_stage3Mass;
    }
    else if (element == kStage2Mass)
    {
        target = &m_stage2Mass;
    }
    else if (element == kStage1Mass)
    {
        target = &m_stage1Mass;
    }
    else if (element == kStage3CG)
    {
        target = &m_stage3CG;
        isMass = false;
    }
    else if (element == kStage2CGAlone)
    {
        target = &m_stage2CG;
        isMass = false;
    }
    else if (element == kStage1CGAlone)
    {
        target = &m_stage1CG;
        isMass = false;
    }
    if (target == nullptr)
    {
        return true;
    }
    const Result<double> value = BaseHandler::parseDouble(content);
    if (!value)
    {
        return false;
    }
    *target = isMass ? massOf(*value) : lengthOf(*value);
    return true;
}

}  // namespace QtRocket

#include "QtRocket/file/rocksim/export/StageDto.h"

#include <memory>
#include <utility>
#include <vector>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/NoseConeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RocketDesignDto.h"
#include "QtRocket/file/rocksim/export/TransitionDto.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"

namespace QtRocket
{

namespace
{

// RockSim's stage numbers: 3 is always at the top, even if it's the only one.
constexpr int kStage3 = 3;
constexpr int kStage2 = 2;
constexpr int kStage1 = 1;

/// Gives the warning of a mass or CG override of @p stage that does not cover the parts the stage
/// holds, which the file holds as that of the whole stage.
void warnOfTheStagesOverride(const AxialStage& stage, RockSimExportContext& context)
{
    if (stage.getChildCount() == 0)
    {
        return;
    }
    // clang-format off
    // OpenRocket bug (to be numbered): A stage's override that does not cover its subcomponents is exported as that of the whole stage
    // clang-format on
    // Fixed by the warning: the file holds the override as Java writes it.
    const bool massIsItsOwn = stage.isMassOverridden() && !stage.isSubcomponentsOverriddenMass();
    const bool cgIsItsOwn   = stage.isCGOverridden() && !stage.isSubcomponentsOverriddenCG();
    if (massIsItsOwn || cgIsItsOwn)
    {
        context.warnings().add(RockSimExportContext::stageOverride(stage.getName()));
    }
}

}  // namespace

StageDto::StageDto(AxialStage& theORStage, RocketDesignDto& design, int stageNumber,
                   RockSimExportContext& context)
{
    warnOfTheStagesOverride(theORStage, context);
    if (stageNumber == kStage3)
    {
        if (theORStage.isMassOverridden())
        {
            design.setStage3Mass(theORStage.getMass() *
                                 RockSimCommonConstants::kRockSimToOpenRocketMass);
            design.setUseKnownMass(1);
        }
        if (theORStage.isCGOverridden())
        {
            design.setStage3CG(theORStage.getOverrideCGX() *
                               RockSimCommonConstants::kRockSimToOpenRocketLength);
        }
    }

    if (stageNumber == kStage2)
    {
        if (theORStage.isMassOverridden())
        {
            design.setStage2Mass(theORStage.getMass() *
                                 RockSimCommonConstants::kRockSimToOpenRocketMass);
            design.setUseKnownMass(1);
        }
        if (theORStage.isCGOverridden())
        {
            design.setStage2CGAlone(theORStage.getOverrideCGX() *
                                    RockSimCommonConstants::kRockSimToOpenRocketLength);
        }
    }

    if (stageNumber == kStage1)
    {
        if (theORStage.isMassOverridden())
        {
            design.setStage1Mass(theORStage.getMass() *
                                 RockSimCommonConstants::kRockSimToOpenRocketMass);
            design.setUseKnownMass(1);
        }
        if (theORStage.isCGOverridden())
        {
            design.setStage1CGAlone(theORStage.getOverrideCGX() *
                                    RockSimCommonConstants::kRockSimToOpenRocketLength);
        }
    }

    // getChildren() is a copy of the list (as Java's), which the conversion of a child may change.
    const std::vector<RocketComponent*> children = theORStage.getChildren();
    for (RocketComponent* const rocketComponents : children)
    {
        addChild(*rocketComponents, context);
    }
}

void StageDto::addChild(RocketComponent& child, RockSimExportContext& context)
{
    context.warnOfSubcomponentOverride(child);
    // Java's instanceof tests, in their order (StageDTO.java:93-99): a NoseCone is a Transition,
    // so it is tested first.
    if (auto* const nc = dynamic_cast<NoseCone*>(&child))
    {
        // Java: toNoseConeDTO(), a flipped nose cone as a transition.
        if (nc->isFlipped())
        {
            addExternalPart(std::make_unique<TransitionDto>(*nc, context));
        }
        else
        {
            addExternalPart(std::make_unique<NoseConeDto>(*nc, context));
        }
    }
    else if (auto* const bt = dynamic_cast<BodyTube*>(&child))
    {
        addExternalPart(std::make_unique<BodyTubeDto>(*bt, context));
    }
    else if (auto* const tran = dynamic_cast<Transition*>(&child))
    {
        addExternalPart(std::make_unique<TransitionDto>(*tran, context));
    }
    else
    {
        // clang-format off
        // OpenRocket bug (to be numbered): Rail buttons are left out of the RockSim export without a word
        // clang-format on
        // Fixed: Java's chain ends without an else. A stage admits no child of another kind, so
        // this is a safety net.
        context.warnings().add(RockSimExportContext::componentLeftOut(child.getName()));
    }
}

void StageDto::addExternalPart(std::unique_ptr<BasePartDto> theExternalPartDto)
{
    m_externalPart.push_back(std::move(theExternalPartDto));
}

void StageDto::write(RockSimXmlWriter& writer) const
{
    for (const std::unique_ptr<BasePartDto>& part : m_externalPart)
    {
        part->write(writer);
    }
}

}  // namespace QtRocket

#include "QtRocket/file/rocksim/export/ParallelStageDto.h"

#include <memory>
#include <vector>

#include "QtRocket/file/rocksim/export/PodSetDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/RocketComponent.h"

namespace QtRocket
{

ParallelStageDto::ParallelStageDto(ParallelStage& theORParallelStage, RockSimExportContext& context)
  : PodSetDto(theORParallelStage, context)
{
    setDetachable(1);
    setEjected(0);
}

std::vector<std::unique_ptr<ParallelStageDto>> ParallelStageDto::generateParallelStageDtos(
    ParallelStage& theORParallelStage, RockSimExportContext& context)
{
    std::vector<std::unique_ptr<ParallelStageDto>> set;
    // The split owns the stage once it has taken it out of the rocket: it lives until the parts
    // of its instances are made, which hold no component.
    const RocketComponent::SplitResult split = theORParallelStage.splitInstances(false);
    set.reserve(split.components.size());
    for (RocketComponent* const stageInstance : split.components)
    {
        context.registerSplitComponentTree(theORParallelStage, *stageInstance);
        // Java: (ParallelStage) stageInstance, a copy of the stage or the stage itself.
        set.push_back(std::make_unique<ParallelStageDto>(
            Key{}, dynamic_cast<ParallelStage&>(*stageInstance), context));
    }
    return set;
}

}  // namespace QtRocket

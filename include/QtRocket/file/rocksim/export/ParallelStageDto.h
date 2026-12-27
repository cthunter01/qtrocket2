#pragma once

#include <memory>
#include <vector>

#include "QtRocket/file/rocksim/export/PodSetDto.h"

namespace QtRocket
{

class ParallelStage;
class RockSimExportContext;

/// The RockSim pod of a parallel stage (OpenRocket's file/rocksim/export/ParallelStageDTO): a
/// booster is PodSetDto's element <ExternalPod> with Detachable 1 (the pod can be ejected during
/// simulations) and Removed 0.
///
/// RockSim only allows single-instance pods, so a parallel stage of several boosters is written
/// as one pod for each (generateParallelStageDtos(); ParallelStageDTO.java:54-66), as a pod set
/// is (PodSetDto): the stage is split into its instances, here without freezing the rocket
/// (Java: splitInstances(false)), each instance is said to stand for the stage
/// (RockSimExportContext::registerSplitComponentTree(): the serial numbers of the motor mounts
/// and recovery devices inside a booster are filed under the stage's components) and its part is
/// made.
///
/// Differences from Java: as PodSetDto's (the std::unique_ptrs, the Key, the context that is
/// never null, the stage taken without const).
class ParallelStageDto final : public PodSetDto
{
    /// The key to the constructor that generateParallelStageDtos() calls through
    /// std::make_unique, which cannot reach the private one; only ParallelStageDto can make one.
    struct Key
    {
        explicit Key() = default;
    };

public:
    /// Generates the pods of the parallel stage @p theORParallelStage, one for each of its
    /// instances, in their order: physical RockSim parallel stages that retain links to their
    /// source components for the motor-mount and recovery-device references. The stage must be
    /// in a rocket; a stage of several instances is taken out of it and replaced by its
    /// instances.
    [[nodiscard]] static std::vector<std::unique_ptr<ParallelStageDto>> generateParallelStageDtos(
        ParallelStage& theORParallelStage, RockSimExportContext& context);

    /// The pod of the single-instance parallel stage @p theORParallelStage, for
    /// generateParallelStageDtos().
    ParallelStageDto(Key /*key*/, ParallelStage& theORParallelStage, RockSimExportContext& context)
      : ParallelStageDto(theORParallelStage, context)
    {
    }

private:
    /// Copy constructor: fully populates this instance with values taken from the
    /// single-instance parallel stage @p theORParallelStage.
    ParallelStageDto(ParallelStage& theORParallelStage, RockSimExportContext& context);
};

}  // namespace QtRocket

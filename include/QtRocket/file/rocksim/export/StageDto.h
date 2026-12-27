#pragma once

#include <memory>
#include <vector>

#include "QtRocket/file/rocksim/export/BasePartDto.h"

namespace QtRocket
{

class AxialStage;
class RockSimExportContext;
class RockSimXmlWriter;
class RocketComponent;
class RocketDesignDto;

// The defect of OpenRocket's RockSim export that StageDto answers with a save warning, by its
// marker until it has a number (the marker stays on one line):
// clang-format off
// OpenRocket bug (to be numbered): A stage's override that does not cover its subcomponents is exported as that of the whole stage
// clang-format on

/// Placeholder for a RockSim stage (OpenRocket's file/rocksim/export/StageDTO): the external
/// parts of one stage, which RocketDesignDto writes into <Stage3Parts>, <Stage2Parts> or
/// <Stage1Parts>.
///
/// The conversion of a stage (StageDTO.java:56-101) also writes the stage's overrides into the
/// design's fields, for the stage number given (3 is always at the top, even if it is the only
/// one): a mass override as Stage3Mass, Stage2Mass or Stage1Mass (getMass(), in grams) with
/// UseKnownMass 1, and a CG override as Stage3CG, Stage2CGAlone or Stage1CGAlone
/// (getOverrideCGX(), in mm). The stage's children become its parts in their order, by Java's
/// tests in Java's order: a NoseCone (a flipped one as a TransitionDto, a tail cone), then a
/// BodyTube, then a Transition; a stage holds nothing else (AxialStage::isCompatible()), and a
/// child of another kind would be left out with the warning
/// RockSimExportContext::componentLeftOut(), where Java leaves it out without a word. Before a
/// child's part is made the context is asked for the warning of an override that covers the
/// child's subcomponents (RockSimExportContext::warnOfSubcomponentOverride()); the stage's own
/// override is the design's known mass or CG of the stage, which says just that, and gives none.
///
/// The defect named above this comment (fixed by a warning): Java writes a stage's override as
/// the mass or CG of the whole stage (StageDTO.java:59-90) also when it does not cover the
/// stage's subcomponents, as the check box is at first: in the design the override's mass is then
/// added to the parts' masses, and its CG is that of this mass alone, while RockSim, as the import
/// of either program, takes them in the place of the parts' mass and CG. The file is Java's, and
/// the export gives RockSimExportContext::stageOverride() for a stage that holds parts and has
/// such an override, before the warnings of its parts.
///
/// write() writes the parts alone: the element around them is the design's.
///
/// Making the parts may change the stage's components (BodyTubeDto), which is why the
/// constructor takes the stage without const: RockSimSaver exports a copy of the design's
/// rocket.
class StageDto final
{
public:
    /// A stage without a part, which is written as an empty element.
    StageDto() = default;

    /// Copy constructor: the parts of @p theORStage, and its overrides written into @p design
    /// as those of the stage @p stageNumber (3, 2 or 1; another number writes none).
    StageDto(AxialStage& theORStage, RocketDesignDto& design, int stageNumber,
             RockSimExportContext& context);

    /// Adds @p theExternalPartDto to the end of the stage's parts.
    void addExternalPart(std::unique_ptr<BasePartDto> theExternalPartDto);

    /// The stage's parts, in their order (Java: getExternalPart()).
    [[nodiscard]] const std::vector<std::unique_ptr<BasePartDto>>& getExternalPart() const noexcept
    {
        return m_externalPart;
    }

    /// Writes the stage's parts, in their order, into the element that is open.
    void write(RockSimXmlWriter& writer) const;

private:
    /// Adds the part of the child @p child, by Java's order of the kinds.
    void addChild(RocketComponent& child, RockSimExportContext& context);

    std::vector<std::unique_ptr<BasePartDto>> m_externalPart;
};

}  // namespace QtRocket

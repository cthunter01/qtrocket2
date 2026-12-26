#include "QtRocket/file/rocksim/export/RockSimSaver.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/openrocket/OpenRocketSaver.h"
#include "QtRocket/file/rocksim/export/RockSimDesignDto.h"
#include "QtRocket/file/rocksim/export/RockSimDocumentDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/RocketDesignDto.h"
#include "QtRocket/file/rocksim/export/StageDto.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

/// How many stages a RockSim design holds: Stage3Parts, Stage2Parts and Stage1Parts.
constexpr std::size_t kMaxStages = 3;

// RockSim's stage numbers: the rocket's first stage is 3, the top one, even if it's the only one.
constexpr int kStage3 = 3;
constexpr int kStage2 = 2;
constexpr int kStage1 = 1;

/// The rocket's direct stages, in their order (Java: getAxialStages()).
[[nodiscard]] std::vector<AxialStage*> axialStagesOf(Rocket& rocket)
{
    std::vector<AxialStage*> stages;
    for (RocketComponent* const child : rocket.getChildren())
    {
        if (auto* const stage = dynamic_cast<AxialStage*>(child))
        {
            stages.push_back(stage);
        }
    }
    return stages;
}

/// Java: toRocketDesignDTO() (RockSimSaver.java:125-157).
[[nodiscard]] RocketDesignDto toRocketDesignDto(Rocket& rocket, RockSimExportContext& context)
{
    RocketDesignDto                result;
    const std::vector<AxialStage*> axialStages = axialStagesOf(rocket);

    // OpenRocket bug 183 (fixed): here Java computes the CG of the whole structure,
    // MassCalculator.calculateStructure(rocket.getEmptyConfiguration()), and writes it as
    // Stage321CG (three stages), Stage32CG (two) or Stage3CG (any other count), which an import
    // reads as a CG override of the top stage that covers its subcomponents. QtRocket writes the
    // computed CG nowhere: Stage3CG, Stage2CGAlone and Stage1CGAlone come from a stage's own CG
    // override alone (StageDto), and Stage32CG and Stage321CG stay 0.0. So
    // MassCalculator::calculateStructure() is not called, its result having no reader; with it
    // goes the one failure a probe found Java's export to have, a BugException of InertiaMatrix
    // for a mass that is not finite.
    const std::size_t stageCount = axialStages.size();

    result.setName(rocket.getName());
    // clang-format off
    // OpenRocket bug (to be numbered): A design of more than three stages is exported with its real StageCount but three stages
    // clang-format on
    // Fixed: Java writes the count of the rocket's stages, also when it exports only three of
    // them (RockSimSaver.java:143). The count is that of the stages the file holds, and each
    // stage beyond the third, which Java drops without a word, gives a warning below.
    result.setStageCount(static_cast<int>(std::min(stageCount, kMaxStages)));
    if (stageCount > 0)
    {
        result.setStage3(StageDto(*axialStages[0], result, kStage3, context));
    }
    if (stageCount > 1)
    {
        result.setStage2(StageDto(*axialStages[1], result, kStage2, context));
    }
    if (stageCount > 2)
    {
        result.setStage1(StageDto(*axialStages[2], result, kStage1, context));
    }
    for (std::size_t i = kMaxStages; i < stageCount; ++i)
    {
        context.warnings().add(RockSimExportContext::stageLeftOut(axialStages[i]->getName()));
    }
    // Record the final component serial number in the RockSim design.
    result.setLastSerialNumber(context.lastSerialNumber());

    return result;
}

/// Java: toRockSimDesignDTO().
[[nodiscard]] RockSimDesignDto toRockSimDesignDto(Rocket& rocket, RockSimExportContext& context)
{
    RockSimDesignDto result;
    result.setDesign(toRocketDesignDto(rocket, context));
    return result;
}

}  // namespace

Result<std::string> RockSimSaver::marshalToRockSim(const OpenRocketDocument& document,
                                                   WarningSet&               warnings)
{
    // Java: toRockSimDocumentDTO(). The export works on a copy, which the conversion may change;
    // component serials are references shared by the design, motors, and deployment events, and
    // the context counts them for this export alone.
    const std::unique_ptr<Rocket> exportRocket = document.getRocket().copyRocketWithOriginalId();
    RockSimExportContext          context;
    RockSimDocumentDto            result;
    result.setDesign(toRockSimDesignDto(*exportRocket, context));
    // Java: result.setSimulationResultsList(new SimulationResultsListDTO(doc, context)), of the
    // document's own simulations. Not ported yet: a document without a simulation gets the empty
    // list Java writes for it, one with a simulation is refused.
    if (document.getSimulationCount() > 0)
    {
        context.reportUnported("Simulation");
    }
    result.setEmptySimulationResultsList();

    if (context.firstUnported().has_value())
    {
        return fail(ErrorCode::UNSUPPORTED_FORMAT,
                    RockSimExportContext::unportedKind(*context.firstUnported()));
    }

    // Java: JAXB's marshaller, a fragment with formatted output.
    RockSimXmlWriter writer;
    result.write(writer);

    // clang-format off
    // OpenRocket bug (to be numbered): A character XML 1.0 forbids in a name makes an export no reader opens
    // clang-format on
    // Fixed: the writer left the characters XML 1.0 forbids out of the texts, and the export
    // says so, as the .ork save does.
    if (writer.droppedCharacters() > 0)
    {
        context.warnings().add(OpenRocketSaver::kDroppedCharacters);
    }
    // clang-format off
    // OpenRocket bug (to be numbered): Numbers that are no numbers are written as INF and NaN, and a failed export is a bug report
    // clang-format on
    // Fixed: a NaN or an infinity is written as Java writes it, and the export warns of it. (The
    // other half of the defect: a failure of this function is a Result, where Java's save()
    // throws a BugException.)
    if (writer.wroteNonFinite())
    {
        context.warnings().add(RockSimExportContext::kNonFiniteNumbers);
    }
    warnings.addAll(context.warnings());
    return writer.text();
}

std::int64_t RockSimSaver::estimateFileSize(const OpenRocketDocument& document)
{
    WarningSet                warnings;
    const Result<std::string> payload = marshalToRockSim(document, warnings);
    if (!payload)
    {
        return 0;
    }
    return static_cast<std::int64_t>(payload->size());
}

}  // namespace QtRocket

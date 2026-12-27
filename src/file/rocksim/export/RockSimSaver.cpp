#include "QtRocket/file/rocksim/export/RockSimSaver.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/openrocket/ComponentHandler.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/OpenRocketSaver.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/rocksim/export/AttachableParts.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/ParachuteDto.h"
#include "QtRocket/file/rocksim/export/PodSetDto.h"
#include "QtRocket/file/rocksim/export/RockSimDesignDto.h"
#include "QtRocket/file/rocksim/export/RockSimDocumentDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/RocketDesignDto.h"
#include "QtRocket/file/rocksim/export/SimulationResultsListDto.h"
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

// The stage counts from which a reader takes <Stage2Parts> and <Stage1Parts>
// (RocketDesignHandler).
constexpr int kStage2Count = 2;
constexpr int kStage1Count = 3;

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

/// Gives the warnings of the overrides of @p rocket itself, which have no element in the file: of
/// one that covers the rocket's parts as of any other component's (RockSimExportContext::
/// warnOfSubcomponentOverride()), and of a mass override that does not (or of a rocket without
/// parts), which adds a mass to the design.
void warnOfTheRocketsOverrides(const Rocket& rocket, RockSimExportContext& context)
{
    context.warnOfSubcomponentOverride(rocket);
    // clang-format off
    // OpenRocket bug (to be numbered): A mass override of the rocket itself is lost in the export
    // clang-format on
    // Fixed by the warning: the file is Java's, which exports the stages alone. A CG override that
    // does not cover the parts changes nothing: the rocket has no mass of its own.
    const bool massCovers = rocket.getChildCount() > 0 && rocket.isSubcomponentsOverriddenMass();
    if (rocket.isMassOverridden() && !massCovers)
    {
        context.warnings().add(RockSimExportContext::rocketOverride(rocket.getName()));
    }
}

/// Java: toRocketDesignDTO() (RockSimSaver.java:125-157).
[[nodiscard]] RocketDesignDto toRocketDesignDto(Rocket& rocket, RockSimExportContext& context)
{
    RocketDesignDto                result;
    const std::vector<AxialStage*> axialStages = axialStagesOf(rocket);
    warnOfTheRocketsOverrides(rocket, context);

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

/// What QtRocket's RockSim loader comes to while it reads an exported design, by the bounds it
/// has on a rocket (BaseHandler::fitsLoaderBounds(), AttachedPartsHandler::isNestedTooDeeply()
/// and BaseHandler::countWithinBound()): each counted as the loader counts it, in the order in
/// which it reads the file, and by itself, as though it had no other bound (OpenRocketSaver's
/// rule for an .ork file).
struct LoaderLoad
{
    /// The components below the rocket and the stages, booster sets and pod sets among them
    /// that the loader's tree holds at this point of the file.
    std::size_t components{0};
    std::size_t assemblies{0};
    /// The most of each that the tree holds at any point.
    std::size_t mostComponents{0};
    std::size_t mostAssemblies{0};
    /// The depth of the deepest part: 1 for a stage, 2 for a stage's part, one more for each
    /// <AttachedParts> a part stands in.
    int deepest{0};
    /// The line counts of parachutes above DocumentConfig::kMaxCount, and the largest of them.
    std::size_t countsAboveBound{0};
    int         largestCount{0};

    /// Takes @p made components, of which @p madeAssemblies are assemblies, into the tree at
    /// the depth @p depth.
    void attach(std::size_t made, std::size_t madeAssemblies, int depth) noexcept
    {
        components += made;
        assemblies += madeAssemblies;
        mostComponents = std::max(mostComponents, components);
        mostAssemblies = std::max(mostAssemblies, assemblies);
        deepest        = std::max(deepest, depth);
    }
};

/// Reads @p part, which stands at the depth @p depth, and the parts attached to it into
/// @p load, as the loader's handlers read the part's element.
void readPart(const BasePartDto& part, int depth, LoaderLoad& load)
{
    // PodHandler makes a pod set and a parallel stage for an <ExternalPod> and attaches both
    // before it reads the pod's parts; the one the pod is not leaves the tree when the element
    // ends. Every other part is one component.
    const bool        isPod = dynamic_cast<const PodSetDto*>(&part) != nullptr;
    const std::size_t made  = isPod ? 2 : 1;
    load.attach(made, isPod ? made : 0, depth);
    if (const auto* const parachute = dynamic_cast<const ParachuteDto*>(&part);
        parachute != nullptr && parachute->getShroudLineCount() > DocumentConfig::kMaxCount)
    {
        ++load.countsAboveBound;
        load.largestCount = std::max(load.largestCount, parachute->getShroudLineCount());
    }
    if (const auto* const holder = dynamic_cast<const AttachableParts*>(&part))
    {
        for (const std::unique_ptr<BasePartDto>& attached : holder->getAttachedParts())
        {
            readPart(*attached, depth + 1, load);
        }
    }
    if (isPod)
    {
        --load.components;
        --load.assemblies;
    }
}

/// Reads @p stage, a stage of the file, and its parts into @p load.
void readStage(const StageDto& stage, LoaderLoad& load)
{
    load.attach(1, 1, StageHandler::kPartDepth - 1);
    for (const std::unique_ptr<BasePartDto>& part : stage.getExternalPart())
    {
        readPart(*part, StageHandler::kPartDepth, load);
    }
}

/// What the loader comes to while it reads @p design: RocketDesignHandler makes a stage for
/// <Stage3Parts> always, for <Stage2Parts> when the stage count is at least 2 and for
/// <Stage1Parts> when it is 3.
[[nodiscard]] LoaderLoad loaderLoadOf(const RocketDesignDto& design)
{
    LoaderLoad load;
    readStage(design.getStage3(), load);
    if (design.getStageCount() >= kStage2Count)
    {
        readStage(design.getStage2(), load);
    }
    if (design.getStageCount() == kStage1Count)
    {
        readStage(design.getStage1(), load);
    }
    return load;
}

/// Java: toRockSimDesignDTO(). @p load is set to what QtRocket's loader would come to while it
/// reads the design (QtRocket's own).
[[nodiscard]] RockSimDesignDto toRockSimDesignDto(Rocket& rocket, RockSimExportContext& context,
                                                  LoaderLoad& load)
{
    RockSimDesignDto result;
    RocketDesignDto  design = toRocketDesignDto(rocket, context);
    load                    = loaderLoadOf(design);
    result.setDesign(std::move(design));
    return result;
}

/// Adds the save warnings for the bounds of QtRocket's loader that a file of @p bytes bytes
/// whose design comes to @p load exceeds, in OpenRocketSaver's order and with its texts (see
/// the header).
void addLoaderBoundWarnings(std::size_t bytes, const LoaderLoad& load, WarningSet& warnings)
{
    if (bytes > GeneralRocketLoader::kMaxDocumentBytes)
    {
        warnings.add(OpenRocketSaver::documentBeyondLoaderBound(bytes));
    }
    if (load.mostComponents > DocumentConfig::kMaxComponents)
    {
        warnings.add(OpenRocketSaver::componentsBeyondLoaderBound(load.mostComponents));
    }
    if (load.deepest > ComponentHandler::kMaxDepth)
    {
        warnings.add(
            OpenRocketSaver::nestingBeyondLoaderBound(static_cast<std::size_t>(load.deepest)));
    }
    if (load.mostAssemblies > DocumentConfig::kMaxAssemblies)
    {
        warnings.add(OpenRocketSaver::assembliesBeyondLoaderBound(load.mostAssemblies));
    }
    if (load.countsAboveBound > 0)
    {
        warnings.add(
            OpenRocketSaver::countsBeyondLoaderBound(load.countsAboveBound, load.largestCount));
    }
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
    LoaderLoad                    load;
    result.setDesign(toRockSimDesignDto(*exportRocket, context, load));
    // The simulations are the document's own, whose rocket is not the copy: the context the
    // design has filled joins the two, by the components' ids.
    result.setSimulationResultsList(SimulationResultsListDto(document, context));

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
    // QtRocket's own (the user's answer of 2026-10-16 for the .ork save: a save warning for every
    // bound of QtRocket's loader that the saved design exceeds). The file is written all the same.
    addLoaderBoundWarnings(writer.text().size(), load, context.warnings());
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

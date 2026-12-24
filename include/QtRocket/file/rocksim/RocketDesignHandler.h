#pragma once

#include <memory>
#include <string_view>

#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/AbstractElementHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads a <RocketDesign> element of RockSim, the rocket and its stages (OpenRocket's
/// RocketDesignHandler, one of the four classes of file/rocksim/importt/RockSimHandler.java,
/// :166-328).
///
/// RockSim numbers its stages from the top down: a rocket of one stage has <Stage3Parts>, one of
/// two <Stage3Parts> and <Stage2Parts> (the booster), one of three all three. The elements it
/// reads:
/// - <Name>: the rocket's name;
/// - <StageCount> (an int, 1 when there is none);
/// - <Stage3Mass>, <Stage2Mass>, <Stage1Mass>, grams, and <Stage3CG>, <Stage2CGAlone>,
///   <Stage1CGAlone>, millimetres: what overrides a stage's mass and centre of gravity;
/// - <Stage3Parts> always, <Stage2Parts> when the stage count is at least 2 and <Stage1Parts>
///   when it is 3: a new AxialStage added to the rocket, with its mass overridden by the stage's
///   mass when that is above 0 and its centre of gravity by the stage's when that is above 0,
///   each with the subcomponents overridden too (setMassOverridden(true),
///   setSubcomponentsOverriddenMass(true), setOverrideMass(); the same for the CG), and its parts
///   read by a StageHandler. Every <Stage3Parts> makes a stage of its own.
/// The stage count and the stage's numbers are read when their elements close, so they hold
/// for the stages that come after them in the file only (RockSim writes them first). Parts of a
/// stage the stage count leaves out are dropped without a word, as everything else this handler
/// does not read. A number that cannot be read gives the warning of BaseHandler::
/// couldNotConvert() ("Could not convert StageCount value of abc.  It is expected to be a
/// number.") and keeps what was there.
///
/// Deviations from OpenRocket:
/// - The masses and centres of gravity are read by BaseHandler::parseDouble(): a NaN or an
///   infinity is a number that cannot be read (decision L3 of the .ork loader). Java takes a
///   NaN, which no stage is overridden with as it is not above 0, and an infinity, which it is.
/// - A stage beyond the .ork loader's bounds on a rocket (BaseHandler::fitsLoaderBounds(): at
///   most DocumentConfig::kMaxAssemblies stages and pods, which a file of a hundred
///   <Stage3Parts> would pass) is not added and its parts are ignored, with the warning of the
///   bound. OpenRocket adds every stage.
/// - The handler owns the handler of the stage it is reading, until the next stage replaces it.
class RocketDesignHandler final : public AbstractElementHandler
{
public:
    /// The handler of the design of the rocket @p c of a file loaded with @p context; both must
    /// outlive the handler.
    RocketDesignHandler(const DocumentLoadingContext& context, RocketComponent& c);

    /// A StageHandler for the parts of a stage, PlainTextHandler for the numbers and the name
    /// (see the class comment), or null.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads the name and the numbers (see the class comment). Never fails.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

private:
    /// The handler of the parts of a new stage with the overrides @p mass and @p cg, or null
    /// when the stage is not added.
    [[nodiscard]] ElementHandler* openStage(double mass, double cg, WarningSet& warnings);
    /// Reads the number @p element, whose text is @p content: false when it cannot be read.
    [[nodiscard]] bool closeNumber(std::string_view element, std::string_view content);

    const DocumentLoadingContext* m_context;
    /// The parent component.
    RocketComponent* m_component;
    /// The parsed stage count. Defaults to 1.
    int m_stageCount{1};
    /// The overridden stage 1 mass.
    double m_stage1Mass{0.0};
    /// The overridden stage 2 mass.
    double m_stage2Mass{0.0};
    /// The overridden stage 3 mass.
    double m_stage3Mass{0.0};
    /// The overridden stage 1 Cg.
    double m_stage1CG{0.0};
    /// The overridden stage 2 Cg.
    double m_stage2CG{0.0};
    /// The overridden stage 3 Cg.
    double m_stage3CG{0.0};
    /// The handler of the stage being read.
    std::unique_ptr<StageHandler> m_stageHandler;
};

}  // namespace QtRocket

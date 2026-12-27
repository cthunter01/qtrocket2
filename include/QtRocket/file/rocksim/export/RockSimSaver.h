#pragma once

#include <cstdint>
#include <string>

#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class OpenRocketDocument;

// The defects of OpenRocket's RockSim export that RockSimSaver fixes, besides bug 183, by their
// markers until they have numbers (each marker stays on one line):
// clang-format off
// OpenRocket bug (to be numbered): A design of more than three stages is exported with its real StageCount but three stages
// OpenRocket bug (to be numbered): A character XML 1.0 forbids in a name makes an export no reader opens
// OpenRocket bug (to be numbered): Numbers that are no numbers are written as INF and NaN, and a failed export is a bug report
// OpenRocket bug (to be numbered): A mass override of the rocket itself is lost in the export
// clang-format on

/// Converts a design to a RockSim design file, .rkt (OpenRocket's
/// file/rocksim/export/RockSimSaver, File > Export as > RockSim): the text of the element
/// <RockSimDocument>, which JAXB marshals from Java's data transfer objects and which
/// RockSimXmlWriter writes here from QtRocket's (RockSimDocumentDto and what it holds).
///
/// What is exported: a copy of the document's rocket that keeps the ids
/// (Rocket::copyRocketWithOriginalId(); Java: copyWithOriginalID(), RockSimSaver.java:100), as
/// making the data transfer objects changes the components (the children of a tube coupler are
/// placed absolutely; a pod set and a parallel stage are split into their instances), and the
/// document's own simulations (RockSimSaver.java:110), made after the design with the context
/// the design filled: by the id of a motor mount or of a recovery device it gives the serial
/// numbers of the parts made for it. The document is left as it was, and two exports of one
/// document give the same text.
///
/// The design (toRocketDesignDTO(), RockSimSaver.java:125-157): the rocket's name; the rocket's
/// direct stages, of which the first is RockSim's Stage3Parts (the top stage, even if it is the
/// only one), the second Stage2Parts and the third Stage1Parts, an absent one written as an
/// empty element; StageCount; and LastSerialNumber, the serial number of the last part made (0
/// for a design without a part).
///
/// OpenRocket bug 183 (fixed): Java computes the CG of the whole structure
/// (MassCalculator.calculateStructure() of the empty configuration) and writes it as Stage321CG
/// (three stages), Stage32CG (two) or Stage3CG (one stage, none, or more than three), over a
/// Stage3CG a stage's own CG override may then replace (RockSimSaver.java:129-140). The import,
/// OpenRocket's and QtRocket's, reads a Stage3CG above zero as the top stage's CG override,
/// which covers the stage's subcomponents: a design of one stage comes back with its stage's CG
/// overridden. QtRocket writes Stage3CG, Stage2CGAlone and Stage1CGAlone only from a stage's own
/// CG override (StageDto), else 0.0, and Stage32CG and Stage321CG always as 0.0. The CG of the
/// structure is therefore not computed at all (see RockSimSaver.cpp).
///
/// The first defect named above this comment (fixed): Java writes the number of the rocket's
/// direct stages as StageCount and exports the first three (RockSimSaver.java:133-152), so a
/// design of four stages says 4 and holds three. QtRocket writes the smaller of that number and
/// 3, and gives one warning for each stage beyond the third
/// (RockSimExportContext::stageLeftOut()).
///
/// The second (fixed): JAXB writes a character XML 1.0 forbids as it is, and no XML reader
/// opens the file. RockSimXmlWriter leaves such characters out; an export that left any out
/// gives one warning, OpenRocketSaver::kDroppedCharacters, the .ork save's.
///
/// The third (fixed): a value of the design that is NaN or an infinity is written as JAXB writes
/// it, "NaN", "INF" or "-INF" (in a wind table or a fin's PointList, whose texts Java makes
/// itself, as Double.toString() writes it, "Infinity"), which RockSim's elements cannot hold; an
/// export that wrote any gives one warning, RockSimExportContext::kNonFiniteNumbers. And a failed
/// export would be an ordinary failure, which marshalToRockSim() returns (Java logs the
/// exception, returns null, and save() then throws a BugException, "Could not export RockSim
/// file.", which is OpenRocket's bug report dialog). QtRocket's export has no failure of its own:
/// every design is written. An invariant broken while the design is read is still a BugError,
/// which is not caught here.
///
/// The fourth (fixed by a warning): a mass override can be set on the rocket itself too, and
/// neither RockSim's design nor Java's export has a place for it: a design whose rocket weighs
/// more than its parts comes back with the mass of its parts. The export gives
/// RockSimExportContext::rocketOverride(), and for an override of the rocket's mass or CG that
/// covers its subcomponents RockSimExportContext::subcomponentOverride(), as for any other
/// component, before the stages' warnings.
///
/// The parts attached to the airframe (the inner tubes and clusters, the rings and couplers, the
/// launch lugs, the mass objects, the recovery devices and the fins) are their classes'
/// (InnerBodyTubeDto, TubeCouplerDto, ...), with the fixes and the warnings those name: a
/// component RockSim has no place for (a rail button, whatever is inside a mass component) is left
/// out with RockSimExportContext::componentLeftOut(), an override that covers subcomponents gives
/// RockSimExportContext::subcomponentOverride(), a stage's that does not cover them
/// RockSimExportContext::stageOverride() and a launch lug of several instances
/// RockSimExportContext::launchLugInstances().
///
/// A pod set and a parallel stage are written as one <ExternalPod> for each of their instances
/// (PodSetDto, ParallelStageDto). The simulations are SimulationResultsListDto's, each a
/// SimulationResultsDto with its launch conditions, its engines (EngineSetDto) and its recovery
/// events (SimulationEventDto); an engine that Java files under a stage of the file that does
/// not hold its mount gives RockSimExportContext::motorMisfiled(), and a motor the file's record
/// lacks RockSimExportContext::motorLeftOut().
///
/// THE LOADER'S BOUNDS (QtRocket's own; the user's answer of 2026-10-16 for the .ork save: a save
/// warning for every bound of QtRocket's loader that the saved design exceeds). A cluster is
/// written as one inner tube for each of its tubes, each with the cluster's children, and a pod
/// set or a parallel stage as one pod for each instance, so the export of a design within the
/// bounds can be beyond them. The file is written whatever they say; the export then has, after
/// its other warnings, in the order and with the texts of OpenRocketSaver, each counted as
/// QtRocket's RockSim loader counts it, in the order in which it reads the file, and by itself,
/// as though the loader had no other bound:
/// - the text longer than GeneralRocketLoader::kMaxDocumentBytes, which the loader does not
///   open: OpenRocketSaver::documentBeyondLoaderBound() (GeneralRocketSaver adds its own for a
///   file beyond GeneralRocketLoader::kMaxFileBytes);
/// - more than DocumentConfig::kMaxComponents components below the rocket at any point of the
///   load (BaseHandler::fitsLoaderBounds()): OpenRocketSaver::componentsBeyondLoaderBound(),
///   with the most the load comes to. A stage of the file and each part written is one
///   component, but an <ExternalPod> is two while its parts are read: PodHandler makes a pod set
///   and a parallel stage for it and attaches both, and the one the pod is not leaves the rocket
///   when the element ends. (The loader makes a stage for <Stage3Parts> also in a file without a
///   stage.)
/// - a part more than ComponentHandler::kMaxDepth levels below the rocket, a stage being at
///   level 1, its parts at 2 and a part one deeper than the part it is attached to
///   (AttachedPartsHandler::isNestedTooDeeply()): OpenRocketSaver::nestingBeyondLoaderBound(),
///   with the level of the deepest;
/// - more than DocumentConfig::kMaxAssemblies stages, booster sets and pod sets at any point of
///   the load: OpenRocketSaver::assembliesBeyondLoaderBound(), with the most the load comes to:
///   the file's stages and its <ExternalPod>s, the one being read counted twice, as above;
/// - a parachute's ShroudLineCount above DocumentConfig::kMaxCount, which ParachuteHandler
///   refuses: OpenRocketSaver::countsBeyondLoaderBound(), with how many and the largest.
/// Not checked, as an export within these cannot exceed them: DocumentConfig::kMaxInstances
/// (the file has one flight configuration and no instance count but a fin set's, which the
/// component bounds to 8); the bounds on flight configurations, simulations, wind levels and
/// stored warnings (the loader reads the design alone); the decal images (none is written); the
/// XML scanner's limits (the names are the export's own vocabulary). A number the loader refuses
/// has its own warning (kNonFiniteNumbers), and the warnings of the load itself are not counted
/// (OpenRocketSaver).
///
/// Differences from Java:
/// - The functions are static: Java's saver has no state.
/// - No save(OutputStream): GeneralRocketSaver writes the text's bytes, UTF-8, as it writes
///   every design file.
/// - estimateFileSize() counts the bytes the file will have; Java returns the text's length in
///   UTF-16 code units (String.length()), which is less for a name outside ASCII.
/// - The serial numbers are counted by the export's own RockSimExportContext, so Java's lock on
///   BasePartDTO and its resets of the static counter are not ported.
/// - The warnings: Java's export gives none (marshalToRockSim() takes no WarningSet).
class RockSimSaver final
{
public:
    RockSimSaver() = delete;

    /// Marshals @p document to RockSim-compliant XML: the element <RockSimDocument>, without an
    /// XML declaration and without a final line end (RockSimXmlWriter). The export's warnings
    /// are added to @p warnings, in the order they arose, those of the loader's bounds last. No
    /// design makes the export fail; the Result is for the caller that writes the text
    /// (GeneralRocketSaver, which hands a failure on as the save's Error) and a failure a later
    /// change may give.
    [[nodiscard]] static Result<std::string> marshalToRockSim(const OpenRocketDocument& document,
                                                              WarningSet&               warnings);

    /// The size of the file of @p document, in bytes: the length of marshalToRockSim()'s text
    /// (0 for an export that fails, which none does).
    [[nodiscard]] static std::int64_t estimateFileSize(const OpenRocketDocument& document);
};

}  // namespace QtRocket

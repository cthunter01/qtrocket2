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
/// it, "NaN", "INF" or "-INF", which RockSim's elements cannot hold; an export that wrote any
/// gives one warning, RockSimExportContext::kNonFiniteNumbers. And a failed export would be an
/// ordinary failure, which marshalToRockSim() returns (Java logs the exception, returns null,
/// and save() then throws a BugException, "Could not export RockSim file.", which is OpenRocket's
/// bug report dialog). QtRocket's export has no failure of its own: every design is written. An
/// invariant broken while the design is read is still a BugError, which is not caught here.
///
/// The parts attached to the airframe (the inner tubes and clusters, the rings and couplers, the
/// launch lugs, the mass objects, the recovery devices and the fins) are their classes'
/// (InnerBodyTubeDto, TubeCouplerDto, ...), with the fixes and the warnings those name: a
/// component RockSim has no place for (a rail button) is left out with
/// RockSimExportContext::componentLeftOut(), an override that covers subcomponents gives
/// RockSimExportContext::subcomponentOverride() and a launch lug of several instances
/// RockSimExportContext::launchLugInstances().
///
/// A pod set and a parallel stage are written as one <ExternalPod> for each of their instances
/// (PodSetDto, ParallelStageDto). The simulations are SimulationResultsListDto's, each a
/// SimulationResultsDto with its launch conditions, its engines (EngineSetDto) and its recovery
/// events (SimulationEventDto); an engine that Java files under a stage of the file that does
/// not hold its mount gives RockSimExportContext::motorMisfiled(), and a motor the file's record
/// lacks RockSimExportContext::motorLeftOut().
///
/// Differences from Java:
/// - The functions are static: Java's saver has no state.
/// - No save(OutputStream): GeneralRocketSaver writes the text's bytes, UTF-8, as it writes
///   every design file.
/// - estimateFileSize() counts the bytes the file will have; Java returns the text's length in
///   UTF-16 code units (String.length()), which is less for a name outside ASCII.
/// - The serial numbers are counted by the export's own RockSimExportContext, so Java's lock on
///   BasePartDTO and its resets of the static counter are not ported.
class RockSimSaver final
{
public:
    RockSimSaver() = delete;

    /// Marshals @p document to RockSim-compliant XML: the element <RockSimDocument>, without an
    /// XML declaration and without a final line end (RockSimXmlWriter). The export's warnings
    /// are added to @p warnings, in the order they arose. No design makes the export fail; the
    /// Result is for the caller that writes the text (GeneralRocketSaver) and a failure a later
    /// change may give.
    [[nodiscard]] static Result<std::string> marshalToRockSim(const OpenRocketDocument& document,
                                                              WarningSet&               warnings);

    /// The size of the file of @p document, in bytes: the length of marshalToRockSim()'s text
    /// (0 for an export that fails, which none does).
    [[nodiscard]] static std::int64_t estimateFileSize(const OpenRocketDocument& document);
};

}  // namespace QtRocket

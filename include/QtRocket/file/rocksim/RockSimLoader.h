#pragma once

#include <cstddef>
#include <span>

#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;

/// Loads a rocket design from a RockSim design document, the XML a .rkt file holds (OpenRocket's
/// file/rocksim/importt/RockSimLoader with the load() of its base class
/// file/AbstractRocketLoader). GeneralRocketLoader finds the document in a file (its first bytes
/// "<RockSimDoc"), chooses the attachments and calls this.
///
/// load() reads the bytes with SimpleSax, which finds their encoding as the JDK's parser does
/// (SimpleSax::readXml(bytes)), through a RockSimHandler, into the rocket of the context's
/// document, which starts without stages (OpenRocketDocumentFactory::createEmptyRocket()): the
/// rocket's name, its stages and their parts, with their materials, appearances and overrides.
/// Then, as RockSimLoader.java:62-64 does: the document gets no file (setFile(nullopt): the
/// caller that opened a file sets it), its undo history is cleared, and its default storage
/// options get the file type ROCKSIM. A RockSim file imports no simulation, motor or flight
/// configuration (OpenRocket imports none). The import is a best effort, not a faithful
/// replica of every RockSim design: what OpenRocket has no counterpart for gives a warning
/// ("Ring tails are not currently supported. Ignoring.") or is dropped.
///
/// Failures (Java: RocketLoadException):
/// - a document that is not well-formed XML, or that the JDK's parser refuses for a byte
///   sequence its encoding does not have: ErrorCode::PARSE, "Malformed XML in input." (Java:
///   the SAXException, RockSimLoader.java:59);
/// - a document in an encoding SimpleSax does not read: ErrorCode::IO, "I/O error: <name of the
///   encoding>" (Java: the IOException, as AbstractRocketLoader words it);
/// - a failure of a handler, ErrorCode::INVALID_ARGUMENT with the message of Java's
///   NumberFormatException (an <Xb> or <LocationMode> of a part, a number of a pod, that cannot
///   be read: PositionDependentHandler): returned as it is. The exception leaves Java's loader
///   too, and GeneralRocketLoader puts "Exception loading stream: " in front of it;
/// - a document type declaration XmlScanner does not read: ErrorCode::UNSUPPORTED_FORMAT with
///   its message, as it is (as OpenRocketLoader).
/// The handlers have filled the document with everything before the place of the failure, and
/// none of the three steps above has run: a caller discards the document. The warnings go to
/// the set load() is given, which it neither clears nor bounds (GeneralRocketLoader gives one
/// whose capacity is DocumentConfig::kMaxWarnings); what GeneralRocketLoader does around the
/// load (the document's materials reloaded, the rocket's events enabled) is its own.
///
/// Deviations from OpenRocket:
/// - A static function; the context is not changed (Java's RockSimLoader is an object with a
///   warning set, cleared at the start of a load; Java's fileName argument, which the loader
///   does not read, is gone).
/// - A context without a document is a BugError (Java: a NullPointerException). The motor finder
///   and the preference store, which the .ork loader needs, are not asked for: nothing of a
///   RockSim file reads them. The context's preferences and application materials, when they
///   are there, give a new component its default materials and resolve a part's material
///   (BaseHandler).
/// - The handlers keep the .ork loader's bounds on what a file gives a rocket (the components,
///   the assemblies, the instances, the decal images and how deeply parts nest:
///   BaseHandler, AttachedPartsHandler), and refuse a NaN or an infinity where a simulation
///   would compute with it (decision L3 of the .ork loader). OpenRocket has none of them.
/// - OpenRocket bugs 176 and 178, and the others of the import (173-175, 177, 179, 204-207, 221,
///   261, 262 and 264), are fixed where they are made (RockSimAppearanceBuilder, BaseHandler and
///   the component handlers). For bug 178 the handlers of a load whose attachments are an archive's
///   (a ZipFileAttachmentFactory in the context) read them through a RockSimAttachmentFactory over
///   it, in a copy of the context, which reads the archive once to tell the images its textures
///   name that the archive gives.
class RockSimLoader final
{
public:
    RockSimLoader() = delete;

    /// Reads the RockSim document @p source into the document of @p context and runs the steps
    /// that follow (loadFromStream()); the warnings of the handlers are added to @p warnings.
    /// The context, and everything it points at, is used during the call only.
    /// @throws BugError when @p context has no document
    [[nodiscard]] static Result<void> load(const DocumentLoadingContext& context,
                                           std::span<const std::byte> source, WarningSet& warnings);
};

}  // namespace QtRocket
